#include "pool_model.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace esphome::pentair_pool {

static const char *const FEATURE_KEY[4] = {"feature_1", "feature_2", "feature_3", "feature_4"};
static const char *const READING_KEY[READINGS] = {"reading_1", "reading_2", "reading_3", "reading_4"};
static const char *const LABEL_KEY[READINGS] = {"label_1", "label_2", "label_3", "label_4"};

static void copy(char *to, size_t size, const char *from) { snprintf(to, size, "%s", from ? from : ""); }

// Home Assistant's way of saying it has no value.
static bool no_value(const char *state) {
  return !*state || !strcmp(state, "unavailable") || !strcmp(state, "unknown");
}

// A number from JSON, which the app sends as a number or as text; false when it is neither.
static bool number(JsonVariantConst v, float &out) {
  if (v.is<float>() || v.is<int>()) {
    out = v.as<float>();
    return std::isfinite(out);
  }
  const char *s = v | "";
  char *end = nullptr;
  out = strtof(s, &end);
  return *s && end != s && std::isfinite(out);
}

void PoolModel::choose(const JsonObjectConst &options) {
  copy(ids.pool_body, sizeof(ids.pool_body), options["pool_body"] | "");
  copy(ids.pool_switch, sizeof(ids.pool_switch), options["pool_switch"] | "");
  copy(ids.spa_body, sizeof(ids.spa_body), options["spa_body"] | "");
  copy(ids.spa_switch, sizeof(ids.spa_switch), options["spa_switch"] | "");
  for (int i = 0; i < 4; ++i) copy(ids.feature[i], sizeof(ids.feature[i]), options[FEATURE_KEY[i]] | "");
  for (int i = 0; i < READINGS; ++i) {
    copy(ids.reading[i], sizeof(ids.reading[i]), options[READING_KEY[i]] | "");
    copy(ids.label[i], sizeof(ids.label[i]), options[LABEL_KEY[i]] | "");
  }
  copy(ids.freeze, sizeof(ids.freeze), options["freeze"] | "");
}

bool PoolModel::chosen_any() const {
  if (*ids.pool_body || *ids.pool_switch || *ids.spa_body || *ids.spa_switch || *ids.freeze) return true;
  for (const auto &r : ids.reading)
    if (*r) return true;
  for (const auto &f : ids.feature)
    if (*f) return true;
  return false;
}

// One entity's availability: MISSING when the option is empty, UNAVAILABLE when it is chosen but has no usable state
// (or the app did not send it), OK otherwise.
static Avail avail_of(const char *id, JsonObjectConst e) {
  if (!*id) return Avail::MISSING;
  if (e.isNull()) return Avail::UNAVAILABLE;
  return no_value(e["state"] | "") ? Avail::UNAVAILABLE : Avail::OK;
}

static void read_body(Body &b, const char *body_id, const char *switch_id, JsonObjectConst body, JsonObjectConst power) {
  b = Body{};
  // The owner's name for the body (IntelliCenter names bodies freely: "Lap Pool", "Hot Tub"): the switch's, else the
  // water_heater's. Never a temperature sensor's ("Pool Last Temp").
  copy(b.name, sizeof(b.name), power["name"] | "");
  if (!*b.name && is_heater(body_id)) copy(b.name, sizeof(b.name), body["name"] | "");
  b.power = avail_of(switch_id, power);
  if (b.power == Avail::OK) b.on = !strcmp(power["state"] | "", "on");
  b.heater = is_heater(body_id);
  b.avail = avail_of(body_id, body);
  if (b.avail != Avail::OK) return;
  JsonObjectConst a = body["attributes"];
  // No heater: the sensor's state is the water's temperature, in its unit. Nothing to set, no heat source.
  if (!b.heater) {
    if (!number(body["state"], b.temp)) b.avail = Avail::UNAVAILABLE;
    b.set = b.min = b.max = NAN;
    copy(b.unit, sizeof(b.unit), a["unit_of_measurement"] | "");
    return;
  }
  // Without a water temperature the panel has nothing to say: unavailable, not a guessed 0°.
  if (!number(a["current_temperature"], b.temp)) {
    b.avail = Avail::UNAVAILABLE;
    return;
  }
  // The water_heater's own state says whether a heater fires for this body now: `on`; `idle` is heat chosen but not
  // firing, `off` no heat. So with pool and spa running at once, only the body being heated says so.
  b.heating = !strcmp(body["state"] | "", "on");
  if (!number(a["temperature"], b.set)) b.set = NAN;
  if (!number(a["min_temp"], b.min)) b.min = NAN;
  if (!number(a["max_temp"], b.max)) b.max = NAN;
  copy(b.unit, sizeof(b.unit), a["temperature_unit"] | "");
  copy(b.mode, sizeof(b.mode), a["operation_mode"] | "");
  for (JsonVariantConst m : a["operation_list"].as<JsonArrayConst>()) {
    if (b.mode_count >= 6) break;
    copy(b.modes[b.mode_count++], sizeof(b.modes[0]), m | "");
  }
}

static void read_reading(Reading &r, const char *id, JsonObjectConst e, bool binary) {
  r = Reading{};
  r.avail = avail_of(id, e);
  if (r.avail != Avail::OK) return;
  const char *state = e["state"] | "";
  if (binary) {
    r.on = !strcmp(state, "on");
  } else if (number(e["state"], r.value)) {
    copy(r.unit, sizeof(r.unit), e["attributes"]["unit_of_measurement"] | "");
  } else {
    r.avail = Avail::UNAVAILABLE;
  }
}

// Home Assistant names IntelliCenter's entities after the controller: "Backyard Cleaner". The words every chosen
// entity's name starts with are the controller's, so a feature key says only "Cleaner". With fewer than two names
// there is nothing to compare, and a name that would be left empty keeps its words.
void PoolModel::trim_names(JsonObjectConst e) {
  static const char *const KEYS[] = {"pool_body", "pool_switch", "spa_body", "spa_switch", "feature_1", "feature_2",
                                     "feature_3", "feature_4", "reading_1", "reading_2", "reading_3", "reading_4",
                                     "freeze"};
  const char *names[sizeof(KEYS) / sizeof(KEYS[0])];
  int n = 0;
  // Each name once: a body's switch and water_heater carry the same name, and two copies of "Backyard Lap Pool" would
  // make "Backyard Lap" look like the controller's words.
  for (const char *key : KEYS) {
    const char *name = e[key]["name"] | "";
    bool seen = !*name;
    for (int k = 0; k < n && !seen; ++k) seen = !strcmp(names[k], name);
    if (!seen) names[n++] = name;
  }
  size_t prefix = 0;  // bytes of whole words, with the space after them, that every name starts with
  if (n >= 2) {
    for (size_t i = 0;; ++i) {
      const char ch = names[0][i];
      bool same = ch != 0;
      for (int k = 1; k < n && same; ++k) same = names[k][i] == ch;
      if (!same) break;
      if (ch == ' ') prefix = i + 1;
    }
  }
  const auto trim = [&](char *name) {
    const size_t len = strlen(name);
    if (prefix && len > prefix && !strncmp(name, names[0], prefix)) memmove(name, name + prefix, len - prefix + 1);
  };
  trim(pool.name);
  trim(spa.name);
  for (Feature &f : feature) trim(f.name);
  for (Reading &r : reading) trim(r.name);
}

void PoolModel::read(JsonObjectConst data) {
  too_large = !strcmp(data["wait"] | "", "too_large");
  JsonObjectConst e = data["entities"];
  read_body(pool, ids.pool_body, ids.pool_switch, e["pool_body"], e["pool_switch"]);
  read_body(spa, ids.spa_body, ids.spa_switch, e["spa_body"], e["spa_switch"]);
  for (int i = 0; i < 4; ++i) {
    Feature &f = feature[i];
    JsonObjectConst fe = e[FEATURE_KEY[i]];
    f = Feature{};
    f.avail = avail_of(ids.feature[i], fe);
    f.light = !strncmp(ids.feature[i], "light.", 6);
    copy(f.name, sizeof(f.name), fe["name"] | "");
    if (f.avail == Avail::OK) f.on = !strcmp(fe["state"] | "", "on");
  }
  for (int i = 0; i < READINGS; ++i) {
    read_reading(reading[i], ids.reading[i], e[READING_KEY[i]], false);
    copy(reading[i].name, sizeof(reading[i].name), e[READING_KEY[i]]["name"] | "");
  }
  trim_names(e);
  read_reading(freeze, ids.freeze, e["freeze"], true);
}

}  // namespace esphome::pentair_pool
