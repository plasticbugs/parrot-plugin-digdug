#!/bin/sh
# test/dd/compare.sh -- the plugin's board, picture and WSG writes against
# MAME 0.288, frame by frame (tools/mame-compare). MAME runs headless.
#
#   DIGDUG_ZIP=path/to/digdug.zip test/dd/compare.sh [FRAMES] [SCRIPT] [PIXEVERY]
#
# DD_DSW="d9 24" sets the DIP switches (DSWA DSWB in hex, as MAME's ports
# read them; MAME's defaults are 99 24): the model gets them with -dsw,
# MAME through a cfg file, as if set in its menu.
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
cfg= dsw=
if [ -n "${DD_DSW:-}" ]; then
    # shellcheck disable=SC2086
    set -- $DD_DSW
    a=$((0x$1)) b=$((0x$2))
    # each switch as MAME's cfg keeps a change made in its menu: mask, MAME's default, the value
    cfg=$work/digdug.cfg
    {
        echo '<?xml version="1.0"?>'
        echo '<mameconfig version="10"><system name="digdug"><input>'
        for f in "DSWA 7 1" "DSWA 56 24" "DSWA 192 128" "DSWB 3 0" "DSWB 4 4" "DSWB 8 0" "DSWB 16 0" "DSWB 32 32" "DSWB 192 0"; do
            # shellcheck disable=SC2086
            set -- $f
            v=$a; [ "$1" = DSWB ] && v=$b
            echo "<port tag=\":$1\" type=\"DIPSWITCH\" mask=\"$2\" defvalue=\"$3\" value=\"$((v & $2))\" />"
        done
        echo '</input></system></mameconfig>'
    } > "$cfg"
    dsw="-dsw $DD_DSW"
fi
"$mc/mame-dump.sh" "$here/digdug.desc" "$work/mame" -roms "$zip" -frames "$frames" -script "$script" \
    -pixevery "$every" -wav "$work/mame/mame.wav" ${cfg:+-cfg "$cfg"} > "$work/mame.log" 2>&1 || { tail "$work/mame.log"; exit 1; }
# shellcheck disable=SC2086
"$work/ddhost" "$zip" "$work/model" -frames "$frames" -script "$script" -pixevery "$every" $dsw 2> "$work/model.log"
cat "$work/model.log"
python3 -I "$mc/compare.py" "$here/digdug.desc" "$work/mame/mame.dump" "$work/model/model.dump" \
    "$work/mame/mame.pix" "$work/model/model.pix" --taps "$work/mame/mame.taps" "$work/model/model.taps" --strict
