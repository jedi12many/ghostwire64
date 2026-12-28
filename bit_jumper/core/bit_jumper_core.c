/* BIT JUMPER core. See bit_jumper_core.h for the portability rules. */
#include "bit_jumper_core.h"

#include <string.h>

#define Y_HIGH_FP    ((int16_t)(BJ_Y_HIGH * 256))
#define Y_LOW_FP     ((int16_t)(BJ_Y_LOW * 256))
#define Y_CEIL_FP    ((int16_t)(BJ_SPRITE_H * 256))  /* sprite top = pane top */
#define STEP_UP_FP   ((int16_t)(4 * 256))  /* ledge forgiveness, jumps only */
#define MAX_FALL_FP  1536                  /* keeps y inside int16          */
#define BOUNCE_RISE  ((uint16_t)(62 * 256))
#define CUT_VEL_FP   256                   /* speed left after early release */
#define COYOTE_TICKS 4
#define BUFFER_TICKS 5
#define RUNWAY_CELLS 10
#define TAIL_CELLS   8
#define MIN_GRAVITY  8
#define PATIENCE     100     /* ticks the Sys-Op waits before picking again */
/* A target cell must start inside the pane, so the player sees it. */
#define STRIKE_FAR_X (BJ_PANE_W - BJ_CELL_W)
/* Firewalls go up this far past the pane, and scroll in like the track. */
#define WALL_REACH   32

BitJumperState bj;
BitJumperResult bj_result;
BitJumperTuning bj_tuning = { 46, 0, 96, 384 };

/* 10 * sin(2 pi i / 32) */
static const int8_t ice_wave[32] = {
    0, 2, 4, 6, 7, 8, 9, 10, 10, 10, 9, 8, 7, 6, 4, 2,
    0, -2, -4, -6, -7, -8, -9, -10, -10, -10, -9, -8, -7, -6, -4, -2
};

static const int16_t jump_by_tier[5] = { 720, 755, 790, 825, 860 };
static const uint8_t cooldown_by_tier[5] = { 22, 18, 14, 11, 8 };
static const int8_t condition_mods[3] = {
    0, BJ_WORN_ROLL_MOD, BJ_JUNK_ROLL_MOD
};
static const uint8_t autorun_trace[3] = { 8, 5, 2 };
static const uint8_t mark_bonus[BJ_MARKS + 1] = { 0, 1, 2, 3, 5 };

void bit_jumper_reset_tuning(void)
{
    bj_tuning.gravity = 46;
    bj_tuning.jump_adjust = 0;
    bj_tuning.thrust_accel = 96;
    bj_tuning.thrust_climb = 384;
}

/* 16-bit Galois LFSR, stepped once per bit. */
static uint8_t rand8(void)
{
    uint8_t i;
    uint8_t out = 0;

    for (i = 0; i < 8; ++i) {
        uint8_t bit = (uint8_t)(bj.lfsr & 1u);
        bj.lfsr >>= 1;
        if (bit) {
            bj.lfsr ^= 0xB400u;
        }
        out = (uint8_t)((out << 1) | bit);
    }
    return out;
}

static uint8_t clamp_u8(uint8_t v, uint8_t lo, uint8_t hi)
{
    if (v < lo) {
        return lo;
    }
    return v > hi ? hi : v;
}

/* --- dice ----------------------------------------------------------------- */

/* A 16-bit LCG. Only the high byte is used: the low bits cycle too fast. */
static uint8_t dice_byte(void)
{
    bj.dice = (uint16_t)((uint16_t)(bj.dice * 25173u) + 13849u);
    return (uint8_t)(bj.dice >> 8);
}

/* Scramble the seed so that neighbouring seeds do not roll alike. */
static void seed_dice(uint16_t seed)
{
    uint16_t x = (uint16_t)(seed ^ 0x6C07u);

    x ^= (uint16_t)(x >> 8);
    x = (uint16_t)(x * 0x88B5u);
    x ^= (uint16_t)(x >> 7);
    x = (uint16_t)(x * 0xDB2Du);
    x ^= (uint16_t)(x >> 9);
    bj.dice = x;
}

static uint8_t roll_d20(void)
{
    uint8_t r;

    do {
        r = dice_byte();
    } while (r >= 240);           /* 240 = 12 x 20, so no face is favoured */
    return (uint8_t)(r % 20u + 1u);
}

static uint8_t junk_glitch(void)
{
    return (uint8_t)(bj.cfg.deck_condition == BJ_COND_JUNK &&
                     dice_byte() < BJ_GLITCH_ODDS);
}

/* --- track ---------------------------------------------------------------- */

static void lay_high(uint16_t *at, uint8_t n, uint8_t pulse)
{
    uint8_t cell = (uint8_t)(BJ_CELL_HIGH |
                             ((pulse & 31u) << BJ_CELL_PULSE_SHIFT));

    while (n--) {
        bj.segments[(uint8_t)*at] = cell;
        ++*at;
    }
}

/* Plateaus separated by pits of one or two cells. */
static void build_track(void)
{
    uint16_t i;
    uint16_t len;
    uint16_t end;
    uint8_t sec = bj.cfg.sec_level;
    uint8_t pulse = 0;
    uint8_t gap;
    uint8_t plateau;

    for (i = 0; i < BJ_MAX_CELLS; ++i) {
        bj.segments[(uint8_t)i] = 0;
    }
    for (i = 0; i < BJ_MAX_CELLS / 8; ++i) {
        bj.tall[(uint8_t)i] = 0;
    }

    len = (uint16_t)(96u + (uint16_t)(sec - 1u) * 16u);
    end = (uint16_t)(len - TAIL_CELLS);
    bj.cell_count = (uint8_t)len;
    bj.goal_cell = (uint8_t)(len - 3u);

    i = 0;
    lay_high(&i, RUNWAY_CELLS, pulse);
    for (;;) {
        gap = rand8() < (uint8_t)(sec * 14u) ? 2 : 1;
        plateau = (uint8_t)((sec >= 6 ? 2 : 3) + (rand8() & 3u));
        if (bj.cfg.skill_flags & BJ_SKILL_CARRIER_STAB) {
            ++plateau;
        }
        if ((uint16_t)(i + gap + plateau) > end) {
            break;
        }
        i = (uint16_t)(i + gap);
        lay_high(&i, plateau, ++pulse);
    }
    /* Whatever is left becomes the run-in to the .BIN, after one last pit. */
    ++i;
    lay_high(&i, (uint8_t)(len - i), ++pulse);
    bj.segments[bj.goal_cell] |= BJ_CELL_BIN;
}

static uint8_t is_high(uint8_t cell)
{
    return (uint8_t)(bj.segments[cell] & BJ_CELL_HIGH);
}

uint8_t bit_jumper_wall_height(uint8_t cell)
{
    if (!(bj.segments[cell] & BJ_CELL_WALL)) {
        return 0;
    }
    return (bj.tall[cell >> 3] & (uint8_t)(1u << (cell & 7u))) ? 2 : 1;
}

uint8_t bit_jumper_erect_firewall(uint8_t cell, uint8_t blocks)
{
    if (cell >= bj.goal_cell ||
        (bj.segments[cell] & (BJ_CELL_HIGH | BJ_CELL_WALL)) != BJ_CELL_HIGH) {
        return 0;
    }
    bj.segments[cell] |= BJ_CELL_WALL;
    if (blocks > 1) {
        bj.tall[cell >> 3] |= (uint8_t)(1u << (cell & 7u));
    }
    return 1;
}

/* Remove a whole firewall. */
static void shatter(uint8_t cell)
{
    bj.segments[cell] &= (uint8_t)~BJ_CELL_WALL;
    bj.tall[cell >> 3] &= (uint8_t)~(1u << (cell & 7u));
}

/* One hit takes one block off. */
static void chip(uint8_t cell)
{
    if (bit_jumper_wall_height(cell) == 2) {
        bj.tall[cell >> 3] &= (uint8_t)~(1u << (cell & 7u));
    } else {
        shatter(cell);
    }
}

/* --- setup ---------------------------------------------------------------- */

int16_t bit_jumper_jump_impulse(void)
{
    return (int16_t)(jump_by_tier[bj.cfg.deck_tier - 1] +
                     (int16_t)bj.cfg.runner_ref * 16 +
                     bj_tuning.jump_adjust);
}

/* By BJ_PACE_*, in fiftieths: the scroll speed, and how long the Sys-Op takes
 * between moves. */
static const uint8_t pace_speed[BJ_PACE_COUNT] = { 50, 44, 55, 60 };
static const uint8_t pace_sysop[BJ_PACE_COUNT] = { 50, 65, 42, 35 };

/* The campaign calls this with the minigame swapped out, so on the C64 it
 * stays in memory. */
#ifdef GW_OVERLAYS
#pragma code-name(push, "CODE")
#endif
void bit_jumper_default_config(BitJumperConfig *cfg)
{
    cfg->context = BJ_CTX_PRE_SCOUT;
    cfg->sec_level = 1;
    cfg->deck_tier = 1;
    cfg->deck_cpu = 0;
    cfg->deck_condition = BJ_COND_MINT;
    cfg->runner_ref = 1;
    cfg->skill_flags = 0;
    cfg->heat_pct = 0;
    cfg->attack_program = BJ_ATK_PULSE;
    cfg->prog_tier = 1;
    cfg->node_dc = 0;
    cfg->van_scout_mod = 0;
    cfg->has_no_entanglements = 0;
    cfg->safe_trace_installed = 1;
    cfg->autorun_tier = 1;
    cfg->daemon_slots[BJ_DMN_SLAM] = 1;
    cfg->daemon_slots[BJ_DMN_SLIP] = 1;
    cfg->daemon_slots[BJ_DMN_DASH] = 1;
    cfg->sid_track_id = BJ_SID_NEON_DRIFT;
    cfg->contract_pay = 1200;      /* a SEC 1 contract */
    cfg->prng_seed = 0xACE1u;
    cfg->dash = 0;
    cfg->pace = BJ_PACE_NORMAL;
}
#ifdef GW_OVERLAYS
#pragma code-name(pop)
#endif

void bit_jumper_init(const BitJumperConfig *cfg)
{
    uint8_t i;
    uint8_t tier;
    uint8_t room;

    memset(&bj, 0, sizeof bj);     /* the C64 shell lends this memory out */
    bj.cfg.context = cfg->context ? BJ_CTX_LIVE_HACK : BJ_CTX_PRE_SCOUT;
    bj.cfg.sec_level = clamp_u8(cfg->sec_level, 1, 10);
    bj.cfg.deck_tier = clamp_u8(cfg->deck_tier, 1, 5);
    bj.cfg.deck_cpu = clamp_u8(cfg->deck_cpu, 0, 4);
    bj.cfg.deck_condition = clamp_u8(cfg->deck_condition, 0, 2);
    bj.cfg.runner_ref = clamp_u8(cfg->runner_ref, 1, 6);
    bj.cfg.skill_flags = cfg->skill_flags;
    bj.cfg.heat_pct = clamp_u8(cfg->heat_pct, 0, 100);
    bj.cfg.attack_program = clamp_u8(cfg->attack_program, 0, BJ_ATK_COUNT - 1);
    bj.cfg.prog_tier = clamp_u8(cfg->prog_tier, 0, 5);
    bj.cfg.node_dc = cfg->node_dc
        ? clamp_u8(cfg->node_dc, 1, 40) : (uint8_t)(10 + bj.cfg.sec_level);
    bj.cfg.van_scout_mod = cfg->van_scout_mod < -10 ? -10
        : cfg->van_scout_mod > 10 ? 10 : cfg->van_scout_mod;
    bj.cfg.has_no_entanglements = cfg->has_no_entanglements != 0;
    bj.cfg.safe_trace_installed = cfg->safe_trace_installed != 0;
    bj.cfg.autorun_tier = clamp_u8(cfg->autorun_tier, 0, 3);
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        bj.cfg.daemon_slots[i] = cfg->daemon_slots[i] != 0;
    }
    bj.cfg.sid_track_id = clamp_u8(cfg->sid_track_id, 0, BJ_SID_COUNT - 1);
    bj.cfg.contract_pay = cfg->contract_pay;
    bj.cfg.prng_seed = cfg->prng_seed;
    bj.cfg.dash = cfg->dash != 0;
    bj.cfg.pace = clamp_u8(cfg->pace, 0, BJ_PACE_COUNT - 1);
    tier = bj.cfg.deck_tier;
    seed_dice(cfg->prng_seed);
    bj.glitch_ticks = 0;
    bj.glitch_daemon = 0;

    bj.lfsr = cfg->prng_seed ? cfg->prng_seed : 0xACE1u;
    build_track();

    bj.scroll_spd = (uint16_t)(384u + (uint16_t)bj.cfg.sec_level * 24u -
                               (uint16_t)bj.cfg.deck_cpu * 12u);
    bj.scroll_spd = (uint16_t)(bj.scroll_spd * pace_speed[bj.cfg.pace] / 50u);
    if (bj.cfg.skill_flags & BJ_SKILL_LATENCY) {
        bj.scroll_spd = (uint16_t)(bj.scroll_spd * 9u / 10u);
    }
    if (bj.cfg.context == BJ_CTX_LIVE_HACK) {
        bj.scroll_spd = (uint16_t)(bj.scroll_spd + (bj.cfg.heat_pct >> 1));
    }
    bj.speed = bj.scroll_spd;

    /* 240 ticks at SEC 3 down to 100 at SEC 10. */
    bj.sys_period = bj.cfg.sec_level >= BJ_SYS_MIN_LEVEL
        ? (uint16_t)(240u - (bj.cfg.sec_level - BJ_SYS_MIN_LEVEL) * 20u) : 0;
    bj.sys_period =
        (uint16_t)(bj.sys_period * pace_sysop[bj.cfg.pace] / 50u);
    bj.sys_timer = bj.sys_period;
    bj.sys_pending = BJ_SYS_NONE;
    bj.sys_wait = 0;
    bj.sys_action = BJ_SYS_NONE;
    bj.sys_cell = 0;
    bj.sys_span = 0;
    bj.warn_ticks = 0;
    bj.invert_cell = 0;
    bj.surge_ticks = 0;
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        bj.ice[i].active = 0;
    }
    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        bj.bolts[i].active = 0;
    }

    /* T1 = 60 up to T5 = 140, plus 8 per point of REF. */
    bj.fuel_max = (uint8_t)(40u + tier * 20u + bj.cfg.runner_ref * 8u);
    if (bj.cfg.skill_flags & BJ_SKILL_RIG_JOCKEY) {
        bj.fuel_max = (uint8_t)(bj.fuel_max + 40u);
    }
    bj.fuel = bj.fuel_max;
    bj.recharge = tier >= 3 ? 2 : 1;

    /* T1 runs one daemon, T2-3 two, T4-5 all three. */
    room = tier >= 4 ? 3 : tier >= 2 ? 2 : 1;
    bj.daemon_mask = 0;
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        bj.daemon_cool[i] = 0;
        if (bj.cfg.daemon_slots[i] && room) {
            bj.daemon_mask |= (uint8_t)(1u << i);
            --room;
        }
    }
    bj.slip_ticks = 0;
    bj.dash_ticks = 0;
    bj.invuln_ticks = 0;

    bj.shield = tier >= 3;
    bj.cooldown_max =
        (uint8_t)(cooldown_by_tier[tier - 1] - bj.cfg.runner_ref);
    if (bj.cooldown_max < 2) {
        bj.cooldown_max = 2;
    }
    bj.cooldown = 0;

    bj.scroll_px = 0;
    bj.scroll_sub = 0;
    bj.step = 0;
    bj.ticks = 0;
    bj.y = Y_HIGH_FP;
    bj.vy = 0;
    bj.grounded = 1;
    bj.bouncing = 0;
    bj.leaped = 0;
    bj.slamming = 0;
    bj.thrusting = 0;
    bj.coyote = 0;
    bj.jump_buffer = 0;
    bj.events = 0;
    /* A button already held when the run starts is not a fresh press. */
    bj.prev_input = 0xFF;

    bj_result.completed = 0;
    bj_result.reached_bin = 0;
    bj_result.pulses_crossed = 0;
    bj_result.total_pulses = 0;
    bj_result.ice_kills = 0;
    bj_result.wave_skill_bonus = 0;
    bj_result.fail_reason = BJ_FAIL_NONE;
    bj_result.used_autorun = 0;
    bj_result.raw_d20 = 0;
    bj_result.cpu_bonus = 0;
    bj_result.prog_tier = 0;
    bj_result.condition_roll_mod = 0;
    bj_result.van_scout_mod = 0;
    bj_result.total_roll = 0;
    bj_result.target_dc = 0;
    bj_result.outcome_tier = BJ_OUT_FAIL;
    bj_result.ram_discount_pct = 0;
    bj_result.blind_entry = 0;
    bj_result.trace_delta = 0;
    bj_result.entanglement_used = 0;
    bj_result.junk_glitched = 0;
    bj_result.bonus_nuyen = 0;
    bj_result.reach = 0;

    bj.next_cell = (uint8_t)(BJ_FOOT_MID / BJ_CELL_W);
    for (i = bj.next_cell; i <= bj.goal_cell; ++i) {
        if (is_high(i)) {
            ++bj_result.total_pulses;
        }
    }
}

uint8_t bit_jumper_mark_bonus(uint8_t mark)
{
    return mark_bonus[mark > BJ_MARKS ? BJ_MARKS : mark];
}

int8_t bit_jumper_head_start(void)
{
    /* What would have gone on a die is 5% a point. */
    int16_t head = (int16_t)(5 * (bj.cfg.deck_cpu + bj.cfg.prog_tier +
                                  condition_mods[bj.cfg.deck_condition] +
                                  bj.cfg.van_scout_mod));

    return (int8_t)(head > BJ_HEAD_MAX ? BJ_HEAD_MAX : head);
}

uint8_t bit_jumper_reach(void)
{
    int16_t pct = 0;

    if (bj_result.used_autorun) {
        /* It runs to its version's mark, and never to the end. */
        return (uint8_t)(bj.cfg.autorun_tier * BJ_MARK_PCT);
    }
    if (bj_result.reached_bin) {
        return 100;
    }
    if (bj_result.total_pulses) {
        /* At most 240 cells, so this stays inside 16 bits. */
        pct = (int16_t)(bj_result.pulses_crossed * 100u /
                        bj_result.total_pulses);
    }
    pct = (int16_t)(pct + bit_jumper_head_start());
    return (uint8_t)(pct < 0 ? 0 : pct > 99 ? 99 : pct);
}

/* The end of a dash. Nothing is rolled: what was passed is kept. */
static void bank(uint8_t trace)
{
    bj_result.reach = bit_jumper_reach();
    bj_result.wave_skill_bonus =
        (int8_t)mark_bonus[bj_result.reach / BJ_MARK_PCT];
    bj_result.ram_discount_pct =
        bj_result.reach >= 2 * BJ_MARK_PCT ? BJ_RAM_DISCOUNT : 0;
    bj_result.outcome_tier = BJ_OUT_SUCCESS;
    if (junk_glitch()) {
        bj_result.junk_glitched = 1;
        trace = (uint8_t)(trace + BJ_TRACE_GLITCH);
    }
    bj_result.trace_delta = trace;
    bj_result.completed = 1;
    bj.events |= BJ_EV_DONE;
}

/* The 1d20 check. trace is what the run itself has already earned. */
static void resolve(uint8_t trace)
{
    uint8_t raw;
    uint8_t won;

    if (bj.cfg.dash) {
        bank(trace);
        return;
    }
    raw = roll_d20();

    bj_result.raw_d20 = raw;
    bj_result.cpu_bonus = bj.cfg.deck_cpu;
    bj_result.prog_tier = bj.cfg.prog_tier;
    bj_result.condition_roll_mod = condition_mods[bj.cfg.deck_condition];
    bj_result.van_scout_mod = bj.cfg.van_scout_mod;
    bj_result.total_roll = (int16_t)(raw + bj_result.cpu_bonus +
                               bj_result.prog_tier +
                               bj_result.wave_skill_bonus +
                               bj_result.condition_roll_mod +
                               bj_result.van_scout_mod);
    bj_result.target_dc = (uint8_t)(bj.cfg.node_dc +
                             (bj.cfg.context == BJ_CTX_LIVE_HACK ? 1 : 0));

    if (raw == 20) {
        bj_result.outcome_tier = BJ_OUT_CRIT_ROOT;
    } else if (raw == 1 && !bj.cfg.has_no_entanglements) {
        bj_result.outcome_tier = BJ_OUT_FEEDBACK;
    } else {
        if (raw == 1) {
            /* Intercepted: the roll stands on its total like any other. */
            bj_result.entanglement_used = 1;
            bj.cfg.has_no_entanglements = 0;
        }
        bj_result.outcome_tier = bj_result.total_roll >= (int16_t)bj_result.target_dc
                                ? BJ_OUT_SUCCESS : BJ_OUT_FAIL;
    }

    won = bj_result.outcome_tier == BJ_OUT_SUCCESS ||
          bj_result.outcome_tier == BJ_OUT_CRIT_ROOT;
    bj_result.ram_discount_pct = won ? BJ_RAM_DISCOUNT : 0;
    bj_result.blind_entry = !won;
    if (bj_result.outcome_tier == BJ_OUT_CRIT_ROOT) {
        bj_result.bonus_nuyen = (uint16_t)(bj.cfg.contract_pay / 4u);
    }
    if (bj_result.outcome_tier == BJ_OUT_FEEDBACK) {
        trace = (uint8_t)(trace + BJ_TRACE_FEEDBACK);
    }

    if (junk_glitch()) {
        bj_result.junk_glitched = 1;
        trace = (uint8_t)(trace + BJ_TRACE_GLITCH);
    }
    bj_result.trace_delta = trace;
    bj_result.completed = 1;
    bj.events |= BJ_EV_DONE;
}

static void finish(uint8_t fail_reason, uint8_t reached)
{
    uint16_t crossed = bj_result.pulses_crossed;
    uint16_t total = bj_result.total_pulses;
    int8_t bonus;
    uint8_t trace = 0;

    if (reached) {
        bonus = 5;
    } else if (crossed * 4u >= total * 3u) {
        bonus = 4;
    } else if (crossed * 2u >= total) {
        bonus = 2;
    } else if (crossed * 4u >= total) {
        bonus = 0;
    } else {
        bonus = -3;
    }
    if (bj_result.ice_kills >= 2 && bonus < 5) {
        ++bonus;
    }
    if (bj.cfg.safe_trace_installed && bonus < BJ_SAFE_FLOOR) {
        bonus = BJ_SAFE_FLOOR;
    }

    bj_result.reached_bin = reached;
    bj_result.fail_reason = fail_reason;
    bj_result.wave_skill_bonus = bonus;

    /* A wipeout spikes the trace. Jacking out in time does not. */
    if (fail_reason == BJ_FAIL_DROPPED_0V || fail_reason == BJ_FAIL_HIT_WALL ||
        fail_reason == BJ_FAIL_HIT_ICE) {
        trace = bj.cfg.safe_trace_installed ? BJ_TRACE_SAFE
                                            : BJ_TRACE_WIPEOUT;
    }
    resolve(trace);
}

uint8_t bit_jumper_autorun(void)
{
    if (bj_result.completed || bj.ticks || !bj.cfg.autorun_tier) {
        return 0;
    }
    bj.events = 0;
    bj_result.used_autorun = 1;
    bj_result.wave_skill_bonus = (int8_t)bj.cfg.autorun_tier;
    resolve(autorun_trace[bj.cfg.autorun_tier - 1]);
    return 1;
}

/* --- the Sys-Op ----------------------------------------------------------- */

void bit_jumper_queue_countermeasure(uint8_t kind)
{
    bj.sys_pending = kind;
    bj.sys_wait = 0;
}

/* Are cells from..to all plateau, with no firewall on them? */
static uint8_t open_ground(uint8_t from, uint8_t to)
{
    uint8_t i;

    for (i = from; i <= to; ++i) {
        if ((bj.segments[i] & (BJ_CELL_HIGH | BJ_CELL_WALL)) !=
            BJ_CELL_HIGH) {
            return 0;
        }
    }
    return 1;
}

static uint8_t no_walls(uint8_t from, uint8_t to)
{
    uint8_t i;

    for (i = from; i <= to; ++i) {
        if (bj.segments[i] & BJ_CELL_WALL) {
            return 0;
        }
    }
    return 1;
}

/* Leave alone any cells that an announced inversion is about to flip. */
static uint8_t claimed(uint8_t cell)
{
    return bj.warn_ticks && (uint8_t)(cell + 4) >= bj.invert_cell &&
           cell <= (uint8_t)(bj.invert_cell + BJ_INVERT_CELLS + 3);
}

/* Widen or open a pit by collapsing n cells from c. The result must be a
 * moat (2..4 cells) with ground to take off from and to land on. */
static uint8_t carve(uint8_t c, uint8_t n)
{
    uint8_t first = c;
    uint8_t after = (uint8_t)(c + n);
    uint8_t width;
    uint8_t i;

    if (!open_ground(c, (uint8_t)(after - 1))) {
        return 0;
    }
    while (!is_high((uint8_t)(first - 1)) && first > RUNWAY_CELLS) {
        --first;
    }
    while (!is_high(after) && after < bj.goal_cell) {
        ++after;
    }
    width = (uint8_t)(after - first);
    if (width < 2 || width > BJ_MOAT_MAX ||
        !open_ground((uint8_t)(first - 3), (uint8_t)(first - 1)) ||
        !open_ground(after, (uint8_t)(after + 2))) {
        return 0;
    }
    for (i = 0; i < n; ++i) {
        bj.segments[(uint8_t)(c + i)] &= (uint8_t)~BJ_CELL_HIGH;
        --bj_result.total_pulses;   /* that pulse no longer exists */
    }
    bj.sys_cell = c;
    bj.sys_span = n;
    return 1;
}

/* Would flipping 6 cells from c still leave a track that can be crossed? */
static uint8_t fair_invert(uint8_t c)
{
    uint8_t i;
    uint8_t high;
    uint8_t run = 0;

    if (!no_walls((uint8_t)(c - 2),
                  (uint8_t)(c + BJ_INVERT_CELLS + 2))) {
        return 0;
    }
    for (i = (uint8_t)(c - BJ_MOAT_MAX);
         i < (uint8_t)(c + BJ_INVERT_CELLS + BJ_MOAT_MAX); ++i) {
        high = is_high(i);
        if (i >= c && i < (uint8_t)(c + BJ_INVERT_CELLS)) {
            high = !high;
        }
        run = high ? 0 : (uint8_t)(run + 1);
        if (run > BJ_MOAT_MAX) {
            return 0;
        }
    }
    return 1;
}

static uint8_t dispatch_ice(void)
{
    uint8_t i;
    BitJumperIce *e;

    for (i = 0; i < BJ_MAX_ICE; ++i) {
        e = &bj.ice[i];
        if (!e->active) {
            e->active = 1;
            e->hp = bj.cfg.sec_level >= 8 ? 2 : 1;
            e->x = (uint8_t)(BJ_ANCHOR_X + BJ_SYS_NEAR - BJ_ICE_W / 2 +
                             (rand8() % (BJ_SYS_FAR - BJ_SYS_NEAR + 1)));
            e->base = (rand8() & 1u) ? BJ_ICE_HIGH_Y : BJ_ICE_LOW_Y;
            e->phase = (uint8_t)(rand8() & 31u);
            e->y = (uint8_t)(e->base + ice_wave[e->phase]);
            return 1;
        }
    }
    return 0;
}

/* Cast a countermeasure if there is a fair target in range. */
static uint8_t strike(uint8_t kind)
{
    uint16_t cell;
    uint16_t last;
    uint8_t near_x = BJ_ANCHOR_X + BJ_SYS_NEAR;
    uint8_t far_x = STRIKE_FAR_X;
    uint8_t c;
    uint8_t n;

    if (kind == BJ_SYS_ICE) {
        return dispatch_ice();
    }
    if (kind == BJ_SYS_SURGE) {
        if (bj.surge_ticks) {
            return 0;
        }
        bj.surge_ticks = BJ_SURGE_TICKS;
        return 1;
    }
    if (kind == BJ_SYS_INVERT && bj.warn_ticks) {
        return 0;
    }

    if (kind == BJ_SYS_WALL) {
        near_x = BJ_PANE_W;
        far_x = BJ_PANE_W + WALL_REACH;
    }
    cell = (uint16_t)((bj.scroll_px + near_x + BJ_CELL_W - 1) >> 4);
    last = (uint16_t)((bj.scroll_px + far_x) >> 4);
    for (; cell <= last; ++cell) {
        /* Leave the run-in to the .BIN alone. */
        if (cell + BJ_INVERT_CELLS >= bj.goal_cell) {
            break;
        }
        c = (uint8_t)cell;
        if (claimed(c)) {
            continue;
        }
        if (kind == BJ_SYS_MOAT) {
            n = (rand8() & 1u) ? 2 : 1;
            if (carve(c, n) || carve(c, (uint8_t)(3 - n))) {
                return 1;
            }
        } else if (kind == BJ_SYS_WALL) {
            n = bj.cfg.sec_level >= 7 && (rand8() & 1u) ? 2 : 1;
            /* Room to jump from and land on, clear of the last wall. */
            if (open_ground((uint8_t)(c - 2), (uint8_t)(c + 1)) &&
                no_walls((uint8_t)(c - 4), (uint8_t)(c + 4))) {
                bit_jumper_erect_firewall(c, n);
                bj.sys_cell = c;
                bj.sys_span = 1;
                return 1;
            }
        } else if (fair_invert(c)) {
            bj.warn_ticks = BJ_WARN_TICKS;
            bj.invert_cell = c;
            bj.sys_cell = c;
            bj.sys_span = BJ_INVERT_CELLS;
            return 1;
        }
    }
    return 0;
}

static void land_inversion(void)
{
    uint8_t i;
    uint8_t c;

    for (i = 0; i < BJ_INVERT_CELLS; ++i) {
        c = (uint8_t)(bj.invert_cell + i);
        /* Cells already behind the runner keep their score. */
        if (c < bj.next_cell) {
            continue;
        }
        if (is_high(c)) {
            --bj_result.total_pulses;
        } else {
            ++bj_result.total_pulses;
        }
        bj.segments[c] ^= BJ_CELL_HIGH;
    }
    bj.events |= BJ_EV_INVERTED;
}

static void update_sysop(void)
{
    uint8_t kinds;

    if (bj.warn_ticks && !--bj.warn_ticks) {
        land_inversion();
    }

    if (!bj.sys_pending) {
        if (!bj.sys_period || --bj.sys_timer) {
            return;
        }
        /* The higher the level, the more programs they have loaded. */
        kinds = bj.cfg.sec_level >= 7 ? 5
                : bj.cfg.sec_level >= 5 ? 4
                : bj.cfg.sec_level >= 4 ? 3 : 2;
        bj.sys_pending = (uint8_t)(1u + rand8() % kinds);
        bj.sys_wait = 0;
    }

    if (strike(bj.sys_pending)) {
        bj.sys_action = bj.sys_pending;
        bj.sys_pending = BJ_SYS_NONE;
        bj.sys_timer = bj.sys_period;
        bj.events |= BJ_EV_SYSOP;
    } else if (++bj.sys_wait >= PATIENCE) {
        /* No fair target in all that time: think again. */
        bj.sys_pending = BJ_SYS_NONE;
        bj.sys_timer = 1;
    }
}

/* --- daemons -------------------------------------------------------------- */

/* Break every firewall from the body out to BJ_SLAM_REACH ahead of it. */
static void shockwave(void)
{
    uint16_t cell = (uint16_t)((bj.scroll_px + BJ_BODY_X0) >> 4);
    uint16_t limit = (uint16_t)(bj.scroll_px + BJ_BODY_X1 + BJ_SLAM_REACH);
    uint8_t c;

    for (; cell < bj.cell_count &&
           (uint16_t)((cell << 4) + BJ_WALL_DX) < limit; ++cell) {
        c = (uint8_t)cell;
        if (bj.segments[c] & BJ_CELL_WALL) {
            shatter(c);
            bj.events |= BJ_EV_WALL_DOWN;
        }
    }
    bj.events |= BJ_EV_SHOCKWAVE;
}

static uint8_t daemon_ready(uint8_t which, uint8_t pressed, uint8_t button)
{
    if (!(pressed & button) || !(bj.daemon_mask & (1u << which)) ||
        bj.daemon_cool[which]) {
        return 0;
    }
    if (junk_glitch()) {          /* jammed: try again shortly */
        bj.daemon_cool[which] = BJ_GLITCH_TICKS;
        bj.glitch_ticks = BJ_GLITCH_TICKS;
        bj.glitch_daemon = which;
        bj.events |= BJ_EV_GLITCH;
        return 0;
    }
    return 1;
}

static void update_daemons(uint8_t pressed)
{
    uint8_t i;

    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        if (bj.daemon_cool[i]) {
            --bj.daemon_cool[i];
        }
    }
    if (bj.slip_ticks) {
        --bj.slip_ticks;
    }
    if (bj.surge_ticks) {
        --bj.surge_ticks;
    }
    if (bj.invuln_ticks) {
        --bj.invuln_ticks;
    }
    if (bj.glitch_ticks) {
        --bj.glitch_ticks;
    }

    if (daemon_ready(BJ_DMN_SLAM, pressed, BJ_IN_DOWN)) {
        bj.daemon_cool[BJ_DMN_SLAM] = BJ_SLAM_COOLDOWN;
        bj.events |= BJ_EV_SLAM;
        if (bj.grounded) {
            shockwave();
        } else {
            bj.slamming = 1;
            bj.bouncing = 0;
            bj.vy = MAX_FALL_FP;
        }
    }
    if (daemon_ready(BJ_DMN_SLIP, pressed, BJ_IN_LEFT)) {
        bj.daemon_cool[BJ_DMN_SLIP] = BJ_SLIP_COOLDOWN;
        bj.slip_ticks = BJ_SLIP_TICKS;
        bj.events |= BJ_EV_SLIP;
    }
    if (daemon_ready(BJ_DMN_DASH, pressed, BJ_IN_RIGHT)) {
        bj.daemon_cool[BJ_DMN_DASH] = BJ_DASH_COOLDOWN;
        bj.dash_ticks = BJ_DASH_TICKS;
        bj.invuln_ticks = BJ_INVULN_TICKS;
        bj.slamming = 0;
        bj.events |= BJ_EV_DASH;
    }
}

static void scroll(void)
{
    uint16_t spd = bj.scroll_spd;
    uint16_t sub;

    if (bj.surge_ticks) {
        spd = (uint16_t)(spd + ((uint16_t)(spd * 29u) >> 6));   /* +45% */
    }
    if (bj.slip_ticks) {
        spd = (uint16_t)(spd - ((uint16_t)(spd * 51u) >> 7));   /* -40% */
    }
    bj.speed = spd;

    sub = (uint16_t)(bj.scroll_sub + (spd & 0xFFu));
    bj.step = (uint8_t)((spd >> 8) + (sub >> 8));
    if (bj.dash_ticks) {
        bj.step = (uint8_t)(bj.step + BJ_DASH_STEP);
    }
    bj.scroll_px = (uint16_t)(bj.scroll_px + bj.step);
    bj.scroll_sub = (uint8_t)sub;
}

/* --- the runner ----------------------------------------------------------- */

static uint8_t cell_is_high(uint16_t world_x)
{
    uint16_t cell = world_x >> 4;

    return (uint8_t)(cell < bj.cell_count && is_high((uint8_t)cell));
}

static uint8_t foot_over_high(void)
{
    return (uint8_t)(cell_is_high((uint16_t)(bj.scroll_px + BJ_FOOT_X0)) ||
                     cell_is_high((uint16_t)(bj.scroll_px + BJ_FOOT_X1 - 1)));
}

/* Velocity that carries the sprite from the trough back over the plateau.
 * Summed tick by tick so it follows the live gravity without multiplying. */
static int16_t bounce_velocity(int16_t gravity)
{
    int16_t v = 0;
    uint16_t rise = 0;

    while (rise < BOUNCE_RISE) {
        v = (int16_t)(v + gravity);
        rise = (uint16_t)(rise + (uint16_t)v);
    }
    return (int16_t)-v;
}

static void land(void)
{
    bj.y = Y_HIGH_FP;
    bj.vy = 0;
    bj.grounded = 1;
    bj.bouncing = 0;
    bj.coyote = 0;
    if (bj.slamming) {
        bj.slamming = 0;
        shockwave();
    }
}

/* Signal lost below the plateau: the shield bounces it back once. */
static void drop(int16_t gravity)
{
    if (bj.shield) {
        bj.shield = 0;
        bj.vy = bounce_velocity(gravity);
        bj.bouncing = 1;
        bj.leaped = 1;
        bj.slamming = 0;
        bj.coyote = 0;
        bj.fuel = bj.fuel_max;
        bj.events |= BJ_EV_SHIELD;
    } else {
        finish(BJ_FAIL_DROPPED_0V, 0);
    }
}

static void steer_jump(uint8_t input, uint8_t pressed)
{
    if (pressed & BJ_IN_UP) {
        bj.jump_buffer = BUFFER_TICKS;
        bj.slamming = 0;          /* a fresh press pulls out of a slam */
    }
    if (bj.jump_buffer && (bj.grounded || bj.coyote)) {
        bj.vy = (int16_t)-bit_jumper_jump_impulse();
        bj.grounded = 0;
        bj.leaped = 1;
        bj.coyote = 0;
        bj.jump_buffer = 0;
        bj.events |= BJ_EV_JUMP;
    }
    if (bj.jump_buffer) {
        --bj.jump_buffer;
    }

    /* Variable height: letting go early trims the climb. */
    if (!(input & BJ_IN_UP) && !bj.bouncing && bj.vy < -CUT_VEL_FP) {
        bj.vy = -CUT_VEL_FP;
    }
}

static void fall(uint8_t input)
{
    int16_t gravity = bj_tuning.gravity < MIN_GRAVITY
                          ? MIN_GRAVITY : bj_tuning.gravity;
    int16_t prev_y;

    bj.thrusting = 0;
    if (bj.dash_ticks) {          /* a dash flies level */
        --bj.dash_ticks;
        bj.vy = 0;
        if (bj.grounded && !foot_over_high()) {
            bj.grounded = 0;
            bj.leaped = 1;
        }
        return;
    }

    if (bj.grounded) {
        if (foot_over_high()) {
            if (bj.fuel < bj.fuel_max) {
                bj.fuel = (uint8_t)(bj.fuel_max - bj.fuel > bj.recharge
                                        ? bj.fuel + bj.recharge
                                        : bj.fuel_max);
            }
            return;
        }
        bj.grounded = 0;          /* walked off the edge */
        bj.leaped = 0;
        bj.coyote = COYOTE_TICKS;
        bj.vy = 0;
    } else if (bj.coyote) {
        --bj.coyote;
    }

    prev_y = bj.y;
    if (bj.bouncing && bj.vy >= 0) {
        bj.bouncing = 0;
    }
    if ((input & BJ_IN_UP) && bj.fuel && !bj.slamming && !bj.bouncing &&
        bj.vy >= -bj_tuning.thrust_climb) {
        bj.thrusting = 1;
        bj.leaped = 1;
        bj.fuel = (uint8_t)(bj.fuel > BJ_THRUST_DRAIN
                                ? bj.fuel - BJ_THRUST_DRAIN : 0);
        bj.vy = (int16_t)(bj.vy - bj_tuning.thrust_accel);
        if (bj.vy < -bj_tuning.thrust_climb) {
            bj.vy = (int16_t)-bj_tuning.thrust_climb;
        }
    } else {
        bj.vy = (int16_t)(bj.vy + gravity);
        if (bj.vy > MAX_FALL_FP) {
            bj.vy = MAX_FALL_FP;
        }
    }
    bj.y = (int16_t)(bj.y + bj.vy);
    if (bj.y < Y_CEIL_FP) {
        bj.y = Y_CEIL_FP;
        bj.vy = 0;
    }

    if (bj.vy >= 0 && foot_over_high() &&
        bj.y >= Y_HIGH_FP &&
        (prev_y <= Y_HIGH_FP ||
         (bj.leaped && bj.y <= Y_HIGH_FP + STEP_UP_FP))) {
        land();
        return;
    }

    if (bj.y >= Y_LOW_FP) {
        bj.y = Y_LOW_FP;
        drop(gravity);
        return;
    }

    /* Too low to step up and the leading foot has reached a plateau: that is
     * the face of the trace, and there is no flying on underneath it. */
    if (!bj.bouncing && bj.y > Y_HIGH_FP + STEP_UP_FP &&
        cell_is_high((uint16_t)(bj.scroll_px + BJ_FOOT_X1 - 1))) {
        drop(gravity);
    }
}

/* --- attack program and ICE ---------------------------------------------- */

static void update_ice(void)
{
    uint8_t i;
    uint8_t dx = (uint8_t)(bj.step + BJ_ICE_SPD);
    BitJumperIce *e;

    for (i = 0; i < BJ_MAX_ICE; ++i) {
        e = &bj.ice[i];
        if (!e->active) {
            continue;
        }
        if (e->x < dx) {
            e->active = 0;      /* flew off the left edge */
            continue;
        }
        e->x = (uint8_t)(e->x - dx);
        e->phase = (uint8_t)((e->phase + 1u) & 31u);
        e->y = (uint8_t)(e->base + ice_wave[e->phase]);
    }
}

/* Does [x0, x1) overlap a firewall? If so, *cell_out is its cell. */
static uint8_t wall_in_span(uint16_t x0, uint16_t x1, uint8_t *cell_out)
{
    uint16_t cell;
    uint16_t last = (uint16_t)((x1 - 1u) >> 4);
    uint16_t wx;

    for (cell = x0 >> 4; cell <= last && cell < bj.cell_count; ++cell) {
        if (bj.segments[(uint8_t)cell] & BJ_CELL_WALL) {
            wx = (uint16_t)((cell << 4) + BJ_WALL_DX);
            if (x0 < wx + BJ_WALL_W && x1 > wx) {
                *cell_out = (uint8_t)cell;
                return 1;
            }
        }
    }
    return 0;
}

static uint8_t wall_top(uint8_t cell)
{
    return (uint8_t)(bit_jumper_wall_height(cell) == 2
                         ? BJ_Y_HIGH - 2 * BJ_WALL_H : BJ_Y_HIGH - BJ_WALL_H);
}

/* Apply one bolt's damage to whatever it now overlaps. */
static void bolt_hits(BitJumperBolt *b)
{
    uint8_t program = bj.cfg.attack_program;
    uint8_t width = program == BJ_ATK_PIERCE ? BJ_BEAM_W : BJ_BOLT_W;
    /* The shot covers [top, bottom). */
    uint8_t top = b->y;
    uint8_t bottom = (uint8_t)(b->y + 2);
    uint8_t cell;
    uint8_t i;
    uint8_t bit;
    uint16_t x0;
    BitJumperIce *e;

    if (program == BJ_ATK_ARC) {
        top = (uint8_t)(b->y > 9 ? b->y - 9 : 0);
        bottom = (uint8_t)(b->y + 11);
    }

    x0 = (uint16_t)(bj.scroll_px + b->x);
    /* A beam is still inside a wall on the next tick: count it once. */
    if (wall_in_span(x0, (uint16_t)(x0 + width), &cell) &&
        cell != b->wall_hit &&
        bottom > wall_top(cell) && top < BJ_Y_HIGH) {
        b->wall_hit = cell;
        chip(cell);
        bj.events |= BJ_EV_WALL_DOWN;
        if (program != BJ_ATK_PIERCE) {
            b->active = 0;
            return;
        }
    }

    for (i = 0; i < BJ_MAX_ICE; ++i) {
        e = &bj.ice[i];
        bit = (uint8_t)(1u << i);
        if (e->active && !(b->hit_mask & bit) &&
            b->x < e->x + BJ_ICE_W && b->x + width > e->x &&
            top < e->y + BJ_ICE_H / 2 && bottom > e->y - BJ_ICE_H / 2) {
            b->hit_mask |= bit;
            if (--e->hp == 0) {
                e->active = 0;
                ++bj_result.ice_kills;
                bj.events |= BJ_EV_ICE_DOWN;
            }
            if (program != BJ_ATK_PIERCE) {
                b->active = 0;
                return;
            }
        }
    }
}

static void update_blaster(uint8_t pressed)
{
    uint8_t i;
    BitJumperBolt *b;

    if (bj.cooldown) {
        --bj.cooldown;
    }

    if ((pressed & BJ_IN_FIRE) && !bj.cooldown) {
        for (i = 0; i < BJ_MAX_BOLTS; ++i) {
            b = &bj.bolts[i];
            if (!b->active) {
                b->active = 1;
                b->x = BJ_BODY_X1;
                b->y = (uint8_t)((bj.y >> 8) - 10);
                b->hit_mask = 0;
                b->wall_hit = BJ_NO_CELL;
                bj.cooldown = bj.cooldown_max;
                bj.events |= BJ_EV_SHOT;
                break;
            }
        }
    }

    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        b = &bj.bolts[i];
        if (!b->active) {
            continue;
        }
        b->x = (uint8_t)(b->x + BJ_BOLT_SPD);
        bolt_hits(b);
        if (b->x >= BJ_PANE_W) {
            b->active = 0;
        }
    }
}

/* --- collisions and progress --------------------------------------------- */

static void check_walls(void)
{
    uint8_t cell;
    int16_t feet = (int16_t)(bj.y >> 8);

    if (bj.invuln_ticks || feet - BJ_BODY_H >= BJ_Y_HIGH) {
        return;
    }
    if (!wall_in_span((uint16_t)(bj.scroll_px + BJ_BODY_X0),
                      (uint16_t)(bj.scroll_px + BJ_BODY_X1), &cell) ||
        feet <= wall_top(cell)) {
        return;
    }
    if (bj.slamming) {
        shatter(cell);
        bj.events |= BJ_EV_WALL_DOWN;
    } else if (bj.shield) {
        bj.shield = 0;
        shatter(cell);
        bj.events |= BJ_EV_SHIELD;
    } else {
        finish(BJ_FAIL_HIT_WALL, 0);
    }
}

static void check_ice(void)
{
    uint8_t i;
    int16_t feet = (int16_t)(bj.y >> 8);
    BitJumperIce *e;

    if (bj.invuln_ticks) {
        return;
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        e = &bj.ice[i];
        if (!e->active ||
            e->x >= BJ_BODY_X1 || e->x + BJ_ICE_W <= BJ_BODY_X0 ||
            e->y - BJ_ICE_H / 2 >= feet ||
            e->y + BJ_ICE_H / 2 <= feet - BJ_BODY_H) {
            continue;
        }
        if (bj.shield) {
            /* Vaporised by the shield: not counted as a kill. */
            bj.shield = 0;
            e->active = 0;
            bj.events |= BJ_EV_SHIELD;
        } else {
            finish(BJ_FAIL_HIT_ICE, 0);
            return;
        }
    }
}

static void count_progress(void)
{
    uint16_t foot = (uint16_t)(bj.scroll_px + BJ_FOOT_MID);

    /* Cells sliding past while the runner is down in a pit do not count
     * unless they climb back out. */
    if (bj.y > Y_HIGH_FP + STEP_UP_FP) {
        return;
    }

    while (bj.next_cell <= bj.goal_cell &&
           (uint16_t)(((uint16_t)bj.next_cell + 1u) << 4) <= foot) {
        if (is_high(bj.next_cell)) {
            ++bj_result.pulses_crossed;
        }
        ++bj.next_cell;
    }

    if (foot >= (uint16_t)(((uint16_t)bj.goal_cell << 4) + 4u)) {
        bj_result.pulses_crossed = bj_result.total_pulses;
        finish(BJ_FAIL_NONE, 1);
    }
}

void bit_jumper_update(uint8_t input)
{
    uint8_t pressed;

    bj.events = 0;
    if (bj_result.completed) {
        return;
    }
    pressed = (uint8_t)(input & ~bj.prev_input);
    bj.prev_input = input;

    if (pressed & BJ_IN_ABORT) {
        finish(BJ_FAIL_JACKED_OUT, 0);
        return;
    }

    ++bj.ticks;
    update_daemons(pressed);
    scroll();
    steer_jump(input, pressed);
    fall(input);
    if (bj_result.completed) {
        return;
    }
    update_sysop();
    update_ice();
    update_blaster(pressed);
    check_walls();
    if (bj_result.completed) {
        return;
    }
    check_ice();
    if (bj_result.completed) {
        return;
    }
    count_progress();
}
