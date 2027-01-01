/*
 * The Dead Drop's screens: menus drawn into the 320x200 VIC-II framebuffer,
 * in the game's HUD frame, and driven by keys and clicks. No Raylib here, so tests can drive it.
 */
#ifndef HUB_UI_H
#define HUB_UI_H

#include <stdint.h>

#include "hub.h"
#include "mission_ui.h"
#include "cutscene.h"
#include "ui_keys.h"

enum UiScreen {
    SCR_TITLE, SCR_CREATE,
    SCR_PHONE,               /* home: fixers, people, wait and quit        */
    SCR_FIXER,               /* what one fixer has                         */
    SCR_BRIEF,
    SCR_SHOPS,               /* which door to go through                   */
    SCR_MARKET, SCR_GEAR, SCR_ORDNANCE, SCR_SELL, SCR_GARAGE, SCR_REPAIR, SCR_PATCH,
    SCR_LOADOUT, SCR_RICK, SCR_CREW, SCR_MERC, SCR_PICK, SCR_OPTIONS,
    SCR_MISSION,             /* out on the job: mission_ui.c has it        */
    SCR_PREP,                /* the job: backdoor, intel, roll out         */
    SCR_INTEL,               /* what the backdoor found                    */
    SCR_PACK,                /* and what would help against it             */
    SCR_KIT,                 /* the specialists' gear, at the market       */
    SCR_DRIVER,              /* who is at the wheel                        */
    SCR_CALLS,               /* mercs to call back                         */
    SCR_WHEELS,              /* drivers to call back                       */
    SCR_PAYLOAD,             /* what a full dash installs                  */
    SCR_RUNNER,              /* the netrunner's own page                   */
    SCR_TRAIN,               /* the two minigames on their own             */
    SCR_RIGS,                /* any deck there is, to train with           */
    SCR_PROGS,               /* and any program to go on it                */
#ifdef MIS_ICONS
    SCR_REPLACE,             /* who could have a merc's seat instead        */
#endif
#ifdef CAM_SCENES
    SCR_REELS,               /* the scenes you have seen                    */
    SCR_SCENE,               /* and one of them, playing                    */
#endif
    SCR_COUNT
};

enum { TITLE_PC = 0, TITLE_C64, TITLE_STYLES };

#define UI_LOG_COLS 40
#ifdef MIS_ICONS
#ifdef GW_C64
#define HUB_LOG 6            /* lines of log kept                           */
#else
#define HUB_LOG 12
#endif
#else
#define HUB_LOG 3
#endif

enum Scanlines { SCAN_OFF = 0, SCAN_LIGHT, SCAN_HEAVY, SCAN_COUNT };
#define WINDOW_MIN  2
#define WINDOW_MAX  4
#define WINDOW_DEF  3
#define VOLUME_MAX  10
#define VOLUME_DEF  6

typedef struct {
    Campaign c;
    uint8_t screen;
    uint8_t cursor[SCR_COUNT];
    uint8_t scroll;
    uint8_t confirm;         /* row action waiting for a second press       */
    uint8_t panel;           /* the cursor is on this tab, from 1, not the
                              * list: how a joystick gets to them           */
    uint8_t prepping;        /* back from a shop returns to SCR_PREP        */

    /* what the current screen is about */
    Offer offer;             /* SCR_BRIEF                                   */
    uint8_t kind;            /* SCR_GEAR and SCR_PICK: GEAR_*               */
    uint8_t cond;            /* SCR_GEAR: condition on sale                 */
    uint8_t seat;            /* SCR_MERC and SCR_PICK                       */
#ifdef CAM_POCKETS
    uint8_t pocket;          /* SCR_PICK: which, if kind is GEAR_POCKET     */
#endif
    uint8_t fixer;           /* SCR_FIXER and SCR_BRIEF                     */
    uint8_t deck_from;       /* SCR_LOADOUT and a deck pick go back there   */
    uint8_t gear_from;       /* and SCR_GEAR there, if it was the cache     */
#ifdef CAM_SCENES
    uint8_t scene_to;        /* the screen that comes after SCR_SCENE       */
#endif

    /* character creation */
    char handle[CAM_NAME_LEN];
    uint8_t skill;           /* BJ_SKILL_*                                  */
    uint8_t difficulty;

    /* training, which borrows c: Load and New Game fill it afresh */
    uint8_t training;        /* c is not a game, so it is never saved       */
    uint8_t loaner;          /* deck tier, or 0 for the saved game's own    */
    uint8_t own_deck;        /* which is this, or 0                         */

    /* options, kept beside the save */
    uint8_t title_style;     /* TITLE_*                                     */
    uint8_t title_track;     /* title and hub tune; SFX_ONLY is off         */
    uint8_t scanlines;       /* SCAN_*                                      */
    uint8_t curve;           /* a bowed tube                                */
    uint8_t border;          /* a Commodore border round the picture        */
    uint8_t window;          /* pixels to a pixel: WINDOW_MIN..WINDOW_MAX   */
    uint8_t speed;           /* the mission clock, kept from job to job     */
#ifndef GW_C64               /* there it is the knob on the monitor         */
    uint8_t volume;          /* of everything, 0..VOLUME_MAX                */
#endif
#ifdef MIS_ORDERS
    uint8_t lead;            /* and whether the player runs the crew        */
#endif
    uint16_t best[DIFF_COUNT];   /* fewest days to win on each; 0 = not yet */

    /* what the title screen shows about the saved game */
    uint8_t save_act;        /* 1..5, or 6 when the story is finished       */
    uint8_t save_crew;
    uint32_t save_nuyen;
    char note[24];           /* replaces the title status line              */
    uint32_t tick;           /* 60 Hz, for the animation                    */
    uint8_t deaf;            /* ticks left of ignoring OK, after a bout     */

    MissionUi mission;       /* SCR_MISSION                                 */
#ifdef CAM_SCENES
    Cutscene scene;          /* SCR_SCENE                                   */
#endif
    uint8_t pad_held;        /* BJ_IN_*, set by the platform every frame,   */
    uint8_t pad_tapped;      /* for the minigame; the tick takes the taps   */

    char log[HUB_LOG][UI_LOG_COLS + 1];    /* newest last */
    const char *save_path;
    uint16_t new_seed;       /* dice for the next new game                  */
    uint8_t has_save;
    uint8_t debug;
    uint8_t quit;
} HubApp;

/* What the corps and the kinds of job are called. */
const char *hub_ui_corp(uint8_t corp);
const char *hub_ui_objective(uint8_t kind);

void hub_ui_init(HubApp *app, const char *save_path, uint16_t new_seed);
/* The next window size, remembered. */
void hub_ui_next_window(HubApp *app);
#ifndef GW_C64
/* Louder or quieter by a step, from any screen. It stops at either end. */
void hub_ui_volume(HubApp *app, int step);
#endif
/* The colour of the border round the picture. It flashes with an alarm. */
uint8_t hub_ui_border(const HubApp *app);
/* ch matters only for UI_CHAR. */
void hub_ui_key(HubApp *app, int key, char ch);
/* A click at framebuffer pixel x, y. */
void hub_ui_click(HubApp *app, int x, int y);
/* The mouse moved there. */
void hub_ui_hover(HubApp *app, int x, int y);
/* Call once per 60 Hz frame. */
void hub_ui_tick(HubApp *app);
void hub_ui_draw(HubApp *app);
/* For tests: whether a row of this screen was cut short, and whether all of
 * its rows are on show at once. */
uint8_t hub_ui_clipped(HubApp *app);
/* 1 when the page has something to read below something to choose. */
uint8_t hub_ui_mixed(HubApp *app);
/* How many of this page's picks are extra useful on the job in hand. */
int hub_ui_stars(HubApp *app);
uint8_t hub_ui_all_visible(HubApp *app);
/* The text of the selected row, for tests. */
const char *hub_ui_selected(HubApp *app);

#endif
