# Changelog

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
