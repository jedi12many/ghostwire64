/* The places a fight happens in. See scene.h. */
#include "scene.h"

#include <string.h>

#include "gfx.h"
#include "mission.h"
#include "shell.h"
#include "ui_state.h"

#define W      BJ_PANE_W
#define TOP    SCENE_Y
#define BOT    (SCENE_Y + SCENE_TALL)      /* one past the last row           */

/* --- small drawing -------------------------------------------------------- */

/* Pane-local, and kept inside the room. */
static void box(int x, int y, int w, int h, int color)
{
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < TOP) {
        h -= TOP - y;
        y = TOP;
    }
    if (x + w > W) {
        w = W - x;
    }
    if (y + h > BOT) {
        h = BOT - y;
    }
    if (w > 0 && h > 0) {
        gfx_rect(PANE_X + x, PANE_Y + y, w, h, color);
    }
}

static void px(int x, int y, int color)
{
    box(x, y, 1, 1, color);
}

static void frame(int x, int y, int w, int h, int color)
{
    box(x, y, w, 1, color);
    box(x, y + h - 1, w, 1, color);
    box(x, y, 1, h, color);
    box(x + w - 1, y, 1, h, color);
}

static void disc(int cx, int cy, int r, int color)
{
    int x, y;

    for (y = -r; y <= r; ++y) {
        for (x = -r; x <= r; ++x) {
            if (x * x + y * y <= r * r + r / 2) {
                px(cx + x, cy + y, color);
            }
        }
    }
}

static void word(int x, int y, const char *s, int color)
{
    gfx_text(PANE_X + x, PANE_Y + y, s, color);
}

/* A fixed scatter: the same dots every frame. */
static unsigned grain(unsigned i)
{
    i = i * 2654435761u;
    return i ^ (i >> 15);
}

static void scatter(int n, unsigned salt, int x, int y, int w, int h,
                    int color)
{
    int i;

    for (i = 0; i < n; ++i) {
        unsigned g = grain((unsigned)i * 7u + salt);

        px(x + (int)(g % (unsigned)w), y + (int)((g >> 9) % (unsigned)h),
           color);
    }
}

static void bricks(int x, int y, int w, int h, int face, int mortar)
{
    int i, j;

    box(x, y, w, h, face);
    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; ++i) {
            if (j % 4 == 3 || (i + ((j / 4) & 1) * 6) % 12 == 11) {
                px(x + i, y + j, mortar);
            }
        }
    }
}

/* The walls all round: thin, so the floor is for the fighting. */
static void walls(int face, int mortar)
{
    bricks(0, TOP, W, 5, face, mortar);
    bricks(0, BOT - 7, W, 7, face, mortar);
    bricks(0, TOP + 5, 4, SCENE_TALL - 12, face, mortar);
    bricks(W - 4, TOP + 5, 4, SCENE_TALL - 12, face, mortar);
}

static void flame(int x, int y, unsigned clock, int wide)
{
    int i;

    for (i = -wide; i <= wide; ++i) {
        int h = 3 + (int)((clock / 5 + (unsigned)(i * 5 + 40)) * 7 % 7);

        box(x + i, y - h, 1, h, C_ORANGE);
        box(x + i, y - h / 2, 1, h / 2, C_YELLOW);
    }
    for (i = 0; i < 3; ++i) {                          /* smoke */
        int rise = (int)((clock / 3 + (unsigned)i * 11) % 24);

        px(x - 3 + i * 3 + (rise / 6 & 1), y - 8 - rise, C_MGREY);
    }
}

/* --- the floor and walls of each ------------------------------------------ */

/* On the floor, unless something stands there. */
static void floor_px(const uint8_t *ground, int x, int y, int color)
{
    int c = (x - 8) >> 4, r = (y - 14) >> 4;

    if (ground && c >= 0 && c < FIELD_COLS && r >= 0 && r < FIELD_ROWS &&
        ground[FIELD_CELL(c, r)] != CELL_FLOOR) {
        return;
    }
    px(x, y, color);
}

static void alley(void)
{
    int i;

    scatter(90, 11, 0, 18, W, 76, C_DGREY);            /* cobbles */
    bricks(0, TOP, W, 5, C_BROWN, C_BLACK);
    bricks(0, BOT - 7, W, 7, C_BROWN, C_BLACK);
    for (i = 0; i < 3; ++i) {                          /* puddles */
        int x = 30 + i * 62, y = 56 - (i & 1) * 26;

        box(x, y, 18, 5, C_BLUE);
        box(x + 3, y - 1, 12, 7, C_BLUE);
    }
    box(118, 9, 44, 10, C_BLACK);                      /* the sign */
    word(120, 10, "RAMEN", C_PURPLE);
}

static void alley_moves(unsigned clock, const uint8_t *ground)
{
    int i;

    for (i = 0; i < 3; ++i) {                          /* neon in puddles */
        int x = 30 + i * 62, y = 56 - (i & 1) * 26;

        floor_px(ground, x + 4 + (int)((clock / 9 + (unsigned)i * 3) % 10),
                 y + 2, C_PURPLE);
        floor_px(ground, x + 3 + (int)((clock / 13 + (unsigned)i) % 11),
                 y + 3, C_CYAN);
    }
    if ((clock % 190) <= 14) {
        box(118, 9, 44, 10, C_BLACK);
        if (clock & 4) {
            word(120, 10, "RA EN", C_PURPLE);
        }
    }
    for (i = 0; i < 9; ++i) {                          /* vent steam */
        int rise = (int)((clock / 3 + (unsigned)i * 7) % 26);

        floor_px(ground, 100 + (int)(grain((unsigned)i) % 7) - 3 + (rise / 8),
                 BOT - 8 - rise, rise < 14 ? C_LGREY : C_MGREY);
    }
}

static void garage(void)
{
    int i;

    for (i = 0; i < 12; ++i) {                         /* the bays */
        box(8 + i * 16, TOP + 5, 1, 14, C_MGREY);
        box(8 + i * 16, BOT - 21, 1, 14, C_MGREY);
    }
    for (i = 8; i < W - 8; i += 14) {                  /* the aisle */
        box(i, 62, 7, 1, C_YELLOW);
    }
    scatter(40, 23, 8, 20, W - 16, 70, C_DGREY);       /* oil */
    walls(C_DGREY, C_BLACK);
    for (i = 0; i < 16; ++i) {                         /* the ramp out */
        box(W - 4, 38 + i * 2, 4, 2, i & 1 ? C_BLACK : C_YELLOW);
    }
}

static void yard(void)
{
    int i;

    scatter(60, 37, 0, TOP, W, 84, C_DGREY);
    for (i = 0; i < W; i += 10) {                      /* the fence */
        box(i, TOP, 2, 5, C_MGREY);
    }
    box(0, TOP + 2, W, 1, C_MGREY);
    box(0, BOT - 7, W, 7, C_BLUE);                     /* the water */
    box(0, BOT - 8, W, 1, C_MGREY);
    box(110, 30, 90, 1, C_BROWN);                      /* crane shadow */
    box(150, 16, 1, 30, C_BROWN);
}

static void yard_moves(unsigned clock)
{
    int i;

    for (i = 0; i < 26; ++i) {                         /* waves */
        int x = (int)((grain((unsigned)i) % W + clock / 8) % W);

        box(x, BOT - 6 + i % 5, 4, 1, C_LBLUE);
    }
}

static void lobby_moves(unsigned clock)
{
    int i;

    for (i = 0; i < 5; ++i) {                          /* a chandelier */
        px(98 + i * 7, TOP + 2,
           ((clock / 11 + (unsigned)i * 3) % 7) ? C_YELLOW : C_WHITE);
    }
}

static void lobby(void)
{
    int x, y, i;

    for (y = TOP + 5; y < BOT - 7; y += 16) {          /* the tiles */
        for (x = 8 + ((y / 16) & 1) * 16; x < W - 4; x += 32) {
            box(x, y, 16, 16, C_DGREY);
        }
    }
    walls(C_PURPLE, C_BLUE);
    for (i = 0; i < 6; ++i) {                          /* glass frontage */
        box(0, TOP + 7 + i * 13, 4, 10, C_LBLUE);
    }
}

/* One of the lights in the hall is on its way out. */
static int flicker(unsigned clock)
{
    return clock % 97 < 9 || (clock % 211 < 30 && (clock & 3));
}

static void hall(int dark)
{
    int i;

    box(4, 46, W - 8, 16, C_BLUE);                     /* the runner */
    box(4, 47, W - 8, 1, C_PURPLE);
    box(4, 60, W - 8, 1, C_PURPLE);
    for (i = 0; i < 4; ++i) {                          /* ceiling lights */
        int x = 22 + i * 52;
        int out = i == 2 && dark;

        if (!out) {
            scatter(34, 61u + (unsigned)i, x, 32, 26, 44, C_MGREY);
        }
        box(x + 8, 53, 10, 2, out ? C_DGREY : C_WHITE);
    }
    walls(C_DGREY, C_BLACK);
}

static void stairs(void)
{
    walls(C_DGREY, C_BLACK);
    box(8, TOP + 1, 28, 9, C_BLUE);
    word(10, TOP + 2, "12F", C_WHITE);
}

static void stairs_moves(unsigned clock)
{
    if (clock % 80 < 40) {                             /* the alarm lamp */
        box(46, TOP + 1, 6, 3, C_RED);
    }
}

static void office(void)
{
    int i;

    scatter(70, 71, 4, 16, W - 8, 78, C_DGREY);
    walls(C_BLUE, C_BLACK);
    for (i = 0; i < 14; ++i) {                         /* paper about */
        unsigned g = grain((unsigned)i + 90u);

        box(20 + (int)(g % 170u), 24 + (int)((g >> 9) % 66u), 3, 2, C_LGREY);
    }
}

static void lab(void)
{
    int x, i;

    for (x = 8; x < W - 4; x += 16) {                  /* clean tiles */
        box(x, TOP + 5, 1, SCENE_TALL - 12, C_DGREY);
    }
    for (i = TOP + 5; i < BOT - 8; i += 16) {
        box(4, i, W - 8, 1, C_DGREY);
    }
    walls(C_LGREY, C_MGREY);
    for (i = 0; i < 10; ++i) {                         /* keep out */
        box(132 + i * 4, 54, 2, 2, C_YELLOW);
    }
}

/* night changes which windows are lit. */
static void suite(unsigned night, const SceneDamage *d)
{
    int i, x, y;

    for (y = 28; y < BOT - 5; y += 8) {                /* the carpet */
        for (x = 6 + (y / 8 & 1) * 6; x < W - 6; x += 12) {
            px(x, y, C_PURPLE);
            px(x + 1, y + 1, C_PURPLE);
        }
    }
    box(0, BOT - 5, W, 5, C_BROWN);
    box(0, TOP + 17, 4, SCENE_TALL - 17, C_BROWN);
    box(W - 4, TOP + 17, 4, SCENE_TALL - 17, C_BROWN);
    /* the window wall, and the city beyond it */
    box(0, TOP, W, 17, C_BLUE);
    for (i = 0; i < 16; ++i) {
        unsigned g = grain((unsigned)i + 7u);
        int wide = 8 + (int)(g % 6u), tall = 5 + (int)((g >> 5) % 10u);

        box(i * 13, TOP + 16 - tall, wide, tall, C_BLACK);
        for (x = 1; x < wide - 1; x += 3) {
            for (y = TOP + 18 - tall; y < TOP + 14; y += 3) {
                if (grain((unsigned)(i * 31 + x * 7 + y) + night) % 3u ==
                    0) {
                    px(i * 13 + x, y, C_YELLOW);
                }
            }
        }
    }
    for (x = 0; x < W; x += 26) {
        box(x, TOP, 2, 17, C_MGREY);
    }
    box(0, TOP + 16, W, 1, C_MGREY);
    if (d->broken) {                                   /* shot out */
        for (i = 0; i < 18; ++i) {
            px(96 + i, TOP + 2 + (i * 7 % 11), C_WHITE);
            px(108 - i / 2, TOP + 7 - i / 3, C_WHITE);
        }
        scatter(30, 111, 88, TOP + 18, 44, 8, C_LBLUE);
    }
}

static void servers(void)
{
    int i;

    for (i = 8; i < W; i += 16) {                      /* floor plates */
        box(i, TOP, 1, SCENE_TALL, C_BLUE);
    }
    box(4, 46, W - 8, 1, C_LBLUE);                     /* the cold aisle */
    box(4, 62, W - 8, 1, C_LBLUE);
    walls(C_DGREY, C_BLUE);
    for (i = 0; i < 40; ++i) {                         /* cabling */
        px(70 + i, 54 + ((i / 7) & 1), C_ORANGE);
        px(118 + i, 57 - ((i / 9) & 1), C_PURPLE);
    }
}

static void roof(void)
{
    scatter(46, 151, 0, TOP, W, SCENE_TALL, C_DGREY);
    bricks(0, TOP, W, 5, C_MGREY, C_DGREY);            /* the parapet */
    bricks(0, BOT - 6, W, 6, C_MGREY, C_DGREY);
    box(72, TOP, 2, 12, C_LGREY);                      /* the mast */
    box(68, TOP + 4, 10, 1, C_LGREY);
}

static void roof_moves(unsigned clock)
{
    disc(73, TOP + 2, 1, (clock % 70 < 20) ? C_LRED : C_DGREY);
}

static void vault(int armed)
{
    int x, i;

    walls(C_MGREY, C_DGREY);
    disc(212, 54, 30, C_DGREY);                        /* the great door */
    disc(212, 54, 25, C_MGREY);
    disc(212, 54, 16, C_DGREY);
    for (i = 0; i < 6; ++i) {
        static const int8_t way[6][2] = {
            { -22, -14 }, { -26, 0 }, { -22, 14 },
            { -12, -23 }, { -12, 23 }, { -10, 0 }
        };

        disc(212 + way[i][0], 54 + way[i][1], 2, C_LGREY);
    }
    if (armed) {                                       /* the tripwires */
        for (x = 74; x < 110; x += 2) {
            px(x, 46, C_RED);
            px(x, 62, C_RED);
        }
    }
}

/* --- what is in the way --------------------------------------------------- */

/* All take the cell's top left corner; a cell is 16 by 16. */

static void raised(uint8_t place, int x, int y)
{
    int i;

    if (place == PLACE_STAIRS) {                       /* treads */
        box(x, y, 16, 16, C_DGREY);
        for (i = 0; i < 16; i += 4) {
            box(x + i, y, 1, 16, C_MGREY);
        }
        return;
    }
    box(x, y, 16, 16, C_DGREY);                        /* a platform */
    box(x, y, 16, 1, C_YELLOW);
    box(x, y + 15, 16, 1, C_BLACK);
}

static void tall(uint8_t place, int x, int y, int col, int turned)
{
    int i;

    switch (place) {
    case PLACE_ALLEY:                                  /* a dumpster */
        box(x + 1, y + 1, 14, 14, C_GREEN);
        box(x + 1, y + 1, 14, 3, C_LGREEN);
        box(x + 2, y + 8, 12, 1, C_BLACK);
        frame(x + 1, y + 1, 14, 14, C_BLACK);
        break;
    case PLACE_GARAGE:                                 /* pillars */
        box(x + 2, y + 2, 12, 12, C_MGREY);
        frame(x + 2, y + 2, 12, 12, C_LGREY);
        box(x + 2, y + 11, 12, 2, C_YELLOW);
        break;
    case PLACE_LOBBY:
        disc(x + 8, y + 8, 7, C_MGREY);
        disc(x + 7, y + 7, 4, C_LGREY);
        break;
    case PLACE_YARD:                                   /* a container */
        box(x, y + 1, 16, 14, col & 1 ? C_RED : C_BROWN);
        for (i = 2; i < 16; i += 4) {
            box(x + i, y + 2, 1, 12, col & 1 ? C_LRED : C_ORANGE);
        }
        box(x, y + 1, 16, 1, C_BLACK);
        box(x, y + 14, 16, 1, C_BLACK);
        break;
    case PLACE_HALL:                                   /* a doorway wall */
        box(x, y, 16, 16, C_DGREY);
        box(x + 3, y + 2, 10, 12, C_BROWN);
        frame(x + 3, y + 2, 10, 12, C_ORANGE);
        px(x + 10, y + 8, C_YELLOW);
        break;
    case PLACE_LAB:                                    /* a tank */
        box(x + 2, y + 1, 12, 14, C_BLUE);
        frame(x + 2, y + 1, 12, 14, C_CYAN);
        box(x + 6, y + 5, 4, 7, C_DGREY);
        break;
    case PLACE_SERVERS:                                /* a rack */
        box(x + 1, y, 14, 16, C_DGREY);
        frame(x + 1, y, 14, 16, C_MGREY);
        for (i = 3; i < 14; i += 3) {
            box(x + 3, y + i, 10, 1, C_BLACK);
        }
        break;
    case PLACE_ROOF:                                   /* air handling */
        box(x + 1, y + 1, 14, 14, C_MGREY);
        frame(x + 1, y + 1, 14, 14, C_LGREY);
        disc(x + 8, y + 8, 5, C_DGREY);
        if (turned) {
            box(x + 4, y + 8, 9, 1, C_LGREY);
            box(x + 8, y + 4, 1, 9, C_LGREY);
        } else {
            for (i = -3; i <= 3; ++i) {
                px(x + 8 + i, y + 8 + i, C_LGREY);
                px(x + 8 + i, y + 8 - i, C_LGREY);
            }
        }
        break;
    case PLACE_VAULT:                                  /* strongboxes */
        box(x + 1, y + 1, 14, 14, C_DGREY);
        frame(x + 1, y + 1, 14, 14, C_LGREY);
        box(x + 2, y + 8, 12, 1, C_LGREY);
        px(x + 8, y + 4, C_YELLOW);
        px(x + 8, y + 11, C_YELLOW);
        break;
    default:                                           /* partitions */
        box(x + 5, y, 6, 16, C_PURPLE);
        box(x + 5, y, 2, 16, C_LBLUE);
        break;
    }
}

static void crate(int x, int y, int face, int edge)
{
    int i;

    box(x + 2, y + 2, 12, 12, face);
    frame(x + 2, y + 2, 12, 12, edge);
    for (i = 3; i < 13; ++i) {
        px(x + i, y + i, edge);
    }
}

static void low(uint8_t place, int x, int y, int col)
{
    switch (place) {
    case PLACE_ALLEY:
        crate(x, y, C_BROWN, C_ORANGE);
        break;
    case PLACE_YARD:
        if (col == 8) {                                /* a drum */
            disc(x + 8, y + 8, 6, C_BLUE);
            disc(x + 8, y + 8, 3, C_LBLUE);
        } else {
            crate(x, y, C_BROWN, C_ORANGE);
        }
        break;
    case PLACE_LOBBY:
        if (col == 8) {                                /* a planter */
            box(x + 4, y + 8, 8, 6, C_BROWN);
            disc(x + 8, y + 6, 5, C_GREEN);
            px(x + 6, y + 4, C_LGREEN);
            px(x + 10, y + 7, C_LGREEN);
        } else {                                       /* the desk */
            box(x + 2, y + 1, 12, 14, C_BROWN);
            box(x + 3, y + 2, 2, 12, C_ORANGE);
            box(x + 8, y + 5, 4, 6, C_CYAN);
        }
        break;
    case PLACE_HALL:                                   /* a cart */
        box(x + 2, y + 3, 12, 9, C_MGREY);
        box(x + 3, y + 5, 10, 1, C_LGREY);
        px(x + 3, y + 13, C_LGREY);
        px(x + 12, y + 13, C_LGREY);
        break;
    case PLACE_STAIRS:                                 /* a half wall */
        box(x + 3, y + 1, 10, 14, C_MGREY);
        box(x + 3, y + 1, 10, 3, C_LBLUE);
        break;
    case PLACE_OFFICE:                                 /* a desk */
        box(x + 1, y + 3, 14, 10, C_BROWN);
        box(x + 5, y + 4, 7, 5, C_BLACK);
        break;
    case PLACE_LAB:                                    /* a bench */
        box(x + 1, y + 2, 14, 12, C_MGREY);
        box(x + 1, y + 2, 14, 2, C_WHITE);
        box(x + 3, y + 6, 3, 4, C_PURPLE);
        box(x + 9, y + 8, 3, 4, C_GREEN);
        break;
    case PLACE_SUITE:
        if (col == 6 || col == 7) {                    /* the bed */
            box(x, y + 1, 16, 14, C_LGREY);
            if (col == 6) {
                box(x + 2, y + 3, 6, 10, C_WHITE);
            } else {
                box(x, y + 3, 14, 10, C_RED);
            }
        } else {                                       /* soft chairs */
            box(x + 1, y + 2, 14, 12, C_PURPLE);
            box(x + 1, y + 2, 14, 4, C_LBLUE);
        }
        break;
    case PLACE_SERVERS:                                /* a console cart */
        box(x + 2, y + 4, 12, 9, C_MGREY);
        box(x + 4, y + 2, 8, 6, C_BLACK);
        box(x + 5, y + 3, 6, 3, C_GREEN);
        break;
    case PLACE_ROOF:                                   /* a vent */
        box(x + 3, y + 5, 10, 9, C_DGREY);
        box(x + 2, y + 3, 12, 3, C_MGREY);
        box(x + 2, y + 3, 12, 1, C_LGREY);
        break;
    default:                                           /* a barrier */
        box(x + 4, y + 1, 8, 14, C_MGREY);
        box(x + 4, y + 1, 8, 3, C_YELLOW);
        box(x + 4, y + 11, 8, 3, C_YELLOW);
        break;
    }
}

/* Cracks and missing corners, the more the worse. */
static void damaged(int x, int y, int hits)
{
    static const uint8_t crack[10][2] = {
        { 4, 3 }, { 5, 4 }, { 6, 5 }, { 6, 6 }, { 7, 7 },
        { 11, 9 }, { 10, 10 }, { 10, 11 }, { 9, 12 }, { 5, 11 }
    };
    int i, n = hits >= COVER_HITS ? 0 : hits == 2 ? 5 : 10;

    for (i = 0; i < n; ++i) {
        px(x + crack[i][0], y + crack[i][1], C_BLACK);
    }
    if (hits == 1) {
        box(x + 11, y + 2, 4, 3, C_BLACK);
        box(x + 1, y + 10, 3, 4, C_BLACK);
    }
}

/* The lights on a rack, the bubbles in a tank, the screen on a desk. */
static void thing_moves(uint8_t place, uint8_t here, int x, int y, int col,
                        unsigned clock)
{
    static const uint8_t led[4] = { C_CYAN, C_GREEN, C_YELLOW, C_LRED };
    int i;

    if (here != CELL_WALL) {
        if (place == PLACE_OFFICE) {
            box(x + 6, y + 5, 5, 3,
                ((clock / 17 + (unsigned)(x + y)) % 9) ? C_CYAN : C_WHITE);
            damaged(x, y, here - CELL_COVER + 1);
        }
    } else if (place == PLACE_LAB) {
        for (i = 0; i < 3; ++i) {
            int rise = (int)((clock / 4 + (unsigned)(col * 7 + i * 5)) % 11);

            px(x + 4 + i * 3, y + 13 - rise, C_WHITE);
        }
    } else if (place == PLACE_SERVERS) {
        for (i = 3; i < 14; i += 3) {
            unsigned g = grain((unsigned)(col * 37 + y + i) + clock / 14u);

            if (g % 3u) {
                px(x + 4, y + i, led[g % 4u]);
            }
            if (g % 5u > 2u) {
                px(x + 8, y + i, led[(g >> 3) % 4u]);
            }
        }
    }
}

/* A car from above fills two cells, one above the other. */
static void car(int x, int y, int col, int hits)
{
    static const uint8_t paint[4] = { C_PURPLE, C_CYAN, C_ORANGE, C_BLUE };
    int body = hits <= 1 ? C_DGREY : paint[(col + y / 40) & 3];

    box(x + 1, y + 4, 2, 5, C_DGREY);                  /* wheels */
    box(x + 13, y + 4, 2, 5, C_DGREY);
    box(x + 1, y + 22, 2, 5, C_DGREY);
    box(x + 13, y + 22, 2, 5, C_DGREY);
    box(x + 2, y + 2, 12, 28, body);
    box(x + 3, y + 1, 10, 30, body);
    box(x + 4, y + 8, 8, 5, hits < COVER_HITS ? C_BLACK : C_LBLUE);
    box(x + 4, y + 14, 8, 6, C_BLACK);
    box(x + 4, y + 21, 8, 3, hits <= 1 ? C_BLACK : C_BLUE);
    box(x + 4, y + 1, 2, 1, C_YELLOW);
    box(x + 10, y + 1, 2, 1, C_YELLOW);
    box(x + 4, y + 30, 2, 1, C_RED);
    box(x + 10, y + 30, 2, 1, C_RED);
}

/* How whole the car is whose front is at c, r, or 0 if there is none. */
static int car_at(uint8_t place, const uint8_t *ground, int c, int r)
{
    int front, back;

    if (place != PLACE_GARAGE || (r != 0 && r != 3)) {
        return 0;
    }
    front = ground[FIELD_CELL(c, r)];
    back = ground[FIELD_CELL(c, r + 1)];
    if (front < CELL_COVER || back < CELL_COVER) {
        return 0;
    }
    return (back < front ? back : front) - CELL_COVER + 1;
}

/* What moves on one of them. */
static void busy(uint8_t place, const uint8_t *ground, int c, int r,
                 unsigned clock)
{
    uint8_t here = ground[FIELD_CELL(c, r)];
    int x = 8 + c * 16, y = 14 + r * 16;

    if (place == PLACE_GARAGE) {
        if (car_at(place, ground, c, r) == 1) {
            flame(x + 8, y + 18, clock, 4);
        }
    } else if (here == CELL_WALL || here >= CELL_COVER) {
        thing_moves(place, here, x, y, c, clock);
    }
}

/* Those that reach into the box from x0, y0 to x1, y1. */
static void things(uint8_t place, const uint8_t *ground, int turned,
                   int x0, int y0, int x1, int y1)
{
    int c, r;

    for (r = 0; r < FIELD_ROWS; ++r) {
        for (c = 0; c < FIELD_COLS; ++c) {
            int x = 8 + c * 16, y = 14 + r * 16;

            if (ground[FIELD_CELL(c, r)] == CELL_HIGH && x <= x1 &&
                x + 15 >= x0 && y <= y1 && y + 15 >= y0) {
                raised(place, x, y);
            }
        }
    }
    for (r = 0; r < FIELD_ROWS; ++r) {
        for (c = 0; c < FIELD_COLS; ++c) {
            uint8_t here = ground[FIELD_CELL(c, r)];
            int x = 8 + c * 16, y = 14 + r * 16;
            int whole;

            if ((here != CELL_WALL && here < CELL_COVER) || x > x1 ||
                x + 15 < x0 || y > y1 || y + 31 < y0) {
                continue;
            }
            if (here == CELL_WALL) {
                tall(place, x, y, c, turned);
            } else if ((whole = car_at(place, ground, c, r)) != 0) {
                car(x, y, c, whole);
            } else if (r && car_at(place, ground, c, r - 1)) {
                continue;                      /* drawn with its front */
            } else {
                low(place, x, y, c);
                damaged(x, y, here - CELL_COVER + 1);
            }
        }
    }
}

/* --- together ------------------------------------------------------------- */

static void mark(const SceneDamage *d, int i)
{
    int x = d->x[i], y = d->y[i];

    switch (d->kind[i]) {
    case MARK_HOLE:
        box(x, y, 2, 2, C_BLACK);
        px(x - 1, y, C_MGREY);
        px(x + 2, y + 1, C_MGREY);
        break;
    case MARK_SCORCH:
        scatter(60, 200u + (unsigned)i, x - 11, y - 7, 23, 15, C_BLACK);
        scatter(18, 300u + (unsigned)i, x - 9, y - 6, 19, 13, C_DGREY);
        break;
    case MARK_BLOOD:
        box(x - 4, y + 1, 9, 3, C_RED);
        box(x - 2, y, 5, 5, C_RED);
        px(x + 6, y + 3, C_RED);
        break;
    case MARK_OIL:
        box(x - 5, y + 1, 11, 3, C_DGREY);
        px(x - 7, y + 4, C_DGREY);
        break;
    case MARK_CASING:
        px(x, y, C_YELLOW);
        px(x + 1, y, C_BROWN);
        break;
    case MARK_RUBBLE:
        scatter(22, 400u + (unsigned)i, x - 7, y - 5, 15, 11, C_BROWN);
        scatter(12, 500u + (unsigned)i, x - 6, y - 4, 13, 9, C_MGREY);
        break;
    default:
        break;
    }
}

/* The bare room. Some have two looks that come and go: state is which. */
static void floor_of(uint8_t place, unsigned state, const SceneDamage *d)
{
    switch (place) {
    case PLACE_ALLEY:   alley(); break;
    case PLACE_GARAGE:  garage(); break;
    case PLACE_YARD:    yard(); break;
    case PLACE_LOBBY:   lobby(); break;
    case PLACE_HALL:    hall((int)state); break;
    case PLACE_STAIRS:  stairs(); break;
    case PLACE_OFFICE:  office(); break;
    case PLACE_LAB:     lab(); break;
    case PLACE_SUITE:   suite(state, d); break;
    case PLACE_SERVERS: servers(); break;
    case PLACE_ROOF:    roof(); break;
    default:            vault((int)state); break;
    }
}

static unsigned state_of(uint8_t place, unsigned clock)
{
    switch (place) {
    case PLACE_HALL:  return (unsigned)flicker(clock);
    case PLACE_SUITE: return clock / 120u;
    case PLACE_ROOF:  return clock / 4 & 1;
    case PLACE_VAULT: return clock % 50 < 38;
    default:          return 0;
    }
}

/* ground keeps it off what stands about, if that is drawn already. */
static void floor_moves(uint8_t place, unsigned clock, const uint8_t *ground)
{
    switch (place) {
    case PLACE_ALLEY:  alley_moves(clock, ground); break;
    case PLACE_YARD:   yard_moves(clock); break;
    case PLACE_LOBBY:  lobby_moves(clock); break;
    case PLACE_STAIRS: stairs_moves(clock); break;
    case PLACE_ROOF:   roof_moves(clock); break;
    default:           break;
    }
}

/* The way in, and the way on. */
static void doors(int open)
{
    box(0, 43, 3, 22, C_BLACK);
    box(1, 43, 1, 22, C_YELLOW);
    if (open) {
        box(W - 4, 43, 4, 22, C_BLACK);
        box(W - 2, 43, 1, 22, C_LGREEN);
    }
}

static void busy_things(uint8_t place, const uint8_t *ground, unsigned clock)
{
    const uint8_t *at = ground;
    int c, r;

    if (place != PLACE_GARAGE && place != PLACE_LAB &&
        place != PLACE_OFFICE && place != PLACE_SERVERS) {
        return;
    }
    for (r = 0; r < FIELD_ROWS; ++r) {
        for (c = 0; c < FIELD_COLS; ++c) {
            uint8_t here = *at++;

            if (here == CELL_WALL || here >= CELL_COVER) {
                busy(place, ground, c, r, clock);
            }
        }
    }
}

#ifdef GW_C64
/* The room is kept twice in each of its looks: its floor with the marks on
 * it, and that with what stands on it. A new mark goes onto both; when
 * something is shot to pieces the second is made again from the first. */
static uint8_t was_place, was_open, was_broken, was_n;
static uint8_t was_ground[FIELD_CELLS];
static uint8_t have_floor[2], have_room[2];
static uint8_t next_floor[2], next_room[2];      /* the first mark not on it */

static uint8_t after(uint8_t i)
{
    return i + 1 == SCENE_MARKS ? 0 : (uint8_t)(i + 1);
}

void scene_back(uint8_t place, const uint8_t *ground, unsigned clock,
                const SceneDamage *d, int open)
{
    unsigned state = state_of(place, clock);
    uint8_t v = (uint8_t)(state & 1), i;

    if (place != was_place || d->broken != was_broken || d->n < was_n) {
        have_floor[0] = have_floor[1] = have_room[0] = have_room[1] = 0;
        was_place = place;
        was_broken = d->broken;
    }
    was_n = d->n;
    if (open != was_open || memcmp(ground, was_ground, FIELD_CELLS)) {
        have_room[0] = have_room[1] = 0;
        was_open = (uint8_t)open;
        memcpy(was_ground, ground, FIELD_CELLS);
    }
    if (have_room[v]) {
        gfx_recall(KEEP_ROOM + v);
        if (next_room[v] != d->next) {
            for (i = next_room[v]; i != d->next; i = after(i)) {
                mark(d, i);
                things(place, ground, v, d->x[i] - 12, d->y[i] - 8,
                       d->x[i] + 12, d->y[i] + 9);
            }
            gfx_keep(KEEP_ROOM + v);
        }
    } else {
        if (have_floor[v]) {
            gfx_recall(KEEP_FLOOR + v);
        } else {
            gfx_rect(PANE_X, PANE_Y + 8, W, 96, C_BLACK);
            floor_of(place, v, d);
            next_floor[v] = 0;
            if (d->n == SCENE_MARKS) {
                mark(d, d->next);
                next_floor[v] = after(d->next);
            }
        }
        if (!have_floor[v] || next_floor[v] != d->next) {
            for (i = next_floor[v]; i != d->next; i = after(i)) {
                mark(d, i);
            }
            next_floor[v] = d->next;
            gfx_keep(KEEP_FLOOR + v);
            have_floor[v] = 1;
        }
        things(place, ground, v, 0, 0, W, BOT);
        doors(open);
        gfx_keep(KEEP_ROOM + v);
        have_room[v] = 1;
    }
    next_room[v] = d->next;
    floor_moves(place, clock, ground);
    busy_things(place, ground, clock);
}
#else
void scene_back(uint8_t place, const uint8_t *ground, unsigned clock,
                const SceneDamage *d, int open)
{
    unsigned state = state_of(place, clock);
    int i;

    floor_of(place, state, d);
    floor_moves(place, clock, 0);
    for (i = 0; i < d->n; ++i) {
        mark(d, i);
    }
    things(place, ground, (int)(state & 1), 0, 0, W, BOT);
    busy_things(place, ground, clock);
    doors(open);
}
#endif

#define DROPS 34

void scene_front(uint8_t place, unsigned clock)
{
    int i;

    if (place == PLACE_ALLEY) {                        /* rain */
        static uint8_t x0[DROPS], y0[DROPS];           /* at clock 0 */
        int left = W - (int)(clock % W);
        int down = (int)(clock % SCENE_TALL * 3u % SCENE_TALL);

        if (!y0[0]) {
            for (i = 0; i < DROPS; ++i) {
                unsigned g = grain((unsigned)i + 400u);

                x0[i] = (uint8_t)(g % W);
                y0[i] = (uint8_t)(TOP + g / 7u % SCENE_TALL);
            }
        }
        for (i = 0; i < DROPS; ++i) {
            int x = x0[i] + left, y = y0[i] + down;

            if (x >= W) {
                x -= W;
            }
            if (y >= TOP + SCENE_TALL) {
                y -= SCENE_TALL;
            }
            px(x, y, C_LBLUE);
            px(x - 1, y + 2, C_LBLUE);
        }
    } else if (place == PLACE_ROOF) {                  /* wind */
        for (i = 0; i < 6; ++i) {
            unsigned g = grain((unsigned)i + 500u);
            int x = (int)((g % (W + 60u) + clock * 2u) % (W + 60u)) - 30;

            box(x, TOP + 8 + (int)((g >> 9) % (SCENE_TALL - 16)), 9, 1,
                C_MGREY);
        }
    }
}

void scene_hurt(SceneDamage *d, uint8_t place, int x, int y, int kind)
{
    if (x < 2 || x > W - 3 || y < TOP + 1 || y > BOT - 3) {
        return;
    }
    if (place == PLACE_SUITE && kind == MARK_HOLE && y < 30) {
        d->broken = 1;
    }
    d->x[d->next] = (uint8_t)x;
    d->y[d->next] = (uint8_t)y;
    d->kind[d->next] = (uint8_t)kind;
    d->next = (uint8_t)((d->next + 1) % SCENE_MARKS);
    if (d->n < SCENE_MARKS) {
        ++d->n;
    }
}
