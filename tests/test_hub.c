/*
 * The Dead Drop: hub rules, then the screens driven by key presses.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sid_audio.h"
#include "gfx.h"
#include "hub.h"
#include "hub_ui.h"
#include "savefile.h"

#define SAVE "build/test_hub.sav"

static int failures;

#define CHECK(cond) do {                                            \
    if (!(cond)) {                                                  \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        ++failures;                                                 \
    }                                                               \
} while (0)

static void fresh(Campaign *c)
{
    campaign_new(c, "TESTER", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 1234);
}

/* --- rules ---------------------------------------------------------------- */

static void test_board(void)
{
    static Campaign c;
    Offer a, b;
    static const uint8_t lo[CORP_COUNT] = { 1, 3, 5, 7 };
    static const uint8_t hi[CORP_COUNT] = { 3, 6, 8, 10 };
    int day, i, differ = 0;
    uint16_t first_seed = 0;

    fresh(&c);
    CHECK(hub_districts(&c) == 1);
    for (day = 0; day < 200; ++day) {          /* only the Rust Sprawl */
        for (i = 0; i < 3; ++i) {
            CHECK(hub_offer(&c, (uint8_t)i, &a));
            CHECK(a.corp == CORP_KUROGANE && a.sec >= 1 && a.sec <= 3);
        }
        CHECK(!hub_offer(&c, 3, &a));          /* Mr. Zero is not interested */
        hub_next_day(&c);
    }
    c.story_done = 1;
    for (day = 0; day < 200; ++day) {
        for (i = 0; i < HUB_OFFERS; ++i) {
            CHECK(hub_offer(&c, (uint8_t)i, &a));
            CHECK(a.corp <= CORP_AETHER && a.sec <= 6);
        }
        hub_next_day(&c);
    }

    fresh(&c);
    c.story_done = 3;
    CHECK(hub_districts(&c) == CORP_COUNT);
    for (day = 0; day < 2000; ++day) {
        for (i = 0; i < HUB_OFFERS; ++i) {
            CHECK(hub_offer(&c, (uint8_t)i, &a));
            CHECK(hub_offer(&c, (uint8_t)i, &b));
            CHECK(!memcmp(&a, &b, sizeof a));        /* same all day */
            CHECK(a.corp < CORP_COUNT);
            CHECK(a.sec >= lo[a.corp] && a.sec <= hi[a.corp]);
            CHECK(a.story == 0);
            CHECK(i > 1 || a.fixer == FIXER_VEX);
            CHECK(i != 0 || a.sec <= 3);
            CHECK(i != 1 || (a.sec >= 4 && a.sec <= 6));
            CHECK(i != 2 || (a.fixer == FIXER_ZERA && a.sec >= 3 &&
                             a.sec <= 8));
            CHECK(i != 2 || a.sec < 5 || a.corp == CORP_VANGUARD);
            CHECK(i != 3 || (a.fixer == FIXER_ZERO && a.sec >= 5));
        }
        hub_offer(&c, 0, &a);
        if (day == 0) {
            first_seed = a.seed;
        } else {
            differ += a.seed != first_seed;
        }
        hub_next_day(&c);
    }
    CHECK(differ > 1900);

    /* Spending campaign dice (a hack) must not reshuffle the board. */
    fresh(&c);
    hub_offer(&c, 1, &a);
    campaign_next_seed(&c);
    hub_offer(&c, 1, &b);
    CHECK(!memcmp(&a, &b, sizeof a));

    CHECK(hub_fixer_cut(FIXER_VEX) == 15);
    CHECK(hub_fixer_cut(FIXER_ZERA) == 18);
    CHECK(hub_fixer_cut(FIXER_ZERO) == 10);
    CHECK(hub_pay(&c, 1) == 1200);
    CHECK(hub_pay(&c, 10) == 22000);
    c.difficulty = DIFF_EASY;
    CHECK(hub_pay(&c, 1) == 1440);
}

static void test_jobs_and_story(void)
{
    static Campaign c;
    Offer a, s;
    int act, part, i;

    fresh(&c);
    CHECK(!hub_story_offer(&c, &s));
    hub_offer(&c, 0, &a);
    CHECK(hub_accept(&c, &a) == HUB_OK);
    CHECK(c.job.active && c.job.seed == a.seed && c.job.sec == a.sec);
    CHECK(hub_accept(&c, &a) == HUB_BUSY);
    hub_drop_job(&c);
    CHECK(!c.job.active);

    c.cred = 1000;
    for (act = 1; act <= CAM_ACTS; ++act) {
        const StoryAct *story = &STORY_ACTS[act - 1];

        CHECK(story->parts >= 2 && story->parts <= 3);
        for (part = 0; part < story->parts; ++part) {
            CHECK(hub_story_offer(&c, &s));
            CHECK(s.story == act && s.sec == story->sec);
            CHECK(hub_accept(&c, &s) == HUB_OK);
            CHECK(c.story_active);
            CHECK(story->part_name[part][0] && story->part_line[part][0]);
            CHECK(strlen(story->part_line[part]) <= 38);
            campaign_story_part_won(&c, story->parts);
            hub_drop_job(&c);
        }
        CHECK(c.story_done == act && !c.story_active);
        for (i = 0; i < STORY_BRIEF_LINES; ++i) {
            CHECK(strlen(story->brief[i]) <= 38);
        }
        CHECK(story->reward && strlen(story->prize) <= 38);
        CHECK(strlen(story->title) <= 38);
    }
    CHECK(!hub_story_offer(&c, &s));
}

static void test_hiring(void)
{
    static Campaign c;
    Recruit r, other;
    int day, i, k;

    fresh(&c);
    for (day = 0; day < 1000; ++day) {
        for (i = 0; i < HUB_RECRUITS; ++i) {
            hub_recruit(&c, (uint8_t)i, &r);
            CHECK(r.level >= 1 && r.level <= 2);        /* nobody yet */
            CHECK(strlen(r.name) < CAM_NAME_LEN);
            for (k = 0; k < i; ++k) {
                hub_recruit(&c, (uint8_t)k, &other);
                CHECK(strcmp(r.name, other.name));
            }
        }
        CHECK(hub_driver(&c, 0) != hub_driver(&c, 1));
        CHECK(hub_driver(&c, 0) > WHEEL_FLAKY && hub_driver(&c, 0) < WHEEL_COUNT);
        CHECK(hub_driver(&c, 1) > WHEEL_FLAKY && hub_driver(&c, 1) < WHEEL_COUNT);
        hub_next_day(&c);
    }

    fresh(&c);
    CHECK(hub_hire_recruit(&c, 0) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 0) == HUB_OWNED);
    hub_recruit(&c, 0, &r);
    CHECK(r.taken && !strcmp(c.squad[0].name, r.name));
    CHECK(hub_hire_recruit(&c, 1) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 2) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 3) == HUB_NO_ROOM);      /* a sedan seats 3 */

    CHECK(hub_hire_driver(&c, WHEEL_NO_ENTANGLEMENTS) == HUB_NO_MONEY);
    CHECK(c.nuyen == CAM_START_NUYEN);
    CHECK(hub_hire_driver(&c, WHEEL_CLOSE_SPOT) == HUB_OK);
    CHECK(c.nuyen == CAM_START_NUYEN - 1000);
    CHECK(hub_hire_driver(&c, WHEEL_CLOSE_SPOT) == HUB_OWNED);
    CHECK(hub_hire_driver(&c, WHEEL_FLAKY) == HUB_OK);  /* always free */
}

static void test_shops(void)
{
    static Campaign c;
    uint8_t rifle = PG_GEAR(GEAR_WEAPON, 3, BJ_COND_JUNK);
    int i;

    fresh(&c);
    CHECK(hub_gear_price(PG_GEAR(GEAR_DECK, 5, BJ_COND_MINT)) == 22000);
    CHECK(hub_gear_price(PG_GEAR(GEAR_WEAPON, 3, BJ_COND_WORN)) == 1820);
    CHECK(hub_gear_price(rifle) == 980);
    CHECK(!strcmp(hub_gear_name(rifle), "KUROGANE AR-47"));
    CHECK(hub_sell_price(CAM_STARTER_WEAPON) == 0);

    CHECK(hub_buy_gear(&c, rifle) == HUB_OK);
    CHECK(c.nuyen == CAM_START_NUYEN - 980 && c.stash[0] == rifle);
    CHECK(hub_buy_gear(&c, PG_GEAR(GEAR_DECK, 5, 0)) == HUB_NO_MONEY);
    CHECK(hub_repair(&c, REPAIR_STASH, 0) == HUB_NOT_OWNED);    /* no kit */
    c.nuyen = 100000;
    CHECK(hub_buy_item(&c, ITEM_REPAIR_KIT) == HUB_OK);
    CHECK(hub_repair(&c, REPAIR_STASH, 0) == HUB_OK);
    CHECK(PG_GEAR_COND(c.stash[0]) == BJ_COND_WORN);
    CHECK(c.items[ITEM_REPAIR_KIT] == 0);
    CHECK(hub_sell(&c, 0) == HUB_OK);
    CHECK(c.nuyen == 100000 - 350 + 910 && !c.stash[0]);
    CHECK(hub_sell(&c, 0) == HUB_NOT_OWNED);

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        CHECK(hub_buy_gear(&c, rifle) == HUB_OK);
    }
    CHECK(hub_buy_gear(&c, rifle) == HUB_NO_ROOM);

    CHECK(hub_buy_item(&c, ITEM_SPLICER) == HUB_OK);
    CHECK(hub_buy_item(&c, ITEM_SPLICER) == HUB_OWNED);
    for (i = 0; i < HUB_ITEM_MAX; ++i) {
        CHECK(hub_buy_item(&c, ITEM_EMP) == HUB_OK);
    }
    CHECK(hub_buy_item(&c, ITEM_EMP) == HUB_NO_ROOM);

    /* The sedan has one mod slot. */
    CHECK(hub_buy_mod(&c, VAN_SIGINT_DISH) == HUB_OK);
    CHECK(hub_buy_mod(&c, VAN_SIGINT_DISH) == HUB_OWNED);
    CHECK(hub_buy_mod(&c, VAN_LOOT_MULE) == HUB_NO_ROOM);
    CHECK(hub_upgrade_chassis(&c) == HUB_OK);
    c.nuyen = 0;
    CHECK(hub_buy_mod(&c, VAN_LOOT_MULE) == HUB_NO_MONEY);
    CHECK(c.vehicle.mods == VAN_SIGINT_DISH);
    CHECK(hub_upgrade_chassis(&c) == HUB_NO_MONEY);
    c.nuyen = 100000;
    CHECK(hub_upgrade_chassis(&c) == HUB_OK);
    CHECK(hub_upgrade_chassis(&c) == HUB_OK);
    CHECK(hub_upgrade_chassis(&c) == HUB_OWNED);
    CHECK(c.vehicle.chassis == 4);
}

static void test_software(void)
{
    static Campaign c;
    int i;

    fresh(&c);
    CHECK(c.programs == 1u << BJ_ATK_PULSE);
    hub_next_program(&c);
    CHECK(c.deck.attack_program == BJ_ATK_PULSE);       /* only one owned */
    hub_next_track(&c);
    CHECK(c.deck.sid_track == BJ_SID_SFX_ONLY);
    hub_next_track(&c);
    CHECK(c.deck.sid_track == BJ_SID_NEON_DRIFT);
    CHECK(hub_toggle_daemon(&c, BJ_DMN_COUNT - 1) == HUB_NOT_OWNED);

    c.nuyen = 100000;
    for (i = 0; i < HUB_SOFTWARE; ++i) {
        CHECK(strlen(HUB_STOCK[i].what) <= 38);
        if (!hub_owns(&c, (uint8_t)i)) {
            CHECK(hub_buy_software(&c, (uint8_t)i) == HUB_OK);
        }
        CHECK(hub_owns(&c, (uint8_t)i));
        CHECK(hub_buy_software(&c, (uint8_t)i) == HUB_OWNED);
    }
    CHECK(c.deck.autorun_tier == 3);
    CHECK(c.programs == (1u << BJ_ATK_COUNT) - 1);
    hub_next_program(&c);
    CHECK(c.deck.attack_program == BJ_ATK_PIERCE);
    for (i = 0; i < BJ_SID_COUNT; ++i) {
        hub_next_track(&c);
    }
    CHECK(c.deck.sid_track == BJ_SID_NEON_DRIFT);
}

/* --- screens -------------------------------------------------------------- */

static HubApp app;

static void key(int k)
{
    hub_ui_key(&app, k, 0);
    hub_ui_draw(&app);
}

/* Move down to the row containing text and press OK. */
static int choose(const char *text)
{
    int i;

    for (i = 0; i < 40; ++i) {
        if (strstr(hub_ui_selected(&app), text)) {
            key(UI_OK);
            return 1;
        }
        key(UI_DOWN);
    }
    printf("no row \"%s\" on screen %d\n", text, app.screen);
    return 0;
}

static int saved_matches(void)
{
    static Campaign disk;

    static uint8_t a[CAM_SAVE_MAX], b[CAM_SAVE_MAX];
    uint16_t na, nb;

    if (savefile_read(SAVE, &disk) != CAM_LOAD_OK) {
        return 0;
    }
    na = campaign_save(&app.c, a, sizeof a);
    nb = campaign_save(&disk, b, sizeof b);
    return na && na == nb && !memcmp(a, b, na);
}

static int frame_differs_after(int ticks)
{
    static uint8_t before[SCREEN_H][SCREEN_W];
    int i;

    hub_ui_draw(&app);
    memcpy(before, gfx_fb, sizeof before);
    for (i = 0; i < ticks; ++i) {
        hub_ui_tick(&app);
    }
    hub_ui_draw(&app);
    return memcmp(before, gfx_fb, sizeof before) != 0;
}

static void test_title(void)
{
    int style;

    for (style = 0; style < TITLE_STYLES; ++style) {
        app.title_style = (uint8_t)style;
        CHECK(frame_differs_after(27));                /* it moves */
        app.cursor[SCR_TITLE] = 0;
        key(UI_DOWN);
        CHECK(strstr(hub_ui_selected(&app), "LOAD"));
        key(UI_OK);                                    /* nothing there */
        CHECK(app.screen == SCR_TITLE && app.note[0]);
        key(UI_DOWN);
        CHECK(!app.note[0]);
        hub_ui_key(&app, UI_CHAR, 'w');
        hub_ui_key(&app, UI_CHAR, 'w');
        CHECK(strstr(hub_ui_selected(&app), "NEW"));
        hub_ui_key(&app, UI_CHAR, '3');
        CHECK(app.screen == SCR_OPTIONS);
        key(UI_BACK);
        CHECK(app.screen == SCR_TITLE);
    }

    /* The mouse, on the C64 screen and then the PC one. */
    app.cursor[SCR_TITLE] = 0;
    hub_ui_hover(&app, 160, 136);
    CHECK(app.cursor[SCR_TITLE] == 1);
    app.title_style = TITLE_PC;
    hub_ui_hover(&app, 5, 5);
    CHECK(app.cursor[SCR_TITLE] == 1);
    hub_ui_click(&app, 160, 115);
    CHECK(app.screen == SCR_OPTIONS);

    /* Options stick. */
    CHECK(choose("DIFFICULTY"));
    CHECK(choose("SID TRACK"));              /* past the theme: NEON_DRIFT */
    CHECK(app.title_track == BJ_SID_NEON_DRIFT);
    CHECK(choose("SID TRACK"));
    CHECK(choose("SCANLINES"));
    CHECK(app.difficulty == DIFF_HARD && !app.scanlines);
    CHECK(app.title_track == BJ_SID_BLACK_ICE);
    hub_ui_init(&app, SAVE, 99);
    CHECK(app.difficulty == DIFF_HARD && !app.scanlines);
    CHECK(app.title_track == BJ_SID_BLACK_ICE);
    remove(SAVE ".cfg");
    hub_ui_init(&app, SAVE, 99);
}

static void test_screens(void)
{
    const char *p;

    remove(SAVE);
    remove(SAVE ".cfg");
    hub_ui_init(&app, SAVE, 99);
    CHECK(app.screen == SCR_TITLE && !app.has_save);
    CHECK(app.scanlines && app.title_track == SID_TRACK_COBALT);
    test_title();

    CHECK(choose("NEW GAME"));
    CHECK(app.screen == SCR_CREATE);
    for (p = "neo{~"; *p; ++p) {
        hub_ui_key(&app, UI_CHAR, *p);
    }
    CHECK(!strcmp(app.handle, "NEO"));          /* no unprintable letters */
    key(UI_ERASE);
    hub_ui_key(&app, UI_CHAR, 'x');
    CHECK(!strcmp(app.handle, "NEX"));
    key(UI_DOWN);
    key(UI_RIGHT);
    CHECK(app.skill == BJ_SKILL_RIG_JOCKEY);
    key(UI_DOWN);
    key(UI_RIGHT);
    CHECK(app.difficulty == DIFF_HARD);
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_HUB && app.has_save);
    CHECK(!strcmp(app.c.netrunner.handle, "NEX"));
    CHECK(app.c.difficulty == DIFF_HARD);
    CHECK(saved_matches());

    CHECK(choose("SLICK-RICK"));
    CHECK(app.screen == SCR_RICK);
    key(UI_OK);
    CHECK(app.c.squad[0].level);
    CHECK(saved_matches());
    key(UI_BACK);
    CHECK(app.screen == SCR_HUB);

    CHECK(choose("CONTRACT BOARD"));
    CHECK(choose("VEX"));
    CHECK(app.screen == SCR_BRIEF);
    CHECK(strstr(hub_ui_selected(&app), "TAKE THE JOB"));
    key(UI_OK);
    CHECK(app.c.job.active);
    CHECK(strstr(hub_ui_selected(&app), "ROLL OUT"));
    key(UI_BACK);
    key(UI_BACK);
    CHECK(app.screen == SCR_HUB);

    /* Debug keys do nothing unless the shell asks for them. */
    key(UI_DEBUG_CASH);
    CHECK(app.c.nuyen == CAM_START_NUYEN);
    app.debug = 1;
    key(UI_DEBUG_WIN);
    CHECK(!app.c.job.active && app.c.contracts_won == 1 && app.c.day == 2);
    CHECK(app.c.nuyen > CAM_START_NUYEN);
    key(UI_DEBUG_CASH);
    key(UI_DEBUG_CRED);
    CHECK(app.c.cred >= 10);

    /* Story: the act shows up, is taken and advances. */
    CHECK(choose("CONTRACT BOARD"));
    CHECK(choose("ACT 1"));
    CHECK(app.screen == SCR_BRIEF);
    key(UI_OK);
    CHECK(app.c.job.story == 1 && app.c.story_active);
    key(UI_DEBUG_WIN);
    CHECK(app.c.story_part == 1 && app.c.story_done == 0);

    /* Market: buy, hand it to the first merc, sell the old one. */
    CHECK(choose("SHADOW-MARKET"));
    CHECK(choose("WEAPONS"));
    CHECK(choose("VIPER"));
    CHECK(app.c.stash[0] == PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT));
    key(UI_BACK);
    key(UI_BACK);
    CHECK(app.screen == SCR_HUB);
    CHECK(choose("CREW AND GEAR"));
    CHECK(choose("1 "));
    CHECK(app.screen == SCR_MERC);
    CHECK(choose("WEAPON"));
    CHECK(app.screen == SCR_PICK);
    CHECK(choose("VIPER"));
    CHECK(app.screen == SCR_MERC);
    CHECK(app.c.squad[0].weapon == PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT));
    CHECK(app.c.stash[0] == CAM_STARTER_WEAPON);

    /* Dismissing takes two presses. */
    CHECK(choose("DISMISS"));
    CHECK(app.c.squad[0].level);
    key(UI_OK);
    CHECK(!app.c.squad[0].level && app.screen == SCR_CREW);

    /* Quit to the title and carry on from the file. */
    key(UI_BACK);
    CHECK(choose("SAVE AND QUIT"));
    CHECK(app.screen == SCR_TITLE);
    CHECK(app.has_save && app.save_act == 1);
    CHECK(choose("LOAD GAME"));
    CHECK(app.screen == SCR_HUB && app.c.story_part == 1);

    /* A new game over a save asks twice. */
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.has_save);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_CREATE);
    key(UI_OK);
    CHECK(app.screen == SCR_HUB && !strcmp(app.c.netrunner.handle, "ZERO"));
}

static void frames(int n)
{
    while (n--) {
        hub_ui_tick(&app);
    }
    hub_ui_draw(&app);
}

static void tap(uint8_t bits)
{
    app.pad_tapped = bits;
    frames(2);
}

/* Hire three, take Vex's first job and drive up to it. */
static void roll_out(uint16_t seed)
{
    int i;

    remove(SAVE);
    hub_ui_init(&app, SAVE, seed);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    CHECK(choose("SLICK-RICK"));
    for (i = 0; i < 6; ++i) {
        key(UI_OK);
        key(UI_DOWN);
    }
    key(UI_BACK);
    CHECK(choose("CONTRACT BOARD"));
    CHECK(choose("VEX"));
    CHECK(choose("TAKE THE JOB"));
    CHECK(choose("ROLL OUT"));
    CHECK(app.screen == SCR_MISSION && app.mission.m.phase == MIS_SCOUT);
    CHECK(saved_matches());
}

/* Sit in the van until the job is over, then settle and come home. */
static void sit_it_out(void)
{
    uint32_t won = app.c.contracts_won;
    uint16_t day = app.c.day;
    int i;

    for (i = 0; i < 200 && app.mission.view != MV_TALLY; ++i) {
        if (app.mission.view == MV_FEED) {
            key(UI_OK);                       /* skip the playback */
        } else if (app.mission.m.phase == MIS_CLEARED) {
            CHECK(choose("PUSH ON"));
        } else if (app.mission.m.phase == MIS_COMBAT) {
            CHECK(choose("WATCH"));
        } else {
            CHECK(choose("DEBRIEF"));
        }
    }
    CHECK(app.mission.view == MV_TALLY);
    CHECK(!app.c.job.active && app.c.day == day + 1);
    CHECK(app.c.contracts_won == won + app.mission.tally.won);
    CHECK(saved_matches());
    CHECK(choose("BACK TO THE DEAD DROP"));
    CHECK(app.screen == SCR_HUB);
}

static void test_mission_screens(void)
{
    uint8_t ram;
    int i;

    /* The macro does the scouting. */
    roll_out(11);
    CHECK(choose("AUTORUN"));
    CHECK(app.mission.view == MV_HACK && bj_result.used_autorun);
    key(UI_OK);
    CHECK(app.mission.view == MV_MENU && app.mission.m.phase == MIS_COMBAT);
    sit_it_out();

    /* Playing the scout by hand: back out once, then jack in and let go. */
    roll_out(12);
    CHECK(choose("JACK IN"));
    CHECK(app.mission.view == MV_HACK && app.mission.sh.phase == PHASE_READY);
    frames(30);
    CHECK(app.mission.sh.phase == PHASE_READY);     /* waits for the player */
    key(UI_BACK);
    CHECK(app.mission.view == MV_MENU && app.mission.m.phase == MIS_SCOUT);
    CHECK(choose("JACK IN"));
    frames(2);
    tap(BJ_IN_UP);
    CHECK(app.mission.sh.phase == PHASE_RUN);
    for (i = 0; i < 4000 && app.mission.sh.phase == PHASE_RUN; ++i) {
        frames(1);
    }
    CHECK(app.mission.sh.phase == PHASE_RESULT);
    frames(120);
    tap(BJ_IN_FIRE);
    CHECK(app.mission.view == MV_MENU && app.mission.m.phase == MIS_COMBAT);

    /* A live hack spends RAM either way. */
    ram = app.mission.m.ram;
    if (mission_can(&app.mission.m, &app.c, DO_IFF)) {
        CHECK(choose("IFF_FLIP"));
        CHECK(app.mission.view == MV_HACK);
        hub_ui_key(&app, UI_CHAR, 'a');
        frames(2);
        key(UI_OK);
        CHECK(app.mission.m.ram < ram);
    }

    /* Pulling out takes two presses. */
    if (app.mission.view == MV_FEED) {
        key(UI_OK);
    }
    if (app.mission.m.phase == MIS_COMBAT) {
        CHECK(choose("PULL THEM OUT"));
        CHECK(app.mission.m.phase == MIS_COMBAT);
        key(UI_OK);
        CHECK(app.mission.m.phase == MIS_LOST);
    }
    sit_it_out();

    /* Going in blind. */
    roll_out(13);
    CHECK(choose("BLIND"));
    CHECK(app.mission.m.phase == MIS_COMBAT && !app.mission.m.mapped);
    sit_it_out();
    remove(SAVE);
    remove(SAVE ".cfg");
}

/* Mash keys and clicks; every state reached must still save and load. */
static void test_random_play(void)
{
    static const int keys[] = {
        UI_UP, UI_DOWN, UI_DOWN, UI_DOWN, UI_LEFT, UI_RIGHT, UI_OK, UI_OK,
        UI_OK, UI_BACK, UI_DEBUG_CASH, UI_DEBUG_CRED, UI_DEBUG_WIN
    };
    static uint8_t buf[CAM_SAVE_MAX];
    static Campaign copy;
    int seen[SCR_COUNT];
    int i, screens = 0;
    uint16_t n;

    memset(seen, 0, sizeof seen);
    remove(SAVE);
    hub_ui_init(&app, SAVE, 3);
    app.debug = 1;
    srand(1);
    for (i = 0; i < 40000; ++i) {
        int k = keys[rand() % (sizeof keys / sizeof keys[0])];

        if (rand() % 20 == 0) {
            hub_ui_click(&app, rand() % SCREEN_W, rand() % SCREEN_H);
        } else {
            hub_ui_key(&app, k, 0);
        }
        if (app.screen == SCR_MISSION) {       /* the deck needs time */
            if (rand() % 3 == 0) {
                hub_ui_key(&app, UI_CHAR, 'a');
            }
            app.pad_tapped = rand() % 4 ? 0 : BJ_IN_UP;
            for (n = (uint16_t)(rand() % 40); n; --n) {
                hub_ui_tick(&app);
            }
        }
        app.quit = 0;
        seen[app.screen] = 1;
        hub_ui_draw(&app);
        if (app.screen != SCR_TITLE && app.screen != SCR_CREATE &&
            (app.screen != SCR_OPTIONS || app.c.netrunner.level) && i % 50 == 0) {
            n = campaign_save(&app.c, buf, sizeof buf);
            CHECK(n && campaign_load(&copy, buf, n) == CAM_LOAD_OK);
        }
    }
    for (i = 0; i < SCR_COUNT; ++i) {
        screens += seen[i];
        if (!seen[i]) {
            printf("random play never reached screen %d\n", i);
        }
    }
    CHECK(screens == SCR_COUNT);
    remove(SAVE);
    remove(SAVE ".cfg");
}

int main(void)
{
    test_board();
    test_jobs_and_story();
    test_hiring();
    test_shops();
    test_software();
    test_screens();
    test_mission_screens();
    test_random_play();
    if (failures) {
        printf("%d hub checks failed\n", failures);
        return 1;
    }
    printf("all hub tests passed\n");
    return 0;
}
