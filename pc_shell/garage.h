/*
 * Sparky's Garage: whatever you drive, side on, with its mods fitted.
 * Drawn into the 320x200 framebuffer; no Raylib.
 */
#ifndef GARAGE_H
#define GARAGE_H

#include <stdint.h>

#define GARAGE_W    208          /* the width of the HUD pane               */
#define GARAGE_TALL 48

/* x, y on the screen. chassis is 1..4 and mods are VAN_*. clock moves the
 * sparks and the lights, which are all it draws unless fresh. */
void garage_draw(int x, int y, uint8_t chassis, uint8_t mods, unsigned clock,
                 int fresh);

#include "campaign.h"
#ifdef CAM_SCENES
/* Just the car, 112 by 48 and blown up scale times, wherever it is parked. */
void garage_car(int x, int y, uint8_t chassis, int scale);
#endif

#endif
