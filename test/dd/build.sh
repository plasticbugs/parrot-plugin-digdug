#!/bin/sh
# test/dd/build.sh OUT [cc flags...] -- builds test/dd/ddhost.c with the
# plugin's board, picture and sound (src/) for the Mac, as OUT.
set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/../.." && pwd)
out=$1; shift
cc=${CC:-cc}
# shellcheck disable=SC2086
$cc -std=c11 -O2 -g -Wall -Wextra -Wno-missing-field-initializers -DDD_TRACE -DARC_ROMS_NO_CARD -DCVF_CTRL2 \
    -I"$top/src" -I"$top/lib" -I"$top/tools/mame-compare" -I"$top/sdk/firmware/revc/sdk" "$@" \
    "$here/ddhost.c" "$top/src/ddboard.c" "$top/src/ddvideo.c" "$top/src/ddroms.c" "$top/src/ddsnd.c" "$top/src/ddcv.c" \
    "$top/lib/namco/namco.c" "$top/lib/wsg/wsg.c" "$top/lib/resnet/resnet.c" \
    "$top/lib/arcade/arcroms.c" "$top/lib/arcade/arcscreen.c" "$top/lib/arcade/arclist.c" \
    "$top/sdk/firmware/revc/sdk/cvscale.c" "$top/sdk/firmware/revc/sdk/swzip.c" -lm -o "$out"
