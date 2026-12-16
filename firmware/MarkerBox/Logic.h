#pragma once
#include <stdint.h>
#include <stddef.h>

namespace marker {

constexpr uint8_t MAX_SLOTS = 6;
constexpr uint32_t DEBOUNCE_MS = 40;
constexpr uint32_t ALERT_MS = 300;
constexpr uint32_t TIE_MS = 60;
constexpr int MIN_GAP = 350;       // 12-bit raw counts, commissioning criterion
constexpr int MIN_AMBIENT = 450;   // reject a persistently saturated receiver
constexpr uint8_t N_SAMPLES = 64;
inline uint8_t bitFor(uint8_t i) { return uint8_t(1u << i); }
inline uint8_t all(uint8_t n) { return uint8_t((1u << n) - 1u); }
inline bool multiple(uint8_t m) { return m && (m & (m-1)); }

struct Band {
  uint16_t low = 0, high = 0;
  bool valid() const { return low < high && high <= 4095 && high-low >= MIN_GAP/3; }
  // True means the slot is empty. A strong, unblocked beam has a LARGE difference.
  bool empty(int d, bool previous, bool init) const {
    if (init) return d >= (low+high)/2;
    return previous ? d > low : d >= high;
  }
};
struct Range {
  int lo = 4096, hi = -1, ambientMin = 4096;
  void add(int off, int delta) {
    if (delta<lo) lo=delta;
    if (delta>hi) hi=delta;
    if (off<ambientMin) ambientMin=off;
  }
  bool good() const { return lo<=hi && lo>=0 && hi<=4095 && ambientMin>=MIN_AMBIENT; }
};
inline bool bandFrom(const Range& air, const Range& pen, Band& dst) {
  const int gap=air.lo-pen.hi;
  if (!air.good() || !pen.good() || gap<MIN_GAP) return false;
  dst.low=uint16_t(pen.hi+gap/3);
  dst.high=uint16_t(air.lo-gap/3);
  return dst.valid();
}

struct State {
  uint8_t missing=0, first=0;
  bool alarm=false, started=false;
};

// One debounce clock per slot. Each group is a set of indistinguishable removals.
// The oldest surviving group is indicated. Simultaneous removals never get a fake order.
class Tracker {
  uint8_t used, candidate=0, stable=0;
  uint32_t changed[MAX_SLOTS]={}, groupAt[MAX_SLOTS]={}, conflictAt=0;
  uint8_t groups[MAX_SLOTS]={}, groupCount=0;
  bool initialized=false, alarm=false;
 public:
  explicit Tracker(uint8_t n=6): used(all(n)) {}
  State step(uint8_t raw, uint32_t now) {
    raw &= used;
    uint8_t before=stable;
    if (!initialized) {
      stable=candidate=raw;
      initialized=true;
      for (uint8_t i=0;i<MAX_SLOTS;i++) changed[i]=now;
    } else {
      for (uint8_t i=0;i<MAX_SLOTS;i++) {
        const uint8_t b=bitFor(i);
        if ((raw^candidate)&b) {candidate^=b;changed[i]=now;}
        if (((stable^candidate)&b) && uint32_t(now-changed[i])>=DEBOUNCE_MS) stable^=b;
      }
    }
    const uint8_t added=stable & ~before;
    if (before!=stable) {
      uint8_t keep=0;
      for (uint8_t i=0;i<groupCount;i++) {
        const uint8_t m=groups[i]&stable;
        if(m){groups[keep]=m;groupAt[keep]=groupAt[i];keep++;}
      }
      groupCount=keep;
      if(added){
        if(groupCount && uint32_t(now-groupAt[groupCount-1])<=TIE_MS)
          groups[groupCount-1]|=added;
        else {
          groups[groupCount]=added;groupAt[groupCount]=now;groupCount++;
        }
      }
      if(!multiple(before) && multiple(stable)) conflictAt=now;
    }
    bool was=alarm;
    alarm=multiple(stable) && uint32_t(now-conflictAt)>=ALERT_MS;
    State s;
    s.missing=stable;s.first=groupCount?groups[0]:0;
    s.alarm=alarm;s.started=alarm&&!was;
    return s;
  }
};

inline bool beepWindow(uint32_t elapsed) {
  return elapsed<85 || (elapsed>=165 && elapsed<250);
}

// DFPlayer Mini, 9600-8-N-1, no acknowledgement requested.
inline void mp3Frame(uint8_t cmd, uint16_t arg, uint8_t (&out)[10]) {
  out[0]=0x7e;out[1]=0xff;out[2]=0x06;out[3]=cmd;out[4]=0;
  out[5]=uint8_t(arg>>8);out[6]=uint8_t(arg);
  uint16_t sum=0;
  for(uint8_t i=1;i<=6;i++) sum=uint16_t(sum-out[i]);
  out[7]=uint8_t(sum>>8);out[8]=uint8_t(sum);out[9]=0xef;
}
} // namespace marker
