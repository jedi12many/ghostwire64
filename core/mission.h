/*
 * The job itself (Phase 3, milestone 3A): curbside, scout, room by room
 * combat, the netrunner's live hacks and the story rules. Portable C99: no
 * floats, heap or platform headers. A shell draws it and plays the hacks.
 *
 * The squad fights on its own: the first two seats hold cover and the other
 * two flank, and they patch themselves up a little between rooms. Each turn the netrunner, out in the van, picks
 * one thing to do; then the mercs act, then the defenders. Dice follow the
 * balance simulator, with the gear and software rules of the design documents.
 */
#ifndef MISSION_H
#define MISSION_H

#include <stdint.h>

#include "campaign.h"
#include "hub.h"

#define MIS_FOES    PG_MAX_ENEMIES
#define MIS_VIP     CAM_SQUAD_MAX     /* the captive's "seat"               */
#define MIS_EVENTS  48
#define MIS_NONE    0xFF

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
    RULE_UPLINK,         /* last room: hold while the console uploads       */
    RULE_VIP,            /* last room: walk a captive out                   */
    RULE_AIRGAP,         /* last room cannot be mapped from the curb        */
    RULE_BOSS            /* last room: the mech, then the duel              */
};

#define MIS_SWEEP_TURNS   12
#define MIS_SWEEP_TRACE   30
#define MIS_VIP_HP        18
#define MIS_UPLINK_TURNS  2

/* What the netrunner can do with a turn. */
enum MisAction {
    DO_WATCH = 0,
    DO_IFF,              /* a hack: the turret fires on its owners          */
    DO_OPTIC,            /* a hack: blinds the humans                       */
    DO_SERVO,            /* a hack: freezes the machines                    */
    DO_CONSOLE,          /* a hack: the uplink, or the duel                 */
    DO_BATTERY,
    DO_JAMMER,
    DO_SPIKE,
    DO_ABORT,            /* pull them out                                   */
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
    EV_HACK_OK,          /* v = action                                      */
    EV_HACK_FAIL,        /* v = action                                      */
    EV_TURNCOAT,         /* the turret hits foe b for v                     */
    EV_WAVE,             /* reinforcement in slot b                         */
    EV_SWEEP,
    EV_UPLINK,           /* the upload finished                             */
    EV_PHASE_TWO,
    EV_ROOM_CLEAR,
    EV_VAULT,            /* v = 1 siphoned, 2 carried out by the mule       */
    EV_WIPE,
    EV_ABORT
};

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
} Foe;

typedef struct {
    MissionDef def;
    uint8_t phase;       /* enum MisPhase                                   */
    uint8_t rule;        /* enum MisRule                                    */
    uint8_t story;       /* 0 or the act                                    */
    uint8_t part;        /* of the act, from 0                              */

    uint8_t room;
    uint8_t turn;        /* in this room                                    */
    uint8_t total_turns;
    uint8_t mapped;      /* bit n: hacks in room n are half price           */
    uint8_t alert;       /* one more defender a room                        */
    uint8_t spoofed;     /* NO_ENTANGLEMENTS has been used                  */
    uint8_t ram;
    uint8_t ram_max;

    Foe foe[MIS_FOES];
    uint8_t turret_hp;
    uint8_t turret_max;
    uint8_t turret_stun;
    uint8_t vip_hp;
    uint8_t vip_max;     /* 0 = nobody to rescue here                       */
    uint8_t console;     /* this room needs the console                     */
    uint8_t uploading;   /* turns left once it is running                   */
    uint8_t boss_phase;
    uint8_t swept;
    uint8_t vault;       /* 0 lost, 1 siphoned, 2 the mule's half           */
    uint8_t aborted;
    uint16_t siphon;     /* already paid, from a natural 20                 */

    uint16_t rng;
    uint8_t events;
    MisEvent event[MIS_EVENTS];
} Mission;

/* Build the job on the books: the site, the wheelman's mood, the crew healed
 * and ready. Changes c->seed, c->trace and c->vehicle.mishap. */
void mission_start(Mission *m, Campaign *c);

/* A hack is about to be played or auto-run. context is BJ_CTX_PRE_SCOUT at
 * the curb and BJ_CTX_LIVE_HACK inside. */
void mission_hack_config(const Mission *m, Campaign *c, BitJumperConfig *cfg,
                         uint8_t context);

/* Leave the curb. r is the scout's result, or 0 to go in blind. */
void mission_scout(Mission *m, Campaign *c, const BitJumperResult *r);

uint8_t mission_is_hack(uint8_t action);
uint8_t mission_cost(const Mission *m, uint8_t action);          /* MU      */
uint8_t mission_can(const Mission *m, const Campaign *c, uint8_t action);
/* One turn. r is the hack's result for a hack, else 0. */
void mission_turn(Mission *m, Campaign *c, uint8_t action,
                  const BitJumperResult *r);
void mission_next_room(Mission *m, Campaign *c);

uint8_t mission_crew_standing(const Campaign *c);
const char *mission_room_name(const Mission *m);

/* --- settling up --------------------------------------------------------- */
/* A plain tally until the after-action ledger of milestone 3B. */
typedef struct {
    uint8_t won;
    uint8_t act_done;    /* the act this finished, or 0                     */
    uint8_t downs;
    uint32_t pay;
    uint32_t vault;
    uint32_t bonus;      /* for finishing an act                            */
    uint32_t fixer;
    uint32_t crew;
    uint32_t medivac;
    uint16_t siphon;
} Tally;

/* Pay out or pay up, give experience, close the job and end the day. */
void mission_settle(const Mission *m, Campaign *c, Tally *out);

/* --- story sites --------------------------------------------------------- */
#define STORY_PARTS  12
#define STORY_ROOMS  3

typedef struct {
    const char *name;
    uint8_t foe[MIS_FOES];       /* archetypes; MIS_NONE ends the list      */
    uint8_t turret;
} StoryRoom;

typedef struct {
    uint8_t rooms;
    uint8_t rule;                /* enum MisRule                            */
    StoryRoom room[STORY_ROOMS];
} StoryMap;

extern const StoryMap STORY_MAPS[STORY_PARTS];
const StoryMap *story_map(uint8_t act, uint8_t part);

#endif /* MISSION_H */
