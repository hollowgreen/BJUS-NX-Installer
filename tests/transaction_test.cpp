#include "core.hpp"
#include "installer.hpp"
#include <sodium.h>
#include <cassert>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <map>
#include <unistd.h>
using namespace bjus;
static std::string hex(const unsigned char* b,size_t n){std::string h(2*n+1,'\0');sodium_bin2hex(h.data(),h.size(),b,n);h.resize(n*2);return h;}
static Manifest make_m(int seq,const std::map<std::string,std::string>& contents){
 std::string entries;for(const auto& [path,data]:contents){if(!entries.empty())entries+=",";entries+="{\"path\":\""+path+"\",\"size\":"+std::to_string(data.size())+",\"sha256\":\""+digest(data)+"\"}";}
 auto raw="{\"format\":1,\"game\":\"BEYOND JUMP ULTIMATE STARS\",\"version\":\"1.0."+std::to_string(seq)+"\",\"seq\":"+std::to_string(seq)+",\"protect\":[],\"files\":["+entries+"]}";
 unsigned char seed[32]={0},pub[32],sec[64],sig[64];crypto_sign_seed_keypair(pub,sec,seed);assert(hex(pub,32)==KEY);crypto_sign_detached(sig,nullptr,(const unsigned char*)raw.data(),raw.size(),sec);return parse_signed(raw,hex(sig,64));
}
int main(int argc,char**argv){
 assert(argc==2);assert(sodium_init()>=0);auto engine=read_file(argv[1],ENGINE_SIZE);assert(digest(engine)==ENGINE_SHA);
 auto root=std::string("/tmp/bjus-txn-")+std::to_string(getpid());Paths p(root);
 std::map<std::string,std::string> v1{{"data/system.def","system-v1"},{"data/select.def","select-v1"},{"stages/old.def","old-stage"}},v2{{"data/system.def","system-v1"},{"data/select.def","select-v2"},{"chars/test/test.def","new-character"}},v3=v2;
 v3["data/select.def"]="select-v3";
 auto m1=make_m(1,v1),m2=make_m(2,v2),m3=make_m(3,v3);
 std::map<std::string,std::string> blobs;for(auto& set:{v1,v2,v3})for(auto& [path,data]:set)blobs[digest(data)]=data;
 blobs[ENGINE_SHA]=engine;
 int fetched=0,fail_at=0;auto fetch=[&](const std::string&,const std::string& dest,uint64_t size,const std::string& sha,const Feedback&,Progress,bool){
  if(file_hash(dest,size,sha))return;
  if(fail_at>0&&fetched==fail_at)throw std::runtime_error("simulated connection loss");
  auto it=blobs.find(sha);assert(it!=blobs.end());assert(it->second.size()==size);write_atomic(dest,it->second);++fetched;
 };
 auto go=[](const Progress&){return true;};auto yes=go;auto no=[](const Progress&){return false;};
 auto disk=[](){return 2ULL*1024*1024*1024;};auto tiny=[](){return 1ULL;};
 auto throws=[&](auto fn){bool t=false;try{fn();}catch(...){t=true;}assert(t);};
 throws([&]{sync_manifest(p,m1,fetch,go,yes,tiny,false);});assert(!game_ready(p)&&fetched==0);
 fail_at=2;throws([&]{sync_manifest(p,m1,fetch,go,yes,disk,false);});assert(!game_ready(p)&&!exists_any(p.pending));assert(fetched==2);
 fail_at=0;sync_manifest(p,m1,fetch,go,yes,disk,false);assert(game_ready(p)&&fetched==4&&load_local(p).seq==1);
 assert(read_file(p.game+"/data/select.def",100)=="select-v1");
 write_atomic(p.game+"/save/config.ini","custom-player-settings");
 int before=fetched;throws([&]{sync_manifest(p,m2,fetch,go,no,disk,false);});assert(fetched==before&&game_ready(p)&&load_local(p).seq==1);
 fail_at=fetched+1;throws([&]{sync_manifest(p,m2,fetch,go,yes,disk,false);});assert(game_ready(p)&&!exists_any(p.pending)&&load_local(p).seq==1);assert(read_file(p.game+"/data/select.def",100)=="select-v1");
 fail_at=0;auto interrupt=[](const Progress& pr){return !(pr.phase=="Instalando arquivos"&&pr.index>=1);};
 throws([&]{sync_manifest(p,m2,fetch,interrupt,yes,disk,false);});assert(exists_any(p.pending)&&!game_ready(p));
 sync_manifest(p,m3,fetch,go,yes,disk,false);assert(game_ready(p)&&load_local(p).seq==2);
 assert(read_file(p.game+"/data/select.def",100)=="select-v2");assert(!exists_any(p.game+"/stages/old.def"));assert(read_file(p.game+"/save/config.ini",100)=="custom-player-settings");
 before=fetched;sync_manifest(p,m3,fetch,go,yes,disk,false);assert(fetched==before+1&&game_ready(p)&&load_local(p).seq==3);
 before=fetched;sync_manifest(p,m3,fetch,go,no,disk,false);assert(fetched==before);
 write_atomic(p.game+"/data/select.def","wrong-art");before=fetched;sync_manifest(p,m3,fetch,go,yes,disk,true);assert(fetched==before+1&&read_file(p.game+"/data/select.def",100)=="select-v3");assert(game_ready(p));
 throws([&]{sync_manifest(p,m1,fetch,go,yes,disk,false);});assert(game_ready(p)&&load_local(p).seq==3);
 std::filesystem::remove_all(root);
 std::cout<<"PASS: preflight, interrupted initial download, resume, update cancel, interruption during staging, interruption during commit, pinned recovery after new release, incremental update, no-op, repair, downgrade refusal, and personal settings preservation\n";
}
