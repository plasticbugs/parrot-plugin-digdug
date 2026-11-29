// test/bench.c -- the plugin's lists on tools/armcount's model of the
// cart's M33 (docs/testing.md, "Fast enough on the cart"): src/ddgame.c's
// loop, the board, the picture, the sound and the list, as the cart runs
// it, with a played game's controls. test/bench.sh builds and runs it.
//
// The power-on test, the attract mode, a coin at list 600, a one-player
// game from list 700 (the stick round the four ways, the pump now and
// then) until it's over, and the attract mode again.
#include <stdint.h>
#include <string.h>

#include "arcade/arcroms.h"
#include "benchclock.h"
#include "ddboard.h"
#include "ddcv.h"
#include "ddgame.h"
#include "ddroms.h"
#ifdef BENCH_HOST
#include <stdio.h>
#include <stdlib.h>
#endif

// the user's digdug.zip (armcount's --load bench_data=FILE, or BENCH_DATA on the computer)
uint8_t bench_data[0x18000];
static uint8_t list[0x4000];
static uint32_t lists;

#ifdef BENCH_HOST
// BENCH_SLOW=N: the computer's clock N times slower, for the picture's
// timing at about the cart's speed (the M33 is some 60 times slower)
uint32_t ddg_us(void) {
    static uint32_t t0, slow;
    if (!slow) {
        const char *e = getenv("BENCH_SLOW");
        slow = e && atoi(e) > 0 ? (uint32_t)atoi(e) : 1;
        t0 = bench_us();
    }
    return (bench_us() - t0) * slow;
}
#else
uint32_t ddg_us(void) { return bench_us(); }
#endif

// a played game's controls for list n
static void controls(uint32_t n, ddg_in_t *in) {
    *in = (ddg_in_t){0};
    in->coin = n >= 600 && n < 606;
    in->start1 = n >= 700 && n < 706;
    if (n >= 900) {
        static const uint8_t ways[8] = {2, 4, 8, 4, 2, 1, 8, 1};
        in->joy = ways[(n / 90) % 8];
        in->fire = (n % 40) < 8 && ((n / 200) & 1);
    }
}

#ifdef BENCH_HOST
void bench_mark(void) {
    static uint32_t limit, t0;
    if (!limit) {
        const char *n = getenv("BENCH_LISTS");
        limit = n && atoi(n) > 0 ? (uint32_t)atoi(n) : 3600;
        t0 = bench_us();
    }
    if (getenv("BENCH_EACH") && lists % 60 == 0)
        printf("list %u: pictures %u, waited %u, parts %u, frames %u, runs %u (%u of 3+ colours), sent %u+%u\n", (unsigned)lists,
               (unsigned)ddg_screen.stats.pictures, (unsigned)ddg_run.waited, (unsigned)ddg_parts.drawn, (unsigned)dd_frames,
               (unsigned)ddcv_runs, (unsigned)ddcv_runs3, (unsigned)ddg_screen.stats.pat_bytes,
               (unsigned)ddg_screen.stats.col_bytes);
    if (lists >= limit) {
        printf("%u lists in %u ms on this computer; %u pictures, %u board frames, watchdog %u\n", (unsigned)lists,
               (unsigned)((bench_us() - t0) / 1000), (unsigned)ddg_screen.stats.pictures, (unsigned)dd_frames,
               (unsigned)dd_watchdog);
        exit(0);
    }
}
#else
// (armcount stops at bench_mark's first instruction and goes on from where
// it returns, so nothing in it runs there)
void __attribute__((noinline)) bench_mark(void) { __asm volatile("" ::: "memory"); }
#endif

int main(void) {
    bench_load(bench_data, sizeof bench_data);
    // the ROMs, as the cart reads them, through the list's buffer
    arc_rom_t roms[DD_NROMS];
    dd_roms_list(roms);
    const uint32_t size = arc_zip_size(bench_data, sizeof bench_data);
    const uint32_t found = arc_roms_take_mem(bench_data, size, roms, DD_NROMS, 0, list, sizeof list);
    if (found != ARC_ROMS_ALL(DD_NROMS)) {
#ifdef BENCH_HOST
        printf("bench: the ROMs aren't all in BENCH_DATA\n");
#endif
        for (;;) bench_mark();
    }
    ddg_start(NULL);
#if defined BENCH_READOUT && !defined BENCH_HOST
    uint32_t marks[3] = {0};
#endif
    for (;;) {
        ddg_in_t in;
        controls(lists, &in);
        (void)ddg_list(list, &in);
        lists++;
#if defined BENCH_READOUT && !defined BENCH_HOST
        // the pictures drawn by lists 600, 900 and 1500, sent after list
        // 1500 as three lists of nothing but a wait of 1000 cycles for
        // each picture since the mark before (4 cycles a turn on
        // armcount's model: subs 1, a taken branch 3): --lists 1503
        if (lists == 600) marks[0] = ddg_screen.stats.pictures;
        if (lists == 900) marks[1] = ddg_screen.stats.pictures;
        if (lists == 1500) {
            marks[2] = ddg_screen.stats.pictures;
            for (int i = 0; i < 3; i++) {
                bench_mark();
                uint32_t turns = (marks[i] - (i ? marks[i - 1] : 0)) * 250 + 1;
                __asm volatile("1: subs %0, %0, #1\n bne 1b" : "+r"(turns)::"cc");
            }
        }
#endif
        bench_mark();
    }
}

#ifndef BENCH_HOST
extern uint32_t __stack_top;
void __attribute__((naked, noreturn)) _start(void) { __asm volatile("ldr sp, =__stack_top\n bl main\n b ."); }
void *_sbrk(int n) {
    (void)n;
    return (void *)-1;
}
#endif
