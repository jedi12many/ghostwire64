/*
 * The ground a fight is on: a small grid for each kind of place, who can see
 * whom across it, what protects them, and where somebody would choose to
 * stand. Plain integer C, as the rest of core/.
 */
#ifndef FIELD_H
#define FIELD_H

#include <stdint.h>

#define FIELD_COLS   12          /* the way in is left, the way on right    */
#define FIELD_ROWS   5
#define FIELD_CELLS  (FIELD_COLS * FIELD_ROWS)
#define FIELD_CELL(x, y) ((uint8_t)((y) * FIELD_COLS + (x)))
#define FIELD_NONE   0xFF

/* What is in a cell. Low cover from CELL_COVER up counts the hits it has
 * left: it can be shot to pieces, which leaves floor. */
#define CELL_FLOOR   0
#define CELL_HIGH    1           /* raised floor: aim down from it          */
#define CELL_WALL    2           /* tall: stops sight and movement          */
#define CELL_COVER   3           /* low: protects, can be seen over         */
#define COVER_HITS   3
/* Low cover that does something when it is hit: a kind, and the hits it can
 * still take from strays. With none left it is about to go off. */
#define CELL_RIG     8
#define CELL_RIGGED(kind, hits) ((uint8_t)(CELL_RIG + ((kind) << 2) + (hits)))
#define RIG_KIND(ground) ((uint8_t)(((ground) >> 2) - 2))
#define RIG_LEFT(ground) ((uint8_t)((ground) & 3))
#define RIG_HITS     2

enum RigKind {
    RIG_FUEL = 0,        /* a drum, a battery, a car: goes up               */
    RIG_POWER,           /* a junction box: stops machines near it          */
    RIG_COOLANT          /* a pipe: blinds whoever is in the cloud          */
};

/* How far from the nearest enemy somebody likes to be. */
#define WANT_MELEE   1
#define WANT_PUSH    3
#define WANT_LINE    4
#define WANT_BACK    6
#define WANT_HIDE    255         /* out of sight if at all possible         */

/* Lay out a kind of place (enum MisPlace); flip turns it upside down. */
void field_load(uint8_t *ground, uint8_t place, uint8_t flip);

uint8_t field_dist(uint8_t a, uint8_t b);          /* diagonals count one   */
uint8_t field_sees(const uint8_t *ground, uint8_t from, uint8_t to);
/* The cell that protects target from that shooter, or FIELD_NONE. */
uint8_t field_cover(const uint8_t *ground, uint8_t target, uint8_t from);

/* How many steps it is to every cell, up to limit; FIELD_NONE where that does
 * not get to. */
void field_reach(const uint8_t *ground, const uint8_t *taken, uint8_t from,
                 uint8_t limit, uint8_t *steps);

/* The first step of the way from one cell towards another, going up to steps
 * cells and ending within stop_at of it. Returns where that gets to. */
uint8_t field_toward(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t to, uint8_t steps, uint8_t stop_at);

/* 1 if somebody at from has a shot at one of these enemies and cover from all
 * who can see them, which is a place worth keeping. */
uint8_t field_holds(const uint8_t *ground, uint8_t from, const uint8_t *enemy,
                    uint8_t enemies);

/* The cell within steps of from to lie low in: covered from everyone who can
 * see it, seen by as few as possible. FIELD_NONE if there is no such place. */
uint8_t field_refuge(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t steps, const uint8_t *enemy,
                     uint8_t enemies);

/* The best cell within steps of from, against these enemies. taken marks the
 * cells with somebody or something in them; salt breaks ties. */
uint8_t field_choose(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t steps, const uint8_t *enemy,
                     uint8_t enemies, uint8_t want, uint8_t salt);

#endif
