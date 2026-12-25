# Bit Jumper

The hacking minigame for GHOSTWIRE // 64, inside the 40x25 split-screen UI.
This is Milestone A: the full UI shell plus platforming. The Sys-Op and ICE
bots are Milestone B.

## Build and play

Needs MinGW-w64 `gcc` and `make`. `cc65` is only needed for `make check6502`.
From this folder:

```powershell
.\fetch_raylib.ps1
```

```powershell
make run
```

`make test` runs the core tests. `make check6502` compiles the core for the C64
and compares a PC run with a 6502 run in `sim65`.

## Controls

| Action | Keys |
| :--- | :--- |
| Jump (hold for height), press again mid-air to hop | Space, W, Up, left-click in the pane, pad A |
| Pulse blaster | F, X, Enter, right-click in the pane, pad X |
| Jack out | Esc, pad Back |
| Pane mode | C, H, M, V or click the rail |
| Roster slot | 0-5 or click the rail |
| Restart / plant a test firewall / 3x-4x scale | R / B / F2 |

The debug HUD to the right of the screen changes the build (tier, condition,
security level and so on) and tunes gravity and jump strength while you play.

## Layout

- `core/` portable C99: `bit_jumper_core.[ch]` (rules and physics) and
  `ui_state.h`. No floats, heap or platform headers; builds with `cc65`.
- `pc_shell/` Raylib wrapper. `gfx.c` draws into a 320x200 buffer of VIC-II
  colour numbers, so nothing can leave the palette. `main_pc.c` holds input,
  the 50 Hz clock, the debug HUD and a stand-in for the parent game.
- `tests/` core tests and the PC-versus-6502 trace.

## Choices made where the spec was silent or disagreed

- The top of the pane is a ceiling. A strong jump plus air hop would otherwise
  leave the screen.
- Walking off a ledge always drops you. The 4 px ledge forgiveness applies to
  jumps only. There are also 4 ticks of late-jump grace.
- Live-hack heat adds `heat_pct / 2` subpixels per tick to the scroll speed.
- A JUNK deck skips one blaster cooldown tick in eight.
- The d20 roll's `ProgTier`, `Attr/Skill` and `NodeDC` come from the debug HUD.
  `NodeDC` defaults to 10 + security level, +1 in a live hack.
- A failed roll adds 15 to `TRACE %`.
- Leaving the `[H]` tab pauses the hack.
