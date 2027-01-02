/* Campaign state and saves. See campaign.h. */
#include <string.h>

#include "campaign.h"

/* Index 0 is unused: tiers and levels count from 1. */
static const uint8_t weapon_dmg[6]    = { 0, 6, 8, 10, 11, 15 };
static const uint8_t weapon_pierce[6] = { 0, 0, 0, 1, 2, 5 };
static const uint8_t level_cut[6]     = { 0, 8, 11, 14, 18, 22 };
static const uint16_t level_xp[6]     = { 0, 0, 10, 25, 50, 90 };
static const uint8_t deck_ram[6]      = { 0, 12, 16, 24, 32, 40 };
static const uint8_t deck_prog[6]     = { 0, 1, 1, 2, 2, 3 };
static const uint8_t fixer_level[CAM_BROKERS] = { 1, 3, 4 };
static const uint8_t fixer_needs[CAM_BROKERS] = { 3, 4, 5 };

static const uint8_t driver_pct[6]    = { 0, 4, 5, 6, 8, 10 };

/* By enum Difficulty. */
static const int8_t diff_dc[DIFF_COUNT]   = { -2, 0, 1, 2 };
static const uint8_t diff_pay[DIFF_COUNT] = { 120, 100, 125, 150 };

static void copy_name(char *to, const char *from, const char *fallback)
{
    uint8_t i;
    uint8_t n = 0;

    if (!from || !from[0]) {
        from = fallback;
    }
    for (i = 0; from[i] && n < CAM_NAME_LEN - 1; ++i) {
        if ((uint8_t)from[i] >= 0x20) {
            to[n++] = from[i];
        }
    }
    while (n < CAM_NAME_LEN) {
        to[n++] = 0;
    }
}

/* --- the driver ----------------------------------------------------------- */

void campaign_driver_set(Driver *d, const char *name, uint8_t level,
                         uint16_t traits, uint16_t hidden)
{
    memset(d, 0, sizeof *d);
    copy_name(d->name, name, "PIP");
    d->level = level;
    d->xp = level_xp[level];
    d->traits = traits;
    d->hidden = hidden;
}

/* Who a new game starts with: one perk, and one bad habit to find. */
static void rookie_driver(Campaign *c)
{
    campaign_driver_set(&c->driver, "PIP", 1, DRV_EXTRACT,
                        (c->world & 1u) ? DRV_SKIMS : DRV_EXPENSES);
}

uint8_t campaign_driver_has(const Campaign *c, uint16_t trait)
{
    return (c->driver.traits & trait) != 0;
}

uint8_t campaign_driver_rate(const Driver *d)
{
    uint8_t pct = driver_pct[d->level];

    if (d->traits & DRV_SKIMS) {
        pct = (uint8_t)(pct + DRV_SKIM_PCT);
    }
    return pct;
}

uint8_t campaign_driver_cut(const Campaign *c)
{
    uint8_t pct = campaign_driver_rate(&c->driver);
    uint8_t room = (uint8_t)(CAM_PAYROLL_CAP - campaign_payroll_pct(c));

    return pct < room ? pct : room;
}

uint16_t campaign_driver_gain(Campaign *c, uint8_t xp)
{
    Driver *d = &c->driver;
    uint16_t before = d->traits, bit;
    uint8_t level, i, start;

    d->xp = (uint16_t)(d->xp + xp);
    level = campaign_level_for_xp(d->xp);
    while (d->level < level) {
        ++d->level;
        if (d->level == 2 || d->level == 4) {
            bit = (uint16_t)(d->hidden & (uint16_t)(0u - d->hidden));
            d->hidden = (uint16_t)(d->hidden ^ bit);
            d->traits = (uint16_t)(d->traits | bit);
            continue;
        }
        start = (uint8_t)(((d->name[0] & 0x7F) + d->level) % 5);
        for (i = 0; i < 5; ++i) {
            bit = (uint16_t)(1u << ((start + i) % 5));
            if (!(d->traits & bit)) {
                d->traits = (uint16_t)(d->traits | bit);
                break;
            }
        }
    }
    return (uint16_t)(d->traits & (uint16_t)~before);
}

void campaign_new(Campaign *c, const char *handle, uint8_t skill_flag,
                  uint8_t difficulty, uint16_t seed)
{
    memset(c, 0, sizeof *c);
    c->nuyen = CAM_START_NUYEN;
    c->difficulty = difficulty < DIFF_COUNT ? difficulty : DIFF_NORMAL;
    c->seed = seed;
    c->world = (uint16_t)(seed ^ 0x5D1Cu);
    c->day = 1;
    c->programs = 1u << BJ_ATK_PULSE;
    c->payloads = 1u << PAY_BLACKOUT;

    copy_name(c->netrunner.handle, handle, "ZERO");
    c->netrunner.level = 1;
    c->netrunner.ref = CAM_START_REF;
    c->netrunner.skill_flags =
        skill_flag == BJ_SKILL_RIG_JOCKEY || skill_flag == BJ_SKILL_LATENCY ||
        skill_flag == BJ_SKILL_BUFFER ? skill_flag : BJ_SKILL_CARRIER_STAB;

    c->deck.gear = CAM_STARTER_DECK;
    c->deck.roms = (uint16_t)((1u << ROM_IFF_FLIP) | (1u << ROM_GROUND_SLAM));
    c->deck.daemon_slots[BJ_DMN_SLAM] = 1;
    c->deck.sid_track = BJ_SID_HANDSHAKE;
    c->deck.attack_program = BJ_ATK_PULSE;
    c->deck.autorun_tier = 1;
    c->deck.safe_trace = 1;

    c->vehicle.chassis = 1;
    rookie_driver(c);
}

uint16_t campaign_next_seed(Campaign *c)
{
    c->seed = (uint16_t)(c->seed * 25173u + 13849u);
    return c->seed;
}

/* --- vehicle -------------------------------------------------------------- */

uint8_t campaign_mod_slots(const Campaign *c)
{
    return c->vehicle.chassis;
}

uint8_t campaign_install_mod(Campaign *c, uint8_t mod)
{
    uint8_t used = 0;
    uint8_t bit;

    if (!(mod & VAN_ALL_MODS) || (c->vehicle.mods & mod)) {
        return 0;
    }
    for (bit = 1; bit <= VAN_LOOT_MULE; bit <<= 1) {
        used = (uint8_t)(used + ((c->vehicle.mods & bit) != 0));
    }
    if (used >= campaign_mod_slots(c)) {
        return 0;
    }
    c->vehicle.mods |= mod;
    return 1;
}

/* --- squad ---------------------------------------------------------------- */

uint8_t campaign_specialty(const char *name)
{
    uint8_t h = 0;

    while (*name) {
        /* The low seven bits, so that PETSCII gives the same trade. */
        h = (uint8_t)(h * 10 + (*name++ & 0x7F));
    }
    return (uint8_t)(h % SPEC_COUNT);
}

/* 0..4 from the name, mixed so the two do not go together. */
static uint8_t knack(const char *name, uint8_t mul, uint8_t h)
{
    while (*name) {
        /* The low seven bits, so that PETSCII gives the same knack. */
        h = (uint8_t)(h * mul + (*name++ & 0x7F));
    }
    return (uint8_t)((h >> 2) % 5);
}

uint8_t campaign_search(const char *name, uint8_t level)
{
    return (uint8_t)(knack(name, 7, 16) + level / 2);
}

uint8_t campaign_locks(const char *name, uint8_t level)
{
    return (uint8_t)(knack(name, 3, 3) + level / 2);
}

uint8_t campaign_cyber(const Campaign *c, const char *name, uint8_t level)
{
    uint16_t h = c->world;
    uint8_t first, second;

    if (level < CYB_FIRST) {
        return 0;
    }
    while (*name) {
        /* The low seven bits, so that PETSCII gives the same cyberware. */
        h = (uint16_t)(h * 33u + (*name++ & 0x7F));
    }
    h = (uint16_t)((h ^ (h >> 7)) * 25173u + 13849u);
    h = (uint16_t)((h ^ (h >> 7)) * 25173u + 13849u);
    first = (uint8_t)((h >> 8) % CYB_COUNT);
    if (level < CYB_SECOND) {
        return (uint8_t)(1u << first);
    }
    h = (uint16_t)((h ^ (h >> 7)) * 25173u + 13849u);
    second = (uint8_t)((first + 1 + (h >> 8) % (CYB_COUNT - 1)) % CYB_COUNT);
    return (uint8_t)((1u << first) | (1u << second));
}

uint8_t campaign_has_specialty(const Campaign *c, uint8_t spec)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level &&
            campaign_specialty(c->squad[i].name) == spec) {
            return 1;
        }
    }
    return 0;
}

uint8_t campaign_max_hp(uint8_t level)
{
    return (uint8_t)(14 + level * 4);
}

uint8_t campaign_attack(uint8_t level)
{
    return (uint8_t)(1 + level);
}

uint8_t campaign_damage(const SquadMember *m)
{
    return (uint8_t)(weapon_dmg[PG_GEAR_TIER(m->weapon)] + m->level / 2);
}

uint8_t campaign_pierce(const SquadMember *m)
{
    return weapon_pierce[PG_GEAR_TIER(m->weapon)];
}

uint8_t campaign_armor(const SquadMember *m)
{
    return PG_GEAR_TIER(m->armor);      /* armor value equals tier */
}

uint8_t campaign_cut_pct(uint8_t level)
{
    return level <= CAM_LEVEL_MAX ? level_cut[level] : 0;
}

uint8_t campaign_payroll_pct(const Campaign *c)
{
    uint8_t total = 0;
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        total = (uint8_t)(total + campaign_cut_pct(c->squad[i].level));
    }
    return total > CAM_PAYROLL_CAP ? CAM_PAYROLL_CAP : total;
}

static uint8_t hired(const Campaign *c)
{
    uint8_t n = 0;
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n = (uint8_t)(n + (c->squad[i].level != 0));
    }
    return n;
}

uint8_t campaign_hire(Campaign *c, const char *name, uint8_t level)
{
    SquadMember *m;
    uint8_t i;

    if (level < 1 || level > CAM_LEVEL_MAX || hired(c) >= CAM_SQUAD_MAX) {
        return CAM_NO_SEAT;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &c->squad[i];
        if (!m->level) {
            copy_name(m->name, name, "MERC");
            m->level = level;
            m->xp = level_xp[level];
            m->hp = campaign_max_hp(level);
            m->weapon = CAM_STARTER_WEAPON;
            m->armor = CAM_STARTER_ARMOR;
#ifdef CAM_POCKETS
            memset(m->pocket, 0, CAM_POCKETS);
#endif
            return i;
        }
    }
    return CAM_NO_SEAT;
}

static uint8_t stash_room(const Campaign *c)
{
    uint8_t n = 0;
    uint8_t i;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        n = (uint8_t)(n + !c->stash[i]);
    }
    return n;
}

/* --- the phone ------------------------------------------------------------ */

uint8_t campaign_contacts(const Campaign *c)
{
    uint8_t n = 0;

    while (n < CAM_CONTACTS && c->contacts[n].level) {
        ++n;
    }
    return n;
}

uint8_t campaign_drivers(const Campaign *c)
{
    uint8_t n = 0;

    while (n < CAM_DRIVERS && c->drivers[n].level) {
        ++n;
    }
    return n;
}

uint8_t campaign_knows(const Campaign *c, const char *name)
{
    uint8_t i;

    for (i = 0; i < CAM_CONTACTS; ++i) {
        if (c->contacts[i].level && !strcmp(c->contacts[i].name, name)) {
            return 1;
        }
    }
    return 0;
}

uint8_t campaign_knows_driver(const Campaign *c, const char *name)
{
    uint8_t i;

    for (i = 0; i < CAM_DRIVERS; ++i) {
        if (c->drivers[i].level && !strcmp(c->drivers[i].name, name)) {
            return 1;
        }
    }
    return 0;
}

static void forget(Campaign *c, uint8_t i)
{
    for (; i + 1 < CAM_CONTACTS; ++i) {
        c->contacts[i] = c->contacts[i + 1];
    }
    memset(&c->contacts[CAM_CONTACTS - 1], 0, sizeof c->contacts[0]);
}

/* A full phone loses the number of the least seasoned. */
static void remember(Campaign *c, const SquadMember *m, uint8_t away,
                     uint8_t weapon, uint8_t armor)
{
    /* Anything left in a pocket goes along: see empty_pockets(). */
    uint8_t n = campaign_contacts(c), i, worst = 0;
    Contact *to;

    if (n == CAM_CONTACTS) {
        for (i = 1; i < n; ++i) {
            if (c->contacts[i].xp < c->contacts[worst].xp) {
                worst = i;
            }
        }
        forget(c, worst);
        --n;
    }
    to = &c->contacts[n];
    memcpy(to->name, m->name, CAM_NAME_LEN);
    to->level = m->level;
    to->xp = m->xp;
    to->away = away;
    to->weapon = weapon;
    to->armor = armor;
#ifdef CAM_POCKETS
    memcpy(to->pocket, m->pocket, CAM_POCKETS);
#endif
}

#ifdef CAM_POCKETS
/* As far as there is room in the stash. */
static void empty_pockets(Campaign *c, SquadMember *m)
{
    uint8_t i;

    for (i = 0; i < CAM_POCKETS; ++i) {
        if (m->pocket[i] && campaign_stash_add(c, m->pocket[i])) {
            m->pocket[i] = 0;
        }
    }
}

static uint8_t pocketed(const SquadMember *m)
{
    return (uint8_t)((m->pocket[0] != 0) + (m->pocket[1] != 0));
}
#endif

uint8_t campaign_call(Campaign *c, uint8_t i)
{
    const Contact *k;
    uint8_t seat;

    if (i >= campaign_contacts(c) || c->contacts[i].away) {
        return CAM_NO_SEAT;
    }
    k = &c->contacts[i];
    seat = campaign_hire(c, k->name, k->level);
    if (seat != CAM_NO_SEAT) {
        c->squad[seat].xp = k->xp;
        c->squad[seat].weapon = k->weapon;
        c->squad[seat].armor = k->armor;
#ifdef CAM_POCKETS
        memcpy(c->squad[seat].pocket, k->pocket, CAM_POCKETS);
#endif
        forget(c, i);
    }
    return seat;
}

uint8_t campaign_call_driver(Campaign *c, uint8_t i)
{
    Driver d;

    if (i >= campaign_drivers(c)) {
        return 0;
    }
    d = c->drivers[i];
    c->drivers[i] = c->driver;
    c->driver = d;
    return 1;
}

void campaign_new_wheel(Campaign *c, const Driver *d)
{
    uint8_t n = campaign_drivers(c), i, worst = 0;

    if (n == CAM_DRIVERS) {
        for (i = 1; i < n; ++i) {
            if (c->drivers[i].xp < c->drivers[worst].xp) {
                worst = i;
            }
        }
        for (i = worst; i + 1 < CAM_DRIVERS; ++i) {
            c->drivers[i] = c->drivers[i + 1];
        }
        n = CAM_DRIVERS - 1;
    }
    c->drivers[n] = c->driver;
    c->driver = *d;
}

void campaign_lay_up(Campaign *c, uint8_t seat)
{
    SquadMember *m;

    if (seat >= CAM_SQUAD_MAX || !c->squad[seat].level) {
        return;
    }
    m = &c->squad[seat];
    /* Their kit stays with the crew, for whoever stands in. With no room in
     * the stash, it goes with them. */
    if (m->weapon != CAM_STARTER_WEAPON && campaign_stash_add(c, m->weapon)) {
        m->weapon = CAM_STARTER_WEAPON;
    }
    if (m->armor != CAM_STARTER_ARMOR && campaign_stash_add(c, m->armor)) {
        m->armor = CAM_STARTER_ARMOR;
    }
#ifdef CAM_POCKETS
    empty_pockets(c, m);
#endif
    remember(c, m, CAM_LAID_UP, m->weapon, m->armor);
    memset(m, 0, sizeof *m);
}

void campaign_rest(Campaign *c)
{
    uint8_t i;

    for (i = 0; i < CAM_CONTACTS; ++i) {
        if (c->contacts[i].away) {
            --c->contacts[i].away;
        }
    }
}

uint8_t campaign_fire(Campaign *c, uint8_t seat)
{
    SquadMember *m;
    uint8_t keep;

    if (seat >= CAM_SQUAD_MAX || !c->squad[seat].level) {
        return 0;
    }
    m = &c->squad[seat];
    keep = (uint8_t)((m->weapon != CAM_STARTER_WEAPON) +
                     (m->armor != CAM_STARTER_ARMOR));
#ifdef CAM_POCKETS
    keep = (uint8_t)(keep + pocketed(m));
#endif
    if (keep > stash_room(c)) {
        return 0;
    }
    if (m->weapon != CAM_STARTER_WEAPON) {
        campaign_stash_add(c, m->weapon);
    }
    if (m->armor != CAM_STARTER_ARMOR) {
        campaign_stash_add(c, m->armor);
    }
#ifdef CAM_POCKETS
    empty_pockets(c, m);
#endif
    remember(c, m, 0, CAM_STARTER_WEAPON, CAM_STARTER_ARMOR);
    memset(m, 0, sizeof *m);
    return 1;
}

#ifdef CAM_POCKETS
/* What somebody of this name could have on them. */
static uint8_t carries(const char *name)
{
    return campaign_specialty(name) == SPEC_HEAVY ? CAM_CARRY_HEAVY
                                                  : CAM_CARRY;
}
#endif

#if !defined(__CC65__) || defined(GW_C64)    /* no room in the tests */
/* What the rolls and the damage make of it, near enough. */
static int8_t gear_rank(uint8_t gear)
{
    uint8_t cond = PG_GEAR_COND(gear);

    return (int8_t)(2 * PG_GEAR_TIER(gear) -
                    (cond == BJ_COND_JUNK ? 3 : cond == BJ_COND_WORN));
}

uint8_t campaign_replace(Campaign *c, uint8_t seat, uint8_t i,
                         const char *name, uint8_t level)
{
    uint8_t known = i < campaign_contacts(c), spare[2], n = 0, k, s;
    SquadMember old, in;
#ifdef CAM_POCKETS
    uint8_t load;
#endif

    if (seat >= CAM_SQUAD_MAX || !c->squad[seat].level) {
        return 0;
    }
    old = c->squad[seat];
    in = old;
    if (!known) {
        in.weapon = CAM_STARTER_WEAPON;
        in.armor = CAM_STARTER_ARMOR;
    } else {
        in.weapon = c->contacts[i].weapon;
        in.armor = c->contacts[i].armor;
    }
    if (gear_rank(old.weapon) > gear_rank(in.weapon)) {
        spare[0] = in.weapon;
        in.weapon = old.weapon;
    } else {
        spare[0] = old.weapon;
    }
    if (gear_rank(old.armor) > gear_rank(in.armor)) {
        spare[1] = in.armor;
        in.armor = old.armor;
    } else {
        spare[1] = old.armor;
    }
    for (k = 0; k < 2; ++k) {                /* handouts are left behind */
        n = (uint8_t)(n + (spare[k] != CAM_STARTER_WEAPON &&
                           spare[k] != CAM_STARTER_ARMOR));
    }
#ifdef CAM_POCKETS
    /* What was in the pockets stays too, as far as the new one can carry it.
     * What they bring themselves, if anything, goes to the stash. */
    load = known ? carries(c->contacts[i].name) : carries(name);
    for (k = 0; k < CAM_POCKETS; ++k) {
        if (in.pocket[k] && campaign_load_of(&in) > load) {
            in.pocket[k] = 0;
            ++n;
        }
        n = (uint8_t)(n + (known && c->contacts[i].pocket[k]));
    }
#endif
    if (n > stash_room(c)) {
        return 0;
    }
    c->squad[seat].level = 0;
    s = known ? campaign_call(c, i) : campaign_hire(c, name, level);
    if (s == CAM_NO_SEAT) {
        c->squad[seat] = old;
        return 0;
    }
    if (s != seat) {                         /* an open one came first */
        c->squad[seat] = c->squad[s];
        memset(&c->squad[s], 0, sizeof c->squad[s]);
    }
    c->squad[seat].weapon = in.weapon;
    c->squad[seat].armor = in.armor;
#ifdef CAM_POCKETS
    empty_pockets(c, &c->squad[seat]);
    for (k = 0; k < CAM_POCKETS; ++k) {
        c->squad[seat].pocket[k] = in.pocket[k];
        if (old.pocket[k] != in.pocket[k]) {
            campaign_stash_add(c, old.pocket[k]);
        }
        old.pocket[k] = 0;
    }
#endif
    for (k = 0; k < 2; ++k) {
        if (spare[k] != CAM_STARTER_WEAPON && spare[k] != CAM_STARTER_ARMOR) {
            campaign_stash_add(c, spare[k]);
        }
    }
    remember(c, &old, 0, CAM_STARTER_WEAPON, CAM_STARTER_ARMOR);
    return 1;
}
#endif

/* --- gear ----------------------------------------------------------------- */

static uint8_t valid_gear(uint8_t gear, uint8_t kind)
{
    return PG_GEAR_KIND(gear) == kind && PG_GEAR_TIER(gear) >= 1 &&
           PG_GEAR_TIER(gear) <= 5 && PG_GEAR_COND(gear) <= BJ_COND_JUNK;
}

static uint8_t any_gear(uint8_t gear)
{
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        return 1;
    }
#endif
    return PG_GEAR_KIND(gear) < GEAR_KINDS &&
           valid_gear(gear, PG_GEAR_KIND(gear));
}

int8_t campaign_roll_mod(uint8_t gear)
{
    uint8_t cond = PG_GEAR_COND(gear);

    return cond == BJ_COND_JUNK ? BJ_JUNK_ROLL_MOD
         : cond == BJ_COND_WORN ? BJ_WORN_ROLL_MOD : 0;
}

uint8_t campaign_stash_add(Campaign *c, uint8_t gear)
{
    uint8_t i;

    if (!any_gear(gear)) {
        return 0;
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        if (!c->stash[i]) {
            c->stash[i] = gear;
            return 1;
        }
    }
    return 0;
}

uint8_t campaign_equip(Campaign *c, uint8_t stash_index, uint8_t seat)
{
    uint8_t *slot;
    uint8_t item;
    uint8_t kind;

    if (stash_index >= CAM_STASH_MAX || !c->stash[stash_index]) {
        return 0;
    }
    item = c->stash[stash_index];
    kind = PG_GEAR_KIND(item);
    if (kind == GEAR_DECK) {
        slot = &c->deck.gear;
    } else {
        if (seat >= CAM_SQUAD_MAX || !c->squad[seat].level) {
            return 0;
        }
        slot = kind == GEAR_WEAPON ? &c->squad[seat].weapon
                                   : &c->squad[seat].armor;
    }
#ifdef CAM_POCKETS
    if (campaign_is_pocket(item)) {
        return 0;                        /* it takes a pocket: see below */
    }
    if (kind == GEAR_ARMOR) {
        SquadMember as = c->squad[seat];
        uint8_t i, out = 0;

        as.armor = item;
        for (i = CAM_POCKETS; i-- > 0 && campaign_load_of(&as) >
                                         campaign_carry(&as);) {
            out = (uint8_t)(out + (as.pocket[i] != 0));
            as.pocket[i] = 0;
        }
        if (out > stash_room(c)) {
            return 0;
        }
        for (i = 0; i < CAM_POCKETS; ++i) {
            if (!as.pocket[i]) {
                campaign_unpocket(c, seat, i);
            }
        }
    }
#endif
    c->stash[stash_index] = *slot;
    *slot = item;
    return 1;
}

#ifdef CAM_POCKETS
/* --- pockets -------------------------------------------------------------- */

uint8_t campaign_is_pocket(uint8_t gear)
{
    uint8_t which = PG_GEAR_TIER(gear);

    return which && !PG_GEAR_COND(gear) &&
           ((PG_GEAR_KIND(gear) == GEAR_POCKET && which < POCKET_END) ||
            (PG_GEAR_KIND(gear) == GEAR_PROTO && which < PROTO_END));
}

uint8_t campaign_gear_can(uint8_t gear)
{
    static const uint8_t one[POCKET_END] = {
        0, CAN_MASK, CAN_VISOR, CAN_JAM, CAN_TAP, CAN_CHARGE
    };
    static const uint8_t two[PROTO_END] = {
        0, CAN_MASK | CAN_VISOR, CAN_MASK | CAN_JAM, CAN_MASK | CAN_TAP,
        CAN_VISOR | CAN_JAM, CAN_VISOR | CAN_TAP, CAN_JAM | CAN_TAP
    };

    if (!campaign_is_pocket(gear)) {
        return 0;
    }
    return PG_GEAR_KIND(gear) == GEAR_PROTO ? two[PG_GEAR_TIER(gear)]
                                            : one[PG_GEAR_TIER(gear)];
}

uint8_t campaign_weight(uint8_t gear)
{
    if (campaign_is_pocket(gear)) {
        return campaign_gear_can(gear) == CAN_CHARGE ? 2 : 1;
    }
    return PG_GEAR_KIND(gear) == GEAR_ARMOR ? PG_GEAR_TIER(gear) : 0;
}

uint8_t campaign_can(const SquadMember *m)
{
    return (uint8_t)(campaign_gear_can(m->pocket[0]) |
                     campaign_gear_can(m->pocket[1]));
}

uint8_t campaign_load_of(const SquadMember *m)
{
    return (uint8_t)(campaign_weight(m->armor) +
                     campaign_weight(m->pocket[0]) +
                     campaign_weight(m->pocket[1]));
}

uint8_t campaign_carry(const SquadMember *m)
{
    return carries(m->name);
}

uint8_t campaign_pocket_try(const Campaign *c, uint8_t stash_index,
                            uint8_t seat, uint8_t pocket)
{
    SquadMember as;
    uint8_t can;

    if (stash_index >= CAM_STASH_MAX || pocket >= CAM_POCKETS ||
        seat >= CAM_SQUAD_MAX || !c->squad[seat].level ||
        !campaign_is_pocket(c->stash[stash_index])) {
        return POCKET_NO;
    }
    as = c->squad[seat];
    as.pocket[pocket] = c->stash[stash_index];
    if (campaign_load_of(&as) > campaign_carry(&as)) {
        return POCKET_HEAVY;
    }
    /* Nothing it does that the other pocket does not. Two charges are two. */
    can = campaign_gear_can(as.pocket[pocket]);
    return can != CAN_CHARGE &&
           !(can & ~campaign_gear_can(as.pocket[!pocket])) ? POCKET_TWICE
                                                           : POCKET_OK;
}

uint8_t campaign_pocket(Campaign *c, uint8_t stash_index, uint8_t seat,
                        uint8_t pocket)
{
    uint8_t was, says = campaign_pocket_try(c, stash_index, seat, pocket);

    if (says == POCKET_OK) {
        was = c->squad[seat].pocket[pocket];
        c->squad[seat].pocket[pocket] = c->stash[stash_index];
        c->stash[stash_index] = was;
    }
    return says;
}

uint8_t campaign_unpocket(Campaign *c, uint8_t seat, uint8_t pocket)
{
    if (seat >= CAM_SQUAD_MAX || pocket >= CAM_POCKETS ||
        !campaign_stash_add(c, c->squad[seat].pocket[pocket])) {
        return 0;
    }
    c->squad[seat].pocket[pocket] = 0;
    return 1;
}
#endif

/* --- rig ------------------------------------------------------------------ */

uint8_t campaign_deck_tier(const Campaign *c)
{
    return PG_GEAR_TIER(c->deck.gear);
}

uint8_t campaign_deck_cpu(const Campaign *c)
{
    return (uint8_t)(campaign_deck_tier(c) - 1);
}

uint8_t campaign_deck_prog(const Campaign *c)
{
    return deck_prog[campaign_deck_tier(c)];
}

uint8_t campaign_ram(const Campaign *c)
{
    uint8_t ram = deck_ram[campaign_deck_tier(c)];
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (campaign_cyber(c, c->squad[i].name, c->squad[i].level) &
            (1u << CYB_PORT)) {
            ram = (uint8_t)(ram + CYB_PORT_MU);
        }
    }
    if (campaign_driver_has(c, DRV_PARKING)) {
        ram = (uint8_t)(ram + 4);
    }
    if (campaign_driver_has(c, DRV_PLATES)) {
        ram = (uint8_t)(ram + 2);
    }

    if (c->vehicle.mods & VAN_TRUNK_MAINFRAME) {
        ram = (uint8_t)(ram + 6);
    }
    if (c->perks & PERK_ZERO_CACHE) {
        ram = (uint8_t)(ram + CAM_CACHE_MU);
    }
    if (c->netrunner.skill_flags & BJ_SKILL_BUFFER) {
        ram = (uint8_t)(ram + CAM_BUFFER_MU);
    }
#ifdef CAM_SCENES
    if (CAM_VOW(c, 1) == VOW_TOOK) {         /* Mama Zera's, once */
        ram = (uint8_t)(ram + CAM_RIG_MU);
    }
#endif
    return ram < 8 ? 8 : ram;
}

int8_t campaign_scout_mod(const Campaign *c)
{
    int8_t mod = 0;

    if (!campaign_driver_has(c, DRV_NODS)) {
        if (campaign_driver_has(c, DRV_PARKING)) {
            mod += 2;
        }
        if (campaign_driver_has(c, DRV_CASUAL)) {
            mod += 1;
        }
        if (campaign_driver_has(c, DRV_PLATES)) {
            mod += 1;
        }
    }

    if (c->vehicle.mods & VAN_SIGINT_DISH) {
        mod = (int8_t)(mod + 2);
    }
    if (c->vehicle.mods & VAN_FARADAY_HULL) {
        mod = (int8_t)(mod + 1);
    }
    return mod;
}

uint8_t campaign_scale_trace(const Campaign *c, uint8_t amount)
{
    uint8_t pct = 100;
    uint16_t t;

    if (!campaign_driver_has(c, DRV_LEADFOOT)) {
        if (campaign_driver_has(c, DRV_CASUAL)) {
            pct = (uint8_t)(pct - 25);
        }
        if (campaign_driver_has(c, DRV_PLATES)) {
            pct = (uint8_t)(pct - 15);
        }
    }
    t = (uint16_t)(((uint16_t)amount * pct + 50u) / 100u);

    if (c->vehicle.mods & VAN_TRUNK_MAINFRAME) {
        t = (uint16_t)((t * 90u + 50u) / 100u);
    }
    if (c->vehicle.mods & VAN_FARADAY_HULL) {
        t = (uint16_t)((t * 75u + 50u) / 100u);
    }
    return (uint8_t)t;
}

/* --- hacks ---------------------------------------------------------------- */

/* 10 + 1.2 a level. A live hack adds one more. */
uint8_t campaign_node_dc(const Campaign *c, uint8_t sec_level)
{
    return (uint8_t)(10 + sec_level * 12 / 10 + diff_dc[c->difficulty]);
}

uint16_t campaign_contract_pay(const Campaign *c, uint16_t base_pay)
{
    return (uint16_t)((uint32_t)base_pay * diff_pay[c->difficulty] / 100u);
}

void campaign_deck_config(const Campaign *c, BitJumperConfig *cfg,
                          uint8_t context, uint8_t sec_level,
                          uint16_t base_pay)
{
    static const uint8_t pace[DIFF_COUNT] = {
        BJ_PACE_EASY, BJ_PACE_NORMAL, BJ_PACE_HARD, BJ_PACE_MAX
    };
    uint8_t i;
    uint8_t live = context == BJ_CTX_LIVE_HACK;

    if (sec_level < 1) {
        sec_level = 1;
    } else if (sec_level > 10) {
        sec_level = 10;
    }

    bit_jumper_default_config(cfg);
    cfg->context = live ? BJ_CTX_LIVE_HACK : BJ_CTX_PRE_SCOUT;
    cfg->dash = !live;           /* the backdoor is a dash, not a roll */
    cfg->sec_level = sec_level;
    cfg->pace = pace[c->difficulty];
    cfg->deck_tier = campaign_deck_tier(c);
    cfg->deck_cpu = campaign_deck_cpu(c);
    cfg->deck_condition = PG_GEAR_COND(c->deck.gear);
    cfg->runner_ref = c->netrunner.ref;
    cfg->skill_flags = c->netrunner.skill_flags;
    cfg->attack_program = c->deck.attack_program;
    cfg->prog_tier = campaign_deck_prog(c);
    cfg->node_dc = campaign_node_dc(c, sec_level);
    /* The van and its driver help the backdoor, not the hacks after it. */
    cfg->van_scout_mod = !live ? campaign_scout_mod(c) : 0;
    cfg->has_no_entanglements = campaign_driver_has(c, DRV_PLATES);
    cfg->safe_trace_installed = c->deck.safe_trace;
    cfg->autorun_tier = c->deck.autorun_tier;
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        cfg->daemon_slots[i] = c->deck.daemon_slots[i] &&
            (c->deck.roms & (1u << (ROM_GROUND_SLAM + i))) != 0;
    }
    cfg->sid_track_id = c->deck.sid_track;
    cfg->contract_pay = campaign_contract_pay(c, base_pay);
}

void campaign_hack_config(Campaign *c, BitJumperConfig *cfg, uint8_t context,
                          uint8_t sec_level, uint16_t base_pay)
{
    campaign_deck_config(c, cfg, context, sec_level, base_pay);
    cfg->prng_seed = campaign_next_seed(c);
}

void campaign_apply_hack(Campaign *c, const BitJumperResult *r)
{
    uint8_t trace;

    if (!r->completed) {
        return;
    }
    trace = (uint8_t)(c->trace + campaign_scale_trace(c, r->trace_delta));
    c->trace = trace > 100 ? 100 : trace;
    c->nuyen += r->bonus_nuyen;
}

/* --- progress ------------------------------------------------------------- */

uint8_t campaign_level_for_xp(uint16_t xp)
{
    uint8_t level = CAM_LEVEL_MAX;

    while (level > 1 && xp < level_xp[level]) {
        --level;
    }
    return level;
}

static uint16_t add_capped(uint16_t a, uint8_t b)
{
    return a > 65535u - b ? 65535u : (uint16_t)(a + b);
}

void campaign_contract_won(Campaign *c, uint8_t sec_level)
{
    SquadMember *m;
    uint8_t i;
    uint8_t level;

    c->cred = add_capped(c->cred, sec_level);
    c->contracts_won = add_capped(c->contracts_won, 1);
    c->netrunner.xp = add_capped(c->netrunner.xp, sec_level);
    level = campaign_level_for_xp(c->netrunner.xp);
    if (level > c->netrunner.level) {
        c->netrunner.level = level;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &c->squad[i];
        if (m->level) {
            m->xp = add_capped(m->xp, sec_level);
            level = campaign_level_for_xp(m->xp);
            if (level > m->level) {
                m->hp = (uint8_t)(m->hp + campaign_max_hp(level) -
                                  campaign_max_hp(m->level));
                m->level = level;
            }
        }
    }
}

uint8_t campaign_fixer_level(uint8_t fixer)
{
    return fixer < CAM_BROKERS ? fixer_level[fixer] : 1;
}

uint8_t campaign_fixer_needs(uint8_t fixer)
{
    return fixer < CAM_BROKERS ? fixer_needs[fixer] : 0;
}

uint8_t campaign_fixer_answers(const Campaign *c, uint8_t fixer)
{
    return c->netrunner.level >= campaign_fixer_level(fixer);
}

void campaign_trust_won(Campaign *c, uint8_t fixer)
{
    if (fixer < CAM_BROKERS && c->trust[fixer] < 255) {
        ++c->trust[fixer];
    }
}

uint8_t campaign_story_unlocked(const Campaign *c)
{
    uint8_t arc = c->story_done;

    if (c->story_active || arc >= CAM_ARCS) {
        return 0;
    }
    if (arc < CAM_BROKERS) {
        if (!campaign_fixer_answers(c, arc) || c->trust[arc] < fixer_needs[arc]) {
            return 0;
        }
    } else if (c->netrunner.level < CAM_FINALE_LEVEL) {
        return 0;
    }
    return (uint8_t)(arc + 1);
}

#ifdef CAM_SCENES
uint8_t campaign_favor(const Campaign *c, uint8_t fixer)
{
    return fixer < CAM_BROKERS && CAM_VOW(c, fixer) == VOW_LET_GO ? CAM_FAVOR
                                                                  : 0;
}
#endif

uint8_t campaign_story_begin(Campaign *c)
{
    if (!campaign_story_unlocked(c)) {
        return 0;
    }
    c->story_active = 1;
    c->story_part = 0;
    return 1;
}

uint8_t campaign_story_part_won(Campaign *c, uint8_t parts_in_arc)
{
    if (!c->story_active) {
        return 0;
    }
    ++c->story_part;
    if (c->story_part < parts_in_arc) {
        return 0;
    }
    ++c->story_done;
    c->story_active = 0;
    c->story_part = 0;
    return 1;
}

/* --- saves ---------------------------------------------------------------- */

#ifndef GW_NO_SAVES       /* the mission comparison has no room to spare */

/*
 * A save is: "GW64", version, payload length, CRC-16, payload. The payload is
 * the fields in the order walk() visits them, low byte first. One routine
 * both writes and reads, so the two cannot drift apart.
 */
#define SAVE_PLAIN   8  /* 2 perks 3 backdoor 4 kit 5 driver 6 phone 7 dash
                        * 8 fixers' trust and their stories */
#ifdef CAM_POCKETS
#define SAVE_VERSION 9  /* 9 pockets: only if there is something for them, so
                         * that the C64 reads every other save */
#else
#define SAVE_VERSION SAVE_PLAIN
#endif
#define SAVE_HEADER  9

static uint8_t *io_at;
static uint8_t io_loading;
static uint8_t io_version;             /* of the save being read or made  */
static Campaign io_campaign;           /* a save is built or checked here */
static uint8_t io_wheel;               /* the driver, before version 5    */
static uint8_t io_mishap;              /* and their trouble               */

static void io_u8(uint8_t *v)
{
    if (io_loading) {
        *v = *io_at;
    } else {
        *io_at = *v;
    }
    ++io_at;
}

static void io_bytes(uint8_t *v, uint8_t n)
{
    while (n--) {
        io_u8(v++);
    }
}

static void io_u16(uint16_t *v)
{
    uint8_t lo = (uint8_t)(*v & 0xFFu);
    uint8_t hi = (uint8_t)(*v >> 8);

    io_u8(&lo);
    io_u8(&hi);
    *v = (uint16_t)(lo | ((uint16_t)hi << 8));
}

static void io_u32(uint32_t *v)
{
    uint16_t lo = (uint16_t)(*v & 0xFFFFu);
    uint16_t hi = (uint16_t)(*v >> 16);

    io_u16(&lo);
    io_u16(&hi);
    *v = lo | ((uint32_t)hi << 16);
}

static void io_driver(Driver *d)
{
    io_bytes((uint8_t *)d->name, CAM_NAME_LEN);
    io_u8(&d->level);
    io_u16(&d->xp);
    io_u16(&d->traits);
    io_u16(&d->hidden);
}

static void walk(Campaign *c)
{
    uint8_t i;
    SquadMember *m;

    io_u32(&c->nuyen);
    io_u16(&c->cred);
    io_u16(&c->contracts_won);
    io_u8(&c->trace);
    io_u8(&c->difficulty);
    io_u8(&c->story_done);
    io_u8(&c->story_active);
    io_u8(&c->story_part);
    io_u16(&c->seed);
    io_u16(&c->world);
    io_u16(&c->day);
    io_u8(&c->hired_today);
    io_u8(&c->programs);
    io_u8(&c->job.active);
    io_u8(&c->job.fixer);
    io_u8(&c->job.corp);
    io_u8(&c->job.sec);
    io_u8(&c->job.story);
    io_u16(&c->job.seed);

    io_bytes((uint8_t *)c->netrunner.handle, CAM_NAME_LEN);
    io_u8(&c->netrunner.level);
    io_u16(&c->netrunner.xp);
    io_u8(&c->netrunner.ref);
    io_u8(&c->netrunner.skill_flags);

    io_u8(&c->deck.gear);
    io_u16(&c->deck.roms);
    io_bytes(c->deck.daemon_slots, BJ_DMN_COUNT);
    io_u8(&c->deck.sid_track);
    io_u8(&c->deck.attack_program);
    io_u8(&c->deck.autorun_tier);
    io_u8(&c->deck.safe_trace);

    io_u8(&c->vehicle.chassis);
    io_u8(&c->vehicle.mods);
#ifdef CAM_SCENES
    /* Since then the two were spare, and zero. A C64 that loads and saves a
     * game still leaves them so, and the scenes come round again. */
    if (!io_loading) {
        io_wheel = c->scenes;
        io_mishap = c->vows;
    }
#endif
    io_u8(&io_wheel);
    io_u8(&io_mishap);
#ifdef CAM_SCENES
    if (io_loading && io_version >= 5) {
        c->scenes = io_wheel;
        c->vows = io_mishap;
    }
#endif

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &c->squad[i];
        io_bytes((uint8_t *)m->name, CAM_NAME_LEN);
        io_u8(&m->level);
        io_u16(&m->xp);
        io_u8(&m->hp);
        io_u8(&m->weapon);
        io_u8(&m->armor);
    }
    io_bytes(c->stash, CAM_STASH_MAX);
    io_bytes(c->items, ITEM_AP_ROUNDS);
    if (io_version >= 2) {
        io_u8(&c->perks);
    }
    if (io_version >= 3) {
        io_u8(&c->job.intel);
        io_u8(&c->job.edge);
    }
    if (io_version >= 4) {
        io_bytes(c->items + ITEM_AP_ROUNDS, SPEC_COUNT);
    }
    if (io_version >= 5) {
        io_driver(&c->driver);
    }
    if (io_version >= 6) {
        for (i = 0; i < CAM_CONTACTS; ++i) {
            Contact *k = &c->contacts[i];

            io_bytes((uint8_t *)k->name, CAM_NAME_LEN);
            io_u8(&k->level);
            io_u16(&k->xp);
            io_u8(&k->away);
            io_u8(&k->weapon);
            io_u8(&k->armor);
        }
        for (i = 0; i < CAM_DRIVERS; ++i) {
            io_driver(&c->drivers[i]);
        }
    }
    if (io_version >= 7) {
        io_u8(&c->payloads);
        io_u8(&c->job.data);
        io_u8(&c->job.payload);
    }
    if (io_version >= 8) {
        io_bytes(c->trust, CAM_BROKERS);
    }
#ifdef CAM_POCKETS
    if (io_version >= 9) {
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            io_bytes(c->squad[i].pocket, CAM_POCKETS);
        }
        for (i = 0; i < CAM_CONTACTS; ++i) {
            io_bytes(c->contacts[i].pocket, CAM_POCKETS);
        }
    }
#endif
}

#ifdef CAM_POCKETS
/* Whether there is a piece of pocket gear anywhere. */
static uint8_t any_pocket(const Campaign *c)
{
    uint8_t i, any = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        any |= campaign_is_pocket(c->stash[i]);
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        any |= pocketed(&c->squad[i]);
    }
    for (i = 0; i < CAM_CONTACTS; ++i) {
        any |= c->contacts[i].pocket[0] | c->contacts[i].pocket[1];
    }
    return any;
}
#endif

/* CRC-16/CCITT. */
static uint16_t crc16(const uint8_t *p, uint16_t n)
{
    uint16_t crc = 0xFFFFu;
    uint8_t bit;

    while (n--) {
        crc ^= (uint16_t)((uint16_t)*p++ << 8);
        for (bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000u) {
                crc = (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

uint16_t campaign_save(const Campaign *c, uint8_t *buf, uint16_t cap)
{
    uint16_t len, crc;

    if (cap < CAM_SAVE_MAX) {
        return 0;
    }
    memcpy(&io_campaign, c, sizeof io_campaign);
#ifdef CAM_POCKETS
    io_version = any_pocket(c) ? SAVE_VERSION : SAVE_PLAIN;
#else
    io_version = SAVE_VERSION;
#endif
    io_loading = 0;
    io_wheel = io_mishap = 0;
    io_at = buf + SAVE_HEADER;
    walk(&io_campaign);
    len = (uint16_t)(io_at - (buf + SAVE_HEADER));
    crc = crc16(buf + SAVE_HEADER, len);

    /* Numbers, not characters: the magic is the same on every platform. */
    buf[0] = 0x47;
    buf[1] = 0x57;
    buf[2] = 0x36;
    buf[3] = 0x34;
    buf[4] = io_version;
    buf[5] = (uint8_t)(len & 0xFFu);
    buf[6] = (uint8_t)(len >> 8);
    buf[7] = (uint8_t)(crc & 0xFFu);
    buf[8] = (uint8_t)(crc >> 8);
    return (uint16_t)(len + SAVE_HEADER);
}

/* The length of this version's payload, found by writing one out. */
static uint16_t payload_size(void)
{
    static uint8_t scratch[CAM_SAVE_MAX];

    memset(&io_campaign, 0, sizeof io_campaign);
    io_loading = 0;
    io_at = scratch;
    walk(&io_campaign);
    return (uint16_t)(io_at - scratch);
}

static uint8_t terminated(const char *name)
{
    return name[CAM_NAME_LEN - 1] == 0;
}

/* Before version 5 the driver was one of four, with one thing they did. */
static void old_driver(Campaign *c, uint8_t wheel)
{
    static const char *name[3] = { "VANCE", "NIKO", "ZIP" };
    static const uint16_t perk[3] = { DRV_PARKING, DRV_CASUAL, DRV_PLATES };

    if (wheel) {
        campaign_driver_set(&c->driver, name[wheel - 1], 1, perk[wheel - 1],
                            0);
    } else {
        rookie_driver(c);
    }
}

/* Level 0 is an empty entry in the phone. */
static uint8_t sane_driver(const Driver *d)
{
    return d->level <= CAM_LEVEL_MAX && terminated(d->name) &&
           !(d->traits & (uint16_t)~(DRV_PERKS | DRV_FLAWS)) &&
           !(d->hidden & (uint16_t)~DRV_FLAWS) && !(d->traits & d->hidden);
}

#ifdef CAM_POCKETS
static uint8_t sane_pockets(const uint8_t *pocket)
{
    return (!pocket[0] || campaign_is_pocket(pocket[0])) &&
           (!pocket[1] || campaign_is_pocket(pocket[1]));
}
#endif

/* Reject anything the game could not have produced, so that a bad save can
 * never index outside a table. */
static uint8_t sane(const Campaign *c)
{
    uint8_t i;
    const SquadMember *m;

    if (c->trace > 100 || c->difficulty >= DIFF_COUNT ||
        c->story_done > CAM_ARCS || c->story_active > 1 ||
        c->story_part >= (c->story_done < CAM_BROKERS ? CAM_ARC_PARTS : 1) ||
        !terminated(c->netrunner.handle) || c->netrunner.level < 1 ||
        c->netrunner.level > CAM_LEVEL_MAX || c->netrunner.ref < 1 ||
        c->netrunner.ref > 6 || !valid_gear(c->deck.gear, GEAR_DECK) ||
        c->deck.sid_track >= BJ_SID_COUNT ||
        c->deck.attack_program >= BJ_ATK_COUNT || c->deck.autorun_tier > 3 ||
        c->vehicle.chassis < 1 || c->vehicle.chassis > 4 ||
        c->vehicle.mods > VAN_ALL_MODS ||
        !sane_driver(&c->driver) || c->driver.level < 1 ||
        c->programs >= (1u << BJ_ATK_COUNT) || c->job.active > 1 ||
        c->job.story > CAM_ARCS || c->perks > PERK_ALL ||
        c->job.intel > INTEL_ALL || c->job.data > BJ_MARKS ||
        (c->payloads & 1u) || c->payloads >= (1u << PAY_COUNT) ||
        c->job.payload >= PAY_COUNT ||
        (c->job.active && (c->job.fixer >= CAM_FIXERS ||
                           c->job.corp >= CORP_COUNT || c->job.sec < 1 ||
                           c->job.sec > 10))) {
        return 0;
    }
#ifdef CAM_SCENES
    if (c->vows >= 1u << 2 * CAM_BROKERS ||
        (c->scenes & CAM_SAW_LAST && c->story_done < CAM_BROKERS) ||
        (c->scenes & CAM_SAW_MORNING && c->story_done < CAM_ARCS)) {
        return 0;
    }
    for (i = 0; i < CAM_BROKERS; ++i) {      /* nobody confesses early */
        if (CAM_VOW(c, i) > VOW_TOOK || (CAM_VOW(c, i) && c->story_done <= i)) {
            return 0;
        }
    }
#endif
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &c->squad[i];
        if (m->level > CAM_LEVEL_MAX || !terminated(m->name)) {
            return 0;
        }
        if (m->level && (m->hp > campaign_max_hp(m->level) ||
                         !valid_gear(m->weapon, GEAR_WEAPON) ||
                         !valid_gear(m->armor, GEAR_ARMOR))) {
            return 0;
        }
#ifdef CAM_POCKETS
        if (!sane_pockets(m->pocket) ||
            (m->level && campaign_load_of(m) > campaign_carry(m))) {
            return 0;
        }
#endif
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        if (c->stash[i] && !any_gear(c->stash[i])) {
            return 0;
        }
    }
    for (i = 0; i < CAM_CONTACTS; ++i) {
        const Contact *k = &c->contacts[i];

        if (k->level > CAM_LEVEL_MAX || !terminated(k->name) ||
            k->away > CAM_LAID_UP ||
            (k->level && i && !c->contacts[i - 1].level) ||
            (k->level && (!valid_gear(k->weapon, GEAR_WEAPON) ||
                          !valid_gear(k->armor, GEAR_ARMOR)))) {
            return 0;
        }
#ifdef CAM_POCKETS
        if (!sane_pockets(k->pocket)) {
            return 0;
        }
#endif
    }
    for (i = 0; i < CAM_DRIVERS; ++i) {
        if (!sane_driver(&c->drivers[i]) ||
            (c->drivers[i].level && i && !c->drivers[i - 1].level)) {
            return 0;
        }
    }
    return 1;
}

/* Before version 8 the story was five acts, opened by Street Cred. Acts done
 * become the nearest point in the fixers' stories, a story job on the books is
 * torn up, and the jobs already won count toward every fixer's trust. */
static uint8_t old_story(Campaign *c)
{
    static const uint8_t arcs[6] = { 0, 0, 1, 2, 2, CAM_ARCS };
    uint8_t i, done = c->story_done;

    if (done > 5 || c->job.story > 5) {
        return 0;
    }
    c->story_done = arcs[done];
    c->story_part = done == 1;       /* the dead man's tape has been read */
    c->story_active = c->story_part;
    if (c->job.story) {
        memset(&c->job, 0, sizeof c->job);
    }
    for (i = 0; i < CAM_BROKERS; ++i) {
        c->trust[i] = c->contracts_won < fixer_needs[i]
            ? (uint8_t)c->contracts_won : fixer_needs[i];
    }
    return 1;
}

uint8_t campaign_load(Campaign *c, const uint8_t *buf, uint16_t len)
{
    uint16_t size;

    if (len < SAVE_HEADER || buf[0] != 0x47 || buf[1] != 0x57 ||
        buf[2] != 0x36 || buf[3] != 0x34) {
        return CAM_LOAD_NOT_A_SAVE;
    }
    /* An older save loads with what it lacks left at zero. */
    if (buf[4] < 1 || buf[4] > SAVE_VERSION) {
        return CAM_LOAD_VERSION;
    }
    io_version = buf[4];
    size = payload_size();
    if ((uint16_t)(buf[5] | ((uint16_t)buf[6] << 8)) != size ||
        len < (uint16_t)(size + SAVE_HEADER) ||
        (uint16_t)(buf[7] | ((uint16_t)buf[8] << 8)) !=
            crc16(buf + SAVE_HEADER, size)) {
        return CAM_LOAD_DAMAGED;
    }
    memset(&io_campaign, 0, sizeof io_campaign);
    io_loading = 1;
    io_at = (uint8_t *)buf + SAVE_HEADER;
    walk(&io_campaign);
    if (io_version < 5) {
        if (io_wheel > 3) {
            return CAM_LOAD_DAMAGED;
        }
        old_driver(&io_campaign, io_wheel);
    }
    if (io_version < 7) {
        /* A backdoor already in keeps what it had. */
        io_campaign.payloads = 1u << PAY_BLACKOUT;
        io_campaign.job.data =
            (io_campaign.job.intel & INTEL_MAPPED) ? 2 : 0;
    }
    if (io_version < 8 && !old_story(&io_campaign)) {
        return CAM_LOAD_DAMAGED;
    }
    if (!sane(&io_campaign)) {
        return CAM_LOAD_DAMAGED;
    }
    memcpy(c, &io_campaign, sizeof *c);
    return CAM_LOAD_OK;
}

#endif /* GW_NO_SAVES */
