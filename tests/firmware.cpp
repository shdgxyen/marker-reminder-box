#include "../firmware/MarkerBox/MarkerBox.ino"
#include <iostream>

void send(const char* lineIn){
  sim::commands=std::string(lineIn)+"\r\n";loop();assert(sim::commands.empty());
}
void advance(unsigned t){
  const auto start=millis();
  do loop();while(millis()-start<t);
}
void restart(){
  cfg=Settings{};setup();advance(50);
}
void swMask(int empty){
  for(int i=0;i<6;i++)sim::pins[4+i]=(empty&(1<<i))?LOW:HIGH;
}
int main(){
  setup();assert(cfg.mode==UNSET);
  swMask(0);send("sw2");advance(100);
  assert(cfg.count==2 && cfg.mode==SW && state.missing==0);
  swMask(0x3c);advance(200);assert(state.missing==0);
  send("SW6");swMask(0);advance(120);assert(state.missing==0);
  advance(2600);
  swMask(2);advance(170);assert(state.first==2 && !state.alarm);
  swMask(18);advance(370);
  assert(state.alarm && state.first==2 && sim::pins[2] && pixels.rgb[1] && !pixels.rgb[4]);
#if ENABLE_DFPLAYER
  assert(Serial1.tx==10 && Serial1.messages.size()>=20);
  assert(Serial1.messages[Serial1.messages.size()-7]==0x12);
#endif
  advance(260);assert(!sim::pins[2]);
  swMask(16);advance(80);assert(!state.alarm && state.first==16 && !pixels.rgb[1]);
  send("MUTE");swMask(48);advance(380);assert(state.alarm && !sim::pins[2]);
  restart();assert(cfg.mode==SW && cfg.mute && state.first==48);
  send("SOUND");send("IR2");
  assert(!cfg.calibrated&&!cfg.mute);
#if ENABLE_DFPLAYER
  assert(Serial1.tx==16);
#endif
  sim::airMask=3;send("F");assert(!cfg.calibrated);
  send("E");assert(waitingPens);send("F");assert(!cfg.calibrated&&waitingPens);
  sim::airMask=0;send("F");assert(cfg.calibrated);
  send("IR6");assert(!cfg.calibrated && cfg.mode==IR);
  sim::airMask=63;send("E");sim::airMask=0;send("F");
  assert(cfg.calibrated);const auto original=sim::saved;
  restart();assert(cfg.mode==IR&&cfg.count==6&&cfg.calibrated);
  sim::airMask=4;advance(110);sim::airMask=5;advance(400);
  assert(state.first==4 && state.alarm && pixels.rgb[2]);
  sim::airMask=1;advance(120);assert(!state.alarm&&state.first==1);
  sim::dark[1]=200;advance(235);
  assert(faults==2 && !sim::pins[2]);
  sim::dark[1]=4000;advance(70);assert(faults==0 && !state.alarm);
  sim::airMask=0;send("E");assert(needReset && sim::saved==original);
  send("RUN");advance(150);assert(!needReset && !state.missing);
  sim::airMask=63;send("E");sim::airMask=2;send("F");
  assert(waitingPens && sim::saved==original);
  send("RUN");advance(100);assert(state.missing==2);
  sim::writeFail=true;send("SW6");assert(cfg.mode==IR);sim::writeFail=false;
  send("TEST");advance(110);assert(testing && pixels.rgb[0]);advance(1750);assert(!testing);
  sim::saved.back()^=0x1;restart();assert(cfg.mode==UNSET&&!state.alarm);
  std::cout<<"Firmware simulation passed: flash settings, scan, calibration, buzzer, LED, DFPlayer="<<ENABLE_DFPLAYER<<"\n";
}
