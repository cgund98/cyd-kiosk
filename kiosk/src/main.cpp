// Wiring only. This file is the one place that knows every layer exists; the loop
// itself is app::Runtime::tick.
#include <Arduino.h>

#include "app/runtime.h"
#include "board/display.h"
#include "board/wifi.h"
#include "domain/intent.h"
#include "domain/model.h"
#include "domain/overlay.h"
#include "domain/store.h"
#include "domain/units.h"
#include "mqtt/transport.h"
#include "storage/nvs.h"
#include "ui/screen.h"

namespace {

// The only clock the kiosk has. It counts millis from boot and wraps; every
// comparison downstream accounts for that.
class ArduinoClock : public ports::Clock {
 public:
  uint32_t nowMs() const override { return millis(); }
};

storage::Settings settings;
ArduinoClock clock;
domain::Store store;
domain::Intents intents;
domain::Overlays overlays;
domain::Model model;

mqtt::Transport transport;

ui::Screen screen;

// Constructed without the kiosk id: a global is built before settings are read.
app::Runtime runtime(store, intents, overlays, model, clock, transport, screen);

uint32_t lastReportMs = 0;

}  // namespace

void setup() {
  Serial.begin(115200);

  // Printed before anything that can hang or crash, so a board that resets in a
  // loop still says how far it got.
  Serial.println();
  Serial.println("cyd-kiosk boot");

  const bool haveSettings = storage::load(settings);
  // The temperature scale is compiled in, so it is printed rather than read from
  // settings: a build that says imperial writes imperial on the panel.
  Serial.printf("settings: %s kiosk=%s broker=%s:%u units=%s\n",
                haveSettings ? "nvs+build" : "build", settings.kioskId, settings.brokerHost,
                static_cast<unsigned>(settings.brokerPort),
                domain::unitName(domain::kDefaultUnits));
  if (!storage::siteConfigured()) {
    // The likely cause is extra_scripts being in the wrong section of platformio.ini.
    Serial.println("settings: WARNING no .env or [site] values reached the build");
    Serial.println("settings: WARNING check extra_scripts is under [env] and kiosk/.env exists");
  }

  board::display::begin();
  Serial.println("display: initialised");

  board::wifi::begin(settings.wifiSsid, settings.wifiPassword, settings.kioskId);
  Serial.printf("wifi: %s ssid=%s\n",
                storage::hasWifi(settings) ? "credentials from build or nvs"
                                           : "no credentials, using saved network",
                settings.wifiSsid);

  transport.begin(settings.brokerHost, settings.brokerPort, settings.kioskId, settings.kioskId);
  screen.bind(ui::ScreenSink{&runtime, &app::Runtime::onIntent, &app::Runtime::onCloseOverlay});
  screen.begin();

  runtime.begin(settings.kioskId);
  Serial.println("boot: done");
}

void loop() {
  runtime.tick();
  board::display::refresh();

  // One log line a minute. The counters are totals since boot, so the useful
  // reading is how they move between lines. maxTickMs only ever grows; one
  // reboot is what resets it.
  const uint32_t now = millis();
  if (now - lastReportMs >= 60000u) {
    lastReportMs = now;
    const app::Counters& counters = runtime.counters();
    Serial.printf(
        "kiosk=%s heap=%u link=%u flushes=%u received=%u dropped=%u intents=%u timeouts=%u "
        "maxTickMs=%u\n",
        runtime.kioskId(), static_cast<unsigned>(ESP.getMaxAllocHeap()),
        static_cast<unsigned>(transport.link()), static_cast<unsigned>(board::display::flushCount()),
        static_cast<unsigned>(counters.received), static_cast<unsigned>(counters.dropped),
        static_cast<unsigned>(counters.intents), static_cast<unsigned>(counters.timeouts),
        static_cast<unsigned>(counters.maxTickMs));
  }
}
