/* The garage's picture. See garage.h.
 *
 * Laid out on 8x8 cells with two colours in each, which is all the C64 has:
 * most of it is one colour on black. */
#include "garage.h"

#include "campaign.h"
#include "gfx.h"
#ifdef GW_C64
#include "shell64.h"
#endif

#define CAR_X 56                 /* the back bumper                         */

/* The C64 has no memory to spare for variables, and this is drawn but once. */
#ifdef __CC65__
#pragma static-locals(off)
#endif

#ifdef GW_C64
static uint8_t ox, oy;           /* top left of the picture                 */
#else                            /* the shops show just the front of it     */
static int ox, oy;
#endif
static uint8_t rack_x, rack_y;   /* where the lights go                     */

static void box(int x, int y, int w, int h, int color)
{
    gfx_rect(ox + x, oy + y, w, h, color);
}

/* A slab whose ends lean: how far each has moved by the last row. */
typedef struct {
    uint8_t x, y, w, h, ink;
    int8_t left, right;
} Slab;

#define END { 0, 0, 0, 0, 0, 0, 0 }

/* The back is on the left. Wheels go in the gaps. */
static const Slab SEDAN[] = {
    { 34, 16, 34,  8, C_ORANGE, -10, 12 },     /* cabin                     */
    { 35, 18, 14,  6, C_BLACK,  -7,  0 },      /* glass                     */
    { 52, 18, 15,  6, C_BLACK,   0,  8 },
    {  3, 24, 104, 8, C_ORANGE, -2,  4 },      /* boot, doors and bonnet    */
    {  2, 32,  14, 6, C_ORANGE,  0,  0 },
    { 32, 32,  48, 7, C_ORANGE,  0,  0 },
    { 96, 32,  15, 6, C_ORANGE,  0,  0 },
    { 56, 24,  24, 8, C_MGREY,   0,  0 },      /* a door off another car    */
    { 56, 32,  24, 7, C_MGREY,   0,  0 },
    { 50, 24,   1, 14, C_BLACK,  0,  0 },
    { 59, 26,   5, 1, C_BLACK,   0,  0 },      /* handles                   */
    { 34, 26,   5, 1, C_BLACK,   0,  0 },
    { 10, 28,  12, 4, C_BROWN,   4, -3 },      /* rust                      */
    { 88, 25,  11, 5, C_BROWN,   3, -4 },
    { 34, 35,  12, 4, C_BROWN,   3,  2 },
    {  1, 26,   3, 4, C_RED,     0,  0 },
    { 107, 26,  4, 4, C_YELLOW,  0,  0 },
    END
};
static const Slab CARGO[] = {
    {  2,  8, 86, 16, C_LGREY,   0, 12 },
    { 72, 11, 17, 13, C_BLACK,   0, 10 },      /* windscreen and door       */
    { 80, 11,  2, 13, C_LGREY,   0,  0 },
    {  2, 24, 108, 8, C_LGREY,   0,  1 },
    {  2, 32, 14,  7, C_LGREY,   0,  0 },
    { 32, 32, 48,  7, C_LGREY,   0,  0 },
    { 96, 32, 16,  7, C_LGREY,   0,  0 },
    {  2, 25, 107, 3, C_LRED,    0,  1 },      /* the old firm's stripe     */
    { 68, 10,  1, 29, C_BLACK,   0,  0 },
    { 36, 10,  1, 29, C_BLACK,   0,  0 },
    { 72, 30,  5,  1, C_BLACK,   0,  0 },
    {  1, 28,  2,  4, C_RED,     0,  0 },
    { 109, 29, 3,  4, C_YELLOW,  0,  0 },
    END
};
static const Slab STEALTH[] = {
    {  6,  9, 78, 15, C_DGREY,  -4, 20 },
    {  7,  8, 76,  1, C_MGREY,   0,  0 },
    { 64, 12, 23,  9, C_BLACK,   0, 12 },      /* one long black visor      */
#ifndef GW_C64                   /* a third colour in the cell              */
    { 66, 19, 32,  1, C_CYAN,    0,  0 },
#endif
    {  2, 24, 108, 8, C_DGREY,   0,  2 },
    {  2, 32, 14,  7, C_DGREY,   0,  0 },
    { 32, 32, 48,  7, C_DGREY,   0,  0 },
    { 96, 32, 16,  7, C_DGREY,   0,  0 },
    {  2, 25, 105, 1, C_PURPLE,  0,  0 },      /* trim                      */
    { 60, 27,  1, 12, C_BLACK,   0,  0 },
    { 62, 28,  6,  1, C_BLACK,   0,  0 },
    {  1, 27,  2,  3, C_LRED,    0,  0 },
    { 104, 28, 8,  2, C_CYAN,    0,  0 },
    { 32, 42, 48,  2, C_PURPLE,  0,  0 },      /* the glow under it         */
    { 34, 45, 44,  1, C_PURPLE,  0,  0 },
    END
};
static const Slab APC[] = {
    { 10, 12, 78, 12, C_GREEN,  -8, 14 },
    { 10, 12, 78,  1, C_LGREEN,  0,  0 },
    {  2, 24, 112, 8, C_GREEN,   0, -4 },
    {  4, 32, 108, 4, C_GREEN,   2, -5 },
    { 46,  4, 20,  8, C_GREEN,  -4,  4 },      /* the turret                */
    { 70,  6, 26,  2, C_MGREY,   0,  0 },
    { 94,  5,  4,  4, C_MGREY,   0,  0 },
    { 74, 16, 14,  4, C_BLACK,   0,  4 },      /* slits                     */
    { 78, 17,  8,  1, C_YELLOW,  0,  0 },
    { 50, 16, 10,  3, C_BLACK,   0,  0 },
    { 34, 13,  1, 18, C_BLACK,   0,  0 },      /* plates                    */
    { 66, 13,  1, 18, C_BLACK,   0,  0 },
    {  4, 24, 104, 1, C_BLACK,   0,  0 },
    { 104, 27, 7,  3, C_YELLOW,  0,  0 },
    END
};

/* What each drives on, and where its mods go. */
typedef struct {
    const Slab *slab;
    uint8_t wheels, wheel[3];    /* left edges, on whole cells              */
    uint8_t dish_x, dish_y;      /* its foot                                */
    uint8_t rack_x, rack_y;      /* a cell's corner                         */
    uint8_t mesh_x, mesh_y, mesh_w;
} Look;

static const Look look[4] = {
    { SEDAN,   2, { 16, 80, 0 },  50, 16,  8, 16, 32, 32, 48 },
    { CARGO,   2, { 16, 80, 0 },  20,  8, 40, 16, 32, 32, 48 },
    { STEALTH, 2, { 16, 80, 0 },  20,  8, 32, 16, 32, 32, 48 },
    { APC,     3, { 8, 48, 88 },  24, 12, 40, 24,  8, 16, 24 }
};

#ifdef GW_C64
/* What the cells have no room for goes over them on sprites, up to eight, of
 * 24 by 21 and one colour each. */
static const Slab SEDAN_MORE[] = {
    { 38, 19,  2,  5, C_LBLUE,  -4, -4 },      /* a glint, and the glass    */
    { 57, 19,  2,  5, C_LBLUE,  -3, -3 },
    { 35, 19, 13,  5, C_BLUE,   -6,  0 },
    { 53, 19, 13,  5, C_BLUE,    0,  7 },
    { 23, 39,  2,  2, C_WHITE,   0,  0 },      /* hub caps                  */
    { 87, 39,  2,  2, C_WHITE,   0,  0 },
    END
};
static const Slab CARGO_MORE[] = {
    { 77, 12,  1, 11, C_LBLUE,  -4, -4 },
    { 88, 12,  1, 11, C_LBLUE,  -4, -4 },
    { 73, 12,  6, 11, C_BLUE,    0,  0 },
    { 83, 12,  4, 11, C_BLUE,    0, 10 },
    { 32, 25,  4,  3, C_LRED,    0,  0 },      /* the stripe, mended        */
    { 37, 25,  3,  3, C_LRED,    0,  0 },
    { 64, 25,  4,  3, C_LRED,    0,  0 },
    { 69, 25, 11,  3, C_LRED,    0,  0 },
    { 23, 39,  2,  2, C_WHITE,   0,  0 },
    { 87, 39,  2,  2, C_WHITE,   0,  0 },
    END
};
static const Slab STEALTH_MORE[] = {
    { 66, 19, 32,  1, C_CYAN,    0,  0 },      /* a light along the visor   */
    { 70, 14,  8,  1, C_BLUE,    0,  0 },
    { 68, 16,  6,  1, C_BLUE,    0,  0 },
    { 56, 25, 20,  1, C_PURPLE,  0,  0 },
    { 22, 38,  4,  4, C_PURPLE,  0,  0 },
    { 86, 38,  4,  4, C_PURPLE,  0,  0 },
    END
};
static const Slab APC_MORE[] = {
    { 52, 19,  2,  2, C_WHITE,   0,  0 },      /* a star on the hull        */
    { 49, 21,  8,  1, C_WHITE,   0,  0 },
    { 51, 22,  4,  1, C_WHITE,   0,  0 },
    { 50, 23,  6,  1, C_WHITE,   0,  0 },
    { 76, 17, 10,  2, C_CYAN,    0,  2 },
    { 15, 39,  2,  2, C_LGREY,   0,  0 },
    { 55, 39,  2,  2, C_LGREY,   0,  0 },
    { 95, 39,  2,  2, C_LGREY,   0,  0 },
    END
};
static const Slab BAY_MORE[] = {               /* the face behind the mask  */
    { 37, 27,  4,  3, C_ORANGE,  0,  0 },
    { 45, 34,  2,  2, C_ORANGE,  0,  0 },
    END
};
#endif

static const Slab BAY[] = {
    {  0, 47, 208, 1, C_DGREY,   0,  0 },      /* the floor                 */
    {  3,  4,   2, 9, C_MGREY,   0,  0 },      /* the tool board            */
    {  8,  4,   5, 3, C_MGREY,   0,  0 },
    { 10,  7,   1, 7, C_MGREY,   0,  0 },
    { 16,  4,   3, 8, C_MGREY,   0,  0 },
    { 22,  4,   1, 10, C_MGREY,  0,  0 },
    { 25,  5,   4, 4, C_MGREY,   0,  0 },
    {  0, 15,  32, 1, C_MGREY,   0,  0 },
    {  0, 25,  24, 21, C_RED,    0,  0 },      /* the tool chest            */
    {  0, 30,  24, 1, C_BLACK,   0,  0 },
    {  0, 35,  24, 1, C_BLACK,   0,  0 },
    {  0, 40,  24, 1, C_BLACK,   0,  0 },
    {  9, 27,   6, 1, C_BLACK,   0,  0 },
    {  9, 32,   6, 1, C_BLACK,   0,  0 },
    {  9, 37,   6, 1, C_BLACK,   0,  0 },
    {  9, 42,   6, 1, C_BLACK,   0,  0 },
    { 168,  2, 40, 1, C_PURPLE,  0,  0 },      /* the sign                  */
    { 168, 14, 40, 1, C_PURPLE,  0,  0 },
    { 168, 17, 40, 1, C_DGREY,   0,  0 },      /* the roller door           */
    { 168, 19, 40, 1, C_DGREY,   0,  0 },
    { 168, 21, 40, 1, C_DGREY,   0,  0 },
    { 33, 24,   8, 8, C_YELLOW,  0,  0 },      /* Sparky, on one knee       */
    { 36, 26,   5, 3, C_BLACK,   0,  0 },
    { 31, 32,   9, 8, C_BLUE,    0,  0 },
    { 38, 34,   9, 2, C_BLUE,    0,  0 },
    { 31, 40,  13, 3, C_BLUE,    0,  0 },
    { 40, 40,   3, 7, C_BLUE,    0,  0 },
    { 28, 43,   6, 4, C_BLUE,    0,  0 },
    END
};
static const Slab WHEEL[] = {
    {  0,  0, 16, 15, C_BLACK,   0,  0 },
    {  5,  1,  6,  3, C_MGREY,  -3,  3 },
    {  1,  4, 14,  8, C_MGREY,   0,  0 },
    {  2, 12, 12,  3, C_MGREY,   3, -3 },
    {  5,  4,  6,  8, C_BLACK,   0,  0 },
    {  4,  5,  8,  6, C_BLACK,   0,  0 },
    {  6,  6,  4,  4, C_MGREY,   0,  0 },
    END
};
static const Slab DISH[] = {     /* its foot is at 6, 8                      */
    {  0,  0,  3,  5, C_WHITE,   3,  9 },
    {  6,  5,  7,  2, C_WHITE,   2, -1 },
    {  7,  7,  3,  1, C_WHITE,   0,  0 },
    { 10,  0,  2,  2, C_WHITE,   0,  0 },      /* the horn                  */
    END
};
static const Slab RACK[] = {     /* where there was room for luggage         */
    {  0,  0, 24,  8, C_BLACK,   0,  0 },
    {  0,  7, 24,  1, C_GREEN,   0,  0 },
    END
};
static const Slab MULE[] = {     /* the drone, with a crate on its back      */
    {  5, 24, 14,  8, C_ORANGE,  0,  0 },
    {  5, 27, 14,  1, C_BLACK,   0,  0 },
    { 11, 24,  2,  8, C_BLACK,   0,  0 },
    {  2, 33, 19,  6, C_YELLOW,  0,  0 },
    { 20, 31,  4,  5, C_YELLOW,  0,  0 },
    { 22, 33,  1,  1, C_BLACK,   0,  0 },
    {  3, 39,  2,  7, C_YELLOW,  0,  0 },
    {  8, 39,  2,  5, C_YELLOW,  0,  0 },
    { 14, 39,  2,  5, C_YELLOW,  0,  0 },
    { 19, 39,  2,  7, C_YELLOW,  0,  0 },
    {  5, 35, 12,  1, C_BLACK,   0,  0 },
    END
};

/* The bay, and the car with all that is on it, back to front. The tables are
 * read in here alone, since on the C64 they share its page of memory. */
static void fit(uint8_t chassis, uint8_t mods)
{
    const Look *l = &look[(chassis - 1) & 3];
    const Slab *s;
    uint8_t part, x, y, i;
    int a, b;

    box(0, 0, GARAGE_W, GARAGE_TALL, C_BLACK);
    rack_x = (uint8_t)(CAR_X + l->rack_x);
    rack_y = l->rack_y;
    for (part = 0; part < 8; ++part) {
        s = 0;
        x = y = 0;
        if (part == 0) {
            s = BAY;
        } else if (part == 1 && (mods & VAN_SIGINT_DISH)) {
            s = DISH;
            x = (uint8_t)(CAR_X + l->dish_x - 6);
            y = (uint8_t)(l->dish_y - 8);
        } else if (part == 2) {
            s = l->slab;
            x = CAR_X;
        } else if (part >= 3 && part < 3 + l->wheels) {
            s = WHEEL;
            x = (uint8_t)(CAR_X + l->wheel[part - 3]);
            y = 32;
        } else if (part == 6 && (mods & VAN_TRUNK_MAINFRAME)) {
            s = RACK;
            x = rack_x;
            y = rack_y;
        } else if (part == 7 && (mods & VAN_LOOT_MULE)) {
            s = MULE;
            x = 176;
        }
        for (; s && s->w; ++s) {
            if (s->h == 1 || (!s->left && !s->right)) {
                box(x + s->x, y + s->y, s->w, s->h, s->ink);
                continue;
            }
            for (i = 0; i < s->h; ++i) {         /* a line at a time         */
                a = s->left * i / (s->h - 1);
                b = s->right * i / (s->h - 1);
                box(x + s->x + a, y + s->y + i, s->w - a + b, 1, s->ink);
            }
        }
    }
#ifdef GW_C64
    for (part = 0; part < 2; ++part) {
        s = part ? BAY_MORE
          : l->slab == SEDAN ? SEDAN_MORE : l->slab == CARGO ? CARGO_MORE
          : l->slab == STEALTH ? STEALTH_MORE : APC_MORE;
        x = (uint8_t)(part ? 0 : CAR_X);
        for (; s->w; ++s) {
            for (i = 0; i < s->h; ++i) {
                a = s->h > 1 ? s->left * i / (s->h - 1) : 0;
                b = s->h > 1 ? s->right * i / (s->h - 1) : 0;
                spr_rect(ox + x + s->x + a, oy + s->y + i,
                         (uint8_t)(s->w - a + b), 1, s->ink,
                         ox + x + s->x + (s->left < 0 ? s->left : 0));
            }
        }
    }
#endif
    gfx_text(ox + 172, oy + 5, "OPEN", C_LRED);
    if (mods & VAN_FARADAY_HULL) {               /* crossed wires            */
        box(CAR_X + l->mesh_x, l->mesh_y, l->mesh_w, 8, C_BLACK);
        for (x = 0; x < l->mesh_w; ++x) {
            y = x & 7;
            y = y > 3 ? 7 - y : y;
            box(CAR_X + l->mesh_x + x, l->mesh_y + y, 1, 1, C_CYAN);
            box(CAR_X + l->mesh_x + x, l->mesh_y + 6 - y, 1, 1, C_CYAN);
        }
    }
}

/* What moves: the lights on the racks and the sparks off the torch. */
void garage_draw(int x, int y, uint8_t chassis, uint8_t mods, unsigned clock,
                 int fresh)
{
    static const uint8_t at[8][2] = {
        { 51, 33 }, { 49, 31 }, { 53, 38 }, { 49, 39 },
        { 54, 29 }, { 52, 36 }, { 50, 28 }, { 48, 38 }
    };
    uint8_t i, k;

#ifdef GW_C64
    ox = (uint8_t)x;
    oy = (uint8_t)y;
#else
    ox = x;
    oy = y;
#endif
    if (fresh) {
        fit(chassis, mods);
    }
    if (mods & VAN_TRUNK_MAINFRAME) {
        for (i = 0; i < 10; ++i) {
            box(rack_x + 2 + i % 5 * 4, rack_y + 2 + i / 5 * 3, 2, 1,
                (clock / 9 + i * 5) % 7 < 3 ? C_GREEN : C_LGREEN);
        }
    }
    box(48, 24, 8, 16, C_BLACK);
    if ((clock / 32) % 3 == 2) {                 /* a look at the work       */
        return;
    }
    k = (uint8_t)(clock / 4);
    for (i = 0; i < 4; ++i) {
        box(at[(k + i) & 7][0], at[(k + i) & 7][1], 1, 1, C_YELLOW);
    }
    box(48, 34, 5, 2, C_YELLOW);
    box(50, 33, 1, 4, C_YELLOW);
}

#ifdef CAM_SCENES
static void car_part(const Slab *s, int x, int y, int scale)
{
    int i, a, b, h;

    for (; s->w; ++s) {
        h = s->h * scale;
        for (i = 0; i < h; ++i) {
            a = h > scale ? s->left * scale * i / (h - 1) : 0;
            b = h > scale ? s->right * scale * i / (h - 1) : 0;
            gfx_rect(x + s->x * scale + a, y + s->y * scale + i,
                     s->w * scale - a + b, 1, s->ink);
        }
    }
}

void garage_car(int x, int y, uint8_t chassis, int scale)
{
    const Look *l = &look[(chassis - 1) & 3];
    int i;

    car_part(l->slab, x, y, scale);
    for (i = 0; i < l->wheels; ++i) {
        car_part(WHEEL, x + l->wheel[i] * scale, y + 32 * scale, scale);
    }
}
#endif
