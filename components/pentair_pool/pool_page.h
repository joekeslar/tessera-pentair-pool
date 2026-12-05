#pragma once
// The whole-page tile (ai/blueprint.md §4): a status strip on top, the Pool and Spa panels, a row of feature keys at the
// bottom. Every object is made and placed in create(); on_state and on_theme only paint (ui::set_*, hidden flags).
#include "esphome/components/smart_display/plugin_api.h"
#include "pentair_pool.h"
#include "pool_model.h"

namespace esphome::pentair_pool {

// A key: a rounded block with an icon, a word, or both. Its rectangle is kept for the hit test of Phase 3.
struct Key {
  lv_obj_t *bg = nullptr, *icon = nullptr, *text = nullptr;
  int x = 0, y = 0, w = 0, h = 0;
};

// A command on its way to Home Assistant (ai/blueprint.md §2, §6). The key shows what was asked for, in the pending
// look, until Home Assistant reports it (on_state) or `until` passes: then the page says it didn't respond.
struct Pending {
  bool active = false;
  uint32_t until = 0;     // when to give up
  bool on = false;        // a switch or light: the state asked for
  float set = 0;          // a setpoint: the value asked for
  char mode[24] = "";     // a heat source: the one asked for
  bool dirty = false;     // a setpoint changed again since it was sent: send it once taps settle
  uint32_t sent = 0;      // when the setpoint was last sent
};

// One body's parts. `tall` is the panel form (name, big temperature, a row of keys); otherwise one row.
struct BodyView {
  bool shown = false, tall = false;
  uint32_t glyph = 0;   // the body's own icon: the pool, the hot tub or the bathtub
  lv_obj_t *icon = nullptr, *name = nullptr, *temp = nullptr, *sub = nullptr, *set = nullptr;
  Key power, minus, plus, source;
  int nx = 0, ny = 0, nw = 0, nh = 0;   // the icon and name: steps the heat source where there is no source key
  // The dial round the temperature (panels with room for it): a 270° track filled up to the setpoint, a knob at the
  // setpoint, a bar across the ring at the water's temperature (`mark`) and small lines inside the ring up to it
  // (`scale`). On the tile it only shows; on the body card a finger drags it.
  lv_obj_t *ring = nullptr, *scale = nullptr, *knob = nullptr, *mark = nullptr;
  bool dial = false;
  int cx = 0, cy = 0, radius = 0, stroke = 0, knob_d = 0;   // radius: to the middle of the stroke
  int mark_half = 1, mark_at = -1, scale_n = -1, scale_span = -1;   // the bar's half width in degrees; what is drawn
  // "Heating" with its flame (ALERT red) in the dial's opening, or under the temperature: only while it heats.
  lv_obj_t *heat_icon = nullptr, *heat = nullptr;
  bool heat_ok = false;   // placed: the panel has room for it (a row says "Heating" on its line instead)
  bool heater = true;     // a water_heater, not a temperature sensor: no dial, steps or heat source without one
  bool steps = true;      // [-] Set [+] and the heat source: on the card and in a row; the tile's panel only shows
  bool dragging = false;   // a finger on the card's dial: `drag` is where it stands, not yet sent
  int drag = 0;
  int mx = 0, my = 0, mw = 0, mh = 0;   // the temperature (with its dial): a tap there on the tile opens the card
  Pending p_power, p_set, p_source;
};

// The page, as a tile (card_body -1: the pool, the spa, the feature keys and the top line) or inside the body card
// (card_body 0 the pool, 1 the spa: that body alone, its dial taking a finger).
class PoolPage : public tessera::Tile {
 public:
  explicit PoolPage(PentairPool *plugin, int card_body = -1) : plugin_(plugin), card_body_(card_body) {}

  void create(const tessera::TileContext &c) override;
  void open_as_card(lv_obj_t *parent, int width, int height);
  void on_state(JsonObjectConst data) override;
  void on_tick(uint32_t epoch) override;
  void on_theme() override;
  void on_tap() override;

 private:
  void build(lv_obj_t *parent, int width, int height);
  void layout(int width, int height);
  void open_body(int body);
  static void ring_event(lv_event_t *e);
  void make_body(BodyView &v, uint32_t icon);
  void place_tall(BodyView &v, int x, int y, int w, int h);
  void place_row(BodyView &v, int x, int y, int w, int h);
  void place_heat(BodyView &v, int cx, int y);
  void paint();
  void paint_body(BodyView &v, const Body &b, const char *name_key);
  void paint_feature(int i);
  void paint_status();
  // Taps and what they send.
  uint32_t now() const;
  void tap_power(int body);
  void tap_step(int body, int dir);
  void want_set(int body, float value);
  void place_dial(BodyView &v, int x, int y, int w, int h);
  void paint_dial(BodyView &v, const Body &b);
  void paint_scale(BodyView &v, float temp, float lo, float hi);
  void tap_source(int body);
  void tap_feature(int i);
  void send_set(int body);
  void fail(Pending &p);
  void settle();
  BodyView &view(int body) { return body ? spa_ : pool_; }
  const Body &model_body(int body) const { return body ? model_.spa : model_.pool; }

  PentairPool *plugin_;
  int card_body_ = -1, tile_ = -1;
  PoolModel model_;
  bool large_ = true;
  int gap_ = 0, key_h_ = 0, status_w_ = 0;
  tessera::Font key_font_ = tessera::Font::BODY_LARGE;

  lv_obj_t *root_ = nullptr;            // everything but the message, hidden while the message shows
  lv_obj_t *title_ = nullptr, *line_ = nullptr;   // "Choose your pool", "Too many entities chosen"
  lv_obj_t *air_icon_ = nullptr, *warn_icon_ = nullptr, *warn_ = nullptr;
  lv_obj_t *reading_[READINGS] = {};   // the top line's readings, spread from the left edge to the right
  lv_obj_t *divider_ = nullptr;       // the hairline between two panels
  int status_h_ = 0;
  BodyView pool_, spa_;
  Key feature_[4];
  Pending p_feature_[4];
  uint32_t ticks_ = 0;           // seconds on the glass: the clock while the screen's own is not set
  uint32_t failed_until_ = 0;    // "Didn't respond" shows in the status strip until then
};

// The body card: the page for one body (PentairPool::card_body), full size.
class BodyCard : public tessera::Card {
 public:
  explicit BodyCard(PentairPool *plugin) : page_(plugin, plugin->card_body) {}
  void open(const tessera::CardContext &c) override { page_.open_as_card(c.parent, c.width, c.height); }
  void on_state(JsonObjectConst data) override { page_.on_state(data); }
  void on_tick(uint32_t epoch) override { page_.on_tick(epoch); }
  void on_theme() override { page_.on_theme(); }
  void on_tap() override { page_.on_tap(); }

 private:
  PoolPage page_;
};

}  // namespace esphome::pentair_pool
