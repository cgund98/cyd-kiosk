#include "board/wifi.h"

#include <Arduino.h>
#include <WiFi.h>

#include "domain/text.h"

namespace board {
namespace wifi {
namespace {

constexpr uint32_t kRetryIntervalMs = 5000;

uint32_t lastAttempt = 0;
bool haveCredentials = false;
char currentSsid[33];

}  // namespace

void begin(const char* ssidName, const char* password, const char* hostname) {
  haveCredentials = ssidName != nullptr && ssidName[0] != '\0';
  domain::copyText(currentSsid, haveCredentials ? ssidName : "");

  WiFi.mode(WIFI_STA);
  WiFi.persistent(true);
  WiFi.setAutoReconnect(true);

  if (hostname != nullptr && hostname[0] != '\0') {
    WiFi.setHostname(hostname);
  }

  if (haveCredentials) {
    // Passing credentials also writes them to NVS, so a later flash without them
    // keeps the device on the same network.
    WiFi.begin(ssidName, password == nullptr ? "" : password);
  } else {
    // No compiled-in network: reuse whatever NVS holds. On a board that has never
    // connected this does nothing and the kiosk stays offline.
    WiFi.begin();
  }

  lastAttempt = millis();
}

bool configured() { return haveCredentials || WiFi.status() != WL_NO_SSID_AVAIL; }

const char* ssid() { return currentSsid; }

bool connected() {
  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  // A reconnect attempt every five seconds. The screen keeps ticking while this
  // fails, because nothing waits on it.
  const uint32_t now = millis();
  if (now - lastAttempt >= kRetryIntervalMs) {
    lastAttempt = now;
    WiFi.reconnect();
  }
  return false;
}

}  // namespace wifi
}  // namespace board
