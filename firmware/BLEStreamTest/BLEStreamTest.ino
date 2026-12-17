#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <esp_timer.h>
#include <atomic>
#include <math.h>

// XIAO ESP32-C6, Arduino-ESP32 3.x. Attach external antenna before selecting true.
constexpr bool EXTERNAL_ANTENNA=false;
constexpr char SERVICE[]="84b00001-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char DATA[]="84b00002-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char CONTROL[]="84b00003-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char INFO[]="84b00004-6a54-4f9b-91a0-6c3d28e5e001";
BLECharacteristic *streamChar;
std::atomic<bool> connected{false}, running{false}, restartAdvertising{false};
std::atomic<uint16_t> rate{100};
std::atomic<uint32_t> generation{0};
uint32_t seq=0, seenGeneration=0;
uint64_t nextUs=0;
struct __attribute__((packed)) Sample {
  uint32_t sequence, timeUs;
  int16_t ax,ay,az,gx,gy,gz;
};
static_assert(sizeof(Sample)==20,"Expected 20-byte BLE payload");
class ServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer*) override {running=false;connected=true;}
  void onDisconnect(BLEServer*) override {running=false;connected=false;restartAdvertising=true;}
};
class ControlCallbacks: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    auto v=c->getValue();
    if(v.length()==1 && v[0]==0){running=false;return;}
    if(v.length()!=3 || v[0]!=1)return;
    uint16_t hz=(uint8_t)v[1]|((uint16_t)(uint8_t)v[2]<<8);
    if(hz!=50 && hz!=100 && hz!=200 && hz!=400)return;
    running=false;rate=hz;generation.fetch_add(1);running=true;
  }
};
void setup(){
  Serial.begin(115200);
  pinMode(3,OUTPUT);digitalWrite(3,LOW);
  delay(100);
  pinMode(14,OUTPUT);digitalWrite(14,EXTERNAL_ANTENNA?HIGH:LOW);
  BLEDevice::init("MotionCaptureHub");
  BLEServer* server=BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  BLEService* service=server->createService(SERVICE);
  streamChar=service->createCharacteristic(DATA,BLECharacteristic::PROPERTY_NOTIFY);
  streamChar->addDescriptor(new BLE2902());
  auto* control=service->createCharacteristic(CONTROL,BLECharacteristic::PROPERTY_WRITE);
  control->setCallbacks(new ControlCallbacks());
  auto* info=service->createCharacteristic(INFO,BLECharacteristic::PROPERTY_READ);
  info->setValue(EXTERNAL_ANTENNA?"external;sim;v1":"internal;sim;v1");
  service->start();
  auto* adv=BLEDevice::getAdvertising();
  adv->addServiceUUID(SERVICE);adv->setScanResponse(true);adv->start();
  Serial.println(EXTERNAL_ANTENNA?"External antenna; synthetic samples":"Internal antenna; synthetic samples");
}
void loop(){
  if(restartAdvertising.exchange(false)){BLEDevice::startAdvertising();}
  if(!connected || !running){delay(2);return;}
  uint32_t g=generation.load();
  uint64_t now=esp_timer_get_time();
  if(g!=seenGeneration){seenGeneration=g;seq=0;nextUs=now;}
  uint32_t period=1000000u/rate.load();
  if(now<nextUs){delay(1);return;}
  // Account for missed sampling slots instead of sending an artificial catch-up burst.
  uint32_t missed=(now-nextUs)/period;
  seq+=missed;nextUs+=(uint64_t)(missed+1)*period;
  float t=(now%10000000ULL)/1000000.0f;
  Sample s={seq++, (uint32_t)now,
    (int16_t)(800*sin(t*6.283f)),(int16_t)(600*cos(t*4.0f)),(int16_t)(1000+150*sin(t*9.0f)),
    (int16_t)(1200*sin(t*3.0f)),(int16_t)(900*cos(t*5.0f)),(int16_t)(400*sin(t*7.0f))};
  if(connected && running && generation.load()==g){
    streamChar->setValue((uint8_t*)&s,sizeof(s));streamChar->notify();
  }
}
