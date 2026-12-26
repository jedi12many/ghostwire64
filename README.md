# GHOSTWIRE // 64

A cyberpunk squad-management and netrunning RPG for the Commodore 64, prototyped
on the PC and built for both (see [On the Commodore 64](#on-the-commodore-64)).
You are the netrunner: you ride out each job in a remote vehicle and
hack the building while your hired squad fights through it.

| Folder | Contents |
| :--- | :--- |
| `bit_jumper/` | The hacking minigame, playable (Phase 1). See its README. |
| `core/` | `procgen` (contracts), `campaign` (crew, rig, van, saves), `hub` (contracts, shops, hiring), `story`, `mission` (the job itself), `field` (the ground it is fought on) and `story_maps`. Portable C99. |
| `pc_shell/` | The HUD frame and icons (`hud`), the Dead Drop screens, the mission screen and the save file. |
| `c64_shell/` | The same game on a Commodore 64: screens, input, disk and cartridge, built with cc65 around `core/`. |
| `tests/`, `tools/` | Tests and a sample-contract printer. |

## The Dead Drop

The hub: ring a fixer for a job, shop, fit out the van, patch the deck and hire a
crew.
It uses the Raylib copy in `bit_jumper/third_party/` (see that README).

```powershell
make run
```

The hub sits in the same frame as a job: the list in the middle with an icon on
each row, your deck, crew and driver down the right, the log underneath.

| At the Dead Drop | Keys | Mouse |
| :--- | :--- | :--- |
| Move and pick | Arrows (or W, A, S, D), Enter | Click a row |
| Change a setting on a row | Left, Right | |
| Back | Esc | Click **< BACK** |
| Job, Shop, Crew, Phone | J, M, C, P | Click the tabs |
| You, a merc, the driver | 0 to 5 | Click the squad list |

Each tab has its own things, and no page repeats another's:

| Tab | What is on it |
| :--- | :--- |
| **[J] Job** | The job you hold: the backdoor, the intel, roll out, drop it |
| **[M] Shop** | Shadow-Market, Sparky's Garage, Patch's Stall |
| **[C] Crew** | You, the crew, the deck, the driver, and Slick-Rick's to hire |
| **[P] Phone** | The fixers, the mercs and drivers you know, wait a day, quit |

The phone is where the game starts you and brings you back after a job.

**Fixers** offer work when you ring them, up to three jobs each a day. Vex has
the easy ones, Mama Zera the middle and Mr. Zero the hardest; which are on offer
depends on the districts you have opened, and Mr. Zero is not on the phone until
the second. A story job is starred, on the fixer who brokers it.

An open slot in the squad list takes you to Slick-Rick's. You can run four mercs
from the start: they make their own way to the job, and the van is only yours
and the driver's. Tab and Shift+Tab go
round the four tabs, here and on a job. Options and the netrunner creation
screen come before there is a game, so they have no frame. The game saves itself
to `savegame.dat` after every change.

### Faces

Every merc and driver has a face of their own, and a merc is dressed for their
trade. The netrunner's follows the handle. They show where one person is the
subject: a merc's, the driver's and your own page (0 opens yours, with the deck
loadout and deck swap), the dossier on a job, the highlighted name in the bar,
phone and crew lists, and a **Level up** page in the ledger. The squad list and
the mission cam keep their icons and dots. The parts are in
`pc_shell/portrait.c`.

## The window and a pad

**Options** on the title screen sets the look of the window: scanlines (off,
light or heavy), a curved CRT tube, a Commodore border that flashes with alarms,
and the size, 2x to 4x (F2 also steps it).

Everything can be done from a gamepad:

| Pad | Does |
| :--- | :--- |
| Cross or left stick | Move, change a setting, pick a target |
| A, B | Pick, back (on a job, B also pauses) |
| LB, RB | Previous and next tab, or ledger page |
| Y, Start | On a job: look at your target, pause |
| LT, RT | On a job: slower, faster |
| X | At the deck: `AUTORUN.SH` |

A pad has no letters, so Left and Right on **Handle** pick a ready-made one.

### Title screen

Both screens in `ghostwire_64_pc_c64_title_screens.html` are drawn natively at
320x200: the PC shell one by default, the C64 one if you pick it under Options.
On either, 1, 2, 3 (or F1, F3, F5) pick New, Load and Options; W, S and Space
also work. Options sets the difficulty a new game starts with, the title tune,
scanlines and which title screen to show, and holds Quit. They are kept in
`savegame.dat.cfg`. Run the program with `--mute` for no sound.

The theme, `COBALT_WALK.SID`, plays there and around the Dead Drop. It follows
`cobalt_city_walk_sid_main_title_hub_theme_specification.md`: eight bars at 104
BPM through the SID filter, with the beat dropping out in bars 3-4 and again in
bar 8. The PC filter is an approximation, not a particular chip.

Some of the design's longer lines are shortened or split to fit 40 columns.

To try the later parts of the game quickly, use the debug build. F5 wins the job
you hold, F6 adds nuyen, F7 adds Street Cred. It writes to the same save file.

```powershell
make debug
```

## A job

Taking a contract opens **Mission Prep**. While you hold one, [J] takes you back
to it.

1. **Plant the backdoor.** A run of Backdoor Dash, or `AUTORUN.SH` does it for
   you. You get one go, and there is no rolling out without it.
2. **Read the intel, then kit up.** The report shows what the dash got you, who
   to bring and, further in, what to pack. Hire and equip under [C] and shop
   under [M], then come back with [J] and pick **Roll out**.
 The crew fights on its own, one turn at a time, moving from
   cover to cover. Each room opens paused. Pick a target and upload a
   quick-hack to it, then run the clock.
4. **Debrief.** The after-action ledger: the money, the spoils and the crew.

Every merc has a trade, which goes with the name; the bar never offers two of
the same on one day. Their kit is sold at the Shadow-Market, is used by whoever
has the trade, and is gone after the job.

| Trade | What they do | Kit |
| :--- | :--- | :--- |
| Breacher | +3 damage to turrets, +1 armor pierce | `AP ROUNDS`: +3 more of each |
| Techie | +3 damage to machines | `SHOCK ROUNDS`: their hits drop a machine for a turn, bosses excepted |
| Heavy | A hit on a guard spills 3 onto a second | `FRAG PACK`: two frags of their own |
| Medic | Runs to one downed merc and gets them back up, at half | `TRAUMA KIT`: a second time |
| Face | Halves damage to a story captive; +20% pay on VIP extractions | `ARMOR CLOAK`: 3 armor for the captive |

### The fight

Every room is a kind of place with its own ground: alley, garage, dock, lobby,
hallway, stairs, office, lab, hotel suite, server room, roof or vault. Each turn
everybody who can moves first, up to two cells, then shoots.

- **Tall things** (pillars, containers, racks) block sight. You cannot shoot
  what you cannot see.
- **Low things** (crates, cars, desks) protect whoever is behind them from that
  side. They crack as they soak up shots, and in the end they are gone. A frag
  chews up everything near the defenders.
- **Caught in the open**, a target is easier to hit. So is anyone below you on
  stairs or a platform.
- **Rushers** (hounds, brutes, ghost-blades, the juggernaut) move further, only
  fight hand to hand, and hit harder when they get there. Bosses are slow.
- **Your crew** pick their own spots. Breachers and heavies push up, the medic
  and the face hang back, and after the first exchange they all press forward.
  A captive keeps out of sight.

### Backdoor Dash

The netrunner always gets the backdoor in. How far along the databus they get
decides what comes with it, and each mark is kept as it is passed.

| Reached | What you learn (each row adds to the ones above) | Quick-hack roll |
| :--- | :--- | :--- |
| Under 25% | The rooms, and the guards in each | +0 |
| 25% | Bots and turrets, and who to bring | +1 |
| 50% | The twist and what to pack; quick-hacks cost half RAM | +2 |
| 75% | What is in the vault rack | +3 |
| `.BIN` | Install a payload | +5 |

* **Push or pull.** Esc jacks out and keeps what you have. A crash keeps it too,
  and adds trace.
* **Head start.** The deck's CPU and program tier, the van and a driver's perks
  are worth 5% a point, up to 25%; a worn or junk deck takes some back. It
  never carries you to `.BIN`.
* **`AUTORUN.SH`** V1, V2 and V3 run to 25, 50 and 75%, never to the end.

### Payloads

A full dash installs one, from those the deck owns. Set it off on any turn: no
RAM, no upload, no roll, once. It cannot reach an air-gapped room. A new
netrunner owns `BLACKOUT`; Patch sells the rest.

| Payload | Effect |
| :--- | :--- |
| `BLACKOUT` | Every guard in the room is blind for 3 turns |
| `KILLSWITCH` | Every machine and the turret freezes for 3 turns |
| `TURNCOAT` | The turret is yours for the rest of the room, with no burnout |
| `TRAUMA_DROP` | Every merc gets half their health back, the downed included |
| `LOCKDOWN` | One guard a room is sealed out from here on, and no sweep or reinforcements come |

### The driver

The driver waits in the car with you, and only ever helps: none of their habits
make a job harder than having no driver at all. They take a cut of each job,
level from 1 to 5 like the crew, and Slick-Rick has three others looking for
work each day. You see a perk when you hire; flaws show at levels 2 and 4, and
more perks arrive at 3 and 5. Hire someone else and the old one goes into your
phone.

| Perk | What it does |
| :--- | :--- |
| Best parking | 10% head start on the dash, +4 MU |
| Drives casual | 5% head start, 25% less trace |
| Spoofs plates | 5% head start, +2 MU, 15% less trace, eats one fumble, machines shoot worse |
| Hot extract | Pulling the crew out still pays a quarter of the fee |
| Chop-shop kin | A quarter off vans and mods |

| Flaw | What it costs |
| :--- | :--- |
| Skims a cut | Takes another 5% of the pay |
| Pads expenses | Bills you 150 after every job |
| Nods off | Their head start is gone |
| Lead foot | Their trace cover is gone |

### Your phone

Anyone who has worked for you stays in it, with their level and XP. Press P, or
an open squad slot when somebody would come.

* **Mercs.** Let someone go and you can call them back whenever there is a slot.
  Their gear goes to your stash when they leave.
* **Laid up.** A merc who goes down on a job goes home and misses the next two.
  Their gear goes to your stash for whoever stands in; if the stash is full, it
  goes with them. Hiring costs nothing up front and the bar restocks daily, so a
  wiped crew can always be replaced.
* **Drivers.** The ones you have dropped keep the perks and flaws you saw.
* **Fixers.** At the top, with how much work each has. None of them calls you
  yet.

The phone holds 12 mercs and 6 drivers; past that, the greenest number is lost.
When the intel wants a trade you have a number for, it says **CALL**.

| Quick-hack | Target | Cost | Upload | Effect |
| :--- | :--- | :--- | :--- | :--- |
| `IFF_FLIP` | Turret | 12 MU | 2 turns | Fires on the defenders for 3 turns, then burns out |
| `OPTIC_GLITCH` | One human | 5 MU | 1 turn | Blinded for 3 turns |
| `SERVO_LOCK` | One machine or the turret | 6 MU | 1 turn | Frozen for 3 turns |

An upload holds its RAM until it lands, then rolls 1d20 plus the deck and the
backdoor bonus. A miss gives back half. Up to three can be on the way at once, one
to each target. Bosses take a turn longer. RAM comes back at 1 MU a turn, or 2
with a tier 3 deck. A new netrunner starts with `IFF_FLIP` only, which needs a
turret; buy the other two at Patch's Stall.

Story consoles are played on the same bus, with the d20 check they always had,
and the clock waits while you do.

| On the job | Keys | Mouse |
| :--- | :--- | :--- |
| Change target | Left, Right (or A, D) | Click a defender |
| Choose and give an order | Up, Down (or W, S), Enter | Click the order |
| Pause and run | P or Esc | Click PAUSED / RUNNING |
| Clock speed, 1/2x to 4x | +, - | Click the speed |
| Cam, Dossier, Map, Deck | V, C, M, H | Click the tabs |
| Dossier on the deck, crew, driver | 0 to 5 | Click the squad list |
| Dossier on your target | E | |

**Pull them out** takes two presses. You keep nothing from the contract, but a
crew member still standing needs no medic. The clock also holds while another
page is up.

On the cam, everyone is a dot with a name, and you watch them cross the room:
in through the door, up to cover, and out the far side when it is clear. Only
turrets, bosses, the console and the vault get icons. Damage numbers, splinters,
casings and scorch marks show where the fight has been.

At the deck, Up jacks in, Esc backs out before you jack in (and jacks out
after), and A runs `AUTORUN.SH`. The last part of each story act has its own
rule: a time limit, a broadcast console to hold, a captive to walk out, an
air-gapped vault, and a two-phase boss.

### After the job

The ledger has three pages, and a fourth with their faces when anyone goes up a
level. Enter reads through them, and Left and Right turn them.

* **The money.** Contract pay, the vault, any act bonus and siphon, less the
  fixer, the crew's cut (never over 75%) and Medivac.
* **The spoils.** The vault rack holds one thing, fixed when the contract is
  rolled: cash (60%), salvaged gear (25%) or software (15%). Gear goes to the
  stash, or is sold if that is full. Software you already run pays the cash
  instead. If you have no RAM left to siphon it, a Loot-Mule brings half the
  cash and nothing else.
* **The crew.** Everyone on a won job, you included, earns XP and Street Cred
  equal to the security level.

| Act | Comes with the cash |
| :--- | :--- |
| I | `BLACK_ICE.SID`, the second district |
| II | `AUTORUN.SH v2.0`, the third district |
| III | `ZERO_COOL.SID`, and free Medivac for good if the captive walks out |
| IV | `GHOST_DUB.SID` and a worn Black-Box Pro |
| V | The campaign is complete |

Every day that passes cools the trace by 25, whether you spent it on a job or
**Wait a day**. Saves made before the ledger still load.

### Balance

`make balance` prints win rates for a bot netrunner, and ends with a table of
how often the fight goes to each of the twelve places and how hard each one is.

On NORMAL, a crew of four
geared to the job's security level wins 99 to 100 times in 100, which is
easier than the design's 75 to 85. With gear a tier behind, it wins far less
often from SEC 3 up. Holding matched gear to the design's figure made HARD and
above nearly unwinnable, so this is a middle setting. The knobs are at the top of
`core/mission.c`.

### Whole campaigns

`make campaign` has a bot hire, shop, pick contracts and play to the end of Act
V, 200 times on each difficulty. It takes a job when its crew's level and gear
tier add up to the security level, so it is a brisk player and not a careful one.
It calls people back from its phone before hiring strangers.

| Difficulty | Finished | Jobs won | Days to finish | Story jobs lost, Acts I to V |
| :--- | :--- | :--- | :--- | :--- |
| Easy | 100% | 99% | 26 | 0, 0, 0, 0, 0% |
| Normal | 100% | 93% | 35 | 0, 1, 0, 0, 0% |
| Hard | 100% | 79% | 47 | 0, 17, 3, 3, 3% |
| Cyberpsychosis | 100% | 61% | 89 | 2, 60, 44, 62, 22% |

The bot's dash reaches `.BIN` one time in seven and gets past halfway most of
the others; a real player's numbers will differ. Half-price quick-hacks now come
with most jobs, which is most of why these are easier than before the dash.

On Hard, Act II stands out because its Street Cred arrives before most crews have the
gear for it. With gear to match, `make balance` wins it 99 times in 100 on
Normal. Going broke costs nothing beyond what you have: the medics take it and
you can still work.

### Placeholders to review

The design documents do not cover these, so they are stand-ins:

| What | Current value |
| :--- | :--- |
| Patch's prices | 600 to 6,000, in `core/hub.c` |
| Driver cut | 4, 5, 6, 8, 10% by level |
| Driver perks and flaws | The two tables under The driver |
| Selling gear | Half price; handout kit is worth nothing |
| Recruit levels | Up to 2 at first, rising to 5 at 45 Street Cred |
| Story | Split into 2 or 3 parts per act; part names and dialog are drafts |
| Fourth district | Opens after Act III (the documents only name what Acts I and II open) |
| Fixer cut on story jobs | The broker's usual cut |
| Story sites | Room layouts and room names are drafts, in `core/story_maps.c` |
| Ground and breathers | Cover is +4 to hit one of the crew and +1 to hit a defender; in the open is +3 for the crew and +1 for defenders; high ground +2; mercs recover a quarter of their HP between rooms (the simulator has none of this). The maps are in `core/field.c` |
| Enemy strength | A per-security-level percentage evens out the simulator's swings |
| Captive (Act III) | One captive with 18 HP, not three, and no merc gives up a seat |
| Turned turret | Fires on its owners for 3 turns, then burns out |
| Quick-hack costs, upload times, RAM trickle | The table above; the documents give a RAM pool but no upload times |
| Deck heat | Not used in missions |
| Netrunner levels | Earned and shown, but they change nothing yet |
| Trace cooling | 25 a day |

Not yet done from the design: the Omni-Bank turret's twin gatling, Tactical
Weave's bonus against melee, New Game+ after Act V, and each corporation's
signature loot. Patch also sells some chips that acts and vaults award.



**It is behind the Windows version and does not compile at the moment.** What
it is missing, and the plan for porting, are in
[c64_port_notes.md](c64_port_notes.md). What follows describes it as it was.

The same `core/` rules with C64 screens in `c64_shell/`. You need
[cc65](https://cc65.github.io/) and VICE (for `c1541`, and to run it) on your
PATH.

```powershell
make c64
```

That leaves a disk, `build/c64/ghostwire.d64`, and a Magic Desk cartridge,
`build/c64/ghostwire.crt`. To run them in VICE, with the numeric keypad as the
joystick:

```powershell
make c64-cart
```

```powershell
make c64-run
```

**Use the cartridge if you can.** The game is bigger than memory, so it swaps
screens in as you go. From the cartridge that is instant. From a stock 1541 it
took 37 seconds to jack into a hack and about 70 to go between the hub and a
job, measured in VICE with true drive emulation. A fast loader is not written.

The cartridge holds no save: keep a disk in drive 8 to save to. Without one the
game plays and tells you the save failed.

| Control | Joystick in port 2 | Keyboard |
| :--- | :--- | :--- |
| Move and pick | Stick, fire | Cursor keys, RETURN |
| Change a setting | Left, right | Cursor left, right |
| Back out, pause the job | | Left arrow or RUN/STOP |
| Job, Shop, Crew, Phone | | J, M, C, P |
| Game speed on a job | | + and - |
| Jump and thrust, slam, slip, dash | Up, down, left, right | W, S, A, D |
| Fire the blaster | Fire | SPACE |
| AUTORUN.SH, at the start of a hack | | A |

In a hack the keyboard reads one key at a time, so jumping while firing needs
the stick.

How it differs from the PC:

- Screens are character cells: dots, names and short effects on the mission cam,
  with no faces or dossier. The cam does not show movement or ground, though the rules
  under it use both.
- The dash runs at about 45 game ticks a second on a PAL machine (the PC runs
  60), so it plays a little slower.
- Options are not remembered after you switch off.
- A save is not meant to move between PC and C64: the two store text in
  different character codes.

It has been run only in VICE (`x64sc`, PAL), not on a real C64, an Ultimate64 or
an NTSC machine.

**Memory.** The program and everything every screen needs stay resident; the
title, the hub, the job and Bit Jumper are four overlays that take turns in one
slot (`c64_shell/ghostwire.cfg`). The KERNAL ROM is switched out so variables can
live under it. An overlay must never point into another one, and the linker will
not say if it does, so after moving code or data between files run:

```powershell
make c64-check
```

## Tests

```powershell
make test
```

```powershell
make campaign
```

```powershell
make contracts
```

`make check6502` compiles the core for the C64 and checks that a PC run and a
6502 run give the same results. The mission comparison stands in for the deck
(`tests/trace_deck_stub.c`), because the two no longer fit a 64K machine
together.

The design lives in the `ghostwire_64_*` documents. The balance simulator
(`ghostwire_64_milestone_1_simulation_harness.html`) supplies the combat numbers.
