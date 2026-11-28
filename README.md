# Pentair pool

Your Pentair pool and spa on a whole page of your Tessera screen. You can see the water and air temperatures, turn the
pool and spa on and off, set the heat and choose the heat source, and turn on up to four features such as the lights
or the cleaner.

It works through Home Assistant's **Pentair IntelliCenter** integration. It talks to nothing else.

## Before you start

Install the **Pentair IntelliCenter** integration in Home Assistant and connect it to your IntelliCenter. Afterwards
Home Assistant shows entities like these:

| What | Entity |
|---|---|
| The pool's and the spa's heat | `water_heater.pool`, `water_heater.spa` |
| The pool and the spa on and off | `switch.pool`, `switch.spa` |
| Lights and features | `light.lights`, `switch.cleaner`, … |
| Air temperature | `sensor.air_sensor` |
| Freeze protection | `binary_sensor.freeze` |
| Heaters running | `binary_sensor.gas_heater`, `binary_sensor.solar_heater` |

The names come from your IntelliCenter's own names for its bodies and circuits, so yours may differ.

## Set up

1. Add the plugin to a screen in Tessera. The screen builds once.
2. In **Layout**, add a page and place the **Pool** tile from the library's **Plugins** group. It fills the whole
   page.
3. In the tile's inspector, choose the entities:
   - **Pool heater** and **Pool on/off**: the pool's `water_heater` and `switch`.
   - **Spa heater** and **Spa on/off**: the spa's. Leave them empty if you have no spa.
   - **Feature keys**: up to four lights or switches for the keys at the bottom of the page.
   - **Status**: the air temperature, freeze protection, and up to two heater sensors. The page uses the heater
     sensors to show when a body is heating.

   **Fill from a device** may offer nothing for this tile. The IntelliCenter integration names its entities after
   your own circuits (`switch.pool`, `light.lights`), and Tessera can't tell from those names which is which. Choose
   each entity by hand.
4. Save. The page shows **Choose your pool** until a pool or a spa is chosen.

## Using it

- **The dial.** On screens with room for it (the 7- and 10-inch screens, and a page with only the pool), the water
  temperature sits inside a ring. The ring is filled up to the set temperature, a small dot marks the water's temperature
  and a round knob the set temperature. Tap the ring where you want the set temperature to be. The ring starts at 40 %
  of the heater's highest setting (42° on a 104 °F heater); − goes lower.
- **Pool and Spa** each show the water temperature, the set temperature and an **On/Off** key. A flame instead of the
  body's icon means it is heating. When a body is off, its temperature is the last reading and shows grey.
- **− and +** change the set temperature by one degree, within the heater's limits. Several quick taps go to Home
  Assistant as one change.
- **Heat source.** On the 7- and 10-inch screens each body has a key that steps through the integration's heat modes (for
  example off, Gas Heater, Solar Heater, Solar Pref). On smaller screens there is no room for that key: tap the body's
  icon or name instead, and the line under it says what was asked for ("Heat: Gas Heater").
- **Feature keys** turn their light or switch on and off. Their names are the entities' names, without the words they
  all share ("Backyard Lights" and "Backyard Cleaner" become "Lights" and "Cleaner").
- **The top line** shows the air temperature, and a warning while freeze protection is on, when the equipment is
  unavailable, or when a command didn't get through.

A key you tap turns pale blue until Home Assistant reports the change. That takes a few seconds with IntelliCenter. If
nothing comes back within 10 seconds, the key returns to the real state and the top line says **Didn't respond**.

## Good to know

- The page needs Home Assistant. If Home Assistant or the integration is down, the page says so and its keys do
  nothing.
- The page has one size: the whole page. On the 10-inch screen the pool and spa stand side by side. On the 4.3-inch
  portrait screen they are stacked. On the 4-inch square screen and the CYD each body is a row.
- Tried on: the bench pictures of the CYD, the Guition 4-inch square, the Waveshare 4.3-inch portrait, the Waveshare 7-inch and the 10-inch
  JC8012P4A1.
