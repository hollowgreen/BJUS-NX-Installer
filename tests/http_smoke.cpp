// Non-media network smoke test: one 287-byte text definition, not a game download.
#include "../src/installer.cpp"
#include <sodium.h>
#include <cassert>
#include <iostream>
#include <unistd.h>
int main(){
 using namespace bjus;
 assert(sodium_init()>=0);
 assert(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
 std::unique_ptr<CURL,void(*)(CURL*)> c(curl_easy_init(),curl_easy_cleanup);
 Entry fixture{"chars/Abigail/Abigail.def","19ec47d2e3c12c93e03a324279334d3541084244c6b82add32fc501bbb3c286e",287};
 auto path="/tmp/bjus-net-"+std::to_string(getpid());
 // Seed a partial file with just a small range from a non-media text definition.
 auto url=object_url(fixture);curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str());
 curl_easy_setopt(c.get(),CURLOPT_RANGE,"0-99");curl_easy_setopt(c.get(),CURLOPT_SSL_VERIFYPEER,1L);
 curl_easy_setopt(c.get(),CURLOPT_SSL_VERIFYHOST,2L);Transfer t;t.limit=100;
 curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,recv_data);curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&t);
 auto r=curl_easy_perform(c.get());long code=0;curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&code);
 if(r!=CURLE_OK||code!=206||t.text.size()!=100){std::cerr<<"Range probe unavailable: HTTP "<<code<<"\n";return 1;}
 write_atomic(path+".part",t.text);
 download_one(c.get(),url,path,fixture.size,fixture.sha,[](const Progress&){return true;},{"Test","",0,287,1,1},false);
 assert(file_hash(path,fixture.size,fixture.sha));assert(!exists_file(path+".part"));remove(path.c_str());
 std::cout<<"PASS: HTTPS range-resume and SHA-256 for small non-media definition\n";
 c.reset();curl_global_cleanup();
}
