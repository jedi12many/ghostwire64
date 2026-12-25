/* Print ten sample contracts, one per security level.
 * Usage: contracts [seed] */
#include <stdio.h>
#include <stdlib.h>

#include "procgen.h"

static const char *corp_name[CORP_COUNT] = {
    "KUROGANE HEAVY", "AETHER-SYNTH", "VANGUARD BIO-ARMS", "OMNI-BANK GLOBAL"
};
static const char *objective_name[OBJ_COUNT] = {
    "DATA SIPHON", "SERVER SABOTAGE", "ASSET HEIST", "VIP EXTRACT"
};
static const char *gear_name[GEAR_KINDS] = { "weapon", "armor", "cyberdeck" };
static const char *cond_name[3] = { "MINT", "WORN", "JUNK" };
static const char *rom_name[ROM_END] = {
    "", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID", "IFF_FLIP.EXE",
    "OPTIC_GLITCH.SYS", "SERVO_LOCK.BIN", "GROUND_SLAM.EXE", "CLOCK_SLIP.DAT",
    "PHASE_DASH.SYS"
};

int main(int argc, char **argv)
{
    static MissionDef m;
    unsigned seed = argc > 1 ? (unsigned)strtoul(argv[1], 0, 0) : 64;
    int sec, r, i;

    for (sec = PG_MIN_SEC; sec <= PG_MAX_SEC; ++sec) {
        /* Walk the corps so that each shows up. */
        procgen_generate_mission(&m, (uint8_t)((sec - 1) % CORP_COUNT),
                                 (uint8_t)sec, (uint16_t)(seed + sec));
        printf("SEC %-2d  %s: %s   pay %u + vault %u\n", sec,
               corp_name[m.corp_id], objective_name[m.objective_type],
               m.base_pay, m.vault_bonus);
        for (r = 0; r < m.room_count; ++r) {
            const MissionRoom *room = &m.rooms[r];

            printf("  room %d: ", r + 1);
            for (i = 0; i < room->enemy_count; ++i) {
                printf("%s%s", i ? ", " : "",
                       CORP_ENEMY_TABLE[room->enemies[i].archetype_id].name);
            }
            if (room->has_turret) {
                printf("  + turret %d HP", room->turret_hp);
            }
            printf("%s\n", room->has_vault_cpu ? "  [CPU]" : "");
        }
        if (m.loot_drop_type == LOOT_GEAR) {
            printf("  loot: T%d %s %s\n", PG_GEAR_TIER(m.loot_item_id),
                   cond_name[PG_GEAR_COND(m.loot_item_id)],
                   gear_name[PG_GEAR_KIND(m.loot_item_id)]);
        } else if (m.loot_drop_type == LOOT_ROM) {
            printf("  loot: %s\n", rom_name[m.loot_item_id]);
        } else {
            printf("  loot: paydata, %u\n", m.vault_bonus);
        }
    }
    return 0;
}
