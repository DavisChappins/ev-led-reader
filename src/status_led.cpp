#include "status_led.h"
#include "config.h"
#include <Arduino.h>

#if STATUS_LED_ENABLED

#include <Adafruit_NeoPixel.h>

// The C6 Feather's onboard NeoPixel. Power shares the STEMMA / I2C rail on
// PIN_I2C_POWER, which setup() already drives HIGH before statusBegin().
static Adafruit_NeoPixel px(1, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);

void statusBegin() {
  px.begin();
  px.setBrightness(STATUS_LED_BRIGHTNESS);
  px.clear();
  px.show();
}

static void solid(uint8_t r, uint8_t g, uint8_t b) {
  px.setPixelColor(0, px.Color(r, g, b));
  px.show();
}

static void off() {
  px.clear();
  px.show();
}

static void blink(uint8_t r, uint8_t g, uint8_t b, int times, int onMs, int offMs) {
  for (int i = 0; i < times; i++) {
    solid(r, g, b);
    delay(onMs);
    off();
    if (offMs > 0) delay(offMs);
  }
}

void statusShow(Phase p) {
  switch (p) {
    case PH_WAKE:             blink(60, 60, 60, 1, 120, 0); break;       // white quick flash
    case PH_MEASURE:          solid(60, 60, 0); break;                   // yellow (held during measure)
    case PH_WIFI_CONNECTING:  blink(0, 0, 80, 2, 120, 120); break;       // blue fast blink
    case PH_WIFI_OK:          solid(0, 60, 60); delay(300); off(); break;// cyan brief
    case PH_POSTING:          solid(60, 0, 60); break;                   // purple
    case PH_POST_OK:          solid(0, 80, 0);                           // green hold
                              delay(STATUS_POST_OK_HOLD_MS);
                              off(); break;
    case PH_POST_FAIL:        blink(80, 0, 0, 3, 200, 200); break;       // red 3 blinks
    case PH_SLEEP:            off(); break;                              // off
  }
}

#else  // STATUS_LED_ENABLED == 0 — compile the module out for low-power builds.

void statusBegin() {}
void statusShow(Phase) {}

#endif
