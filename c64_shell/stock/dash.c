/* Backdoor Dash on a C64 with nothing added. It looks as draw_pane.c has it on
 * the machine with a turbo, but for the track see track.s; what is here is all
 * that is not the track: sprites, readouts and words. */
#include <string.h>

#include "bit_jumper_core.h"
#include "gfx.h"
#include "low.h"
#include "made.h"
#include "shared.h"
#include "sid_audio.h"

/* The sprites, as dashart.py makes them. */
enum {
    S_BODY = 16, S_LEGS, S_ICE = S_LEGS + 3, S_SHOT,
    S_RING = S_SHOT + BJ_ATK_COUNT, S_JET = S_RING + 3, S_SLAM = S_JET + 4,
    S_DASH, S_SHOCK, S_CRASH = S_SHOCK + 8, S_CRASH_LEGS = S_CRASH + 8
};
#define SPRITE_PAGES 11

#define VIC(r)       (*(volatile uint8_t *)(0xD000 + (r)))
#define SPR_BEHIND   VIC(0x1B)
#define SPR_MULTI    VIC(0x1C)
#define SPR_WIDE     VIC(0x1D)
#define SPR_TALL     VIC(0x17)

/* rows of the screen */
#define TOP_ROW      PANE_ROW
#define FLAG_ROW     (PANE_ROW + 1)
#define NEXT_ROW     (PANE_ROW + 15)
#define FUEL_ROW     (PANE_ROW + 16)
#define BUS_ROW      (PANE_ROW + 18)
#define LOG_ROW      22
/* where each gauge is kept */
#define G_FUEL       0
#define G_BUS        8
#define G_OP         16
#define FUEL_PX      56
#define BUS_PX       64
#define OP_PX        40

#define PLUG_TICKS   30                  /* as in draw_pane.c               */
#define RESTART      45

enum { PH_RUN, PH_WRECK, PH_PLUG, PH_DONE };

static uint8_t sec = 3, pace;
static uint16_t dice = 1;

static uint8_t clock, phase, phase_ticks;
static uint8_t shock, strike;            /* ticks they have left            */
static uint8_t drawn;

static const uint8_t two_to[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

/* --- words, a few letters to a picture ------------------------------------ */

/* A line of the screen that is being written: writing all of one at once would
 * take longer than a picture may. */
typedef struct {
    const char *next;                    /* 0: nothing to do                */
    uint8_t row, col, ink;
    uint8_t left;                        /* cells, with what there was      */
} Line;

static Line log_line, next_line;

static void trickle(Line *l)
{
    static char some[4];
    static uint8_t i;
    register Line *p = l;
    register const char *s = p->next;

    for (i = 0; i < 3 && p->left; ++i, --p->left) {
        some[i] = ' ';
        if (*s) {
            some[i] = *s;
            ++s;
        }
    }
    some[i] = 0;
    at_row = p->row;
    at_col = p->col;
    at_ink = p->ink;
    put_text(some);
    p->col = at_col;
    p->next = p->left ? s : 0;
}

static void write_log(const char *s, uint8_t color)
{
    log_line.next = s;
    log_line.row = LOG_ROW;
    log_line.col = 5;
    log_line.left = 30;
    log_line.ink = HIGH(color);
}

static void write_next(const char *s, uint8_t color)
{
    next_line.next = s;
    next_line.row = NEXT_ROW;
    next_line.col = PANE_COL;
    next_line.left = PLACE_COLS;
    next_line.ink = HIGH(color);
}

/* --- colours of the track ------------------------------------------------- */

static uint8_t zone_from, zone_to, zone_ink;     /* lit up; the colour is 0
                                                  * for nothing */

/* The columns that n cells from one are in. */
static void columns_of(uint8_t cell, uint8_t n)
{
    static int x;

    x = (int)(((unsigned)cell << 4) - bj.scroll_px);
    g_from = x < 0 ? 0 : x >= BJ_PANE_W ? PLACE_COLS : (uint8_t)x >> 3;
    x += (n << 4) + 7;
    g_to = x < 0 ? 0 : x >= BJ_PANE_W ? PLACE_COLS : (uint8_t)x >> 3;
}

static uint8_t haunted;                  /* there may be ghosts on it       */

static void colours(void)
{
    static uint8_t ink, glow, i;

    glow = C_YELLOW << 4;
    if (bj.surge_ticks) {
        glow = clock & 16 ? C_LRED << 4 : C_ORANGE << 4;
    }
    ink = 0;
    if (bj.warn_ticks) {
        columns_of(bj.invert_cell, BJ_INVERT_CELLS);
        ink = clock & 4 ? C_PURPLE << 4 : C_WHITE << 4;
        haunted = 2;
    } else if (strike && bj.sys_action == BJ_SYS_MOAT) {
        if (strike & 4) {
            columns_of(bj.sys_cell, bj.sys_span);
            ink = C_LRED << 4;
        }
    }
    t_wall = strike & 4 && bj.sys_action == BJ_SYS_WALL ? C_WHITE << 4
                                                        : C_LRED << 4;
    if (ink != zone_ink || (ink && (g_from != zone_from || g_to != zone_to)) ||
        glow != t_glow) {
        t_glow = glow;
        zone_ink = ink;
        zone_from = g_from;
        zone_to = g_to;
        memset(t_calm, C_DGREY << 4, PLACE_COLS);
        memset(t_edge, glow, PLACE_COLS);
        if (ink) {
            for (i = zone_from; i < zone_to; ++i) {
                t_calm[i] = ink;
                if (bj.warn_ticks) {
                    t_edge[i] = ink;
                }
            }
        }
        track_inks();
    }
}

/* --- the track, and their core at the end of it --------------------------- */

static uint8_t core_x;                   /* 208: not to be seen yet         */

static void ground(void)
{
    static int x;

    t_scroll = bj.scroll_px;
    x = (int)(((unsigned)bj.goal_cell << 4) + 4 - BJ_FOOT_MID + BJ_ANCHOR_X +
              BJ_SPRITE_W - 2 - bj.scroll_px);
    core_x = x >= BJ_PANE_W ? BJ_PANE_W
             : x < BJ_ANCHOR_X + BJ_SPRITE_W - 4
                 ? BJ_ANCHOR_X + BJ_SPRITE_W - 4 : (uint8_t)x;
    t_lim = core_x >> 3;
    track();
    colours();
    if (haunted) {
        if (!bj.warn_ticks) {            /* once more, to be rid of them */
            g_from = g_to = 0;
            --haunted;
        }
        ghosts();
    }
    if (core_x < BJ_PANE_W) {
        c_col = t_lim;
        c_ph = core_x & 7;
        c_lip = C_YELLOW << 4;
        c_eye = clock & 16 ? 1 : 0;
        if (phase >= PH_PLUG && phase_ticks >= PLUG_TICKS) {
            c_lip = clock & 4 ? C_WHITE << 4 : C_LGREEN << 4;
            c_eye = 2;
        }
        core();
    }
}

/* --- sprites -------------------------------------------------------------- */

#define SPRITE(x, y, ptr, ink) \
    (s_x = (x), s_y = (y), s_ptr = (ptr), s_ink = (ink), sprite())

static void crash(uint8_t top)
{
    static uint8_t step;

    if (phase_ticks < 40) {
        step = phase_ticks < 5 ? 0 : (uint8_t)(phase_ticks / 5);
        SPR_WIDE = SPR_TALL = 3;
        top -= 10;
        SPRITE(BJ_ANCHOR_X - 12, top, S_CRASH + step, C_LGREEN);
        SPRITE(BJ_ANCHOR_X - 12, top, S_CRASH_LEGS + step, C_CYAN);
    }
}

static void runner(void)
{
    static uint8_t top, x, legs;

    top = (uint8_t)((uint8_t)(bj.y >> 8) - BJ_SPRITE_H);
    if (phase == PH_WRECK) {
        crash(top);
        return;
    }
    x = BJ_ANCHOR_X;
    legs = !bj.grounded ? S_LEGS + 2 : bj.scroll_px & 8 ? S_LEGS + 1 : S_LEGS;
    if (phase >= PH_PLUG) {
        /* into the socket: line up with it, then walk on in */
        SPR_BEHIND = 3;
        if (phase_ticks < PLUG_TICKS / 2) {
            x += phase_ticks;
            top += (int8_t)((int8_t)(BJ_Y_HIGH - BJ_SPRITE_H - top) *
                            (int8_t)phase_ticks / (PLUG_TICKS / 2));
        } else {
            x += phase_ticks < PLUG_TICKS ? phase_ticks : PLUG_TICKS;
            top = BJ_Y_HIGH - BJ_SPRITE_H;
        }
        legs = phase_ticks & 4 ? S_LEGS + 1 : S_LEGS;
        if (phase_ticks >= PLUG_TICKS) {
            return;
        }
    } else if (bj.invuln_ticks && clock & 2) {
        s_n = 2;                         /* nothing can touch it: flickers */
        return;
    }
    SPRITE(x, top, S_BODY, C_LGREEN);
    SPRITE(x, top, legs, C_CYAN);
}

/* One at a time by its number: a pointer that goes through them costs more
 * than there is of either, most of the time. */
#define ICE(n) \
    if (bj.ice[n].active) { \
        SPRITE(bj.ice[n].x, bj.ice[n].y - BJ_ICE_H / 2, S_ICE, \
               bj.ice[n].hp > 1 && clock & 4 ? C_YELLOW : C_LRED); \
    }
#define BOLT(n) \
    if (bj.bolts[n].active && bj.bolts[n].x < core_x) { \
        SPRITE(bj.bolts[n].x, bj.bolts[n].y - 9, \
               S_SHOT + bj.cfg.attack_program, \
               clock & 2 ? shot_ink : C_WHITE); \
    }

static void sprites(void)
{
    static uint8_t top, age, shot_ink, turned;   /* the shield, by thirds */

    s_n = s_on = s_hi = 0;
    SPR_WIDE = SPR_TALL = SPR_BEHIND = 0;
    runner();
    if (phase == PH_RUN) {
        top = (uint8_t)((uint8_t)(bj.y >> 8) - BJ_SPRITE_H);
        ICE(0)
        ICE(1)
        ICE(2)
        shot_ink = bj.cfg.attack_program == BJ_ATK_PIERCE ? C_PURPLE : C_CYAN;
        BOLT(0)
        BOLT(1)
        if (bj.dash_ticks) {
            SPR_WIDE = two_to[s_n];
            SPRITE(BJ_ANCHOR_X - 34, top, S_DASH, C_CYAN);
        } else if (bj.shield) {
            if (!(drawn & 7) && ++turned == 3) {
                turned = 0;
            }
            SPR_WIDE = two_to[s_n];
            SPRITE(BJ_ANCHOR_X - 2, top, S_RING + turned, C_LGREEN);
        }
        /* Whatever else there is has to find one that is left. */
        if (shock && s_n < 8) {
            age = (uint8_t)(12 - shock);
            SPRITE((uint8_t)(BJ_BODY_X1 - 10 + age * 3), BJ_Y_HIGH - 21,
                   S_SHOCK + (age >> 2), C_WHITE);
            if (s_n < 8) {
                SPRITE((uint8_t)(BJ_BODY_X0 - (age + (age >> 1))),
                       BJ_Y_HIGH - 21, S_SHOCK + 4 + (age >> 2), C_CYAN);
            }
        }
        if (bj.thrusting && s_n < 8) {
            SPRITE(BJ_ANCHOR_X, (uint8_t)(top + BJ_SPRITE_H - 2),
                   S_JET + ((clock >> 1) & 3),
                   clock & 2 ? C_YELLOW : C_ORANGE);
        } else if (bj.slamming && s_n < 8) {
            SPRITE(BJ_ANCHOR_X, top < 14 ? 2 : (uint8_t)(top - 12), S_SLAM,
                   C_LBLUE);
        }
    }
    VIC(0x10) = s_hi;
    VIC(0x15) = s_on;
}

/* --- readouts ------------------------------------------------------------- */

static uint8_t fuel_px[256];             /* by fuel                         */
static uint8_t seen_fuel, seen_look;     /* what they were drawn for        */
static uint8_t seen_got, seen_all, seen_pct, seen_mark;
static uint8_t seen_ecc, seen_flags;
static uint8_t seen_dmn[BJ_DMN_COUNT];
static uint16_t op_last, op_next;        /* the timer when it was drawn, and
                                          * when there is one more pixel */
static uint8_t op_fill, op_step, op_over, op_acc;
static uint8_t pct, moved_on;

static void measure(uint8_t max)
{
    register uint8_t *p = fuel_px;
    static unsigned acc;
    static uint8_t i, w;

    acc = i = w = 0;
    do {
        *p = w;
        ++p;
        for (acc += FUEL_PX; acc >= max && w < FUEL_PX; ++w) {
            acc -= max;
        }
    } while (++i);
}

static void fuel(void)
{
    static uint8_t look;

    look = bj.fuel < bj.fuel_max >> 2 ? C_LRED << 4
           : bj.thrusting ? C_YELLOW << 4 : C_CYAN << 4;
    if (bj.fuel == seen_fuel && look == seen_look) {
        return;
    }
    seen_fuel = bj.fuel;
    seen_look = look;
    g_row = FUEL_ROW;
    g_col = PANE_COL + 11;
    g_n = FUEL_PX / 8;
    g_at = G_FUEL;
    g_val = fuel_px[bj.fuel];
    g_ink = look;
    gauge();
}

/* How close the Sys-Op is to its next move, a fortieth of the time to a
 * pixel. */
static void sysop(void)
{
    static uint8_t ink, was, was_ink;

    if (!bj.sys_period || core_x < BJ_PANE_W) {
        return;
    }
    if (bj.sys_timer > op_last) {        /* it has made one */
        op_fill = op_acc = 0;
        op_next = bj.sys_period - op_step;
    }
    op_last = bj.sys_timer;
    while (op_last <= op_next && op_fill < OP_PX) {
        ++op_fill;
        op_acc += op_over;
        if (op_acc >= OP_PX) {
            op_acc -= OP_PX;
            --op_next;
        }
        op_next = op_next > op_step ? op_next - op_step : 0;
    }
    ink = op_fill > 30 ? C_LRED << 4 : C_RED << 4;
    if (bj.sys_pending) {
        op_fill = OP_PX;
        ink = clock & 4 ? C_LRED << 4 : C_DGREY << 4;
    }
    if (op_fill == was && ink == was_ink && gauge_was[G_OP] != 255) {
        return;
    }
    was = op_fill;
    was_ink = ink;
    g_row = TOP_ROW;
    g_col = PANE_COL + 11;
    g_n = OP_PX / 8;
    g_at = G_OP;
    g_val = op_fill;
    g_ink = ink;
    gauge();
}

static char *figures(char *to, uint8_t n)
{
    register char *p = to;
    static uint8_t some;

    some = 0;
    if (n >= 100) {
        *p = '1';
        n -= 100;
        if (n >= 100) {
            *p = '2';
            n -= 100;
        }
        ++p;
        some = 1;
    }
    if (some || n >= 10) {
        *p = '0';
        while (n >= 10) {
            ++*p;
            n -= 10;
        }
        ++p;
    }
    *p = (char)('0' + n);
    return p + 1;
}

static void pulses(void)
{
    static char text[9], *end;
    static uint8_t n;

    seen_got = (uint8_t)bj_result.pulses_crossed;
    seen_all = (uint8_t)bj_result.total_pulses;
    end = figures(text, seen_got);
    *end = '/';
    end = figures(end + 1, seen_all);
    *end = 0;
    n = (uint8_t)(end - text);
    at_row = FUEL_ROW;
    at_ink = C_LGREY << 4;
    at_col = PANE_COL + 19;              /* what there was may be longer */
    put_text(n < 7 ? "  " : " ");
    at_col = (uint8_t)(PANE_COL + PLACE_COLS - n);
    put_text(text);
}

static const char *const NEXT[BJ_MARKS] = {
    "  NEXT 25% WHO TO BRING", " NEXT 50% TWIST, HALF RAM",
    "    NEXT 75% THE VAULT", "  NEXT CORE: A PAYLOAD"
};

static void data(void)
{
    static char text[5], *end;

    seen_pct = pct;
    text[0] = text[1] = text[2] = ' ';
    end = figures(pct > 99 ? text : pct > 9 ? text + 1 : text + 2, pct);
    *end = '%';
    end[1] = 0;
    at_row = BUS_ROW;
    at_ink = C_LGREY << 4;
    at_col = PANE_COL + 12;
    put_text(text);
    g_row = BUS_ROW;
    g_col = PANE_COL + 4;
    g_n = BUS_PX / 8;
    g_at = G_BUS;
    g_val = (uint8_t)((unsigned)pct * 164u >> 8);
    g_ink = C_LGREEN << 4;
    gauge();
}

/* [D] [L] [R]: green when ready, grey while cooling, bright while running, and
 * dark when this deck has no slot for it. */
static uint8_t daemon(uint8_t i)
{
    static const char *const name[BJ_DMN_COUNT] = { "[D]", "[L]", "[R]" };
    static uint8_t look;

    look = !(bj.daemon_mask & two_to[i]) ? C_DGREY << 4
           : (i == BJ_DMN_SLAM ? bj.slamming
              : i == BJ_DMN_SLIP ? bj.slip_ticks : bj.dash_ticks)
                 ? C_YELLOW << 4
           : bj.daemon_cool[i] ? C_MGREY << 4 : C_LGREEN << 4;
    if (look == seen_dmn[i]) {
        return 0;
    }
    seen_dmn[i] = look;
    at_row = BUS_ROW;
    at_col = (uint8_t)(PANE_COL + 17 + i * 3);
    at_ink = look;
    put_text(name[i]);
    return 1;
}

/* The slower ones: one of them to a picture, at most. */
static void one_of_them(void)
{
    static uint8_t now, turn;

    if (bj.shield != seen_ecc) {
        seen_ecc = bj.shield;
        at_row = FUEL_ROW;
        at_col = PANE_COL;
        at_ink = seen_ecc ? C_LGREEN << 4 : C_DGREY << 4;
        put_text("ECC");
        return;
    }
    now = (uint8_t)((bj.surge_ticks ? 1 : 0) | (bj.slip_ticks ? 2 : 0));
    if (now != seen_flags && core_x == BJ_PANE_W) {
        seen_flags = now;
        at_row = FLAG_ROW;
        at_col = PANE_COL + 7;
        at_ink = C_LRED << 4;
        put_text(now & 1 ? "SURGE" : "     ");
        at_col = PANE_COL + 14;
        at_ink = C_CYAN << 4;
        put_text(now & 2 ? "SLIP" : "    ");
        return;
    }
    if ((uint8_t)bj_result.pulses_crossed != seen_got ||
        (uint8_t)bj_result.total_pulses != seen_all) {
        pulses();
        moved_on = 1;
        return;
    }
    if (moved_on) {
        moved_on = 0;
        pct = bit_jumper_reach();
        return;
    }
    if (pct != seen_pct) {
        data();
        return;
    }
    /* The row with the next mark in it is their core's in the end, so there is
     * nothing in it by then. */
    if (bj.next_cell + 16 < bj.goal_cell) {
        now = pct < 25 ? 0 : pct < 50 ? 1 : pct < 75 ? 2 : 3;
        if (now != seen_mark) {
            if (seen_mark < now) {
                write_log(now == 1 ? "25% OF THE DATA IS BANKED"
                          : now == 2 ? "50% OF THE DATA IS BANKED"
                                     : "75% OF THE DATA IS BANKED",
                          C_LGREEN);
            }
            seen_mark = now;
            write_next(NEXT[now], C_CYAN);
            return;
        }
    } else if (seen_mark != 253) {
        seen_mark = 253;
        write_next("", C_CYAN);
    }
    if (log_line.next) {
        trickle(&log_line);
        return;
    }
    if (next_line.next) {
        trickle(&next_line);
        return;
    }
    if (++turn >= BJ_DMN_COUNT) {
        turn = 0;
    }
    daemon(turn);
}

/* The beam is well on its way down the screen again. The next picture would be
 * begun late, and the beam would catch up with it on the track. */
#define BEHIND  (VIC(0x12) >= 58 && VIC(0x12) < 178 && \
                 !(VIC(0x11) & 0x80))

static void picture(void)
{
    static uint8_t put_off;

    ++drawn;
    sprites();
    ground();
    if (BEHIND && put_off < 3) {         /* the readouts can wait, not long */
        ++put_off;
        return;
    }
    put_off = 0;
    if (drawn & 1) {
        fuel();
    } else {
        sysop();
    }
    one_of_them();
}

/* --- a dash --------------------------------------------------------------- */

static const char *const CAST[BJ_SYS_COUNT] = {
    "", "SYS-OP > CARVE_MOAT.SYS", "SYS-OP > FIREWALL_BLK.EXE",
    "SYS-OP > HUNTER_ICE.BIN", "SYS-OP > CLOCK_SURGE.OVR",
    "SYS-OP > SIGNAL_INVERT.DAT"
};

/* An empty pane, but for the words that stay. */
static void fresh_pane(void)
{
    static uint8_t i;

    log_line.next = next_line.next = 0;
    zone_ink = haunted = 0;
    t_glow = C_YELLOW << 4;
    track_reset();
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        seen_dmn[i] = 1;
    }
    seen_fuel = (uint8_t)~bj.fuel;
    seen_ecc = seen_got = seen_pct = seen_mark = 255;
    seen_flags = 0;
    op_last = 0;

    at_row = TOP_ROW;
    at_col = PANE_COL;
    at_ink = C_MGREY << 4;
    put_text("SEC");
    number(TOP_ROW, PANE_COL + 3, sec, C_MGREY);
    at_col = PANE_COL + 18;
    at_ink = C_CYAN << 4;
    put_text("BACKDOOR");
    if (bj.sys_period) {
        at_col = PANE_COL + 8;
        at_ink = C_RED << 4;
        put_text("OP");
    }
    at_row = FUEL_ROW;
    at_col = PANE_COL + 4;
    at_ink = C_CYAN << 4;
    put_text("THRUST");
    at_row = BUS_ROW;
    at_col = PANE_COL;
    at_ink = C_GREEN << 4;
    put_text("BUS");
    /* beside the pane, where the turbo's version has it in the pane */
    at_ink = C_MGREY << 4;
    at_row = PANE_ROW + BJ_Y_HIGH / 8;
    at_col = PANE_COL - 4;
    put_text("+5V");
    at_row = PANE_ROW + BJ_Y_LOW / 8;
    at_col = PANE_COL - 4;
    put_text(" 0V");
}

static void open_dash(void)
{
    static BitJumperConfig d;
    static uint8_t good, i;

    good = (uint8_t)((sec - 1) / 2);     /* 0 to 4: the deck keeps up */
    memset(&d, 0, sizeof d);
    d.sec_level = sec;
    d.deck_tier = (uint8_t)(1 + good);
    d.deck_cpu = good;
    d.runner_ref = (uint8_t)(2 + good);
    d.autorun_tier = (uint8_t)(1 + (sec > 3) + (sec > 7));
    d.attack_program = (uint8_t)(good % BJ_ATK_COUNT);
    d.pace = pace;
    d.dash = 1;
    memset(d.daemon_slots, 1, sizeof d.daemon_slots);
    d.prng_seed = dice;
    bit_jumper_init(&d);

    clock = phase = phase_ticks = shock = strike = 0;
    fresh_pane();
    measure(bj.fuel_max);
    op_step = (uint8_t)(bj.sys_period / OP_PX);
    op_over = (uint8_t)(bj.sys_period % OP_PX);
    for (i = 0; i < 24; ++i) {           /* all of the slower ones */
        picture();
    }
}

static void tick(uint8_t input)
{
    ++clock;
    if (shock) {
        --shock;
    }
    if (strike) {
        --strike;
    }
    if (phase != PH_RUN) {
        if (phase_ticks < 255) {
            ++phase_ticks;
        }
        return;
    }
    bit_jumper_update(input);
    tune_flags = (uint8_t)((bj.surge_ticks ? SID_FLAG_SURGE : 0) |
                           (bj.slip_ticks ? SID_FLAG_SLIP : 0) |
                           (bj.thrusting ? SID_FLAG_THRUST : 0));
    if (!bj.events) {
        return;
    }
    sid_audio_events(bj.events);
    if (bj.events & BJ_EV_SHOCKWAVE) {
        shock = 12;
    }
    if (bj.events & BJ_EV_SHIELD) {
        write_log("ECC SHIELD BURNED", C_LRED);
    }
    if (bj.events & BJ_EV_SYSOP) {
        write_log(CAST[bj.sys_action], C_LRED);
        strike = 40;
        if (bj.sys_action == BJ_SYS_INVERT) {
            write_next("INVERTING: MIND THE GHOST", C_PURPLE);
            seen_mark = seen_mark == 253 ? 253 : 254;
        }
    }
    if (bj.events & BJ_EV_INVERTED && seen_mark != 253) {
        seen_mark = 255;
    }
    if (bj_result.completed) {
        tune_flags = 0;
        phase = bj_result.reached_bin ? PH_PLUG
                : bj_result.fail_reason == BJ_FAIL_JACKED_OUT ? PH_DONE
                                                              : PH_WRECK;
        phase_ticks = 0;
    }
}

/* --- the end of one ------------------------------------------------------- */

static void in_box(uint8_t row, uint8_t color, const char *s)
{
    say((uint8_t)(PANE_ROW + 5 + row), color, s);
}

static void banked(void)
{
    static const uint8_t rule[8] = { 0, 0, 0, 255, 0, 0, 0, 0 };
    static char text[24], *end;
    static uint8_t i, wiped, mark;
    static const char *what;

    wiped = bj_result.fail_reason != BJ_FAIL_NONE &&
            bj_result.fail_reason != BJ_FAIL_JACKED_OUT;
    VIC(0x15) = 0;
    for (i = 0; i < 11; ++i) {
        in_box(i, C_BLACK, "                        ");
    }
    for (i = 0; i < 24; ++i) {
        at_ink = wiped ? C_RED << 4 : C_GREEN << 4;
        at_col = (uint8_t)(8 + i);
        at_row = PANE_ROW + 5;
        put_bits(rule);
        at_row = PANE_ROW + 15;
        put_bits(rule);
    }
    what = bj_result.used_autorun ? "AUTORUN.SH"
           : bj_result.fail_reason == BJ_FAIL_NONE ? "CORE BREACHED"
           : bj_result.fail_reason == BJ_FAIL_DROPPED_0V
               ? "FLATLINE: DROPPED 0V"
           : bj_result.fail_reason == BJ_FAIL_HIT_WALL ? "FLATLINE: FIREWALL"
           : bj_result.fail_reason == BJ_FAIL_HIT_ICE ? "FLATLINE: ICE"
                                                      : "JACKED OUT";
    in_box(1, bj_result.used_autorun ? C_CYAN : wiped ? C_LRED : C_LGREEN,
           what);
    memcpy(text, "DATA ", 5);
    end = figures(text + 5, bj_result.reach);
    memcpy(end, "%", 2);
    in_box(3, C_YELLOW, text);
    mark = (uint8_t)(bj_result.reach / BJ_MARK_PCT);
    memcpy(text, "0 OF 4 MARKS BANKED", 20);
    text[0] = (char)('0' + mark);
    in_box(5, C_WHITE, text);
    if (mark >= BJ_MARKS) {
        in_box(7, C_LGREEN, "PAYLOAD SLOT OPEN");
    } else {
        memcpy(text, "QUICK-HACKS +0", 15);
        text[13] = (char)('0' + bit_jumper_mark_bonus(mark));
        in_box(7, C_LGREEN, text);
    }
    in_box(9, C_MGREY, "FIRE: AGAIN");
}

/* Pictures in a second, for the trial. */
static uint8_t pictures, count;

static void pace_shown(uint8_t due)
{
    ++pictures;
    count += due;
    if (count >= 50) {
        count -= 50;
        number(24, 26, pictures, C_MGREY);
        pictures = 0;
    }
}

/* 0 when they have had enough of it. */
static uint8_t dash(void)
{
    static uint8_t due, tap, stick, shown;

    open_dash();
    say(PANE_ROW + 2, C_LBLUE, "HANDSHAKE_9600.SID");
    say(PANE_ROW + 4, C_YELLOW, "BACKDOOR DASH");
    say(PANE_ROW + 9, C_WHITE, "PUSH UP TO JACK IN");
    say(PANE_ROW + 11, C_LGREY, "UP JUMP/THRUST  FIRE");
    say(PANE_ROW + 12, C_MGREY, "DN SLAM LT SLIP RT DASH");
    say(PANE_ROW + 14, C_CYAN, bj.cfg.autorun_tier == 1
                                   ? "R: AUTORUN.SH TO 25%"
                               : bj.cfg.autorun_tier == 2
                                   ? "R: AUTORUN.SH TO 50%"
                                   : "R: AUTORUN.SH TO 75%");
    press();
    do {
        ++dice;
        tap = press();
        if (tap & BJ_IN_ABORT) {
            return 0;
        }
    } while (!(tap & (BJ_IN_UP | IN_R)));
    if (tap & IN_R) {
        bit_jumper_autorun();
        phase = PH_DONE;
    } else {
        fresh_pane();                    /* without the words */
        write_log(bj.sys_period ? "JACKED IN. SYS-OP ON THE LINE"
                                : "JACKED IN. RIDE THE CARRIER", C_LGREEN);
    }
    shown = 0;
    ticks = pictures = count = 0;
    for (;;) {
        while (!ticks) {
        }
        due = ticks;
        ticks -= due;
        if (!shown) {
            picture();
            pace_shown(due);
        }
        if (due > 4) {
            due = 4;                     /* it goes slower, then */
        }
        do {
            tap = press();
            stick = held & (BJ_IN_UP | BJ_IN_DOWN | BJ_IN_LEFT |
                            BJ_IN_RIGHT | BJ_IN_FIRE);
            tick((uint8_t)(stick | (tap & 0x3F)));
        } while (--due);
        if (phase == PH_RUN) {
            continue;
        }
        if (!shown && (phase == PH_DONE ||
                       phase_ticks > (phase == PH_PLUG ? PLUG_TICKS + 30
                                                       : 45))) {
            shown = 1;
            phase_ticks = 0;
            banked();
            press();
            ticks = 0;
        } else if (shown && phase_ticks > RESTART / 2) {
            if (tap & BJ_IN_ABORT) {
                return 0;
            }
            if (tap & (BJ_IN_UP | BJ_IN_FIRE)) {
                return 1;
            }
        }
    }
}

/* --- before one ----------------------------------------------------------- */

static void pick(void)
{
    static const char *const keys[6] = {
        "UP", "UP, HELD", "FIRE", "DOWN", "LEFT", "RIGHT"
    };
    static const char *const what[6] = {
        "JUMP", "JETS", "SHOOT", "GROUND_SLAM", "CLOCK_SLIP", "PHASE_DASH"
    };
    static const char *const paces[BJ_PACE_COUNT] = {
        "         EASY         ", "        NORMAL        ",
        "         HARD         ", "    CYBERPSYCHOSIS    "
    };
    static const uint8_t pace_is[BJ_PACE_COUNT] = {
        BJ_PACE_EASY, BJ_PACE_NORMAL, BJ_PACE_HARD, BJ_PACE_MAX
    };
    static uint8_t at = 1, i, got, fresh;

    VIC(0x15) = 0;
    wipe();
    say(0, C_CYAN, "GHOSTWIRE//64: BACKDOOR DASH");
    say(1, C_DGREY, "A TRIAL FOR A C64 WITH NOTHING ADDED");
    say(3, C_LGREY, "YOU ARE THE .BIN. RUN THEIR BUS TO");
    say(4, C_LGREY, "THE SYSTEM CORE AT THE END OF IT.");
    for (i = 0; i < 6; ++i) {
        line((uint8_t)(11 + i), i < 3 ? C_LGREY : C_CYAN, keys[i], what[i]);
    }
    say(18, C_DGREY, "THE LAST THREE COME WITH BETTER DECKS");
    say(20, C_GREEN, "UP/DOWN: HOW HARD   LEFT/RIGHT: SEC");
    say(21, C_LGREEN, "FIRE: GO");
    say(23, C_ORANGE, "B: THE SYS-OP FIGHT INSTEAD");
    say(24, C_DGREY, "STICK IN PORT 2, OR W A S D AND SPACE");
    press();
    fresh = 1;
    for (;;) {
        if (fresh) {
            fresh = 0;
            say(7, C_WHITE, "SEC   ");
            number(7, 21, sec, C_WHITE);
            say(8, C_YELLOW, paces[at]);
        }
        ++dice;
        got = press();
        if (got & BJ_IN_UP && at < BJ_PACE_COUNT - 1) {
            ++at;
            fresh = 1;
        }
        if (got & BJ_IN_DOWN && at) {
            --at;
            fresh = 1;
        }
        if (got & BJ_IN_LEFT && sec > 1) {
            --sec;
            fresh = 1;
        }
        if (got & BJ_IN_RIGHT && sec < 10) {
            ++sec;
            fresh = 1;
        }
        if (got & IN_B) {
            leave(GAME_FIGHT);
        }
        if (got & BJ_IN_FIRE) {
            pace = pace_is[at];
            return;
        }
    }
}

int main(void)
{
    static uint8_t i;

    SPR_MULTI = 3;
    rom_to = 0xC4;
    rom_page = SPRITE_PAGE;
    for (i = 0; i < SPRITE_PAGES; ++i, ++rom_to, ++rom_page) {
        rom_get();
    }
    for (;;) {
        tune(SID_TRACK_COBALT);
        pick();
        tune(BJ_SID_HANDSHAKE);
        do {
            wipe();
            say(0, C_DGREY, "GHOSTWIRE//64");
            at_row = 24;
            at_col = 6;
            at_ink = C_DGREY << 4;
            put_text("PICTURES A SECOND:");
        } while (dash());
    }
}
