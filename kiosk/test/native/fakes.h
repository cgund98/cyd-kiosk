#pragma once

#include <cstdio>
#include <cstring>

#include "domain/model.h"
#include "ports/clock.h"
#include "ports/transport.h"
#include "ports/view.h"

namespace testing {

// FakeClock is set by the test, so deadlines and staleness windows are exact.
class FakeClock : public ports::Clock {
 public:
  uint32_t nowMs() const override { return now; }
  void advance(uint32_t ms) { now += ms; }
  uint32_t now = 0;
};

// FakeTransport yields queued messages and records what was published.
class FakeTransport : public ports::Transport {
 public:
  bool receive(ports::Message& out) override {
    if (head == tail) {
      return false;
    }
    out = queue[head % kCapacity];
    head++;
    return true;
  }

  domain::Link link() override { return linkState; }

  bool publish(const char* topic, const char* payload) override {
    if (published == kMaxPublished) {
      return false;
    }
    std::snprintf(publishedTopic[published], sizeof(publishedTopic[0]), "%s", topic);
    std::snprintf(publishedPayload[published], sizeof(publishedPayload[0]), "%s", payload);
    published++;
    return true;
  }

  void push(const char* topic, const char* payload) {
    ports::Message& message = queue[tail % kCapacity];
    std::snprintf(message.topic, sizeof(message.topic), "%s", topic);
    std::snprintf(message.payload, sizeof(message.payload), "%s", payload);
    message.payloadLen = static_cast<uint16_t>(std::strlen(message.payload));
    tail++;
  }

  // linkState is what the kiosk thinks its connection is doing. Tests set it to
  // drive the status screen.
  domain::Link linkState = domain::Link::offline;

  ports::Message queue[16];
  uint32_t head = 0;
  uint32_t tail = 0;

  static constexpr uint32_t kCapacity = 16;
  static constexpr uint32_t kMaxPublished = 8;
  char publishedTopic[kMaxPublished][64] = {};
  char publishedPayload[kMaxPublished][768] = {};
  uint32_t published = 0;
};

// PaintedTile is one tile as the view saw it, copied out of the model.
struct PaintedTile {
  char name[domain::kNameSize];
  char title[domain::kTitleSize];
  domain::ValueKind kind;
  domain::Status status;
  bool hasValue;
  bool busy;
  uint32_t revision;
};

// FakeView records the frame it was handed, so a test asserts what a tile shows
// rather than what pixels appeared.
class FakeView : public ports::View {
 public:
  void apply(const domain::ViewModel& model) override {
    frames++;
    count = model.count;
    link = model.link;
    hasConfig = model.hasConfig;
    for (uint8_t i = 0; i < model.count; ++i) {
      const domain::TileView& tile = model.tiles[i];
      PaintedTile& out = tiles[i];
      std::snprintf(out.name, sizeof(out.name), "%s", tile.name);
      std::snprintf(out.title, sizeof(out.title), "%s", tile.title);
      out.kind = tile.kind;
      out.status = tile.status;
      out.hasValue = tile.value != nullptr;
      out.busy = tile.busy;
      out.revision = tile.revision;
      // Copy the value, so a later store change cannot rewrite history.
      if (tile.value != nullptr) {
        values[i] = *tile.value;
      }
    }
    if (model.overlay == nullptr) {
      hasOverlay = false;
    } else {
      hasOverlay = true;
      overlay = *model.overlay;
      std::snprintf(overlayTitle, sizeof(overlayTitle), "%s", model.overlay->title);
      std::snprintf(overlayBody, sizeof(overlayBody), "%s", model.overlay->body);
    }
  }

  uint32_t frames = 0;
  uint8_t count = 0;
  PaintedTile tiles[domain::kMaxTiles] = {};
  domain::Value values[domain::kMaxTiles] = {};
  bool hasOverlay = false;
  domain::Link link = domain::Link::offline;
  bool hasConfig = false;
  domain::OverlayView overlay = {};
  char overlayTitle[domain::kTitleSize * 2] = {};
  char overlayBody[domain::kMessageSize] = {};
};

// readFixture loads a file from fixtures/events. It tries the repository root
// first, then one level up, so the binary runs from either.
inline bool readFixture(const char* name, char* out, size_t cap) {
  const char* prefixes[] = {"fixtures/events/", "../fixtures/events/"};
  for (const char* prefix : prefixes) {
    char path[256];
    std::snprintf(path, sizeof(path), "%s%s", prefix, name);
    std::FILE* file = std::fopen(path, "rb");
    if (file == nullptr) {
      continue;
    }
    const size_t read = std::fread(out, 1, cap - 1, file);
    std::fclose(file);
    out[read] = '\0';
    return true;
  }
  return false;
}

}  // namespace testing
