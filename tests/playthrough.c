/*
 * The whole campaign, played by a bot: it hires, shops, picks contracts, runs
 * them and settles up, through the same calls the screens make, until the
 * finale is won. Every save is written and read back on the way.
 *
 *   playthrough            a short check: no job hangs, no save breaks
 *   playthrough --report   many campaigns on each difficulty
 *   playthrough --log N    one NORMAL campaign from seed N, job by job
 */
#include <stdlib.h>

#define main mission_tests
#include "test_mission.c"
#undef main

#define DAY_LIMIT  600
#define RESERVE    800u           /* kept back for the doctor              */

typedef struct {
    int done;                     /* the finale won                        */
    int days, jobs, wins, waits;
    int won_day[CAM_MISSIONS];    /* day each story mission was won, or 0  */
    int story_tries[CAM_MISSIONS], story_losses[CAM_MISSIONS];
    uint8_t level, tier;          /* at the end                            */
    uint32_t nuyen;
} Run;

static int logging;

/* --- shopping ------------------------------------------------------------- */

static uint8_t stash_find(const Campaign *c, uint8_t gear)
{
    uint8_t i;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        if (c->stash[i] == gear) {
            return i;
        }
    }
    return CAM_STASH_MAX;
}

/* Anything not being worn goes to the fence. */
static void sell_spares(Campaign *c)
{
    uint8_t i;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        if (c->stash[i]) {
            hub_sell(c, i);
        }
    }
}

/* Wear whatever in the stash is better than what is worn. */
static void wear_better(Campaign *c)
{
    uint8_t i, s, gear, tier;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        gear = c->stash[i];
        if (!gear) {
            continue;
        }
        tier = PG_GEAR_TIER(gear);
        if (PG_GEAR_KIND(gear) == GEAR_DECK) {
            if (tier > campaign_deck_tier(c)) {
                campaign_equip(c, i, 0);
            }
            continue;
        }
        for (s = 0; s < CAM_SQUAD_MAX; ++s) {
            uint8_t worn = PG_GEAR_KIND(gear) == GEAR_WEAPON
                ? c->squad[s].weapon : c->squad[s].armor;

            if (c->squad[s].level && tier > PG_GEAR_TIER(worn)) {
                campaign_equip(c, i, s);
                break;
            }
        }
    }
}

/* Raise the worst piece of kit by one tier. 0 when nothing is affordable. */
static int upgrade(Campaign *c)
{
    uint8_t s, best_kind = GEAR_KINDS, best_seat = 0, tier = 5, t, gear;

    for (s = 0; s < CAM_SQUAD_MAX; ++s) {
        if (!c->squad[s].level) {
            continue;
        }
        t = PG_GEAR_TIER(c->squad[s].weapon);
        if (t < tier) {
            tier = t;
            best_kind = GEAR_WEAPON;
            best_seat = s;
        }
        t = PG_GEAR_TIER(c->squad[s].armor);
        if (t < tier) {
            tier = t;
            best_kind = GEAR_ARMOR;
            best_seat = s;
        }
    }
    if (campaign_deck_tier(c) <= tier && campaign_deck_tier(c) < 5) {
        tier = campaign_deck_tier(c);
        best_kind = GEAR_DECK;
    }
    if (best_kind == GEAR_KINDS) {
        return 0;
    }
    gear = PG_GEAR(best_kind, tier + 1, BJ_COND_MINT);
    if (c->nuyen < hub_gear_price(gear) + RESERVE ||
        hub_buy_gear(c, gear) != HUB_OK) {
        return 0;
    }
    campaign_equip(c, stash_find(c, gear), best_seat);
    return 1;
}

static void shop(Campaign *c)
{
    static const uint8_t want[][2] = {
        { ITEM_EMP, 2 }, { ITEM_FRAG, 1 }, { ITEM_RAM_BATTERY, 1 }
    };
    Recruit r;
    uint8_t i, lv;

    for (lv = CAM_LEVEL_MAX; lv; --lv) {          /* the best hands first */
        for (i = 0; i < CAM_CONTACTS; ++i) {      /* someone they know    */
            if (i < campaign_contacts(c) && c->contacts[i].level == lv &&
                hub_call(c, i) == HUB_OK) {
                --i;
            }
        }
        for (i = 0; i < HUB_RECRUITS; ++i) {
            hub_recruit(c, i, &r);
            if (!r.taken && r.level == lv) {
                hub_hire_recruit(c, i);
            }
        }
    }
    wear_better(c);
    sell_spares(c);
    if (c->vehicle.chassis == 1 && c->nuyen > 3500u + 2000u) {
        hub_upgrade_chassis(c);
    }
    for (i = 0; i < HUB_SOFTWARE; ++i) {
        const Software *s = &HUB_STOCK[i];

        if (s->kind == SOFT_ROM && !hub_owns(c, i) &&
            (s->id == ROM_OPTIC_GLITCH || s->id == ROM_SERVO_LOCK ||
             (s->id == ROM_CLOCK_SLIP && campaign_deck_tier(c) >= 2) ||
             (s->id == ROM_PHASE_DASH && campaign_deck_tier(c) >= 4)) &&
            c->nuyen >= s->price + RESERVE) {
            hub_buy_software(c, i);
        }
    }
    while (upgrade(c)) {
    }
    sell_spares(c);
    for (i = 0; i < sizeof want / sizeof want[0]; ++i) {
        while (c->items[want[i][0]] < want[i][1] &&
               c->nuyen >= hub_item_price(want[i][0]) + 2000u &&
               hub_buy_item(c, want[i][0]) == HUB_OK) {
        }
    }
}

/* --- picking work --------------------------------------------------------- */

/* The security level this crew is built for: matched gear and levels win at
 * about twice their tier. */
static uint8_t strength(const Campaign *c)
{
    int tiers = 0, levels = 0, n = 0, s;

    for (s = 0; s < CAM_SQUAD_MAX; ++s) {
        if (c->squad[s].level) {
            tiers += PG_GEAR_TIER(c->squad[s].weapon) +
                     PG_GEAR_TIER(c->squad[s].armor);
            levels += c->squad[s].level;
            ++n;
        }
    }
    if (!n) {
        return 1;
    }
    tiers = (tiers + n) / (2 * n);
    levels = (levels + n / 2) / n;
    s = tiers + levels;
    return (uint8_t)(s < 1 ? 1 : s);
}

/* Bad odds against the Sys-Op, as the job sheet says. No deck beats the best
 * one, so with that there is nothing to wait for. */
static int outclassed(const Campaign *c, const Offer *o)
{
    uint8_t who = mission_sysop(o->corp, o->sec, o->seed, o->story,
                                c->story_part);

    return who && campaign_deck_tier(c) < 5 &&
           mission_duel_odds(c, who, o->sec, 0) == ODDS_POOR;
}

/* 0 when there is nothing worth taking today. */
static int pick_job(Campaign *c, int nerve, Offer *out)
{
    Offer o, best;
    int limit = strength(c) + nerve;
    int found = 0;
    uint8_t i;

    uint8_t next = c->story_done, wanted;

    if (hub_story_offer(c, &o) && o.sec <= limit && !outclassed(c, &o)) {
        *out = o;
        return 1;
    }
    /* Work for whoever's story is next, while their trust is short. */
    wanted = next < CAM_BROKERS && c->trust[next] < campaign_fixer_needs(next)
        ? next : CAM_BROKERS;
    for (i = 0; i < HUB_OFFERS; ++i) {
        if (!hub_offer(c, i, &o) || outclassed(c, &o)) {
            continue;
        }
        if (o.fixer == wanted && o.sec <= limit) {
            *out = o;
            return 1;
        }
        if (!found || (o.sec <= limit ? o.sec > best.sec || best.sec > limit
                                      : o.sec < best.sec)) {
            best = o;
            found = 1;
        }
    }
    if (found) {
        *out = best;
    }
    return found;
}

/* --- a campaign ----------------------------------------------------------- */

static void check_save(const Campaign *c)
{
    static Campaign back;
    static uint8_t buf[CAM_SAVE_MAX], again[CAM_SAVE_MAX];
    uint16_t len = campaign_save(c, buf, sizeof buf);

    CHECK(campaign_load(&back, buf, len) == CAM_LOAD_OK);
    CHECK(campaign_save(&back, again, sizeof again) == len &&
          !memcmp(buf, again, len));
}

static void campaign_run(uint16_t seed, uint8_t difficulty, Run *out)
{
    static Campaign c;
    static Mission m;
    static Tally t;
    Offer o;
    int nerve = 0;                /* down after a loss, back after a win   */

    memset(out, 0, sizeof *out);
    campaign_new(&c, "BOT", BJ_SKILL_CARRIER_STAB, difficulty, seed);
    while (c.story_done < CAM_ARCS && c.day < DAY_LIMIT) {
        int won;
        uint8_t mission = 0;

        shop(&c);
        CHECK(campaign_payroll_pct(&c) <= CAM_PAYROLL_CAP);
        if (!pick_job(&c, nerve, &o)) {
            hub_next_day(&c);
            ++out->waits;
            continue;
        }
        if (o.story) {
            mission = story_index(o.story, c.story_part);
        }
        CHECK(hub_accept(&c, &o) == HUB_OK);
        check_save(&c);
        won = run(&m, &c, 1);
        mission_settle(&m, &c, &t);
        check_save(&c);
        CHECK(!c.job.active && t.won == won);
        ++out->jobs;
        out->wins += won;
        if (o.story) {
            ++out->story_tries[mission];
            out->story_losses[mission] += !won;
            if (won) {
                out->won_day[mission] = c.day;
            }
        }
        nerve = won ? (nerve < 0 ? nerve + 1 : 0) : (nerve > -3 ? nerve - 1
                                                                : nerve);
        if (logging) {
            printf("day %3d %s sec %2d %s  str %2d  cred %3u  " "%6lu yen  "
                   "arcs %d\n", c.day - 1, o.story ? "STORY" : "job  ", o.sec,
                   won ? "won " : "lost", strength(&c), c.cred,
                   (unsigned long)c.nuyen, c.story_done);
        }
    }
    out->done = c.story_done >= CAM_ARCS;
    out->days = c.day;
    out->level = c.squad[0].level;
    out->tier = PG_GEAR_TIER(c.squad[0].weapon);
    out->nuyen = c.nuyen;
}

#define RUNS 200

static void report(void)
{
    static const char *name[DIFF_COUNT] = {
        "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
    };
    uint8_t d;

    printf("%d campaigns a difficulty, %d day limit\n\n", RUNS, DAY_LIMIT);
    for (d = 0; d < DIFF_COUNT; ++d) {
        long days = 0, jobs = 0, wins = 0;
        long at[CAM_MISSIONS] = { 0 }, tries[CAM_MISSIONS] = { 0 };
        long lost[CAM_MISSIONS] = { 0 };
        int reached[CAM_MISSIONS] = { 0 };
        int done = 0, i, a;

        for (i = 0; i < RUNS; ++i) {
            Run r;

            campaign_run((uint16_t)(i * 131 + 7), d, &r);
            done += r.done;
            jobs += r.jobs;
            wins += r.wins;
            days += r.done ? r.days : 0;
            for (a = 0; a < CAM_MISSIONS; ++a) {
                tries[a] += r.story_tries[a];
                lost[a] += r.story_losses[a];
                if (r.won_day[a]) {
                    ++reached[a];
                    at[a] += r.won_day[a];
                }
            }
        }
        printf("%-14s finished %3d%%  contracts and story jobs won %2ld%%",
               name[d], done * 100 / RUNS, jobs ? wins * 100 / jobs : 0);
        printf("  days to finish %ld\n", done ? days / done : 0);
        printf("  mission             won by day  lost %%\n");
        for (a = 0; a < CAM_MISSIONS; ++a) {
            printf("  %-18s %10ld  %6ld\n", STORY_MISSIONS[a].title,
                   reached[a] ? at[a] / reached[a] : 0,
                   tries[a] ? lost[a] * 100 / tries[a] : 0);
        }
        printf("\n");
    }
}

int main(int argc, char **argv)
{
    Run r;
    int i;

    if (argc > 1 && !strcmp(argv[1], "--report")) {
        report();
    } else if (argc > 2 && !strcmp(argv[1], "--log")) {
        logging = 1;
        campaign_run((uint16_t)atoi(argv[2]), DIFF_NORMAL, &r);
    } else {
        for (i = 0; i < 12; ++i) {
            campaign_run((uint16_t)(i * 131 + 7), (uint8_t)(i % DIFF_COUNT),
                         &r);
            CHECK(r.jobs > 0);
        }
    }
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    if (argc < 2) {
        printf("all playthroughs ran clean\n");
    }
    return 0;
}
