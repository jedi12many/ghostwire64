/*
 * The Sys-Op fight: the rules of it, that no one trick wins it, and that the
 * odds shown before a job are right.
 *
 * test_duel            run the checks
 * test_duel --balance  also print how each AUTORUN.SH does, by level
 */
#include <stdio.h>
#include <string.h>

#include "duel.h"

static int failures;

#define CHECK(cond) do {                                            \
    if (!(cond)) {                                                  \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        ++failures;                                                 \
    }                                                               \
} while (0)

/* A deck of this tier, in good order. */
static void deck(BitJumperConfig *b, int tier, int sec, int pace)
{
    memset(b, 0, sizeof *b);
    b->deck_tier = (uint8_t)tier;
    b->deck_cpu = (uint8_t)(tier - 1);
    b->prog_tier = (uint8_t)((tier + 1) / 2);
    b->sec_level = (uint8_t)sec;
    b->pace = (uint8_t)pace;
    b->autorun_tier = 3;
    b->daemon_slots[0] = 1;
    b->daemon_slots[1] = tier >= 3;
    b->daemon_slots[2] = tier >= 4;
}

static uint8_t ram(int tier)
{
    static const uint8_t of[6] = { 0, 12, 16, 24, 32, 40 };

    return of[tier];
}

/* Stand them apart px from each other, ready to go. */
static void stage(int style, int apart)
{
    BitJumperConfig b;
    DuelConfig d;

    deck(&b, 5, 5, BJ_PACE_NORMAL);
    duel_config(&d, &b, (uint8_t)style, 40, 0);
    d.skill = 0;
    duel_init(&d);
    du.intro = 0;
    du.f[0].x = (int16_t)((104 - apart / 2) * DU_ONE);
    du.f[1].x = (int16_t)(du.f[0].x + apart * DU_ONE);
}

/* The Sys-Op does nothing but what it is told. */
static void tick(uint8_t you, uint8_t them)
{
    du.f[1].plan = them;
    du.f[1].think = 200;
    du.f[1].in = 0;
    duel_update(you);
}

static void ticks(int n, uint8_t you, uint8_t them)
{
    while (n--) {
        tick(you, them);
    }
}

static void test_blows(void)
{
    uint8_t hp;
    int i;

    stage(DS_BULWARK, 30);                   /* a punch */
    hp = du.f[1].hp;
    ticks(1, BJ_IN_FIRE, 0);
    ticks(8, 0, 0);
    CHECK(du.f[1].hp < hp && du.f[1].move == DM_REEL);

    stage(DS_BULWARK, 30);                   /* goes over a crouch */
    hp = du.f[1].hp;
    ticks(2, 0, BJ_IN_DOWN);
    ticks(1, BJ_IN_FIRE, BJ_IN_DOWN);
    ticks(8, 0, BJ_IN_DOWN);
    CHECK(du.f[1].hp == hp);

    stage(DS_BULWARK, 32);                   /* a kick, held off */
    hp = du.f[1].hp;
    ticks(1, BJ_IN_RIGHT | BJ_IN_FIRE, BJ_IN_RIGHT);
    for (i = 0; i < 14 && du.f[1].move != DM_GUARD; ++i) {
        ticks(1, 0, BJ_IN_RIGHT);
        du.f[1].x = du.f[0].x + 32 * DU_ONE;
    }
    CHECK(du.f[1].move == DM_GUARD && hp - du.f[1].hp <= 3);

    stage(DS_BULWARK, 30);                   /* a sweep, under a tall guard */
    hp = du.f[1].hp;
    ticks(1, BJ_IN_DOWN | BJ_IN_FIRE, BJ_IN_RIGHT);
    for (i = 0; i < 14 && du.f[1].move != DM_DOWN; ++i) {
        ticks(1, 0, BJ_IN_RIGHT);
        du.f[1].x = du.f[0].x + 30 * DU_ONE;
    }
    CHECK(du.f[1].move == DM_DOWN && du.f[1].hp < hp && du.f[1].safe);

    /* nobody is hit while they are down, however long you keep at it */
    hp = du.f[1].hp;
    for (i = 0; i < 40; ++i) {
        tick(i & 4 ? BJ_IN_FIRE : 0, 0);
        if (du.f[1].move != DM_DOWN && du.f[1].move != DM_RISE) {
            break;
        }
        CHECK(du.f[1].hp == hp);
    }
}

static void test_jumping(void)
{
    int i, top = 0;

    stage(DS_BULWARK, 60);
    for (i = 0; i < 60; ++i) {
        tick(i < 2 ? BJ_IN_UP | BJ_IN_RIGHT : 0, 0);
        if (du.f[0].y / DU_ONE > top) {
            top = du.f[0].y / DU_ONE;
        }
    }
    CHECK(top > DU_TALL && top < 60);        /* over their head */
    CHECK(du.f[0].y == 0 && du.f[0].x > du.f[1].x);
    CHECK(du.f[0].left && !du.f[1].left);    /* and both turn round */
}

static void test_programs(void)
{
    uint8_t hp, power;
    int i, kind;

    for (kind = 0; kind < BJ_ATK_COUNT; ++kind) {        /* the shot */
        stage(DS_BULWARK, 100);
        du.cfg.program = (uint8_t)kind;
        hp = du.f[1].hp;
        power = du.f[0].power;
        ticks(1, BJ_IN_LEFT | BJ_IN_FIRE, 0);
        CHECK(du.f[0].move == DM_SHOT &&
              du.f[0].power <= power - DU_COST_SHOT + 1);
        ticks(70, 0, 0);
        CHECK(du.f[1].hp < hp);
    }

    stage(DS_BULWARK, 100);                  /* no power, no shot */
    du.f[0].power = 3;
    tick(BJ_IN_LEFT | BJ_IN_FIRE, 0);
    CHECK(du.f[0].move == DM_PUNCH && (du.events & DU_EV_DRY));

    stage(DS_BULWARK, 60);                   /* the slam */
    hp = du.f[1].hp;
    ticks(24, BJ_IN_UP | BJ_IN_RIGHT, 0);
    tick(BJ_IN_DOWN | BJ_IN_FIRE, 0);
    CHECK(du.f[0].move == DM_SLAM);
    ticks(12, 0, 0);
    CHECK(du.f[1].hp < hp && du.f[1].move == DM_DOWN);

    stage(DS_BULWARK, 40);                   /* right, right: through them */
    hp = du.f[1].hp;
    tick(BJ_IN_RIGHT, 0);
    ticks(2, 0, 0);
    tick(BJ_IN_RIGHT, 0);
    CHECK(du.f[0].move == DM_DASH && du.f[0].safe);
    ticks(24, 0, 0);
    CHECK(du.f[0].x > du.f[1].x && du.f[1].hp < hp);

    stage(DS_BULWARK, 100);                  /* left, left: the clock */
    du.f[0].power = DU_COST_SLIP;
    tick(BJ_IN_LEFT, 0);
    ticks(2, 0, 0);
    tick(BJ_IN_LEFT, 0);
    CHECK(du.f[0].move == DM_SLIP);
    ticks(12, 0, 0);
    CHECK(du.f[1].slow > 60);

    /* what the deck has not got, it cannot do */
    stage(DS_BULWARK, 100);
    du.cfg.kit = 0;
    tick(BJ_IN_LEFT, 0);
    ticks(2, 0, 0);
    tick(BJ_IN_LEFT, 0);
    CHECK(du.f[0].move == DM_WALK);
    for (i = 0; i < 3; ++i) {                /* nor press a brain's buttons */
        tick((uint8_t)(DU_IN_CAST | DU_IN_DASH | DU_IN_SLIP), 0);
        CHECK(du.f[0].move <= DM_WALK);
        tick(0, 0);
    }
}

/* Have the Sys-Op run one of its programs. */
static void cast(uint8_t which, int apart)
{
    int i;

    stage(DS_ARCHITECT, apart);
    for (i = 0; i < 200; ++i) {
        du.f[1].move = DM_IDLE;
        du.f[1].power = 60;
        du.f[1].think = 0;
        du.f[1].plan = 0;
        du.f[1].in = 0;
        /* a brain presses CAST itself: find a tick on which it does */
        duel_update(0);
        if (du.f[1].move == DM_CAST) {
            du.cast = which;
            memset(du.bolt, 0, sizeof du.bolt);
            break;
        }
    }
    CHECK(i < 200);
    du.f[0].hp = du.cfg.hp[0];
    du.f[0].move = DM_IDLE;
    du.f[0].x = (int16_t)(du.f[1].x - apart * DU_ONE);
    ticks(14, 0, 0);
}

static void test_sysop(void)
{
    uint8_t hp;
    int i;

    cast(BJ_SYS_WALL, 90);                   /* walks into you... */
    CHECK(du.bolt[0].kind == DB_WALL);
    hp = du.f[0].hp;
    ticks(80, 0, 0);
    CHECK(du.f[0].hp < hp);
    cast(BJ_SYS_WALL, 90);                   /* ...unless you kick it in */
    hp = du.f[0].hp;
    for (i = 0; i < 80 && du.bolt[0].kind; ++i) {
        int g = (du.bolt[0].x - du.f[0].x) / DU_ONE;

        tick(g < 44 && du.f[0].move == DM_IDLE ? BJ_IN_RIGHT | BJ_IN_FIRE
                                               : 0, 0);
    }
    CHECK(du.f[0].hp == hp);

    cast(BJ_SYS_ICE, 90);                    /* duck */
    hp = du.f[0].hp;
    ticks(80, BJ_IN_DOWN, 0);
    CHECK(du.f[0].hp == hp && !du.bolt[0].kind);

    cast(BJ_SYS_MOAT, 90);                   /* a warning, then the drop */
    CHECK(du.bolt[0].kind == DB_MOAT);
    hp = du.f[0].hp;
    ticks(DU_MOAT_WARN - 4, 0, 0);
    CHECK(du.f[0].hp == hp);
    ticks(12, 0, 0);
    CHECK(du.f[0].hp < hp && du.f[0].move == DM_DOWN);
    cast(BJ_SYS_MOAT, 90);                   /* time enough to walk away */
    hp = du.f[0].hp;
    ticks(DU_MOAT_WARN + DU_MOAT_OPEN, BJ_IN_LEFT, 0);
    CHECK(du.f[0].hp == hp);

    cast(BJ_SYS_INVERT, 60);                 /* left is right */
    ticks(DU_CROSS_WARN + 2, 0, 0);
    CHECK(du.cross);
    i = du.f[0].x;
    ticks(5, BJ_IN_LEFT, 0);
    CHECK(du.f[0].x > i);
}

/* Best of three with the brain at both ends. */
static int bout(DuelConfig *d, int version, uint16_t seed)
{
    static const uint8_t wits[4] = { 0, 2, 4, 7 };
    int you = 0, them = 0, guard;

    d->autorun = (uint8_t)version;
    d->wits = wits[version];
    while (you < 2 && them < 2) {
        seed = (uint16_t)(seed * 25173u + 13849u);
        d->seed = seed;
        duel_init(d);
        CHECK(duel_autorun(1) == (version > 0));
        for (guard = 0; !du.over && guard < 9000; ++guard) {
            duel_update(0);
            CHECK(du.f[0].x >= DU_EDGE * DU_ONE && du.f[0].y >= 0 &&
                  du.f[1].x <= (DU_W - DU_EDGE) * DU_ONE);
            CHECK(du.f[0].hp <= d->hp[0] && du.f[1].hp <= d->hp[1] &&
                  du.f[0].power <= d->power[0]);
        }
        CHECK(du.over);
        if (du.winner == DU_YOU) {
            ++you;
        } else {
            ++them;
        }
    }
    return you == 2;
}

static int won(int tier, int sec, int pace, int style, int version, int n)
{
    BitJumperConfig b;
    DuelConfig d;
    int i, w = 0;

    deck(&b, tier, sec, pace);
    duel_config(&d, &b, (uint8_t)style, ram(tier), 2);
    for (i = 0; i < n; ++i) {
        w += bout(&d, version, (uint16_t)(i * 977 + sec * 31 + style));
    }
    return w * 100 / n;
}

/* The same thing over and over. */
static uint8_t trick(int which, int t)
{
    const Fighter *f = &du.f[0];
    uint8_t ahead = f->left ? BJ_IN_LEFT : BJ_IN_RIGHT;
    uint8_t away = f->left ? BJ_IN_RIGHT : BJ_IN_LEFT;
    uint8_t fire = t % 4 ? 0 : BJ_IN_FIRE;
    int d = (du.f[1].x - f->x) / DU_ONE;

    d = d < 0 ? -d : d;
    switch (which) {
    case 0: return 0;
    case 1: return away;
    case 2: return d > 36 ? ahead : fire;
    case 3: return d > 42 ? ahead : (uint8_t)(ahead | fire);
    case 4: return d > 40 ? ahead : (uint8_t)(BJ_IN_DOWN | fire);
    case 5: return f->y ? (f->vy < 0 ? fire : 0)
                        : (uint8_t)(BJ_IN_UP | ahead);
    default: return d < 60 ? (uint8_t)(ahead | fire)
                           : fire ? (uint8_t)(away | fire) : 0;
    }
}

static void test_tricks(void)
{
    int k, i, t, sec, w;

    for (k = 0; k < 7; ++k) {
        for (sec = 4; sec <= 10; sec += 3) {
            for (i = w = 0; i < 100; ++i) {
                BitJumperConfig b;
                DuelConfig d;

                deck(&b, (sec + 1) / 2, sec, BJ_PACE_NORMAL);
                b.prng_seed = (uint16_t)(i * 917 + sec);
                duel_config(&d, &b, (uint8_t)(i % DS_COUNT),
                            ram((sec + 1) / 2), 2);
                duel_init(&d);
                for (t = 0; !du.over; ++t) {
                    duel_update(trick(k, t));
                }
                w += du.winner == DU_YOU;
            }
            if (w > (k < 2 ? 2 : 65)) {
                printf("trick %d wins %d%% of rounds at SEC %d\n", k, w, sec);
                ++failures;
            }
        }
    }
}

static void test_balance(int print)
{
    static const int pace[4] = {
        BJ_PACE_EASY, BJ_PACE_NORMAL, BJ_PACE_HARD, BJ_PACE_MAX
    };
    static const char *const name[4] = {
        "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
    };
    int p, v, sec, style, mean[4][4] = { { 0 } };

    for (p = 0; p < 4; ++p) {
        for (v = 1; v <= 3; ++v) {
            if (print) {
                printf("%-14s V%d ", name[p], v);
            }
            for (sec = 3; sec <= 10; ++sec) {
                int w = 0, least = 100, most = 0;

                for (style = 0; style < DS_ARCHITECT; ++style) {
                    int one = won((sec + 1) / 2, sec, pace[p], style, v,
                                  print ? 100 : 24);

                    w += one;
                    least = one < least ? one : least;
                    most = one > most ? one : most;
                }
                w /= DS_ARCHITECT;
                mean[p][v] += w;
                if (print) {
                    printf("  SEC%-2d %3d (%d-%d)", sec, w, least, most);
                }
            }
            mean[p][v] /= 8;
            if (print) {
                printf("\n");
            }
        }
    }
    for (p = 0; p < 4; ++p) {                /* a better script does better */
        CHECK(mean[p][1] <= mean[p][2] && mean[p][2] <= mean[p][3]);
        CHECK(!p || mean[p][2] < mean[p - 1][2]);
    }
    CHECK(mean[1][1] > 40 && mean[1][1] < 75);
    CHECK(mean[1][2] > 70 && mean[1][2] < 93 && mean[1][3] > 90);
    CHECK(mean[2][3] > 70 && mean[3][3] > 40);
}

/* What the job sheet says against what happens. */
static void test_odds(void)
{
    long n[3] = { 0 }, w[3] = { 0 };
    int tier, sec, p, style;

    for (tier = 1; tier <= 5; ++tier) {
        for (sec = 3; sec <= 10; ++sec) {
            for (p = 0; p < BJ_PACE_COUNT; ++p) {
                BitJumperConfig b;
                DuelConfig d;
                uint8_t odds;

                style = (tier + sec + p) % DS_COUNT;
                deck(&b, tier, sec, p);
                duel_config(&d, &b, (uint8_t)style, ram(tier), 2);
                odds = duel_odds(&d);
                CHECK(odds <= ODDS_POOR);
                ++n[odds];
                w[odds] += won(tier, sec, p, style, 2, 20);
            }
        }
    }
    CHECK(n[0] && n[1] && n[2]);
    CHECK(w[0] / n[0] > 85);
    CHECK(w[1] / n[1] > 45 && w[1] / n[1] < 80);
    CHECK(w[2] / n[2] < 35);
}

static void test_deck_counts(void)
{
    BitJumperConfig b;
    DuelConfig a, d;

    deck(&b, 3, 5, BJ_PACE_NORMAL);
    duel_config(&a, &b, DS_HIVE, 24, 0);
    duel_config(&d, &b, DS_HIVE, 24, 4);             /* a full backdoor */
    CHECK(d.head == 20 && !a.head);
    duel_init(&d);
    CHECK(du.f[1].hp == d.hp[1] - d.hp[1] / 5);
    b.deck_condition = BJ_COND_JUNK;
    duel_config(&d, &b, DS_HIVE, 24, 0);
    CHECK(d.hp[0] < a.hp[0]);
    deck(&b, 5, 5, BJ_PACE_NORMAL);
    duel_config(&d, &b, DS_HIVE, 40, 0);
    CHECK(d.hp[0] > a.hp[0] && d.dmg[0] > a.dmg[0] && d.power[0] > a.power[0]);
    CHECK((d.kit & 7) == 7);
    deck(&b, 3, 5, BJ_PACE_NORMAL);
    b.daemon_slots[2] = 1;                   /* loaded, but too small a deck */
    b.skill_flags = BJ_SKILL_LATENCY;
    duel_config(&d, &b, DS_HIVE, 24, 0);
    CHECK(!(d.kit & DU_HAS_DASH) && d.rate[1] < a.rate[1]);
    b.skill_flags = BJ_SKILL_BUFFER;
    duel_config(&d, &b, DS_HIVE, 24, 0);
    duel_init(&d);
    CHECK(du.f[0].power == d.power[0]);
    b.skill_flags = BJ_SKILL_RIG_JOCKEY;
    duel_config(&d, &b, DS_HIVE, 24, 0);
    CHECK(d.regen[0] < a.regen[0]);
    b.autorun_tier = 0;
    duel_config(&d, &b, DS_HIVE, 24, 0);
    duel_init(&d);
    CHECK(!duel_autorun(1));
}

int main(int argc, char **argv)
{
    int print = argc > 1 && !strcmp(argv[1], "--balance");

    test_blows();
    test_jumping();
    test_programs();
    test_sysop();
    test_deck_counts();
    test_tricks();
    test_balance(print);
    test_odds();
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("all duel checks passed\n");
    return 0;
}
