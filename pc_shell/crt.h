/*
 * The picture tube on the PC: scanlines and a little bow, done in a shader,
 * and the way back from a pointer on the glass to the picture under it. If
 * the shader will not build, the picture is drawn flat.
 */
#ifndef CRT_H
#define CRT_H

#include "raylib.h"

void crt_load(void);                    /* wants a window                  */
void crt_unload(void);
/* Draw the picture, scale window pixels to one of its own, into dst. dark is
 * how much a scanline takes away, 0 to 1. */
void crt_draw(Texture2D picture, Rectangle dst, int scale, float dark,
              int curve);
/* A point across and down dst, each 0 to 1, becomes the point of the picture
 * seen there. It may fall outside 0 to 1: that is the dark round the tube. */
void crt_bend(int curve, float *u, float *v);

#endif
