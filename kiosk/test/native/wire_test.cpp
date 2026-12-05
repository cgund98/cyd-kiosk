#include <cstring>

#include "domain/text.h"
#include "fakes.h"
#include "harness.h"
#include "ports/transport.h"
#include "wire/decode.h"
#include "wire/encode.h"
#include "wire/envelope.h"
#include "wire/json.h"
#include "wire/topics.h"

using wire::Json;

TEST(json_finds_members_and_elements) {
  const Json root("{\"a\":1,\"b\":\"x\",\"c\":{\"d\":true},\"e\":[10,20,30]}");

  uint32_t a = 0;
  EXPECT_TRUE(root.find("a").uint32(&a));
  EXPECT_EQ(1u, a);

  char b[8];
  EXPECT_TRUE(root.find("b").str(b, sizeof(b)));
  EXPECT_STREQ("x", b);

  bool d = false;
  EXPECT_TRUE(root.find("c").find("d").boolean(&d));
  EXPECT_TRUE(d);

  EXPECT_EQ(3u, static_cast<unsigned>(root.find("e").size()));

  uint32_t third = 0;
  EXPECT_TRUE(root.find("e").at(2).uint32(&third));
  EXPECT_EQ(30u, third);

  EXPECT_FALSE(root.find("missing").valid());
}

TEST(json_handles_escapes_and_numbers) {
  const Json root("{\"s\":\"a\\\"b\\\\c\\u0041\",\"n\":-12.25,\"big\":4e2}");

  char s[16];
  EXPECT_TRUE(root.find("s").str(s, sizeof(s)));
  EXPECT_STREQ("a\"b\\cA", s);

  double n = 0;
  EXPECT_TRUE(root.find("n").number(&n));
  EXPECT_TRUE(n < -12.24 && n > -12.26);

  double big = 0;
  EXPECT_TRUE(root.find("big").number(&big));
  EXPECT_TRUE(big > 399 && big < 401);
}

TEST(json_truncates_a_long_string_instead_of_failing) {
  const Json root("{\"s\":\"0123456789\"}");
  char s[5];
  EXPECT_TRUE(root.find("s").str(s, sizeof(s)));
  EXPECT_STREQ("0123", s);
}

TEST(json_rejects_the_wrong_type) {
  const Json root("{\"s\":\"x\",\"n\":1}");
  uint32_t n = 0;
  EXPECT_FALSE(root.find("s").uint32(&n));
  char buf[8];
  EXPECT_FALSE(root.find("n").str(buf, sizeof(buf)));
}

TEST(envelope_parses_a_state_fixture) {
  char payload[768];
  EXPECT_TRUE(testing::readFixture("weather.state.json", payload, sizeof(payload)));

  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(payload, envelope));
  EXPECT_TRUE(envelope.kind == wire::TypeKind::state);
  EXPECT_STREQ("weather", envelope.utility);
  EXPECT_TRUE(envelope.hasAge);
  EXPECT_EQ(0u, envelope.ageMs);
  EXPECT_FALSE(envelope.hasCorrelation);
}

TEST(envelope_reads_correlation_and_refusal) {
  char payload[768];
  EXPECT_TRUE(testing::readFixture("error.refused.json", payload, sizeof(payload)));

  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(payload, envelope));
  EXPECT_TRUE(envelope.kind == wire::TypeKind::refused);
  EXPECT_TRUE(envelope.hasCorrelation);
  EXPECT_STREQ("t-1", envelope.correlationId);
}

TEST(envelope_drops_foreign_and_malformed_messages) {
  wire::Envelope envelope;

  EXPECT_FALSE(wire::parseEnvelope("{\"specversion\":\"0.3\",\"type\":\"cyd-desk.v1.config\","
                                   "\"data\":{}}",
                                   envelope));
  EXPECT_FALSE(wire::parseEnvelope("{\"specversion\":\"1.0\",\"type\":\"other.v1.config\","
                                   "\"data\":{}}",
                                   envelope));
  EXPECT_FALSE(wire::parseEnvelope("{\"specversion\":\"1.0\",\"type\":\"cyd-desk.v1.state.weather\"}",
                                   envelope));
  EXPECT_FALSE(wire::parseEnvelope("not json", envelope));

  // An intent is not something this kiosk subscribes to.
  char payload[768];
  EXPECT_TRUE(testing::readFixture("intent.homeassistant.json", payload, sizeof(payload)));
  EXPECT_TRUE(wire::parseEnvelope(payload, envelope));
  EXPECT_TRUE(envelope.kind == wire::TypeKind::intent);
  EXPECT_STREQ("homeassistant", envelope.utility);
}

TEST(decode_weather_fixture) {
  char payload[768];
  EXPECT_TRUE(testing::readFixture("weather.state.json", payload, sizeof(payload)));
  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(payload, envelope));

  domain::Value value;
  EXPECT_TRUE(wire::decodeWeather(envelope.data, value));
  EXPECT_TRUE(value.kind == domain::ValueKind::weather);
  EXPECT_TRUE(value.weather.temperatureC > 12.3 && value.weather.temperatureC < 12.5);
  EXPECT_TRUE(value.weather.highC > 15.0 && value.weather.highC < 15.2);
  EXPECT_TRUE(value.weather.isDay);
  EXPECT_STREQ("rain", value.weather.condition);
}

TEST(decode_weather_rejects_a_missing_field) {
  const Json data("{\"temperature_c\":1,\"high_c\":2,\"low_c\":3,\"condition\":\"rain\"}");
  domain::Value value;
  EXPECT_FALSE(wire::decodeWeather(data, value));
}

TEST(decode_home_assistant) {
  const Json data("{\"on\":true,\"brightness\":128}");
  domain::Value value;
  EXPECT_TRUE(wire::decodeHomeAssistant(data, value));
  EXPECT_TRUE(value.kind == domain::ValueKind::homeassistant);
  EXPECT_TRUE(value.homeassistant.on);
  EXPECT_EQ(128, static_cast<int>(value.homeassistant.brightness));
  EXPECT_STREQ("", value.homeassistant.entity);

  // When the hub starts naming the entity, the tile can address it directly.
  domain::Value named;
  EXPECT_TRUE(wire::decodeHomeAssistant(
      Json("{\"on\":false,\"brightness\":0,\"entity\":\"light.kitchen\"}"), named));
  EXPECT_STREQ("light.kitchen", named.homeassistant.entity);
}

TEST(decode_failure_reads_retryable_and_optional_utility) {
  const Json data("{\"code\":\"upstream_unavailable\",\"message\":\"Open-Meteo returned 503\","
                  "\"retryable\":true}");

  domain::Failure failure{};
  char utility[domain::kNameSize];
  EXPECT_TRUE(wire::decodeFailure(data, failure, utility, sizeof(utility)));
  EXPECT_STREQ("upstream_unavailable", failure.code);
  EXPECT_TRUE(failure.retryable);
  EXPECT_STREQ("", utility);

  const Json named(
      "{\"code\":\"x\",\"message\":\"y\",\"retryable\":false,\"utility\":\"weather\"}");
  EXPECT_TRUE(wire::decodeFailure(named, failure, utility, sizeof(utility)));
  EXPECT_STREQ("weather", utility);
  EXPECT_FALSE(failure.retryable);
}

TEST(decode_config_fixture) {
  char payload[768];
  EXPECT_TRUE(testing::readFixture("config.json", payload, sizeof(payload)));
  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(payload, envelope));

  domain::Config config;
  uint8_t dropped = 0;
  EXPECT_TRUE(wire::decodeConfig(envelope.data, config, &dropped));
  EXPECT_EQ(2, static_cast<int>(config.count));
  EXPECT_EQ(0, static_cast<int>(dropped));

  EXPECT_STREQ("weather", config.entries[0].name);
  EXPECT_STREQ("Bristol", config.entries[0].title);
  EXPECT_EQ(1800000u, config.entries[0].stalenessMs);
  EXPECT_TRUE(config.entries[0].kind == domain::ValueKind::weather);

  EXPECT_STREQ("homeassistant", config.entries[1].name);
  EXPECT_EQ(600000u, config.entries[1].stalenessMs);
}

TEST(decode_config_drops_a_utility_this_build_cannot_draw) {
  const Json data("{\"utilities\":[{\"type\":\"unknown_thing\",\"name\":\"unknown_thing\","
                  "\"title\":\"X\",\"staleness_ms\":1000},{\"type\":\"weather\","
                  "\"name\":\"weather\",\"title\":\"Bristol\",\"staleness_ms\":2000}]}");

  domain::Config config;
  uint8_t dropped = 0;
  EXPECT_TRUE(wire::decodeConfig(data, config, &dropped));
  EXPECT_EQ(1, static_cast<int>(config.count));
  EXPECT_EQ(1, static_cast<int>(dropped));
  EXPECT_STREQ("weather", config.entries[0].name);
}

// The name is the user's label, so it need not resemble the type and two entries
// of one type are both drawn. That is what makes a config edit a hub-only change.
TEST(decode_config_takes_the_kind_from_type_not_name) {
  const Json data("{\"utilities\":[{\"type\":\"weather\",\"name\":\"bristol\","
                  "\"title\":\"Bristol\",\"staleness_ms\":1000},"
                  "{\"type\":\"weather\",\"name\":\"cardiff\",\"title\":\"Cardiff\","
                  "\"staleness_ms\":2000}]}");

  domain::Config config;
  uint8_t dropped = 0;
  EXPECT_TRUE(wire::decodeConfig(data, config, &dropped));
  EXPECT_EQ(2, static_cast<int>(config.count));
  EXPECT_EQ(0, static_cast<int>(dropped));
  EXPECT_STREQ("bristol", config.entries[0].name);
  EXPECT_STREQ("cardiff", config.entries[1].name);
  EXPECT_TRUE(config.entries[0].kind == domain::ValueKind::weather);
  EXPECT_TRUE(config.entries[1].kind == domain::ValueKind::weather);
}

// A payload from a hub that predates the type field: name was the type then.
TEST(decode_config_falls_back_to_name_when_type_is_absent) {
  const Json data("{\"utilities\":[{\"name\":\"weather\",\"title\":\"Bristol\","
                  "\"staleness_ms\":1000}]}");

  domain::Config config;
  uint8_t dropped = 0;
  EXPECT_TRUE(wire::decodeConfig(data, config, &dropped));
  EXPECT_EQ(1, static_cast<int>(config.count));
  EXPECT_STREQ("weather", config.entries[0].name);
  EXPECT_TRUE(config.entries[0].kind == domain::ValueKind::weather);
}

TEST(topics_build_and_classify) {
  char topic[wire::kTopicSize];

  EXPECT_TRUE(wire::stateTopic("kitchen", "weather", topic, sizeof(topic)));
  EXPECT_STREQ("kiosk/kitchen/state/weather", topic);

  char utility[domain::kNameSize];
  EXPECT_TRUE(wire::classifyTopic(topic, "kitchen", utility, sizeof(utility)) ==
              wire::TopicKind::state);
  EXPECT_STREQ("weather", utility);

  EXPECT_TRUE(wire::eventTopic("kitchen", topic, sizeof(topic)));
  EXPECT_STREQ("kiosk/kitchen/event", topic);
  EXPECT_TRUE(wire::classifyTopic(topic, "kitchen", utility, sizeof(utility)) ==
              wire::TopicKind::event);

  EXPECT_TRUE(wire::configTopic("kitchen", topic, sizeof(topic)));
  EXPECT_TRUE(wire::classifyTopic(topic, "kitchen", utility, sizeof(utility)) ==
              wire::TopicKind::config);

  EXPECT_TRUE(wire::subscriptionFilter("kitchen", topic, sizeof(topic)));
  EXPECT_STREQ("kiosk/kitchen/#", topic);

  // Another kiosk's traffic, and a topic that is not ours at all.
  EXPECT_TRUE(wire::classifyTopic("kiosk/hall/state/weather", "kitchen", utility,
                                  sizeof(utility)) == wire::TopicKind::unknown);
  EXPECT_TRUE(wire::classifyTopic("other/kitchen/state/weather", "kitchen", utility,
                                  sizeof(utility)) == wire::TopicKind::unknown);
  EXPECT_TRUE(wire::classifyTopic("kiosk/kitchen/state", "kitchen", utility,
                                  sizeof(utility)) == wire::TopicKind::unknown);
}

TEST(encode_intent_matches_what_the_hub_reads) {
  domain::IntentRequest request{};
  domain::copyText(request.utility, "homeassistant");
  domain::copyText(request.target, "light.kitchen");
  domain::copyText(request.verb, "toggle");

  char out[ports::kPayloadCapacity];
  EXPECT_TRUE(wire::encodeIntent("kitchen", "m-7", "t-3", request, out, sizeof(out)));

  // The hub checks all of these before it will accept an intent.
  EXPECT_TRUE(std::strstr(out, "\"specversion\":\"1.0\"") != nullptr);
  EXPECT_TRUE(std::strstr(out, "\"type\":\"cyd-desk.v1.intent.homeassistant\"") != nullptr);
  EXPECT_TRUE(std::strstr(out, "\"source\":\"/kiosk/kitchen\"") != nullptr);
  EXPECT_TRUE(std::strstr(out, "\"correlationid\":\"t-3\"") != nullptr);
  EXPECT_TRUE(std::strstr(out, "\"data\":{\"id\":\"t-3\",\"target\":\"light.kitchen\","
                                "\"verb\":\"toggle\"}") != nullptr);

  // And it has to parse as a CloudEvent on the way back in.
  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(out, envelope));
  EXPECT_TRUE(envelope.kind == wire::TypeKind::intent);
  EXPECT_STREQ("homeassistant", envelope.utility);
}

TEST(encode_intent_escapes_a_quote) {
  domain::IntentRequest request{};
  domain::copyText(request.utility, "homeassistant");
  domain::copyText(request.target, "light.a\"b");
  domain::copyText(request.verb, "toggle");

  char out[ports::kPayloadCapacity];
  EXPECT_TRUE(wire::encodeIntent("kitchen", "m-1", "t-1", request, out, sizeof(out)));
  EXPECT_TRUE(std::strstr(out, "light.a\\\"b") != nullptr);

  wire::Envelope envelope;
  EXPECT_TRUE(wire::parseEnvelope(out, envelope));
}
