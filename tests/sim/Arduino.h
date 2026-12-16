#pragma once
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <array>
#include <vector>
#define CONFIG_IDF_TARGET_ESP32S3 1
constexpr int HIGH=1,LOW=0,INPUT=0,OUTPUT=1,ADC_11db=11,SERIAL_8N1=1;
namespace sim {
inline uint64_t us=0;
inline int pins[64]={},modes[64]={};
inline int dark[6]={4000,4000,4000,4000,4000,4000};
inline int airMask=0;
inline std::string commands;
inline std::vector<unsigned char> saved;
inline bool writeFail=false;
}
struct MockSerial{
  std::vector<unsigned char> messages;
  int tx=-1;
  void begin(int,int=0,int=-1,int pin=-1){tx=pin;}
  void end(){tx=-1;}
  void flush(){}
  int available(){return int(sim::commands.size());}
  int read(){int c=sim::commands[0];sim::commands.erase(0,1);return c;}
  void print(const char*){}
  void println(const char* = ""){}
  template<typename... Args> void printf(const char*,Args...){}
  void write(const uint8_t*p,size_t n){messages.insert(messages.end(),p,p+n);}
};
inline MockSerial Serial,Serial1;
inline uint32_t millis(){return sim::us/1000;}
inline void delay(unsigned ms){sim::us+=ms*1000;}
inline void delayMicroseconds(unsigned n){sim::us+=n;}
inline void pinMode(int pin,int mode){sim::modes[pin]=mode;}
inline void digitalWrite(int pin,int value){sim::pins[pin]=value;}
inline int digitalRead(int pin){return sim::pins[pin];}
inline void analogReadResolution(int r){assert(r==12);}
inline void analogSetAttenuation(int a){assert(a==11);}
inline int analogRead(int pin){
  assert(pin>=4&&pin<=9);
  int total=0;
  for(int p=10;p<=15;p++)total+=sim::pins[p];
  int slot=pin-4;
  assert(total<=1 && (total==0 || sim::pins[10+slot]));
  int delta=(sim::airMask&(1<<slot))?(3200-slot*125):125+slot*15;
  return total?std::max(0,sim::dark[slot]-delta):sim::dark[slot];
}
