// Local HTTPS fixture: user data and game content are not involved.
#include "../src/installer.cpp"
#include <sodium.h>
#include <cassert>
#include <filesystem>
#include <iostream>
int main(int argc,char** argv){
 using namespace bjus;
 // Simulate sample windows: 6 transfers outperform 3, while 10 are slower.
 AutoConnections a;assert(a.target()==3);a.observe(0,0,3);a.observe(2,100,3);a.observe(10,8100,3);assert(a.target()==6);
 a.observe(11,8100,6);a.observe(13,10000,6);a.observe(21,26000,6);assert(a.target()==10);
 a.observe(22,26000,10);a.observe(24,30000,10);a.observe(32,38000,10);assert(a.chosen()&&a.target()==6);
 AutoConnections b;b.observe(0,0,3);b.observe(2,100,3);b.observe(10,8100,3);
 b.observe(11,8100,6);b.observe(13,10000,6);b.observe(21,18000,6);
 b.observe(22,18000,10);b.observe(24,20000,10);b.observe(32,52000,10);assert(b.chosen()&&b.target()==10);
 assert(argc==2);assert(sodium_init()>=0);assert(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
 std::unique_ptr<CURL,void(*)(CURL*)> c(curl_easy_init(),curl_easy_cleanup);
 char pattern[]="/tmp/bjus-turbo-XXXXXX";const char* dir=mkdtemp(pattern);assert(dir);std::string root=dir;
 std::string payload(131072,'x'),sha=digest(payload);
 std::vector<DownloadJob> jobs;
 for(int i=0;i<24;i++){auto n=std::to_string(i);jobs.push_back({std::string(argv[1])+"/"+n,root+"/"+n,n,sha,payload.size()});}
 uint64_t total=jobs.size()*payload.size();TransferMeter meter;meter.reset(total);
 bool paused=false;try{batch_download(c.get(),jobs,[&](const Progress& p){return p.net_received<250000;},{"Baixando arquivos","",0,total,0,jobs.size()},meter,10);}catch(...){paused=true;}assert(paused);
 uint64_t remaining=0;for(auto& j:jobs){if(file_hash(j.dest,j.bytes,j.sha))continue;auto n=size_file(j.dest+".part");if(n==UINT64_MAX||n>j.bytes)n=0;remaining+=j.bytes-n;}
 assert(remaining<total);
 std::this_thread::sleep_for(std::chrono::seconds(2));
 meter.reset(remaining);
 bool ten=false,rolling=false;
 batch_download(c.get(),jobs,[&](const Progress& p){ten|=p.file.find("10 / 10 ativos")!=std::string::npos;rolling|=p.index>0&&p.index<14&&p.file.find("10 / 10 ativos")!=std::string::npos;return true;},{"Baixando arquivos","",0,total,0,jobs.size()},meter,10);
 for(auto& j:jobs){assert(file_hash(j.dest,j.bytes,j.sha));assert(!exists_file(j.dest+".part"));}
 assert(meter.remaining==0);assert(ten&&rolling);
 meter.reset(0);batch_download(c.get(),jobs,[](const Progress&){return true;},{"Baixando arquivos","",0,total,0,jobs.size()},meter,10);assert(meter.received==0);
 std::filesystem::remove_all(root);c.reset();curl_global_cleanup();
 std::cout<<"PASS: auto-tuning, rolling queue, 10 active transfers, pause/resume, SHA-256 and cached no-download path\n";
}
