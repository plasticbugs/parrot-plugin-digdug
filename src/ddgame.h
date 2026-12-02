// ddgame.h -- Dig Dug's loop, a list at a time: the board run for the
// list's time (lib/arcade's arcrun.h), its picture drawn in parts
// (ddcv.h), its sound through the DAC, and the list made. main.c gives it
// the controls and publishes the list; test/bench.c runs the same thing
// in tools/armcount.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "arcade/arcdac.h"
#include "arcade/arcrun.h"
#include "arcade/arcscreen.h"

// the controls for a list
typedef struct {
    uint8_t joy;                        // the stick: 1 up, 2 right, 4 down, 8 left (1: held)
    bool fire, coin, start1, start2;    // held
} ddg_in_t;

#ifndef DDG_BUDGET_US
#define DDG_BUDGET_US 13000             // the picture's parts are drawn while the list's time so far is under this
#endif

extern arc_screen_t ddg_screen;
extern arc_run_t ddg_run;
extern arc_parts_t ddg_parts;
extern arc_heal_t ddg_heal;
extern arc_dac_t ddg_dac;

// the plugin's clock in microseconds (main.c: time_us_32(); a bench: bench_us())
uint32_t ddg_us(void);

// after the ROMs are in place (ddroms.h): the picture's tables, the board
// at power on with the EAROM's 64 bytes (NULL: a new one), the loop
void ddg_start(const uint8_t *earom);
// the board at power on again (its switches changed), the picture kept
// as the console has it and drawn whole again
void ddg_restart(const uint8_t *earom);
// the whole picture drawn again over whatever the console shows (the
// settings page's), the board carrying on
void ddg_redraw(void);
// one list into out (CVF_LIST_MAX of room); returns its length
size_t ddg_list(uint8_t *out, const ddg_in_t *in);
