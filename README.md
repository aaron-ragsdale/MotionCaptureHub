# MotionCaptureHub

OpenSportsSense motion-sensing platform for wearables, equipment and a future DIY GameBall.

## Board families

| Board | Firmware | Status |
|---|---|---|
| ESP32-S3 SuperMini | [Sketches](firmware/ESP32-S3-SuperMini/) | External MPU6050 and BLE diagnostics |
| XIAO nRF52840 Sense | [XIAOSenseMotion.ino](firmware/XIAO-nRF52840-Sense/XIAOSenseMotion/XIAOSenseMotion.ino) | Onboard IMU, microphone metrics and temperature; bench validation pending |
| XIAO ESP32-C6 | [Sketches](firmware/XIAO-ESP32-C6/) | Legacy connection tests, board-specific RF switch |
| ESP32 WROOM DevKit | [Notes](firmware/ESP32-WROOM-DevKit/) | Planned breakout firmware; not yet supported |
| XIAO nRF52840 regular | [Notes](firmware/XIAO-nRF52840-Regular/) | Planned; external IMU required |

[Open MotionCaptureHub](https://aaron-ragsdale.github.io/MotionCaptureHub/). Select Auto detect or a supported board before connecting. Auto detect uses the existing service UUID; explicit selection narrows the chooser by advertised name. Only the Sense exposes the additional sensor panel. Existing S3 firmware is unchanged.

## XIAO nRF52840 Sense: onboard sensor test

1. Install **Seeed nRF52 mbed-enabled Boards** in Arduino IDE, using the [Seeed setup guide](https://wiki.seeedstudio.com/XIAO_BLE/). Select **Seeed XIAO BLE Sense / nRF52840 Sense** under that package (not the non-mbed core or ESP32).
2. In Library Manager install **ArduinoBLE** and **Seeed Arduino LSM6DS3** (Seeed Studio). PDM is provided by the board package. Use the [official IMU guide](https://wiki.seeedstudio.com/XIAO-BLE-Sense-IMU-Usage/) and [microphone guide](https://wiki.seeedstudio.com/XIAO-BLE-Sense-PDM-Usage/) if troubleshooting.
3. Open [XIAOSenseMotion.ino](firmware/XIAO-nRF52840-Sense/XIAOSenseMotion/XIAOSenseMotion.ino) and upload over USB. No external IMU required; disconnect any unnecessary external circuitry before testing. If USB disappears, double-tap reset for bootloader mode. Serial 115200 is optional.
4. Refresh the web app in desktop Chrome or Edge (HTTPS or localhost). Choose XIAO nRF52840 Sense, Connect BLE, then OSS-XIAO-Sense. Check physical sensor readiness in connection diagnostics. Start at 100 Hz, then test 50 and 200 Hz if needed. Batch is fixed at one packet for this version.
5. Move the board and check acceleration magnitude near 1 g at rest, gyro near zero. Start the 3 s stationary calibration with +Z up. Enable microphone separately; clap nearby and observe RMS and peak. Try a microphone threshold counter. Disable microphone and confirm readings stop. Export auxiliary CSV or labeled JSON before refreshing.
6. Compare effective rate, gaps and stability with SuperMini. Firmware is source-reviewed only; no compile/hardware validation yet. No battery-level estimate, raw audio, Wi-Fi, magnetometer, or environmental sensor is implemented on this board.

### Sensor extension (compatible with current 20-byte motion packets)
The XIAO uses `internal;lsm6ds3;v1;xiao-nrf52840-sense` in info (0004), 0006 for diagnostic status identical to MPU6050, and an additional 0007 notify characteristic. The 12-byte little-endian auxiliary frame is: uint32 device micros, int16 IMU temperature ×100 °C, uint16 PCM RMS, uint16 PCM peak, uint16 flags (bit 0 fresh microphone data, bit 1 mic on, bit 2 temperature valid, bit 3 microphone init failed). Nominal 10 Hz. Control [2,1] enables microphone during a stream, [2,0] disables it. Stop/disconnect disables PDM. Mic metrics describe most recent processed PCM block at 16 kHz; conversion to dBFS in browser, **not calibrated dB SPL**. No audio waveform is transmitted or stored. 50/100/200 Hz polling, 208 Hz hardware ODR and fixed ±16 g/±2000 °/s. Device timestamps allow alignment with motion CSV; labeled JSON includes auxiliary records with trial-relative times. Auxiliary CSV is separate from six-axis CSV. Device calibration still browser-side; no data-ready sync. No stated performance guarantee.

## ESP32-S3 SuperMini: BLE connection test
Upload [BLEConnectionTest.ino](firmware/ESP32-S3-SuperMini/BLEConnectionTest/BLEConnectionTest.ino) using ESP32S3 Dev Module and Arduino-ESP32 3.x. No antenna switching GPIOs or IMU required. Open [BLE diagnostics](diagnostics/ble.html) via GitHub Pages HTTPS (if enabled) or localhost. Choose OSS-S3-BLE-Test and watch one heartbeat per second. Keep Wi-Fi on Mac connected to internet. Test at 1, 5, 10, 15 and 20 m. Source is not compiled or hardware-tested. The existing XIAO C6 firmware is board-specific; do not use its antenna GPIO code on S3.

## ESP32-S3 SuperMini: BLE motion streaming
After the heartbeat test, upload [S3BLEStreamTest.ino](firmware/ESP32-S3-SuperMini/S3BLEStreamTest/S3BLEStreamTest.ino). This uses the same 20-byte protocol as the original C6 streaming test, but no antenna GPIO switching and no Wi-Fi. Open the root index.html via HTTPS or localhost in Chrome, connect to OSS-S3-Motion, and start a 60-second 50 Hz test before increasing to 100, 200 and 400 Hz. The root page supports CSV export. Samples are synthetic, not actual movement; keep the tab visible. Reconnect manually after disconnect. Firmware is not compiled or hardware-tested. No IMU connections required.

See [architecture and roadmap](docs/architecture.md).

## S3 BLE batching V2 (experimental)
Upload [S3BLEBatchTest.ino](firmware/ESP32-S3-SuperMini/S3BLEBatchTest/S3BLEBatchTest.ino), then refresh root dashboard and connect OSS-S3-Motion-V2. Compare batch 1 and 5 at 200/400 Hz, then try 800 Hz. Same 20-byte sample format; notifications concatenate complete samples. Control V2 [1, rate low, rate high, requested batch]. ATT MTU determines the actual batch cap; 5 needs MTU >=103, 10 needs >=203. At MTU 23 it falls back to one sample. Browser cannot force MTU. Separate acquisition task and bounded 256-item FIFO queue. Stats characteristic 0005 returns eight little-endian uint32 counters: scheduled, generated, skipped schedule slots, queue overflow, samples submitted to BLE, notification calls, peer MTU, batch cap. Submitted is not radio delivery confirmation; pending samples at stop and in-flight packets can differ. Stats read may fail on unsupported long-read implementations. V1 remains supported. Experimental source not compiled or hardware-tested. No IMU or Wi-Fi required.

## First bench test: XIAO ESP32-C6 onboard antenna
No IMU or external antenna required. Synthetic samples originate on the real microcontroller, not in the browser.

1. Install Arduino IDE and Espressif Arduino-ESP32 3.x; select XIAO ESP32C6 (or appropriate ESP32-C6 board), USB port.
2. Open firmware/XIAO-ESP32-C6/BLEStreamTest/BLEStreamTest.ino. Leave EXTERNAL_ANTENNA=false and upload. Serial monitor 115200.
3. Clone/download this repository, run `python3 -m http.server 8000` in its root, then open http://localhost:8000 in desktop Chrome or Edge. Alternatively use HTTPS GitHub Pages once enabled manually.
4. Connect BLE, choose MotionCaptureHub, confirm internal antenna. Choose 100 Hz, 1 m, 60 s and start. Export CSV.
5. Repeat at 5, 10, 15, 20 and 30 m, with 50/100/200/400 Hz. USB power bank allows portable test; keep orientation and surroundings consistent.
6. To compare external antenna, power off, attach compatible antenna, set EXTERNAL_ANTENNA=true, upload and repeat. GPIO3 low enables RF switch; GPIO14 low selects onboard, high selects external. Verify against Seeed board revision.

## Protocol
BLE service 84b00001-6a54-4f9b-91a0-6c3d28e5e001. Characteristics suffix first group 0002 notifications, 0003 control write, 0004 info read. Each notification is 20 bytes little-endian: uint32 sequence, uint32 microsecond timestamp (wraps about every 71.6 minutes), six int16 synthetic values (accel mg, gyro 0.1 deg/s). Control [0] stops; [1, rate low byte, rate high byte] starts and resets sequence. No MTU negotiation needed for 20-byte samples. One notification per sample deliberately stresses connection; batching is future optimization. Effective rate and gaps include host and firmware scheduling effects; not pure RF packet loss. Browser does not expose live RSSI. No guarantee of 400 Hz. CSV history in memory only; export before closing.

## Status
ESP32-S3 physical IMU streaming tested by the project owner. XIAO Sense implementation needs compilation and physical bench validation. Future: synchronized sensors, FIFO/data-ready acquisition, battery telemetry, RSSI native diagnostic, enclosure and battery safety validation.

## Physical IMU BLE bench test
Upload `firmware/ESP32-S3-SuperMini/S3IMUTest/S3IMUTest.ino` (SDA GPIO11, SCL GPIO12, VCC 3.3V, common GND, AD0 low). Connect OSS-S3-IMU. Browser reports sensor identity, address, initialization, read errors and chip temperature, even if sensor is absent. No synthetic fallback. Start at 200 Hz, batch 5. MPU6050 assumed (WHO_AM_I 0x68), ±16g/±2000 dps, internal rate 200 Hz; host reads are not data-ready synchronized. Firmware not compiled or hardware tested. Calibration and FIFO/data-ready acquisition are future work.

## Motion Lab
Browser-side six-axis quaternion orientation, stationary +Z-up bias calibration, relative reference, display-only low-pass filter, acceleration and gyro plots, movement metrics, experimental event candidates, labeled CSV/JSON recordings. Existing S3IMUTest firmware works without upload. Hardware ranges and hardware filtering remain fixed; stream rate and batch are configurable. No magnetometer means yaw drift. Recordings preserve original samples and are local to the tab. Direct MLStudio import not implemented. Heuristic motion events need validation.

### Threshold counter
Select calibrated acceleration, gyro, magnitude, spin equivalent or rolling intensity, rising/falling crossings, hysteresis and cooldown. Device timestamps drive crossing detection. Live threshold plot and CSV event export. Settings changes and new streams reset the counter; no firmware changes required.
