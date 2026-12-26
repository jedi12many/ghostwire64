# The Commodore 64 build, included by the root Makefile.
#
# The program, its three overlays and the images made of them land in
# build/c64. Needs cc65 (cl65); the cartridge packer needs gcc.

C64      = build/c64
CL65     = cl65 -t c64 -g -W error -Icore -Ibit_jumper/core -Ic64_shell -DGW_OVERLAYS
# -O with static locals is the smallest cc65 makes. Bit Jumper's tick has to
# fit in a frame, so the deck gets the faster code.
SMALL    = -O -Cl
DECKFLAGS = -Oirs -Cl
# Variables go under the KERNAL, except main.c's, which the KERNAL reads.
HIGH     = --bss-name HIBSS

C64_OVL1 = --code-name OVERLAY1 --rodata-name OVERLAY1
C64_OVL2 = --code-name OVERLAY2 --rodata-name OVERLAY2
C64_OVL3 = --code-name OVERLAY3 --rodata-name OVERLAY3
C64_OVL4 = --code-name OVERLAY4 --rodata-name OVERLAY4

C64_HDRS = c64_shell/shell64.h c64_shell/deck.h core/campaign.h core/procgen.h \
           core/hub.h core/mission.h core/field.h bit_jumper/core/bit_jumper_core.h \
           bit_jumper/core/sid_audio.h

C64_OBJS = $(addprefix $(C64)/, main.o globals.o end_screens.o sprites.o irq.o cart.o sid_audio.o \
             procgen.o campaign.o story.o hub_screens.o hub.o job_screens.o \
             mission.o field.o story_maps.o deck_screens.o bit_jumper_core.o)

$(C64): | build
	mkdir $(subst /,\,$(C64))

$(C64)/main.o: c64_shell/main.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) -c -o $@ $<
$(C64)/globals.o: c64_shell/globals.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) -c -o $@ $<
$(C64)/end_screens.o: c64_shell/end_screens.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL4) -c -o $@ $<
$(C64)/sprites.o: c64_shell/sprites.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) -c -o $@ $<
$(C64)/irq.o: c64_shell/irq.s | $(C64)
	$(CL65) -c -o $@ $<
$(C64)/cart.o: c64_shell/cart.s | $(C64)
	$(CL65) -c -o $@ $<
$(C64)/sid_audio.o: bit_jumper/core/sid_audio.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) -c -o $@ $<
$(C64)/procgen.o: core/procgen.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) -c -o $@ $<
$(C64)/campaign.o: core/campaign.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) -c -o $@ $<
$(C64)/story.o: core/story.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) -c -o $@ $<
$(C64)/hub_screens.o: c64_shell/hub_screens.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL1) -c -o $@ $<
$(C64)/hub.o: core/hub.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL1) -c -o $@ $<
$(C64)/job_screens.o: c64_shell/job_screens.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL2) -c -o $@ $<
$(C64)/mission.o: core/mission.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL2) -c -o $@ $<
$(C64)/field.o: core/field.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL2) -c -o $@ $<
$(C64)/story_maps.o: core/story_maps.c $(C64_HDRS) | $(C64)
	$(CL65) $(SMALL) $(HIGH) $(C64_OVL2) -c -o $@ $<
$(C64)/deck_screens.o: c64_shell/deck_screens.c $(C64_HDRS) | $(C64)
	$(CL65) $(DECKFLAGS) $(HIGH) $(C64_OVL3) -c -o $@ $<
$(C64)/bit_jumper_core.o: bit_jumper/core/bit_jumper_core.c $(C64_HDRS) | $(C64)
	$(CL65) $(DECKFLAGS) $(HIGH) $(C64_OVL3) -c -o $@ $<

# The link writes the program and, beside it, one file per overlay.
$(C64)/ghostwire.prg: $(C64_OBJS) c64_shell/ghostwire.cfg
	cl65 -t c64 -C c64_shell/ghostwire.cfg -m $(C64)/ghostwire.map \
	    -Wl --dbgfile,$(C64)/ghostwire.dbg -o $@ $(C64_OBJS)

# Nothing may point into an overlay that is not loaded. Run after a change
# that moves code or data between files.
.PHONY: c64-check
c64-check: $(C64)/ghostwire.prg
	python c64_shell/check_overlays.py $(C64)/ghostwire.dbg

# The disk: the program first, so LOAD"*",8,1 finds it, then the overlays.
C1541   ?= c1541
$(C64)/ghostwire.d64: $(C64)/ghostwire.prg
	$(C1541) -format "ghostwire,64" d64 $@ \
	    -write $(C64)/ghostwire.prg ghostwire \
	    -write $(C64)/ghostwire.prg.1 ovl.hub \
	    -write $(C64)/ghostwire.prg.2 ovl.job \
	    -write $(C64)/ghostwire.prg.3 ovl.deck \
	    -write $(C64)/ghostwire.prg.4 ovl.end > $(C64)/c1541.txt

# The cartridge: the same program and overlays in Magic Desk banks. It still
# saves to a disk in drive 8.
$(C64)/boot.bin: c64_shell/boot.s c64_shell/boot.cfg | $(C64)
	ca65 -o $(C64)/boot.o $<
	ld65 -C c64_shell/boot.cfg -o $@ $(C64)/boot.o
$(C64)/mkcrt.exe: c64_shell/mkcrt.c | $(C64)
	$(CC) -std=c99 -Wall -Wextra -O2 -o $@ $<
$(C64)/ghostwire.crt: $(C64)/mkcrt.exe $(C64)/boot.bin $(C64)/ghostwire.prg
	$(C64)/mkcrt.exe $@ $(C64)/boot.bin $(C64)/ghostwire.prg \
	    $(C64)/ghostwire.prg.1 $(C64)/ghostwire.prg.2 \
	    $(C64)/ghostwire.prg.3 $(C64)/ghostwire.prg.4

.PHONY: c64 c64-run c64-cart
c64: $(C64)/ghostwire.d64 $(C64)/ghostwire.crt

# True drive emulation is slow to load; these switch it off.
X64     ?= x64sc
c64-run: $(C64)/ghostwire.d64
	$(X64) +drive8truedrive -trapdevice8 -joydev2 1 -autostart $(C64)/ghostwire.d64
c64-cart: $(C64)/ghostwire.d64 $(C64)/ghostwire.crt
	$(X64) -joydev2 1 -8 $(C64)/ghostwire.d64 -cartcrt $(C64)/ghostwire.crt
