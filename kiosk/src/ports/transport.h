#pragma once

#include <cstddef>
#include <cstdint>

#include "domain/link.h"

namespace ports {

constexpr size_t kTopicCapacity = 64;
constexpr size_t kPayloadCapacity = 768;

// Message is one inbound message. It is a buffer, not a view: the transport fills
// it and the caller reads it before the next call.
struct Message {
  char topic[kTopicCapacity];
  char payload[kPayloadCapacity];
  uint16_t payloadLen;
};

// Transport is the socket. It owns the connection, the reconnect loop and the
// inbound queue; it knows nothing about utilities.
class Transport {
 public:
  virtual ~Transport() = default;

  // receive advances the connection and copies at most one inbound message into
  // out. It returns true when out holds a message.
  virtual bool receive(Message& out) = 0;

  // publish queues one message. A failure here is not fatal: an unanswered intent
  // times out like any other.
  virtual bool publish(const char* topic, const char* payload) = 0;

  // link is how far the connection has reached. The view draws it while there is
  // nothing else to show, so it is a report, not a gate: receive still runs
  // whatever it says.
  //
  // Not const: PubSubClient's connected() is not const, and wrapping it in a const
  // method would mean a mutable member for no gain.
  virtual domain::Link link() = 0;
};

}  // namespace ports
