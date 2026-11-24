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
