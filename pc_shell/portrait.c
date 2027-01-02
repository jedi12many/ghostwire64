/* Faces made of parts. See portrait.h. */
#include "portrait.h"

#include <stdint.h>
#include <string.h>

#include "campaign.h"
#include "gfx.h"
#include "hud.h"
#ifdef GW_C64
#include "shell64.h"
#endif

#define W PORTRAIT_SIZE
/* The backdrop while the figure is drawn: none of the sixteen colours, so
 * the outline can tell it from anything worn. */
#define SKY 16
#define EDGE 17                 /* sky that touches the figure            */

enum { HEAD_OVAL, HEAD_SQUARE, HEAD_SLIM, HEAD_BROAD };
enum { SKIN_PALE, SKIN_FAIR, SKIN_TAN, SKIN_DEEP };
enum {
    HAIR_BALD, HAIR_BUZZ, HAIR_CROP, HAIR_SLICK, HAIR_MOHAWK, HAIR_LONG,
    HAIR_BOB, HAIR_DREADS, HAIR_AFRO, HAIR_SPIKES, HAIR_TAIL, HAIR_SWOOP,
    HAIR_KNOT
};
enum { HC_BLACK, HC_BROWN, HC_BLOND, HC_RED, HC_WHITE, HC_CYAN, HC_PURPLE,
       HC_GREEN };
enum { EYE_PLAIN, EYE_NARROW, EYE_WIDE, EYE_TIRED, EYE_CHROME };
enum { MOUTH_FLAT, MOUTH_SMIRK, MOUTH_GRIN, MOUTH_FROWN, MOUTH_LIPS,
       MOUTH_BEARD, MOUTH_STUBBLE, MOUTH_GOATEE, MOUTH_TACHE };

/* Extra marks. */
#define X_SCAR     0x001
#define X_TATTOO   0x002
#define X_RING     0x004     /* nose ring                                  */
#define X_PLATE    0x008     /* chrome jaw                                 */
#define X_GLASSES  0x010
#define X_PATCH    0x020     /* eyepatch                                   */
#define X_SHADES   0x040
#define X_SMOKE    0x080     /* cigarette                                  */
#define X_CAP      0x100     /* drivers' headgear                          */
#define X_BEANIE   0x200
#define X_PHONES   0x400

typedef struct {
    const char *name;
    uint8_t head, skin, hair, color, eyes, mouth;
    uint16_t extra;
} Look;

static const Look looks[] = {
    /* The crew. */
    { "HOLLIS", HEAD_SLIM,   SKIN_FAIR, HAIR_SLICK,  HC_WHITE,  EYE_TIRED,
      MOUTH_FLAT,    X_GLASSES },
    { "TANK",   HEAD_BROAD,  SKIN_DEEP, HAIR_BALD,   HC_BLACK,  EYE_PLAIN,
      MOUTH_GRIN,    0 },
    { "ECHO",   HEAD_OVAL,   SKIN_PALE, HAIR_BOB,    HC_CYAN,   EYE_WIDE,
      MOUTH_LIPS,    X_RING },
    { "MARLOW", HEAD_BROAD,  SKIN_FAIR, HAIR_CROP,   HC_BROWN,  EYE_NARROW,
      MOUTH_BEARD,   0 },
    { "PIKE",   HEAD_SLIM,   SKIN_TAN,  HAIR_MOHAWK, HC_RED,    EYE_NARROW,
      MOUTH_SMIRK,   X_TATTOO },
    { "SIERRA", HEAD_SQUARE, SKIN_TAN,  HAIR_TAIL,   HC_BLACK,  EYE_PLAIN,
      MOUTH_FLAT,    X_SCAR },
    { "DUSK",   HEAD_OVAL,   SKIN_DEEP, HAIR_DREADS, HC_PURPLE, EYE_TIRED,
      MOUTH_FLAT,    0 },
    { "FENN",   HEAD_SQUARE, SKIN_FAIR, HAIR_SPIKES, HC_BLOND,  EYE_PLAIN,
      MOUTH_STUBBLE, X_SCAR },
    { "GRAU",   HEAD_SLIM,   SKIN_TAN,  HAIR_KNOT,   HC_WHITE,  EYE_CHROME,
      MOUTH_FROWN,   0 },
    { "IVY",    HEAD_SQUARE, SKIN_FAIR, HAIR_SWOOP,  HC_GREEN,  EYE_NARROW,
      MOUTH_SMIRK,   X_RING },
    { "KOJI",   HEAD_OVAL,   SKIN_TAN,  HAIR_SWOOP,  HC_BLACK,  EYE_NARROW,
      MOUTH_FLAT,    0 },
    { "LARK",   HEAD_OVAL,   SKIN_FAIR, HAIR_LONG,   HC_RED,    EYE_PLAIN,
      MOUTH_GRIN,    0 },
    { "MASON",  HEAD_SQUARE, SKIN_DEEP, HAIR_BUZZ,   HC_BLACK,  EYE_PLAIN,
      MOUTH_GOATEE,  X_GLASSES },
    { "ORLA",   HEAD_BROAD,  SKIN_FAIR, HAIR_BUZZ,   HC_BLOND,  EYE_NARROW,
      MOUTH_FROWN,   X_PLATE },
    { "QUILL",  HEAD_SLIM,   SKIN_DEEP, HAIR_AFRO,   HC_BLACK,  EYE_WIDE,
      MOUTH_SMIRK,   0 },
    { "ROOK",   HEAD_SQUARE, SKIN_PALE, HAIR_CROP,   HC_BLACK,  EYE_CHROME,
      MOUTH_STUBBLE, 0 },
    { "MOTH",    HEAD_SLIM,   SKIN_PALE, HAIR_BOB,    HC_BLACK,  EYE_TIRED,
      MOUTH_FLAT,    0 },
    { "JUNO",    HEAD_OVAL,   SKIN_DEEP, HAIR_KNOT,   HC_BLOND,  EYE_WIDE,
      MOUTH_GRIN,    X_TATTOO },
    { "BRAK",    HEAD_BROAD,  SKIN_TAN,  HAIR_MOHAWK, HC_BLACK,  EYE_NARROW,
      MOUTH_GOATEE,  X_SCAR },
    { "KESTREL", HEAD_SLIM,   SKIN_TAN,  HAIR_SPIKES, HC_WHITE,  EYE_CHROME,
      MOUTH_SMIRK,   0 },
    { "OKADA",   HEAD_SQUARE, SKIN_FAIR, HAIR_SLICK,  HC_BLACK,  EYE_NARROW,
      MOUTH_TACHE,   X_GLASSES },
    { "SABLE",   HEAD_OVAL,   SKIN_DEEP, HAIR_LONG,   HC_WHITE,  EYE_NARROW,
      MOUTH_LIPS,    0 },
    { "RIVET",   HEAD_BROAD,  SKIN_PALE, HAIR_BUZZ,   HC_RED,    EYE_PLAIN,
      MOUTH_STUBBLE, X_PLATE },
    { "NYX",     HEAD_SLIM,   SKIN_FAIR, HAIR_SWOOP,  HC_PURPLE, EYE_WIDE,
      MOUTH_LIPS,    X_RING },
    /* The drivers. */
    { "PIP",    HEAD_OVAL,   SKIN_FAIR, HAIR_CROP,   HC_BROWN,  EYE_WIDE,
      MOUTH_GRIN,    X_CAP },
    { "TICK",   HEAD_SLIM,   SKIN_PALE, HAIR_SPIKES, HC_GREEN,  EYE_WIDE,
      MOUTH_FLAT,    X_PHONES },
    { "WREN",   HEAD_OVAL,   SKIN_TAN,  HAIR_BOB,    HC_BROWN,  EYE_PLAIN,
      MOUTH_SMIRK,   X_CAP },
    { "DEX",    HEAD_SQUARE, SKIN_DEEP, HAIR_CROP,   HC_BLACK,  EYE_PLAIN,
      MOUTH_SMIRK,   X_SHADES },
    { "OTTO",   HEAD_BROAD,  SKIN_FAIR, HAIR_BALD,   HC_WHITE,  EYE_TIRED,
      MOUTH_TACHE,   X_GLASSES },
    { "RUE",    HEAD_SLIM,   SKIN_DEEP, HAIR_KNOT,   HC_RED,    EYE_NARROW,
      MOUTH_LIPS,    X_RING },
    { "BISHOP", HEAD_SQUARE, SKIN_PALE, HAIR_SLICK,  HC_BLACK,  EYE_NARROW,
      MOUTH_FLAT,    X_PATCH },
    { "NIKO",   HEAD_OVAL,   SKIN_TAN,  HAIR_LONG,   HC_BLACK,  EYE_TIRED,
      MOUTH_STUBBLE, X_SMOKE },
    { "GIZMO",  HEAD_BROAD,  SKIN_TAN,  HAIR_AFRO,   HC_BROWN,  EYE_WIDE,
      MOUTH_GRIN,    X_GLASSES },
    { "VANCE",  HEAD_SQUARE, SKIN_FAIR, HAIR_SLICK,  HC_BLOND,  EYE_NARROW,
      MOUTH_SMIRK,   X_SHADES },
    { "ZIP",    HEAD_SLIM,   SKIN_FAIR, HAIR_MOHAWK, HC_CYAN,   EYE_WIDE,
      MOUTH_GRIN,    0 },
    { "BOOKER", HEAD_BROAD,  SKIN_DEEP, HAIR_BALD,   HC_WHITE,  EYE_TIRED,
      MOUTH_BEARD,   X_BEANIE },
    { "LUZ",    HEAD_OVAL,   SKIN_TAN,  HAIR_TAIL,   HC_PURPLE, EYE_PLAIN,
      MOUTH_LIPS,    X_PHONES },
};

/* Half the width of the face, row by row from y = TOP. */
#define TOP   6
#define ROWS 19
static const uint8_t shape[4][ROWS] = {
    { 4, 5, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6, 5, 4, 3, 2 },
    { 5, 6, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 5, 3 },
    { 4, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 5, 5, 5, 4, 3, 2, 2 },
    { 5, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 7, 6, 5, 4 },
};

static const uint8_t skin_of[4][2] = {   /* lit side, shaded side */
    { C_LGREY, C_MGREY }, { C_LRED, C_ORANGE },
    { C_ORANGE, C_BROWN }, { C_BROWN, C_DGREY }
};
static const uint8_t hair_of[8][2] = {   /* body, highlight */
    { C_BLACK, C_DGREY }, { C_BROWN, C_ORANGE }, { C_YELLOW, C_WHITE },
    { C_RED, C_LRED }, { C_LGREY, C_WHITE }, { C_CYAN, C_WHITE },
    { C_PURPLE, C_LBLUE }, { C_GREEN, C_LGREEN }
};

static uint8_t art[W][W];

static void put(int x, int y, int color)
{
    if (x >= 0 && x < W && y >= 0 && y < W) {
        art[y][x] = (uint8_t)color;
    }
}

static void box(int x, int y, int w, int h, int color)
{
    int i, j;

    for (j = 0; j < h; ++j) {
        for (i = 0; i < w; ++i) {
            put(x + i, y + j, color);
        }
    }
}

/* Every other pixel: shaved heads and stubble. */
static void speckle(int x, int y, int w, int h, int color)
{
    int i, j;

    for (j = y; j < y + h; ++j) {
        for (i = x; i < x + w; ++i) {
            if ((i + j) & 1) {
                put(i, j, color);
            }
        }
    }
}

static void oval(int cx, int cy, int rx, int ry, int color)
{
    int x, y;

    for (y = -ry; y <= ry; ++y) {
        for (x = -rx; x < rx; ++x) {
            /* Measured from between the two middle columns. */
            int dx = 2 * x + 1;

            if (dx * dx * ry * ry + 4 * y * y * rx * rx <=
                4 * rx * rx * ry * ry) {
                put(cx + x, cy + y, color);
            }
        }
    }
}

static int half_at(const Look *l, int y)
{
    int i = y - TOP;

    return i >= 0 && i < ROWS ? shape[l->head][i] : 0;
}

/* The hair that hangs behind the head and shoulders. */
static void hair_behind(const Look *l, int c, int hi)
{
    int x;

    switch (l->hair) {
    case HAIR_LONG:
        oval(16, 13, 10, 10, c);
        box(6, 13, 20, 14, c);
        box(8, 9, 2, 12, hi);
        break;
    case HAIR_BOB:
        oval(16, 13, 10, 9, c);
        box(6, 13, 20, 9, c);
        box(8, 10, 2, 9, hi);
        break;
    case HAIR_DREADS:
        oval(16, 11, 10, 8, c);
        for (x = 5; x < 27; x += 3) {
            box(x, 11, 2, x < 8 || x > 22 ? 14 : 10, c);
            put(x, 13 + (x % 5), hi);
            put(x, 19 + (x % 3), hi);
        }
        break;
    case HAIR_AFRO:
        oval(16, 11, 12, 10, c);
        speckle(6, 3, 8, 6, hi);
        break;
    case HAIR_TAIL:
        box(23, 9, 4, 6, c);
        box(24, 14, 4, 9, c);
        box(25, 23, 2, 3, c);
        box(25, 12, 1, 9, hi);
        break;
    default:
        break;
    }
}

/* A cap of hair from y0 down to y1 that follows the skull. */
static void crown(const Look *l, int y0, int y1, int color)
{
    int y;

    for (y = y0; y <= y1; ++y) {
        int hw = half_at(l, y < TOP ? TOP : y) + 1;

        if (y < TOP) {
            hw -= TOP - y;
        }
        box(16 - hw, y, hw * 2, 1, color);
    }
}

static void hair_front(const Look *l, int c, int hi, int shade)
{
    int x, hw = half_at(l, 12);

    switch (l->hair) {
    case HAIR_BALD:
        box(12, 7, 3, 1, C_WHITE);          /* the shine */
        put(11, 8, C_WHITE);
        break;
    case HAIR_BUZZ:
        speckle(16 - hw, TOP - 1, hw * 2, 5, c == C_BLACK ? C_BLACK : c);
        box(12, TOP - 1, 8, 1, c);
        break;
    case HAIR_CROP:
        crown(l, TOP - 2, TOP + 3, c);
        box(16 - hw, 10, 2, 3, c);
        box(14 + hw, 10, 2, 3, c);
        box(11, TOP - 1, 6, 1, hi);
        break;
    case HAIR_SLICK:
        crown(l, TOP - 2, TOP + 2, c);
        box(15, TOP + 3, 2, 1, c);          /* widow's peak */
        box(16 - hw, 9, 1, 4, c);
        box(15 + hw, 9, 1, 4, c);
        box(10, TOP - 1, 9, 1, hi);
        box(12, TOP + 1, 8, 1, hi);
        break;
    case HAIR_MOHAWK:
        speckle(16 - hw, TOP, hw * 2, 4, shade);
        box(13, 1, 6, TOP + 2, c);
        box(14, 0, 4, 1, c);
        box(15, 2, 1, TOP, hi);
        put(12, 3, c);
        put(19, 5, c);
        break;
    case HAIR_LONG:
        crown(l, TOP - 2, TOP + 2, c);
        box(16 - hw, TOP + 3, 3, 4, c);
        box(13 + hw, TOP + 3, 3, 2, c);
        box(12, TOP - 1, 7, 1, hi);
        break;
    case HAIR_BOB:
        crown(l, TOP - 2, TOP + 4, c);
        box(12, TOP, 8, 1, hi);
        break;
    case HAIR_DREADS:
        crown(l, TOP - 2, TOP + 2, c);
        for (x = 9; x < 23; x += 3) {
            box(x, TOP + 3, 2, 1 + (x % 2), c);
            put(x, TOP - 1, hi);
        }
        break;
    case HAIR_AFRO:
        crown(l, TOP - 2, TOP + 2, c);
        speckle(9, TOP - 2, 9, 3, hi);
        break;
    case HAIR_SPIKES:
        crown(l, TOP - 1, TOP + 3, c);
        for (x = 8; x < 24; x += 4) {
            box(x + 1, 2, 1, 1, c);
            box(x, 3, 3, 2, c);
            put(x + 1, 3, hi);
        }
        box(10, TOP + 4, 2, 2, c);
        break;
    case HAIR_TAIL:
        crown(l, TOP - 2, TOP + 2, c);
        box(16 - hw, TOP + 3, 1, 5, c);
        box(15 + hw, TOP + 3, 1, 3, c);
        box(11, TOP - 1, 8, 1, hi);
        break;
    case HAIR_SWOOP:
        speckle(10 + hw, TOP + 1, 7, 7, shade);      /* shaved side */
        crown(l, TOP - 2, TOP + 1, c);
        for (x = 0; x < 9; ++x) {                    /* over one eye */
            box(16 - hw + x, TOP + 2, 1, 10 - x, c);
        }
        box(11, TOP - 1, 6, 1, hi);
        break;
    case HAIR_KNOT:
        oval(16, 3, 4, 3, c);
        box(14, 1, 3, 1, hi);
        crown(l, TOP - 1, TOP + 2, c);
        break;
    default:
        break;
    }
}

static void face(const Look *l, int c, int skin, int shade)
{
    int x, y;

    /* Neck, with the chin's shadow on it. */
    x = l->head == HEAD_BROAD ? 6 : 4;
    box(16 - x, 21, x * 2, 7, skin);
    box(16 - x, 23, x * 2, 2, shade);
    box(14 + x, 21, 2, 7, shade);

    for (y = TOP; y < TOP + ROWS; ++y) {
        int hw = half_at(l, y);

        box(16 - hw, y, hw * 2, 1, skin);
        box(16 + hw - 2, y, 2, 1, shade);
    }
    x = half_at(l, 14);
    box(15 - x, 13, 1, 4, skin);
    box(16 + x, 13, 1, 4, shade);

    /* Brows, eyes, nose. */
    y = 14;
    box(11, y - 2, 4, 1, c == C_YELLOW || c == C_LGREY ? shade : C_BLACK);
    box(17, y - 2, 4, 1, c == C_YELLOW || c == C_LGREY ? shade : C_BLACK);
    switch (l->eyes) {
    case EYE_NARROW:
        box(11, y, 4, 1, C_BLACK);
        box(17, y, 4, 1, C_BLACK);
        put(12, y, C_WHITE);
        put(18, y, C_WHITE);
        break;
    case EYE_WIDE:
        box(11, y - 1, 4, 3, C_WHITE);
        box(17, y - 1, 4, 3, C_WHITE);
        box(12, y, 2, 2, C_BLACK);
        box(18, y, 2, 2, C_BLACK);
        break;
    default:
        box(11, y, 4, 2, C_WHITE);
        box(17, y, 4, 2, C_WHITE);
        box(12, y, 2, 2, C_BLACK);
        box(18, y, 2, 2, C_BLACK);
        if (l->eyes == EYE_TIRED) {
            box(11, y - 1, 4, 1, shade);
            box(17, y - 1, 4, 1, shade);
            box(12, y + 3, 3, 1, shade);
            box(17, y + 3, 3, 1, shade);
        } else if (l->eyes == EYE_CHROME) {
            box(16, y - 1, 6, 4, C_DGREY);
            box(17, y, 4, 2, C_LRED);
            put(18, y, C_WHITE);
        }
        break;
    }
    box(16, 15, 1, 3, shade);
    box(14, 18, 3, 1, shade);
}

static void mouth(const Look *l, int c, int skin, int shade)
{
    int y = 20, y2;
    int lip = skin == C_BROWN ? C_BLACK : C_DGREY;
    int hw;

    switch (l->mouth) {
    case MOUTH_SMIRK:
        box(13, y + 1, 5, 1, lip);
        box(18, y, 2, 1, lip);
        break;
    case MOUTH_GRIN:
        box(12, y, 8, 1, lip);
        box(13, y + 1, 6, 1, C_WHITE);
        box(13, y + 2, 6, 1, lip);
        break;
    case MOUTH_FROWN:
        box(13, y, 6, 1, lip);
        put(12, y + 1, lip);
        put(19, y + 1, lip);
        break;
    case MOUTH_LIPS:
        box(13, y, 6, 1, C_RED);
        box(14, y + 1, 4, 1, C_LRED);
        break;
    case MOUTH_BEARD:
        for (y2 = y - 2; y2 < TOP + ROWS; ++y2) {
            hw = half_at(l, y2);
            box(16 - hw, y2, hw * 2, 1, c);
        }
        box(16 - 3, TOP + ROWS, 6, 2, c);
        box(14, y - 2, 4, 1, skin);
        box(13, y, 6, 1, lip == C_BLACK ? C_DGREY : C_BLACK);
        break;
    case MOUTH_STUBBLE:
        for (y2 = y - 2; y2 < TOP + ROWS; ++y2) {
            hw = half_at(l, y2);
            speckle(16 - hw, y2, hw * 2, 1, shade);
        }
        box(13, y, 6, 1, C_BLACK);
        break;
    case MOUTH_GOATEE:
        box(12, y - 1, 8, 1, c);
        box(12, y, 1, 4, c);
        box(19, y, 1, 4, c);
        box(13, y + 2, 6, 3, c);
        box(14, y, 4, 1, C_DGREY);
        break;
    case MOUTH_TACHE:
        box(11, y - 1, 10, 2, c);
        box(11, y + 1, 2, 2, c);
        box(19, y + 1, 2, 2, c);
        box(14, y + 2, 4, 1, lip);
        break;
    default:
        box(13, y, 6, 1, lip);
        break;
    }
}

static void marks(const Look *l)
{
    int i, x = half_at(l, 16);

    if (l->extra & X_SCAR) {
        for (i = 0; i < 9; ++i) {
            put(10 + i / 2, 10 + i, i & 1 ? C_WHITE : C_LGREY);
        }
    }
    if (l->extra & X_TATTOO) {
        box(17, 17, 4, 1, C_CYAN);
        box(18, 19, 3, 1, C_CYAN);
        put(21, 16, C_CYAN);
    }
    if (l->extra & X_RING) {
        put(14, 19, C_YELLOW);
        put(13, 18, C_YELLOW);
    }
    if (l->extra & X_PLATE) {
        for (i = 17; i < TOP + ROWS; ++i) {
            int hw = half_at(l, i);

            box(16 + hw - 5, i, 5, 1, C_LGREY);
            put(16 + hw - 1, i, C_MGREY);
        }
        put(16 + x - 5, 18, C_DGREY);
        put(16 + x - 5, 21, C_DGREY);
    }
    if (l->extra & X_GLASSES) {
        for (i = 10; i <= 16; i += 6) {
            box(i, 13, 6, 1, C_LGREY);
            box(i, 16, 6, 1, C_LGREY);
            box(i, 13, 1, 4, C_LGREY);
            box(i + 5, 13, 1, 4, C_LGREY);
        }
    }
    if (l->extra & X_SHADES) {
        box(10, 13, 12, 1, C_BLACK);
        box(10, 14, 5, 3, C_BLACK);
        box(17, 14, 5, 3, C_BLACK);
        put(11, 14, C_LBLUE);
        put(12, 15, C_LBLUE);
        put(18, 14, C_LBLUE);
        put(19, 15, C_LBLUE);
    }
    if (l->extra & X_PATCH) {
        for (i = 0; i < 14; ++i) {
            put(9 + i, 9 + i / 2, C_BLACK);
        }
        box(17, 12, 5, 5, C_BLACK);
        put(18, 13, C_DGREY);
    }
    if (l->extra & X_SMOKE) {
        box(18, 21, 6, 1, C_WHITE);
        put(24, 21, C_ORANGE);
        put(25, 19, C_MGREY);
        put(24, 17, C_MGREY);
        put(25, 15, C_MGREY);
    }
}

static void headgear(const Look *l)
{
    int hw = half_at(l, 10);

    if (l->extra & X_CAP) {
        crown(l, TOP - 3, TOP + 1, C_RED);
        box(16 - hw - 1, TOP + 2, hw * 2 + 6, 2, C_RED);
        box(16 - hw - 1, TOP + 4, hw * 2 + 6, 1, C_DGREY);
        box(14, TOP - 1, 4, 2, C_WHITE);
    }
    if (l->extra & X_BEANIE) {
        crown(l, TOP - 4, TOP + 1, C_GREEN);
        box(16 - hw - 1, TOP + 2, hw * 2 + 2, 2, C_LGREEN);
    }
    if (l->extra & X_PHONES) {
        box(11, TOP - 4, 10, 1, C_DGREY);
        box(9, TOP - 3, 2, 1, C_DGREY);
        box(21, TOP - 3, 2, 1, C_DGREY);
        box(15 - hw, TOP - 2, 1, 8, C_DGREY);
        box(16 + hw, TOP - 2, 1, 8, C_DGREY);
        box(14 - hw, 12, 3, 6, C_ORANGE);
        box(15 + hw, 12, 3, 6, C_ORANGE);
    }
}

/* Shoulders: cloth, trim and whatever the trade hangs on them. */
static void body(const Look *l, int cloth, int trim, int big)
{
    static const uint8_t slope[6] = { 7, 10, 12, 13, 14, 15 };
    int i, hw;

    for (i = 0; i < 6; ++i) {
        hw = slope[i] + (big || l->head == HEAD_BROAD ? 3 : 0);
        hw = hw > 16 ? 16 : hw;
        box(16 - hw, 26 + i, hw * 2, 1, cloth);
        put(16 - hw, 26 + i, trim);
        put(15 + hw, 26 + i, trim);
    }
}

static void trade_clothes(const Look *l, int spec, int skin)
{
    switch (spec) {
    case SPEC_BREACHER:                       /* plate carrier */
        body(l, C_GREEN, C_DGREY, 0);
        box(8, 27, 3, 5, C_DGREY);
        box(21, 27, 3, 5, C_DGREY);
        box(12, 29, 8, 3, C_DGREY);
        box(13, 30, 2, 1, C_MGREY);
        box(17, 30, 2, 1, C_MGREY);
        break;
    case SPEC_TECHIE:                         /* work jacket, patch cable */
        body(l, C_PURPLE, C_LBLUE, 0);
        box(12, 26, 1, 6, C_CYAN);
        box(19, 26, 1, 4, C_CYAN);
        box(19, 30, 3, 1, C_CYAN);
        break;
    case SPEC_HEAVY:                          /* vest over bare shoulders */
        body(l, skin, skin, 1);
        box(7, 27, 6, 5, C_BROWN);
        box(19, 27, 6, 5, C_BROWN);
        box(13, 29, 6, 3, C_DGREY);
        box(7, 27, 1, 5, C_ORANGE);
        box(24, 27, 1, 5, C_ORANGE);
        break;
    case SPEC_MEDIC:                          /* field whites */
        body(l, C_LGREY, C_WHITE, 0);
        box(13, 26, 6, 2, C_DGREY);
        box(21, 28, 2, 4, C_RED);
        box(20, 29, 4, 2, C_RED);
        break;
    default:                                  /* a suit that fits */
        body(l, C_BLUE, C_LBLUE, 0);
        box(13, 26, 6, 2, C_WHITE);
        box(14, 28, 4, 2, C_WHITE);
        box(15, 26, 2, 6, C_RED);
        break;
    }
}

static void trade_gear(const Look *l, int spec)
{
    int hw = half_at(l, 12);

    switch (spec) {
    case SPEC_BREACHER:                       /* goggles pushed up */
        box(16 - hw - 1, TOP + 1, hw * 2 + 2, 2, C_DGREY);
        box(10, TOP, 5, 4, C_DGREY);
        box(17, TOP, 5, 4, C_DGREY);
        box(11, TOP + 1, 3, 2, C_ORANGE);
        box(18, TOP + 1, 3, 2, C_ORANGE);
        put(11, TOP + 1, C_YELLOW);
        put(18, TOP + 1, C_YELLOW);
        break;
    case SPEC_TECHIE:                         /* headset and mic */
        box(14 - hw, 12, 3, 6, C_DGREY);
        box(14 - hw, 14, 1, 2, C_LGREEN);
        box(15 - hw, 18, 1, 3, C_DGREY);
        box(16 - hw, 21, 4, 1, C_DGREY);
        box(20 - hw, 21, 2, 2, C_BLACK);
        break;
    case SPEC_MEDIC:                          /* a clip-on lamp */
        box(15 - hw, 9, 3, 3, C_DGREY);
        put(16 - hw, 10, C_WHITE);
        break;
    case SPEC_FACE:                           /* something that shines */
        put(15 - hw, 17, C_YELLOW);
        put(15 - hw, 18, C_YELLOW);
        break;
    default:
        break;
    }
}

/* A black line round the figure, so it stands off the background. */
static void outline(int back)
{
    int x, y;

    for (y = 0; y < W; ++y) {
        for (x = 0; x < W; ++x) {
            if (art[y][x] == SKY &&
                ((x > 0 && art[y][x - 1] < SKY) ||
                 (x < W - 1 && art[y][x + 1] < SKY) ||
                 (y > 0 && art[y - 1][x] < SKY) ||
                 (y < W - 1 && art[y + 1][x] < SKY))) {
                art[y][x] = EDGE;
            }
        }
    }
    for (y = 0; y < W; ++y) {
        for (x = 0; x < W; ++x) {
            if (art[y][x] == EDGE) {
                art[y][x] = C_BLACK;
            } else if (art[y][x] == SKY) {
                art[y][x] = (uint8_t)back;
            }
        }
    }
}

int portrait_named(const char *name)
{
    size_t i;

    for (i = 0; i < sizeof looks / sizeof looks[0]; ++i) {
        if (!strcmp(looks[i].name, name)) {
            return 1;
        }
    }
    return 0;
}

/* The named look, or one dealt from the name's letters. */
static const Look *look_for(const char *name)
{
    static Look spare;
    unsigned h = 5381;
    size_t i;

    for (i = 0; i < sizeof looks / sizeof looks[0]; ++i) {
        if (!strcmp(looks[i].name, name)) {
            return &looks[i];
        }
    }
    while (*name) {
        h = h * 33 + (unsigned char)*name++;
    }
    spare.name = "";
    spare.head = (uint8_t)(h % 4);
    spare.skin = (uint8_t)((h >> 2) % 4);
    spare.hair = (uint8_t)((h >> 4) % (HAIR_KNOT + 1));
    spare.color = (uint8_t)((h >> 8) % 8);
    spare.eyes = (uint8_t)((h >> 11) % EYE_CHROME);
    spare.mouth = (uint8_t)((h >> 13) % MOUTH_LIPS);
    spare.extra = 0;
    return &spare;
}

static int runner_eyes(const Look *l)
{
    static const uint8_t glow[3] = { C_CYAN, C_LGREEN, C_LRED };

    return glow[(l->head + l->hair) % 3];
}

void portrait_runner(const char *name, uint8_t *eyes, uint8_t *skin)
{
    const Look *l = look_for(name);

    *eyes = (uint8_t)runner_eyes(l);
    *skin = skin_of[l->skin][0];
}

/* The netrunner: a hood, a jack behind the ear and lit eyes. */
static void runner(const Look *l, int skin, int shade)
{
    int c = runner_eyes(l);
    int y, hw;

    body(l, C_DGREY, C_MGREY, 0);
    oval(16, 13, 12, 12, C_DGREY);           /* the hood */
    oval(16, 14, 9, 11, C_BLACK);
    box(5, 14, 22, 12, C_DGREY);
    box(7, 17, 18, 9, C_BLACK);
    face(l, C_BLACK, skin, shade);
    mouth(l, hair_of[l->color][0], skin, shade);
    box(16 - half_at(l, 8), 7, half_at(l, 8) * 2, 4, shade);
    crown(l, TOP - 2, TOP + 1, C_DGREY);
    box(11, 14, 4, 2, c);
    box(17, 14, 4, 2, c);
    put(12, 14, C_WHITE);
    put(18, 14, C_WHITE);
    for (y = 17; y < 27; ++y) {              /* the lead to the deck */
        hw = y < 22 ? 8 : 8 + (y - 21) / 2;
        put(16 + hw, y, c);
    }
    box(23, 15, 2, 3, C_LGREY);
}

/* The fixers, as the story bible draws them: 0 Vex, 1 Mama Zera, 2 Mr. Zero.
 * The figure first; what hangs in the air goes on after the outline. */
static Look fixer_vex = {
    "", HEAD_SQUARE, SKIN_TAN, HAIR_CROP, HC_BLACK, EYE_NARROW, MOUTH_SMIRK, 0
};
static Look fixer_zera = {
    "", HEAD_OVAL, SKIN_DEEP, HAIR_BALD, HC_BLACK, EYE_PLAIN, MOUTH_LIPS, 0
};

#ifdef CAM_SCENES
/* And somebody none of them will work for, as cut_art.c has him. */
static Look boss_sato = {
    "", HEAD_SLIM, SKIN_TAN, HAIR_SLICK, HC_WHITE, EYE_NARROW, MOUTH_FLAT, 0
};

static void sato(void)
{
    const Look *l = &boss_sato;

    body(l, C_DGREY, C_MGREY, 0);
    box(13, 26, 6, 6, C_WHITE);
    box(15, 27, 2, 5, C_RED);
    put(9, 29, C_YELLOW);
    face(l, C_LGREY, C_ORANGE, C_BROWN);
    mouth(l, C_LGREY, C_ORANGE, C_BROWN);
    box(18, 10, 4, 12, C_MGREY);             /* the half he had replaced */
    box(17, 17, 2, 5, C_MGREY);
    box(21, 10, 1, 12, C_DGREY);
    box(17, 10, 1, 7, C_DGREY);
    box(18, 13, 3, 3, C_BLACK);
    put(19, 14, C_LRED);
    box(10, 5, 12, 5, C_LGREY);
    box(9, 7, 2, 6, C_LGREY);
    box(21, 7, 2, 6, C_MGREY);
    box(12, 4, 8, 1, C_WHITE);
    box(11, 6, 8, 1, C_WHITE);
}

static Look boss_thorne = {
    "", HEAD_SLIM, SKIN_PALE, HAIR_BALD, HC_WHITE, EYE_NARROW, MOUTH_FLAT, 0
};
static Look boss_vance = {
    "", HEAD_OVAL, SKIN_FAIR, HAIR_BOB, HC_WHITE, EYE_WIDE, MOUTH_LIPS, 0
};
static Look boss_vane = {
    "", HEAD_SQUARE, SKIN_PALE, HAIR_SLICK, HC_BLACK, EYE_PLAIN, MOUTH_FLAT, 0
};

static void thorne(void)
{
    const Look *l = &boss_thorne;

    body(l, C_LGREY, C_WHITE, 0);
    box(11, 24, 10, 5, C_WHITE);             /* buttoned to the chin */
    box(15, 25, 1, 7, C_MGREY);
    face(l, C_LGREY, C_LGREY, C_MGREY);
    mouth(l, C_LGREY, C_LGREY, C_MGREY);
    box(10, 12, 5, 4, C_GREEN);              /* two lenses, lit from below */
    box(17, 12, 5, 4, C_GREEN);
    box(11, 13, 3, 2, C_LGREEN);
    box(18, 13, 3, 2, C_LGREEN);
    box(15, 13, 2, 1, C_DGREY);
    box(13, 7, 5, 1, C_WHITE);
}

static void vance(void)
{
    const Look *l = &boss_vance;

    hair_behind(l, C_WHITE, C_LGREY);
    body(l, C_PURPLE, C_LRED, 0);
    box(13, 25, 6, 4, C_LRED);
    face(l, C_LGREY, C_LRED, C_ORANGE);
    mouth(l, C_LGREY, C_LRED, C_ORANGE);
    hair_front(l, C_WHITE, C_WHITE, C_LGREY);
    box(11, 12, 4, 1, C_PURPLE);
    box(17, 12, 4, 1, C_PURPLE);
    put(8, 20, C_CYAN);
    put(23, 20, C_CYAN);
}

/* Nobody: a face a set of accounts puts on. */
static void vane(void)
{
    const Look *l = &boss_vane;
    int x, y;

    body(l, C_DGREY, C_MGREY, 0);
    box(13, 26, 6, 6, C_LGREY);
    box(15, 27, 2, 5, C_BLUE);
    face(l, C_DGREY, C_LGREY, C_MGREY);
    mouth(l, C_DGREY, C_LGREY, C_MGREY);
    hair_front(l, C_DGREY, C_MGREY, C_MGREY);
    for (y = 1; y < W; y += 3) {
        for (x = 0; x < W; ++x) {
            if (art[y][x] != SKY) {
                art[y][x] = (x * 7 + y * 5) % 11 < 4 ? C_LGREEN : C_GREEN;
            }
        }
    }
}
#endif

static void fixer_figure(int which)
{
    int x, y;

#ifdef CAM_SCENES
    if (which >= 3) {
        static void (*const boss[4])(void) = { sato, thorne, vance, vane };

        boss[which - 3]();
        return;
    }
#endif
    if (which == 0) {
        const Look *l = &fixer_vex;

        body(l, C_BLUE, C_DGREY, 0);
        box(9, 27, 3, 1, C_LBLUE);               /* the collar catches it  */
        box(12, 26, 8, 2, C_DGREY);
        face(l, C_DGREY, C_ORANGE, C_BROWN);
        mouth(l, C_DGREY, C_ORANGE, C_BROWN);
        box(10, 18, 2, 3, C_BROWN);              /* hollow cheeks          */
        box(20, 18, 2, 3, C_BROWN);
        box(11, 11, 4, 2, C_MGREY);              /* heavy brows            */
        box(17, 11, 4, 2, C_MGREY);
        box(9, 7, 3, 6, C_DGREY);                /* receding, and a mess   */
        box(20, 7, 3, 6, C_DGREY);
        box(11, 5, 10, 2, C_DGREY);
        put(10, 5, C_DGREY);
        put(13, 4, C_DGREY);
        put(14, 3, C_DGREY);
        put(18, 4, C_DGREY);
        put(22, 6, C_DGREY);
        put(8, 9, C_DGREY);
        put(15, 7, C_DGREY);
        box(18, 21, 3, 1, C_LGREY);              /* the cigarette          */
        box(21, 22, 3, 1, C_LGREY);
        put(24, 22, C_LRED);
        return;
    }
    if (which == 1) {
        const Look *l = &fixer_zera;

        body(l, C_WHITE, C_LGREY, 1);
        for (y = 26; y < W; ++y) {               /* scrubs under the coat  */
            box(16 - (31 - y), y, (31 - y) * 2, 1, C_DGREY);
        }
        face(l, C_BLACK, C_BROWN, C_DGREY);
        mouth(l, C_BLACK, C_BROWN, C_DGREY);
        box(12, 10, 8, 1, C_ORANGE);             /* the light on her       */
        box(10, 17, 3, 1, C_ORANGE);
        box(19, 17, 2, 1, C_ORANGE);
        oval(16, 6, 9, 6, C_PURPLE);             /* the headwrap           */
        box(9, 6, 14, 4, C_PURPLE);
        box(9, 5, 14, 1, C_YELLOW);
        box(8, 8, 16, 1, C_YELLOW);
        box(17, 12, 4, 1, C_LGREY);              /* the lens, her left eye */
        box(17, 17, 4, 1, C_LGREY);
        box(16, 13, 1, 4, C_LGREY);
        box(21, 13, 1, 4, C_LGREY);
        put(20, 13, C_CYAN);
        return;
    }
    body(&fixer_vex, C_DGREY, C_BLUE, 1);        /* a hood with nobody in  */
    oval(16, 14, 12, 13, C_DGREY);
    box(5, 15, 22, 12, C_DGREY);
    for (y = 2; y < W; y += 4) {                 /* drawn in scanlines     */
        for (x = 0; x < W; ++x) {
            if (art[y][x] == C_DGREY) {
                art[y][x] = C_BLUE;
            }
            if (y + 1 < W && art[y + 1][x] == C_DGREY) {
                art[y + 1][x] = C_BLUE;
            }
        }
    }
    oval(16, 15, 8, 10, C_BLACK);
}

static void fixer_extras(int which)
{
#ifdef CAM_SCENES
    if (which >= 3) {
        return;
    }
#endif
    /* The waveform where a face should be: heights from the middle row. */
    static const signed char wave[13] = {
        0, 0, -2, 1, -4, 4, -1, 2, -3, 1, 0, 0, 0
    };
    int i, y, a, b;

    if (which == 0) {
        for (y = 0; y < W; ++y) {                /* wood panelling         */
            if (art[y][0] == C_BLACK) {
                art[y][0] = art[y][1] = art[y][2] = C_BROWN;
            }
        }
        put(24, 19, C_CYAN);                     /* smoke                  */
        put(25, 17, C_CYAN);
    } else if (which == 1) {
        box(27, 2, 1, 3, C_CYAN);                /* the clinic's cross     */
        box(26, 3, 3, 1, C_CYAN);
    } else {
        for (i = 0; i < 12; ++i) {
            a = 15 + wave[i];
            b = 15 + wave[i + 1];
            for (y = a < b ? a : b; y <= (a < b ? b : a); ++y) {
                put(10 + i, y, i % 3 == 2 ? C_LGREEN : C_CYAN);
            }
        }
        box(0, 0, W, 1, C_LBLUE);
        box(0, W - 1, W, 1, C_LBLUE);
        box(0, 0, 1, W, C_LBLUE);
        box(W - 1, 0, 1, W, C_LBLUE);
        put(5, 4, C_WHITE);
        put(26, 6, C_PURPLE);
        put(28, 17, C_WHITE);
        put(3, 20, C_PURPLE);
    }
}

/* Cyberware at work is lit, which tells it from a face that only has metal in
 * it. What stands up behind the shoulder goes on first... */
static void chrome_behind(int chrome)
{
    int i;

    if (chrome & (1 << CYB_BLADES)) {
        for (i = 0; i < 20; ++i) {
            box(28 - i / 7, 10 + i, 2, 1, C_WHITE);
            put(30 - i / 7, 11 + i, C_CYAN);
        }
    }
    if (chrome & (1 << CYB_PORT)) {
        box(3, 9, 1, 18, C_LGREY);
        box(2, 7, 3, 2, C_LGREEN);
    }
}

/* ...and the rest over the face. */
static void chrome_front(const Look *l, int chrome)
{
    int hw = half_at(l, 17), y;

    if (chrome & (1 << CYB_PLATE)) {
        box(16 - hw, 16, 5, 5, C_DGREY);
        box(17 - hw, 17, 3, 3, C_MGREY);
        box(17 - hw, 18, 3, 1, C_CYAN);
    }
    if (chrome & (1 << CYB_WIRE)) {
        for (y = 18; y < 27; ++y) {
            put(y < 23 ? 14 + hw : 19, y, C_CYAN);
        }
        box(19, 22, hw > 5 ? hw - 5 : 1, 1, C_CYAN);
    }
    if (chrome & (1 << CYB_BLOOD)) {
        for (y = 22; y < 28; ++y) {
            put(13 + (y & 1), y, C_LGREEN);
        }
    }
    if (chrome & (1 << CYB_HEART)) {
        box(14, 28, 5, 4, C_LGREY);
        box(15, 29, 3, 2, C_LRED);
        put(16, 29, C_WHITE);
    }
    if (chrome & (1 << CYB_EYES)) {
        box(11, 14, 4, 2, C_CYAN);
        box(17, 14, 4, 2, C_CYAN);
        put(12, 14, C_WHITE);
        put(18, 14, C_WHITE);
    }
}

/* Over the hair, too. */
static void chrome_top(int chrome)
{
    if (chrome & (1 << CYB_CHIP)) {
        box(19, 9, 4, 3, C_LGREY);
        box(20, 10, 2, 1, C_LRED);
    }
}

void portrait_draw(int x, int y, const char *name, int kind, int scale,
                   int frame, int chrome)
{
    static Look worn;
    const Look *l = &worn;
    int skin, shade, hair, hi;
    int spec = campaign_specialty(name);
    /* A backdrop by trade, so the faces read apart at a glance. */
    static const uint8_t wall[SPEC_COUNT] = {
        C_BROWN, C_BLUE, C_DGREY, C_BLUE, C_PURPLE
    };
    int back = kind == FACE_MERC ? wall[spec % SPEC_COUNT]
             : kind == FACE_DRIVER ? C_LBLUE : C_BLUE;

#ifdef GW_C64
    uint32_t key = (uint32_t)kind + 1;

    if (scale == 1) {
        const char *s;

        for (s = name; *s; ++s) {
            key = (key << 5) + key + (uint8_t)*s;
        }
        key = ((key << 5) + key + (uint8_t)chrome) << 1 | !spr_first;
        if (face_recall(key, x + 1, y + 1)) {
            return;
        }
    }
    face_room(art[0], sizeof art, 0);
#endif
    worn = *look_for(name);
    skin = skin_of[l->skin][0];
    shade = skin_of[l->skin][1];
    hair = hair_of[l->color][0];
    hi = hair_of[l->color][1];
    /* Never a backdrop the figure would melt into. */
    if (back == hair || back == skin) {
        back = back == C_DGREY ? C_MGREY : C_DGREY;
    }
    memset(art, SKY, sizeof art);

    if (kind == FACE_FIXER) {
        static const uint8_t room[7] = {
            C_BLACK, C_BLUE, C_BLACK, C_RED, C_GREEN, C_BLUE, C_BLACK
        };
        int which = !strcmp(name, "VEX") ? 0 : !strcmp(name, "ZERA") ? 1 : 2;

#ifdef CAM_SCENES
        {
            static const char *const boss[4] = {
                "SATO", "THORNE", "VANCE", "VANE"
            };
            int i;

            for (i = 0; i < 4; ++i) {
                which = !strcmp(name, boss[i]) ? 3 + i : which;
            }
        }
#endif
        fixer_figure(which);
        outline(room[which]);
        fixer_extras(which);
    } else if (kind == FACE_RUNNER) {
        runner(l, skin, shade);
    } else {
        chrome_behind(chrome);
        hair_behind(l, hair, hi);
        if (kind == FACE_MERC) {
            trade_clothes(l, spec, skin);
        } else {
            body(l, C_DGREY, C_MGREY, 0);    /* the driver's jacket */
            box(12, 26, 8, 2, C_ORANGE);
            box(15, 28, 2, 4, C_LGREY);
        }
        face(l, hair, skin, shade);
        mouth(l, hair, skin, shade);
        marks(l);
        chrome_front(l, chrome);
        hair_front(l, hair, hi, shade);
        if (kind == FACE_MERC) {
            trade_gear(l, spec);
        }
        chrome_top(chrome);
        headgear(l);
    }
    if (kind != FACE_FIXER) {
        outline(back);
    }

#ifdef GW_C64                   /* the picture fills its cells to the edge */
    (void)frame;
#else
    hud_box(x, y, PORTRAIT_BOX(scale), PORTRAIT_BOX(scale), frame);
#endif
    gfx_image(x + 1, y + 1, art[0], W, scale);
#ifdef GW_C64
    face_room(art[0], sizeof art, 1);
    if (scale == 1) {
        face_keep(key, x + 1, y + 1);
    }
#endif
}
