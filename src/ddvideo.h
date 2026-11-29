// license:BSD-3-Clause
// copyright-holders:Nicola Salmoria
//
// ddvideo.h -- Dig Dug's picture as MAME 0.288's digdug.cpp draws it: the
// playfield from its own ROM (bg), the text layer over it (fg) and 64
// sprites, with the palette PROMs through MAME's resistor weights.
//
// The picture is kept turned as the arcade's monitor shows it (ROT90): 224
// across and 288 down, a byte a pixel, each byte one of the 32 colours
// (0-15 the tiles', 16-31 the sprites'). MAME's own bitmap is the same
// picture before turning: its pixel (x, y) is ours at (223 - y, x).
//
// Ported by the Parrot Cart contributors. MAME's license is BSD-3-Clause.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "ddboard.h"

#define DDV_W 224
#define DDV_H 288
#define DDV_TOP 16                      // the play area: lines 16 to 271
#define DDV_PLAY_H 256

// Where the graphics ROMs and PROMs are loaded, as MAME's regions hold
// them (ddroms.c). ddv_init() then decodes the graphics where they are, so
// they take no more RAM than the ROMs do.
extern uint8_t *const ddv_gfx1;         // 2K: dd1.9, the text layer's characters
extern uint8_t *const ddv_gfx2;         // 16K: dd1.15, 14, 13, 12, the sprites
extern uint8_t *const ddv_gfx3;         // 4K: dd1.11, the playfield's characters
extern uint8_t ddv_proms[0x220];        // 136007.113 (palette), .111 (sprites), .112 (playfield)

extern uint32_t ddv_rgb[32];            // each colour, 0xRRGGBB

// the graphics decoded and turned, in place, and the palette; map is the
// playfield's four maps (dd1.10b, 4K), kept as they are
void ddv_init(const uint8_t *map);

// A picture's sprites, worked out once from a VBLANK's state (ddv_frame),
// then drawn into any part of it.
typedef struct {
    int16_t x, y;                       // its top left in the turned picture
    uint8_t code, colour, flipx, flipy; // flipx, flipy: MAME's (before turning)
} ddv_spr_t;
typedef struct {
    ddv_spr_t s[64 * 4 * 2];            // each 16 x 16 piece, and its copy 256 across (wraparound)
    int n;
    bool flip;
    uint8_t bg_select, bg_bank, bg_disable, tx_mode;
} ddv_frame_t;
void ddv_frame(const dd_vstate_t *v, ddv_frame_t *f);
// one sprite's pieces (the sprite RAM's offs, 0-0x7e by 2; flip: the
// screen's), into s (8 at most); returns how many, those outside the
// picture left out
int ddv_sprite(const dd_vstate_t *v, int offs, bool flip, ddv_spr_t *s);

// Draw the part x0 <= x < x1, y0 <= y < y1 of the picture (turned
// coordinates, within DDV_W x DDV_H) into out, where the picture's (x, y)
// is out[(y - oy) * stride + x - ox]: the playfield, the text, then the
// sprites, as MAME draws them.
void ddv_render(const dd_vstate_t *v, const ddv_frame_t *f, uint8_t *out, int stride, int ox, int oy, int x0, int y0,
                int x1, int y1);

// the text layer's code at turned column tc (0-27), row tr (0-35), unflipped
uint8_t ddv_fg_code(const dd_vstate_t *v, int tc, int tr);
