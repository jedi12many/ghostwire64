/* The Dead Drop's rules. See hub.h. */
#include <string.h>

#include "hub.h"

/* Prices for MINT gear, by tier; index 0 is unused. From the bible. */
static const uint16_t gear_price[GEAR_KINDS][6] = {
    { 0, 400, 1200, 2800, 6000, 13500 },        /* weapons    */
    { 0, 400, 1100, 2500, 5500, 12000 },        /* armor      */
    { 0, 800, 2200, 5500, 11500, 22000 }        /* cyberdecks */
};
static const uint8_t cond_pct[3] = { 100, 65, 35 };

#ifdef CAM_POCKETS
/* What goes in a pocket, by enum PocketGear and enum Prototype. Nobody sells a
 * prototype, but there is always somebody who would buy one. */
static const uint16_t pocket_price[POCKET_END] = {
    0, 800, 1300, 1400, 1500, 900
};
static const uint16_t proto_price[PROTO_END] = {
    0, 4200, 4400, 4600, 5400, 5600, 5800
};
static const char *const pocket_names[POCKET_END] = {
    "", "REBREATHER", "SMOKED VISOR", "JAMMER PATCH", "SHIELD TAP",
    "BREACH CHARGE"
};
static const char *const proto_names[PROTO_END] = {
    "", "BLACKOUT HOOD", "DEADZONE MASK", "IRON LUNG", "NULL VISOR",
    "HAWK LENS", "STATIC LANCE"
};
static const char *const pocket_brief[POCKET_END] = {
    "", "REBREATHER", "VISOR", "JAMMER", "SHIELD TAP", "CHARGE"
};
static const char *const proto_brief[PROTO_END] = {
    "", "BLACKOUT", "DEADZONE", "IRON LUNG", "NULL VISOR", "HAWK LENS",
    "STATIC"
};
static const char *const pocket_what[5][2] = {
    { "HALF DAMAGE FROM BLASTS.", "GAS DOES NOTHING." },
    { "AIM +5%.", "LIGHTS DO NOTHING." },
    { "MACHINES HIT 10% LESS.", "DRONES HIT 30% LESS." },
    { "PIERCE +1.", "SHOTS IGNORE SHIELDS." },
    { "THERE IS ONLY ONE IN IT.", "14 THROUGH ANY POD, ONCE." }
};
#endif

static const char *gear_names[GEAR_KINDS][5] = {
    { "10MM PISTOL", "VIPER SMG", "KUROGANE AR-47", "SMART-CARBINE",
      "RAIL-LANCE" },
    { "KEVLAR VEST", "TACTICAL WEAVE", "COMPOSITE PLATE", "SUBDERMAL MESH",
      "TITAN-SHELL" },
    { "SCRAP-DECK 64", "STREET-MK2", "SHADOW-BUS 128", "BLACK-BOX PRO",
      "PHANTOM-CORE X" }
};

static const char *item_names[ITEM_COUNT] = {
    "REPAIR KIT", "EMP GRENADE", "THERMAL FRAG", "RAM BATTERY",
    "BREACH SPIKE", "JAMMER BEACON", "AUTO-SPLICER",
    "AP ROUNDS", "SHOCK ROUNDS", "FRAG PACK", "TRAUMA KIT", "ARMOR CLOAK"
};
static const uint16_t item_price[ITEM_COUNT] = {
    350, 300, 350, 250, 400, 550, 1400,
    400, 400, 500, 600, 500          /* PROPOSED: specialist kit */
};

static const char *driver_names[12] = {
    "TICK", "WREN", "DEX", "OTTO", "RUE", "BISHOP",
    "NIKO", "GIZMO", "VANCE", "ZIP", "BOOKER", "LUZ"
};
static const char *trait_names[DRV_TRAITS] = {
    "BEST PARKING", "DRIVES CASUAL", "SPOOFS PLATES", "HOT EXTRACT",
    "CHOP-SHOP KIN", "SKIMS A CUT", "PADS EXPENSES", "NODS OFF",
    "LEAD FOOT"
};

static const uint16_t chassis_price[5] = { 0, 0, 3500, 9000, 18000 };
static const char *specialty_names[SPEC_COUNT] = {
    "BREACHER", "TECHIE", "HEAVY", "MEDIC", "FACE"
};
static const char *chassis_names[5] = {
    "", "RUST-BUCKET SEDAN", "CARGO VAN", "STEALTH VAN", "ARMORED APC"
};

/* PROPOSED: the design names Patch's stock but prices none of it. */
const Software HUB_STOCK[HUB_SOFTWARE] = {
    { "OPTIC_GLITCH.SYS", "QUICK-HACK: BLINDS HUMAN GUARDS",
      900, SOFT_ROM, ROM_OPTIC_GLITCH },
    { "SERVO_LOCK.BIN", "QUICK-HACK: FREEZES ROBOTS",
      1200, SOFT_ROM, ROM_SERVO_LOCK },
    { "CLOCK_SLIP.DAT", "DAEMON: SLOWS THE BUS, OR A SYS-OP",
      1500, SOFT_ROM, ROM_CLOCK_SLIP },
    { "PHASE_DASH.SYS", "DAEMON: BLINKS FORWARD, AND HITS",
      2000, SOFT_ROM, ROM_PHASE_DASH },
    { "PIERCE_BEAM", "ATTACK: PASSES THROUGH, BREAKS WALLS",
      2000, SOFT_PROGRAM, BJ_ATK_PIERCE },
    { "ARC_WAVE", "ATTACK: TALL, HARD TO JUMP",
      2000, SOFT_PROGRAM, BJ_ATK_ARC },
    { "AUTORUN.SH V2.0", "RUNS THE DASH TO 50%, FIGHTS FAIR",
      2500, SOFT_AUTORUN, 2 },
    { "AUTORUN.SH V3.0", "RUNS THE DASH TO 75%, FIGHTS WELL",
      6000, SOFT_AUTORUN, 3 },
    { "BLACK_ICE.SID", "SOUNDTRACK CHIP: INDUSTRIAL",
      600, SOFT_ROM, ROM_SID_BLACK_ICE },
    { "ZERO_COOL.SID", "SOUNDTRACK CHIP: ELECTRO-FUNK",
      600, SOFT_ROM, ROM_SID_ZERO_COOL },
    { "GHOST_DUB.SID", "SOUNDTRACK CHIP: STEALTH",
      600, SOFT_ROM, ROM_SID_GHOST_DUB },
    { "KILLSWITCH.PKG", "PAYLOAD: FREEZES ALL MACHINES",
      1500, SOFT_PAYLOAD, PAY_KILLSWITCH },
    { "TURNCOAT.PKG", "PAYLOAD: THE TURRET IS YOURS",
      1500, SOFT_PAYLOAD, PAY_TURNCOAT },
    { "TRAUMA_DROP.PKG", "PAYLOAD: HEALS THE WHOLE CREW",
      2000, SOFT_PAYLOAD, PAY_TRAUMA },
    { "LOCKDOWN.PKG", "PAYLOAD: ONE GUARD FEWER A ROOM",
      2500, SOFT_PAYLOAD, PAY_LOCKDOWN }
};

const char *hub_payload_name(uint8_t payload)
{
    static const char *const name[PAY_COUNT] = {
        "-", "BLACKOUT", "KILLSWITCH", "TURNCOAT", "TRAUMA_DROP", "LOCKDOWN"
    };

    return name[payload < PAY_COUNT ? payload : PAY_NONE];
}

const char *hub_payload_what(uint8_t payload)
{
    static const char *const what[PAY_COUNT] = {
        "-", "EVERY GUARD IN THE ROOM IS BLIND.",
        "EVERY MACHINE AND THE TURRET STOPS.",
        "THE TURRET IS YOURS, NO BURNOUT.",
        "EVERY MERC GETS HALF HEALTH BACK.",
        "ONE GUARD A ROOM IS SEALED OUT."
    };

    return what[payload < PAY_COUNT ? payload : PAY_NONE];
}

uint8_t hub_install(Campaign *c, uint8_t payload)
{
    if (!c->job.active || c->job.data < BJ_MARKS || payload == PAY_NONE ||
        payload >= PAY_COUNT || !(c->payloads & (1u << payload))) {
        return HUB_NOT_OWNED;
    }
    c->job.payload = payload;
    return HUB_OK;
}

static const char *fixer_names[CAM_FIXERS] = {
    "VEX", "MAMA ZERA", "MR. ZERO", "STORY"
};
/* The job is theirs and so is the money: what each can pay for one, out of a
 * hundred of what it is worth. The clinic eats most of Mama Zera's, and Mr.
 * Zero has no use for it. */
static const uint8_t fixer_rates[CAM_FIXERS] = { 85, 82, 90, 85 };

/* The levels each district fields, by enum CorpId. */
static const uint8_t district_lo[CORP_COUNT] = { 1, 3, 5, 7 };
static const uint8_t district_hi[CORP_COUNT] = { 3, 6, 8, 10 };

/* Each fixer's jobs, easiest first: between which levels. Vex works the low
 * end, Mama Zera the middle and Mr. Zero the top. */
static const uint8_t slot_lo[HUB_OFFERS] = { 1, 2, 4,  3, 5, 7,  5, 7,  9 };
static const uint8_t slot_hi[HUB_OFFERS] = { 3, 5, 6,  4, 6, 8,  6, 8, 10 };

static const uint8_t vehicle_mods[4] = {
    VAN_SIGINT_DISH, VAN_TRUNK_MAINFRAME, VAN_FARADAY_HULL, VAN_LOOT_MULE
};
static const char *mod_names[4] = {
    "SIGINT DISH", "TRUNK MAINFRAME", "FARADAY HULL", "LOOT-MULE DRONE"
};
static const uint16_t mod_prices[4] = { 1800, 2600, 2400, 2200 };

#define MERC_NAMES 24
static const char *merc_names[MERC_NAMES] = {
    "MOTH", "JUNO", "BRAK", "KESTREL", "OKADA", "SABLE", "RIVET", "NYX",
    "HOLLIS", "TANK", "ECHO", "MARLOW", "PIKE", "SIERRA", "DUSK", "FENN",
    "GRAU", "IVY", "KOJI", "LARK", "MASON", "ORLA", "QUILL", "ROOK"
};

/* --- the day's dice -------------------------------------------------------- */

/* A value fixed by the world, the day and what it is for. */
static uint16_t roll(const Campaign *c, uint8_t what, uint8_t i)
{
    uint16_t x = (uint16_t)(c->world ^ (uint16_t)(c->day * 0x9E37u) ^
                            ((uint16_t)what << 11) ^ ((uint16_t)i << 6));

    x ^= (uint16_t)(x >> 8);
    x = (uint16_t)(x * 0x88B5u);
    x ^= (uint16_t)(x >> 7);
    x = (uint16_t)(x * 0xDB2Du);
    x ^= (uint16_t)(x >> 9);
    return x;
}

#define ROLL_SEC    1
#define ROLL_CORP   2
#define ROLL_JOB    3
#define ROLL_NAME   4
#define ROLL_LEVEL  5
#define ROLL_DRIVER 6

/* --- money ----------------------------------------------------------------- */

static uint8_t pay(Campaign *c, uint32_t price)
{
    if (c->nuyen < price) {
        return 0;
    }
    c->nuyen -= price;
    return 1;
}

/* --- contracts ------------------------------------------------------------- */

const char *hub_fixer_name(uint8_t fixer)
{
    return fixer < CAM_FIXERS ? fixer_names[fixer] : "";
}

uint8_t hub_districts(const Campaign *c)
{
    if (c->story_done >= 2) {
        return CORP_COUNT;
    }
    if (c->story_done) {
        return 3;
    }
    return c->story_part ? 2 : 1;
}

uint8_t hub_offer(const Campaign *c, uint8_t i, Offer *out)
{
    uint8_t fits[CORP_COUNT];
    uint8_t n = 0;
    uint8_t open = hub_districts(c);
    uint8_t top = district_hi[open - 1];
    uint8_t corp, sec, lo, hi, fixer;

    i %= HUB_OFFERS;
    fixer = (uint8_t)(i / HUB_PER_FIXER);        /* FIXER_VEX, ZERA, ZERO */
    if (!campaign_fixer_answers(c, fixer)) {
        return 0;
    }
    lo = slot_lo[i];
    hi = slot_hi[i];
    if (lo > top) {
        /* Vex always has work; the others wait until you can reach it. */
        if (fixer != FIXER_VEX) {
            return 0;
        }
        lo = 1;
    }
    if (hi > top) {
        hi = top;
    }
    sec = (uint8_t)(lo + roll(c, ROLL_SEC, i) % (hi - lo + 1));
    for (corp = 0; corp < open; ++corp) {
        if (sec >= district_lo[corp] && sec <= district_hi[corp]) {
            fits[n++] = corp;
        }
    }
    corp = fits[roll(c, ROLL_CORP, i) % n];
    /* Mama Zera goes after Vanguard whenever she can. */
    if (fixer == FIXER_ZERA && open > CORP_VANGUARD &&
        sec >= district_lo[CORP_VANGUARD]) {
        corp = CORP_VANGUARD;
    }
    out->fixer = fixer;
    out->corp = corp;
    out->sec = sec;
    out->story = 0;
    out->seed = roll(c, ROLL_JOB, i);
    return 1;
}

uint16_t hub_pay(const Campaign *c, uint8_t fixer, uint8_t sec)
{
    uint32_t worth = campaign_contract_pay(c, procgen_base_pay(sec));

    worth *= (uint8_t)(fixer_rates[fixer % CAM_FIXERS] +
                       campaign_favor(c, fixer));
    return (uint16_t)((worth / 100u + 5u) / 10u * 10u);      /* in tens */
}

uint8_t hub_accept(Campaign *c, const Offer *offer)
{
    if (c->job.active) {
        return HUB_BUSY;
    }
    if (offer->story) {
        if (!c->story_active && !campaign_story_begin(c)) {
            return HUB_NOT_OWNED;
        }
    }
    c->job.active = 1;
    c->job.fixer = offer->fixer;
    c->job.corp = offer->corp;
    c->job.sec = offer->sec;
    c->job.story = offer->story;
    c->job.seed = offer->seed;
    c->job.intel = 0;
    c->job.edge = 0;
    c->job.data = 0;
    c->job.payload = PAY_NONE;
    return HUB_OK;
}

void hub_drop_job(Campaign *c)
{
    c->job.active = 0;
    c->job.fixer = 0;
    c->job.corp = 0;
    c->job.sec = 0;
    c->job.story = 0;
    c->job.seed = 0;
    c->job.intel = 0;
    c->job.edge = 0;
    c->job.data = 0;
    c->job.payload = PAY_NONE;
}

void hub_next_day(Campaign *c)
{
    if (c->day < 65535u) {
        ++c->day;
    }
    c->hired_today = 0;
    campaign_rest(c);
    c->trace = c->trace > CAM_TRACE_COOL
        ? (uint8_t)(c->trace - CAM_TRACE_COOL) : 0;
}

uint8_t hub_story_offer(const Campaign *c, Offer *out)
{
    const StoryMission *m;
    uint8_t arc = c->story_active ? (uint8_t)(c->story_done + 1)
                                  : campaign_story_unlocked(c);

    if (!arc || arc > CAM_ARCS) {
        return 0;
    }
    m = story_mission(arc, c->story_part);
    out->fixer = STORY_ARCS[arc - 1].fixer;
    out->corp = m->corp;
    out->sec = m->sec;
    out->story = arc;
    /* The same every time: a story mission is one particular place. */
    out->seed = (uint16_t)(0x1000u * arc + c->story_part + 64u);
    return 1;
}

/* --- Slick-Rick's ---------------------------------------------------------- */

static uint8_t on_crew(const Campaign *c, const char *name)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level && !strcmp(c->squad[i].name, name)) {
            return 1;
        }
    }
    return 0;
}

static uint8_t recruit_name(const Campaign *c, uint8_t i)
{
    uint8_t taken[HUB_RECRUITS];
    uint8_t n, k, name = 0;

    for (n = 0; n <= i; ++n) {
        name = (uint8_t)(roll(c, ROLL_NAME, n) % MERC_NAMES);
        for (k = 0; k < n; ++k) {
            /* The bar never has two of a trade, or two of a name. */
            if (taken[k] == name ||
                campaign_specialty(merc_names[taken[k]]) ==
                    campaign_specialty(merc_names[name])) {
                name = (uint8_t)((name + 1) % MERC_NAMES);
                k = 0xFF;                    /* and look again */
            }
        }
        taken[n] = name;
    }
    return name;
}

uint8_t hub_recruit_low(const Campaign *c)
{
    return (uint8_t)(c->netrunner.level > 3 ? c->netrunner.level - 2 : 1);
}

void hub_recruit(const Campaign *c, uint8_t i, Recruit *out)
{
    uint8_t name, k;

    i %= HUB_RECRUITS;
    name = recruit_name(c, i);
    /* Someone in the phone is called, not met again: a stranger of the same
     * trade has their stool. */
    for (k = 0; k < MERC_NAMES &&
                campaign_knows(c, merc_names[(name + k) % MERC_NAMES]); ++k) {
    }
    while (k && k < MERC_NAMES &&
           (campaign_knows(c, merc_names[(name + k) % MERC_NAMES]) ||
            campaign_specialty(merc_names[(name + k) % MERC_NAMES]) !=
                campaign_specialty(merc_names[name]))) {
        ++k;
    }
    strcpy(out->name, merc_names[(name + k) % MERC_NAMES]);
    out->level = (uint8_t)(hub_recruit_low(c) + roll(c, ROLL_LEVEL, i) % 2);
    out->taken = k >= MERC_NAMES || ((c->hired_today >> i) & 1u) ||
                 on_crew(c, out->name);
}

uint8_t hub_hire_recruit(Campaign *c, uint8_t i)
{
    Recruit r;

    if (i >= HUB_RECRUITS) {
        return HUB_NOT_OWNED;
    }
    hub_recruit(c, i, &r);
    if (r.taken) {
        return HUB_OWNED;
    }
    if (campaign_hire(c, r.name, r.level) == CAM_NO_SEAT) {
        return HUB_NO_ROOM;
    }
    c->hired_today |= (uint8_t)(1u << i);
    return HUB_OK;
}

/* One of the flaws that would cost this driver something. */
static uint16_t flaw_for(uint8_t perk, uint16_t dice)
{
    uint16_t pick[4];
    uint8_t n = 2;

    pick[0] = DRV_SKIMS;
    pick[1] = DRV_EXPENSES;
    if (perk < 3) {                      /* they help with the backdoor */
        pick[n++] = DRV_NODS;
    }
    if (perk == 1 || perk == 2) {        /* and cover the trace         */
        pick[n++] = DRV_LEADFOOT;
    }
    return pick[dice % n];
}

/* Three names a day, none alike and none already in the phone. */
static uint8_t driver_name(const Campaign *c, uint8_t i)
{
    uint8_t taken[HUB_DRIVERS];
    uint8_t n, k, name = 0;

    for (n = 0; n <= i; ++n) {
        name = (uint8_t)((roll(c, ROLL_DRIVER, 8) % 12 + n * 5) % 12);
        for (k = 0; k <= n; ++k) {
            if (campaign_knows_driver(c, driver_names[name]) ||
                (k < n && taken[k] == name)) {
                name = (uint8_t)((name + 1) % 12);
                k = 0xFF;                    /* and look again */
            }
        }
        taken[n] = name;
    }
    return name;
}

uint8_t hub_driver(const Campaign *c, uint8_t i, Driver *out)
{
    uint8_t level, perk, name, k;
    uint16_t traits, hidden = 0, dice, bit;

    i %= HUB_DRIVERS;
    name = driver_name(c, i);
    level = (uint8_t)(hub_recruit_low(c) + roll(c, ROLL_DRIVER, i) % 2);
    perk = (uint8_t)(roll(c, ROLL_DRIVER, (uint8_t)(16 + i)) % 5);

    traits = (uint16_t)(1u << perk);
    if (level >= 3) {
        traits |= (uint16_t)(1u << ((perk + 2) % 5));
    }
    if (level >= 5) {
        traits |= (uint16_t)(1u << ((perk + 4) % 5));
    }

    /* Two in three have a bad habit; some of those have two. */
    dice = roll(c, ROLL_DRIVER, (uint8_t)(24 + i));
    if (dice % 100 < 65) {
        hidden = flaw_for(perk, (uint16_t)(dice >> 8));
        dice = roll(c, ROLL_DRIVER, (uint8_t)(32 + i));
        if (dice % 100 < 45) {
            hidden |= flaw_for(perk, (uint16_t)(dice >> 8));
        }
    }
    /* A seasoned driver has already shown what a rookie has not. */
    for (k = 2; k <= level; k += 2) {
        bit = (uint16_t)(hidden & (uint16_t)(0u - hidden));
        hidden ^= bit;
        traits |= bit;
    }

    campaign_driver_set(out, driver_names[name], level, traits, hidden);
    return ((c->hired_today >> (HUB_RECRUITS + i)) & 1u) ||
           !strcmp(c->driver.name, out->name);
}

uint8_t hub_hire_driver(Campaign *c, uint8_t i)
{
    Driver d;

    if (i >= HUB_DRIVERS) {
        return HUB_NOT_OWNED;
    }
    if (hub_driver(c, i, &d)) {
        return HUB_OWNED;
    }
    campaign_new_wheel(c, &d);
    c->hired_today |= (uint8_t)(1u << (HUB_RECRUITS + i));
    return HUB_OK;
}

uint8_t hub_call(Campaign *c, uint8_t i)
{
    if (i >= campaign_contacts(c)) {
        return HUB_NOT_OWNED;
    }
    if (c->contacts[i].away) {
        return HUB_LAID_UP;
    }
    return campaign_call(c, i) == CAM_NO_SEAT ? HUB_NO_ROOM : HUB_OK;
}

#if !defined(__CC65__) || defined(GW_C64)    /* no room in the tests */
uint8_t hub_replace(Campaign *c, uint8_t seat, uint8_t who)
{
    Recruit r;

    if (who < CAM_CONTACTS) {
        if (who >= campaign_contacts(c)) {
            return HUB_NOT_OWNED;
        }
        if (c->contacts[who].away) {
            return HUB_LAID_UP;
        }
        return campaign_replace(c, seat, who, 0, 0) ? HUB_OK : HUB_NO_ROOM;
    }
    who = (uint8_t)(who - CAM_CONTACTS);
    if (who >= HUB_RECRUITS) {
        return HUB_NOT_OWNED;
    }
    hub_recruit(c, who, &r);
    if (r.taken) {
        return HUB_OWNED;
    }
    if (!campaign_replace(c, seat, CAM_CONTACTS, r.name, r.level)) {
        return HUB_NO_ROOM;
    }
    c->hired_today |= (uint8_t)(1u << who);
    return HUB_OK;
}
#endif

uint8_t hub_call_driver(Campaign *c, uint8_t i)
{
    return campaign_call_driver(c, i) ? HUB_OK : HUB_NOT_OWNED;
}

const char *hub_trait_name(uint16_t trait)
{
    uint8_t i;

    for (i = 0; i < DRV_TRAITS; ++i) {
        if (trait == (uint16_t)(1u << i)) {
            return trait_names[i];
        }
    }
    return "";
}

uint16_t hub_garage_price(const Campaign *c, uint16_t price)
{
    return campaign_driver_has(c, DRV_COUSIN)
        ? (uint16_t)(price - price / 4) : price;
}

/* --- Shadow-Market --------------------------------------------------------- */

static uint8_t real_gear(uint8_t gear)
{
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        return 1;
    }
#endif
    return PG_GEAR_KIND(gear) < GEAR_KINDS && PG_GEAR_TIER(gear) >= 1 &&
           PG_GEAR_TIER(gear) <= 5 && PG_GEAR_COND(gear) <= BJ_COND_JUNK;
}

const char *hub_gear_name(uint8_t gear)
{
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        return PG_GEAR_KIND(gear) == GEAR_PROTO
            ? proto_names[PG_GEAR_TIER(gear)]
            : pocket_names[PG_GEAR_TIER(gear)];
    }
#endif
    return real_gear(gear)
        ? gear_names[PG_GEAR_KIND(gear)][PG_GEAR_TIER(gear) - 1] : "-";
}

uint32_t hub_gear_price(uint8_t gear)
{
    if (!real_gear(gear)) {
        return 0;
    }
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        return PG_GEAR_KIND(gear) == GEAR_PROTO
            ? proto_price[PG_GEAR_TIER(gear)]
            : pocket_price[PG_GEAR_TIER(gear)];
    }
#endif
    return (uint32_t)gear_price[PG_GEAR_KIND(gear)][PG_GEAR_TIER(gear)] *
           cond_pct[PG_GEAR_COND(gear)] / 100u;
}

uint32_t hub_sell_price(uint8_t gear)
{
    /* New hires are handed these, so they are worth nothing: otherwise
     * hiring and firing would print money. */
    if (gear == CAM_STARTER_WEAPON || gear == CAM_STARTER_ARMOR) {
        return 0;
    }
    return hub_gear_price(gear) / 2u;
}

uint8_t hub_buy_gear(Campaign *c, uint8_t gear)
{
    uint8_t i;

    if (!real_gear(gear) ||
#ifdef CAM_POCKETS
        PG_GEAR_KIND(gear) == GEAR_PROTO ||
        (PG_GEAR_KIND(gear) != GEAR_POCKET &&
         PG_GEAR_TIER(gear) < HUB_FROM_TIER(PG_GEAR_KIND(gear)))
#else
        PG_GEAR_TIER(gear) < HUB_FROM_TIER(PG_GEAR_KIND(gear))
#endif
        ) {
        return HUB_NOT_OWNED;
    }
    for (i = 0; i < CAM_STASH_MAX && c->stash[i]; ++i) {
    }
    if (i == CAM_STASH_MAX) {
        return HUB_NO_ROOM;
    }
    if (!pay(c, hub_gear_price(gear))) {
        return HUB_NO_MONEY;
    }
    c->stash[i] = gear;
    return HUB_OK;
}

#ifdef CAM_POCKETS
const char *hub_pocket_brief(uint8_t gear)
{
    return !campaign_is_pocket(gear) ? ""
         : PG_GEAR_KIND(gear) == GEAR_PROTO ? proto_brief[PG_GEAR_TIER(gear)]
                                            : pocket_brief[PG_GEAR_TIER(gear)];
}

const char *hub_pocket_what(uint8_t n, uint8_t sysop)
{
    return n < 5 ? pocket_what[n][sysop != 0] : "";
}
#endif

uint8_t hub_sell(Campaign *c, uint8_t stash_index)
{
    if (stash_index >= CAM_STASH_MAX || !c->stash[stash_index]) {
        return HUB_NOT_OWNED;
    }
    c->nuyen += hub_sell_price(c->stash[stash_index]);
    c->stash[stash_index] = 0;
    return HUB_OK;
}

const char *hub_item_name(uint8_t item)
{
    return item < ITEM_COUNT ? item_names[item] : "";
}

uint16_t hub_item_price(uint8_t item)
{
    return item < ITEM_COUNT ? item_price[item] : 0;
}

uint8_t hub_buy_item(Campaign *c, uint8_t item)
{
    if (item >= ITEM_COUNT) {
        return HUB_NOT_OWNED;
    }
    /* The splicer is reusable gear: one is all anyone needs. */
    if (item == ITEM_SPLICER && c->items[item]) {
        return HUB_OWNED;
    }
    if (c->items[item] >= HUB_ITEM_MAX) {
        return HUB_NO_ROOM;
    }
    if (!pay(c, item_price[item])) {
        return HUB_NO_MONEY;
    }
    ++c->items[item];
    return HUB_OK;
}

/* --- Sparky's Garage ------------------------------------------------------- */

uint8_t hub_repair(Campaign *c, uint8_t where, uint8_t index)
{
    uint8_t *slot = 0;

    if (where == REPAIR_DECK) {
        slot = &c->deck.gear;
    } else if (where == REPAIR_STASH) {
        if (index < CAM_STASH_MAX) {
            slot = &c->stash[index];
        }
    } else if (index < CAM_SQUAD_MAX && c->squad[index].level) {
        slot = where == REPAIR_WEAPON ? &c->squad[index].weapon
                                      : &c->squad[index].armor;
    }
    if (!slot || !real_gear(*slot) || PG_GEAR_COND(*slot) == BJ_COND_MINT ||
        !c->items[ITEM_REPAIR_KIT]) {
        return HUB_NOT_OWNED;
    }
    --c->items[ITEM_REPAIR_KIT];
    --*slot;                          /* condition is the low bits */
    return HUB_OK;
}

static uint8_t mod_index(uint8_t mod)
{
    uint8_t i;

    for (i = 0; i < 4 && vehicle_mods[i] != mod; ++i) {
    }
    return i;
}

const char *hub_mod_name(uint8_t mod)
{
    uint8_t i = mod_index(mod);

    return i < 4 ? mod_names[i] : "";
}

uint16_t hub_mod_price(uint8_t mod)
{
    uint8_t i = mod_index(mod);

    return i < 4 ? mod_prices[i] : 0;
}

uint8_t hub_buy_mod(Campaign *c, uint8_t mod)
{
    uint8_t before = c->vehicle.mods;

    if (mod_index(mod) == 4) {
        return HUB_NOT_OWNED;
    }
    if (c->vehicle.mods & mod) {
        return HUB_OWNED;
    }
    if (!campaign_install_mod(c, mod)) {
        return HUB_NO_ROOM;
    }
    if (!pay(c, hub_garage_price(c, hub_mod_price(mod)))) {
        c->vehicle.mods = before;
        return HUB_NO_MONEY;
    }
    return HUB_OK;
}

const char *hub_chassis_name(uint8_t chassis)
{
    return chassis >= 1 && chassis <= 4 ? chassis_names[chassis] : "";
}

const char *hub_specialty_name(uint8_t spec)
{
    return spec < SPEC_COUNT ? specialty_names[spec] : "";
}

uint16_t hub_chassis_price(uint8_t chassis)
{
    return chassis >= 2 && chassis <= 4 ? chassis_price[chassis] : 0;
}

uint8_t hub_upgrade_chassis(Campaign *c)
{
    if (c->vehicle.chassis >= 4) {
        return HUB_OWNED;
    }
    if (!pay(c, hub_garage_price(c,
                                 chassis_price[c->vehicle.chassis + 1]))) {
        return HUB_NO_MONEY;
    }
    ++c->vehicle.chassis;
    return HUB_OK;
}

/* --- Patch's stall --------------------------------------------------------- */

uint8_t hub_owns(const Campaign *c, uint8_t i)
{
    const Software *s;

    if (i >= HUB_SOFTWARE) {
        return 0;
    }
    s = &HUB_STOCK[i];
    if (s->kind == SOFT_ROM) {
        return (c->deck.roms & (1u << s->id)) != 0;
    }
    if (s->kind == SOFT_PROGRAM) {
        return (c->programs & (1u << s->id)) != 0;
    }
    if (s->kind == SOFT_PAYLOAD) {
        return (c->payloads & (1u << s->id)) != 0;
    }
    return c->deck.autorun_tier >= s->id;
}

uint8_t hub_give_rom(Campaign *c, uint8_t rom)
{
    if (rom < 1 || rom >= ROM_END || (c->deck.roms & (1u << rom))) {
        return 0;
    }
    c->deck.roms |= (uint16_t)(1u << rom);
    /* A new daemon goes straight into its slot. */
    if (rom >= ROM_GROUND_SLAM && rom <= ROM_PHASE_DASH) {
        c->deck.daemon_slots[rom - ROM_GROUND_SLAM] = 1;
    }
    return 1;
}

const char *hub_rom_name(uint8_t rom)
{
    static const char *const name[ROM_END] = {
        "-", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID",
        "IFF_FLIP.EXE", "OPTIC_GLITCH.SYS", "SERVO_LOCK.BIN",
        "GROUND_SLAM.EXE", "CLOCK_SLIP.DAT", "PHASE_DASH.SYS"
    };

    return rom < ROM_END ? name[rom] : "-";
}

uint8_t hub_buy_software(Campaign *c, uint8_t i)
{
    const Software *s;

    if (i >= HUB_SOFTWARE) {
        return HUB_NOT_OWNED;
    }
    if (hub_owns(c, i)) {
        return HUB_OWNED;
    }
    s = &HUB_STOCK[i];
    if (!pay(c, s->price)) {
        return HUB_NO_MONEY;
    }
    if (s->kind == SOFT_ROM) {
        hub_give_rom(c, s->id);
    } else if (s->kind == SOFT_PROGRAM) {
        c->programs |= (uint8_t)(1u << s->id);
    } else if (s->kind == SOFT_PAYLOAD) {
        c->payloads |= (uint8_t)(1u << s->id);
    } else {
        c->deck.autorun_tier = s->id;
    }
    return HUB_OK;
}

/* --- loadout --------------------------------------------------------------- */

uint8_t hub_toggle_daemon(Campaign *c, uint8_t which)
{
    if (which >= BJ_DMN_COUNT ||
        !(c->deck.roms & (1u << (ROM_GROUND_SLAM + which)))) {
        return HUB_NOT_OWNED;
    }
    c->deck.daemon_slots[which] = !c->deck.daemon_slots[which];
    return HUB_OK;
}

void hub_next_track(Campaign *c)
{
    uint8_t t = c->deck.sid_track;

    do {
        t = (uint8_t)((t + 1) % BJ_SID_COUNT);
        /* Track n is RomId n, for the three that are chips. The other two
         * tunes and silence come free. */
    } while (t >= BJ_SID_BLACK_ICE && t <= BJ_SID_GHOST_DUB &&
             !(c->deck.roms & (1u << t)));
    c->deck.sid_track = t;
}

void hub_next_program(Campaign *c)
{
    uint8_t p = c->deck.attack_program;
    uint8_t i;

    for (i = 0; i < BJ_ATK_COUNT; ++i) {
        p = (uint8_t)((p + 1) % BJ_ATK_COUNT);
        if (c->programs & (1u << p)) {
            break;
        }
    }
    c->deck.attack_program = p;
}
