/*
 * The title screens, after ghostwire_64_pc_c64_title_screens.html: version A
 * for the PC shell and version B as the C64 will show it. Drawn into the
 * 320x200 framebuffer; hub_ui.c runs the menu.
 */
#ifndef TITLE_H
#define TITLE_H

#include "hub_ui.h"

#define TITLE_ITEMS 4        /* new game, load game, training, options      */

/* Not fresh: only what moves has to be drawn over the last picture. */
void title_draw(const HubApp *app, int selected, int fresh);
/* The menu item at this framebuffer pixel, or -1. */
int title_hit(const HubApp *app, int x, int y);

#endif
