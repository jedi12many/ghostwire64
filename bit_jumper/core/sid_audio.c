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
    0x22B8, 0x24C9, 0x26F8, 0x294B, 0x2BC0, 0x2E5A, 0x311C, 0x3406, 0x371E, 0x3A64, 0x3DDD, 0x418A,
    /* NOTE_B1 */
    0x0418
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

/* COBALT_WALK.SID, from cobalt_city_walk_..._specification.md: 8 bars of 16ths
 * at 7 frames a step. Notes and hits are the document's, but for bar 2's F3s:
 * F2 in the bass and F4 in the lead. The pitches come from the table above. */
#define COBALT_FRAMES      7
#define COBALT_BASS_WAVE   (SID_CTRL_SAW | SID_CTRL_GATE)
#define COBALT_LEAD_WAVE   (SID_CTRL_PULSE | SID_CTRL_GATE)
#define COBALT_RESFILT     0xD3      /* resonance 13, bass and lead in      */
#define COBALT_LOWPASS     0x1F      /* lowpass, full volume                */
#define CUT_BREAK          0x22      /* the filter closed down              */
#define CUT_GROOVE         0x40
#define CUT_BRIGHT         0x50      /* the second half                     */
#define CUT_ATTACK         0x68      /* a lead note pops it open            */
#define CUT_ATTACK_BREAK   0x48
#define CUT_FALL           3         /* per frame                           */

#define DRUM_KICK  1
#define DRUM_SNARE 2
#define DRUM_HAT   3

#define R  NOTE_REST
static const uint8_t cobalt_bass[SID_COBALT_PATTERN] = {
    NOTE_E2, R, NOTE_E2, NOTE_E3, NOTE_E2, R, NOTE_G2, NOTE_E2,
    NOTE_E2, R, NOTE_E2, NOTE_E3, NOTE_A2, NOTE_G2, NOTE_E2, NOTE_D2,
    NOTE_D2, R, NOTE_D2, NOTE_D3, NOTE_D2, R, NOTE_F2, NOTE_D2,
    NOTE_D2, R, NOTE_D2, NOTE_D3, NOTE_G2, NOTE_F2, NOTE_D2, NOTE_C2,
    NOTE_C2, R, NOTE_C2, NOTE_C3, NOTE_C2, R, NOTE_D2, NOTE_E2,
    NOTE_C2, R, NOTE_C2, NOTE_C3, NOTE_E2, NOTE_D2, NOTE_C2, NOTE_B1,
    NOTE_B1, R, NOTE_B1, NOTE_B2, NOTE_D2, R, NOTE_E2, NOTE_G2,
    NOTE_A2, R, NOTE_G2, R, NOTE_E2, NOTE_D2, NOTE_C2, NOTE_B1
};
static const uint8_t cobalt_lead[SID_COBALT_PATTERN] = {
    NOTE_E4, R, R, R, NOTE_G4, R, NOTE_B4, R,
    NOTE_E5, R, R, NOTE_D5, NOTE_B4, R, R, R,
    NOTE_D4, R, R, R, NOTE_F4, R, NOTE_A4, R,
    NOTE_D5, R, R, NOTE_C5, NOTE_A4, R, R, R,
    NOTE_C4, R, R, R, NOTE_E4, R, NOTE_G4, R,
    NOTE_B4, R, R, R, NOTE_G4, R, NOTE_E4, R,
    NOTE_B3, R, R, NOTE_D4, NOTE_FS4, R, NOTE_B4, R,
    NOTE_D5, R, NOTE_B4, R, NOTE_G4, R, R, R
};
static const uint8_t cobalt_drums[SID_COBALT_PATTERN] = {
    1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 3, 1, 2, 0, 3, 3,
    1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 3, 1, 2, 0, 3, 3,
    1, 0, 3, 0, 2, 0, 3, 0, 1, 0, 3, 1, 2, 0, 3, 3,
    1, 0, 3, 0, 2, 0, 3, 0, 1, 3, 2, 0, 2, 2, 3, 3
};

/* HANDSHAKE_9600.SID: a modem getting through, in B minor at 6 frames a step
 * (125 BPM). Eight bars: dial tone and dialling, the groove, the 2100 Hz answer
 * tone, the riff again, the two carriers trilling, and the training noise,
 * whose snares lead back round. The first lead bar is the tune as it was given
 * to us, on the nearest notes of the table above. */
#define SHAKE_FRAMES     6
#define SHAKE_DIAL       0x00        /* what a bar does, high nibble        */
#define SHAKE_GROOVE     0x10
#define SHAKE_ANSWER     0x20
#define SHAKE_TRILL      0x30
#define SHAKE_TRAIN      0x40
#define SHAKE_LEAD(n)    ((n) << 2)  /* and its pattern; low bits, the bass */
#define SHAKE_CUT        0x16        /* the bass, closed down               */
#define SHAKE_PLUCK      0x62        /* and as a note is struck             */
#define SHAKE_CUT_FALL   6           /* per frame                           */
#define ANSWER_FROM      0x3000      /* the sweep starts at 720 Hz          */
#define ANSWER_RISE      0x01F0      /* per frame                           */
#define ANSWER_TONE      0x8BB0      /* 2100 Hz                             */

static const uint8_t shake_bars[8] = {
    SHAKE_DIAL | SHAKE_LEAD(0),       SHAKE_GROOVE | SHAKE_LEAD(1) | 1,
    SHAKE_GROOVE | SHAKE_LEAD(0) | 1, SHAKE_GROOVE | SHAKE_LEAD(2) | 2,
    SHAKE_ANSWER | 3,                 SHAKE_GROOVE | SHAKE_LEAD(2) | 1,
    SHAKE_TRILL | SHAKE_LEAD(3) | 2,  SHAKE_TRAIN
};
static const uint8_t shake_bass[SID_SONG_STEPS] = {
    NOTE_B1, R, R, R, R, R, R, R, R, R, R, R, R, R, R, R,    /* the hum */
    NOTE_B1, R, NOTE_B1, NOTE_B2, R, NOTE_B1, NOTE_A2, NOTE_B2,
    NOTE_B1, R, NOTE_B1, NOTE_D2, R, NOTE_FS2, NOTE_E2, NOTE_D2,
    NOTE_G2, R, NOTE_G2, NOTE_G3, R, NOTE_G2, NOTE_FS2, NOTE_G2,
    NOTE_A2, R, NOTE_A2, NOTE_A3, R, NOTE_A2, NOTE_CS2, NOTE_D2,
    NOTE_C2, R, NOTE_C2, NOTE_C3, R, NOTE_C2, NOTE_G2, NOTE_C3,
    NOTE_C2, R, NOTE_C2, NOTE_C3, R, NOTE_E2, NOTE_D2, NOTE_C2
};
static const uint8_t shake_lead[SID_SONG_STEPS] = {
    NOTE_FS4, R, NOTE_A4, NOTE_B4, R, NOTE_D5, NOTE_A4, R,
    NOTE_B4, NOTE_E5, R, NOTE_D5, NOTE_B4, NOTE_A4, NOTE_FS4, R,
    NOTE_FS5, R, NOTE_E5, NOTE_D5, R, NOTE_B4, NOTE_D5, R,
    NOTE_E5, NOTE_B4, R, NOTE_A4, NOTE_B4, NOTE_D5, NOTE_B4, R,
    NOTE_B4, NOTE_D5, NOTE_G5, R, NOTE_FS5, NOTE_D5, R, NOTE_B4,
    NOTE_A4, NOTE_CS5, NOTE_E5, R, NOTE_A5, R, NOTE_FS5, NOTE_E5,
    NOTE_A5, NOTE_A5, R, NOTE_A5, R, NOTE_A5, NOTE_A5, R,
    NOTE_FS5, NOTE_FS5, R, NOTE_FS5, NOTE_A5, R, NOTE_A5, NOTE_A5
};
static const uint8_t shake_drums[SID_SONG_STEPS] = {
    1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 2, 2, 2, 2,
    1, 0, 3, 0, 2, 0, 3, 1, 3, 0, 1, 0, 2, 0, 3, 3,
    1, 0, 3, 0, 2, 0, 3, 1, 3, 0, 1, 0, 2, 0, 3, 2,
    1, 0, 3, 3, 2, 0, 3, 0, 1, 0, 1, 0, 2, 0, 3, 3
};
#undef R

/* Kick, snare, hat. */
static const uint16_t kit_freq[3] = { 0x0E00, 0x3000, 0xD000 };
static const uint8_t kit_ad[3] = { 0x09, 0x06, 0x02 };
static const uint8_t kit_ctrl[3] = {
    SID_CTRL_TRIANGLE | SID_CTRL_GATE, SID_CTRL_NOISE | SID_CTRL_GATE,
    SID_CTRL_NOISE | SID_CTRL_GATE
};
static const uint8_t kit_frames[3] = { 5, 3, 1 };
#define KICK_DROP 0x0200             /* the kick falls this much a frame    */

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

/* The song that is on, copied here as it starts. On the C64 the music plays
 * from the interrupt, so all it reads has to be in memory, and this way that
 * is one song. */
#define SONG_NOTE(b) ((uint8_t)((b) & 63u))
#define SONG_DRUM(b) ((uint8_t)((b) >> 6))
static uint8_t song_bass[SID_SONG_STEPS];     /* the drum is in the top bits */
static uint8_t song_lead[SID_SONG_STEPS];
static uint8_t song_frames, song_wave1, song_wave2, song_width;

/* By name and not by number: a 6502 has no quick way to multiply by 7. */
static uint8_t *const voices[3] = {
    &sid_regs[0], &sid_regs[SID_VOICE_REGS], &sid_regs[2 * SID_VOICE_REGS]
};
#define voice(n) (voices[n])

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
    if (track_id == SID_TRACK_COBALT) {
        return "COBALT_WALK.SID";
    }
    if (track_id == BJ_SID_HANDSHAKE) {
        return "HANDSHAKE_9600.SID";
    }
    return track_id < BJ_SID_SFX_ONLY
               ? CYBERDECK_SID_TRACKS[track_id].filename : "SFX_ONLY";
}

/* The envelopes and filter a track starts from. The theme has its own. */
static void patch(uint8_t theme)
{
    voice(1)[SID_REG_AD] = 0x18;
    voice(1)[SID_REG_SR] = theme ? 0xA8 : 0x50;
    voice(1)[SID_REG_PW_LO] = theme ? 0x80 : 0x00;
    sid_regs[SID_REG_CUTOFF_LO] = 0;
    sid_regs[SID_REG_CUTOFF_HI] = theme ? CUT_GROOVE : 0;
    sid_regs[SID_REG_RESFILT] = theme ? COBALT_RESFILT : 0;
    sid_regs[SID_REG_VOLUME] = theme ? COBALT_LOWPASS : 0x0F;
    sid_audio.cutoff = theme ? CUT_GROOVE : 0;
    sid_audio.wobble = 0;
    sid_audio.drum_frames = 0;
    sid_audio.lead_freq = 0;
}

static void load_song(const uint8_t *bass, const uint8_t *lead,
                      const uint8_t *drums, uint8_t steps)
{
    uint8_t i;

    for (i = 0; i < steps; ++i) {
        song_bass[i] = (uint8_t)(bass[i] | drums[i] << 6);
        song_lead[i] = lead[i];
    }
}

void sid_audio_set_track(uint8_t track_id)
{
    const SidTrackDef *t;

    sid_audio.track = track_id < SID_TRACK_ALL ? track_id : BJ_SID_SFX_ONLY;
    sid_audio.step = 0;
    sid_audio.frame = 0;
    gate_off(0);
    gate_off(1);
    if (!sid_audio.sfx_ticks) {              /* an effect lets go by itself */
        gate_off(2);
    }
    patch((uint8_t)(sid_audio.track == SID_TRACK_COBALT));
    if (sid_audio.track == SID_TRACK_COBALT) {
        load_song(cobalt_bass, cobalt_lead, cobalt_drums, SID_COBALT_PATTERN);
    } else if (sid_audio.track == BJ_SID_HANDSHAKE) {
        load_song(shake_bass, shake_lead, shake_drums, SID_SONG_STEPS);
    } else if (sid_audio.track < BJ_SID_SFX_ONLY) {
        t = &CYBERDECK_SID_TRACKS[sid_audio.track];
        load_song(t->bass_seq, t->lead_seq, t->drum_seq, SID_STEPS);
        song_frames = t->base_frames_step;
        song_wave1 = t->voice1_wave;
        song_wave2 = t->voice2_wave;
        song_width = t->pulse_width_hi;
    }
}

void sid_audio_init(uint8_t track_id)
{
    uint8_t i;

    for (i = 0; i < SID_REG_COUNT; ++i) {
        sid_regs[i] = 0;
    }
    voice(0)[SID_REG_AD] = 0x09;
    voice(0)[SID_REG_SR] = 0x60;
    voice(2)[SID_REG_PW_HI] = 0x08;          /* square, for pulse effects */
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

/* The tempo, fixed for the length of a step. */
static uint8_t step_frames(uint8_t base, uint8_t flags)
{
    if (flags & SID_FLAG_SURGE) {
        base = (uint8_t)(base - 2 < SID_MIN_FRAMES ? SID_MIN_FRAMES
                                                   : base - 2);
    }
    if (flags & SID_FLAG_SLIP) {
        base = (uint8_t)(base + 3);
    }
    return base;
}

/* The kit the two long songs share: 1 kick, 2 snare, 3 hat. */
static void hit(uint8_t drum)
{
    uint8_t *v = voice(2);

    if (!drum || sid_audio.sfx_ticks) {
        return;
    }
    --drum;
    set_freq(v, kit_freq[drum]);
    v[SID_REG_AD] = kit_ad[drum];
    v[SID_REG_SR] = 0x00;
    v[SID_REG_CTRL] = kit_ctrl[drum];
    sid_audio.drum_frames = kit_frames[drum];
}

/* The rest of a step: notes let go on its last frame, and the kick falls. */
static void ring(void)
{
    uint8_t *v = voice(2);

    if (sid_audio.frame + 1 >= sid_audio.frames_step) {
        gate_off(0);
        gate_off(1);
    }
    if (!sid_audio.sfx_ticks) {
        if (sid_audio.frame >= sid_audio.drum_frames) {
            gate_off(2);
        } else if (v[SID_REG_CTRL] & SID_CTRL_TRIANGLE) {
            set_freq(v, (uint16_t)(kit_freq[0] -
                                   sid_audio.frame * KICK_DROP));
        }
    }
}

/* On to the next frame of a song this many steps round. */
static void next_frame(uint8_t loop)
{
    if (++sid_audio.frame >= sid_audio.frames_step) {
        sid_audio.frame = 0;
        sid_audio.step = (uint8_t)((sid_audio.step + 1) & (loop - 1));
    }
}

/* One frame of COBALT_WALK.SID. Bars 3-4 and the start of bar 8 drop the kick
 * and snare and close the filter; four snares lead back in. */
static void theme(uint8_t flags)
{
    uint8_t step = sid_audio.step;
    uint8_t at = (uint8_t)(step & (SID_COBALT_PATTERN - 1));
    uint8_t fill = (step >= 60 && step <= 63) || step >= 124;
    uint8_t quiet = !fill && ((step >= 32 && step < 60) || step >= 112);
    uint8_t base = quiet ? CUT_BREAK : step < 64 ? CUT_GROOVE : CUT_BRIGHT;
    uint8_t note, drum, phase;
    uint16_t lean;

    if (sid_audio.frame == 0) {
        sid_audio.frames_step = step_frames(COBALT_FRAMES, flags);
        sid_audio.drum_frames = 0;
        play_note(0, SONG_NOTE(song_bass[at]), COBALT_BASS_WAVE, 0);
        note = song_lead[at];
        play_note(1, note, COBALT_LEAD_WAVE, 0x06);
        if (note != NOTE_REST) {
            sid_audio.lead_freq = SID_PAL_FREQ[note];
            sid_audio.wobble = 0;
            sid_audio.cutoff = quiet ? CUT_ATTACK_BREAK : CUT_ATTACK;
        }

        drum = fill ? DRUM_SNARE : SONG_DRUM(song_bass[at]);
        if (quiet && drum != DRUM_HAT) {
            drum = 0;
        }
        hit(drum);
    } else {
        ring();
    }

    /* A slow lean either side of the lead note, ringing tail and all. */
    if (sid_audio.lead_freq) {
        phase = (uint8_t)(sid_audio.wobble++ & 7u);
        lean = (uint16_t)(sid_audio.lead_freq >> 9);
        lean = (uint16_t)(lean * ((phase & 3u) == 2 ? 2u : phase & 1u));
        set_freq(voice(1), phase < 4
                 ? (uint16_t)(sid_audio.lead_freq + lean)
                 : (uint16_t)(sid_audio.lead_freq - lean));
    }

    /* The cutoff jumps up at once and slides back down. */
    if (sid_audio.cutoff > base + CUT_FALL) {
        sid_audio.cutoff = (uint8_t)(sid_audio.cutoff - CUT_FALL);
    } else {
        sid_audio.cutoff = base;
    }
    sid_regs[SID_REG_CUTOFF_HI] = sid_audio.cutoff;

    next_frame(SID_COBALT_LOOP);
}

/* One frame of HANDSHAKE_9600.SID. */
static void handshake(uint8_t flags)
{
    uint8_t at = (uint8_t)(sid_audio.step & 15u);
    uint8_t plan = shake_bars[sid_audio.step >> 4];
    uint8_t mode = (uint8_t)(plan & 0xF0u);
    uint8_t hiss = (uint8_t)(mode == SHAKE_TRAIN && at < 12);
    uint8_t *v = voice(2);
    uint8_t b, note;

    if (sid_audio.frame == 0) {
        sid_audio.frames_step = step_frames(SHAKE_FRAMES, flags);
        sid_audio.drum_frames = 0;
        b = song_bass[(uint8_t)((plan & 3u) << 4) | at];
        note = SONG_NOTE(b);
        if (mode == SHAKE_DIAL || mode == SHAKE_TRAIN) {
            if (note) {
                play_note(0, note, SID_CTRL_TRIANGLE | SID_CTRL_GATE, 0);
            }
        } else {
            play_note(0, note, SID_CTRL_SAW | SID_CTRL_GATE, 0);
            if (note) {
                sid_audio.cutoff = SHAKE_PLUCK;
            }
        }
        if (mode == SHAKE_ANSWER) {
            if (!at) {
                sid_audio.lead_freq = ANSWER_FROM;
            }
            /* The tone turns over now and then, as the real one does. */
            voice(1)[SID_REG_CTRL] = (uint8_t)(at == 8 || at == 12
                ? SID_CTRL_TRIANGLE : SID_CTRL_TRIANGLE | SID_CTRL_GATE);
        } else {
            note = mode == SHAKE_TRAIN
                       ? NOTE_REST
                       : song_lead[(uint8_t)((plan & 12u) << 2) | at];
            play_note(1, note, SID_CTRL_PULSE | SID_CTRL_GATE,
                      mode == SHAKE_DIAL ? 0x08 : 0x04);
            sid_audio.lead_freq = SID_PAL_FREQ[note];
        }
        if (!hiss) {
            hit(SONG_DRUM(b));
        }
    } else {
        b = voice(0)[SID_REG_CTRL];
        note = voice(1)[SID_REG_CTRL];
        ring();
        if (at < 15) {                       /* the hum and the tone hold on */
            if (mode == SHAKE_DIAL || mode == SHAKE_TRAIN) {
                voice(0)[SID_REG_CTRL] = b;
            } else if (mode == SHAKE_ANSWER) {
                voice(1)[SID_REG_CTRL] = (uint8_t)(note | SID_CTRL_GATE);
            }
        }
    }

    if (mode == SHAKE_ANSWER) {
        set_freq(voice(1), sid_audio.lead_freq);
        if (sid_audio.lead_freq < ANSWER_TONE - ANSWER_RISE) {
            sid_audio.lead_freq += ANSWER_RISE;
        } else {
            sid_audio.lead_freq = ANSWER_TONE;
        }
    } else if (mode == SHAKE_TRILL && sid_audio.lead_freq) {
        /* The carriers: an octave up, and a tone apart, turn about. */
        set_freq(voice(1), (uint16_t)
                 (sid_audio.lead_freq * 2u +
                  (sid_audio.frame & 2u ? sid_audio.lead_freq >> 2 : 0)));
    }

    if (hiss) {
        /* Data, or something like it, through a band that climbs. */
        sid_audio.cutoff = (uint8_t)(0x18 + at * 12u);
        if (!sid_audio.sfx_ticks) {
            set_freq(v, (uint16_t)(0x2800u +
                                   ((sid_audio.wobble += 0x35) & 0x7Fu) *
                                   0x100u));
            v[SID_REG_AD] = 0x20;
            v[SID_REG_SR] = 0x80;
            v[SID_REG_CTRL] = SID_CTRL_NOISE | SID_CTRL_GATE;
        }
    } else if (sid_audio.cutoff > SHAKE_CUT + SHAKE_CUT_FALL) {
        sid_audio.cutoff = (uint8_t)(sid_audio.cutoff - SHAKE_CUT_FALL);
    } else {
        sid_audio.cutoff = SHAKE_CUT;
    }
    sid_regs[SID_REG_CUTOFF_HI] = sid_audio.cutoff;
    sid_regs[SID_REG_RESFILT] = (uint8_t)
        (mode == SHAKE_DIAL ? 0
         : !hiss ? 0xF1 : sid_audio.sfx_ticks ? 0 : 0xA4);
    sid_regs[SID_REG_VOLUME] = hiss ? 0x2F : 0x1F;   /* bandpass, lowpass */
    next_frame(SID_SHAKE_LOOP);
}

static void music(uint8_t flags)
{
    uint8_t drum;
    uint8_t *v;

    if (sid_audio.track == SID_TRACK_COBALT) {
        theme(flags);
        return;
    }
    if (sid_audio.track == BJ_SID_HANDSHAKE) {
        handshake(flags);
        return;
    }
    if (sid_audio.track >= BJ_SID_SFX_ONLY) {
        return;
    }
    v = voice(2);

    if (sid_audio.frame == 0) {
        sid_audio.frames_step = step_frames(song_frames, flags);

        drum = song_bass[sid_audio.step];
        play_note(0, SONG_NOTE(drum), song_wave1, song_width);
        play_note(1, song_lead[sid_audio.step], song_wave2, song_width);
        drum = SONG_DRUM(drum);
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
    next_frame(SID_STEPS);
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
