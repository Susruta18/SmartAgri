# AgriSmart ESP32 Telemetry Firmware

Production ESP32 sensor node firmware (`esp32.ino`) that samples soil, microclimate, ambient light, and rainfall every 5 seconds and streams JSON telemetry over HTTPS to the AgriSmart Node.js backend (`POST /api/ingest/sensor`).

---

## Hardware Wiring & Pinout

| Sensor | ESP32 Pin | Protocol | Reading & Notes |
| :--- | :--- | :--- | :--- |
| **DHT22 (AM2302)** | `GPIO4` | Digital | Air temperature (`°C`) & relative humidity (`%`) |
| **Capacitive Soil Moisture v2.0** | `GPIO34` (`ADC1_CH6`) | Analog (12-bit) | 10-sample averaged raw ADC (`soilMoistureRaw`) + calibrated `%` (`soilMoisture`) |
| **YL-83 Rain Sensor (`A0`)** | `GPIO35` (`ADC1_CH7`) | Analog (12-bit) | Raw ADC (`rainRaw`), threshold flag (`rainDetected`), & intensity (`rainIntensity`) |
| **DS18B20 Waterproof Probe** | `GPIO15` | OneWire | Soil temperature (`°C`) — requires a **4.7 kΩ** pull-up resistor between `VCC` and `DATA` |
| **BH1750 Ambient Light** | `GPIO21` (`SDA`) / `GPIO22` (`SCL`) | I2C | Auto-scans I2C bus at boot and initializes `0x23` or `0x5C` for `lightIntensity` (lux) |

> **Why `GPIO34` & `GPIO35`?** Both belong to **ADC1**; ESP32 **ADC2** channels conflict with active Wi-Fi transmission.

---

## Arduino IDE Setup

1. Install board package **`esp32`** by Espressif Systems (`DOIT ESP32 DEVKIT V1` or `ESP32 Dev Module`).
2. Install required libraries via **Sketch → Include Library → Manage Libraries**:
   - `OneWire` (Paul Stoffregen)
   - `DallasTemperature` (Miles Burton)
   - `DHT sensor library` + `Adafruit Unified Sensor` (Adafruit)
   - `BH1750` (Christopher Laws)
3. Copy `arduino_secrets.h.example` to `arduino_secrets.h` (gitignored) and enter your 2.4 GHz Wi-Fi credentials:
   ```cpp
   #pragma once
   #define SECRET_WIFI_SSID "YOUR_WIFI_SSID"
   #define SECRET_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
   ```
4. Verify `SERVER_URL` (`https://smartagri-o2gw.onrender.com/api/ingest/sensor`), `DEVICE_ID`, and optional `DEVICE_SECRET` in [`esp32.ino`](esp32.ino).

---

## Calibration Constants

Calibrate analog bounds using Serial Monitor (`115200` baud) before field installation:

```cpp
const int SOIL_DRY_VALUE = 3200; // ADC reading in dry air/soil
const int SOIL_WET_VALUE = 1200; // ADC reading in wet soil/water

const int RAIN_DRY_VALUE = 4095;
const int RAIN_WET_VALUE = 1000;
const int RAIN_THRESHOLD = 2000; // Values below threshold trigger rainDetected=true
```

---

## Telemetry Payload Contract

```json
{
  "deviceId": "ESP32-001",
  "soilMoisture": 45,
  "soilMoistureRaw": 2410,
  "soilTemperature": 24.50,
  "airTemperature": 26.80,
  "humidity": 64.20,
  "lightIntensity": 320.40,
  "rainDetected": false,
  "rainRaw": 4095,
  "rainIntensity": 0
}
```
