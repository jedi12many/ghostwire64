/*
 * The Sys-Op fight: one round between the netrunner and whoever is minding
 * the system. Best of three is the mission's business (mission.h).
 *
 * Portable like the rest of core/: stdint.h only, no floats, and no int that
 * needs more than 16 bits. 50 ticks a second.
 *
 * Both sides play by the same rules. The Sys-Op and AUTORUN.SH are the same
 * brain at different skills, and it presses the same buttons a player does.
 */
#ifndef DUEL_H
#define DUEL_H

#include <stdint.h>

#include "bit_jumper_core.h"

/* --- the arena ----------------------------------------------------------- */
#define DU_W         208     /* the pane's width, in pixels                 */
#define DU_EDGE      14      /* as near a wall as anyone's middle gets      */
#define DU_ONE       16      /* x and y are in sixteenths of a pixel        */
#define DU_TALL      40      /* standing, and...                            */
#define DU_LOW       26      /* ...crouching                                */
#define DU_HALF      9       /* half a body                                 */
#define DU_CLOCK     2000    /* ticks in a round: 40 seconds                */
#define DU_INTRO     60      /* before anyone can move                      */
#define DU_OUTRO     90      /* and after it is settled                     */

#define DU_YOU       0
#define DU_SYSOP     1

/* --- buttons: BJ_IN_*, and three that only the brains have ---------------- */
#define DU_IN_CAST   BJ_IN_ABORT     /* the Sys-Op's own programs           */
#define DU_IN_DASH   0x40
#define DU_IN_SLIP   0x80

/* --- who is on the line -------------------------------------------------- */
enum DuelStyle {
    DS_BULWARK = 0,      /* Kurogane: hides behind sliding firewalls        */
    DS_STROBE,           /* Aether-Synth: overclocks, crosses your wires    */
    DS_HIVE,             /* Vanguard: ICE bots                              */
    DS_AUDITOR,          /* Omni-Bank: opens the floor                      */
    DS_ARCHITECT,        /* all of it                                       */
    DS_COUNT
};

/* --- moves --------------------------------------------------------------- */
enum DuelMove {
    DM_IDLE = 0, DM_WALK, DM_CROUCH,     /* free to do anything             */
    DM_JUMP,
    DM_PUNCH, DM_KICK, DM_SWEEP, DM_FLY, /* hits; DM_FLY is in the air      */
    DM_SHOT, DM_SLAM, DM_DASH, DM_SLIP, DM_CAST,
    DM_GUARD,                            /* held off a hit                  */
    DM_REEL, DM_DOWN, DM_RISE,
    DM_LAND,
    DM_WIN,
    DM_COUNT
};

/* What the deck brings to it. */
#define DU_HAS_SLAM   0x01
#define DU_HAS_SLIP   0x02
#define DU_HAS_DASH   0x04
#define DU_STEADY     0x08       /* no damage through a guard               */
#define DU_FULL       0x10       /* starts a round with all their power      */

#define DU_COST_SHOT  20
#define DU_COST_SLAM  25
#define DU_COST_DASH  15
#define DU_COST_SLIP  35
#define DU_COST_CAST  25

/* --- things in the air, or in the floor ---------------------------------- */
enum DuelBolt {
    DB_NONE = 0,
    DB_PULSE, DB_PIERCE, DB_ARC,         /* the attack programs             */
    DB_WALL,                             /* a firewall, sliding             */
    DB_ICE,                              /* a hunter, at head height        */
    DB_MOAT                              /* a pit: a warning, then open     */
};
#define DU_BOLTS      4
#define DU_MOAT_WARN  34         /* ticks                                   */
#define DU_MOAT_OPEN  50
#define DU_MOAT_HALF  15         /* px                                      */
#define DU_CROSS_WARN 40
#define DU_CROSS      110

/* --- what happened this tick --------------------------------------------- */
#define DU_EV_SWING   0x0001
#define DU_EV_HIT     0x0002
#define DU_EV_BLOCK   0x0004
#define DU_EV_SHOT    0x0008
#define DU_EV_JUMP    0x0010
#define DU_EV_SLAM    0x0020
#define DU_EV_DASH    0x0040
#define DU_EV_SLIP    0x0080
#define DU_EV_CAST    0x0100     /* see cast                                */
#define DU_EV_BREAK   0x0200     /* a firewall or a bot                     */
#define DU_EV_KO      0x0400
#define DU_EV_DRY     0x0800     /* you have not got the power for that     */

typedef struct {
    uint8_t style;           /* enum DuelStyle                              */
    uint8_t sec;             /* 1..10                                       */
    uint8_t hp[2];
    uint8_t dmg[2];          /* percent                                     */
    uint8_t power[2];        /* the most of it                              */
    uint8_t regen[2];        /* ticks to win back a point                   */
    uint8_t rate[2];         /* sixty-fourths of full speed                 */
    uint8_t skill;           /* the Sys-Op's, 0..15                         */
    uint8_t kit;             /* DU_HAS_*, DU_STEADY...                      */
    uint8_t program;         /* BJ_ATK_*                                    */
    uint8_t shot;            /* the damage it does                          */
    uint8_t head;            /* percent of their health the dash cost them  */
    uint8_t autorun;         /* AUTORUN.SH version, 0 = none...             */
    uint8_t wits;            /* ...and the skill it has, 0..15              */
    uint16_t seed;
} DuelConfig;

typedef struct {
    int16_t x, y;            /* the middle, and the feet off the floor      */
    int16_t vx, vy;
    uint8_t left;            /* 1 = facing left                             */
    uint8_t move;            /* enum DuelMove                               */
    uint8_t t;               /* steps into it                               */
    uint8_t landed;          /* this move has hit: 1 a guard, 2 them        */
    uint8_t hp, power;
    uint8_t charge;          /* towards the next point of power             */
    uint8_t stun;            /* steps of reeling or guarding                */
    uint8_t combo;           /* hits taken without a rest                   */
    uint8_t safe;            /* steps that nothing can touch them           */
    uint8_t slow;            /* CLOCK_SLIP on them                          */
    uint8_t surge;           /* CLOCK_SURGE                                 */
    uint8_t beat;            /* the part of a step still owed               */
    uint8_t in;              /* what was held last step                     */
    uint8_t tap, tap_age;    /* the last direction tapped, and when         */
    uint8_t think, plan;     /* a brain's                                   */
} Fighter;

typedef struct {
    uint8_t kind;            /* enum DuelBolt                               */
    uint8_t owner;
    uint8_t left;
    uint8_t hp;
    uint8_t t;
    int16_t x;
} DuelShot;

typedef struct {
    DuelConfig cfg;
    Fighter f[2];
    DuelShot bolt[DU_BOLTS];
    uint16_t clock;          /* ticks left                                  */
    uint16_t ticks;          /* fought so far                               */
    uint8_t intro;
    uint8_t outro;
    uint8_t freeze;          /* a hit lands, and time stops for a moment    */
    uint8_t cross_warn;      /* SIGNAL_INVERT is coming...                  */
    uint8_t cross;           /* ...and left is right                        */
    uint8_t cast;            /* the BJ_SYS_* they ran last                  */
    uint8_t last;            /* your last blow, and how many times running  */
    uint8_t streak;          /* it has been that: the Sys-Op catches on     */
    uint8_t running;         /* AUTORUN.SH has the controls                 */
    uint8_t winner;          /* DU_YOU or DU_SYSOP, once outro is on        */
    uint8_t over;            /* 1: the round is done                        */
    uint16_t dice;
    uint16_t events;         /* DU_EV_*, from the last tick                 */
} Duel;

extern Duel du;                          /* read-only outside duel.c        */

/* Work out the fighters from the deck (as for a dash), the RAM on board and
 * the marks the backdoor reached. */
void duel_config(DuelConfig *cfg, const BitJumperConfig *deck, uint8_t style,
                 uint8_t ram, uint8_t marks);
void duel_init(const DuelConfig *cfg);
/* One tick, 50 a second. held is BJ_IN_*. */
void duel_update(uint8_t held);
/* Give AUTORUN.SH the controls, or take them back. 0 if there is none. */
uint8_t duel_autorun(uint8_t on);
/* What a brain of this skill would press for one side. For the tests. */
uint8_t duel_think(uint8_t me, uint8_t skill);

/* The steps of a move: before it can hit, while it can, and after. */
void duel_timing(uint8_t move, uint8_t *start, uint8_t *live, uint8_t *rest);
/* How high a thing in the air reaches: from lo to hi, off the floor. */
void duel_band(uint8_t kind, uint8_t *lo, uint8_t *hi);

/* The Sys-Op's handle, and how they fight (24 columns at most). */
extern const char *const DUEL_NAME[DS_COUNT];
extern const char *const DUEL_HABIT[DS_COUNT];

/* How a fight looks before it starts, for a deck like this. */
enum DuelOdds { ODDS_GOOD = 0, ODDS_EVEN, ODDS_POOR };
uint8_t duel_odds(const DuelConfig *cfg);

#endif /* DUEL_H */
