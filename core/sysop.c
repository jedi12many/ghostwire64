/* Where a mission meets the Sys-Op fight: the deck, made into a fighter. Apart
 * from mission.c, which keeps the score and needs none of duel.c. */
#include "mission.h"

void mission_duel_config(const Mission *m, Campaign *c, DuelConfig *cfg)
{
    static BitJumperConfig deck;

    mission_hack_config(m, c, &deck, BJ_CTX_LIVE_HACK);
    duel_config(cfg, &deck, (uint8_t)(m->sysop - 1), m->ram_max,
                c->job.data);
}

uint8_t mission_duel_odds(const Campaign *c, uint8_t sysop, uint8_t sec,
                          uint8_t marks)
{
    static BitJumperConfig deck;
    static DuelConfig cfg;

    campaign_deck_config(c, &deck, BJ_CTX_LIVE_HACK, sec, 0);
    duel_config(&cfg, &deck, (uint8_t)(sysop - 1), campaign_ram(c), marks);
    return duel_odds(&cfg);
}
