#pragma once

namespace board {
namespace wifi {

// begin joins a network without blocking. It is called with the settings loaded at
// boot: an empty ssid means no credentials were compiled in, so the ESP32 falls back
// to whatever it has saved from a previous connection.
//
// hostname is what the router shows in its client list, so a kiosk is identifiable.
// It is not used to reach the device: nothing resolves it.
void begin(const char* ssid, const char* password, const char* hostname);

bool connected();

// configured reports whether begin was given a network name. It separates "no
// credentials" from "credentials are wrong", which look the same on the panel.
bool configured();

// ssid is the network name in use, for the serial log. Never the password.
const char* ssid();

}  // namespace wifi
}  // namespace board
