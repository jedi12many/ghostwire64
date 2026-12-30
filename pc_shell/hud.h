/*
 * The frame the game is played in, on the job and at the Dead Drop: two rows
 * of status on top, the squad and four tabs down the right, a 208x152 pane in
 * the middle, and below it a status line and the log. The icons live here too.
 * Drawn into the 320x200 framebuffer; no Raylib.
 */
#ifndef HUD_H
#define HUD_H

#include <stdint.h>

#include "campaign.h"

#define HUD_RAIL_X    224
#define HUD_STATUS_Y  168        /* the line under the pane                 */
#define HUD_LOG_Y     176
#define HUD_LOG_LINES 3
#define HUD_TABS      4
#define HUD_NO_SLOT   (-1)

/* 8 x 8, drawn at scale 1 or 2. */
enum HudIcon {
    IC_DECK, IC_RUNNER, IC_VAN, IC_TURRET, IC_MECH, IC_SKULL, IC_CONSOLE,
    IC_VAULT, IC_GUARD, IC_BOT, IC_JOBS, IC_SHOP, IC_WRENCH, IC_CHIP,
    IC_GLASS, IC_CREW, IC_CLOCK, IC_DISK, IC_BACK, IC_GUN, IC_ARMOR,
    IC_BOMB, IC_KIT, IC_BOLT, IC_STAR, IC_CHECK, IC_CROSS, IC_NOTE,
    IC_CASH, IC_DISH,
#ifndef GW_C64                   /* the orders as icons */
    IC_MOVE, IC_ASK, IC_LOOP, IC_DOTS, IC_PLAY, IC_PAUSE, IC_SKIP, IC_MAP,
    IC_EYE, IC_LOCK, IC_FLIP, IC_AIM, IC_DRUM, IC_CLOUD,
#endif
    IC_COUNT
};

void hud_icon(int x, int y, int which, int scale, int color);
/* A 36 x 36 framed icon, for a page about one person or thing. */
void hud_portrait(int x, int y, int which, int color);
/* One of its eight rows of bits. */
uint8_t hud_icon_row(int which, uint8_t row);
void hud_box(int x, int y, int w, int h, int color);
void hud_bar(int x, int y, int w, int h, int value, int max, int color);
int hud_health_color(int hp, int max);

/* right is the top right corner (SEC3, D12); view names the pane. */
void hud_top(const Campaign *c, const char *right, const char *view);
/* The rules either side of the pane. */
void hud_borders(int color);
/* The deck, four mercs and the driver. hp is what to show for each seat;
 * marked is the slot 0-5 on show, or HUD_NO_SLOT. on_job shows any trouble
 * the driver has got into. */
void hud_rail(const Campaign *c, const uint8_t *hp, int marked);
/* at is the tab the cursor is on, counted from 1, or 0 while it is on the
 * list in the pane. */
void hud_tabs(const char *const key[HUD_TABS],
              const char *const label[HUD_TABS], int active, uint8_t at);
/* Where a UI_UP..UI_RIGHT takes that cursor: off the left side is 0. */
uint8_t hud_tab_step(uint8_t at, int key);
/* The slot or tab under a point, or -1. */
int hud_rail_hit(int x, int y);
int hud_tab_hit(int x, int y);

#endif
