#include <switch.h>
#include <curl/curl.h>
#include <sodium.h>
#include "installer.hpp"
#include "ui.hpp"
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <string>
#include <unistd.h>
using namespace bjus;
static PadState pad;
static Ui ui;
static unsigned connections=0;
static bool exiting=false;
static constexpr const char* bootlog="sdmc:/switch/BJUS/boot.log";
static void log_step(const char* step,bool reset=false){
 FILE* f=fopen(bootlog,reset?"w":"a"); if(!f)return;
 fprintf(f,"%s\n",step); fflush(f); fclose(f);
}
// The packaged libsodium's default backend opens /dev/urandom and calls
// sodium_misuse() if the POSIX random device is absent. Horizon uses libnx's
// OS-seeded ChaCha CSPRNG instead. No security checks are relaxed.
static const char* nx_rng_name(){return "libnx-os-seeded-chacha";}
static uint32_t nx_rng_u32(){uint32_t v=0;randomGet(&v,sizeof v);return v;}
static void nx_rng_buf(void* buf,size_t n){randomGet(buf,n);}
static randombytes_implementation nx_rng={nx_rng_name,nx_rng_u32,nullptr,nullptr,nx_rng_buf,nullptr};
static bool crypto_ready=false;
static bool ensure_crypto(){
 if(crypto_ready)return true;
 log_step("configure native CSPRNG");
 if(randombytes_set_implementation(&nx_rng)!=0){log_step("randombytes_set_implementation failed");return false;}
 log_step("sodium_init begin");
 crypto_ready=sodium_init()>=0;
 log_step(crypto_ready?"sodium_init ok":"sodium_init failed");
 return crypto_ready;
}
static uint64_t ticks=0;
static bool battery_psm=false;
static BatteryState battery;
static uint64_t battery_tick=0;
static bool refresh_battery(bool force=false){
 const auto now=armGetSystemTick();
 if(!battery_psm||(!force&&now-battery_tick<2*armGetSystemTickFreq()))return false;
 battery_tick=now;
 BatteryState next;
 u32 percent=0;
 if(R_SUCCEEDED(psmGetBatteryChargePercentage(&percent))&&percent<=100)next.percent=(int)percent;
 PsmBatteryChargeInfoFields fields{};
 if(R_SUCCEEDED(psmGetBatteryChargeInfoFields(&fields))){
  if(fields.battery_charging)next.charge=ChargeState::Charging;
  else if(fields.charger_type==PsmChargerType_Unconnected)next.charge=ChargeState::Unplugged;
  else if(fields.charger_type==PsmChargerType_EnoughPower||fields.charger_type==PsmChargerType_LowPower||fields.charger_type==PsmChargerType_NotSupported)next.charge=ChargeState::Connected;
 }else{
  PsmChargerType type;
  if(R_SUCCEEDED(psmGetChargerType(&type))){
   if(type==PsmChargerType_Unconnected)next.charge=ChargeState::Unplugged;
   else if(type==PsmChargerType_EnoughPower||type==PsmChargerType_LowPower||type==PsmChargerType_NotSupported)next.charge=ChargeState::Connected;
  }
 }
 const bool changed=next.percent!=battery.percent||next.charge!=battery.charge;
 battery=next;ui.setBattery(battery);return changed;
}
static std::string battery_text(){
 const char* status=battery.charge==ChargeState::Charging?"Carregando":battery.charge==ChargeState::Connected?"Conectado":battery.charge==ChargeState::Unplugged?"Na bateria":"Sem leitura";
 return "Bateria: "+(battery.percent<0?std::string("--%"):std::to_string(battery.percent)+"%")+" | "+status;
}
static RateEstimator rate;
static uint64_t free_space(){s64 out=0;auto fs=fsdevGetDeviceFileSystem("sdmc");if(!fs||R_FAILED(fsFsGetFreeSpace(fs,"/",&out)))return 0;return out>0?(uint64_t)out:0;}
static std::string clip(const std::string& s,size_t width=63){return s.size()<=width?s:s.substr(0,width-3)+"...";}
static void head(const char* sub){
 consoleClear();
 printf("\x1b[36m==============================================================\x1b[0m\n");
 printf("\x1b[1;36m                    B J U S   /   N X\x1b[0m\n");
 printf("              BEYOND JUMP ULTIMATE STARS\n");
 printf("\x1b[36m==============================================================\x1b[0m\n\n");
 printf("  %s\n  %s\n\n",sub,battery_text().c_str());
}
static void footer(const char* text){printf("\n\x1b[36m--------------------------------------------------------------\x1b[0m\n  %s\n",text);consoleUpdate(nullptr);}
static bool loop(){if(!appletMainLoop()){exiting=true;return false;}padUpdate(&pad);return true;}
static bool feedback(const Progress& p){
 if(!loop())return false;
 if(p.phase!="Instalando arquivos" && (padGetButtonsDown(&pad)&HidNpadButton_B))return false;
 auto now=armGetSystemTick();
 if(p.net_stats)rate.sample((double)now/armGetSystemTickFreq(),p.net_received);
 if(now-ticks<armGetSystemTickFreq()/2&&p.phase!="Pronto")return true;
 ticks=now;refresh_battery();
 if(ui.progress(p,rate))return true;
 head(p.phase.c_str());printf("  %s\n\n",clip(p.file).c_str());
 double frac=p.total?std::min(1.0,(double)p.done/(double)p.total):0.0;
 printf("  [");for(int i=0;i<44;++i)printf(i<(int)(frac*44)?"\x1b[32m#\x1b[0m":"-");printf("] %3d%%\n",int(frac*100));
 if(p.phase=="Baixando arquivos"||p.phase=="Baixando motor"||p.phase=="Baixando aplicativo")printf("\n  %.2f / %.2f GiB     arquivo %lu / %lu\n",p.done/1073741824.,p.total/1073741824.,(unsigned long)p.index,(unsigned long)p.count);
 else printf("\n  %lu / %lu arquivos\n",(unsigned long)p.index,(unsigned long)p.count);
 if(p.net_stats){
  if(rate.valid())printf("  Velocidade: %.2f MB/s   Restante: %.2f GiB\n  Tempo estimado: %s\n",rate.bytes_per_second()/1000000.,p.net_remaining/1073741824.,rate.eta(p.net_remaining).c_str());
  else printf("  Calculando velocidade...  Restante: %.2f GiB\n",p.net_remaining/1073741824.);
 }
 footer(p.phase=="Instalando arquivos"?"Aguarde. Nao retire o cartao.":"B Pausar (arquivos baixados ficam no SD)");
 return true;
}
static bool confirm(const Progress& p){
 if(!ui.confirm(p,free_space())){head("Confirmar download / instalacao");
 printf("  %s\n\n  Arquivos a processar: %lu\n  Espaco adicional estimado: %.2f GiB\n  Livre no SD: %.2f GiB\n\n",p.phase.c_str(),(unsigned long)p.index,p.done/1073741824.,free_space()/1073741824.);
 if(p.phase.rfind("Atualizar aplicativo",0)==0)printf("  Atualizacao do launcher pelo GitHub: %.2f MB.\n  Arquivos do jogo e downloads em andamento preservados.\n",p.done/1000000.);
 else printf("  Dados: servidor original do BJUS\n  Motor: Ikemen NX 0.3.0\n\n  Port experimental. Modos especiais podem nao funcionar.\n  Nenhum arquivo pessoal do PC sera enviado.\n");
 footer("A Confirmar     B Voltar");}
 while(loop()){auto keys=padGetButtonsDown(&pad);if(keys&HidNpadButton_A){rate.reset();return true;}if(keys&HidNpadButton_B)return false;svcSleepThread(16000000);}return false;
}
static void dialog(std::string title,std::string msg){
 if(!ui.dialog(title,msg)){head(title.c_str());while(msg.size()>61){auto n=msg.rfind(' ',61);if(n==std::string::npos||n==0)n=61;printf("  %s\n",msg.substr(0,n).c_str());msg=msg.substr(n);while(!msg.empty()&&msg[0]==' ')msg.erase(0,1);}printf("  %s\n",msg.c_str());footer("A ou B para voltar");}
 while(loop()){if(padGetButtonsDown(&pad)&(HidNpadButton_A|HidNpadButton_B))break;svcSleepThread(16000000);}
}
int main(int argc,char**argv){
 (void)argc;(void)argv;
 log_step("BJUS NX 0.1.4 - main entered",true);
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&pad);padUpdate(&pad);log_step("pad initialized");
 const bool safe_mode=(padGetButtons(&pad)&HidNpadButton_L)!=0;
 log_step("framebuffer init begin");
 if(!safe_mode&&ui.init())log_step("framebuffer init ok");else{consoleInit(nullptr);log_step(safe_mode?"manual console mode":"console fallback ok");}
 battery_psm=R_SUCCEEDED(psmInitialize());
 if(battery_psm)refresh_battery(true);
 log_step(battery_psm?"battery service initialized":"battery service unavailable (continuing)");
 Paths paths("sdmc:/switch/BJUS");log_step("paths initialized");
 // Render the menu before starting either networking or libsodium.
 bool sockets=false,net=false;
 bool first_menu=true;
 int selected=0;
 while(!exiting){
  bool pending=exists_any(paths.pending),has_manifest=exists_file(paths.state);
  if(first_menu)log_step("local files checked");
  bool ready=false;std::string version="Nao instalado";
  if(has_manifest&&ensure_crypto()){
   ready=game_ready(paths);try{version=load_local(paths).version;}catch(...){version="Registro invalido";}
  }
  if(first_menu)log_step("state checked");
  const AppletType type=appletGetAppletType();bool title_mode=(type==AppletType_Application||type==AppletType_SystemApplication);
  const char* options[]={"Baixar jogo","Atualizar jogo / retomar","Jogar","Verificar arquivos","Atualizar aplicativo (GitHub)","Sair"};
  if(!ui.menu(selected,ready,pending,version,free_space(),title_mode,connections)){head("INSTALADOR EXPERIMENTAL 0.1.4");
  printf("  BJUS: %-18s  SD livre: %.2f GiB\n",version.c_str(),free_space()/1073741824.);
  printf("  Estado: %s\n\n",pending?"Instalacao interrompida - retome":ready?"Pronto para testar":"Aguardando download");
  for(int i=0;i<6;++i)printf("  %s%s %s%s\x1b[0m\n",i==selected?"\x1b[1;36m":"",i==selected?">":" ",options[i],(i==2&&!ready)?" [bloqueado]":"");
  printf("\n  %s\n",title_mode?"Modo titulo: OK":"Abra segurando R sobre um jogo para jogar.");
  printf("  Jogo por Icarus / motor por Ikemen NX. Projeto nao oficial.\n");
  printf("  Modo download: %s\n",connections==0?"Automatico / 3-10":connections==10?"Turbo / 10 conexoes":connections==3?"Rapido / 3 conexoes":"Normal / 1 conexao");
  footer("Direcional selecionar     A confirmar     Y modo     + sair");}
  if(first_menu){log_step("menu rendered");first_menu=false;}
  bool action=false;
  while(loop()){auto keys=padGetButtonsDown(&pad);if(keys&HidNpadButton_Plus){exiting=true;break;}if(keys&HidNpadButton_Y){connections=connections==0?10:connections==10?3:connections==3?1:0;break;}if(keys&HidNpadButton_AnyUp){selected=(selected+5)%6;break;}if(keys&HidNpadButton_AnyDown){selected=(selected+1)%6;break;}if(keys&HidNpadButton_A){action=true;break;}if(refresh_battery())break;svcSleepThread(16000000);}
  if(exiting)break;
  if(!action)continue;
  if(selected==5)break;
  if(selected==2){
   if(!ready){dialog("Jogo indisponivel","Use Baixar jogo ou Atualizar para terminar a instalacao.");continue;}
   if(!title_mode){dialog("Memoria insuficiente","Feche o aplicativo. Segure R ao abrir um jogo e abra o BJUS pelo Homebrew Menu em modo titulo.");continue;}
   if(!envHasNextLoad()){dialog("Carregador indisponivel","Abra ikemen.nro na pasta switch/BJUS/game pelo Homebrew Menu em modo titulo.");continue;}
   if(!file_hash(paths.engine,ENGINE_SIZE,ENGINE_SHA)){dialog("Motor diferente","Use Atualizar para restaurar o motor verificado.");continue;}
   Result rc=envSetNextLoad(paths.engine.c_str(),paths.engine.c_str());
   if(R_FAILED(rc)){dialog("Erro abrindo jogo","Nao foi possivel iniciar o motor (codigo "+std::to_string(rc)+").");continue;}
   exiting=true;break;
  }
  log_step("download/update selected");
  if(!ensure_crypto()){dialog("Erro","Criptografia indisponivel. Consulte boot.log.");continue;}
  if(!sockets){log_step("socketInitialize begin");sockets=R_SUCCEEDED(socketInitializeDefault());log_step(sockets?"socketInitialize ok":"socketInitialize failed");}
  if(sockets&&!net){log_step("curl_global_init begin");net=curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;log_step(net?"curl_global_init ok":"curl_global_init failed");}
  if(!net){dialog("Rede indisponivel","Verifique a conexao do Switch e reabra o app.");continue;}
  try{
   if(selected==4){
    log_step("launcher update selected");
    if(update_launcher(paths,APP_VERSION,feedback,confirm,free_space)){
     fsdevCommitDevice("sdmc");dialog("Aplicativo atualizado","Feche e reabra o BJUS NX. Nenhum arquivo do jogo foi alterado.");
     exiting=true;break;
    }else dialog("Aplicativo","Voce ja esta com a versao mais recente.");
    continue;
   }
   log_step("sync begin");
   appletSetMediaPlaybackState(true);
   sync_game(paths,feedback,confirm,free_space,selected==3,connections);
   log_step("sync completed");
   appletSetMediaPlaybackState(false);fsdevCommitDevice("sdmc");
   dialog("Instalacao concluida","Procedimento concluido. Selecione Jogar. O funcionamento do BJUS completo depende da compatibilidade do motor no Switch.");
  }catch(const std::exception& e){log_step("sync stopped with recoverable error");appletSetMediaPlaybackState(false);fsdevCommitDevice("sdmc");if(!exiting)dialog("Instalador",e.what());}
  ticks=0;
 }
 if(battery_psm)psmExit();
 if(net)curl_global_cleanup();
 if(sockets)socketExit();
 log_step("normal exit");if(ui.graphical())ui.close();else consoleExit(nullptr);return 0;
}
