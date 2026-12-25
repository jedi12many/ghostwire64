# BIT JUMPER — Milestone C & Custom Cyberdeck SID Audio Spec
**Target:** `bit_jumper/core/` (100% Pure Integer C99, `cc65`-Clean) & `bit_jumper/pc_shell/` (SDL2 / Audio Callback)  
**Hardware Targets:** Commodore 64 (`6581`/`8580` SID `$D400–$D418`, `50 Hz` PAL) & PC Desktop Port  

---

## 1. Executive Summary for Claude
Milestones A & B are complete. This single specification covers **Milestone C (Final Core Integration)** plus the **Customizable Cyberdeck `.SID` Soundtrack Engine (`sid_audio.h` / `sid_audio.c`)**:
1. **3-Voice SID Sequencer & 4 Collectible Cyberdeck Soundtracks** (`NEON_DRIFT.SID`, `BLACK_ICE.SID`, `ZERO_COOL.SID`, `GHOST_DUB.SID`, plus `SFX_ONLY`), complete with exact C64 PAL 16-bit SID frequency values and 16-step voice tables.
2. **Dynamic Tempo & Pitch Modulation:** Music tempo automatically speeds up during opposing Sys-Op `CLOCK_SURGE.OVR` attacks (`+45%` speed) and slows down during player `CLOCK_SLIP.DAT` underclocking (`-40%` speed).
3. **Updated Unified `MINT / WORN / JUNK` Condition Rules:** Gear condition no longer strips base stats (`RAM`, `CPU`, `Thrust Capacitor`). Instead, it applies a direct `d20` roll penalty (`0 / -1 / -3`) and a `1-in-8` hardware glitch/jam check on `JUNK` decks.
4. **`SAFE_TRACE.SYS v1.0`, `[A] AUTORUN.SH` Macro Bypass, & Final `1d20` Tabletop Resolution (`BitJumperResult`).**

---

## 2. Customizable Cyberdeck `.SID` Soundtracks (`sid_audio.h` / `sid_audio.c`)

Players can buy, collect, or loot `.SID` ROM chips in the Shadow-Market and slot one into `BitJumperConfig.sid_track_id` (`0..4`).

### 2.1 C64 PAL SID Frequency Lookup Table (`985,248 Hz` PAL Clock)
Formula: $F_{\text{SID}} = \text{round}\left(\frac{f_{\text{Hz}} \times 16777216}{985248}\right)$.  
Use `0x0000` for a musical rest (`GATE = 0`).

```c
/* Exact C64 PAL 16-bit SID Frequency Register Values ($D400/$D401, $D407/$D408) */
enum SidNoteId {
    NOTE_REST = 0,
    NOTE_C2, NOTE_CS2, NOTE_D2, NOTE_DS2, NOTE_E2, NOTE_F2, NOTE_FS2, NOTE_G2, NOTE_GS2, NOTE_A2, NOTE_AS2, NOTE_B2,
    NOTE_C3, NOTE_CS3, NOTE_D3, NOTE_DS3, NOTE_E3, NOTE_F3, NOTE_FS3, NOTE_G3, NOTE_GS3, NOTE_A3, NOTE_AS3, NOTE_B3,
    NOTE_C4, NOTE_CS4, NOTE_D4, NOTE_DS4, NOTE_E4, NOTE_F4, NOTE_FS4, NOTE_G4, NOTE_GS4, NOTE_A4, NOTE_AS4, NOTE_B4,
    NOTE_C5, NOTE_CS5, NOTE_D5, NOTE_DS5, NOTE_E5, NOTE_F5, NOTE_FS5, NOTE_G5, NOTE_GS5, NOTE_A5, NOTE_AS5, NOTE_B5,
    NOTE_COUNT
};

static const uint16_t SID_PAL_FREQ[NOTE_COUNT] = {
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
```

*(For the PC SDL2 shell, convert `SID_PAL_FREQ[n]` directly to Hz via `hz = (freq_reg * 985248ULL) >> 24`—zero floating-point math required!)*

### 2.2 The 4 Cyberdeck `.SID` Tracks (16-Step 3-Voice Pattern Tables)
Each track uses **only 34 bytes of ROM** (`1` waveform/tempo header + `16` Voice 1 Bass notes + `16` Voice 2 Lead notes + `1` Voice 3 Percussion bitmask):
* **Voice 1 (`$D400–$D406`):** Driving Cyberpunk Bassline (`AD = 0x09`, `SR = 0x60`).
* **Voice 2 (`$D407–$D40D`):** Lead Arpeggio / Melody (`AD = 0x18`, `SR = 0x50`).
* **Voice 3 (`$D40E–$D414`):** Crisp White-Noise Hi-Hat / Snare (`Control = 0x81`, `AD = 0x02`, `SR = 0x00`) triggered by a 16-bit bitmask (`1` = closed hat, `2` = open snare accent). **Note:** When the player triggers a Jump, Jet-Thrust, Pulse Shot, or Counter-Daemon SFX, Voice 3 briefly ducks music percussion for `6–10` frames to play the SFX cleanly—authentic C64 3-channel multiplexing!

```c
typedef struct {
    const char *filename;      /* e.g., "NEON_DRIFT.SID" */
    uint8_t base_frames_step;  /* PAL 50Hz frames per 16th-note step (6 = ~125 BPM, 5 = ~150 BPM) */
    uint8_t voice1_wave;       /* SID Control byte: 0x21 = Sawtooth, 0x41 = Pulse, 0x11 = Triangle */
    uint8_t voice2_wave;       /* SID Control byte: 0x41 = Pulse, 0x21 = Sawtooth, 0x11 = Triangle */
    uint8_t pulse_width_hi;    /* $D403 / $D40A pulse width high byte (e.g., 0x06 for 37% duty) */
    uint8_t bass_seq[16];      /* Voice 1 note indices (SidNoteId) */
    uint8_t lead_seq[16];      /* Voice 2 note indices (SidNoteId) */
    uint8_t drum_seq[16];      /* Voice 3 percussion: 0 = rest, 1 = closed hat, 2 = snare burst */
} SidTrackDef;

static const SidTrackDef CYBERDECK_SID_TRACKS[4] = {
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
```

### 2.3 Dynamic Tempo Scaling During Sys-Op & Daemon Events
In `sid_audio_tick()` (called once per `50 Hz` frame):
* Calculate `effective_frames_per_step`:
  * **Normal:** `track->base_frames_step`
  * **Sys-Op `CLOCK_SURGE.OVR` active:** `max(3, track->base_frames_step - 2)` (music accelerates noticeably!)
  * **Player `CLOCK_SLIP.DAT` active:** `track->base_frames_step + 3` (music drops into slow-motion dub tempo!)
* When `sid_track_id == 4` (`SFX_ONLY`), skip music voice updates while keeping all Jump/Thrust/Shot/Explosion SFX active.
* Allow pressing **`[M]`** in the PC shell (or toggling in the HUD) to cycle `sid_track_id` (`0 -> 1 -> 2 -> 3 -> 4`) live during a run.

---

## 3. Milestone C Core Rules & Data Contracts (`bit_jumper.h`)

### 3.1 Updated Unified `MINT / WORN / JUNK` Condition Rules
**CRITICAL:** Do **NOT** reduce base Cyberdeck stats (`RAM`, `CPU`, `Thrust Capacitor`) for `WORN` or `JUNK` condition. A `JUNK` Tier 3 deck still has its full `24 MU` RAM, `+2 CPU`, and full Tier 3 `thrust_fuel`. Instead, condition modifies the `1d20` check and introduces a `1-in-8` hardware glitch:

| `deck_condition` | Label | `1d20` Roll Modifier | Hardware Glitch / Jam Chance (`1-in-8`) |
| :--- | :--- | :---: | :--- |
| **`0`** | `MINT` | `0` | `0%` (Reliable) |
| **`1`** | `WORN` | **`-1`** | `0%` (Budget stepping stone) |
| **`2`** | `JUNK` | **`-3`** | **`12.5%` (`1-in-8`)** — On resolution, adds `+8%` Trace noise & logs `[GLITCH] JUNK DECK BUS SHORT!` (also has a `1-in-8` chance to stall a triggered counter-daemon for `40` frames). |

### 3.2 `SAFE_TRACE.SYS v1.0` & `[A] AUTORUN.SH` Macro Bypass
1. **`SAFE_TRACE.SYS v1.0` (`uint8_t safe_trace_installed`, default `1`):**
   * If the player wipes out early (`crossed_ones < 25%`), `SAFE_TRACE.SYS` floors the wave skill penalty at **`-1`** instead of `-3` and caps the failed-run Trace spike at **`+8%`** instead of `+14%`.
2. **`AUTORUN.SH` Macro Mode (`[A]` key at start/during run, `uint8_t autorun_tier` `1..3`):**
   * Lets management-focused players bypass manual platforming and immediately resolve the hack via automated macro script:
     * **`AUTORUN.SH v1.0` (`tier 1`):** Deterministic **`+1`** wave skill bonus, **`+8%`** extra heuristic Trace.
     * **`AUTORUN.SH v2.0` (`tier 2`):** Deterministic **`+2`** wave skill bonus, **`+5%`** extra heuristic Trace.
     * **`AUTORUN.SH v3.0` (`tier 3`):** Deterministic **`+3`** wave skill bonus, **`+2%`** extra heuristic Trace.
   * Immediately triggers the `1d20` tabletop resolution roll using the macro's wave bonus.

### 3.3 Final `BitJumperConfig` & `BitJumperResult` Structs

```c
typedef struct {
    uint8_t context;               /* 0 = PRE_SCOUT (Step 2), 1 = LIVE_BREACH (Step 4) */
    uint8_t deck_tier;             /* 1..5 */
    uint8_t deck_condition;        /* 0 = MINT (0), 1 = WORN (-1 d20), 2 = JUNK (-3 d20 + 1-in-8 glitch) */
    uint8_t sec_level;             /* 1..10 */
    uint8_t runner_ref;            /* 1..5 (scales Thrust recharge & air control) */
    uint8_t daemon_slots[3];       /* Slotted Counter-Daemons for [DOWN, LEFT, RIGHT] */
    uint8_t sid_track_id;          /* 0=NEON_DRIFT, 1=BLACK_ICE, 2=ZERO_COOL, 3=GHOST_DUB, 4=SFX_ONLY */
    uint8_t safe_trace_installed;  /* 1 = floor failed wave bonus at -1 & cap fail trace at +8% */
    uint8_t autorun_tier;          /* 0 = disabled, 1..3 = AUTORUN.SH v1..v3 macro bypass */
    int8_t  van_scout_mod;         /* Wheelman + Van Rig bonus (e.g., +4 for CLOSE_SPOT + SIGINT_DISH) */
    uint8_t has_no_entanglements;  /* 1 = Wheelman spoofs/cancels a Nat 1 Black ICE alert once */
    uint16_t prng_seed;            /* Deterministic seed */
} BitJumperConfig;

typedef struct {
    uint8_t  completed;            /* 1 once resolved */
    uint8_t  reached_bin;          /* 1 if .BIN captured manually */
    uint8_t  used_autorun;         /* 1 if resolved via [A] AUTORUN.SH */
    uint8_t  junk_glitched;        /* 1 if JUNK deck 1-in-8 glitch triggered */
    uint8_t  raw_d20;              /* 1..20 */
    int8_t   wave_skill_bonus;     /* -3..+5 (floored at -1 if safe_trace_installed) */
    int8_t   condition_roll_mod;   /* 0 (MINT), -1 (WORN), -3 (JUNK) */
    int16_t  total_roll;           /* raw_d20 + cpu + prog + wave_bonus + cond_mod + van_scout_mod */
    uint8_t  target_dc;            /* 10..23 */
    uint8_t  outcome_tier;         /* 0=NAT1_ICE, 1=FAIL, 2=SUCCESS, 3=NAT20_CRIT */
    uint8_t  trace_delta;          /* Percentage added to live Trace meter */
    uint8_t  ice_kills;            /* Number of ICE bots destroyed */
    uint16_t bonus_nuyen;          /* Siphoned paydata on Nat 20 */
} BitJumperResult;
```

---

## 4. Copy-Paste Prompt for Claude

> Milestone B looks awesome! Now let's complete **Milestone C (Custom Cyberdeck `.SID` Soundtrack Engine + Final `1d20` Tabletop Resolution, Unified `MINT/WORN/JUNK` Rules, `SAFE_TRACE.SYS`, & `AUTORUN.SH`)** using `bit_jumper_milestone_c_sid_spec.md`:
>
> 1. **3-Voice SID Soundtrack Sequencer (`bit_jumper/core/sid_audio.h` & `sid_audio.c`):**
>    - Implement the 4 built-in Cyberdeck `.SID` tracks (`0: NEON_DRIFT.SID`, `1: BLACK_ICE.SID`, `2: ZERO_COOL.SID`, `3: GHOST_DUB.SID`, plus `4: SFX_ONLY`) using the exact 16-bit C64 PAL frequency table and 16-step Voice 1 (Bass), Voice 2 (Lead Arpeggio), and Voice 3 (Noise Percussion / SFX multiplex) arrays from Section 2.
>    - Dynamically accelerate music step speed during Sys-Op `CLOCK_SURGE.OVR` (`-2` frames/step) and slow it down during player `CLOCK_SLIP.DAT` (`+3` frames/step).
>    - Wire a lightweight square/triangle/noise audio synth callback in `bit_jumper/pc_shell/` (SDL2 audio) and allow pressing `[M]` to cycle `.SID` tracks live during play, displaying the active `.SID` filename in the HUD.
> 2. **Updated Unified `MINT / WORN / JUNK` Condition Rules:**
>    - Ensure `deck_condition` (`0=MINT`, `1=WORN`, `2=JUNK`) does **NOT** reduce base `RAM`, `CPU`, or `thrust_fuel`. Instead, apply `0` (`MINT`), `-1` (`WORN`), or `-3` (`JUNK`) directly to `total_roll`, plus a `1-in-8` (`12.5%`) `JUNK` hardware glitch check (which adds `+8%` Trace noise / briefly stalls a daemon).
> 3. **`SAFE_TRACE.SYS v1.0`, `[A] AUTORUN.SH`, & Final `1d20` Resolution (`BitJumperResult`):**
>    - Add `SAFE_TRACE.SYS v1.0` (`safe_trace_installed = 1`), flooring failed wave skill penalties at `-1` and capping wipeout Trace spikes at `+8%`.
>    - Add `[A] AUTORUN.SH` macro bypass (`autorun_tier` `1..3` -> `+1 / +2 / +3` wave bonus with `+8% / +5% / +2%` extra Trace) so management-focused players can auto-resolve hacks cleanly.
>    - Implement the final `1d20` resolution (`Nat 20` Critical Root, `Nat 1` Black ICE Feedback—intercepted once if `has_no_entanglements == 1`—`Success`, and `Fail`), logging the full math breakdown in the bottom terminal rail and populating `BitJumperResult`.
> 4. Keep everything in `bit_jumper/core/` 100% pure integer C99 (`cc65`-clean, zero `float`/`double`/`malloc`)!