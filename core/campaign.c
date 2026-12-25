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
static const uint8_t chassis_seats[5] = { 0, 3, 4, 4, 4 };
static const uint16_t act_cred[CAM_ACTS] = { 10, 25, 45, 70, 100 };

/* By enum Wheelman. trace is a percentage of the normal amount. */
static const int8_t wheel_scout[WHEEL_COUNT] = { -1, 2, 1, 1 };
static const uint8_t wheel_ram[WHEEL_COUNT]  = { 0, 4, 0, 2 };
static const uint8_t wheel_trace[WHEEL_COUNT] = { 115, 100, 75, 85 };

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

    copy_name(c->netrunner.handle, handle, "ZERO");
    c->netrunner.level = 1;
    c->netrunner.ref = CAM_START_REF;
    c->netrunner.skill_flags = skill_flag == BJ_SKILL_RIG_JOCKEY
        ? BJ_SKILL_RIG_JOCKEY : BJ_SKILL_CARRIER_STAB;

    c->deck.gear = CAM_STARTER_DECK;
    c->deck.roms = (uint16_t)((1u << ROM_IFF_FLIP) | (1u << ROM_GROUND_SLAM));
    c->deck.daemon_slots[BJ_DMN_SLAM] = 1;
    c->deck.sid_track = BJ_SID_NEON_DRIFT;
    c->deck.attack_program = BJ_ATK_PULSE;
    c->deck.autorun_tier = 1;
    c->deck.safe_trace = 1;

    c->vehicle.chassis = 1;
    c->vehicle.wheelman = WHEEL_FLAKY;
}

uint16_t campaign_next_seed(Campaign *c)
{
    c->seed = (uint16_t)(c->seed * 25173u + 13849u);
    return c->seed;
}

/* --- vehicle -------------------------------------------------------------- */

uint8_t campaign_seats(const Campaign *c)
{
    return chassis_seats[c->vehicle.chassis];
}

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

    if (level < 1 || level > CAM_LEVEL_MAX || hired(c) >= campaign_seats(c)) {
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
    if (keep > stash_room(c)) {
        return 0;
    }
    if (m->weapon != CAM_STARTER_WEAPON) {
        campaign_stash_add(c, m->weapon);
    }
    if (m->armor != CAM_STARTER_ARMOR) {
        campaign_stash_add(c, m->armor);
    }
    memset(m, 0, sizeof *m);
    return 1;
}

/* --- gear ----------------------------------------------------------------- */

static uint8_t valid_gear(uint8_t gear, uint8_t kind)
{
    return PG_GEAR_KIND(gear) == kind && PG_GEAR_TIER(gear) >= 1 &&
           PG_GEAR_TIER(gear) <= 5 && PG_GEAR_COND(gear) <= BJ_COND_JUNK;
}

static uint8_t any_gear(uint8_t gear)
{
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
    c->stash[stash_index] = *slot;
    *slot = item;
    return 1;
}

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
    uint8_t ram = (uint8_t)(deck_ram[campaign_deck_tier(c)] +
                            wheel_ram[c->vehicle.wheelman]);

    if (c->vehicle.mods & VAN_TRUNK_MAINFRAME) {
        ram = (uint8_t)(ram + 6);
    }
    if (c->vehicle.mishap == MISHAP_DEAD_BATTERY) {
        ram = (uint8_t)(ram - 4);
    }
    return ram < 8 ? 8 : ram;
}

int8_t campaign_scout_mod(const Campaign *c)
{
    int8_t mod = wheel_scout[c->vehicle.wheelman];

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
    uint16_t t = (uint16_t)(((uint16_t)amount *
                             wheel_trace[c->vehicle.wheelman] + 50u) / 100u);

    if (c->vehicle.mods & VAN_TRUNK_MAINFRAME) {
        t = (uint16_t)((t * 90u + 50u) / 100u);
    }
    if (c->vehicle.mods & VAN_FARADAY_HULL) {
        t = (uint16_t)((t * 75u + 50u) / 100u);
    }
    return (uint8_t)t;
}

/* --- hacks ---------------------------------------------------------------- */

uint16_t campaign_contract_pay(const Campaign *c, uint16_t base_pay)
{
    return (uint16_t)((uint32_t)base_pay * diff_pay[c->difficulty] / 100u);
}

void campaign_hack_config(Campaign *c, BitJumperConfig *cfg, uint8_t context,
                          uint8_t sec_level, uint16_t base_pay)
{
    uint8_t i;
    uint8_t live = context == BJ_CTX_LIVE_HACK;

    if (sec_level < 1) {
        sec_level = 1;
    } else if (sec_level > 10) {
        sec_level = 10;
    }

    bit_jumper_default_config(cfg);
    cfg->context = live ? BJ_CTX_LIVE_HACK : BJ_CTX_PRE_SCOUT;
    cfg->sec_level = sec_level;
    cfg->deck_tier = campaign_deck_tier(c);
    cfg->deck_cpu = campaign_deck_cpu(c);
    cfg->deck_condition = PG_GEAR_COND(c->deck.gear);
    cfg->runner_ref = c->netrunner.ref;
    cfg->skill_flags = c->netrunner.skill_flags;
    cfg->attack_program = c->deck.attack_program;
    cfg->prog_tier = campaign_deck_prog(c);
    /* 10 + 1.2 a level; a live hack adds one more in the minigame. */
    cfg->node_dc = (uint8_t)(10 + sec_level * 12 / 10 +
                             diff_dc[c->difficulty]);
    /* The van helps the curbside scout. Cops at the window hurt later. */
    cfg->van_scout_mod = !live ? campaign_scout_mod(c)
        : c->vehicle.mishap == MISHAP_COPS ? -2 : 0;
    cfg->has_no_entanglements =
        c->vehicle.wheelman == WHEEL_NO_ENTANGLEMENTS;
    cfg->safe_trace_installed = c->deck.safe_trace;
    cfg->autorun_tier = c->deck.autorun_tier;
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        cfg->daemon_slots[i] = c->deck.daemon_slots[i] &&
            (c->deck.roms & (1u << (ROM_GROUND_SLAM + i))) != 0;
    }
    cfg->sid_track_id = c->deck.sid_track;
    cfg->contract_pay = campaign_contract_pay(c, base_pay);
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

uint8_t campaign_story_unlocked(const Campaign *c)
{
    if (c->story_active || c->story_done >= CAM_ACTS ||
        c->cred < act_cred[c->story_done]) {
        return 0;
    }
    return (uint8_t)(c->story_done + 1);
}

uint8_t campaign_story_begin(Campaign *c)
{
    if (!campaign_story_unlocked(c)) {
        return 0;
    }
    c->story_active = 1;
    c->story_part = 0;
    return 1;
}

uint8_t campaign_story_part_won(Campaign *c, uint8_t parts_in_act)
{
    if (!c->story_active) {
        return 0;
    }
    ++c->story_part;
    if (c->story_part < parts_in_act) {
        return 0;
    }
    ++c->story_done;
    c->story_active = 0;
    c->story_part = 0;
    return 1;
}

/* --- saves ---------------------------------------------------------------- */

/*
 * A save is: "GW64", version, payload length, CRC-16, payload. The payload is
 * the fields in the order walk() visits them, low byte first. One routine
 * both writes and reads, so the two cannot drift apart.
 */
#define SAVE_VERSION 1
#define SAVE_HEADER  9

static uint8_t *io_at;
static uint8_t io_loading;
static Campaign io_campaign;           /* a save is built or checked here */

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
    io_u8(&c->vehicle.wheelman);
    io_u8(&c->vehicle.mishap);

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
    io_bytes(c->items, ITEM_COUNT);
}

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
    io_loading = 0;
    io_at = buf + SAVE_HEADER;
    walk(&io_campaign);
    len = (uint16_t)(io_at - (buf + SAVE_HEADER));
    crc = crc16(buf + SAVE_HEADER, len);

    /* Numbers, not characters: the magic is the same on every platform. */
    buf[0] = 0x47;
    buf[1] = 0x57;
    buf[2] = 0x36;
    buf[3] = 0x34;
    buf[4] = SAVE_VERSION;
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

/* Reject anything the game could not have produced, so that a bad save can
 * never index outside a table. */
static uint8_t sane(const Campaign *c)
{
    uint8_t i;
    const SquadMember *m;

    if (c->trace > 100 || c->difficulty >= DIFF_COUNT ||
        c->story_done > CAM_ACTS || c->story_active > 1 ||
        !terminated(c->netrunner.handle) || c->netrunner.level < 1 ||
        c->netrunner.level > CAM_LEVEL_MAX || c->netrunner.ref < 1 ||
        c->netrunner.ref > 6 || !valid_gear(c->deck.gear, GEAR_DECK) ||
        c->deck.sid_track >= BJ_SID_COUNT ||
        c->deck.attack_program >= BJ_ATK_COUNT || c->deck.autorun_tier > 3 ||
        c->vehicle.chassis < 1 || c->vehicle.chassis > 4 ||
        c->vehicle.mods > VAN_ALL_MODS ||
        c->vehicle.wheelman >= WHEEL_COUNT ||
        c->vehicle.mishap >= MISHAP_COUNT ||
        c->programs >= (1u << BJ_ATK_COUNT) || c->job.active > 1 ||
        c->job.story > CAM_ACTS ||
        (c->job.active && (c->job.fixer >= CAM_FIXERS ||
                           c->job.corp >= CORP_COUNT || c->job.sec < 1 ||
                           c->job.sec > 10))) {
        return 0;
    }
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
    }
    if (hired(c) > campaign_seats(c)) {
        return 0;
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        if (c->stash[i] && !any_gear(c->stash[i])) {
            return 0;
        }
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
    if (buf[4] != SAVE_VERSION) {
        return CAM_LOAD_VERSION;
    }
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
    if (!sane(&io_campaign)) {
        return CAM_LOAD_DAMAGED;
    }
    memcpy(c, &io_campaign, sizeof *c);
    return CAM_LOAD_OK;
}
