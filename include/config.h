#pragma once

// ============================================================
//  TUNING LEVERS — edit these when calibrating on real hardware.
//  No logic here, just values. This is the file you'll touch most.
// ============================================================

// ---- Timing ----
#define POST_INTERVAL_MS      30000   // test: post + print every 30s (real build: deep sleep instead)
#define SAMPLE_WINDOW_MS      6000    // how long to watch the LED each cycle
#define SAMPLE_INTERVAL_MS    120     // ms between samples within the window

// ---- Sensor ----
// Gain: raise (16X/64X) if signal is dim; lower (1X) if Clear saturates (~65535).
#define APDS_GAIN             APDS9960_AGAIN_16X

// ---- On/off detection (Clear channel) ----
// Peak clear below this across the window => power_off.
// RAISE if high ambient makes "off" look "on".
#define OFF_CLEAR_THRESHOLD   100

// ---- Color dominance (normalized: channel / clear) ----
// RAISE *_MIN / COLOR_MARGIN if ambient flattens colors and you get wrong/unknown calls.
#define COLOR_MARGIN          0.08    // dominant channel must beat the others by this
#define RED_MIN               0.30
#define GREEN_MIN             0.45    // green reads strong on this sensor
#define BLUE_MIN              0.20    // blue often reads weaker

// Don't compute color ratios on frames dimmer than this (prevents ratio explosions
// when Clear is near the noise floor). Frames below this are treated as "dark".
#define MIN_CLEAR_FOR_COLOR   60

// ---- Steady vs flashing ----
#define FLASH_MIN_TRANSITIONS 2       // >= this many on/off transitions => candidate flashing
#define FLASH_MIN_RANGE       150     // AND (max-min) clear must exceed this — kills false
                                      // "flashing" from noise on a dim steady LED
#define FLASH_HI_FRAC         0.60    // "lit" threshold  = min + (max-min)*HI
#define FLASH_LO_FRAC         0.35    // "dark" threshold = min + (max-min)*LO  (hysteresis)

// ---- Hardware pins (C6 Feather, generic board target) ----
#define PIN_I2C_POWER         20
#define PIN_SDA               19
#define PIN_SCL               18

// ---- Deep sleep ----
#define SLEEP_SECONDS         600      // 30s for TEST value. Set to 600 (10 min) for deployment.

// ---- Fault flash-count decoding ----
// When red is detected, extend the window to catch >= 2 full fault cycles.
// Faults flash N times (1-12), pause ~1s, repeat. We count pulses per group.
#define SAMPLE_WINDOW_FAULT_MS 28000  // longer window when red seen (catch 2 cycles)
#define FAULT_GAP_MS           700    // a gap >= this (ms) marks the end of a flash group