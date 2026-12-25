/* Hash generated contracts, field by field, for comparing PC and 6502 runs. */
#include <stdio.h>

#include "procgen.h"

static uint16_t hash;

static void mix(uint16_t v)
{
    hash = (uint16_t)((uint16_t)(hash * 33u) ^ v);
}

int main(void)
{
    static MissionDef m;
    uint8_t corp, sec, seed, r, i;

    for (corp = 0; corp < CORP_COUNT; ++corp) {
        for (sec = 1; sec <= PG_MAX_SEC; ++sec) {
            hash = 0;
            for (seed = 0; seed < 8; ++seed) {
                procgen_generate_mission(&m, corp, sec,
                                         (uint16_t)(seed * 4099u));
                mix(m.objective_type);
                mix(m.room_count);
                mix(m.base_pay);
                mix(m.vault_bonus);
                mix(m.loot_drop_type);
                mix(m.loot_item_id);
                for (r = 0; r < PG_MAX_ROOMS; ++r) {
                    mix(m.rooms[r].enemy_count);
                    mix(m.rooms[r].turret_hp);
                    mix(m.rooms[r].has_vault_cpu);
                    for (i = 0; i < PG_MAX_ENEMIES; ++i) {
                        mix(m.rooms[r].enemies[i].archetype_id);
                        mix(m.rooms[r].enemies[i].hp);
                        mix(m.rooms[r].enemies[i].dmg);
                    }
                }
            }
            printf("corp %d sec %d hash %u\n", corp, sec, hash);
        }
    }
    return 0;
}
