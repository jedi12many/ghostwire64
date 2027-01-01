/*
 * The job on screen: a HUD with the squad down the right, the netrunner's
 * views in the middle (Mission Cam, Dossier, Map, Deck) and a log below. The
 * crew fights on its own, a turn at a time against the clock, while the player
 * picks targets and uploads quick-hacks; the clock pauses and changes speed.
 * Or the player takes the crew over (lead), and there is no clock: each of them
 * gets a move and one thing more, then the others have their turn.
 * The rules are in core/mission.c. mission_ui.c runs it and mission_draw.c
 * draws it. No Raylib here, so tests can drive it.
 */
#ifndef MISSION_UI_H
#define MISSION_UI_H

#include <stdint.h>

#include "duel_draw.h"
#include "mission.h"
#include "scene.h"
#include "shell.h"
#include "ui_keys.h"

/* The orders as a row of icons under the room, with a card beside it about
 * whoever or whatever they are about. A build with MIS_LIST has the list there
 * was before that. */
#ifndef MIS_LIST
#define MIS_ICONS
#endif

enum MissionView {
    MV_MENU = 0,         /* in the van, watching and giving orders          */
    MV_HACK,             /* at the deck, in the dash                        */
    MV_DUEL,             /* and in a round with the Sys-Op                  */
    MV_TALLY             /* settled up                                      */
};

/* What a row of the command list does: an action of the netrunner's (enum
 * MisAction), or one of these. */
enum MissionCmd {
    CMD_NEXT = DO_COUNT, CMD_SETTLE,
    CMD_HOME, CMD_RUN, CMD_SPEED,
    CMD_NOTE,            /* not an order: says why there is no hack      */
    CMD_PAGE,            /* turn over the after-action ledger            */
    CMD_CRACK,           /* try the safe the crew found                  */
    CMD_DUEL,            /* on with the next round                       */
    /* With the crew in hand: what to do, for the one whose turn it is. */
    CMD_SHOOT, CMD_MOVE, CMD_THROW, CMD_DOWN, CMD_DECIDE,
    CMD_DECK,            /* the hacks and gadgets                        */
    CMD_LEAD,            /* take the crew over, or leave them to it      */
    CMD_DO,              /* there, on that one                           */
    CMD_OTHER,           /* the next target, or the other grenade        */
    CMD_BACK,
#ifdef MIS_GHOSTS
    CMD_HAUNT,           /* your ghost, to somewhere else                */
    CMD_WAIT,            /* nothing else for it to do this turn          */
#endif
    CMD_SKIP,            /* on to what comes of it                       */
    /* With icons, what there is no room for on the first row. */
    CMD_MORE, CMD_MAP, CMD_CREW,
#ifdef MIS_GHOSTS
    CMD_ACCEPT, CMD_REFUSE,      /* the duel the Sys-Op wants            */
#endif
    CMD_COUNT
};

/* What is being picked on the cam, for an order. */
enum MissionPick { PICK_NONE = 0, PICK_SHOT, PICK_MOVE, PICK_FRAG, PICK_EMP,
                   PICK_GHOST, PICK_COUNT };

/* Anyone or anything with a place on the cam. */
#define WHO_SEAT      0                          /* + seat                  */
#define WHO_VIP       (WHO_SEAT + CAM_SQUAD_MAX)
#define WHO_FOE       (WHO_VIP + 1)              /* + foe slot              */
#define WHO_TURRET    (WHO_FOE + MIS_FOES)
#define WHO_CONSOLE   (WHO_TURRET + 1)
#define WHO_RIG       (WHO_CONSOLE + 1)          /* + the cell it is in     */
#ifdef MIS_GHOSTS
#define WHO_GHOST     MIS_TGT_OP                 /* + enum Ghost            */
#define WHO_TARGET(t) \
    ((uint8_t)((t) < MIS_FOES ? WHO_FOE + (t) \
             : (t) < MIS_TGT_RIG ? WHO_TURRET \
             : (t) == MIS_TGT_OP ? WHO_GHOST + GHOST_OP \
                                 : WHO_RIG + (t) - MIS_TGT_RIG))
#else
#define WHO_TARGET(t) \
    ((uint8_t)((t) < MIS_FOES ? WHO_FOE + (t) \
             : (t) < MIS_TGT_RIG ? WHO_TURRET : WHO_RIG + (t) - MIS_TGT_RIG))
#endif

/* Whether a target is something in the room that can be set off. */
#ifdef MIS_POD
#define MU_RIG(t)     ((t) >= MIS_TGT_RIG && (t) != MIS_TGT_POD)
#else
#define MU_RIG(t)     ((t) >= MIS_TGT_RIG)
#endif

#define SLOT_TARGET   6      /* the dossier's page for what is targeted     */

#ifdef MIS_ICONS
#ifdef GW_C64
#define MU_LOG        6      /* on the right, under the card                */
#else
#define MU_LOG        12
#endif
#else
#define MU_LOG        3
#endif
#define MU_COLS       26     /* of the middle pane                          */
#ifdef MIS_POD
#define MU_CMDS       15
#else
#define MU_CMDS       12
#endif
#define MU_ROWS       5      /* commands on screen at once                  */
#define MU_KEYS       7      /* or as icons                                 */
#ifdef GW_C64                /* whole cells                                 */
#define MU_KEYS_Y     104
#define MU_KEYS_TALL  32
#define MU_HINT_Y     136
#else
#define MU_KEYS_Y     106    /* those are here in the pane...               */
#define MU_KEYS_TALL  30
#define MU_HINT_Y     141    /* ...and what the one picked does, in words   */
#endif
#define MU_STRIP_Y    168    /* you and the driver, then the crew two by two */
#define MU_STRIP_TALL 16
#define MU_STRIP_STEP 72
#define MU_FX         48
#define MU_SPEEDS     4
/* The pages of the after-action ledger. The finds and the level ups are only
 * there when there is something on them. */
enum LedgerPage {
    PAGE_MONEY = 0, PAGE_SPOILS, PAGE_FINDS, PAGE_CREW, PAGE_LEVELS, PAGE_KINDS
};

/* Gunfire, blasts, hacks, splinters and the damage done. */
enum FxKind { FX_NONE = 0, FX_SHOT, FX_MISS, FX_RING, FX_BOOM, FX_HACK,
              FX_FAIL, FX_POP, FX_CHIP, FX_HURT, FX_SLASH, FX_CLOUD };

typedef struct {
    uint8_t kind;        /* enum FxKind                                     */
    uint8_t age;
    uint8_t life;
    uint8_t color;
    uint8_t value;               /* the damage, for FX_HURT                */
    int16_t x0, y0, x1, y1;      /* pane-local                             */
} Fx;

typedef struct {
    Mission m;
    Tally tally;
    uint8_t page;        /* of the ledger, from 0                           */
    uint16_t best;       /* days the best win took before this one, or 0    */
    Shell sh;            /* the minigame's pane                             */
    uint8_t view;        /* enum MissionView                                */
    uint8_t tab;         /* UI_MODE_*                                       */
    uint8_t slot;        /* the dossier's subject: 0-5, or SLOT_TARGET      */
    uint8_t target;      /* foe slot, MIS_TGT_TURRET (_OP), or MIS_NONE     */
    uint8_t confirm;     /* pulling out wants a second press                */
    uint8_t pending;     /* what the deck run is for; DO_COUNT = backdoor   */
    uint8_t mark;            /* dash marks announced so far                */
    uint8_t done;        /* the player is finished with this job            */
    char purse[8];

    /* the command list as it stands */
    uint8_t count;
    uint8_t cmd[MU_CMDS];
    uint8_t dim[MU_CMDS];
    char label[MU_CMDS][MU_COLS + 1];
    uint8_t chosen;      /* the command under the cursor                    */
    uint8_t cursor;
    uint8_t scroll;

    /* the clock */
    uint8_t paused;
#ifdef MIS_GHOSTS
    uint8_t ask;         /* enum MissionAsk: the clock waits for your ghost */
    uint8_t ask_from;    /* the target to go back to after that             */
#endif
    uint8_t speed;       /* 0..MU_SPEEDS-1                                  */
    uint8_t order;       /* queued for the next turn; DO_WATCH = nothing    */
    uint8_t panel;       /* the cursor is on this view, from 1, not the list */
    uint16_t frames;     /* into this turn                                  */
    uint8_t shown;       /* events told so far                              */
    uint8_t wait;

    /* what the cam has seen so far, behind the rules while a turn plays */
    uint8_t foe_hp[MIS_FOES];
    uint8_t seat_hp[CAM_SQUAD_MAX];
    uint8_t turret_hp;
    uint8_t vip_hp;
    char names[MIS_FOES][12];
    char log[MU_LOG][UI_COLS + 1];
    Fx fx[MU_FX];

    /* where everyone is on the cam, by WHO_*: the cell they are making for
     * and how far they have got */
    uint8_t at[MIS_BODIES];
    int16_t x[MIS_BODIES], y[MIS_BODIES];
    uint8_t pace[MIS_BODIES];    /* pixels a frame                          */
    uint8_t reel[MIS_BODIES];    /* frames left staggering from a hit       */
    uint8_t ground[FIELD_CELLS]; /* as the cam has seen it                  */
#ifdef MIS_GHOSTS
    uint8_t haunt[GHOST_COUNT];  /* the ghosts, in the same way             */
    int16_t gx[GHOST_COUNT], gy[GHOST_COUNT];
    uint8_t signal[GHOST_COUNT];
#endif
#ifdef MIS_POD
    uint8_t podded;      /* there is a pod in here, or what is left of it   */
    uint8_t gas, gas_at; /* as the cam has seen it                          */
    uint8_t lights;
    uint8_t shield[MIS_FOES];
#endif
    SceneDamage damage;
    uint8_t stash_mark;  /* enum StashState as the cam has seen it          */
    uint8_t finder;      /* the seat that found it                          */
    uint8_t safe_odds;   /* of cracking it, as the list shows them          */

    /* Bit Jumper runs at 50 Hz inside a 60 Hz shell */
    uint8_t clock;
    uint8_t held;
    uint8_t tapped;
    uint8_t deaf;        /* ignore the press that opened the deck           */
    uint8_t due;         /* frames the Sys-Op has been kept waiting         */
    uint8_t numb;        /* frames left of ignoring OK, after a round       */
    uint8_t drill;       /* training: the deck alone, and nothing counts    */
    DuelView dv;
#ifdef MIS_ORDERS
    uint8_t lead;        /* the player gives the orders                     */
    uint8_t seat;        /* whose turn it is                                */
    uint8_t deck;        /* the menu is the netrunner's                     */
    uint8_t want;        /* a CMD_ to start on when all has been told       */
    uint8_t pick;        /* enum MissionPick                                */
    uint8_t spot;        /* the cell it is on, unless it is a target        */
    uint8_t lit[FIELD_CELLS];    /* where it can go                         */
    uint8_t asked[8];    /* what the next two were worked out for           */
    uint8_t shots;       /* targets in sight of the seat                    */
    uint8_t throws;      /* there is something in reach of a throw          */
    uint8_t aimed[2];    /* and the pick and the cell that these are for    */
    uint16_t hurt;       /* who would be caught, as mission_caught()        */
    uint8_t area[FIELD_CELLS];   /* and what would go up, HARM_* bits       */
#endif
#ifdef MIS_ICONS
    uint8_t more;        /* the second row of icons is up                   */
    uint8_t rooted;      /* frames left of telling that the Sys-Op is beaten */
#endif
} MissionUi;

#ifdef MIS_GHOSTS
/* Whether this turn has stopped for your ghost. */
enum MissionAsk {
    ASK_NOT_YET = 0,
    ASK_WAITING,         /* and it goes on as soon as the player has chosen */
    ASK_OVER             /* a new room waits anyway: once is enough         */
};
#endif

/* Start the job on the books. */
void mission_ui_begin(MissionUi *u, Campaign *c);
/* Just the deck, to plant the backdoor on the job taken; quick lets
 * AUTORUN.SH do it. u->done comes up when the player is through with it, and
 * u->pending stays DO_COUNT. */
void mission_ui_backdoor(MissionUi *u, Campaign *c, uint8_t quick);
/* The same with nothing at stake, against security level c->job.sec: a dash,
 * or with 1 + DS_* a fight, best of three. u->done again, and then it is
 * bj_result, or u->m.rounds_won and _lost, that say how it went. */
void mission_ui_drill(MissionUi *u, Campaign *c, uint8_t sysop);
/* key is an enum UiKey. Settling up changes *c and sets the tally view. */
void mission_ui_key(MissionUi *u, Campaign *c, int key, char ch);
void mission_ui_click(MissionUi *u, Campaign *c, int x, int y);
/* Once per 60 Hz frame; held and tapped are BJ_IN_* for the minigame. */
void mission_ui_frame(MissionUi *u, Campaign *c, uint8_t held,
                      uint8_t tapped);
void mission_ui_draw(MissionUi *u, const Campaign *c);
/* 1 while a hack is at the deck, for the soundtrack. */
uint8_t mission_ui_hacking(const MissionUi *u);
/* The text of the selected command, for tests. */
const char *mission_ui_selected(MissionUi *u, const Campaign *c);

/* Between the two halves. */
#ifdef MIS_ORDERS
/* The crew is in the player's hands, in a fight. */
uint8_t mission_ui_leading(const MissionUi *u);
/* Something is still happening on the cam. */
uint8_t mission_ui_playing(const MissionUi *u);
#endif
void mission_ui_commands(MissionUi *u, const Campaign *c);
#ifdef MIS_ICONS
/* How many icons are on screen, from u->scroll on, and how far apart. */
int mission_ui_keys(MissionUi *u, int *step);
/* Where a UI_SLOT_* has its badge, on the screen. */
void mission_ui_strip_at(int slot, int *x, int *y);
/* What the seat up could shoot at from there. */
uint8_t mission_ui_can_hit(const MissionUi *u, const Campaign *c,
                           uint8_t target);
#endif
#ifdef MIS_GHOSTS
/* One of the ghosts, by its middle, on the screen. On the C64 it goes to the
 * nearest cells, and which + 2 is the same one snared. */
void mission_ghost_draw(int x, int y, int scale, uint8_t which,
                        unsigned clock);
#endif
/* Where WHO_* is on the cam just now, pane-local. */
void mission_ui_spot(const MissionUi *u, uint8_t who, int *x, int *y);
/* 1 once a turn: the clock shows on the screen. */
uint16_t mission_ui_turn_frames(const MissionUi *u);
const char *mission_ui_speed_name(const MissionUi *u);
const char *mission_ui_hack_name(uint8_t action);
#ifdef MIS_POD
/* What a Sys-Op can have in the room, by enum OpGear, and your answer to it. */
typedef struct {
    uint8_t icon, color;
    const char *verb;    /* on its button                                   */
    const char *does;    /* beside that                                     */
    const char *thing;   /* YOUR GHOST SEES TO THE ...                      */
    const char *watch;   /* when you come in                                */
    const char *known;   /* in Mission Prep                                 */
    const char *note[2]; /* on the card                                     */
    const char *file[2]; /* in the dossier                                  */
} OpGearText;
extern const OpGearText OP_GEAR[GEAR_KINDS_OP];
#endif
/* What to call the enum RigKind there: DRUM, CAR and so on. */
const char *mission_ui_rig_name(const MissionUi *u, uint8_t kind);
/* How many pages this ledger has, and what is on one of them. */
uint8_t mission_ui_pages(const Tally *t);
uint8_t mission_ui_page_kind(const Tally *t, uint8_t page);
/* "¥300", a gun's name, a chip's: what came out of a locker. */
void mission_ui_haul_name(const Campaign *c, const Haul *h, char *buf,
                          int size);

#endif
