# GHOSTWIRE // 64

A cyberpunk squad-management and netrunning RPG for the Commodore 64, prototyped
on the PC. You are the netrunner: you ride out each job in a remote vehicle and
hack the building while your hired squad fights through it.

| Folder | Contents |
| :--- | :--- |
| `bit_jumper/` | The hacking minigame, playable (Phase 1). See its README. |
| `core/` | `procgen` (contracts), `campaign` (crew, rig, van, saves), `hub` (board, shops, hiring) and `story`. Portable C99. |
| `pc_shell/` | The Dead Drop hub screens and the save file. |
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
also work. `NEON_DRIFT.SID` plays there. Options sets the difficulty a new game
starts with, the title tune, scanlines and which title screen to show, and holds
Quit. They are kept in `savegame.dat.cfg`. Run the program with `--mute` for no
sound.

Some of the design's longer lines are shortened or split to fit 40 columns.

Missions are not built yet (Phase 3), so to try the later parts of the game use
the debug build. F5 wins the job you hold, F6 adds nuyen, F7 adds Street Cred.
It writes to the same save file.

```powershell
make debug
```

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

Act bonuses are shown but not yet paid out; that belongs to the Phase 3
after-action ledger. Patch also sells some chips that acts award.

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
