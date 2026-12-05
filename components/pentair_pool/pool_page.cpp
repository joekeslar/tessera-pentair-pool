#include "pool_page.h"
#include "esphome/core/log.h"
#include <strings.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <utility>

namespace esphome::pentair_pool {

using tessera::Font;
using tessera::Tone;
namespace ui = tessera::ui;

static const char *const TAG = "pentair_pool";
static const uint32_t WAIT_S = 10;     // how long a command may stay pending (spec §8)
static const uint32_t SETTLE_S = 2;    // setpoint taps closer than this go out as one action
static const uint32_t FAILED_S = 4;    // how long "Didn't respond" shows

// Icons of Tessera's set (screen_manager/app/tile_icons.py).
static const uint32_t ICON_POOL = 0xF0606, ICON_SPA = 0xF1818, ICON_THERMOMETER = 0xF050F, ICON_LIGHT = 0xF0335,
                      ICON_POWER = 0xF0425, ICON_CLEANER = 0xF070D, ICON_MINUS = 0xF0374, ICON_PLUS = 0xF0415,
                      ICON_SNOWFLAKE = 0xF0717, ICON_ALERT = 0xF0028, ICON_FIRE = 0xF0238;
// The spa's better icon, a figure in a tub with steam. Not in Tessera's fixed set: only a screen that took it as one of
// its own icons (Screen settings, Icons) has it, so the spa asks the font and keeps the bathtub elsewhere.
static const uint32_t ICON_HOT_TUB = 0xF0828;
// Feature keys by kind (feature_icon). In the fixed set: fan, water, sprinkler, lightbulb-group. A screen's own only:
// waterfall, fountain, water-pump.
static const uint32_t ICON_FAN = 0xF0210, ICON_WATER = 0xF058C, ICON_SPRINKLER = 0xF105F, ICON_LIGHT_GROUP = 0xF1253,
                      ICON_WATERFALL = 0xF1849, ICON_FOUNTAIN = 0xF096B, ICON_WATER_PUMP = 0xF058F;

static int lh(Font f) { return ui::line_height(f); }

// Hide or show a part, only when that changes.
static void show(lv_obj_t *o, bool on) {
  if (!o) return;
  const bool hidden = lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN);
  if (on && hidden) lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
  if (!on && !hidden) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

static void place(lv_obj_t *o, int x, int y, int w, int h) {
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, std::max(w, 1), std::max(h, 1));
}

static void align(lv_obj_t *label, lv_text_align_t a) { lv_obj_set_style_text_align(label, a, 0); }

// A style of the dial's own, set only when it changes. LVGL redraws an object (and lays out the page again, for a border
// width) on every style set, even of the value it has: painted once a second and on every state, the two large rings
// then kept the screen too busy to hear a finger let go in time, and taps were lost (2026-11-30).
static void style_color(lv_obj_t *o, lv_style_prop_t prop, lv_color_t color, lv_style_selector_t part) {
  lv_style_value_t now;
  if (lv_obj_get_local_style_prop(o, prop, &now, part) == LV_STYLE_RES_FOUND && lv_color_eq(now.color, color)) return;
  lv_style_value_t v;
  v.color = color;
  lv_obj_set_local_style_prop(o, prop, v, part);
}
static void style_num(lv_obj_t *o, lv_style_prop_t prop, int32_t num, lv_style_selector_t part) {
  lv_style_value_t now;
  if (lv_obj_get_local_style_prop(o, prop, &now, part) == LV_STYLE_RES_FOUND && now.num == num) return;
  lv_style_value_t v;
  v.num = num;
  lv_obj_set_local_style_prop(o, prop, v, part);
}

static std::string degrees(float v) {
  if (!std::isfinite(v)) return "--";   // the digits font has "-", not a dash
  char t[16];
  snprintf(t, sizeof(t), "%.0f°", v);
  return t;
}

// A reading's value in its unit: a temperature in degrees (78°), a percentage against its number (75%), any other unit
// after a space (3350 ppm). Whole numbers without decimals, others with one (pH 7.4).
static std::string reading_value(float v, const char *unit) {
  if (strstr(unit, "°")) return degrees(v);
  char t[32];
  if (std::fabs(v - std::round(v)) < 0.05f) snprintf(t, sizeof(t), "%.0f", v);
  else snprintf(t, sizeof(t), "%.1f", v);
  std::string out = t;
  if (*unit && strcmp(unit, "%")) out += ' ';
  return out + unit;
}

// A key: a grey block (TRACK, the grey keys inside a card) with an icon and/or a word.
static Key make_key(lv_obj_t *parent, bool icon, bool text, Font font) {
  Key k;
  k.bg = ui::block(parent, theme::TRACK);
  lv_obj_clear_flag(k.bg, LV_OBJ_FLAG_SCROLLABLE);
  if (icon) k.icon = ui::label(k.bg, Font::ICON_SMALL, theme::INK);
  if (text) {
    k.text = ui::label(k.bg, font, theme::INK);
    align(k.text, LV_TEXT_ALIGN_CENTER);
  }
  return k;
}

// Size a key and lay out its insides: an icon alone in the middle; an icon at the left of a word; a word alone.
static void place_key(Key &k, int x, int y, int w, int h, Font font) {
  k.x = x, k.y = y, k.w = w, k.h = h;
  place(k.bg, x, y, w, h);
  const int ih = lh(Font::ICON_SMALL), th = lh(font), inset = ui::px(8);
  if (k.icon && !k.text) {
    place(k.icon, 0, (h - ih) / 2, w, ih);
    align(k.icon, LV_TEXT_ALIGN_CENTER);
  } else if (k.icon && w < ui::mm(18)) {
    // Too narrow for both: the word says more than the icon.
    show(k.icon, false);
    place(k.text, ui::px(4), (h - th) / 2, w - ui::px(8), th);
  } else if (k.icon) {
    place(k.icon, inset, (h - ih) / 2, ih + ui::px(4), ih);
    const int left = inset + ih + ui::px(6);
    place(k.text, left, (h - th) / 2, w - left - inset, th);
  } else if (k.text) {
    place(k.text, inset, (h - th) / 2, w - 2 * inset, th);
  }
}

// A key on (ACCENT with ON_ACCENT words), off (grey with ink), waiting for Home Assistant (pale blue with ink: never
// the on colour, spec §3.1) or with nothing to say (grey with muted words).
enum class KeyLook : uint8_t { ON, OFF, PENDING, DEAD };
static void paint_key(Key &k, KeyLook look) {
  ui::set_fill(k.bg, Tone::NORMAL,
               look == KeyLook::ON ? theme::ACCENT : look == KeyLook::PENDING ? theme::ACCENT_TINT : theme::TRACK);
  const theme::Role ink = look == KeyLook::ON ? theme::ON_ACCENT : look == KeyLook::DEAD ? theme::MUTED : theme::INK;
  if (k.icon) ui::set_color(k.icon, ink);
  if (k.text) ui::set_color(k.text, ink);
}

// The dial: 270° from the lower left (135°, LVGL's angles run clockwise from 3 o'clock) round to the lower right.
static const int DIAL_FROM = 135, DIAL_SPAN = 270;

// What the ring spans. IntelliCenter reports a minimum far below any water anyone heats (4 °F), which would crowd every
// setpoint into the ring's last third: the ring starts at 40 % of the maximum (42 °F of 104 °F, 16 °C of 40 °C), and
// − takes the setpoint lower than that.
static bool dial_range(const Body &b, float &lo, float &hi) {
  if (!std::isfinite(b.max)) return false;
  hi = b.max;
  lo = std::roundf(hi * 0.4f);
  if (std::isfinite(b.min)) lo = std::max(lo, b.min);
  return hi - lo >= 1;
}

static int dial_angle(float v, float lo, float hi) {
  const float part = std::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
  return DIAL_FROM + static_cast<int>(std::lround(part * DIAL_SPAN));
}

// Place a part only where it moves to: lv_obj_set_pos/size set a style each time, and each set redraws the part.
static void move(lv_obj_t *o, int x, int y, int w, int h) {
  if (lv_obj_get_style_x(o, LV_PART_MAIN) == x && lv_obj_get_style_y(o, LV_PART_MAIN) == y &&
      lv_obj_get_style_width(o, LV_PART_MAIN) == std::max(w, 1) && lv_obj_get_style_height(o, LV_PART_MAIN) == std::max(h, 1))
    return;
  place(o, x, y, w, h);
}

// A round mark on the ring (the knob), centred on its angle.
static void place_mark(lv_obj_t *o, const BodyView &v, int angle, int size) {
  const float a = angle * 3.14159265f / 180;
  const int x = v.cx + static_cast<int>(std::lround(v.radius * std::cos(a)));
  const int y = v.cy + static_cast<int>(std::lround(v.radius * std::sin(a)));
  place(o, x - size / 2, y - size / 2, size, size);
}

static bool inside(int x, int y, int kx, int ky, int kw, int kh) {
  return kw > 0 && x >= kx && x < kx + kw && y >= ky && y < ky + kh;
}
static bool hit(const Key &k, int x, int y) {
  return k.bg && !lv_obj_has_flag(k.bg, LV_OBJ_FLAG_HIDDEN) && inside(x, y, k.x, k.y, k.w, k.h);
}

// ---------------------------------------------------------------------------------------------------------------------
// Making and placing
// ---------------------------------------------------------------------------------------------------------------------

void PoolPage::create(const tessera::TileContext &c) {
  model_.choose(c.options);
  tile_ = c.tile;
  build(c.parent, c.width, c.height);
}

// The body card: the entities of the tile that opened it (PentairPool::card_ids), one body.
void PoolPage::open_as_card(lv_obj_t *parent, int width, int height) {
  model_.ids = plugin_->card_ids;
  build(parent, width, height);
}

void PoolPage::build(lv_obj_t *parent, int width, int height) {
  large_ = ui::large();
  gap_ = ui::px(large_ ? 12 : 6);
  key_font_ = large_ ? Font::BODY_LARGE : Font::BODY;
  key_h_ = std::max(ui::mm(large_ ? 9 : 7), lh(key_font_) + ui::px(large_ ? 16 : 8));

  // The message stands alone in the middle of the page; root_ holds the rest.
  title_ = ui::label(parent, Font::HEADLINE, theme::INK);
  line_ = ui::label(parent, Font::BODY, theme::MUTED);
  align(title_, LV_TEXT_ALIGN_CENTER);
  align(line_, LV_TEXT_ALIGN_CENTER);
  const int top = (height - lh(Font::HEADLINE) - lh(Font::BODY)) / 2;
  place(title_, 0, top, width, lh(Font::HEADLINE));
  place(line_, 0, top + lh(Font::HEADLINE), width, lh(Font::BODY));

  root_ = lv_obj_create(parent);
  lv_obj_remove_style_all(root_);
  lv_obj_clear_flag(root_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
  place(root_, 0, 0, width, height);

  air_icon_ = ui::label(root_, Font::ICON_SMALL, theme::MUTED);
  for (lv_obj_t *&r : reading_) {
    r = ui::label(root_, Font::BODY, theme::MUTED);
    show(r, false);
  }
  warn_icon_ = ui::label(root_, Font::ICON_SMALL, theme::MUTED);
  warn_ = ui::label(root_, Font::BODY, theme::MUTED);
  align(warn_, LV_TEXT_ALIGN_RIGHT);
  ui::set_text(air_icon_, ui::icon(ICON_THERMOMETER));

  make_body(pool_, ICON_POOL);
  make_body(spa_, ui::covers(ui::icon(ICON_HOT_TUB), Font::ICON_SMALL) ? ICON_HOT_TUB : ICON_SPA);
  for (int i = 0; i < 4; ++i) feature_[i] = make_key(root_, true, true, key_font_);

  layout(width, height);
  paint();
}

void PoolPage::make_body(BodyView &v, uint32_t icon) {
  v.glyph = icon;
  // The dial first, so the temperature draws over it. On the tile it takes no taps (a tap on it opens the card, found
  // by where it is); on the card the ring is LVGL's own arc under the finger: dragged, it says the value (ring_event).
#if LV_USE_ARC
  v.ring = lv_arc_create(root_);
  lv_obj_remove_style_all(v.ring);
  if (card_body_ < 0) {
    lv_obj_clear_flag(v.ring, LV_OBJ_FLAG_CLICKABLE);
  } else {
    for (lv_event_code_t code : {LV_EVENT_VALUE_CHANGED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
      lv_obj_add_event_cb(v.ring, &PoolPage::ring_event, code, this);
  }
  lv_obj_set_style_arc_opa(v.ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(v.ring, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(v.ring, true, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(v.ring, true, LV_PART_INDICATOR);
  lv_arc_set_bg_angles(v.ring, DIAL_FROM, (DIAL_FROM + DIAL_SPAN) % 360);
  // The small lines just inside the ring, from its start up to the water's temperature: one LVGL scale, its own ticks
  // (no main line, no labels), its angle span cut to end at the water.
#if LV_USE_SCALE
  v.scale = lv_scale_create(root_);
  lv_obj_remove_style_all(v.scale);
  lv_obj_clear_flag(v.scale, LV_OBJ_FLAG_CLICKABLE);
  lv_scale_set_mode(v.scale, LV_SCALE_MODE_ROUND_INNER);
  lv_scale_set_label_show(v.scale, false);
  lv_scale_set_rotation(v.scale, DIAL_FROM);
  lv_scale_set_major_tick_every(v.scale, 1000);   // all ticks alike: the first is "major", styled as the rest
  lv_obj_set_style_arc_opa(v.scale, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_width(v.scale, 0, LV_PART_MAIN);
#endif
  v.knob = ui::block(root_, theme::KNOB);
  lv_obj_clear_flag(v.knob, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_radius(v.knob, LV_RADIUS_CIRCLE, 0);
  // The water's temperature: a short bar across the ring, over the knob. An arc a few degrees long and about twice
  // as wide as the ring, square-ended.
  v.mark = lv_arc_create(root_);
  lv_obj_remove_style_all(v.mark);
  lv_obj_clear_flag(v.mark, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_opa(v.mark, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(v.mark, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(v.mark, false, LV_PART_MAIN);
  for (lv_obj_t *o : {v.ring, v.scale, v.knob, v.mark}) show(o, false);
#endif
  v.icon = ui::label(root_, Font::ICON_SMALL, theme::INK);
  ui::set_text(v.icon, ui::icon(icon));
  v.name = ui::label(root_, Font::TITLE, theme::INK);
  v.temp = ui::label(root_, Font::VALUE, theme::INK);
  v.sub = ui::label(root_, Font::BODY, theme::MUTED);
  v.set = ui::label(root_, key_font_, theme::INK);
  align(v.set, LV_TEXT_ALIGN_CENTER);
  v.power = make_key(root_, false, true, key_font_);
  v.minus = make_key(root_, true, false, key_font_);
  v.plus = make_key(root_, true, false, key_font_);
  v.source = make_key(root_, true, true, key_font_);
  ui::set_text(v.minus.icon, ui::icon(ICON_MINUS));
  ui::set_text(v.plus.icon, ui::icon(ICON_PLUS));
  ui::set_text(v.source.icon, ui::icon(ICON_FIRE));
  v.heat_icon = ui::label(root_, Font::ICON_SMALL, theme::MUTED);
  v.heat = ui::label(root_, Font::BODY, theme::MUTED);
  ui::set_text(v.heat_icon, ui::icon(ICON_FIRE));
  ui::set_text(v.heat, plugin_->text("heating"));
  show(v.heat_icon, false);
  show(v.heat, false);
}

// A body nobody chose: none of its parts is placed, so none may show.
static void hide_body(BodyView &v) {
  for (lv_obj_t *o : {v.icon, v.name, v.temp, v.sub, v.set, v.power.bg, v.minus.bg, v.plus.bg, v.source.bg, v.ring,
                      v.scale, v.knob, v.mark, v.heat_icon, v.heat})
    show(o, false);
  v.dial = false;
  v.heat_ok = false;
}

void PoolPage::layout(int w, int h) {
  const auto &ids = model_.ids;
  pool_.shown = card_body_ != 1 && (*ids.pool_body || *ids.pool_switch);
  spa_.shown = card_body_ != 0 && (*ids.spa_body || *ids.spa_switch);
  pool_.heater = is_heater(ids.pool_body);
  spa_.heater = is_heater(ids.spa_body);
  // The card is the body alone: its keys, not the feature keys.
  int features = 0;
  for (int i = 0; i < 4; ++i) {
    const bool on = card_body_ < 0 && *ids.feature[i];
    features += on ? 1 : 0;
    show(feature_[i].bg, on);
  }
  if (!pool_.shown) hide_body(pool_);
  if (!spa_.shown) hide_body(spa_);

  // The status strip.
  const int sh = std::max(lh(Font::BODY), lh(Font::ICON_SMALL));
  const int iw = lh(Font::ICON_SMALL) + ui::px(4);
  place(air_icon_, 0, (sh - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));
  status_w_ = w;
  status_h_ = sh;   // the readings are placed as they are painted: where each goes depends on the words
  place(warn_, w / 2, (sh - lh(Font::BODY)) / 2, w / 2 - iw - ui::px(2), lh(Font::BODY));
  place(warn_icon_, w - iw, (sh - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));

  // The feature keys, as wide as the page allows, in the order of the options.
  int bottom = h;
  if (features) {
    bottom = h - key_h_ - gap_;
    const int kw = (w - gap_ * (features - 1)) / features;
    for (int i = 0, n = 0; i < 4; ++i) {
      if (card_body_ >= 0 || !*ids.feature[i]) continue;
      place_key(feature_[i], n * (kw + gap_), h - key_h_, kw, key_h_, key_font_);
      ++n;
    }
  }

  // The bodies, between the strip and the keys: side by side, one above the other, or as one row each.
  const int top = sh + gap_;
  const int area_h = bottom - top;
  const int bodies = (pool_.shown ? 1 : 0) + (spa_.shown ? 1 : 0);
  if (!bodies || area_h <= 0) return;
  // A panel needs its two rows of keys and the temperature between them; DIGITS and the line under it where there is room.
  const int tall_h = key_h_ + gap_ + lh(Font::VALUE) + gap_ + key_h_;
  // Its bottom row: [-] Set 101° [+]; the heat source key comes only where there is room for it too.
  const int tall_w = 2 * key_h_ + ui::mm(30);
  BodyView *views[2] = {pool_.shown ? &pool_ : &spa_, pool_.shown && spa_.shown ? &spa_ : nullptr};
  if (bodies == 1) {
    if (area_h >= tall_h && w >= tall_w) place_tall(*views[0], 0, top, w, area_h);
    else {
      const int rh = std::min(area_h, key_h_ * 2);
      place_row(*views[0], 0, top + (area_h - rh) / 2, w, rh);
    }
    return;
  }
  const int half_w = (w - 2 * gap_) / 2, half_h = (area_h - gap_) / 2;
  if (area_h >= tall_h && half_w >= tall_w) {
    // A hairline between the two panels (its colour painted, so it follows the theme).
    divider_ = ui::block(root_, theme::LINE);
    place(divider_, half_w + gap_, top, std::max(1, ui::px(1)), area_h);
    place_tall(*views[0], 0, top, half_w, area_h);
    place_tall(*views[1], half_w + 2 * gap_, top, w - half_w - 2 * gap_, area_h);
  } else if (half_h >= tall_h && w >= tall_w) {
    divider_ = ui::block(root_, theme::LINE);
    place(divider_, 0, top + half_h + gap_ / 2, w, std::max(1, ui::px(1)));
    place_tall(*views[0], 0, top, w, half_h);
    place_tall(*views[1], 0, top + half_h + gap_, w, area_h - half_h - gap_);
  } else {
    place_row(*views[0], 0, top, w, half_h);
    place_row(*views[1], 0, top + half_h + gap_, w, area_h - half_h - gap_);
  }
}

// The panel: name and on/off key on top, the water's temperature large. On the card (and nowhere else) the setpoint and
// heat source keys at the bottom; the tile's panel only shows, and a tap on it opens the card.
void PoolPage::place_tall(BodyView &v, int x, int y, int w, int h) {
  v.tall = true;
  v.steps = card_body_ >= 0 && v.heater;   // without a heater nothing to set, on the card either
  v.heat_ok = false;
  const int iw = lh(Font::ICON_SMALL) + ui::px(6), pw = std::max(ui::mm(16), w / 4);
  place(v.icon, x, y + (key_h_ - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));
  place(v.name, x + iw, y + (key_h_ - lh(Font::TITLE)) / 2, w - iw - pw - gap_, lh(Font::TITLE));
  v.nx = x, v.ny = y, v.nw = w - pw - gap_, v.nh = key_h_;
  place_key(v.power, x + w - pw, y, pw, key_h_, key_font_);

  // The temperature and its line in the middle of the room under the top row (above the keys on the card): inside the
  // dial where there is room for one.
  const int room = h - key_h_ - gap_ - (v.steps ? key_h_ + gap_ : 0);
  v.mx = x, v.my = y + key_h_ + gap_, v.mw = w, v.mh = room;
  if (v.heater) {
    place_dial(v, x, y + key_h_ + gap_, w, room);
  } else {
    v.dial = false;   // no setpoint to show: the temperature alone, with "No heater" under it
    for (lv_obj_t *o : {v.ring, v.scale, v.knob, v.mark}) show(o, false);
  }
  if (!v.dial) {
    const int hh = std::max(lh(Font::ICON_SMALL), lh(Font::BODY));
    const Font big = lh(Font::DIGITS) + lh(Font::BODY) <= room ? Font::DIGITS : Font::VALUE;
    ui::set_font(v.temp, big);
    const bool heat_room = room >= lh(big) + lh(Font::BODY) + hh;
    const int ty = y + key_h_ + gap_ + std::max(0, (room - lh(big) - lh(Font::BODY) - (heat_room ? hh : 0)) / 2);
    place(v.temp, x, ty, w, lh(big));
    place(v.sub, x, ty + lh(big), w, lh(Font::BODY));
    align(v.temp, LV_TEXT_ALIGN_CENTER);   // in the middle of the panel, where the dial would stand
    align(v.sub, LV_TEXT_ALIGN_CENTER);
    // Without room for the line, the On key still says how the body is.
    show(v.sub, room >= lh(big) + lh(Font::BODY));
    if (heat_room) place_heat(v, x + w / 2, ty + lh(big) + lh(Font::BODY));
  }

  if (!v.steps) {
    for (lv_obj_t *o : {v.minus.bg, v.plus.bg, v.set, v.source.bg}) show(o, false);
    v.source.w = 0;
    return;
  }
  // Bottom row: [-] Set 90° [+]  [heat source]
  const int by = y + h - key_h_;
  const int set_w = std::max(ui::mm(14), ui::text_width(tessera::fill(plugin_->text("set"), "t", "100°"), key_font_) +
                                             ui::px(8));
  const int stepper = key_h_ * 2 + set_w;
  place_key(v.minus, x, by, key_h_, key_h_, key_font_);
  place(v.set, x + key_h_, by + (key_h_ - lh(key_font_)) / 2, set_w, lh(key_font_));
  place_key(v.plus, x + key_h_ + set_w, by, key_h_, key_h_, key_font_);
  const int sw = w - stepper - gap_;
  if (sw >= ui::mm(18)) place_key(v.source, x + stepper + gap_, by, sw, key_h_, key_font_);
  else show(v.source.bg, false);
}

// "Heating" and its flame, centred on cx with its top at y.
void PoolPage::place_heat(BodyView &v, int cx, int y) {
  const int ih = lh(Font::ICON_SMALL), th = lh(Font::BODY), hh = std::max(ih, th);
  const int iw = ih + ui::px(2), tw = ui::text_width(plugin_->text("heating"), Font::BODY) + ui::px(2);
  const int left = cx - (iw + tw) / 2;
  place(v.heat_icon, left, y + (hh - ih) / 2, iw, ih);
  place(v.heat, left + iw, y + (hh - th) / 2, tw, th);
  v.heat_ok = true;
}

// The dial in the room (x, y, w, h) of a panel, as large as the room allows, with the temperature and its line inside
// and "Heating" in the opening at the bottom. No dial where the temperature would not fit inside the ring: the panel
// then shows the temperature alone.
void PoolPage::place_dial(BodyView &v, int x, int y, int w, int h) {
  v.dial = false;
  // As large as the room, on the tile as on the card. Pressed, the tile is drawn again whole: on 2026-11-30 a ring on the
  // whole page took the 7-inch so long that the tap was lost, but that was before paints compared their styles; since
  // 0.2.1 the whole page with its dial takes taps on the 7-inch.
  const int d = std::min(w, h);
  const int stroke = std::clamp(d * 8 / 100, std::max(4, ui::px(6)), ui::px(22));
  const int knob = stroke + ui::px(large_ ? 10 : 6);
  const int inner = d - 2 * std::max(stroke, knob);
  auto fits = [&](Font f) {
    return ui::text_width("100°", f) <= inner * 78 / 100 && lh(f) + lh(Font::BODY) <= inner * 70 / 100;
  };
  const Font big = fits(Font::DIGITS) ? Font::DIGITS : Font::VALUE;
  if (!v.ring || !fits(big)) {
    for (lv_obj_t *o : {v.ring, v.scale, v.knob, v.mark}) show(o, false);
    return;
  }
  v.dial = true;
  v.cx = x + w / 2, v.cy = y + h / 2;
  v.stroke = stroke;
  v.radius = d / 2 - std::max(stroke, knob) / 2;
  const int size = 2 * v.radius + stroke;   // LVGL draws the stroke inside the object's edge
  place(v.ring, v.cx - size / 2, v.cy - size / 2, size, size);
  lv_obj_set_style_arc_width(v.ring, stroke, LV_PART_MAIN);
  lv_obj_set_style_arc_width(v.ring, stroke, LV_PART_INDICATOR);
  v.knob_d = knob;

  // The small lines: a little inside the ring, half the ring's width long.
  if (v.scale) {
    const int sd = 2 * (v.radius - stroke / 2 - ui::px(3)), len = std::max(ui::px(5), stroke / 2);
    place(v.scale, v.cx - sd / 2, v.cy - sd / 2, sd, sd);
    for (lv_part_t part : {LV_PART_ITEMS, LV_PART_INDICATOR}) {
      lv_obj_set_style_length(v.scale, len, part);
      lv_obj_set_style_line_width(v.scale, std::max(1, ui::px(2)), part);
    }
    v.scale_n = v.scale_span = -1;   // drawn again by paint
  }
  // The water's bar: across the ring, about twice its width, as thick as half the ring.
  const int bar = stroke * 2 + ui::px(2), md = 2 * v.radius + bar;
  place(v.mark, v.cx - md / 2, v.cy - md / 2, md, md);
  lv_obj_set_style_arc_width(v.mark, bar, LV_PART_MAIN);
  const float thick = std::max(ui::px(4), stroke * 55 / 100);
  v.mark_half = std::max(1, static_cast<int>(std::lround(thick / 2 / v.radius * 180 / 3.14159265f)));
  v.mark_at = -1;

  ui::set_font(v.temp, big);
  align(v.temp, LV_TEXT_ALIGN_CENTER);
  align(v.sub, LV_TEXT_ALIGN_CENTER);
  // The words as wide as fits() allowed, so the corners of their boxes stay clear of the ring and its marks.
  const int tw = inner * 80 / 100, ty = v.cy - (lh(big) + lh(Font::BODY)) / 2;
  place(v.temp, v.cx - tw / 2, ty, tw, lh(big));
  place(v.sub, v.cx - tw / 2, ty + lh(big), tw, lh(Font::BODY));
  show(v.sub, true);
  // "Heating": its top where the ring's two ends are, below the words, inside the room.
  const int hh = std::max(lh(Font::ICON_SMALL), lh(Font::BODY));
  const int hy = std::max(ty + lh(big) + lh(Font::BODY), v.cy + v.radius * 707 / 1000);
  place_heat(v, v.cx, std::min(hy, y + h - hh));
}

// One row: icon and name with the state under it, the temperature, then [-] Set [+] and the on/off key at the right.
// The heat source has no room here: a tap on the icon or name steps through it, and the line under the name says it.
void PoolPage::place_row(BodyView &v, int x, int y, int w, int h) {
  v.tall = false;
  v.dial = false;
  v.steps = v.heater;
  v.heat_ok = false;   // a row says "Heating" on its line
  for (lv_obj_t *o : {v.ring, v.scale, v.knob, v.mark, v.heat_icon, v.heat}) show(o, false);
  show(v.source.bg, false);
  const int kh = std::min(key_h_, h), ky = y + (h - kh) / 2;
  const int pw = std::max({ui::mm(large_ ? 12 : 8), ui::text_width(plugin_->text("off"), key_font_) + ui::px(12),
                           ui::text_width(plugin_->text("on"), key_font_) + ui::px(12)});
  const int set_w = ui::text_width("100°", key_font_) + ui::px(8);
  int right = x + w - pw;
  place_key(v.power, right, ky, pw, kh, key_font_);
  const int sk = std::min(kh, ui::mm(large_ ? 8 : 7));   // -/+ as narrow as a finger allows
  if (v.heater) {
    right -= gap_ + sk;
    place_key(v.plus, right, ky, sk, kh, key_font_);
    right -= set_w;
    place(v.set, right, ky + (kh - lh(key_font_)) / 2, set_w, lh(key_font_));
    right -= sk;
    place_key(v.minus, right, ky, sk, kh, key_font_);
  } else {
    for (lv_obj_t *o : {v.minus.bg, v.plus.bg, v.set}) show(o, false);
  }

  const Font big = lh(Font::VALUE) <= h ? Font::VALUE : Font::HEADLINE;
  ui::set_font(v.temp, big);
  const int tw = ui::text_width("100°", big) + ui::px(4);
  right -= gap_ + tw;
  place(v.temp, std::max(right, x), y + (h - lh(big)) / 2, tw, lh(big));
  v.mx = std::max(right, x), v.my = y, v.mw = tw, v.mh = h;
  show(v.temp, right >= x + lh(Font::ICON_SMALL));   // never over the icon: the keys matter more
  align(v.temp, LV_TEXT_ALIGN_RIGHT);

  const int iw = lh(Font::ICON_SMALL) + ui::px(4), nw = std::max(0, right - x - iw - ui::px(4));
  const Font nf = large_ ? Font::TITLE : Font::BODY_LARGE;
  ui::set_font(v.name, nf);
  const bool two = lh(nf) + lh(Font::BODY) <= h;
  const int ny = two ? y + (h - lh(nf) - lh(Font::BODY)) / 2 : y + (h - lh(nf)) / 2;
  place(v.icon, x, ny + (lh(nf) - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));
  place(v.name, x + iw, ny, nw, lh(nf));
  show(v.name, nw >= ui::mm(6));   // no room for a word: the icon says which body it is
  place(v.sub, x + iw, ny + lh(nf), nw, lh(Font::BODY));
  show(v.sub, two);
  v.nx = x, v.ny = y, v.nw = std::max(iw, right - x - ui::px(4)), v.nh = h;
}

// ---------------------------------------------------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------------------------------------------------

void PoolPage::on_state(JsonObjectConst data) {
  model_.read(data);
  settle();
  paint();
}

// Once a second on the glass: send a setpoint whose taps have settled, give up on what Home Assistant never confirmed.
void PoolPage::on_tick(uint32_t) {
  ++ticks_;
  const uint32_t t = now();
  for (int b = 0; b < 2; ++b) {
    BodyView &v = view(b);
    if (v.p_set.dirty && t >= v.p_set.sent + SETTLE_S) send_set(b);
    for (Pending *p : {&v.p_power, &v.p_set, &v.p_source})
      if (p->active && !p->dirty && t >= p->until) fail(*p);
  }
  for (Pending &p : p_feature_)
    if (p.active && t >= p.until) fail(p);
  paint();
}

void PoolPage::on_theme() { paint(); }

void PoolPage::paint() {
  const bool message = !model_.chosen_any() || model_.too_large;
  show(title_, message);
  show(line_, message);
  show(root_, !message);
  if (message) {
    const bool choose = !model_.chosen_any();
    ui::set_text(title_, plugin_->text(choose ? "choose" : "too_large"));
    ui::set_text(line_, plugin_->text(choose ? "choose_hint" : "too_large_hint"));
    ui::set_color(title_, theme::INK);
    ui::set_color(line_, theme::MUTED);
    return;
  }
  paint_status();
  if (divider_) ui::set_fill(divider_, Tone::NORMAL, theme::LINE);
  if (pool_.shown) paint_body(pool_, model_.pool, "pool");
  if (spa_.shown) paint_body(spa_, model_.spa, "spa");
  if (card_body_ < 0)   // the card has no feature keys
    for (int i = 0; i < 4; ++i) paint_feature(i);
}

void PoolPage::paint_status() {
  // A warning on the right: freeze protection first, then anything chosen that Home Assistant can't reach.
  const auto down = [](Avail a) { return a == Avail::UNAVAILABLE; };
  const Body &p = model_.pool, &s = model_.spa;
  bool offline = down(p.avail) || down(p.power) || down(s.avail) || down(s.power);
  for (const auto &f : model_.feature) offline = offline || down(f.avail);
  const bool freeze = model_.freeze.avail == Avail::OK && model_.freeze.on;
  const bool failed = failed_until_ && now() < failed_until_;   // a command just went unanswered: say so first
  const bool warn = failed || freeze || offline;

  // The readings, in the order of Reading 1 to 4, each its own label ("Salt 3350 ppm": the person's label or the
  // entity's name, then the value in its unit), spread from the left edge to the right one with even gaps between.
  // The left half only while a warning stands on the right. The card is one body: the readings stay on the tile.
  const int iw = lh(Font::ICON_SMALL) + ui::px(4), left = iw + ui::px(2);
  const int right = warn ? status_w_ / 2 - ui::px(8) : status_w_;
  std::string text[READINGS];
  int width[READINGS] = {}, n = 0, total = 0;
  for (int i = 0; i < READINGS; ++i) {
    const Reading &r = model_.reading[i];
    if (card_body_ >= 0 || r.avail == Avail::MISSING) continue;
    const char *label = *model_.ids.label[i] ? model_.ids.label[i] : r.name;
    // A label that already says the unit ("pH") takes it off the value: "pH 7.4", not "pH 7.4 pH".
    const char *unit = strcasecmp(label, r.unit) ? r.unit : "";
    const std::string value = r.avail == Avail::OK ? reading_value(r.value, unit) : std::string("--");
    text[i] = *label ? tessera::fill(tessera::fill(plugin_->text("reading"), "l", label).c_str(), "t", value) : value;
    width[i] = ui::text_width(text[i], Font::BODY) + ui::px(2);
    total += width[i];
    ++n;
  }
  show(air_icon_, n > 0);
  ui::set_color(air_icon_, theme::MUTED);
  const int gap = n > 1 ? std::max(ui::px(12), (right - left - total) / (n - 1)) : 0;
  int x = left;
  for (int i = 0; i < READINGS; ++i) {
    lv_obj_t *o = reading_[i];
    const bool fits = !text[i].empty() && x + width[i] <= right;   // past the edge: left out, never cut
    show(o, fits);
    if (!fits) continue;
    ui::set_text(o, text[i]);
    ui::set_color(o, theme::MUTED);
    move(o, x, (status_h_ - lh(Font::BODY)) / 2, width[i], lh(Font::BODY));
    x += width[i] + gap;
  }

  show(warn_, warn);
  show(warn_icon_, warn);
  if (!warn) return;
  ui::set_text(warn_icon_, ui::icon(!failed && freeze ? ICON_SNOWFLAKE : ICON_ALERT));
  ui::set_text(warn_, plugin_->text(failed ? "no_response" : freeze ? "freeze_on" : "offline"));
  ui::set_tone(warn_, Tone::ALERT, theme::MUTED);
  ui::set_tone(warn_icon_, Tone::ALERT, theme::MUTED);
}

void PoolPage::paint_body(BodyView &v, const Body &b, const char *name_key) {
  // The owner's name for the body, cut with dots where it is too long for its place; "Pool" / "Spa" without one.
  ui::set_text(v.name, *b.name ? std::string(b.name) : std::string(plugin_->text(name_key)));
  ui::set_color(v.name, theme::INK);
  const bool ok = b.avail == Avail::OK;
  // The body's own icon: a panel has its own heating light ("Heating" and a red flame). A row has no room for the
  // word, so its icon turns into the red flame while it heats.
  const bool row_heat = !v.tall && ok && b.heating;
  ui::set_text(v.icon, ui::icon(row_heat ? ICON_FIRE : v.glyph));
  ui::set_tone(v.icon, row_heat ? Tone::ALERT : Tone::NORMAL, theme::INK);
  const bool heater = v.heater && b.avail != Avail::MISSING;
  const float shown_set = v.dragging ? v.drag : v.p_set.active ? v.p_set.set : b.set;
  const std::string set = ok ? degrees(shown_set) : std::string("--");

  // Heating: the flame and the word in ALERT red where the panel has room for them, nothing at all otherwise.
  const bool heating = ok && b.heating;
  show(v.heat_icon, v.heat_ok && heating);
  show(v.heat, v.heat_ok && heating);
  if (v.heat_ok) {
    ui::set_tone(v.heat_icon, Tone::ALERT, theme::MUTED);
    ui::set_tone(v.heat, Tone::ALERT, theme::MUTED);
  }

  // The water: large while the body runs, muted (the last reading) while it is off.
  ui::set_text(v.temp, ok ? degrees(b.temp) : std::string("--"));
  ui::set_color(v.temp, ok && b.on ? theme::INK : theme::MUTED);

  // The line under it. On the tile's panel the setpoint ("Set 90°": the dial only shows it); elsewhere unavailable,
  // heating (where "Heating" has no place of its own), running, or off with the last reading.
  if (!ok) {
    ui::set_text(v.sub, plugin_->text("unavailable"));
    ui::set_tone(v.sub, Tone::ALERT, theme::MUTED);
  } else if (!v.heater) {
    ui::set_text(v.sub, plugin_->text("no_heater"));
    ui::set_tone(v.sub, Tone::NORMAL, theme::MUTED);
  } else if (v.tall && !v.steps) {
    ui::set_text(v.sub, std::isfinite(shown_set) ? tessera::fill(plugin_->text("set"), "t", set) : std::string());
    ui::set_tone(v.sub, Tone::NORMAL, theme::MUTED);
  } else if (b.heating) {
    ui::set_text(v.sub, v.heat_ok || !v.tall ? std::string() : std::string(plugin_->text("heating")));
    ui::set_tone(v.sub, Tone::ALERT, theme::MUTED);
  } else if (b.on) {
    // A row has room for a short word only: the on/off key already says it runs.
    ui::set_text(v.sub, v.tall ? std::string(plugin_->text("running")) : std::string());
    ui::set_tone(v.sub, Tone::GOOD, theme::MUTED);
  } else {
    ui::set_text(v.sub, v.tall ? std::string(plugin_->text("last")) : std::string());
    ui::set_tone(v.sub, Tone::NORMAL, theme::MUTED);
  }

  // A heat source asked for on a form without its key: the line under the name says which, until it is there.
  if (v.p_source.active && !(v.tall && v.source.w)) {
    const bool off = !strcmp(v.p_source.mode, "off");
    ui::set_text(v.sub, off ? std::string(plugin_->text("heat_off"))
                            : tessera::fill(plugin_->text("source"), "m", v.p_source.mode));
    ui::set_tone(v.sub, Tone::NORMAL, theme::INK);
  }

  // On/off: hidden without a switch; dead while the switch is unavailable; what was asked for while it is on its way.
  show(v.power.bg, b.power != Avail::MISSING);
  const bool shown_on = v.p_power.active ? v.p_power.on : b.on;
  ui::set_text(v.power.text, plugin_->text(shown_on ? "on" : "off"));
  paint_key(v.power, b.power != Avail::OK ? KeyLook::DEAD
                     : v.p_power.active   ? KeyLook::PENDING
                     : b.on               ? KeyLook::ON
                                          : KeyLook::OFF);

  // The setpoint and the heat source: only with the heater's entity, and only where the panel has its keys.
  show(v.minus.bg, heater && v.steps);
  show(v.plus.bg, heater && v.steps);
  show(v.set, heater && v.steps);
  const KeyLook step = ok && std::isfinite(b.set) ? KeyLook::OFF : KeyLook::DEAD;
  paint_key(v.minus, step);
  paint_key(v.plus, step);
  ui::set_text(v.set, v.tall ? tessera::fill(plugin_->text("set"), "t", set) : set);
  // A setpoint on its way (or under a finger) is in the accent's ink colour until Home Assistant reports it.
  ui::set_color(v.set, !ok ? theme::MUTED : v.dragging || v.p_set.active ? theme::ACCENT_ICON : theme::INK);
  if (v.tall && v.steps && v.source.w) {
    show(v.source.bg, heater);
    const char *mode = v.p_source.active ? v.p_source.mode : b.mode;
    const bool off = !*mode || !strcmp(mode, "off");
    ui::set_text(v.source.text, off ? std::string(plugin_->text("heat_off")) : std::string(mode));
    paint_key(v.source, !ok ? KeyLook::DEAD : v.p_source.active ? KeyLook::PENDING : KeyLook::OFF);
  }
  paint_dial(v, b);
}

// The dial: the track, filled from the ring's start to the setpoint (the accent while the body runs, muted while it is
// off, pale blue while a new setpoint is on its way), the knob at the setpoint, and the water's temperature: a bar
// across the ring with small lines leading up to it.
void PoolPage::paint_dial(BodyView &v, const Body &b) {
  float lo = 0, hi = 0;
  const bool ok = b.avail == Avail::OK && dial_range(b, lo, hi);
  show(v.ring, v.dial && b.avail != Avail::MISSING);
  if (!v.dial || !v.ring) {
    show(v.scale, false);
    show(v.mark, false);
    return;
  }
  style_color(v.ring, LV_STYLE_ARC_COLOR, ui::color(theme::TRACK), LV_PART_MAIN);
  // The setpoint: where a finger drags it, what was asked for, or what Home Assistant says.
  const float set = v.dragging ? v.drag : v.p_set.active ? v.p_set.set : b.set;
  const bool has_set = ok && std::isfinite(set);
  const theme::Role fill = v.dragging || v.p_set.active ? theme::ACCENT_TINT : b.on ? theme::ACCENT : theme::MUTED;
  style_color(v.ring, LV_STYLE_ARC_COLOR, ui::color(fill), LV_PART_INDICATOR);
  style_num(v.ring, LV_STYLE_ARC_OPA, has_set ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
  // The ring is filled by its value, in whole degrees, over the dial's range: the card's finger moves the same value.
  if (ok) {
    const int vlo = static_cast<int>(std::lround(lo)), vhi = static_cast<int>(std::lround(hi));
    if (lv_arc_get_min_value(v.ring) != vlo || lv_arc_get_max_value(v.ring) != vhi) lv_arc_set_range(v.ring, vlo, vhi);
    const int value = has_set ? std::clamp(static_cast<int>(std::lround(set)), vlo, vhi) : vlo;
    if (!v.dragging && lv_arc_get_value(v.ring) != value) lv_arc_set_value(v.ring, value);
  }
  const int at = has_set ? dial_angle(set, lo, hi) : DIAL_FROM;

  show(v.knob, has_set);
  if (has_set) {
    place_mark(v.knob, v, at, v.knob_d);
    ui::set_fill(v.knob, Tone::NORMAL, theme::KNOB);
    style_num(v.knob, LV_STYLE_BORDER_WIDTH, std::max(1, ui::px(2)), 0);
    style_color(v.knob, LV_STYLE_BORDER_COLOR, ui::color(fill), 0);
  }
  const bool has_temp = ok && std::isfinite(b.temp);
  show(v.mark, has_temp);
  if (has_temp) {
    const int a = dial_angle(b.temp, lo, hi);
    if (a != v.mark_at) {
      v.mark_at = a;
      lv_arc_set_bg_angles(v.mark, (a - v.mark_half + 360) % 360, (a + v.mark_half) % 360);
    }
    style_color(v.mark, LV_STYLE_ARC_COLOR, ui::color(theme::INK), LV_PART_MAIN);   // ink on the accent and the muted fill
  }
  paint_scale(v, has_temp ? b.temp : NAN, lo, hi);
}

// The small lines inside the ring: one every 2 degrees (1 on a short range, °C), from the ring's start up to a degree
// short of the water, so the bar ends them. The scale is set again only when that count changes.
void PoolPage::paint_scale(BodyView &v, float temp, float lo, float hi) {
  if (!v.scale) return;
  const float step = hi - lo > 40 ? 2 : 1;
  const int n = std::isfinite(temp) && temp - 1 > lo ? static_cast<int>(std::floor((temp - 1 - lo) / step)) + 1 : 0;
  show(v.scale, n >= 2);
  if (n < 2) return;
  for (lv_part_t part : {LV_PART_ITEMS, LV_PART_INDICATOR})
    style_color(v.scale, LV_STYLE_LINE_COLOR, ui::color(theme::MUTED), part);
  const int span = static_cast<int>(std::lround((n - 1) * step / (hi - lo) * DIAL_SPAN));
  if (n == v.scale_n && span == v.scale_span) return;
  v.scale_n = n, v.scale_span = span;
  lv_scale_set_total_tick_count(v.scale, n);
  lv_scale_set_range(v.scale, 0, n - 1);
  lv_scale_set_angle_range(v.scale, span);
}

// A feature key's icon, by what the feature is called. IntelliCenter names its circuits freely, so this goes by words in
// the name and the id ("Blower", switch.spa_jets): the first that fits, else the power symbol. An icon outside Tessera's
// fixed set draws only on a screen that took it as one of its own (Screen settings, Icons): the font is asked, and the
// fixed set's fallback stands in elsewhere, as for the hot tub.
static bool has_word(const char *text, const char *word) {
  const size_t n = strlen(word);
  for (const char *p = text; *p; ++p) {
    if (p != text && std::isalpha(static_cast<unsigned char>(p[-1]))) continue;   // a word's start only: not "chair"
    if (!strncasecmp(p, word, n)) return true;
  }
  return false;
}
static uint32_t feature_icon(const Feature &f, const char *id) {
  const auto is = [&](std::initializer_list<const char *> words) {
    for (const char *w : words)
      if (has_word(f.name, w) || has_word(id, w)) return true;
    return false;
  };
  const auto own = [](uint32_t wanted, uint32_t fallback) {
    return ui::covers(ui::icon(wanted), Font::ICON_SMALL) ? wanted : fallback;
  };
  if (is({"clean"})) return ICON_CLEANER;
  if (f.light || is({"light", "lamp"})) return is({"group", "show", "all"}) ? ICON_LIGHT_GROUP : ICON_LIGHT;
  if (is({"blower", "air"})) return ICON_FAN;
  if (is({"waterfall", "spillway", "sheer", "cascade"})) return own(ICON_WATERFALL, ICON_WATER);
  if (is({"fountain", "laminar", "deck"})) return own(ICON_FOUNTAIN, ICON_WATER);
  if (is({"jet", "bubbler", "bubble", "water"})) return ICON_WATER;
  if (is({"pump"})) return own(ICON_WATER_PUMP, ICON_POWER);
  if (is({"sprinkler", "mister", "mist"})) return ICON_SPRINKLER;
  return ICON_POWER;
}

void PoolPage::paint_feature(int i) {
  Key &k = feature_[i];
  const Feature &f = model_.feature[i];
  show(k.bg, f.avail != Avail::MISSING);
  if (f.avail == Avail::MISSING) return;
  const char *id = model_.ids.feature[i];
  ui::set_text(k.icon, ui::icon(feature_icon(f, id)));
  ui::set_text(k.text, *f.name ? std::string(f.name) : std::string(id));
  const Pending &p = p_feature_[i];
  paint_key(k, f.avail != Avail::OK ? KeyLook::DEAD : p.active ? KeyLook::PENDING : f.on ? KeyLook::ON : KeyLook::OFF);
}

}  // namespace esphome::pentair_pool

// ---------------------------------------------------------------------------------------------------------------------
// Taps and commands
// ---------------------------------------------------------------------------------------------------------------------

namespace esphome::pentair_pool {

// The screen's clock, or the seconds this page has been on the glass while that is not set.
uint32_t PoolPage::now() const {
  const uint32_t e = tessera::epoch();
  return e ? e : ticks_;
}

void PoolPage::fail(Pending &p) {
  p.active = p.dirty = false;
  failed_until_ = now() + FAILED_S;
  ESP_LOGW(TAG, "Home Assistant did not confirm a command in %u s", (unsigned) WAIT_S);
}

// One tap does one thing: the key under the finger. A tap beside every key does nothing (there is no card to open).
void PoolPage::on_tap() {
  const tessera::Point at = tessera::tap_point();
  // Every tap the page gets, and what it hit: the screen's log then tells a tap that never came from one that missed.
  ESP_LOGI(TAG, "tap at %d,%d", at.x, at.y);
  if (!model_.chosen_any() || model_.too_large || at.x < 0) return;
  for (int i = 0; i < 4; ++i)
    if (hit(feature_[i], at.x, at.y)) {
      ESP_LOGI(TAG, "tap: feature %d", i + 1);
      return tap_feature(i);
    }
  for (int b = 0; b < 2; ++b) {
    BodyView &v = view(b);
    if (!v.shown) continue;
    const char *body = b ? "spa" : "pool";
    if (hit(v.power, at.x, at.y)) {
      ESP_LOGI(TAG, "tap: %s on/off", body);
      return tap_power(b);
    }
    if (hit(v.minus, at.x, at.y) || hit(v.plus, at.x, at.y)) {
      const int dir = hit(v.plus, at.x, at.y) ? +1 : -1;
      ESP_LOGI(TAG, "tap: %s %s", body, dir > 0 ? "+" : "-");
      return tap_step(b, dir);
    }
    // The tile's panel only shows: its name opens the card as its temperature does.
    if (card_body_ < 0 && v.tall && inside(at.x, at.y, v.nx, v.ny, v.nw, v.nh)) {
      ESP_LOGI(TAG, "tap: %s card", body);
      return open_body(b);
    }
    const bool source_key = v.tall && v.source.w;
    if (hit(v.source, at.x, at.y) || (!source_key && inside(at.x, at.y, v.nx, v.ny, v.nw, v.nh))) {
      ESP_LOGI(TAG, "tap: %s heat source", body);
      return tap_source(b);
    }
    // On the tile, the temperature (and its dial) opens the body's card; on the card the dial takes its own finger.
    if (card_body_ < 0 && inside(at.x, at.y, v.mx, v.my, v.mw, v.mh)) {
      ESP_LOGI(TAG, "tap: %s card", body);
      return open_body(b);
    }
  }
  ESP_LOGI(TAG, "tap: no key there (pool dial %d at %d,%d r %d, spa dial %d at %d,%d r %d)", pool_.dial, pool_.cx, pool_.cy,
           pool_.radius, spa_.dial, spa_.cx, spa_.cy, spa_.radius);
}

void PoolPage::tap_power(int b) {
  const Body &m = model_body(b);
  BodyView &v = view(b);
  if (m.power != Avail::OK) {
    ESP_LOGI(TAG, "tap: the on/off switch is not available");
    return;
  }
  Pending &p = v.p_power;
  // Ask for the opposite of what the key shows: a second tap while it waits takes the first back.
  p.on = !(p.active ? p.on : m.on);
  const char *id = b ? model_.ids.spa_switch : model_.ids.pool_switch;
  p.active = true;
  p.until = now() + WAIT_S;
  if (!tessera::action(p.on ? "switch.turn_on" : "switch.turn_off", id)) fail(p);
  paint();
}

void PoolPage::tap_step(int b, int dir) {
  if (!view(b).heater) return;   // a temperature sensor: never a water_heater action toward it
  const Body &m = model_body(b);
  const Pending &p = view(b).p_set;
  if (m.avail != Avail::OK || !std::isfinite(m.set)) {
    ESP_LOGI(TAG, "tap: the heater is not available or has no set temperature");
    return;
  }
  want_set(b, (p.active ? p.set : m.set) + dir);
}

// The body's card, for the entities of this tile: the dial a finger drags, and the body's keys.
void PoolPage::open_body(int b) {
  plugin_->card_ids = model_.ids;
  plugin_->card_body = b;
  const Body &m = model_body(b);
  tessera::open_card(plugin_->plugin_id(), "body", b ? model_.ids.spa_body : model_.ids.pool_body, tile_,
                     *m.name ? m.name : plugin_->text(b ? "spa" : "pool"));
}

// The card's dial under a finger: while it moves, the knob and "Set" follow it (nothing is sent); when it lets go, the
// setpoint goes to Home Assistant as a tap on + or - does.
void PoolPage::ring_event(lv_event_t *e) {
  auto *self = static_cast<PoolPage *>(lv_event_get_user_data(e));
  auto *ring = static_cast<lv_obj_t *>(lv_event_get_target(e));
  const int b = ring == self->spa_.ring ? 1 : 0;
  BodyView &v = self->view(b);
  const int value = lv_arc_get_value(ring);
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
    v.dragging = true;
    v.drag = value;
  } else {
    if (!v.dragging) return;
    v.dragging = false;
    ESP_LOGI(TAG, "drag: %s to %d", b ? "spa" : "pool", value);
    self->want_set(b, static_cast<float>(value));
  }
  self->paint();
}

// Ask Home Assistant for a setpoint, within the heater's limits. The first change goes at once; changes after it within
// SETTLE_S wait for on_tick, which sends the last of them.
void PoolPage::want_set(int b, float want) {
  const Body &m = model_body(b);
  Pending &p = view(b).p_set;
  if (std::isfinite(m.min)) want = std::max(want, m.min);
  if (std::isfinite(m.max)) want = std::min(want, m.max);
  const float shown = p.active ? p.set : m.set;
  if (std::fabs(want - shown) < 0.5f) {   // at a limit, or where it already is: nothing to ask for
    ESP_LOGI(TAG, "tap: already at %.0f", want);
    return;
  }
  p.set = want;
  p.active = true;
  p.until = now() + WAIT_S;
  if (now() >= p.sent + SETTLE_S || !p.sent) send_set(b);
  else p.dirty = true;
  paint();
}

void PoolPage::send_set(int b) {
  BodyView &v = view(b);
  if (!v.heater) return;
  Pending &p = v.p_set;
  p.dirty = false;
  p.sent = now();
  p.until = p.sent + WAIT_S;
  JsonDocument d;
  d["temperature"] = p.set;
  if (!tessera::action("water_heater.set_temperature", b ? model_.ids.spa_body : model_.ids.pool_body, d)) fail(p);
}

void PoolPage::tap_source(int b) {
  const Body &m = model_body(b);
  BodyView &v = view(b);
  if (!v.heater) {
    ESP_LOGI(TAG, "tap: no heater, no heat source");
    return;
  }
  if (m.avail != Avail::OK || !m.mode_count) {
    ESP_LOGI(TAG, "tap: the heater is not available or has no heat sources");
    return;
  }
  Pending &p = v.p_source;
  // The next of the body's heat sources, after the one the key shows.
  const char *shown = p.active ? p.mode : m.mode;
  int next = 0;
  for (int i = 0; i < m.mode_count; ++i)
    if (!strcmp(m.modes[i], shown)) next = (i + 1) % m.mode_count;
  snprintf(p.mode, sizeof(p.mode), "%s", m.modes[next]);
  p.active = true;
  p.until = now() + WAIT_S;
  JsonDocument d;
  d["operation_mode"] = p.mode;
  if (!tessera::action("water_heater.set_operation_mode", b ? model_.ids.spa_body : model_.ids.pool_body, d)) fail(p);
  paint();
}

void PoolPage::tap_feature(int i) {
  const Feature &f = model_.feature[i];
  if (f.avail != Avail::OK) {
    ESP_LOGI(TAG, "tap: the feature is not available");
    return;
  }
  Pending &p = p_feature_[i];
  p.on = !(p.active ? p.on : f.on);
  p.active = true;
  p.until = now() + WAIT_S;
  const char *service = f.light ? (p.on ? "light.turn_on" : "light.turn_off") : (p.on ? "switch.turn_on" : "switch.turn_off");
  if (!tessera::action(service, model_.ids.feature[i])) fail(p);
  paint();
}

// Home Assistant reported: a command whose result is there is done.
void PoolPage::settle() {
  for (int b = 0; b < 2; ++b) {
    const Body &m = model_body(b);
    BodyView &v = view(b);
    if (v.p_power.active && m.power == Avail::OK && m.on == v.p_power.on) v.p_power.active = false;
    if (v.p_set.active && !v.p_set.dirty && m.avail == Avail::OK && std::fabs(m.set - v.p_set.set) < 0.5f)
      v.p_set.active = false;
    if (v.p_source.active && m.avail == Avail::OK && !strcmp(m.mode, v.p_source.mode)) v.p_source.active = false;
  }
  for (int i = 0; i < 4; ++i)
    if (p_feature_[i].active && model_.feature[i].avail == Avail::OK && model_.feature[i].on == p_feature_[i].on)
      p_feature_[i].active = false;
}

}  // namespace esphome::pentair_pool
