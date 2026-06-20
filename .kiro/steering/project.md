# Project: InnoVent-27 Edge AI Transformer & Feeder Monitor

## Platform
- MCU: ESP32-S3 dual-core
- Framework: Arduino + FreeRTOS
- Language: C++

## Hard constraints — never violate these
- Zero blocking delay() calls anywhere in the codebase
- Core 0: ADC sampling + Tier 1 + Tier 2 only
- Core 1: TFLite inference + WiFi + MQTT only
- All cross-core FeatureVector access must use mutex
- DS18B20 must use async millis() polling only
- ADS1115 over I2C at 400kHz Fast Mode
- Tier 1 must return immediately on trip — no fallthrough

## File structure
- Config.h — all constants and thresholds only, no logic
- Sensors.h / Sensors.cpp — ADS1115 + DS18B20 reads
- Analytics.h / Analytics.cpp — Tier 2 physics math
- Telemetry.h / Telemetry.cpp — MQTT publish
- main.ino — FreeRTOS task setup and state machine loop

## Hardware pin assignments
- ADS1115 SDA: GPIO21
- ADS1115 SCL: GPIO22
- DS18B20 data: GPIO4 with 4.7kΩ pull-up to 3.3V
- Trip relay GPIO: GPIO25 (OUTPUT, active HIGH)
- ADS1115 I2C address: 0x48

## ADS1115 channel assignments
- A0: Feeder current (SCT-013-030, biased at 1.65V)
- A1: TX secondary current (SCT-013-030, biased at 1.65V)
- A2: Feeder voltage (ZMPT101B module output)
- A3: TX secondary voltage (ZMPT101B module output)

## Software Architecture — 3-Tier State Machine

### Tier 1 — Deterministic Safety
- Runs every loop iteration on Core 0
- Must complete in under 50 microseconds
- Reads raw ADC values directly
- Checks three hard thresholds:
  1. DS18B20 body temp > 100°C
  2. CT1 or CT2 current RMS > MAX_CURRENT_AMPS
  3. VT1 or VT2 voltage outside 85% to 115% of NOMINAL_VOLTAGE
- If ANY threshold breached:
  - Flip GPIO_TRIP_PIN to HIGH immediately
  - Set global bool tripped = true
  - Publish MQTT: {"status":"TRIPPED","reason":"<cause>"}
  - Return immediately — skip Tier 2 and Tier 3 this loop
- No ML, no heavy math, no functions with unknown execution time
- No delay() calls

### Tier 2 — Physics Feature Extraction
- Runs on Core 0 only after Tier 1 passes (tripped == false)
- Inputs: raw float arrays from ADS1115 over one full 50Hz window
- Calculations in this exact order:
  1. RMS for V_in, I_in, V_out, I_out
  2. Power factor via cross-correlation of V and I arrays
  3. Pin = V_in_rms x I_in_rms x PF_in
  4. Pout = V_out_rms x I_out_rms x PF_out
  5. eta_meas = Pout / Pin
  6. eta_pred = BASELINE_EFF - (THERMAL_COEFF x (temp - 25.0))
  7. eff_delta = eta_pred - eta_meas
- Output: writes 7 values into shared FeatureVector struct
- Must acquire mutex before writing to FeatureVector
- Must release mutex immediately after writing

### Tier 3 — Edge Inference
- Runs on Core 1 via FreeRTOS task every 500ms
- Must acquire mutex before reading FeatureVector
- Must release mutex immediately after reading
- Inputs: FeatureVector struct only — never raw sensor arrays
- Runs three placeholder functions in order:
  1. runAutoencoder(fv) returns float reconstruction error
  2. computeHealthScore(eff_delta, anomaly, temp) returns int 0-100
  3. estimateRUL(temp_trend) returns int hours remaining
- After all three complete, publish JSON over MQTT
- These are placeholders — function signatures must not change
  when real TFLite Micro model replaces them later

## Shared data structure

```cpp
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
```

## MQTT payload format

```json
{
  "v_in": 0.0,
  "v_out": 0.0,
  "i_in": 0.0,
  "i_out": 0.0,
  "efficiency": 0.0,
  "health_score": 0,
  "anomaly": false,
  "rul_hours": 0
}
```

## Libraries to use
- Adafruit ADS1X15 — for ADS1115
- OneWire + DallasTemperature — for DS18B20
- PubSubClient — for MQTT
- ArduinoJson — for JSON payload building
- WiFi.h — built into ESP32 Arduino core
