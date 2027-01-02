/* Prints the hub's daily dice, to compare the PC build with the 6502 one. */
#include <stdio.h>

#include "hub.h"

int main(void)
{
    static Campaign c;
    static Offer o;
    static Recruit r;
    uint8_t day, i;

    campaign_new(&c, "TRACE", BJ_SKILL_CARRIER_STAB, DIFF_HARD, 0xBEEF);
    c.cred = 100;
    c.netrunner.level = CAM_FINALE_LEVEL;
    c.trust[0] = 9;
    for (day = 0; day < 20; ++day) {
        c.story_done = day / 5;            /* open the districts in turn */
        for (i = 0; i < HUB_OFFERS; ++i) {
            if (!hub_offer(&c, i, &o)) {
                printf("-\n");
                continue;
            }
            printf("%u %u %u %u %u %u\n", o.fixer, o.corp, o.sec, o.seed,
                   hub_pay(&c, o.fixer, o.sec), (unsigned)c.day);
        }
        for (i = 0; i < HUB_RECRUITS; ++i) {
            hub_recruit(&c, i, &r);
            printf("%s %u\n", r.name, r.level);
        }
        for (i = 0; i < HUB_DRIVERS; ++i) {
            Driver d;

            hub_driver(&c, i, &d);
            printf("%s %u %u %u\n", d.name, d.level, d.traits, d.hidden);
        }
        hub_next_day(&c);
    }
    for (day = 0; day < 5; ++day) {        /* the warning, for all crews */
        c.squad[day % CAM_SQUAD_MAX].level = (uint8_t)(day + 1);
        c.squad[day % CAM_SQUAD_MAX].weapon =
            PG_GEAR(GEAR_WEAPON, 5 - day, day % 3);
        c.squad[day % CAM_SQUAD_MAX].armor =
            PG_GEAR(GEAR_ARMOR, day + 1, BJ_COND_MINT);
        c.deck.roms |= (uint16_t)(day > 1 ? 1u << ROM_OPTIC_GLITCH : 0);
        c.items[ITEM_EMP] = day;
        for (i = 0; i < 80; ++i) {
            c.difficulty = i / 20;
            printf("%u", hub_risk(&c, (uint8_t)(i % 10 + 1),
                                  (uint8_t)(i / 10 % 2)));
        }
        printf("\n");
    }
    hub_story_offer(&c, &o);
    printf("story %u %u %u\n", o.story, o.sec, o.seed);
    printf("gear %lu %lu\n",
           (unsigned long)hub_gear_price(PG_GEAR(GEAR_DECK, 5, 0)),
           (unsigned long)hub_gear_price(PG_GEAR(GEAR_ARMOR, 4, 2)));
    return 0;
}
