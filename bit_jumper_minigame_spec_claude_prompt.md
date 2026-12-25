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
>    - **Milestone A (Build First):** Full `40x25` Main UI shell + `26x19` Bit Jumper platforming, up to **256 waveform cells** (1-page 6502 array, length scaled by `sec_level` for 15–35s runs at 50 Hz PAL), tuned gravity so full jumps + double-hop stay inside the `37 px` headroom above `+5V`, Pulse Blaster shot, ECC shield, and debug HUD.
>    - **Milestone B (Add Next):** Opposing Netrunner Sys-Op AI (`SEC LVL 3–10`) casting Firewall Blocks, `0V` pit wideners, and ICE Hunter-Seeker bots.
> 4. **Clean Integration Contract:**
>    - On reaching `.BIN`, wiping out, or jacking out early (`Esc`), populate `BitJumperResult` (`reached_bin`, `pulses_crossed`, `total_pulses`, `ice_purged`, `wave_skill_bonus` from `-3` to `+5`, and `fail_reason`), roll `1d20 + EffectiveDeckCPU + ProgTier + Attr/Skill + wave_skill_bonus` vs `NodeDC`, and print the live result into the Bottom Terminal Log Rail and Top Trace Bar.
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

---

### 4. 6502 Fixed-Point Physics & Data Constraints (50 Hz PAL Baseline)

To guarantee rock-solid 50fps (PAL) performance on a 0.985 MHz 6502 CPU without floating-point emulation:

* **8.8 Fixed-Point Coordinates (`int16_t`):**
  * Position and velocity use **8.8 fixed-point** (`1 pixel = 256 subpixels`, i.e., `pos_px = pos_fp >> 8`).
  * Tuned 50 Hz PAL constants (calibrated so even a Tier 5 full jump + air-hop peaks within the `37 px` pane headroom):
    * `GRAVITY_FP = +46` (`~0.18 px/tick^2`, exposed in Debug HUD for live tuning)
    * `JUMP_VEL_T1_FP = -720` (`-2.81 px/tick`, ~22 px apex) up to `JUMP_VEL_T5_FP = -860` (`-3.36 px/tick`, ~31 px apex)
    * `AIR_HOP_VEL_FP = -560` (`-2.19 px/tick`)
    * `SCROLL_SPD_FP = 384 + (sec_level * 24) - (eff_deck_cpu * 12) + heat_bonus` (`~1.5 to 2.6 px/tick`)
* **Waveform Track Representation (`uint8_t segments[256]` — Single 6502 Page):**
  * Track length scales with `sec_level` from **96 cells** (`LVL 1`, ~16s) up to **240 cells** (`LVL 10`, ~34s). Each cell (`16 px` wide on C64) fits in a single byte (`LDA segments,X`):
    * `Bit 0`: Signal level (`1` = `+5V` HIGH pulse cell, `0` = `0V` LOW trough)
    * `Bit 1`: Firewall barrier present (`1` = active barrier)
    * `Bit 2`: `.BIN` goal marker (`1` = end of bus)
    * `Bits 3–7`: Rolling pulse checkpoint index (`0–31`)
* **Hardware Sprite Allocation (VIC-II, Clipped to `Cols 1–26` Pane):**
  * `Sprite 0`: Netrunner avatar (`24x21` multicolor)
  * `Sprite 1`: ECC Shield halo / `.BIN` goal highlight
  * `Sprites 2–4`: Active ICE Hunter-Seeker bots (max 3 simultaneous inside the `208 px` pane)
  * `Sprites 5–6`: Active Pulse Blaster bolts (max 2 simultaneous inside the `208 px` pane)

---

### 5. Controls & Input Mapping

| Action | PC Keyboard / Mouse | C64 Joystick (Port 2) + Keyboard |
| :--- | :--- | :--- |
| **Jump / Hold for High Arc** | `Space`, `W`, `Up Arrow`, Left-Click | `Joystick Up` (or `Space` / `W`) |
| **Mid-Air Thruster Hop** | Press Jump again mid-air *(Deck T3+ or Rig-Jockey)* | Press `Joystick Up` again mid-air |
| **Fire Pulse Blaster** | `F`, `X`, `Enter`, Right-Click | `Joystick Fire Button` (or `F` / `X`) |
| **Switch Primary Pane Mode** | `C` (Dossier), `H` (Hack), `M` (Map), `V` (Cam) | `C`, `H`, `M`, `V` keys |
| **Inspect Roster / Deck Slot** | `0` (Deck), `1–4` (Runners), `5` (Wheelman) | `0–5` number keys |
| **Abort / Jack-Out Early** | `Esc` | `RUN/STOP` or `Q` |

---

### 6. Equipment & Stat Modifiers (`BitJumperConfig` Input Struct)

The parent game passes a compact `BitJumperConfig` struct into `bit_jumper_init(&cfg)`:

```c
typedef struct {
    uint8_t context;        // 0 = PRE_SCOUT (Step 2), 1 = LIVE_HACK (Step 4)
    uint8_t sec_level;      // 1..10 (scales track length 96..240 cells, speed, and Sys-Op AI)
    uint8_t deck_tier;      // 1..5
    uint8_t deck_cpu;       // 0..4 base CPU speed bonus
    uint8_t deck_cond;      // 0 = MINT, 1 = WORN (-1 eff CPU), 2 = JUNK (-2 eff CPU, no ECC)
    uint8_t runner_ref;     // Protagonist REF attribute (1..6)
    uint8_t skill_flags;    // Bitmask: 0x01 Carrier Stabilizer, 0x02 Arena Rig-Jockey (+1 air-hop)
    uint8_t heat_pct;       // 0..100 (Live-Hack thermal penalty speeds up wave)
    uint16_t prng_seed;     // 16-bit LFSR seed
} BitJumperConfig;
```

* **Deck Tier & Condition Scaling:**
  * `T1–T2`: Standard jump, 0 base mid-air hops, `22` / `18` frame blaster cooldown, no ECC shield.
  * `T3–T5`: High jump, **1 base mid-air thruster hop**, `14` / `11` / `8` frame blaster cooldown, **1-charge ECC shield** (auto-bounces out of one `0V` pit or vaporizes one Firewall/ICE hit).
  * **`WORN` Condition (`deck_cond == 1`):** Reduces effective `deck_cpu` by `1` (clamped at `0`).
  * **`JUNK` Condition (`deck_cond == 2`):** Reduces effective `deck_cpu` by `2` (clamped at `0`), disables ECC shield, and adds a 1-in-8 stutter frame to blaster cooldown.
* **Protagonist Modifiers:**
  * Each point of `REF` adds `+16` subpixels (`+0.0625 px/tick`) to jump impulse and trims `1` frame off blaster cooldown.
  * *Carrier Stabilizer* (`0x01`) widens multi-cell `+5V` plateaus by +1 cell; *Arena Rig-Jockey* (`0x02`) grants **+1 extra mid-air thruster hop**.
  * *Context Difference:* `PRE_SCOUT` (`0`) vs. `LIVE_HACK` (`1`) differ only by the `heat_pct` waveform speed penalty (and `+1` Node DC in the parent roll).

---

### 7. Opposing Netrunner AI (`SEC LVL 3–10` — Milestone B)

* **`SEC LVL 1–2` (Unmanned Router):** No opposing netrunner. Pure square-wave jumping to `.BIN`.
* **`SEC LVL 3–10` (Active Corporate Sys-Op):** Runs a countdown timer (`240 frames` at `LVL 3` down to `100 frames` at `LVL 10`). When the timer fires, the Sys-Op executes one of three countermeasures `120–160 px` ahead of the player (inside the `208 px` pane width):
  1. **Erect Firewall Block (`38%`):** Places a destructible red firewall barrier on an upcoming `+5V` plateau. Player can jump over it, blast it with `Pulse Shot`, or smash through with an active ECC shield.
  2. **Collapse Carrier Voltage (`34%`):** Converts the leading `+5V` cell right after an existing 1-cell `0V` pit into `0V`—widening a single gap into a double trough (never creates an impossible >2-cell pit).
  3. **Dispatch ICE Hunter-Seeker Bot (`28%`):** Spawns a hovering red ICE construct that flies left along a sine wave toward the player (`2 HP` on `LVL 8+`, `1 HP` otherwise). Blasting it increments `ice_purged`.

---

### 8. Scoring & Return Contract (`BitJumperResult` Output Struct)

When the sprite reaches `.BIN`, wipes out, or the player jacks out early (`Esc`), `bit_jumper_update()` sets `done = 1` and outputs:

```c
typedef struct {
    uint8_t done;              // 1 when minigame ends
    uint8_t reached_bin;       // 1 if .BIN captured, 0 if wiped out / jacked out
    uint16_t pulses_crossed;   // Number of +5V high cells cleared
    uint16_t total_pulses;     // Total +5V high cells in waveform
    uint8_t ice_purged;        // Enemy ICE bots destroyed
    int8_t  wave_skill_bonus;  // -3 to +5 modifier fed into parent d20 roll
    uint8_t fail_reason;       // 0 = NONE, 1 = DROPPED_0V, 2 = HIT_WALL, 3 = HIT_ICE, 4 = JACKED_OUT
} BitJumperResult;
```

* **`wave_skill_bonus` Calculation (Applies to both wipeouts and early `JACKED_OUT`):**
  * Captured `.BIN`: **`+5`**
  * $\ge 75\%$ of `+5V` high cells crossed: **`+4`**
  * $\ge 50\%$ crossed: **`+2`**
  * $\ge 25\%$ crossed: **`+0`**
  * $< 25\%$ crossed: **`-3`**
  * *Bonus:* Purging `2+` ICE Hunter bots adds **`+1`** (capped at `+5` max).