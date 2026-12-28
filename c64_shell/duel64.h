/* The Sys-Op fight as the C64 draws it: a picture of the place in cells, and
 * the two figures over it on all eight sprites. pc_shell/duel_draw.c says what
 * is to be seen and has the words. */
#ifndef DUEL64_H
#define DUEL64_H

#include "duel_draw.h"

/* What goes across the middle of the place. Whatever number it is, it is
 * drawn once and then left alone until it is another. */
#define WORDS_NONE 0

/* The art for this Sys-Op, where it can be got at. Quick if it already is. */
void duel64_load(uint8_t style);
/* The names, the health and the power. */
void duel64_bars(const DuelView *v);
/* The place, with what flies about in it. 1 if the words are to be drawn over
 * it, on pane rows 5 to 9. */
uint8_t duel64_place(const DuelView *v, uint8_t words);
/* The two of them, as poses of duel_draw.c's list (or P_COUNT, between two
 * steps), and which is in front. */
void duel64_figures(const DuelView *v, const uint8_t *pose, uint8_t front);

#endif
