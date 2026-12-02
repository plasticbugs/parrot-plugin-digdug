// digdug_dips.h -- made by tools/mkdips.py from MAME 0.288's digdug (Dig Dug (rev 2)); don't edit.
// Its ports: 0 DSWA, 1 DSWB.
// Command: tools/mkdips.py digdug --title 'DIG DUG' -o src/digdug_dips.h
#pragma once
#include "dips/dips.h"

static const dips_switch_t digdug_dips_sw[] = {
    {"BONUS LIFE", 0, 0x38, 0, 16},   // DSWA Bonus Life
    {"LIVES", 0, 0xc0, 16, 4},   // DSWA Lives
    {"DIFFICULTY", 1, 0x03, 20, 4},   // DSWB Difficulty
    {"CONTINUE", 1, 0x08, 24, 2},   // DSWB Allow Continue
    {"DEMO SOUNDS", 1, 0x10, 26, 2},   // DSWB Demo Sounds
    {"COIN A", 1, 0xc0, 28, 4},   // DSWB Coin A
};

static const dips_option_t digdug_dips_opt[] = {
    {0x20, 0 | DIPS_NE, 0xc0, 0xc0, "10K,40K,EVERY 40K"},
    {0x10, 0 | DIPS_NE, 0xc0, 0xc0, "10K,50K,EVERY 50K"},
    {0x30, 0 | DIPS_NE, 0xc0, 0xc0, "20K,60K,EVERY 60K"},
    {0x08, 0 | DIPS_NE, 0xc0, 0xc0, "20K,70K,EVERY 70K"},
    {0x28, 0 | DIPS_NE, 0xc0, 0xc0, "10K AND 40K ONLY"},
    {0x18, 0 | DIPS_NE, 0xc0, 0xc0, "20K AND 60K ONLY"},
    {0x38, 0 | DIPS_NE, 0xc0, 0xc0, "10K ONLY"},
    {0x00, 0 | DIPS_NE, 0xc0, 0xc0, "NONE"},
    {0x20, 0, 0xc0, 0xc0, "20K,60K,EVERY 60K"},
    {0x10, 0, 0xc0, 0xc0, "30K,80K,EVERY 80K"},
    {0x30, 0, 0xc0, 0xc0, "20K AND 50K ONLY"},
    {0x08, 0, 0xc0, 0xc0, "20K AND 60K ONLY"},
    {0x28, 0, 0xc0, 0xc0, "30K AND 70K ONLY"},
    {0x18, 0, 0xc0, 0xc0, "20K ONLY"},
    {0x38, 0, 0xc0, 0xc0, "30K ONLY"},
    {0x00, 0, 0xc0, 0xc0, "NONE"},
    {0x00, DIPS_ALWAYS, 0, 0, "1"},
    {0x40, DIPS_ALWAYS, 0, 0, "2"},
    {0x80, DIPS_ALWAYS, 0, 0, "3"},
    {0xc0, DIPS_ALWAYS, 0, 0, "5"},
    {0x00, DIPS_ALWAYS, 0, 0, "EASY"},
    {0x02, DIPS_ALWAYS, 0, 0, "MEDIUM"},
    {0x01, DIPS_ALWAYS, 0, 0, "HARD"},
    {0x03, DIPS_ALWAYS, 0, 0, "HARDEST"},
    {0x08, DIPS_ALWAYS, 0, 0, "NO"},
    {0x00, DIPS_ALWAYS, 0, 0, "YES"},
    {0x10, DIPS_ALWAYS, 0, 0, "OFF"},
    {0x00, DIPS_ALWAYS, 0, 0, "ON"},
    {0x40, DIPS_ALWAYS, 0, 0, "2 COINS/1 CREDIT"},
    {0x00, DIPS_ALWAYS, 0, 0, "1 COIN/1 CREDIT"},
    {0xc0, DIPS_ALWAYS, 0, 0, "2 COINS/3 CREDITS"},
    {0x80, DIPS_ALWAYS, 0, 0, "1 COIN/2 CREDITS"},
};

static const dips_game_t digdug_dips = {
    "DIG DUG", "digdug", 2, 6, 0,
    {0x99, 0x24},
    {0xf8, 0xdb},
    digdug_dips_sw, digdug_dips_opt,
};
