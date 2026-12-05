# Pentair pool — Product Specification
**Version 1.0**

> **How to use this file:**
> This document defines WHAT the app does. It should remain stable as the app grows.
> When major new capabilities are added, version and changelog this document — don't silently overwrite it.
> Do NOT include frameworks, infrastructure, or implementation details here. Those belong in blueprint.md.

---

## 1. App Overview

Pentair pool is a Tessera plugin that gives a Pentair IntelliCenter pool its own **full page** on a Tessera screen. You
can see the pool and spa at a glance (water and air temperatures, what is running, whether it is heating, chemistry),
and control the equipment from there: turn the pool or spa on, set the heat, pick the heat source, and run the lights,
cleaner and other features. Today that takes the Pentair app on a phone or a Home Assistant dashboard. This puts it on
the screen by the back door.

---

## 2. User Personas

**Primary user:** A homeowner with a Pentair IntelliCenter pool, usually with a spa, who already runs Home Assistant
with the **Pentair IntelliCenter** integration (HACS, `dwradcliffe/intellicenter`) and has a Tessera screen near the
pool or in the kitchen. Today they open the Pentair app or an HA dashboard on their phone to warm the spa, check the
water temperature or turn the lights on for the evening.

**Secondary users:** Other people in the house and guests. They tap the screen without knowing how the system is set
up, and need obvious labels and controls they can't get wrong ("Spa on, heat to 101°").

**Admin / operator:** The person who set up Home Assistant. They set up the page once in the Tessera app, choosing
which pool entities it shows.

---

## 3. Goals & Constraints

### 3.1 Goals
- See the state of the whole pool system on one page, without opening an app
- Do the everyday controls from the screen: pool or spa on or off, the heat setpoint, the heat source, lights, and
  features such as the cleaner
- Always show the equipment's true state, never a state the screen assumed
- Look and behave like the rest of the Tessera screen

### 3.2 Key Constraints

| Constraint | Detail |
|---|---|
| Platform | A Tessera ESP32 touch screen, as a plugin installed from the Tessera app in Home Assistant |
| Integration | Requires the **Pentair IntelliCenter** HACS integration. ScreenLogic, IntelliTouch and EasyTouch are not supported |
| Layout | A **full-page** tile: the plugin owns a whole page of the screen's layout. Built for the **current Tessera release** (0.4.98, plugin API 0.28), which already has full-page plugin tiles (API 0.25). No dev firmware needed |
| Screens | Every Tessera board, from the small CYD up to the 10-inch. On small screens the page shows less detail; it doesn't scroll endlessly |
| Equipment choice | The person picks the page's entities in the tile's inspector. **Fill from a device** picks the IntelliCenter device and fills them in one go. How much one page can show is limited (about 2.6 KB of live data per tile), so the page covers a typical pool, not every possible circuit |
| Units | Uses whatever unit IntelliCenter reports (°F or °C) |

---

## 4. Success Metrics

| Timeframe | Metric | Target |
|---|---|---|
| 1 month | The maker uses the page instead of the Pentair app for daily spa and lights control | Most days; no case of the screen showing the wrong state |
| 1 month | Bench and check pass on every board | `check.py` ok, `preview.py --strict` without warnings |
| 6 months | Listed in the Tessera plugins index and installed by other IntelliCenter owners | Listed; at least a handful of installs; no open "wrong state" bug |

**MVP definition:** A full page with a **Pool** panel and a **Spa** panel. Each shows the water temperature, on or off,
the heat setpoint with − and + controls, the heat source, and whether it is heating now. Below them, a row of
**feature keys** (lights, cleaner and up to a few more circuits), and the air temperature. Chemistry, pump detail and
light colours can wait.

---

## 5. Core User Workflows

### Workflow 1 — Set up the page

1. In Home Assistant, install the Pentair IntelliCenter integration from HACS and check that the pool's entities appear.
2. In the Tessera app, add the **Pentair pool** plugin to a screen. The screen builds once.
3. In **Layout**, add a page and place the **Pool** tile on it: the whole page, or 3 x 2 to 4 x 3 beside other tiles.
4. In the tile's inspector, choose the **Pool** body (its `water_heater`, or for a body no heater serves its
   temperature sensor), the **Spa** body (or none), up to 4 **readings** for the top line (air, solar, salt, …), and up
   to 4 **feature** circuits (`switch` / `light`).
5. The page draws at once with live values.

### Workflow 2 — Warm up the spa

1. Go to the pool page. The spa panel shows "Off · 84°", set to 101°.
2. Tap the spa's on/off control once. No confirm step (see §8).
3. The panel shows "Starting…" until IntelliCenter reports the spa on, then "On · Heating · 84° → 101°".
4. Tap + or − to change the setpoint. The value changes on the screen at once, then is sent to the system.
5. Later the panel shows "On · 101°", and the heating indicator goes out once the water reaches the setpoint.

### Workflow 3 — Lights and features for the evening

1. Tap **Lights** in the feature row. The key shows its pending state, then lit once IntelliCenter confirms.
2. [Later version] Tap and hold **Lights** to pick a colour or show (IntelliBrite / MagicStream effects).

### Workflow 4 — Check on the pool

1. Glance at the page: water temperature for pool and spa (the "last temperature" when the pump is off, marked as
   such), air temperature, and what is running.
2. A warning strip shows when the system is not in a normal state: freeze protection active, or the integration
   offline. (IntelliCenter's Service and Timeout modes have no entity in the integration, so the page can't show them.)

---

## 6. Feature Requirements

### 6.1 Body panels (Pool, Spa)
- The body's own name from IntelliCenter ("Lap Pool", "Hot Tub"), without the controller's name; "Pool" / "Spa"
  without one
- Water temperature, large. When the body is off, show the last known temperature and mark it as such ("Last 69°")
- On/off control for the body
- Heat setpoint with − and +, one degree per tap, within the limits the system reports (on the body's card; the tile's
  dial shows it)
- Heat source: one of what the system offers (for example Off, Gas Heater, Solar Heater, Solar Pref), changed on the
  body's card
- A heating indicator that is lit only while a heater fires for **that** body (its `water_heater` is `on`), so pool
  and spa running at once on their own pumps never both say it wrongly
- A body no heater serves (the integration makes no `water_heater` for it): its temperature and "No heater", with no
  setpoint or heat source
- With no spa chosen, the pool panel uses the space

### 6.2 Feature row
- Up to 4 keys for circuits the person chose: lights, cleaner, blower, waterfall and so on
- Each key shows the circuit's name (from Home Assistant, shortened to fit), on or off, and a pending state while a
  change hasn't been confirmed
- Each key's icon follows its name: a fan for a blower, water for jets, a waterfall, a fountain, a pump, a bulb for
  lights (a screen's own icons where it has them, else the nearest in Tessera's set)

### 6.3 Status
- Up to 4 readings on the top line: air and solar temperatures, salt, chlorinator output, pH, … each with an optional
  short label
- Warning strip: freeze protection, integration unavailable

### 6.4 Pump (v1.1)
- Whether the pump runs and, for a variable-speed pump, its RPM, watts and GPM. Read only

### 6.5 Chemistry (v1.1)
- IntelliChlor: salt level (ppm), output %, Superchlorinate on/off
- IntelliChem, when present: pH and ORP. Read only in this version

### 6.6 Lights (v1.2)
- Colour and show effects for IntelliBrite / MagicStream lights

---

## 7. Non-Functional Requirements

| Requirement | Detail |
|---|---|
| Performance | A tap shows a visual response at once; the confirmed state follows within a few seconds |
| Connectivity | Needs Home Assistant and the IntelliCenter integration to be online; with either away, the page shows the last values greyed out and controls are disabled |
| Data residency | Local only. No cloud service, no data leaves the home |
| Real-time | Live: values update as Home Assistant reports changes (the integration pushes them) |
| Distribution | The Tessera plugins index (main branch), or a GitHub repository added in the Tessera app. Targets the released Tessera, not dev |
| Privacy | No network access of its own; reads and controls only the entities the person chose |
| Auth | None of its own. The screen must be allowed to perform Home Assistant actions (the ESPHome integration's option) |

---

## 8. Error Handling & Edge Cases

- **Integration offline / entity unavailable:** the panel shows "Unavailable" and greys out, and its controls do
  nothing. The page never shows a guessed state
- **A command that doesn't take:** the key or panel shows its pending state for at most 10 seconds, then
  goes back to the real state and shows a short "Didn't respond"
- **Equipment that starts a pump or a heater:** turning a body on starts its pump. **Decided: a single tap**, with no
  confirm or press-and-hold, for body on/off, heat source and feature keys alike. Accidental taps are guarded by
  honest state instead: the control shows its pending state at once, then what IntelliCenter reports, so a stray tap
  is visible and undone with a second tap. Keys are large and spaced so a tap doesn't hit a neighbour
- **Shared pool/spa equipment:** on systems where pool and spa share the pump, turning the spa on turns the pool off.
  The page shows what IntelliCenter reports and never assumes both are on
- **Freeze protection:** when it's active, IntelliCenter may run equipment on its own. The page shows that it's running
  and why, and doesn't fight it
- **Setpoint limits:** − and + stop at the system's minimum and maximum
- **Missing equipment:** no spa, no chlorinator, no feature circuits chosen. Those parts are hidden, not left empty
- **A body without a heater:** its temperature and "No heater"; the page never sends a heater action toward it
- **Small screens:** less important detail (heat source, the last-temperature label) gives way first. Controls stay at
  least a finger's width

---

## 9. Out of Scope (for this version)

- Other Pentair controllers (ScreenLogic, IntelliTouch, EasyTouch) and other brands
- Schedules: viewing or editing IntelliCenter schedules
- Changing chemistry setpoints (pH/ORP targets), calibration, IntelliChlor output from the screen (shown only)
- Pool cover control (it can hurt someone if it moves unseen). Revisit with a confirm flow
- UltraTemp heat-pump cooling and presets (the integration makes no `climate` entity: UltraTemp is one more heat
  source in the list)
- IntelliCenter's Service and Timeout modes (no entity to read them from)
- Vacation mode, manual-operation priority and other system configuration switches
- Light colour sync (`intellicenter.color_sync`, about 96 s and rare)
- Smaller tiles (a 1x1 or 2x1 "pool temp" tile) and a top-bar item. Strong candidates for a later version
- History and charts of temperature or chemistry

---

## 10. Changelog

| Version | Date | Summary |
|---|---|---|
| 1.0 | 2026-11-18 | Initial specification. Decided: single tap for body on/off, 4 feature keys, 10 s pending timeout, full page on the current Tessera release |
| 1.1 | 2026-12-05 | Matched to the integration as it is (enhancement 002): heating per body from its `water_heater`, bodies without a heater, owners' body names, feature icons by name, up to 4 readings, tile sizes 3 x 2 to 4 x 3; the Service/Timeout warning and `climate` dropped (no such entities) |
