/*
 * Determinism check: the same inputs must give the same run on the PC and on
 * a 6502. Built twice (gcc, and cc65 for sim65); the two outputs are diffed.
 */
#include <stdio.h>

#include "bit_jumper_core.h"
#include "sid_audio.h"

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
        cfg.deck_condition = (uint8_t)(run % 3);
        cfg.prog_tier = (uint8_t)(run % 6);
        cfg.node_dc = (uint8_t)(run % 2 ? 0 : 12);
        cfg.van_scout_mod = (int8_t)(run % 5 - 2);
        cfg.has_no_entanglements = run & 1;
        cfg.safe_trace_installed = (run >> 1) & 1;
        cfg.autorun_tier = (uint8_t)(run % 3 + 1);
        cfg.daemon_slots[0] = 1;
        cfg.daemon_slots[1] = run != 4;
        cfg.daemon_slots[2] = 1;
        cfg.sid_track_id = (uint8_t)(run % BJ_SID_COUNT);
        cfg.runner_ref = (uint8_t)(run % 6 + 1);
        cfg.skill_flags = (uint8_t)(run % 8);
        cfg.heat_pct = (uint8_t)(run * 11);
        cfg.attack_program = (uint8_t)(run % 3);
        cfg.pace = (uint8_t)(run % BJ_PACE_COUNT);
        cfg.prng_seed = (uint16_t)(0x1111u * run);
        bit_jumper_init(&cfg);
        sid_audio_init(cfg.sid_track_id);

        hash = 0;
        casts = 0;
        for (i = 0; i < BJ_MAX_CELLS; ++i) {
            mix(bj.segments[i]);
        }
        bit_jumper_erect_firewall(14, 2);
        bit_jumper_erect_firewall(20, 1);

        for (t = 0; t < 1500 && !bj_result.completed; ++t) {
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
            sid_audio_events(bj.events);
            sid_audio_tick((uint8_t)((bj.surge_ticks ? SID_FLAG_SURGE : 0) |
                                     (bj.slip_ticks ? SID_FLAG_SLIP : 0) |
                                     (bj.thrusting ? SID_FLAG_THRUST : 0)));
            for (i = 0; i < SID_REG_COUNT; ++i) {
                mix(sid_regs[i]);
            }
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
               (unsigned)bj_result.ice_kills, (unsigned)hash);
        printf("  d20 %u total %d vs %u outcome %u trace %u glitch %u\n",
               (unsigned)bj_result.raw_d20, (int)bj_result.total_roll,
               (unsigned)bj_result.target_dc, (unsigned)bj_result.outcome_tier,
               (unsigned)bj_result.trace_delta,
               (unsigned)bj_result.junk_glitched);
    }
    /* Twice round the theme, with effects cutting across its drums. */
    hash = 0;
    sid_audio_init(SID_TRACK_COBALT);
    for (t = 0; t < 2 * SID_COBALT_LOOP * 7; ++t) {
        if (t % 97 == 0) {
            sid_audio_sfx((uint8_t)(t % (SID_SFX_COUNT - 1) + 1));
        }
        sid_audio_tick(0);
        for (i = 0; i < SID_REG_COUNT; ++i) {
            mix(sid_regs[i]);
        }
    }
    printf("theme x2: hash %u\n", (unsigned)hash);
    hash = 0;
    sid_audio_init(BJ_SID_HANDSHAKE);
    for (t = 0; t < 2 * SID_SHAKE_LOOP * 6; ++t) {
        if (t % 89 == 0) {
            sid_audio_sfx((uint8_t)(t % (SID_SFX_COUNT - 1) + 1));
        }
        sid_audio_tick(0);
        for (i = 0; i < SID_REG_COUNT; ++i) {
            mix(sid_regs[i]);
        }
    }
    printf("handshake x2: hash %u\n", (unsigned)hash);
    /* AUTORUN and the dice over many seeds. */
    hash = 0;
    cfg.deck_condition = BJ_COND_JUNK;
    for (t = 0; t < 200; ++t) {
        cfg.prng_seed = t;
        bit_jumper_init(&cfg);
        bit_jumper_autorun();
        mix((uint16_t)(bj_result.raw_d20 + (bj_result.outcome_tier << 8)));
        mix((uint16_t)((uint8_t)bj_result.total_roll +
                       (bj_result.trace_delta << 8)));
    }
    printf("autorun x200: hash %u\n", (unsigned)hash);
    return 0;
}
