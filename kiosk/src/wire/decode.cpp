#include "wire/decode.h"

#include "domain/limits.h"
#include "domain/text.h"
#include "wire/registry.h"

namespace wire {
namespace {

bool readFloat(Json object, const char* key, float& out) {
  double value = 0;
  if (!object.find(key).number(&value)) {
    return false;
  }
  out = static_cast<float>(value);
  return true;
}

}  // namespace

bool decodeWeather(Json data, domain::Value& out) {
  domain::WeatherValue weather{};
  if (!readFloat(data, "temperature_c", weather.temperatureC) ||
      !readFloat(data, "high_c", weather.highC) || !readFloat(data, "low_c", weather.lowC)) {
    return false;
  }
  if (!data.find("is_day").boolean(&weather.isDay)) {
    return false;
  }
  if (!data.find("condition").str(weather.condition, sizeof(weather.condition))) {
    return false;
  }

  out.kind = domain::ValueKind::weather;
  out.weather = weather;
  return true;
}

bool decodeHomeAssistant(Json data, domain::Value& out) {
  domain::HomeAssistantValue ha{};
  if (!data.find("on").boolean(&ha.on)) {
    return false;
  }

  uint32_t brightness = 0;
  const Json brightnessValue = data.find("brightness");
  ha.brightness = brightnessValue.uint32(&brightness) ? static_cast<uint8_t>(brightness > 255 ? 255 : brightness) : 0;

  // Optional today: the state payload names no entity, so a tap falls back to the
  // utility name until the hub sends one.
  ha.entity[0] = '\0';
  const Json entity = data.find("entity");
  if (entity.valid()) {
    entity.str(ha.entity, sizeof(ha.entity));
  }

  out.kind = domain::ValueKind::homeassistant;
  out.homeassistant = ha;
  return true;
}

bool decodeFailure(Json data, domain::Failure& out, char* utility, size_t cap) {
  out.present = true;

  if (!data.find("code").str(out.code, sizeof(out.code))) {
    return false;
  }
  if (!data.find("message").str(out.message, sizeof(out.message))) {
    out.message[0] = '\0';
  }

  bool retryable = false;
  data.find("retryable").boolean(&retryable);
  out.retryable = retryable;

  // Today's hub sends no utility on an error event, so this is usually empty. It is
  // read when it is there, so a hub that starts naming the utility needs no kiosk
  // change.
  if (utility != nullptr && cap > 0) {
    utility[0] = '\0';
    const Json named = data.find("utility");
    if (named.valid()) {
      named.str(utility, cap);
    }
  }
  return true;
}

bool decodeConfig(Json data, domain::Config& out, uint8_t* droppedOut) {
  uint8_t dropped = 0;
  out.count = 0;

  const Json utilities = data.find("utilities");
  if (!utilities.isArray()) {
    return false;
  }

  const size_t entries = utilities.size();
  for (size_t i = 0; i < entries; ++i) {
    const Json entry = utilities.at(i);
    if (!entry.isObject()) {
      dropped++;
      continue;
    }

    char name[domain::kNameSize];
    if (!entry.find("name").str(name, sizeof(name)) || name[0] == '\0') {
      dropped++;
      continue;
    }

    // type chooses the view, name is only the key. They are separate fields so the
    // user can call a weather utility anything they like, and can run two of them.
    //
    // A payload without type predates the field, when the two were the same string.
    // Falling back to name keeps an older hub working through a staged upgrade.
    char type[domain::kNameSize];
    if (!entry.find("type").str(type, sizeof(type)) || type[0] == '\0') {
      domain::copyText(type, name);
    }

    const Entry* known = find(type);
    if (known == nullptr) {
      // Config may name a utility this build cannot draw. It is not an error: the
      // hub has one config for every kiosk, and an older kiosk draws less.
      dropped++;
      continue;
    }
    if (out.count >= domain::kMaxTiles) {
      dropped++;
      continue;
    }

    domain::ConfigEntry& target = out.entries[out.count];
    domain::copyText(target.name, name);
    if (!entry.find("title").str(target.title, sizeof(target.title))) {
      domain::copyText(target.title, name);
    }
    uint32_t stalenessMs = 0;
    if (!entry.find("staleness_ms").uint32(&stalenessMs)) {
      stalenessMs = 0;
    }
    target.stalenessMs = stalenessMs;
    target.kind = known->kind;
    out.count++;
  }

  if (droppedOut != nullptr) {
    *droppedOut = dropped;
  }
  return true;
}

}  // namespace wire
