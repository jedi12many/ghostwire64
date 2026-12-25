# GHOSTWIRE // 64 — Main Title & Hub Theme: `COBALT-CITY-WALK` (`COBALT_WALK.SID`)
**Tempo:** `104 BPM` (`7` PAL frames per 16th-note step @ `50 Hz`)  
**Loop Length:** `128` 16th-note steps (`8` Bars — 4-bar harmonic cycle repeated twice with structural beat breakdowns on Bars 3–4 and Bar 8)  
**Target Chip:** MOS `6581` / `8580` SID (`$D400–$D418`) — 3-Voice Hardware Arrangement

---

## 1. Arrangement & Mix Architecture
* **Voice 1 (`$D400–$D406` — Bass & Sub-Growl):** Sawtooth waveform (`$21`) with resonant lowpass filter sweep (`$D415–$D418`), playing a rolling `E2 -> D2 -> C2 -> B1` minor-key electro stride with octave pops.
* **Voice 2 (`$D407–$D40D` — Gritty `6581` Lead Synth):** Pulse/Sawtooth hybrid (`$41` / `$21` with `PW = $0680` and subtle pitch bend/vibrato) routed through the SID multimode resonant filter (`Resonance = $D`, Bandpass/Lowpass sweep) for a warm, slightly overdriven `6581` analog bite.
* **Voice 3 (`$D40E–$D414` — Electro Beat & Breakdowns):**
  * **Bars 1–2 (`Steps 0–31`):** Full half-time / electro stride (`Triangle Kick` + `White-Noise Snare` + `Closed Hat`).
  * **Bars 3–4 (`Steps 32–63`):** **Beat Breakdown** — kick and snare drop out for 2 bars while the bass filters down and the lead floats over the harmonic progression, snapping back in with a **4-step snare fill (`Steps 60–63`)**.
  * **Bars 5–7 (`Steps 64–111`):** Full groove returns with brighter filter cutoff.
  * **Bar 8 (`Steps 112–127`):** **Sub-Drop Pause (`Steps 112–123`)** followed by a **snare turnaround (`Steps 124–127`)** into the loop restart.

---

## 2. Pure Integer C99 / `cc65` SID Pattern Tables (`cobalt_city_walk_sid.h`)

```c
#ifndef COBALT_CITY_WALK_SID_H
#define COBALT_CITY_WALK_SID_H

#include <stdint.h>

/* C64 PAL SID 16-Bit Frequency Values (F_out = F_clk * Freq / 16777216, F_clk = 985248 Hz) */
enum CobaltWalkSidNote {
    N_REST = 0x0000,
    N_B1   = 0x0423,
    N_C2   = 0x0462,
    N_D2   = 0x04EC,
    N_E2   = 0x0586,
    N_G2   = 0x0697,
    N_A2   = 0x0765,
    N_B2   = 0x0846,
    N_C3   = 0x08C5,
    N_D3   = 0x09D8,
    N_E3   = 0x0B0C,
    N_F3   = 0x0BB5,
    N_G3   = 0x0D2E,
    N_A3   = 0x0ECA,
    N_B3   = 0x108D,
    N_C4   = 0x118A,
    N_D4   = 0x13B1,
    N_E4   = 0x1619,
    N_FS4  = 0x18CA,
    N_G4   = 0x1A5D,
    N_A4   = 0x1D94,
    N_B4   = 0x211A,
    N_C5   = 0x2314,
    N_D5   = 0x2762,
    N_E5   = 0x2C32
};

/* Voice 1: 64-Step (4-Bar) Rolling Electro Bassline (repeats twice per 128-step phrase) */
static const uint16_t COBALT_WALK_BASS_64[64] = {
    /* Bar 1: E2 groove */
    N_E2, N_REST, N_E2, N_E3,   N_E2, N_REST, N_G2, N_E2,
    N_E2, N_REST, N_E2, N_E3,   N_A2, N_G2,   N_E2, N_D2,
    /* Bar 2: D2 shift */
    N_D2, N_REST, N_D2, N_D3,   N_D2, N_REST, N_F3, N_D2,
    N_D2, N_REST, N_D2, N_D3,   N_G2, N_F3,   N_D2, N_C2,
    /* Bar 3: C2 tension */
    N_C2, N_REST, N_C2, N_C3,   N_C2, N_REST, N_D2, N_E2,
    N_C2, N_REST, N_C2, N_C3,   N_E2, N_D2,   N_C2, N_B1,
    /* Bar 4: B1 turnaround */
    N_B1, N_REST, N_B1, N_B2,   N_D2, N_REST, N_E2, N_G2,
    N_A2, N_REST, N_G2, N_REST, N_E2, N_D2,   N_C2, N_B1
};

/* Voice 2: 64-Step Spacious Neo-Noir Lead Hook (routed through SID resonant filter) */
static const uint16_t COBALT_WALK_LEAD_64[64] = {
    /* Bar 1 */
    N_E4,  N_REST, N_REST, N_REST,   N_G4,  N_REST, N_B4,  N_REST,
    N_E5,  N_REST, N_REST, N_D5,     N_B4,  N_REST, N_REST, N_REST,
    /* Bar 2 */
    N_D4,  N_REST, N_REST, N_REST,   N_F3,  N_REST, N_A4,  N_REST,
    N_D5,  N_REST, N_REST, N_C5,     N_A4,  N_REST, N_REST, N_REST,
    /* Bar 3 */
    N_C4,  N_REST, N_REST, N_REST,   N_E4,  N_REST, N_G4,  N_REST,
    N_B4,  N_REST, N_REST, N_REST,   N_G4,  N_REST, N_E4,  N_REST,
    /* Bar 4 */
    N_B3,  N_REST, N_REST, N_D4,     N_FS4, N_REST, N_B4,  N_REST,
    N_D5,  N_REST, N_B4,   N_REST,   N_G4,  N_REST, N_REST, N_REST
};

/* Voice 3: 64-Step Percussion Pattern (0 = Rest, 1 = Triangle Kick, 2 = Noise Snare, 3 = Hi-Hat) */
static const uint8_t COBALT_WALK_DRUMS_64[64] = {
    1, 0, 3, 0,  2, 0, 3, 0,  1, 0, 3, 1,  2, 0, 3, 3,
    1, 0, 3, 0,  2, 0, 3, 0,  1, 0, 3, 1,  2, 0, 3, 3,
    1, 0, 3, 0,  2, 0, 3, 0,  1, 0, 3, 1,  2, 0, 3, 3,
    1, 0, 3, 0,  2, 0, 3, 0,  1, 3, 2, 0,  2, 2, 3, 3
};

/* Helper: Returns 1 if step (0..127) is inside a beat breakdown, 2 if snare turnaround fill */
static inline uint8_t cobalt_walk_sid_get_break_state(uint8_t step128) {
    if ((step128 >= 60 && step128 <= 63) || (step128 >= 124 && step128 <= 127)) {
        return 2; /* Snare fill */
    }
    if ((step128 >= 32 && step128 <= 59) || (step128 >= 112 && step128 <= 123)) {
        return 1; /* Beat dropout breakdown */
    }
    return 0; /* Full electro stride */
}

#endif /* COBALT_CITY_WALK_SID_H */
```

---

## 3. C64 SID Register Mapping (`$D400–$D418`)
* **Master Volume & Filter (`$D415–$D418`):**
  * `$D417 = $03` (Route Voice 1 Bass + Voice 2 Lead through the resonant filter; keep Voice 3 Drums clean).
  * `$D418 = $1F` (Lowpass filter enabled, max volume `15`).
  * Sweep `$D416` (`Filter Cutoff Hi`) from `$22` during beat breakdowns up to `$68` on lead note attacks with resonance `$D417 = $D3`.
* **Voice 2 (`6581` Gritty Lead):**
  * Pulse Width `$D409/$D40A = $0680`, ADSR `$D40C = $18`, `$D40D = $A8`, Waveform `$D40B = $41` (Pulse) or `$61` (Combined Pulse+Sawtooth on `6581` for maximum analog grit).