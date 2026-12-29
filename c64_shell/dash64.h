/* Backdoor Dash on the C64: see dash64.c. */
#ifndef DASH64_H
#define DASH64_H

#include "shell.h"

/* The eight sprites, for all that moves. core is where their core begins, and
 * wiped is for a runner that has hit something. */
void dash64_figures(const Shell *sh, uint8_t core, uint8_t wiped);

/* Nothing cuts a sprite off at the pane's edge. So until something w wide is
 * all in, and once it is not, draw_pane.c draws it. */
#define dash64_whole(x, w)  ((x) <= BJ_PANE_W - (w))

/* The eye of their core: x is where the core begins, and look is 0 or 1 for
 * its beat and 2 once it is taken. */
void dash64_eye(uint8_t x, uint8_t look);

/* For when all is drawn. Not while the beam is on its way down the track, or an
 * upright would be in two places. */
#ifdef __CC65__
#define dash64_line  (*(volatile uint8_t *)0xD012)
#define dash64_wait() \
    while (dash64_line >= 95 && dash64_line < 186 && \
           !(*(volatile uint8_t *)0xD011 & 0x80)) { \
    }
#else
#define dash64_wait()  ((void)0)
#endif

#endif
