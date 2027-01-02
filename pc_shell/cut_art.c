/*
 * The cutscenes' pictures. See cutscene.h.
 *
 * Each is painted once: shapes of some stuff, with light and shade breathed on
 * them, and then every dot is given one of the few colours that stuff comes
 * in, dithered in between. What moves is drawn over a copy of that.
 */
#include "cutscene.h"

#ifdef CAM_SCENES

#include <string.h>

#include "garage.h"
#include "gfx.h"
#include "portrait.h"

/* What things are made of, as the colours from dark to light. A tone is 64 for
 * each step along them. */
enum { SKY, DUSK, WALL, STEEL, SKIN, HAIR, COAT, HIDE, WOOD, NEON, ROSE, FIRE,
       LEAF, PAPER, GOLD, DEEP, WRAP, LINEN, ASH, PALE, VOID, STUFFS };
#define TONES 6
static const uint8_t ramp[STUFFS][TONES] = {
    { C_BLACK, C_BLUE, C_PURPLE, C_LRED, C_YELLOW, C_WHITE },
    { C_BLACK, C_BLUE, C_LBLUE, C_CYAN, C_WHITE, C_WHITE },
    { C_BLACK, C_BROWN, C_ORANGE, C_LRED, C_LGREY, C_WHITE },
    { C_BLACK, C_DGREY, C_MGREY, C_LGREY, C_WHITE, C_WHITE },
    { C_BLACK, C_BROWN, C_ORANGE, C_LRED, C_YELLOW, C_WHITE },
    { C_BLACK, C_DGREY, C_MGREY, C_LGREY, C_WHITE, C_WHITE },
    { C_BLACK, C_BLUE, C_DGREY, C_LBLUE, C_LGREY, C_WHITE },
    { C_BLACK, C_BROWN, C_RED, C_LRED, C_YELLOW, C_WHITE },
    { C_BLACK, C_BROWN, C_ORANGE, C_LRED, C_YELLOW, C_WHITE },
    { C_BLACK, C_BLUE, C_LBLUE, C_CYAN, C_WHITE, C_WHITE },
    { C_BLACK, C_BLUE, C_PURPLE, C_LRED, C_WHITE, C_WHITE },
    { C_BLACK, C_RED, C_ORANGE, C_LRED, C_YELLOW, C_WHITE },
    { C_BLACK, C_DGREY, C_GREEN, C_LGREEN, C_WHITE, C_WHITE },
    { C_BLACK, C_BROWN, C_MGREY, C_LGREY, C_WHITE, C_WHITE },
    { C_BLACK, C_BROWN, C_ORANGE, C_YELLOW, C_WHITE, C_WHITE },
    { C_BLACK, C_BROWN, C_BROWN, C_ORANGE, C_LRED, C_YELLOW },
    { C_BLACK, C_BLUE, C_PURPLE, C_PURPLE, C_LRED, C_WHITE },
    { C_BLACK, C_DGREY, C_LBLUE, C_LGREY, C_WHITE, C_WHITE },
    { C_BLACK, C_DGREY, C_GREEN, C_LGREY, C_LGREEN, C_WHITE },
    { C_BLACK, C_PURPLE, C_LRED, C_LGREY, C_WHITE, C_WHITE },
    { C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK }
};
static const uint8_t bayer[16] = {
    0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5
};
#define DOT(x, y) bayer[((y) & 3) * 4 + ((x) & 3)]

static uint8_t stuff[CUT_H][CUT_W];
static int16_t tone[CUT_H][CUT_W];
static uint8_t still[CUT_H][CUT_W];          /* the one that is painted     */

/* --- paint ---------------------------------------------------------------- */

static void dab(int x, int y, int m, int t)
{
    if (x >= 0 && x < CUT_W && y >= 0 && y < CUT_H) {
        stuff[y][x] = (uint8_t)m;
        tone[y][x] = (int16_t)t;
    }
}

/* From one tone at the top to another at the bottom. */
static void slab(int x, int y, int w, int h, int m, int top, int bottom)
{
    int i, j;

    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; ++i) {
            dab(x + i, y + j, m,
                top + (h > 1 ? (bottom - top) * j / (h - 1) : 0));
        }
    }
}

/* Any outline, as x, y pairs. */
static void shape(int m, int t, const int16_t *xy, int n)
{
    int y, i, j, k, top = CUT_H, low = 0;

    for (i = 0; i < n; ++i) {
        top = xy[i * 2 + 1] < top ? xy[i * 2 + 1] : top;
        low = xy[i * 2 + 1] > low ? xy[i * 2 + 1] : low;
    }
    for (y = top < 0 ? 0 : top; y <= low && y < CUT_H; ++y) {
        int at[16], c = 0;

        for (i = 0, j = n - 1; i < n; j = i++) {
            int x0 = xy[j * 2], y0 = xy[j * 2 + 1];
            int x1 = xy[i * 2], y1 = xy[i * 2 + 1];

            if ((y0 <= y) != (y1 <= y) && c < 16) {
                at[c++] = x0 + (y * 2 + 1 - y0 * 2) * (x1 - x0) /
                          ((y1 - y0) * 2);
            }
        }
        for (i = 1; i < c; ++i) {
            for (j = i; j && at[j - 1] > at[j]; --j) {
                k = at[j];
                at[j] = at[j - 1];
                at[j - 1] = k;
            }
        }
        for (i = 0; i + 1 < c; i += 2) {
            for (k = at[i]; k < at[i + 1]; ++k) {
                dab(k, y, m, t);
            }
        }
    }
}
#define SHAPE(m, t, ...) do {                                               \
    static const int16_t xy_[] = { __VA_ARGS__ };                           \
    shape(m, t, xy_, (int)(sizeof xy_ / sizeof xy_[0] / 2));                \
} while (0)

static void oval(int cx, int cy, int rx, int ry, int m, int t)
{
    int x, y;

    for (y = -ry; y <= ry; ++y) {
        for (x = -rx; x <= rx; ++x) {
            if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) {
                dab(cx + x, cy + y, m, t);
            }
        }
    }
}

static int root(int n)
{
    int r = 0, b = 1 << 14;

    for (; b; b >>= 1) {
        if ((r + b) * (r + b) <= n) {
            r += b;
        }
    }
    return r;
}

/* Something round and long, from one thickness to another and lit from the
 * upper right: lean is how much. */
static void limb(int x0, int y0, int r0, int x1, int y1, int r1, int m, int t,
                 int lean)
{
    int dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
    int big = r0 > r1 ? r0 : r1, x, y;
    int left = (x0 < x1 ? x0 : x1) - big, right = (x0 > x1 ? x0 : x1) + big;
    int top = (y0 < y1 ? y0 : y1) - big, low = (y0 > y1 ? y0 : y1) + big;

    len2 = len2 ? len2 : 1;
    for (y = top; y <= low; ++y) {
        for (x = left; x <= right; ++x) {
            int k = ((x - x0) * dx + (y - y0) * dy) * 256 / len2, r, ex, ey, d;

            k = k < 0 ? 0 : k > 256 ? 256 : k;
            r = r0 * 16 + (r1 - r0) * 16 * k / 256;
            ex = (x - x0) * 16 - dx * k / 16;
            ey = (y - y0) * 16 - dy * k / 16;
            d = root(ex * ex + ey * ey);
            if (d <= r) {
                dab(x, y, m, t + (r ? (ex - ey) * lean / r : 0) -
                             (r ? d * d / r * lean / (r * 2) : 0));
            }
        }
    }
}

/* Light, or shade if it is less than nothing, on one stuff or on all. */
static void light(int cx, int cy, int rx, int ry, int amount, int m)
{
    int x, y;

    for (y = cy - ry; y <= cy + ry; ++y) {
        for (x = cx - rx; x <= cx + rx; ++x) {
            int d, k;

            if (x < 0 || x >= CUT_W || y < 0 || y >= CUT_H ||
                (m >= 0 && stuff[y][x] != m)) {
                continue;
            }
            d = (x - cx) * (x - cx) * 256 / (rx * rx) +
                (y - cy) * (y - cy) * 256 / (ry * ry);
            if (d < 256) {
                k = (256 - d) * (256 - d) / 256;
                tone[y][x] = (int16_t)(tone[y][x] + amount * k / 256);
            }
        }
    }
}
#define ALL (-1)

static void line(int x0, int y0, int x1, int y1, int m, int t)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int n = dx > dy ? dx : dy, i;

    for (i = 0; i <= n; ++i) {
        dab(x0 + (n ? (x1 - x0) * i / n : 0), y0 + (n ? (y1 - y0) * i / n : 0),
            m, t);
    }
}

/* A crease: darker, or lighter, whatever is under it. */
static void crease(int x0, int y0, int x1, int y1, int amount)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int n = dx > dy ? dx : dy, i, x, y;

    for (i = 0; i <= n; ++i) {
        x = x0 + (n ? (x1 - x0) * i / n : 0);
        y = y0 + (n ? (y1 - y0) * i / n : 0);
        if (x >= 0 && x < CUT_W && y >= 0 && y < CUT_H) {
            tone[y][x] = (int16_t)(tone[y][x] + amount);
        }
    }
}

static unsigned hash(int x, int y)
{
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u;

    n = (n ^ n >> 13) * 1274126177u;
    return (n ^ n >> 16) & 255u;
}

/* 0..255, smooth over cells of w by h. */
static int cloud(int x, int y, int w, int h)
{
    int i = x >= 0 ? x / w : -((w - 1 - x) / w);
    int j = y >= 0 ? y / h : -((h - 1 - y) / h);
    int a = (x - i * w) * 256 / w, b = (y - j * h) * 256 / h, p, q;

    a = a * a / 256 * (768 - 2 * a) / 256;
    b = b * b / 256 * (768 - 2 * b) / 256;
    p = (int)hash(i, j) * (256 - a) + (int)hash(i + 1, j) * a;
    q = (int)hash(i, j + 1) * (256 - a) + (int)hash(i + 1, j + 1) * a;
    return (p / 256 * (256 - b) + q / 256 * b) / 256;
}

static void weather(int x, int y, int w, int h, int m, int amount, int cw,
                    int ch)
{
    int i, j;

    for (j = y; j < y + h && j < CUT_H; ++j) {
        for (i = x; i < x + w && i < CUT_W; ++i) {
            if (m < 0 || stuff[j][i] == m) {
                tone[j][i] = (int16_t)(tone[j][i] +
                    (cloud(i, j, cw, ch) * 2 + cloud(i + 500, j, cw / 2 + 1,
                                                     ch / 2 + 1) - 384) *
                    amount / 384);
            }
        }
    }
}

static int colour(int m, int t, int x, int y)
{
    int k;

    t = t < 0 ? 0 : t > (TONES - 1) * 64 ? (TONES - 1) * 64 : t;
    k = t / 64;
    return ramp[m][k + (t % 64 > DOT(x, y) * 4 + 2)];
}

/* All of it into the framebuffer, for what is drawn in plain colours. */
static void develop(void)
{
    int x, y;

    for (y = 0; y < CUT_H; ++y) {
        for (x = 0; x < CUT_W; ++x) {
            gfx_fb[y][x] = (uint8_t)colour(stuff[y][x], tone[y][x], x, y);
        }
    }
}

static void blank(int m, int top, int bottom)
{
    slab(0, 0, CUT_W, CUT_H, m, top, bottom);
}

/* --- what moves ----------------------------------------------------------- */

static void rain(uint32_t clock, int n, int low, int near, int far)
{
    int i, k;

    for (i = 0; i < n; ++i) {
        int speed = 448 + i * 53 % 384;
        int y = (int)((uint32_t)(i * 61 * 256) + clock * (uint32_t)speed) /
                256 % (low + 15) - 15;
        int x = (i * 97 + 13 + CUT_W - (int)(clock / 4 % CUT_W)) % CUT_W;

        for (k = 0; k < 4 + i % 5 && y + k < low; ++k) {
            gfx_px(x - k / 4, y + k, i % 3 ? far : near);
        }
    }
}

/* Smoke off a point, tall dots high. */
static void smoke(int x, int y, int tall, int wide, int lean, uint32_t clock,
                  int light_, int dark)
{
    int i, j;

    for (i = 1; i < tall; ++i) {
        int fan = 1 + wide * i / tall;
        int mid = (cloud(7, (y - i) * 2 + (int)clock, 9, 28) - 128) * i /
                  tall * wide / 90 + lean * i / tall;

        for (j = -fan; j <= fan; ++j) {
            int t = 15 - i * 11 / tall - (j < 0 ? -j : j) * 7 / fan +
                    (cloud(j + 90, y - i + (int)clock / 2, 5, 9) - 128) / 20;

            if (t > DOT(x + mid + j, y - i)) {
                gfx_px(x + mid + j, y - i, t > 9 ? light_ : dark);
            }
        }
    }
}

/* Flames standing on a line. */
static void flames(int x, int w, int y, int tall, uint32_t clock)
{
    int i, j;

    for (i = 0; i < w; ++i) {
        int edge = i < w - i ? i : w - i, h = tall;

        h = edge < tall ? h * (64 + edge * 192 / tall) / 256 : h;
        for (j = 0; j < h; ++j) {
            int up = j + (int)(clock * 3 / 2);
            int t = cloud(x + i, -up, 11, 17) * 3 / 2 +
                    cloud(x + i + 99, -up - (int)clock / 2, 5, 8) / 2 -
                    j * 500 / h + 84;

            if (t > 24 && (t = colour(FIRE, t, x + i, y - j)) != C_BLACK) {
                gfx_px(x + i, y - j, t);
            }
        }
    }
}

/* Water, or a wet street, giving back what is above the line. */
static void mirror(int line_y, int dim, uint32_t clock)
{
    int x, y;

    for (y = line_y; y < CUT_H; ++y) {
        int d = y - line_y, from = line_y - 1 - d * 3 / 2;
        int sway = (cloud(3, y * 7 - (int)clock, 9, 11) - 128) * (d + 6) / 700;

        for (x = 0; x < CUT_W && from >= 0; ++x) {
            int at = x + sway;

            at = at < 0 ? 0 : at >= CUT_W ? CUT_W - 1 : at;
            if (DOT(x, y) >= dim && gfx_fb[from][at] != C_BLACK) {
                gfx_px(x, y, gfx_fb[from][at]);
            }
        }
    }
}

static void down(int x, int y, const char *s, int color)
{
    char one[2] = { 0, 0 };

    for (; *s; ++s, y += 9) {
        one[0] = *s;
        gfx_text(x, y, one, color);
    }
}

/* --- Vex ------------------------------------------------------------------- */

/* His head and shoulders, drawn for a close-up about 176, 64, and carried to
 * cx, cy at so many 128ths of the size. */
static int vx, vy, vs;
#define VX(a) (vx + ((a) - 176) * vs / 128)
#define VY(a) (vy + ((a) - 64) * vs / 128)
#define VR(a) ((a) * vs / 128 ? (a) * vs / 128 : 1)

static void vshape(int m, int t, const int16_t *xy, int n)
{
    int16_t to[48];
    int i;

    for (i = 0; i < n; ++i) {
        to[i * 2] = (int16_t)VX(xy[i * 2]);
        to[i * 2 + 1] = (int16_t)VY(xy[i * 2 + 1]);
    }
    shape(m, t, to, n);
}
#define VSHAPE(m, t, ...) do {                                              \
    static const int16_t xy_[] = { __VA_ARGS__ };                           \
    vshape(m, t, xy_, (int)(sizeof xy_ / sizeof xy_[0] / 2));               \
} while (0)

static void vlight(int x, int y, int rx, int ry, int amount, int m)
{
    light(VX(x), VY(y), VR(rx), VR(ry), amount, m);
}

static void vcrease(int x0, int y0, int x1, int y1, int amount)
{
    crease(VX(x0), VY(y0), VX(x1), VY(y1), amount);
}

static void vline(int x0, int y0, int x1, int y1, int m, int t)
{
    line(VX(x0), VY(y0), VX(x1), VY(y1), m, t);
}

static void vex(int cx, int cy, int size, int looks_down)
{
    int i, lid = looks_down ? 3 : 0;

    vx = cx;
    vy = cy;
    vs = size;
    /* The coat, its collar up. */
    VSHAPE(COAT, 88, 92, 190, 100, 142, 122, 122, 150, 110, 204, 110, 232, 120,
           256, 140, 266, 190);
    vlight(232, 132, 36, 26, 90, COAT);
    vlight(108, 150, 30, 40, -60, COAT);
    /* His neck, and the shirt. */
    VSHAPE(SKIN, 78, 158, 92, 194, 92, 198, 128, 176, 142, 154, 128);
    vlight(176, 104, 26, 14, -70, SKIN);
    VSHAPE(HAIR, 40, 154, 122, 176, 140, 198, 122, 206, 190, 146, 190);
    VSHAPE(COAT, 130, 196, 116, 212, 98, 222, 106, 214, 134, 190, 168, 180, 190,
           178, 190);
    VSHAPE(COAT, 74, 156, 116, 140, 98, 129, 108, 138, 136, 164, 168, 174, 190,
           176, 190);
    vlight(214, 112, 14, 26, 70, COAT);
    vlight(200, 150, 22, 30, -50, COAT);
    vlight(132, 112, 14, 22, 36, COAT);
    vlight(160, 150, 22, 30, -50, COAT);
    vline(212, 98, 196, 116, COAT, 240);
    vline(222, 106, 214, 134, COAT, 200);
    vline(140, 98, 156, 116, COAT, 150);

    /* Ears, then the head. */
    oval(VX(143), VY(64), VR(6), VR(11), SKIN, 120);
    oval(VX(210), VY(64), VR(6), VR(11), SKIN, 150);
    vlight(210, 64, 4, 7, -60, SKIN);
    vlight(144, 64, 3, 7, -50, SKIN);
    VSHAPE(SKIN, 136, 152, 22, 164, 12, 188, 12, 201, 22, 207, 40, 207, 62, 204,
           80, 197, 96, 187, 106, 167, 106, 156, 96, 148, 80, 145, 62, 145, 40);
    vlight(200, 58, 46, 62, 52, SKIN);
    vlight(150, 60, 26, 70, -66, SKIN);
    vlight(178, 26, 30, 14, 26, SKIN);
    /* Sockets, cheeks, and where the jaw turns under. */
    vlight(161, 53, 13, 10, -62, SKIN);
    vlight(192, 53, 13, 10, -70, SKIN);
    vlight(156, 84, 9, 18, -30, SKIN);
    vlight(199, 86, 9, 18, -46, SKIN);
    vlight(196, 68, 11, 6, 40, SKIN);
    vlight(160, 69, 9, 5, 30, SKIN);
    vlight(176, 104, 24, 8, -50, SKIN);
    /* The nose. */
    vlight(171, 68, 6, 16, -54, SKIN);
    vlight(178, 66, 4, 18, 56, SKIN);
    vlight(180, 76, 6, 5, 46, SKIN);
    vlight(177, 84, 12, 5, -76, SKIN);
    vcrease(169, 80, 173, 81, -70);
    vcrease(184, 79, 187, 80, -60);
    vcrease(167, 78, 161, 90, -48);
    vcrease(189, 78, 195, 90, -52);
    /* Forehead and the corners of his eyes. */
    vcrease(162, 31, 192, 30, -40);
    vcrease(160, 36, 194, 35, -46);
    vcrease(174, 43, 173, 48, -50);
    vcrease(179, 43, 180, 48, -44);
    vcrease(201, 54, 205, 52, -50);
    vcrease(201, 57, 205, 58, -50);
    vcrease(154, 60, 168, 62, -36);
    vcrease(186, 62, 200, 60, -44);
    /* Brows. */
    VSHAPE(HAIR, 52, 152, 46, 156, 42, 171, 46, 171, 50, 156, 46);
    VSHAPE(HAIR, 74, 182, 50, 182, 46, 198, 41, 203, 46, 198, 46);
    /* His eyes, such as you can see of them. */
    VSHAPE(PAPER, 190, 155, 55, 161, 52, 169, 55, 162, 58);
    VSHAPE(PAPER, 230, 184, 55, 192, 52, 199, 55, 191, 58);
    oval(VX(164), VY(54 + lid / 2), VR(2), VR(3), VOID, 0);
    oval(VX(190), VY(54 + lid / 2), VR(2), VR(3), VOID, 0);
    for (i = 0; i <= 1 + lid; ++i) {
        vline(154, 54 + i, 161, 51 + i, SKIN, i == 1 + lid ? 10 : 84);
        vline(161, 51 + i, 170, 54 + i, SKIN, i == 1 + lid ? 10 : 84);
        vline(183, 54 + i, 192, 51 + i, SKIN, i == 1 + lid ? 10 : 120);
        vline(192, 51 + i, 200, 54 + i, SKIN, i == 1 + lid ? 10 : 120);
    }
    /* A mouth that has heard it before. */
    vline(165, 92, 176, 93, SKIN, 6);
    vline(176, 93, 188, looks_down ? 94 : 90, SKIN, 6);
    vlight(177, 97, 11, 4, 40, SKIN);
    vcrease(169, 100, 184, 100, -56);
    vlight(178, 104, 9, 4, 30, SKIN);
    /* Two days of beard. */
    for (i = 0; i < 260; ++i) {
        int x = 148 + (int)hash(i, 1) * 58 / 256;
        int y = 82 + (int)hash(i, 2) * 25 / 256;
        int in = x < 176 ? x - 148 : 205 - x;

        if (stuff[VY(y)][VX(x)] == SKIN && (y > 96 || in < (y - 78))) {
            crease(VX(x), VY(y), VX(x), VY(y), -44);
        }
    }
    /* Grey, going back at the sides, and not combed. */
    VSHAPE(HAIR, 96, 143, 58, 141, 36, 147, 18, 160, 6, 180, 3, 198, 7, 209, 20,
           212, 40, 209, 58, 206, 42, 202, 30, 194, 22, 186, 27, 176, 18, 168,
           26, 158, 23, 150, 32, 147, 44);
    vlight(194, 12, 24, 16, 110, HAIR);
    vlight(148, 30, 12, 30, -60, HAIR);
    for (i = 0; i < 26; ++i) {
        int x = 146 + i * 62 / 25;

        vcrease(x, 6 + (i * 7) % 5, x + (x - 176) / 5, 20 + i * 11 % 13,
                i & 1 ? 54 : -60);
    }
    vline(164, 6, 158, 0, HAIR, 90);
    vline(184, 4, 190, -2, HAIR, 150);
    vline(200, 9, 208, 4, HAIR, 170);
    vline(150, 17, 142, 13, HAIR, 70);
    /* The cigarette. */
    for (i = 0; i < (size > 80 ? 3 : 1); ++i) {
        vline(188, 91 + i, 208, 98 + i, PAPER, 250 - i * 50);
        vline(208, 98 + i, 212, 99 + i, FIRE, 250);
    }
}
#define EMBER_X 213
#define EMBER_Y 99

/* Booth four: red hide, buttoned down. */
static void banquette(int top, int low, int t)
{
    int x, y;

    slab(0, top, CUT_W, low - top, HIDE, t, t - 20);
    slab(0, top, CUT_W, 3, HIDE, t + 60, t + 30);
    for (x = 16; x < CUT_W; x += 32) {
        for (y = top + 3; y < low; ++y) {
            dab(x, y, HIDE, 20);
            crease(x + 1, y, x + 3, y, 26);
            crease(x - 3, y, x - 1, y, -26);
        }
        for (y = top + 20; y < low; y += 26) {
            oval(x, y, 2, 2, GOLD, 110);
            crease(x - 8, y - 5, x - 2, y, -40);
            crease(x + 2, y, x + 8, y - 5, -40);
        }
    }
}

static void paint_vex(int looks_down)
{
    blank(WOOD, 52, 40);
    banquette(40, CUT_H, 110);
    light(0, 60, 130, 120, -110, HIDE);
    light(276, 20, 90, 90, 80, ALL);
    light(20, 90, 60, 70, 40, HIDE);
    vex(168, looks_down ? 68 : 64, 128, looks_down);
}

static void move_vex(uint32_t clock, int looks_down)
{
    int y = looks_down ? 4 : 0;

    vx = 168;
    vy = 64 + y;
    vs = 128;
    smoke(EMBER_X - 8, EMBER_Y + y - 2, 96, 14, 34, clock, C_LGREY, C_MGREY);
    gfx_rect(EMBER_X - 10, EMBER_Y + y, 3, 2,
             clock / 40 % 3 ? C_LRED : C_YELLOW);
    if (!looks_down && clock % 290 < 7) {    /* a blink */
        gfx_rect(147, 53, 15, 4, C_BROWN);
        gfx_rect(175, 53, 16, 4, C_ORANGE);
        gfx_rect(147, 57, 15, 1, C_BLACK);
        gfx_rect(175, 57, 16, 1, C_BLACK);
    }
}

/* --- across the table ----------------------------------------------------- */

static void glass(int x, int y, int full)
{
    slab(x, y, 15, 20, STEEL, 60, 40);
    slab(x + 1, y + 20 - full, 13, full - 2, GOLD, 170, 90);
    slab(x + 1, y + 20 - full, 13, 1, GOLD, 240, 240);
    slab(x, y, 1, 20, STEEL, 220, 120);
    slab(x + 14, y, 1, 20, STEEL, 250, 190);
    slab(x + 3, y + 2, 1, 15, STEEL, 250, 160);
    slab(x, y, 15, 1, STEEL, 250, 250);
    slab(x, y + 18, 15, 2, STEEL, 180, 120);
}

static void paint_booth(int glasses)
{
    int i;

    blank(WOOD, 60, 50);
    for (i = 0; i < CUT_W; i += 20) {        /* panelling */
        slab(i, 0, 1, 40, WOOD, 10, 10);
        slab(i + 1, 0, 1, 40, WOOD, 90, 90);
    }
    /* A window on the wet street, and somebody else's neon. */
    slab(10, 4, 74, 62, STEEL, 90, 60);
    slab(13, 7, 68, 56, SKY, 50, 130);
    light(34, 30, 26, 24, 120, SKY);
    light(66, 48, 24, 20, 90, SKY);
    slab(46, 7, 2, 56, STEEL, 80, 60);
    banquette(44, 112, 100);
    light(160, 60, 150, 90, 70, ALL);
    light(0, 90, 90, 60, -70, ALL);
    light(320, 90, 90, 60, -70, ALL);
    slab(236, 10, 26, 24, VOID, 0, 0);

    vex(164, 62, 74, 0);
    /* His arms, on the table. */
    limb(122, 106, 11, 142, 118, 8, COAT, 120, 40);
    limb(208, 106, 11, 190, 118, 8, COAT, 150, 40);
    limb(144, 117, 5, 156, 119, 4, SKIN, 150, 40);
    limb(188, 117, 5, 176, 119, 4, SKIN, 160, 40);

    /* The table. */
    SHAPE(WOOD, 130, 18, 114, 302, 114, 340, 150, -20, 150);
    for (i = 0; i < 9; ++i) {
        crease(18 - i * 5, 116 + i * 3, 302 + i * 5, 116 + i * 3,
               i & 1 ? -30 : 22);
    }
    slab(18, 113, 284, 1, WOOD, 230, 230);
    light(160, 126, 130, 22, 80, WOOD);
    light(160, 120, 44, 5, -80, WOOD);
    /* What is on it. */
    limb(144, 117, 5, 157, 119, 4, SKIN, 160, 40);
    limb(188, 117, 5, 175, 119, 4, SKIN, 170, 40);
    oval(108, 126, 17, 6, VOID, 0);
    oval(108, 124, 17, 6, STEEL, 130);
    oval(108, 124, 13, 4, STEEL, 50);
    for (i = 0; i < 6; ++i) {                /* the ashtray is full */
        line(98 + i * 4, 124 - i % 3, 101 + i * 4, 119 + i % 2, PAPER, 230);
        dab(98 + i * 4, 124 - i % 3, WOOD, 150);
    }
    glass(214, 108, glasses > 1 ? 11 : 5);
    if (glasses > 1) {
        glass(146, 118, 11);                 /* and this one is yours */
    }
    /* The terminal. */
    slab(252, 86, 46, 34, STEEL, 120, 70);
    slab(256, 90, 38, 24, LEAF, 60, 40);
    light(274, 102, 40, 30, 50, LEAF);
    slab(250, 120, 50, 4, STEEL, 150, 90);
    /* The lamp over it all. */
    slab(159, 0, 2, 12, STEEL, 70, 70);
    SHAPE(LEAF, 110, 150, 10, 170, 10, 192, 24, 128, 24);
    light(150, 18, 14, 12, 70, LEAF);
    slab(130, 24, 60, 2, GOLD, 300, 300);
}

static void trim_booth(void)
{
    gfx_rect(237, 11, 24, 22, C_BLACK);
    gfx_rect(236, 10, 26, 1, C_ORANGE);
    gfx_rect(236, 33, 26, 1, C_ORANGE);
    gfx_rect(236, 10, 1, 24, C_ORANGE);
    gfx_rect(261, 10, 1, 24, C_ORANGE);
    {
        static const uint8_t gold[2] = { C_YELLOW, C_ORANGE };

        gfx_text_big(241, 14, "4", 2, gold, 2);
    }
}

static void move_booth(uint32_t clock)
{
    int i, x, y;

    for (i = 0; i < 26; ++i) {               /* rain on the window */
        x = 14 + i * 29 % 66;
        y = 7 + (int)((clock * (uint32_t)(2 + i % 3) / 4 +
                       (uint32_t)i * 17) % 56);
        if (x != 46 && x != 47) {
            gfx_px(x, y, C_LBLUE);
            gfx_px(x, y > 8 ? y - 1 : y, C_BLUE);
        }
    }
    vx = 164;
    vy = 62;
    vs = 74;
    smoke(VX(EMBER_X), VY(EMBER_Y) - 1, 54, 8, 20, clock, C_LGREY, C_MGREY);
    gfx_px(VX(EMBER_X), VY(EMBER_Y), clock / 40 % 3 ? C_LRED : C_YELLOW);
    for (i = 0; i < 7; ++i) {
        gfx_rect(259, 92 + i * 3, 4 + (int)hash(i, (int)(clock / 24) + i) / 9,
                 1, i % 3 ? C_GREEN : C_LGREEN);
    }
}

/* --- the city ------------------------------------------------------------- */

static void tower(int x, int top, int w, int low, int m, int t, int seed,
                  int lit)
{
    int i, j;

    slab(x, top, w, low - top, m, t, t + 20);
    slab(x + w - 2, top, 2, low - top, m, t + 50, t + 50);
    slab(x, top, 1, low - top, m, t - 20, t - 20);
    for (j = top + 4; j < low - 2; j += 4) {
        for (i = x + 3; i < x + w - 4; i += 4) {
            unsigned h = hash(i + seed * 31, j);

            if ((int)h < lit) {
                slab(i, j, 2, 2, h & 1 ? GOLD : NEON, 190, 190);
            }
        }
    }
}

static void paint_city(int dawn)
{
    int i, x;

    blank(SKY, dawn ? 70 : 6, dawn ? 330 : 176);
    weather(0, 0, CUT_W, 120, SKY, 70, 60, 18);
    light(160, 110, 190, 60, 60, SKY);
    for (i = 0, x = -4; x < CUT_W; ++i) {    /* far off */
        int w = 9 + (int)hash(i, 5) / 18, h = 36 + (int)hash(i, 6) / 6;

        slab(x, 128 - h, w, h, DUSK, 74, 50);
        slab(x + w / 2, 128 - h - (i % 3 ? 0 : 8), 1, 8, DUSK, 74, 74);
        x += w + (int)hash(i, 7) / 90;
    }
    /* The Spire. */
    SHAPE(STEEL, 74, 152, 130, 156, 30, 160, 14, 161, 2, 163, 2, 164, 14, 168, 30,
          172, 130);
    light(170, 70, 12, 80, 70, STEEL);
    for (i = 34; i < 128 && !dawn; i += 6) {
        slab(158, i, 8, 1, NEON, 200, 200);
    }
    SHAPE(STEEL, 90, 146, 62, 178, 62, 174, 70, 150, 70);
    slab(146, 62, 33, 1, dawn ? STEEL : NEON, 260, 260);
    /* The four who own it. */
    tower(22, 34, 44, 130, HIDE, 40, 1, 60);
    tower(92, 44, 38, 130, LEAF, 30, 2, 66);
    tower(194, 44, 40, 130, ROSE, 50, 3, 62);
    tower(256, 28, 46, 130, DUSK, 46, 4, dawn ? 0 : 62);
    slab(36, 24, 2, 10, STEEL, 90, 90);
    slab(50, 18, 1, 16, STEEL, 90, 90);
    SHAPE(DUSK, 60, 256, 28, 279, 16, 302, 28);
    oval(214, 44, 16, 9, ROSE, 70);
    /* Boards for the names. */
    slab(39, 42, 12, 76, VOID, 0, 0);
    slab(106, 49, 12, 76, VOID, 0, 0);
    slab(209, 50, 12, 58, VOID, 0, 0);
    slab(273, 34, 12, 40, VOID, 0, 0);
    /* Roofs, close by. */
    SHAPE(VOID, 0, 0, 144, 0, 118, 30, 118, 30, 124, 84, 124, 84, 130, 140, 130,
          140, 127, 190, 127, 190, 126, 236, 126, 236, 120, 290, 120, 290, 114,
          320, 114, 320, 144);
    slab(8, 104, 1, 14, VOID, 0, 0);
    slab(4, 107, 9, 1, VOID, 0, 0);
    slab(254, 104, 18, 12, VOID, 0, 0);      /* a water tank */
    slab(256, 116, 2, 5, VOID, 0, 0);
    slab(268, 116, 2, 5, VOID, 0, 0);
    SHAPE(VOID, 0, 252, 104, 263, 98, 274, 104);
    slab(304, 96, 1, 18, VOID, 0, 0);
    slab(299, 100, 11, 1, VOID, 0, 0);
}

static void trim_city(int dawn)
{
    int i;
    static const int at[4][3] = {
        { 39, 42, 76 }, { 106, 49, 76 }, { 209, 50, 58 }, { 273, 34, 40 }
    };
    static const uint8_t edge[4] = { C_RED, C_GREEN, C_PURPLE, C_LBLUE };

    for (i = 0; i < 4; ++i) {
        gfx_rect(at[i][0], at[i][1], 1, at[i][2], edge[i]);
        gfx_rect(at[i][0] + 11, at[i][1], 1, at[i][2], edge[i]);
        gfx_rect(at[i][0], at[i][1], 12, 1, edge[i]);
    }
    down(41, 45, "KUROGANE", C_LRED);
    down(108, 52, "VANGUARD", C_LGREEN);
    down(211, 53, "AETHER", C_WHITE);
    down(275, 38, "OMNI", dawn ? C_DGREY : C_YELLOW);
    gfx_rect(39, 117, 12, 1, C_RED);
    gfx_rect(106, 124, 12, 1, C_GREEN);
    gfx_rect(209, 107, 12, 1, C_PURPLE);
    gfx_rect(273, 73, 12, 1, C_LBLUE);
}

static void move_city(uint32_t clock, int dawn)
{
    int i, x, y;

    if (dawn) {                              /* only birds */
        for (i = 0; i < 9; ++i) {
            int up = (int)(clock / 9 + (uint32_t)i * 5) % 4 < 2;

            x = (int)(clock / 3 + (uint32_t)(i * 9 + i % 3 * 31)) % 380 - 20;
            y = 24 + i * 5 % 17 + cloud(x, i, 40, 9) / 20;
            if (x > 2 && x < CUT_W - 3) {
                gfx_px(x, y, C_BLACK);
                gfx_px(x - 1, y - up, C_BLACK);
                gfx_px(x + 1, y - up, C_BLACK);
                gfx_px(x - 2, y - up * 2 + 1, C_BLACK);
                gfx_px(x + 2, y - up * 2 + 1, C_BLACK);
            }
        }
        smoke(70, 124, 60, 9, 24, clock, C_LGREY, C_MGREY);
        return;
    }

    for (i = 0; i < 2; ++i) {                /* searchlights */
        int swing = (int)(clock / 2 + (uint32_t)i * 190) % 360;
        int lean = swing < 180 ? swing - 90 : 270 - swing;

        for (y = 0; y < 118; ++y) {
            int mid = (i ? 244 : 78) + (118 - y) * lean / 110;
            int half = 2 + (118 - y) / 11;

            for (x = mid - half; x <= mid + half; ++x) {
                if (x >= 0 && x < CUT_W && stuff[y][x] == SKY &&
                    DOT(x, y) < 4) {
                    gfx_px(x, y, C_LBLUE);
                }
            }
        }
    }
    for (i = 0; i < 7; ++i) {                /* traffic */
        int far = i & 1, on = (int)(clock * (uint32_t)(2 + i % 3) / 4) + i * 71;

        x = i % 2 ? CUT_W + 10 - on % (CUT_W + 20) : on % (CUT_W + 20) - 10;
        y = 78 + i * 13 % 40;
        if (x < 0 || x >= CUT_W || stuff[y][x] == STEEL ||
            stuff[y][x] == VOID) {
            continue;
        }
        gfx_px(x, y, far ? C_LRED : C_WHITE);
        gfx_px(x + (far ? 1 : -1), y, far ? C_RED : C_YELLOW);
        gfx_px(x + (far ? 2 : -2), y, far ? C_RED : C_ORANGE);
    }
    gfx_rect(161, 0, 2, 3, clock / 38 % 2 ? C_RED : C_LRED);
    if (clock / 9 % 31 == 4) {               /* one tube is going */
        gfx_rect(210, 88, 10, 10, C_BLACK);
    }
    rain(clock, 64, CUT_H, C_LBLUE, C_DGREY);
}

/* --- the car, and what is in it ------------------------------------------- */

#define ROAD 104

static void bricks(int x0, int y0, int w, int h, int m)
{
    int x, y;

    for (y = y0; y < y0 + h; y += 6) {
        for (x = x0; x < x0 + w; ++x) {
            crease(x, y, x, y, -46);
        }
        for (x = x0 + (y / 6 & 1) * 7; x < x0 + w; x += 14) {
            crease(x, y, x, y + 5, -46);
            if (hash(x, y) < 50) {
                light(x + 7, y + 3, 7, 3, 36, m);
            }
        }
    }
}

static void paint_van(void)
{
    blank(WALL, 44, 76);
    bricks(0, 0, CUT_W, ROAD, WALL);
    /* A lamp on the left, and a tube sign on the right. */
    light(52, 24, 120, 110, 110, WALL);
    light(262, 46, 70, 64, -40, WALL);
    slab(196, 20, 42, 52, STEEL, 60, 40);    /* a shutter */
    for (int i = 22; i < 72; i += 4) {
        slab(197, i, 40, 1, STEEL, 20, 20);
    }
    light(196, 30, 40, 50, 50, STEEL);
    slab(264, 8, 14, 60, VOID, 0, 0);
    slab(0, ROAD, CUT_W, CUT_H - ROAD, DUSK, 26, 44);
    slab(0, ROAD - 3, CUT_W, 3, STEEL, 120, 40);
    light(70, ROAD - 2, 110, 6, 60, STEEL);
    light(60, ROAD + 10, 110, 26, 60, DUSK);
    weather(0, ROAD, CUT_W, CUT_H - ROAD, DUSK, 50, 50, 7);
    slab(44, 12, 18, 3, STEEL, 150, 150);    /* the lamp's head */
    slab(38, 10, 3, 94, STEEL, 70, 40);
    slab(38, 10, 20, 2, STEEL, 120, 120);
    slab(46, 15, 14, 2, GOLD, 300, 300);
}

static void trim_van(void)
{
    int x, y;

    for (y = 17; y < ROAD + 8; ++y) {        /* the light it gives */
        for (x = 53 - 5 - y * 2 / 3; x < 53 + 5 + y * 2 / 3; ++x) {
            if (x >= 0 && DOT(x, y) < 3 - y / 50) {
                gfx_px(x, y, C_YELLOW);
            }
        }
    }
    down(267, 12, "HOTEL", C_LRED);
    gfx_rect(264, 8, 14, 1, C_PURPLE);
    gfx_rect(264, 60, 14, 1, C_PURPLE);
    gfx_rect(264, 8, 1, 52, C_PURPLE);
    gfx_rect(277, 8, 1, 53, C_PURPLE);
    gfx_rect(52, 114, 226, 5, C_BLACK);      /* under the car */
    garage_car(54, 22, 1, 2);
    /* A light on in the back, where the deck is. */
    gfx_rect(113, 63, 14, 2, C_LGREEN);
    gfx_rect(109, 67, 18, 1, C_GREEN);
}

static void move_van(uint32_t clock)
{
    int i;

    mirror(118, 6, clock);
    for (i = 0; i < 16; ++i) {               /* rain off the roof */
        int x = 124 + i * 31 % 66, t = (int)(clock + (uint32_t)i * 13) % 26;

        if (t < 5) {
            gfx_px(x - t, 53 - t, C_LBLUE);
            gfx_px(x + t, 53 - t, C_CYAN);
        }
    }
    if (clock / 6 % 37 == 9) {
        gfx_rect(266, 12, 9, 8, C_BLACK);
        gfx_text(267, 12, "H", C_DGREY);
    }
    rain(clock, 72, CUT_H - 6, C_LBLUE, C_MGREY);
}

static void screen(int x, int y, int w, int h)
{
    slab(x - 4, y - 4, w + 8, h + 10, STEEL, 100, 50);
    slab(x - 4, y - 4, w + 8, 1, STEEL, 170, 170);
    slab(x, y, w, h, LEAF, 50, 66);
    light(x + w / 2, y + h / 2, w * 2 / 3, h * 2 / 3, 40, LEAF);
}

static void paint_deck(void)
{
    int i;

    blank(STEEL, 30, 16);
    for (i = -20; i < CUT_W; i += 46) {      /* the ribs of the roof */
        line(i + 24, 0, i * 3 / 4 + 40, 24, STEEL, 80);
        line(i + 25, 0, i * 3 / 4 + 41, 24, STEEL, 60);
    }
    slab(0, 24, CUT_W, 2, STEEL, 90, 60);
    for (i = 0; i < 9; ++i) {                /* wires, tied up with more */
        line(0, 30 + i * 3, 60 + i * 4, 26, i & 1 ? HIDE : DUSK, 90);
        line(320, 32 + i * 4, 262 - i * 5, 26, i & 1 ? LEAF : HIDE, 90);
    }
    screen(108, 32, 104, 62);
    screen(28, 50, 58, 42);
    screen(234, 50, 58, 42);
    light(160, 62, 130, 80, 50, STEEL);
    light(57, 70, 60, 50, 40, STEEL);
    light(263, 70, 60, 50, 40, STEEL);
    /* The shelf, and the deck on it. */
    slab(0, 104, CUT_W, 6, STEEL, 130, 70);
    slab(0, 110, CUT_W, 34, STEEL, 24, 8);
    slab(66, 98, 188, 9, STEEL, 120, 60);
    for (i = 70; i < 250; i += 6) {
        slab(i, 100, 4, 2, STEEL, 190, 190);
        slab(i + 1, 103, 4, 2, STEEL, 150, 150);
    }
    slab(298, 92, 14, 12, HIDE, 120, 70);    /* a tin to catch the drips */
    slab(298, 92, 14, 1, STEEL, 220, 220);
    /* You, from behind: all there is to see is the edge of you. */
    SHAPE(NEON, 14, 84, 144, 92, 124, 116, 114, 142, 108, 178, 108, 204, 114,
          228, 124, 236, 144);
    oval(160, 82, 23, 27, NEON, 14);
    slab(148, 100, 24, 12, NEON, 14, 14);
    for (i = 0; i < 2; ++i) {                /* headphones */
        oval(i ? 184 : 136, 86, 6, 11, STEEL, 40);
        slab(i ? 189 : 130, 80, 1, 13, NEON, 190, 150);
    }
}

static void trim_deck(void)
{
    int x, y;

    /* Light round the edge of the figure. */
    for (y = 50; y < CUT_H; ++y) {
        for (x = 70; x < 250; ++x) {
            if (stuff[y][x] == NEON && tone[y][x] == 14 &&
                (stuff[y][x - 1] != NEON || stuff[y][x + 1] != NEON ||
                 stuff[y - 1][x] != NEON)) {
                gfx_px(x, y, y < 110 ? C_LGREEN : C_GREEN);
            }
        }
    }
    for (x = 138; x <= 182; ++x) {           /* the band over the head */
        int d = x - 160;

        y = 82 - root(30 * 30 - d * d * 30 * 30 / (26 * 26));
        gfx_rect(x, y + 1, 1, 3, C_DGREY);
        gfx_px(x, y, C_LGREY);
    }
}

static void move_deck(uint32_t clock)
{
    int i, t;

    for (i = 0; i < 9; ++i) {                /* listings */
        int row = i + (int)(clock / 14);
        int w = 10 + (int)hash(row, 3) / 4;

        if (i * 6 + 36 < 92) {
            gfx_rect(113, 36 + i * 6, 8, 2, C_GREEN);
            gfx_rect(124, 36 + i * 6, w, 2, row % 5 ? C_GREEN : C_LGREEN);
        }
    }
    for (i = 0; i < 54; ++i) {               /* a trace */
        int a = 86 - cloud(i + (int)clock / 2, 4, 9, 10) / 8;
        int b = 86 - cloud(i + 1 + (int)clock / 2, 4, 9, 10) / 8;

        t = a < b ? a : b;
        gfx_rect(30 + i, t, 1, (a < b ? b - a : a - b) + 1, C_LGREEN);
        gfx_px(30 + i, t + (a < b ? b - a : a - b) + 1, C_GREEN);
    }
    for (i = 0; i < 9; ++i) {
        t = 4 + cloud(i * 40, (int)clock, 20, 30) / 9;
        gfx_rect(238 + i * 6, 88 - t, 4, t, i % 4 == 1 ? C_YELLOW : C_GREEN);
    }
    for (i = 0; i < 6; ++i) {
        gfx_rect(72 + i * 5, 95, 2, 2, hash(i, (int)clock / 17) > 120 ? C_LRED
                                                                      : C_RED);
    }
    /* The wire from your neck. */
    for (i = 0; i <= 84; ++i) {
        int y = 104 + i * (84 - i) * 20 / (42 * 42);

        gfx_rect(170 + i, y, 1, 2, (i + 20000 - (int)(clock / 2 % 14)) % 14 < 3
                                       ? C_WHITE : C_CYAN);
    }
    /* The roof leaks. */
    t = (int)(clock % 100);
    if (t < 30) {
        gfx_rect(304, 26, 2, 1 + t / 12, C_LBLUE);
    } else if (t < 60) {
        gfx_rect(304, 27 + (t - 30) * (t - 30) / 14, 2, 3, C_CYAN);
    } else if (t < 68) {
        gfx_px(301 - (t - 60) / 2, 90 - (t - 60) / 2, C_CYAN);
        gfx_px(309 + (t - 60) / 2, 90 - (t - 60) / 2, C_CYAN);
    }
}

/* --- down the wire -------------------------------------------------------- */

#define HORIZON 74

static void paint_ghost(void)
{
    int i, x;

    blank(DUSK, 4, 30);
    for (i = 0; i < 90; ++i) {
        dab((int)hash(i, 1) * CUT_W / 256 + i % 3, (int)hash(i, 2) * 70 / 256,
            DUSK, 130 + (int)hash(i, 3) / 2);
    }
    light(160, HORIZON, 200, 46, 110, DUSK);
    for (i = 0; i < 17; ++i) {               /* whoever else is on the net */
        int w = 10 + (int)hash(i, 8) / 20, h = 14 + (int)hash(i, 9) / 5;

        x = i * 20 - 6;
        if (x > 118 && x < 190) {
            h /= 3;
        }
        slab(x, HORIZON - h, w, h, i % 3 ? NEON : ROSE, 20, 90);
        slab(x, HORIZON - h, w, 1, i % 3 ? NEON : ROSE, 210, 210);
        slab(x, HORIZON - h, 1, h, i % 3 ? NEON : ROSE, 170, 90);
        slab(x + w - 1, HORIZON - h, 1, h, i % 3 ? NEON : ROSE, 170, 90);
    }
    slab(0, HORIZON, CUT_W, CUT_H - HORIZON, VOID, 0, 0);
}

/* A figure made of light, its feet at y. */
static int in_ghost(int x, int y)
{
    int i;
    static const int16_t part[9][6] = {      /* from, to, and how thick */
        { 0, -84, 0, -80, 8, 7 }, { 0, -66, 0, -42, 11, 8 },
        { -13, -67, 13, -67, 5, 5 }, { -15, -66, -20, -46, 4, 3 },
        { -20, -46, -18, -28, 3, 3 }, { 15, -66, 22, -48, 4, 3 },
        { 22, -48, 30, -36, 3, 3 }, { -4, -42, -8, 0, 6, 3 },
        { 4, -42, 9, 0, 6, 3 }
    };

    for (i = 0; i < 9; ++i) {
        int dx = part[i][2] - part[i][0], dy = part[i][3] - part[i][1];
        int k = ((x - part[i][0]) * dx + (y - part[i][1]) * dy) * 64 /
                (dx * dx + dy * dy), ex, ey, r;

        k = k < 0 ? 0 : k > 64 ? 64 : k;
        ex = (x - part[i][0]) * 64 - dx * k;
        ey = (y - part[i][1]) * 64 - dy * k;
        r = part[i][4] * 64 + (part[i][5] - part[i][4]) * k;
        if (ex * ex + ey * ey <= r * r) {
            return 1;
        }
    }
    return 0;
}

static void move_ghost(const char *handle, uint32_t clock)
{
    static uint8_t body[96][72];
    static int made;
    uint8_t eyes, skin;
    int i, x, y, bob = (int)(clock / 24 % 4), feet = 120;

    portrait_runner(handle, &eyes, &skin);
    if (!made) {
        made = 1;
        for (y = 0; y < 96; ++y) {
            for (x = 0; x < 72; ++x) {
                body[y][x] = (uint8_t)in_ghost(x - 36, y - 94);
            }
        }
    }
    bob = bob == 3 ? 1 : bob;
    /* The floor, coming at you. */
    for (i = -16; i <= 16; ++i) {
        for (y = HORIZON; y < CUT_H; ++y) {
            x = 160 + i * (8 + (y - HORIZON) * 3 / 4);
            gfx_px(x, y, y < HORIZON + 14 ? C_BLUE : i & 1 ? C_PURPLE : C_LBLUE);
        }
    }
    for (i = 0; i < 9; ++i) {
        int z = i * 64 + 64 - (int)(clock % 64);

        y = HORIZON + 70 * 64 / (z + 1);
        if (y < CUT_H) {
            gfx_rect(0, y, CUT_W, 1, y < HORIZON + 12 ? C_BLUE : C_LBLUE);
        }
    }
    gfx_rect(0, HORIZON, CUT_W, 1, C_CYAN);
    for (i = 0; i < 24; ++i) {               /* traffic */
        x = i * 41 % CUT_W;
        y = (int)(clock + (uint32_t)i * 23) % HORIZON;
        gfx_rect(x, HORIZON - y, 1, 3, i % 4 ? C_LBLUE : C_WHITE);
    }
    /* The wire back to your body. */
    for (y = feet - 60; y < CUT_H; ++y) {
        x = 160 + (y - feet + 60) * (y - feet + 60) / 60 +
            (cloud(5, y * 3 + (int)clock, 9, 22) - 128) / 30;
        gfx_rect(x, y, 2, 1, (y + 400 - (int)clock) % 16 < 4 ? C_WHITE
                                                              : C_CYAN);
    }
    feet -= bob;
    for (y = 1; y < 95; ++y) {
        int slip = hash(y / 5, (int)clock / 9) < 9 ? 3 : 0;  /* bad line */

        for (x = 1; x < 71; ++x) {
            int at = 124 + x + slip, rim;

            if (!body[y][x]) {
                continue;
            }
            rim = !body[y - 1][x] || !body[y][x - 1] || !body[y][x + 1];
            if (rim) {
                gfx_px(at, feet - 94 + y, C_WHITE);
            } else if ((y + clock / 3) % 4) {
                gfx_px(at, feet - 94 + y,
                       colour(NEON, 80 + x * 2 - y / 2 + 30, at, y));
            }
        }
    }
    gfx_rect(156, feet - 87, 9, 8, C_BLACK);     /* under the hood */
    gfx_rect(155, feet - 85, 11, 5, C_BLACK);
    gfx_rect(156, feet - 84, 3, 2, eyes);
    gfx_rect(162, feet - 84, 3, 2, eyes);
}

/* --- the Dead Drop, from the street --------------------------------------- */

static void paint_bar(void)
{
    int i;

    blank(WALL, 46, 60);
    bricks(0, 0, CUT_W, 112, WALL);
    light(0, 30, 60, 120, -50, WALL);
    light(320, 30, 50, 120, -50, WALL);
    light(146, 24, 170, 44, 90, WALL);
    slab(28, 6, 236, 30, VOID, 0, 0);
    /* The window, and who is in it. */
    slab(26, 46, 170, 54, STEEL, 100, 60);
    slab(30, 50, 162, 46, GOLD, 120, 176);
    light(70, 54, 50, 40, 70, GOLD);
    light(150, 54, 50, 40, 70, GOLD);
    for (i = 0; i < 9; ++i) {                /* bottles on the back shelf */
        slab(38 + i * 17, 56, 4, 9, i % 3 ? WOOD : LEAF, 130, 90);
        slab(39 + i * 17, 53, 2, 3, WOOD, 100, 100);
    }
    slab(30, 65, 162, 1, WOOD, 60, 60);
    /* A big one with no neck. */
    SHAPE(VOID, 0, 38, 96, 40, 82, 50, 76, 72, 76, 82, 82, 84, 96);
    oval(61, 71, 7, 8, VOID, 0);
    /* One with a crest, drinking. */
    SHAPE(VOID, 0, 92, 96, 94, 84, 102, 80, 114, 80, 120, 86, 122, 96);
    oval(108, 73, 5, 7, VOID, 0);
    SHAPE(VOID, 0, 104, 68, 103, 60, 106, 62, 108, 57, 110, 62, 113, 60, 112, 68);
    limb(118, 86, 3, 124, 78, 2, VOID, 0, 0);
    limb(124, 78, 2, 117, 73, 2, VOID, 0, 0);
    slab(114, 69, 4, 6, VOID, 0, 0);
    /* One with a rifle on their back. */
    SHAPE(VOID, 0, 132, 96, 134, 82, 142, 78, 154, 78, 161, 83, 163, 96);
    oval(148, 70, 6, 7, VOID, 0);
    slab(141, 70, 4, 8, VOID, 0, 0);
    slab(151, 70, 4, 8, VOID, 0, 0);
    line(138, 92, 162, 58, VOID, 0);
    line(139, 93, 163, 59, VOID, 0);
    line(140, 93, 164, 60, VOID, 0);
    /* And the barkeep. */
    SHAPE(VOID, 0, 170, 96, 171, 82, 178, 78, 184, 78, 190, 83, 191, 96);
    oval(181, 71, 5, 6, VOID, 0);
    slab(110, 50, 2, 46, STEEL, 70, 50);
    slab(26, 100, 170, 4, STEEL, 150, 80);
    /* The door. */
    slab(214, 44, 48, 70, STEEL, 90, 50);
    slab(218, 48, 40, 66, HIDE, 100, 60);
    oval(238, 66, 10, 10, STEEL, 140);
    oval(238, 66, 8, 8, GOLD, 200);
    slab(222, 86, 32, 20, HIDE, 60, 40);
    slab(252, 82, 2, 8, GOLD, 230, 160);
    /* Crates and a bin, in the dark at the end. */
    slab(282, 78, 34, 34, WOOD, 70, 40);
    slab(282, 94, 34, 1, WOOD, 10, 10);
    slab(298, 78, 1, 34, WOOD, 10, 10);
    /* The pavement. */
    slab(0, 112, CUT_W, 2, STEEL, 130, 130);
    slab(0, 114, CUT_W, 30, DUSK, 24, 40);
    light(111, 118, 100, 18, 70, DUSK);
    weather(0, 114, CUT_W, 30, DUSK, 50, 40, 6);
}

static void trim_bar(void)
{
    static const uint8_t dark[1] = { C_RED }, lit[2] = { C_LRED, C_LRED };

    gfx_rect(28, 6, 236, 1, C_PURPLE);
    gfx_rect(28, 35, 236, 1, C_PURPLE);
    gfx_rect(28, 6, 1, 30, C_PURPLE);
    gfx_rect(263, 6, 1, 30, C_PURPLE);
    gfx_text_big(43, 14, "THE DEAD DROP", 2, dark, 1);
    gfx_text_big(42, 13, "THE DEAD DROP", 2, lit, 2);
}

static void move_bar(uint32_t clock)
{
    static const uint8_t off[1] = { C_DGREY };

    if (clock / 7 % 29 == 17 || clock / 5 % 53 == 20) {
        gfx_rect(234, 13, 18, 18, C_BLACK);
        gfx_text_big(234, 13, "P", 2, off, 1);
    }
    smoke(300, 112, 44, 16, 0, clock, C_MGREY, C_DGREY);
    mirror(116, 6, clock);
    rain(clock, 64, CUT_H - 4, C_LBLUE, C_MGREY);
}

/* --- close to ------------------------------------------------------------- */

static void table_top(int t)
{
    int i;

    blank(WOOD, t, t + 30);
    for (i = 6; i < CUT_H; i += 9) {
        int k = (int)hash(i, 4) % 30;

        crease(0, i + k / 9, CUT_W, i, -34);
        crease(0, i + k / 9 + 1, CUT_W, i + 1, 14);
    }
    weather(0, 0, CUT_W, CUT_H, WOOD, 34, 90, 5);
}

static void paint_hand(void)
{
    int i;

    table_top(70);
    light(196, 50, 190, 110, 76, WOOD);
    light(10, 140, 150, 90, -70, WOOD);
    /* What it throws on the table. */
    limb(146, 112, 38, 118, 150, 30, VOID, 0, 0);
    limb(140, 92, 11, 130, 34, 8, VOID, 0, 0);
    limb(168, 92, 11, 166, 30, 8, VOID, 0, 0);
    for (i = 0; i < CUT_W; ++i) {
        int y;

        for (y = 0; y < CUT_H; ++y) {
            if (stuff[y][i] == VOID) {
                dab(i, y, WOOD, 26);
            }
        }
    }
    /* The sleeve. */
    SHAPE(COAT, 110, 96, 144, 104, 124, 182, 124, 192, 144);
    for (i = 0; i < 6; ++i) {
        crease(106 + i * 14, 124, 102 + i * 15, 144, -50);
    }
    slab(104, 123, 79, 2, COAT, 220, 200);
    /* The back of it: thumb on the right, as it is his left. */
    limb(176, 108, 13, 206, 78, 8, SKIN, 176, 44);
    limb(206, 78, 8, 220, 58, 6, SKIN, 184, 40);
    limb(150, 98, 29, 144, 126, 25, SKIN, 168, 40);
    limb(168, 92, 15, 166, 112, 18, SKIN, 176, 24);
    limb(166, 86, 10, 172, 56, 8, SKIN, 186, 44);
    limb(172, 56, 8, 174, 24, 6, SKIN, 192, 44);
    limb(146, 82, 10, 144, 48, 8, SKIN, 178, 44);
    limb(144, 48, 8, 142, 14, 6, SKIN, 184, 44);
    /* And what the clamp left of the other two. */
    limb(131, 94, 10, 128, 82, 10, SKIN, 160, 40);
    limb(119, 106, 10, 115, 100, 9, SKIN, 146, 40);
    light(128, 76, 9, 5, 60, SKIN);
    light(112, 95, 8, 5, 50, SKIN);
    crease(122, 78, 133, 76, -110);
    crease(125, 74, 126, 80, -80);
    crease(130, 74, 131, 80, -80);
    crease(108, 99, 117, 93, -110);
    crease(110, 94, 113, 100, -80);
    /* Knuckles, nails, cords. */
    for (i = 0; i < 3; ++i) {
        crease(166, 54 + i * 3, 177, 53 + i * 3, -44);
        crease(138, 46 + i * 3, 149, 46 + i * 3, -44);
        crease(200, 78 + i * 3, 208, 84 + i * 2, -40);
    }
    light(166, 84, 9, 7, 34, SKIN);
    light(146, 80, 9, 7, 30, SKIN);
    light(129, 90, 8, 6, 24, SKIN);
    light(154, 98, 4, 16, -36, SKIN);
    light(138, 100, 4, 14, -34, SKIN);
    oval(174, 22, 3, 5, PAPER, 210);
    oval(142, 12, 3, 5, PAPER, 200);
    oval(221, 55, 4, 4, PAPER, 210);
    light(128, 124, 40, 30, -50, SKIN);
    /* The cigarette between the two he has. */
    limb(157, 66, 3, 158, 20, 3, PAPER, 220, 50);
    slab(154, 57, 8, 12, WOOD, 150, 100);
    /* The glass it was going to. */
    oval(262, 74, 35, 31, WOOD, 20);
    oval(258, 70, 32, 29, STEEL, 120);
    oval(258, 70, 29, 26, GOLD, 100);
    light(270, 60, 26, 20, 90, GOLD);
    light(246, 84, 18, 12, 50, GOLD);
    light(276, 54, 12, 10, 120, STEEL);
}

static void move_hand(uint32_t clock)
{
    gfx_rect(156, 17, 5, 4, clock / 40 % 3 ? C_LRED : C_YELLOW);
    gfx_rect(157, 16, 3, 1, C_LGREY);
    smoke(158, 16, 16, 7, 6, clock, C_LGREY, C_MGREY);
}

static void paint_tape(void)
{
    int i, j;

    table_top(60);
    light(200, 50, 190, 120, 84, WOOD);
    light(0, 140, 130, 90, -60, WOOD);
    slab(70, 22, 190, 112, WOOD, 10, 10);    /* its shadow */
    slab(62, 14, 192, 112, STEEL, 84, 50);
    light(220, 30, 90, 60, 60, STEEL);
    slab(62, 14, 192, 2, STEEL, 180, 180);
    slab(252, 14, 2, 112, STEEL, 150, 90);
    /* The label. */
    slab(72, 24, 172, 68, PAPER, 200, 170);
    weather(72, 24, 172, 68, PAPER, 60, 30, 12);
    light(90, 88, 50, 22, -80, PAPER);       /* the tide got at it */
    slab(72, 60, 172, 4, HIDE, 140, 140);
    slab(72, 66, 172, 2, HIDE, 120, 120);
    for (i = 0; i < 2; ++i) {
        slab(82, 46 + i * 9, 152, 1, PAPER, 120, 120);
    }
    /* The window, the tape and the hubs. */
    slab(110, 62, 96, 32, STEEL, 110, 110);
    slab(112, 64, 92, 28, VOID, 0, 0);
    oval(130, 78, 21, 13, WOOD, 80);
    oval(190, 78, 13, 13, WOOD, 80);
    for (i = 0; i < 2; ++i) {
        oval(i ? 186 : 130, 78, 9, 9, PAPER, 230);
        oval(i ? 186 : 130, 78, 6, 6, VOID, 0);
    }
    slab(140, 66, 36, 1, NEON, 190, 190);
    /* The foot of it, with its holes, and the screws. */
    SHAPE(STEEL, 110, 92, 126, 100, 104, 216, 104, 224, 126);
    for (i = 0; i < 4; ++i) {
        oval(118 + i * 27, 116, i % 3 ? 3 : 4, i % 3 ? 3 : 4, VOID, 0);
    }
    for (i = 0; i < 4; ++i) {
        int x = i & 1 ? 247 : 68, y = i & 2 ? 120 : 20;

        oval(x, y, 3, 3, STEEL, 190);
        line(x - 2, y - 1, x + 2, y + 1, STEEL, 20);
    }
    /* A crack, and teeth marks. */
    line(206, 62, 222, 40, VOID, 0);
    line(222, 40, 218, 30, VOID, 0);
    line(222, 40, 234, 26, VOID, 0);
    for (i = 0; i < 5; ++i) {
        oval(66 + i, 46 + i * 9, 3, 2, VOID, 0);
    }
    for (i = 0; i < 26; ++i) {               /* still wet */
        int x = 20 + (int)hash(i, 1) * 280 / 256;
        int y = 8 + (int)hash(i, 2) * 128 / 256, r = 1 + (int)hash(i, 3) % 3;

        oval(x, y, r + 1, r, NEON, 100);
        dab(x + r / 2, y - r / 2, NEON, 256);
    }
    for (j = 0; j < 3; ++j) {
        light(60 + j * 90, 134, 50, 6, 40, WOOD);
    }
}

static void trim_tape(void)
{
    static const uint8_t pen[1] = { C_BLUE };

    gfx_text_big(84, 29, "PIER 9", 2, pen, 1);
    gfx_text(190, 33, "SIDE B", C_RED);
}

static void move_tape(uint32_t clock)
{
    int x = (int)(clock * 2 % 700) - 40, y;

    for (y = 14; y < 126; ++y) {             /* somebody's headlights */
        int at = x + y / 2, k;

        for (k = 0; k < 14; ++k) {
            if (at + k >= 62 && at + k < 254 && DOT(at + k, y) < 5) {
                gfx_px(at + k, y, C_LGREY);
            }
        }
    }
}

/* --- where he comes from -------------------------------------------------- */

static void paint_stacks(void)
{
    int i, x;

    blank(FIRE, 10, 170);
    weather(0, 0, CUT_W, 112, FIRE, 80, 70, 16);
    light(210, 104, 170, 60, 70, FIRE);
    light(40, 20, 120, 60, -60, FIRE);
    for (i = 0; i < 4; ++i) {                /* the stacks */
        static const int16_t at[4][3] = {
            { 70, 30, 9 }, { 128, 14, 12 }, { 200, 24, 11 }, { 262, 36, 8 }
        };
        int cx = at[i][0], top = at[i][1], w = at[i][2], y;

        for (y = top; y < 112; ++y) {
            int half = w + (y - top) / 14;

            for (x = -half; x <= half; ++x) {
                dab(cx + x, y, STEEL, 20 + (x + half) * 44 / half);
            }
        }
        for (y = top + 2; y < top + 22; y += 10) {
            slab(cx - w, y, w * 2 + 1, 4, HIDE, 90, 90);
        }
        slab(cx - w - 1, top, w * 2 + 3, 2, STEEL, 120, 120);
    }
    /* Sheds and tanks, then the tin roofs under them. */
    SHAPE(STEEL, 16, 0, 112, 0, 92, 24, 84, 48, 92, 48, 86, 96, 86, 96, 96, 150,
          96, 150, 82, 176, 74, 190, 82, 190, 92, 240, 92, 240, 84, 290, 84, 290,
          94, 320, 90, 320, 112);
    for (i = 0; i < 14; ++i) {
        int w = 26 + (int)hash(i, 2) / 16, h = 18 + (int)hash(i, 3) / 16;
        int y = 144 - h - (i & 1) * 8;
        int16_t roof[8];

        x = i * 25 - 12;
        slab(x, y, w, 144 - y, WALL, 30, 10);
        roof[0] = (int16_t)(x - 3);
        roof[1] = (int16_t)y;
        roof[2] = (int16_t)(x + w / 3);
        roof[3] = (int16_t)(y - 7);
        roof[4] = (int16_t)(x + w + 3);
        roof[5] = (int16_t)(y - 2);
        roof[6] = (int16_t)(x + w + 3);
        roof[7] = (int16_t)(y + 1);
        shape(WALL, 76, roof, 4);
        if (i % 3 == 1) {
            slab(x + 8, y + 7, 5, 5, GOLD, 180, 180);
        }
    }
    /* Hers: near, with the lamp on. */
    SHAPE(WALL, 66, 196, 92, 252, 78, 316, 92, 316, 97, 196, 97);
    for (i = 200; i < 314; i += 7) {
        crease(i, 94 - (i < 252 ? (i - 196) / 4 : (316 - i) / 5), i, 96, -40);
    }
    slab(202, 97, 108, 47, WALL, 40, 30);
    for (i = 212; i < 310; i += 11) {
        slab(i, 97, 1, 47, WALL, 10, 10);
    }
    slab(226, 104, 58, 36, WALL, 120, 90);
    slab(229, 107, 52, 30, GOLD, 170, 150);
    light(262, 110, 30, 26, 80, GOLD);
    slab(254, 107, 2, 30, WALL, 90, 90);
    slab(229, 121, 52, 1, WALL, 90, 90);
    /* His sister, with her back to the lamp and a mask in her hand. */
    SHAPE(VOID, 0, 231, 137, 232, 131, 237, 128, 247, 128, 251, 132, 252, 137);
    slab(240, 124, 4, 5, VOID, 0, 0);
    oval(243, 117, 5, 6, VOID, 0);
    SHAPE(VOID, 0, 237, 130, 235, 120, 236, 113, 240, 109, 246, 110, 248, 114,
          242, 116, 241, 130);
    limb(249, 133, 2, 255, 127, 2, VOID, 0, 0);
    limb(255, 127, 2, 251, 121, 1, VOID, 0, 0);
    slab(248, 118, 4, 5, VOID, 0, 0);
    light(206, 120, 20, 30, 40, WALL);
}

static void move_stacks(uint32_t clock)
{
    static const int16_t at[4][4] = {
        { 70, 30, 40, 26 }, { 128, 14, 30, 30 }, { 200, 24, 34, 30 },
        { 262, 36, 44, 24 }
    };
    int i;

    for (i = 0; i < 4; ++i) {
        smoke(at[i][0] + 2, at[i][1], at[i][2], at[i][3], 20,
              clock / 2 + (uint32_t)i * 300, C_MGREY, C_DGREY);
        gfx_rect(at[i][0] - 1, at[i][1] + 26, 2, 2,
                 (clock / 30 + (uint32_t)i) % 4 ? C_RED : C_LRED);
    }
    for (i = 0; i < 30; ++i) {               /* ash */
        int y = (int)(clock / 3 + (uint32_t)i * 29) % CUT_H;
        int x = (i * 53 + cloud(i * 9, y, 7, 20) / 12) % CUT_W;

        gfx_px(x, y, i & 1 ? C_LGREY : C_MGREY);
    }
}

static void crane(int x, int y, int flip, int m)
{
    int s = flip ? -1 : 1, i;

    limb(x, y, 2, x, y - 62, 2, m, 0, 0);
    limb(x + 14 * s, y, 2, x + 14 * s, y - 62, 2, m, 0, 0);
    for (i = 0; i < 5; ++i) {
        line(x, y - i * 12, x + 14 * s, y - 12 - i * 12, m, 0);
    }
    limb(x - 20 * s, y - 64, 2, x + 62 * s, y - 64, 2, m, 0, 0);
    line(x + 7 * s, y - 82, x + 60 * s, y - 65, m, 0);
    line(x + 7 * s, y - 82, x - 18 * s, y - 65, m, 0);
    line(x + 7 * s, y - 82, x + 7 * s, y - 62, m, 0);
    line(x + 46 * s, y - 62, x + 46 * s, y - 38, m, 0);
    slab(x + 46 * s - 9, y - 38, 18, 9, m, 0, 0);
}

static void paint_pier(int body)
{
    int i;

    blank(DUSK, 8, 96);
    weather(0, 0, CUT_W, 84, DUSK, 46, 70, 12);
    oval(250, 26, 11, 11, PAPER, 210);
    light(250, 26, 60, 40, 66, DUSK);
    light(246, 23, 7, 7, -30, PAPER);
    /* Over the water. */
    SHAPE(VOID, 0, 0, 84, 0, 72, 40, 72, 40, 66, 92, 66, 92, 74, 160, 74, 160,
          70, 226, 70, 226, 76, 320, 76, 320, 84);
    crane(44, 84, 0, VOID);
    crane(196, 84, 1, VOID);
    for (i = 0; i < 22; ++i) {
        slab(6 + i * 14, 77 - i % 3 * 2, 2, 1, i % 4 ? GOLD : HIDE, 200, 200);
    }
    slab(0, 84, CUT_W, 60, DUSK, 60, 24);
    for (i = 0; i < 90; ++i) {
        int y = 86 + (int)hash(i, 1) * 40 / 256;

        slab((int)hash(i, 2) * 5 / 4, y, 4 + (y - 84) / 3, 1, DUSK, 110, 110);
    }
    light(250, 100, 20, 30, 80, DUSK);
    /* The pier, and its number. */
    slab(232, 62, 88, 9, WALL, 80, 50);
    slab(232, 62, 88, 1, WALL, 150, 150);
    for (i = 0; i < 4; ++i) {
        slab(238 + i * 24, 71, 6, 50, WALL, 60, 24);
        slab(242 + i * 24, 71, 2, 50, WALL, 96, 50);
    }
    slab(262, 74, 30, 22, PAPER, 170, 130);
    /* The shingle. */
    SHAPE(WALL, 54, 0, 144, 0, 112, 60, 106, 130, 112, 200, 124, 320, 132, 320, 144);
    weather(0, 100, CUT_W, 44, WALL, 70, 9, 4);
    for (i = 0; i < 120; ++i) {
        int x = (int)hash(i, 7) * 5 / 4, y = 108 + (int)hash(i, 8) * 36 / 256;

        if (stuff[y][x] == WALL && y > 104) {
            oval(x, y, 2, 1, STEEL, 40 + (int)hash(i, 9) / 4);
        }
    }
    if (!body) {
        return;
    }
    light(104, 124, 84, 24, 120, ALL);       /* in the light of a torch */
    /* Him, face down. */
    limb(64, 126, 5, 92, 121, 7, VOID, 0, 0);
    limb(58, 131, 4, 88, 126, 6, VOID, 0, 0);
    limb(64, 126, 4, 92, 120, 6, COAT, 90, 40);
    limb(56, 131, 4, 90, 125, 6, COAT, 104, 40);
    limb(92, 122, 9, 124, 119, 10, HIDE, 120, 50);
    limb(122, 124, 4, 136, 132, 3, HIDE, 130, 40);
    limb(136, 132, 3, 146, 129, 2, SKIN, 170, 30);
    limb(124, 114, 4, 142, 110, 3, HIDE, 130, 40);
    limb(142, 110, 2, 149, 111, 2, SKIN, 170, 30);
    oval(138, 120, 7, 6, HAIR, 40);
    light(140, 117, 5, 4, 80, HAIR);
    limb(54, 130, 4, 50, 125, 3, STEEL, 60, 30);
    limb(62, 124, 4, 56, 120, 3, STEEL, 60, 30);
    /* The jack is still in his neck. */
    line(131, 117, 124, 108, NEON, 200);
    line(124, 108, 112, 108, NEON, 180);
}

static void trim_pier(void)
{
    static const uint8_t red[1] = { C_RED };

    gfx_text_big(269, 77, "9", 2, red, 1);
}

static void move_pier(uint32_t clock)
{
    int i, x, y;

    for (i = 0; i < 40; ++i) {               /* the water */
        y = 86 + i % 20;
        x = (i * 67 + (int)(clock / (uint32_t)(5 + i % 4))) % CUT_W;
        if (stuff[y][x] == DUSK) {
            gfx_rect(x, y, 3 + (y - 84) / 4, 1, i % 3 ? C_LBLUE : C_CYAN);
        }
    }
    i = (int)(clock / 24 % 8);               /* and where it gives up */
    i = i > 4 ? 8 - i : i;
    for (x = 0; x < 300; ++x) {
        y = x < 60 ? 110 - x / 10 : x < 130 ? 104 + (x - 60) / 12
          : x < 200 ? 110 + (x - 130) / 6 : 122 + (x - 200) / 15;
        y += i - 3 + (cloud(x, 3, 20, 5) - 128) / 60;
        gfx_px(x, y, x % 3 ? C_LGREY : C_WHITE);
    }
    gfx_rect(50, 1, 2, 2, clock / 40 % 2 ? C_RED : C_LRED);
    rain(clock, 40, CUT_H, C_LBLUE, C_DGREY);
}

static void paint_fire(void)
{
    int i;

    blank(FIRE, 0, 130);
    weather(0, 0, CUT_W, 100, FIRE, 70, 60, 18);
    light(170, 92, 190, 70, 90, FIRE);
    SHAPE(VOID, 0, 0, 104, 0, 86, 30, 86, 30, 78, 70, 78, 70, 90, 260, 90, 260, 80,
          300, 80, 300, 88, 320, 88, 320, 104);
    crane(66, 92, 0, VOID);
    crane(268, 92, 1, VOID);
    for (i = 0; i < 9; ++i) {                /* crates */
        slab(92 + i * 17, 90 - i * 5 % 3 * 6, 15, 20, VOID, 0, 0);
    }
    slab(0, 96, CUT_W, 8, VOID, 0, 0);
    slab(0, 104, CUT_W, 40, HIDE, 30, 4);
}

static void move_fire(uint32_t clock)
{
    int i, x, y;

    for (y = 0; y < 64; ++y) {               /* smoke, rolling off it */
        for (x = 60; x < 290; ++x) {
            i = cloud(x - (int)clock / 4, y + (int)clock / 3, 34, 22) +
                cloud(x, y + (int)clock / 2, 13, 11) / 2 - 150 - y;
            if (i > DOT(x, y) * 6) {
                gfx_px(x, y, i > 70 + DOT(x, y) * 6 ? C_DGREY : C_BLACK);
            }
        }
    }
    flames(84, 176, 94, 84, clock);
    flames(14, 62, 90, 40, clock + 500);
    for (y = 0; y < 104; ++y) {              /* behind the quay */
        for (x = 0; x < CUT_W; ++x) {
            if (stuff[y][x] == VOID) {
                gfx_fb[y][x] = C_BLACK;
            }
        }
    }
    for (i = 0; i < 46; ++i) {               /* sparks */
        y = 92 - (int)(clock * (uint32_t)(2 + i % 3) / 2 + (uint32_t)i * 37) %
            96;
        x = 84 + (i * 61 + cloud(i * 20, y * 2, 9, 30) / 5) % 190;
        gfx_px(x, y, i % 3 ? C_YELLOW : C_LRED);
    }
    mirror(104, 5, clock);
}

/* --- the man who owns the dock -------------------------------------------- */

static void paint_sato(void)
{
    int i, x;

    /* His window, a long way up. */
    blank(FIRE, 0, 90);
    weather(0, 0, CUT_W, CUT_H, FIRE, 46, 60, 16);
    light(52, 126, 100, 46, 190, FIRE);
    for (i = 0, x = 0; x < CUT_W; ++i) {
        int w = 10 + (int)hash(i, 3) / 20, h = 18 + (int)hash(i, 4) / 9;

        slab(x, 144 - h, w, h, VOID, 0, 0);
        if (i % 2) {
            slab(x + 3, 150 - h, 2, 2, GOLD, 170, 170);
        }
        x += w + 2;
    }
    for (i = 0; i < 4; ++i) {
        slab(i * 96 + 4, 0, 4, CUT_H, STEEL, 34, 20);
    }
    slab(0, 30, CUT_W, 3, STEEL, 34, 34);

    /* The suit. */
    SHAPE(STEEL, 46, 122, 144, 130, 122, 160, 108, 226, 108, 258, 122, 268, 144);
    light(132, 126, 26, 26, 70, STEEL);
    SHAPE(PAPER, 190, 178, 102, 210, 102, 214, 118, 196, 144, 176, 118);
    SHAPE(HIDE, 130, 191, 116, 201, 116, 205, 144, 188, 144);
    SHAPE(STEEL, 74, 178, 106, 168, 110, 178, 128, 192, 144, 194, 144);
    SHAPE(STEEL, 54, 211, 106, 222, 110, 214, 128, 198, 144, 196, 144);
    oval(164, 126, 3, 3, GOLD, 220);
    SHAPE(SKIN, 80, 178, 88, 212, 88, 213, 108, 196, 118, 177, 108);

    /* A long head, lit by the fire on one side and by nothing on the other. */
    oval(162, 62, 5, 10, SKIN, 110);
    SHAPE(SKIN, 138, 168, 20, 178, 10, 210, 10, 221, 20, 226, 38, 226, 60, 223, 78,
          216, 96, 205, 108, 187, 108, 176, 96, 168, 78, 165, 60, 165, 38);
    light(168, 64, 28, 64, 66, SKIN);
    light(224, 60, 34, 66, -96, SKIN);
    light(180, 54, 11, 9, -62, SKIN);
    light(174, 72, 8, 6, 44, SKIN);
    light(174, 86, 7, 16, -56, SKIN);
    light(194, 68, 4, 18, 50, SKIN);
    light(200, 70, 6, 15, -50, SKIN);
    light(195, 84, 11, 5, -70, SKIN);
    light(194, 100, 9, 5, 36, SKIN);
    crease(182, 80, 177, 92, -50);
    crease(180, 34, 212, 34, -36);
    crease(182, 39, 210, 39, -36);
    crease(194, 46, 194, 51, -56);
    line(182, 94, 196, 94, SKIN, 6);
    line(196, 94, 206, 95, SKIN, 6);
    /* Brow and eye. */
    SHAPE(HAIR, 170, 171, 48, 188, 50, 188, 46, 176, 43);
    SHAPE(PAPER, 200, 174, 56, 180, 53, 188, 56, 180, 59);
    oval(182, 56, 2, 2, VOID, 0);
    line(173, 55, 180, 52, SKIN, 10);
    line(180, 52, 189, 55, SKIN, 10);

    /* The half he had replaced. */
    SHAPE(STEEL, 84, 204, 40, 214, 32, 226, 36, 226, 60, 223, 78, 216, 96, 207, 106,
          204, 92, 210, 80, 204, 66);
    light(208, 62, 9, 40, 80, STEEL);
    light(224, 70, 12, 40, -60, STEEL);
    line(204, 40, 204, 66, VOID, 0);
    line(204, 66, 210, 80, VOID, 0);
    line(210, 80, 204, 92, VOID, 0);
    line(204, 92, 207, 106, VOID, 0);
    line(210, 80, 223, 78, STEEL, 10);
    line(206, 92, 218, 90, STEEL, 10);
    for (i = 0; i < 4; ++i) {
        line(210, 94 + i * 3, 216 - i, 93 + i * 3, STEEL, 20);
        dab(207, 44 + i * 6, STEEL, 250);
    }
    oval(214, 55, 7, 6, VOID, 0);
    oval(214, 55, 6, 5, STEEL, 60);

    /* Silver, and every hair told where to lie. */
    SHAPE(HAIR, 150, 163, 52, 161, 30, 167, 14, 180, 5, 206, 4, 221, 11, 229, 28,
          229, 50, 225, 40, 221, 26, 210, 20, 186, 19, 174, 26, 168, 38);
    light(176, 14, 24, 14, 90, HAIR);
    light(226, 30, 14, 30, -110, HAIR);
    for (i = 0; i < 15; ++i) {
        crease(168 + i * 3, 20 - i % 2, 178 + i * 3, 6, i & 1 ? 40 : -50);
    }
}

static void move_sato(uint32_t clock)
{
    int lit = (int)(clock / 30 % 4), x, y;

    flames(22, 62, 126, 36, clock);
    for (y = 80; y < 128; ++y) {             /* other roofs are in the way */
        for (x = 20; x < 90; ++x) {
            if (stuff[y][x] != FIRE) {
                gfx_fb[y][x] = still[y][x];
            }
        }
    }
    gfx_rect(212, 53, 5, 5, C_RED);
    gfx_rect(213, 54, 3, 3, lit ? C_LRED : C_WHITE);
    if (clock % 330 < 6) {
        gfx_rect(173, 52, 16, 6, C_ORANGE);
        gfx_rect(173, 57, 16, 1, C_BLACK);
    }
}

/* --- Mama Zera ------------------------------------------------------------- */

/* Her head and shoulders, on the same terms as Vex's. */
static void zera(int cx, int cy, int size, int looks_down)
{
    int i, lid = looks_down ? 4 : 0;

    vx = cx;
    vy = cy;
    vs = size;
    /* A white coat, scrubs under it. */
    VSHAPE(LINEN, 176, 196, 100, 150, 112, 112, 126, 98, 150, 92, 190, 262, 190,
           254, 148, 240, 124, 202, 110);
    vlight(232, 130, 34, 36, 70, LINEN);
    vlight(112, 150, 30, 46, -84, LINEN);
    VSHAPE(STEEL, 70, 154, 112, 198, 112, 192, 190, 160, 190);
    VSHAPE(DEEP, 84, 158, 94, 195, 94, 198, 118, 177, 136, 155, 118);
    vlight(176, 104, 26, 14, -60, DEEP);
    VSHAPE(LINEN, 214, 197, 106, 212, 102, 218, 116, 198, 156, 186, 190, 180,
           190, 184, 150);
    VSHAPE(LINEN, 140, 156, 106, 140, 104, 132, 118, 152, 156, 164, 190, 172,
           190, 168, 150);
    vline(197, 106, 184, 150, LINEN, 30);
    vline(156, 106, 168, 150, LINEN, 30);
    vline(212, 102, 218, 116, LINEN, 300);
    vlight(206, 150, 16, 30, -40, LINEN);

    /* Ears and the gold in them, then her face: broad, and in no hurry. */
    oval(VX(142), VY(66), VR(5), VR(10), DEEP, 84);
    oval(VX(211), VY(66), VR(5), VR(10), DEEP, 120);
    for (i = 0; i < 2; ++i) {
        int x = i ? 212 : 141;

        oval(VX(x), VY(81), VR(5), VR(6), GOLD, i ? 190 : 130);
        oval(VX(x), VY(81), VR(3), VR(4), DEEP, 40);
    }
    VSHAPE(DEEP, 132, 147, 34, 206, 34, 208, 62, 206, 78, 199, 94, 188, 105, 166,
           105, 155, 94, 147, 78, 145, 62);
    vlight(200, 60, 46, 62, 62, DEEP);
    vlight(150, 62, 26, 66, -56, DEEP);
    /* Sockets, and the round of her cheeks. */
    vlight(161, 57, 14, 10, -54, DEEP);
    vlight(192, 57, 14, 10, -56, DEEP);
    vlight(197, 75, 14, 10, 62, DEEP);
    vlight(157, 76, 13, 10, 50, DEEP);
    vlight(178, 44, 26, 8, 40, DEEP);
    vlight(176, 102, 22, 7, -44, DEEP);
    /* The nose. */
    vlight(171, 68, 5, 15, -46, DEEP);
    vlight(178, 66, 4, 16, 50, DEEP);
    vlight(177, 77, 11, 6, 44, DEEP);
    vlight(177, 84, 13, 4, -74, DEEP);
    vcrease(167, 79, 171, 82, -76);
    vcrease(184, 82, 188, 79, -66);
    vcrease(165, 80, 159, 91, -40);
    vcrease(190, 80, 196, 91, -46);
    /* Years of not sleeping. */
    vcrease(153, 64, 168, 66, -44);
    vcrease(186, 66, 200, 64, -50);
    vcrease(155, 67, 166, 69, -28);
    vcrease(163, 41, 192, 40, -34);
    vcrease(202, 57, 206, 55, -50);
    vcrease(202, 60, 206, 61, -50);
    /* Brows, going grey. */
    VSHAPE(HAIR, 84, 152, 50, 158, 46, 170, 48, 170, 51, 158, 49);
    VSHAPE(HAIR, 110, 183, 51, 184, 48, 197, 45, 203, 50, 197, 48);
    /* Steady eyes. */
    VSHAPE(PAPER, 214, 154, 58, 161, 54, 169, 58, 162, 62);
    VSHAPE(PAPER, 250, 184, 58, 192, 54, 200, 58, 191, 62);
    oval(VX(162), VY(58 + lid / 2), VR(3), VR(3), VOID, 0);
    oval(VX(191), VY(58 + lid / 2), VR(3), VR(3), VOID, 0);
    for (i = 0; i <= 1 + lid; ++i) {
        int t = i == 1 + lid ? 8 : 100;

        vline(153, 57 + i, 161, 53 + i, DEEP, t);
        vline(161, 53 + i, 170, 57 + i, DEEP, t);
        vline(183, 57 + i, 192, 53 + i, DEEP, t + 20);
        vline(192, 53 + i, 201, 57 + i, DEEP, t + 20);
    }
    /* A full mouth, shut. */
    VSHAPE(HIDE, 120, 163, 92, 172, 89, 177, 91, 182, 89, 191, 92, 178, 94);
    VSHAPE(HIDE, 168, 165, 93, 178, 94, 189, 93, 184, 98, 171, 98);
    vline(163, 92, 178, 94, DEEP, 6);
    vline(178, 94, 191, looks_down ? 93 : 91, DEEP, 6);
    vcrease(170, 101, 185, 101, -40);

    /* The wrap: fold on fold of it, and two gold bands. */
    VSHAPE(WRAP, 130, 143, 44, 139, 26, 140, 6, 152, -14, 176, -24, 202, -18, 216,
           0, 218, 22, 212, 44, 196, 37, 176, 34, 158, 37);
    vlight(200, -4, 30, 34, 90, WRAP);
    vlight(146, 20, 22, 44, -84, WRAP);
    for (i = 0; i < 7; ++i) {
        vcrease(142 + i * 4, 30 - i * 7, 176 + i * 2, 24 - i * 7, -56);
        vcrease(176 + i * 2, 24 - i * 7, 214 - i * 2, 30 - i * 8, -56);
        vcrease(142 + i * 4, 32 - i * 7, 176 + i * 2, 26 - i * 7, 40);
        vcrease(176 + i * 2, 26 - i * 7, 214 - i * 2, 32 - i * 8, 48);
    }
    for (i = 0; i < 3; ++i) {
        vline(142, 41 - i, 158, 35 - i, GOLD, 150 - i * 10);
        vline(158, 35 - i, 176, 32 - i, GOLD, 190);
        vline(176, 32 - i, 196, 35 - i, GOLD, 230);
        vline(196, 35 - i, 213, 41 - i, GOLD, 250);
        if (size > 80 && i < 2) {
            vline(141, 21 - i, 176, 12 - i, GOLD, 170);
            vline(176, 12 - i, 216, 21 - i, GOLD, 220);
        }
    }
    /* The lens over her left eye, on its arm. */
    for (i = 0; i < 360; i += size > 80 ? 4 : 12) {
        static const int8_t wave[10] = { 0, 17, 34, 50, 64, 77, 87, 94, 98, 100 };
        int q = i / 90, k = i % 90 / 10, a = wave[k], b = wave[9 - k];
        int c = q == 0 ? b : q == 1 ? -a : q == 2 ? -b : a;
        int s = q == 0 ? a : q == 1 ? b : q == 2 ? -a : -b;

        dab(VX(192) + c * VR(13) / 100, VY(58) + s * VR(12) / 100, STEEL,
            s < 0 ? 250 : 170);
        if (size > 80) {
            dab(VX(192) + c * VR(12) / 100, VY(58) + s * VR(11) / 100, STEEL,
                s < 0 ? 170 : 90);
        }
    }
    vline(205, 54, 213, 46, STEEL, 210);
    vlight(192, 58, 11, 10, 26, DEEP);
}

static void tiles(int x0, int y0, int w, int h, int m, int size)
{
    int x, y;

    for (y = y0; y < y0 + h; ++y) {
        for (x = x0; x < x0 + w; ++x) {
            if (stuff[y][x] == m && (x % size == 0 || (y - y0) % size == 0)) {
                crease(x, y, x, y, -34);
            } else if (stuff[y][x] == m &&
                       (x % size == 1 || (y - y0) % size == 1)) {
                crease(x, y, x, y, 16);
            }
        }
    }
}

static void paint_zera(int looks_down)
{
    int i;

    blank(DUSK, 60, 84);
    light(40, 30, 120, 90, 70, DUSK);
    light(300, 120, 130, 110, -70, DUSK);
    tiles(0, 0, CUT_W, CUT_H, DUSK, 14);
    /* A shelf of bottles. */
    slab(226, 58, 94, 4, STEEL, 130, 70);
    for (i = 0; i < 7; ++i) {
        int h = 14 + (int)hash(i, 3) / 16, x = 232 + i * 13;

        slab(x, 58 - h, 9, h, i % 3 == 1 ? GOLD : i % 3 ? LEAF : LINEN, 120, 70);
        slab(x + 6, 60 - h, 1, h - 3, LINEN, 230, 160);
        slab(x + 2, 55 - h, 5, 3, STEEL, 90, 60);
        slab(x + 1, 58 - h * 2 / 3, 7, 4, PAPER, 190, 190);
    }
    slab(22, 22, 46, 46, VOID, 0, 0);
    zera(160, looks_down ? 74 : 70, 128, looks_down);
}

static void cross(int x, int y, int arm, int color)
{
    gfx_rect(x - arm / 2, y - arm * 3 / 2, arm, arm * 3, color);
    gfx_rect(x - arm * 3 / 2, y - arm / 2, arm * 3, arm, color);
}

static void move_zera(uint32_t clock, int looks_down)
{
    int y = looks_down ? 4 : 0, i, on = clock / 7 % 41 != 9;

    cross(45, 45, 12, on ? C_CYAN : C_BLUE);
    cross(45, 45, 8, on ? C_WHITE : C_BLUE);
    /* The lens reads something off you. */
    i = (int)(clock / 3 % 40);
    if (i < 20) {
        gfx_rect(168, 50 + y + i * 14 / 20, 17, 1, C_CYAN);
    }
    gfx_rect(185, 54 + y, 2, 2, clock / 24 % 3 ? C_CYAN : C_WHITE);
    if (!looks_down && clock % 310 < 7) {
        gfx_rect(137, 60, 17, 7, C_BROWN);
        gfx_rect(138, 66, 15, 1, C_BLACK);
        gfx_rect(169, 60, 15, 7, C_BROWN);
        gfx_rect(169, 66, 15, 1, C_BLACK);
    }
}

/* Her surgery, with this on the table: see the shots. */
enum { ON_PATIENT, ON_TEA, ON_CASE, ON_MORNING };

static void cup(int x, int y)
{
    slab(x, y, 12, 9, LINEN, 250, 150);
    slab(x + 1, y + 1, 10, 2, WOOD, 120, 120);
    slab(x + 12, y + 2, 3, 1, LINEN, 190, 190);
    slab(x + 14, y + 3, 1, 3, LINEN, 190, 190);
    slab(x + 12, y + 6, 3, 1, LINEN, 190, 190);
}

static void paint_clinic(int on)
{
    int i, dim = on == ON_PATIENT ? 0 : 10;

    blank(DUSK, 56 - dim, 96 - dim);
    slab(0, 100, CUT_W, 44, STEEL, 40, 24);
    tiles(0, 0, CUT_W, 100, DUSK, 10);
    for (i = 0; i < 12; ++i) {               /* the floor, going back */
        line(160 + (i - 6) * 20, 100, 160 + (i - 6) * 52, 144, STEEL, 16);
    }
    slab(0, 110, CUT_W, 1, STEEL, 16, 16);
    slab(0, 124, CUT_W, 1, STEEL, 16, 16);
    light(160, 50, 130, 90, 84, DUSK);
    light(0, 60, 100, 100, -60, DUSK);
    light(320, 60, 100, 100, -50, DUSK);

    /* The door. In the morning it is open. */
    slab(14, 26, 50, 78, STEEL, 90, 50);
    if (on == ON_MORNING) {
        slab(18, 30, 42, 74, SKY, 150, 290);
        light(38, 84, 34, 40, 90, SKY);
        slab(18, 72, 10, 32, VOID, 0, 0);    /* across the way */
        slab(44, 64, 16, 40, VOID, 0, 0);
        SHAPE(SKY, 250, 18, 104, 60, 104, 150, 144, 40, 144);
        slab(58, 84, 3, 22, WOOD, 150, 90);  /* the chair that props it */
        slab(58, 94, 16, 3, WOOD, 170, 170);
        slab(71, 96, 3, 12, WOOD, 150, 90);
        slab(60, 96, 2, 12, WOOD, 110, 70);
    } else {
        slab(18, 30, 42, 74, STEEL, 66, 44);
        for (i = 0; i < 4; ++i) {
            slab(54, 40 + i * 8, 8, 3, STEEL, 150, 150);     /* bolts */
        }
        slab(26, 38, 20, 12, VOID, 0, 0);
    }
    /* Cabinets, and the sign. */
    slab(262, 24, 50, 76, LINEN, 120, 70);
    slab(265, 27, 44, 34, DUSK, 40, 70);
    for (i = 0; i < 8; ++i) {
        slab(267 + i % 4 * 11, 32 + i / 4 * 15, 7, 10,
             i % 3 ? LEAF : GOLD, 130, 80);
    }
    slab(265, 43, 44, 1, LINEN, 180, 180);
    for (i = 0; i < 3; ++i) {
        slab(265, 64 + i * 12, 44, 10, LINEN, 110, 90);
        slab(284, 68 + i * 12, 7, 1, STEEL, 210, 210);
    }
    slab(222, 20, 30, 30, VOID, 0, 0);
    /* A drip stand. */
    slab(96, 30, 2, 72, STEEL, 170, 90);
    slab(90, 30, 14, 2, STEEL, 190, 190);
    slab(89, 33, 9, 15, ROSE, 180, 120);
    line(93, 48, 104, 88, ROSE, 150);

    if (on == ON_MORNING) {
        zera(190, 72, 46, 0);
    } else {
        zera(on == ON_CASE ? 140 : 164, 61, 66, 1);
    }
    if (on == ON_PATIENT) {                  /* her hands are busy */
        limb(126, 96, 8, 146, 104, 5, LINEN, 190, 50);
        limb(202, 96, 8, 182, 104, 5, LINEN, 210, 50);
        limb(147, 104, 4, 153, 105, 3, NEON, 150, 30);
        limb(181, 104, 4, 175, 105, 3, NEON, 160, 30);
        line(173, 103, 166, 99, STEEL, 250);
    }

    /* The table. */
    SHAPE(STEEL, 120, 84, 102, 236, 102, 252, 116, 68, 116);
    slab(68, 116, 184, 5, STEEL, 180, 90);
    slab(146, 121, 28, 23, STEEL, 70, 30);
    light(160, 108, 90, 14, 90, STEEL);
    if (on == ON_PATIENT) {
        limb(112, 104, 7, 190, 103, 8, LINEN, 150, 70);
        limb(186, 104, 7, 228, 105, 5, LINEN, 140, 70);
        limb(228, 104, 5, 230, 98, 4, LINEN, 160, 60);
        SHAPE(LINEN, 120, 104, 107, 232, 107, 236, 114, 98, 114);
        for (i = 0; i < 8; ++i) {
            crease(112 + i * 15, 98, 106 + i * 16, 113, -44);
        }
        oval(160, 103, 13, 5, ROSE, 110);    /* where she is working */
        oval(160, 103, 9, 3, HIDE, 150);
        oval(99, 101, 9, 7, SKIN, 150);      /* and whose it is */
        oval(95, 98, 8, 5, HAIR, 50);
        slab(226, 94, 8, 5, LINEN, 210, 150);
    } else if (on == ON_TEA) {
        cup(126, 101);
        cup(196, 103);
        oval(228, 97, 10, 9, STEEL, 130);    /* the kettle */
        light(232, 92, 7, 6, 110, STEEL);
        slab(222, 86, 12, 2, STEEL, 80, 80);
        line(218, 98, 211, 90, STEEL, 190);
        line(218, 99, 211, 91, STEEL, 130);
    } else if (on == ON_CASE) {
        SHAPE(STEEL, 84, 178, 76, 234, 76, 240, 96, 174, 96);
        SHAPE(HAIR, 40, 182, 79, 230, 79, 235, 94, 179, 94);
        slab(172, 96, 70, 12, STEEL, 120, 50);
        slab(172, 96, 70, 1, STEEL, 210, 210);
        for (i = 0; i < 2; ++i) {
            slab(184 + i * 38, 99, 8, 5, STEEL, 190, 110);
        }
        for (i = -18; i <= 18; ++i) {        /* the top of what is in it */
            slab(207 + i, 88 + i * i / 46, 1, 3, STEEL, 250, 170);
        }
        for (i = 0; i < 4; ++i) {
            oval(195 + i * 8, 92, 1, 1, GOLD, 220);
        }
    }
    if (on == ON_MORNING) {
        int x;

        /* Three who were in the vats, on their feet. */
        static const int16_t at[3][2] = { { 86, 138 }, { 128, 132 }, { 266, 140 } };

#define P(n) ((n) * 3 / 2)
        for (i = 0; i < 3; ++i) {
            int y = at[i][1], m = i == 1 ? DEEP : SKIN;

            x = at[i][0];
            oval(x, y + 2, P(12), 4, VOID, 0);
            limb(x - P(3), y - P(20), P(3), x - P(4), y, 3, m, 130, 40);
            limb(x + P(3), y - P(20), P(3), x + P(4), y, 3, m, 150, 40);
            limb(x - P(7), y - P(45), P(2), x - P(9), y - P(25), 3, m, 130, 40);
            limb(x + P(7), y - P(45), P(2), x + P(9), y - P(25), 3, m, 150, 40);
            limb(x, y - P(43), P(7), x, y - P(19), P(8), LINEN, 150, 70);
            limb(x - P(6), y - P(46), 5, x - P(8), y - P(38), 5, LINEN, 140, 50);
            limb(x + P(6), y - P(46), 5, x + P(8), y - P(38), 5, LINEN, 160, 50);
            for (int k = 0; k < 4; ++k) {
                crease(x - 8 + k * 5, y - P(36), x - 10 + k * 6, y - P(13), -40);
            }
            slab(x - 3, y - P(53), 6, P(6), m, 100, 100);
            oval(x, y - P(58), P(5), P(7), m, 150);
            light(x - P(4), y - P(56), P(4), P(8), 60, m);
            oval(x, y - P(62), P(5), P(4), HAIR, i ? 30 : 60);
            slab(x - 4, y - P(57), 2, 2, VOID, 0, 0);
            slab(x + 3, y - P(57), 2, 2, VOID, 0, 0);
            line(x - 2, y - P(54), x + 2, y - P(54), m, 20);
            if (i == 2) {                    /* this one wants something to
                                              * hold on to */
                slab(x + P(13), y - P(62), 2, P(63), STEEL, 190, 90);
                slab(x + P(13) - 6, y - P(60), 9, 15, ROSE, 180, 120);
                limb(x + P(8), y - P(42), 3, x + P(13), y - P(34), 3, m, 160, 40);
            }
        }
#undef P
        light(90, 118, 50, 40, 50, LINEN);
    }
    /* The lamp, and what it lights. */
    slab(158, 0, 4, 4, STEEL, 90, 90);
    SHAPE(STEEL, 150, 130, 10, 140, 3, 180, 3, 190, 10);
    slab(128, 10, 64, 2, GOLD, 320, 320);
}

static void trim_clinic(int on)
{
    int x, y;

    for (y = 12; y < 100 && on != ON_MORNING; ++y) {
        for (x = 128 - y / 2; x < 192 + y / 2; ++x) {
            if (DOT(x, y) < 2 && stuff[y][x] == DUSK) {
                gfx_px(x, y, C_CYAN);
            }
        }
    }
}

static void move_clinic(uint32_t clock, int on)
{
    int i, lit = clock / 7 % 41 != 9;

    cross(237, 35, 8, lit ? C_CYAN : C_BLUE);
    cross(237, 35, 4, lit ? C_WHITE : C_BLUE);
    i = (int)(clock % 50);                   /* the drip */
    gfx_rect(93, 47, 1, i < 30 ? 1 : 2, C_LRED);
    if (on == ON_PATIENT || on == ON_CASE) { /* the lens, while she works */
        gfx_rect(VX(192), VY(60), 2, 1, clock / 24 % 3 ? C_CYAN : C_WHITE);
    }
    if (on == ON_PATIENT) {                  /* a pulse */
        gfx_rect(266, 28, 42, 14, C_BLACK);
        for (i = 0; i < 42; ++i) {
            int k = (i + (int)clock / 2) % 21;
            int h = k == 8 ? -3 : k == 9 ? 6 : k == 10 ? -2 : 0;

            gfx_rect(266 + i, 36 - (h > 0 ? h : 0), 1, 1 + (h < 0 ? -h : h),
                     C_LGREEN);
        }
    } else if (on == ON_TEA) {
        smoke(211, 90, 26, 6, -6, clock, C_LGREY, C_MGREY);
        smoke(131, 101, 15, 4, 2, clock + 90, C_LGREY, C_MGREY);
        smoke(201, 103, 15, 4, 2, clock + 300, C_LGREY, C_MGREY);
    } else if (on == ON_MORNING) {
        for (i = 0; i < 26; ++i) {           /* dust in the light */
            int x = 24 + (i * 47 + (int)(clock / 5)) % 110;
            int y = 40 + (i * 31 + (int)(clock / 9)) % 90;

            if (y > 30 + (x - 30) / 2) {
                gfx_px(x, y, i % 3 ? C_YELLOW : C_WHITE);
            }
        }
    }
}

/* --- what Vanguard does --------------------------------------------------- */

#define VATS 5

static void paint_racks(int out)
{
    int i, j;

    blank(STEEL, out ? 8 : 20, out ? 30 : 46);
    for (i = 0; i < 20; ++i) {               /* more of them, all the way back */
        int x = i * 17 - 6;

        slab(x, 14, 11, 52, out ? STEEL : LEAF, out ? 34 : 70, out ? 20 : 110);
        slab(x + 4, 26, 3, 28, VOID, 0, 0);
        oval(x + 5, 24, 2, 3, VOID, 0);
    }
    slab(0, 66, CUT_W, 6, STEEL, 90, 40);
    slab(0, 72, CUT_W, 72, STEEL, 30, 12);
    for (i = 0; i < VATS; ++i) {
        int x = 10 + i * 62, m = out ? STEEL : LEAF, t = out ? 30 : 110;

        /* Cables, a cap, the glass and a foot. */
        for (j = 0; j < 4; ++j) {
            limb(x + 14 + j * 7, 0, 1, x + 12 + j * 8, 14, 1,
                 j & 1 ? HIDE : STEEL, 90, 20);
        }
        slab(x - 2, 10, 56, 12, STEEL, 130, 60);
        slab(x - 2, 10, 56, 1, STEEL, 210, 210);
        for (j = 0; j < 52; ++j) {
            int d = j < 26 ? 26 - j : j - 26;

            slab(x + j, 22, 1, 96, m, t + 30 - d * 4, t + 60 - d * 4);
        }
        light(x + 26, 70, 26, 60, out ? 10 : 80, m);
        slab(x + 6, 24, 2, 90, m, t + 130, t + 90);
        slab(x + 45, 24, 1, 90, m, t + 90, t + 60);
        slab(x - 4, 118, 60, 14, STEEL, 120, 50);
        slab(x - 4, 118, 60, 1, STEEL, 210, 210);
        slab(x + 14, 122, 24, 6, VOID, 0, 0);
        if (out) {                           /* cracked, and let out */
            line(x + 20, 50, x + 32, 74, STEEL, 200);
            line(x + 32, 74, x + 26, 96, STEEL, 190);
            line(x + 32, 74, x + 44, 82, STEEL, 180);
            slab(x + 1, 104, 50, 14, LEAF, 70, 50);
            continue;
        }
        /* Somebody, hanging in it. */
        j = (i * 3) % 4;
        oval(x + 26, 46 + j, 7, 8, VOID, 0);
        limb(x + 26, 58 + j, 10, x + 26, 78 + j, 7, VOID, 0, 0);
        limb(x + 17, 58 + j, 3, x + 14, 82 + j, 2, VOID, 0, 0);
        limb(x + 35, 58 + j, 3, x + 39, 80 + j, 2, VOID, 0, 0);
        limb(x + 23, 84 + j, 4, x + 21, 110 + j, 2, VOID, 0, 0);
        limb(x + 30, 84 + j, 4, x + 32, 108 + j, 2, VOID, 0, 0);
        line(x + 26, 40 + j, x + 22, 22, VOID, 0);
        line(x + 29, 41 + j, x + 34, 22, VOID, 0);
        line(x + 24, 40 + j, x + 15, 22, VOID, 0);
    }
}

static void move_racks(uint32_t clock, int out)
{
    int i, j;

    if (out) {
        flames(0, 130, 118, 76, clock);
        flames(118, 92, 118, 46, clock + 300);
        flames(196, 124, 118, 88, clock + 700);
        for (j = 10; j < 132; ++j) {         /* it is behind the glass */
            for (i = 0; i < CUT_W; ++i) {
                int in = (i - 10) % 62;

                if (i >= 10 && in < 54 && (j < 22 || in < 3 || in > 48 ||
                                            DOT(i, j) < 5)) {
                    gfx_fb[j][i] = still[j][i];
                }
            }
        }
        for (i = 0; i < 30; ++i) {
            gfx_px((i * 67 + (int)clock / 3) % CUT_W,
                   118 - (int)(clock + (uint32_t)i * 29) % 118,
                   i % 3 ? C_YELLOW : C_LRED);
        }
        mirror(132, 5, clock);
        return;
    }
    for (i = 0; i < VATS; ++i) {
        int x = 10 + i * 62;

        for (j = 0; j < 7; ++j) {            /* bubbles */
            int y = 112 - (int)(clock / 2 * (uint32_t)(1 + j % 2) +
                                (uint32_t)(j * 37 + i * 19)) % 88;
            int at = x + 8 + (j * 13 + i * 5) % 36 + (int)(y / 5 % 2);

            gfx_px(at, y, C_WHITE);
            if (j % 3 == 0) {
                gfx_px(at + 1, y, C_LGREEN);
                gfx_px(at, y + 1, C_LGREEN);
            }
        }
        for (j = 0; j < 5; ++j) {            /* they are working */
            gfx_rect(x + 16 + j * 4, 124, 2, 2,
                     hash(i * 9 + j, (int)clock / 13) > 110 ? C_LRED : C_RED);
        }
    }
    mirror(132, 8, clock);
}

/* The case: under the table, and open on it. */
static void paint_case(int open)
{
    int i;

    if (!open) {
        blank(STEEL, 26, 12);
        slab(0, 0, CUT_W, 16, STEEL, 150, 70);   /* the table's edge */
        slab(0, 16, CUT_W, 2, STEEL, 20, 20);
        slab(0, 104, CUT_W, 40, DUSK, 50, 84);   /* the floor */
        tiles(0, 104, CUT_W, 40, DUSK, 20);
        slab(24, 18, 12, 92, STEEL, 120, 70);
        slab(284, 18, 12, 92, STEEL, 120, 70);
        light(300, 130, 150, 50, 70, DUSK);
        light(60, 120, 120, 40, -40, DUSK);
        slab(76, 108, 176, 10, VOID, 0, 0);
        SHAPE(STEEL, 84, 70, 56, 88, 46, 252, 46, 244, 56);
        slab(70, 56, 174, 56, STEEL, 70, 40);
        SHAPE(STEEL, 40, 244, 56, 252, 46, 252, 100, 244, 112);
        light(220, 66, 70, 40, 60, STEEL);
        weather(70, 46, 182, 66, STEEL, 24, 20, 9);
        slab(70, 72, 174, 2, VOID, 0, 0);
        for (i = 0; i < 2; ++i) {            /* latches */
            slab(96 + i * 104, 66, 18, 16, STEEL, 190, 110);
            slab(99 + i * 104, 70, 12, 8, STEEL, 70, 70);
        }
        slab(138, 52, 40, 3, STEEL, 180, 180);   /* and a handle */
        slab(138, 52, 3, 8, STEEL, 180, 130);
        slab(175, 52, 3, 8, STEEL, 180, 130);
        for (i = 0; i < 12; ++i) {
            dab(75 + i * 15, 106, STEEL, 210);
            dab(75 + i * 15, 60, STEEL, 210);
        }
        slab(122, 88, 70, 16, PAPER, 150, 120);
        return;
    }
    blank(STEEL, 90, 60);
    light(180, 60, 190, 110, 60, STEEL);
    weather(0, 0, CUT_W, CUT_H, STEEL, 20, 110, 4);
    slab(36, 8, 262, 134, VOID, 0, 0);
    slab(30, 2, 258, 134, STEEL, 84, 50);
    slab(30, 2, 258, 2, STEEL, 170, 170);
    slab(286, 2, 2, 134, STEEL, 150, 80);
    slab(40, 11, 238, 116, VOID, 0, 0);
    /* Grey foam, cut to fit. */
    slab(42, 13, 234, 112, HAIR, 46, 62);
    weather(42, 13, 234, 112, HAIR, 30, 5, 4);
    /* The band, a third of it burned black. */
    for (i = 0; i < 180; ++i) {
        int dx = i - 90, y = 92 - root(90 * 90 - dx * dx) * 62 / 90, k;
        int burnt = i > 112 && i < 166;

        for (k = -7; k <= 7; ++k) {
            dab(70 + i, y + k + 3, VOID, 0);
        }
        for (k = -6; k <= 6; ++k) {
            dab(70 + i, y + k, burnt ? WALL : STEEL,
                burnt ? 20 + (int)hash(i / 3, k) / 9
                      : 150 - k * 12 + (k < -4 ? 60 : 0));
        }
    }
    light(208, 48, 26, 18, -60, HAIR);
    for (i = 0; i < 7; ++i) {                /* the contacts */
        static const int16_t at[7][2] = {
            { 84, 72 }, { 101, 52 }, { 124, 38 }, { 152, 31 }, { 180, 34 },
            { 206, 46 }, { 229, 66 }
        };
        int burnt = i > 4;

        oval(at[i][0], at[i][1] + 9, 7, 7, VOID, 0);
        oval(at[i][0], at[i][1] + 7, 6, 6, burnt ? WALL : GOLD, burnt ? 40 : 170);
        oval(at[i][0], at[i][1] + 7, 3, 3, burnt ? VOID : GOLD, burnt ? 0 : 90);
        line(at[i][0], at[i][1] + 13, 152 + i * 3, 92, i & 1 ? HIDE : NEON,
             burnt ? 30 : 150);
    }
    /* The box it all runs to. */
    slab(130, 88, 64, 30, VOID, 0, 0);
    slab(126, 84, 64, 30, STEEL, 120, 70);
    slab(126, 84, 64, 1, STEEL, 210, 210);
    slab(131, 89, 34, 13, LEAF, 40, 30);
    for (i = 0; i < 4; ++i) {
        slab(170, 89 + i * 5, 14, 2, STEEL, 20, 20);
    }
    slab(131, 105, 34, 6, PAPER, 200, 170);
    limb(190, 104, 3, 240, 110, 3, STEEL, 60, 40);
    limb(240, 110, 3, 262, 96, 3, STEEL, 70, 40);
    /* And somebody's name tag, in their own hand. */
    SHAPE(PAPER, 210, 52, 92, 108, 86, 112, 112, 56, 118);
    light(70, 96, 30, 14, 50, PAPER);
    slab(78, 86, 9, 5, STEEL, 180, 140);
}

static void trim_case(int open)
{
    if (!open) {
        gfx_text(126, 92, "VGD-0001", C_BLACK);
        return;
    }
    gfx_text(64, 98, "ISAAC", C_BLUE);
}

static void move_case(uint32_t clock, int open)
{
    int i;

    if (!open) {                             /* the sign, on the floor */
        if (clock / 7 % 41 == 9) {
            for (i = 0; i < 90; ++i) {
                gfx_rect(200 + i, 120 + i % 3, 1, 3, C_BLUE);
            }
        }
        return;
    }
    for (i = 0; i < 32; ++i) {               /* it still works, a little */
        int k = (i + (int)clock / 3) % 32, h = k == 9 ? 4 : k == 10 ? -4 : 0;

        gfx_rect(132 + i, 95 - (h > 0 ? h : 0), 1, 1 + (h < 0 ? -h : h),
                 clock / 5 % 23 ? C_LGREEN : C_GREEN);
    }
    gfx_rect(180, 110, 3, 2, clock / 32 % 2 ? C_LRED : C_RED);
}

static void paint_thorne(void)
{
    int i, j;

    /* A row of vats behind, out of focus. */
    blank(LEAF, 10, 40);
    for (i = 0; i < 6; ++i) {
        int x = 6 + i * 56;

        for (j = 0; j < 38; ++j) {
            slab(x + j, 8, 1, 112, LEAF, 130 - (j < 19 ? 19 - j : j - 19) * 4,
                 90);
        }
        limb(x + 19, 44, 7, x + 19, 90, 5, LEAF, 30, 10);
        oval(x + 19, 32, 6, 8, LEAF, 30);
        slab(x - 3, 0, 44, 8, STEEL, 70, 40);
        slab(x - 3, 120, 44, 24, STEEL, 60, 20);
    }
    light(160, 40, 110, 110, -70, ALL);

    /* White, and buttoned to the chin. */
    SHAPE(LINEN, 150, 86, 144, 96, 124, 132, 110, 190, 110, 226, 124, 238, 144);
    light(110, 134, 40, 30, 60, LINEN);
    light(226, 130, 34, 34, -90, LINEN);
    SHAPE(LINEN, 190, 136, 98, 186, 98, 190, 122, 162, 130, 132, 122);
    light(184, 112, 16, 22, -90, LINEN);
    line(162, 110, 162, 144, LINEN, 30);
    for (i = 0; i < 3; ++i) {
        oval(167, 118 + i * 11, 2, 2, STEEL, 210);
    }

    /* A narrow skull with nothing on it. Lit from under, by a screen. */
    oval(133, 58, 4, 9, ASH, 130);
    oval(188, 58, 4, 9, ASH, 70);
    SHAPE(ASH, 150, 136, 34, 140, 16, 150, 6, 170, 5, 181, 14, 186, 34, 186, 56,
          181, 78, 172, 96, 163, 103, 155, 102, 146, 94, 139, 76, 136, 54);
    light(144, 90, 30, 40, 80, ASH);
    light(186, 50, 26, 70, -96, ASH);
    light(158, 12, 20, 12, 60, ASH);
    light(160, 34, 30, 12, -30, ASH);
    light(146, 72, 7, 16, -50, ASH);         /* hollow */
    light(176, 74, 7, 16, -60, ASH);
    light(144, 62, 9, 5, 50, ASH);
    light(161, 64, 4, 16, 60, ASH);
    light(167, 66, 5, 14, -56, ASH);
    light(161, 82, 10, 4, -60, ASH);
    light(161, 97, 9, 5, 50, ASH);
    line(151, 89, 161, 88, ASH, 8);
    line(161, 88, 172, 90, ASH, 8);
    crease(154, 92, 169, 92, 50);
    crease(148, 82, 146, 92, -50);
    crease(174, 82, 176, 92, -50);
    crease(148, 26, 176, 26, -36);
    crease(146, 31, 178, 31, -36);
    line(174, 12, 180, 30, ASH, 20);         /* a seam, where it opens */
    for (i = 0; i < 4; ++i) {
        line(174 + i * 2, 15 + i * 5, 179 + i * 2, 13 + i * 5, STEEL, 210);
    }
    /* Two lenses, and nothing to see behind them. */
    for (i = 0; i < 2; ++i) {
        int x = i ? 172 : 149;

        oval(x, 52, 11, 9, VOID, 0);
        oval(x, 52, 10, 8, STEEL, 150);
        oval(x, 52, 8, 7, LEAF, 90);
        light(x - 2, 55, 8, 6, 110, LEAF);
    }
    slab(159, 50, 4, 2, STEEL, 190, 120);
    line(139, 50, 133, 53, STEEL, 150);
    line(182, 50, 188, 53, STEEL, 100);

    /* A hand, and what it is writing on. */
    SHAPE(STEEL, 90, 214, 104, 286, 92, 300, 144, 226, 144);
    SHAPE(LEAF, 150, 220, 108, 282, 97, 293, 144, 231, 144);
    light(256, 120, 40, 30, 60, LEAF);
    limb(300, 134, 9, 276, 124, 7, LINEN, 160, 50);
    limb(272, 122, 6, 262, 120, 5, ASH, 180, 40);
    for (i = 0; i < 3; ++i) {
        limb(262, 117 + i * 4, 2, 253, 120 + i * 3, 2, ASH, 190, 40);
    }
    line(264, 106, 250, 126, STEEL, 250);
    line(265, 106, 251, 126, STEEL, 180);
}

static void move_thorne(uint32_t clock)
{
    int i, k, n = (int)(clock / 5 % 200);

    for (i = 0; i < 2; ++i) {                /* it is all in the glasses */
        int x = i ? 166 : 143;

        for (k = 0; k < 4; ++k) {
            int w = 3 + (int)hash(k + (int)clock / 21, i) / 32;

            gfx_rect(x, 47 + k * 3, w, 1, k % 3 ? C_LGREEN : C_WHITE);
        }
    }
    for (k = 0; k < 5; ++k) {                /* notes */
        int w = n - k * 40;

        w = w < 0 ? 0 : w > 26 ? 26 : w;
        for (i = 0; i < w; ++i) {
            if (hash(i, k) > 50) {
                gfx_px(226 + k * 2 + i, 110 + k * 5 - i / 6, C_BLACK);
            }
        }
    }
    for (i = 0; i < 18; ++i) {
        int y = 112 - (int)(clock / 3 + (uint32_t)i * 31) % 100;
        int x = 12 + i * 56 % 330 + i % 7 * 3;

        if (x < CUT_W && stuff[y][x] == LEAF) {
            gfx_px(x, y, C_LGREEN);
        }
    }
}

/* Two on the pier: a tall wrap and a hood, and a ring on the water. */
static void tide_people(void)
{
    static const int16_t z[] = {
        276, 62, 277, 44, 281, 38, 284, 36, 283, 30, 286, 24, 291, 22, 296, 25,
        297, 31, 295, 36, 299, 39, 303, 45, 305, 62
    };
    static const int16_t y[] = {
        250, 62, 251, 46, 255, 41, 256, 34, 260, 30, 265, 34, 266, 41, 270, 46,
        271, 62
    };

    shape(VOID, 0, z, 13);
    shape(VOID, 0, y, 9);
    slab(273, 50, 3, 12, VOID, 0, 0);        /* a lamp, set down */
    slab(272, 55, 5, 5, GOLD, 280, 280);
}

static void move_tide(uint32_t clock)
{
    int i, k;

    for (k = 0; k < 3; ++k) {                /* where it went in */
        int r = (int)(clock / 4 + (uint32_t)k * 20) % 60;

        for (i = -r; i <= r; ++i) {
            int h = root(r * r - i * i) / 4;

            if (r > 3 && (i + r) % 3 && 196 + i > 60 && 196 + i < 236) {
                gfx_px(196 + i, 104 - h, r < 40 ? C_CYAN : C_LBLUE);
                if (104 + h < 112) {
                    gfx_px(196 + i, 104 + h, r < 40 ? C_CYAN : C_LBLUE);
                }
            }
        }
    }
    gfx_rect(273, 56, 3, 3, clock / 11 % 5 ? C_YELLOW : C_WHITE);
}

/* --- Mr. Zero ------------------------------------------------------------- */

static void paint_box(void)
{
    int i;

    blank(WALL, 30, 50);
    bricks(0, 0, CUT_W, 106, WALL);
    light(150, 50, 110, 90, 80, WALL);
    light(0, 40, 70, 120, -40, WALL);
    /* A poster or two, and a fire escape. */
    slab(20, 46, 26, 36, PAPER, 90, 60);
    slab(23, 50, 20, 14, ROSE, 90, 60);
    for (i = 0; i < 3; ++i) {
        slab(24, 68 + i * 4, 18 - i * 4, 1, VOID, 0, 0);
    }
    for (i = 0; i < 3; ++i) {
        slab(0, 4 + i * 30, 60, 2, VOID, 0, 0);
        line(8 + i % 2 * 40, 34 + i * 30, 48 - i % 2 * 40, 6 + i * 30, VOID, 0);
        line(9 + i % 2 * 40, 34 + i * 30, 49 - i % 2 * 40, 6 + i * 30, VOID, 0);
    }
    /* The shop across from it: shut, and its sign. */
    slab(196, 28, 124, 78, WALL, 26, 14);
    slab(200, 46, 116, 50, VOID, 0, 0);
    for (i = 0; i < 4; ++i) {
        slab(206 + i * 28, 60 + i % 2 * 8, 22, 30 - i % 2 * 8, STEEL, 60, 30);
        slab(208 + i * 28, 62 + i % 2 * 8, 18, 18 - i % 2 * 4, DUSK, 34, 40);
    }
    for (i = 200; i < 318; i += 8) {         /* a grille */
        slab(i, 46, 1, 50, STEEL, 70, 50);
    }
    slab(200, 70, 116, 1, STEEL, 70, 70);
    slab(200, 28, 116, 14, VOID, 0, 0);
    /* The street. */
    slab(0, 106, CUT_W, 2, STEEL, 120, 120);
    slab(0, 108, CUT_W, 36, DUSK, 20, 40);
    light(142, 114, 90, 20, 90, DUSK);
    weather(0, 108, CUT_W, 36, DUSK, 50, 44, 6);

    /* The box. */
    slab(108, 12, 72, 12, HIDE, 130, 80);
    slab(108, 12, 72, 1, HIDE, 220, 220);
    slab(112, 24, 64, 84, NEON, 130, 110);
    light(144, 30, 50, 50, 110, NEON);
    slab(112, 24, 64, 3, GOLD, 320, 320);
    slab(110, 24, 4, 86, HIDE, 120, 60);
    slab(174, 24, 4, 86, HIDE, 120, 60);
    slab(142, 27, 2, 20, HIDE, 90, 70);
    slab(112, 84, 64, 24, HIDE, 90, 50);
    slab(112, 47, 64, 2, HIDE, 90, 90);
    slab(108, 108, 72, 3, STEEL, 120, 60);
    /* The phone in it. */
    slab(148, 52, 20, 30, STEEL, 110, 60);
    slab(148, 52, 20, 1, STEEL, 210, 210);
    slab(152, 56, 12, 4, VOID, 0, 0);
    for (i = 0; i < 9; ++i) {
        slab(153 + i % 3 * 4, 63 + i / 3 * 4, 3, 3, STEEL, 200, 200);
    }
    slab(146, 54, 3, 20, VOID, 0, 0);
    slab(144, 53, 6, 4, VOID, 0, 0);
    slab(144, 71, 6, 4, VOID, 0, 0);
    /* You, outside it, making up your mind. */
    limb(86, 104, 5, 84, 126, 4, VOID, 0, 0);
    limb(98, 104, 5, 101, 126, 4, VOID, 0, 0);
    SHAPE(VOID, 0, 76, 114, 78, 92, 78, 78, 83, 72, 101, 72, 106, 78, 106, 92, 109,
          114);
    SHAPE(VOID, 0, 82, 74, 81, 64, 83, 56, 88, 51, 95, 50, 101, 54, 103, 61, 102,
          68, 103, 74);
    limb(80, 80, 4, 79, 98, 3, VOID, 0, 0);
    limb(104, 80, 4, 106, 98, 3, VOID, 0, 0);
    for (i = 50; i < 126; ++i) {             /* lit down one side */
        int x = 116;

        while (x > 90 && stuff[i][x] != VOID) {
            --x;
        }
        if (x > 90) {
            dab(x, i, NEON, i < 114 ? 200 : 130);
        }
    }
}

static void trim_box(void)
{
    gfx_text(118, 15, "PHONE", C_WHITE);
    gfx_text(226, 31, "PAWN", C_RED);
}

static void move_box(uint32_t clock)
{
    int i, ring = clock % 120 < 56, shake = ring ? (int)(clock / 2 % 3) - 1 : 0;

    if (ring) {                              /* somebody wants you */
        gfx_rect(144 + shake, 51, 6, 4, C_BLACK);
        gfx_rect(146 + shake, 54, 3, 18, C_BLACK);
        for (i = 0; i < 3; ++i) {
            int r = 4 + (int)(clock / 4 + (uint32_t)i * 5) % 14;

            gfx_px(141 - r, 58 - r / 2, C_WHITE);
            gfx_px(141 - r, 59 - r / 2, C_WHITE);
            gfx_px(142 - r, 64, C_WHITE);
            gfx_px(141 - r, 70 + r / 2, C_WHITE);
        }
        gfx_rect(153, 57, 10, 2, C_LRED);
    }
    if (clock / 6 % 43 == 11) {
        gfx_rect(226, 31, 8, 8, C_BLACK);
    }
    mirror(110, 6, clock);
    rain(clock, 70, CUT_H - 4, C_LBLUE, C_MGREY);
}

/* A shop window full of old sets: one big, six small. */
static const int16_t sets[7][4] = {          /* x, y, w, h of the glass */
    { 112, 24, 96, 74 }, { 16, 16, 44, 38 }, { 62, 62, 40, 36 },
    { 14, 70, 38, 32 }, { 258, 14, 46, 38 }, { 220, 62, 40, 36 },
    { 272, 68, 36, 34 }
};

static void paint_sets(void)
{
    int i;

    blank(VOID, 0, 0);
    slab(0, 0, CUT_W, CUT_H, WOOD, 26, 16);
    slab(0, 104, CUT_W, 8, WOOD, 120, 60);
    slab(0, 112, CUT_W, 32, WOOD, 40, 16);
    slab(4, 58, 60, 5, WOOD, 100, 50);
    slab(252, 56, 68, 5, WOOD, 100, 50);
    light(160, 60, 120, 90, 50, WOOD);
    for (i = 0; i < 7; ++i) {
        int x = sets[i][0], y = sets[i][1], w = sets[i][2], h = sets[i][3];
        int rim = i ? 4 : 8, m = i % 3 == 1 ? WOOD : STEEL;

        slab(x - rim, y - rim, w + rim * 2, h + rim * 2 - 1, m, 120, 50);
        slab(x - rim, y - rim, w + rim * 2, 1, m, 200, 200);
        slab(x - 1, y - 1, w + 2, h + 2, VOID, 0, 0);
        slab(x, y, w, h, DUSK, 30, 30);
        if (i) {
            line(x + w / 2, y - rim, x + w / 2 - 9, y - rim - 9, STEEL, 150);
            line(x + w / 2, y - rim, x + w / 2 + 7, y - rim - 8, STEEL, 150);
        }
    }
    slab(150, 98, 20, 4, STEEL, 30, 30);
    for (i = 0; i < 5; ++i) {                /* price tickets */
        slab(30 + i * 62, 115, 20, 11, PAPER, 170, 130);
        slab(33 + i * 62, 119, 11, 1, HIDE, 90, 90);
        slab(33 + i * 62, 122, 7, 1, VOID, 0, 0);
    }
    /* Two watches and a horn nobody came back for. */
    for (i = 0; i < 2; ++i) {
        oval(104 + i * 108, 130, 6, 6, GOLD, 190);
        oval(104 + i * 108, 130, 4, 4, PAPER, 230);
    }
}

static void snow(int x, int y, int w, int h, uint32_t clock)
{
    int i, j;

    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; i += 2) {
            unsigned k = hash(x + i + (int)clock * 7, y + j + (int)clock * 3);

            gfx_rect(x + i, y + j, 2, 1, k > 206 ? C_WHITE : k > 140 ? C_LGREY
                                         : k > 74 ? C_DGREY : C_BLACK);
        }
    }
}

/* What looks out of it: a hood, and a line where the face should be. */
static void hood(int x, int y, int w, int h, uint32_t clock, int loud)
{
    int i, j, cx = x + w / 2, mid = y + h * 10 / 21, last = mid;

    for (j = 0; j < h; ++j) {
        int dy = j - h * 9 / 20, rx, half = 0, in = 0;

        if (j < h * 3 / 4) {
            rx = w * 3 / 10;
            half = h * h * 20 > dy * dy * 100 ?
                   root((h * h / 5 - dy * dy) * 64) * rx / (h * 29 / 8) : 0;
            in = h * h * 9 > dy * dy * 100 ?
                 root((h * h * 9 / 100 - dy * dy) * 64) * rx * 2 / 3 /
                 (h * 19 / 8) : 0;
        }
        if (j > h * 6 / 10 && half < (j - h / 2) * w / h) {
            half = (j - h / 2) * w / h;
        }
        half = half > w / 2 ? w / 2 : half;
        i = (j + (int)clock / 6) % 4;
        gfx_rect(cx - half, y + j, half * 2, 1, i == 0 ? C_BLACK
                                                 : i == 1 ? C_BLUE : C_DGREY);
        gfx_rect(cx - in, y + j, in * 2, 1, C_BLACK);
    }
    for (i = -w * 2 / 9; i <= w * 2 / 9; ++i) {
        int far = w * 2 / 9 - (i < 0 ? -i : i);
        int a = mid + (cloud(i + (int)clock * 2, 9, 4, 9) - 128) * far * loud /
                          (w * 22);

        gfx_rect(cx + i, a < last ? a : last, w > 60 ? 2 : 1,
                 (a < last ? last - a : a - last) + 1,
                 i & 4 ? C_LGREEN : C_CYAN);
        last = a;
    }
}

/* Seven people, as far as anybody can still make them out. */
static void who(int i, int x, int y, int w, int h, uint32_t clock)
{
    static const char *const name[7] = {
        "SIERRA", "HOLLIS", "QUILL", "OKADA", "LUZ", "BOOKER", "JUNO"
    };
    static const uint8_t tint[16] = {
        C_BLACK, C_WHITE, C_BLUE, C_CYAN, C_BLUE, C_LBLUE, C_BLACK, C_WHITE,
        C_LBLUE, C_BLUE, C_CYAN, C_BLUE, C_LBLUE, C_LGREEN, C_LBLUE, C_CYAN
    };
    int big = i ? 1 : 2, a = x + (w - 32 * big) / 2, b = y + h - 32 * big;
    int j, k;

    gfx_rect(x, y, w, h, C_BLUE);
    gfx_clip(x, y, w, h);
    portrait_draw(a - 1, b - 1, name[i], FACE_DRIVER, big, C_BLUE, 0);
    gfx_clip(0, 0, CUT_W, CUT_H);
    for (j = y; j < y + h; ++j) {
        int slip = hash(j / 4, (int)clock / 11 + i) < 7 ? 2 : 0;

        for (k = x; k < x + w; ++k) {
            int from = k + slip < x + w ? k + slip : k;

            gfx_fb[j][k] = (j + (int)clock / 5) % 4 ? tint[gfx_fb[j][from] & 15]
                                                    : C_BLACK;
        }
    }
}

enum { SEES_HOOD, SEES_SNOW, SEES_THEM };

static void move_sets(uint32_t clock, int sees)
{
    int i, j;

    for (i = 0; i < 7; ++i) {
        int x = sets[i][0], y = sets[i][1], w = sets[i][2], h = sets[i][3];

        if (sees == SEES_SNOW) {
            snow(x, y, w, h, clock + (uint32_t)i * 31);
        } else if (sees == SEES_THEM) {
            who(i, x, y, w, h, clock);
        } else if (i && (i + clock / 90) % 4 == 0) {
            snow(x, y, w, h, clock + (uint32_t)i * 31);
        } else {
            gfx_rect(x, y, w, h, C_BLACK);
            hood(x, y, w, h, clock + (uint32_t)i * 5, i ? 14 : 20);
        }
        for (j = 0; j < 3; ++j) {            /* the glass is round */
            gfx_rect(x, y + j, 3 - j, 1, C_BLACK);
            gfx_rect(x + w - 3 + j, y + j, 3 - j, 1, C_BLACK);
            gfx_rect(x, y + h - 1 - j, 3 - j, 1, C_BLACK);
            gfx_rect(x + w - 3 + j, y + h - 1 - j, 3 - j, 1, C_BLACK);
        }
        gfx_rect(x + 4, y + 3, w / 5, 1, C_LGREY);
    }
    if (sees == SEES_HOOD) {
        gfx_text(190, 27, "00", clock / 40 % 2 ? C_LGREEN : C_GREEN);
    }
    rain(clock, 34, CUT_H, C_LBLUE, C_DGREY);    /* down the window */
}

/* Everybody, looking up. */
static void paint_crowd(void)
{
    int i, j;

    blank(SKY, 4, 50);
    weather(0, 0, CUT_W, CUT_H, SKY, 40, 50, 20);
    tower(-6, 20, 50, 144, DUSK, 20, 7, 50);
    tower(276, 10, 50, 144, DUSK, 20, 8, 50);
    /* The board, and the eye on it. */
    slab(56, 2, 208, 92, STEEL, 90, 50);
    slab(60, 6, 200, 84, ROSE, 60, 150);
    light(160, 48, 130, 60, 60, ROSE);
    for (i = 62; i < 258; ++i) {
        int d = i - 160, h = 30 - d * d * 30 / (84 * 84);

        if (h > 0) {
            slab(i, 48 - h, 1, h * 2, PAPER, 230, 290);
            slab(i, 46 - h, 1, 4, VOID, 0, 0);
            slab(i, 47 + h, 1, 2, VOID, 0, 0);
        }
    }
    for (i = 0; i < 11; ++i) {               /* lashes */
        int x = 96 + i * 13, d = x - 160, y = 46 - (30 - d * d * 30 / (84 * 84));

        line(x, y, x + d / 7, y - 9 - (5 - (i > 5 ? i - 5 : 5 - i)), VOID, 0);
        line(x + 1, y, x + 1 + d / 7, y - 9, VOID, 0);
    }
    oval(160, 47, 25, 25, NEON, 90);
    for (i = 0; i < 40; ++i) {
        static const int8_t c[10] = { 10, 9, 8, 6, 3, 0, -3, -6, -8, -9 };
        int a = c[i % 10] * (i < 20 ? 1 : -1), b = c[(i + 5) % 10] *
                (i % 20 < 10 ? (i < 20 ? -1 : 1) : (i < 20 ? -1 : 1));

        line(160 + a, 47 + b, 160 + a * 24 / 10, 47 + b * 24 / 10, NEON,
             i & 1 ? 180 : 130);
    }
    oval(160, 47, 11, 11, VOID, 0);
    oval(152, 39, 5, 4, PAPER, 320);
    slab(150, 94, 20, 50, STEEL, 40, 20);
    /* Backs of heads, nearer and bigger, the light on the tops of them. */
    for (j = 0; j < 3; ++j) {
        int r = 6 + j * 3, y = 104 + j * 15, step = 17 + j * 7;

        for (i = 0; i * step < CUT_W + 20; ++i) {
            int x = i * step + (int)hash(i, j) / 30 - 4;
            int up = y + (int)hash(i + 9, j) / 40, k;

            oval(x, up + 1, r, r + 2, ROSE, 190 - j * 20);
            oval(x, up + 2 + j / 2, r, r + 2, VOID, 0);
            slab(x - r / 2, up + r, r, 6, VOID, 0, 0);
            for (k = 0; k < 40; ++k) {
                int half = r + 3 + (k < 7 ? k : 7);

                slab(x - half, up + r + 4 + k, half * 2, 1, VOID, 0, 0);
            }
            if (hash(i, j + 5) < 60) {       /* some have hats */
                slab(x - r - 1, up - r / 2 - 1, r * 2 + 3, 3, VOID, 0, 0);
                slab(x - r + 2, up - r - 3, r * 2 - 3, 6, VOID, 0, 0);
            }
        }
    }
}

static void move_crowd(uint32_t clock)
{
    int i, j, look = (int)(clock / 110 % 4), dx = look == 1 ? -9 : look == 3 ? 9
                                                                            : 0;

    if (dx) {                                /* it is looking for somebody */
        for (j = 21; j < 74; ++j) {
            for (i = 134; i < 187; ++i) {
                int d = i - 160, h = 29 - d * d * 30 / (84 * 84);

                if (j > 48 - h && j < 47 + h) {
                    gfx_px(i, j, C_WHITE);
                }
            }
        }
        for (j = 21; j < 74; ++j) {
            for (i = 134; i < 187; ++i) {
                int d = i + dx - 160, h = 29 - d * d * 30 / (84 * 84);

                if ((stuff[j][i] == NEON || (stuff[j][i] == VOID &&
                     (i - 160) * (i - 160) + (j - 47) * (j - 47) < 130)) &&
                    j > 48 - h && j < 47 + h) {
                    gfx_px(i + dx, j, still[j][i]);
                }
            }
        }
    }
    for (i = 0; i < 5; ++i) {                /* the carrier, under it */
        j = 6 + (int)(clock / 2 + (uint32_t)i * 17) % 84;
        if (j < 90) {
            int k;

            for (k = 60; k < 260; k += 2) {
                gfx_px(k + j % 2, j, C_PURPLE);
            }
        }
    }
    for (i = 0; i < 9; ++i) {                /* and in them */
        int x = 20 + i * 35, y = 128 + (int)hash(i, 2) / 30;

        if ((clock / 20 + (uint32_t)i * 3) % 11 < 2) {
            gfx_rect(x, y, 2, 1, C_LRED);
        }
    }
    rain(clock, 30, CUT_H, C_PURPLE, C_BLUE);
}

static void paint_vance(void)
{
    int i;

    /* A studio: monitors, and lamps with colours over them. */
    blank(ROSE, 20, 60);
    light(40, 20, 120, 90, 90, ROSE);
    light(300, 110, 120, 90, 60, ROSE);
    for (i = 0; i < 6; ++i) {
        int x = 6 + i % 3 * 34, y = 12 + i / 3 * 34;

        slab(x, y, 30, 28, STEEL, 70, 40);
        slab(x + 2, y + 2, 26, 22, NEON, 90, 130);
        oval(x + 15, y + 13, 9, 6, PAPER, 230);
        oval(x + 15, y + 13, 4, 4, VOID, 0);
    }
    limb(286, 0, 3, 286, 18, 3, STEEL, 60, 30);
    SHAPE(STEEL, 90, 270, 18, 302, 18, 312, 40, 260, 40);
    slab(262, 38, 48, 4, GOLD, 320, 320);
    light(286, 52, 50, 40, 110, ROSE);

    /* Hair first, cut like something expensive. */
    SHAPE(PALE, 150, 146, 30, 152, 12, 166, 2, 188, 0, 206, 6, 217, 22, 220, 50,
          222, 84, 214, 92, 196, 92, 158, 92, 146, 92, 138, 84, 142, 52);
    light(214, 40, 20, 60, 80, PALE);
    light(146, 60, 16, 50, -60, PALE);
    /* A collar that stands up by itself. */
    SHAPE(WRAP, 130, 84, 144, 98, 122, 136, 112, 220, 112, 256, 122, 272, 144);
    light(238, 126, 34, 24, 80, WRAP);
    SHAPE(SKIN, 150, 166, 88, 196, 88, 200, 112, 182, 134, 162, 112);
    light(182, 102, 22, 12, -70, SKIN);
    SHAPE(WRAP, 190, 200, 104, 226, 84, 236, 92, 214, 130, 188, 144, 182, 144);
    SHAPE(WRAP, 110, 162, 104, 134, 84, 126, 92, 148, 130, 172, 144, 180, 144);
    line(226, 84, 236, 92, WRAP, 300);
    line(134, 84, 126, 92, WRAP, 250);
    /* The face: everything about it has been looked at by a committee. */
    SHAPE(SKIN, 172, 152, 34, 160, 22, 200, 20, 210, 34, 211, 56, 206, 74, 196, 90,
          186, 98, 176, 98, 165, 90, 156, 74, 151, 56);
    light(204, 56, 36, 56, 50, SKIN);
    light(154, 62, 18, 56, -64, SKIN);
    light(166, 50, 11, 7, -44, SKIN);
    light(196, 50, 11, 7, -40, SKIN);
    light(199, 68, 12, 8, 14, SKIN);
    light(162, 69, 9, 7, 30, SKIN);
    light(163, 78, 6, 11, -40, SKIN);
    light(202, 79, 5, 10, -40, SKIN);
    light(183, 62, 3, 14, 44, SKIN);
    light(178, 62, 3, 12, -36, SKIN);
    light(182, 72, 7, 3, -60, SKIN);
    dab(179, 71, SKIN, 40);
    dab(186, 71, SKIN, 40);
    light(182, 93, 8, 4, 14, SKIN);
    /* Brows, and eyes made up to be seen from across a city. */
    for (i = 0; i < 2; ++i) {
        line(158, 44 - i, 166, 40 - i, WRAP, 70);
        line(166, 40 - i, 175, 42 - i, WRAP, 70);
        line(189, 42 - i, 198, 39 - i, WRAP, 70);
        line(198, 39 - i, 206, 43 - i, WRAP, 70);
    }
    SHAPE(WRAP, 170, 156, 52, 166, 44, 176, 51, 166, 48);
    SHAPE(WRAP, 190, 188, 51, 197, 43, 208, 51, 197, 47);
    SHAPE(PAPER, 280, 157, 52, 166, 48, 175, 52, 166, 56);
    SHAPE(PAPER, 300, 189, 52, 197, 47, 207, 52, 197, 56);
    oval(167, 52, 3, 3, NEON, 170);
    oval(197, 52, 3, 3, NEON, 170);
    oval(167, 52, 1, 1, VOID, 0);
    oval(197, 52, 1, 1, VOID, 0);
    line(155, 53, 166, 47, VOID, 0);
    line(166, 47, 176, 52, VOID, 0);
    line(188, 52, 197, 46, VOID, 0);
    line(197, 46, 209, 51, VOID, 0);
    line(209, 51, 212, 48, VOID, 0);
    line(155, 53, 152, 50, VOID, 0);
    /* The smile. */
    SHAPE(HIDE, 130, 169, 82, 178, 78, 182, 80, 187, 78, 198, 80, 184, 84);
    SHAPE(HIDE, 190, 171, 83, 184, 84, 196, 81, 189, 89, 178, 89);
    line(168, 82, 184, 84, VOID, 0);
    line(184, 84, 200, 79, VOID, 0);
    crease(201, 76, 203, 82, -60);
    light(183, 87, 5, 2, 90, HIDE);
    /* A fringe to the line of a ruler. */
    SHAPE(PALE, 230, 150, 42, 148, 24, 160, 8, 186, 3, 206, 10, 214, 26, 212, 42,
          208, 34, 180, 35, 154, 36);
    SHAPE(PALE, 210, 206, 30, 214, 30, 221, 84, 208, 92, 212, 62);
    SHAPE(PALE, 130, 156, 30, 146, 30, 139, 84, 154, 92, 150, 62);
    light(198, 14, 20, 14, 90, PALE);
    for (i = 0; i < 16; ++i) {
        crease(154 + i * 4, 34, 164 + i * 2, 6, i & 1 ? 40 : -50);
        crease(142 + i, 84 + i / 3, 149 + i / 2, 36, i & 1 ? 30 : -40);
        crease(207 + i, 90 - i / 3, 206 + i / 2, 36, i & 1 ? 40 : -40);
    }
    /* A jack at the temple, dressed up as an earring. */
    oval(211, 64, 3, 3, GOLD, 250);
    line(211, 67, 211, 80, GOLD, 220);
    oval(211, 82, 2, 3, NEON, 200);
}

static void move_vance(uint32_t clock)
{
    int i;

    for (i = 0; i < 6; ++i) {                /* all of them are watching */
        int x = 6 + i % 3 * 34, y = 12 + i / 3 * 34;
        int dx = (int)((clock / 50 + (uint32_t)i) % 3) - 1;

        gfx_rect(x + 11, y + 9, 9, 9, C_WHITE);
        gfx_rect(x + 13 + dx * 2, y + 10, 5, 6, C_BLACK);
        gfx_rect(x + 2, y + 2 + (int)((clock / 2 + (uint32_t)i * 9) % 22), 26, 1,
                 C_CYAN);
        if ((clock / 9 + (uint32_t)i * 7) % 37 == 0) {       /* and blinking */
            gfx_rect(x + 5, y + 7, 21, 13, C_LBLUE);
            gfx_rect(x + 5, y + 13, 21, 1, C_BLACK);
        }
    }
    gfx_rect(210, 80, 3, 3, clock / 26 % 3 ? C_CYAN : C_WHITE);
    if (clock % 350 < 6) {
        gfx_rect(157, 48, 19, 8, C_LRED);
        gfx_rect(189, 47, 19, 9, C_LRED);
        gfx_rect(157, 54, 19, 1, C_BLACK);
        gfx_rect(189, 54, 19, 1, C_BLACK);
    }
}

static void paint_vault(void)
{
    int i, j;

    blank(STEEL, 70, 40);
    light(60, 20, 120, 100, 50, STEEL);
    for (i = 0; i < CUT_W; i += 40) {
        slab(i, 0, 1, CUT_H, STEEL, 10, 10);
        slab(i + 1, 0, 1, CUT_H, STEEL, 110, 90);
        for (j = 8; j < CUT_H; j += 24) {
            oval(i + 6, j, 1, 1, STEEL, 180);
        }
    }
    /* The way in. */
    oval(150, 70, 73, 73, STEEL, 150);
    oval(150, 70, 70, 70, STEEL, 60);
    oval(150, 70, 62, 62, VOID, 0);
    for (j = 8; j < 133; ++j) {
        for (i = 88; i < 213; ++i) {
            int dx = i - 150, dy = j - 70;

            if (dx * dx + dy * dy < 60 * 60) {
                int d = dx < 0 ? -dx : dx;

                if (dy > 12 + (60 - d) / 9 && dy * 2 > d) {
                    dab(i, j, DUSK, 50 + (dy - 12) * 2 - d / 2);
                } else {
                    dab(i, j, DUSK, 90 - d);
                }
            }
        }
    }
    /* Shelves, both sides, as far as there is light. */
    for (i = 0; i < 7; ++i) {
        int near = 58 - i * 7, w = 9 - i, side;

        for (side = -1; side <= 1; side += 2) {
            for (j = -6; j < 5; ++j) {
                int x = 150 + side * near - (side < 0 ? 0 : w);
                int y = 70 + j * (10 - i);

                if ((x + w / 2 - 150) * (x + w / 2 - 150) +
                    (y - 70) * (y - 70) < 56 * 56) {
                    slab(x, y, w, 7 - i / 2, STEEL, 140 - i * 14, 70 - i * 8);
                    slab(x, y + 8 - i, w, 1, NEON, 90, 90);
                }
            }
        }
    }
    light(150, 66, 16, 24, 170, DUSK);
    /* The door, swung back: as thick as you are tall. */
    oval(276, 72, 58, 66, VOID, 0);
    oval(270, 70, 56, 66, STEEL, 90);
    oval(276, 70, 50, 60, STEEL, 150);
    light(296, 40, 50, 50, 70, STEEL);
    oval(276, 70, 42, 50, STEEL, 80);
    for (i = 0; i < 8; ++i) {                /* bolts */
        static const int8_t at[8][2] = {
            { 46, 0 }, { 33, 39 }, { 0, 55 }, { -33, 39 }, { -46, 0 },
            { -33, -39 }, { 0, -55 }, { 33, -39 }
        };

        oval(276 + at[i][0], 70 + at[i][1], 4, 4, STEEL, 220);
        oval(277 + at[i][0], 71 + at[i][1], 3, 3, STEEL, 110);
    }
    for (i = 0; i < 3; ++i) {                /* the wheel */
        static const int8_t to[3][2] = { { 26, 6 }, { -10, 28 }, { -16, -26 } };

        limb(276, 70, 3, 276 + to[i][0], 70 + to[i][1], 2, GOLD, 170, 60);
        limb(276, 70, 3, 276 - to[i][0], 70 - to[i][1], 2, GOLD, 150, 60);
        oval(276 + to[i][0], 70 + to[i][1], 4, 4, GOLD, 220);
        oval(276 - to[i][0], 70 - to[i][1], 4, 4, GOLD, 180);
    }
    oval(276, 70, 8, 8, GOLD, 200);
    oval(276, 70, 4, 4, VOID, 0);
    slab(0, 134, CUT_W, 10, STEEL, 80, 30);
    /* One of yours, in the doorway. */
    SHAPE(VOID, 0, 134, 136, 136, 108, 132, 104, 133, 86, 140, 80, 142, 78, 141, 72,
          145, 67, 151, 68, 153, 73, 151, 79, 160, 83, 163, 94, 160, 104, 156,
          106, 158, 136, 150, 136, 148, 112, 145, 112, 143, 136);
    limb(160, 92, 2, 176, 98, 1, VOID, 0, 0);
}

static void move_vault(uint32_t clock)
{
    int i, j;

    for (i = 0; i < 7; ++i) {                /* every one of them somebody */
        int near = 58 - i * 7, w = 9 - i, side;

        for (side = -1; side <= 1; side += 2) {
            for (j = -6; j < 5; ++j) {
                int x = 150 + side * near - (side < 0 ? 0 : w);
                int y = 70 + j * (10 - i);

                if ((x + w / 2 - 150) * (x + w / 2 - 150) +
                    (y - 70) * (y - 70) < 56 * 56 && stuff[y + 1][x + 1] ==
                    STEEL) {
                    gfx_px(x + 1 + w / 3, y + 2,
                           hash(i * 40 + j + side * 9, (int)clock / 31) > 90
                               ? C_CYAN : C_BLUE);
                }
            }
        }
    }
    for (j = 104; j < CUT_H; ++j) {          /* the cold comes out of it */
        for (i = 60; i < 250; ++i) {
            int d = i < 150 ? 150 - i : i - 150;
            int k = cloud(i - (int)clock / 5, j * 2 - (int)clock / 7, 23, 13) -
                    150 - d / 2 + (j - 104) * 2;

            if (k > DOT(i, j) * 7 && stuff[j][i] != VOID) {
                gfx_px(i, j, k > 70 + DOT(i, j) * 7 ? C_WHITE : C_LGREY);
            }
        }
    }
    gfx_rect(160, 99, 1, 1, C_WHITE);
    for (i = 0; i < 22; ++i) {               /* a torch */
        gfx_rect(177 + i / 2, 98 - i / 6, 1, 1 + i / 3, C_YELLOW);
    }
}

/* Marcus Vane is figures, added up into a face. */
static void paint_vane(void)
{
    blank(ASH, 0, 0);
    SHAPE(ASH, 80, 92, 144, 104, 126, 140, 112, 184, 112, 220, 126, 232, 144);
    SHAPE(ASH, 290, 148, 106, 178, 106, 176, 122, 163, 144, 150, 122);
    SHAPE(ASH, 20, 158, 116, 168, 116, 172, 144, 154, 144);
    SHAPE(ASH, 170, 126, 40, 130, 20, 144, 8, 182, 8, 196, 20, 200, 40, 200, 62, 195,
          84, 184, 102, 172, 112, 154, 112, 142, 102, 131, 84, 126, 62);
    light(184, 56, 50, 66, 130, ASH);
    light(128, 60, 26, 70, -90, ASH);
    light(147, 52, 14, 9, -120, ASH);
    light(180, 52, 14, 9, -120, ASH);
    light(163, 66, 5, 18, 110, ASH);
    light(155, 68, 5, 16, -90, ASH);
    light(163, 82, 14, 5, -120, ASH);
    light(144, 92, 9, 14, -60, ASH);
    light(186, 92, 8, 14, -60, ASH);
    SHAPE(ASH, 10, 148, 92, 178, 92, 176, 96, 150, 96);
    light(164, 102, 13, 5, 90, ASH);
    SHAPE(ASH, 300, 138, 52, 147, 48, 155, 52, 147, 56);
    SHAPE(ASH, 320, 173, 52, 181, 48, 189, 52, 181, 56);
    slab(145, 50, 5, 5, ASH, 0, 0);
    slab(179, 50, 5, 5, ASH, 0, 0);
    SHAPE(ASH, 50, 122, 44, 122, 22, 138, 4, 164, 0, 190, 4, 204, 22, 204, 44, 197,
          32, 186, 20, 142, 20, 131, 32);
    light(180, 8, 24, 10, 90, ASH);
}

static void move_vane(uint32_t clock, int gone)
{
    int i, j;
    /* 3 x 5 figures, a bit a dot. */
    static const uint16_t figure[10] = {
        0x7B6F, 0x2492, 0x73E7, 0x79E7, 0x49ED, 0x79CF, 0x7BCF, 0x4927, 0x7BEF,
        0x79EF
    };

    gfx_rect(0, 0, CUT_W, CUT_H, C_BLACK);
    for (j = 0; j < 24; ++j) {
        int slip = gone ? (int)(hash(j, (int)clock / 7) / 9) - 14 : 0;

        slip = gone && hash(j + 50, (int)clock / 13) < 110 ? slip : 0;
        for (i = 0; i < 80; ++i) {
            int x = i * 4, y = j * 6, k, row, lit;
            /* It runs down the screen, and some of it changes as it goes. */
            int n = (int)hash(i, j - (int)clock / (i % 5 + 9)) % 10;
            int lost = gone && hash(i, j) < (clock / 2 % 170) + 40;
            int off = tone[y + 2][x + 1] <= 8 || lost;

            if (off && hash(i, j + 90) > 70) {
                continue;
            }
            for (row = 0; row < 6; ++row) {
                for (k = 0; k < 4; ++k) {
                    int from = x + k + slip, t;

                    lit = row < 5 && k < 3 && figure[n] >> (row * 3 + k) & 1;
                    from = from < 0 ? 0 : from >= CUT_W ? CUT_W - 1 : from;
                    t = tone[y + row][from];
                    if (off) {               /* and the rest of the books */
                        t = lit ? 64 : 0;
                    } else {
                        t = lit ? t + 60 : t - 50;
                    }
                    gfx_fb[y + row][x + k] =
                        gone && !off && lit && hash(i + j, (int)clock / 9) < 40
                            ? C_RED : (uint8_t)colour(ASH, t, x + k, y + row);
                }
            }
        }
    }
}

/* --- the last night ------------------------------------------------------- */

static void paint_three(void)
{
    int i;

    blank(WOOD, 60, 50);
    for (i = 0; i < CUT_W; i += 20) {
        slab(i, 0, 1, 40, WOOD, 10, 10);
        slab(i + 1, 0, 1, 40, WOOD, 90, 90);
    }
    banquette(40, 112, 100);
    light(160, 50, 170, 90, 76, ALL);
    light(0, 90, 60, 70, -70, ALL);
    light(320, 90, 60, 70, -70, ALL);

    vex(78, 60, 76, 0);
    limb(36, 106, 11, 58, 118, 8, COAT, 110, 40);
    limb(122, 106, 11, 102, 118, 8, COAT, 150, 40);
    zera(244, 62, 68, 0);
    limb(204, 108, 10, 224, 118, 7, LINEN, 150, 50);
    limb(284, 108, 10, 264, 118, 7, LINEN, 200, 50);

    SHAPE(WOOD, 130, 10, 114, 310, 114, 348, 150, -28, 150);
    for (i = 0; i < 9; ++i) {
        crease(10 - i * 5, 116 + i * 3, 310 + i * 5, 116 + i * 3,
               i & 1 ? -30 : 22);
    }
    slab(10, 113, 300, 1, WOOD, 230, 230);
    light(160, 126, 150, 24, 80, WOOD);
    limb(60, 117, 5, 74, 119, 4, SKIN, 160, 40);
    limb(100, 117, 5, 88, 119, 4, SKIN, 170, 40);
    limb(228, 118, 5, 240, 120, 4, DEEP, 140, 40);
    limb(262, 118, 5, 250, 120, 4, DEEP, 150, 40);
    /* The third of them. */
    slab(124, 60, 72, 58, STEEL, 130, 60);
    slab(124, 60, 72, 1, STEEL, 220, 220);
    slab(129, 65, 62, 42, VOID, 0, 0);
    slab(150, 110, 20, 3, STEEL, 30, 30);
    slab(118, 118, 84, 5, STEEL, 150, 80);
    light(160, 128, 50, 12, -50, WOOD);
    glass(98, 112, 11);
    cup(214, 116);
    glass(152, 124, 11);                     /* yours */
    slab(159, 0, 2, 6, STEEL, 70, 70);
    SHAPE(LEAF, 110, 148, 4, 172, 4, 196, 18, 124, 18);
    light(150, 12, 14, 12, 70, LEAF);
    slab(126, 18, 68, 2, GOLD, 300, 300);
}

static void move_three(uint32_t clock)
{
    gfx_rect(129, 65, 62, 42, C_BLACK);
    hood(129, 65, 62, 42, clock, 18);
    gfx_text(172, 67, "00", clock / 40 % 2 ? C_LGREEN : C_GREEN);
    gfx_px(190, 113, clock / 20 % 3 ? C_LGREEN : C_GREEN);
    vx = 78;
    vy = 60;
    vs = 76;
    smoke(VX(EMBER_X), VY(EMBER_Y) - 1, 54, 8, -14, clock, C_LGREY, C_MGREY);
    gfx_px(VX(EMBER_X), VY(EMBER_Y), clock / 40 % 3 ? C_LRED : C_YELLOW);
    smoke(219, 116, 14, 4, 2, clock + 90, C_LGREY, C_MGREY);
    gfx_px(254, 59, clock / 24 % 3 ? C_CYAN : C_WHITE);
}

/* The Spire from the foot of it. */
static void paint_spire(int out)
{
    int i, j;

    blank(SKY, out ? 30 : 6, out ? 90 : 130);
    weather(0, 0, CUT_W, CUT_H, SKY, out ? 40 : 96, 70, 20);
    if (!out) {
        light(160, 6, 130, 60, 130, SKY);
    } else {
        for (i = 0; i < 70; ++i) {           /* nobody has seen these here */
            dab((int)hash(i, 1) * 5 / 4, (int)hash(i, 2) / 2, PAPER,
                150 + (int)hash(i, 3) / 2);
        }
    }
    for (i = 0; i < 2; ++i) {                /* what it stands among */
        tower(i ? 252 : -4, 62, 34, 144, out ? STEEL : DUSK, 14, 9 + i,
              out ? 0 : 50);
        tower(i ? 284 : 28, 84, 40, 144, out ? STEEL : ROSE, 20, 11 + i,
              out ? 0 : 50);
    }
    for (j = 8; j < CUT_H; ++j) {
        int half = 4 + (j - 8) * (j + 60) * 76 / (136 * 196);

        for (i = -half; i <= half; ++i) {
            int rib = i * 9 / (half + 1);
            int t = 60 + i * 50 / half + (out ? -34 : 0) - (CUT_H - j) / 6;

            dab(160 + i, j, STEEL, t);
            if (rib != (i - 1) * 9 / (half + 1)) {
                dab(160 + i, j, STEEL, t + 70);
            }
        }
    }
    for (i = 0; i < 15; ++i) {               /* floors of it, closer below */
        int y = 20 + i * i * 124 / 210, half = 4 + (y - 8) * (y + 60) * 76 /
                                                       (136 * 196);

        slab(160 - half, y, half * 2 + 1, 1 + i / 6, out ? STEEL : NEON,
             out ? 20 : 180, out ? 20 : 180);
    }
    for (i = 0; i < 2; ++i) {                /* rings round it */
        int y = i ? 74 : 38, half = i ? 50 : 27;

        oval(160, y, half, 5 + i * 3, STEEL, out ? 50 : 120);
        oval(160, y - 2, half - 2, 4 + i * 3, STEEL, out ? 20 : 60);
        if (!out) {
            slab(160 - half + 4, y + 3 + i * 2, half * 2 - 8, 1, GOLD, 300, 300);
        }
    }
    slab(117, 99, 86, 23, VOID, 0, 0);
    slab(159, 0, 3, 12, STEEL, out ? 60 : 200, out ? 60 : 200);
}

static void trim_spire(void)
{
    static const uint8_t red[2] = { C_LRED, C_RED };

    gfx_text_big(121, 103, "23:41", 2, red, 2);
}

static void move_spire(uint32_t clock, int out)
{
    int i, y, flash = (int)(clock % 260), x = 40 + (int)(clock / 260) * 97 % 240;

    if (flash < 9 && (flash < 3 || flash > 5) && !out) {     /* lightning */
        for (y = 0; y < 76; ++y) {
            int bend = (cloud(y, (int)(clock / 260), 9, 3) - 128) / 7;

            if (stuff[y][x + bend > 0 && x + bend < CUT_W ? x + bend : 0] ==
                SKY) {
                gfx_rect(x + bend, y, 2, 1, C_WHITE);
            }
        }
    }
    if (out) {
        gfx_rect(160, 1, 1, 2, clock / 50 % 2 ? C_RED : C_BLACK);
        smoke(160, 8, 8, 6, 6, clock, C_MGREY, C_DGREY);
        return;
    }
    if (clock / 30 % 2) {
        gfx_rect(153, 103, 14, 16, C_BLACK);         /* the colon */
    }
    for (i = 0; i < 6; ++i) {                /* it is charging */
        int half;

        y = CUT_H - (int)(clock + (uint32_t)i * 23) % 138;
        half = 4 + (y - 8) * (y + 60) * 76 / (136 * 196);
        if (y > 12 && y < CUT_H && (y < 98 || y > 120)) {
            gfx_rect(160 - half / 3, y, half * 2 / 3, 1, C_CYAN);
        }
    }
    for (y = 0; y < 8; ++y) {
        gfx_rect(160 - (8 - y) * 2, y, (8 - y) * 4, 1,
                 (clock / 4 + (uint32_t)y) % 3 ? C_CYAN : C_WHITE);
    }
    rain(clock, 60, CUT_H, C_LBLUE, C_DGREY);
}

/* Four of them, and the doors. */
static void paint_crew(void)
{
    int i, k;

    blank(STEEL, 16, 40);
    for (i = 0; i < 9; ++i) {                /* the foot of the Spire */
        slab(i * 40 - 6, 0, 26, 104, STEEL, 40, 66);
        slab(i * 40 - 6, 0, 1, 104, STEEL, 120, 120);
        slab(i * 40 + 20, 0, 1, 104, STEEL, 8, 8);
    }
    slab(0, 30, CUT_W, 3, STEEL, 110, 50);
    slab(84, 14, 152, 90, STEEL, 110, 60);
    slab(90, 34, 140, 70, GOLD, 210, 280);
    slab(90, 18, 140, 14, VOID, 0, 0);
    for (i = 1; i < 6; ++i) {
        slab(90 + i * 140 / 6, 34, 2, 70, WOOD, 90, 90);
    }
    slab(90, 58, 140, 1, WOOD, 100, 100);
    slab(0, 104, CUT_W, 40, DUSK, 14, 30);
    light(160, 104, 190, 50, 50, ALL);
    for (k = 104; k < CUT_H; ++k) {          /* light on the wet stone */
        for (i = 0; i < CUT_W; ++i) {
            int half = 72 + (k - 104) * 2, d = i < 160 ? 160 - i : i - 160;

            if (d < half) {
                dab(i, k, GOLD, 190 - (k - 104) * 2 - d / 2 +
                                    (cloud(i, k * 5, 14, 9) - 128) / 2);
            }
        }
    }
    for (i = 0; i < 4; ++i) {                /* from behind, and not hurrying */
        static const int16_t at[4][3] = {
            { 88, 138, 15 }, { 136, 130, 11 }, { 186, 134, 12 }, { 236, 138, 12 }
        };
        int x = at[i][0], y = at[i][1], w = at[i][2];

        limb(x - w / 2, y - 34, w / 3 + 2, x - w / 2 - 3, y, 3, VOID, 0, 0);
        limb(x + w / 2, y - 34, w / 3 + 2, x + w / 2 + 2, y - 2, 3, VOID, 0, 0);
        limb(x, y - 62, w - 2, x, y - 40, w * 3 / 4, VOID, 0, 0);
        limb(x - w, y - 66, 5, x - w - 4, y - 44, 4, VOID, 0, 0);
        limb(x + w, y - 66, 5, x + w + 4, y - 44, 4, VOID, 0, 0);
        slab(x - 3, y - 80, 7, 8, VOID, 0, 0);
        oval(x, y - 86, 7, 9, VOID, 0);
        for (k = 0; k < 24; ++k) {           /* what they throw behind them */
            slab(x - w / 2 - 3 - k / 6, y + k, 7, 1, VOID, 0, 0);
            slab(x + w / 2 - 2 + k / 6, y + k, 7, 1, VOID, 0, 0);
        }
    }
    limb(104, 92, 5, 62, 106, 4, VOID, 0, 0);    /* a cannon, held low */
    limb(60, 106, 6, 54, 108, 6, VOID, 0, 0);
    SHAPE(VOID, 0, 130, 46, 133, 34, 136, 40, 139, 32, 142, 46);     /* a crest */
    line(126, 92, 162, 44, VOID, 0);         /* a blade across the back */
    line(127, 93, 163, 45, VOID, 0);
    line(128, 94, 164, 46, VOID, 0);
    line(150, 54, 160, 62, VOID, 0);
    limb(200, 88, 2, 210, 48, 1, VOID, 0, 0);    /* a long rifle, upright */
    slab(198, 78, 8, 12, VOID, 0, 0);
    slab(178, 42, 16, 4, VOID, 0, 0);        /* and a cap */
    slab(226, 66, 20, 26, VOID, 0, 0);       /* one with a pack */
    slab(243, 46, 1, 22, VOID, 0, 0);
}

static void trim_crew(void)
{
    gfx_text(124, 21, "OMNI-BANK", C_YELLOW);
}

static void move_crew(uint32_t clock)
{
    int i;

    for (i = 0; i < 3; ++i) {                /* somebody in there has noticed */
        int x = 98 + i * 50 + (int)(clock / (uint32_t)(3 + i) % 30);

        gfx_rect(x, 84 - i % 2 * 4, 4, 20 + i % 2 * 4, C_ORANGE);
        gfx_rect(x, 80 - i % 2 * 4, 4, 4, C_ORANGE);
    }
    for (i = 34; i < CUT_H; ++i) {       /* behind whoever is in front */
        int x;

        for (x = 90; x < 230; ++x) {
            if (stuff[i][x] == VOID) {
                gfx_fb[i][x] = C_BLACK;
            }
        }
    }
    gfx_rect(243, 45, 1, 2, clock / 25 % 2 ? C_LRED : C_RED);
    rain(clock, 80, CUT_H, C_LBLUE, C_DGREY);
}

/* Out past the smog. */
static void paint_freighter(void)
{
    int i, j;

    blank(SKY, 90, 300);
    weather(0, 0, CUT_W, 84, SKY, 44, 90, 10);
    light(206, 78, 150, 70, 90, SKY);
    oval(206, 70, 17, 17, GOLD, 320);
    /* What she is leaving. */
    for (i = 0; i < 12; ++i) {
        int h = 7 + (int)hash(i, 6) / 20;

        slab(4 + i * 9, 84 - h, 8, h, WRAP, 70, 90);
    }
    for (i = 0; i < 3; ++i) {
        slab(24 + i * 26, 58 + i % 2 * 6, 5, 26, WRAP, 60, 80);
    }
    light(56, 66, 90, 22, -50, SKY);
    slab(0, 84, CUT_W, 60, DUSK, 130, 40);
    light(206, 84, 60, 50, 110, DUSK);
    for (i = 0; i < 80; ++i) {
        int y = 85 + (int)hash(i, 1) * 36 / 256;

        slab((int)hash(i, 2) * 5 / 4, y, 5 + (y - 84) / 3, 1, DUSK,
             80 + (int)hash(i, 3) / 3, 100);
    }
    /* The deck, the rail, and a boat on its davit. */
    SHAPE(WALL, 84, 0, 124, 320, 112, 320, 144, 0, 144);
    for (i = 0; i < 6; ++i) {
        crease(0, 128 + i * 5, 320, 116 + i * 6, -44);
    }
    light(216, 124, 90, 30, 70, WALL);
    for (i = 0; i < 3; ++i) {
        limb(0, 92 + i * 11, 1, 320, 78 + i * 11, 1, PAPER, 150, 50);
    }
    for (i = 0; i < 7; ++i) {
        limb(18 + i * 50, 90 - i * 2, 1, 18 + i * 50, 124 - i * 2, 2, PAPER, 130,
             60);
    }
    SHAPE(HIDE, 120, 0, 60, 46, 64, 40, 80, 30, 88, 0, 88);
    SHAPE(PAPER, 200, 0, 56, 48, 60, 46, 65, 0, 61);
    limb(58, 126, 3, 58, 56, 3, STEEL, 90, 40);
    limb(58, 56, 3, 30, 44, 2, STEEL, 90, 40);
    line(30, 44, 30, 58, VOID, 0);

    /* Her, at the rail, the sun in front of her. */
    SHAPE(VOID, 0, 142, 144, 146, 116, 144, 92, 150, 82, 160, 78, 172, 79, 180, 86,
          182, 98, 178, 116, 184, 144);
    SHAPE(HIDE, 70, 146, 144, 149, 116, 148, 94, 153, 84, 161, 81, 171, 82, 177, 88,
          179, 98, 175, 116, 180, 144);
    light(176, 100, 10, 44, 150, HIDE);
    for (i = 0; i < 5; ++i) {
        crease(154 + i * 4, 92, 150 + i * 6, 142, -40);
    }
    slab(158, 72, 9, 10, SKIN, 90, 70);
    oval(163, 62, 10, 12, SKIN, 110);
    light(172, 62, 8, 12, 110, SKIN);
    SHAPE(HAIR, 30, 153, 76, 148, 66, 149, 54, 156, 46, 166, 46, 172, 52, 168, 58,
          168, 70, 162, 78);
    SHAPE(HAIR, 44, 156, 48, 144, 49, 133, 54, 122, 52, 113, 55, 124, 58, 134, 60,
          122, 65, 117, 70, 130, 67, 142, 67, 133, 74, 130, 79, 144, 74, 156, 74);
    for (i = 0; i < 5; ++i) {                /* it has come loose */
        crease(154, 52 + i * 4, 128 + i % 2 * 6, 55 + i * 4, i & 1 ? 70 : -40);
    }
    limb(178, 90, 5, 192, 104, 4, HIDE, 130, 60);
    limb(192, 104, 4, 206, 92, 3, HIDE, 160, 50);
    limb(206, 91, 3, 211, 88, 2, SKIN, 200, 40);
    /* The other arm is down, and so is the mask. */
    limb(148, 90, 5, 136, 106, 4, HIDE, 70, 40);
    limb(136, 106, 3, 130, 116, 3, SKIN, 120, 30);
    line(130, 117, 124, 126, VOID, 0);
    line(132, 117, 132, 126, VOID, 0);
    oval(128, 130, 7, 6, STEEL, 130);
    oval(126, 131, 3, 3, STEEL, 40);
    oval(132, 133, 3, 3, STEEL, 60);
    for (j = 0; j < 3; ++j) {
        dab(125 + j, 131, VOID, 0);
    }
}

static void move_freighter(uint32_t clock)
{
    int i, x, y;

    for (i = 0; i < 46; ++i) {               /* the sun, all the way to her */
        y = 86 + i % 23;
        x = 206 + ((int)hash(i, 4) - 128) * (y - 70) / 90;
        if ((clock / 9 + (uint32_t)i * 7) % 5 < 3 && stuff[y][x] == DUSK) {
            gfx_rect(x, y, 3 + i % 4, 1, i % 3 ? C_YELLOW : C_WHITE);
        }
    }
    for (i = 0; i < 7; ++i) {                /* her hair */
        int sway = (cloud(i, (int)clock, 3, 24) - 128) / 22;

        x = 126 - i % 3 * 6;
        gfx_rect(x, 53 + i * 4 + sway, 6, 1, C_DGREY);
        gfx_rect(x - 5, 53 + i * 4 + sway * 2, 5, 1, C_DGREY);
    }
    for (i = 0; i < 4; ++i) {                /* gulls, real ones */
        int up = (int)(clock / 12 + (uint32_t)i * 3) % 4 < 2;

        x = 250 + i * 17 - (int)(clock / 6 % 200) / 4;
        y = 20 + i * 9 % 23 + cloud(i * 9, (int)clock / 4, 5, 30) / 30;
        gfx_rect(x - 1, y, 3, 1, C_WHITE);
        gfx_rect(x - 4, y - up, 3, 1, C_WHITE);
        gfx_rect(x + 2, y - up, 3, 1, C_WHITE);
    }
    smoke(78, 58, 26, 9, 16, clock / 2, C_MGREY, C_DGREY);
}


/* --- which ----------------------------------------------------------------- */

static void paint(uint8_t shot)
{
    blank(VOID, 0, 0);
    switch (shot) {
    case SHOT_CITY:      paint_city(0); break;
    case SHOT_VAN:       paint_van(); break;
    case SHOT_DECK:      paint_deck(); break;
    case SHOT_GHOST:     paint_ghost(); break;
    case SHOT_BAR:       paint_bar(); break;
    case SHOT_BOOTH:     paint_booth(1); break;
    case SHOT_BOOTH_TWO: paint_booth(2); break;
    case SHOT_VEX:       paint_vex(0); break;
    case SHOT_VEX_DOWN:  paint_vex(1); break;
    case SHOT_HAND:      paint_hand(); break;
    case SHOT_STACKS:    paint_stacks(); break;
    case SHOT_PIER:      paint_pier(1); break;
    case SHOT_TAPE:      paint_tape(); break;
    case SHOT_FIRE:      paint_fire(); break;
    case SHOT_CLINIC:      paint_clinic(ON_PATIENT); break;
    case SHOT_CLINIC_TEA:  paint_clinic(ON_TEA); break;
    case SHOT_CLINIC_CASE: paint_clinic(ON_CASE); break;
    case SHOT_CLINIC_OPEN: paint_clinic(ON_MORNING); break;
    case SHOT_ZERA:      paint_zera(0); break;
    case SHOT_ZERA_DOWN: paint_zera(1); break;
    case SHOT_RACKS:     paint_racks(0); break;
    case SHOT_RACKS_OUT: paint_racks(1); break;
    case SHOT_CASE_SHUT: paint_case(0); break;
    case SHOT_CASE_OPEN: paint_case(1); break;
    case SHOT_THORNE:    paint_thorne(); break;
    case SHOT_TIDE:      paint_pier(0); tide_people(); break;
    case SHOT_BOX:       paint_box(); break;
    case SHOT_ZERO:
    case SHOT_ZERO_DEAD:
    case SHOT_FACES:     paint_sets(); break;
    case SHOT_CROWD:     paint_crowd(); break;
    case SHOT_VANCE:     paint_vance(); break;
    case SHOT_VAULT:     paint_vault(); break;
    case SHOT_VANE:
    case SHOT_VANE_GONE: paint_vane(); break;
    case SHOT_THREE:     paint_three(); break;
    case SHOT_SPIRE:     paint_spire(0); break;
    case SHOT_SPIRE_OUT: paint_spire(1); break;
    case SHOT_CREW:      paint_crew(); break;
    case SHOT_DAWN:      paint_city(1); break;
    case SHOT_FREIGHTER: paint_freighter(); break;
    default:             paint_sato(); break;
    }
    develop();
    switch (shot) {
    case SHOT_CITY:      trim_city(0); break;
    case SHOT_VAN:       trim_van(); break;
    case SHOT_DECK:      trim_deck(); break;
    case SHOT_BAR:       trim_bar(); break;
    case SHOT_BOOTH:
    case SHOT_BOOTH_TWO: trim_booth(); break;
    case SHOT_TAPE:      trim_tape(); break;
    case SHOT_TIDE:
    case SHOT_PIER:      trim_pier(); break;
    case SHOT_CLINIC:    trim_clinic(ON_PATIENT); break;
    case SHOT_CLINIC_TEA:
    case SHOT_CLINIC_CASE: trim_clinic(ON_CASE); break;
    case SHOT_CASE_SHUT: trim_case(0); break;
    case SHOT_CASE_OPEN: trim_case(1); break;
    case SHOT_BOX:       trim_box(); break;
    case SHOT_SPIRE:     trim_spire(); break;
    case SHOT_CREW:      trim_crew(); break;
    case SHOT_DAWN:      trim_city(1); break;
    default:             break;
    }
}

void cut_picture(uint8_t shot, const char *handle, uint32_t clock)
{
    static int ready;                        /* 1 + the one in still[] */

    if (ready != shot + 1) {
        paint(shot);
        memcpy(still, gfx_fb, sizeof still);
        ready = shot + 1;
    }
    memcpy(gfx_fb, still, sizeof still);
    switch (shot) {
    case SHOT_CITY:      move_city(clock, 0); break;
    case SHOT_VAN:       move_van(clock); break;
    case SHOT_DECK:      move_deck(clock); break;
    case SHOT_GHOST:     move_ghost(handle, clock); break;
    case SHOT_BAR:       move_bar(clock); break;
    case SHOT_BOOTH:
    case SHOT_BOOTH_TWO: move_booth(clock); break;
    case SHOT_VEX:       move_vex(clock, 0); break;
    case SHOT_VEX_DOWN:  move_vex(clock, 1); break;
    case SHOT_HAND:      move_hand(clock); break;
    case SHOT_STACKS:    move_stacks(clock); break;
    case SHOT_PIER:      move_pier(clock); break;
    case SHOT_TAPE:      move_tape(clock); break;
    case SHOT_FIRE:      move_fire(clock); break;
    case SHOT_CLINIC:      move_clinic(clock, ON_PATIENT); break;
    case SHOT_CLINIC_TEA:  move_clinic(clock, ON_TEA); break;
    case SHOT_CLINIC_CASE: move_clinic(clock, ON_CASE); break;
    case SHOT_CLINIC_OPEN: move_clinic(clock, ON_MORNING); break;
    case SHOT_ZERA:      move_zera(clock, 0); break;
    case SHOT_ZERA_DOWN: move_zera(clock, 1); break;
    case SHOT_RACKS:     move_racks(clock, 0); break;
    case SHOT_RACKS_OUT: move_racks(clock, 1); break;
    case SHOT_CASE_SHUT: move_case(clock, 0); break;
    case SHOT_CASE_OPEN: move_case(clock, 1); break;
    case SHOT_THORNE:    move_thorne(clock); break;
    case SHOT_TIDE:      move_pier(clock); move_tide(clock); break;
    case SHOT_BOX:       move_box(clock); break;
    case SHOT_ZERO:      move_sets(clock, SEES_HOOD); break;
    case SHOT_ZERO_DEAD: move_sets(clock, SEES_SNOW); break;
    case SHOT_FACES:     move_sets(clock, SEES_THEM); break;
    case SHOT_CROWD:     move_crowd(clock); break;
    case SHOT_VANCE:     move_vance(clock); break;
    case SHOT_VAULT:     move_vault(clock); break;
    case SHOT_VANE:      move_vane(clock, 0); break;
    case SHOT_VANE_GONE: move_vane(clock, 1); break;
    case SHOT_THREE:     move_three(clock); break;
    case SHOT_SPIRE:     move_spire(clock, 0); break;
    case SHOT_SPIRE_OUT: move_spire(clock, 1); break;
    case SHOT_CREW:      move_crew(clock); break;
    case SHOT_DAWN:      move_city(clock, 1); break;
    case SHOT_FREIGHTER: move_freighter(clock); break;
    default:             move_sato(clock); break;
    }
}

#endif
