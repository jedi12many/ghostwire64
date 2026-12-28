/* The hub's picture. See deaddrop.h. */
#include "deaddrop.h"

#include <stdint.h>

#include "gfx.h"
#ifdef GW_C64
#include <string.h>

#include "shell64.h"
#include "tiles.h"
#endif

static int ox, oy;                              /* top left of the picture  */

static void box(int x, int y, int w, int h, int color)
{
    gfx_rect(ox + x, oy + y, w, h, color);
}

static void px(int x, int y, int color)
{
    gfx_px(ox + x, oy + y, color);
}

#ifndef GW_C64                   /* there the picture is bar.txt */
/* Old brick, mostly in the dark. */
static void wall(void)
{
    int x, y;

    box(0, 0, DEADDROP_W, DEADDROP_TALL, C_BLACK);
    for (y = 3; y < 46; y += 4) {
        for (x = (y / 4 & 1) * 6; x < DEADDROP_W; x += 12) {
            box(x, y, 7, 1, C_BROWN);
        }
    }
}

/* The city through the glass. */
static void window(void)
{
    static const uint8_t tower[6][3] = {       /* x, width, top */
        { 4, 9, 18 }, { 13, 7, 9 }, { 20, 10, 23 }, { 30, 8, 13 },
        { 38, 9, 20 }, { 47, 5, 16 }
    };
    int i, x, y;

    box(3, 3, 50, 38, C_BLUE);
    box(3, 31, 50, 10, C_PURPLE);               /* glow off the street      */
    for (i = 0; i < 6; ++i) {
        x = tower[i][0];
        y = tower[i][2];
        box(x, y, tower[i][1] - 1, 41 - y, C_BLACK);
        for (y += 2; y < 38; y += 3) {
            if ((x + y) % 5 < 3) {
                px(x + 1 + (y % 3), y, (i + y) & 1 ? C_YELLOW : C_CYAN);
            }
        }
    }
    box(31, 16, 5, 9, C_PURPLE);                /* a hoarding               */
    box(32, 18, 3, 1, C_WHITE);
    box(32, 21, 3, 1, C_LRED);
    box(2, 2, 52, 1, C_MGREY);                  /* the frame                */
    box(2, 41, 52, 2, C_MGREY);
    box(2, 2, 1, 40, C_DGREY);
    box(53, 2, 1, 40, C_DGREY);
}

/* The rain on the glass, and the bar across it. */
static void rain(unsigned clock)
{
    int i, x = 4, y = (int)(clock / 2 % 35);

    for (i = 0; i < 22; ++i) {
        px(x, 3 + y, C_LBLUE);
        px(x - 1, 4 + y, C_LBLUE);
        px(x - 1, 5 + y, C_BLUE);
        if ((x += 23) >= 51) {
            x -= 47;
        }
        if ((y += 11) >= 35) {
            y -= 35;
        }
    }
    box(27, 3, 1, 38, C_DGREY);
}

/* The last letter, on a tube that is on its way out. */
static void letter(int on)
{
    gfx_text(ox + 154, oy + 4, "P", on ? C_RED : C_DGREY);
    gfx_text(ox + 153, oy + 3, "P", on ? C_LRED : C_DGREY);
}

static void sign(void)
{
    box(55, 1, 108, 13, C_BLACK);
    box(55, 1, 108, 1, C_PURPLE);
    box(55, 13, 108, 1, C_PURPLE);
    box(55, 1, 1, 13, C_PURPLE);
    box(162, 1, 1, 13, C_PURPLE);
    gfx_text(ox + 58, oy + 4, "THE DEAD DRO", C_RED);
    gfx_text(ox + 57, oy + 3, "THE DEAD DRO", C_LRED);
    letter(1);
}

static void bottle(int x, int color)
{
    box(x, 21, 3, 6, color);
    box(x + 1, 18, 1, 3, color);
    px(x, 22, C_WHITE);
}

/* Somebody on a stool with their back to the room. */
static void drinker(int x, int coat, int hair)
{
    box(x + 2, 25, 7, 3, hair);
    box(x + 1, 28, 9, 4, hair);
    box(x + 3, 32, 5, 2, C_ORANGE);             /* the neck                 */
    box(x, 34, 11, 3, coat);
    box(x - 1, 37, 13, 8, coat);
    box(x + 5, 36, 1, 9, C_BLACK);              /* the seam                 */
    box(x + 2, 45, 7, 2, C_MGREY);              /* the stool                */
    box(x + 5, 47, 1, 6, C_MGREY);
    box(x + 2, 53, 7, 1, C_DGREY);
}

static void bar(void)
{
    static const uint8_t glass[8] = {
        C_LGREEN, C_ORANGE, C_CYAN, C_LRED, C_YELLOW, C_PURPLE, C_LBLUE,
        C_GREEN
    };
    int i;

    box(60, 16, 96, 12, C_DGREY);               /* the back shelf           */
    box(60, 27, 96, 1, C_LGREY);
    for (i = 0; i < 5; ++i) {
        bottle(63 + i * 6, glass[i]);
        bottle(136 + (i % 3) * 6, glass[(i + 3) % 8]);
    }
    box(96, 17, 18, 10, C_MGREY);               /* the set, on a dead feed  */
    box(98, 18, 12, 8, C_BLUE);
    px(112, 19, C_LRED);
    /* the barkeep, between the bottles and the set */
    box(119, 20, 7, 3, C_WHITE);
    box(119, 23, 7, 5, C_BROWN);
    px(121, 24, C_CYAN);                        /* the chrome eye           */
    px(124, 24, C_BLACK);
    box(115, 28, 15, 7, C_GREEN);
    box(121, 28, 3, 7, C_LGREY);

    box(58, 34, 100, 2, C_ORANGE);              /* the counter              */
    box(58, 36, 100, 3, C_BROWN);
    box(60, 39, 96, 14, C_DGREY);
    for (i = 66; i < 154; i += 14) {
        box(i, 40, 1, 12, C_BLACK);
    }
    box(60, 49, 96, 1, C_CYAN);                 /* a strip of light under   */
    box(103, 30, 3, 4, C_LBLUE);                /* a glass left out         */
    drinker(70, C_PURPLE, C_BLACK);
    drinker(138, C_BLUE, C_YELLOW);
}

/* The corner booth, its broker and the deck on the table. */
static void booth(void)
{
    int i;

    box(164, 17, 42, 29, C_RED);                /* the banquette            */
    for (i = 169; i < 206; i += 7) {
        box(i, 19, 1, 22, C_BROWN);
    }
    box(164, 17, 42, 2, C_LRED);
    box(180, 2, 11, 12, C_DGREY);               /* booth four               */
    gfx_text(ox + 182, oy + 4, "4", C_YELLOW);
    box(185, 14, 1, 3, C_DGREY);

    box(188, 22, 9, 3, C_LGREY);                /* grey hair                */
    box(188, 25, 9, 6, C_ORANGE);
    box(189, 26, 3, 2, C_BLACK);                /* shades                   */
    box(193, 26, 3, 2, C_BLACK);
    box(188, 30, 9, 2, C_MGREY);
    box(184, 32, 18, 9, C_DGREY);
    box(191, 32, 3, 6, C_PURPLE);
    box(182, 35, 7, 3, C_DGREY);                /* the arm with the smoke   */
    box(180, 34, 3, 2, C_ORANGE);
    box(176, 34, 4, 1, C_WHITE);

    box(163, 26, 11, 10, C_MGREY);              /* the terminal             */
    box(165, 28, 7, 6, C_BLACK);
    box(160, 41, 48, 2, C_ORANGE);              /* the table                */
    box(160, 43, 48, 2, C_BROWN);
    box(183, 45, 3, 9, C_DGREY);
    box(176, 54, 17, 1, C_DGREY);
    box(169, 37, 4, 4, C_LGREY);                /* cold coffee              */
}

/* What moves: the dead feed on the set, the smoke, the terminal. */
static void bustle(unsigned clock)
{
    int i, x = (int)(clock / 3 % 12), y = (int)(clock / 5 % 8);

    for (i = 0; i < 16; ++i) {
        px(98 + x, 18 + y, i & 1 ? C_WHITE : C_LBLUE);
        if ((x += 5) >= 12) {
            x -= 12;
        }
        y = (y + 3) & 7;
    }
    px(175, 34, (clock / 12) & 1 ? C_LRED : C_ORANGE);
    x = (int)(clock / 6 % 27);
    for (i = 0; i < 9; ++i) {
        px(175 + ((x / 3 + i) & 3) - 1, 33 - x, x > 17 ? C_DGREY : C_LGREY);
        if ((x += 3) >= 27) {
            x -= 27;
        }
    }
    x = (int)(clock / 10 & 3);
    for (i = 0; i < 3; ++i) {
        box(166, 29 + i * 2, 2 + ((x + i * 3) & 3), 1, C_LGREEN);
    }
}

/* Wet tiles that give the neon back. */
static void boards(void)
{
    int x;

    for (x = 0; x < DEADDROP_W; x += 16) {
        box(x, 54, 8, 2, C_DGREY);
    }
    box(8, 46, 30, 1, C_PURPLE);
    box(14, 49, 20, 1, C_BLUE);
    box(20, 52, 9, 1, C_PURPLE);
    box(64, 54, 22, 1, C_CYAN);
    box(124, 54, 18, 1, C_CYAN);
}

void deaddrop_draw(int x, int y, unsigned clock)
{
    ox = x;
    oy = y;
    if (!gfx_recall(KEEP_BAR)) {
        wall();
        window();
        sign();
        bar();
        booth();
        boards();
        gfx_keep(KEEP_BAR);
    }
    rain(clock);
    if ((clock / 7) % 29 == 17) {
        letter(0);
    }
    bustle(clock);
}
#else
/* Rain on the window: a sprite of its own, over the street and under all. */
static void rain(unsigned clock)
{
    uint8_t i, x = 3, y = (uint8_t)(clock / 3 % 18);
    uint8_t *to = spr_new(7, ox + 4, oy + 1, C_LBLUE);

    spr_big |= 0x80;
    memset(to, 0, 63);
    for (i = 0; i < 11; ++i) {
        to[y * 3 + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7));
        if (y < 17 && x) {
            to[y * 3 + 3 + ((x - 1) >> 3)] |=
                (uint8_t)(0x80 >> ((x - 1) & 7));
        }
        if ((x += 11) >= 24) {
            x -= 23;
        }
        if ((y += 7) >= 18) {
            y -= 18;
        }
    }
}

void deaddrop_draw(int x, int y, unsigned clock)
{
    uint8_t i, k = (uint8_t)(clock / 10 & 3);

    ox = x;
    oy = y;
    if (!gfx_recall(KEEP_BAR)) {
        bar_cells((uint8_t)(x >> 3), (uint8_t)(y >> 3));
        gfx_keep(KEEP_BAR);
    }
    if (!spr_on) {
        bar_sprites(x, y);
    }
    rain(clock);
    /* the last letter, on a tube that is on its way out */
    gfx_text(ox + 160, oy, "P", (clock / 7) % 29 == 17 ? C_DGREY : C_LRED);
    for (i = 0; i < 6; ++i) {                    /* the dead feed           */
        px(98 + (uint8_t)(clock / 3 + i * 5) % 10,
           18 + (uint8_t)(clock / 5 + i * 3) % 4, C_MGREY);
    }
    for (i = 0; i < 3; ++i) {                    /* the terminal            */
        box(162, 27 + i * 2, 11, 1, C_BLACK);
        box(162, 27 + i * 2, 3 + ((k + i * 3) & 3) * 2, 1, C_LGREEN);
    }
}
#endif
