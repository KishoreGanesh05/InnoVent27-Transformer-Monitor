// Analytics.cpp — Tier 2 physics math
#include "Analytics.h"
#include <math.h>

// --- Shared FeatureVector (written by Core 0, read by Core 1) ---
static FeatureVector sharedFV;

// --- Cross-core mutex ---
SemaphoreHandle_t featureVectorMutex = NULL;

// ============================================================
// Private helpers
// ============================================================

// Compute RMS of a float array
static float computeRMS(float* samples, int count) {
  float sumSq = 0.0f;
  for (int i = 0; i < count; i++) {
    sumSq += samples[i] * samples[i];
  }
  return sqrtf(sumSq / (float)count);
}

// Compute power factor via cross-correlation of V and I arrays
static float computePowerFactor(float* vSamples, float* iSamples, int count) {
  float sumVI = 0.0f;
  float sumV2 = 0.0f;
  float sumI2 = 0.0f;
  for (int k = 0; k < count; k++) {
    sumVI += vSamples[k] * iSamples[k];
    sumV2 += vSamples[k] * vSamples[k];
    sumI2 += iSamples[k] * iSamples[k];
  }
  float denom = sqrtf(sumV2) * sqrtf(sumI2);
  if (denom < 1e-9f) return 0.0f;
  return sumVI / denom;
}

// ============================================================
// analyticsInit — create the cross-core mutex
// ============================================================
void analyticsInit() {
  featureVectorMutex = xSemaphoreCreateMutex();
}

// ============================================================
// analyticsCompute — Tier 2 feature extraction
// adcBuffer layout per sample i: [I_feeder, I_tx, V_feeder, V_tx]
// Total buffer length = numSamples * 4
// ============================================================
void analyticsCompute(float* adcBuffer, int numSamples, float temp) {
  // Separate interleaved buffer into per-channel arrays
  // Using stack arrays sized for one 50Hz window
  float i_in[numSamples];
  float i_out[numSamples];
  float v_in[numSamples];
  float v_out[numSamples];

  for (int s = 0; s < numSamples; s++) {
    int base = s * 4;
    i_in[s]  = adcBuffer[base + 0];  // A0: feeder current
    i_out[s] = adcBuffer[base + 1];  // A1: TX current
    v_in[s]  = adcBuffer[base + 2];  // A2: feeder voltage
    v_out[s] = adcBuffer[base + 3];  // A3: TX voltage
  }

  // --- Step 1: RMS for V_in, I_in, V_out, I_out ---
  float v_in_rms  = computeRMS(v_in, numSamples);
  float i_in_rms  = computeRMS(i_in, numSamples);
  float v_out_rms = computeRMS(v_out, numSamples);
  float i_out_rms = computeRMS(i_out, numSamples);

  // --- Step 2: Power factor via cross-correlation ---
  float pf_in  = computePowerFactor(v_in, i_in, numSamples);
  float pf_out = computePowerFactor(v_out, i_out, numSamples);

  // --- Step 3: Pin = V_in_rms × I_in_rms × PF_in ---
  float Pin = v_in_rms * i_in_rms * pf_in;

  // --- Step 4: Pout = V_out_rms × I_out_rms × PF_out ---
  float Pout = v_out_rms * i_out_rms * pf_out;

  // --- Step 5: eta_meas = Pout / Pin ---
  float eta_meas = (Pin > 1e-9f) ? (Pout / Pin) : 0.0f;

  // --- Step 6: eta_pred = BASELINE_EFF - (THERMAL_COEFF × (temp - 25.0)) ---
  float eta_pred = BASELINE_EFF - (THERMAL_COEFF * (temp - 25.0f));

  // --- Step 7: eff_delta = eta_pred - eta_meas ---
  float eff_delta = eta_pred - eta_meas;

  // --- Write to shared FeatureVector under mutex ---
  if (xSemaphoreTake(featureVectorMutex, portMAX_DELAY) == pdTRUE) {
    sharedFV.v_in_rms  = v_in_rms;
    sharedFV.i_in_rms  = i_in_rms;
    sharedFV.v_out_rms = v_out_rms;
    sharedFV.i_out_rms = i_out_rms;
    sharedFV.pf_in     = pf_in;
    sharedFV.pf_out    = pf_out;
    sharedFV.eff_delta = eff_delta;
    sharedFV.temp      = temp;
    sharedFV.fresh     = true;
    xSemaphoreGive(featureVectorMutex);
  }
}

// ============================================================
// analyticsGetVector — thread-safe copy for Core 1
// ============================================================
FeatureVector analyticsGetVector() {
  FeatureVector copy = {};
  if (xSemaphoreTake(featureVectorMutex, portMAX_DELAY) == pdTRUE) {
    copy = sharedFV;
    sharedFV.fresh = false;
    xSemaphoreGive(featureVectorMutex);
  }
  return copy;
}
