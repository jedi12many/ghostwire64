/*
 * The job on screen: the split-screen rails from the minigame shell, a mission
 * cam in the primary pane, and Bit Jumper itself for scouts and live hacks.
 * The rules are in core/mission.c. No Raylib here, so tests can drive it.
 */
#ifndef MISSION_UI_H
#define MISSION_UI_H

#include <stdint.h>

#include "mission.h"
#include "shell.h"
#include "ui_keys.h"

enum MissionView {
    MV_MENU = 0,         /* choosing what to do                             */
    MV_FEED,             /* watching it happen                              */
    MV_HACK,             /* at the deck                                     */
    MV_TALLY             /* settled up                                      */
};

#define MU_FEED_LINES   5
#define MU_FEED_COLS    26
#define MU_MENU_ROWS    6
#define MU_ITEMS        (DO_COUNT + 1)

typedef struct {
    Mission m;
    Tally tally;
    Shell sh;            /* the rails, and the minigame's pane              */
    uint8_t view;        /* enum MissionView                                */
    uint8_t cursor;
    uint8_t scroll;
    uint8_t confirm;     /* pulling out wants a second press                */
    uint8_t pending;     /* the hack's action; DO_COUNT = the curbside one  */
    uint8_t done;        /* the player is finished with this job            */
    char purse[8];       /* the rail's money, six cells at most             */

    /* the menu as it stands */
    uint8_t count;
    uint8_t item[MU_ITEMS];
    char label[MU_ITEMS][MU_FEED_COLS + 1];

    /* playing back a turn */
    uint8_t shown;       /* events told so far                              */
    uint8_t wait;
    char names[MIS_FOES][12];
    char feed[MU_FEED_LINES][MU_FEED_COLS + 1];

    /* Bit Jumper runs at 50 Hz inside a 60 Hz shell */
    uint8_t clock;
    uint8_t held;
    uint8_t tapped;
    uint8_t deaf;        /* ignore the press that opened the deck           */
} MissionUi;

/* Start the job on the books. */
void mission_ui_begin(MissionUi *u, Campaign *c);
/* key is an enum UiKey. Settling up changes *c and sets the tally view. */
void mission_ui_key(MissionUi *u, Campaign *c, int key, char ch);
void mission_ui_click(MissionUi *u, Campaign *c, int x, int y);
/* Once per 60 Hz frame; held and tapped are BJ_IN_* for the minigame. */
void mission_ui_frame(MissionUi *u, Campaign *c, uint8_t held,
                      uint8_t tapped);
void mission_ui_draw(MissionUi *u, const Campaign *c);
/* 1 while a hack is at the deck, for the soundtrack. */
uint8_t mission_ui_hacking(const MissionUi *u);
/* The text of the selected menu row, for tests. */
const char *mission_ui_selected(MissionUi *u, const Campaign *c);

#endif
