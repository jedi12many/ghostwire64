# GHOSTWIRE // 64 — Worldbuilding, Story Campaign & Procedural Mission Bible
**Version:** 1.0 (Phase 2 Campaign & Procedural Engine Blueprint)  
**Target Architecture:** 100% Pure Integer C99 (`cc65`-Clean for Commodore 64 + REU / Ultimate64) & SDL2 PC Desktop Shell  
**Setting:** **New Cobalt City (2084)** — A rain-slicked Pacific Rim megacity carved up by four hyper-corporations, an underground CRT/magnetic-tape data economy, and burned-out netrunners operating out of **"The Dead Drop."**

---

## 1. The City: New Cobalt City (4 Distinct Districts)
Each district controls mission visual palettes (VIC-II border/background pairs), ambient Heat sensitivity, and baseline Security Levels (`SEC LVL 1–10`):

| District ID | District Name | C64 VIC-II Theme | Dominant Corp | Baseline `SEC LVL` | Ambient Flavor & Hazards |
| :--- | :--- | :--- | :--- | :---: | :--- |
| **`DIST_01`** | **The Rust Sprawl (Docklands)** | Dark Grey / Brown / Orange | **Kurogane Heavy** | `LVL 1–3` | Scrapyards, automated cargo cranes, leaky shipping-container server farms, street gangers. |
| **`DIST_02`** | **Neon Bazaar (Midtown)** | Blue / Cyan / Purple | **Aether-Synth** | `LVL 3–6` | Holographic noodle stalls, black-market cyber-clinics, corporate courier hubs, roving drones. |
| **`DIST_03`** | **Silicon Foundry (Industrial)** | Black / Light Green / Yellow | **Vanguard Bio-Arms** | `LVL 5–8` | Cleanroom weapons labs, automated assembly lines, EMP-shielded vaults, heavy patrol bots. |
| **`DIST_04`** | **The Spire (Arcology Core)** | Black / White / Light Red | **Omni-Bank Global** | `LVL 7–10` | Orbital-tether skyscrapers, orbital-laser defense grids, `Oni War-Mechs`, zero-tolerance Black ICE. |

---

## 2. The Four Megacorporations (Themed Enemy & Defense Rosters)
Every procedural or story mission targets one of the **4 Megacorporations**. The procedural generator pulls enemies, turrets, Sys-Op AI personality, and vault loot strictly from that corporation's themed pool so a raid on **Omni-Bank** feels totally different from a raid on **Vanguard Bio-Arms**:

### 2.1 **KUROGANE HEAVY INDUSTRIES** (`CORP_KUROGANE`)
* **Theme:** Brutalist industrial robotics, heavy armor, welding/thermal hazards, stubborn firewall architecture.
* **CEO / Antagonist:** **Director Kenji Sato** — Cybernetic industrialist obsessed with replacing human labor with autonomous heavy labor-mechs.
* **Themed Enemy Roster:** Industrial Welder-Drones, Riot Shield Enforcers, Armored Loader-Bots, `Oni War-Mechs` (`LVL 8+`).
* **Turret / Defense Bias:** Heavy Autocannon Turrets (High HP, High Armor), `FIREWALL_BLK.EXE` Sys-Op spam.
* **Signature Loot:** Mil-Spec Titan Armor plating, Thermal-Melter Frag schematics, Heavy Alloy Scrap (`¥` bonus).

### 2.2 **AETHER-SYNTH MEDIA & TELECOM** (`CORP_AETHER`)
* **Theme:** High-speed fiber optics, psychological warfare, neural optical dazzlers, fast-clock Sys-Op netrunners.
* **CEO / Antagonist:** **Seraphina Vance** — Media mogul controlling 80% of New Cobalt City's neural-feed broadcasts and public surveillance.
* **Themed Enemy Roster:** Optic-Infiltrator Agents, Sonic Riot Troopers, Recon Hunter-Drones, Ghost-Blade Assassins (`LVL 7+`).
* **Turret / Defense Bias:** Laser Strobe Turrets (inflicts `-2` Aim suppression), `CLOCK_SURGE.OVR` & `SIGNAL_INVERT.DAT` Sys-Op bias.
* **Signature Loot:** Collectible `.SID` Audio ROMs, `SIGINT_DISH` upgrades, Blackmail Paydata (`+20%` Street Cred).

### 2.3 **VANGUARD BIO-ARMS** (`CORP_VANGUARD`)
* **Theme:** Experimental cyber-soldiers, toxic/acid containment labs, smart-weaponry, biological Black ICE.
* **CEO / Antagonist:** **Dr. Aris Thorne** — Transhumanist geneticist building vat-grown cyber-mercenaries and neural-feedback viruses.
* **Themed Enemy Roster:** Vat-Grown Bio-Troopers (fast regeneration), Chem-Sprayer Guards, Cyber-Hound Packs, Apex Bio-Brutes (`LVL 8+`).
* **Turret / Defense Bias:** Dart/Toxin Turrets (ignores `1` Armor), `HUNTER_ICE.BIN` Sys-Op swarm bias.
* **Signature Loot:** Subdermal Mesh Armor, Med-Stims, Bio-Neural CPU Co-Processors.

### 2.4 **OMNI-BANK GLOBAL** (`CORP_OMNIBANK`)
* **Theme:** Cold algorithmic finance, vaults packed with encrypted Nuyen bearer-bonds, elite private security, ruthless Trace acceleration.
* **CEO / Antagonist:** **The Ledger (AI Proxy: "Marcus Vane")** — An opaque algorithmic boardroom that treats human lives as rounding errors.
* **Themed Enemy Roster:** Suit-and-Tie Exec Security, Vault Sergeants, Bipedal Sentry Walkers, Apex Guard Captains (`LVL 7+`).
* **Turret / Defense Bias:** Twin-Linked Gatling Turrets, `+25%` faster Trace escalation, `CARVE_MOAT.SYS` Sys-Op bias.
* **Signature Loot:** Bearer-Bond Vaults (`1.5x` Nuyen value!), High-Tier Cyberdecks, `AUTORUN.SH` heuristic keys.

---

## 3. Key NPCs: Fixers, Vendors & Contacts ("The Dead Drop")

### 3.1 Fixers (Contract Brokers)
1. **VEX (`FIXER_VEX`) — The Street Broker (Starter Fixer):**
   * *Personality:* Pragmatic, chain-smoking former tape-jockey operating out of a booth in **The Dead Drop**.
   * *Cut & Specialty:* `15%` standard Fixer cut. Offers balanced recon, sabotage, and smash-and-grab contracts (`SEC LVL 1–6`).
2. **MAMA ZERA (`FIXER_ZERA`) — The Shadow-Doc & Bio-Broker:**
   * *Personality:* Calm, maternal cyber-surgeon who hates **Vanguard Bio-Arms** with a quiet fury.
   * *Cut & Specialty:* `18%` cut, but gives **`25%` off Medivac/Trauma fees** and unlocks bio-extraction & clinic-raid contracts (`SEC LVL 3–8`).
3. **MR. ZERO (`FIXER_ZERO`) — The Ghost-Signal Anonymous Client:**
   * *Personality:* Speaks only through a scrambled VIC-II terminal avatar on `CHANNEL 00`. Suspected to be a rogue fragment of an old AI.
   * *Cut & Specialty:* `10%` cut (lowest in the city!), offers high-risk corporate mainframe heists (`SEC LVL 5–10`) with rare `.SID` chips and `T4–T5` hardware rewards.

### 3.2 Shadow-Market & Garage Contacts
* **SPARKY (`NPC_SPARKY`) — The Van Mechanic & Rig Welder:** Installs `SIGINT_DISH`, `TRUNK_MAINFRAME`, `FARADAY_HULL`, and `SALVAGE_LOOT_MULE` upgrades, and sells **Weapon Repair Kits (`¥350`)** to restore `JUNK -> FAIR -> MINT`.
* **PATCH (`NPC_PATCH`) — The Cartridge & Software Piracy Dealer:** Sells quick-hack suites (`OPTIC_GLITCH`, `SERVO_LOCK`), counter-daemons, `AUTORUN.SH v2/v3`, and custom **Cyberdeck `.SID` Soundtrack Chips**.
* **SLICK-RICK (`NPC_RICK`) — Recruitment Bartender:** Rotates the daily hire pool of Mercenaries (`LVL 1–5`) and three drivers, each showing one perk.

---

## 4. Complete Master Equipment & Software Catalog

### 4.1 Cyberdecks (`T1`–`T5`)
*(Condition `MINT / FAIR / JUNK` modifies `1d20` roll by `0 / -1 / -3` + `1-in-8` glitch on `JUNK`, without reducing base `RAM`, `CPU`, or `Thrust`.)*

| Tier | Cyberdeck Model | Base `RAM` | `CPU` | `PROG` | Thrust Cap | Daemon Slots | `MINT` Price |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **`T1`** | **Scrap-Deck 64** | `12 MU` | `+0` | `+1` | `60f` | `1` (`[D]`) | `¥800` |
| **`T2`** | **Street-MK2** | `16 MU` | `+1` | `+1` | `80f` | `2` (`[D,L]`) | `¥2,200` |
| **`T3`** | **Shadow-Bus 128** | `24 MU` | `+2` | `+2` | `100f` | `2` (`[D,L]`) | `¥5,500` |
| **`T4`** | **Black-Box Pro** | `32 MU` | `+3` | `+2` | `120f` | `3` (`[D,L,R]`) | `¥11,500` |
| **`T5`** | **Phantom-Core X** | `40 MU` | `+4` | `+3` | `140f` | `3` (`[D,L,R]`) | `¥22,000` |

### 4.2 Squad Weapons & Armor (`T1`–`T5`)
| Tier | Weapon Model | `DMG` | `PIERCE` | `MINT` Price | Armor Model | `ARMOR` | Special Trait | `MINT` Price |
| :---: | :--- | :---: | :---: | :---: | :--- | :---: | :--- | :---: |
| **`T1`** | **10mm Street Pistol** | `6` | `0` | `¥400` | **Kevlar Vest** | `1` | Lightweight | `¥400` |
| **`T2`** | **Viper Burst-SMG** | `8` | `0` | `¥1,200` | **Tactical Weave** | `2` | `+1` Dodge vs. Melee | `¥1,100` |
| **`T3`** | **Kurogane AR-47** | `10` | `1` | `¥2,800` | **Composite Plate** | `3` | Standard Merc Kit | `¥2,500` |
| **`T4`** | **Smart-Carbine MK4** | `11` | `2` | `¥6,000` | **Subdermal Mesh** | `4` | `-1` Critical Hit DMG | `¥5,500` |
| **`T5`** | **Rail-Lance Heavy** | `15` | `5` | `¥13,500` | **Mil-Spec Titan-Shell** | `5` | Immune to Suppression | `¥12,000` |

*(Pricing by Condition: `MINT = 100%`, `FAIR = 65%`, `JUNK = 35%`.)*

*(Every merc is hired with the `T1` pistol and vest, so the Shadow-Market sells weapons and armor from `T2`.)*

### 4.3 Tactical Squad Consumables & Hardware
* **EMP Pulse Grenade (`¥300`):** `12` EMP DMG (`1.5x` vs. Bots/Turrets) + Stuns robotic targets for `2` ticks.
* **Thermal-Melter Frag (`¥350`):** `10` AoE DMG + Permanently strips `-2 Armor` from targets in the room.
* **Portable RAM Battery (`¥250`):** Restores `+10 MU` volatile Cyberdeck RAM mid-mission.
* **Physical Breach-Tap Spike (`¥400`):** Unlocks the `50%` RAM quick-hack discount mid-mission on Air-Gapped runs.
* **Squad Jammer Beacon (`¥550`):** Suppresses enemy turrets/bots for `2` ticks on Room entry without spending RAM.
* **Breacher Auto-Splicer (`¥1,400` Reusable Gear):** Passive squad tool that strips `-2 Armor` off robotic enemies on hit.
* **Weapon/Deck Repair Kit (`¥350`):** Upgrades any item one condition step (`JUNK -> FAIR` or `FAIR -> MINT`).

### 4.4 Vehicles & Hacking Rigs
* **Chassis:** `T1 Rust-Bucket Sedan` (`1` Mod Slot, `¥0` Starter) -> `T2 Reinforced Cargo Van` (`2` Mod Slots, `¥3,500`) -> `T3 Stealth Command Van` (`3` Mod Slots, `¥9,000`) -> `T4 Armored APC` (`4` Mod Slots, `¥18,000`).
* **Mod Slots:** `SIGINT_DISH` (`+2` Scout Signal, `¥1,800`), `TRUNK_MAINFRAME` (`+6 MU` RAM & `-10%` Trace, `¥2,600`), `FARADAY_HULL` (`-25%` Trace & `+1` Scout Signal, `¥2,400`), `SALVAGE_LOOT_MULE` (`50%` physical vault recovery on hack fail, `¥2,200`).

---

## 5. The Main Story Campaign (5-Act Arc: *"THE GHOSTWIRE PROTOCOL"*)
Interleaved between randomized procedural contracts, unlocking each Story Mission once your **Street Cred** reaches the Act threshold:

### **ACT I (`SEC LVL 2` — Cred `10`): "DEAD MAN'S TAPE"**
* **Broker:** Vex (`DIST_01` — Kurogane Docklands Container Yard).
* **Plot:** A dead netrunner's magnetic data-cassette washes up in the Rust Sprawl. Vex hires your crew to raid a Kurogane customs warehouse to pull the decryption key before corporate sweepers burn the block.
* **Special Rule (`TIMED_SWEEP`):** You have **12 total combat ticks** across all 3 rooms before Kurogane orbital-crane reinforcements seal the yard (`+30%` Trace if exceeded).
* **Reward:** `¥3,500` + **`BLACK_ICE.SID`** audio chip + Unlocks `DIST_02`.

### **ACT II (`SEC LVL 4` — Cred `25`): "GLASS SIGNAL"**
* **Broker:** Mr. Zero (`DIST_02` — Aether-Synth Relay Tower).
* **Plot:** The decrypted tape reveals Aether-Synth is embedding subliminal compliance loops into citywide neural broadcasts. You must hijack their Midtown broadcast spire and inject a counter-frequency.
* **Special Rule (`LIVE_UPLINK_DEFENSE`):** In Room 3, your Protagonist must spend **2 consecutive ticks** jacked into the Broadcast Console (executing a `SEC LVL 4` Bit Jumper run) while your 3 squadmates hold off waves of Sonic Troopers!
* **Reward:** `¥7,500` + **`AUTORUN.SH v2.0`** + Unlocks `DIST_03`.

### **ACT III (`SEC LVL 6` — Cred `45`): "VAT-GROWN GHOSTS"**
* **Broker:** Mama Zera (`DIST_03` — Vanguard Bio-Arms Sub-Level 4).
* **Plot:** Vanguard Bio-Arms is kidnapping burned-out netrunners to harvest their neural tissue as living "wetware CPUs" for corporate Black ICE. Storm the lab and extract three captive runners alive.
* **Special Rule (`VIP_ESCORT`):** Rescued runners occupy **1 Squad Slot** during Room 3 extraction (`18 HP`, `0` Weapon)—if all VIPs survive, Mama Zera doubles the payout and grants permanent free trauma care!
* **Reward:** `¥14,000` + **`ZERO_COOL.SID`** + Free Medivac perk.

### **ACT IV (`SEC LVL 8` — Cred `70`): "LEDGER ZERO"**
* **Broker:** Mr. Zero (`DIST_04` — Omni-Bank Sub-Basement Vault).
* **Plot:** Every trail leads to Omni-Bank's algorithmic boardroom—"The Ledger"—which has been funding both Vanguard's wetware program and Aether-Synth's mind-control grid. Breach the sub-basement cold-storage vault to steal the master slush-fund keys.
* **Special Rule (`AIR_GAPPED_CORE`):** The inner vault is physically air-gapped (`Step 2` Pre-Scout only maps Rooms 1–2; Room 3 requires either a **Physical Breach-Tap Spike** or raw RAM muscle against a `Tier 4` `Oni War-Mech`!).
* **Reward:** `¥26,000` + **`GHOST_DUB.SID`** + `T4 Black-Box Pro` (Fair).

### **ACT V (`SEC LVL 10` — Cred `100`): "GHOSTWIRE // OVERRIDE"**
* **Broker:** All Fixers United (`DIST_04` — The Spire Orbital Tether).
* **Plot:** Omni-Bank initiates "Protocol Glass"—an automated citywide neural wipe to erase all witnesses. Ride the Spire freight elevator to the roof, defeat Director Sato's prototype **Apex War-Mech**, and upload the liberation worm into the orbital uplink.
* **Special Rule (`MULTI_PHASE_BOSS`):** Room 3 features a **2-Phase Boss** (`Apex War-Mech` + `Apex Black-ICE Architect` Sys-Op running a `SEC LVL 10` Bit Jumper duel mid-fight!).
* **Reward:** `¥50,000` + Campaign Victory + Unlocks **New Game+ (`CYBERPSYCHOSIS` Endless Mode)**.

---

## 6. Procedural Mission Generator Blueprint (`procgen.h` / `procgen.c`)
This is the exact deterministic integer generator you will build first in **Phase 2 / 3**. Using a 16-bit seed (`prng_seed`), it generates a `MissionDef` struct guaranteed to match both the **Target Corporation's theme** and the **Security Level (`SEC LVL 1–10`)**—so a `LVL 1` Kurogane warehouse *never* spawns a missile-armed `Oni War-Mech`!

### 6.1 Level-Gated Encounter & Room Matrix (`SEC LVL 1–10`)
*(Enforces strict tier caps on room count, enemy rank, turret presence, and rewards.)*

| `SEC LVL` | Room Count | Enemies / Room | Max Enemy Rank Allowed | Turret Chance / Room | Sys-Op AI (`Bit Jumper`) | Base `¥` Payout | Vault Bonus `¥` |
| :---: | :---: | :---: | :--- | :---: | :--- | :---: | :---: |
| **`LVL 1`** | `2` Rooms | `2` | **Rank 1 (Grunts / Basic Drones)** | `0%` (None) | Unmanned (`0` attacks) | `¥1,200` | `+¥400` |
| **`LVL 2`** | `2` Rooms | `2–3` | **Rank 1 (Grunts / Basic Drones)** | `25%` (Room 2 only) | Unmanned (`0` attacks) | `¥1,800` | `+¥600` |
| **`LVL 3`** | `3` Rooms | `2–3` | **Rank 2 (Enforcers / Patrol Bots)** | `35%` (Rooms 2–3) | Junior Sys-Op (`CARVE_MOAT`, `FIREWALL`) | `¥2,600` | `+¥900` |
| **`LVL 4`** | `3` Rooms | `3` | **Rank 2 (Enforcers / Patrol Bots)** | `50%` (Rooms 2–3) | Watchdog (`+ HUNTER_ICE`) | `¥3,600` | `+¥1,200` |
| **`LVL 5`** | `3` Rooms | `3–4` | **Rank 3 (Sergeants / Bipedal Walkers)** | `60%` (All Rooms) | Enforcer (`+ CLOCK_SURGE`) | `¥5,000` | `+¥1,800` |
| **`LVL 6`** | `3` Rooms | `3–4` | **Rank 3 (Sergeants / Bipedal Walkers)** | `70%` (All Rooms) | Interceptor (`4` attacks) | `¥6,800` | `+¥2,400` |
| **`LVL 7`** | `3` Rooms | `4` | **Rank 4 (Captains / Heavy Mechs)** | `80%` (All Rooms) | Hunter-Killer (`+ SIGNAL_INVERT`) | `¥9,000` | `+¥3,200` |
| **`LVL 8`** | `4` Rooms | `4` | **Rank 4 (Captains / Heavy Mechs)** | `85%` (All Rooms) | Ghost-Trace (`2 HP` ICE bots) | `¥12,000` | `+¥4,500` |
| **`LVL 9`** | `4` Rooms | `4` | **Rank 5 (Apex Bosses / Oni War-Mechs)** | `90%` (All Rooms) | Overlord AI (`2.3s` cast cycle) | `¥16,000` | `+¥6,000` |
| **`LVL 10`**| `4` Rooms | `4` | **Rank 5 (Apex Bosses / Oni War-Mechs)** | `100%` (All Rooms) | Apex Architect (`2.0s` cast cycle) | `¥22,000` | `+¥8,500` |

### 6.2 Corp-Themed Enemy Archetype Lookup Table (`16` Archetypes: `4 Corps × 4 Ranks`)
When generating a room for `(corp_id, sec_level)`, the generator picks enemies exclusively from `CORP_ENEMY_TABLE[corp_id][0 .. max_rank_for_level]`:

| Corp ID | Rank 1 (`LVL 1–2`) | Rank 2 (`LVL 3–4`) | Rank 3 (`LVL 5–6`) | Rank 4–5 (`LVL 7–10` Boss Tier) |
| :--- | :--- | :--- | :--- | :--- |
| **`KUROGANE`** | `Dock Guard` (`14 HP, 1 Arm`)<br>`Welder-Bot` (`12 HP, 2 Arm, Tech`) | `Riot Enforcer` (`20 HP, 3 Arm`)<br>`Loader-Mech` (`22 HP, 3 Arm, Tech`) | `Foundry Heavy` (`28 HP, 4 Arm`)<br>`Siege Drone` (`26 HP, 4 Arm, Tech`) | **`Oni War-Mech`** (`44 HP, 7 Arm, Tech`) |
| **`AETHER`** | `Mall Sentry` (`13 HP, 1 Arm`)<br>`Cam-Drone` (`10 HP, 1 Arm, Tech`) | `Optic Agent` (`18 HP, 2 Arm`)<br>`Pulse-Bot` (`18 HP, 2 Arm, Tech`) | `Sonic Trooper` (`25 HP, 3 Arm`)<br>`Strobe-Walker` (`24 HP, 3 Arm, Tech`) | **`Ghost-Blade Assassin`** (`36 HP, 5 Arm`) |
| **`VANGUARD`** | `Lab Security` (`14 HP, 1 Arm`)<br>`Chem-Bot` (`12 HP, 1 Arm, Tech`) | `Bio-Trooper` (`20 HP, 2 Arm`)<br>`Cyber-Hound` (`17 HP, 2 Arm, Tech`) | `Toxin Guard` (`26 HP, 3 Arm`)<br>`Vat-Brute` (`32 HP, 3 Arm`) | **`Apex Bio-Juggernaut`** (`46 HP, 5 Arm`) |
| **`OMNIBANK`** | `Lobby Guard` (`14 HP, 1 Arm`)<br>`Teller-Drone` (`11 HP, 2 Arm, Tech`) | `Vault Officer` (`19 HP, 3 Arm`)<br>`Sec-Walker` (`21 HP, 3 Arm, Tech`) | `Vault Sergeant` (`27 HP, 4 Arm`)<br>`Bipedal Sentry` (`28 HP, 5 Arm, Tech`) | **`Apex Guard Captain`** (`38 HP, 6 Arm`) |

### 6.3 Procedural Loot & Objective Table
Each generated contract rolls **1 Primary Objective** (`DATA_SIPHON`, `SERVER_SABOTAGE`, `HOSTAGE_EXTRACT`, or `ASSET_HEIST`) and **1 Vault Loot Drop** in the final room (`[CPU]` Vault Rack):
* **`60%` Nuyen Paydata Cache:** Awards the tier's `Vault Bonus ¥` (`1.5x` if target is `OMNIBANK`).
* **`25%` Salvaged Hardware Drop:** Drops a random Weapon, Armor, or Cyberdeck of `tier = clamp((sec_level + 1) / 2, 1, 5)` with condition rolled as `60% FAIR`, `30% JUNK`, `10% MINT` (giving players exciting free gear they can use right away or repair with Sparky!).
* **`15%` Rare Software / `.SID` ROM:** Drops a collectible `.SID` soundtrack chip (`BLACK_ICE`, `ZERO_COOL`, `GHOST_DUB`) or an upgraded quick-hack / counter-daemon ROM!

### 6.4 Compact C99 Data Structures (`procgen.h` — `cc65`-Ready)

```c
#ifndef PROCGEN_H
#define PROCGEN_H

#include <stdint.h>

enum CorpId {
    CORP_KUROGANE = 0,
    CORP_AETHER   = 1,
    CORP_VANGUARD = 2,
    CORP_OMNIBANK = 3,
    CORP_COUNT    = 4
};

enum ObjectiveType {
    OBJ_DATA_SIPHON    = 0,
    OBJ_SERVER_SABOTAGE = 1,
    OBJ_ASSET_HEIST    = 2,
    OBJ_VIP_EXTRACT    = 3
};

typedef struct {
    uint8_t archetype_id; /* Index into CORP_ENEMY_TABLE */
    uint8_t hp;
    uint8_t max_hp;
    uint8_t armor;
    uint8_t atk_bonus;
    uint8_t dmg;
    uint8_t is_tech;      /* 1 = Vulnerable to EMP & SERVO_LOCK; 0 = Human (OPTIC_GLITCH) */
} EnemyUnit;

typedef struct {
    uint8_t   enemy_count;
    EnemyUnit enemies[4];
    uint8_t   has_turret;
    uint8_t   turret_hp;
    uint8_t   has_vault_cpu; /* 1 in final room */
} MissionRoom;

typedef struct {
    uint16_t    seed;
    uint8_t     is_story_mission; /* 0 = Procedural, 1..5 = Story Act I..V */
    uint8_t     corp_id;          /* CorpId (0..3) */
    uint8_t     district_id;      /* 0..3 */
    uint8_t     sec_level;        /* 1..10 */
    uint8_t     objective_type;   /* ObjectiveType */
    uint8_t     room_count;       /* 2..4 */
    MissionRoom rooms[4];
    uint16_t    base_pay;
    uint16_t    vault_bonus;
    uint8_t     loot_drop_type;   /* 0 = Extra Nuyen, 1 = Fair/Junk Gear, 2 = .SID / Software ROM */
    uint8_t     loot_item_id;
} MissionDef;

/* Deterministic pure-integer mission generator */
void procgen_generate_mission(MissionDef *out_mission, uint8_t corp_id, uint8_t sec_level, uint16_t seed);

#endif /* PROCGEN_H */
```

---

## 7. Recommended Build Order for Phase 2
1. **Step 1 (`procgen.h` / `procgen.c`):** Implement `procgen_generate_mission()` and test printing 10 sample contracts across `LVL 1` through `LVL 10` to verify corp themes, enemy rank caps, and payout curves.
2. **Step 2 (`campaign.h` / `campaign.c`):** Build the persistent `PlayerCompany`, `Runner` roster, `Cyberdeck`, and `Vehicle` structs with binary save/load.
3. **Step 3 ("The Dead Drop" Hub UI):** Wire the 40-column Fixer Contract Board, Shadow-Market (`MINT/FAIR/JUNK`), Sparky's Garage, and Patch's `.SID` & Daemon shop.
4. **Step 4 (`mission.c` + `bit_jumper`):** Connect the procedural `MissionDef` straight into our turn-based combat engine and Milestone C `Bit Jumper` module!