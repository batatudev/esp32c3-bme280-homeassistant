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

## ⚙️ Home Assistant MQTT Setup (Prerequisites)

If you already have Mosquitto Broker and an MQTT user configured in Home Assistant, skip to [Quick Start](#-quick-start).

### 1. Install Mosquitto Broker
1. In Home Assistant, go to **Settings → Add-ons → Add-on Store**.
2. Search for **Mosquitto broker**, click **Install**, enable **Start on boot** and **Watchdog**, then click **Start**.

### 2. Create an MQTT User for Devices
1. Go to **Settings → People → Users** *(if the button is hidden, enable "Advanced Mode" in your user profile)*.
2. Click **Add User**:
   - **Username:** e.g. `mqtt_user`
   - **Password:** choose a secure password
   - Keep **Can only log in from local network** enabled and **Administrator** disabled.
3. Click **Create**.

### 3. Enable the MQTT Integration
1. Go to **Settings → Devices & Services**.
2. If Home Assistant auto-detected Mosquitto, click **Configure** on the MQTT card and submit default settings.
3. If not detected automatically, click **Add Integration** → search for **MQTT** → select **MQTT** and submit.

### 4. Find your Home Assistant IP
1. Go to **Settings → System → Network**.
2. Note your local **IPv4 Address** (e.g. `192.168.0.4`).

---

## 🚀 Quick Start

### 1. Flash the Firmware

#### Option A: Easy Browser Flashing (No programming tools needed)
1. Download **`esp32c3-meteo-v2.1.0-factory-web-install.bin`** from the [Releases](https://github.com/batatudev/esp32c3-bme280-homeassistant/releases) section.
2. Connect your ESP32-C3 via USB-C to your PC and open [web.esphome.io](https://web.esphome.io) in **Chrome** or **Edge**.
3. Click **Connect**, select your board's serial COM port.
4. Click **Install**, choose the downloaded factory `.bin` file, and flash it!

#### Option B: Build with PlatformIO (For developers)
1. Open this repository in **VS Code** with the **PlatformIO** extension installed.
2. Select the `esp32-c3-supermini` environment in the bottom status bar.
3. Connect your board via USB-C and click **Upload**.

---

### 2. First Boot Configuration
1. After flashing, the ESP32 broadcasts a Wi-Fi network named **`Meteo-Setup`**.
2. Connect to it using your phone or laptop (Captive Portal opens automatically, or browse to `http://192.168.4.1`).
3. Fill in the configuration:
   - **Wi-Fi:** Select your 2.4 GHz home Wi-Fi and enter the password.
   - **MQTT Broker:** Your Home Assistant IP (e.g. `192.168.0.4`).
   - **MQTT Port:** `1883`.
   - **MQTT Username & Password:** The `mqtt_user` credentials created earlier.
   - **Device Name:** Name displayed in Home Assistant (e.g. `Living Room Meteo`).
   - **Altitude [m]:** Your local altitude in meters (for accurate sea-level barometric pressure).
4. Click **Save**.
5. The device connects to your Wi-Fi, registers all entities in Home Assistant via MQTT Auto-Discovery, and enters Deep Sleep!

---

### 3. Entering Service Mode (Web UI / OTA)
By default, the device stays in Deep Sleep to prevent self-heating. When you need to calibrate settings, view logs, or perform wireless updates:

- **From Home Assistant:** Turn on the **Service Mode (Web/OTA)** switch. The device will stay awake on its next wake-up.
- **From Hardware:** Press `RST`, and while the blue LED is lit for 1.5s, press the `BOOT` button.
- Open `http://<device_ip>` or `http://meteo-xxxxxx.local` in your browser to view the real-time Web UI, adjust temperature offset, switch language (EN/PL), or upload new firmware via `/update`.

---

## 📄 License
This project is licensed under the [MIT License](LICENSE).
