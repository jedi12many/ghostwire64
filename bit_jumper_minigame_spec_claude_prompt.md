# BIT JUMPER & MAIN UI SHELL // Standalone Spec & AI Build Prompt

**Parent Project:** GHOSTWIRE // 64  
**Module Role:** Persistent `40x25` Split-Screen Main UI + Unified **Bit Jumper** Hacking Engine (used in both Step 2 Pre-Mission Scout and Step 4 Live-Breach Quick-Hacks)  
**Target Architecture:** PC Cross-Development Prototype (C99 + Raylib) -> Commodore 64 (`cc65` / `Oscar64` + 6502 Assembly, tested in VICE `x64sc`)

---

## Part 1: Copy-Paste Prompt for Claude

> **Copy everything inside the quote block below and paste it into Claude to initialize the repository with both the Main UI shell and Bit Jumper:**
>
> I am starting a new GitHub repository for **GHOSTWIRE // 64**, a Commodore 64 cyberpunk tactical RPG. For this initial repo milestone, please build **both** the persistent **`40x25` (`320x200 px`) C64 Split-Screen Main UI shell** and **Bit Jumper**, our core oscilloscope hacking minigame that runs inside the Main UI's `26x19` Primary Detail Pane.
>
> Please read the attached `scope_runner_spec.md` carefully and scaffold the project so I can build, play, and test it natively on my PC right now, while keeping the core logic 100% ready to port into a larger C64 (`cc65` / `Oscar64` + 6502 assembly) codebase later.
>
> **Core Requirements:**
> 1. **Dual-Layer Architecture & Folder Structure:**
>    - `bit_jumper/core/` (`ui_state.h`, `bit_jumper_core.h`, `bit_jumper_core.c`): Pure C99 using **only fixed-point integer math (`uint8_t`, `int8_t`, `uint16_t`, `int16_t`)**—zero `float` or `double` variables, zero dynamic heap allocation (`malloc`), and zero platform headers—verified against `cc65` (`cl65 -t c64`) from the start so 6502 issues show up early.
>    - `bit_jumper/pc_shell/` (`main_pc.c`): Lightweight PC wrapper using **Raylib** that renders the full `320x200 px` (`40x25` character grid, `8x8` bitmap font) VIC-II screen scaled 3x/4x with the authentic 16-color VIC-II palette, keyboard/gamepad controls, and an external debug HUD (with live gravity/physics tuning, Cyberdeck Tiers `T1–T5`, Condition `MINT/WORN/JUNK`, Security Levels `LVL 1–10`, and `PRE-SCOUT` vs `LIVE-HACK` toggles).
> 2. **Full `40x25` (`320x200 px`) Persistent Split-Screen Main UI:**
>    - Render the complete C64 split-screen layout using authentic `8x8` PETSCII/custom glyphs and VIC-II colors:
>      - **Top Static Status Rail (`Row 0`, `Cols 0–39`):** Title/Location, Protagonist Level, `REP`, `¥` Nuyen, active Story Arc lock, and live `TRACE %` bar.
>      - **Bottom Telemetry & Deck Log Rail (`Rows 22–24`, `Cols 0–39`):** Active Cyberdeck RAM (`MU`) & Thermal `HEAT %` meter, consumable counts (`COOL`, `CAP`), and scrolling 2-line terminal output log.
>      - **Right Static Squad & Mode Rail (`Rows 1–21`, `Cols 28–39`):** Selectable roster slots (`[0] DECK`, `[1–4]` Runners with live HP/status badges, `[5] DRV` Wheelman) and primary pane mode tabs (`[C] DOSSIER`, `[H] HACK`, `[M] MAP`, `[V] CAM`).
>      - **Primary Detail Pane (`Rows 2–20`, `Cols 1–26` = `26x19` chars / `208x152 px`):** Hosts **Bit Jumper** when `[H]` is active (and placeholder views for `[C]`, `[M]`, `[V]` so all UI rails are interactive).
> 3. **Bit Jumper Minigame (Inside the `26x19` / `208x152 px` Primary Pane):**
>    - **Milestone A (Build First):** Full `40x25` Main UI shell + `26x19` Bit Jumper auto-run platforming, up to **256 waveform cells** (1-page 6502 array, length scaled by `sec_level` for 15–35s runs at 50 Hz PAL), jump + jet-thrust held inside the `37 px` headroom above `+5V`, an attack program on Fire, ECC shield, and debug HUD.
>    - **Milestone B (Add Next):** The C64 Port 2 joystick control model (Up jump/thrust, Fire attack, Down/Left/Right counter-daemons) and an opposing Netrunner Sys-Op AI (`SEC LVL 3–10`) with five defense attacks.
>    - **Milestone C:** Tabletop `1d20` resolution, `SAFE_TRACE.SYS`, `AUTORUN.SH`, the roll-penalty condition rules, the `.SID` soundtracks and effects (section 9), and the campaign contract.
> 4. **Clean Integration Contract:**
>    - On reaching `.BIN`, wiping out, jacking out early (`Esc`), or `[A] AUTORUN.SH`, the core rolls `1d20 + DeckCPU + ProgTier + wave_skill_bonus + condition_roll_mod + van_scout_mod` vs `NodeDC`, populates `BitJumperResult` with the full breakdown, and the shell prints it into the Bottom Terminal Log Rail and Top Trace Bar.
>
> Start by creating the repository structure (`bit_jumper/core/` and `bit_jumper/pc_shell/`), `ui_state.h`, `bit_jumper_core.h`, `bit_jumper_core.c`, and `main_pc.c` with a build script.

---

## Part 2: Main UI (`40x25`) & Bit Jumper Technical Specification

### 1. Full `40x25` (`320x200 px`) Split-Screen Layout Budget

The entire C64 display is `320 x 200 px` (`40` columns $\times$ `25` rows of `8x8` character cells). Static rails frame the screen so the player never loses squad telemetry or trace alerts during a hack:

| Region | Character Grid (`Cols`, `Rows`) | Pixel Rect (`X, Y, W, H`) | Contents & Live Telemetry |
| :--- | :--- | :--- | :--- |
| **Top Status Rail** | `Cols 0–39`, `Row 0` (`40x1`) | `0, 0, 320, 8` | `GHOSTWIRE//64`, `LVL`, `REP`, `¥` Nuyen, Arc Lock, and live `TRACE %` meter. |
| **Primary Detail Pane** | `Cols 1–26`, `Rows 2–20` (`26x19`) | `8, 16, 208, 152` | Active workspace: hosts **Bit Jumper** (`[H]`), Character/Bar Dossier (`[C]`), Subnet Map (`[M]`), or Mission Cam (`[V]`). |
| **Pane Frame Border** | `Col 0`, `Col 27`, `Row 1`, `Row 21` | Surrounding `1-char` border | Double-line PETSCII box framing the `26x19` Primary Pane; flashes Light Red on alert or Light Green on `Nat 20`. |
| **Right Squad & Mode Rail** | `Cols 28–39`, `Rows 1–21` (`12x21`) | `224, 8, 96, 168` | Roster slots (`[0] DECK`, `[1–4]` Runners + HP/Intent, `[5] DRV` Wheelman) + Mode tabs (`[C] [H] [M] [V]`). |
| **Bottom Deck & Log Rail** | `Cols 0–39`, `Rows 22–24` (`40x3`) | `0, 176, 320, 24` | Row 22: `RAM` (`MU` bar), `HEAT %`, `COOL` & `CAP` counts. Rows 23–24: 2-line scrolling terminal & dice roll log. |

### 2. Bit Jumper Viewport Geometry (Inside the `26x19` Primary Pane)

Bit Jumper renders strictly inside the **`26x19` character (`208x152 px`) Primary Detail Pane** (`X = 8..215`, `Y = 16..167`), leaving all static rails intact:

* **Oscilloscope Signal Levels (Screen Coordinates / Pane-Local Coordinates):**
  * **`+5V` HIGH Plateau Line:** Screen `Y_HIGH = 74` (local pane `Y = 58` inside the `152 px` height; `37 px` headroom from sprite top to pane top border).
  * **`0V` LOW Ground Trough Line:** Screen `Y_LOW = 124` (local pane `Y = 108` inside the `152 px` height).
  * **Netrunner Sprite Anchor X:** Fixed at screen `X = 48` (local pane `X = 40` inside the `208 px` width), with the waveform scrolling left underneath (`$D016` horizontal soft-scroll on C64).

### 3. Authentic VIC-II Color Palette Mapping

All rendering (both Main UI rails and Bit Jumper) must restrict itself to the 16 Commodore 64 VIC-II colors:

* **Main UI Backdrop & Rails:** `6` Blue (`#40318D`) headers/bars, `14` Light Blue (`#7869C4`) borders/text, `0` Black (`#000000`) log/pane wells.
* **Oscilloscope Background:** `0` Black (`#000000`)
* **Graticule Dots & `0V` Label:** `11` Dark Grey (`#505050`) / `12` Medium Grey (`#787878`)
* **Square-Wave Trace (`+5V` & `0V`):** `7` Yellow (`#BFCE72`) with `1` White (`#FFFFFF`) top-edge specular pixel
* **`.BIN` Target Cartridge & ECC Shield:** `13` Light Green (`#94E089`) & `5` Green (`#55A049`)
* **Netrunner Sprite & Pulse Shots:** `3` Cyan (`#67B6BD`), `14` Light Blue (`#7869C4`), `1` White (`#FFFFFF`)
* **Firewall Blocks & ICE Hunter Bots:** `2` Red (`#883932`) & `10` Light Red (`#B86962`)
* **Effects:** `4` Purple (`#8B3F96`) `PIERCE_BEAM` and inversion warning; `10` Light Red / `8` Orange (`#8B5429`) surging trace; `7` Yellow / `8` Orange thrust exhaust

---

### 4. 6502 Fixed-Point Physics & Data Constraints (50 Hz PAL Baseline)

To guarantee rock-solid 50fps (PAL) performance on a 0.985 MHz 6502 CPU without floating-point emulation:

* **8.8 Fixed-Point Coordinates (`int16_t`):**
  * Position and velocity use **8.8 fixed-point** (`1 pixel = 256 subpixels`, i.e., `pos_px = pos_fp >> 8`).
  * Tuned 50 Hz PAL constants (gravity, jump adjust and both thrust values are exposed in the Debug HUD for live tuning):
    * `GRAVITY_FP = +46` (`~0.18 px/tick^2`)
    * `JUMP_VEL_FP` by deck tier `T1–T5` = `-720`, `-755`, `-790`, `-825`, `-860`, plus `-16` per point of `REF`
    * Releasing Up early trims the climb to `-256` (`1 px/tick`), so a tap is a short hop
    * `THRUST_ACCEL_FP = 96` per tick, up to a fastest climb of `THRUST_CLIMB_FP = 384` (`1.5 px/tick`)
    * `SCROLL_SPD_FP = 384 + (sec_level * 24) - (eff_deck_cpu * 12) + heat_bonus` (`~1.4 to 2.6 px/tick`; `heat_bonus = heat_pct / 2`, live hacks only)
  * **Forgiveness:** 4 ticks of late jump after leaving a ledge, a 5-tick jump buffer, and a 4 px step-up onto a ledge (jumps and thrust only; walking off a ledge always drops the runner).
  * **Ceiling:** the sprite stops at the top of the pane.
  * **Plateau faces:** more than 4 px below the line there is no flying on underneath the trace. Reaching a plateau's face counts as dropping to `0V`.
* **Waveform Track Representation (`uint8_t segments[256]` — Single 6502 Page):**
  * Track length scales with `sec_level` from **96 cells** (`LVL 1`, ~18s) up to **240 cells** (`LVL 10`, ~33s). Each cell (`16 px` wide on C64) fits in a single byte (`LDA segments,X`):
    * `Bit 0`: Signal level (`1` = `+5V` HIGH pulse cell, `0` = `0V` LOW trough)
    * `Bit 1`: Firewall barrier present (`1` = active barrier; a separate 32-byte bitmap marks the two-block ones)
    * `Bit 2`: `.BIN` goal marker (`1` = end of bus)
    * `Bits 3–7`: Rolling pulse checkpoint index (`0–31`)
* **Hardware Sprite Allocation (VIC-II, Clipped to `Cols 1–26` Pane):**
  * `Sprite 0`: Netrunner avatar (`24x21` multicolor)
  * `Sprite 1`: ECC Shield halo / `.BIN` goal highlight
  * `Sprites 2–4`: Active ICE Hunter-Seeker bots (max 3 simultaneous inside the `208 px` pane)
  * `Sprites 5–6`: Active attack program shots (max 2 simultaneous inside the `208 px` pane)

---

### 5. Controls & Input Mapping

The netrunner always sprints forward. The C64 build is designed around one joystick in Port 2; the PC keys mirror it.

| Action | C64 Joystick (Port 2) | PC Keyboard / Mouse | PC Gamepad | Input bit |
| :--- | :--- | :--- | :--- | :--- |
| **Jump; hold in mid-air to Jet-Thrust** | Up | `W`, `Up Arrow` | Stick or D-pad up | `0x01` |
| **Attack Program** | Fire | `F`, `Space`, `Enter`, Left-Click in the pane | `A` or `X` | `0x02` |
| **Abort / Jack-Out** | `RUN/STOP` or `Q` (keyboard) | `Esc` | Back | `0x04` |
| **`GROUND_SLAM.EXE`** | Down | `S`, `Down Arrow` | Stick or D-pad down | `0x08` |
| **`CLOCK_SLIP.DAT`** | Left | `A`, `Left Arrow` | Stick or D-pad left | `0x10` |
| **`PHASE_DASH.SYS`** | Right | `D`, `Right Arrow` | Stick or D-pad right | `0x20` |

* **Shell keys:** `C`, `H`, `M`, `V` switch the Primary Pane mode, except that during a run `M` cycles the soundtrack (the rail still opens the map); `0–5` inspect the deck or a runner. On PC, `R` restarts, `F2` toggles 3x/4x, and `P`, `B`, `I`, `O`, `N` force a Sys-Op cast (moat, wall, ICE, surge, invert) for debugging.
* **Start and retry:** Up or Fire. **`AUTORUN.SH`:** `A` on the ready screen (gamepad `Y`), before the run starts. Once running, `A` is Left.
* **Held input:** `bit_jumper_update(input)` takes the buttons held on that tick and finds the fresh presses itself.

#### Jet-Thrust

* Hold Up in mid-air and, once the jump has slowed to the thrust climb speed, the deck lifts the runner as high as the `37 px` ceiling, to float across wide `0V` moats.
* **Fuel (`thrust_fuel`):** `40 + (deck_tier * 20) + (runner_ref * 8)`, so `T1 = 60` to `T5 = 140` before `REF`. *Arena Rig-Jockey* adds `40`.
* Thrusting drains `2` per tick. Fuel recharges by `1` (`T1–T2`) or `2` (`T3–T5`) per tick, only while standing on `+5V`.

#### Attack Programs

Fire sends one horizontal shot from the runner at `5 px/tick`, at most 2 in flight. Each shot hits a given target once: one block off a firewall, or `1 HP` off an ICE bot.

| Program | Shape | On hit |
| :--- | :--- | :--- |
| `PULSE_SHOT.BIN` (default) | `4x2 px` | Stops at the first target |
| `PIERCE_BEAM` | `10x2 px` | Passes through to further targets |
| `ARC_WAVE` | `4x20 px` | Stops at the first target; reaches ICE above and below the muzzle |

#### Counter-Daemons

Each has its own cooldown, shown with `[D] [L] [R]` readiness badges. `T1` decks run `1` daemon, `T2–T3` run `2`, `T4–T5` all `3`. `daemon_slots` says which are loaded; past the deck's limit, the order is Down, Left, Right.

| Daemon | Effect | Cooldown |
| :--- | :--- | :--- |
| `GROUND_SLAM.EXE` (Down) | Cancels thrust and drops straight down (`6 px/tick`), dodging high ICE. The landing shockwave shatters any firewall within `24 px` ahead, and walls fallen through shatter too. From the ground the shockwave is immediate. A fresh press of Up pulls out of the drop. | `200` ticks |
| `CLOCK_SLIP.DAT` (Left) | Slows the scroll by `40%` for `125` ticks (`2.5s`). Counters `CLOCK_SURGE` and tight moats. | `300` ticks |
| `PHASE_DASH.SYS` (Right) | Surges `32 px` extra over `8` ticks, flying level, with `24` ticks of immunity to walls and ICE. It does not save a runner from `0V`. | `250` ticks |

---

### 6. Equipment & Stat Modifiers (`BitJumperConfig` Input Struct)

The parent game passes a compact `BitJumperConfig` struct into `bit_jumper_init(&cfg)`:

```c
typedef struct {
    uint8_t context;        // 0 = PRE_SCOUT (Step 2), 1 = LIVE_HACK (Step 4)
    uint8_t sec_level;      // 1..10 (scales track length 96..240 cells, speed, and Sys-Op AI)
    uint8_t deck_tier;      // 1..5
    uint8_t deck_cpu;       // 0..4: slows the scroll and adds to the roll
    uint8_t deck_condition; // 0 = MINT, 1 = WORN, 2 = JUNK (roll penalty and glitches, never stats)
    uint8_t runner_ref;     // Protagonist REF attribute (1..6)
    uint8_t skill_flags;    // Bitmask: 0x01 Carrier Stabilizer, 0x02 Arena Rig-Jockey (+40 thrust fuel)
    uint8_t heat_pct;       // 0..100 (Live-Hack thermal penalty speeds up wave)
    uint8_t attack_program; // 0 = PULSE_SHOT, 1 = PIERCE_BEAM, 2 = ARC_WAVE
    uint8_t prog_tier;      // 0..5: roll bonus
    uint8_t node_dc;        // 1..40, 0 = 10 + sec_level; a live hack adds 1
    int8_t van_scout_mod;   // -10..10: Wheelman perks and van, e.g. CLOSE_SPOT +2, SIGINT_DISH +2
    uint8_t has_no_entanglements;   // intercepts one natural 1
    uint8_t safe_trace_installed;   // SAFE_TRACE.SYS v1.0, default 1
    uint8_t autorun_tier;   // 0 = none, 1..3: AUTORUN.SH version
    uint8_t daemon_slots[3];// 1 = loaded on [DOWN, LEFT, RIGHT]; the deck tier caps how many count
    uint8_t sid_track_id;   // 0..3 soundtrack, 4 = SFX_ONLY
    uint16_t prng_seed;     // track, Sys-Op and dice
} BitJumperConfig;
```

`bit_jumper_default_config(&cfg)` fills in the weakest build with `SAFE_TRACE` and `AUTORUN` v1.0 installed, all three daemons loaded and `NEON_DRIFT.SID` slotted.

* **Deck Tier & Condition Scaling:**

| Deck tier | T1 | T2 | T3 | T4 | T5 |
| :--- | --: | --: | --: | --: | --: |
| Thrust fuel (before `REF`) | 60 | 80 | 100 | 120 | 140 |
| Fuel recharge per tick | 1 | 1 | 2 | 2 | 2 |
| Daemon slots | 1 | 2 | 2 | 3 | 3 |
| Attack cooldown, ticks (before `REF`) | 22 | 18 | 14 | 11 | 8 |
| ECC shield | no | no | yes | yes | yes |

  * **ECC shield:** one charge. It bounces the runner out of one `0V` pit (refilling thrust fuel), or absorbs one firewall or ICE hit.
* **`MINT` / `WORN` / `JUNK` (the rule for all gear):** condition never reduces hardware stats (`RAM`, `CPU`, thrust, weapon damage, armor). A `JUNK` T3 deck keeps its full speed, fuel, shield and cooldowns.

| Condition | Roll modifier | Glitch chance |
| :--- | --: | :--- |
| `MINT` (`0`) | `0` | none |
| `WORN` (`1`) | `-1` | none |
| `JUNK` (`2`) | `-3` | `1 in 8` |

  * A `JUNK` deck rolls for a glitch on every daemon press (the daemon jams for `40` ticks and the HUD flickers) and once on resolution (`+8%` Trace).
* **Protagonist Modifiers:**
  * Each point of `REF` adds `+16` subpixels (`+0.0625 px/tick`) to jump impulse, adds `8` thrust fuel, and trims `1` tick off attack cooldown (minimum `2`).
  * *Carrier Stabilizer* (`0x01`) widens multi-cell `+5V` plateaus by +1 cell; *Arena Rig-Jockey* (`0x02`) grants **+40 thrust fuel**.
  * *Context Difference:* `PRE_SCOUT` (`0`) vs. `LIVE_HACK` (`1`) differ only by the `heat_pct` waveform speed penalty (and `+1` Node DC in the parent roll).

---

### 7. Opposing Netrunner AI (`SEC LVL 3–10` — Milestone B)

* **`SEC LVL 1–2` (Unmanned Router):** No opposing netrunner. Pure square-wave jumping to `.BIN`.
* **`SEC LVL 3–10` (Active Corporate Sys-Op):** Runs a countdown timer (`240` ticks at `LVL 3` down to `100` ticks at `LVL 10`, in steps of `20`). When it fires, the Sys-Op casts one of the programs loaded at that level, each equally likely:

| Cast | From | Effect | Countered by |
| :--- | --: | :--- | :--- |
| `CARVE_MOAT.SYS` | 3 | Collapses `1–2` upcoming `+5V` cells into a `0V` moat `2–4` cells wide | Jet-Thrust, Phase-Dash |
| `FIREWALL_BLK.EXE` | 3 | Places a red firewall on an upcoming plateau; from `LVL 7`, half are `2` blocks tall | Attack Program, Ground Slam, Jet-Thrust |
| `HUNTER_ICE.BIN` | 4 | Hovering ICE bot, low (hits a runner on the line) or high (hits one hovering), flying left on a sine wave. `2 HP` from `LVL 8`, else `1 HP`. At most `3` at once | Attack Program, Ground Slam |
| `CLOCK_SURGE.OVR` | 5 | Scroll speed `+45%` for `150` ticks (`3.0s`); the trace flashes warning colors | Clock-Slip |
| `SIGNAL_INVERT.DAT` | 7 | `50`-tick (`1.0s`) warning strobe, then the next `6` cells swap `+5V` and `0V` | Jet-Thrust, Clock-Slip |

* **Range:** track changes land `120–160 px` ahead of the runner, and the first changed cell must start on screen, which caps them at `152 px`. ICE appears with its center `120–160 px` ahead.
* **Fairness (every run must stay beatable):**
  * A firewall needs plateau around it and `4` clear cells to any other firewall.
  * A moat is never wider than `4` cells, with `3` cells of open ground either side.
  * An inversion is only cast where no firewall is near and the flipped track has no pit over `4` cells. Other casts leave its cells alone until it lands.
  * With no fair target the cast waits, and after `100` ticks the Sys-Op picks again.
  * The track is not changed within the last `6` cells before `.BIN`.
  * A bot destroyed by the ECC shield does not count as purged.
* **Log:** every cast and every daemon trigger is printed to the Bottom Terminal Log Rail.

---

### 8. Scoring, Resolution & Return Contract

The hack ends on `.BIN`, a wipeout, a jack-out (`Esc`) or `[A] AUTORUN.SH`. The core scores it, rolls the check at once and fills `bj_result`:

```c
typedef struct {
    uint8_t completed;         // 1 when minigame ends
    uint8_t reached_bin;       // 1 if .BIN captured by playing
    uint16_t pulses_crossed;   // Number of +5V high cells cleared
    uint16_t total_pulses;     // Total +5V high cells in waveform (moats and inversions change it)
    uint8_t ice_kills;         // Enemy ICE bots destroyed
    int8_t  wave_skill_bonus;  // -3 to +5 modifier fed into the d20 roll
    uint8_t fail_reason;       // 0 = NONE, 1 = DROPPED_0V, 2 = HIT_WALL, 3 = HIT_ICE, 4 = JACKED_OUT

    uint8_t used_autorun;      // 1 if AUTORUN.SH resolved it
    uint8_t raw_d20;           // 1..20
    uint8_t cpu_bonus;
    uint8_t prog_tier;
    int8_t  condition_roll_mod;
    int8_t  van_scout_mod;
    int16_t total_roll;
    uint8_t target_dc;
    uint8_t outcome_tier;      // 0 = BLACK_ICE_FEEDBACK (nat 1), 1 = FAIL, 2 = SUCCESS, 3 = CRITICAL_ROOT

    uint8_t ram_discount_pct;  // 50 after a breach
    uint8_t blind_entry;       // 1 after a fail or feedback
    uint8_t trace_delta;       // percent to add to TRACE
    uint16_t bonus_nuyen;      // natural 20 only: sec_level * 100
    uint8_t entanglement_used; // caller clears has_no_entanglements
    uint8_t junk_glitched;     // a JUNK glitch added trace
} BitJumperResult;
```

#### Wave bonus

| Result | `wave_skill_bonus` |
| :--- | --: |
| Captured `.BIN` | `+5` |
| `75%` or more of `+5V` cells crossed | `+4` |
| `50%` or more | `+2` |
| `25%` or more | `+0` |
| Under `25%` | `-3` |

* Purging `2+` ICE Hunter bots adds `+1`, capped at `+5`.
* Jacking out early scores on the same table.

#### `SAFE_TRACE.SYS v1.0` (installed by default)

* The wave bonus never goes below `-1`.
* A wipeout spikes Trace by `+8%` instead of `+14%`. Jacking out is not a wipeout and costs no Trace.

#### `AUTORUN.SH`

Resolves a hack without platforming, before the first tick of a run.

| Version | Wave bonus | Extra Trace |
| :--- | --: | --: |
| `v1.0` | `+1` | `+8%` |
| `v2.0` | `+2` | `+5%` |
| `v3.0` | `+3` | `+2%` |

#### The `1d20` check

`total = raw_d20 + cpu_bonus + prog_tier + wave_skill_bonus + condition_roll_mod + van_scout_mod`

| Roll | Outcome |
| :--- | :--- |
| Natural `20` | Critical Root, whatever the total. `50%` RAM discount and `¥100 x sec_level` of paydata |
| Natural `1` | Black ICE Feedback, blind entry. With *No Entanglements* it is intercepted once, and the total decides instead |
| `total >= dc` | Success. `50%` RAM discount cached |
| `total < dc` | Fail. Blind entry |

The die comes from a 16-bit LCG seeded from `prng_seed`, kept apart from the track generator, so the same seed and inputs give the same result on PC and 6502. What Critical Root and Black ICE Feedback do beyond this is for the campaign to decide.

---

### 9. Cyberdeck `.SID` Soundtracks & Effects

The note table, the four tracks and the voice setup are in `bit_jumper_milestone_c_custom_sid_soundtrack_spec.md`, and `core/sid_audio.c` carries them unchanged.

* **Core (`core/sid_audio.[ch]`):** once per 50 Hz frame `sid_audio_tick(flags)` writes the next values of the SID registers `$D400-$D418` into `sid_regs`. The C64 build copies them to the chip.
* **Chips (`sid_track_id`):** `0 NEON_DRIFT`, `1 BLACK_ICE`, `2 ZERO_COOL`, `3 GHOST_DUB`, `4 SFX_ONLY`.
* **Tempo:** `CLOCK_SURGE` takes `2` frames off each step (never under `3`); `CLOCK_SLIP` adds `3`. A change lands on the next step.
* **Effects on voice 3**, `6-10` frames each, lowest priority first: jet (held while thrusting), jump, shot, phase-dash, clock-slip, slam, explosion (firewall, ICE, shield or wipeout), glitch. Percussion is silent while one plays.
* **PC shell:** `M` during a run, or the HUD's `SID` buttons, changes the chip without restarting. `pc_shell/sid_synth.c` stands in for the chip: three voices and envelopes, no filter.
