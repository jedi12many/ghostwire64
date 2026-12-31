# The Commodore 64 build, included by the root Makefile. Needs cc65, Python and
# VICE's c1541.
#
# It is the PC's game: core/ and the screens in pc_shell/, compiled for the
# 6502 and cut into pages that live in a RAM expansion (see pager.py). Out come,
# in build/c64:
#   ghostwire.crt   everything as a cartridge, which starts far sooner. It
#                   needs the REU too, and a disk in the drive to save on
#   ghostwire.d81   everything, to run from a drive
#   ghostwire.prg   the program, and ghostwire.reu, the RAM expansion's
#                   contents, for a machine that can load those at once
#   ghostwire.cfg   the C64 Ultimate's settings for it. The Ultimate looks for
#                   one with the name of the disk it runs

C64      = build/c64
C64_SRCS = $(wildcard c64_shell/*.c c64_shell/*.s c64_shell/*.h c64_shell/*.py \
             core/*.c core/*.h pc_shell/*.c pc_shell/*.h bit_jumper/core/*.c \
             bit_jumper/core/*.h bit_jumper/pc_shell/*.c bit_jumper/pc_shell/*.h) \
           c64_shell/layout.txt
C1541   ?= c1541

.PHONY: c64 c64-run c64-fast c64-layout c64-stock c64-stock-run
c64: $(C64)/ghostwire.d81 $(C64)/ghostwire.crt $(C64)/ghostwire.cfg

$(C64)/ghostwire.cfg: c64_shell/ghostwire.cfg | $(C64)
	python -c "import shutil; shutil.copyfile('$<', '$@')"

$(C64):
	mkdir $(subst /,\,$(C64))

$(C64)/tiles.c: c64_shell/tiles.txt c64_shell/bar.txt \
              c64_shell/tiles.py | $(C64)
	python c64_shell/tiles.py $@

# The poses are the PC's.
$(C64)/duel.bin: c64_shell/duel_art.py pc_shell/duel_draw.c \
              c64_shell/stock/dashart.py bit_jumper/pc_shell/draw_pane.c | $(C64)
	python c64_shell/duel_art.py $@

$(C64)/ghostwire.prg: $(C64_SRCS) $(C64)/tiles.c $(C64)/duel.bin | $(C64)
	python c64_shell/pager.py build

# The number of page files changes with the size of the game.
$(C64)/ghostwire.d81: $(C64)/ghostwire.prg
	python c64_shell/mkdisk.py $(C1541) $(C64)

$(C64)/ghostwire.crt: $(C64)/ghostwire.prg c64_shell/mkcart.py \
                      c64_shell/bootcart.s
	python c64_shell/mkcart.py $(C64)

# VICE has no Ultimate. x64sc is a C64 with a 16MB REU and no turbo: right,
# but slow. xscpu64 has a 20MHz SuperCPU, the nearest thing to the turbo.
# The stick in port 2 is the numeric keypad.
VICE_C64 = -reu -reusize 16384 -drive8type 1581 +drive8truedrive \
           -trapdevice8 -joydev2 1 -autostart $(C64)/ghostwire.d81
c64-run: $(C64)/ghostwire.d81
	x64sc $(VICE_C64)
c64-fast: $(C64)/ghostwire.d81
	xscpu64 $(VICE_C64)

# A trial: the Sys-Op fight and Backdoor Dash for a C64 with no REU and no turbo.
c64-stock: $(C64)/ghoststock.crt
$(C64)/ghoststock.crt: $(wildcard c64_shell/stock/*) $(C64)/duel.bin \
                       core/duel.c core/duel.h bit_jumper/core/sid_audio.c \
                       bit_jumper/core/bit_jumper_core.c \
                       bit_jumper/pc_shell/draw_pane.c
	python c64_shell/stock/mkstock.py $(C64)
c64-stock-run: $(C64)/ghoststock.crt
	x64sc -joydev2 1 -cartcrt $(C64)/ghoststock.crt

# Which functions share a page, worked out again from a recording of the game
# playing itself. Worth doing after a change that adds or moves much code.
PROFILE  = -std=c99 -DGW_C64 -Icore -Ibit_jumper/core -Ipc_shell \
           -Ibit_jumper/pc_shell -Ic64_shell
PLAYED   = $(wildcard core/*.c) pc_shell/hub_ui.c pc_shell/hub_tiles.c \
           pc_shell/card.c pc_shell/mission_ui.c pc_shell/mission_card.c \
           pc_shell/mission_draw.c pc_shell/duel_draw.c pc_shell/scene.c \
           pc_shell/deaddrop.c \
           pc_shell/garage.c pc_shell/hud.c pc_shell/portrait.c pc_shell/title.c \
           bit_jumper/core/bit_jumper_core.c bit_jumper/core/sid_audio.c \
           bit_jumper/pc_shell/draw_pane.c c64_shell/draw64.c \
           c64_shell/duel64.c c64_shell/dash64.c $(C64)/tiles.c
c64-layout: $(C64)/tiles.c $(C64)/duel.bin | $(C64)
	$(CC) $(PROFILE) -O2 -c -o $(C64)/psave.o pc_shell/savefile.c
	$(CC) $(PROFILE) -O0 -g -finstrument-functions -w -o $(C64)/profile.exe \
	    c64_shell/profile.c $(PLAYED) $(C64)/psave.o
	$(CC) -std=c99 -O2 -o $(C64)/place.exe c64_shell/place.c
	$(C64)/profile.exe $(C64)/profile.bin
	python c64_shell/pager.py layout $(C64)/profile.bin
