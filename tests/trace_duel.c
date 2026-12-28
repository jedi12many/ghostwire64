/* A round with each Sys-Op, brain against brain, to compare the PC build with
 * the 6502 one. */
#include <stdio.h>
#include <string.h>

#include "duel.h"

static void show(void)
{
    static uint8_t i;

    printf("%u:", du.ticks);
    for (i = 0; i < 2; ++i) {
        printf(" %d.%d.%u.%u.%u.%u", du.f[i].x, du.f[i].y, du.f[i].move,
               du.f[i].t, du.f[i].hp, du.f[i].power);
    }
    for (i = 0; i < DU_BOLTS; ++i) {
        printf(" %u.%d", du.bolt[i].kind, du.bolt[i].kind ? du.bolt[i].x : 0);
    }
    printf(" %u %u\n", du.events, du.dice);
}

int main(void)
{
    static BitJumperConfig deck;
    static DuelConfig cfg;
    uint8_t style;
    uint16_t n;

    for (style = 0; style < DS_COUNT; ++style) {
        memset(&deck, 0, sizeof deck);
        deck.deck_tier = (uint8_t)(1 + style);
        deck.deck_cpu = style;
        deck.prog_tier = 2;
        deck.sec_level = (uint8_t)(2 + 2 * style);
        deck.attack_program = (uint8_t)(style % BJ_ATK_COUNT);
        deck.autorun_tier = (uint8_t)(1 + style % 3);
        deck.daemon_slots[0] = deck.daemon_slots[1] = deck.daemon_slots[2] = 1;
        deck.deck_condition = (uint8_t)(style % 3);
        deck.prng_seed = (uint16_t)(977u * style + 31u);
        duel_config(&cfg, &deck, style, (uint8_t)(8 + 6 * style), style);
        printf("%u: %u %u %u %u %u %u odds %u\n", style, cfg.hp[0], cfg.hp[1],
               cfg.dmg[0], cfg.dmg[1], cfg.skill, cfg.kit, duel_odds(&cfg));
        duel_init(&cfg);
        duel_autorun(1);
        for (n = 0; !du.over && n < 4000; ++n) {
            duel_update(0);
            if (du.events || !(n & 31)) {
                show();
            }
        }
        printf("won by %u\n", du.winner);
    }
    return 0;
}
