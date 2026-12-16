#pragma once
#include "Arduino.h"
constexpr int NEO_GRB=3,NEO_KHZ800=1;
class Adafruit_NeoPixel{
 public:
  uint32_t rgb[6]={};
  Adafruit_NeoPixel(int n,int pin,int){assert(n==6&&pin==1);}
  void begin(){}
  void show(){}
  void clear(){for(auto&v:rgb)v=0;}
  void setPixelColor(int i,uint32_t color){assert(i>=0&&i<6);rgb[i]=color;}
  uint32_t Color(unsigned r,unsigned g,unsigned b){return (r<<16)+(g<<8)+b;}
};
