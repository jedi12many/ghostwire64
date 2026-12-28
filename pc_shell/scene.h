/*
 * Where the fight is: the floor, the cover, what moves on its own and what the
 * shooting leaves behind. Drawn into the 320x200 framebuffer, in the cam's
 * part of the pane; no Raylib. Everything that stops a bullet or a boot is a
 * cell of the ground the rules fight over (core/field.h), so what you see is
 * what protects.
 */
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>

#include "field.h"

/* The cam's part of the pane, pane-local. On the C64 it lies on whole cells of
 * the screen, walls and all. */
#ifdef GW_C64
#define SCENE_Y     8
#define SCENE_TALL  96
#define SCENE_ROW   24
#else
#define SCENE_Y     9
#define SCENE_TALL  94
#define SCENE_ROW   22
#endif

/* The middle of a cell, pane-local. */
#define SCENE_CELL_X(c)  (16 + 16 * ((c) % FIELD_COLS))
#define SCENE_CELL_Y(c)  (SCENE_ROW + 16 * ((c) / FIELD_COLS))

/* What a fight leaves on a room. Zero it for a fresh one. */
enum SceneMarkKind { MARK_HOLE = 1, MARK_SCORCH, MARK_BLOOD, MARK_OIL,
                     MARK_CASING, MARK_RUBBLE };
#define SCENE_MARKS 80

typedef struct {
    uint8_t n, next;
    uint8_t x[SCENE_MARKS], y[SCENE_MARKS], kind[SCENE_MARKS];
    uint8_t broken;              /* windows shot out                        */
} SceneDamage;

/* The room and everything in it that stays put. open lights the way on. */
void scene_back(uint8_t place, const uint8_t *ground, unsigned clock,
                const SceneDamage *d, int open);
/* What passes in front of the people: rain, wind. */
void scene_front(uint8_t place, unsigned clock);
/* A bullet, a blast or a body at a point. */
void scene_hurt(SceneDamage *d, uint8_t place, int x, int y, int kind);

#endif
