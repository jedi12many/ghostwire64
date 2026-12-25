/*
 * The Dead Drop's screens: menus drawn into the 320x200 VIC-II framebuffer
 * and driven by key presses. No Raylib here, so tests can drive it.
 */
#ifndef HUB_UI_H
#define HUB_UI_H

#include <stdint.h>

#include "hub.h"

enum UiKey {
    UI_UP, UI_DOWN, UI_LEFT, UI_RIGHT, UI_OK, UI_BACK,
    UI_CHAR,                 /* typing: the character comes with it         */
    UI_ERASE,
    UI_DEBUG_WIN,            /* these three work only with app->debug       */
    UI_DEBUG_CASH,
    UI_DEBUG_CRED
};

enum UiScreen {
    SCR_TITLE, SCR_CREATE, SCR_HUB, SCR_BOARD, SCR_BRIEF, SCR_MARKET,
    SCR_GEAR, SCR_ORDNANCE, SCR_SELL, SCR_GARAGE, SCR_REPAIR, SCR_PATCH,
    SCR_LOADOUT, SCR_RICK, SCR_CREW, SCR_MERC, SCR_PICK, SCR_OPTIONS,
    SCR_COUNT
};

enum { TITLE_PC = 0, TITLE_C64, TITLE_STYLES };

#define UI_LOG_COLS 40

typedef struct {
    Campaign c;
    uint8_t screen;
    uint8_t cursor[SCR_COUNT];
    uint8_t scroll;
    uint8_t confirm;         /* row action waiting for a second press       */

    /* what the current screen is about */
    Offer offer;             /* SCR_BRIEF                                   */
    uint8_t kind;            /* SCR_GEAR and SCR_PICK: GEAR_*               */
    uint8_t cond;            /* SCR_GEAR: condition on sale                 */
    uint8_t seat;            /* SCR_MERC and SCR_PICK                       */

    /* character creation */
    char handle[CAM_NAME_LEN];
    uint8_t skill;           /* BJ_SKILL_*                                  */
    uint8_t difficulty;

    /* options, kept beside the save */
    uint8_t title_style;     /* TITLE_*                                     */
    uint8_t title_track;     /* BJ_SID_*; SFX_ONLY is off                   */
    uint8_t scanlines;

    /* what the title screen shows about the saved game */
    uint8_t save_act;        /* 1..5, or 6 when the story is finished       */
    uint8_t save_crew;
    uint32_t save_nuyen;
    char note[24];           /* replaces the title status line              */
    uint32_t tick;           /* 60 Hz, for the animation                    */

    char log[2][UI_LOG_COLS + 1];
    const char *save_path;
    uint16_t new_seed;       /* dice for the next new game                  */
    uint8_t has_save;
    uint8_t debug;
    uint8_t quit;
} HubApp;

void hub_ui_init(HubApp *app, const char *save_path, uint16_t new_seed);
/* ch matters only for UI_CHAR. */
void hub_ui_key(HubApp *app, int key, char ch);
/* A click at framebuffer pixel x, y. */
void hub_ui_click(HubApp *app, int x, int y);
/* The mouse moved there. */
void hub_ui_hover(HubApp *app, int x, int y);
/* Call once per 60 Hz frame. */
void hub_ui_tick(HubApp *app);
void hub_ui_draw(HubApp *app);
/* The text of the selected row, for tests. */
const char *hub_ui_selected(HubApp *app);

#endif
