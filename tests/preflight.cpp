#include "core.hpp"
#include "installer.hpp"
#include <curl/curl.h>
#include <sodium.h>
#include <iostream>
#include <unistd.h>
int main(){
 if(sodium_init()<0||curl_global_init(CURL_GLOBAL_DEFAULT))return 2;
 bool seen=false;try{
  bjus::Paths p("/tmp/bjus-meta-"+std::to_string(getpid()));
  bjus::sync_game(p,[](const bjus::Progress&){return true;},[&](const bjus::Progress& pr){seen=true;std::cout<<pr.phase<<": "<<pr.index<<" files, "<<pr.done<<" bytes needed; stopping before download\n";return false;},[]{return 100ULL*1024*1024*1024;},false);
 }catch(const std::exception& e){std::cout<<e.what()<<"\n";}
 curl_global_cleanup();return seen?0:1;
}
