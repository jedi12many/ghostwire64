/*
 * Cyberdeck .SID soundtracks and effects, portable like the rest of core/.
 *
 * Once per 50 Hz frame sid_audio_tick() works out the next contents of the
 * SID's registers. The C64 build copies sid_regs to $D400; the PC shell
 * synthesizes sound from the same bytes.
 *
 * Voice 1 is the bass, voice 2 the lead, voice 3 percussion, which steps
 * aside while a sound effect plays.
 */
#ifndef SID_AUDIO_H
#define SID_AUDIO_H

#include <stdint.h>

#include "bit_jumper_core.h"

#define SID_REG_COUNT 25             /* $D400..$D418                        */
#define SID_VOICE_REGS 7
#define SID_REG_FREQ_LO 0            /* offsets inside a voice              */
#define SID_REG_FREQ_HI 1
#define SID_REG_PW_LO   2
#define SID_REG_PW_HI   3
#define SID_REG_CTRL    4
#define SID_REG_AD      5
#define SID_REG_SR      6
#define SID_REG_VOLUME  24

#define SID_CTRL_GATE     0x01
#define SID_CTRL_TRIANGLE 0x10
#define SID_CTRL_SAW      0x20
#define SID_CTRL_PULSE    0x40
#define SID_CTRL_NOISE    0x80

#define SID_STEPS 16

/* sid_audio_tick() flags: what the game is doing right now. */
#define SID_FLAG_SURGE  0x01         /* CLOCK_SURGE: 2 frames faster a step */
#define SID_FLAG_SLIP   0x02         /* CLOCK_SLIP: 3 frames slower a step  */
#define SID_FLAG_THRUST 0x04         /* keeps the jet hissing               */
#define SID_MIN_FRAMES  3

/* Effects, lowest priority first. */
#define SID_SFX_NONE    0
#define SID_SFX_THRUST  1
#define SID_SFX_JUMP    2
#define SID_SFX_SHOT    3
#define SID_SFX_DASH    4
#define SID_SFX_SLIP    5
#define SID_SFX_SLAM    6
#define SID_SFX_EXPLODE 7
#define SID_SFX_GLITCH  8
#define SID_SFX_COUNT   9

enum SidNoteId {
    NOTE_REST = 0,
    NOTE_C2, NOTE_CS2, NOTE_D2, NOTE_DS2, NOTE_E2, NOTE_F2,
    NOTE_FS2, NOTE_G2, NOTE_GS2, NOTE_A2, NOTE_AS2, NOTE_B2,
    NOTE_C3, NOTE_CS3, NOTE_D3, NOTE_DS3, NOTE_E3, NOTE_F3,
    NOTE_FS3, NOTE_G3, NOTE_GS3, NOTE_A3, NOTE_AS3, NOTE_B3,
    NOTE_C4, NOTE_CS4, NOTE_D4, NOTE_DS4, NOTE_E4, NOTE_F4,
    NOTE_FS4, NOTE_G4, NOTE_GS4, NOTE_A4, NOTE_AS4, NOTE_B4,
    NOTE_C5, NOTE_CS5, NOTE_D5, NOTE_DS5, NOTE_E5, NOTE_F5,
    NOTE_FS5, NOTE_G5, NOTE_GS5, NOTE_A5, NOTE_AS5, NOTE_B5,
    NOTE_COUNT
};

extern const uint16_t SID_PAL_FREQ[NOTE_COUNT];

typedef struct {
    const char *filename;
    uint8_t base_frames_step;    /* 50 Hz frames per 16th note              */
    uint8_t voice1_wave;         /* control byte, gate bit included         */
    uint8_t voice2_wave;
    uint8_t pulse_width_hi;
    uint8_t bass_seq[SID_STEPS];
    uint8_t lead_seq[SID_STEPS];
    uint8_t drum_seq[SID_STEPS]; /* 0 rest, 1 closed hat, 2 snare           */
} SidTrackDef;

extern const SidTrackDef CYBERDECK_SID_TRACKS[BJ_SID_SFX_ONLY];

typedef struct {
    uint8_t track;               /* BJ_SID_*                                */
    uint8_t step;                /* 0..15                                   */
    uint8_t frame;               /* within the step                         */
    uint8_t frames_step;         /* length of the current step              */
    uint8_t sfx;                 /* SID_SFX_* playing on voice 3            */
    uint8_t sfx_pending;         /* starts on the next tick                 */
    uint8_t sfx_ticks;           /* frames of the effect left               */
    uint16_t sfx_freq;
} SidAudioState;

extern uint8_t sid_regs[SID_REG_COUNT];
extern SidAudioState sid_audio;  /* read-only outside sid_audio.c           */

void sid_audio_init(uint8_t track_id);
/* Switch chips mid-song. The new tune starts from its first step. */
void sid_audio_set_track(uint8_t track_id);
/* Ask for an effect. It replaces a playing one of equal or lower priority. */
void sid_audio_sfx(uint8_t sfx);
/* Play the effect for whatever bj.events reported this game tick. */
void sid_audio_events(uint16_t events);
/* Call once per 50 Hz frame. */
void sid_audio_tick(uint8_t flags);
const char *sid_audio_track_name(uint8_t track_id);

#endif
