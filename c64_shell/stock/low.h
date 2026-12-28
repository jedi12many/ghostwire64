/* What low.s does for the stock machine's fight. Most of it takes what it
 * needs from variables: passing it costs a 1 MHz machine too much. */
#ifndef LOW_H
#define LOW_H

#include <stdint.h>

#define PANE_COL    7                    /* of the screen's cells           */
#define PANE_ROW    2
#define PLACE_ROW   (PANE_ROW + 3)
#define PLACE_ROWS  14
#define PLACE_COLS  26
#define POSE_SLOTS  11                   /* 256 bytes each, from $C500      */

/* the interrupt: 50 a second, on NTSC too */
extern volatile uint8_t ticks;           /* yet to be fought                */
extern volatile uint8_t held, tapped;    /* BJ_IN_*, and...                 */
#define IN_R 0x80
extern uint8_t is_pal;

/* the cartridge */
extern uint8_t rom_to;                   /* page of memory                  */
extern unsigned rom_page;                /* of the art                      */
void rom_get(void);                      /* one of them                     */

/* the screen, by cells of all of it; ink is a colour times 16 */
extern uint8_t at_row, at_col, at_ink;
void wipe(void);
void put_text(const char *s);
void put_bits(const uint8_t *eight);
#define PLACE_PAGE_AT 0x20               /* a page to a row                 */
void place_show(void);                   /* what is there, in full          */

/* pictures over the place, by its own cells */
extern uint8_t b_im, b_ink, b_col, b_row;
extern uint8_t stamp_now;                /* 1 or 2 in turn, 255: stay put   */
void blit(void);
void sweep(void);                        /* put right what is not wanted    */
void unhold(void);                       /* the same for what stayed put    */
extern uint8_t stamps[PLACE_ROWS * PLACE_COLS];
extern uint8_t t_row, t_col, t_lit;
void tint(void);                         /* light a cell of the wall, or not */

/* a bar: 0 and 1 are health, 2 and 3 power, and the odd ones on the right. It
 * runs down away from the middle; bar_was is what it has yet to lose, and
 * bar_ink a colour times 16. Only cells that have changed are drawn. */
#define BAR_CELLS 11
extern uint8_t bar_n, bar_w, bar_was, bar_ink;
extern uint8_t cell_ink[4 * BAR_CELLS];  /* 1: not drawn yet                */
void bar(void);

/* a figure's sprites */
extern uint8_t f_y, f_ink, f_ptr, f_rear, f_few;
extern int f_x;
extern const uint8_t *f_at;
void figure(void);
extern uint8_t sh_xy[17], sh_ptr[8], sh_ink[8];
extern uint8_t sh_on, sh_multi, sh_roll, sh_behind;
extern volatile uint8_t sh_ready;

/* these are on the zero page */
#pragma zpsym ("b_im")
#pragma zpsym ("b_ink")
#pragma zpsym ("b_col")
#pragma zpsym ("b_row")
#pragma zpsym ("stamp_now")
#pragma zpsym ("f_y")
#pragma zpsym ("f_ink")
#pragma zpsym ("f_ptr")
#pragma zpsym ("f_rear")
#pragma zpsym ("f_few")
#pragma zpsym ("f_x")
#pragma zpsym ("f_at")

#endif
