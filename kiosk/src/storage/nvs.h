#pragma once

#include <cstdint>

namespace storage {

struct Settings {
  char kioskId[24];
  char brokerHost[40];
  uint16_t brokerPort;

  // Wi-Fi credentials. Empty means no credentials are compiled in, and the ESP32
  // falls back to whatever it has saved in NVS from a previous connection.
  char wifiSsid[33];
  char wifiPassword[65];
};

// siteConfigured reports whether the build was given settings from .env or [site].
// False means the fallbacks in nvs.cpp were used, which is a build-script failure
// rather than an install with no network.
bool siteConfigured();

// hasWifi reports whether a network name is configured. A password may be empty,
// which is a valid open network and not an error.
bool hasWifi(const Settings& settings);

// load fills in what NVS holds, falling back to the build-time defaults. It
// returns true when every field is non-empty, which is the only thing the caller
// needs to know.
bool load(Settings& out);

// saveKioskId stores a new id. Nothing calls this yet; it exists so a settings page
// has somewhere to write.
bool saveKioskId(const char* kioskId);

// saveWifi stores credentials in NVS, where they outlive a reflash. Nothing calls
// this yet either, for the same reason.
bool saveWifi(const char* ssid, const char* password);

}  // namespace storage
