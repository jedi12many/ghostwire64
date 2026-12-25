/*
 * BIT JUMPER core: portable rules and physics.
 *
 * Builds with gcc (PC prototype) and cc65 (C64). Keep it that way:
 *   - stdint.h only, no platform headers, no heap, no float
 *   - declarations at the top of a block (cc65 2.19)
 *   - no struct passing or returning by value
 *   - int is 16 bits on the 6502, so no intermediate may rely on 32 bits
 *
 * All coordinates are pane-local pixels (the 208x152 Primary Detail Pane).
 * The core runs at 50 ticks per second (PAL).
 */
#ifndef BIT_JUMPER_CORE_H
#define BIT_JUMPER_CORE_H

#include <stdint.h>

#define BJ_TICK_HZ 50

/* --- geometry ------------------------------------------------------------ */
#define BJ_PANE_W    208
#define BJ_PANE_H    152
#define BJ_CELL_W    16
#define BJ_Y_HIGH    58              /* +5V plateau line                    */
#define BJ_Y_LOW     108             /* 0V trough line                      */
#define BJ_ANCHOR_X  40              /* sprite left edge, never moves       */
#define BJ_SPRITE_W  24
#define BJ_SPRITE_H  21
#define BJ_FOOT_X0   48              /* foot span, [X0, X1)                 */
#define BJ_FOOT_X1   56
#define BJ_FOOT_MID  52
#define BJ_BODY_X0   46              /* hurt box, [X0, X1)                  */
#define BJ_BODY_X1   58
#define BJ_BODY_H    18
#define BJ_WALL_DX   5               /* firewall offset inside its cell     */
#define BJ_WALL_W    6
#define BJ_WALL_H    14              /* one block; SEC 7+ can stack two     */

/* --- track --------------------------------------------------------------- */
#define BJ_MAX_CELLS  256            /* one 6502 page                       */
#define BJ_CELL_HIGH  0x01
#define BJ_CELL_WALL  0x02
#define BJ_CELL_BIN   0x04
#define BJ_CELL_PULSE_SHIFT 3        /* bits 3-7: rolling plateau index     */

/* --- input bits (held state; the core finds the edges itself) -------------
 * C64 port 2: up = BJ_IN_UP, fire = BJ_IN_FIRE, and so on. */
#define BJ_IN_UP     0x01            /* jump, then hold to thrust           */
#define BJ_IN_FIRE   0x02            /* attack program                      */
#define BJ_IN_ABORT  0x04
#define BJ_IN_DOWN   0x08            /* GROUND_SLAM.EXE                     */
#define BJ_IN_LEFT   0x10            /* CLOCK_SLIP.DAT                      */
#define BJ_IN_RIGHT  0x20            /* PHASE_DASH.SYS                      */

/* --- attack programs ----------------------------------------------------- */
#define BJ_ATK_PULSE    0            /* PULSE_SHOT: stops at first target   */
#define BJ_ATK_PIERCE   1            /* PIERCE_BEAM: goes through           */
#define BJ_ATK_ARC      2            /* ARC_WAVE: 20 px tall                */
#define BJ_ATK_COUNT    3
#define BJ_MAX_BOLTS    2
#define BJ_BOLT_W       4            /* pulse and arc; the beam is longer   */
#define BJ_BEAM_W       10
#define BJ_BOLT_SPD     5

/* --- counter-daemons ----------------------------------------------------- */
#define BJ_DMN_SLAM     0            /* slot 1: T1 and up                   */
#define BJ_DMN_SLIP     1            /* slot 2: T2 and up                   */
#define BJ_DMN_DASH     2            /* slot 3: T4 and up                   */
#define BJ_DMN_COUNT    3
#define BJ_SLAM_COOLDOWN  200
#define BJ_SLIP_COOLDOWN  300
#define BJ_DASH_COOLDOWN  250
#define BJ_SLAM_REACH     24         /* shockwave range ahead, px           */
#define BJ_SLIP_TICKS     125
#define BJ_DASH_TICKS     8
#define BJ_DASH_STEP      4          /* extra px per tick: 32 in all        */
#define BJ_INVULN_TICKS   24

/* --- thrust -------------------------------------------------------------- */
#define BJ_THRUST_DRAIN   2

/* --- ICE ----------------------------------------------------------------- */
#define BJ_MAX_ICE    3              /* VIC-II sprites 2-4                  */
#define BJ_ICE_W      12
#define BJ_ICE_H      10
#define BJ_ICE_LOW_Y  44             /* hits a runner on the +5V line       */
#define BJ_ICE_HIGH_Y 18             /* hits a runner hovering up high      */
#define BJ_ICE_SPD    1              /* px per tick on top of the scroll    */

/* --- Sys-Op (SEC 3 and up) ----------------------------------------------- */
#define BJ_SYS_NONE      0
#define BJ_SYS_MOAT      1           /* CARVE_MOAT.SYS        SEC 3+        */
#define BJ_SYS_WALL      2           /* FIREWALL_BLK.EXE      SEC 3+        */
#define BJ_SYS_ICE       3           /* HUNTER_ICE.BIN        SEC 4+        */
#define BJ_SYS_SURGE     4           /* CLOCK_SURGE.OVR       SEC 5+        */
#define BJ_SYS_INVERT    5           /* SIGNAL_INVERT.DAT     SEC 7+        */
#define BJ_SYS_COUNT     6
#define BJ_SYS_MIN_LEVEL 3
#define BJ_SYS_NEAR      120         /* strikes land this far ahead of the  */
#define BJ_SYS_FAR       160         /* sprite anchor, and start on screen  */
#define BJ_MOAT_MAX      4           /* widest pit any strike leaves, cells */
#define BJ_SURGE_TICKS   150
#define BJ_WARN_TICKS    50
#define BJ_INVERT_CELLS  6

/* --- config values ------------------------------------------------------- */
#define BJ_CTX_PRE_SCOUT  0
#define BJ_CTX_LIVE_HACK  1
#define BJ_COND_MINT      0
#define BJ_COND_WORN      1
#define BJ_COND_JUNK      2
#define BJ_SKILL_CARRIER_STAB  0x01
#define BJ_SKILL_RIG_JOCKEY    0x02  /* +40 thrust fuel                     */

/* --- fail reasons -------------------------------------------------------- */
#define BJ_FAIL_NONE        0
#define BJ_FAIL_DROPPED_0V  1
#define BJ_FAIL_HIT_WALL    2
#define BJ_FAIL_HIT_ICE     3
#define BJ_FAIL_JACKED_OUT  4

/* --- per-tick events, for sound, effects and the log --------------------- */
#define BJ_EV_JUMP       0x0001
#define BJ_EV_SHOT       0x0002
#define BJ_EV_SHIELD     0x0004      /* ECC charge spent                    */
#define BJ_EV_WALL_DOWN  0x0008
#define BJ_EV_ICE_DOWN   0x0010
#define BJ_EV_DONE       0x0020
#define BJ_EV_SYSOP      0x0040      /* a cast: see sys_action              */
#define BJ_EV_INVERTED   0x0080      /* the telegraphed inversion landed    */
#define BJ_EV_SLAM       0x0100
#define BJ_EV_SLIP       0x0200
#define BJ_EV_DASH       0x0400
#define BJ_EV_SHOCKWAVE  0x0800

typedef struct {
    uint8_t context;        /* BJ_CTX_*                                     */
    uint8_t sec_level;      /* 1..10                                        */
    uint8_t deck_tier;      /* 1..5                                         */
    uint8_t deck_cpu;       /* 0..4                                         */
    uint8_t deck_cond;      /* BJ_COND_*                                    */
    uint8_t runner_ref;     /* 1..6                                         */
    uint8_t skill_flags;    /* BJ_SKILL_*                                   */
    uint8_t heat_pct;       /* 0..100, only matters in a live hack          */
    uint8_t attack_program; /* BJ_ATK_*                                     */
    uint16_t prng_seed;
} BitJumperConfig;

typedef struct {
    uint8_t done;
    uint8_t reached_bin;
    uint16_t pulses_crossed;
    uint16_t total_pulses;
    uint8_t ice_purged;
    int8_t wave_skill_bonus;   /* -3..+5                                    */
    uint8_t fail_reason;       /* BJ_FAIL_*                                 */
} BitJumperResult;

/* Physics knobs the debug HUD can change mid-run. 8.8 fixed point. */
typedef struct {
    int16_t gravity;           /* added to vy every tick                    */
    int16_t jump_adjust;       /* added to the tier's jump impulse          */
    int16_t thrust_accel;      /* upward push per tick while thrusting      */
    int16_t thrust_climb;      /* fastest climb under thrust                */
} BitJumperTuning;

typedef struct {
    uint8_t active;
    uint8_t x;                 /* left edge, pane px                        */
    uint8_t y;                 /* pane px                                   */
    uint8_t hit_mask;          /* ICE already hit by this piercing beam     */
} BitJumperBolt;

typedef struct {
    uint8_t active;
    uint8_t hp;
    uint8_t x;                 /* left edge, pane px                        */
    uint8_t y;                 /* centre, pane px                           */
    uint8_t base;              /* BJ_ICE_LOW_Y or BJ_ICE_HIGH_Y             */
    uint8_t phase;             /* position on the sine wave, 0..31          */
} BitJumperIce;

typedef struct {
    uint8_t segments[BJ_MAX_CELLS];
    uint8_t tall[BJ_MAX_CELLS / 8];   /* bit set: firewall is two blocks    */
    BitJumperConfig cfg;       /* clamped copy                              */
    BitJumperBolt bolts[BJ_MAX_BOLTS];
    BitJumperIce ice[BJ_MAX_ICE];
    uint16_t lfsr;             /* one generator for track and Sys-Op        */

    uint8_t sys_period;        /* ticks between casts, 0 = unmanned         */
    uint8_t sys_timer;
    uint8_t sys_pending;       /* BJ_SYS_* waiting for a fair target        */
    uint8_t sys_wait;          /* how long it has waited                    */
    uint8_t sys_action;        /* last BJ_SYS_* cast                        */
    uint8_t sys_cell;          /* first cell it targeted                    */
    uint8_t sys_span;          /* how many cells                            */
    uint8_t warn_ticks;        /* > 0: an inversion is coming               */
    uint8_t invert_cell;
    uint8_t surge_ticks;

    uint8_t cell_count;        /* 96..240                                   */
    uint8_t goal_cell;
    uint8_t next_cell;         /* next cell to count as crossed             */

    uint16_t scroll_px;        /* world x of the pane's left edge           */
    uint8_t scroll_sub;        /* 1/256 px                                  */
    uint8_t step;              /* whole px scrolled by the last tick        */
    uint16_t scroll_spd;       /* base speed, 8.8 px per tick               */
    uint16_t speed;            /* speed this tick, after surge and slip     */
    uint16_t ticks;

    int16_t y;                 /* feet, 8.8                                 */
    int16_t vy;                /* 8.8 px per tick, negative is up           */
    uint8_t grounded;
    uint8_t bouncing;          /* shield bounce: no release trim or thrust  */
    uint8_t leaped;            /* airborne by choice, not by walking off    */
    uint8_t slamming;
    uint8_t thrusting;
    uint8_t coyote;
    uint8_t jump_buffer;

    uint8_t fuel;              /* thrust_fuel                               */
    uint8_t fuel_max;
    uint8_t recharge;          /* fuel per grounded tick                    */

    uint8_t daemon_slots;      /* 1..3                                      */
    uint16_t daemon_cool[BJ_DMN_COUNT];
    uint8_t slip_ticks;
    uint8_t dash_ticks;
    uint8_t invuln_ticks;

    uint8_t shield;
    uint8_t cooldown;          /* attack program                            */
    uint8_t cooldown_max;
    uint8_t eff_cpu;

    uint8_t prev_input;
    uint16_t events;           /* BJ_EV_* raised by the last update         */
} BitJumperState;

extern BitJumperState bj;          /* read-only outside the core            */
extern BitJumperResult bj_result;
extern BitJumperTuning bj_tuning;

void bit_jumper_reset_tuning(void);
void bit_jumper_init(const BitJumperConfig *cfg);
void bit_jumper_update(uint8_t input);

/* Put a firewall of 1 or 2 blocks on a high cell. Returns 1 if it was placed.
 * This is the raw primitive; the Sys-Op applies its own fairness rules. */
uint8_t bit_jumper_erect_firewall(uint8_t cell, uint8_t blocks);

/* 0, 1 or 2 blocks. */
uint8_t bit_jumper_wall_height(uint8_t cell);

/* Have the Sys-Op cast BJ_SYS_* as soon as a fair target is in range. Works
 * at any security level; used by the debug HUD and the tests. */
void bit_jumper_queue_countermeasure(uint8_t kind);

/* Jump impulse for the current config, as a positive 8.8 number. */
int16_t bit_jumper_jump_impulse(void);

#endif
