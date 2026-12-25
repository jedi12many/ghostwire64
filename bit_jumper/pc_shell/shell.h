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

    /* The parts of the parent game's d20 roll that Bit Jumper never sees. */
    uint8_t prog_tier;
    uint8_t attr_skill;
    uint8_t node_dc;

    uint8_t phase;
    uint16_t phase_ticks;    /* ticks since the phase began                 */
    uint16_t clock;          /* free-running, for animation                 */
    uint8_t shock_ticks;     /* slam shockwave on screen                    */
    uint8_t strike_ticks;    /* highlight on the Sys-Op's last target       */

    uint8_t roll_d20;
    uint8_t roll_total;
    uint8_t roll_dc;
    uint8_t roll_ok;
} Shell;

/* Pane rectangle on the 320x200 screen. */
#define PANE_X 8
#define PANE_Y 16

void draw_pane(const Shell *sh);    /* draw_pane.c */
void draw_rails(const Shell *sh);   /* draw_ui.c   */

#endif
