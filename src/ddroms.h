// ddroms.h -- Dig Dug's ROMs (MAME's digdug, rev 2) by size and CRC-32,
// for lib/arcade's arcroms.h: where each one goes. Each goes where it
// stays: the graphics into ddvideo.c's arrays, which ddv_init() decodes in
// place.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "arcade/arcroms.h"
#include "ddboard.h"
#include "ddvideo.h"

#define DD_NROMS 21

extern uint8_t dd_rom_main[0x4000], dd_rom_sub[0x2000], dd_rom_sub2[0x1000];
extern uint8_t dd_rom_51[0x400], dd_rom_53[0x400], dd_rom_snd[0x200], dd_rom_map[0x1000];

// the list
void dd_roms_list(arc_rom_t *roms);
// the board's ROMs, once they're loaded
void dd_roms_board(dd_roms_t *b);
