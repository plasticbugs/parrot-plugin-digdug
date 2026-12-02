# Dig Dug

Namco's 1982 arcade game, played from your own MAME set. Dig through the dirt, pump up the Pookas and Fygars, and drop rocks on them.

## Controls

- Stick: dig and walk, four ways as in the arcade
- Either fire button: the pump
- Keypad * or #: a coin
- Keypad 1: start a one-player game
- Keypad 2: start a two-player game
- Keypad 3 (or a USB pad's Home button): the game's settings, its DIP switches. The stick picks one and changes it, fire or 3 goes back, and 0 puts back the factory's settings. A change starts the game again.
- Two players take turns. Player 2 can play on controller 2.
- USB pad: the d-pad or left stick walks, any face button pumps, minus is a coin and plus starts
- RESET, or both fire buttons and * held for 2 seconds: back to the menu

## What it needs

- MAME's `digdug.zip` (the parent set, rev 2) can go anywhere on the card, as `digdug.zip` or as its loose files. The cart looks for `/ARCADE/digdug.zip` first. If it isn't there, the cart asks you to pick it the first time and remembers where it is. For loose files, pick any one of them. Each ROM is found by its CRC, so their names don't matter. Cart firmware older than 1.11 looks only in `/ARCADE` and `/DIGDUG`.
- The plugin goes in `/PLUGINS/ARCADE`.
- The high scores are kept in `digdug.nv` next to the set, the same file as MAME's `nvram/digdug/earom`, so you can copy yours across either way. Older versions kept them in `/DIGDUG/EAROM`. To keep those scores, copy that file next to the set as `digdug.nv`.
- The settings are kept in `digdug.dip` next to the set, made the first time you change one.
- For game pads, a powered USB hub between them and the cart.

## Credits

- MAME's Dig Dug driver (`galaga.cpp`, `digdug.cpp`), by Nicola Salmoria, BSD 3-Clause: <https://github.com/mamedev/mame>
- MAME's Z80 (Juergen Buchmueller, Andrei I. Holub), MB88xx (Ernesto Corvi), Namco 06XX, 51XX and 53XX (Mike Harris, Aaron Giles), ER-2055 (Aaron Giles), Namco WSG sound (Nicola Salmoria, Aaron Giles), scheduler (Aaron Giles) and resistor networks (Couriersud), in C in the plugin template's `lib/`, BSD 3-Clause: <https://github.com/mamedev/mame>
- Parrot Cart plugin template and SDK, by the Parrot Cart contributors, MIT: <https://github.com/plasticbugs/parrot-plugin-template>
- TinyUSB, by Ha Thach and contributors, MIT: <https://github.com/hathach/tinyusb>
- OGX-Mini's Xbox pad drivers, by wiredOpposite, OpenStickCommunity, Jason Skuby and Ryan Wendland, MIT: <https://github.com/wiredopposite/OGX-Mini>
- Raspberry Pi Pico SDK, BSD 3-Clause: <https://github.com/raspberrypi/pico-sdk>

Dig Dug is a trademark of its owner. This plugin isn't made or approved by them. It has none of the game's ROMs and needs your own.

## License

BSD 3-Clause. Source: <https://github.com/plasticbugs/parrot-plugin-digdug>
