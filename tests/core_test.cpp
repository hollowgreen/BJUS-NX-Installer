#include "core.hpp"
#include "installer.hpp"
#include <sodium.h>
#include <cassert>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <curl/curl.h>
using namespace bjus;
static std::pair<std::string,std::string> sign(const std::string& s){unsigned char pk[32],sk[64],sig[64];char p[65],ss[129];crypto_sign_keypair(pk,sk);crypto_sign_detached(sig,nullptr,(const unsigned char*)s.data(),s.size(),sk);sodium_bin2hex(p,sizeof p,pk,32);sodium_bin2hex(ss,sizeof ss,sig,64);return {p,ss};}
static void reject(const std::string& s){auto p=sign(s);bool thrown=false;try{parse_signed(s,p.second,p.first);}catch(...){thrown=true;}assert(thrown);}
static std::string entry(const std::string& p){return "{\"path\":\""+p+"\",\"size\":3,\"sha256\":\""+digest("abc")+"\"}";}
static std::string manifest(const std::string& entries){return "{\"format\":1,\"game\":\"BEYOND JUMP ULTIMATE STARS\",\"version\":\"1.0.0\",\"seq\":1,\"protect\":[],\"files\":["+entries+"]}";}
int main(int argc,char**argv){
 assert(sodium_init()>=0);
 auto base=manifest(entry("data/system.def")+","+entry("chars/Goku/goku.cmd")+","+entry("lib/a.dll")+","+entry("save/config.ini")+","+entry("save/mods/MenuProto.json"));
 auto sig=sign(base);auto m=parse_signed(base,sig.second,sig.first);assert(m.files.size()==3);assert(m.files.count("chars/goku/goku.cmd"));assert(!m.files.count("lib/a.dll"));assert(!m.files.count("save/config.ini"));
 reject(manifest(entry("../out")));reject(manifest(entry("data/../oops")));reject(manifest(entry("data/system.def")+","+entry("data/SYSTEM.DEF")));reject(manifest(entry("data/a")+","+entry("data/a/b")));reject(manifest(entry("data/CON.txt")));reject(manifest(entry("data/file.")));reject(manifest(entry("data/a:b")));reject(manifest(entry("/etc/passwd")));
 bool bad=false;try{parse_signed(base+" ",sig.second,sig.first);}catch(...){bad=true;}assert(bad);
 assert(!path_ok("data/a\\b"));assert(!scope_ok("data/evil.exe"));assert(scope_ok("sound/effect.snd"));assert(scope_ok("stages/stage.def"));
 std::string path="/tmp/bjus-nx-unit";std::filesystem::create_directories(path);Paths pa(path);
 write_atomic(pa.game+"/data/system.def","abc");assert(file_hash(pa.game+"/data/system.def",3,digest("abc")));write_atomic(pa.game+"/data/system.def","abcd");assert(file_hash(pa.game+"/data/system.def",4,digest("abcd")));assert(!file_hash(pa.game+"/data/system.def",4,digest("abc")));
 assert(!game_ready(pa));assert(config_text().find("BGMRAMBuffer = 0")!=std::string::npos);
 if(argc==4){auto l=parse_latest(read_file(argv[1],65536));auto raw=read_file(argv[2],MAX_MANIFEST);assert(digest(raw)==l.sha);auto real=parse_signed(raw,read_file(argv[3],512));assert(real.seq==l.seq);uint64_t n=0;for(auto &p:real.files)n+=p.second.size;std::cout<<"Verified official manifest: "<<real.version<<", "<<real.files.size()<<" files, "<<n<<" bytes\n";}
 std::cout<<"All parser, integrity, allowlist and file replacement tests passed\n";
}
