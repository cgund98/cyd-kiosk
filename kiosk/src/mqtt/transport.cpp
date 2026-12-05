#include "mqtt/transport.h"

#include <cstring>

#include "board/wifi.h"
#include "domain/text.h"

namespace mqtt {
namespace {

constexpr uint32_t kConnectTimeoutMs = 3000;
constexpr uint16_t kKeepAliveSeconds = 30;
constexpr uint8_t kQos = 1;

}  // namespace

Transport* Transport::instance_ = nullptr;

Transport::Transport() : client_(wifiClient_), head_(0), tail_(0) {
  kioskId_[0] = '\0';
  clientId_[0] = '\0';
}

void Transport::begin(const char* host, uint16_t port, const char* clientId, const char* kioskId) {
  client_.setServer(host, port);
  client_.setKeepAlive(kKeepAliveSeconds);
  client_.setBufferSize(ports::kPayloadCapacity);
  client_.setCallback(&Transport::onMessage);
  domain::copyText(kioskId_, kioskId);
  domain::copyText(clientId_, clientId);
  instance_ = this;
}

bool Transport::ensureConnected() {
  if (client_.connected()) {
    return true;
  }
  if (!board::wifi::connected()) {
    return false;
  }
  if (instance_ == nullptr) {
    instance_ = this;
  }
  if (!client_.connect(clientId_)) {
    return false;
  }

  // Subscribing after every connect is what makes a dropped link recover without
  // anyone touching the device.
  char filter[wire::kTopicSize];
  if (!wire::subscriptionFilter(kioskId_, filter, sizeof(filter))) {
    return false;
  }
  client_.subscribe(filter, kQos);
  return true;
}

bool Transport::receive(ports::Message& out) {
  ensureConnected();
  client_.loop();

  if (head_ == tail_) {
    return false;
  }
  out = queue_[head_ % kQueueDepth];
  head_++;
  return true;
}

domain::Link Transport::link() {
  if (!board::wifi::connected()) {
    return domain::Link::noNetwork;
  }
  return client_.connected() ? domain::Link::ready : domain::Link::noBroker;
}

bool Transport::publish(const char* topic, const char* payload) {
  if (!ensureConnected()) {
    return false;
  }
  return client_.publish(topic, payload, false);
}

void Transport::onMessage(char* topic, uint8_t* payload, unsigned int length) {
  if (instance_ != nullptr) {
    instance_->handleMessage(topic, payload, length);
  }
}

void Transport::handleMessage(const char* topic, const uint8_t* payload, unsigned int length) {
  // A message that arrives while the queue is full displaces the oldest one.
  if (tail_ - head_ >= kQueueDepth) {
    head_++;
  }

  ports::Message& message = queue_[tail_ % kQueueDepth];
  domain::copyText(message.topic, topic);
  const unsigned int copy = length < ports::kPayloadCapacity - 1 ? length : ports::kPayloadCapacity - 1;
  std::memcpy(message.payload, payload, copy);
  message.payload[copy] = '\0';
  message.payloadLen = static_cast<uint16_t>(copy);
  tail_++;
}

}  // namespace mqtt
