#pragma once
// What the page knows of the pool, read from the entities the person chose. No LVGL here: parsing, availability and
// (from Phase 3) pending commands, so the logic that keeps the page honest stays small and readable.
#include <cstdint>
#include <cstring>
#include "esphome/components/smart_display/plugin_api.h"

namespace esphome::pentair_pool {

// MISSING: nobody chose the entity (its part is hidden). UNAVAILABLE: chosen, but Home Assistant has no value. OK: a value.
enum class Avail : uint8_t { MISSING, UNAVAILABLE, OK };

// The readings of the top line (Reading 1 to 4 in the tile's settings): the air, the salt, pH, whatever was chosen.
constexpr int READINGS = 4;

// The entity ids the page acts on, copied from the tile's options in create().
struct Entities {
  char pool_body[48], pool_switch[48], spa_body[48], spa_switch[48];
  char feature[4][48];
  char reading[READINGS][48], freeze[48];
  char label[READINGS][65];   // the person's short name for a reading; empty: the entity's own
};

// Whether a body's chosen entity is its heater (a water_heater) or only its temperature (a sensor, for a body the
// integration gives no water_heater because no heater serves it). Empty counts as a heater: nothing chosen, nothing shown.
inline bool is_heater(const char *body_id) { return !*body_id || !strncmp(body_id, "water_heater.", 13); }

// A body of water: the pool or the spa. A water_heater for the temperatures and the heat source, a switch for on/off.
// A body without a heater has a temperature sensor instead: its temperature only, no setpoint, heat source or heating.
struct Body {
  Avail avail = Avail::MISSING;   // of the water_heater
  Avail power = Avail::MISSING;   // of the switch
  bool on = false;
  char name[64] = "";             // the owner's name for it, without the controller's words; empty: "Pool" / "Spa"
  float temp = 0, set = 0, min = 0, max = 0;
  char unit[8] = "";
  char mode[24] = "";             // operation_mode: the heat source
  char modes[6][24] = {};         // operation_list
  uint8_t mode_count = 0;
  bool heater = true;             // a water_heater was chosen, not a temperature sensor
  bool heating = false;           // the water_heater's state is `on`: a heater fires for this body now
};

struct Feature {
  Avail avail = Avail::MISSING;
  bool on = false;
  bool light = false;             // a light entity (light.turn_on) or a switch (switch.turn_on)
  char name[40] = "";
};

struct Reading {
  Avail avail = Avail::MISSING;
  bool on = false;                // for a binary_sensor
  float value = 0;                // for a sensor
  char unit[8] = "";
  char name[40] = "";             // the entity's name, without the controller's (trim_names)
};

class PoolModel {
 public:
  // The tile's options: which entities were chosen. Every part of an option left empty stays MISSING.
  void choose(const JsonObjectConst &options);
  // The app's data for the tile: {"entities": {"pool_body": {...}, ...}}, or {"wait": "too_large"}.
  void read(JsonObjectConst data);

  bool chosen_any() const;        // at least one entity chosen
  bool too_large = false;         // the chosen entities' data does not fit the tile's budget

  Entities ids{};
  Body pool, spa;
  Feature feature[4];
  Reading reading[READINGS], freeze;

 private:
  void trim_names(JsonObjectConst entities);
};

}  // namespace esphome::pentair_pool
