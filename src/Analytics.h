// Analytics.h — Tier 2 physics math
#ifndef ANALYTICS_H
#define ANALYTICS_H

#include <Arduino.h>
#include "Config.h"

// --- Shared data structure (from steering) ---
struct FeatureVector {
  float v_in_rms;
  float i_in_rms;
  float v_out_rms;
  float i_out_rms;
  float pf_in;
  float pf_out;
  float eff_delta;
  float temp;
  bool  fresh; // true when Tier 2 has written new data
};

// Cross-core mutex — declared here, defined in Analytics.cpp
extern SemaphoreHandle_t featureVectorMutex;

// Creates the mutex. Call once during setup().
void analyticsInit();

// Runs Tier 2 calculations on adcBuffer (numSamples * 4 floats)
// and writes results into the shared FeatureVector under mutex.
// adcBuffer layout per sample: [I_feeder, I_tx, V_feeder, V_tx]
void analyticsCompute(float* adcBuffer, int numSamples, float temp);

// Acquires mutex, copies shared FeatureVector, releases mutex, returns copy.
FeatureVector analyticsGetVector();

#endif // ANALYTICS_H
