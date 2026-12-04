#pragma once
#include <WiFi.h>

#if defined(BOARD_ESP32C3_SUPERMINI)
  #define BOARD_MODEL_NAME    "ESP32-C3 SuperMini + BME280"
  #define I2C_SDA             4
  #define I2C_SCL             5
  #define LED_PIN             8
  #define LED_ACTIVE_LOW      1
  #define BTN_PIN             9
  #define WIFI_TX_POWER_STA   WIFI_POWER_11dBm
  #define WIFI_TX_POWER_AP    WIFI_POWER_8_5dBm

#elif defined(BOARD_ESP32C3_DEVKIT)
  #define BOARD_MODEL_NAME    "ESP32-C3 DevKit + BME280"
  #define I2C_SDA             4
  #define I2C_SCL             5
  #define LED_PIN             -1   // GPIO 8 is RGB LED on DevKitM-1
  #define LED_ACTIVE_LOW      0
  #define BTN_PIN             9
  #define WIFI_TX_POWER_STA   WIFI_POWER_19_5dBm
  #define WIFI_TX_POWER_AP    WIFI_POWER_19_5dBm

#elif defined(BOARD_ESP32_DEV)
  #define BOARD_MODEL_NAME    "ESP32 DevKit + BME280"
  #define I2C_SDA             21
  #define I2C_SCL             22
  #define LED_PIN             2
  #define LED_ACTIVE_LOW      0
  #define BTN_PIN             0
  #define WIFI_TX_POWER_STA   WIFI_POWER_19_5dBm
  #define WIFI_TX_POWER_AP    WIFI_POWER_19_5dBm

#elif defined(BOARD_ESP32S3_DEV)
  #define BOARD_MODEL_NAME    "ESP32-S3 DevKitC + BME280"
  #define I2C_SDA             8
  #define I2C_SCL             9
  #define LED_PIN             -1   // GPIO 38/48 is RGB LED on DevKitC-1
  #define LED_ACTIVE_LOW      0
  #define BTN_PIN             0
  #define WIFI_TX_POWER_STA   WIFI_POWER_19_5dBm
  #define WIFI_TX_POWER_AP    WIFI_POWER_19_5dBm

#else
  #define BOARD_MODEL_NAME    "ESP32 Generic + BME280"
  #define I2C_SDA             4
  #define I2C_SCL             5
  #define LED_PIN             -1
  #define LED_ACTIVE_LOW      0
  #define BTN_PIN             -1
  #define WIFI_TX_POWER_STA   WIFI_POWER_19_5dBm
  #define WIFI_TX_POWER_AP    WIFI_POWER_19_5dBm
#endif