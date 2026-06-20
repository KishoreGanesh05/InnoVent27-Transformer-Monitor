// main.ino — FreeRTOS task setup and state machine loop
#include "Config.h"
#include "Sensors.h"
#include "Analytics.h"
#include "Telemetry.h"

// --- Global trip flag (cross-core, volatile) ---
static volatile bool tripped = false;

// --- Anomaly threshold for Tier 3 ---
#define ANOMALY_THRESHOLD 0.3f

// --- ADC buffer size: one full 50Hz window × 4 channels ---
#define ADC_BUFFER_SIZE (40 * 4)

// --- Tier 3 placeholder function declarations ---
float runAutoencoder(const FeatureVector &fv);
int computeHealthScore(float eff_delta, bool anomaly, float temp);
int estimateRUL(float temp);

// ============================================================
// Core 0 Task: ADC sampling + Tier 1 + Tier 2
// ============================================================
void coreZeroTask(void* param) {
  (void)param;

  float adcBuffer[ADC_BUFFER_SIZE];
  const int numSamples = 40;  // 50Hz @ 860SPS ≈ 40 samples per 20ms window

  for (;;) {
    // 1. Read all 4 channels for one full cycle
    sensorsReadADC(adcBuffer, numSamples);

    // 2. Poll DS18B20 (non-blocking, millis-based)
    sensorsPollTemp();

    // ========================================
    // TIER 1 — Deterministic Safety
    // ========================================
    float temp = sensorsGetTemp();

    // Check temperature threshold
    if (temp > MAX_TEMP_C) {
      digitalWrite(GPIO_TRIP_PIN, HIGH);
      tripped = true;
      telemetryAlert("CRITICAL_OVERHEAT");
      continue;  // Skip Tier 2
    }

    // Check current samples against MAX_CURRENT_AMPS
    bool currentTrip = false;
    for (int i = 0; i < numSamples; i++) {
      float i_feeder = adcBuffer[i * 4 + 0];  // A0: feeder current
      float i_tx     = adcBuffer[i * 4 + 1];  // A1: TX current
      if (fabsf(i_feeder) > MAX_CURRENT_AMPS || fabsf(i_tx) > MAX_CURRENT_AMPS) {
        currentTrip = true;
        break;
      }
    }
    if (currentTrip) {
      digitalWrite(GPIO_TRIP_PIN, HIGH);
      tripped = true;
      telemetryAlert("CRITICAL_OVERCURRENT");
      continue;
    }

    // Check voltage samples against sag/swell thresholds
    float vLow  = NOMINAL_VOLTAGE * VOLTAGE_SAG_FACTOR;
    float vHigh = NOMINAL_VOLTAGE * VOLTAGE_SWELL_FACTOR;
    bool voltageTrip = false;
    for (int i = 0; i < numSamples; i++) {
      float v_feeder = adcBuffer[i * 4 + 2];  // A2: feeder voltage
      float v_tx     = adcBuffer[i * 4 + 3];  // A3: TX voltage
      if (v_feeder < vLow || v_feeder > vHigh || v_tx < vLow || v_tx > vHigh) {
        voltageTrip = true;
        break;
      }
    }
    if (voltageTrip) {
      digitalWrite(GPIO_TRIP_PIN, HIGH);
      tripped = true;
      telemetryAlert("CRITICAL_VOLTAGE_EXCURSION");
      continue;
    }

    // ========================================
    // TIER 2 — Physics Feature Extraction
    // ========================================
    analyticsCompute(adcBuffer, numSamples, temp);

    taskYIELD();
  }
}

// ============================================================
// Core 1 Task: Tier 3 Edge Inference + WiFi + MQTT
// ============================================================
void coreOneTask(void* param) {
  (void)param;

  unsigned long lastTier3 = 0;

  for (;;) {
    // 1. MQTT keepalive (non-blocking reconnect)
    telemetryLoop();

    // 2. Tier 3 — every 500ms
    unsigned long now = millis();
    if (now - lastTier3 >= TIER3_INTERVAL_MS) {
      lastTier3 = now;

      if (!tripped) {
        FeatureVector fv = analyticsGetVector();

        if (fv.fresh) {
          // Tier 3 inference
          float error = runAutoencoder(fv);
          bool anomaly = (error > ANOMALY_THRESHOLD);
          int health = computeHealthScore(fv.eff_delta, anomaly, fv.temp);
          int rul = estimateRUL(fv.temp);

          telemetryPublish(fv, health, anomaly, rul);
        }
      }
    }

    vTaskDelay(pdMS_TO_TICKS(10));  // Yield to other Core 1 work
  }
}

// ============================================================
// Arduino setup — runs once
// ============================================================
void setup() {
  Serial.begin(115200);

  // GPIO init
  pinMode(GPIO_TRIP_PIN, OUTPUT);
  digitalWrite(GPIO_TRIP_PIN, LOW);

  // Module init
  sensorsInit();
  analyticsInit();
  telemetryInit();

  // Create Core 0 task: ADC + Tier 1 + Tier 2
  xTaskCreatePinnedToCore(
    coreZeroTask,
    "Core0_Safety",
    8192,
    NULL,
    2,       // Priority 2 (higher = more urgent safety checks)
    NULL,
    0        // Core 0
  );

  // Create Core 1 task: Tier 3 + WiFi + MQTT
  xTaskCreatePinnedToCore(
    coreOneTask,
    "Core1_Inference",
    8192,
    NULL,
    1,       // Priority 1
    NULL,
    1        // Core 1
  );
}

// Arduino loop — unused, all work in FreeRTOS tasks
void loop() {
  vTaskDelete(NULL);
}

// ============================================================
// Tier 3 Placeholder Implementations
// Signatures must not change when real TFLite model replaces them
// ============================================================

// Returns reconstruction error. Mock: 0.05 + small random noise (normal operation).
float runAutoencoder(const FeatureVector &fv) {
  (void)fv;
  float noise = (float)(random(0, 100)) / 2000.0f;  // 0.0 to 0.05
  return 0.05f + noise;
}

// Returns health score 0-100 based on weighted formula.
int computeHealthScore(float eff_delta, bool anomaly, float temp) {
  // Weighted score: higher eff_delta and temp reduce health
  float effPenalty  = fabsf(eff_delta) * WEIGHT_EFF_DELTA * 100.0f;
  float anomPenalty = anomaly ? (WEIGHT_ANOMALY * 100.0f) : 0.0f;
  float tempPenalty = (temp > 60.0f) ? ((temp - 60.0f) / 40.0f * WEIGHT_TEMP * 100.0f) : 0.0f;

  int score = 100 - (int)(effPenalty + anomPenalty + tempPenalty);
  if (score < 0) score = 0;
  if (score > 100) score = 100;
  return score;
}

// Returns estimated remaining useful life in hours.
// Mock: 1000 hours minus temperature-based degradation.
int estimateRUL(float temp) {
  // Above 50°C, degrade faster; each degree above 50 costs ~10 hours
  float degradation = 0.0f;
  if (temp > 50.0f) {
    degradation = (temp - 50.0f) * 10.0f;
  }
  int rul = 1000 - (int)degradation;
  if (rul < 0) rul = 0;
  return rul;
}
