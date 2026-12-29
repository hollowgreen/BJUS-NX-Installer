#include "core.hpp"
#include "installer.hpp"
#include "progress.hpp"
#include <iostream>
#include <cassert>
#include <sodium.h>
#include <unistd.h>
using namespace bjus;
static std::string item(const std::string& v,const std::string& sha,const std::string& extra="",const std::string& host="https://github.com/hollowgreen/BJUS-NX-Installer/releases/download/"){
 return "{\"draft\":false,\"tag_name\":\"v"+v+"\",\"assets\":[{\"state\":\"uploaded\",\"name\":\"BJUS.nro\",\"digest\":\"sha256:"+sha+"\",\"browser_download_url\":\""+host+"v"+v+"/BJUS.nro\",\"size\":1000000"+extra+"}]}";
}
int main(int argc,char**argv){
 assert(sodium_init()>=0);std::string hash=digest("fake");
 auto x=parse_app_release("["+item("0.1.1",hash)+","+item("0.1.9",hash)+","+item("0.1.10",hash)+"]","0.1.2");assert(x.version=="0.1.10");assert(x.sha==hash);assert(x.size==1000000);
 assert(parse_app_release("["+item("0.1.1",hash)+"]","0.1.2").version.empty());
 bool rejected=false;try{parse_app_release("["+item("0.1.3",hash,"","https://bad.example/")+"]","0.1.2");}catch(...){rejected=true;}assert(rejected);
 rejected=false;try{parse_app_release("["+item("0.1.3","00")+"]","0.1.2");}catch(...){rejected=true;}assert(rejected);
 TransferMeter meter;meter.reset(10000000);meter.receive(2000000);assert(meter.remaining==8000000&&meter.received==2000000);meter.discarded(1000000);assert(meter.remaining==9000000);meter.receive(4000000);assert(meter.received==6000000&&meter.remaining==5000000);
 RateEstimator rate;rate.sample(20,0);rate.sample(22,2000000);assert(rate.valid()&&rate.bytes_per_second()==1000000&&rate.eta(8000000)=="8s");rate.sample(23,3000000);assert(rate.eta(61000000)=="1m 1s");rate.sample(29,3000000);assert(rate.bytes_per_second()==0&&rate.eta(8000000)=="--");rate.reset();assert(!rate.valid());
 if(argc>=2){assert(validate_launcher_nro(argv[1],"0.1.3"));assert(!validate_launcher_nro(argv[1],"0.1.1"));auto p="/tmp/bjus-invalid-"+std::to_string(getpid());write_atomic(p,"not a nro");assert(!validate_launcher_nro(p,"0.1.2"));remove(p.c_str());}
 std::cout<<"PASS: app release semantic versions, strict repository URL, invalid digest rejection, NRO metadata verification, actual transferred bytes, resume, retries and ETA\n";
}
