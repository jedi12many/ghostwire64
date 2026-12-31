/* The parts of gfx.h that are not worth assembly. The rest is gfx64.s. */
#include <string.h>

#include "gfx.h"
#include "shell64.h"
#include "tiles.h"

extern const uint8_t gfx_font[65][8];

/* Big letters are blocks. A cell holds two colours, so each row of cells
 * takes the colour its middle would have had. */
void gfx_text_big(int x, int y, const char *s, int scale,
                  const uint8_t *colors, int ncolors)
{
    uint8_t line, bit, bits, ch, run;
    uint8_t tall = (uint8_t)(8 * scale), block = (uint8_t)scale;
    int top, end, at, mid;

    for (; *s; ++s, x += tall) {
        ch = (uint8_t)*s;
        if (ch >= 'a' && ch <= 'z') {
            ch -= 32;
        }
        ch = ch == 1 ? 64 : ch < 32 || ch >= 96 ? '?' - 32
                                                : (uint8_t)(ch - 32);
        for (line = 0; line < 8; ++line) {
            bits = gfx_font[ch][line];
            for (bit = 0; bits; ++bit) {
                for (run = 0; bits & 0x80; ++run) {
                    bits <<= 1;
                }
                if (!run) {
                    bits <<= 1;
                    continue;
                }
                at = x + (int)(bit * block);
                top = y + (int)(line * block);
                end = top + block;
                while (top < end) {          /* a piece for each cell row */
                    int cut = (top | 7) + 1;

                    if (cut > end) {
                        cut = end;
                    }
                    mid = (top & ~7) + 4 - y;
                    mid = mid < 0 ? 0 : mid >= tall ? tall - 1 : mid;
                    gfx_rect(at, top, run * block, cut - top,
                             colors[(uint8_t)(mid * ncolors / tall)]);
                    top = cut;
                }
                bit = (uint8_t)(bit + run - 1);
            }
        }
    }
}

uint8_t tile_now[36], tile_at;

/* How bright each colour is, for finding the nearest of two. */
static const uint8_t luma[16] = {
    0, 32, 10, 20, 12, 16, 8, 24, 12, 8, 16, 10, 15, 24, 15, 20
};

/* --- sprites --------------------------------------------------------------- */

#ifdef __CC65__
#define SPR_LOW   ((uint8_t *)0x7F40)    /* three here, next to the picture  */
#define SPR_HIGH  ((uint8_t *)0x5AC0)    /* and five above the C stack       */
#define SPR_ENABLE (*(volatile uint8_t *)0xD015)
#define SPR_BEHIND (*(volatile uint8_t *)0xD01B)
#else
uint8_t spr_room[SPRITES * 64];
#define SPR_LOW   spr_room
#define SPR_HIGH  (spr_room + 192)
static uint8_t SPR_ENABLE, SPR_BEHIND;
#endif

uint8_t spr_first;

uint8_t *spr_bits(uint8_t i)
{
    return i < 3 ? SPR_LOW + i * 64 : SPR_HIGH + (i - 3) * 64;
}

void spr_off(void)
{
    SPR_ENABLE = 0;                          /* before they turn to rubbish */
    spr_on = spr_big = spr_multi = spr_wide = 0;
    SPR_BEHIND = 0;
    memset(spr_key, 0, SPRITES);
}

uint8_t *spr_new(uint8_t i, int x, int y, uint8_t ink)
{
    uint8_t bit = (uint8_t)(1 << i);

    x += 24;
    spr_x[i] = (uint8_t)x;
    spr_y[i] = (uint8_t)(y + 50);
    spr_ink[i] = ink;
    spr_on |= bit;
    if (x > 255) {
        spr_hi |= bit;
    } else {
        spr_hi &= (uint8_t)~bit;
    }
    return spr_bits(i);
}

/* A box in a colour of its own, over the picture. It goes in a sprite of that
 * colour that reaches so far, or in a new one, whose left edge is from. What
 * no sprite is left for is not drawn. */
void spr_rect(int x, int y, uint8_t w, uint8_t h, uint8_t ink, int from)
{
    uint8_t i, j, k, *to;
    int dx, dy;

    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; ++i) {
            for (k = 0; k < SPRITES; ++k) {
                if (!(spr_on & (1 << k))) {
                    memset(spr_new(k, i ? x + i : from, y + j, ink), 0, 63);
                }
                dx = x + i + 24 - spr_x[k] - (spr_hi & (1 << k) ? 256 : 0);
                dy = y + j + 50 - spr_y[k];
                if (spr_ink[k] == ink && dx >= 0 && dx < 24 && dy >= 0 &&
                    dy < 21) {
                    to = spr_bits(k) + dy * 3 + (dx >> 3);
                    *to |= (uint8_t)(0x80 >> (dx & 7));
                    break;
                }
            }
        }
    }
}

/* Colours that a picture's cells had no room for go over it as sprites: each
 * takes the colour most missed, where the most of it is. What is right already
 * is DONE in art. A dot of the picture is a dot of a sprite, doubled or not. */
#define DONE 255

static void patch(int x, int y, uint8_t *art, uint8_t side, uint8_t scale)
{
    static uint8_t count[16], within[9];
    uint8_t n, i, j, k, c, slot, left, top, step = (uint8_t)((side - 24) / 2);
    uint8_t *p, *to;

    for (n = scale == 2 ? SPRITES : 4; n; --n) {
        for (slot = spr_first; slot < SPRITES && spr_on & (1 << slot);
             ++slot) {
        }
        if (slot == SPRITES) {
            return;
        }
        memset(count, 0, sizeof count);
        for (p = art, j = side; j; --j) {
            for (i = side; i; --i) {
                c = *p++;
                if (c != DONE && count[c] != 255) {
                    ++count[c];
                }
            }
        }
        for (c = 0, i = 1; i < 16; ++i) {
            if (count[i] > count[c]) {
                c = i;
            }
        }
        if (count[c] < 3) {
            return;
        }
        memset(within, 0, sizeof within);
        for (p = art, j = 0; j < side; ++j) {
            for (i = 0; i < side; ++i) {
                if (*p++ == c) {
                    for (k = 0; k < 9; ++k) {
                        left = (uint8_t)(k % 3 * step);
                        top = (uint8_t)(k / 3 * 5);
                        if (i >= left && i < left + 24 && j >= top &&
                            j < top + 21 && within[k] != 255) {
                            ++within[k];
                        }
                    }
                }
            }
        }
        for (k = 0, i = 1; i < 9; ++i) {
            if (within[i] > within[k]) {
                k = i;
            }
        }
        left = (uint8_t)(k % 3 * step);
        top = (uint8_t)(k / 3 * 5);
        to = spr_new(slot, x + left * scale, y + top * scale, c);
        if (scale == 2) {
            spr_big |= (uint8_t)(1 << slot);
        }
        memset(to, 0, 63);
        to[63] = (uint8_t)(c << 4 | k);      /* for face_keep() */
        p = art + top * side + left;
        for (j = 0; j < 21 && top + j < side; ++j, p += side - 24) {
            for (i = 0; i < 24; ++i, ++p) {
                if (*p == c) {
                    *p = DONE;
                    to[i >> 3] |= (uint8_t)(0x80 >> (i & 7));
                }
            }
            to += 3;
        }
    }
}

/* A square picture, each cell in the two colours that suit it best. art is
 * used up. */
void gfx_image(int x, int y, const uint8_t *art, int side, int scale)
{
    static uint8_t count[16], bits[8];
    uint8_t across = (uint8_t)(8 / scale);
    uint8_t cells = (uint8_t)(side / across);
    uint8_t cx, cy, i, j, c, a, b, k, lit;
    uint8_t *p, *q;
    int col = x >> 3, row = y >> 3;

    for (cy = 0; cy < cells; ++cy) {
        for (cx = 0; cx < cells; ++cx) {
            memset(count, 0, sizeof count);
            p = (uint8_t *)art + (unsigned)(cy * across) * side + cx * across;
            for (q = p, j = 0; j < across; ++j, q += side) {
                for (i = 0; i < across; ++i) {
                    ++count[q[i]];
                }
            }
            a = 0;
            for (i = 1; i < 16; ++i) {
                if (count[i] > count[a]) {
                    a = i;
                }
            }
            b = a;
            k = 0;
            for (i = 0; i < 16; ++i) {
                if (i != a && count[i] > k) {
                    k = count[i];
                    b = i;
                }
            }
            for (q = p, j = 0; j < across; ++j, q += side) {
                k = 0;
                for (i = 0; i < across; ++i) {
                    c = q[i];
                    if (c == b) {
                        lit = 1;
                        q[i] = DONE;
                    } else if (c == a) {
                        lit = 0;
                        q[i] = DONE;
                    } else {
                        uint8_t to_a = luma[c] > luma[a] ? luma[c] - luma[a]
                                                         : luma[a] - luma[c];
                        uint8_t to_b = luma[c] > luma[b] ? luma[c] - luma[b]
                                                         : luma[b] - luma[c];
                        lit = to_b < to_a;
                    }
                    k = (uint8_t)(k << 1 | lit);
                    if (scale == 2) {
                        k = (uint8_t)(k << 1 | lit);
                    }
                }
                if (scale == 2) {
                    bits[j * 2] = bits[j * 2 + 1] = k;
                } else {
                    bits[j] = k;
                }
            }
            gfx_cell_put(col + cx, row + cy, bits,
                         (uint8_t)(b << 4 | a));
        }
    }
    patch(col << 3, row << 3, (uint8_t *)art, (uint8_t)side, (uint8_t)scale);
}

/* --- not drawing the same thing twice ------------------------------------- */

typedef struct {
    uint8_t col, row, cols, rows;
} Area;

/* The picture being drawn stays where it is from one to the next, so a panel
 * whose sum has not changed is still there. */
static const Area area[PN_COUNT] = {
    { 0, 0, 40, 25 },                        /* the screen                  */
    { 0, 0, 40, 2 },                         /* the top                     */
    { 27, 2, 13, 14 },                       /* the card                    */
    { 27, 16, 13, 9 },                       /* the log                     */
    { 0, 21, 27, 4 },                        /* the crew                    */
    { 1, 2, 26, 19 },                        /* the pane, or                */
    { 1, 2, 26, 1 },                         /*   the cam's heading         */
    { 1, 15, 26, 6 },                        /*   and its orders, or        */
    { 1, 18, 26, 2 },                        /*   the dash's readouts       */
    { 1, 20, 26, 1 },
    { 1, 2, 26, 3 },                         /*   the fight's bars,         */
    { 1, 5, 26, 14 },                        /*   the place, and            */
    { 1, 19, 26, 2 },                        /*   the words at the foot     */
    { 0, 0, 0, 0 }
};
/* The pane has four uses, and what is drawn for one is gone for the others. */
static const uint8_t use[PN_COUNT] = {
    0, 0, 0, 0, 0, 1, 2, 2, 3, 3, 4, 4, 4, 0
};
static uint8_t shown[PN_COUNT][4];

/* Kept in the REU after the pages of code, a row of cells at a time: one or
 * two times 256 bytes of bits and another of colours. */
static const Area kept_area[KEEP_COUNT] = {
    { 0, 0, 40, 25 }, { 0, 0, 40, 25 },      /* the title, twice            */
    { 1, 4, 26, 7 },                         /* the bar                     */
    { 1, 3, 26, 12 }, { 1, 3, 26, 12 },      /* a room's floor              */
    { 1, 3, 26, 12 }, { 1, 3, 26, 12 },      /* and with what is on it      */
    { 1, 5, 26, 14 }                         /* where the fight is          */
};
static const uint16_t kept_page[KEEP_COUNT] = {
    0, 75, 150, 164, 188, 212, 236, 260      /* 288 in all, then the faces  */
};
static uint8_t kept[KEEP_COUNT];

static void black(uint8_t id)
{
    const Area *a = &area[id];

    gfx_rect(a->col << 3, a->row << 3, a->cols << 3, a->rows << 3, C_BLACK);
}

void gfx_layout(int id)
{
    uint8_t i;

    gfx_noclip();
    if (gfx_now == (uint8_t)id) {
        return;
    }
    gfx_now = (uint8_t)id;
    spr_off();
    for (i = 0; i < PN_COUNT; ++i) {
        shown[i][3] = 0;
    }
    black(PN_SCREEN);
}

void gfx_take(uint8_t sum[4])
{
    uint8_t i;

    for (i = 0; i < 4; ++i) {
        sum[i] = gfx_sum[i];
        gfx_sum[i] = 0;
    }
}

void gfx_forget(int id)
{
    uint8_t i, mine = use[id], change = id == PN_PANE;

    if (mine) {
        for (i = PN_PANE; i < PN_COUNT; ++i) {
            if (use[i] != mine && shown[i][3] && use[i]) {
                shown[i][3] = 0;
                change = 1;
            }
        }
        if (change) {
            spr_off();
        }
    }
    shown[id][3] = 0;
}

int gfx_panel(int id)
{
    uint8_t *was = shown[id], i, same = was[3];

    for (i = 0; i < 3; ++i) {
        if (was[i] != gfx_sum[i]) {
            was[i] = gfx_sum[i];
            same = 0;
        }
        gfx_sum[i] = 0;
    }
    if (same) {
        return 0;
    }
    gfx_forget(id);
    was[3] = 1;
    if (area[id].rows) {
        black((uint8_t)id);
    }
    return 1;
}

static void block(int id, uint8_t way)
{
    const Area *a = &kept_area[id];

    blk_col = a->col;
    blk_row = a->row;
    blk_cols = a->cols;
    blk_rows = a->rows;
    blk_page = KEPT_AT + kept_page[id];
    gfx_block(way);
}

/* Some of its rows, for those that are no more than 32 cells across. */
void gfx_recall_rows(int id, uint8_t from, uint8_t rows)
{
    const Area *a = &kept_area[id];

    blk_col = a->col;
    blk_row = (uint8_t)(a->row + from);
    blk_cols = a->cols;
    blk_rows = rows;
    blk_page = KEPT_AT + kept_page[id] + from * 2;
    gfx_block(1);
}

int gfx_recall(int id)
{
    if (!kept[id]) {
        return 0;
    }
    block(id, 1);
    return 1;
}

void gfx_keep(int id)
{
    kept[id] = 1;
    block(id, 0);
}

/* Small faces, once they have been worked out: four rows of cells, a sum of
 * whose they are, and up to four sprites on a page of their own. */
#define FACES      24                        /* see KEPT in pager.py        */
#define FACE_PAGES 9
#define FACES_AT   288
#define NO_SPRITE  255

static uint32_t face_key[FACES];
static uint8_t face_next, face_on;

static uint8_t free_sprite(void)
{
    uint8_t slot = 0;

    while (slot < SPRITES && spr_on & (1 << slot)) {
        ++slot;
    }
    return slot;
}

static void face_block(uint8_t i, int x, int y, uint8_t way)
{
    blk_col = (uint8_t)(x >> 3);
    blk_row = (uint8_t)(y >> 3);
    blk_cols = blk_rows = 4;
    blk_page = KEPT_AT + FACES_AT + i * FACE_PAGES;
    gfx_block(way);
    blk_page = KEPT_AT + FACES_AT + i * FACE_PAGES + 8;
}

int face_recall(uint32_t key, int x, int y)
{
    uint8_t i, n, slot, c, k, *bits;

    for (i = 0; i < FACES && face_key[i] != key; ++i) {
    }
    face_on = spr_on;
    if (i == FACES) {
        return 0;
    }
    face_block(i, x, y, 1);
    for (n = 0; (uint8_t)key & 1 && n < 4; ++n) {
        slot = free_sprite();
        if (slot == SPRITES) {
            break;
        }
        bits = spr_bits(slot);
        reu_at = (uint8_t)(n << 6);
        reu_get(bits, blk_page, 64);
        reu_at = 0;
        c = bits[63];
        if (c == NO_SPRITE) {
            break;
        }
        k = c & 15;
        spr_new(slot, (x & ~7) + k % 3 * 4, (y & ~7) + k / 3 * 5,
                (uint8_t)(c >> 4));
    }
    return 1;
}

void face_keep(uint32_t key, int x, int y)
{
    uint8_t i = face_next, n = 0, slot;

    face_next = (uint8_t)(i + 1 < FACES ? i + 1 : 0);
    face_block(i, x, y, 0);
    face_key[i] = key;
    if (!((uint8_t)key & 1)) {
        return;
    }
    for (slot = 0; slot < SPRITES && n < 4; ++slot) {
        if (spr_on & ~face_on & (1 << slot)) {
            reu_at = (uint8_t)(n++ << 6);
            reu_put(spr_bits(slot), blk_page, 64);
        }
    }
    if (n < 4) {                             /* and that was all of them */
        slot = free_sprite();
        if (slot == SPRITES) {
            face_key[i] = 0;
        } else {
            spr_bits(slot)[63] = NO_SPRITE;
            reu_at = (uint8_t)(n << 6);
            reu_put(spr_bits(slot), blk_page, 64);
        }
    }
    reu_at = 0;
}

/* The dash and the title's rain live in what a face is drawn in: see SHARE in
 * pager.py. So they are put by while one is, and put back. */
void face_room(uint8_t *art, unsigned len, uint8_t back)
{
    unsigned page = KEPT_AT + FACES_AT + FACES * FACE_PAGES;

    if (back) {
        reu_get(art, page, len);
    } else {
        reu_put(art, page, len);
    }
}

uint8_t gfx_borrow_city(void)
{
    uint8_t was = kept[KEEP_CITY];

    kept[KEEP_CITY] = 0;
    return !was;
}

void gfx_tile(int col, int row, int cols, int rows, const uint8_t *tile,
              int color)
{
    blk_col = (uint8_t)col;
    blk_row = (uint8_t)row;
    blk_cols = (uint8_t)cols;
    blk_rows = (uint8_t)rows;
    gfx_fill(tile, (uint8_t)(color << 4));
}
