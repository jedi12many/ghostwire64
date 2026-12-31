/*
 * What goes round the room on the job: a card on the right about whoever is up
 * and what they are about to do, with the log under it, the crew under the
 * room, and the orders as a row of icons. mission_draw.c draws the rest.
 */
#ifndef MISSION_CARD_H
#define MISSION_CARD_H

#include "mission_ui.h"

/* The two lines on top, the crew and the log. sum is c's: see gfx_take(). */
void mission_card_frame(const MissionUi *u, const Campaign *c,
                        const uint8_t sum[4]);
void mission_card_draw(const MissionUi *u, const Campaign *c);
#ifdef GW_C64
void mission_card_edge(const MissionUi *u);      /* only if it has changed */
#endif
/* The orders under the room, and the one picked in words. */
void mission_card_keys(MissionUi *u);

/* From mission_draw.c: a letter three pixels wide, five rows of three bits
 * from the top; the last of a corp's seven; and the colour of their dot. */
uint16_t mission_glyph(char ch);
int mission_boss(const Foe *f);
int mission_foe_color(const Foe *f);

#endif
