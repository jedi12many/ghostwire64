/* Tests for the mission generator: every corp and level, many seeds. */
#include <stdio.h>
#include <string.h>

#include "procgen.h"

#define SEEDS 3000

static int failures;

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            if (++failures <= 20) {                               \
                printf("FAIL line %d: ", __LINE__);               \
                printf(__VA_ARGS__);                              \
                printf("\n");                                     \
            }                                                     \
        }                                                         \
    } while (0)

/* Section 6.1 of the bible, restated here on purpose. */
static const int rooms[10]  = { 2, 2, 3, 3, 3, 3, 3, 4, 4, 4 };
static const int lo[10]     = { 2, 2, 2, 3, 3, 3, 4, 4, 4, 4 };
static const int hi[10]     = { 2, 3, 3, 3, 4, 4, 4, 4, 4, 4 };
static const int turret[10] = { 0, 25, 35, 50, 60, 70, 80, 85, 90, 100 };
static const int pay[10]    = { 1200, 1800, 2600, 3600, 5000, 6800, 9000,
                                12000, 16000, 22000 };
static const int vault[10]  = { 400, 600, 900, 1200, 1800, 2400, 3200, 4500,
                                6000, 8500 };

static int seen[PG_ARCHETYPES];

/* True when a is within three points of b percent. */
static int near_pct(long a, long total, int b)
{
    long pct10 = total ? a * 1000 / total : 0;

    return pct10 >= b * 10 - 30 && pct10 <= b * 10 + 30;
}

static void check_level(int corp, int sec)
{
    static MissionDef m, again;
    long eligible = 0, turrets = 0;
    long loot[3] = { 0 }, cond[3] = { 0 }, gear = 0;
    int objective[OBJ_COUNT] = { 0 };
    int seed, r, i;
    int first_turret_room = sec >= 5 ? 0 : 1;

    for (seed = 0; seed < SEEDS; ++seed) {
        procgen_generate_mission(&m, corp, sec, seed);
        procgen_generate_mission(&again, corp, sec, seed);
        CHECK(!memcmp(&m, &again, sizeof m), "not deterministic");
        CHECK(m.corp_id == corp && m.district_id == corp &&
              m.sec_level == sec && m.seed == seed &&
              !m.is_story_mission, "header");
        CHECK(m.room_count == rooms[sec - 1], "L%d rooms %d", sec,
              m.room_count);
        CHECK(m.base_pay == pay[sec - 1], "L%d pay %u", sec, m.base_pay);
        CHECK(m.vault_bonus == (corp == CORP_OMNIBANK
                                ? vault[sec - 1] * 3 / 2 : vault[sec - 1]),
              "L%d vault %u", sec, m.vault_bonus);
        CHECK(m.objective_type < OBJ_COUNT, "objective");
        ++objective[m.objective_type % OBJ_COUNT];

        for (r = 0; r < PG_MAX_ROOMS; ++r) {
            const MissionRoom *room = &m.rooms[r];
            int bosses = 0, best = 0;

            if (r >= m.room_count) {
                CHECK(!room->enemy_count && !room->has_turret &&
                      !room->has_vault_cpu, "unused room filled");
                continue;
            }
            CHECK(room->enemy_count >= lo[sec - 1] &&
                  room->enemy_count <= hi[sec - 1], "L%d enemies %d", sec,
                  room->enemy_count);
            CHECK(room->has_vault_cpu == (r == m.room_count - 1), "vault cpu");
            for (i = 0; i < room->enemy_count; ++i) {
                const EnemyUnit *e = &room->enemies[i];
                const ArchetypeDef *a;

                CHECK(e->archetype_id < PG_BLADES
                          ? e->archetype_id / PG_CORP_UNITS == corp
                          : e->archetype_id == PG_BLADES + corp,
                      "foreign unit %d at corp %d", e->archetype_id, corp);
                a = &CORP_ENEMY_TABLE[e->archetype_id % PG_ARCHETYPES];
                ++seen[e->archetype_id % PG_ARCHETYPES];
                CHECK(a->min_sec <= sec && a->tier <= procgen_max_tier(sec),
                      "%s at level %d", a->name, sec);
                CHECK(e->hp == a->hp && e->max_hp == a->hp &&
                      e->armor == a->armor && e->is_tech == a->is_tech &&
                      e->atk_bonus == 1 + sec / 2 &&
                      e->dmg == (a->tier == PG_BOSS_TIER && 5 + sec * 11 / 10 < 13
                                     ? 13 : 5 + sec * 11 / 10),
                      "%s stats", a->name);
                bosses += a->tier == PG_BOSS_TIER;
                if (a->tier > best) {
                    best = a->tier;
                }
            }
            CHECK(bosses <= 1, "%d bosses in a room", bosses);
            if (r == m.room_count - 1) {
                int want = procgen_max_tier(sec);

                /* Kurogane and Vanguard bosses arrive at level 8. */
                if (sec == 7 && (corp == CORP_KUROGANE ||
                                 corp == CORP_VANGUARD)) {
                    want = 3;
                }
                CHECK(best >= want, "L%d vault room tier %d", sec, best);
            }
            if (sec == 1 || r < first_turret_room) {
                CHECK(!room->has_turret, "L%d turret in room %d", sec, r + 1);
            } else {
                ++eligible;
                turrets += room->has_turret;
            }
            CHECK(room->turret_hp == (room->has_turret
                      ? 16 + 2 * sec + (corp == CORP_KUROGANE ? 8 : 0) : 0),
                  "turret HP %d", room->turret_hp);
        }

        CHECK(m.loot_drop_type <= LOOT_ROM, "loot type");
        ++loot[m.loot_drop_type % 3];
        if (m.loot_drop_type == LOOT_GEAR) {
            int tier = (sec + 1) / 2 > 5 ? 5 : (sec + 1) / 2;

            CHECK(PG_GEAR_KIND(m.loot_item_id) < GEAR_KINDS &&
                  PG_GEAR_TIER(m.loot_item_id) == tier &&
                  PG_GEAR_COND(m.loot_item_id) < 3, "gear %d",
                  m.loot_item_id);
            ++cond[PG_GEAR_COND(m.loot_item_id) % 3];
            ++gear;
        } else if (m.loot_drop_type == LOOT_ROM) {
            CHECK(m.loot_item_id >= 1 && m.loot_item_id < ROM_END, "rom");
        }
    }

    if (eligible) {
        CHECK(near_pct(turrets, eligible, turret[sec - 1]),
              "L%d turrets %ld of %ld", sec, turrets, eligible);
    }
    CHECK(near_pct(loot[0], SEEDS, 60) && near_pct(loot[1], SEEDS, 25) &&
          near_pct(loot[2], SEEDS, 15), "loot %ld/%ld/%ld", loot[0], loot[1],
          loot[2]);
    CHECK(gear && cond[1] * 100 / gear >= 52 && cond[1] * 100 / gear <= 68 &&
          cond[2] * 100 / gear >= 23 && cond[2] * 100 / gear <= 37 &&
          cond[0] > 0, "conditions %ld/%ld/%ld", cond[0], cond[1], cond[2]);
    for (i = 0; i < OBJ_COUNT; ++i) {
        CHECK(near_pct(objective[i], SEEDS, 25), "objective %d: %d", i,
              objective[i]);
    }
}

int main(void)
{
    static MissionDef a, b;
    int corp, sec, i, same = 0;

    for (corp = 0; corp < CORP_COUNT; ++corp) {
        for (sec = PG_MIN_SEC; sec <= PG_MAX_SEC; ++sec) {
            check_level(corp, sec);
        }
    }
    for (i = 0; i < PG_SWARM; ++i) {         /* those come from the Sys-Op */
        CHECK(seen[i], "%s never appears", CORP_ENEMY_TABLE[i].name);
    }

    /* Neighbouring seeds give different contracts. */
    for (i = 0; i < 1000; ++i) {
        procgen_generate_mission(&a, CORP_AETHER, 5, i);
        procgen_generate_mission(&b, CORP_AETHER, 5, i + 1);
        b.seed = a.seed;
        same += !memcmp(&a, &b, sizeof a);
    }
    CHECK(same < 5, "%d neighbouring seeds matched", same);

    /* Bad input is clamped. */
    procgen_generate_mission(&a, 9, 0, 1);
    CHECK(a.corp_id == CORP_OMNIBANK && a.sec_level == 1, "clamp low");
    procgen_generate_mission(&a, 0, 200, 1);
    CHECK(a.sec_level == 10 && a.room_count == 4, "clamp high");

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("all mission generator tests passed (%d contracts)\n",
           CORP_COUNT * PG_MAX_SEC * SEEDS);
    return 0;
}
