#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_sleep.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <WiFiManager.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>
#include <stdarg.h>

#include "config.h"
#include "board_config.h"
#include "app_state.h"
#include "lang.h"
#include "web_ui.h"
#include "sensor.h"
#include "mqtt_ha.h"

// ================= RTC MEMORY =================
RTC_DATA_ATTR bool     rtcDiscoverySent = false;
RTC_DATA_ATTR uint32_t rtcBootCount     = 0;
RTC_DATA_ATTR uint32_t rtcElapsedMin    = 0;
RTC_DATA_ATTR uint32_t rtcLastTrendMin  = 0;
RTC_DATA_ATTR float    rtcPressHist[TREND_SLOTS];
RTC_DATA_ATTR int      rtcHistCount     = 0;
RTC_DATA_ATTR int      rtcHistIdx       = 0;
RTC_DATA_ATTR uint8_t  rtcBmeAddr       = 0;

RTC_DATA_ATTR bool     rtcWifiValid     = false;
RTC_DATA_ATTR uint8_t  rtcBssid[6]      = {0};
RTC_DATA_ATTR int32_t  rtcChannel       = 0;
RTC_DATA_ATTR uint32_t rtcIp            = 0;
RTC_DATA_ATTR uint32_t rtcGw            = 0;
RTC_DATA_ATTR uint32_t rtcMask          = 0;
RTC_DATA_ATTR uint32_t rtcDns           = 0;

// ================= GLOBAL STATE =================
Config cfg;
Preferences prefs;
SensorData curData;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
WebServer server(80);
HTTPUpdateServer httpUpdater;

bool serviceMode        = false;
bool forceMeasure       = false;
bool exitServiceToSleep = false;
bool shouldSaveWm       = false;

String nodeId;
String mdnsHost;

String logBuf[LOG_MAX];
int logHead  = 0;
int logCount = 0;

static unsigned long lastMeasureMs = 0;
static unsigned long lastMqttTryMs = 0;
static unsigned long bootPressMs   = 0;

// ================= HELPERS =================
void addLog(const char* fmt, ...) {
  char msg[140];
  va_list args;
  va_start(args, fmt);
  vsnprintf(msg, sizeof(msg), fmt, args);
  va_end(args);

  unsigned long sec = millis() / 1000;
  char line[164];
  snprintf(line, sizeof(line), "[%02lu:%02lu:%02lu] %s",
           (sec / 3600) % 24, (sec / 60) % 60, sec % 60, msg);

  Serial.println(line);
  logBuf[logHead] = String(line);
  logHead = (logHead + 1) % LOG_MAX;
  if (logCount < LOG_MAX) logCount++;
}

void setLed(bool on) {
#if LED_PIN >= 0
  if (!cfg.ledEnabled && !serviceMode) {
    digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW);
    return;
  }
  bool level = LED_ACTIVE_LOW ? !on : on;
  digitalWrite(LED_PIN, level ? HIGH : LOW);
#else
  (void)on;
#endif
}

uint32_t currentUptimeMin() {
  return rtcElapsedMin + (millis() / 60000UL);
}

String formatUptime(uint32_t totalMin) {
  uint32_t days  = totalMin / 1440UL;
  uint32_t hours = (totalMin % 1440UL) / 60UL;
  uint32_t mins  = totalMin % 60UL;
  char buf[24];
  if (days > 0)       snprintf(buf, sizeof(buf), "%lud %02luh %02lum", (unsigned long)days, (unsigned long)hours, (unsigned long)mins);
  else if (hours > 0) snprintf(buf, sizeof(buf), "%luh %02lum", (unsigned long)hours, (unsigned long)mins);
  else                snprintf(buf, sizeof(buf), "%lum", (unsigned long)mins);
  return String(buf);
}

static void saveConfigCallback() {
  shouldSaveWm = true;
}

static void loadConfig() {
  prefs.begin("meteo", false);
  strlcpy(cfg.mqttHost, prefs.getString("mqtt_host", "").c_str(), sizeof(cfg.mqttHost));
  strlcpy(cfg.mqttPort, prefs.getString("mqtt_port", "1883").c_str(), sizeof(cfg.mqttPort));
  strlcpy(cfg.mqttUser, prefs.getString("mqtt_user", "").c_str(), sizeof(cfg.mqttUser));
  strlcpy(cfg.mqttPass, prefs.getString("mqtt_pass", "").c_str(), sizeof(cfg.mqttPass));
  strlcpy(cfg.devName,  prefs.getString("dev_name", DEFAULT_DEVICE_NAME).c_str(), sizeof(cfg.devName));
  cfg.altitude    = prefs.getFloat("altitude", DEFAULT_ALTITUDE_M);
  cfg.tempOffset  = prefs.getFloat("t_offset", 0.0f);
  cfg.ledEnabled  = prefs.getBool("led_en", true);
  cfg.intervalMin = constrain(prefs.getUInt("interval", DEFAULT_INTERVAL_MIN), 1U, 60U);
  cfg.langPl      = prefs.getBool("lang_pl", DEFAULT_LANG_PL != 0);
  cfg.wifiOk      = prefs.getBool("wifi_ok", true);
}

void saveConfigToNvs() {
  prefs.putString("mqtt_host", cfg.mqttHost);
  prefs.putString("mqtt_port", cfg.mqttPort);
  prefs.putString("mqtt_user", cfg.mqttUser);
  prefs.putString("mqtt_pass", cfg.mqttPass);
  prefs.putString("dev_name",  cfg.devName);
  prefs.putFloat("altitude",   cfg.altitude);
  prefs.putFloat("t_offset",   cfg.tempOffset);
  prefs.putBool("led_en",      cfg.ledEnabled);
  prefs.putUInt("interval",    cfg.intervalMin);
  prefs.putBool("lang_pl",     cfg.langPl);
  prefs.putBool("wifi_ok",     cfg.wifiOk);
}

// ================= DEEP SLEEP =================
static void goToDeepSleep() {
  if (mqtt.connected()) {
    mqtt.loop();
    delay(80);
    mqtt.disconnect();
  }
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_OFF);

  rtcElapsedMin += cfg.intervalMin;
  uint64_t sleepUs = (uint64_t)cfg.intervalMin * 60ULL * 1000000ULL;
  Serial.printf("[SLEEP] Sleeping for %lu min...\n", (unsigned long)cfg.intervalMin);
  Serial.flush();

  esp_sleep_enable_timer_wakeup(sleepUs);
  esp_deep_sleep_start();
}

// ================= FAST WI-FI & PORTAL =================
static bool connectWifiFast() {
  wifi_config_t wcfg;
  memset(&wcfg, 0, sizeof(wcfg));
  esp_wifi_get_config(WIFI_IF_STA, &wcfg);
  if (strlen((const char*)wcfg.sta.ssid) == 0) {
    return false;
  }

  const char* pass = (strlen((const char*)wcfg.sta.password) > 0)
                     ? (const char*)wcfg.sta.password : nullptr;

  if (rtcWifiValid && rtcIp != 0) {
    WiFi.config(IPAddress(rtcIp), IPAddress(rtcGw), IPAddress(rtcMask), IPAddress(rtcDns));
    WiFi.begin((const char*)wcfg.sta.ssid, pass, rtcChannel, rtcBssid, true);

    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 4500UL) {
      delay(25);
    }
    if (WiFi.status() == WL_CONNECTED) return true;

    rtcWifiValid = false;
    WiFi.disconnect(false, false);
    WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  }

  WiFi.begin();
  unsigned long t1 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t1 < 12000UL) {
    delay(50);
  }

  if (WiFi.status() == WL_CONNECTED) {
    rtcIp      = (uint32_t)WiFi.localIP();
    rtcGw      = (uint32_t)WiFi.gatewayIP();
    rtcMask    = (uint32_t)WiFi.subnetMask();
    rtcDns     = (uint32_t)WiFi.dnsIP();
    rtcChannel = WiFi.channel();
    if (WiFi.BSSID() != nullptr) memcpy(rtcBssid, WiFi.BSSID(), 6);
    rtcWifiValid = true;
    return true;
  }

  return false;
}

static void runConfigPortal() {
  WiFiManager wm;
  wm.setSaveParamsCallback(saveConfigCallback);
  wm.setBreakAfterConfig(true);
  wm.setConnectTimeout(20);
  wm.setConfigPortalTimeout(180);
  wm.setAPCallback([](WiFiManager* myWm) {
    WiFi.setTxPower(WIFI_TX_POWER_AP);
    Serial.println("[AP] Config Portal active: Meteo-Setup");
  });

  char altStr[10];
  snprintf(altStr, sizeof(altStr), "%.0f", cfg.altitude);

  WiFiManagerParameter p_host("mqtt_host", "MQTT Broker IP", cfg.mqttHost, sizeof(cfg.mqttHost));
  WiFiManagerParameter p_port("mqtt_port", "MQTT Port", cfg.mqttPort, sizeof(cfg.mqttPort));
  WiFiManagerParameter p_user("mqtt_user", "MQTT Username", cfg.mqttUser, sizeof(cfg.mqttUser));
  WiFiManagerParameter p_pass("mqtt_pass", "MQTT Password", cfg.mqttPass, sizeof(cfg.mqttPass));
  WiFiManagerParameter p_name("dev_name",  "HA Device Name", cfg.devName, sizeof(cfg.devName));
  WiFiManagerParameter p_alt("altitude",   "Altitude [m]", altStr, sizeof(altStr));

  wm.addParameter(&p_host);
  wm.addParameter(&p_port);
  wm.addParameter(&p_user);
  wm.addParameter(&p_pass);
  wm.addParameter(&p_name);
  wm.addParameter(&p_alt);

  setLed(true);
  wm.startConfigPortal("Meteo-Setup");
  setLed(false);

  if (shouldSaveWm) {
    strlcpy(cfg.mqttHost, p_host.getValue(), sizeof(cfg.mqttHost));
    strlcpy(cfg.mqttPort, p_port.getValue(), sizeof(cfg.mqttPort));
    strlcpy(cfg.mqttUser, p_user.getValue(), sizeof(cfg.mqttUser));
    strlcpy(cfg.mqttPass, p_pass.getValue(), sizeof(cfg.mqttPass));
    strlcpy(cfg.devName,  p_name.getValue(), sizeof(cfg.devName));
    cfg.altitude = atof(p_alt.getValue());
    cfg.wifiOk   = false; // Require 1 successful Wi-Fi connection before sleeping on error
    saveConfigToNvs();
    rtcWifiValid = false;
    rtcDiscoverySent = false;
  }
  ESP.restart();
}

// ================= WEB SERVER (SERVICE MODE) =================
static void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", WEB_UI_HTML);
  });
  server.on("/favicon.ico", HTTP_GET, []() {
    server.send(204);
  });

  server.on("/api/data", HTTP_GET, []() {
    JsonDocument doc;
    doc["dev_name"]     = cfg.devName;
    doc["altitude"]     = (int)cfg.altitude;
    doc["ip"]           = WiFi.localIP().toString();
    doc["mdns"]         = mdnsHost + ".local";
    doc["rssi"]         = WiFi.RSSI();
    doc["temp"]         = curData.temp;
    doc["hum"]          = curData.hum;
    doc["press_sea"]    = curData.pressSea;
    doc["press_raw"]    = curData.pressRaw;
    doc["dew_point"]    = curData.dewPoint;
    doc["trend"]        = curData.trend;
    doc["comfort"]      = curData.comfort;
    doc["temp_offset"]  = cfg.tempOffset;
    doc["interval_min"] = cfg.intervalMin;
    doc["uptime_str"]   = formatUptime(currentUptimeMin());
    doc["mqtt_ok"]      = mqtt.connected();
    doc["lang_pl"]      = cfg.langPl;
    doc["mqtt_host"]    = cfg.mqttHost;
    doc["mqtt_port"]    = cfg.mqttPort;
    doc["mqtt_user"]    = cfg.mqttUser;

    JsonArray arr = doc["logs"].to<JsonArray>();
    int start = (logCount < LOG_MAX) ? 0 : logHead;
    for (int i = 0; i < logCount; i++) {
      arr.add(logBuf[(start + i) % LOG_MAX]);
    }
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
  });

  server.on("/api/measure", HTTP_POST, []() {
    forceMeasure = true;
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/lang", HTTP_POST, []() {
    cfg.langPl = !cfg.langPl;
    prefs.putBool("lang_pl", cfg.langPl);
    refreshDerivedTexts();
    rtcDiscoverySent = false;
    if (mqtt.connected()) {
      pubAllDiscovery();
      rtcDiscoverySent = true;
      publishControlStates();
      publishStatesToMqtt();
    }
    addLog("Language -> %s", cfg.langPl ? "PL" : "EN");
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/settings", HTTP_POST, []() {
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain")) != DeserializationError::Ok) {
      server.send(400, "text/plain", "Bad JSON");
      return;
    }
    strlcpy(cfg.mqttHost, doc["mqtt_host"] | cfg.mqttHost, sizeof(cfg.mqttHost));
    strlcpy(cfg.mqttPort, doc["mqtt_port"] | cfg.mqttPort, sizeof(cfg.mqttPort));
    strlcpy(cfg.mqttUser, doc["mqtt_user"] | cfg.mqttUser, sizeof(cfg.mqttUser));
    const char* newPass = doc["mqtt_pass"] | "";
    if (strlen(newPass) > 0) {
      strlcpy(cfg.mqttPass, newPass, sizeof(cfg.mqttPass));
    }
    strlcpy(cfg.devName, doc["dev_name"] | cfg.devName, sizeof(cfg.devName));
    cfg.altitude    = doc["altitude"] | cfg.altitude;
    cfg.intervalMin = constrain((uint32_t)(doc["interval"] | cfg.intervalMin), 1U, 60U);
    cfg.tempOffset  = roundf(constrain((float)(doc["offset"] | cfg.tempOffset), -5.0f, 5.0f) * 10.0f) / 10.0f;

    saveConfigToNvs();
    rtcDiscoverySent = false;
    if (mqtt.connected()) mqtt.disconnect();
    forceMeasure = true;
    addLog("Web UI: Settings saved");
    server.send(200, "text/plain", "OK");
  });

  server.on("/api/sleep", HTTP_POST, []() {
    server.send(200, "text/plain", "OK");
    if (mqtt.connected()) {
      String svcOffTopic = "meteo/" + nodeId + "/service/set";
      String svcStTopic  = "meteo/" + nodeId + "/service/state";
      mqtt.publish(svcStTopic.c_str(), "OFF", true);
      mqtt.publish(svcOffTopic.c_str(), "OFF", true);
    }
    exitServiceToSleep = true;
  });

  server.on("/api/portal", HTTP_POST, []() {
    server.send(200, "text/plain", "OK");
    prefs.putBool("portal", true);
    delay(300);
    ESP.restart();
  });

  server.on("/api/restart", HTTP_POST, []() {
    server.send(200, "text/plain", "OK");
    delay(300);
    ESP.restart();
  });

  Update.onProgress([](size_t curr, size_t total) {
    (void)curr; (void)total;
    esp_task_wdt_reset();
  });
  httpUpdater.setup(&server);
  server.begin();
}

static void initWatchdog() {
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  esp_task_wdt_config_t wdtCfg = {
    .timeout_ms = WDT_TIMEOUT_S * 1000,
    .idle_core_mask = 0,
    .trigger_panic = true
  };
  esp_task_wdt_reconfigure(&wdtCfg);
  esp_task_wdt_add(NULL);
#else
  esp_task_wdt_init(WDT_TIMEOUT_S, true);
  esp_task_wdt_add(NULL);
#endif
}

// ================= SETUP =================
void setup() {
#if LED_PIN >= 0
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW);
#endif
#if BTN_PIN >= 0
  pinMode(BTN_PIN, INPUT_PULLUP);
#endif

  Serial.begin(115200);
  loadConfig();
  rtcBootCount++;

  // 1. Cold BME280 reading BEFORE turning on Wi-Fi
  Wire.begin(I2C_SDA, I2C_SCL);
  readSensorCold();

  // 2. Check physical button window on manual reset / power-on
  bool forcePortal = prefs.getBool("portal", false);
  if (forcePortal) prefs.putBool("portal", false);

#if BTN_PIN >= 0
  esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();
  if (wakeCause != ESP_SLEEP_WAKEUP_TIMER && !forcePortal) {
    setLed(true);
    unsigned long win = millis();
    while (millis() - win < 1500UL) {
      if (digitalRead(BTN_PIN) == LOW) {
        delay(50);
        if (digitalRead(BTN_PIN) == LOW) {
          serviceMode = true;
          unsigned long hold = millis();
          while (digitalRead(BTN_PIN) == LOW && millis() - hold < 3000UL) delay(20);
          if (millis() - hold >= 3000UL) forcePortal = true;
          break;
        }
      }
      delay(20);
    }
    setLed(false);
  }
#endif

  // 3. Identifiers & Wi-Fi setup
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_TX_POWER_STA);

  String mac = WiFi.macAddress();
  mac.replace(":", "");
  String suffix = mac.substring(6);
  suffix.toLowerCase();
  nodeId   = "esp32c3_" + suffix;
  mdnsHost = String(HOSTNAME_PREFIX) + "-" + suffix;
  WiFi.setHostname(mdnsHost.c_str());

  buildMqttTopics();

  if (forcePortal) {
    runConfigPortal();
  }

  if (!connectWifiFast()) {
    wifi_config_t wcfg;
    esp_wifi_get_config(WIFI_IF_STA, &wcfg);
    if (strlen((const char*)wcfg.sta.ssid) == 0 || !cfg.wifiOk) {
      runConfigPortal(); // Open portal if never configured or last saved password failed
    }
    Serial.println("[WIFI] Router unreachable, sleeping until next cycle.");
    goToDeepSleep();
  }

  if (!cfg.wifiOk) {
    cfg.wifiOk = true;
    prefs.putBool("wifi_ok", true);
  }

  if (connectMqttOnce()) {
    publishStatesToMqtt();
    if (cfg.ledEnabled && !serviceMode) {
      setLed(true);
      delay(20);
      setLed(false);
    }
  }

  // 4. Sleep immediately unless Service Mode was requested
  if (!serviceMode) {
    goToDeepSleep();
  }

  // --- SERVICE MODE (Web UI + OTA + Modem Sleep 80MHz) ---
  setCpuFrequencyMhz(80);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  WiFi.setAutoReconnect(true);

  if (MDNS.begin(mdnsHost.c_str())) {
    MDNS.addService("http", "tcp", 80);
  }
  ArduinoOTA.setHostname(mdnsHost.c_str());
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    esp_task_wdt_reset();
  });
  ArduinoOTA.begin();

  setupWebServer();
  initWatchdog();
  lastMeasureMs = millis();
  addLog("Service Mode: http://%s (http://%s.local)",
         WiFi.localIP().toString().c_str(), mdnsHost.c_str());
}

// ================= LOOP (SERVICE MODE ONLY) =================
void loop() {
  esp_task_wdt_reset();

  if (exitServiceToSleep) {
    delay(200);
    goToDeepSleep();
  }

  if (WiFi.status() == WL_CONNECTED && !mqtt.connected() && millis() - lastMqttTryMs > 5000UL) {
    lastMqttTryMs = millis();
    connectMqttOnce(2000);
  }
  mqtt.loop();
  server.handleClient();
  ArduinoOTA.handle();

#if BTN_PIN >= 0
  if (digitalRead(BTN_PIN) == LOW) {
    if (bootPressMs == 0) bootPressMs = millis();
    else if (millis() - bootPressMs > 3000UL) {
      prefs.putBool("portal", true);
      delay(200);
      ESP.restart();
    }
  } else {
    bootPressMs = 0;
  }
#endif

  if (forceMeasure || (millis() - lastMeasureMs >= SERVICE_MEAS_MS)) {
    forceMeasure = false;
    lastMeasureMs = millis();
    if (readSensorCold()) {
      publishStatesToMqtt();
    }
  }

  delay(30);
}