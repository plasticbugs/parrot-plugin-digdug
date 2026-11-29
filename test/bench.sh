#!/bin/sh
# test/bench.sh ZIP [LISTS] [armcount.py options] -- test/bench.c on
# tools/armcount's model of the cart's M33: each list's time, the worst,
# and the lists that would be late (docs/testing.md, "Fast enough on the
# cart"). ARM_PY is the Python with armcount's requirements
# (default ~/armcount-venv/bin/python3). BENCH_HOST=1 builds it for this
# computer instead and runs it there (BENCH_SLOW=60 slows its clock to
# about the cart's, for the picture's timing). BENCH_READOUT=1 (with LISTS
# 1503 and --each) sends the pictures drawn after list 1500 as lists
# 1501-1503 of 1000 cycles a picture: those by list 600, from 600 to 900
# and from 900 to 1500 (armcount can't print). BENCH_DEFINES adds
# more -D options (-DDDG_BUDGET_US=14000).
set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/.." && pwd)
zip=${1:?usage: test/bench.sh digdug.zip [LISTS] [armcount options]}
lists=${2:-3600}
shift; [ $# -gt 0 ] && shift
py=${ARM_PY:-$HOME/armcount-venv/bin/python3}
work=${TMPDIR:-/tmp}
# the files and options as CMakeLists.txt builds them: the board, its
# chips and the picture's hot parts with -O3, the rest -O2
files="$here/bench.c $top/src/ddroms.c $top/src/ddgame.c $top/src/ddsnd.c $top/lib/resnet/resnet.c
    $top/lib/arcade/arclist.c $top/lib/arcade/arcdac.c $top/lib/arcade/arcscreen.c $top/lib/arcade/arcroms.c
    $top/sdk/firmware/revc/sdk/swzip.c $top/sdk/firmware/revc/sdk/cvscale.c"
hot="$top/src/ddboard.c $top/src/ddvideo.c $top/src/ddcv.c $top/src/ddnamco.c $top/lib/wsg/wsg.c"
flags="-I$top/src -DARC_ROMS_NO_CARD -DCVF_CTRL2 -DZ80_COMPACT=1${BENCH_READOUT:+ -DBENCH_READOUT} $BENCH_DEFINES"
if [ -n "$BENCH_HOST" ]; then
    # shellcheck disable=SC2086
    "$top/tools/armcount/host.sh" "$work/digdug-bench" $files --hot $hot -- $flags
    BENCH_DATA=$zip BENCH_LISTS=$lists "$work/digdug-bench"
    exit
fi
# shellcheck disable=SC2086
"$top/tools/armcount/build.sh" "$work/digdug-bench$BENCH_TAG.elf" $files --hot $hot -- $flags
"$py" "$top/tools/armcount/armcount.py" "$work/digdug-bench$BENCH_TAG.elf" --load "bench_data=$zip" --lists "$lists" --from 2 "$@"
