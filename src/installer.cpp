#include "installer.hpp"
#include <curl/curl.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <memory>
#include <algorithm>
#include <chrono>
#include <thread>
namespace bjus {
Paths::Paths(std::string dir):root(std::move(dir)),game(root+"/game"),stage(root+"/download"),state(root+"/installed.manifest"),pending(root+"/install.pending"),engine(game+"/ikemen.nro"){}
static bool regular(const std::string& p,struct stat& st){return stat(p.c_str(),&st)==0&&S_ISREG(st.st_mode);}
bool exists_file(const std::string& p){struct stat st{};return regular(p,st);}
bool exists_any(const std::string& p){struct stat st{};return !stat(p.c_str(),&st);}
uint64_t size_file(const std::string& p){struct stat st{};return regular(p,st)?(uint64_t)st.st_size:UINT64_MAX;}
static std::string parent(const std::string& p){return p.substr(0,p.rfind('/'));}
void make_dirs(const std::string& p){
 if(p.empty()||p=="sdmc:"||p=="/"||p==".")return;
 struct stat st{};if(!stat(p.c_str(),&st)){if(!S_ISDIR(st.st_mode))throw std::runtime_error("Caminho ocupado: "+p);return;}
 if(errno!=ENOENT)throw std::runtime_error("Nao foi possivel validar "+p);
 if(p.find('/')!=std::string::npos)make_dirs(parent(p));
 if(mkdir(p.c_str(),0777)&&errno!=EEXIST)throw std::runtime_error("Nao foi possivel criar "+p);
 if(stat(p.c_str(),&st)||!S_ISDIR(st.st_mode))throw std::runtime_error("Pasta invalida: "+p);
}
std::string read_file(const std::string& p,size_t max){
 auto n=size_file(p);if(n==UINT64_MAX||n>max)throw std::runtime_error("Arquivo ausente/invalido: "+p);
 FILE* f=fopen(p.c_str(),"rb");if(!f)throw std::runtime_error("Falha de leitura: "+p);
 std::string s((size_t)n,'\0');auto got=fread(s.data(),1,s.size(),f);bool ok=got==s.size()&&!ferror(f);fclose(f);if(!ok)throw std::runtime_error("Leitura incompleta: "+p);return s;
}
static void durable_close(FILE* f,const std::string& p){
 int e=fflush(f);if(!e){int fd=fileno(f); if(fd>=0 && fsync(fd) && errno!=EINVAL && errno!=ENOSYS)e=-1;}
 if(fclose(f))e=-1;
 if(e)throw std::runtime_error("Falha ao gravar: "+p);
}
static void replace_file(const std::string& from,const std::string& to){
 make_dirs(parent(to));const std::string old=to+".bjus-old";
 if(exists_any(to)&&!exists_file(to))throw std::runtime_error("Destino nao e arquivo: "+to);
 // Recover an interrupted replacement. Retain the old file until the new one is in place.
 if(exists_file(old)&&!exists_file(to)){if(rename(old.c_str(),to.c_str()))throw std::runtime_error("Falha recuperando "+to);}
 if(exists_file(old)&&exists_file(to)&&remove(old.c_str()))throw std::runtime_error("Falha limpando temporario "+old);
 bool had=exists_file(to);
 if(had&&rename(to.c_str(),old.c_str()))throw std::runtime_error("Falha guardando "+to);
 if(rename(from.c_str(),to.c_str())){if(had)rename(old.c_str(),to.c_str());throw std::runtime_error("Falha instalando "+to);}
 if(had&&remove(old.c_str()))throw std::runtime_error("Falha removendo temporario "+old);
}
void write_atomic(const std::string& path,const std::string& bytes){
 make_dirs(parent(path));auto tmp=path+".tmp";FILE* f=fopen(tmp.c_str(),"wb");if(!f)throw std::runtime_error("Falha de escrita: "+tmp);
 if(fwrite(bytes.data(),1,bytes.size(),f)!=bytes.size()){fclose(f);throw std::runtime_error("Sem espaco para "+tmp);}
 durable_close(f,tmp);replace_file(tmp,path);
}
static Manifest load_record(const std::string& file){
 auto data=read_file(file,MAX_MANIFEST+129);if(data.size()<130||data[128]!='\n')throw std::runtime_error("Registro local invalido");
 return parse_signed(data.substr(129),data.substr(0,128));
}
Manifest load_local(const Paths& p){return load_record(p.state);}
bool game_ready(const Paths& p){
 try {if(exists_any(p.pending)||!exists_file(p.engine)||!exists_file(p.game+"/data/system.def")||!exists_file(p.game+"/data/select.def"))return false;load_local(p);return true;}catch(...){return false;}
}
struct Transfer { std::string text; FILE* file=nullptr; uint64_t limit=0, written=0; Progress progress; const Feedback* feedback=nullptr; bool cancelled=false;TransferMeter* meter=nullptr;};
static size_t recv_data(char* ptr,size_t size,size_t n,void* arg){
 auto& t=*static_cast<Transfer*>(arg);if(size&&n>SIZE_MAX/size)return 0;size_t bytes=size*n;if(bytes>t.limit-t.written)return 0;
 if(t.file){if(fwrite(ptr,1,bytes,t.file)!=bytes)return 0;}else t.text.append(ptr,bytes);
 t.written+=bytes;if(t.file&&t.meter)t.meter->receive(bytes);return bytes;
}
static int transfer_progress(void* a,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t){
 auto& t=*static_cast<Transfer*>(a);(void)total;(void)now;
 Progress pr=t.progress;pr.done+=t.written;if(t.meter){pr.net_stats=true;pr.net_received=t.meter->received;pr.net_remaining=t.meter->remaining;}if(t.feedback&&!(*t.feedback)(pr)){t.cancelled=true;return 1;}return 0;
}
static void configure_http(CURL* c,const std::string& url,Transfer& t,uint64_t offset,bool redirects,bool head=false){
 curl_easy_reset(c);curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);
 curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
#ifdef BJUS_TEST_CA
 curl_easy_setopt(c,CURLOPT_CAINFO,BJUS_TEST_CA);
#endif
 curl_easy_setopt(c,CURLOPT_PROTOCOLS,(long)CURLPROTO_HTTPS);
 curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,(long)CURLPROTO_HTTPS);curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,redirects?1L:0L);curl_easy_setopt(c,CURLOPT_MAXREDIRS,5L);
 curl_easy_setopt(c,CURLOPT_USERAGENT,"BJUS-NX-Installer/0.1.4");curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
 curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,15L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,1024L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,45L);
 curl_easy_setopt(c,CURLOPT_FAILONERROR,1L);
 if(t.file)curl_easy_setopt(c,CURLOPT_BUFFERSIZE,128L*1024L);curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,recv_data);curl_easy_setopt(c,CURLOPT_WRITEDATA,&t);
 curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,transfer_progress);curl_easy_setopt(c,CURLOPT_XFERINFODATA,&t);
 if(offset)curl_easy_setopt(c,CURLOPT_RESUME_FROM_LARGE,(curl_off_t)offset);
 if(!t.file&&!head)curl_easy_setopt(c,CURLOPT_TIMEOUT,30L);
 if(head)curl_easy_setopt(c,CURLOPT_NOBODY,1L);
 }
static CURLcode http(CURL* c,const std::string& url,Transfer& t,long& status,uint64_t offset,bool redirects,bool head=false){
 configure_http(c,url,t,offset,redirects,head);CURLcode res=curl_easy_perform(c);curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status);return res;
}
static std::string get(CURL* c,const std::string& url,size_t max,const Feedback& cb){
 Transfer t;t.limit=max;t.progress={"Verificando servidor","",0,0,0,0};t.feedback=&cb;long code=0;auto r=http(c,url,t,code,0,false);if(t.cancelled)throw std::runtime_error("Operacao cancelada.");
 if(r!=CURLE_OK||code!=200||t.text.empty())throw std::runtime_error("Nao foi possivel ler metadados (HTTP "+std::to_string(code)+"): "+curl_easy_strerror(r));
 return t.text;
}
static Manifest remote(CURL* c,const Feedback& cb){
 auto l=parse_latest(get(c,std::string(BASE)+"latest.json",65536,cb));
 auto b=get(c,std::string(BASE)+l.manifest,(size_t)l.size,cb);
 if(b.size()!=l.size||digest(b)!=l.sha)throw std::runtime_error("Hash do manifesto nao confere");
 auto m=parse_signed(b,get(c,std::string(BASE)+l.sig,512,cb));
 if(m.version!=l.version||m.seq!=l.seq)throw std::runtime_error("Versao inconsistente no servidor");
 return m;
}
static void download_one(CURL* c,const std::string& url,const std::string& dest,uint64_t bytes,const std::string& sha,const Feedback& cb,Progress pr,bool redirects,TransferMeter* meter=nullptr){
 if(file_hash(dest,bytes,sha))return;
 if(bytes==0){if(sha!=digest(""))throw std::runtime_error("Hash invalido para arquivo vazio");write_atomic(dest,"");return;}
 make_dirs(parent(dest));std::string part=dest+".part";
 for(int attempt=0;attempt<3;++attempt){
  uint64_t offset=size_file(part);if(offset==UINT64_MAX)offset=0;
  if(offset>=bytes){if(file_hash(part,bytes,sha)){replace_file(part,dest);return;}if(exists_file(part)&&remove(part.c_str()))throw std::runtime_error("Nao foi possivel limpar arquivo parcial");if(meter&&offset==bytes)meter->discarded(offset);offset=0;}
  Transfer t;t.limit=bytes-offset;t.progress=pr;t.progress.done+=offset;t.feedback=&cb;t.meter=meter;t.file=fopen(part.c_str(),offset?"ab":"wb");if(!t.file)throw std::runtime_error("Nao foi possivel criar arquivo parcial");
  long code=0;auto res=http(c,url,t,code,offset,redirects);durable_close(t.file,part);
  if(t.cancelled)throw std::runtime_error("Download pausado. Retome pela opcao Atualizar.");
  if(res==CURLE_OK&&code==(offset?206:200)&&file_hash(part,bytes,sha)){replace_file(part,dest);return;}
  // A range request that returns a full body must not be appended.
  if(offset&&code!=206){auto discarded=size_file(part);if(remove(part.c_str()))throw std::runtime_error("Erro limpando parcial");if(meter&&discarded!=UINT64_MAX)meter->discarded(discarded);}
  else if(size_file(part)==bytes&&!file_hash(part,bytes,sha)){if(remove(part.c_str()))throw std::runtime_error("Erro limpando arquivo invalido");if(meter)meter->discarded(bytes);}
  if(code==429||code==503)throw std::runtime_error("Servidor limitou as conexoes. Aguarde e retome.");
  if(code==404||code==403)throw std::runtime_error("Arquivo nao disponivel no servidor: "+pr.file+" (HTTP "+std::to_string(code)+")");
  if(!cb(pr))throw std::runtime_error("Download pausado.");
  if(attempt==2)throw std::runtime_error("Falha de rede ou integridade: "+pr.file+" (HTTP "+std::to_string(code)+", "+curl_easy_strerror(res)+")");
 }
}
// Keep the pool busy: replace each completed transfer immediately instead
// of waiting for the largest file in a fixed batch. All writes remain on the
// UI thread; every completed file is flushed and SHA-256 verified.
static void batch_download(CURL* fallback,const std::vector<DownloadJob>& jobs,const Feedback& cb,Progress start,TransferMeter& meter,unsigned wanted){
 const bool automatic=wanted==0;
 const unsigned limit=automatic?10u:std::max(1u,std::min(10u,wanted));
 AutoConnections tuner;
 auto target=[&](){return automatic?tuner.target():limit;};
 if(limit==1){for(const auto& j:jobs){start.file=j.path;++start.index;download_one(fallback,j.url,j.dest,j.bytes,j.sha,cb,start,false,&meter);start.done+=j.bytes;}return;}
 std::unique_ptr<CURLM, CURLMcode(*)(CURLM*)> multi(curl_multi_init(),curl_multi_cleanup);
 if(!multi){batch_download(fallback,jobs,cb,start,meter,1);return;}
 curl_multi_setopt(multi.get(),CURLMOPT_MAX_TOTAL_CONNECTIONS,(long)limit);
 curl_multi_setopt(multi.get(),CURLMOPT_MAX_HOST_CONNECTIONS,(long)limit);
 struct Slot{const DownloadJob* job=nullptr;CURL* easy=nullptr;Transfer transfer;uint64_t offset=0;bool active=false;std::string part;};
 std::vector<Slot> pool(limit);
 std::vector<DownloadJob> retry;
 size_t next=0,finished=start.index;uint64_t done=start.done;
 bool degraded=false;
 auto close=[&](Slot& s){
  if(s.easy){if(s.active)curl_multi_remove_handle(multi.get(),s.easy);s.active=false;curl_easy_cleanup(s.easy);s.easy=nullptr;}
  if(s.transfer.file){FILE* f=s.transfer.file;s.transfer.file=nullptr;durable_close(f,s.part);}
 };
 auto discard_bad_range=[&](Slot& s,long code){
  if(s.offset&&code&&code!=206&&exists_file(s.part)){auto n=size_file(s.part);if(remove(s.part.c_str()))throw std::runtime_error("Falha limpando parcial invalido");if(n!=UINT64_MAX)meter.discarded(n);}
 };
 auto report=[&](){
  size_t active=0;uint64_t bytes=done;
  for(auto& s:pool)if(s.job){if(s.active)++active;bytes+=std::min(s.job->bytes,s.offset+s.transfer.written);}
  if(automatic)tuner.observe(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(),meter.received,(unsigned)active);
  Progress pr=start;pr.file=automatic?std::string(tuner.chosen()?"Auto (otimizado): ":"Auto (testando): ")+std::to_string(active)+" ativos / alvo "+std::to_string(target()):std::string(limit==10?"Turbo: ":"Rapido: ")+std::to_string(active)+" / "+std::to_string(limit)+" ativos";pr.done=bytes;pr.index=finished;
  pr.net_stats=true;pr.net_received=meter.received;pr.net_remaining=meter.remaining;
  if(!cb(pr))throw std::runtime_error("Download pausado. Retome pelo menu Atualizar.");
 };
 auto finish=[&](Slot& s){done+=s.job->bytes;++finished;s=Slot{};};
 try{
  for(;;){
   // Only free slots are filled, including holes from zero-byte or cached files.
   for(auto& s:pool)while(!s.job&&next<jobs.size()&&!degraded&&std::count_if(pool.begin(),pool.end(),[](const Slot& x){return x.job!=nullptr;})<target()){
    s.job=&jobs[next++];const auto& j=*s.job;
    if((next%8)==1)report();
    if(file_hash(j.dest,j.bytes,j.sha)){finish(s);continue;}
    if(!j.bytes){if(j.sha!=digest(""))throw std::runtime_error("Hash de arquivo vazio invalido");write_atomic(j.dest,"");finish(s);continue;}
    make_dirs(parent(j.dest));s.part=j.dest+".part";s.offset=size_file(s.part);if(s.offset==UINT64_MAX)s.offset=0;
    if(s.offset>=j.bytes){if(file_hash(s.part,j.bytes,j.sha)){replace_file(s.part,j.dest);finish(s);continue;}if(exists_file(s.part)&&remove(s.part.c_str()))throw std::runtime_error("Falha limpando parcial");if(s.offset==j.bytes)meter.discarded(s.offset);s.offset=0;}
    s.easy=curl_easy_init();if(!s.easy){degraded=true;break;}
    s.transfer.limit=j.bytes-s.offset;s.transfer.meter=&meter;s.transfer.file=fopen(s.part.c_str(),s.offset?"ab":"wb");if(!s.transfer.file)throw std::runtime_error("Nao foi possivel abrir parcial");
    // Larger stdio buffers reduce microSD write calls during concurrent I/O.
    setvbuf(s.transfer.file,nullptr,_IOFBF,128*1024);
    configure_http(s.easy,j.url,s.transfer,s.offset,false);
    if(curl_multi_add_handle(multi.get(),s.easy)!=CURLM_OK){degraded=true;break;}s.active=true;
   }
   if(degraded)break;
   report();
   if(next==jobs.size()&&std::none_of(pool.begin(),pool.end(),[](const Slot& s){return s.job!=nullptr;}))break;
   int running=0;if(curl_multi_perform(multi.get(),&running)!=CURLM_OK){degraded=true;break;}
   int left=0;bool completed=false;
   while(auto* msg=curl_multi_info_read(multi.get(),&left)){
    if(msg->msg!=CURLMSG_DONE)continue;
    for(auto& s:pool)if(s.easy==msg->easy_handle){
     // Copy the CURL message before removing the easy handle.
     auto result=msg->data.result;long code=0;curl_easy_getinfo(s.easy,CURLINFO_RESPONSE_CODE,&code);close(s);
     const auto& j=*s.job;
     if(result==CURLE_OK&&code==(s.offset?206:200)&&file_hash(s.part,j.bytes,j.sha)){replace_file(s.part,j.dest);finish(s);}
     else{
      discard_bad_range(s,code);
      if(code==429||code==503)throw std::runtime_error("Servidor limitou as conexoes. Aguarde e retome no modo Rapido ou Normal.");
      if(code==403||code==404)throw std::runtime_error("Arquivo indisponivel: "+j.path+" (HTTP "+std::to_string(code)+")");
      // A transport/hash error retains partials and reduces pressure rather
      // than bombarding a failing server with more connections.
      degraded=true;break;
     }
     completed=true;break;
    }
    if(degraded)break;
   }
   if(degraded)break;
   if(completed)continue; // refill immediately, even when one large file remains
   report();
   int activity=0;if(curl_multi_wait(multi.get(),nullptr,0,100,&activity)!=CURLM_OK){degraded=true;break;}
   if(!activity)std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  if(degraded){
   for(auto& s:pool)if(s.job){long code=0;if(s.easy)curl_easy_getinfo(s.easy,CURLINFO_RESPONSE_CODE,&code);close(s);discard_bad_range(s,code);retry.push_back(*s.job);s=Slot{};}
   retry.insert(retry.end(),jobs.begin()+next,jobs.end());
   start.done=done;start.index=finished;start.file="Conexao instavel: reduzindo velocidade";
   if(!cb(start))throw std::runtime_error("Download pausado.");
   batch_download(fallback,retry,cb,start,meter,limit>3?3:1);
  }
 }catch(...){for(auto& s:pool)if(s.job){long code=0;if(s.easy)curl_easy_getinfo(s.easy,CURLINFO_RESPONSE_CODE,&code);try{close(s);discard_bad_range(s,code);}catch(...){} }throw;}
}
static bool same(const Entry& a,const Entry& b){return a.path==b.path&&a.sha==b.sha&&a.size==b.size;}
void sync_manifest(const Paths& p,const Manifest& target,const Fetch& fetch,const Feedback& cb,const Confirm& confirm,const std::function<uint64_t()>& free_bytes,bool repair,const BatchFetch& batch){
 make_dirs(p.root);make_dirs(p.game);make_dirs(p.stage);
 Manifest old;if(exists_file(p.state)){try{old=load_local(p);}catch(...){}}
 const bool pending=exists_any(p.pending);
 auto m=pending?load_record(p.pending):target;
 if(old.seq>m.seq)throw std::runtime_error("Servidor anunciou uma versao anterior; recusado.");
 std::vector<Entry> plan;uint64_t required=0,all=0;size_t checked=0;
 for(const auto& [k,e]:m.files){const auto dst=p.game+"/"+e.path;auto it=old.files.find(k);
  bool unchanged=!repair&&!pending&&it!=old.files.end()&&same(it->second,e)&&size_file(dst)==e.size;
  if(!unchanged && (size_file(dst)==e.size))unchanged=file_hash(dst,e.size,e.sha);
  if(unchanged&&pending&&exists_file(dst+".bjus-old")&&remove((dst+".bjus-old").c_str()))throw std::runtime_error("Falha limpando temporario: "+dst);
  if(!unchanged){plan.push_back(e);all+=e.size;auto part=p.stage+"/"+e.path; if(!file_hash(part,e.size,e.sha)) {auto partial=size_file(part+".part");if(partial==UINT64_MAX||partial>e.size)partial=0;required+=e.size-partial;}}
  if((++checked%20)==0&&!cb({"Conferindo arquivos",e.path,checked,m.files.size(),checked,m.files.size()}))throw std::runtime_error("Operacao cancelada");
 }
 const bool engine_needed=!file_hash(p.engine,ENGINE_SIZE,ENGINE_SHA);
 if(engine_needed){all+=ENGINE_SIZE;if(!file_hash(p.stage+"/engine.nro",ENGINE_SIZE,ENGINE_SHA)){auto part=size_file(p.stage+"/engine.nro.part");if(part==UINT64_MAX||part>ENGINE_SIZE)part=0;required+=ENGINE_SIZE-part;}}
 if(!pending&&plan.empty()&&!engine_needed&&old.seq==m.seq&&exists_file(p.game+"/save/config.ini")&&exists_file(p.game+"/save/mods/LowMemory.json")){cb({"Pronto","Ja esta atualizado",0,0,0,0});return;}
 if(required+32*1024*1024ULL>free_bytes())throw std::runtime_error("Espaco insuficiente no microSD (precisa de "+std::to_string((required+1073741823)/1073741824)+" GiB livres).");
 if(!confirm({"Versao "+m.version,"Arquivos a baixar ou instalar",required,all,plan.size()+(engine_needed?1:0),m.files.size()}))throw std::runtime_error("Operacao cancelada.");
 uint64_t done=0;size_t ix=0,count=plan.size()+(engine_needed?1:0);
 if(engine_needed){Progress pr={"Baixando motor","Ikemen NX 0.3.0",done,all,ix+1,count};fetch(ENGINE_URL,p.stage+"/engine.nro",ENGINE_SIZE,ENGINE_SHA,cb,pr,true);done+=ENGINE_SIZE;++ix;}
 if(batch){std::vector<DownloadJob> jobs;for(const auto& e:plan)jobs.push_back({object_url(e),p.stage+"/"+e.path,e.path,e.sha,e.size});
  batch(jobs,cb,{"Baixando arquivos","",done,all,ix,count});done=all;ix=count;
 }else for(const auto& e:plan){Progress pr={"Baixando arquivos",e.path,done,all,++ix,count};if(!cb(pr))throw std::runtime_error("Download pausado.");
  fetch(object_url(e),p.stage+"/"+e.path,e.size,e.sha,cb,pr,false);done+=e.size;}
 // All downloads are verified before changing the installed game.
 if(!cb({"Preparando instalacao","",done,all,count,count}))throw std::runtime_error("Instalacao pausada");
 if(!pending)write_atomic(p.pending,m.sig+"\n"+m.raw);
 if(engine_needed)replace_file(p.stage+"/engine.nro",p.engine);
 ix=0;for(const auto& e:plan){if(!cb({"Instalando arquivos",e.path,ix,plan.size(),ix,plan.size()}))throw std::runtime_error("Instalacao interrompida; retome pelo menu Atualizar.");replace_file(p.stage+"/"+e.path,p.game+"/"+e.path);++ix;}
 // Remove only previously managed files that are obsolete and still match the original publisher hash.
 for(const auto& [k,e]:old.files){if(m.files.find(k)==m.files.end()&&!protected_path(m,e.path)){const auto dst=p.game+"/"+e.path;if(file_hash(dst,e.size,e.sha)&&remove(dst.c_str()))throw std::runtime_error("Nao foi possivel limpar arquivo obsoleto: "+e.path);}}
 // Configuration is generated once, not shipped from the PC. Never overwrite user settings on update.
 auto cfg=p.game+"/save/config.ini";if(!exists_file(cfg))write_atomic(cfg,config_text());
 const auto low=p.game+"/save/mods/LowMemory.json";if(!exists_file(low))write_atomic(low,"{\"enabled\": true}\n");
 write_atomic(p.state,m.sig+"\n"+m.raw);
 if(remove(p.pending.c_str()))throw std::runtime_error("Instalacao concluida, mas marcador permanece; execute Atualizar.");
 cb({"Pronto","Versao "+m.version,all,all,count,count});
}
void sync_game(const Paths& p,const Feedback& cb,const Confirm& confirm,const std::function<uint64_t()>& free_bytes,bool repair,unsigned connections){
 std::unique_ptr<CURL,void(*)(CURL*)> c(curl_easy_init(),curl_easy_cleanup);if(!c)throw std::runtime_error("Rede indisponivel");
 auto m=exists_any(p.pending)?load_record(p.pending):remote(c.get(),cb);
 TransferMeter meter; bool begun=false;
 Feedback report=[&](const Progress& pr){auto out=pr;if(begun&&(pr.phase=="Baixando arquivos"||pr.phase=="Baixando motor")){out.net_stats=true;out.net_received=meter.received;out.net_remaining=meter.remaining;}return cb(out);};
 Confirm ask=[&](const Progress& pr){const bool ok=confirm(pr);if(ok){meter.reset(pr.done);begun=true;}return ok;};
 Fetch f=[&](const std::string& url,const std::string& dest,uint64_t bytes,const std::string& sha,const Feedback& fb,Progress pr,bool redirects){download_one(c.get(),url,dest,bytes,sha,fb,pr,redirects,&meter);};
 BatchFetch batch=[&](const std::vector<DownloadJob>& jobs,const Feedback& fb,Progress pr){batch_download(c.get(),jobs,fb,pr,meter,connections);};
 sync_manifest(p,m,f,report,ask,free_bytes,repair,batch);
}

bool update_launcher(const Paths& p,const std::string& current,const Feedback& cb,const Confirm& confirm,const std::function<uint64_t()>& free_bytes){
 const auto target=p.root+"/BJUS.nro";
 if(!validate_launcher_nro(target,current))throw std::runtime_error("Abra a versao atual em /switch/BJUS/BJUS.nro antes de atualizar.");
 std::unique_ptr<CURL,void(*)(CURL*)> c(curl_easy_init(),curl_easy_cleanup);if(!c)throw std::runtime_error("Rede indisponivel");
 AppRelease rel;try{rel=parse_app_release(get(c.get(),APP_REPO,2*1024*1024,cb),current);}
 catch(const std::exception& e){
  if(std::string(e.what()).find("cancelada")!=std::string::npos)throw;
  rel=parse_app_release(get(c.get(),APP_FALLBACK,128*1024,cb),current);
 }
 if(rel.version.empty())return false;
 if(rel.size+2*1024*1024ULL>free_bytes())throw std::runtime_error("Espaco insuficiente para atualizar o aplicativo.");
 if(!confirm({"Atualizar aplicativo para "+rel.version,"GitHub / BJUS.nro",rel.size,rel.size,1,1}))throw std::runtime_error("Atualizacao cancelada.");
 const auto tmp=p.root+"/app-update.nro"; TransferMeter meter; auto existing=size_file(tmp+".part");meter.reset(existing<rel.size?rel.size-existing:rel.size);
 download_one(c.get(),rel.url,tmp,rel.size,rel.sha,cb,{"Baixando aplicativo","BJUS.nro",0,rel.size,1,1},true,&meter);
 if(!file_hash(tmp,rel.size,rel.sha)||!validate_launcher_nro(tmp,rel.version))throw std::runtime_error("NRO baixado invalido: nada foi substituido.");
 if(!cb({"Preparando aplicativo","",rel.size,rel.size,1,1}))throw std::runtime_error("Atualizacao pausada.");
 replace_file(tmp,target);return true;
}

}
