/* Plays a few jobs with the crew under orders, to compare the PC build with
 * the 6502 one. It is apart from trace_mission.c because the two together do
 * not fit a 64K machine. */
#include <stdio.h>

#include "mission.h"

#define JOBS 8

static Campaign c;
static Mission m;
static uint8_t steps[FIELD_CELLS];
static uint16_t given[ORD_COUNT];

static void show(char what)
{
    uint8_t i;

    printf("%c r%u t%u p%u %u.%u:", what, m.room, m.turn, m.phase, m.moved,
           m.acted);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        printf(" %u", c.squad[i].hp);
    }
    for (i = 0; i < MIS_FOES; ++i) {
        printf(" %u", m.foe[i].hp);
    }
    printf(" %u @", m.turret_hp);
    for (i = 0; i < MIS_BODIES; ++i) {
        printf(" %u", m.at[i]);
    }
    for (i = 0; i < m.events; ++i) {
        printf(" %u.%u.%u.%u", m.event[i].type, m.event[i].a, m.event[i].b,
               m.event[i].v);
    }
    printf("\n");
}

/* What the screens ask before an order: a sum of all the answers. */
static uint16_t asked(uint8_t seat)
{
    uint16_t sum = 0;
    uint8_t i, hurt = 0;

    for (i = 0; i < ORD_COUNT; ++i) {
        sum = (uint16_t)(sum * 3u + mission_can_order(&m, &c, seat, i));
    }
    for (i = 0; i <= MIS_TGT_TURRET; ++i) {
        if (mission_in_sight(&m, seat, i)) {
            sum = (uint16_t)(sum * 7u + mission_shot(&m, &c, seat, i, &hurt));
            sum = (uint16_t)(sum * 7u + hurt);
        }
    }
    mission_reach(&m, &c, seat, steps);
    for (i = 0; i < FIELD_CELLS; ++i) {
        sum = (uint16_t)(sum * 3u + steps[i]);
        if (mission_can_throw(&m, seat, i)) {
            sum = (uint16_t)(sum * 5u + mission_caught(&m, &c, ORD_FRAG, i));
            sum = (uint16_t)(sum * 5u + mission_caught(&m, &c, ORD_EMP, i));
        }
    }
    return sum;
}

/* The order, at whichever place will have it, looking from a different one
 * each time. */
static uint8_t tell(uint8_t seat, uint8_t order, uint8_t from)
{
    uint8_t i, n = order == ORD_SHOOT ? MIS_TGT_TURRET + 1 : FIELD_CELLS;
    uint8_t where;

    for (i = 0; i < n; ++i) {
        where = (uint8_t)((from + i) % n);
        if ((order == ORD_FRAG || order == ORD_EMP) &&
            !mission_caught(&m, &c, order, where)) {
            continue;                       /* worth throwing, that is */
        }
        if (mission_order(&m, &c, seat, order, where)) {
            ++given[order];
            printf("%u.%u>%u ", seat, order, where);
            show('o');
            return 1;
        }
    }
    return 0;
}

static void turn(uint8_t n)
{
    static const uint8_t order[4] = { ORD_EMP, ORD_SHOOT, ORD_FRAG, ORD_SHOOT };
    uint8_t s, seat, i, from = (uint8_t)(m.turn * 7u + n);

    mission_open_turn(&m, &c, DO_WATCH);
    show('(');
    for (s = 0; s < CAM_SQUAD_MAX && !mission_room_quiet(&m); ++s) {
        seat = (uint8_t)((s + m.turn) % CAM_SQUAD_MAX);
        printf("ask %u\n", asked(seat));
        if ((s + m.turn) % 3) {
            tell(seat, ORD_MOVE, from);
        }
        if ((from + s) % 6 == 5) {
            continue;                        /* left out: they decide */
        }
        for (i = 0; (from + s) % 6 && i < 4; ++i) {
            if (tell(seat, order[(m.turn + s + i) % 4], from)) {
                break;
            }
        }
        if (mission_can_order(&m, &c, seat, ORD_DECIDE)) {
            tell(seat, from & 1 ? ORD_KEEP_DOWN : ORD_DECIDE, from);
        }
    }
    mission_close_turn(&m, &c);
    show(')');
}

static void job(uint8_t n)
{
    static const char *const name[4] = { "A", "B", "C", "D" };
    static const uint8_t sec[JOBS] = { 2, 5, 8, 10, 3, 4, 6, 9 };
    uint8_t i, level = (uint8_t)((sec[n] + 1) / 2), guard = 0;

    campaign_new(&c, "TRACE", BJ_SKILL_CARRIER_STAB, DIFF_EASY,
                 (uint16_t)(0x4321u + n));
    c.vehicle.chassis = 2;
    for (i = 0; i < 4; ++i) {
        campaign_hire(&c, name[i], level);
        c.squad[i].weapon = PG_GEAR(GEAR_WEAPON, level, BJ_COND_MINT);
        c.squad[i].armor = PG_GEAR(GEAR_ARMOR, level, BJ_COND_MINT);
    }
    for (i = 1; i < ITEM_COUNT; ++i) {
        c.items[i] = 5;
    }
    c.job.active = 1;
    c.job.corp = n < 4 ? n : (uint8_t)(n % 2 * 3);   /* bots, for the EMPs */
    c.job.sec = sec[n];
    c.job.seed = (uint16_t)(91u * n + 3u);
    mission_start(&m, &c);
    mission_scout(&m, &c, 0);
    while ((m.phase == MIS_COMBAT || m.phase == MIS_CLEARED) && ++guard < 60) {
        if (m.phase == MIS_CLEARED) {
            mission_next_room(&m, &c);
        } else if (mission_duel_due(&m)) {
            mission_round(&m, &c, 1, 500);
        } else {
            turn(n);
        }
    }
    printf("job %u: %u turns, phase %u\n", n, guard, m.phase);
}

int main(void)
{
    uint8_t n;

    for (n = 0; n < JOBS; ++n) {
        job(n);
    }
    printf("given:");
    for (n = 0; n < ORD_COUNT; ++n) {
        printf(" %u", given[n]);
    }
    printf("\n");
    return 0;
}
