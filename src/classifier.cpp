#include "classifier.h"
#include "config.h"

// Count red flash pulses to decode the fault code.
// Faults blink N times, pause ~1s, repeat. We watch a longer window, detect
// rising edges of the red LED, and find the most common group size.
static int decodeFaultCode(Adafruit_APDS9960& apds) {
  const int nSamples = SAMPLE_WINDOW_FAULT_MS / SAMPLE_INTERVAL_MS;

  int  pulseCount = 0;          // pulses in the current group
  int  groupCounts[16];         // completed group sizes
  int  nGroups = 0;
  bool prevLit = false;
  uint32_t lastEdgeMs = millis();
  uint16_t clearMin = 65535, clearMax = 0;

  // First a quick min/max pass would be ideal, but to keep it simple we use a
  // fixed-ish threshold derived as we go. We track running max and treat
  // "lit" as a fraction of the brightest red seen so far.
  static uint16_t buf[512];
  int count = 0;

  for (int i = 0; i < nSamples && count < 512; i++) {
    while (!apds.colorDataReady()) delay(5);
    uint16_t cr, cg, cb, cc;
    apds.getColorData(&cr, &cg, &cb, &cc);
    buf[count++] = cc;
    if (cc < clearMin) clearMin = cc;
    if (cc > clearMax) clearMax = cc;
    delay(SAMPLE_INTERVAL_MS);
  }

  float litThresh  = clearMin + (clearMax - clearMin) * FLASH_HI_FRAC;
  float darkThresh = clearMin + (clearMax - clearMin) * FLASH_LO_FRAC;

  uint32_t simT = 0;            // simulated time from sample index
  uint32_t lastRiseT = 0;
  bool have = false;
  prevLit = false;

  for (int i = 0; i < count; i++) {
    simT = (uint32_t)i * SAMPLE_INTERVAL_MS;
    bool lit;
    if (buf[i] >= litThresh)       lit = true;
    else if (buf[i] <= darkThresh) lit = false;
    else                           lit = prevLit;

    // rising edge = start of a pulse
    if (have && lit && !prevLit) {
      pulseCount++;
      lastRiseT = simT;
    }
    // falling edge: note the time so we can measure the following gap
    // gap detection: if we've been dark a long time after pulses, close the group
    if (have && !lit && prevLit) {
      lastEdgeMs = simT;  // start of dark period
    }
    // if dark for >= FAULT_GAP_MS and we have pulses, the group ended
    if (!lit && pulseCount > 0 && (simT - lastEdgeMs) >= FAULT_GAP_MS) {
      if (nGroups < 16) groupCounts[nGroups++] = pulseCount;
      pulseCount = 0;
    }

    prevLit = lit; have = true;
  }
  // close a trailing group if the window ended mid-pause
  if (pulseCount > 0 && nGroups < 16) groupCounts[nGroups++] = pulseCount;

  if (nGroups == 0) return -1;

  // Return the most common group size (mode) — robust against a clipped first/last group.
  int bestVal = -1, bestFreq = 0;
  for (int i = 0; i < nGroups; i++) {
    int v = groupCounts[i], f = 0;
    for (int j = 0; j < nGroups; j++) if (groupCounts[j] == v) f++;
    if (f > bestFreq) { bestFreq = f; bestVal = v; }
  }
  return bestVal;
}

Reading sampleCharger(Adafruit_APDS9960& apds) {
  Reading r = {"unknown", -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, '?', false};

  uint16_t clearMin = 65535, clearMax = 0;
  const int nSamples = SAMPLE_WINDOW_MS / SAMPLE_INTERVAL_MS;

  static uint16_t clears[256];
  static float rns[256], gns[256], bns[256];
  int count = 0;

  for (int i = 0; i < nSamples && count < 256; i++) {
    while (!apds.colorDataReady()) delay(5);
    uint16_t cr, cg, cb, cc;
    apds.getColorData(&cr, &cg, &cb, &cc);
    clears[count] = cc;
    if (cc < clearMin) clearMin = cc;
    if (cc > clearMax) clearMax = cc;
    float rn = 0, gn = 0, bn = 0;
    if (cc >= MIN_CLEAR_FOR_COLOR) {
      rn = (float)cr / cc; gn = (float)cg / cc; bn = (float)cb / cc;
    }
    rns[count] = rn; gns[count] = gn; bns[count] = bn;
    count++;
    delay(SAMPLE_INTERVAL_MS);
  }

  r.clearPeak  = clearMax;
  r.clearMin   = (clearMax >= clearMin) ? clearMin : 0;  // guard: no samples => keep 0, not 65535
  r.clearRange = clearMax - r.clearMin;

  if (clearMax < OFF_CLEAR_THRESHOLD) { r.state = "power_off"; return r; }

  float litThresh  = clearMin + (clearMax - clearMin) * FLASH_HI_FRAC;
  float darkThresh = clearMin + (clearMax - clearMin) * FLASH_LO_FRAC;

  bool prevLit = false, haveLit = false;
  double sumRn = 0, sumGn = 0, sumBn = 0;
  int litFrames = 0;

  for (int i = 0; i < count; i++) {
    bool lit;
    if (clears[i] >= litThresh)       lit = true;
    else if (clears[i] <= darkThresh) lit = false;
    else                              lit = prevLit;
    if (haveLit && lit != prevLit) r.transitions++;
    prevLit = lit; haveLit = true;
    if (lit && clears[i] >= MIN_CLEAR_FOR_COLOR) {
      sumRn += rns[i]; sumGn += gns[i]; sumBn += bns[i]; litFrames++;
    }
  }

  if (litFrames > 0) { r.rn = sumRn/litFrames; r.gn = sumGn/litFrames; r.bn = sumBn/litFrames; }
  r.litFrames = litFrames;

  float windowSec = (count * SAMPLE_INTERVAL_MS) / 1000.0;
  r.blinkHz = (windowSec > 0) ? (r.transitions / 2.0) / windowSec : 0;

  bool flashing = (r.transitions >= FLASH_MIN_TRANSITIONS) && (r.clearRange >= FLASH_MIN_RANGE);
  r.flashing = flashing;

  char color = '?';
  if (r.gn > GREEN_MIN && r.gn > r.rn + COLOR_MARGIN && r.gn > r.bn + COLOR_MARGIN) color = 'G';
  else if (r.bn > BLUE_MIN && r.bn > r.rn + COLOR_MARGIN && r.bn > r.gn + COLOR_MARGIN) color = 'B';
  else if (r.rn > RED_MIN && r.rn > r.gn + COLOR_MARGIN && r.rn > r.bn + COLOR_MARGIN) color = 'R';
  r.color = color;

  if      (color == 'B' && !flashing) r.state = "ready";
  else if (color == 'B' &&  flashing) r.state = "vehicle_detected";
  else if (color == 'G' &&  flashing) r.state = "charging";
  else if (color == 'G' && !flashing) r.state = "charged";
  else if (color == 'R') {
    r.state = "fault";
    // Decode the specific fault by counting red flash pulses (longer window).
    r.faultCode = decodeFaultCode(apds);
  }
  else r.state = "unknown";

  return r;
}