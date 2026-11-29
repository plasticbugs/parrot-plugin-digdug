// license:BSD-3-Clause
// copyright-holders:Nicola Salmoria
//
// ddvideo.c -- Dig Dug's picture (ddvideo.h): MAME 0.288's digdug.cpp
// (palette, tilemaps, sprites) and galaga.cpp's graphics layouts, drawn
// straight into the turned picture.
//
// Ported by the Parrot Cart contributors. MAME's license is BSD-3-Clause.
#include "ddvideo.h"

#include <string.h>

#include "resnet/resnet.h"

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#define DDV_HOT __attribute__((section(".time_critical.ddv")))
#else
#define DDV_HOT
#endif

uint32_t ddv_rgb[32];
static const uint8_t *bgmap;            // gfx4: four maps of 1K
// Each is first the ROM as loaded, then (ddv_init) each code turned in
// its own bytes: a code's ROM bytes and its turned rows are the same size.
static union { uint8_t rom[0x800]; uint8_t rot[256][8]; } fg;      // row qy, bit 7 - qx
static union { uint8_t rom[0x1000]; uint16_t rot[256][8]; } bg;    // row qy, 2 bits a pixel, qx 0 at the top
static union { uint8_t rom[0x4000]; uint32_t rot[256][16]; } spr;  // the same, 16 pixels a row
#define fg_rot  fg.rot
#define bg_rot  bg.rot
#define spr_rot spr.rot
uint8_t *const ddv_gfx1 = fg.rom;
uint8_t *const ddv_gfx2 = spr.rom;
uint8_t *const ddv_gfx3 = bg.rom;
uint8_t ddv_proms[0x220];
static uint8_t bg_col[64][4];           // a playfield colour's 4 pens: the colour (0-15)
static uint8_t spr_col[64][4];          // a sprite colour's 4 pens: the colour (16-30), 0xff clear

// ---- the palette and the graphics ------------------------------------------------------------
void ddv_init(const uint8_t *map) {
    // digdug_palette
    const uint8_t *p = ddv_proms;
    static const int resistances[3] = {1000, 470, 220};
    double rweights[3], gweights[3], bweights[2];
    compute_resistor_weights(0, 255, -1.0, 3, &resistances[0], rweights, 0, 0, 3, &resistances[0], gweights, 0, 0, 2,
                             &resistances[1], bweights, 0, 0);
    for (int i = 0; i < 32; i++) {
        const uint8_t c = p[i];
        const int rr = combine_weights(rweights, (c >> 0) & 1, (c >> 1) & 1, (c >> 2) & 1);
        const int gg = combine_weights(gweights, (c >> 3) & 1, (c >> 4) & 1, (c >> 5) & 1);
        const int bb = combine_weights(bweights, (c >> 6) & 1, (c >> 7) & 1);
        ddv_rgb[i] = (uint32_t)rr << 16 | (uint32_t)gg << 8 | (uint32_t)bb;
    }
    for (int i = 0; i < 256; i++) {     // sprites: 0x10-0x1f, 0x1f clear (transpen_mask 0x1f)
        const uint8_t c = (uint8_t)((p[0x20 + i] & 0x0f) | 0x10);
        spr_col[i >> 2][i & 3] = c == 0x1f ? 0xff : c;
        bg_col[i >> 2][i & 3] = p[0x120 + i] & 0x0f;   // bg_select's lookup
    }

    // charlayout_digdug: 1 bit, pixel x is bit x of row y. Turned, the
    // picture's (qx, qy) in a cell is the character's (qy, 7 - qx).
    for (int c = 0; c < 256; c++) {
        uint8_t g[8];
        memcpy(g, &fg.rom[c * 8], 8);
        for (int qy = 0; qy < 8; qy++) {
            uint8_t row = 0;
            for (int qx = 0; qx < 8; qx++) row = (uint8_t)(row << 1 | ((g[7 - qx] >> qy) & 1));
            fg_rot[c][qy] = row;
        }
    }
    // charlayout_2bpp: planes 0 and 4, x 64-67 then 0-3, a row a byte
    for (int c = 0; c < 256; c++) {
        uint8_t g[16];
        memcpy(g, &bg.rom[c * 16], 16);
        for (int qy = 0; qy < 8; qy++) {
            uint16_t row = 0;
            for (int qx = 0; qx < 8; qx++) {
                const int px = qy, py = 7 - qx;
                const uint8_t b = g[(px < 4 ? 8 : 0) + py];
                const int s = px & 3;
                const int pen = ((b >> (7 - s)) & 1) << 1 | ((b >> (3 - s)) & 1);
                row = (uint16_t)(row << 2 | pen);
            }
            bg_rot[c][qy] = row;
        }
    }
    // spritelayout_galaga: 16 x 16, planes 0 and 4, x in groups of 4 bytes
    // 8 apart, y in halves 32 bytes apart. Turned: (qx, qy) is (qy, 15 - qx).
    for (int c = 0; c < 256; c++) {
        uint8_t g[64];
        memcpy(g, &spr.rom[c * 64], 64);
        for (int qy = 0; qy < 16; qy++) {
            uint32_t row = 0;
            for (int qx = 0; qx < 16; qx++) {
                const int px = qy, py = 15 - qx;
                const uint8_t b = g[(px >> 2) * 8 + (py >> 3) * 32 + (py & 7)];
                const int s = px & 3;
                const int pen = ((b >> (7 - s)) & 1) << 1 | ((b >> (3 - s)) & 1);
                row = row << 2 | (uint32_t)pen;
            }
            spr_rot[c][qy] = row;
        }
    }
    bgmap = map;
}

// ---- a VBLANK's sprites -------------------------------------------------------------------
int ddv_sprite(const dd_vstate_t *v, int offs, bool flip, ddv_spr_t *out) {
    static const int gfx_offs[2][2] = {{0, 1}, {2, 3}};
    int sprite = v->obj[offs];
    const int color = v->obj[offs + 1] & 0x3f;
    const int sx = v->pos[offs + 1] - 40 + 1;
    int sy = 256 - v->pos[offs] + 1;    // sprites are buffered and delayed by one scanline
    int flipx = v->flp[offs] & 0x01;
    int flipy = (v->flp[offs] & 0x02) >> 1;
    const int size = (sprite & 0x80) >> 7;
    if (size) sprite = (sprite & 0xc0) | ((sprite & ~0xc0) << 2);
    sy -= 16 * size;
    sy = (sy & 0xff) - 32;              // fix wraparound
    if (flip) {
        flipx ^= 1;
        flipy ^= 1;
    }
    int n = 0;
    for (int y = 0; y <= size; y++)
        for (int x = 0; x <= size; x++)
            for (int w = 0; w < 2; w++) {   // the piece, then its copy 256 across
                const int X = ((sx + 16 * x) & 0xff) + w * 0x100, Y = sy + 16 * y;
                const int rx = 223 - Y - 15, ry = X;   // its top left, turned
                // the clip: MAME's x 16-271, y 0-223 (turned: lines 16-271, all across)
                if (ry > 271 || ry + 15 < 16 || rx > 223 || rx + 15 < 0) continue;
                ddv_spr_t *s = &out[n++];
                s->x = (int16_t)rx;
                s->y = (int16_t)ry;
                s->code = (uint8_t)((sprite + gfx_offs[y ^ (size * flipy)][x ^ (size * flipx)]) & 0xff);
                s->colour = (uint8_t)color;
                s->flipx = (uint8_t)flipx;
                s->flipy = (uint8_t)flipy;
            }
    return n;
}

void ddv_frame(const dd_vstate_t *v, ddv_frame_t *f) {
    const uint8_t q = v->video_q;
    f->bg_select = q & 3;               // bg_select_w (the latch's outputs & 0x33)
    f->bg_bank = q & 0x30;
    f->tx_mode = (q >> 2) & 1;          // tx_color_mode_w
    f->bg_disable = (q >> 3) & 1;       // bg_disable_w
    f->flip = (q >> 7) & 1;             // flip_screen_set
    f->n = 0;
    for (int offs = 0; offs < 0x80; offs += 2) f->n += ddv_sprite(v, offs, f->flip, &f->s[f->n]);
}

// ---- the tilemaps' cells ---------------------------------------------------------------------
// tilemap_scan: the 36 x 28 (MAME's columns x rows, before turning) to 32 x 32
static inline int scan(int col, int row) {
    row += 2;
    col -= 2;
    return (col & 0x20) ? row + ((col & 0x1f) << 5) : col + (row << 5);
}

uint8_t ddv_fg_code(const dd_vstate_t *v, int tc, int tr) { return v->vram[scan(tr, 27 - tc)]; }

static inline uint32_t rev2(uint32_t r, int n) {   // n 2-bit fields reversed
    uint32_t o = 0;
    for (int i = 0; i < n; i++, r >>= 2) o = o << 2 | (r & 3);
    return o;
}
static inline uint8_t rev8(uint8_t b) {
    b = (uint8_t)((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = (uint8_t)((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return (uint8_t)((b & 0xAA) >> 1 | (b & 0x55) << 1);
}

DDV_HOT void ddv_render(const dd_vstate_t *v, const ddv_frame_t *f, uint8_t *out, int stride, int ox, int oy, int x0,
                        int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > DDV_W) x1 = DDV_W;
    if (y1 > DDV_H) y1 = DDV_H;
    if (x0 >= x1 || y0 >= y1) return;
    const uint8_t *map = bgmap + (f->bg_select << 10);
    // the tiles: each cell of the turned picture is MAME's cell (col, row) =
    // (tr, 27 - tc); a flipped screen shows (35 - col, 27 - row) turned over
    for (int tr = y0 >> 3; tr <= (y1 - 1) >> 3; tr++)
        for (int tc = x0 >> 3; tc <= (x1 - 1) >> 3; tc++) {
            int col = tr, row = 27 - tc;
            if (f->flip) {
                col = 35 - col;
                row = 27 - row;
            }
            const int ti = scan(col, row);
            // the playfield: code from the map, colour from its top bits
            const uint8_t bcode = map[ti];
            const int bcolour = (f->bg_disable ? 0xf : (bcode >> 4)) | f->bg_bank;
            const uint8_t *bc = bg_col[bcolour];
            // the text: transparent where its bit is 0
            const uint8_t code = v->vram[ti];
            const int fcolour = f->tx_mode ? code & 0x0f : ((code >> 4) & 0x0e) | ((code >> 3) & 2);
            const int fcode = (code & 0x7f) | (f->flip ? 0x80 : 0);
            // flips: a tile's own (the text's TILE_FLIPX when flipped) and the
            // screen's, which MAME XORs; MAME's x is our row order, its y our bits
            const int tfx = f->flip ^ f->flip, tfy = f->flip;   // text: FLIPX ^ flip, FLIPY flip
            const int bfx = f->flip, bfy = f->flip;
            const int ya = tr * 8 > y0 ? tr * 8 : y0, yb = tr * 8 + 8 < y1 ? tr * 8 + 8 : y1;
            const int xa = tc * 8 > x0 ? tc * 8 : x0, xb = tc * 8 + 8 < x1 ? tc * 8 + 8 : x1;
            for (int y = ya; y < yb; y++) {
                const int qy = y & 7;
                uint16_t brow = bg_rot[bcode][bfx ? 7 - qy : qy];
                uint8_t frow = fg_rot[fcode][tfx ? 7 - qy : qy];
                if (bfy) brow = (uint16_t)rev2(brow, 8);
                if (tfy) frow = rev8(frow);
                uint8_t *o = out + (y - oy) * stride;
                if (xb - xa == 8 && !frow) {    // (most rows: all 8, no text)
                    uint8_t *q = o + xa - ox;
                    q[0] = bc[brow >> 14 & 3];
                    q[1] = bc[brow >> 12 & 3];
                    q[2] = bc[brow >> 10 & 3];
                    q[3] = bc[brow >> 8 & 3];
                    q[4] = bc[brow >> 6 & 3];
                    q[5] = bc[brow >> 4 & 3];
                    q[6] = bc[brow >> 2 & 3];
                    q[7] = bc[brow & 3];
                    continue;
                }
                for (int x = xa; x < xb; x++) {
                    const int qx = x & 7;
                    o[x - ox] = ((frow >> (7 - qx)) & 1) ? (uint8_t)fcolour : bc[(brow >> (14 - 2 * qx)) & 3];
                }
            }
        }
    // the sprites, in MAME's order, clipped to lines 16-271
    const int sy0 = y0 > 16 ? y0 : 16, sy1 = y1 < 272 ? y1 : 272;
    for (int i = 0; i < f->n; i++) {
        const ddv_spr_t *s = &f->s[i];
        if (s->x >= x1 || s->x + 16 <= x0 || s->y >= sy1 || s->y + 16 <= sy0) continue;
        const uint8_t *col = spr_col[s->colour];
        const int ya = s->y > sy0 ? s->y : sy0, yb = s->y + 16 < sy1 ? s->y + 16 : sy1;
        const int xa = s->x > x0 ? s->x : x0, xb = s->x + 16 < x1 ? s->x + 16 : x1;
        for (int y = ya; y < yb; y++) {
            const int qy = y - s->y;
            uint32_t row = spr_rot[s->code][s->flipx ? 15 - qy : qy];
            if (s->flipy) row = rev2(row, 16);
            uint8_t *o = out + (y - oy) * stride;
            for (int x = xa; x < xb; x++) {
                const uint8_t c = col[(row >> (30 - 2 * (x - s->x))) & 3];
                if (c != 0xff) o[x - ox] = c;
            }
        }
    }
}
