# Enhancement 002 — IntelliCenter coverage

**Type:** Enhancement
**Status:** Complete
**Started:** 2026-12-05
**Completed:** 2026-12-05
**Release:** 0.3.0 (the tile's options change)

---

## What & Why

The plugin was shaped on the maker's own pool. Other IntelliCenter owners have pools without heaters, bodies with
their own names, pool and spa running at once, and other features. Today a heaterless body says "-- Unavailable", and
any chosen heater firing marks **every** running body as heating, which is wrong on a system where the two bodies run
at once. This makes the plugin honest on the pools it wasn't built on.

The research behind it (the whole integration read 2026-12-03, every entity it makes, the gaps by weight and the
design decisions) is in [`research.md`](research.md), promoted from `ideas/intellicenter-coverage.md`. The entity
details are in [`key-facts.md` → IntelliCenter entities](../../key-facts.md#intellicenter-entities).

---

## Scope

**In scope** (research.md gaps 1-6):
1. **Heating per body** (gap 2): a body heats when its own `water_heater` is `on`. The two Heater options go
2. **A body without a heater** (gap 1): the body option also takes the body's temperature `sensor`; such a body shows
   its temperature and "No heater", with no dial, Set or heat source, on the tile and the card
3. **Bodies named by the owner** (gap 3): the panels and the card's title take the body's own name, trimmed of the
   controller's words; "Pool" / "Spa" only when there is none
4. **Feature icons by kind** (gap 4): by the feature's name, from the fixed set, or a screen's own icon with a fallback
5. **Spec and docs** (gap 5): drop the Service/Timeout warning and `climate`; add heaterless bodies and owners' names
6. **Bench** (gap 6): `preview.yaml` examples for a heaterless pool, both bodies heating at once, and IntelliChem readings

**Out of scope (deferred):**
- Light colours and shows (spec §6.6), pump detail (§6.4): later, as research.md says
- A "Heat idle" / "Running" line under the temperature (research.md, "Line under the temperature"): the tile now says
  "Set 90°" there (0.2.0). Revisit after this if it is missed
- More than four feature keys (decided 2026-12-03: four), 7+ heaters in `operation_list` (rare)
- Fixing Fill from a device: the app's (key-facts, "Tessera app faults"). Dropping the Heater options removes the one
  place it fills wrongly here

---

## Approach

**Heating** (`pool_model.cpp`, `read()`): `heating = on && water_heater state == "on"`. The `water_heater`'s state is
`off` / `idle` / `on` (key-facts). Drop `heater_1` / `heater_2` from the manifest, `Entities`, `read()`, `trim_names`
and `en.json`. That leaves 20 options of the 24 and less data per tile. A tile that kept heater values just ignores them.

**No heater.** The body options become `domains: [water_heater, sensor]` (no new option: the person picks
`sensor.<body>_last_temp` where there is no `water_heater`). `Body` gets `bool heater`: false when the chosen entity
is a `sensor`, whose state is the temperature and whose `unit_of_measurement` is the unit (add it to the option's
`attributes`). `place_tall` / `place_row` then lay out no dial, no Set row and no heat source; the temperature large
with a muted "No heater" under it. The card does the same and keeps only On/Off. The page never sends a
`water_heater` action for such a body.

**Names.** `trim_names` already finds the controller's words; it also trims the body switch's name (or the
water_heater's) into `Body::name`. The panel's name label and `open_card`'s title take it; empty → `pool` / `spa` from
`en.json`. Long names cut with an ellipsis (`ui::set_text` on a fixed width).

**Feature icons.** A small table of words in the feature's name → icon: light / lights → `lightbulb` (already),
clean → `robot-vacuum` (already), blower / air → `fan`, waterfall → `waterfall` else `water`, fountain → `fountain`
else `water`, jets / spa jets → `water`, bubbler → `water`, pump → `water-pump` else `power`, sprinkler → `sprinkler`,
group → `lightbulb-group` only for lights. Icons outside the fixed set go through `ui::covers()` with a fixed-set
fallback, as the hot tub does (0.2.2). Everything else: `power`.

**Does this touch a critical path?** Yes. Which body shows "Heating", and never a `water_heater` action toward a
`sensor` (blueprint §9). Both are checked on the bench with `preview.yaml` cases and on the 7".

**What the maker's pool can test:** both bodies have heaters, so the heaterless case is tried on the 7" by choosing
`sensor.pool_last_temp` as the pool body for a while. Heating per body is tried by heating the spa only.

**Before starting** (CLAUDE.md, "When picking up a Not Started enhancement"): check what changed since 2026-12-05,
above all Tessera's plugin API and the card header (key-facts), and that the tile still has room for the options.

---

## Task Checklist

> Each phase leaves the plugin passing `check.py` and the bench at no warnings of its own (Tessera's card header gives
> 30 of its own today: key-facts, "Drawing cost on the 7-inch").

### Phase 1 — Heating per body
- [x] `read()`: a body heats when its `water_heater` state is `on` (the switch not needed: `on` means firing now)
- [x] Remove `heater_1` / `heater_2`: manifest, `Entities`, `Reading heater[2]`, `trim_names`, `en.json`, README
- [x] `preview.yaml`: the first example runs the pool idle beside the heating spa (the bench draws at most 8 pages, so
  no example of its own)
- [x] Bench
- [x] On the 7": heat the spa only, and only the spa says Heating (the user, 2026-12-05)

### Phase 2 — A body without a heater
- [x] Body options take `sensor` too (`domains`, `unit_of_measurement` in `attributes`); labels and hints say so
- [x] `Body::heater`; read a `sensor`'s state as the temperature (`is_heater()`: known from the id at layout)
- [x] Tile and card: no dial, no Set, no heat source; "No heater" (`en.json`); no `water_heater` action
  (`tap_step`, `send_set`, `tap_source` refuse)
- [x] `preview.yaml`: "Pool only" became "Pool only, no heater" (8-page limit)
- [x] Bench
- [x] On the 7": `sensor.pool_last_temp` as the pool body, then back (the user, 2026-12-05)

### Phase 3 — Bodies named by the owner
- [x] `Body::name` from the switch's (or water_heater's) name, trimmed; fallback `pool` / `spa`
- [x] The panel's name and the card's title (`open_card`) take it; cut to fit (a label's own dots)
- [x] `preview.yaml`: "Lap Pool" (the heaterless example), a long name on Offline
- [x] Bench
- [x] On the 7": names unchanged ("Pool", "Spa"), the card's title the body's (the user, 2026-12-05)

### Phase 4 — Feature icons by kind
- [x] The word → icon table, with `ui::covers()` fallbacks for icons outside the fixed set (`feature_icon`)
- [x] `preview.yaml`: a waterfall, a fountain and spa jets on the heaterless example; the first has a blower
- [x] Bench
- [x] On the 7": the keys keep their icons (the user, 2026-12-05)

### Phase 5 — Spec, docs and release 0.3.0
- [x] `spec.md`: drop the Service/Timeout warning and `climate`; heaterless bodies, owners' names, heating per body
- [x] `blueprint.md`: the options (§5.1), the data (§5.3), the icon table; a changelog row
- [x] `preview.yaml`: an IntelliChem example (pH, ORP, a unitless water quality with its label)
- [x] README (the options), CHANGELOG `## 0.3.0`, `version: 0.3.0`, `store.png`
- [x] Bench on every default screen and the 7"; copy to the screen; on the 7", the whole page and 3x3; push

---

## Execution Log

> **This is where per-session narrative detail lives** — not `ai/context.md`. At each checkpoint and at session end,
> append a dated entry here: what was completed, exactly where things stopped, and what's next.

### 2026-12-05 — Planned
- Promoted from `ideas/intellicenter-coverage.md` (now [`research.md`](research.md)). Checked against the code:
  heating is still `on && any_heater` (`pool_model.cpp`), so gap 2 holds. `open_card` takes a title (names to the
  card). Icons: `fan`, `water`, `sprinkler`, `lightbulb-group` are in the fixed set; `waterfall`, `fountain`,
  `water-pump` only as a screen's own
- Next: Phase 1, after the "Before starting" check

### 2026-12-05 — Phase 1
- Before starting: plugin API 0.31 then, Tessera main `f49542e`; nothing under the plan changed. Later the same day
  `check.py` said plugin API 0.32 (the plugins repo moved): not looked into yet
- Heating from each body's `water_heater` state (`on`); heater_1 / heater_2 gone (20 options). `preview.yaml`: the spa
  heated with state `heat`, which the integration never sends: now `on`. The first example's pool runs idle
- Bench `--strict`: only Tessera's card-header warnings (28-30). The bench draws at most 8 pages: a sixth example
  pushed Offline off the screens that also draw 4x3 and 3x3
- Copied to the screen (version still 0.2.2: 0.3.0 at the end of 002)
- On the 7" the user confirmed: only the heating body says Heating. Phase 1 done, pushed
- Next: Phase 2 (a body without a heater); first look at what plugin API 0.32 brought

### 2026-12-05 — Phase 2
- Plugin API 0.32: `check.py` reads it from the app's manifest module; Tessera's GitHub `main` still says 0.31. Likely
  Tessera's dev. Nothing for this plugin (it declares 0.26)
- A body option may be a `sensor` (heaterless body). `is_heater(id)` decides at layout: no dial, no −/Set/+, no heat
  source, on tile, row and card; "No heater" under the temperature; heater actions refused. Bench: only the 30
  card-header warnings. The bench's card can't show a heaterless body (its card tap is on the first example)
- Copied to the screen. First try showed the dark dial and "Unavailable": the editor page was stale (old option
  label, sensors not offered) and the screen not yet rebuilt (its firmware entity's last restart was before the copy).
  After a full page reload and Build again it works: temperature, "No heater", the card with On/Off only. Pushed
- Next: Phase 3, bodies named by the owner

### 2026-12-05 — Phase 3
- `Body::name` (64 B) from the switch's name, else the water_heater's (never a sensor's); `trim_names` trims it too;
  panels and the card's title take it, "Pool" / "Spa" without one
- Bug found on the bench: with one body only, its switch and water_heater carry the same name, so every word but the
  last looked like the controller's ("Backyard Olympic … Diving Well" → "We"). Now the controller's words come from
  *different* names only; one name alone is not trimmed
- Seen in passing (not this phase): the CYD's whole-page ring cuts "Unavailable" to "Unavaila…" (0.2.1's large dials)
- Copied to the screen; the user confirmed the 7": Pool and Spa, card titles match. Pushed
- Next: Phase 4, feature icons by kind

### 2026-12-05 — Phase 4
- `feature_icon()`: words at a word's start in the feature's name or id, first match wins: clean → robot-vacuum;
  light / lamp (or a light entity) → lightbulb, with group / show / all → lightbulb-group; blower / air → fan;
  waterfall / spillway / sheer / cascade → waterfall else water; fountain / laminar / deck → fountain else water;
  jet / bubbler / water → water; pump → water-pump else power; sprinkler / mist → sprinkler; else power
- Bench: only the card-header warnings; the Blower has a fan, the bench's waterfall and fountain fall back to water
- Copied to the screen; the user confirmed the 7"'s keys look right. Pushed
- Next: Phase 5, spec, docs and release 0.3.0

### 2026-12-05 — Phase 5
- spec.md 1.1 (heating per body, heaterless bodies, owners' names, feature icons, 4 readings, tile sizes; the
  Service/Timeout warning and `climate` gone); blueprint.md 1.6 (§5.1 the 20 options, §5.2/§5.3, feature icon table,
  the Heating decision); README and CHANGELOG 0.3.0; version 0.3.0
- `preview.yaml`: IntelliChem pH, ORP and water quality on the heaterless example. A label that already says the unit
  ("pH") now takes it off the value ("pH 7.4", not "pH 7.4 pH")
- Bench `--strict` on the 4 default screens and waveshare7b: only Tessera's card-header warnings (24 + 6). New
  `store.png`. Copied to the screen
- The user checked the 7"; 0.3.0 pushed. 002 closed. Impact scan: 001's on-screen workflow check gets a note (spec
  1.1 has no Service/Timeout warning); no idea files left
