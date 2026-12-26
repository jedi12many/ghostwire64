# C64 port notes

For when we decide to port. Nothing here is scheduled. The Windows version
comes first. **Do not undershoot its graphics or features on the C64's
account:** build what it should have, and work out how to carry it over later.

## Priorities

Set on 2026-12-25.

1. **C64 Ultimate with a REU**, using turbo if needed. It has an SD card to load
   from.
2. **TeensyROM+, Kung Fu Flash 2 and SD2IEC**, if it can be done.
3. **Graphics before extras.** Drop music or other features rather than build
   weak graphics.

## What each machine offers

From web searches on 2026-12-25. None of it has been tried on hardware, so check
it again before building on it.

| Machine | REU | Turbo | Note |
| :--- | :--- | :--- | :--- |
| C64 Ultimate | Up to 16 MB | Up to 64 MHz | The game can set the speed at `$D031` once the menu's Turbo Control is `C64U Turbo Registers` |
| TeensyROM+ | 512 KB | None | |
| Kung Fu Flash 2 | 1 MB | None | No REU while it is running a `.crt` cartridge file |
| SD2IEC | None | None | A disk drive replacement only |

Sources:
[Ultimate turbo experiments](https://github.com/xahmol/UltimateDemo2026),
[write-up on the same](https://www.idreamtin8bits.com/blogs/ultimatedemo2026),
[Kung Fu Flash 2](https://codeberg.org/KimJorgensen/KungFuFlash2),
[TeensyROM+ features](https://github.com/SensoriumEmbedded/TeensyROM/blob/main/docs/TR+NewFeatures.md).

Still to check: loading from the SD card straight into the REU through the
Ultimate's command interface.

## A route to weigh

Nothing here is decided.

- One `.prg` that loads overlays and art into the REU, kept under 512 KB. That
  covers the Ultimate, TeensyROM+ and Kung Fu Flash 2.
- Design it to play at 1 MHz, since only the Ultimate has turbo. Use turbo for
  smoother animation where it is there.
- Put loading behind one call ("fetch this overlay", "fetch this scene"), so a
  disk version for SD2IEC is a second backend rather than a second game. It
  would load art room by room and be slower. Treat it as a stretch goal.

## Graphics

This is the part to prototype first.

**What the Windows version draws.** A 320x200 screen in the C64's 16 colors, but
with any color on any pixel. The mission cam is a 208-pixel-wide pane with
twelve kinds of place, cover that cracks and breaks, up to nine people walking,
tracers, blasts, splinters, damage numbers, marks left on the floor, and small
ambient motion. Portraits are 32x32.

**What the C64 allows.** A few colors in each 8x8 block: two in hires, or three
plus a shared background in multicolor at half the horizontal resolution. The
scenes and portraits will need redrawing to fit, not converting.

**What helps.**

- The combat grid is 12 by 5 squares of 16x16. Moving it 2 pixels down on the
  C64 (top edge at y 32 instead of 30) puts every square on exactly four
  character blocks, so each piece of cover can have its own colors and be
  redrawn alone when it breaks.
- People are small marks, which suit sprites. There are eight hardware sprites
  and up to nine people plus a turret, so it needs sprite multiplexing, or
  drawing some into the bitmap for the rare crowded row.
- A REU can swap screens and animation frames far faster than the CPU can copy
  them.

## Where the C64 build stands

As of 2026-12-26. It does not compile: `c64_shell/hub_screens.c` still uses the
old wheelman and seat rules. It needs a catch-up port whatever it runs on.

Missing from `c64_shell/`:

- The job flow: take the job, plant the backdoor, read the intel, kit up, roll
  out.
- Backdoor Dash and its payloads.
- Two netrunner edges, Latent Latency and Big Buffer, on the creation screen.
  The rules are in the shared cores.
- The recruited driver and the phone contacts.
- The menus as they are now: Job, Shop, Crew and Phone tabs, and jobs offered by
  fixers over the phone in place of a contract board.
- The HUD as the Windows version has it, and portraits.
- The fixers' stories on screen: trust, level gates, the three fixer faces and
  what they say. The rules are in `core/`. `core/story.c` is about 2.5 KB of
  mission text, and the phone lines are another 2.7 KB in `core/talk.c`, which
  only the screens need, so it can load from disk or REU.
- Hidden loot on screen: the two new skills, the locker and safe on the cam,
  the safe prompt and the finds page. The rules are in `core/`.
- The new runner (`.BIN` on legs, still one 12x21 sprite) and the system core
  wall it walks into, drawn in `bit_jumper/pc_shell/draw_pane.c`.
- The swordsmen and their swing, and the dimmed mark for somebody lying low.
- The picture of The Dead Drop over the phone (`pc_shell/deaddrop.c`).
- Movement, terrain and the twelve places. The rules in `core/` already use
  them; the C64 cam does not draw them.

Memory:

- The current design is a resident part and four overlays
  (`c64_shell/ghostwire.cfg`). The hub overlay was nearly full before these
  features.
- The rules and the minigame, built as one plain 6502 program, now come to about
  70 KB. That is why `make check6502` stands in for the deck when it compares
  the mission (`tests/trace_deck_stub.c`). Hidden loot pushed it over again, so
  that comparison now leaves out the story text too. With the swordsmen and the
  wounded it no longer fits as plain 6502 code either, so it runs as 65C02 code.
  The game's own resident and overlay budget will feel the same growth.
- `core/` is kept clean for cc65, and `core/field.c` is already in
  `c64_shell/build.mk`.
