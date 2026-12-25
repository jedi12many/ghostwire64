/* The job. See mission.h. */
#include <string.h>

#include "mission.h"

/* Difficulty: enemy HP %, armor, attack, defense DC, and medivac fee %. */
static const uint16_t diff_hp[DIFF_COUNT] = { 80, 100, 125, 150 };
static const int8_t diff_armor[DIFF_COUNT] = { -1, 0, 1, 2 };
static const int8_t diff_atk[DIFF_COUNT] = { -1, 0, 1, 2 };
static const int8_t diff_dc[DIFF_COUNT] = { -2, 0, 1, 2 };
static const uint16_t diff_doc[DIFF_COUNT] = { 75, 100, 125, 150 };

/* Defender HP and damage by security level, in percent. This evens out the
 * enemy tables' dips and spikes. It stops short of holding matched gear to the
 * design's 75-85% on NORMAL, which would leave HARD and above unwinnable and
 * punish any gear lag; see "make balance". The first two levels stay as they
 * are, for a new crew in its starting kit. */
static const uint8_t mission_threat[PG_MAX_SEC] =
    { 100, 100, 140, 120, 125, 105, 115, 95, 115, 105 };

static const uint8_t base_cost[DO_COUNT] = { 0, 12, 8, 10, 0, 0, 0, 0, 0 };

#define FLANK_BONUS     3      /* the third and fourth mercs               */
/* Tuning. The simulator has no cover or pause between rooms; with them an
 * on-level crew keeps winning at the high security levels. */
#define COVER_BONUS     2      /* the first two mercs hold cover           */
#define DMG_BASE        4      /* plus 1.1 per security level              */
#define BREATHER        4      /* between rooms: a quarter of max HP back  */
#define CRIT_BONUS      5
#define EMP_DMG        18      /* 12, half again against machines          */
#define EMP_WORTH      18      /* only thrown at this much HP              */
#define FRAG_DMG       10
#define FRAG_ARMOR      4      /* thrown when someone wears this much      */
#define VOLLEY_DMG     10      /* a turned turret                          */
#define VOLLEY_CRIT     6
#define BATTERY_MU     10
#define VAULT_MU        4      /* to siphon the vault CPU                  */
#define HOT_TRACE      90      /* above this the guards shoot straighter   */
#define BOSS_EXTRA_HP  36      /* the Apex War-Mech over a common Oni      */

/* Archetypes with habits of their own. */
#define ARCH_SONIC     11
#define ARCH_BIO       16      /* vat-grown: heals                         */
#define ARCH_BIPEDAL   26

static const char *room_names[CORP_COUNT][3] = {
    { "LOADING DOCK", "MACHINE SHOP", "SERVER SHED" },
    { "NEON LOBBY", "STUDIO FLOOR", "RELAY ROOM" },
    { "CLEANROOM", "LAB WING", "BIO STORE" },
    { "ATRIUM", "TRADING FLOOR", "SERVER STACK" }
};

/* --- dice and events ------------------------------------------------------ */

/* 0..n-1, evenly. n is 1..255. */
static uint8_t below(Mission *m, uint8_t n)
{
    uint16_t limit = (uint16_t)(256u - 256u % n);
    uint8_t r;

    do {
        m->rng = (uint16_t)(m->rng * 25173u + 13849u);
        r = (uint8_t)(m->rng >> 8);
    } while (r >= limit);
    return (uint8_t)(r % n);
}

static uint8_t d20(Mission *m)
{
    return (uint8_t)(1 + below(m, 20));
}

static void say(Mission *m, uint8_t type, uint8_t a, uint8_t b, uint8_t v)
{
    MisEvent *e;

    if (m->events >= MIS_EVENTS) {
        return;
    }
    e = &m->event[m->events++];
    e->type = type;
    e->a = a;
    e->b = b;
    e->v = v;
}

static void add_trace(Campaign *c, uint8_t amount)
{
    uint16_t t = (uint16_t)(c->trace + amount);

    c->trace = t > 100 ? 100 : (uint8_t)t;
}

/* --- building rooms ------------------------------------------------------- */

static uint8_t foe_count(const Mission *m)
{
    uint8_t i, n = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        n = (uint8_t)(n + (m->foe[i].hp != 0));
    }
    return n;
}

/* Stand a defender of this kind in slot i, scaled to the difficulty. */
static void place(Mission *m, const Campaign *c, uint8_t i, uint8_t arch,
                  uint8_t extra_hp)
{
    const ArchetypeDef *a = &CORP_ENEMY_TABLE[arch];
    Foe *f = &m->foe[i];
    uint8_t sec = m->def.sec_level;
    uint16_t hp, dmg;
    int8_t armor, atk;

    hp = (uint16_t)((uint16_t)(a->hp + extra_hp) * diff_hp[c->difficulty] /
                    100u);
    hp = (uint16_t)(hp * mission_threat[sec - 1] / 100u);
    armor = (int8_t)(a->armor + diff_armor[c->difficulty]);
    atk = (int8_t)(1 + sec / 2 + diff_atk[c->difficulty]);
    dmg = (uint16_t)(DMG_BASE + sec * 11 / 10);
    if (a->tier == PG_BOSS_TIER && dmg < 13) {
        dmg = 13;
    }
    dmg = (uint16_t)(dmg * (90u + diff_hp[c->difficulty] / 10u) / 100u);
    dmg = (uint16_t)(dmg * mission_threat[sec - 1] / 100u);

    memset(f, 0, sizeof *f);
    f->archetype = arch;
    f->hp = f->max_hp = hp < 6 ? 6 : hp > 255 ? 255 : (uint8_t)hp;
    f->armor = armor < 0 ? 0 : (uint8_t)armor;
    f->atk = atk < 0 ? 0 : (uint8_t)atk;
    f->dmg = dmg < 3 ? 3 : (uint8_t)dmg;
    f->is_tech = a->is_tech;
}

static uint8_t turret_hp_for(const Campaign *c, uint8_t corp, uint8_t sec)
{
    uint16_t hp = (uint16_t)(16 + sec * 2 + (corp == CORP_KUROGANE ? 8 : 0));

    return (uint8_t)(hp * diff_hp[c->difficulty] / 100u);
}

static void enter_room(Mission *m, const Campaign *c)
{
    uint8_t i, first = MIS_NONE, turret;
    uint8_t final = m->room + 1 == m->def.room_count;

    memset(m->foe, 0, sizeof m->foe);
    m->turn = 0;
    m->turret_stun = 0;
    m->uploading = 0;
    m->console = 0;
    m->boss_phase = 0;
    m->vip_hp = 0;
    m->vip_max = 0;

    if (m->story) {
        const StoryRoom *s = &story_map(m->story, m->part)->room[m->room];

        for (i = 0; i < MIS_FOES && s->foe[i] != MIS_NONE; ++i) {
            place(m, c, i, s->foe[i],
                  m->rule == RULE_BOSS && final && i == 0 ? BOSS_EXTRA_HP : 0);
        }
        turret = s->turret;
    } else {
        const MissionRoom *r = &m->def.rooms[m->room];

        for (i = 0; i < r->enemy_count; ++i) {
            place(m, c, i, r->enemies[i].archetype_id, 0);
        }
        turret = r->has_turret;
    }

    /* A tripped alarm doubles up one of the rank and file. */
    if (m->alert) {
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp &&
                CORP_ENEMY_TABLE[m->foe[i].archetype].tier != PG_BOSS_TIER) {
                first = m->foe[i].archetype;
            }
        }
        for (i = 0; i < MIS_FOES && first != MIS_NONE; ++i) {
            if (!m->foe[i].hp) {
                place(m, c, i, first, 0);
                break;
            }
        }
    }

    m->turret_max = turret
        ? turret_hp_for(c, m->def.corp_id, m->def.sec_level) : 0;
    m->turret_hp = m->turret_max;

    if (final && m->rule == RULE_UPLINK) {
        m->console = 1;
    }
    if (final && m->rule == RULE_VIP) {
        m->vip_hp = m->vip_max = MIS_VIP_HP;
    }
}

/* --- setting out ---------------------------------------------------------- */

void mission_start(Mission *m, Campaign *c)
{
    const StoryMap *map;
    uint8_t i;

    memset(m, 0, sizeof *m);
    m->story = c->job.story;
    m->part = m->story ? c->story_part : 0;
    procgen_generate_mission(&m->def, c->job.corp, c->job.sec, c->job.seed);
    if (m->story) {
        map = story_map(m->story, m->part);
        m->rule = map->rule;
        m->def.room_count = map->rooms;
        m->def.is_story_mission = m->story;
    }
    m->rng = (uint16_t)(campaign_next_seed(c) ^ c->job.seed);

    /* A rookie wheelman finds trouble one time in three. */
    c->vehicle.mishap = MISHAP_NONE;
    if (c->vehicle.wheelman == WHEEL_FLAKY && below(m, 100) < 35) {
        if (below(m, 2)) {
            c->vehicle.mishap = MISHAP_COPS;
            add_trace(c, 15);
        } else {
            c->vehicle.mishap = MISHAP_DEAD_BATTERY;
        }
    }
    m->ram = m->ram_max = campaign_ram(c);

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
        }
    }
    m->phase = MIS_SCOUT;
}

/* The level of the hack in hand: the job's, or a story console's. */
static uint8_t hack_sec(const Mission *m)
{
    if (m->phase != MIS_SCOUT && m->console && m->rule == RULE_BOSS) {
        return 10;
    }
    return m->def.sec_level;
}

void mission_hack_config(const Mission *m, Campaign *c, BitJumperConfig *cfg,
                         uint8_t context)
{
    uint8_t sec = hack_sec(m);

    campaign_hack_config(c, cfg, context, sec, procgen_base_pay(sec));
    cfg->heat_pct = c->trace;
    if (m->spoofed) {
        cfg->has_no_entanglements = 0;       /* good for one job only */
    }
}

/* Trace and paydata from any hack. Omni-Bank traces a quarter faster. */
static void apply_hack(Mission *m, Campaign *c, const BitJumperResult *r)
{
    uint32_t before = c->nuyen;

    campaign_apply_hack(c, r);
    if (m->def.corp_id == CORP_OMNIBANK) {
        add_trace(c, (uint8_t)(campaign_scale_trace(c, r->trace_delta) / 4));
    }
    m->siphon = (uint16_t)(m->siphon + (uint16_t)(c->nuyen - before));
    if (r->entanglement_used) {
        m->spoofed = 1;
    }
}

void mission_scout(Mission *m, Campaign *c, const BitJumperResult *r)
{
    uint8_t i;

    if (m->phase != MIS_SCOUT) {
        return;
    }
    if (r) {
        apply_hack(m, c, r);
        if (r->ram_discount_pct) {
            for (i = 0; i < m->def.room_count; ++i) {
                m->mapped |= (uint8_t)(1u << i);
            }
            /* The cold vault is not wired to anything outside. */
            if (m->rule == RULE_AIRGAP) {
                m->mapped &= (uint8_t)~(1u << (m->def.room_count - 1));
            }
        }
        if (r->outcome_tier == BJ_OUT_FEEDBACK) {
            m->alert = 1;
        }
    }
    m->events = 0;
    m->room = 0;
    enter_room(m, c);
    m->phase = MIS_COMBAT;
}

/* --- what the netrunner can do -------------------------------------------- */

uint8_t mission_is_hack(uint8_t action)
{
    return action == DO_IFF || action == DO_OPTIC || action == DO_SERVO ||
           action == DO_CONSOLE;
}

uint8_t mission_cost(const Mission *m, uint8_t action)
{
    uint8_t cost = action < DO_COUNT ? base_cost[action] : 0;

    return (m->mapped >> m->room) & 1u ? (uint8_t)(cost / 2) : cost;
}

static uint8_t any_foe(const Mission *m, uint8_t tech)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp && m->foe[i].is_tech == tech) {
            return 1;
        }
    }
    return 0;
}

static uint8_t owns_rom(const Campaign *c, uint8_t rom)
{
    return (c->deck.roms & (1u << rom)) != 0;
}

uint8_t mission_can(const Mission *m, const Campaign *c, uint8_t action)
{
    if (m->phase != MIS_COMBAT) {
        return 0;
    }
    if (action == DO_WATCH || action == DO_ABORT) {
        return 1;
    }
    /* Jacked into the console, the netrunner can do nothing else. */
    if (m->uploading) {
        return 0;
    }
    if (mission_cost(m, action) > m->ram) {
        return 0;
    }
    switch (action) {
    case DO_IFF:
        return owns_rom(c, ROM_IFF_FLIP) && m->turret_hp &&
               (any_foe(m, 0) || any_foe(m, 1));
    case DO_OPTIC:
        return owns_rom(c, ROM_OPTIC_GLITCH) && any_foe(m, 0);
    case DO_SERVO:
        return owns_rom(c, ROM_SERVO_LOCK) &&
               (any_foe(m, 1) || m->turret_hp);
    case DO_CONSOLE:
        return m->console;
    case DO_BATTERY:
        return c->items[ITEM_RAM_BATTERY] && m->ram < m->ram_max;
    case DO_JAMMER:
        return c->items[ITEM_JAMMER] && (any_foe(m, 1) || m->turret_hp);
    case DO_SPIKE:
        return c->items[ITEM_BREACH_SPIKE] && !((m->mapped >> m->room) & 1u);
    default:
        return 0;
    }
}

/* --- the fight ------------------------------------------------------------ */

static uint8_t seat_up(const Campaign *c, uint8_t seat)
{
    return c->squad[seat].level && c->squad[seat].hp;
}

uint8_t mission_crew_standing(const Campaign *c)
{
    uint8_t i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n = (uint8_t)(n + seat_up(c, i));
    }
    return n;
}

static void hurt_foe(Mission *m, uint8_t i, uint8_t dmg)
{
    Foe *f = &m->foe[i];

    if (!f->hp) {
        return;
    }
    f->hp = f->hp > dmg ? (uint8_t)(f->hp - dmg) : 0;
    if (!f->hp) {
        say(m, EV_FOE_DOWN, 0, i, 0);
    }
}

static void hurt_turret(Mission *m, uint8_t dmg)
{
    m->turret_hp = m->turret_hp > dmg ? (uint8_t)(m->turret_hp - dmg) : 0;
    if (!m->turret_hp) {
        say(m, EV_TURRET_DOWN, 0, 0, 0);
    }
}

/* seat may be MIS_VIP. */
static void hurt_seat(Mission *m, Campaign *c, uint8_t seat, uint8_t dmg)
{
    uint8_t *hp = seat == MIS_VIP ? &m->vip_hp : &c->squad[seat].hp;

    *hp = *hp > dmg ? (uint8_t)(*hp - dmg) : 0;
    if (!*hp) {
        say(m, EV_SEAT_DOWN, 0, seat, 0);
    }
}

/* The living merc at this place in line; past the end, the last one. */
static uint8_t nth_standing(const Campaign *c, uint8_t nth)
{
    uint8_t i, n = 0, last = MIS_NONE;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i)) {
            last = i;
            if (n++ == nth) {
                break;
            }
        }
    }
    return last;
}

static uint8_t first_foe(const Mission *m)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            return i;
        }
    }
    return MIS_NONE;
}

/* Who throws what this turn, if anyone. */
static uint8_t throw_emp(Mission *m, Campaign *c, uint8_t seat)
{
    uint8_t i;

    if (!c->items[ITEM_EMP] || seat != nth_standing(c, 1)) {
        return 0;
    }
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp >= EMP_WORTH && m->foe[i].is_tech &&
            !m->foe[i].frozen) {
            --c->items[ITEM_EMP];
            say(m, EV_EMP, seat, i, EMP_DMG);
            m->foe[i].frozen = 2;
            hurt_foe(m, i, EMP_DMG);
            return 1;
        }
    }
    return 0;
}

static uint8_t throw_frag(Mission *m, Campaign *c, uint8_t seat)
{
    uint8_t i, worth = 0;

    if (!c->items[ITEM_FRAG] || seat != nth_standing(c, 2)) {
        return 0;
    }
    for (i = 0; i < MIS_FOES; ++i) {
        worth |= m->foe[i].hp && m->foe[i].armor >= FRAG_ARMOR;
    }
    if (!worth) {
        return 0;
    }
    --c->items[ITEM_FRAG];
    say(m, EV_FRAG, seat, 0, FRAG_DMG);
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            m->foe[i].armor = m->foe[i].armor > 2
                ? (uint8_t)(m->foe[i].armor - 2) : 0;
            hurt_foe(m, i, FRAG_DMG);
        }
    }
    return 1;
}

static void merc_turn(Mission *m, Campaign *c, uint8_t seat)
{
    const SquadMember *s = &c->squad[seat];
    Foe *f = 0;
    uint8_t target, roll, dmg, armor, pierce;
    int8_t total, dc;

    target = first_foe(m);
    if (target == MIS_NONE && !m->turret_hp) {
        return;
    }
    if (throw_emp(m, c, seat) || throw_frag(m, c, seat)) {
        return;
    }
    if (PG_GEAR_COND(s->weapon) == BJ_COND_JUNK && !below(m, 8)) {
        say(m, EV_JAM, seat, 0, 0);
        return;
    }

    roll = d20(m);
    total = (int8_t)(roll + campaign_attack(s->level) +
                     campaign_roll_mod(s->weapon));
    if (seat >= 2) {
        total = (int8_t)(total + FLANK_BONUS);
    }
    /* Aether's strobes spoil aim, except through a Titan-Shell. */
    if (m->turret_hp && m->def.corp_id == CORP_AETHER &&
        PG_GEAR_TIER(s->armor) < 5) {
        total = (int8_t)(total - 2);
    }
    dc = (int8_t)(10 + m->def.sec_level / 2 + diff_dc[c->difficulty]);
    if (target != MIS_NONE) {
        f = &m->foe[target];
        if (f->frozen || f->blinded) {
            dc = 7;                              /* no dodge */
        }
        if (f->frozen) {
            total = (int8_t)(total + 2);
        }
    }
    if (roll == 1 || (roll != 20 && total < dc)) {
        say(m, EV_MISS, seat, target, 0);
        return;
    }

    dmg = campaign_damage(s);
    if (roll == 20) {
        dmg = (uint8_t)(dmg + CRIT_BONUS);
    }
    if (!f) {
        dmg = dmg > 5 ? (uint8_t)(dmg - 2) : 3;
        say(m, EV_SHOT_TURRET, seat, 0, dmg);
        hurt_turret(m, dmg);
        return;
    }
    if (f->is_tech && c->items[ITEM_SPLICER] && !f->spliced) {
        f->spliced = 1;
        f->armor = f->armor > 2 ? (uint8_t)(f->armor - 2) : 0;
    }
    pierce = campaign_pierce(s);
    armor = f->armor > pierce ? (uint8_t)(f->armor - pierce) : 0;
    dmg = dmg > armor + 2 ? (uint8_t)(dmg - armor) : 2;
    say(m, EV_SHOT, seat, target, dmg);
    hurt_foe(m, target, dmg);
}

/* A random standing merc, or the captive. MIS_NONE if nobody is left. */
static uint8_t pick_victim(Mission *m, const Campaign *c)
{
    uint8_t pool[CAM_SQUAD_MAX + 1];
    uint8_t i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i)) {
            pool[n++] = i;
        }
    }
    if (!n) {
        return MIS_NONE;
    }
    if (m->vip_hp) {
        pool[n++] = MIS_VIP;
    }
    return pool[below(m, n)];
}

/* What a defender must roll to hit this seat. */
static int8_t seat_defense(const Campaign *c, uint8_t seat)
{
    int8_t dc = 11;

    if (seat != MIS_VIP) {
        dc = (int8_t)(10 + c->squad[seat].level +
                      campaign_roll_mod(c->squad[seat].armor));
    }
    if (seat < 2) {
        dc = (int8_t)(dc + COVER_BONUS);
    }
    return c->trace >= HOT_TRACE ? (int8_t)(dc - 2) : dc;
}

static void foe_turn(Mission *m, Campaign *c, uint8_t i)
{
    Foe *f = &m->foe[i];
    uint8_t seat, roll, dmg, armor, tier;
    int8_t total;

    if (!f->hp || f->frozen) {
        return;
    }
    seat = pick_victim(m, c);
    if (seat == MIS_NONE) {
        return;
    }
    roll = d20(m);
    total = (int8_t)(roll + f->atk);
    if (f->blinded) {
        total = (int8_t)(total - 4);
    }
    if (f->is_tech && c->vehicle.wheelman == WHEEL_NO_ENTANGLEMENTS) {
        total = (int8_t)(total - 1);
    }
    if (roll == 1 || (roll != 20 && total < seat_defense(c, seat))) {
        say(m, EV_FOE_MISS, i, seat, 0);
        return;
    }
    armor = seat == MIS_VIP ? 0 : campaign_armor(&c->squad[seat]);
    tier = armor;
    dmg = f->dmg;
    if (roll == 20) {                         /* Subdermal mesh softens it */
        dmg = (uint8_t)(dmg + (tier == 4 ? 3 : 4));
    }
    dmg = dmg > armor + 1 ? (uint8_t)(dmg - armor) : 1;
    say(m, EV_FOE_HIT, i, seat, dmg);
    hurt_seat(m, c, seat, dmg);
}

static void turret_turn(Mission *m, Campaign *c)
{
    uint8_t seat, armor, dmg;
    int8_t total;

    if (!m->turret_hp || m->turret_stun) {
        return;
    }
    seat = pick_victim(m, c);
    if (seat == MIS_NONE) {
        return;
    }
    total = (int8_t)(d20(m) + 2 + diff_atk[c->difficulty]);
    if (c->vehicle.wheelman == WHEEL_NO_ENTANGLEMENTS) {
        total = (int8_t)(total - 1);
    }
    if (total < seat_defense(c, seat)) {
        return;
    }
    armor = seat == MIS_VIP ? 0 : campaign_armor(&c->squad[seat]);
    if (m->def.corp_id == CORP_VANGUARD && armor) {
        --armor;                              /* darts find the seams */
    }
    dmg = (uint8_t)(6 + m->def.sec_level / 2);
    dmg = dmg > armor + 1 ? (uint8_t)(dmg - armor) : 1;
    say(m, EV_TURRET_HIT, 0, seat, dmg);
    hurt_seat(m, c, seat, dmg);
}

/* A slot with nobody standing in it takes a reinforcement. */
static void reinforce(Mission *m, const Campaign *c, uint8_t arch)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        if (!m->foe[i].hp) {
            place(m, c, i, arch, 0);
            say(m, EV_WAVE, 0, i, 0);
            return;
        }
    }
}

static void netrunner_turn(Mission *m, Campaign *c, uint8_t action,
                           const BitJumperResult *r)
{
    uint8_t i, cost = mission_cost(m, action), target, dmg;

    if (mission_is_hack(action)) {
        if (!r) {
            return;
        }
        apply_hack(m, c, r);
        if (!r->ram_discount_pct) {               /* denied: half the RAM */
            m->ram = (uint8_t)(m->ram - cost / 2);
            say(m, EV_HACK_FAIL, 0, 0, action);
            return;
        }
        m->ram = (uint8_t)(m->ram - cost);
        say(m, EV_HACK_OK, 0, 0, action);
    }

    switch (action) {
    case DO_IFF:
        target = first_foe(m);
        dmg = VOLLEY_DMG;
        if (r->outcome_tier == BJ_OUT_CRIT_ROOT) {
            dmg += VOLLEY_CRIT;
        }
        say(m, EV_TURNCOAT, 0, target, dmg);
        hurt_foe(m, target, dmg);
        m->turret_hp = 0;                         /* and it burns out */
        break;
    case DO_OPTIC:
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && !m->foe[i].is_tech) {
                m->foe[i].blinded = 2;
            }
        }
        break;
    case DO_SERVO:
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && m->foe[i].is_tech) {
                m->foe[i].frozen = 2;
            }
        }
        m->turret_stun = 2;
        break;
    case DO_CONSOLE:
        /* The broadcast takes time to send; the duel ends on the spot. */
        m->uploading = m->rule == RULE_BOSS ? 1 : MIS_UPLINK_TURNS;
        break;
    case DO_BATTERY:
        --c->items[ITEM_RAM_BATTERY];
        m->ram = (uint8_t)(m->ram + BATTERY_MU > m->ram_max
                           ? m->ram_max : m->ram + BATTERY_MU);
        break;
    case DO_JAMMER:
        --c->items[ITEM_JAMMER];
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && m->foe[i].is_tech) {
                m->foe[i].frozen = 2;
            }
        }
        m->turret_stun = 2;
        break;
    case DO_SPIKE:
        --c->items[ITEM_BREACH_SPIKE];
        for (i = m->room; i < m->def.room_count; ++i) {
            m->mapped |= (uint8_t)(1u << i);
        }
        break;
    default:
        break;
    }
}

static void end_room(Mission *m, const Campaign *c)
{
    say(m, EV_ROOM_CLEAR, 0, 0, 0);
    if (m->room + 1 < m->def.room_count) {
        m->phase = MIS_CLEARED;
        return;
    }
    /* The vault CPU: siphon it from the van, or let the mule drag it out. */
    if (m->ram >= VAULT_MU) {
        m->vault = 1;
    } else if (c->vehicle.mods & VAN_LOOT_MULE) {
        m->vault = 2;
    }
    if (m->vault) {
        say(m, EV_VAULT, 0, 0, m->vault);
    }
    m->phase = MIS_WON;
}

void mission_turn(Mission *m, Campaign *c, uint8_t action,
                  const BitJumperResult *r)
{
    uint8_t i;

    m->events = 0;
    if (!mission_can(m, c, action)) {
        return;
    }
    if (action == DO_ABORT) {
        m->aborted = 1;
        m->phase = MIS_LOST;
        say(m, EV_ABORT, 0, 0, 0);
        return;
    }
    if (m->turn < 255) {
        ++m->turn;
    }
    if (m->total_turns < 255) {
        ++m->total_turns;
    }

    netrunner_turn(m, c, action, r);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i)) {
            merc_turn(m, c, i);
        }
    }
    for (i = 0; i < MIS_FOES; ++i) {
        foe_turn(m, c, i);
    }
    turret_turn(m, c);

    /* Statuses wear off; the vat-grown knit back together. */
    for (i = 0; i < MIS_FOES; ++i) {
        Foe *f = &m->foe[i];

        if (f->frozen) {
            --f->frozen;
        }
        if (f->blinded) {
            --f->blinded;
        }
        if (f->hp && f->archetype == ARCH_BIO) {
            f->hp = (uint8_t)(f->hp + 2 > f->max_hp ? f->max_hp : f->hp + 2);
        }
    }
    if (m->turret_stun) {
        --m->turret_stun;
    }

    if (m->rule == RULE_TIMED_SWEEP && !m->swept &&
        m->total_turns > MIS_SWEEP_TURNS) {
        m->swept = 1;
        add_trace(c, MIS_SWEEP_TRACE);
        say(m, EV_SWEEP, 0, 0, 0);
    }

    if (!mission_crew_standing(c)) {
        m->phase = MIS_LOST;
        say(m, EV_WIPE, 0, 0, 0);
        return;
    }

    if (m->console) {
        if (m->uploading && !--m->uploading) {
            say(m, EV_UPLINK, 0, 0, 0);
            end_room(m, c);              /* the rest break and run */
        } else if (!(m->turn & 1)) {
            reinforce(m, c, m->rule == RULE_BOSS ? ARCH_BIPEDAL : ARCH_SONIC);
        }
        return;
    }

    if (!foe_count(m) && !m->turret_hp) {
        if (m->rule == RULE_BOSS && !m->boss_phase &&
            m->room + 1 == m->def.room_count) {
            /* The Architect takes over the floor. */
            m->boss_phase = 1;
            m->console = 1;
            say(m, EV_PHASE_TWO, 0, 0, 0);
            reinforce(m, c, ARCH_BIPEDAL);
            reinforce(m, c, ARCH_BIPEDAL);
            return;
        }
        end_room(m, c);
    }
}

void mission_next_room(Mission *m, Campaign *c)
{
    if (m->phase != MIS_CLEARED) {
        return;
    }
    m->events = 0;
    {
        uint8_t i;

        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            SquadMember *s = &c->squad[i];

            if (s->level && s->hp) {
                uint8_t max = campaign_max_hp(s->level);
                uint8_t up = (uint8_t)(s->hp + max / BREATHER);

                s->hp = up > max ? max : up;
            }
        }
    }
    ++m->room;
    enter_room(m, c);
    m->phase = MIS_COMBAT;
}

const char *mission_room_name(const Mission *m)
{
    if (m->story) {
        return story_map(m->story, m->part)->room[m->room].name;
    }
    if (m->room + 1 == m->def.room_count) {
        return "VAULT CPU";
    }
    return room_names[m->def.corp_id][m->room % 3];
}

/* --- settling up ---------------------------------------------------------- */

void mission_settle(const Mission *m, Campaign *c, Tally *out)
{
    uint32_t income, costs;
    uint8_t i, act;

    memset(out, 0, sizeof *out);
    out->won = m->phase == MIS_WON;
    out->siphon = m->siphon;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &c->squad[i];

        if (s->level && !s->hp) {
            ++out->downs;
            out->medivac += (uint32_t)(350u + s->level * 120u) *
                            diff_doc[c->difficulty] / 100u;
        }
    }
    if (c->job.fixer == FIXER_ZERA) {
        out->medivac -= out->medivac / 4;
    }

    if (out->won) {
        out->pay = hub_pay(c, c->job.sec);
        if (m->vault) {
            out->vault = campaign_contract_pay(c, m->def.vault_bonus);
            if (m->vault == 2) {
                out->vault /= 2;
            }
        }
        /* A captive walked out alive doubles the fee. */
        if (m->vip_max && m->vip_hp) {
            out->pay *= 2;
        }
        out->fixer = out->pay * hub_fixer_cut(c->job.fixer) / 100u;
        out->crew = out->pay * campaign_payroll_pct(c) / 100u;
    }

    act = c->job.story;
    if (out->won && act &&
        campaign_story_part_won(c, STORY_ACTS[act - 1].parts)) {
        out->act_done = act;
        out->bonus = STORY_ACTS[act - 1].reward;
    }

    income = c->nuyen + out->pay + out->vault + out->bonus;
    costs = out->fixer + out->crew + out->medivac;
    c->nuyen = income > costs ? income - costs : 0;

    if (out->won) {
        campaign_contract_won(c, c->job.sec);
    }

    /* Everyone is patched up, and the heat cools a little overnight. */
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
        }
    }
    c->trace = c->trace > 25 ? (uint8_t)(c->trace - 25) : 0;
    c->vehicle.mishap = MISHAP_NONE;
    hub_drop_job(c);
    hub_next_day(c);
}
