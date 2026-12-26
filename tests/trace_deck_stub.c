/* The deck, stood in for. The mission trace does not fit a 64K machine with
 * the real minigame in it, and the minigame has its own comparison
 * (bit_jumper, make check6502). These results only have to vary, and to be the
 * same on both machines. */
#include <string.h>

#include "bit_jumper_core.h"

BitJumperResult bj_result;

static uint8_t runs;
static uint8_t dash;

void bit_jumper_default_config(BitJumperConfig *cfg)
{
    memset(cfg, 0, sizeof *cfg);
}

void bit_jumper_init(const BitJumperConfig *cfg)
{
    dash = cfg->dash;
}

uint8_t bit_jumper_autorun(void)
{
    static const uint8_t tier[4] = {
        BJ_OUT_SUCCESS, BJ_OUT_FAIL, BJ_OUT_CRIT_ROOT, BJ_OUT_FEEDBACK
    };
    uint8_t n = runs++;

    memset(&bj_result, 0, sizeof bj_result);
    bj_result.completed = 1;
    bj_result.used_autorun = 1;
    bj_result.outcome_tier = tier[n & 3];
    bj_result.raw_d20 = (uint8_t)(1 + (n * 7) % 20);
    bj_result.wave_skill_bonus = (int8_t)(n % 6);
    bj_result.ram_discount_pct = bj_result.outcome_tier >= BJ_OUT_SUCCESS
                                     ? 50 : 0;
    bj_result.trace_delta = (uint8_t)(n * 3 % 16);
    bj_result.bonus_nuyen = bj_result.outcome_tier == BJ_OUT_CRIT_ROOT
                                ? 500 : 0;
    bj_result.reach = dash ? (uint8_t)(n * 35 % 101) : 0;
    return bj_result.outcome_tier;
}
