// MotionCaptureHub: Seeed XIAO nRF52840 Sense (mbed-enabled board core).
// Libraries: ArduinoBLE, Seeed Arduino LSM6DS3; PDM from the board core.
#include <Arduino.h>
#include <ArduinoBLE.h>
#include <LSM6DS3.h>
#include <PDM.h>
#include <atomic>
#include <math.h>

BLEService service("84b00001-6a54-4f9b-91a0-6c3d28e5e001");
BLECharacteristic motion("84b00002-6a54-4f9b-91a0-6c3d28e5e001", BLENotify, 20, true);
BLECharacteristic control("84b00003-6a54-4f9b-91a0-6c3d28e5e001", BLEWrite, 4);
BLECharacteristic info("84b00004-6a54-4f9b-91a0-6c3d28e5e001", BLERead, 64);
BLECharacteristic sensor("84b00006-6a54-4f9b-91a0-6c3d28e5e001", BLERead, 20, true);
BLECharacteristic extras("84b00007-6a54-4f9b-91a0-6c3d28e5e001", BLENotify, 12, true);
LSM6DS3 imu(I2C_MODE, 0x6A);
struct __attribute__((packed)) Sample {
  uint32_t seq, us;
  int16_t ax, ay, az, gx, gy, gz;
};
static_assert(sizeof(Sample)==20, "OSS motion frame");
struct __attribute__((packed)) Extra {
  uint32_t us;
  int16_t temp100;
  uint16_t rms, peak, flags; // bit 0 = mic valid; bit 1 = mic enabled; bit 2 = temp valid; bit 3 = mic start failed
};
static_assert(sizeof(Extra)==12, "OSS auxiliary frame");

bool imuReady=false, running=false, micOn=false, micFailed=false, tempValid=false;
uint8_t identity=0;
uint32_t period=10000, nextUs=0, nextExtra=0, sequence=0, errors=0;
int16_t temperature100=0;
std::atomic<uint32_t> micPacked{0};
std::atomic<uint32_t> micBlocks{0};
uint32_t lastMicBlocks=0;

int16_t word(const uint8_t* p) {return (int16_t)((uint16_t)p[0] | ((uint16_t)p[1]<<8));}
int16_t scaled(float x) {return (int16_t)constrain(lroundf(x), -32768L, 32767L);}
void statusUpdate() {
  int32_t s[5]={imuReady?1:0,identity,0x6A,(int32_t)errors,tempValid?temperature100:0};
  sensor.writeValue((const uint8_t*)s,sizeof(s));
}
// Called by PDM from its receive context. No BLE, Serial or allocation here.
void onPDM() {
  int16_t buf[128];
  while (PDM.available()>=2) {
    int n=PDM.read(buf,min((int)sizeof(buf),PDM.available()))/2;
    if(n<=0)break;
    uint64_t energy=0; uint32_t peak=0;
    for(int i=0;i<n;i++){int32_t x=buf[i];uint32_t a=(uint32_t)abs(x);energy+=(int64_t)x*x;if(a>peak)peak=a;}
    uint32_t rms=(uint32_t)sqrtf((float)energy/n);
    micPacked.store((peak<<16)|rms);
    micBlocks.fetch_add(1);
  }
}
void setMic(bool enable) {
  if (!enable) {if(micOn)PDM.end();micOn=false;micFailed=false;return;}
  if(micOn)return;
  micPacked=0;micBlocks=0;lastMicBlocks=0;
  micOn=PDM.begin(1,16000)!=0;
  micFailed=!micOn;
}
void stopStream(){running=false;setMic(false);statusUpdate();}
void handleControl(){
  uint8_t b[4]={0};int n=control.readValue(b,sizeof(b));
  if(n==1&&b[0]==0){stopStream();return;}
  if(n==2&&b[0]==2){if(running)setMic(b[1]==1);return;}
  if(n!=3||b[0]!=1||!imuReady)return;
  uint16_t hz=b[1]|((uint16_t)b[2]<<8);
  if(hz!=50&&hz!=100&&hz!=200)return;
  stopStream();period=1000000UL/hz;sequence=errors=0;tempValid=false;
  nextUs=nextExtra=micros();running=true;
}

void setup(){
  Serial.begin(115200); // Do not wait for a USB serial connection.
  imu.settings.accelRange=16;
  imu.settings.gyroRange=2000;
  imu.settings.accelSampleRate=208;
  imu.settings.gyroSampleRate=208;
  imuReady=imu.begin()==0;
  if(imuReady){
    // Enable block-data update and register auto-increment.
    uint8_t ctrl=0;
    imuReady=imu.readRegister(&identity,0x0F)==0 && identity==0x69
      && imu.readRegister(&ctrl,0x12)==0 && imu.writeRegister(0x12,ctrl|0x44)==0;
    // Some LSM6DS3TR-C revisions report 0x6A rather than 0x69.
    if(!imuReady && identity==0x6A)
      imuReady=imu.readRegister(&ctrl,0x12)==0 && imu.writeRegister(0x12,ctrl|0x44)==0;
  }
  PDM.onReceive(onPDM);
  if(!BLE.begin()){Serial.println("BLE init failed");while(true)delay(1000);}
  BLE.setLocalName("OSS-XIAO-Sense");
  BLE.setAdvertisedService(service);
  service.addCharacteristic(motion);service.addCharacteristic(control);
  service.addCharacteristic(info);service.addCharacteristic(sensor);service.addCharacteristic(extras);
  BLE.addService(service);
  const char meta[]="internal;lsm6ds3;v1;xiao-nrf52840-sense";
  info.writeValue((const uint8_t*)meta,sizeof(meta)-1);
  statusUpdate();
  BLE.advertise();
  Serial.println(imuReady?"OSS-XIAO-Sense ready":"IMU initialization failed; check Sense board");
}
void loop(){
  BLE.poll();
  if(!BLE.connected()){if(running||micOn)stopStream();delay(2);return;}
  if(control.written())handleControl();
  if(!running){delay(1);return;}
  uint32_t now=micros();
  if((int32_t)(now-nextUs)>=0){
    uint32_t missed=(now-nextUs)/period;nextUs+=(missed+1)*period;sequence+=missed;
    uint8_t b[14];uint32_t seq=sequence++;
    // OUT_TEMP_L, gyro XYZ, accelerometer XYZ. All little-endian.
    if(imu.readRegisterRegion(b,0x20,sizeof(b))==0){
      temperature100=scaled((25.0f+word(b)/16.0f)*100.0f);tempValid=true;
      Sample s={seq,now,scaled(word(b+8)*0.488f),scaled(word(b+10)*0.488f),scaled(word(b+12)*0.488f),
        scaled(word(b+2)*0.7f),scaled(word(b+4)*0.7f),scaled(word(b+6)*0.7f)};
      if(motion.subscribed())motion.writeValue((const uint8_t*)&s,sizeof(s));
    }else{errors++;tempValid=false;}
  }
  now=micros();
  if((int32_t)(now-nextExtra)>=0){
    nextExtra=now+100000;
    uint32_t blocks=micBlocks.load(),packed=micPacked.load();
    bool valid=micOn&&blocks!=lastMicBlocks;lastMicBlocks=blocks;
    Extra x={now,temperature100,(uint16_t)packed,(uint16_t)(packed>>16),
      (uint16_t)((valid?1:0)|(micOn?2:0)|(tempValid?4:0)|(micFailed?8:0))};
    if(extras.subscribed())extras.writeValue((const uint8_t*)&x,sizeof(x));
    statusUpdate();
  }
}
