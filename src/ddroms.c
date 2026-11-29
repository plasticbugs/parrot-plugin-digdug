// ddroms.c -- see ddroms.h. Names, sizes and CRC-32s from MAME 0.288's
// ROM_START(digdug) in galaga.cpp, and namco51.cpp's and namco53.cpp's.
#include "ddroms.h"

uint8_t dd_rom_main[0x4000], dd_rom_sub[0x2000], dd_rom_sub2[0x1000];
uint8_t dd_rom_51[0x400], dd_rom_53[0x400], dd_rom_snd[0x200], dd_rom_map[0x1000];

void dd_roms_list(arc_rom_t *r) {
    const arc_rom_t list[DD_NROMS] = {
        {"dd1a.1", 0x1000, 0xa80ec984, dd_rom_main},
        {"dd1a.2", 0x1000, 0x559f00bd, dd_rom_main + 0x1000},
        {"dd1a.3", 0x1000, 0x8cbc6fe1, dd_rom_main + 0x2000},
        {"dd1a.4", 0x1000, 0xd066f830, dd_rom_main + 0x3000},
        {"dd1a.5", 0x1000, 0x6687933b, dd_rom_sub},
        {"dd1a.6", 0x1000, 0x843d857f, dd_rom_sub + 0x1000},
        {"dd1.7", 0x1000, 0xa41bce72, dd_rom_sub2},
        {"dd1.9", 0x0800, 0xf14a6fe1, ddv_gfx1},
        {"dd1.15", 0x1000, 0xe22957c8, ddv_gfx2},
        {"dd1.14", 0x1000, 0x2829ec99, ddv_gfx2 + 0x1000},
        {"dd1.13", 0x1000, 0x458499e9, ddv_gfx2 + 0x2000},
        {"dd1.12", 0x1000, 0xc58252a0, ddv_gfx2 + 0x3000},
        {"dd1.11", 0x1000, 0x7b383983, ddv_gfx3},
        {"dd1.10b", 0x1000, 0x2cf399c2, dd_rom_map},
        {"136007.113", 0x0020, 0x4cb9da99, ddv_proms},
        {"136007.111", 0x0100, 0x00c7c419, ddv_proms + 0x20},
        {"136007.112", 0x0100, 0xe9b3e08e, ddv_proms + 0x120},
        {"136007.110", 0x0100, 0x7a2815b4, dd_rom_snd},
        {"136007.109", 0x0100, 0x77245b66, dd_rom_snd + 0x100},   // timing, not used
        {"51xx.bin", 0x0400, 0xc2f57ef8, dd_rom_51},
        {"53xx.bin", 0x0400, 0xb326fecb, dd_rom_53},
    };
    for (int i = 0; i < DD_NROMS; i++) r[i] = list[i];
}

void dd_roms_board(dd_roms_t *b) {
    *b = (dd_roms_t){.main = dd_rom_main, .sub = dd_rom_sub, .sub2 = dd_rom_sub2, .n51 = dd_rom_51, .n53 = dd_rom_53,
                     .wave = dd_rom_snd};
}
