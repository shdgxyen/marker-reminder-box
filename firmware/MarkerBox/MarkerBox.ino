// 六色画笔提醒器。两个盒子共用这一份固件，各自保存模式及标定值。
// Arduino-ESP32 3.x + Adafruit NeoPixel. Serial 115200, LF or CRLF.
#include <Arduino.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include "Logic.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select an ESP32-S3 board. Check the GPIO mapping before changing targets."
#endif
#ifndef ENABLE_DFPLAYER
#define ENABLE_DFPLAYER 0   // 选配，每盒装好 DFPlayer 并插好卡后改为 1
#endif
using namespace marker;
constexpr uint8_t SIGNALS[6]={4,5,6,7,8,9};
constexpr uint8_t SENDERS[6]={10,11,12,13,14,15};  // only touched in infrared mode
constexpr uint8_t PIXELS_PIN=1, BUZZER_PIN=2;
constexpr uint8_t AUDIO_TX_IR=16, AUDIO_TX_SW=10;
constexpr uint8_t PATTERN[6][3]={{38,0,0},{39,11,0},{32,22,0},{0,28,4},{0,7,38},{23,0,30}};
constexpr uint32_t MAGIC=0x50424f32u;
enum Mode : uint8_t { UNSET=0, IR=1, SW=2 };
struct Settings {
  uint32_t magic=MAGIC;
  uint8_t mode=UNSET,count=6,calibrated=0,mute=0;
  Band bands[6];
  uint32_t hash=0;
};
Settings cfg;
Preferences prefs;
bool storageOK=false;
Adafruit_NeoPixel pixels(6,PIXELS_PIN,NEO_GRB+NEO_KHZ800);
Tracker tracker;
State state;
Range air[6];
int offADC[6]={},deltaADC[6]={};
uint8_t predicted=0, faults=0, previousMissing=255;
bool firstReading=true,waitingPens=false,stream=false,needReset=false;
uint32_t lastPrint=0, lastPaint=0, alarmAt=0, badSince=0, testSince=0;
bool badTiming=false, testing=false;
char line[36]; size_t used=0; bool discard=false;
#if ENABLE_DFPLAYER
bool audioSerial=false,volumeReady=false,playing=false;
uint32_t serialAt=0,playAt=0;
void mp3(uint8_t code,uint16_t arg){
  uint8_t msg[10];mp3Frame(code,arg,msg);Serial1.write(msg,sizeof(msg));
}
void audioReset(){
  if(audioSerial){mp3(0x16,0);Serial1.flush();Serial1.end();}
  audioSerial=cfg.mode!=UNSET;
  volumeReady=playing=false;
  if(audioSerial){
    // Bind only TX. RX stays disconnected and no DFPlayer output touches an S3 GPIO.
    Serial1.begin(9600,SERIAL_8N1,-1,cfg.mode==IR?AUDIO_TX_IR:AUDIO_TX_SW);
    serialAt=millis();
  }
}
void audioTick(bool request,bool cancel,uint32_t now){
  if(!audioSerial)return;
  if(!volumeReady && now-serialAt>=2200){mp3(0x06,15);volumeReady=true;return;}
  if(playing && now-playAt>4000)playing=false;
  if(cancel && playing){mp3(0x16,0);playing=false;}
  if(request && !cancel && volumeReady && now-serialAt>=2500){
    mp3(0x12,1);playing=true;playAt=now;
  }
}
#else
void audioReset(){}
void audioTick(bool,bool,uint32_t){}
#endif

uint32_t checksum(const Settings& s){
  const uint8_t *p=reinterpret_cast<const uint8_t*>(&s);
  uint32_t h=2166136261u;
  for(size_t k=0;k<offsetof(Settings,hash);k++)h=(h^p[k])*16777619u;
  return h;
}
bool acceptable(const Settings& s){
  if(s.magic!=MAGIC || s.mode>SW || (s.count!=2&&s.count!=6) ||
     s.calibrated>1 || s.mute>1 || checksum(s)!=s.hash)return false;
  if(s.mode==IR && s.calibrated)
    for(int i=0;i<s.count;i++)if(!s.bands[i].valid())return false;
  return true;
}
bool persist(Settings s){
  s.hash=checksum(s);
  if(!storageOK || prefs.putBytes("cfg",&s,sizeof(s))!=sizeof(s)){
    Serial.println("NVS WRITE FAILED. Configuration unchanged. Check partition and reset.");return false;
  }
  cfg=s;return true;
}
void resetTracking(){
  tracker=Tracker(cfg.count);state=State();predicted=0;firstReading=true;
  previousMissing=255;faults=0;badTiming=false;
  digitalWrite(BUZZER_PIN,LOW);
  audioTick(false,true,millis());
}
void showState(){
  Serial.printf("BOX=%s%u CAL=%s SOUND=%s STATUS=%s missing=0x%02x first=0x%02x alarm=%u faults=0x%02x\n",
    cfg.mode==IR?"IR":cfg.mode==SW?"SW":"UNSET-",cfg.count,
    cfg.mode==IR?(waitingPens?"WAIT_FULL":needReset?"RETRY_EMPTY":cfg.calibrated?"OK":"NEED_EMPTY"):"-",
    cfg.mute?"OFF":"ON",cfg.mode==UNSET?"SET_MODE":testing?"TEST":faults?"CHECK_LIGHT":
    (cfg.mode==IR && (waitingPens||!cfg.calibrated||needReset))?"CALIBRATE":"RUN",
    state.missing,state.first,state.alarm,faults);
}
void showHelp(){
  Serial.println("115200 LF | IR2 IR6 SW2 SW6 | E=empty F=full RUN=exit calibration");
  Serial.println("STATUS LIVE STOP TEST MUTE SOUND HELP | bit0=leftmost | confirm wiring before changing mode");
  showState();
}
void applyMode(){
  waitingPens=needReset=testing=false;
  resetTracking();
  for(int i=0;i<cfg.count;i++)pinMode(SIGNALS[i],INPUT);
  if(cfg.mode==IR){
    analogReadResolution(12);analogSetAttenuation(ADC_11db);
    for(int i=0;i<cfg.count;i++){
      pinMode(SENDERS[i],OUTPUT);digitalWrite(SENDERS[i],LOW);
    }
  }
  audioReset();
}
void selectMode(uint8_t mode,uint8_t count){
  if(cfg.mode==mode && cfg.count==count){showState();return;}
  const Settings prior=cfg;
  Settings next;next.mode=mode;next.count=count;next.mute=cfg.mute;
  if(!persist(next))return;
  if(prior.mode==IR)for(int i=0;i<prior.count;i++){
    digitalWrite(SENDERS[i],LOW);pinMode(SENDERS[i],INPUT);
  }
  applyMode();showState();
}
int adc(uint8_t pin){
  (void)analogRead(pin);
  int v=0;
  for(uint8_t k=0;k<4;k++)v+=analogRead(pin);
  return (v+2)/4;
}
// Exactly one emitter is on. Measure dark -> lit -> dark; averaging both dark readings
// reduces the effect of changing ambient light. R=10k and C=10nF require settling time.
void scanIR(){
  for(uint8_t i=0;i<cfg.count;i++){
    const uint8_t tx=SENDERS[i], rx=SIGNALS[i];
    const int before=adc(rx);
    digitalWrite(tx,HIGH);delayMicroseconds(570);
    const int lit=adc(rx);
    digitalWrite(tx,LOW);delayMicroseconds(570);
    const int after=adc(rx);
    offADC[i]=(before+after)/2;
    deltaADC[i]=offADC[i]>lit?offADC[i]-lit:0;
  }
}
void calibration(bool empty){
  if(cfg.mode!=IR || (!empty&&!waitingPens)){Serial.println("Select IR2 or IR6 and send E before F.");return;}
  testing=false;resetTracking();pixels.clear();pixels.show();
  waitingPens=needReset=false;
  Range samples[6];
  Serial.println("Sampling. Do not move the pens or cover the sensors.");
  delay(35);
  for(int k=0;k<N_SAMPLES;k++){
    scanIR();
    for(int i=0;i<cfg.count;i++)samples[i].add(offADC[i],deltaADC[i]);
    delay(3);
  }
  Settings next=cfg;bool ok=true;
  for(int i=0;i<cfg.count;i++){
    const Range& r=samples[i];
    bool pass=empty?(r.good()&&r.lo>=MIN_GAP):bandFrom(air[i],r,next.bands[i]);
    Serial.printf("%d %s dark_min=%d delta=%d..%d %s",i+1,empty?"E":"F",r.ambientMin,r.lo,r.hi,pass?"OK":"CHECK");
    if(!empty && pass)Serial.printf(" low=%d high=%d",next.bands[i].low,next.bands[i].high);
    Serial.println();
    ok&=pass;
  }
  if(empty && ok){
    for(int i=0;i<cfg.count;i++)air[i]=samples[i];
    waitingPens=true;
    Serial.println("E OK. Seat every pen in its slot. Send F.");
  } else if(!ok){
    // Stay out of RUN after a failure until the user restarts or explicitly cancels.
    waitingPens=!empty;
    Serial.println("CAL FAILED. Old saved values unchanged. Correct optics. Repeat E then F.");
    if(empty){needReset=true;}
  } else {
    next.calibrated=1;
    if(persist(next))Serial.println("CAL SAVED. RUN.");
    else waitingPens=true;
  }
  showState();
}
void command(const char* cmd){
  if(!strcmp(cmd,"IR2"))selectMode(IR,2);
  else if(!strcmp(cmd,"IR6"))selectMode(IR,6);
  else if(!strcmp(cmd,"SW2"))selectMode(SW,2);
  else if(!strcmp(cmd,"SW6"))selectMode(SW,6);
  else if(!strcmp(cmd,"E"))calibration(true);
  else if(!strcmp(cmd,"F"))calibration(false);
  else if(!strcmp(cmd,"RUN")){waitingPens=testing=needReset=false;resetTracking();showState();}
  else if(!strcmp(cmd,"MUTE") || !strcmp(cmd,"SOUND")){
    Settings next=cfg; next.mute=cmd[0]=='M';if(next.mute!=cfg.mute)persist(next);
    showState();
  } else if(!strcmp(cmd,"TEST")){
    resetTracking();testing=true;testSince=millis();Serial.println("TEST: six lights left to right; short sound.");
  } else if(!strcmp(cmd,"STATUS"))showState();
  else if(!strcmp(cmd,"LIVE")){stream=true;showState();}
  else if(!strcmp(cmd,"STOP")){stream=false;showState();}
  else showHelp();
}
void serialInput(){
  for(int n=0; n<48 && Serial.available();n++){
    int c=Serial.read();
    if(c=='\r'||c=='\n'){
      if(used&&!discard){line[used]=0;command(line);}
      discard=false;used=0;
    }else if(c>32 && c<127){
      if(used<sizeof(line)-1)line[used++]=char(toupper(c));else discard=true;
    }
  }
}
void paint(uint32_t now){
  if(now-lastPaint<25)return;
  lastPaint=now;pixels.clear();
  for(uint8_t i=0;i<6;i++){
    const uint8_t b=bitFor(i);
    uint32_t color=0;
    if(testing) {
      if((now-testSince)/270==i)color=pixels.Color(PATTERN[i][0],PATTERN[i][1],PATTERN[i][2]);
    } else if(i>=cfg.count)continue;
    else if(cfg.mode==UNSET)color=(now/600)%2?0:pixels.Color(3,3,3);
    else if(faults)color=(faults&b) && (now/160)%2?pixels.Color(32,0,22):0;
    else if(cfg.mode==IR && (waitingPens||!cfg.calibrated||needReset))
      color=waitingPens?pixels.Color(0,8,10):pixels.Color(12,5,0);
    else if(state.alarm && (state.first&b)){
      if((now-alarmAt)%520<310)color=pixels.Color(PATTERN[i][0],PATTERN[i][1],PATTERN[i][2]);
    }
    pixels.setPixelColor(i,color);
  }
  pixels.show();
}
void setup(){
  pinMode(BUZZER_PIN,OUTPUT);digitalWrite(BUZZER_PIN,LOW);
  pixels.begin();pixels.clear();pixels.show();Serial.begin(115200);
  storageOK=prefs.begin("markerbox",false);
  Settings saved;
  if(storageOK && prefs.getBytesLength("cfg")==sizeof(saved) &&
    prefs.getBytes("cfg",&saved,sizeof(saved))==sizeof(saved) && acceptable(saved))cfg=saved;
  applyMode();showHelp();
}
void loop(){
  serialInput();
  if(cfg.mode==IR && !testing)scanIR();
  const uint32_t now=millis();
  bool chirp=false,requestVoice=false;
  if(testing){
    uint32_t t=now-testSince;chirp=t<120;
    if(t>=1620){testing=false;resetTracking();showState();}
  }else if(cfg.mode!=UNSET){
    uint8_t raw=0,bad=0;
    for(int i=0;i<cfg.count;i++){
      const uint8_t b=bitFor(i);
      if(cfg.mode==SW){
        if(digitalRead(SIGNALS[i])==LOW)raw|=b; // 5V -> 1k5 -> COM/NO -> 2k2 -> GND
      }else{
        if(offADC[i]<MIN_AMBIENT)bad|=b;
        if(cfg.bands[i].empty(deltaADC[i],predicted&b,firstReading))raw|=b;
      }
    }
    if(cfg.mode==IR && (!cfg.calibrated||waitingPens||needReset)){
      // Waiting for bench calibration. Do not produce misleading reminders.
    }else if(bad){
      if(!badTiming){badSince=now;badTiming=true;}
      if(now-badSince>=180 && faults!=bad){faults=bad;Serial.println("CHECK ambient or receiver wiring");showState();}
    }else{
      if(faults)resetTracking();
      badTiming=false;predicted=raw;firstReading=false;
      state=tracker.step(raw,now);
      if(state.started){alarmAt=now;requestVoice=true;}
      if(state.started||state.missing!=previousMissing){previousMissing=state.missing;showState();}
      if(state.alarm)chirp=beepWindow(now-alarmAt);
    }
    if(stream && now-lastPrint>=350){
      lastPrint=now;showState();
      if(cfg.mode==IR){
        Serial.print("slot:dark/delta ");
        for(int i=0;i<cfg.count;i++)Serial.printf(" %d:%d/%d",i+1,offADC[i],deltaADC[i]);
        Serial.println();
      }
    }
  }
  audioTick(requestVoice,cfg.mute||!state.alarm||faults,now);
  digitalWrite(BUZZER_PIN,chirp&&!cfg.mute?HIGH:LOW);
  paint(now);delay(cfg.mode==IR?1:4);
}
