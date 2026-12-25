/* Host-side tests for the Bit Jumper core. Run with: make test */
#include <stdio.h>
#include <string.h>

#include "bit_jumper_core.h"

static int failures;

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            ++failures;                                           \
            printf("FAIL line %d: ", __LINE__);                   \
            printf(__VA_ARGS__);                                  \
            printf("\n");                                         \
        }                                                         \
    } while (0)

static BitJumperConfig base_config(void)
{
    BitJumperConfig c;

    memset(&c, 0, sizeof c);
    c.sec_level = 1;
    c.deck_tier = 1;
    c.runner_ref = 1;
    c.prng_seed = 0x1234;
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

static void idle(int ticks)
{
    while (ticks-- > 0 && !bj_result.done) {
        bit_jumper_update(0);
    }
}

static void test_scaling(void)
{
    static const int cooldown[5] = { 21, 17, 13, 10, 7 };
    BitJumperConfig c = base_config();
    int t;

    for (t = 1; t <= 5; ++t) {
        c.deck_tier = (uint8_t)t;
        bit_jumper_init(&c);
        CHECK(bj.cooldown_max == cooldown[t - 1], "T%d cooldown %d", t,
              bj.cooldown_max);
        CHECK(bj.shield == (t >= 3), "T%d shield %d", t, bj.shield);
        CHECK(bj.air_hops_max == (t >= 3), "T%d hops", t);
    }

    c.deck_cpu = 3;
    c.deck_cond = BJ_COND_WORN;
    bit_jumper_init(&c);
    CHECK(bj.eff_cpu == 2, "worn cpu %d", bj.eff_cpu);
    c.deck_cond = BJ_COND_JUNK;
    bit_jumper_init(&c);
    CHECK(bj.eff_cpu == 1 && !bj.shield, "junk cpu %d", bj.eff_cpu);
    c.deck_cpu = 1;
    bit_jumper_init(&c);
    CHECK(bj.eff_cpu == 0, "junk cpu clamps at 0");

    c = base_config();
    c.skill_flags = BJ_SKILL_RIG_JOCKEY;
    bit_jumper_init(&c);
    CHECK(bj.air_hops_max == 1, "rig-jockey gives T1 a hop");

    c = base_config();
    c.sec_level = 10;
    c.heat_pct = 100;
    bit_jumper_init(&c);
    CHECK(bj.scroll_spd == 624, "pre-scout ignores heat: %d", bj.scroll_spd);
    c.context = BJ_CTX_LIVE_HACK;
    bit_jumper_init(&c);
    CHECK(bj.scroll_spd == 674, "live heat speed: %d", bj.scroll_spd);
}

static void test_tracks(void)
{
    BitJumperConfig c = base_config();
    int sec, seed, i, run, skill;

    for (skill = 0; skill < 2; ++skill)
    for (sec = 1; sec <= 10; ++sec)
    for (seed = 1; seed <= 500; ++seed) {
        c.sec_level = (uint8_t)sec;
        c.prng_seed = (uint16_t)(seed * 131);
        c.skill_flags = skill ? BJ_SKILL_CARRIER_STAB : 0;
        bit_jumper_init(&c);
        CHECK(bj.cell_count == 96 + (sec - 1) * 16, "length %d",
              bj.cell_count);
        CHECK(bj.segments[bj.goal_cell] & BJ_CELL_BIN, "no .BIN");
        for (i = 0; i < 10; ++i) {
            CHECK(cell_high(i), "runway gap sec %d seed %d", sec, seed);
        }
        for (i = bj.goal_cell - 2; i < bj.cell_count; ++i) {
            CHECK(cell_high(i), "pit at the .BIN sec %d seed %d", sec, seed);
        }
        for (i = 0, run = 0; i < bj.cell_count; ++i) {
            run = cell_high(i) ? 0 : run + 1;
            CHECK(run <= 2, "pit wider than 2: sec %d seed %d", sec, seed);
        }
        for (i = bj.cell_count; i < BJ_MAX_CELLS; ++i) {
            CHECK(bj.segments[i] == 0, "data past the end");
        }
        if (failures) {
            return;
        }
    }
}

/* Peak rise in pixels for a held jump, hopping at the apex if allowed. */
static int measure_apex(const BitJumperConfig *c, int use_hops)
{
    int top, t, feet;
    int release = 0;

    bit_jumper_init(c);
    flatten();
    bit_jumper_update(0);
    top = BJ_Y_HIGH;
    for (t = 0; t < 200; ++t) {
        uint8_t in = BJ_IN_JUMP;

        if (use_hops && !bj.grounded && bj.vy >= 0 && bj.air_hops &&
            !release) {
            in = 0;               /* let go so the next press is an edge */
            release = 1;
        } else {
            release = 0;
        }
        bit_jumper_update(in);
        feet = bj.y >> 8;
        if (feet < top) {
            top = feet;
        }
        CHECK(feet - BJ_SPRITE_H >= 0, "sprite left the pane");
        if (bj.grounded && t > 3) {
            break;
        }
    }
    return BJ_Y_HIGH - top;
}

static void test_jumps(void)
{
    BitJumperConfig c = base_config();
    int t;

    printf("jump apex in px (headroom is %d):\n", BJ_Y_HIGH - BJ_SPRITE_H);
    for (t = 1; t <= 5; ++t) {
        int low, high, hop;

        c.deck_tier = (uint8_t)t;
        c.runner_ref = 1;
        c.skill_flags = 0;
        low = measure_apex(&c, 0);
        c.runner_ref = 6;
        high = measure_apex(&c, 0);
        c.skill_flags = BJ_SKILL_RIG_JOCKEY;
        hop = measure_apex(&c, 1);
        printf("  T%d  REF1 %d  REF6 %d  REF6+all hops %d\n", t, low, high,
               hop);
        CHECK(low >= 18, "T%d jump too small", t);
    }
}

static void test_pits_and_shield(void)
{
    BitJumperConfig c = base_config();
    int i;

    bit_jumper_init(&c);
    flatten();
    bj.segments[6] &= (uint8_t)~BJ_CELL_HIGH;
    idle(400);
    CHECK(bj_result.done && bj_result.fail_reason == BJ_FAIL_DROPPED_0V,
          "walking into a pit should drop, got %d", bj_result.fail_reason);
    CHECK(bj_result.wave_skill_bonus == -3, "early death bonus %d",
          bj_result.wave_skill_bonus);

    c.deck_tier = 3;
    bit_jumper_init(&c);
    flatten();
    bj.segments[6] &= (uint8_t)~BJ_CELL_HIGH;
    idle(120);
    CHECK(!bj_result.done && !bj.shield && bj.grounded,
          "shield should bounce out: done %d shield %d grounded %d",
          bj_result.done, bj.shield, bj.grounded);
    for (i = bj.next_cell + 6; i < bj.next_cell + 8; ++i) {
        bj.segments[i] &= (uint8_t)~BJ_CELL_HIGH;
    }
    idle(400);
    CHECK(bj_result.fail_reason == BJ_FAIL_DROPPED_0V,
          "second pit should drop");
}

/* Every speed, every starting phase: a pit you do not jump must drop you. */
static void test_no_walking_over_pits(void)
{
    BitJumperConfig c = base_config();
    int sec, cell, heat;

    for (sec = 1; sec <= 10; ++sec)
    for (heat = 0; heat <= 100; heat += 100)
    for (cell = 6; cell < 40; ++cell) {
        c.sec_level = (uint8_t)sec;
        c.context = BJ_CTX_LIVE_HACK;
        c.heat_pct = (uint8_t)heat;
        bit_jumper_init(&c);
        flatten();
        bj.segments[cell] &= (uint8_t)~BJ_CELL_HIGH;
        idle(600);
        CHECK(bj_result.fail_reason == BJ_FAIL_DROPPED_0V,
              "walked over pit: sec %d heat %d cell %d", sec, heat, cell);
        if (failures) {
            return;
        }
    }
}

static void test_walls_and_bolts(void)
{
    BitJumperConfig c = base_config();
    int t;

    bit_jumper_init(&c);
    flatten();
    CHECK(bit_jumper_erect_firewall(8), "erect failed");
    CHECK(!bit_jumper_erect_firewall(8), "double wall accepted");
    idle(300);
    CHECK(bj_result.fail_reason == BJ_FAIL_HIT_WALL, "wall: %d",
          bj_result.fail_reason);

    c.deck_tier = 3;
    bit_jumper_init(&c);
    flatten();
    bit_jumper_erect_firewall(8);
    idle(150);
    CHECK(!bj_result.done && !bj.shield && !(bj.segments[8] & BJ_CELL_WALL),
          "shield should eat the wall");

    c.deck_tier = 1;
    bit_jumper_init(&c);
    flatten();
    bit_jumper_erect_firewall(10);
    bit_jumper_update(0);
    bit_jumper_update(BJ_IN_FIRE);
    CHECK(bj.bolts[0].active, "no bolt");
    idle(300);
    CHECK(!(bj.segments[10] & BJ_CELL_WALL), "bolt missed the wall");
    CHECK(!bj_result.done || bj_result.reached_bin, "died after shooting");

    /* At least one jump timing clears a firewall without shooting it. */
    {
        int cleared = 0;

        for (t = 0; t < 80 && !cleared; ++t) {
            int k;

            bit_jumper_init(&c);
            flatten();
            bit_jumper_erect_firewall(10);
            bit_jumper_update(0);
            idle(t);
            for (k = 0; k < 40 && !bj_result.done; ++k) {
                bit_jumper_update(BJ_IN_JUMP);
            }
            idle(60);
            cleared = !bj_result.done &&
                      bj.scroll_px + BJ_BODY_X0 > 11 * BJ_CELL_W;
        }
        CHECK(cleared, "T1 cannot jump a firewall");
    }
}

static void test_blaster_limits(void)
{
    BitJumperConfig c = base_config();
    int t, shots = 0;

    c.deck_tier = 5;
    c.runner_ref = 6;
    bit_jumper_init(&c);
    flatten();
    for (t = 0; t < 200; ++t) {
        bit_jumper_update(t & 1 ? BJ_IN_FIRE : 0);
        CHECK(bj.bolts[0].x < 250 && bj.bolts[1].x < 250, "bolt wrapped");
        if (bj.events & BJ_EV_SHOT) {
            ++shots;
        }
    }
    CHECK(shots > 5 && shots <= 100, "shots %d", shots);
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
        CHECK(bj_result.done && bj_result.fail_reason == BJ_FAIL_JACKED_OUT,
              "jack out");
        CHECK(bj_result.wave_skill_bonus == want, "bonus at %d%%: %d", pct,
              bj_result.wave_skill_bonus);
    }

    bit_jumper_init(&c);
    flatten();
    idle(5000);
    CHECK(bj_result.reached_bin && bj_result.wave_skill_bonus == 5 &&
          bj_result.pulses_crossed == bj_result.total_pulses, "capture");
}

/* --- solvability: depth-first search over ground jumps ------------------ */

static uint8_t seen[8192];

static int search(void)
{
    static const int holds[] = { 0, 2, 6, 12, 40 };
    BitJumperState save_state;
    BitJumperResult save_result;
    int i, t;

    if (bj_result.done) {
        return bj_result.reached_bin;
    }
    if (bj.grounded) {
        if (seen[bj.scroll_px]) {
            return 0;
        }
        seen[bj.scroll_px] = 1;
    }
    save_state = bj;
    save_result = bj_result;
    for (i = 0; i < 5; ++i) {
        bj = save_state;
        bj_result = save_result;
        if (holds[i] == 0) {
            bit_jumper_update(0);
        } else {
            for (t = 0; t < 200 && !bj_result.done; ++t) {
                bit_jumper_update(t < holds[i] ? BJ_IN_JUMP : 0);
                if (bj.grounded && t > 0) {
                    break;
                }
            }
            if (!bj_result.done) {
                bit_jumper_update(0);
            }
        }
        if (search()) {
            return 1;
        }
    }
    return 0;
}

/* Weakest and strongest builds, no shield help, no air hops. */
static void test_solvable(void)
{
    BitJumperConfig c;
    int sec, seed, build;

    printf("solvability and run length:\n");
    for (sec = 1; sec <= 10; ++sec) {
        int shortest = 100000, longest = 0, solved = 0, tried = 0;

        for (build = 0; build < 2; ++build)
        for (seed = 1; seed <= 40; ++seed) {
            c = base_config();
            c.sec_level = (uint8_t)sec;
            c.prng_seed = (uint16_t)(seed * 977);
            if (build) {
                c.deck_tier = 5;
                c.deck_cpu = 4;
                c.runner_ref = 6;
            }
            bit_jumper_init(&c);
            bj.shield = 0;
            memset(seen, 0, sizeof seen);
            ++tried;
            if (search()) {
                ++solved;
                if (bj.ticks < shortest) shortest = bj.ticks;
                if (bj.ticks > longest) longest = bj.ticks;
            } else {
                printf("    unsolved: sec %d seed %d build %d\n", sec,
                       c.prng_seed, build);
            }
        }
        printf("  sec %2d: %d/%d solvable, %.1f-%.1f s\n", sec, solved, tried,
               shortest / (double)BJ_TICK_HZ, longest / (double)BJ_TICK_HZ);
        CHECK(solved == tried, "sec %d has impossible tracks", sec);
        CHECK(shortest >= 15 * BJ_TICK_HZ && longest <= 35 * BJ_TICK_HZ,
              "sec %d run length out of 15-35 s", sec);
    }
}

int main(void)
{
    test_scaling();
    test_tracks();
    test_jumps();
    test_pits_and_shield();
    test_no_walking_over_pits();
    test_walls_and_bolts();
    test_blaster_limits();
    test_scoring();
    test_solvable();
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all core tests passed\n");
    return 0;
}
