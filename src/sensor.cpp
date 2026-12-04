#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include "config.h"
#include "board_config.h"
#include "app_state.h"
#include "lang.h"
#include "sensor.h"

static Adafruit_BME280 bme;
static bool bmeOk = false;

static float calcDewPoint(float t, float rh) {
  if (rh < 0.1f) rh = 0.1f;
  const float a = 17.625f;
  const float b = 243.04f;
  float gamma = logf(rh / 100.0f) + (a * t) / (b + t);
  return (b * gamma) / (a - gamma);
}

static String calcComfort(float t, float rh) {
  if (rh < 30.0f) return TR("Too dry", "Za sucho");
  if (rh > 65.0f) return TR("Too humid (mold risk)", "Za wilgotno (ryzyko plesni)");
  if (t < 18.0f)  return TR("Chilly", "Chlodno");
  if (t > 26.0f)  return TR("Too warm", "Za cieplo");
  if (rh >= 40.0f && rh <= 60.0f && t >= 19.0f && t <= 24.5f) {
    return TR("Optimal", "Optymalnie");
  }
  return TR("Normal", "W normie");
}

static void updatePressureTrend(float currentSeaPress, bool addSample) {
  uint32_t nowMin = currentUptimeMin();
  if (rtcHistCount == 0) {
    rtcPressHist[0] = currentSeaPress;
    rtcHistCount = 1;
    rtcLastTrendMin = nowMin;
    curData.trend = TR("Collecting data", "Zbieranie danych");
    return;
  }

  if (addSample && (nowMin - rtcLastTrendMin >= TREND_STEP_MIN)) {
    rtcLastTrendMin = nowMin;
    if (rtcHistCount < TREND_SLOTS) {
      rtcPressHist[rtcHistCount++] = currentSeaPress;
    } else {
      rtcPressHist[rtcHistIdx] = currentSeaPress;
      rtcHistIdx = (rtcHistIdx + 1) % TREND_SLOTS;
    }
  }

  if (rtcHistCount < 2) {
    curData.trend = TR("Collecting data", "Zbieranie danych");
    return;
  }

  float oldest = (rtcHistCount < TREND_SLOTS) ? rtcPressHist[0] : rtcPressHist[rtcHistIdx];
  float delta = currentSeaPress - oldest;
  const char* label = TR("Steady", "Stabilne");
  if (delta >= 3.0f)       label = TR("Rising rapidly", "Szybki wzrost");
  else if (delta >= 1.0f)  label = TR("Rising", "Rosnie");
  else if (delta <= -3.0f) label = TR("Falling rapidly", "Szybki spadek");
  else if (delta <= -1.0f) label = TR("Falling", "Spada");

  char buf[44];
  snprintf(buf, sizeof(buf), "%s (%+.1f hPa)", label, delta);
  curData.trend = String(buf);
}

void refreshDerivedTexts() {
  if (!curData.valid) return;
  curData.comfort = calcComfort(curData.temp, curData.hum);
  updatePressureTrend(curData.pressSea, false);
}

bool readSensorCold() {
  if (!bmeOk) {
    if (rtcBmeAddr == 0x76 || rtcBmeAddr == 0x77) {
      bmeOk = bme.begin(rtcBmeAddr, &Wire);
    }
    if (!bmeOk) {
      if (bme.begin(0x76, &Wire))      { rtcBmeAddr = 0x76; bmeOk = true; }
      else if (bme.begin(0x77, &Wire)) { rtcBmeAddr = 0x77; bmeOk = true; }
    }
    if (!bmeOk) {
      addLog("ERR: BME280 not found (0x76/0x77)!");
      return false;
    }
    bme.setSampling(Adafruit_BME280::MODE_FORCED,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::SAMPLING_X1,
                    Adafruit_BME280::FILTER_OFF);
  }

  bme.takeForcedMeasurement();

  float rawT = bme.readTemperature();
  float h    = bme.readHumidity();
  float p    = bme.readPressure() / 100.0f;

  if (isnan(rawT) || isnan(h) || isnan(p) || p < 300.0f) {
    addLog("ERR: Invalid BME280 reading");
    bmeOk = false;
    return false;
  }

  curData.temp     = roundf((rawT + cfg.tempOffset) * 100.0f) / 100.0f;
  curData.hum      = roundf(h * 100.0f) / 100.0f;
  curData.pressRaw = roundf(p * 100.0f) / 100.0f;
  curData.pressSea = roundf(bme.seaLevelForAltitude(cfg.altitude, p) * 100.0f) / 100.0f;
  curData.dewPoint = roundf(calcDewPoint(curData.temp, curData.hum) * 100.0f) / 100.0f;
  curData.comfort  = calcComfort(curData.temp, curData.hum);
  curData.valid    = true;
  updatePressureTrend(curData.pressSea, true);
  return true;
}