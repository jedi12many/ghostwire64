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
/* Districts open (1..4): one to start, one more for each of Acts I-III. */
uint8_t hub_districts(const Campaign *c);
/* Contract i (0..HUB_OFFERS-1) of the day; fixer f has the HUB_PER_FIXER from
 * f * HUB_PER_FIXER. 0 if nothing that hard is in the open districts yet, and
 * then *out is left alone. */
uint8_t hub_offer(const Campaign *c, uint8_t i, Offer *out);
/* Contract pay before the fixer and the squad take theirs. */
uint16_t hub_pay(const Campaign *c, uint8_t sec);
uint8_t hub_accept(Campaign *c, const Offer *offer);
void hub_drop_job(Campaign *c);
void hub_next_day(Campaign *c);

/* --- story --------------------------------------------------------------- */
#define STORY_BRIEF_LINES 5

typedef struct {
    const char *title;
    uint8_t fixer;           /* who brokers it                              */
    uint8_t corp;
    uint8_t sec;
    uint8_t cred;            /* Street Cred that unlocks it                 */
    uint8_t parts;           /* missions in the act                         */
    uint16_t reward;         /* nuyen for finishing the act                 */
    const char *prize;       /* and what comes with it                      */
    const char *brief[STORY_BRIEF_LINES];       /* 38 columns at most       */
    const char *part_name[3];
    const char *part_line[3];                   /* what the client says     */
} StoryAct;

extern const StoryAct STORY_ACTS[CAM_ACTS];

/* 1 and a filled offer when a story part can be taken now. */
uint8_t hub_story_offer(const Campaign *c, Offer *out);

/* --- Slick-Rick's -------------------------------------------------------- */
#define HUB_RECRUITS 4
#define HUB_DRIVERS  3

typedef struct {
    const char *name;
    uint8_t level;
    uint8_t taken;           /* signed today                                */
} Recruit;

/* Higher levels drink here as Street Cred grows. */
void hub_recruit(const Campaign *c, uint8_t i, Recruit *out);
uint8_t hub_hire_recruit(Campaign *c, uint8_t i);
/* Driver i looking for work today; 1 when they are already spoken for. */
uint8_t hub_driver(const Campaign *c, uint8_t i, Driver *out);
/* Whoever had the wheel goes into the phone. */
uint8_t hub_hire_driver(Campaign *c, uint8_t i);
/* Call merc i in the phone back onto the crew, or driver i to the wheel. */
uint8_t hub_call(Campaign *c, uint8_t i);
uint8_t hub_call_driver(Campaign *c, uint8_t i);
const char *hub_trait_name(uint16_t trait);      /* one DRV_* bit            */
/* A van or mod's price, after the driver's cousin. */
uint16_t hub_garage_price(const Campaign *c, uint16_t price);

/* --- Shadow-Market ------------------------------------------------------- */
const char *hub_gear_name(uint8_t gear);
uint32_t hub_gear_price(uint8_t gear);
uint32_t hub_sell_price(uint8_t gear);          /* half; handouts fetch 0   */
uint8_t hub_buy_gear(Campaign *c, uint8_t gear);           /* to the stash  */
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
