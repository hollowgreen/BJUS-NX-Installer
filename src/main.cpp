#include <switch.h>
#include <curl/curl.h>
#include <sodium.h>
#include "installer.hpp"
#include <cstdio>
#include <algorithm>
#include <chrono>
#include <string>
using namespace bjus;
static PadState pad;
static bool exiting=false;
static Paths paths("sdmc:/switch/BJUS");
static uint64_t ticks=0;
static uint64_t free_space(){s64 out=0;auto fs=fsdevGetDeviceFileSystem("sdmc");if(!fs||R_FAILED(fsFsGetFreeSpace(fs,"/",&out)))return 0;return out>0?(uint64_t)out:0;}
static std::string clip(const std::string& s,size_t width=63){return s.size()<=width?s:s.substr(0,width-3)+"...";}
static void head(const char* sub){
 consoleClear();
 printf("\x1b[36m==============================================================\x1b[0m\n");
 printf("\x1b[1;36m                    B J U S   /   N X\x1b[0m\n");
 printf("              BEYOND JUMP ULTIMATE STARS\n");
 printf("\x1b[36m==============================================================\x1b[0m\n\n");
 printf("  %s\n\n",sub);
}
static void footer(const char* text){printf("\n\x1b[36m--------------------------------------------------------------\x1b[0m\n  %s\n",text);consoleUpdate(nullptr);}
static bool loop(){if(!appletMainLoop()){exiting=true;return false;}padUpdate(&pad);return true;}
static bool feedback(const Progress& p){
 if(!loop())return false;
 if(p.phase!="Instalando arquivos" && (padGetButtonsDown(&pad)&HidNpadButton_B))return false;
 auto now=armGetSystemTick();
 if(now-ticks<armGetSystemTickFreq()/8&&p.phase!="Pronto")return true;
 ticks=now;
 head(p.phase.c_str());printf("  %s\n\n",clip(p.file).c_str());
 double frac=p.total?std::min(1.0,(double)p.done/(double)p.total):0.0;
 printf("  [");for(int i=0;i<44;++i)printf(i<(int)(frac*44)?"\x1b[32m#\x1b[0m":"-");printf("] %3d%%\n",int(frac*100));
 if(p.phase=="Baixando arquivos"||p.phase=="Baixando motor")printf("\n  %.2f / %.2f GiB     arquivo %lu / %lu\n",p.done/1073741824.,p.total/1073741824.,(unsigned long)p.index,(unsigned long)p.count);
 else printf("\n  %lu / %lu arquivos\n",(unsigned long)p.index,(unsigned long)p.count);
 footer(p.phase=="Instalando arquivos"?"Aguarde. Nao retire o cartao.":"B Pausar (arquivos baixados ficam no SD)");
 return true;
}
static bool confirm(const Progress& p){
 head("Confirmar download / instalacao");
 printf("  %s\n\n  Arquivos a processar: %lu\n  Espaco adicional estimado: %.2f GiB\n  Livre no SD: %.2f GiB\n\n",p.phase.c_str(),(unsigned long)p.index,p.done/1073741824.,free_space()/1073741824.);
 printf("  Dados: servidor original do BJUS\n  Motor: Ikemen NX 0.3.0\n\n  Port experimental. Modos especiais podem nao funcionar.\n  Nenhum arquivo pessoal do PC sera enviado.\n");
 footer("A Confirmar     B Voltar");
 while(loop()){auto keys=padGetButtonsDown(&pad);if(keys&HidNpadButton_A)return true;if(keys&HidNpadButton_B)return false;svcSleepThread(16000000);}return false;
}
static void dialog(std::string title,std::string msg){
 head(title.c_str());while(msg.size()>61){auto n=msg.rfind(' ',61);if(n==std::string::npos||n==0)n=61;printf("  %s\n",msg.substr(0,n).c_str());msg=msg.substr(n);while(!msg.empty()&&msg[0]==' ')msg.erase(0,1);}printf("  %s\n",msg.c_str());footer("A ou B para voltar");
 while(loop()){if(padGetButtonsDown(&pad)&(HidNpadButton_A|HidNpadButton_B))break;svcSleepThread(16000000);}
}
int main(int argc,char**argv){
 (void)argc;(void)argv;consoleInit(nullptr);padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&pad);
 if(sodium_init()<0){dialog("Erro","Criptografia indisponivel");consoleExit(nullptr);return 1;}
 bool sockets=R_SUCCEEDED(socketInitializeDefault());bool net=sockets&&curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
 int selected=0;
 while(!exiting){
  bool ready=game_ready(paths), pending=exists_any(paths.pending);
  std::string version="Nao instalado";try{version=load_local(paths).version;}catch(...){}
  const AppletType type=appletGetAppletType();bool title_mode=(type==AppletType_Application||type==AppletType_SystemApplication);
  const char* options[]={"Baixar jogo","Atualizar / retomar","Jogar","Verificar arquivos","Sair"};
  head("INSTALADOR EXPERIMENTAL 0.1.0");
  printf("  BJUS: %-18s  SD livre: %.2f GiB\n",version.c_str(),free_space()/1073741824.);
  printf("  Estado: %s\n\n",pending?"Instalacao interrompida - retome":ready?"Pronto para testar":"Aguardando download");
  for(int i=0;i<5;++i)printf("  %s%s %s%s\x1b[0m\n",i==selected?"\x1b[1;36m":"",i==selected?">":" ",options[i],(i==2&&!ready)?" [bloqueado]":"");
  printf("\n  %s\n",title_mode?"Modo titulo: OK":"Abra segurando R sobre um jogo para jogar.");
  printf("  Jogo por Icarus / motor por Ikemen NX. Projeto nao oficial.\n");
  footer("Direcional selecionar     A confirmar     + sair");
  bool action=false;
  while(loop()){auto keys=padGetButtonsDown(&pad);if(keys&HidNpadButton_Plus){exiting=true;break;}if(keys&HidNpadButton_AnyUp){selected=(selected+4)%5;break;}if(keys&HidNpadButton_AnyDown){selected=(selected+1)%5;break;}if(keys&HidNpadButton_A){action=true;break;}svcSleepThread(16000000);}
  if(exiting)break;
  if(!action)continue;
  if(selected==4)break;
  if(selected==2){
   if(!ready){dialog("Jogo indisponivel","Use Baixar jogo ou Atualizar para terminar a instalacao.");continue;}
   if(!title_mode){dialog("Memoria insuficiente","Feche o aplicativo. Segure R ao abrir um jogo e abra o BJUS pelo Homebrew Menu em modo titulo.");continue;}
   if(!envHasNextLoad()){dialog("Carregador indisponivel","Abra ikemen.nro na pasta switch/BJUS/game pelo Homebrew Menu em modo titulo.");continue;}
   if(!file_hash(paths.engine,ENGINE_SIZE,ENGINE_SHA)){dialog("Motor diferente","Use Atualizar para restaurar o motor verificado.");continue;}
   Result rc=envSetNextLoad(paths.engine.c_str(),paths.engine.c_str());
   if(R_FAILED(rc)){dialog("Erro abrindo jogo","Nao foi possivel iniciar o motor (codigo "+std::to_string(rc)+").");continue;}
   exiting=true;break;
  }
  if(!net){dialog("Rede indisponivel","Verifique a conexao do Switch e reabra o app.");continue;}
  try{
   appletSetMediaPlaybackState(true);
   sync_game(paths,feedback,confirm,free_space,selected==3);
   appletSetMediaPlaybackState(false);fsdevCommitDevice("sdmc");
   dialog("Instalacao concluida","Arquivos verificados. Selecione Jogar. O funcionamento do BJUS completo depende da compatibilidade do motor no Switch.");
  }catch(const std::exception& e){appletSetMediaPlaybackState(false);fsdevCommitDevice("sdmc");if(!exiting)dialog("Instalador",e.what());}
  ticks=0;
 }
 if(net)curl_global_cleanup();
 if(sockets)socketExit();
 consoleExit(nullptr);return 0;
}
