/*
 * Overlay 3: Bit Jumper at the deck.
 *
 * The track is characters in rows 6 to 16, scrolled a pixel at a time by the
 * raster split and moved a column when the pixels run out. The runner, ICE,
 * bolts, shield and cartridge are sprites. The core's pane is drawn 112 pixels
 * in from the left, so what it throws in from its right edge arrives at the
 * edge of the screen.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell64.h"
#include "deck.h"

#define OX        112            /* screen x of pane x 0                    */
#define OX_CHARS  (OX / 8)
#define BAND_TOP  6              /* rows of the scrolled band               */
#define BAND_H    11
#define SPRITE_X  (OX + 24)      /* sprite x of pane x 0                    */
#define SPRITE_Y  72             /* sprite y of pane y 0: row 10 is +5V     */
#define RESTART   35             /* frames before the result can be left    */

#define KEY_STOP  63             /* matrix codes, in $CB                    */
#define KEY_ARROW 57
#define K_KEYCODE (*(uint8_t *)0x00CB)

enum Phase { PHASE_READY, PHASE_RUN, PHASE_RESULT };

static uint8_t phase, ticks, was_held, note_ticks;
static int last_k;
static uint8_t column[BAND_H];
static uint8_t *const sprite_ptr = (uint8_t *)0x07F8;

/* --- the track ----------------------------------------------------------- */

/* What stands in one character column of the world, two to a cell. */
static void shape(int w)
{
    uint8_t cell, half, high, height, i, edge;

    memset(column, G_SPACE, sizeof column);
    if (w < 0 || (w >> 1) >= bj.cell_count) {
        return;
    }
    cell = (uint8_t)(w >> 1);
    half = (uint8_t)(w & 1);
    high = bj.segments[cell] & BJ_CELL_HIGH;

    if (bj.segments[cell] & BJ_CELL_WALL) {
        height = bit_jumper_wall_height(cell);
        edge = half ? G_LHALF : G_RHALF;
        column[2] = column[3] = edge;
        if (height > 1) {
            column[0] = column[1] = edge;
        }
    }
    if (high) {
        column[4] = G_TOP;
        /* The step down or up, on the plateau's side of it. */
        edge = G_SPACE;
        if (half && cell + 1 < bj.cell_count &&
            !(bj.segments[cell + 1] & BJ_CELL_HIGH)) {
            edge = G_RBAR;
        } else if (!half && cell &&
                   !(bj.segments[cell - 1] & BJ_CELL_HIGH)) {
            edge = G_LBAR;
        }
        if (edge != G_SPACE) {
            for (i = 5; i < BAND_H; ++i) {
                column[i] = edge;
            }
        }
    } else {
        column[10] = G_HLINE;
    }
    /* Where an inversion is about to put the trace. */
    if (bj.warn_ticks && cell >= bj.invert_cell &&
        cell < bj.invert_cell + BJ_INVERT_CELLS) {
        column[high ? 10 : 4] = G_CHECK;
    }
}

static void draw_column(uint8_t c, int k)
{
    uint8_t i;
    uint8_t *at = SCREEN + BAND_TOP * COLS + c;

    shape(k + c);
    for (i = 0; i < BAND_H; ++i, at += COLS) {
        *at = column[i];
    }
}

void shift_band(void);           /* irq.s: rows BAND_TOP to BAND_TOP+BAND_H */

/* Bring the band up to where the track now is. */
static void scroll_track(uint8_t dirty)
{
    int k = (int)((bj.scroll_px + 7) >> 3) - OX_CHARS;
    uint8_t c;

    if (dirty || k < last_k || k > last_k + 1) {
        for (c = 0; c < COLS; ++c) {
            draw_column(c, k);
        }
    } else if (k != last_k) {
        shift_band();
        draw_column(COLS - 1, k);
    }
    last_k = k;
    /* 38 columns, so the edges hide the comings and goings. */
    split_scroll = (uint8_t)(0xC0 | ((0 - bj.scroll_px) & 7));
}

static void band_colors(uint8_t hot)
{
    static const uint8_t calm[BAND_H] = {
        LRED, LRED, LRED, LRED, WHITE, YELLOW, YELLOW, YELLOW, YELLOW,
        YELLOW, WHITE
    };
    uint8_t i;

    for (i = 0; i < BAND_H; ++i) {
        memset(COLOR + (BAND_TOP + i) * COLS,
               hot && i >= 4 ? (hot > 1 ? LRED : ORANGE) : calm[i], COLS);
    }
}

/* --- the sprites --------------------------------------------------------- */

static uint8_t x_high, enabled;

static void place(uint8_t n, int x, uint8_t y, uint8_t shape_no,
                  uint8_t color)
{
    uint8_t bit = (uint8_t)(1 << n);

    if (x < 0 || x > 343) {
        return;
    }
    VREG(n * 2) = (uint8_t)x;
    VREG(n * 2 + 1) = y;
    if (x > 255) {
        x_high |= bit;
    }
    sprite_ptr[n] = (uint8_t)(((unsigned)sprite_data >> 6) + shape_no);
    VREG(0x27 + n) = color;
    enabled |= bit;
}

static void sprites(void)
{
    uint8_t i, frame_no, top, wiped;
    const BitJumperBolt *b;
    const BitJumperIce *e;

    x_high = enabled = 0;
    top = (uint8_t)((bj.y >> 8) - BJ_SPRITE_H + SPRITE_Y);
    wiped = bj_result.completed && !bj_result.reached_bin &&
            bj_result.fail_reason != BJ_FAIL_JACKED_OUT;
    frame_no = !bj.grounded ? 2
             : phase == PHASE_RUN ? (uint8_t)((bj.scroll_px >> 3) & 1) : 0;

    /* Flickering: it cannot be touched, or it is coming apart. */
    if (wiped ? phase == PHASE_RESULT && ticks < 24 && (ticks & 2)
              : !bj.invuln_ticks || (frame_count & 2)) {
        place(0, SPRITE_X + BJ_ANCHOR_X, top, SPR_RUNNER + frame_no, CYAN);
    }
    if (bj.shield && !wiped) {
        place(1, SPRITE_X + BJ_ANCHOR_X, top, SPR_SHIELD,
              (frame_count & 8) ? LGREEN : GREEN);
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        e = &bj.ice[i];
        if (e->active) {
            place((uint8_t)(2 + i), SPRITE_X + e->x,
                  (uint8_t)(e->y - BJ_ICE_H / 2 + SPRITE_Y), SPR_ICE,
                  e->hp > 1 && (frame_count & 4) ? YELLOW : LRED);
        }
    }
    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        b = &bj.bolts[i];
        if (b->active) {
            place((uint8_t)(5 + i), SPRITE_X + b->x,
                  (uint8_t)(b->y + SPRITE_Y -
                            (bj.cfg.attack_program == BJ_ATK_ARC ? 9 : 0)),
                  SPR_BOLT,
                  bj.cfg.attack_program == BJ_ATK_PIERCE ? PURPLE : CYAN);
        }
    }
    place(7, SPRITE_X + (int)(bj.goal_cell * BJ_CELL_W) - (int)bj.scroll_px,
          (uint8_t)(BJ_Y_HIGH - 18 + SPRITE_Y), SPR_CART,
          (frame_count & 16) ? WHITE : LGREEN);

    VREG(0x10) = x_high;
    VREG(0x15) = enabled;
}

/* A bolt's shape depends on the attack program loaded. */
static void shape_bolt(void)
{
    uint8_t *s = sprite_data + SPR_BOLT * 64;
    uint8_t row, bend;

    memset(s, 0, 64);
    if (bj.cfg.attack_program == BJ_ATK_ARC) {
        for (row = 0; row < 20; ++row) {
            bend = (uint8_t)((row < 9 ? 9 - row : row - 9) / 2);
            /* Three pixels, further left towards the tips. */
            s[row * 3] = (uint8_t)(0xE0 >> (4 - (bend > 4 ? 4 : bend)));
        }
        return;
    }
    s[0] = s[3] = 0xFC;
    if (bj.cfg.attack_program == BJ_ATK_PIERCE) {
        s[0] = s[3] = 0xFF;
        s[1] = 0xF0;
    }
}

/* --- words --------------------------------------------------------------- */

static void centred(uint8_t y, const char *s, uint8_t color)
{
    uint8_t len = (uint8_t)strlen(s);

    fill(0, y, COLS, G_SPACE, BLACK);
    put((uint8_t)((COLS - len) / 2), y, s, color);
}

static void note(const char *s, uint8_t color)
{
    centred(22, s, color);
    note_ticks = 75;
}

static void at_row(uint8_t y, uint8_t color, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    centred(y, line, color);
}

/* What the instruments show now. Drawing all of them takes longer than a
 * frame, so one is looked at each tick and only what moved is drawn again. */
#define GAUGES 4
static uint8_t was_thrust[2], was_pct, was_ecc, was_dmn[BJ_DMN_COUNT];
static uint8_t was_op, gauge_turn;

static void forget_gauges(void)
{
    was_thrust[0] = was_thrust[1] = was_pct = was_ecc = was_op = 0xFF;
    memset(was_dmn, 0xFF, sizeof was_dmn);
    gauge_turn = 0;
}

/* A run of cells, written straight to memory: chr() is too slow for this. */
static void bar(uint8_t x, uint8_t y, uint8_t w, uint8_t lit, uint8_t color)
{
    unsigned at = y * COLS + x;
    uint8_t i;

    for (i = 0; i < w; ++i, ++at) {
        SCREEN[at] = i < lit ? G_LHALF : G_CHECK;
        COLOR[at] = i < lit ? color : DGREY;
    }
}

static void gauge(uint8_t which)
{
    static const char *const name[BJ_DMN_COUNT] = { "[D]", "[L]", "[R]" };
    uint8_t i, color, lit, pct;

    switch (which) {
    case 0:
        lit = (uint8_t)(bj.fuel * 10u / bj.fuel_max);
        color = bj.thrusting ? YELLOW : CYAN;
        if (lit != was_thrust[0] || color != was_thrust[1]) {
            was_thrust[0] = lit;
            was_thrust[1] = color;
            put(6, 18, "THRUST", lit < 3 ? LRED : CYAN);
            bar(13, 18, 10, lit, color);
        }
        break;
    case 1:
        pct = bj_result.total_pulses
                  ? (uint8_t)(bj_result.pulses_crossed * 100u /
                              bj_result.total_pulses) : 0;
        if (pct > 100) {
            pct = 100;
        }
        if (pct != was_pct) {
            was_pct = pct;
            put(1, 19, "BIN", GREEN);
            bar(6, 19, 17, (uint8_t)(pct * 17u / 100u), LGREEN);
            sprintf(line, "%u%%", pct);
            field(24, 19, 4, line, LGREY, 0);
        }
        break;
    case 2:
        color = bj.shield ? LGREEN : DGREY;
        if (color != was_ecc) {
            was_ecc = color;
            put(1, 18, "ECC", color);
        }
        for (i = 0; i < BJ_DMN_COUNT; ++i) {
            color = !(bj.daemon_mask & (1u << i)) ? DGREY
                  : bj.glitch_ticks && i == bj.glitch_daemon ? LRED
                  : bj.daemon_cool[i] ? MGREY : LGREEN;
            if (color != was_dmn[i]) {
                was_dmn[i] = color;
                put((uint8_t)(29 + i * 4), 18, name[i], color);
            }
        }
        break;
    default:
        if (!bj.sys_period) {
            break;
        }
        lit = bj.sys_pending ? 6
                             : (uint8_t)(6u * (bj.sys_period - bj.sys_timer) /
                                         bj.sys_period);
        if (lit != was_op) {
            was_op = lit;
            put(30, 19, "OP", RED);
            bar(33, 19, 6, lit, LRED);
        }
        break;
    }
}

/* The instruments under the track. */
static void gauges(void)
{
    uint8_t i;

    for (i = 0; i < GAUGES; ++i) {
        gauge(i);
    }
}

static void ready_text(void)
{
    centred(2, sid_audio_track_name(deck_cfg.sid_track_id), LBLUE);
    centred(3, "BIT JUMPER", YELLOW);
    centred(20, "PUSH UP OR FIRE TO JACK IN", WHITE);
    centred(21, "UP JUMP, HOLD TO THRUST. FIRE SHOOTS", LGREY);
    centred(22, "DOWN SLAM  LEFT SLIP  RIGHT DASH", MGREY);
    if (bj.cfg.autorun_tier) {
        at_row(23, CYAN, "A: AUTORUN.SH V%u.0", bj.cfg.autorun_tier);
    }
    centred(24, "LEFT ARROW: BACK OUT", DGREY);
}

static void show_result(void)
{
    static const char *const verdict[4] = {
        "BLACK ICE FEEDBACK", "ACCESS DENIED", "NODE BREACHED",
        "CRITICAL ROOT"
    };
    static const char *const fail[] = {
        ".BIN CAPTURED", "FLATLINE: DROPPED 0V", "FLATLINE: FIREWALL",
        "FLATLINE: ICE", "JACKED OUT"
    };
    const BitJumperResult *r = &bj_result;
    uint8_t won = r->ram_discount_pct != 0, i;

    split_scroll = 0xC8;
    for (i = 20; i < ROWS; ++i) {
        fill(0, i, COLS, G_SPACE, BLACK);
    }
    for (i = BAND_TOP; i < BAND_TOP + BAND_H; ++i) {
        fill(0, i, COLS, G_SPACE, BLACK);
    }
    box(5, 7, 30, 9, won ? GREEN : RED);
    if (r->used_autorun) {
        at_row(8, CYAN, "AUTORUN.SH V%u.0", bj.cfg.autorun_tier);
    } else {
        centred(8, fail[r->fail_reason], r->reached_bin ? LGREEN : LRED);
    }
    at_row(9, YELLOW, "WAVE BONUS %+d  ICE %u", r->wave_skill_bonus,
        r->ice_kills);
    at_row(10, WHITE, "D20:%u%s =%d VS %u", r->raw_d20,
        r->entanglement_used ? " BLOCKED" : "", r->total_roll, r->target_dc);
    at_row(11, MGREY, "CPU+%u PRG+%u CND%+d VAN%+d", r->cpu_bonus, r->prog_tier,
        r->condition_roll_mod, r->van_scout_mod);
    centred(12, verdict[r->outcome_tier], won ? LGREEN : LRED);
    at_row(13, r->trace_delta ? LRED : MGREY, "TRACE +%u%%%s", r->trace_delta,
        r->junk_glitched ? " GLITCH" : "");
    /* The side walls, which the centred lines wiped. */
    for (i = 8; i < 15; ++i) {
        chr(5, i, G_VLINE, won ? GREEN : RED);
        chr(34, i, G_VLINE, won ? GREEN : RED);
    }
}

static void resolved(void)
{
    phase = PHASE_RESULT;
    ticks = 0;
    sound_flags = 0;
}

/* --- the run ------------------------------------------------------------- */

static uint8_t leave(uint8_t played)
{
    deck_played = played;
    VREG(0x15) = 0;
    VREG(0x20) = BLACK;
    split_scroll = 0xC8;
    sound_flags = 0;
    return W_JOB;
}

static uint8_t step(void)
{
    static const char *const cast[BJ_SYS_COUNT] = {
        "", "SYS-OP > CARVE_MOAT.SYS", "SYS-OP > FIREWALL_BLK.EXE",
        "SYS-OP > HUNTER_ICE.BIN", "SYS-OP > CLOCK_SURGE.OVR",
        "SYS-OP > SIGNAL_INVERT.DAT"
    };
    uint8_t in = held_keys(), warned = bj.warn_ticks != 0;
    uint16_t events;

    if (K_KEYCODE == KEY_STOP || K_KEYCODE == KEY_ARROW) {
        in |= BJ_IN_ABORT;
    }
    bit_jumper_update(in);
    events = bj.events;
    sid_audio_events(events);
    sound_flags = (uint8_t)((bj.surge_ticks ? SID_FLAG_SURGE : 0) |
                            (bj.slip_ticks ? SID_FLAG_SLIP : 0) |
                            (bj.thrusting ? SID_FLAG_THRUST : 0));
    if (events & BJ_EV_SYSOP) {
        note(cast[bj.sys_action], LRED);
    } else if (events & BJ_EV_GLITCH) {
        note("JUNK GLITCH: DAEMON JAMMED.", LRED);
    } else if (events & BJ_EV_SHIELD) {
        note("ECC SHIELD BURNED.", YELLOW);
    }
    /* Whether the track itself changed. */
    return (events & (BJ_EV_SYSOP | BJ_EV_WALL_DOWN | BJ_EV_INVERTED)) != 0 ||
           warned != (bj.warn_ticks != 0);
}

uint8_t deck_run(void)
{
    uint8_t k, in, dirty = 0, hot = 0, was_hot = 0;

    cls();
    memset(COLOR, LGREY, COLS * ROWS);
    bit_jumper_init(&deck_cfg);
    music(deck_cfg.sid_track_id);
    shape_bolt();
    VREG(0x17) = VREG(0x1D) = VREG(0x1B) = 0;
    VREG(0x1C) = 0x01;            /* the runner is multicolour */
    VREG(0x25) = LBLUE;
    VREG(0x26) = WHITE;

    phase = PHASE_READY;
    ticks = 0;
    note_ticks = 0;
    forget_gauges();
    band_colors(0);
    scroll_track(1);
    sprintf(line, "SEC %u", bj.cfg.sec_level);
    put(1, 0, line, MGREY);
    put(30, 0, bj.cfg.context == BJ_CTX_LIVE_HACK ? "LIVE-HACK" : "PRE-SCOUT",
        bj.cfg.context == BJ_CTX_LIVE_HACK ? LRED : CYAN);

    if (deck_auto && bit_jumper_autorun()) {
        resolved();
        show_result();
    } else {
        ready_text();
        gauges();
        sprites();
    }
    flush_keys();
    was_held = BJ_IN_UP | BJ_IN_FIRE;   /* whatever got us here */

    for (;;) {
        frame();
        if (ticks < 255) {
            ++ticks;
        }
        if (phase == PHASE_RUN) {
            /* Draw first, while the beam is away from the track. */
            scroll_track(dirty);
            sprites();
            if (hot != was_hot) {
                was_hot = hot;
                band_colors(hot);
            }
            gauge(gauge_turn);
            gauge_turn = (uint8_t)((gauge_turn + 1) % GAUGES);
            dirty = step();
            hot = bj.surge_ticks ? ((frame_count & 8) ? 2 : 1) : 0;
            VREG(0x20) = bj.glitch_ticks && (frame_count & 4) ? PURPLE : BLACK;
            if (note_ticks && !--note_ticks) {
                fill(0, 22, COLS, G_SPACE, BLACK);
            }
            if (bj_result.completed) {
                resolved();
                sprites();
            }
            continue;
        }

        in = (uint8_t)(held_keys() & (BJ_IN_UP | BJ_IN_FIRE));
        k = get_key();
        if (phase == PHASE_READY) {
            if (k == K_BACK) {
                return leave(0);
            }
            if (k == 'a' && bit_jumper_autorun()) {
                resolved();
                show_result();
            } else if (in && !was_held) {
                phase = PHASE_RUN;
                for (in = 20; in < ROWS; ++in) {
                    fill(0, in, COLS, G_SPACE, BLACK);
                }
                fill(0, 2, COLS, G_SPACE, BLACK);
                fill(0, 3, COLS, G_SPACE, BLACK);
                note(bj.sys_period ? "JACKED IN. SYS-OP ON THE LINE."
                                   : "JACKED IN. RIDE THE CARRIER.", LGREEN);
                dirty = 0;
            }
        } else {
            /* Let the wipe-out play before the verdict covers it. */
            if (ticks < 25 && !bj_result.used_autorun) {
                sprites();
            } else if (ticks == 25 && !bj_result.used_autorun) {
                VREG(0x15) = 0;
                show_result();
            } else if (ticks == RESTART) {
                put(8, 20, "FIRE OR RETURN: CONTINUE", LBLUE);
            } else if (ticks > RESTART && in && !was_held) {
                return leave(1);
            }
        }
        was_held = in;
    }
}
