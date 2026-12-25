/* Tests for the soundtrack sequencer and the PC synth. */
#include <stdio.h>
#include <string.h>

#include "sid_audio.h"
#include "../pc_shell/sid_synth.h"

static int failures;

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            ++failures;                                           \
            printf("FAIL audio line %d: ", __LINE__);             \
            printf(__VA_ARGS__);                                  \
            printf("\n");                                         \
        }                                                         \
    } while (0)

#define V(n, r) sid_regs[(n) * SID_VOICE_REGS + (r)]

static unsigned freq(int n)
{
    return V(n, SID_REG_FREQ_LO) | V(n, SID_REG_FREQ_HI) << 8;
}

/* Frames from the start of one step to the start of the next. */
static int step_length(uint8_t flags)
{
    int n = 0;
    uint8_t from;

    while (sid_audio.frame) {
        sid_audio_tick(flags);
    }
    from = sid_audio.step;
    while (sid_audio.step == from) {
        sid_audio_tick(flags);
        ++n;
    }
    return n;
}

static void test_tracks(void)
{
    static const int base[4] = { 6, 5, 6, 7 };
    int t, step, i;

    for (t = 0; t < 4; ++t) {
        const SidTrackDef *d = &CYBERDECK_SID_TRACKS[t];

        sid_audio_init((uint8_t)t);
        for (step = 0; step < 2 * SID_STEPS; ++step) {
            int at = step % SID_STEPS;

            sid_audio_tick(0);
            for (i = 0; i < 2; ++i) {
                uint8_t note = i ? d->lead_seq[at] : d->bass_seq[at];

                if (note == NOTE_REST) {
                    CHECK(!(V(i, SID_REG_CTRL) & SID_CTRL_GATE),
                          "rest gated: track %d step %d", t, at);
                } else {
                    CHECK(freq(i) == SID_PAL_FREQ[note] &&
                          V(i, SID_REG_CTRL) ==
                              (i ? d->voice2_wave : d->voice1_wave),
                          "note: track %d step %d voice %d", t, at, i);
                }
            }
            CHECK(!d->drum_seq[at] ||
                  V(2, SID_REG_CTRL) == (SID_CTRL_NOISE | SID_CTRL_GATE),
                  "no hit: track %d step %d", t, at);
            for (i = 1; i < base[t]; ++i) {
                sid_audio_tick(0);
            }
            CHECK(!(V(0, SID_REG_CTRL) & SID_CTRL_GATE) &&
                  !(V(1, SID_REG_CTRL) & SID_CTRL_GATE),
                  "note not released: track %d step %d", t, at);
        }
        sid_audio_init((uint8_t)t);
        CHECK(step_length(0) == base[t], "tempo");
        CHECK(step_length(SID_FLAG_SURGE) == (base[t] - 2 < 3 ? 3
                                              : base[t] - 2), "surge tempo");
        CHECK(step_length(SID_FLAG_SLIP) == base[t] + 3, "slip tempo");
    }
    CHECK(!strcmp(sid_audio_track_name(1), "BLACK_ICE.SID") &&
          !strcmp(sid_audio_track_name(4), "SFX_ONLY"), "names");
}

static void test_effects(void)
{
    int i, t;

    /* Each effect holds voice 3 for its 6-10 frames, then drums return. */
    for (i = SID_SFX_THRUST; i < SID_SFX_COUNT; ++i) {
        int held = 0;

        sid_audio_init(BJ_SID_BLACK_ICE);      /* a hit on every step */
        sid_audio_tick(0);
        sid_audio_sfx((uint8_t)i);
        sid_audio_tick(0);
        CHECK(sid_audio.sfx == i && !(V(2, SID_REG_CTRL) & SID_CTRL_GATE),
              "effect %d should restart its envelope", i);
        while (sid_audio.sfx_ticks) {
            sid_audio_tick(0);
            ++held;
        }
        CHECK(held >= 6 && held <= 10, "effect %d held %d frames", i, held);
        for (t = 0; t < 6; ++t) {
            sid_audio_tick(0);
            if (V(2, SID_REG_CTRL) == (SID_CTRL_NOISE | SID_CTRL_GATE) &&
                freq(2) >= 0x3000) {
                break;
            }
        }
        CHECK(t < 6, "drums did not return after effect %d", i);
    }

    /* Priority: a blast is not cut off by a shot, but cuts one off. */
    sid_audio_init(BJ_SID_SFX_ONLY);
    sid_audio_events(BJ_EV_SHOT | BJ_EV_WALL_DOWN | BJ_EV_JUMP);
    sid_audio_tick(0);
    CHECK(sid_audio.sfx == SID_SFX_EXPLODE, "priority: %d", sid_audio.sfx);
    sid_audio_events(BJ_EV_SHOT);
    sid_audio_tick(0);
    CHECK(sid_audio.sfx == SID_SFX_EXPLODE, "shot cut the blast off");

    /* The jet hisses for as long as it burns. */
    sid_audio_init(BJ_SID_SFX_ONLY);
    for (t = 0; t < 60; ++t) {
        sid_audio_tick(SID_FLAG_THRUST);
    }
    CHECK(sid_audio.sfx == SID_SFX_THRUST && sid_audio.sfx_ticks > 0, "jet");
    for (t = 0; t < 12; ++t) {
        sid_audio_tick(0);
    }
    CHECK(!sid_audio.sfx_ticks && !(V(2, SID_REG_CTRL) & SID_CTRL_GATE),
          "jet did not stop");

    /* SFX_ONLY: no music at all. */
    sid_audio_init(BJ_SID_SFX_ONLY);
    for (t = 0; t < 100; ++t) {
        sid_audio_tick(0);
        CHECK(!((V(0, SID_REG_CTRL) | V(1, SID_REG_CTRL) |
                 V(2, SID_REG_CTRL)) & SID_CTRL_GATE), "SFX_ONLY played");
    }
}

/* One saw note must come out of the synth at the pitch asked for. */
static void test_synth(void)
{
    static int16_t out[SID_SYNTH_RATE];
    SidSynth synth;
    int i, rises = 0, peak = 0;

    sid_audio_init(BJ_SID_SFX_ONLY);
    V(0, SID_REG_FREQ_LO) = SID_PAL_FREQ[NOTE_A4] & 0xFF;
    V(0, SID_REG_FREQ_HI) = SID_PAL_FREQ[NOTE_A4] >> 8;
    V(0, SID_REG_SR) = 0xF0;
    V(0, SID_REG_CTRL) = SID_CTRL_SAW | SID_CTRL_GATE;
    sid_synth_init(&synth, SID_SYNTH_RATE);
    sid_synth_render(&synth, out, SID_SYNTH_RATE, 0);
    for (i = 1; i < SID_SYNTH_RATE; ++i) {
        rises += out[i - 1] - out[i] > 1000;      /* each saw reset */
        if (out[i] > peak) {
            peak = out[i];
        }
    }
    CHECK(rises >= 437 && rises <= 442, "A4 came out at %d Hz", rises);
    CHECK(peak > 6000, "too quiet: %d", peak);

    V(0, SID_REG_CTRL) = SID_CTRL_SAW;            /* gate off */
    sid_synth_render(&synth, out, SID_SYNTH_RATE, 0);
    CHECK(out[SID_SYNTH_RATE - 1] == 0, "note never released");
}

int test_audio(void)
{
    test_tracks();
    test_effects();
    test_synth();
    return failures;
}
