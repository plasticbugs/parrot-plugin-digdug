#!/bin/sh
# test/dd/compare.sh -- the plugin's board, picture and WSG writes against
# MAME 0.288, frame by frame (tools/mame-compare). MAME runs headless.
#
#   DIGDUG_ZIP=path/to/digdug.zip test/dd/compare.sh [FRAMES] [SCRIPT] [PIXEVERY]
#
# Defaults: 10800 frames of test/dd/play.txt (a coin, a start, a game
# played), a picture every 30 frames. Everything goes under DD_WORK
# (default $TMPDIR/digdug-compare). No ROM, and nothing made from one, goes
# in the repository.
set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../.." && pwd)
mc=$top/tools/mame-compare
zip=${DIGDUG_ZIP:?DIGDUG_ZIP: the MAME set, digdug.zip}
frames=${1:-10800}
script=${2:-$here/play.txt}
every=${3:-30}
work=${DD_WORK:-${TMPDIR:-/tmp}/digdug-compare}
rm -rf "$work"
mkdir -p "$work/mame" "$work/model"
"$here/build.sh" "$work/ddhost"
"$mc/mame-dump.sh" "$here/digdug.desc" "$work/mame" -roms "$zip" -frames "$frames" -script "$script" \
    -pixevery "$every" -wav "$work/mame/mame.wav" > "$work/mame.log" 2>&1 || { tail "$work/mame.log"; exit 1; }
"$work/ddhost" "$zip" "$work/model" -frames "$frames" -script "$script" -pixevery "$every" 2> "$work/model.log"
cat "$work/model.log"
python3 -I "$mc/compare.py" "$here/digdug.desc" "$work/mame/mame.dump" "$work/model/model.dump" \
    "$work/mame/mame.pix" "$work/model/model.pix" --taps "$work/mame/mame.taps" "$work/model/model.taps" --strict
