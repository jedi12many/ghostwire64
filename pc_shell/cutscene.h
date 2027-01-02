/*
 * Plays the cutscenes in core/reels.c: a picture over most of the screen, and
 * what is said typed out under it. hub_ui.c says when, and does what follows
 * from the choice at the end of some. Drawn into the 320x200 framebuffer; no
 * Raylib.
 */
#ifndef CUTSCENE_H
#define CUTSCENE_H

#include "reels.h"

#ifdef CAM_SCENES

#define CUT_W 320            /* the picture                                 */
#define CUT_H 144
#define CUT_GUARD 30         /* ticks a choice is on show before it counts  */

typedef struct {
    uint8_t reel;
    uint8_t branch;          /* 0, or 1 or 2 after that choice              */
    uint8_t beat;            /* of the branch                               */
    uint8_t asking;          /* the choice is on show                       */
    uint8_t at;              /* and the cursor is on this one, 0 or 1       */
    uint8_t chosen;          /* 1 or 2, or 0                                */
    uint8_t vows;            /* what you chose in the others                */
    uint8_t done;
    uint16_t typed;          /* ticks this has been on show                 */
    uint16_t age;            /* and the picture                             */
    char handle[CAM_NAME_LEN];
} Cutscene;

/* What was chosen the last time, if this has been seen before, is not asked
 * again. */
void cut_start(Cutscene *s, uint8_t reel, const Campaign *c);
/* UI_OK goes on and UI_BACK skips, as far as the choice if there is one to
 * make. Returns 1 or 2 when that has just been chosen, or 0. */
uint8_t cut_key(Cutscene *s, int key);
/* The mouse at x, y. */
void cut_hover(Cutscene *s, int x, int y);
uint8_t cut_click(Cutscene *s, int x, int y);
void cut_tick(Cutscene *s);
void cut_draw(const Cutscene *s, uint32_t clock);
/* The words of a beat as they are shown. Returns how many lines, or 0 if they
 * do not fit. */
int cut_lines(const Beat *b, const char *handle,
              char out[REEL_LINES][REEL_COLS + 1]);

/* cut_art.c: the picture, into the top of the framebuffer. fresh starts it
 * over. */
void cut_picture(uint8_t shot, const char *handle, uint32_t clock);

#endif
#endif
