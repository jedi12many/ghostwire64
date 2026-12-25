/* BIT JUMPER core. See bit_jumper_core.h for the portability rules. */
#include "bit_jumper_core.h"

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

BitJumperState bj;
BitJumperResult bj_result;
BitJumperTuning bj_tuning = { 46, 0, 560 };

static const int16_t jump_by_tier[5] = { 720, 755, 790, 825, 860 };
static const uint8_t cooldown_by_tier[5] = { 22, 18, 14, 11, 8 };

static uint16_t lfsr;

void bit_jumper_reset_tuning(void)
{
    bj_tuning.gravity = 46;
    bj_tuning.jump_adjust = 0;
    bj_tuning.air_hop = 560;
}

/* 16-bit Galois LFSR, stepped once per bit. */
static uint8_t rand8(void)
{
    uint8_t i;
    uint8_t out = 0;

    for (i = 0; i < 8; ++i) {
        uint8_t bit = (uint8_t)(lfsr & 1u);
        lfsr >>= 1;
        if (bit) {
            lfsr ^= 0xB400u;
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

static void lay_high(uint16_t *at, uint8_t n, uint8_t pulse)
{
    uint8_t cell = (uint8_t)(BJ_CELL_HIGH |
                             ((pulse & 31u) << BJ_CELL_PULSE_SHIFT));

    while (n--) {
        bj.segments[(uint8_t)*at] = cell;
        ++*at;
    }
}

/* Plateaus separated by pits of one or two cells. Never more than two. */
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

int16_t bit_jumper_jump_impulse(void)
{
    return (int16_t)(jump_by_tier[bj.cfg.deck_tier - 1] +
                     (int16_t)bj.cfg.runner_ref * 16 +
                     bj_tuning.jump_adjust);
}

void bit_jumper_init(const BitJumperConfig *cfg)
{
    uint8_t i;
    uint8_t penalty;
    uint8_t cd;

    bj.cfg.context = cfg->context ? BJ_CTX_LIVE_HACK : BJ_CTX_PRE_SCOUT;
    bj.cfg.sec_level = clamp_u8(cfg->sec_level, 1, 10);
    bj.cfg.deck_tier = clamp_u8(cfg->deck_tier, 1, 5);
    bj.cfg.deck_cpu = clamp_u8(cfg->deck_cpu, 0, 4);
    bj.cfg.deck_cond = clamp_u8(cfg->deck_cond, 0, 2);
    bj.cfg.runner_ref = clamp_u8(cfg->runner_ref, 1, 6);
    bj.cfg.skill_flags = cfg->skill_flags;
    bj.cfg.heat_pct = clamp_u8(cfg->heat_pct, 0, 100);
    bj.cfg.prng_seed = cfg->prng_seed;

    lfsr = cfg->prng_seed ? cfg->prng_seed : 0xACE1u;
    build_track();

    penalty = bj.cfg.deck_cond;   /* MINT 0, WORN 1, JUNK 2 */
    bj.eff_cpu = bj.cfg.deck_cpu > penalty
                     ? (uint8_t)(bj.cfg.deck_cpu - penalty) : 0;

    bj.scroll_spd = (uint16_t)(384u + (uint16_t)bj.cfg.sec_level * 24u -
                               (uint16_t)bj.eff_cpu * 12u);
    if (bj.cfg.context == BJ_CTX_LIVE_HACK) {
        bj.scroll_spd = (uint16_t)(bj.scroll_spd + (bj.cfg.heat_pct >> 1));
    }

    bj.shield = bj.cfg.deck_tier >= 3 && bj.cfg.deck_cond != BJ_COND_JUNK;
    bj.air_hops_max = bj.cfg.deck_tier >= 3 ? 1 : 0;
    if (bj.cfg.skill_flags & BJ_SKILL_RIG_JOCKEY) {
        ++bj.air_hops_max;
    }
    bj.air_hops = bj.air_hops_max;

    cd = cooldown_by_tier[bj.cfg.deck_tier - 1];
    bj.cooldown_max = (uint8_t)(cd - bj.cfg.runner_ref);
    if (bj.cooldown_max < 2) {
        bj.cooldown_max = 2;
    }
    bj.cooldown = 0;

    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        bj.bolts[i].active = 0;
    }

    bj.scroll_px = 0;
    bj.scroll_sub = 0;
    bj.ticks = 0;
    bj.y = Y_HIGH_FP;
    bj.vy = 0;
    bj.grounded = 1;
    bj.bouncing = 0;
    bj.leaped = 0;
    bj.coyote = 0;
    bj.jump_buffer = 0;
    bj.events = 0;
    /* A button already held when the run starts is not a fresh press. */
    bj.prev_input = BJ_IN_JUMP | BJ_IN_FIRE | BJ_IN_ABORT;

    bj_result.done = 0;
    bj_result.reached_bin = 0;
    bj_result.pulses_crossed = 0;
    bj_result.total_pulses = 0;
    bj_result.ice_purged = 0;
    bj_result.wave_skill_bonus = 0;
    bj_result.fail_reason = BJ_FAIL_NONE;

    bj.next_cell = (uint8_t)(BJ_FOOT_MID / BJ_CELL_W);
    for (i = bj.next_cell; i <= bj.goal_cell; ++i) {
        if (bj.segments[i] & BJ_CELL_HIGH) {
            ++bj_result.total_pulses;
        }
    }
}

uint8_t bit_jumper_erect_firewall(uint8_t cell)
{
    if (cell >= bj.goal_cell ||
        (bj.segments[cell] & (BJ_CELL_HIGH | BJ_CELL_WALL)) != BJ_CELL_HIGH) {
        return 0;
    }
    bj.segments[cell] |= BJ_CELL_WALL;
    return 1;
}

static void finish(uint8_t fail_reason, uint8_t reached)
{
    uint16_t crossed = bj_result.pulses_crossed;
    uint16_t total = bj_result.total_pulses;
    int8_t bonus;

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
    if (bj_result.ice_purged >= 2 && bonus < 5) {
        ++bonus;
    }

    bj_result.reached_bin = reached;
    bj_result.fail_reason = fail_reason;
    bj_result.wave_skill_bonus = bonus;
    bj_result.done = 1;
    bj.events |= BJ_EV_DONE;
}

static uint8_t cell_is_high(uint16_t world_x)
{
    uint16_t cell = world_x >> 4;

    return cell < bj.cell_count &&
           (bj.segments[(uint8_t)cell] & BJ_CELL_HIGH);
}

static uint8_t foot_over_high(void)
{
    return cell_is_high((uint16_t)(bj.scroll_px + BJ_FOOT_X0)) ||
           cell_is_high((uint16_t)(bj.scroll_px + BJ_FOOT_X1 - 1));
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
    bj.air_hops = bj.air_hops_max;
}

static void steer_jump(uint8_t input, uint8_t pressed)
{
    uint8_t can_ground_jump = bj.grounded || bj.coyote;

    if (pressed & BJ_IN_JUMP) {
        bj.jump_buffer = BUFFER_TICKS;
    }
    if (bj.jump_buffer && can_ground_jump) {
        bj.vy = (int16_t)-bit_jumper_jump_impulse();
        bj.grounded = 0;
        bj.leaped = 1;
        bj.coyote = 0;
        bj.jump_buffer = 0;
        bj.events |= BJ_EV_JUMP;
    } else if ((pressed & BJ_IN_JUMP) && bj.air_hops) {
        bj.vy = (int16_t)-bj_tuning.air_hop;
        bj.bouncing = 0;
        bj.leaped = 1;
        --bj.air_hops;
        bj.jump_buffer = 0;
        bj.events |= BJ_EV_AIR_HOP;
    }
    if (bj.jump_buffer) {
        --bj.jump_buffer;
    }

    /* Variable height: letting go early trims the climb. */
    if (!(input & BJ_IN_JUMP) && !bj.bouncing && bj.vy < -CUT_VEL_FP) {
        bj.vy = -CUT_VEL_FP;
    }
}

static void fall(void)
{
    int16_t gravity = bj_tuning.gravity < MIN_GRAVITY
                          ? MIN_GRAVITY : bj_tuning.gravity;
    int16_t prev_y;

    if (bj.grounded) {
        if (foot_over_high()) {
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
    bj.vy = (int16_t)(bj.vy + gravity);
    if (bj.vy > MAX_FALL_FP) {
        bj.vy = MAX_FALL_FP;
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
        if (bj.shield) {
            bj.shield = 0;
            bj.vy = bounce_velocity(gravity);
            bj.bouncing = 1;
            bj.leaped = 1;
            bj.coyote = 0;
            bj.air_hops = bj.air_hops_max;
            bj.events |= BJ_EV_SHIELD;
        } else {
            finish(BJ_FAIL_DROPPED_0V, 0);
        }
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

static void update_blaster(uint8_t pressed)
{
    uint8_t i;
    uint8_t cell;
    uint16_t x0;
    BitJumperBolt *b;

    /* A JUNK deck drops one cooldown tick in eight. */
    if (bj.cooldown &&
        !(bj.cfg.deck_cond == BJ_COND_JUNK && (bj.ticks & 7u) == 0)) {
        --bj.cooldown;
    }

    if ((pressed & BJ_IN_FIRE) && !bj.cooldown) {
        for (i = 0; i < BJ_MAX_BOLTS; ++i) {
            b = &bj.bolts[i];
            if (!b->active) {
                b->active = 1;
                b->x = BJ_BODY_X1;
                b->y = (uint8_t)((bj.y >> 8) - 10);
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
        x0 = (uint16_t)(bj.scroll_px + b->x);
        if (b->y >= BJ_Y_HIGH - BJ_WALL_H && b->y < BJ_Y_HIGH &&
            wall_in_span(x0, (uint16_t)(x0 + BJ_BOLT_W), &cell)) {
            bj.segments[cell] &= (uint8_t)~BJ_CELL_WALL;
            b->active = 0;
            bj.events |= BJ_EV_WALL_DOWN;
        } else if (b->x >= BJ_PANE_W) {
            b->active = 0;
        }
    }
}

static void check_walls(void)
{
    uint8_t cell;
    int16_t feet = (int16_t)(bj.y >> 8);

    if (feet <= BJ_Y_HIGH - BJ_WALL_H || feet - BJ_BODY_H >= BJ_Y_HIGH) {
        return;
    }
    if (!wall_in_span((uint16_t)(bj.scroll_px + BJ_BODY_X0),
                      (uint16_t)(bj.scroll_px + BJ_BODY_X1), &cell)) {
        return;
    }
    if (bj.shield) {
        bj.shield = 0;
        bj.segments[cell] &= (uint8_t)~BJ_CELL_WALL;
        bj.events |= BJ_EV_SHIELD;
    } else {
        finish(BJ_FAIL_HIT_WALL, 0);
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
        if (bj.segments[bj.next_cell] & BJ_CELL_HIGH) {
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
    uint16_t sub;

    bj.events = 0;
    if (bj_result.done) {
        return;
    }
    pressed = (uint8_t)(input & ~bj.prev_input);
    bj.prev_input = input;

    if (pressed & BJ_IN_ABORT) {
        finish(BJ_FAIL_JACKED_OUT, 0);
        return;
    }

    ++bj.ticks;
    sub = (uint16_t)(bj.scroll_sub + (bj.scroll_spd & 0xFFu));
    bj.scroll_px = (uint16_t)(bj.scroll_px + (bj.scroll_spd >> 8) +
                              (sub >> 8));
    bj.scroll_sub = (uint8_t)sub;

    steer_jump(input, pressed);
    fall();
    if (bj_result.done) {
        return;
    }
    update_blaster(pressed);
    check_walls();
    if (bj_result.done) {
        return;
    }
    count_progress();
}
