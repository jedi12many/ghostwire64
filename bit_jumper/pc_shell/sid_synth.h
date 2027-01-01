/*
 * Just enough of a SID to hear core/sid_audio.c on a PC: three voices with
 * triangle, saw, pulse or noise, ADSR envelopes and the multimode filter (an
 * approximation: no chip's exact curve). No ring modulation. Integer maths
 * only and no Raylib, so the tests can run it.
 */
#ifndef SID_SYNTH_H
#define SID_SYNTH_H

#include <stdint.h>

#define SID_SYNTH_RATE 44100
#define SID_PAL_CLOCK  985248u
#define SID_SYNTH_GAIN 256     /* as loud as it goes, and as it starts out */

typedef struct {
    uint32_t phase;          /* the SID's 24-bit accumulator, scaled up     */
    uint32_t noise;          /* 23-bit shift register                       */
    uint32_t level;          /* envelope, 0..255 << 16                      */
    uint8_t attacking;
    uint8_t gate;
} SidVoice;

typedef struct {
    SidVoice voice[3];
    uint32_t rate;
    uint32_t until_frame;    /* samples left before the next 50 Hz frame    */
    int32_t low, band;       /* the filter's two integrators                */
    int gain;                /* of it all, 0..SID_SYNTH_GAIN                */
} SidSynth;

void sid_synth_init(SidSynth *s, uint32_t rate);

/* Render count mono samples from sid_regs, calling frame() fifty times a
 * second of audio so that the registers change on time. */
void sid_synth_render(SidSynth *s, int16_t *out, int count,
                      void (*frame)(void));

#endif
