# Campaign layer (Phase 2). The Backdoor Dash minigame has its own Makefile in
# bit_jumper/.
#
#   make run        The Dead Drop hub (build Raylib first: see bit_jumper/)
#   make debug      the same, with F5 win job, F6 cash, F7 Street Cred
#   make balance    mission win rates by security level
#   make campaign   a bot plays whole campaigns on every difficulty
#   make test       generator, campaign, hub, save and mission tests
#   make web        the browser version, in build/web (see README)
#   make contracts  print ten sample contracts
#   make check6502  compile for the C64 and compare PC runs with sim65
#   make clean

CC      = gcc
BJ      = bit_jumper/core
CFLAGS  = -std=c99 -Wall -Wextra -O2 -Icore -I$(BJ) -Ipc_shell -I$(GFXDIR)
RAYLIB  = bit_jumper/third_party/raylib/raylib-6.2_win64_mingw-w64
LDLIBS  = -L$(RAYLIB)/lib -lraylib -lopengl32 -lgdi32 -lwinmm -static
GFXDIR  = bit_jumper/pc_shell
CC65    = cl65 -t c64 -O -W error -Icore -I$(BJ) -c
SIM65   = cl65 -t sim6502 -O -Icore -I$(BJ)
# The mission comparison has outgrown the 64K a plain 6502 build takes: the
# smaller 65C02 code, static locals as on the C64, no saves (those are in the
# campaign comparison) and nobody giving the crew orders (those have one of
# their own), still fit.
SIM65_TIGHT = cl65 -t sim65c02 -O -Cl -DGW_NO_SAVES -Icore -I$(BJ) \
              -Wl -D,__STACKSIZE__=0x180

PROCGEN  = core/procgen.c
CAMPAIGN = core/campaign.c $(BJ)/bit_jumper_core.c
HUB      = core/hub.c core/story.c core/risk.c core/reels.c
MISSION  = core/mission.c core/duel.c core/sysop.c core/field.c core/story_maps.c
# The rules as the mission comparison builds them: see trace_deck_stub.c.
TRACE_MISSION = $(PROCGEN) core/campaign.c core/hub.c core/mission.c \
                core/field.c core/story_maps.c tests/trace_deck_stub.c tests/trace_story_stub.c \
                tests/trace_mission.c
# And with the crew under orders, which is a comparison of its own.
TRACE_ORDERS = $(PROCGEN) core/campaign.c core/mission.c core/field.c \
               core/story_maps.c tests/trace_deck_stub.c tests/trace_story_stub.c \
               tests/trace_shop_stub.c tests/trace_orders.c
SCREENS  = pc_shell/hub_ui.c pc_shell/mission_ui.c pc_shell/mission_draw.c pc_shell/mission_card.c pc_shell/card.c pc_shell/hub_tiles.c pc_shell/duel_draw.c pc_shell/scene.c pc_shell/deaddrop.c pc_shell/cutscene.c pc_shell/cut_art.c pc_shell/garage.c pc_shell/hud.c pc_shell/portrait.c pc_shell/title.c \
           pc_shell/savefile.c $(GFXDIR)/gfx.c $(GFXDIR)/draw_pane.c \
           $(GFXDIR)/draw_ui.c $(BJ)/sid_audio.c $(MISSION) core/talk.c
SOUND    = $(GFXDIR)/sid_synth.c
HEADERS  = core/reels.h pc_shell/cutscene.h pc_shell/card.h pc_shell/hub_tiles.h pc_shell/mission_card.h pc_shell/hud.h pc_shell/garage.h pc_shell/scene.h pc_shell/portrait.h pc_shell/crt.h core/procgen.h core/campaign.h core/hub.h core/mission.h core/duel.h core/field.h pc_shell/duel_draw.h \
           $(BJ)/bit_jumper_core.h $(BJ)/ui_state.h $(GFXDIR)/shell.h \
           pc_shell/mission_ui.h pc_shell/ui_keys.h \
           pc_shell/savefile.h pc_shell/hub_ui.h pc_shell/title.h $(GFXDIR)/gfx.h \
           $(BJ)/sid_audio.h $(GFXDIR)/sid_synth.h

.PHONY: all web run debug test balance campaign contracts check6502 clean

all: build/deaddrop.exe

build:
	mkdir build

build/test_procgen.exe: $(PROCGEN) tests/test_procgen.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(PROCGEN) tests/test_procgen.c -o $@

build/test_campaign.exe: $(CAMPAIGN) pc_shell/savefile.c tests/test_campaign.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(CAMPAIGN) pc_shell/savefile.c tests/test_campaign.c -o $@

build/test_mission.exe: $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/test_mission.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/test_mission.c -o $@

build/test_duel.exe: core/duel.c tests/test_duel.c $(HEADERS) | build
	$(CC) $(CFLAGS) core/duel.c tests/test_duel.c -o $@

build/test_hub.exe: $(PROCGEN) $(CAMPAIGN) $(HUB) $(SCREENS) tests/test_hub.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(PROCGEN) $(CAMPAIGN) $(HUB) $(SCREENS) tests/test_hub.c -o $@

build/deaddrop.exe: $(PROCGEN) $(CAMPAIGN) $(HUB) $(SCREENS) $(SOUND) pc_shell/crt.c pc_shell/hub_main.c $(HEADERS) | build
	$(CC) $(CFLAGS) -I$(RAYLIB)/include $(PROCGEN) $(CAMPAIGN) $(HUB) $(SCREENS) $(SOUND) pc_shell/crt.c pc_shell/hub_main.c -o $@ $(LDLIBS)

# The browser version. EMCC is Emscripten's compiler.
EMCC    = emcc
RAYWEB  = bit_jumper/third_party/raylib/raylib-6.2_webassembly
WEBID  := $(shell git rev-parse --short HEAD)
WEBSRC  = $(PROCGEN) $(CAMPAIGN) $(HUB) $(SCREENS) $(SOUND) pc_shell/crt.c \
          pc_shell/web.c pc_shell/hub_main.c

web: build/web/index.html

build/web: | build
	mkdir "build/web"

build/web/index.html: $(WEBSRC) $(HEADERS) pc_shell/web.h web/shell.html | build/web
	$(EMCC) $(CFLAGS) -DPLATFORM_WEB -DGW_BUILD=$(WEBID) -I$(RAYWEB)/include \
	  $(WEBSRC) $(RAYWEB)/lib/libraylib.web.a -o $@ --shell-file web/shell.html \
	  -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 \
	  -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB -sENVIRONMENT=web -sEXPORTED_RUNTIME_METHODS=HEAPF32

run: build/deaddrop.exe
	$(CURDIR)/build/deaddrop.exe

debug: build/deaddrop.exe
	$(CURDIR)/build/deaddrop.exe --debug

build/contracts.exe: $(PROCGEN) tools/contracts.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(PROCGEN) tools/contracts.c -o $@

# The rules without the ghosts, as the C64 has them.
build/test_rounds.exe: $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/test_mission.c $(HEADERS) | build
	$(CC) $(CFLAGS) -DGW_NO_GHOSTS $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/test_mission.c -o $@

build/playthrough.exe: $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/playthrough.c tests/test_mission.c $(HEADERS) | build
	$(CC) $(CFLAGS) $(PROCGEN) $(CAMPAIGN) $(HUB) $(MISSION) tests/playthrough.c -o $@

test: build/test_procgen.exe build/test_duel.exe build/test_campaign.exe build/test_hub.exe \
      build/test_mission.exe build/test_rounds.exe build/playthrough.exe
	$(CURDIR)/build/test_procgen.exe
	$(CURDIR)/build/test_campaign.exe
	$(CURDIR)/build/test_duel.exe
	$(CURDIR)/build/test_hub.exe
	$(CURDIR)/build/test_mission.exe
	$(CURDIR)/build/test_rounds.exe
	$(CURDIR)/build/playthrough.exe

campaign: build/playthrough.exe
	$(CURDIR)/build/playthrough.exe --report

balance: build/test_mission.exe
	$(CURDIR)/build/test_mission.exe --balance

contracts: build/contracts.exe
	$(CURDIR)/build/contracts.exe

check6502: | build
	$(CC65) -o build/procgen.c64.o core/procgen.c
	$(CC65) -o build/campaign.c64.o core/campaign.c
	$(CC65) -o build/hub.c64.o core/hub.c
	$(CC65) -o build/story.c64.o core/story.c
	$(CC65) -o build/risk.c64.o core/risk.c
	$(CC65) -o build/talk.c64.o core/talk.c
	$(CC) $(CFLAGS) $(PROCGEN) tests/trace_procgen.c -o build/trace_procgen.exe
	"$(CURDIR)/build/trace_procgen.exe" > build/procgen_pc.txt
	$(SIM65) -o build/trace_procgen.sim65 $(PROCGEN) tests/trace_procgen.c
	sim65 build/trace_procgen.sim65 > build/procgen_6502.txt
	git diff --no-index --ignore-space-at-eol build/procgen_pc.txt build/procgen_6502.txt
	$(CC) $(CFLAGS) $(CAMPAIGN) tests/trace_campaign.c -o build/trace_campaign.exe
	"$(CURDIR)/build/trace_campaign.exe" > build/campaign_pc.txt
	$(SIM65) -o build/trace_campaign.sim65 $(CAMPAIGN) tests/trace_campaign.c
	sim65 build/trace_campaign.sim65 > build/campaign_6502.txt
	git diff --no-index --ignore-space-at-eol build/campaign_pc.txt build/campaign_6502.txt
	$(CC) $(CFLAGS) $(PROCGEN) $(CAMPAIGN) $(HUB) tests/trace_hub.c -o build/trace_hub.exe
	"$(CURDIR)/build/trace_hub.exe" > build/hub_pc.txt
	$(SIM65) -o build/trace_hub.sim65 $(PROCGEN) $(CAMPAIGN) $(HUB) tests/trace_hub.c
	sim65 build/trace_hub.sim65 > build/hub_6502.txt
	git diff --no-index --ignore-space-at-eol build/hub_pc.txt build/hub_6502.txt
	$(CC65) -o build/mission.c64.o core/mission.c
	$(CC65) -o build/field.c64.o core/field.c
	$(CC65) -o build/story_maps.c64.o core/story_maps.c
	$(CC65) -o build/sysop.c64.o core/sysop.c
	$(CC65) -o build/duel.c64.o core/duel.c
	$(CC) $(CFLAGS) core/duel.c tests/trace_duel.c -o build/trace_duel.exe
	"$(CURDIR)/build/trace_duel.exe" > build/duel_pc.txt
	$(SIM65) -o build/trace_duel.sim65 core/duel.c tests/trace_duel.c
	sim65 build/trace_duel.sim65 > build/duel_6502.txt
	git diff --no-index --ignore-space-at-eol build/duel_pc.txt build/duel_6502.txt
	$(CC) $(CFLAGS) -DGW_NO_GHOSTS $(TRACE_MISSION) -o build/trace_mission.exe
	"$(CURDIR)/build/trace_mission.exe" > build/mission_pc.txt
	$(SIM65_TIGHT) -DGW_NO_ORDERS -o build/trace_mission.sim65 $(TRACE_MISSION)
	sim65 build/trace_mission.sim65 > build/mission_6502.txt
	git diff --no-index --ignore-space-at-eol build/mission_pc.txt build/mission_6502.txt
	$(CC) $(CFLAGS) -DGW_NO_GHOSTS $(TRACE_ORDERS) -o build/trace_orders.exe
	"$(CURDIR)/build/trace_orders.exe" > build/orders_pc.txt
	$(SIM65_TIGHT) -o build/trace_orders.sim65 $(TRACE_ORDERS)
	sim65 build/trace_orders.sim65 > build/orders_6502.txt
	git diff --no-index --ignore-space-at-eol build/orders_pc.txt build/orders_6502.txt
	@echo PC and 6502 runs match

clean:
	git clean -fdX -- build

include c64_shell/build.mk
