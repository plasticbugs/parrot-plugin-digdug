// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Parrot Cart contributors
//
// Dig Dug: Namco's 1982 arcade game, run from the user's own MAME set
// (digdug.zip: NEEDS /ARCADE/digdug.zip, wherever the menu found it, or
// under an older menu /ARCADE, then /DIGDUG and /DIGDUG.ZIP).
//
// The board (ddboard.c: three Z80s, the 51XX and 53XX, the EAROM and the
// sound chip) runs a list's time at a time; its picture is scaled to the
// console's screen (ddcv.c) and its sound sent as samples (ddsnd.c), in
// lists that run back to back (ddgame.c, lib/arcade). The EAROM, which
// keeps the high scores, is kept on the card as MAME keeps it (MAME's
// nvram/digdug/earom), next to the set: digdug.nv in its folder.
//
// Keypad 3 (or a USB pad's Home) opens the settings page: the board's DIP
// switches by MAME's names (lib/dips, src/digdug_dips.h), kept in
// digdug.dip next to the set. The game reads them at power on, so a change
// starts it again (the EAROM's high scores kept).
//
//   note "DIGDUG 58/s 0 late"            pictures a second, lists the
//                                        console ran again since the start
//   note "DIGDUG: 3 ROMs missing: dd1.9"
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "arcade/arcdac.h"
#include "arcade/arcroms.h"
#include "arcade/arcrun.h"
#include "arcade/arcscreen.h"
#include "cvdiag.h"
#include "cvframes.h"
#include "cvinput.h"
#include "cvsd.h"
#include "cvusb.h"
#include "ddboard.h"
#include "ddgame.h"
#include "ddroms.h"
#include "digdug_dips.h"
#include "dips/dipsarc.h"
#include "dips/dipscard.h"
#include "font8.h"
#include "gbkernel.h"
#include "handoff.h"

#define HOME "/DIGDUG"

static fs_t fs;                         // (big: static)
// a list (CVF_LIST_MAX at most), and at the start arc_roms_load's buffer,
// which holds a zip entry packed and unpacked: 16K, as it has always had
static uint8_t list[0x4000];
_Static_assert(sizeof list >= CVF_LIST_MAX, "a list fits");
static uint8_t sector[512];
static arc_late_t late;
static dips_t dips;                     // the settings page and the board's switches

uint32_t ddg_us(void) { return time_us_32(); }

// between the card's sectors, and while a list waits: the console is served
static void tick(void) {
    cvf_task(time_us_32());
    cvusb_task();
}

static void send(size_t n) {
    while (!cvf_publish(list, n)) tick();
    arc_late_published(&late);
}

// ---- a message, for when the game can't start -------------------------------------------
static void text(int col, int row, const char *s, uint8_t colour) {
    for (; *s && col < 32; s++, col++) {
        int c = *s >= 'a' && *s <= 'z' ? *s - 32 : *s;
        if (c < 32 || c >= 96) c = '?';
        for (int r = 0; r < 8; r++) {
            uint8_t px[8];
            for (int i = 0; i < 8; i++) px[i] = (font8[c - 32][r] >> (7 - i) & 1) ? colour : ARC_BLACK;
            arc_screen_span(&ddg_screen, (unsigned)(row * 256 + col * 8 + r), px);
        }
    }
}

// what the game wants, why it can't start, and the controls
static void __attribute__((noreturn)) stop(const char *l1, const char *l2, const char *l3, const char *note) {
    arc_screen_init(&ddg_screen);
    static const uint8_t black[8] = {ARC_BLACK, ARC_BLACK, ARC_BLACK, ARC_BLACK, ARC_BLACK, ARC_BLACK, ARC_BLACK, ARC_BLACK};
    for (unsigned a = 0; a < ARC_BYTES; a++) arc_screen_span(&ddg_screen, a, black);
    text(3, 2, "DIG DUG", 11);
    text(3, 5, l1, 15);
    text(3, 6, l2, 15);
    text(3, 8, l3, 14);
    static const char *const keys[][2] = {{"STICK", "DIG AND WALK"}, {"FIRE", "PUMP"}, {"* OR #", "COIN"},
                                          {"1 OR 2", "PLAYERS"}, {"RESET", "BACK TO THE MENU"}};
    for (int i = 0; i < 5; i++) {
        text(3, 12 + 2 * i, keys[i][0], 11);
        text(11, 12 + 2 * i, keys[i][1], 15);
    }
    for (unsigned b = 0; b < ARC_BYTES / 256; b++) arc_screen_band(&ddg_screen, b);
    arc_dac_init(&ddg_dac);
    cvf_note(note);
    uint8_t psg[10];
    const int np = arc_dac_silence(&ddg_dac, psg);
    for (;;) send(arc_screen_plain_list(&ddg_screen, list, psg, np));
}

// ---- the EAROM on the card -----------------------------------------------------------------
// digdug.nv, 64 bytes, next to the set, made at its size at the start.
// It's written a second after the board last changed it (the high score
// table's been entered), and on the way back to the menu.
static bool earom_ok;
static uint8_t earom_saved[64], earom_seen[64];
static uint32_t earom_still;            // lists since it last changed

// The set's folder: the folder of the file the menu found, or under an
// older menu the first of arc_roms_need's places that's there (the
// default path's folder, HOME, or the top folder for /DIGDUG.ZIP)
static const char *set_folder(void) {
    static char folder[FS_LNAME];
    fs_file_t f;
    const char *path = cvsd_need(0, NULL);
    if (!path)
        path = fs_find(&fs, CVPLUGIN_NEED0, &f) == FS_OK && !f.is_dir ? CVPLUGIN_NEED0
               : fs_find(&fs, HOME, &f) == FS_OK && f.is_dir          ? HOME "/"
                                                                       : "/";
    const char *slash = strrchr(path, '/');
    size_t len = slash ? (size_t)(slash - path) : 0;
    if (len >= sizeof folder) len = 0;
    memcpy(folder, path, len);
    folder[len] = 0;
    return len ? folder : "/";
}

static const uint8_t *earom_start(void) {
    static const uint16_t name[9] = {'d', 'i', 'g', 'd', 'u', 'g', '.', 'n', 'v'};
    fs_file_t f;
    bool made;
    if (fs_create(&fs, set_folder(), name, 9, 64, &f, &made) != FS_OK || fs_open(&fs, &f) != FS_OK)
        return NULL;                    // the game runs, with nothing kept
    earom_ok = true;
    if (made || !cvsd_read(fs_lba(&fs, 0), sector)) return NULL;
    bool zeros = true;                  // a file of zeros: a new one, as MAME with none
    for (int i = 0; i < 64; i++) zeros &= sector[i] == 0;
    if (zeros) return NULL;
    memcpy(earom_saved, sector, 64);
    return earom_saved;
}

static void earom_write(void) {
    if (!earom_ok || !memcmp(dd_earom.rom, earom_saved, 64)) return;
    memset(sector, 0, sizeof sector);
    memcpy(sector, dd_earom.rom, 64);
    if (fs_write_sec(&fs, 0, sector) == FS_OK) memcpy(earom_saved, dd_earom.rom, 64);
}

static void earom_step(void) {
    if (memcmp(dd_earom.rom, earom_seen, 64)) {
        memcpy(earom_seen, dd_earom.rom, 64);
        earom_still = 0;
    } else if (earom_still < 1000 && ++earom_still == 60) {
        earom_write();
    }
}

// ---- the controls ---------------------------------------------------------------------------
// Both controllers and both USB pads move the one digger: the arcade's
// players take turns on the same stick, so player 2 can use controller 2.
// *page gets the settings page's keys (lib/dips): keypad 3 or a pad's Home
// opens and closes it, 0 is the factory's settings.
static void controls(ddg_in_t *in, unsigned *page) {
    uint8_t joy, fire, lines, joy2 = 0xff, fire2 = 0xff, lines2 = 0xff;
    cvf_input(&joy, &fire, &lines);
    cvf_input2(&joy2, &fire2, &lines2);
    const int k1 = cvin_decode_key(lines), k2 = cvin_decode_key(lines2);
    uint32_t dirs = 0, buttons = 0;
    for (int n = 0; n < 2; n++) {
        gamepad_t p;
        if (cvusb_pad(n, &p)) {
            dirs |= cvusb_pad_dirs(&p);
            buttons |= p.buttons;
        }
    }
    in->joy = (uint8_t)((~joy | ~joy2) & 15);   // 1 up, 2 right, 4 down, 8 left
    if (dirs & GP_UP) in->joy |= 1;
    if (dirs & GP_RIGHT) in->joy |= 2;
    if (dirs & GP_DOWN) in->joy |= 4;
    if (dirs & GP_LEFT) in->joy |= 8;
    in->fire = (fire & 3) != 3 || (fire2 & 3) != 3 || (buttons & (GP_SOUTH | GP_EAST | GP_WEST | GP_NORTH));
    in->coin = k1 == CVIN_STAR || k1 == CVIN_HASH || k2 == CVIN_STAR || k2 == CVIN_HASH || (buttons & GP_MINUS);
    in->start1 = k1 == 1 || k2 == 1 || (buttons & GP_PLUS);
    in->start2 = k1 == 2 || k2 == 2;
    *page = dips_keys(in->joy & 1, in->joy & 4, in->joy & 8, in->joy & 2, in->fire, k1, k2, buttons & GP_HOME);
}

// ---- the settings page (lib/dips's dips_frame()) -----------------------------------------
// The game stops while it's up; the lists are plain ones, the page and silence.
static void page_open(void *ctx) {
    (void)ctx;
    dips_arc_open(&ddg_screen);
}

static void page_list(void *ctx) {
    (void)ctx;
    uint8_t psg[10];
    send(dips_arc_list(&dips, &ddg_screen, list, psg, arc_dac_silence(&ddg_dac, psg)));
}

// the page closed: nothing changed, and the game's picture comes back; or
// the switches changed (kept on the card already) and the board starts again
static void page_back(void *ctx, bool changed) {
    (void)ctx;
    if (changed) {
        if (!dips.saved) cvf_note("DIGDUG: settings not saved");
        dd_dswa = dips_port(&dips, 0, dd_dswa);
        dd_dswb = dips_port(&dips, 1, dd_dswb);
        static uint8_t e[64];
        memcpy(e, dd_earom.rom, 64);
        ddg_restart(e);
    } else {
        ddg_redraw();
    }
    arc_late_start(&late, cvf_frames(), cvf_waiting());
}

static const dips_calls_t page_calls = {page_open, page_list, page_back};

int main(void) {
    static const cvf_config_t cfg = {gbkernel_bin, GBKERNEL_BIN_LEN, handoff_bin, HANDOFF_BIN_LEN};
    cvf_start(&cfg);
    cvd_start();
    cvf_note("Dig Dug");

    // the ROMs, each straight to where it stays (a zip's pieces through the list's buffer)
    if (!cvsd_card_in() || !cvsd_init() || fs_mount(&fs, cvsd_read) != FS_OK)
        stop("THE CARD WON'T READ", "", "", "DIGDUG: no card");
    fs_set_writer(&fs, cvsd_write);
    arc_rom_t roms[DD_NROMS];
    dd_roms_list(roms);
    bool menu;
    const uint32_t found =
        arc_roms_need(&fs, 0, CVPLUGIN_NEED0, HOME, "/DIGDUG.ZIP", roms, DD_NROMS, list, sizeof list, tick, &menu);
    if (found != ARC_ROMS_ALL(DD_NROMS)) {
        const char *first;
        const int missing = arc_roms_missing(roms, DD_NROMS, found, &first);
        static char line[40], note[48];
        snprintf(line, sizeof line, "%d OF %d MISSING: %s", missing, DD_NROMS, first);
        snprintf(note, sizeof note, "DIGDUG: %d ROMs missing: %s", missing, first);
        if (menu) {                     // the set the menu gave: it asks for another next time
            cvsd_need_bad(0);
            stop("THAT ISN'T DIG DUG'S SET", "PICK IT AGAIN NEXT TIME", line, note);
        }
        stop("PUT MAME'S DIGDUG.ZIP", "IN /ARCADE ON THE CARD", line, note);
    }
    dips_init(&dips, &digdug_dips);
    const char *folder = set_folder();
    if (dips_load(&dips, &fs, folder, sector)) {
        dd_dswa = dips_port(&dips, 0, dd_dswa);
        dd_dswb = dips_port(&dips, 1, dd_dswb);
    }
    const uint8_t *kept = earom_start();
    ddg_start(kept);
    memcpy(earom_saved, dd_earom.rom, 64);
    memcpy(earom_seen, dd_earom.rom, 64);
    earom_still = 1000;
    cvf_on_exit(earom_write);
    cvusb_start();

    uint32_t t_note = time_us_32(), pics = 0;
    arc_late_start(&late, cvf_frames(), cvf_waiting());
    for (;;) {
        ddg_in_t in;
        unsigned page;
        controls(&in, &page);
        if (dips_frame(&dips, page, &fs, folder, sector, &page_calls, NULL)) {
            send(ddg_list(list, &in));
            earom_step();
        }
        tick();
        if (time_us_32() - t_note >= 1000000) {
            static char note[40];
            snprintf(note, sizeof note, "DIGDUG %lu/s %lu late", (unsigned long)(ddg_screen.stats.pictures - pics),
                     (unsigned long)arc_late(&late, cvf_frames(), cvf_waiting()));
            cvf_note(note);
            pics = ddg_screen.stats.pictures;
            t_note += 1000000;
        }
    }
}
