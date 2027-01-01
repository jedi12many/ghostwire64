/* Drawing the Sys-Op fight on the C64. See duel64.h; the art is from
 * duel_art.py. */
#include "duel64.h"

#include <stdio.h>
#include <string.h>

#include "duel.h"
#include "gfx.h"
#include "shell.h"
#include "shell64.h"

#ifdef __CC65__
#define COLORS   ((uint8_t *)0x0400)     /* of the picture being drawn      */
#define VIC(r)   (*(volatile uint8_t *)(0xD000 + (r)))
#else
static uint8_t COLORS[1000];
static uint8_t vic[64];
#define VIC(r)   vic[r]
#endif

/* As in duel_art.py. */
#define POSES      26
#define RUNNER     DS_COUNT              /* the netrunner is after them     */
#define FLASH_PAGE (duel_page + (DS_COUNT + 1) * (POSES + 1))
#define PLACE_PAGE (FLASH_PAGE + 1)
#define PLACE_ROWS 14
#define PLACE_COLS 26
#define PLACE_ROW  3                     /* of the pane; and on the screen  */
#define PLACE_TOP  (PANE_Y / 8 + PLACE_ROW)
#define PLACE_Y    (PLACE_ROW * 8)
#define WALL_ROWS  8

#define FLOOR_Y    122                   /* pane, where feet go             */
#define BAR_W      88

/* The two of them facing left, where the title's city is kept otherwise. */
#define MIRRORED   KEPT_AT

static uint8_t where[2][POSES * 8];      /* by who and pose: four x and y   */
static uint8_t loaded;                   /* 1 + the style                   */
static uint8_t placed;                   /* and in KEEP_STAGE               */
static uint8_t base[WALL_ROWS * PLACE_COLS];      /* the wall's colours     */

static const uint8_t ink_of[DS_COUNT + 1] = {
    C_ORANGE, C_LRED, C_LGREEN, C_YELLOW, C_LGREY, C_CYAN
};

/* --- the art -------------------------------------------------------------- */

/* Four sprites, so that they face the other way. */
static void mirror(uint8_t *p)
{
    static const uint8_t swap[16] = {    /* two dots in half a byte */
        0, 4, 8, 12, 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15
    };
    uint8_t i, j, a, b;

    for (i = 4; i; --i, ++p) {
        for (j = 21; j; --j, p += 3) {
            a = p[0];
            b = p[2];
            p[0] = (uint8_t)(swap[b & 15] << 4 | swap[b >> 4]);
            p[2] = (uint8_t)(swap[a & 15] << 4 | swap[a >> 4]);
            a = p[1];
            p[1] = (uint8_t)(swap[a & 15] << 4 | swap[a >> 4]);
        }
    }
}

static unsigned art_of(uint8_t fig)
{
    return duel_page + (unsigned)fig * (POSES + 1);
}

void duel64_load(uint8_t style)
{
    uint8_t page[256], who, pose;
    unsigned from, to;

    if (!gfx_borrow_city()) {
        loaded = 0;                      /* the title has been up since */
    }
    if (loaded == style + 1) {
        return;
    }
    for (who = loaded ? DU_SYSOP : DU_YOU; who < 2; ++who) {
        from = art_of(who == DU_YOU ? RUNNER : style);
        to = MIRRORED + (who ? POSES : 0);
        reu_get(where[who], from, POSES * 8);
        for (pose = 0; pose < POSES; ++pose) {
            ++from;
            reu_get(page, from, 256);
            mirror(page);
            reu_put(page, to, 256);
            ++to;
        }
    }
    loaded = (uint8_t)(style + 1);
}

/* --- the figures ---------------------------------------------------------- */

/* The sprites are whoever is in front in 1 to 4, and the other in 5, 6, 7 and
 * 0, which is what a flash takes when there is one: nothing hides that. */
#define FRONT 1
#define REAR  5

#define OVER  8                          /* most of them is empty that far  */

static const uint8_t bit_of[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

static void fetch(uint8_t slot, unsigned page, uint8_t at, uint8_t len)
{
    reu_at = at;
    reu_get(spr_bits(slot), page, len);
    reu_at = 0;
}

/* Where a sprite goes; left and top are the pane's. */
static void put(uint8_t slot, int left, int top, uint8_t ink)
{
    uint8_t bit = bit_of[slot];

    left += 24 + PANE_X;
    top += 50 + PANE_Y;
    if (left < 0 || top < 0 || top > 250) {
        return;
    }
    spr_x[slot] = (uint8_t)left;
    spr_y[slot] = (uint8_t)top;
    spr_ink[slot] = ink;
    spr_on |= bit;
    if (left > 255) {
        spr_hi |= bit;
    }
}

/* What each has on: their own colour, or what is being done to them. */
static uint8_t ink_for(uint8_t who, const DuelView *v)
{
    const Fighter *f = &du.f[who];

    if (du.freeze > 2 && (f->move == DM_REEL || f->move == DM_DOWN)) {
        return C_WHITE;
    }
    if (f->surge && du.ticks & 4) {
        return C_YELLOW;
    }
    if (f->slow && v->clock & 8) {
        return C_LBLUE;
    }
    return ink_of[who == DU_YOU ? RUNNER : du.cfg.style];
}

/* The flash that is wanted most: 1 + which of the four it is, with the middle
 * of it and its colour. */
static uint8_t flash(const DuelView *v, int *x, int *y, uint8_t *ink)
{
    uint8_t i, age, best = 255, got = 0;

    for (i = 0; i < DV_SPARKS; ++i) {
        age = v->spark[i].age;
        if (v->spark[i].kind && age < 9 && age < best) {
            best = age;
            *x = v->spark[i].x;
            *y = v->spark[i].y;
            if (v->spark[i].kind == DK_GUARD) {
                got = 4;
                *ink = age < 3 ? C_WHITE : age < 6 ? C_CYAN : C_LBLUE;
            } else {
                got = (uint8_t)(1 + age / 3);
                *ink = age < 3 ? C_WHITE : age < 6 ? C_YELLOW : C_ORANGE;
            }
        }
    }
    for (i = 0; i < 2 && !got; ++i) {
        const Fighter *f = &du.f[i];
        uint8_t dx, dy;

        if (f->move == DM_SHOT && f->t < 9) {
            dx = 21;                         /* at the hand it leaves */
            dy = 29;
        } else if ((f->move == DM_CAST || f->move == DM_SLIP) && f->t < 12) {
            dx = 9;
            dy = 48;
        } else {
            continue;
        }
        got = (uint8_t)(1 + f->t / 5);
        *x = f->x / DU_ONE + (f->left ? -(int)dx : (int)dx);
        *y = FLOOR_Y - f->y / DU_ONE - dy;
        *ink = f->move == DM_SHOT ? C_YELLOW : C_WHITE;
    }
    return got;
}

/* Nothing cuts a sprite off at the pane's edge, so someone who would lie
 * across it is moved in: how far. */
static int nudge(const uint8_t *at, uint8_t left, int x)
{
    uint8_t i;
    int dx, by = 0;

    for (i = 4; i; --i, at += 2) {
        if (at[1]) {
            dx = (int8_t)at[0];
            dx = x + (left ? -24 - dx : dx);
            if (dx + by < -OVER) {
                by = -OVER - dx;
            } else if (dx + by > BJ_PANE_W + OVER - 24) {
                by = BJ_PANE_W + OVER - 24 - dx;
            }
        }
    }
    return by;
}

void duel64_figures(const DuelView *v, const uint8_t *pose, uint8_t front)
{
    static const uint8_t slots[2][4] = { { 1, 2, 3, 4 }, { 5, 6, 7, 0 } };
    unsigned page[2];
    uint8_t key[2], turn, who, i, ink, hit, dy, fetch_it;
    const uint8_t *at;
    int x, y, dx, hx, hy;

    spr_on = spr_hi = 0;
    spr_multi = 0xFF;
    hit = v->halt ? 0 : flash(v, &hx, &hy, &ink);
    if (hit) {
        spr_multi = 0xFE;
        put(0, hx - 12, hy - 10, ink);
    }
    for (turn = 0; turn < 2; ++turn) {
        const Fighter *f;

        who = turn ? !front : front;
        f = &du.f[who];
        key[turn] = (uint8_t)(0x80 | who << 6 | f->left << 5 | pose[who]);
        page[turn] = f->left ? MIRRORED + (who ? POSES : 0) + pose[who]
                             : art_of(who ? du.cfg.style : RUNNER) + 1 +
                               pose[who];
        /* just up, and nothing can touch them */
        if (f->safe && f->move != DM_DOWN && f->move != DM_DASH &&
            v->clock & 2) {
            continue;
        }
        x = f->x / DU_ONE;
        y = FLOOR_Y - f->y / DU_ONE;
        ink = ink_for(who, v);
        at = where[who] + pose[who] * 8;
        x += nudge(at, f->left, x);
        for (i = 0; i < 4; ++i, at += 2) {
            dy = at[1];
            if (!dy || (hit && turn && i == 3)) {
                continue;
            }
            dx = (int8_t)at[0];
            put(slots[turn][i], x + (f->left ? -24 - dx : dx), y - dy, ink);
        }
    }

    /* Now all at once: what is in them, and where they are. */
    fetch_it = key[0] != spr_key[FRONT] || key[1] != spr_key[REAR];
#ifdef __CC65__
    if (fetch_it) {                      /* not while they are being shown */
        while (VIC(0x12) > 90 && VIC(0x12) < 196) {
        }
    }
#endif
    if (key[0] != spr_key[FRONT]) {
        spr_key[FRONT] = key[0];
        fetch(1, page[0], 0, 128);
        fetch(3, page[0], 128, 128);
    }
    if (key[1] != spr_key[REAR]) {
        spr_key[REAR] = key[1];
        fetch(5, page[1], 0, 192);
    }
    i = hit ? hit : key[1];
    if (i != spr_key[0]) {
        spr_key[0] = i;
        if (hit) {
            fetch(0, FLASH_PAGE, (uint8_t)((hit - 1) << 6), 63);
        } else {
            fetch(0, page[1], 192, 63);
        }
    }
    /* a blow shakes the whole picture */
    VIC(0x16) = (uint8_t)(0xC8 | (v->shake && !v->halt ? v->shake & 3 : 0));
    VIC(0x1B) = v->halt ? 0xFF : 0;      /* behind what there is to choose */
    spr_show();
}

/* One of them on their own, on the first four sprites. */
void duel_draw_sysop(int x, int y, uint8_t style)
{
    unsigned page = art_of(style);
    uint8_t at[8], i;

    reu_get(at, page, 8);                    /* the first pose is standing */
    ++page;
    for (i = 0; i < 4; ++i) {
        if (at[i * 2 + 1]) {
            spr_new(i, x + (int8_t)at[i * 2], y - at[i * 2 + 1], ink_of[style]);
            spr_multi |= bit_of[i];
            spr_key[i] = 0;
            fetch(i, page, (uint8_t)(i << 6), 63);
        }
    }
}

/* --- the place ------------------------------------------------------------ */

static uint8_t dirty[PLACE_ROWS];        /* rows with something over them   */
static uint8_t word_now;                 /* what is across the middle       */
#define WORD_ROW   2                     /* rows of the place, and...       */
#define WORD_ROWS  5
static uint8_t drop_at[6];               /* the row each is lighting        */

static void place_load(uint8_t style)
{
    uint8_t row[256], y, x;
    unsigned from = PLACE_PAGE + (unsigned)style * PLACE_ROWS;

    for (y = 0; y < PLACE_ROWS; ++y, ++from) {
        reu_get(row, from, 256);
        for (x = 0; x < PLACE_COLS; ++x) {
            gfx_cell_put(1 + x, PLACE_TOP + y, row + (unsigned)x * 8,
                         row[PLACE_COLS * 8 + x]);
        }
        if (y < WALL_ROWS) {
            memcpy(base + y * PLACE_COLS, row + PLACE_COLS * 8, PLACE_COLS);
        }
    }
    gfx_keep(KEEP_STAGE);
    placed = (uint8_t)(style + 1);
}

/* A box over the place, which will be put right in the next picture. */
static void lit(int x, int y, int w, int h, int color)
{
    int a = y - PLACE_Y, b = a + h - 1;
    uint8_t i, last;

    if (h <= 0 || b < 0 || a >= PLACE_ROWS * 8) {
        return;
    }
    i = a < 0 ? 0 : (uint8_t)((uint8_t)a >> 3);
    last = b >= PLACE_ROWS * 8 ? PLACE_ROWS - 1 : (uint8_t)((uint8_t)b >> 3);
    if (word_now && i < WORD_ROW + WORD_ROWS && last >= WORD_ROW) {
        return;
    }
    for (; i <= last; ++i) {
        dirty[i] = 1;
    }
    gfx_rect(PANE_X + x, PANE_Y + y, w, h, color);
}

/* What is behind them has its own traffic: lights that run down the wall on
 * both sides, by way of the colours of its cells. */
static void drops(uint8_t clock)
{
    static const uint8_t bright[16] = {
        C_BLACK, C_WHITE, C_LRED, C_WHITE, C_LRED, C_LGREEN, C_LBLUE, C_WHITE,
        C_YELLOW, C_ORANGE, C_WHITE, C_LGREY, C_WHITE, C_WHITE, C_CYAN, C_WHITE
    };
    static const uint8_t cols[6] = { 1, 4, 6, 19, 21, 24 };
    uint8_t i, row, was, col, k;

    for (i = 0; i < 6; ++i) {
        col = cols[i];
        row = (uint8_t)(((clock >> (i & 1 ? 2 : 3)) + i * 5) & 15);
        was = drop_at[i];
        if (row == was) {
            continue;
        }
        drop_at[i] = row;
        for (k = 0; k < 2; ++k) {        /* put one out, and light one */
            uint8_t r = k ? row : was;
            unsigned at = (unsigned)r * PLACE_COLS + col;

            if (r < WALL_ROWS && (!word_now || r < WORD_ROW)) {
                uint8_t c = base[at];

                COLORS[(PLACE_TOP + r) * 40u + 1 + col] =
                    k ? (uint8_t)(bright[c >> 4] << 4 | (c & 15)) : c;
                gfx_touch((uint8_t)(PLACE_TOP + r));
            }
        }
    }
}

static void bolt(const DuelShot *s)
{
    uint8_t lo, hi, i, h, ink;
    int x = s->x / DU_ONE, d = s->left ? -1 : 1, top, bend;

    duel_band(s->kind, &lo, &hi);
    top = FLOOR_Y - hi;
    h = (uint8_t)(hi - lo);
    switch (s->kind) {
    case DB_PULSE:
        lit(x - (d > 0 ? 14 : -4), top + 2, 11, 2, C_LBLUE);
        lit(x - 4, top, 9, 6, C_CYAN);
        break;
    case DB_PIERCE:
        lit(d > 0 ? x - 30 : x, top + 1, 31, 4, C_WHITE);
        break;
    case DB_ARC:
        for (i = 0; i < h; i += 2) {
            bend = (i - h / 2) * (i - h / 2) / 34;
            lit(x - d * bend - 2, top + i, 5, 2,
                (i + du.ticks / 2) % 6 ? C_CYAN : C_WHITE);
        }
        break;
    case DB_WALL:
        ink = s->hp > 1 ? C_ORANGE : C_LRED;
        for (i = 0; i < h; i += 6) {     /* bricks, one course on another */
            lit(x - 6, top + i, i & 2 ? 5 : 8, 5, ink);
            lit(x + (i & 2 ? 0 : 3), top + i, i & 2 ? 7 : 4, 5, ink);
        }
        break;
    case DB_ICE:
        i = (uint8_t)(du.ticks / 3 & 3);
        lit(x - 5, top + 1, 11, 7, C_CYAN);
        lit(x - 3, top - 1, 7, 11, C_CYAN);
        lit(x - 1 + d, top + 3, 3, 3, C_BLACK);
        lit(x - 9 - i, top - 1 + (i & 1), 5 + i, 1, C_CYAN);
        lit(x + 5, top - 1 + (i & 1), 5 + i, 1, C_CYAN);
        break;
    case DB_MOAT:
        if (s->t < DU_MOAT_WARN) {       /* get off it */
            ink = s->t / 4 & 1 ? C_LRED : C_YELLOW;
            lit(x - DU_MOAT_HALF, FLOOR_Y, 2 * DU_MOAT_HALF, 4, ink);
            for (i = 0; i < 4; ++i) {
                lit(x - 1 - i, FLOOR_Y - 9 + i, 2 * i + 2, 1, ink);
            }
        } else {
            lit(x - DU_MOAT_HALF, FLOOR_Y - 2, 2 * DU_MOAT_HALF, 15, C_BLACK);
            lit(x - DU_MOAT_HALF - 2, FLOOR_Y - 2, 2, 15, C_LRED);
            lit(x + DU_MOAT_HALF, FLOOR_Y - 2, 2, 15, C_LRED);
            for (i = 0; i < 5; ++i) {
                lit(x - 13 + i * 6,
                    FLOOR_Y + 9 - (int)((du.ticks / 2 + i * 5) % 9), 2, 3,
                    C_LRED);
            }
        }
        break;
    default:
        break;
    }
}

/* The bits that fly off, once the flash has gone. */
static void sparks(const DuelView *v)
{
    static const int8_t ray[8][2] = {
        { 4, 0 }, { 3, 3 }, { 0, 4 }, { -3, 3 }, { -4, 0 }, { -3, -3 },
        { 0, -4 }, { 3, -3 }
    };
    uint8_t i, k, age;
    int reach;

    for (i = 0; i < DV_SPARKS; ++i) {
        age = v->spark[i].age;
        if (!v->spark[i].kind || v->spark[i].kind == DK_GUARD || age < 2) {
            continue;
        }
        reach = age + 2;
        for (k = 0; k < 8; ++k) {
            lit(v->spark[i].x + ray[k][0] * reach / 2,
                v->spark[i].y + ray[k][1] * reach / 2, 3, 2,
                age < 5 ? C_WHITE : age < 9 ? C_YELLOW : C_ORANGE);
        }
    }
}

uint8_t duel64_place(const DuelView *v, uint8_t words)
{
    uint8_t i, n, fresh = 0;

    gfx_noclip();
    gfx_mix(&du.cfg.style, 1);
    if (gfx_panel(PN_STAGE)) {
        if (placed == du.cfg.style + 1) {
            gfx_recall(KEEP_STAGE);
        } else {
            place_load(du.cfg.style);
        }
        memset(dirty, 0, sizeof dirty);
        memset(drop_at, WALL_ROWS, sizeof drop_at);
        word_now = WORDS_NONE;
    }
    if (words != word_now) {
        memset(dirty + WORD_ROW, 1, WORD_ROWS);
        word_now = words;
        fresh = words;
    }
    for (i = 0; i < PLACE_ROWS; i += n) {
        for (n = 0; i + n < PLACE_ROWS && dirty[i + n]; ++n) {
            dirty[i + n] = 0;
        }
        if (n) {
            gfx_recall_rows(KEEP_STAGE, i, n);
        } else {
            n = 1;
        }
    }
    if (fresh) {
        gfx_rect(PANE_X, PANE_Y + PLACE_Y + WORD_ROW * 8, BJ_PANE_W,
                 WORD_ROWS * 8, C_BLACK);
    }
    if (v->halt) {
        return fresh;
    }
    drops(v->clock);
    gfx_clip(PANE_X, PANE_Y + PLACE_Y, BJ_PANE_W, PLACE_ROWS * 8);
    for (i = 0; i < 2; ++i) {
        const Fighter *f = &du.f[i];

        if (f->move == DM_DASH) {        /* what the dash leaves behind */
            for (n = 0; n < 4; ++n) {
                lit(f->x / DU_ONE + (f->left ? 16 + n * 5 : -48 - n * 5),
                    FLOOR_Y - f->y / DU_ONE - 12 - n * 5, 32 - n * 4, 2,
                    ink_of[i ? du.cfg.style : RUNNER]);
            }
        }
    }
    for (i = 0; i < DU_BOLTS; ++i) {
        if (du.bolt[i].kind) {
            bolt(&du.bolt[i]);
        }
    }
    sparks(v);
    gfx_noclip();
    return fresh;
}

/* --- the bars ------------------------------------------------------------- */

/* A bar on a row of the pane: it runs down away from the middle. was is what
 * it has yet to lose, in white. */
static void bar(uint8_t right, uint8_t y, uint8_t h, uint8_t w, uint8_t was,
                uint8_t ink, uint8_t track)
{
    int x = PANE_X + (right ? BJ_PANE_W - BAR_W : 0);
    int top = PANE_Y + y;

    if (track) {
        gfx_rect(x, top, BAR_W, 1, track);
        gfx_rect(x, top + h - 1, BAR_W, 1, track);
    }
    if (was > w) {
        gfx_rect(right ? x : x + BAR_W - was, top, was, h, C_WHITE);
    }
    if (w) {
        gfx_rect(right ? x : x + BAR_W - w, top, w, h, ink);
    }
}

static uint8_t long_as(uint8_t value, uint8_t max)
{
    return max ? (uint8_t)(((unsigned)value * BAR_W + max - 1) / max) : 0;
}

typedef struct {
    uint8_t w[2], was[2], power[2], won[2], ink[2], dry, secs, late;
} Bars;

static void draw_bars(const DuelView *v, const Bars *b)
{
    static const uint8_t pip[2][8] = {
        { 0x00, 0x18, 0x24, 0x42, 0x42, 0x24, 0x18, 0x00 },
        { 0x00, 0x18, 0x3C, 0x7E, 0x7E, 0x3C, 0x18, 0x00 }
    };
    char buf[4];
    uint8_t i, k;

    for (i = 0; i < 2; ++i) {
        bar(i, 8, 7, b->w[i], b->was[i], b->ink[i], C_MGREY);
        bar(i, 17, 4, b->power[i], 0,
            i == DU_YOU && b->dry ? C_LRED : C_CYAN, 0);
        for (k = 0; k < 2 && !v->lone; ++k) { /* rounds, on their side */
            uint8_t on = k < b->won[i];

            gfx_cell_put(1 + (i ? 14 + k : 11 - k), PANE_Y / 8, pip[on],
                         (uint8_t)((on ? C_YELLOW : C_DGREY) << 4));
        }
    }
    gfx_text(PANE_X, PANE_Y, v->name, C_CYAN);
    gfx_text(PANE_X + BJ_PANE_W - 8 * (int)strlen(DUEL_NAME[du.cfg.style]),
             PANE_Y, DUEL_NAME[du.cfg.style], ink_of[du.cfg.style]);
    sprintf(buf, "%2u", b->secs);
    gfx_text(PANE_X + 96, PANE_Y + 8, buf, b->late ? C_LRED : C_WHITE);
}

void duel64_bars(const DuelView *v)
{
    static uint8_t lag[2];               /* health the bar has yet to lose  */
    Bars now;
    uint8_t i, pct;

    for (i = 0; i < 2; ++i) {
        const Fighter *f = &du.f[i];
        uint8_t max = du.cfg.hp[i];

        if (du.intro || lag[i] < f->hp) {
            lag[i] = f->hp;
        } else if (lag[i] > f->hp) {
            --lag[i];
        }
        pct = (uint8_t)(f->hp * 100u / max);
        now.w[i] = long_as(f->hp, max);
        now.was[i] = long_as(lag[i], max);
        now.power[i] = long_as(f->power, du.cfg.power[i]);
        now.ink[i] = pct > 50 ? C_LGREEN : pct > 25 ? C_YELLOW : C_LRED;
        now.won[i] = (uint8_t)((i ? v->lost : v->won) +
                               (du.outro && du.winner == i));
    }
    now.dry = (uint8_t)(v->dry & 4);
    now.secs = (uint8_t)((du.clock + 49) / 50);
    now.late = (uint8_t)(du.clock < 500 && du.clock / 25 & 1);
    gfx_mix(&now, sizeof now);
    gfx_mix(&du.cfg.style, 1);
    if (gfx_panel(PN_BARS)) {
        draw_bars(v, &now);
    }
}
