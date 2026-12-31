/* A 320x200 framebuffer of VIC-II colour indices. No Raylib in here. */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#define SCREEN_W 320
#define SCREEN_H 200

enum {
    C_BLACK, C_WHITE, C_RED, C_CYAN, C_PURPLE, C_GREEN, C_BLUE, C_YELLOW,
    C_ORANGE, C_BROWN, C_LRED, C_DGREY, C_MGREY, C_LGREEN, C_LBLUE, C_LGREY
};

#define GLYPH_YEN "\x01"

extern uint8_t gfx_fb[SCREEN_H][SCREEN_W];
extern const uint8_t gfx_palette[16][3];

void gfx_clip(int x, int y, int w, int h);
void gfx_noclip(void);
void gfx_px(int x, int y, int color);
void gfx_rect(int x, int y, int w, int h, int color);
/* 8x8 text with a transparent background. Lower case prints as upper. */
void gfx_text(int x, int y, const char *s, int color);
/* Text blown up scale times. Its scanlines take the colours in turn, top to
 * bottom, spread evenly: one colour for solid, several for raster bars. */
void gfx_text_big(int x, int y, const char *s, int scale,
                  const uint8_t *colors, int ncolors);
/* Text on the character grid with a filled background. */
void gfx_cells(int col, int row, const char *s, int fg, int bg);

/* A square picture of colour indices, blown up scale times (1 or 2). */
void gfx_image(int x, int y, const uint8_t *art, int side, int scale);

/* An 8x8 pattern of single dots, blown up scale times (1 or 2). */
void gfx_glyph(int x, int y, const uint8_t *bits, int scale, int color);
/* Fill cells with a 16x16 tile, a dot of color on black: the left eight bytes
 * of the top half, its right eight, then the bottom half's. The tile's corner
 * is at an even column and row of the block. cols and rows count cells. */
void gfx_tile(int col, int row, int cols, int rows, const uint8_t *tile,
              int color);

/*
 * Ways out of drawing the same thing again. The PC is quick enough to draw it
 * all every time, so there these say that everything needs drawing.
 */
enum GfxLayout { LY_NONE, LY_TITLE, LY_PLAIN, LY_FRAME };
enum GfxPanel { PN_SCREEN, PN_TOP,
                PN_RAIL,             /* the card on the right               */
                PN_LOG,              /* under it                            */
                PN_BOTTOM,           /* the crew                            */
                PN_PANE, PN_HEAD,
                PN_ORDERS,
                PN_FUEL, PN_BUS,     /* the dash's readouts */
                PN_BARS, PN_STAGE, PN_FOOT,          /* the fight, all of it */
                PN_ROWS,     /* no picture: the list of orders, to work out */
                PN_COUNT };
enum GfxKept { KEEP_CITY, KEEP_TITLE, KEEP_BAR, KEEP_FLOOR,
               KEEP_ROOM = KEEP_FLOOR + 2, KEEP_STAGE = KEEP_ROOM + 2,
               KEEP_COUNT };

/* Start a picture. A change of layout, or on the PC every picture, starts
 * from black. */
void gfx_layout(int id);
/* Add what a panel shows to its sum. */
void gfx_mix(const void *what, unsigned len);
/* Take the sum so far (4 bytes) to add to several panels. */
void gfx_take(uint8_t sum[4]);
/* 1 if the panel has to be drawn: it has just been blacked. 0 if it is still
 * there from the last picture with the same sum. */
int gfx_panel(int id);
/* The panel is about to be drawn over. */
void gfx_forget(int id);
/* Put a picture back as it was when it was kept, or return 0. */
int gfx_recall(int id);
void gfx_keep(int id);

#endif
