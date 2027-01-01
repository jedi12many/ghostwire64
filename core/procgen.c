/* Procedural mission generator. See procgen.h. */
#include "procgen.h"

typedef struct {
    uint8_t rooms;
    uint8_t enemies_min;
    uint8_t enemies_max;
    uint8_t turret_pct;
    uint8_t turret_first;    /* first room (from 0) that may have one       */
    uint16_t base_pay;
    uint16_t vault;
} LevelDef;

static const LevelDef levels[PG_MAX_SEC] = {
    { 2, 2, 2,   0, 0,  1200,  400 },
    { 2, 2, 3,  25, 1,  1800,  600 },
    { 3, 2, 3,  35, 1,  2600,  900 },
    { 3, 3, 3,  50, 1,  3600, 1200 },
    { 3, 3, 4,  60, 0,  5000, 1800 },
    { 3, 3, 4,  70, 0,  6800, 2400 },
    { 3, 4, 4,  80, 0,  9000, 3200 },
    { 4, 4, 4,  85, 0, 12000, 4500 },
    { 4, 4, 4,  90, 0, 16000, 6000 },
    { 4, 4, 4, 100, 0, 22000, 8500 }
};

/* name, tier, min level, HP, armor, tech */
const ArchetypeDef CORP_ENEMY_TABLE[PG_ARCHETYPES] = {
    /* Kurogane Heavy */
    { "Dock Guard",            1, 1, 14, 1, 0 },
    { "Welder-Bot",            1, 1, 12, 2, 1 },
    { "Riot Enforcer",         2, 3, 20, 3, 0 },
    { "Loader-Mech",           2, 3, 22, 3, 1 },
    { "Foundry Heavy",         3, 5, 28, 4, 0 },
    { "Siege Drone",           3, 5, 26, 4, 1 },
    { "Oni War-Mech",          4, 8, 44, 7, 1 },
    /* Aether-Synth */
    { "Mall Sentry",           1, 1, 13, 1, 0 },
    { "Cam-Drone",             1, 1, 10, 1, 1 },
    { "Optic Agent",           2, 3, 18, 2, 0 },
    { "Pulse-Bot",             2, 3, 18, 2, 1 },
    { "Sonic Trooper",         3, 5, 25, 3, 0 },
    { "Strobe-Walker",         3, 5, 24, 3, 1 },
    { "Ghost-Blade Assassin",  4, 7, 36, 5, 0 },
    /* Vanguard Bio-Arms */
    { "Lab Security",          1, 1, 14, 1, 0 },
    { "Chem-Bot",              1, 1, 12, 1, 1 },
    { "Bio-Trooper",           2, 3, 20, 2, 0 },
    { "Cyber-Hound",           2, 3, 17, 2, 1 },
    { "Toxin Guard",           3, 5, 26, 3, 0 },
    { "Vat-Brute",             3, 5, 32, 3, 0 },
    { "Apex Bio-Juggernaut",   4, 8, 46, 5, 0 },
    /* Omni-Bank Global */
    { "Lobby Guard",           1, 1, 14, 1, 0 },
    { "Teller-Drone",          1, 1, 11, 2, 1 },
    { "Vault Officer",         2, 3, 19, 3, 0 },
    { "Sec-Walker",            2, 3, 21, 3, 1 },
    { "Vault Sergeant",        3, 5, 27, 4, 0 },
    { "Bipedal Sentry",        3, 5, 28, 5, 1 },
    { "Apex Guard Captain",    4, 7, 38, 6, 0 },
    /* Armoured, and they come to you with a blade. One to each corp. */
    { "Iron Ronin",            2, 3, 24, 5, 0 },
    { "Mirror Blade",          2, 3, 20, 4, 0 },
    { "Bone Saber",            2, 3, 24, 4, 0 },
    { "Vault Duelist",         2, 3, 22, 5, 0 },
#ifdef PG_SWARM
    { "Hive Drone",            1, 1,  8, 0, 1 }
#endif
};

/* From the balance simulator: attack and damage grow with the level, and a
 * boss never hits for less than 13. The bible calls Kurogane autocannons
 * high in HP, hence their extra. */
#define BOSS_MIN_DMG       13
#define TURRET_HP_BASE     16
#define TURRET_HP_PER_SEC  2
#define TURRET_HP_HEAVY    8

static uint16_t rng;

static void seed_rng(uint16_t seed, uint8_t corp, uint8_t sec)
{
    /* Scrambled twice so that neighbouring seeds do not roll alike. */
    uint16_t x = (uint16_t)(seed ^ 0x3A51u ^ ((uint16_t)corp << 12) ^
                            ((uint16_t)sec << 8));

    x ^= (uint16_t)(x >> 8);
    x = (uint16_t)(x * 0x88B5u);
    x ^= (uint16_t)(x >> 7);
    x = (uint16_t)(x * 0xDB2Du);
    x ^= (uint16_t)(x >> 9);
    rng = x;
}

/* 0..n-1, evenly. n is 1..255. */
static uint8_t below(uint8_t n)
{
    uint16_t limit = (uint16_t)(256u - 256u % n);
    uint8_t r;

    do {
        rng = (uint16_t)(rng * 25173u + 13849u);
        r = (uint8_t)(rng >> 8);
    } while (r >= limit);
    return (uint8_t)(r % n);
}

uint16_t procgen_base_pay(uint8_t sec_level)
{
    if (sec_level < PG_MIN_SEC) {
        sec_level = PG_MIN_SEC;
    } else if (sec_level > PG_MAX_SEC) {
        sec_level = PG_MAX_SEC;
    }
    return levels[sec_level - 1].base_pay;
}

uint8_t procgen_max_tier(uint8_t sec_level)
{
    if (sec_level >= 7) {
        return PG_BOSS_TIER;
    }
    return (uint8_t)((sec_level + 1) / 2);      /* 1,1,2,2,3,3 */
}

/* Draw an archetype of this corp between two tiers, inclusive. */
static uint8_t pick_unit(uint8_t corp, uint8_t sec, uint8_t lowest,
                         uint8_t highest)
{
    uint8_t pool[PG_CORP_UNITS + 1];
    uint8_t n = 0;
    uint8_t i;
    uint8_t id = (uint8_t)(corp * PG_CORP_UNITS);

    for (i = 0; i < PG_CORP_UNITS; ++i, ++id) {
        if (CORP_ENEMY_TABLE[id].tier >= lowest &&
            CORP_ENEMY_TABLE[id].tier <= highest &&
            CORP_ENEMY_TABLE[id].min_sec <= sec) {
            pool[n++] = id;
        }
    }
    id = (uint8_t)(PG_BLADES + corp);
    if (CORP_ENEMY_TABLE[id].tier >= lowest &&
        CORP_ENEMY_TABLE[id].tier <= highest &&
        CORP_ENEMY_TABLE[id].min_sec <= sec) {
        pool[n++] = id;
    }
    return pool[below(n)];
}

static void fill_unit(EnemyUnit *e, uint8_t id, uint8_t sec)
{
    const ArchetypeDef *a = &CORP_ENEMY_TABLE[id];

    e->archetype_id = id;
    e->hp = a->hp;
    e->max_hp = a->hp;
    e->armor = a->armor;
    e->atk_bonus = (uint8_t)(1 + sec / 2);
    e->dmg = (uint8_t)(5 + sec * 11 / 10);
    if (a->tier == PG_BOSS_TIER && e->dmg < BOSS_MIN_DMG) {
        e->dmg = BOSS_MIN_DMG;
    }
    e->is_tech = a->is_tech;
}

static void fill_room(MissionRoom *room, uint8_t corp, uint8_t sec,
                      uint8_t index, uint8_t final)
{
    const LevelDef *l = &levels[sec - 1];
    uint8_t highest = procgen_max_tier(sec);
    uint8_t lowest, id, i;

    room->enemy_count = (uint8_t)(l->enemies_min +
        below((uint8_t)(l->enemies_max - l->enemies_min + 1)));
    for (i = 0; i < room->enemy_count; ++i) {
        /* The vault room always has one of the best this level unlocks. At
         * level 7 only two corps have a boss yet, so fall back a tier. */
        lowest = 1;
        if (final && i == 0) {
            lowest = highest;
            if (highest == PG_BOSS_TIER &&
                CORP_ENEMY_TABLE[corp * PG_CORP_UNITS +
                                 PG_CORP_UNITS - 1].min_sec > sec) {
                lowest = PG_BOSS_TIER - 1;
            }
        }
        id = pick_unit(corp, sec, lowest, highest);
        fill_unit(&room->enemies[i], id, sec);
        /* One boss to a room. */
        if (CORP_ENEMY_TABLE[id].tier == PG_BOSS_TIER) {
            highest = PG_BOSS_TIER - 1;
        }
    }

    if (index >= l->turret_first && below(100) < l->turret_pct) {
        room->has_turret = 1;
        room->turret_hp = (uint8_t)(TURRET_HP_BASE + sec * TURRET_HP_PER_SEC +
            (corp == CORP_KUROGANE ? TURRET_HP_HEAVY : 0));
    }
    room->has_vault_cpu = final;
}

/* 60% cash, 25% salvaged gear, 15% software. */
static void roll_loot(MissionDef *m)
{
    uint8_t r = below(100);
    uint8_t kind, tier, cond;

    if (r < 60) {
        m->loot_drop_type = LOOT_NUYEN;
        m->loot_item_id = 0;
    } else if (r < 85) {
        m->loot_drop_type = LOOT_GEAR;
        kind = below(GEAR_KINDS);
        tier = (uint8_t)((m->sec_level + 1) / 2);
        r = below(10);                          /* 60% FAIR, 30% JUNK */
        cond = r < 6 ? 1 : r < 9 ? 2 : 0;
        m->loot_item_id = PG_GEAR(kind, tier, cond);
    } else {
        m->loot_drop_type = LOOT_ROM;
        m->loot_item_id = (uint8_t)(1 + below(ROM_END - 1));
    }
}

void procgen_generate_mission(MissionDef *out_mission, uint8_t corp_id,
                              uint8_t sec_level, uint16_t seed)
{
    const LevelDef *l;
    uint8_t *bytes = (uint8_t *)out_mission;
    uint16_t n;
    uint8_t i;

    if (corp_id >= CORP_COUNT) {
        corp_id = CORP_COUNT - 1;
    }
    if (sec_level < PG_MIN_SEC) {
        sec_level = PG_MIN_SEC;
    } else if (sec_level > PG_MAX_SEC) {
        sec_level = PG_MAX_SEC;
    }
    l = &levels[sec_level - 1];

    /* Unused rooms and slots stay zero, so saves compare cleanly. */
    for (n = 0; n < sizeof *out_mission; ++n) {
        bytes[n] = 0;
    }
    seed_rng(seed, corp_id, sec_level);

    out_mission->seed = seed;
    out_mission->corp_id = corp_id;
    out_mission->district_id = corp_id;
    out_mission->sec_level = sec_level;
    out_mission->objective_type = below(OBJ_COUNT);
    out_mission->room_count = l->rooms;
    for (i = 0; i < l->rooms; ++i) {
        fill_room(&out_mission->rooms[i], corp_id, sec_level, i,
                  (uint8_t)(i == l->rooms - 1));
    }
    out_mission->base_pay = l->base_pay;
    out_mission->vault_bonus = corp_id == CORP_OMNIBANK
        ? (uint16_t)(l->vault + l->vault / 2) : l->vault;
    roll_loot(out_mission);
}
