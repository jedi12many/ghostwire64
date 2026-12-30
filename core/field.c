/* The ground a fight is on. See field.h. */
#include "field.h"

#include "mission.h"

/* Each place a row at a time: _ floor, U raised, W tall, C low cover. Both
 * sides start on the same cells everywhere, so those are floor in every one
 * (see test_ground). Four cells to a byte, for the small machine. */
#define _ 0
#define U 1
#define W 2
#define C 3
#define R(a, b, c, d, e, f, g, h, i, j, k, l) \
    { a | b << 2 | c << 4 | d << 6, e | f << 2 | g << 4 | h << 6, \
      i | j << 2 | k << 4 | l << 6 }

static const uint8_t maps[PLACE_COUNT][FIELD_ROWS][FIELD_COLS / 4] = {
    {   /* ALLEY */
        R(_, _, _, W, W, _, _, _, _, _, _, _),
        R(_, _, _, C, _, _, _, _, C, _, _, _),
        R(_, _, _, _, _, C, _, _, _, _, _, _),
        R(_, _, C, _, _, _, _, _, C, _, _, _),
        R(_, _, _, _, W, W, _, _, _, _, _, _)
    },
    {   /* GARAGE: two cells to a car */
        R(_, _, C, _, _, C, _, _, C, _, _, _),
        R(_, _, C, _, _, C, _, _, C, _, _, _),
        R(_, _, _, _, _, W, _, _, _, _, _, _),
        R(_, _, _, C, _, _, _, C, _, _, _, _),
        R(_, _, _, C, _, _, _, C, _, _, _, _)
    },
    {   /* YARD */
        R(_, _, _, _, W, W, _, _, _, _, _, _),
        R(_, _, C, _, _, _, _, _, C, _, _, _),
        R(_, _, _, _, W, W, _, _, _, _, _, _),
        R(_, _, _, _, _, _, _, _, C, _, _, _),
        R(_, _, W, W, _, _, _, _, C, _, _, _)
    },
    {   /* LOBBY */
        R(_, _, _, _, _, _, _, _, _, _, _, _),
        R(_, _, _, W, _, _, _, W, C, _, _, _),
        R(_, _, _, _, _, _, C, _, _, _, _, _),
        R(_, _, _, W, _, _, _, W, C, _, _, _),
        R(_, _, _, _, _, _, _, _, _, _, _, _)
    },
    {   /* HALL */
        R(_, W, W, W, _, W, W, _, W, W, W, _),
        R(_, _, _, _, _, _, C, _, _, _, _, _),
        R(_, _, _, C, _, _, _, _, _, _, _, _),
        R(_, _, _, _, _, _, _, _, C, _, _, _),
        R(_, W, W, W, _, W, W, _, W, W, _, _)
    },
    {   /* STAIRS */
        R(_, _, C, _, _, _, _, C, U, U, U, U),
        R(_, _, _, _, C, _, _, _, U, U, U, U),
        R(_, _, _, _, _, _, _, _, U, U, U, U),
        R(_, _, _, _, C, _, _, _, U, U, U, U),
        R(_, _, C, _, _, _, _, C, U, U, U, U)
    },
    {   /* OFFICE */
        R(_, _, _, C, _, _, W, _, _, _, _, _),
        R(_, _, _, C, _, _, W, _, C, _, _, _),
        R(_, _, _, _, _, _, _, _, _, C, _, _),
        R(_, _, _, C, _, _, W, _, C, _, _, _),
        R(_, _, _, C, _, _, W, _, _, _, _, _)
    },
    {   /* LAB */
        R(_, _, _, _, W, _, W, _, W, _, _, _),
        R(_, _, C, _, _, _, _, C, _, _, _, _),
        R(_, _, _, _, C, C, _, _, _, _, _, _),
        R(_, _, C, _, _, _, _, C, _, _, _, _),
        R(_, _, _, _, W, _, W, _, W, _, _, _)
    },
    {   /* SUITE */
        R(_, _, _, _, _, _, W, _, _, _, _, _),
        R(_, _, C, C, _, _, _, _, C, _, _, _),
        R(_, _, _, _, C, _, _, _, _, _, _, _),
        R(_, _, C, _, _, _, W, _, C, _, _, _),
        R(_, _, _, _, _, _, C, C, _, _, _, _)
    },
    {   /* SERVERS */
        R(_, _, W, W, _, _, W, W, _, _, _, _),
        R(_, _, _, _, _, _, _, _, C, _, _, _),
        R(_, _, _, W, W, _, _, _, _, _, _, _),
        R(_, _, _, _, _, _, _, _, C, _, _, _),
        R(_, _, W, W, _, _, W, W, _, _, _, _)
    },
    {   /* ROOF */
        R(_, _, _, C, _, _, _, _, _, U, _, _),
        R(_, _, _, _, _, W, _, _, C, _, _, _),
        R(_, _, _, C, _, _, U, U, U, _, _, _),
        R(_, _, _, _, _, W, _, _, C, _, _, _),
        R(_, _, _, C, _, _, _, _, _, U, _, _)
    },
    {   /* VAULT */
        R(_, _, _, _, _, W, W, _, _, _, _, _),
        R(_, _, _, C, _, _, _, _, C, _, _, _),
        R(_, _, _, _, C, _, _, _, _, _, _, _),
        R(_, _, _, C, _, _, _, _, C, _, _, _),
        R(_, _, _, _, _, W, W, _, _, _, _, _)
    }
};

void field_load(uint8_t *ground, uint8_t place, uint8_t flip)
{
    uint8_t x, y, v;
    const uint8_t *row;

    for (y = 0; y < FIELD_ROWS; ++y) {
        row = maps[place % PLACE_COUNT][flip ? FIELD_ROWS - 1 - y : y];
        for (x = 0; x < FIELD_COLS; ++x) {
            v = (uint8_t)((row[x / 4] >> (x % 4 * 2)) & 3u);
            ground[FIELD_CELL(x, y)] =
                v == 3 ? (uint8_t)(CELL_COVER + COVER_HITS - 1) : v;
        }
    }
}

#undef _
#undef U
#undef W
#undef C
#undef R

static uint8_t gap(uint8_t a, uint8_t b)
{
    return a > b ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

/* Where a cell is. Not with a division: that takes the C64 a thousand cycles,
 * and these two are asked for more than anything else. */
#define SPLIT(cell, x, y) \
    for ((x) = (cell), (y) = 0; (x) >= FIELD_COLS; ++(y)) { \
        (x) = (uint8_t)((x) - FIELD_COLS); \
    }

uint8_t field_dist(uint8_t a, uint8_t b)
{
    uint8_t ax, ay, bx, by;

    SPLIT(a, ax, ay)
    SPLIT(b, bx, by)
    ax = gap(ax, bx);
    ay = gap(ay, by);
    return ax > ay ? ax : ay;
}

uint8_t field_sees(const uint8_t *ground, uint8_t from, uint8_t to)
{
    uint8_t x, y, tx, ty, dx, dy;
    int8_t err, twice;

    SPLIT(from, x, y)
    SPLIT(to, tx, ty)
    dx = gap(x, tx);
    dy = gap(y, ty);
    err = (int8_t)(dx - dy);

    /* Bresenham, looking only at the cells in between. */
    while (from != to) {
        twice = (int8_t)(err * 2);
        if (twice > -(int8_t)dy) {
            err = (int8_t)(err - dy);
            if (tx > x) {
                ++from;
            } else {
                --from;
            }
        }
        if (twice < (int8_t)dx) {
            err = (int8_t)(err + dx);
            if (ty > y) {
                from = (uint8_t)(from + FIELD_COLS);
            } else {
                from = (uint8_t)(from - FIELD_COLS);
            }
        }
        if (from != to && ground[from] == CELL_WALL) {
            return 0;
        }
    }
    return 1;
}

uint8_t field_cover(const uint8_t *ground, uint8_t target, uint8_t from)
{
    int8_t x = (int8_t)(target % FIELD_COLS);
    int8_t y = (int8_t)(target / FIELD_COLS);
    int8_t fx = (int8_t)(from % FIELD_COLS);
    int8_t fy = (int8_t)(from / FIELD_COLS);
    int8_t sx = (int8_t)(fx > x ? 1 : fx < x ? -1 : 0);
    int8_t sy = (int8_t)(fy > y ? 1 : fy < y ? -1 : 0);
    uint8_t cell;

    if (field_dist(target, from) < 2) {
        return FIELD_NONE;              /* right on top of them            */
    }
    /* Whatever is beside the target on the shooter's side. */
    if (sx) {
        cell = FIELD_CELL(x + sx, y);
        if (ground[cell] >= CELL_WALL) {
            return cell;
        }
    }
    if (sy) {
        cell = FIELD_CELL(x, y + sy);
        if (ground[cell] >= CELL_WALL) {
            return cell;
        }
    }
    if (sx && sy) {
        cell = FIELD_CELL(x + sx, y + sy);
        if (ground[cell] >= CELL_WALL) {
            return cell;
        }
    }
    return FIELD_NONE;
}

static uint8_t open_cell(const uint8_t *ground, const uint8_t *taken,
                         uint8_t cell)
{
    return ground[cell] < CELL_WALL && !taken[cell];
}

/* Steps from start to every cell, up to limit; FIELD_NONE where it cannot. */
static void flood(const uint8_t *ground, const uint8_t *taken, uint8_t start,
                  uint8_t limit, uint8_t *steps)
{
    static uint8_t queue[FIELD_CELLS];
    uint8_t head = 0, tail = 0, i, k, at, x, y, next;

    for (i = 0; i < FIELD_CELLS; ++i) {
        steps[i] = FIELD_NONE;
    }
    steps[start] = 0;
    queue[tail++] = start;
    while (head < tail) {
        at = queue[head++];
        if (steps[at] >= limit) {
            continue;
        }
        x = (uint8_t)(at % FIELD_COLS);
        y = (uint8_t)(at / FIELD_COLS);
        for (k = 0; k < 4; ++k) {
            if ((k == 0 && x == 0) || (k == 1 && x == FIELD_COLS - 1) ||
                (k == 2 && y == 0) || (k == 3 && y == FIELD_ROWS - 1)) {
                continue;
            }
            next = k == 0 ? (uint8_t)(at - 1)
                 : k == 1 ? (uint8_t)(at + 1)
                 : k == 2 ? (uint8_t)(at - FIELD_COLS)
                 : (uint8_t)(at + FIELD_COLS);
            if (steps[next] == FIELD_NONE && open_cell(ground, taken, next)) {
                steps[next] = (uint8_t)(steps[at] + 1);
                queue[tail++] = next;
            }
        }
    }
}

void field_reach(const uint8_t *ground, const uint8_t *taken, uint8_t from,
                 uint8_t limit, uint8_t *steps)
{
    flood(ground, taken, from, limit, steps);
}

uint8_t field_toward(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t to, uint8_t steps, uint8_t stop_at)
{
    static uint8_t back[FIELD_CELLS], near_to[FIELD_CELLS];
    static const uint8_t nobody[FIELD_CELLS] = { 0 };
    uint8_t i, best = from, score, best_score = FIELD_NONE;

    if (field_dist(from, to) <= stop_at) {
        return from;
    }
    /* How far every cell is from the goal, walking. */
    flood(ground, nobody, to, FIELD_CELLS, near_to);
    flood(ground, taken, from, steps, back);
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (back[i] == FIELD_NONE) {
            continue;
        }
        /* Close enough beats closer by the long way round. */
        score = field_dist(i, to) <= stop_at ? 0
              : near_to[i] == FIELD_NONE
                    ? (uint8_t)(100 + field_dist(i, to))
                    : near_to[i];
        if (score < best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

uint8_t field_holds(const uint8_t *ground, uint8_t from, const uint8_t *enemy,
                    uint8_t enemies)
{
    uint8_t e, seen = 0;

    for (e = 0; e < enemies; ++e) {
        if (!field_sees(ground, from, enemy[e])) {
            continue;
        }
        if (field_cover(ground, from, enemy[e]) == FIELD_NONE) {
            return 0;
        }
        seen = 1;
    }
    return seen;
}

/* How far off each cell is: for the two below, which never call each other. */
static uint8_t reach[FIELD_CELLS];

uint8_t field_refuge(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t steps, const uint8_t *enemy,
                     uint8_t enemies)
{
    uint8_t i, e, d, range, seen, bare, best = FIELD_NONE;
    int16_t score, best_score = -32000;

    flood(ground, taken, from, steps, reach);
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (reach[i] == FIELD_NONE) {
            continue;
        }
        range = 99;
        seen = bare = 0;
        for (e = 0; e < enemies; ++e) {
            d = field_dist(i, enemy[e]);
            if (d < range) {
                range = d;
            }
            /* a blade at your side is no place to lie down */
            if (d < 2) {
                bare = 1;
            } else if (field_sees(ground, i, enemy[e])) {
                ++seen;
                bare |= field_cover(ground, i, enemy[e]) == FIELD_NONE;
            }
        }
        if (bare) {
            continue;
        }
        score = (int16_t)(2 * range - 30 * seen + (i == from ? 3 : 0));
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    return best;
}

uint8_t field_choose(const uint8_t *ground, const uint8_t *taken,
                     uint8_t from, uint8_t steps, const uint8_t *enemy,
                     uint8_t enemies, uint8_t want, uint8_t salt)
{
    uint8_t i, e, d, range, seen, bare, flank, best = from;
    uint8_t sighted = 0, nearest = FIELD_NONE, least = 99;
    int16_t score, best_score = -32000;

    for (e = 0; e < enemies; ++e) {
        d = field_dist(from, enemy[e]);
        if (d < least) {
            least = d;
            nearest = enemy[e];
        }
    }
    /* Rushers go straight for whoever is nearest, round what is in the way. */
    if (want == WANT_MELEE && nearest != FIELD_NONE) {
        return field_toward(ground, taken, from, nearest, steps, 1);
    }
    flood(ground, taken, from, steps, reach);
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (reach[i] == FIELD_NONE) {
            continue;
        }
        range = 99;
        seen = bare = flank = 0;
        for (e = 0; e < enemies; ++e) {
            d = field_dist(i, enemy[e]);
            if (d < range) {
                range = d;
            }
            if (field_sees(ground, i, enemy[e])) {
                ++seen;
                sighted = 1;
                if (field_cover(ground, i, enemy[e]) == FIELD_NONE) {
                    ++bare;
                }
                if (field_cover(ground, enemy[e], i) == FIELD_NONE) {
                    flank = 1;
                }
            }
        }
        if (!enemies) {
            range = want;
        }
        if (want == WANT_HIDE) {
            score = (int16_t)(200 - 25 * seen - 10 * bare + 2 * range);
        } else {
            score = (int16_t)(200 - 9 * bare - 4 * gap(range, want));
            if (seen) {
                score = (int16_t)(score + 40 + (flank ? 10 : 0));
                if (!bare) {
                    score = (int16_t)(score + 10);
                }
            }
            if (ground[i] == CELL_HIGH) {
                score = (int16_t)(score + 6);
            }
        }
        /* Stay put unless it is worth the walk. */
        if (i == from) {
            score = (int16_t)(score + 3);
        }
        score = (int16_t)(score + ((i * 5 + salt) & 3));
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    /* Nothing in sight from anywhere in reach: go and find something. */
    if (!sighted && want != WANT_HIDE && nearest != FIELD_NONE) {
        return field_toward(ground, taken, from, nearest, steps, 1);
    }
    return best;
}
