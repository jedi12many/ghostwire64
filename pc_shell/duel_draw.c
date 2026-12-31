/* Drawing the Sys-Op fight. See duel_draw.h. */
#include "duel_draw.h"

#include <stdio.h>
#include <string.h>

#include "duel.h"
#include "gfx.h"
#include "mission.h"
#include "shell.h"
#ifdef GW_C64                    /* which draws all but the words itself */
#include "duel64.h"
#endif

#define FLOOR_Y    122           /* pane, where feet go                     */
#define HORIZON    94
#define BAR_W      88

/* --- small tools ---------------------------------------------------------- */

static void rect(int x, int y, int w, int h, int color)
{
    gfx_rect(PANE_X + x, PANE_Y + y, w, h, color);
}

static void text(int x, int y, const char *s, int color)
{
    gfx_text(PANE_X + x, PANE_Y + y, s, color);
}

static void middle(int y, const char *s, int color)
{
    text((BJ_PANE_W - 8 * (int)strlen(s)) / 2, y, s, color);
}

static void title(int y, const char *s, const uint8_t *colors, int n)
{
    int x = (BJ_PANE_W - 24 * (int)strlen(s)) / 2;
#ifndef GW_C64
    static const uint8_t black[1] = { C_BLACK };

    gfx_text_big(PANE_X + x + 2, PANE_Y + y + 2, s, 3, black, 1);
#endif
    gfx_text_big(PANE_X + x, PANE_Y + y, s, 3, colors, n);
}

#ifndef GW_C64

static int shake_x;

/* A line thick pixels wide. */
static void line(int x0, int y0, int x1, int y1, int thick, int color)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;

    for (;;) {
        int e = 2 * err;

        rect(x0 - thick / 2, y0 - thick / 2, thick, thick, color);
        if (x0 == x1 && y0 == y1) {
            return;
        }
        if (e > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

#endif

/* --- poses ---------------------------------------------------------------- */

/* Joints: forwards of the feet, and up from them. A is the near side. */
enum Joint {
    J_HEAD, J_NECK, J_HIP, J_ELBOW_A, J_HAND_A, J_ELBOW_B, J_HAND_B,
    J_KNEE_A, J_FOOT_A, J_KNEE_B, J_FOOT_B, J_COUNT
};

enum Pose {
    P_IDLE, P_BREATH, P_STEP1, P_STEP2, P_CROUCH, P_JUMP, P_WIND, P_PUNCH,
    P_CHAMBER, P_KICK, P_COIL, P_SWEEP, P_FLY, P_DRAW, P_SHOOT, P_SLAM,
    P_DASH, P_GUARD, P_DUCK, P_REEL, P_FALL, P_FLAT, P_RISE, P_WIN, P_CAST,
    P_COUNT
};

#ifndef GW_C64                   /* there they are sprites: see duel_art.py */
static const int8_t pose[P_COUNT][J_COUNT][2] = {
    /* idle */
    { {2,36}, {0,30}, {-1,18}, {6,23}, {12,28}, {3,22}, {9,25},
      {5,10}, {6,0}, {-4,9}, {-8,0} },
    { {2,35}, {0,29}, {-1,17}, {6,22}, {12,26}, {3,21}, {9,23},
      {6,9}, {6,0}, {-5,9}, {-8,0} },
    /* walk */
    { {3,36}, {1,30}, {0,18}, {5,22}, {11,26}, {5,22}, {10,26},
      {8,11}, {11,0}, {-4,9}, {-11,1} },
    { {3,37}, {1,31}, {0,19}, {5,23}, {11,27}, {4,23}, {9,27},
      {3,10}, {0,0}, {3,11}, {-3,4} },
    /* crouch */
    { {4,22}, {2,17}, {-3,8}, {9,13}, {13,19}, {6,11}, {11,16},
      {8,9}, {6,0}, {-6,7}, {-9,0} },
    /* jump */
    { {2,38}, {0,32}, {-1,21}, {8,30}, {12,37}, {-7,29}, {-10,36},
      {8,19}, {4,10}, {3,14}, {-5,8} },
    /* punch */
    { {0,36}, {-1,30}, {-2,18}, {-9,26}, {-3,29}, {4,24}, {10,28},
      {5,10}, {7,0}, {-6,9}, {-10,0} },
    { {5,35}, {4,30}, {0,18}, {15,30}, {28,31}, {-2,24}, {5,26},
      {9,10}, {11,0}, {-6,9}, {-13,0} },
    /* kick */
    { {-1,36}, {-2,30}, {-1,19}, {-8,25}, {-3,30}, {5,25}, {8,30},
      {9,21}, {5,11}, {-2,9}, {-3,0} },
    { {-8,34}, {-6,29}, {-1,20}, {-13,25}, {-9,31}, {0,25}, {3,31},
      {15,21}, {35,21}, {-1,10}, {-3,0} },
    /* sweep */
    { {1,21}, {0,16}, {-3,8}, {-8,10}, {-10,2}, {6,11}, {9,16},
      {6,12}, {1,2}, {-6,7}, {-8,0} },
    { {-8,20}, {-6,15}, {-3,7}, {-12,9}, {-15,0}, {1,11}, {6,15},
      {14,4}, {33,2}, {4,10}, {-4,0} },
    /* the flying kick */
    { {-3,37}, {-2,31}, {0,20}, {-10,28}, {-14,33}, {6,27}, {10,32},
      {12,14}, {24,6}, {5,14}, {-3,11} },
    /* the shot */
    { {-2,35}, {-3,29}, {-2,18}, {-10,24}, {-9,18}, {-8,22}, {-6,17},
      {5,10}, {8,0}, {-6,9}, {-11,0} },
    { {5,33}, {3,28}, {-2,17}, {11,28}, {21,30}, {10,25}, {20,27},
      {9,10}, {10,0}, {-7,9}, {-14,0} },
    /* the slam */
    { {5,30}, {3,25}, {-1,20}, {9,17}, {8,6}, {4,16}, {4,6},
      {7,23}, {-1,27}, {-5,24}, {-11,30} },
    /* the dash */
    { {16,26}, {10,23}, {-4,17}, {2,20}, {-9,23}, {3,17}, {-10,17},
      {-10,14}, {-20,13}, {-8,9}, {-19,6} },
    /* guards */
    { {-3,35}, {-4,29}, {-3,18}, {5,26}, {8,36}, {4,22}, {10,31},
      {3,10}, {5,0}, {-7,9}, {-11,0} },
    { {-1,22}, {-2,17}, {-4,8}, {6,14}, {10,23}, {5,11}, {11,18},
      {6,10}, {5,0}, {-8,7}, {-11,0} },
    /* hurt */
    { {-10,33}, {-6,28}, {1,18}, {1,24}, {9,20}, {-1,22}, {6,16},
      {6,10}, {3,0}, {-2,9}, {-7,0} },
    { {-15,14}, {-10,12}, {3,13}, {-5,20}, {2,24}, {-9,5}, {-4,0},
      {11,19}, {19,24}, {12,13}, {21,15} },
    { {-19,4}, {-12,4}, {2,4}, {-10,2}, {-3,1}, {-14,2}, {-21,1},
      {10,6}, {18,2}, {9,3}, {20,1} },
    { {3,24}, {0,19}, {-4,10}, {6,11}, {9,2}, {5,12}, {8,17},
      {5,12}, {5,0}, {-9,3}, {-14,0} },
    /* won it */
    { {0,37}, {0,31}, {0,19}, {10,34}, {8,46}, {-9,34}, {-7,46},
      {4,10}, {6,0}, {-4,10}, {-6,0} },
    /* running a program */
    { {0,36}, {-1,30}, {-1,18}, {6,37}, {9,48}, {8,23}, {17,22},
      {5,10}, {7,0}, {-5,9}, {-10,0} }
};

#endif

static uint8_t pick_pose(const Fighter *f)
{
    uint8_t start, live, rest, away = f->left ? BJ_IN_RIGHT : BJ_IN_LEFT;

    duel_timing(f->move, &start, &live, &rest);
    switch (f->move) {
    case DM_WALK:
#ifdef GW_C64                            /* nothing runs one into the next */
        if (f->t / 4 & 1) {
            return P_COUNT;
        }
        return f->t & 8 ? P_STEP2 : P_STEP1;
#else
        return (uint8_t)(P_STEP1 + (f->t / 7 & 1));
#endif
    case DM_CROUCH:
        return (uint8_t)(f->in & away ? P_DUCK : P_CROUCH);
    case DM_JUMP:
        return P_JUMP;
    case DM_PUNCH:
        return f->t < start ? P_WIND : f->t < start + live + 4 ? P_PUNCH
                                                               : P_IDLE;
    case DM_KICK:
        return f->t < start || f->t > start + live + 4 ? P_CHAMBER : P_KICK;
    case DM_SWEEP:
        return f->t < start || f->t > start + live + 5 ? P_COIL : P_SWEEP;
    case DM_FLY:
        return P_FLY;
    case DM_SHOT:
        return f->t < start ? P_DRAW : P_SHOOT;
    case DM_SLAM:
        return P_SLAM;
    case DM_DASH:
        return P_DASH;
    case DM_SLIP:
    case DM_CAST:
        return P_CAST;
    case DM_GUARD:
        return f->in & BJ_IN_DOWN ? P_DUCK : P_GUARD;
    case DM_REEL:
        return P_REEL;
    case DM_DOWN:
        return f->y > 4 * DU_ONE ? P_FALL : P_FLAT;
    case DM_RISE:
    case DM_LAND:
        return P_RISE;
    case DM_WIN:
        return P_WIN;
    default:
        return du.ticks / 24 & 1 ? P_BREATH : P_IDLE;
    }
}

#ifndef GW_C64

/* Where each joint is just now: it runs after the pose, so that one runs into
 * the next. In quarters of a pixel. */
static int16_t at[2][J_COUNT][2];
static uint8_t lag[2];                   /* health the bar has yet to lose */
static uint8_t settled;

static void follow(int who, uint8_t which)
{
    int j, k;

    for (j = 0; j < J_COUNT; ++j) {
        for (k = 0; k < 2; ++k) {
            int to = pose[which][j][k] * 4;
            int d = to - at[who][j][k];

            if (!settled || (d > -3 && d < 3)) {
                at[who][j][k] = (int16_t)to;
            } else {
                at[who][j][k] = (int16_t)(at[who][j][k] + d * 9 / 20 +
                                          (d > 0 ? 1 : -1));
            }
        }
    }
}

/* --- the figures ---------------------------------------------------------- */

typedef struct {
    uint8_t lit, dim, glow;      /* near limbs, far limbs, the light off it */
    uint8_t trim;
} Look;

static const Look looks[DS_COUNT + 1] = {
    { C_ORANGE, C_BROWN, C_RED, C_YELLOW },          /* Bulwark             */
    { C_LRED, C_PURPLE, C_PURPLE, C_WHITE },         /* Strobe              */
    { C_LGREEN, C_GREEN, C_DGREY, C_YELLOW },        /* Hive                */
    { C_YELLOW, C_ORANGE, C_BROWN, C_WHITE },        /* Auditor             */
    { C_WHITE, C_LGREY, C_RED, C_LRED },             /* Architect           */
    { C_CYAN, C_LBLUE, C_BLUE, C_WHITE }             /* you                 */
};

typedef struct {
    int x[J_COUNT], y[J_COUNT];
    int dir;                     /* 1 facing right, -1 left                 */
} Body;

static void limb(const Body *b, int a, int k, int z, int thick, int color)
{
    line(b->x[a], b->y[a], b->x[k], b->y[k], thick, color);
    line(b->x[k], b->y[k], b->x[z], b->y[z], thick, color);
}

static void limbs(const Body *b, int near, int fat, int color)
{
    if (near) {
        limb(b, J_HIP, J_KNEE_A, J_FOOT_A, 3 + fat, color);
        rect(b->x[J_FOOT_A] - 1 - fat / 2 + (b->dir < 0 ? -2 : 0),
             b->y[J_FOOT_A] - 1 - fat / 2, 5 + fat, 3 + fat / 2, color);
        limb(b, J_NECK, J_ELBOW_A, J_HAND_A, 3 + fat, color);
        rect(b->x[J_HAND_A] - 2 - fat / 2, b->y[J_HAND_A] - 2 - fat / 2,
             5 + fat, 5 + fat, color);
    } else {
        limb(b, J_HIP, J_KNEE_B, J_FOOT_B, 3 + fat, color);
        rect(b->x[J_FOOT_B] - 1 - fat / 2 + (b->dir < 0 ? -2 : 0),
             b->y[J_FOOT_B] - 1 - fat / 2, 5 + fat, 3 + fat / 2, color);
        limb(b, J_NECK, J_ELBOW_B, J_HAND_B, 2 + fat, color);
        rect(b->x[J_HAND_B] - 2 - fat / 2, b->y[J_HAND_B] - 2 - fat / 2,
             4 + fat, 4 + fat, color);
    }
}

/* The netrunner, as in their portrait: a hood, a long jacket, lit eyes, and the
 * lead from the jack behind the ear. What is loose drags behind them. */
static int8_t drag;                      /* how far, in pixels              */

static void runner_loose(const Body *b, const Look *l, int white)
{
    int d = b->dir, hx = b->x[J_HEAD], hy = b->y[J_HEAD];
    int px = b->x[J_HIP], py = b->y[J_HIP], i;
    int flat = b->y[J_HIP] - b->y[J_NECK] < 5;
    int fall = flat ? 3 : 9 - (drag > 4 ? drag / 2 : 0);
    int flap = du.ticks / 9 & 1;

    /* the tails of the jacket */
    for (i = 0; i < 2; ++i) {
        int tx = px - d * (4 + 3 * i + drag), ty = py + fall - 2 * i + flap;

        line(px - d * 2, py - 1, tx, ty, 5, white ? C_WHITE : l->glow);
        line(px - d * 2, py - 1, tx, ty, 2, white ? C_WHITE : C_LBLUE);
    }
    /* the lead, with the traffic running along it */
    for (i = 0; i < 16; ++i) {
        int x = hx - d * (4 + i * (6 + drag) / 9);
        int y = hy + 1 + (flat ? 0 : i * (22 - i) / 9) - drag * i / 14;

        rect(x, y, 1, 1, (i + du.ticks / 2) % 5 ? C_LBLUE : C_WHITE);
    }
}

static void runner_body(const Body *b, const DuelView *v, const Look *l,
                        int white)
{
    int hx = b->x[J_HEAD], hy = b->y[J_HEAD];
    int nx = b->x[J_NECK], ny = b->y[J_NECK];
    int px = b->x[J_HIP], py = b->y[J_HIP];
    int lit = white ? C_WHITE : l->lit, d = b->dir;
    int eyes = du.f[DU_YOU].surge && du.ticks & 4 ? C_YELLOW : v->eyes;

    /* the jacket, open on a dark shirt */
    line(nx, ny + 1, px, py, 11, l->glow);
    line(nx, ny + 1, px, py, 9, white ? C_WHITE : C_LBLUE);
    line(nx + d * 2, ny + 1, px + d * 2, py - 1, 3, C_BLACK);
    line(nx, ny + 1, px, py - 1, 1, lit);
    /* the hood, up, with its point behind */
    rect(hx - 6, hy - 5, 12, 11, l->glow);
    rect(hx - 4, hy - 7, 8, 14, l->glow);
    rect(hx - 5, hy - 4, 10, 9, lit);
    rect(hx - 3, hy - 6, 6, 12, lit);
    line(hx - d * 3, hy - 5, hx - d * 7, hy - 3, 3, lit);
    /* a face in the dark of it: two lights, and a chin */
    rect(d > 0 ? hx - 1 : hx - 5, hy - 3, 6, 7, C_BLACK);
    rect(d > 0 ? hx : hx - 4, hy + 1, 4, 3, white ? C_WHITE : v->skin);
    rect(d > 0 ? hx : hx - 2, hy - 1, 2, 2, eyes);
    rect(d > 0 ? hx + 3 : hx - 5, hy - 1, 2, 2, eyes);
}

static void sysop_body(const Body *b, uint8_t style, const Look *l, int white)
{
    int hx = b->x[J_HEAD], hy = b->y[J_HEAD];
    int nx = b->x[J_NECK], ny = b->y[J_NECK];
    int px = b->x[J_HIP], py = b->y[J_HIP];
    int lit = white ? C_WHITE : l->lit;
    int trim = white ? C_WHITE : l->trim;
    int d = b->dir, i;

    switch (style) {
    case DS_BULWARK:                     /* a door with a head */
        line(nx, ny + 1, px, py, 15, lit);
        line(nx, ny + 1, px, py, 13, white ? C_WHITE : C_DGREY);
        line(nx, ny + 3, (nx + px) / 2, (ny + py) / 2 + 1, 7, C_BLACK);
        line(nx, ny + 3, (nx + px) / 2, (ny + py) / 2 + 1, 3, trim);
        rect(hx - 5, hy - 4, 10, 9, l->glow);
        rect(hx - 4, hy - 3, 8, 7, lit);
        rect(hx + (d > 0 ? -1 : -4), hy - 1, 5, 2, C_BLACK);
        break;
    case DS_STROBE:                      /* a rail with a visor */
        line(nx, ny, px, py, 8, l->glow);
        line(nx, ny, px, py, 6, lit);
        for (i = 0; i < 3; ++i) {        /* bars that chase each other */
            int k = (i * 4 + du.ticks / 4) % 12;

            rect(nx + (px - nx) * k / 12 - 2, ny + (py - ny) * k / 12, 5, 1,
                 C_WHITE);
        }
        rect(hx - 4, hy - 5, 8, 10, l->glow);
        rect(hx - 3, hy - 4, 6, 8, lit);
        rect(hx + (d > 0 ? -2 : -5), hy - 2, 7, 3,
             du.f[1].surge && du.ticks & 4 ? C_YELLOW : trim);
        line(hx - d * 2, hy - 4, hx - d * 7, hy - 9, 2, trim);
        break;
    case DS_HIVE:                        /* an insect in a lab coat */
        line(nx, ny, px, py, 11, l->glow);
        line(nx, ny, px, py, 9, lit);
        for (i = 0; i < 3; ++i) {
            rect(nx + (px - nx) * i / 3 - 4, ny + (py - ny) * i / 3 + 2, 9, 1,
                 C_BLACK);
        }
        rect(hx - 5, hy - 4, 10, 8, l->glow);
        rect(hx - 4, hy - 3, 8, 6, lit);
        rect(hx - 3, hy + 3, 6, 2, lit);
        rect(hx + (d > 0 ? 0 : -4), hy - 2, 4, 4, trim);
        rect(hx + (d > 0 ? 2 : -4), hy - 1, 2, 2, C_BLACK);
        line(hx - 1, hy - 4, hx + d * 4, hy - 9, 1, lit);
        line(hx - 1, hy - 4, hx - d * 3, hy - 10, 1, lit);
        break;
    case DS_AUDITOR:                     /* a suit and a hat */
        line(nx, ny, px, py, 11, l->glow);
        line(nx, ny, px, py, 9, C_DGREY);
        line(nx + d, ny, (nx + px) / 2 + d, (ny + py) / 2, 3, C_WHITE);
        line(nx + d, ny + 1, (nx + px) / 2 + d, (ny + py) / 2, 1, C_RED);
        rect(hx - 4, hy - 3, 8, 8, white ? C_WHITE : C_LGREY);
        rect(hx + (d > 0 ? 0 : -4), hy - 1, 4, 2, C_BLACK);
        rect(hx - 7, hy - 4, 14, 2, lit);
        rect(hx - 4, hy - 9, 8, 6, lit);
        rect(hx - 4, hy - 5, 8, 1, C_BLACK);
        break;
    default:                             /* black ice, and a crown */
        line(nx, ny, px, py, 13, l->glow);
        line(nx, ny, px, py, 11, white ? C_WHITE : C_BLACK);
        line(nx, ny, px, py, 1, trim);
        for (i = 0; i < 4; ++i) {
            rect(nx + (px - nx) * i / 4 - 4, ny + (py - ny) * i / 4 + 2, 9, 1,
                 i == (du.ticks / 6 & 3) ? C_WHITE : l->glow);
        }
        rect(hx - 6, hy - 5, 12, 11, l->glow);
        rect(hx - 5, hy - 4, 10, 9, white ? C_WHITE : C_BLACK);
        rect(hx + (d > 0 ? -2 : -4), hy - 2, 6, 2, trim);
        for (i = -1; i <= 1; ++i) {
            line(hx + i * 5, hy - 5, hx + i * 7, hy - (i ? 10 : 12), 2, lit);
        }
        break;
    }
}

static void figure(int who, const DuelView *v)
{
    const Fighter *f = &du.f[who];
    const Look *l = &looks[who == DU_YOU ? DS_COUNT : du.cfg.style];
    int x = f->x / DU_ONE + shake_x, y = FLOOR_Y - f->y / DU_ONE, j, i;
    int white = du.freeze > 2 && (f->move == DM_REEL || f->move == DM_DOWN);
    Body b;

    b.dir = f->left ? -1 : 1;
    for (j = 0; j < J_COUNT; ++j) {
        b.x[j] = x + b.dir * at[who][j][0] / 4;
        b.y[j] = y - at[who][j][1] / 4;
    }
    /* a shadow, smaller the higher they are */
    i = 14 - f->y / DU_ONE / 7;
    rect(x - i, FLOOR_Y + 2, 2 * i, 2, C_BLACK);

    if (f->move == DM_DASH) {            /* what the dash leaves behind */
        for (i = 1; i < 4; ++i) {
            line(b.x[J_NECK] - b.dir * i * 13, b.y[J_NECK] + 2 * i,
                 b.x[J_HIP] - b.dir * i * 13, b.y[J_HIP], 5 - i,
                 i == 1 ? l->dim : l->glow);
        }
    }
    /* just up, and nothing can touch them */
    if (f->safe && f->move != DM_DOWN && f->move != DM_DASH &&
        du.ticks & 2) {
        return;
    }
    if (who == DU_YOU) {
        runner_loose(&b, l, white);
    }
    limbs(&b, 0, 2, l->glow);
    limbs(&b, 0, 0, white ? C_WHITE : l->dim);
    if (who == DU_YOU) {
        runner_body(&b, v, l, white);
    } else {
        sysop_body(&b, du.cfg.style, l, white);
    }
    limbs(&b, 1, 2, l->glow);
    limbs(&b, 1, 0, white ? C_WHITE : l->lit);

    if (f->surge && du.ticks & 4) {      /* running hot */
        for (i = 0; i < 4; ++i) {
            rect(x - 14 + (du.ticks * 5 + i * 9) % 28,
                 y - 6 - (du.ticks * 3 + i * 13) % 38, 1, 5, C_YELLOW);
        }
    }
    if (f->slow) {                       /* wading through it */
        for (i = 0; i < 5; ++i) {
            rect(x - 13 + i * 6, y - (du.ticks / 3 + i * 17) % 42, 2, 2,
                 C_LBLUE);
        }
    }
    if ((f->move == DM_CAST || f->move == DM_SLIP) && f->t < 16) {
        i = f->t / 2;
        line(b.x[J_HAND_A] - i, b.y[J_HAND_A], b.x[J_HAND_A] + i,
             b.y[J_HAND_A], 1, C_WHITE);
        line(b.x[J_HAND_A], b.y[J_HAND_A] - i, b.x[J_HAND_A],
             b.y[J_HAND_A] + i, 1, C_WHITE);
    }
    if (f->move == DM_SHOT && f->t < 9) {
        i = f->t / 2;
        rect(b.x[J_HAND_A] - i / 2, b.y[J_HAND_A] - i / 2, i + 1, i + 1,
             C_YELLOW);
    }
}

void duel_draw_sysop(int x, int y, uint8_t style)
{
    const Look *l = &looks[style % DS_COUNT];
    Body b;
    int j;

    b.dir = -1;
    for (j = 0; j < J_COUNT; ++j) {
        b.x[j] = x - PANE_X - pose[P_IDLE][j][0];
        b.y[j] = y - PANE_Y - pose[P_IDLE][j][1];
    }
    limbs(&b, 0, 2, l->glow);
    limbs(&b, 0, 0, l->dim);
    sysop_body(&b, style, l, 0);
    limbs(&b, 1, 2, l->glow);
    limbs(&b, 1, 0, l->lit);
}

/* --- what is in the air --------------------------------------------------- */

static void bolt(const DuelShot *s)
{
    int x = s->x / DU_ONE + shake_x, d = s->left ? -1 : 1, i, k;
    uint8_t lo, hi;
    int top, h;

    duel_band(s->kind, &lo, &hi);
    top = FLOOR_Y - hi;
    h = hi - lo;
    switch (s->kind) {
    case DB_PULSE:
        rect(x - 3 - (d > 0 ? 8 : -4), top + 2, 8, 2, C_BLUE);
        rect(x - 3 - (d > 0 ? 4 : -2), top + 1, 5, 4, C_LBLUE);
        rect(x - 3, top, 7, 6, C_CYAN);
        rect(x - 1, top + 2, 4, 2, C_WHITE);
        break;
    case DB_PIERCE:
        rect(d > 0 ? x - 26 : x, top + 1, 26, 4, C_PURPLE);
        rect(d > 0 ? x - 22 : x - 2, top + 2, 24, 2, C_WHITE);
        break;
    case DB_ARC:
        for (i = 0; i < h; ++i) {
            int bend = (i - h / 2) * (i - h / 2) / 34;

            rect(x - d * bend - 2, top + i, 5, 1, C_BLUE);
            rect(x - d * bend - (d > 0 ? 0 : 1), top + i, 2, 1,
                 (i + du.ticks / 2) % 5 ? C_CYAN : C_WHITE);
        }
        break;
    case DB_WALL:
        rect(x - 6, top - 1, 12, h + 1, C_RED);
        for (i = 0; i * 5 < h; ++i) {
            for (k = 0; k < 2; ++k) {
                rect(x - 5 + k * 6 - (i & 1 ? 2 : 0) + (k && i & 1 ? 1 : 0),
                     top + i * 5, 4, 4, s->hp > 1 ? C_ORANGE : C_BROWN);
            }
        }
        rect(x + d * 5 - 1, top - 1, 2, h + 1, C_YELLOW);
        break;
    case DB_ICE:
        i = (du.ticks / 3) & 3;
        rect(x - 5, top + 1, 11, 7, C_LBLUE);
        rect(x - 3, top - 1, 7, 11, C_LBLUE);
        rect(x - 3, top + 1, 7, 7, C_CYAN);
        rect(x - 1 + d, top + 3, 3, 3, C_LRED);
        rect(x - 8 - i, top - 1 + (i & 1), 5 + i, 1, C_WHITE);
        rect(x + 4, top - 1 + (i & 1), 5 + i, 1, C_WHITE);
        break;
    case DB_MOAT:
        if (s->t < DU_MOAT_WARN) {
            k = s->t / 4 & 1 ? C_LRED : C_YELLOW;
            rect(x - DU_MOAT_HALF, FLOOR_Y + 1, 2 * DU_MOAT_HALF, 2, k);
            for (i = 0; i < 3; ++i) {    /* arrows: get off it */
                rect(x - 1 - i, FLOOR_Y - 8 + i, 1, 1, k);
                rect(x + i, FLOOR_Y - 8 + i, 1, 1, k);
            }
            text(x - 4, FLOOR_Y + 6, "!", k);
        } else {
            rect(x - DU_MOAT_HALF - 1, FLOOR_Y, 2 * DU_MOAT_HALF + 2, 13,
                 C_RED);
            rect(x - DU_MOAT_HALF, FLOOR_Y, 2 * DU_MOAT_HALF, 12, C_BLACK);
            for (i = 0; i < 5; ++i) {
                rect(x - 13 + i * 6, FLOOR_Y + 10 - (du.ticks / 2 + i * 5) % 9,
                     1, 3, C_LRED);
            }
        }
        break;
    default:
        break;
    }
}

/* --- the place ------------------------------------------------------------ */

/* Whose system it is, by the light in it. */
static const uint8_t sky[DS_COUNT] = {
    C_RED, C_PURPLE, C_GREEN, C_BROWN, C_BLUE
};

static void arena(const DuelView *v)
{
    int x, y, i, tint = sky[du.cfg.style];
    int roll = v->clock / 2;

    /* columns of data coming down the back wall */
    for (i = 0; i < 26; ++i) {
        int len = 3 + i * 7 % 5;
        int down = (roll * (1 + i % 3) / 2 + i * 37) % 120;

        for (y = 0; y < len; ++y) {
            int at_y = 24 + down - y * 6;

            if (at_y >= 24 && at_y < HORIZON - 3) {
                rect(i * 8 + 3, at_y, (i + y) & 1 ? 1 : 3, 4,
                     y ? tint : C_DGREY);
            }
        }
    }
    rect(0, HORIZON, BJ_PANE_W, 1, tint);
    /* the grid, running to the horizon */
    for (i = -9; i <= 9; ++i) {
        line(104 + i * 11 + shake_x, HORIZON + 1, 104 + i * 38 + shake_x,
             BJ_PANE_H - 18, 1, tint);
    }
    for (i = 0; i < 5; ++i) {
        static const uint8_t row[5] = { 4, 10, 18, 28, 39 };

        rect(0, HORIZON + row[i], BJ_PANE_W, 1, i == 3 ? C_LBLUE : tint);
    }
    /* the ends of it */
    for (x = 0; x < 2; ++x) {
        rect(x ? BJ_PANE_W - 3 : 0, 40, 3, FLOOR_Y - 38, tint);
        rect(x ? BJ_PANE_W - 2 : 1, 40, 1, FLOOR_Y - 38, C_LBLUE);
    }
}

static void bar(int right, int y, int h, int value, int was, int max,
                int color)
{
    int w = max ? (value * BAR_W + max - 1) / max : 0;
    int k = max ? (was * BAR_W + max - 1) / max : 0;
    int x = right ? BJ_PANE_W - BAR_W - 1 : 1;

    rect(x - 1, y - 1, BAR_W + 2, h + 2, C_MGREY);
    rect(x, y, BAR_W, h, C_BLACK);
    /* both run down towards the middle's far side */
    rect(right ? x : x + BAR_W - k, y, k, h, C_WHITE);
    rect(right ? x : x + BAR_W - w, y, w, h, color);
}

static void status(const DuelView *v)
{
    char buf[4];
    int i;

    for (i = 0; i < 2; ++i) {
        const Fighter *f = &du.f[i];
        int max = du.cfg.hp[i], pct = f->hp * 100 / max, n, k;

        if (!settled || lag[i] < f->hp) {
            lag[i] = f->hp;
        } else if (lag[i] > f->hp && !(v->clock & 1)) {
            --lag[i];
        }
        bar(i, 9, 6, f->hp, lag[i], max,
            pct > 50 ? C_LGREEN : pct > 25 ? C_YELLOW : C_LRED);
        bar(i, 18, 2, f->power, 0, du.cfg.power[i],
            i == DU_YOU && v->dry & 4 ? C_LRED : C_CYAN);
#ifndef GW_C64
        if (v->lone) {
            continue;
        }
#endif
        n = (i ? v->lost : v->won) + (du.outro && du.winner == i);
        for (k = 0; k < 2; ++k) {        /* rounds, next to the clock */
            int x = i ? BJ_PANE_W - BAR_W - 1 + k * 7 : BAR_W - 5 - k * 7;

            rect(x, 1, 5, 5, k < n ? C_YELLOW : C_DGREY);
            rect(x + 1, 2, 3, 3, k < n ? C_WHITE : C_BLACK);
        }
    }
    text(0, 0, v->name, C_CYAN);
    text(BJ_PANE_W - 8 * (int)strlen(DUEL_NAME[du.cfg.style]), 0,
         DUEL_NAME[du.cfg.style], looks[du.cfg.style].lit);
    snprintf(buf, sizeof buf, "%2u", (unsigned)(du.clock + 49) / 50 % 100u);
    text(96, 9, buf, du.clock < 500 && du.clock / 25 & 1 ? C_LRED : C_WHITE);
}

static void sparks(const DuelView *v)
{
    static const int8_t ray[8][2] = {
        { 4, 0 }, { 3, 3 }, { 0, 4 }, { -3, 3 }, { -4, 0 }, { -3, -3 },
        { 0, -4 }, { 3, -3 }
    };
    int i, k;

    for (i = 0; i < DV_SPARKS; ++i) {
        int x = v->spark[i].x, y = v->spark[i].y, a = v->spark[i].age;
        int kind = v->spark[i].kind;

        if (!kind) {
            continue;
        }
        for (k = 0; k < 8; ++k) {
            int r = 1 + a, far = kind == DK_HIT ? r + 3 : r + 1;

            line(x + ray[k][0] * r / 3, y + ray[k][1] * r / 3,
                 x + ray[k][0] * far / 3, y + ray[k][1] * far / 3,
                 kind == DK_HIT && a < 5 ? 2 : 1,
                 kind == DK_GUARD ? C_LBLUE : a < 4 ? C_WHITE
                     : a < 8 ? C_YELLOW : C_ORANGE);
        }
        if (kind == DK_GUARD && a < 6) {
            rect(x - 1, y - 9, 2, 18, C_CYAN);
        }
    }
}

#endif

/* --- words ---------------------------------------------------------------- */

/* The C64 keeps each line on a row of cells, so that no two share colours. */
#ifdef GW_C64
enum { CARD_TOP = 8, CARD_NEXT = 8, CARD_RULE = 27, CARD_MOVES = 32,
       CARD_GAP = 8, CARD_FIRE = 8, CARD_NOTE = 16, CALL_Y = 48, OVER_Y = 48,
       HALT_Y = 48, WAY_Y = 64, WAY_NEXT = 8 };
#else
enum { CARD_TOP = 0, CARD_NEXT = 9, CARD_RULE = 29, CARD_MOVES = 36,
       CARD_GAP = 3, CARD_FIRE = 5, CARD_NOTE = 14, CALL_Y = 50, OVER_Y = 44,
       HALT_Y = 58, WAY_Y = 72, WAY_NEXT = 11 };
#endif

static void foot(const DuelView *v)
{
#ifndef GW_C64
    rect(0, BJ_PANE_H - 17, BJ_PANE_W, 17, C_BLACK);
#endif
    if (du.cross_warn) {
        middle(136, "SIGNAL_INVERT: HOLD ON", v->clock & 8 ? C_YELLOW
                                                          : C_LRED);
    } else if (du.cross) {
        middle(136, "LEFT IS RIGHT!", v->clock & 8 ? C_YELLOW : C_LRED);
    } else if (v->dry) {
        middle(136, "NOT ENOUGH POWER", C_LRED);
    } else if (du.running) {
        middle(136, "AUTORUN.SH IS FIGHTING", C_LGREEN);
    } else {
        middle(136, "HOLD AWAY TO GUARD", C_MGREY);
    }
    if (du.running) {
        middle(144, "TOUCH THE STICK: TAKE OVER", C_DGREY);
    } else if (du.cfg.autorun) {
        middle(144, "R: AUTORUN.SH", C_DGREY);
    }
}

static void card(const DuelView *v)
{
    static const uint8_t name_color[DS_COUNT] = {
        C_ORANGE, C_LRED, C_LGREEN, C_YELLOW, C_WHITE
    };
    static const char *const shot[BJ_ATK_COUNT] = {
        "PULSE_SHOT", "PIERCE_BEAM", "ARC_WAVE"
    };
    static const char *const odds[3] = {
        "YOU HAVE THE EDGE", "AN EVEN MATCH", "OUT OF YOUR LEAGUE"
    };
    static const uint8_t odds_color[3] = { C_LGREEN, C_YELLOW, C_LRED };
    static const struct {
        const char *keys, *what;
        uint8_t kit, special;
    } row[] = {
        { "HOLD AWAY", "GUARD", 0, 0 },
        { "FIRE", "PUNCH", 0, 0 },
        { "TOWARD+FIRE", "KICK", 0, 0 },
        { "DOWN+FIRE", "SWEEP", 0, 0 },
        { "UP, THEN FIRE", "JUMP KICK", 0, 0 },
        { "AWAY+FIRE", 0, 0, 1 },
        { "UP, DOWN+FIRE", "GROUND_SLAM", DU_HAS_SLAM, 1 },
        { "TOWARD TWICE", "PHASE_DASH", DU_HAS_DASH, 1 },
        { "AWAY TWICE", "CLOCK_SLIP", DU_HAS_SLIP, 1 }
    };
    char buf[28];
    int i, y = CARD_TOP + CARD_MOVES;

    snprintf(buf, sizeof buf, "%s, SEC %u SYS-OP", DUEL_NAME[du.cfg.style],
             du.cfg.sec % 100u);
    middle(CARD_TOP, buf, name_color[du.cfg.style]);
    middle(CARD_TOP + CARD_NEXT, DUEL_HABIT[du.cfg.style], C_WHITE);
    middle(CARD_TOP + 2 * CARD_NEXT, odds[v->odds % 3],
           odds_color[v->odds % 3]);
    rect(0, CARD_TOP + CARD_RULE, BJ_PANE_W, 1, C_DGREY);
    for (i = 0; i < 9; ++i, y += CARD_NEXT) {
        int have = !row[i].kit || (du.cfg.kit & row[i].kit);

        if (i == 5) {
            y += CARD_GAP;
        }
        text(0, y, row[i].keys, have ? C_LGREY : C_DGREY);
        text(112, y, row[i].what ? row[i].what
                                 : shot[du.cfg.program % BJ_ATK_COUNT],
             !have ? C_DGREY : row[i].special ? C_CYAN : C_WHITE);
    }
    rect(0, y + (CARD_FIRE + 1) / 2 - 2, BJ_PANE_W, 1, C_DGREY);
    if (v->clock & 32) {
        middle(y + CARD_FIRE, du.cfg.autorun ? "FIRE: FIGHT  R: AUTORUN"
                                     : "FIRE: FIGHT", C_LGREEN);
    }
    if (v->drill) {
        middle(y + CARD_NOTE, "NOTHING HERE COUNTS", C_MGREY);
#ifndef GW_C64
    } else if (v->lone && !(v->lone & DV_FATAL)) {
        middle(y + CARD_NOTE, "THE LOSER DROPS HALF", C_YELLOW);
    } else if (v->lone) {
        middle(y + CARD_NOTE, "LOSE, AND YOU ARE OUT", C_LRED);
#endif
    } else {
        middle(y + CARD_NOTE, "LOSE, AND THE JOB IS OVER", C_LRED);
    }
}

static void calls(const DuelView *v)
{
    static const uint8_t gold[3] = { C_WHITE, C_YELLOW, C_ORANGE };
    static const uint8_t ice[3] = { C_WHITE, C_CYAN, C_LBLUE };
    static const uint8_t blood[3] = { C_WHITE, C_LRED, C_RED };
    char buf[12];

    if (du.intro > 18) {
        snprintf(buf, sizeof buf, "ROUND %u", (v->won + v->lost + 1) % 10u);
#ifndef GW_C64
        if (v->lone) {
            snprintf(buf, sizeof buf, "DUEL");
        }
#endif
        title(CALL_Y, buf, ice, 3);
    } else if (du.intro || du.ticks < 16) {
        title(CALL_Y, "FIGHT!", gold, 3);
    } else if (du.outro && du.outro < DU_OUTRO - 14) {
        int won = du.winner == DU_YOU;

        title(OVER_Y, du.clock ? "K.O." : "TIME", won ? gold : blood, 3);
#ifndef GW_C64
        if (v->lone) {
            middle(72, won ? v->lone & DV_ENDS ? "THE SYSTEM IS YOURS"
                                               : "THEY LOSE HALF THEIR SIGNAL"
                           : v->lone & DV_FATAL ? "YOU ARE LOCKED OUT"
                                                : "YOU LOSE HALF YOUR SIGNAL",
                   won ? C_LGREEN : C_LRED);
            return;
        }
#endif
        middle(72, won ? v->won + 1 < MIS_ROUNDS ? "ROUND TO YOU"
                                                 : "YOU BEAT THEM"
                       : v->lost + 1 < MIS_ROUNDS ? "ROUND LOST"
                                                  : "THEY BEAT YOU",
               won ? C_LGREEN : C_LRED);
    }
}

/* Stopped, with two ways on. */
static void halted(const DuelView *v)
{
    const char *way[2];
    int i;

    way[0] = "FIGHT ON";
    way[1] = v->drill ? "END TRAINING" : "PULL THE CREW OUT";

#ifndef GW_C64
    rect(18, 52, BJ_PANE_W - 36, 46, C_LGREY);
    rect(19, 53, BJ_PANE_W - 38, 44, C_BLACK);
#endif
    middle(HALT_Y, "ON HOLD", C_YELLOW);
    for (i = 0; i < 2; ++i) {
        int on = v->halt == i + 1;

        if (on) {
            text(24, WAY_Y + i * WAY_NEXT, ">", C_WHITE);
        }
        text(40, WAY_Y + i * WAY_NEXT, way[i], i ? on ? C_LRED : C_RED
                                        : on ? C_LGREEN : C_GREEN);
    }
}

int duel_view_way(int y)
{
    return y >= 70 && y < 81 ? 1 : y >= 81 && y < 93 ? 2 : 0;
}

#ifdef GW_C64

/* What would go across the middle, by number: calls() and halted(). */
static uint8_t wanted_words(const DuelView *v)
{
    return v->halt ? 8 + v->halt
         : du.intro > 18 ? 1 + v->won + v->lost
         : du.intro || du.ticks < 16 ? 4
         : du.outro && du.outro < DU_OUTRO - 14
             ? 5 + (du.winner == DU_YOU) + (du.clock ? 2 : 0) : WORDS_NONE;
}

void duel_draw(const DuelView *v)
{
    uint8_t look[2], i;

    duel64_load(du.cfg.style);
    if (v->card) {
        i = (uint8_t)(v->clock & 32);
        gfx_mix(&du.cfg, sizeof du.cfg);
        gfx_mix(&v->odds, 1);
        gfx_mix(&v->halt, 1);
        gfx_mix(&i, 1);
        if (gfx_panel(PN_PANE)) {
            if (v->halt) {
                halted(v);
            } else {
                card(v);
            }
        }
        return;
    }
    duel64_bars(v);
    look[0] = (uint8_t)(du.cross_warn ? 1 : du.cross ? 2 : v->dry ? 3 : 4);
    look[1] = (uint8_t)(du.running << 1 | (look[0] < 3 && v->clock & 8));
    gfx_mix(look, 2);
    if (gfx_panel(PN_FOOT)) {
        foot(v);
    }
    if (duel64_place(v, wanted_words(v))) {
        if (v->halt) {
            halted(v);
        } else {
            calls(v);
        }
    }
    look[0] = pick_pose(&du.f[DU_YOU]);
    look[1] = pick_pose(&du.f[DU_SYSOP]);
    /* whoever is hitting goes in front */
    i = du.f[DU_YOU].move == DM_REEL || du.f[DU_YOU].move == DM_DOWN;
    duel64_figures(v, look, i ? DU_SYSOP : DU_YOU);
}

#else

void duel_draw(const DuelView *v)
{
    int i;

    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    if (v->card) {
        settled = 0;
        card(v);
        if (v->halt) {
            halted(v);
        }
        gfx_noclip();
        return;
    }
    if (du.intro >= DU_INTRO - 1) {
        settled = 0;
    }
    shake_x = v->shake ? (v->shake & 2 ? 2 : -2) : 0;
    if (!settled || (!du.freeze && !v->halt)) {
        follow(DU_YOU, pick_pose(&du.f[DU_YOU]));
        follow(DU_SYSOP, pick_pose(&du.f[DU_SYSOP]));
        /* forwards of the way they face, eased; a jump lifts it as well */
        i = du.f[DU_YOU].vx * (du.f[DU_YOU].left ? -1 : 1) / 4;
        i = du.f[DU_YOU].move == DM_DASH ? 14 : i > 8 ? 8 : i < -5 ? -5 : i;
        drag = (int8_t)(settled ? drag + (i > drag) - (i < drag) : 0);
    }
    arena(v);
    for (i = 0; i < DU_BOLTS; ++i) {
        if (du.bolt[i].kind == DB_MOAT) {
            bolt(&du.bolt[i]);
        }
    }
    /* whoever is hitting goes in front */
    i = du.f[DU_YOU].move == DM_REEL || du.f[DU_YOU].move == DM_DOWN;
    figure(i ? DU_YOU : DU_SYSOP, v);
    figure(i ? DU_SYSOP : DU_YOU, v);
    for (i = 0; i < DU_BOLTS; ++i) {
        if (du.bolt[i].kind && du.bolt[i].kind != DB_MOAT) {
            bolt(&du.bolt[i]);
        }
    }
    sparks(v);
    rect(0, 0, BJ_PANE_W, 22, C_BLACK);
    status(v);
    foot(v);
    if (v->halt) {
        halted(v);
    } else {
        calls(v);
    }
    settled = 1;
    gfx_noclip();
}

#endif

static void spark(DuelView *v, uint8_t kind, int x, int y)
{
    int i, old = 0;

    for (i = 1; i < DV_SPARKS; ++i) {
        if (!v->spark[i].kind || v->spark[i].age > v->spark[old].age) {
            old = i;
        }
        if (!v->spark[old].kind) {
            break;
        }
    }
    v->spark[old].kind = kind;
    v->spark[old].age = 0;
    v->spark[old].x = (int16_t)x;
    v->spark[old].y = (int16_t)y;
}

void duel_view_tick(DuelView *v)
{
    int i;

    for (i = 0; i < DV_SPARKS; ++i) {
        if (v->spark[i].kind && ++v->spark[i].age > 11) {
            v->spark[i].kind = DK_NONE;
        }
    }
    if (v->dry) {
        --v->dry;
    }
    if (v->shake) {
        --v->shake;
    }
    if (du.events & DU_EV_DRY) {
        v->dry = 40;
    }
    for (i = 0; i < 2; ++i) {
        const Fighter *f = &du.f[i], *e = &du.f[!i];
        int x = (f->x + (e->x - f->x) / 4) / DU_ONE;
        int y = FLOOR_Y - f->y / DU_ONE -
                (e->move == DM_SWEEP ? 6 : e->move == DM_KICK ? 20 : 29);

        if ((du.events & DU_EV_HIT) && !f->t &&
            (f->move == DM_REEL || f->move == DM_DOWN)) {
            spark(v, DK_HIT, x, y);
            if (f->move == DM_DOWN) {
                v->shake = 10;
            }
        } else if ((du.events & DU_EV_BLOCK) && !f->t &&
                   f->move == DM_GUARD) {
            spark(v, DK_GUARD, x, y);
        }
    }
    if (du.events & DU_EV_BREAK) {
        const Fighter *f = &du.f[DU_YOU];

        spark(v, DK_BREAK, f->x / DU_ONE + (f->left ? -28 : 28),
              FLOOR_Y - f->y / DU_ONE - 20);
    }
    if (du.events & DU_EV_SLAM) {
        v->shake = 14;
    }
}
