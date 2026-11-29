// license:BSD-3-Clause
// copyright-holders:Nicola Salmoria
//
// ddboard.h -- Dig Dug's board as MAME 0.288's galaga.cpp builds it
// (digdug_state): three Z80s at 3.072 MHz sharing RAM, the 06XX with the
// 51XX (inputs, coins) and 53XX (DIP switches), the ER-2055 EAROM and the
// 3-voice WSG. Started from the kit's lib/namco/proof/board.c, which was
// matched with MAME frame by frame. The picture is ddvideo.c's, made from
// what this keeps at each VBLANK (dd_vstate_t).
//
// Ported by the Parrot Cart contributors. MAME's license is BSD-3-Clause.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "er2055/er2055.h"
#include "wsg/wsg.h"

#define DD_CLOCK 3072000u               // the Z80s' (MASTER_CLOCK / 6)

// the ROMs, as the board reads them
typedef struct {
    const uint8_t *main;                // 16K: dd1a.1-4
    const uint8_t *sub;                 // 8K: dd1a.5-6
    const uint8_t *sub2;                // 4K: dd1.7
    const uint8_t *n51, *n53;           // 1K each: 51xx.bin, 53xx.bin
    const uint8_t *wave;                // 256: 136007.110, the WSG's waveforms
} dd_roms_t;

// what the picture is made from, kept at a VBLANK
typedef struct {
    uint8_t vram[0x400];                // 8000-83ff: the text layer's codes
    uint8_t obj[0x80], pos[0x80], flp[0x80];   // 8b80, 9380, 9b80: the 64 sprites
    uint8_t video_q;                    // the video latch's outputs (a000-a007)
} dd_vstate_t;

// the board's memory, for the picture and the tests
extern uint8_t dd_vram[0x800], dd_ram1[0x400], dd_ram2[0x400], dd_ram3[0x400];
extern uint8_t dd_video_q, dd_misc_q;
extern er2055_t dd_earom;
extern wsg_t dd_wsg;
extern uint8_t dd_in0, dd_in1, dd_dswa, dd_dswb;   // active low, as MAME's ports
extern uint32_t dd_frames, dd_watchdog;

// Called at each VBLANK's start, where MAME draws the picture (frame_update)
// and before the VBLANK's IRQs: at = the board's time (dd_time's units).
extern void (*dd_on_frame)(uint64_t at);

// power on and the machine's reset, as MAME's; earom: the 64 bytes kept
// (NULL: all 0xff, as MAME with no file)
void dd_init(const dd_roms_t *r, const uint8_t *earom);
// run until the board's time reaches t (DD_CLOCK cycles from power on)
void dd_run_to(uint64_t t);
// the board's time: DD_CLOCK cycles from power on, where every CPU has got to
uint64_t dd_time(void);
// the video state now
void dd_keep(dd_vstate_t *v);
// the wait loops and LDIRs taken whole (lib/z80's z80_idle_wait); on by
// default, off for a trace
void dd_idle(bool on);
extern uint32_t dd_idle_turns;
// the WSG's writes that changed a register, and those dropped as the same
extern uint32_t dd_wsg_writes, dd_wsg_same;

// one of MAME's timeslices (the tests')
void dd_step(void);
// MAME's machine time now: whole seconds and attoseconds past them
void dd_machine_time(uint32_t *seconds, int64_t *attos);

#ifdef DD_TRACE
extern void (*dd_z80_trace)(int cpu);   // before each Z80 instruction
extern void (*dd_tap)(int cpu, uint16_t a, uint8_t d);   // each write to the WSG
#endif
