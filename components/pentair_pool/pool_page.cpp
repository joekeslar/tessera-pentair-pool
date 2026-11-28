#include "pool_page.h"
#include "esphome/core/log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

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

static std::string degrees(float v) {
  if (!std::isfinite(v)) return "--";   // the digits font has "-", not a dash
  char t[16];
  snprintf(t, sizeof(t), "%.0f°", v);
  return t;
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

// A round mark on the ring (the dot, the knob), centred on its angle.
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
  large_ = ui::large();
  gap_ = ui::px(large_ ? 12 : 6);
  key_font_ = large_ ? Font::BODY_LARGE : Font::BODY;
  key_h_ = std::max(ui::mm(large_ ? 9 : 7), lh(key_font_) + ui::px(large_ ? 16 : 8));

  // The message stands alone in the middle of the page; root_ holds the rest.
  title_ = ui::label(c.parent, Font::HEADLINE, theme::INK);
  line_ = ui::label(c.parent, Font::BODY, theme::MUTED);
  align(title_, LV_TEXT_ALIGN_CENTER);
  align(line_, LV_TEXT_ALIGN_CENTER);
  const int top = (c.height - lh(Font::HEADLINE) - lh(Font::BODY)) / 2;
  place(title_, 0, top, c.width, lh(Font::HEADLINE));
  place(line_, 0, top + lh(Font::HEADLINE), c.width, lh(Font::BODY));

  root_ = lv_obj_create(c.parent);
  lv_obj_remove_style_all(root_);
  lv_obj_clear_flag(root_, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
  place(root_, 0, 0, c.width, c.height);

  air_icon_ = ui::label(root_, Font::ICON_SMALL, theme::MUTED);
  air_ = ui::label(root_, Font::BODY, theme::MUTED);
  warn_icon_ = ui::label(root_, Font::ICON_SMALL, theme::MUTED);
  warn_ = ui::label(root_, Font::BODY, theme::MUTED);
  align(warn_, LV_TEXT_ALIGN_RIGHT);
  ui::set_text(air_icon_, ui::icon(ICON_THERMOMETER));

  make_body(pool_, ICON_POOL);
  make_body(spa_, ICON_SPA);
  for (int i = 0; i < 4; ++i) feature_[i] = make_key(root_, true, true, key_font_);

  layout(c.width, c.height);
  paint();
}

void PoolPage::make_body(BodyView &v, uint32_t icon) {
  v.glyph = icon;
  // The dial first, so the temperature draws over it. Its parts take no taps: on_tap finds the ring by where it is.
#if LV_USE_ARC
  v.ring = lv_arc_create(root_);
  lv_obj_remove_style_all(v.ring);
  lv_obj_clear_flag(v.ring, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_arc_opa(v.ring, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(v.ring, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(v.ring, true, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(v.ring, true, LV_PART_INDICATOR);
  lv_arc_set_bg_angles(v.ring, DIAL_FROM, (DIAL_FROM + DIAL_SPAN) % 360);
  v.dot = ui::block(root_, theme::INK);
  v.knob = ui::block(root_, theme::KNOB);
  for (lv_obj_t *o : {v.dot, v.knob}) {
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
  }
  for (lv_obj_t *o : {v.ring, v.dot, v.knob}) show(o, false);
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
}

// A body nobody chose: none of its parts is placed, so none may show.
static void hide_body(BodyView &v) {
  for (lv_obj_t *o : {v.icon, v.name, v.temp, v.sub, v.set, v.power.bg, v.minus.bg, v.plus.bg, v.source.bg, v.ring,
                      v.dot, v.knob})
    show(o, false);
  v.dial = v.ring_taps = false;
}

void PoolPage::layout(int w, int h) {
  const auto &ids = model_.ids;
  pool_.shown = *ids.pool_body || *ids.pool_switch;
  spa_.shown = *ids.spa_body || *ids.spa_switch;
  int features = 0;
  for (const auto &f : ids.feature) features += *f ? 1 : 0;
  for (int i = 0; i < 4; ++i) show(feature_[i].bg, *ids.feature[i]);
  if (!pool_.shown) hide_body(pool_);
  if (!spa_.shown) hide_body(spa_);

  // The status strip.
  const int sh = std::max(lh(Font::BODY), lh(Font::ICON_SMALL));
  const int iw = lh(Font::ICON_SMALL) + ui::px(4);
  place(air_icon_, 0, (sh - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));
  place(air_, iw + ui::px(2), (sh - lh(Font::BODY)) / 2, w / 2 - iw, lh(Font::BODY));
  place(warn_, w / 2, (sh - lh(Font::BODY)) / 2, w / 2 - iw - ui::px(2), lh(Font::BODY));
  place(warn_icon_, w - iw, (sh - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));

  // The feature keys, as wide as the page allows, in the order of the options.
  int bottom = h;
  if (features) {
    bottom = h - key_h_ - gap_;
    const int kw = (w - gap_ * (features - 1)) / features;
    for (int i = 0, n = 0; i < 4; ++i) {
      if (!*ids.feature[i]) continue;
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
    // A hairline between the two panels.
    lv_obj_t *divider = ui::block(root_, theme::LINE);
    place(divider, half_w + gap_, top, std::max(1, ui::px(1)), area_h);
    place_tall(*views[0], 0, top, half_w, area_h);
    place_tall(*views[1], half_w + 2 * gap_, top, w - half_w - 2 * gap_, area_h);
  } else if (half_h >= tall_h && w >= tall_w) {
    lv_obj_t *divider = ui::block(root_, theme::LINE);
    place(divider, 0, top + half_h + gap_ / 2, w, std::max(1, ui::px(1)));
    place_tall(*views[0], 0, top, w, half_h);
    place_tall(*views[1], 0, top + half_h + gap_, w, area_h - half_h - gap_);
  } else {
    place_row(*views[0], 0, top, w, half_h);
    place_row(*views[1], 0, top + half_h + gap_, w, area_h - half_h - gap_);
  }
}

// The panel: name and on/off key on top, the water's temperature large, the setpoint and heat source at the bottom.
void PoolPage::place_tall(BodyView &v, int x, int y, int w, int h) {
  v.tall = true;
  const int iw = lh(Font::ICON_SMALL) + ui::px(6), pw = std::max(ui::mm(16), w / 4);
  place(v.icon, x, y + (key_h_ - lh(Font::ICON_SMALL)) / 2, iw, lh(Font::ICON_SMALL));
  place(v.name, x + iw, y + (key_h_ - lh(Font::TITLE)) / 2, w - iw - pw - gap_, lh(Font::TITLE));
  v.nx = x, v.ny = y, v.nw = w - pw - gap_, v.nh = key_h_;
  place_key(v.power, x + w - pw, y, pw, key_h_, key_font_);

  // The temperature and its line in the middle of the room between the top row and the keys: inside the dial where
  // there is room for one.
  const int room = h - 2 * key_h_ - 2 * gap_;
  place_dial(v, x, y + key_h_ + gap_, w, room);
  if (!v.dial) {
    const Font big = lh(Font::DIGITS) + lh(Font::BODY) <= room ? Font::DIGITS : Font::VALUE;
    ui::set_font(v.temp, big);
    const int ty = y + key_h_ + gap_ + std::max(0, (room - lh(big) - lh(Font::BODY)) / 2);
    place(v.temp, x, ty, w, lh(big));
    place(v.sub, x, ty + lh(big), w, lh(Font::BODY));
    // Without room for the line, the flame icon and the On key still say how the body is.
    show(v.sub, room >= lh(big) + lh(Font::BODY));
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

// The dial in the room (x, y, w, h) of a panel, as large as the room allows, with the temperature and its line inside.
// No dial where the temperature would not fit inside the ring: the panel then shows the temperature alone.
void PoolPage::place_dial(BodyView &v, int x, int y, int w, int h) {
  v.dial = v.ring_taps = false;
  const int d = std::min(w, h);
  const int stroke = std::clamp(d * 8 / 100, std::max(4, ui::px(6)), ui::px(22));
  const int knob = stroke + ui::px(large_ ? 10 : 6);
  const int inner = d - 2 * std::max(stroke, knob);
  auto fits = [&](Font f) {
    return ui::text_width("100°", f) <= inner * 78 / 100 && lh(f) + lh(Font::BODY) <= inner * 70 / 100;
  };
  const Font big = fits(Font::DIGITS) ? Font::DIGITS : Font::VALUE;
  if (!v.ring || !fits(big)) {
    for (lv_obj_t *o : {v.ring, v.dot, v.knob}) show(o, false);
    return;
  }
  v.dial = true;
  v.ring_taps = d >= ui::mm(30);   // smaller, a finger can't tell one degree from five: − and + set it
  v.cx = x + w / 2, v.cy = y + h / 2;
  v.stroke = stroke;
  v.radius = d / 2 - std::max(stroke, knob) / 2;
  const int size = 2 * v.radius + stroke;   // LVGL draws the stroke inside the object's edge
  place(v.ring, v.cx - size / 2, v.cy - size / 2, size, size);
  lv_obj_set_style_arc_width(v.ring, stroke, LV_PART_MAIN);
  lv_obj_set_style_arc_width(v.ring, stroke, LV_PART_INDICATOR);
  v.knob_d = knob;
  v.dot_d = std::max(ui::px(4), stroke / 2);

  ui::set_font(v.temp, big);
  align(v.temp, LV_TEXT_ALIGN_CENTER);
  align(v.sub, LV_TEXT_ALIGN_CENTER);
  // The words as wide as fits() allowed, so the corners of their boxes stay clear of the ring and its marks.
  const int tw = inner * 80 / 100, ty = v.cy - (lh(big) + lh(Font::BODY)) / 2;
  place(v.temp, v.cx - tw / 2, ty, tw, lh(big));
  place(v.sub, v.cx - tw / 2, ty + lh(big), tw, lh(Font::BODY));
  show(v.sub, true);
}

// One row: icon and name with the state under it, the temperature, then [-] Set [+] and the on/off key at the right.
// The heat source has no room here: a tap on the icon or name steps through it, and the line under the name says it.
void PoolPage::place_row(BodyView &v, int x, int y, int w, int h) {
  v.tall = false;
  v.dial = v.ring_taps = false;
  for (lv_obj_t *o : {v.ring, v.dot, v.knob}) show(o, false);
  show(v.source.bg, false);
  const int kh = std::min(key_h_, h), ky = y + (h - kh) / 2;
  const int pw = std::max({ui::mm(large_ ? 12 : 8), ui::text_width(plugin_->text("off"), key_font_) + ui::px(12),
                           ui::text_width(plugin_->text("on"), key_font_) + ui::px(12)});
  const int set_w = ui::text_width("100°", key_font_) + ui::px(8);
  int right = x + w - pw;
  place_key(v.power, right, ky, pw, kh, key_font_);
  const int sk = std::min(kh, ui::mm(large_ ? 8 : 7));   // -/+ as narrow as a finger allows
  right -= gap_ + sk;
  place_key(v.plus, right, ky, sk, kh, key_font_);
  right -= set_w;
  place(v.set, right, ky + (kh - lh(key_font_)) / 2, set_w, lh(key_font_));
  right -= sk;
  place_key(v.minus, right, ky, sk, kh, key_font_);

  const Font big = lh(Font::VALUE) <= h ? Font::VALUE : Font::HEADLINE;
  ui::set_font(v.temp, big);
  const int tw = ui::text_width("100°", big) + ui::px(4);
  right -= gap_ + tw;
  place(v.temp, std::max(right, x), y + (h - lh(big)) / 2, tw, lh(big));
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
  if (pool_.shown) paint_body(pool_, model_.pool, "pool");
  if (spa_.shown) paint_body(spa_, model_.spa, "spa");
  for (int i = 0; i < 4; ++i) paint_feature(i);
}

void PoolPage::paint_status() {
  const Reading &air = model_.air;
  show(air_icon_, air.avail != Avail::MISSING);
  show(air_, air.avail != Avail::MISSING);
  ui::set_color(air_icon_, theme::MUTED);
  ui::set_color(air_, theme::MUTED);
  ui::set_text(air_, tessera::fill(plugin_->text("air"), "t",
                                   air.avail == Avail::OK ? degrees(air.value) : std::string("--")));

  // A warning on the right: freeze protection first, then anything chosen that Home Assistant can't reach.
  const auto down = [](Avail a) { return a == Avail::UNAVAILABLE; };
  const Body &p = model_.pool, &s = model_.spa;
  bool offline = down(p.avail) || down(p.power) || down(s.avail) || down(s.power);
  for (const auto &f : model_.feature) offline = offline || down(f.avail);
  const bool freeze = model_.freeze.avail == Avail::OK && model_.freeze.on;
  const bool failed = failed_until_ && now() < failed_until_;   // a command just went unanswered: say so first
  const bool warn = failed || freeze || offline;
  show(warn_, warn);
  show(warn_icon_, warn);
  if (!warn) return;
  ui::set_text(warn_icon_, ui::icon(!failed && freeze ? ICON_SNOWFLAKE : ICON_ALERT));
  ui::set_text(warn_, plugin_->text(failed ? "no_response" : freeze ? "freeze_on" : "offline"));
  ui::set_tone(warn_, Tone::ALERT, theme::MUTED);
  ui::set_tone(warn_icon_, Tone::ALERT, theme::MUTED);
}

void PoolPage::paint_body(BodyView &v, const Body &b, const char *name_key) {
  ui::set_text(v.name, plugin_->text(name_key));
  ui::set_color(v.name, theme::INK);
  // The body's icon is the heating light: a flame while a heater runs for it.
  ui::set_text(v.icon, ui::icon(b.heating ? ICON_FIRE : v.glyph));
  ui::set_color(v.icon, theme::INK);
  const bool ok = b.avail == Avail::OK;

  // The water: large while the body runs, muted (the last reading) while it is off.
  ui::set_text(v.temp, ok ? degrees(b.temp) : std::string("--"));
  ui::set_color(v.temp, ok && b.on ? theme::INK : theme::MUTED);

  // The line under it: unavailable, heating, running, or off with the last reading.
  if (!ok) {
    ui::set_text(v.sub, plugin_->text("unavailable"));
    ui::set_tone(v.sub, Tone::ALERT, theme::MUTED);
  } else if (b.heating) {
    ui::set_text(v.sub, plugin_->text("heating"));
    ui::set_tone(v.sub, Tone::NORMAL, theme::INK);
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

  // The setpoint and the heat source: only with the heater's entity.
  const bool heater = b.avail != Avail::MISSING;
  show(v.minus.bg, heater);
  show(v.plus.bg, heater);
  show(v.set, heater);
  const KeyLook step = ok && std::isfinite(b.set) ? KeyLook::OFF : KeyLook::DEAD;
  paint_key(v.minus, step);
  paint_key(v.plus, step);
  const std::string set = ok ? degrees(v.p_set.active ? v.p_set.set : b.set) : std::string("--");
  ui::set_text(v.set, v.tall ? tessera::fill(plugin_->text("set"), "t", set) : set);
  // A setpoint on its way is in the accent's ink colour until Home Assistant reports it.
  ui::set_color(v.set, !ok ? theme::MUTED : v.p_set.active ? theme::ACCENT_ICON : theme::INK);
  if (v.tall && v.source.w) {
    show(v.source.bg, heater);
    const char *mode = v.p_source.active ? v.p_source.mode : b.mode;
    const bool off = !*mode || !strcmp(mode, "off");
    ui::set_text(v.source.text, off ? std::string(plugin_->text("heat_off")) : std::string(mode));
    paint_key(v.source, !ok ? KeyLook::DEAD : v.p_source.active ? KeyLook::PENDING : KeyLook::OFF);
  }
  paint_dial(v, b);
}

// The dial: the track, filled from the ring's start to the setpoint (the accent while the body runs, muted while it is
// off, pale blue while a new setpoint is on its way), a dot at the water's temperature and the knob at the setpoint.
void PoolPage::paint_dial(BodyView &v, const Body &b) {
  float lo = 0, hi = 0;
  const bool ok = b.avail == Avail::OK && dial_range(b, lo, hi);
  show(v.ring, v.dial && b.avail != Avail::MISSING);
  if (!v.dial || !v.ring) return;
  lv_obj_set_style_arc_color(v.ring, ui::color(theme::TRACK), LV_PART_MAIN);
  const float set = v.p_set.active ? v.p_set.set : b.set;
  const bool has_set = ok && std::isfinite(set);
  const theme::Role fill = v.p_set.active ? theme::ACCENT_TINT : b.on ? theme::ACCENT : theme::MUTED;
  lv_obj_set_style_arc_color(v.ring, ui::color(fill), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(v.ring, has_set ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_INDICATOR);
  const int at = has_set ? dial_angle(set, lo, hi) : DIAL_FROM;
  lv_arc_set_angles(v.ring, DIAL_FROM, at > DIAL_FROM ? at % 360 : DIAL_FROM);

  show(v.knob, has_set);
  if (has_set) {
    place_mark(v.knob, v, at, v.knob_d);
    ui::set_fill(v.knob, Tone::NORMAL, theme::KNOB);
    lv_obj_set_style_border_width(v.knob, std::max(1, ui::px(2)), 0);
    lv_obj_set_style_border_color(v.knob, ui::color(fill), 0);
  }
  const bool has_temp = ok && std::isfinite(b.temp);
  show(v.dot, has_temp);
  if (has_temp) {
    place_mark(v.dot, v, dial_angle(b.temp, lo, hi), v.dot_d);
    ui::set_fill(v.dot, Tone::NORMAL, theme::INK);   // ink on the accent and on the muted fill alike
  }
}

void PoolPage::paint_feature(int i) {
  Key &k = feature_[i];
  const Feature &f = model_.feature[i];
  show(k.bg, f.avail != Avail::MISSING);
  if (f.avail == Avail::MISSING) return;
  const char *id = model_.ids.feature[i];
  const uint32_t icon = f.light ? ICON_LIGHT : strstr(id, "clean") ? ICON_CLEANER : ICON_POWER;
  ui::set_text(k.icon, ui::icon(icon));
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
  if (!model_.chosen_any() || model_.too_large) return;
  const tessera::Point at = tessera::tap_point();
  if (at.x < 0) return;
  for (int i = 0; i < 4; ++i)
    if (hit(feature_[i], at.x, at.y)) return tap_feature(i);
  for (int b = 0; b < 2; ++b) {
    BodyView &v = view(b);
    if (!v.shown) continue;
    if (hit(v.power, at.x, at.y)) return tap_power(b);
    if (hit(v.minus, at.x, at.y)) return tap_step(b, -1);
    if (hit(v.plus, at.x, at.y)) return tap_step(b, +1);
    if (hit(v.source, at.x, at.y)) return tap_source(b);
    if (tap_ring(b, at.x, at.y)) return;
    const bool source_key = v.tall && v.source.w;
    if (!source_key && inside(at.x, at.y, v.nx, v.ny, v.nw, v.nh)) return tap_source(b);
  }
}

void PoolPage::tap_power(int b) {
  const Body &m = model_body(b);
  BodyView &v = view(b);
  if (m.power != Avail::OK) return;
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
  const Body &m = model_body(b);
  const Pending &p = view(b).p_set;
  if (m.avail != Avail::OK || !std::isfinite(m.set)) return;
  want_set(b, (p.active ? p.set : m.set) + dir);
}

// A tap on the dial's ring: the setpoint where the finger is, in whole degrees. Only a tap on the stroke counts (as wide
// as a finger), and only within the ring's 270°; in its gap at the bottom a tap goes to the nearer end.
bool PoolPage::tap_ring(int b, int x, int y) {
  BodyView &v = view(b);
  const Body &m = model_body(b);
  float lo = 0, hi = 0;
  if (!v.dial || !v.ring_taps || m.avail != Avail::OK || !std::isfinite(m.set) || !dial_range(m, lo, hi)) return false;
  const float dx = x - v.cx, dy = y - v.cy;
  const float reach = std::max<float>(v.stroke, ui::mm(5));
  if (std::fabs(std::hypot(dx, dy) - v.radius) > reach) return false;
  float a = std::atan2(dy, dx) * 180 / 3.14159265f - DIAL_FROM;
  while (a < 0) a += 360;
  if (a > DIAL_SPAN) a = a > DIAL_SPAN + (360 - DIAL_SPAN) / 2 ? 0 : DIAL_SPAN;
  want_set(b, std::roundf(lo + (hi - lo) * a / DIAL_SPAN));
  return true;
}

// Ask Home Assistant for a setpoint, within the heater's limits. The first change goes at once; changes after it within
// SETTLE_S wait for on_tick, which sends the last of them.
void PoolPage::want_set(int b, float want) {
  const Body &m = model_body(b);
  Pending &p = view(b).p_set;
  if (std::isfinite(m.min)) want = std::max(want, m.min);
  if (std::isfinite(m.max)) want = std::min(want, m.max);
  const float shown = p.active ? p.set : m.set;
  if (std::fabs(want - shown) < 0.5f) return;   // at a limit, or where it already is: nothing to ask for
  p.set = want;
  p.active = true;
  p.until = now() + WAIT_S;
  if (now() >= p.sent + SETTLE_S || !p.sent) send_set(b);
  else p.dirty = true;
  paint();
}

void PoolPage::send_set(int b) {
  BodyView &v = view(b);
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
  if (m.avail != Avail::OK || !m.mode_count) return;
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
  if (f.avail != Avail::OK) return;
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
