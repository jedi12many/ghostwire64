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

From web searches on 2026-12-25. Only the C64 Ultimate has been tried.

| Machine | REU | Turbo | Can it run this build? |
| :--- | :--- | :--- | :--- |
| C64 Ultimate | Up to 16 MB | Up to 64 MHz | Yes; this is what it is built for |
| TeensyROM+ | 512 KB | None | No longer: since the crew orders it takes 1 MB. The fight and the dash have a stock version |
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
| `duel64.c`, `duel_art.py` | The Sys-Op fight's screen, and the pictures for it |
| `dash64.c` | What moves in Backdoor Dash. Its sprites are the stock version's, from `stock/dashart.py` |
| `mkdisk.py` | Makes the disk image |

Where the C64 has to differ, the shared code says `#ifdef GW_C64`.

## Pages of code

The compiled game is about 505K, far more than a C64 holds, so it is cut into
239 pages that live in the REU. There can be no more than 255. A call to another
page goes through `farcall` in `start.s`, which copies the page in if it is not
there. Where each one lies, where it goes and how long it is are in the REU too,
8 bytes a page from address 256: that table took 1,170 bytes of main memory. Each
page always goes to the same address in the window. One copy from the REU cannot
go over a 512K line, what comes after it would be from 512K further back, so a page
that would lie across it starts there instead (`REU_WRAP`). `pager.py` checks at build time the things that
would break this, such as a pointer to a constant on another page.

Text needs care, because it lies on the page of the function that names it. A
function that returns a string goes through `farcall_s`, which copies it out, and
one that is given strings through `farcall_t`, which copies them in and lets go
of them when it returns. `pager.py` finds both kinds by their declarations. It
stops the build if a string is handed back in any other way.

Pages that are used together have to fit in the window together, or the machine
spends its time copying. `make c64-layout` plays the game on the PC, records
which functions each picture uses, and places them to suit. The placing is a
search with some luck in it, so six run at once and the best is kept, and copying
for the mission cam counts four times over: it is the slowest thing to draw. Run
it after adding or moving much code. An ordinary build gives new code a page but does not
rethink the rest.

Copying is what costs the most in a fight, so the functions it needs are kept
small: what is used now and then is a function of its own, and stays away until
it is wanted. The recording plays every Sys-Op eight times over for the same
reason, and Backdoor Dash twelve times, to the end and with all that can happen in
it. When it only played short ones, the dash spent a third of its time copying.

It also gives the crew orders in half of its jobs, and moves house all through the
others so that every kind of room is fought in. When there was hardly any rain in
it, the alley lost a quarter of its speed. To compare two layouts, time them in the same room: the Back
Alley, with its rain, is slower than the others.

When a screen is slow at 20 MHz but its profile at 1 MHz looks harmless, count the
pages that come in for each picture. Two is usual. With the new menus, two pages
that overlapped threw each other out 45 times a picture, which made the orders
three times as slow. Copying the small functions they shared into both (`CLONES`
in `pager.py`) cured it.

What a picture needs when nothing is going on should fit in the window too. The
ghosts took that from 13.7K to 21K, and a paused room from 17 pictures a second to
13. So `draw_cam()` asks whether there is anything to draw before it calls for the
uploads and the banner, and `tell()` is in three parts.

## Memory

| Address | Use |
| :--- | :--- |
| `$0334` | A few variables, up to `$03BF`. The interrupt's stack is above them |
| `$0400` | Colors of the picture being drawn |
| `$0801` | The part of the program that stays, then variables |
| `$5840` | The C stack, 640 bytes |
| `$5AC0` | Five sprites |
| `$5C00` | Colors of the picture on show |
| `$6000` | Bitmap on show; three sprites at `$7F40`, then variables |
| `$8000` | The window for pages of code |
| `$C000` | Bitmap being drawn, under the I/O |
| `$E000` | Variables, under the KERNAL |

Of the REU, 542K is pages, each rounded up to 256 bytes, 63K is the pictures for the fight and the dash, and
about 127K is kept pictures, 54K of that being faces. The game asks for 1 MB and
the build stops when that is full. Main memory has about 220 bytes left, and
every function called from another page takes 6 of them.

The cartridge holds the REU's contents packed, 8K at a time (`pack()` in
`mkcart.py`), and `bootcart.s` unpacks them after it has switched the turbo on.
That takes 49 of its 64 banks. At stock speed the unpacking takes over half a
minute.

The Dead Drop's menu lies in the same memory as the job's data (`JOB` in
`pager.py`), because the two are never needed at once. So nothing on a job may
look at the menu, and it is built again on the way back. The dash's data lies
where faces are drawn, and `portrait_draw()` puts it back after drawing one.

cc65 is told to keep local variables at fixed addresses, which is quicker.
`pager.py` lets functions that can never be running at the same time use the same
addresses for theirs (`overlay()`). That turned 4,397 bytes into about 520. It
works out who calls whom from the compiled code, and stops the build if a
function's address is handed on, because then it cannot tell.

Things that have gone wrong before:

- An `int` is 16 bits here. So `a - b < c` with a `uint16_t` in it is unsigned,
  and a small negative turns into a huge number. It hid the dash's firewalls.
  Put the difference in an `int` first. PC tests cannot catch this.
- A name copied as a pointer, not as text, points into a page that may be gone a
  moment later. New hires came out as `??`. A function that fills in a struct has
  to copy the text into it; `pager.py` now looks for the ones that do not.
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
decides its color. So the pictures are made to fit the cells, and what still
needs more color goes over them as sprites.

| What | How it is drawn |
| :--- | :--- |
| Rooms | 16x16 tiles from `c64_shell/tiles.txt`, on whole cells |
| Crew and enemies | A sprite each: icon, health bar and name. The target's corners are one more |
| Dead Drop | `c64_shell/bar.txt`: the cells, six sprites over them, and one of rain |
| Portraits | The best two colors for each cell. Then up to eight sprites for the colors most missed (`patch()` in `draw64.c`). On a page full of faces only the card's has sprites |
| Menus | The PC's tiles, card, log and crew strip, on whole cells (`AT()` picks the C64's sizes). A frame goes round its tile last. Small text next to it takes the frame's color only where they share a cell |
| Vehicles | The PC's shapes, and the `_MORE` lists in `garage.c` as sprites |
| Dash | The runner is two multicolor sprites. ICE, shots, the shield, the jets and the runner's crash are the other six. Whatever is only partly in the pane is drawn instead, because nothing cuts a sprite off there |
| Sys-Op fight | Up to four multicolor sprites to a fighter, over a painted place for each Sys-Op |

`tiles.txt` and `bar.txt` are plain text, a letter to a pixel. The build turns
them into C with `tiles.py`, and stops if a cell has more than two colors.

`duel_art.py` draws the fight. It reads the poses from `pc_shell/duel_draw.c`, so
both versions have the same ones, dresses the netrunner and the five Sys-Ops, and
cuts each picture into sprites. The five places behind them are painted there
too. Fighters facing left are turned round when a fight starts. Shots, hits and
sparks are cells; only the rows they touch are put back from the REU. When a blow
lands or is guarded, the fighter behind gives up a sprite for the flash.

There are eight sprites, and they belong to one picture at a time. Drawing the
pane again or changing the screen turns them off, so whatever uses them has to
put them back when it draws.

What makes it quick enough:

- Only the parts of a frame that changed are drawn again. A part sums up what it
  is about to show (`gfx_mix`, `gfx_take`, `gfx_panel`) and stops if that is what
  is there.
- The title, the bar and a room's floor are kept in the REU and copied back. So
  are the last 24 small faces, with their sprites: working one out takes a sixth
  of a second at 20 MHz.
- When only the cursor has moved, just the two tiles it left and reached are
  drawn again, and the card.
- Only what changed goes from the drawn picture to the one on show. `gfx64.s`
  notes the rows that were drawn in, and whether all of it was in the pane, and
  `show()` compares only those. Whoever writes into the picture without `gfx64.s`
  has to call `gfx_touch()`, or it stays out of sight.
- In the dash, `show()` waits until the beam has left the track, so that an
  upright is not seen in two places.

Pictures a second in VICE on 2026-12-28, but for the title at stock speed, which
is from 2026-12-26:

| Screen | 20 MHz (`xscpu64`) | Stock (`x64sc`) |
| :--- | :--- | :--- |
| Title | 36 | 1.5 |
| Phone | 90 | Not measured |
| Dash, playing itself at SEC 7 | 47, and 23 before the sprites | Not measured |
| Mission cam | 19 to 56 | Not measured |
| Sys-Op fight | 46 to 83 | Not measured |

## A trial for a stock C64

`make c64-stock` builds `build/c64/ghoststock.crt`, the Sys-Op fight and Backdoor
Dash alone, for a C64 with no RAM expansion and no turbo (`make c64-stock-run`
starts it in VICE). B on either one's menu goes to the other. It is a test of
whether the whole game could run on one. The code is in `c64_shell/stock/`.

Pictures a second, measured in VICE at 1 MHz on 2026-12-28, with the game playing
itself:

| Game | PAL | NTSC | As it is for the Ultimate |
| :--- | :--- | :--- | :--- |
| Sys-Op fight, all five of them | 44 | 46 | 1.1 |
| Backdoor Dash, SEC 4 to 10 | 50 | 50 | 1.2 |

The rules run 50 times a second, so the dash shows every step of them.

What made the difference in both:

* They draw to the screen, and only the cells that change. There is no second
  picture to compare or copy.
* The cartridge is a Magic Desk one, 26 banks of 8K. It covers memory only while
  something is being read from it, so a program has $0801 to $BFFF. The two
  games are two programs, and the first bank copies in the one that is wanted.

In the fight (`fight.c`, `pics.s`), whatever moves over the place is drawn
beforehand, once for each pixel it can be at within a cell, and lies in the
cartridge. So do the poses, both ways round. A pose is copied to one of eleven
slots when it is first wanted. `core/duel.c` takes half the time it did, with the
same results.

In the dash (`dash.c`, `track.s`), the square wave is drawn a column at a time,
and most columns are the same as in the picture before. The .BIN, ICE and shots
are sprites. The drawing begins when the beam has left the track, so that it is
not seen half done. About one picture in a hundred is late on PAL and one in six
on NTSC, which has fewer lines to spare, and then the last upright or two can be
a pixel or two out for one picture. The rules in `bit_jumper_core.c` take about
half the time they did, and 40,000 dashes gave the same results as before.

Faster rules help every version. The trial has no saves, story or side panel. The
other screens would each need the same treatment, and the code pages would have
to run from the cartridge. It has not been tried on a real C64.

## Giving the crew orders

The same rules and menus as on the PC. `make check6502` plays eight jobs with every
kind of order on both processors and compares each step (`tests/trace_orders.c`).
What is drawn differently:

- Lit spaces are a pattern of dots, so that the floor under them still shows.
- Whoever is up is white, and whoever is done is grey, since names are sprites.
- Those a throw would catch blink: yellow for them, red for ours.
- No dots on the other spaces a throw could reach: they turned the cars grey.
- An EMP is one ring, not nine.
- Settings that change in a fight are saved after the job, not at once, so that
  the fight does not wait for the disk.

Pictures a second in VICE at 20 MHz, on 2026-12-29. The Ultimate's processor is
three times as fast, but its REU may not be.

| | Motor pool | Back alley |
| :--- | :--- | :--- |
| A fight on auto, paused | 36 | 27 |
| The same, running | 16 to 21 | 18 |
| The orders menu | 24 | 27 |
| Picking a space to move to | 23 | 26 |

With the picture menus of 2026-12-30 the orders menu is at 22, picking a target at
16, a paused room at 24 and the dash at 37 to 44, where the lists had 28, 18, 34
and 51. Those runs were not all in the same room. In the Dead Drop a move of the
cursor takes a quarter to half a second, and up to 0.7 when a face is new.

Aiming a throw is 18 to 23 in the motor pool, and an explosion about 10. The Sys-Op
fight is 64 to 86.

What the menu and the pictures want to know about the room, such as who is in
sight and who a blast would catch, is worked out when somebody acts or the aim
changes (`look_round()` and `would_catch()` in `mission_ui.c`), never for each
picture. Before that, aiming could stop the game for up to 13 seconds.

## Things that go off

The same rules as on the PC, drawn with tiles (`rigs` in `tiles.txt`). A car that
has been hit burns. Its fire has a cheap drawing of its own, `fires()` in
`scene.c`: half a garage can be alight at once.

## Ghosts

The same rules as on the PC. All eight sprites are taken by the crew and the
defenders, so a ghost is drawn on the bitmap, two cells by two, and keeps to whole
cells: a cell has one color, and it would smear whatever it half covered. Its top
two lines show what signal it has left. Side by side in one row, the Sys-Op goes
without its name, as there is only room for one.

Pictures a second in VICE at 20 MHz, on 2027-01-01, in the first room of the same job
(Back Alley, SEC 5):

| | Without ghosts | With |
| :--- | :--- | :--- |
| Paused | 17 | 15 |
| Running, nothing much going on | 13 | 12 |
| In the thick of it | 4 to 8 | 4 to 8 |

The cartridge of 2026-12-30 is no quicker than that in the thick of it, so this is
not the ghosts. It copies over 50K of code for each picture then, which is what to
look at first.

## Checked, and not

Checked in VICE on both machines: loading, making a netrunner, the dash, fights,
and saving, restarting and loading. On the 20 MHz one, also moving on to a job's
second room, and on 2026-12-28 the Sys-Op fight: all five of them, the stick,
`AUTORUN.SH`, the hold menu, winning and losing one on a job, and whole matches
from Training. On 2026-12-30, with the picture menus: every tab and most of the
pages behind them, a job with orders and on auto, pulling out, the ledger, and,
from the packed cartridge with only the stick, a new game, hiring, saving and
loading. On 2027-01-01, with the ghosts: a jolt, a duel, a dare refused and one
taken, beating the Sys-Op, being locked out, and both endings of the job.

Not checked:

- The ghosts, the picture menus, the packed cartridge and the things that go off on
  real hardware. (What came before has been played on a C64 Ultimate, from the
  cartridge.)
- NTSC.

## Left to do

- In a fight, two people standing close still cover each other's names.
- Load from the SD card straight into the REU through the Ultimate's command
  interface. For now the pages come off the disk image, or the Ultimate can be
  given `ghostwire.reu` to load first.
- Stock speed is too slow to enjoy. The machines without turbo need more work.
