// ddroms.h -- Dig Dug's ROMs (MAME's digdug, rev 2) by size and CRC-32,
// for lib/arcade's arcroms.h: where each one goes. The program ROMs, the
// custom chips' programs, the sound PROMs and the playfield's maps stay;
// the graphics and the palette PROMs go into a scratch buffer, to be
// decoded (ddvideo.c) and given back.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "arcade/arcroms.h"
#include "ddboard.h"
#include "ddvideo.h"

#define DD_NROMS 21
#define DD_SCRATCH 0x5a20               // the graphics and PROMs in the scratch buffer

extern uint8_t dd_rom_main[0x4000], dd_rom_sub[0x2000], dd_rom_sub2[0x1000];
extern uint8_t dd_rom_51[0x400], dd_rom_53[0x400], dd_rom_snd[0x200], dd_rom_map[0x1000];

// the list, with the graphics placed in scratch (DD_SCRATCH bytes of it)
void dd_roms_list(arc_rom_t *roms, uint8_t *scratch);
// the board's and the picture's ROMs, once they're loaded
void dd_roms_board(dd_roms_t *b);
void dd_roms_video(ddv_roms_t *v, const uint8_t *scratch);
