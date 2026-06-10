#pragma once

// EXAMPLE secrets file. Copy this to secrets.h and fill in real values.
// secrets.h is gitignored and must never be committed.

#define HMAC_SECRET "api_secret"

#define INGEST_URL  "https://api-example.com/ingest"

#define DEVICE_ID   "name-01"

#define WIFI_NETWORKS { \
  {"YOUR_SSID_1", "YOUR_PASSWORD_1"}, \
  {"YOUR_SSID_2", "YOUR_PASSWORD_2"}  \
}