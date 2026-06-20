// Telemetry.cpp — MQTT publish
#include "Telemetry.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// --- Clients ---
static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);

// --- Non-blocking reconnect timing ---
static unsigned long lastWifiAttempt = 0;
static unsigned long lastMqttAttempt = 0;
static const unsigned long RECONNECT_INTERVAL_MS = 5000;

// ============================================================
// telemetryInit — WiFi begin + MQTT server config
// ============================================================
void telemetryInit() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
}

// ============================================================
// telemetryLoop — non-blocking WiFi/MQTT reconnect + loop
// No delay() calls. Retries once per 5 seconds via millis().
// ============================================================
void telemetryLoop() {
  unsigned long now = millis();

  // Non-blocking WiFi reconnect
  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiAttempt >= RECONNECT_INTERVAL_MS) {
      lastWifiAttempt = now;
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;  // Can't do MQTT without WiFi
  }

  // Non-blocking MQTT reconnect
  if (!mqtt.connected()) {
    if (now - lastMqttAttempt >= RECONNECT_INTERVAL_MS) {
      lastMqttAttempt = now;
      mqtt.connect("InnoVent27");
    }
    return;
  }

  mqtt.loop();
}

// ============================================================
// telemetryPublish — build JSON and publish to telemetry topic
// ============================================================
void telemetryPublish(FeatureVector fv, int healthScore, bool anomaly, int rulHours) {
  if (!mqtt.connected()) return;

  StaticJsonDocument<256> doc;
  doc["v_in"]         = fv.v_in_rms;
  doc["v_out"]        = fv.v_out_rms;
  doc["i_in"]         = fv.i_in_rms;
  doc["i_out"]        = fv.i_out_rms;
  doc["efficiency"]   = BASELINE_EFF - fv.eff_delta;
  doc["health_score"] = healthScore;
  doc["anomaly"]      = anomaly;
  doc["rul_hours"]    = rulHours;

  char buffer[256];
  serializeJson(doc, buffer, sizeof(buffer));
  mqtt.publish(MQTT_TOPIC_TELEM, buffer);
}

// ============================================================
// telemetryAlert — publish trip event immediately
// ============================================================
void telemetryAlert(const char* reason) {
  if (!mqtt.connected()) return;

  StaticJsonDocument<128> doc;
  doc["status"] = "TRIPPED";
  doc["reason"] = reason;

  char buffer[128];
  serializeJson(doc, buffer, sizeof(buffer));
  mqtt.publish(MQTT_TOPIC_ALERT, buffer);
}
