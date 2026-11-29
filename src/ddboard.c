// license:BSD-3-Clause
// copyright-holders:Nicola Salmoria
//
// ddboard.c -- Dig Dug's board (ddboard.h): galaga.cpp's digdug_state on
// the kit's lib/z80, lib/sched (and its screen), lib/namco, lib/er2055 and
// lib/wsg. It is the kit's lib/namco/proof/board.c, matched with MAME 0.288
// over 10,800 frames of play, with Galaga's parts taken out and the WSG,
// the ROMs from the card and the video state for the picture put in.
//
// Built with -O3 -fno-data-sections (CMakeLists.txt): it includes the Z80
// core and the scheduler, so their accesses inline.
//
// Ported by the Parrot Cart contributors. MAME's license is BSD-3-Clause.
#include "ddboard.h"

#include <string.h>

#include "namco/namco.h"
#include "sched/sched.h"
#include "z80/z80.h"

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#define DD_HOT __attribute__((section(".time_critical.dd")))
#else
#define DD_HOT
#endif

uint8_t dd_vram[0x800], dd_ram1[0x400], dd_ram2[0x400], dd_ram3[0x400];
static uint8_t zero_page[256], sink_page[256];   // unmapped reads 0; ROM and unmapped writes dropped
uint8_t dd_in0 = 0xff, dd_in1 = 0xff, dd_dswa = 0x99, dd_dswb = 0x24;   // MAME's defaults
er2055_t dd_earom;
wsg_t dd_wsg;
uint32_t dd_frames, dd_watchdog, dd_idle_turns, dd_wsg_writes, dd_wsg_same;
void (*dd_on_frame)(uint64_t at);
static const dd_roms_t *roms;
static uint8_t wsg_regs[32];            // the WSG's registers as written (MAME's m_soundregs)

enum { D_MAIN, D_SUB, D_SUB2, D_51, D_53, D_N };   // MAME's device order
enum { L_MAIN_IRQ, L_MAIN_NMI, L_SUB_IRQ, L_SUB_RESET, L_SUB2_RESET, L_SUB2_NMI, L_51, L_53 = L_51 + NAMCO_LINES,
       L_N = L_53 + NAMCO_LINES };

static uint8_t b_rd(int cpu, uint16_t a);
static void b_wr(int cpu, uint16_t a, uint8_t d);
static int b_irq_vector(int cpu);
static void b_idle(int cpu, uint16_t pc);

#define Z80_CPUS 3
#define Z80_RD(cpu, a) b_rd(cpu, a)
#define Z80_WR(cpu, a, d) b_wr(cpu, a, d)
#define Z80_IRQ_VECTOR(cpu) b_irq_vector(cpu)
#ifdef DD_TRACE
void (*dd_z80_trace)(int cpu);
void (*dd_tap)(int cpu, uint16_t a, uint8_t d);
#define Z80_TRACE(cpu) do { if (dd_z80_trace) dd_z80_trace(cpu); } while (0)
#endif
static uint8_t idle_lo[256];            // the wait loops' PCs' low bytes, a bit a CPU
#define Z80_IDLE_IF(cpu, pc) (idle_lo[(pc) & 0xff] >> (cpu) & 1)
#define Z80_IDLE(cpu, pc) b_idle(cpu, pc)
#include "z80/z80.c"

#define SCHED_CPUS D_N
#define SCHED_LINES L_N
#define SCHED_TIMERS 40
#define SCHED_RUN(d, n) ((d) < 3 ? z80_run((d), (n)) : namco_run((d), (n)))
#define SCHED_ABORT(d) do { if ((d) < 3) z80_abort(d); else namco_abort(d); } while (0)
#define SCHED_DONE(d) ((d) < 3 ? z80_done(d) : namco_done(d))
#define SCHED_RESET(d) do { if ((d) < 3) z80_reset(d); else namco_reset_cpu(d); } while (0)
#include "sched/sched.c"

// ---- the wait loops ----------------------------------------------------------------------------
// Each found in the ROM by z80_wait_loop_at, so another set's code there
// gets none: the sound CPU's LD SP / JR (its work is all in its NMI), and
// the main CPU's two 128-byte LDIRs each frame (proof/board.c's).
#define LOOPS_MAX 8
static struct { uint8_t cpu; uint16_t at; z80_wait_t w; } loops[LOOPS_MAX];
static int nloops;
static bool idle_on = true;
static void loop_add(int cpu, const uint8_t *rom, uint16_t at) {
    if (nloops == LOOPS_MAX || !z80_wait_loop_at(rom + at, 8, at, &loops[nloops].w)) return;
    loops[nloops].cpu = (uint8_t)cpu;
    loops[nloops].at = at;
    idle_lo[at & 0xff] |= (uint8_t)(1 << cpu);
    nloops++;
}
DD_HOT static void b_idle(int cpu, uint16_t pc) {
    for (int i = 0; i < nloops; i++)
        if (loops[i].cpu == cpu && loops[i].at == pc) {
            dd_idle_turns += (uint32_t)z80_idle_wait(cpu, &loops[i].w);
            return;
        }
}
static void idle_init(void) {
    nloops = 0;
    memset(idle_lo, 0, sizeof idle_lo);
    if (!idle_on) return;
    loop_add(2, roms->sub2, 0x00b0);
    loop_add(0, roms->main, 0x029f);
    loop_add(0, roms->main, 0x02a8);
}
void dd_idle(bool on) {
    idle_on = on;
    if (roms) idle_init();
}

// ---- the board's state ---------------------------------------------------------------------
uint8_t dd_misc_q, dd_video_q;          // the two LS259s' outputs
static bool main_irq_mask, sub_irq_mask, sub2_nmi_mask;
static int tm_snd, tm_cpu3, tm_wd;
static sched_screen_t screen;

static void misc_out(int bit, int state) {
    switch (bit) {
    case 0:                             // irq1_clear_w
        main_irq_mask = state;
        if (!state) sched_set_input(L_MAIN_IRQ, SCHED_CLEAR_LINE);
        break;
    case 1:                             // irq2_clear_w
        sub_irq_mask = state;
        if (!state) sched_set_input(L_SUB_IRQ, SCHED_CLEAR_LINE);
        break;
    case 2:                             // nmion_w
        sub2_nmi_mask = !state;
        break;
    case 3:                             // RESET: the sub CPUs (inverted) and the custom chips
        sched_set_input(L_SUB_RESET, state ? SCHED_CLEAR_LINE : SCHED_ASSERT_LINE);
        sched_set_input(L_SUB2_RESET, state ? SCHED_CLEAR_LINE : SCHED_ASSERT_LINE);
        namco51_reset_w(state);
        namco53_reset_w(state);
        break;
    default:                            // Q5-Q7: the 53XX's mode, read through K
        break;
    }
}
static void misc_write(int bit, int d) {   // write_d0: a callback when the bit changes
    if (((dd_misc_q >> bit) & 1) == d) return;
    dd_misc_q = (uint8_t)((dd_misc_q & ~(1u << bit)) | ((unsigned)d << bit));
    misc_out(bit, d);
}
static uint8_t n53_k(void) {            // MOD 2-0 = K3-K1, from the misc latch's Q7-Q5
    return (uint8_t)(((dd_misc_q >> 7) & 1) << 3 | ((dd_misc_q >> 6) & 1) << 2 | ((dd_misc_q >> 5) & 1) << 1);
}
static uint8_t n51_in(int n) {
    return (uint8_t)(n == 0 ? dd_in0 & 15 : n == 1 ? dd_in0 >> 4 : n == 2 ? dd_in1 & 15 : dd_in1 >> 4);
}
static uint8_t n53_in(int n) {
    return (uint8_t)(n == 0 ? dd_dswa & 15 : n == 1 ? dd_dswa >> 4 : n == 2 ? dd_dswb & 15 : dd_dswb >> 4);
}

static void set_main_irq(int s) { z80_set_irq(0, s); }
static void set_main_nmi(int s) { z80_set_nmi(0, s); }
static void set_sub_irq(int s) { z80_set_irq(1, s); }
static void set_sub2_nmi(int s) { z80_set_nmi(2, s); }
static int b_irq_vector(int cpu) {
    if (cpu == 0) return sched_irq_ack(L_MAIN_IRQ);
    if (cpu == 1) return sched_irq_ack(L_SUB_IRQ);
    return 0xff;
}

// ---- the WSG ---------------------------------------------------------------------------------
// MAME's sample index for a write now, or at time zero
static inline uint64_t wsg_now(void) {
    const sched_time_t t = sched_now();
    return t == 0 && sched_epoch() == 0 ? WSG_TIME_ZERO : sched_ticks(t, dd_wsg.rate);
}
DD_HOT static void wsg_w(int reg, uint8_t d) {   // pacman_sound_w: a write that changes nothing does nothing
    d &= 0x0f;
    if (wsg_regs[reg] == d) {
        dd_wsg_same++;
        return;
    }
    wsg_regs[reg] = d;
    dd_wsg_writes++;
    wsg_write(&dd_wsg, wsg_now(), reg, d);
}

// ---- the bus: the same map for all three CPUs, but for 0000-3fff -----------------------------
DD_HOT static uint8_t b_rd(int cpu, uint16_t a) {
    (void)cpu;
    if (a >= 0x7000 && a <= 0x70ff) return namco06_data_r(0);
    if (a == 0x7100) return namco06_ctrl_r(0);
    if (a >= 0xb800 && a <= 0xb83f) return er2055_data(&dd_earom);
    return 0;
}
DD_HOT static void b_wr(int cpu, uint16_t a, uint8_t d) {
    (void)cpu;
    if (a >= 0x6800 && a <= 0x681f) {
#ifdef DD_TRACE
        if (dd_tap) dd_tap(cpu, a, d);
#endif
        wsg_w(a & 0x1f, d);
    }
    else if (a >= 0x6820 && a <= 0x6827) misc_write(a & 7, d & 1);
    else if (a == 0x6830) sched_timer_adjust(tm_wd, SCHED_SEC * 3, 0, SCHED_NEVER);   // the watchdog: 3 s
    else if (a >= 0x7000 && a <= 0x70ff) namco06_data_w(0, d);
    else if (a == 0x7100) namco06_ctrl_w(0, d);
    else if (a >= 0xa000 && a <= 0xa007) {
        const int bit = a & 7;          // the video latch (the picture reads it at VBLANK)
        dd_video_q = (uint8_t)((dd_video_q & ~(1u << bit)) | ((unsigned)(d & 1) << bit));
    } else if (a >= 0xb800 && a <= 0xb83f) {
        er2055_set_address(&dd_earom, (uint8_t)(a & 0x3f));
        er2055_set_data(&dd_earom, d);
    } else if (a == 0xb840) {           // CK = DB0, C1 = /DB1, C2 = DB2, CS1 = DB3, /CS2 = GND
        er2055_set_control(&dd_earom, (d >> 3) & 1, 1, !((d >> 1) & 1), (d >> 2) & 1);
        er2055_set_clk(&dd_earom, d & 1);
    }
}

// ---- the timers ----------------------------------------------------------------------------
static void tm_snd_cb(int param) {      // the sound manager's 50 Hz update (it ends slices too)
    (void)param;
    wsg_update(&dd_wsg, sched_ticks(sched_now(), dd_wsg.rate));
}
static void tm_wd_cb(int param) {
    (void)param;
    dd_watchdog++;                      // MAME would reset the machine
}
static void tm_cpu3_cb(int scanline) {  // cpu3_interrupt_callback
    if (sub2_nmi_mask) {                // pulse_input_line(NMI, attotime::zero)
        sched_set_input(L_SUB2_NMI, SCHED_ASSERT_LINE);
        sched_set_input(L_SUB2_NMI, SCHED_CLEAR_LINE);
    }
    scanline += 128;
    if (scanline >= 272) scanline = 64;
    sched_timer_adjust(tm_cpu3, sched_screen_until(&screen, scanline, 0), scanline, SCHED_NEVER);
}
static void on_frame(void) {            // frame_update: the picture, and where MAME's frame_done runs
    dd_frames++;
    if (dd_on_frame) dd_on_frame(sched_ticks(sched_now(), DD_CLOCK));
}
static void on_vblank(int state) {
    if (state) {
        if (main_irq_mask) sched_set_input(L_MAIN_IRQ, SCHED_ASSERT_LINE);   // vblank_irq
        if (sub_irq_mask) sched_set_input(L_SUB_IRQ, SCHED_ASSERT_LINE);
    }
    namco51_vblank(state);
}

// ---- power on --------------------------------------------------------------------------------
void dd_init(const dd_roms_t *r, const uint8_t *earom) {
    roms = r;
    memset(dd_vram, 0, sizeof dd_vram);
    memset(dd_ram1, 0, sizeof dd_ram1);
    memset(dd_ram2, 0, sizeof dd_ram2);
    memset(dd_ram3, 0, sizeof dd_ram3);
    memset(wsg_regs, 0, sizeof wsg_regs);
    dd_frames = dd_watchdog = dd_idle_turns = dd_wsg_writes = dd_wsg_same = 0;
    sched_init();
    const uint8_t *rom_cpu[3] = {r->main, r->sub, r->sub2};
    const int rom_pages[3] = {0x40, 0x20, 0x10};
    for (int c = 0; c < 3; c++) {
        for (int p = 0; p < 256; p++) {
            z80_rd_page[c][p] = zero_page;
            z80_wr_page[c][p] = sink_page;
        }
        for (int p = 0; p < rom_pages[c]; p++) z80_rd_page[c][p] = rom_cpu[c] + (p << 8);
        z80_rd_page[c][0x68] = z80_wr_page[c][0x68] = NULL;
        z80_rd_page[c][0x70] = z80_wr_page[c][0x70] = NULL;
        z80_rd_page[c][0x71] = z80_wr_page[c][0x71] = NULL;
        z80_wr_page[c][0xa0] = NULL;
        z80_rd_page[c][0xb8] = z80_wr_page[c][0xb8] = NULL;
        for (int p = 0; p < 8; p++) z80_rd_page[c][0x80 + p] = z80_wr_page[c][0x80 + p] = dd_vram + (p << 8);
        for (int p = 0; p < 4; p++) {
            z80_rd_page[c][0x88 + p] = z80_wr_page[c][0x88 + p] = dd_ram1 + (p << 8);
            z80_rd_page[c][0x90 + p] = z80_wr_page[c][0x90 + p] = dd_ram2 + (p << 8);
            z80_rd_page[c][0x98 + p] = z80_wr_page[c][0x98 + p] = dd_ram3 + (p << 8);
        }
        z80_start(c);
        sched_cpu(c, DD_CLOCK, 1, 1);
    }
    sched_max_quantum(SCHED_HZ(6000));
    sched_line(L_MAIN_IRQ, D_MAIN, SCHED_LINE_NORMAL, 0xff, set_main_irq);
    sched_line(L_MAIN_NMI, D_MAIN, SCHED_LINE_NORMAL, 0xff, set_main_nmi);
    sched_line(L_SUB_IRQ, D_SUB, SCHED_LINE_NORMAL, 0xff, set_sub_irq);
    sched_line(L_SUB_RESET, D_SUB, SCHED_LINE_RESET, 0, NULL);
    sched_line(L_SUB2_RESET, D_SUB2, SCHED_LINE_RESET, 0, NULL);
    sched_line(L_SUB2_NMI, D_SUB2, SCHED_LINE_NORMAL, 0xff, set_sub2_nmi);

    // the WSG: MASTER_CLOCK / 6 / 32, no enable
    wsg_init(&dd_wsg, WSG_3VOICE, 18432000 / 6 / 32, r->wave);

    // the timers in the order MAME sets them: the sound manager's, then the
    // screen's (device_start), then the rest as the board runs
    tm_snd = sched_timer_alloc(tm_snd_cb);
    sched_timer_adjust(tm_snd, SCHED_HZ(50), 0, SCHED_HZ(50));
    sched_screen_raw(&screen, 18432000 / 3, 384, 0, 288, 264, 0, 224);
    sched_screen_start(&screen, on_frame, on_vblank);

    // the custom chips: the 51XX on channel 0, the 53XX on 1
    namco_cfg_t c51 = {.rom = r->n51, .cpu = D_51, .line = L_51, .clock = 18432000 / 12, .in = n51_in};
    namco51_init(&c51);
    namco_cfg_t c53 = {.rom = r->n53, .cpu = D_53, .line = L_53, .clock = 18432000 / 12, .in = n53_in, .k = n53_k};
    namco53_init(&c53);
    namco06_init(0, 18432000 / 6 / 64, D_MAIN, L_MAIN_NMI);
    namco06_wire(0, 0, &namco51_chan);
    namco06_wire(0, 1, &namco53_chan);
    tm_cpu3 = sched_timer_alloc(tm_cpu3_cb);
    tm_wd = sched_timer_alloc(tm_wd_cb);
    er2055_init(&dd_earom, earom);      // machine_start: earom_control_w(0)
    er2055_set_control(&dd_earom, 0, 1, 1, 0);
    er2055_set_clk(&dd_earom, 0);

    // the machine's reset, in device order: the CPUs, the misc latch (each
    // output from 1 to 0: masks off, sub2's NMI on, the rest held in
    // RESET), the 06XX, the video latch, the watchdog, then machine_reset
    for (int d = 0; d < D_N; d++) {
        sched_reset_cpu(d);
        SCHED_RESET(d);
    }
    dd_misc_q = 0xff;
    for (int b = 0; b < 8; b++) {
        dd_misc_q &= (uint8_t)~(1u << b);
        misc_out(b, 0);
    }
    namco06_reset(0);
    dd_video_q = 0;
    sched_timer_adjust(tm_wd, SCHED_NEVER, 0, SCHED_NEVER);
    sched_timer_adjust(tm_cpu3, sched_screen_until(&screen, 64, 0), 64, SCHED_NEVER);
    idle_init();
}

void dd_run_to(uint64_t t) { sched_run_to(t, DD_CLOCK); }
void dd_step(void) { sched_timeslice(); }
void dd_machine_time(uint32_t *seconds, int64_t *attos) {
    *seconds = sched_epoch();
    *attos = sched_now();
}
uint64_t dd_time(void) { return sched_ticks(sched_base(), DD_CLOCK); }

void dd_keep(dd_vstate_t *v) {
    memcpy(v->vram, dd_vram, sizeof v->vram);
    memcpy(v->obj, dd_ram1 + 0x380, sizeof v->obj);
    memcpy(v->pos, dd_ram2 + 0x380, sizeof v->pos);
    memcpy(v->flp, dd_ram3 + 0x380, sizeof v->flp);
    v->video_q = dd_video_q;
}
