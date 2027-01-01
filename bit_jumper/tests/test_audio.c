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

/* The theme: 128 steps of 7 frames, with its two dropouts and two fills. */
static void test_theme(void)
{
    int step, f, hit, wave;
    int lowest = 255, highest = 0;

    sid_audio_init(SID_TRACK_COBALT);
    CHECK(SID_TRACK_COBALT >= BJ_SID_COUNT, "a save could hold the theme");
    CHECK(sid_regs[SID_REG_RESFILT] == 0xD3 &&
          sid_regs[SID_REG_VOLUME] == 0x1F, "filter not set up");

    for (step = 0; step < 2 * SID_COBALT_LOOP; ++step) {
        int at = step % SID_COBALT_LOOP;
        int fill = (at >= 60 && at <= 63) || at >= 124;
        int quiet = !fill && ((at >= 32 && at < 60) || at >= 112);

        CHECK(sid_audio.step == at, "step %d is %d", step, sid_audio.step);
        sid_audio_tick(0);
        wave = V(2, SID_REG_CTRL);
        hit = wave & SID_CTRL_GATE;
        if (fill) {
            CHECK(hit && (wave & SID_CTRL_NOISE) && freq(2) == 0x3000,
                  "no snare in the fill at %d", at);
        }
        if (quiet) {
            /* Only hats are left: no kick, no snare. */
            CHECK(!hit || freq(2) == 0xD000, "beat in the dropout at %d", at);
        }
        if (at == 0) {
            CHECK(hit && (wave & SID_CTRL_TRIANGLE) &&
                  freq(0) == SID_PAL_FREQ[NOTE_E2], "no downbeat");
        }
        if (at == 63) {
            CHECK(freq(0) == SID_PAL_FREQ[NOTE_B1], "no B1 at the turn");
        }
        for (f = 1; f < 7; ++f) {
            sid_audio_tick(0);
        }
        CHECK(sid_audio.frame == 0, "step %d is not 7 frames", at);
        if (sid_regs[SID_REG_CUTOFF_HI] < lowest) {
            lowest = sid_regs[SID_REG_CUTOFF_HI];
        }
        if (sid_regs[SID_REG_CUTOFF_HI] > highest) {
            highest = sid_regs[SID_REG_CUTOFF_HI];
        }
    }
    CHECK(lowest == 0x22 && highest >= 0x50 && highest <= 0x68,
          "cutoff ran %02x..%02x", lowest, highest);

    /* A deck tune afterwards gets the filter out of its way again. */
    sid_audio_set_track(BJ_SID_NEON_DRIFT);
    CHECK(!sid_regs[SID_REG_RESFILT] && sid_regs[SID_REG_VOLUME] == 0x0F &&
          V(1, SID_REG_SR) == 0x50, "theme settings left behind");
    CHECK(!strcmp(sid_audio_track_name(SID_TRACK_COBALT), "COBALT_WALK.SID"),
          "theme name");
}

/* HANDSHAKE_9600: eight bars of 16 steps, 6 frames each. */
static void test_handshake(void)
{
    static const uint8_t opening[SID_STEPS] = {
        NOTE_FS4, 0, NOTE_A4, NOTE_B4, 0, NOTE_D5, NOTE_A4, 0,
        NOTE_B4, NOTE_E5, 0, NOTE_D5, NOTE_B4, NOTE_A4, NOTE_FS4, 0
    };
    int step, f, noise = 0;

    sid_audio_init(BJ_SID_HANDSHAKE);
    for (step = 0; step < 2 * SID_SHAKE_LOOP; ++step) {
        int at = step % SID_SHAKE_LOOP, bar = at / 16;

        CHECK(sid_audio.step == at, "step %d is %d", at, sid_audio.step);
        for (f = 0; f < 6; ++f) {
            sid_audio_tick(0);
            if (bar == 0 && at < 15) {
                CHECK(V(0, SID_REG_CTRL) ==
                          (SID_CTRL_TRIANGLE | SID_CTRL_GATE) &&
                      freq(0) == SID_PAL_FREQ[NOTE_B1], "no hum at %d", at);
            }
            if (bar == 0 && f == 0) {
                CHECK(opening[at] ? freq(1) == SID_PAL_FREQ[opening[at]] &&
                                        (V(1, SID_REG_CTRL) & SID_CTRL_GATE)
                                  : !(V(1, SID_REG_CTRL) & SID_CTRL_GATE),
                      "dialling wrong at %d", at);
            }
            if (bar == 4 && at >= 64 + 10) {
                CHECK(freq(1) == 0x8BB0, "answer tone %04x at %d", freq(1),
                      at);
            }
            if (bar == 7 && at < 112 + 12) {
                noise += V(2, SID_REG_CTRL) ==
                         (SID_CTRL_NOISE | SID_CTRL_GATE);
                CHECK(sid_regs[SID_REG_VOLUME] == 0x2F &&
                      sid_regs[SID_REG_RESFILT] == 0xA4, "no bandpass");
            } else {
                CHECK(sid_regs[SID_REG_VOLUME] == 0x1F, "no lowpass");
            }
        }
        CHECK(sid_audio.frame == 0, "step %d is not 6 frames", at);
    }
    CHECK(noise == 2 * 12 * 6, "training noise broke off: %d", noise);

    /* An effect in the noise is heard as it is, and the noise comes back. */
    sid_audio_init(BJ_SID_HANDSHAKE);
    while (sid_audio.step < 114) {
        sid_audio_tick(0);
    }
    sid_audio_sfx(SID_SFX_SHOT);
    sid_audio_tick(0);
    CHECK(!sid_regs[SID_REG_RESFILT] &&
          !(V(2, SID_REG_CTRL) & SID_CTRL_NOISE), "effect in the band");
    while (sid_audio.sfx_ticks) {
        sid_audio_tick(0);
    }
    sid_audio_tick(0);
    CHECK(V(2, SID_REG_CTRL) == (SID_CTRL_NOISE | SID_CTRL_GATE),
          "noise did not come back");

    sid_audio_set_track(BJ_SID_NEON_DRIFT);
    CHECK(!sid_regs[SID_REG_RESFILT] && sid_regs[SID_REG_VOLUME] == 0x0F,
          "handshake settings left behind");
    CHECK(!strcmp(sid_audio_track_name(BJ_SID_HANDSHAKE),
                  "HANDSHAKE_9600.SID"), "handshake name");
}

static void tick(void)
{
    sid_audio_tick(0);
}

/* A song stopped on any frame leaves silence, and an effect that was on plays
 * to its end. The hiss in HANDSHAKE_9600 once went on until the next effect. */
static void test_stop(void)
{
    static int16_t out[SID_SYNTH_RATE / 5];
    SidSynth synth;
    int track, stop, i, sfx, held, peak;

    for (track = 0; track < SID_TRACK_ALL; ++track) {
        for (stop = 1; stop <= SID_COBALT_LOOP * 7; ++stop) {
            for (sfx = 0; sfx < 2; ++sfx) {
                sid_audio_init((uint8_t)track);
                for (i = 0; i < stop; ++i) {
                    if (sfx && i == stop - 1) {
                        sid_audio_sfx(SID_SFX_GLITCH);
                    }
                    sid_audio_tick(0);
                }
                sid_audio_set_track(BJ_SID_SFX_ONLY);
                for (held = 0; held < 20 && sid_audio.sfx_ticks; ++held) {
                    sid_audio_tick(0);
                }
                CHECK(held == (sfx ? 10 : 0), "effect held %d frames", held);
                sid_audio_tick(0);
                CHECK(!((V(0, SID_REG_CTRL) | V(1, SID_REG_CTRL) |
                         V(2, SID_REG_CTRL)) & SID_CTRL_GATE),
                      "track %d stopped at %d plays on", track, stop);
            }
        }
    }

    /* And by ear, from the middle of the hiss. */
    sid_audio_init(BJ_SID_HANDSHAKE);
    sid_synth_init(&synth, SID_SYNTH_RATE);
    while (sid_audio.step < 118) {
        sid_synth_render(&synth, out, SID_SYNTH_RATE / 50, tick);
    }
    sid_audio_set_track(BJ_SID_SFX_ONLY);
    sid_synth_render(&synth, out, SID_SYNTH_RATE / 5, tick);
    sid_synth_render(&synth, out, SID_SYNTH_RATE / 5, tick);
    for (i = peak = 0; i < SID_SYNTH_RATE / 5; ++i) {
        peak = out[i] > peak ? out[i] : -out[i] > peak ? -out[i] : peak;
    }
    CHECK(peak == 0, "hiss left over: %d", peak);
}

/* Loudest sample of a saw note sent through the lowpass at this cutoff. */
static int peak_at(uint8_t note, uint8_t cutoff_hi, int gain)
{
    static int16_t out[SID_SYNTH_RATE];
    SidSynth synth;
    int i, peak = 0;

    sid_audio_init(BJ_SID_SFX_ONLY);
    V(0, SID_REG_FREQ_LO) = SID_PAL_FREQ[note] & 0xFF;
    V(0, SID_REG_FREQ_HI) = SID_PAL_FREQ[note] >> 8;
    V(0, SID_REG_SR) = 0xF0;
    V(0, SID_REG_CTRL) = SID_CTRL_SAW | SID_CTRL_GATE;
    sid_regs[SID_REG_CUTOFF_HI] = cutoff_hi;
    sid_regs[SID_REG_RESFILT] = 0x01;              /* voice 1, no resonance */
    sid_regs[SID_REG_VOLUME] = 0x1F;
    sid_synth_init(&synth, SID_SYNTH_RATE);
    if (gain >= 0) {
        synth.gain = gain;
    }
    sid_synth_render(&synth, out, SID_SYNTH_RATE, 0);
    for (i = SID_SYNTH_RATE / 2; i < SID_SYNTH_RATE; ++i) {
        if (out[i] > peak) {
            peak = out[i];
        }
    }
    return peak;
}

static int filtered_peak(uint8_t note, uint8_t cutoff_hi)
{
    return peak_at(note, cutoff_hi, -1);
}

/* The master volume: all of it, a quarter of it, none of it. */
static void test_gain(void)
{
    int full = filtered_peak(NOTE_A5, 0xFF);
    int part = peak_at(NOTE_A5, 0xFF, SID_SYNTH_GAIN / 4);

    CHECK(full > 1000 && peak_at(NOTE_A5, 0xFF, SID_SYNTH_GAIN) == full,
          "full volume is not what it was");
    CHECK(part >= full / 4 - 1 && part <= full / 4 + 1, "not a quarter");
    CHECK(!peak_at(NOTE_A5, 0xFF, 0), "not silent");
}

static void test_filter(void)
{
    int closed = filtered_peak(NOTE_A5, 0x04);
    int open = filtered_peak(NOTE_A5, 0xFF);

    CHECK(open > 5000 && closed * 4 < open, "lowpass: %d shut, %d open",
          closed, open);
    CHECK(filtered_peak(NOTE_C2, 0xFF) < 32767, "clipped");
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
    test_theme();
    test_handshake();
    test_stop();
    test_synth();
    test_filter();
    test_gain();
    return failures;
}
