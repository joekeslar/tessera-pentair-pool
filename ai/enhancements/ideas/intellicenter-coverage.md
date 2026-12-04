# Idea: cover the whole IntelliCenter integration

**Why:** the plugin was shaped on the maker's own pool. The integration (`dwradcliffe/intellicenter` v2.0.0, read in
full 2026-12-03, commit `dda2983`) makes more kinds of entity and more shapes of pool than that one. Other owners will
have pools without heaters, more heaters, other body names, IntelliChem, pumps and light shows. The entity details are in
[`key-facts.md` → IntelliCenter entities](../../key-facts.md#intellicenter-entities).

## What the integration makes, and what the plugin does with it

| Integration makes | Plugin today | Gap |
|---|---|---|
| `switch.<body>` per body | Pool/Spa on/off | Names fixed to "Pool"/"Spa" (see 3) |
| `water_heater.<body>`, **only if a heater serves it** | Required for the temperature | **Heaterless body shows "-- Unavailable"** (1) |
| `water_heater` state `off` / `idle` / `on` (heating now) | Not read; heating comes from heater_1/2 sensors | Wrong body can show "Heating" (2) |
| `operation_list`: `off` + every heater serving the body | Up to 6 kept | 7+ heaters lose the last ones (rare) |
| `water_heater.turn_on` / `turn_off` (reuses the last heater) | Not used | A plain Heat on/off key is possible (design) |
| `sensor.<body>_last_temp`, `_desired_temp` | Not used | The temperature for a heaterless body (1) |
| `binary_sensor.<heater>` | heater_1/2 options | Not needed once (2) is done |
| `light.<x>` lights and light shows, `effect_list` on IntelliBrite / MagicStream / GloBrite | On/off as feature keys | Colours: spec §6.6, v1.2 (needs `light.turn_on` with `effect`, and the `effect` attribute) |
| `switch.<x>` featured circuits, circuit groups, superchlorinate | Feature keys | Icon is only light / cleaner / power; a blower, waterfall or group gets "power" |
| `binary_sensor.freeze` | Warning strip | — |
| `switch.vacation_mode`, schedule binary sensors (both disabled by default) | — | Out of scope (spec §9); vacation mode could be a warning |
| `binary_sensor.<pump>`, `sensor.<pump>_power` / `_rpm` / `_gpm` | rpm/W/gpm as readings | A pump's running state can't be a reading (readings take `sensor`, `number` only) |
| Temperature sensors (air, solar, water) | Readings | — |
| IntelliChlor salt, output % per body (`number`), superchlorinate | Readings; superchlorinate as a feature | Setting output is out of scope (spec §9) |
| IntelliChem pH, ORP (mV), water quality (no unit, can be negative), tank levels (no unit) | Readings | A unitless reading shows a bare number: needs its label |
| `cover.<x>` | — | Out of scope (spec §9, safety) |
| No `climate`, `select`, `button`; no Service/Timeout mode entity | Spec §6.3 and §8 promise a Service/Timeout warning; §9 names `climate` entities | The spec is wrong there: no entity to read it from |

## Gaps, by weight

1. **A body without a heater.** The integration makes no `water_heater` for it, so the plugin has no temperature and
   the panel says "Unavailable" in alert red. Read the temperature from `sensor.<body>_last_temp` (a new option per
   body, or accept a `sensor` in the body option) and hide Set and the heat source when there is no heater.
2. **Heating from the water_heater's state.** `on` means a heater is firing *for that body*; `idle` means heat is set
   but not firing. Today any chosen heater running marks every running body as heating, which is wrong on a system
   where pool and spa run at once on their own pumps. Reading the state makes heater_1/2 unneeded (drop them or keep
   them optional) and frees data budget.
3. **Bodies named by the owner.** IntelliCenter names bodies freely and may have more than two (or two pools). The
   panels say "Pool"/"Spa" from the translations. Show the entity's own name (trimmed like the features), with
   Pool/Spa only as fallback, and say "Body 1"/"Body 2" in the inspector if that reads better.
4. **Feature icons by kind.** Without `OBJTYPE` in the data (budget), go by name: blower, waterfall, spillway, jets,
   bubbler, fountain. Or ask for `OBJTYPE` on features only.
5. **Spec fixes.** Drop the Service/Timeout warning and the `climate` line; add heaterless bodies and own body names.
6. **Bench.** Add a `preview.yaml` example with a heaterless pool, three heaters and IntelliChem readings.

Later, already in the spec: light colours (§6.6), pump detail (§6.4).

## Fits with the redesign

**Built in 0.2.0 (2026-12-03):** the tile/card split, the tick with small lines, the red Heating, the spread
readings and the dark divider. Still open from this file: gaps 1-6 (heaterless body, heating from the water_heater's
state, own names, feature icons, spec, bench example).

Items 1-3 change what a panel shows, so they are folded into the redesign mockup
([`ai/design/mockup.html`](../../design/mockup.html), setups "Both running", "Pool without heater", "Owner's names").
Proposed there (2026-12-03), not yet built:

- **No heater:** the temperature from `sensor.<body>_last_temp`; the Set row and heat source give way to a muted
  "No heater"; the card has no dial, only the temperature large and On/Off
- **Line under the temperature**, from the water_heater's state and the body's switch: `on` → "Heating" (flame
  icon), body on and `idle` → "Heat idle", body on and heat off → "Running", body off → "Off · last reading"
- **Names:** the entity's own name, the controller's words trimmed as for the features, cut with an ellipsis when
  long; the card's title takes it too. The spa's own icon is `bathtub` until it heats
- The divider in dark uses the theme's line colour (the bug in context.md's Open Issues)
- **Feature keys stay at four** (decided 2026-12-03). The integration makes one candidate per light or light show,
  Featured circuit, circuit group, IntelliChlor (superchlorinate) and vacation mode, so the count depends on the pool.
  The maker's pool has three (lights, cleaner, superchlorinate). A larger system has to choose its four.
- **The tile shows, the card sets** (decided 2026-12-03). The tile loses its − / Set / + row (and the heat source on
  wide tiles). The room goes to a dial that only shows: the setpoint as the filled arc with its knob, the water's
  temperature as the dot, the temperature large inside with "Set 90°" under it. A tap on the dial opens the body's
  card, which keeps the draggable dial, − / +, and the heat source. The four feature keys stay on the tile.
- **The water's temperature on the dial is a tick** (decided 2026-12-03), on the tile and the card: a short `INK` bar
  across the ring, about twice the ring's width, outlined in `CARD` so it reads over the accent; it replaces today's
  small dot. Rejected: a large dot (looks like the knob when the two are close) and filling the arc to the water with
  the rest to the setpoint in `ACCENT_TINT` (too short to see when the two are close). The mockup keeps all four for
  comparison ("Water temperature on the dial").
- **Heating on the tile:** a red flame and "Heating" (`Tone::ALERT`, Home Assistant's red) in the dial's opening while
  the water_heater is `on`; nothing at all otherwise. The body's icon stays its own (no longer turns into the flame).
  A heaterless body has no dial: the temperature large and a muted "No heater".
- Done in 0.2.1 (2026-12-04): the whole page has its dial again, and every tile's dial fills its panel; taps land on
  the 7".
- **Spa icon stays `bathtub`** (decided 2026-12-03). The better glyph, MDI `hot-tub` (F0828, a figure in a tub with
  steam), is not in Tessera's fixed set (`screen_manager/app/tile_icons.py`), and a glyph outside it draws nothing.
  Since 2026-12-04 a person can add `hot-tub` to a screen's own icons (Screen settings, Icons; boards over 4 MB), but
  a plugin can't ask whether a screen has it, and the plugin rules allow only the fixed set (key-facts, "Full-page
  tile"). Revisit if Tessera adds `hot-tub` to the fixed set, or gives plugins a way to ask for an icon with a
  fallback; `bathtub` stays the fallback either way.
- **Header readings spread across the tile** (decided 2026-12-03): up to four, the first at the card's left edge, the
  last at its right, even gaps between; each one `MUTED` label ("Salt 3350 ppm", one colour), the air keeping its
  thermometer. Replaces today's single "·"-joined label (`air_`): one label per reading.
