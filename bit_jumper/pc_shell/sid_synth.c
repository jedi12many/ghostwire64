#include "sid_synth.h"

#include <string.h>

#include "sid_audio.h"

#define FULL (255u << 16)

/* The SID's envelope times in ms; decay and release run three times as long
 * as the attack of the same setting. */
static const uint32_t attack_ms[16] = {
    2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000
};

void sid_synth_init(SidSynth *s, uint32_t rate)
{
    int i;

    memset(s, 0, sizeof *s);
    s->rate = rate;
    s->gain = SID_SYNTH_GAIN;
    for (i = 0; i < 3; ++i) {
        s->voice[i].noise = 0x7FFFF8u;
    }
}

/* How far the envelope moves per sample to cross its range in ms. */
static uint32_t env_step(uint32_t ms, uint32_t rate)
{
    uint32_t step = FULL / (ms * rate / 1000u);

    return step ? step : 1;
}

static void envelope(SidVoice *v, const uint8_t *r, uint32_t rate)
{
    uint8_t gate = r[SID_REG_CTRL] & SID_CTRL_GATE;
    uint32_t sustain = (uint32_t)(r[SID_REG_SR] >> 4) * 17u << 16;
    uint32_t step;

    if (gate && !v->gate) {
        v->attacking = 1;
    }
    v->gate = gate;

    if (!gate) {
        step = env_step(3 * attack_ms[r[SID_REG_SR] & 15], rate);
        v->level = v->level > step ? v->level - step : 0;
    } else if (v->attacking) {
        v->level += env_step(attack_ms[r[SID_REG_AD] >> 4], rate);
        if (v->level >= FULL) {
            v->level = FULL;
            v->attacking = 0;
        }
    } else if (v->level > sustain) {
        step = env_step(3 * attack_ms[r[SID_REG_AD] & 15], rate);
        v->level = v->level > sustain + step ? v->level - step : sustain;
    }
}

/* Advance one sample and return the 12-bit waveform, centred on zero. */
static int oscillator(SidVoice *v, const uint8_t *r, uint32_t rate)
{
    uint32_t freq = r[SID_REG_FREQ_LO] | (uint32_t)r[SID_REG_FREQ_HI] << 8;
    uint32_t width = (r[SID_REG_PW_LO] | (uint32_t)r[SID_REG_PW_HI] << 8) &
                     0xFFFu;
    uint32_t before = v->phase;
    uint32_t edges, out, bit;
    uint8_t ctrl = r[SID_REG_CTRL];

    v->phase += (uint32_t)(((uint64_t)freq * SID_PAL_CLOCK << 8) / rate);

    /* The noise register shifts each time accumulator bit 19 comes round. */
    for (edges = ((v->phase >> 28) - (before >> 28)) & 15u; edges; --edges) {
        bit = ((v->noise >> 22) ^ (v->noise >> 17)) & 1u;
        v->noise = ((v->noise << 1) | bit) & 0x7FFFFFu;
    }

    if (ctrl & SID_CTRL_NOISE) {
        out = (v->noise >> 11) & 0xFFFu;
    } else if (ctrl & SID_CTRL_PULSE) {
        out = (v->phase >> 20) >= width ? 0xFFFu : 0;
    } else if (ctrl & SID_CTRL_SAW) {
        out = v->phase >> 20;
    } else if (ctrl & SID_CTRL_TRIANGLE) {
        out = (v->phase >> 19) & 0xFFFu;
        if (v->phase & 0x80000000u) {
            out ^= 0xFFFu;
        }
    } else {
        return 0;
    }
    return (int)out - 2048;
}

/* One sample through a state variable filter. The cutoff runs roughly evenly
 * from 30 Hz to 6.5 kHz; more resonance means less damping. */
static int filter(SidSynth *s, int in)
{
    uint32_t cut = (uint32_t)sid_regs[SID_REG_CUTOFF_HI] << 3 |
                   (sid_regs[SID_REG_CUTOFF_LO] & 7u);
    uint32_t hz = 30u + cut * 58u / 10u;
    int64_t f, q, high;
    uint8_t mode = sid_regs[SID_REG_VOLUME];
    int out = 0;

    if (hz > 6500u) {
        hz = 6500u;
    }
    f = (int64_t)hz * 411775 / s->rate;                  /* 2 pi hz / rate */
    q = 92682 - (sid_regs[SID_REG_RESFILT] >> 4) * 4588; /* 1.4 down to 0.36 */

    s->low += (int32_t)(f * s->band / 65536);
    high = in - s->low - q * s->band / 65536;
    s->band += (int32_t)(f * high / 65536);

    if (mode & 0x10) {
        out += s->low;
    }
    if (mode & 0x20) {
        out += s->band;
    }
    if (mode & 0x40) {
        out += (int)high;
    }
    return out;
}

void sid_synth_render(SidSynth *s, int16_t *out, int count,
                      void (*frame)(void))
{
    int i, n, wave, mix, routed, filtered;

    for (i = 0; i < count; ++i) {
        if (!s->until_frame) {
            if (frame) {
                frame();
            }
            s->until_frame = s->rate / 50u;
        }
        --s->until_frame;

        mix = 0;
        routed = 0;
        for (n = 0; n < 3; ++n) {
            const uint8_t *r = &sid_regs[n * SID_VOICE_REGS];

            wave = oscillator(&s->voice[n], r, s->rate);
            envelope(&s->voice[n], r, s->rate);
            wave = wave * (int)(s->voice[n].level >> 16) / 256;
            if (sid_regs[SID_REG_RESFILT] & (1u << n)) {
                routed += wave;
            } else {
                mix += wave;
            }
        }
        filtered = filter(s, routed);
        /* Three voices at full swing stay inside 16 bits; a resonant peak
         * can go over, and is clipped. */
        mix = (mix + filtered) * 4 *
              (sid_regs[SID_REG_VOLUME] & 15) / 15;
        mix = mix > 32767 ? 32767 : mix < -32768 ? -32768 : mix;
        out[i] = (int16_t)(mix * s->gain / SID_SYNTH_GAIN);
    }
}
