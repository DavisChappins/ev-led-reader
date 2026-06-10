#pragma once
#include <Arduino.h>
#include "Adafruit_APDS9960.h"

// Result of sampling the charger LED.
struct Reading {
  String   state;        // power_off | ready | vehicle_detected | charging | charged | fault | unknown
  int      faultCode;    // -1 if none
  int      transitions;  // on/off transitions observed (flash evidence)
  float    rn, gn, bn;   // normalized color averages over lit frames
  uint16_t clearPeak;    // brightest Clear seen
  uint16_t clearRange;   // max-min Clear (flash magnitude)
  float    blinkHz;      // estimated flash rate
};

// Watch the LED for SAMPLE_WINDOW_MS, classify, return the Reading.
// Pass the already-begun APDS9960 instance.
Reading sampleCharger(Adafruit_APDS9960& apds);