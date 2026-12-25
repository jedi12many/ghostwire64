/* State shared by the PC shell's input, drawing and mock parent game. */
#ifndef SHELL_H
#define SHELL_H

#include "bit_jumper_core.h"
#include "ui_state.h"

#define PHASE_READY  0       /* waiting for the player to jack in           */
#define PHASE_RUN    1
#define PHASE_RESULT 2

#define RESTART_DELAY 45     /* ticks before a result can be dismissed */

typedef struct {
    UiState ui;
    BitJumperConfig cfg;     /* what the next run will use                  */

    uint8_t phase;
    uint16_t phase_ticks;    /* ticks since the phase began                 */
    uint16_t clock;          /* free-running, for animation                 */
    uint8_t shock_ticks;     /* slam shockwave on screen                    */
    uint8_t strike_ticks;    /* highlight on the Sys-Op's last target       */
    uint8_t track_ticks;     /* show the new .SID name for a moment         */

    /* A parent game may reword these; 0 keeps the minigame's own. */
    const char *cool_label;  /* the two counts on the bottom rail           */
    const char *cap_label;
    const char *result_hint; /* under a result, once it can be dismissed    */
    const char *nuyen_text;  /* for a purse too big for UiState.nuyen       */
} Shell;

/* Pane rectangle on the 320x200 screen. */
#define PANE_X 8
#define PANE_Y 16

void draw_pane(const Shell *sh);    /* draw_pane.c */
void draw_rails(const Shell *sh);   /* draw_ui.c   */

#endif
