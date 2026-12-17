#include <Arduino.h>
#include <Wire.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <esp_timer.h>
#include <atomic>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

// ESP32-S3 SuperMini, Arduino ESP32 3.x (not the XIAO antenna switch).
constexpr char SERVICE[]="84b00001-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char DATA[]="84b00002-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char CONTROL[]="84b00003-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char INFO[]="84b00004-6a54-4f9b-91a0-6c3d28e5e001";
constexpr char STATS[]="84b00005-6a54-4f9b-91a0-6c3d28e5e001";
struct __attribute__((packed)) Sample {
  uint32_t sequence,timeUs;
  int16_t ax,ay,az,gx,gy,gz;
};
static_assert(sizeof(Sample)==20,"Sample size");
struct Item { uint32_t session; Sample sample; };
struct __attribute__((packed)) Counters {
  uint32_t scheduled,generated,skipped,overflow,submitted,notifications,mtu,batch;
};
constexpr char SENSOR[]="84b00006-6a54-4f9b-91a0-6c3d28e5e001";
constexpr uint8_t SDA_PIN=11,SCL_PIN=12;
uint8_t address=0x68,identity=0;
std::atomic<bool> imuReady{false};
std::atomic<uint32_t> i2cErrors{0};
std::atomic<int32_t> temperature100{0};
bool readRegs(uint8_t reg,uint8_t* out,uint8_t n){
  Wire.beginTransmission(address);Wire.write(reg);
  if(Wire.endTransmission(false)!=0)return false;
  if(Wire.requestFrom(address,n)!=n)return false;
  for(uint8_t i=0;i<n;i++)out[i]=Wire.read();
  return true;
}
bool writeReg(uint8_t reg,uint8_t value){
  Wire.beginTransmission(address);Wire.write(reg);Wire.write(value);
  return Wire.endTransmission()==0;
}
bool initIMU(){
  Wire.begin(SDA_PIN,SCL_PIN);Wire.setClock(400000);Wire.setTimeOut(10);
  if(!readRegs(0x75,&identity,1)){
    address=0x69;if(!readRegs(0x75,&identity,1))return false;
  }
  if(identity!=0x68)return false;
  if(!writeReg(0x6B,1))return false;
  delay(100);
  return writeReg(0x1A,2)&&writeReg(0x19,4)&&writeReg(0x1B,0x18)&&writeReg(0x1C,0x18);
}
int16_t wordAt(const uint8_t* b){return (int16_t)(((uint16_t)b[0]<<8)|b[1]);}
class SensorCallbacks:public BLECharacteristicCallbacks{
  void onRead(BLECharacteristic* c) override{
    int32_t data[5]={imuReady.load()?1:0,identity,address,(int32_t)i2cErrors.load(),temperature100.load()};
    c->setValue((uint8_t*)data,sizeof(data));
  }
};
QueueHandle_t samples;
BLECharacteristic *streamChar,*statsChar;
BLEServer* bleServer;
std::atomic<bool> connected{false},running{false},restartAdv{false};
std::atomic<uint32_t> generation{0},rate{200},requestedBatch{5};
std::atomic<uint32_t> scheduled{0},generated{0},skipped{0},overflow{0},submitted{0},notifications{0},peerMtu{23},actualBatch{1};
portMUX_TYPE stateMux=portMUX_INITIALIZER_UNLOCKED;
class ServerCallbacks:public BLEServerCallbacks {
  void onConnect(BLEServer*) override {running=false;peerMtu=23;connected=true;}
  void onDisconnect(BLEServer*) override {running=false;connected=false;restartAdv=true;}
};
class ControlCallbacks:public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    auto v=c->getValue(); // Arduino String on current core
    if(v.length()==1 && v[0]==0){running=false;return;}
    if((v.length()!=3 && v.length()!=4)||v[0]!=1)return;
    uint32_t hz=(uint8_t)v[1]|((uint16_t)(uint8_t)v[2]<<8);
    uint32_t batch=v.length()==4?(uint8_t)v[3]:1;
    if(!imuReady||(hz!=50&&hz!=100&&hz!=200))return;
    if(batch!=1&&batch!=2&&batch!=4&&batch!=5&&batch!=10)return;
    portENTER_CRITICAL(&stateMux);
    running=false;rate=hz;requestedBatch=batch;
    i2cErrors=0;scheduled=0;generated=0;skipped=0;overflow=0;submitted=0;notifications=0;
    generation.fetch_add(1);running=true;
    portEXIT_CRITICAL(&stateMux);
  }
};
class StatsCallbacks:public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic* c) override {
    Counters x={scheduled.load(),generated.load(),skipped.load(),overflow.load(),submitted.load(),notifications.load(),peerMtu.load(),actualBatch.load()};
    c->setValue((uint8_t*)&x,sizeof(x));
  }
};
void acquire(void*){
  uint32_t seen=0,seq=0;uint64_t next=0;
  for(;;){
    if(!running||!connected){vTaskDelay(1);continue;}
    uint32_t g=generation.load(),period=1000000UL/rate.load();
    uint64_t now=esp_timer_get_time();
    if(g!=seen){seen=g;seq=0;next=now;}
    if(now<next){vTaskDelay(1);continue;}
    uint32_t missed=(now-next)/period;next+=(uint64_t)(missed+1)*period;seq+=missed;
    uint8_t b[14];
    uint32_t sampleSeq=seq++;
    bool ok=readRegs(0x3B,b,14);
    Item item={g,{sampleSeq,(uint32_t)now,0,0,0,0,0,0}};
    if(ok){
      item.sample.ax=(int16_t)lroundf(wordAt(b)*1000.0f/2048);
      item.sample.ay=(int16_t)lroundf(wordAt(b+2)*1000.0f/2048);
      item.sample.az=(int16_t)lroundf(wordAt(b+4)*1000.0f/2048);
      item.sample.gx=(int16_t)lroundf(wordAt(b+8)*10.0f/16.4f);
      item.sample.gy=(int16_t)lroundf(wordAt(b+10)*10.0f/16.4f);
      item.sample.gz=(int16_t)lroundf(wordAt(b+12)*10.0f/16.4f);
      temperature100=lroundf((wordAt(b+6)/340.0f+36.53f)*100);
    }
    portENTER_CRITICAL(&stateMux);
    bool valid=running&&generation.load()==g;
    if(valid){scheduled+=missed+1;skipped+=missed;if(ok)generated++;else i2cErrors++;}
    portEXIT_CRITICAL(&stateMux);
    if(valid&&ok&&xQueueSend(samples,&item,0)!=pdPASS){
      portENTER_CRITICAL(&stateMux);
      if(generation.load()==g)overflow++;
      portEXIT_CRITICAL(&stateMux);
    }
    // No BLE calls on acquisition task.
  }
}
void setup(){
  Serial.begin(115200);
  imuReady=initIMU();
  samples=xQueueCreate(256,sizeof(Item));
  if(!samples){Serial.println("Queue allocation failed");return;}
  BLEDevice::init("OSS-S3-IMU");
  BLEDevice::setMTU(247);
  bleServer=BLEDevice::createServer();bleServer->setCallbacks(new ServerCallbacks());
  auto* service=bleServer->createService(SERVICE);
  streamChar=service->createCharacteristic(DATA,BLECharacteristic::PROPERTY_NOTIFY);
  streamChar->addDescriptor(new BLE2902());
  auto* control=service->createCharacteristic(CONTROL,BLECharacteristic::PROPERTY_WRITE);control->setCallbacks(new ControlCallbacks());
  auto* info=service->createCharacteristic(INFO,BLECharacteristic::PROPERTY_READ);info->setValue("internal;mpu6050;v2");
  auto* sensor=service->createCharacteristic(SENSOR,BLECharacteristic::PROPERTY_READ);sensor->setCallbacks(new SensorCallbacks());
  int32_t initial[5]={imuReady.load()?1:0,identity,address,0,0};sensor->setValue((uint8_t*)initial,sizeof(initial));
  statsChar=service->createCharacteristic(STATS,BLECharacteristic::PROPERTY_READ);statsChar->setCallbacks(new StatsCallbacks());
  Counters zero={0,0,0,0,0,0,23,1};statsChar->setValue((uint8_t*)&zero,sizeof(zero));
  service->start();
  if(xTaskCreatePinnedToCore(acquire,"sample",4096,nullptr,2,nullptr,0)!=pdPASS){Serial.println("Sampling task failed");return;}
  auto* adv=BLEDevice::getAdvertising();adv->addServiceUUID(SERVICE);adv->setScanResponse(true);adv->start();
  Serial.println("OSS-S3-IMU advertising");
}
void loop(){
  static Sample batch[10];static uint32_t count=0,seen=0;static uint64_t first=0;
  if(!samples||!streamChar){delay(100);return;}
  if(restartAdv.exchange(false))BLEDevice::startAdvertising();
  uint32_t g=generation.load();
  if(g!=seen){seen=g;count=0;}
  if(!connected||!running){count=0;Item discard;while(xQueueReceive(samples,&discard,0)==pdPASS){}delay(2);return;}
  uint16_t mtu=bleServer->getPeerMTU(bleServer->getConnId());
  peerMtu=mtu>=23?mtu:23;
  uint32_t cap=(peerMtu.load()-3)/sizeof(Sample);
  uint32_t limit=min(requestedBatch.load(),min((uint32_t)10,max((uint32_t)1,cap)));
  actualBatch=limit;
  Item item;
  while(count<limit&&xQueueReceive(samples,&item,0)==pdPASS){
    if(item.session!=g)continue;
    if(count==0)first=esp_timer_get_time();
    batch[count++]=item.sample;
  }
  if(count&&(count>=limit||esp_timer_get_time()-first>=25000)){
    // Limit is derived from negotiated ATT MTU, not local request alone.
    if(connected&&running&&generation.load()==g){
      streamChar->setValue((uint8_t*)batch,count*sizeof(Sample));streamChar->notify();
      portENTER_CRITICAL(&stateMux);
      if(generation.load()==g){submitted+=count;notifications++;}
      portEXIT_CRITICAL(&stateMux);
    }
    count=0;
  }
  delay(1);
}
