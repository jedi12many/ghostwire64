/* What the C64's own parts share. The game itself is the PC's: core/ and the
 * screens in pc_shell/, with these files in place of its window. */
#ifndef SHELL64_H
#define SHELL64_H

#include <stdint.h>

/* start.s */
extern volatile uint8_t ticks;         /* sixty a second                    */
extern volatile uint8_t key_in;        /* how many are waiting in the queue */
extern volatile uint8_t key_queue[16];
extern volatile uint8_t keys_down[8];  /* the matrix, a byte per column     */
extern volatile uint8_t stick_down;    /* port 2: up down left right fire   */
extern uint8_t mute;

void irq_start(void);
void irq_stop(void);
void turbo_on(void);
void turbo_off(void);
uint8_t is_pal(void);
uint8_t reu_size_ok(void);
void reu_get(void *to, unsigned page, unsigned len);   /* page: 256 bytes  */
void reu_put(const void *from, unsigned page, unsigned len);
extern uint8_t reu_at;                 /* how far into the page: 0 but for a
                                        * moment                            */
void show(void);                       /* the picture drawn goes on screen  */

/* disk.s: nothing given to these may be above $E000 */
extern uint8_t disk_device;
unsigned disk_read(const char *name, void *to, unsigned cap);
uint8_t disk_write(const char *name, const void *from, unsigned len);
uint8_t disk_load(const char *name, void *to);
void reboot(void);

/* There are eight sprites of one colour each, 24 by 21, for what must not
 * smear the picture behind it: people on the cam, and the colours a cell has
 * no room for. A bit each in spr_on, in spr_hi (x is past 255) and in spr_big
 * (every dot is two by two). show() puts them up. x and y are the picture's. */
#define SPRITES 8
extern uint8_t spr_on, spr_hi, spr_big;
extern uint8_t spr_multi;              /* three colours each, and wide dots */
extern uint8_t spr_wide;               /* two by one                        */
void spr_show(void);                   /* at once, before the next show()   */
extern uint8_t spr_x[SPRITES], spr_y[SPRITES], spr_ink[SPRITES];
extern uint8_t spr_key[SPRITES];       /* what is in it, for who drew it    */
extern uint8_t spr_bar[SPRITES];
uint8_t *spr_bits(uint8_t i);          /* its 63 bytes                      */
uint8_t *spr_new(uint8_t i, int x, int y, uint8_t ink);     /* turn it on   */
void spr_rect(int x, int y, uint8_t w, uint8_t h, uint8_t ink, int from);
                                       /* a piece of one: see draw64.c      */
void spr_off(void);                    /* all gone, and nothing is in them  */
extern uint8_t spr_first;              /* a picture takes none before this  */

/* gfx64.s */
extern uint8_t gfx_sum[4];
extern uint8_t gfx_drawn;              /* anything since the last show()    */
void gfx_touch(uint8_t row);           /* for who writes in it directly     */
extern uint8_t gfx_polite;             /* leave cells of two colours alone  */
extern uint8_t blk_col, blk_row, blk_cols, blk_rows;
extern unsigned blk_page;              /* where in the REU, by 256 bytes    */
void gfx_block(uint8_t way);           /* a piece of the picture: 0 to the
                                        * REU, 1 from it                    */
void gfx_fill(const uint8_t *tile, uint8_t colors);
extern uint8_t gfx_now;                /* the layout; 0 to start afresh     */
extern const uint8_t chunk_count;      /* how many 16K the pages take up    */
/* After those come the pictures that draw64.c keeps. pager.py sees that it all
 * fits. The fight takes the first 75 pages of them, the title's city, for its
 * own: 1 if they still are, 0 if the city has been back. */
#define KEPT_AT    ((unsigned)chunk_count << 6)
uint8_t gfx_borrow_city(void);
/* A small face that has been worked out before, on the cells at x, y: 0 if it
 * has not, so draw it and have it kept. An odd key is for one with sprites. */
int face_recall(uint32_t key, int x, int y);
void face_keep(uint32_t key, int x, int y);
void face_room(uint8_t *art, unsigned len, uint8_t back);
void gfx_recall_rows(int id, uint8_t from, uint8_t rows);
extern const unsigned duel_page;       /* what duel_art.py made             */
extern const unsigned dash_page;       /* and at the end of it, the dash's  */
void gfx_cell_put(int col, int row, const uint8_t *bits, uint8_t colors);

#endif
