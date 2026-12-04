#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include "config.h"
#include "board_config.h"
#include "app_state.h"
#include "lang.h"
#include "mqtt_ha.h"

static String baseTopic;
static String topicState;
static String topicLedState, topicLedSet;
static String topicOffsetState, topicOffsetSet;
static String topicIntervalState, topicIntervalSet;
static String topicServiceState, topicServiceSet;
static String topicCmdRestart;

void buildMqttTopics() {
  baseTopic          = "meteo/" + nodeId;
  topicState         = baseTopic + "/state";
  topicLedState      = baseTopic + "/led/state";
  topicLedSet        = baseTopic + "/led/set";
  topicOffsetState   = baseTopic + "/offset/state";
  topicOffsetSet     = baseTopic + "/offset/set";
  topicIntervalState = baseTopic + "/interval/state";
  topicIntervalSet   = baseTopic + "/interval/set";
  topicServiceState  = baseTopic + "/service/state";
  topicServiceSet    = baseTopic + "/service/set";
  topicCmdRestart    = baseTopic + "/cmd/restart";
}

static void fillMetaObjects(JsonDocument& doc) {
  JsonObject dev = doc["device"].to<JsonObject>();
  JsonArray ids = dev["identifiers"].to<JsonArray>();
  ids.add(nodeId);
  dev["name"] = cfg.devName;
  dev["model"] = BOARD_MODEL_NAME;
  dev["manufacturer"] = "DIY SmartHome";
  dev["sw_version"] = FW_VERSION;
  dev["configuration_url"] = "http://" + WiFi.localIP().toString();

  JsonObject orig = doc["origin"].to<JsonObject>();
  orig["name"] = "ESP32 Meteo MQTT";
  orig["sw_version"] = FW_VERSION;
}

static void pubDiscoverySensor(const char* objId, const char* name, const char* valTpl,
                               const char* unit, const char* devClass, const char* stateClass,
                               const char* category, const char* icon, int precision = -1) {
  JsonDocument doc;
  doc["name"] = name;
  doc["unique_id"] = nodeId + "_" + objId;
  doc["state_topic"] = topicState;
  doc["value_template"] = valTpl;
  doc["expire_after"] = (cfg.intervalMin * 3UL * 60UL) + 60UL; // 3 pominięte cykle + 60 s zapasu
  if (unit)       doc["unit_of_measurement"] = unit;
  if (devClass)   doc["device_class"] = devClass;
  if (stateClass) doc["state_class"] = stateClass;
  if (category)   doc["entity_category"] = category;
  if (icon)       doc["icon"] = icon;
  if (precision >= 0) doc["suggested_display_precision"] = precision;
  fillMetaObjects(doc);

  String discTopic = "homeassistant/sensor/" + nodeId + "/" + objId + "/config";
  char payload[1536];
  size_t len = serializeJson(doc, payload, sizeof(payload));
  if (len > 0 && len < sizeof(payload)) {
    mqtt.publish(discTopic.c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }
}

static void removeDiscoveryEntity(const char* comp, const char* objId) {
  String t = String("homeassistant/") + comp + "/" + nodeId + "/" + objId + "/config";
  mqtt.publish(t.c_str(), "", true);
  mqtt.loop();
  delay(5);
}

void pubAllDiscovery() {
  // Clean up legacy or disabled entities
  removeDiscoveryEntity("sensor", "heap");
  removeDiscoveryEntity("button", "measure");
  if (!ENABLE_DEW_POINT)      removeDiscoveryEntity("sensor", "dew_point");
  if (!ENABLE_PRESSURE_TREND) removeDiscoveryEntity("sensor", "pressure_trend");
  if (!ENABLE_COMFORT)        removeDiscoveryEntity("sensor", "comfort");
  if (!ENABLE_RAW_PRESSURE)   removeDiscoveryEntity("sensor", "pressure_raw");
  if (!ENABLE_BOOT_COUNT)     removeDiscoveryEntity("sensor", "boots");
  if (!ENABLE_WEB_URL_ENTITY) removeDiscoveryEntity("sensor", "web_url");
  if (LED_PIN < 0)            removeDiscoveryEntity("switch", "led");

  // --- Core weather sensors ---
  pubDiscoverySensor("temperature", TR("Temperature", "Temperatura"), "{{ value_json.temp }}",
                     "°C", "temperature", "measurement", nullptr, nullptr, 1);
  pubDiscoverySensor("humidity", TR("Humidity", "Wilgotność"), "{{ value_json.hum }}",
                     "%", "humidity", "measurement", nullptr, nullptr, 1);
  pubDiscoverySensor("pressure", TR("Pressure", "Ciśnienie"), "{{ value_json.press_sea }}",
                     "hPa", "atmospheric_pressure", "measurement", nullptr, nullptr, 1);

#if ENABLE_DEW_POINT
  pubDiscoverySensor("dew_point", TR("Dew Point", "Punkt rosy"), "{{ value_json.dew_point }}",
                     "°C", "temperature", "measurement", nullptr, "mdi:thermometer-water", 1);
#endif
#if ENABLE_PRESSURE_TREND
  pubDiscoverySensor("pressure_trend", TR("Pressure Trend", "Tendencja ciśnienia"), "{{ value_json.trend }}",
                     nullptr, nullptr, nullptr, nullptr, "mdi:trending-up");
#endif
#if ENABLE_COMFORT
  pubDiscoverySensor("comfort", TR("Air Comfort", "Komfort powietrza"), "{{ value_json.comfort }}",
                     nullptr, nullptr, nullptr, nullptr, "mdi:home-thermometer");
#endif

  // --- Diagnostic sensors ---
  pubDiscoverySensor("rssi", TR("Wi-Fi Signal", "Siła Wi-Fi"), "{{ value_json.rssi }}",
                     "dBm", "signal_strength", "measurement", "diagnostic", nullptr);
  pubDiscoverySensor("uptime", TR("Uptime", "Czas pracy"), "{{ value_json.uptime_str }}",
                     nullptr, nullptr, nullptr, "diagnostic", "mdi:timer-outline");
  pubDiscoverySensor("ip", TR("IP Address", "Adres IP"), "{{ value_json.ip }}",
                     nullptr, nullptr, nullptr, "diagnostic", "mdi:ip-network");

#if ENABLE_WEB_URL_ENTITY
  pubDiscoverySensor("web_url", TR("Web Panel", "Panel WWW"), "{{ value_json.web_url }}",
                     nullptr, nullptr, nullptr, "diagnostic", "mdi:web");
#endif
#if ENABLE_RAW_PRESSURE
  pubDiscoverySensor("pressure_raw", TR("Local Pressure", "Ciśnienie lokalne"), "{{ value_json.press_raw }}",
                     "hPa", "atmospheric_pressure", "measurement", "diagnostic", nullptr, 1);
#endif
#if ENABLE_BOOT_COUNT
  pubDiscoverySensor("boots", TR("Measurements", "Liczba pomiarów"), "{{ value_json.boot_count }}",
                     nullptr, nullptr, "total_increasing", "diagnostic", "mdi:counter");
#endif

  // --- Switch: Service Mode ---
  {
    JsonDocument doc;
    doc["name"] = TR("Service Mode (Web/OTA)", "Tryb serwisowy (WWW/OTA)");
    doc["unique_id"] = nodeId + "_service";
    doc["state_topic"] = topicServiceState;
    doc["command_topic"] = topicServiceSet;
    doc["payload_on"] = "ON";
    doc["payload_off"] = "OFF";
    doc["retain"] = true;
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:wrench-clock";
    fillMetaObjects(doc);
    char payload[1280];
    serializeJson(doc, payload, sizeof(payload));
    mqtt.publish(("homeassistant/switch/" + nodeId + "/service/config").c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }

  // --- Switch: Status LED ---
#if LED_PIN >= 0
  {
    JsonDocument doc;
    doc["name"] = TR("Status LED", "Dioda statusu");
    doc["unique_id"] = nodeId + "_led";
    doc["state_topic"] = topicLedState;
    doc["command_topic"] = topicLedSet;
    doc["payload_on"] = "ON";
    doc["payload_off"] = "OFF";
    doc["retain"] = true;
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:led-on";
    fillMetaObjects(doc);
    char payload[1280];
    serializeJson(doc, payload, sizeof(payload));
    mqtt.publish(("homeassistant/switch/" + nodeId + "/led/config").c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }
#endif

  // --- Number: Measure Interval ---
  {
    JsonDocument doc;
    doc["name"] = TR("Measure Interval", "Interwał pomiaru");
    doc["unique_id"] = nodeId + "_interval";
    doc["state_topic"] = topicIntervalState;
    doc["command_topic"] = topicIntervalSet;
    doc["min"] = 1;
    doc["max"] = 60;
    doc["step"] = 1;
    doc["unit_of_measurement"] = "min";
    doc["mode"] = "box";
    doc["retain"] = true;
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:sleep";
    fillMetaObjects(doc);
    char payload[1280];
    serializeJson(doc, payload, sizeof(payload));
    mqtt.publish(("homeassistant/number/" + nodeId + "/interval/config").c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }

  // --- Number: Temperature Offset ---
  {
    JsonDocument doc;
    doc["name"] = TR("Temperature Offset", "Korekta temperatury");
    doc["unique_id"] = nodeId + "_temp_offset";
    doc["state_topic"] = topicOffsetState;
    doc["command_topic"] = topicOffsetSet;
    doc["min"] = -5.0;
    doc["max"] = 5.0;
    doc["step"] = 0.1;
    doc["unit_of_measurement"] = "°C";
    doc["mode"] = "box";
    doc["retain"] = true;
    doc["entity_category"] = "config";
    doc["icon"] = "mdi:thermometer-plus";
    fillMetaObjects(doc);
    char payload[1280];
    serializeJson(doc, payload, sizeof(payload));
    mqtt.publish(("homeassistant/number/" + nodeId + "/temp_offset/config").c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }

  // --- Button: Restart ---
  {
    JsonDocument doc;
    doc["name"] = TR("Restart Device", "Restart urządzenia");
    doc["unique_id"] = nodeId + "_restart";
    doc["command_topic"] = topicCmdRestart;
    doc["payload_press"] = "PRESS";
    doc["device_class"] = "restart";
    doc["entity_category"] = "config";
    fillMetaObjects(doc);
    char payload[1280];
    serializeJson(doc, payload, sizeof(payload));
    mqtt.publish(("homeassistant/button/" + nodeId + "/restart/config").c_str(), payload, true);
    mqtt.loop();
    delay(10);
  }

  addLog("HA Auto-Discovery sent (%s)", cfg.langPl ? "PL" : "EN");
}

void publishStatesToMqtt() {
  if (!mqtt.connected() || !curData.valid) return;

  JsonDocument doc;
  doc["temp"]       = curData.temp;
  doc["hum"]        = curData.hum;
  doc["press_sea"]  = curData.pressSea;
  doc["press_raw"]  = curData.pressRaw;
  doc["dew_point"]  = curData.dewPoint;
  doc["trend"]      = curData.trend;
  doc["comfort"]    = curData.comfort;
  doc["rssi"]       = WiFi.RSSI();
  doc["uptime_str"] = formatUptime(currentUptimeMin());
  doc["boot_count"] = rtcBootCount;
  doc["ip"]         = WiFi.localIP().toString();
  doc["web_url"]    = "http://" + WiFi.localIP().toString();

  char payload[640];
  serializeJson(doc, payload, sizeof(payload));
  // retain = false, żeby stare pomiary nie odświeżały licznika expire_after po restarcie HA
  if (mqtt.publish(topicState.c_str(), payload, false)) {
    addLog("MQTT -> T:%.1fC H:%.1f%% P:%.1fhPa", curData.temp, curData.hum, curData.pressSea);
  }
}

void publishControlStates() {
  if (!mqtt.connected()) return;
  mqtt.publish(topicServiceState.c_str(), serviceMode ? "ON" : "OFF", true);
  mqtt.publish(topicLedState.c_str(), cfg.ledEnabled ? "ON" : "OFF", true);

  char buf[16];
  snprintf(buf, sizeof(buf), "%.1f", cfg.tempOffset);
  mqtt.publish(topicOffsetState.c_str(), buf, true);

  snprintf(buf, sizeof(buf), "%lu", (unsigned long)cfg.intervalMin);
  mqtt.publish(topicIntervalState.c_str(), buf, true);
}

static void mqttCallback(char* topic, byte* payload, unsigned int length) {
  char msg[64];
  unsigned int copyLen = (length < sizeof(msg) - 1) ? length : (sizeof(msg) - 1);
  memcpy(msg, payload, copyLen);
  msg[copyLen] = '\0';
  String t = String(topic);

  if (t == topicServiceSet) {
    bool req = (strcmp(msg, "ON") == 0);
    if (req != serviceMode) {
      serviceMode = req;
      mqtt.publish(topicServiceState.c_str(), serviceMode ? "ON" : "OFF", true);
      addLog("HA: Service Mode -> %s", serviceMode ? "ON" : "OFF");
      if (!serviceMode) exitServiceToSleep = true;
    }
  }
  else if (t == topicLedSet) {
    bool req = (strcmp(msg, "ON") == 0);
    if (req != cfg.ledEnabled) {
      cfg.ledEnabled = req;
      prefs.putBool("led_en", cfg.ledEnabled);
      setLed(false);
      mqtt.publish(topicLedState.c_str(), cfg.ledEnabled ? "ON" : "OFF", true);
      addLog("HA: Status LED -> %s", cfg.ledEnabled ? "ON" : "OFF");
    }
  }
  else if (t == topicIntervalSet) {
    uint32_t val = constrain((uint32_t)atoi(msg), 1U, 60U);
    if (val != cfg.intervalMin) {
      cfg.intervalMin = val;
      prefs.putUInt("interval", cfg.intervalMin);
      char buf[12];
      snprintf(buf, sizeof(buf), "%lu", (unsigned long)cfg.intervalMin);
      mqtt.publish(topicIntervalState.c_str(), buf, true);
      pubAllDiscovery(); // Aktualizacja expire_after w HA pod nowy interwał
      addLog("HA: Interval -> %s min", buf);
    }
  }
  else if (t == topicOffsetSet) {
    float val = roundf(constrain(atof(msg), -5.0f, 5.0f) * 10.0f) / 10.0f;
    if (fabsf(val - cfg.tempOffset) > 0.01f) {
      cfg.tempOffset = val;
      prefs.putFloat("t_offset", cfg.tempOffset);
      char buf[12];
      snprintf(buf, sizeof(buf), "%.1f", cfg.tempOffset);
      mqtt.publish(topicOffsetState.c_str(), buf, true);
      addLog("HA: Temp offset -> %s C", buf);
      forceMeasure = true;
    }
  }
  else if (t == topicCmdRestart && serviceMode) {
    addLog("HA: Restarting...");
    mqtt.loop();
    delay(150);
    ESP.restart();
  }
}

bool connectMqttOnce(uint32_t timeoutMs) {
  if (strlen(cfg.mqttHost) == 0 || WiFi.status() != WL_CONNECTED) return false;
  mqtt.setBufferSize(2048);
  mqtt.setCallback(mqttCallback);
  mqtt.setServer(cfg.mqttHost, atoi(cfg.mqttPort));

  unsigned long start = millis();
  while (!mqtt.connected() && (millis() - start < timeoutMs)) {
    bool ok = (strlen(cfg.mqttUser) > 0)
              ? mqtt.connect(nodeId.c_str(), cfg.mqttUser, cfg.mqttPass)
              : mqtt.connect(nodeId.c_str());
    if (ok) break;
    delay(250);
  }

  if (!mqtt.connected()) {
    addLog("MQTT connect err rc=%d", mqtt.state());
    return false;
  }

  mqtt.subscribe(topicServiceSet.c_str());
  mqtt.subscribe(topicLedSet.c_str());
  mqtt.subscribe(topicIntervalSet.c_str());
  mqtt.subscribe(topicOffsetSet.c_str());
  if (serviceMode) mqtt.subscribe(topicCmdRestart.c_str());

  unsigned long waitCmd = millis();
  while (millis() - waitCmd < 350) {
    mqtt.loop();
    delay(10);
  }

  if (!rtcDiscoverySent) {
    pubAllDiscovery();
    rtcDiscoverySent = true;
  }
  publishControlStates();
  return true;
}