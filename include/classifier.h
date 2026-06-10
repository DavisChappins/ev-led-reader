#pragma once
#include <Arduino.h>
#include "Adafruit_APDS9960.h"

// Result of sampling the charger LED.
struct Reading {
  String   state;        // power_off | ready | vehicle_detected | charging | charged | fault | unknown
  int      faultCode;    // -1 if none
  int      transitions;  // on/off transitions observed (flash evidence)
  float    rn, gn, bn;   // normalized color averages over lit frames
  uint16_t clearPeak;    // brightest Clear seen (max)
  uint16_t clearRange;   // max-min Clear (flash magnitude)
  float    blinkHz;      // estimated flash rate
  // ---- diagnostics (for remote tuning via the POST packet) ----
  uint16_t clearMin;     // dimmest Clear seen (min) — with clearPeak, reconstructs the flash thresholds
  int      litFrames;    // frames that counted as "lit" (color-averaged)
  char     color;        // dominant color the classifier picked: 'G' 'B' 'R' '?'
  bool     flashing;     // final steady/flash decision
};

// Watch the LED for SAMPLE_WINDOW_MS, classify, return the Reading.
// Pass the already-begun APDS9960 instance.
Reading sampleCharger(Adafruit_APDS9960& apds);