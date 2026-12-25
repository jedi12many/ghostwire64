# GHOSTWIRE // 64

A cyberpunk squad-management and netrunning RPG for the Commodore 64, prototyped
on the PC. You are the netrunner: you ride out each job in a remote vehicle and
hack the building while your hired squad fights through it.

| Folder | Contents |
| :--- | :--- |
| `bit_jumper/` | The hacking minigame, playable (Phase 1). See its README. |
| `core/` | `procgen` (contracts), `campaign` (crew, rig, van, saves), `hub` (board, shops, hiring), `story`, `mission` (the job itself) and `story_maps`. Portable C99. |
| `pc_shell/` | The Dead Drop hub screens, the mission screen and the save file. |
| `tests/`, `tools/` | Tests and a sample-contract printer. |

## The Dead Drop

The hub: take a contract, shop, fit out the van, patch the deck and hire a crew.
It uses the Raylib copy in `bit_jumper/third_party/` (see that README).

```powershell
make run
```

Arrows move, left and right change a setting, Enter picks, Esc goes back, F2
changes the window size. Mouse and gamepad also work. The game saves itself to
`savegame.dat` after every change.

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

Take a contract, then open it again from the board and pick **Roll out**.

1. **At the curb.** See what your wheelman has got you into, then scout the site
   with Bit Jumper, let `AUTORUN.SH` do it, or send the crew in blind. A scout
   that lands halves the RAM cost of every hack inside.
2. **Room by room.** The crew fights on its own: the first two seats hold cover,
   the other two flank. Each turn you choose one thing: watch, play a quick-hack
   (`IFF_FLIP`, `OPTIC_GLITCH`, `SERVO_LOCK`), spend a gadget, or pull them out.
3. **Debrief.** Contract pay and vault, less the fixer, the crew and the medics.

At the deck, Up jacks in, Esc backs out before you jack in (and jacks out
after), and A runs `AUTORUN.SH`. The last part of each story act has its own
rule: a time limit, a broadcast console to hold, a captive to walk out, an
air-gapped vault, and a two-phase boss.

There is no after-action ledger yet (milestone 3B): no loot drops and no prizes
for finishing an act (the cash bonus is paid). For now trace cools by a flat 25
after each job.

### Balance

`make balance` prints win rates for a bot netrunner. On NORMAL, a crew of four
geared to the job's security level wins 92 to 100 times in 100, which is
easier than the design's 75 to 85. With gear a tier behind, it wins far less
often from SEC 3 up. Holding matched gear to the design's figure made HARD and
above nearly unwinnable, so this is a middle setting. The knobs are at the top of
`core/mission.c`.

### Placeholders to review

The design documents do not cover these, so they are stand-ins:

| What | Current value |
| :--- | :--- |
| Patch's prices | 600 to 6,000, in `core/hub.c` |
| Perk driver fees (one-off) | 1,000 / 1,500 / 2,500 |
| Selling gear | Half price; handout kit is worth nothing |
| Recruit levels | Up to 2 at first, rising to 5 at 45 Street Cred |
| Story | Split into 2 or 3 parts per act; part names and dialog are drafts |
| Fourth district | Opens after Act III (the documents only name what Acts I and II open) |
| Fixer cut on story jobs | The broker's usual cut |
| Story sites | Room layouts and room names are drafts, in `core/story_maps.c` |
| Cover and breathers | Cover is +2 to be hit; mercs recover a quarter of their HP between rooms (the simulator has neither) |
| Enemy strength | A per-security-level percentage evens out the simulator's swings |
| Captive (Act III) | One captive with 18 HP, not three, and no merc gives up a seat |
| Turned turret | Fires once on its owners, then burns out |
| Deck heat | Not used in missions |

Not yet done from the design: the Omni-Bank turret's twin gatling and Tactical
Weave's bonus against melee. Patch also sells some chips that acts award.

## Tests

```powershell
make test
```

```powershell
make contracts
```

`make check6502` compiles the core for the C64 and checks that a PC run and a
6502 run give the same results.

The design lives in the `ghostwire_64_*` documents. The balance simulator
(`ghostwire_64_milestone_1_simulation_harness.html`) supplies the combat numbers.
