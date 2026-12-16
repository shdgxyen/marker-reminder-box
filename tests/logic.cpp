#include "../firmware/MarkerBox/Logic.h"
#include <cassert>
#include <iostream>
#include <random>
#include <deque>
using namespace marker;
int main(){
  int pairs=0,transitions=0;
  for(uint8_t n: {2,6}){
    const int limit=1<<n;
    for(int a=0;a<limit;a++)for(int b=0;b<limit;b++){
      Tracker t(n);t.step(a,0);
      assert(t.step(a,340).alarm==multiple(a));
      t.step(b,400);assert(t.step(b,439).missing==a);
      State s=t.step(b,440);
      assert(s.missing==b);
      assert(s.first==((a&b)?(a&b):b));
      s=t.step(b,740);assert(s.alarm==multiple(b));
      assert(!t.step(b,5000).started);transitions++;
    }
  }
  for(int i=0;i<6;i++)for(int j=0;j<6;j++)if(i!=j){
    for(int returnNew: {0,1}){
      const auto a=bitFor(i),b=bitFor(j);
      Tracker t;t.step(0,0);
      t.step(a,5);assert(!t.step(a,45).alarm);
      t.step(a|b,200);
      auto s=t.step(a|b,240);assert(s.first==a&&!s.alarm);
      assert(!t.step(a|b,539).alarm);
      s=t.step(a|b,540);assert(s.started&&s.first==a&&s.alarm);
      assert(!t.step(a|b,550).started);
      uint8_t remains=returnNew?a:b;
      t.step(remains,570);s=t.step(remains,610);
      assert(!s.alarm&&s.first==remains&&s.missing==remains);
      t.step(0,620);assert(!t.step(0,660).first);
      pairs++;
    }
  }
  Tracker swap;swap.step(1,0);swap.step(3,500);swap.step(3,540);
  swap.step(2,710);assert(!swap.step(2,750).alarm);assert(!swap.step(2,1000).alarm);
  Tracker t;t.step(0,0);t.step(1,5);t.step(0,15);assert(t.step(0,100).missing==0);
  t.step(1,101);t.step(1,141);t.step(3,151);t.step(3,191);
  assert(t.step(3,491).first==3); // within 60 ms
  Tracker wrap;wrap.step(1,0xffffff00u);wrap.step(3,0xfffffff0u);
  assert(wrap.step(3,24).missing==3);
  assert(!wrap.step(3,323).alarm);assert(wrap.step(3,324).started);
  Tracker many;std::deque<int> queue;
  std::mt19937 rnd(1129);
  uint8_t mask=0;uint32_t ms=0;
  many.step(0,ms);
  for(int k=0;k<50000;k++){
    int bit=1<<(rnd()%6);ms+=450;mask^=bit;
    if(mask&bit)queue.push_back(bit);
    else{for(auto it=queue.begin();it!=queue.end();++it)if(*it==bit){queue.erase(it);break;}}
    many.step(mask,ms);
    auto s=many.step(mask,ms+40);
    assert(s.first==(queue.empty()?0:queue.front()));
    assert(many.step(mask,ms+340).alarm==(queue.size()>1));
  }
  Band band;Range air,pen;
  assert(!bandFrom(air,pen,band));
  air.add(3900,2860);air.add(3870,2800);
  pen.add(3500,180);pen.add(3580,190);
  assert(bandFrom(air,pen,band));
  int mid=(band.low+band.high)/2;
  assert(band.empty(3000,0,true)&&!band.empty(10,1,true));
  assert(band.empty(mid,1,false)&&!band.empty(mid,0,false));
  assert(!band.empty(band.low,1,false)&&band.empty(band.high,0,false));
  Range weak;weak.add(3800,539);assert(!bandFrom(weak,pen,band));
  Range saturated;saturated.add(300,25);assert(!bandFrom(air,saturated,band));
  assert(beepWindow(0)&&!beepWindow(85)&&beepWindow(165)&&!beepWindow(250));
  uint8_t packet[10]; mp3Frame(0x12,1,packet);
  uint8_t expected[10]={0x7e,0xff,0x06,0x12,0,0,1,0xfe,0xe8,0xef};
  for(int i=0;i<10;i++)assert(packet[i]==expected[i]);
  std::cout<<transitions<<" mask transitions, "<<pairs<<" ordered take/return sequences and 50000 randomized events passed\n";
}
