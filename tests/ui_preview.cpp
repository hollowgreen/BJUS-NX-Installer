#include "ui.hpp"
#include <cassert>
#include <cstdlib>
using namespace bjus;
int main(){
 Ui ui;assert(ui.init());setenv("BJUS_UI_OUTPUT","/tmp/bjus-menu.ppm",1);
 assert(ui.menu(0,false,false,"Nao instalado",58ULL*1024*1024*1024,true,true));
 setenv("BJUS_UI_OUTPUT","/tmp/bjus-download.ppm",1);RateEstimator rate;rate.sample(1,0);rate.sample(3,15*1000000);
 Progress p={"Baixando arquivos","Modo rapido: 3 conexoes",6442450944ULL,43235548029ULL,1902,8073,100000000,36793097085ULL,true};
 assert(ui.progress(p,rate));setenv("BJUS_UI_OUTPUT","/tmp/bjus-confirm.ppm",1);assert(ui.confirm({"Atualizar aplicativo para 0.1.3","GitHub / BJUS.nro",1400000,1400000,1,1},58ULL*1024*1024*1024));
 ui.close();
}
