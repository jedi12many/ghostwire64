/* The hub's picture. See deaddrop.h. */
#include "deaddrop.h"

#include <stdint.h>

#include "gfx.h"

static int ox, oy;                              /* top left of the picture  */

static void box(int x, int y, int w, int h, int color)
{
    gfx_rect(ox + x, oy + y, w, h, color);
}

static void px(int x, int y, int color)
{
    gfx_px(ox + x, oy + y, color);
}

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

/* The city through the glass, and the rain on it. */
static void window(unsigned clock)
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
    for (i = 0; i < 22; ++i) {
        x = 4 + (i * 23) % 47;
        y = 3 + (int)((clock / 2 + (unsigned)(i * 11)) % 35);
        px(x, y, C_LBLUE);
        px(x - 1, y + 1, C_LBLUE);
        px(x - 1, y + 2, C_BLUE);
    }
    box(2, 2, 52, 1, C_MGREY);                  /* the frame                */
    box(2, 41, 52, 2, C_MGREY);
    box(2, 2, 1, 40, C_DGREY);
    box(53, 2, 1, 40, C_DGREY);
    box(27, 3, 1, 38, C_DGREY);
}

static void sign(unsigned clock)
{
    int on = (clock / 7) % 29 != 17;            /* a tube on its way out    */

    box(55, 1, 108, 13, C_BLACK);
    box(55, 1, 108, 1, C_PURPLE);
    box(55, 13, 108, 1, C_PURPLE);
    box(55, 1, 1, 13, C_PURPLE);
    box(162, 1, 1, 13, C_PURPLE);
    gfx_text(ox + 58, oy + 4, "THE DEAD DRO", C_RED);
    gfx_text(ox + 57, oy + 3, "THE DEAD DRO", C_LRED);
    gfx_text(ox + 154, oy + 4, "P", on ? C_RED : C_DGREY);
    gfx_text(ox + 153, oy + 3, "P", on ? C_LRED : C_DGREY);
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

static void bar(unsigned clock)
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
    for (i = 0; i < 16; ++i) {
        px(98 + (int)((unsigned)(i * 5) + clock / 3) % 12,
           18 + (int)((unsigned)(i * 3) + clock / 5) % 8,
           i & 1 ? C_WHITE : C_LBLUE);
    }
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
static void booth(unsigned clock)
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
    px(175, 34, (clock / 12) & 1 ? C_LRED : C_ORANGE);
    for (i = 0; i < 9; ++i) {
        int rise = (int)((clock / 6 + (unsigned)(i * 3)) % 27);

        px(175 + ((rise / 3 + i) & 3) - 1, 33 - rise,
           rise > 17 ? C_DGREY : C_LGREY);
    }

    box(163, 26, 11, 10, C_MGREY);              /* the terminal             */
    box(165, 28, 7, 6, C_BLACK);
    for (i = 0; i < 3; ++i) {
        box(166, 29 + i * 2, 2 + (int)((clock / 10 + (unsigned)i * 3) % 4), 1,
            C_LGREEN);
    }
    box(160, 41, 48, 2, C_ORANGE);              /* the table                */
    box(160, 43, 48, 2, C_BROWN);
    box(183, 45, 3, 9, C_DGREY);
    box(176, 54, 17, 1, C_DGREY);
    box(169, 37, 4, 4, C_LGREY);                /* cold coffee              */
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
    wall();
    window(clock);
    sign(clock);
    bar(clock);
    booth(clock);
    boards();
}
