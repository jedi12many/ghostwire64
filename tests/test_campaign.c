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
    CHECK(campaign_seats(&c) == 3 && campaign_mod_slots(&c) == 1 &&
          c.vehicle.wheelman == WHEEL_FLAKY, "sedan");
    CHECK(campaign_payroll_pct(&c) == 0, "nobody hired yet");

    campaign_new(&c, "", 0, 99, 7);
    CHECK(!strcmp(c.netrunner.handle, "ZERO") && c.difficulty == DIFF_NORMAL &&
          c.netrunner.skill_flags == BJ_SKILL_CARRIER_STAB, "defaults");
}

static void test_squad(void)
{
    Campaign c;
    int i;

    campaign_new(&c, "KASUMI", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 1);
    /* The netrunner takes no seat: the sedan holds three mercs. */
    CHECK(campaign_hire(&c, "VEX", 3) == 0, "hire");
    CHECK(campaign_hire(&c, "MOTH", 1) == 1, "hire");
    CHECK(campaign_hire(&c, "JUNO", 1) == 2, "hire");
    CHECK(campaign_hire(&c, "BRAK", 1) == CAM_NO_SEAT, "fourth seat in a sedan");
    CHECK(campaign_hire(&c, "X", 0) == CAM_NO_SEAT, "level 0");

    CHECK(c.squad[0].hp == 26 && campaign_attack(3) == 4, "L3 stats");
    CHECK(campaign_damage(&c.squad[0]) == 6 + 1 &&
          campaign_pierce(&c.squad[0]) == 0 &&
          campaign_armor(&c.squad[0]) == 1, "starter kit");
    CHECK(campaign_payroll_pct(&c) == 14 + 8 + 8, "cut %d",
          campaign_payroll_pct(&c));

    /* A better rifle: from the stash, and back to it when fired. */
    CHECK(campaign_stash_add(&c, PG_GEAR(GEAR_WEAPON, 3, 0)), "stash");
    CHECK(!campaign_stash_add(&c, 0), "stashed nothing");
    CHECK(campaign_equip(&c, 0, 0), "equip");
    CHECK(campaign_damage(&c.squad[0]) == 10 + 1 &&
          campaign_pierce(&c.squad[0]) == 1 &&
          c.stash[0] == CAM_STARTER_WEAPON, "rifle");
    CHECK(!campaign_equip(&c, 0, 3), "equipped an empty seat");
    CHECK(campaign_fire(&c, 0), "fire");
    CHECK(c.stash[1] == PG_GEAR(GEAR_WEAPON, 3, 0) && !c.stash[2] &&
          !c.squad[0].level, "kit back");
    CHECK(!campaign_fire(&c, 0), "fired an empty seat");

    /* A full stash keeps the merc on the books rather than lose kit. */
    CHECK(campaign_equip(&c, 1, 1), "equip");
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        campaign_stash_add(&c, CAM_STARTER_ARMOR);
    }
    CHECK(!campaign_fire(&c, 1) && c.squad[1].level == 1, "kit lost");

    /* Four legends cost 88%, capped at 75. */
    campaign_new(&c, "K", 1, DIFF_NORMAL, 1);
    c.vehicle.chassis = 2;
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
    CHECK(campaign_ram(&c) == 12 && campaign_scout_mod(&c) == -1, "start rig");
    CHECK(campaign_scale_trace(&c, 25) == 29, "flaky trace");

    CHECK(campaign_install_mod(&c, VAN_SIGINT_DISH), "mod");
    CHECK(!campaign_install_mod(&c, VAN_FARADAY_HULL), "sedan has one slot");
    c.vehicle.chassis = 3;
    c.vehicle.wheelman = WHEEL_CLOSE_SPOT;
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
    c.vehicle.mishap = MISHAP_COPS;
    c.difficulty = DIFF_CYBERPSYCHOSIS;
    campaign_hack_config(&c, &cfg, BJ_CTX_LIVE_HACK, 10, 22000);
    CHECK(cfg.daemon_slots[1] && cfg.daemon_slots[2] && cfg.node_dc == 24 &&
          cfg.van_scout_mod == -2 && cfg.contract_pay == 33000, "live config");

    c.vehicle.mishap = MISHAP_DEAD_BATTERY;
    c.deck.gear = CAM_STARTER_DECK;
    c.vehicle.mods = 0;
    c.vehicle.wheelman = WHEEL_FLAKY;
    CHECK(campaign_ram(&c) == 8, "dead battery");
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
        campaign_hack_config(&c, &cfg, BJ_CTX_PRE_SCOUT, 3, 2600);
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

    /* Act I in two parts, with an ordinary contract between them. */
    CHECK(campaign_story_unlocked(&c) == 1 && campaign_story_begin(&c), "act I");
    CHECK(!campaign_story_unlocked(&c), "two stories at once");
    CHECK(!campaign_story_part_won(&c, 2) && c.story_part == 1, "part 1");
    campaign_contract_won(&c, 2);
    CHECK(c.story_active && c.story_part == 1, "kept place");
    CHECK(campaign_story_part_won(&c, 2) && c.story_done == 1 &&
          !c.story_active && !c.story_part, "act done");
    CHECK(!campaign_story_part_won(&c, 2), "no active story");
    CHECK(!campaign_story_unlocked(&c), "act II needs 25");
    c.cred = 25;
    CHECK(campaign_story_unlocked(&c) == 2, "act II");
    c.story_done = CAM_ACTS;
    c.cred = 500;
    CHECK(!campaign_story_unlocked(&c), "campaign over");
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
    campaign_story_begin(c);
    c->items[ITEM_EMP] = 2;
    c->trace = 40;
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

int main(void)
{
    test_new_game();
    test_squad();
    test_rig();
    test_hack_round_trip();
    test_progress();
    test_saves();
    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("all campaign tests passed\n");
    return 0;
}
