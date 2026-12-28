/* What both of the stock machine's games use, above low.h. */
#ifndef SHARED_H
#define SHARED_H

#include <stdint.h>

#define HIGH(c)    (uint8_t)((c) << 4)
#define GAME_FIGHT 0                     /* for leave()                     */
#define GAME_DASH  1

void tune(uint8_t track);
uint8_t press(void);                     /* what has been tapped since      */
void number(uint8_t row, uint8_t col, uint8_t n, uint8_t color);
void say(uint8_t row, uint8_t color, const char *s);  /* in the middle      */
void line(uint8_t row, uint8_t color, const char *a, const char *b);

#endif
