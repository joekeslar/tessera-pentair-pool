# Enhancement 001 — Foundation

**Type:** Foundation (initial build)
**Status:** In progress
**Started:** 2026-11-18
**Completed:** —

---

## What & Why

Build the spec's MVP (`ai/spec.md` §4): one whole-page tile with a Pool and a Spa panel (temperature, on/off, setpoint
−/+, heat source, heating), 4 feature keys, air temperature and a warning strip, driven by the IntelliCenter entities
the person picks. It replaces the template's Days-until tile.

---

## Scope

**In scope:**
- Manifest: tile `pool`, `sizes: { full: true }`, `api: "0.26"`, the 12 entity options of blueprint §5.1 with
  `from_device`, the 6 actions of blueprint §6
- `pool_model` (parsing, availability, pending, setpoint coalescing) and `pool_page` (layouts, paint, hit test)
- Layouts for large landscape, large square/portrait and compact (CYD); no-spa layout
- Words in `translations/en.json`; drop `nl.json`
- `preview.yaml` shaped like the real integration; bench clean on every default screen; `store.png`
- README with a numbered `## Set up`; CHANGELOG 0.1.0

**Out of scope (deferred):**
- Pump detail and chemistry (v1.1), light colours and shows (v1.2), everything in spec §9

---

## Approach

Follow blueprint.md. Copy patterns from `plugins/air_quality/` (a tile of several entity options that lays itself
out by its room, with `from_device`) and the template's paint-don't-rebuild style.

**Does this touch a critical path?** Yes. Pending/confirmed state, the right action to the right entity, setpoint
clamping, unavailable/`too_large` drawing (blueprint §9). Each is checked on the bench with `preview.yaml` cases and
then on the real screen.

---

## Task Checklist

> Generated from blueprint.md. Each phase leaves the plugin passing `check.py`.

### Phase 1 — Manifest and skeleton
- [x] Rename the tile to `pool`; `api: "0.26"`; `sizes: { full: true }`; icon `pool`; topics `[home]`; honest `memory`
- [x] Add the 12 entity options (blueprint §5.1) with `matches` / `device_class`, and `from_device: true`
- [x] `permissions.home_assistant_actions`: the 6 actions of blueprint §6
- [x] `translations/en.json`: app keys for the tile and every option label/hint; delete `nl.json`
- [x] Split the component: `pentair_pool.*` (plugin), `pool_model.*`, `pool_page.*`; tile draws "Choose your pool" until entities arrive
- [x] `check.py` ok

### Phase 2 — Read-only page
- [x] `PoolModel::read()` from `entities` (bodies, switches, air, freeze, heaters, features), with `Avail` and name-prefix trimming
- [x] Large landscape layout: status strip, two body panels, feature row; paint with `ui::set_*` only
- [x] Square/portrait and compact (CYD) layouts; the no-spa layout
- [x] Unavailable, missing and `wait: too_large` states
- [x] `preview.yaml`: pool+spa (spa heating), pool only, all unavailable; bench `--strict` clean; look at CYD and 10" in light and dark

### Phase 3 — Controls
- [x] Hit test from `tessera::tap_point()` against the laid-out key rectangles
- [x] Body on/off and feature keys → `turn_on`/`turn_off`; pending state; settle on `on_state`; 10 s → "Didn't respond"
- [x] Setpoint −/+ with clamping, coalesced 1.5 s into one `water_heater.set_temperature`
- [x] Heat source cycling through `operation_list` → `water_heater.set_operation_mode`
- [x] Bench `--strict` clean

### Phase 4 — Release 0.1.0
- [ ] On the real screen against the real IntelliCenter: every workflow in spec §5, plus HA integration stopped
  (note from 002, 2026-12-05: spec 1.1 dropped the Service/Timeout warning from Workflow 4, and heating, no-heater
  bodies, names and icons were tried on the 7" there; what's left here is the integration-stopped case)
- [x] README (`## Set up` with Fill from a device), CHANGELOG `## 0.1.0`, `store.png` via `store_image.py`
- [ ] Push to GitHub (done 2026-11-24, private repo); add the repo URL in the Tessera app; note any board not tried

---

## Execution Log

> **This is where per-session narrative detail lives** — not `ai/context.md`. At each
> checkpoint and at session end, append a dated entry here: what was completed, exactly where
> we stopped, what to pick up next. `context.md` carries one capped line pointing back here.

### 2026-11-18
- Completed: scaffolded plugin (`new_plugin.py pentair_pool`) and ai-framework; spec 1.0; blueprint 1.0; this plan
- Stopped at: Phase 1 not started

### 2026-11-18 (Phase 1)
- Completed: manifest (tile `pool`, `sizes: { full: true }`, `api: "0.26"`, 12 grouped entity options, 6 actions);
  `en.json` (dropped `nl.json`); component split into `pentair_pool.*`, `pool_model.*` (full parse of every entity,
  availability, heating), `pool_page.*` (skeleton: "Choose your pool" / too large / "Pool 69° · Spa 96°");
  `preview.yaml` with 4 cases shaped like the real integration. `check.py` ok
- Bench: `--board cyd --strict` → 24 pictures, 0 findings. It shows "Pool 69° / Spa 96°", "Pool Unavailable" and
  "Choose your pool" as expected. The bench venv had to be rebuilt (stale path from before the move to `core-code/`)
- Stopped at: Phase 1 done. Next: Phase 2, the large landscape layout

### 2026-11-21 (Phase 2)
- Completed: `pool_page` lays out a status strip (air, warning), Pool/Spa as **panels** (name + On/Off key, temperature
  in DIGITS/VALUE centred, [-] Set [+] and heat-source key) or as **rows** (icon, name, temp, -/set/+, On/Off), and up
  to 4 feature keys. The arrangement is picked by measuring: panels side by side, panels stacked, or rows. Name prefix
  trimming ("Backyard Cleaner" → "Cleaner"); hidden parts for unchosen bodies; unavailable/offline states; preview
  now has 4 features and prefixed names
- Bench: all 4 default screens, light and dark, 0 findings. 10": panels side by side; 4.3" portrait: panels stacked;
  4" square and CYD: rows
- Fixes along the way: LVGL 9 wants one flag per `lv_obj_clear_flag` in C++; DIGITS has no "–" (use "--"); amber
  (`Tone::BUSY`) text and icons are too faint on the light card, so heating shows as the **flame icon** in ink; dead
  keys use MUTED (OFF is too faint on TRACK)
- Stopped at: Phase 2 done. Next: Phase 3, controls

### 2026-11-21 (Phase 3)
- Completed: `on_tap` hit-tests the laid-out keys with `tap_point()`. Body On/Off and feature keys send explicit
  `switch|light.turn_on/off`; −/+ clamp to `min_temp..max_temp`, and the first tap sends at once while later taps
  within 2 s go out as one `water_heater.set_temperature` from `on_tick`; the heat-source key (or, where there is
  none, a tap on the body's icon/name) steps through `operation_list` with `water_heater.set_operation_mode`. Every
  command is **pending** (ACCENT_TINT key, accent-ink setpoint, "Heat: …" line) until `on_state` confirms it; after
  10 s the strip shows "Didn't respond" for 4 s (`ESP_LOGW`). A second tap while pending takes the first back
- Bench: all 4 screens 0 warnings. `preview.yaml`'s first example taps the spa's On key, Cleaner and the pool name
  on the CYD: `switch.turn_off switch.spa`, `switch.turn_on switch.cleaner`, `set_operation_mode … off`, and the
  centre tap `set_temperature water_heater.spa`, all as intended
- Not verifiable on the bench: the 10 s timeout and settling on a real `on_state` (the bench sends no new state).
  Real screen, Phase 4
- Stopped at: Phase 3 done. Next: Phase 4, the real screen and release 0.1.0
- Review on the real screen: the name tap that steps the heat source is hidden and easy to hit by accident (the
  bench's centre tap on the 4.3" portrait landed on it). If it surprises, give portrait/square a source key row or a
  long-press instead
- Known limits for Phase 3: the heat-source key only fits in the 10" panels. On portrait, square and CYD the source
  needs another way in (a tap on the body's name or icon to step through it). On the 4" square, rows have no room for
  the body's name (the icon says it), and "Heating" is cut. Feature words are cut on the 4.3" portrait ("Clea…")
- Notes: Fill from a device can't match bare IntelliCenter ids (key-facts). README/CHANGELOG still the template's, Phase 4
- Notes: the release has plugin API 0.28 even though the plugins repo's AGENTS.md says 0.24 (see key-facts). 0.26
  raised tile options to 24 and brought Fill from a device. The 2.6 KB data budget is the real cap

---

## Decisions Made

| Decision | What | Why |
|---|---|---|
| Control | Single tap + 10 s pending | Spec decision |
| Feature keys | 4 | Spec decision |
| Target | Released Tessera, API 0.26, whole page only | Release has 0.28 |

> Architectural decisions also go into `ai/blueprint.md` (Key Technical Decisions + Changelog)
> — that's the durable home. Not `ai/context.md`.

---

## Notes

- Verify on the real system that `water_heater.*`'s `current_temperature` equals the `*_last_temp` sensor while the
  body is off (blueprint §13 relies on it)
- Check the real data size of `on_state` against the 2.6 KB budget before v1.1

### 2026-11-24 (Phase 4, part 1)
- Completed: README rewritten (before you start, numbered `## Set up` saying Fill from a device may offer nothing,
  using it, the pending/10 s behaviour, screens tried); CHANGELOG `## 0.1.0`; `store.png` (1280 x 720). `check.py` ok
- `store_image.py` shows only tile grids on the 10" (`span` NxM), so a `full` tile got the icon layout, which hid the
  CYD. Made the picture with the tool's own layout and the bench's first-example pages for all three screens
  (scratch script, `--from .preview` of the Phase 3 strict bench; C++ unchanged since)
- The plugins repo now says plugin API 0.29; the manifest stays at `api: "0.26"`
- Stopped at: waiting on the real screen. Next: real-screen test (spec §5, HA integration stopped, 10 s timeout,
  name tap), then push and add the repo URL in the app

### 2026-11-24 (Phase 4, part 2)
- Installed as a test folder (`/Volumes/config/tessera-plugins/pentair_pool/`) on the test screen, a `waveshare7b`
  (1024x600, fw 0.63.0, not one of the bench's boards), beside alarm_clock 0.2.0. Built and booted 14:41 UTC
- Touch dropout on that screen, on page 1 at the first touch, before the pool page was ever opened: the display ran,
  touch was dead. Same as alarm-clock's 2026-11-18 note (firmware touch driver). Soft restart from HA (the screen's
  restart switch), booted 14:51 UTC. Not attributed to this plugin
- `esphome logs` against `/Volumes/config/esphome` half-deleted the shared `.esphome/packages/c8293b5f` cache
  (see context Key Facts); repair left to the user
- Stopped at: real-screen test not started

### 2026-11-27 (Phase 4, dial)
- Asked for a temperature dial with an outer control (mockup in chat, tap chosen over drag: a tile only gets taps;
  a drag needs a card). Panels whose room fits the temperature inside a ring get an `lv_arc` (track TRACK, fill to the
  setpoint ACCENT / MUTED off / ACCENT_TINT pending), an INK dot at the water, a KNOB at the setpoint. A tap within a
  finger of the stroke sets the setpoint at that angle (`tap_ring` → `want_set`, shared with −/+); only when the ring
  is ≥ 30 mm. Range 40 % of `max_temp`..`max_temp` (IntelliCenter's `min_temp` is 4 °F)
- Bench `--strict` on cyd, guition, waveshare43-portrait, jc8012p4a1 and **waveshare7b**: 0 warnings. Dial on the 7"
  and 10" (side by side) and on the portrait's Pool-only page; stacked and row forms keep no dial. A scratch copy with
  one tap at the top of the pool ring sent `set_temperature water_heater.pool` 73° (mid-span), shown pending
- Fixed on the way: the label box inside the ring overlapped the dot (now 80 % of the inside); the dot is INK always
- Stopped at: copied to the HA test folder; next, Build again and the real-screen test

### 2026-11-30 to 2026-12-02 (Phase 4, real screen)
- Taps were lost on the real 7" (the test screen). Measured on fw 0.63.0: a whole-page tile with any dial took ~700 ms
  to redraw on a press, read as a hold. Style sets now compare first (page paint ~60 → ~18 ms)
- Redesign: the tile's dial only shows (none at whole page); a tap on a body's temperature opens `BodyCard` with a dial
  to drag. Sizes 3x2 to 4x3 beside `full`. Top line is now Reading/Label 1-4. README: the IntelliCenter integration from
  the Marketplace, not ScreenLogic
- On the screen at 3x3 (fw 0.69.0): tile keys, both cards, the card's − key and the dial's drag all send to HA
- Whole page on 0.69.0 stays unproven (key-facts, "Drawing cost on the 7-inch"). Decision: keep `full: true`
- The user's conclusion: two causes, the 7B boot fault (touch dead) and the redraw delay (fixed)
- Stopped at: `store.png` predates the redesign. Next: a logged whole-page test, 10 s timeout, name tap,
  a new store.png, push. Maintainer write-ups stay on hold

### 2026-12-03 — Design session: tile redesign, 0.2.0
- Read the whole IntelliCenter integration (dwradcliffe); gaps and every design decision in
  `ai/enhancements/ideas/intellicenter-coverage.md`, mockup in `ai/design/mockup.html`
- Built 0.2.0: the tile's panel only shows (no − / Set / +, no heat source; "Set 90°" under the temperature; name or
  dial opens the card). Water's temperature = a bar across the ring (`mark`, a short square-ended `lv_arc`) with
  small lines up to it (`scale`, one `lv_scale` ROUND_INNER per dial, span cut to the water). Heating = red flame and
  "Heating" (`Tone::ALERT`) in the dial's opening, nothing otherwise; a row's icon turns into the red flame instead.
  Readings: one label each, spread edge to edge. Divider now painted (dark theme fix)
- Bench: waveshare7b `--strict` 0 warnings (3x3 added to preview.yaml); cyd/guition/waveshare43-portrait ok;
  jc8012p4a1 did not build: the bench venv's ESPHome is older than Tessera main needs (2026.9.1) — run `--setup`
- Not seen on the bench: the card while heating (the bench's card shows the body unavailable)
- Committed and pushed straight to `main` (`0d7d95b`; the side branch merged and deleted). Rule from the user: push
  to main unless asked to branch
- The screen kept showing 0.1.0 on rebuild: the HA config folder had never been updated. Copied the 6 changed files
  there (folder now matches the repo, `version: 0.2.0`). Every release: copy to the share along with the push
- Stopped at: 0.2.0 in the screen's folder, waiting on **Build again**. Next: check it on the 7" (pressed-tile redraw
  with the scale and bar, the card's dial and heating), a new store.png

### 2026-12-04 — 0.2.0 on the 7"
- The user built 0.2.0 on the 7" and judged it good: the 3x3 tile with the scale and bar, taps land
- Bench venv updated with `--setup` (ESPHome 2026.9.0 → 2026.11.1) so jc8012p4a1 builds again
- 0.2.1: the whole-page tile shows the dial (was none since 2026-11-30); on the 7" taps felt responsive at 26 mm. Then
  every tile's dial takes its panel's room (`d = min(w, h)`, as the card). Bench `--strict` 0 warnings on 5 screens
- `store.png` from `('first', theme)` shots via `picture()` (key-facts, "Full-page tile"); the tool's default gave the
  cut-off card and the icon over the CYD
- On the 7" with the large dials (whole page and 3x3) the user confirmed taps land; 0.2.1 pushed
- 10 s timeout tested on the 7" by the user: works (pending, back, "Didn't respond")
- Name tap tested on the 7" by the user: opens the body's card

### 2026-12-04/05 — privacy pass, app faults, 0.2.2
- History rewritten twice and force-pushed: the neighbourhood (the controller's name) and the bedroom screen's name
  are gone from every commit. App faults re-checked (key-facts): Fill from a device still fills little; label wipe fixed
- 0.2.2: the spa shows `hot-tub` where the screen took it among its own icons (`ui::covers`), else `bathtub`. Seen on
  the 7". Bench: 30 warnings from Tessera's new card header, not this plugin (key-facts, "Drawing cost on the 7-inch")
- Next: the repo URL in the app (repo is private: public or not is the user's call), then close out 001

### 2026-12-05 — release and repo URL
- History checked again before going public: no personal data (commits use the noreply address; the name is only in
  LICENSE). `gh repo edit --visibility public` refused (403, the token has no admin right): the user does it in
  GitHub's Settings
- Tag `v0.3.0` and GitHub release 0.3.0 published. The app's link: `https://github.com/joekeslar/tessera-pentair-pool`
  (Plugins, Add with a link); with a release it takes the newest release. The screen should then use the linked copy,
  not the config folder's (same id)
- The user made the repo public; the latest release and its manifest read without an account (checked)
- Added with the link, the app said Test: the config folder copy (same id) covers a link (`listed()` in the app's `plugins.py`). Deleted it (it matched the repo); the Samba share kept two files, so the folder is renamed `.pentair_pool_gone`, which the app ignores (no manifest)
- Community list: `gh` can't fork (403), so the user opens the PR adding `community/pentair_pool.yaml` to MaxGramser/tessera-plugins from GitHub's web editor; once merged the index follows each new GitHub release
- PR [MaxGramser/tessera-plugins#77](https://github.com/MaxGramser/tessera-plugins/pull/77) opened 2026-12-05 (branch `community-pentair-pool` on the user's fork). CI waits for a maintainer's approval (first-time contributor); `build_index.py --entries` passes here
