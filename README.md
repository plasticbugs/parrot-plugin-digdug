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

## How it differs from the arcade

- The play area is scaled to 3/4 to fit the TV's 192 lines, and the score, high score, lives and round are moved into the side margins at the arcade's size.
- The console shows two colours in each 8-pixel run and has 15 colours. The dirt's bands are dark yellow, light red, medium red and dark red, and the later rounds' grey dirt is grey and black. Text scaled to 3/4 can lose a stroke (PLAYER 1, READY).
- The console shows about 40 pictures a second (the arcade has 60), fewer when much of the screen changes at once. The game itself always runs at full speed, and so does its sound.
- The sound chip is MAME's, cycle for cycle, played through the console's sound chip as samples, about 5,900 a second.
- The DIP switches are MAME's defaults: 3 lives, extra lives at 20,000 and 60,000, 1 coin for 1 credit, easy, continues on. They can't be changed, and there's no cocktail mode or service switch.

## How it works

Everything runs on the cart, one list of the console's video and sound writes at a time:

- `src/ddboard.c`: the board, from MAME 0.288's `galaga.cpp`: three Z80s, the 06XX with the 51XX and 53XX, the ER-2055 EAROM and the 3-voice WSG, on the kit's `lib/z80`, `lib/mb88`, `lib/namco`, `lib/er2055`, `lib/wsg` and `lib/sched`.
- `src/ddnamco.c`: the kit's `lib/namco/namco.c` with one change. The 53XX spends most of its time in a loop reading the DIP switches, and the turns of that loop are taken at once, as `namco.c` already does for the 51XX's wait. It takes the chip from 1.46 ms of each list on the cart to 0.60, and the board still matches MAME.
- `src/ddvideo.c`: the picture, from `digdug.cpp`, drawn turned.
- `src/ddcv.c`: the picture on the console: only the parts that changed, scaled with the SDK's `cvscale34`, and the margins.
- `src/ddsnd.c`: the WSG's output as the lists' samples.
- `src/ddgame.c`: a list's work, with `lib/arcade`. `src/main.c`: the card, the controls and the EAROM.

## Building

```sh
cmake -B build -G Ninja \
  -DPICO_SDK_PATH=$HOME/pico-sdk
ninja -C build
```

That makes `build/DIGDUG.CVP`.

## Tests

None of them need the ROMs in the repository. The ones that play the game take your own set:

- `DIGDUG_ZIP=path/to/digdug.zip test/dd/compare.sh`: the board, the picture and every write to the sound chip, frame by frame, against MAME 0.288 (headless), for 3 minutes of a played game.
- `test/run.sh digdug digdug-play` (with `DIGDUG_ZIP` for the second): the plugin on a model of the console, then its lists on the real frame kernel in MAME.
- `test/run.sh digdug-need digdug-wrong` (with `DIGDUG_ZIP` for the first): the set where the menu found it, in a folder of its own, with the high scores made next to it, and a zip that isn't Dig Dug's set.
- `DIGDUG_ZIP=... DD_DSW="d9 24" test/dd/compare.sh`: the same with the DIP switches set (here 5 lives), MAME given them through a cfg file.
- `test/run.sh digdug-dips` (with `DIGDUG_ZIP`): the settings page on the console's model: 5 lives set and kept in `digdug.dip`, the game started again with them, the same card again with the page left shut, and a card whose page was never opened.
- `test/bench.sh path/to/digdug.zip`: each list's time on a model of the cart's M33 (`tools/armcount`).

Also see `docs/testing.md` and `docs/getting-started.md`.
