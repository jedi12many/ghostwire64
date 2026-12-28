#include "shared.h"

#include <string.h>

#include "low.h"
#include "sid_audio.h"

void tune(uint8_t track)
{
    __asm__("sei");
    sid_audio_init(track);
    __asm__("cli");
}

uint8_t press(void)
{
    static uint8_t got;

    __asm__("sei");
    got = tapped;
    tapped = 0;
    __asm__("cli");
    return got;
}

/* A number of two figures at the end of a line. */
void number(uint8_t row, uint8_t col, uint8_t n, uint8_t color)
{
    static char two[3];

    two[0] = n > 9 ? (char)('0' + n / 10) : ' ';
    two[1] = (char)('0' + n % 10);
    at_row = row;
    at_col = col;
    at_ink = HIGH(color);
    put_text(two);
}

void say(uint8_t row, uint8_t color, const char *s)
{
    at_row = row;
    at_ink = HIGH(color);
    at_col = (uint8_t)((40 - strlen(s)) >> 1);
    put_text(s);
}

void line(uint8_t row, uint8_t color, const char *a, const char *b)
{
    at_row = row;
    at_col = 5;
    at_ink = HIGH(color);
    put_text(a);
    at_col = 21;
    put_text(b);
}
