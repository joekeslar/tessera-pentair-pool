# Changelog

## 0.2.2
- The spa shows the hot tub icon on a screen that has it among its own icons (Screen settings, Icons); elsewhere it
  keeps the bathtub.

## 0.2.1
- The whole-page tile shows the dial too, and on every tile the dial is as large as its panel allows.

## 0.2.0
- The tile shows, the card sets: the tile no longer has − / + or the heat source. Its dial shows the set temperature
  and the water's, with "Set 90°" under the temperature; tap the dial or the name to open the card and change them.
- The water's temperature on the dial is a bar across the ring, with small lines leading up to it.
- While a heater runs for a body, a red flame and "Heating" show in its dial; nothing shows while it doesn't. The body
  keeps its own icon.
- The readings on the top line are spread across the tile.
- Dark theme: the line between Pool and Spa now takes the dark colour.

## 0.1.0
- First version: a page for a Pentair IntelliCenter pool and spa, through the Pentair IntelliCenter integration from
  the Marketplace (formerly HACS). Not tested with the Pentair ScreenLogic integration.
- Pool and spa: the water temperature, the set temperature with − and +, On/Off, the heat source, and a flame while
  heating.
- A card for each body, opened by a tap on its temperature: a large dial you drag to set the temperature, with its
  keys. The tile shows a smaller dial to look at where it has room, and none when it is the whole page.
- Up to four feature keys for lights and circuits.
- The tile takes the whole page or 3 x 2 to 4 x 3 of the grid.
- A top line with up to four readings you choose (air and solar temperatures, salt, chlorinator output, pH), each
  with an optional label, and warnings for freeze protection and unavailable equipment.
- A tapped key shows pending until Home Assistant confirms. After 10 seconds without an answer the page says
  "Didn't respond".
