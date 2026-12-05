# Pentair pool — Technical Blueprint
**Version 1.0**

> **How to use this file:**
> This document defines HOW the app is built. It evolves as architecture decisions are made.
> When major architectural changes occur, update this document and note the change in the changelog below.
> This file should give Claude enough context to make implementation decisions that are consistent with the existing system.
>
> The Tessera platform's rules (`../core-code/tessera-plugins/AGENTS.md` and its `docs/`) come first and win over
> anything here. This file only records the choices the platform leaves to us.

---

## 1. Technology Stack

The platform decides almost all of this. A Tessera plugin is an ESPHome external component in C++ that the screen
builds into its firmware, plus a manifest the Tessera app reads.

| Component | Choice | Notes |
|---|---|---|
| Platform | Tessera plugin on ESP32 screens | Every board (`boards: any`), CYD 2.8" to 10.1" |
| Plugin API | `api: "0.26"` | 0.25 for a tile that is only the whole page, 0.26 for 24 options, `from_device`, `matches`/`device_class` on entity options. The release (Tessera 0.4.98) has 0.28 |
| Language | C++ (ESPHome component), Python `__init__.py` from the template | No timers, tasks or LVGL handlers: `on_state` / `on_tick` / `on_tap` only |
| UI | LVGL through `tessera::ui` | Theme roles, `tessera::Font`, `ui::mm()`/`ui::px()`, Tessera's icon set |
| Backend | Home Assistant + the **Pentair IntelliCenter** integration (HACS) | No server, fetch or network of our own |
| Data in | Tile options of kind `entity`, sent by the Tessera app in `on_state` under `entities` | Live: resent on every change |
| Data out | `tessera::action(service, entity, fields)` | Every service listed in `permissions.home_assistant_actions` |
| Storage | None | All state is Home Assistant's. No `plugin.yaml` entities in v1 |
| State management | One `PoolPage` tile object holding a parsed model plus pending commands | Members in PSRAM (`tessera::Text`, fixed `char[]`) |
| LLM | None | |

---

## 2. High-Level Architecture

```
 IntelliCenter controller ──(local push)──► Home Assistant
                                             │  intellicenter integration:
                                             │  water_heater.*, switch.*, light.*, sensor.*, binary_sensor.*
                                             ▼
                                   Tessera app (HA add-on)
                     reads tessera-plugin.yaml, sends the tile's chosen entities
                                             │  on_state(JSON: entities{pool_body, spa_switch, …})
                                             ▼
          ┌──────────────────── Tessera screen (ESP32) ────────────────────┐
          │  PoolPage : tessera::Tile   (the whole page)                   │
          │    on_state → PoolModel.update(entities)                       │
          │    on_tick  → settle pending, flush setpoint, paint (ui::set_*)│
          │    on_tap   → tap_point() → hit test → command                 │
          └───────────────────────────────┬────────────────────────────────┘
                                          │ tessera::action("switch.turn_on", "switch.spa")
                                          ▼
                                   Home Assistant → IntelliCenter
```

The loop is closed through Home Assistant: a tap sends an action and marks that control **pending**. The control
leaves pending only when an `on_state` shows the new state, or after 10 s ("Didn't respond"). The screen never paints
an assumed state as real (spec §3.1, §8).

---

## 3. Project Folder Structure

```
tessera-pentair-pool/
├── tessera-plugin.yaml          # manifest: id, api, tile, options, permissions
├── plugin.yaml                  # ESPHome package: just `pentair_pool:` in v1
├── preview.yaml                 # bench data: states shaped like the real integration's
├── components/pentair_pool/
│   ├── __init__.py              # ESPHome component (from the template)
│   ├── pentair_pool.h / .cpp    # the Plugin: registers the tile, owns text lookup
│   ├── pool_model.h / .cpp      # PoolModel: parse entities → plain structs; Pending; no LVGL
│   └── pool_page.h / .cpp       # PoolPage tile: layout, paint, hit test, actions
├── translations/en.json         # every word ("app" for the manifest, "screen" for the glass)
├── README.md, CHANGELOG.md, LICENSE, store.png
├── ai/                          # ai-framework docs
└── .claude/commands/ai/         # /ai: commands
```

`pool_model` stays free of LVGL and `tessera::ui` so the logic (parsing, pending, setpoint clamping) is easy to reason
about and could be compiled on its own for a host-side test later.

---

## 4. Navigation / Routing Structure

One tile (whole page, or 3x2 to 4x3) and one card (`body`, opened from the tile). No popups or top-bar items in v1.

| Surface | What | Notes |
|---|---|---|
| `plugin:pentair_pool.pool` | The whole page (`sizes: { full: true }`) | Tile id `pool` |
| Tap targets inside it | Body on/off, setpoint −/+, heat source, 4 feature keys | Hit-tested with `tessera::tap_point()`; a tap anywhere else does nothing |

**Layouts by room** (`TileContext::width/height`, `ui::large()`):

| Room | Arrangement |
|---|---|
| Landscape, large (7"–10") | Status strip on top; Pool and Spa panels side by side; feature row of 4 across the bottom |
| Square / portrait, large (4") | Status strip; Pool panel above Spa panel; features 2 × 2 or 4 across |
| Compact (CYD, `!ui::large()`) | Status strip; two short body rows (name, temp, on/off key, −/+); 4 feature keys in a row. The heat-source key moves behind a tap on the body's name, which cycles the source |
| No spa chosen | The Pool panel takes the spa's room |

Every key is at least `ui::mm(7)` across, with `ui::px()` gaps so neighbours don't take each other's taps.

---

## 5. Data Model

### 5.1 Tile options (manifest, `tiles[0].options`)

`from_device: true`: the inspector's **Fill from a device** picks the IntelliCenter device and fills every option it
has an entity for. `matches` is matched only as `_<word>` at the end of an id, so it fills on installs whose ids carry
the device name (`switch.backyard_pool`). On installs with bare ids (`switch.pool`, the maker's) it fills only
salt, chlorinator output and the gas heater (in both heater slots): the person picks the rest (key-facts,
"IntelliCenter entities"). Features are grouped
under "Feature keys", the air, freeze and heater sensors under "Status".

| Option id | kind | domains | matches / device_class | attributes read |
|---|---|---|---|---|
| `pool_body` | entity | `water_heater` | `[pool]` | `current_temperature, temperature, min_temp, max_temp, operation_mode, operation_list, temperature_unit` |
| `pool_switch` | entity | `switch` | `[pool]` | — |
| `spa_body` | entity | `water_heater` | `[spa]` | as `pool_body` |
| `spa_switch` | entity | `switch` | `[spa]` | — |
| `air` | entity | `sensor` | `device_class: [temperature]`, `[air_sensor]` | `unit_of_measurement` |
| `freeze` | entity | `binary_sensor` | `[freeze]` | — |
| `heater_1`, `heater_2` | entity | `binary_sensor` | `[gas_heater, solar_heater, heater]` | — |
| `feature_1` … `feature_4` | entity | `switch, light` | — | — |

That's 12 of the 24 allowed. v1.1 adds `pump`, `pump_rpm`, `pump_power`, `pump_gpm`, `salt`, `chlor_output` and
`superchlor` (19 in all), budget permitting (§5.4).

### 5.2 PoolModel (C++, in the tile object, so in PSRAM)

```cpp
enum class Avail : uint8_t { MISSING, UNAVAILABLE, OK };   // not chosen / HA says unavailable|unknown / has a value

struct Body {            // pool or spa
  Avail avail;
  bool on;               // from <body>_switch
  float temp, set;       // current_temperature, temperature
  float min, max;        // min_temp, max_temp
  char unit[4];          // "°F" / "°C"
  char mode[24];         // operation_mode
  char modes[6][24];     // operation_list (at most 6 kept)
  uint8_t mode_count;
  bool heating;          // derived: on && any heater_N is on
};

struct Feature { Avail avail; bool on; char entity[48]; char name[32]; };

struct Pending {         // one per tap target
  bool active; uint32_t until;   // epoch + 10 s
  bool want_on; float want_set; char want_mode[24];
  bool failed; uint32_t failed_until;  // shows "Didn't respond" for 3 s
};
```

Entity ids for actions come from the options in `create()`, copied into fixed `char[48]` members.

### 5.3 What `on_state` receives

```json
{ "entities": {
  "pool_body":   { "state": "off", "name": "Backyard Pool",
                   "attributes": { "current_temperature": 69, "temperature": 90, "min_temp": 4, "max_temp": 104,
                                   "operation_mode": "Solar Pref",
                                   "operation_list": ["off","Gas Heater","Solar Heater","Solar Pref"],
                                   "temperature_unit": "°F" }, "updated": 1795000000 },
  "pool_switch": { "state": "off", "name": "Backyard Pool" },
  "feature_1":   { "state": "off", "name": "Backyard Cleaner" } } }
```

An option nobody filled in is absent, so its part is hidden. Names lose the device's prefix (the common leading
words of the chosen entities' names, "Backyard ") and are cut to fit.

### 5.4 Data budget — the main technical risk

A tile's data is at most about **2.6 KB** on the wire. Each attribute text is cut at 48 bytes. If the data doesn't fit,
the tile gets `{"wait": "too_large"}` alone. A rough estimate for v1: two bodies at about 300 B each, ten simple
entities at about 100 B each, so about 1.6 KB. It fits, but v1.1's seven more entities bring it close to the limit.
Rules:
- Request only the attributes the page draws. Never request `OBJNAM`/`OBJTYPE` (they're upper case, which a manifest
  can't name anyway)
- Treat `wait: too_large` as a first-class state: the page says "Too many entities chosen" and names the fix
- Measure the real size on the bench with `preview.yaml` shaped like the real integration before adding v1.1 entities

---

## 6. API Design

These are the Home Assistant actions the screen calls. All are in `permissions.home_assistant_actions`.

| Action | Entity | Fields | Trigger |
|---|---|---|---|
| `switch.turn_on` / `switch.turn_off` | `<body>_switch`, a feature switch | — | Body on/off key, feature key |
| `light.turn_on` / `light.turn_off` | a feature light | — | Feature key |
| `water_heater.set_temperature` | `<body>_body` | `{ "temperature": <number> }` | Setpoint −/+, after the taps settle |
| `water_heater.set_operation_mode` | `<body>_body` | `{ "operation_mode": "<one of operation_list>" }` | Heat-source key (cycles the list) |

Explicit `turn_on`/`turn_off` (not `toggle`) so a tap on a control that's out of date still asks for what the person
saw and meant.

**Setpoint flow:** each − or + tap moves a local `want_set` by 1 (clamped to `min..max`) and paints it at once in the
pending style. The first tap is sent at once (so a change is never lost if the person leaves the page); taps within
2 s after it are sent as one action from `on_tick` (the tile ticks in whole seconds). Pending ends when `temperature`
in `on_state` equals `want_set`, or after 10 s.

**Heat source without a key:** where the panel or row has no room for the source key, a tap on the body's icon or
name steps through `operation_list`, and the line under the name shows "Heat: <source>" while it is pending.

---

## 7. Third-Party Integrations

| Service | Purpose | Notes |
|---|---|---|
| Pentair IntelliCenter (HACS: `dwradcliffe/intellicenter`, domain `intellicenter`) | All pool data and control | Required; local push, no cloud. Entity ids have no common prefix: the person picks them, helped by Fill from a device |
| Tessera app (HA add-on) | Sends entity states, carries out actions, builds firmware | `api: "0.26"`, on the main plugins index |

No `permissions.network`, so there's no `cloud` attribute and no privacy link.

---

## 8. LLM Integration

None.

---

## 9. Testing Approach

**Critical paths** (where failure is costly):
- A control shows only the confirmed state, and pending ends either way within 10 s
- Body on/off and feature keys send the right `turn_on`/`turn_off` to the right entity
- The setpoint never goes beyond `min_temp..max_temp`, and quick taps send one action
- Unavailable, missing and `too_large` states draw safely (no crash, controls disabled)

**Strategy:**
- [ ] `check.py .` after every change (must print `pentair_pool: ok`)
- [ ] `preview.py . --strict` after every change to the C++, manifest or `preview.yaml`. `preview.yaml` carries several
      tiles: pool+spa heating, pool only (no spa), all unavailable, and a few features on and off. Review the pictures of
      CYD and 10" in light and dark
- [ ] On the maker's real screen against the real IntelliCenter: every workflow in spec §5, including a stopped
      integration (unavailable) and a command while the controller is in Service mode
- [ ] Later: a host-side test of `pool_model` (parsing, pending timeouts, clamping) if the logic grows

---

## 10. Security Considerations

| Concern | Approach |
|---|---|
| Auth & sessions | None of our own. The ESPHome integration must allow the screen to perform HA actions |
| Input validation | Every value from `on_state` is checked: a number that doesn't parse marks the body unavailable; `operation_mode` is sent only if it's in `operation_list` |
| Rate limiting | Setpoint taps are coalesced (1.5 s). A key with a pending command sends again only on a fresh tap |
| Secrets | None. Nothing in YAML, `preview.yaml` or the manifest |
| Data protection | Local network only; no fetch, no `network` permission |
| Action scope | Only the 6 actions in §6, only on entities the person chose. No cover, schedule, chemistry setpoint or system-config actions (spec §9) |

---

## 11. Operational Concerns

| Concern | Approach |
|---|---|
| Logging | `ESP_LOGW` when an action isn't sent (`tessera::action` returns false), on `too_large`, and on a pending timeout. No per-tick logging |
| Error tracking | None beyond the screen's log and Tessera's health report |
| Monitoring | None of our own |
| Local dev setup | Repos in `../core-code/` (see `ai/context.md` Key Facts). `../core-code/tessera-plugins/tools/.cache/preview-venv/bin/python ../core-code/tessera-plugins/tools/check.py .`, then `tools/preview.py . --strict` (`--setup` once; first build takes minutes, run in background). On a screen: push to GitHub and add the repo URL in the Tessera app |

---

## 12. Design System

The plugin has no palette or fonts of its own. It uses Tessera's.

| Use | Role / Font / Icon |
|---|---|
| Water temperature | `Font::DIGITS` where `ui::covers()`, else `VALUE`; `theme::INK`. Dimmed to `MUTED` with a "Last" label when the body is off |
| Body name, feature names | `TITLE` / `BODY_LARGE`; `INK` |
| Secondary (set to, source, air) | `BODY`; `INK_SOFT` / `MUTED` |
| On / running | The key in `theme::ACCENT` with `ON_ACCENT` words (Tessera's "switch that is on"); off keys `TRACK` with `INK`; dead keys `TRACK` with `MUTED` |
| Heating | The body's icon becomes the `fire` icon, in `INK` (amber `Tone::BUSY` is too faint on the light card) |
| Pending | The key at `Tone::ACCENT` outline/fill at reduced strength plus "…"; never the on colour |
| Warnings (freeze, unavailable, didn't respond) | `Tone::ALERT`; icons `snowflake`, `alert-circle`, `water-off` |
| Surfaces | `theme::RAISED` for keys, `LINE` for dividers |
| Icons | `pool` (plugin, pool), `hot-tub` where the screen has it, else `bathtub` (spa), `thermometer` (air), `fire` (heating), `weather-sunny` (solar source), `lightbulb` (light feature), `power` (switch feature), `robot-vacuum` (a feature named cleaner), `minus` / `plus`, `snowflake`, `alert-circle` |

---

## 13. Key Technical Decisions

| Decision | Chosen | Rejected | Rationale |
|---|---|---|---|
| Page form | One tile, `sizes: { full: true }` | A card opened from a small tile; `full: true` plus smaller sizes | The spec asks for a page. The release has API 0.25+, so a whole-page-only tile works today. Smaller tiles come later as separate tile types |
| Where entities come from | Tile options of kind `entity`, `from_device`, `matches` | The tile's own `domains` entity; hard-coded entity ids; `read_entities` + ESPHome `homeassistant` sensors | IntelliCenter ids have no prefix and vary per install. Fill from a device sets the page up in one pick. Options need no rebuild when changed |
| "Heating" | Body on and any chosen heater `binary_sensor` on | The `HTMODE` attribute; a newer integration's `heating_status` | `HTMODE` is upper case (a manifest can't name it); `heating_status` isn't in the maker's installed version. The binary sensors exist in every version |
| Last temperature | `current_temperature` of the `water_heater`, labelled "Last" while the body switch is off | The `*_last_temp` sensors | Same value on the maker's system; saves two entities of the data budget |
| Control confirmation | Single tap plus a pending state (10 s), then "Didn't respond" | Press-and-hold or a confirm dialog | Spec decision: speed of use. Honesty comes from never painting an assumed state |
| Commands | Explicit `turn_on`/`turn_off`; first setpoint tap at once, then coalesced 2 s | `toggle`; one action per tap; wait-then-send | Taps act on what the person saw; HA isn't flooded; a page left early still sends |
| Model / view split | `pool_model` with no LVGL, `pool_page` paints | All in one file | Keeps the safety logic small and readable |
| Languages | English only in v1 (drop the template's `nl.json`) | Keep Dutch | One complete language beats two half-kept ones; add more when the words settle |
| Settings | None in v1 | `plugin.yaml` template entities | Nothing for a person to tune yet |

---

## 14. Changelog

| Version | Date | Summary |
|---|---|---|
| 1.0 | 2026-11-18 | Initial blueprint: one whole-page tile at API 0.26, 12 entity options with Fill from a device, pending-state control loop |
| 1.5 | 2026-11-30 | Tile + body card: the tile's dial only shows (≤ 26 mm, none on a whole-page tile, whose press redraw with a ring lost every tap); a tap on a body's temperature opens `BodyCard` (the page in one-body mode) with a large `lv_arc` a finger drags (VALUE_CHANGED previews, RELEASED sends). Sizes 3x2–4x3 beside `full`. Top line: Reading/Label 1–4 |
| 1.4 | 2026-11-27 | Panels with room get a dial: `lv_arc` (as `air_quality`), 270° from 40 % of `max_temp` to `max_temp`, dot at the water, knob at the setpoint; a tap on the ring (≥ 30 mm) sets the temperature. Rows keep no dial |
| 1.3 | 2026-11-21 | Controls: pending loop, first setpoint tap sent at once then 2 s coalescing, name tap for the heat source |
| 1.2 | 2026-11-21 | Layout by measuring (panels side by side / stacked / rows); on keys ACCENT; heating = flame icon |
| 1.1 | 2026-11-18 | Fill from a device only works for ids that end in `_<word>`; not on bare IntelliCenter ids. Options grouped |
