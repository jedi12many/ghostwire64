/*
 * "The Dead Drop" (Phase 2, milestone 2C): the fixers' contracts, the shops and
 * the hiring bar. Rules only; a shell draws them. Portable C99: no floats,
 * heap or platform headers.
 */
#ifndef HUB_H
#define HUB_H

#include <stdint.h>

#include "campaign.h"

/* Every shop action answers with one of these. */
enum HubResult {
    HUB_OK = 0,
    HUB_NO_MONEY,
    HUB_NO_ROOM,      /* stash, seats or mod slots are full                 */
    HUB_OWNED,        /* already have it                                    */
    HUB_NOT_OWNED,    /* nothing to act on                                  */
    HUB_BUSY,         /* a job is already on the books                      */
    HUB_LAID_UP       /* not picking up yet                                 */
};

/* --- contracts ----------------------------------------------------------- */
enum Fixer { FIXER_VEX = 0, FIXER_ZERA, FIXER_ZERO, FIXER_STORY };

#define HUB_FIXERS    3      /* the ones with work: Vex, Zera and Zero      */
#define HUB_PER_FIXER 3      /* the most one of them has in a day           */
#define HUB_OFFERS    (HUB_FIXERS * HUB_PER_FIXER)

typedef struct {
    uint8_t fixer;
    uint8_t corp;
    uint8_t sec;
    uint8_t story;           /* 0, or the act                               */
    uint16_t seed;
} Offer;

const char *hub_fixer_name(uint8_t fixer);
uint8_t hub_fixer_cut(uint8_t fixer);           /* percent                  */
/* And what they take from you, in particular. */
#define hub_cut(c, f) ((uint8_t)(hub_fixer_cut(f) - campaign_favor(c, f)))
/* Districts open (1..4): one to start, one more after the first story
 * mission, after Vex's story and after Mama Zera's. */
uint8_t hub_districts(const Campaign *c);
/* Contract i (0..HUB_OFFERS-1) of the day; fixer f has the HUB_PER_FIXER from
 * f * HUB_PER_FIXER. 0 if the fixer is not picking up yet, or nothing that
 * hard is in the open districts, and then *out is left alone. */
uint8_t hub_offer(const Campaign *c, uint8_t i, Offer *out);
/* Contract pay before the fixer and the squad take theirs. */
uint16_t hub_pay(const Campaign *c, uint8_t sec);
/* How this crew would do on a job of this security level; story is 0 for an
 * ordinary one. Risky is a coin toss, too hard is won one time in 25. */
enum Risk { RISK_NONE = 0, RISK_RISKY, RISK_TOO_HARD };
uint8_t hub_risk(const Campaign *c, uint8_t sec, uint8_t story);
uint8_t hub_accept(Campaign *c, const Offer *offer);
void hub_drop_job(Campaign *c);
void hub_next_day(Campaign *c);

/* --- story --------------------------------------------------------------- */
#define STORY_BRIEF_LINES 5

/* A fixer's run of missions, or the finale all three share. */
typedef struct {
    const char *title;
    uint8_t fixer;           /* who brokers it                              */
    uint8_t parts;           /* missions in it                              */
} StoryArc;

typedef struct {
    const char *title;       /* 18 columns at most                          */
    uint8_t corp;
    uint8_t sec;
    uint16_t reward;         /* nuyen, on top of the contract's pay         */
    const char *prize;       /* and what comes with it, or ""               */
    const char *brief[STORY_BRIEF_LINES];       /* 38 columns at most       */
    const char *line[3];     /* what the fixers say; the finale has three   */
} StoryMission;

/* Arcs count from 1: Vex, Mama Zera, Mr. Zero, the finale. Their missions lie
 * in that order, CAM_ARC_PARTS to an arc. */
extern const StoryArc STORY_ARCS[CAM_ARCS];
extern const StoryMission STORY_MISSIONS[CAM_MISSIONS];
uint8_t story_index(uint8_t arc, uint8_t part);
const StoryMission *story_mission(uint8_t arc, uint8_t part);

/* What a fixer says on the phone and after a job: two lines of 26 columns. */
enum FixerTalk {
    TALK_STRANGER = 0, TALK_TRUSTED, TALK_GREEN, TALK_GOOD, TALK_BAD,
    TALK_COUNT
};
#define TALK_WAYS 4          /* ways each of them is put                    */
extern const char *const FIXER_TALK[HUB_FIXERS][TALK_COUNT][TALK_WAYS][2];

/* 1 and a filled offer when a story mission can be taken now. */
uint8_t hub_story_offer(const Campaign *c, Offer *out);

/* --- Slick-Rick's -------------------------------------------------------- */
#define HUB_RECRUITS 4
#define HUB_DRIVERS  3

typedef struct {
    char name[CAM_NAME_LEN];
    uint8_t level;
    uint8_t taken;           /* signed today                                */
} Recruit;

/* A stranger, merc or driver, is one or two levels below the netrunner, and
 * level 1 or 2 until the netrunner is level 4: too green is no help on the big
 * jobs, and nobody at the top is looking for work. This is the lower of the
 * two levels. */
uint8_t hub_recruit_low(const Campaign *c);
void hub_recruit(const Campaign *c, uint8_t i, Recruit *out);
uint8_t hub_hire_recruit(Campaign *c, uint8_t i);
/* Driver i looking for work today; 1 when they are already spoken for. */
uint8_t hub_driver(const Campaign *c, uint8_t i, Driver *out);
/* Whoever had the wheel goes into the phone. */
uint8_t hub_hire_driver(Campaign *c, uint8_t i);
/* Call merc i in the phone back onto the crew, or driver i to the wheel. */
uint8_t hub_call(Campaign *c, uint8_t i);
#if !defined(__CC65__) || defined(GW_C64)    /* no room in the tests */
/* Give a seat to somebody else: contact who, or from CAM_CONTACTS up whoever is
 * at the bar tonight. HUB_NO_ROOM is about the stash. */
uint8_t hub_replace(Campaign *c, uint8_t seat, uint8_t who);
#endif
uint8_t hub_call_driver(Campaign *c, uint8_t i);
const char *hub_trait_name(uint16_t trait);      /* one DRV_* bit            */
const char *hub_cyber_name(uint8_t which);       /* enum Cyberware           */
const char *hub_cyber_what(uint8_t which);       /* 26 columns at most       */
/* A van or mod's price, after the driver's cousin. */
uint16_t hub_garage_price(const Campaign *c, uint16_t price);

/* --- Shadow-Market ------------------------------------------------------- */
const char *hub_gear_name(uint8_t gear);
uint32_t hub_gear_price(uint8_t gear);
uint32_t hub_sell_price(uint8_t gear);          /* half; handouts fetch 0   */
/* The lowest tier on sale. A merc comes with a tier 1 weapon and armor, so
 * those start at 2. */
#define HUB_FROM_TIER(kind) ((kind) == GEAR_DECK ? 1 : 2)
uint8_t hub_buy_gear(Campaign *c, uint8_t gear);           /* to the stash  */
#ifdef CAM_POCKETS
const char *hub_pocket_brief(uint8_t gear);     /* for a small tile       */
/* What CAN_* bit n does: on any job, and against a Sys-Op. 26 columns. */
const char *hub_pocket_what(uint8_t n, uint8_t sysop);
#endif
uint8_t hub_sell(Campaign *c, uint8_t stash_index);

const char *hub_item_name(uint8_t item);
uint16_t hub_item_price(uint8_t item);
#define HUB_ITEM_MAX 9
uint8_t hub_buy_item(Campaign *c, uint8_t item);

/* --- Sparky's Garage ----------------------------------------------------- */
enum RepairWhere { REPAIR_DECK = 0, REPAIR_WEAPON, REPAIR_ARMOR, REPAIR_STASH };

/* Spend a repair kit to lift one item one condition step. index is a seat
 * or a stash slot; the deck ignores it. */
uint8_t hub_repair(Campaign *c, uint8_t where, uint8_t index);
const char *hub_mod_name(uint8_t mod);          /* a VAN_* bit              */
uint16_t hub_mod_price(uint8_t mod);
uint8_t hub_buy_mod(Campaign *c, uint8_t mod);
const char *hub_chassis_name(uint8_t chassis);  /* 1..4                     */
uint16_t hub_chassis_price(uint8_t chassis);
const char *hub_specialty_name(uint8_t spec);
uint8_t hub_upgrade_chassis(Campaign *c);

/* --- Patch's stall ------------------------------------------------------- */
enum SoftKind { SOFT_ROM = 0, SOFT_PROGRAM, SOFT_AUTORUN, SOFT_PAYLOAD };

typedef struct {
    const char *name;
    const char *what;        /* one line, 38 columns at most                */
    uint16_t price;
    uint8_t kind;
    uint8_t id;              /* RomId, BJ_ATK_*, AUTORUN version or PAY_*   */
} Software;

#define HUB_SOFTWARE 15
extern const Software HUB_STOCK[HUB_SOFTWARE];

uint8_t hub_owns(const Campaign *c, uint8_t i);

/* "-" for PAY_NONE. */
const char *hub_payload_name(uint8_t payload);
const char *hub_payload_what(uint8_t payload);

/* Install a payload on the job: it needs a dash that reached the end, and
 * one the deck owns. Returns HUB_OK or HUB_NOT_OWNED. */
uint8_t hub_install(Campaign *c, uint8_t payload);
/* Put a RomId on the deck, loading a daemon. 0 if it was there already. */
uint8_t hub_give_rom(Campaign *c, uint8_t rom);
const char *hub_rom_name(uint8_t rom);
uint8_t hub_buy_software(Campaign *c, uint8_t i);

/* --- loadout ------------------------------------------------------------- */
uint8_t hub_toggle_daemon(Campaign *c, uint8_t which);     /* BJ_DMN_*      */
void hub_next_track(Campaign *c);    /* through the .SID chips owned        */
void hub_next_program(Campaign *c);  /* through the attack programs owned   */

#endif /* HUB_H */
