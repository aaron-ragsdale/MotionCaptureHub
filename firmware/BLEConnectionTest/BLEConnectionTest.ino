#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <atomic>

// Generic ESP32-S3 SuperMini, Arduino-ESP32 3.x.
// Fixed onboard antenna: do not drive XIAO C6 RF-switch GPIOs.
constexpr char SERVICE[]="84b10001-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char DATA[]="84b10002-6a54-4f9b-91a0-6c3d28e5e001";
BLECharacteristic* heartbeat;
std::atomic<bool> connected{false}, restartAdv{false};
uint32_t last=0, counter=0;
class Callbacks: public BLEServerCallbacks {
  void onConnect(BLEServer*) override { connected=true; }
  void onDisconnect(BLEServer*) override { connected=false; restartAdv=true; }
};
void setup(){
  Serial.begin(115200);
  BLEDevice::init("OSS-S3-BLE-Test");
  auto* server=BLEDevice::createServer();
  server->setCallbacks(new Callbacks());
  auto* service=server->createService(SERVICE);
  heartbeat=service->createCharacteristic(DATA,BLECharacteristic::PROPERTY_READ|BLECharacteristic::PROPERTY_NOTIFY);
  heartbeat->addDescriptor(new BLE2902());
  uint8_t initial[8]={};
  heartbeat->setValue(initial,sizeof(initial));
  service->start();
  auto* adv=BLEDevice::getAdvertising();
  adv->addServiceUUID(SERVICE);
  adv->setScanResponse(true);
  adv->start();
}
void loop(){
  if(restartAdv.exchange(false)) BLEDevice::startAdvertising();
  uint32_t now=millis();
  if(now-last>=1000){
    last=now;
    uint32_t values[2]={++counter,now};
    heartbeat->setValue((uint8_t*)values,sizeof(values));
    if(connected)heartbeat->notify();
  }
  delay(10);
}
