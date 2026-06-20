// Config.h — All constants and thresholds only, no logic
#ifndef CONFIG_H
#define CONFIG_H

// ============================================================
// 1. WiFi Credentials
// ============================================================
#define WIFI_SSID          ""
#define WIFI_PASSWORD      ""

// ============================================================
// 2. MQTT Settings
// ============================================================
#define MQTT_BROKER        "192.168.1.100"
#define MQTT_PORT          1883
#define MQTT_TOPIC_TELEM   "transformer/telemetry"
#define MQTT_TOPIC_ALERT   "transformer/alert"

// ============================================================
// 3. ADS1115 Settings
// ============================================================
#define ADS1115_ADDR       0x48
#define ADS1115_RATE       RATE_ADS1X15_860SPS
#define ADS1115_GAIN       GAIN_ONE

// ============================================================
// 4. Safety Thresholds
// ============================================================
#define MAX_TEMP_C         100.0f
#define MAX_CURRENT_AMPS   30.0f
#define NOMINAL_VOLTAGE    12.0f
#define VOLTAGE_SAG_FACTOR 0.85f
#define VOLTAGE_SWELL_FACTOR 1.15f

// ============================================================
// 5. Calibration Factors
// ============================================================
#define CT_CALIBRATION     30.0f
#define VT_CALIBRATION     12.0f
#define ADC_VREF           3.3f
#define ADC_MIDPOINT       1.65f

// ============================================================
// 6. Thermal Regression Constants
// ============================================================
#define BASELINE_EFF       0.97f
#define THERMAL_COEFF      0.0005f

// ============================================================
// 7. Health Score Weights
// ============================================================
#define WEIGHT_EFF_DELTA   0.5f
#define WEIGHT_ANOMALY     0.3f
#define WEIGHT_TEMP        0.2f

// ============================================================
// 8. Timing
// ============================================================
#define TIER3_INTERVAL_MS  500
#define TEMP_POLL_INTERVAL_MS 800

// ============================================================
// 9. GPIO
// ============================================================
#define GPIO_TRIP_PIN      25
#define GPIO_DS18B20       4

#endif // CONFIG_H
