# 🌍 TerraLab

A science education project that monitors **water, soil, and air quality** using an ESP32 microcontroller and a live web dashboard.

## 🔬 Sensors

| Sensor | Measures | Mux Channel |
|--------|----------|-------------|
| DS18B20 | Water Temperature | Direct (GPIO 4) |
| pH Sensor | Water pH | Ch 0 |
| TDS Sensor | Total Dissolved Solids | Ch 1 |
| Turbidity Sensor | Water Clarity | Ch 2 |
| MQ-135 | Air Quality (CO₂, NH₃) | Ch 3 |
| MQ-7 | Carbon Monoxide | Ch 4 |
| Soil Moisture 1 | Soil Moisture Zone A | Ch 5 |
| Soil Moisture 2 | Soil Moisture Zone B | Ch 6 |

## ⚡ Hardware

- **ESP32 Dev Board**
- **CD4051 Multiplexer** — routes 7 analog sensors through one ADC pin (GPIO 36)
- **DS18B20** — waterproof temperature probe on GPIO 4

## 🚀 Getting Started

### Prerequisites
- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- USB cable for ESP32

### Setup
1. Clone this repo
2. Update Wi-Fi credentials in `src/main.cpp` (lines 11-12):
   ```cpp
   const char *ssid = "YourWiFiName";
   const char *password = "YourWiFiPassword";
   ```
3. Upload the dashboard files to the ESP32 filesystem:
   ```
   pio run --target uploadfs
   ```
4. Upload the firmware:
   ```
   pio run --target upload
   ```
5. Open Serial Monitor at **115200 baud** to see live readings
6. Open the IP address shown in Serial Monitor in your browser to view the dashboard

### Fallback (No Wi-Fi)
If Wi-Fi connection fails, the ESP32 creates a hotspot:
- **SSID:** `TerraLab`
- **Password:** `science123`
- **Dashboard:** `http://192.168.4.1`

## 📁 Project Structure

```
TerraLab/
├── src/main.cpp        # ESP32 firmware (PlatformIO)
├── TerraLab.ino        # Same firmware (Arduino IDE)
├── platformio.ini      # PlatformIO config
├── data/               # Dashboard files (uploaded to LittleFS)
│   ├── index.html
│   ├── style.css
│   ├── app.js
│   └── chart.min.js
└── README.md
```
