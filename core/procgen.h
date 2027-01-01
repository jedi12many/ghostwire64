/*
 * Procedural mission generator (Phase 2, milestone 2A).
 *
 * The same corp, security level and seed always give the same contract, on the
 * PC and on the 6502. Portable C99: no floats, heap or platform headers.
 *
 * Tables follow section 6 of the worldbuilding and mission bible. Enemy
 * attack and damage and turret HP, which it leaves out, follow the balance
 * simulator's formulas.
 */
#ifndef PROCGEN_H
#define PROCGEN_H

#include <stdint.h>

enum CorpId {
    CORP_KUROGANE = 0,
    CORP_AETHER   = 1,
    CORP_VANGUARD = 2,
    CORP_OMNIBANK = 3,
    CORP_COUNT    = 4
};

enum ObjectiveType {
    OBJ_DATA_SIPHON     = 0,
    OBJ_SERVER_SABOTAGE = 1,
    OBJ_ASSET_HEIST     = 2,
    OBJ_VIP_EXTRACT     = 3,
    OBJ_COUNT           = 4
};

enum LootType {
    LOOT_NUYEN = 0,          /* the vault bonus, in cash                    */
    LOOT_GEAR  = 1,          /* salvaged hardware: see PG_GEAR_*            */
    LOOT_ROM   = 2           /* software: see enum RomId                    */
};

enum GearKind {
    GEAR_WEAPON = 0, GEAR_ARMOR = 1, GEAR_DECK = 2, GEAR_KINDS = 3,
    /* Those come in five tiers. What goes in a pocket does not: in its place is
     * which one it is, and it is always MINT. */
    GEAR_POCKET = 3,         /* enum PocketGear                             */
    GEAR_PROTO = 4           /* two of them in one: enum Prototype          */
};

/* loot_item_id of LOOT_GEAR packs kind, tier 1..5 and condition (0 MINT,
 * 1 FAIR, 2 JUNK). */
#define PG_GEAR(kind, tier, cond) \
    ((uint8_t)(((kind) << 5) | ((tier) << 2) | (cond)))
#define PG_GEAR_KIND(id) ((uint8_t)((id) >> 5))
#define PG_GEAR_TIER(id) ((uint8_t)(((id) >> 2) & 7))
#define PG_GEAR_COND(id) ((uint8_t)((id) & 3))

/* loot_item_id of LOOT_ROM. The three .SID chips keep bit_jumper's track
 * numbers. */
enum RomId {
    ROM_SID_BLACK_ICE = 1,
    ROM_SID_ZERO_COOL = 2,
    ROM_SID_GHOST_DUB = 3,
    ROM_IFF_FLIP      = 4,
    ROM_OPTIC_GLITCH  = 5,
    ROM_SERVO_LOCK    = 6,
    ROM_GROUND_SLAM   = 7,
    ROM_CLOCK_SLIP    = 8,
    ROM_PHASE_DASH    = 9,
    ROM_END           = 10
};

#define PG_MIN_SEC      1
#define PG_MAX_SEC      10
#define PG_MAX_ROOMS    4
#define PG_MAX_ENEMIES  4
#define PG_CORP_UNITS   7    /* two each of ranks 1-3, then one boss        */
#define PG_BOSS_TIER    4    /* ArchetypeDef.tier of a boss                 */
#define PG_BLADES       (CORP_COUNT * PG_CORP_UNITS)  /* first blade fighter */
#ifndef __CC65__
#define PG_SWARM        (PG_BLADES + CORP_COUNT)      /* Hive's own drones   */
#define PG_ARCHETYPES   (PG_SWARM + 1)
#else
#define PG_ARCHETYPES   (PG_BLADES + CORP_COUNT)
#endif

typedef struct {
    const char *name;
    uint8_t tier;            /* 1..3, or PG_BOSS_TIER                       */
    uint8_t min_sec;         /* never generated below this level            */
    uint8_t hp;
    uint8_t armor;
    uint8_t is_tech;
} ArchetypeDef;

/* Indexed by EnemyUnit.archetype_id: corp * PG_CORP_UNITS + 0..6, then
 * PG_BLADES + corp for each corp's armoured swordsman. PG_SWARM is never in a
 * room to begin with. */
extern const ArchetypeDef CORP_ENEMY_TABLE[PG_ARCHETYPES];

typedef struct {
    uint8_t archetype_id;    /* index into CORP_ENEMY_TABLE                 */
    uint8_t hp;
    uint8_t max_hp;
    uint8_t armor;
    uint8_t atk_bonus;
    uint8_t dmg;
    uint8_t is_tech;         /* 1 = EMP & SERVO_LOCK; 0 = OPTIC_GLITCH      */
} EnemyUnit;

typedef struct {
    uint8_t   enemy_count;
    EnemyUnit enemies[PG_MAX_ENEMIES];
    uint8_t   has_turret;
    uint8_t   turret_hp;
    uint8_t   has_vault_cpu; /* 1 in the final room                         */
} MissionRoom;

typedef struct {
    uint16_t    seed;
    uint8_t     is_story_mission; /* 0 = procedural, 1..5 = story act       */
    uint8_t     corp_id;
    uint8_t     district_id;      /* 0..3, the corp's home district         */
    uint8_t     sec_level;        /* 1..10                                  */
    uint8_t     objective_type;
    uint8_t     room_count;       /* 2..4                                   */
    MissionRoom rooms[PG_MAX_ROOMS];
    uint16_t    base_pay;
    uint16_t    vault_bonus;      /* already 1.5x for Omni-Bank             */
    uint8_t     loot_drop_type;   /* enum LootType                          */
    uint8_t     loot_item_id;
} MissionDef;

/* Out-of-range corp_id and sec_level are clamped. */
void procgen_generate_mission(MissionDef *out_mission, uint8_t corp_id,
                              uint8_t sec_level, uint16_t seed);

/* What a contract at this level pays, before difficulty. */
uint16_t procgen_base_pay(uint8_t sec_level);

/* The highest enemy tier a security level may field, 1..PG_BOSS_TIER. */
uint8_t procgen_max_tier(uint8_t sec_level);

#endif /* PROCGEN_H */
