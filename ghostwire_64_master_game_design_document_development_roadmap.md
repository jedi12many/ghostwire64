# GHOSTWIRE // 64 — Master Game Design Document & Development Roadmap
**Version:** 3.1 (Master Architecture + Worldbuilding & ProcGen Sync)  
**Target Architecture:** 100% Pure Integer C99 Core (`cc65`-Clean for Commodore 64 + REU / Ultimate64) + SDL2 PC Desktop Shell  
**Visual & Audio Identity:** Authentic C64 VIC-II 16-Color Palette (`40x25` Character Matrix + `8` Hardware Sprites) & 3-Voice `6581/8580` SID Synth (`$D400–$D418`)  
**Companion Blueprints:**
* `ghostwire_64_world_and_procgen_bible.md` — New Cobalt City districts, 4 Megacorporations, Fixers/NPCs, Master `T1–T5` Catalog, 5-Act Story Campaign, and `procgen.h` (`SEC LVL 1–10`) generator.
* `bit_jumper_milestone_c_sid_spec.md` — Standalone `bit_jumper` engine, C64 PAL SID frequency tables, and 3-voice `.SID` soundtrack sequencer.

---

## 1. High-Concept & Core Game Loop
**GHOSTWIRE // 64** is a tactical cyberpunk squad management and netrunning RPG set in **New Cobalt City (2084)**, built around the snappy pacing of classic Commodore 64 strategy/action hybrids (*Shadowrun*, *Syndicate*, *Neuromancer*).

### The 5-Step Contract Loop
1. **Step 1 — "The Dead Drop" Hub & Approach:**
   * Hire runners & a Wheelman from **Slick-Rick**, buy/upgrade `MINT / FAIR / JUNK` gear at the Shadow-Market, repair damaged gear at **Sparky's Garage**, slot Cyberdeck daemons & `.SID` tracks with **Patch**, and accept procedural or 5-Act Story contracts from **Vex (`15%`)**, **Mama Zera (`18%`, `-25%` Medivac)**, or **Mr. Zero (`10%`)**.
   * **Active Wheelman & Van Relay:** Your getaway vehicle parks curbside as an RF command post—applying Driver Perks (and whatever flaws have shown) and Van Hacking Rigs (`SIGINT_DISH`, `TRUNK_MAINFRAME`, `FARADAY_HULL`).
2. **Step 2 — Curbside Pre-Mission Scout (`Bit Jumper` or `AUTORUN.SH`):**
   * Jack into the target's outer subnet before breaching the building.
   * **Success:** Maps room layouts, unlocks security doors, and caches a **`50%` RAM cost discount** for live quick-hacks.
   * **`Nat 20` Critical Root:** Full floor takeover + **`+25%` bonus Nuyen paydata** siphoned immediately.
   * **`Nat 1` Black ICE Feedback:** Triggers `+25%` Trace & high-alert guards (unless intercepted once by Wheelman `NO_ENTANGLEMENTS.SYS`).
3. **Step 3 & 4 — Room-by-Room Tactical Breach & Live Quick-Hacks:**
   * Fast, deterministic turn-based squad combat across **2 to 4 security rooms** (`1d20 + Stat vs. Defense DC`), populated from the target corporation's themed enemy roster (**Kurogane Heavy**, **Aether-Synth**, **Vanguard Bio-Arms**, or **Omni-Bank Global**).
   * **Live Cyberdeck Quick-Hacks (`RAM` Pool):**
     * `IFF_FLIP.EXE` (`12 MU` / `6 MU` mapped): Rewires automated ceiling turrets to fire on corporate guards.
     * `OPTIC_GLITCH.SYS` (`8 MU` / `4 MU` mapped): Flash-blinds human guards (`0` Dodge, `-4` Aim) for 2 ticks.
     * `SERVO_LOCK.BIN` (`10 MU` / `5 MU` mapped): Freezes robotic sentries & `Oni War-Mechs` (`0` Dodge, `+2` Hit bonus) for 2 ticks.
   * **Tactical Consumables & Anti-Tech Hardware:** `EMP Pulse Grenades`, `Thermal-Melter Frag Grenades`, `Portable RAM Batteries (+10 MU)`, `Physical Breach-Tap Spikes` (mid-run subnet tap for air-gapped entries), and `Squad Jammer Beacons` + `Breacher Auto-Splicers` (`-2` Robot Armor) for low-hacking muscle builds.
   * **Running the Crew:** By default the squad fights on its own. `[O]` hands it to the player, turn by turn: each merc gets one move (`2` cells) and one action (`SHOOT` a target cycled from those in sight, `THROW` a frag or EMP with a lit `3x3` blast that also hurts your own, `KEEP DOWN`, or `LET THEM DECIDE`), then the defenders go. Some cover goes off when hit: cars, fuel drums and batteries explode (`3x3`), fuse boxes freeze machines and turrets, coolant blinds; one can set off another, and defenders use them too. Next: balance.
4. **Step 5 — Extraction, Payroll & After-Action:**
   * Extract to the van, resolve the Fixer's offer (one price; no cut is named), **Squad Payroll** (capped at `75%` max revenue share so veteran squads stay profitable; `Salvage Loot-Mule` drone recovers `50%` vault paydata for non-hacker squads), `[CPU]` Vault loot drops (Nuyen, salvaged `FAIR/JUNK` hardware, or rare `.SID` / daemon ROMs), Medivac/Trauma fees, and XP progression.

---

## 2. World, Story Campaign & Procedural Generation (`procgen.h`)
*(Full tables and C99 structs in `ghostwire_64_world_and_procgen_bible.md`)*
* **4 Districts (`DIST_01`–`DIST_04`) & 4 Megacorporations:**
  * **Kurogane Heavy (`DIST_01` Rust Sprawl, `LVL 1–3`):** Heavy industrial armor, `Welder-Bots`, `Oni War-Mechs` (`LVL 8+`), `FIREWALL_BLK` Sys-Op bias.
  * **Aether-Synth (`DIST_02` Neon Bazaar, `LVL 3–6`):** Optical/sonic agents, `Ghost-Blade Assassins`, `CLOCK_SURGE` & `SIGNAL_INVERT` Sys-Op bias, collectible `.SID` ROMs.
  * **Vanguard Bio-Arms (`DIST_03` Silicon Foundry, `LVL 5–8`):** Bio-troopers, `Cyber-Hounds`, `Apex Bio-Juggernauts`, `HUNTER_ICE` swarm bias.
  * **Omni-Bank Global (`DIST_04` The Spire, `LVL 7–10`):** Exec security, `Bipedal Sentries`, `Apex Guard Captains`, `+25%` Trace acceleration, `1.5x` bearer-bond vault payouts.
* **5-Act Main Story Campaign (*"THE GHOSTWIRE PROTOCOL"*):**
  * Unlocks at Street Cred `10 / 25 / 45 / 70 / 100`, introducing bespoke mission rules (`TIMED_SWEEP`, `LIVE_UPLINK_DEFENSE`, `VIP_ESCORT`, `AIR_GAPPED_CORE`, and `MULTI_PHASE_BOSS`) culminating in the Spire Orbital Tether assault (`SEC LVL 10`).
* **Level-Gated Procedural Mission Engine (`procgen.h`):**
  * Deterministic seed-driven generator scaling `2` rooms (`LVL 1–2`) -> `3` rooms (`LVL 3–7`) -> `4` rooms (`LVL 8–10`) while strictly gating enemy archetypes (`Rank 1` through `Rank 5`) so low-level sites never spawn endgame war-mechs.

---

## 3. Difficulty Tiers (`EASY` / `NORMAL` / `HARD` / `CYBERPSYCHOSIS`)
Calibrated via Monte Carlo simulation (`ghostwire_64_sim_harness.html`) to maintain a `75%–85%` on-level win rate on `NORMAL` while scaling cleanly into endgame challenge modes:

| Difficulty Mode | Enemy HP | Enemy Armor | Enemy Atk | Hack/Def DC | Contract Pay | Medivac Fee | Design Intent |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **`EASY`** | `0.80x` | `-1` | `-1` | `-2` | `1.20x` | `0.75x` | Story / casual management focus (`~92%` win rate). |
| **`NORMAL`** | `1.00x` | `0` | `0` | `0` | `1.00x` | `1.00x` | Baseline balanced tactical curve (`~78%–85%` on-level). |
| **`HARD`** | `1.25x` | `+1` | `+1` | `+1` | `1.25x` | `1.25x` | Requires Step 2 scouting, quick-hacks & ordinances (`~65%` T3 / `~80%` T4). |
| **`CYBERPSYCHOSIS`** | `1.50x` | `+2` | `+2` | `+2` | `1.50x` | `1.50x` | Max-Tac / NG+ gauntlet; demands `T5` Mil-Spec & Ace synergy (`~75%+` T5). |

---

## 4. Unified Equipment, Condition & Economy Rules

### 4.1 Unified `MINT / FAIR / JUNK` Condition System (All Gear)
Condition applies uniformly across **Cyberdecks, Weapons, and Armor** without reducing base hardware stats (`RAM`, `CPU`, `Thrust Capacitor`, `Weapon DMG`, or `Armor`). Instead, fair/junk gear introduces `d20` roll noise and hardware glitch/jam risk (and can be restored one step at **Sparky's Garage** using a `¥350` **Repair Kit**):
* **`MINT` (`100%` Market Price):** `0` roll modifier, `0%` glitch/jam risk.
* **`FAIR` (`~65%` Market Price):** **`-1`** to `1d20` checks, `0%` glitch/jam risk.
* **`JUNK` (`~35%` Market Price):** **`-3`** to `1d20` checks + **`1-in-8` (`12.5%`) hardware glitch/jam chance** (jams a weapon attack for 1 tick, or shorts a cyberdeck during a hack for `+8%` Trace noise / `40`-frame daemon stall).

### 4.2 Gear Tiers (`T1`–`T5`) & Anti-Armor Scaling
* **Cyberdecks (`T1`–`T5`):** `T1 Scrap-Deck` (`12 MU / +0 CPU / 60f Thrust`), `T2 Street-MK2` (`16 MU / +1 CPU / 80f Thrust`), `T3 Shadow-Bus` (`24 MU / +2 CPU / 100f Thrust`), `T4 Black-Box` (`32 MU / +3 CPU / 120f Thrust`), `T5 Phantom-X` (`40 MU / +4 CPU / 140f Thrust`).
* **Weapons & Armor (`T1`–`T5`):** Scales from `T1 Kevlar/Pistol` (`6 DMG / 1 Armor`) up to **`T5 Mil-Spec Titan-Shell & Rail-Lance`** (`15 DMG / 5 Armor Piercing / 5 Armor`), engineered to crack `LVL 7–9` `Oni War-Mechs` (`44 HP / 7 Armor`).

### 4.3 Squad Payroll & Composition Meta
* **Max Squad Payroll Cap (`75%`):** Prevents 4x `LVL 5` Legends (`22%` each) from consuming `88%` of base contract pay.
* **Viable Roster Archetypes:**
  * *Skeleton Crew (`Ace Hacker + 3x Rookies = 24%` cut):* High-profit Nuyen farming on `M1–M3` (`LVL 1–5`).
  * *Hybrid Mentor Squad (`2x Vets + 2x Rookies = 44%` cut):* Optimal mid-to-late game profit/survivability balance.
  * *All-Legend Strike Team (`4x LVL 5 Vets = 75%` capped cut):* Built for `HARD` / `CYBERPSYCHOSIS` high-tier contracts.

### 4.4 Merc Cyberware
Every merc gets random cyberware of their own as they level: one piece at `LVL 2`, a second at `LVL 4`. It is not gear: the netrunner cannot buy, choose, swap or remove it, and it stays with the merc for the whole campaign.
* **Target Eyes:** `+2` to hit.
* **Reflex Wire:** `1-in-5` turns, fires twice.
* **Kill Chip:** Critical hits on `17–20`.
* **Skin Plate:** Soaks `1` more from every hit.
* **Second Heart:** The first knockout of a job leaves them up at `25%` HP.
* **Arm Blades:** `9` DMG, ignoring armor, to anyone who attacks them hand to hand.
* **Nano Blood:** Full HP between rooms.
* **Relay Port:** `+3 MU` for the netrunner's deck.

---

## 5. The Driver & Vehicle Hacking Rigs
Your getaway vehicle acts as an active **Electronic Warfare & RF Relay Command Post** during Steps 2 and 4, while gating roof/trunk mod slots. It carries only the netrunner and driver; the squad (up to `4`) makes its own way to the site:
* **Vehicle Chassis Progression (`T1`–`T4`):**
  * `T1 Rust-Bucket Sedan` (`1` Mod Slot, `¥0` Starter) -> `T2 Reinforced Cargo Van` (`2` Mod Slots, `¥3,500`) -> `T3 Stealth Command Van` (`3` Mod Slots, `¥9,000`) -> `T4 Armored APC` (`4` Mod Slots, `¥18,000`).
* **The Driver:** A recruit who levels `1–5` like the crew and takes a cut of each job. The driver only ever helps: no flaw may make a mission harder than having no driver. One perk shows at hire, flaws show at `LVL 2` and `4`, further perks arrive at `LVL 3` and `5`. Hiring another lets the old one go for good.
* **Driver Perks:**
  * **`CLOSE_SPOT.PRK` (Best Parking):** `+2` backdoor roll, `+4 MU` remote RAM.
  * **`DRIVE_CASUAL.EXE` (Drives Casual):** `+1` backdoor roll, `-25%` Trace.
  * **`NO_ENTANGLEMENTS.SYS` (Spoofs Plates):** `+1` backdoor roll, `+2 MU`, `-15%` Trace, cancels one `Nat 1` per job, `-1` to enemy turret/bot targeting.
  * **Hot Extract:** A pulled-out job still pays a quarter.
  * **Chop-Shop Kin:** A quarter off vans and mods.
* **Driver Flaws (they eat into the help or the payout):**
  * *Skims a Cut:* `+5%` of the pay.
  * *Pads Expenses:* `¥150` a job.
  * *Nods Off:* the driver's backdoor bonus is gone.
  * *Lead Foot:* the driver's Trace cover is gone.
* **Vehicle Hacking Upgrades:**
  * `SIGINT_DISH` (`+2` Step 2 Scout Signal), `TRUNK_MAINFRAME` (`+6 MU` remote RAM & `-10%` Trace), `FARADAY_HULL` (`-25%` Trace & `+1` Scout Signal), and `SALVAGE_LOOT_MULE` (`50%` physical vault paydata recovery for non-hacker squads).

---

## 6. Bit Jumper Hacking Engine & Custom Cyberdeck `.SID` Audio
*(Detailed implementation spec in `bit_jumper_milestone_c_sid_spec.md`)*
* **C64 Port 2 Joystick + PC Controls:**
  * **Auto-Run Forward** across a `26x19` square-wave oscilloscope grid (`+5V` HIGH plateaus, `0V` LOW troughs, `.BIN` target cartridge at `< 35s` per run).
  * **`UP` (Tap Jump / Hold Jet-Thrust):** Rechargeable Cyberdeck Thrust Capacitor (`thrust_fuel`) lets the player hover up to the top of the screen to cross wide `0V` moats.
  * **`FIRE` Button:** Fires equipped Attack Program (`PULSE_SHOT` / `PIERCE_BEAM` / `ARC_WAVE`) to destroy Firewall Blocks and ICE Hunter-Seeker bots.
  * **`DOWN / LEFT / RIGHT` (3 Slotted Counter-Daemons):**
    * `DOWN`: `GROUND_SLAM.EXE` (fast-drop dodge + shatters Firewall Blocks ahead).
    * `LEFT`: `CLOCK_SLIP.DAT` (underclocks bus scroll speed by `-40%` for `2.5s`).
    * `RIGHT`: `PHASE_DASH.SYS` (forward `32 px` blink surge with brief invulnerability).
* **5-Attack Opposing Sys-Op AI (`SEC LVL 3–10`):** `CARVE_MOAT.SYS`, `FIREWALL_BLK.EXE`, `HUNTER_ICE.BIN`, `CLOCK_SURGE.OVR` (`+45%` speed spike), and `SIGNAL_INVERT.DAT` (`1.0s` warning strobe -> flips `+5V`/`0V` polarity).
* **Accessibility & Management Options:**
  * **`SAFE_TRACE.SYS v1.0`:** Starter daemon that floors failed Bit Jumper penalties at `-1` and caps wipeout Trace spikes at `+8%`.
  * **`[A] AUTORUN.SH` (`v1.0`–`v3.0`):** Macro bypass allowing management-focused players to auto-resolve hacks (`+1 / +2 / +3` wave bonus with `+8% / +5% / +2%` extra Trace).
* **Customizable Cyberdeck `.SID` Soundtracks (`sid_audio.c`):**
  * 4 collectible 3-voice `.SID` ROM chips (`NEON_DRIFT.SID`, `BLACK_ICE.SID`, `ZERO_COOL.SID`, `GHOST_DUB.SID`, plus `SFX_ONLY`) using 34-byte 16-step pattern tables that dynamically speed up during `CLOCK_SURGE` and slow down during `CLOCK_SLIP`.

---

## 7. Code & Feature Development Roadmap

### Phase 1: Standalone `bit_jumper` Engine *(Completing Milestone C)*
* **[DONE] Milestone 1A:** Pure integer C99 `26x19` square-wave generator, auto-run physics, `.BIN` goal, and SDL2 PC shell.
* **[DONE] Milestone 1B:** `UP` Jet-Thrust Capacitor, `FIRE` Attack Program, `DOWN/LEFT/RIGHT` Counter-Daemons, and 5-Attack Sys-Op AI.
* **[IN PROGRESS] Milestone 1C:** 3-voice `.SID` soundtrack engine (`sid_audio.c`), unified `MINT/FAIR/JUNK` `d20` + `1-in-8` glitch rules, `SAFE_TRACE.SYS`, `[A] AUTORUN.SH`, and `BitJumperResult` tabletop resolution.

### Phase 2: Procedural Mission Generator, Campaign State & "The Dead Drop" Hub (`core/` + `pc_shell/`)
* **Milestone 2A — Procedural Mission Generator (`procgen.h` / `procgen.c`):**
  * Build `procgen_generate_mission()` using the `SEC LVL 1–10` matrix and 4-Corp enemy/loot tables from `ghostwire_64_world_and_procgen_bible.md`. Verify deterministic generation across all 4 districts and security tiers.
* **Milestone 2B — Campaign Data Model & Binary Save System (`campaign.h` / `campaign.c`):**
  * Define pure C99 structs for `PlayerCompany` (Nuyen, Street Cred, Heat/Trace, Difficulty Tier, Story Act progress), `Runner` roster (Stats, XP/Level `1–5`, Payroll %, Equipped Weapon/Armor + Condition), `Cyberdeck` (Tier `1–5`, Condition, Slotted Daemons, Installed `.SID` track), and `Vehicle` (Chassis Tier `T1–T4`, Wheelman Perk/Mishap state, Roof/Trunk Mods).
  * Implement binary deterministic save/load (`savegame.dat` on PC / C64 disk/REU snapshot).
* **Milestone 2C — "The Dead Drop" Hub & Shadow-Market UI:**
  * Build the 40-column VIC-II styled Hub screen: Fixer Contract Board (**Vex**, **Mama Zera**, **Mr. Zero** + Story Acts I–V), Shadow-Market (`MINT/FAIR/JUNK` gear & ordinances), **Sparky's Garage** (Van mods & Repair Kits), **Patch's Software Stall** (`.SID` chips & daemons), and **Slick-Rick's** mercenary/wheelman hiring board.

### Phase 3: Tactical Mission Engine & `Bit Jumper` Integration
* **Milestone 3A — Room-by-Room Combat, Story Rules & Live Quick-Hack Engine (`mission.h` / `mission.c`):**
  * Implement the 5-Step Contract Loop, Wheelman curbside perk/mishap check, Step 2 `Bit Jumper` invocation (`BitJumperConfig` -> `BitJumperResult`), turn-based room combat (`1d20` attack/defense, Cover/Flanking, Armor piercing, `IFF_FLIP`, `OPTIC_GLITCH`, `SERVO_LOCK`, Tactical Ordinances), and the 5 Story Act special rules (`TIMED_SWEEP`, `LIVE_UPLINK_DEFENSE`, `VIP_ESCORT`, `AIR_GAPPED_CORE`, `MULTI_PHASE_BOSS`).
* **Milestone 3B — After-Action Ledger, Loot Drops & Campaign Progression:**
  * Wire contract payouts, `75%` payroll cap math, `Salvage Loot-Mule` vault recovery, `[CPU]` Vault loot drops (Nuyen, `FAIR/JUNK` hardware, `.SID` ROMs), XP leveling, and Heat/Trace decay between runs.

### Phase 4: Polish, Balance Verification & C64 Native Hardware Build (`cc65`)
* **Milestone 4A — PC Shell Polish & Full Campaign Playtest:**
  * Add CRT scanline/border shader options, full keyboard + gamepad navigation, and run end-to-end campaign playthroughs across `NORMAL`, `HARD`, and `CYBERPSYCHOSIS`.
* **Milestone 4B — Commodore 64 (`cc65`) Hardware Target (`c64_shell/`):**
  * Compile `core/` (`bit_jumper`, `sid_audio`, `procgen`, `campaign`, `mission`) directly with `cc65` (`-t c64`), binding VIC-II screen RAM (`$0400`), color RAM (`$D800`), hardware sprites (`$D000`), SID registers (`$D400`), and Port 2 Joystick (`$DC00`) for native `.D64` / `.CRT` execution on VICE and Ultimate64 hardware.