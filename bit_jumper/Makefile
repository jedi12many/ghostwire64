# BACKDOOR DASH (bit_jumper). Needs gcc and make (MinGW-w64). "make check6502" also needs cc65.
#
#   make            build build/bitjumper.exe
#   make run        build and play
#   make test       core tests
#   make check6502  compile the core for the C64 and compare a PC run with a
#                   6502 run in cc65's simulator
#   make clean

CC      = gcc
RAYLIB  = third_party/raylib/raylib-6.2_win64_mingw-w64
CFLAGS  = -std=c99 -Wall -Wextra -O2 -Icore -Ipc_shell
LDLIBS  = -L$(RAYLIB)/lib -lraylib -lopengl32 -lgdi32 -lwinmm -static

CORE    = core/bit_jumper_core.c core/sid_audio.c
SHELL_C = pc_shell/main_pc.c pc_shell/draw_pane.c pc_shell/draw_ui.c \
          pc_shell/gfx.c pc_shell/sid_synth.c
HEADERS = core/bit_jumper_core.h core/sid_audio.h core/ui_state.h \
          pc_shell/gfx.h pc_shell/shell.h pc_shell/sid_synth.h

.PHONY: all run test check6502 clean

all: build/bitjumper.exe

build:
	mkdir build

build/bitjumper.exe: $(CORE) $(SHELL_C) $(HEADERS) | build
	$(CC) $(CFLAGS) -I$(RAYLIB)/include $(CORE) $(SHELL_C) -o $@ $(LDLIBS)

run: build/bitjumper.exe
	$(CURDIR)/build/bitjumper.exe

TESTS   = tests/test_core.c tests/test_audio.c pc_shell/sid_synth.c

build/test_core.exe: $(CORE) $(TESTS) $(HEADERS) | build
	$(CC) $(CFLAGS) $(CORE) $(TESTS) -o $@

test: build/test_core.exe
	$(CURDIR)/build/test_core.exe

check6502: | build
	cl65 -t c64 -O -W error -Icore -c -o build/bit_jumper_core.c64.o core/bit_jumper_core.c
	cl65 -t c64 -O -W error -Icore -c -o build/sid_audio.c64.o core/sid_audio.c
	$(CC) $(CFLAGS) $(CORE) tests/trace.c -o build/trace.exe
	"$(CURDIR)/build/trace.exe" > build/trace_pc.txt
	cl65 -t sim6502 -O -Icore -o build/trace.sim65 $(CORE) tests/trace.c
	sim65 build/trace.sim65 > build/trace_6502.txt
	git diff --no-index --ignore-space-at-eol build/trace_pc.txt build/trace_6502.txt
	@echo PC and 6502 runs match

clean:
	git clean -fdX -- build
