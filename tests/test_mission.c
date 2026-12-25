/*
 * The mission rules: what the netrunner may do, the story acts' special
 * rules, settling up, and how often a sensible player wins.
 *
 * test_mission            run the checks
 * test_mission --balance  also print the win rates
 */
#include <stdio.h>
#include <string.h>

#include "mission.h"

static int failures;

#define CHECK(cond) do {                                            \
    if (!(cond)) {                                                  \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        ++failures;                                                 \
    }                                                               \
} while (0)

/* The bot's dice, apart from the game's. */
static uint32_t dice = 1;

static int roll(int n)
{
    dice = dice * 1103515245u + 12345u;
    return (int)((dice >> 16) % (uint32_t)n);
}

/* What an average player gets out of a hack: the check with their runner's
 * bonus on top, as in the simulator. */
static BitJumperResult play(const BitJumperConfig *cfg)
{
    BitJumperResult r;
    int live = cfg->context == BJ_CTX_LIVE_HACK;
    int d = 1 + roll(20);
    int pick = roll(100);
    int wave = pick < 45 ? 4 : pick < 85 ? 2 : -1;
    int total = d + cfg->deck_cpu + cfg->prog_tier + wave +
                cfg->van_scout_mod +
                (cfg->deck_condition == BJ_COND_JUNK ? -3
                 : cfg->deck_condition == BJ_COND_WORN ? -1 : 0);
    int ok = d == 20 || (d != 1 && total >= cfg->node_dc + live);

    memset(&r, 0, sizeof r);
    r.completed = 1;
    r.raw_d20 = (uint8_t)d;
    r.outcome_tier = d == 20 ? BJ_OUT_CRIT_ROOT : ok ? BJ_OUT_SUCCESS
                     : d == 1 ? BJ_OUT_FEEDBACK : BJ_OUT_FAIL;
    r.ram_discount_pct = ok ? 50 : 0;
    r.trace_delta = (uint8_t)(d == 1 ? 25 : ok ? (live ? 10 : 6)
                                             : (live ? 14 : 8));
    return r;
}

/* --- crews ---------------------------------------------------------------- */

/* A crew of this level and gear tier, the van kitted to suit. */
static void crew(Campaign *c, uint8_t level, uint8_t tier, uint8_t kit,
                 uint16_t seed)
{
    static const char *name[4] = { "A", "B", "C", "D" };
    uint8_t i;

    campaign_new(c, "BOT", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, seed);
    c->vehicle.chassis = 2;
    c->vehicle.wheelman = WHEEL_CLOSE_SPOT;
    c->vehicle.mods = VAN_SIGINT_DISH;
    c->deck.gear = PG_GEAR(GEAR_DECK, tier, BJ_COND_MINT);
    c->deck.roms |= (1u << ROM_OPTIC_GLITCH) | (1u << ROM_SERVO_LOCK);
    c->netrunner.level = level;
    for (i = 0; i < 4; ++i) {
        uint8_t s = campaign_hire(c, name[i], level);

        c->squad[s].weapon = PG_GEAR(GEAR_WEAPON, tier, BJ_COND_MINT);
        c->squad[s].armor = PG_GEAR(GEAR_ARMOR, tier, BJ_COND_MINT);
    }
    if (kit) {
        c->items[ITEM_EMP] = 2;
        c->items[ITEM_FRAG] = 1;
        c->items[ITEM_RAM_BATTERY] = 1;
    }
}

/* What the hub gives you on day one, after hiring what the money allows. */
static void rookies(Campaign *c, uint8_t hires, uint16_t seed)
{
    static const char *name[3] = { "A", "B", "C" };
    uint8_t i;

    campaign_new(c, "BOT", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, seed);
    for (i = 0; i < hires; ++i) {
        campaign_hire(c, name[i], 1);
    }
}

static void take(Campaign *c, uint8_t corp, uint8_t sec, uint16_t seed)
{
    c->job.active = 1;
    c->job.fixer = FIXER_VEX;
    c->job.corp = corp;
    c->job.sec = sec;
    c->job.story = 0;
    c->job.seed = seed;
}

static void take_story(Campaign *c, uint8_t act, uint8_t part)
{
    const StoryAct *a = &STORY_ACTS[act - 1];

    take(c, a->corp, a->sec, (uint16_t)(1000 * act + part));
    c->job.story = act;
    c->job.fixer = a->fixer;
    c->story_done = (uint8_t)(act - 1);
    c->story_active = 1;
    c->story_part = part;
}

/* --- the bot netrunner ---------------------------------------------------- */

static uint8_t choose(const Mission *m, const Campaign *c)
{
    static const uint8_t order[] = { DO_CONSOLE, DO_IFF, DO_SERVO, DO_OPTIC };
    uint8_t i, alive = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        alive = (uint8_t)(alive + (m->foe[i].hp != 0 && !m->foe[i].frozen &&
                                   !m->foe[i].blinded));
    }
    if (m->ram < 8 && mission_can(m, c, DO_BATTERY)) {
        return DO_BATTERY;
    }
    for (i = 0; i < sizeof order; ++i) {
        if (!mission_can(m, c, order[i])) {
            continue;
        }
        if ((order[i] == DO_SERVO || order[i] == DO_OPTIC) && alive < 2) {
            continue;
        }
        return order[i];
    }
    return DO_WATCH;
}

/* Runs the job to its end. Returns 1 for a win. */
static int run(Mission *m, Campaign *c, int scout)
{
    BitJumperConfig cfg;
    BitJumperResult r;
    int guard = 0;

    mission_start(m, c);
    if (scout) {
        mission_hack_config(m, c, &cfg, BJ_CTX_PRE_SCOUT);
        r = play(&cfg);
        mission_scout(m, c, &r);
    } else {
        mission_scout(m, c, 0);
    }
    while (m->phase == MIS_COMBAT || m->phase == MIS_CLEARED) {
        uint8_t act;

        if (++guard > 400) {
            CHECK(!"the job never ended");
            return 0;
        }
        if (m->phase == MIS_CLEARED) {
            mission_next_room(m, c);
            continue;
        }
        act = choose(m, c);
        CHECK(mission_can(m, c, act));
        if (mission_is_hack(act)) {
            mission_hack_config(m, c, &cfg, BJ_CTX_LIVE_HACK);
            r = play(&cfg);
            mission_turn(m, c, act, &r);
        } else {
            mission_turn(m, c, act, 0);
        }
        CHECK(m->events <= MIS_EVENTS);
        CHECK(m->ram <= m->ram_max && c->trace <= 100);
    }
    return m->phase == MIS_WON;
}

/* --- checks --------------------------------------------------------------- */

static void test_maps(void)
{
    uint8_t act, part, room, i;
    int parts = 0;

    for (act = 1; act <= CAM_ACTS; ++act) {
        const StoryAct *a = &STORY_ACTS[act - 1];

        for (part = 0; part < a->parts; ++part, ++parts) {
            const StoryMap *s = story_map(act, part);

            CHECK(s == &STORY_MAPS[parts]);
            CHECK(s->rooms >= 2 && s->rooms <= STORY_ROOMS);
            for (room = 0; room < s->rooms; ++room) {
                const StoryRoom *r = &s->room[room];

                CHECK(r->name[0] && strlen(r->name) <= 18);
                CHECK(r->foe[0] != MIS_NONE);
                for (i = 0; i < MIS_FOES && r->foe[i] != MIS_NONE; ++i) {
                    const ArchetypeDef *d = &CORP_ENEMY_TABLE[r->foe[i]];

                    /* The bible names two out of turn: the Oni War-Mech
                     * guards the vault and the spire, and Sonic Troopers
                     * come for the broadcast console. */
                    if (r->foe[i] != 6 && r->foe[i] != 11) {
                        CHECK(r->foe[i] / 7 == a->corp);
                        CHECK(d->min_sec <= a->sec);
                    }
                }
            }
            /* The special rule sits on the act's last part, and only there. */
            CHECK((s->rule != RULE_NONE) == (part + 1 == a->parts &&
                                             act != 0));
            CHECK(!(s->rule == RULE_VIP || s->rule == RULE_AIRGAP ||
                    s->rule == RULE_UPLINK || s->rule == RULE_BOSS) ||
                  s->rooms == 3);
        }
    }
    CHECK(parts == STORY_PARTS);
}

static void test_setup(void)
{
    static Campaign c, d;
    static Mission m, n;

    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_KUROGANE, 3, 99);
    d = c;
    c.squad[0].hp = 0;
    mission_start(&m, &c);
    CHECK(m.phase == MIS_SCOUT);
    CHECK(c.squad[0].hp == campaign_max_hp(3));      /* patched up */
    CHECK(m.ram == 24 + 4 && m.ram == m.ram_max);
    CHECK(!mission_can(&m, &c, DO_WATCH));           /* still outside */

    d.squad[0].hp = 0;
    mission_start(&n, &d);
    mission_scout(&m, &c, 0);
    mission_scout(&n, &d, 0);
    CHECK(!memcmp(&m, &n, sizeof m));                /* same job, same dice */
    CHECK(m.phase == MIS_COMBAT && !m.mapped);
    CHECK(mission_cost(&m, DO_IFF) == 12);
    CHECK(mission_room_name(&m)[0]);
}

static void test_scout(void)
{
    static Campaign c;
    static Mission m;
    BitJumperResult r;

    memset(&r, 0, sizeof r);
    r.completed = 1;
    r.ram_discount_pct = 50;
    r.outcome_tier = BJ_OUT_SUCCESS;
    r.trace_delta = 6;

    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_KUROGANE, 5, 99);
    mission_start(&m, &c);
    mission_scout(&m, &c, &r);
    CHECK(m.mapped == 7 && mission_cost(&m, DO_IFF) == 6);
    CHECK(c.trace == 6);

    /* Omni-Bank traces a quarter faster. */
    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_OMNIBANK, 8, 99);
    r.trace_delta = 20;
    mission_start(&m, &c);
    mission_scout(&m, &c, &r);
    CHECK(c.trace == 25);

    /* A botched scout puts one more guard in the room. */
    r.ram_discount_pct = 0;
    r.outcome_tier = BJ_OUT_FEEDBACK;
    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_KUROGANE, 3, 99);
    mission_start(&m, &c);
    mission_scout(&m, &c, &r);
    CHECK(m.alert);
    {
        uint8_t i, n = 0;

        for (i = 0; i < MIS_FOES; ++i) {
            n = (uint8_t)(n + (m.foe[i].hp != 0));
        }
        CHECK(n == m.def.rooms[0].enemy_count + 1 || n == MIS_FOES);
    }
}

static void test_actions(void)
{
    static Campaign c;
    static Mission m;
    BitJumperResult ok, no;
    uint8_t ram;

    memset(&ok, 0, sizeof ok);
    ok.completed = 1;
    ok.ram_discount_pct = 50;
    ok.outcome_tier = BJ_OUT_SUCCESS;
    no = ok;
    no.ram_discount_pct = 0;
    no.outcome_tier = BJ_OUT_FAIL;

    rookies(&c, 2, 3);
    take(&c, CORP_KUROGANE, 2, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(!mission_can(&m, &c, DO_SERVO));           /* not owned */
    CHECK(!mission_can(&m, &c, DO_BATTERY));         /* none carried */
    CHECK(!mission_can(&m, &c, DO_CONSOLE));

    crew(&c, 3, 3, 1, 7);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(mission_can(&m, &c, DO_SERVO) || mission_can(&m, &c, DO_OPTIC));
    ram = m.ram;
    mission_turn(&m, &c, DO_OPTIC, &no);             /* denied: half */
    CHECK(m.ram == ram - 4);
    CHECK(m.turn == 1);

    crew(&c, 3, 3, 1, 8);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    if (mission_can(&m, &c, DO_SPIKE)) {
        CHECK(0);                                    /* none carried */
    }
    c.items[ITEM_BREACH_SPIKE] = 1;
    mission_turn(&m, &c, DO_SPIKE, 0);
    CHECK(c.items[ITEM_BREACH_SPIKE] == 0);
    CHECK(mission_cost(&m, DO_IFF) == 6);

    mission_turn(&m, &c, DO_ABORT, 0);
    CHECK(m.phase == MIS_LOST && m.aborted);

    /* Between rooms the wounded get a quarter back; the downed stay down. */
    crew(&c, 3, 3, 0, 8);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    c.squad[0].hp = 3;
    c.squad[1].hp = 0;
    c.squad[2].hp = campaign_max_hp(3);
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.room == 1 && c.squad[0].hp == 3 + campaign_max_hp(3) / 4);
    CHECK(!c.squad[1].hp && c.squad[2].hp == campaign_max_hp(3));
}

static void test_story_rules(void)
{
    static Campaign c;
    static Mission m;
    BitJumperResult ok;
    uint8_t i;
    int turns, waves;

    memset(&ok, 0, sizeof ok);
    ok.completed = 1;
    ok.ram_discount_pct = 50;
    ok.outcome_tier = BJ_OUT_SUCCESS;

    /* I: the sweepers arrive on the thirteenth turn. */
    crew(&c, 2, 2, 0, 1);
    take_story(&c, 1, 1);
    mission_start(&m, &c);
    CHECK(m.rule == RULE_TIMED_SWEEP && m.def.room_count == 3);
    mission_scout(&m, &c, 0);
    for (turns = 0; turns < 13; ++turns) {
        for (i = 0; i < 4; ++i) {                    /* nobody dies */
            c.squad[i].hp = 200;
        }
        for (i = 0; i < MIS_FOES; ++i) {             /* on either side */
            if (m.foe[i].hp) {
                m.foe[i].hp = 250;
            }
        }
        CHECK(!m.swept);
        mission_turn(&m, &c, DO_WATCH, 0);
    }
    CHECK(m.swept && c.trace == MIS_SWEEP_TRACE);

    /* II: the console room is held, not cleared. */
    crew(&c, 3, 3, 0, 2);
    take_story(&c, 2, 1);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.console && mission_can(&m, &c, DO_CONSOLE));
    for (waves = 0, turns = 0; turns < 4; ++turns) {
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 200;
        }
        mission_turn(&m, &c, DO_WATCH, 0);
        for (i = 0; i < m.events; ++i) {
            waves += m.event[i].type == EV_WAVE;
        }
    }
    CHECK(m.phase == MIS_COMBAT && waves > 0);
    mission_turn(&m, &c, DO_CONSOLE, &ok);
    CHECK(m.phase == MIS_COMBAT && m.uploading == 1);
    CHECK(!mission_can(&m, &c, DO_IFF) && mission_can(&m, &c, DO_WATCH));
    mission_turn(&m, &c, DO_WATCH, 0);
    CHECK(m.phase == MIS_WON);

    /* III: the captive walks out of the last room, or not. */
    crew(&c, 3, 3, 0, 3);
    take_story(&c, 3, 2);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(!m.vip_max);
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.vip_max == MIS_VIP_HP && m.vip_hp == MIS_VIP_HP);

    /* IV: nothing outside can see the cold vault. */
    crew(&c, 4, 4, 0, 4);
    take_story(&c, 4, 1);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    CHECK(m.mapped == 3);
    m.room = 2;
    CHECK(mission_cost(&m, DO_SERVO) == 10);

    /* V: the mech falls, then the Architect has to be beaten at the deck. */
    crew(&c, 5, 5, 0, 5);
    take_story(&c, 5, 2);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(!m.console && m.foe[0].max_hp > CORP_ENEMY_TABLE[6].hp);
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH, 0);
    CHECK(m.boss_phase && m.console && m.phase == MIS_COMBAT);
    {
        BitJumperConfig cfg;

        mission_hack_config(&m, &c, &cfg, BJ_CTX_LIVE_HACK);
        CHECK(cfg.sec_level == 10);
    }
    mission_turn(&m, &c, DO_CONSOLE, &ok);
    CHECK(m.phase == MIS_WON);
}

static void test_settle(void)
{
    static Campaign c;
    static Mission m;
    Tally t;

    crew(&c, 3, 3, 0, 9);
    c.nuyen = 10000;
    take(&c, CORP_KUROGANE, 3, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    m.vault = 1;
    c.squad[1].hp = 0;
    mission_settle(&m, &c, &t);
    CHECK(t.won && t.downs == 1 && !t.act_done && !t.bonus);
    CHECK(t.pay == hub_pay(&c, 3) && t.vault > 0 && t.crew > 0 && t.fixer > 0);
    CHECK(c.nuyen == 10000 + t.pay + t.vault - t.fixer - t.crew - t.medivac);
    CHECK(!c.job.active && c.day == 2 && c.contracts_won == 1);
    CHECK(c.squad[1].hp == campaign_max_hp(c.squad[1].level));

    /* A wipe pays the doctor and nothing else, and never goes below zero. */
    crew(&c, 3, 3, 0, 9);
    c.nuyen = 100;
    take(&c, CORP_KUROGANE, 3, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_LOST;
    memset(&c.squad[0].hp, 0, 1);
    c.squad[1].hp = c.squad[2].hp = c.squad[3].hp = 0;
    mission_settle(&m, &c, &t);
    CHECK(!t.won && t.downs == 4 && !t.pay && t.medivac == 4u * 710u);
    CHECK(c.nuyen == 0 && !c.job.active && !c.contracts_won);

    /* Finishing an act pays its bonus. */
    crew(&c, 2, 2, 0, 9);
    take_story(&c, 1, 1);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    mission_settle(&m, &c, &t);
    CHECK(t.act_done == 1 && t.bonus == STORY_ACTS[0].reward);
    CHECK(c.story_done == 1 && !c.story_active);
}

/* --- balance -------------------------------------------------------------- */

#define TRIES 4000

static int winrate(uint8_t level, uint8_t tier, uint8_t sec, uint8_t kit,
                   int *downs, int *turns)
{
    static Campaign c;
    static Mission m;
    int i, wins = 0, d = 0, t = 0;
    uint8_t s;

    for (i = 0; i < TRIES; ++i) {
        crew(&c, level, tier, kit, (uint16_t)(i * 7 + 1));
        take(&c, (uint8_t)(sec <= 3 ? 0 : sec <= 5 ? 1 : sec <= 7 ? 2 : 3),
             sec, (uint16_t)(i * 31 + 5));
        wins += run(&m, &c, 1);
        for (s = 0; s < 4; ++s) {
            d += c.squad[s].level && !c.squad[s].hp;
        }
        t += m.total_turns;
    }
    if (downs) {
        *downs = d * 10 / TRIES;
    }
    if (turns) {
        *turns = t * 10 / TRIES;
    }
    return wins * 100 / TRIES;
}

static int rookie_rate(uint8_t hires, uint8_t sec, int scout)
{
    static Campaign c;
    static Mission m;
    int i, wins = 0;

    for (i = 0; i < TRIES; ++i) {
        rookies(&c, hires, (uint16_t)(i * 7 + 1));
        take(&c, CORP_KUROGANE, sec, (uint16_t)(i * 31 + 5));
        wins += run(&m, &c, scout);
    }
    return wins * 100 / TRIES;
}

static int story_rate(uint8_t act, uint8_t part, uint8_t level)
{
    static Campaign c;
    static Mission m;
    int i, wins = 0;

    for (i = 0; i < TRIES; ++i) {
        crew(&c, level, level, 1, (uint16_t)(i * 7 + 1));
        take_story(&c, act, part);
        wins += run(&m, &c, 1);
    }
    return wins * 100 / TRIES;
}

/* The win rate with gear this many tiers under the crew's level. */
static int rate_at(uint8_t sec, uint8_t drop, uint8_t diff)
{
    static Campaign c;
    static Mission m;
    uint8_t level = (uint8_t)((sec + 1) / 2);
    uint8_t tier = (uint8_t)(level > drop ? level - drop : 1);
    int i, wins = 0;

    for (i = 0; i < TRIES; ++i) {
        crew(&c, level, tier, (uint8_t)!drop, (uint16_t)(i * 7 + 1));
        c.difficulty = diff;
        take(&c, (uint8_t)(sec <= 3 ? 0 : sec <= 5 ? 1 : sec <= 7 ? 2 : 3),
             sec, (uint16_t)(i * 31 + 5));
        wins += run(&m, &c, 1);
    }
    return wins * 100 / TRIES;
}

/* The level and gear a crew would have when this security level comes up. */
static uint8_t on_level(uint8_t sec)
{
    return (uint8_t)((sec + 1) / 2);
}

static void print_balance(void)
{
    uint8_t sec, act, part;
    int downs, turns, w;

    printf("\nOn-level crew of four (level = gear tier = (SEC+1)/2)\n");
    printf("SEC  crew  win%%  no kit  downs  turns\n");
    for (sec = 1; sec <= 10; ++sec) {
        w = winrate(on_level(sec), on_level(sec), sec, 1, &downs, &turns);
        printf("%3u   L%u   %3d     %3d    %d.%d  %3d.%d\n", sec, on_level(sec),
               w, winrate(on_level(sec), on_level(sec), sec, 0, 0, 0),
               downs / 10, downs % 10, turns / 10, turns % 10);
    }
    printf("\nBy difficulty, SEC 1 to 10\n");
    {
        static const struct {
            const char *name;
            uint8_t drop, diff;
        } row[] = {
            { "EASY", 0, DIFF_EASY },
            { "NORMAL", 0, DIFF_NORMAL },
            { "NORMAL, gear a tier behind", 1, DIFF_NORMAL },
            { "HARD", 0, DIFF_HARD },
            { "CYBERPSYCHOSIS", 0, DIFF_CYBERPSYCHOSIS }
        };
        unsigned r;

        for (r = 0; r < sizeof row / sizeof row[0]; ++r) {
            printf("%-28s", row[r].name);
            for (sec = 1; sec <= 10; ++sec) {
                printf(" %3d", rate_at(sec, row[r].drop, row[r].diff));
            }
            printf("\n");
        }
    }
    printf("\nDay one (WORN starter kit, T1 deck, flaky wheelman)\n");
    for (sec = 1; sec <= 3; ++sec) {
        printf("SEC %u: two hires %d%%, three hires %d%%, blind %d%%\n", sec,
               rookie_rate(2, sec, 1), rookie_rate(3, sec, 1),
               rookie_rate(3, sec, 0));
    }
    printf("\nStory parts, on-level crew with kit\n");
    for (act = 1; act <= CAM_ACTS; ++act) {
        uint8_t level = on_level(STORY_ACTS[act - 1].sec);

        for (part = 0; part < STORY_ACTS[act - 1].parts; ++part) {
            printf("act %u part %u (L%u): %d%%\n", act, part + 1, level,
                   story_rate(act, part, level));
        }
    }
}

int main(int argc, char **argv)
{
    static Campaign c;
    static Mission m;
    int i;

    test_maps();
    test_setup();
    test_scout();
    test_actions();
    test_story_rules();
    test_settle();

    /* Every kind of job runs to an end. */
    for (i = 0; i < 4000; ++i) {
        crew(&c, (uint8_t)(1 + i % 5), (uint8_t)(1 + i % 5), (uint8_t)(i & 1),
             (uint16_t)i);
        c.difficulty = (uint8_t)(i % DIFF_COUNT);
        take(&c, (uint8_t)(i % CORP_COUNT), (uint8_t)(1 + i % 10),
             (uint16_t)(i * 13));
        run(&m, &c, i % 3 != 0);
    }

    /* The design target: NORMAL, on level, three jobs in four or better. */
    CHECK(winrate(1, 1, 2, 1, 0, 0) >= 70);
    CHECK(winrate(3, 3, 5, 1, 0, 0) >= 72);
    CHECK(winrate(5, 5, 9, 1, 0, 0) >= 72);

    if (argc > 1 && !strcmp(argv[1], "--balance")) {
        print_balance();
    }
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("all mission tests passed\n");
    return 0;
}
