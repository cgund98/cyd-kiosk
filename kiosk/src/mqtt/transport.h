#pragma once

#include <PubSubClient.h>
#include <WiFiClient.h>

#include "ports/transport.h"
#include "wire/topics.h"

namespace mqtt {

// Transport owns the socket, the reconnect loop and the inbound queue. It knows
// nothing about utilities: it filters on this kiosk's topics and hands bytes on.
class Transport : public ports::Transport {
 public:
  Transport();

  // begin configures the server and subscribes. It is called after settings load,
  // because a global Transport would otherwise be built before its own host name.
  void begin(const char* host, uint16_t port, const char* clientId, const char* kioskId);

  bool receive(ports::Message& out) override;
  bool publish(const char* topic, const char* payload) override;
  domain::Link link() override;

 private:
  static void onMessage(char* topic, uint8_t* payload, unsigned int length);
  void handleMessage(const char* topic, const uint8_t* payload, unsigned int length);
  bool ensureConnected();

  WiFiClient wifiClient_;
  PubSubClient client_;
  char kioskId_[wire::kKioskIdSize];
  char clientId_[32];

  // kQueueDepth bounds how much arrives before the loop drains it. A burst larger
  // than this drops its oldest message; the hub's heartbeat republishes state, so
  // a dropped state message costs one interval, not a tile.
  static constexpr uint8_t kQueueDepth = 8;
  ports::Message queue_[kQueueDepth];
  uint8_t head_;
  uint8_t tail_;

  static Transport* instance_;
};

}  // namespace mqtt
