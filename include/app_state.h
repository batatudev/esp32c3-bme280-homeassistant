#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include "config.h"

struct Config {
  char mqttHost[64]    = "";
  char mqttPort[8]     = "1883";
  char mqttUser[32]    = "";
  char mqttPass[32]    = "";
  char devName[32]     = DEFAULT_DEVICE_NAME;
  float altitude       = DEFAULT_ALTITUDE_M;
  float tempOffset     = 0.0f;
  bool ledEnabled      = true;
  uint32_t intervalMin = DEFAULT_INTERVAL_MIN;
  bool langPl          = (DEFAULT_LANG_PL != 0);
  bool wifiOk          = true;
};

struct SensorData {
  float temp     = 0.0f;
  float hum      = 0.0f;
  float pressRaw = 0.0f;
  float pressSea = 0.0f;
  float dewPoint = 0.0f;
  String trend   = "Collecting data";
  String comfort = "Unknown";
  bool valid     = false;
};

constexpr int LOG_MAX = 16;

extern Config cfg;
extern Preferences prefs;
extern SensorData curData;
extern PubSubClient mqtt;

extern bool serviceMode;
extern bool forceMeasure;
extern bool exitServiceToSleep;
extern String nodeId;
extern String mdnsHost;

// RTC variables (defined in main.cpp)
extern bool     rtcDiscoverySent;
extern uint32_t rtcBootCount;
extern uint32_t rtcElapsedMin;
extern uint32_t rtcLastTrendMin;
extern float    rtcPressHist[TREND_SLOTS];
extern int      rtcHistCount;
extern int      rtcHistIdx;
extern uint8_t  rtcBmeAddr;

// WebLog buffer
extern String logBuf[LOG_MAX];
extern int logHead;
extern int logCount;

void addLog(const char* fmt, ...);
void setLed(bool on);
void saveConfigToNvs();
uint32_t currentUptimeMin();
String formatUptime(uint32_t totalMin);