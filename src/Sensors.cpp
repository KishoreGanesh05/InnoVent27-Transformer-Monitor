// Sensors.cpp — ADS1115 + DS18B20 reads
#include "Sensors.h"

// --- ADS1115 instance ---
static Adafruit_ADS1115 ads;

// --- DS18B20 instances ---
static OneWire oneWire(GPIO_DS18B20);
static DallasTemperature tempSensor(&oneWire);

// --- DS18B20 async state ---
static float lastTemp = 25.0f;
static unsigned long lastTempRequest = 0;
static bool tempRequested = false;

// ============================================================
// sensorsInit — ADS1115 at 400kHz I2C + DS18B20 async
// ============================================================
void sensorsInit() {
  // I2C Fast Mode
  Wire.begin();
  Wire.setClock(400000);

  // ADS1115 setup
  ads.begin(ADS1115_ADDR);
  ads.setGain(ADS1115_GAIN);
  ads.setDataRate(ADS1115_RATE);

  // DS18B20 setup — async mode (no blocking waits)
  tempSensor.begin();
  tempSensor.setWaitForConversion(false);
}

// ============================================================
// sensorsReadADC — read all 4 channels, apply calibration
// Buffer layout per sample index i:
//   buffer[i*4 + 0] = feeder current  (A0, CT calibrated)
//   buffer[i*4 + 1] = TX current      (A1, CT calibrated)
//   buffer[i*4 + 2] = feeder voltage  (A2, VT calibrated)
//   buffer[i*4 + 3] = TX voltage      (A3, VT calibrated)
// ============================================================
void sensorsReadADC(float* buffer, int numSamples) {
  for (int i = 0; i < numSamples; i++) {
    int base = i * 4;

    // Channel A0: feeder current (CT)
    int16_t raw0 = ads.readADC_SingleEnded(0);
    float v0 = ads.computeVolts(raw0);
    buffer[base + 0] = (v0 - ADC_MIDPOINT) * CT_CALIBRATION;

    // Channel A1: TX secondary current (CT)
    int16_t raw1 = ads.readADC_SingleEnded(1);
    float v1 = ads.computeVolts(raw1);
    buffer[base + 1] = (v1 - ADC_MIDPOINT) * CT_CALIBRATION;

    // Channel A2: feeder voltage (VT)
    int16_t raw2 = ads.readADC_SingleEnded(2);
    float v2 = ads.computeVolts(raw2);
    buffer[base + 2] = (v2 - ADC_MIDPOINT) * VT_CALIBRATION;

    // Channel A3: TX secondary voltage (VT)
    int16_t raw3 = ads.readADC_SingleEnded(3);
    float v3 = ads.computeVolts(raw3);
    buffer[base + 3] = (v3 - ADC_MIDPOINT) * VT_CALIBRATION;
  }
}

// ============================================================
// sensorsPollTemp — non-blocking DS18B20 using millis()
// Call every loop iteration. Never uses delay().
// ============================================================
void sensorsPollTemp() {
  unsigned long now = millis();

  if (!tempRequested) {
    // Start a new async conversion request
    tempSensor.requestTemperaturesByIndex(0);
    tempRequested = true;
    lastTempRequest = now;
    return;
  }

  // Check if enough time has elapsed for conversion
  if (tempRequested && (now - lastTempRequest >= TEMP_POLL_INTERVAL_MS)) {
    float t = tempSensor.getTempCByIndex(0);
    if (t != DEVICE_DISCONNECTED_C) {
      lastTemp = t;
    }
    tempRequested = false;
  }
}

// ============================================================
// sensorsGetTemp — return last valid reading
// ============================================================
float sensorsGetTemp() {
  return lastTemp;
}
