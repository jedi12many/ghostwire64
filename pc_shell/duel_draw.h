/*
 * The Sys-Op fight on the 208x152 pane: two figures of light on a grid. No
 * Raylib, like the rest of the screens. The rules are in core/duel.h.
 */
#ifndef DUEL_DRAW_H
#define DUEL_DRAW_H

#include <stdint.h>

#define DV_SPARKS 6
#define DV_LONE   1
#define DV_ENDS   2          /* and it would finish them, if you win it     */
#define DV_FATAL  4          /* or you, if they do                          */

enum DuelSpark { DK_NONE = 0, DK_HIT, DK_GUARD, DK_BREAK };

typedef struct {
    char name[12];           /* the netrunner's                             */
    uint8_t eyes, skin;      /* and their looks, from portrait_runner()     */
    uint8_t card;            /* the moves are up, waiting to start          */
    uint8_t halt;            /* stopped: 1 fight on, 2 pull the crew out    */
    uint8_t drill;           /* training: there is no crew, and no job      */
    uint8_t autorun;         /* it is to have the next round as well        */
    uint8_t won, lost;       /* rounds                                      */
#ifndef GW_C64
    uint8_t lone;            /* DV_*: one round between ghosts, not three   */
#endif
    uint8_t odds;            /* enum DuelOdds                               */
    uint8_t dry;             /* ticks left of the power bar flashing        */
    uint8_t shake;
    uint8_t clock;           /* for the blinking                            */
    struct {
        uint8_t kind, age;
        int16_t x, y;        /* pane                                        */
    } spark[DV_SPARKS];
} DuelView;

/* After duel_update(): start and age the sparks. */
void duel_view_tick(DuelView *v);
void duel_draw(const DuelView *v);
/* The top of a Sys-Op, from the knees up at the most: the middle and the feet
 * are at x, y on the screen. The C64 has all of them, on four sprites. */
void duel_draw_sysop(int x, int y, uint8_t style);
/* Which way on is at this height in the pane while it is stopped, or 0. */
int duel_view_way(int y);

#endif
