# Pentair pool

Your Pentair pool and spa on your Tessera screen. You can see the water and air temperatures, turn the
pool and spa on and off, set the heat and choose the heat source, and turn on up to four features such as the lights
or the cleaner.

It is made for the **Pentair IntelliCenter** integration from Home Assistant's **Marketplace** (formerly HACS)
([dwradcliffe/intellicenter](https://github.com/dwradcliffe/intellicenter)). It talks to nothing else.

> **Not the ScreenLogic integration.** Home Assistant also has a built-in **Pentair ScreenLogic** integration. It is a
> different integration with fewer controls, and this plugin has not been tested with it. Use the IntelliCenter
> integration from the Marketplace.

## Before you start

Install the **Pentair IntelliCenter** integration from the Marketplace and connect it to your IntelliCenter. It is not
in the Marketplace's own list: add `https://github.com/dwradcliffe/intellicenter` as a custom repository of type
Integration, then install it. Not the **Pentair ScreenLogic** integration: see above. Afterwards Home Assistant shows entities
like these:

| What | Entity |
|---|---|
| The pool's and the spa's heat | `water_heater.pool`, `water_heater.spa` |
| The pool and the spa on and off | `switch.pool`, `switch.spa` |
| Lights and features | `light.lights`, `switch.cleaner`, … |
| Readings for the top line | `sensor.air_sensor`, `sensor.solar_sensor_1`, `sensor.intellichlor_1_salt`, `number.intellichlor_1_output_pool`, … |
| Freeze protection | `binary_sensor.freeze` |
| Heaters running | `binary_sensor.gas_heater`, `binary_sensor.solar_heater` |

The names come from your IntelliCenter's own names for its bodies and circuits, so yours may differ.

## Set up

1. Add the plugin to a screen in Tessera. The screen builds once.
2. In **Layout**, add a page and place the **Pool** tile from the library's **Plugins** group. Give it the whole
   page, or 3 x 2 to 4 x 3 beside other tiles.
3. In the tile's inspector, choose the entities:
   - **Pool heater** and **Pool on/off**: the pool's `water_heater` and `switch`.
   - **Spa heater** and **Spa on/off**: the spa's. Leave them empty if you have no spa.
   - **Feature keys**: up to four lights or switches for the keys at the bottom of the page.
   - **Status**:
     - **Reading 1** to **Reading 4**: up to four sensors for the top line, such as the air and solar temperatures,
       the salt level, the chlorinator's output or pH. Each shows in its own unit (78°, 3350 ppm, 75%).
     - **Label 1** to **Label 4**: a short name for each reading, such as Air or Salt. Left empty, the reading uses
       the sensor's own name without your controller's name ("Air Sensor", "IntelliChlor 1 (Salt)"), so a short label
       usually reads better.
     - **Freeze protection**, and up to two **heater** sensors: the page uses the heater sensors to show when a body
       is heating.

   **Fill from a device** may offer nothing for this tile. The IntelliCenter integration names its entities after
   your own circuits (`switch.pool`, `light.lights`), and Tessera can't tell from those names which is which. Choose
   each entity by hand.
4. Save. The page shows **Choose your pool** until a pool or a spa is chosen.

## Using it

- **Pool and Spa** on the tile each show the water temperature, "Set 90°" under it, and an **On/Off** key. When a
  body is off, its temperature is the last reading and shows grey. While a heater runs for a body, a red flame and
  **Heating** show under its temperature; nothing shows while it isn't heating.
- **The dial on the tile.** Where a panel has room (3 x 3 and 4 x 3 on the 7-inch, for example) the temperature sits in
  a dial that only shows: the ring is filled up to the set temperature, with a round knob there, and a dark bar across
  the ring marks the water's temperature, with small lines leading up to it. A tile that fills the whole page shows the
  temperature without a dial, so that its keys answer at once.
- **The body's card.** Tap a body's temperature, dial or name on the tile to open its card: the pool or the spa full
  size, with a large dial. Drag the knob round, or tap the ring, to set the temperature: it is sent when you let go. The
  card also has **−** and **+** (one degree a tap, within the heater's limits; quick taps go to Home Assistant as one
  change), On/Off and the heat source. The ring starts at 40 % of the heater's highest setting (42° on a 104 °F
  heater); − goes lower.
- **Heat source.** On the card, a key steps through the integration's heat modes (for example off, Gas Heater, Solar
  Heater, Solar Pref). On the smallest screens, where a body is one row, the − and + stay on the row and a tap on the
  body's icon or name steps the heat source; the line under it says what was asked for ("Heat: Gas Heater"). There a
  red flame in place of the body's icon means it is heating.
- **Feature keys** turn their light or switch on and off. Their names are the entities' names, without the words they
  all share ("Backyard Lights" and "Backyard Cleaner" become "Lights" and "Cleaner").
- **The top line** shows the readings you chose, in order, spread across the tile ("Air 78°", "Solar 83°", "Salt 3350
  ppm", "Chlorinator 75%"), and a warning while freeze protection is on, when the equipment is unavailable, or when a
  command didn't get through. A reading with no room left is left out: choose fewer readings or shorter labels.

A key you tap turns pale blue until Home Assistant reports the change. That takes a few seconds with IntelliCenter. If
nothing comes back within 10 seconds, the key returns to the real state and the top line says **Didn't respond**.

## Good to know

- The page needs Home Assistant. If Home Assistant or the integration is down, the page says so and its keys do
  nothing.
- The tile takes the whole page, or 3 x 2 to 4 x 3 of the grid beside other tiles. On the 10-inch screen the pool and
  spa stand side by side. On the 4.3-inch portrait screen they are stacked. On the 4-inch square screen and the CYD
  each body is a row. The dial needs a tall tile below the whole page; elsewhere the tile shows the temperature without it,
  and the card always has it.
- On the Waveshare 7-inch, if taps on a whole-page tile are ignored, use 4 x 3 or smaller: a press redraws the whole
  tile, and a slow redraw can turn a tap into a hold.
- If the Waveshare 7-inch ignores every touch after a restart, on every page, the cause may be its touch chip failing to
  start, a [known problem](https://github.com/MaxGramser/homeassistant_espscreen/issues/257) outside this plugin.
  Restart the screen.
- Tried on: a real Waveshare 7-inch at 3 x 3, and the bench pictures of the CYD, the Guition 4-inch square, the Waveshare 4.3-inch portrait, the Waveshare 7-inch and the 10-inch
  JC8012P4A1.
