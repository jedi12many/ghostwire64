/* Sequencer and effects. See sid_audio.h. Frequency table and tracks are the
 * sound guide's own. */
#include "sid_audio.h"

const uint16_t SID_PAL_FREQ[NOTE_COUNT] = {
    0x0000, /* NOTE_REST */
    /* Octave 2 (Bass) */
    0x0457, 0x0499, 0x04DF, 0x0529, 0x0578, 0x05CB, 0x0623, 0x0680, 0x06E3, 0x074C, 0x07BB, 0x0831,
    /* Octave 3 */
    0x08AE, 0x0932, 0x09BE, 0x0A53, 0x0AF0, 0x0B96, 0x0C47, 0x0D01, 0x0DC7, 0x0E99, 0x0F77, 0x1062,
    /* Octave 4 (Lead) */
    0x115C, 0x1264, 0x137C, 0x14A5, 0x15E0, 0x172D, 0x188E, 0x1A03, 0x1B8F, 0x1D32, 0x1EEE, 0x20C5,
    /* Octave 5 (High Arpeggio) */
    0x22B8, 0x24C9, 0x26F8, 0x294B, 0x2BC0, 0x2E5A, 0x311C, 0x3406, 0x371E, 0x3A64, 0x3DDD, 0x418A
};

const SidTrackDef CYBERDECK_SID_TRACKS[BJ_SID_SFX_ONLY] = {
    /* TRACK 0: NEON_DRIFT.SID — Driving E-Minor Cyberpunk Pulse & Arpeggio (~134 BPM) */
    {
        "NEON_DRIFT.SID", 6, 0x21, 0x41, 0x06,
        { NOTE_E2, NOTE_E2, NOTE_E3, NOTE_E2, NOTE_G2, NOTE_G2, NOTE_A2, NOTE_G2,
          NOTE_E2, NOTE_E2, NOTE_E3, NOTE_E2, NOTE_B2, NOTE_A2, NOTE_G2, NOTE_D2 },
        { NOTE_E4, NOTE_G4, NOTE_B4, NOTE_E5, NOTE_B4, NOTE_G4, NOTE_E4, NOTE_REST,
          NOTE_D4, NOTE_FS4, NOTE_A4, NOTE_D5, NOTE_B4, NOTE_A4, NOTE_G4, NOTE_E4 },
        { 0, 1, 2, 1, 0, 1, 2, 1, 0, 1, 2, 1, 0, 1, 2, 2 }
    },

    /* TRACK 1: BLACK_ICE.SID — Menacing C-Phrygian Industrial Boss Theme (~150 BPM) */
    {
        "BLACK_ICE.SID", 5, 0x21, 0x21, 0x04,
        { NOTE_C2, NOTE_C2, NOTE_CS2, NOTE_C2, NOTE_C2, NOTE_C2, NOTE_G2, NOTE_FS2,
          NOTE_C2, NOTE_C2, NOTE_CS2, NOTE_C2, NOTE_F2, NOTE_E2, NOTE_DS2, NOTE_CS2 },
        { NOTE_C4, NOTE_REST, NOTE_CS4, NOTE_DS4, NOTE_FS4, NOTE_DS4, NOTE_CS4, NOTE_C4,
          NOTE_C5, NOTE_B4, NOTE_AS4, NOTE_FS4, NOTE_DS4, NOTE_REST, NOTE_CS4, NOTE_B3 },
        { 2, 1, 1, 1, 2, 1, 2, 1, 2, 1, 1, 1, 2, 1, 2, 2 }
    },

    /* TRACK 2: ZERO_COOL.SID — Bouncy C64 Electro-Funk Breakbeat (~138 BPM) */
    {
        "ZERO_COOL.SID", 6, 0x41, 0x11, 0x08,
        { NOTE_A2, NOTE_REST, NOTE_A3, NOTE_A2, NOTE_C3, NOTE_REST, NOTE_D3, NOTE_E3,
          NOTE_A2, NOTE_REST, NOTE_A3, NOTE_A2, NOTE_G3, NOTE_E3, NOTE_D3, NOTE_C3 },
        { NOTE_A4, NOTE_C5, NOTE_E5, NOTE_A5, NOTE_G5, NOTE_E5, NOTE_C5, NOTE_E5,
          NOTE_B4, NOTE_D5, NOTE_FS5, NOTE_B5, NOTE_A5, NOTE_FS5, NOTE_D5, NOTE_B4 },
        { 0, 1, 2, 0, 1, 1, 2, 1, 0, 1, 2, 0, 1, 2, 2, 1 }
    },

    /* TRACK 3: GHOST_DUB.SID — Hypnotic Deep Triangle Stealth Groove (~118 BPM) */
    {
        "GHOST_DUB.SID", 7, 0x11, 0x11, 0x08,
        { NOTE_D2, NOTE_REST, NOTE_D2, NOTE_A2, NOTE_D2, NOTE_REST, NOTE_F2, NOTE_REST,
          NOTE_C2, NOTE_REST, NOTE_C2, NOTE_G2, NOTE_C2, NOTE_REST, NOTE_E2, NOTE_REST },
        { NOTE_D4, NOTE_REST, NOTE_REST, NOTE_A4, NOTE_REST, NOTE_F4, NOTE_REST, NOTE_E4,
          NOTE_C4, NOTE_REST, NOTE_REST, NOTE_G4, NOTE_REST, NOTE_E4, NOTE_REST, NOTE_D4 },
        { 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 2, 1 }
    }
};

/* An effect is one swept note on voice 3. */
typedef struct {
    uint8_t ctrl;
    uint8_t frames;
    uint16_t freq;
    uint16_t sweep;              /* added every frame; wraps to go down     */
    uint8_t ad;
    uint8_t sr;
} SidSfxDef;

#define DOWN(x) ((uint16_t)(0x10000UL - (x)))

static const SidSfxDef effects[SID_SFX_COUNT] = {
    { 0x00, 0, 0x0000, 0x0000, 0x00, 0x00 },               /* none    */
    { 0x81, 6, 0x1800, 0x0040, 0x00, 0xA0 },               /* thrust  */
    { 0x41, 8, 0x0C00, 0x0180, 0x09, 0x00 },               /* jump    */
    { 0x21, 6, 0x3800, DOWN(0x0600), 0x08, 0x00 },         /* shot    */
    { 0x21, 8, 0x0800, 0x0600, 0x09, 0x00 },               /* dash    */
    { 0x11, 10, 0x2400, DOWN(0x0300), 0x0A, 0x00 },        /* slip    */
    { 0x11, 10, 0x1800, DOWN(0x0220), 0x0A, 0x00 },        /* slam    */
    { 0x81, 10, 0x1000, DOWN(0x0140), 0x0A, 0x00 },        /* explode */
    { 0x41, 10, 0x2000, 0x0D00, 0x00, 0xA0 }               /* glitch  */
};

/* Percussion: closed hat, snare. */
static const uint16_t drum_freq[2] = { 0xD000, 0x3000 };
static const uint8_t drum_ad[2] = { 0x02, 0x04 };

uint8_t sid_regs[SID_REG_COUNT];
SidAudioState sid_audio;

static uint8_t *voice(uint8_t n)
{
    return &sid_regs[n * SID_VOICE_REGS];
}

static void set_freq(uint8_t *v, uint16_t freq)
{
    v[SID_REG_FREQ_LO] = (uint8_t)(freq & 0xFFu);
    v[SID_REG_FREQ_HI] = (uint8_t)(freq >> 8);
}

static void gate_off(uint8_t n)
{
    voice(n)[SID_REG_CTRL] &= (uint8_t)~SID_CTRL_GATE;
}

const char *sid_audio_track_name(uint8_t track_id)
{
    return track_id < BJ_SID_SFX_ONLY
               ? CYBERDECK_SID_TRACKS[track_id].filename : "SFX_ONLY";
}

void sid_audio_set_track(uint8_t track_id)
{
    sid_audio.track = track_id < BJ_SID_COUNT ? track_id : BJ_SID_SFX_ONLY;
    sid_audio.step = 0;
    sid_audio.frame = 0;
    gate_off(0);
    gate_off(1);
}

void sid_audio_init(uint8_t track_id)
{
    uint8_t i;

    for (i = 0; i < SID_REG_COUNT; ++i) {
        sid_regs[i] = 0;
    }
    voice(0)[SID_REG_AD] = 0x09;
    voice(0)[SID_REG_SR] = 0x60;
    voice(1)[SID_REG_AD] = 0x18;
    voice(1)[SID_REG_SR] = 0x50;
    voice(2)[SID_REG_PW_HI] = 0x08;          /* square, for pulse effects */
    sid_regs[SID_REG_VOLUME] = 0x0F;
    sid_audio.frames_step = 0;
    sid_audio.sfx = SID_SFX_NONE;
    sid_audio.sfx_pending = SID_SFX_NONE;
    sid_audio.sfx_ticks = 0;
    sid_audio.sfx_freq = 0;
    sid_audio_set_track(track_id);
}

void sid_audio_sfx(uint8_t sfx)
{
    if (sfx >= SID_SFX_COUNT || sfx < sid_audio.sfx_pending ||
        (sid_audio.sfx_ticks && sfx < sid_audio.sfx)) {
        return;
    }
    sid_audio.sfx_pending = sfx;
}

void sid_audio_events(uint16_t events)
{
    /* Each call may only raise the priority, so the order does not matter. */
    if (events & BJ_EV_JUMP) {
        sid_audio_sfx(SID_SFX_JUMP);
    }
    if (events & BJ_EV_SHOT) {
        sid_audio_sfx(SID_SFX_SHOT);
    }
    if (events & BJ_EV_DASH) {
        sid_audio_sfx(SID_SFX_DASH);
    }
    if (events & BJ_EV_SLIP) {
        sid_audio_sfx(SID_SFX_SLIP);
    }
    if (events & (BJ_EV_SLAM | BJ_EV_SHOCKWAVE)) {
        sid_audio_sfx(SID_SFX_SLAM);
    }
    if (events & (BJ_EV_WALL_DOWN | BJ_EV_ICE_DOWN | BJ_EV_SHIELD)) {
        sid_audio_sfx(SID_SFX_EXPLODE);
    }
    if ((events & BJ_EV_DONE) &&
        (bj_result.fail_reason == BJ_FAIL_DROPPED_0V ||
         bj_result.fail_reason == BJ_FAIL_HIT_WALL ||
         bj_result.fail_reason == BJ_FAIL_HIT_ICE)) {
        sid_audio_sfx(SID_SFX_EXPLODE);
    }
    if (events & BJ_EV_GLITCH) {
        sid_audio_sfx(SID_SFX_GLITCH);
    }
}

/* Voices 1 and 2: a new note on the first frame of a step, released on the
 * last so that the next one strikes afresh. */
static void play_note(uint8_t n, uint8_t note, uint8_t wave,
                      uint8_t pulse_width_hi)
{
    uint8_t *v = voice(n);

    if (note == NOTE_REST) {
        gate_off(n);
        return;
    }
    set_freq(v, SID_PAL_FREQ[note]);
    v[SID_REG_PW_HI] = pulse_width_hi;
    v[SID_REG_CTRL] = wave;
}

static void music(uint8_t flags)
{
    const SidTrackDef *t;
    uint8_t n;
    uint8_t drum;
    uint8_t *v;

    if (sid_audio.track >= BJ_SID_SFX_ONLY) {
        return;
    }
    t = &CYBERDECK_SID_TRACKS[sid_audio.track];
    v = voice(2);

    if (sid_audio.frame == 0) {
        /* Tempo is fixed for the length of a step. */
        n = t->base_frames_step;
        if (flags & SID_FLAG_SURGE) {
            n = (uint8_t)(n - 2 < SID_MIN_FRAMES ? SID_MIN_FRAMES : n - 2);
        }
        if (flags & SID_FLAG_SLIP) {
            n = (uint8_t)(n + 3);
        }
        sid_audio.frames_step = n;

        play_note(0, t->bass_seq[sid_audio.step], t->voice1_wave,
                  t->pulse_width_hi);
        play_note(1, t->lead_seq[sid_audio.step], t->voice2_wave,
                  t->pulse_width_hi);
        drum = t->drum_seq[sid_audio.step];
        if (drum && !sid_audio.sfx_ticks) {
            set_freq(v, drum_freq[drum - 1]);
            v[SID_REG_AD] = drum_ad[drum - 1];
            v[SID_REG_SR] = 0x00;
            v[SID_REG_CTRL] = SID_CTRL_NOISE | SID_CTRL_GATE;
        }
    } else {
        if (sid_audio.frame + 1 >= sid_audio.frames_step) {
            gate_off(0);
            gate_off(1);
        }
        if (!sid_audio.sfx_ticks) {
            gate_off(2);
        }
    }

    if (++sid_audio.frame >= sid_audio.frames_step) {
        sid_audio.frame = 0;
        sid_audio.step = (uint8_t)((sid_audio.step + 1) & (SID_STEPS - 1));
    }
}

/* Voice 3 while an effect has it. */
static void effect(uint8_t flags)
{
    const SidSfxDef *e;
    uint8_t *v = voice(2);

    /* The jet keeps hissing for as long as it burns. */
    if ((flags & SID_FLAG_THRUST) && !sid_audio.sfx_pending) {
        if (sid_audio.sfx == SID_SFX_THRUST && sid_audio.sfx_ticks) {
            sid_audio.sfx_ticks = effects[SID_SFX_THRUST].frames;
        } else if (!sid_audio.sfx_ticks) {
            sid_audio.sfx_pending = SID_SFX_THRUST;
        }
    }

    if (sid_audio.sfx_pending) {
        sid_audio.sfx = sid_audio.sfx_pending;
        sid_audio.sfx_pending = SID_SFX_NONE;
        e = &effects[sid_audio.sfx];
        sid_audio.sfx_ticks = e->frames;
        sid_audio.sfx_freq = e->freq;
        set_freq(v, e->freq);
        v[SID_REG_AD] = e->ad;
        v[SID_REG_SR] = e->sr;
        /* Gate low for this frame, so the envelope starts over. */
        v[SID_REG_CTRL] = (uint8_t)(e->ctrl & ~SID_CTRL_GATE);
        return;
    }
    if (!sid_audio.sfx_ticks) {
        return;
    }
    e = &effects[sid_audio.sfx];
    set_freq(v, sid_audio.sfx_freq);
    sid_audio.sfx_freq = (uint16_t)(sid_audio.sfx_freq + e->sweep);
    v[SID_REG_CTRL] = e->ctrl;
    if (--sid_audio.sfx_ticks == 0) {
        v[SID_REG_CTRL] = (uint8_t)(e->ctrl & ~SID_CTRL_GATE);
        sid_audio.sfx = SID_SFX_NONE;
    }
}

void sid_audio_tick(uint8_t flags)
{
    effect(flags);
    music(flags);
}
