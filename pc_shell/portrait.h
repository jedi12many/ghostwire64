/*
 * Faces, for the pages that are about one person: level, traits and gear.
 * The squad list and the map keep their icons. Each is 32 x 32 in the
 * machine's sixteen colours, put together from parts picked for the name.
 * Drawn into the 320x200 framebuffer; no Raylib.
 */
#ifndef PORTRAIT_H
#define PORTRAIT_H

#include <stdint.h>

#define PORTRAIT_SIZE 32
/* The space a portrait takes, frame and all, drawn at a given scale. */
#define PORTRAIT_BOX(scale) (PORTRAIT_SIZE * (scale) + 2)

enum PortraitKind {
    FACE_MERC,           /* dressed for the trade that goes with the name */
    FACE_DRIVER,
    FACE_RUNNER,         /* the netrunner, whose looks follow the handle  */
    FACE_FIXER           /* "VEX", "ZERA" or "ZERO", or who they are up
                          * against: "SATO", "THORNE", "VANCE", "VANE"    */
};

/* Whether a name has a face picked for it; others get one dealt. */
int portrait_named(const char *name);
/* What the netrunner's eyes light up, and their skin: gfx.h colors. */
void portrait_runner(const char *name, uint8_t *eyes, uint8_t *skin);

/* x, y is the frame's top left. A frame of C_RED is someone who is down.
 * chrome is a merc's campaign_cyber(), which shows; 0 for anybody else. */
void portrait_draw(int x, int y, const char *name, int kind, int scale,
                   int frame, int chrome);

#endif
