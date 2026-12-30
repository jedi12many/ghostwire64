/*
 * What the pages on the job and at the Dead Drop share where there is a mouse
 * and no C64: a card on the right about whatever is being pointed at, the log
 * under it, the crew two by two under the page, and small letters to fit it
 * all. Drawn into the 320x200 framebuffer; no Raylib.
 */
#ifndef UI_CARD_H
#define UI_CARD_H

#include <stdint.h>

#include "campaign.h"

#define CARD_X   219
#define CARD_Y   17
#define CARD_W   101
#define CARD_H   100
#define LOG_Y    118                     /* the log, to the foot of it all  */
#define LOG_H    (200 - LOG_Y)
#define IN_X     (CARD_X + 4)            /* where the card's contents are   */
#define IN_W     (CARD_W - 8)
#define SIDE_X   (IN_X + 37)             /* beside the face                 */
#define SIDE_W   (IN_W - 37)
#define BODY_Y   61                      /* under the rule                  */
#define BY_X     (IN_X + 61)             /* beside something large          */

/* In full size letters. */
void ui_text(int x, int y, int color, const char *fmt, ...);
/* In small ones, three pixels wide: letters, figures and - . , ' % ! : + / = > ?
 * only. */
void ui_tiny(int x, int y, int color, const char *fmt, ...);
/* How wide the first n of those are. */
int ui_tiny_wide(const char *s, int n);
/* How much of s fits on a small line w wide, to the last whole word. */
int ui_tiny_fit(const char *s, int w);
/* Small letters over as many lines as they need, step apart and none below
 * floor. Returns the y of the line after. */
int ui_para(int x, int y, int w, int step, int floor, int color,
            const char *s);
/* In full size letters if they fit in w, and small ones if not. */
void ui_name(int x, int y, int w, int color, const char *s);
/* n of max, a block each. */
void ui_pips(int x, int y, int n, int max, int step, int color);
/* A line across the card. */
void ui_rule(int y);
/* The card, blank. */
void ui_card(int edge);
/* You, the driver and the crew: hp is what to show for each seat, marked a
 * slot 0-5 or HUD_NO_SLOT, and bit n of done is seat n having had its turn. */
void ui_strip(const Campaign *c, const uint8_t *hp, int marked,
              unsigned done);
/* The last of the lines at log, each size bytes, the newest at the end. */
void ui_log(const char *log, unsigned size, int lines);

#endif
