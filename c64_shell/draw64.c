/* The parts of gfx.h that are not worth assembly. The rest is gfx64.s. */
#include <string.h>

#include "gfx.h"
#include "shell64.h"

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

/* How bright each colour is, for finding the nearest of two. */
static const uint8_t luma[16] = {
    0, 32, 10, 20, 12, 16, 8, 24, 12, 8, 16, 10, 15, 24, 15, 20
};

/* A square picture, each cell in the two colours that suit it best. */
void gfx_image(int x, int y, const uint8_t *art, int side, int scale)
{
    static uint8_t count[16], bits[8];
    uint8_t across = (uint8_t)(8 / scale);
    uint8_t cells = (uint8_t)(side / across);
    uint8_t cx, cy, i, j, c, a, b, k, lit;
    const uint8_t *p, *q;
    int col = x >> 3, row = y >> 3;

    for (cy = 0; cy < cells; ++cy) {
        for (cx = 0; cx < cells; ++cx) {
            memset(count, 0, sizeof count);
            p = art + (unsigned)(cy * across) * side + cx * across;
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
                    } else if (c == a) {
                        lit = 0;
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
    { 27, 2, 13, 19 },                       /* the rail                    */
    { 0, 21, 40, 4 },                        /* the bottom                  */
    { 1, 2, 26, 19 },                        /* the pane, or                */
    { 1, 2, 26, 1 },                         /*   the cam's heading         */
    { 1, 15, 26, 6 },                        /*   and its orders, or        */
    { 1, 18, 26, 2 },                        /*   the dash's readouts       */
    { 1, 20, 26, 1 },
    { 0, 0, 0, 0 }
};
static uint8_t shown[PN_COUNT][4];

/* Kept in the REU after the pages of code, a row of cells at a time: one or
 * two times 256 bytes of bits and another of colours. */
static const Area kept_area[KEEP_COUNT] = {
    { 0, 0, 40, 25 }, { 0, 0, 40, 25 },      /* the title, twice            */
    { 1, 3, 26, 7 },                         /* the bar                     */
    { 1, 3, 26, 12 }, { 1, 3, 26, 12 },      /* a room's floor              */
    { 1, 3, 26, 12 }, { 1, 3, 26, 12 }       /* and with what is on it      */
};
static const uint8_t kept_page[KEEP_COUNT] = {
    0, 75, 150, 164, 188, 212, 236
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
    if (id >= PN_PANE && id != PN_ROWS) {    /* the pane has three uses */
        if (id < PN_HEAD || id > PN_ORDERS) {
            shown[PN_HEAD][3] = shown[PN_ORDERS][3] = 0;
        }
        if (id < PN_FUEL) {
            shown[PN_FUEL][3] = shown[PN_BUS][3] = 0;
        }
        shown[PN_PANE][3] = 0;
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
    blk_page = ((unsigned)chunk_count << 6) + kept_page[id];
    gfx_block(way);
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

void gfx_tile(int col, int row, int cols, int rows, const uint8_t *tile,
              int color)
{
    blk_col = (uint8_t)col;
    blk_row = (uint8_t)row;
    blk_cols = (uint8_t)cols;
    blk_rows = (uint8_t)rows;
    gfx_fill(tile, (uint8_t)(color << 4));
}
