#pragma once

#define FW_VERSION            "2.1.1"
#define HOSTNAME_PREFIX       "meteo"

// Default language on first boot: 0 = English, 1 = Polish (can be switched live in Web UI)
#define DEFAULT_LANG_PL       0

// Default station settings (editable in Captive Portal, Web UI & Home Assistant)
#define DEFAULT_DEVICE_NAME   "Weather Station"
#define DEFAULT_ALTITUDE_M    0.0f
#define DEFAULT_INTERVAL_MIN  3

// Optional Home Assistant entities (1 = enabled, 0 = disabled)
#define ENABLE_DEW_POINT      1
#define ENABLE_PRESSURE_TREND 1
#define ENABLE_COMFORT        1
#define ENABLE_WEB_URL_ENTITY 1
#define ENABLE_RAW_PRESSURE   0   // Disabled by default
#define ENABLE_BOOT_COUNT     0   // Disabled by default

// Timing & Watchdog
#define SERVICE_MEAS_MS       30000UL
#define TREND_STEP_MIN        15UL
#define TREND_SLOTS           12
#define WDT_TIMEOUT_S         45