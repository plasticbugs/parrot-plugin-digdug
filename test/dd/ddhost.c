// test/dd/ddhost.c -- the plugin's board and picture on the Mac, against
// MAME 0.288 (test/dd/compare.sh). Not for the cart.
//
//   ddhost ZIP OUT [-frames N] [-script FILE] [-pixevery N] [-noidle] [-cv] [-cvcheck N] [-dsw A B]
//
// ZIP is the user's MAME set (digdug.zip), read as the cart reads it: each
// ROM by its size and CRC-32 (src/ddroms.c, lib/arcade's arcroms.c). OUT
// gets what tools/mame-compare's dump.lua writes in MAME with digdug.desc:
//
//   model.dump   the board's RAM, CPUs, chips and EAROM at each frame
//   model.pix    the picture (src/ddvideo.c) every N frames, as MAME's
//                screen:pixels(): its bitmap before it's turned (model.rot)
//   model.taps   each write to the WSG, with its machine time
//   cart.s16     the cart's samples, raw int16 at the lists' rate
//                (tools/samplecmp.py against MAME's -wavwrite)
//   cv.pix       with -cv: the console's picture (src/ddcv.c, 256 x 192)
//                at the same frames as model.pix. -cvcheck N: every N
//                frames, the picture as drawn a change at a time is
//                checked against the same picture drawn whole.
//   -dsw A B     the DIP switches, DSWA and DSWB in hex as MAME's ports
//                read them (MAME's defaults: 99 24); compare.sh gives MAME
//                the same through a cfg file
//
// It runs the board a list at a time, as the cart does (lib/arcade's
// arcrun.h), and the frames come as the board makes them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade/arclist.h"
#include "arcade/arcroms.h"
#include "arcade/arcrun.h"
#include "ddboard.h"
#include "ddcv.h"
#include "ddroms.h"
#include "ddsnd.h"
#include "ddvideo.h"
#include "mame_compare.h"
#include "namco/namco.h"
#include "z80/z80.h"

static uint8_t pic[DDV_H][DDV_W];
static uint32_t rgb[224 * 288];
static dd_vstate_t vs;
static ddv_frame_t vf;
static FILE *dump, *pixf, *taps, *cvf;
static arc_screen_t screen;
static uint8_t cvpx[192 * 256], cvpx2[192 * 256];
static uint32_t cvcheck, cvchecked, cvbad;
static uint32_t cvrgb[192 * 256];
static uint32_t nframes = 3600, pixevery = 60;
static mc_script_t script;
static unsigned held0, held1;

static void dump_z80(FILE *f, int cpu) {
    z80_regs_t r;
    z80_regs(cpu, &r);
    const uint16_t v[8] = {r.pc, r.sp, r.af, r.bc, r.de, r.hl, r.ix, r.iy};
    for (int i = 0; i < 8; i++) mc_u16(f, v[i]);
}
static void dump_mcu(FILE *f, int d) {
    const mb88_t *m = namco_mcu(d);
    const uint8_t v[8] = {m->PC, m->PA, m->A, m->X, m->Y, m->pio, m->TH, m->TL};
    for (int i = 0; i < 8; i++) mc_u8(f, v[i]);
    mc_bytes(f, m->ram, 0x40);
}

static void apply(const char *name, unsigned v) {   // digdug.desc's input lines
    if (!strcmp(name, "coin")) held1 = mc_apply(held1, 0x10, v);
    else if (!strcmp(name, "start")) held1 = mc_apply(held1, 0x0c, v);
    else if (!strcmp(name, "fire")) held1 = mc_apply(held1, 0x01, v);
    else if (!strcmp(name, "stick")) held0 = mc_apply(held0, 0x0f, v);
    else if (!strcmp(name, ":IN0")) held0 = v;
    else if (!strcmp(name, ":IN1")) held1 = v;
    else fprintf(stderr, "ddhost: input %s?\n", name);
    dd_in0 = (uint8_t)~held0;
    dd_in1 = (uint8_t)~held1;
}

static void on_frame(uint64_t at) {
    (void)at;
    const uint32_t n = dd_frames;
    if (n > nframes) return;
    // the picture MAME's screen:pixels() gives here is the one drawn at the
    // VBLANK before (mame-compare's README): from the state kept then
    if (pixf && pixevery && n % pixevery == 0) {
        ddv_frame(&vs, &vf);
        ddv_render(&vs, &vf, &pic[0][0], DDV_W, 0, 0, 0, 0, DDV_W, DDV_H);
        for (int y = 0; y < 224; y++)          // MAME's bitmap: (x, y) is ours at (223 - y, x)
            for (int x = 0; x < 288; x++) rgb[y * 288 + x] = ddv_rgb[pic[x][223 - y]];
        mc_pix(pixf, n, 288, 224, rgb);
    }
    if (cvf) {                          // the console's picture from the same state
        ddcv_picture(&screen, &vs);
        if (pixevery && n % pixevery == 0) {
            arc_screen_wanted(&screen, cvpx);
            for (int i = 0; i < 192 * 256; i++) cvrgb[i] = arc_tms_rgb[cvpx[i]];
            mc_pix(cvf, n, 256, 192, cvrgb);
        }
        if (cvcheck && n % cvcheck == 0) {
            // the picture drawn a change at a time against the same drawn whole
            static arc_screen_t whole;
            arc_screen_wanted(&screen, cvpx);
            arc_screen_init(&whole);
            ddcv_init(&whole);
            ddcv_picture(&whole, &vs);
            arc_screen_wanted(&whole, cvpx2);
            cvchecked++;
            if (memcmp(cvpx, cvpx2, sizeof cvpx)) {
                int k = 0;
                while (cvpx[k] == cvpx2[k]) k++;
                if (cvbad++ < 5)
                    fprintf(stderr, "ddhost: frame %u: the picture by changes differs from it whole at %d,%d\n", (unsigned)n,
                            k % 256, k / 256);
            }
            ddcv_redraw();
        }
        memcpy(screen.vram_pat, screen.want_pat, sizeof screen.vram_pat);   // as if sent
        memcpy(screen.vram_col, screen.want_col, sizeof screen.vram_col);
    }
    dd_keep(&vs);
    mc_begin(dump, "NMFR", n);
    mc_bytes(dump, dd_vram, sizeof dd_vram);
    mc_bytes(dump, dd_ram1, sizeof dd_ram1);
    mc_bytes(dump, dd_ram2, sizeof dd_ram2);
    mc_bytes(dump, dd_ram3, sizeof dd_ram3);
    for (int c = 0; c < 3; c++) dump_z80(dump, c);
    dump_mcu(dump, 3);
    dump_mcu(dump, 4);
    mc_u8(dump, namco06_control(0));
    mc_u8(dump, namco51_port_o());
    mc_u8(dump, namco51_rw_state());
    mc_u8(dump, namco53_port_o());
    mc_bytes(dump, dd_earom.rom, sizeof dd_earom.rom);
    mc_u8(dump, dd_earom.control);
    mc_u8(dump, dd_earom.address);
    mc_u8(dump, dd_earom.data);
    for (int i = 0; i < script.n; i++)    // this frame's events: the game sees them from the next
        if (script.ev[i].frame == n) apply(script.ev[i].name, script.ev[i].value);
}

static void on_tap(int cpu, uint16_t a, uint8_t d) {
    static const char *const names[3] = {"wsg_main", "wsg_sub", "wsg_sub2"};
    uint32_t s;
    int64_t t;
    dd_machine_time(&s, &t);
    mc_tap_at(taps, names[cpu], dd_frames, a, d, s, t);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: ddhost ZIP OUT [-frames N] [-script FILE] [-pixevery N] [-noidle] [-cv] [-cvcheck N] [-dsw A B]\n");
        return 2;
    }
    const char *zip = argv[1], *out = argv[2], *script_path = NULL;
    int idle = 1, cv = 0;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "-frames") && i + 1 < argc) nframes = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-script") && i + 1 < argc) script_path = argv[++i];
        else if (!strcmp(argv[i], "-pixevery") && i + 1 < argc) pixevery = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-noidle")) idle = 0;
        else if (!strcmp(argv[i], "-cv")) cv = 1;
        else if (!strcmp(argv[i], "-cvcheck") && i + 1 < argc) cv = 1, cvcheck = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "-dsw") && i + 2 < argc) {
            dd_dswa = (uint8_t)strtoul(argv[++i], NULL, 16);
            dd_dswb = (uint8_t)strtoul(argv[++i], NULL, 16);
        }
        else {
            fprintf(stderr, "ddhost: %s?\n", argv[i]);
            return 2;
        }
    }
    // the set, as the cart reads it
    FILE *zf = fopen(zip, "rb");
    if (!zf) {
        perror(zip);
        return 1;
    }
    static uint8_t zbuf[1 << 20], scratch[0x10000];   // (scratch: the zip's pieces)
    const size_t zn = fread(zbuf, 1, sizeof zbuf, zf);
    fclose(zf);
    arc_rom_t roms[DD_NROMS];
    dd_roms_list(roms);
    const uint32_t found = arc_roms_take_mem(zbuf, (uint32_t)zn, roms, DD_NROMS, 0, scratch, sizeof scratch);
    if (found != ARC_ROMS_ALL(DD_NROMS)) {
        const char *first;
        const int missing = arc_roms_missing(roms, DD_NROMS, found, &first);
        fprintf(stderr, "ddhost: %d of %d ROMs missing, the first %s\n", missing, DD_NROMS, first);
        return 1;
    }
    if (mc_script_load(script_path, &script) != 0) {
        perror(script_path);
        return 1;
    }
    char path[1024];
    snprintf(path, sizeof path, "%s/model.dump", out);
    dump = fopen(path, "wb");
    snprintf(path, sizeof path, "%s/model.pix", out);
    pixf = fopen(path, "wb");
    mc_pix_rot(path, 90, 0, 0);
    snprintf(path, sizeof path, "%s/model.taps", out);
    taps = fopen(path, "w");
    snprintf(path, sizeof path, "%s/cart.s16", out);
    FILE *s16 = fopen(path, "wb");
    if (cv) {
        snprintf(path, sizeof path, "%s/cv.pix", out);
        cvf = fopen(path, "wb");
        arc_screen_init(&screen);
        ddcv_init(&screen);
    }
    if (!dump || !pixf || !taps || !s16 || (cv && !cvf)) {
        perror(out);
        return 1;
    }

    ddv_init(dd_rom_map);
    dd_roms_t br;
    dd_roms_board(&br);
    dd_on_frame = on_frame;
    dd_tap = on_tap;
    dd_init(&br, NULL);
    dd_idle(idle);

    // a list at a time, as the cart runs it
    static ddsnd_t snd;
    ddsnd_init(&snd, &dd_wsg);
    arc_run_t run;
    arc_run_start(&run, dd_time(), ARC_CYCLES_Q16(DD_CLOCK), DDSND_LEAD, 4);
    int16_t samples[ARC_PCM_N];
    while (dd_frames < nframes) {
        dd_run_to(arc_run_next(&run));
        ddsnd_samples(&snd, samples);
        fwrite(samples, sizeof samples[0], ARC_PCM_N, s16);
    }
    fclose(dump);
    fclose(pixf);
    fclose(taps);
    fclose(s16);
    if (cvf) fclose(cvf);
    if (cvcheck) fprintf(stderr, "ddhost: %u console pictures checked whole, %u differ\n", (unsigned)cvchecked, (unsigned)cvbad);
    fprintf(stderr, "ddhost: %u frames, %u lists; watchdog %u; Z80 turns taken %u; 51XX turns %u; WSG writes %u (%u the same)\n",
            (unsigned)dd_frames, (unsigned)run.lists, (unsigned)dd_watchdog, (unsigned)dd_idle_turns,
            (unsigned)namco_idle_turns, (unsigned)dd_wsg_writes, (unsigned)dd_wsg_same);
    return 0;
}
