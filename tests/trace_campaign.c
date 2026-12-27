/* Play a scripted campaign and print its save, for comparing PC and 6502. */
#include <stdio.h>

#include "campaign.h"

static Campaign c;
static uint8_t buf[CAM_SAVE_MAX];

int main(void)
{
    static BitJumperConfig cfg;
    uint8_t job, sec;
    uint16_t len, i;

    campaign_new(&c, "KASUMI", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 64);
    campaign_hire(&c, "VEX", 1);
    campaign_hire(&c, "MOTH", 2);
    for (job = 0; job < 12; ++job) {
        sec = (uint8_t)(job % 10 + 1);
        campaign_hack_config(&c, &cfg, job & 1, sec,
                             (uint16_t)(1200u + job * 700u));
        bit_jumper_init(&cfg);
        bit_jumper_autorun();
        campaign_apply_hack(&c, &bj_result);
        campaign_contract_won(&c, sec);
        campaign_trust_won(&c, (uint8_t)(job % CAM_BROKERS));
        campaign_story_begin(&c);
        campaign_story_part_won(&c, CAM_ARC_PARTS);
        printf("job %d d20 %d trace %d nuyen %lu\n", job, bj_result.raw_d20,
               c.trace, (unsigned long)c.nuyen);
    }
    for (i = 0; i < 40; ++i) {
        c.world = (uint16_t)(i * 1637u);
        printf("cyber %u %u %u\n", campaign_cyber(&c, "KESTREL", 2),
               campaign_cyber(&c, "TANK", 3), campaign_cyber(&c, "MOTH", 5));
    }
    c.world = 64 ^ 0x5D1Cu;
    len = campaign_save(&c, buf, sizeof buf);
    printf("save %u:", len);
    for (i = 0; i < len; ++i) {
        printf(" %u", buf[i]);
    }
    printf("\nreload %d\n", campaign_load(&c, buf, len));
    return 0;
}
