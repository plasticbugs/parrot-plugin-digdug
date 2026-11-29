// license:BSD-3-Clause
// ddsnd.c -- see ddsnd.h (lib/wsg/README.md, "The cart's samples").
#include "ddsnd.h"

void ddsnd_init(ddsnd_t *s, wsg_t *w) {
    s->w = w;
    wsg_pcm_init(&s->pcm, (uint64_t)w->rate * ARC_PCM_PERIOD_T, (uint64_t)ARC_PCM_N * ARC_CONSOLE_HZ,
                 (float)ARC_PCM_N * (float)ARC_CONSOLE_HZ / (float)ARC_PCM_PERIOD_T, 15.0f);
}

void ddsnd_samples(ddsnd_t *s, int16_t *out) {
    wsg_pcm(s->w, &s->pcm, DDSND_ROUTE * DDSND_LEVELS * 64.0f, out, ARC_PCM_N);
}
