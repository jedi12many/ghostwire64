/* Host-side tests for the Bit Jumper core. Run with: make test */
#include <stdio.h>
#include <string.h>

#include "bit_jumper_core.h"

#ifndef SEEDS
#define SEEDS 20              /* generated tracks per level and build */
#endif

static int failures;

int test_audio(void);         /* test_audio.c: returns failed checks */

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            ++failures;                                           \
            printf("FAIL line %d: ", __LINE__);                   \
            printf(__VA_ARGS__);                                  \
            printf("\n");                                         \
        }                                                         \
    } while (0)

#define CEILING BJ_SPRITE_H          /* feet y when the sprite touches top */

static BitJumperConfig base_config(void)
{
    BitJumperConfig c;

    memset(&c, 0, sizeof c);
    c.sec_level = 1;
    c.deck_tier = 1;
    c.runner_ref = 1;
    c.prng_seed = 0x1234;
    c.daemon_slots[0] = c.daemon_slots[1] = c.daemon_slots[2] = 1;
    return c;
}

static int cell_high(int i)
{
    return bj.segments[i] & BJ_CELL_HIGH;
}

/* Replace the generated track with solid high ground. */
static void flatten(void)
{
    int i;

    for (i = 0; i < bj.cell_count; ++i) {
        bj.segments[i] |= BJ_CELL_HIGH;
    }
}

/* A fresh run on flat ground with no Sys-Op, one idle tick in. */
static void start_flat(const BitJumperConfig *c)
{
    bit_jumper_init(c);
    flatten();
    bj.sys_period = 0;
    bit_jumper_update(0);
}

static void idle(int ticks)
{
    while (ticks-- > 0 && !bj_result.completed) {
        bit_jumper_update(0);
    }
}

static void hold(uint8_t input, int ticks)
{
    while (ticks-- > 0 && !bj_result.completed) {
        bit_jumper_update(input);
    }
}

static void test_scaling(void)
{
    static const int cooldown[5] = { 21, 17, 13, 10, 7 };
    static const int slots[5] = { 1, 3, 3, 7, 7 };
    BitJumperConfig c = base_config();
    int t;

    for (t = 1; t <= 5; ++t) {
        c.deck_tier = (uint8_t)t;
        bit_jumper_init(&c);
        CHECK(bj.cooldown_max == cooldown[t - 1], "T%d cooldown %d", t,
              bj.cooldown_max);
        CHECK(bj.shield == (t >= 3), "T%d shield", t);
        CHECK(bj.fuel_max == 40 + t * 20 + 8, "T%d fuel %d", t, bj.fuel_max);
        CHECK(bj.recharge == (t >= 3 ? 2 : 1), "T%d recharge", t);
        CHECK(bj.daemon_mask == slots[t - 1], "T%d daemons %d", t,
              bj.daemon_mask);
    }
    c.runner_ref = 6;
    c.skill_flags = BJ_SKILL_RIG_JOCKEY;
    bit_jumper_init(&c);
    CHECK(bj.fuel_max == 228, "max fuel %d", bj.fuel_max);

    /* Condition never touches the hardware. */
    c = base_config();
    c.deck_tier = 3;
    c.deck_cpu = 2;
    for (t = BJ_COND_MINT; t <= BJ_COND_JUNK; ++t) {
        c.deck_condition = (uint8_t)t;
        bit_jumper_init(&c);
        CHECK(bj.scroll_spd == 384 + 24 - 24 && bj.shield &&
              bj.fuel_max == 108 && bj.cooldown_max == 13 &&
              bj.daemon_mask == 3,
              "condition %d changed the deck: speed %d fuel %d cd %d", t,
              bj.scroll_spd, bj.fuel_max, bj.cooldown_max);
    }

    c = base_config();
    c.sec_level = 10;
    c.heat_pct = 100;
    bit_jumper_init(&c);
    CHECK(bj.scroll_spd == 624, "pre-scout ignores heat: %d", bj.scroll_spd);
    c.context = BJ_CTX_LIVE_HACK;
    bit_jumper_init(&c);
    CHECK(bj.scroll_spd == 674, "live heat speed: %d", bj.scroll_spd);

    /* The game's difficulty: speed and the Sys-Op, Normal as it was. */
    c = base_config();
    for (t = 0; t < BJ_PACE_COUNT; ++t) {
        static const int speed[BJ_PACE_COUNT] = { 456, 401, 501, 547 };
        static const int sysop[BJ_PACE_COUNT] = { 240, 312, 201, 168 };

        c.sec_level = 3;
        c.pace = (uint8_t)t;
        bit_jumper_init(&c);
        CHECK(bj.scroll_spd == speed[t] && bj.sys_period == sysop[t],
              "pace %d: speed %d sysop %d", t, bj.scroll_spd, bj.sys_period);
        c.sec_level = 2;
        bit_jumper_init(&c);
        CHECK(!bj.sys_period, "pace %d: no Sys-Op at SEC 2", t);
    }

    /* Latent Latency: 10% off the scroll. */
    c = base_config();
    c.sec_level = 3;
    c.skill_flags = BJ_SKILL_LATENCY;
    bit_jumper_init(&c);
    CHECK(bj.scroll_spd == 410, "latency speed: %d", bj.scroll_spd);
}

static void test_tracks(void)
{
    BitJumperConfig c = base_config();
    int sec, seed, i, run, skill;
    int before = failures;

    for (skill = 0; skill < 2; ++skill)
    for (sec = 1; sec <= 10; ++sec)
    for (seed = 1; seed <= 500; ++seed) {
        c.sec_level = (uint8_t)sec;
        c.prng_seed = (uint16_t)(seed * 131);
        c.skill_flags = skill ? BJ_SKILL_CARRIER_STAB : 0;
        bit_jumper_init(&c);
        CHECK(bj.cell_count == 96 + (sec - 1) * 16, "length");
        CHECK(bj.segments[bj.goal_cell] & BJ_CELL_BIN, "no .BIN");
        for (i = 0; i < 10; ++i) {
            CHECK(cell_high(i), "runway gap sec %d seed %d", sec, seed);
        }
        for (i = 0, run = 0; i < bj.cell_count; ++i) {
            run = cell_high(i) ? 0 : run + 1;
            CHECK(run <= 2, "pit wider than 2: sec %d seed %d", sec, seed);
        }
        if (failures > before) {
            return;
        }
    }
}

/* Highest point reached holding UP for n ticks. */
static int apex(const BitJumperConfig *c, int n)
{
    int t, top = BJ_Y_HIGH;

    start_flat(c);
    for (t = 0; t < 400; ++t) {
        bit_jumper_update(t < n ? BJ_IN_UP : 0);
        if ((bj.y >> 8) < top) {
            top = bj.y >> 8;
        }
        CHECK((bj.y >> 8) >= CEILING, "sprite left the pane");
        if (bj.grounded && t > 3) {
            break;
        }
    }
    return BJ_Y_HIGH - top;
}

static void test_jump_and_thrust(void)
{
    BitJumperConfig c = base_config();
    int t, airborne, before_fuel;

    printf("jump rise in px (ceiling is %d):\n", BJ_Y_HIGH - CEILING);
    for (t = 1; t <= 5; ++t) {
        int tap, held;

        c.deck_tier = (uint8_t)t;
        tap = apex(&c, 1);
        held = apex(&c, 400);
        printf("  T%d  tap %d  held %d\n", t, tap, held);
        CHECK(tap >= 3 && tap < 16, "tap rise %d", tap);
        CHECK(held == BJ_Y_HIGH - CEILING, "held jump reaches %d", held);
    }

    /* Fuel drains 2 a tick while thrusting and the runner comes down. */
    c = base_config();
    start_flat(&c);
    for (t = 0; t < 400 && !bj.thrusting; ++t) {
        bit_jumper_update(BJ_IN_UP);
    }
    before_fuel = bj.fuel;
    bit_jumper_update(BJ_IN_UP);
    CHECK(bj.fuel == before_fuel - 2, "drain %d", before_fuel - bj.fuel);
    for (airborne = 0; airborne < 400 && !bj.grounded; ++airborne) {
        bit_jumper_update(BJ_IN_UP);
    }
    CHECK(bj.grounded && bj.fuel <= 2 * bj.recharge,
          "should land out of fuel: %d", bj.fuel);
    before_fuel = bj.fuel;
    hold(0, 10);
    CHECK(bj.fuel == before_fuel + 10, "T1 recharge %d",
          bj.fuel - before_fuel);
    hold(0, 200);
    CHECK(bj.fuel == bj.fuel_max, "recharge stops at full");

    /* No recharge in mid-air. */
    bit_jumper_update(BJ_IN_UP);
    bj.fuel = 10;
    bit_jumper_update(0);
    CHECK(!bj.grounded && bj.fuel == 10, "recharged in the air");
}

/* Thrust saves a fall only while there is still pit underneath: nobody flies
 * along inside the ground. */
static void test_no_flying_under_plateaus(void)
{
    BitJumperConfig c = base_config();
    int delay, i, under;

    for (delay = 0; delay < 40; ++delay) {
        c.deck_tier = 5;
        c.runner_ref = 6;
        start_flat(&c);
        bj.shield = 0;
        bj.segments[8] &= (uint8_t)~BJ_CELL_HIGH;
        bj.segments[9] &= (uint8_t)~BJ_CELL_HIGH;
        for (i = 0; i < 200 && bj.grounded; ++i) {
            bit_jumper_update(0);
        }
        idle(delay);
        under = 0;
        for (i = 0; i < 300 && !bj_result.completed; ++i) {
            bit_jumper_update(BJ_IN_UP);
            if (!bj_result.completed && (bj.y >> 8) > BJ_Y_HIGH + 4 &&
                cell_high((bj.scroll_px + BJ_FOOT_X1 - 1) >> 4)) {
                ++under;
            }
        }
        CHECK(!under, "flew under the plateau, delay %d", delay);
    }
}

/* Every speed, every phase: a pit you do not jump must drop you. */
static void test_no_walking_over_pits(void)
{
    BitJumperConfig c = base_config();
    int sec, cell, before = failures;

    for (sec = 1; sec <= 10; ++sec)
    for (cell = 6; cell < 40; ++cell) {
        c.sec_level = (uint8_t)sec;
        c.context = BJ_CTX_LIVE_HACK;
        c.heat_pct = 100;
        start_flat(&c);
        bj.segments[cell] &= (uint8_t)~BJ_CELL_HIGH;
        idle(600);
        CHECK(bj_result.fail_reason == BJ_FAIL_DROPPED_0V,
              "walked over pit: sec %d cell %d", sec, cell);
        if (failures > before) {
            return;
        }
    }
}

static void test_moats_and_shield(void)
{
    BitJumperConfig c = base_config();
    int i, t, sec;

    /* The widest moat is crossable on the weakest deck with thrust alone. */
    for (sec = 1; sec <= 10; ++sec) {
        int crossed = 0;

        c.sec_level = (uint8_t)sec;
        for (t = 0; t < 120 && !crossed; ++t) {
            start_flat(&c);
            for (i = 16; i < 16 + BJ_MOAT_MAX; ++i) {
                bj.segments[i] &= (uint8_t)~BJ_CELL_HIGH;
            }
            idle(t);
            hold(BJ_IN_UP, 90);
            idle(60);
            crossed = !bj_result.completed &&
                      bj.scroll_px > 21 * BJ_CELL_W;
        }
        CHECK(crossed, "sec %d: 4-cell moat impossible on T1", sec);
    }

    c = base_config();
    c.deck_tier = 3;
    start_flat(&c);
    bj.segments[6] &= (uint8_t)~BJ_CELL_HIGH;
    idle(120);
    CHECK(!bj_result.completed && !bj.shield && bj.grounded,
          "shield should bounce out");
    for (i = bj.next_cell + 6; i < bj.next_cell + 8; ++i) {
        bj.segments[i] &= (uint8_t)~BJ_CELL_HIGH;
    }
    idle(400);
    CHECK(bj_result.fail_reason == BJ_FAIL_DROPPED_0V, "second pit");
}

static void place_ice(int x, int base, int phase, int hp)
{
    BitJumperIce *e = &bj.ice[0];

    e->active = 1;
    e->x = (uint8_t)x;
    e->base = (uint8_t)base;
    e->phase = (uint8_t)phase;
    e->y = (uint8_t)base;
    e->hp = (uint8_t)hp;
}

/* Fire once with the ICE held still in front of the muzzle. */
static void shoot_at_held_ice(int base, int ticks)
{
    int t;

    for (t = 0; t < ticks && bj.ice[0].active; ++t) {
        bj.ice[0].x = 150;
        bj.ice[0].phase = 31;         /* next step: centre of the wave */
        bit_jumper_update(t == 0 ? BJ_IN_FIRE : 0);
    }
    (void)base;
}

static void test_attack_programs(void)
{
    BitJumperConfig c = base_config();
    int i;

    /* A two-block wall takes two pulses. */
    start_flat(&c);
    bit_jumper_erect_firewall(14, 2);
    CHECK(bit_jumper_wall_height(14) == 2, "tall wall");
    bit_jumper_update(BJ_IN_FIRE);
    hold(0, 30);
    CHECK(bit_jumper_wall_height(14) == 1, "one pulse: height %d",
          bit_jumper_wall_height(14));
    bit_jumper_update(BJ_IN_FIRE);
    hold(0, 30);
    CHECK(bit_jumper_wall_height(14) == 0, "two pulses");

    /* The beam goes through a wall and into ICE behind it. */
    c.attack_program = BJ_ATK_PIERCE;

    /* One beam takes one block, wherever the wall is when it arrives, and
     * one block off each wall it passes through. */
    for (i = 9; i < 16; ++i) {
        start_flat(&c);
        bit_jumper_erect_firewall((uint8_t)i, 2);
        bit_jumper_erect_firewall((uint8_t)(i + 1), 2);
        bit_jumper_update(BJ_IN_FIRE);
        hold(0, 30);
        CHECK(bit_jumper_wall_height((uint8_t)i) == 1 &&
                  bit_jumper_wall_height((uint8_t)(i + 1)) == 1,
              "pierce at cell %d: heights %d %d", i,
              bit_jumper_wall_height((uint8_t)i),
              bit_jumper_wall_height((uint8_t)(i + 1)));
        bit_jumper_update(BJ_IN_FIRE);
        hold(0, 30);
        CHECK(!bit_jumper_wall_height((uint8_t)i), "second beam at %d", i);
    }
    start_flat(&c);
    bit_jumper_erect_firewall(8, 1);
    place_ice(170, BJ_ICE_LOW_Y, 31, 1);
    bj.ice[0].y = 48;
    shoot_at_held_ice(BJ_ICE_LOW_Y, 30);
    CHECK(!bit_jumper_wall_height(8) && !bj.ice[0].active,
          "pierce: wall %d ice %d", bit_jumper_wall_height(8),
          bj.ice[0].active);

    /* The same beam only wounds a 2 HP bot once. */
    start_flat(&c);
    place_ice(150, BJ_ICE_LOW_Y, 31, 2);
    shoot_at_held_ice(BJ_ICE_LOW_Y, 60);
    CHECK(bj.ice[0].active && bj.ice[0].hp == 1, "pierce double hit: hp %d",
          bj.ice[0].hp);

    /* The wave reaches ICE that a pulse passes under. */
    c.attack_program = BJ_ATK_PULSE;
    start_flat(&c);
    place_ice(150, 36, 31, 1);
    shoot_at_held_ice(36, 30);
    CHECK(bj.ice[0].active, "pulse should miss high");
    c.attack_program = BJ_ATK_ARC;
    start_flat(&c);
    place_ice(150, 36, 31, 1);
    shoot_at_held_ice(36, 30);
    CHECK(!bj.ice[0].active && bj_result.ice_kills == 1, "arc should hit");
}

static void test_daemons(void)
{
    BitJumperConfig c = base_config();
    int t, x0, plain, slowed;

    /* Locked slots do nothing. */
    start_flat(&c);
    bit_jumper_update(BJ_IN_LEFT);
    bit_jumper_update(BJ_IN_RIGHT);
    CHECK(!bj.slip_ticks && !bj.dash_ticks, "T1 used a locked daemon");

    /* Slam on the ground: walls within reach go, further ones stay. */
    start_flat(&c);
    bit_jumper_erect_firewall(4, 2);
    bit_jumper_erect_firewall(7, 1);
    bit_jumper_update(BJ_IN_DOWN);
    CHECK(!bit_jumper_wall_height(4) && bit_jumper_wall_height(7) == 1,
          "shockwave reach: %d %d", bit_jumper_wall_height(4),
          bit_jumper_wall_height(7));
    CHECK(bj.daemon_cool[BJ_DMN_SLAM] == BJ_SLAM_COOLDOWN, "slam cooldown");

    /* Slam from a hover: straight down, fast. */
    start_flat(&c);
    hold(BJ_IN_UP, 40);
    CHECK((bj.y >> 8) == CEILING, "not hovering: %d", bj.y >> 8);
    bit_jumper_update(BJ_IN_UP | BJ_IN_DOWN);
    for (t = 0; t < 30 && !bj.grounded; ++t) {
        bit_jumper_update(BJ_IN_UP);      /* held UP must not fight it */
    }
    CHECK(bj.grounded && t <= 8, "slam took %d ticks", t);

    /* Cooldown is exact. */
    hold(0, BJ_SLAM_COOLDOWN - 20);
    CHECK(bj.daemon_cool[BJ_DMN_SLAM] > 0, "ready early");
    hold(0, 20);
    bit_jumper_update(BJ_IN_DOWN);
    CHECK(bj.events & BJ_EV_SLAM, "slam not ready again");

    /* Clock-slip: 40% slower for 125 ticks. */
    c.deck_tier = 2;
    start_flat(&c);
    x0 = bj.scroll_px;
    hold(0, 100);
    plain = bj.scroll_px - x0;
    bit_jumper_update(BJ_IN_LEFT);
    x0 = bj.scroll_px;
    hold(0, 100);
    slowed = bj.scroll_px - x0;
    CHECK(slowed * 100 >= plain * 57 && slowed * 100 <= plain * 63,
          "slip %d of %d", slowed, plain);
    CHECK(bj.daemon_cool[BJ_DMN_SLIP] == BJ_SLIP_COOLDOWN - 100, "slip cd");

    /* Phase-dash: 32 px extra, through a wall and ICE unharmed. */
    c.deck_tier = 4;
    start_flat(&c);
    bj.shield = 0;
    x0 = bj.scroll_px;
    hold(0, 8);
    plain = bj.scroll_px - x0;
    start_flat(&c);
    bj.shield = 0;
    bit_jumper_erect_firewall(5, 2);
    place_ice(70, BJ_ICE_LOW_Y, 0, 1);
    x0 = bj.scroll_px;
    bit_jumper_update(BJ_IN_RIGHT);
    hold(0, 7);
    CHECK(bj.scroll_px - x0 >= plain + 31 && bj.scroll_px - x0 <= plain + 33,
          "dash moved %d vs %d", bj.scroll_px - x0, plain);
    hold(0, 30);
    CHECK(!bj_result.completed && bit_jumper_wall_height(5) == 2,
          "dash should pass through: fail %d", bj_result.fail_reason);
}

static void test_ice(void)
{
    BitJumperConfig c = base_config();
    int i, t, kills;

    for (i = 1; i <= 10; ++i) {
        c.sec_level = (uint8_t)i;
        bit_jumper_init(&c);
        bj.sys_period = 0;
        bit_jumper_queue_countermeasure(BJ_SYS_ICE);
        bit_jumper_update(0);
        CHECK(bj.ice[0].active && bj.ice[0].hp == (i >= 8 ? 2 : 1),
              "ICE hp at sec %d", i);
    }
    c.sec_level = 1;

    /* Low ICE hits a runner on the line; high ICE passes overhead. */
    start_flat(&c);
    place_ice(60, BJ_ICE_LOW_Y, 4, 1);
    bit_jumper_update(0);
    CHECK(bj_result.fail_reason == BJ_FAIL_HIT_ICE, "low ICE");
    start_flat(&c);
    place_ice(90, BJ_ICE_HIGH_Y, 0, 1);
    idle(60);
    CHECK(!bj_result.completed, "high ICE hit a grounded runner");

    /* ... but catches one hovering up there. */
    start_flat(&c);
    hold(BJ_IN_UP, 30);
    place_ice(60, BJ_ICE_HIGH_Y, 0, 1);
    hold(BJ_IN_UP, 3);
    CHECK(bj_result.fail_reason == BJ_FAIL_HIT_ICE, "high ICE: %d",
          bj_result.fail_reason);

    c.deck_tier = 3;
    start_flat(&c);
    place_ice(60, BJ_ICE_LOW_Y, 4, 1);
    bit_jumper_update(0);
    CHECK(!bj_result.completed && !bj.shield && !bj.ice[0].active &&
          bj_result.ice_kills == 0, "shield should vaporise ICE");

    bit_jumper_init(&c);
    bit_jumper_update(0);
    for (t = 0, kills = 0; t < 4; ++t) {
        bit_jumper_queue_countermeasure(BJ_SYS_ICE);
        bit_jumper_update(0);
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        kills += bj.ice[i].active;
    }
    CHECK(kills == 3, "ICE cap: %d", kills);

    bit_jumper_init(&c);
    bit_jumper_update(0);
    bj_result.ice_kills = 2;
    bit_jumper_update(BJ_IN_ABORT);
    CHECK(bj_result.wave_skill_bonus == -2, "ICE bonus: %d",
          bj_result.wave_skill_bonus);
}

static int high_ahead(void)
{
    int i, n = 0;

    for (i = bj.next_cell; i <= bj.goal_cell; ++i) {
        n += cell_high(i) != 0;
    }
    return n;
}

/* Every cast over many immortal runs: unlocked at the right level, on screen
 * (a firewall just off it, so that it is seen to come in), fair, and with the pulse count still honest. */
static void test_sysop(void)
{
    static const int unlock[BJ_SYS_COUNT] = { 0, 3, 3, 4, 5, 7 };
    BitJumperConfig c = base_config();
    long count[BJ_SYS_COUNT] = { 0 };
    int sec, seed, i, run, k;
    int before = failures;

    for (sec = 1; sec <= 10; ++sec)
    for (seed = 1; seed <= 100; ++seed) {
        int strobe = 0;
        uint8_t was[BJ_INVERT_CELLS];

        c.sec_level = (uint8_t)sec;
        c.prng_seed = (uint16_t)(seed * 523);
        bit_jumper_init(&c);
        CHECK(bj.sys_period == (sec < 3 ? 0 : 240 - (sec - 3) * 20),
              "period at sec %d", sec);
        while (!bj_result.completed) {
            bj.shield = 1;          /* keeps the runner alive */
            bit_jumper_update(0);

            CHECK(bj_result.completed || bj_result.total_pulses ==
                      bj_result.pulses_crossed + high_ahead(),
                  "pulse count drifted: sec %d seed %d", sec, seed);
            for (i = bj.next_cell, run = 0; i < bj.cell_count; ++i) {
                run = cell_high(i) ? 0 : run + 1;
                CHECK(run <= BJ_MOAT_MAX, "pit of %d: sec %d seed %d", run,
                      sec, seed);
            }
            if (strobe) {
                ++strobe;
            }
            if (bj.events & BJ_EV_INVERTED) {
                CHECK(strobe == BJ_WARN_TICKS + 1, "warned %d", strobe - 1);
                for (i = 0; i < BJ_INVERT_CELLS; ++i) {
                    int cell = bj.invert_cell + i;

                    CHECK(cell < bj.next_cell ||
                          !cell_high(cell) == !!was[i], "cell not flipped");
                }
                strobe = 0;
            }
            if (bj.events & BJ_EV_SYSOP) {
                int kind = bj.sys_action;
                int x = bj.sys_cell * BJ_CELL_W - bj.scroll_px;

                ++count[kind];
                CHECK(sec >= unlock[kind], "kind %d at sec %d", kind, sec);
                if (kind == BJ_SYS_WALL) {
                    CHECK(x >= BJ_PANE_W && x <= BJ_PANE_W + 2 * BJ_CELL_W,
                          "firewall up at x %d", x);
                }
                if (kind == BJ_SYS_MOAT || kind == BJ_SYS_INVERT) {
                    int dist = x - BJ_ANCHOR_X;

                    CHECK(dist >= BJ_SYS_NEAR && dist <= BJ_SYS_FAR &&
                          x + BJ_CELL_W <= BJ_PANE_W,
                          "cast %d px ahead", dist);
                }
                if (kind == BJ_SYS_MOAT) {
                    int lo = bj.sys_cell, hi = bj.sys_cell;

                    while (!cell_high(lo - 1)) --lo;
                    while (!cell_high(hi)) ++hi;
                    CHECK(hi - lo >= 2 && hi - lo <= BJ_MOAT_MAX,
                          "moat width %d", hi - lo);
                    for (k = 1; k <= 3; ++k) {
                        CHECK(cell_high(lo - k) && cell_high(hi + k - 1),
                              "moat without ground");
                    }
                } else if (kind == BJ_SYS_WALL) {
                    CHECK(sec >= 7 ||
                          bit_jumper_wall_height(bj.sys_cell) == 1,
                          "tall wall at sec %d", sec);
                    CHECK(cell_high(bj.sys_cell - 1) &&
                          cell_high(bj.sys_cell + 1), "wall beside a pit");
                } else if (kind == BJ_SYS_INVERT) {
                    strobe = 1;
                    for (i = 0; i < BJ_INVERT_CELLS; ++i) {
                        was[i] = (uint8_t)cell_high(bj.invert_cell + i);
                    }
                }
            }
            if (failures > before) {
                return;
            }
        }
    }
    printf("Sys-Op casts: moat %ld  wall %ld  ice %ld  surge %ld  "
           "invert %ld\n", count[1], count[2], count[3], count[4], count[5]);
    for (k = 1; k < BJ_SYS_COUNT; ++k) {
        CHECK(count[k] > 100, "kind %d rarely cast: %ld", k, count[k]);
    }
}

static void test_surge(void)
{
    BitJumperConfig c = base_config();
    int plain, fast, x0;

    c.sec_level = 5;
    start_flat(&c);
    x0 = bj.scroll_px;
    hold(0, 100);
    plain = bj.scroll_px - x0;
    bit_jumper_queue_countermeasure(BJ_SYS_SURGE);
    bit_jumper_update(0);
    x0 = bj.scroll_px;
    hold(0, 100);
    fast = bj.scroll_px - x0;
    CHECK(fast * 100 >= plain * 141 && fast * 100 <= plain * 149,
          "surge %d of %d", fast, plain);
    hold(0, 60);
    CHECK(!bj.surge_ticks && bj.speed == bj.scroll_spd, "surge never ends");
}

static void test_scoring(void)
{
    BitJumperConfig c = base_config();
    int total, pct, want;

    for (pct = 0; pct < 100; pct += 5) {
        bit_jumper_init(&c);
        total = bj_result.total_pulses;
        bit_jumper_update(0);
        bj_result.pulses_crossed = (uint16_t)((total * pct + 99) / 100);
        bit_jumper_update(BJ_IN_ABORT);
        want = pct >= 75 ? 4 : pct >= 50 ? 2 : pct >= 25 ? 0 : -3;
        CHECK(bj_result.completed && bj_result.fail_reason == BJ_FAIL_JACKED_OUT,
              "jack out");
        CHECK(bj_result.wave_skill_bonus == want, "bonus at %d%%: %d", pct,
              bj_result.wave_skill_bonus);
    }

    start_flat(&c);
    idle(5000);
    CHECK(bj_result.reached_bin && bj_result.wave_skill_bonus == 5 &&
          bj_result.pulses_crossed == bj_result.total_pulses, "capture");
}

/* --- resolution ----------------------------------------------------------- */

/* Jack out at once and see what the dice did. */
static void resolve_now(const BitJumperConfig *c)
{
    bit_jumper_init(c);
    bit_jumper_update(0);
    bit_jumper_update(BJ_IN_ABORT);
}

/* The first seed whose opening d20 is the wanted face. */
static uint16_t seed_rolling(BitJumperConfig *c, int face)
{
    uint32_t seed;

    for (seed = 1; seed < 0x10000u; ++seed) {
        c->prng_seed = (uint16_t)seed;
        resolve_now(c);
        if (bj_result.raw_d20 == face) {
            return (uint16_t)seed;
        }
    }
    CHECK(0, "no seed rolls %d", face);
    return 0;
}

static void test_dice(void)
{
    BitJumperConfig c = base_config();
    long face[21] = { 0 }, junk = 0, same = 0;
    uint32_t seed;
    int i, last = 0;

    c.deck_condition = BJ_COND_JUNK;
    for (seed = 0; seed < 0x10000u; ++seed) {
        c.prng_seed = (uint16_t)seed;
        resolve_now(&c);
        CHECK(bj_result.raw_d20 >= 1 && bj_result.raw_d20 <= 20, "die %d",
              bj_result.raw_d20);
        ++face[bj_result.raw_d20];
        junk += bj_result.junk_glitched;
        same += bj_result.raw_d20 == last;
        last = bj_result.raw_d20;
    }
    for (i = 1; i <= 20; ++i) {
        CHECK(face[i] > 3000 && face[i] < 3560, "face %d came up %ld", i,
              face[i]);
    }
    CHECK(junk > 7700 && junk < 8700, "glitch rate %ld in 65536", junk);
    CHECK(same > 2800 && same < 3800, "neighbouring seeds repeat: %ld", same);
}

static void test_resolution(void)
{
    BitJumperConfig c = base_config();
    uint16_t mid, one, twenty;
    int raw;

    c.sec_level = 4;
    c.deck_cpu = 2;
    c.prog_tier = 3;
    c.van_scout_mod = 4;
    c.node_dc = 0;                       /* 10 + SEC */
    mid = seed_rolling(&c, 10);
    one = seed_rolling(&c, 1);
    twenty = seed_rolling(&c, 20);

    /* total = d20 + cpu + prog + wave + condition + van */
    c.prng_seed = mid;
    resolve_now(&c);
    raw = bj_result.raw_d20;
    CHECK(bj_result.wave_skill_bonus == -3, "wave %d",
          bj_result.wave_skill_bonus);
    CHECK(bj_result.total_roll == raw + 2 + 3 - 3 + 0 + 4 && bj_result.target_dc == 14 &&
          bj_result.cpu_bonus == 2 && bj_result.prog_tier == 3 &&
          bj_result.van_scout_mod == 4, "breakdown: %d vs %d",
          bj_result.total_roll, bj_result.target_dc);
    CHECK(raw == 10 && bj_result.total_roll == 16 &&
          bj_result.outcome_tier == BJ_OUT_SUCCESS &&
          bj_result.ram_discount_pct == 50 && !bj_result.blind_entry,
          "success: %d vs %d", bj_result.total_roll, bj_result.target_dc);

    c.node_dc = 16;                      /* meeting the DC is enough */
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_SUCCESS, "16 vs 16");
    c.node_dc = 17;
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_FAIL && bj_result.blind_entry &&
          !bj_result.ram_discount_pct, "16 vs 17: %d", bj_result.outcome_tier);
    c.node_dc = 16;
    c.deck_condition = BJ_COND_WORN;
    resolve_now(&c);
    CHECK(bj_result.condition_roll_mod == -1 && bj_result.total_roll == 15,
          "worn %d", bj_result.total_roll);
    c.deck_condition = BJ_COND_JUNK;
    resolve_now(&c);
    CHECK(bj_result.condition_roll_mod == -3 && bj_result.total_roll == 13,
          "junk %d", bj_result.total_roll);
    c.deck_condition = BJ_COND_MINT;

    c.context = BJ_CTX_LIVE_HACK;
    resolve_now(&c);
    CHECK(bj_result.target_dc == 17, "live DC %d", bj_result.target_dc);
    c.context = BJ_CTX_PRE_SCOUT;

    /* Natural 20 wins whatever the DC; natural 1 loses whatever the bonus. */
    c.prng_seed = twenty;
    c.node_dc = 40;
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_CRIT_ROOT &&
          bj_result.ram_discount_pct == 50, "nat 20");
    c.prng_seed = one;
    c.node_dc = 1;
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_FEEDBACK && bj_result.blind_entry &&
          !bj_result.entanglement_used, "nat 1: %d", bj_result.outcome_tier);

    /* No Entanglements turns a natural 1 back into an ordinary roll. */
    c.has_no_entanglements = 1;
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_SUCCESS && bj_result.entanglement_used &&
          !bj.cfg.has_no_entanglements, "intercept: %d", bj_result.outcome_tier);
    c.node_dc = 30;
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_FAIL && bj_result.entanglement_used,
          "intercepted 1 can still miss");
    c.prng_seed = mid;
    resolve_now(&c);
    CHECK(!bj_result.entanglement_used && bj.cfg.has_no_entanglements,
          "perk spent without a 1");
}

/* Run off the first pit so that the run is a wipeout. */
static void wipe_out(const BitJumperConfig *c)
{
    start_flat(c);
    bj.shield = 0;
    bj.segments[8] &= (uint8_t)~BJ_CELL_HIGH;
    idle(400);
    CHECK(bj_result.fail_reason == BJ_FAIL_DROPPED_0V, "no wipeout");
}

static void test_safe_trace(void)
{
    BitJumperConfig c, d;

    bit_jumper_default_config(&d);
    CHECK(d.safe_trace_installed == 1 && d.autorun_tier == 1, "defaults");

    c = base_config();
    wipe_out(&c);
    CHECK(bj_result.wave_skill_bonus == -3 && bj_result.trace_delta == 14,
          "bare wipeout: wave %d trace %d", bj_result.wave_skill_bonus,
          bj_result.trace_delta);
    c.safe_trace_installed = 1;
    wipe_out(&c);
    CHECK(bj_result.wave_skill_bonus == -1 && bj_result.trace_delta == 8,
          "SAFE_TRACE wipeout: wave %d trace %d", bj_result.wave_skill_bonus,
          bj_result.trace_delta);

    /* Jacking out is not a wipeout. */
    resolve_now(&c);
    CHECK(bj_result.wave_skill_bonus == -1 && bj_result.trace_delta == 0,
          "jack out trace %d", bj_result.trace_delta);
}

static void test_loadout(void)
{
    BitJumperConfig c = base_config();

    /* A T1 deck with only the dash loaded runs the dash. */
    c.daemon_slots[BJ_DMN_SLAM] = 0;
    c.daemon_slots[BJ_DMN_SLIP] = 0;
    start_flat(&c);
    CHECK(bj.daemon_mask == 4, "mask %d", bj.daemon_mask);
    bit_jumper_update(BJ_IN_DOWN);
    CHECK(!(bj.events & BJ_EV_SLAM), "unloaded daemon fired");
    bit_jumper_update(BJ_IN_RIGHT);
    CHECK(bj.events & BJ_EV_DASH, "loaded daemon did not fire");

    c.autorun_tier = 0;
    bit_jumper_init(&c);
    CHECK(!bit_jumper_autorun() && !bj_result.completed, "no macro installed");
}

static void test_paydata(void)
{
    BitJumperConfig c = base_config();

    c.sec_level = 7;
    c.contract_pay = 9000;
    c.node_dc = 40;
    c.prng_seed = seed_rolling(&c, 20);
    resolve_now(&c);
    CHECK(bj_result.bonus_nuyen == 2250, "nuyen %d", bj_result.bonus_nuyen);
    c.node_dc = 1;
    c.prng_seed = seed_rolling(&c, 12);
    resolve_now(&c);
    CHECK(!bj_result.bonus_nuyen, "paydata without a natural 20");

    /* A natural 1 costs trace, even after a clean jack-out. */
    c.node_dc = 1;
    c.prng_seed = seed_rolling(&c, 1);
    resolve_now(&c);
    CHECK(bj_result.outcome_tier == BJ_OUT_FEEDBACK &&
          bj_result.trace_delta == BJ_TRACE_FEEDBACK,
          "feedback trace %d", bj_result.trace_delta);
}

static void test_autorun(void)
{
    static const int cost[3] = { 8, 5, 2 };
    BitJumperConfig c = base_config();
    int t;

    for (t = 1; t <= 3; ++t) {
        c.autorun_tier = (uint8_t)t;
        bit_jumper_init(&c);
        CHECK(bit_jumper_autorun() == 1, "autorun refused");
        CHECK(bj_result.completed && bj_result.used_autorun && !bj_result.reached_bin &&
              bj_result.wave_skill_bonus == t &&
              bj_result.trace_delta == cost[t - 1] &&
              bj_result.total_roll == bj_result.raw_d20 + t &&
              (bj.events & BJ_EV_DONE),
              "v%d.0: wave %d trace %d", t, bj_result.wave_skill_bonus,
              bj_result.trace_delta);
        CHECK(!bit_jumper_autorun(), "ran twice");
    }
    bit_jumper_init(&c);
    bit_jumper_update(0);
    CHECK(!bit_jumper_autorun() && !bj_result.completed, "ran mid-run");

    /* A JUNK deck can still glitch on the way out. */
    c.deck_condition = BJ_COND_JUNK;
    for (t = 1; t < 2000; ++t) {
        c.prng_seed = (uint16_t)t;
        bit_jumper_init(&c);
        bit_jumper_autorun();
        CHECK(bj_result.trace_delta == 2 + 8 * bj_result.junk_glitched +
                  (bj_result.outcome_tier == BJ_OUT_FEEDBACK
                       ? BJ_TRACE_FEEDBACK : 0),
              "junk autorun trace %d", bj_result.trace_delta);
    }
}

/* A JUNK deck jams about one daemon press in eight, for 40 ticks. */
static void test_junk_jam(void)
{
    BitJumperConfig c = base_config();
    int t, i, jams = 0, fired = 0;

    for (t = 1; t <= 4000; ++t) {
        c.prng_seed = (uint16_t)t;
        c.deck_condition = BJ_COND_JUNK;
        start_flat(&c);
        bit_jumper_update(BJ_IN_DOWN);
        if (bj.events & BJ_EV_GLITCH) {
            ++jams;
            CHECK(!(bj.events & BJ_EV_SLAM) && bj.glitch_ticks == 40 &&
                  bj.daemon_cool[BJ_DMN_SLAM] == 40, "jam state");
            if (jams == 1) {
                for (i = 0; i < 39; ++i) {
                    bit_jumper_update(0);
                }
                CHECK(bj.daemon_cool[BJ_DMN_SLAM] == 1, "stall too short");
                bit_jumper_update(0);
                CHECK(!bj.daemon_cool[BJ_DMN_SLAM] && !bj.glitch_ticks,
                      "stall too long");
            }
        } else {
            fired += (bj.events & BJ_EV_SLAM) != 0;
        }
        c.deck_condition = BJ_COND_WORN;
        start_flat(&c);
        bit_jumper_update(BJ_IN_DOWN);
        CHECK(bj.events & BJ_EV_SLAM, "only JUNK jams");
    }
    CHECK(jams > 400 && jams < 600 && jams + fired == 4000, "jams %d of 4000",
          jams);
}

/* --- solvability: breadth-first search over the joystick ---------------- */

#define FRONT 4096            /* distinct states kept per tick */
#define SLOTS 16384

typedef struct {
    BitJumperState s;
    BitJumperResult r;
    uint32_t key;
    int score;
} Node;

static Node front_a[FRONT], front_b[FRONT];
static uint16_t slot[SLOTS];
static int peak_front, furthest, front_limit;

/* What makes two states worth telling apart. Coarse on purpose: merging too
 * much can only make the search miss a route, never invent one. */
static uint32_t state_key(void)
{
    uint32_t h = 2166136261u;
    int i;

#define MIX(v) h = (h ^ (uint32_t)(v)) * 16777619u
    MIX(bj.scroll_px >> 2);
    MIX(bj.y >> 10);
    MIX(bj.vy >> 8);
    MIX(bj.grounded);
    MIX(bj.coyote != 0);
    MIX(bj.slamming);
    MIX(bj.bouncing);
    MIX(bj.fuel >> 4);
    MIX(bj.prev_input & BJ_IN_UP);
    MIX(bj.dash_ticks != 0);
    MIX(bj.invuln_ticks != 0);
    MIX(bj.slip_ticks != 0);
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        MIX(bj.daemon_cool[i] != 0);
    }
    for (i = bj.next_cell; i < bj.next_cell + 12 && i < bj.cell_count; ++i) {
        MIX(bit_jumper_wall_height((uint8_t)i) + 4 * !!cell_high(i));
    }
    for (i = 0; i < BJ_MAX_ICE; ++i) {
        MIX(bj.ice[i].active ? 1 + bj.ice[i].hp : 0);
    }
#undef MIX
    return h;
}

static void keep(Node *next, int *count)
{
    uint32_t key = state_key();
    int score = bj.fuel;
    int i, at;

    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        score -= bj.daemon_cool[i] / 4;
    }
    for (at = key & (SLOTS - 1); slot[at]; at = (at + 1) & (SLOTS - 1)) {
        Node *n = &next[slot[at] - 1];

        if (n->key == key) {
            if (score > n->score) {
                n->s = bj;
                n->r = bj_result;
                n->score = score;
            }
            return;
        }
    }
    if (*count < front_limit) {
        Node *n = &next[*count];

        n->s = bj;
        n->r = bj_result;
        n->key = key;
        n->score = score;
        slot[at] = (uint16_t)++*count;
    }
}

/* Can the run that has just been set up reach the .BIN using the first
 * n_inputs inputs, keeping at most limit states? On success bj holds the
 * winning final state. */
static int search(int n_inputs, int limit)
{
    static const uint8_t inputs[] = {
        0, BJ_IN_UP, BJ_IN_FIRE, BJ_IN_UP | BJ_IN_FIRE, BJ_IN_DOWN,
        BJ_IN_LEFT, BJ_IN_RIGHT
    };
    Node *now = front_a, *next = front_b, *swap;
    int n = 1, m, i, k, tick;

    front_limit = limit;
    now[0].s = bj;
    now[0].r = bj_result;
    peak_front = 1;
    furthest = 0;
    for (tick = 0; tick < 4000 && n; ++tick) {
        m = 0;
        memset(slot, 0, sizeof slot);
        for (i = 0; i < n; ++i)
        for (k = 0; k < n_inputs; ++k) {
            int which = inputs[k] == BJ_IN_DOWN ? BJ_DMN_SLAM
                        : inputs[k] == BJ_IN_LEFT ? BJ_DMN_SLIP
                        : inputs[k] == BJ_IN_RIGHT ? BJ_DMN_DASH : -1;

            if (which >= 0 && (!(now[i].s.daemon_mask & (1 << which)) ||
                               now[i].s.daemon_cool[which] > 1)) {
                continue;
            }
            bj = now[i].s;
            bj_result = now[i].r;
            bit_jumper_update(inputs[k]);
            if (bj_result.completed) {
                if (bj_result.reached_bin) {
                    return 1;
                }
                continue;
            }
            if (bj.next_cell > furthest) {
                furthest = bj.next_cell;
            }
            keep(next, &m);
        }
        swap = now;
        now = next;
        next = swap;
        n = m;
        if (n > peak_front) {
            peak_front = n;
        }
    }
    return 0;
}

/* Weakest and strongest builds, without the shield, on every difficulty, and
 * on Easy with Latent Latency too: the slowest a run can be, so the shortest
 * jumps. */
static void test_solvable(void)
{
    BitJumperConfig c;
    static const char *const pace_name[BJ_PACE_COUNT + 1] = {
        "normal", "easy", "hard", "max", "lag"
    };
    int sec, seed, build, pace;
    int unsolved_total = 0;
    int needed_daemons = 0;
    int found;

    printf("solvability and run length (Sys-Op active from sec 3):\n");
    for (pace = 0; pace <= BJ_PACE_COUNT; ++pace)
    for (sec = 1; sec <= 10; ++sec) {
        int shortest = 100000, longest = 0, solved = 0, tried = 0;

        for (build = 0; build < 2; ++build)
        for (seed = 1; seed <= SEEDS; ++seed) {
            c = base_config();
            c.sec_level = (uint8_t)sec;
            c.pace = (uint8_t)pace;
            if (pace == BJ_PACE_COUNT) {
                c.pace = BJ_PACE_EASY;
                c.skill_flags = BJ_SKILL_LATENCY;
            }
            c.prng_seed = (uint16_t)(seed * 977);
            if (build) {
                c.deck_tier = 5;
                c.deck_cpu = 4;
                c.runner_ref = 6;
            }
            ++tried;
            /* Most runs fall to UP and FIRE alone, which is quick to prove.
             * The rest get the whole joystick and a much wider search. */
            bit_jumper_init(&c);
            bj.shield = 0;
            found = search(4, 512);
            if (!found) {
                bit_jumper_init(&c);
                bj.shield = 0;
                found = search(7, FRONT);
                needed_daemons += found;
            }
            if (found) {
                ++solved;
                if (bj.ticks < shortest) shortest = bj.ticks;
                if (bj.ticks > longest) longest = bj.ticks;
            } else {
                printf("    unsolved: sec %d seed %d build %d, cell %d/%d"
                       " (front %d)\n", sec, c.prng_seed, build, furthest,
                       bj.goal_cell, peak_front);
                if (++unsolved_total >= 6) {
                    CHECK(0, "too many impossible runs, stopping");
                    return;
                }
            }
        }
        printf("  %-6s sec %2d: %d/%d solvable, %.1f-%.1f s\n", pace_name[pace],
               sec, solved, tried, shortest / (double)BJ_TICK_HZ, longest / (double)BJ_TICK_HZ);
        CHECK(solved == tried, "sec %d has impossible runs", sec);
        CHECK(longest < 45 * BJ_TICK_HZ && shortest >= 12 * BJ_TICK_HZ,
              "sec %d run length out of range", sec);
        fflush(stdout);
    }
    printf("  runs that took the second, wider search: %d\n", needed_daemons);
}

int main(void)
{
    test_scaling();
    test_tracks();
    test_jump_and_thrust();
    test_no_walking_over_pits();
    test_no_flying_under_plateaus();
    test_moats_and_shield();
    test_attack_programs();
    test_daemons();
    test_ice();
    test_surge();
    test_sysop();
    test_scoring();
    test_dice();
    test_resolution();
    test_safe_trace();
    test_autorun();
    test_loadout();
    test_paydata();
    failures += test_audio();
    test_junk_jam();
    test_solvable();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all core tests passed\n");
    return 0;
}
