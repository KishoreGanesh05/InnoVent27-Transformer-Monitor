// Telemetry.h — MQTT publish
#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <Arduino.h>
#include "Config.h"
#include "Analytics.h"

// Connects WiFi and configures MQTT client. Call once in setup().
void telemetryInit();

// Non-blocking WiFi/MQTT reconnect + client loop. Call every iteration.
void telemetryLoop();

// Build JSON payload from FeatureVector + inference results, publish to telemetry topic.
void telemetryPublish(FeatureVector fv, int healthScore, bool anomaly, int rulHours);

// Publish hard trip alert immediately to alert topic.
void telemetryAlert(const char* reason);

#endif // TELEMETRY_H
