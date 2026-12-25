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
#define BJ_WALL_H    14
#define BJ_BOLT_W    4
#define BJ_BOLT_SPD  5

/* --- track --------------------------------------------------------------- */
#define BJ_MAX_CELLS  256            /* one 6502 page                       */
#define BJ_CELL_HIGH  0x01
#define BJ_CELL_WALL  0x02
#define BJ_CELL_BIN   0x04
#define BJ_CELL_PULSE_SHIFT 3        /* bits 3-7: rolling plateau index     */

#define BJ_MAX_BOLTS  2

/* --- input bits (held state; the core finds the edges itself) ------------ */
#define BJ_IN_JUMP   0x01
#define BJ_IN_FIRE   0x02
#define BJ_IN_ABORT  0x04

/* --- config values ------------------------------------------------------- */
#define BJ_CTX_PRE_SCOUT  0
#define BJ_CTX_LIVE_HACK  1
#define BJ_COND_MINT      0
#define BJ_COND_WORN      1
#define BJ_COND_JUNK      2
#define BJ_SKILL_CARRIER_STAB  0x01
#define BJ_SKILL_RIG_JOCKEY    0x02

/* --- fail reasons -------------------------------------------------------- */
#define BJ_FAIL_NONE        0
#define BJ_FAIL_DROPPED_0V  1
#define BJ_FAIL_HIT_WALL    2
#define BJ_FAIL_HIT_ICE     3
#define BJ_FAIL_JACKED_OUT  4

/* --- per-tick events, for sound and effects ------------------------------ */
#define BJ_EV_JUMP       0x01
#define BJ_EV_AIR_HOP    0x02
#define BJ_EV_SHOT       0x04
#define BJ_EV_SHIELD     0x08        /* ECC charge spent                    */
#define BJ_EV_WALL_DOWN  0x10        /* firewall shot down                  */
#define BJ_EV_DONE       0x20

typedef struct {
    uint8_t context;        /* BJ_CTX_*                                     */
    uint8_t sec_level;      /* 1..10                                        */
    uint8_t deck_tier;      /* 1..5                                         */
    uint8_t deck_cpu;       /* 0..4                                         */
    uint8_t deck_cond;      /* BJ_COND_*                                    */
    uint8_t runner_ref;     /* 1..6                                         */
    uint8_t skill_flags;    /* BJ_SKILL_*                                   */
    uint8_t heat_pct;       /* 0..100, only matters in a live hack          */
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
    int16_t air_hop;           /* air-hop impulse (positive number)         */
} BitJumperTuning;

typedef struct {
    uint8_t active;
    uint8_t x;                 /* left edge, pane px                        */
    uint8_t y;                 /* pane px                                   */
} BitJumperBolt;

typedef struct {
    uint8_t segments[BJ_MAX_CELLS];
    BitJumperConfig cfg;       /* clamped copy                              */
    BitJumperBolt bolts[BJ_MAX_BOLTS];

    uint8_t cell_count;        /* 96..240                                   */
    uint8_t goal_cell;
    uint8_t next_cell;         /* next cell to count as crossed             */

    uint16_t scroll_px;        /* world x of the pane's left edge           */
    uint8_t scroll_sub;        /* 1/256 px                                  */
    uint16_t scroll_spd;       /* 8.8 px per tick                           */
    uint16_t ticks;

    int16_t y;                 /* feet, 8.8                                 */
    int16_t vy;                /* 8.8 px per tick, negative is up           */
    uint8_t grounded;
    uint8_t bouncing;          /* shield bounce: ignore jump release        */
    uint8_t leaped;            /* airborne by choice, not by walking off    */
    uint8_t coyote;
    uint8_t jump_buffer;
    uint8_t air_hops;
    uint8_t air_hops_max;
    uint8_t shield;
    uint8_t cooldown;
    uint8_t cooldown_max;
    uint8_t eff_cpu;

    uint8_t prev_input;
    uint8_t events;            /* BJ_EV_* raised by the last update         */
} BitJumperState;

extern BitJumperState bj;          /* read-only outside the core            */
extern BitJumperResult bj_result;
extern BitJumperTuning bj_tuning;

void bit_jumper_reset_tuning(void);
void bit_jumper_init(const BitJumperConfig *cfg);
void bit_jumper_update(uint8_t input);

/* Put a firewall on a high cell. Returns 1 if it was placed. The Sys-Op
 * (Milestone B) and the debug HUD both use this. */
uint8_t bit_jumper_erect_firewall(uint8_t cell);

/* Jump impulse for the current config, as a positive 8.8 number. */
int16_t bit_jumper_jump_impulse(void);

#endif
