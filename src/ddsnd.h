// license:BSD-3-Clause
// ddsnd.h -- Dig Dug's sound for the cart: its WSG (lib/wsg, MAME's
// namco_wsg_device tick for tick) made into a list's samples for the
// three-tone DAC (lib/arcade's arcdac.h). Dig Dug has no other sound.
#pragma once
#include <stdint.h>

#include "arcade/arclist.h"
#include "wsg/wsg.h"

#define DDSND_LEAD 2600                 // the board's cycles the samples are made behind it
// MAME's route gain (0.90 x 10 / 16) and the DAC's levels for MAME's 1.0:
// 1,900 measures -23.0 dBFS with tools/loudness.sh, inside the cartridges'
// range (lib/wsg's Mappy uses 2,000)
#define DDSND_ROUTE 0.5625f
#ifndef DDSND_LEVELS
#define DDSND_LEVELS 1900.0f
#endif

typedef struct {
    wsg_t *w;
    wsg_pcm_t pcm;
} ddsnd_t;

void ddsnd_init(ddsnd_t *s, wsg_t *w);
// the next list's ARC_PCM_N samples
void ddsnd_samples(ddsnd_t *s, int16_t *out);
