#include "domain/intent.h"
#include "domain/model.h"
#include "domain/overlay.h"
#include "domain/store.h"
#include "domain/text.h"
#include "domain/units.h"
#include "harness.h"

using domain::Config;
using domain::ConfigEntry;
using domain::Status;
using domain::Store;
using domain::Value;
using domain::ValueKind;

namespace {

Config twoTiles() {
  Config config{};
  config.count = 2;

  domain::copyText(config.entries[0].name, "weather");
  domain::copyText(config.entries[0].title, "Bristol");
  config.entries[0].stalenessMs = 1800000;
  config.entries[0].kind = ValueKind::weather;

  domain::copyText(config.entries[1].name, "homeassistant");
  domain::copyText(config.entries[1].title, "Home");
  config.entries[1].stalenessMs = 600000;
  config.entries[1].kind = ValueKind::homeassistant;
  return config;
}

Value weatherValue(float temperatureC) {
  Value value;
  value.kind = ValueKind::weather;
  value.weather.temperatureC = temperatureC;
  value.weather.highC = 15;
  value.weather.lowC = 8;
  value.weather.isDay = true;
  domain::copyText(value.weather.condition, "rain");
  return value;
}

}  // namespace

TEST(store_applies_config_in_message_order) {
  Store store;
  const uint32_t bumped = store.applyConfig(twoTiles(), 0);

  EXPECT_EQ(2, static_cast<int>(store.count()));
  EXPECT_EQ(2u, bumped);
  EXPECT_STREQ("weather", store.at(0).name);
  EXPECT_STREQ("Bristol", store.at(0).title);
  EXPECT_STREQ("homeassistant", store.at(1).name);
  EXPECT_TRUE(store.statusOf(0, 0) == Status::unknown);
}

TEST(store_republishing_an_unchanged_config_repaints_nothing) {
  Store store;
  store.applyConfig(twoTiles(), 0);
  EXPECT_EQ(0u, store.applyConfig(twoTiles(), 1000));

  // A changed title is a repaint reason.
  Config config = twoTiles();
  domain::copyText(config.entries[0].title, "Bristol, UK");
  EXPECT_EQ(1u, store.applyConfig(config, 2000));
  EXPECT_STREQ("Bristol, UK", store.at(0).title);
}

TEST(store_holds_a_state_that_arrives_before_config) {
  Store store;
  EXPECT_EQ(0u, store.applyState("weather", weatherValue(12.4f), 0, 1000));
  EXPECT_TRUE(store.hasPendingState());
  EXPECT_EQ(0, static_cast<int>(store.count()));

  store.applyConfig(twoTiles(), 2000);

  // The value landed with the age it arrived with, which here is the gap between
  // arrival and the config message.
  EXPECT_TRUE(store.at(0).hasValue);
  EXPECT_TRUE(store.statusOf(0, 2000) == Status::current);
  EXPECT_FALSE(store.hasPendingState());
}

TEST(store_removes_a_tile_that_config_stops_naming) {
  Store store;
  store.applyConfig(twoTiles(), 0);
  store.applyState("weather", weatherValue(12.4f), 0, 0);
  store.applyState("homeassistant", Value(), 0, 0);

  Config one = twoTiles();
  one.count = 1;
  store.applyConfig(one, 1000);

  EXPECT_EQ(1, static_cast<int>(store.count()));
  EXPECT_STREQ("weather", store.at(0).name);
}

TEST(store_keeps_the_value_and_the_revision_across_a_config_reorder) {
  Store store;
  store.applyConfig(twoTiles(), 0);
  store.applyState("weather", weatherValue(12.4f), 0, 0);
  const uint32_t revision = store.at(0).revision;

  // Same two utilities, other order. The weather record moves to slot 1 and keeps
  // both its value and its revision.
  Config swapped = twoTiles();
  domain::copyText(swapped.entries[0].name, "homeassistant");
  domain::copyText(swapped.entries[0].title, "Home");
  swapped.entries[0].stalenessMs = 600000;
  swapped.entries[0].kind = ValueKind::homeassistant;
  domain::copyText(swapped.entries[1].name, "weather");
  domain::copyText(swapped.entries[1].title, "Bristol");
  swapped.entries[1].stalenessMs = 1800000;
  swapped.entries[1].kind = ValueKind::weather;
  store.applyConfig(swapped, 1000);

  EXPECT_STREQ("weather", store.at(1).name);
  EXPECT_TRUE(store.at(1).hasValue);
  EXPECT_EQ(revision, store.at(1).revision);
}

TEST(store_bumps_the_revision_only_when_a_drawn_value_changes) {
  Store store;
  store.applyConfig(twoTiles(), 0);

  EXPECT_EQ(1u, store.applyState("weather", weatherValue(12.4f), 0, 0));
  const uint32_t revision = store.at(0).revision;

  // A heartbeat republishing the same value is not a repaint.
  EXPECT_EQ(0u, store.applyState("weather", weatherValue(12.4f), 30000, 30000));
  EXPECT_EQ(revision, store.at(0).revision);

  // A different value is.
  EXPECT_EQ(1u, store.applyState("weather", weatherValue(13.0f), 0, 30000));
  EXPECT_TRUE(store.at(0).revision != revision);
}

TEST(store_marks_a_tile_stale_when_its_window_passes) {
  Store store;
  store.applyConfig(twoTiles(), 0);
  store.applyState("weather", weatherValue(12.4f), 0, 0);
  EXPECT_TRUE(store.statusOf(0, 1000) == Status::current);

  // staleness is 30 minutes; age counts from receipt, so 31 minutes later the tile
  // is stale even though no message has arrived.
  EXPECT_TRUE(store.statusOf(0, 31u * 60u * 1000u) == Status::stale);
  EXPECT_EQ(0u, store.housekeep(1000));
  EXPECT_EQ(1u, store.housekeep(31u * 60u * 1000u));

  // A stale tile keeps its value.
  EXPECT_TRUE(store.at(0).hasValue);

  // And a fresh state brings it back.
  EXPECT_EQ(1u, store.applyState("weather", weatherValue(12.4f), 0, 31u * 60u * 1000u));
  EXPECT_TRUE(store.statusOf(0, 31u * 60u * 1000u) == Status::current);
}

TEST(store_counts_the_reported_age_as_well_as_the_time_since_receipt) {
  Store store;
  store.applyConfig(twoTiles(), 0);

  // The hub says this value is 20 minutes old, and the kiosk hears it at t=0.
  store.applyState("weather", weatherValue(12.4f), 20u * 60u * 1000u, 0);
  EXPECT_TRUE(store.statusOf(0, 5u * 60u * 1000u) == Status::current);

  // Ten more minutes and the value is 30+ minutes old: stale.
  EXPECT_TRUE(store.statusOf(0, 10u * 60u * 1000u) == Status::stale);
}

TEST(store_a_failure_keeps_the_last_good_value_and_marks_the_tile) {
  Store store;
  store.applyConfig(twoTiles(), 0);
  store.applyState("weather", weatherValue(12.4f), 0, 0);

  domain::Failure failure{};
  domain::copyText(failure.code, "upstream_unavailable");
  domain::copyText(failure.message, "Open-Meteo returned 503");
  failure.retryable = true;

  EXPECT_EQ(1u, store.applyFailure("weather", failure, 1000));
  EXPECT_TRUE(store.statusOf(0, 1000) == Status::failed);
  EXPECT_TRUE(store.at(0).hasValue);
  EXPECT_TRUE(store.at(0).value.weather.temperatureC > 12.3);

  // The other tile is untouched.
  EXPECT_TRUE(store.statusOf(1, 1000) == Status::unknown);

  // A state applied after a failure ends it, and the tile goes back to current.
  EXPECT_EQ(1u, store.applyState("weather", weatherValue(12.4f), 0, 2000));
  EXPECT_TRUE(store.statusOf(0, 2000) == Status::current);
}

TEST(store_a_failure_for_an_unknown_utility_changes_nothing) {
  Store store;
  store.applyConfig(twoTiles(), 0);

  domain::Failure failure{};
  domain::copyText(failure.code, "x");
  EXPECT_EQ(0u, store.applyFailure("nope", failure, 0));
  EXPECT_TRUE(store.statusOf(0, 0) == Status::unknown);
}

TEST(store_busy_is_a_repaint) {
  Store store;
  store.applyConfig(twoTiles(), 0);

  EXPECT_EQ(1u, store.setBusy("weather", true));
  EXPECT_TRUE(store.at(0).busy);
  EXPECT_EQ(0u, store.setBusy("weather", true));
  EXPECT_EQ(1u, store.setBusy("weather", false));
  EXPECT_FALSE(store.at(0).busy);
}

TEST(intents_a_tap_gets_an_id_and_a_deadline) {
  domain::Intents intents;
  domain::IntentRequest request{};
  domain::copyText(request.utility, "homeassistant");
  domain::copyText(request.target, "light.kitchen");
  domain::copyText(request.verb, "toggle");

  domain::PendingIntent pending{};
  EXPECT_TRUE(intents.begin(request, 1000, pending));
  EXPECT_STREQ("t-1", pending.id);
  EXPECT_EQ(6000u, pending.deadlineMs);
  EXPECT_TRUE(intents.busy("homeassistant"));
  EXPECT_EQ(1, static_cast<int>(intents.count()));

  // Not yet.
  domain::PendingIntent out{};
  EXPECT_FALSE(intents.expireOne(5999, out));
  // Exactly at the deadline, yes.
  EXPECT_TRUE(intents.expireOne(6000, out));
  EXPECT_STREQ("t-1", out.id);
  EXPECT_FALSE(intents.busy("homeassistant"));
}

TEST(intents_resolve_by_id_and_by_utility) {
  domain::Intents intents;
  domain::IntentRequest request{};
  domain::copyText(request.utility, "homeassistant");
  domain::copyText(request.target, "light.kitchen");
  domain::copyText(request.verb, "toggle");

  domain::PendingIntent first{};
  EXPECT_TRUE(intents.begin(request, 0, first));
  domain::PendingIntent out{};
  EXPECT_TRUE(intents.resolve("t-1", 0, out));
  EXPECT_STREQ("light.kitchen", out.target);
  EXPECT_FALSE(intents.resolve("t-1", 0, out));

  domain::PendingIntent second{};
  EXPECT_TRUE(intents.begin(request, 0, second));
  EXPECT_STREQ("t-2", second.id);
  EXPECT_TRUE(intents.resolveUtility("homeassistant", 0, out));
  EXPECT_STREQ("t-2", out.id);
}

TEST(intents_a_full_table_refuses_rather_than_grows) {
  domain::Intents intents;
  domain::IntentRequest request{};
  domain::copyText(request.utility, "homeassistant");
  domain::copyText(request.target, "light.kitchen");
  domain::copyText(request.verb, "toggle");

  domain::PendingIntent pending{};
  for (uint8_t i = 0; i < domain::kMaxIntents; ++i) {
    EXPECT_TRUE(intents.begin(request, 0, pending));
  }
  EXPECT_FALSE(intents.begin(request, 0, pending));
}

TEST(overlays_queue_oldest_first_and_drop_the_oldest_when_full) {
  domain::Overlays overlays;
  for (uint8_t i = 0; i < domain::kMaxOverlays + 1; ++i) {
    domain::Overlay overlay{};
    overlay.kind = domain::OverlayKind::timeout;
    char title[domain::kOverlayTitleSize];
    domain::copyText(title, i == 0 ? "first" : "later");
    domain::copyText(overlay.title, title);
    overlays.push(overlay);
  }

  EXPECT_EQ(domain::kMaxOverlays, overlays.count());
  domain::Overlay front{};
  EXPECT_TRUE(overlays.front(front));
  EXPECT_STREQ("later", front.title);

  overlays.closeFront();
  EXPECT_EQ(domain::kMaxOverlays - 1, overlays.count());
}

TEST(overlays_only_the_retryable_failure_closes_by_itself) {
  domain::Overlays overlays;

  domain::Overlay retryable{};
  retryable.kind = domain::OverlayKind::failed;
  domain::copyText(retryable.utility, "weather");
  domain::copyText(retryable.title, "Service problem");
  retryable.autoCloses = true;
  overlays.push(retryable);

  domain::Overlay refused{};
  refused.kind = domain::OverlayKind::refused;
  domain::copyText(refused.utility, "weather");
  domain::copyText(refused.title, "Not accepted");
  refused.autoCloses = false;
  overlays.push(refused);

  EXPECT_FALSE(overlays.clearRetryable("homeassistant"));
  EXPECT_TRUE(overlays.clearRetryable("weather"));

  domain::Overlay front{};
  EXPECT_TRUE(overlays.front(front));
  EXPECT_STREQ("Not accepted", front.title);
  EXPECT_EQ(1, static_cast<int>(overlays.count()));
}

// The wire is celsius whatever the panel shows, so the conversion is the only place
// the two scales meet. These are the fixed points the arithmetic has to hit.
TEST(units_imperial_converts_from_celsius) {
  EXPECT_TRUE(domain::toDisplayTemperature(0.0f, domain::Units::imperial) == 32.0f);
  EXPECT_TRUE(domain::toDisplayTemperature(100.0f, domain::Units::imperial) == 212.0f);
  EXPECT_TRUE(domain::toDisplayTemperature(-40.0f, domain::Units::imperial) == -40.0f);
}

TEST(units_metric_passes_the_reading_through) {
  EXPECT_TRUE(domain::toDisplayTemperature(12.4f, domain::Units::metric) == 12.4f);
  EXPECT_TRUE(domain::toDisplayTemperature(-3.5f, domain::Units::metric) == -3.5f);
}

TEST(units_a_reading_converts_to_what_a_panel_shows) {
  // 12.4 C is 54.32 F, which the formatter prints as "54.3 F".
  const float f = domain::toDisplayTemperature(12.4f, domain::Units::imperial);
  EXPECT_TRUE(f > 54.31f && f < 54.33f);
}

TEST(units_each_scale_has_its_own_suffix_and_name) {
  EXPECT_STREQ("F", domain::unitSuffix(domain::Units::imperial));
  EXPECT_STREQ("C", domain::unitSuffix(domain::Units::metric));
  EXPECT_STREQ("imperial", domain::unitName(domain::Units::imperial));
  EXPECT_STREQ("metric", domain::unitName(domain::Units::metric));
}

// The build default is imperial unless the flag says otherwise, which is what
// [site] temperature_units ships as.
TEST(units_the_build_default_is_imperial) {
  EXPECT_TRUE(domain::kDefaultUnits == domain::Units::imperial);
}
