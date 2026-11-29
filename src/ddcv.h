// ddcv.h -- Dig Dug's picture on the console (a Graphics II bitmap through
// lib/arcade's arc_screen_t).
//
// The play area (the turned picture's lines 16-271, 224 x 256) is scaled
// by 3/4 with the SDK's cvscale34 to 168 x 192, at x 48 to 215. The status
// rows (lines 0-15 and 272-287) go into the margins at the arcade's size,
// a cell at a time: 1UP, 2UP and the high score at the top of the left
// margin, the lives (or CREDIT) at its bottom, ROUND at the bottom of the
// right one.
//
// A picture is drawn in parts, all from the state kept at one VBLANK:
// part 0 the margins, parts 1-8 the play area's rows of 32 lines (24 on
// the console). Only what changed since the last picture is drawn again:
// the cells whose text changed, and where the sprites were or are.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "arcade/arcscreen.h"
#include "ddboard.h"
#include "ddvideo.h"

#define DDCV_X     48                   // the play area's left edge on the console
#define DDCV_PARTS 9                    // the margins, then 8 rows of the play area

// all of the screen to be drawn, the margins black
void ddcv_init(arc_screen_t *s);
// a new picture from v (copied: the slot it came from can be kept over)
void ddcv_begin(const dd_vstate_t *v);
// part p of it (0 .. DDCV_PARTS - 1)
void ddcv_part(arc_screen_t *s, int p);
// the whole picture at once: ddcv_begin, every part, arc_screen_done
void ddcv_picture(arc_screen_t *s, const dd_vstate_t *v);
// everything drawn again at the next picture (after the console lost its tables)
void ddcv_redraw(void);

// the 8-pixel runs drawn, and those with more than two colours (for a bench)
extern uint32_t ddcv_runs, ddcv_runs3;
