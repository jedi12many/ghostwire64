/*
 * The Dead Drop from the inside: rain at the window, the neon over the bar
 * and Booth Four. Drawn into the 320x200 framebuffer; no Raylib.
 */
#ifndef DEADDROP_H
#define DEADDROP_H

#define DEADDROP_W  208          /* the width of the HUD pane               */
#define DEADDROP_TALL 56

/* x, y on the screen. clock moves the rain, the smoke and the neon. */
void deaddrop_draw(int x, int y, unsigned clock);

#endif
