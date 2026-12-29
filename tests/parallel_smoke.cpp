// Fetch three tiny non-media text definitions only; never fetch sprites or music.
#include "../src/installer.cpp"
#include <sodium.h>
#include <cassert>
#include <iostream>
#include <filesystem>
#include <unistd.h>
int main(){
 using namespace bjus;
 assert(sodium_init()>=0);assert(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
 std::unique_ptr<CURL,void(*)(CURL*)> c(curl_easy_init(),curl_easy_cleanup);
 char pattern[]="/tmp/bjus-batch-XXXXXX";const char* dir=mkdtemp(pattern);assert(dir);const std::string root=dir;
 const Entry entries[]={{"Abigail.def","19ec47d2e3c12c93e03a324279334d3541084244c6b82add32fc501bbb3c286e",287},{"Accelerator.def","02663216a2dc6dc9748f45386e60c3182e720cf03c3babc8dffb54868ec139a3",282},{"Aiorias.def","ff918131ceb13c174cc784b53fbe3d449bcc3e26e8119738950d6ee1d9182908",379}};
 std::vector<DownloadJob> jobs;
 for(auto e:entries){jobs.push_back({object_url(e),root+"/"+e.path,e.path,e.sha,e.size});}
 const uint64_t total=948;TransferMeter m;m.reset(total);
 bool paused=false;try{batch_download(c.get(),jobs,[&](const Progress& p){return !p.net_received;},{"Baixando arquivos","",0,total,0,3},m,3);}catch(...){paused=true;}assert(paused);
 uint64_t remaining=0;for(auto& j:jobs){if(file_hash(j.dest,j.bytes,j.sha))continue;auto n=size_file(j.dest+".part");if(n==UINT64_MAX||n>j.bytes)n=0;remaining+=j.bytes-n;}
 m.reset(remaining);batch_download(c.get(),jobs,[](const Progress&){return true;},{"Baixando arquivos","",0,total,0,3},m,3);
 for(auto& j:jobs){assert(file_hash(j.dest,j.bytes,j.sha));assert(!exists_file(j.dest+".part"));}
 assert(m.remaining==0);m.reset(0);batch_download(c.get(),jobs,[](const Progress&){return true;},{"Baixando arquivos","",0,total,0,3},m,3);assert(m.received==0);
 std::filesystem::remove_all(root);c.reset();curl_global_cleanup();
 std::cout<<"PASS: 3 parallel HTTPS text files, pause/resume, SHA-256 and cached no-download path\n";
}
