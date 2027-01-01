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

#ifdef MIS_GHOSTS
static const uint8_t base_cost[DO_COUNT] = {
    0, 12, 5, 6, 0, 0, 0, 0, 0, 4, 6, 3, 0
#ifdef MIS_POD
    , 5, 5
#endif
};
#else
static const uint8_t base_cost[DO_COUNT] = { 0, 12, 5, 6, 0, 0, 0, 0, 0 };
#endif
static const uint8_t hack_turns[DO_COUNT] = { 0, 2, 1, 1, 0, 0, 0, 0, 0 };

/* Tuning. The simulator has no ground or pause between rooms; with them an
 * on-level crew keeps winning at the high security levels. */
#define FLANK_BONUS     3      /* the crew, at somebody in the open        */
#define FOE_FLANK       1      /* and the defenders, at one of the crew    */
#define COVER_BONUS     4      /* one of the crew behind something         */
#define FOE_COVER       1      /* a defender behind something              */
#define HIGH_BONUS      2      /* from a raised floor, down                */
#define MOVE_CREW       2      /* cells a turn                             */
#define MOVE_FOE        2
#define MOVE_BOSS       1
#define MOVE_RUSH       3      /* the ones who come to you                 */
#define RUSH_DMG        3      /* and what they do when they arrive        */
#define DMG_BASE        4      /* plus 1.1 per security level              */
#define BREATHER        4      /* between rooms: a quarter of max HP back  */
#define CRIT_BONUS      5
#define EMP_DMG         MIS_EMP_DMG  /* 12, half again against machines    */
#define EMP_WORTH      18      /* only thrown at this much HP              */
#define FRAG_DMG       10
#define BLAST_DMG       MIS_THROW_DMG
#define RIG_DMG         MIS_RIG_DMG
#define RIG_DC          8      /* it does not dodge                        */
#define RIG_TURNS       2      /* what a short or a cloud does lasts       */
#define RIG_WORTH      16      /* the harm that makes one worth a shot     */
#define RIG_CREW        2      /* or for the defenders, how many of us     */
#define FOG_AIM         4      /* off the aim of a merc in a cloud         */
#define FRAG_ARMOR      4      /* thrown when someone wears this much      */
#define HEAVY_FRAGS     2      /* in a heavy's frag pack                   */
#define BREACH_TURRET   3      /* a breacher's extra on a turret...        */
#define BREACH_PIERCE   1      /* ...and through armor                     */
#define AP_PIERCE       3      /* both, again, with AP rounds              */
#define TECH_DMG        3      /* a techie's extra on a machine            */
#define SPILL_DMG       3      /* a heavy's fire catches a second guard    */
#define CLOAK_ARMOR     3
#define EYES_AIM        2      /* cyberware: target eyes, on the d20...    */
#define WIRE_ODDS       5      /* ...reflex wire, one turn in this many... */
#define CHIP_CRIT      17      /* ...a kill chip's criticals, and up...    */
#define PLATE_ARMOR     1      /* ...skin plate...                         */
#define HEART_HP        4      /* ...and a second heart: 1/4 of max HP    */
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

/* The ghosts. Yours is as strong as the deck; theirs goes by the level, less
 * a twentieth for each mark of data from the dash. Four or so good jolts beat
 * one on the level, because the crew has the room clear in about as many
 * turns: much longer, and there is nothing left to win the system for. */
#define SIGNAL_YOU     20
#define SIGNAL_TIER     3      /* yours, for each tier                     */
#define SIGNAL_WEAR     3      /* off it for fair, twice for junk          */
#define SIGNAL_OP      16
#define SIGNAL_SEC      2      /* theirs, for each level                   */
#define OP_JOLT         5      /* plus a third of the level                */
#define OP_CALLS        2      /* guards they let in while the place is    */
                               /* theirs, each time it has been cleared    */
#define OP_TRICK        2      /* cells: how near a guard they must be     */
#define OP_DARES        3      /* one turn in so many, if they are near    */
#define OP_FIRST        2      /* turns before they will                   */
#ifdef MIS_POD
#define POD_SOAK       15      /* plus the level: more than any gun does   */
#define POD_MELT        7      /* off that each time it is melted        */
#define POD_BREACH     13      /* what a breacher gets through of it...    */
#define POD_AP          6      /* ...and with AP rounds, as well           */
#define POD_WORTH       5      /* harm that makes it worth a grenade       */
#define PROTO_SAFE     10      /* percent of safes, from MIS_SYSOP_SEC up  */
#define OP_HELPS        3      /* one turn in so many they help the guards */
#define OP_GLOATS       2      /* or so many, when they are winning        */
#define GEAR_FIRST      2      /* turns before they use what they have...  */
#define GEAR_WAIT       6      /* ...and until they can again              */
#define ALL_FIRST       1      /* the Architect, who has four to get       */
#define ALL_WAIT        2      /* through                                  */
#define GAS_DMG         2      /* plus a third of the level                */
#define WARD_MIN        4      /* what a shield takes, plus the level      */
#define WARD_TURNS      3
#define LIGHT_TURNS     3
#define LIGHT_HIT       2      /* to the guards' aim at whoever is in it   */
#define GAS_SPREAD      2      /* cells, all round; one less to begin with */
#define SWARM_CALLS     3      /* times the drones come, and no guards do  */
#define SWARM_MOVE      3      /* cells, over everything but a wall        */
#define SWARM_WANT      2      /* how near they like to be                 */
#endif

/* Archetypes with habits of their own. */
#define ARCH_SONIC     11
#define ARCH_GHOST     13      /* these and the blades fight hand to hand  */
#define ARCH_HOUND     17
#define ARCH_BRUTE     19
#define ARCH_JUGGER    20
#define ARCH_BIO       16      /* vat-grown: heals                         */
#define ARCH_BIPEDAL   26

/* Where a contract can take you in each corp's buildings: three ways in,
 * then four places further back. */
#define WAYS_IN  3
#define DEEPER   4

typedef struct {
    const char *name;
    uint8_t place;
} Spot;

static const Spot spots[CORP_COUNT][WAYS_IN + DEEPER] = {
    { { "LOADING DOCK", PLACE_YARD },    { "MOTOR POOL", PLACE_GARAGE },
      { "BACK ALLEY", PLACE_ALLEY },     { "SERVICE HALL", PLACE_HALL },
      { "GANTRY STAIRS", PLACE_STAIRS }, { "FOREMAN OFFICE", PLACE_OFFICE },
      { "MACHINE SHOP", PLACE_LAB } },
    { { "NEON ALLEY", PLACE_ALLEY },     { "NEON LOBBY", PLACE_LOBBY },
      { "VALET GARAGE", PLACE_GARAGE },  { "STUDIO FLOOR", PLACE_OFFICE },
      { "HOTEL SUITE", PLACE_SUITE },    { "DRESSING HALL", PLACE_HALL },
      { "RELAY ROOF", PLACE_ROOF } },
    { { "AMBULANCE BAY", PLACE_GARAGE }, { "RECEPTION", PLACE_LOBBY },
      { "SERVICE ALLEY", PLACE_ALLEY },  { "CLEANROOM", PLACE_LAB },
      { "WARD CORRIDOR", PLACE_HALL },   { "FIRE STAIRS", PLACE_STAIRS },
      { "RECORDS OFFICE", PLACE_OFFICE } },
    { { "ATRIUM", PLACE_LOBBY },         { "EXEC GARAGE", PLACE_GARAGE },
      { "SIDE ALLEY", PLACE_ALLEY },     { "TRADING FLOOR", PLACE_OFFICE },
      { "MARBLE STAIRS", PLACE_STAIRS }, { "PARTNER SUITE", PLACE_SUITE },
      { "VAULT HALL", PLACE_HALL } }
};

/* --- dice and events ------------------------------------------------------ */

/* 0..n-1, evenly. n is 1..255. */
static uint8_t roll_below(uint16_t *rng, uint8_t n)
{
    uint16_t limit = (uint16_t)(256u - 256u % n);
    uint8_t r;

    do {
        *rng = (uint16_t)(*rng * 25173u + 13849u);
        r = (uint8_t)(*rng >> 8);
    } while (r >= limit);
    return (uint8_t)(r % n);
}

static uint8_t below(Mission *m, uint8_t n)
{
    return roll_below(&m->rng, n);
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

#ifdef MIS_GHOSTS
static uint8_t hack_sec(const Mission *m);
#endif
#ifdef MIS_POD
static void pod_hit(Mission *m, Campaign *c, uint8_t who, uint8_t dmg);
static uint8_t pod_work(Mission *m, Campaign *c, uint8_t seat);
#endif

/* What goes in a pocket: a CAN_* bit, for anybody but the captive. */
#ifdef CAM_POCKETS
#define VISOR_AIM       1
#define TAP_PIERCE      1
#define JAM_HIT         2      /* off a machine's roll to hit them...      */
#define JAM_SWARM       6      /* ...and off a drone's                     */
#define CAN(c, seat, bit) \
    ((seat) < CAM_SQUAD_MAX && (campaign_can(&(c)->squad[seat]) & (bit)))
#else
#define CAN(c, seat, bit) 0
#endif

static uint8_t has_cyber(const Mission *m, uint8_t seat, uint8_t which)
{
    return (m->cyber[seat] >> which) & 1u;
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

/* --- the ground ----------------------------------------------------------- */

static const uint8_t crew_cell[CAM_SQUAD_MAX] = {
    FIELD_CELL(1, 1), FIELD_CELL(1, 3), FIELD_CELL(0, 0), FIELD_CELL(0, 4)
};
#define VIP_CELL  FIELD_CELL(0, 2)
static const uint8_t foe_cell[MIS_GUARDS] = {
    FIELD_CELL(9, 1), FIELD_CELL(10, 2), FIELD_CELL(9, 3), FIELD_CELL(11, 4)
};

/* Cells with somebody or something in them. */
static uint8_t taken[FIELD_CELLS];

/* Fill in taken, leaving out the one about to move. A merc who is down is
 * stepped over, not walked round. */
static void crowd(const Mission *m, const Campaign *c, uint8_t mover)
{
    uint8_t i;

    memset(taken, 0, sizeof taken);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level && c->squad[i].hp) {
            taken[m->at[i]] = 1;
        }
    }
    if (m->vip_hp) {
        taken[m->at[MIS_VIP]] = 1;
    }
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            taken[m->at[MIS_BODY_FOE + i]] = 1;
        }
    }
    if (m->turret_max) {
        taken[MIS_TURRET_CELL] = 1;
    }
    if (m->sysop) {
        taken[MIS_CONSOLE_CELL] = 1;
    }
    if (m->room + 1 == m->def.room_count) {
        if (m->rule == RULE_BOSS) {        /* and before it is needed */
            taken[MIS_CONSOLE_CELL] = 1;
        }
        taken[MIS_VAULT_CELL] = 1;
    }
    if (mover != MIS_NONE) {
        taken[m->at[mover]] = 0;
    }
}

static void move_to(Mission *m, uint8_t body, uint8_t cell)
{
    if (cell != m->at[body]) {
        m->at[body] = cell;
        say(m, EV_MOVE, body, 0, cell);
    }
}

/* Something is about to go off: see settle(). */
static uint8_t primed;

/* A round or a blast into something low. It only takes so many. */
static void chip(Mission *m, uint8_t cell)
{
    uint8_t here = m->ground[cell];

    if (here < CELL_COVER || (here >= CELL_RIG && !RIG_LEFT(here))) {
        return;
    }
    here = (uint8_t)(here == CELL_COVER ? CELL_FLOOR : here - 1);
    m->ground[cell] = here;
    if (here >= CELL_RIG && !RIG_LEFT(here)) {
        primed = 1;
    } else {
        say(m, EV_COVER, 0, cell, here);
    }
}

/* The things in a room that go off, on some of its low cover: three kinds to
 * a place, two bits each. In a garage it is the cars, all of them. */
#define THREE(a, b, c) (RIG_##a | RIG_##b << 2 | RIG_##c << 4)
static const uint8_t rigs[PLACE_COUNT] = {
    THREE(FUEL, POWER, FUEL),       THREE(FUEL, FUEL, FUEL),
    THREE(FUEL, POWER, FUEL),       THREE(FUEL, COOLANT, POWER),
    THREE(COOLANT, FUEL, POWER),    THREE(FUEL, POWER, FUEL),
    THREE(FUEL, POWER, COOLANT),    THREE(FUEL, COOLANT, FUEL),
    THREE(FUEL, COOLANT, POWER),    THREE(POWER, FUEL, COOLANT),
    THREE(FUEL, POWER, FUEL),       THREE(FUEL, COOLANT, POWER)
};
#undef THREE

static void rig_room(Mission *m, uint16_t seed)
{
    uint8_t place = mission_place_at(m, m->room), kinds = rigs[place];
    uint8_t cell, x = 0, kind, i, tech = m->turret_max;
    uint8_t nth = (uint8_t)((uint8_t)(seed ^ (seed >> 8)) + m->room) % 3;

    for (i = 0; i < MIS_FOES; ++i) {
        tech |= m->foe[i].hp && m->foe[i].is_tech;
    }
    primed = 0;
    for (cell = 0; cell < FIELD_CELLS; ++cell, ++x) {
        if (x == FIELD_COLS) {
            x = 0;
        }
        if (m->ground[cell] < CELL_COVER) {
            continue;
        }
        if (place != PLACE_GARAGE &&
            (x < 3 || (place == PLACE_SUITE && (x == 6 || x == 7)))) {
            continue;                        /* on top of us; or the bed */
        }
        if (nth++ == 2 && place != PLACE_GARAGE) {
            nth = 0;                         /* one in three is what it was */
            continue;
        }
        kind = kinds & 3;
        kinds = (uint8_t)(kinds >> 2 | kind << 4);
        if (kind == RIG_POWER && !tech) {
            kind = RIG_COOLANT;              /* nothing here to stop */
        }
        m->ground[cell] = CELL_RIGGED(kind, RIG_HITS);
    }
}

/* A free cell at the far end for somebody arriving in slot i. */
static uint8_t arrival(const Mission *m, const Campaign *c, uint8_t i)
{
    uint8_t x, y, cell;

    crowd(m, c, MIS_NONE);
    if (!taken[foe_cell[i]] && m->ground[foe_cell[i]] < CELL_WALL) {
        return foe_cell[i];
    }
    for (x = FIELD_COLS - 1; x > 0; --x) {
        for (y = 0; y < FIELD_ROWS; ++y) {
            cell = FIELD_CELL(x, y);
            if (!taken[cell] && m->ground[cell] < CELL_WALL) {
                return cell;
            }
        }
    }
    return foe_cell[i];
}

/* Somebody is back up. If another is standing where they fell, they roll
 * clear. */
static void stand_up(Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t i, cell, best, closest = 255, d, shared = 0;
    uint8_t here = m->at[seat];

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        shared |= i != seat && c->squad[i].level && c->squad[i].hp &&
                  m->at[i] == here;
    }
    shared |= m->vip_hp && m->at[MIS_VIP] == here;
    for (i = 0; i < MIS_FOES; ++i) {
        shared |= m->foe[i].hp && m->at[MIS_BODY_FOE + i] == here;
    }
    if (!shared) {
        return;
    }
    crowd(m, c, seat);
    best = here;
    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (cell != here && !taken[cell] && m->ground[cell] < CELL_WALL) {
            d = field_dist(cell, here);
            if (d < closest) {
                closest = d;
                best = cell;
            }
        }
    }
    move_to(m, seat, best);
}

static uint8_t high_over(const Mission *m, uint8_t from, uint8_t to)
{
    return m->ground[from] == CELL_HIGH && m->ground[to] != CELL_HIGH;
}

/* --- hidden loot ---------------------------------------------------------- */

/* Something low or tall to tuck a locker behind, away from the way in. */
static uint8_t hiding_place(const Mission *m, uint8_t cell)
{
    return cell % FIELD_COLS > 2 && m->ground[cell] >= CELL_WALL &&
           cell != MIS_VAULT_CELL && cell != MIS_CONSOLE_CELL &&
           cell != MIS_TURRET_CELL;
}

/* The nth hiding place, counting round. */
static uint8_t nth_hiding_place(const Mission *m, uint8_t nth)
{
    uint8_t cell, n = 0;

    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        n = (uint8_t)(n + hiding_place(m, cell));
    }
    if (!n) {
        return FIELD_CELL(10, 0);
    }
    nth %= n;
    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (hiding_place(m, cell) && !nth--) {
            break;
        }
    }
    return cell;
}

/* A consumable you might find in somebody's locker. */
static const uint8_t found_item[5] = {
    ITEM_REPAIR_KIT, ITEM_EMP, ITEM_FRAG, ITEM_RAM_BATTERY, ITEM_TRAUMA_KIT
};

#ifdef MIS_POD
static uint8_t owned(const Campaign *c, uint8_t gear)
{
    uint8_t i, has = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        has |= c->stash[i] == gear;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        has |= c->squad[i].level && (c->squad[i].pocket[0] == gear ||
                                     c->squad[i].pocket[1] == gear);
    }
    return has;
}

/* A prototype: one you have not got, while there is one. */
static uint8_t proto_for(const Campaign *c, uint8_t dice)
{
    uint8_t i, gear = 0;

    for (i = 0; i < PROTO_END - 1; ++i) {
        gear = PG_GEAR(GEAR_PROTO, 1 + (dice + i) % (PROTO_END - 1),
                       BJ_COND_MINT);
        if (!owned(c, gear)) {
            break;
        }
    }
    return gear;
}

/* The Sys-Op is beaten, and may have left something behind. It comes from the
 * job's seed: the fight's dice do not know. */
static void spoils(Mission *m, const Campaign *c)
{
    uint8_t dice = (uint8_t)((uint16_t)((c->job.seed + 77u) * 40503u) >> 8);

    if (dice % MIS_PROTO_ODDS || m->hauls >= MIS_HAULS) {
        return;
    }
    memset(&m->haul[m->hauls], 0, sizeof m->haul[0]);
    m->haul[m->hauls].kind = HAUL_GEAR;
    m->haul[m->hauls].item = proto_for(c, (uint8_t)(dice / MIS_PROTO_ODDS));
    say(m, EV_PROTO, 0, m->hauls++, 0);
}
#endif

/* Whether this room hides anything, where, and what. It comes from the job's
 * own seed, so a room keeps its secret however the fight goes. */
static void hide_stash(Mission *m, const Campaign *c)
{
    Haul *h = &m->stash_loot;
    uint16_t rng = (uint16_t)(c->job.seed ^
                              (uint16_t)((m->room + 1u) * 0x9E37u));
    uint16_t pay = procgen_base_pay(m->def.sec_level);
    uint8_t tier = (uint8_t)((m->def.sec_level + 1) / 2);
    uint8_t r, safe;

    m->stash = STASH_NONE;
    m->stash_state = STASH_HIDDEN;
    memset(h, 0, sizeof *h);
    if (roll_below(&rng, 100) >= MIS_STASH_PCT) {
        return;
    }
    safe = roll_below(&rng, 100) < MIS_SAFE_PCT;
    m->stash = safe ? STASH_SAFE : STASH_LOCKER;
    m->stash_cell = nth_hiding_place(m, roll_below(&rng, FIELD_CELLS));

    r = roll_below(&rng, 100);
    if (!safe) {
        if (r < 50) {
            h->cash = (uint16_t)(pay / 5);
        } else if (r < 75) {
            h->kind = HAUL_GEAR;          /* a fair gun or vest */
            h->item = PG_GEAR(roll_below(&rng, 2), tier, BJ_COND_WORN);
        } else {
            h->kind = HAUL_ITEM;
            h->item = found_item[roll_below(&rng, 5)];
        }
        return;
    }
    if (r >= 90 && m->room && tier < 5) {  /* the rare one, further in */
        h->kind = HAUL_GEAR;
        h->item = PG_GEAR(roll_below(&rng, GEAR_KINDS), tier + 1,
                          BJ_COND_MINT);
#ifdef MIS_POD
    } else if (r < PROTO_SAFE && m->def.sec_level >= MIS_SYSOP_SEC) {
        h->kind = HAUL_GEAR;
        h->item = proto_for(c, (uint8_t)(rng >> 8));
#endif
    } else if (r < 45 || r >= 90) {
        h->cash = (uint16_t)(pay / 3);
    } else if (r < 70) {
        h->kind = HAUL_GEAR;
        h->item = PG_GEAR(roll_below(&rng, GEAR_KINDS), tier, BJ_COND_MINT);
    } else {
        h->kind = HAUL_ROM;
        h->item = (uint8_t)(1 + roll_below(&rng, ROM_END - 1));
        h->cash = (uint16_t)(pay / 3);    /* if the deck has it already */
    }
}

static void take_stash(Mission *m, uint8_t seat)
{
    m->stash_state = STASH_OPEN;
    if (m->hauls < MIS_HAULS) {
        m->haul[m->hauls] = m->stash_loot;
        say(m, EV_OPENED, seat, m->hauls++, 0);
    }
}

static uint8_t loot_d20(Mission *m)
{
    return (uint8_t)(1 + roll_below(&m->loot_rng, 20));
}

#ifdef MIS_GHOSTS
#define GHOST_CELL  FIELD_CELL(1, 2)     /* just inside the door */

/* The Sys-Op's ghost, at the console. */
static void raise_op(Mission *m, const Campaign *c)
{
    uint8_t all = (uint8_t)(SIGNAL_OP + SIGNAL_SEC * hack_sec(m));

    m->haunt[GHOST_OP] = MIS_CONSOLE_CELL;
    m->signal_max[GHOST_OP] = all;
    m->signal[GHOST_OP] = (uint8_t)(all - all * c->job.data / 20);
    m->held[GHOST_OP] = m->open_to[GHOST_OP] = 0;
    m->op_wait = OP_FIRST;
    m->op_tired = 0;
    m->op_calls = OP_CALLS;
#ifdef MIS_POD
    m->melted = m->gas = m->ward = m->lights = m->charged = 0;
    m->gear_wait = mission_gear(m->sysop) == GEAR_ALL ? ALL_FIRST
                                                      : GEAR_FIRST;
    if (mission_gear(m->sysop) == GEAR_DRONES) {
        m->op_calls = SWARM_CALLS;
    }
    m->gear_next = m->total_turns % (GEAR_ALL - 1);  /* and not with a roll */
#endif
    m->dare = DARE_NONE;
}

static void raise_you(Mission *m, const Campaign *c)
{
    m->haunt[GHOST_YOU] = GHOST_CELL;
    m->signal[GHOST_YOU] = m->signal_max[GHOST_YOU] =
        (uint8_t)(SIGNAL_YOU + SIGNAL_TIER * campaign_deck_tier(c) -
                  SIGNAL_WEAR * PG_GEAR_COND(c->deck.gear));
    m->held[GHOST_YOU] = m->open_to[GHOST_YOU] = 0;
    m->drift = MIS_DRIFT;
    m->spent = 0;
}
#endif

static void enter_room(Mission *m, const Campaign *c)
{
    uint8_t i, first = MIS_NONE, turret;
    uint8_t final = m->room + 1 == m->def.room_count;

    memset(m->foe, 0, sizeof m->foe);
    m->turn = 0;
    m->hiding = m->fogged = 0;
    m->turret_stun = 0;
    m->turret_ours = 0;
    memset(m->up, 0, sizeof m->up);
    m->sysop = 0;
    m->rounds_won = m->rounds_lost = 0;
    m->hold = 0;
    m->boss_phase = 0;
    m->surge = 0;
#ifdef MIS_ORDERS
    m->open = m->moved = m->acted = 0;
#endif
    m->vip_hp = 0;
    m->vip_max = 0;

    /* The same kind of place is not always the same way up. */
    field_load(m->ground, mission_place_at(m, m->room),
               (uint8_t)(((c->job.seed >> 3) ^ m->room) & 1u));
    hide_stash(m, c);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m->at[i] = crew_cell[i];
    }
    m->at[MIS_VIP] = VIP_CELL;
    for (i = 0; i < MIS_GUARDS; ++i) {
        m->at[MIS_BODY_FOE + i] = foe_cell[i];
    }
#ifdef MIS_POD
    for (; i < MIS_FOES; ++i) {
        m->at[MIS_BODY_FOE + i] = MIS_CONSOLE_CELL;
    }
#endif

    if (m->story) {
        const StoryRoom *s = &story_map(m->story, m->part)->room[m->room];

        for (i = 0; i < MIS_GUARDS && s->foe[i] != MIS_NONE; ++i) {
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
        for (i = 0; i < MIS_GUARDS && first != MIS_NONE; ++i) {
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
    rig_room(m, c->job.seed);

    /* The Architect waits until the mech is down. */
    if (final && m->rule != RULE_BOSS) {
        m->sysop = mission_sysop(m->def.corp_id, m->def.sec_level,
                                 m->def.seed, m->story, m->part);
    }
#ifdef MIS_GHOSTS
    raise_you(m, c);
    raise_op(m, c);
#endif
    if (final && m->rule == RULE_SURGE) {
        m->surge = 1;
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
    m->loot_rng = (uint16_t)(m->rng ^ 0xA5C3u);

    m->ram = m->ram_max = campaign_ram(c);

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
            m->cyber[i] = campaign_cyber(c, c->squad[i].name,
                                         c->squad[i].level);
            if (has_cyber(m, i, CYB_HEART)) {
                m->hearts |= (uint8_t)(1u << i);
            }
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

/* The level of the hack in hand: the job's, or the Architect's. */
static uint8_t hack_sec(const Mission *m)
{
    if (m->sysop == 1 + DS_ARCHITECT) {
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

/* --- the Sys-Op ----------------------------------------------------------- */

uint8_t mission_sysop(uint8_t corp, uint8_t sec, uint16_t seed,
                      uint8_t story, uint8_t part)
{
    if (story) {
        uint8_t rule = story_map(story, part)->rule;

        return rule == RULE_BOSS ? 1 + DS_ARCHITECT
             : rule == RULE_UPLINK || rule == RULE_SURGE
                   ? (uint8_t)(1 + corp) : 0;
    }
    if (sec < MIS_SYSOP_SEC ||
        (uint8_t)((uint16_t)(seed * 40503u) >> 8) % MIS_SYSOP_ODDS) {
        return 0;
    }
    return (uint8_t)(1 + corp);
}

uint8_t mission_duel_due(const Mission *m)
{
#ifdef MIS_GHOSTS
    return m->phase == MIS_COMBAT && m->sysop && m->dare;
#else
    return m->phase == MIS_COMBAT && m->sysop && !m->hold;
#endif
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
#ifdef MIS_GHOSTS
    if (turns > 1 && mission_near(m, target)) {
        --turns;
    }
#endif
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

    /* With the Sys-Op on the line, the netrunner can do nothing else. */
    if (m->phase != MIS_COMBAT || mission_duel_due(m) ||
        !mission_is_quickhack(action) || target > MIS_TGT_TURRET ||
        mission_cost(m, action) > m->ram || free_slot(m, target) == MIS_NONE) {
        return 0;
    }
#ifdef MIS_GHOSTS
    if (m->sysop && (MIS_DID(m, DID_WORLD) || m->held[GHOST_YOU] ||
                     mission_locked_out(m))) {
        return 0;
    }
#endif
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

#ifdef MIS_GHOSTS
static uint8_t target_cell(const Mission *m, uint8_t target)
{
    return target == MIS_TGT_OP ? m->haunt[GHOST_OP]
         : target < MIS_FOES ? m->at[MIS_BODY_FOE + target] : MIS_TURRET_CELL;
}

/* In a straight line, through whatever is there: from a cell to within reach of
 * another, or as far as so many steps go. */
static uint8_t float_to(uint8_t from, uint8_t to, uint8_t reach,
                        uint8_t steps)
{
    uint8_t x = from % FIELD_COLS, y = from / FIELD_COLS;
    uint8_t tx = to % FIELD_COLS, ty = to / FIELD_COLS;

    while (steps && field_dist(FIELD_CELL(x, y), to) > reach) {
        x = (uint8_t)(x + (x < tx) - (x > tx));
        y = (uint8_t)(y + (y < ty) - (y > ty));
        --steps;
    }
    return FIELD_CELL(x, y);
}

/* Your ghost, with what it has left. */
static void go_near(Mission *m, uint8_t to, uint8_t reach)
{
    uint8_t cell = float_to(m->haunt[GHOST_YOU], to, reach, m->drift);

    m->drift = (uint8_t)(m->drift - field_dist(m->haunt[GHOST_YOU], cell));
    m->haunt[GHOST_YOU] = cell;
}

uint8_t mission_near(const Mission *m, uint8_t target)
{
    return !m->held[GHOST_YOU] &&
           field_dist(m->haunt[GHOST_YOU], target_cell(m, target)) <=
           m->drift + MIS_NEAR;
}

uint8_t mission_haunt(Mission *m, uint8_t cell)
{
    if (m->phase != MIS_COMBAT || mission_duel_due(m) ||
        m->held[GHOST_YOU] || mission_locked_out(m) || cell >= FIELD_CELLS ||
        cell == m->haunt[GHOST_YOU] ||
        field_dist(m->haunt[GHOST_YOU], cell) > m->drift) {
        return 0;
    }
    go_near(m, cell, 0);
    return 1;
}
#endif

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
#ifdef MIS_GHOSTS
    go_near(m, target_cell(m, target), MIS_NEAR);
    m->spent |= DID_WORLD;
#endif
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
            stand_up(m, c, i);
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
    if (m->phase != MIS_COMBAT || mission_duel_due(m)) {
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
#ifdef MIS_GHOSTS
    if (mission_locked_out(m) && action != DO_JAMMER) {
        return 0;                            /* only that works from outside */
    }
#endif
    switch (action) {
#ifdef MIS_GHOSTS
    case DO_JOLT:
    case DO_SNARE:
    case DO_SHOVE:
    case DO_DUEL:
        return m->sysop && !MIS_DID(m, DID_NET) && !m->held[GHOST_YOU] &&
               mission_cost(m, action) <= m->ram &&
               field_dist(m->haunt[GHOST_YOU], m->haunt[GHOST_OP]) <=
               m->drift + (action <= DO_SNARE ? MIS_REACH : MIS_NEAR);
#endif
#ifdef MIS_POD
    case DO_MELT:
        return m->sysop && !m->spent && !m->held[GHOST_YOU] &&
               m->melted < MIS_MELT && mission_cost(m, action) <= m->ram &&
               field_dist(m->haunt[GHOST_YOU], MIS_CONSOLE_CELL) <=
               m->drift + MIS_REACH;
    case DO_COUNTER:
        return m->sysop && !m->spent && !m->held[GHOST_YOU] &&
               mission_cost(m, action) <= m->ram &&
               mission_gear_up(m) != GEAR_NONE;
#endif
    case DO_PAYLOAD:
        return payload_can(m, c);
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

#ifdef MIS_POD
/* What gets past the shield round a foe, if there is one. */
static uint8_t block(Mission *m, uint8_t who, uint8_t i, uint8_t dmg)
{
    Foe *f = &m->foe[i];
    uint8_t took = f->shield < dmg ? f->shield : dmg;

    if (!took || !f->hp) {
        return dmg;
    }
    f->shield = (uint8_t)(f->shield - took);
    say(m, EV_BLOCK, who, i, took);
    return (uint8_t)(dmg - took);
}

/* An EMP, or a battery going up, and there is none. */
static void short_out(Mission *m, uint8_t i)
{
    block(m, MIS_NONE, i, m->foe[i].shield);
}
#else
#define block(m, who, i, dmg) (dmg)
#endif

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
    if (!*hp && seat != MIS_VIP && (m->hearts & (1u << seat))) {
        m->hearts ^= (uint8_t)(1u << seat);
        *hp = (uint8_t)(campaign_max_hp(c->squad[seat].level) / HEART_HP);
        say(m, EV_CYBER, seat, CYB_HEART, *hp);
        return;
    }
    if (!*hp) {
        say(m, EV_SEAT_DOWN, 0, seat, 0);
    }
}

/* --- what goes off -------------------------------------------------------- */

static uint8_t seat_armor(const Mission *m, const Campaign *c, uint8_t seat);

/* Filled in afresh for every question, and never while a route is worked out:
 * the C64 has no room for another. */
#define area taken
#define WENT 0x80                        /* a thing that is going off       */

static void fill(uint8_t cell, uint8_t reach, uint8_t harm)
{
    uint8_t x = cell, y = 0, right, low, i;

    while (x >= FIELD_COLS) {            /* no division: it is asked often */
        x = (uint8_t)(x - FIELD_COLS);
        ++y;
    }
    right = (uint8_t)(x + reach < FIELD_COLS ? x + reach : FIELD_COLS - 1);
    low = (uint8_t)(y + reach < FIELD_ROWS ? y + reach : FIELD_ROWS - 1);
    x = x > reach ? (uint8_t)(x - reach) : 0;
    y = y > reach ? (uint8_t)(y - reach) : 0;
    for (cell = FIELD_CELL(0, y); y <= low; ++y) {
        for (i = x; i <= right; ++i) {
            area[(uint8_t)(cell + i)] |= harm;
        }
        cell = (uint8_t)(cell + FIELD_COLS);
    }
}

const uint8_t *mission_spread(const Mission *m, uint8_t order, uint8_t cell)
{
    static const uint8_t harm[3] = { HARM_BLAST, HARM_SHORT, HARM_FOG };
    static const uint8_t reach[3] = { 1, 2, 1 };
    uint8_t i, kind, here, more = 1;

    memset(area, 0, sizeof taken);
    if (order == ORD_FRAG) {
        fill(cell, MIS_BLAST, HARM_THROWN | HARM_BLAST);
    } else if (order == ORD_EMP) {
        fill(cell, MIS_BLAST, HARM_THROWN | HARM_SHORT);
    }
    /* what is set off by that, and by what that sets off */
    while (more) {
        more = 0;
        for (i = 0; i < FIELD_CELLS; ++i) {
            here = m->ground[i];
            if (here < CELL_RIG || (area[i] & WENT) ||
                (RIG_LEFT(here) && !(area[i] & HARM_BLAST) &&
                 !(order == ORD_SHOOT && i == cell))) {
                continue;
            }
            kind = RIG_KIND(here);
            fill(i, reach[kind], harm[kind]);
            area[i] |= WENT;
            more = 1;
        }
    }
    return area;
}

/* What of that does something to a body: the HARM_* bits, or 0. */
static uint8_t touched(const Mission *m, const Campaign *c, uint8_t body)
{
    uint8_t mask = HARM_BLAST | HARM_FOG, here = MIS_TURRET_CELL, up;

    if (body < MIS_BODIES) {
        here = m->at[body];
    }
    if (body == MIS_BODIES) {
        up = m->turret_hp;
        mask = HARM_BLAST | HARM_SHORT;
    } else if (body >= MIS_BODY_FOE) {
        const Foe *f = &m->foe[body - MIS_BODY_FOE];

        up = f->hp;
        if (f->is_tech                   /* nothing to anyone made of meat */
#ifdef MIS_POD
            || f->shield                 /* but to what is round them */
#endif
            ) {
            mask |= HARM_SHORT;
        }
    } else if (body == MIS_VIP) {
        up = m->vip_hp;
        mask = HARM_BLAST;
    } else {
        up = seat_up(c, body);
    }
    here = area[here];
    return up && (here & mask) ? (uint8_t)(here & (mask | HARM_THROWN)) : 0;
}

#ifdef MIS_POD
/* What is left of a hit on the pod. */
static uint8_t through(const Mission *m, uint8_t dmg, uint8_t pierce)
{
    uint8_t soak = mission_pod_soak(m);

    soak = soak > pierce ? (uint8_t)(soak - pierce) : 0;
    return dmg > soak ? (uint8_t)(dmg - soak) : 0;
}

uint8_t mission_pod_soak(const Mission *m)
{
    return (uint8_t)(POD_SOAK + hack_sec(m) - POD_MELT * m->melted);
}

uint8_t mission_pod_next(const Mission *m)
{
    return (uint8_t)(mission_pod_soak(m) - POD_MELT);
}

uint8_t mission_pod_shot(const Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t pierce = 0;

    if (campaign_specialty(c->squad[seat].name) == SPEC_BREACHER) {
        pierce = m->kit & (1u << SPEC_BREACHER) ? POD_BREACH + POD_AP
                                                : POD_BREACH;
    }
    if (m->sysop && mission_charge(m, c, seat)) {
        return MIS_CHARGE_DMG;
    }
    return m->sysop ? through(m, campaign_damage(&c->squad[seat]), pierce) : 0;
}

uint8_t mission_charge(const Mission *m, const Campaign *c, uint8_t seat)
{
    return !m->charged && CAN(c, seat, CAN_CHARGE) &&
           mission_can_throw(m, seat, MIS_CONSOLE_CELL);
}

uint8_t mission_pod_throw(const Mission *m, uint8_t order)
{
    return m->sysop ? through(m, order == ORD_EMP ? EMP_DMG : BLAST_DMG, 0)
                    : 0;
}

/* What is going off as mission_spread() last had it does to them. */
static uint8_t pod_burst(const Mission *m)
{
    uint8_t harm = area[MIS_CONSOLE_CELL];

    if (!m->sysop) {
        return 0;
    }
    if (harm & HARM_BLAST) {
        return through(m, harm & HARM_THROWN ? BLAST_DMG : RIG_DMG, 0);
    }
    return (harm & HARM_THROWN) && (harm & HARM_SHORT)
        ? through(m, EMP_DMG, 0) : 0;
}
#endif

uint16_t mission_caught(const Mission *m, const Campaign *c, uint8_t order,
                        uint8_t cell)
{
    uint16_t caught = 0;
    uint8_t i;

    mission_spread(m, order, cell);
    for (i = 0; i <= MIS_BODIES; ++i) {
        if (touched(m, c, i)) {
            caught |= (uint16_t)(1u << i);
        }
    }
#ifdef MIS_POD
    if (pod_burst(m)) {
        caught |= MIS_POD_BIT;
    }
#endif
    return caught;
}

/* What it comes to for everyone in it, whoever they are with. */
static void burst(Mission *m, Campaign *c, uint8_t order, uint8_t cell)
{
    uint8_t i, harm, dmg, armor;
    Foe *f;
#ifdef MIS_POD
    uint8_t pod;
#endif

    mission_spread(m, order, cell);
#ifdef MIS_POD
    pod = pod_burst(m);
#endif
    primed = 0;
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (area[i] & WENT) {
            harm = RIG_KIND(m->ground[i]);
            m->ground[i] = CELL_FLOOR;
            say(m, EV_RIG, harm, i, 0);
        }
    }
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (area[i] & HARM_BLAST) {
            chip(m, i);
        }
    }
#ifdef MIS_POD
    for (i = 0; i < MIS_FOES; ++i) {
        if (area[m->at[MIS_BODY_FOE + i]] & HARM_SHORT) {
            short_out(m, i);
        }
    }
#endif
    for (i = 0; i <= MIS_BODIES; ++i) {
        harm = touched(m, c, i);
        if (!harm) {
            continue;
        }
        dmg = 0;
        if (harm & HARM_BLAST) {
            dmg = harm & HARM_THROWN ? BLAST_DMG : RIG_DMG;
        } else if ((harm & HARM_THROWN) && (harm & HARM_SHORT)) {
            dmg = EMP_DMG;
        }
        if (harm & HARM_FOG) {
            say(m, EV_FOG, i, 0, 0);
        }
        if (i < MIS_BODY_FOE) {          /* ours: armor is some help */
            if (harm & HARM_FOG) {
                m->fogged |= (uint8_t)(1u << i);
            }
            if (dmg) {
                armor = seat_armor(m, c, i);
                dmg = dmg > armor + 1 ? (uint8_t)(dmg - armor) : 1;
#ifdef CAM_POCKETS
                if (CAN(c, i, CAN_MASK)) {
                    dmg = (uint8_t)((dmg + 1) / 2);
                }
#endif
                say(m, EV_BLAST, i, 0, dmg);
                hurt_seat(m, c, i, dmg);
            }
            continue;
        }
        f = &m->foe[i - MIS_BODY_FOE];   /* or for the turret, not used */
        if (harm & HARM_SHORT) {
            if (i == MIS_BODIES) {
                if (m->turret_stun < RIG_TURNS) {
                    m->turret_stun = RIG_TURNS;
                }
            } else if (f->frozen < RIG_TURNS) {
                f->frozen = RIG_TURNS;
            }
            if (!dmg) {
                say(m, EV_SHORT, i, 0, 0);
            }
        }
        if (i < MIS_BODIES && dmg) {
            dmg = block(m, MIS_NONE, (uint8_t)(i - MIS_BODY_FOE), dmg);
        }
        if (dmg) {
            say(m, EV_BLAST, i, 0, dmg);
        }
        if (i == MIS_BODIES) {
            if (dmg) {
                hurt_turret(m, dmg);
            }
            continue;
        }
        if ((harm & HARM_FOG) && f->blinded < RIG_TURNS) {
            f->blinded = RIG_TURNS;
        }
        if (harm & HARM_BLAST) {
            f->armor = f->armor > 2 ? (uint8_t)(f->armor - 2) : 0;
        }
        hurt_foe(m, (uint8_t)(i - MIS_BODY_FOE), dmg);
    }
#ifdef MIS_POD
    if (pod) {
        pod_hit(m, c, MIS_NONE, pod);
    }
#endif
}

/* Whatever the last shot set off. */
static void settle(Mission *m, Campaign *c)
{
    if (primed) {
        burst(m, c, ORD_COUNT, 0);
    }
}

/* Somebody shoots at the thing in a cell, needing this much on the die. */
static void shoot_rig(Mission *m, uint8_t body, uint8_t cell, int8_t mods)
{
    uint8_t roll = d20(m);
    uint8_t hit = roll == 20 || (roll != 1 && roll + mods >= RIG_DC);

    say(m, EV_SHOT_RIG, body, cell, hit);
    if (hit) {
        m->ground[cell] = CELL_RIGGED(RIG_KIND(m->ground[cell]), 0);
        primed = 1;
    }
}

/* The harm to one side in setting off the thing in a cell. None at all if it
 * would catch any of the other. */
static uint8_t rig_worth(const Mission *m, const Campaign *c, uint8_t cell,
                         uint8_t theirs)
{
    uint16_t caught = mission_caught(m, c, ORD_SHOOT, cell);
    uint8_t i, harm, sum = 0;
    const Foe *f;

    if (theirs ? caught >> MIS_BODY_FOE
               : caught & ((1u << MIS_BODY_FOE) - 1)) {
        return 0;
    }
    for (i = 0; i <= MIS_BODIES; ++i) {
        harm = touched(m, c, i);
        if (harm & HARM_BLAST) {
            sum += RIG_DMG;
        } else if (!harm || i < MIS_BODY_FOE) {
            continue;
        } else if (i == MIS_BODIES) {
            sum += m->turret_stun ? 0 : 8;
        } else {
            f = &m->foe[i - MIS_BODY_FOE];
            if (!f->frozen) {
                sum += harm & HARM_SHORT ? 8 : f->blinded ? 0 : 5;
            }
        }
    }
#ifdef MIS_POD
    sum = (uint8_t)(sum + pod_burst(m));
#endif
    return sum;
}

/* The best thing to shoot at from a cell, for one side or the other, if any
 * is worth it. Theirs only think of it for blowing up two of us or more. */
static uint8_t best_rig(const Mission *m, const Campaign *c, uint8_t from,
                        uint8_t theirs)
{
    uint8_t cell, worth, best = MIS_NONE;
    uint8_t most = theirs ? RIG_CREW * RIG_DMG - 1 : RIG_WORTH - 1;

    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (m->ground[cell] < CELL_RIG ||
            !field_sees(m->ground, from, cell)) {
            continue;
        }
        worth = rig_worth(m, c, cell, theirs);
        if (worth > most) {
            most = worth;
            best = cell;
        }
    }
    return best;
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
#ifdef MIS_POD
            short_out(m, i);
#endif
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

static void frag_burst(Mission *m, Campaign *c, uint8_t seat)
{
    uint8_t i, cell;

    say(m, EV_FRAG, seat, 0, FRAG_DMG);
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            /* whatever they were crouched behind */
            for (cell = 0; cell < FIELD_CELLS; ++cell) {
                if (field_dist(cell, m->at[MIS_BODY_FOE + i]) < 2) {
                    if (m->ground[cell] >= CELL_RIG) {   /* straight off */
                        m->ground[cell] = (uint8_t)
                            (m->ground[cell] - RIG_LEFT(m->ground[cell]) + 1);
                    }
                    chip(m, cell);
                }
            }
            m->foe[i].armor = m->foe[i].armor > 2
                ? (uint8_t)(m->foe[i].armor - 2) : 0;
            hurt_foe(m, i, block(m, MIS_NONE, i, FRAG_DMG));
        }
    }
    settle(m, c);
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
    frag_burst(m, c, seat);
    return 1;
}

/* The first merc lying where they fell, or MIS_NONE. */
static uint8_t first_down(const Campaign *c)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level && !c->squad[i].hp) {
            return i;
        }
    }
    return MIS_NONE;
}

/* Where the defenders are, for choosing where to stand. */
static uint8_t foes_at(const Mission *m, uint8_t *out)
{
    uint8_t i, n = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp) {
            out[n++] = m->at[MIS_BODY_FOE + i];
        }
    }
    if (!n && m->turret_hp && !m->turret_ours) {
        out[n++] = MIS_TURRET_CELL;
    }
    return n;
}

#ifdef MIS_POD
/* No merc goes into the gas of their own accord: not now, and as a rule not
 * where it is about to be. */
static void shun(const Mission *m)
{
    uint8_t i;

    for (i = 0; i < FIELD_CELLS; ++i) {
        if (mission_gassed(m, i) == 1) {
            taken[i] = 1;
        }
    }
}

/* And whoever is in it, or in the light, gets out, to the best place they can
 * reach. Nobody runs from a light to where they can do nothing. */
static uint8_t flee(const Mission *m, const Campaign *c, uint8_t seat,
                    const uint8_t *enemy, uint8_t n)
{
    uint8_t steps[FIELD_CELLS], i, e, gas, seen, best = m->at[seat];
    uint8_t masked = CAN(c, seat, CAN_MASK), shaded = CAN(c, seat, CAN_VISOR);
    uint8_t choking = !masked && mission_gassed(m, best);
    int16_t score, most = -32000;

    crowd(m, c, seat);
    field_reach(m->ground, taken, m->at[seat], MOVE_CREW, steps);
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (steps[i] == FIELD_NONE) {
            continue;
        }
        gas = masked ? 0 : mission_gassed(m, i);
        score = (int16_t)((gas == 1 ? -200 : gas ? -40 : 0) - steps[i]);
        if (gas == 1) {                  /* too deep in: nearer the edge */
            score = (int16_t)(score + 10 * field_dist(i, m->gas_at));
        }
        if (!shaded && mission_lit(m, i)) {
            score = (int16_t)(score - 20);
        }
        for (e = seen = 0; e < n; ++e) {
            if (field_sees(m->ground, i, enemy[e])) {
                seen = 1;
                score = (int16_t)(score + 4 -
                    (field_cover(m->ground, i, enemy[e]) == FIELD_NONE ? 9
                                                                       : 0));
            }
        }
        if (seen && !choking) {
            score = (int16_t)(score + 40);
        }
        if (score > most) {
            most = score;
            best = i;
        }
    }
    return best;
}
#endif

/* Pushers close in, the medic and the talker hang back, and a medic with a
 * hypo left goes to whoever is down. Nobody gives up cover they can shoot
 * from, and somebody with a blade beside them counts as no cover at all. */
static uint8_t merc_spot(const Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t enemy[MIS_FOES];
    uint8_t n = foes_at(m, enemy), spec, want, down;

#ifdef MIS_POD
    /* Nobody left but the one in the pod: to where they can see that. */
    if (!n && m->sysop && (mission_pod_shot(m, c, seat) ||
                           (!m->charged && CAN(c, seat, CAN_CHARGE)))) {
        enemy[n++] = MIS_CONSOLE_CELL;
    }
    if ((mission_gassed(m, m->at[seat]) && !CAN(c, seat, CAN_MASK)) ||
        (mission_lit(m, m->at[seat]) && !CAN(c, seat, CAN_VISOR))) {
        return flee(m, c, seat, enemy, n);
    }
#endif

    spec = campaign_specialty(c->squad[seat].name);
    want = spec == SPEC_BREACHER || spec == SPEC_HEAVY ? WANT_PUSH
         : spec == SPEC_MEDIC || spec == SPEC_FACE ? WANT_BACK : WANT_LINE;
    /* Once the first shots are traded, they press. */
    if (m->turn > 1) {
        want = (uint8_t)(want - 2);
    }
    down = first_down(c);
    crowd(m, c, seat);
#ifdef MIS_POD
    if (!CAN(c, seat, CAN_MASK)) {
        shun(m);
    }
#endif
    if (spec == SPEC_MEDIC && m->revives && down != MIS_NONE) {
        return field_toward(m->ground, taken, m->at[seat], m->at[down],
                            MOVE_CREW + 1, 1);
    }
    if (field_holds(m->ground, m->at[seat], enemy, n)) {
        return m->at[seat];
    }
    return field_choose(m->ground, taken, m->at[seat], MOVE_CREW, enemy, n,
                        want, (uint8_t)(m->total_turns * 3 + seat));
}

/* Who a merc can see to shoot, somebody in the open first. */
static uint8_t aim_at(const Mission *m, uint8_t seat)
{
    uint8_t i, there, seen = MIS_NONE;

    for (i = 0; i < MIS_FOES; ++i) {
        there = m->at[MIS_BODY_FOE + i];
        if (!m->foe[i].hp || !field_sees(m->ground, m->at[seat], there)) {
            continue;
        }
        if (field_cover(m->ground, there, m->at[seat]) == FIELD_NONE) {
            return i;
        }
        if (seen == MIS_NONE) {
            seen = i;
        }
    }
    return seen;
}

static uint8_t badly_hurt(const Campaign *c, uint8_t seat)
{
    return (uint16_t)c->squad[seat].hp * 100 <=
           (uint16_t)campaign_max_hp(c->squad[seat].level) * MIS_HURT_PCT;
}

/* The badly hurt sit the fight out when somebody fitter can finish it and
 * there is somewhere to do it. A medic with someone to get up carries on.
 * 1 if this one is lying low. */
static uint8_t lie_low(Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t enemy[MIS_FOES];
    uint8_t n, i, to, fit = 0, bit = (uint8_t)(1 << seat);

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        fit |= i != seat && seat_up(c, i) && !badly_hurt(c, i);
    }
    n = foes_at(m, enemy);
#ifdef MIS_POD
    if (mission_gassed(m, m->at[seat]) &&        /* not here, they don't */
        !CAN(c, seat, CAN_MASK)) {
        fit = 0;
    }
#endif
    if (fit && n && badly_hurt(c, seat) &&
        !(campaign_specialty(c->squad[seat].name) == SPEC_MEDIC &&
          m->revives && first_down(c) != MIS_NONE)) {
        crowd(m, c, seat);
#ifdef MIS_POD
        shun(m);
#endif
        to = field_refuge(m->ground, taken, m->at[seat], MOVE_CREW, enemy, n);
        if (to != FIELD_NONE) {
            move_to(m, seat, to);
            if (!(m->hiding & bit)) {
                say(m, EV_HIDE, seat, 0, 0);
            }
            m->hiding |= bit;
            return 1;
        }
    }
    m->hiding &= (uint8_t)~bit;
    return 0;
}

/* The room is quiet: a medic on their feet brings the hurt up to half. */
static void patch_up(Mission *m, Campaign *c)
{
    uint8_t i, medic = 0, half;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        medic |= seat_up(c, i) &&
                 campaign_specialty(c->squad[i].name) == SPEC_MEDIC;
    }
    for (i = 0; medic && i < CAM_SQUAD_MAX; ++i) {
        half = (uint8_t)(campaign_max_hp(c->squad[i].level) / 2);
        if (seat_up(c, i) && c->squad[i].hp < half) {
            c->squad[i].hp = half;
            say(m, EV_PATCH, 0, i, half);
        }
    }
}

/* Sizing up a shot at a foe, a thing that goes off, or for MIS_NONE at the
 * turret: what is added to
 * the roll, what it has to come to, and what a hit does, extra included.
 * Returns the cell that covers the target. */
static uint8_t size_up(const Mission *m, const Campaign *c, uint8_t seat,
                       uint8_t target, uint8_t extra, int8_t *mods,
                       int8_t *dc, uint8_t *harm)
{
    const SquadMember *s = &c->squad[seat];
    const Foe *f;
    uint8_t there = target == MIS_NONE ? MIS_TURRET_CELL
                  : target >= MIS_TGT_RIG ? target - MIS_TGT_RIG
                                          : m->at[MIS_BODY_FOE + target];
    uint8_t cover = FIELD_NONE, spec = campaign_specialty(s->name);
    uint8_t ap = spec == SPEC_BREACHER && (m->kit & (1u << SPEC_BREACHER));
    uint8_t dmg = (uint8_t)(campaign_damage(s) + extra), pierce, armor;
    int8_t total, need;

    total = (int8_t)(campaign_attack(s->level) + campaign_roll_mod(s->weapon));
    if (has_cyber(m, seat, CYB_EYES)) {
        total = (int8_t)(total + EYES_AIM);
    }
    if (high_over(m, m->at[seat], there)) {
        total = (int8_t)(total + HIGH_BONUS);
    }
#ifdef CAM_POCKETS
    if (CAN(c, seat, CAN_VISOR)) {
        total = (int8_t)(total + VISOR_AIM);
    }
#endif
    /* Aether's strobes spoil aim, except through a Titan-Shell. */
    if (m->turret_hp && !m->turret_ours && m->def.corp_id == CORP_AETHER &&
        PG_GEAR_TIER(s->armor) < 5 && !CAN(c, seat, CAN_VISOR)) {
        total = (int8_t)(total - 2);
    }
    if ((m->fogged & (1u << seat))
#ifdef MIS_POD
        || (mission_lit(m, m->at[seat]) && !CAN(c, seat, CAN_VISOR))
#endif
        ) {
        total = (int8_t)(total - FOG_AIM);
    }
    need = (int8_t)(10 + m->def.sec_level / 2 + diff_dc[c->difficulty]);
    if (target == MIS_NONE) {
        dmg = dmg > 5 ? (uint8_t)(dmg - 2) : 3;
        if (spec == SPEC_BREACHER) {
            dmg = (uint8_t)(dmg + BREACH_TURRET + (ap ? AP_PIERCE : 0));
        }
#ifdef MIS_POD
    } else if (target == MIS_TGT_POD && m->sysop) {
        need = RIG_DC;                           /* it is the size of a car */
        dmg = mission_pod_shot(m, c, seat);
        if (mission_charge(m, c, seat)) {
            need = -100;                         /* and this sticks to it */
        } else {
            dmg = dmg ? (uint8_t)(dmg + extra) : 0;
        }
#endif
    } else if (target >= MIS_TGT_RIG) {
        need = RIG_DC;
        dmg = 0;
    } else {
        f = &m->foe[target];
        if (f->frozen || f->blinded) {
            need = 7;                            /* no dodge */
        }
        if (f->frozen) {
            total = (int8_t)(total + 2);
        }
        cover = field_cover(m->ground, there, m->at[seat]);
        if (cover == FIELD_NONE) {
            total = (int8_t)(total + FLANK_BONUS);
        } else {
            need = (int8_t)(need + FOE_COVER);
        }
        pierce = campaign_pierce(s);
#ifdef CAM_POCKETS
        if (CAN(c, seat, CAN_TAP)) {
            pierce = (uint8_t)(pierce + TAP_PIERCE);
        }
#endif
        if (spec == SPEC_BREACHER) {
            pierce = (uint8_t)(pierce + BREACH_PIERCE + (ap ? AP_PIERCE : 0));
        } else if (spec == SPEC_TECHIE && f->is_tech) {
            dmg = (uint8_t)(dmg + TECH_DMG);
        }
        if (f->is_tech && c->items[ITEM_SPLICER] && !f->spliced) {
            pierce = (uint8_t)(pierce + 2);      /* about to come off */
        }
        armor = f->armor > pierce ? (uint8_t)(f->armor - pierce) : 0;
        dmg = dmg > armor + 2 ? (uint8_t)(dmg - armor) : 2;
    }
    *mods = total;
    *dc = need;
    *harm = dmg;
    return cover;
}

/* The turret, still theirs, and in this seat's sight. Not a function: each of
 * those costs the C64 memory it does not have. */
#define TURRET_IN_SIGHT(m, seat) \
    ((m)->turret_hp && !(m)->turret_ours && \
     field_sees((m)->ground, (m)->at[seat], MIS_TURRET_CELL))

/* One shot at a foe, or for MIS_NONE at the turret, if they can see that. */
static void merc_shoot(Mission *m, Campaign *c, uint8_t seat, uint8_t target)
{
    Foe *f;
    uint8_t roll, dmg, spec, crit, i, cover;
    int8_t mods, dc;

    /* Nothing in sight: they spend the turn getting somewhere better. */
    if (target == MIS_NONE && !TURRET_IN_SIGHT(m, seat)) {
        return;
    }
#ifdef MIS_POD
    if (target == MIS_TGT_POD && m->sysop) {
        roll = d20(m);
        crit = roll >= (has_cyber(m, seat, CYB_CHIP) ? CHIP_CRIT : 20);
        size_up(m, c, seat, target, crit ? CRIT_BONUS : 0, &mods, &dc, &dmg);
        if (roll == 1 || (!crit && roll + mods < dc)) {
            say(m, EV_POD, seat, 1, 0);
        } else {
            if (mission_charge(m, c, seat)) {    /* that was it */
                for (i = 0; !(campaign_gear_can(c->squad[seat].pocket[i]) &
                              CAN_CHARGE); ++i) {
                }
                c->squad[seat].pocket[i] = 0;
                m->charged = 1;
                say(m, EV_CHARGE, seat, 0, 0);
            }
            pod_hit(m, c, seat, dmg);
        }
        return;
    }
#endif
    if (target != MIS_NONE && target >= MIS_TGT_RIG) {
        size_up(m, c, seat, target, 0, &mods, &dc, &dmg);
        shoot_rig(m, seat, (uint8_t)(target - MIS_TGT_RIG), mods);
        return;
    }
    roll = d20(m);
    crit = roll >= (has_cyber(m, seat, CYB_CHIP) ? CHIP_CRIT : 20);
    cover = size_up(m, c, seat, target, crit ? CRIT_BONUS : 0, &mods, &dc,
                    &dmg);
    if (roll == 1 || (!crit && roll + mods < dc)) {
        say(m, EV_MISS, seat, target, 0);
        /* the cover is what saved them */
        if (cover != FIELD_NONE && roll + mods >= dc - FOE_COVER) {
            chip(m, cover);
        }
        return;
    }

    if (crit && roll < 20) {
        say(m, EV_CYBER, seat, CYB_CHIP, 0);
    }
    if (target == MIS_NONE) {
        say(m, EV_SHOT_TURRET, seat, 0, dmg);
        hurt_turret(m, dmg);
        return;
    }
    f = &m->foe[target];
    if (f->is_tech && c->items[ITEM_SPLICER] && !f->spliced) {
        f->spliced = 1;
        f->armor = f->armor > 2 ? (uint8_t)(f->armor - 2) : 0;
    }
#ifdef MIS_POD
    if (!CAN(c, seat, CAN_TAP)) {
        dmg = block(m, seat, target, dmg);
    }
    if (!dmg) {
        return;
    }
#endif
    say(m, EV_SHOT, seat, target, dmg);
    hurt_foe(m, target, dmg);

    /* Shock rounds drop a machine for a turn; a boss shrugs them off. */
    spec = campaign_specialty(c->squad[seat].name);
    if (spec == SPEC_TECHIE && (m->kit & (1u << SPEC_TECHIE)) && f->is_tech &&
        f->hp && !f->frozen &&
        CORP_ENEMY_TABLE[f->archetype].tier != PG_BOSS_TIER) {
        f->frozen = 1;
    }
    if (spec == SPEC_HEAVY && !f->is_tech) {
        for (i = 0; i < MIS_FOES; ++i) {
            if (i != target && m->foe[i].hp && !m->foe[i].is_tech) {
                dmg = CAN(c, seat, CAN_TAP) ? SPILL_DMG
                                            : block(m, seat, i, SPILL_DMG);
                if (dmg) {
                    say(m, EV_SHOT, seat, i, dmg);
                    hurt_foe(m, i, dmg);
                }
                break;
            }
        }
    }
}

/* A turn's shooting, if the gun lets them. */
static void merc_fire(Mission *m, Campaign *c, uint8_t seat, uint8_t target)
{
    if (PG_GEAR_COND(c->squad[seat].weapon) == BJ_COND_JUNK && !below(m, 8)) {
        say(m, EV_JAM, seat, 0, 0);
        return;
    }
    merc_shoot(m, c, seat, target);
    if (has_cyber(m, seat, CYB_WIRE) && !below(m, WIRE_ODDS)) {
#ifdef MIS_POD
        if (target != MIS_TGT_POD || !m->sysop)      /* still in there */
#endif
        target = aim_at(m, seat);
        if (target != MIS_NONE || TURRET_IN_SIGHT(m, seat)) {
            say(m, EV_CYBER, seat, CYB_WIRE, 0);
            merc_shoot(m, c, seat, target);
        }
    }
    settle(m, c);
}

/* What they shoot at left to themselves. */
static uint8_t merc_target(const Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t rig = best_rig(m, c, m->at[seat], 0);

#ifdef MIS_POD
    /* A charge goes at the first chance. */
    if (m->sysop && mission_charge(m, c, seat)) {
        return MIS_TGT_POD;
    }
    /* None of the guards in sight, but the pod is. */
    if (rig == MIS_NONE && aim_at(m, seat) == MIS_NONE &&
        !TURRET_IN_SIGHT(m, seat) && mission_in_sight(m, c, seat, MIS_TGT_POD)) {
        return MIS_TGT_POD;
    }
#endif
    return rig == MIS_NONE ? aim_at(m, seat) : (uint8_t)(MIS_TGT_RIG + rig);
}

static void merc_turn(Mission *m, Campaign *c, uint8_t seat)
{
    if (lie_low(m, c, seat)) {
        return;
    }
    move_to(m, seat, merc_spot(m, c, seat));
    if (first_foe(m) == MIS_NONE && (!m->turret_hp || m->turret_ours)) {
#ifdef MIS_POD
        pod_work(m, c, seat);
#endif
        return;
    }
    if (throw_emp(m, c, seat) || throw_frag(m, c, seat)) {
        return;
    }
    if (campaign_specialty(c->squad[seat].name) == SPEC_HEAVY && m->frags &&
        guards_up(m) >= 2) {
        --m->frags;
        frag_burst(m, c, seat);
        return;
    }
    merc_fire(m, c, seat, merc_target(m, c, seat));
}

/* A random standing merc, or the captive, among those within reach: in
 * sight from a cell, or beside it for hand to hand. A turret sees the whole
 * room. MIS_NONE if nobody. */
#define REACH_ALL    0
#define REACH_SIGHT  1
#define REACH_HAND   2

static uint8_t within(const Mission *m, uint8_t from, uint8_t who,
                      uint8_t reach)
{
    if (reach == REACH_HAND) {
        return field_dist(from, m->at[who]) < 2;
    }
    return reach == REACH_ALL || field_sees(m->ground, from, m->at[who]);
}

static uint8_t pick_victim(Mission *m, const Campaign *c, uint8_t from,
                           uint8_t reach)
{
    uint8_t pool[CAM_SQUAD_MAX + 1];
    uint8_t i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i) && within(m, from, i, reach)) {
            pool[n++] = i;
        }
    }
    if (m->vip_hp && within(m, from, MIS_VIP, reach)) {
        pool[n++] = MIS_VIP;
    }
    return n ? pool[below(m, n)] : MIS_NONE;
}

/* What a defender must roll to hit this seat. */
static int8_t seat_defense(const Campaign *c, uint8_t seat)
{
    int8_t dc = 11;

    if (seat != MIS_VIP) {
        dc = (int8_t)(10 + c->squad[seat].level +
                      campaign_roll_mod(c->squad[seat].armor));
    }
    return c->trace >= HOT_TRACE ? (int8_t)(dc - 2) : dc;
}

static uint8_t seat_armor(const Mission *m, const Campaign *c, uint8_t seat)
{
    if (seat == MIS_VIP) {
        return 0;
    }
    return (uint8_t)(campaign_armor(&c->squad[seat]) +
                     (has_cyber(m, seat, CYB_PLATE) ? PLATE_ARMOR : 0));
}

/* Whoever came at them hand to hand, hit or miss, gets cut for it. */
static void cut_back(Mission *m, const Campaign *c, uint8_t seat, uint8_t i)
{
    if (seat != MIS_VIP && seat_up(c, seat) &&
        has_cyber(m, seat, CYB_BLADES)
#ifdef MIS_POD
        && block(m, seat, i, MIS_BLADE_DMG) == MIS_BLADE_DMG
#endif
        ) {
        say(m, EV_CYBER, seat, CYB_BLADES, i);
        hurt_foe(m, i, MIS_BLADE_DMG);
    }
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

uint8_t mission_melee(uint8_t arch)
{
    return arch == ARCH_GHOST || arch == ARCH_HOUND || arch == ARCH_BRUTE ||
           arch == ARCH_JUGGER ||
           (arch >= PG_BLADES && arch < PG_BLADES + CORP_COUNT);
}

#ifdef MIS_POD
/* A drone goes straight for whoever is nearest, over whatever is there. */
static void swarm_move(Mission *m, const Campaign *c, uint8_t i)
{
    uint8_t body = (uint8_t)(MIS_BODY_FOE + i), here = m->at[body];
    uint8_t s, d, at = MIS_NONE, least = 99, best = here;
    uint8_t score, lowest = 255;

    for (s = 0; s < CAM_SQUAD_MAX; ++s) {
        d = field_dist(here, m->at[s]);
        if (seat_up(c, s) && d < least) {
            least = d;
            at = m->at[s];
        }
    }
    if (at == MIS_NONE) {
        return;
    }
    crowd(m, c, body);
    for (s = 0; s < FIELD_CELLS; ++s) {
        if (field_dist(here, s) > SWARM_MOVE || taken[s] ||
            m->ground[s] >= CELL_WALL) {
            continue;
        }
        d = field_dist(s, at);
        d = d > SWARM_WANT ? (uint8_t)(d - SWARM_WANT)
                           : (uint8_t)(SWARM_WANT - d);
        score = (uint8_t)(8 * d + field_dist(here, s) +
                          (field_sees(m->ground, s, at) ? 0 : 12));
        if (score < lowest) {
            lowest = score;
            best = s;
        }
    }
    move_to(m, body, best);
}
#endif

static void foe_move(Mission *m, Campaign *c, uint8_t i)
{
    uint8_t enemy[CAM_SQUAD_MAX + 1];
    uint8_t s, n = 0, steps = MOVE_FOE, want = WANT_LINE;
    uint8_t body = (uint8_t)(MIS_BODY_FOE + i);

    for (s = 0; s < CAM_SQUAD_MAX; ++s) {
        if (seat_up(c, s)) {
            enemy[n++] = m->at[s];
        }
    }
    if (!n) {
        return;
    }
    if (mission_melee(m->foe[i].archetype)) {
        steps = MOVE_RUSH;
        want = WANT_MELEE;
    } else if (CORP_ENEMY_TABLE[m->foe[i].archetype].tier == PG_BOSS_TIER) {
        steps = MOVE_BOSS;
        want = WANT_PUSH;
    }
    crowd(m, c, body);
    move_to(m, body, field_choose(m->ground, taken, m->at[body], steps, enemy,
                                  n, want,
                                  (uint8_t)(m->total_turns * 3 + i + 4)));
}

static void foe_turn(Mission *m, Campaign *c, uint8_t i)
{
    Foe *f = &m->foe[i];
    uint8_t seat, roll, dmg, armor, tier, from, cover, close;
    int8_t total, dc;

    if (!f->hp || f->frozen) {
        return;
    }
#ifdef MIS_POD
    if (f->archetype == PG_SWARM) {
        swarm_move(m, c, i);
    } else
#endif
    if (!f->blinded) {                  /* nobody walks about blind */
        foe_move(m, c, i);
    }
    from = m->at[MIS_BODY_FOE + i];
    close = mission_melee(f->archetype);
    if (!close && !f->blinded
#ifdef MIS_POD
        && f->archetype != PG_SWARM
#endif
        ) {
        seat = best_rig(m, c, from, 1);
        if (seat != MIS_NONE) {
            shoot_rig(m, (uint8_t)(MIS_BODY_FOE + i), seat, (int8_t)f->atk);
            return;
        }
    }
    seat = pick_victim(m, c, from, close ? REACH_HAND : REACH_SIGHT);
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
#ifdef CAM_POCKETS
    if (f->is_tech && CAN(c, seat, CAN_JAM)) {
        total = (int8_t)(total - JAM_HIT);
#ifdef MIS_POD
        if (f->archetype == PG_SWARM) {
            total = (int8_t)(total - (JAM_SWARM - JAM_HIT));
        }
#endif
    }
#endif
    if (high_over(m, from, m->at[seat])) {
        total = (int8_t)(total + HIGH_BONUS);
    }
    dc = seat_defense(c, seat);
    if (seat != MIS_VIP && (m->hiding & (1 << seat))) {
        dc = (int8_t)(dc + MIS_HUNKER_BONUS);
    }
    cover = field_cover(m->ground, m->at[seat], from);
#ifdef MIS_POD
    if (f->archetype == PG_SWARM) {      /* from up there */
        cover = FIELD_NONE;
    } else
#endif
#ifdef MIS_POD
    if (mission_lit(m, m->at[seat]) &&   /* and nowhere to hide */
        !CAN(c, seat, CAN_VISOR)) {
        total = (int8_t)(total + LIGHT_HIT);
    }
#endif
    if (cover == FIELD_NONE) {
        total = (int8_t)(total + FOE_FLANK);
    } else {
        dc = (int8_t)(dc + COVER_BONUS);
    }
    if (roll == 1 || (roll != 20 && total < dc)) {
        say(m, EV_FOE_MISS, i, seat, 0);
        if (cover != FIELD_NONE && total >= dc - COVER_BONUS) {
            chip(m, cover);
        }
        if (close) {
            cut_back(m, c, seat, i);
        }
        return;
    }
    armor = seat_armor(m, c, seat);
    tier = seat == MIS_VIP ? 0 : campaign_armor(&c->squad[seat]);
    dmg = f->dmg;
    if (close) {
        dmg = (uint8_t)(dmg + RUSH_DMG);
    }
    if (roll == 20) {                         /* Subdermal mesh softens it */
        dmg = (uint8_t)(dmg + (tier == 4 ? 3 : 4));
    }
    dmg = dmg > armor + 1 ? (uint8_t)(dmg - armor) : 1;
    dmg = shielded(m, c, seat, dmg);
    say(m, EV_FOE_HIT, i, seat, dmg);
    hurt_seat(m, c, seat, dmg);
    if (close) {
        cut_back(m, c, seat, i);
    }
}

static void turret_turn(Mission *m, Campaign *c)
{
    uint8_t seat, armor, dmg, cover;
    int8_t total, dc;

    if (!m->turret_hp || m->turret_stun || m->turret_ours) {
        return;
    }
    seat = pick_victim(m, c, MIS_TURRET_CELL, REACH_ALL);
    if (seat == MIS_NONE) {
        return;
    }
    total = (int8_t)(d20(m) + 2 + diff_atk[c->difficulty]);
    if (campaign_driver_has(c, DRV_PLATES)) {
        total = (int8_t)(total - 1);
    }
#ifdef CAM_POCKETS
    if (CAN(c, seat, CAN_JAM)) {
        total = (int8_t)(total - JAM_HIT);
    }
#endif
    dc = seat_defense(c, seat);
    if (seat != MIS_VIP && (m->hiding & (1 << seat))) {
        dc = (int8_t)(dc + MIS_HUNKER_BONUS);
    }
    cover = field_cover(m->ground, m->at[seat], MIS_TURRET_CELL);
    if (cover != FIELD_NONE) {
        dc = (int8_t)(dc + COVER_BONUS);
    }
    if (total < dc) {
        if (cover != FIELD_NONE && total >= dc - COVER_BONUS) {
            chip(m, cover);
        }
        return;
    }
    armor = seat_armor(m, c, seat);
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

    for (i = 0; i < MIS_GUARDS; ++i) {
        if (!m->foe[i].hp) {
            m->at[MIS_BODY_FOE + i] = arrival(m, c, i);
            place(m, c, i, arch, 0);
            say(m, EV_WAVE, 0, i, m->at[MIS_BODY_FOE + i]);
            return;
        }
    }
}

/* An upload arrives: roll for it. */
static void leave_trace(const Mission *m, Campaign *c, uint8_t amount)
{
    uint8_t trace = campaign_scale_trace(c, amount);

    /* Omni-Bank traces a quarter faster. */
    if (m->def.corp_id == CORP_OMNIBANK) {
        trace = (uint8_t)(trace + trace / 4);
    }
    add_trace(c, trace);
}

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
    leave_trace(m, c, trace);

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

#ifdef MIS_GHOSTS
#ifdef MIS_POD
/* --- what a Sys-Op has in the room ----------------------------------------- */

uint8_t mission_gear(uint8_t sysop)
{
    static const uint8_t has[DS_COUNT] = {
        GEAR_WARD, GEAR_LIGHTS, GEAR_DRONES, GEAR_GAS, GEAR_ALL
    };

    return sysop && sysop <= DS_COUNT ? has[sysop - 1] : GEAR_NONE;
}

static uint8_t shields_up(const Mission *m)
{
    uint8_t i, n = 0;

    for (i = 0; i < MIS_FOES; ++i) {
        n = (uint8_t)(n + (m->foe[i].hp && m->foe[i].shield));
    }
    return n;
}

uint8_t mission_gear_up(const Mission *m)
{
    uint8_t up = GEAR_NONE;

    if (m->gas) {
        up = GEAR_GAS;
    }
    if (mission_swarm(m)) {
        up = up ? GEAR_ALL : GEAR_DRONES;
    }
    if (shields_up(m)) {
        up = up ? GEAR_ALL : GEAR_WARD;
    }
    if (m->lights) {
        up = up ? GEAR_ALL : GEAR_LIGHTS;
    }
    return up;
}

uint8_t mission_in_light(const Mission *m, uint8_t cell)
{
    return m->ground[cell] < CELL_WALL &&
           field_sees(m->ground, cell, MIS_CONSOLE_CELL);
}

uint8_t mission_lit(const Mission *m, uint8_t cell)
{
    return m->lights && mission_in_light(m, cell);
}

uint8_t mission_gas_over(const Mission *m, uint8_t gas, uint8_t at,
                         uint8_t cell)
{
    uint8_t d;

    if (!gas || m->ground[cell] == CELL_WALL) {
        return 0;
    }
    d = field_dist(cell, at);
    if (d > GAS_SPREAD) {
        return 0;
    }
    return gas == MIS_GAS_TURNS && d == GAS_SPREAD ? 2 : 1;
}

uint8_t mission_gassed(const Mission *m, uint8_t cell)
{
    return mission_gas_over(m, m->gas, m->gas_at, cell);
}

uint8_t mission_gas_dmg(const Mission *m)
{
    return (uint8_t)(GAS_DMG + hack_sec(m) / 3);
}

uint8_t mission_swarm(const Mission *m)
{
    uint8_t i, n = 0;

    for (i = MIS_GUARDS; i < MIS_FOES; ++i) {
        n = (uint8_t)(n + (m->foe[i].hp != 0));
    }
    return n;
}

static void drop_shields(Mission *m, uint8_t yours)
{
    uint8_t i;

    m->ward = 0;
    if (shields_up(m)) {
        for (i = 0; i < MIS_FOES; ++i) {
            m->foe[i].shield = 0;
        }
        say(m, EV_CLEAR, yours, GEAR_WARD, 0);
    }
}

/* The gas out, every drone down, no shields and no lights. */
static void gear_off(Mission *m, uint8_t yours)
{
    uint8_t i;

    if (m->gas) {
        m->gas = 0;
        say(m, EV_CLEAR, yours, GEAR_GAS, 0);
    }
    drop_shields(m, yours);
    if (m->lights) {
        m->lights = 0;
        say(m, EV_CLEAR, yours, GEAR_LIGHTS, 0);
    }
    if (mission_swarm(m)) {
        say(m, EV_CRASH, yours, 0, 0);
        for (i = MIS_GUARDS; i < MIS_FOES; ++i) {
            hurt_foe(m, i, 255);
        }
    }
}

/* Whoever is still in the gas, and a turn off all of it. */
static void gear_turn(Mission *m, Campaign *c)
{
    uint8_t i;

    if (m->ward && !--m->ward) {
        drop_shields(m, 0);
    }
    if (m->lights && !--m->lights) {
        say(m, EV_CLEAR, 0, GEAR_LIGHTS, 0);
    }

    if (!m->gas) {
        return;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i) && mission_gassed(m, m->at[i]) == 1 &&
            !CAN(c, i, CAN_MASK)) {
            say(m, EV_CHOKE, 0, i, mission_gas_dmg(m));
            hurt_seat(m, c, i, mission_gas_dmg(m));
        }
    }
    if (!--m->gas) {
        say(m, EV_CLEAR, 0, GEAR_GAS, 0);
    }
}

/* One round every guard who is up. */
static uint8_t shield_all(Mission *m)
{
    uint8_t i, n = 0, all = (uint8_t)(WARD_MIN + hack_sec(m));

    for (i = 0; i < MIS_GUARDS; ++i) {
        if (m->foe[i].hp) {
            m->foe[i].shield = all;
            ++n;
        }
    }
    if (n) {
        m->ward = WARD_TURNS;
        say(m, EV_WARD, 0, 0, all);
    }
    return n;
}

/* If it would catch a couple of them, or the last. */
static uint8_t lights_on(Mission *m, const Campaign *c)
{
    uint8_t i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n = (uint8_t)(n + (seat_up(c, i) && mission_in_light(m, m->at[i])));
    }
    if (!n || (n < 2 && mission_crew_standing(c) > 1)) {
        return 0;
    }
    m->lights = LIGHT_TURNS;
    say(m, EV_LIGHTS, 0, 0, 0);
    return 1;
}

/* Where the most of them will have to move: two at least, or the last. */
static uint8_t gas_open(Mission *m, const Campaign *c)
{
    uint8_t cell, s, d, n, worth, most = 0, best = MIS_NONE;
    uint8_t least = mission_crew_standing(c) > 1 ? 2 : 1;

    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (m->ground[cell] == CELL_WALL) {
            continue;
        }
        n = worth = 0;
        for (s = 0; s < CAM_SQUAD_MAX; ++s) {
            d = field_dist(cell, m->at[s]);
            if (seat_up(c, s) && d <= GAS_SPREAD) {
                ++n;
                worth = (uint8_t)(worth + 2 + (d < GAS_SPREAD));
            }
        }
        if (n >= least && worth > most) {
            most = worth;
            best = cell;
        }
    }
    if (best == MIS_NONE) {
        return 0;
    }
    m->gas = MIS_GAS_TURNS;
    m->gas_at = best;
    say(m, EV_GAS, 0, best, 0);
    return 1;
}

static uint8_t launch(Mission *m, const Campaign *c)
{
    uint8_t i, cell, d, least, at;

    if (!m->op_calls || mission_swarm(m)) {
        return 0;
    }
    --m->op_calls;
    say(m, EV_LAUNCH, 0, 0, MIS_SWARM);
    for (i = MIS_GUARDS; i < MIS_FOES; ++i) {
        crowd(m, c, MIS_NONE);
        at = MIS_CONSOLE_CELL;
        least = 99;
        for (cell = 0; cell < FIELD_CELLS; ++cell) {
            d = field_dist(cell, MIS_CONSOLE_CELL);
            /* one to each side, clear of the pod and the ghost over it, and
             * not under it, where it says what it soaks */
            if (!taken[cell] && m->ground[cell] < CELL_WALL && d < least &&
                cell % FIELD_COLS != MIS_CONSOLE_CELL % FIELD_COLS &&
                cell / FIELD_COLS <= MIS_CONSOLE_CELL / FIELD_COLS &&
                (i == MIS_GUARDS ||
                 field_dist(cell, m->at[MIS_BODY_FOE + MIS_GUARDS]) > 1)) {
                least = d;
                at = cell;
            }
        }
        m->at[MIS_BODY_FOE + i] = at;
        place(m, c, i, PG_SWARM, hack_sec(m));
        if (m->foe[i].hp > EMP_DMG) {    /* one EMP is always enough */
            m->foe[i].hp = m->foe[i].max_hp = EMP_DMG;
        }
        say(m, EV_WAVE, 1, i, at);
    }
    return 1;
}

/* Their own piece of equipment, if it is ready and would do any good. */
static uint8_t use_one(Mission *m, const Campaign *c, uint8_t gear)
{
    switch (gear) {
    case GEAR_GAS:
        return gas_open(m, c);
    case GEAR_DRONES:
        return launch(m, c);
    case GEAR_WARD:
        return shield_all(m);
    case GEAR_LIGHTS:
        return lights_on(m, c);
    default:
        return 0;
    }
}

static uint8_t use_gear(Mission *m, const Campaign *c)
{
    uint8_t gear = mission_gear(m->sysop), i, done = 0;

    if (m->gear_wait) {
        return 0;
    }
    if (gear != GEAR_ALL) {
        done = use_one(m, c, gear);
    }
    for (i = 1; gear == GEAR_ALL && !done && i < GEAR_ALL; ++i) {
        done = use_one(m, c, (uint8_t)(1 + m->gear_next));
        m->gear_next = (uint8_t)((m->gear_next + 1) % (GEAR_ALL - 1));
    }
    if (done) {
        m->gear_wait = gear == GEAR_ALL ? ALL_WAIT : GEAR_WAIT;
    }
    return done;
}
#endif

/* --- ghost against ghost --------------------------------------------------- */

/* The Sys-Op is out of the system. The crew may still have the room to clear. */
static void op_gone(Mission *m)
{
    say(m, EV_ROOTED, 0, 0, MIS_ROOT_MU);
    give_ram(m, MIS_ROOT_MU);            /* what they were using */
    m->sysop = 0;
    m->surge = 0;                        /* the feed is cut */
    m->dare = DARE_NONE;
    m->held[GHOST_YOU] = 0;
#ifdef MIS_POD
    gear_off(m, 1);
    if (!m->signal[GHOST_YOU]) {         /* and the doors are open again */
        m->signal[GHOST_YOU] = (uint8_t)
            ((m->signal_max[GHOST_YOU] * MIS_BACK_PCT + 99) / 100);
        say(m, EV_BACK_IN, 0, 0, m->signal[GHOST_YOU]);
    }
#endif
}

/* The Sys-Op has the doors: one more of whoever has the room, bar the boss. */
static void let_in(Mission *m, Campaign *c)
{
    uint8_t i, arch = MIS_NONE, n = m->events;

    for (i = 0; i < MIS_GUARDS; ++i) {
        if (m->foe[i].max_hp &&
            CORP_ENEMY_TABLE[m->foe[i].archetype].tier != PG_BOSS_TIER) {
            arch = m->foe[i].archetype;
        }
    }
    if (arch != MIS_NONE) {
        reinforce(m, c, arch);
        if (m->events > n) {
            m->event[n].a = 1;
        }
    }
}

/* Yours is, and that is a heavy loss: see mission_locked_out(). */
static void you_gone(Mission *m, Campaign *c)
{
    uint8_t i;

    add_trace(c, campaign_scale_trace(c, c->deck.safe_trace
                                             ? BJ_TRACE_SAFE
                                             : BJ_TRACE_WIPEOUT));
    cancel_uploads(m);
    m->dare = DARE_NONE;
    m->op_tired = 0;
    say(m, EV_LOCKED_OUT, 0, 0, 0);
    for (i = 0; i < MIS_ALARM; ++i) {
        let_in(m, c);
    }
}

/* So much off one of them. */
static void sap(Mission *m, Campaign *c, uint8_t who, uint8_t dmg)
{
    m->signal[who] = m->signal[who] > dmg ? (uint8_t)(m->signal[who] - dmg)
                                          : 0;
    if (m->signal[who]) {
        return;
    }
    if (who == GHOST_OP) {
        op_gone(m);
#ifdef MIS_POD
        spoils(m, c);
#endif
    } else {
        you_gone(m, c);
    }
}

#ifdef MIS_POD
/* The crew have got at them, or a blast has. */
static void pod_hit(Mission *m, Campaign *c, uint8_t who, uint8_t dmg)
{
    say(m, EV_POD, who, 0, dmg);
    sap(m, c, GHOST_OP, dmg);
}
#endif

/* Straight away from the other one, as far as the walls. */
static void thrown(Mission *m, uint8_t who)
{
    uint8_t from = m->haunt[!who], at = m->haunt[who];
    int8_t x = (int8_t)(at % FIELD_COLS), y = (int8_t)(at / FIELD_COLS);
    int8_t dx = (int8_t)(x - from % FIELD_COLS);
    int8_t dy = (int8_t)(y - from / FIELD_COLS);
    uint8_t i;

    dx = (int8_t)((dx > 0) - (dx < 0));
    dy = (int8_t)((dy > 0) - (dy < 0));
    if (!dx && !dy) {
        dx = who == GHOST_OP ? 1 : -1;
    }
    for (i = 0; i < MIS_SHOVE_FAR; ++i) {
        if (x + dx >= 0 && x + dx < FIELD_COLS) {
            x = (int8_t)(x + dx);
        }
        if (y + dy >= 0 && y + dy < FIELD_ROWS) {
            y = (int8_t)(y + dy);
        }
    }
    m->haunt[who] = FIELD_CELL(x, y);
    say(m, EV_DRIFT, who, 0, m->haunt[who]);
}

uint8_t mission_strike_dmg(const Mission *m, const Campaign *c,
                           uint8_t action)
{
    uint8_t dmg;

    switch (action) {
    case DO_JOLT:
        dmg = (uint8_t)((MIS_JOLT + campaign_deck_cpu(c)) <<
                        m->open_to[GHOST_OP]);
        return field_dist(m->haunt[GHOST_OP], MIS_CONSOLE_CELL) <= MIS_NEAR
                   ? (uint8_t)((dmg + 1) / 2) : dmg;
    case DO_SHOVE:
        return MIS_SHOVE;
    case DO_DUEL:
        return (uint8_t)((m->signal_max[GHOST_OP] + 1) / 2);
    default:
        return 0;
    }
}

static void strike(Mission *m, Campaign *c, uint8_t action)
{
    uint8_t was = m->haunt[GHOST_YOU];
    uint8_t dmg = mission_strike_dmg(m, c, action);

    m->ram = (uint8_t)(m->ram - mission_cost(m, action));
    m->spent |= DID_NET;
#ifdef MIS_POD
    if (action == DO_MELT) {
        go_near(m, MIS_CONSOLE_CELL, MIS_REACH);
    } else if (action == DO_COUNTER) {   /* from wherever you are */
        gear_off(m, 1);
        return;
    } else
#endif
    go_near(m, m->haunt[GHOST_OP], action == DO_SHOVE ? MIS_NEAR : MIS_REACH);
    if (m->haunt[GHOST_YOU] != was) {
        say(m, EV_DRIFT, GHOST_YOU, 0, m->haunt[GHOST_YOU]);
    }
#ifdef MIS_POD
    if (action == DO_MELT) {
        ++m->melted;
        say(m, EV_MELT, 0, 0, mission_pod_soak(m));
        return;
    }
#endif
    say(m, EV_GHOST, GHOST_YOU, action, dmg);
    m->open_to[GHOST_OP] = action == DO_SNARE;
    if (action == DO_SNARE) {
        m->held[GHOST_OP] = 1;
    } else if (action == DO_SHOVE) {
        thrown(m, GHOST_OP);
    }
    sap(m, c, GHOST_OP, dmg);
}

uint8_t mission_strike(Mission *m, Campaign *c, uint8_t action)
{
    if (action < DO_JOLT || action == DO_DUEL || action >= DO_COUNT ||
        !mission_can(m, c, action)) {
        return 0;
    }
    m->events = 0;
    strike(m, c, action);
    return 1;
}

uint8_t mission_dare(Mission *m, const Campaign *c)
{
    if (!mission_can(m, c, DO_DUEL)) {
        return 0;
    }
    go_near(m, m->haunt[GHOST_OP], MIS_NEAR);
    m->spent |= DID_NET;
    m->dare = DARE_ON;
    return 1;
}

uint8_t mission_refusal(const Mission *m)
{
    uint8_t loss = (uint8_t)((m->signal_max[GHOST_YOU] * MIS_REFUSE_PCT + 99) /
                             100);

    /* it stings, but it never finishes you */
    return loss < m->signal[GHOST_YOU] ? loss
                                       : (uint8_t)(m->signal[GHOST_YOU] - 1);
}

void mission_answer(Mission *m, uint8_t yes)
{
    uint8_t loss;

    if (!mission_dared(m)) {
        return;
    }
    m->events = 0;
    if (yes) {
        m->dare = DARE_ON;
        return;
    }
    loss = mission_refusal(m);
    m->signal[GHOST_YOU] = (uint8_t)(m->signal[GHOST_YOU] - loss);
    m->dare = DARE_NONE;
    m->op_wait = MIS_DARE_WAIT;
    say(m, EV_REFUSE, 0, 0, loss);
}

static uint8_t op_left;                  /* of their drift, this turn */

static void op_drift(Mission *m, uint8_t to, uint8_t reach)
{
    uint8_t cell = float_to(m->haunt[GHOST_OP], to, reach, op_left);

    if (cell != m->haunt[GHOST_OP]) {
        op_left = (uint8_t)(op_left - field_dist(m->haunt[GHOST_OP], cell));
        m->haunt[GHOST_OP] = cell;
        say(m, EV_DRIFT, GHOST_OP, 0, cell);
    }
}

/* What the Sys-Op can still get to. */
static uint8_t op_near(const Mission *m, uint8_t cell, uint8_t reach)
{
    return field_dist(m->haunt[GHOST_OP], cell) <= op_left + reach;
}

/* Something for the guards: one of your hacks undone, the turret back, or a
 * drum set off beside the crew. 1 if there was anything to do. */
static uint8_t op_trick(Mission *m, Campaign *c)
{
    uint8_t i, worth, most = 0, cell = MIS_NONE;
    Upload *up;

    for (i = 0; i < MIS_FOES; ++i) {
        Foe *f = &m->foe[i];

        if (f->hp && (f->frozen > 1 || f->blinded > 1) &&
            op_near(m, m->at[MIS_BODY_FOE + i], OP_TRICK)) {
            op_drift(m, m->at[MIS_BODY_FOE + i], OP_TRICK);
            f->frozen = f->blinded = 0;
            say(m, EV_UNDO, i, 0, 0);
            return 1;
        }
    }
    /* A turret that a payload turned stays turned. */
    if (m->turret_hp && op_near(m, MIS_TURRET_CELL, OP_TRICK) &&
        (m->turret_stun > 1 || (m->turret_ours > 1 && m->turret_ours <= 8))) {
        op_drift(m, MIS_TURRET_CELL, OP_TRICK);
        m->turret_stun = m->turret_ours = 0;
        say(m, EV_UNDO, MIS_TGT_TURRET, 0, 0);
        return 1;
    }
    for (i = 0; i < MIS_UPLOADS; ++i) {
        up = &m->up[i];
        if (up->action && op_near(m, target_cell(m, up->target), OP_TRICK)) {
            op_drift(m, target_cell(m, up->target), OP_TRICK);
            say(m, EV_UNDO, up->target, 0, up->action);
            give_ram(m, (uint8_t)(up->cost / 2));
            up->action = 0;
            return 1;
        }
    }
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (m->ground[i] >= CELL_RIG && op_near(m, i, MIS_NEAR)) {
            worth = rig_worth(m, c, i, 1);
            if (worth > most) {
                most = worth;
                cell = i;
            }
        }
    }
    if (cell == MIS_NONE) {
        return 0;
    }
    op_drift(m, cell, MIS_NEAR);
    say(m, EV_TAMPER, 0, cell, 0);
    m->ground[cell] = CELL_RIGGED(RIG_KIND(m->ground[cell]), 0);
    primed = 1;
    settle(m, c);
    return 1;
}

/* With nothing of yours to undo they turn on the crew: one of them can't see to
 * aim next turn. Never the same one twice running, or the last of them would
 * not get a shot in again. */
static void op_dazzle(Mission *m, const Campaign *c)
{
    uint8_t i, seat = below(m, CAM_SQUAD_MAX), last = m->op_tired;

    m->op_tired = 0;                     /* seat + 1, from here on */
    for (i = 0; i < CAM_SQUAD_MAX; ++i, seat = (seat + 1) % CAM_SQUAD_MAX) {
        if (seat_up(c, seat) && seat + 1 != last) {
            m->op_tired = (uint8_t)(seat + 1);
            op_drift(m, m->at[seat], MIS_NEAR);
            m->fogged |= (uint8_t)(1u << seat);
            say(m, EV_DAZZLE, seat, 0, 0);
            return;
        }
    }
}

static void op_strike(Mission *m, Campaign *c)
{
    uint8_t roll = below(m, 6), dmg, act;

    if (!roll && !m->held[GHOST_YOU]) {
        act = DO_SNARE;
        dmg = 0;
    } else if (roll == 1 && op_near(m, m->haunt[GHOST_YOU], MIS_NEAR)) {
        act = DO_SHOVE;
        dmg = MIS_SHOVE;
    } else {
        act = DO_JOLT;
        dmg = (uint8_t)((OP_JOLT + hack_sec(m) / 3) <<
                        m->open_to[GHOST_YOU]);
    }
    op_drift(m, m->haunt[GHOST_YOU], act == DO_SHOVE ? MIS_NEAR : MIS_REACH);
    say(m, EV_GHOST, GHOST_OP, act, dmg);
    m->open_to[GHOST_YOU] = act == DO_SNARE;
    if (act == DO_SNARE) {
        m->held[GHOST_YOU] = 1;
    } else if (act == DO_SHOVE) {
        thrown(m, GHOST_YOU);
    }
    sap(m, c, GHOST_YOU, dmg);
}

/* The Sys-Op's turn. */
static void op_turn(Mission *m, Campaign *c)
{
    uint8_t alone = !foe_count(m) && !m->turret_hp;

    m->drift = MIS_DRIFT;                /* and yours is fresh again */
    m->spent = 0;
    if (m->held[GHOST_YOU]) {
        --m->held[GHOST_YOU];
    }
    if (!m->sysop) {
        return;
    }
    if (m->op_wait) {
        --m->op_wait;
    }
#ifdef MIS_POD
    if (m->gear_wait) {
        --m->gear_wait;
    }
#endif
    if (m->held[GHOST_OP]) {
        --m->held[GHOST_OP];
        return;
    }
    m->open_to[GHOST_OP] = 0;            /* free of it again */
    op_left = MIS_DRIFT;
    if (mission_locked_out(m)) {         /* the place is theirs, every turn */
#ifdef MIS_POD
        if (!alone && use_gear(m, c)) {
            return;
        }
#endif
        if (!alone && !op_trick(m, c)) {
            op_dazzle(m, c);
        }
        return;
    }
#ifdef MIS_POD
    /* One thing a turn for them too. Guards come first, when there are none
     * left; then it is mostly you, and the crew more often if they are ahead. */
    {
        uint8_t ahead = (uint16_t)m->signal[GHOST_OP] * m->signal_max[GHOST_YOU]
                      > (uint16_t)m->signal[GHOST_YOU] * m->signal_max[GHOST_OP];

        if (m->op_tired) {
            m->op_tired = 0;
        } else if (use_gear(m, c)) {
            m->op_tired = 1;
            return;
        } else if (mission_gear(m->sysop) != GEAR_DRONES && m->op_calls &&
                   !foe_count(m)) {
            --m->op_calls;
            let_in(m, c);
            m->op_tired = 1;
            return;
        } else if (!alone && !below(m, ahead ? OP_GLOATS : OP_HELPS)) {
            if (op_trick(m, c)) {
                m->op_tired = 1;
            } else {
                op_dazzle(m, c);
            }
            return;
        }
    }
#else
    /* In the world: not two turns running, as if they had to save up too. */
    if (m->op_tired) {
        m->op_tired = 0;
    } else if (!alone && op_trick(m, c)) {
        m->op_tired = 1;
    } else if (m->op_calls && !foe_count(m)) {
        --m->op_calls;
        let_in(m, c);
        m->op_tired = 1;
    } else if (!alone) {
        op_dazzle(m, c);
    }
#endif

    /* And in the net. */
    if (!m->op_wait && op_near(m, m->haunt[GHOST_YOU], MIS_NEAR) &&
        !below(m, OP_DARES)) {
        op_drift(m, m->haunt[GHOST_YOU], MIS_NEAR);
        m->dare = DARE_ASKED;
        say(m, EV_DARE, 0, 0, 0);
        return;
    }
    if (op_near(m, m->haunt[GHOST_YOU], MIS_REACH) && below(m, 3)) {
        op_strike(m, c);
    } else if (m->signal[GHOST_OP] * 2 < m->signal_max[GHOST_OP]) {
        op_drift(m, MIS_CONSOLE_CELL, 0);        /* where jolts do less */
    } else {
        op_drift(m, m->haunt[GHOST_YOU], MIS_REACH);
    }
}
#endif

static void netrunner_turn(Mission *m, Campaign *c, uint8_t action)
{
    uint8_t i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (m->up[i].action && !--m->up[i].left) {
            land(m, c, &m->up[i]);
        }
    }

    switch (action) {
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
#ifdef MIS_GHOSTS
    case DO_JOLT:
    case DO_SNARE:
    case DO_SHOVE:
#ifdef MIS_POD
    case DO_MELT:
    case DO_COUNTER:
#endif
        strike(m, c, action);
        break;
#endif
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
        uint8_t dmg = block(m, MIS_NONE, target, m->turret_dmg);

        say(m, EV_TURNCOAT, 0, target, dmg);
        hurt_foe(m, target, dmg);
    }
    if (!--m->turret_ours || first_foe(m) == MIS_NONE) {
        m->turret_ours = 0;
        m->turret_hp = 0;
        say(m, EV_TURRET_DOWN, 0, 0, 0);
    }
}

/* Send somebody to look behind the thing at cell: the nearest free spot
 * beside it. The room is quiet, so nobody need be walked round. */
static void go_look(Mission *m, const Campaign *c, uint8_t body, uint8_t cell)
{
    uint8_t i, d, best = m->at[body], closest = 255;

    crowd(m, c, body);
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (!taken[i] && m->ground[i] < CELL_WALL && field_dist(i, cell) <= 1) {
            d = field_dist(m->at[body], i);
            if (d < closest) {
                closest = d;
                best = i;
            }
        }
    }
    move_to(m, body, best);
}

/* The room is won: the crew turn it over. Everyone looks somewhere, but it is
 * the best searcher who finds anything there is. */
static void search_room(Mission *m, const Campaign *c)
{
    uint8_t i, seat = MIS_NONE, hand = MIS_NONE, best = 0, skill, looked = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (!seat_up(c, i)) {
            continue;
        }
        skill = campaign_search(c->squad[i].name, c->squad[i].level);
        if (seat == MIS_NONE || skill > best) {
            seat = i;
            best = skill;
        }
    }
    if (seat == MIS_NONE) {
        return;
    }
    say(m, EV_SEARCH, seat, 0, 0);
    /* Whoever will find it goes first, to be sure of a place beside it. */
    go_look(m, c, seat, m->stash != STASH_NONE
            ? m->stash_cell : nth_hiding_place(m, m->room));
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i) && i != seat) {
            looked = (uint8_t)(looked + 3);
            go_look(m, c, i, nth_hiding_place(m, (uint8_t)(looked + m->room)));
        }
    }

    if (m->stash == STASH_NONE || loot_d20(m) + best < MIS_SEARCH_DC) {
        say(m, EV_NOTHING, seat, 0, 0);
        return;
    }
    m->stash_state = STASH_FOUND;
    say(m, EV_FOUND, seat, m->stash_cell, m->stash);
    if (m->stash == STASH_SAFE) {
        return;                          /* the netrunner's to try */
    }
    best = 0;
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (!seat_up(c, i)) {
            continue;
        }
        skill = campaign_locks(c->squad[i].name, c->squad[i].level);
        if (hand == MIS_NONE || skill > best) {
            hand = i;
            best = skill;
        }
    }
    if (loot_d20(m) + best >= MIS_LOCKS_DC) {
        take_stash(m, hand);
    } else {
        m->stash_state = STASH_JAMMED;
        say(m, EV_STUCK, hand, 0, 0);
    }
}

uint8_t mission_crack_cost(const Mission *m)
{
    return (m->mapped >> m->room) & 1u ? MIS_CRACK_MU / 2 : MIS_CRACK_MU;
}

uint8_t mission_safe_waiting(const Mission *m)
{
    return m->stash == STASH_SAFE && m->stash_state == STASH_FOUND &&
           (m->phase == MIS_CLEARED || m->phase == MIS_WON);
}

uint8_t mission_can_crack(const Mission *m)
{
    return mission_safe_waiting(m) && m->ram >= mission_crack_cost(m);
}

void mission_crack(Mission *m, Campaign *c)
{
    uint8_t roll, ok;

    m->events = 0;
    if (!mission_can_crack(m)) {
        return;
    }
    m->ram = (uint8_t)(m->ram - mission_crack_cost(m));
    roll = loot_d20(m);
    ok = roll == 20 ||
         (roll != 1 && roll + hack_mods(m, c) >= hack_dc(m, c));
    leave_trace(m, c, ok ? TRACE_CLEAN : TRACE_DENIED);
    if (ok) {
        take_stash(m, MIS_NONE);
    } else {
        m->stash_state = STASH_JAMMED;
        say(m, EV_STUCK, MIS_NONE, 0, 0);
    }
}

static void end_room(Mission *m, Campaign *c)
{
    cancel_uploads(m);
    say(m, EV_ROOM_CLEAR, 0, 0, 0);
    m->hiding = 0;
    patch_up(m, c);
    search_room(m, c);
    if (m->room + 1 < m->def.room_count) {
        m->phase = MIS_CLEARED;
        return;
    }
    /* The vault CPU: siphon it from the van, or let the mule drag it out. */
    if (m->ram >= VAULT_MU
#ifdef MIS_GHOSTS
        && !mission_locked_out(m)
#endif
        ) {
        m->vault = 1;
    } else if (c->vehicle.mods & VAN_LOOT_MULE) {
        m->vault = 2;
    }
    if (m->vault) {
        say(m, EV_VAULT, 0, 0, m->vault);
    }
    m->phase = MIS_WON;
}

/* A medic on their feet, and beside them, gets one of the downed back up,
 * at half. */
static void medic_turn(Mission *m, Campaign *c)
{
    uint8_t i, medic = 0, down = first_down(c);

    for (i = 0; i < CAM_SQUAD_MAX && down != MIS_NONE; ++i) {
        if (seat_up(c, i) &&
            campaign_specialty(c->squad[i].name) == SPEC_MEDIC) {
            medic |= field_dist(m->at[i], m->at[down]) < 2;
        }
    }
    if (!m->revives || !medic || down == MIS_NONE) {
        return;
    }
    --m->revives;
    c->squad[down].hp = (uint8_t)(campaign_max_hp(c->squad[down].level) / 2);
    say(m, EV_REVIVE, 0, down, c->squad[down].hp);
    stand_up(m, c, down);
}

/* Up to where the mercs come in. 0 if that is not where it leads. */
static uint8_t begin_turn(Mission *m, Campaign *c, uint8_t action)
{
    m->events = 0;
    if (mission_is_quickhack(action) || !mission_can(m, c, action)) {
        return 0;
    }
#ifdef MIS_GHOSTS
    if (action == DO_DUEL) {                 /* not a way to spend a turn */
        return 0;
    }
#endif
    if (action == DO_ABORT) {
        cancel_uploads(m);
        m->aborted = 1;
        m->phase = MIS_LOST;
#ifdef MIS_ORDERS
        m->open = m->moved = m->acted = 0;
#endif
        say(m, EV_ABORT, 0, 0, 0);
        return 0;
    }
    if (m->turn < 255) {
        ++m->turn;
    }
    if (m->total_turns < 255) {
        ++m->total_turns;
    }
    netrunner_turn(m, c, action);
    return 1;
}

/* And from there on. */
static void finish_turn(Mission *m, Campaign *c)
{
    uint8_t i;

    m->fogged = 0;
    if (m->vip_hp) {
        uint8_t enemy[MIS_FOES];
        uint8_t n = foes_at(m, enemy);

        crowd(m, c, MIS_VIP);
        move_to(m, MIS_VIP,
                field_choose(m->ground, taken, m->at[MIS_VIP], MOVE_BOSS,
                             enemy, n, WANT_HIDE, m->total_turns));
    }
    turncoat_turn(m);
    for (i = 0; i < MIS_FOES; ++i) {
        foe_turn(m, c, i);
        settle(m, c);
    }
    turret_turn(m, c);
    settle(m, c);
#ifdef MIS_POD
    gear_turn(m, c);
#endif
    medic_turn(m, c);
#ifdef MIS_GHOSTS
    op_turn(m, c);
    if (m->phase != MIS_COMBAT) {
        return;
    }
#endif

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
    if (m->surge) {
        uint8_t fed = 0;

        for (i = 0; i < MIS_FOES; ++i) {
            Foe *f = &m->foe[i];

            if (f->hp && f->hp < f->max_hp) {
                f->hp = (uint8_t)(f->hp + MIS_SURGE_HEAL > f->max_hp
                                  ? f->max_hp : f->hp + MIS_SURGE_HEAL);
                fed = 1;
            }
        }
        if (fed) {
            say(m, EV_SURGE, 0, 0, MIS_SURGE_HEAL);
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

#ifdef MIS_GHOSTS
    if (m->sysop && !mission_locked_out(m)) {    /* it is not over yet */
        return;
    }
#endif
#ifndef MIS_GHOSTS
    /* Holding the door. With nobody left to hold it from, on with it. */
    if (m->sysop) {
        --m->hold;
        if (!foe_count(m) && !m->turret_hp) {
            m->hold = 0;
        }
        return;
    }
#endif

    if (!foe_count(m) && !m->turret_hp) {
        if (m->rule == RULE_BOSS && !m->boss_phase &&
            m->room + 1 == m->def.room_count) {
            /* The Architect takes over the floor. */
            m->boss_phase = 1;
            m->sysop = 1 + DS_ARCHITECT;
#ifdef MIS_GHOSTS
            raise_op(m, c);
#endif
            say(m, EV_PHASE_TWO, 0, 0, 0);
            reinforce(m, c, ARCH_BIPEDAL);
            reinforce(m, c, ARCH_BIPEDAL);
            return;
        }
        end_room(m, c);
    }
}

void mission_turn(Mission *m, Campaign *c, uint8_t action)
{
    uint8_t i;

    if (!begin_turn(m, c, action)) {
        return;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i)) {
            merc_turn(m, c, i);
        }
    }
    finish_turn(m, c);
}

#ifdef MIS_ORDERS
/* --- giving the orders ---------------------------------------------------- */

uint8_t mission_room_quiet(const Mission *m)
{
    return first_foe(m) == MIS_NONE && (!m->turret_hp || m->turret_ours);
}

static uint8_t ready(const Mission *m, const Campaign *c, uint8_t seat)
{
    return m->phase == MIS_COMBAT && !mission_duel_due(m) &&
           seat < CAM_SQUAD_MAX && seat_up(c, seat) &&
           !(m->acted & (1u << seat));
}

#ifdef MIS_POD
uint8_t mission_pod_open(const Mission *m, const Campaign *c)
{
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i) &&
            (mission_pod_shot(m, c, i) ||
             (!m->charged && CAN(c, i, CAN_CHARGE)) ||
             (mission_throws(m, c, i, ORD_EMP) &&
              mission_pod_throw(m, ORD_EMP)) ||
             (mission_throws(m, c, i, ORD_FRAG) &&
              mission_pod_throw(m, ORD_FRAG)))) {
            return 1;
        }
    }
    return 0;
}
#endif

uint8_t mission_in_sight(const Mission *m, const Campaign *c, uint8_t seat,
                         uint8_t target)
{
#ifdef MIS_POD
    if (target == MIS_TGT_POD && m->sysop) {
        return mission_pod_shot(m, c, seat) &&
               field_sees(m->ground, m->at[seat], MIS_CONSOLE_CELL);
    }
#endif
    if (target == MIS_TGT_TURRET) {
        return TURRET_IN_SIGHT(m, seat);
    }
    if (target >= MIS_TGT_RIG) {
        target = (uint8_t)(target - MIS_TGT_RIG);
        if (target >= FIELD_COLS && target < FIELD_CELLS) {
            /* two that go up together, such as the ends of a car, are one */
            uint8_t above = (uint8_t)(target - FIELD_COLS);

            if (m->ground[above] >= CELL_RIG &&
                RIG_KIND(m->ground[above]) == RIG_FUEL &&
                m->ground[target] >= CELL_RIG &&
                RIG_KIND(m->ground[target]) == RIG_FUEL &&
                field_sees(m->ground, m->at[seat], above)) {
                return 0;
            }
        }
        return target < FIELD_CELLS && m->ground[target] >= CELL_RIG &&
               field_sees(m->ground, m->at[seat], target) &&
               (mission_caught(m, c, ORD_SHOOT, target) >> MIS_BODY_FOE);
    }
    return target < MIS_FOES && m->foe[target].hp &&
           field_sees(m->ground, m->at[seat], m->at[MIS_BODY_FOE + target]);
}

uint8_t mission_shot(const Mission *m, const Campaign *c, uint8_t seat,
                     uint8_t target, uint8_t *dmg)
{
    uint8_t crit = has_cyber(m, seat, CYB_CHIP) ? CHIP_CRIT : 20;
    uint8_t roll, hits = 0;
    int8_t mods, dc;

    if (target == MIS_TGT_TURRET) {
        target = MIS_NONE;
    }
    size_up(m, c, seat, target, 0, &mods, &dc, dmg);
    for (roll = 2; roll <= 20; ++roll) {
        hits = (uint8_t)(hits + (roll >= crit || roll + mods >= dc));
    }
    hits = (uint8_t)(hits * 5);
    return PG_GEAR_COND(c->squad[seat].weapon) == BJ_COND_JUNK
        ? (uint8_t)(hits * 7 / 8) : hits;
}

uint8_t mission_throws(const Mission *m, const Campaign *c, uint8_t seat,
                       uint8_t order)
{
    if (order == ORD_EMP) {
        return c->items[ITEM_EMP];
    }
    return (uint8_t)(c->items[ITEM_FRAG] +
        (campaign_specialty(c->squad[seat].name) == SPEC_HEAVY ? m->frags
                                                               : 0));
}

void mission_reach(const Mission *m, const Campaign *c, uint8_t seat,
                   uint8_t *steps)
{
    crowd(m, c, seat);
    field_reach(m->ground, taken, m->at[seat], MIS_MOVE, steps);
}

uint8_t mission_can_throw(const Mission *m, uint8_t seat, uint8_t cell)
{
    return cell < FIELD_CELLS && m->ground[cell] != CELL_WALL &&
           field_dist(m->at[seat], cell) <= MIS_THROW &&
           field_sees(m->ground, m->at[seat], cell);
}

uint8_t mission_best_shot(const Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t i, pct, dmg, best = MIS_NONE;
    uint16_t score, most = 0;

    /* The most harm it can be expected to do, and best of all the last. A
     * thing that would catch one of ours is there to be picked, if nobody else
     * is in sight. */
    for (i = 0; i < MIS_TARGETS; ++i) {
#ifdef MIS_POD
        if (i == MIS_TGT_POD) {          /* after the guards, as a rule */
            if (mission_in_sight(m, c, seat, i)) {
                pct = mission_shot(m, c, seat, i, &dmg);
                score = (uint16_t)(1 + pct * dmg /
                                   (mission_charge(m, c, seat) ? 1 : 2));
                if (dmg >= m->signal[GHOST_OP]) {
                    score = (uint16_t)(score + pct * 20);
                }
                if (score > most) {
                    most = score;
                    best = i;
                }
            }
            continue;
        }
#endif
        if ((i >= MIS_TGT_RIG && m->ground[i - MIS_TGT_RIG] < CELL_RIG) ||
            !mission_in_sight(m, c, seat, i)) {
            continue;
        }
        pct = mission_shot(m, c, seat, i, &dmg);
        if (i >= MIS_TGT_RIG) {
            dmg = rig_worth(m, c, (uint8_t)(i - MIS_TGT_RIG), 0);
        }
        score = (uint16_t)(1 + pct * dmg);
        if (i < MIS_TGT_RIG &&
            dmg >= (i == MIS_TGT_TURRET ? m->turret_hp : m->foe[i].hp)) {
            score = (uint16_t)(score + pct * 10);
        }
        if (score > most) {
            most = score;
            best = i;
        }
    }
    return best;
}

uint8_t mission_best_move(const Mission *m, const Campaign *c, uint8_t seat)
{
    uint8_t steps[FIELD_CELLS], to = merc_spot(m, c, seat);

    /* a medic's run to somebody down is a step longer than an order */
    mission_reach(m, c, seat, steps);
    return steps[to] == FIELD_NONE ? m->at[seat] : to;
}

uint8_t mission_best_throw(const Mission *m, const Campaign *c, uint8_t seat,
                           uint8_t order)
{
    uint16_t caught;
    uint8_t cell, i, best = MIS_NONE;
    int16_t score, most = 0;

    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (!mission_can_throw(m, seat, cell)) {
            continue;
        }
        caught = mission_caught(m, c, order, cell);
        score = 0;
        for (i = 0; i <= MIS_BODIES; ++i) {
            if (caught & (1u << i)) {
                /* never on their own; right on somebody, for choice */
                score = (int16_t)(score + (i < MIS_BODY_FOE ? -100
                                           : i < MIS_BODIES ? 10 : 4));
                score = (int16_t)(score + (i >= MIS_BODY_FOE &&
                                           i < MIS_BODIES && m->at[i] == cell));
            }
        }
#ifdef MIS_POD
        if ((caught & MIS_POD_BIT) && mission_pod_throw(m, order) >= POD_WORTH) {
            score = (int16_t)(score + 8 + (cell == MIS_CONSOLE_CELL));
        }
#endif
        if (score > most) {
            most = score;
            best = cell;
        }
    }
    return best;
}

uint8_t mission_can_order(const Mission *m, const Campaign *c, uint8_t seat,
                          uint8_t order)
{
    if (!ready(m, c, seat)) {
        return 0;
    }
    switch (order) {
    case ORD_MOVE:
        return !(m->moved & (1u << seat));
    case ORD_SHOOT:
        return mission_best_shot(m, c, seat) != MIS_NONE;
    case ORD_FRAG:
    case ORD_EMP:
        return mission_throws(m, c, seat, order) != 0;
    default:
        return order < ORD_COUNT;
    }
}

/* It lands. */
static void blast(Mission *m, Campaign *c, uint8_t seat, uint8_t order,
                  uint8_t cell)
{
    if (order == ORD_EMP) {
        --c->items[ITEM_EMP];
    } else if (campaign_specialty(c->squad[seat].name) == SPEC_HEAVY &&
               m->frags) {
        --m->frags;                      /* their own first */
    } else {
        --c->items[ITEM_FRAG];
    }
    say(m, EV_THROW, seat, cell, order);
    burst(m, c, order, cell);
}

/* Whether a throw is worth one of these to somebody left to themselves. */
static uint8_t worth_it(const Mission *m, const Campaign *c, uint8_t seat,
                        uint8_t order, uint8_t cell)
{
    uint16_t caught;
    uint8_t i, n = 0;

    if (cell == MIS_NONE || !mission_throws(m, c, seat, order)) {
        return 0;
    }
    caught = mission_caught(m, c, order, cell);
    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &m->foe[i];

        if (caught & (1u << (MIS_BODY_FOE + i))) {
#ifdef MIS_POD
            if (order == ORD_EMP && f->shield && !f->is_tech) {
                ++n;
                continue;
            }
#endif
            n = (uint8_t)(n + (order == ORD_EMP
                ? (f->hp >= EMP_WORTH && !f->frozen ? 2 : 0)
                : f->armor >= FRAG_ARMOR ? 2 : 1));
        }
    }
    return n > 1;
}

#ifdef MIS_POD
/* The guards are down, and somebody is still sitting in there. */
static uint8_t pod_work(Mission *m, Campaign *c, uint8_t seat)
{
    uint8_t emp = mission_pod_throw(m, ORD_EMP);

    if (!m->sysop) {
        return 0;
    }
    if (c->items[ITEM_EMP] && seat == nth_standing(c, 1) && emp >= POD_WORTH &&
        emp > 2 * mission_pod_shot(m, c, seat) &&
        mission_can_throw(m, seat, MIS_CONSOLE_CELL) &&
        !(mission_caught(m, c, ORD_EMP, MIS_CONSOLE_CELL) &
          ((1u << MIS_BODY_FOE) - 1))) {
        blast(m, c, seat, ORD_EMP, MIS_CONSOLE_CELL);
        return 1;
    }
    if (mission_in_sight(m, c, seat, MIS_TGT_POD)) {
        merc_fire(m, c, seat, MIS_TGT_POD);
        return 1;
    }
    return 0;
}
#endif

/* Left to themselves, but with throws that land where they are aimed. */
static void merc_decide(Mission *m, Campaign *c, uint8_t seat)
{
    uint8_t order, cell;

    if (!(m->moved & (1u << seat))) {
        if (lie_low(m, c, seat)) {
            return;
        }
        move_to(m, seat, merc_spot(m, c, seat));
    }
    if (mission_room_quiet(m)) {
#ifdef MIS_POD
        pod_work(m, c, seat);
#endif
        return;
    }
    for (order = ORD_EMP; order >= ORD_FRAG; --order) {
        cell = mission_best_throw(m, c, seat, order);
        if (worth_it(m, c, seat, order, cell)) {
            blast(m, c, seat, order, cell);
            return;
        }
    }
    merc_fire(m, c, seat, merc_target(m, c, seat));
}

void mission_open_turn(Mission *m, Campaign *c, uint8_t action)
{
    if (!m->open && begin_turn(m, c, action)) {
        m->open = 1;
        m->moved = m->acted = 0;
        m->hiding = 0;
    }
}

uint8_t mission_order(Mission *m, Campaign *c, uint8_t seat, uint8_t order,
                      uint8_t where)
{
    uint8_t steps[FIELD_CELLS], bit = (uint8_t)(1u << seat);

    if (!m->open || !mission_can_order(m, c, seat, order)) {
        return 0;
    }
    switch (order) {
    case ORD_MOVE:
        mission_reach(m, c, seat, steps);
        if (where >= FIELD_CELLS || where == m->at[seat] ||
            steps[where] == FIELD_NONE) {
            return 0;
        }
        m->events = 0;
        m->moved |= bit;
        move_to(m, seat, where);
        return 1;
    case ORD_SHOOT:
        if (!mission_in_sight(m, c, seat, where)) {
            return 0;
        }
        m->events = 0;
        merc_fire(m, c, seat, where == MIS_TGT_TURRET ? MIS_NONE : where);
        break;
    case ORD_FRAG:
    case ORD_EMP:
        if (!mission_can_throw(m, seat, where)) {
            return 0;
        }
        m->events = 0;
        blast(m, c, seat, order, where);
        break;
    case ORD_KEEP_DOWN:
        m->events = 0;
        m->hiding |= bit;
        say(m, EV_DOWN, seat, 0, 0);
        break;
    default:
        m->events = 0;
        merc_decide(m, c, seat);
        break;
    }
    m->acted |= bit;
    return 1;
}

void mission_close_turn(Mission *m, Campaign *c)
{
    uint8_t i;

    if (!m->open) {
        return;
    }
    m->events = 0;
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (seat_up(c, i) && !(m->acted & (1u << i))) {
            merc_decide(m, c, i);
        }
    }
    m->open = m->moved = m->acted = 0;
    finish_turn(m, c);
}
#endif

void mission_round(Mission *m, Campaign *c, uint8_t won, uint16_t ticks)
{
#ifdef MIS_GHOSTS
    uint8_t loser = won ? GHOST_OP : GHOST_YOU;
    uint8_t half = (uint8_t)((m->signal_max[loser] + 1) / 2);

    (void)ticks;
    if (!mission_duel_due(m)) {
        return;
    }
    m->events = 0;
    m->dare = DARE_NONE;
    m->op_wait = MIS_DARE_WAIT;
    m->rounds_won = (uint8_t)(m->rounds_won + (won != 0));
    m->rounds_lost = (uint8_t)(m->rounds_lost + !won);
    say(m, EV_ROUND, won != 0, 0, half);
    m->haunt[loser] = won ? FIELD_CELL(FIELD_COLS - 1, 1) : GHOST_CELL;
    say(m, EV_DRIFT, loser, 0, m->haunt[loser]);
    sap(m, c, loser, half);
    if ((!m->sysop || mission_locked_out(m)) && !foe_count(m) &&
        !m->turret_hp) {
#ifdef MIS_ORDERS
        m->open = m->moved = m->acted = 0;
#endif
        end_room(m, c);
    }
#else
    uint8_t turns = 1;

    if (!mission_duel_due(m)) {
        return;
    }
    m->events = 0;
    if (won) {
        ++m->rounds_won;
    } else {
        ++m->rounds_lost;
    }
    if (m->rounds_won >= MIS_ROUNDS) {
        say(m, EV_ROOTED, 0, 0, 0);
        m->sysop = 0;
        m->surge = 0;                    /* the feed is cut */
        if (!foe_count(m) && !m->turret_hp) {
            end_room(m, c);
        }
        return;                          /* or the crew has yet to clear it */
    }
    if (m->rounds_lost >= MIS_ROUNDS) {
        add_trace(c, campaign_scale_trace(c, c->deck.safe_trace
                                                 ? BJ_TRACE_SAFE
                                                 : BJ_TRACE_WIPEOUT));
        cancel_uploads(m);
        m->aborted = 1;
        m->phase = MIS_LOST;
        say(m, EV_LOCKED_OUT, 0, 0, 0);
        return;
    }
    while (ticks >= MIS_HOLD_TICKS && turns < MIS_HOLD_MAX) {
        ticks = (uint16_t)(ticks - MIS_HOLD_TICKS);
        ++turns;
    }
    m->hold = turns;
    say(m, EV_ROUND, won != 0, 0, turns);
#endif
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

                s->hp = up > max || has_cyber(m, i, CYB_BLOOD) ? max : up;
            }
        }
    }
    ++m->room;
    enter_room(m, c);
    m->phase = MIS_COMBAT;
}

/* The spot a contract's room is, short of the last. Picked from the job's
 * seed, so it rolls no dice of its own. */
static const Spot *spot_at(const Mission *m, uint8_t room)
{
    uint8_t mix = (uint8_t)(m->def.seed ^ (m->def.seed >> 8));

    if (!room) {
        return &spots[m->def.corp_id][mix % WAYS_IN];
    }
    return &spots[m->def.corp_id]
        [WAYS_IN + (uint8_t)(mix / WAYS_IN + room) % DEEPER];
}

const char *mission_room_name_at(const Mission *m, uint8_t room)
{
    if (m->story) {
        return story_map(m->story, m->part)->room[room].name;
    }
    if (room + 1 == m->def.room_count) {
        return "VAULT CPU";
    }
    return spot_at(m, room)->name;
}

uint8_t mission_place_at(const Mission *m, uint8_t room)
{
    if (m->story) {
        return story_map(m->story, m->part)->room[room].place;
    }
    if (room + 1 == m->def.room_count) {
        return m->def.objective_type == OBJ_ASSET_HEIST ? PLACE_VAULT
                                                        : PLACE_SERVERS;
    }
    return spot_at(m, room)->place;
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

void mission_story_prize(Campaign *c, uint8_t i, Tally *out)
{
    switch (i) {
    case 0:
        out->prize_rom = ROM_SID_BLACK_ICE;
        break;
    case 1:
        out->prize_gear = PG_GEAR(GEAR_DECK, 2, BJ_COND_MINT);
        out->bonus += take_gear(c, out->prize_gear, &out->prize_sold);
        break;
    case 2:
        out->prize_perk = PERK_STREET_EAR;
        break;
    case 3:
        out->prize_kits = 2;
        c->items[ITEM_TRAUMA_KIT] =
            c->items[ITEM_TRAUMA_KIT] + 2 > HUB_ITEM_MAX
                ? HUB_ITEM_MAX : (uint8_t)(c->items[ITEM_TRAUMA_KIT] + 2);
        break;
    case 4:
        out->prize_rom = ROM_SID_ZERO_COOL;
        break;
    case 5:
        out->prize_perk = PERK_TRAUMA_CARE;
        break;
    case 6:
        out->prize_rom = ROM_SID_GHOST_DUB;
        break;
    case 7:
        out->prize_autorun = 3;
        c->deck.autorun_tier = 3;
        break;
    case 8:
        out->prize_perk = PERK_ZERO_CACHE;
        break;
    default:
        break;
    }
    c->perks |= out->prize_perk;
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

/* What came out of lockers and safes goes to the stash, the shelf or the
 * deck; what will not fit is fenced. */
static void unload_hauls(const Mission *m, Campaign *c, Tally *out)
{
    uint8_t i, sold;

    for (i = 0; i < m->hauls; ++i) {
        Haul *h = &out->haul[i];
        uint32_t cash = 0;

        memcpy(h, &m->haul[i], sizeof *h);
        if (h->kind == HAUL_CASH) {
            cash = campaign_contract_pay(c, h->cash);
        } else if (h->kind == HAUL_GEAR) {
            cash = take_gear(c, h->item, &sold);
            h->sold = sold;
        } else if (h->kind == HAUL_ITEM) {
            if (c->items[h->item] < HUB_ITEM_MAX) {
                ++c->items[h->item];
            } else {
                h->sold = 1;
                cash = 150;
            }
        } else if (!hub_give_rom(c, h->item)) {
            h->sold = 1;
            cash = campaign_contract_pay(c, h->cash);
        }
        out->found += cash;
    }
    out->hauls = m->hauls;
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
    uint8_t i, arc, unlocked, districts;
    uint8_t answers = 0;

    memset(out, 0, sizeof *out);
    out->won = m->phase == MIS_WON;
    out->fixer_id = c->job.fixer;
    out->siphon = m->siphon;
    out->cred = c->cred;
    out->trace = c->trace;
    unlocked = campaign_story_unlocked(c);
    districts = hub_districts(c);
    for (i = 0; i < CAM_BROKERS; ++i) {
        answers |= (uint8_t)(campaign_fixer_answers(c, i) << i);
    }

    /* What went in with them does not come back. */
    for (i = 0; i < SPEC_COUNT; ++i) {
        if ((m->kit & (1u << i)) && c->items[ITEM_AP_ROUNDS + i]) {
            --c->items[ITEM_AP_ROUNDS + i];
        }
    }

    /* The story's prize first: trauma care covers this very job. Only the
     * ordinary work earns a fixer's trust. */
    arc = c->job.story;
    if (out->won && arc) {
        i = story_index(arc, c->story_part);
        out->mission = (uint8_t)(i + 1);
        out->bonus = STORY_MISSIONS[i].reward;
        mission_story_prize(c, i, out);
        if (campaign_story_part_won(c, STORY_ARCS[arc - 1].parts)) {
            out->act_done = arc;
        }
    } else if (out->won) {
        campaign_trust_won(c, c->job.fixer);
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
    if (c->perks & PERK_TRAUMA_CARE) {
        out->medivac /= 2;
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
#ifdef MIS_GHOSTS
        if (mission_locked_out(m)) {         /* the Sys-Op saw to that */
            out->wiped = 1;
            out->pay = out->pay * MIS_WIPED_PCT / 100u;
        }
#endif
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
    /* A crew that walked out, or was pulled out, still has what it found. */
    if (out->won || m->aborted) {
        unload_hauls(m, c, out);
    }

    income = c->nuyen + out->pay + out->vault + out->bonus + out->found;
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
    for (i = 0; i < CAM_BROKERS; ++i) {
        if (!(answers & (1u << i)) && campaign_fixer_answers(c, i)) {
            out->new_fixer = (uint8_t)(i + 1);
        }
    }
    if (hub_districts(c) > districts) {
        out->new_district = hub_districts(c);
    }

    /* The night cools the heat a little, and those laid up are a day closer.
     * Whoever went down goes home after that, with all their days to come. */
    hub_drop_job(c);
    hub_next_day(c);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        out->was[i] = c->squad[i];
        if (c->squad[i].level && !c->squad[i].hp) {
            out->laid |= (uint8_t)(1 << i);
            campaign_lay_up(c, i);
        }
    }

    /* Everyone else is patched up. */
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level) {
            c->squad[i].hp = campaign_max_hp(c->squad[i].level);
        }
    }
}

#ifdef GW_OVERLAYS
#pragma code-name(pop)
#pragma rodata-name(pop)
#endif
