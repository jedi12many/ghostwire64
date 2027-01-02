/*
 * Campaign state (Phase 2, milestone 2B): the netrunner, the crew, the van,
 * and the save format. Portable C99: no floats, heap or platform headers.
 * Reading and writing files is the platform's job; this works on buffers.
 *
 * The netrunner is the player. They ride out the job in a remote vehicle and
 * help with hacks, so they are not part of the squad: every squad member is a
 * hired merc who takes a seat and a cut.
 *
 * Numbers come from the design documents and the balance simulator.
 */
#ifndef CAMPAIGN_H
#define CAMPAIGN_H

#include <stdint.h>

#include "bit_jumper_core.h"
#include "procgen.h"

#define CAM_NAME_LEN      11     /* 10 characters and a NUL                 */
#define CAM_SQUAD_MAX     4
#define CAM_STASH_MAX     12
#define CAM_CONTACTS      12     /* mercs the phone holds                   */
#define CAM_DRIVERS       6      /* and drivers                             */
#define CAM_LAID_UP       7      /* days a merc who went down is out for    */
#define CAM_LEVEL_MAX     5
#define CAM_SKILL_MAX     6      /* search and locks                       */
#define CAM_BROKERS       3      /* fixers with work and a story of their own */
#define CAM_ARCS          4      /* their three stories, then the finale    */
#define CAM_ARC_PARTS     3      /* missions in a fixer's story             */
#define CAM_MISSIONS      10     /* three threes and the finale             */
#define CAM_FINALE_LEVEL  5
#define CAM_PAYROLL_CAP   75     /* percent                                 */
#define CAM_TRACE_COOL    25     /* trace shed by each day that passes      */
#define PERK_FREE_CARE    0x01   /* medivac free: carried from older saves  */
#define PERK_STREET_EAR   0x02   /* Vex: the first room, without a dash     */
#define PERK_TRAUMA_CARE  0x04   /* Mama Zera: medivac at half price        */
#define PERK_ZERO_CACHE   0x08   /* Mr. Zero: 4 more MU on every job        */
#define PERK_ALL          0x0F
#define CAM_CACHE_MU      4
#define CAM_BUFFER_MU    4          /* the Big Buffer edge                  */
#define CAM_START_NUYEN   1500
#define CAM_START_REF     3
#define CAM_NO_SEAT       0xFF
#define CAM_FIXERS        4      /* three brokers, and the story       */
#define CAM_SAVE_MAX      640    /* bytes; a save is shorter than this      */

enum Difficulty {
    DIFF_EASY = 0, DIFF_NORMAL, DIFF_HARD, DIFF_CYBERPSYCHOSIS, DIFF_COUNT
};

/* The driver waits in the car with the netrunner, and only ever helps: a perk
 * adds something, a flaw takes back some of that or some of the pay. */
#define DRV_PARKING      0x0001  /* +2 backdoor roll, +4 MU                 */
#define DRV_CASUAL       0x0002  /* +1 backdoor roll, -25% trace            */
#define DRV_PLATES       0x0004  /* +1 roll, +2 MU, -15% trace, one fumble  */
#define DRV_EXTRACT      0x0008  /* a pull-out still pays a quarter         */
#define DRV_COUSIN       0x0010  /* a quarter off vans and mods             */
#define DRV_SKIMS        0x0020  /* takes more of the pay                   */
#define DRV_EXPENSES     0x0040  /* bills the netrunner after every job     */
#define DRV_NODS         0x0080  /* their backdoor bonus is gone            */
#define DRV_LEADFOOT     0x0100  /* their trace cover is gone               */
#define DRV_PERKS        0x001F
#define DRV_FLAWS        0x01E0
#define DRV_TRAITS       9
#define DRV_SKIM_PCT     5       /* PROPOSED                                */
#define DRV_EXPENSE      150     /* PROPOSED                                */

#define VAN_SIGINT_DISH      0x01
#define VAN_TRUNK_MAINFRAME  0x02
#define VAN_FARADAY_HULL     0x04
#define VAN_LOOT_MULE        0x08
#define VAN_ALL_MODS         0x0F

enum Consumable {
    ITEM_REPAIR_KIT = 0, ITEM_EMP, ITEM_FRAG, ITEM_RAM_BATTERY,
    ITEM_BREACH_SPIKE, ITEM_JAMMER, ITEM_SPLICER,
    /* Specialist kit, in Specialty order; used up on the job. */
    ITEM_AP_ROUNDS, ITEM_SHOCK_ROUNDS, ITEM_FRAG_PACK, ITEM_TRAUMA_KIT,
    ITEM_CLOAK, ITEM_COUNT
};

/* What a merc is good at. It goes with the name. */
enum Specialty {
    SPEC_BREACHER = 0,   /* turrets and armor                                */
    SPEC_TECHIE,         /* machines                                         */
    SPEC_HEAVY,          /* crowds                                           */
    SPEC_MEDIC,          /* gets one of the downed back up                   */
    SPEC_FACE,           /* looks after a captive, and the fee               */
    SPEC_COUNT
};

/* Cyberware. It is the merc's own: nobody sells it, swaps it or takes it out.
 * The first piece comes at level 2 and the second at level 4. Which two is
 * settled by who they are and by the game being played, so it is a surprise
 * once and then goes with them, to the phone and back. */
enum Cyberware {
    CYB_EYES = 0,        /* a better shot                                    */
    CYB_WIRE,            /* sometimes fires twice                            */
    CYB_CHIP,            /* critical hits come easier                        */
    CYB_PLATE,           /* soaks a little of every hit                      */
    CYB_HEART,           /* the first knockout of a job does not take        */
    CYB_BLADES,          /* cuts whoever comes at them hand to hand          */
    CYB_BLOOD,           /* good as new by the next room                     */
    CYB_PORT,            /* RAM for the netrunner                            */
    CYB_COUNT
};
#define CYB_FIRST     2          /* the level each piece comes at           */
#define CYB_SECOND    4
#define CYB_PORT_MU   3

/* Gear is one byte, packed as procgen's salvage: PG_GEAR(kind, tier,
 * condition). Zero means none. */
#define CAM_STARTER_DECK    PG_GEAR(GEAR_DECK, 1, BJ_COND_WORN)
#define CAM_STARTER_WEAPON  PG_GEAR(GEAR_WEAPON, 1, BJ_COND_WORN)
#define CAM_STARTER_ARMOR   PG_GEAR(GEAR_ARMOR, 1, BJ_COND_WORN)

/* What a merc can carry weighs so much: armor its own number, and what is left
 * over is for the pockets, two of them. A Heavy manages one more. None of it is
 * on the C64 yet. */
#ifndef __CC65__
#define CAM_SCENES               /* cutscenes, and what comes of them       */
#define CAM_POCKETS        2
#define CAM_CARRY          5
#define CAM_CARRY_HEAVY    6

enum PocketGear {
    POCKET_MASK = 1,         /* gas is nothing, blasts are half             */
    POCKET_VISOR,            /* so are lights, and a better aim             */
    POCKET_JAMMER,           /* machines miss more, drones most of all      */
    POCKET_TAP,              /* through shields, and some armor             */
    POCKET_CHARGE,           /* one go at the pod, and it is gone           */
    POCKET_END
};
enum Prototype {
    PROTO_HOOD = 1,          /* mask and visor                              */
    PROTO_DEADZONE,          /* mask and jammer                             */
    PROTO_LUNG,              /* mask and tap                                */
    PROTO_NULL,              /* visor and jammer                            */
    PROTO_HAWK,              /* visor and tap                               */
    PROTO_STATIC,            /* jammer and tap                              */
    PROTO_END
};
#define CAN_MASK    0x01     /* what somebody has with them                 */
#define CAN_VISOR   0x02
#define CAN_JAM     0x04
#define CAN_TAP     0x08
#define CAN_CHARGE  0x10
#endif

typedef struct {
    char handle[CAM_NAME_LEN];
    uint8_t level;               /* 1..5                                    */
    uint16_t xp;
    uint8_t ref;                 /* 1..6                                    */
    uint8_t skill_flags;         /* BJ_SKILL_*                              */
} Netrunner;

typedef struct {
    uint8_t gear;                /* a GEAR_DECK byte                        */
    uint16_t roms;               /* bit n set: RomId n is owned             */
    uint8_t daemon_slots[BJ_DMN_COUNT];
    uint8_t sid_track;           /* BJ_SID_*                                */
    uint8_t attack_program;      /* BJ_ATK_*                                */
    uint8_t autorun_tier;        /* 0..3                                    */
    uint8_t safe_trace;
} Cyberdeck;

typedef struct {
    char name[CAM_NAME_LEN];
    uint8_t level;               /* 1..5, 0 = the seat is empty             */
    uint16_t xp;
    uint8_t hp;
    uint8_t weapon;              /* a GEAR_WEAPON byte                      */
    uint8_t armor;               /* a GEAR_ARMOR byte                       */
#ifdef CAM_POCKETS
    uint8_t pocket[CAM_POCKETS]; /* GEAR_POCKET or GEAR_PROTO, or 0         */
#endif
} SquadMember;

typedef struct {
    uint8_t chassis;             /* 1..4                                    */
    uint8_t mods;                /* VAN_*                                   */
} Vehicle;

typedef struct {
    char name[CAM_NAME_LEN];
    uint8_t level;               /* 1..5                                    */
    uint16_t xp;
    uint16_t traits;             /* DRV_*: what has shown, and is at work   */
    uint16_t hidden;             /* flaws yet to show                       */
} Driver;

/* A merc who is not on the crew now. The phone is filled from the front. */
typedef struct {
    char name[CAM_NAME_LEN];
    uint8_t level;               /* 1..5, 0 = no entry                      */
    uint16_t xp;
    uint8_t away;                /* jobs before they pick up                */
    uint8_t weapon;              /* what they will turn up with             */
    uint8_t armor;
#ifdef CAM_POCKETS
    uint8_t pocket[CAM_POCKETS];
#endif
} Contact;

/* The backdoor, planted before the crew is sent in. */
#define INTEL_DONE     0x01      /* tried: there is no second go            */
#define INTEL_MAPPED   0x02      /* floor plan read; hacks cost half        */
#define INTEL_ALERT    0x04      /* they noticed: extra guards              */
#define INTEL_SPOOFED  0x08      /* the driver's one save has been used     */
#define INTEL_ALL      0x0F

/* One-shot programs: a dash to the end of the bus installs one, to be set
 * off during the job. */
enum Payload {
    PAY_NONE = 0,
    PAY_BLACKOUT,        /* every guard in the room is blind                */
    PAY_KILLSWITCH,      /* every machine in the room freezes               */
    PAY_TURNCOAT,        /* the turret is yours, with no burnout            */
    PAY_TRAUMA,          /* every merc gets half their health back          */
    PAY_LOCKDOWN,        /* one guard a room is sealed out, and no sweep    */
    PAY_COUNT
};

/* The contract the netrunner has taken. */
typedef struct {
    uint8_t active;
    uint8_t fixer;               /* see hub.h                               */
    uint8_t corp;                /* enum CorpId                             */
    uint8_t sec;                 /* 1..10                                   */
    uint8_t story;               /* 0, or the act this is a part of         */
    uint16_t seed;               /* for procgen_generate_mission()          */
    uint8_t intel;               /* INTEL_*: how the backdoor went          */
    uint8_t edge;                /* and what it adds to every quick-hack    */
    uint8_t data;                /* marks reached on the dash, 0..4         */
    uint8_t payload;             /* PAY_* installed, after a full run       */
} Job;

typedef struct {
    uint32_t nuyen;
    uint16_t cred;               /* Street Cred                             */
    uint16_t contracts_won;
    uint8_t trace;               /* 0..100                                  */
    uint8_t difficulty;
    uint8_t story_done;          /* story arcs completed, 0..4              */
    uint8_t story_active;        /* 1 while arc story_done + 1 is under way */
    uint8_t story_part;          /* missions of that arc completed          */
    uint8_t trust[CAM_BROKERS];  /* ordinary jobs won for each fixer        */
    uint16_t seed;               /* campaign dice                           */
    uint16_t world;              /* with day: the board and who is hiring   */
    uint16_t day;
    uint8_t hired_today;         /* bit n: recruit n of today has signed    */
    uint8_t programs;            /* bit n: BJ_ATK_* n is owned              */
    Job job;
    Netrunner netrunner;
    Cyberdeck deck;
    Vehicle vehicle;
    Driver driver;
    SquadMember squad[CAM_SQUAD_MAX];
    uint8_t stash[CAM_STASH_MAX];/* spare gear bytes                        */
    uint8_t items[ITEM_COUNT];
    uint8_t perks;               /* PERK_*                                  */
    uint8_t payloads;            /* bit n: PAY_n is owned                   */
    Contact contacts[CAM_CONTACTS];
    Driver drivers[CAM_DRIVERS]; /* level 0 = no entry                      */
#ifdef CAM_SCENES
    uint8_t scenes;              /* bit f: met fixer f; 3 + f: trusted; then
                                  * CAM_SAW_*                               */
    uint8_t vows;                /* two bits a fixer: VOW_*                 */
#endif
} Campaign;

#ifdef CAM_SCENES
/* What you did when a fixer's secret came out, after their story. */
enum { VOW_NONE = 0, VOW_LET_GO, VOW_TOOK };
#define CAM_SAW_LAST      0x40   /* the night of the finale                 */
#define CAM_SAW_MORNING   0x80   /* and the morning after                   */
#define CAM_VOW(c, f)     (uint8_t)((c)->vows >> (2 * (f)) & 3u)
#define CAM_FAVOR         5      /* out of 100, more on their jobs, if you let it go */
#define CAM_VEX_PAYS      3000   /* nuyen, if you made him                  */
#define CAM_RIG_MU        2      /* more on every job, if you took the rig  */
#define CAM_ZERO_PAYS     8000   /* and for not letting Mr. Zero out        */
uint8_t campaign_favor(const Campaign *c, uint8_t fixer);
#else
#define campaign_favor(c, f) 0
#endif

/* --- new game ------------------------------------------------------------ */
/* skill_flag is one of BJ_SKILL_*, the netrunner's starting edge. */
void campaign_new(Campaign *c, const char *handle, uint8_t skill_flag,
                  uint8_t difficulty, uint16_t seed);
uint16_t campaign_next_seed(Campaign *c);

/* --- vehicle ------------------------------------------------------------- */
uint8_t campaign_mod_slots(const Campaign *c);
uint8_t campaign_install_mod(Campaign *c, uint8_t mod);    /* 0 = no room   */

/* --- the driver ---------------------------------------------------------- */
void campaign_driver_set(Driver *d, const char *name, uint8_t level,
                         uint16_t traits, uint16_t hidden);
uint8_t campaign_driver_has(const Campaign *c, uint16_t trait);
uint8_t campaign_driver_rate(const Driver *d);     /* percent they ask      */
uint8_t campaign_driver_cut(const Campaign *c);    /* and get, under the cap */
/* A job's XP. Flaws show at levels 2 and 4, perks arrive at 3 and 5; returns
 * the DRV_* bits that are new. */
uint16_t campaign_driver_gain(Campaign *c, uint8_t xp);

/* --- the phone ----------------------------------------------------------- */
uint8_t campaign_contacts(const Campaign *c);      /* how many mercs        */
uint8_t campaign_drivers(const Campaign *c);       /* and drivers           */
uint8_t campaign_knows(const Campaign *c, const char *name);
uint8_t campaign_knows_driver(const Campaign *c, const char *name);
/* Back onto the crew. CAM_NO_SEAT when the crew is full or they are still
 * laid up. */
uint8_t campaign_call(Campaign *c, uint8_t i);
/* Swaps a driver in the phone for the one at the wheel. */
uint8_t campaign_call_driver(Campaign *c, uint8_t i);
/* A new driver takes the wheel and the old one goes into the phone. */
void campaign_new_wheel(Campaign *c, const Driver *d);
/* A merc who went down goes home, kit and all, for CAM_LAID_UP days. */
void campaign_lay_up(Campaign *c, uint8_t seat);
/* A day goes by for everyone laid up. */
void campaign_rest(Campaign *c);

/* --- squad --------------------------------------------------------------- */
uint8_t campaign_specialty(const char *name);              /* SPEC_*       */
/* What a merc brings to hidden loot, 0..CAM_SKILL_MAX: a knack that goes with
 * the name, and a point every other level. */
uint8_t campaign_search(const char *name, uint8_t level);  /* finding it   */
uint8_t campaign_locks(const char *name, uint8_t level);   /* and opening  */
/* The cyberware a merc of this name has at this level: bit n is CYB_n. */
uint8_t campaign_cyber(const Campaign *c, const char *name, uint8_t level);
/* Whether anyone on the crew has it. */
uint8_t campaign_has_specialty(const Campaign *c, uint8_t spec);
/* Returns the seat, or CAM_NO_SEAT. New hires bring a starter kit. */
uint8_t campaign_hire(Campaign *c, const char *name, uint8_t level);
/* Better kit than the starter goes to the stash, and they stay in the phone.
 * 0 if the kit would not fit. */
uint8_t campaign_fire(Campaign *c, uint8_t seat);
#if !defined(__CC65__) || defined(GW_C64)    /* no room in the tests */
/* Somebody else for a seat, in one go: contact i from the phone or, past its
 * end, a stranger. The better weapon and armor stay in the seat, the others go
 * to the stash, and whoever had it goes into the phone. 0 if it cannot be done,
 * which for anyone who could come means a full stash. */
uint8_t campaign_replace(Campaign *c, uint8_t seat, uint8_t i,
                         const char *name, uint8_t level);
#endif
uint8_t campaign_max_hp(uint8_t level);
uint8_t campaign_attack(uint8_t level);           /* bonus on the d20       */
uint8_t campaign_damage(const SquadMember *m);
uint8_t campaign_pierce(const SquadMember *m);
uint8_t campaign_armor(const SquadMember *m);
uint8_t campaign_cut_pct(uint8_t level);
uint8_t campaign_payroll_pct(const Campaign *c);  /* capped                 */

/* --- gear ---------------------------------------------------------------- */
int8_t campaign_roll_mod(uint8_t gear);           /* 0, -1 or -3            */
uint8_t campaign_stash_add(Campaign *c, uint8_t gear);     /* 0 = full      */
/* Swap a stashed item with the one in use. seat matters only for weapons and
 * armor. 0 if there is nothing to swap, or if the armor is so heavy that
 * something has to come out of a pocket and the stash is full. */
uint8_t campaign_equip(Campaign *c, uint8_t stash_index, uint8_t seat);
#ifdef CAM_POCKETS
uint8_t campaign_is_pocket(uint8_t gear);         /* either kind            */
uint8_t campaign_gear_can(uint8_t gear);          /* CAN_* bits             */
uint8_t campaign_weight(uint8_t gear);            /* weapons weigh nothing  */
uint8_t campaign_can(const SquadMember *m);       /* both pockets together  */
uint8_t campaign_load_of(const SquadMember *m);   /* armor and pockets      */
uint8_t campaign_carry(const SquadMember *m);     /* the most they can have */
/* Put a stashed piece in a pocket; what was there goes to the stash. */
enum PocketSays { POCKET_OK = 0, POCKET_HEAVY, POCKET_TWICE, POCKET_NO };
uint8_t campaign_pocket_try(const Campaign *c, uint8_t stash_index,
                            uint8_t seat, uint8_t pocket);
uint8_t campaign_pocket(Campaign *c, uint8_t stash_index, uint8_t seat,
                        uint8_t pocket);
/* Empty it into the stash. 0 if that is full, or there is nothing in it. */
uint8_t campaign_unpocket(Campaign *c, uint8_t seat, uint8_t pocket);
#endif

/* --- the netrunner's rig ------------------------------------------------- */
uint8_t campaign_deck_tier(const Campaign *c);
uint8_t campaign_deck_cpu(const Campaign *c);
uint8_t campaign_deck_prog(const Campaign *c);
uint8_t campaign_ram(const Campaign *c);   /* deck, driver, van, edge       */
int8_t campaign_scout_mod(const Campaign *c);
uint8_t campaign_scale_trace(const Campaign *c, uint8_t amount);

/* --- hacks --------------------------------------------------------------- */
/* A contract's pay at this difficulty. base_pay is procgen's. */
uint16_t campaign_contract_pay(const Campaign *c, uint16_t base_pay);
/* The DC a hack must beat at this security level. */
uint8_t campaign_node_dc(const Campaign *c, uint8_t sec_level);
/* The deck as it stands: all of a bit_jumper config but the seed. */
void campaign_deck_config(const Campaign *c, BitJumperConfig *cfg,
                          uint8_t context, uint8_t sec_level,
                          uint16_t base_pay);
/* Fill in a bit_jumper config for a job. base_pay is before difficulty. */
void campaign_hack_config(Campaign *c, BitJumperConfig *cfg, uint8_t context,
                          uint8_t sec_level, uint16_t base_pay);
void campaign_apply_hack(Campaign *c, const BitJumperResult *r);

/* --- progress ------------------------------------------------------------ */
uint8_t campaign_level_for_xp(uint16_t xp);
/* Street Cred and XP equal to the security level; levels go up. */
void campaign_contract_won(Campaign *c, uint8_t sec_level);
/* A fixer picks up at this level, and opens their story after this many
 * jobs. The stories run in order: Vex, Mama Zera, Mr. Zero, then the finale
 * for all three. */
uint8_t campaign_fixer_level(uint8_t fixer);
uint8_t campaign_fixer_needs(uint8_t fixer);
uint8_t campaign_fixer_answers(const Campaign *c, uint8_t fixer);
/* An ordinary job won for them. */
void campaign_trust_won(Campaign *c, uint8_t fixer);
/* The arc ready to start (1..4), or 0. One story runs at a time. */
uint8_t campaign_story_unlocked(const Campaign *c);
uint8_t campaign_story_begin(Campaign *c);
/* Record a finished mission. parts_in_arc comes from the arc's script.
 * Returns 1 when that completes the arc. Ordinary contracts may run in
 * between. */
uint8_t campaign_story_part_won(Campaign *c, uint8_t parts_in_arc);

/* --- saves --------------------------------------------------------------- */
#define CAM_LOAD_OK          0
#define CAM_LOAD_NOT_A_SAVE  1
#define CAM_LOAD_VERSION     2
#define CAM_LOAD_DAMAGED     3   /* short, bad checksum or impossible values */

/* Returns the bytes written, or 0 if cap is under CAM_SAVE_MAX. The same
 * state gives the same bytes on every build that shares a character set. */
uint16_t campaign_save(const Campaign *c, uint8_t *buf, uint16_t cap);
/* *c is only changed when this returns CAM_LOAD_OK. */
uint8_t campaign_load(Campaign *c, const uint8_t *buf, uint16_t len);

#endif /* CAMPAIGN_H */
