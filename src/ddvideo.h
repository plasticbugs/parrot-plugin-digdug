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

// the graphics ROMs and PROMs, as MAME's regions hold them
typedef struct {
    const uint8_t *gfx1;                // 2K: dd1.9, the text layer's characters
    const uint8_t *gfx2;                // 16K: dd1.15, 14, 13, 12, the sprites
    const uint8_t *gfx3;                // 4K: dd1.11, the playfield's characters
    const uint8_t *gfx4;                // 4K: dd1.10b, the playfield's four maps
    const uint8_t *proms;               // 0x220: 136007.113 (palette), .111 (sprites), .112 (playfield)
} ddv_roms_t;

extern uint32_t ddv_rgb[32];            // each colour, 0xRRGGBB

// the graphics decoded, turned (ddv_init); the ROMs may go after it but
// gfx4, which it keeps a pointer to
void ddv_init(const ddv_roms_t *r);

// A picture's sprites, worked out once from a VBLANK's state (ddv_sprites),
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

// Draw the part x0 <= x < x1, y0 <= y < y1 of the picture (turned
// coordinates) into pic (DDV_W x DDV_H): the playfield, the text, then
// the sprites, as MAME draws them.
void ddv_render(const dd_vstate_t *v, const ddv_frame_t *f, uint8_t *pic, int x0, int y0, int x1, int y1);

// the 8 x 8 text-layer cell at turned column tc (0-27), row tr (0-35):
// its code and colour, and whether the playfield's tile there is plain
// (for the margins)
uint8_t ddv_fg_code(const dd_vstate_t *v, int tc, int tr);
