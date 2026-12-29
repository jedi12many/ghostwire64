/* What moves about in Backdoor Dash, as sprites: the runner, ICE, shots, the
 * shield and the jets. draw_pane.c draws the rest. The art is made of that
 * file's own, by stock/dashart.py, and lies in the REU. stock/dash.c does the
 * same without one. */
#include "bit_jumper_core.h"
#include "dash64.h"
#include "gfx.h"
#include "shell64.h"

/* In the order that dashart.py has them. */
enum {
    S_BODY, S_LEGS, S_ICE = S_LEGS + 3, S_SHOT,
    S_RING = S_SHOT + BJ_ATK_COUNT, S_JET = S_RING + 3, S_SLAM = S_JET + 4,
    S_DASH, S_SHOCK, S_CRASH = S_SHOCK + 8, S_CRASH_LEGS = S_CRASH + 8
};
#define SPRITE_PAGES 11
#define EYE_COLS 6
#define EYE_ROWS 5
#define KEY 100                          /* spr_key: this and which it is   */

static const uint8_t bit_of[SPRITES] = { 1, 2, 4, 8, 16, 32, 64, 128 };
static uint8_t next;                     /* the first one that is free      */

static void put(uint8_t x, uint8_t y, uint8_t what, uint8_t ink)
{
    uint8_t i = next;

    if (i == SPRITES) {
        return;
    }
    ++next;
    spr_x[i] = (uint8_t)(24 + PANE_X + x);
    spr_y[i] = (uint8_t)(50 + PANE_Y + y);
    spr_ink[i] = ink;
    spr_on |= bit_of[i];
    if (x >= 256 - 24 - PANE_X) {
        spr_hi |= bit_of[i];
    }
    what += KEY;
    if (spr_key[i] != what) {
        spr_key[i] = what;
        what -= KEY;
        reu_at = (uint8_t)(what << 6);
        reu_get(spr_bits(i), dash_page + (what >> 2), 63);
        reu_at = 0;
    }
}

/* A runner that hit something comes apart, twice as large. */
static void crash(const Shell *sh, uint8_t top)
{
    uint8_t step;

    if (sh->phase_ticks < 40) {
        step = sh->phase_ticks < 5 ? 0 : (uint8_t)((uint8_t)sh->phase_ticks / 5);
        spr_big = 3;
        top -= 10;
        put(BJ_ANCHOR_X - 12, top, (uint8_t)(S_CRASH + step), C_LGREEN);
        put(BJ_ANCHOR_X - 12, top, (uint8_t)(S_CRASH_LEGS + step), C_CYAN);
    }
}

/* What comes with the runner's daemons and jets. */
static void trimmings(const Shell *sh, uint8_t top, uint8_t clock)
{
    uint8_t age;

    if (bj.dash_ticks) {
        spr_wide = next < SPRITES ? bit_of[next] : 0;
        put(BJ_ANCHOR_X - 34, top, S_DASH, C_CYAN);
    } else if (bj.shield) {
        spr_wide = next < SPRITES ? bit_of[next] : 0;
        put(BJ_ANCHOR_X - 2, top, (uint8_t)(S_RING + (clock >> 3) % 3),
            C_LGREEN);
    }
    if (sh->shock_ticks) {
        age = (uint8_t)(12 - sh->shock_ticks);
        put((uint8_t)(BJ_BODY_X1 - 10 + age * 3), BJ_Y_HIGH - 21,
            (uint8_t)(S_SHOCK + (age >> 2)), C_WHITE);
        put((uint8_t)(BJ_BODY_X0 - (age + (age >> 1))), BJ_Y_HIGH - 21,
            (uint8_t)(S_SHOCK + 4 + (age >> 2)), C_CYAN);
    }
    if (bj.thrusting) {
        put(BJ_ANCHOR_X, (uint8_t)(top + BJ_SPRITE_H - 2),
            (uint8_t)(S_JET + ((clock >> 1) & 3)),
            clock & 2 ? C_YELLOW : C_ORANGE);
    } else if (bj.slamming) {
        put(BJ_ANCHOR_X, top < 14 ? 2 : (uint8_t)(top - 12), S_SLAM, C_LBLUE);
    }
}

/* The eye of their core, which has its face at x: 6 cells by 5. What a cell has
 * room for of its colours was worked out beforehand. */
#ifdef __CC65__
#pragma static-locals(push, off)
#endif
void dash64_eye(uint8_t x, uint8_t look)
{
    uint8_t col, row, place;
    uint8_t inks[EYE_ROWS], bits[EYE_ROWS * 8];

    place = x & 7;
    x = (uint8_t)((x >> 3) + PANE_X / 8 + 2);
    for (col = 0; col < EYE_COLS; ++col, ++x) {
        if (x >= (PANE_X + BJ_PANE_W) / 8) {
            break;
        }
        reu_at = (uint8_t)(col * EYE_ROWS * 8);
        reu_get(bits, dash_page + SPRITE_PAGES + place, EYE_ROWS * 8);
        reu_at = (uint8_t)((place << 5) + col * EYE_ROWS);
        reu_get(inks, dash_page + SPRITE_PAGES + 8 + look, EYE_ROWS);
        reu_at = 0;
        for (row = 0; row < EYE_ROWS; ++row) {
            gfx_cell_put(x, PANE_Y / 8 + 9 + row, bits + row * 8, inks[row]);
        }
    }
}
#ifdef __CC65__
#pragma static-locals(pop)
#endif


void dash64_figures(const Shell *sh, uint8_t core, uint8_t wiped)
{
    uint8_t i, top, clock, legs, ink;

    spr_on = spr_hi = spr_big = spr_wide = next = 0;
    spr_multi = 3;
    if (sh->phase == PHASE_RESULT &&
        (sh->phase_ticks > 20 || bj_result.used_autorun)) {
        return;                          /* there is a box to read there */
    }
    top = (uint8_t)((uint8_t)(bj.y >> 8) - BJ_SPRITE_H);
    clock = (uint8_t)sh->clock;
    if (wiped) {
        crash(sh, top);
        return;
    }
    legs = !bj.grounded ? S_LEGS + 2
         : sh->phase == PHASE_RUN && bj.scroll_px & 8 ? S_LEGS + 1 : S_LEGS;
    if (bj.invuln_ticks && !(clock & 2)) {
        next = 2;                        /* nothing can touch it: flickers */
    } else {
        put(BJ_ANCHOR_X, top, S_BODY, C_LGREEN);
        put(BJ_ANCHOR_X, top, legs, C_CYAN);
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        if (bj.ice[i].active && dash64_whole(bj.ice[i].x, BJ_ICE_W)) {
            put(bj.ice[i].x, (uint8_t)(bj.ice[i].y - BJ_ICE_H / 2), S_ICE,
                bj.ice[i].hp > 1 && clock & 4 ? C_YELLOW : C_LRED);
        }
    }
    ink = bj.cfg.attack_program == BJ_ATK_PIERCE ? C_PURPLE : C_CYAN;
    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        if (bj.bolts[i].active && bj.bolts[i].x < core &&
            dash64_whole(bj.bolts[i].x, BJ_BEAM_W)) {
            put(bj.bolts[i].x, (uint8_t)(bj.bolts[i].y - 9),
                (uint8_t)(S_SHOT + bj.cfg.attack_program),
                clock & 2 ? ink : C_WHITE);
        }
    }
    trimmings(sh, top, clock);
}
