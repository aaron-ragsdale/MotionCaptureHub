# MotionCaptureHub firmware: Arduino programming guide

Use this guide to program a supported OpenSportsSense motion sensor. The firmware runs on the microcontroller; the [MotionCaptureHub web app](https://aaron-ragsdale.github.io/MotionCaptureHub/) runs on your computer and connects over BLE.

## 1. Pick your board

| Hardware | Arduino board selection | Sketch for actual motion |
| --- | --- | --- |
| ESP32-S3 SuperMini | ESP32S3 Dev Module | [S3IMUTest.ino](ESP32-S3-SuperMini/S3IMUTest/S3IMUTest.ino) |
| Seeed XIAO nRF52840 Sense | Seeed XIAO nRF52840 Sense (mbed-enabled package) | [XIAOSenseMotion.ino](XIAO-nRF52840-Sense/XIAOSenseMotion/XIAOSenseMotion.ino) |
| Seeed XIAO ESP32-C6 | XIAO_ESP32C6 | [BLEStreamTest.ino](XIAO-ESP32-C6/BLEStreamTest/BLEStreamTest.ino) (synthetic diagnostic only) |
| ESP32 WROOM DevKit | Match exact module; typically ESP32 Dev Module for original ESP32-WROOM-32 | [Planned](ESP32-WROOM-DevKit/) |
| XIAO nRF52840 (regular) | Seeed XIAO nRF52840 | [Planned](XIAO-nRF52840-Regular/); no onboard IMU or microphone |

Do not select ESP32-C3 for an ESP32-S3/C6 or upload the Sense sketch to the regular XIAO expecting built-in sensor data.

## 2. Install Arduino IDE and board packages

1. Install [Arduino IDE 2](https://www.arduino.cc/en/software).
2. Open Preferences (Arduino IDE > Settings on macOS, File > Preferences on Windows/Linux).
3. Add the following to **Additional Boards Manager URLs**, one per line in the URL list:
   - Espressif: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - Seeed: `https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json`
4. Open Boards Manager from the sidebar or Tools > Board > Boards Manager.
5. For ESP32 boards, install **esp32 by Espressif Systems** (3.x).
6. For the XIAO nRF52840 Sense, install **Seeed nRF52 mbed-enabled Boards**. This sketch uses ArduinoBLE and the mbed PDM implementation, not the non-mbed Bluefruit core.

References: [Espressif installation](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html), [Seeed XIAO nRF52840 setup](https://wiki.seeedstudio.com/XIAO_BLE/).

## 3. Download a sketch and upload

1. Download the repository using GitHub > Code > Download ZIP, then unzip it. Alternatively, clone the repository.
2. Open the chosen .ino file from its sketch folder. Keep the folder and .ino basename identical.
3. Disconnect unnecessary external circuits, attach the board using a **USB data cable**, and select Tools > Board and Tools > Port. The macOS port may appear as /dev/cu.usbmodem...; the exact number can change.
4. Configure the board using the corresponding instructions below.
5. Click Verify (checkmark) to compile. Fix any missing libraries before continuing.
6. Click Upload (right arrow). Wait for the success message, then reset the board if needed.
7. Optionally open Serial Monitor at **115200 baud**, selecting the port again after a reboot. The application can be tested without serial output.

## 4. ESP32-S3 SuperMini

### Arduino configuration

- Board: ESP32S3 Dev Module (Espressif 3.x).
- USB CDC On Boot: Enabled for native USB serial output.
- Use a flash size and memory configuration that matches the physical board; don't assume every SuperMini uses the same flash or PSRAM.
- Default upload settings are a starting point; try 115200 upload speed if communication is unreliable.
- No external Arduino sensor or BLE libraries are required by these sketches; Wire and BLE support are supplied by the Espressif board package.

### Choose a sketch

| Sketch | Advertised BLE name | Purpose |
| --- | --- | --- |
| [BLEConnectionTest](ESP32-S3-SuperMini/BLEConnectionTest/BLEConnectionTest.ino) | OSS-S3-BLE-Test | Heartbeat and range diagnostic |
| [S3BLEStreamTest](ESP32-S3-SuperMini/S3BLEStreamTest/S3BLEStreamTest.ino) | OSS-S3-Motion | Synthetic single-packet stream |
| [S3BLEBatchTest](ESP32-S3-SuperMini/S3BLEBatchTest/S3BLEBatchTest.ino) | OSS-S3-Motion-V2 | Synthetic batched stream |
| [S3IMUTest](ESP32-S3-SuperMini/S3IMUTest/S3IMUTest.ino) | OSS-S3-IMU | Actual MPU6050 motion |

The first three tests do not require an external IMU. For the heartbeat sketch use the [BLE diagnostics page](https://aaron-ragsdale.github.io/MotionCaptureHub/diagnostics/ble.html); otherwise use the main app.

### MPU6050 wiring for S3IMUTest

Disconnect power before wiring. Use the pins specified by this sketch, not arbitrary board labels.

| IMU pin | ESP32-S3 |
| --- | --- |
| VCC | 3.3 V |
| GND | GND |
| SDA | GPIO11 |
| SCL | GPIO12 |
| AD0 / ADD | GND (address 0x68) |
| XDA, XCL, INT | Not connected for this sketch |

Verify the breakout's pin labels and 3.3 V compatibility. The sketch polls the IMU and does not use the interrupt pin.

Start at 100 Hz, then try 200 Hz and batch 5. Look for acceleration magnitude near 1 g at rest and gyro near zero.

### ESP32-S3 upload recovery

If the port disappears, close Serial Monitor and any other serial applications. Hold BOOT, press and release RESET, then release BOOT. Select the newly appearing port and try uploading again. If a board has no usable RESET button, try unplugging/reconnecting USB while holding BOOT. Reset after upload to exit download mode. If serial is blank but BLE appears, the sketch is running; check CDC On Boot and the new serial port. See [Espressif USB CDC/DFU instructions](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html).

## 5. Seeed XIAO nRF52840 Sense

### Arduino configuration

1. Select the **Seeed XIAO nRF52840 Sense** board within the **Seeed nRF52 mbed-enabled Boards** package (the menu name can differ by version).
2. In Library Manager, install **ArduinoBLE** and **Seeed Arduino LSM6DS3** by Seeed Studio. If the latter isn't listed, download its [GitHub ZIP](https://github.com/Seeed-Studio/Seeed_Arduino_LSM6DS3), then use Sketch > Include Library > Add .ZIP Library.
3. PDM comes with the mbed board core; no separate PDM library is needed.
4. Open [XIAOSenseMotion.ino](XIAO-nRF52840-Sense/XIAOSenseMotion/XIAOSenseMotion.ino), verify and upload. No external IMU or microphone wiring required.
5. If upload fails or the port vanishes, double-press the RESET button to enter the bootloader, select its new port, and upload again.

### Test the onboard sensors

1. Open MotionCaptureHub in desktop Chrome or Edge.
2. Select XIAO nRF52840 Sense or Auto detect, connect to **OSS-XIAO-Sense**, and check the IMU readiness in diagnostics.
3. Start at 100 Hz. Test movement and stationary calibration before trying 200 Hz. The sketch supports 50/100/200 Hz and one sample per notification.
4. Enable microphone during streaming; clap nearby and check RMS and peak. The auxiliary panel also shows IMU chip temperature.
5. Select a microphone metric in Threshold counter to count crossings, and export recordings before refreshing.

The microphone is disabled by default; it sends relative loudness/peak (dBFS) rather than raw audio or calibrated sound pressure. The temperature is IMU chip temperature, not skin or room temperature. Battery monitoring is planned. This firmware has not yet been compiled or verified on the physical board; use this sequence for the first bench test.

Official [IMU guide](https://wiki.seeedstudio.com/XIAO-BLE-Sense-IMU-Usage/) and [PDM microphone guide](https://wiki.seeedstudio.com/XIAO-BLE-Sense-PDM-Usage/).

## 6. Seeed XIAO ESP32-C6

Select XIAO_ESP32C6 under Espressif 3.x. Use [WiFiConnectionTest](XIAO-ESP32-C6/WiFiConnectionTest/WiFiConnectionTest.ino) for the Wi-Fi access-point test, or [BLEStreamTest](XIAO-ESP32-C6/BLEStreamTest/BLEStreamTest.ino) for synthetic BLE data. Leave EXTERNAL_ANTENNA=false for the onboard antenna.

- Wi-Fi: connect to the MotionCaptureHub network (bench password MotionTest123) and open the AP address shown in Serial Monitor (typically 192.168.4.1). This diagnostic runs on the ESP itself.
- BLE: keep the computer's Wi-Fi connection, select the C6 profile in MotionCaptureHub and connect to MotionCaptureHub. Test synthetic samples at 50/100/200 Hz before higher rates.
- External antenna tests must use a compatible antenna attached with the board powered off. RF switch GPIO settings are specific to the XIAO C6, not the generic SuperMini.

These are diagnostic sketches, not real-motion firmware. See [Seeed's C6 setup](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/) and [antenna guide](https://wiki.seeedstudio.com/xiao_wifi_usage_esp32c6/).

## 7. Connect to the app and collect data

- Open [MotionCaptureHub](https://aaron-ragsdale.github.io/MotionCaptureHub/) in a desktop Chrome/Edge browser that supports Web Bluetooth.
- If running locally, from the repository root launch `python3 -m http.server 8000` and open http://localhost:8000. Bluetooth requires a supported secure context (HTTPS or localhost).
- Select board type or Auto detect, click Connect BLE, choose your board, then Start stream.
- Check effective sample rate, sequence gaps and sensor readings in diagnostics.
- To record, supply an activity label, start a labeled recording and export CSV/JSON before refreshing. XIAO auxiliary CSV includes device timestamps for alignment.
- The BLE application does not require the laptop to join the ESP's Wi-Fi access point.

## 8. Common problems

| Symptom | First check |
| --- | --- |
| Board package not found | Check Additional Boards Manager URLs and refresh Boards Manager. |
| Header file not found | Install the required library and select the intended board core. |
| Upload port busy | Close serial monitor and other serial applications; reconnect and select the port again. |
| Port repeatedly appears/disappears | Use a known USB data cable, enter the correct board's bootloader, then select the bootloader port. |
| Upload works but serial blank | Re-select port after reset; ESP32 native USB CDC must be enabled. |
| BLE device not visible | Verify Bluetooth is on, use supported desktop browser, try Auto detect, and disconnect other BLE clients. |
| S3 IMU not ready | Verify 3.3 V, common ground, GPIO11/12, address strap and sensor type. |
| XIAO IMU not ready | Verify Sense model and mbed-enabled core; try the official IMU example first. |
| Microphone not reporting | Start a stream, then explicitly enable microphone; verify PDM support and Sense board selection. |
| Slow stream or sequence gaps | Start at a lower rate, keep the tab visible, test at close range and note actual effective rate. |

See the [main README](../README.md) for packet formats, diagnostics, and development status.
