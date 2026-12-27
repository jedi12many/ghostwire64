# C64 port notes

How the Commodore 64 build works, what has been checked, and what is left. How
to build and play it is in the [README](README.md#on-the-commodore-64).

## Priorities

Set on 2026-12-25.

1. **C64 Ultimate with a REU**, using turbo if needed. It has an SD card to load
   from.
2. **TeensyROM+, Kung Fu Flash 2 and SD2IEC**, if it can be done.
3. **Graphics before extras.** Drop music or other features rather than build
   weak graphics.

The Windows version still leads. **Do not undershoot its graphics or features on
the C64's account:** build what it should have, and carry it over.

## What each machine offers

From web searches on 2026-12-25. None of it has been tried on hardware.

| Machine | REU | Turbo | Can it run this build? |
| :--- | :--- | :--- | :--- |
| C64 Ultimate | Up to 16 MB | Up to 64 MHz | It should; this is what it is built for |
| TeensyROM+ | 512 KB | None | It should, slowly |
| Kung Fu Flash 2 | 1 MB | None | It should, slowly, from the disk image. It has no REU while it runs a `.crt` |
| SD2IEC | None | None | Only as the drive beside a REU |

On the Ultimate the game asks for full speed by writing `$8F` to `$D031`. That
needs the menu's Turbo Control set to `C64U Turbo Registers`.

Sources:
[Ultimate turbo experiments](https://github.com/xahmol/UltimateDemo2026),
[write-up on the same](https://www.idreamtin8bits.com/blogs/ultimatedemo2026),
[Kung Fu Flash 2](https://codeberg.org/KimJorgensen/KungFuFlash2),
[TeensyROM+ features](https://github.com/SensoriumEmbedded/TeensyROM/blob/main/docs/TR+NewFeatures.md).

## One game, two machines

There are no separate C64 screens. The rules in `core/` and the screens in
`pc_shell/` and `bit_jumper/pc_shell/` are compiled for the 6502 as they are, so
a feature added on Windows is on the C64 too, if it fits. `c64_shell/` supplies
what is underneath:

| File | What it does |
| :--- | :--- |
| `start.s` | Startup, the interrupt, the turbo and the pager |
| `gfx64.s`, `draw64.c` | `gfx.h`: the drawing calls, on a hires bitmap |
| `main64.c` | The main loop, keys and stick, and filling the REU |
| `disk.s`, `disk64.c` | `savefile.h`: loading and saving through the KERNAL |
| `pager.py`, `asmunits.py` | Cut the compiled code into pages and link them |
| `layout.txt` | Which functions share a page. Written by `make c64-layout` |
| `profile.c`, `place.c` | Record the game playing, and work out that layout |
| `mkdisk.py` | Makes the disk image |

Where the C64 has to differ, the shared code says `#ifdef GW_C64`.

## Pages of code

The compiled game is about 312K, far more than a C64 holds, so it is cut into
223 pages that live in the REU. A call to another page goes through `farcall` in
`start.s`, which copies the page in if it is not there. Each page always goes to
the same address in the window. `pager.py` checks at build time the things that
would break this, such as a pointer to a constant on another page.

Pages that are used together have to fit in the window together, or the machine
spends its time copying. `make c64-layout` plays the game on the PC, records
which functions each picture uses, and places them to suit. Run it after adding
or moving much code. An ordinary build gives new code a page but does not
rethink the rest.

## Memory

| Address | Use |
| :--- | :--- |
| `$0334` | A few variables, up to `$03BF`. The interrupt's stack is above them |
| `$0400` | Colors of the picture being drawn |
| `$0801` | The part of the program that stays, then variables |
| `$5980` | The C stack, 640 bytes |
| `$5C00` | Colors of the picture on show |
| `$6000` | Bitmap on show; two sprites at `$7F40`, then variables |
| `$8400` | The window for pages of code |
| `$C000` | Bitmap being drawn, under the I/O |
| `$E000` | Variables, under the KERNAL |

Of the REU, 320K is pages and about 65K is kept pictures, so 512K is enough.

Things that have gone wrong before:

- The interrupt can only use what never leaves memory. So the song that is
  playing is copied into a buffer as it starts (`load_song()` in `sid_audio.c`),
  and the others stay in the REU.
- Variables that lie under the picture being drawn hold nothing from one picture
  to the next. After using them, call `spoil()` (`disk64.c`), or specks stay on
  the screen.
- The program can start with the REU already filled. Whatever tests the REU must
  put back what it writes over.
- Memory is nearly full. If a build overflows, look for variables that can share
  a place (`SHARE` and `SCRATCH` in `pager.py`). Code that runs once a picture can
  keep its variables on the stack instead, as `garage.c` does.
- Every function called from another page costs a few bytes of that memory for its
  stub, so a table and one function beat many small functions.

## Graphics

Hires bitmap, two colors to each 8x8 cell. The last thing drawn into a cell
decides its color. The dash's runner is two multicolor sprites.

What makes it quick enough:

- Only the parts of a frame that changed are drawn again. A part sums up what it
  is about to show (`gfx_mix`, `gfx_take`, `gfx_panel`) and stops if that is what
  is there.
- The title, the bar and a room's floor are kept in the REU and copied back.
- Only cells that changed go from the drawn picture to the one on show.

Pictures a second in VICE, measured on 2026-12-26 and 27:

| Screen | 20 MHz (`xscpu64`) | Stock (`x64sc`) |
| :--- | :--- | :--- |
| Title | 35 | 1.5 |
| Phone | 72 | Not measured |
| Dash | 24 to 30 | Not measured |
| Mission cam | 10 to 18 | Not measured |

## Checked, and not

Checked in VICE on both machines: loading, making a netrunner, the dash, fights,
and saving, restarting and loading. On the 20 MHz one, also moving on to a job's
second room.

Not checked:

- Any real hardware: the Ultimate's turbo register, its SD card, a real
  keyboard, NTSC.
- Rooms after the second, the after-action ledger, and buying and selling.

## Left to do

- In a fight, names and health bars that cross other things still share cells
  with them, so their colors run together for a moment.
- Load from the SD card straight into the REU through the Ultimate's command
  interface. For now the pages come off the disk image, or the Ultimate can be
  given `ghostwire.reu` to load first.
- Stock speed is too slow to enjoy. The machines without turbo need more work.
