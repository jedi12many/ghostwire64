/* Is this crew up to that job? See hub.h. */
#include "hub.h"

/* From three million jobs played by the test bot, in half points: a crew has a
 * point for each level, weapon tier and armor tier, and a little for the state
 * of its kit, the two quick-hacks, grenades and the deck. The cyberware that
 * comes with the levels is in the table. This many win half the time on
 * NORMAL, by crew size and SEC. When the fighting is rebalanced, test_mission
 * fails if these are left behind. */
static const int8_t risk_even[CAM_SQUAD_MAX][10] = {
    {  10, 16, 26, 27, 34, 33, 38, 45,  47,  48 },
    {   4, 13, 36, 37, 51, 50, 59, 66,  76,  81 },
    {  -7,  5, 39, 40, 58, 58, 70, 82,  93, 100 },
    { -31, -9, 36, 36, 57, 57, 69, 84, 101, 109 }
};
static const int8_t risk_diff[DIFF_COUNT] = { -6, 0, 4, 8 };  /* a head */

uint8_t hub_risk(const Campaign *c, uint8_t sec, uint8_t story)
{
    int16_t spare = 0;           /* half points over an even chance */
    int8_t n = 0, kit = 0;
    uint8_t i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *m = &c->squad[i];

        if (m->level) {
            spare += 2 * (m->level + PG_GEAR_TIER(m->weapon) +
                          PG_GEAR_TIER(m->armor)) +
                     campaign_roll_mod(m->weapon) +
                     campaign_roll_mod(m->armor);
            ++n;
        }
    }
    if (!n) {
        return RISK_TOO_HARD;
    }
    if (c->deck.roms & (1u << ROM_OPTIC_GLITCH)) {
        kit += 5;
    }
    if (c->deck.roms & (1u << ROM_SERVO_LOCK)) {
        kit += 3;
    }
    kit += c->items[ITEM_EMP] > 2 ? 2 : c->items[ITEM_EMP];
    if (c->items[ITEM_FRAG]) {
        kit += 2;
    }
    if (n == 1) {                /* not much use to one alone */
        kit /= 2;
    }
    spare += kit + campaign_deck_tier(c) * n / 2;
    if (story) {                 /* these are built a little kinder */
        spare += 4 * n;
    }
    sec = (uint8_t)(sec < 1 ? 0 : sec > 10 ? 9 : sec - 1);
    spare -= risk_even[n - 1][sec] + n * risk_diff[c->difficulty];
    if (spare <= -3 * n) {
        return RISK_TOO_HARD;
    }
    return spare < 3 * n ? RISK_RISKY : RISK_NONE;
}
