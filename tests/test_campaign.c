/* Tests for campaign state, the hack bridge and saves. */
#include <stdio.h>
#include <string.h>

#include "campaign.h"
#include "savefile.h"

static int failures;

#define CHECK(cond, ...)                                          \
    do {                                                          \
        if (!(cond)) {                                            \
            if (++failures <= 20) {                               \
                printf("FAIL line %d: ", __LINE__);               \
                printf(__VA_ARGS__);                              \
                printf("\n");                                     \
            }                                                     \
        }                                                         \
    } while (0)

static void test_new_game(void)
{
    Campaign c;

    campaign_new(&c, "NEUROMANCER-THE-LONG", BJ_SKILL_RIG_JOCKEY, DIFF_HARD, 7);
    CHECK(!strcmp(c.netrunner.handle, "NEUROMANCE"), "handle %s",
          c.netrunner.handle);
    CHECK(c.nuyen == 1500 && !c.cred && !c.trace, "purse");
    CHECK(c.netrunner.level == 1 && c.netrunner.ref == 3 &&
          c.netrunner.skill_flags == BJ_SKILL_RIG_JOCKEY, "netrunner");
    CHECK(campaign_deck_tier(&c) == 1 && campaign_roll_mod(c.deck.gear) == -1,
          "starter deck");
    CHECK(campaign_mod_slots(&c) == 1, "sedan");
    CHECK(!strcmp(c.driver.name, "PIP") && c.driver.level == 1 &&
          c.driver.traits == DRV_EXTRACT && (c.driver.hidden & DRV_FLAWS),
          "the rookie at the wheel");
    CHECK(campaign_payroll_pct(&c) == 0, "nobody hired yet");

    campaign_new(&c, "", 0, 99, 7);
    CHECK(!strcmp(c.netrunner.handle, "ZERO") && c.difficulty == DIFF_NORMAL &&
          c.netrunner.skill_flags == BJ_SKILL_CARRIER_STAB, "defaults");
    CHECK(campaign_ram(&c) == 12, "no buffer");
    campaign_new(&c, "K", BJ_SKILL_LATENCY, DIFF_NORMAL, 7);
    CHECK(c.netrunner.skill_flags == BJ_SKILL_LATENCY &&
          campaign_ram(&c) == 12, "latency");
    campaign_new(&c, "K", BJ_SKILL_BUFFER, DIFF_NORMAL, 7);
    CHECK(c.netrunner.skill_flags == BJ_SKILL_BUFFER &&
          campaign_ram(&c) == 12 + CAM_BUFFER_MU, "big buffer");
}

static void test_squad(void)
{
    Campaign c;
    int i;

    campaign_new(&c, "KASUMI", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 1);
    /* Four mercs, whatever the netrunner drives: they make their own way. */
    CHECK(campaign_hire(&c, "VEX", 3) == 0, "hire");
    CHECK(campaign_hire(&c, "MOTH", 1) == 1, "hire");
    CHECK(campaign_hire(&c, "JUNO", 1) == 2, "hire");
    CHECK(campaign_hire(&c, "BRAK", 1) == 3, "fourth, in a sedan");
    CHECK(campaign_hire(&c, "PIKE", 1) == CAM_NO_SEAT, "fifth");
    CHECK(campaign_hire(&c, "X", 0) == CAM_NO_SEAT, "level 0");

    CHECK(c.squad[0].hp == 26 && campaign_attack(3) == 4, "L3 stats");
    CHECK(campaign_damage(&c.squad[0]) == 6 + 1 &&
          campaign_pierce(&c.squad[0]) == 0 &&
          campaign_armor(&c.squad[0]) == 1, "starter kit");
    CHECK(campaign_payroll_pct(&c) == 14 + 8 + 8 + 8, "cut %d",
          campaign_payroll_pct(&c));

    /* A better rifle: from the stash, and back to it when fired. */
    CHECK(campaign_stash_add(&c, PG_GEAR(GEAR_WEAPON, 3, 0)), "stash");
    CHECK(!campaign_stash_add(&c, 0), "stashed nothing");
    CHECK(campaign_equip(&c, 0, 0), "equip");
    CHECK(campaign_damage(&c.squad[0]) == 10 + 1 &&
          campaign_pierce(&c.squad[0]) == 1 &&
          c.stash[0] == CAM_STARTER_WEAPON, "rifle");
    CHECK(campaign_fire(&c, 0), "fire");
    CHECK(c.stash[1] == PG_GEAR(GEAR_WEAPON, 3, 0) && !c.stash[2] &&
          !c.squad[0].level, "kit back");
    CHECK(!campaign_fire(&c, 0), "fired an empty seat");
    CHECK(!campaign_equip(&c, 0, 0), "equipped an empty slot");

    /* A full stash keeps the merc on the books rather than lose kit. */
    CHECK(campaign_equip(&c, 1, 1), "equip");
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        campaign_stash_add(&c, CAM_STARTER_ARMOR);
    }
    CHECK(!campaign_fire(&c, 1) && c.squad[1].level == 1, "kit lost");

    /* Four legends cost 88%, capped at 75. */
    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    for (i = 0; i < 4; ++i) {
        CHECK(campaign_hire(&c, "ACE", 5) == i, "legend %d", i);
    }
    CHECK(campaign_payroll_pct(&c) == CAM_PAYROLL_CAP, "cap");
}

static void test_rig(void)
{
    Campaign c;
    BitJumperConfig cfg;

    campaign_new(&c, "K", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 1);
    CHECK(campaign_ram(&c) == 12 && campaign_scout_mod(&c) == 0, "start rig");
    CHECK(campaign_scale_trace(&c, 25) == 25, "no cover, no penalty");

    CHECK(campaign_install_mod(&c, VAN_SIGINT_DISH), "mod");
    CHECK(!campaign_install_mod(&c, VAN_FARADAY_HULL), "sedan has one slot");
    c.vehicle.chassis = 3;
    c.driver.traits = DRV_PARKING;
    CHECK(!campaign_install_mod(&c, VAN_SIGINT_DISH), "mod twice");
    CHECK(campaign_install_mod(&c, VAN_TRUNK_MAINFRAME) &&
          campaign_install_mod(&c, VAN_FARADAY_HULL), "mods");
    CHECK(campaign_scout_mod(&c) == 2 + 2 + 1, "scout %d",
          campaign_scout_mod(&c));
    CHECK(campaign_ram(&c) == 12 + 4 + 6, "ram %d", campaign_ram(&c));
    CHECK(campaign_scale_trace(&c, 100) == 68, "trace %d",
          campaign_scale_trace(&c, 100));

    c.deck.gear = PG_GEAR(GEAR_DECK, 4, BJ_COND_JUNK);
    CHECK(campaign_deck_cpu(&c) == 3 && campaign_deck_prog(&c) == 2 &&
          campaign_ram(&c) == 32 + 10, "T4 deck");

    campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 5, 5000);
    CHECK(cfg.deck_tier == 4 && cfg.deck_cpu == 3 && cfg.prog_tier == 2 &&
          cfg.deck_condition == BJ_COND_JUNK && cfg.runner_ref == 3 &&
          cfg.node_dc == 16 && cfg.van_scout_mod == 5 &&
          cfg.contract_pay == 5000 && !cfg.has_no_entanglements, "config");
    /* Only daemons the netrunner owns are loaded. */
    CHECK(cfg.daemon_slots[0] && !cfg.daemon_slots[1] && !cfg.daemon_slots[2],
          "daemons");
    c.deck.roms |= (1u << ROM_CLOCK_SLIP) | (1u << ROM_PHASE_DASH);
    c.deck.daemon_slots[1] = c.deck.daemon_slots[2] = 1;
    c.difficulty = DIFF_CYBERPSYCHOSIS;
    campaign_hack_config(&c, &cfg, BJ_CTX_LIVE_HACK, 10, 22000);
    CHECK(cfg.daemon_slots[1] && cfg.daemon_slots[2] && cfg.node_dc == 24 &&
          cfg.van_scout_mod == 0 && cfg.contract_pay == 33000, "live config");
    CHECK(cfg.pace == BJ_PACE_MAX, "the deck runs as hard as the game");
    c.difficulty = DIFF_EASY;
    campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
    CHECK(cfg.pace == BJ_PACE_EASY, "easy pace");
    c.difficulty = DIFF_CYBERPSYCHOSIS;

    c.deck.gear = CAM_STARTER_DECK;
    c.vehicle.mods = 0;
    c.driver.traits = DRV_PARKING | DRV_CASUAL | DRV_PLATES;
    CHECK(campaign_scout_mod(&c) == 4 && campaign_ram(&c) == 12 + 6 &&
          campaign_scale_trace(&c, 100) == 60, "a full set of perks");
    /* Flaws take back what the driver added, and never more. */
    c.driver.traits |= DRV_NODS | DRV_LEADFOOT;
    CHECK(campaign_scout_mod(&c) == 0 &&
          campaign_scale_trace(&c, 100) == 100, "flaws");
    CHECK(campaign_driver_cut(&c) == 4, "L1 cut");
    c.driver.traits |= DRV_SKIMS;
    CHECK(campaign_driver_cut(&c) == 4 + DRV_SKIM_PCT, "skimming");
}

/* A flaw shows at 2 and 4; a perk arrives at 3 and 5. */
static void test_driver(void)
{
    static Campaign c;
    uint16_t got;
    int i, perks;

    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    campaign_driver_set(&c.driver, "DEX", 1, DRV_CASUAL,
                        DRV_SKIMS | DRV_NODS);
    CHECK(!campaign_driver_has(&c, DRV_SKIMS), "hidden flaws do nothing");
    CHECK(campaign_driver_gain(&c, 9) == 0 && c.driver.level == 1, "L1");
    got = campaign_driver_gain(&c, 1);
    CHECK(c.driver.level == 2 && got == DRV_SKIMS &&
          c.driver.hidden == DRV_NODS, "first flaw");
    got = campaign_driver_gain(&c, 15);
    CHECK(c.driver.level == 3 && got && !(got & ~DRV_PERKS), "second perk");
    got = campaign_driver_gain(&c, 25);
    CHECK(c.driver.level == 4 && got == DRV_NODS && !c.driver.hidden,
          "second flaw");
    got = campaign_driver_gain(&c, 40);
    CHECK(c.driver.level == 5 && got && !(got & ~DRV_PERKS), "third perk");
    for (i = 0, perks = 0; i < 5; ++i) {
        perks += (c.driver.traits >> i) & 1;
    }
    CHECK(perks == 3, "%d perks", perks);

    /* Nothing hidden: levels 2 and 4 bring nothing. */
    campaign_driver_set(&c.driver, "DEX", 1, DRV_CASUAL, 0);
    CHECK(campaign_driver_gain(&c, 10) == 0 && c.driver.level == 2, "clean");
}

/* The backdoor: how far the run gets decides what is learned. */
static void test_dash(void)
{
    static Campaign c, b;
    static uint8_t buf[CAM_SAVE_MAX];
    BitJumperConfig cfg;
    uint16_t len;
    int v;

    campaign_new(&c, "K", 1, DIFF_NORMAL, 5);
    CHECK(c.payloads == 1u << PAY_BLACKOUT, "a new deck");

    /* AUTORUN runs to its version's mark, and rolls nothing. */
    for (v = 1; v <= 3; ++v) {
        c.deck.autorun_tier = (uint8_t)v;
        campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
        CHECK(cfg.dash, "a dash");
        bit_jumper_init(&cfg);
        CHECK(bit_jumper_autorun(), "autorun");
        CHECK(bj_result.reach == v * BJ_MARK_PCT && !bj_result.raw_d20 &&
              !bj_result.bonus_nuyen &&
              bj_result.wave_skill_bonus == bit_jumper_mark_bonus((uint8_t)v) &&
              !bj_result.ram_discount_pct == (v < 2), "v%d", v);
    }
    campaign_hack_config(&c, &cfg, BJ_CTX_LIVE_HACK, 3, 2600);
    CHECK(!cfg.dash, "a console still rolls");

    /* A head start is what the roll's bonuses were, at most one mark. */
    c.deck.gear = PG_GEAR(GEAR_DECK, 1, BJ_COND_MINT);
    campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
    bit_jumper_init(&cfg);
    CHECK(bit_jumper_reach() == 5 * cfg.prog_tier &&
          bit_jumper_head_start() == 5 * cfg.prog_tier, "a new deck %d",
          bit_jumper_reach());
    c.deck.gear = PG_GEAR(GEAR_DECK, 5, BJ_COND_MINT);
    c.vehicle.mods = VAN_SIGINT_DISH | VAN_FARADAY_HULL;
    campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
    bit_jumper_init(&cfg);
    CHECK(bit_jumper_reach() == BJ_HEAD_MAX, "capped %d", bit_jumper_reach());
    c.vehicle.mods = 0;
    c.deck.gear = PG_GEAR(GEAR_DECK, 1, BJ_COND_JUNK);
    campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
    bit_jumper_init(&cfg);
    CHECK(bit_jumper_head_start() < 0 && !bit_jumper_reach(), "junk");

    /* What was installed is saved with the job. */
    c.job.active = 1;
    c.job.sec = 1;
    c.job.data = BJ_MARKS;
    c.job.payload = PAY_BLACKOUT;
    len = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.job.payload == PAY_BLACKOUT && b.job.data == BJ_MARKS,
          "payload saved");
    c.job.data = BJ_MARKS + 1;
    len = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "too far");
}

/* Who you let go, or lose to injury, can be called back. */
static void test_phone(void)
{
    static Campaign c, b;
    static uint8_t buf[CAM_SAVE_MAX];
    char name[CAM_NAME_LEN];
    Driver d;
    uint8_t rifle = PG_GEAR(GEAR_WEAPON, 3, 0);
    uint16_t len;
    int i;

    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    campaign_hire(&c, "VEX", 3);
    c.squad[0].xp = 30;
    campaign_stash_add(&c, rifle);
    campaign_equip(&c, 0, 0);

    /* Let go: level and XP go with them, the rifle stays. */
    CHECK(campaign_fire(&c, 0), "fire");
    CHECK(campaign_contacts(&c) == 1 && campaign_knows(&c, "VEX") &&
          !c.contacts[0].away && c.contacts[0].weapon == CAM_STARTER_WEAPON,
          "in the phone");
    CHECK(campaign_call(&c, 1) == CAM_NO_SEAT, "no such number");
    CHECK(campaign_call(&c, 0) == 0 && !campaign_contacts(&c) &&
          c.squad[0].level == 3 && c.squad[0].xp == 30 &&
          c.squad[0].hp == campaign_max_hp(3), "called back");

    /* Laid up: the kit stays behind and they are out for a week. */
    campaign_equip(&c, 1, 0);
    c.squad[0].weapon = rifle;
    campaign_lay_up(&c, 0);
    CHECK(!c.squad[0].level && c.contacts[0].away == CAM_LAID_UP &&
          c.contacts[0].weapon == CAM_STARTER_WEAPON &&
          memchr(c.stash, rifle, CAM_STASH_MAX),
          "laid up");
    CHECK(campaign_call(&c, 0) == CAM_NO_SEAT, "too soon");
    for (i = 1; i < CAM_LAID_UP; ++i) {
        campaign_rest(&c);
        CHECK(campaign_call(&c, 0) == CAM_NO_SEAT, "not yet");
    }
    campaign_rest(&c);
    CHECK(campaign_call(&c, 0) == 0 &&
          c.squad[0].weapon == CAM_STARTER_WEAPON, "back");

    /* With the stash full, it goes with them. */
    c.squad[0].weapon = rifle;
    while (campaign_stash_add(&c, rifle)) {
    }
    campaign_lay_up(&c, 0);
    CHECK(c.contacts[0].weapon == rifle, "kit goes along");
    c.contacts[0].away = 0;
    CHECK(campaign_call(&c, 0) == 0, "back again");
    memset(c.stash, 0, sizeof c.stash);

    /* A full crew has no room for them. */
    campaign_fire(&c, 0);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        campaign_hire(&c, "A", 1);
    }
    CHECK(campaign_call(&c, 0) == CAM_NO_SEAT && campaign_contacts(&c) == 1,
          "full crew");

    /* A full phone loses the greenest number. */
    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    for (i = 0; i < CAM_CONTACTS + 1; ++i) {
        strcpy(name, "M0");
        name[1] = (char)('A' + i);
        campaign_hire(&c, name, i == 4 ? 1 : 2);
        campaign_fire(&c, 0);
    }
    CHECK(campaign_contacts(&c) == CAM_CONTACTS && !campaign_knows(&c, "ME") &&
          campaign_knows(&c, "MA") && campaign_knows(&c, "MM"), "dropped");

    /* Drivers: the old one goes into the phone, and can swap back. */
    campaign_driver_set(&d, "DEX", 2, DRV_CASUAL, DRV_SKIMS);
    campaign_new_wheel(&c, &d);
    CHECK(!strcmp(c.driver.name, "DEX") && campaign_drivers(&c) == 1 &&
          campaign_knows_driver(&c, "PIP"), "new wheel");
    CHECK(campaign_call_driver(&c, 0) && !strcmp(c.driver.name, "PIP") &&
          campaign_knows_driver(&c, "DEX") && c.drivers[0].level == 2 &&
          c.drivers[0].hidden == DRV_SKIMS, "swap");
    CHECK(!campaign_call_driver(&c, 1), "no such driver");

    len = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          campaign_contacts(&b) == CAM_CONTACTS && campaign_drivers(&b) == 1,
          "phone saved");
    c.contacts[0].away = CAM_LAID_UP + 1;
    len = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "impossible wait");
}

/* A real hack through the minigame, resolved and applied. */
static void test_hack_round_trip(void)
{
    Campaign c;
    BitJumperConfig cfg;
    int i, crits = 0, ones = 0;

    campaign_new(&c, "K", 1, DIFF_NORMAL, 99);
    for (i = 0; i < 400 && (!crits || !ones); ++i) {
        uint32_t nuyen = c.nuyen;

        c.trace = 0;
        campaign_hack_config(&c, &cfg, BJ_CTX_LIVE_HACK, 3, 2600);
        bit_jumper_init(&cfg);
        CHECK(bit_jumper_autorun(), "autorun");
        campaign_apply_hack(&c, &bj_result);
        CHECK(c.trace == campaign_scale_trace(&c, bj_result.trace_delta),
              "trace");
        if (bj_result.outcome_tier == BJ_OUT_CRIT_ROOT) {
            ++crits;
            CHECK(c.nuyen == nuyen + 650, "paydata");
        } else {
            CHECK(c.nuyen == nuyen, "money from nowhere");
        }
        if (bj_result.outcome_tier == BJ_OUT_FEEDBACK) {
            ++ones;
            CHECK(bj_result.trace_delta >= 25 + 8, "black ICE %d",
                  bj_result.trace_delta);
        }
    }
    CHECK(crits && ones, "no natural 20 or 1 in %d hacks", i);

    c.trace = 99;
    campaign_apply_hack(&c, &bj_result);
    CHECK(c.trace == 100, "trace is capped");
}

static void test_progress(void)
{
    Campaign c;
    int i;

    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    campaign_hire(&c, "VEX", 1);
    CHECK(!campaign_story_unlocked(&c) && !campaign_story_begin(&c), "early");
    c.squad[0].hp = 10;                     /* wounded: 8 down */
    campaign_contract_won(&c, 5);
    campaign_contract_won(&c, 5);
    CHECK(c.cred == 10 && c.contracts_won == 2 && c.netrunner.xp == 10, "won");
    CHECK(c.netrunner.level == 2 && c.squad[0].level == 2 &&
          c.squad[0].hp == 14, "level up");
    CHECK(campaign_level_for_xp(89) == 4 && campaign_level_for_xp(90) == 5 &&
          campaign_level_for_xp(9999) == 5, "levels");

    /* Vex picks up at once; the others wait for a bigger name. */
    CHECK(campaign_fixer_answers(&c, 0) && !campaign_fixer_answers(&c, 1) &&
          !campaign_fixer_answers(&c, 2), "who answers at level 2");

    /* Vex's story: three jobs' trust, then three missions with ordinary work
     * between them. */
    campaign_trust_won(&c, 0);
    campaign_trust_won(&c, 0);
    CHECK(!campaign_story_unlocked(&c), "two jobs are not enough");
    campaign_trust_won(&c, 0);
    CHECK(campaign_story_unlocked(&c) == 1 && campaign_story_begin(&c), "arc 1");
    CHECK(!campaign_story_unlocked(&c), "two stories at once");
    CHECK(!campaign_story_part_won(&c, 3) && c.story_part == 1, "mission 1");
    campaign_contract_won(&c, 2);
    CHECK(c.story_active && c.story_part == 1, "kept place");
    CHECK(!campaign_story_part_won(&c, 3), "mission 2");
    CHECK(campaign_story_part_won(&c, 3) && c.story_done == 1 &&
          !c.story_active && !c.story_part, "arc done");
    CHECK(!campaign_story_part_won(&c, 3), "no active story");

    /* Mama Zera wants level 3 and four jobs; Mr. Zero level 4 and five. */
    for (i = 0; i < 4; ++i) {
        campaign_trust_won(&c, 1);
    }
    CHECK(!campaign_story_unlocked(&c), "Zera before level 3");
    c.netrunner.level = 3;
    CHECK(campaign_story_unlocked(&c) == 2, "arc 2");
    c.story_done = 2;
    for (i = 0; i < 4; ++i) {
        campaign_trust_won(&c, 2);
    }
    c.netrunner.level = 4;
    CHECK(!campaign_story_unlocked(&c), "four jobs for Zero");
    campaign_trust_won(&c, 2);
    CHECK(campaign_story_unlocked(&c) == 3, "arc 3");
    c.story_done = 3;
    CHECK(!campaign_story_unlocked(&c), "the finale wants level 5");
    c.netrunner.level = 5;
    CHECK(campaign_story_unlocked(&c) == CAM_ARCS, "finale");
    c.story_done = CAM_ARCS;
    CHECK(!campaign_story_unlocked(&c), "campaign over");

    /* The stories run in order, however well known you are. */
    c.story_done = 0;
    CHECK(campaign_story_unlocked(&c) == 1, "Vex first");
    for (i = 0; i < 300; ++i) {
        campaign_trust_won(&c, 0);
    }
    campaign_trust_won(&c, CAM_BROKERS);
    CHECK(c.trust[0] == 255, "trust is capped");

    /* Mr. Zero's cache is more room on the deck. */
    i = campaign_ram(&c);
    c.perks |= PERK_ZERO_CACHE;
    CHECK(campaign_ram(&c) == i + CAM_CACHE_MU, "cache RAM");
}

static void busy_campaign(Campaign *c)
{
    campaign_new(c, "KASUMI", BJ_SKILL_RIG_JOCKEY, DIFF_HARD, 0xBEEF);
    c->nuyen = 123456;
    c->vehicle.chassis = 4;
    campaign_install_mod(c, VAN_LOOT_MULE);
    campaign_hire(c, "VEX", 5);
    campaign_hire(c, "MOTH", 2);
    campaign_stash_add(c, PG_GEAR(GEAR_DECK, 3, 1));
    campaign_contract_won(c, 10);
    campaign_trust_won(c, 0);
    campaign_trust_won(c, 0);
    campaign_trust_won(c, 0);
    campaign_story_begin(c);
    c->items[ITEM_EMP] = 2;
    c->trace = 40;
}

/* The save's checksum, to make an older save by hand. */
static uint16_t crc(const uint8_t *p, uint16_t n)
{
    uint16_t sum = 0xFFFFu;
    int bit;

    while (n--) {
        sum ^= (uint16_t)(*p++ << 8);
        for (bit = 0; bit < 8; ++bit) {
            sum = (uint16_t)(sum & 0x8000u ? (sum << 1) ^ 0x1021 : sum << 1);
        }
    }
    return sum;
}

static void test_old_saves(void)
{
    static Campaign a, b;
    uint8_t buf[CAM_SAVE_MAX];
    uint16_t len, sum, i;

    busy_campaign(&a);
    a.perks = PERK_FREE_CARE;
    a.job.intel = INTEL_DONE | INTEL_MAPPED;
    a.job.edge = 2;
    a.items[ITEM_CLOAK] = 1;
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.perks == PERK_FREE_CARE, "perks kept");
    CHECK(b.job.intel == (INTEL_DONE | INTEL_MAPPED) && b.job.edge == 2,
          "backdoor kept");
    CHECK(b.items[ITEM_CLOAK] == 1, "kit kept");

    /* Version 7 lacks the three fixers' trust. */
    len -= CAM_BROKERS;

    /* Version 6 lacks the dash: what is owned, reached and installed. */
    len -= 3;
    buf[4] = 6;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.payloads == 1u << PAY_BLACKOUT && b.job.data == 2 &&
          !b.job.payload, "version 6 loads with a blackout");

    /* Version 5 lacks the phone, at the end: 17 bytes a merc and 18 a
     * driver. */
    len -= CAM_CONTACTS * (CAM_NAME_LEN + 6) +
           CAM_DRIVERS * (CAM_NAME_LEN + 7);
    buf[4] = 5;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          !campaign_contacts(&b) && !campaign_drivers(&b) &&
          b.items[ITEM_CLOAK] == 1, "version 5 loads with an empty phone");

    /* Version 4 lacks the last 18 bytes, the driver: there was only a
     * wheelman byte, after the van's tier and mods. */
    len -= CAM_NAME_LEN + 7;
    buf[4] = 4;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          !strcmp(b.driver.name, "PIP") && b.items[ITEM_CLOAK] == 1,
          "version 4 loads with the rookie");
    for (i = 9; i + 3 < len; ++i) {
        if (buf[i] == 4 && buf[i + 1] == VAN_LOOT_MULE && !buf[i + 2] &&
            !buf[i + 3]) {
            break;
        }
    }
    CHECK(i + 3 < len, "found the van");
    buf[i + 2] = 2;                      /* a paid-for DRIVE_CASUAL */
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.driver.traits == DRV_CASUAL && !b.driver.hidden,
          "a paid driver keeps their perk");

    /* Version 3 lacks the last five bytes, the specialists' kit; version 2
     * also the backdoor; version 1 also the perks. */
    len -= SPEC_COUNT;
    buf[4] = 3;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.items[ITEM_EMP] == 2 && !b.items[ITEM_CLOAK] &&
          b.job.edge == 2, "version 3 loads");

    len -= 2;
    buf[4] = 2;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK && !b.job.intel &&
          !b.job.edge && b.perks == PERK_FREE_CARE, "version 2 loads");

    --len;
    buf[4] = 1;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK && !b.perks &&
          b.nuyen == 123456 && b.items[ITEM_EMP] == 2, "version 1 loads");
}

/* A save made to look like version 7, the five-act story's last. */
static uint8_t load_as_v7(const Campaign *a, Campaign *b)
{
    uint8_t buf[CAM_SAVE_MAX];
    uint16_t len = (uint16_t)(campaign_save(a, buf, sizeof buf) - CAM_BROKERS);
    uint16_t sum;

    buf[4] = 7;
    buf[5] = (uint8_t)((len - 9) & 0xFF);
    buf[6] = (uint8_t)((len - 9) >> 8);
    sum = crc(buf + 9, (uint16_t)(len - 9));
    buf[7] = (uint8_t)(sum & 0xFF);
    buf[8] = (uint8_t)(sum >> 8);
    return campaign_load(b, buf, len);
}

static void test_old_story(void)
{
    static const uint8_t arcs[6] = { 0, 0, 1, 2, 2, CAM_ARCS };
    static Campaign a, b;
    uint8_t acts;

    for (acts = 0; acts <= 5; ++acts) {
        busy_campaign(&a);
        a.story_done = acts;
        a.story_active = 0;
        CHECK(load_as_v7(&a, &b) == CAM_LOAD_OK, "old act %u", acts);
        CHECK(b.story_done == arcs[acts] && b.story_part == (acts == 1) &&
              b.story_active == (acts == 1), "act %u maps", acts);
    }

    /* A story job on the books is torn up; an ordinary one is kept. */
    busy_campaign(&a);
    a.story_done = 2;
    a.story_active = 1;
    a.story_part = 1;
    a.job.active = 1;
    a.job.story = 3;
    a.job.fixer = 1;
    a.job.corp = 2;
    a.job.sec = 6;
    CHECK(load_as_v7(&a, &b) == CAM_LOAD_OK && !b.job.active && !b.job.story,
          "old story job dropped");
    a.job.story = 0;
    CHECK(load_as_v7(&a, &b) == CAM_LOAD_OK && b.job.active && b.job.sec == 6,
          "ordinary job kept");

    /* Jobs already won count toward trust, up to what a story asks. */
    busy_campaign(&a);
    a.contracts_won = 40;
    CHECK(load_as_v7(&a, &b) == CAM_LOAD_OK && b.trust[0] == 3 &&
          b.trust[1] == 4 && b.trust[2] == 5, "trust credited");
    a.contracts_won = 2;
    CHECK(load_as_v7(&a, &b) == CAM_LOAD_OK && b.trust[0] == 2 &&
          b.trust[2] == 2, "what there is");
    a.story_done = 6;
    CHECK(load_as_v7(&a, &b) == CAM_LOAD_DAMAGED, "act 6");

    /* A version 8 save cannot be past the end of a story. */
    busy_campaign(&a);
    a.story_part = CAM_ARC_PARTS;
    {
        uint8_t buf[CAM_SAVE_MAX];
        uint16_t len = campaign_save(&a, buf, sizeof buf);

        CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "mission 4");
        a.story_part = 0;
        a.story_done = CAM_ARCS + 1;
        len = campaign_save(&a, buf, sizeof buf);
        CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "arc 5");
    }
}

static void test_saves(void)
{
    static Campaign a, b, keep;
    uint8_t buf[CAM_SAVE_MAX], again[CAM_SAVE_MAX], bad[CAM_SAVE_MAX];
    uint16_t len, i;
    const char *path = "build/test_save.dat";

    busy_campaign(&a);
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(len > 100 && len < CAM_SAVE_MAX, "size %u", len);
    CHECK(!campaign_save(&a, buf, 10), "small buffer");

    memset(&b, 0, sizeof b);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK, "load");
    CHECK(campaign_save(&b, again, sizeof again) == len &&
          !memcmp(buf, again, len), "round trip");
    CHECK(b.nuyen == 123456 && !strcmp(b.squad[0].name, "VEX") &&
          b.story_active && b.items[ITEM_EMP] == 2, "contents");

    /* Any flipped byte or bit, and any cut, is refused and changes nothing. */
    campaign_new(&keep, "OLD", 1, 1, 1);
    b = keep;
    for (i = 0; i < len; ++i) {
        memcpy(bad, buf, len);
        bad[i] ^= 0xFF;
        CHECK(campaign_load(&b, bad, len) != CAM_LOAD_OK, "flip %u", i);
        bad[i] ^= 0xFE;
        CHECK(campaign_load(&b, bad, len) != CAM_LOAD_OK, "bit %u", i);
        CHECK(campaign_load(&b, buf, i) != CAM_LOAD_OK, "cut at %u", i);
    }
    CHECK(!memcmp(&b, &keep, sizeof b), "a bad save changed the game");
    CHECK(campaign_load(&b, (const uint8_t *)"not a save at all", 17) ==
          CAM_LOAD_NOT_A_SAVE, "junk");

    /* A well-formed save holding impossible values is refused too. */
    a.deck.gear = PG_GEAR(GEAR_DECK, 7, 0);
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "tier 7 deck");
    busy_campaign(&a);
    a.vehicle.chassis = 0;
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_DAMAGED, "no chassis");

    busy_campaign(&a);
    remove(path);
    CHECK(savefile_read(path, &b) == SAVEFILE_NO_FILE, "no file");
    CHECK(savefile_write(path, &a), "write");
    a.nuyen = 5;
    CHECK(savefile_write(path, &a), "overwrite");
    CHECK(savefile_read(path, &b) == CAM_LOAD_OK && b.nuyen == 5, "read back");
    remove(path);
}

static int pieces(uint8_t chrome)
{
    int n = 0;

    for (; chrome; chrome &= (uint8_t)(chrome - 1)) {
        ++n;
    }
    return n;
}

/* Cyberware: none, then one piece, then two; the merc's for good, another
 * draw in another game, and no piece much rarer than the rest. */
static void test_cyber(void)
{
    static const char *const name[4] = { "KESTREL", "TANK", "MOTH", "IVY" };
    static Campaign c, back;
    static uint8_t buf[CAM_SAVE_MAX];
    long seen[CYB_COUNT] = { 0 };
    int i, k, same = 0, unlike = 0;
    uint8_t one, two, ram;
    uint16_t len;

    for (i = 0; i < 4000; ++i) {
        campaign_new(&c, "ZERO", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL,
                     (uint16_t)(i * 13));
        for (k = 0; k < 4; ++k) {
            one = campaign_cyber(&c, name[k], 2);
            two = campaign_cyber(&c, name[k], 4);
            if (campaign_cyber(&c, name[k], 1) || pieces(one) != 1 ||
                pieces(two) != 2 || (two & one) != one ||
                campaign_cyber(&c, name[k], 3) != one ||
                campaign_cyber(&c, name[k], 5) != two) {
                CHECK(0, "%s's cyberware, game %d", name[k], i);
            }
            for (one = 0; one < CYB_COUNT; ++one) {
                seen[one] += (two >> one) & 1;
            }
        }
        same += campaign_cyber(&c, "TANK", 2) == campaign_cyber(&c, "IVY", 2);
        two = campaign_cyber(&c, "TANK", 4);
        c.world ^= 0x0101;
        unlike += two != campaign_cyber(&c, "TANK", 4);
    }
    for (i = 0; i < CYB_COUNT; ++i) {
        /* 16000 mercs with two each, over eight kinds: 4000 apiece */
        CHECK(seen[i] > 3400 && seen[i] < 4600, "piece %d: %ld", i, seen[i]);
    }
    CHECK(same < 800, "two mercs alike in %d of 4000", same);
    CHECK(unlike > 3500, "another game changes %d of 4000", unlike);
    CHECK(same > 200, "nor kept apart: %d of 4000", same);

    /* It goes with them to the phone and back, and through a save. */
    campaign_new(&c, "ZERO", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 21);
    campaign_hire(&c, "TANK", 4);
    two = campaign_cyber(&c, "TANK", 4);
    CHECK(campaign_fire(&c, 0) && campaign_call(&c, 0) == 0, "and back");
    CHECK(campaign_cyber(&c, c.squad[0].name, c.squad[0].level) == two,
          "the same cyberware");
    len = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&back, buf, len) == CAM_LOAD_OK &&
          campaign_cyber(&back, "TANK", 4) == two, "after a load");

    /* A relay port is RAM for the netrunner while its owner is on the crew. */
    for (i = 0; !(campaign_cyber(&c, "TANK", 2) & (1u << CYB_PORT)); ++i) {
        ++c.world;
    }
    c.squad[0].level = 1;
    ram = campaign_ram(&c);
    c.squad[0].level = 2;
    CHECK(campaign_ram(&c) == ram + CYB_PORT_MU, "a relay port");
    c.squad[0].level = 0;
    CHECK(campaign_ram(&c) == ram, "gone with them");
}

#ifdef CAM_POCKETS
#define POCKET(which) PG_GEAR(GEAR_POCKET, which, BJ_COND_MINT)
#define PROTO(which)  PG_GEAR(GEAR_PROTO, which, BJ_COND_MINT)
#define VEST(tier)    PG_GEAR(GEAR_ARMOR, tier, BJ_COND_MINT)

/* Somebody with that trade, or any but a Heavy's. */
static const char *someone(uint8_t heavy, char *name)
{
    strcpy(name, "AA");
    for (;; ++name[1]) {
        if ((campaign_specialty(name) == SPEC_HEAVY) == heavy) {
            return name;
        }
    }
}

static uint8_t on_hand(const Campaign *c, uint8_t gear)
{
    uint8_t i, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        n = (uint8_t)(n + (c->stash[i] == gear));
    }
    return n;
}

/* What somebody can carry, and where it goes when they no longer can. */
static void test_pockets(void)
{
    static Campaign a, b;
    uint8_t buf[CAM_SAVE_MAX], i, t;
    char name[CAM_NAME_LEN], big[CAM_NAME_LEN];
    SquadMember *m = &a.squad[0];
    uint16_t len;

    campaign_new(&a, "ZERO", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 9);
    memset(a.squad, 0, sizeof a.squad);
    memset(a.stash, 0, sizeof a.stash);
    CHECK(campaign_hire(&a, someone(0, name), 2) == 0 &&
          campaign_hire(&a, someone(1, big), 2) == 1, "two to dress");
    CHECK(campaign_carry(m) == 5 && campaign_carry(&a.squad[1]) == 6,
          "a Heavy carries one more");

    /* Armor of 5 leaves no room, 4 leaves one, 3 leaves two. */
    for (t = 1; t <= 5; ++t) {
        memset(m->pocket, 0, sizeof m->pocket);
        memset(a.stash, 0, sizeof a.stash);
        m->armor = VEST(t);
        a.stash[0] = POCKET(POCKET_MASK);
        a.stash[1] = POCKET(POCKET_TAP);
        CHECK(campaign_pocket(&a, 0, 0, 0) == (t < 5 ? POCKET_OK
                                                     : POCKET_HEAVY),
              "the first pocket");
        CHECK(campaign_pocket(&a, 1, 0, 1) == (t < 4 ? POCKET_OK
                                                     : POCKET_HEAVY),
              "the second");
        CHECK(campaign_load_of(m) <= 5, "never over");
    }
    a.squad[1].armor = VEST(5);
    a.stash[0] = POCKET(POCKET_MASK);
    a.stash[1] = POCKET(POCKET_TAP);
    CHECK(campaign_pocket(&a, 0, 1, 0) == POCKET_OK &&
          campaign_pocket(&a, 1, 1, 1) == POCKET_HEAVY,
          "a Heavy in the best armor has one");

    /* No use in the same thing twice, but a prototype may overlap. */
    m->armor = VEST(2);
    m->pocket[0] = POCKET(POCKET_MASK);
    m->pocket[1] = 0;
    a.stash[0] = POCKET(POCKET_MASK);
    a.stash[1] = PROTO(PROTO_HOOD);
    a.stash[2] = POCKET(POCKET_CHARGE);
    CHECK(campaign_pocket(&a, 0, 0, 1) == POCKET_TWICE, "one mask will do");
    CHECK(campaign_pocket(&a, 1, 0, 1) == POCKET_OK &&
          campaign_can(m) == (CAN_MASK | CAN_VISOR) &&
          campaign_load_of(m) == 4, "two things, one weight");
    CHECK(campaign_pocket(&a, 2, 0, 0) == POCKET_OK &&
          a.stash[2] == POCKET(POCKET_MASK) && campaign_load_of(m) == 5,
          "a charge weighs 2, and what was there goes back");
    CHECK(!campaign_equip(&a, 0, 0), "nor does it go on as armor");

    /* Heavier armor pushes things out, last first, and never loses them. */
    memset(a.stash, 0, sizeof a.stash);
    m->armor = VEST(3);
    m->pocket[0] = POCKET(POCKET_VISOR);
    m->pocket[1] = POCKET(POCKET_TAP);
    a.stash[0] = VEST(4);
    CHECK(campaign_equip(&a, 0, 0) && m->pocket[0] == POCKET(POCKET_VISOR) &&
          !m->pocket[1] && on_hand(&a, POCKET(POCKET_TAP)) == 1 &&
          on_hand(&a, VEST(3)) == 1, "one of them out");
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        a.stash[i] = VEST(5);
    }
    CHECK(!campaign_equip(&a, 0, 0) && m->armor == VEST(4) &&
          m->pocket[0] == POCKET(POCKET_VISOR), "not with a full stash");
    CHECK(!campaign_unpocket(&a, 0, 0), "nor by hand");

    /* Letting them go leaves it with you, and so does a stay in the clinic. */
    memset(a.stash, 0, sizeof a.stash);
    CHECK(campaign_fire(&a, 0) && on_hand(&a, POCKET(POCKET_VISOR)) == 1,
          "let go, the visor stays");

    /* The one who takes the seat takes it over, as far as they can. */
    memset(a.stash, 0, sizeof a.stash);
    a.squad[1].armor = VEST(5);
    a.squad[1].pocket[0] = PROTO(PROTO_HAWK);
    a.squad[1].pocket[1] = 0;
    CHECK(campaign_replace(&a, 1, CAM_CONTACTS, name, 2), "somebody smaller");
    CHECK(campaign_load_of(&a.squad[1]) <= campaign_carry(&a.squad[1]),
          "not more than they can carry");
    CHECK(on_hand(&a, PROTO(PROTO_HAWK)) +
          (a.squad[1].pocket[0] == PROTO(PROTO_HAWK)) == 1, "nothing lost");

    /* Saves: as they were without any, and a new kind with. */
    memset(a.stash, 0, sizeof a.stash);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        memset(a.squad[i].pocket, 0, CAM_POCKETS);
    }
    for (i = 0; i < CAM_CONTACTS; ++i) {
        memset(a.contacts[i].pocket, 0, CAM_POCKETS);
    }
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(len && buf[4] == 8, "the C64 can read it");
    memset(&b, 0xFF, sizeof b);
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          !b.squad[0].pocket[0] && !b.contacts[0].pocket[1],
          "and its pockets are empty");
    a.squad[1].armor = VEST(3);
    a.squad[1].pocket[1] = PROTO(PROTO_STATIC);
    a.stash[3] = POCKET(POCKET_CHARGE);
    t = (uint8_t)len;
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(len && buf[4] == 9 && (uint8_t)(len - t) ==
          CAM_POCKETS * (CAM_SQUAD_MAX + CAM_CONTACTS), "a new save");
    CHECK(campaign_load(&b, buf, len) == CAM_LOAD_OK &&
          b.squad[1].pocket[1] == PROTO(PROTO_STATIC) &&
          b.stash[3] == POCKET(POCKET_CHARGE), "keeps them");

    /* Nobody gets in with more than they can carry, or with a gun there. */
    a.squad[1].armor = VEST(5);
    a.squad[1].pocket[0] = POCKET(POCKET_MASK);
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(!len || campaign_load(&b, buf, len) != CAM_LOAD_OK, "too heavy");
    a.squad[1].armor = VEST(1);
    a.squad[1].pocket[0] = CAM_STARTER_WEAPON;
    len = campaign_save(&a, buf, sizeof buf);
    CHECK(!len || campaign_load(&b, buf, len) != CAM_LOAD_OK, "not a gun");
}
#endif

int main(void)
{
    test_new_game();
    test_squad();
    test_cyber();
    test_rig();
    test_driver();
    test_dash();
    test_phone();
    test_hack_round_trip();
    test_progress();
    test_saves();
    test_old_saves();
    test_old_story();
#ifdef CAM_POCKETS
    test_pockets();
#endif
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("all campaign tests passed\n");
    return 0;
}
