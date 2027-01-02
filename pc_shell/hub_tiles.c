/* The Dead Drop in pictures. See hub_tiles.h. */
#include "hub_tiles.h"

#ifdef MIS_ICONS                             /* a list instead */

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "card.h"
#include "deaddrop.h"
#include "duel_draw.h"
#include "garage.h"
#include "gfx.h"
#include "hud.h"
#include "portrait.h"
#ifdef GW_C64
#include "shell64.h"
#endif

#define TABS_Y   17
#define TABS_H   12
#define TAB_W    52
#define TOP      AT(31, 32)              /* what is on the page, on screen  */
#define WIDE     BJ_PANE_W
#define FOOT_Y   152                     /* the row of keys under it        */
#define FOOT_H   15
#define END      AT(FOOT_Y - 2, FOOT_Y)  /* and where the page ends         */
#define MORE_X   (PANE_X + WIDE - 60)    /* what is below it, beside them   */

/* What a pick looks like. */
enum {
    L_NONE,                  /* not placed yet                              */
    L_KEY,                   /* a small icon and a word                     */
    L_BIG,                   /* a larger one, over the word                 */
    L_FIXER, L_PIN, L_PLACE, L_SHELF, L_GEAR, L_SPARE, L_ITEM, L_SWITCH,
    L_CHOICE, L_COND, L_PERSON, L_MEMBER, L_WORN, L_TRAIT,
    L_DASH, L_RIVAL, L_LOAD
};

/* Side by side, k of n: in step on a PC, and on the C64 where a column of
 * cells starts, which makes some wider than others. */
#ifdef GW_C64
#define ROW(n)               (TOP + (n) * 8)
#define COL_AT(k, n)         ((52 * (k) + (n) - (2 * (k) > (n))) / (2 * (n)))
#define AT_X(k, n, step)     (PANE_X + COL_AT(k, n) * 8)
#define AT_W(k, n, wide)     ((COL_AT((k) + 1, n) - COL_AT(k, n)) * 8 - 1)
#define GAP                  0           /* from one row to the next        */
#else
#define AT_X(k, n, step)     (PANE_X + (k) * (step))
#define AT_W(k, n, wide)     (wide)
#define GAP                  2
#endif

typedef struct {
    int x, y;
    uint8_t w, h, look, hidden;
} Tile;

static Tile tile[MAX_ROWS];
static uint8_t order[MAX_ROWS];          /* the picks, as they are read     */
static int picks;
static int more;                         /* 1 + the first below the page    */
static int steps;                        /* of the plan, on the prep page   */
static uint8_t cut;                      /* some words did not fit          */
#ifdef GW_C64
static uint8_t card_spr;                 /* the sprites its face is using   */
#endif

/* --- where things go ------------------------------------------------------ */

static void put(int i, int look, int x, int y, int w, int h)
{
    if (i < 0) {
        return;
    }
    tile[i].look = (uint8_t)look;
    tile[i].x = x;
    tile[i].y = y;
    tile[i].w = (uint8_t)w;
    tile[i].h = (uint8_t)h;
}

/* The next pick from i on that has no place yet and is one of up to three
 * kinds, or -1. */
static int next_of(const Menu *m, int i, int a, int b, int c)
{
    for (; i < m->n; ++i) {
        int act = m->row[i].act;

        if (!tile[i].look && PICKS(&m->row[i]) &&
            (act == a || act == b || act == c)) {
            return i;
        }
    }
    return -1;
}

/* The pick that leads to a screen. */
static int way_to(const Menu *m, int screen)
{
    int i;

    for (i = 0; i < m->n; ++i) {
        if (m->row[i].act == A_GO && m->row[i].arg == screen &&
            !tile[i].look) {
            return i;
        }
    }
    return -1;
}

/* All of those kinds in rows of so many, scrolled if they go past END. */
static void grid(HubApp *app, const Menu *m, int look, int y, int cols, int h,
                 int a, int b, int c)
{
    int i, n = 0, at = 0, tall = h + AT(2, 1), fit = (END + GAP - y) / tall;
    int sel = app->cursor[app->screen];

    for (i = next_of(m, 0, a, b, c); i >= 0; i = next_of(m, i, a, b, c)) {
        if (i == sel) {
            at = n / cols;
        }
        put(i, look, AT_X(n % cols, cols, WIDE / cols), n / cols * tall,
            AT_W(n % cols, cols, WIDE / cols - 1), h);
        ++n;
    }
    n = (n + cols - 1) / cols;               /* rows of them */
    if (n <= fit) {
        app->scroll = 0;
    } else {
        if (app->scroll > at) {
            app->scroll = (uint8_t)at;
        } else if (at >= app->scroll + fit) {
            app->scroll = (uint8_t)(at - fit + 1);
        }
        if (app->scroll > n - fit) {
            app->scroll = (uint8_t)(n - fit);
        }
    }
    for (i = 0; i < m->n; ++i) {
        if (tile[i].look == look) {
            tile[i].y += y - app->scroll * tall;
            tile[i].hidden = tile[i].y < y || tile[i].y + h > END + GAP;
        }
    }
}

/* Whatever is left, in a row along the bottom. */
static void row_of_rest(const Menu *m, int look, int y, int h)
{
    int i, n = 0, k = 0, wide = tiles_hidden(m) ? MORE_X - PANE_X : WIDE;

    for (i = 0; i < m->n; ++i) {
        n += PICKS(&m->row[i]) && !tile[i].look;
    }
    for (i = 0; i < m->n; ++i) {
        if (PICKS(&m->row[i]) && !tile[i].look) {
            int x = AT(wide * k / n, (wide / 8 * k + n / 2) / n * 8);
            int to = AT(wide * (k + 1) / n,
                        (wide / 8 * (k + 1) + n / 2) / n * 8);

            /* One on its own does not need the whole width. */
            put(i, look, PANE_X + x, y, (n == 1 ? AT(68, 71) : to - x - 1), h);
            ++k;
        }
    }
}

/* The corps' ground: the two of them you can work from the start are at the
 * bottom of the hill. */
#define MAP_Y   AT(69, 72)
#define PLOT_W  AT(103, 104)
#define PLOT_H  40

static void plot_at(int corp, int *x, int *y)
{
    *x = PANE_X + (corp == CORP_AETHER || corp == CORP_OMNIBANK ? PLOT_W + GAP
                                                                 : 0);
    *y = MAP_Y + (corp == CORP_KUROGANE || corp == CORP_AETHER ? PLOT_H + GAP
                                                                : 0);
}

static void lay_fixer(HubApp *app, const Menu *m)
{
    uint8_t used[CORP_COUNT];
    Offer o;
    int i, x, y;

    memset(used, 0, sizeof used);
    for (i = next_of(m, 0, A_OFFER, 0, 0); i >= 0;
         i = next_of(m, i, A_OFFER, 0, 0)) {
        if (!row_offer(&app->c, m->row[i].arg, &o)) {
            o.corp = 0;
        }
        plot_at(o.corp, &x, &y);
        put(i, L_PIN, x + AT(6, 8) + used[o.corp] * AT(25, 24),
            y + AT(9, 8) + used[o.corp] % 2 * AT(9, 8), AT(17, 16),
            AT(15, 16));
        ++used[o.corp];
    }
}

/* The job in the order you do it. */
static void lay_prep(const Menu *m)
{
    int step[5], n = 0, i;

    step[n++] = next_of(m, 0, A_PLANT, 0, 0);
    step[n++] = next_of(m, 0, A_PLANT_AUTO, 0, 0);
    if (step[0] < 0) {                       /* done: it is drawn as done */
        n = 0;
        step[n++] = -1;
    } else if (step[1] < 0) {
        n = 1;
    }
    i = way_to(m, SCR_PAYLOAD);
    if (i >= 0) {
        step[n++] = i;
    }
    step[n++] = way_to(m, SCR_INTEL);
    step[n++] = way_to(m, SCR_PACK);
    if (n < 5) {                             /* drawn even if it is too soon */
        step[n++] = next_of(m, 0, A_ROLL, 0, 0);
    }
    steps = n;
    for (i = 0; i < n; ++i) {
        if (step[i] >= 0) {
            put(step[i], L_BIG, AT_X(i, 5, 42), TOP, AT_W(i, 5, 39),
                AT(30, 31));
        }
    }
}

#define PERSON_H AT(58, 55)
#define WORN_Y   AT(120, ROW(10))
#define WORN_H   AT(30, 39)

void tiles_lay(HubApp *app, const Menu *m)
{
    int i, j, y = TOP;

    memset(tile, 0, sizeof tile);
    more = 0;
    switch (app->screen) {
    case SCR_PHONE:
        for (i = 0; i < HUB_FIXERS; ++i) {
            put(i, L_FIXER, AT_X(i, 3, 70), TOP + DEADDROP_TALL + GAP,
                AT_W(i, 3, 68), AT(45, 47));
        }
#ifdef CAM_SCENES
        {                                    /* as wide as their words need */
            static const uint8_t wide[5] = { 35, 40, 35, 46, 48 };
            int x = PANE_X;

            for (i = HUB_FIXERS, j = 0; i < m->n && j < 5; ++i, ++j) {
                put(i, L_BIG, x, 136, wide[j], 31);
                x += wide[j] + 1;
            }
        }
#endif
        row_of_rest(m, L_BIG, 136, 31);
        break;
    case SCR_FIXER:
        lay_fixer(app, m);
        break;
    case SCR_SHOPS:
        for (i = next_of(m, 0, A_GO, 0, 0); i >= 0;
             i = next_of(m, i, A_GO, 0, 0), y += 40) {
            put(i, L_PLACE, PANE_X, y, WIDE, AT(38, 39));
        }
        break;
    case SCR_MARKET:
        grid(app, m, L_SHELF, TOP + AT(9, 8), AT(4, 3), AT(53, 55), A_CATEGORY,
             A_GO, 0);
        break;
    case SCR_GEAR:
#ifdef CAM_POCKETS
        if (app->kind == GEAR_POCKET) {
            grid(app, m, L_GEAR, TOP, 3, 49, A_BUY_GEAR, 0, 0);
            break;
        }
#endif
        put(0, L_COND, PANE_X, TOP, WIDE, AT(15, 8));
        grid(app, m, L_GEAR, TOP + AT(17, 8), app->kind == GEAR_DECK ? 3 : 2,
             AT(49, 55), A_BUY_GEAR, 0, 0);
        break;
    case SCR_ORDNANCE:
    case SCR_KIT:
        grid(app, m, L_ITEM, TOP, app->screen == SCR_KIT ? 3 : 4, AT(57, 55),
             A_BUY_ITEM, 0, 0);
        break;
    case SCR_SELL:
    case SCR_PICK:
#ifdef CAM_POCKETS
        grid(app, m, L_SPARE, TOP, 4, 38, A_SELL, A_EQUIP, A_UNPOCKET);
#else
        grid(app, m, L_SPARE, TOP, 4, AT(38, 39), A_SELL, A_EQUIP, 0);
#endif
        break;
    case SCR_REPAIR:
        grid(app, m, L_SPARE, TOP + AT(9, 8), 4, AT(34, 39), A_REPAIR, 0, 0);
        break;
    case SCR_PACK:
        grid(app, m, L_ITEM, TOP + AT(9, 16), 4, AT(35, 31), A_SOFTWARE,
             A_BUY_ITEM, 0);
        break;
    case SCR_PATCH:
        grid(app, m, L_ITEM, TOP, 4, AT(28, 23), A_SOFTWARE, 0, 0);
        break;
    case SCR_PAYLOAD:
        grid(app, m, L_ITEM, TOP + AT(12, 16), 3, AT(48, 47), A_INSTALL, 0, 0);
        break;
    case SCR_GARAGE:
        i = way_to(m, SCR_REPAIR);           /* between the kit and the mods */
#define UNDER_CAR (TOP + GARAGE_TALL + AT(2, 0))
#define MOD_H     AT(33, 39)
        grid(app, m, L_ITEM, UNDER_CAR, 4, AT(33, 31), A_BUY_ITEM, A_MOD,
             A_CHASSIS);
        for (j = 0; j < m->n; ++j) {         /* the kits go last */
            if (m->row[j].act == A_CHASSIS) {
                put(j, L_ITEM, PANE_X + WIDE / 2,
                    AT(tile[j].y, UNDER_CAR + 40), WIDE / 2 - 1,
                    AT(33, 31));
            } else if (m->row[j].act == A_BUY_ITEM) {
                put(j, L_ITEM, PANE_X, UNDER_CAR + AT(35, 40), AT_W(0, 4, 51),
                    AT(33, 31));
            } else if (m->row[j].act == A_MOD) {
                put(j, L_ITEM, AT_X(m->row[j].arg, 4, 52), UNDER_CAR,
                    AT_W(m->row[j].arg, 4, 51), MOD_H);
            }
        }
        put(i, L_BIG, AT_X(1, 4, 52), UNDER_CAR + AT(35, 40), AT_W(1, 4, 51),
            AT(33, 31));
        break;
    case SCR_LOADOUT:
        for (i = next_of(m, 0, A_DAEMON, 0, 0), j = 0; i >= 0;
             i = next_of(m, i, A_DAEMON, 0, 0), ++j) {
            put(i, L_SWITCH, AT_X(j, 3, 70), TOP + AT(10, 8), AT_W(j, 3, 68),
                AT(62, 63));
        }
        put(next_of(m, 0, A_PROGRAM, 0, 0), L_CHOICE, PANE_X, AT(106, ROW(10)),
            103, AT(42, 39));
        put(next_of(m, 0, A_TRACK, 0, 0), L_CHOICE, AT_X(1, 2, 105),
            AT(106, ROW(10)), 103, AT(42, 39));
        break;
    case SCR_RICK:
        i = way_to(m, SCR_DRIVER);
        grid(app, m, L_PERSON, TOP, 4, PERSON_H, A_RECRUIT, 0, 0);
        put(i, L_PERSON, PANE_X, TOP + AT(60, 56), AT_W(0, 4, 51), PERSON_H);
        for (i = next_of(m, 0, A_DRIVER, 0, 0), j = 1; i >= 0;
             i = next_of(m, i, A_DRIVER, 0, 0), ++j) {
            put(i, L_PERSON, AT_X(j, 4, 52), TOP + AT(60, 56), AT_W(j, 4, 51),
                PERSON_H);
        }
        break;
    case SCR_CALLS:
        grid(app, m, L_PERSON, TOP, 4, PERSON_H, A_CALL, 0, 0);
        break;
#ifdef CAM_SCENES
    case SCR_REELS:
        grid(app, m, L_KEY, TOP, 3, 22, A_REEL, 0, 0);
        break;
#endif
    case SCR_REPLACE:
        grid(app, m, L_PERSON, TOP, 4, PERSON_H, A_STEP_IN, 0, 0);
        break;
    case SCR_WHEELS:
        grid(app, m, L_PERSON, TOP, 4, PERSON_H, A_GO, A_CALL_DRIVER, 0);
        break;
    case SCR_CREW:
        for (i = 0, j = 0; i < m->n; ++i) {
            if (m->row[i].act == A_MERC ||
                (m->row[i].act == A_GO && m->row[i].arg == SCR_RICK && j < 4)) {
                put(i, L_MEMBER, AT_X(j, 4, 52), TOP, AT_W(j, 4, 51),
                    AT(86, 87));
                ++j;
            }
        }
        for (i = 0, j = 0; i < m->n; ++i) {
            if (PICKS(&m->row[i]) && !tile[i].look && m->row[i].act != A_BACK) {
                put(i, L_BIG, AT_X(j, 4, 52), TOP + 88, AT_W(j, 4, 51), 31);
                ++j;
            }
        }
        break;
    case SCR_MERC:
        for (i = next_of(m, 0, A_SWAP, 0, 0), j = 0; i >= 0;
             i = next_of(m, i, A_SWAP, 0, 0), ++j) {
            put(i, L_WORN, AT(PANE_X + j * 52, AT_X(j, 2, 105)), WORN_Y,
                AT(51, 103), WORN_H);
        }
        break;
    case SCR_RUNNER:
        put(way_to(m, SCR_LOADOUT), L_WORN, PANE_X, WORN_Y, 103, WORN_H);
        put(next_of(m, 0, A_DECK, 0, 0), L_WORN, AT_X(1, 2, 105), WORN_Y, 103,
            WORN_H);
        break;
    case SCR_DRIVER:
        for (i = next_of(m, 0, A_TRAIT, 0, 0), y = 64; i >= 0;
             i = next_of(m, i, A_TRAIT, 0, 0), y += AT(13, 16)) {
            put(i, L_TRAIT, PANE_X + 72, y, 136, AT(12, 15));
        }
        break;
    case SCR_PREP:
        lay_prep(m);
        break;
    case SCR_TRAIN:
        put(0, L_DASH, PANE_X, TOP, WIDE, AT(26, 31));
        for (i = 0; i < DS_COUNT; ++i) {
            put(1 + i, L_RIVAL, AT_X(i, 5, 42), TOP + AT(28, 32),
                AT_W(i, 5, 40), AT(48, 47));
        }
        put(next_of(m, 0, A_LEVEL, 0, 0), L_CHOICE, PANE_X, TOP + AT(78, 80),
            103, AT(40, 39));
        put(next_of(m, 0, A_PACE, 0, 0), L_CHOICE, AT_X(1, 2, 105),
            TOP + AT(78, 80), 103, AT(40, 39));
        break;
    case SCR_RIGS:
        put(0, L_COND, PANE_X, TOP, WIDE, AT(15, 8));
        grid(app, m, L_GEAR, TOP + AT(17, 8), 3, AT(49, 55), A_RIG, 0, 0);
        break;
    case SCR_PROGS:
        for (i = 0; i < m->n; ++i) {
            j = m->row[i].arg;
            if (m->row[i].act == A_ATTACK) {
                put(i, L_LOAD, AT_X(j, 3, 70), TOP, AT_W(j, 3, 68),
                    AT(26, 24));
            } else if (m->row[i].act == A_DAEMON) {
                put(i, L_SWITCH, AT_X(j, 3, 70), TOP + AT(28, 24),
                    AT_W(j, 3, 68), AT(62, 63));
            } else if (m->row[i].act == A_AUTORUN) {
                put(i, L_LOAD, AT_X(j, 4, 52), TOP + AT(92, 96),
                    AT_W(j, 4, 51), AT(26, 24));
            }
        }
        break;
    default:
        break;
    }
    row_of_rest(m, L_KEY, FOOT_Y, FOOT_H);

    /* As they are read: a row at a time, from the left, and the keys last,
     * though a long page goes on below them. */
    picks = 0;
    for (i = 0; i < m->n; ++i) {
        if (!PICKS(&m->row[i])) {
            continue;
        }
        for (j = picks++; j > 0; --j) {
            const Tile *a = &tile[order[j - 1]], *b = &tile[i];

            if (a->look != b->look &&
                (a->look == L_KEY || b->look == L_KEY)) {
                if (b->look == L_KEY) {
                    break;
                }
            } else if (a->y < b->y || (a->y == b->y && a->x <= b->x)) {
                break;
            }
            order[j] = order[j - 1];
        }
        order[j] = (uint8_t)i;
    }
    for (i = 0; i < picks && !more; ++i) {
        const Tile *t = &tile[order[i]];

        if (t->hidden && t->y > TOP + 20) {
            more = 1 + order[i];
        }
    }
}

/* --- getting about -------------------------------------------------------- */

int tiles_first(const Menu *m)
{
    (void)m;
    return picks ? order[0] : 0;
}

int tiles_step(const Menu *m, int from, int key)
{
    const Tile *t = &tile[from];
    int i, at = 0, best = -1, least = 0;

    (void)m;
    for (i = 0; i < picks; ++i) {
        if (order[i] == from) {
            at = i;
        }
    }
    if (key == UI_LEFT || key == UI_RIGHT) {
        return picks ? order[(at + (key == UI_LEFT ? picks - 1 : 1)) % picks]
                     : from;
    }
    for (i = 0; i < picks; ++i) {
        const Tile *to = &tile[order[i]];
        int down = key == UI_DOWN ? to->y - (t->y + t->h)
                                  : t->y - (to->y + to->h);
        int side = to->x > t->x + t->w ? to->x - t->x - t->w
                 : t->x > to->x + to->w ? t->x - to->x - to->w : 0;
        int off = 2 * to->x + to->w - 2 * t->x - t->w, gap;

        if (order[i] == from || down < -6) { /* pins may lap a little */
            continue;
        }
        gap = (down < 0 ? 0 : down) * 8 + side * 4 + (off < 0 ? -off : off) / 8;
        if (best < 0 || gap < least) {
            best = order[i];
            least = gap;
        }
    }
    return best >= 0 ? best : key == UI_UP ? -1 : from;
}

int tiles_hit(const Menu *m, int x, int y)
{
    int i;

    for (i = 0; i < m->n; ++i) {
        const Tile *t = &tile[i];

        if (t->look && !t->hidden && x >= t->x && x < t->x + t->w &&
            y >= t->y && y < t->y + t->h) {
            return i;
        }
    }
    return -1;
}

int tiles_slot_hit(int x, int y)
{
    int i, sx, sy;

    for (i = 0; i <= UI_SLOT_DRV; ++i) {
        mission_ui_strip_at(i, &sx, &sy);
        if (x >= sx && x < sx + MU_STRIP_STEP - 1 && y >= sy &&
            y < sy + MU_STRIP_TALL) {
            return i;
        }
    }
    return -1;
}

int tiles_tab_hit(int screen, int x, int y)
{
    x -= PANE_X;
    return y >= TABS_Y && y < TABS_Y + TABS_H && x >= 0 && x < WIDE
               ? x * tab_count(screen) / WIDE : -1;
}

int tiles_more_hit(const Menu *m, int x, int y)
{
    (void)m;
    return more && y >= FOOT_Y && y < FOOT_Y + FOOT_H && x >= MORE_X &&
                   x < PANE_X + WIDE ? more - 1 : -1;
}

int tiles_hidden(const Menu *m)
{
    int i;

    for (i = 0; i < m->n; ++i) {
        if (tile[i].hidden) {
            return 1;
        }
    }
    return 0;
}

int tiles_muddled(const Menu *m)
{
    int i, j;

    for (i = 0; i < m->n; ++i) {
        const Tile *a = &tile[i];

        if (!PICKS(&m->row[i]) || a->hidden) {
            continue;
        }
        if (!a->look || a->x < PANE_X || a->x + a->w > PANE_X + WIDE ||
            a->y < TOP || a->y + a->h > PANE_Y + BJ_PANE_H) {
            return 1;
        }
        for (j = 0; j < i; ++j) {
            const Tile *b = &tile[j];

            if (b->look && !b->hidden && a->x < b->x + b->w &&
                b->x < a->x + a->w && a->y < b->y + b->h &&
                b->y < a->y + a->h) {
                return 1;
            }
        }
    }
    return 0;
}

/* --- words ---------------------------------------------------------------- */

/* A small line in the middle of w. */
static void middle(int x, int y, int w, int color, const char *s)
{
    int wide = ui_tiny_wide(s, COLS);

    if (wide - 1 > w) {
        cut = 1;
    }
    ui_tiny(x + (w + 1 - wide) / 2, y, color, "%s", s);
}

static uint8_t label_up;                 /* put a single line at the top    */

/* What a thing is called, small, over as many as two lines in the middle.
 * Files go without their endings. */
static void label(int x, int y, int w, int color, const char *name)
{
    int one = AT(3, 8);                      /* how low a single line goes */
    char buf[COLS + 1];
    const char *rest;
    char *dot;
    int n;

    snprintf(buf, sizeof buf, "%s", name);
    dot = strrchr(buf, '.');
    if (dot && strlen(dot) == 4 && dot[1] >= 'A') {
        *dot = 0;
    }
    for (n = 0; buf[n]; ++n) {
        if (buf[n] == '_') {
            buf[n] = ' ';
        }
    }
    n = ui_tiny_fit(buf, w + 1);             /* no gap after the last letter */
    rest = buf + n + (buf[n] == ' ');
    if (!*rest) {
        middle(x, y + (label_up ? 0 : one), w, color, buf);
        return;
    }
    buf[n && buf[n - 1] == ' ' ? n - 1 : n] = 0;
    middle(x, y, w, color, buf);
    middle(x, y + LINE, w, color, rest);
}

static void price(int x, int y, int w, int color, uint32_t yen)
{
    char buf[16];

    snprintf(buf, sizeof buf, GLYPH_YEN "%lu", (unsigned long)yen);
    middle(x, y, w, color, buf);
}

static int seg(int x, int y, int w, int part, int of, int color)
{
    int wide = of ? AT(w * part / of, (w * part / of + 4) & ~7) : 0;

    gfx_rect(x, y, wide, AT(5, 8), color);
    return x + wide;
}

/* --- pictures ------------------------------------------------------------- */

#define G(X, Y, W, H, C) \
    gfx_rect(x + (X) * s, y + (Y) * s, (W) * s, (H) * s, C)

/* A gun, side on, 48 x 16. a is the body and b the rest. */
static void draw_gun(int x, int y, int tier, int s, int a, int b)
{
    switch (tier) {
    case 1:                                  /* a pistol */
        G(14, 4, 18, 5, a); G(14, 3, 16, 1, b); G(32, 5, 3, 2, b);
        G(15, 9, 6, 6, a); G(22, 9, 5, 1, b); G(26, 9, 1, 3, b);
        break;
    case 2:
        G(8, 4, 22, 5, a); G(30, 5, 6, 2, b); G(10, 2, 14, 1, b);
        G(12, 9, 4, 6, a); G(21, 9, 4, 7, b); G(2, 5, 6, 2, b);
        G(2, 5, 2, 6, b);
        break;
    case 3:
        G(10, 4, 22, 5, a); G(32, 5, 10, 2, b); G(40, 3, 1, 2, b);
        G(14, 2, 12, 1, b); G(13, 9, 4, 5, a); G(22, 9, 5, 6, b);
        G(24, 13, 5, 3, b); G(0, 5, 10, 5, b); G(0, 5, 3, 7, b);
        break;
    case 4:
        G(9, 4, 24, 6, a); G(33, 6, 10, 2, b); G(15, 0, 12, 3, b);
        G(17, 1, 8, 1, C_LRED); G(11, 10, 4, 5, a); G(23, 10, 5, 5, b);
        G(0, 5, 9, 3, a); G(0, 5, 4, 7, a); G(28, 10, 4, 3, a);
        break;
    default:
        G(6, 5, 20, 6, a); G(26, 4, 20, 2, b); G(26, 9, 20, 2, b);
        G(26, 6, 18, 1, C_CYAN); G(26, 8, 18, 1, C_CYAN);
        G(10, 2, 10, 3, b); G(10, 11, 4, 5, a); G(18, 11, 8, 4, b);
        G(0, 6, 6, 5, a);
        break;
    }
}

/* A vest, more of it the better it is. */
static void draw_vest(int x, int y, int tier, int s, int a, int b)
{
    G(14, 1, 7, 4, a); G(27, 1, 7, 4, a); G(14, 4, 20, 11, a);
    G(23, 6, 1, 8, b);
    if (tier >= 2) {                         /* plates */
        G(16, 6, 6, 3, b); G(25, 6, 6, 3, b); G(16, 10, 6, 3, b);
        G(25, 10, 6, 3, b);
    }
    if (tier >= 3) {                         /* the shoulders */
        G(10, 1, 5, 5, b); G(33, 1, 5, 5, b);
    }
    if (tier >= 4) {                         /* the arms */
        G(10, 7, 3, 7, a); G(35, 7, 3, 7, a); G(21, 0, 6, 2, b);
    }
    if (tier >= 5) {                         /* power */
        G(22, 6, 3, 3, C_CYAN); G(10, 9, 3, 1, C_CYAN); G(35, 9, 3, 1, C_CYAN);
    }
}

static void draw_deck(int x, int y, int tier, int s, int a, int b)
{
    int i;

    G(8, 2, 32, 13, a); G(8, 14, 32, 1, b); G(11, 4, 13, 7, C_BLACK);
    for (i = 0; i < 3; ++i) {
        G(12, 5 + i * 2, 5 + (i * 4 + tier * 3) % 7, 1, C_LGREEN);
        G(27, 4 + i * 2, 11, 1, b);
    }
    for (i = 0; i < tier; ++i) {
        G(11 + i * 3, 12, 2, 1, i < 3 ? C_CYAN : C_YELLOW);
    }
    if (tier >= 3) {
        G(37, 0, 1, 2, b); G(34, 0, 1, 2, b);
    }
    if (tier >= 4) {
        G(4, 5, 4, 2, b); G(40, 5, 4, 2, b);
    }
    if (tier >= 5) {
        G(2, 5, 2, 8, C_PURPLE); G(44, 5, 2, 8, C_PURPLE);
    }
}

#ifdef CAM_POCKETS
/* What goes in a pocket, from the 14th column to the 34th: a CAN_* bit. */
static void draw_can(int x, int y, uint8_t can, int s, int a, int b)
{
    switch (can) {
    case CAN_MASK:                           /* a snout and two filters */
        G(17, 1, 14, 9, a); G(19, 3, 4, 3, C_CYAN); G(25, 3, 4, 3, C_CYAN);
        G(20, 9, 8, 5, b); G(22, 10, 4, 3, C_BLACK);
        G(14, 9, 5, 5, C_ORANGE); G(29, 9, 5, 5, C_ORANGE);
        break;
    case CAN_VISOR:                          /* one dark band */
        G(14, 4, 20, 2, b); G(14, 6, 20, 5, a); G(16, 6, 16, 4, C_BLACK);
        G(18, 7, 5, 1, C_YELLOW); G(17, 11, 5, 1, a); G(26, 11, 5, 1, a);
        break;
    case CAN_JAM:                            /* a patch and its aerial */
        G(16, 6, 16, 9, a); G(18, 8, 8, 5, C_BLACK); G(28, 1, 1, 5, b);
        G(26, 0, 5, 1, C_LGREEN); G(25, 2, 1, 1, C_LGREEN);
        G(31, 2, 1, 1, C_LGREEN); G(19, 10, 2, 1, C_LGREEN);
        G(21, 9, 2, 1, C_LGREEN); G(23, 11, 2, 1, C_LGREEN);
        G(28, 9, 2, 2, C_LRED);
        break;
    case CAN_TAP:                            /* a round with a coil on it */
        G(14, 6, 11, 5, a); G(25, 7, 5, 3, b); G(30, 8, 4, 1, C_WHITE);
        G(16, 5, 2, 7, C_LBLUE); G(20, 5, 2, 7, C_LBLUE);
        G(27, 3, 1, 3, C_LBLUE); G(27, 11, 1, 3, C_LBLUE);
        break;
    default:                                 /* three sticks and a timer */
        G(15, 3, 18, 3, C_RED); G(15, 7, 18, 3, C_RED);
        G(15, 11, 18, 3, C_RED); G(20, 2, 8, 13, a); G(22, 5, 4, 3, C_BLACK);
        G(23, 6, 2, 1, C_LRED); G(22, 10, 4, 1, b);
        break;
    }
}

/* A prototype is two of them, side by side and wired together. */
static void draw_pocket(int x, int y, uint8_t gear, int s, int a, int b)
{
    uint8_t can = campaign_gear_can(gear), first = (uint8_t)(can & -can);

    if (can == first) {
        draw_can(x, y, can, s, a, b);
        return;
    }
    draw_can(x - 12 * s, y, first, s, a, b);
    draw_can(x + 12 * s, y, (uint8_t)(can & ~first), s, a, b);
    G(22, 8, 4, 1, C_PURPLE);
    G(4, 15, 40, 1, C_PURPLE);
}
#endif

static void draw_gear(int x, int y, uint8_t gear, int s, int on)
{
    static const uint8_t vest[5] = {
        C_BROWN, C_MGREY, C_GREEN, C_LBLUE, C_PURPLE
    };
    int t = PG_GEAR_TIER(gear);
    int a = on ? C_LGREY : C_MGREY, b = on ? C_WHITE : C_LGREY;

#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        draw_pocket(x, y, gear, s, a, b);
        return;
    }
#endif
    switch (PG_GEAR_KIND(gear)) {
    case GEAR_WEAPON: draw_gun(x, y, t, s, a, b); break;
    case GEAR_ARMOR:  draw_vest(x, y, t, s, vest[(t + 4) % 5], b); break;
    default:          draw_deck(x, y, t, s, a, b); break;
    }
}
#undef G

/* A picture for a pick: programs and tools get one that says what they do. */
static int pic(const HubApp *app, const Row *r)
{
    static const uint8_t soft[] = {
        IC_EYE, IC_LOCK, IC_CLOCK, IC_MOVE, IC_AIM, IC_BOLT, IC_LOOP, IC_LOOP,
        IC_NOTE, IC_NOTE, IC_NOTE, IC_BOT, IC_TURRET, IC_KIT, IC_GUARD
    };
    static const uint8_t load[] = {
        IC_CHIP, IC_EYE, IC_BOT, IC_TURRET, IC_KIT, IC_GUARD
    };

    switch (r->act) {
    case A_DRILL:
        return r->arg ? row_icon(app, r) : IC_CHIP;
    case A_SOFTWARE:
        return r->arg < sizeof soft ? soft[r->arg] : IC_CHIP;
    case A_INSTALL:
        return r->arg < sizeof load ? load[r->arg] : IC_CHIP;
    case A_DAEMON:
        return r->arg == 0 ? IC_SKIP : r->arg == 1 ? IC_CLOCK : IC_MOVE;
    case A_ROLL:
        return IC_VAN;
    case A_BUY_ITEM:
        if (r->arg == ITEM_BREACH_SPIKE) {
            return IC_LOCK;
        }
        if (r->arg == ITEM_AP_ROUNDS) {
            return IC_AIM;
        }
        break;
    default:
        break;
    }
    return row_icon(app, r);
}

/* --- what a pick is called ------------------------------------------------ */

static const char *place_name(const HubApp *app, int screen)
{
    switch (screen) {
    case SCR_CALLS:   return "MERCS";
    case SCR_REPLACE: return "REPLACE";
    case SCR_WHEELS:  return "DRIVERS";
#ifdef CAM_SCENES
    case SCR_REELS:   return "SCENES";
#endif
    case SCR_DRIVER:  return app->c.driver.name;
    case SCR_RUNNER:  return app->c.netrunner.handle;
    case SCR_RICK:    return app->screen == SCR_DRIVER ? "ANOTHER" : "HIRE";
    case SCR_LOADOUT: return "LOADOUT";
    case SCR_REPAIR:  return "REPAIR";
    case SCR_INTEL:   return "INTEL";
    case SCR_PREP:    return "PREP";
    case SCR_PACK:    return "CACHE";
    case SCR_PAYLOAD: return "PAYLOAD";
    case SCR_PHONE:   return "CALL";
    case SCR_MARKET:  return "MARKET";
    case SCR_PATCH:   return "PATCH";
    default:          return "GO";
    }
}

static const char *word_for(const HubApp *app, const Row *r)
{
    static char days[16];

    switch (r->act) {
    case A_GO:         return place_name(app, r->arg);
    case A_SLEEP:      return "WAIT A DAY";
    case A_HEAL:       return "WAIT FOR THEM";
    case A_TITLE:      return "SAVE + QUIT";
    case A_ACCEPT:     return "TAKE THE JOB";
    case A_DROP:       return app->confirm == A_DROP ? "SURE?" : "DROP JOB";
    case A_DISMISS:    return app->confirm == A_DISMISS ? "SURE?"
                                                        : "JUST LET GO";
    case A_PLANT:      return "BACKDOOR";
    case A_PLANT_AUTO: return "AUTORUN";
    case A_ROLL:       return "ROLL OUT";
    case A_DECK:       return "DECK";
    case A_TRACK:      return r->text;
#ifdef CAM_SCENES
    case A_REEL:       return r->text;
#endif
#ifdef CAM_POCKETS
    case A_CATEGORY:   return r->arg == GEAR_POCKET ? "POCKETS" : "GUNS";
#else
    case A_CATEGORY:   return "GUNS";
#endif
    default:
        snprintf(days, sizeof days, "BACK");
        return days;
    }
}

static int is_red(const Row *r)
{
    return r->act == A_DROP || r->act == A_DISMISS;
}

/* --- people --------------------------------------------------------------- */

typedef struct {
    char name[CAM_NAME_LEN];
    int kind, level, away, down, taken;
    const Driver *driver;
} Who;

/* Whoever a pick stands for. 0 if it is nobody. */
static int who_is(const HubApp *app, const Row *r, Who *w)
{
    static Driver d;
    static Recruit k;
    const Campaign *c = &app->c;
    const char *name = 0;

    memset(w, 0, sizeof *w);
    w->kind = FACE_MERC;
    switch (r->act) {
    case A_RECRUIT:
        hub_recruit(c, r->arg, &k);
        name = k.name;
        w->level = k.level;
        w->taken = k.taken;
        break;
    case A_STEP_IN:
        if (r->arg >= CAM_CONTACTS) {
            hub_recruit(c, (uint8_t)(r->arg - CAM_CONTACTS), &k);
            name = k.name;
            w->level = k.level;
            break;
        }
        /* fall through */
    case A_CALL:
        name = c->contacts[r->arg].name;
        w->level = c->contacts[r->arg].level;
        w->away = c->contacts[r->arg].away;
        break;
    case A_MERC:
        name = c->squad[r->arg].name;
        w->level = c->squad[r->arg].level;
        w->down = !c->squad[r->arg].hp;
        break;
    case A_DRIVER:
        hub_driver(c, r->arg, &d);
        w->driver = &d;
        break;
    case A_CALL_DRIVER:
        w->driver = &c->drivers[r->arg];
        break;
    case A_GO:
        if (r->arg == SCR_DRIVER) {
            w->driver = &c->driver;
            w->taken = 1;
        } else if (r->arg == SCR_RUNNER) {
            name = c->netrunner.handle;
            w->kind = FACE_RUNNER;
            w->level = c->netrunner.level;
        }
        break;
    case A_FIXER:
        name = fixer_face[r->arg];
        w->kind = FACE_FIXER;
        break;
    default:
        break;
    }
    if (w->driver) {
        name = w->driver->name;
        w->level = w->driver->level;
        w->kind = FACE_DRIVER;
    }
    if (name) {
        snprintf(w->name, sizeof w->name, "%s", name);
    }
    return name != 0;
}

static void face(const HubApp *app, const Who *w, int x, int y, int scale,
                 int frame)
{
#ifdef GW_C64                                /* too many of them for sprites */
    spr_first = x < CARD_X ? SPRITES : 0;
#endif
    portrait_draw(x, y, w->name, w->kind, scale,
                  w->down || w->away ? C_RED : frame,
                  w->kind == FACE_MERC
                      ? campaign_cyber(&app->c, w->name, (uint8_t)w->level)
                      : 0);
#ifdef GW_C64
    spr_first = 0;
#endif
}

static void stars(int x, int y, int n)
{
    int i;

    for (i = 0; i < CAM_LEVEL_MAX; ++i) {
        ui_icon(x + i * 8, y, IC_STAR, 1, i < n ? C_YELLOW : C_DGREY);
    }
}

static const char *const daemon_name[3] = {
    "GROUND SLAM", "CLOCK SLIP", "PHASE DASH"
};

/* --- the tiles ------------------------------------------------------------ */

static uint8_t rim, ground;              /* of the tile being drawn         */

static void back_of(const Tile *t, int on, int edge)
{
    ground = on ? C_BLUE : C_BLACK;
    rim = (uint8_t)(on ? C_YELLOW : edge);
    gfx_rect(t->x, t->y, AT(t->w, t->w + 1), AT(t->h, t->h + 7 & ~7), ground);
#ifndef GW_C64
    hud_box(t->x, t->y, t->w, t->h, rim);
    if (on) {
        hud_box(t->x + 1, t->y + 1, t->w - 2, t->h - 2, C_YELLOW);
    }
#endif
}

/* On the C64 the frame goes round what is in it, not under that. */
static void frame_of(const Tile *t)
{
#ifdef GW_C64
    if (rim) {
        ui_frame(t->x, t->y, t->w, t->h, rim, ground);
    }
#else
    (void)t;
#endif
    rim = 0;
}

static void draw_key(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const char *word = word_for(app, r);
    int edge = is_red(r) ? C_RED : r->color == C_LGREEN ? C_GREEN : C_LBLUE;
    int ink = on ? C_BLACK : is_red(r) ? C_LRED
            : r->color == C_LGREEN ? C_LGREEN : C_WHITE;
    int icon = pic(app, r), w;
    char why[INFO_COLS + 1];

    if (r->act == A_CATEGORY && fits_job(&app->c, r, why, sizeof why)) {
        icon = IC_STAR;
        edge = C_YELLOW;
    }
#ifdef GW_C64                                /* one colour for all of it */
    if (!on) {
        ink = edge == C_LBLUE ? C_LBLUE : edge == C_YELLOW ? C_YELLOW : ink;
        edge = ink;
    }
    gfx_rect(t->x, t->y, t->w + 1, t->h + 7 & ~7, C_BLACK);
#endif
    if (on) {
        gfx_rect(t->x, t->y, t->w, t->h, C_YELLOW);
    } else {
        gfx_rect(t->x, t->y, t->w, t->h, C_BLACK);
        hud_box(t->x, t->y, t->w, t->h, edge);
    }
    w = ui_tiny_wide(word, COLS);
    if (w + (t->look == L_KEY ? 13 : 0) > t->w) {
        cut = 1;
    }
    if (t->look == L_KEY) {
        int y = t->y + (t->h - FOOT_H) / 2;

        w = t->x + (t->w - w - 10) / 2;
        hud_icon(w, y + 4, icon, 1, ink);
        ui_loose(w + 11, y + 5, ink, word);
        return;
    }
    hud_icon(t->x + (t->w - 16) / 2, t->y + (t->h > 30 ? 5 : AT(4, 1)), icon, 2,
             ink);
    ui_loose(t->x + (t->w - w + 1) / 2, t->y + (t->h > 24 ? 23 : 17),
             on ? C_BLACK : AT(C_CYAN, ink), word);
}

static void draw_fixer(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const Campaign *c = &app->c;
    int story, n = fixer_jobs(c, r->arg, &story);
    int open = campaign_fixer_answers(c, r->arg), x = t->x + AT(40, 36);
    Who w;

    who_is(app, r, &w);
    back_of(t, on, story ? C_YELLOW : C_DGREY);
    middle(t->x + 2, t->y + AT(37, 33), t->w - 4, open ? C_WHITE : C_MGREY,
           hub_fixer_name(r->arg));
    if (!open) {
        ui_icon(x + AT(3, 0), t->y + AT(6, 8), IC_LOCK, 2, C_MGREY);
        ui_tiny(x + AT(0, 3), t->y + 27, C_LRED, AT("LEVEL", "LV"));
        ui_tiny(x + AT(21, 14), t->y + 27, C_LRED, "%u",
                campaign_fixer_level(r->arg));
    } else {
        ui_icon(x, t->y + AT(6, 8), IC_JOBS, 1, n ? C_LGREEN : C_DGREY);
        ui_text(x + 11, t->y + AT(6, 8), n ? C_WHITE : C_MGREY, "%d", n);
        ui_tiny(x, t->y + 16, C_LGREY, n == 1 ? "JOB" : "JOBS");
        if (story) {
            ui_icon(x + AT(3, 8), t->y + AT(22, 16), IC_STAR, AT(2, 1),
                    C_YELLOW);
        }
    }
    frame_of(t);                             /* the face goes over it */
    face(app, &w, t->x + AT(2, 0), t->y + AT(2, 0), 1,
         open ? C_LBLUE : C_DGREY);
}

static void draw_pin(const HubApp *app, const Row *r, const Tile *t, int on)
{
    int color = r->color, x = t->x, y = t->y;
    Offer o;

    row_offer(&app->c, r->arg, &o);
#ifndef GW_C64
    gfx_rect(x - 1, y - 1, t->w + 2, t->h + 2, C_BLACK);
#endif
    gfx_rect(x, y, t->w, t->h, on ? C_YELLOW : C_BLACK);
    hud_box(x, y, t->w, t->h, on ? AT(C_WHITE, C_BLACK) : color);
#ifndef GW_C64
    gfx_rect(x + 6, y + t->h, 5, 2, on ? C_WHITE : color);
    gfx_rect(x + 7, y + t->h + 2, 3, 1, on ? C_WHITE : color);
#endif
    color = on ? C_BLACK : color;
    if (r->arg == HUB_OFFERS) {
        hud_icon(x + 4, y + 4, IC_STAR, 1, color);
    } else {
        char buf[4];

        snprintf(buf, sizeof buf, "%u", o.sec);
        gfx_text(x + (o.sec > 9 ? AT(1, 0) : AT(5, 4)), y + 4, buf, color);
    }
}

/* A door in the wall of the Dead Drop: the way it looks, and its name. */
static void draw_place(const HubApp *app, const Row *r, const Tile *t, int on)
{
    static const uint8_t neon[3] = { C_PURPLE, C_ORANGE, C_CYAN };
    int k = r->arg == SCR_MARKET ? 0 : r->arg == SCR_GARAGE ? 1 : 2, i;
    int x = t->x + AT(3, 0), y = t->y + 3;

    back_of(t, on, C_DGREY);
#ifndef GW_C64
    gfx_clip(x, y, 78, t->h - 6);
    gfx_rect(x, y, 78, t->h - 6, C_BLACK);
#endif
    if (k == 0) {
        gfx_rect(x, y + 25, 78, 2, C_BROWN);
        draw_gun(x + 2, y + 6, 3, 1, C_MGREY, C_LGREY);
        draw_vest(x + 38, y + 8, 3, 1, C_GREEN, C_LGREY);
        for (i = 0; i < 6; ++i) {
            gfx_rect(x + 4 + i * 13, y + 28, 8, 4, i & 1 ? C_DGREY : C_BROWN);
        }
    } else if (k == 1) {
#ifdef GW_C64                                /* no sprites to spare for it */
        hud_portrait(x + 8, t->y + 2, IC_VAN, C_ORANGE);
        ui_icon(x + 48, t->y + 16, IC_WRENCH, 2, C_LGREY);
#else
        garage_draw(x - 90, y - 13, app->c.vehicle.chassis,
                    app->c.vehicle.mods, app->tick, 1);
#endif
    } else {
        gfx_rect(x, y + 25, 78, 2, C_BLUE);
        for (i = 0; i < 4; ++i) {
            ui_icon(x + AT(3 + i * 19, 8 + i * 16), y + 5, i == 3 ? IC_NOTE : IC_CHIP, 2,
                     i == 0 ? C_LGREEN : i == 1 ? C_CYAN
                     : i == 2 ? C_YELLOW : C_LRED);
        }
        draw_deck(x + 14, y + 22, 4, 1, C_MGREY, C_LGREY);
    }
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    ui_word(t->x + AT(85, 80), t->y + AT(10, 8), r->text,
            on ? C_YELLOW : neon[k]);
    gfx_rect(t->x + AT(85, 80), t->y + AT(20, 17), (int)strlen(r->text) * 8, 1,
             on ? C_YELLOW : neon[k]);
    ui_tiny(t->x + AT(85, 80), t->y + 25, on ? C_WHITE : C_LGREY,
            k == 0 ? "GUNS, ARMOR, DECKS, KIT"
            : k == 1 ? "VANS, MODS, REPAIRS" : "HACKS, CHIPS, PAYLOADS");
}

static void draw_shelf(const HubApp *app, const Row *r, const Tile *t, int on)
{
#ifdef CAM_POCKETS
    static const char *const word[] = { "GUNS", "ARMOR", "DECKS", "POCKETS" };
#else
    static const char *const word[] = { "GUNS", "ARMOR", "DECKS" };
#endif
    int x = t->x + AT((t->w - 48) / 2, 8);
    int y = t->y + AT(12, 8), i;

    back_of(t, on, C_DGREY);
    gfx_rect(t->x + 3, t->y + AT(34, 27), t->w - 6, 2, on ? C_LBLUE : C_DGREY);
    if (r->act == A_CATEGORY) {
#ifdef CAM_POCKETS
        draw_gear(x, y, PG_GEAR(r->arg, r->arg == GEAR_POCKET ? POCKET_MASK : 3,
                                BJ_COND_MINT), 1, on);
#else
        draw_gear(x, y, PG_GEAR(r->arg, 3, BJ_COND_MINT), 1, on);
#endif
        middle(t->x + 2, t->y + 42, t->w - 4, on ? C_WHITE : C_CYAN,
               word[r->arg % (sizeof word / sizeof word[0])]);
        return;
    }
    for (i = 0; i < 2; ++i) {
        static const uint8_t two[3][2] = {
            { IC_BOMB, IC_BOLT }, { IC_KIT, IC_WRENCH }, { IC_CASH, IC_CASH }
        };
        int k = r->arg == SCR_ORDNANCE ? 0 : r->arg == SCR_KIT ? 1 : 2;

        ui_icon(x + AT(4 + i * 24, i * 24), y + 4, two[k][i], 2,
                 k == 2 ? C_YELLOW : on ? C_WHITE : C_LGREY);
    }
    if (r->arg == SCR_SELL) {
        char buf[24];

        snprintf(buf, sizeof buf, "SELL %d", stash_count(&app->c));
        middle(t->x + 2, t->y + 42, t->w - 4, on ? C_WHITE : C_CYAN, buf);
    } else {
        middle(t->x + 2, t->y + 42, t->w - 4, on ? C_WHITE : C_CYAN,
               r->arg == SCR_KIT ? "SPECIAL KIT"
                                 : AT("BOMBS+TOOLS", "BOMBS + TOOLS"));
    }
}

/* The three states a thing can be bought in. */
static void draw_cond(const HubApp *app, const Tile *t, int on)
{
    static const uint8_t shade[3] = { C_LGREEN, C_YELLOW, C_LRED };
    int i;

    back_of(t, on, AT(C_DGREY, 0));
    if (on) {
        rim = AT(C_YELLOW, 0);
    }
    ui_tiny(t->x + 5, t->y + AT(5, 1), on ? C_WHITE : C_LGREY, "CONDITION");
    for (i = 0; i < 3; ++i) {
        int x = t->x + AT(52, 56) + i * AT(51, 48);

        if (app->cond == i) {
            gfx_rect(x, t->y + AT(3, 0), 48, AT(9, 8), shade[i]);
        }
        middle(x, t->y + AT(5, 1), 48, app->cond == i ? C_BLACK : C_MGREY,
               cond_name[i]);
    }
}

/* A deck to train with. */
static uint8_t rig(const HubApp *app, const Row *r)
{
    return r->arg ? PG_GEAR(GEAR_DECK, r->arg, app->cond) : app->own_deck;
}

static void draw_ware(const HubApp *app, const Row *r, const Tile *t, int on)
{
    int free = r->act == A_RIG, in = free && r->arg == app->loaner;
    uint8_t gear = free ? rig(app, r) : ware_of(app, r);
    uint32_t cost = hub_gear_price(gear);
    int big = t->w >= 98, can = app->c.nuyen >= cost;
    char buf[12];

    back_of(t, on, in ? C_GREEN : C_DGREY);
#ifndef GW_C64
    gfx_rect(t->x + 3, t->y + 36, t->w - 6, 1, on ? C_LBLUE : C_DGREY);
#endif
    draw_gear(t->x + AT((t->w - (big ? 96 : 48)) / 2, 8),
              t->y + (big ? AT(3, 8) : AT(12, 16)), gear, big ? 2 : 1, on);
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        char why[INFO_COLS + 1];

        middle(t->x + 2, t->y + 29, t->w - 4, on ? C_WHITE : C_CYAN,
               hub_gear_name(gear));
        if (fits_job(&app->c, r, why, sizeof why)) {
            ui_icon(t->x + 3, t->y + 3, IC_STAR, 1, C_YELLOW);
        }
    } else
#endif
    ui_tiny(t->x + AT(5, 8), t->y + 40, on ? C_WHITE : C_LGREY, "T%u",
            PG_GEAR_TIER(gear));
    if (free) {
        if (in) {
            ui_icon(t->x + t->w - AT(12, 15), t->y + AT(4, 8), IC_CHECK, 1,
                    C_LGREEN);
        }
        if (in || !r->arg) {
            ui_tiny(t->x + t->w - AT(27, 32), t->y + 40,
                    in ? C_LGREEN : C_CYAN, r->arg ? "IN USE" : "YOURS");
        }
        return;
    }
    snprintf(buf, sizeof buf, GLYPH_YEN "%lu", (unsigned long)cost);
    ui_tiny(t->x + t->w - AT(4, 8) - ui_tiny_wide(buf, 12), t->y + 40,
            can ? C_YELLOW : C_LRED, "%s", buf);
}

/* A piece out of the stash, or somebody's. */
static void draw_spare(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const Campaign *c = &app->c;
    uint8_t gear = r->act == A_REPAIR ? gear_at(c, r->arg) : c->stash[r->arg];
    int where = r->arg >> 4;

    back_of(t, on, C_DGREY);
#ifdef CAM_POCKETS
    if (r->act == A_UNPOCKET) {
        ui_icon(t->x + (t->w - 16) / 2, t->y + 4, IC_CROSS, 2,
                on ? C_WHITE : C_LGREY);
        middle(t->x + 2, t->y + 29, t->w - 4, C_LGREY, "TAKE OUT");
        return;
    }
    if (campaign_is_pocket(gear)) {
        int fits = r->act == A_SELL ||
                   !campaign_pocket_try(c, r->arg, app->seat, app->pocket);

        draw_gear(t->x + 1, t->y + 2, gear, 1, on);
        middle(t->x + 2, t->y + 20, t->w - 4, on ? C_WHITE : C_LGREY,
               hub_pocket_brief(gear));
        if (r->act == A_SELL) {
            price(t->x + 2, t->y + 29, t->w - 4, C_YELLOW,
                  hub_sell_price(gear));
        } else {
            middle(t->x + 2, t->y + 29, t->w - 4, fits ? C_LGREEN : C_ORANGE,
                   fits ? "FITS" : "WON'T FIT");
        }
        return;
    }
#endif
    draw_gear(t->x + AT(1, 0), t->y + AT(2, 0), gear, 1, on);
    ui_tiny(t->x + 4, t->y + AT(19, 17), on ? C_WHITE : C_LGREY, "T%u",
            PG_GEAR_TIER(gear));
    ui_tiny(t->x + t->w - 3 - ui_tiny_wide(cond_name[PG_GEAR_COND(gear)], 9),
            t->y + AT(19, 17), PG_GEAR_COND(gear) ? cond_color(gear) : C_LGREEN, "%s",
            cond_name[PG_GEAR_COND(gear)]);
    if (r->act == A_SELL) {
        price(t->x + 2, t->y + AT(29, 25), t->w - 4, C_YELLOW,
              hub_sell_price(gear));
    } else if (r->act == A_REPAIR) {
        middle(t->x + 2, t->y + 26, t->w - 4, C_CYAN,
               where == REPAIR_DECK ? "YOURS" : where == REPAIR_STASH ? "STASH"
               : c->squad[r->arg & 15].name);
    } else {
        int tier = PG_GEAR_TIER(gear);
        char buf[16];

        snprintf(buf, sizeof buf, PG_GEAR_KIND(gear) == GEAR_WEAPON ? "DMG %d"
                 : PG_GEAR_KIND(gear) == GEAR_ARMOR ? "ARMOR %d" : "%d MU",
                 PG_GEAR_KIND(gear) == GEAR_WEAPON ? gear_dmg[tier - 1]
                 : PG_GEAR_KIND(gear) == GEAR_ARMOR ? tier
                                                    : gear_ram[tier - 1]);
        middle(t->x + 2, t->y + AT(29, 25), t->w - 4, C_LGREY, buf);
    }
}

/* Anything you buy by the piece: an icon, a name, and a price or a tick. */
static void draw_item(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const Campaign *c = &app->c;
    int icon = pic(app, r), have = -1, owned = 0, x = t->x, w = t->w;
    int color = C_CYAN, can;
    const char *name;
    uint32_t cost = 0;

    switch (r->act) {
    case A_BUY_ITEM:
        name = hub_item_name(r->arg);
        cost = hub_item_price(r->arg);
        have = c->items[r->arg];
        break;
    case A_SOFTWARE:
        name = HUB_STOCK[r->arg].name;
        cost = HUB_STOCK[r->arg].price;
        owned = hub_owns(c, r->arg);
        color = icon == IC_NOTE ? C_LRED
              : HUB_STOCK[r->arg].kind == SOFT_PROGRAM ? C_YELLOW
              : HUB_STOCK[r->arg].kind == SOFT_PAYLOAD ? C_ORANGE : C_CYAN;
        break;
    case A_MOD:
        name = hub_mod_name((uint8_t)(1u << r->arg));
        cost = hub_garage_price(c, hub_mod_price((uint8_t)(1u << r->arg)));
        owned = (c->vehicle.mods >> r->arg) & 1;
        break;
    case A_CHASSIS:
        name = hub_chassis_name((uint8_t)(c->vehicle.chassis + 1));
        cost = hub_garage_price(c, hub_chassis_price(
                                       (uint8_t)(c->vehicle.chassis + 1)));
        break;
    default:
        name = hub_payload_name(r->arg);
        owned = c->job.payload == r->arg;
        break;
    }
    can = c->nuyen >= cost;
    back_of(t, on, owned ? C_GREEN : C_DGREY);
    color = owned ? C_LGREEN : on ? C_WHITE : can ? color : C_MGREY;
#ifdef GW_C64                                /* too low for a frame: a cart */
    if (app->screen == SCR_PATCH || app->screen == SCR_PACK) {
        char why[INFO_COLS + 1];

        owned |= r->arg == ITEM_SPLICER && have > 0;
        rim = 0;
        gfx_rect(x, t->y, on ? w + 1 : w, 8, on ? C_YELLOW : C_DGREY);
        ui_icon(x, t->y, icon, 1, on ? C_BLACK : color);
        if (app->screen == SCR_PACK && fits_job(c, r, why, sizeof why)) {
            ui_icon(x + 8, t->y, IC_STAR, 1, on ? C_BLACK : C_YELLOW);
        }
        if (owned) {
            ui_icon(x + 32, t->y, IC_CHECK, 1, on ? C_BLACK : C_LGREEN);
        } else {
            price(x + 16, t->y + 1, 24,
                  on ? C_BLACK : can ? C_YELLOW : C_LRED, cost);
        }
        label_up = app->screen == SCR_PATCH;
        label(x + 1, t->y + 9, w - 2, on ? C_WHITE : C_LGREY, name);
        label_up = 0;
        if (app->screen == SCR_PACK && (owned || have >= 0)) {
            char buf[12];

            snprintf(buf, sizeof buf, owned ? "OWNED" : "HAVE %d", have);
            middle(x + 2, t->y + 25, w - 4,
                   owned || have ? C_LGREEN : on ? C_LGREY : C_LBLUE, buf);
        }
        return;
    }
#endif
    if (app->screen == SCR_PATCH) {          /* a cart on the rack */
        ui_icon(x + 4, t->y + 3, icon, 1, color);
        if (owned) {
            ui_icon(x + w - 12, t->y + 3, IC_CHECK, 1, C_LGREEN);
        } else {
            price(x + 14, t->y + 5, w - 17, can ? C_YELLOW : C_LRED, cost);
        }
        label(x + 2, t->y + AT(13, 8), w - 4, on ? C_WHITE : C_LGREY, name);
        return;
    }
    if (app->screen == SCR_PACK) {
        char why[INFO_COLS + 1];

        owned |= r->arg == ITEM_SPLICER && have > 0;     /* one will do */
        ui_icon(x + 4, t->y + 3, icon, 1, color);
        if (fits_job(c, r, why, sizeof why)) {
            ui_icon(x + 14, t->y + 3, IC_STAR, 1, C_YELLOW);
        }
        if (owned) {
            ui_icon(x + w - 12, t->y + 3, IC_CHECK, 1, C_LGREEN);
        } else {
            price(x + 23, t->y + 5, w - 25, can ? C_YELLOW : C_LRED, cost);
        }
        label(x + 2, t->y + AT(12, 8), w - 4, on ? C_WHITE : C_LGREY, name);
        if (owned) {
            middle(x + 2, t->y + 27, w - 4, C_LGREEN, "OWNED");
        } else if (have >= 0) {
            char buf[12];

            snprintf(buf, sizeof buf, "HAVE %d", have);
            middle(x + 2, t->y + 27, w - 4,
                   have ? C_LGREEN : on ? C_LGREY : C_LBLUE, buf);
        }
        return;
    }
    if (app->screen == SCR_GARAGE) {
        ui_icon(x + (w > 60 ? 20 : AT(4, 8)), t->y + AT(3, 8), icon, 1, color);
        if (owned) {
            ui_icon(x + w - AT(12, 15), t->y + AT(3, 8), IC_CHECK, 1, C_LGREEN);
        } else {
            price(x + AT(14, 16), t->y + AT(5, 9), w - AT(17, 18),
                  can ? C_YELLOW : C_LRED, cost);
        }
        label(x + 2, t->y + AT(16, r->act == A_MOD ? 17 : 9), w - 4, on ? C_WHITE : C_LGREY, name);
        return;
    }
    ui_icon(x + (w - 16) / 2, t->y + 8, icon, 2, color);
    if (have > 0) {
        ui_text(x + w - AT(11, 15), t->y + AT(3, 8), C_LGREEN, "%d", have);
    }
    label(x + 2, t->y + AT(28, 25), w - 4, on ? C_WHITE : C_LGREY, name);
    if (r->act == A_INSTALL) {
        if (owned) {
            ui_icon(x + w - AT(12, 15), t->y + AT(4, 8), IC_CHECK, 1, C_LGREEN);
        }
        return;
    }
    price(x + 2, t->y + t->h - 11, w - 4, can ? C_YELLOW : C_LRED, cost);
}

/* A daemon, the button that sets it off, and whether it is loaded. */
static void draw_switch(const HubApp *app, const Row *r, const Tile *t, int on)
{
    static const uint8_t down[8] = {
        0x18, 0x18, 0x18, 0x18, 0xFF, 0x7E, 0x3C, 0x18
    };
    static const char *const press[3] = { "DOWN", "LEFT", "RIGHT" };
    int state = r->color, x = t->x + AT((t->w - 16) / 2, 24);

    (void)app;
    back_of(t, on, state == C_LGREEN ? C_GREEN : C_DGREY);
    if (r->arg == 0) {
        gfx_glyph(x, t->y + AT(6, 8), down, 2, state);
    } else {
        ui_icon(x, t->y + AT(6, 8), r->arg == 1 ? IC_BACK : IC_MOVE, 2, state);
    }
    middle(t->x + 2, t->y + 25, t->w - 4, C_LGREY, press[r->arg % 3]);
    middle(t->x + 2, t->y + AT(36, 33), t->w - 4,
           state == C_MGREY ? C_MGREY : C_WHITE, daemon_name[r->arg % 3]);
    if (state != C_MGREY) {
        gfx_rect(t->x + AT(15, 16), t->y + AT(46, 48), AT(t->w - 30, 40),
                 AT(10, 8),
                 state == C_LGREEN ? C_GREEN : C_DGREY);
    }
    middle(t->x + 2, t->y + 49, t->w - 4, state == C_MGREY ? C_MGREY : C_WHITE,
           state == C_LGREEN ? "ON" : state == C_WHITE ? "OFF"
           : state == C_YELLOW ? "NO ROOM" : "NOT OWNED");
}

/* The attack or the music: what is in now, and a press for the next. */
static void draw_choice(const HubApp *app, const Row *r, const Tile *t, int on)
{
    char buf[COLS + 1];
    char *from = strchr(r->text, '<') ? strchr((char *)r->text, '<') + 1 : 0;

    back_of(t, on, C_DGREY);
    ui_icon(t->x + AT(5, 8), t->y + AT(5, 8), row_icon(app, r), 2,
            on ? C_WHITE : C_CYAN);
    ui_tiny(t->x + AT(27, 32), t->y + AT(6, 13), C_LGREY,
            r->act == A_PROGRAM ? "ATTACK" : r->act == A_LEVEL ? "SECURITY"
            : r->act == A_PACE ? "DIFFICULTY" : "MUSIC");
    ui_icon(t->x + t->w - AT(12, 15), t->y + AT(4, 8), IC_LOOP, 1, C_LBLUE);
    snprintf(buf, sizeof buf, "%s", from ? from : r->text);
    if (strchr(buf, '>')) {
        *strchr(buf, '>') = 0;
    }
    middle(t->x + 2, t->y + 29, t->w - 4, on ? C_YELLOW : C_WHITE, buf);
}

static void draw_person(const HubApp *app, const Row *r, const Tile *t, int on)
{
    Who w;
    char buf[24];

    who_is(app, r, &w);
    back_of(t, on, w.taken ? C_GREEN : C_DGREY);
    frame_of(t);                             /* the face goes over it */
    face(app, &w, t->x + AT((t->w - 34) / 2, 8), t->y + AT(3, 0), 1,
         w.taken ? C_LGREEN : C_LBLUE);
    if (r->act == A_STEP_IN) {               /* where they would come from */
        ui_icon(t->x + AT(1, 0), t->y + AT(2, 8),
                r->arg < CAM_CONTACTS ? IC_DISH : IC_GLASS, 1,
                 r->arg < CAM_CONTACTS ? C_LGREEN : C_YELLOW);
    }
    middle(t->x + 2, t->y + AT(40, 33), t->w - 4,
           w.away ? C_MGREY : on ? C_WHITE : C_LGREY, w.name);
    if (w.away) {
        snprintf(buf, sizeof buf, "OUT %dD", w.away);
        middle(t->x + 2, t->y + AT(49, 41), t->w - 4, C_LRED, buf);
        return;
    }
    if (w.taken) {
        middle(t->x + 2, t->y + AT(49, 41), t->w - 4, C_LGREEN,
               w.driver ? "YOURS" : "ON CREW");
        return;
    }
    snprintf(buf, sizeof buf, "%s %d", w.driver ? "DRIVER"
             : hub_specialty_name(campaign_specialty(w.name)), w.level);
    middle(t->x + 2, t->y + AT(49, 41), t->w - 4, C_CYAN, buf);
}

/* One of the crew at full length, or the seat they might have. */
static void draw_member(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const SquadMember *s;
    int x = t->x + AT(5, 8), y = t->y, max;
#ifdef CAM_POCKETS
    int i;
#endif
    Who w;

    back_of(t, on, C_DGREY);
    if (r->act != A_MERC) {
        ui_icon(t->x + AT(18, 16), y + AT(22, 16), IC_RUNNER, 2,
                on ? C_WHITE : C_DGREY);
        middle(t->x + 2, y + 45, t->w - 4, on ? C_WHITE : C_MGREY, "OPEN");
        middle(t->x + 2, y + 56, t->w - 4, C_CYAN, "HIRE AT");
        middle(t->x + 2, y + 63, t->w - 4, C_CYAN, "THE BAR");
        return;
    }
    s = &app->c.squad[r->arg];
    max = campaign_max_hp(s->level);
    who_is(app, r, &w);
    frame_of(t);
    face(app, &w, t->x + 8, y + AT(3, 0), 1, C_LBLUE);
    y -= AT(0, 8);
    middle(t->x + 2, y + AT(39, 41), t->w - 4, C_WHITE, s->name);
    middle(t->x + 2, y + AT(46, 48), t->w - 4, C_CYAN,
           hub_specialty_name(campaign_specialty(s->name)));
#ifdef GW_C64                                /* as many as they have */
    max = t->x + (t->w + 1 - s->level * 8) / 2;
    for (w.level = 0; w.level < s->level; ++w.level) {
        ui_icon(max + w.level * 8, y + 56, IC_STAR, 1, C_YELLOW);
    }
    max = campaign_max_hp(s->level);
    ui_bar(x, y + 65, 32, s->hp, max, hud_health_color(s->hp, max));
#else
    stars(x + 1, y + 52, s->level);
    hud_bar(x, y + 61, 41, 4, s->hp, max, hud_health_color(s->hp, max));
#endif
    ui_icon(x, y + AT(66, 72), IC_GUN, 1, cond_color(s->weapon));
    ui_pips(x + AT(11, 9), y + AT(67, 73), PG_GEAR_TIER(s->weapon), 5,
            AT(6, 5), C_WHITE);
    ui_icon(x, y + AT(76, 80), IC_ARMOR, 1, cond_color(s->armor));
#ifdef CAM_POCKETS                           /* armor, gear, and room for more */
    i = campaign_carry(s);
    ui_pips(x + 11, y + 77, campaign_load_of(s), i, i > 5 ? 5 : 6, C_YELLOW);
    i = i > 5 ? 5 : 6;
    ui_pips(x + 11, y + 77, PG_GEAR_TIER(s->armor), PG_GEAR_TIER(s->armor), i,
            C_WHITE);
#else
    ui_pips(x + AT(11, 9), y + AT(77, 81), PG_GEAR_TIER(s->armor), 5, AT(6, 5),
            C_WHITE);
#endif
}

/* What a pick on somebody's page is about: the deck, or what they have on. */
static uint8_t worn(const HubApp *app, const Row *r)
{
    const SquadMember *s = &app->c.squad[app->seat];

    return r->act == A_DECK ? app->c.deck.gear
#ifdef CAM_POCKETS
         : r->arg >= GEAR_POCKET ? s->pocket[r->arg - GEAR_POCKET]
#endif
         : r->arg == GEAR_WEAPON ? s->weapon : s->armor;
}

/* What somebody has in hand. */
static void draw_worn(const HubApp *app, const Row *r, const Tile *t, int on)
{
    const Campaign *c = &app->c;
    uint8_t gear;

    back_of(t, on, C_DGREY);
    if (r->act == A_GO) {                    /* the deck's settings */
        ui_icon(t->x + 16, t->y + AT(7, 8), IC_CHIP, 2, on ? C_WHITE : C_CYAN);
        ui_tiny(t->x + 52, t->y + AT(5, 9), C_WHITE, "LOADOUT");
        ui_tiny(t->x + 52, t->y + AT(14, 17), C_LGREY, "DAEMONS,");
        ui_tiny(t->x + 52, t->y + AT(21, 25), C_LGREY, "ATTACK");
        return;
    }
    gear = worn(app, r);
#ifdef CAM_POCKETS
    if (r->act == A_SWAP) {                  /* four to a row */
        const SquadMember *s = &c->squad[app->seat];

        if (gear) {
            draw_gear(t->x + 1, t->y + 3, gear, 1, on);
        }
        if (r->arg >= GEAR_POCKET) {
            int room = campaign_load_of(s) < campaign_carry(s);

            if (!gear) {
                hud_box(t->x + 17, t->y + 4, 17, 14, room ? C_LGREY : C_DGREY);
            }
            middle(t->x + 2, t->y + 22, t->w - 4,
                   on ? C_WHITE : gear ? C_YELLOW : room ? C_LGREY : C_MGREY,
                   gear ? hub_pocket_brief(gear) : room ? "EMPTY" : "NO ROOM");
            return;
        }
        ui_tiny(t->x + 7, t->y + 22, on ? C_WHITE : C_LGREY, "T%u",
                PG_GEAR_TIER(gear));
        ui_tiny(t->x + 24, t->y + 22,
                PG_GEAR_COND(gear) ? cond_color(gear) : C_LGREEN, "%s",
                cond_name[PG_GEAR_COND(gear)]);
        return;
    }
#endif
    draw_gear(t->x + AT(2, 0), t->y + AT(7, 8), gear, 1, on);
    ui_para(t->x + AT(52, 48), t->y + AT(5, 9), t->w - 54, LINE, t->y + AT(12, 17),
            on ? C_WHITE : C_LGREY, hub_gear_name(gear));
    ui_tiny(t->x + AT(52, 48), t->y + AT(21, 25), C_LGREY, "T%u",
            PG_GEAR_TIER(gear));
    ui_tiny(t->x + AT(64, 66), t->y + AT(21, 25),
            PG_GEAR_COND(gear) ? cond_color(gear) : C_LGREEN, "%s",
            cond_name[PG_GEAR_COND(gear)]);
}

static void draw_trait(const HubApp *app, const Row *r, const Tile *t, int on)
{
    back_of(t, on, r->color == C_LRED ? C_RED : C_GREEN);
    if (AT(0, 1)) {
        rim = (uint8_t)r->color;             /* one colour for all of it */
    }
    hud_icon(t->x + 4, t->y + AT(2, 4), row_icon(app, r), 1, r->color);
    ui_loose(t->x + 17, t->y + AT(4, 5), on ? AT(C_WHITE, r->color) : r->color,
             r->text);
}

/* The dash: the bus, a pit in it and a firewall, and their core at the end. */
static void draw_dash(const Row *r, const Tile *t, int on)
{
    int x = t->x + 144, y = t->y + AT(18, 23), i;

    back_of(t, on, C_DGREY);
    ui_icon(t->x + AT(6, 8), t->y + AT(5, 8), IC_CHIP, 2, on ? C_WHITE : C_CYAN);
    ui_word(t->x + 32, t->y + AT(5, 8), r->text, on ? C_YELLOW : C_WHITE);
    ui_tiny(t->x + 32, t->y + AT(16, 17), C_LGREY, "ALL THE WAY TO THE CORE");
    gfx_rect(x, y, 24, AT(2, 1), C_LGREEN);
    gfx_rect(x + 32, y, 16, AT(2, 1), C_LGREEN);
    gfx_rect(x + AT(12, 8), y - AT(9, 15), AT(4, 8), AT(9, 16), C_ORANGE);
    for (i = 0; i < 2; ++i) {
        gfx_rect(x + 48, y - AT(16, 15) + i * AT(10, 8), 8, 8,
                 i ? C_PURPLE : C_LRED);
    }
}

/* A Sys-Op. */
static void draw_rival(const HubApp *app, const Row *r, const Tile *t, int on)
{
    static const uint8_t shade[DS_COUNT] = {
        C_ORANGE, C_LRED, C_LGREEN, C_YELLOW, C_WHITE
    };
    uint8_t who = (uint8_t)(r->arg - 1);
    int color = shade[who];

    back_of(t, on, AT(C_DGREY, color));
#ifdef GW_C64                                /* the card has the figure */
    ui_icon(t->x + 16, t->y + 8, row_icon(app, r), 2, color);
#else
    (void)app;
    gfx_clip(t->x + 2, t->y + 2, t->w - 4, t->h - 13);
    duel_draw_sysop(t->x + t->w / 2, t->y + 52, who);
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
#endif
    middle(t->x + 1, t->y + AT(40, 33), t->w - 2,
           on ? AT(C_WHITE, rim) : color, r->text);
}

/* A program, and whether it is the one that is in. */
static void draw_load(const HubApp *app, const Row *r, const Tile *t, int on)
{
    int in = r->color == C_LGREEN, x = t->x, w = t->w;
    int color = in ? C_LGREEN : on ? C_WHITE : C_CYAN;

#ifdef GW_C64
    ground = on ? C_BLUE : C_BLACK;
    gfx_rect(x, t->y, w + 1, t->h, ground);
    gfx_rect(x, t->y, on ? w + 1 : w, 8, on ? C_YELLOW : C_DGREY);
    ui_icon(x, t->y, pic(app, r), 1, on ? C_BLACK : color);
    if (in) {
        ui_icon(x + 32, t->y, IC_CHECK, 1, on ? C_BLACK : C_LGREEN);
    }
    middle(x + 1, t->y + 9, w - 2, on ? C_WHITE : C_LGREY, r->text);
#else
    back_of(t, on, in ? C_GREEN : C_DGREY);
    ui_icon(x + (w - 8) / 2, t->y + 4, pic(app, r), 1, color);
    if (in) {
        ui_icon(x + w - 12, t->y + 4, IC_CHECK, 1, C_LGREEN);
    }
    middle(x + 2, t->y + 16, w - 4, on ? C_WHITE : C_LGREY, r->text);
#endif
}

static void draw_tile(const HubApp *app, const Row *r, const Tile *t, int on)
{
    switch (t->look) {
    case L_DASH:   draw_dash(r, t, on); break;
    case L_RIVAL:  draw_rival(app, r, t, on); break;
    case L_LOAD:   draw_load(app, r, t, on); break;
    case L_FIXER:  draw_fixer(app, r, t, on); break;
    case L_PIN:    draw_pin(app, r, t, on); break;
    case L_PLACE:  draw_place(app, r, t, on); break;
    case L_SHELF:  draw_shelf(app, r, t, on); break;
    case L_COND:   draw_cond(app, t, on); break;
    case L_GEAR:   draw_ware(app, r, t, on); break;
    case L_SPARE:  draw_spare(app, r, t, on); break;
    case L_ITEM:   draw_item(app, r, t, on); break;
    case L_SWITCH: draw_switch(app, r, t, on); break;
    case L_CHOICE: draw_choice(app, r, t, on); break;
    case L_PERSON: draw_person(app, r, t, on); break;
    case L_MEMBER: draw_member(app, r, t, on); break;
    case L_WORN:   draw_worn(app, r, t, on); break;
    case L_TRAIT:  draw_trait(app, r, t, on); break;
    default:       draw_key(app, r, t, on); break;
    }
    if (rim) {
        frame_of(t);
    }
}

/* --- the pages behind them ------------------------------------------------ */

/* The words on a page from row i on, small, down to floor. */
static int read_rows(const Menu *m, int i, int x, int y, int w, int floor)
{
    for (; i < m->n && m->row[i].act == A_TEXT; ++i) {
        const char *s = m->row[i].text;

        while (*s == ' ') {
            ++s;
        }
        if (!*s) {
            continue;
        }
        if (y > floor) {
            cut = 1;
            break;
        }
        y = ui_para(x, y, w, LINE, floor, m->row[i].color, s);
    }
    return y;
}

/* The city, a block for each corp, lit where this fixer has work. */
static void page_fixer(const HubApp *app, const Menu *m)
{
    static const uint8_t brick[CORP_COUNT] = {
        C_BROWN, C_PURPLE, C_GREEN, C_LBLUE
    };
    const Campaign *c = &app->c;
    int open = campaign_fixer_answers(c, app->fixer), i, k, x, y;
    const char *talk[2];
    Offer o;

    portrait_draw(PANE_X, TOP, fixer_face[app->fixer], FACE_FIXER, 1,
                  open ? C_LBLUE : C_DGREY, 0);
#ifdef GW_C64
    gfx_rect(PANE_X + 40, TOP, WIDE - 40, 16, C_LGREY);
    gfx_rect(PANE_X + 37, TOP + 8, 3, 1, C_LGREY);
    gfx_rect(PANE_X + 35, TOP + 9, 5, 1, C_LGREY);
#else
    hud_box(PANE_X + 39, TOP, WIDE - 39, 19, C_LBLUE);
    gfx_rect(PANE_X + 36, TOP + 8, 3, 1, C_LBLUE);
#endif
    for (i = k = 0; i < m->n && m->row[i].act == A_TEXT; ++i) {
        if (m->row[i].color == C_CYAN && m->row[i].text[0] && k < 2) {
            talk[k++] = m->row[i].text;
        }
    }
    while (k-- > 0) {
        ui_loose(PANE_X + 43, TOP + AT(4, 2) + k * 7, AT(C_WHITE, C_BLACK),
                 talk[k]);
    }
    for (i = 0; i < 4; ++i) {                /* terms, trade, trust, story */
        const char *s = m->row[i].text;

        while (*s == ' ') {
            ++s;
        }
        ui_tiny(PANE_X + 39 + (i & 1) * 84, TOP + AT(22, 17) + i / 2 * LINE,
                m->row[i].color, "%s", s);
    }

    for (k = 0; k < CORP_COUNT; ++k) {
        unsigned r = 77u + (unsigned)k * 31u;
        int lit = 0, bx, by;

        for (i = 0; i < m->n; ++i) {
            lit |= m->row[i].act == A_OFFER &&
                   row_offer(c, m->row[i].arg, &o) && o.corp == k;
        }
        plot_at(k, &x, &y);
        gfx_rect(x, y, PLOT_W, PLOT_H, C_BLACK);
        for (by = y + AT(9, 8); by < y + PLOT_H - 7; by += AT(11, 8)) {
            for (bx = x + AT(2, 0); bx < x + PLOT_W - 9; bx += AT(11, 8)) {
                int w, h;

                r = r * 109u + 89u;
#ifdef GW_C64
                w = r >> 5 & 3 ? 7 : 6;
                h = r >> 9 & 3 ? 7 : 6;
                gfx_rect(bx, by, w, h, !lit ? C_DGREY : r >> 12 & 3 ? brick[k]
                                                                  : C_YELLOW);
                gfx_rect(bx + 1 + (r >> 10 & 1), by + 2, 2, 2, C_BLACK);
#else
                w = 6 + (int)(r >> 5) % 4;
                h = 6 + (int)(r >> 9) % 4;
                gfx_rect(bx, by, w, h, lit ? brick[k] : C_DGREY);
                if (lit && ((r >> 12) & 1)) {
                    gfx_rect(bx + 2, by + 2, 2, 2, C_YELLOW);
                }
#endif
            }
        }
        ui_tiny(x + 2, y + 1, lit ? C_WHITE : C_MGREY, "%s",
                district_name[k]);
    }
#ifndef GW_C64
    gfx_rect(PANE_X, MAP_Y + PLOT_H, WIDE, 1, C_LBLUE);
    gfx_rect(PANE_X + PLOT_W, MAP_Y, 1, 2 * PLOT_H + 2, C_LBLUE);
#endif
    if (!open) {
        char buf[24];

        x = PANE_X + AT(44, 40);
        y = MAP_Y + AT(28, 24);
        gfx_rect(x, y, AT(120, 128), AT(25, 32), C_BLACK);
        hud_box(x, y, AT(120, 128), AT(25, 32), AT(C_RED, C_LRED));
        hud_icon(x + 6, y + AT(4, 8), IC_LOCK, 2, C_LRED);
        snprintf(buf, sizeof buf, "ANSWERS AT LEVEL %u",
                 campaign_fixer_level(app->fixer));
        ui_loose(x + 28, y + AT(10, 14), C_LRED, buf);
    }
}

/* Who is in a room: two or three to a row, smaller if it is a crowd. */
static void draw_crowd(int x, int y, int w, const uint8_t *icon,
                       const uint8_t *color, int n)
{
    int wide = AT(17, 16), big = n <= w / wide * 2;
    int step = big ? wide : AT(10, 8), per = w / step, i;

    for (i = 0; i < n; ++i) {
        int row = i / per, in = n - row * per < per ? n - row * per : per;

        ui_icon(x + (w - in * step) / 2 + i % per * step,
                 y + row * step + (big && n <= per ? 8 : 0), icon[i],
                 big ? 2 : 1, color[i]);
    }
}

/* One room, empty, with what it is called over it. */
static void room_box(int x, int y, int w, int h, int gap, int r, int last)
{
#ifdef GW_C64
    gfx_rect(x, y, w, 8, last ? C_BROWN : C_DGREY);
    if (!last) {
        gfx_rect(x + w, y + h / 2 + 3, gap, 2, C_LGREEN);
    }
#else
    (void)gap;
    hud_box(x, y, w, h, last ? C_YELLOW : C_LGREY);
    gfx_rect(x + 1, y + 1, w - 2, 8, C_DGREY);
#endif
    ui_tiny(x + 3, y + AT(3, 1), C_WHITE, last ? "THE VAULT" : "ROOM %d",
            r + 1);
}

/* The place, a box to a room, with whoever the backdoor saw in it. */
static void draw_rooms(const Campaign *c, const Site *s, int y, int h)
{
    int r, i;
#ifdef GW_C64
    int w = (27 - s->rooms) / s->rooms * 8;
    int gap = s->rooms > 1 ? (26 - s->rooms * (w / 8)) / (s->rooms - 1) * 8 : 0;
#else
    int w = (WIDE - (s->rooms - 1) * 7) / s->rooms, gap = 7;
#endif

    for (r = 0; r < s->rooms; ++r) {
        int x = PANE_X + r * (w + gap), last = r + 1 == s->rooms, n = 0;
        int seen = (c->job.intel & INTEL_DONE) || (s->ear && !r);
        uint8_t icon[12], color[12];

        room_box(x, y, w, h, gap, r, last);
#ifndef GW_C64
        if (!last) {
            gfx_rect(x + w - 1, y + h / 2 - 3, 9, 1, C_LGREY);
            gfx_rect(x + w - 1, y + h / 2 + 4, 9, 1, C_LGREY);
            gfx_rect(x + w - 1, y + h / 2 - 2, 9, 6, C_BLACK);
            gfx_rect(x + w + 1, y + h / 2, 5, 2, C_LGREEN);
        }
#endif
        if (!seen || (s->dark && last)) {
            ui_icon(x + (w - 16) / 2, y + (h - 8) / 2, s->dark && last
                     ? IC_LOCK : IC_ASK, 2, s->dark && last ? C_LRED : C_MGREY);
            continue;
        }
#define ADD(i_, c_) (icon[n] = (uint8_t)(i_), color[n++] = (uint8_t)(c_))
        for (i = 0; i < s->guards[r] && n < 9; ++i) {
            ADD(IC_GUARD, C_LRED);
        }
        for (i = 0; i < s->bots[r] && n < 9; ++i) {
            ADD(IC_BOT, C_CYAN);
        }
        if (s->gun[r]) {
            ADD(IC_TURRET, C_ORANGE);
        }
        if (last && s->sysop && c->job.data >= 2) {
            ADD(IC_CONSOLE, C_PURPLE);
#ifdef MIS_POD
            if (mission_gear(s->sysop)) {    /* and what they have there */
                const OpGearText *gear = &OP_GEAR[mission_gear(s->sysop)];

                /* a drone in their color, as the guards have bots */
                ADD(gear->icon, gear->icon == IC_BOT ? C_PURPLE : gear->color);
            }
#endif
        }
        if (last) {
            ADD(IC_VAULT, C_YELLOW);
        }
#undef ADD
        draw_crowd(x + AT(2, w > 40 ? 8 : 4), y + AT(11, 8),
                   w - AT(4, w > 40 ? 16 : 8), icon, color, n);
    }
}

/* Whose place, what for, and how far the backdoor got. */
static void job_line(const Campaign *c, const Site *s, int y)
{
    char buf[COLS + 1];
    int i, x;

    if (c->job.story) {
        snprintf(buf, sizeof buf, "%s",
                 story_mission(c->job.story, c->story_part)->title);
    } else {
        snprintf(buf, sizeof buf, "%s",
                 objective_name[s->def.objective_type]);
    }
    ui_icon(PANE_X, y - 1, c->job.story ? IC_STAR : IC_JOBS, 1, C_YELLOW);
    ui_tiny(PANE_X + 12, y, C_WHITE, "%s", corp_name[c->job.corp]);
    x = PANE_X + 17 + ui_tiny_wide(corp_name[c->job.corp], COLS);
    ui_tiny(x, y, C_CYAN, "%s", buf);
    ui_tiny(PANE_X + 140, y, C_LGREY, "BACKDOOR");
    for (i = 0; i < BJ_MARKS; ++i) {
        gfx_rect(PANE_X + AT(177, 176) + i * 8, AT(y - 1, y & ~7), 7, 7,
                 i < c->job.data ? C_LGREEN
                 : c->job.intel & INTEL_ALERT ? C_RED : C_DGREY);
    }
}

static void page_prep(const HubApp *app, const Menu *m)
{
    const Campaign *c = &app->c;
    const Site *s;
    int i;

    s = survey(c);
    if (c->job.intel & INTEL_DONE) {         /* the first step, behind you */
        hud_box(PANE_X, TOP, 39, AT(30, 31), AT(C_GREEN, C_LGREEN));
        hud_icon(PANE_X + 11, TOP + 4, IC_CHIP, 2, C_LGREEN);
        hud_icon(PANE_X + 29, TOP + 2, IC_CHECK, 1, C_LGREEN);
        ui_loose(PANE_X + AT(4, 2), TOP + 23, C_LGREEN, "BACKDOOR");
    } else {
        i = AT_X(steps - 1, 5, 42);
        hud_icon(i + 11, TOP + 4, IC_VAN, 2, C_DGREY);
        hud_box(i, TOP, AT_W(steps - 1, 5, 39), AT(30, 31), C_DGREY);
        ui_loose(i + 4, TOP + 23, C_DGREY, "ROLL OUT");
    }
#ifndef GW_C64
    for (i = 0; i < steps - 1; ++i) {        /* one step, then the next */
        gfx_rect(PANE_X + i * 42 + 39, TOP + 14, 3, 2, C_LBLUE);
    }
#endif
    job_line(c, s, AT(67, ROW(5) + 1));
    draw_rooms(c, s, AT(76, ROW(6)), AT(48, 40));
    read_rows(m, 1 + (c->job.story != 0), PANE_X, AT(129, ROW(12) + 1), WIDE,
              END - 7);
}

static void page_intel(const HubApp *app, const Menu *m)
{
    const Campaign *c = &app->c;
    const Site *s = survey(c);
    int i, w = m->needs ? 104 : WIDE;

    job_line(c, s, TOP + 1);
    draw_rooms(c, s, TOP + AT(9, 16), AT(48, 40));
    read_rows(m, 0, PANE_X, TOP + AT(62, 65), w, END - 6);
    for (i = 0; i < m->needs; ++i) {
        const Need *n = &m->need[i];
        int y = TOP + AT(62, 65) + i * AT(11, 8);
        int color = n->have == 1 ? C_LGREEN : n->have ? C_CYAN : C_ORANGE;

        ui_icon(PANE_X + AT(108, 104), y - AT(2, 1), n->have == 1 ? IC_CHECK
                 : n->have ? IC_DISH : IC_CROSS, 1, color);
        ui_tiny(PANE_X + 119, y, C_WHITE, "%s", n->what);
        ui_tiny(PANE_X + 157, y, C_LGREY, "%s", n->against);
        ui_tiny(PANE_X + 185, y, color, "%s",
                n->have == 1 ? "READY" : n->have ? "CALL" : "NEED");
    }
}

static void page_pack(const Campaign *c)
{
    if (c->job.data >= 2) {
        ui_icon(PANE_X, AT(TOP - 1, TOP), IC_STAR, 1, C_YELLOW);
        ui_tiny(PANE_X + 11, TOP, C_YELLOW, "EXTRA USEFUL ON THIS JOB");
    } else {
        ui_tiny(PANE_X, TOP, C_LGREY, c->job.intel & INTEL_DONE
                ? "TOO LITTLE DATA TO SAY WHAT SUITS THE JOB."
                : "A BACKDOOR SHOWS WHAT SUITS THE JOB.");
    }
}

/* Where the money goes: a strip of it, and what each part is. */
static void draw_split(const Campaign *c, const Offer *o, int y)
{
    uint32_t pay = hub_pay(c, o->sec);
    int part[4], i, x = PANE_X, cx = PANE_X;
    static const char *const who[4] = { "YOU", "FIXER", "CREW", "DRIVER" };
    static const uint8_t shade[4] = { C_YELLOW, C_ORANGE, C_LGREEN, C_LBLUE };

    part[1] = hub_cut(c, o->fixer);
    part[2] = campaign_payroll_pct(c);
    part[3] = campaign_driver_cut(c);
    part[0] = 100 - part[1] - part[2] - part[3];
    part[0] = part[0] < 0 ? 0 : part[0];
    ui_tiny(PANE_X, y, C_LGREY, "THE PAY, " GLYPH_YEN "%lu",
            (unsigned long)pay);
    for (i = 0; i < 4; ++i) {
        x = seg(x, y + 8, WIDE, part[i], 100, shade[i]);
        gfx_rect(cx, y + 17, AT(5, 6), 5, shade[i]);
        ui_tiny(cx + 8, y + 17, C_LGREY, "%s %d%%", who[i], part[i]);
        cx += AT(52, i ? 56 : 48);
    }
}

static void page_brief(const HubApp *app, const Menu *m)
{
    const Campaign *c = &app->c;
    const Offer *o = &app->offer;
    static MissionDef def;
    int i, x, w, y = TOP, rows = 0, gap = 7;

    if (o->story) {                          /* a story is for reading */
        while (rows < m->n && m->row[rows].act == A_TEXT) {
            ++rows;
        }
        if (rows * 8 <= END + GAP - TOP) {
            int step = AT(rows * 9 <= END + 2 - TOP ? 9 : 8, 8);

            for (i = 0; i < rows; ++i) {
                ui_word(PANE_X, y + i * step, m->row[i].text, m->row[i].color);
            }
        } else {
            read_rows(m, 0, PANE_X, y, WIDE, END - 5);
        }
        return;
    }
    procgen_generate_mission(&def, o->corp, o->sec, o->seed);
    ui_icon(PANE_X, y, def.objective_type == OBJ_DATA_SIPHON ? IC_DISK
             : def.objective_type == OBJ_SERVER_SABOTAGE ? IC_CONSOLE
             : def.objective_type == OBJ_ASSET_HEIST ? IC_VAULT : IC_RUNNER, 2,
             C_YELLOW);
    ui_word(PANE_X + AT(22, 24), y, objective_name[def.objective_type],
            C_WHITE);
    ui_tiny(PANE_X + AT(22, 24), y + AT(11, 9), C_CYAN, "%s, %s", corp_name[o->corp],
            district_name[def.district_id % CORP_COUNT]);
    ui_tiny(PANE_X, y + AT(23, 25), C_LGREY, "SECURITY %u", o->sec);
    ui_pips(PANE_X + AT(54, 48), y + AT(22, 25), o->sec, 10, AT(15, 16),
            o->sec >= 7 ? C_LRED : o->sec >= 4 ? C_YELLOW : C_LGREEN);

#ifdef GW_C64
    w = (27 - def.room_count) / def.room_count * 8;
    gap = def.room_count > 1
              ? (26 - def.room_count * (w / 8)) / (def.room_count - 1) * 8 : 0;
#else
    w = (WIDE - (def.room_count - 1) * 7) / def.room_count;
#endif
    for (i = 0; i < def.room_count; ++i) {
        int last = i + 1 == def.room_count;

        x = PANE_X + i * (w + gap);
        room_box(x, y + AT(33, 40), w, 40, gap, i, last);
        ui_icon(x + (w - 16) / 2, y + (last ? AT(44, 48) : AT(49, 56)),
                 last ? IC_VAULT : IC_ASK, 2, last ? C_YELLOW : C_MGREY);
        if (last) {
            char buf[24];

            snprintf(buf, sizeof buf, GLYPH_YEN "%u", def.vault_bonus);
            middle(x + 1, y + AT(63, 65), w - 2, C_YELLOW, buf);
#ifndef GW_C64
        } else {
            gfx_rect(x + w - 1, y + 50, 9, 6, C_BLACK);
            gfx_rect(x + w + 1, y + 52, 5, 2, C_LGREEN);
#endif
        }
    }
    draw_split(c, o, y + AT(80, 88));
    if (c->job.active && !same_job(c, o)) {
        ui_tiny(PANE_X, y + AT(109, 113), C_YELLOW, "FINISH OR DROP YOUR JOB FIRST.");
    }
}

/* A number that is better when there is more of it. */
static void stat(int x, int y, int icon, const char *what, int n, int max,
                 int w, int color)
{
    ui_icon(x, y - 1, icon, 1, C_LGREY);
    ui_tiny(x + 11, y, C_LGREY, "%s", what);
    ui_bar(x + AT(46, 48), y, w - AT(62, 65), n, max, color);
    ui_tiny(x + w - 12, y, C_WHITE, "%d", n);
}

#define STAT(n) (21 + (n) * AT(9, 8))

static void page_merc(const HubApp *app)
{
    const Campaign *c = &app->c;
    const SquadMember *s = &c->squad[app->seat];
    int max = campaign_max_hp(s->level), x = PANE_X + 72, y = TOP, i, k = 0;
    uint8_t chrome = campaign_cyber(c, s->name, s->level);

    portrait_draw(PANE_X, y, s->name, FACE_MERC, 2, s->hp ? C_LBLUE : C_RED,
                  chrome);
    ui_word(x, y, hub_specialty_name(campaign_specialty(s->name)), C_YELLOW);
    stars(PANE_X + WIDE - 41, y, s->level);
    ui_tiny(x, y + 11, C_LGREY, "XP %u", s->xp);
    ui_tiny(x + 40, y + 11, C_LGREY, "TAKES %u%% OF THE PAY",
            campaign_cut_pct(s->level));
    y -= AT(0, 4);                           /* a row of cells for each */
    stat(x, y + 21, IC_KIT, "HEALTH", s->hp, max, 136,
         hud_health_color(s->hp, max));
    stat(x, y + STAT(1), IC_AIM, "ATTACK", campaign_attack(s->level), 10, 136,
         C_CYAN);
    stat(x, y + STAT(2), IC_GUN, "DAMAGE", campaign_damage(s), 20, 136, C_CYAN);
    stat(x, y + STAT(3), IC_BOLT, "PIERCE", campaign_pierce(s), 10, 136,
         C_CYAN);
    stat(x, y + STAT(4), IC_ARMOR, "ARMOR", campaign_armor(s), 8, 136, C_CYAN);
    stat(x, y + STAT(5), IC_EYE, "SEARCH", campaign_search(s->name, s->level),
         CAM_SKILL_MAX, 136, C_LGREEN);
    stat(x, y + STAT(6), IC_LOCK, "LOCKS", campaign_locks(s->name, s->level),
         CAM_SKILL_MAX, 136, C_LGREEN);
    y = TOP;
    for (i = 0; i < CYB_COUNT; ++i) {
        if (chrome & (1u << i)) {
            ui_tiny(PANE_X, y + AT(71, 65) + LINE * k++, C_CYAN, "%s",
                    hub_cyber_name((uint8_t)i));
        }
    }
    if (s->level < CYB_SECOND) {
        ui_tiny(PANE_X, y + AT(71, 65) + LINE * k, C_MGREY, "CYBER AT LV %d",
                s->level < CYB_FIRST ? CYB_FIRST : CYB_SECOND);
    }
}

static void page_runner(const HubApp *app, const Menu *m)
{
    const Campaign *c = &app->c;
    int x = PANE_X + 72, y = TOP;

    portrait_draw(PANE_X, y, c->netrunner.handle, FACE_RUNNER, 2, C_LBLUE, 0);
    ui_word(x, y, "NETRUNNER", C_YELLOW);
    ui_tiny(x, y + 11, C_LGREY, "LEVEL %u", c->netrunner.level);
    ui_tiny(x + 40, y + 11, C_LGREY, "XP %u", c->netrunner.xp);
    ui_tiny(x + 74, y + 11, C_LGREY, "CRED %u", c->cred);
    y -= AT(0, 4);
    stat(x, y + STAT(0), IC_BOLT, "REFLEX", c->netrunner.ref, 10, 136, C_CYAN);
    stat(x, y + STAT(1), IC_DECK, "CPU", campaign_deck_cpu(c), 6, 136, C_CYAN);
    stat(x, y + STAT(2), IC_CHIP, "RAM", campaign_ram(c), 64, 136, C_CYAN);
    read_rows(m, FACE_ROWS, x, y + 50, 136, y + 82);
}

static void page_driver(const HubApp *app)
{
    const Driver *d = &app->c.driver;
    int x = PANE_X + 72, y = TOP;

    portrait_draw(PANE_X, y, d->name, FACE_DRIVER, 2, C_LBLUE, 0);
    ui_word(x, y, "THE DRIVER", C_YELLOW);
    stars(PANE_X + WIDE - 41, y, d->level);
    ui_tiny(x, y + 11, C_LGREY, "XP %u", d->xp);
    ui_tiny(x + 40, y + 11, C_LGREY, "TAKES %u%% OF THE PAY",
            campaign_driver_cut(&app->c));
    ui_tiny(x, y + 23, C_CYAN, "WHAT YOU KNOW ABOUT THEM");
}

#ifdef GW_C64
/* What moves on a page that has already been drawn. */
void tiles_tick(const HubApp *app)
{
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    if (app->screen == SCR_PHONE) {
        deaddrop_draw(PANE_X, TOP, app->tick);
    } else if (app->screen == SCR_GARAGE) {
        garage_draw(PANE_X, TOP, app->c.vehicle.chassis, app->c.vehicle.mods,
                    app->tick, 0);
    }
    gfx_noclip();
}
#endif

/* What is on the page besides what can be picked. */
static void draw_page(const HubApp *app, const Menu *m, const Row *r)
{
    const Vehicle *v = &app->c.vehicle;

    switch (app->screen) {
    case SCR_PHONE:
        deaddrop_draw(PANE_X, TOP, app->tick);
        break;
    case SCR_GARAGE:                         /* with what is under the cursor */
        garage_draw(PANE_X, TOP, (uint8_t)(v->chassis + (r->act == A_CHASSIS)),
                    (uint8_t)(r->act == A_MOD ? v->mods | 1 << r->arg
                                              : v->mods), app->tick, 1);
        break;
    case SCR_FIXER:  page_fixer(app, m); break;
    case SCR_BRIEF:  page_brief(app, m); break;
    case SCR_PREP:   page_prep(app, m); break;
    case SCR_INTEL:  page_intel(app, m); break;
    case SCR_PACK:   page_pack(&app->c); break;
    case SCR_MERC:   page_merc(app); break;
    case SCR_RUNNER: page_runner(app, m); break;
    case SCR_DRIVER: page_driver(app); break;
    case SCR_LOADOUT:                        /* the first row is a heading */
        ui_tiny(PANE_X, TOP + 1, C_LGREY, "%s", m->row[0].text + 2);
        break;
    default:
        if (m->n && m->row[0].act == A_TEXT) {
            read_rows(m, 0, PANE_X, TOP + 1, WIDE, TOP + 20);
        }
        break;
    }
}

/* --- the card ------------------------------------------------------------- */

#define CARD_END (CARD_Y + CARD_H - 8)   /* the last line on it starts here */

/* A paragraph. A warning is on a tag: red letters would not stand out. */
static int say_card(int y, int color, const char *s)
{
    int tag = color == C_LRED ? C_RED : color == C_ORANGE ? C_ORANGE : -1;

    if (color == C_MGREY || color == C_LBLUE) {
        color = C_LGREY;
    }
    while (*s) {
        int n = ui_tiny_fit(s, IN_W);

        if (y > CARD_END) {
            cut = 1;
            break;
        }
        if (tag >= 0) {
            gfx_rect(AT(IN_X - 1, IN_X), AT(y - 1, (y + 2) & ~7),
                     AT(ui_tiny_wide(s, n) + 1, 96), AT(7, 8), tag);
        }
        ui_tiny(IN_X, y, tag >= 0 ? C_WHITE : color, "%.*s", n, s);
        for (s += n; *s == ' '; ++s) {
        }
        y += LINE;
    }
    return y;
}

/* What the page says about the pick. Lines that only broke to fit the old
 * list are put back together. */
static void card_info(const Menu *m, int y)
{
    char all[256];
    int i;

    for (i = 0; i < m->lines; ++i) {
        size_t n;

        snprintf(all, sizeof all, "%s", m->info[i]);
        while (i + 1 < m->lines && m->info_color[i] == C_MGREY &&
               m->info_color[i + 1] == C_MGREY && (n = strlen(all)) > 14 &&
               !strchr(".!?%", all[n - 1]) && !strchr(m->info[i + 1], ':')) {
            ++i;
            snprintf(all + n, sizeof all - n, " %s", m->info[i]);
        }
        y = say_card(y, m->info_color[i], all) + GAP;
    }
}

/* A name at the head of the card, over two lines if it has to be. */
static int card_name(int y, int color, const char *s)
{
    if ((int)strlen(s) * 8 <= IN_W) {
        ui_word(IN_X, y, s, color);
        return y + AT(11, 8);
    }
    return ui_para(IN_X, y + 1, IN_W, LINE, y + 9, color, s) + AT(3, -1);
}

/* n of max as a bar, and as it will be. */
static int gauge(int y, const char *what, int now, int next, int max)
{
    int color = next > now ? C_LGREEN : next < now ? C_LRED : C_WHITE;
    int w = 40, low = next < now ? next : now, high = next < now ? now : next;

    ui_tiny(IN_X, y, C_LGREY, "%s", what);
#ifdef GW_C64                                /* the difference a cell or more */
    ui_part(IN_X + 40, y, w, w * (low > max ? max : low) / max,
            w * (high > max ? max : high) / max, C_LGREY, color);
#else
    gfx_rect(IN_X + 34, y, w, 5, C_BLACK);
    gfx_rect(IN_X + 34, y, w * (high > max ? max : high) / max, 5, color);
    gfx_rect(IN_X + 34, y, w * (low > max ? max : low) / max, 5, C_LGREY);
#endif
    ui_tiny(IN_X + AT(78, 82), y, color == C_LRED ? C_YELLOW : color, "%d",
            next);
    return y + AT(9, 8);
}

/* A piece of gear: what it does, against now if that is known, and for each of
 * the crew if it is on sale. */
static void card_gear(const HubApp *app, uint8_t gear, uint8_t now, int shop)
{
    const Campaign *c = &app->c;
    int t = PG_GEAR_TIER(gear) - 1, u = now ? PG_GEAR_TIER(now) - 1 : t, i;
    int y = card_name(CARD_Y + AT(4, 0), C_YELLOW, hub_gear_name(gear));
    int kind = PG_GEAR_KIND(gear), mod = campaign_roll_mod(gear), spare = 0;

    ui_tiny(IN_X, y, C_WHITE, "TIER %d", t + 1);
    ui_tiny(IN_X + 32, y, PG_GEAR_COND(gear) ? C_YELLOW : C_LGREEN, "%s",
            cond_name[PG_GEAR_COND(gear)]);
    y += 8;
    ui_rule(y);
    y += AT(4, 9);
    if (kind == GEAR_WEAPON) {
        y = gauge(y, "DAMAGE", gear_dmg[u], gear_dmg[t], 16);
        y = gauge(y, "PIERCE", gear_pierce[u], gear_pierce[t], 6);
    } else if (kind == GEAR_ARMOR) {
        y = gauge(y, "ARMOR", u + 1, t + 1, 5);
    } else {
        y = gauge(y, "RAM", gear_ram[u], gear_ram[t], 40);
        y = gauge(y, "CPU", u, t, 4);
        y = gauge(y, "PROGRAMS", gear_prog[u], gear_prog[t], 3);
        y = gauge(y, "THRUST", 60 + u * 20, 60 + t * 20, 140);
        y = gauge(y, "DAEMONS", u >= 3 ? 3 : u >= 1 ? 2 : 1,
                  t >= 3 ? 3 : t >= 1 ? 2 : 1, 3);
    }
    if (mod) {
        ui_tiny(IN_X, y, C_YELLOW, "%d TO ROLLS%s", mod,
                PG_GEAR_COND(gear) == BJ_COND_JUNK ? ", GLITCHES" : "");
        y += 8;
    }
    if (!shop) {
        for (i = 0; i < CAM_STASH_MAX; ++i) {
            spare += c->stash[i] && PG_GEAR_KIND(c->stash[i]) == kind;
        }
        if (app->screen == SCR_SELL) {
            y += GAP;
            ui_tiny(IN_X, y, C_LGREY, "THEY PAY");
            ui_text(IN_X + 40, y - 1, C_YELLOW, GLYPH_YEN "%lu",
                    (unsigned long)hub_sell_price(gear));
            if (kind != GEAR_DECK) {         /* they fill the card       */
                say_card(y + AT(11, 8), C_LGREY, "HALF OF WHAT IT COSTS.");
            }
        } else if (app->screen == SCR_RIGS) {
            return;
        } else if (app->screen != SCR_PICK) {
            char buf[COLS + 1];

            snprintf(buf, sizeof buf, "%d IN THE STASH TO SWAP IT FOR.",
                     spare);
            say_card(y + GAP, spare ? C_LGREEN : C_LGREY,
                     spare ? buf : "NOTHING IN THE STASH TO SWAP IT FOR.");
        } else {
#ifdef CAM_POCKETS
            SquadMember s = c->squad[app->seat];

            s.armor = gear;
            if (kind == GEAR_ARMOR &&
                campaign_load_of(&s) > campaign_carry(&s)) {
                say_card(y + GAP, C_ORANGE, "TOO HEAVY FOR ALL THAT IS IN "
                         "THEIR POCKETS");
                return;
            }
#endif
            say_card(y + GAP, C_LGREY, "WHAT IS IN USE GOES TO THE STASH.");
        }
        return;
    }
    if (kind == GEAR_DECK) {
        return;
    }
    for (i = 0; i < CAM_SQUAD_MAX && y <= CARD_END; ++i) {
        SquadMember s;
        int was, is;

        s = c->squad[i];                     /* not above: cc65 can't */
        if (!s.level) {
            continue;
        }
        was = kind == GEAR_WEAPON ? campaign_damage(&s) : campaign_armor(&s);
        if (kind == GEAR_WEAPON) {
            s.weapon = gear;
        } else {
            s.armor = gear;
        }
        is = kind == GEAR_WEAPON ? campaign_damage(&s) : campaign_armor(&s);
        ui_tiny(IN_X, y, C_WHITE, "%s", s.name);
        ui_tiny(IN_X + 50, y, is > was ? C_LGREEN : C_LGREY, "%d > %d", was,
                is);
        y += LINE;
    }
}

#ifdef CAM_POCKETS
/* Something for a pocket: what it does, and who could carry it. */
static void card_pocket(const HubApp *app, const Row *r, uint8_t gear)
{
    const Campaign *c = &app->c;
    const SquadMember *s = &c->squad[app->seat];
    int y = CARD_Y + 4, i, spare = 0;
    uint8_t can = campaign_gear_can(gear);

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        spare += gear ? c->stash[i] == gear : campaign_is_pocket(c->stash[i]);
    }
    if (!gear) {                             /* an empty pocket */
        int left = campaign_carry(s) - campaign_load_of(s);
        char buf[COLS + 1];

        y = card_name(y, C_YELLOW, left ? "EMPTY POCKET" : "NO ROOM");
        ui_rule(y);
        snprintf(buf, sizeof buf, "THEY CARRY %u OF %u. ARMOR WEIGHS %u.",
                 campaign_load_of(s), campaign_carry(s),
                 campaign_weight(s->armor));
        y = say_card(y + 4, C_WHITE, buf) + GAP;
        if (!left) {
            say_card(y, C_LGREY, "LIGHTER ARMOR MAKES ROOM FOR A MASK, A VISOR "
                     "AND THE LIKE.");
        } else {
            snprintf(buf, sizeof buf, "%d IN THE STASH.", spare);
            say_card(y, spare ? C_LGREEN : C_LGREY, spare ? buf
                     : "NONE IN THE STASH. THE SHADOW-MARKET HAS POCKET GEAR.");
        }
        return;
    }
    y = card_name(y, C_YELLOW, hub_gear_name(gear));
    ui_tiny(IN_X, y, C_WHITE, "WEIGHS %u", campaign_weight(gear));
    if (PG_GEAR_KIND(gear) == GEAR_PROTO) {
        ui_tiny(IN_X + 42, y, C_CYAN, "PROTOTYPE");
    }
    y += 8;
    ui_rule(y);
    y += 4;
    for (i = 0; i < 5; ++i) {
        if (can & (1u << i)) {
            y = say_card(y, C_WHITE, hub_pocket_what((uint8_t)i, 0));
            y = say_card(y, C_LGREEN, hub_pocket_what((uint8_t)i, 1));
        }
    }
    y += GAP;
    if (r->act == A_EQUIP) {
        uint8_t says = campaign_pocket_try(c, r->arg, app->seat, app->pocket);

        if (says == POCKET_HEAVY) {
            say_card(y, C_ORANGE, "TOO HEAVY FOR THEM");
        } else if (says == POCKET_TWICE) {
            say_card(y, C_ORANGE, "THEY HAVE ONE");
        }
        return;
    }
    if (r->act != A_BUY_GEAR) {
        return;
    }
    if (spare) {
        ui_tiny(IN_X, y, C_LGREEN, "%d IN THE STASH", spare);
        y += LINE;
    }
    for (i = 0; i < CAM_SQUAD_MAX && y <= CARD_END; ++i) {
        s = &c->squad[i];
        if (!s->level) {
            continue;
        }
        can = campaign_can(s) & campaign_gear_can(gear);
        spare = campaign_load_of(s) + campaign_weight(gear) <=
                campaign_carry(s) && !(s->pocket[0] && s->pocket[1]);
        ui_tiny(IN_X, y, C_WHITE, "%s", s->name);
        ui_tiny(IN_X + 50, y, can || spare ? C_LGREEN : C_LGREY, "%s",
                can ? "HAS ONE" : spare ? "HAS ROOM" : "NO ROOM");
        y += LINE;
    }
}
#endif

/* A job: what it is, how hard, and what is in it for you. */
static void card_job(const HubApp *app, const Offer *o)
{
    const Campaign *c = &app->c;
    static MissionDef def;
    uint32_t pay = hub_pay(c, o->sec), keep;
    unsigned took = hub_cut(c, o->fixer);
    int y = card_name(CARD_Y + AT(4, 0), C_YELLOW, corp_name[o->corp]), color;
    char buf[COLS + 1];

    procgen_generate_mission(&def, o->corp, o->sec, o->seed);
    ui_tiny(IN_X, AT(y - 1, y), C_CYAN, "%s", o->story
            ? story_mission(o->story, c->story_part)->title
            : objective_name[def.objective_type]);
    y += AT(8, 9);
    ui_tiny(IN_X, y, C_LGREY, "SEC %u", o->sec);
    ui_pips(IN_X + 28, y, o->sec, 10, 6,
            o->sec >= 7 ? C_LRED : o->sec >= 4 ? C_YELLOW : C_LGREEN);
    y += AT(10, 8);
    ui_rule(y);
    keep = pay - pay * took / 100 - pay * campaign_payroll_pct(c) / 100 -
           pay * campaign_driver_cut(c) / 100;
    if (campaign_driver_has(c, DRV_EXPENSES)) {
        keep = keep > DRV_EXPENSE ? keep - DRV_EXPENSE : 0;
    }
    ui_tiny(IN_X, y + AT(4, 8), C_LGREY, "YOU KEEP");
    ui_text(IN_X, y + AT(11, 15), C_YELLOW, GLYPH_YEN "%lu",
            (unsigned long)keep);
    ui_tiny(IN_X + 58, y + AT(4, 8), C_LGREY, "OF");
    ui_tiny(IN_X + 58, y + AT(13, 16), C_LGREY, GLYPH_YEN "%lu",
            (unsigned long)pay);
    y += AT(23, 24);
    if (sysop_line(c, o, same_job(c, o) ? c->job.data : 0, buf, sizeof buf,
                   &color)) {
        y = say_card(y, color, buf) + GAP;
    }
    if (same_job(c, o)) {
        y = say_card(y, C_LGREEN, "THIS IS YOUR JOB.") + GAP;
    } else if (c->job.active) {
        y = say_card(y, C_YELLOW, "YOU ALREADY HAVE A JOB.") + GAP;
    }
    if (!crew_count(c)) {
        say_card(y, C_LRED, "NO CREW! HIRE AT THE BAR.");
    } else if (hub_risk(c, o->sec, o->story) != RISK_NONE) {
        int hard = hub_risk(c, o->sec, o->story) == RISK_TOO_HARD;

        say_card(y, hard ? C_LRED : C_ORANGE, hard ? "TOO HARD FOR THIS CREW"
                                                   : "RISKY FOR THIS CREW");
    }
}

/* Somebody: the face, the trade and what they are good at. */
static void card_who(const HubApp *app, const Menu *m, const Row *r,
                     const Who *w)
{
    const Campaign *c = &app->c;
    const char *name = r->act == A_FIXER ? hub_fixer_name(r->arg) : w->name;
    int y = CARD_Y + AT(4, 0), i, spec = campaign_specialty(w->name);
    uint8_t chrome;

    face(app, w, IN_X, y, 1, C_LGREEN);
    ui_name(SIDE_X, y + AT(1, 0), SIDE_W, C_WHITE, name);
    if (r->act == A_FIXER) {
        ui_tiny(SIDE_X, y + AT(12, 9), C_CYAN, "TAKES %u%%",
                hub_cut(c, r->arg));
        ui_tiny(SIDE_X, y + AT(20, 17), C_LGREY, "TRUST");
        ui_pips(SIDE_X, y + AT(27, 25), c->trust[r->arg],
                campaign_fixer_needs(r->arg), 7, C_LGREEN);
    } else {
        ui_tiny(SIDE_X, y + AT(12, 9), C_CYAN, "%s",
                w->kind == FACE_DRIVER ? "DRIVER"
                : w->kind == FACE_RUNNER ? "NETRUNNER"
                : hub_specialty_name((uint8_t)spec));
        stars(SIDE_X, y + AT(20, 16), w->level);
        if (w->kind != FACE_RUNNER) {
            ui_tiny(SIDE_X, y + AT(30, 25), C_LGREY, "TAKES %u%%",
                    w->driver ? campaign_driver_rate(w->driver)
                              : campaign_cut_pct((uint8_t)w->level));
        }
    }
    y += AT(37, 33);
    ui_rule(y);
    y += AT(4, 8);
    if (w->kind != FACE_MERC || w->away || r->act == A_MERC) {
        card_info(m, y);
        return;
    }
    y = say_card(y, C_WHITE, spec_what[spec]) + GAP;
    ui_tiny(IN_X, y, C_LGREY, "HEALTH %u",
            campaign_max_hp((uint8_t)w->level));
    ui_tiny(IN_X + 50, y, C_LGREY, "ATTACK +%u",
            campaign_attack((uint8_t)w->level));
    y += 8;
    ui_tiny(IN_X, y, C_LGREY, "SEARCH");
    ui_pips(IN_X + 34, y, campaign_search(w->name, (uint8_t)w->level),
            CAM_SKILL_MAX, 7, C_LGREEN);
    y += 8;
    ui_tiny(IN_X, y, C_LGREY, "LOCKS");
    ui_pips(IN_X + 34, y, campaign_locks(w->name, (uint8_t)w->level),
            CAM_SKILL_MAX, 7, C_LGREEN);
    y += 8;
    chrome = campaign_cyber(c, w->name, (uint8_t)w->level);
    for (i = 0; i < CYB_COUNT && y <= CARD_END; ++i) {
        if (chrome & (1u << i)) {
            ui_tiny(IN_X, y, C_CYAN, "%s", hub_cyber_name((uint8_t)i));
            y += LINE;
        }
    }
}

/* Everyone the backdoor saw, all told. */
static void card_site(const Campaign *c)
{
    const Site *s = survey(c);
    int i, y = CARD_Y + AT(5, 1);
    static const struct { uint8_t icon, color; char what[10]; } who[4] = {
        { IC_GUARD, C_LRED, "GUARD" },
        { IC_BOT, C_CYAN, "BOT" },
        { IC_TURRET, C_ORANGE, "TURRET" },
        { IC_ARMOR, C_LGREY, "TOP ARMOR" }
    };
    int many[4], kinds = 4;

    many[0] = s->humans;
    many[1] = s->machines;
    many[2] = s->turrets;
    many[3] = s->armor;

    ui_tiny(IN_X, y, C_YELLOW, "WAITING FOR YOU");
    ui_rule(y + 8);
    y += AT(13, 16);
    if (!(c->job.intel & INTEL_DONE)) {
        y = say_card(y, C_LGREY, "NOBODY KNOWS YET.") + GAP;
        say_card(y, C_WHITE, "PLANT THE BACKDOOR TO FIND OUT.");
        return;
    }
    if (c->job.data < 1) {                   /* only heads were counted */
        kinds = 1;
    }
#ifdef GW_C64
    y = CARD_Y + 24;
#endif
    for (i = 0; i < 4; ++i, y += AT(18, 16)) {
        if (i >= kinds) {
            ui_icon(IN_X, y, IC_ASK, 2, C_LBLUE);
            ui_tiny(IN_X + 38, y + 5, C_LGREY, "NOT SEEN");
            continue;
        }
        ui_icon(IN_X, y, who[i].icon, 2, many[i] ? who[i].color : C_MGREY);
        ui_text(IN_X + 22, y + 4, C_WHITE, "%d", many[i]);
        ui_tiny(IN_X + 38, y + 5, C_LGREY, "%s%s", who[i].what,
                i < 3 && many[i] != 1 ? "S" : "");
    }
}

/* A Sys-Op to fight, and what there is to know. */
static void card_rival(const Campaign *c, const Menu *m, const Row *r)
{
    int y = CARD_Y + AT(16, 8), sec = r->arg - 1 == DS_ARCHITECT
                                          ? 10 : c->job.sec;

    ui_word(IN_X, CARD_Y + AT(4, 0), r->text, C_YELLOW);
    gfx_rect(IN_X, y, AT(46, 56), AT(49, 56), C_BLACK);
    duel_draw_sysop(IN_X + AT(23, 28), y + AT(48, 47), (uint8_t)(r->arg - 1));
    ui_tiny(BY_X, y + AT(2, 1), C_LGREY, "SECURITY");
    ui_text(BY_X, y + AT(10, 8), C_WHITE, "%d", sec);
    ui_tiny(BY_X, y + AT(26, 25), C_LGREY, "FIRST");
    ui_tiny(BY_X, y + AT(33, 33), C_LGREY, "TO %d", MIS_ROUNDS);
    y += AT(52, 57);
    card_info(m, y);
}

static void draw_card(const HubApp *app, const Menu *m, const Row *r)
{
    const Campaign *c = &app->c;
    int y;
    Offer o;
    Who w;

    ui_card(app->confirm && is_red(r) ? C_RED : C_LBLUE);
    if (app->screen == SCR_BRIEF && !(app->confirm && is_red(r))) {
        card_job(app, &app->offer);
        return;
    }
    if (r->act == A_OFFER && row_offer(c, r->arg, &o)) {
        card_job(app, &o);
        return;
    }
#ifdef CAM_POCKETS
    if (r->act == A_BUY_GEAR && campaign_is_pocket(r->arg)) {
        card_pocket(app, r, r->arg);
        return;
    }
    if (r->act == A_SWAP && r->arg >= GEAR_POCKET) {
        card_pocket(app, r, worn(app, r));
        return;
    }
    if ((r->act == A_SELL || r->act == A_EQUIP) &&
        campaign_is_pocket(c->stash[r->arg])) {
        card_pocket(app, r, c->stash[r->arg]);
        return;
    }
    if (r->act == A_UNPOCKET) {
        card_pocket(app, r, c->squad[app->seat].pocket[app->pocket]);
        return;
    }
#endif
    if (r->act == A_BUY_GEAR) {
        card_gear(app, PG_GEAR(app->kind, r->arg, app->cond),
                  app->kind == GEAR_DECK ? c->deck.gear : 0, 1);
        return;
    }
    if (r->act == A_RIG) {
        card_gear(app, rig(app, r), c->deck.gear, 0);
        return;
    }
    if (r->act == A_DRILL && r->arg) {
        card_rival(c, m, r);
        return;
    }
    if (r->act == A_SELL) {
        card_gear(app, c->stash[r->arg], 0, 0);
        return;
    }
    if (r->act == A_DECK || r->act == A_SWAP) {
        card_gear(app, worn(app, r), 0, 0);
        return;
    }
    if (app->screen == SCR_INTEL) {
        card_site(c);
        return;
    }
    if (r->act == A_EQUIP) {
        const SquadMember *s = &c->squad[app->seat];

        card_gear(app, c->stash[r->arg], app->kind == GEAR_DECK ? c->deck.gear
                  : app->kind == GEAR_WEAPON ? s->weapon : s->armor, 0);
        return;
    }
    if (who_is(app, r, &w)) {
        card_who(app, m, r, &w);
        return;
    }
    y = CARD_Y + AT(5, 8);
    ui_icon(IN_X, y, pic(app, r), 2,
            is_red(r) ? AT(C_LRED, C_WHITE) : C_YELLOW);
    {
        const char *s = r->act == A_BUY_ITEM ? hub_item_name(r->arg)
                      : r->act == A_SOFTWARE ? HUB_STOCK[r->arg].name
                      : r->act == A_REPAIR ? hub_gear_name(gear_at(c, r->arg))
                      : r->act == A_MOD ? hub_mod_name((uint8_t)(1u << r->arg))
                      : r->act == A_CHASSIS
                          ? hub_chassis_name((uint8_t)(c->vehicle.chassis + 1))
                      : r->act == A_INSTALL ? hub_payload_name(r->arg)
                      : r->act == A_CONDITION ? "CONDITION"
                      : app->screen == SCR_CREW && r->act == A_GO &&
                        r->arg == SCR_RICK && r->text[0] < 'A' ? "AN OPEN SEAT"
                      : r->act == A_PROGRAM ? "YOUR ATTACK"
                      : r->act == A_TRACK ? "YOUR MUSIC"
                      : r->act == A_LEVEL ? "SECURITY"
                      : r->act == A_PACE ? "DIFFICULTY"
                      : r->act == A_DAEMON ? daemon_name[r->arg % 3]
                      : r->text;

        ui_para(IN_X + 21, y + AT(ui_tiny_wide(s, COLS) > IN_W - 21 ? 2 : 6, 1),
                IN_W - 21, LINE, y + 16, C_WHITE, s);
    }
    ui_rule(y + AT(21, 17));
    card_info(m, y + AT(26, 25));
}

/* --- all of it ------------------------------------------------------------ */

static void draw_top(const HubApp *app, const Menu *m)
{
    const Campaign *c = &app->c;
    int hot = c->trace >= 60, spares;

    gfx_rect(0, 0, SCREEN_W, 16, C_BLUE);
    ui_word(0, 0, m->title, C_CYAN);
    if (tab_count(app->screen) < HUD_TABS) {
        ui_word(160, 0, "NOTHING HERE COUNTS", C_YELLOW);
        ui_text(0, 8, C_WHITE, "%s", c->netrunner.handle);
        ui_text(112, 8, C_LGREEN, "SEC%u", c->job.sec);
        ui_text(160, 8, C_WHITE, "DECK T%u %s", campaign_deck_tier(c),
                cond_name[PG_GEAR_COND(c->deck.gear)]);
        return;
    }
    ui_text(160, 0, C_WHITE, "DAY%u", c->day);
    ui_text(224, 0, hot ? C_LRED : C_YELLOW, "TRACE");
#ifdef GW_C64
    ui_bar(265, 1, 22, c->trace, 100, hot ? C_LRED : C_LGREEN);
#else
    hud_bar(267, 1, 22, 6, c->trace, 100, hot ? C_LRED : C_LGREEN);
#endif
    ui_text(AT(292, 288), 0, hot ? C_LRED : C_WHITE, "%u%%", c->trace);
    if (c->nuyen < 1000000u) {
        ui_text(0, 8, C_YELLOW, GLYPH_YEN "%lu", (unsigned long)c->nuyen);
    } else {
        ui_text(0, 8, C_YELLOW, GLYPH_YEN "%luK",
                (unsigned long)(c->nuyen / 1000u));
    }
    if (app->debug) {
        ui_word(64, 8, "F5 WIN  F6 CASH  F7 REP", C_ORANGE);
        return;
    }
    ui_text(64, 8, C_WHITE, "L%u", c->netrunner.level);
    ui_text(88, 8, C_LBLUE, "CR%u", c->cred);
    ui_icon(AT(132, 128), 8, IC_BOMB, 1, C_LGREEN);
    ui_text(AT(141, 136), 8, C_LGREEN, "%u", c->items[ITEM_FRAG]);
    ui_icon(AT(153, 152), 8, IC_BOLT, 1, C_LGREEN);
    ui_text(AT(162, 160), 8, C_LGREEN, "%u", c->items[ITEM_EMP]);
    ui_icon(AT(174, 176), 8, IC_KIT, 1, C_LGREEN);
    ui_text(AT(183, 184), 8, C_LGREEN, "%u", c->items[ITEM_REPAIR_KIT]);
    spares = stash_count(c);
    hot = spares == CAM_STASH_MAX;
    ui_icon(AT(195, 192), 8, IC_CRATE, 1, hot ? C_LRED : C_LGREY);
    ui_text(AT(204, 200), 8, hot ? C_LRED : C_WHITE, "%d", spares);
    ui_word(224, 8, "JOB", C_YELLOW);
    ui_word(256, 8, c->job.active ? short_corp[c->job.corp] : "NONE",
            c->job.active ? C_WHITE : C_LGREY);
}

static void draw_tabs(const HubApp *app)
{
    static const uint8_t icon[HUD_TABS] = {
        IC_JOBS, IC_SHOP, IC_CREW, IC_DISH
    };
    static const char *const word[HUD_TABS] = {
        "JOB", "SHOP", "CREW", "PHONE"
    };
    static const uint8_t drill_icon[3] = { IC_PLAY, IC_DECK, IC_CHIP };
    static const char *const drill_word[3] = {
        "MINIGAMES", "DECK", "PROGRAMS"
    };
    int i, open = tab_of(app->screen), n = tab_count(app->screen);
    const uint8_t *icons = n < HUD_TABS ? drill_icon : icon;
    const char *const *words = n < HUD_TABS ? drill_word : word;

    for (i = 0; i < n; ++i) {
        int x = AT_X(i, n, n < HUD_TABS ? 70 : TAB_W), on = app->panel == i + 1;
        int wide = AT_W(i, n, n < HUD_TABS ? 68 : TAB_W - 1);
        int ink = on ? C_BLACK : i == open ? AT(C_WHITE, C_BLACK)
                                           : AT(C_LGREY, C_MGREY);
        int w = ui_tiny_wide(words[i], 9) + 11, in = x + (wide - w) / 2;

        gfx_rect(x, TABS_Y, wide, TABS_H,
                 on ? C_YELLOW : i == open ? C_LBLUE : C_BLACK);
        if (!on && i != open) {
            hud_box(x, TABS_Y, wide, TABS_H, AT(C_DGREY, C_MGREY));
        }
        hud_icon(in, TABS_Y + 2, icons[i], 1,
                 i == open && !on ? AT(C_YELLOW, C_BLACK) : ink);
        ui_loose(in + 12, TABS_Y + 4, ink, words[i]);
    }
}

void tiles_kit(const Campaign *c)
{
    static const char *const shot[BJ_ATK_COUNT] = {
        "PULSE SHOT", "PIERCE BEAM", "ARC WAVE"
    };
    static const uint8_t icon[3] = { IC_SKIP, IC_CLOCK, IC_MOVE };
    int i, x, y, color;

    mission_ui_strip_at(0, &x, &y);
    ui_icon(x + AT(1, 0), y, IC_DECK, 2, C_CYAN);
    ui_tiny(x + 19, y + 2, C_WHITE, "DECK T%u", campaign_deck_tier(c));
    ui_tiny(x + 19, y + 9, C_MGREY, "%s", cond_name[PG_GEAR_COND(c->deck.gear)]);
    mission_ui_strip_at(UI_SLOT_DRV, &x, &y);
    ui_icon(x + AT(1, 0), y, IC_PLAY, 2, c->deck.autorun_tier ? C_ORANGE
                                                               : C_DGREY);
    ui_tiny(x + 19, y + 2, C_WHITE, "AUTORUN");
    ui_tiny(x + 19, y + 9, C_MGREY, c->deck.autorun_tier ? "VERSION %u" : "NONE",
            c->deck.autorun_tier);
    mission_ui_strip_at(1, &x, &y);
    ui_icon(x + AT(1, 0), y, IC_BOLT, 2, C_YELLOW);
    ui_tiny(x + 19, y + 2, C_WHITE, "%s",
            shot[c->deck.attack_program % BJ_ATK_COUNT]);
    ui_tiny(x + 19, y + 9, C_MGREY, "YOUR SHOT");
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        color = daemon_color(c, i);
        mission_ui_strip_at(2 + i, &x, &y);
        ui_icon(x + AT(1, 0), y, icon[i], 2,
                color == C_LGREEN ? C_LGREEN : C_DGREY);
        ui_tiny(x + 19, y + 2, color == C_LGREEN ? C_WHITE : C_MGREY, "%s",
                daemon_name[i]);
        ui_tiny(x + 19, y + 9, color == C_YELLOW ? C_YELLOW : C_MGREY, "%s",
                color == C_LGREEN ? "ON"
                : color == C_YELLOW ? "NO ROOM" : "OFF");
    }
}

/* The page and the tabs over it. When only the cursor has moved, no more is
 * drawn than where it was and where it is. */
static int pane(const HubApp *app, const Menu *m, int sel)
{
    static uint8_t was, was_tab;
    int i, fresh = gfx_panel(PN_PANE);

    if (fresh || app->panel != was_tab) {
        draw_tabs(app);
    }
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    if (fresh) {
        draw_page(app, m, &m->row[sel]);
    }
    for (i = 0; i < m->n; ++i) {
        if (tile[i].look && !tile[i].hidden &&
            (fresh || i == sel || i == was)) {
            draw_tile(app, &m->row[i], &tile[i], i == sel && !app->panel);
        }
    }
    if (more && fresh) {
        ui_tiny(MORE_X + 12, FOOT_Y + 5, C_YELLOW, "MORE BELOW");
    }
    gfx_noclip();
    was = (uint8_t)sel;
    was_tab = app->panel;
    return fresh;
}

int tiles_draw(const HubApp *app, const Menu *m, int sel)
{
    const Campaign *c = &app->c;
    int i, marked = HUD_NO_SLOT, screen = app->screen;
    uint8_t hp[CAM_SQUAD_MAX], sum[4];

    cut = 0;
    gfx_mix(c, sizeof *c);
    gfx_take(sum);

    gfx_mix(sum, sizeof sum);
    gfx_mix(m->title, sizeof m->title);
    gfx_mix(&app->debug, sizeof app->debug);
    if (gfx_panel(PN_TOP)) {
        draw_top(app, m);
    }

    gfx_mix(sum, sizeof sum);
    gfx_mix(&app->screen, sizeof app->screen);
    gfx_mix(&app->scroll, 2);                /* and confirm */
    gfx_mix(&app->prepping,
            offsetof(HubApp, tick) - offsetof(HubApp, prepping));
    if (screen == SCR_GARAGE) {              /* the picture depends on it */
        gfx_mix(&sel, sizeof sel);
    }
    if (pane(app, m, sel)) {
        gfx_forget(PN_RAIL);                 /* its sprites are gone */
#ifdef GW_C64
        card_spr = 0;
#endif
    }

    gfx_mix(app, offsetof(HubApp, tick));
    if (gfx_panel(PN_RAIL)) {
#ifdef GW_C64
        uint8_t others = spr_on &= (uint8_t)~card_spr;

        draw_card(app, m, &m->row[sel]);
        card_spr = spr_on & (uint8_t)~others;
#else
        draw_card(app, m, &m->row[sel]);
#endif
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        hp[i] = c->squad[i].level ? c->squad[i].hp : 0;
    }
    if (screen == SCR_LOADOUT || screen == SCR_RUNNER ||
        (screen == SCR_PICK && app->kind == GEAR_DECK)) {
        marked = UI_SLOT_DECK;
    } else if (screen == SCR_MERC || screen == SCR_PICK ||
               screen == SCR_REPLACE) {
        marked = 1 + app->seat;
    } else if (screen == SCR_DRIVER) {
        marked = UI_SLOT_DRV;
    }
    gfx_mix(sum, sizeof sum);
    gfx_mix(&marked, sizeof marked);
    if (gfx_panel(PN_BOTTOM)) {
        if (tab_count(screen) < HUD_TABS) {
            tiles_kit(c);
        } else {
            ui_strip(c, hp, marked, 0);
        }
    }
    gfx_mix(app->log, sizeof app->log);
    if (gfx_panel(PN_LOG)) {
        ui_log(app->log[0], sizeof app->log[0], HUB_LOG);
    }
    return cut;
}

#endif
