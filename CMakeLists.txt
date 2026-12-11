# Dig Dug: Namco's 1982 arcade game, run from your own MAME set.
#
#   cmake -B build -G Ninja -DPICO_SDK_PATH=$HOME/pico-sdk
#   ninja -C build                     -> build/DIGDUG.CVP
#
# and copy the .CVP into the card's /PLUGINS/ARCADE folder, and digdug.zip
# into /DIGDUG (README.md). Made by tools/new-plugin.py.
cmake_minimum_required(VERSION 3.13)
include(cmake/parrotcart.cmake)
project(dig_dug C CXX ASM)
parrotcart_init()

# The same source makes the same file, whenever and wherever it's built (your
# Mac today, GitHub's release build tomorrow): __DATE__ and __TIME__ come from
# SOURCE_DATE_EPOCH, fixed here (2026-11-29).
set(BUILD_EPOCH 1795910400)
set(CMAKE_C_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})
set(CMAKE_CXX_COMPILER_LAUNCHER ${CMAKE_COMMAND} -E env SOURCE_DATE_EPOCH=${BUILD_EPOCH})

add_executable(dig_dug src/main.c src/ddgame.c src/ddroms.c src/ddsnd.c)
# The board and the picture's hot parts are built for speed (and kept in
# RAM by their .time_critical sections); the rest as the SDK builds it.
set(HOT src/ddboard.c src/ddvideo.c src/ddcv.c src/ddnamco.c ${PARROTCART_DIR}/lib/wsg/wsg.c)
target_sources(dig_dug PRIVATE ${HOT}
    ${PARROTCART_DIR}/lib/resnet/resnet.c
    ${PARROTCART_DIR}/lib/arcade/arclist.c ${PARROTCART_DIR}/lib/arcade/arcdac.c
    ${PARROTCART_DIR}/lib/arcade/arcscreen.c ${PARROTCART_DIR}/lib/arcade/arcroms.c
    ${PARROTCART_DIR}/lib/dips/dips.c ${PARROTCART_DIR}/lib/dips/dipscard.c
    ${PARROTCART_SDK}/sdk/swzip.c)
set_source_files_properties(${HOT} PROPERTIES COMPILE_OPTIONS "-O3;-fno-data-sections")
target_include_directories(dig_dug PRIVATE src)
target_compile_definitions(dig_dug PRIVATE Z80_COMPACT=1)
# Lists back to back, with samples; controller 2 read too (player 2 can
# use it on their turn)
parrotcart_frames(dig_dug BACK_TO_BACK CONTROLLER2)

# The features (docs/features.md). Each one links its code, sets up the
# USB port with only what it needs, and puts its flag in the .CVP's USES:
#   PADS KEYBOARD MOUSE MIDI_IN   the USB port as a host, through a powered hub
#   MIDI_OUT                      the USB port as a MIDI device, on a computer
#   PSRAM                         the 8 MB PSRAM
#   CARD                          the card: files and saves (a plugin with
#                                 OPENS needs it to read its file)
# To add one later, add its word here and its code to src/main.c.
cvcart_features(dig_dug PADS CARD)
# The USB code at -Os: with the USB pad fix (TinyUSB's RP2 host driver polls
# every interrupt endpoint in software, and the Xbox pads) the plugin no
# longer fit below the launch block at -O3. Only core 0 runs it.
file(GLOB_RECURSE usb_os ${PICO_TINYUSB_PATH}/src/*.c)
foreach(f cvpad.c swpro.c sw2pro.c cvpadtab.c hidpad.c xinput.c cvusb.c)
    list(APPEND usb_os ${PARROTCART_SDK}/sdk/${f})
endforeach()
set_property(SOURCE ${usb_os} APPEND PROPERTY COMPILE_OPTIONS -Os)

# The plugin (docs/plugin-rules.md): the ID is yours for good; the version
# is the release's tag without its v.
cvcart_plugin(dig_dug ID parrotcart.digdug NAME "Dig Dug" VERSION 0.1.8 BY "Parrot Cart"
              ICON src/icon.txt README CART-README.md FILE DIGDUG.CVP
              NEEDS /ARCADE/digdug.zip USES dips)
