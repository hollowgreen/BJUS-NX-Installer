#include "core.hpp"
#include <sodium.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <algorithm>
#include <sstream>
#include <memory>
namespace bjus {
using J=std::unique_ptr<json_t,void(*)(json_t*)>;
static J parse(const std::string& s){json_error_t e{}; auto p=json_loadb(s.data(),s.size(),JSON_REJECT_DUPLICATES,&e);if(!p)throw std::runtime_error("JSON invalido");return J(p,json_decref);}
static std::string str(json_t* o,const char* k) {auto v=json_object_get(o,k);if(!json_is_string(v))throw std::runtime_error(std::string("Campo invalido: ")+k);return std::string(json_string_value(v),json_string_length(v));}
static int64_t num(json_t* o,const char* k){auto v=json_object_get(o,k);if(!json_is_integer(v))throw std::runtime_error(std::string("Campo invalido: ")+k);return json_integer_value(v);}
std::string lower(std::string s){for(char& c:s)c=(char)std::tolower((unsigned char)c);return s;}
std::string trim(std::string s){auto a=s.find_first_not_of(" \r\n\t"),b=s.find_last_not_of(" \r\n\t");return a==std::string::npos?"":s.substr(a,b-a+1);}
bool hexstr(const std::string& s,size_t n){return s.size()==n&&std::all_of(s.begin(),s.end(),[](unsigned char c){return (c>='a'&&c<='f')||(c>='0'&&c<='9');});}
bool path_ok(const std::string& s){
 if(s.empty()||s.size()>220||s[0]=='/'||s.back()=='/')return false;
 for(unsigned char c:s)if(c<32||c==127||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;
 size_t start=0;for(;;){size_t end=s.find('/',start);std::string seg=s.substr(start,end-start);if(seg.empty()||seg=="."||seg==".."||seg.back()=='.'||seg.back()==' ')return false;
 const auto stem=lower(seg.substr(0,seg.find('.'))); if(stem=="con"||stem=="aux"||stem=="nul"||stem=="prn"||(stem.size()==4&&(stem.compare(0,3,"com")==0||stem.compare(0,3,"lpt")==0)&&stem[3]>='1'&&stem[3]<='9'))return false;
 if(end==std::string::npos)break;
 start=end+1;}
 return true;
}
bool scope_ok(const std::string& src){
 auto p=lower(src); auto pos=p.find_last_of('.'); auto ext=pos==std::string::npos?"":p.substr(pos);
 if(ext==".exe"||ext==".dll"||ext==".bat"||ext==".ps1"||ext==".nro"||ext==".nsp"||ext==".sys"||ext==".msi"||ext==".com"||ext==".lnk")return false;
 // Only the game's asset directories. Never replace personal saves/config or the launcher.
 static const char* roots[]={"chars/","data/","external/","font/","sound/","stages/","video/","save/mods/menuproto/"};
 for(auto root:roots)if(p.rfind(root,0)==0)return true;
 return p=="save/mods/menuproto.json"||p=="(long) guide how to play.txt"||p=="(short) controls.txt";
}
bool protected_path(const Manifest& m,const std::string& p){auto l=lower(p);for(const auto& pr:m.protectedPaths){if(pr.back()=='/'?l.rfind(pr,0)==0:l==pr)return true;}return false;}
std::string digest(const std::string& bytes){unsigned char h[crypto_hash_sha256_BYTES];char b[65];crypto_hash_sha256(h,(const unsigned char*)bytes.data(),bytes.size());sodium_bin2hex(b,sizeof b,h,sizeof h);return b;}
bool file_hash(const std::string& p,uint64_t len,const std::string& sha){
 struct stat st{};if(stat(p.c_str(),&st)||!S_ISREG(st.st_mode)||(uint64_t)st.st_size!=len)return false;
 FILE* f=fopen(p.c_str(),"rb");if(!f)return false;crypto_hash_sha256_state hs;crypto_hash_sha256_init(&hs);
 unsigned char buf[65536];uint64_t total=0;size_t n;while((n=fread(buf,1,sizeof buf,f))){crypto_hash_sha256_update(&hs,buf,n);total+=n;}
 bool ok=!ferror(f)&&total==len;fclose(f);unsigned char hash[32];char res[65];crypto_hash_sha256_final(&hs,hash);sodium_bin2hex(res,sizeof res,hash,sizeof hash);return ok&&sha==res;
}
Manifest parse_signed(const std::string& bytes,const std::string& input,const std::string& key){
 if(bytes.empty()||bytes.size()>MAX_MANIFEST)throw std::runtime_error("Tamanho de manifesto invalido");
 const auto sig=lower(trim(input));unsigned char pk[32], sg[64];if(!hexstr(key,64)||!hexstr(sig,128)||sodium_hex2bin(pk,sizeof pk,key.c_str(),key.size(),nullptr,nullptr,nullptr)||sodium_hex2bin(sg,sizeof sg,sig.c_str(),sig.size(),nullptr,nullptr,nullptr)||crypto_sign_verify_detached(sg,(const unsigned char*)bytes.data(),bytes.size(),pk)!=0)throw std::runtime_error("Assinatura do manifesto invalida");
 auto j=parse(bytes);if(num(j.get(),"format")!=1||str(j.get(),"game")!=GAME)throw std::runtime_error("Manifesto de outro jogo");
 Manifest m;m.game=GAME;m.raw=bytes;m.sig=sig;m.version=str(j.get(),"version");m.seq=num(j.get(),"seq");if(m.seq<1||m.version.empty()||m.version.size()>40||m.version.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.-_")!=std::string::npos)throw std::runtime_error("Versao invalida");
 auto prot=json_object_get(j.get(),"protect");if(!json_is_array(prot))throw std::runtime_error("Lista protect invalida");
 size_t ix;json_t* v;json_array_foreach(prot,ix,v){if(!json_is_string(v))throw std::runtime_error("protect invalido");auto p=lower(json_string_value(v));auto q=p;if(!q.empty()&&q.back()=='/')q.pop_back();if(!path_ok(q))throw std::runtime_error("Caminho protect invalido");m.protectedPaths.insert(p);}
 auto files=json_object_get(j.get(),"files");if(!json_is_array(files)||!json_array_size(files)||json_array_size(files)>30000)throw std::runtime_error("Lista de arquivos invalida");
 std::set<std::string> seen;uint64_t sum=0;
 json_array_foreach(files,ix,v){Entry e{str(v,"path"),lower(str(v,"sha256")),0}; const auto n=num(v,"size");if(n<0||(uint64_t)n>MAX_FILE||!path_ok(e.path)||!hexstr(e.sha,64))throw std::runtime_error("Arquivo inseguro: "+e.path);e.size=(uint64_t)n;if(lower(e.path).size()>=9&&lower(e.path).substr(e.path.size()-9)==".bjus-old")throw std::runtime_error("Nome de arquivo reservado");if(!seen.insert(lower(e.path)).second)throw std::runtime_error("Caminhos duplicados: "+e.path);
 if((sum+=e.size)>256ULL*1024*1024*1024)throw std::runtime_error("Manifesto excede limite de 256 GiB");
 if(scope_ok(e.path)&&!protected_path(m,e.path))m.files.emplace(lower(e.path),std::move(e));
 }
 for(auto &pair:m.files){auto p=pair.first;for(size_t i=p.find('/');i!=std::string::npos;i=p.find('/',i+1))if(seen.count(p.substr(0,i)))throw std::runtime_error("Conflito pasta/arquivo");}
 if(m.files.empty())throw std::runtime_error("Manifesto sem recursos compatíveis");
 return m;
}
Latest parse_latest(const std::string& text){
 auto j=parse(text);if(num(j.get(),"format")!=1||str(j.get(),"game")!=GAME)throw std::runtime_error("Servidor incorreto");
 Latest l{str(j.get(),"manifest"),str(j.get(),"sig"),lower(str(j.get(),"sha256")),str(j.get(),"version"),num(j.get(),"seq"),0};
 auto n=num(j.get(),"size"); if(n<=0||(uint64_t)n>MAX_MANIFEST||l.seq<1||!hexstr(l.sha,64)||!path_ok(l.manifest)||!path_ok(l.sig)||l.manifest.rfind("manifests/",0)!=0||l.sig!=l.manifest+".sig"||l.manifest.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/._-")!=std::string::npos)throw std::runtime_error("Metadados invalidos");
 l.size=(uint64_t)n;return l;
}
std::string object_url(const Entry& e){return std::string(BASE)+"objects/"+e.sha.substr(0,2)+"/"+e.sha;}
static uint64_t version_number(std::string v){
 if(v.size()&&v[0]=='v')v.erase(0,1);
 uint64_t out=0;size_t begin=0;
 for(int i=0;i<3;++i){size_t end=v.find('.',begin);
  if((i==2)!=(end==std::string::npos))return 0;
  auto part=v.substr(begin,end-begin);
  if(part.empty()||part.size()>4||part.find_first_not_of("0123456789")!=std::string::npos||(part.size()>1&&part[0]=='0'))return 0;
  out=out*10000+std::stoul(part);begin=end+1;
 }
 return out;
}
AppRelease parse_app_release(const std::string& releases,const std::string& current){
 auto j=parse(releases);if(!json_is_array(j.get()))throw std::runtime_error("Resposta do GitHub invalida");
 AppRelease best;uint64_t newest=version_number(current),newest_seen=newest;if(!newest)throw std::runtime_error("Versao atual invalida");
 size_t i,k;json_t *r,*a;
 json_array_foreach(j.get(),i,r){
  if(!json_is_false(json_object_get(r,"draft")))continue;
  try{
   auto tag=str(r,"tag_name");auto v=version_number(tag);if(!v||tag[0]!='v')continue;newest_seen=std::max(newest_seen,v);if(v<=newest)continue;
   auto assets=json_object_get(r,"assets");if(!json_is_array(assets))continue;
   json_array_foreach(assets,k,a){
    try{
     if(str(a,"name")!="BJUS.nro"||str(a,"state")!="uploaded")continue;
     auto sha=lower(str(a,"digest"));auto url=str(a,"browser_download_url");auto n=num(a,"size");
     const auto expected="https://github.com/hollowgreen/BJUS-NX-Installer/releases/download/"+tag+"/BJUS.nro";
     if(sha.rfind("sha256:",0)!=0||!hexstr(sha.substr(7),64)||url!=expected||n<0x80||n>32*1024*1024)continue;
     newest=v;best={tag.substr(1),url,sha.substr(7),(uint64_t)n};break;
    }catch(const std::exception&){}
   }
  }catch(const std::exception&){}
 }
 if(newest_seen>newest)throw std::runtime_error("Existe nova versao mas o arquivo do GitHub nao foi validado.");
 return best;
}
static uint32_t r32(const unsigned char* b){return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);}
static uint64_t r64(const unsigned char* b){return uint64_t(r32(b))|(uint64_t(r32(b+4))<<32);}
bool validate_launcher_nro(const std::string& path,const std::string& version){
 // Validate the NRO header, bounded ASET/NACP, app identity and version.
 struct stat st{};if(stat(path.c_str(),&st)||!S_ISREG(st.st_mode)||st.st_size<0x80||st.st_size>32*1024*1024)return false;
 const auto len=(uint64_t)st.st_size;FILE* f=fopen(path.c_str(),"rb");if(!f)return false;
 unsigned char h[0x80]={};bool good=false;
 if(fread(h,1,sizeof h,f)==sizeof h&&!memcmp(h+0x10,"NRO0",4)){
  uint64_t base=r32(h+0x18);unsigned char a[56]={};
  if(base>=0x80&&base<=len-sizeof a&&fseek(f,(long)base,SEEK_SET)==0&&fread(a,1,sizeof a,f)==sizeof a&&!memcmp(a,"ASET",4)){
   uint64_t off=r64(a+24),size=r64(a+32);
   if(off>=sizeof a&&off<=len-base&&size==0x4000&&size<=len-base-off){
    unsigned char buf[0x4000]={};if(fseek(f,(long)(base+off),SEEK_SET)==0&&fread(buf,1,sizeof buf,f)==sizeof buf){
     size_t n=0;while(n<512&&buf[n])++n;size_t v=0;while(v<16&&buf[0x3060+v])++v;
     good=n<512&&v<16&&std::string((char*)buf,n)=="BJUS NX - Instalador"&&std::string((char*)buf+0x3060,v)==version;
    }
   }
  }
 }
 fclose(f);return good;
}
std::string config_text(){return R"INI([Common]
Air = data/add004_zss/common.air, data/add004_zss/vp/VP_Common.air
Cmd = data/add004_zss/common.cmd, data/add004_zss/vp/VP_Common.cmd, data/add004_zss/SD_TAG/SD_tag_commands.cmd
Const = data/add004_zss/SD_TAG/SD_Common.const, data/add004_zss/SD_TAG/SD_tag_constants.const
States = external/mods/BetaResults/beta_results.zss, external/mods/AwakenFast/awaken_fast.zss
Fx = data/gofx/gofx.def, data/add004_zss/vp/VP_GOFX.def, data/add004_zss/vp/VPS_FX.def, data/add004_zss/SD_TAG/SD_tag_system.def, data/add004_zss/vp/blood/bloody!.def
Modules =
Lua = loop()

[Config]
Motif = data/system.def
System = external/script/main.lua
Players = 4
FirstRun = 0
BootLoadingMode = 2
VsScreenLoading = 0
ExplodMax = 256
AfterImageMax = 128
HelperMax = 56
ProjectileMax = 256

[Video]
GameWidth = 960
GameHeight = 540
WindowWidth = 1280
WindowHeight = 720
Fullscreen = 1
VSync = 1

[Sound]
BGMRAMBuffer = 0
MasterVolume = 100
BGMVolume = 75
)INI";}
std::string fix_config(const std::string& text){
 // Only when creating a fresh installation. Existing user's settings are not overridden.
 if(text.empty())return config_text();
 return text;
}
}
