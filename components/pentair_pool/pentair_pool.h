#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"
#include "pool_model.h"

namespace esphome::pentair_pool {

// The plugin: an ESPHome component and a tessera::Plugin. It registers its tile types in setup().
class PentairPool : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // What the body card shows: the entities of the tile that opened it, and which body. The tile sets them just before
  // it opens the card (a card gets the tile's data, never its options).
  Entities card_ids{};
  int card_body = 0;
};

}  // namespace esphome::pentair_pool
