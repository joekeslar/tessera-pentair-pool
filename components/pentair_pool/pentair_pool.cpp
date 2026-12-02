#include "pentair_pool.h"
#include "pool_page.h"

namespace esphome::pentair_pool {

void PentairPool::setup() {
  // The id is the tile's id in the manifest; the core makes a PoolPage for every page that shows one.
  add_tile("pool", [this]() { return new PoolPage(this); });
  // One body full size: the dial you drag, and the body's keys. Opened by a tap on a body's temperature in the tile.
  add_card("body", [this]() { return new BodyCard(this); });
}

}  // namespace esphome::pentair_pool
