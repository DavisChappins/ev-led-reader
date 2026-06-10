#pragma once

// Onboard NeoPixel phase feedback so you can see what the device is doing
// without a serial cable. The whole module compiles to no-ops when
// STATUS_LED_ENABLED is 0 (see config.h) for the low-power deployment build.

enum Phase {
  PH_WAKE,            // waking / booting       — white quick flash
  PH_MEASURE,         // measuring LED          — yellow (held during measure)
  PH_WIFI_CONNECTING, // connecting WiFi        — blue fast blink
  PH_WIFI_OK,         // WiFi connected         — cyan brief
  PH_POSTING,         // posting reading        — purple
  PH_POST_OK,         // POST succeeded         — green held ~2s
  PH_POST_FAIL,       // POST failed / no WiFi  — red 3 blinks
  PH_SLEEP            // going to sleep         — off
};

void statusBegin();
void statusShow(Phase p);
