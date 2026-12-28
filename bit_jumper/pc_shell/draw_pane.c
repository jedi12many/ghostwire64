/* The 26x19 Primary Detail Pane: Bit Jumper and the placeholder views. */
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "shell.h"
#include "sid_audio.h"
#ifdef GW_C64
#include "shell64.h"
#endif

/* The runner is the .BIN itself, on legs. Multicolour style: 12x21
 * double-wide pixels. g = the file, k = its lettering, w = white, c = cyan. */
static const char *runner_top[13] = {
    "gggggggg....",
    "gggggggggw..",
    "ggwwgggwwww.",
    "ggwkgggwkggg",
    "gggggggggggg",
    "gkkggkgkggkg",
    "gkgkgkgkkgkg",
    "gkkggkgkgkkg",
    "gkgkgkgkggkg",
    "gkkggkgkggkg",
    "gggggggggggg",
    "gggggggggggg",
    ".gg.gg.gg.gg"
};

static const char *runner_legs[3][8] = {
    { "...ccccc....", "...cc.cc....", "..cc...cc...", "..cc....cc..",
      ".cc.....cc..", ".cc......cc.", "cc.......cc.", "ww.......ww." },
    { "...ccccc....", "....cccc....", "....ccc.....", "...cccc.....",
      "...cc.cc....", "...cc..c....", "....cc......", "....www....." },
    { "...ccccc....", "...cc.cccc..", "..cc.....cc.", ".cc......cc.",
      ".cc.....ww..", "ww..........", "............", "............" }
};

/* Ticks the .BIN takes to walk into their core. */
#define PLUG_TICKS 30

/* The C64 gets its words on whole cells: quicker, and no two colours in one. */
#ifdef GW_C64
#define SNAP(v)  (((v) + 4) & ~7)
#define FUEL_Y   128
#define BUS_Y    144
#define BUS_IN   1           /* the marks stay in its row                   */
#define COOL_Y   151
#define AUTORUN_UP 16        /* clear of the line about the next mark       */
#else
#define SNAP(v)  (v)
#define FUEL_Y   130
#define BUS_Y    141
#define BUS_IN   0
#define COOL_Y   150
#define AUTORUN_UP 13
#endif

static void ptext(int x, int y, const char *s, int color)
{
    x = SNAP(x);
    y = SNAP(y);
    gfx_text(PANE_X + x, PANE_Y + y, s, color);
}

static void prect(int x, int y, int w, int h, int color)
{
    gfx_rect(PANE_X + x, PANE_Y + y, w, h, color);
}

static void centred(int y, const char *s, int color)
{
    int w = (int)strlen(s) * 8;
    int x = (BJ_PANE_W - w) / 2;

#ifdef GW_C64
    prect(SNAP(x), SNAP(y), w, 8, C_BLACK);
#else
    prect(x - 2, y - 2, w + 4, 12, C_BLACK);
#endif
    ptext(x, y, s, color);
}

static unsigned hash2(unsigned a, unsigned b)
{
    unsigned h = a * 374761393u + b * 668265263u;

    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* burst > 0 scatters the pixels: the wipe-out dissolve. Nothing from column
 * end on is drawn: that much of them is already inside the core. */
#ifdef GW_C64
/* Two of the VIC's sprites: the file with its lettering, and the legs. They
 * share black and white. */
static void draw_body(int x, int top, uint8_t frame)
{
    uint8_t *to = body_bits, row, col, file = 0, legs = 0;

    body_x = (uint8_t)(24 + PANE_X + x);
    body_y = (uint8_t)(50 + PANE_Y + top);
    body_on = 3;
    if (spr_on) {
        spr_off();
    }
    if (spr_key[0] == 100 + frame) {
        return;
    }
    spr_key[0] = (uint8_t)(100 + frame);
    for (row = 0; row < BJ_SPRITE_H; ++row) {
        const char *line = row < 13 ? runner_top[row]
                                    : runner_legs[frame][row - 13];

        for (col = 0; col < 12; ++col) {
            file = (uint8_t)(file << 2);
            legs = (uint8_t)(legs << 2);
            switch (*line++) {
            case 'k': file |= 1; break;
            case 'g': file |= 2; break;
            case 'w': file |= 3; break;
            case 'c': legs |= 2; break;
            default: break;
            }
            if ((col & 3) == 3) {
                to[0] = file;
                to[64] = legs;
                ++to;
            }
        }
    }
}
#endif

static void draw_runner(int x, int top, int frame, int burst, int end)
{
    int row, col;

#ifdef GW_C64
    if (!burst && end == BJ_PANE_W && top >= 0) {
        draw_body(x, top, (uint8_t)frame);
        return;
    }
#endif
    for (row = 0; row < BJ_SPRITE_H; ++row) {
        const char *line = row < 13 ? runner_top[row]
                                    : runner_legs[frame][row - 13];

        for (col = 0; col < 12; ++col) {
            int color, px = x + col * 2, py = top + row, w = 2;

            switch (line[col]) {
            case 'c': color = C_CYAN;  break;
            case 'b': color = C_LBLUE; break;
            case 'w': color = C_WHITE; break;
            case 'g': color = C_LGREEN; break;
            case 'k': color = C_BLACK; break;
            default: continue;
            }
            if (px >= end) {
                continue;
            }
            if (burst) {
                unsigned h = hash2((unsigned)col, (unsigned)row);

                if ((int)(h % 40u) < burst) {
                    continue;
                }
                px += ((int)((h >> 8) % 7u) - 3) * burst / 4;
                py += ((int)((h >> 16) % 7u) - 3) * burst / 4;
            } else {                 /* a run of one colour goes at once */
                while (col < 11 && line[col + 1] == line[col] &&
                       px + w < end) {
                    w += 2;
                    ++col;
                }
            }
            prect(px, py, w, 1, color);
        }
    }
}

/* Dotted lines every 16 pixels; the upright ones move with the bus. This
 * covers the pane, or that many rows of cells. */
static void draw_graticule(int rows)
{
    static uint8_t tile[32];
    uint8_t at = (uint8_t)(-bj.scroll_px & 15);
    uint8_t dot = (uint8_t)(0x80 >> (at & 7)), side = at & 8, i;

    memset(tile, 0, sizeof tile);
    tile[side + 2] = tile[side + 6] = dot;
    tile[side + 18] = tile[side + 22] = dot;
    for (i = 0; i < 16; i += 8) {
        tile[16 + i + 2] |= 0x88;            /* line 10 of the 16 */
    }
    gfx_tile(PANE_X / 8, PANE_Y / 8, BJ_PANE_W / 8, rows, tile,
             C_DGREY);
}

/* Surface height at a pane column, or -1 past the end of the bus. */
static int trace_y(int x)
{
    int cell = (bj.scroll_px + x) / BJ_CELL_W;

    if (cell >= bj.cell_count) {
        return -1;
    }
    return (bj.segments[cell] & BJ_CELL_HIGH) ? BJ_Y_HIGH : BJ_Y_LOW;
}

/* During a clock surge the trace flashes warning colours. */
static void draw_trace(uint16_t clock)
{
    int x, left, w;
    int prev = trace_y(0);
    int hot = bj.surge_ticks && ((clock / 6) & 1);
    int core = hot ? C_LRED : C_WHITE;
    int glow = hot ? C_RED : bj.surge_ticks ? C_ORANGE : C_YELLOW;

    /* a cell at a time, the first one partly gone */
    for (x = 0; x < BJ_PANE_W; x += left) {
        int y = trace_y(x);

        left = BJ_CELL_W - (bj.scroll_px + x) % BJ_CELL_W;
        if (y < 0) {
            break;
        }
        w = x + left > BJ_PANE_W ? BJ_PANE_W - x : left;
        prect(x, y, w, 1, core);
        prect(x, y + 1, w, 2, glow);
        if (prev >= 0 && y != prev) {
            /* A crisp 2px edge, on the plateau side of the step. */
            int edge = y > prev ? x - 2 : x;

            prect(edge, BJ_Y_HIGH, 2, BJ_Y_LOW - BJ_Y_HIGH + 3, glow);
            prect(edge, BJ_Y_HIGH, 2, 1, core);
        }
        prev = y;
    }
}

/* On the C64 a second red would take the whole wall over: black shows less of
 * the bricks and more of the wall. */
#ifdef GW_C64
#define MORTAR C_BLACK
#else
#define MORTAR C_RED
#endif

static void draw_wall(int x, int blocks)
{
    int block, row, top;

    for (block = 1; block <= blocks; ++block) {
        top = BJ_Y_HIGH - block * BJ_WALL_H;
        prect(x, top, BJ_WALL_W, BJ_WALL_H, C_LRED);
#ifndef GW_C64
        prect(x, top, BJ_WALL_W, 1, C_WHITE);
#endif
        for (row = 3; row < BJ_WALL_H; row += 4) {
            prect(x, top + row, BJ_WALL_W, 1, MORTAR);
        }
        for (row = 0; row < BJ_WALL_H; row += 4) {
            prect(x + ((row & 4) ? 1 : 4), top + row, 1, 3, MORTAR);
        }
    }
}

/* Hunter-Seeker, 12x10: r = red, R = light red, w = white. */
static void draw_ice(const BitJumperIce *e, uint16_t clock)
{
    static const char *art[BJ_ICE_H] = {
        "r....rr....r",
        ".r..rRRr..r.",
        "..rrRRRRrr..",
        ".rRwwRRwwRr.",
        "rRRwRRRRwRRr",
        "rRRRRRRRRRRr",
        ".rRRrrrrRRr.",
        "..rrRRRRrr..",
        ".r..rrrr..r.",
        "r..r....r..r"
    };
    int row, col;

    for (row = 0; row < BJ_ICE_H; ++row) {
        for (col = 0; col < BJ_ICE_W; ++col) {
            int color;

            switch (art[row][col]) {
            case 'r': color = C_RED;  break;
            case 'R': color = C_LRED; break;
            case 'w':                 /* a tough one has flickering eyes */
                color = e->hp > 1 && ((clock / 4) & 1) ? C_YELLOW : C_WHITE;
                break;
            default: continue;
            }
            prect(e->x + col, e->y - BJ_ICE_H / 2 + row, 1, 1, color);
        }
    }
}

/* Blinking brackets on whatever the Sys-Op just changed. */
static void draw_strike(const Shell *sh)
{
    int x, w, top, bottom;

    if (!sh->strike_ticks || !((sh->strike_ticks / 4) & 1) ||
        (bj.sys_action != BJ_SYS_MOAT && bj.sys_action != BJ_SYS_WALL)) {
        return;
    }
    x = bj.sys_cell * BJ_CELL_W - bj.scroll_px;
    w = bj.sys_span * BJ_CELL_W;
    if (bj.sys_action == BJ_SYS_WALL) {
        top = BJ_Y_HIGH - 2 * BJ_WALL_H - 4;
        bottom = BJ_Y_HIGH + 4;
    } else {
        top = BJ_Y_HIGH - 4;
        bottom = BJ_Y_LOW + 6;
    }
    prect(x, top, 4, 1, C_LRED);
    prect(x + w - 4, top, 4, 1, C_LRED);
    prect(x, top, 1, 4, C_LRED);
    prect(x + w - 1, top, 1, 4, C_LRED);
    prect(x, bottom, 4, 1, C_LRED);
    prect(x + w - 4, bottom, 4, 1, C_LRED);
    prect(x, bottom - 3, 1, 4, C_LRED);
    prect(x + w - 1, bottom - 3, 1, 4, C_LRED);
}

/* The telegraph before SIGNAL_INVERT: the doomed cells strobe, with a ghost
 * of where the trace is about to be. */
static void draw_warning(uint16_t clock)
{
    int i, x, k, ghost;
    int color = (clock / 4) & 1 ? C_PURPLE : C_WHITE;

    if (!bj.warn_ticks) {
        return;
    }
    for (i = 0; i < BJ_INVERT_CELLS; ++i) {
        x = (bj.invert_cell + i) * BJ_CELL_W - bj.scroll_px;
        ghost = (bj.segments[bj.invert_cell + i] & BJ_CELL_HIGH)
                    ? BJ_Y_LOW : BJ_Y_HIGH;
        for (k = 0; k < BJ_CELL_W; k += 4) {
            prect(x + k, ghost, 2, 1, color);
        }
        if ((clock / 4) & 1) {
            for (k = BJ_Y_HIGH + 6; k < BJ_Y_LOW - 4; k += 8) {
                prect(x + 7, k, 2, 3, C_PURPLE);
            }
        }
    }
    x = bj.invert_cell * BJ_CELL_W - bj.scroll_px;
    ptext(x + 16, BJ_Y_LOW + 10, "INVERT", color);
}

static void draw_bolt(const BitJumperBolt *b)
{
    int dy, bend;

    switch (bj.cfg.attack_program) {
    case BJ_ATK_PIERCE:
        prect(b->x, b->y, BJ_BEAM_W, 2, C_PURPLE);
        prect(b->x + 4, b->y, 8, 1, C_WHITE);
        break;
    case BJ_ATK_ARC:
        for (dy = -9; dy <= 10; ++dy) {
            bend = (dy < 0 ? -dy : dy) / 2;
            prect(b->x + 4 - bend, b->y + dy, 2, 1,
                  (dy & 2) ? C_CYAN : C_LBLUE);
            prect(b->x + 6 - bend, b->y + dy, 1, 1, C_WHITE);
        }
        break;
    default:
        prect(b->x, b->y, BJ_BOLT_W, 2, C_CYAN);
        prect(b->x + BJ_BOLT_W, b->y, 2, 2, C_WHITE);
        break;
    }
}

/* GROUND_SLAM's ring running out along the trace. */
static void draw_shockwave(const Shell *sh)
{
    int age, reach, x;

    if (!sh->shock_ticks) {
        return;
    }
    age = 12 - sh->shock_ticks;
    reach = age * (BJ_SLAM_REACH + 8) / 11;
    for (x = 0; x < 3; ++x) {
        int h = 8 - age / 2 - x * 2;

        if (h < 1) {
            h = 1;
        }
        prect(BJ_BODY_X1 + reach - x * 5, BJ_Y_HIGH - h, 2, h,
              x ? C_CYAN : C_WHITE);
        prect(BJ_BODY_X0 - reach / 2 + x * 4, BJ_Y_HIGH - h / 2 - 1, 2,
              h / 2 + 1, x ? C_CYAN : C_WHITE);
    }
}

/* Jet exhaust, slam streaks and dash after-images around the sprite. */
static void draw_motion(int top, uint16_t clock)
{
    int i;

    if (bj.thrusting) {
        for (i = 0; i < 10; ++i) {
            unsigned h = hash2((unsigned)i, (unsigned)(clock / 2));
            int fall = (int)((h >> 8) % 10u);

            prect(BJ_ANCHOR_X + 3 + (int)(h % 12u) - fall / 2,
                  top + BJ_SPRITE_H - 2 + fall, 2, 2,
                  fall < 3 ? C_WHITE : fall < 6 ? C_YELLOW : C_ORANGE);
        }
    }
    if (bj.slamming) {
        for (i = 0; i < 4; ++i) {
            prect(BJ_ANCHOR_X + 4 + i * 5, top - 12 + (i & 1) * 4, 1, 10,
                  C_LBLUE);
        }
    }
    if (bj.dash_ticks) {
        for (i = 0; i < 7; ++i) {
            prect(BJ_ANCHOR_X - 34 + (i & 1) * 6, top + 2 + i * 3, 28 + i % 3 * 4,
                  1, (i & 1) ? C_CYAN : C_BLUE);
        }
    }
}

/* How close the Sys-Op is to its next move. */
static void draw_sysop_meter(const Shell *sh)
{
    int fill;

    if (!bj.sys_period) {
        return;
    }
    fill = bj.sys_pending
               ? 40 : 40 * (bj.sys_period - bj.sys_timer) / bj.sys_period;
    ptext(68, 1, "OP", C_RED);
    prect(87, 2, 42, 6, C_DGREY);
    prect(88, 3, 40, 4, C_BLACK);
    if (!bj.sys_pending || ((sh->clock / 4) & 1)) {
        prect(88, 3, fill, 4, fill > 30 ? C_LRED : C_RED);
    }
}

/* Where the face of their core stands: it meets the runner's nose just as
 * the bus is done. Past the right of the pane until the last stretch. */
static int core_x(void)
{
    int x = bj.goal_cell * BJ_CELL_W + 4 - bj.scroll_px - BJ_FOOT_MID +
            BJ_ANCHOR_X + BJ_SPRITE_W - 2;
    int nose = BJ_ANCHOR_X + BJ_SPRITE_W - 4;

    return x < nose ? nose : x;
}

/* Their system core: a wall from the floor of the pane to the roof of it,
 * with one socket in it at running height. taken lights it up once the .BIN
 * is inside. */
static void draw_core(int x, uint16_t clock, int taken)
{
    int w = BJ_PANE_W - x;
    int y, i, dx, dy;

    if (w <= 0) {
        return;
    }
    prect(x, 0, w, BJ_PANE_H, C_BLUE);
    prect(x, 0, w < 3 ? w : 3, BJ_PANE_H, C_LBLUE);
    if (w > 3) {
        prect(x + 3, 0, 1, BJ_PANE_H, C_WHITE);
    }
    /* its own bus lines, kept clear of the readouts top and bottom */
    for (y = 20; y < 125; y += 14) {
        if (w > 4) {
            prect(x + 4, y, w - 4, 1, C_PURPLE);
        }
        for (i = x + 10 + (y % 3) * 5; i < BJ_PANE_W - 3; i += 17) {
            prect(i, y - 2, 3, 3,
                  (clock / 8 + (unsigned)(i - x + y)) % 7 ? C_LBLUE : C_WHITE);
        }
    }
    /* the eye of it, beating; green once it is ours */
    for (dy = -18; dy <= 18; ++dy) {
        int beat = 30 + (int)((clock / 6) % 4) * 12;
        int start = -18, was = -1;
        int d = dy * dy + 18 * 18;           /* from the middle, squared */

        for (dx = -18; dx <= 19; ++dx) {     /* in runs of one colour */
            int color = dx == 19 || d > 324 || x + 34 + dx >= BJ_PANE_W ? -1
                      : d > 256 ? (taken ? C_LGREEN : C_LRED)
                      : d > 144 ? C_BLACK
                      : d > 100 ? (taken ? C_GREEN : C_ORANGE)
                      : d > beat ? (taken ? C_GREEN : C_RED)
                      : taken ? C_WHITE : C_YELLOW;

            if (color != was) {
                if (was >= 0) {
                    prect(x + 34 + start, 92 + dy, dx - start, 1, was);
                }
                start = dx;
                was = color;
            }
            d += dx + dx + 1;
        }
    }
    prect(x - 1, BJ_Y_HIGH - 22, 9, 24,
          taken && ((clock / 4) & 1) ? C_WHITE : C_BLACK);
    prect(x - 1, BJ_Y_HIGH - 24, 9, 2, taken ? C_LGREEN : C_YELLOW);
    prect(x - 1, BJ_Y_HIGH + 2, 9, 2, taken ? C_LGREEN : C_YELLOW);
}

static void draw_shield(int x, int top, uint16_t clock)
{
    /* Dotted octagon around the sprite, slowly rotating. */
    static const signed char ring[][2] = {
        { 7, -1 }, { 11, -1 }, { 15, -1 }, { 19, 1 }, { 22, 4 }, { 24, 8 },
        { 24, 12 }, { 22, 16 }, { 19, 19 }, { 15, 21 }, { 11, 21 },
        { 7, 21 }, { 3, 19 }, { 0, 16 }, { -2, 12 }, { -2, 8 }, { 0, 4 },
        { 3, 1 }
    };
    int i;

    for (i = 0; i < (int)(sizeof ring / sizeof ring[0]); ++i) {
        if (((i + clock / 6) % 3) != 0) {
            int y = top + ring[i][1];

            prect(x + ring[i][0], y < 0 ? 0 : y, 2, 1,
                  (i & 1) ? C_LGREEN : C_GREEN);
        }
    }
}

static const char *fail_text(uint8_t reason)
{
    switch (reason) {
    case BJ_FAIL_DROPPED_0V: return "FLATLINE: DROPPED 0V";
    case BJ_FAIL_HIT_WALL:   return "FLATLINE: FIREWALL";
    case BJ_FAIL_HIT_ICE:    return "FLATLINE: ICE";
    case BJ_FAIL_JACKED_OUT: return "JACKED OUT";
    default:                 return "CORE BREACHED";
    }
}

/* [D] [L] [R]: green when ready, with a recharge bar while cooling, yellow
 * while running, dark when this deck has no slot for it. */
static void draw_daemons(uint16_t clock)
{
    static const char *name[BJ_DMN_COUNT] = { "[D]", "[L]", "[R]" };
    static const int full[BJ_DMN_COUNT] = {
        BJ_SLAM_COOLDOWN, BJ_SLIP_COOLDOWN, BJ_DASH_COOLDOWN
    };
    int i, x, color, active;

    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        x = 132 + i * 25;
        active = i == BJ_DMN_SLAM ? bj.slamming
                 : i == BJ_DMN_SLIP ? bj.slip_ticks > 0 : bj.dash_ticks > 0;
        if (!(bj.daemon_mask & (1u << i))) {
            color = C_DGREY;
        } else if (bj.glitch_ticks && i == bj.glitch_daemon) {
            color = C_LRED;
        } else if (active) {
            color = (clock / 4) & 1 ? C_YELLOW : C_WHITE;
        } else {
            color = bj.daemon_cool[i] ? C_MGREY : C_LGREEN;
        }
        ptext(x, BUS_Y, name[i], color);
        if ((bj.daemon_mask & (1u << i)) && bj.daemon_cool[i]) {
            prect(x + 2, COOL_Y, 20, 1, C_DGREY);
            prect(x + 2, COOL_Y, 20 - 20 * bj.daemon_cool[i] / full[i], 1,
                  C_GREEN);
        }
    }
}

/* The quarter marks on the bus bar, and what the next one is worth. */
static void draw_marks(int pct)
{
    int i;

    for (i = 1; i < BJ_MARKS; ++i) {
        prect(28 + 62 * i / BJ_MARKS, BUS_Y - 1 + BUS_IN, 1, 9 - BUS_IN,
              pct >= i * BJ_MARK_PCT ? C_WHITE : C_MGREY);
    }
}

/* What the next mark is worth. */
static void draw_next(int pct)
{
    static const char *next[BJ_MARKS] = {
        "NEXT 25% WHO TO BRING", "NEXT 50% TWIST, HALF RAM",
        "NEXT 75% THE VAULT", "NEXT CORE: A PAYLOAD"
    };

    if (pct / BJ_MARK_PCT < BJ_MARKS && !bj_result.completed) {
        centred(120, next[pct / BJ_MARK_PCT], C_CYAN);
    }
}

static void draw_fuel(int fill, int low)
{
    char buf[16];

    ptext(2, FUEL_Y, "ECC", bj.shield ? C_LGREEN : C_DGREY);
    ptext(32, FUEL_Y, "THRUST", low ? C_LRED : C_CYAN);
    prect(83, FUEL_Y + 1, 62, 7, C_DGREY);
    prect(84, FUEL_Y + 2, 60, 5, C_BLACK);
    prect(84, FUEL_Y + 2, fill, 5,
          low ? C_LRED : bj.thrusting ? C_YELLOW : C_CYAN);
    snprintf(buf, sizeof buf, "%u/%u", (unsigned)bj_result.pulses_crossed,
             (unsigned)bj_result.total_pulses);
    ptext(BJ_PANE_W - 2 - (int)strlen(buf) * 8, FUEL_Y, buf, C_LGREY);
}

static void draw_bus(int pct, uint16_t clock)
{
    char buf[8];

    ptext(2, BUS_Y, "BUS", C_GREEN);
    prect(28, BUS_Y + 1, 62, 5, C_DGREY);
    prect(28, BUS_Y + 1, 62 * pct / 100, 5, C_LGREEN);
    if (bj.cfg.dash) {
        draw_marks(pct);
    }
    snprintf(buf, sizeof buf, "%3d%%", pct);
    ptext(93, BUS_Y, buf, C_LGREY);
    draw_daemons(clock);
}

/* Calm: nothing else gets into the readouts at the bottom, so they only have
 * to be drawn when they change. */
static void draw_status(const Shell *sh, int calm)
{
    char buf[40];
    int pct, fill, low;

    snprintf(buf, sizeof buf, "SEC%d", bj.cfg.sec_level);
    ptext(2, 1, buf, C_MGREY);
    snprintf(buf, sizeof buf, "%s",
             bj.cfg.context == BJ_CTX_LIVE_HACK ? "LIVE-HACK" : "BACKDOOR");
    ptext(BJ_PANE_W - 2 - (int)strlen(buf) * 8, 1, buf,
          bj.cfg.context == BJ_CTX_LIVE_HACK ? C_LRED : C_CYAN);

    if (bj.surge_ticks && ((sh->clock / 8) & 1)) {
        ptext(60, 11, "SURGE", C_LRED);
    }
    if (bj.slip_ticks) {
        ptext(112, 11, "SLIP", C_CYAN);
    }

    low = bj.fuel < bj.fuel_max / 4;
    fill = 60 * bj.fuel / bj.fuel_max;
    if (calm) {
        gfx_mix(&fill, sizeof fill);
        gfx_mix(&low, sizeof low);
        gfx_mix(&bj.shield, sizeof bj.shield);
        gfx_mix(&bj.thrusting, sizeof bj.thrusting);
        gfx_mix(&bj_result.pulses_crossed, sizeof bj_result.pulses_crossed);
        calm = 1 + !gfx_panel(PN_FUEL);
    }
    if (calm < 2) {
        draw_fuel(fill, low);
    }

    if (bj.cfg.dash) {
        pct = bit_jumper_reach();
    } else {
        pct = bj_result.total_pulses
                  ? bj_result.pulses_crossed * 100 / bj_result.total_pulses
                  : 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    if (bj.cfg.dash) {
        draw_next(pct);
    }
    if (calm) {
        uint8_t blink = (uint8_t)((sh->clock / 4) & 1);

        if (!bj.slamming && !bj.slip_ticks && !bj.dash_ticks) {
            blink = 2;
        }
        gfx_mix(&blink, sizeof blink);
        gfx_mix(&pct, sizeof pct);
        gfx_mix(bj.daemon_cool, sizeof bj.daemon_cool);
        if (!gfx_panel(PN_BUS)) {
            return;
        }
    }
    draw_bus(pct, sh->clock);
}

/* A JUNK glitch: tearing across the pane. */
static void draw_glitch(uint16_t clock)
{
    static const int color[4] = { C_WHITE, C_CYAN, C_LRED, C_PURPLE };
    int i;

    for (i = 0; i < 9; ++i) {
        unsigned h = hash2((unsigned)i, (unsigned)(clock / 2));

        prect((int)(h % 180u), (int)((h >> 8) % BJ_PANE_H),
              8 + (int)((h >> 16) % 40u), 1 + (int)((h >> 5) & 1u),
              color[(h >> 3) & 3u]);
    }
}

static void draw_result(const Shell *sh)
{
    static const char *verdict[4] = {
        "BLACK ICE FEEDBACK", "ACCESS DENIED", "NODE BREACHED",
        "CRITICAL ROOT"
    };
    const BitJumperResult *r = &bj_result;
    char buf[40];
    int won = r->ram_discount_pct != 0;

    prect(12, 40, 184, 90, won ? C_GREEN : C_RED);
    prect(13, 41, 182, 88, C_BLACK);
    if (r->used_autorun) {
        snprintf(buf, sizeof buf, "AUTORUN.SH v%d.0", bj.cfg.autorun_tier);
        centred(46, buf, C_CYAN);
    } else {
        centred(46, fail_text(r->fail_reason),
                r->reached_bin ? C_LGREEN : C_LRED);
    }
    if (bj.sys_period && !r->used_autorun) {
        snprintf(buf, sizeof buf, "WAVE %+d  ICE %d", r->wave_skill_bonus,
                 r->ice_kills);
    } else {
        snprintf(buf, sizeof buf, "WAVE BONUS %+d", r->wave_skill_bonus);
    }
    centred(60, buf, C_YELLOW);
    snprintf(buf, sizeof buf, "D20:%d%s =%d VS %d", r->raw_d20,
             r->entanglement_used ? " BLOCKED" : "", r->total_roll, r->target_dc);
    centred(74, buf, C_WHITE);
    centred(88, verdict[r->outcome_tier], won ? C_LGREEN : C_LRED);
    snprintf(buf, sizeof buf, "TRACE +%d%%%s", r->trace_delta,
             r->junk_glitched ? " GLITCH" : "");
    centred(102, buf, r->trace_delta ? C_LRED : C_MGREY);
    if (sh->phase_ticks > RESTART_DELAY) {
        centred(116, sh->result_hint ? sh->result_hint : "UP/FIRE TO RETRY",
                C_MGREY);
    }
}

/* The end of a dash: what was banked. */
static void draw_banked(const Shell *sh)
{
    const BitJumperResult *r = &bj_result;
    int head = bit_jumper_head_start();
    int mark = r->reach / BJ_MARK_PCT;
    int wiped = r->fail_reason != BJ_FAIL_NONE &&
                r->fail_reason != BJ_FAIL_JACKED_OUT;
    char buf[40];

    prect(12, 40, 184, 90, wiped ? C_RED : C_GREEN);
    prect(13, 41, 182, 88, C_BLACK);
    if (r->used_autorun) {
        snprintf(buf, sizeof buf, "AUTORUN.SH v%d.0", bj.cfg.autorun_tier);
        centred(46, buf, C_CYAN);
    } else {
        centred(46, fail_text(r->fail_reason),
                wiped ? C_LRED : C_LGREEN);
    }
    if (head && !r->used_autorun && !r->reached_bin) {
        snprintf(buf, sizeof buf, "DATA %u%%, %+d%% START", r->reach, head);
    } else {
        snprintf(buf, sizeof buf, "DATA %u%%", r->reach);
    }
    centred(60, buf, C_YELLOW);
    snprintf(buf, sizeof buf, "%d OF %d MARKS BANKED", mark, BJ_MARKS);
    centred(74, buf, C_WHITE);
    if (mark >= BJ_MARKS) {
        centred(88, "PAYLOAD SLOT OPEN", C_LGREEN);
    } else {
        snprintf(buf, sizeof buf, "QUICK-HACKS %+d", r->wave_skill_bonus);
        centred(88, buf, C_LGREEN);
    }
    snprintf(buf, sizeof buf, "TRACE +%d%%%s", r->trace_delta,
             r->junk_glitched ? " GLITCH" : "");
    centred(102, buf, r->trace_delta ? C_LRED : C_MGREY);
    if (sh->phase_ticks > RESTART_DELAY) {
        centred(116, sh->result_hint ? sh->result_hint : "UP/FIRE TO RETRY",
                C_MGREY);
    }
}

static void draw_hack(const Shell *sh)
{
    char buf[40];
    int i, x, top, frame, core, at = BJ_ANCHOR_X, end = BJ_PANE_W;
    int burst = 0, calm;
    int plug = sh->phase == PHASE_RESULT && bj_result.reached_bin &&
               !bj_result.used_autorun;
    int wiped = bj_result.completed && !bj_result.reached_bin &&
                bj_result.fail_reason != BJ_FAIL_JACKED_OUT;

    calm = sh->phase != PHASE_RESULT && !bj.glitch_ticks &&
           core_x() >= BJ_PANE_W;
    if (!calm) {
        gfx_forget(PN_FUEL);
        gfx_forget(PN_BUS);
    }
#ifdef GW_C64
    draw_graticule(calm ? FUEL_Y / 8 : BJ_PANE_H / 8);
#else
    draw_graticule(BJ_PANE_H / 8);
#endif
    ptext(2, BJ_Y_HIGH - 11, "+5V", C_MGREY);
    ptext(2, BJ_Y_LOW + 6, "0V", C_MGREY);
    draw_trace(sh->clock);
    if (bj.warn_ticks) {
        draw_warning(sh->clock);
    }

    /* x has to be an int before it is compared: the first cell starts left of
     * the pane, and a uint16_t on the C64 makes that far to the right of it. */
    for (i = bj.scroll_px / BJ_CELL_W; i < bj.cell_count; ++i) {
        x = i * BJ_CELL_W - bj.scroll_px;
        if (x >= BJ_PANE_W) {
            break;
        }
        if (bj.segments[i] & BJ_CELL_WALL) {
            draw_wall(x + BJ_WALL_DX, bit_jumper_wall_height((uint8_t)i));
        }
    }
    core = core_x();
    if (core < BJ_PANE_W) {
        draw_core(core, sh->clock, plug && sh->phase_ticks >= PLUG_TICKS);
    }

    if (sh->strike_ticks) {
        draw_strike(sh);
    }
    if (sh->shock_ticks) {
        draw_shockwave(sh);
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        if (bj.ice[i].active) {
            draw_ice(&bj.ice[i], sh->clock);
        }
    }

    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        if (bj.bolts[i].active && bj.bolts[i].x < core) {
            draw_bolt(&bj.bolts[i]);
        }
    }

    top = (bj.y >> 8) - BJ_SPRITE_H;
    if (!bj.grounded) {
        frame = 2;
    } else if (sh->phase == PHASE_RUN) {
        frame = (bj.scroll_px / 8) & 1;
    } else {
        frame = 0;
    }
    if (wiped) {
        burst = sh->phase_ticks < 40 ? 1 + sh->phase_ticks : 40;
    } else if (plug) {
        /* into the socket: line up with it, then walk on in */
        int t = sh->phase_ticks < PLUG_TICKS ? sh->phase_ticks : PLUG_TICKS;
        int lined = t < PLUG_TICKS / 2 ? t : PLUG_TICKS / 2;

        at += t;
        top += (BJ_Y_HIGH - BJ_SPRITE_H - top) * lined / (PLUG_TICKS / 2);
        frame = (sh->phase_ticks / 4) & 1;
        end = core + 7;
    } else if (bj.thrusting || bj.slamming || bj.dash_ticks) {
        draw_motion(top, sh->clock);
    }
    /* Flickers while nothing can touch it. */
    if (wiped || plug || !bj.invuln_ticks || ((sh->clock / 2) & 1)) {
        draw_runner(at, top, frame, burst, end);
    }
    if (bj.shield && !wiped && !plug) {
        draw_shield(BJ_ANCHOR_X, top, sh->clock);
    }

    /* The HUD flickers while a glitch is on. */
    if (!bj.glitch_ticks || ((sh->clock / 3) & 1)) {
        draw_status(sh, calm);
        draw_sysop_meter(sh);
    }
    if (bj.glitch_ticks) {
        draw_glitch(sh->clock);
    }

    if (sh->phase == PHASE_READY) {
        centred(11, sid_audio_track_name(sh->cfg.sid_track_id), C_LBLUE);
        centred(24, "BACKDOOR DASH", C_YELLOW);
        if ((sh->clock / 25) & 1) {
            centred(72, "PUSH UP TO JACK IN", C_WHITE);
        }
        centred(86, "UP JUMP/THRUST  F FIRE", C_LGREY);
        centred(99, "DN SLAM LT SLIP RT DASH", C_MGREY);
        if (bj.cfg.autorun_tier) {
            if (bj.cfg.dash) {
                snprintf(buf, sizeof buf, "A: AUTORUN.SH TO %d%%",
                         bj.cfg.autorun_tier * BJ_MARK_PCT);
            } else {
                snprintf(buf, sizeof buf, "A: AUTORUN.SH v%d.0",
                         bj.cfg.autorun_tier);
            }
            centred(FUEL_Y - AUTORUN_UP, buf, C_CYAN);
        }
    } else if (sh->phase == PHASE_RUN && sh->track_ticks) {
        centred(22, sid_audio_track_name(sh->cfg.sid_track_id), C_LBLUE);
    } else if (sh->phase == PHASE_RESULT &&
               (sh->phase_ticks > (plug ? PLUG_TICKS + 30 : 20) ||
                bj_result.used_autorun)) {
        if (bj.cfg.dash) {
            draw_banked(sh);
        } else {
            draw_result(sh);
        }
    }
}

static void draw_dossier(const Shell *sh)
{
    char buf[40];
    int slot = sh->ui.slot;

    ptext(8, 8, "DOSSIER", C_YELLOW);
    prect(8, 18, 192, 1, C_DGREY);
    if (slot == UI_SLOT_DECK) {
        static const char *cond[3] = { "MINT", "FAIR", "JUNK" };
        static const char *program[BJ_ATK_COUNT] = {
            "PULSE_SHOT.BIN", "PIERCE_BEAM.BIN", "ARC_WAVE.BIN"
        };

        ptext(8, 28, "CYBERDECK", C_CYAN);
        snprintf(buf, sizeof buf, "TIER %d  %s", sh->cfg.deck_tier,
                 cond[sh->cfg.deck_condition]);
        ptext(8, 44, buf, C_WHITE);
        snprintf(buf, sizeof buf, "CPU %d", sh->cfg.deck_cpu);
        ptext(8, 56, buf, C_WHITE);
        snprintf(buf, sizeof buf, "MEMORY %d/%d MU", sh->ui.mu_used,
                 sh->ui.mu_max);
        ptext(8, 68, buf, C_WHITE);
        ptext(8, 84, program[sh->cfg.attack_program], C_LGREEN);
        snprintf(buf, sizeof buf, "DAEMONS %s%s%s",
                 bj.daemon_mask & 1 ? "[D]" : "",
                 bj.daemon_mask & 2 ? "[L]" : "",
                 bj.daemon_mask & 4 ? "[R]" : "");
        ptext(8, 96, buf, C_LGREEN);
        ptext(8, 112,
              sh->cfg.deck_condition == BJ_COND_JUNK ? "ROLL -3  GLITCH 1/8"
              : sh->cfg.deck_condition == BJ_COND_WORN ? "ROLL -1" : "ROLL +0",
              sh->cfg.deck_condition == BJ_COND_JUNK ? C_LRED : C_MGREY);
        ptext(8, 122, sid_audio_track_name(sh->cfg.sid_track_id), C_LBLUE);
    } else {
        const UiRunner *r = &sh->ui.crew[slot - 1];

        ptext(8, 28, r->name, C_CYAN);
        snprintf(buf, sizeof buf, "HP %d/%d", r->hp, r->hp_max);
        ptext(8, 44, buf, C_WHITE);
        snprintf(buf, sizeof buf, "INTENT %s", r->intent);
        ptext(8, 56, buf, C_WHITE);
    }
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

static void draw_map(void)
{
    static const int node[5][2] = {
        { 24, 112 }, { 72, 72 }, { 72, 120 }, { 128, 88 }, { 176, 48 }
    };
    static const int link[5][2] = {
        { 0, 1 }, { 0, 2 }, { 1, 3 }, { 2, 3 }, { 3, 4 }
    };
    int i, t;

    ptext(8, 8, "SUBNET MAP", C_YELLOW);
    for (i = 0; i < 5; ++i) {
        const int *a = node[link[i][0]], *b = node[link[i][1]];

        for (t = 0; t <= 24; ++t) {
            prect(a[0] + (b[0] - a[0]) * t / 24,
                  a[1] + (b[1] - a[1]) * t / 24, 1, 1, C_LBLUE);
        }
    }
    for (i = 0; i < 5; ++i) {
        prect(node[i][0] - 5, node[i][1] - 5, 11, 11,
              i == 4 ? C_LRED : C_CYAN);
        prect(node[i][0] - 3, node[i][1] - 3, 7, 7, C_BLACK);
    }
    ptext(150, 30, "NODE", C_LRED);
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

static void draw_cam(const Shell *sh)
{
    int x, y;

    for (y = 20; y < 130; y += 2) {
        for (x = 4; x < 204; x += 2) {
            unsigned h = hash2((unsigned)(x + y * 211),
                               (unsigned)(sh->clock / 3));

            if ((h & 7u) < 2u) {
                prect(x, y, 2, 1, (h & 8u) ? C_DGREY : C_MGREY);
            }
        }
    }
    ptext(8, 8, "MISSION CAM", C_YELLOW);
    centred(72, "NO SIGNAL", C_WHITE);
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

void draw_pane(const Shell *sh)
{
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    if (sh->ui.mode != UI_MODE_HACK) {       /* that has its own backdrop */
        prect(0, 0, BJ_PANE_W, BJ_PANE_H, C_BLACK);
    }
    switch (sh->ui.mode) {
    case UI_MODE_HACK:    draw_hack(sh);    break;
    case UI_MODE_DOSSIER: draw_dossier(sh); break;
    case UI_MODE_MAP:     draw_map();       break;
    default:              draw_cam(sh);     break;
    }
    gfx_noclip();
}
