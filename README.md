# evLEDReader

Firmware that reads an EV charger's **status LED** with an optical sensor and reports the charger's state to a cloud endpoint over WiFi.

You point the sensor at the charger's indicator light. The firmware watches the light, figures out its **color** and whether it's **steady or flashing**, and translates that into a charger state (charging, charged, fault, etc.). Every 10 minutes it POSTs a signed JSON reading — along with the battery level — to your server.

No wiring into the charger itself. It just *looks at the light*.

---

## Hardware

| Part | Notes |
|------|-------|
| Adafruit ESP32-C6 Feather | The brains + WiFi ([ID 5933](https://www.adafruit.com/product/5933)) |
| Adafruit APDS9960 sensor | RGB / proximity / gesture — reads the LED ([ID 3595](https://www.adafruit.com/product/3595)) |
| STEMMA QT cable (100mm) | Connects sensor to Feather ([ID 4210](https://www.adafruit.com/product/4210)) |
| 3.7V 2200mAh LiPo battery | Untethered power ([ID 1781](https://www.adafruit.com/product/1781)) |

### Wiring

1. Plug the **APDS9960** into the **Feather** with the **STEMMA QT** cable (no soldering — it carries I²C + power).
2. Plug the **LiPo battery** into the Feather's JST battery port.
3. Mount the sensor so it faces the charger's status LED at close range.

The Feather has a built-in **MAX17048 fuel gauge**, so battery voltage and percent are read over the same I²C bus — no extra parts.

---

## How it works

Each cycle (default every 30s), the firmware:

1. **Samples the LED** for a 6-second window, reading RGB + clear-light values.
2. **Detects on/off** using the clear-light channel — if it never gets bright, the charger is `power_off`.
3. **Counts flashes** with hysteresis thresholds to tell *steady* from *flashing*.
4. **Picks the dominant color** (red / green / blue), measured only while the LED is lit so flashing doesn't wash it out.
5. **Maps color + pattern → state:**

   | Color | Pattern | State |
   |-------|---------|-------|
   | Blue | steady | `ready` |
   | Blue | flashing | `vehicle_detected` |
   | Green | flashing | `charging` |
   | Green | steady | `charged` |
   | Red | any | `fault` |
   | — | unclear | `unknown` |

6. **Posts a signed reading** — state, blink rate, battery voltage/percent, WiFi RSSI, timestamp — as JSON to your ingest URL, signed with **HMAC-SHA256** in an `X-Signature` header.

> The color/pattern → state mapping is specific to one charger model. If your charger's LED behaves differently, adjust the mapping in `sampleCharger()`.

---

## Setup

This is a [PlatformIO](https://platformio.org/) project.

### 1. Configure secrets

Copy the example secrets file and fill in your own values:

```sh
cp include/secrets.example.h include/secrets.h
```

Then edit `include/secrets.h`:

```c
#define HMAC_SECRET "your-shared-secret"          // signs each POST
#define INGEST_URL  "https://your-api.com/ingest" // where readings go
#define DEVICE_ID   "charger-01"                  // identifies this device

#define WIFI_NETWORKS { \
  {"YOUR_SSID_1", "YOUR_PASSWORD_1"}, \
  {"YOUR_SSID_2", "YOUR_PASSWORD_2"}  \
}
```

`secrets.h` is **gitignored** and never committed. Multiple WiFi networks are tried in order until one connects.

### 2. Build and upload

```sh
pio run --target upload
```

### 3. Watch the serial monitor

```sh
pio device monitor
```

You'll see each cycle's classification — color values, clear peak, transitions, blink rate, battery, and the HTTP response from your server — so you can see *why* it classified the way it did.

---

## Tuning

All the knobs live in clearly labeled `#define`s at the top of [src/main.cpp](src/main.cpp):

| Setting | What it controls |
|---------|------------------|
| `POST_INTERVAL_MS` | How often to sample + post (default 30s) |
| `SAMPLE_WINDOW_MS` | How long to watch the LED each cycle |
| `OFF_CLEAR_THRESHOLD` | Brightness below which the LED counts as "off" — raise if bright ambient light reads as "on" |
| `COLOR_MARGIN`, `*_MIN` | Color-detection thresholds — adjust if ambient light flattens colors |
| `FLASH_MIN_TRANSITIONS` | How many on/off flips count as "flashing" |
| `APDS_GAIN` | Sensor gain — raise if readings are too dim, lower if the clear channel saturates |

---

## Reading payload

```json
{
  "device_id": "charger-01",
  "ts": 1718000000,
  "state": "charging",
  "fault_code": null,
  "blink_hz": 1.0,
  "confidence": 0.90,
  "batt_v": 3.85,
  "batt_pct": 72.0,
  "wifi_rssi": -58,
  "boot_count": 1,
  "wake_reason": "timer",
  "fw": "1.0.0"
}
```

Sent with headers `X-Device-Id` and `X-Signature` (HMAC-SHA256 of the body, hex).

---

## Project layout

```
src/main.cpp              firmware (sampling, classification, WiFi, POST)
include/secrets.example.h template for your secrets
include/secrets.h         your real secrets (gitignored)
platformio.ini            board + library configuration
```
