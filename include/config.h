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

// ---- Remote debug ----
// Append a nested "dbg" object to each POST: the raw measurements + the
// thresholds that were in effect, so a deployed unit can be tuned from the
// dashboard without serial. Set to 0 once thresholds are dialed in to shrink
// packets back to the lean production set (~200-250 bytes smaller).
#define INCLUDE_DEBUG_JSON    1

// ---- On/off detection (Clear channel) ----
// Peak clear below this across the window => power_off.
// Lowered 100->60 for the dimmer production LED. RAISE again if brighter
// ambient makes "off" read as "on" (watch dbg.cpk on power_off readings).
#define OFF_CLEAR_THRESHOLD   60

// ---- Color dominance (normalized: channel / clear) ----
// NOTE: these are RATIOS (channel/clear), so they're ~dim-invariant — a dim LED
// and a bright one of the same color give nearly the same ratio. Lowering these
// does NOT help a dim LED; it only makes ambient/noise more likely to be called
// a color. So for "dim LED + brighter ambient" leave them as-is (or RAISE
// COLOR_MARGIN if ambient flattening causes wrong/unknown calls).
#define COLOR_MARGIN          0.08    // dominant channel must beat the others by this
#define RED_MIN               0.30
#define GREEN_MIN             0.35    // lowered 0.45->0.35: heavy ambient flattens the green
                                      // ratio (a clean green read gn~0.71 fell to 0.44 under
                                      // flashlight). Still well above a blue LED's gn (~0.23).
                                      // RAISE if a BLUE LED starts reading as green (cmp dbg.gn/bn).
#define BLUE_MIN              0.20    // blue often reads weaker

// Don't compute color ratios on frames dimmer than this (prevents ratio explosions
// when Clear is near the noise floor). Frames below this are treated as "dark".
// Lowered 60->40 so the dimmer LED keeps enough lit frames for a color average
// (watch dbg.lit — if it's tiny, lower this further or raise gain).
#define MIN_CLEAR_FOR_COLOR   40

// ---- Steady vs flashing ----
#define FLASH_MIN_TRANSITIONS 2       // >= this many on/off transitions => candidate flashing
#define FLASH_MIN_RANGE       80      // AND (max-min) clear must exceed this — kills false
                                      // "flashing" from noise on a dim steady LED.
                                      // Lowered 150->80: a dim LED's flash swing is smaller,
                                      // so the old floor was hiding flashing states. RAISE if
                                      // a STEADY dim LED starts reading as flashing (cmp dbg.crg).
#define FLASH_HI_FRAC         0.60    // "lit" threshold  = min + (max-min)*HI
#define FLASH_LO_FRAC         0.35    // "dark" threshold = min + (max-min)*LO  (hysteresis)

// ---- Hardware pins (C6 Feather, generic board target) ----
#define PIN_I2C_POWER         20
#define PIN_SDA               19
#define PIN_SCL               18
#define PIN_NEOPIXEL          9       // onboard NeoPixel data pin (power shares PIN_I2C_POWER rail)

// ---- Status LED (onboard NeoPixel) ----
// Visual phase feedback when no serial cable is attached. Set to 0 for the
// low-power deployment build — compiles the whole status-LED system out, and
// drops the ~2s green "POST OK" hold that costs awake-time + LED current.
#define STATUS_LED_ENABLED    1
#define STATUS_LED_BRIGHTNESS 40      // 0-255; keep low so it isn't blinding
#define STATUS_POST_OK_HOLD_MS 2000   // how long to hold green on success (catch it by eye)

// ---- Deep sleep ----
#define SLEEP_SECONDS         300      // 30s for TEST value. Set to 600 (10 min) for deployment.

// ---- Fault flash-count decoding ----
// When red is detected, extend the window to catch >= 2 full fault cycles.
// Faults flash N times (1-12), pause ~1s, repeat. We count pulses per group.
#define SAMPLE_WINDOW_FAULT_MS 28000  // longer window when red seen (catch 2 cycles)
#define FAULT_GAP_MS           700    // a gap >= this (ms) marks the end of a flash group