/* The C64's main loop: hub_main.c's job, for a real one. */
#include <string.h>
#include <stdio.h>

#include "gfx.h"
#include "hub_ui.h"
#include "shell64.h"
#include "sid_audio.h"

#define VIC(r) (*(volatile uint8_t *)(0xD000 + (r)))
#define SAVE_NAME "GHOSTSAVE"
#define CHUNK 0x4000u            /* the pages come off the disk 16K at once */
#define NONE 0xFF
#define MAX_CATCH_UP 15          /* ticks to a picture, at most             */

static HubApp app;
uint8_t sid_flags;

/* pager.py puts the build's own mark here and at the start of the REU's
 * image, so that a program never runs with another build's pages. */
static const char stamp[9] = "GWSTAMP!";

/* By matrix code, column * 8 + row; the stick is 64 and on. */
static const char key_char[64] = {
    0, 0, 0, 0, 0, 0, 0, 0,
    '3', 'W', 'A', '4', 'Z', 'S', 'E', 0,
    '5', 'R', 'D', '6', 'C', 'F', 'T', 'X',
    '7', 'Y', 'G', '8', 'B', 'H', 'U', 'V',
    '9', 'I', 'J', '0', 'M', 'K', 'O', 'N',
    '+', 'P', 'L', '-', '.', ':', '@', ',',
    0, '*', ';', 0, 0, '=', 0, '/',
    '1', 0, 0, '2', ' ', 0, 'Q', 0
};

static uint8_t shifted(void)
{
    return (uint8_t)((keys_down[1] & 0x80) | (keys_down[6] & 0x10));
}

/* The minigame's idea of a key, or 0. */
static uint8_t pad_bit(uint8_t code)
{
    switch (code) {
    case 9:  case 64: return BJ_IN_UP;
    case 13: case 65: return BJ_IN_DOWN;
    case 10: case 66: return BJ_IN_LEFT;
    case 18: case 67: return BJ_IN_RIGHT;
    case 7:  return shifted() ? BJ_IN_UP : BJ_IN_DOWN;
    case 2:  return shifted() ? BJ_IN_LEFT : BJ_IN_RIGHT;
    case 1:  case 21: case 60: case 68: return BJ_IN_FIRE;
    case 57: case 63: return BJ_IN_ABORT;
    default: return 0;
    }
}

static void read_held(void)
{
    uint8_t i, bits, code;

    app.pad_held = 0;
    for (i = 0; i < 5; ++i) {
        if (stick_down & (1 << i)) {
            app.pad_held |= pad_bit((uint8_t)(64 + i));
        }
    }
    for (i = 0; i < 8; ++i) {
        code = (uint8_t)(i << 3);
        for (bits = keys_down[i]; bits; bits >>= 1, ++code) {
            if (bits & 1) {
                app.pad_held |= pad_bit(code);
            }
        }
    }
}

static void press(uint8_t code)
{
    uint8_t shift = shifted(), ui = UI_CHAR;
    char ch = 0;

    switch (code) {
    case 0:  ui = UI_ERASE; break;
    case 1:  case 68: ui = UI_OK; break;
    case 2:  ui = shift ? UI_LEFT : UI_RIGHT; break;
    case 7:  ui = shift ? UI_UP : UI_DOWN; break;
    case 57: case 63: ui = UI_BACK; break;
    case 64: ui = UI_UP; break;
    case 65: ui = UI_DOWN; break;
    case 66: ui = UI_LEFT; break;
    case 67: ui = UI_RIGHT; break;
    case 4:  ch = app.screen == SCR_TITLE ? '1' : 0; break;
    case 5:  ch = app.screen == SCR_TITLE ? '2' : 0; break;
    case 6:
        if (app.screen == SCR_TITLE) {
            ch = '3';
        } else {
            ui = UI_PREV_TAB;
        }
        break;
    case 3:
        if (app.screen == SCR_TITLE) {
            ch = '4';
        } else {
            ui = UI_NEXT_TAB;
        }
        break;
    default: ch = code < 64 ? key_char[code] : 0; break;
    }
    if (ui != UI_CHAR || ch) {
        hub_ui_key(&app, ui, ch);
    }
}

static void read_keys(void)
{
    static uint8_t queue[16];
    uint8_t n, i;

    __asm__("sei");
    n = key_in;
    for (i = 0; i < n; ++i) {
        queue[i] = key_queue[i];
    }
    key_in = 0;
    __asm__("cli");
    for (i = 0; i < n; ++i) {
        app.pad_tapped |= pad_bit(queue[i]);
        press(queue[i]);
    }
    read_held();
}

/* As in hub_main.c. */
static uint8_t wanted_track(void)
{
    if (app.screen != SCR_MISSION) {
        return app.title_track;
    }
    return mission_ui_hacking(&app.mission) ? app.c.deck.sid_track
                                            : BJ_SID_SFX_ONLY;
}

static void picture_on(void)
{
    uint8_t i;

    gfx_noclip();
    /* show() writes only what is new, by what the CPU reads. A SuperCPU reads
     * its own copy, so clear what the VIC sees outright, once. */
    memset((void *)0x5C00, 0, 1000);
    memset((void *)0x6000, 0, 8000);
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_BLACK);
    show();
    *(volatile uint8_t *)0xDD02 |= 3;
    *(volatile uint8_t *)0xDD00 = (uint8_t)
        ((*(volatile uint8_t *)0xDD00 & 0xFC) | 2);      /* $4000-$7FFF */
    VIC(0x18) = 0x78;                    /* colours $5C00, bits $6000 */
    VIC(0x15) = 0;
    for (i = 0; i < 8; ++i) {            /* sprites: $7F40 and $5AC0 */
        ((volatile uint8_t *)0x5FF8)[i] = (uint8_t)(i < 3 ? 0xFD + i
                                                          : 0x6B - 3 + i);
    }
    VIC(0x10) = 0;
    VIC(0x17) = 0;
    VIC(0x1B) = 0;
    VIC(0x1D) = 0;
    VIC(0x25) = C_BLACK;
    VIC(0x26) = C_WHITE;
    VIC(0x16) = 0xC8;
    VIC(0x20) = 0;
    VIC(0x21) = 0;
    VIC(0x11) = 0x3B;
}

static void stop(const char *why)
{
    gfx_cells(1, 14, why, C_LRED, C_BLACK);
    show();
    for (;;) {
    }
}

/* Runs first, once, and is then written over with variables (see INIT in
 * pager.py). Get the pages into the REU, unless they are there already: from
 * the last run, or because the Ultimate loaded the image. */
void load_pages(void)
{
    static char mark[8], name[8];
    static char line[40];
    uint8_t i;

    disk_device = *(uint8_t *)0x00BA;
    if (disk_device < 8 || disk_device > 30) {
        disk_device = 8;
    }
    picture_on();
    if (!reu_size_ok()) {
        stop("THIS NEEDS A 512K REU OR LARGER.");
    }
    reu_get(mark, 0, 8);
    if (!memcmp(mark, stamp, 8)) {
        return;
    }
    gfx_cells(1, 10, "GHOSTWIRE // 64", C_CYAN, C_BLACK);
    for (i = 0; i < chunk_count; ++i) {
        sprintf(line, "JACKING IN... %u OF %u ", i + 1, chunk_count);
        gfx_cells(1, 12, line, C_LGREEN, C_BLACK);
        show();
        sprintf(name, "GW%02u", i);
        if (!disk_load(name, (void *)0x8000)) {
            stop("A FILE IS MISSING. RESET TO RETRY.");
        }
        reu_put((void *)0x8000, (unsigned)i * (CHUNK / 256), CHUNK);
    }
    reu_get(mark, 0, 8);
    if (memcmp(mark, stamp, 8)) {
        stop("THE FILES ARE FROM ANOTHER BUILD.");
    }
}

int main(void)
{
    uint8_t playing = BJ_SID_SFX_ONLY, last, n, track;

    sid_audio_init(BJ_SID_SFX_ONLY);
    irq_start();
    hub_ui_init(&app, SAVE_NAME, 1);
    last = ticks;
    for (;;) {
        read_keys();
        if (app.quit) {
            reboot();
        }
        n = (uint8_t)(ticks - last);
        last = (uint8_t)(last + n);
        if (n > MAX_CATCH_UP) {
            n = MAX_CATCH_UP;
        }
        for (; n; --n) {
            hub_ui_tick(&app);
        }
        /* The dice for a new game come from how long it took to start one. */
        ++app.new_seed;
        track = wanted_track();
        if (track != playing) {
            __asm__("sei");
            sid_audio_set_track(track);
            __asm__("cli");
            playing = track;
        }
        VIC(0x20) = hub_ui_border(&app);
        hub_ui_draw(&app);
        show();
    }
}
