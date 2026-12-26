/* The job. See mission.h. */
#include <string.h>

#include "mission.h"

/* Difficulty: enemy HP %, armor, attack, defense DC, and medivac fee %. */
static const uint16_t diff_hp[DIFF_COUNT] = { 80, 100, 125, 150 };
static const int8_t diff_armor[DIFF_COUNT] = { -1, 0, 1, 2 };
static const int8_t diff_atk[DIFF_COUNT] = { -1, 0, 1, 2 };
static const int8_t diff_dc[DIFF_COUNT] = { -2, 0, 1, 2 };

/* Defender HP and damage by security level, in percent. This evens out the
 * enemy tables' dips and spikes. It stops short of holding matched gear to the
 * design's 75-85% on NORMAL, which would leave HARD and above unwinnable and
 * punish any gear lag; see "make balance". The first two levels stay as they
 * are, for a new crew in its starting kit. */
static const uint8_t mission_threat[PG_MAX_SEC] =
    { 100, 100, 140, 120, 125, 105, 115, 95, 115, 105 };

static const uint8_t base_cost[DO_COUNT] = { 0, 12, 5, 6, 0, 0, 0, 0, 0 };
static const uint8_t hack_turns[DO_COUNT] = { 0, 2, 1, 1, 0, 0, 0, 0, 0 };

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
#define HEAVY_FRAGS     2      /* in a heavy's frag pack                   */
#define BREACH_TURRET   3      /* a breacher's extra on a turret...        */
#define BREACH_PIERCE   1      /* ...and through armor                     */
#define AP_PIERCE       3      /* both, again, with AP rounds              */
#define TECH_DMG        3      /* a techie's extra on a machine            */
#define SPILL_DMG       3      /* a heavy's fire catches a second guard    */
#define CLOAK_ARMOR     3
#define VOLLEY_DMG      8      /* a turned turret, each turn               */
#define VOLLEY_CRIT     4
#define IFF_TURNS       3      /* then it burns out                        */
#define STATUS_TURNS    3      /* how long a blind or a freeze lasts       */
#define CRIT_TURNS      2      /* longer on a natural 20                   */
#define TRACE_CLEAN     2      /* what a quick-hack leaves behind          */
#define TRACE_DENIED    6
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

/* The weakest of the rank and file is sealed out, so long as somebody is
 * left to fight. Returns the slot, or MIS_NONE. */
static uint8_t seal_out(Mission *m)
{
    uint8_t i, weakest = MIS_NONE, standing = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &m->foe[i];

        if (!f->hp) {
            continue;
        }
        ++standing;
        if (!f->is_tech &&
            CORP_ENEMY_TABLE[f->archetype].tier != PG_BOSS_TIER &&
            (weakest == MIS_NONE || f->hp < m->foe[weakest].hp)) {
            weakest = i;
        }
    }
    if (standing < 2 || weakest == MIS_NONE) {
        return MIS_NONE;
    }
    m->foe[weakest].hp = 0;
    return weakest;
}

static void enter_room(Mission *m, const Campaign *c)
{
    uint8_t i, first = MIS_NONE, turret;
    uint8_t final = m->room + 1 == m->def.room_count;

    memset(m->foe, 0, sizeof m->foe);
    m->turn = 0;
    m->turret_stun = 0;
    m->turret_ours = 0;
    memset(m->up, 0, sizeof m->up);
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

    /* Behind sealed doors, unless the room is cut off from the net. */
    if (m->locked && !(m->rule == RULE_AIRGAP && final)) {
        seal_out(m);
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

/* Who brought their own gear, and what the medic can do. */
static void pack_kit(Mission *m, const Campaign *c)
{
    uint8_t s;

    for (s = 0; s < SPEC_COUNT; ++s) {
        /* A cloak is only worth unpacking for a captive. */
        if (c->items[ITEM_AP_ROUNDS + s] && campaign_has_specialty(c, s) &&
            (s != SPEC_FACE || m->rule == RULE_VIP)) {
            m->kit |= (uint8_t)(1u << s);
        }
    }
    if (campaign_has_specialty(c, SPEC_MEDIC)) {
        m->revives = (uint8_t)(m->kit & (1u << SPEC_MEDIC) ? 2 : 1);
    }
    if (m->kit & (1u << SPEC_HEAVY)) {
        m->frags = HEAVY_FRAGS;
    }
}

static void map_site(Mission *m)
{
    uint8_t i;

    for (i = 0; i < m->def.room_count; ++i) {
        m->mapped |= (uint8_t)(1u << i);
    }
    /* The cold vault is not wired to anything outside. */
    if (m->rule == RULE_AIRGAP) {
        m->mapped &= (uint8_t)~(1u << (m->def.room_count - 1));
    }
}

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

    m->ram = m->ram_max = campaign_ram(c);

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
        }
    }
    m->phase = MIS_SCOUT;
    pack_kit(m, c);
    m->payload = c->job.payload;

    /* The backdoor is already in: nothing to do at the curb. */
    if (c->job.intel & INTEL_DONE) {
        m->scout_bonus = c->job.edge;
        m->alert = (c->job.intel & INTEL_ALERT) != 0;
        m->spoofed = (c->job.intel & INTEL_SPOOFED) != 0;
        if (c->job.intel & INTEL_MAPPED) {
            map_site(m);
        }
        mission_scout(m, c, 0);
    }
}

void mission_backdoor_config(Campaign *c, BitJumperConfig *cfg)
{
    campaign_hack_config(c, cfg, BJ_CTX_PRE_SCOUT, c->job.sec,
                         procgen_base_pay(c->job.sec));
    cfg->heat_pct = c->trace;
}

void mission_backdoor(Campaign *c, const BitJumperResult *r)
{
    uint8_t intel = INTEL_DONE;

    if (!c->job.active || (c->job.intel & INTEL_DONE) || !r->completed) {
        return;
    }
    campaign_apply_hack(c, r);
    if (c->job.corp == CORP_OMNIBANK) {
        add_trace(c, (uint8_t)(campaign_scale_trace(c, r->trace_delta) / 4));
    }
    c->job.data = (uint8_t)(r->reach / BJ_MARK_PCT);
    if (r->ram_discount_pct) {
        intel |= INTEL_MAPPED;            /* from the second mark */
    }
    c->job.intel = intel;
    c->job.edge = r->wave_skill_bonus > 0 ? (uint8_t)r->wave_skill_bonus : 0;
    c->job.payload = PAY_NONE;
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
    if (m->phase != MIS_SCOUT) {
        return;
    }
    if (r) {
        apply_hack(m, c, r);
        if (r->wave_skill_bonus > 0) {
            m->scout_bonus = (uint8_t)r->wave_skill_bonus;
        }
        if (r->ram_discount_pct) {
            map_site(m);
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

uint8_t mission_is_quickhack(uint8_t action)
{
    return action == DO_IFF || action == DO_OPTIC || action == DO_SERVO;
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

uint8_t mission_hack_time(const Mission *m, uint8_t action, uint8_t target)
{
    uint8_t turns = action < DO_COUNT ? hack_turns[action] : 0;

    /* Big ice takes longer. */
    if (target < MIS_FOES &&
        CORP_ENEMY_TABLE[m->foe[target].archetype].tier == PG_BOSS_TIER) {
        ++turns;
    }
    return turns;
}

static uint8_t free_slot(const Mission *m, uint8_t target)
{
    uint8_t i, slot = MIS_NONE;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (!m->up[i].action) {
            slot = i;
        } else if (m->up[i].target == target) {
            return MIS_NONE;            /* one at a time to each target    */
        }
    }
    return slot;
}

uint8_t mission_can_hack(const Mission *m, const Campaign *c, uint8_t action,
                         uint8_t target)
{
    const Foe *f;

    /* Jacked into the console, the netrunner can do nothing else. */
    if (m->phase != MIS_COMBAT || m->uploading ||
        !mission_is_quickhack(action) || target > MIS_TGT_TURRET ||
        mission_cost(m, action) > m->ram || free_slot(m, target) == MIS_NONE) {
        return 0;
    }
    if (target == MIS_TGT_TURRET) {
        if (!m->turret_hp || m->turret_ours) {
            return 0;
        }
        if (action == DO_IFF) {
            return owns_rom(c, ROM_IFF_FLIP) &&
                   (any_foe(m, 0) || any_foe(m, 1));
        }
        return action == DO_SERVO && !m->turret_stun &&
               owns_rom(c, ROM_SERVO_LOCK);
    }
    f = &m->foe[target];
    if (!f->hp) {
        return 0;
    }
    if (action == DO_OPTIC) {
        return !f->is_tech && !f->blinded && owns_rom(c, ROM_OPTIC_GLITCH);
    }
    return action == DO_SERVO && f->is_tech && !f->frozen &&
           owns_rom(c, ROM_SERVO_LOCK);
}

uint8_t mission_hack(Mission *m, const Campaign *c, uint8_t action,
                     uint8_t target)
{
    Upload *u;

    if (!mission_can_hack(m, c, action, target)) {
        return 0;
    }
    u = &m->up[free_slot(m, target)];
    u->action = action;
    u->target = target;
    u->time = u->left = mission_hack_time(m, action, target);
    u->cost = mission_cost(m, action);
    m->ram = (uint8_t)(m->ram - u->cost);
    return 1;
}

/* Everything that goes on a quick-hack's d20. */
static int8_t hack_mods(const Mission *m, const Campaign *c)
{
    int8_t mods = (int8_t)(campaign_deck_cpu(c) + campaign_deck_prog(c) +
                           m->scout_bonus + campaign_roll_mod(c->deck.gear));

    return mods;
}

static int8_t hack_dc(const Mission *m, const Campaign *c)
{
    return (int8_t)(campaign_node_dc(c, m->def.sec_level) + 1);
}

uint8_t mission_hack_odds(const Mission *m, const Campaign *c)
{
    int8_t need = (int8_t)(hack_dc(m, c) - hack_mods(m, c));

    if (need <= 2) {
        return 95;                      /* a 1 always fails                */
    }
    if (need >= 20) {
        return 5;                       /* and a 20 always lands           */
    }
    return (uint8_t)((21 - need) * 5);
}

/* Whether the installed payload would do anything here. */
static uint8_t payload_can(const Mission *m, const Campaign *c)
{
    uint8_t i;

    /* The air-gapped vault is out of reach. */
    if (m->rule == RULE_AIRGAP && m->room + 1 == m->def.room_count) {
        return 0;
    }
    switch (m->payload) {
    case PAY_BLACKOUT:
        return any_foe(m, 0);
    case PAY_KILLSWITCH:
        return any_foe(m, 1) || m->turret_hp;
    case PAY_TURNCOAT:
        return m->turret_hp && !m->turret_ours;
    case PAY_TRAUMA:
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            if (c->squad[i].level &&
                c->squad[i].hp < campaign_max_hp(c->squad[i].level)) {
                return 1;
            }
        }
        return 0;
    case PAY_LOCKDOWN:
        return !m->locked;
    default:
        return 0;
    }
}

/* Set it off. No RAM, no upload, no roll, and only once. */
static void payload_fire(Mission *m, Campaign *c)
{
    uint8_t i, half, max;

    say(m, EV_PAYLOAD, m->payload, 0, 0);
    switch (m->payload) {
    case PAY_BLACKOUT:
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && !m->foe[i].is_tech) {
                m->foe[i].blinded = STATUS_TURNS;
            }
        }
        break;
    case PAY_KILLSWITCH:
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && m->foe[i].is_tech) {
                m->foe[i].frozen = STATUS_TURNS;
            }
        }
        if (m->turret_hp && !m->turret_ours) {
            m->turret_stun = STATUS_TURNS;
        }
        break;
    case PAY_TURNCOAT:
        m->turret_ours = 255;            /* longer than any room lasts */
        m->turret_dmg = VOLLEY_DMG;
        m->turret_stun = 0;
        break;
    case PAY_TRAUMA:
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            if (!c->squad[i].level) {
                continue;
            }
            max = campaign_max_hp(c->squad[i].level);
            half = (uint8_t)(max / 2);
            if (c->squad[i].hp >= max) {
                continue;
            }
            c->squad[i].hp = (uint8_t)(max - c->squad[i].hp > half
                                       ? c->squad[i].hp + half : max);
            say(m, EV_REVIVE, 1, i, c->squad[i].hp);
        }
        break;
    case PAY_LOCKDOWN:
        m->locked = 1;
        m->alert = 0;
        m->swept = 1;                    /* the sweep never comes */
        i = seal_out(m);
        if (i != MIS_NONE) {
            say(m, EV_SEALED, 0, i, 0);
        }
        break;
    default:
        break;
    }
    m->payload = PAY_NONE;
}

uint8_t mission_can(const Mission *m, const Campaign *c, uint8_t action)
{
    uint8_t i;

    if (action == DO_ABORT) {
        return m->phase == MIS_COMBAT || m->phase == MIS_CLEARED;
    }
    if (m->phase != MIS_COMBAT) {
        return 0;
    }
    if (action == DO_WATCH) {
        return 1;
    }
    if (mission_is_quickhack(action)) {
        for (i = 0; i <= MIS_TGT_TURRET; ++i) {
            if (mission_can_hack(m, c, action, i)) {
                return 1;
            }
        }
        return 0;
    }
    /* It is already in place: an upload in progress does not stop it. */
    if (action == DO_PAYLOAD) {
        return payload_can(m, c);
    }
    if (m->uploading) {
        return 0;
    }
    switch (action) {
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

static void give_ram(Mission *m, uint8_t mu)
{
    uint16_t ram = (uint16_t)(m->ram + mu);

    m->ram = ram > m->ram_max ? m->ram_max : (uint8_t)ram;
}

/* The target went down with a hack still on its way. */
static void lose_upload(Mission *m, uint8_t target)
{
    uint8_t i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (m->up[i].action && m->up[i].target == target) {
            say(m, EV_HACK_LOST, target, 0, m->up[i].action);
            give_ram(m, m->up[i].cost);
            m->up[i].action = 0;
        }
    }
}

static void cancel_uploads(Mission *m)
{
    uint8_t i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (m->up[i].action) {
            give_ram(m, m->up[i].cost);
            m->up[i].action = 0;
        }
    }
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
        lose_upload(m, i);
    }
}

static void hurt_turret(Mission *m, uint8_t dmg)
{
    m->turret_hp = m->turret_hp > dmg ? (uint8_t)(m->turret_hp - dmg) : 0;
    if (!m->turret_hp) {
        m->turret_ours = 0;
        say(m, EV_TURRET_DOWN, 0, 0, 0);
        lose_upload(m, MIS_TGT_TURRET);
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

static uint8_t guards_up(const Mission *m)
{
    uint8_t i, n = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        n = (uint8_t)(n + (m->foe[i].hp && !m->foe[i].is_tech));
    }
    return n;
}

static void frag_burst(Mission *m, uint8_t seat)
{
    uint8_t i;

    say(m, EV_FRAG, seat, 0, FRAG_DMG);
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            m->foe[i].armor = m->foe[i].armor > 2
                ? (uint8_t)(m->foe[i].armor - 2) : 0;
            hurt_foe(m, i, FRAG_DMG);
        }
    }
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
    frag_burst(m, seat);
    return 1;
}

static void merc_turn(Mission *m, Campaign *c, uint8_t seat)
{
    const SquadMember *s = &c->squad[seat];
    Foe *f = 0;
    uint8_t target, roll, dmg, armor, pierce, spec, ap, i;
    int8_t total, dc;

    target = first_foe(m);
    if (target == MIS_NONE && (!m->turret_hp || m->turret_ours)) {
        return;
    }
    if (throw_emp(m, c, seat) || throw_frag(m, c, seat)) {
        return;
    }
    spec = campaign_specialty(s->name);
    ap = spec == SPEC_BREACHER && (m->kit & (1u << SPEC_BREACHER));
    if (spec == SPEC_HEAVY && m->frags && guards_up(m) >= 2) {
        --m->frags;
        frag_burst(m, seat);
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
    if (m->turret_hp && !m->turret_ours && m->def.corp_id == CORP_AETHER &&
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
        if (spec == SPEC_BREACHER) {
            dmg = (uint8_t)(dmg + BREACH_TURRET + (ap ? AP_PIERCE : 0));
        }
        say(m, EV_SHOT_TURRET, seat, 0, dmg);
        hurt_turret(m, dmg);
        return;
    }
    if (f->is_tech && c->items[ITEM_SPLICER] && !f->spliced) {
        f->spliced = 1;
        f->armor = f->armor > 2 ? (uint8_t)(f->armor - 2) : 0;
    }
    pierce = campaign_pierce(s);
    if (spec == SPEC_BREACHER) {
        pierce = (uint8_t)(pierce + BREACH_PIERCE + (ap ? AP_PIERCE : 0));
    } else if (spec == SPEC_TECHIE && f->is_tech) {
        dmg = (uint8_t)(dmg + TECH_DMG);
    }
    armor = f->armor > pierce ? (uint8_t)(f->armor - pierce) : 0;
    dmg = dmg > armor + 2 ? (uint8_t)(dmg - armor) : 2;
    say(m, EV_SHOT, seat, target, dmg);
    hurt_foe(m, target, dmg);

    /* Shock rounds drop a machine for a turn; a boss shrugs them off. */
    if (spec == SPEC_TECHIE && (m->kit & (1u << SPEC_TECHIE)) && f->is_tech &&
        f->hp && !f->frozen &&
        CORP_ENEMY_TABLE[f->archetype].tier != PG_BOSS_TIER) {
        f->frozen = 1;
    }
    if (spec == SPEC_HEAVY && !f->is_tech) {
        for (i = 0; i < MIS_FOES; ++i) {
            if (i != target && m->foe[i].hp && !m->foe[i].is_tech) {
                say(m, EV_SHOT, seat, i, SPILL_DMG);
                hurt_foe(m, i, SPILL_DMG);
                break;
            }
        }
    }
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

/* A face talks the captive into keeping their head down. */
static uint8_t shielded(const Mission *m, const Campaign *c, uint8_t seat,
                        uint8_t dmg)
{
    if (seat != MIS_VIP || !campaign_has_specialty(c, SPEC_FACE)) {
        return dmg;
    }
    dmg = (uint8_t)((dmg + 1) / 2);
    if (m->kit & (1u << SPEC_FACE)) {
        dmg = dmg > CLOAK_ARMOR ? (uint8_t)(dmg - CLOAK_ARMOR) : 1;
    }
    return dmg;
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
    if (f->is_tech && campaign_driver_has(c, DRV_PLATES)) {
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
    dmg = shielded(m, c, seat, dmg);
    say(m, EV_FOE_HIT, i, seat, dmg);
    hurt_seat(m, c, seat, dmg);
}

static void turret_turn(Mission *m, Campaign *c)
{
    uint8_t seat, armor, dmg;
    int8_t total;

    if (!m->turret_hp || m->turret_stun || m->turret_ours) {
        return;
    }
    seat = pick_victim(m, c);
    if (seat == MIS_NONE) {
        return;
    }
    total = (int8_t)(d20(m) + 2 + diff_atk[c->difficulty]);
    if (campaign_driver_has(c, DRV_PLATES)) {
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
    dmg = shielded(m, c, seat, dmg);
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

/* An upload arrives: roll for it. */
static void land(Mission *m, Campaign *c, Upload *u)
{
    uint8_t action = u->action, target = u->target;
    uint8_t roll = d20(m), trace, crit = roll == 20, ok, turns;
    int8_t total = (int8_t)(roll + hack_mods(m, c));
    uint8_t shown = total < 0 ? 0 : (uint8_t)total;

    u->action = 0;
    ok = total >= hack_dc(m, c);
    if (roll == 20) {
        ok = 1;
    } else if (roll == 1) {
        /* Spoofed plates eat one fumble a job; else Black ICE bites. */
        if (campaign_driver_has(c, DRV_PLATES) && !m->spoofed) {
            m->spoofed = 1;
        } else {
            ok = 0;
        }
    }
    trace = ok ? TRACE_CLEAN : TRACE_DENIED;
    if (roll == 1 && !ok) {
        trace = BJ_TRACE_FEEDBACK;
    }
    if (PG_GEAR_COND(c->deck.gear) == BJ_COND_JUNK && !below(m, 8)) {
        trace = (uint8_t)(trace + BJ_TRACE_GLITCH);
    }
    trace = campaign_scale_trace(c, trace);
    /* Omni-Bank traces a quarter faster. */
    if (m->def.corp_id == CORP_OMNIBANK) {
        trace = (uint8_t)(trace + trace / 4);
    }
    add_trace(c, trace);

    if (!ok) {                                    /* denied: half back */
        give_ram(m, (uint8_t)(u->cost - u->cost / 2));
        say(m, EV_HACK_FAIL, target, shown, action);
        return;
    }
    say(m, EV_HACK_OK, target, shown, action);
    turns = (uint8_t)(STATUS_TURNS + (crit ? CRIT_TURNS : 0));
    if (action == DO_OPTIC) {
        m->foe[target].blinded = turns;
    } else if (action == DO_IFF) {
        if (m->turret_ours < IFF_TURNS + crit) {
            m->turret_ours = (uint8_t)(IFF_TURNS + crit);
        }
        m->turret_dmg = (uint8_t)(VOLLEY_DMG + (crit ? VOLLEY_CRIT : 0));
        m->turret_stun = 0;
    } else if (target == MIS_TGT_TURRET) {
        m->turret_stun = turns;
    } else {
        m->foe[target].frozen = turns;
    }
}

static void netrunner_turn(Mission *m, Campaign *c, uint8_t action,
                           const BitJumperResult *r)
{
    uint8_t i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (m->up[i].action && !--m->up[i].left) {
            land(m, c, &m->up[i]);
        }
    }

    switch (action) {
    case DO_CONSOLE:
        if (!r) {
            return;
        }
        apply_hack(m, c, r);
        if (!r->ram_discount_pct) {
            say(m, EV_HACK_FAIL, 0, 0, action);
            return;
        }
        say(m, EV_HACK_OK, 0, 0, action);
        /* The broadcast takes time to send; the duel ends on the spot. */
        m->uploading = m->rule == RULE_BOSS ? 1 : MIS_UPLINK_TURNS;
        break;
    case DO_BATTERY:
        --c->items[ITEM_RAM_BATTERY];
        give_ram(m, BATTERY_MU);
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
    case DO_PAYLOAD:
        payload_fire(m, c);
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

/* The turret the netrunner turned: it fires on its owners, then burns out. */
static void turncoat_turn(Mission *m)
{
    uint8_t target;

    if (!m->turret_ours) {
        return;
    }
    target = first_foe(m);
    if (target != MIS_NONE) {
        say(m, EV_TURNCOAT, 0, target, m->turret_dmg);
        hurt_foe(m, target, m->turret_dmg);
    }
    if (!--m->turret_ours || first_foe(m) == MIS_NONE) {
        m->turret_ours = 0;
        m->turret_hp = 0;
        say(m, EV_TURRET_DOWN, 0, 0, 0);
    }
}

static void end_room(Mission *m, const Campaign *c)
{
    cancel_uploads(m);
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

/* A medic on their feet gets one of the downed back up, at half. */
static void medic_turn(Mission *m, Campaign *c)
{
    uint8_t i, medic = 0, down = MIS_NONE;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i)) {
            medic |= campaign_specialty(c->squad[i].name) == SPEC_MEDIC;
        } else if (c->squad[i].level && down == MIS_NONE) {
            down = i;
        }
    }
    if (!m->revives || !medic || down == MIS_NONE) {
        return;
    }
    --m->revives;
    c->squad[down].hp = (uint8_t)(campaign_max_hp(c->squad[down].level) / 2);
    say(m, EV_REVIVE, 0, down, c->squad[down].hp);
}

void mission_turn(Mission *m, Campaign *c, uint8_t action,
                  const BitJumperResult *r)
{
    uint8_t i;

    m->events = 0;
    if (mission_is_quickhack(action) || !mission_can(m, c, action)) {
        return;
    }
    if (action == DO_ABORT) {
        cancel_uploads(m);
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
    turncoat_turn(m);
    for (i = 0; i < MIS_FOES; ++i) {
        foe_turn(m, c, i);
    }
    turret_turn(m, c);
    medic_turn(m, c);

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
    give_ram(m, campaign_deck_tier(c) >= 3 ? 2 : 1);

    if (m->rule == RULE_TIMED_SWEEP && !m->swept &&
        m->total_turns > MIS_SWEEP_TURNS) {
        m->swept = 1;
        add_trace(c, MIS_SWEEP_TRACE);
        say(m, EV_SWEEP, 0, 0, 0);
    }

    if (!mission_crew_standing(c)) {
        cancel_uploads(m);
        m->phase = MIS_LOST;
        say(m, EV_WIPE, 0, 0, 0);
        return;
    }

    if (m->console) {
        if (m->uploading && !--m->uploading) {
            say(m, EV_UPLINK, 0, 0, 0);
            end_room(m, c);              /* the rest break and run */
        } else if (!(m->turn & 1) && !m->locked) {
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

const char *mission_room_name_at(const Mission *m, uint8_t room)
{
    if (m->story) {
        return story_map(m->story, m->part)->room[room].name;
    }
    if (room + 1 == m->def.room_count) {
        return "VAULT CPU";
    }
    return room_names[m->def.corp_id][room % 3];
}

const char *mission_room_name(const Mission *m)
{
    return mission_room_name_at(m, m->room);
}

/* --- settling up ---------------------------------------------------------- */

/* The C64 keeps settling up with the hub's code, not the fight's. */
#ifdef GW_OVERLAYS
#pragma code-name(push, "OVERLAY1")
#pragma rodata-name(push, "OVERLAY1")
#endif

/* Down here with its one user, so both land in the same overlay. */
static const uint16_t diff_doc[DIFF_COUNT] = { 75, 100, 125, 150 };

/* Salvage goes to the stash; with no room for it, the fence takes it.
 * Returns the cash that brought in. */
static uint32_t take_gear(Campaign *c, uint8_t gear, uint8_t *sold)
{
    uint32_t cash = 0;

    *sold = 0;
    if (!campaign_stash_add(c, gear)) {
        *sold = 1;
        cash = hub_sell_price(gear);
    }
    return cash;
}

void mission_act_prize(Campaign *c, uint8_t act, uint8_t captive_alive,
                       Tally *out)
{
    switch (act) {
    case 1:
        out->prize_rom = ROM_SID_BLACK_ICE;
        break;
    case 2:
        out->prize_autorun = 2;
        if (c->deck.autorun_tier < 2) {
            c->deck.autorun_tier = 2;
        }
        break;
    case 3:
        out->prize_rom = ROM_SID_ZERO_COOL;
        if (captive_alive) {
            out->prize_care = 1;
            c->perks |= PERK_FREE_CARE;
        }
        break;
    case 4:
        out->prize_rom = ROM_SID_GHOST_DUB;
        out->prize_gear = PG_GEAR(GEAR_DECK, 4, BJ_COND_WORN);
        out->bonus += take_gear(c, out->prize_gear, &out->prize_sold);
        break;
    default:
        break;
    }
    if (out->prize_rom) {
        hub_give_rom(c, out->prize_rom);
    }
}

/* The vault rack: cash, salvage or software, as the contract was rolled.
 * Software and hardware need the deck to open the rack; the mule can only
 * drag out half the paydata. */
static void open_vault(const Mission *m, Campaign *c, Tally *out)
{
    uint32_t cash = campaign_contract_pay(c, m->def.vault_bonus);
    uint8_t sold;

    if (!m->vault) {
        return;
    }
    if (m->vault == 2) {
        out->cache = CACHE_MULE;
        out->vault = cash / 2;
        return;
    }
    out->cache_item = m->def.loot_item_id;
    if (m->def.loot_drop_type == LOOT_GEAR) {
        out->vault = take_gear(c, out->cache_item, &sold);
        out->cache = sold ? CACHE_GEAR_SOLD : CACHE_GEAR;
    } else if (m->def.loot_drop_type == LOOT_ROM) {
        if (hub_give_rom(c, out->cache_item)) {
            out->cache = CACHE_ROM;
        } else {
            out->cache = CACHE_ROM_SPARE;
            out->vault = cash;
        }
    } else {
        out->cache = CACHE_CASH;
        out->vault = cash;
    }
}

/* Cred, XP and levels for a job won, noting who went up. */
static void progress(Campaign *c, Tally *out)
{
    uint8_t level[CAM_SQUAD_MAX];
    uint8_t runner = c->netrunner.level;
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        level[i] = c->squad[i].level;
    }
    out->xp = c->job.sec;
    campaign_contract_won(c, c->job.sec);
    if (c->netrunner.level > runner) {
        out->levelled |= 1;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level > level[i]) {
            out->levelled |= (uint8_t)(2 << i);
        }
    }
}

void mission_settle(const Mission *m, Campaign *c, Tally *out)
{
    uint32_t income, costs;
    uint8_t i, act, unlocked, districts;

    memset(out, 0, sizeof *out);
    out->won = m->phase == MIS_WON;
    out->siphon = m->siphon;
    out->cred = c->cred;
    out->trace = c->trace;
    unlocked = campaign_story_unlocked(c);
    districts = hub_districts(c);

    /* What went in with them does not come back. */
    for (i = 0; i < SPEC_COUNT; ++i) {
        if ((m->kit & (1u << i)) && c->items[ITEM_AP_ROUNDS + i]) {
            --c->items[ITEM_AP_ROUNDS + i];
        }
    }

    /* Act III's prize first: its free care covers this very job. */
    act = c->job.story;
    if (out->won && act &&
        campaign_story_part_won(c, STORY_ACTS[act - 1].parts)) {
        out->act_done = act;
        out->bonus = STORY_ACTS[act - 1].reward;
        mission_act_prize(c, act, m->vip_max && m->vip_hp, out);
    }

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
    if (c->perks & PERK_FREE_CARE) {
        out->free_care = 1;
        out->medivac = 0;
    }

    if (out->won) {
        out->pay = hub_pay(c, c->job.sec);
        /* A face on a live extraction talks the client up a fifth. */
        if (!c->job.story && m->def.objective_type == OBJ_VIP_EXTRACT &&
            campaign_has_specialty(c, SPEC_FACE)) {
            out->pay += out->pay / 5;
        }
        open_vault(m, c, out);
        /* A captive walked out alive doubles the fee. */
        if (m->vip_max && m->vip_hp) {
            out->pay *= 2;
        }
    } else if (m->aborted && campaign_driver_has(c, DRV_EXTRACT)) {
        out->hot = 1;
        out->pay = hub_pay(c, c->job.sec) / 4;
    }
    if (out->won || out->hot) {
        out->fixer_pct = hub_fixer_cut(c->job.fixer);
        out->crew_pct = campaign_payroll_pct(c);
        out->driver_pct = campaign_driver_cut(c);
        out->fixer = out->pay * out->fixer_pct / 100u;
        out->crew = out->pay * out->crew_pct / 100u;
        out->driver = out->pay * out->driver_pct / 100u;
    }
    if (campaign_driver_has(c, DRV_EXPENSES)) {
        out->expenses = DRV_EXPENSE;
    }

    income = c->nuyen + out->pay + out->vault + out->bonus;
    costs = out->fixer + out->crew + out->driver + out->expenses +
            out->medivac;
    c->nuyen = income > costs ? income - costs : 0;

    if (out->won) {
        progress(c, out);
        i = c->driver.level;
        out->driver_new = campaign_driver_gain(c, c->job.sec);
        if (c->driver.level > i) {
            out->driver_up = c->driver.level;
        }
    }
    if (campaign_story_unlocked(c) != unlocked) {
        out->new_act = campaign_story_unlocked(c);
    }
    if (hub_districts(c) > districts) {
        out->new_district = hub_districts(c);
    }

    /* Those laid up before are a job closer; whoever went down goes home. */
    campaign_rest(c);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        out->was[i] = c->squad[i];
        if (c->squad[i].level && !c->squad[i].hp) {
            out->laid |= (uint8_t)(1 << i);
            campaign_lay_up(c, i);
        }
    }

    /* Everyone is patched up, and the night cools the heat a little. */
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
        }
    }
    hub_drop_job(c);
    hub_next_day(c);
}

#ifdef GW_OVERLAYS
#pragma code-name(pop)
#pragma rodata-name(pop)
#endif
