#include <cstdio>

#include "app/runtime.h"
#include "domain/text.h"
#include "fakes.h"
#include "harness.h"

namespace {

struct Fixture {
  testing::FakeClock clock;
  testing::FakeTransport transport;
  testing::FakeView view;
  domain::Store store;
  domain::Intents intents;
  domain::Overlays overlays;
  domain::Model model;
  app::Runtime runtime;

  Fixture() : runtime(store, intents, overlays, model, clock, transport, view) {
    transport.linkState = domain::Link::ready;
    runtime.begin("kitchen");
  }

  void tick() { runtime.tick(); }

  void pushConfig() {
    char payload[768];
    EXPECT_TRUE(testing::readFixture("config.json", payload, sizeof(payload)));
    transport.push("kiosk/kitchen/config", payload);
  }

  void pushWeatherState(float temperatureC, uint32_t ageMs = 0) {
    pushWeatherStateFor("weather", temperatureC, ageMs);
  }

  // pushWeatherStateFor is one weather instance: the topic segment is the name the
  // user configured, and the envelope type stays the adapter's.
  void pushWeatherStateFor(const char* name, float temperatureC, uint32_t ageMs = 0) {
    char payload[768];
    std::snprintf(payload, sizeof(payload),
                  "{\"specversion\":\"1.0\",\"id\":\"m-1\",\"source\":\"/hub\","
                  "\"type\":\"cyd-desk.v1.state.weather\",\"age\":%u,"
                  "\"datacontenttype\":\"application/json\",\"data\":{\"temperature_c\":%.1f,"
                  "\"high_c\":15.1,\"low_c\":8.2,\"condition\":\"rain\",\"is_day\":true}}",
                  static_cast<unsigned>(ageMs), static_cast<double>(temperatureC));
    // The prefix is fixed, so the size is the prefix plus the longest name the
    // protocol allows, which is what the compiler needs to see.
    char topic[sizeof("kiosk/kitchen/state/") + domain::kNameSize];
    std::snprintf(topic, sizeof(topic), "kiosk/kitchen/state/%s", name);
    transport.push(topic, payload);
  }

  // pushTwoWeatherConfig is the config a hub publishes for two weather instances
  // whose names are labels rather than the adapter type.
  void pushTwoWeatherConfig() {
    const char* payload =
        "{\"specversion\":\"1.0\",\"id\":\"m-7\",\"source\":\"/hub\","
        "\"type\":\"cyd-desk.v1.config\",\"datacontenttype\":\"application/json\","
        "\"data\":{\"utilities\":["
        "{\"type\":\"weather\",\"name\":\"seattleweather\",\"title\":\"Seattle\","
        "\"staleness_ms\":1800000},"
        "{\"type\":\"weather\",\"name\":\"nycweather\",\"title\":\"New York\","
        "\"staleness_ms\":1800000}]}}";
    transport.push("kiosk/kitchen/config", payload);
  }

  void pushHomeState(bool on) {
    char payload[768];
    std::snprintf(payload, sizeof(payload),
                  "{\"specversion\":\"1.0\",\"id\":\"m-2\",\"source\":\"/hub\","
                  "\"type\":\"cyd-desk.v1.state.homeassistant\",\"age\":0,"
                  "\"datacontenttype\":\"application/json\",\"data\":{\"on\":%s,"
                  "\"brightness\":128}}",
                  on ? "true" : "false");
    transport.push("kiosk/kitchen/state/homeassistant", payload);
  }

  void pushRefused(const char* correlationId) {
    char payload[768];
    std::snprintf(payload, sizeof(payload),
                  "{\"specversion\":\"1.0\",\"id\":\"m-4\",\"source\":\"/hub\","
                  "\"type\":\"cyd-desk.v1.error.refused\",\"correlationid\":\"%s\","
                  "\"datacontenttype\":\"application/json\",\"data\":{\"code\":\"unsupported\","
                  "\"message\":\"the weather tile has no controls\"}}",
                  correlationId);
    transport.push("kiosk/kitchen/event", payload);
  }

  void pushHeartbeatFailure() {
    char payload[768];
    std::snprintf(payload, sizeof(payload),
                  "{\"specversion\":\"1.0\",\"id\":\"m-5\",\"source\":\"/hub\","
                  "\"type\":\"cyd-desk.v1.error.failed\",\"datacontenttype\":\"application/json\","
                  "\"data\":{\"code\":\"upstream_unavailable\","
                  "\"message\":\"Open-Meteo returned 503\",\"retryable\":true}}");
    transport.push("kiosk/kitchen/event", payload);
  }

  void pushNamedFailure(const char* utility) {
    char payload[768];
    std::snprintf(payload, sizeof(payload),
                  "{\"specversion\":\"1.0\",\"id\":\"m-6\",\"source\":\"/hub\","
                  "\"type\":\"cyd-desk.v1.error.failed\",\"datacontenttype\":\"application/json\","
                  "\"data\":{\"code\":\"upstream_unavailable\","
                  "\"message\":\"Open-Meteo returned 503\",\"retryable\":true,"
                  "\"utility\":\"%s\"}}",
                  utility);
    transport.push("kiosk/kitchen/event", payload);
  }
};

}  // namespace

TEST(runtime_paints_an_empty_screen_before_any_message) {
  Fixture f;
  EXPECT_EQ(1u, f.view.frames);
  EXPECT_EQ(0, static_cast<int>(f.view.count));
  EXPECT_FALSE(f.view.hasOverlay);
}

// A kiosk with no tiles has to say why. An unconfigured kiosk and a broken one draw
// the same nothing otherwise.
TEST(runtime_reports_the_link_while_there_are_no_tiles) {
  Fixture f;
  EXPECT_TRUE(f.view.link == domain::Link::ready);
  EXPECT_FALSE(f.view.hasConfig);

  f.transport.linkState = domain::Link::noNetwork;
  f.tick();
  EXPECT_TRUE(f.view.link == domain::Link::noNetwork);

  f.transport.linkState = domain::Link::noBroker;
  f.tick();
  EXPECT_TRUE(f.view.link == domain::Link::noBroker);
  EXPECT_FALSE(f.view.hasConfig);
}

// The kiosk id has to come from settings, which are read after static
// initialisation. A Runtime that captured it in its constructor would hold an empty
// string and subscribe to nothing.
TEST(runtime_takes_the_kiosk_id_at_begin) {
  Fixture f;
  EXPECT_STREQ("kitchen", f.runtime.kioskId());
}

TEST(runtime_an_empty_kiosk_id_receives_nothing) {
  // The bug this guards against: with no id, the subscription filter is
  // "kiosk//#", so nothing a hub publishes can match it.
  testing::FakeClock clock;
  testing::FakeTransport transport;
  testing::FakeView view;
  domain::Store store;
  domain::Intents intents;
  domain::Overlays overlays;
  domain::Model model;
  app::Runtime runtime(store, intents, overlays, model, clock, transport, view);
  runtime.begin("");

  EXPECT_STREQ("", runtime.kioskId());

  char payload[768];
  EXPECT_TRUE(testing::readFixture("config.json", payload, sizeof(payload)));
  transport.push("kiosk/kitchen/config", payload);
  runtime.tick();

  // The message is for another id, so it is ignored and no tile exists.
  EXPECT_EQ(0, static_cast<int>(view.count));
  EXPECT_EQ(1u, runtime.counters().dropped);
}

TEST(runtime_config_then_state_draws_a_tile) {
  Fixture f;
  f.pushConfig();
  f.tick();
  EXPECT_EQ(2, static_cast<int>(f.view.count));
  EXPECT_TRUE(f.view.tiles[0].kind == domain::ValueKind::weather);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::unknown);
  EXPECT_FALSE(f.view.tiles[0].hasValue);

  f.pushWeatherState(12.4f);
  f.tick();
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);
  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.values[0].weather.temperatureC > 12.3 &&
              f.view.values[0].weather.temperatureC < 12.5);
}

TEST(runtime_holds_a_state_until_config_names_its_utility) {
  Fixture f;
  f.pushWeatherState(12.4f);
  f.tick();
  EXPECT_EQ(0, static_cast<int>(f.view.count));
  EXPECT_TRUE(f.store.hasPendingState());

  f.pushConfig();
  f.tick();
  EXPECT_EQ(2, static_cast<int>(f.view.count));
  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);
}

// A name is a label, so the state topic segment says nothing about the payload
// shape. This is the case that shows two weather instances titled by city, each
// with its own value, which is what the hub publishes when a config names them.
TEST(runtime_two_instances_of_one_type_each_get_their_own_state) {
  Fixture f;
  f.pushTwoWeatherConfig();
  f.tick();
  EXPECT_EQ(2, static_cast<int>(f.view.count));
  EXPECT_STREQ("seattleweather", f.view.tiles[0].name);
  EXPECT_STREQ("Seattle", f.view.tiles[0].title);
  EXPECT_STREQ("nycweather", f.view.tiles[1].name);
  EXPECT_TRUE(f.view.tiles[0].kind == domain::ValueKind::weather);
  EXPECT_TRUE(f.view.tiles[1].kind == domain::ValueKind::weather);

  f.pushWeatherStateFor("seattleweather", 11.0f);
  f.pushWeatherStateFor("nycweather", 22.0f);
  f.tick();

  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.tiles[1].hasValue);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);
  EXPECT_TRUE(f.view.tiles[1].status == domain::Status::current);

  // Each entry keeps its own value: a shared topic would collapse these.
  EXPECT_TRUE(f.view.values[0].weather.temperatureC > 10.9 &&
              f.view.values[0].weather.temperatureC < 11.1);
  EXPECT_TRUE(f.view.values[1].weather.temperatureC > 21.9 &&
              f.view.values[1].weather.temperatureC < 22.1);
}

// The same thing before config arrives: the envelope's type segment is the only
// thing that says how to decode it, and the value is held until config names it.
TEST(runtime_a_state_under_an_unconfigured_name_is_decoded_from_the_envelope_type) {
  Fixture f;
  f.pushWeatherStateFor("seattleweather", 11.0f);
  f.tick();
  EXPECT_EQ(0, static_cast<int>(f.view.count));
  EXPECT_TRUE(f.store.hasPendingState());

  f.pushTwoWeatherConfig();
  f.tick();
  EXPECT_EQ(2, static_cast<int>(f.view.count));
  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.values[0].weather.temperatureC > 10.9 &&
              f.view.values[0].weather.temperatureC < 11.1);
}

TEST(runtime_a_heartbeat_that_changes_nothing_repaints_nothing) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.tick();

  const uint32_t revision = f.view.tiles[0].revision;
  const uint32_t framesBefore = f.view.frames;

  f.clock.advance(30000);
  f.pushWeatherState(12.4f, 0);
  f.tick();

  // The view was handed a model, but nothing it draws moved.
  EXPECT_TRUE(f.view.frames > framesBefore);
  EXPECT_EQ(revision, f.view.tiles[0].revision);
}

TEST(runtime_ignores_another_kiosks_traffic) {
  Fixture f;
  f.pushConfig();
  f.tick();

  f.transport.push("kiosk/hall/state/weather",
                   "{\"specversion\":\"1.0\",\"type\":\"cyd-desk.v1.state.weather\","
                   "\"data\":{\"temperature_c\":1,\"high_c\":1,\"low_c\":1,"
                   "\"condition\":\"rain\",\"is_day\":true}}");
  f.tick();

  EXPECT_FALSE(f.view.tiles[0].hasValue);
  EXPECT_EQ(1u, f.runtime.counters().dropped);
}

TEST(runtime_a_tap_publishes_one_intent_and_marks_the_tile_busy) {
  Fixture f;
  f.pushConfig();
  f.pushHomeState(true);
  f.tick();

  f.runtime.requestIntent("homeassistant", "light.kitchen", "toggle");
  f.tick();

  EXPECT_EQ(1u, f.transport.published);
  EXPECT_STREQ("kiosk/kitchen/intent", f.transport.publishedTopic[0]);
  EXPECT_TRUE(std::strstr(f.transport.publishedPayload[0],
                          "\"type\":\"cyd-desk.v1.intent.homeassistant\"") != nullptr);
  EXPECT_TRUE(f.view.tiles[1].busy);
  EXPECT_EQ(1u, f.runtime.counters().intents);
}

TEST(runtime_a_tap_that_is_never_answered_times_out) {
  Fixture f;
  f.pushConfig();
  f.pushHomeState(true);
  f.tick();

  f.runtime.requestIntent("homeassistant", "light.kitchen", "toggle");
  f.tick();
  EXPECT_TRUE(f.view.tiles[1].busy);

  f.clock.advance(4999);
  f.tick();
  EXPECT_TRUE(f.view.tiles[1].busy);
  EXPECT_FALSE(f.view.hasOverlay);

  f.clock.advance(1);
  f.tick();
  EXPECT_FALSE(f.view.tiles[1].busy);
  EXPECT_TRUE(f.view.hasOverlay);
  EXPECT_STREQ("No reply", f.view.overlayTitle);
  EXPECT_FALSE(f.view.overlay.autoCloses);
  EXPECT_EQ(1u, f.runtime.counters().timeouts);

  // A reply that arrives afterwards is dropped, not shown.
  f.pushRefused("t-1");
  f.tick();
  EXPECT_STREQ("No reply", f.view.overlayTitle);
}

TEST(runtime_a_refused_tap_raises_an_overlay_that_needs_a_tap) {
  Fixture f;
  f.pushConfig();
  f.pushHomeState(true);
  f.tick();

  f.runtime.requestIntent("homeassistant", "light.kitchen", "toggle");
  f.tick();
  f.pushRefused("t-1");
  f.tick();

  EXPECT_TRUE(f.view.hasOverlay);
  EXPECT_STREQ("Not accepted", f.view.overlayTitle);
  EXPECT_TRUE(std::strstr(f.view.overlayBody, "no controls") != nullptr);
  EXPECT_FALSE(f.view.overlay.autoCloses);
  EXPECT_FALSE(f.view.tiles[1].busy);
}

TEST(runtime_a_state_reply_answers_the_tap_without_an_overlay) {
  Fixture f;
  f.pushConfig();
  f.pushHomeState(false);
  f.tick();

  f.runtime.requestIntent("homeassistant", "light.kitchen", "toggle");
  f.tick();
  EXPECT_TRUE(f.view.tiles[1].busy);

  f.pushHomeState(true);
  f.tick();
  EXPECT_FALSE(f.view.tiles[1].busy);
  EXPECT_FALSE(f.view.hasOverlay);
  EXPECT_TRUE(f.view.values[1].homeassistant.on);
}

TEST(runtime_an_unnamed_heartbeat_failure_raises_one_overlay_and_marks_no_tile) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.tick();

  f.pushHeartbeatFailure();
  f.tick();
  EXPECT_TRUE(f.view.hasOverlay);
  EXPECT_STREQ("Service problem", f.view.overlayTitle);
  EXPECT_TRUE(f.view.overlay.autoCloses);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);

  // A second heartbeat failure does not queue a second overlay.
  f.pushHeartbeatFailure();
  f.tick();
  EXPECT_EQ(1, static_cast<int>(f.overlays.count()));

  // A state event for the utility proves it is over, so the overlay closes itself.
  f.pushWeatherState(12.4f, 0);
  f.tick();
  EXPECT_FALSE(f.view.hasOverlay);
}

TEST(runtime_the_failed_fixture_marks_the_tile_it_names) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.pushHomeState(true);
  f.tick();

  // The fixture is the contract with the hub. It names weather, so weather is the
  // tile that goes failed and the other one does not.
  char payload[768];
  EXPECT_TRUE(testing::readFixture("error.failed.json", payload, sizeof(payload)));
  f.transport.push("kiosk/kitchen/event", payload);
  f.tick();

  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::failed);
  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.tiles[1].status == domain::Status::current);

  // A retryable failure closes itself when the utility publishes again.
  EXPECT_TRUE(f.view.hasOverlay);
  EXPECT_TRUE(f.view.overlay.autoCloses);
  EXPECT_STREQ("Service problem", f.view.overlayTitle);

  f.pushWeatherState(12.4f, 0);
  f.tick();
  EXPECT_FALSE(f.view.hasOverlay);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);
}

TEST(runtime_a_failure_that_names_a_utility_marks_that_tile_only) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.pushHomeState(true);
  f.tick();

  f.pushNamedFailure("weather");
  f.tick();

  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::failed);
  EXPECT_TRUE(f.view.tiles[0].hasValue);
  EXPECT_TRUE(f.view.tiles[1].status == domain::Status::current);
  EXPECT_TRUE(f.view.hasOverlay);
}

TEST(runtime_a_failure_for_a_utility_this_kiosk_does_not_draw_is_ignored) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.tick();

  // The hub may run a calendar this kiosk has no tile for. Its failures must not
  // raise an overlay for a tile nobody can see.
  f.pushNamedFailure("calendar");
  f.tick();

  EXPECT_FALSE(f.view.hasOverlay);
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);
}

TEST(runtime_a_stale_tile_is_repainted_with_no_message_behind_it) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.tick();
  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::current);

  // Weather staleness is 30 minutes in the config fixture.
  f.clock.advance(31u * 60u * 1000u);
  f.tick();

  EXPECT_TRUE(f.view.tiles[0].status == domain::Status::stale);
  EXPECT_TRUE(f.view.tiles[0].hasValue);
}

TEST(runtime_a_tile_dropped_from_config_leaves_the_screen) {
  Fixture f;
  f.pushConfig();
  f.pushWeatherState(12.4f);
  f.tick();
  EXPECT_EQ(2, static_cast<int>(f.view.count));

  f.transport.push("kiosk/kitchen/config",
                   "{\"specversion\":\"1.0\",\"id\":\"m-8\",\"source\":\"/hub\","
                   "\"type\":\"cyd-desk.v1.config\",\"data\":{\"utilities\":[{\"name\":"
                   "\"weather\",\"title\":\"Bristol\",\"staleness_ms\":1800000}]}}");
  f.tick();

  EXPECT_EQ(1, static_cast<int>(f.view.count));
  EXPECT_STREQ("weather", f.view.tiles[0].name);
}

TEST(runtime_a_malformed_message_is_dropped_and_the_loop_keeps_going) {
  Fixture f;
  f.pushConfig();
  f.tick();

  f.transport.push("kiosk/kitchen/state/weather", "{\"specversion\":\"1.0\"}");
  f.tick();
  EXPECT_EQ(1u, f.runtime.counters().dropped);

  f.pushWeatherState(12.4f);
  f.tick();
  EXPECT_TRUE(f.view.tiles[0].hasValue);
}
