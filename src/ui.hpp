#pragma once
#include <string>
#include "installer.hpp"
namespace bjus {
class Ui {
public:
 bool init();
 void close();
 bool graphical()const;
 bool menu(int selected,bool ready,bool pending,const std::string& version,uint64_t free,bool title,unsigned connections);
 bool progress(const Progress& p,const RateEstimator& rate);
 bool confirm(const Progress& p,uint64_t free);
 bool dialog(const std::string& title,const std::string& message);
};
}
