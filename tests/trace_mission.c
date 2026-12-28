/* Plays a handful of jobs, to compare the PC build with the 6502 one. Every
 * hack is run by AUTORUN.SH, so the minigame's own dice are in it too. */
#include <stdio.h>

#include "mission.h"

static Campaign c;
static Mission m;

static void hack(BitJumperResult *r, uint8_t context)
{
    static BitJumperConfig cfg;

    mission_hack_config(&m, &c, &cfg, context);
    bit_jumper_init(&cfg);
    bit_jumper_autorun();
    *r = bj_result;
}

/* Upload to whatever will take it, then order something now and then. */
static uint8_t pick(void)
{
    static const uint8_t hacks[] = { DO_IFF, DO_SERVO, DO_OPTIC };
    static const uint8_t order[] = {
        DO_BATTERY, DO_SPIKE, DO_JAMMER
    };
    uint8_t i, t;

    for (i = 0; i < sizeof hacks; ++i) {
        for (t = 0; t <= MIS_TGT_TURRET; ++t) {
            if (mission_hack(&m, &c, hacks[i], t)) {
                printf("up %u.%u odds %u\n", hacks[i], t,
                       mission_hack_odds(&m, &c));
                break;
            }
        }
    }
    for (i = 0; i < sizeof order; ++i) {
        if (mission_can(&m, &c, order[i]) && (m.turn & 1) == 0) {
            return order[i];
        }
    }
    return DO_WATCH;
}

static void show(void)
{
    uint8_t i;

    printf("r%u t%u p%u ram%u tr%u :", m.room, m.turn, m.phase, m.ram,
           c.trace);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        printf(" %u", c.squad[i].hp);
    }
    printf(" /");
    for (i = 0; i < MIS_FOES; ++i) {
        printf(" %u", m.foe[i].hp);
    }
    printf(" /%u %u @", m.turret_hp, m.vip_hp);
    for (i = 0; i < MIS_BODIES; ++i) {
        printf(" %u", m.at[i]);
    }
    printf(" :");
    for (i = 0; i < m.events; ++i) {
        printf(" %u.%u.%u.%u", m.event[i].type, m.event[i].a, m.event[i].b,
               m.event[i].v);
    }
    printf(" $%u.%u.%u.%u", m.stash, m.stash_state, m.stash_cell, m.hauls);
    printf("\n");
}

/* Try the safe whenever one is waiting. */
static void crack(void)
{
    if (mission_can_crack(&m)) {
        mission_crack(&m, &c);
        show();
    }
}

static void job(uint8_t n)
{
    static BitJumperResult r;
    static Tally t;
    static const char *name[4] = { "A", "B", "C", "D" };
    static const uint8_t act[6] = { 0, 0, 1, 2, 3, 4 };
    static const uint8_t part[6] = { 0, 0, 1, 2, 2, 0 };
    static const uint8_t sec[6] = { 2, 8, 3, 7, 8, 10 };
    static const uint8_t corp[6] = { 0, 3, 0, 2, 3, 3 };
    uint8_t i, level = (uint8_t)((sec[n] + 1) / 2), guard = 0, rounds = 0;

    campaign_new(&c, "TRACE", BJ_SKILL_CARRIER_STAB,
                 (uint8_t)(n == 1 ? DIFF_HARD : DIFF_EASY),
                 (uint16_t)(0x1234u + n));
    c.vehicle.chassis = 2;
    c.deck.gear = PG_GEAR(GEAR_DECK, level, BJ_COND_WORN);
    c.deck.roms |= (1u << ROM_OPTIC_GLITCH) | (1u << ROM_SERVO_LOCK);
    for (i = 0; i < 4; ++i) {
        campaign_hire(&c, name[i], level);
        c.squad[i].weapon = PG_GEAR(GEAR_WEAPON, level,
                                    n == 1 ? BJ_COND_JUNK : BJ_COND_MINT);
        c.squad[i].armor = PG_GEAR(GEAR_ARMOR, level, BJ_COND_MINT);
    }
    for (i = 1; i < ITEM_COUNT; ++i) {
        c.items[i] = 2;
    }
    c.job.active = 1;
    c.job.corp = corp[n];
    c.job.sec = sec[n];
    c.job.seed = (uint16_t)(77u * n + 5u);
    c.job.story = act[n];
    if (act[n]) {
        c.story_done = (uint8_t)(act[n] - 1);
        c.story_active = 1;
        c.story_part = part[n];
    }

    /* A different pair of perks and flaws each job. */
    campaign_driver_set(&c.driver, "DEX", 1,
                        (uint16_t)((1u << (n % 5)) | (32u << (n % 4))), 0);
    mission_start(&m, &c);
    printf("job %u: ram %u cut %u rule %u rooms %u\n", n, m.ram,
           campaign_driver_cut(&c), m.rule, m.def.room_count);
    hack(&r, BJ_CTX_PRE_SCOUT);
    mission_scout(&m, &c, &r);
    if (n & 1) {                /* so that the safe is compared too */
        m.stash = STASH_SAFE;
        m.stash_cell = FIELD_CELL(8, 1);
    }
    printf("scout %u %u mapped %u alert %u\n", r.raw_d20, r.outcome_tier,
           m.mapped, m.alert);
    while ((m.phase == MIS_COMBAT || m.phase == MIS_CLEARED) && ++guard < 80) {
        if (m.phase == MIS_CLEARED) {
            crack();
            mission_next_room(&m, &c);
        } else if (mission_duel_due(&m)) {
            /* The fight has its own comparison; here it goes every way. */
            ++rounds;
            printf("sysop %u ", m.sysop);
            mission_round(&m, &c, (uint8_t)((rounds + n) % 3 != 0),
                          (uint16_t)(rounds * 487u % 2000u));
        } else {
            mission_turn(&m, &c, pick());
        }
        show();
    }
    crack();
    if (!m.hauls) {             /* and each kind of find is paid out */
        static const uint8_t item[4] = {
            0, PG_GEAR(GEAR_WEAPON, 2, BJ_COND_WORN), ITEM_EMP, ROM_CLOCK_SLIP
        };

        m.hauls = 1;
        m.haul[0].kind = (uint8_t)(n & 3);
        m.haul[0].item = item[n & 3];
        m.haul[0].cash = 500;
    }
    mission_settle(&m, &c, &t);
    printf("hauls %u found %lu\n", t.hauls, (unsigned long)t.found);
    printf("won %u pay %lu %lu %lu cuts %lu %lu %lu nuyen %lu\n", t.won,
           (unsigned long)t.pay, (unsigned long)t.vault,
           (unsigned long)t.bonus, (unsigned long)t.fixer,
           (unsigned long)t.crew, (unsigned long)t.medivac,
           (unsigned long)c.nuyen);
}

int main(void)
{
    uint8_t n;

    for (n = 0; n < 6; ++n) {
        job(n);
    }
    return 0;
}
