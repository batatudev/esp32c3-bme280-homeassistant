# ESP32-C3 & BME280 Weather Station for Home Assistant (MQTT)

A compact, battery-efficient, and accurate Wi-Fi weather sensor designed for **Home Assistant**. Built with **ESP32-C3** and **Bosch BME280**, featuring zero-configuration **MQTT Auto-Discovery**, cold-reading **Deep Sleep** (eliminating self-heating), and an on-demand Service Mode with a Web UI and OTA updates.

> 🖨️ **3D Printed Enclosure:** Download the custom-designed 3D printable case on [MakerWorld](https://makerworld.com/pl/models/3745771-parametric-esp32-c3-supermini-bme280-bmp280-case#profileId-4309227).

---

## ✨ Features

- **No Self-Heating (+12°C Bug Solved):** BME280 measurement is taken cold in Deep Sleep *before* enabling the Wi-Fi radio.
- **Home Assistant MQTT Auto-Discovery:** Seamlessly registers all entities (temperature, humidity, sea-level pressure, dew point, 3-hour pressure trend, comfort index, diagnostics).
- **Offline Detection (`expire_after`):** Entities gracefully transition to `Unavailable` in Home Assistant if the device goes offline.
- **Fast Wi-Fi Connection:** Stores BSSID, channel, and IP in RTC memory (< 0.5s reconnect time).
- **Service Mode (Web UI + OTA):** Toggle a switch in Home Assistant (or press `BOOT` on startup) to keep the device awake, open the dark-mode Web UI, or upload firmware via OTA without USB cables.
- **Bilingual Interface:** Real-time language switch (English / Polish) in Web UI and Home Assistant.
- **Multi-Board Support:** Ready profiles for ESP32-C3 SuperMini, ESP32-C3 DevKit, classic ESP32, and ESP32-S3.

---

## 🔌 Wiring (ESP32-C3 SuperMini / HW-466AB)

| BME280 Pin | ESP32-C3 Pin | Notes |
| :--- | :--- | :--- |
| **VCC / VIN** | **3.3V** | ⚠️ Use 3.3V only! |
| **GND** | **G (GND)** | Ground |
| **SDA** | **GPIO 4** | I2C Data |
| **SCL** | **GPIO 5** | I2C Clock |

*Auto-detects BME280 I2C address (`0x76` or `0x77`).*

---

## 🚀 Quick Start

### 1. Build and Flash
1. Open this project in **VS Code** with the **PlatformIO** extension installed.
2. Select the `esp32-c3-supermini` environment (or match your board).
3. Connect your board via USB-C and click **Upload**.

### 2. First Boot Configuration
1. On first start, the ESP32 broadcasts a Wi-Fi network named **`Meteo-Setup`**.
2. Connect to it with your phone or laptop (Captive Portal pops up, or browse to `192.168.4.1`).
3. Select your home 2.4 GHz Wi-Fi, enter the password, your Home Assistant IP (MQTT Broker), credentials, and your altitude in meters (for accurate sea-level pressure calculation).
4. Click **Save**. The device will connect to your network, send MQTT Auto-Discovery to Home Assistant, and enter Deep Sleep.

### 3. Entering Service Mode (Web UI / OTA)
- **From Home Assistant:** Turn on the **Service Mode (Web/OTA)** switch. The device will stay awake on its next wake-up.
- **From Hardware:** Press `RST`, and while the blue LED turns on for 1.5s, press the `BOOT` button.
- Browse to `http://<device_ip>` or `http://meteo-xxxxxx.local` to view live readings, calibrate offset, or flash updates via `/update`.

---

## 📄 License
This project is licensed under the [MIT License](LICENSE).
