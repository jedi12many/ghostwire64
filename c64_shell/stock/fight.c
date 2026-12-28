/* The Sys-Op fight on a C64 with nothing added. It looks as ../duel64.c has
 * it, but only what has changed is drawn, and straight to the screen. */
#include "fight.h"

#include <string.h>

#include "bit_jumper_core.h"
#include "duel.h"
#include "gfx.h"
#include "low.h"
#include "made.h"

#define POSES      26
#define RUNNER     DS_COUNT              /* the netrunner is after them     */
#define FIGURE_PAGES (2 * (POSES + 1))
#define FLASH_PAGE (ART_PAGE + (DS_COUNT + 1) * FIGURE_PAGES)
#define PLACE_PAGE (FLASH_PAGE + 1)
#define FLOOR_Y    (50 + PANE_ROW * 8 + 122)     /* as sprites count        */
#define LEFT_X     (24 + PANE_COL * 8)
#define WALL_ROWS  8
#define BAR_W      88
#define SPARKS     3
#define PX(v)      ((unsigned)(v) >> 4)
#define HIGH(c)    (uint8_t)((c) << 4)

/* As in pc_shell/duel_draw.c, with one more between the two steps. */
enum Pose {
    P_IDLE, P_BREATH, P_STEP1, P_STEP2, P_CROUCH, P_JUMP, P_WIND, P_PUNCH,
    P_CHAMBER, P_KICK, P_COIL, P_SWEEP, P_FLY, P_DRAW, P_SHOOT, P_SLAM,
    P_DASH, P_GUARD, P_DUCK, P_REEL, P_FALL, P_FLAT, P_RISE, P_WIN, P_CAST,
    P_BETWEEN
};

FightView view;

static const uint8_t ink_of[DS_COUNT + 1] = {
    C_ORANGE, C_LRED, C_LGREEN, C_YELLOW, C_LGREY, C_CYAN
};

#pragma bss-name (push, "PAGES")
static uint8_t where[4][256];            /* who * 2 + facing left           */
#pragma bss-name (pop)

static const uint8_t *const where_at[4] = {
    where[0], where[1], where[2], where[3]
};
static const Fighter *const both[2] = { &du.f[0], &du.f[1] };
static unsigned pose_page[4];
static uint8_t own_ink[2];

void say(uint8_t row, uint8_t color, const char *s)
{
    at_row = row;
    at_ink = HIGH(color);
    at_col = (uint8_t)((40 - strlen(s)) >> 1);
    put_text(s);
}

/* --- the figures ---------------------------------------------------------- */

static uint8_t slot_key[POSE_SLOTS], slot_age[POSE_SLOTS], slot_last[4];
static uint8_t drawn;                    /* pictures, round and round       */

/* Which of the slots has this pose in it, once it has. */
static uint8_t slot_for(uint8_t side, uint8_t pose)
{
    static uint8_t key, i, best, old, age;

    key = (uint8_t)(0x80 | side << 5 | pose);
    i = slot_last[side];
    if (slot_key[i] != key) {
        old = best = 0;
        for (i = 0; i < POSE_SLOTS; ++i) {
            if (slot_key[i] == key) {
                break;
            }
            age = (uint8_t)(drawn - slot_age[i]);
            if (age >= old) {
                old = age;
                best = i;
            }
        }
        if (i == POSE_SLOTS) {
            i = best;
            slot_key[i] = key;
            rom_to = (uint8_t)(0xC5 + i);
            rom_page = pose_page[side] + pose;
            rom_get();
        }
        slot_last[side] = i;
    }
    slot_age[i] = drawn;
    return i;
}

static uint8_t pick_pose(const Fighter *who)
{
    static const uint8_t late[4] = { 11, 17, 16, 0 };
    register const Fighter *f = who;
    uint8_t t = f->t;

    switch (f->move) {
    case DM_WALK:
        return t & 4 ? P_BETWEEN : t & 8 ? P_STEP2 : P_STEP1;
    case DM_CROUCH:
        return f->in & (f->left ? BJ_IN_RIGHT : BJ_IN_LEFT) ? P_DUCK
                                                            : P_CROUCH;
    case DM_JUMP:
        return P_JUMP;
    case DM_PUNCH:
        return t < 4 ? P_WIND : t < late[0] ? P_PUNCH : P_IDLE;
    case DM_KICK:
        return t < 9 || t > late[1] ? P_CHAMBER : P_KICK;
    case DM_SWEEP:
        return t < 7 || t > late[2] ? P_COIL : P_SWEEP;
    case DM_FLY:
        return P_FLY;
    case DM_SHOT:
        return t < 9 ? P_DRAW : P_SHOOT;
    case DM_SLAM:
        return P_SLAM;
    case DM_DASH:
        return P_DASH;
    case DM_SLIP:
    case DM_CAST:
        return P_CAST;
    case DM_GUARD:
        return f->in & BJ_IN_DOWN ? P_DUCK : P_GUARD;
    case DM_REEL:
        return P_REEL;
    case DM_DOWN:
        return f->y > 4 * DU_ONE ? P_FALL : P_FLAT;
    case DM_RISE:
    case DM_LAND:
        return P_RISE;
    case DM_WIN:
        return P_WIN;
    default:
        return view.clock & 32 ? P_BREATH : P_IDLE;
    }
}

/* What each has on: their own colour, or what is being done to them. */
static uint8_t ink_for(uint8_t who, const Fighter *f)
{
    if (du.freeze > 2 && (f->move == DM_REEL || f->move == DM_DOWN)) {
        return C_WHITE;
    }
    if (f->surge && view.clock & 4) {
        return C_YELLOW;
    }
    if (f->slow && view.clock & 8) {
        return C_LBLUE;
    }
    return own_ink[who];
}

/* --- what flies off ------------------------------------------------------- */

enum { DK_NONE = 0, DK_HIT, DK_GUARD };

typedef struct {
    uint8_t kind, age;
    int x;
    uint8_t y;                           /* of the place                    */
} Spark;

static Spark spark[SPARKS];
static uint8_t spark_next;
static uint8_t spark_left;               /* ticks, until there are none     */

static void fly_off(uint8_t kind, int x, int y)
{
    register Spark *s = &spark[spark_next];

    if (++spark_next == SPARKS) {
        spark_next = 0;
    }
    spark_left = 12;
    s->kind = kind;
    s->age = 0;
    s->x = x;
    s->y = (uint8_t)(y < 0 ? 0 : y);
}

#define FLASHES(m) ((m) == DM_SHOT || (m) == DM_CAST || (m) == DM_SLIP)

/* The flash on sprite 0, if there is a call for one. */
static uint8_t flash(void)
{
    static uint8_t i, age, best, got, ink, dy;
    static int x;
    register const Spark *s;
    register const Fighter *f;

    got = 0;
    if (spark_left) {
        best = 9;
        for (i = SPARKS, s = spark; i; --i, ++s) {
            age = s->age;
            if (s->kind && age < best) {
                best = age;
                x = s->x;
                dy = (uint8_t)(s->y + (50 + PLACE_ROW * 8 - 10));
                got = 4;
                ink = age < 3 ? C_WHITE : age < 6 ? C_CYAN : C_LBLUE;
                if (s->kind != DK_GUARD) {
                    got = age < 3 ? 1 : age < 6 ? 2 : 3;
                    ink = age < 3 ? C_WHITE : age < 6 ? C_YELLOW : C_ORANGE;
                }
            }
        }
    }
    if (!got) {
        f = &du.f[0];
        if (!FLASHES(du.f[0].move)) {
            if (!FLASHES(du.f[1].move)) {
                return 0;
            }
            f = &du.f[1];
        }
        age = f->t;
        if (age > 11) {
            return 0;
        }
        if (f->move == DM_SHOT) {
            if (age > 8) {
                return 0;
            }
            best = 21;                   /* at the hand it leaves */
            dy = FLOOR_Y - 39;
            ink = C_YELLOW;
        } else {
            best = 9;
            dy = FLOOR_Y - 58;
            ink = C_WHITE;
        }
        got = age < 5 ? 1 : age < 10 ? 2 : 3;
        x = PX(f->x);
        x = f->left ? x - best : x + best;
        dy = (uint8_t)(dy - PX(f->y));
    }
    x += LEFT_X - 12;
    sh_xy[0] = (uint8_t)x;
    sh_xy[1] = dy;
    sh_xy[16] = x > 255;
    sh_ptr[0] = (uint8_t)(15 + got);
    sh_ink[0] = ink;
    sh_on = 1;
    sh_multi = 0xFE;
    return got;
}

static void figures(void)
{
    static uint8_t turn, who, side, pose, hit, least;
    static int x;
    register const Fighter *f;

    sh_ready = 0;
    sh_on = sh_xy[16] = 0;
    sh_multi = 0xFF;
    hit = flash();
    /* whoever is hitting goes in front */
    who = du.f[DU_YOU].move == DM_REEL || du.f[DU_YOU].move == DM_DOWN;
    for (turn = 0; turn < 2; ++turn, who ^= 1) {
        f = both[who];
        side = (uint8_t)(who << 1 | f->left);
        pose = pick_pose(f);
        f_ptr = (uint8_t)(20 + (slot_for(side, pose) << 2));
        /* just up, and nothing can touch them */
        if (f->safe && view.clock & 2 && f->move != DM_DOWN &&
            f->move != DM_DASH) {
            continue;
        }
        x = PX(f->x);
        /* Nothing cuts a sprite off at the pane's edge, so someone who would
         * lie across it is moved in. */
        if (x < 60) {
            least = where_at[side][POSES * 8 + pose];
            if (x + (int8_t)least < -8) {
                x = -8 - (int8_t)least;
            }
        } else if (x > 148) {
            least = where_at[side ^ 1][POSES * 8 + pose];
            if (x - (int8_t)least > BJ_PANE_W + 8) {
                x = BJ_PANE_W + 8 + (int8_t)least;
            }
        }
        f_x = x + LEFT_X;
        f_y = (uint8_t)(FLOOR_Y - PX(f->y));
        f_at = where_at[side] + (pose << 3);
        f_ink = ink_for(who, f);
        f_rear = (uint8_t)(turn << 2);
        f_few = turn && hit ? 6 : 8;
        figure();
    }
    sh_roll = (uint8_t)(0xC8 | (view.shake & 3));
    sh_ready = 1;
}

/* --- the place ------------------------------------------------------------ */

static uint8_t word_now;                 /* what is across the middle       */
static uint8_t drop_at[6], drop_next;
static uint8_t third, quarter;           /* of what turns, one a picture    */
static uint8_t twin;                     /* 1 and 2 in turn                 */

#define WORD_NONE 255

static uint8_t wanted_word(void)
{
    return du.intro > 18 ? view.won + view.lost
         : du.intro || du.ticks < 16 ? 3
         : du.outro && du.outro < DU_OUTRO - 14
             ? (du.clock ? 4 : 6) + (du.winner != DU_YOU) : WORD_NONE;
}

static void set_word(uint8_t word)
{
    uint8_t i;

    if (word_now != WORD_NONE) {
        unhold();
    }
    word_now = word;
    if (word == WORD_NONE) {
        return;
    }
    stamp_now = 255;
    b_im = (uint8_t)(IM_WORD + word * 6);
    b_col = 0;
    b_row = 3;
    for (i = 0; i < 6; ++i, ++b_im) {
        blit();
        if (i & 1) {
            ++b_row;
        }
    }
    if (word > 3) {
        memset(stamps + 7 * PLACE_COLS + 7, 255, 12);
        say(PLACE_ROW + 7, word & 1 ? C_LRED : C_LGREEN,
            word & 1 ? " ROUND LOST " : "ROUND TO YOU");
    }
}

/* What is behind them has its own traffic: lights that run down the wall on
 * both sides. Two of them move on in each picture. */
static void drops(void)
{
    static const uint8_t cols[6] = { 1, 4, 6, 19, 21, 24 };
    static uint8_t i, row;

    for (i = 0; i < 2; ++i) {
        row = drop_at[drop_next];
        t_col = cols[drop_next];
        if (row < WALL_ROWS) {
            t_row = row;
            t_lit = 0;
            tint();
        }
        row = (uint8_t)((row + 1) & 15);
        drop_at[drop_next] = row;
        if (row < WALL_ROWS) {
            t_row = row;
            t_lit = 1;
            tint();
        }
        if (++drop_next == 6) {
            drop_next = 0;
        }
    }
}

static void bolt(const DuelShot *shot)
{
    register const DuelShot *s = shot;
    static uint8_t x;

    x = (uint8_t)PX(s->x);
    b_col = (uint8_t)(x >> 3);
    x &= 7;
    switch (s->kind) {
    case DB_PULSE:
        b_im = s->left ? IM_PULSE_L : IM_PULSE_R;
        break;
    case DB_PIERCE:
        b_im = s->left ? IM_PIERCE_L : IM_PIERCE_R;
        break;
    case DB_ARC:
        b_im = (uint8_t)((s->left ? IM_ARC_L : IM_ARC_R) + (third << 3));
        break;
    case DB_WALL:
        b_im = IM_WALL;
        b_ink = s->hp > 1 ? HIGH(C_ORANGE) : HIGH(C_LRED);
        break;
    case DB_ICE:
        b_im = (uint8_t)(IM_ICE + (quarter << 3));
        break;
    default:
        if (s->t < DU_MOAT_WARN) {       /* get off it */
            b_im = IM_WARN;
            b_ink = s->t & 4 ? HIGH(C_LRED) : HIGH(C_YELLOW);
        } else {
            b_im = (uint8_t)(IM_PIT + (third << 3));
        }
        break;
    }
    b_im += x;
    blit();
}

static void things(void)
{
    /* by age: which step, or none yet */
    static const uint8_t step[12] = {
        255, 255, 0, 0, 0, 4, 4, 8, 8, 12, 12, 12
    };
    static uint8_t i, x;
    register const Spark *p;
    register const DuelShot *s;
    register const Fighter *f;

    stamp_now = twin ^= 3;
    if (++third == 3) {
        third = 0;
    }
    quarter = (uint8_t)((quarter + 1) & 3);
    b_row = 0;
    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        if (s->kind) {
            bolt(s);
        }
    }
    for (i = 0; i < 2; ++i) {            /* what a dash leaves behind */
        f = both[i];
        if (f->move == DM_DASH) {
            x = (uint8_t)PX(f->x);
            b_col = (uint8_t)(x >> 3);
            b_row = (uint8_t)-(int8_t)(PX(f->y) >> 3);
            b_ink = HIGH(own_ink[i]);
            b_im = (uint8_t)((f->left ? IM_TRAIL_L : IM_TRAIL_R) + (x & 7));
            blit();
        }
    }
    for (i = spark_left ? SPARKS : 0, p = spark; i; --i, ++p) {
        if (p->kind == DK_HIT && step[p->age] != 255) {
            x = (uint8_t)p->x;
            b_col = (uint8_t)(x >> 3);
            b_row = (uint8_t)(p->y >> 3);
            b_im = (uint8_t)(IM_SPARK + step[p->age] +
                             ((p->y & 4) >> 1) + ((x & 4) >> 2));
            blit();
        }
    }
    sweep();
}

/* --- the bars ------------------------------------------------------------- */

static uint8_t long_as[4][256];          /* health by who, then power       */
static uint8_t seen[4];                  /* what each was drawn for         */
static uint8_t lag[2];                   /* health the bar has yet to lose  */
static uint8_t secs, dry_now;
static uint16_t next_sec;

static void measure(uint8_t *to, uint8_t max)
{
    register uint8_t *p = to;
    unsigned acc = 0;
    uint8_t i = 0, w = 0;

    if (!max) {
        max = 1;
    }
    do {
        *p = w;
        ++p;
        for (acc += BAR_W; acc > 0 && w < BAR_W; ++w) {
            if (acc < max) {
                break;
            }
            acc -= max;
        }
    } while (++i);
}

static void seconds(void)
{
    static char two[3];
    uint8_t late = du.clock < 500 && secs & 1;

    two[0] = secs > 9 ? (char)('0' + secs / 10) : ' ';
    two[1] = (char)('0' + secs % 10);
    say(PANE_ROW + 1, late ? C_LRED : C_WHITE, two);
}

static void health(uint8_t who, uint8_t hp)
{
    uint8_t max = du.cfg.hp[who];
    register const uint8_t *as = long_as[who];

    if (lag[who] < hp) {
        lag[who] = hp;
    } else if (lag[who] != hp && --lag[who] != hp) {
        --lag[who];
    }
    seen[who] = hp;
    bar_n = who;
    bar_w = as[hp];
    bar_was = as[lag[who]];
    bar_ink = hp > max >> 1 ? HIGH(C_LGREEN)
              : hp > max >> 2 ? HIGH(C_YELLOW) : HIGH(C_LRED);
    bar();
}

static void power(uint8_t who, uint8_t left)
{
    seen[2 + who] = left;
    bar_n = (uint8_t)(2 + who);
    bar_w = bar_was = long_as[2 + who][left];
    bar_ink = !who && dry_now ? HIGH(C_LRED) : HIGH(C_CYAN);
    bar();
}

static void bars(void)
{
    static uint8_t now;

    now = du.f[0].hp;
    if (now != seen[0] || now != lag[0]) {
        health(0, now);
    }
    now = du.f[1].hp;
    if (now != seen[1] || now != lag[1]) {
        health(1, now);
    }
    now = du.f[0].power;
    if (now != seen[2] || (view.dry & 4) != dry_now) {
        dry_now = view.dry & 4;
        power(0, now);
    }
    now = du.f[1].power;
    if (now != seen[3]) {
        power(1, now);
    }
    if (du.clock <= next_sec && secs) {
        --secs;
        next_sec -= 50;
        seconds();
    }
}

/* --- words ---------------------------------------------------------------- */

static uint8_t foot_now;

static void foot(void)
{
    static const char *const words[5] = {
        "  HOLD AWAY TO GUARD  ", "AUTORUN.SH IS FIGHTING",
        "   NOT ENOUGH POWER   ", "SIGNAL_INVERT: HOLD ON",
        "    LEFT IS RIGHT!    "
    };
    static const uint8_t inks[5] = {
        C_MGREY, C_LGREEN, C_LRED, C_LRED, C_LRED
    };
    static uint8_t want, blink;

    want = du.cross_warn ? 3 : du.cross ? 4 : view.dry ? 2 : du.running;
    blink = want > 2 && view.clock & 8 ? 8 : 0;
    if ((want | blink) != foot_now) {
        foot_now = (uint8_t)(want | blink);
        say(PLACE_ROW + PLACE_ROWS, blink ? C_YELLOW : inks[want],
            words[want]);
    }
}

/* --- all of it ------------------------------------------------------------ */

static void pips(void)
{
    static const uint8_t pip[2][8] = {
        { 0x00, 0x18, 0x24, 0x42, 0x42, 0x24, 0x18, 0x00 },
        { 0x00, 0x18, 0x3C, 0x7E, 0x7E, 0x3C, 0x18, 0x00 }
    };
    uint8_t i, k, on;

    at_row = PANE_ROW;
    for (i = 0; i < 2; ++i) {
        for (k = 0; k < 2; ++k) {
            on = k < (i ? view.lost : view.won);
            at_col = (uint8_t)(PANE_COL + (i ? 14 + k : 11 - k));
            at_ink = on ? HIGH(C_YELLOW) : HIGH(C_DGREY);
            put_bits(pip[on]);
        }
    }
}

void view_open(void)
{
    static uint8_t loaded;
    uint8_t i, fig;
    unsigned page;

    view.clock = view.dry = view.shake = 0;
    own_ink[DU_YOU] = ink_of[RUNNER];
    own_ink[DU_SYSOP] = ink_of[du.cfg.style];
    if (loaded != du.cfg.style + 1) {
        loaded = (uint8_t)(du.cfg.style + 1);
        memset(slot_key, 0, sizeof slot_key);
        rom_to = 0xC4;
        rom_page = FLASH_PAGE;
        rom_get();
        for (i = 0; i < 4; ++i) {
            fig = i < 2 ? RUNNER : du.cfg.style;
            page = ART_PAGE + (unsigned)fig * FIGURE_PAGES +
                   (i & 1 ? POSES + 1 : 0);
            rom_to = (uint8_t)((unsigned)where[i] >> 8);
            rom_page = page;
            rom_get();
            pose_page[i] = page + 1;
        }
        rom_to = PLACE_PAGE_AT;
        rom_page = PLACE_PAGE + (unsigned)du.cfg.style * PLACE_ROWS;
        for (i = 0; i < PLACE_ROWS; ++i, ++rom_to, ++rom_page) {
            rom_get();
        }
    }
    place_show();
    memset(spark, 0, sizeof spark);
    for (i = 0; i < 6; ++i) {
        drop_at[i] = (uint8_t)((i * 5) & 15);
    }
    word_now = WORD_NONE;
    twin = 1;
    at_row = PANE_ROW;
    at_col = PANE_COL;
    at_ink = HIGH(C_CYAN);
    put_text("RUNNER");
    at_col = (uint8_t)(PANE_COL + PLACE_COLS - strlen(DUEL_NAME[du.cfg.style]));
    at_ink = HIGH(own_ink[DU_SYSOP]);
    put_text(DUEL_NAME[du.cfg.style]);
    pips();
    for (i = 0; i < 4; ++i) {
        measure(long_as[i], i < 2 ? du.cfg.hp[i] : du.cfg.power[i & 1]);
    }
    memset(cell_ink, 1, sizeof cell_ink);
    lag[0] = lag[1] = dry_now = 0;
    seen[2] = (uint8_t)~du.f[0].power;
    seen[3] = (uint8_t)~du.f[1].power;
    secs = (uint8_t)((du.clock + 49) / 50);
    next_sec = (uint16_t)((secs - 1) * 50);
    seconds();
    foot_now = 255;
}

void view_tick(void)
{
    static uint8_t i;
    static int x, y;
    register const Fighter *f, *e;
    register Spark *s;

    ++view.clock;
    if (spark_left) {
        --spark_left;
        for (i = SPARKS, s = spark; i; --i, ++s) {
            if (s->kind && ++s->age > 11) {
                s->kind = DK_NONE;
            }
        }
    }
    if (view.dry) {
        --view.dry;
    }
    if (view.shake) {
        --view.shake;
    }
    if (!du.events) {
        return;
    }
    if (du.events & DU_EV_DRY) {
        view.dry = 40;
    }
    if (du.events & DU_EV_SLAM) {
        view.shake = 14;
    }
    if (du.events & (DU_EV_HIT | DU_EV_BLOCK)) {
        for (i = 0; i < 2; ++i) {
            f = both[i];
            e = both[!i];
            if (f->t || (f->move != DM_REEL && f->move != DM_DOWN &&
                         f->move != DM_GUARD)) {
                continue;
            }
            x = (int)PX(f->x) + ((int)PX(e->x) - (int)PX(f->x)) / 4;
            y = 98 - (int)PX(f->y) -
                (e->move == DM_SWEEP ? 6 : e->move == DM_KICK ? 20 : 29);
            if (f->move == DM_GUARD) {
                if (du.events & DU_EV_BLOCK) {
                    fly_off(DK_GUARD, x, y);
                }
            } else if (du.events & DU_EV_HIT) {
                fly_off(DK_HIT, x, y);
                if (f->move == DM_DOWN) {
                    view.shake = 10;
                }
            }
        }
    }
    if (du.events & DU_EV_BREAK) {
        f = &du.f[DU_YOU];
        x = (int)PX(f->x) + (f->left ? -28 : 28);
        fly_off(DK_HIT, x < 0 ? 0 : x, 78 - (int)PX(f->y));
    }
}

void view_draw(void)
{
    uint8_t word = wanted_word();

    ++drawn;
    figures();
    if (word != word_now) {
        set_word(word);
    }
    things();
    drops();
    bars();
    foot();
}
