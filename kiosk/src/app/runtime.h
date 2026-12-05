#pragma once

#include <cstdint>

#include "app/consumers.h"
#include "domain/intent.h"
#include "domain/model.h"
#include "domain/overlay.h"
#include "domain/store.h"
#include "ports/clock.h"
#include "ports/transport.h"
#include "ports/view.h"
#include "wire/topics.h"

namespace app {

// kDrainPerTick bounds one pass of the loop. A burst larger than this is left for
// the next pass, so the panel gets its turn.
constexpr uint8_t kDrainPerTick = 4;

// kHousekeepIntervalMs is how often every status is recomputed. A staleness
// crossing has no message behind it, so something has to look.
constexpr uint32_t kHousekeepIntervalMs = 1000;

// Counters are what the device logs to answer "is one loop enough?".
struct Counters {
  uint32_t received;
  uint32_t dropped;
  uint32_t intents;
  uint32_t timeouts;
  uint32_t maxTickMs;
};

// Runtime is the loop. It owns the tick order and the intent path, and it is the
// only place that knows all three layers exist.
class Runtime {
 public:
  Runtime(domain::Store& store, domain::Intents& intents, domain::Overlays& overlays,
          domain::Model& model, ports::Clock& clock, ports::Transport& transport,
          ports::View& view);
  ~Runtime() = default;

  Runtime(const Runtime&) = delete;
  Runtime& operator=(const Runtime&) = delete;

  // begin resets the store and paints. The kiosk id is passed here rather than to
  // the constructor because a global Runtime is built during static
  // initialisation, before settings have been read from NVS or from the build
  // flags, so a constructor argument would capture an empty string.
  void begin(const char* kioskId);

  // tick runs one pass: poll, drain, expire, housekeep, paint.
  void tick();

  // requestIntent is the only way data leaves the screen. A tap that cannot be
  // sent becomes an overlay, not a silent nothing.
  void requestIntent(const char* utility, const char* target, const char* verb);

  // onIntent is the function pointer the view is constructed with.
  static void onIntent(void* context, const char* utility, const char* target, const char* verb);

  // closeOverlay dismisses the overlay being shown. Only the close button calls
  // it: a tap on a tile must not dismiss a report of what went wrong.
  void closeOverlay();
  static void onCloseOverlay(void* context);

  const Counters& counters() const { return counters_; }
  const char* kioskId() const { return kioskId_; }

 private:
  void drain(uint32_t nowMs);
  void consume(const ports::Message& message, uint32_t nowMs);
  void expireIntents(uint32_t nowMs);
  void housekeep(uint32_t nowMs);
  void paint(uint32_t nowMs);
  void publishIntent(const domain::IntentRequest& request, const domain::PendingIntent& pending);

  char kioskId_[wire::kKioskIdSize];
  domain::Store& store_;
  domain::Intents& intents_;
  domain::Overlays& overlays_;
  domain::Model& model_;
  ports::Clock& clock_;
  ports::Transport& transport_;
  ports::View& view_;

  uint32_t lastHousekeepMs_;
  uint32_t nextMessageId_;
  Counters counters_;
};

}  // namespace app
