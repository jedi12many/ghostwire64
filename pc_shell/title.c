/*
 * The two title screens. The design is drawn for a 640x400 web page; this is
 * the same picture at the game's 320x200, so some long lines are shortened or
 * split. app->tick counts 60 Hz frames and drives everything that moves.
 */
#include "title.h"

#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "sid_audio.h"
#ifdef GW_C64
#include "shell64.h"
#endif

#define BUILD_VERSION "0.3.1"

/* Menu geometry, also used for the mouse. */
#define PC_ITEM_X    24
#define PC_ITEM_W    272
#define PC_ITEM_Y    87
#define PC_ITEM_H    13
#define C64_ITEM_X   52
#define C64_ITEM_W   216
#define C64_ITEM_Y   126
#define C64_ITEM_H   9

static const char *item_name[TITLE_ITEMS] = {
    "NEW GAME", "LOAD GAME", "OPTIONS"
};
static const char *roman[] = { "", "I", "II", "III", "IV", "V" };
static const char *difficulty_name[DIFF_COUNT] = {
    "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
};
static const char *track_name[SID_TRACK_ALL] = {
    "NEON_DRIFT.SID", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID",
    "OFF", "COBALT_WALK.SID"
};

static void text_centered(int y, const char *s, int color)
{
    gfx_text((SCREEN_W - (int)strlen(s) * 8) / 2, y, s, color);
}

static void text_right(int right, int y, const char *s, int color)
{
    gfx_text(right - (int)strlen(s) * 8, y, s, color);
}

/* A centred line on its own black strip, clear of the city behind it. */
static void text_strip(int y, const char *s, int color)
{
    int w = (int)strlen(s) * 8;

    gfx_rect((SCREEN_W - w) / 2 - 2, y - 1, w + 4, 10, C_BLACK);
    text_centered(y, s, color);
}

static void frame(int x, int y, int w, int h, int t, int color)
{
    gfx_rect(x, y, w, t, color);
    gfx_rect(x, y + h - t, w, t, color);
    gfx_rect(x, y, t, h, color);
    gfx_rect(x + w - t, y, t, h, color);
}

/* 1234567 as "1,234,567". */
static void commas(char *out, size_t cap, uint32_t n)
{
    char digits[12];
    int len = snprintf(digits, sizeof digits, "%lu", (unsigned long)n);
    size_t at = 0;
    int i;

    for (i = 0; i < len && at + 2 < cap; ++i) {
        if (i && (len - i) % 3 == 0) {
            out[at++] = ',';
        }
        out[at++] = digits[i];
    }
    out[at] = 0;
}

/* --- version A: the PC shell ---------------------------------------------- */

static void horizon(void)
{
    int x, y;

    /* A glow that thickens toward the street, dithered. */
    for (y = 92; y < SCREEN_H; ++y) {
        int gap = 2 + (SCREEN_H - y) / 9;

        for (x = (y * 5) % gap; x < SCREEN_W; x += gap) {
            if (y % 2 == 0) {
                gfx_px(x, y, C_BLUE);
            }
        }
    }
}

static void skyline(void)
{
    static const struct {
        int x, w, h;
    } tower[9] = {
        { 6, 29, 68 },   { 38, 26, 92 },  { 67, 35, 56 },
        { 109, 22, 108 }, { 144, 32, 136 },          /* the Spire */
        { 182, 26, 84 },  { 214, 35, 64 }, { 256, 26, 100 },
        { 288, 29, 72 }
    };
    int i, x, y;

    for (i = 0; i < 9; ++i) {
        int top = SCREEN_H - tower[i].h;

        gfx_rect(tower[i].x, top, tower[i].w, tower[i].h, C_BLACK);
        frame(tower[i].x, top, tower[i].w, tower[i].h + 1, 1, C_BLUE);
        for (y = top + 5; y < SCREEN_H - 24; y += 7) {
            for (x = tower[i].x + 3; x < tower[i].x + tower[i].w - 4; x += 5) {
                if ((x + y + i) % 3 == 0) {
                    gfx_rect(x, y, 2, 3, i % 2 ? C_BROWN : C_BLUE);
                }
            }
        }
    }
}

/* The beacon on the Spire. */
static void beacon(uint32_t tick)
{
    gfx_rect(159, SCREEN_H - 136 - 6, 2, 6,
             (tick / 38) % 2 ? C_RED : C_LRED);
}

#ifdef GW_C64
/* The same rain, moved on from the last picture rather than worked out, and
 * not in front of the menu. */
static void rain(uint32_t tick)
{
    static uint16_t at[40];                  /* 256ths of a line            */
    static uint32_t last;
    static uint16_t past;                    /* tick / 4 % SCREEN_W         */
    const uint16_t round = (SCREEN_H + 15) * 256u;
    uint16_t speed = 384, base, x, step;
    uint8_t i, dt = (uint8_t)(tick - last), y, len = 4, third = 0;

    if (!at[1] || tick < last || tick - last > 15) {
        for (i = 0, base = 0; i < 40; ++i) {
            at[i] = base;
            base = base >= round - 61 * 256u ? base - (round - 61 * 256u)
                                             : base + 61 * 256u;
        }
        dt = 0;
        past = (uint16_t)(tick / 4 % SCREEN_W);
    } else {
        past = (uint16_t)(past + (uint8_t)((uint8_t)tick / 4 -
                                           (uint8_t)last / 4) % 64u);
        if (past >= SCREEN_W) {
            past -= SCREEN_W;
        }
    }
    last = tick;
    base = 13 + SCREEN_W - past;
    for (i = 0; i < 40; ++i) {
        step = speed * dt;
        at[i] = at[i] >= round - step ? at[i] - (round - step)
                                      : at[i] + step;
        x = base >= SCREEN_W ? base - SCREEN_W : base;
        y = (uint8_t)(at[i] >> 8);
        if (y >= 15) {
            y -= 15;
            if (x < 20 || x >= 300 || y >= 160 || y + len <= 81) {
                gfx_rect((int)x, y, 1, 4, third ? C_BLUE : C_DGREY);
                if (len > 4) {
                    gfx_rect((int)x - 1, y + 4, 1, len - 4,
                             third ? C_BLUE : C_DGREY);
                }
            }
        }
        base = x + 97;
        if ((speed += 53) >= 704) {
            speed -= 320;
        }
        if (++len == 9) {
            len = 4;
        }
        if (++third == 3) {
            third = 0;
        }
    }
}
#else
static void rain(uint32_t tick)
{
    uint32_t i;
    int k;

    for (i = 0; i < 40; ++i) {
        uint32_t speed = 384 + (i * 53) % 320;       /* 1.5 to 2.75 px */
        int y = (int)((i * 61 * 256 + tick * speed) / 256 % (SCREEN_H + 15)) -
                15;
        int x = (int)((i * 97 + 13 + SCREEN_W - tick / 4 % SCREEN_W) %
                      SCREEN_W);
        int len = 4 + (int)(i % 5);

        for (k = 0; k < len; ++k) {
            gfx_px(x - k / 4, y + k, i % 3 ? C_BLUE : C_DGREY);
        }
    }
}
#endif

/* The square-wave carrier along the bottom. */
static void carrier(uint32_t tick)
{
    const int step = 12, base = 170;
    int off = (int)(tick * 3 / 5 % (uint32_t)(step * 6));
    int x, last = -1;

    for (x = -step * 6; x < SCREEN_W + step; x += step) {
        int y = ((x + off) / step % 3 == 0) ? base + 4 : base - 3;
        int left = x - off;

        if (last >= 0 && y != last) {
            gfx_rect(left, y < last ? y : last, 1,
                     (y < last ? last - y : y - last) + 1, C_BROWN);
        }
        gfx_rect(left, y, step, 1, C_BROWN);
        last = y;
    }
}

static void pc_status(const HubApp *app, int selected, char *a, char *b,
                      size_t cap)
{
    char money[16];

    b[0] = 0;
    if (app->note[0]) {
        snprintf(a, cap, "> %s", app->note);
    } else if (selected == 0) {
        snprintf(a, cap, "> READY: INITIALIZE NEW SYNDICATE");
        snprintf(b, cap, "  IN THE DEAD DROP");
    } else if (selected == 1 && !app->has_save) {
        snprintf(a, cap, "> LOAD: NO SAVEGAME.DAT FOUND");
    } else if (selected == 1) {
        commas(money, sizeof money, app->save_nuyen);
        snprintf(a, cap, "> LOAD: RESTORE SAVEGAME.DAT");
        if (app->save_act > CAM_ARCS) {
            snprintf(b, cap, "  WON // " GLYPH_YEN "%s // CREW %u", money,
                     app->save_crew);
        } else {
            snprintf(b, cap, "  ARC %s // " GLYPH_YEN "%s // CREW %u",
                     roman[app->save_act], money, app->save_crew);
        }
    } else {
        snprintf(a, cap, "> OPTIONS: SOUND AND SCREEN");
        snprintf(b, cap, "  DIFFICULTY [%s]",
                 difficulty_name[app->difficulty]);
    }
}

/* What is always the same: the headline and the logo, over its shadow. */
static void headline(uint8_t shade)
{
    static const uint8_t white = C_WHITE, cyan = C_CYAN, yellow = C_YELLOW;

    gfx_text(4, 4, "NEW COBALT CITY // 2084", C_CYAN);
    text_right(316, 4, "BUILD " BUILD_VERSION " C99", C_LGREEN);
    gfx_rect(4, 14, 312, 1, C_LBLUE);

    gfx_rect(12, 19, 296, 13, C_RED);
    frame(12, 19, 296, 13, 1, C_LRED);
    text_centered(22, "UPLINK ESTABLISHED // CARRIER 64-KHZ", C_YELLOW);

    gfx_text_big(6, 40, "GHOSTWIRE//64", 3, &shade, 1);
    gfx_text_big(4, 38, "GHOSTWIRE", 3, &white, 1);
    gfx_text_big(4 + 9 * 24, 38, "//", 3, &cyan, 1);
    gfx_text_big(4 + 11 * 24, 38, "64", 3, &yellow, 1);

    text_strip(69, "TACTICAL SQUAD & SUBNET INFILTRATION", C_CYAN);
}

static void menu_box(const HubApp *app, int selected)
{
    char line_a[40], line_b[40], slot[24];
    int i;

    gfx_rect(20, 81, 280, 79, C_BLACK);
    frame(20, 81, 280, 79, 2, C_LBLUE);
    for (i = 0; i < TITLE_ITEMS; ++i) {
        int y = PC_ITEM_Y + i * PC_ITEM_H;
        int on = i == selected;
        const char *hint = "START RUN";

        if (i == 1) {
            if (!app->has_save) {
                hint = "SLOT 01 [EMPTY]";
            } else if (app->save_act > CAM_ARCS) {
                hint = "SLOT 01 [WON]";
            } else {
                snprintf(slot, sizeof slot, "SLOT 01 [ARC %s]",
                         roman[app->save_act]);
                hint = slot;
            }
        } else if (i == 2) {
            hint = "AUDIO / DIFF";
        }
        if (on) {
            gfx_rect(PC_ITEM_X, y, PC_ITEM_W, PC_ITEM_H - 1, C_BLUE);
            frame(PC_ITEM_X, y, PC_ITEM_W, PC_ITEM_H - 1, 1, C_YELLOW);
            gfx_text(PC_ITEM_X + 4, y + 2, ">", C_YELLOW);
        }
        gfx_text(PC_ITEM_X + 16, y + 2, item_name[i],
                 on ? C_WHITE : C_CYAN);
        text_right(PC_ITEM_X + PC_ITEM_W - 4, y + 2, hint,
                   on ? C_LGREEN : C_MGREY);
    }
    gfx_rect(26, 129, 268, 1, C_BLUE);
    pc_status(app, selected, line_a, line_b, sizeof line_a);
    gfx_text(26, 134, line_a, C_YELLOW);
    gfx_text(26, 145, line_b, C_YELLOW);

    snprintf(line_a, sizeof line_a, "SID ENGINE: 8580 [%s]",
             track_name[app->title_track]);
    text_strip(179, line_a, C_LGREY);
    text_strip(190, "[UP/DOWN] SELECT  [ENTER] EXEC", C_LGREY);
}

#ifdef GW_C64
/* The city and the logo are drawn once and kept, and so is the menu until it
 * changes. Then only what moves is left, and the rain falls behind the
 * lettering by keeping out of its cells. */
static void draw_pc(const HubApp *app, int selected, int fresh)
{
    if (fresh) {
        if (!gfx_recall(KEEP_CITY)) {
            horizon();
            skyline();
            headline(C_BLUE);
            gfx_keep(KEEP_CITY);
        }
        menu_box(app, selected);
        gfx_keep(KEEP_TITLE);
    } else {
        gfx_recall(KEEP_TITLE);
    }
    carrier(app->tick);
    gfx_polite = 1;
    beacon(app->tick);
    rain(app->tick);
    gfx_polite = 0;
}
#else
static void draw_pc(const HubApp *app, int selected, int fresh)
{
    static const uint8_t glow[4] = { C_BLUE, C_LBLUE, C_BLUE, C_BROWN };

    (void)fresh;
    horizon();
    skyline();
    beacon(app->tick);
    rain(app->tick);
    carrier(app->tick);
    headline(glow[app->tick / 48 % 4]);      /* a slowly pulsing shadow */
    menu_box(app, selected);
}
#endif

/* --- version B: the C64 itself -------------------------------------------- */

/* PETSCII blocks: # full, _ lower half, [ left half. */
static void blocks(int x, int y, const char *s, int color)
{
    for (; *s; ++s, x += 8) {
        if (*s == '#') {
            gfx_rect(x, y, 8, 8, color);
        } else if (*s == '_') {
            gfx_rect(x, y + 4, 8, 4, color);
        } else if (*s == '[') {
            gfx_rect(x, y, 4, 8, color);
        }
    }
}

static void draw_c64(const HubApp *app, int selected, int fresh)
{
    static const uint8_t bars[7] = {
        C_BLUE, C_LBLUE, C_CYAN, C_WHITE, C_YELLOW, C_PURPLE, C_BLUE
    };
    static const char *status[TITLE_ITEMS] = {
        "NEW SYNDICATE BOOT...", "LOAD \"SAVE\",8,1...",
        "CONFIG SID & DIFF..."
    };
    static const char *fkey[TITLE_ITEMS] = { "[F1]", "[F3]", "[F5]" };
    char line[32];
    const char *says = app->note[0] ? app->note : status[selected];
    int i;

    if (!fresh) {             /* only the cursor blinks */
        gfx_rect(260, 158, 6, 9, app->tick % 54 < 27 ? C_LBLUE : C_BLACK);
        return;
    }
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_LBLUE);
    gfx_rect(8, 8, SCREEN_W - 16, SCREEN_H - 16, C_BLUE);

    text_centered(11, "**** COMMODORE 64 BASIC V2 ****", C_LBLUE);
    text_centered(21, "64K RAM SYSTEM  38911 BASIC BYTES FREE", C_CYAN);
    text_centered(31, "REU 512K DETECTED // SID $D400 OK", C_LGREEN);

    gfx_rect(16, 45, 288, 4, C_CYAN);
    gfx_rect(8, 52, SCREEN_W - 16, 33, C_BLACK);
    gfx_rect(8, 52, SCREEN_W - 16, 2, C_CYAN);
    gfx_rect(8, 83, SCREEN_W - 16, 2, C_CYAN);
    gfx_text_big(64, 56, "GHOSTWIRE 64", 2, bars, 7);
    text_centered(74, "* NEW COBALT CITY 2084 *", C_YELLOW);

    blocks(8, 87, "  _#_     _##_     _#_    _###_    _#_", C_LBLUE);
    blocks(8, 95, "_###[ _#_######_ _###[ _#######_ _###[", C_LBLUE);

    gfx_rect(44, 106, 232, 64, C_BLACK);
    frame(44, 106, 232, 64, 2, C_YELLOW);
    text_centered(111, "== SELECT BOOT VECTOR ==", C_CYAN);
    gfx_rect(50, 122, 220, 1, C_BLUE);
    for (i = 0; i < TITLE_ITEMS; ++i) {
        int y = C64_ITEM_Y + i * C64_ITEM_H;
        int on = i == selected;

        if (on) {
            gfx_rect(C64_ITEM_X, y, C64_ITEM_W, C64_ITEM_H, C_LBLUE);
        }
        snprintf(line, sizeof line, "%s %d. %s", on ? ">" : " ", i + 1,
                 item_name[i]);
        gfx_text(C64_ITEM_X + 4, y + 1, line, on ? C_WHITE : C_CYAN);
        text_right(C64_ITEM_X + C64_ITEM_W - 4, y + 1, fkey[i],
                   on ? C_YELLOW : C_MGREY);
    }
    gfx_rect(50, 155, 220, 1, C_BLUE);
    gfx_text(52, 159, says, C_LGREEN);
    if (app->tick % 54 < 27) {
        gfx_rect(260, 158, 6, 9, C_LBLUE);
    }

    text_centered(173, "JOYSTICK PORT 2 OR [1-3]", C_YELLOW);
    text_centered(183, "(C) 1984-2084 DEAD DROP SOFT", C_YELLOW);
}

/* --- both ----------------------------------------------------------------- */

void title_draw(const HubApp *app, int selected, int fresh)
{
    if (app->title_style == TITLE_C64) {
        draw_c64(app, selected, fresh);
    } else {
        draw_pc(app, selected, fresh);
    }
}

int title_hit(const HubApp *app, int x, int y)
{
    int c64 = app->title_style == TITLE_C64;
    int left = c64 ? C64_ITEM_X : PC_ITEM_X;
    int width = c64 ? C64_ITEM_W : PC_ITEM_W;
    int top = c64 ? C64_ITEM_Y : PC_ITEM_Y;
    int height = c64 ? C64_ITEM_H : PC_ITEM_H;

    if (x < left || x >= left + width || y < top ||
        y >= top + height * TITLE_ITEMS) {
        return -1;
    }
    return (y - top) / height;
}
