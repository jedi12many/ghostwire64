/*
 * Determinism check: the same inputs must give the same run on the PC and on
 * a 6502. Built twice (gcc, and cc65 for sim65); the two outputs are diffed.
 */
#include <stdio.h>

#include "bit_jumper_core.h"

static BitJumperConfig cfg;
static uint16_t hash;
static uint16_t casts;

static void mix(uint16_t v)
{
    hash = (uint16_t)((hash << 5) + (hash >> 11) + hash + v);
}

int main(void)
{
    uint8_t run;
    uint8_t in;
    uint16_t t;
    uint16_t i;

    for (run = 0; run < 10; ++run) {
        cfg.context = run & 1;
        cfg.sec_level = (uint8_t)(run + 1);
        cfg.deck_tier = (uint8_t)(run % 5 + 1);
        cfg.deck_cpu = (uint8_t)(run % 5);
        cfg.deck_cond = (uint8_t)(run % 3);
        cfg.runner_ref = (uint8_t)(run % 6 + 1);
        cfg.skill_flags = (uint8_t)(run % 4);
        cfg.heat_pct = (uint8_t)(run * 11);
        cfg.attack_program = (uint8_t)(run % 3);
        cfg.prng_seed = (uint16_t)(0x1111u * run);
        bit_jumper_init(&cfg);

        hash = 0;
        casts = 0;
        for (i = 0; i < BJ_MAX_CELLS; ++i) {
            mix(bj.segments[i]);
        }
        bit_jumper_erect_firewall(14, 2);
        bit_jumper_erect_firewall(20, 1);

        for (t = 0; t < 1500 && !bj_result.done; ++t) {
            /* A shield that never runs out keeps alternate runs going the
             * distance, so every Sys-Op program gets exercised. */
            if (run & 1) {
                bj.shield = 1;
            }
            in = 0;
            if (t % 37 < 14) {
                in |= BJ_IN_UP;
            }
            if (t % 7 == 3) {
                in |= BJ_IN_FIRE;
            }
            if (t % 211 == 60) {
                in |= BJ_IN_DOWN;
            }
            if (t % 317 == 100) {
                in |= BJ_IN_LEFT;
            }
            if (t % 263 == 140) {
                in |= BJ_IN_RIGHT;
            }
            bit_jumper_update(in);
            mix((uint16_t)bj.y);
            mix((uint16_t)bj.vy);
            mix(bj.scroll_px);
            mix((uint16_t)(bj.fuel + (bj.speed << 8)));
            mix((uint16_t)(bj.bolts[0].x + (bj.bolts[1].x << 8)));
            mix(bj.events);
            for (i = 0; i < BJ_MAX_ICE; ++i) {
                if (bj.ice[i].active) {
                    mix((uint16_t)(bj.ice[i].x + (bj.ice[i].y << 8)));
                    mix(bj.ice[i].hp);
                }
            }
            if (bj.events & BJ_EV_SYSOP) {
                ++casts;
                mix((uint16_t)(bj.sys_action + (bj.sys_cell << 8)));
            }
        }
        for (i = 0; i < BJ_MAX_CELLS; ++i) {
            mix(bj.segments[i]);
        }
        printf("run %u: ticks %u fail %u bonus %d pulses %u/%u casts %u "
               "ice %u hash %u\n",
               (unsigned)run, (unsigned)bj.ticks,
               (unsigned)bj_result.fail_reason,
               (int)bj_result.wave_skill_bonus,
               (unsigned)bj_result.pulses_crossed,
               (unsigned)bj_result.total_pulses, (unsigned)casts,
               (unsigned)bj_result.ice_purged, (unsigned)hash);
    }
    return 0;
}
