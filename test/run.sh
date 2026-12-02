#!/bin/sh
# test/run.sh -- everything about the kit that a Mac can check.
#
#   test/run.sh [example ...]      default: the template's plugin and every example
#
# For each plugin:
#   1. its own main.c is built for the Mac and run against models of the
#      console, the card, the pads and the PSRAM (test/host/host.c), with a
#      script of inputs; what it showed, played, sent and wrote is checked
#   2. the lists it sent the console are played to the SDK's real Z80
#      kernel in headless MAME (tools/mame-replay.sh), and MAME's picture
#      must be the model's, pixel for pixel
# and for the card examples, on FAT16, FAT32 and exFAT images made by
# tools/mkcard.sh (hdiutil on a Mac), macOS's own fsck and a mount afterwards.
# On Linux, with dosfstools and mtools, the FAT16 and FAT32 cards in an MBR
# (the ones tools/new-plugin.py's tests make) work too: fsck.fat checks
# them and mtools reads the save. exFAT and GPT images need a Mac, and are
# skipped elsewhere. NO_HDIUTIL=1 takes the Linux way on a Mac.
#
# Output in $TMPDIR/parrotcart-test (pictures: */screen.png).
# NO_MAME=1 skips step 2. Step 2 needs mame, sjasmplus and the ColecoVision
# BIOS, coleco.zip (MAME's name for it), which the kit doesn't have. Put
# coleco.zip in a folder of your own and name that folder in MAME_ROMPATH:
#   MAME_ROMPATH=$HOME/mame/roms test/run.sh
# or put it where MAME already looks: the rompath in its mame.ini, or with
# no mame.ini, a roms folder in the folder you run this from. Without it,
# step 2 is skipped and the script says why.
# What this can't check is the cart itself: USB, the real card, the PSRAM
# chip, timing on the bus. docs/testing.md has the console test plan.
set -e
kit=$(cd "$(dirname "$0")/.." && pwd)
out=${TMPDIR:-/tmp}/parrotcart-test
mkdir -p "$out"
# a name that isn't a test here would run nothing and pass: say so instead
names=$(sed -n 's/^if wanted \([A-Za-z0-9_-]*\);.*/\1/p' "$0" | sort -u)
for want in "$@"; do
    printf '%s\n' "$names" | grep -qx -- "$want" || {
        echo "test/run.sh: no test called \"$want\". The tests:" $names >&2
        exit 2
    }
done
nl='
'
status=0
have_mame=1
[ -n "$NO_MAME" ] && have_mame=0
command -v mame >/dev/null 2>&1 && command -v sjasmplus >/dev/null 2>&1 || have_mame=0
[ $have_mame = 1 ] || echo "(no MAME step: NO_MAME is set, or mame or sjasmplus isn't installed)"
# is the BIOS where MAME looks? (asked headless, as tools/mame-replay.sh runs MAME)
. "$kit/tools/mame/bios.sh"
if [ $have_mame = 1 ] && ! bios_check; then
    have_mame=0
    echo "(no MAME step, so the lists aren't played to the real kernel:"
    printf '%s\n' "$bios_why" | sed 's/^/  /'
    echo "  docs/testing.md has more.)"
fi

# run NAME DIR [build options] [patterns] -- with PC_* in the environment;
# then the log must match each pattern (grep -E). The build options come
# first, as test/host/build.sh and sim/run.sh take them, for a plugin with
# sources outside DIR: --src PATTERN, --vendor PATTERN (someone else's
# code: no UBSan, no warnings), --include DIR, --define NAME[=V]. (sh keeps
# a function's PC_*=... after it returns: they are cleared, so one run's
# script isn't the next's.)
# A frame plugin whose lists run back to back says so in its CMakeLists.txt
# (parrotcart_frames(TARGET BACK_TO_BACK)), or PC_BACK_TO_BACK=1 here: the
# model and the MAME step then check that the console goes straight from
# one list into the next, instead of failing lists longer than a frame.
run() {
    run_one "$@"
    unset PC_SCRIPT PC_END PC_CARD PC_OPEN PC_ID PC_NO_PSRAM PC_NO_LAUNCH PC_BACK_TO_BACK PC_B2B_T PC_B2B_PSG PC_NEED0 PC_NEED1 PC_NEED2 PC_NEED3
}
run_one() {
    name=$1; dir=$2; shift 2
    o=$out/$name
    rm -rf "$o"; mkdir -p "$o"
    printf '%s\n' "$name"
    # the build's options, a line each (so a value keeps its spaces), and no globbing until build.sh
    bopts=
    while [ $# -gt 1 ]; do
        case "$1" in --src|--vendor|--include|--define) bopts="$bopts$1$nl$2$nl"; shift 2 ;; *) break ;; esac
    done
    [ -d "$dir" ] || { echo "  (not here: $dir)"; return 0; }
    set -f; IFS=$nl
    # shellcheck disable=SC2086
    if ! "$kit/test/host/build.sh" "$dir" "$o/run" $bopts 2>"$o/build.log"; then built=0; else built=1; fi
    set +f; IFS=' 	'"$nl"
    if [ $built = 0 ]; then
        echo "  the Mac build FAILED:"; sed 's/^/    /' "$o/build.log" | head -20; status=1
        unset PC_SCRIPT PC_OPEN PC_CARD PC_NO_PSRAM PC_END PC_BACK_TO_BACK PC_B2B_T PC_B2B_PSG PC_NEED0 PC_NEED1 PC_NEED2 PC_NEED3; return 0
    fi
    if grep -v '^ld: warning' "$o/build.log" | grep -q 'warning:'; then echo "  FAIL: warnings:"; grep 'warning:' "$o/build.log" | sed 's/^/    /' | head; status=1; fi
    PC_OUT=$o "$o/run" || status=1
    # (sh keeps a function's VAR=value prefixes set after it: not into the next run)
    unset PC_SCRIPT PC_OPEN PC_CARD PC_NO_PSRAM PC_END PC_BACK_TO_BACK PC_B2B_T PC_B2B_PSG PC_NEED0 PC_NEED1 PC_NEED2 PC_NEED3
    for want in "$@"; do
        grep -Eq -- "$want" "$o/log.txt" || { echo "  FAIL: nothing in $o/log.txt matches: $want"; status=1; }
    done
    python3 -I "$kit/tools/png256.py" check "$o/screen.png" >/dev/null || { echo "  FAIL: screen.png isn't a 256x192 screenshot"; status=1; }
    if [ $have_mame = 1 ]; then
        if "$kit/tools/mame-replay.sh" "$o/lists.bin" "$o" 120 >"$o/mame.log" 2>&1 &&
           python3 -I "$kit/tools/png256.py" same "$o/screen.png" "$o/mame-256x192.png" >>"$o/mame.log" 2>&1; then
            echo "  MAME: the real kernel shows the same picture ($(grep -o '[0-9]* of [0-9]* lists run' "$o/mame.log"))"
            if grep -q 'longer than their TV frame' "$o/mame.log" && ! grep -q 'replay: 0 lists took longer' "$o/mame.log"; then
                echo "  FAIL in MAME: $(grep 'longer than' "$o/mame.log")"; status=1
            fi
            if grep -q 'lists back to back' "$o/mame.log"; then
                if grep -q ' 0 of them followed by a wait' "$o/mame.log"; then
                    echo "  MAME: $(grep -o '[0-9]* lists back to back' "$o/mame.log"), none followed by a wait"
                else echo "  FAIL in MAME: $(grep 'back to back' "$o/mame.log" | sed 's/^replay: //')"; status=1; fi
            fi
        else
            echo "  FAIL in MAME:"; tail -3 "$o/mame.log" | sed 's/^/    /'; status=1
        fi
    fi
}

wanted() { [ -z "$ONLY" ] && return 0; case " $ONLY " in *" $1 "*) return 0 ;; esac; return 1; }
ONLY="$*"

# The card helpers leave the caller's variables alone: each runs in a
# subshell, ( ... ), so the names it uses are its own, and a check that
# fails sets status=1 through its exit code.

# a card image: FILESYSTEM:LAYOUT:NAME -> $out/card-NAME.cdr, from a small
# tree, with more folders if asked (card SPEC /FOLDER ...). FILESYSTEM and
# LAYOUT are hdiutil's names; tools/mkcard.sh makes it (a plugin's own
# cards too: it gives the volume a name, which hdiutil needs when the
# folder's name is longer than 11 characters)
card() (
    fsname=${1%%:*}; rest=${1#*:}; layout=${rest%%:*}; cname=${rest#*:}
    shift
    tree=$out/tree
    rm -rf "$tree" "$out/card-$cname.cdr"
    mkdir -p "$tree/NOTES" "$tree/PLUGINS"
    for d in "$@"; do mkdir -p "$tree$d"; done
    printf 'Hello from the card.\nThis is the first file.\n' > "$tree/A first file.txt"
    i=1; : > "$tree/NOTES/Long story.txt"
    while [ $i -le 60 ]; do echo "Line $i of a story long enough to scroll, and to wrap around the screen's 30 columns." >> "$tree/NOTES/Long story.txt"; i=$((i + 1)); done
    case $fsname in "MS-DOS FAT16") fs=fat16 ;; "MS-DOS FAT32") fs=fat32 ;; *) fs=exfat ;; esac
    case $layout in GPT*) lay=gpt ;; *) lay=mbr ;; esac
    "$kit/tools/mkcard.sh" "$tree" "$out/card-$cname.cdr" $fs $lay
)

# hdiutil detach, again with -force if the disk is busy (Spotlight, or
# another test's attach at the same moment)
detach() { hdiutil detach -quiet "$1" 2>/dev/null || { sleep 1; hdiutil detach -quiet -force "$1"; }; }

# without hdiutil (Linux): the first partition's byte offset in an MBR image
part_offset() { python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(512); print(struct.unpack_from("<I", d, 454)[0] * 512 if d[510:512] == b"\x55\xaa" else 0)' "$1"; }
# (NO_HDIUTIL=1: the Linux way on a Mac too, with Homebrew's dosfstools
# and mtools)
have_hdiutil=0
[ -n "${NO_HDIUTIL:-}" ] || ! command -v hdiutil >/dev/null 2>&1 || have_hdiutil=1
# a card spec only a Mac can make (exFAT, or GPT): say so, and skip it
mac_only() {
    [ $have_hdiutil = 0 ] || return 1
    case $1 in ExFAT:*|*:GPT*) echo "  (skipped on this computer: $1 needs a Mac's hdiutil)"; return 0 ;; esac
    return 1
}

# macOS's opinion of an image the plugin wrote to: fsck (card_fsck NAME FS,
# FS as hdiutil names it: "MS-DOS FAT32", ExFAT)
card_fsck() { fsck_card "$@" || status=1; }
fsck_card() (
    cname=$1; fs=$2
    img=$out/card-$cname.cdr
    if [ $have_hdiutil = 0 ]; then
        # (Linux: fsck.fat on a copy of the partition, as it takes no offset)
        case $fs in ExFAT) echo "  FAIL: an exFAT card needs a Mac's hdiutil"; exit 1 ;; esac
        command -v fsck.fat >/dev/null 2>&1 || { echo "  FAIL: no fsck.fat: install dosfstools (and mtools)"; exit 1; }
        off=$(part_offset "$img")
        dd if="$img" of="$out/fsck-$cname.part" bs=512 skip=$((off / 512)) 2>/dev/null
        fsck_ok=1
        fsck.fat -n "$out/fsck-$cname.part" >"$out/fsck-$cname.log" 2>&1 || { echo "  FAIL: fsck.fat"; fsck_ok=0; }
        rm -f "$out/fsck-$cname.part"
        [ $fsck_ok = 1 ] && [ $# = 2 ] && echo "  fsck.fat: clean"
        [ $fsck_ok = 1 ]
        exit
    fi
    dev=$(hdiutil attach -nomount -readonly "$img" | awk '$1 ~ /s[0-9]+$/ {d = $1} END {print d}')
    whole=${dev%s*}
    fsck_ok=1
    case $fs in ExFAT) fsck_exfat -n "$dev" >"$out/fsck-$cname.log" 2>&1 || { echo "  FAIL: fsck_exfat"; fsck_ok=0; } ;;
                *) fsck_msdos -n "$dev" >"$out/fsck-$cname.log" 2>&1 || { echo "  FAIL: fsck_msdos"; fsck_ok=0; } ;; esac
    detach "$whole"
    [ $fsck_ok = 1 ] && [ $# = 2 ] && echo "  macOS: fsck clean"
    [ $fsck_ok = 1 ]
)

# card_fsck, then the save file's bytes: 512 of them, starting with MAGIC,
# a run count at byte 8 (card_check NAME FS RUNS [/PATH/OF.SAV MAGIC]:
# /SDCARD.SAV and PCSAVE1)
card_check() { check_card "$@" || status=1; }
check_card() (
    cname=$1; fs=$2; runs=$3; save=${4:-/SDCARD.SAV}; magic=${5:-PCSAVE1}
    ok=1
    fsck_card "$cname" "$fs" quiet || ok=0
    img=$out/card-$cname.cdr
    mnt=$out/mnt-$cname
    mkdir -p "$mnt"
    if [ $have_hdiutil = 1 ]; then
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$img"
        file=$mnt$save
    else
        # (Linux: mtools copies the save out, the partition at its byte offset)
        file=$out/save-$cname.bin
        rm -f "$file"
        MTOOLS_SKIP_CHECK=1 mcopy -n -i "$img@@$(part_offset "$img")" "::$save" "$file" 2>/dev/null || true
    fi
    got=$(python3 -I -c 'import struct,sys; d=open(sys.argv[1],"rb").read(); print(len(d), d[:len(sys.argv[2])].decode(), struct.unpack_from("<I", d, 8)[0])' "$file" "$magic" 2>&1) || true
    [ $have_hdiutil = 0 ] || detach "$mnt"
    if [ "$got" = "512 $magic $runs" ]; then echo "  $([ $have_hdiutil = 1 ] && echo macOS || echo fsck.fat): fsck clean, $save is 512 bytes, run $runs"
    else echo "  FAIL: $save on the card: $got (wanted run $runs)"; ok=0; fi
    [ $ok = 1 ]
)

# test/b2b, made wrong on purpose: the model must fail it with PATTERN
# (b2b_fails NAME LIST_T BLANK_WRITES PATTERN [K]: K, its sound as 100
# writes of K bytes), and MAME see the gaps
b2b_fails() {
    o=$out/$1
    rm -rf "$o"; mkdir -p "$o"
    printf '%s\n' "$1"
    "$kit/test/host/build.sh" "$kit/test/b2b" "$o/run" 2>"$o/build.log" || { echo "  the Mac build FAILED"; status=1; return 0; }
    if PC_OUT=$o PC_END=500 PC_BACK_TO_BACK=1 PC_B2B_T=$2 PC_B2B_VB=$3 PC_B2B_PSG=${5:-0} "$o/run" >"$o/out.txt"; then
        echo "  FAIL: the model passed it"; status=1
    elif grep -q "$4" "$o/out.txt"; then
        echo "  the model fails it, as it should: $(grep -o "$4" "$o/out.txt" | head -1)"
    else
        echo "  FAIL: the model failed it for something else:"; head -3 "$o/out.txt" | sed 's/^/    /'; status=1
    fi
    if [ $have_mame = 1 ] && [ "$3" = 0 ]; then
        "$kit/tools/mame-replay.sh" "$o/lists.bin" "$o" 60 >"$o/mame.log" 2>&1 || true
        if grep -q ' [1-9][0-9]* of them followed by a wait' "$o/mame.log"; then
            echo "  MAME: $(grep -o '[0-9]* of them followed by a wait' "$o/mame.log")"
        else echo "  FAIL in MAME: no wait seen"; tail -3 "$o/mame.log" | sed 's/^/    /'; status=1; fi
    fi
}

# ---- the plugin in src/ (tools/new-plugin.py rewrites this part) ----
# Each run fails on any rule the models see (test/host/host.c). After a
# run's folder, add what your plugin's log must show, as grep -E patterns:
# its note ('note "Saved"'), PSG bytes ('psg 9F'), MIDI ('midi 90 3C').
# Dig Dug plays from the user's own MAME set, which never goes in the
# repository: the runs that play it want DIGDUG_ZIP=path/to/digdug.zip,
# and are left out without it. The board, picture and sound against MAME
# frame by frame are test/dd/compare.sh's.
dd() { run "$@"; }
dd_opts="--src ../lib/wsg/wsg.c --src ../lib/resnet/resnet.c --src ../lib/arcade/arc*.c"
if wanted digdug; then
    # shellcheck disable=SC2086
    PC_END=1500 dd digdug-nocard "$kit/src" $dd_opts 'note "DIGDUG: no card"' 'back to the menu'
    card "MS-DOS FAT32:MBRSPUD:fat32"     # (no ROMs)
    # shellcheck disable=SC2086
    PC_CARD=$out/card-fat32.cdr PC_END=2500 dd digdug-noroms "$kit/src" $dd_opts \
        'note "DIGDUG: 21 ROMs missing: dd1a.1"' 'back to the menu'
fi
if wanted digdug-play; then
    if [ -z "$DIGDUG_ZIP" ]; then
        echo "digdug-play"; echo "  (left out: DIGDUG_ZIP isn't set)"
    else
        # the set in /DIGDUG, as a user puts it; a coin, one player, the
        # stick round and the pump, then a USB pad's coin and start
        tree=$out/tree-digdug
        rm -rf "$tree"; mkdir -p "$tree/DIGDUG" "$tree/PLUGINS/ARCADE"
        cp "$DIGDUG_ZIP" "$tree/DIGDUG/digdug.zip"
        "$kit/tools/mkcard.sh" "$tree" "$out/card-digdug.cdr" fat32 mbr
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug.cdr PC_END=40000 PC_SCRIPT="12000:key=* 12150:key= 13000:key=1 13150:key=
            15000:joy=right 16500:joy=down+fire 16700:joy=down 18000:joy=left 19500:joy=up+fire 19700:joy=up
            21000:joy=right 23000:joy=down 25000:joy= 27000:joy2=left 29000:joy2=
            30000:pad= 31000:pad=minus 31150:pad= 32000:pad=right 34000:pad=down+south 34200:pad=down 36000:pad=
            39000:snap=play" \
            dd digdug-play "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s 0 late"' 'back to the menu'
        # the EAROM made on the card next to the set, at MAME's size
        mnt=$out/mnt-digdug; mkdir -p "$mnt"
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-digdug.cdr"
        size=$(wc -c < "$mnt/DIGDUG/digdug.nv" 2>/dev/null || echo none)
        detach "$mnt"
        if [ "$size" -eq 64 ] 2>/dev/null; then echo "  macOS: /DIGDUG/digdug.nv is 64 bytes"
        else echo "  FAIL: /DIGDUG/digdug.nv is $size bytes"; status=1; fi
        card_fsck digdug "MS-DOS FAT32"
    fi
fi
# The set the menu found (firmware 1.11, PC_NEED0) when it isn't Dig
# Dug's: the screen says which files are missing, and the menu is told it
# was the wrong one (cvsd_need_bad), so it asks for another next time
if wanted digdug-wrong; then
    tree=$out/tree-digdug-wrong
    rm -rf "$tree"; mkdir -p "$tree/MAME"
    python3 -I -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1], "w").writestr("readme.txt", "not a ROM")' "$tree/MAME/digdug.zip"
    "$kit/tools/mkcard.sh" "$tree" "$out/card-digdug-wrong.cdr" fat32 mbr >/dev/null
    # shellcheck disable=SC2086
    PC_CARD=$out/card-digdug-wrong.cdr PC_NEED0=/MAME/digdug.zip PC_END=2500 dd digdug-wrong "$kit/src" $dd_opts \
        'note "DIGDUG: 21 ROMs missing: dd1a.1"' 'cvsd_need_bad\(0\): /MAME/digdug.zip'
fi
# With DIGDUG_ZIP: the set where the menu found it, in a folder of the
# user's own, and the EAROM made next to it
if wanted digdug-need; then
    if [ -z "$DIGDUG_ZIP" ]; then
        echo "digdug-need"; echo "  (left out: DIGDUG_ZIP isn't set)"
    else
        tree=$out/tree-digdug-need
        rm -rf "$tree"; mkdir -p "$tree/MAME/roms"
        cp "$DIGDUG_ZIP" "$tree/MAME/roms/digdug.zip"
        "$kit/tools/mkcard.sh" "$tree" "$out/card-digdug-need.cdr" fat32 mbr >/dev/null
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug-need.cdr PC_NEED0=/MAME/roms/digdug.zip PC_END=4000 \
            dd digdug-need "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s'
        mnt=$out/mnt-digdug; mkdir -p "$mnt"
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-digdug-need.cdr"
        echo "  macOS: /MAME/roms holds $(cd "$mnt/MAME/roms" && ls | tr '\n' ' ')"
        size=$(wc -c < "$mnt/MAME/roms/digdug.nv" 2>/dev/null || echo none)
        detach "$mnt"
        if [ "$size" -eq 64 ] 2>/dev/null; then echo "  macOS: /MAME/roms/digdug.nv is 64 bytes"
        else echo "  FAIL: /MAME/roms/digdug.nv is $size bytes"; status=1; fi
        card_fsck digdug-need "MS-DOS FAT32"
    fi
fi
# With DIGDUG_ZIP: the settings page (keypad 3, lib/dips). Lives set to 5
# on the page while the board starts, the page closed with 3: digdug.dip
# made next to the set, the board started again, and a game with 5 lives
# (4 diggers in the margin). Then the same card again, the page never
# opened: the file's 5 lives from the start. And a card with no file: 3.
if wanted digdug-dips; then
    if [ -z "$DIGDUG_ZIP" ]; then
        echo "digdug-dips"; echo "  (left out: DIGDUG_ZIP isn't set)"
    else
        tree=$out/tree-digdug-dips
        rm -rf "$tree"; mkdir -p "$tree/ARCADE" "$tree/PLUGINS/ARCADE"
        cp "$DIGDUG_ZIP" "$tree/ARCADE/digdug.zip"
        "$kit/tools/mkcard.sh" "$tree" "$out/card-digdug-dips.cdr" fat32 mbr >/dev/null
        cp "$out/card-digdug-dips.cdr" "$out/card-digdug-nodips.cdr"
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug-dips.cdr PC_NEED0=/ARCADE/digdug.zip PC_END=31000 PC_SCRIPT="2000:key=3 2100:key=
            2500:snap=page 2600:joy=down 2700:joy= 2800:joy=right 2900:joy= 3200:snap=changed 3290:snap=changed2
            3300:key=3 3400:key= 16000:key=* 16150:key= 17000:key=1 17150:key= 21000:snap=lives
            24000:key=3 24100:key= 24500:snap=again 25000:key=3 25100:key= 30500:snap=back" \
            dd digdug-dips "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s 0 late"'
        mnt=$out/mnt-digdug; mkdir -p "$mnt"
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-digdug-dips.cdr"
        dip=$(od -An -tx1 -N16 "$mnt/ARCADE/digdug.dip" 2>/dev/null | tr -d ' \n')
        size=$(wc -c < "$mnt/ARCADE/digdug.dip" 2>/dev/null || echo none)
        detach "$mnt"
        case $dip in 444950530102d924*) echo "  macOS: /ARCADE/digdug.dip is $size bytes: $dip (lives 5)" ;;
        *) echo "  FAIL: /ARCADE/digdug.dip is $size bytes: $dip"; status=1 ;; esac
        card_fsck digdug-dips "MS-DOS FAT32"
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug-dips.cdr PC_NEED0=/ARCADE/digdug.zip PC_END=18000 PC_SCRIPT="12000:key=* 12150:key=
            13000:key=1 13150:key= 17500:snap=lives" \
            dd digdug-dips-kept "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s 0 late"'
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug-nodips.cdr PC_NEED0=/ARCADE/digdug.zip PC_END=18000 PC_SCRIPT="12000:key=* 12150:key=
            13000:key=1 13150:key= 17500:snap=lives" \
            dd digdug-dips-none "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s 0 late"'
        mkdir -p "$mnt"
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-digdug-nodips.cdr"
        if [ -e "$mnt/ARCADE/digdug.dip" ]; then echo "  FAIL: a card whose page was never opened has digdug.dip"; status=1
        else echo "  macOS: no digdug.dip where the page was never opened"; fi
        detach "$mnt"
        # the file as firmware 1.14's menu makes it (USES dips): 16 zeros,
        # read as MAME's defaults, and the page's change written into it
        tree=$out/tree-digdug-dips-menu
        rm -rf "$tree"; mkdir -p "$tree/ARCADE" "$tree/PLUGINS/ARCADE"
        cp "$DIGDUG_ZIP" "$tree/ARCADE/digdug.zip"
        head -c 16 /dev/zero > "$tree/ARCADE/digdug.dip"
        "$kit/tools/mkcard.sh" "$tree" "$out/card-digdug-menu.cdr" fat32 mbr >/dev/null
        # shellcheck disable=SC2086
        PC_CARD=$out/card-digdug-menu.cdr PC_NEED0=/ARCADE/digdug.zip PC_END=6000 PC_SCRIPT="2000:key=3 2100:key=
            2400:joy=down 2500:joy= 2600:joy=right 2700:joy= 3000:key=3 3100:key= 5900:snap=after" \
            dd digdug-dips-menu "$kit/src" $dd_opts 'note "DIGDUG [0-9]+/s 0 late"'
        mkdir -p "$mnt"
        hdiutil attach -quiet -readonly -nobrowse -mountpoint "$mnt" "$out/card-digdug-menu.cdr"
        dip=$(od -An -tx1 -N16 "$mnt/ARCADE/digdug.dip" 2>/dev/null | tr -d ' \n')
        detach "$mnt"
        case $dip in 444950530102d924*) echo "  macOS: the menu's digdug.dip now has lives 5: $dip" ;;
        *) echo "  FAIL: the menu's digdug.dip is $dip"; status=1 ;; esac
        card_fsck digdug-menu "MS-DOS FAT32"
    fi
fi
# ---- the examples ----
# (left out with examples/: tools/new-plugin.py --examples keeps them)

[ $status = 0 ] && if [ $have_mame = 1 ]; then echo "all checks passed (pictures: $out/*/screen.png)"
else echo "all checks passed on the models, with no MAME step (above: why) (pictures: $out/*/screen.png)"; fi
exit $status
