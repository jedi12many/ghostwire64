/* The Dead Drop, stood in for. The orders' trace never settles a job, which is
 * all that a mission needs these for, and does not fit a 64K machine with the
 * real ones. The hub has its own comparison. */
#include "hub.h"

uint32_t hub_sell_price(uint8_t gear)
{
    return gear;
}

uint8_t hub_give_rom(Campaign *c, uint8_t rom)
{
    (void)c;
    return rom;
}

uint8_t hub_districts(const Campaign *c)
{
    (void)c;
    return 1;
}

void hub_drop_job(Campaign *c)
{
    c->job.active = 0;
}

uint16_t hub_pay(const Campaign *c, uint8_t sec)
{
    (void)c;
    return sec;
}

uint8_t hub_fixer_cut(uint8_t fixer)
{
    return fixer;
}

void hub_next_day(Campaign *c)
{
    ++c->day;
}
