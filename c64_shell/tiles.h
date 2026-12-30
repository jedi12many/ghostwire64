/* The art of the rooms and of the Dead Drop on the C64: tiles.txt and bar.txt,
 * by way of tiles.py. */
#ifndef TILES_H
#define TILES_H

#include <stdint.h>
#include <string.h>

/* What to ask a room for. The last two are its walls, top and bottom, and its
 * sides, left and right. */
enum { TILE_RAISED, TILE_TALL, TILE_TALL_ODD, TILE_LOW, TILE_LOW_A, TILE_LOW_B,
       TILE_FRONT, TILE_BACK, TILE_WALLS, TILE_SIDES,
       TILE_FLOOR,           /* what lies under square at                   */
       TILE_MOVE };          /* the at'th thing that moves on the floor     */

#define TILE_RIGS  12        /* as a place: raised is a drum, tall a battery,
                              * front a fuse box and back a coolant pipe   */
#define TILE_DOORS 13        /* as a place: walls are shut, sides open      */

/* Four cells of eight lines, their colours, and where a TILE_MOVE belongs:
 * a square, or 255 when there are no more. */
extern uint8_t tile_now[36], tile_at;

/* A square 16 by 16 into tile_now. For a low thing at is its column. */
void tile_fetch(uint8_t place, uint8_t what, uint8_t at, uint8_t turn);

/* The Dead Drop, 26 cells by 7, and the sprites that go over it: 0 to 5. */
void bar_cells(uint8_t col, uint8_t row);
void bar_sprites(int x, int y);

#define FETCH_TILE(a, b)                                                    \
    if (what == TILE_FLOOR) {                                               \
        what = floor[at];                                                   \
    } else if (what == TILE_MOVE) {                                         \
        tile_at = move[at][0];                                              \
        what = move[at][1 + (turn & 3)];                                    \
    } else {                                                                \
        if (what == TILE_LOW) {                                             \
            what = at == a ? TILE_LOW_A : at == b ? TILE_LOW_B : TILE_LOW;  \
        }                                                                   \
        what = piece[what][turn & 3];                                       \
    }                                                                       \
    memcpy(tile_now, tile[what], 36);

#endif
