#pragma once
#include <string>
#include "installer.hpp"
namespace bjus {
enum class ChargeState { Unknown, Unplugged, Connected, Charging };
struct BatteryState { int percent=-1; ChargeState charge=ChargeState::Unknown; };
class Ui {
public:
 void setBattery(BatteryState value);
 bool init();
 void close();
 bool graphical()const;
 bool menu(int selected,bool ready,bool pending,const std::string& version,uint64_t free,bool title,unsigned connections);
 bool progress(const Progress& p,const RateEstimator& rate);
 bool confirm(const Progress& p,uint64_t free);
 bool dialog(const std::string& title,const std::string& message);
};
}
