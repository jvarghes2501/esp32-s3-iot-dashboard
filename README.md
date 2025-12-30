# ESP32-S3 IoT Control Panel

A web-based control panel for ESP32-S3 featuring Wi‑Fi provisioning, sensor monitoring, and OTA firmware updates. The device hosts its own webpage (HTML/CSS/JS embedded in firmware) so users can connect, configure Wi‑Fi, view sensor readings, and upload new firmware directly from a browser.

## Features

- Wi‑Fi provisioning via web UI (station mode connect)
- OTA firmware updates from the browser
- Environmental sensing (DHT22 temperature/humidity)
- Status indicators for Wi‑Fi connection, signal strength, and sensor values
- Lightweight HTTP server serving embedded assets (index.html, app.css, app.js)

## Project Structure (key parts)

- main/
  - main.c — app entry, starts Wi‑Fi and sensor tasks
  - wifi_app.\* — Wi‑Fi provisioning, event handling, HTTP bridge
  - http_server.\* — Embedded web server and endpoints for OTA, Wi‑Fi, sensors
  - DHT22.\* — temperature/humidity sensor driver and task
  - webpage/ — embedded frontend (index.html, app.css, app.js, jquery)
- CMakeLists.txt / Makefile — build entry points
- sdkconfig — ESP-IDF configuration

## Requirements

- ESP32-S3 development board
- ESP-IDF (v5+ recommended) installed and in PATH
- DHT22 sensor wired to the configured GPIO (see DHT22.c for pin)

## Build & Flash

```bash
idf.py set-target esp32s3
idf.py build
idf.py -p <PORT> flash monitor
```

Replace `<PORT>` with your serial port (e.g., COM3 on Windows). Exit monitor with `Ctrl+]`.

## Using the Web UI

1. Power and flash the device.
2. Connect to the device’s AP or ensure it joins your network (per wifi_app configuration).
3. Open a browser to the device IP (shown in the serial monitor on connect).
4. Use the UI to:
   - Enter SSID/password and connect
   - View temperature/humidity
   - Upload new firmware via OTA

### Screenshots

![Web UI - WiFi Connection](pics/pic1.png)

![Web UI - Sensor Data & Firmware Update](pics/pic2.png)

## Troubleshooting

- If Wi‑Fi fails to connect, verify credentials and signal strength; watch serial logs for errors.
- If OTA upload fails, ensure the BIN fits the partition layout and keep the browser tab open during upload.
- Sensor reads `--`: check wiring/pin config and power for the DHT22.

## License

This project is provided as-is; check included source headers for license terms.
