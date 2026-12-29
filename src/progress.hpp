#pragma once
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <string>
namespace bjus {
// Measures only newly received bytes, regardless of how much was resumed/cached.
struct TransferMeter {
 uint64_t received=0,remaining=0;
 void reset(uint64_t r){received=0;remaining=r;}
 void receive(uint64_t n){received+=n;remaining=n>=remaining?0:remaining-n;}
 void discarded(uint64_t n){remaining+=n;}
};
class RateEstimator {
 double at_=0,rate_=0,last_change_=0;uint64_t received_=0;bool started_=false,valid_=false;
public:
 void reset(){at_=rate_=last_change_=0;received_=0;started_=valid_=false;}
 void sample(double seconds,uint64_t received){
  if(!started_||seconds<at_||received<received_){reset();started_=true;at_=last_change_=seconds;received_=received;return;}
  double dt=seconds-at_;if(dt<1.)return;
  double instant=(received-received_)/dt;
  if(received>received_)last_change_=seconds;
  if(!valid_)rate_=instant;
  else rate_=0.30*instant+0.70*rate_;
  valid_=true;at_=seconds;received_=received;
  if(rate_<1024.||seconds-last_change_>=5.)rate_=0;
 }
 bool valid()const{return valid_;}
 double bytes_per_second()const{return rate_;}
 std::string eta(uint64_t rem)const{
  if(!rem)return "0s";if(!valid_||rate_<=0)return "--";
  uint64_t sec=(uint64_t)std::min(35999999.0,std::ceil(rem/rate_));
  if(sec>=3600)return std::to_string(sec/3600)+"h "+std::to_string((sec%3600)/60)+"m";
  if(sec>=60)return std::to_string(sec/60)+"m "+std::to_string(sec%60)+"s";
  return std::to_string(sec)+"s";
 }
};
}
