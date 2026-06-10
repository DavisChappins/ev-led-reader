#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include "esp_sleep.h"
#include "mbedtls/md.h"
#include "Adafruit_APDS9960.h"
#include "Adafruit_MAX1704X.h"
#include "secrets.h"
#include "config.h"
#include "classifier.h"

#define NTP_SERVER "pool.ntp.org"

// Survives deep sleep (stored in RTC memory).
RTC_DATA_ATTR int bootCount = 0;

Adafruit_APDS9960 apds;
Adafruit_MAX17048 maxlipo;

struct WifiCred { const char* ssid; const char* pass; };
WifiCred wifiNetworks[] = WIFI_NETWORKS;
const int numNetworks = sizeof(wifiNetworks) / sizeof(wifiNetworks[0]);

String hmacSha256Hex(const String& key, const String& msg) {
  byte hmac[32];
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  const mbedtls_md_info_t* info = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_setup(&ctx, info, 1);
  mbedtls_md_hmac_starts(&ctx, (const unsigned char*)key.c_str(), key.length());
  mbedtls_md_hmac_update(&ctx, (const unsigned char*)msg.c_str(), msg.length());
  mbedtls_md_hmac_finish(&ctx, hmac);
  mbedtls_md_free(&ctx);
  String out;
  for (int i = 0; i < 32; i++) { char b[3]; sprintf(b, "%02x", hmac[i]); out += b; }
  return out;
}

bool connectWiFi(uint32_t perNetworkTimeoutMs = 10000) {
  WiFi.mode(WIFI_STA);
  for (int i = 0; i < numNetworks; i++) {
    Serial.printf("WiFi [%d/%d]: '%s' ", i + 1, numNetworks, wifiNetworks[i].ssid);
    WiFi.begin(wifiNetworks[i].ssid, wifiNetworks[i].pass);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start < perNetworkTimeoutMs)) {
      delay(250); Serial.print(".");
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("  connected, IP %s, RSSI %d\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());
      return true;
    }
    WiFi.disconnect(true);
    delay(200);
  }
  Serial.println("  all WiFi failed");
  return false;
}

void syncTime() {
  configTime(0, 0, NTP_SERVER);
  time_t now = 0;
  uint32_t start = millis();
  while (now < 1700000000 && (millis() - start < 10000)) { delay(200); now = time(nullptr); }
}

void postReading(const Reading& r, float battV, float battPct) {
  uint32_t ts = (uint32_t)time(nullptr);
  String body = "{";
  body += "\"device_id\":\"" + String(DEVICE_ID) + "\",";
  body += "\"ts\":" + String(ts) + ",";
  body += "\"state\":\"" + r.state + "\",";
  body += "\"fault_code\":" + (r.faultCode >= 0 ? String(r.faultCode) : String("null")) + ",";
  body += "\"blink_hz\":" + String(r.blinkHz, 1) + ",";
  body += "\"confidence\":0.90,";
  body += "\"batt_v\":" + String(battV, 2) + ",";
  body += "\"batt_pct\":" + String(battPct, 1) + ",";
  body += "\"wifi_rssi\":" + String(WiFi.RSSI()) + ",";
  body += "\"boot_count\":" + String(bootCount) + ",";
  body += "\"wake_reason\":\"timer\",";
  body += "\"fw\":\"1.0.0\"";
  body += "}";

  String sig = hmacSha256Hex(String(HMAC_SECRET), body);

  HTTPClient http;
  http.begin(INGEST_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Id", DEVICE_ID);
  http.addHeader("X-Signature", sig);
  int code = http.POST(body);
  Serial.printf("  POST -> HTTP %d : %s\n", code, http.getString().c_str());
  http.end();
}

void goToSleep() {
  Serial.printf("Sleeping %d s...\n\n", SLEEP_SECONDS);
  Serial.flush();

  // Cut the I2C / STEMMA / NeoPixel rail for lowest sleep current (~17uA).
  digitalWrite(PIN_I2C_POWER, LOW);

  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_SECONDS * 1000000ULL);
  esp_deep_sleep_start();   // never returns; chip resets on wake -> setup() runs again
}

void setup() {
  Serial.begin(115200);
  unsigned long s = millis();
  while (!Serial && (millis() - s < 1500)) delay(10);

  bootCount++;
  Serial.println();
  Serial.printf("=== wake #%d ===\n", bootCount);

  // Power up sensors.
  pinMode(PIN_I2C_POWER, OUTPUT);
  digitalWrite(PIN_I2C_POWER, HIGH);
  delay(50);
  Wire.begin(PIN_SDA, PIN_SCL);

  bool sensorOk = apds.begin(10, APDS_GAIN, 0x39, &Wire);
  if (sensorOk) apds.enableColor(true);
  else Serial.println("WARN: APDS9960 not found");

  bool gaugeOk = maxlipo.begin(&Wire);
  if (!gaugeOk) Serial.println("WARN: MAX17048 not found");

  // 1) MEASURE first (radio off — saves power).
  Reading r;
  if (sensorOk) {
    r = sampleCharger(apds);
  } else {
    r.state = "unknown"; r.faultCode = -1;
  }

  // 2) Battery.
  float v   = gaugeOk ? maxlipo.cellVoltage() : 0;
  float pct = gaugeOk ? maxlipo.cellPercent() : 0;

  Serial.printf("  state=%s fault=%d  rn=%.2f gn=%.2f bn=%.2f  clearPeak=%u range=%u "
                "transitions=%d blinkHz=%.2f\n",
                r.state.c_str(), r.faultCode, r.rn, r.gn, r.bn,
                r.clearPeak, r.clearRange, r.transitions, r.blinkHz);
  Serial.printf("  batt=%.2fV %.1f%%\n", v, pct);

  // 3) NOW WiFi, NTP, POST.
  if (connectWiFi()) {
    syncTime();
    postReading(r, v, pct);
  } else {
    Serial.println("  (no WiFi — skipping POST this cycle)");
  }

  // 4) Sleep.
  goToSleep();
}

void loop() {
  // Never reached — all work is in setup(), then deep sleep resets the chip.
}