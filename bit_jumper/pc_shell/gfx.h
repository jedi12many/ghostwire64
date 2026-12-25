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

#endif
