/* What is to be seen of a fight on the stock machine. */
#ifndef FIGHT_H
#define FIGHT_H

#include <stdint.h>

typedef struct {
    uint8_t won, lost;
    uint8_t clock;                       /* ticks, for the blinking         */
    uint8_t dry, shake;
} FightView;

extern FightView view;

void view_open(void);                    /* after duel_init()               */
void view_tick(void);                    /* after duel_update()             */
void view_draw(void);
void say(uint8_t row, uint8_t color, const char *s);  /* across the screen  */

#endif
