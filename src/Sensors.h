// Sensors.h — ADS1115 + DS18B20 reads
#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "Config.h"

// Initialise ADS1115 (I2C 400kHz) and DS18B20 (async mode)
void sensorsInit();

// Read all 4 ADS1115 channels in sequence into buffer.
// Buffer layout per sample: [I_feeder, I_tx, V_feeder, V_tx]
// Total buffer length must be numSamples * 4.
void sensorsReadADC(float* buffer, int numSamples);

// Non-blocking DS18B20 polling using millis(). Call every loop iteration.
void sensorsPollTemp();

// Returns the last valid DS18B20 temperature reading in °C.
float sensorsGetTemp();

#endif // SENSORS_H
