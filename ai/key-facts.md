# Pentair pool — Key Facts by Area

> Read only the section for the area you are about to touch. Indexed from `## Key Facts` in `ai/context.md`.

## IntelliCenter entities

Integration: **Pentair IntelliCenter** `dwradcliffe/intellicenter` **v2.0.0**, domain `intellicenter`, installed on the
maker's HA as a **custom** Marketplace repository (not in the default catalog: it is added by URL). Earlier notes said
`joyfulhouse/intellicenter`; that was wrong. Read in full 2026-12-03 (commit `dda2983`); the whole map of what it makes
and the plugin's gaps is [`002-intellicenter-coverage/research.md`](enhancements/002-intellicenter-coverage/research.md).

- Every entity has `OBJNAM` and `OBJTYPE` (`BODY/POOL`, `BODY/SPA`, `CIRCUIT/LIGHT`, `HEATER/GENERIC`, `PUMP/SPEED`…)
  and `Status`. Entity names are the IntelliCenter object's own name (`sname`); ids are bare (`switch.pool`). On the
  maker's HA the friendly names carry the controller's name ("Backyard Pool"): `trim_names` handles both
- **Bodies** (one per BODY object; names are the owner's, and there can be more than Pool and Spa): `switch.<body>`
  (on/off, attrs `VOL`, `HEATER`, `HTMODE`), `sensor.<body>_last_temp`, `sensor.<body>_desired_temp`, and
  `water_heater.<body>` **only when a heater serves that body** (a heaterless body has no water_heater)
- `water_heater` state: `off` (body off, or heater "off"), `idle` (heater chosen, not firing), `on` (**heating now**,
  `HTMODE` > 0). `current_temperature` = last temp (also while off), `temperature` = setpoint, sent as a whole number.
  `operation_list` = `off` + the heaters' own names in UI order; `operation_mode` = the chosen heater's name.
  `water_heater.turn_on/turn_off` exist (turn_on picks `LAST_HEATER`). Code says min 40 °F / 5 °C, max 104 / 40, but
  HA reports `min_temp: 4` on the maker's install (2026-12-03): don't trust `min_temp`
- **Heaters**: `binary_sensor.<heater>` on while it fires for any body it serves (`OBJTYPE` `HEATER/GENERIC`, `SOLAR`,
  `ULTRA`, `HEATER`)
- **Circuits**: `light.<x>` for lights (subtypes LIGHT, INTELLI, GLOW, GLOWT, MAGIC2…) and light shows (light groups):
  colour mode `onoff`; IntelliBrite/MagicStream/GloBrite add `effect_list` (Party Mode, Caribbean, Sunset, Romance,
  American, Royal, White, Red, Blue, Green, Magenta) via `light.turn_on` `effect`, current colour in `USE`.
  `switch.<x>` for circuits marked **Featured** and for circuit groups; a circuit not featured gets no entity
- **Freeze**: `binary_sensor.freeze` (circuit subtype FRZ). **Vacation mode**: `switch.vacation_mode`, disabled by
  default. **Schedules**: `binary_sensor.<sched>_schedule`, disabled by default. No entity for Service/Timeout mode
- **Pumps**: `binary_sensor.<pump>` (on = status 10); `sensor.<pump>_power` (W, rounded to 25), `_rpm`, `_gpm` where
  the pump has them
- **Temperature sensors** (SENSE: air, solar, water): `sensor.<name>`, device class temperature, system unit
- **IntelliChlor**: `sensor.<chlor>_salt` (ppm), `number.<chlor>_output_<body>` (%, 0-100 settable via
  `number.set_value`), `switch.<chlor>_superchlorinate`. **IntelliChem**: `sensor.<chem>_ph` (unit "pH"), `_orp` (mV),
  `_water_quality` (saturation index, no unit, can be negative), `_ph_tank_level`, `_orp_tank_level` (no unit)
- **Covers**: `cover.<x>` open/close (EXTINSTR/COVER). **No `climate`, `select` or `button` entities**: UltraTemp shows
  only as one more heater in `operation_list`
- When the controller drops, every entity goes `unavailable` together
- **Fill from a device barely works on the maker's install.** The app's `entityFits` (Tessera
  `web/src/model/plugins.ts`) matches a word only as the end of the id **after an underscore** (`_pool`), or as a
  translation key. Bare ids (`switch.pool`, `water_heater.pool`, `binary_sensor.freeze`) never match, nor do
  `sensor.air_sensor` and `sensor.solar_sensor_1`. Checked 2026-12-04 against the 26 real entities: it fills only
  salt, chlorinator output, and both heater slots with the gas heater. It works where ids carry the device name
  (`switch.backyard_pool`). Options with no `matches`/`device_class` (the features) are never filled from a device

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
  `minus`, `plus`, `snowflake`, `alert-circle`, `water-off`. **No** `hot-tub` or `pump` in the fixed set. The list is
  `homeassistant_espscreen/screen_manager/app/tile_icons.py`
- **A screen's own icons** (Tessera `docs/ICONS.md`, found 2026-12-04): a person can add icons per screen in the editor,
  Screen settings, Icons, up to 500 in all, only on boards with more than 4 MB of flash. They go into the same icon
  fonts a plugin draws from. The plugin rules say "Icons from Tessera's set only. Another codepoint shows as
  nothing" (FIRMWARE_API.md), but `ui::covers(ui::icon(cp), Font::ICON_SMALL)` (plugin API 0.9, in `plugin_api.h`)
  says whether the screen's font has it. 0.2.2 uses it: the spa shows `hot-tub` (F0828) where the screen took it,
  `bathtub` (F1818) elsewhere. Seen on the 7" 2026-12-05 after adding `hot-tub` there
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
- 0.2.0 (2026-12-03) adds to each tile dial an `lv_scale` (ticks up to the water) and a short `lv_arc` (the water's
  bar). Unmeasured on the 7": if 3x3 taps start to be lost, these are the first suspects. `lv_scale` is in the firmware
  (the climate card uses it); the plugin guards it with `#if LV_USE_SCALE`
- 0.2.1 (2026-12-04): the whole page has its dial again, and every tile's dial is as large as its panel
  (`place_dial`, `d = min(w, h)`). On the 7" taps land with the large dials, whole page and 3x3. If taps are lost later,
  cap `d` again
- The screen's own log shows it: `let go N ms after LVGL heard the press` above ~400 ms means the screen is too busy.
- **Bench warnings from Tessera's card header (2026-12-04, Tessera main `f49542e`):** the body card's back arrow and
  title now stand on a white bar, and the bench flags them as `overlap[󰁍][a block]` and `overlap[<title>][a block]`:
  30 warnings on 5 screens, the same without any plugin change. The plugin draws nothing there (the card draws only in
  `c.parent`). Not ours; `--strict` stays at those warnings until Tessera fixes its bench or header

## Tessera app faults

Checked 2026-12-04 against Tessera main (`dc55e8c`) and the maker's real entities. The 0.2.x redesign did not touch
the tile's options, so neither depends on it.

- Fill from a device, two separate things (details in "IntelliCenter entities" above):
  - **Bare ids never match** (`_<word>` at the id's end is required). A design limit of the app, not a bug: it keeps a
    word from matching inside another. A fix would be the app's: also match a whole object_id, or an
    `integrations:` filter on entity options
  - **Two options can get the same entity**: `deviceFills` gives each option its own pick, so Heater 1 and Heater 2
    both get `binary_sensor.gas_heater`. A real app bug that would hit any plugin with two alike options
  - No plugin workaround, by choice. Write-ups for the maintainer are on hold
- Fixed: the inspector no longer wipes a Label typed but not yet saved when the option list redraws (`PluginOptions.vue`
  keeps a draft until the field is left). Confirmed by the user in the app 2026-12-04
