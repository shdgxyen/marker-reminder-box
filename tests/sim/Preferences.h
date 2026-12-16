#pragma once
#include "Arduino.h"
class Preferences{
 public:
  bool begin(const char*,bool){return true;}
  size_t getBytesLength(const char*){return sim::saved.size();}
  size_t getBytes(const char*,void*p,size_t n){assert(n==sim::saved.size());memcpy(p,sim::saved.data(),n);return n;}
  size_t putBytes(const char*,const void*p,size_t n){
    if(sim::writeFail)return 0;
    sim::saved.resize(n);memcpy(sim::saved.data(),p,n);return n;
  }
};
