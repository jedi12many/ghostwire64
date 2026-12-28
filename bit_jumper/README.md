# Backdoor Dash

(The folder and the code keep the old name, Bit Jumper.)

The hacking minigame for GHOSTWIRE // 64, inside the 40x25 split-screen UI.
Milestone A is the UI shell and platforming. Milestone B adds the C64 joystick
control model, jet thrust, attack programs, three counter-daemons and a Sys-Op
with five attacks. Milestone C adds the 1d20 resolution, `AUTORUN.SH`,
`SAFE_TRACE.SYS`, roll-penalty gear condition and the `.SID` soundtracks.

## Build and play

Needs MinGW-w64 `gcc` and `make`. `cc65` is only needed for `make check6502`.
From this folder:

```powershell
.\fetch_raylib.ps1
```

```powershell
make run
```

`make test` runs the core and audio tests. `make check6502` compiles the core for
the C64 and compares a PC run, SID registers included, with a 6502 run in
`sim65`.

## Controls

| Action | Joystick (port 2) | Keys and pad |
| :--- | :--- | :--- |
| Jump; hold in mid-air to thrust | Up | W, Up, stick or d-pad up |
| Attack program | Fire | F, Space, Enter, left-click in the pane, pad A or X |
| `GROUND_SLAM.EXE` | Down | S, Down, pad down |
| `CLOCK_SLIP.DAT` | Left | A, Left, pad left |
| `PHASE_DASH.SYS` | Right | D, Right, pad right |
| Jack out | | Esc, pad Back |
| `AUTORUN.SH` (ready screen only) | | A, pad Y |
| Next `.SID` track (during a run) | | M, or the HUD |

PC only: C/H/M/V or click the rail for the pane mode (during a run M changes
the music instead), 0-5 for the roster, R to restart, F2 for 3x/4x. Debug casts: P moat, B wall, I ICE, O surge, N invert.
The HUD to the right of the screen changes the build (including the attack
program) and tunes gravity, jump and thrust while you play.

## The runner

| Deck tier | 1 | 2 | 3 | 4 | 5 |
| :--- | --: | --: | --: | --: | --: |
| Thrust fuel (+ REF x 8) | 60 | 80 | 100 | 120 | 140 |
| Fuel recharge per grounded tick | 1 | 1 | 2 | 2 | 2 |
| Daemons it can run | 1 | 2 | 2 | 3 | 3 |
| ECC shield | | | yes | yes | yes |

| Attack program | What it does |
| :--- | :--- |
| `PULSE_SHOT` | Stops at the first thing it hits |
| `PIERCE_BEAM` | Passes through walls and ICE, one hit each |
| `ARC_WAVE` | 20 px tall, so it reaches ICE above and below the muzzle |

One hit takes one block off a firewall and one HP off an ICE bot.

`daemon_slots` says which daemons are loaded. Past the deck's limit, the order
is Down, Left, Right.

## The Sys-Op (SEC 3 and up)

Casts every 240 ticks at SEC 3, down to 100 at SEC 10, picking evenly among
the programs that level has loaded.

| Cast | From | Effect |
| :--- | --: | :--- |
| `CARVE_MOAT.SYS` | 3 | Collapses 1-2 cells into a pit 2-4 cells wide |
| `FIREWALL_BLK.EXE` | 3 | Wall on a plateau, sometimes 2 blocks from SEC 7 |
| `HUNTER_ICE.BIN` | 4 | Hovering bot, low or high; 2 HP from SEC 8 |
| `CLOCK_SURGE.OVR` | 5 | +45% scroll speed for 150 ticks |
| `SIGNAL_INVERT.DAT` | 7 | 50-tick warning, then flips 6 cells |

The campaign's difficulty sets the pace (`BitJumperConfig.pace`): Easy scrolls
12% slower with a lazier Sys-Op, Hard 10% faster and Cyberpsychosis 20% faster
with a busier one. `make test` proves every level beatable at each.

## Resolution

The hack ends at the system core, a wipeout, a jack-out or `AUTORUN.SH`, and the core
rolls at once:

`d20 + CPU + ProgTier + wave + condition + van` against `NodeDC`

A natural 20 is a Critical Root, a natural 1 is Black ICE Feedback (blocked
once by No Entanglements, and worth +25% Trace otherwise), and `bj_result` carries the breakdown, the RAM
discount or blind entry, and the Trace to add. The spec has the full tables.

| Condition | Roll | Glitch |
| :--- | --: | :--- |
| MINT | 0 | none |
| FAIR | -1 | none |
| JUNK | -3 | 1 in 8: a daemon jams for 40 ticks, or +8% Trace on resolution |

Condition never lowers hardware stats.

## Sound

| Chip | Tempo, frames per step | Feel |
| :--- | --: | :--- |
| `NEON_DRIFT.SID` | 6 | driving E minor |
| `BLACK_ICE.SID` | 5 | industrial boss theme |
| `ZERO_COOL.SID` | 6 | electro-funk breakbeat |
| `GHOST_DUB.SID` | 7 | slow triangle-wave stealth |
| `HANDSHAKE_9600.SID` | 6 | a modem dialling in over a gritty B minor bass |
| `SFX_ONLY` | | no music |

A Sys-Op `CLOCK_SURGE` speeds the music up and your `CLOCK_SLIP` drags it down.
Effects borrow the percussion voice. The music plays on in the other pane tabs.

`HANDSHAKE_9600.SID` is eight bars: dialling over a hum, two of groove and a
turn, the 2100 Hz answer tone, the riff, the trilling carriers, and training
noise. The PC synth is close to a C64, not exact.

## Integration

```c
BitJumperConfig cfg;

bit_jumper_default_config(&cfg);
/* ... set the build, node_dc, van_scout_mod, prng_seed ... */
bit_jumper_init(&cfg);
/* either bit_jumper_autorun(), or once per 50 Hz frame: */
while (!bj_result.completed) {
    bit_jumper_update(joystick_bits);
    sid_audio_events(bj.events);          /* after sid_audio_init() */
    sid_audio_tick(flags);                /* SID_FLAG_SURGE, _SLIP, _THRUST */
    memcpy((void *)0xD400, sid_regs, SID_REG_COUNT);    /* C64 */
}
/* read bj_result */
```

## Layout

- `core/` portable C99: `bit_jumper_core.[ch]` (rules and physics),
  `sid_audio.[ch]` (music and effects, as SID register values) and `ui_state.h`. No floats, heap or platform headers; builds with `cc65`.
- `pc_shell/` Raylib wrapper. `gfx.c` draws into a 320x200 buffer of VIC-II
  colour numbers, so nothing can leave the palette. `sid_synth.c` turns the SID
  registers into sound. `main_pc.c` holds input,
  the 50 Hz clock, the debug HUD and a stand-in for the parent game.
- `tests/` core and audio tests and the PC-versus-6502 trace.

## Choices made where the spec was silent or disagreed

- Jet thrust replaces the air hop. Arena Rig-Jockey now gives +40 fuel.
- A third edge, Latent Latency, scrolls every run 10% slower.
- The top of the pane is a ceiling.
- Under a plateau there is nowhere to go: reaching its face more than 4 px
  below the line counts as dropping to 0V.
- Walking off a ledge always drops you. The 4 px ledge forgiveness applies to
  jumps only. There are also 4 ticks of late-jump grace.
- ICE flies at two heights: low hits a runner on the line, high catches one
  hovering.
- A slam shatters walls within 24 px, and any it falls through. A fresh press
  of UP pulls out of it.
- Phase-dash flies level, and nothing solid can hurt you for 24 ticks.
- Live-hack heat adds `heat_pct / 2` subpixels per tick to the scroll speed.
- `NodeDC` defaults to 10 + security level, +1 in a live hack.
- Only the core's Trace amounts apply; a failed roll adds none of its own.
- Leaving the `[H]` tab pauses the hack.
- The shell uses Raylib audio, not SDL2.
- A natural 20 siphons a quarter of the contract pay (`cfg.contract_pay`).
- `AUTORUN.SH` stays on the ready screen: once running, A is Left.

## Sys-Op fairness rules

Pits and inversions land 120-160 px ahead of the sprite, always with the first
changed cell on screen. A firewall goes up just past the right edge and scrolls
in. So that a run can always be beaten:

- A firewall needs plateau on both sides and 4 cells from any other firewall.
- A moat is never wider than 4 cells, with 3 cells of ground either side.
- An inversion is only cast where the flipped track has no pit over 4 cells
  and no firewalls nearby.
- With no fair target in range the cast waits, and after 100 ticks the Sys-Op
  picks again.
- Nothing is changed in the last few cells before the core.
- At most 3 ICE bots at once. One destroyed by the shield is not a kill.

`make test` checks this by searching for a winning line through 400 generated
runs, on the weakest and strongest builds, without the shield.
