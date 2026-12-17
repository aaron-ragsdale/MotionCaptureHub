# Architecture direction

MotionCaptureHub is a reusable sensor platform, not a single game. Keep firmware and host applications independent.

- Sensor firmware: IMU acquisition at fixed rate, monotonic timestamps, sequence numbers, calibration metadata, bounded buffering and optional lightweight event recognition.
- Transport adapters: BLE GATT for battery-powered devices, binary WebSocket on a local Wi-Fi network for high-rate streams; JSON for configuration and metadata. Test independently first (shared radio), then coexistence if required.
- Device-host contract: retain the existing 20-byte synthetic stream protocol initially; version future batched frames, include session/device IDs and clock synchronization for multiple sensors, and define units and sensor range explicitly.
- Host: browser or local gateway decodes samples to a common representation. A local Python gateway can connect BLE devices and expose same-origin WebSocket to tablets and laptops. Serve full apps and ML models from laptop or Pi/router hub, not sensor flash. Use HTTPS/WSS where required; HTTPS public pages cannot generally connect to insecure local WebSockets. Local offline deployment should be tested on target browsers.
- ESP32: retain small standalone Wi-Fi setup/diagnostics webpage, no large models or training assets required. Sensor data can be consumed by GameBallLab, MicroBitLab-style motion tools and ML Studio through adapters. Browser UI does not require internet when served locally.
- Security: bench firmware only; add pairing/authentication and device authorization before classroom deployment. Avoid exposing sensor data publicly.

## Phases
1. S3 BLE heartbeat and range test, no IMU.
2. Same synthetic IMU payload over BLE and WebSocket separately; compare effective rate, gaps, delivery jitter, reconnects, and power. Use device timestamps; RTT and one-way latency are different.
3. Real six-axis IMU and calibration, raw plots and CSV, motion metrics with explicit limits (no reliable absolute position from IMU alone).
4. Shared sensor adapters, GameBall/MicroBit-style lab and Blockly games.
5. Hub integration, synchronization, offline deployment, ML export and embedded inference.

Design proposal; not yet implemented beyond existing bench tests.

## Board capabilities
Keep the common 20-byte IMU frame independent of hardware. XIAO Sense advertises its board ID and exposes 0007 for auxiliary microphone levels and chip temperature. Optional capabilities should be detected from firmware, not assumed from the selected board. Future expansion boards should expose separate capability metadata and sensor channels rather than altering the legacy sample layout.
