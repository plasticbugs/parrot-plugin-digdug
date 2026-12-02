// ddgame.c -- see ddgame.h.
#include "ddgame.h"

#include "ddboard.h"
#include "ddcv.h"
#include "ddroms.h"
#include "ddsnd.h"
#include "ddvideo.h"

arc_screen_t ddg_screen;
arc_run_t ddg_run;
arc_parts_t ddg_parts;
arc_heal_t ddg_heal;
arc_dac_t ddg_dac;
static arc_coin_t coin;
static ddsnd_t snd;
static dd_vstate_t keep[2];             // the board at the VBLANK each list's picture is made from

static void on_frame(uint64_t at) { dd_keep(&keep[arc_run_vblank(&ddg_run, at)]); }

void ddg_start(const uint8_t *earom) {
    ddv_init(dd_rom_map);               // (once: it turns the graphics in place)
    arc_screen_init(&ddg_screen);
    ddg_restart(earom);
}

// (the screen's copy of the console's tables kept: the page's lists left it right)
void ddg_restart(const uint8_t *earom) {
    static dd_roms_t br;
    dd_roms_board(&br);
    dd_on_frame = on_frame;
    dd_init(&br, earom);
    ddcv_init(&ddg_screen);
    arc_dac_init(&ddg_dac);
    arc_heal_init(&ddg_heal);
    ddsnd_init(&snd, &dd_wsg);
    arc_parts_start(&ddg_parts, DDCV_PARTS, DDG_BUDGET_US, 4);
    arc_run_start(&ddg_run, dd_time(), ARC_CYCLES_Q16(DD_CLOCK), DDSND_LEAD, 4);
    coin = (arc_coin_t){0};
}

void ddg_redraw(void) {
    ddcv_init(&ddg_screen);
    arc_parts_start(&ddg_parts, DDCV_PARTS, DDG_BUDGET_US, 4);
}

// MAME's 4-way stick (digital_joystick::frame_update): opposite ways
// cancel; on a change to a diagonal, the way that came on last wins, and
// if both came on together, the left or right
static uint8_t way4(uint8_t joy) {
    static uint8_t previous, current4;
    uint8_t cur = joy & 15;
    if ((cur & 5) == 5) cur &= (uint8_t)~5;
    if ((cur & 10) == 10) cur &= (uint8_t)~10;
    if (cur != previous) {
        current4 = cur;
        if ((current4 & 5) && (current4 & 10)) {
            current4 ^= current4 & previous;
            if ((current4 & 5) && (current4 & 10)) current4 &= (uint8_t)~5;
        }
    }
    previous = cur;
    return current4;
}

size_t ddg_list(uint8_t *out, const ddg_in_t *in) {
    const uint32_t t0 = ddg_us();
    // the controls, as the 51XX reads them (low = pressed)
    const bool coin_on = arc_coin(&coin, in->coin);
    dd_in0 = (uint8_t)(0xf0 | (~way4(in->joy) & 0x0f));
    dd_in1 = (uint8_t)~((in->fire ? 0x01 : 0) | (in->start1 ? 0x04 : 0) | (in->start2 ? 0x08 : 0) | (coin_on ? 0x10 : 0));

    dd_run_to(arc_run_next(&ddg_run));

    // the picture: a new one when the last one's parts are drawn and sent
    if (arc_parts_idle(&ddg_parts)) {
        const int k = arc_run_picture(&ddg_run, arc_heal_busy(&ddg_heal, &ddg_screen));
        if (k >= 0) {
            ddcv_begin(&keep[k]);
            arc_parts_begin(&ddg_parts);
        }
    } else {
        arc_run_wait(&ddg_run);
    }
    while (arc_parts_next(&ddg_parts, t0, ddg_us())) {
        ddcv_part(&ddg_screen, ddg_parts.next);
        if (arc_parts_done(&ddg_parts, ddg_us())) arc_screen_done(&ddg_screen);
    }

    // the sound, and the list
    int16_t samples[ARC_PCM_N];
    ddsnd_samples(&snd, samples);
    const arc_pcm_t *p = arc_dac_samples(&ddg_dac, samples, ARC_PCM_N);
    arc_heal_tables(&ddg_heal, &ddg_screen, 32);
    return arc_heal_list(&ddg_heal, &ddg_screen, out, arc_screen_pcm_list(&ddg_screen, out, p));
}
