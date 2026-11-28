#pragma once
// The whole-page tile (ai/blueprint.md §4): a status strip on top, the Pool and Spa panels, a row of feature keys at the
// bottom. Every object is made and placed in create(); on_state and on_theme only paint (ui::set_*, hidden flags).
#include "esphome/components/smart_display/plugin_api.h"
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
  uint32_t glyph = 0;   // the body's own icon: the pool or the bathtub
  lv_obj_t *icon = nullptr, *name = nullptr, *temp = nullptr, *sub = nullptr, *set = nullptr;
  Key power, minus, plus, source;
  int nx = 0, ny = 0, nw = 0, nh = 0;   // the icon and name: steps the heat source where there is no source key
  // The dial round the temperature (panels with room for it): a 270° track filled up to the setpoint, a dot at the
  // water's temperature, a knob at the setpoint. A tap on the ring sets the temperature there, where it is large enough.
  lv_obj_t *ring = nullptr, *dot = nullptr, *knob = nullptr;
  bool dial = false, ring_taps = false;
  int cx = 0, cy = 0, radius = 0, stroke = 0, knob_d = 0, dot_d = 0;   // radius: to the middle of the stroke
  Pending p_power, p_set, p_source;
};

class PoolPage : public tessera::Tile {
 public:
  explicit PoolPage(const tessera::Plugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override;
  void on_state(JsonObjectConst data) override;
  void on_tick(uint32_t epoch) override;
  void on_theme() override;
  void on_tap() override;

 private:
  void layout(int width, int height);
  void make_body(BodyView &v, uint32_t icon);
  void place_tall(BodyView &v, int x, int y, int w, int h);
  void place_row(BodyView &v, int x, int y, int w, int h);
  void paint();
  void paint_body(BodyView &v, const Body &b, const char *name_key);
  void paint_feature(int i);
  void paint_status();
  // Taps and what they send.
  uint32_t now() const;
  void tap_power(int body);
  void tap_step(int body, int dir);
  bool tap_ring(int body, int x, int y);
  void want_set(int body, float value);
  void place_dial(BodyView &v, int x, int y, int w, int h);
  void paint_dial(BodyView &v, const Body &b);
  void tap_source(int body);
  void tap_feature(int i);
  void send_set(int body);
  void fail(Pending &p);
  void settle();
  BodyView &view(int body) { return body ? spa_ : pool_; }
  const Body &model_body(int body) const { return body ? model_.spa : model_.pool; }

  const tessera::Plugin *plugin_;
  PoolModel model_;
  bool large_ = true;
  int gap_ = 0, key_h_ = 0;
  tessera::Font key_font_ = tessera::Font::BODY_LARGE;

  lv_obj_t *root_ = nullptr;            // everything but the message, hidden while the message shows
  lv_obj_t *title_ = nullptr, *line_ = nullptr;   // "Choose your pool", "Too many entities chosen"
  lv_obj_t *air_icon_ = nullptr, *air_ = nullptr, *warn_icon_ = nullptr, *warn_ = nullptr;
  BodyView pool_, spa_;
  Key feature_[4];
  Pending p_feature_[4];
  uint32_t ticks_ = 0;           // seconds on the glass: the clock while the screen's own is not set
  uint32_t failed_until_ = 0;    // "Didn't respond" shows in the status strip until then
};

}  // namespace esphome::pentair_pool
