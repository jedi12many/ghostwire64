/*
 * The mission rules: what the netrunner may do, the story acts' special
 * rules, settling up, and how often a sensible player wins.
 *
 * test_mission            run the checks
 * test_mission --balance [part]  also print the win rates
 */
#include <stdio.h>
#include <stdlib.h>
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

/* How far an average player gets: to the end one dash in seven, past three
 * quarters and past halfway most of the rest, and now and then nowhere. */
static BitJumperResult dash(const BitJumperConfig *cfg)
{
    BitJumperResult r;
    int pick = roll(100);
    int far = pick < 15 ? 100 : pick < 45 ? 78 : pick < 85 ? 55 : 10;
    int head = 5 * (cfg->deck_cpu + cfg->prog_tier + cfg->van_scout_mod +
                    (cfg->deck_condition == BJ_COND_JUNK ? -3
                     : cfg->deck_condition == BJ_COND_WORN ? -1 : 0));

    memset(&r, 0, sizeof r);
    r.completed = 1;
    if (far < 100) {
        far += head > BJ_HEAD_MAX ? BJ_HEAD_MAX : head;
        far = far < 0 ? 0 : far > 99 ? 99 : far;
        r.trace_delta = 12;                      /* most dashes end in a crash */
    }
    r.reach = (uint8_t)far;
    r.outcome_tier = BJ_OUT_SUCCESS;
    r.wave_skill_bonus =
        (int8_t)bit_jumper_mark_bonus((uint8_t)(far / BJ_MARK_PCT));
    r.ram_discount_pct = far >= 2 * BJ_MARK_PCT ? BJ_RAM_DISCOUNT : 0;
    return r;
}

/* What an average player gets out of a hack: the check with their runner's
 * bonus on top, as in the simulator. */
static BitJumperResult play(const BitJumperConfig *cfg)
{
    BitJumperResult r;
    int live = cfg->context == BJ_CTX_LIVE_HACK;
    int d, pick;

    if (cfg->dash) {
        return dash(cfg);
    }
    d = 1 + roll(20);
    pick = roll(100);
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

#define POCKET(which) PG_GEAR(GEAR_POCKET, which, BJ_COND_MINT)

/* A crew of this level and gear tier, the van kitted to suit. */
static void crew(Campaign *c, uint8_t level, uint8_t tier, uint8_t kit,
                 uint16_t seed)
{
    static const char *name[4] = { "A", "B", "C", "D" };
    uint8_t i;

    campaign_new(c, "BOT", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, seed);
    c->vehicle.chassis = 2;
    campaign_driver_set(&c->driver, "DEX", 1, DRV_PARKING, 0);
    c->vehicle.mods = VAN_SIGINT_DISH;
    c->deck.gear = PG_GEAR(GEAR_DECK, tier, BJ_COND_MINT);
    c->deck.roms |= (1u << ROM_OPTIC_GLITCH) | (1u << ROM_SERVO_LOCK);
    /* The daemons a deck like this would be running by now. */
    if (tier >= 3) {
        c->deck.roms |= 1u << ROM_CLOCK_SLIP;
        c->deck.daemon_slots[1] = 1;
    }
    if (tier >= 4) {
        c->deck.roms |= 1u << ROM_PHASE_DASH;
        c->deck.daemon_slots[2] = 1;
    }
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
    static const char *name[4] = { "A", "B", "C", "D" };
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

static void take_story(Campaign *c, uint8_t arc, uint8_t part)
{
    const StoryMission *job = story_mission(arc, part);

    take(c, job->corp, job->sec, (uint16_t)(1000 * arc + part));
    c->job.story = arc;
    c->job.fixer = STORY_ARCS[arc - 1].fixer;
    c->story_done = (uint8_t)(arc - 1);
    c->story_active = 1;
    c->story_part = part;
}

/* --- the bot netrunner ---------------------------------------------------- */

/* The toughest untouched target this quick-hack fits. */
static uint8_t best_target(const Mission *m, const Campaign *c, uint8_t hack)
{
    uint8_t i, best = MIS_NONE, hp = 0;

    for (i = 0; i <= MIS_TGT_TURRET; ++i) {
        uint8_t size = i == MIS_TGT_TURRET ? m->turret_hp : m->foe[i].hp;

        if (size > hp && mission_can_hack(m, c, hack, i)) {
            best = i;
            hp = size;
        }
    }
    return best;
}

#ifdef MIS_GHOSTS
/* How the bot deals with a Sys-Op: jolts, and a duel now and then; never a
 * duel, whoever asks; or a duel whenever one can be had. */
enum { MIXED, SHY, DUELLIST };
static uint8_t manner = MIXED;
static struct {
    long rooms, won, lost, held, turns, dares, refused, undone, tampered, struck;
    long melted, pod, broken, hacked, back;
    long gear, choked, choke, drones, countered, downs, blocked;
} spook;
#ifdef MIS_POD
static uint8_t unarmed;                  /* Sys-Ops with nothing in the room */

/* Whether what is in the room is worth a turn of the ghost's. */
static uint8_t pressed(const Mission *m, const Campaign *c)
{
    uint8_t i, n = 0;

    for (i = 0; m->gas && i < CAM_SQUAD_MAX; ++i) {
        n = (uint8_t)(n + (c->squad[i].level && c->squad[i].hp &&
                           mission_gassed(m, m->at[i]) == 1));
    }
    for (i = 0; m->lights && i < CAM_SQUAD_MAX; ++i) {
        n = (uint8_t)(n + (c->squad[i].level && c->squad[i].hp &&
                           mission_lit(m, m->at[i])));
    }
    if (n > 1 || mission_swarm(m) == MIS_SWARM) {
        return 1;
    }
    for (i = n = 0; i < MIS_GUARDS; ++i) {
        n = (uint8_t)(n + (m->foe[i].hp && m->foe[i].shield > 4));
    }
    return n > 2;
}
#endif

/* What the ghost does this turn, or DO_WATCH to help the crew instead. */
static uint8_t haunt(Mission *m, const Campaign *c)
{
    int i;

    if (!m->sysop) {
        return DO_WATCH;
    }
    if (manner != SHY && mission_can(m, c, DO_DUEL) &&
        (manner == DUELLIST || m->turn % 5 == 3)) {
        return DO_DUEL;
    }
#ifdef MIS_POD
    if (mission_can(m, c, DO_COUNTER) && pressed(m, c) && !(m->turn & 1)) {
        ++spook.countered;
        return DO_COUNTER;
    }
    /* The guards are down: a way in for the crew, unless a jolt will do. */
    if (mission_room_quiet(m) &&
        mission_can(m, c, DO_MELT) &&
        m->signal[GHOST_OP] > MIS_JOLT + campaign_deck_cpu(c)) {
        ++spook.melted;
        return DO_MELT;
    }
#endif
    if (mission_can(m, c, DO_JOLT)) {
        return DO_JOLT;
    }
    /* Out of reach: after them, for next time. */
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (field_dist((uint8_t)i, m->haunt[GHOST_OP]) <= MIS_REACH &&
            mission_haunt(m, (uint8_t)i)) {
            break;
        }
    }
    return DO_WATCH;
}
#endif

/* Upload what is worth uploading, then say what to do with the turn. */
static uint8_t choose(Mission *m, const Campaign *c)
{
    static const uint8_t order[] = { DO_IFF, DO_SERVO, DO_OPTIC };
    uint8_t i, t, k;

#ifdef MIS_GHOSTS
#ifdef MIS_POD
    /* One thing a turn: the crew's turn to be helped is every other one, as
     * long as there is somebody to help them with. */
    uint8_t net = haunt(m, c), save = 0;

    if (m->sysop && net != DO_DUEL && net != DO_COUNTER && !(m->turn & 1)) {
        for (i = 0; i < sizeof order; ++i) {
            t = best_target(m, c, order[i]);
            if (t != MIS_NONE && (t >= MIS_FOES || m->foe[t].hp >= 10)) {
                CHECK(mission_hack(m, c, order[i], t));
                ++spook.hacked;
                return DO_WATCH;
            }
        }
    }
    if (net != DO_WATCH) {
        return net;
    }
#else
    /* One in the net, and a hack too if there is the RAM for both; they take
     * turns at being the one that goes without. */
    uint8_t net = haunt(m, c), save = 0;
#endif

    if (net == DO_DUEL) {
        return net;
    }
    if (net != DO_WATCH && m->turn & 1) {
        save = mission_cost(m, net);
    }
#endif
    for (i = 0; i < sizeof order; ++i) {
        for (k = 0; k < MIS_UPLOADS; ++k) {
            t = best_target(m, c, order[i]);
            if (t == MIS_NONE ||
                (t < MIS_FOES && m->foe[t].hp < 10)) {
                break;
            }
#ifdef MIS_GHOSTS
            if (mission_cost(m, order[i]) + save > m->ram) {
                break;
            }
#endif
            CHECK(mission_hack(m, c, order[i], t));
        }
    }
#ifdef MIS_GHOSTS
    if (net != DO_WATCH && mission_can(m, c, net)) {
        return net;
    }
#endif
    if (mission_can(m, c, DO_PAYLOAD) &&
        (m->foe[1].hp || m->turret_hp)) {
        return DO_PAYLOAD;
    }
    if (m->ram < 4 && mission_can(m, c, DO_BATTERY)) {
        return DO_BATTERY;
    }
    return DO_WATCH;
}

/* How well the bot fights a Sys-Op, as AUTORUN.SH's skill: between V2 and V3,
 * somebody who has got the hang of it. SURE_THING wins every round. */
#define SOMEBODY    5
#define SURE_THING  99
static uint8_t fists = SOMEBODY;
static struct {
    long bouts, won, rounds, ticks, hold;
} ring;

static void fight(Mission *m, Campaign *c)
{
    static DuelConfig d;
    int guard;

#ifdef MIS_GHOSTS
    if (mission_dared(m)) {
        uint8_t yes = manner == DUELLIST || (manner == MIXED && m->turn & 1);

        spook.dares += yes;
        spook.refused += !yes;
        mission_answer(m, yes);
        if (!yes) {
            return;
        }
    }
#endif
    if (fists == SURE_THING) {
        mission_round(m, c, 1, 1000);
        return;
    }
    mission_duel_config(m, c, &d);
    d.autorun = 1;
    d.wits = fists;
    duel_init(&d);
    duel_autorun(1);
    for (guard = 0; !du.over && guard < 9000; ++guard) {
        duel_update(0);
    }
    CHECK(du.over);
    mission_round(m, c, du.winner == DU_YOU, du.ticks);
    ++ring.rounds;
    ring.ticks += du.ticks;
    ring.hold += m->hold;
#ifdef MIS_GHOSTS
    ring.won += du.winner == DU_YOU;
#else
    if (!mission_duel_due(m) && !m->hold) {
        ++ring.bouts;
        ring.won += !m->aborted;
    }
#endif
}

/* Runs the job to its end. Returns 1 for a win. */
static const char *const place_name[PLACE_COUNT] = {
    "alley", "garage", "loading yard", "lobby", "hallway", "stairs",
    "office", "lab", "hotel suite", "server room", "roof", "vault"
};

/* What happened on each kind of ground, over every job the bot has played. */
static struct {
    long rooms, cleared, turns, downs;
} by_place[PLACE_COUNT];

/* Who runs the crew: they do, turn by turn; the same with an open turn and
 * everybody told to decide for themselves; or somebody giving plain orders,
 * the places and targets the menus offer first. */
enum { ALONE, ASKED, LED };
static uint8_t lead = ALONE;
static struct {
    long orders, throws, own;
} led;

static void order(Mission *m, Campaign *c, uint8_t seat, uint8_t what,
                  uint8_t where)
{
    uint8_t before = c->squad[seat].hp;

    CHECK(mission_order(m, c, seat, what, where));
    CHECK(m->events <= MIS_EVENTS);
    ++led.orders;
    if (what == ORD_FRAG || what == ORD_EMP) {
        ++led.throws;
        led.own += c->squad[seat].hp < before;
    }
}

static int badly(const Campaign *c, uint8_t seat)
{
    return c->squad[seat].hp * 3 <= campaign_max_hp(c->squad[seat].level);
}

/* Whether somebody else is in a state to finish it while this one hides. */
static int fitter(const Campaign *c, uint8_t seat)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (i != seat && c->squad[i].level && !badly(c, i)) {
            return 1;
        }
    }
    return 0;
}

static void lead_turn(Mission *m, Campaign *c, uint8_t act)
{
    uint8_t s, to;

    mission_open_turn(m, c, act);
    for (s = 0; s < CAM_SQUAD_MAX; ++s) {
#ifdef MIS_POD
        if (mission_room_quiet(m) && !mission_pod_open(m, c)) {
            break;
        }
#else
        if (mission_room_quiet(m)) {
            break;
        }
#endif
        if (!mission_can_order(m, c, s, ORD_DECIDE)) {
            continue;
        }
        if (lead == ASKED) {
            order(m, c, s, ORD_DECIDE, 0);
            continue;
        }
        to = mission_best_move(m, c, s);
        if (to != m->at[s]) {
            order(m, c, s, ORD_MOVE, to);
        }
        to = mission_can_order(m, c, s, ORD_FRAG)
            ? mission_best_throw(m, c, s, ORD_FRAG) : MIS_NONE;
        if (to != MIS_NONE && mission_caught(m, c, ORD_FRAG, to) >>
                              (MIS_BODY_FOE + 1)) {
            order(m, c, s, ORD_FRAG, to);
            continue;
        }
        to = mission_can_order(m, c, s, ORD_EMP)
            ? mission_best_throw(m, c, s, ORD_EMP) : MIS_NONE;
        if (to != MIS_NONE) {
            order(m, c, s, ORD_EMP, to);
        } else if (!fitter(c, s) && mission_best_shot(m, c, s) == MIS_NONE) {
            order(m, c, s, ORD_DECIDE, 0);   /* not down there for good */
        } else if ((badly(c, s) && fitter(c, s)) ||
                   mission_best_shot(m, c, s) == MIS_NONE) {
            order(m, c, s, ORD_KEEP_DOWN, 0);
        } else {
            order(m, c, s, ORD_SHOOT, mission_best_shot(m, c, s));
        }
    }
    mission_close_turn(m, c);
}

static int run(Mission *m, Campaign *c, int scout)
{
    BitJumperConfig cfg;
    BitJumperResult r;
    int guard = 0, seen = -1, i;
#ifdef MIS_GHOSTS
    uint8_t haunted = 0;
#endif

    mission_start(m, c);
    if (scout) {
        mission_hack_config(m, c, &cfg, BJ_CTX_PRE_SCOUT);
        r = play(&cfg);
        mission_scout(m, c, &r);
        if (r.reach == 100) {
            m->payload = PAY_BLACKOUT;
        }
    } else {
        mission_scout(m, c, 0);
    }
    while (m->phase == MIS_COMBAT || m->phase == MIS_CLEARED) {
        uint8_t act, place;

        if (++guard > 400) {
            CHECK(!"the job never ended");
            return 0;
        }
        if (m->phase == MIS_CLEARED) {
            if (mission_can_crack(m)) {
                mission_crack(m, c);
            }
            mission_next_room(m, c);
            continue;
        }
        place = mission_place_at(m, m->room);
        if (seen != m->room) {
            seen = m->room;
            ++by_place[place].rooms;
        }
        if (mission_duel_due(m)) {
            fight(m, c);
            by_place[place].cleared += m->phase == MIS_WON;
            continue;
        }
        act = choose(m, c);
        CHECK(mission_can(m, c, act));
#ifdef MIS_GHOSTS
        if (act == DO_DUEL) {
            CHECK(mission_dare(m, c) && mission_duel_due(m));
            continue;
        }
        haunted = m->sysop;
        spook.turns += haunted != 0;
#ifdef MIS_POD
        if (unarmed) {
            m->gear_wait = 99;
        }
#endif
#endif
        if (lead) {
            lead_turn(m, c, act);
        } else {
            mission_turn(m, c, act);
        }
        CHECK(m->events <= MIS_EVENTS);
        CHECK(m->ram <= m->ram_max && c->trace <= 100);
        ++by_place[place].turns;
#ifdef MIS_GHOSTS
        for (i = 0; haunted && i < m->events; ++i) {
            spook.undone += m->event[i].type == EV_UNDO;
            spook.tampered += m->event[i].type == EV_TAMPER;
            spook.struck += m->event[i].type == EV_GHOST &&
                            m->event[i].a == GHOST_OP;
#ifdef MIS_POD
            spook.pod += m->event[i].type == EV_POD ? m->event[i].v : 0;
            spook.broken += i && m->event[i].type == EV_ROOTED &&
                            m->event[i - 1].type == EV_POD;
            spook.back += m->event[i].type == EV_BACK_IN;
            spook.gear += m->event[i].type == EV_GAS ||
                          m->event[i].type == EV_WARD ||
                          m->event[i].type == EV_LIGHTS ||
                          m->event[i].type == EV_LAUNCH;
            spook.choked += m->event[i].type == EV_CHOKE;
            spook.blocked += m->event[i].type == EV_BLOCK ? m->event[i].v : 0;
            spook.choke += m->event[i].type == EV_CHOKE ? m->event[i].v : 0;
            spook.drones += m->event[i].type == EV_FOE_HIT &&
                            m->event[i].a >= MIS_GUARDS ? m->event[i].v : 0;
            spook.downs += m->event[i].type == EV_SEAT_DOWN;
#endif
        }
#endif
        for (i = 0; i < m->events; ++i) {
            by_place[place].downs += m->event[i].type == EV_SEAT_DOWN;
        }
        by_place[place].cleared += m->phase == MIS_CLEARED ||
                                   m->phase == MIS_WON;
    }
#ifdef MIS_GHOSTS
    if (m->signal[GHOST_OP] < m->signal_max[GHOST_OP] || haunted) {
        ++spook.rooms;
        spook.won += !m->sysop;
        spook.lost += mission_locked_out(m);
        spook.held += mission_locked_out(m) && m->phase == MIS_WON;
    }
#endif
    if (mission_can_crack(m)) {          /* a safe in the last room */
        mission_crack(m, c);
    }
    return m->phase == MIS_WON;
}

/* --- checks --------------------------------------------------------------- */

/* A round of the fight, as if it had just been fought. */
static void bout(Mission *m, Campaign *c, uint8_t won, uint16_t ticks)
{
#ifdef MIS_GHOSTS
    m->dare = DARE_ON;
#endif
    mission_round(m, c, won, ticks);
}

static void test_maps(void)
{
    static const uint8_t rule[STORY_PARTS] = {
        RULE_TIMED_SWEEP, RULE_UPLINK, RULE_NONE,
        RULE_NONE, RULE_VIP, RULE_SURGE,
        RULE_UPLINK, RULE_NONE, RULE_AIRGAP,
        RULE_BOSS
    };
    uint8_t arc, part, room, i;
    int parts = 0;

    for (arc = 1; arc <= CAM_ARCS; ++arc) {
        for (part = 0; part < STORY_ARCS[arc - 1].parts; ++part, ++parts) {
            const StoryMap *s = story_map(arc, part);
            const StoryMission *job = story_mission(arc, part);

            CHECK(s == &STORY_MAPS[parts]);
            CHECK(job == &STORY_MISSIONS[parts]);
            CHECK(s->rooms >= 2 && s->rooms <= STORY_ROOMS);
            for (room = 0; room < s->rooms; ++room) {
                const StoryRoom *r = &s->room[room];

                CHECK(r->name[0] && strlen(r->name) <= 18);
                CHECK(r->foe[0] != MIS_NONE);
                for (i = 0; i < MIS_GUARDS && r->foe[i] != MIS_NONE; ++i) {
                    const ArchetypeDef *d = &CORP_ENEMY_TABLE[r->foe[i]];

                    /* Two out of turn: the Director's Oni War-Mech holds the
                     * Omni-Bank spire, and Thorne keeps a Juggernaut a level
                     * before contracts meet one. */
                    if (r->foe[i] != 6) {
                        CHECK(r->foe[i] / 7 == job->corp);
                        CHECK(d->min_sec <= job->sec || r->foe[i] == 20);
                    }
                }
            }
            CHECK(s->rule == rule[parts]);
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
        CHECK(n == m.def.rooms[0].enemy_count + 1 || n == MIS_GUARDS);
    }
}

/* A crew that cannot die against defenders that cannot, for timing. */
static void hold(Mission *m, Campaign *c)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        c->squad[i].hp = 250;
    }
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            m->foe[i].hp = 250;
        }
    }
}

static int events_of(const Mission *m, uint8_t type, uint8_t a);

static int told(const Mission *m, uint8_t type)
{
    uint8_t i;
    int n = 0;

    for (i = 0; i < m->events; ++i) {
        n += m->event[i].type == type;
    }
    return n;
}

static uint8_t foe_of(const Mission *m, uint8_t tech)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp && m->foe[i].is_tech == tech) {
            return i;
        }
    }
    return MIS_NONE;
}

static void test_actions(void)
{
    static Campaign c;
    static Mission m;
    uint8_t ram, t;

    rookies(&c, 2, 3);
    take(&c, CORP_KUROGANE, 2, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(!mission_can(&m, &c, DO_SERVO));           /* not owned */
    CHECK(!mission_can(&m, &c, DO_BATTERY));         /* none carried */

    /* A quick-hack holds its RAM and lands a turn later. */
    crew(&c, 3, 3, 1, 7);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    hold(&m, &c);
    t = foe_of(&m, 1);
    CHECK(t != MIS_NONE);
    CHECK(!mission_can_hack(&m, &c, DO_OPTIC, t));   /* not a machine job */
    ram = m.ram;
    CHECK(mission_hack(&m, &c, DO_SERVO, t));
    CHECK(m.ram == ram - 6 && m.up[2].action == DO_SERVO);
    CHECK(!mission_hack(&m, &c, DO_SERVO, t));       /* one at a time */
    mission_turn(&m, &c, DO_SERVO);               /* not an order */
    CHECK(m.turn == 0);
    mission_turn(&m, &c, DO_WATCH);
    CHECK(!m.up[2].action && told(&m, EV_HACK_OK) + told(&m, EV_HACK_FAIL) == 1);
    CHECK(!told(&m, EV_HACK_OK) || m.foe[t].frozen == 2);

    /* Its chances are what the screen says. */
    {
        int i, ok = 0, odds = mission_hack_odds(&m, &c);
        static Mission n;
        static Campaign d;

        for (i = 0; i < 2000; ++i) {
            n = m;
            d = c;
            n.rng = (uint16_t)(i * 977u);
            n.foe[t].frozen = 0;
            n.ram = n.ram_max;
            CHECK(mission_hack(&n, &d, DO_SERVO, t));
            mission_turn(&n, &d, DO_WATCH);
            ok += told(&n, EV_HACK_OK);
        }
        CHECK(ok / 20 >= odds - 5 && ok / 20 <= odds + 5);
    }

    /* A target that drops first gives the RAM back. */
    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.foe[t].hp = 1;
    for (ram = 0; ram < MIS_FOES; ++ram) {           /* only that one left */
        if (ram != t) {
            m.foe[ram].hp = 0;
        }
    }
    m.turret_hp = 0;
    ram = m.ram;
    CHECK(mission_hack(&m, &c, DO_SERVO, t));
    m.up[2].left = 3;
    {
        int turns;

        for (turns = 0; turns < 6 && m.phase == MIS_COMBAT; ++turns) {
            mission_turn(&m, &c, DO_WATCH);
        }
    }
    CHECK(m.phase != MIS_COMBAT && m.ram == ram);

    /* A turned turret fires on its owners, then burns out. */
    crew(&c, 3, 3, 0, 7);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.turret_hp = m.turret_max = 30;
    m.turret_ours = 3;
    m.turret_dmg = 8;
    hold(&m, &c);
    mission_turn(&m, &c, DO_WATCH);
    CHECK(told(&m, EV_TURNCOAT) == 1 && !told(&m, EV_TURRET_HIT));
    hold(&m, &c);
    mission_turn(&m, &c, DO_WATCH);
    hold(&m, &c);
    mission_turn(&m, &c, DO_WATCH);
    CHECK(told(&m, EV_TURRET_DOWN) == 1 && !m.turret_hp);

    /* The scout's bonus rides on every quick-hack, and RAM trickles back. */
    crew(&c, 1, 1, 0, 8);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    ram = mission_hack_odds(&m, &c);
    m.scout_bonus = 4;
    CHECK(mission_hack_odds(&m, &c) == ram + 20);
    m.ram = 3;
    hold(&m, &c);
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.ram == 4);

    crew(&c, 3, 3, 1, 8);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(!mission_can(&m, &c, DO_SPIKE));           /* none carried */
    c.items[ITEM_BREACH_SPIKE] = 1;
    mission_turn(&m, &c, DO_SPIKE);
    CHECK(c.items[ITEM_BREACH_SPIKE] == 0);
    CHECK(mission_cost(&m, DO_IFF) == 6);

    mission_turn(&m, &c, DO_ABORT);
    CHECK(m.phase == MIS_LOST && m.aborted);

    /* Between rooms the wounded get a quarter back; the downed stay down.
     * The netrunner can still call it off there. */
    crew(&c, 3, 3, 0, 8);
    take(&c, CORP_KUROGANE, 6, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    c.squad[0].hp = 3;
    c.squad[1].hp = 0;
    c.squad[2].hp = campaign_max_hp(3);
    m.phase = MIS_CLEARED;
    CHECK(mission_can(&m, &c, DO_ABORT));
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
    int turns;

    memset(&ok, 0, sizeof ok);
    ok.completed = 1;
    ok.ram_discount_pct = 50;
    ok.outcome_tier = BJ_OUT_SUCCESS;

    /* Dead Man's Tape: the sweepers arrive on the thirteenth turn. */
    crew(&c, 2, 2, 0, 1);
    take_story(&c, 1, 0);
    mission_start(&m, &c);
    CHECK(m.rule == RULE_TIMED_SWEEP && m.def.room_count == 2);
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
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(m.swept && c.trace == MIS_SWEEP_TRACE);

    /* Iron Manifest: the Sys-Op is on the line the moment they are in. */
    crew(&c, 3, 3, 0, 2);
    take_story(&c, 1, 1);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    CHECK(!m.sysop && !mission_duel_due(&m));
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.sysop == 1 + DS_BULWARK);
#ifndef MIS_GHOSTS
    CHECK(mission_duel_due(&m));
    CHECK(!mission_can(&m, &c, DO_WATCH) && mission_can(&m, &c, DO_ABORT));
    turns = m.total_turns;
    mission_turn(&m, &c, DO_WATCH);                /* nothing until then */
    CHECK(m.total_turns == turns);
    {
        static Mission kept;
        static Campaign then;
        DuelConfig d;

        mission_duel_config(&m, &c, &d);
        CHECK(d.style == DS_BULWARK && d.sec == 3 && d.hp[0] > 100);

        /* A round each. The crew holds on longer after a long one. */
        kept = m;
        then = c;
        mission_round(&m, &c, 1, 600);
        CHECK(m.hold == 1 && m.rounds_won == 1 && m.phase == MIS_COMBAT);
        CHECK(!mission_duel_due(&m) && mission_can(&m, &c, DO_WATCH));
        mission_round(&m, &c, 1, 600);             /* not while they hold */
        CHECK(m.rounds_won == 1);
        mission_turn(&m, &c, DO_WATCH);
        CHECK(mission_duel_due(&m));
        mission_round(&m, &c, 0, 1900);
        CHECK(m.hold == 3 && m.rounds_lost == 1);
        for (turns = 0; m.hold; ++turns) {
            for (i = 0; i < 4; ++i) {
                c.squad[i].hp = 200;
            }
            for (i = 0; i < MIS_FOES; ++i) {
                m.foe[i].hp = m.foe[i].hp ? 200 : 0;
            }
            mission_turn(&m, &c, DO_WATCH);
            for (i = 0; i < m.events; ++i) {       /* and no more turn up */
                CHECK(m.event[i].type != EV_WAVE);
            }
        }
        CHECK(turns == 3 && m.phase == MIS_COMBAT);
        mission_round(&m, &c, 1, 900);
        CHECK(m.phase == MIS_COMBAT && !m.sysop);  /* the system is theirs, */
        CHECK(mission_can(&m, &c, DO_WATCH) && !mission_duel_due(&m));
        {
            static Mission fork;
            static Campaign with;

            fork = m;                              /* the room is not: */
            with = c;
            for (i = 0; i < 4; ++i) {
                with.squad[i].hp = 0;
            }
            mission_turn(&fork, &with, DO_WATCH);
            CHECK(fork.phase == MIS_LOST && !fork.aborted);
            CHECK(!mission_locked_out(&fork));
        }
        memset(m.foe, 0, sizeof m.foe);
        m.turret_hp = 0;
        mission_turn(&m, &c, DO_WATCH);
        CHECK(m.phase == MIS_WON);
        /* With nobody left in there, the last round ends it. */
        m = kept;
        c = then;
        memset(m.foe, 0, sizeof m.foe);
        m.turret_hp = 0;
        mission_round(&m, &c, 1, 100);
        mission_turn(&m, &c, DO_WATCH);
        mission_round(&m, &c, 1, 100);
        CHECK(m.phase == MIS_WON);

        /* Two lost, and that is that: out, with what they found. */
        m = kept;
        c = then;
        c.trace = 0;
        mission_round(&m, &c, 0, 100);
        memset(m.foe, 0, sizeof m.foe);            /* nobody to hold off */
        m.turret_hp = 0;
        mission_turn(&m, &c, DO_WATCH);
        CHECK(mission_duel_due(&m) && m.phase == MIS_COMBAT);
        mission_round(&m, &c, 0, 100);
        CHECK(m.phase == MIS_LOST && m.aborted && c.trace > 0);
        CHECK(mission_locked_out(&m));
        CHECK(!mission_duel_due(&m));
    }
#endif

    /* Vat Grown Ghosts: the captive walks out of the last room, or not. */
    crew(&c, 3, 3, 0, 3);
    take_story(&c, 2, 1);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(!m.vip_max);
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.vip_max == MIS_VIP_HP && m.vip_hp == MIS_VIP_HP);

    /* Thorne's lab: the vats heal whoever is in the last room until the
     * feed is cut. Two copies of one fight tell what the feed does. */
    crew(&c, 4, 4, 0, 6);
    take_story(&c, 2, 2);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    CHECK(m.rule == RULE_SURGE && !m.surge && !m.sysop);
    m.room = 0;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(m.surge && m.sysop == 1 + DS_HIVE);
    bout(&m, &c, 1, 100);
    for (i = 0; i < MIS_FOES; ++i) {
        if (m.foe[i].hp) {
            m.foe[i].hp = 200;
            m.foe[i].max_hp = 250;
        }
    }
    {
        static Mission dry;
        static Campaign other;
        int fed = 0, heard = 0;

        dry = m;
        other = c;
        dry.surge = 0;
        mission_turn(&m, &c, DO_WATCH);
        mission_turn(&dry, &other, DO_WATCH);
        for (i = 0; i < MIS_FOES; ++i) {
            if (dry.foe[i].hp) {
                CHECK(m.foe[i].hp == dry.foe[i].hp + MIS_SURGE_HEAL);
                ++fed;
            }
        }
        for (i = 0; i < m.events; ++i) {
            heard += m.event[i].type == EV_SURGE;
        }
        CHECK(fed && heard == 1);
    }
    /* Beating the Sys-Op cuts it, and there is still the room to clear. */
    bout(&m, &c, 1, 100);
    CHECK(!m.surge && !m.sysop && m.phase == MIS_COMBAT);
    CHECK(mission_can(&m, &c, DO_WATCH) && !mission_duel_due(&m));
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.phase == MIS_WON);

    /* Ledger Zero: nothing outside can see the cold vault. */
    crew(&c, 4, 4, 0, 4);
    take_story(&c, 3, 2);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    CHECK(m.mapped == 3);
    m.room = 2;
    CHECK(mission_cost(&m, DO_SERVO) == 6);

    /* The finale: the mech falls, then the Architect is on the line. */
    crew(&c, 5, 5, 0, 5);
    take_story(&c, 4, 0);
    mission_start(&m, &c);
    mission_scout(&m, &c, &ok);
    m.room = 1;
    m.phase = MIS_CLEARED;
    mission_next_room(&m, &c);
    CHECK(!m.sysop && m.foe[0].max_hp > CORP_ENEMY_TABLE[6].hp);
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.boss_phase && m.sysop && m.phase == MIS_COMBAT);
    {
        DuelConfig d;

        mission_duel_config(&m, &c, &d);
        CHECK(d.sec == 10 && d.style == DS_ARCHITECT);
    }
    bout(&m, &c, 1, 100);
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.sysop);
    bout(&m, &c, 1, 100);
    memset(m.foe, 0, sizeof m.foe);                /* and the last of them */
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.phase == MIS_WON);
}

#ifdef MIS_GHOSTS
#define GHOST_START  FIELD_CELL(1, 2)

/* Iron Manifest's last room, with both ghosts in it and nobody in danger. */
static void haunted(Mission *m, Campaign *c)
{
    int i;

    crew(c, 3, 3, 0, 2);
    take_story(c, 1, 1);
    mission_start(m, c);
    mission_scout(m, c, 0);
    m->room = 1;
    m->phase = MIS_CLEARED;
    mission_next_room(m, c);
    for (i = 0; i < 4; ++i) {
        c->squad[i].hp = 250;
        /* nor anybody whose gun would get into the pod */
        while (campaign_specialty(c->squad[i].name) == SPEC_BREACHER) {
            ++c->squad[i].name[0];
        }
    }
    m->ram = m->ram_max = 90;
    m->op_wait = 200;
}

/* The two ghosts: where they can go, what they can do, and how it ends. */
static void test_ghosts(void)
{
    static Campaign c, c2;
    static Mission m, k, k2;
    int i, t, seen_undo = 0, seen_dare = 0;
    uint8_t was, dmg;

    haunted(&m, &c);
    CHECK(m.sysop && !mission_duel_due(&m) && mission_can(&m, &c, DO_WATCH));
    CHECK(m.haunt[GHOST_OP] == MIS_CONSOLE_CELL && m.drift == MIS_DRIFT);
    CHECK(m.signal[GHOST_YOU] == m.signal_max[GHOST_YOU]);
    was = m.signal_max[GHOST_YOU];
    k = m;

    /* It drifts so far, over anything, and no further. */
    m.haunt[GHOST_YOU] = FIELD_CELL(0, 0);
    CHECK(!mission_haunt(&m, FIELD_CELL(MIS_DRIFT + 1, 0)));
    CHECK(!mission_haunt(&m, FIELD_CELL(0, 0)) && !mission_haunt(&m, 60));
    CHECK(mission_haunt(&m, FIELD_CELL(3, 1)) && m.drift == MIS_DRIFT - 3);
    CHECK(!mission_haunt(&m, FIELD_CELL(5, 1)));
    CHECK(mission_haunt(&m, FIELD_CELL(4, 0)) && !m.drift);

    /* A slow hack is a turn sooner beside it. One a turn, and one attack. */
    m = k;
    for (i = 0; i < MIS_FOES && !m.foe[i].hp; ++i) {
    }
    CHECK(i < MIS_FOES);
    m.foe[i].is_tech = 0;
    m.haunt[GHOST_YOU] = m.at[MIS_BODY_FOE + i];
    m.turret_hp = 20;
    m.haunt[GHOST_YOU] = FIELD_CELL(6, 0);
    CHECK(mission_near(&m, MIS_TGT_TURRET) &&
          mission_hack_time(&m, DO_IFF, MIS_TGT_TURRET) == 1);
    m.haunt[GHOST_YOU] = FIELD_CELL(5, 0);
    CHECK(!mission_near(&m, MIS_TGT_TURRET) &&
          mission_hack_time(&m, DO_IFF, MIS_TGT_TURRET) == 2);
    m.haunt[GHOST_YOU] = GHOST_START;
    c.deck.roms = 0xFF;
    CHECK(mission_hack(&m, &c, DO_OPTIC, (uint8_t)i) && m.spent == DID_WORLD);
    CHECK(!mission_can_hack(&m, &c, DO_SERVO, MIS_TGT_TURRET));
    m.haunt[GHOST_YOU] = m.haunt[GHOST_OP];
#ifdef MIS_POD                           /* that was it, for this turn */
    CHECK(!mission_can(&m, &c, DO_JOLT) && !mission_can(&m, &c, DO_DUEL) &&
          !mission_can(&m, &c, DO_MELT));
    m.spent = 0;
    CHECK(mission_strike(&m, &c, DO_JOLT));
    CHECK(!mission_can_hack(&m, &c, DO_SERVO, MIS_TGT_TURRET));
    m.spent |= DID_WORLD;
#else
    CHECK(mission_can(&m, &c, DO_JOLT) && mission_strike(&m, &c, DO_JOLT));
#endif
    CHECK(m.spent == (DID_WORLD | DID_NET) && !mission_can(&m, &c, DO_JOLT) &&
          !mission_can(&m, &c, DO_DUEL) && !mission_strike(&m, &c, DO_JOLT));
    m.sysop = 0;                         /* with no Sys-Op, hack away */
    CHECK(mission_can_hack(&m, &c, DO_SERVO, MIS_TGT_TURRET));

    /* A jolt from as far off as it reaches, half of it at their console. */
    m = k;
    m.haunt[GHOST_OP] = FIELD_CELL(5, 4);
    m.haunt[GHOST_YOU] = FIELD_CELL(1, 4);
    dmg = mission_strike_dmg(&m, &c, DO_JOLT);
    CHECK(dmg == MIS_JOLT + campaign_deck_cpu(&c));
    m.haunt[GHOST_OP] = MIS_CONSOLE_CELL;
    CHECK(mission_strike_dmg(&m, &c, DO_JOLT) == (dmg + 1) / 2);
    m.haunt[GHOST_OP] = FIELD_CELL(11, 4);
    m.haunt[GHOST_YOU] = FIELD_CELL(3, 4);
    CHECK(!mission_can(&m, &c, DO_JOLT));             /* eight away */
    m.haunt[GHOST_YOU] = FIELD_CELL(4, 4);
    CHECK(mission_can(&m, &c, DO_JOLT) && !mission_can(&m, &c, DO_SHOVE));
    i = m.signal[GHOST_OP];
    m.held[GHOST_OP] = 1;                /* so that they stay out of it */
    t = m.signal[GHOST_YOU];
    mission_turn(&m, &c, DO_JOLT);
    CHECK(m.signal[GHOST_OP] == i - dmg && m.signal[GHOST_YOU] == t);
    CHECK(events_of(&m, EV_GHOST, GHOST_YOU) == 1);
    CHECK(m.drift == MIS_DRIFT && !m.spent && !m.held[GHOST_OP]);
    CHECK(m.haunt[GHOST_YOU] == FIELD_CELL(8, 4));

    /* A snare costs them a turn. A shove throws them. */
    m.haunt[GHOST_OP] = FIELD_CELL(7, 4);
    m.haunt[GHOST_YOU] = FIELD_CELL(6, 4);
    mission_turn(&m, &c, DO_SNARE);
    CHECK(m.haunt[GHOST_OP] == FIELD_CELL(7, 4) &&
          !events_of(&m, EV_GHOST, GHOST_OP) && !m.held[GHOST_OP]);
    m.held[GHOST_OP] = 1;
    mission_turn(&m, &c, DO_SHOVE);
    CHECK(m.haunt[GHOST_OP] == FIELD_CELL(7 + MIS_SHOVE_FAR, 4));

    /* And a snared one takes the next jolt twice as hard, for that turn. */
    m.haunt[GHOST_OP] = FIELD_CELL(6, 4);
    m.haunt[GHOST_YOU] = FIELD_CELL(5, 4);
    m.signal[GHOST_OP] = 200;
    m.ram = 90;
    CHECK(mission_strike_dmg(&m, &c, DO_JOLT) == dmg);
    mission_turn(&m, &c, DO_SNARE);
    CHECK(mission_strike_dmg(&m, &c, DO_JOLT) == 2 * dmg);
    k2 = m;
    mission_turn(&m, &c, DO_JOLT);
    CHECK(m.signal[GHOST_OP] == 200 - 2 * dmg && !m.open_to[GHOST_OP]);
    m = k2;
    mission_turn(&m, &c, DO_WATCH);                /* they are free again */
    CHECK(!m.open_to[GHOST_OP]);

    /* They always take you up on a duel. Two lost and they are out, and the
     * crew still has the room to clear. */
    m = k;
    m.haunt[GHOST_YOU] = FIELD_CELL(6, 2);
    m.ram = 3;
    CHECK(mission_dare(&m, &c) && mission_duel_due(&m) && !mission_dared(&m));
    CHECK(!mission_can(&m, &c, DO_WATCH) && !mission_haunt(&m, 0));
    CHECK(mission_can(&m, &c, DO_ABORT));
    mission_round(&m, &c, 1, 900);
    CHECK(!mission_duel_due(&m) && m.sysop && m.rounds_won == 1);
    CHECK(m.signal[GHOST_OP] <= m.signal_max[GHOST_OP] / 2 && m.spent);
    mission_round(&m, &c, 1, 900);                 /* nobody asked for one */
    CHECK(m.rounds_won == 1);
    bout(&m, &c, 1, 900);
    CHECK(!m.sysop && m.phase == MIS_COMBAT && mission_can(&m, &c, DO_WATCH));
    CHECK(m.ram == 3 + MIS_ROOT_MU);               /* some of theirs */
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.phase == MIS_WON);

    /* With the room clear, theirs is the last thing in the way. */
    m = k;
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.phase == MIS_COMBAT && m.sysop);
    m.signal[GHOST_OP] = 1;
    m.held[GHOST_OP] = 1;
    m.held[GHOST_YOU] = 0;
    m.haunt[GHOST_YOU] = m.haunt[GHOST_OP];
    mission_turn(&m, &c, DO_JOLT);
    CHECK(m.phase == MIS_WON && !m.sysop && told(&m, EV_ROOTED));

    /* While they have the system they let guards in, when there are none: two,
     * and not in consecutive turns. */
    m = k;
    m.turret_hp = 0;
    for (i = t = 0; i < 12; ++i) {
        int s, waves;

        for (s = 0; s < MIS_FOES; ++s) {
            m.foe[s].hp = 0;
        }
        m.signal[GHOST_YOU] = 200;
        m.op_wait = 200;
        mission_turn(&m, &c, DO_WATCH);
        waves = told(&m, EV_WAVE);
        CHECK(waves <= 1 && (!waves || m.op_tired));
        t += waves;
    }
    CHECK(t == 2 && m.sysop && m.phase == MIS_COMBAT);

    /* Two duels lost: locked out, and the crew fights on without you. */
    m = k;
    c.trace = 0;
    m.ram = m.ram_max = 60;
    bout(&m, &c, 0, 100);
    CHECK(m.phase == MIS_COMBAT && !mission_locked_out(&m));
    CHECK(m.signal[GHOST_YOU] == was - (was + 1) / 2);
    bout(&m, &c, 0, 100);
    CHECK(m.phase == MIS_COMBAT && !m.aborted && mission_locked_out(&m));
    CHECK(c.trace > 0 && told(&m, EV_LOCKED_OUT) && !mission_duel_due(&m));
    for (i = DO_WATCH + 1; i < DO_COUNT; ++i) {
        CHECK(i == DO_ABORT || i == DO_JAMMER || !mission_can(&m, &c, (uint8_t)i));
    }
    CHECK(!mission_haunt(&m, FIELD_CELL(3, 3)));
    /* Theirs has the place to itself, every turn. */
    for (i = 0; i < 3; ++i) {
        int s;

        for (s = 0; s < CAM_SQUAD_MAX; ++s) {
            c.squad[s].hp = c.squad[s].level ? 200 : 0;
        }
        for (s = 0; s < MIS_FOES; ++s) {
            m.foe[s].hp = m.foe[s].max_hp ? 250 : 0;
        }
        mission_turn(&m, &c, DO_WATCH);
        CHECK(told(&m, EV_DAZZLE) ? m.fogged != 0
#ifdef MIS_POD
              : told(&m, EV_WARD) ? m.ward != 0  /* or what they have there */
#endif
                                  : told(&m, EV_TAMPER) || told(&m, EV_UNDO));
        CHECK(!told(&m, EV_DARE) && !told(&m, EV_GHOST));
    }
    /* And the room can still be won, for half, and nothing from the vault. */
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.phase == MIS_WON && !m.siphon);
    {
        static Campaign half, whole;
        static Tally a, b;

        half = whole = c;
        mission_settle(&m, &half, &a);
        m.signal[GHOST_YOU] = 1;
        mission_settle(&m, &whole, &b);
        CHECK(a.won && a.wiped && b.won && !b.wiped);
        CHECK(b.pay && a.pay == b.pay * MIS_WIPED_PCT / 100);
        CHECK(half.nuyen < whole.nuyen);
    }
    /* With nobody left to fight, losing it brings somebody. */
    m = k;
    m.signal[GHOST_YOU] = 1;
    memset(m.foe, 0, sizeof m.foe);
    m.turret_hp = 0;
    for (i = 0; i < MIS_FOES; ++i) {
        m.foe[i].archetype = k.foe[i].archetype;
        m.foe[i].max_hp = k.foe[i].max_hp;
    }
    bout(&m, &c, 0, 100);
    CHECK(m.phase == MIS_COMBAT && mission_locked_out(&m));
    CHECK(told(&m, EV_WAVE) == MIS_ALARM);
    /* The last one on their feet is not blind for good. */
    for (i = 1; i < CAM_SQUAD_MAX; ++i) {
        c.squad[i].hp = 0;
    }
    for (i = t = 0; i < 6; ++i) {
        c.squad[0].hp = 200;
        m.foe[0].hp = 250;
        memset(m.ground, 0, sizeof m.ground);
        mission_turn(&m, &c, DO_WATCH);
        t += told(&m, EV_DAZZLE);
    }
    CHECK(t == 3);

    /* Asked for one: no turn until there is an answer. A no costs a little
     * and never the last of it; then they leave you be for a while. */
    m = k;
    m.dare = DARE_ASKED;
    CHECK(mission_dared(&m) && mission_duel_due(&m));
    CHECK(!mission_can(&m, &c, DO_WATCH));
    CHECK(mission_refusal(&m) == (was * MIS_REFUSE_PCT + 99) / 100);
    mission_answer(&m, 0);
    CHECK(!mission_duel_due(&m) && m.signal[GHOST_YOU] < was);
    CHECK(m.op_wait == MIS_DARE_WAIT && told(&m, EV_REFUSE));
    m.dare = DARE_ASKED;
    m.signal[GHOST_YOU] = 1;
    CHECK(!mission_refusal(&m));
    mission_answer(&m, 0);
    CHECK(m.signal[GHOST_YOU] == 1 && m.phase == MIS_COMBAT);
    m.dare = DARE_ASKED;
    mission_answer(&m, 1);
    CHECK(mission_duel_due(&m) && !mission_dared(&m));

    /* What they get up to: they undo a hack, and set off what is beside the
     * crew. And they do ask, but never twice running. */
    c2 = c;
    for (t = 0; t < 60; ++t) {
        m = k;
        c = c2;
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 250;
        }
        m.rng = (uint16_t)(t * 977 + 1);
        m.op_wait = 0;
        for (i = 0; i < MIS_FOES; ++i) {
            if (m.foe[i].hp) {
                m.foe[i].hp = m.foe[i].max_hp = 250;
                m.foe[i].frozen = 4;
            }
        }
        m.haunt[GHOST_YOU] = FIELD_CELL(5, 2);
        mission_turn(&m, &c, DO_WATCH);
        seen_undo += told(&m, EV_UNDO);
        if (mission_dared(&m)) {
            ++seen_dare;
            mission_answer(&m, 0);
            mission_turn(&m, &c, DO_WATCH);
            CHECK(!mission_dared(&m));
        }
    }
    CHECK(seen_undo && seen_dare && seen_dare < 40);
    m = k;
    memset(m.ground, 0, sizeof m.ground);
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(i & 1, i / 2);
    }
    for (t = 0; t < 8 && !told(&m, EV_TAMPER); ++t) {
        m.op_tired = 0;
        m.ground[FIELD_CELL(2, 1)] = CELL_RIGGED(RIG_FUEL, 3);
        for (i = 0; i < MIS_FOES; ++i) {           /* nobody else does it */
            if (m.foe[i].max_hp) {
                m.foe[i].hp = 250;
                m.foe[i].frozen = 1;
            }
        }
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 250;
            m.at[i] = FIELD_CELL(i & 1, i / 2);
        }
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(told(&m, EV_TAMPER) && told(&m, EV_RIG) && told(&m, EV_BLAST));
}
#endif

#ifdef MIS_POD
/* The Sys-Op in the pod: what it soaks, who gets through, melting it, and
 * what breaking it does for a ghost that is locked out. */
static void test_pod(void)
{
    static Campaign c;
    static Mission m, k;
    uint8_t i, soak, dmg, pct, was;
    int n, hits;

    haunted(&m, &c);
    memset(m.ground, 0, sizeof m.ground);
    memset(m.foe, 0, sizeof m.foe);
    memset(m.cyber, 0, sizeof m.cyber);
    m.turret_hp = 0;
    m.kit = 0;
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(4, i);
    }
    m.signal[GHOST_OP] = m.signal_max[GHOST_OP] = 200;
    m.held[GHOST_OP] = 200;
    k = m;
    soak = mission_pod_soak(&m);
    CHECK(soak >= MIS_EMP_DMG && soak >= MIS_THROW_DMG);

    /* No gun, frag or EMP does anything to it as it is. */
    for (i = 0; i < 4; ++i) {
        c.squad[i].weapon = PG_GEAR(GEAR_WEAPON, 5, BJ_COND_MINT);
        strcpy(c.squad[i].name, "PODTEST");
    }
    for (i = 0; i < 4; ++i) {
        uint8_t breacher = campaign_specialty(c.squad[i].name) == SPEC_BREACHER;

        CHECK((mission_pod_shot(&m, &c, i) != 0) == breacher);
    }
    CHECK(!mission_pod_throw(&m, ORD_EMP) && !mission_pod_throw(&m, ORD_FRAG));
    CHECK(!(mission_caught(&m, &c, ORD_EMP, MIS_CONSOLE_CELL) & MIS_POD_BIT));

    /* A breacher gets through, with AP rounds by more. */
    for (n = 0; n < 2000; ++n) {
        sprintf(c.squad[0].name, "B%d", n);
        if (campaign_specialty(c.squad[0].name) == SPEC_BREACHER) {
            break;
        }
    }
    CHECK(n < 2000);
    dmg = mission_pod_shot(&m, &c, 0);
    CHECK(dmg && mission_in_sight(&m, &c, 0, MIS_TGT_POD));
    CHECK(mission_pod_open(&m, &c));
    m.kit = 1u << SPEC_BREACHER;
    CHECK(mission_pod_shot(&m, &c, 0) > dmg);
    m.kit = 0;

    /* Melting it is the ghost's turn, and two of them is all it takes. */
    m.ram = 90;
    m.haunt[GHOST_YOU] = FIELD_CELL(4, 2);
    CHECK(mission_strike(&m, &c, DO_MELT) && m.melted == 1);
    CHECK(mission_pod_soak(&m) < soak && told(&m, EV_MELT));
    CHECK(!mission_can(&m, &c, DO_MELT));
    m.spent = 0;
    CHECK(mission_strike(&m, &c, DO_MELT));
    m.spent = 0;
    CHECK(!mission_can(&m, &c, DO_MELT));
    m.melted = 0;
    m.haunt[GHOST_YOU] = FIELD_CELL(0, 2);
    CHECK(!mission_can(&m, &c, DO_MELT) ||
          field_dist(FIELD_CELL(0, 2), MIS_CONSOLE_CELL) <=
          m.drift + MIS_REACH);
    m.melted = MIS_MELT;
    CHECK(mission_pod_throw(&m, ORD_EMP) && mission_pod_throw(&m, ORD_FRAG));
    CHECK(mission_caught(&m, &c, ORD_EMP, MIS_CONSOLE_CELL) & MIS_POD_BIT);

    /* What is on the card is what comes off their signal. */
    k = m;
    pct = mission_shot(&m, &c, 0, MIS_TGT_POD, &dmg);
    CHECK(pct > 40 && dmg == mission_pod_shot(&m, &c, 0));
    for (n = hits = 0; n < 2000; ++n) {
        m = k;
        m.rng = (uint16_t)(n * 977 + 1);
        was = m.signal[GHOST_OP];
        mission_open_turn(&m, &c, DO_WATCH);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, MIS_TGT_POD));
        if (m.signal[GHOST_OP] < was) {
            ++hits;
            CHECK(was - m.signal[GHOST_OP] >= dmg);
        }
    }
    CHECK(hits * 100 > n * (pct - 5) && hits * 100 < n * (pct + 5));
    m = k;
    c.items[ITEM_EMP] = 1;
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(mission_order(&m, &c, 1, ORD_EMP, MIS_CONSOLE_CELL));
    CHECK(m.signal[GHOST_OP] == 200 - mission_pod_throw(&m, ORD_EMP));

    /* Left to themselves they go for it once nobody is left to shoot at, and
     * it ends the room. */
    m = k;
    m.signal[GHOST_OP] = 30;
    for (n = 0; n < 12 && m.phase == MIS_COMBAT; ++n) {
        m.op_calls = 0;
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(m.phase == MIS_WON && !m.sysop && told(&m, EV_ROOTED));

    /* Locked out, and the crew lets you back in by breaking it. */
    m = k;
    m.foe[0].hp = m.foe[0].max_hp = 200;
    m.at[MIS_BODY_FOE] = FIELD_CELL(11, 0);
    m.signal[GHOST_YOU] = 0;
    m.signal[GHOST_OP] = 1;
    CHECK(mission_locked_out(&m));
    for (n = 0; n < 20 && m.sysop; ++n) {
        mission_open_turn(&m, &c, DO_WATCH);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, MIS_TGT_POD));
        if (!m.sysop) {
            break;
        }
        mission_close_turn(&m, &c);
        m.foe[0].hp = 200;
    }
    CHECK(!m.sysop && !mission_locked_out(&m) && told(&m, EV_BACK_IN));
    CHECK(m.signal[GHOST_YOU] && m.signal[GHOST_YOU] <=
          m.signal_max[GHOST_YOU] / 4 + 1);
    CHECK(!mission_in_sight(&m, &c, 0, MIS_TGT_POD));
}
#endif

#ifdef MIS_POD
/* What the Auditor and Hive have in the room. */
static void test_gear(void)
{
    static Campaign c;
    static Mission m, k;
    uint8_t i, j, was[4], hp;
    int n, hits;

    CHECK(mission_gear(1 + DS_AUDITOR) == GEAR_GAS);
    CHECK(mission_gear(1 + DS_HIVE) == GEAR_DRONES);
    CHECK(mission_gear(1 + DS_BULWARK) == GEAR_WARD);
    CHECK(mission_gear(1 + DS_STROBE) == GEAR_LIGHTS);
    CHECK(mission_gear(1 + DS_ARCHITECT) == GEAR_ALL);
    CHECK(mission_gear(0) == GEAR_NONE);

    haunted(&m, &c);
    memset(m.ground, 0, sizeof m.ground);
    memset(m.foe, 0, sizeof m.foe);
    memset(m.cyber, 0, sizeof m.cyber);
    m.turret_hp = m.hearts = 0;
    m.foe[0].hp = m.foe[0].max_hp = 200;         /* somebody, far off */
    m.foe[0].frozen = 200;
    m.at[MIS_BODY_FOE] = FIELD_CELL(11, 4);
    m.signal[GHOST_OP] = m.signal_max[GHOST_OP] = 200;
    m.signal[GHOST_YOU] = m.signal_max[GHOST_YOU] = 200;
    m.op_wait = 200;
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(2, i);
    }
    k = m;

    /* Gas: over the crew, hurting nobody the turn it opens. */
    m.sysop = 1 + DS_AUDITOR;
    m.gear_wait = 1;
    for (i = 0; i < 4; ++i) {
        was[i] = c.squad[i].hp;
    }
    mission_open_turn(&m, &c, DO_WATCH);
    for (i = 0; i < 4; ++i) {
        CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
    }
    mission_close_turn(&m, &c);
    CHECK(told(&m, EV_GAS) == 1 && m.gas == MIS_GAS_TURNS);
    CHECK(!told(&m, EV_CHOKE) && !told(&m, EV_GHOST));
    for (i = n = 0; i < 4; ++i) {
        n += mission_gassed(&m, m.at[i]) != 0;
        CHECK(c.squad[i].hp == was[i]);
    }
    CHECK(n >= 2);
    for (i = n = 0; i < FIELD_CELLS; ++i) {
        n += mission_gassed(&m, i) == 1;
    }
    CHECK(n && n <= 9);
    k = m;

    /* Told to stay, they breathe it, for as much as it says, three times. */
    m.held[GHOST_OP] = 200;
    for (j = 0; j < MIS_GAS_TURNS; ++j) {
        uint8_t in[4];

        mission_open_turn(&m, &c, DO_WATCH);
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 30;
            in[i] = mission_gassed(&m, m.at[i]) == 1;
            CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
        }
        mission_close_turn(&m, &c);
        for (i = 0; i < 4; ++i) {
            CHECK(c.squad[i].hp == (in[i] ? 30 - mission_gas_dmg(&m) : 30));
        }
    }
    CHECK(!m.gas && told(&m, EV_CLEAR) && m.foe[0].hp == 200);

    /* Left to themselves they walk out, and not back in. */
    m = k;
    m.held[GHOST_OP] = 200;
    for (i = 0; i < 4; ++i) {
        c.squad[i].hp = 30;
    }
    for (j = 0; j < MIS_GAS_TURNS; ++j) {
        mission_turn(&m, &c, DO_WATCH);
        CHECK(told(&m, EV_CHOKE) <= (j ? 1 : 2));
    }

    /* Or your ghost clears it, and that is its turn. */
    m = k;
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_COUNTER) && !m.gas);
    CHECK(told(&m, EV_CLEAR) == 1 && m.event[0].a == 1);
    CHECK(!mission_can(&m, &c, DO_JOLT) && !mission_can(&m, &c, DO_COUNTER));
    m = k;
    m.signal[GHOST_OP] = 1;                  /* and it goes with them */
    m.haunt[GHOST_YOU] = m.haunt[GHOST_OP];
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_JOLT) && !m.sysop && !m.gas);

    /* Drones: two, out of the pod, and only in slots of their own. */
    m = k;
    m.gas = m.op_tired = 0;
    m.sysop = 1 + DS_HIVE;
    m.op_calls = 1;
    m.gear_wait = 1;
    for (i = 0; i < 4; ++i) {
        c.squad[i].hp = 30;
    }
    mission_open_turn(&m, &c, DO_WATCH);
    for (i = 0; i < 4; ++i) {
        CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
    }
    mission_close_turn(&m, &c);
    CHECK(told(&m, EV_LAUNCH) == 1 && mission_swarm(&m) == MIS_SWARM);
    CHECK(!m.op_calls && !m.foe[1].hp);
    for (i = MIS_GUARDS; i < MIS_FOES; ++i) {
        CHECK(m.foe[i].hp && m.foe[i].hp <= MIS_EMP_DMG && m.foe[i].is_tech);
        CHECK(field_dist(m.at[MIS_BODY_FOE + i], MIS_CONSOLE_CELL) <= 2);
        CHECK(!mission_melee(m.foe[i].archetype));
    }
    k = m;

    /* They fly over a wall of cover and it is no help against them. */
    for (i = 0; i < FIELD_ROWS; ++i) {
        m.ground[FIELD_CELL(3, i)] = CELL_COVER + COVER_HITS - 1;
    }
    m.held[GHOST_OP] = 200;
    for (n = hits = 0; n < 40; ++n) {
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 60;
        }
        mission_open_turn(&m, &c, DO_WATCH);
        for (i = 0; i < 4; ++i) {
            CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
        }
        mission_close_turn(&m, &c);
        for (i = 0; i < m.events; ++i) {
            hits += m.event[i].type == EV_FOE_HIT && m.event[i].a >= MIS_GUARDS;
        }
    }
    CHECK(hits > 4);
    CHECK(m.ground[FIELD_CELL(3, 1)] == CELL_COVER + COVER_HITS - 1);
    for (i = MIS_GUARDS; i < MIS_FOES; ++i) {
        for (j = 0, hp = 99; j < 4; ++j) {
            n = field_dist(m.at[MIS_BODY_FOE + i], m.at[j]);
            hp = n < hp ? (uint8_t)n : hp;
        }
        CHECK(hp <= 3);
    }

    /* All of them at once from the net, or one EMP each. */
    m = k;
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_COUNTER) && !mission_swarm(&m));
    CHECK(told(&m, EV_CRASH) == 1 && told(&m, EV_FOE_DOWN) == MIS_SWARM);
    CHECK(m.foe[0].hp == 200);
    m = k;
    c.items[ITEM_EMP] = 1;
    m.at[MIS_BODY_FOE + MIS_GUARDS] = FIELD_CELL(5, 2);
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(mission_order(&m, &c, 1, ORD_EMP, FIELD_CELL(5, 2)));
    CHECK(!m.foe[MIS_GUARDS].hp);

    /* There are only so many, and no guards besides. */
    m = k;
    memset(m.foe, 0, sizeof m.foe);
    m.op_calls = 0;
    m.signal[GHOST_OP] = 200;
    for (n = 0; n < 12; ++n) {
        m.signal[GHOST_YOU] = 200;
        mission_turn(&m, &c, DO_WATCH);
        CHECK(!told(&m, EV_LAUNCH) && !told(&m, EV_WAVE));
    }
}
#endif

#ifdef MIS_POD
/* A turn in which everybody keeps down. */
static void sit(Mission *m, Campaign *c)
{
    uint8_t i;

    mission_open_turn(m, c, DO_WATCH);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        CHECK(mission_order(m, c, i, ORD_KEEP_DOWN, 0));
    }
    mission_close_turn(m, c);
}

/* What is in their pockets, each against somebody who has nothing. */
static void test_pockets(void)
{
    static Campaign c, d;
    static Mission m, k, w;
    uint8_t i, pct[2], lit[2], dmg[2], who;
    int n, hits[2], lost[2];

    haunted(&m, &c);
    memset(m.ground, 0, sizeof m.ground);
    memset(m.foe, 0, sizeof m.foe);
    memset(m.cyber, 0, sizeof m.cyber);
    m.turret_hp = m.hearts = m.kit = 0;
    m.foe[0].hp = m.foe[0].max_hp = 200;
    m.foe[0].archetype = PG_SWARM;
    m.foe[0].armor = 6;
    m.foe[0].atk = 3;
    m.foe[0].dmg = 5;
    m.foe[0].is_tech = 1;
    m.foe[0].frozen = 200;
    m.at[MIS_BODY_FOE] = FIELD_CELL(6, 1);
    m.signal[GHOST_OP] = m.signal_max[GHOST_OP] = 200;
    m.signal[GHOST_YOU] = m.signal_max[GHOST_YOU] = 200;
    m.op_wait = m.gear_wait = 200;
    m.held[GHOST_OP] = 200;
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(2, i);
        memcpy(&c.squad[i], &c.squad[0], sizeof c.squad[i]);
        c.squad[i].level = 1;
        c.squad[i].weapon = PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT);
        c.squad[i].armor = PG_GEAR(GEAR_ARMOR, 2, BJ_COND_MINT);
    }
    k = m;
    d = c;

    /* A mask: gas is air, and a blast is half of one. */
    c.squad[0].pocket[1] = POCKET(POCKET_MASK);
    m.sysop = 1 + DS_AUDITOR;
    m.gas = MIS_GAS_TURNS;
    m.gas_at = FIELD_CELL(2, 0);
    CHECK(mission_gassed(&m, m.at[0]) == 1 && mission_gassed(&m, m.at[1]) == 1);
    sit(&m, &c);
    CHECK(c.squad[0].hp == d.squad[0].hp);
    CHECK(c.squad[1].hp == d.squad[1].hp - mission_gas_dmg(&k));
    m = k;
    m.at[0] = FIELD_CELL(4, 0);
    m.at[1] = FIELD_CELL(4, 2);
    c.items[ITEM_FRAG] = 1;
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(mission_order(&m, &c, 3, ORD_FRAG, FIELD_CELL(4, 1)));
    for (i = 0, lost[0] = lost[1] = 0; i < m.events; ++i) {
        if (m.event[i].type == EV_BLAST && m.event[i].a < 2) {
            lost[m.event[i].a] = m.event[i].v;
        }
    }
    CHECK(lost[1] && lost[0] == (lost[1] + 1) / 2);

    /* A visor: a better aim, and the lights take nothing off it. */
    c = d;
    c.squad[0].pocket[0] = POCKET(POCKET_VISOR);
    m = k;
    m.foe[0].frozen = 0;                     /* or they never miss */
    for (i = 0; i < 2; ++i) {
        m.at[i] = FIELD_CELL(2, 1);
        pct[i] = mission_shot(&m, &c, i, 0, &dmg[i]);
    }
    CHECK(pct[1] < 90 && pct[0] == pct[1] + 5 && dmg[0] == dmg[1]);
    m.sysop = 1 + DS_STROBE;
    m.lights = 3;
    CHECK(mission_lit(&m, m.at[0]));
    for (i = 0; i < 2; ++i) {
        lit[i] = mission_shot(&m, &c, i, 0, &dmg[i]);
    }
    CHECK(lit[0] == pct[0] && lit[1] == pct[1] - MIS_LIGHT_AIM);

    /* A tap: one more through armor, and nothing stays on a shield. */
    c = d;
    c.squad[0].pocket[0] = POCKET(POCKET_TAP);
    m = k;
    for (i = 0; i < 2; ++i) {
        m.at[i] = FIELD_CELL(2, 1);
        mission_shot(&m, &c, i, 0, &dmg[i]);
    }
    CHECK(dmg[0] == dmg[1] + 1);
    for (who = 0; who < 2; ++who) {
        for (n = hits[who] = 0; n < 50; ++n) {
            m = k;
            m.rng = (uint16_t)(n * 977 + 1);
            m.ward = 3;
            m.foe[0].shield = 30;
            mission_open_turn(&m, &c, DO_WATCH);
            CHECK(mission_order(&m, &c, who, ORD_SHOOT, 0));
            CHECK(who ? m.foe[0].hp == 200 : m.foe[0].shield == 30);
            hits[who] += m.foe[0].hp < 200;
        }
    }
    CHECK(hits[0] && !hits[1]);

    /* A jammer: a drone hits them much less, and another machine a bit. */
    c = d;
    for (w = k, i = 0; i < 2; ++i) {
        w.foe[0].archetype = i ? PG_SWARM : k.foe[0].archetype;
        w.foe[0].frozen = 0;
        for (who = 0; who < 2; ++who) {
            d = c;
            d.squad[1].hp = d.squad[2].hp = d.squad[3].hp = 0;
            d.squad[0].pocket[0] = who ? 0 : POCKET(POCKET_JAMMER);
            for (n = hits[who] = 0; n < 1500; ++n) {
                m = w;
                m.rng = (uint16_t)(n * 977 + 1);
                d.squad[0].hp = 200;
                mission_open_turn(&m, &d, DO_WATCH);
                mission_order(&m, &d, 0, ORD_KEEP_DOWN, 0);
                mission_close_turn(&m, &d);
                hits[who] += d.squad[0].hp < 200;
            }
        }
        CHECK(hits[1] > hits[0] + n / 20);
    }

    /* A charge: through a pod that soaks their guns, and then it is gone. One
     * is all a pod will take. */
    m = k;
    c.squad[0].pocket[0] = c.squad[0].pocket[1] = POCKET(POCKET_CHARGE);
    c.squad[1].pocket[1] = POCKET(POCKET_CHARGE);
    m.at[0] = FIELD_CELL(0, 0);
    CHECK(!mission_pod_shot(&m, &c, 2));
    CHECK(!mission_charge(&m, &c, 0) && !mission_pod_shot(&m, &c, 0));
    m.at[0] = FIELD_CELL((MIS_CONSOLE_CELL % FIELD_COLS) - 2,
                         MIS_CONSOLE_CELL / FIELD_COLS);
    m.at[1] = FIELD_CELL((MIS_CONSOLE_CELL % FIELD_COLS) - 3,
                         MIS_CONSOLE_CELL / FIELD_COLS);
    CHECK(mission_charge(&m, &c, 0) && mission_charge(&m, &c, 1));
    CHECK(mission_shot(&m, &c, 0, MIS_TGT_POD, &dmg[0]) >= 95 &&
          dmg[0] == MIS_CHARGE_DMG);
    for (n = 0; n < 20 && !m.charged; ++n) {     /* but for a 1 */
        m.spent = 0;
        mission_open_turn(&m, &c, DO_WATCH);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, MIS_TGT_POD));
    }
    CHECK(m.charged && told(&m, EV_CHARGE) == 1);
    CHECK(m.signal[GHOST_OP] == 200 - MIS_CHARGE_DMG);
    CHECK(!c.squad[0].pocket[0] && c.squad[0].pocket[1]);
    CHECK(!mission_charge(&m, &c, 0) && !mission_charge(&m, &c, 1));
    CHECK(!mission_pod_shot(&m, &c, 1));

    /* Left to themselves they use it, guards or no guards. */
    m = k;
    m.at[1] = FIELD_CELL((MIS_CONSOLE_CELL % FIELD_COLS) - 3,
                         MIS_CONSOLE_CELL / FIELD_COLS);
    for (n = 0; n < 6 && !m.charged; ++n) {
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(m.charged);
}

/* One Sys-Op in four leaves a prototype, never the same one twice while there
 * is another, and it goes to the stash with the rest of the finds. */
static void test_prototypes(void)
{
    static Campaign c, d;
    static Mission m, k;
    Tally t;
    uint8_t i, gear;
    int n, got = 0, kinds = 0;

    haunted(&m, &c);
    m.signal[GHOST_OP] = 1;
    m.haunt[GHOST_YOU] = m.haunt[GHOST_OP];
    memset(c.stash, 0, sizeof c.stash);
    k = m;
    d = c;
    for (n = 0; n < 2000; ++n) {
        m = k;
        c.job.seed = (uint16_t)(n * 31 + 7);
        CHECK(mission_strike(&m, &c, DO_JOLT) && !m.sysop);
        CHECK(told(&m, EV_PROTO) == m.hauls);
        if (!m.hauls) {
            continue;
        }
        ++got;
        gear = m.haul[0].item;
        CHECK(m.haul[0].kind == HAUL_GEAR && campaign_is_pocket(gear) &&
              PG_GEAR_KIND(gear) == GEAR_PROTO);
        kinds |= 1 << PG_GEAR_TIER(gear);
        /* With that one in a pocket, the next is another. */
        d = c;
        d.squad[1].pocket[0] = gear;
        m = k;
        CHECK(mission_strike(&m, &d, DO_JOLT) && m.haul[0].item != gear);
    }
    CHECK(got > n / 5 && got < n * 3 / 10 && kinds == 0x7E);

    /* Paid out with five finds to show for it. */
    m.hauls = MIS_HAULS;
    for (i = 0; i < MIS_HAULS; ++i) {
        m.haul[i].kind = HAUL_GEAR;
        m.haul[i].item = PG_GEAR(GEAR_PROTO, 1 + i, BJ_COND_MINT);
    }
    m.phase = MIS_WON;
    mission_settle(&m, &c, &t);
    CHECK(t.hauls == MIS_HAULS);
    for (i = gear = 0; i < CAM_STASH_MAX; ++i) {
        gear = (uint8_t)(gear + campaign_is_pocket(c.stash[i]));
    }
    CHECK(gear == MIS_HAULS);
}

/* Bulwark's shields, Strobe's lights, and the Architect with all of it. */
static void test_more_gear(void)
{
    static Campaign c;
    static Mission m, k, w;
    uint8_t i, j, all, seen;
    int n, pct, hits[2];

    haunted(&m, &c);
    memset(m.ground, 0, sizeof m.ground);
    memset(m.foe, 0, sizeof m.foe);
    memset(m.cyber, 0, sizeof m.cyber);
    m.turret_hp = m.hearts = m.kit = 0;
    for (i = 0; i < 2; ++i) {
        m.foe[i].hp = m.foe[i].max_hp = 200;
        m.foe[i].frozen = 200;
        m.at[MIS_BODY_FOE + i] = FIELD_CELL(10, 1 + 3 * i);
    }
    m.signal[GHOST_OP] = m.signal_max[GHOST_OP] = 200;
    m.signal[GHOST_YOU] = m.signal_max[GHOST_YOU] = 200;
    m.op_wait = 200;
    m.gear_wait = 1;
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(2, i);
    }
    w = m;

    /* Shields: one round each guard, which takes so much and no more. */
    m.sysop = 1 + DS_BULWARK;
    sit(&m, &c);
    CHECK(told(&m, EV_WARD) == 1 && m.ward);
    all = m.foe[0].shield;
    CHECK(all && m.foe[1].shield == all && !m.foe[2].shield);
    CHECK(mission_gear_up(&m) == GEAR_WARD);
    m.held[GHOST_OP] = 200;
    k = m;
    for (n = 0; n < 60 && m.foe[0].shield; ++n) {
        uint16_t had = (uint16_t)(m.foe[0].hp + m.foe[0].shield), lost = 0;

        m.ward = 3;
        mission_open_turn(&m, &c, DO_WATCH);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, 0));
        for (i = 0; i < m.events; ++i) {
            lost = (uint16_t)(lost + (m.event[i].type == EV_SHOT ||
                                      m.event[i].type == EV_BLOCK
                                          ? m.event[i].v : 0));
        }
        CHECK(had - lost == m.foe[0].hp + m.foe[0].shield);
        CHECK(!m.foe[0].shield || m.foe[0].hp == 200);
        mission_close_turn(&m, &c);
    }
    CHECK(!m.foe[0].shield && n < 60);
    /* an EMP shorts it out, and does nothing to whoever is in it */
    m = k;
    c.items[ITEM_EMP] = 1;
    m.at[MIS_BODY_FOE] = FIELD_CELL(5, 2);
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(mission_caught(&m, &c, ORD_EMP, FIELD_CELL(5, 2)) &
          (1u << MIS_BODY_FOE));
    CHECK(mission_order(&m, &c, 1, ORD_EMP, FIELD_CELL(5, 2)));
    CHECK(!m.foe[0].shield && m.foe[0].hp == 200);
    CHECK(m.foe[1].shield == all);
    /* three turns, and they are gone */
    m = k;
    for (i = 0; i < 3; ++i) {
        CHECK(m.foe[1].shield);
        sit(&m, &c);
    }
    CHECK(!m.foe[1].shield && told(&m, EV_CLEAR) == 1);
    m = k;
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_COUNTER) && !m.foe[0].shield && !m.ward);
    CHECK(mission_gear_up(&m) == GEAR_NONE);
    /* nobody to put one round: that is not what they do with the turn */
    m = w;
    m.sysop = 1 + DS_BULWARK;
    m.foe[0].hp = m.foe[1].hp = 0;
    m.op_calls = 1;
    sit(&m, &c);
    CHECK(!told(&m, EV_WARD) && told(&m, EV_WAVE) == 1);

    /* Lights: whoever can see the pod, unless a wall is in the way. */
    m = w;
    m.sysop = 1 + DS_STROBE;
    m.ground[FIELD_CELL(3, 0)] = CELL_WALL;
    m.ground[FIELD_CELL(3, 2)] = CELL_COVER + COVER_HITS - 1;
    mission_open_turn(&m, &c, DO_WATCH);
    m.foe[0].frozen = 0;
    seen = mission_shot(&m, &c, 1, 0, &all);
    m.foe[0].frozen = 200;
    for (i = 0; i < 4; ++i) {
        CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
    }
    mission_close_turn(&m, &c);
    CHECK(told(&m, EV_LIGHTS) == 1 && m.lights);
    CHECK(mission_gear_up(&m) == GEAR_LIGHTS);
    CHECK(!mission_lit(&m, m.at[0]) && mission_lit(&m, m.at[1]));
    CHECK(mission_lit(&m, m.at[2]));
    m.fogged = 0;
    m.held[GHOST_OP] = 200;
    mission_open_turn(&m, &c, DO_WATCH);
    m.foe[0].frozen = 0;
    pct = mission_shot(&m, &c, 1, 0, &all);
    m.foe[0].frozen = 200;
    CHECK(pct + 15 <= seen);
    k = m;
    for (i = 0; i < 4; ++i) {
        CHECK(mission_order(&m, &c, i, ORD_KEEP_DOWN, 0));
    }
    mission_close_turn(&m, &c);
    /* the guards hit whoever is in it more often */
    for (j = 0; j < 2; ++j) {
        m = w;
        m.sysop = 1 + DS_STROBE;
        m.held[GHOST_OP] = 250;
        m.foe[1].hp = 0;
        m.foe[0].frozen = 0;
        m.foe[0].archetype = 0;
        m.foe[0].atk = 3;
        m.foe[0].dmg = 1;
        hits[j] = 0;
        for (n = 0; n < 200; ++n) {
            m.lights = j ? 9 : 0;
            m.turn = 1;
            for (i = 0; i < 4; ++i) {
                c.squad[i].hp = 250;
            }
            sit(&m, &c);
            hits[j] += told(&m, EV_FOE_HIT);
            m.held[GHOST_OP] = 250;
        }
    }
    CHECK(hits[1] > hits[0] + 5);
    /* left to themselves they get out of it, if they can shoot from there */
    m = w;
    m.sysop = 1 + DS_STROBE;
    m.held[GHOST_OP] = 200;
    for (i = 0; i < 4; ++i) {
        m.ground[FIELD_CELL(3, i)] = CELL_WALL;
        m.at[i] = FIELD_CELL(3 + i, 4);
    }
    m.at[MIS_BODY_FOE] = FIELD_CELL(0, 0);
    m.lights = 3;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(!mission_in_light(&m, m.at[0]));
    m = k;
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_COUNTER) && !m.lights);

    /* The Architect: one after the other, all four, and one answer. */
    m = w;
    m.sysop = 1 + DS_ARCHITECT;
    seen = 0;
    for (n = 0; n < 4; ++n) {
        m.gear_wait = 1;
        m.op_tired = 0;
        m.op_calls = 2;
        for (i = 0; i < 4; ++i) {
            c.squad[i].hp = 250;
            m.at[i] = FIELD_CELL(2, i);
        }
        sit(&m, &c);
        seen |= (uint8_t)((told(&m, EV_GAS) != 0) |
                          (told(&m, EV_LAUNCH) != 0) << 1 |
                          (told(&m, EV_WARD) != 0) << 2 |
                          (told(&m, EV_LIGHTS) != 0) << 3);
    }
    CHECK(seen == 15 && mission_gear_up(&m) == GEAR_ALL);
    m.spent = m.held[GHOST_YOU] = 0;
    m.ram = 90;
    CHECK(mission_strike(&m, &c, DO_COUNTER));
    CHECK(mission_gear_up(&m) == GEAR_NONE && !m.ward);
}
#endif

/* The Sys-Ops at work on ordinary jobs. */
static void test_sysop_jobs(void)
{
    static Campaign c;
    static Mission m;
    int i, sec, with = 0, corp;

    for (sec = 1; sec < MIS_SYSOP_SEC; ++sec) {
        for (i = 0; i < 200; ++i) {
            CHECK(!mission_sysop(CORP_KUROGANE, (uint8_t)sec,
                                 (uint16_t)(i * 331), 0, 0));
        }
    }
    for (i = 0; i < 3000; ++i) {
        with += mission_sysop(CORP_OMNIBANK, 6, (uint16_t)(i * 331), 0, 0) ==
                1 + DS_AUDITOR;
    }
    CHECK(with > 900 && with < 1100);               /* one in three */
    /* What the job sheet says is what is there. */
    for (i = 0; i < 40; ++i) {
        corp = i % CORP_COUNT;
        crew(&c, 4, 4, 0, 9);
        take(&c, (uint8_t)corp, 7, (uint16_t)(i * 977 + 3));
        mission_start(&m, &c);
        mission_scout(&m, &c, 0);
        CHECK(!m.sysop);
        m.room = (uint8_t)(m.def.room_count - 2);
        m.phase = MIS_CLEARED;
        mission_next_room(&m, &c);
        CHECK(m.sysop == mission_sysop((uint8_t)corp, 7,
                                       (uint16_t)(i * 977 + 3), 0, 0));
        CHECK(!m.sysop || m.sysop == 1 + corp);
    }
    /* A look at the odds spends nothing and changes nothing. */
    crew(&c, 5, 5, 0, 9);
    i = c.seed;
    CHECK(mission_duel_odds(&c, 1 + DS_HIVE, 5, 2) == ODDS_GOOD);
    CHECK(c.seed == i);
    rookies(&c, 4, 1);
    c.difficulty = DIFF_CYBERPSYCHOSIS;
    CHECK(mission_duel_odds(&c, 1 + DS_BULWARK, 10, 0) == ODDS_POOR);
}

/* One merc of each trade: "A" breaches, "B" is the techie, "C" the heavy,
 * "D" the medic, "E" the face. */
static void test_specialists(void)
{
    static const char *name[SPEC_COUNT] = { "A", "B", "C", "D", "E" };
    static Campaign c;
    static Mission m;
    static Tally t;
    int i, seen;

    for (i = 0; i < SPEC_COUNT; ++i) {
        CHECK(campaign_specialty(name[i]) == i);
    }

    /* Kit goes in with the trade it is for, and is used up at the end. A
     * cloak stays home unless there is a captive. */
    crew(&c, 3, 3, 0, 7);                   /* A, B, C, D */
    for (i = 0; i < SPEC_COUNT; ++i) {
        c.items[ITEM_AP_ROUNDS + i] = 1;
    }
    take(&c, 0, 3, 77);
    mission_start(&m, &c);
    CHECK(m.kit == ((1u << SPEC_BREACHER) | (1u << SPEC_TECHIE) |
                    (1u << SPEC_HEAVY) | (1u << SPEC_MEDIC)));
    CHECK(m.revives == 2 && m.frags == 2);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    mission_settle(&m, &c, &t);
    CHECK(!c.items[ITEM_AP_ROUNDS] && !c.items[ITEM_TRAUMA_KIT] &&
          c.items[ITEM_CLOAK] == 1);

    /* The medic gets the fallen up, once, at half; the dice may put them
     * straight back down, so look for the event. */
    crew(&c, 3, 3, 0, 8);
    take(&c, 0, 3, 78);
    mission_start(&m, &c);
    CHECK(!m.kit && m.revives == 1);
    mission_scout(&m, &c, 0);
    c.squad[0].hp = 0;
    mission_turn(&m, &c, DO_WATCH);
    for (i = 0, seen = 0; i < m.events; ++i) {
        seen += m.event[i].type == EV_REVIVE && m.event[i].b == 0 &&
                m.event[i].v == campaign_max_hp(3) / 2;
    }
    CHECK(seen == 1 && !m.revives && c.squad[0].hp);

    /* The heavy's pack is thrown into a crowd. */
    crew(&c, 3, 3, 0, 9);
    c.items[ITEM_FRAG_PACK] = 1;
    take(&c, 0, 3, 79);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    for (i = 0; i < MIS_FOES; ++i) {        /* two guards to aim at */
        m.foe[i].is_tech = 0;
        m.foe[i].hp = m.foe[i].max_hp = i < 2 ? 60 : 0;
    }
    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.frags == 1);

    /* No medic, no second wind. */
    crew(&c, 3, 3, 0, 10);
    c.squad[3].level = 0;
    take(&c, 0, 3, 80);
    mission_start(&m, &c);
    CHECK(!m.revives);
}

/* A room of two guards and a machine, with a turret, and this payload. */
static void ready(Mission *m, Campaign *c, uint8_t payload)
{
    int i;

    crew(c, 3, 3, 0, 7);
    take(c, CORP_KUROGANE, 3, 99);
    c->job.intel = INTEL_DONE;
    c->job.payload = payload;
    mission_start(m, c);
    mission_scout(m, c, 0);
    for (i = 0; i < MIS_FOES; ++i) {
        m->foe[i].is_tech = i == 2;
        m->foe[i].archetype = 0;
        m->foe[i].hp = m->foe[i].max_hp = i < 3 ? 200 : 0;
        m->foe[i].blinded = m->foe[i].frozen = 0;
    }
    m->turret_hp = m->turret_max = 200;
}

static int events(const Mission *m, uint8_t type)
{
    int i, n = 0;

    for (i = 0; i < m->events; ++i) {
        n += m->event[i].type == type;
    }
    return n;
}

/* Each payload: once, with no RAM and no roll. */
static void test_payloads(void)
{
    static Campaign c;
    static Mission m;
    uint8_t ram;
    int i;

    ready(&m, &c, PAY_NONE);
    CHECK(!mission_can(&m, &c, DO_PAYLOAD));

    ready(&m, &c, PAY_BLACKOUT);
    CHECK(m.payload == PAY_BLACKOUT && mission_can(&m, &c, DO_PAYLOAD));
    ram = m.ram;
    mission_turn(&m, &c, DO_PAYLOAD);
    CHECK(events(&m, EV_PAYLOAD) == 1 && m.foe[0].blinded == 2 &&
          m.foe[1].blinded == 2 && !m.foe[2].blinded && m.ram >= ram);
    CHECK(!m.payload && !mission_can(&m, &c, DO_PAYLOAD));

    ready(&m, &c, PAY_KILLSWITCH);
    mission_turn(&m, &c, DO_PAYLOAD);
    CHECK(m.foe[2].frozen == 2 && !m.foe[0].frozen && m.turret_stun == 2);

    ready(&m, &c, PAY_TURNCOAT);
    mission_turn(&m, &c, DO_PAYLOAD);
    for (i = 0; i < 6 && m.phase == MIS_COMBAT; ++i) {
        for (ram = 0; ram < CAM_SQUAD_MAX; ++ram) {
            c.squad[ram].hp = campaign_max_hp(3);
        }
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(m.turret_ours > 200 && m.turret_hp);      /* no burnout */
    ready(&m, &c, PAY_TURNCOAT);
    m.turret_hp = 0;
    CHECK(!mission_can(&m, &c, DO_PAYLOAD));        /* nothing to turn */

    ready(&m, &c, PAY_TRAUMA);
    CHECK(!mission_can(&m, &c, DO_PAYLOAD));        /* nobody is hurt */
    c.squad[0].hp = 0;
    c.squad[1].hp = 1;
    CHECK(mission_can(&m, &c, DO_PAYLOAD));
    mission_turn(&m, &c, DO_PAYLOAD);
    CHECK(events(&m, EV_REVIVE) >= 2 && events(&m, EV_PAYLOAD) == 1);

    ready(&m, &c, PAY_LOCKDOWN);
    m.foe[1].hp = 150;                      /* the weaker of the guards */
    mission_turn(&m, &c, DO_PAYLOAD);
    CHECK(events(&m, EV_SEALED) == 1 && !m.foe[1].hp && m.foe[0].hp &&
          m.locked && m.swept);

    /* The air-gapped vault is out of reach. */
    ready(&m, &c, PAY_BLACKOUT);
    m.rule = RULE_AIRGAP;
    m.room = (uint8_t)(m.def.room_count - 1);
    CHECK(!mission_can(&m, &c, DO_PAYLOAD));
}

/* What the driver does to the money at the end of a job. */
static void test_driver_pay(void)
{
    static Campaign c;
    static Mission m;
    static Tally t;

    crew(&c, 3, 3, 0, 21);
    take(&c, 0, 3, 91);
    c.driver.traits = DRV_PARKING | DRV_EXPENSES;
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    c.nuyen = 10000;
    mission_settle(&m, &c, &t);
    CHECK(t.driver_pct == 4 && t.driver == t.pay * 4u / 100u &&
          t.expenses == DRV_EXPENSE && !t.hot);
    CHECK(c.nuyen == 10000 + t.pay + t.vault - t.fixer - t.crew - t.driver -
                     t.expenses - t.medivac);
    CHECK(c.driver.xp == 3);

    /* Pulled out: nothing, unless the driver knows how to get paid. */
    crew(&c, 3, 3, 0, 22);
    take(&c, 0, 3, 92);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    mission_turn(&m, &c, DO_ABORT);
    mission_settle(&m, &c, &t);
    CHECK(!t.pay && !t.driver && !t.hot);

    crew(&c, 3, 3, 0, 22);
    take(&c, 0, 3, 92);
    c.driver.traits = DRV_EXTRACT;
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    mission_turn(&m, &c, DO_ABORT);
    c.nuyen = 10000;
    mission_settle(&m, &c, &t);
    CHECK(t.hot && !t.won && t.pay == hub_pay(&c, 3) / 4 && t.fixer &&
          !c.driver.xp);
}

static void test_settle(void)
{
    static Campaign c;
    static Mission m;
    Tally t;
    uint8_t i;

    crew(&c, 3, 3, 0, 9);
    c.nuyen = 10000;
    take(&c, CORP_KUROGANE, 3, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    m.vault = 1;
    m.def.loot_drop_type = LOOT_NUYEN;
    c.squad[1].hp = 0;
    mission_settle(&m, &c, &t);
    CHECK(t.won && t.downs == 1 && !t.act_done && !t.bonus);
    CHECK(t.pay == hub_pay(&c, 3) && t.vault > 0 && t.crew > 0 && t.fixer > 0);
    CHECK(t.driver > 0);
    CHECK(c.nuyen == 10000 + t.pay + t.vault - t.fixer - t.crew - t.driver -
                     t.medivac);
    CHECK(!c.job.active && c.day == 2 && c.contracts_won == 1);
    /* Whoever went down has gone home, for a week from today, and the ledger
     * still knows them. */
    CHECK(t.laid == 2 && t.was[1].level == 3 && !c.squad[1].level);
    CHECK(campaign_knows(&c, t.was[1].name) &&
          c.contacts[0].away == CAM_LAID_UP);
    CHECK(c.squad[0].hp == campaign_max_hp(c.squad[0].level));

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

    /* Each story mission pays its reward; the third finishes the arc. Story
     * work earns no trust. */
    for (i = 0; i < CAM_ARC_PARTS; ++i) {
        crew(&c, 2, 2, 0, 9);
        take_story(&c, 1, i);
        mission_start(&m, &c);
        mission_scout(&m, &c, 0);
        m.phase = MIS_WON;
        mission_settle(&m, &c, &t);
        CHECK(t.mission == i + 1 && t.bonus >= STORY_MISSIONS[i].reward);
        CHECK(t.act_done == (i == 2) && c.story_done == (i == 2));
        CHECK(!c.trust[0]);
    }
    CHECK(c.perks == PERK_STREET_EAR);
    crew(&c, 2, 2, 0, 9);
    take(&c, CORP_KUROGANE, 3, 5);
    c.job.fixer = FIXER_ZERA;
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    mission_settle(&m, &c, &t);
    CHECK(!t.mission && c.trust[1] == 1 && !c.trust[0] &&
          t.fixer_id == FIXER_ZERA);
}

/* A job won with the vault open, holding what the test says. */
static void ledger(Campaign *c, Tally *t, uint8_t vault, uint8_t type,
                   uint8_t item)
{
    static Mission m;

    take(c, CORP_KUROGANE, 3, 5);
    mission_start(&m, c);
    mission_scout(&m, c, 0);
    m.phase = MIS_WON;
    m.vault = vault;
    m.def.loot_drop_type = type;
    m.def.loot_item_id = item;
    mission_settle(&m, c, t);
}

static void test_vault(void)
{
    static Campaign c;
    static Mission m;
    Tally t;
    uint32_t cash, before;
    uint8_t gun = PG_GEAR(GEAR_WEAPON, 3, BJ_COND_WORN), i;

    crew(&c, 2, 2, 0, 9);
    take(&c, CORP_KUROGANE, 3, 5);
    mission_start(&m, &c);
    cash = campaign_contract_pay(&c, m.def.vault_bonus);

    ledger(&c, &t, 1, LOOT_NUYEN, 0);
    CHECK(t.cache == CACHE_CASH && t.vault == cash);
    ledger(&c, &t, 2, LOOT_GEAR, gun);          /* the mule opens nothing */
    CHECK(t.cache == CACHE_MULE && t.vault == cash / 2 && !c.stash[0]);
    ledger(&c, &t, 0, LOOT_GEAR, gun);
    CHECK(t.cache == CACHE_NONE && !t.vault && !c.stash[0]);

    ledger(&c, &t, 1, LOOT_GEAR, gun);
    CHECK(t.cache == CACHE_GEAR && t.cache_item == gun && !t.vault);
    CHECK(c.stash[0] == gun);
    for (i = 1; i < CAM_STASH_MAX; ++i) {
        c.stash[i] = gun;
    }
    ledger(&c, &t, 1, LOOT_GEAR, gun);
    CHECK(t.cache == CACHE_GEAR_SOLD && t.vault == hub_sell_price(gun));

    c.deck.roms &= (uint16_t)~(1u << ROM_CLOCK_SLIP);
    c.deck.daemon_slots[1] = 0;
    ledger(&c, &t, 1, LOOT_ROM, ROM_CLOCK_SLIP);
    CHECK(t.cache == CACHE_ROM && !t.vault);
    CHECK((c.deck.roms & (1u << ROM_CLOCK_SLIP)) && c.deck.daemon_slots[1]);
    before = c.nuyen;
    ledger(&c, &t, 1, LOOT_ROM, ROM_CLOCK_SLIP);
    CHECK(t.cache == CACHE_ROM_SPARE && t.vault == cash);
    CHECK(c.nuyen == before + t.pay + cash - t.fixer - t.crew - t.driver);

    /* Every drop procgen can roll is one the ledger can hand over. */
    for (i = 0; i < 200; ++i) {
        MissionDef d;

        procgen_generate_mission(&d, (uint8_t)(i % 4),
                                 (uint8_t)(1 + i % 10), (uint16_t)(i * 97));
        if (d.loot_drop_type == LOOT_GEAR) {
            CHECK(hub_gear_price(d.loot_item_id) > 0);
        } else if (d.loot_drop_type == LOOT_ROM) {
            CHECK(d.loot_item_id >= 1 && d.loot_item_id < ROM_END);
        }
    }
}

static void test_progression(void)
{
    static Campaign c;
    static Mission m;
    Tally t;
    uint8_t i;

    /* Cred, XP and a level, and the night cools the trace. */
    crew(&c, 1, 1, 0, 9);
    c.cred = 8;
    c.squad[0].xp = 9;
    c.netrunner.xp = 8;
    c.trace = 60;
    c.trust[0] = 2;
    ledger(&c, &t, 0, LOOT_NUYEN, 0);
    CHECK(t.xp == 3 && t.cred == 8 && c.cred == 11);
    CHECK(t.levelled == (1 | 2) && c.netrunner.level == 2);
    CHECK(c.squad[0].level == 2 && c.squad[1].level == 1);
    CHECK(t.new_act == 1 && !t.new_district);
    CHECK(c.trace + CAM_TRACE_COOL == t.trace);
    hub_next_day(&c);
    hub_next_day(&c);
    CHECK(!c.trace);                      /* waiting cools it too */

    /* A lost job teaches nothing. */
    crew(&c, 2, 2, 0, 9);
    take(&c, CORP_KUROGANE, 3, 5);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_LOST;
    mission_settle(&m, &c, &t);
    CHECK(!t.xp && !t.levelled && !c.cred && t.cache == CACHE_NONE);

    /* Dead Man's Tape: the chip and the next district. */
    crew(&c, 2, 2, 0, 9);
    take_story(&c, 1, 0);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    m.phase = MIS_WON;
    mission_settle(&m, &c, &t);
    CHECK(t.prize_rom == ROM_SID_BLACK_ICE && t.new_district == 2);
    CHECK(c.deck.roms & (1u << ROM_SID_BLACK_ICE));

    /* Iron Manifest: a deck for the stash, or its price if that is full. */
    for (i = 0; i < 2; ++i) {
        uint8_t deck = PG_GEAR(GEAR_DECK, 2, BJ_COND_MINT), k;

        crew(&c, 4, 4, 0, 9);
        for (k = 0; i && k < CAM_STASH_MAX; ++k) {
            c.stash[k] = deck;
        }
        memset(&t, 0, sizeof t);
        mission_story_prize(&c, 1, &t);
        CHECK(t.prize_gear == deck && t.prize_sold == i);
        CHECK(c.stash[0] == deck && t.bonus == (i ? hub_sell_price(deck) : 0));
    }

    /* Trauma kits, chips, AUTORUN.SH and the other perks. */
    crew(&c, 3, 3, 0, 9);
    c.items[ITEM_TRAUMA_KIT] = 1;
    memset(&t, 0, sizeof t);
    mission_story_prize(&c, 3, &t);
    CHECK(t.prize_kits == 2 && c.items[ITEM_TRAUMA_KIT] == 3);
    c.items[ITEM_TRAUMA_KIT] = HUB_ITEM_MAX;
    mission_story_prize(&c, 3, &t);
    CHECK(c.items[ITEM_TRAUMA_KIT] == HUB_ITEM_MAX);
    memset(&t, 0, sizeof t);
    mission_story_prize(&c, 4, &t);
    CHECK(t.prize_rom == ROM_SID_ZERO_COOL && !t.prize_perk);
    memset(&t, 0, sizeof t);
    mission_story_prize(&c, 6, &t);
    CHECK(t.prize_rom == ROM_SID_GHOST_DUB);
    memset(&t, 0, sizeof t);
    mission_story_prize(&c, 7, &t);
    CHECK(t.prize_autorun == 3 && c.deck.autorun_tier == 3);
    memset(&t, 0, sizeof t);
    mission_story_prize(&c, 8, &t);
    CHECK(t.prize_perk == PERK_ZERO_CACHE && c.perks == PERK_ZERO_CACHE);

    /* Zera's care halves the doctor's bill, the night it is earned too. */
    for (i = 0; i < 2; ++i) {
        uint32_t full = 0;

        crew(&c, 3, 3, 0, 9);
        c.nuyen = 20000;
        take_story(&c, 2, i ? 2 : 0);
        mission_start(&m, &c);
        mission_scout(&m, &c, 0);
        m.phase = MIS_WON;
        c.squad[1].hp = 0;
        mission_settle(&m, &c, &t);
        full = 350u + 3u * 120u;
        full -= full / 4;                /* and her own patients pay less */
        CHECK(t.downs == 1 && t.medivac == (i ? full / 2 : full));
        CHECK(t.prize_perk == (i ? PERK_TRAUMA_CARE : 0));
    }

    /* A save from the five-act story may still have free care. */
    c.perks = PERK_FREE_CARE;
    ledger(&c, &t, 0, LOOT_NUYEN, 0);
    CHECK(t.free_care && !t.medivac);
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

static int story_rate(uint8_t arc, uint8_t part, uint8_t level)
{
    static Campaign c;
    static Mission m;
    int i, wins = 0;

    for (i = 0; i < TRIES; ++i) {
        crew(&c, level, level, 1, (uint16_t)(i * 7 + 1));
        take_story(&c, arc, part);
        wins += run(&m, &c, 1);
    }
    return wins * 100 / TRIES;
}

/* The warning on a job must keep up with the fighting: what it calls too hard
 * is seldom won, and what it says nothing about seldom lost. */
static void test_risk(void)
{
    static Campaign c;
    static Mission m;
    int level, tier, n, sec, diff, day_one, i, wins, seen[3] = { 0, 0, 0 };
    uint8_t risk = RISK_NONE;

    for (day_one = 0; day_one < 2; ++day_one) {
        for (i = 0; i < 4 * 3 * 10 * DIFF_COUNT; ++i) {
            int g, s;

            n = 1 + i % 4;
            level = day_one ? 1 : 1 + 2 * (i / 4 % 3);
            tier = level;
            sec = 1 + i / 12 % 10;
            diff = i / 120;
            if (day_one && (i / 4 % 3 || sec > 3)) {
                continue;
            }
            wins = 0;
            for (g = 0; g < 100; ++g) {
                uint16_t seed = (uint16_t)(g * 31 + 5);

                if (day_one) {
                    rookies(&c, (uint8_t)n, (uint16_t)(g * 7 + 1));
                } else {
                    crew(&c, (uint8_t)level, (uint8_t)tier, 1,
                         (uint16_t)(g * 7 + 1));
                    for (s = n; s < CAM_SQUAD_MAX; ++s) {
                        c.squad[s].level = 0;
                    }
                }
                c.difficulty = (uint8_t)diff;
                /* It is about the crew: a Sys-Op has a line of its own. */
                while (mission_sysop(0, (uint8_t)sec, seed, 0, 0)) {
                    seed += 7;
                }
                take(&c, (uint8_t)(sec <= 3 ? 0 : sec <= 5 ? 1
                                   : sec <= 7 ? 2 : 3),
                     (uint8_t)sec, seed);
                risk = hub_risk(&c, (uint8_t)sec, 0);
                wins += run(&m, &c, 1);
            }
            ++seen[risk];
            /* Too hard is no better than a coin, out of a hundred. */
            if ((risk == RISK_TOO_HARD && wins > 55) ||
                (risk == RISK_NONE && wins < 60)) {
                printf("risk %u, but %d%% won: %d of level %d, SEC %d, "
                       "difficulty %d\n", risk, wins, n, level, sec, diff);
                CHECK(!"the warning is out of step with the fighting");
            }
        }
    }
    CHECK(seen[RISK_NONE] && seen[RISK_RISKY] && seen[RISK_TOO_HARD]);

    /* The one that matters most: a new crew offered SEC 3 on day one. */
    rookies(&c, 4, 1);
    CHECK(hub_risk(&c, 1, 0) == RISK_NONE && hub_risk(&c, 2, 0) == RISK_NONE);
    CHECK(hub_risk(&c, 3, 0) == RISK_TOO_HARD);
    rookies(&c, 0, 1);
    CHECK(hub_risk(&c, 1, 0) == RISK_TOO_HARD);
    /* No story mission is called too hard for an on-level crew. */
    for (i = 0; i < CAM_ARCS; ++i) {
        for (n = 0; n < STORY_ARCS[i].parts; ++n) {
            sec = story_mission((uint8_t)(i + 1), (uint8_t)n)->sec;
            crew(&c, (uint8_t)((sec + 1) / 2), (uint8_t)((sec + 1) / 2), 1, 1);
            CHECK(hub_risk(&c, (uint8_t)sec, (uint8_t)(i + 1)) !=
                  RISK_TOO_HARD);
        }
    }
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

/* What it is worth to run the crew yourself. */
static void print_led(int only)
{
    static const char *const how[3] = { "on their own", "asked to decide",
                                        "given plain orders" };
    static const char *const diff[DIFF_COUNT] = {
        "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
    };
    uint8_t d, sec;

    printf("\nWho runs the crew, on level, SEC 1 to 10\n");
    for (d = 0; d < DIFF_COUNT; ++d) {
        if (only >= 0 && d != only) {
            continue;
        }
        for (lead = ALONE; lead <= LED; ++lead) {
            printf("%-15s %-19s", lead ? "" : diff[d], how[lead]);
            for (sec = 1; sec <= 10; ++sec) {
                printf(" %3d", rate_at(sec, 0, d));
            }
            printf("\n");
        }
    }
    lead = ALONE;
}

#ifdef MIS_GHOSTS
/* What the numbers on the ghosts are for: with a deck to match, beating one
 * takes about as long as the room does, and losing is a risk and not a habit,
 * with jolts or with duels. */
static void test_ghost_odds(void)
{
    static Campaign c;
    static Mission m;
    uint8_t sec, kind;

    for (kind = SHY; kind <= DUELLIST; ++kind) {
        long turns = 0, rooms = 0, lost = 0;

        manner = kind;
        for (sec = MIS_SYSOP_SEC; sec <= 10; ++sec) {
            uint16_t seed = 5;
            int i;

            memset(&spook, 0, sizeof spook);
            for (i = 0; i < 300; ++i, seed += 31) {
                while (!mission_sysop(2, sec, seed, 0, 0)) {
                    seed += 7;
                }
                crew(&c, on_level(sec), on_level(sec), 1,
                     (uint16_t)(i * 7 + 1));
                take(&c, 2, sec, seed);
                run(&m, &c, 1);
            }
            turns += spook.turns;
            rooms += spook.rooms;
            lost += spook.lost;
        }
#ifdef MIS_POD                           /* to be balanced when it is all in */
        CHECK(rooms && turns < rooms * 8);
        CHECK(lost && lost * 100 < rooms * 30);
#else
        CHECK(rooms && turns < rooms * 7);
        CHECK(lost * 100 > rooms * 4 && lost * 100 < rooms * 30);
#endif
    }
    manner = MIXED;
}
#endif

/* Jobs with a Sys-Op in them, on level, and how it goes with them. */
static void print_sysops(void)
{
    static Campaign c;
    static Mission m;
    uint8_t sec, kind;

#ifdef MIS_GHOSTS
    static const char *const how[3] = { "a bit of both", "never a duel",
                                        "always a duel" };

    for (kind = MIXED; kind <= DUELLIST; ++kind) {
        manner = kind;
        printf("\nSys-Op jobs, %s\n", how[kind]);
#else
    for (kind = 0; kind < 1; ++kind) {
        printf("\nSys-Op jobs\n");
#endif
        printf("SEC  won  locked out  turns of it  theirs, a room\n");
        for (sec = MIS_SYSOP_SEC; sec <= 10; ++sec) {
            uint8_t corp = (uint8_t)(sec <= 5 ? 1 : sec <= 7 ? 2 : 3);
            uint16_t seed = 5;
            int i, wins = 0, locked = 0;

#ifdef MIS_GHOSTS
            memset(&spook, 0, sizeof spook);
#endif
            for (i = 0; i < TRIES; ++i, seed += 31) {
                while (!mission_sysop(corp, sec, seed, 0, 0)) {
                    seed += 7;
                }
                crew(&c, on_level(sec), on_level(sec), 1,
                     (uint16_t)(i * 7 + 1));
                take(&c, corp, sec, seed);
                wins += run(&m, &c, 1);
                locked += mission_locked_out(&m);
            }
            printf("%3u  %3d  %3d", sec, wins * 100 / TRIES,
                   locked * 100 / TRIES);
#ifdef MIS_GHOSTS
            {
                long n = spook.rooms ? spook.rooms : 1;

                printf("  %3ld won on    %5.1f        strikes %.1f, undone %.1f, set "
                       "off %.2f, asked %.2f",
                       spook.lost ? spook.held * 100 / spook.lost : 0,
                       (double)spook.turns / n,
                       (double)spook.struck / n, (double)spook.undone / n,
                       (double)spook.tampered / n,
                       (double)(spook.dares + spook.refused) / n);
#ifdef MIS_POD
                printf("\n      to the crew %ld%%, %.1f off at the pod, "
                       "melted %.2f, hacks %.1f, back in %ld%%",
                       spook.broken * 100 / n, (double)spook.pod / n,
                       (double)spook.melted / n, (double)spook.hacked / n,
                       spook.back * 100 / n);
#endif
            }
#endif
            printf("\n");
        }
    }
#ifdef MIS_GHOSTS
    manner = MIXED;
#endif
}

#ifdef MIS_POD
/* What each Sys-Op's own equipment does to a job, next to the same one without
 * it. */
static void print_gear(int only)
{
    static const char *const who[DS_COUNT] = {
        "bulwark", "strobe", "hive", "auditor", "archit."
    };
    static const uint8_t diff[3] = {
        DIFF_NORMAL, DIFF_HARD, DIFF_CYBERPSYCHOSIS
    };
    static const char *const name[3] = { "normal", "hard", "cyber" };
    static Campaign c;
    static Mission m;
    uint8_t corp, d, sec;

    printf("\nIn the room with them, with and without what they have there\n");
    printf("sys-op  level   SEC  won       locked out  turns       "
           "downs     used  hurt  kept\n");
    for (corp = 0; corp < DS_COUNT; ++corp) {
        if (only >= 0 && corp != only) {
            continue;
        }
        for (d = 0; d < 3; ++d) {
            for (sec = corp == DS_ARCHITECT ? 10 : MIS_SYSOP_SEC; sec <= 10;
                 sec += 2) {
                int won[2], out[2], turns[2], downs[2];
                double used = 0, hurt = 0, answered = 0, kept = 0;

                for (unarmed = 0; unarmed < 2; ++unarmed) {
                    uint16_t seed = 5;
                    int i;
                    long n;

                    memset(&spook, 0, sizeof spook);
                    won[unarmed] = out[unarmed] = 0;
                    for (i = 0; i < 600; ++i, seed += 31) {
                        while (corp != DS_ARCHITECT &&
                               !mission_sysop(corp, sec, seed, 0, 0)) {
                            seed += 7;
                        }
                        crew(&c, on_level(sec), on_level(sec), 1,
                             (uint16_t)(i * 7 + 1));
                        c.difficulty = diff[d];
                        if (corp == DS_ARCHITECT) {      /* the finale */
                            take_story(&c, CAM_ARCS, 0);
                            c.job.seed = seed;
                        } else {
                            take(&c, corp, sec, seed);
                        }
                        won[unarmed] += run(&m, &c, 1);
                        out[unarmed] += mission_locked_out(&m) != 0;
                    }
                    n = spook.rooms ? spook.rooms : 1;
                    turns[unarmed] = (int)(spook.turns * 10 / n);
                    downs[unarmed] = (int)(spook.downs * 100 / n);
                    if (!unarmed) {
                        printf("%-7s %-7s %3u  ", who[corp], name[d], sec);
                        kept = (double)spook.blocked / n;
                        used = (double)spook.gear / n;
                        hurt = (double)(spook.choke + spook.drones) / n;
                        answered = (double)spook.countered / n;
                    }
                }
                printf("%3d %3d    %3d %3d    %4.1f %4.1f  %.2f %.2f  "
                       "%.2f  %.1f  %.1f  answered %.2f\n",
                       won[0] / 6, won[1] / 6, out[0] / 6, out[1] / 6,
                       turns[0] / 10.0, turns[1] / 10.0, downs[0] / 100.0,
                       downs[1] / 100.0, used, hurt, kept, answered);
            }
        }
    }
    unarmed = 0;
}
#endif

#ifdef CAM_POCKETS
/* What to wear: on-level crews, all four dressed alike, in the best armor that
 * leaves room for what is in their pockets. Only one of them has a charge, as
 * a pod takes only one. Ordinary jobs, then each corp's with its Sys-Op. */
static void print_pockets(uint8_t sec, uint8_t difficulty)
{
    static const struct { const char *what; uint8_t a, b; } wear[] = {
        { "nothing", 0, 0 },
        { "mask", PG_GEAR(GEAR_POCKET, POCKET_MASK, 0), 0 },
        { "visor", PG_GEAR(GEAR_POCKET, POCKET_VISOR, 0), 0 },
        { "jammer", PG_GEAR(GEAR_POCKET, POCKET_JAMMER, 0), 0 },
        { "tap", PG_GEAR(GEAR_POCKET, POCKET_TAP, 0), 0 },
        { "charge", PG_GEAR(GEAR_POCKET, POCKET_CHARGE, 0), 0 },
        { "visor, tap", PG_GEAR(GEAR_POCKET, POCKET_VISOR, 0),
          PG_GEAR(GEAR_POCKET, POCKET_TAP, 0) },
        { "jammer, tap", PG_GEAR(GEAR_POCKET, POCKET_JAMMER, 0),
          PG_GEAR(GEAR_POCKET, POCKET_TAP, 0) },
        { "hawk", PG_GEAR(GEAR_PROTO, PROTO_HAWK, 0), 0 },
        { "all four", PG_GEAR(GEAR_PROTO, PROTO_DEADZONE, 0),
          PG_GEAR(GEAR_PROTO, PROTO_HAWK, 0) }
    };
    static Campaign c;
    static Mission m;
    uint8_t w, job, s, armor;

    printf("\nSEC %u, %s: armor, then jobs won\n"
           "%-12s  armor  plain  bulwark  strobe  hive  auditor\n", sec,
           difficulty == DIFF_HARD ? "hard" : "cyberpsychosis", "wearing");
    for (w = 0; w < sizeof wear / sizeof wear[0]; ++w) {
        armor = (uint8_t)(CAM_CARRY - campaign_weight(wear[w].a) -
                          campaign_weight(wear[w].b));
        if (armor > on_level(sec)) {
            armor = on_level(sec);
        }
        printf("%-12s    %u  ", wear[w].what, armor);
        for (job = 0; job < 5; ++job) {
            uint16_t seed = 5;
            int i, won = 0;

            for (i = 0; i < 400; ++i, seed += 31) {
                uint8_t corp = (uint8_t)(job ? job - 1 : i % CORP_COUNT);

                while (!mission_sysop(corp, sec, seed, 0, 0) != !job) {
                    seed += 7;
                }
                crew(&c, on_level(sec), on_level(sec), 1,
                     (uint16_t)(i * 7 + 1));
                for (s = 0; s < (wear[w].a == POCKET(POCKET_CHARGE)
                                     ? 1 : CAM_SQUAD_MAX); ++s) {
                    c.squad[s].armor = PG_GEAR(GEAR_ARMOR, armor,
                                               BJ_COND_MINT);
                    c.squad[s].pocket[0] = wear[w].a;
                    c.squad[s].pocket[1] = wear[w].b;
                }
                c.difficulty = difficulty;
                take(&c, corp, sec, seed);
                won += run(&m, &c, 1);
            }
            printf("  %5d", won / 4);
        }
        printf("\n");
    }
}
#endif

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
    printf("\nDay one (FAIR starter kit, T1 deck, rookie driver)\n");
    for (sec = 1; sec <= 3; ++sec) {
        printf("SEC %u: two hires %d%%, three %d%%, four %d%%, "
               "four blind %d%%\n", sec, rookie_rate(2, sec, 1),
               rookie_rate(3, sec, 1), rookie_rate(4, sec, 1),
               rookie_rate(4, sec, 0));
    }
    printf("\nStory missions, on-level crew with kit\n");
    for (act = 1; act <= CAM_ARCS; ++act) {
        for (part = 0; part < STORY_ARCS[act - 1].parts; ++part) {
            const StoryMission *job = story_mission(act, part);
            uint8_t level = on_level(job->sec);

            printf("%-18s SEC %2u (L%u): %d%%\n", job->title, job->sec, level,
                   story_rate(act, part, level));
        }
    }
}

/* Every place, fought on level at every SEC against every corp, and in the
 * story parts, on the hardest setting so they can be told apart. Server rooms
 * and vaults are always a job's last room. */
static void print_places(void)
{
    static Campaign c;
    static Mission m;
    uint8_t sec, corp, act, part, p;
    long all = 0;
    int i;

    memset(by_place, 0, sizeof by_place);
    for (sec = 1; sec <= 10; ++sec) {
        for (corp = 0; corp < CORP_COUNT; ++corp) {
            for (i = 0; i < TRIES / 4; ++i) {
                crew(&c, on_level(sec), on_level(sec), 1,
                     (uint16_t)(i * 7 + 1));
                c.difficulty = DIFF_CYBERPSYCHOSIS;
                take(&c, corp, sec, (uint16_t)(i * 31 + 5));
                run(&m, &c, 1);
            }
        }
    }
    for (act = 1; act <= CAM_ARCS; ++act) {
        for (part = 0; part < STORY_ARCS[act - 1].parts; ++part) {
            uint8_t level = on_level(story_mission(act, part)->sec);

            for (i = 0; i < TRIES / 4; ++i) {
                crew(&c, level, level, 1, (uint16_t)(i * 7 + 1));
                c.difficulty = DIFF_CYBERPSYCHOSIS;
                take_story(&c, act, part);
                run(&m, &c, 1);
            }
        }
    }
    for (p = 0; p < PLACE_COUNT; ++p) {
        all += by_place[p].rooms;
    }
    printf("\nBy place, CYBERPSYCHOSIS, every SEC and the story\n");
    printf("place          of rooms  cleared  turns  downs\n");
    for (p = 0; p < PLACE_COUNT; ++p) {
        long n = by_place[p].rooms ? by_place[p].rooms : 1;

        printf("%-14s %6.1f%%  %6.1f%%  %5.1f  %5.2f\n", place_name[p],
               100.0 * by_place[p].rooms / (all ? all : 1),
               100.0 * by_place[p].cleared / n,
               (double)by_place[p].turns / n,
               (double)by_place[p].downs / n);
    }
}

/* Every kind of place turns up in the ordinary jobs, not just in the story. */
static void test_places(void)
{
    static Campaign c;
    static Mission m;
    unsigned seen[PLACE_COUNT] = { 0 };
    uint16_t seed;
    uint8_t corp, sec, room, p;

    for (corp = 0; corp < CORP_COUNT; ++corp) {
        for (sec = 1; sec <= 10; ++sec) {
            for (seed = 1; seed <= 200; ++seed) {
                crew(&c, 3, 3, 0, seed);
                take(&c, corp, sec, (uint16_t)(seed * 31));
                mission_start(&m, &c);
                for (room = 0; room < m.def.room_count; ++room) {
                    p = mission_place_at(&m, room);
                    CHECK(p < PLACE_COUNT);
                    ++seen[p % PLACE_COUNT];
                }
            }
        }
    }
    for (p = 0; p < PLACE_COUNT; ++p) {
        if (!seen[p]) {
            printf("no job ever goes to a %s\n", place_name[p]);
            ++failures;
        }
    }
}

/* Every place has ground both sides can stand on and reach each other over. */
static void test_ground(void)
{
    static const uint8_t crew[4] = {
        FIELD_CELL(1, 1), FIELD_CELL(1, 3), FIELD_CELL(0, 0),
        FIELD_CELL(0, 4)
    };
    static const uint8_t foe[4] = {
        FIELD_CELL(9, 1), FIELD_CELL(10, 2), FIELD_CELL(9, 3),
        FIELD_CELL(11, 4)
    };
    static const uint8_t spare[4] = {
        FIELD_CELL(0, 2), MIS_TURRET_CELL, MIS_CONSOLE_CELL, MIS_VAULT_CELL
    };
    uint8_t ground[FIELD_CELLS], taken[FIELD_CELLS];
    uint8_t place, flip, i, at, step;

    for (place = 0; place < PLACE_COUNT; ++place) {
        for (flip = 0; flip < 2; ++flip) {
            field_load(ground, place, flip);
            for (i = 0; i < 4; ++i) {
                CHECK(ground[crew[i]] < CELL_WALL);
                CHECK(ground[foe[i]] < CELL_WALL);
                CHECK(ground[spare[i]] < CELL_WALL);
            }
            /* a walk from each of the crew to each of the defenders */
            memset(taken, 0, sizeof taken);
            for (i = 0; i < 16; ++i) {
                at = crew[i / 4];
                for (step = 0; step < FIELD_CELLS; ++step) {
                    at = field_toward(ground, taken, at, foe[i % 4], 1, 1);
                }
                CHECK(field_dist(at, foe[i % 4]) < 2);
            }
        }
    }

    /* A tall thing blocks sight; a low one only protects. */
    field_load(ground, PLACE_ALLEY, 0);
    memset(ground, CELL_FLOOR, sizeof ground);
    ground[FIELD_CELL(5, 2)] = CELL_WALL;
    CHECK(!field_sees(ground, FIELD_CELL(1, 2), FIELD_CELL(9, 2)));
    CHECK(field_sees(ground, FIELD_CELL(1, 1), FIELD_CELL(9, 1)));
    ground[FIELD_CELL(5, 2)] = CELL_COVER;
    CHECK(field_sees(ground, FIELD_CELL(1, 2), FIELD_CELL(9, 2)));
    ground[FIELD_CELL(8, 2)] = CELL_COVER;
    CHECK(field_cover(ground, FIELD_CELL(9, 2), FIELD_CELL(1, 2)) ==
          FIELD_CELL(8, 2));
    /* from the other side it is no use, nor up close */
    CHECK(field_cover(ground, FIELD_CELL(9, 2), FIELD_CELL(11, 2)) ==
          FIELD_NONE);
    CHECK(field_cover(ground, FIELD_CELL(9, 2), FIELD_CELL(9, 3)) ==
          FIELD_NONE);
}

/* A fight moves people about and wears the cover down. */
static void test_moving(void)
{
    static Campaign c;
    static Mission m;
    uint16_t seed;
    uint8_t i, turn, k;
    unsigned moves = 0, chips = 0;

    for (seed = 1; seed < 40; ++seed) {
        campaign_new(&c, "MOVER", BJ_SKILL_CARRIER_STAB, DIFF_EASY, seed);
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            c.squad[i].level = 3;
            snprintf(c.squad[i].name, sizeof c.squad[i].name, "M%u", i);
        }
        c.job.active = 1;
        c.job.corp = (uint8_t)(seed % CORP_COUNT);
        c.job.sec = 4;
        c.job.seed = seed;
        mission_start(&m, &c);
        mission_scout(&m, &c, 0);
        for (turn = 0; turn < 20 && m.phase == MIS_COMBAT; ++turn) {
            mission_turn(&m, &c, DO_WATCH);
            for (k = 0; k < m.events; ++k) {
                moves += m.event[k].type == EV_MOVE;
                chips += m.event[k].type == EV_COVER;
            }
            /* nobody inside a wall or on top of somebody else */
            for (i = 0; i < MIS_FOES; ++i) {
                uint8_t j, at = m.at[MIS_BODY_FOE + i];

                if (!m.foe[i].hp) {
                    continue;
                }
                CHECK(at < FIELD_CELLS && m.ground[at] < CELL_WALL);
                for (j = 0; j < CAM_SQUAD_MAX; ++j) {
                    CHECK(!c.squad[j].hp || m.at[j] != at);
                }
                for (j = 0; j < i; ++j) {
                    CHECK(!m.foe[j].hp || m.at[MIS_BODY_FOE + j] != at);
                }
            }
        }
    }
    CHECK(moves > 200);
    CHECK(chips > 10);
}

/* A bare floor with one defender on it, for trying a rule by itself. */
static void bare(Mission *m, Campaign *c, uint8_t arch, uint8_t cell)
{
    int i;

    mission_start(m, c);
    mission_scout(m, c, 0);
    memset(m->ground, CELL_FLOOR, sizeof m->ground);
    for (i = 0; i < MIS_FOES; ++i) {
        m->foe[i].hp = 0;
        m->foe[i].blinded = m->foe[i].frozen = 0;
    }
    m->foe[0].archetype = arch;
    m->foe[0].is_tech = 0;
    m->foe[0].armor = 0;
    m->foe[0].atk = 6;
    m->foe[0].dmg = 4;
    m->foe[0].hp = m->foe[0].max_hp = 250;
    m->turret_hp = m->turret_max = 0;
    m->at[MIS_BODY_FOE] = cell;
}

static int events_of(const Mission *m, uint8_t type, uint8_t a)
{
    int i, n = 0;

    for (i = 0; i < m->events; ++i) {
        n += m->event[i].type == type && m->event[i].a == a;
    }
    return n;
}

/* The odds on the menu are the odds on the dice. */
static int kinds_of(const Mission *m, uint8_t type);

static void check_odds(Mission *m, Campaign *c, uint8_t seat, uint8_t target)
{
    Mission was = *m;
    uint8_t dmg, pct = mission_shot(m, c, seat, target, &dmg);
    int i, k, hits = 0, plain = 0;

    for (i = 0; i < 4000; ++i) {
        *m = was;
        m->rng = (uint16_t)(i * 16 + 1);
        mission_open_turn(m, c, DO_WATCH);
        CHECK(mission_order(m, c, seat, ORD_SHOOT, target));
        for (k = 0; k < m->events; ++k) {
            const MisEvent *e = &m->event[k];

            if ((e->type == EV_SHOT || e->type == EV_SHOT_TURRET) &&
                (target == MIS_TGT_TURRET || e->b == target)) {
                ++hits;
                plain += e->v == dmg;
            }
        }
    }
    hits = hits * 100 / 4000;
    if (hits > pct + 3 || hits < pct - 3) {
        printf("the menu says %u%%, the dice %d%%\n", pct, hits);
        CHECK(!"odds");
    }
    CHECK(plain > 0);
    *m = was;
}

/* The crew, told what to do. */
static void test_orders(void)
{
    static Campaign c;
    static Mission m;
    uint8_t steps[FIELD_CELLS], cell, dmg, i;
    uint16_t caught;

    crew(&c, 3, 3, 0, 14);
    take(&c, CORP_KUROGANE, 3, 104);
    bare(&m, &c, 0, FIELD_CELL(9, 2));
    m.foe[0].blinded = m.foe[0].frozen = 0;
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(1, i);
    }

    /* nothing doing until a turn is open */
    CHECK(!mission_order(&m, &c, 0, ORD_SHOOT, 0));
    CHECK(!m.events && mission_can_order(&m, &c, 0, ORD_MOVE));
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(m.open && m.turn == 1);
    mission_open_turn(&m, &c, DO_WATCH);             /* only once */
    CHECK(m.turn == 1);

    /* moving: two steps, not onto anybody, and once */
    mission_reach(&m, &c, 0, steps);
    CHECK(steps[FIELD_CELL(1, 0)] == 0 && steps[FIELD_CELL(3, 0)] == 2);
    CHECK(steps[FIELD_CELL(4, 0)] == FIELD_NONE);
    CHECK(steps[FIELD_CELL(1, 1)] == FIELD_NONE);
    CHECK(!mission_order(&m, &c, 0, ORD_MOVE, FIELD_CELL(4, 0)));
    CHECK(!mission_order(&m, &c, 0, ORD_MOVE, FIELD_CELL(1, 1)));
    CHECK(!mission_order(&m, &c, 0, ORD_MOVE, 200));
    CHECK(mission_order(&m, &c, 0, ORD_MOVE, FIELD_CELL(3, 0)));
    CHECK(m.at[0] == FIELD_CELL(3, 0) && events_of(&m, EV_MOVE, 0) == 1);
    CHECK(!mission_can_order(&m, &c, 0, ORD_MOVE));
    CHECK(!mission_order(&m, &c, 0, ORD_MOVE, FIELD_CELL(2, 0)));

    /* and then one thing more */
    CHECK(mission_can_order(&m, &c, 0, ORD_SHOOT));
    CHECK(!mission_order(&m, &c, 0, ORD_SHOOT, 1));       /* nobody there  */
    CHECK(!mission_order(&m, &c, 0, ORD_SHOOT, MIS_TGT_TURRET));
    CHECK(mission_order(&m, &c, 0, ORD_SHOOT, 0));
    CHECK(events_of(&m, EV_SHOT, 0) + events_of(&m, EV_MISS, 0) >= 1);
    CHECK(!mission_order(&m, &c, 0, ORD_SHOOT, 0));
    CHECK(!mission_can_order(&m, &c, 0, ORD_DECIDE));

    /* told to keep down, they do, and take it up again the next turn */
    CHECK(mission_order(&m, &c, 1, ORD_KEEP_DOWN, 0));
    CHECK(m.hiding == 2 && events_of(&m, EV_DOWN, 1) == 1);

    /* a throw needs something to throw, and somewhere in reach and sight */
    CHECK(!mission_can_order(&m, &c, 2, ORD_FRAG));
    c.items[ITEM_FRAG] = c.items[ITEM_EMP] = 3;
    m.frags = 0;
    CHECK(mission_can_order(&m, &c, 2, ORD_FRAG));
    CHECK(mission_can_throw(&m, 2, FIELD_CELL(6, 2)));
    CHECK(!mission_can_throw(&m, 2, FIELD_CELL(7, 2)));
    m.ground[FIELD_CELL(3, 2)] = CELL_WALL;
    CHECK(!mission_can_throw(&m, 2, FIELD_CELL(5, 2)));
    CHECK(!mission_order(&m, &c, 2, ORD_FRAG, FIELD_CELL(5, 2)));
    m.ground[FIELD_CELL(3, 2)] = CELL_FLOOR;

    /* it hurts what is beside it, whoever that is, and nobody else */
    m.foe[1] = m.foe[2] = m.foe[0];
    m.foe[1].is_tech = 1;
    m.foe[1].armor = 3;
    m.at[MIS_BODY_FOE] = FIELD_CELL(5, 2);
    m.at[MIS_BODY_FOE + 1] = FIELD_CELL(6, 1);
    m.at[MIS_BODY_FOE + 2] = FIELD_CELL(7, 2);
    m.at[0] = FIELD_CELL(4, 3);
    m.ground[FIELD_CELL(5, 1)] = CELL_COVER + 1;
    caught = mission_caught(&m, &c, ORD_FRAG, FIELD_CELL(5, 2));
    CHECK(caught == (1u | 1u << MIS_BODY_FOE | 1u << (MIS_BODY_FOE + 1)));
    CHECK(mission_caught(&m, &c, ORD_EMP, FIELD_CELL(5, 2)) ==
          1u << (MIS_BODY_FOE + 1));
    cell = mission_best_throw(&m, &c, 2, ORD_FRAG);
    CHECK(cell != MIS_NONE);
    CHECK(!(mission_caught(&m, &c, ORD_FRAG, cell) & 0x1F));
    i = c.squad[0].hp;
    dmg = m.foe[0].hp;
    CHECK(mission_order(&m, &c, 2, ORD_FRAG, FIELD_CELL(5, 2)));
    CHECK(c.items[ITEM_FRAG] == 2 && events_of(&m, EV_THROW, 2) == 1);
    CHECK(c.squad[0].hp < i && m.foe[0].hp < dmg);
    CHECK(m.foe[1].armor == 1 && m.foe[2].hp == dmg);
    CHECK(m.ground[FIELD_CELL(5, 1)] == CELL_COVER);
    CHECK(events_of(&m, EV_BLAST, 0) == 1);

    /* an EMP stops machines, and is nothing to the crew */
    i = c.squad[0].hp;
    dmg = m.foe[0].hp;
    CHECK(mission_order(&m, &c, 3, ORD_EMP, FIELD_CELL(5, 2)));
    CHECK(c.items[ITEM_EMP] == 2 && m.foe[1].frozen == 2);
    CHECK(c.squad[0].hp == i && m.foe[0].hp == dmg);

    /* the others get theirs, once everybody has had a go */
    mission_close_turn(&m, &c);
    CHECK(!m.open);
    CHECK(events_of(&m, EV_FOE_HIT, 0) + events_of(&m, EV_FOE_MISS, 0) == 1);
    CHECK(!events_of(&m, EV_SHOT, 0) && !events_of(&m, EV_SHOT, 1));
    mission_open_turn(&m, &c, DO_WATCH);
    CHECK(m.turn == 2 && !m.hiding && !m.moved && !m.acted);

    /* whoever gets no orders looks after themselves */
    CHECK(mission_order(&m, &c, 0, ORD_KEEP_DOWN, 0));
    mission_close_turn(&m, &c);
    CHECK(!events_of(&m, EV_SHOT, 0) && !events_of(&m, EV_MISS, 0));
    for (i = 1; i < 4; ++i) {
        CHECK(events_of(&m, EV_SHOT, i) + events_of(&m, EV_MISS, i) +
              events_of(&m, EV_THROW, i) + events_of(&m, EV_HIDE, i) >= 1);
    }

    /* pulling out in the middle of a turn */
    mission_open_turn(&m, &c, DO_WATCH);
    mission_turn(&m, &c, DO_ABORT);
    CHECK(!m.open && m.phase == MIS_LOST);
    CHECK(!mission_can_order(&m, &c, 0, ORD_DECIDE));

    /* the odds, in the open, behind something, and on a turret */
    crew(&c, 3, 3, 0, 14);
    take(&c, CORP_KUROGANE, 5, 104);
    bare(&m, &c, 0, FIELD_CELL(9, 2));
    m.cyber[0] = m.cyber[1] = m.cyber[2] = m.cyber[3] = 0;
    m.foe[0].armor = 3;
    check_odds(&m, &c, 0, 0);
    m.ground[FIELD_CELL(8, 1)] = m.ground[FIELD_CELL(8, 2)] = CELL_COVER + 2;
    m.ground[FIELD_CELL(8, 3)] = CELL_COVER + 2;
    check_odds(&m, &c, 1, 0);
    m.turret_hp = m.turret_max = 250;
    check_odds(&m, &c, 1, MIS_TGT_TURRET);
    c.squad[0].weapon = PG_GEAR(GEAR_WEAPON, 3, BJ_COND_JUNK);
    check_odds(&m, &c, 0, 0);
}

#define RIG(cell) ((uint8_t)(MIS_TGT_RIG + (cell)))
#define BIT(body) (1u << (body))

/* Drums, junction boxes and coolant pipes: what they do, to whom, what sets
 * them off, and who thinks of it. */
static void test_rigs(void)
{
    static Campaign c;
    static Mission m;
    const uint8_t foe = MIS_BODY_FOE;
    uint8_t i, hp, dmg, pct, kind, place, k, rigs;
    int n, hits, tech, seen[3] = { 0, 0, 0 };
    uint16_t seed;

    crew(&c, 3, 3, 0, 14);
    c.trace = 0;
    take(&c, CORP_KUROGANE, 3, 104);
    bare(&m, &c, 0, FIELD_CELL(8, 2));
    for (i = 0; i < 4; ++i) {
        m.at[i] = FIELD_CELL(1, i);
        m.cyber[i] = 0;
    }
    m.hearts = 0;
    m.foe[1] = m.foe[0];                     /* a guard and a machine */
    m.foe[1].is_tech = 1;
    m.foe[1].armor = 3;
    m.at[foe] = FIELD_CELL(7, 1);
    m.at[foe + 1] = FIELD_CELL(8, 2);

    /* who is caught: by a drum anyone beside it, by a short the machines two
     * away, in a cloud whoever can see */
    m.ground[FIELD_CELL(7, 2)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    CHECK(mission_caught(&m, &c, ORD_SHOOT, FIELD_CELL(7, 2)) ==
          (BIT(foe) | BIT(foe + 1)));
    m.at[1] = FIELD_CELL(6, 3);
    CHECK(mission_caught(&m, &c, ORD_SHOOT, FIELD_CELL(7, 2)) ==
          (2u | BIT(foe) | BIT(foe + 1)));
    m.ground[FIELD_CELL(7, 2)] = CELL_RIGGED(RIG_POWER, RIG_HITS);
    CHECK(mission_caught(&m, &c, ORD_SHOOT, FIELD_CELL(7, 2)) ==
          BIT(foe + 1));
    m.ground[FIELD_CELL(7, 2)] = CELL_RIGGED(RIG_COOLANT, RIG_HITS);
    CHECK(mission_caught(&m, &c, ORD_SHOOT, FIELD_CELL(7, 2)) ==
          (2u | BIT(foe) | BIT(foe + 1)));
    CHECK(mission_in_sight(&m, &c, 0, RIG(FIELD_CELL(7, 2))));

    /* one with nobody near it is no target, and nor is bare floor */
    m.ground[FIELD_CELL(4, 0)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    CHECK(!mission_in_sight(&m, &c, 0, RIG(FIELD_CELL(4, 0))));
    CHECK(!mission_in_sight(&m, &c, 0, RIG(FIELD_CELL(5, 2))));
    CHECK(!mission_order(&m, &c, 0, ORD_SHOOT, RIG(FIELD_CELL(4, 0))));
    /* until something it sets off has: then it is */
    m.ground[FIELD_CELL(5, 0)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    m.ground[FIELD_CELL(6, 1)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    CHECK(mission_in_sight(&m, &c, 0, RIG(FIELD_CELL(4, 0))));
    CHECK(mission_caught(&m, &c, ORD_SHOOT, FIELD_CELL(4, 0)) ==
          (2u | BIT(foe) | BIT(foe + 1)));
    /* and a frag beside the first of them does as much */
    CHECK(mission_caught(&m, &c, ORD_FRAG, FIELD_CELL(3, 0)) ==
          (2u | BIT(foe) | BIT(foe + 1)));
    CHECK(!mission_caught(&m, &c, ORD_EMP, FIELD_CELL(3, 0)));

    /* it happens as promised, all of it, and once to each */
    m.ground[FIELD_CELL(7, 2)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    m.ground[FIELD_CELL(8, 3)] = CELL_COVER + 2;
    m.foe[1].armor = 3;
    c.squad[1].hp = hp = 40;
    for (n = 0; n < 40 && m.ground[FIELD_CELL(4, 0)] >= CELL_RIG; ++n) {
        mission_open_turn(&m, &c, DO_WATCH);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, RIG(FIELD_CELL(4, 0))));
        if (m.ground[FIELD_CELL(4, 0)] >= CELL_RIG) {
            CHECK(m.events == 1 && !m.event[0].v);
            m.open = m.acted = 0;
        }
    }
    CHECK(m.events && m.event[0].type == EV_SHOT_RIG && m.event[0].v);
    CHECK(kinds_of(&m, EV_RIG) == 4 && kinds_of(&m, EV_BLAST) == 3);
    CHECK(m.foe[0].hp == 240 && m.foe[1].hp == 240 && m.foe[1].armor == 1);
    CHECK(c.squad[1].hp < hp && c.squad[1].hp >= hp - 10);
    CHECK(m.ground[FIELD_CELL(7, 2)] == CELL_FLOOR &&
          m.ground[FIELD_CELL(4, 0)] == CELL_FLOOR);
    CHECK(m.ground[FIELD_CELL(8, 3)] == CELL_COVER + 1);

    /* a short stops the machine, and a cloud spoils everybody's aim */
    m.ground[FIELD_CELL(6, 2)] = CELL_RIGGED(RIG_POWER, 0);
    m.ground[FIELD_CELL(7, 2)] = CELL_RIGGED(RIG_COOLANT, 0);
    m.acted = 0;
    c.items[ITEM_FRAG] = 1;
    m.frags = 0;
    CHECK(mission_order(&m, &c, 0, ORD_FRAG, FIELD_CELL(5, 0)) ||
          mission_order(&m, &c, 0, ORD_FRAG, FIELD_CELL(4, 0)));
    CHECK(m.foe[1].frozen == 2 && !m.foe[0].frozen);
    CHECK(m.foe[0].blinded == 2 && m.foe[1].blinded == 2);
    CHECK(m.fogged == 2 && m.foe[0].hp == 240);
    m.foe[0].blinded = 0;
    pct = mission_shot(&m, &c, 1, 0, &dmg);
    m.fogged = 0;
    CHECK(mission_shot(&m, &c, 1, 0, &dmg) > pct);
    m.fogged = 2;
    mission_close_turn(&m, &c);
    CHECK(!m.fogged);

    /* the odds are what they say */
    hits = 0;
    memset(m.ground, CELL_FLOOR, sizeof m.ground);
    c.squad[0].hp = 40;
    m.at[0] = FIELD_CELL(0, 0);
    for (i = 1; i < 4; ++i) {
        m.at[i] = FIELD_CELL(0, i);
    }
    m.at[foe] = FIELD_CELL(8, 2);
    m.fogged = 1;                            /* so that it is no certainty */
    pct = 0;
    for (n = 0; n < 4000; ++n) {
        m.ground[FIELD_CELL(8, 1)] = CELL_RIGGED(RIG_POWER, RIG_HITS);
        m.foe[1].hp = 250;
        m.at[foe + 1] = FIELD_CELL(9, 1);
        m.open = 1;
        m.acted = 0;
        pct = mission_shot(&m, &c, 0, RIG(FIELD_CELL(8, 1)), &dmg);
        CHECK(mission_order(&m, &c, 0, ORD_SHOOT, RIG(FIELD_CELL(8, 1))));
        hits += m.ground[FIELD_CELL(8, 1)] == CELL_FLOOR;
    }
    CHECK(pct >= 50 && hits > pct * 40 - 150 && hits < pct * 40 + 150);

    /* two of them beside a drum: that is what the crew shoots, and they ask
     * for it; but not with one of their own there */
    m.fogged = 0;
    m.foe[0].hp = m.foe[1].hp = 250;
    m.foe[1].frozen = 0;
    m.ground[FIELD_CELL(8, 1)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    CHECK(mission_best_shot(&m, &c, 0) == RIG(FIELD_CELL(8, 1)));
    mission_turn(&m, &c, DO_WATCH);
    CHECK(kinds_of(&m, EV_SHOT_RIG) >= 1);
    m.ground[FIELD_CELL(8, 1)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    m.at[foe] = FIELD_CELL(8, 2);
    m.at[foe + 1] = FIELD_CELL(9, 1);
    m.at[3] = FIELD_CELL(7, 1);
    CHECK(mission_best_shot(&m, &c, 0) != RIG(FIELD_CELL(8, 1)));

    /* and the defenders do as much to us */
    memset(m.ground, CELL_FLOOR, sizeof m.ground);
    m.phase = MIS_COMBAT;
    m.foe[1].hp = 0;
    m.foe[0].blinded = m.foe[0].frozen = 0;
    m.foe[0].atk = 20;
    for (i = 0; i < 4; ++i) {
        c.squad[i].hp = 60;
        m.at[i] = FIELD_CELL(1, i);
    }
    mission_open_turn(&m, &c, DO_WATCH);
    m.acted = 15;                            /* they stay where they are */
    m.ground[FIELD_CELL(2, 1)] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
    mission_close_turn(&m, &c);
    CHECK(events_of(&m, EV_SHOT_RIG, foe) == 1);
    if (m.event[m.events - 1].type == EV_BLAST) {
        CHECK(kinds_of(&m, EV_BLAST) == 3);
        CHECK(c.squad[0].hp < 60 && c.squad[1].hp < 60 &&
              c.squad[2].hp < 60 && c.squad[3].hp == 60);
    }

    /* strays: the first two only shake it */
    memset(m.ground, CELL_FLOOR, sizeof m.ground);
    m.foe[0].atk = 0;
    for (k = 0, n = 0; n < 4000 && k < 20; ++n) {
        uint8_t was, at = FIELD_CELL(2, 1);

        m.phase = MIS_COMBAT;
        m.foe[0].hp = 250;
        m.foe[0].blinded = 9;                /* and shoot at people */
        c.squad[0].level = c.squad[2].level = c.squad[3].level = 0;
        c.squad[1].hp = 200;
        m.at[1] = FIELD_CELL(1, 1);
        m.at[foe] = FIELD_CELL(8, 1);
        was = m.ground[at];
        if (was < CELL_RIG) {
            was = m.ground[at] = CELL_RIGGED(RIG_FUEL, RIG_HITS);
        }
        mission_open_turn(&m, &c, DO_WATCH);
        m.acted = 2;
        mission_close_turn(&m, &c);
        if (m.ground[at] != was) {
            CHECK(RIG_LEFT(was) == 2 ? m.ground[at] == was - 1
                                     : m.ground[at] == CELL_FLOOR);
            CHECK(kinds_of(&m, EV_RIG) == (RIG_LEFT(was) == 1));
            ++k;
        }
    }
    CHECK(k == 20);

    /* every kind of room has some, and only where they make sense */
    for (seed = 1; seed < 1500; ++seed) {
        crew(&c, 3, 3, 0, 14);
        take(&c, (uint8_t)(seed % CORP_COUNT), (uint8_t)(1 + seed % 10), seed);
        mission_start(&m, &c);
        mission_scout(&m, &c, 0);
        place = mission_place_at(&m, 0);
        rigs = 0;
        tech = m.turret_max != 0;
        for (i = 0; i < MIS_FOES; ++i) {
            tech |= m.foe[i].hp && m.foe[i].is_tech;
        }
        for (i = 0; i < FIELD_CELLS; ++i) {
            if (m.ground[i] >= CELL_RIG) {
                kind = RIG_KIND(m.ground[i]);
                CHECK(kind < 3 && RIG_LEFT(m.ground[i]) == RIG_HITS);
                CHECK(kind != RIG_POWER || tech);
                CHECK(i % FIELD_COLS > 2 || place == PLACE_GARAGE);
                ++seen[kind];
                ++rigs;
            }
        }
        CHECK(rigs && rigs <= (place == PLACE_GARAGE ? 10 : 5));
    }
    CHECK(seen[0] > 100 && seen[1] > 100 && seen[2] > 100);
}

/* Every kind of job runs to an end with somebody giving the orders, and it is
 * no worse an idea than leaving them to it. */
static void test_leading(void)
{
    static Campaign c;
    static Mission m;
    int i, k, wins[3] = { 0, 0, 0 };

    memset(&led, 0, sizeof led);
    for (lead = ALONE; lead <= LED; ++lead) {
        for (i = 0; i < 4000; ++i) {
            k = 1 + i % 5;
            crew(&c, (uint8_t)k, (uint8_t)k, (uint8_t)(i & 1), (uint16_t)i);
            c.difficulty = (uint8_t)(i % DIFF_COUNT);
            take(&c, (uint8_t)(i % CORP_COUNT), (uint8_t)(2 * k),
                 (uint16_t)(i * 13));
            wins[lead] += run(&m, &c, i % 3 != 0);
        }
    }
    lead = ALONE;
    CHECK(led.orders > 100000 && led.throws > 1000 && !led.own);
    if (wins[ASKED] < wins[ALONE] - 400 || wins[LED] < wins[ALONE] - 200) {
        printf("jobs won of 4000: alone %d, asked %d, led %d\n",
               wins[ALONE], wins[ASKED], wins[LED]);
        CHECK(!"giving orders should not lose jobs");
    }
}

/* Ghost-Blade, Cyber-Hound, Vat-Brute, Juggernaut and each corp's armoured
 * swordsman fight hand to hand. */
static void test_rushers(void)
{
    static const uint8_t arch[8] = { 13, 17, 19, 20, 28, 29, 30, 31 };
    static Campaign c;
    static Mission m;
    int a, i, turn, attacks;
    uint16_t seed;

    for (a = 0; a < 8; ++a) {
        CHECK(mission_melee(arch[a]));
        /* held at the far end, with all the sight in the world: nothing */
        crew(&c, 3, 3, 0, 11);
        take(&c, CORP_KUROGANE, 3, 101);
        bare(&m, &c, arch[a], FIELD_CELL(11, 2));
        m.foe[0].blinded = 1;
        mission_turn(&m, &c, DO_WATCH);
        CHECK(!events_of(&m, EV_FOE_HIT, 0) && !events_of(&m, EV_FOE_MISS, 0));

        /* let loose, they only strike somebody they are beside */
        attacks = 0;
        for (seed = 1; seed <= 40; ++seed) {
            crew(&c, 3, 3, 0, seed);
            take(&c, CORP_KUROGANE, 3, (uint16_t)(seed * 17));
            bare(&m, &c, arch[a], FIELD_CELL(9, 2));
            for (turn = 0; turn < 6 && m.phase == MIS_COMBAT; ++turn) {
                mission_turn(&m, &c, DO_WATCH);
                if (m.phase != MIS_COMBAT) {
                    break;              /* somebody has gone to search */
                }
                for (i = 0; i < m.events; ++i) {
                    if (m.event[i].a == 0 && (m.event[i].type == EV_FOE_HIT ||
                                              m.event[i].type == EV_FOE_MISS)) {
                        ++attacks;
                        CHECK(field_dist(m.at[MIS_BODY_FOE],
                                         m.at[m.event[i].b]) < 2);
                    }
                }
            }
        }
        CHECK(attacks > 40);
    }

    /* anybody else shoots across the room */
    crew(&c, 3, 3, 0, 11);
    take(&c, CORP_KUROGANE, 3, 101);
    bare(&m, &c, 0, FIELD_CELL(11, 2));
    m.foe[0].blinded = 1;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(events_of(&m, EV_FOE_HIT, 0) + events_of(&m, EV_FOE_MISS, 0) == 1);
}

/* Somebody with a shot from behind cover stays there; in the open, or with a
 * blade at their side, they move. */
static void test_cover_kept(void)
{
    static Campaign c;
    static Mission m;
    uint8_t at;
    int turn;

    crew(&c, 3, 3, 0, 13);
    c.squad[1].level = c.squad[2].level = c.squad[3].level = 0;
    take(&c, CORP_KUROGANE, 3, 103);
    bare(&m, &c, 0, FIELD_CELL(9, 2));
    m.foe[0].blinded = 1;                        /* holds where they are */
    m.ground[FIELD_CELL(4, 2)] = CELL_COVER;
    m.at[0] = FIELD_CELL(3, 2);
    CHECK(field_holds(m.ground, m.at[0], &m.at[MIS_BODY_FOE], 1));
    for (turn = 0; turn < 3; ++turn) {
        mission_turn(&m, &c, DO_WATCH);
        CHECK(m.at[0] == FIELD_CELL(3, 2) ||
              m.ground[FIELD_CELL(4, 2)] != CELL_COVER);
        m.foe[0].blinded = 1;
    }

    /* no cover, or somebody right beside them: not worth keeping */
    at = FIELD_CELL(3, 2);
    CHECK(!field_holds(m.ground, FIELD_CELL(3, 0), &m.at[MIS_BODY_FOE], 1));
    m.ground[FIELD_CELL(4, 2)] = CELL_COVER;
    CHECK(field_holds(m.ground, at, &m.at[MIS_BODY_FOE], 1));
    m.at[MIS_BODY_FOE] = FIELD_CELL(3, 3);
    CHECK(!field_holds(m.ground, at, &m.at[MIS_BODY_FOE], 1));
    /* nor a corner nothing can be seen from */
    m.at[MIS_BODY_FOE] = FIELD_CELL(9, 2);
    m.ground[FIELD_CELL(4, 2)] = CELL_WALL;
    CHECK(!field_holds(m.ground, at, &m.at[MIS_BODY_FOE], 1));
}

/* The badly hurt take cover and hold their fire while somebody fitter can
 * finish, and a medic sees to them when the room is won. */
static void clear_room(Mission *m, Campaign *c);

static void test_lying_low(void)
{
    static Campaign c;
    static Mission m;
    uint8_t half;

    crew(&c, 3, 3, 0, 14);
    c.squad[2].level = c.squad[3].level = 0;      /* two of them */
    take(&c, CORP_KUROGANE, 3, 104);
    bare(&m, &c, 0, FIELD_CELL(9, 2));
    m.foe[0].blinded = 1;
    m.ground[FIELD_CELL(4, 1)] = CELL_COVER;
    m.at[0] = FIELD_CELL(3, 1);
    m.at[1] = FIELD_CELL(3, 3);
    m.revives = 0;
    c.squad[0].hp = 3;

    mission_turn(&m, &c, DO_WATCH);
    CHECK(m.hiding == 1 && events_of(&m, EV_HIDE, 0) == 1);
    CHECK(!events_of(&m, EV_SHOT, 0) && !events_of(&m, EV_MISS, 0));
    CHECK(events_of(&m, EV_SHOT, 1) + events_of(&m, EV_MISS, 1) == 1);
    CHECK(field_holds(m.ground, m.at[0], &m.at[MIS_BODY_FOE], 1) ||
          !field_sees(m.ground, m.at[0], m.at[MIS_BODY_FOE]));

    /* nobody fitter left: they fight */
    c.squad[1].hp = 2;
    m.foe[0].blinded = 1;
    mission_turn(&m, &c, DO_WATCH);
    CHECK(!m.hiding);
    CHECK(events_of(&m, EV_SHOT, 0) + events_of(&m, EV_MISS, 0) == 1);

    /* and a won room gets them patched up, if the medic is standing */
    c.squad[0].hp = 3;
    c.squad[1].hp = campaign_max_hp(c.squad[1].level);
    half = (uint8_t)(campaign_max_hp(c.squad[0].level) / 2);
    clear_room(&m, &c);
    CHECK(!m.hiding);
    if (campaign_has_specialty(&c, SPEC_MEDIC)) {
        CHECK(c.squad[0].hp == half);
    } else {
        CHECK(c.squad[0].hp == 3);
    }
}

/* The medic has to get beside somebody to bring them round. They move three
 * cells to do it, so four away is in reach and five is a turn short. */
static void test_medic_reach(void)
{
    static Campaign c;
    static Mission m;
    uint8_t away;

    for (away = 4; away <= 5; ++away) {
        crew(&c, 3, 3, 0, 12);
        c.squad[1].level = c.squad[2].level = 0;     /* the medic alone */
        take(&c, CORP_KUROGANE, 3, 102);
        bare(&m, &c, 17, FIELD_CELL(11, 0));         /* and a held hound */
        m.foe[0].blinded = 1;
        c.squad[0].hp = 0;
        m.at[0] = FIELD_CELL(away, 2);
        m.at[3] = FIELD_CELL(0, 2);
        CHECK(m.revives == 1);

        mission_turn(&m, &c, DO_WATCH);
        if (away == 4) {
            CHECK(c.squad[0].hp && !m.revives);
        } else {
            CHECK(!c.squad[0].hp && m.revives == 1);
            CHECK(field_dist(m.at[3], m.at[0]) == 2);
            m.foe[0].blinded = 1;
            mission_turn(&m, &c, DO_WATCH);
            CHECK(c.squad[0].hp && !m.revives);
        }
    }
}

/* One turn's hits, over many dice: the crew's on a defender, or a held
 * defender's on the crew, with this ground under each. */
static int hits(int defending, uint8_t crew_on, uint8_t foe_on)
{
    static Campaign c;
    static Mission m;
    uint16_t seed;
    int i, n = 0;

    for (seed = 1; seed <= 600; ++seed) {
        crew(&c, 1, 1, 0, seed);
        take(&c, CORP_KUROGANE, 10, (uint16_t)(seed * 23));
        bare(&m, &c, 0, FIELD_CELL(7, 2));
        memset(m.ground, crew_on, sizeof m.ground);
        m.ground[FIELD_CELL(7, 2)] = foe_on;
        m.foe[0].blinded = (uint8_t)defending;
        mission_turn(&m, &c, DO_WATCH);
        for (i = 0; i < m.events; ++i) {
            n += m.event[i].type == (defending ? EV_FOE_HIT : EV_SHOT);
        }
    }
    return n;
}

/* Shooting down from a raised floor lands more often, for either side. */
static void test_high_ground(void)
{
    int flat = hits(0, CELL_FLOOR, CELL_FLOOR);
    int above = hits(0, CELL_HIGH, CELL_FLOOR);

    CHECK(above > flat + flat / 12);
    CHECK(hits(0, CELL_HIGH, CELL_HIGH) == flat);    /* level is level */

    flat = hits(1, CELL_FLOOR, CELL_FLOOR);
    above = hits(1, CELL_FLOOR, CELL_HIGH);
    CHECK(above > flat + flat / 12);
}

/* --- hidden loot ---------------------------------------------------------- */

/* Walk into the first room of job seed, with one hand on the crew. */
static void alone(Mission *m, Campaign *c, const char *name, uint8_t level,
                  uint16_t seed)
{
    campaign_new(c, "BOT", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 4);
    campaign_hire(c, name, level);
    take(c, CORP_KUROGANE, 3, seed);
    mission_start(m, c);
    mission_scout(m, c, 0);
}

/* Drop every defender and let the turn end: the room is won. */
static void clear_room(Mission *m, Campaign *c)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        m->foe[i].hp = 0;
    }
    m->turret_hp = 0;
    mission_turn(m, c, DO_WATCH);
}

static int kinds_of(const Mission *m, uint8_t type)
{
    int i, n = 0;

    for (i = 0; i < m->events; ++i) {
        n += m->event[i].type == type;
    }
    return n;
}

static void test_skills(void)
{
    static const char *name[] = {
        "MOTH", "JUNO", "BRAK", "KESTREL", "OKADA", "SABLE", "RIVET", "NYX",
        "HOLLIS", "TANK", "ECHO", "MARLOW", "PIKE", "SIERRA", "DUSK", "FENN",
        "GRAU", "IVY", "KOJI", "LARK", "MASON", "ORLA", "QUILL", "ROOK"
    };
    int i, sharp = 0, deft = 0, apart = 0;

    for (i = 0; i < 24; ++i) {
        uint8_t s = campaign_search(name[i], 1);
        uint8_t l = campaign_locks(name[i], 1);

        CHECK(s <= 4 && l <= 4);
        CHECK(campaign_search(name[i], 3) == s + 1);
        CHECK(campaign_search(name[i], CAM_LEVEL_MAX) == s + 2);
        CHECK(campaign_locks(name[i], CAM_LEVEL_MAX) <= CAM_SKILL_MAX);
        sharp += s >= 3;
        deft += l >= 3;
        apart += s != l;
    }
    /* Somebody worth looking for, and not the same somebody every time. */
    CHECK(sharp >= 5 && deft >= 5 && apart >= 12);
}

static void test_hiding(void)
{
    static Campaign c;
    static Mission m, n;
    int seed, rooms = 0, hidden = 0, safes = 0, i;

    for (seed = 0; seed < 600; ++seed) {
        alone(&m, &c, "TANK", 1, (uint16_t)(seed * 31 + 7));
        for (i = 0; i < m.def.room_count; ++i) {
            ++rooms;
            if (m.stash != STASH_NONE) {
                uint8_t cell = m.stash_cell;

                ++hidden;
                safes += m.stash == STASH_SAFE;
                CHECK(m.ground[cell] >= CELL_WALL);
                CHECK(cell != MIS_VAULT_CELL && cell != MIS_CONSOLE_CELL &&
                      cell != MIS_TURRET_CELL);
                if (m.stash_loot.kind == HAUL_GEAR) {
                    uint8_t tier = PG_GEAR_TIER(m.stash_loot.item);

                    CHECK(hub_gear_price(m.stash_loot.item) > 0);
                    /* better than the job's own only further in */
                    CHECK(tier <= (m.def.sec_level + 1) / 2 + (m.room > 0));
                }
            }
            clear_room(&m, &c);
            if (m.phase == MIS_CLEARED) {
                mission_next_room(&m, &c);
            }
        }
    }
    CHECK(hidden * 100 > rooms * 33 && hidden * 100 < rooms * 47);
    CHECK(safes * 100 > hidden * 27 && safes * 100 < hidden * 43);

    /* The same job hides the same things, however its dice fall. */
    for (seed = 1; seed < 40; ++seed) {
        alone(&m, &c, "TANK", 1, (uint16_t)seed);
        alone(&n, &c, "MOTH", 4, (uint16_t)seed);
        CHECK(m.stash == n.stash);
        CHECK(!m.stash || (m.stash_cell == n.stash_cell &&
                           m.stash_loot.item == n.stash_loot.item &&
                           m.stash_loot.cash == n.stash_loot.cash));
    }
}

/* How often, out of 2000, this merc turns up a locker that is there. */
static int finds(const char *name, uint8_t level, int *opened)
{
    static Campaign c;
    static Mission m;
    int i, n = 0;

    *opened = 0;
    for (i = 0; i < 2000; ++i) {
        alone(&m, &c, name, level, 3);
        m.stash = STASH_LOCKER;
        m.stash_cell = FIELD_CELL(8, 1);
        m.stash_loot.kind = HAUL_CASH;
        m.stash_loot.cash = 100;
        m.loot_rng = (uint16_t)(i * 263 + 11);
        clear_room(&m, &c);
        n += m.stash_state != STASH_HIDDEN;
        *opened += m.stash_state == STASH_OPEN;
        CHECK(kinds_of(&m, EV_SEARCH) == 1);
        CHECK(kinds_of(&m, EV_NOTHING) == (m.stash_state == STASH_HIDDEN));
        CHECK(m.hauls == (m.stash_state == STASH_OPEN));
    }
    return n;
}

static void test_searching(void)
{
    static Campaign c;
    static Mission m;
    int poor, keen, opened, i;

    /* TANK has no eye at all; MOTH at level 5 has all there is. */
    CHECK(campaign_search("TANK", 1) == 0);
    CHECK(campaign_search("MOTH", 5) == 6);
    poor = finds("TANK", 1, &opened);
    CHECK(poor > 500 && poor < 700);                  /* about 30% */
    keen = finds("MOTH", 5, &opened);
    CHECK(keen > 1100 && keen < 1300);                /* about 60% */
    CHECK(opened > 0 && opened < keen);              /* locks can fail */

    /* Only the best searcher rolls, and somebody down does not. */
    alone(&m, &c, "TANK", 1, 3);
    campaign_hire(&c, "MOTH", 5);
    c.squad[1].hp = campaign_max_hp(5);
    clear_room(&m, &c);
    CHECK(events_of(&m, EV_SEARCH, 1) == 1);
    alone(&m, &c, "TANK", 1, 3);
    campaign_hire(&c, "MOTH", 5);
    c.squad[1].hp = 0;
    clear_room(&m, &c);
    CHECK(events_of(&m, EV_SEARCH, 0) == 1);

    /* A safe waits for the netrunner: RAM, one roll, one try. */
    for (i = 0; i < 200; ++i) {
        alone(&m, &c, "MOTH", 5, 3);
        m.stash = STASH_SAFE;
        m.stash_cell = FIELD_CELL(8, 1);
        m.stash_loot.kind = HAUL_CASH;
        m.stash_loot.cash = 100;
        m.loot_rng = (uint16_t)(i * 263 + 11);
        CHECK(!mission_can_crack(&m));                /* not mid-fight */
        clear_room(&m, &c);
        if (m.stash_state != STASH_FOUND) {
            CHECK(!mission_safe_waiting(&m));
            continue;
        }
        CHECK(mission_safe_waiting(&m) && !m.hauls);
        CHECK(field_dist(m.at[0], m.stash_cell) <= 1);    /* stood by it */
        m.ram = (uint8_t)(mission_crack_cost(&m) - 1);
        CHECK(!mission_can_crack(&m));
        mission_crack(&m, &c);
        CHECK(m.stash_state == STASH_FOUND && !m.events);
        m.ram = m.ram_max;
        mission_crack(&m, &c);
        CHECK(m.ram == m.ram_max - mission_crack_cost(&m));
        CHECK(m.stash_state == STASH_OPEN || m.stash_state == STASH_JAMMED);
        CHECK(m.hauls == (m.stash_state == STASH_OPEN));
        CHECK(!mission_safe_waiting(&m));
    }
}

/* Settle a job that carried h out, ending this way. */
static void haul_out(Campaign *c, Tally *t, const Haul *h, uint8_t phase,
                     uint8_t aborted)
{
    static Mission m;

    take(c, CORP_KUROGANE, 3, 5);
    mission_start(&m, c);
    mission_scout(&m, c, 0);
    m.phase = phase;
    m.aborted = aborted;
    m.hauls = 1;
    m.haul[0] = *h;
    mission_settle(&m, c, t);
}

static void test_hauls(void)
{
    static Campaign c;
    Tally t;
    Haul h;
    uint32_t before, cash;
    uint8_t gun = PG_GEAR(GEAR_WEAPON, 2, BJ_COND_WORN), i;

    crew(&c, 2, 2, 0, 9);
    memset(&h, 0, sizeof h);
    h.kind = HAUL_CASH;
    h.cash = 500;
    cash = campaign_contract_pay(&c, h.cash);
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(t.hauls == 1 && t.found == cash);
    /* Pulled out, they still have it; go down, and it goes with them. */
    before = c.nuyen;
    haul_out(&c, &t, &h, MIS_LOST, 1);
    CHECK(t.hauls == 1 && c.nuyen == before + cash);
    before = c.nuyen;
    haul_out(&c, &t, &h, MIS_LOST, 0);
    CHECK(!t.hauls && !t.found && c.nuyen <= before);

    h.kind = HAUL_GEAR;
    h.item = gun;
    memset(c.stash, 0, sizeof c.stash);
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(c.stash[0] == gun && !t.haul[0].sold && !t.found);
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        c.stash[i] = gun;
    }
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(t.haul[0].sold && t.found == hub_sell_price(gun));

    h.kind = HAUL_ITEM;
    h.item = ITEM_EMP;
    c.items[ITEM_EMP] = 0;
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(c.items[ITEM_EMP] == 1 && !t.haul[0].sold);
    c.items[ITEM_EMP] = HUB_ITEM_MAX;
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(c.items[ITEM_EMP] == HUB_ITEM_MAX && t.haul[0].sold && t.found);

    h.kind = HAUL_ROM;
    h.item = ROM_CLOCK_SLIP;
    h.cash = 500;
    c.deck.roms &= (uint16_t)~(1u << ROM_CLOCK_SLIP);
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK((c.deck.roms & (1u << ROM_CLOCK_SLIP)) && !t.found);
    haul_out(&c, &t, &h, MIS_WON, 0);
    CHECK(t.haul[0].sold && t.found == cash);
}

/* A crew with nothing under the skin but this. */
static void fit(Mission *m, uint8_t which)
{
    memset(m->cyber, 0, sizeof m->cyber);
    m->cyber[0] = (uint8_t)(1u << which);
    m->hearts = which == CYB_HEART;
}

/* Seat 0 alone against a guard: shots, hits, damage dealt and taken. */
typedef struct { long shots, hits, dealt, hurt, struck, works; } Score;

static void duel(Score *d, int which, uint8_t arch)
{
    static Campaign c;
    static Mission m;
    int i, e;

    memset(d, 0, sizeof *d);
    for (i = 0; i < 3000; ++i) {
        crew(&c, 3, 3, 0, (uint16_t)(i * 7 + 1));
        take(&c, CORP_KUROGANE, 5, (uint16_t)(i * 31 + 5));
        c.squad[1].level = c.squad[2].level = c.squad[3].level = 0;
        bare(&m, &c, arch, FIELD_CELL(5, 2));
        fit(&m, (uint8_t)which);
        if (which < 0) {
            m.cyber[0] = 0;
        }
        mission_turn(&m, &c, DO_WATCH);
        for (e = 0; e < m.events; ++e) {
            const MisEvent *v = &m.event[e];

            d->shots += v->type == EV_SHOT || v->type == EV_MISS;
            d->hits += v->type == EV_SHOT;
            d->dealt += v->type == EV_SHOT ? v->v : 0;
            d->struck += v->type == EV_FOE_HIT;
            d->hurt += v->type == EV_FOE_HIT ? v->v : 0;
            if (v->type == EV_CYBER) {
                CHECK(v->a == 0 && v->b == which);
                ++d->works;
            }
        }
        if (which == CYB_BLADES) {          /* the cuts are on top */
            long shot = 0, cuts = events_of(&m, EV_CYBER, 0);

            for (e = 0; e < m.events; ++e) {
                shot += m.event[e].type == EV_SHOT ? m.event[e].v : 0;
            }
            CHECK(m.foe[0].hp == 250 - shot - cuts * MIS_BLADE_DMG);
            CHECK(cuts == (mission_melee(arch) ? events(&m, EV_FOE_HIT) +
                                                 events(&m, EV_FOE_MISS) : 0));
        }
    }
}

/* Each piece of cyberware does what its line says. */
static void test_cyberware(void)
{
    static Campaign c;
    static Mission m;
    Score plain, d;
    int i, n;

    duel(&plain, -1, 0);
    CHECK(plain.shots && plain.struck && !plain.works);

    duel(&d, CYB_EYES, 0);
    CHECK(d.hits * 100 / d.shots >= plain.hits * 100 / plain.shots + 5);
    duel(&d, CYB_WIRE, 0);                  /* one turn in five */
    CHECK(d.works > d.shots / 10 && d.shots == plain.shots + d.works);
    duel(&d, CYB_CHIP, 0);                  /* 17, 18 and 19: 3 in 20 */
    CHECK(d.works * 100 / d.shots >= 12 && d.works * 100 / d.shots <= 18);
    CHECK(d.dealt > plain.dealt);
    duel(&d, CYB_PLATE, 0);
    CHECK(d.struck && d.hurt * 100 / d.struck < plain.hurt * 100 / plain.struck);
    duel(&d, CYB_BLADES, 13);               /* a ghost-blade, up close */
    CHECK(d.works > 1000);
    duel(&d, CYB_BLADES, 0);                /* and nobody up close */
    CHECK(!d.works);

    /* A second heart: once a job, and they fight on. */
    crew(&c, 3, 3, 0, 5);
    take(&c, CORP_KUROGANE, 5, 7);
    c.squad[1].level = c.squad[2].level = c.squad[3].level = 0;
    bare(&m, &c, 0, FIELD_CELL(5, 2));
    fit(&m, CYB_HEART);
    m.foe[0].atk = 60;
    m.foe[0].dmg = 90;
    mission_turn(&m, &c, DO_WATCH);
    for (i = 0; i < 5 && !events(&m, EV_CYBER); ++i) {     /* a natural 1 */
        mission_turn(&m, &c, DO_WATCH);
    }
    CHECK(events_of(&m, EV_CYBER, 0) == 1 && !events(&m, EV_SEAT_DOWN));
    CHECK(c.squad[0].hp == campaign_max_hp(3) / 4 && m.phase == MIS_COMBAT);
    for (i = 0; i < 9 && m.phase == MIS_COMBAT; ++i) {
        mission_turn(&m, &c, DO_WATCH);
        CHECK(!events(&m, EV_CYBER));
    }
    CHECK(m.phase == MIS_LOST);

    /* Nano blood: whole again by the next room, where others get a quarter. */
    crew(&c, 3, 3, 0, 5);
    take(&c, CORP_KUROGANE, 5, 7);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    fit(&m, CYB_BLOOD);
    m.phase = MIS_CLEARED;
    c.squad[0].hp = c.squad[1].hp = 3;
    c.squad[2].hp = 0;
    m.cyber[2] = 1u << CYB_BLOOD;
    mission_next_room(&m, &c);
    CHECK(c.squad[0].hp == campaign_max_hp(3));
    CHECK(c.squad[1].hp == 3 + campaign_max_hp(3) / 4 && !c.squad[2].hp);

    /* What the crew takes in is what the campaign says they have. */
    for (n = 1; n <= CAM_LEVEL_MAX; ++n) {
        crew(&c, (uint8_t)n, 1, 0, (uint16_t)(n * 77));
        take(&c, CORP_KUROGANE, 1, 7);
        mission_start(&m, &c);
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            CHECK(m.cyber[i] == campaign_cyber(&c, c.squad[i].name,
                                               (uint8_t)n));
            CHECK(((m.hearts >> i) & 1) == ((m.cyber[i] >> CYB_HEART) & 1));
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
#ifdef MIS_GHOSTS
    test_ghosts();
#ifdef MIS_POD
    test_pod();
    test_gear();
    test_more_gear();
    test_pockets();
    test_prototypes();
#endif
#endif
    test_sysop_jobs();
    test_specialists();
    test_payloads();
    test_driver_pay();
    test_settle();
    test_vault();
    test_progression();
    test_ground();
    test_moving();
    test_places();
    test_rushers();
    test_cover_kept();
    test_lying_low();
    test_medic_reach();
    test_high_ground();
    test_skills();
    test_hiding();
    test_searching();
    test_hauls();
    test_cyberware();
    test_orders();
    test_rigs();
    test_leading();
    test_risk();
#ifdef MIS_GHOSTS
    test_ghost_odds();
#endif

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

    /* All of it, or a part, 1 to 8; and 9 apart. They can run side by side. */
    if (argc > 1 && !strcmp(argv[1], "--balance")) {
        int part = argc > 2 ? atoi(argv[2]) : 0;

        if (!part || part == 1) {
            print_balance();
        }
        if (!part || part == 2) {
            print_places();
        }
        if (!part || (part > 2 && part < 7)) {
            print_led(part - 3);
        }
        if (!part || part == 7) {
            print_sysops();
        }
#ifdef MIS_POD
        if (!part || part == 8) {
            print_gear(argc > 3 ? atoi(argv[3]) : -1);
        }
#endif
#ifdef CAM_POCKETS                       /* 9 SEC difficulty, one at a time */
        if (part == 9) {
            print_pockets(argc > 3 ? (uint8_t)atoi(argv[3]) : 8,
                          argc > 4 ? (uint8_t)atoi(argv[4]) : DIFF_HARD);
        }
#endif
    }
    if (failures) {
        printf("%d failures\n", failures);
        return 1;
    }
    printf("all mission tests passed\n");
    return 0;
}
