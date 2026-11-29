// ddcv.c -- see ddcv.h.
#include "ddcv.h"

#include <math.h>
#include <string.h>

#include "cvscale.h"

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#define DDCV_HOT __attribute__((section(".time_critical.ddcv")))
#else
#define DDCV_HOT
#endif

uint32_t ddcv_runs, ddcv_runs3;

// ---- colours ------------------------------------------------------------------------------
// The board's 32 colours (0-15 the playfield and text, 16-31 the sprites)
// as TMS9918 colours, picked by eye against MAME's picture. The console
// has no orange or brown, so the dirt's four bands are dark yellow, light
// red, medium red and dark red: darker going down, as in the arcade. (A
// checkerboard of two colours for the orange was tried: text on it lost
// its strokes.) The later rounds' greys have only the console's one grey
// (and black) to go to.
enum { BLACK = 1, MGREEN = 2, DBLUE = 4, LBLUE = 5, DRED = 6, CYAN = 7, MRED = 8, LRED = 9, DYELLOW = 10,
       LYELLOW = 11, DGREEN = 12, MAGENTA = 13, GRAY = 14, WHITE = 15 };
static const uint8_t play_tms[32] = {
    BLACK,   DYELLOW, WHITE,   LRED,  MGREEN, MRED, LYELLOW, DRED,    // 000000 ffb800 dedeff de6800 00b800 b82100 dede00 970000
    DBLUE,   GRAY,    MRED,    GRAY,  BLACK,  DGREEN, LYELLOW, BLACK, // 0000ae 686851 ff0000 9797ae 474751 476851 b89751 000000
    BLACK,   MRED,    DYELLOW, MGREEN, CYAN,  WHITE, LYELLOW, LRED,   // sprites: 000000 ff0000 ffb800 00b800 00b8ff dedeff dede00 ff6800
    GRAY,    DRED,    BLACK,   MAGENTA, LBLUE, DBLUE, MAGENTA, BLACK, // b89751 974700 472100 ff68ff 0068ff 0047ff 9700ae (clear)
};
// the margins: the same, with the status rows' blue (the sky behind 1UP
// and HIGH SCORE) black, so the text stands on black as the rest does
static uint8_t hud_tms[32];

// how far apart two TMS9918 colours look (OKLab, x 256)
static uint16_t dist[16][16];

static void oklab(uint32_t rgb, float *o) {
    float c[3];
    for (int i = 0; i < 3; i++) {
        const float v = (float)((rgb >> (16 - 8 * i)) & 0xff) / 255.0f;
        c[i] = v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
    }
    const float l = cbrtf(0.4122214708f * c[0] + 0.5363325363f * c[1] + 0.0514459929f * c[2]);
    const float m = cbrtf(0.2119034982f * c[0] + 0.6806995451f * c[1] + 0.1073969566f * c[2]);
    const float s = cbrtf(0.0883024619f * c[0] + 0.2817188376f * c[1] + 0.6299787005f * c[2]);
    o[0] = 0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s;
    o[1] = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s;
    o[2] = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
}

static void colours_init(void) {
    float lab[16][3];
    for (int i = 1; i < 16; i++) oklab(arc_tms_rgb[i], lab[i]);
    for (int a = 1; a < 16; a++)
        for (int b = 1; b < 16; b++) {
            const float d0 = lab[a][0] - lab[b][0], d1 = lab[a][1] - lab[b][1], d2 = lab[a][2] - lab[b][2];
            dist[a][b] = (uint16_t)(sqrtf(d0 * d0 + d1 * d1 + d2 * d2) * 256.0f + 0.5f);
        }
    memcpy(hud_tms, play_tms, sizeof hud_tms);
    hud_tms[8] = BLACK;
}

// A run of more than two colours: the two that leave the least wrong,
// each colour counted by its pixels, a sprite's twice (pens 16 and up), so
// a sprite keeps its colours against the dirt; the rest to the nearer.
DDCV_HOT static void two_colours(uint8_t *c, const uint8_t *pen) {
    uint8_t col[8], w[16] = {0};
    int n = 0;
    for (int i = 0; i < 8; i++) {
        if (!w[c[i]]) col[n++] = c[i];
        w[c[i]] = (uint8_t)(w[c[i]] + (pen[i] >= 16 ? 2 : 1));
    }
    if (n <= 2) return;
    ddcv_runs3++;
    uint32_t best = UINT32_MAX;
    uint8_t ba = col[0], bb = col[1];
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            const uint8_t a = col[i], b = col[j];
            uint32_t e = 0;
            for (int k = 0; k < n; k++) {
                const uint8_t x = col[k];
                if (x == a || x == b) continue;
                e += (uint32_t)w[x] * (dist[x][a] < dist[x][b] ? dist[x][a] : dist[x][b]);
            }
            if (e < best || (e == best && w[a] + w[b] > w[ba] + w[bb])) {
                best = e;
                ba = a;
                bb = b;
            }
        }
    for (int i = 0; i < 8; i++)
        if (c[i] != ba && c[i] != bb) c[i] = dist[c[i]][ba] <= dist[c[i]][bb] ? ba : bb;
}

static arc_black_t bw;

// 8 pens to the console at byte a of its tables
DDCV_HOT static void run(arc_screen_t *s, unsigned a, const uint8_t *pen, const uint8_t *tms) {
    uint8_t c[8];
    bool black = true;
    for (int i = 0; i < 8; i++) {
        c[i] = tms[pen[i]];
        black &= c[i] == BLACK;
    }
    if (arc_black_skip(&bw, a, black)) return;
    ddcv_runs++;
    if (!black) two_colours(c, pen);
    arc_screen_span(s, a, c);
}

static inline unsigned at(int x, int y) { return (unsigned)((y >> 3) * 256 + (x >> 3) * 8 + (y & 7)); }

// ---- what changed --------------------------------------------------------------------------
static dd_vstate_t cur, last;           // the picture being drawn, and the one before
static ddv_frame_t frame;               // its sprites
static bool have_last;
static uint32_t dirty[DDV_H / 8];       // a bit for each cell (tc) of each row of cells (tr)
static uint8_t cell_of[0x400][2];       // video RAM's byte i: its cell (tc, tr) on the turned screen, unflipped

static void mark(int x, int y, int w, int h) {
    int tc0 = x >> 3, tc1 = (x + w - 1) >> 3, tr0 = y >> 3, tr1 = (y + h - 1) >> 3;
    if (tc0 < 0) tc0 = 0;
    if (tc1 > 27) tc1 = 27;
    if (tr0 < 2) tr0 = 2;               // sprites are only in the play area's lines
    if (tr1 > 33) tr1 = 33;
    if (tc0 > tc1) return;
    const uint32_t bits = (uint32_t)((2u << tc1) - (1u << tc0));
    for (int tr = tr0; tr <= tr1; tr++) dirty[tr] |= bits;
}

static void mark_sprite(const dd_vstate_t *v, int offs) {
    ddv_spr_t p[8];
    const int n = ddv_sprite(v, offs, (v->video_q >> 7) & 1, p);
    for (int i = 0; i < n; i++) mark(p[i].x, p[i].y, 16, 16);
}

static void all_dirty(void) {
    for (int tr = 0; tr < DDV_H / 8; tr++) dirty[tr] = (1u << 28) - 1;
}

// ---- the margins ---------------------------------------------------------------------------
// Each margin cell shows one of the status rows' cells (its tc, tr), or
// black. Margin column m is the console's column m (0-5) or m + 21 (27-31).
#define MCOLS 11
#define HUD_BLACK (-1)
#define HUD_NONE  (-2)                  // not drawn yet
static int16_t hud_src[24][MCOLS];      // what each margin cell shows (tr * 32 + tc), for this picture
static int16_t hud_drawn[24][MCOLS];    // and what it shows on the console
static bool credit_mode = false, hud_mode_set = false;

static inline int mcol(int col) { return col < 6 ? col : col - 21; }
static inline int console_col(int m) { return m < 6 ? m : m + 21; }

static void hud_put(int col, int row, int tc, int tr) { hud_src[row][mcol(col)] = (int16_t)(tr * 32 + tc); }

static void hud_layout(bool credit) {
    for (int r = 0; r < 24; r++)
        for (int m = 0; m < MCOLS; m++) hud_src[r][m] = HUD_BLACK;
    for (int k = 0; k < 6; k++) {
        hud_put(k, 0, 1 + k, 0);        // 1UP and its score
        hud_put(k, 1, 1 + k, 1);
        hud_put(k, 3, 20 + k, 0);       // 2UP and its score
        hud_put(k, 4, 20 + k, 1);
        hud_put(k, 8, 11 + k, 1);       // the high score
    }
    for (int k = 0; k < 4; k++) hud_put(k, 6, 9 + k, 0);     // HIGH
    for (int k = 0; k < 5; k++) hud_put(k, 7, 14 + k, 0);    // SCORE
    for (int k = 0; k < 5; k++) hud_put(27 + k, 22, 22 + k, 34);   // ROUND
    for (int k = 0; k < 4; k++) hud_put(28 + k, 23, 24 + k, 35);   // and its number
    if (credit) {
        for (int k = 0; k < 6; k++) hud_put(k, 22, 2 + k, 34);     // CREDIT
        for (int k = 0; k < 4; k++) hud_put(2 + k, 23, 8 + k, 34); // and the count
    } else {
        for (int g = 0; g < 3; g++)     // the lives: three to a row, from the bottom up
            for (int k = 0; k < 6; k++) {
                hud_put(k, 22 - 2 * g, 6 * g + k, 34);
                hud_put(k, 23 - 2 * g, 6 * g + k, 35);
            }
    }
}

// is "CREDIT" in the bottom row (the attract mode's), rather than the lives
static bool credit_shown(const dd_vstate_t *v) {
    static const uint8_t credit[6] = {0x1c, 0x2b, 0x1e, 0x1d, 0x22, 0x2d};
    for (int k = 0; k < 6; k++)
        if ((ddv_fg_code(v, 2 + k, 34) & 0x7f) != credit[k]) return false;
    return true;
}

DDCV_HOT static void hud_draw(arc_screen_t *s, const uint32_t *was_dirty) {
    uint32_t bands = 0;
    for (int row = 0; row < 24; row++)
        for (int m = 0; m < MCOLS; m++) {
            const int src = hud_src[row][m];
            if (src == hud_drawn[row][m] && (src < 0 || !((was_dirty[src >> 5] >> (src & 31)) & 1))) continue;
            hud_drawn[row][m] = (int16_t)src;
            uint8_t cell[8][8];
            if (src < 0) {
                memset(cell, 0, sizeof cell);
            } else {
                const int x = (src & 31) * 8, y = (src >> 5) * 8;
                ddv_render(&cur, &frame, &cell[0][0], 8, x, y, x, y, x + 8, y + 8);
            }
            const int col = console_col(m);
            for (int y = 0; y < 8; y++) run(s, at(col * 8, row * 8 + y), cell[y], hud_tms);
            bands |= 1u << row;
        }
    for (int b = 0; b < 24; b++)
        if ((bands >> b) & 1) arc_screen_band(s, (unsigned)b);
}

// ---- the start --------------------------------------------------------------------------
void ddcv_init(arc_screen_t *s) {
    static bool once;
    if (!once) {
        once = true;
        colours_init();
        for (int i = 0; i < 0x400; i++) cell_of[i][0] = cell_of[i][1] = 0xff;
        for (int col = 0; col < 36; col++)      // tilemap_scan, as ddvideo.c's
            for (int row = 0; row < 28; row++) {
                const int r = row + 2, c = col - 2;
                const int i = (c & 0x20) ? r + ((c & 0x1f) << 5) : c + (r << 5);
                cell_of[i][0] = (uint8_t)(27 - row);    // tc
                cell_of[i][1] = (uint8_t)col;           // tr
            }
    }
    ddcv_redraw();
    hud_mode_set = false;
    hud_layout(false);
    static const uint8_t zeros[8] = {0};
    for (int y = 0; y < 192; y++)               // the margins black
        for (int m = 0; m < MCOLS; m++) run(s, at(console_col(m) * 8, y), zeros, hud_tms);
    for (int b = 0; b < 24; b++) arc_screen_band(s, (unsigned)b);
}

void ddcv_redraw(void) {
    memset(&bw, 0, sizeof bw);
    for (int r = 0; r < 24; r++)
        for (int m = 0; m < MCOLS; m++) hud_drawn[r][m] = HUD_NONE;
    have_last = false;
}

// ---- a picture -------------------------------------------------------------------------
DDCV_HOT void ddcv_begin(const dd_vstate_t *v) {
    cur = *v;
    ddv_frame(&cur, &frame);
    if (!have_last || last.video_q != cur.video_q) {
        all_dirty();
    } else {
        // the text's cells that changed
        const bool flip = (cur.video_q >> 7) & 1;
        for (int w = 0; w < 0x400; w += 4) {
            uint32_t a, b;
            memcpy(&a, &cur.vram[w], 4);
            memcpy(&b, &last.vram[w], 4);
            if (a == b) continue;
            for (int i = w; i < w + 4; i++) {
                if (cur.vram[i] == last.vram[i] || cell_of[i][0] == 0xff) continue;
                int tc = cell_of[i][0], tr = cell_of[i][1];
                if (flip) {             // flipped: MAME's (35 - col, 27 - row)
                    tc = 27 - tc;
                    tr = 35 - tr;
                }
                dirty[tr] |= 1u << tc;
            }
        }
        // the sprites that moved or changed: where they were and where they are
        for (int offs = 0; offs < 0x80; offs += 2) {
            if (cur.obj[offs] == last.obj[offs] && cur.obj[offs + 1] == last.obj[offs + 1] &&
                cur.pos[offs] == last.pos[offs] && cur.pos[offs + 1] == last.pos[offs + 1] &&
                cur.flp[offs] == last.flp[offs])
                continue;
            mark_sprite(&last, offs);
            mark_sprite(&cur, offs);
        }
    }
    last = cur;
    have_last = true;
    // the margins' layout, which can change with the picture
    const bool credit = credit_shown(&cur);
    if (!hud_mode_set || credit != credit_mode) {
        hud_mode_set = true;
        credit_mode = credit;
        hud_layout(credit);
    }
}

DDCV_HOT void ddcv_part(arc_screen_t *s, int p) {
    if (p == 0) {                       // the margins, from the status rows
        static uint32_t was[DDV_H / 8];
        static const int rows[4] = {0, 1, 34, 35};
        for (int i = 0; i < 4; i++) {
            was[rows[i]] = dirty[rows[i]];
            dirty[rows[i]] = 0;
        }
        hud_draw(s, was);
        return;
    }
    // the play area's row of blocks by: 32 of the arcade's lines (cells
    // tr0 to tr0 + 3) to 24 of the console's, in 7 blocks of 32 x 32 to 24 x 24
    const int by = (p - 1) / DDCV_SPLIT, half = (p - 1) % DDCV_SPLIT, tr0 = 2 + 4 * by;
    const bool last_part = half == DDCV_SPLIT - 1;
    const int bx0 = DDCV_SPLIT == 1 || half == 0 ? 0 : 4, bx1 = DDCV_SPLIT == 1 || half == 1 ? 7 : 4;
    uint32_t rows = 0;
    for (int tr = tr0; tr < tr0 + 4; tr++) {
        rows |= dirty[tr];
        if (last_part) dirty[tr] = 0;
    }
    if (!rows) return;
    for (int bx = bx0; bx < bx1; bx++) {
        // a block is drawn again if a cell in it changed, or the one either
        // side of it (cvscale34 looks a pixel past each side). src holds
        // the arcade's x from x0 = 32 bx - 8; the block's 32 columns are 8
        // to 39, and cvscale34 reads 7 to 40, so those are drawn (and
        // outside the picture, 0)
        if (!(rows & ((uint32_t)(0x3fu << (4 * bx)) >> 1))) continue;
        static uint8_t src[32][48], out[24][30];
        const int x0 = 32 * bx - 8, xa = x0 + 7 < 0 ? 0 : x0 + 7, xb = x0 + 41 > DDV_W ? DDV_W : x0 + 41;
        if (xa > x0 + 7)
            for (int y = 0; y < 32; y++) src[y][7] = 0;
        if (xb < x0 + 41)
            for (int y = 0; y < 32; y++) src[y][40] = 0;
        ddv_render(&cur, &frame, &src[0][0], 48, x0, tr0 * 8, xa, tr0 * 8, xb, tr0 * 8 + 32);
        cvscale34(&src[0][0], 48, 48, 32, 8, 40, &out[0][0], 30);
        for (int y = 0; y < 24; y++)
            for (int k = 0; k < 3; k++) run(s, at(DDCV_X + 24 * bx + 8 * k, 24 * by + y), &out[y][6 + 8 * k], play_tms);
    }
    if (last_part)
        for (int b = 3 * by; b < 3 * by + 3; b++) arc_screen_band(s, (unsigned)b);
}

void ddcv_picture(arc_screen_t *s, const dd_vstate_t *v) {
    ddcv_begin(v);
    for (int p = 0; p < DDCV_PARTS; p++) ddcv_part(s, p);
    arc_screen_done(s);
}
