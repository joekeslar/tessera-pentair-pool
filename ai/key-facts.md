# Pentair pool — Key Facts by Area

> Read only the section for the area you are about to touch. Indexed from `## Key Facts` in `ai/context.md`.

## IntelliCenter entities

Integration: HACS **Pentair IntelliCenter** (`joyfulhouse/intellicenter`, domain `intellicenter`). As seen on the
maker's own Home Assistant (2026-11-18):

- Entity ids have **no common prefix** (`switch.pool`, `light.lights`, `sensor.air_sensor`): the plugin can't find
  them by name. The person picks them in the inspector. Each has `OBJNAM` / `OBJTYPE` attributes (`BODY/POOL`,
  `BODY/SPA`, `CIRCUIT/LIGHT`, `PUMP/SINGLE`, `SENSE/POOL`) that tell the kinds apart
- Bodies: `water_heater.pool` / `water_heater.spa`. `current_temperature`, `temperature` (setpoint), `min_temp` /
  `max_temp`, `operation_list` (e.g. `off`, `Gas Heater`, `Solar Heater`, `Solar Pref`), `operation_mode`,
  `temperature_unit`. Setpoint: `water_heater.set_temperature`; heat source: `water_heater.set_operation_mode`
- Body on/off is a **switch** (`switch.pool`, `switch.spa`) with the same `OBJNAM` as the water_heater
- Last temperature while off: `sensor.pool_last_temp` / `sensor.spa_last_temp`. Setpoint mirror:
  `sensor.*_desired_temp`
- Heaters running: `binary_sensor.gas_heater`, `binary_sensor.solar_heater`. Freeze: `binary_sensor.freeze`
- Pump: `binary_sensor.<pump>` running, plus `sensor.<pump>_rpm`, `_power`, `_gpm`
- Features: `switch.cleaner`, etc. Lights: `light.lights` (this one is on/off only, `supported_color_modes: [onoff]`)
- IntelliChlor: `sensor.intellichlor_1_salt` (ppm), `number.intellichlor_1_output_pool` / `_spa` (%),
  `switch.intellichlor_1_superchlorinate`
- Air: `sensor.air_sensor`. Solar: `sensor.solar_sensor_1`. Water: `sensor.water_sensor_1`
- No `translation_key` on these entities; only `sensor.air_sensor` has a device class (`temperature`)
- **Fill from a device doesn't work on the maker's install.** The app's `entityFits` (Tessera
  `web/src/model/plugins.ts`) matches a word only as the end of the id **after an underscore** (`_pool`), or as a
  translation key. Bare ids like `switch.pool` never match, so only `air` fits and a device needs at least 2. It
  works where ids carry the device name (`switch.backyard_pool`). Options with no `matches`/`device_class`
  (the features) are never filled from a device

## Full-page tile

- A tile that takes only the whole page: `sizes: { full: true }` (plugin API **0.25**). Tessera's **release** already
  has it: the latest GitHub release `screens-v0.4.98` (2026-11-17, firmware 0.61.0) has `PLUGIN_API_MINOR = 28` in
  `components/smart_display/plugin_api.h` (checked at the tag 2026-11-18). To re-check: that file in
  `../core-code/homeassistant_espscreen`, and the latest `screens-v*` tag
- Even after the 2026-11-18 update, the plugins repo's `AGENTS.md` says "0.28 on dev; the release has 0.24". The
  release half is **stale**. Trust `plugin_api.h` at the release tag
- `full: true` beside `min`/`max` offers the whole page as well as smaller sizes
- A tile takes at most **24 options** from API 0.26 (12 before), all together at most 1280 bytes of JSON. 0.26 also
  brought `from_device: true` (Fill from a device), `matches` / `device_class` on entity options, `group`, `optional`
- The real cap on entities is the tile's **data: about 2.6 KB** on the wire (attribute texts cut at 48 B). Over it,
  `on_state` gets `{"wait": "too_large"}` alone. Request only the attributes drawn
- Icons that exist: `pool`, `bathtub`, `thermometer`, `fire`, `weather-sunny`, `lightbulb`, `power`, `robot-vacuum`,
  `minus`, `plus`, `snowflake`, `alert-circle`, `water-off`. **No** `hot-tub` or `pump`. The list is
  `homeassistant_espscreen/screen_manager/app/tile_icons.py`
- `memory` per tile is at most 16384 bytes
- `store_image.py` only draws the 10" from tile grids (`span` NxM), so a `full`-only tile gets the icon layout, and
  the icon hides the CYD. Instead, run the tool's `picture()` with `('first', theme)` shots for all three screens
  `--from .preview` (2026-11-24, 001 plan log). The plugins repo reports plugin API 0.29 as of 2026-11-24

## Drawing cost on the 7-inch (2026-11-30)

- A pressed tile is drawn again whole (its pressed colour). On a **whole-page** tile with any dial on it (40 mm, 26 mm,
  even a thin square-ended ring) that took the 7" ~700-750 ms: LVGL saw every tap as a hold and the page got no taps.
  On 0.63.0 the whole page without the dial took every tap; at 3x3 a 26 mm dial is fine. Hence: the tile's dial only
  shows (none at whole page), and the dial a finger drags lives on the body card (`BodyCard`). On the screen (3x3,
  0.69.0): card opens, drag sends on release, its paints take 20-29 ms.
- **Whole page on 0.69.0 (2026-12-01): mixed evidence.** One log: six presses, no `tap at`, no `let go`, cause not
  found (the tile did flash). A later log: six presses with `let go ~660 ms`, tile not confirmed. The user then tested
  and judged the redraw delay fixed; no log of a working whole page was taken. Not shown: that other plugins' whole-page
  tiles fail (the one tried was Ora, a screensaver).
- Touch dead everywhere after a restart on the 7B, display fine: the suspect is GT911 at boot (Tessera issue 257, open;
  the fix is ESPHome 15021). Tell them apart: no `press x=` lines at all = the chip; presses but no taps = not the chip.
- Never set an LVGL style in a paint path without comparing first (`style_color`/`style_num` in pool_page.cpp; Tessera's
  `ui::set_*` already compare): each set redraws the object, a border width lays the page out again. Painting the page
  went from ~60 ms to ~18 ms.
- The screen's own log shows it: `let go N ms after LVGL heard the press` above ~400 ms means the screen is too busy.

## Tessera app faults

- Fill from a device fills only salt and chlorinator output: the app's `entityFits` needs `_<word>` at the id's end,
  and IntelliCenter ids are bare (`water_heater.pool`, `binary_sensor.freeze`); both heater slots get `gas_heater`.
  Fix is the app's (match a whole object_id; an `integrations:` filter on entity options). No plugin workaround, by
  choice. Write-ups for the maintainer (this, the integration filter) are on hold
- App inspector: a text option (Label 1-4) typed but not yet saved (saves on Enter/blur) is wiped when the option list
  redraws on an entity update (`PluginOptions.vue`, one-way `:value`). Workaround: press Enter or Tab right after
  typing. Also for the on-hold write-ups
