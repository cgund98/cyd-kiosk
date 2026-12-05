#pragma once

#include <cstdint>

namespace domain {

// Link is how far the kiosk has got towards the broker. It is reported by the
// transport and drawn by the view when there are no tiles to draw instead.
//
// This is not a whole-screen error state: a working screen with one broken
// utility still draws tiles. Link is only about whether anything can arrive at
// all, which is the one thing a screen full of tiles cannot tell you.
enum class Link : uint8_t {
  offline = 0,    // nothing brought up yet
  noNetwork = 1,  // the station is not associated
  noBroker = 2,   // Wi-Fi is up, the broker has not accepted us
  ready = 3,      // subscribed and receiving
};

}  // namespace domain
