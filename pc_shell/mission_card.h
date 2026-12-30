/*
 * What goes round the room on the job, where there is a mouse and no C64: a
 * card on the right about whoever is up and what they are about to do, with the
 * log under it, the crew under the room, and the orders as a row of icons.
 * mission_draw.c draws the rest.
 */
#ifndef MISSION_CARD_H
#define MISSION_CARD_H

#include "mission_ui.h"

/* The two lines on top, the crew and the log. */
void mission_card_frame(const MissionUi *u, const Campaign *c);
void mission_card_draw(const MissionUi *u, const Campaign *c);
/* The orders under the room, and the one picked in words. */
void mission_card_keys(MissionUi *u);

/* From mission_draw.c: a letter three pixels wide, five rows of three bits
 * from the top; the last of a corp's seven; and the colour of their dot. */
uint16_t mission_glyph(char ch);
int mission_boss(const Foe *f);
int mission_foe_color(const Foe *f);

#endif
