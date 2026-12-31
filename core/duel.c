/* The Sys-Op fight. See duel.h. */
#include "duel.h"

#include <string.h>

#define PX(n)        ((int16_t)((n) * DU_ONE))
#define FULL_RATE    64

#define WALK_SPD     28      /* sixteenths of a pixel a step                */
#define BACK_SPD     22
#define JUMP_SPD     88
#define JUMP_DRIFT   34
#define FALL         5       /* gained each step                            */
#define SLAM_SPD     (-120)
#define DASH_SPD     120
#define TAP_WINDOW   12      /* steps between the two taps                  */

#define FREEZE_HIT   5
#define FREEZE_GUARD 2
#define DOWN_STEPS   24
#define RISE_STEPS   10
#define SAFE_RISE    14      /* once up, before they can be hit again       */
#define COMBO_MAX    3       /* hits in a row before it floors them         */
#define SLIP_STEPS   120
#define SURGE_STEPS  120
#define SURGE_RATE   96      /* sixty-fourths                               */
#define SLAM_REACH   46

/* What a blow is like. */
#define HIT_LOW      0x01    /* guard it crouching...                       */
#define HIT_HIGH     0x02    /* ...or standing                              */
#define HIT_FLOORS   0x04
#define HIT_BREAKS   0x08    /* half of it goes through a guard             */
#define HIT_SURE     0x10    /* no guard helps                              */

/* The C64 has to do all of this between two pictures. What matters there: a
 * pointer kept instead of du.f[i] worked out again, tables of single bytes, and
 * nothing worked out before it is known to be wanted. */
Duel du;

static Fighter *const side[2] = { &du.f[0], &du.f[1] };

const char *const DUEL_NAME[DS_COUNT] = {
    "BULWARK", "STROBE", "HIVE", "AUDITOR", "ARCHITECT"
};

const char *const DUEL_HABIT[DS_COUNT] = {
    "SENDS FIREWALLS AT YOU", "OVERCLOCKS ITSELF",
    "SETS ICE BOTS ON YOU", "OPENS THE FLOOR UNDER YOU",
    "DOES ALL OF IT"
};

typedef struct {
    uint8_t reach;               /* px from the middle                      */
    uint8_t lo, hi;              /* off the feet                            */
    uint8_t dmg, stun, push;
    uint8_t how;                 /* HIT_*                                   */
    uint8_t spare;               /* so that there are eight                 */
} Blow;

static const Blow blows[4] = {
    { 27, 28, 34, 6, 13, 26, 0, 0 },
    { 35, 12, 27, 11, 18, 44, 0, 0 },
    { 33, 0, 8, 8, 0, 30, HIT_LOW | HIT_FLOORS, 0 },
    { 25, 2, 22, 10, 18, 32, HIT_HIGH, 0 }
};

/* The things in the air, by enum DuelBolt: sixteenths of a pixel a step, how
 * high they are, the shots they soak up, the damage (0: the deck's), and so on. */
static const uint8_t bolt_speed[DB_MOAT + 1] = { 0, 72, 60, 46, 26, 40, 0 };
static const uint8_t bolt_lo[DB_MOAT + 1] = { 0, 27, 27, 2, 0, 29, 0 };
static const uint8_t bolt_hi[DB_MOAT + 1] = { 0, 33, 33, 38, 27, 38, 0 };
static const uint8_t bolt_hp[DB_MOAT + 1] = { 0, 1, 1, 1, 2, 1, 0 };
static const uint8_t bolt_dmg[DB_MOAT + 1] = { 0, 0, 0, 0, 8, 8, 13 };
static const uint8_t bolt_push[DB_MOAT + 1] = { 0, 28, 28, 28, 40, 24, 0 };
static const uint8_t bolt_how[DB_MOAT + 1] = {
    0, 0, HIT_BREAKS, 0, 0, 0, HIT_SURE | HIT_FLOORS
};

/* The steps of each move: see duel_timing. */
static const uint8_t move_start[DM_COUNT] = {
    0, 0, 0, 0, 4, 9, 7, 4, 9, 0, 0, 8, 14, 0, 0, 0, 0, 0, 0
};
static const uint8_t move_live[DM_COUNT] = {
    0, 0, 0, 0, 3, 4, 4, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
static const uint8_t move_rest[DM_COUNT] = {
    0, 0, 0, 0, 10, 13, 14, 0, 13, 0, 0, 4, 14, 0, 0, 0, 0, 0, 0
};

/* --- small tools ---------------------------------------------------------- */

/* 0 to n - 1. By taking away: a 6502 cannot divide. */
static uint8_t below(uint8_t n)
{
    uint8_t v, m;

    du.dice = (uint16_t)(du.dice * 25173u + 13849u);
    v = (uint8_t)(du.dice >> 8);
    if (n < 16) {
        m = (uint8_t)(n << 4);
        while (v >= m) {
            v = (uint8_t)(v - m);
        }
        m = (uint8_t)(n << 2);
        while (v >= m) {
            v = (uint8_t)(v - m);
        }
    }
    while (v >= n) {
        v = (uint8_t)(v - n);
    }
    return v;
}

static uint8_t chance(uint8_t pct)
{
    return below(100) < pct;
}

static int16_t gap(void)
{
    int16_t d = (int16_t)(du.f[0].x - du.f[1].x);

    if (d < 0) {
        d = (int16_t)-d;
    }
    return (int16_t)((uint16_t)d / DU_ONE);
}

#define can_act(f)  ((f)->move <= DM_CROUCH)
#define airborne(f) ((f)->y > 0)

static uint8_t tall(const Fighter *f)
{
    return f->move == DM_CROUCH || f->move == DM_SWEEP ||
           (f->move == DM_GUARD && (f->in & BJ_IN_DOWN)) ? DU_LOW : DU_TALL;
}

static void go(Fighter *who, uint8_t move)
{
    register Fighter *f = who;

    f->move = move;
    f->t = 0;
    f->landed = 0;
}

static void keep_in(Fighter *who)
{
    register Fighter *f = who;

    if (f->x < PX(DU_EDGE)) {
        f->x = PX(DU_EDGE);
    } else if (f->x > PX(DU_W - DU_EDGE)) {
        f->x = PX(DU_W - DU_EDGE);
    }
}

static void face(uint8_t me)
{
    register Fighter *f = side[me];
    int16_t d = (int16_t)(side[!me]->x - f->x);

    if (d) {
        f->left = d < 0;
    }
}

static void earn(uint8_t who, uint8_t n)
{
    register Fighter *f = side[who];
    uint8_t most = du.cfg.power[who];

    f->power = (uint8_t)(most - f->power < n ? most : f->power + n);
}

static uint8_t spend(uint8_t who, uint8_t n)
{
    register Fighter *f = side[who];

    if (f->power < n) {
        if (who == DU_YOU) {
            du.events |= DU_EV_DRY;
        }
        return 0;
    }
    f->power = (uint8_t)(f->power - n);
    return 1;
}

void duel_timing(uint8_t move, uint8_t *start, uint8_t *live, uint8_t *rest)
{
    *start = move_start[move];
    *live = move_live[move];
    *rest = move_rest[move];
}

void duel_band(uint8_t kind, uint8_t *lo, uint8_t *hi)
{
    *lo = bolt_lo[kind];
    *hi = bolt_hi[kind];
}

/* --- landing blows -------------------------------------------------------- */

/* Holding away from them guards, once your feet are on the floor. */
static uint8_t guarding(const Fighter *f, uint8_t how)
{
    uint8_t away = f->left ? BJ_IN_RIGHT : BJ_IN_LEFT;

    if ((how & HIT_SURE) || airborne(f) ||
        (!can_act(f) && f->move != DM_GUARD) || !(f->in & away)) {
        return 0;
    }
    if (f->in & BJ_IN_DOWN) {
        return !(how & HIT_HIGH);
    }
    return !(how & HIT_LOW);
}

/* Somebody is hit. from is where it came from. Returns 1 if it did harm. */
static uint8_t strike(uint8_t who, uint8_t dmg, uint8_t stun, uint8_t push,
                      uint8_t how, int16_t from)
{
    register Fighter *f = side[who];
    register Fighter *foe = side[!who];
    int16_t shove = push;
    uint16_t hurt = (uint16_t)((uint16_t)dmg * du.cfg.dmg[!who] / 100u);
    uint8_t guarded = guarding(f, how);

    if (f->x < from) {
        shove = (int16_t)-shove;
    }
    if (guarded) {
        if (how & HIT_BREAKS) {
            hurt /= 2;
        } else if (who == DU_YOU && (du.cfg.kit & DU_STEADY)) {
            hurt = 0;
        } else {
            hurt /= 6;
        }
        go(f, DM_GUARD);
        f->stun = 9;
        f->vx = shove;
        du.events |= DU_EV_BLOCK;
        du.freeze = FREEZE_GUARD;
        earn(who, 3);
    } else {
        ++f->combo;
        if (f->combo >= COMBO_MAX || airborne(f)) {
            how |= HIT_FLOORS;
        }
        if (how & HIT_FLOORS) {
            go(f, DM_DOWN);
            f->vy = 50;
            f->y += 1;
            f->safe = 60;                    /* no juggling */
        } else {
            go(f, DM_REEL);
            f->stun = stun;
        }
        f->vx = shove;
        f->think = 0;
        du.events |= DU_EV_HIT;
        du.freeze = FREEZE_HIT;
        earn(!who, 5);
        earn(who, 2);
    }
    /* With a wall at their back, it is the one who hit them that moves. */
    if (f->x <= PX(DU_EDGE) || f->x >= PX(DU_W - DU_EDGE)) {
        if (!airborne(foe)) {
            foe->vx = (int16_t)-shove;
        }
    }
    if (hurt >= f->hp) {
        f->hp = 0;
        go(f, DM_DOWN);
        f->vy = 60;
        f->y += 1;
        du.events |= DU_EV_KO;
    } else {
        f->hp = (uint8_t)(f->hp - hurt);
    }
    return !guarded;
}

/* Does lo..hi off the floor, out to reach, touch them? */
static uint8_t touches(const Fighter *f, const Fighter *at, uint8_t lo,
                       uint8_t hi, uint8_t reach)
{
    int16_t d = (int16_t)((at->x - f->x) / DU_ONE);
    int16_t feet = (int16_t)(at->y / DU_ONE);
    int16_t mine = (int16_t)(f->y / DU_ONE);

    if (f->left) {
        d = (int16_t)-d;
    }
    if (d < -DU_HALF || d > (int16_t)reach + DU_HALF || at->safe) {
        return 0;
    }
    return mine + hi >= feet && mine + lo <= feet + tall(at);
}

static void burst(DuelShot *b)
{
    b->kind = DB_NONE;
    du.events |= DU_EV_BREAK;
}

#define IS_BLOW(m) ((m) >= DM_PUNCH && (m) <= DM_FLY)

/* The blow in hand: on them, and on anything of theirs in the way. */
static void land_blow(uint8_t me)
{
    register Fighter *f = side[me];
    register DuelShot *s;
    register const Blow *b;
    uint8_t i, kind, start;
    int16_t d, high;

    i = f->move;
    if (f->landed) {
        return;
    }
    start = move_start[i];
    if (f->t < start || f->t >= (uint8_t)(start + move_live[i])) {
        return;
    }
    b = &blows[(uint8_t)(i - DM_PUNCH)];
    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        kind = s->kind;
        if ((kind != DB_WALL && kind != DB_ICE) || s->owner == me) {
            continue;
        }
        d = (int16_t)((s->x - f->x) / DU_ONE);
        if (f->left) {
            d = (int16_t)-d;
        }
        high = (int16_t)(f->y / DU_ONE);
        if (d < 0 || d > (int16_t)b->reach + 4 ||
            high + b->lo > bolt_hi[kind] || high + b->hi < bolt_lo[kind]) {
            continue;
        }
        f->landed = 1;
        if (f->move == DM_KICK || s->hp < 2) {
            burst(s);
        } else {
            --s->hp;
            s->x += s->left ? PX(8) : PX(-8);
            du.events |= DU_EV_BLOCK;
        }
        return;
    }
    if (touches(f, side[!me], b->lo, b->hi, b->reach)) {
        /* 2: it hurt, so a punch can run into another blow */
        f->landed = (uint8_t)(1 + strike(!me, b->dmg, b->stun, b->push,
                                         b->how, f->x));
    }
}

/* --- things in the air ---------------------------------------------------- */

static DuelShot *launch(uint8_t me, uint8_t kind)
{
    register DuelShot *s;
    uint8_t i;

    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        if (!s->kind) {
            s->kind = kind;
            s->owner = me;
            s->left = side[me]->left;
            s->hp = bolt_hp[kind];
            s->t = 0;
            s->x = (int16_t)(side[me]->x + (s->left ? PX(-16) : PX(16)));
            return s;
        }
    }
    return 0;
}

static uint8_t flying(uint8_t owner)
{
    register const DuelShot *s;
    uint8_t i, n = 0;

    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        if (s->kind && s->owner == owner) {
            ++n;
        }
    }
    return n;
}

/* Two in the same place: the beam goes through, the rest go out. */
static void meet(DuelShot *shot)
{
    register DuelShot *s = shot;
    register DuelShot *o;
    uint8_t k, kind = s->kind;
    int16_t g;

    for (k = DU_BOLTS, o = du.bolt; k; --k, ++o) {
        if (!o->kind || o->kind == DB_MOAT || o->owner == s->owner) {
            continue;
        }
        g = (int16_t)((s->x - o->x) / DU_ONE);
        if (g > 8 || g < -8 || bolt_lo[o->kind] > bolt_hi[kind] ||
            bolt_hi[o->kind] < bolt_lo[kind]) {
            continue;
        }
        if (kind == DB_PIERCE) {
            burst(o);
        } else if (o->kind == DB_PIERCE) {
            burst(s);
            return;
        } else {
            if (!--o->hp) {
                burst(o);
            }
            if (!--s->hp) {
                burst(s);
                return;
            }
        }
    }
}

static void step_bolts(uint8_t owner)
{
    register DuelShot *s;
    register const Fighter *at;
    uint8_t i, kind;
    int16_t d;

    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        kind = s->kind;
        if (!kind || s->owner != owner) {
            continue;
        }
        ++s->t;
        at = side[!owner];
        d = (int16_t)((at->x - s->x) / DU_ONE);
        if (kind == DB_MOAT) {
            if (s->t >= DU_MOAT_WARN + DU_MOAT_OPEN) {
                s->kind = DB_NONE;
            } else if (s->t >= DU_MOAT_WARN && !s->hp && !airborne(at) &&
                       !at->safe && d > -DU_MOAT_HALF && d < DU_MOAT_HALF) {
                s->hp = 1;                       /* it only bites once */
                strike(!owner, bolt_dmg[DB_MOAT], 0, bolt_push[DB_MOAT],
                       bolt_how[DB_MOAT], s->x);
            }
            continue;
        }
        if (s->left) {
            s->x -= bolt_speed[kind];
        } else {
            s->x += bolt_speed[kind];
        }
        if (s->x < 0 || s->x > PX(DU_W)) {
            s->kind = DB_NONE;
            continue;
        }
        meet(s);
        if (!s->kind || at->safe || d > DU_HALF + 3 || d < -DU_HALF - 3 ||
            at->y / DU_ONE > bolt_hi[kind] ||
            at->y / DU_ONE + tall(at) < bolt_lo[kind]) {
            continue;
        }
        strike(!owner, bolt_dmg[kind] ? bolt_dmg[kind] : du.cfg.shot, 15,
               bolt_push[kind], bolt_how[kind],
               (int16_t)(at->x + (s->left ? 1 : -1)));
        s->kind = DB_NONE;
    }
}

/* --- the Sys-Op's own programs -------------------------------------------- */

static uint8_t has_program(uint8_t which)
{
    uint8_t all = du.cfg.style == DS_ARCHITECT;

    switch (which) {
    case BJ_SYS_WALL:
        return all || du.cfg.style == DS_BULWARK;
    case BJ_SYS_ICE:
        return all || du.cfg.style == DS_HIVE;
    case BJ_SYS_MOAT:
        return all || du.cfg.style == DS_AUDITOR;
    case BJ_SYS_SURGE:
        return all || du.cfg.style == DS_STROBE;
    case BJ_SYS_INVERT:
        return all || (du.cfg.style == DS_STROBE && du.cfg.sec >= 7);
    default:
        return 0;
    }
}

/* Which of them there is any point in running now, or BJ_SYS_NONE. */
static uint8_t pick_program(void)
{
    uint8_t i, n = 0, pick = BJ_SYS_NONE;
    uint8_t most = du.cfg.style == DS_HIVE && du.cfg.sec >= 6 ? 2 : 1;

    for (i = BJ_SYS_MOAT; i <= BJ_SYS_INVERT; ++i) {
        if (!has_program(i) ||
            (i <= BJ_SYS_ICE && flying(DU_SYSOP) >= most) ||
            (i == BJ_SYS_SURGE && du.f[DU_SYSOP].surge) ||
            (i == BJ_SYS_INVERT && (du.cross || du.cross_warn))) {
            continue;
        }
        if (!below(++n)) {
            pick = i;
        }
    }
    return pick;
}

static void run_program(void)
{
    DuelShot *s;

    switch (du.cast) {
    case BJ_SYS_WALL:
        launch(DU_SYSOP, DB_WALL);
        break;
    case BJ_SYS_ICE:
        launch(DU_SYSOP, DB_ICE);
        break;
    case BJ_SYS_MOAT:
        s = launch(DU_SYSOP, DB_MOAT);
        if (s) {
            s->x = du.f[DU_YOU].x;
        }
        break;
    case BJ_SYS_SURGE:
        du.f[DU_SYSOP].surge = SURGE_STEPS;
        break;
    case BJ_SYS_INVERT:
        du.cross_warn = DU_CROSS_WARN;
        break;
    default:
        break;
    }
}

/* --- one step of one fighter ---------------------------------------------- */

static void jump(Fighter *f, uint8_t in)
{
    go(f, DM_JUMP);
    f->vy = JUMP_SPD;
    f->y = 1;
    f->vx = in & BJ_IN_LEFT ? -JUMP_DRIFT : in & BJ_IN_RIGHT ? JUMP_DRIFT : 0;
    du.events |= DU_EV_JUMP;
}

/* Doing the same thing over and over gets it read. */
static void note(uint8_t me, uint8_t move)
{
    if (me != DU_YOU) {
        return;
    }
    if (move != du.last) {
        du.last = move;
        du.streak /= 2;
    } else if (du.streak < 7) {
        ++du.streak;
    }
}

/* On their feet with nothing in hand: do as the buttons say. */
static void obey(uint8_t me, uint8_t in, uint8_t press, uint8_t twice)
{
    register Fighter *f = side[me];
    uint8_t ahead = f->left ? BJ_IN_LEFT : BJ_IN_RIGHT;
    uint8_t away = f->left ? BJ_IN_RIGHT : BJ_IN_LEFT;
    uint8_t kit = me == DU_YOU ? du.cfg.kit : 0;

    f->vx = 0;
    if (((press & DU_IN_DASH) || twice == ahead) && (kit & DU_HAS_DASH) &&
        spend(me, DU_COST_DASH)) {
        go(f, DM_DASH);
        f->safe = 11;
        f->vx = f->left ? -DASH_SPD : DASH_SPD;
        du.events |= DU_EV_DASH;
        return;
    }
    if (((press & DU_IN_SLIP) || twice == away) && (kit & DU_HAS_SLIP) &&
        !du.f[!me].slow && spend(me, DU_COST_SLIP)) {
        go(f, DM_SLIP);
        return;
    }
    if ((press & DU_IN_CAST) && me == DU_SYSOP) {
        uint8_t which = pick_program();

        if (which && spend(me, DU_COST_CAST)) {
            du.cast = which;
            go(f, DM_CAST);
            du.events |= DU_EV_CAST;
            return;
        }
    }
    if (press & BJ_IN_FIRE) {
        if (in & BJ_IN_DOWN) {
            go(f, DM_SWEEP);
        } else if ((in & away) && me == DU_YOU && !flying(me) &&
                   spend(me, DU_COST_SHOT)) {
            go(f, DM_SHOT);
            note(me, DM_SHOT);
            return;
        } else {
            go(f, in & ahead ? DM_KICK : DM_PUNCH);
        }
        note(me, f->move);
        du.events |= DU_EV_SWING;
        return;
    }
    if (in & BJ_IN_UP) {
        jump(f, in);
        return;
    }
    if (in & BJ_IN_DOWN) {
        f->move = DM_CROUCH;
        return;
    }
    if (in & (BJ_IN_LEFT | BJ_IN_RIGHT)) {
        int16_t spd = in & ahead ? WALK_SPD : BACK_SPD;

        if (f->move != DM_WALK) {
            go(f, DM_WALK);
        }
        f->vx = in & BJ_IN_LEFT ? (int16_t)-spd : spd;
        return;
    }
    if (f->move != DM_IDLE) {
        go(f, DM_IDLE);
    }
}

/* A slam comes down, and the floor shakes. */
static void shock(uint8_t me)
{
    register Fighter *e = side[!me];

    du.events |= DU_EV_SLAM;
    if (gap() <= SLAM_REACH && !e->safe && e->y < PX(10)) {
        strike(!me, 15, 0, 46, HIT_HIGH | HIT_FLOORS, du.f[me].x);
    }
}

/* What is held off the floor, and what gravity does about it. */
static void fly(uint8_t me)
{
    register Fighter *f = side[me];

    f->y += f->vy;
    if (f->move != DM_SLAM) {
        f->vy -= FALL;
    }
    if (f->y > 0) {
        return;
    }
    f->y = 0;
    f->vy = 0;
    if (f->move == DM_DOWN) {
        f->vx = 0;
        f->t = 0;
        return;
    }
    if (f->move == DM_SLAM) {
        shock(me);
    }
    f->vx = 0;
    go(f, DM_LAND);
}

static void step(uint8_t me, uint8_t in)
{
    register Fighter *f = side[me];
    uint8_t press = (uint8_t)(in & ~f->in);
    uint8_t dirs = (uint8_t)(press & (BJ_IN_LEFT | BJ_IN_RIGHT));
    uint8_t twice = 0, start, rest;

    f->in = in;
    if (f->tap_age < 255) {
        ++f->tap_age;
    }
    if (dirs) {
        if (dirs == f->tap && f->tap_age <= TAP_WINDOW) {
            twice = dirs;
            f->tap = 0;
        } else {
            f->tap = dirs;
        }
        f->tap_age = 0;
    }
    if (f->safe) {
        --f->safe;
    }
    if (f->slow) {
        --f->slow;
    }
    if (f->surge) {
        --f->surge;
    }
    if (++f->charge >= du.cfg.regen[me]) {
        f->charge = 0;
        earn(me, 1);
    }
    if (f->t < 255) {
        ++f->t;
    }

    start = move_start[f->move];
    rest = (uint8_t)(start + move_live[f->move] + move_rest[f->move]);
    switch (f->move) {
    case DM_IDLE:
    case DM_WALK:
    case DM_CROUCH:
        f->combo = 0;
        face(me);
        obey(me, in, press, twice);
        break;
    case DM_JUMP:
        if (press & BJ_IN_FIRE) {
            if ((in & BJ_IN_DOWN) && me == DU_YOU &&
                (du.cfg.kit & DU_HAS_SLAM) && spend(me, DU_COST_SLAM)) {
                go(f, DM_SLAM);
                f->vx = 0;
                f->vy = SLAM_SPD;
            } else {
                go(f, DM_FLY);
                note(me, DM_FLY);
                du.events |= DU_EV_SWING;
            }
        }
        break;
    case DM_PUNCH:
    case DM_KICK:
    case DM_SWEEP:
        f->vx = f->move == DM_KICK && f->t <= start
                    ? (f->left ? -16 : 16) : 0;
        /* A punch that lands runs into the next one. */
        if (f->move == DM_PUNCH && f->landed == 2 && (press & BJ_IN_FIRE) &&
            f->t >= (uint8_t)(rest - move_rest[DM_PUNCH])) {
            f->vx = 0;
            go(f, in & (f->left ? BJ_IN_LEFT : BJ_IN_RIGHT) ? DM_KICK
                 : in & BJ_IN_DOWN ? DM_SWEEP : DM_PUNCH);
            du.events |= DU_EV_SWING;
        } else if (f->t >= rest) {
            go(f, DM_IDLE);
        }
        break;
    case DM_SHOT:
        f->vx = 0;
        if (f->t == start) {
            launch(me, (uint8_t)(DB_PULSE + du.cfg.program));
            du.events |= DU_EV_SHOT;
        } else if (f->t >= rest) {
            go(f, DM_IDLE);
        }
        break;
    case DM_CAST:
        f->vx = 0;
        if (f->t == start) {
            run_program();
        } else if (f->t >= rest) {
            go(f, DM_IDLE);
        }
        break;
    case DM_SLIP:
        f->vx = 0;
        if (f->t == start) {
            du.f[!me].slow = SLIP_STEPS;
            du.events |= DU_EV_SLIP;
        } else if (f->t >= rest) {
            go(f, DM_IDLE);
        }
        break;
    case DM_DASH:
        if (!f->landed && gap() < 14 && !du.f[!me].safe &&
            du.f[!me].y < PX(DU_LOW)) {          /* right through them */
            f->landed = 1;
            strike(!me, 9, 16, 12, HIT_SURE, f->x);
        }
        if (f->t >= 10) {
            f->vx = 0;
            go(f, DM_LAND);
        }
        break;
    case DM_GUARD:
    case DM_REEL:
        f->vx = (int16_t)(f->vx * 7 / 8);
        if (f->t >= f->stun) {
            f->vx = 0;
            go(f, DM_IDLE);
        }
        break;
    case DM_DOWN:
        if (!airborne(f)) {
            f->safe = 2;
            f->vx = 0;
            if (f->t >= DOWN_STEPS && f->hp) {
                go(f, DM_RISE);
                f->safe = RISE_STEPS + SAFE_RISE;
                f->combo = 0;
            }
        }
        break;
    case DM_RISE:
        if (f->t >= RISE_STEPS) {
            go(f, DM_IDLE);
        }
        break;
    case DM_LAND:
        if (f->t >= 4) {
            go(f, DM_IDLE);
        }
        break;
    default:
        f->vx = 0;
        break;
    }
    f->x += f->vx;
    if (airborne(f)) {
        fly(me);
    }
    if ((uint16_t)(f->x - PX(DU_EDGE)) > PX(DU_W - 2 * DU_EDGE)) {
        keep_in(f);
    }
    if (du.bolt[0].kind | du.bolt[1].kind | du.bolt[2].kind |
        du.bolt[3].kind) {
        step_bolts(me);
    }
}

/* Two bodies cannot stand in one place, unless one is jumping over. */
static void part(void)
{
    register Fighter *a = &du.f[0];
    register Fighter *b = &du.f[1];
    int16_t d = (int16_t)(du.f[0].x - du.f[1].x);
    int16_t lap, rise;

    if ((uint16_t)(d + PX(2 * DU_HALF)) >= PX(4 * DU_HALF)) {
        return;                          /* the most likely, by far */
    }
    lap = (int16_t)(PX(2 * DU_HALF) - (d < 0 ? -d : d));
    rise = (int16_t)(a->y - b->y);
    if (lap <= 0 || rise > PX(DU_LOW) || rise < PX(-DU_LOW) ||
        a->move == DM_DASH || b->move == DM_DASH || a->move == DM_DOWN ||
        b->move == DM_DOWN) {
        return;
    }
    lap = (int16_t)(lap / 2 + 1);
    if (d < 0 || (!d && !a->left)) {
        lap = (int16_t)-lap;
    }
    a->x += lap;
    b->x -= lap;
    keep_in(a);
    keep_in(b);
}

/* --- the brain ------------------------------------------------------------ */

static uint8_t plan(Fighter *f, uint8_t in, uint8_t steps)
{
    f->plan = in;
    f->think = steps;
    return in;
}

uint8_t duel_think(uint8_t me, uint8_t skill)
{
    register Fighter *f = side[me];
    register const Fighter *e;
    register const DuelShot *s;
    uint8_t ahead, away, slack, wits, kit, read, i;
    int16_t d, g;

    if (f->think) {
        --f->think;
        /* A button is tapped, not leaned on. */
        return (uint8_t)(f->plan & (BJ_IN_LEFT | BJ_IN_RIGHT | BJ_IN_DOWN));
    }
    ahead = f->left ? BJ_IN_LEFT : BJ_IN_RIGHT;
    away = f->left ? BJ_IN_RIGHT : BJ_IN_LEFT;
    if (!can_act(f) && f->move != DM_JUMP &&
        (f->move != DM_PUNCH || f->landed != 2)) {
        return f->in & (away | BJ_IN_DOWN);
    }
    e = side[!me];
    slack = (uint8_t)(15 - skill);                /* how late they are */
    wits = (uint8_t)(12 + 5 * skill);             /* of doing it right */
    kit = me == DU_YOU ? du.cfg.kit : 0;
    /* the sharper ones catch on sooner */
    read = me == DU_SYSOP && du.streak ? (uint8_t)(du.streak * skill / 8) : 0;
    d = gap();
    if (f->move == DM_JUMP) {
        if (f->vy < 10 && d < 46) {
            if ((kit & DU_HAS_SLAM) && f->power >= DU_COST_SLAM &&
                chance(wits)) {
                return BJ_IN_DOWN | BJ_IN_FIRE;
            }
            if (d < 34) {
                return BJ_IN_FIRE;
            }
        }
        return 0;
    }
    if (f->move == DM_PUNCH && f->landed == 2) {
        if (f->in & BJ_IN_FIRE) {
            return 0;
        }
        return chance(wits) ? (uint8_t)(BJ_IN_FIRE | (below(2) ? ahead : 0))
                            : plan(f, 0, 10);
    }

    /* Something is on its way. */
    for (i = DU_BOLTS, s = du.bolt; i; --i, ++s) {
        if (!s->kind || s->owner == me) {
            continue;
        }
        g = (int16_t)((s->x - f->x) / DU_ONE);
        if (g < 0) {
            g = (int16_t)-g;
        }
        if (s->kind == DB_MOAT) {
            if (g < DU_MOAT_HALF + 6 && s->t > slack + 4 && !s->hp) {
                if (chance(wits)) {
                    return s->t > DU_MOAT_WARN - 12 && chance(60)
                        ? plan(f, (uint8_t)(BJ_IN_UP | ahead), 2)
                        : plan(f, away, 14);
                }
                return plan(f, 0, 12);
            }
            continue;
        }
        if (g > 44) {
            continue;
        }
        if (!chance(wits)) {
            return plan(f, 0, 14);               /* too late */
        }
        if ((kit & DU_HAS_DASH) && f->power >= DU_COST_DASH && chance(40)) {
            return DU_IN_DASH;
        }
        if (s->kind == DB_WALL && chance(60)) {
            return g < 34 ? (uint8_t)(BJ_IN_FIRE | ahead) : 0;
        }
        if ((s->kind == DB_ICE || s->kind == DB_PULSE) && chance(40)) {
            return plan(f, BJ_IN_DOWN, 14);
        }
        return plan(f, away, 14);
    }

    /* The same again? They have seen it coming. */
    if (read && (e->move == du.last ||
                 (du.last == DM_FLY && e->move == DM_JUMP))) {
        wits = (uint8_t)(wits + 9 * read > 95 ? 95 : wits + 9 * read);
    }

    /* They are swinging. */
    if (e->move >= DM_PUNCH && e->move <= DM_FLY && d < 52 && !e->landed &&
        e->t < move_start[e->move] + move_live[e->move]) {
        if (chance(wits)) {
            if (e->move == DM_PUNCH && read > 1 && d < 44 && below(2)) {
                return plan(f, BJ_IN_DOWN | BJ_IN_FIRE, 1);
            }
            return plan(f, (uint8_t)(e->move == DM_SWEEP ? away | BJ_IN_DOWN
                                                         : away), 8);
        }
        return plan(f, below(2) ? away : 0, 12);
    }
    /* They have swung, and missed or been held off. */
    if (d < 42 && ((e->move >= DM_PUNCH && e->move <= DM_SWEEP) ||
                   e->move == DM_SHOT || e->move == DM_CAST ||
                   e->move == DM_SLIP || e->move == DM_LAND) &&
        chance(wits)) {
        return plan(f, (uint8_t)(BJ_IN_FIRE | (d > 32 || below(2) ? ahead
                                                                  : 0)), 1);
    }
    /* They are coming down on you. */
    if ((e->move == DM_JUMP || e->move == DM_SLAM) && d < 50) {
        if (!chance(wits)) {
            return plan(f, 0, 12);
        }
        /* Catch them in the air, or see it off. */
        return e->vy < 0 && e->y < PX(38) && d < 36 && below(3)
            ? plan(f, BJ_IN_FIRE, 1) : plan(f, away, 6);
    }
    /* They are walking in to swing. The longer leg gets there first, and a
     * punch goes over the head of a sweep. */
    if (e->move == DM_WALK && (e->vx < 0) == e->left && d > 28 && d < 58 &&
        chance((uint8_t)(skill * 3 + 8 * read))) {
        if (du.last == DM_PUNCH && read) {
            return d < 44 ? plan(f, BJ_IN_DOWN | BJ_IN_FIRE, 1)
                          : plan(f, BJ_IN_DOWN, 3);
        }
        return d > 42 ? plan(f, (uint8_t)(ahead | BJ_IN_FIRE), 1)
                      : plan(f, (uint8_t)(away | BJ_IN_DOWN), 10);
    }
    /* No use standing over somebody on the floor. */
    if (e->safe > 8 && d < 50) {
        return plan(f, below(3) ? away : 0, 8);
    }

    slack = (uint8_t)(3 + slack + below(8));
    if (me == DU_SYSOP && f->power >= DU_COST_CAST && d > 40 &&
        chance((uint8_t)(14 + skill * 2))) {
        return plan(f, DU_IN_CAST, 2);
    }
    if ((kit & DU_HAS_SLIP) && f->power >= DU_COST_SLIP + 10 && !e->slow &&
        d > 44 && chance(wits / 2)) {
        return plan(f, DU_IN_SLIP, 2);
    }
    if (d > 76) {
        if (me == DU_YOU && f->power >= DU_COST_SHOT && !flying(me) &&
            chance((uint8_t)(20 + wits / 3))) {
            return plan(f, (uint8_t)(away | BJ_IN_FIRE), 1);
        }
        i = below(10);
        return i < 7 ? plan(f, ahead, slack)
             : i < 8 ? plan(f, (uint8_t)(BJ_IN_UP | ahead), 1)
                     : plan(f, 0, slack);
    }
    if (d > 38) {
        i = below(20);
        if (i < 9) {
            return plan(f, ahead, (uint8_t)(slack / 2 + 2));
        }
        if (i < 12) {
            return plan(f, (uint8_t)(BJ_IN_UP | ahead), 1);
        }
        if (i < 14 && (kit & DU_HAS_DASH) && f->power >= DU_COST_DASH) {
            return DU_IN_DASH;
        }
        if (i < 16 && me == DU_YOU && f->power >= DU_COST_SHOT &&
            !flying(me)) {
            return plan(f, (uint8_t)(away | BJ_IN_FIRE), 1);
        }
        return plan(f, i < 18 ? away : 0, slack);
    }
    i = below(20);
    if (i < 6) {
        return plan(f, BJ_IN_FIRE, 1);
    }
    if (i < 10) {
        return plan(f, (uint8_t)(ahead | BJ_IN_FIRE), 1);
    }
    if (i < 13) {
        return plan(f, BJ_IN_DOWN | BJ_IN_FIRE, 1);
    }
    return plan(f, i < 17 ? away : i < 18 ? (uint8_t)(BJ_IN_UP | away) : 0,
                slack);
}

/* --- the round ------------------------------------------------------------ */

static uint8_t clamp(int16_t v, uint8_t lo, uint8_t hi)
{
    return v < lo ? lo : v > hi ? hi : (uint8_t)v;
}

void duel_config(DuelConfig *cfg, const BitJumperConfig *deck, uint8_t style,
                 uint8_t ram, uint8_t marks)
{
    static const uint8_t version[4] = { 0, 2, 4, 7 };
    static const uint8_t has[3] = { DU_HAS_SLAM, DU_HAS_SLIP, DU_HAS_DASH };
    static const uint8_t pace_rate[BJ_PACE_COUNT] = { 64, 58, 66, 68 };
    static const int8_t pace_wits[BJ_PACE_COUNT] = { 0, -2, 1, 2 };
    static const uint8_t pace_dmg[BJ_PACE_COUNT] = { 100, 85, 106, 112 };
    /* A firewall is worth more than a clock: this evens them out. */
    static const uint8_t style_hp[DS_COUNT] = { 83, 117, 99, 104, 114 };
    uint8_t tier = clamp(deck->deck_tier, 1, 5);
    uint8_t sec = clamp(deck->sec_level, 1, 10);
    uint8_t pace = deck->pace < BJ_PACE_COUNT ? deck->pace : BJ_PACE_NORMAL;
    uint8_t i;
    uint8_t room = tier >= 4 ? 3 : tier >= 2 ? 2 : 1;    /* as in a dash */
    uint16_t rate;

    memset(cfg, 0, sizeof *cfg);
    cfg->style = style < DS_COUNT ? style : DS_ARCHITECT;
    cfg->sec = sec;
    cfg->hp[DU_YOU] = (uint8_t)(84 + 14 * tier -
        (deck->deck_condition == BJ_COND_JUNK ? 16
         : deck->deck_condition == BJ_COND_WORN ? 6 : 0));
    cfg->dmg[DU_YOU] = (uint8_t)(94 + 12 * clamp(deck->deck_cpu, 0, 4));
    cfg->power[DU_YOU] = clamp((int16_t)(36 + 3 * (ram >> 1)), 40, 120);
    cfg->regen[DU_YOU] = 12;
    cfg->rate[DU_YOU] = FULL_RATE;
    cfg->program = deck->attack_program < BJ_ATK_COUNT ? deck->attack_program
                                                       : BJ_ATK_PULSE;
    cfg->shot = (uint8_t)(8 + deck->prog_tier);
    for (i = 0; i < 3; ++i) {
        if (deck->daemon_slots[i] && room) {
            cfg->kit |= has[i];
            --room;
        }
    }
    if (deck->skill_flags & BJ_SKILL_CARRIER_STAB) {
        cfg->kit |= DU_STEADY;
    }
    if (deck->skill_flags & BJ_SKILL_RIG_JOCKEY) {
        cfg->regen[DU_YOU] = 7;
    }
    if (deck->skill_flags & BJ_SKILL_BUFFER) {
        cfg->power[DU_YOU] = (uint8_t)(cfg->power[DU_YOU] + 12);
        cfg->kit |= DU_FULL;
    }
    cfg->autorun = deck->autorun_tier & 3;
    cfg->wits = version[cfg->autorun];

    cfg->hp[DU_SYSOP] = (uint8_t)((uint16_t)(90 + 7 * sec) *
                                  style_hp[cfg->style] / 100u);
    cfg->dmg[DU_SYSOP] = (uint8_t)((uint16_t)(78 + 5 * sec) *
                                   pace_dmg[pace] / 100u);
    cfg->power[DU_SYSOP] = 60;
    cfg->regen[DU_SYSOP] = (uint8_t)(16 - sec / 2);
    rate = pace_rate[pace];
    if (deck->skill_flags & BJ_SKILL_LATENCY) {
        rate = rate * 15u / 16u;
    }
    cfg->rate[DU_SYSOP] = (uint8_t)rate;
    cfg->skill = clamp((int16_t)(2 + sec * 7 / 8 +
                                 pace_wits[pace]), 0, 15);
    cfg->head = clamp((int16_t)(5 * marks), 0, 20);
    cfg->seed = deck->prng_seed;
}

void duel_init(const DuelConfig *cfg)
{
    uint8_t i;

    memset(&du, 0, sizeof du);
    memcpy(&du.cfg, cfg, sizeof du.cfg);
    du.dice = cfg->seed;
    for (i = 0; i < 2; ++i) {
        du.f[i].hp = cfg->hp[i];
        du.f[i].power = i == DU_YOU && (cfg->kit & DU_FULL)
                            ? cfg->power[i] : (uint8_t)(cfg->power[i] / 2);
        du.f[i].tap_age = 255;
    }
    du.f[DU_SYSOP].hp =
        (uint8_t)(cfg->hp[DU_SYSOP] -
                  (uint16_t)cfg->hp[DU_SYSOP] * cfg->head / 100u);
    du.f[DU_YOU].x = PX(56);
    du.f[DU_SYSOP].x = PX(DU_W - 56);
    du.f[DU_SYSOP].left = 1;
    du.clock = DU_CLOCK;
    du.intro = DU_INTRO;
}

uint8_t duel_autorun(uint8_t on)
{
    du.running = on && du.cfg.autorun;
    du.f[DU_YOU].think = 0;
    return du.running;
}

/* Whoever is standing, or has more of their health left when time is up. The
 * netrunner has it if there is nothing between them. */
static void settle(void)
{
    uint16_t mine = (uint16_t)((uint16_t)du.f[DU_YOU].hp * 100u /
                               du.cfg.hp[DU_YOU]);
    uint16_t theirs = (uint16_t)((uint16_t)du.f[DU_SYSOP].hp * 100u /
                                 du.cfg.hp[DU_SYSOP]);
    Fighter *best;

    du.winner = mine >= theirs ? DU_YOU : DU_SYSOP;
    du.outro = DU_OUTRO;
    du.cross = du.cross_warn = 0;
    memset(du.bolt, 0, sizeof du.bolt);
    best = &du.f[du.winner];
    if (best->hp && !airborne(best)) {
        go(best, DM_WIN);
        best->vx = 0;
    }
}

void duel_update(uint8_t held)
{
    uint8_t i, in;

    du.events = 0;
    if (du.over) {
        return;
    }
    if (du.intro) {
        --du.intro;
        du.f[DU_YOU].in = held;          /* nothing held counts as pressed */
        return;
    }
    if (du.freeze) {
        --du.freeze;
        return;
    }
    if (du.outro) {
        if (!--du.outro) {
            du.over = 1;
        }
        held = 0;
    } else {
        ++du.ticks;
        --du.clock;
    }
    if (du.cross_warn && !--du.cross_warn) {
        du.cross = DU_CROSS;
    } else if (du.cross) {
        --du.cross;
    }

    for (i = 0; i < 2; ++i) {
        register Fighter *f = side[i];
        uint16_t rate = du.cfg.rate[i];

        if (f->slow) {
            rate /= 2;
        }
        if (f->surge) {
            rate = rate * SURGE_RATE / FULL_RATE;
        }
        rate += f->beat;
        while (rate >= FULL_RATE) {
            rate -= FULL_RATE;
            if (du.outro) {
                in = 0;
            } else if (i == DU_SYSOP) {
                in = duel_think(i, du.cfg.skill);
            } else if (du.running) {
                in = duel_think(i, du.cfg.wits);
            } else {
                in = (uint8_t)(held & ~(DU_IN_CAST | DU_IN_DASH |
                                        DU_IN_SLIP));
                if (du.cross && (in & (BJ_IN_LEFT | BJ_IN_RIGHT))) {
                    in ^= BJ_IN_LEFT | BJ_IN_RIGHT;
                }
            }
            step(i, in);
        }
        f->beat = (uint8_t)rate;
    }
    part();
    if (du.outro) {
        return;
    }
    if (IS_BLOW(du.f[0].move)) {
        land_blow(DU_YOU);
    }
    if (IS_BLOW(du.f[1].move)) {
        land_blow(DU_SYSOP);
    }
    if (!du.f[0].hp || !du.f[1].hp || !du.clock) {
        settle();
    }
}

/* From 4,500 match-ups fought by the test bot, in sixty-fourths of a point of
 * log odds for a middling player. test_duel fails if a change to the fight
 * leaves these behind. */
uint8_t duel_odds(const DuelConfig *cfg)
{
    static const int8_t style[DS_COUNT] = { 0, 73, 16, 27, 42 };
    uint16_t left = (uint16_t)(cfg->hp[DU_SYSOP] -
                               (uint16_t)cfg->hp[DU_SYSOP] * cfg->head / 100u);
    int16_t s = (int16_t)(style[cfg->style] - 82);

    s += (int16_t)(cfg->hp[DU_YOU] * 57 / 20);
    s += (int16_t)(cfg->dmg[DU_YOU] * 89 / 20);
    s -= (int16_t)(left * 62 / 25);
    s -= (int16_t)(cfg->dmg[DU_SYSOP] * 44 / 25);
    s -= (int16_t)(cfg->skill * 44);
    s += (int16_t)((FULL_RATE - (int16_t)cfg->rate[DU_SYSOP]) * 13);
    if (cfg->program == BJ_ATK_PIERCE) {
        s += 30;
    }
    if (cfg->kit & DU_HAS_SLAM) {
        s += 17;
    }
    if (cfg->kit & DU_HAS_SLIP) {
        s += 66;
    }
    if (cfg->kit & DU_HAS_DASH) {
        s += 44;
    }
    return s >= 90 ? ODDS_GOOD : s >= -13 ? ODDS_EVEN : ODDS_POOR;
}
