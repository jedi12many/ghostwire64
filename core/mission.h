/*
 * The job itself (Phase 3, milestone 3A): curbside, scout, room by room
 * combat, the netrunner's live hacks and the story rules. Portable C99: no
 * floats, heap or platform headers. A shell draws it and plays the hacks.
 *
 * The squad fights on its own: the first two seats hold cover and the other
 * two flank, and they patch themselves up a little between rooms. The
 * netrunner, out in the van, picks targets and uploads quick-hacks to them.
 * An upload holds its RAM, takes a turn or two to arrive and then rolls
 * 1d20 + deck + what the curbside scout earned. RAM trickles back each turn.
 * A turn is: uploads land, the netrunner's order, the mercs, a turned turret,
 * the defenders. mission_turn() plays all of it. With mission_open_turn(),
 * mission_order() and mission_close_turn() the player does the mercs' part.
 */
#ifndef MISSION_H
#define MISSION_H

#include <stdint.h>

#include "campaign.h"
#include "duel.h"
#include "field.h"
#include "hub.h"

#define MIS_GUARDS  PG_MAX_ENEMIES    /* the most a room has                */
#define MIS_VIP     CAM_SQUAD_MAX     /* the captive's "seat"               */
#define MIS_EVENTS  64
#define MIS_ROOMS   4                 /* the most a job has                 */
#define MIS_NONE    0xFF

/* Whether the crew can be given orders. The comparison with the PC has no room
 * for it. */
#ifndef GW_NO_ORDERS
#define MIS_ORDERS
#endif

/* Whether the netrunner and the Sys-Op are on the floor as ghosts. Without them
 * the Sys-Op is a fight of three rounds, with the crew holding the door in
 * between: the comparison with the PC and one of the tests still play that. */
#if (!defined(__CC65__) || defined(GW_C64)) && !defined(GW_NO_GHOSTS) && \
    !defined(MIS_LIST)
#define MIS_GHOSTS
#endif

/* Whether the Sys-Op sits in the room in a pod that the crew can get at, and a
 * ghost does one thing a turn. Not on the C64 yet. */
#if defined(MIS_GHOSTS) && defined(MIS_ORDERS) && !defined(GW_C64)
#define MIS_POD
#endif

/* Slots for defenders: the guards', and two that only drones go in. */
#ifdef MIS_POD
#define MIS_SWARM   2
#define MIS_FOES    (MIS_GUARDS + MIS_SWARM)
#else
#define MIS_FOES    MIS_GUARDS
#endif

/* Everybody with a place on the floor: the crew by seat, then the captive,
 * then the defenders. */
#define MIS_BODIES      (CAM_SQUAD_MAX + 1 + MIS_FOES)
#define MIS_BODY_FOE    (CAM_SQUAD_MAX + 1)

/* What does not move. */
#define MIS_TURRET_CELL  FIELD_CELL(11, 0)
#define MIS_CONSOLE_CELL FIELD_CELL(7, 2)
#define MIS_VAULT_CELL   FIELD_CELL(11, 2)

enum MisPhase {
    MIS_SCOUT = 0,       /* at the curb, not inside yet                     */
    MIS_COMBAT,
    MIS_CLEARED,         /* room won, more to go                            */
    MIS_WON,
    MIS_LOST
};

/* The story acts' special rules. */
enum MisRule {
    RULE_NONE = 0,
    RULE_TIMED_SWEEP,    /* too many turns brings the reinforcements        */
    RULE_UPLINK,         /* last room: the Sys-Op has the console           */
    RULE_VIP,            /* last room: walk a captive out                   */
    RULE_AIRGAP,         /* last room cannot be mapped from the curb        */
    RULE_BOSS,           /* last room: the mech, then the duel              */
    RULE_SURGE           /* last room: the vats heal them until cut off     */
};

#define MIS_SWEEP_TURNS   12
#define MIS_SWEEP_TRACE   30
#define MIS_VIP_HP        18
/* The Sys-Op fight (duel.h), best of three. The crew holds the room between
 * rounds, for longer the longer the last one took. Winning takes the system,
 * and the crew still has the room to clear; losing ends the job. */
#define MIS_ROUNDS        2    /* to win it, or to lose it                  */
#define MIS_HOLD_TICKS    750  /* a turn more for each of these: 15 seconds */
#define MIS_HOLD_MAX      3
#define MIS_SYSOP_SEC     4    /* contracts from here up may have one...    */
#define MIS_SYSOP_ODDS    3    /* ...one in so many                         */
#define MIS_SURGE_HEAL    3

/* Hidden loot. When a room is won the best searcher standing turns it over:
 * d20 + search. A locker falls to the best hand with locks, d20 + locks; a
 * safe only to the netrunner, for RAM and a quick-hack's roll. */
/* At this much of their health or less, a merc would rather lie low than
 * fight, so long as somebody fitter can carry on. Keeping their head down
 * makes them this much harder to hit. */
#define MIS_HURT_PCT     35
#define MIS_HUNKER_BONUS 3
#define MIS_BLADE_DMG    9     /* arm blades, through any armor           */
#define MIS_STASH_PCT    40    /* of rooms hide something                  */
#define MIS_SAFE_PCT     35    /* of those hide it in a safe               */
#define MIS_SEARCH_DC    15
#define MIS_LOCKS_DC     11
#define MIS_CRACK_MU      6    /* half on a mapped site                    */

enum StashKind { STASH_NONE = 0, STASH_LOCKER, STASH_SAFE };
enum StashState {
    STASH_HIDDEN = 0,
    STASH_FOUND,             /* a safe, waiting on the netrunner            */
    STASH_OPEN,
    STASH_JAMMED             /* the one try at it failed                    */
};
enum HaulKind { HAUL_CASH = 0, HAUL_GEAR, HAUL_ITEM, HAUL_ROM };

/* One a room, and one off a Sys-Op. */
#ifdef MIS_POD
#define MIS_HAULS   (MIS_ROOMS + 1)
#else
#define MIS_HAULS   MIS_ROOMS
#endif

/* One thing out of a locker or a safe. */
typedef struct {
    uint8_t kind;            /* enum HaulKind                               */
    uint8_t item;            /* gear byte, enum Consumable or RomId         */
    uint8_t sold;            /* settled: no room for it, or a spare         */
    uint16_t cash;           /* before difficulty                           */
} Haul;

#define MIS_UPLOADS     3
#define MIS_TGT_TURRET  MIS_FOES      /* a target: a foe slot, or this      */
#define MIS_TGT_RIG     (MIS_FOES + 1)   /* or this and the cell of a thing */
#define MIS_TARGETS     (MIS_TGT_RIG + FIELD_CELLS)     /* that goes off    */
#ifdef MIS_POD
#define MIS_TGT_POD     (MIS_TGT_RIG + MIS_CONSOLE_CELL)    /* or the pod   */
#endif
#define MIS_TGT_OP      0xF0          /* or their ghost, for one of yours   */

/* What the netrunner can do. The three quick-hacks go to a target through
 * mission_hack(); the rest are orders that go with a turn. */
enum MisAction {
    DO_WATCH = 0,
    DO_IFF,              /* quick-hack: the turret fires on its owners      */
    DO_OPTIC,            /* quick-hack: blinds a human                      */
    DO_SERVO,            /* quick-hack: freezes a machine or the turret     */
    DO_BATTERY,
    DO_JAMMER,
    DO_SPIKE,
    DO_PAYLOAD,          /* set off what the dash installed             */
    DO_ABORT,            /* pull them out                                   */
#ifdef MIS_GHOSTS
    DO_JOLT,             /* your ghost at theirs: a little, and sure        */
    DO_SNARE,            /* they lose their next turn                       */
    DO_SHOVE,            /* away from there                                 */
    DO_DUEL,             /* a round of the fight: see mission_dare()        */
#ifdef MIS_POD
    DO_MELT,             /* their pod soaks less from now on                */
    DO_COUNTER,          /* the gas out, or the drones down                 */
#endif
#endif
    DO_COUNT
};

/* Things that happened, in order, for the screen to play back. a and b are a
 * seat or a foe as the name says; v is damage or an action. */
enum MisEventType {
    EV_SHOT = 1,         /* a seat hits foe b for v                         */
    EV_MISS,             /* a seat misses foe b                             */
    EV_JAM,              /* a seat's JUNK weapon jams                       */
    EV_EMP,              /* a seat throws EMP at foe b for v                */
    EV_FRAG,             /* a seat throws frag, v to all                    */
    EV_SHOT_TURRET,      /* a seat hits the turret for v                    */
    EV_FOE_DOWN,         /* foe b                                           */
    EV_TURRET_DOWN,
    EV_FOE_HIT,          /* foe a hits seat b for v                         */
    EV_FOE_MISS,         /* foe a misses seat b                             */
    EV_TURRET_HIT,       /* the turret hits seat b for v                    */
    EV_SEAT_DOWN,        /* seat b                                          */
    EV_HACK_OK,          /* a = target, b = roll total, v = action          */
    EV_HACK_FAIL,        /* the same                                        */
    EV_HACK_LOST,        /* a = a target that went down first, v = action   */
    EV_TURNCOAT,         /* the turret hits foe b for v                     */
    EV_WAVE,             /* reinforcement in slot b; a = 1: by the Sys-Op   */
    EV_SWEEP,
    EV_ROOTED,           /* the Sys-Op is beaten                            */
    EV_LOCKED_OUT,       /* or won, and the crew has to pull out            */
    EV_ROUND,            /* a round: a = 1 to us, v = turns to hold         */
    EV_PHASE_TWO,
    EV_ROOM_CLEAR,
    EV_VAULT,            /* v = 1 siphoned, 2 carried out by the mule       */
    EV_WIPE,
    EV_ABORT,
    EV_REVIVE,           /* seat b is back up with v HP                   */
    EV_PAYLOAD,          /* a = which payload                             */
    EV_SEALED,           /* foe b is locked out of the fight              */
    EV_MOVE,             /* body a goes to cell v                         */
    EV_COVER,            /* the cover in cell b takes a hit, and is now v */
    EV_SURGE,            /* the vats knit them back together              */
    EV_SEARCH,           /* seat a turns the room over                    */
    EV_NOTHING,          /* and seat a comes up empty                     */
    EV_FOUND,            /* seat a finds enum StashKind v at cell b       */
    EV_OPENED,           /* haul b is out: seat a, or MIS_NONE: the deck  */
    EV_STUCK,            /* seat a, or MIS_NONE, failed to open it        */
    EV_HIDE,             /* seat a is badly hurt and takes cover          */
    EV_PATCH,            /* the medic sees to seat b, up to v HP          */
    EV_CYBER,            /* seat a's enum Cyberware b does its work: v is
                          * the HP a second heart leaves them with, or the
                          * foe arm blades cut for MIS_BLADE_DMG          */
    EV_THROW,            /* seat a throws ORD_FRAG or ORD_EMP v at cell b */
    EV_BLAST,            /* and it does v to body a (MIS_BODIES: turret)  */
    EV_DOWN,             /* seat a keeps their head down, as told         */
    EV_SHOT_RIG,         /* body a shoots at the thing in cell b; v = hit */
    EV_RIG,              /* the enum RigKind a in cell b goes off         */
    EV_SHORT,            /* and stops body a (MIS_BODIES: turret)         */
    EV_FOG,              /* or blinds body a                              */
    /* The ghosts: a is GHOST_YOU or GHOST_OP. */
    EV_DRIFT,            /* a is at cell v now                            */
    EV_GHOST,            /* a does action b to the other, for v           */
    EV_UNDO,             /* the Sys-Op frees target a; v = an upload lost */
    EV_TAMPER,           /* and sets off the thing in cell b              */
    EV_DARE,             /* and wants a duel                              */
    EV_REFUSE,           /* which you will not have, for v                */
    EV_DAZZLE,           /* and blinds seat a for a turn                  */
    EV_POD,              /* seat a (MIS_NONE: a blast) gets v through the
                          * pod; b = 1: misses it                         */
    EV_MELT,             /* the pod soaks v now                        */
    EV_BACK_IN,          /* the crew broke it, and you have v signal again */
    /* What a Sys-Op has in the room, for all of these by enum OpGear. */
    EV_GAS,              /* it comes out at cell b                          */
    EV_CHOKE,            /* seat b breathes it, for v                       */
    EV_CLEAR,            /* b (enum OpGear) is over; a = 1: your doing      */
    EV_LAUNCH,           /* v drones come out of the pod                    */
    EV_CRASH,            /* and all fall; a = 1: your doing                 */
    EV_WARD,             /* every guard has a shield that takes v           */
    EV_BLOCK,            /* foe b's takes v of a hit by seat a (MIS_NONE:
                          * by something else)                              */
    EV_LIGHTS,           /* the lights on the pod come on                   */
    EV_CHARGE,           /* seat a throws the charge they brought at the pod */
    EV_PROTO             /* haul b is off the Sys-Op just beaten            */
};

enum Ghost { GHOST_YOU = 0, GHOST_OP, GHOST_COUNT };

typedef struct {
    uint8_t type;
    uint8_t a;
    uint8_t b;
    uint8_t v;
} MisEvent;

typedef struct {
    uint8_t archetype;   /* into CORP_ENEMY_TABLE                           */
    uint8_t hp;          /* 0 = down, or an empty slot                      */
    uint8_t max_hp;
    uint8_t armor;
    uint8_t atk;
    uint8_t dmg;
    uint8_t is_tech;
    uint8_t frozen;      /* turns it cannot act                             */
    uint8_t blinded;     /* turns of -4 aim and no dodge                    */
    uint8_t spliced;
#ifdef MIS_POD
    uint8_t shield;      /* what it will still take, before they do         */
#endif
} Foe;

/* A quick-hack on its way. */
typedef struct {
    uint8_t action;      /* 0 = this slot is free                           */
    uint8_t target;
    uint8_t left;        /* turns until it lands                            */
    uint8_t time;        /* turns it takes                                  */
    uint8_t cost;        /* MU it is holding                                */
} Upload;

/* The kinds of place a fight happens in. Each has its own ground: see
 * field.c. */
enum MisPlace {
    PLACE_ALLEY, PLACE_GARAGE, PLACE_YARD, PLACE_LOBBY, PLACE_HALL,
    PLACE_STAIRS, PLACE_OFFICE, PLACE_LAB, PLACE_SUITE, PLACE_SERVERS,
    PLACE_ROOF, PLACE_VAULT, PLACE_COUNT
};

typedef struct {
    MissionDef def;
    uint8_t phase;       /* enum MisPhase                                   */
    uint8_t rule;        /* enum MisRule                                    */
    uint8_t story;       /* 0 or the story arc                              */
    uint8_t part;        /* of the arc, from 0                              */

    uint8_t room;
    uint8_t turn;        /* in this room                                    */
    uint8_t total_turns;
    uint8_t mapped;      /* bit n: hacks in room n are half price           */
    uint8_t alert;       /* one more defender a room                        */
    uint8_t spoofed;     /* NO_ENTANGLEMENTS has been used                  */
    uint8_t payload;     /* PAY_* waiting to be set off                     */
    uint8_t locked;      /* LOCKDOWN: a guard a room stays out              */
    uint8_t ram;
    uint8_t ram_max;

    Foe foe[MIS_FOES];
    uint8_t turret_hp;
    uint8_t turret_max;
    uint8_t turret_stun;
    uint8_t turret_ours; /* turns it still fires for the crew               */
    uint8_t turret_dmg;  /* and how hard                                    */
    uint8_t at[MIS_BODIES];      /* the cell each is in                     */
    uint8_t ground[FIELD_CELLS]; /* CELL_*; cover wears away                */
    Upload up[MIS_UPLOADS];
    uint8_t scout_bonus; /* earned at the curb, added to every quick-hack   */
    uint8_t kit;         /* bit n: SPEC_n's gear is in use                  */
    uint8_t revives;     /* the medic's, left                               */
    uint8_t hiding;      /* bit n: seat n is badly hurt and keeping down    */
    uint8_t frags;       /* in the heavy's pack                             */
    uint8_t fogged;      /* bit n: seat n cannot see to aim this turn       */
#ifdef MIS_ORDERS
    uint8_t open;        /* a turn is under way, and the crew in our hands  */
    uint8_t moved;       /* bit n: seat n has moved in it...                */
    uint8_t acted;       /* ...and has done all they can                    */
#endif
    uint8_t cyber[CAM_SQUAD_MAX];        /* bit n: CYB_n, for this job      */
    uint8_t hearts;      /* bit n: seat n's second heart is still to beat   */
    uint8_t vip_hp;
    uint8_t vip_max;     /* 0 = nobody to rescue here                       */
    uint8_t sysop;       /* 1 + enum DuelStyle: who has this room's system  */
    uint8_t rounds_won;  /* of the fight for it                             */
    uint8_t rounds_lost;
    uint8_t hold;        /* turns to the next round                         */
#ifdef MIS_GHOSTS
    uint8_t haunt[GHOST_COUNT];      /* the cell each ghost is in           */
    uint8_t signal[GHOST_COUNT];     /* what is left of them                */
    uint8_t signal_max[GHOST_COUNT];
    uint8_t held[GHOST_COUNT];       /* turns they can do nothing           */
    uint8_t open_to[GHOST_COUNT];    /* snared: the next jolt does double   */
    uint8_t drift;       /* cells yours can still go this turn              */
    uint8_t spent;       /* and which of its two things it has done, DID_*  */
    uint8_t dare;        /* enum Dare                                       */
    uint8_t op_wait;     /* turns until they may ask for a duel             */
    uint8_t op_tired;    /* they helped the guards last turn                */
    uint8_t op_calls;    /* guards they can still let in                    */
#ifdef MIS_POD
    uint8_t melted;      /* times the pod has been, MIS_MELT at most        */
    uint8_t gear_wait;   /* turns until they can use theirs (enum OpGear)   */
    uint8_t gas;         /* turns it has left                               */
    uint8_t gas_at;      /* the cell in the middle of it                    */
    uint8_t ward;        /* turns the shields have left                     */
    uint8_t lights;      /* and the lights                                  */
    uint8_t charged;     /* somebody has used a charge on the pod           */
    uint8_t gear_next;   /* what the Architect reaches for, from 0          */
#endif
#endif
    uint8_t boss_phase;
    uint8_t surge;       /* the vats are still feeding this room            */
    uint8_t swept;
    uint8_t vault;       /* 0 lost, 1 siphoned, 2 the mule's half           */
    uint8_t aborted;
    uint16_t siphon;     /* already paid, from a natural 20                 */

    uint8_t stash;       /* enum StashKind in this room                     */
    uint8_t stash_state; /* enum StashState                                 */
    uint8_t stash_cell;
    Haul stash_loot;     /* what is in it                                   */
    uint8_t hauls;
    Haul haul[MIS_HAULS];/* carried out so far, paid when the job ends      */
    uint16_t loot_rng;   /* its own dice, so searching changes no fight     */

    uint16_t rng;
    uint8_t events;
    MisEvent event[MIS_EVENTS];
} Mission;

/* Build the job on the books: the site, the wheelman's mood, the crew healed
 * and ready. Changes c->seed and c->trace. */
void mission_start(Mission *m, Campaign *c);

/* A hack is about to be played or auto-run. context is BJ_CTX_PRE_SCOUT at
 * the curb and BJ_CTX_LIVE_HACK inside. */
void mission_hack_config(const Mission *m, Campaign *c, BitJumperConfig *cfg,
                         uint8_t context);

/* The backdoor, planted from the Dead Drop once the job is taken: set up the
 * deck run, then keep what it won in c->job. mission_start() picks it up and
 * takes the crew straight inside. */
void mission_backdoor_config(Campaign *c, BitJumperConfig *cfg);
void mission_backdoor(Campaign *c, const BitJumperResult *r);

/* Leave the curb. r is the scout's result, or 0 to go in blind. */
void mission_scout(Mission *m, Campaign *c, const BitJumperResult *r);

/* 1 for the defenders who have to get beside somebody to hurt them. */
uint8_t mission_melee(uint8_t arch);
uint8_t mission_is_quickhack(uint8_t action);
uint8_t mission_cost(const Mission *m, uint8_t action);          /* MU      */
/* Whether the action is open at all; for a quick-hack, on any target. */
uint8_t mission_can(const Mission *m, const Campaign *c, uint8_t action);
uint8_t mission_can_hack(const Mission *m, const Campaign *c, uint8_t action,
                         uint8_t target);
/* Start a quick-hack on its way. Returns 1 if it went. */
uint8_t mission_hack(Mission *m, const Campaign *c, uint8_t action,
                     uint8_t target);
uint8_t mission_hack_time(const Mission *m, uint8_t action, uint8_t target);
uint8_t mission_hack_odds(const Mission *m, const Campaign *c);  /* percent */
void mission_turn(Mission *m, Campaign *c, uint8_t action);
void mission_next_room(Mission *m, Campaign *c);
#ifdef MIS_GHOSTS
/* 1 once the Sys-Op has beaten your ghost: no more hacks in that room, theirs
 * is unopposed and lets more guards in, and the job pays MIS_WIPED_PCT, with
 * the vault out of reach. The crew can still win it. */
#define MIS_WIPED_PCT    50
#ifndef MIS_ALARM
#define MIS_ALARM        2   /* guards, where there is room for them        */
#endif
#define mission_locked_out(m) ((m)->sysop && !(m)->signal[GHOST_YOU])
#else
/* 1 if the job is off because the Sys-Op won. */
#define mission_locked_out(m) \
    ((m)->phase == MIS_LOST && (m)->rounds_lost >= MIS_ROUNDS)
#endif

#ifdef MIS_GHOSTS
/* --- the ghosts ----------------------------------------------------------- */
/* You are in the van and they are at their desk, but in there both are ghosts:
 * they go through walls, no gun can touch them, and only a ghost can hurt a
 * ghost. A turn, each drifts and does two things at most: one in the world, for
 * its own side of the fight (a quick-hack of yours, or a trick of theirs), and
 * one in the net, to the other ghost. Yours both come out of the same RAM.
 * Beat them and the world is yours alone: hack all you like, with some of their
 * RAM, and nobody undoes it or lets more guards in. Nothing left of yours, and the hack has failed. */
#define DID_WORLD       1
#define DID_NET         2
#ifdef MIS_POD                   /* one thing or the other, not both        */
#define MIS_DID(m, what) ((m)->spent)
#else
#define MIS_DID(m, what) ((m)->spent & (what))
#endif
#define MIS_DRIFT       4    /* cells a turn, for either                    */
#define MIS_REACH       3    /* of a jolt or a snare                        */
#define MIS_NEAR        1    /* beside: for the rest. A hack that takes     */
                             /* more than a turn is one sooner from there   */
#define MIS_JOLT        7    /* plus the deck's CPU                         */
#define MIS_SHOVE       3
#define MIS_SHOVE_FAR   4    /* cells                                       */
#define MIS_ROOT_MU     10   /* RAM back for beating them                   */
#define MIS_REFUSE_PCT  10   /* of all your signal, for turning them down   */
#define MIS_DARE_WAIT   3    /* turns after a duel, or a refusal            */

enum Dare {
    DARE_NONE = 0,
    DARE_ASKED,          /* the Sys-Op wants a duel: yes or no?             */
    DARE_ON              /* a round is about to be fought                   */
};

#ifdef MIS_POD
/* The Sys-Op themself is in the room, in a pod at the console, and what gets
 * through to them there comes off their signal. Its armor soaks so much of
 * every hit, which is all of a plain round or a frag, and it is shielded from
 * EMP as well. A breacher gets through some of it, and AP rounds most.
 * Melting it lets in everybody. Break it while you are locked out, and you
 * are back in. */
#define MIS_MELT        2
#define MIS_BACK_PCT    25   /* of your signal, when the crew lets you in   */
uint8_t mission_pod_soak(const Mission *m);
/* And what it would, melted once more. */
uint8_t mission_pod_next(const Mission *m);
/* A Sys-Op has a prototype on them one time in so many, and so, rarely, does a
 * safe. */
#define MIS_PROTO_ODDS  4
#define MIS_CHARGE_DMG  14   /* a charge, whatever the pod is made of: one  */
                             /* to a pod, there is only so much door         */
/* Whether a merc has one, and is near enough to use it. */
uint8_t mission_charge(const Mission *m, const Campaign *c, uint8_t seat);
/* What a shot, or a throw (ORD_FRAG, ORD_EMP), does to them in there. With a
 * charge to throw, that is what a shot is. */
uint8_t mission_pod_shot(const Mission *m, const Campaign *c, uint8_t seat);
uint8_t mission_pod_throw(const Mission *m, uint8_t order);
/* Whether anybody standing has something that would. */
uint8_t mission_pod_open(const Mission *m, const Campaign *c);
#define MIS_POD_BIT     (1u << (MIS_BODIES + 1))  /* in mission_caught()    */

/* What each Sys-Op has in the room besides, and turning it on is their whole
 * turn. Gas starts small, has spread a turn later and lasts three: whoever of
 * the crew is in it when a turn ends gets hurt, whatever they wear. The guards
 * have masks. Drones come two at a time, and over any cover; there are only so
 * many. Shields go up round all the guards, take so much each and last three
 * turns; an EMP shorts out those it reaches. The lights are on the pod, for
 * three turns, and go over anything but a wall: whoever of the crew can see it
 * aims badly and is easier to hit. The Architect has the lot, and takes them in
 * turn.
 * DO_COUNTER is your answer to any of it, and to all of it at once. */
enum OpGear {
    GEAR_NONE = 0, GEAR_GAS, GEAR_DRONES, GEAR_WARD, GEAR_LIGHTS, GEAR_ALL,
    GEAR_KINDS_OP
};
#define MIS_GAS_TURNS   3
uint8_t mission_gear(uint8_t sysop);     /* Mission.sysop or mission_sysop() */
/* What of it is doing something now: GEAR_ALL if it is more than one. */
uint8_t mission_gear_up(const Mission *m);
uint8_t mission_lit(const Mission *m, uint8_t cell);     /* the lights are on */
uint8_t mission_in_light(const Mission *m, uint8_t cell);/* and if they were  */
/* 1 if it gets whoever is there at the end of this turn, 2 the next, or 0. */
uint8_t mission_gassed(const Mission *m, uint8_t cell);
/* The same of any gas: so many turns of it left, around that cell. */
uint8_t mission_gas_over(const Mission *m, uint8_t gas, uint8_t at,
                         uint8_t cell);
uint8_t mission_gas_dmg(const Mission *m);
#define MIS_LIGHT_AIM   20   /* percent off the aim of whoever is in it     */
uint8_t mission_swarm(const Mission *m);         /* drones up               */
#endif

/* What one of the four would take off the Sys-Op from here. By their console
 * a jolt does half. */
uint8_t mission_strike_dmg(const Mission *m, const Campaign *c,
                           uint8_t action);
/* Whether your ghost can get beside a target this turn. */
uint8_t mission_near(const Mission *m, uint8_t target);
/* Your ghost to a cell within m->drift of it. 1 if it went. */
uint8_t mission_haunt(Mission *m, uint8_t cell);
/* One of the first three, there and then: a turn does it too, but you need not
 * wait for one. 1 if it was done. */
uint8_t mission_strike(Mission *m, Campaign *c, uint8_t action);
/* Start a duel. They never say no. It is due at once; 1 if it is on. */
uint8_t mission_dare(Mission *m, const Campaign *c);
/* They have asked for one, and nothing else happens until you answer. */
#define mission_dared(m) ((m)->phase == MIS_COMBAT && (m)->dare == DARE_ASKED)
uint8_t mission_refusal(const Mission *m);       /* what a no would cost    */
void mission_answer(Mission *m, uint8_t yes);
#endif

/* What a merc can be told: to move, once a turn and first, and then one of the
 * others, which ends their part in it. */
enum MisOrder {
    ORD_MOVE = 0,        /* where = a cell                                  */
    ORD_SHOOT,           /* a target                                        */
    ORD_FRAG,            /* a cell                                          */
    ORD_EMP,             /* a cell                                          */
    ORD_KEEP_DOWN,       /* MIS_HUNKER_BONUS until their next turn          */
    ORD_DECIDE,          /* what they would do left to themselves           */
    ORD_COUNT
};

/* --- what goes off -------------------------------------------------------- */
#define MIS_BLAST   1    /* how far a throw reaches, all round              */
#define MIS_THROW_DMG 14 /* a frag that was aimed                           */
#define MIS_EMP_DMG   18 /* and an EMP, to machines                         */
#define MIS_RIG_DMG   10 /* a drum, a battery or a car going up             */

/* What a frag, an EMP or a shot at the thing in that cell would do, with
 * whatever else it sets off: for each cell, HARM_* bits. Good until the next
 * call of anything here. */
#define HARM_BLAST  1
#define HARM_SHORT  2
#define HARM_FOG    4
#define HARM_THROWN 8    /* where a throw itself lands                      */
const uint8_t *mission_spread(const Mission *m, uint8_t order, uint8_t cell);
/* Bit n: body n is hurt by that, friend or foe. Bit MIS_BODIES is the
 * turret. */
uint16_t mission_caught(const Mission *m, const Campaign *c, uint8_t order,
                        uint8_t cell);

#ifdef MIS_ORDERS
/* --- giving the orders ---------------------------------------------------- */
#define MIS_MOVE    2    /* cells                                           */
#define MIS_THROW   5    /* how far, to somewhere in sight                  */

/* A turn: action is the netrunner's, as for mission_turn(). Then the orders,
 * in any order; whoever got none by the end of it decides for themselves.
 * Each of these leaves what came of it in m->event. */
void mission_open_turn(Mission *m, Campaign *c, uint8_t action);
uint8_t mission_order(Mission *m, Campaign *c, uint8_t seat, uint8_t order,
                      uint8_t where);            /* 1 if it could be done   */
void mission_close_turn(Mission *m, Campaign *c);

/* Nobody and nothing left to fight, whatever orders are still to give. */
uint8_t mission_room_quiet(const Mission *m);
/* Whether a merc still has this open to them, somewhere or other, in this turn
 * or if it is over in the next. */
uint8_t mission_can_order(const Mission *m, const Campaign *c, uint8_t seat,
                          uint8_t order);
/* Frags or EMPs within a merc's reach. */
uint8_t mission_throws(const Mission *m, const Campaign *c, uint8_t seat,
                       uint8_t order);
/* A thing that goes off counts only while that would do some good. */
uint8_t mission_in_sight(const Mission *m, const Campaign *c, uint8_t seat,
                         uint8_t target);
/* The chance in a hundred of hitting it, and what that would do. */
uint8_t mission_shot(const Mission *m, const Campaign *c, uint8_t seat,
                     uint8_t target, uint8_t *dmg);
/* The steps to every cell a merc can move to, and FIELD_NONE for the rest. */
void mission_reach(const Mission *m, const Campaign *c, uint8_t seat,
                   uint8_t *steps);
uint8_t mission_can_throw(const Mission *m, uint8_t seat, uint8_t cell);
/* What they would pick themselves: a target, or MIS_NONE; a cell to go to;
 * and one to throw at, or MIS_NONE if it would do no good. */
uint8_t mission_best_shot(const Mission *m, const Campaign *c, uint8_t seat);
uint8_t mission_best_move(const Mission *m, const Campaign *c, uint8_t seat);
uint8_t mission_best_throw(const Mission *m, const Campaign *c, uint8_t seat,
                           uint8_t order);
#endif

/* --- the Sys-Op ----------------------------------------------------------- */
/* Who a job's last room has at the console: 1 + enum DuelStyle, or 0. story
 * and part are the job's, from Offer and Campaign. */
uint8_t mission_sysop(uint8_t corp, uint8_t sec, uint16_t seed,
                      uint8_t story, uint8_t part);
/* 1 when the next thing to happen is a round (or, with ghosts, an answer to
 * whether there is to be one): no turn can be taken. */
uint8_t mission_duel_due(const Mission *m);
/* The round about to be fought. (This and the odds are in sysop.c.) */
void mission_duel_config(const Mission *m, Campaign *c, DuelConfig *cfg);
/* The same for a job not started yet, to see how it looks: enum DuelOdds.
 * marks is how far the backdoor got. */
uint8_t mission_duel_odds(const Campaign *c, uint8_t sysop, uint8_t sec,
                          uint8_t marks);
/* How it went, and the ticks it took. Two won take the system, two lost and
 * the crew is out. With ghosts, each takes half of all the loser's signal. */
void mission_round(Mission *m, Campaign *c, uint8_t won, uint16_t ticks);

/* The safe found in a room just won: what it costs to try, whether it can be
 * tried, and the one try. */
uint8_t mission_crack_cost(const Mission *m);
uint8_t mission_safe_waiting(const Mission *m);
uint8_t mission_can_crack(const Mission *m);
void mission_crack(Mission *m, Campaign *c);

uint8_t mission_crew_standing(const Campaign *c);
const char *mission_room_name_at(const Mission *m, uint8_t room);
/* What kind of place it is, for the cam to draw: enum MisPlace. */
uint8_t mission_place_at(const Mission *m, uint8_t room);
const char *mission_room_name(const Mission *m);

/* --- settling up --------------------------------------------------------- */
/* What came of the vault. */
enum Cache {
    CACHE_NONE = 0,      /* never reached, or the job was lost              */
    CACHE_CASH,          /* paydata                                         */
    CACHE_MULE,          /* no RAM to siphon it: the mule brought half      */
    CACHE_GEAR,          /* cache_item is a gear byte, now in the stash     */
    CACHE_GEAR_SOLD,     /* the same, but the stash was full                */
    CACHE_ROM,           /* cache_item is a RomId, now on the deck          */
    CACHE_ROM_SPARE      /* already on the deck: took the cash instead      */
};

/* The after-action ledger. */
typedef struct {
    uint8_t won;
    uint8_t mission;     /* the story mission won, 1..10, or 0              */
    uint8_t act_done;    /* the story arc this finished, or 0               */
    uint8_t fixer_id;    /* whose job it was                                */
    uint8_t new_fixer;   /* one who picks up from now on, + 1, or 0         */
    uint8_t downs;
    uint8_t free_care;   /* nothing to pay the doctor                       */
    uint8_t fixer_pct;
    uint8_t crew_pct;
    uint8_t driver_pct;
    uint8_t hot;         /* pulled out, and the driver got them paid        */
#ifdef MIS_GHOSTS
    uint8_t wiped;       /* won, but the Sys-Op kept part of the pay        */
#endif
    uint8_t driver_up;   /* their new level, or 0                           */
    uint16_t driver_new; /* DRV_* bits that showed with it                  */
    uint32_t driver;
    uint32_t expenses;   /* what the driver billed                          */
    uint8_t laid;        /* bit n: seat n went down and has gone home       */
    SquadMember was[CAM_SQUAD_MAX];  /* the crew that did the job           */
    uint32_t pay;
    uint32_t vault;      /* cash from the vault, whatever it held           */
    uint32_t bonus;      /* a story mission's reward                        */
    uint32_t fixer;
    uint32_t crew;
    uint32_t medivac;
    uint16_t siphon;
    uint8_t cache;       /* enum Cache                                      */
    uint8_t cache_item;
    /* what came with a story mission */
    uint8_t prize_rom;   /* RomId, or 0                                     */
    uint8_t prize_autorun;       /* AUTORUN.SH version, or 0                */
    uint8_t prize_gear;          /* gear byte, or 0                         */
    uint8_t prize_sold;          /* it would not fit, so it was sold        */
    uint8_t prize_perk;          /* PERK_*, or 0                            */
    uint8_t prize_kits;          /* trauma kits handed over                 */
    /* out of lockers and safes: kept if the job is won or the crew pulled */
    uint8_t hauls;
    Haul haul[MIS_HAULS];
    uint32_t found;              /* cash from them, and from what was sold  */
    /* progress */
    uint8_t xp;          /* to the netrunner and everyone on the crew       */
    uint8_t levelled;    /* bit 0 the netrunner, bit 1 + n seat n           */
    uint16_t cred;       /* Street Cred before this job                     */
    uint8_t trace;       /* when the job ended, before the night passed     */
    uint8_t new_act;     /* a story arc this opened up, or 0                */
    uint8_t new_district;        /* 2..4, or 0                              */
} Tally;

/* Pay out or pay up, hand out the vault and any prizes, give experience,
 * close the job and end the day. */
void mission_settle(const Mission *m, Campaign *c, Tally *out);
/* What comes with winning story mission i (0..CAM_MISSIONS - 1), apart from
 * the cash. */
void mission_story_prize(Campaign *c, uint8_t i, Tally *out);

/* --- story sites --------------------------------------------------------- */
#define STORY_PARTS  CAM_MISSIONS
#define STORY_ROOMS  3

typedef struct {
    const char *name;
    uint8_t foe[MIS_GUARDS];     /* archetypes; MIS_NONE ends the list      */
    uint8_t turret;
    uint8_t place;               /* enum MisPlace                           */
} StoryRoom;

typedef struct {
    uint8_t rooms;
    uint8_t rule;                /* enum MisRule                            */
    StoryRoom room[STORY_ROOMS];
} StoryMap;

extern const StoryMap STORY_MAPS[STORY_PARTS];
const StoryMap *story_map(uint8_t arc, uint8_t part);

#endif /* MISSION_H */
