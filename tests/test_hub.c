/*
 * The Dead Drop: hub rules, then the screens driven by key presses.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sid_audio.h"
#include "garage.h"
#include "gfx.h"
#include "hub.h"
#include "hub_ui.h"
#include "portrait.h"
#include "savefile.h"
#ifdef MIS_ICONS
#include "card.h"
#endif

/* One each for the parts, which can run side by side. */
static char SAVE[40] = "build/test_hub.sav";
static char SAVE_CFG[44] = "build/test_hub.sav.cfg";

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

    /* Nobody but Vex picks up for a rookie. */
    fresh(&c);
    for (i = 0; i < HUB_OFFERS; ++i) {
        CHECK(hub_offer(&c, (uint8_t)i, &a) == (i < HUB_PER_FIXER));
    }

    fresh(&c);
    c.netrunner.level = 4;
    CHECK(hub_districts(&c) == 1);
    for (day = 0; day < 200; ++day) {          /* only the Rust Sprawl */
        for (i = 0; i < 4; ++i) {              /* Vex's three, Zera's first */
            CHECK(hub_offer(&c, (uint8_t)i, &a));
            CHECK(a.corp == CORP_KUROGANE && a.sec >= 1 && a.sec <= 3);
        }
        for (i = 4; i < HUB_OFFERS; ++i) {     /* Mr. Zero is not interested */
            CHECK(!hub_offer(&c, (uint8_t)i, &a));
        }
        hub_next_day(&c);
    }
    c.story_part = 1;                          /* the tape opens the Bazaar */
    CHECK(hub_districts(&c) == 2);
    for (day = 0; day < 200; ++day) {
        for (i = 0; i < HUB_OFFERS; ++i) {
            /* whatever starts above SEC 6 is not there yet */
            CHECK(hub_offer(&c, (uint8_t)i, &a) ==
                  (i != 5 && i != 7 && i != 8));
            CHECK(a.corp <= CORP_AETHER && a.sec <= 6);
        }
        hub_next_day(&c);
    }

    fresh(&c);
    c.story_done = 1;
    CHECK(hub_districts(&c) == 3);
    c.netrunner.level = 4;
    c.story_done = 2;
    CHECK(hub_districts(&c) == CORP_COUNT);
    for (day = 0; day < 2000; ++day) {
        for (i = 0; i < HUB_OFFERS; ++i) {
            CHECK(hub_offer(&c, (uint8_t)i, &a));
            CHECK(hub_offer(&c, (uint8_t)i, &b));
            CHECK(!memcmp(&a, &b, sizeof a));        /* same all day */
            CHECK(a.corp < CORP_COUNT);
            CHECK(a.sec >= lo[a.corp] && a.sec <= hi[a.corp]);
            CHECK(a.story == 0);
            CHECK(a.fixer == i / HUB_PER_FIXER);
            CHECK(a.fixer != FIXER_VEX || a.sec <= 6);
            CHECK(a.fixer != FIXER_ZERA || (a.sec >= 3 && a.sec <= 8));
            CHECK(a.fixer != FIXER_ZERA || a.sec < 5 ||
                  a.corp == CORP_VANGUARD);
            CHECK(a.fixer != FIXER_ZERO || a.sec >= 5);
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

    CHECK(hub_pay(&c, FIXER_VEX, 1) == 1020);
    CHECK(hub_pay(&c, FIXER_ZERA, 6) == 5580);   /* 5576, and to the ten */
    CHECK(hub_pay(&c, FIXER_ZERO, 10) == 19800);
    for (i = 1; i <= PG_MAX_SEC; ++i) {
        CHECK(hub_pay(&c, FIXER_ZERA, (uint8_t)i) <
                  hub_pay(&c, FIXER_VEX, (uint8_t)i) &&
              hub_pay(&c, FIXER_VEX, (uint8_t)i) <
                  hub_pay(&c, FIXER_ZERO, (uint8_t)i));
    }
    c.difficulty = DIFF_EASY;
    CHECK(hub_pay(&c, FIXER_VEX, 1) == 1220);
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

    c.netrunner.level = CAM_FINALE_LEVEL;
    for (i = 0; i < 5; ++i) {
        campaign_trust_won(&c, 0);
        campaign_trust_won(&c, 1);
        campaign_trust_won(&c, 2);
    }
    for (act = 1; act <= CAM_ARCS; ++act) {
        const StoryArc *arc = &STORY_ARCS[act - 1];

        CHECK(arc->parts == (act < CAM_ARCS ? CAM_ARC_PARTS : 1));
        CHECK(arc->fixer < HUB_FIXERS && strlen(arc->title) <= 18);
        for (part = 0; part < arc->parts; ++part) {
            const StoryMission *job = story_mission((uint8_t)act,
                                                    (uint8_t)part);

            CHECK(hub_story_offer(&c, &s));
            CHECK(s.story == act && s.sec == job->sec &&
                  s.corp == job->corp && s.fixer == arc->fixer);
            CHECK(hub_accept(&c, &s) == HUB_OK);
            CHECK(c.story_active);
            CHECK(job->title[0] && strlen(job->title) <= 18 && job->reward);
            CHECK(job->line[0][0] && strlen(job->prize) <= 26);
            for (i = 0; i < 3; ++i) {
                CHECK(strlen(job->line[i]) <= 38);
            }
            for (i = 0; i < STORY_BRIEF_LINES; ++i) {
                CHECK(strlen(job->brief[i]) <= 38);
            }
            campaign_story_part_won(&c, arc->parts);
            hub_drop_job(&c);
        }
        CHECK(c.story_done == act && !c.story_active);
    }
    CHECK(!hub_story_offer(&c, &s));

    /* The phone lines are two to a time, and fit the pane. */
    for (act = 0; act < HUB_FIXERS; ++act) {
        for (part = 0; part < TALK_COUNT * TALK_WAYS * 2; ++part) {
            const char *line =
                FIXER_TALK[act][part / (TALK_WAYS * 2)]
                          [part / 2 % TALK_WAYS][part % 2];

            CHECK(line[0] && strlen(line) <= 26);
        }
    }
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
        for (k = 0; k < HUB_RECRUITS; ++k) {     /* one of a trade */
            Recruit one, two;
            int j;

            hub_recruit(&c, (uint8_t)k, &one);
            for (j = k + 1; j < HUB_RECRUITS; ++j) {
                hub_recruit(&c, (uint8_t)j, &two);
                CHECK(campaign_specialty(one.name) !=
                      campaign_specialty(two.name));
            }
        }
        /* Three drivers, three names, each with a perk to show. */
        for (k = 0; k < HUB_DRIVERS; ++k) {
            Driver one, two;
            int j;

            hub_driver(&c, (uint8_t)k, &one);
            CHECK(one.level >= 1 && one.level <= CAM_LEVEL_MAX &&
                  (one.traits & DRV_PERKS) && !(one.hidden & DRV_PERKS) &&
                  !(one.traits & one.hidden));
            for (j = k + 1; j < HUB_DRIVERS; ++j) {
                hub_driver(&c, (uint8_t)j, &two);
                CHECK(strcmp(one.name, two.name));
            }
        }
        hub_next_day(&c);
    }

    /* Strangers keep one or two levels behind the netrunner, whatever the
     * Street Cred, and both levels turn up. */
    for (k = 1; k <= CAM_LEVEL_MAX; ++k) {
        static const uint8_t low[CAM_LEVEL_MAX + 1] = { 0, 1, 1, 1, 2, 3 };
        int seen[2] = { 0, 0 }, drove[2] = { 0, 0 };

        fresh(&c);
        c.netrunner.level = (uint8_t)k;
        CHECK(hub_recruit_low(&c) == low[k]);
        for (day = 0; day < 200; ++day) {
            c.cred = (uint16_t)day;
            for (i = 0; i < HUB_RECRUITS; ++i) {
                hub_recruit(&c, (uint8_t)i, &r);
                CHECK(r.level == low[k] || r.level == low[k] + 1);
                ++seen[r.level != low[k]];
            }
            for (i = 0; i < HUB_DRIVERS; ++i) {
                Driver d;

                hub_driver(&c, (uint8_t)i, &d);
                CHECK(d.level == low[k] || d.level == low[k] + 1);
                ++drove[d.level != low[k]];
            }
            hub_next_day(&c);
        }
        CHECK(seen[0] > 300 && seen[1] > 300);
        CHECK(drove[0] > 200 && drove[1] > 200);
    }

    fresh(&c);
    CHECK(hub_hire_recruit(&c, 0) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 0) == HUB_OWNED);
    hub_recruit(&c, 0, &r);
    CHECK(r.taken && !strcmp(c.squad[0].name, r.name));
    CHECK(hub_hire_recruit(&c, 1) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 2) == HUB_OK);
    CHECK(hub_hire_recruit(&c, 3) == HUB_OK);           /* four, in a sedan */

    /* No fee: they take a cut. Whoever had the job is gone. */
    {
        Driver d;

        CHECK(!hub_driver(&c, 1, &d));
        CHECK(hub_hire_driver(&c, 1) == HUB_OK);
        CHECK(!strcmp(c.driver.name, d.name) && c.nuyen == CAM_START_NUYEN);
        CHECK(hub_hire_driver(&c, 1) == HUB_OWNED);
        CHECK(hub_hire_driver(&c, HUB_DRIVERS) == HUB_NOT_OWNED);
        CHECK(hub_hire_driver(&c, 2) == HUB_OK);
        CHECK(hub_driver(&c, 1, &d));       /* dropped: not coming back */
    }

    /* The chop-shop cousin takes a quarter off. */
    c.driver.traits = DRV_COUSIN;
    CHECK(hub_garage_price(&c, 3500) == 3500 - 875);
    c.driver.traits = 0;
    CHECK(hub_garage_price(&c, 3500) == 3500);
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

    /* What a merc is hired with is not on sale, in any condition. */
    for (i = BJ_COND_MINT; i <= BJ_COND_JUNK; ++i) {
        CHECK(hub_buy_gear(&c, PG_GEAR(GEAR_WEAPON, 1, i)) == HUB_NOT_OWNED);
        CHECK(hub_buy_gear(&c, PG_GEAR(GEAR_ARMOR, 1, i)) == HUB_NOT_OWNED);
    }
    CHECK(c.nuyen == CAM_START_NUYEN && !c.stash[0]);
    CHECK(hub_buy_gear(&c, PG_GEAR(GEAR_DECK, 1, BJ_COND_JUNK)) == HUB_OK);
    c.stash[0] = 0;
    c.nuyen = CAM_START_NUYEN;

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
    CHECK(c.deck.sid_track == BJ_SID_NEON_DRIFT);
    hub_next_track(&c);
    CHECK(c.deck.sid_track == BJ_SID_SFX_ONLY);
    hub_next_track(&c);
    CHECK(c.deck.sid_track == BJ_SID_HANDSHAKE);       /* no chip needed */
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
    CHECK(c.deck.sid_track == BJ_SID_HANDSHAKE);
}

/* --- screens -------------------------------------------------------------- */

static HubApp app;

static void key(int k)
{
    hub_ui_key(&app, k, 0);
    hub_ui_draw(&app);
}

/* On to the next thing to pick: a row of a list, or else a tile or an icon. */
static void next_pick(void)
{
    int list = app.screen == SCR_MISSION ? app.mission.view != MV_MENU
             : app.screen == SCR_TITLE || app.screen == SCR_CREATE ||
               app.screen == SCR_OPTIONS;

    key(list ? UI_DOWN : UI_RIGHT);
}

static int choose_quietly(const char *text)
{
    int i;

    for (i = 0; i < 40; ++i) {
        if (strstr(hub_ui_selected(&app), text)) {
            return 1;
        }
        next_pick();
    }
    return 0;
}

/* Out of a scene that has come up, by letting him off if it asks. */
static int keep_scenes;              /* this test wants to see them */

static void skip_scene(void)
{
    int i;

    for (i = 0; i < 9 && app.screen == SCR_SCENE; ++i) {
        int k;

        for (k = 0; k < CUT_GUARD; ++k) {
            hub_ui_tick(&app);
        }
        key(app.scene.asking ? UI_OK : UI_BACK);
    }
    CHECK(app.screen != SCR_SCENE);
    app.deaf = 0;
}

/* Move down to the row containing text and press OK. */
static int choose(const char *text)
{
    int i;

    for (i = 0; i < 40; ++i) {
        if (strstr(hub_ui_selected(&app), text)) {
            key(UI_OK);
            if (!keep_scenes) {
                skip_scene();
            }
            return 1;
        }
        next_pick();
    }
    printf("no row \"%s\" on screen %d\n", text, app.screen);
    return 0;
}

static void press(char ch)
{
    hub_ui_key(&app, UI_CHAR, ch);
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
        CHECK(app.screen == SCR_TRAIN);
        key(UI_BACK);
        CHECK(app.screen == SCR_TITLE);
        hub_ui_key(&app, UI_CHAR, '4');
        CHECK(app.screen == SCR_OPTIONS);
        key(UI_BACK);
        CHECK(app.screen == SCR_TITLE);
    }

    /* The mouse, on the C64 screen and then the PC one. */
    app.cursor[SCR_TITLE] = 0;
    hub_ui_hover(&app, 160, 133);
    CHECK(app.cursor[SCR_TITLE] == 1);
    app.title_style = TITLE_PC;
    hub_ui_hover(&app, 5, 5);
    CHECK(app.cursor[SCR_TITLE] == 1);
    hub_ui_click(&app, 160, 127);
    CHECK(app.screen == SCR_OPTIONS);

    /* Options stick. */
    CHECK(choose("DIFFICULTY"));
    CHECK(choose("SID TRACK"));              /* past the theme: NEON_DRIFT */
    CHECK(app.title_track == BJ_SID_NEON_DRIFT);
    CHECK(choose("SID TRACK"));
    CHECK(choose("SCANLINES"));
    CHECK(app.difficulty == DIFF_HARD && app.scanlines == SCAN_HEAVY);
    CHECK(app.title_track == BJ_SID_BLACK_ICE);
    hub_ui_init(&app, SAVE, 99);
    CHECK(app.difficulty == DIFF_HARD && app.scanlines == SCAN_HEAVY);
    CHECK(app.title_track == BJ_SID_BLACK_ICE);
    hub_ui_key(&app, UI_CHAR, '4');
    for (style = 0; style < BJ_SID_HANDSHAKE - BJ_SID_BLACK_ICE; ++style) {
        CHECK(choose("SID TRACK"));
    }
    CHECK(app.title_track == BJ_SID_HANDSHAKE);
    hub_ui_init(&app, SAVE, 99);
    CHECK(app.title_track == BJ_SID_HANDSHAKE);
    {
        /* A file from before it came: 5 was the theme. */
        static const unsigned old[4] = { DIFF_HARD, 5, SCAN_HEAVY, 0 };

        savefile_write_options(SAVE, old, 4);
        hub_ui_init(&app, SAVE, 99);
        CHECK(app.title_track == SID_TRACK_COBALT);
    }
    /* The volume: a file from before it gets what a new one starts with. It
     * stops at the quiet end, and comes round to that from the loud one. */
    CHECK(app.volume == VOLUME_DEF);
    hub_ui_key(&app, UI_CHAR, '4');
    CHECK(choose("VOLUME") && app.volume == VOLUME_DEF + 1);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    for (style = 0; style < 2 * VOLUME_MAX; ++style) {
        key(UI_LEFT);
    }
    CHECK(!app.volume && strstr(hub_ui_selected(&app), "OFF"));
    hub_ui_init(&app, SAVE, 99);
    CHECK(!app.volume);
    for (style = 0; style < 2 * VOLUME_MAX; ++style) {
        hub_ui_volume(&app, 1);
    }
    CHECK(app.volume == VOLUME_MAX);
    hub_ui_key(&app, UI_CHAR, '4');
    CHECK(choose("VOLUME") && !app.volume);
    remove(SAVE_CFG);
    hub_ui_init(&app, SAVE, 99);
}

static void test_screens(void)
{
    const char *p;

    remove(SAVE);
    remove(SAVE_CFG);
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
    key(UI_RIGHT);
    CHECK(app.skill == BJ_SKILL_LATENCY);
    key(UI_RIGHT);
    CHECK(app.skill == BJ_SKILL_BUFFER);
    key(UI_RIGHT);                              /* and round again */
    CHECK(app.skill == BJ_SKILL_CARRIER_STAB);
    key(UI_LEFT);
    CHECK(app.skill == BJ_SKILL_BUFFER);
    key(UI_DOWN);
    key(UI_RIGHT);
    CHECK(app.difficulty == DIFF_HARD);
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_PHONE && app.has_save);
    CHECK(!strcmp(app.c.netrunner.handle, "NEX"));
    CHECK(strstr(app.log[HUB_LOG - 1], "THEN RING A FIXER."));  /* all of it */
    CHECK(app.c.difficulty == DIFF_HARD);
    CHECK(saved_matches());

    /* Home is the phone. On day one only Vex picks up: the others brush a
     * rookie off, and offer nothing. */
    CHECK(choose_quietly("VEX") && choose_quietly("MAMA ZERA LEVEL 3"));
    CHECK(choose("MR. ZERO  LEVEL 4"));
    CHECK(app.screen == SCR_FIXER && !choose_quietly("KUROGANE"));
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    hub_ui_draw(&app);
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);
    press('m');
    press('j');                                  /* no job to show: ring Vex */
    CHECK(app.screen == SCR_PHONE && strstr(hub_ui_selected(&app), "VEX"));
    CHECK(!strcmp(app.log[HUB_LOG - 1], "NO JOB. CALL A FIXER."));
    press('j');                                  /* and it is said once */
    CHECK(app.screen == SCR_PHONE && strcmp(app.log[HUB_LOG - 2],
                                            app.log[HUB_LOG - 1]));
    key(UI_OK);
#ifdef CAM_SCENES
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_VEX_MEET);
    skip_scene();
#endif
    CHECK(app.screen == SCR_FIXER);
    key(UI_BACK);

    press('c');
    CHECK(choose("SLICK-RICK"));
    CHECK(app.screen == SCR_RICK);
    key(UI_OK);
    CHECK(app.c.squad[0].level);
    CHECK(saved_matches());
    key(UI_BACK);
    CHECK(app.screen == SCR_CREW);
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);

    CHECK(choose("VEX"));
    CHECK(app.screen == SCR_FIXER);
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    CHECK(choose("KUROGANE"));
    CHECK(app.screen == SCR_BRIEF);
    CHECK(strstr(hub_ui_selected(&app), "TAKE THE JOB"));
    key(UI_OK);
    CHECK(app.c.job.active);
    CHECK(app.screen == SCR_PREP);              /* straight on to the hack */
    CHECK(strstr(hub_ui_selected(&app), "PLANT THE BACKDOOR"));
    /* The tabs go to the shops and the crew; the job page does not. */
    CHECK(!choose_quietly("BUY GEAR") && !choose_quietly("CREW AND GEAR"));
    press('m');
    CHECK(app.screen == SCR_SHOPS);
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP);              /* still kitting up */
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);

    /* Debug keys do nothing unless the shell asks for them. */
    key(UI_DEBUG_CASH);
    CHECK(app.c.nuyen == CAM_START_NUYEN);
    app.debug = 1;
    key(UI_DEBUG_WIN);
    CHECK(!app.c.job.active && app.c.contracts_won == 1 && app.c.day == 2);
    CHECK(app.c.nuyen > CAM_START_NUYEN);
    key(UI_DEBUG_CASH);
    key(UI_DEBUG_CRED);
    key(UI_DEBUG_CRED);
    CHECK(app.c.cred >= 20 && app.c.trust[0] == 3 &&
          app.c.netrunner.level >= 2);

    /* Story: Vex's shows up, is taken and advances. With no job on, the JOB
     * tab is the way to whoever has one, and a story comes first. */
    press('c');
    press('j');
    CHECK(app.screen == SCR_PHONE && strstr(hub_ui_selected(&app), "*STORY"));
    CHECK(choose("*STORY"));
    CHECK(app.screen == SCR_FIXER);
    CHECK(choose("1/3 "));
    CHECK(app.screen == SCR_BRIEF);
    key(UI_OK);
    CHECK(app.c.job.story == 1 && app.c.story_active);
    key(UI_DEBUG_WIN);
    CHECK(app.c.story_part == 1 && app.c.story_done == 0);

    /* Market: buy, hand it to the first merc, sell the old one. */
    press('m');
    CHECK(app.screen == SCR_SHOPS);
    CHECK(choose("SHADOW-MARKET"));
    CHECK(choose("ARMOR"));
    CHECK(!strstr(hub_ui_selected(&app), "T1") && !choose_quietly("KEVLAR"));
    key(UI_BACK);
    CHECK(choose("WEAPONS"));
    CHECK(!choose_quietly("10MM PISTOL"));
    CHECK(choose("VIPER"));
    CHECK(app.c.stash[0] == PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT));
    key(UI_BACK);
    key(UI_BACK);
    CHECK(app.screen == SCR_SHOPS);
    hub_ui_key(&app, UI_CHAR, 'c');
    CHECK(choose("1 "));
    CHECK(app.screen == SCR_MERC);
    CHECK(choose("10MM PISTOL"));
    CHECK(app.screen == SCR_PICK);
    CHECK(choose("VIPER"));
    CHECK(app.screen == SCR_MERC);
    CHECK(app.c.squad[0].weapon == PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT));
    CHECK(app.c.stash[0] == CAM_STARTER_WEAPON);

    /* Dismissing takes two presses. */
    CHECK(choose("REPLACE THEM") && app.screen == SCR_REPLACE);
    CHECK(choose("JUST LET THEM GO"));
    CHECK(app.c.squad[0].level);
    key(UI_OK);
    CHECK(!app.c.squad[0].level && app.screen == SCR_CREW);

    /* Quit to the title and carry on from the file. */
    key(UI_BACK);
    CHECK(choose("SAVE AND QUIT"));
    CHECK(app.screen == SCR_TITLE);
    CHECK(app.has_save && app.save_act == 1);
    CHECK(choose("LOAD GAME"));
    CHECK(app.screen == SCR_PHONE && app.c.story_part == 1);

    /* A new game over a save asks twice. */
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.has_save);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_CREATE);
    key(UI_OK);
    skip_scene();
    CHECK(app.screen == SCR_PHONE && !strcmp(app.c.netrunner.handle, "ZERO"));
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
    press('c');
    CHECK(choose("SLICK-RICK"));
    for (i = 0; i < 4; ++i) {            /* as many as the van takes */
        key(UI_OK);
        key(UI_RIGHT);
    }
    press('p');
    CHECK(choose("VEX"));
    CHECK(choose("KUROGANE"));
    CHECK(choose("TAKE THE JOB"));
    CHECK(app.screen == SCR_PREP && !app.c.job.intel);
    CHECK(saved_matches());
}

/* From prep, out to the job: nothing to do at the curb. */
static void go_in(void)
{
    /* No rolling out without a backdoor: put a bare one in if need be. */
    if (!(app.c.job.intel & INTEL_DONE)) {
        CHECK(!choose_quietly("ROLL OUT"));
        app.c.job.intel = INTEL_DONE;
    }
    CHECK(choose("ROLL OUT"));
    CHECK(app.screen == SCR_MISSION && app.mission.m.phase == MIS_COMBAT);
    CHECK(app.mission.m.scout_bonus == app.c.job.edge);
    CHECK(app.mission.m.mapped != 0 ||
          !(app.c.job.intel & INTEL_MAPPED));
    CHECK(saved_matches());
}

/* Off the deck: the report, then back to prep. */
static void read_intel(void)
{
    CHECK(app.screen == SCR_INTEL && (app.c.job.intel & INTEL_DONE));
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    CHECK(saved_matches());
    CHECK(choose("PREP THE CREW"));
    CHECK(app.screen == SCR_PREP);
    CHECK(!choose_quietly("PLANT"));            /* one go at it */
}

/* Whatever the Sys-Op wants: a duel one time, and not the next. */
static void answered(void)
{
#ifdef MIS_GHOSTS
    static int often;

    if (mission_dared(&app.mission.m) &&
        app.mission.shown >= app.mission.m.events) {
        frames(40);
        CHECK(choose(++often & 1 ? "TAKE THE DUEL" : "TURN IT DOWN"));
    }
#endif
}

#ifdef MIS_POD
#define NO_ATTACK "NOTHING THIS"
#else
#define NO_ATTACK "NO ATTACK"
#endif

/* Start the clock if it stands still, whatever it is waiting for. */
static void run_clock(void)
{
#ifdef MIS_GHOSTS
    static int often;
    const MissionUi *u = &app.mission;

    if (u->paused && u->ask == ASK_WAITING) {
        CHECK(u->target == MIS_TGT_OP);
        CHECK(choose(++often % 3 && mission_can(&u->m, &app.c, DO_JOLT)
                     ? "JOLT" : NO_ATTACK));
        CHECK(!app.mission.paused);
        return;
    }
#endif
    if (app.mission.paused) {
        CHECK(choose("RUN THE CLOCK"));
    }
}

/* Sit in the van until the job is over, then settle and come home. */
static void sit_it_out(void)
{
    uint32_t won = app.c.contracts_won;
    uint16_t day = app.c.day;
    int i;

    frames(120);                     /* past any hammering of the button */
    for (i = 0; i < 200 && app.mission.view != MV_TALLY; ++i) {
        if (app.mission.m.phase == MIS_CLEARED) {
            CHECK(choose("PUSH ON"));
        } else if (app.mission.view == MV_DUEL) {
            /* Let the deck fight, or stand there and take it. */
            if (!du.running) {
                press('r');
            }
            if (app.mission.dv.card) {
                tap(BJ_IN_FIRE);
            }
            frames(3000);
        } else if (mission_duel_due(&app.mission.m)) {
            answered();
            frames(100);
        } else if (app.mission.m.phase == MIS_COMBAT) {
            run_clock();
            frames(400);
        } else {
            CHECK(choose("DEBRIEF"));
        }
    }
    CHECK(app.mission.view == MV_TALLY);
    CHECK(!app.c.job.active && app.c.day == day + 1);
    CHECK(app.c.contracts_won == won + app.mission.tally.won);
    CHECK(saved_matches());
    /* Enter reads the ledger through; left and right turn its pages. */
    app.mission.tally.hauls = 0;                  /* see below */
    CHECK(app.mission.page == 0);
    hub_ui_draw(&app);
    key(UI_OK);
    CHECK(app.mission.page == 1);
    hub_ui_draw(&app);
    key(UI_OK);
    CHECK(app.mission.page == 2);
    hub_ui_draw(&app);
    /* A level gained adds a page of faces. */
    app.mission.tally.levelled = 0;
    app.mission.tally.driver_up = 0;
    key(UI_LEFT);
    key(UI_RIGHT);
    CHECK(strstr(hub_ui_selected(&app), "DEAD DROP") != 0);
    key(UI_RIGHT);
    CHECK(app.mission.page == 0);
    app.mission.tally.levelled = 1 | 2;
    key(UI_LEFT);
    CHECK(app.mission.page == 3);
    hub_ui_draw(&app);
    CHECK(strstr(hub_ui_selected(&app), "DEAD DROP") != 0);
    key(UI_RIGHT);
    CHECK(app.mission.page == 0);
    key(UI_LEFT);
    CHECK(app.mission.page == 3 && app.screen == SCR_MISSION);
    /* Something out of hiding gets a page of its own, before the crew. */
    CHECK(mission_ui_pages(&app.mission.tally) == 4);
    app.mission.tally.hauls = 2;
    app.mission.tally.haul[0].kind = HAUL_CASH;
    app.mission.tally.haul[0].cash = 250;
    app.mission.tally.haul[1].kind = HAUL_GEAR;
    app.mission.tally.haul[1].item = CAM_STARTER_WEAPON;
    CHECK(mission_ui_pages(&app.mission.tally) == 5);
    CHECK(mission_ui_page_kind(&app.mission.tally, 2) == PAGE_FINDS);
    CHECK(mission_ui_page_kind(&app.mission.tally, 3) == PAGE_CREW);
    app.mission.page = 2;
    hub_ui_draw(&app);
    CHECK(choose("BACK TO THE DEAD DROP"));
    CHECK(app.screen == SCR_PHONE);
}

/* The clock, the targets, the pages and an upload. */
static void test_the_hud(void)
{
    MissionUi *u = &app.mission;
    uint8_t first, ram;
    int x, y, i, n, step;

    roll_out(14);
    app.c.deck.roms |= (1u << ROM_IFF_FLIP) | (1u << ROM_OPTIC_GLITCH) |
                       (1u << ROM_SERVO_LOCK);
    go_in();
    CHECK(u->m.phase == MIS_COMBAT && u->paused && u->tab == UI_MODE_CAM);
    frames(600);
    CHECK(u->m.turn == 0);                       /* a room opens paused */

    /* Up and down walk the targets; a click picks one too. */
    first = u->target;
    CHECK(first != MIS_NONE);
    key(UI_DOWN);
    CHECK(u->target != first);
    key(UI_UP);
    CHECK(u->target == first);
    key(UI_DOWN);
    mission_ui_spot(u, first < MIS_FOES ? (uint8_t)(WHO_FOE + first)
                                     : WHO_TURRET, &x, &y);
    hub_ui_click(&app, PANE_X + x, PANE_Y + y);
    CHECK(u->target == first);

    /* An upload takes its RAM at once and lands as the clock runs. */
    ram = u->m.ram;
    CHECK(choose("SERVO_LOCK") || choose("OPTIC_GLITCH"));
    CHECK(u->m.ram < ram && u->m.turn == 0);

    press('p');
    frames(mission_ui_turn_frames(u) + 2);
    CHECK(u->m.turn == 1);
    press('p');
    frames(600);
    CHECK(u->m.turn == 1);

    press('+');
    CHECK(u->speed == 2);
    press('-');
    press('-');
    press('-');
    CHECK(u->speed == 0);
    press('+');

    /* The other pages hold the clock. */
    press('p');
    press('m');
    CHECK(u->tab == UI_MODE_MAP);
    frames(600);
    CHECK(u->m.turn == 1);
    press('2');
    CHECK(u->tab == UI_MODE_DOSSIER && u->slot == 2);
    frames(1);
    press('e');
    CHECK(u->slot == SLOT_TARGET);
    frames(1);
    press('h');                                  /* the hacks are on the cam */
    frames(1);
    CHECK(u->tab == UI_MODE_CAM);
    for (i = 0; i <= UI_SLOT_DRV; ++i) {         /* all six, by their badge */
        mission_ui_strip_at(i, &x, &y);
        hub_ui_click(&app, x + 20, y + 8);
        CHECK(u->tab == UI_MODE_DOSSIER && u->slot == i);
    }
    press('v');

    /* The map and the crew are icons as well, a row down. */
    CHECK(choose("MAP, CREW"));
    CHECK(u->more);
    hub_ui_draw(&app);
    CHECK(choose("SITE MAP"));
    CHECK(u->tab == UI_MODE_MAP);
    hub_ui_draw(&app);
    key(UI_OK);
    CHECK(u->tab == UI_MODE_CAM && !u->more);
    CHECK(choose("MAP, CREW"));
    CHECK(choose("THE CREW"));
    CHECK(u->tab == UI_MODE_DOSSIER);
    key(UI_BACK);
    CHECK(choose("MAP, CREW"));
    i = u->paused;
    key(UI_BACK);
    CHECK(!u->more && u->paused == i);
    CHECK(strstr(hub_ui_selected(&app), "MAP, CREW"));

    /* The clock, up in the corner, and an icon with the mouse. */
    hub_ui_click(&app, 240, 12);
    CHECK(u->paused != i);
    hub_ui_click(&app, 240, 12);
    hub_ui_selected(&app);
    n = mission_ui_keys(u, &step);
    hub_ui_click(&app, PANE_X + (n - 1) * step + 4,
                 PANE_Y + MU_KEYS_Y + 6);
    CHECK(u->more);
    key(UI_BACK);

    /* Pulling out takes two presses. */
    if (u->m.phase == MIS_COMBAT) {
        CHECK(choose("MAP, CREW"));
        CHECK(choose("PULL THEM OUT"));
        CHECK(u->m.phase == MIS_COMBAT);
        key(UI_OK);
        CHECK(u->m.phase == MIS_LOST);
    }
    sit_it_out();
}

/* Nobody left that the crew could do anything to. */
static int crew_idle(const Mission *m)
{
#ifdef MIS_POD
    if (m->sysop && mission_pod_open(m, &app.c)) {
        return 0;
    }
#endif
    return mission_room_quiet(m);
}

/* Until it is somebody's turn again, or the fight is over. */
static void told(void)
{
    MissionUi *u = &app.mission;
    int i;

    for (i = 0; i < 6000 && u->m.phase == MIS_COMBAT &&
                !mission_duel_due(&u->m) &&
                (mission_ui_playing(u) ||
                 (crew_idle(&u->m) && !(u->deck && u->m.sysop)));
         ++i) {
        frames(1);
    }
    CHECK(i < 6000);
    frames(1);
}

static void click_cell(int cell)
{
    hub_ui_click(&app, PANE_X + SCENE_CELL_X(cell),
                 PANE_Y + SCENE_CELL_Y(cell));
}

/* Taking the crew over: the menus, the cam, and handing it back. */
static void test_the_orders(void)
{
    MissionUi *u = &app.mission;
    int i, x, y, turn, hp, n;
    uint8_t seat, from, spot;

    remove(SAVE_CFG);
    roll_out(14);
    app.c.deck.roms |= (1u << ROM_OPTIC_GLITCH) | (1u << ROM_SERVO_LOCK);
    app.c.items[ITEM_FRAG] = app.c.items[ITEM_EMP] = 2;
    go_in();
    CHECK(!u->lead && u->m.phase == MIS_COMBAT);     /* on auto to begin with */
    CHECK(choose("GIVE THE ORDERS"));
    CHECK(u->lead && app.lead && mission_ui_leading(u));
    CHECK(strstr(hub_ui_selected(&app), "SHOOT") ||
          strstr(hub_ui_selected(&app), "MOVE"));

    /* no clock */
    frames(3000);
    CHECK(u->m.turn == 0 && !u->m.open);
    press('p');
    frames(1000);
    CHECK(u->m.turn == 0);

    /* up and down: the crew. A click on one of them, and on the deck, too */
    seat = u->seat;
    key(UI_DOWN);
    CHECK(u->seat != seat && !u->deck);
    key(UI_UP);
    CHECK(u->seat == seat);
    key(UI_DOWN);
    mission_ui_strip_at(1 + seat, &x, &y);
    hub_ui_click(&app, x + 20, y + 8);
    CHECK(u->seat == seat && u->tab == UI_MODE_CAM);
    hub_ui_click(&app, 20, MU_STRIP_Y + 8);
    CHECK(u->deck && u->seat == seat);
    hub_ui_draw(&app);
    key(UI_BACK);
    CHECK(!u->deck && u->seat == seat);
    CHECK(strstr(hub_ui_selected(&app), "YOUR DECK"));

    /* a hack from there lands before anybody moves */
    key(UI_OK);
    n = u->m.ram;
    CHECK(choose("SERVO_LOCK") || choose("OPTIC_GLITCH"));
    CHECK(u->m.ram < n && strstr(hub_ui_selected(&app), "BACK"));
    key(UI_OK);

    /* moving, with a change of mind first */
    CHECK(choose("MOVE"));
    CHECK(u->m.open && u->m.turn == 1 && !u->m.up[0].action);
    told();
    CHECK(u->pick == PICK_MOVE && u->lit[u->spot]);
    hub_ui_draw(&app);
    key(UI_BACK);
    CHECK(!u->pick && !u->m.moved);
    CHECK(choose("MOVE"));
    from = u->m.at[u->seat];
    spot = u->spot;
    for (i = 0; i < 40 && u->spot == from; ++i) {
        key(i % 3 ? UI_RIGHT : UI_DOWN);
    }
    for (i = 0; i < 40; ++i) {                   /* never off the lit ones */
        key(UI_UP + i * 7 % 4);
        CHECK(u->lit[u->spot]);
    }
    (void)spot;
    for (i = 0; i < FIELD_CELLS && (!u->lit[i] || i == from); ++i) {
    }
    CHECK(i < FIELD_CELLS);
    if (u->spot != i) {
        click_cell(i);
        CHECK(u->spot == i && !u->m.moved);      /* once to pick it */
    }
    click_cell(i);
    CHECK(u->m.at[seat] == i && u->m.moved == 1 << seat);
    told();
    CHECK(u->seat == seat);                      /* and still their turn */
    CHECK(!choose_quietly("MOVE HERE"));

    /* one of them after another, and then the others */
    turn = u->m.turn;
    CHECK(choose("KEEP DOWN"));
    told();
    CHECK(u->seat != seat && u->m.acted == 1 << seat);
    for (i = 0; i < CAM_SQUAD_MAX && u->m.turn == turn && u->m.open; ++i) {
        CHECK(choose("LET THEM DECIDE"));
        hub_ui_draw(&app);
        told();
        hub_ui_draw(&app);
    }
    CHECK(u->m.turn == turn && !u->m.open);

    /* shooting, at whoever is clicked on */
    if (u->m.phase == MIS_COMBAT) {
        for (i = 0; i < MIS_FOES; ++i) {
            u->m.foe[i].hp = u->foe_hp[i] = i ? 0 : 200;
        }
        u->m.foe[0].max_hp = 200;
        u->m.turret_hp = u->turret_hp = 0;
        memset(u->m.ground, 0, sizeof u->m.ground);
        u->m.at[MIS_BODY_FOE] = u->at[MIS_BODY_FOE] = FIELD_CELL(7, 1);
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            u->m.at[i] = u->at[i] = FIELD_CELL(3, i + 1);
        }
        frames(200);
        mission_ui_spot(u, WHO_FOE, &x, &y);
        hub_ui_click(&app, PANE_X + x, PANE_Y + y);
        CHECK(u->pick == PICK_SHOT && u->target == 0);
        hub_ui_draw(&app);
        CHECK(strstr(hub_ui_selected(&app), "FIRE"));
        hub_ui_click(&app, PANE_X + x, PANE_Y + y);
        CHECK(!u->pick && u->m.acted);
        CHECK(strstr(hub_ui_selected(&app), "SKIP"));
        key(UI_OK);
        frames(20);
        CHECK(!mission_ui_playing(u));

        /* a throw: snapped to them, moved, swapped, and with one of ours
         * too close it wants telling twice */
        CHECK(choose("THROW"));
        CHECK(u->pick == PICK_FRAG || u->pick == PICK_EMP);
        if (u->pick == PICK_EMP) {
            key(UI_NEXT_TAB);
        }
        CHECK(u->pick == PICK_FRAG);
        mission_ui_commands(u, &app.c);
        CHECK(u->hurt == 1u << MIS_BODY_FOE);
        CHECK(u->hurt == mission_caught(&u->m, &app.c, ORD_FRAG, u->spot));
        hub_ui_draw(&app);
        key(UI_NEXT_TAB);
        CHECK(u->pick == PICK_EMP);
        key(UI_NEXT_TAB);
        n = app.c.items[ITEM_FRAG] + u->m.frags;
        u->spot = u->m.at[u->seat];
        mission_ui_commands(u, &app.c);
        CHECK(u->hurt & (1u << u->seat));
        hub_ui_draw(&app);
        key(UI_OK);
        CHECK(app.c.items[ITEM_FRAG] + u->m.frags == n && u->confirm);
        hub_ui_draw(&app);
        key(UI_RIGHT);
        CHECK(!u->confirm);
        u->spot = FIELD_CELL(7, 1);
        hp = u->m.foe[0].hp;
        key(UI_OK);
        CHECK(app.c.items[ITEM_FRAG] + u->m.frags == n - 1 &&
              u->m.foe[0].hp < hp);
        CHECK(u->foe_hp[0] == hp);               /* not seen yet */
        frames(2);
        hub_ui_draw(&app);
        told();
        CHECK(u->foe_hp[0] < hp);
    }

    /* another page holds everything */
    press('m');
    turn = u->m.turn;
    frames(2000);
    CHECK(u->m.turn == turn);
    press('v');

    /* back to auto in the middle of a turn: the rest look after themselves */
    press('o');
    CHECK(!u->lead && !u->m.open && !app.lead);
    CHECK(!u->paused);
    turn = u->m.turn;
    frames(1500);
    CHECK(u->m.turn > turn || u->m.phase != MIS_COMBAT);
    if (u->m.phase == MIS_COMBAT) {
        press('p');
    }
    sit_it_out();

    /* It stays as they left it, for the next job and the next evening. */
    roll_out(15);
    app.lead = 1;
    go_in();
    CHECK(u->lead && mission_ui_leading(u));
    press('o');
    press('o');
    CHECK(app.lead);
    app.lead = 0;
}

static void round_out(void);

/* Whole jobs with the orders given through the menus: whatever is on top, or
 * something from further down. */
static void test_leading(void)
{
    MissionUi *u = &app.mission;
    int job, i, guard, won = 0, seen[CMD_COUNT];
    uint16_t dice = 77;

    memset(seen, 0, sizeof seen);
    for (job = 0; job < 20; ++job) {
        roll_out((uint16_t)(40 + job));
        app.lead = 1;
        app.c.items[ITEM_FRAG] = app.c.items[ITEM_EMP] = 3;
        go_in();
#ifdef MIS_GHOSTS
        if (job % 3) {                           /* and somebody in there */
            u->m.sysop = (uint8_t)(1 + job % DS_COUNT);
        }
#endif
        for (guard = 0; guard < 6000 && (u->m.phase == MIS_COMBAT ||
                                         u->m.phase == MIS_CLEARED); ++guard) {
#ifdef MIS_GHOSTS
            if (u->view == MV_DUEL) {
                frames(3);
                tap(BJ_IN_FIRE);
                du.f[guard & 1].hp = 1;
                if (!du.running) {
                    press('r');
                }
                round_out();
            }
            if (mission_duel_due(&u->m)) {
                answered();
                frames(100);
                continue;
            }
#else
            if (mission_duel_due(&u->m) || u->view == MV_DUEL) {
                u->m.sysop = 0;                 /* not what is being tried */
                u->view = MV_MENU;
            }
#endif
            if (u->m.phase == MIS_CLEARED) {
                frames(40);
                CHECK(choose("PUSH ON"));
                CHECK(mission_ui_leading(u) || mission_duel_due(&u->m));
                continue;
            }
            told();
            if (u->m.phase != MIS_COMBAT || mission_duel_due(&u->m)) {
                continue;
            }
            hub_ui_draw(&app);
            CHECK(u->count && u->cursor < u->count);
            for (i = 0; i < u->count; ++i) {
                CHECK(strlen(u->label[i]) < MU_COLS);
            }
            dice = (uint16_t)(dice * 25173u + 13849u);
            for (i = (dice >> 8) % 4; i > 0; --i) {
                key(dice >> i & 1 ? UI_RIGHT : dice >> (i + 4) & 1 ? UI_UP
                                                              : UI_DOWN);
            }
            hub_ui_selected(&app);
            if (u->chosen == DO_ABORT || u->chosen == CMD_LEAD) {
                key(UI_LEFT);
                continue;
            }
            ++seen[u->chosen];
            if (u->pick && (u->dim[u->cursor] || (dice >> 4) % 8 == 0)) {
                ++seen[CMD_BACK];               /* somewhere useless */
                key(UI_BACK);
                CHECK(!u->pick);
                continue;
            }
            key(UI_OK);
        }
        CHECK(guard < 6000);
        won += u->m.phase == MIS_WON;
        app.lead = app.mission.lead = 0;
        sit_it_out();
    }
    CHECK(won > 0);
    CHECK(seen[CMD_SHOOT] && seen[CMD_MOVE] && seen[CMD_THROW] &&
          seen[CMD_DOWN] && seen[CMD_DECIDE] && seen[CMD_DECK] &&
          seen[CMD_DO] && seen[CMD_BACK]);
#ifdef MIS_GHOSTS
    CHECK(seen[DO_JOLT] && seen[DO_SNARE] && seen[CMD_HAUNT]);
#endif
#ifdef MIS_POD
    CHECK(seen[DO_MELT]);                /* DO_COUNTER: see test_gear() */
#endif
}

/* The stick is live. */
static void x_walks(void)
{
    int from = du.f[DU_YOU].x;

    app.pad_held = BJ_IN_RIGHT;
    frames(10);
    app.pad_held = 0;
    CHECK(du.f[DU_YOU].x > from);
}

/* Until this round is over, one way or the other. */
static void round_out(void)
{
    int i;

    for (i = 0; i < 4000 && app.mission.view == MV_DUEL; ++i) {
        frames(1);
    }
    CHECK(app.mission.view == MV_MENU);
}

#ifdef MIS_GHOSTS
/* A Sys-Op in the room they are in, in no hurry for a duel. */
static void haunt_room(uint8_t style)
{
    MissionUi *u = &app.mission;

    u->m.sysop = (uint8_t)(1 + style);
    u->haunt[GHOST_OP] = u->m.haunt[GHOST_OP];
    u->signal[GHOST_OP] = u->m.signal[GHOST_OP];
    u->m.op_wait = 200;
    u->m.ram = u->m.ram_max = 60;
    u->target = MIS_TGT_OP;
#ifdef MIS_POD
    u->podded = 1;
#endif
}

/* The crew in hand, or on its own. */
static void in_hand(uint8_t on)
{
    if (app.mission.lead != on) {
        press('o');
    }
}

static void nobody_falls(void)
{
    int i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        app.c.squad[i].hp = app.c.squad[i].level ? 200 : 0;
    }
    for (i = 0; i < MIS_FOES; ++i) {
        if (app.mission.m.foe[i].hp) {
            app.mission.m.foe[i].hp = app.mission.m.foe[i].max_hp = 250;
        }
    }
}

#ifdef MIS_POD
/* The pod, through the menus: too tough, melted, in the sights, and broken by
 * the crew once the guards are down. */
static void test_pod(void)
{
    MissionUi *u = &app.mission;
    int i, was;

    roll_out(27);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        while (campaign_specialty(app.c.squad[i].name) == SPEC_BREACHER) {
            ++app.c.squad[i].name[0];
        }
    }
    go_in();
    in_hand(1);
    haunt_room(DS_STROBE);
    nobody_falls();
    told();
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        CHECK(!mission_ui_can_hit(u, &app.c, MIS_TGT_POD));
        key(UI_DOWN);
    }

    /* One thing: it melts the pod, and it is the crew's turn. */
    u->m.haunt[GHOST_YOU] = FIELD_CELL(4, 2);
    press('h');
    u->target = MIS_TGT_OP;
    CHECK(choose("MELT 5MU"));
    CHECK(u->m.melted == 1 && !u->deck);
    told();
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    press('h');
    CHECK(choose_quietly("MELT: DONE THIS TURN") && u->dim[u->cursor]);
    CHECK(choose_quietly("JOLT: DONE THIS TURN") && u->dim[u->cursor]);
    key(UI_BACK);

    /* All the way, and nobody else left: everybody gets to shoot at it. */
    u->m.melted = MIS_MELT;
    memset(u->m.ground, 0, sizeof u->m.ground);
    memset(u->m.foe, 0, sizeof u->m.foe);
    u->m.turret_hp = 0;
    u->m.op_calls = 0;
    was = u->m.signal[GHOST_OP];
    u->m.held[GHOST_OP] = 200;
    for (i = 0; i < 400 && u->m.phase == MIS_COMBAT; ++i) {
        u->m.held[GHOST_YOU] = 2;
        told();
        if (u->m.phase != MIS_COMBAT) {
            break;
        }
        CHECK(mission_ui_leading(u) && !u->deck);
        if (choose_quietly("SHOOT  ") && !u->dim[u->cursor]) {
            CHECK(choose("SHOOT  "));
            told();
            if (u->pick == PICK_SHOT) {
                CHECK(u->target == MIS_TGT_POD);
                CHECK(strstr(hub_ui_selected(&app), "SIGNAL") != 0);
                hub_ui_draw(&app);
                CHECK(!hub_ui_clipped(&app));
                key(UI_OK);
            }
        } else {
            CHECK(choose("LET THEM DECIDE"));
        }
    }
    CHECK(was && !u->m.sysop && u->m.phase == MIS_CLEARED);
    frames(200);
    CHECK(!u->signal[GHOST_OP] && u->podded);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    in_hand(0);
    sit_it_out();
}
#endif

#ifdef MIS_POD
/* What each of them has in the room, as it is on the screen with the crew in
 * hand, and the answer to it. */
static void test_gear(void)
{
    MissionUi *u = &app.mission;
    static const uint8_t who[] = {
        DS_AUDITOR, DS_HIVE, DS_BULWARK, DS_STROBE, DS_ARCHITECT
    };
    int i, pass;

    for (pass = 0; pass < 5; ++pass) {
        uint8_t gear = mission_gear((uint8_t)(1 + who[pass]));
        char what[16];

        snprintf(what, sizeof what, "%s 5MU", OP_GEAR[gear].verb);

        roll_out(29);
        go_in();
        in_hand(1);
        haunt_room(who[pass]);
        nobody_falls();
        told();
        u->target = MIS_TGT_OP;
        press('h');
        CHECK(!choose_quietly(what));            /* nothing there yet */
        key(UI_BACK);
        memset(u->m.foe, 0, sizeof u->m.foe);
        u->m.foe[0].hp = u->m.foe[0].max_hp = 200;
        u->m.foe[0].frozen = 200;
        u->m.held[GHOST_OP] = 0;
        u->m.op_tired = 0;
        u->m.op_calls = 2;
        u->m.gear_wait = 1;
        for (i = 0; i < 40 && !mission_gear_up(&u->m); ++i) {
            CHECK(choose("KEEP DOWN"));
            told();
        }
        told();                                  /* and what came of it */
        CHECK(pass == 4 || mission_gear_up(&u->m) == gear);
        CHECK(pass || (u->gas == u->m.gas && u->gas_at == u->m.gas_at));
        CHECK(!u->lights == !u->m.lights);
        CHECK(u->shield[0] == u->m.foe[0].shield);
        if (pass == 4) {                         /* more than one of them */
            u->m.gas = u->gas = 2;
            u->m.gas_at = u->gas_at = u->m.at[0];
            u->m.lights = u->lights = 2;
            CHECK(mission_gear_up(&u->m) == GEAR_ALL);
        }
        if (pass == 2) {                         /* on the card, and shot at */
            u->target = 0;
            hub_ui_draw(&app);
            CHECK(!hub_ui_clipped(&app));
        }
        hub_ui_draw(&app);
        CHECK(!hub_ui_clipped(&app));
        if (pass == 0 || pass == 3) {            /* where not to stand */
            CHECK(choose("MOVE"));
            CHECK(u->pick == PICK_MOVE);
            for (i = 0; i < 4; ++i) {
                u->spot = (uint8_t)((pass ? 2 : u->m.gas_at) + i);
                hub_ui_draw(&app);
                CHECK(!hub_ui_clipped(&app));
            }
            key(UI_BACK);
        }
        u->target = MIS_TGT_OP;
        u->m.spent = u->m.held[GHOST_YOU] = 0;
        press('h');
        CHECK(choose_quietly(what) && !u->dim[u->cursor]);
        hub_ui_draw(&app);
        CHECK(!hub_ui_clipped(&app));
        CHECK(choose(what) && !u->deck);
        told();
        CHECK(!mission_gear_up(&u->m) && !u->gas && !u->lights);
        CHECK(!u->shield[0] && !u->shield[1]);
        CHECK(!u->foe_hp[MIS_GUARDS] && !u->foe_hp[MIS_GUARDS + 1]);
        hub_ui_draw(&app);
        CHECK(!hub_ui_clipped(&app));
        in_hand(0);
        sit_it_out();
    }
}
#endif

/* The Sys-Op as a ghost: the attacks with the clock and with the crew in
 * hand, a duel of your own and one of theirs, and what follows a win and a
 * loss. */
static void test_sysop(void)
{
    MissionUi *u = &app.mission;
    int i, was;

    roll_out(23);
    app.c.deck.autorun_tier = 3;
    go_in();
    in_hand(0);
    CHECK(u->signal[GHOST_YOU] == u->m.signal_max[GHOST_YOU] &&
          !u->signal[GHOST_OP]);
    haunt_room(DS_STROBE);
    CHECK(!mission_duel_due(&u->m) && u->paused);
    CHECK(choose_quietly("JOLT"));
    CHECK(!hub_ui_clipped(&app));
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));

    /* They are one more target to go through, and can be pointed at. */
    for (i = 0; i < 8; ++i) {
        key(UI_DOWN);
        if (u->target == MIS_TGT_OP) {
            break;
        }
    }
    CHECK(i > 0 && i < 8);
    key(UI_DOWN);
    CHECK(u->target != MIS_TGT_OP);
    frames(80);
    hub_ui_click(&app, PANE_X + u->gx[GHOST_OP], PANE_Y + u->gy[GHOST_OP]);
    CHECK(u->target == MIS_TGT_OP);

    /* With the clock it waits for the turn; a second press takes it back. */
    nobody_falls();
    u->m.haunt[GHOST_YOU] = FIELD_CELL(5, 2);
    was = u->m.signal[GHOST_OP];
    CHECK(choose("JOLT") && u->order == DO_JOLT);
    CHECK(choose("JOLT") && u->order == DO_WATCH);
    CHECK(choose("JOLT"));
    press('p');
    frames(260);
    CHECK(u->m.signal[GHOST_OP] < was && u->order == DO_WATCH);

    /* The clock stops for your ghost's turn, for as long as it takes, and goes
     * on with the attack, back at who was in the sights before. */
    in_hand(1);
    in_hand(0);
    nobody_falls();
    u->m.foe[0].hp = u->m.foe[0].max_hp = u->foe_hp[0] = 250;
    u->target = 0;
    u->m.held[GHOST_OP] = 3;
    u->m.held[GHOST_YOU] = u->m.spent = 0;
    u->m.haunt[GHOST_YOU] = FIELD_CELL(5, 2);
    u->m.haunt[GHOST_OP] = FIELD_CELL(7, 2);
    u->m.ram = 60;
    u->paused = 0;
    told();
    frames(300);
    CHECK(u->paused && u->ask == ASK_WAITING && u->target == MIS_TGT_OP);
    was = u->m.total_turns;
    frames(900);
    CHECK(u->m.total_turns == was);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    CHECK(choose_quietly("JOLT") && !u->dim[u->cursor]);
    was = u->m.signal[GHOST_OP];
    CHECK(choose("JOLT") && !u->paused);
    frames(3);
    CHECK(u->m.signal[GHOST_OP] < was && u->order == DO_WATCH);
    CHECK(u->target == 0 && u->ask == ASK_NOT_YET);
    /* Or without one; and it does not ask when there is nothing to be done. */
    u->m.held[GHOST_OP] = 3;
    nobody_falls();
    frames(300);
    CHECK(u->paused && u->ask == ASK_WAITING);
    was = u->m.total_turns;
    CHECK(choose(NO_ATTACK) && !u->paused);
    frames(3);
    CHECK(u->m.total_turns == was + 1 && u->ask == ASK_NOT_YET);
    u->m.held[GHOST_OP] = 9;
    u->m.held[GHOST_YOU] = 9;
    frames(700);
    CHECK(!u->paused && u->m.total_turns > was + 1);

    /* They want a duel. The room waits for as long as it takes. */
    for (i = 0; i < 40 && !mission_dared(&u->m); ++i) {
        run_clock();
        nobody_falls();
        u->m.held[GHOST_OP] = u->m.held[GHOST_YOU] = 0;
        u->m.op_wait = 0;
        u->m.signal[GHOST_YOU] = u->m.signal_max[GHOST_YOU];
        u->m.signal[GHOST_OP] = u->m.signal_max[GHOST_OP];
        frames(200);
    }
    CHECK(mission_dared(&u->m));
    frames(900);
    CHECK(mission_dared(&u->m) && u->view == MV_MENU);
    CHECK(!hub_ui_clipped(&app));
    was = u->m.signal[GHOST_YOU];
    CHECK(choose("TURN IT DOWN"));
    CHECK(!mission_dared(&u->m) && u->m.signal[GHOST_YOU] < was &&
          u->m.signal[GHOST_YOU] >= was - was / 6);
    u->m.op_wait = 200;
    frames(120);
    CHECK(u->view == MV_MENU);

    /* The crew in hand: the ghost acts at once, and can be moved about. */
    in_hand(1);
    told();
    nobody_falls();
    u->m.held[GHOST_YOU] = u->m.spent = 0;
    u->m.drift = MIS_DRIFT;
    u->m.haunt[GHOST_YOU] = u->haunt[GHOST_YOU] = FIELD_CELL(4, 2);
    u->m.haunt[GHOST_OP] = u->haunt[GHOST_OP] = FIELD_CELL(7, 2);
    press('h');
    CHECK(choose("MOVE YOUR GHOST") && u->pick == PICK_GHOST);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    key(UI_RIGHT);
    key(UI_OK);
    CHECK(!u->pick && u->m.haunt[GHOST_YOU] == FIELD_CELL(5, 2) &&
          u->m.drift == MIS_DRIFT - 1);
    was = u->m.signal[GHOST_OP];
    for (i = 0; i < 8 && u->target != MIS_TGT_OP; ++i) {
        key(UI_DOWN);
    }
    CHECK(choose("JOLT"));
    CHECK(u->m.signal[GHOST_OP] < was);
    for (i = 0; i < 40 && mission_ui_playing(u); ++i) {
        frames(1);
        CHECK(!hub_ui_clipped(&app));
    }
    told();
    CHECK(!choose_quietly("JOLT 4") && !u->m.open);

    /* A duel of your own is on at once. */
    u->m.signal[GHOST_OP] = u->m.signal_max[GHOST_OP];
    u->m.spent = 0;
    if (!u->deck) {                              /* it went back to the crew */
        press('h');
        u->target = MIS_TGT_OP;
    }
    CHECK(choose("DUEL"));
    CHECK(u->view == MV_DUEL && u->dv.card && u->dv.lone == DV_LONE);
    CHECK(mission_ui_hacking(u));
    frames(600);
    CHECK(u->dv.card && !du.ticks);              /* time to read the moves */
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));

    /* On hold from here, and back. */
    key(UI_BACK);
    CHECK(u->dv.halt == 1);
    hub_ui_draw(&app);
    tap(BJ_IN_FIRE);
    CHECK(!u->dv.halt && u->dv.card);
    tap(BJ_IN_FIRE);
    CHECK(!u->dv.card && !du.running);
    frames(80);
    CHECK(!du.intro);
    x_walks();
    key(UI_BACK);
    i = du.ticks;
    frames(300);
    CHECK(du.ticks == i);                        /* it really is on hold */
    key(UI_BACK);

    /* The deck takes over, and hands back at a touch. */
    press('r');
    CHECK(du.running && u->dv.autorun);
    frames(30);
    tap(BJ_IN_LEFT);
    CHECK(!du.running && !u->dv.autorun);
    hub_ui_click(&app, PANE_X + 100, PANE_Y + 146);
    CHECK(du.running);
    du.f[DU_SYSOP].hp = 1;                       /* as good as won */
    round_out();
    CHECK(u->m.rounds_won + u->m.rounds_lost == 1);
    CHECK(u->m.phase == MIS_COMBAT);
    key(UI_OK);                                  /* still hammering it */
    CHECK(u->m.phase == MIS_COMBAT);

    /* Another to finish it: the room is still to do. */
    told();
    nobody_falls();
    u->m.spent = u->m.held[GHOST_YOU] = 0;
    u->m.drift = MIS_DRIFT;
    u->m.signal[GHOST_OP] = 2;
    u->m.haunt[GHOST_YOU] = u->m.haunt[GHOST_OP];
    CHECK(mission_dare(&u->m, &app.c));
    CHECK(choose("FACE THE SYS-OP"));
    CHECK(u->view == MV_DUEL && !u->dv.card && u->dv.lone & DV_ENDS);
    CHECK(du.running);                           /* it keeps the controls */
    for (i = 0; i < 4000 && !du.outro; ++i) {
        du.f[DU_SYSOP].hp = du.f[DU_SYSOP].hp ? 1 : 0;
        du.f[DU_YOU].hp = du.cfg.hp[DU_YOU];
        frames(1);
    }
    round_out();
    CHECK(u->m.rounds_won && !u->m.sysop && u->m.phase == MIS_COMBAT);
    frames(200);
    CHECK(!u->signal[GHOST_OP]);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    in_hand(0);
    sit_it_out();

    /* With only the ghosts left in there, and a crew that can do nothing to
     * the pod, it is your move and then theirs. */
    roll_out(26);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        while (campaign_specialty(app.c.squad[i].name) == SPEC_BREACHER) {
            ++app.c.squad[i].name[0];
        }
    }
    app.c.items[ITEM_FRAG] = app.c.items[ITEM_EMP] = 0;
    go_in();
    in_hand(1);
    haunt_room(DS_STROBE);            /* one with nothing to send out */
    memset(u->m.foe, 0, sizeof u->m.foe);
    u->m.turret_hp = 0;
    frames(30);
    CHECK(u->deck && u->target == MIS_TGT_OP);
    i = u->m.total_turns;
    frames(600);
    CHECK(u->m.total_turns == i);
    CHECK(choose("LET THE TURN GO BY") && u->m.total_turns == i + 1);
    for (i = 0; i < 400 && u->m.phase == MIS_COMBAT; ++i) {
        u->m.signal[GHOST_YOU] = u->m.signal_max[GHOST_YOU];
        u->m.ram = 60;
        frames(100);
        if (mission_dared(&u->m)) {
            answered();
        } else if (u->view == MV_DUEL) {
            frames(3);
            tap(BJ_IN_FIRE);
            du.f[DU_SYSOP].hp = 1;
            if (!du.running) {
                press('r');
            }
            round_out();
        } else if (!mission_ui_playing(u) && u->m.phase == MIS_COMBAT) {
            CHECK(choose(choose_quietly("JOLT 4") ? "JOLT"
                                                  : "LET THE TURN GO BY"));
        }
    }
    CHECK(!u->m.sysop && u->m.phase == MIS_CLEARED);
    in_hand(0);
    sit_it_out();

    /* Nothing left of yours: locked out, and the crew fights on. */
    roll_out(24);
    go_in();
    in_hand(0);
    haunt_room(DS_ARCHITECT);
    u->m.signal[GHOST_YOU] = 1;
    u->m.haunt[GHOST_YOU] = u->m.haunt[GHOST_OP];
    CHECK(choose("DUEL"));
    CHECK(u->view == MV_DUEL && u->dv.lone & DV_FATAL);
    frames(3);
    tap(BJ_IN_FIRE);
    for (i = 0; i < 6000 && !du.outro; ++i) {
        du.f[DU_YOU].hp = du.f[DU_YOU].hp ? 1 : 0;
        frames(1);
    }
    round_out();
    CHECK(u->m.phase == MIS_COMBAT && !u->m.aborted);
    CHECK(mission_locked_out(&u->m));
    key(UI_OK);                                  /* it stays to be read */
    CHECK(u->view == MV_MENU);
    for (i = 0; i < 200 && !u->rooted; ++i) {
        frames(1);
    }
    CHECK(u->rooted);
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    frames(300);
    CHECK(!u->deck && !u->rooted && !u->signal[GHOST_YOU] && u->target != MIS_TGT_OP);
    CHECK(!choose_quietly("MU ") && !choose_quietly("JOLT"));
    for (i = 0; i < 6; ++i) {
        key(UI_DOWN);
        CHECK(u->target != MIS_TGT_OP);
        CHECK(!hub_ui_clipped(&app));
    }
    /* With orders to give, the ghost has none to take. */
    nobody_falls();
    in_hand(1);
    told();
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    CHECK(choose_quietly("YOUR GHOST IS LOCKED OUT") && u->dim[u->cursor]);
    key(UI_BACK);
    in_hand(0);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {        /* and they win it alone */
        app.c.squad[i].hp = app.c.squad[i].level ? 200 : 0;
    }
    memset(u->m.foe, 0, sizeof u->m.foe);
    u->m.turret_hp = 0;
    if (u->paused) {
        press('p');
    }
    for (i = 0; i < 40 && u->m.phase == MIS_COMBAT; ++i) {
        frames(100);
    }
    CHECK(u->m.phase == MIS_CLEARED || u->m.phase == MIS_WON);
    sit_it_out();

    /* Pulling out from the fight itself. */
    roll_out(25);
    go_in();
    haunt_room(DS_HIVE);
    u->m.haunt[GHOST_YOU] = u->m.haunt[GHOST_OP];
    CHECK(choose("DUEL"));
    CHECK(u->view == MV_DUEL);
    frames(3);
    key(UI_BACK);
    tap(BJ_IN_DOWN);
    CHECK(u->dv.halt == 2);
    tap(BJ_IN_FIRE);
    CHECK(u->view == MV_MENU && u->m.phase == MIS_LOST && u->m.aborted);
    sit_it_out();
}

#else
/* The Sys-Op: straight into it, both ways of playing it, the hold, and what
 * follows a win and a loss. */
static void test_sysop(void)
{
    MissionUi *u = &app.mission;
    int i;

    roll_out(23);
    app.c.deck.autorun_tier = 3;
    go_in();
    u->m.sysop = 1 + DS_STROBE;
    CHECK(mission_duel_due(&u->m) && u->paused);
    CHECK(strstr(hub_ui_selected(&app), "FACE THE SYS-OP"));
    press('m');
    frames(300);
    CHECK(u->view == MV_MENU);                   /* it waits for the cam */
    press('v');
    frames(50);
    CHECK(u->view == MV_MENU);
    frames(60);
    CHECK(u->view == MV_DUEL && u->dv.card);     /* and no longer */
    CHECK(mission_ui_hacking(u));
    frames(600);
    CHECK(u->dv.card && !du.ticks);              /* time to read the moves */
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));

    /* On hold from here, and back. */
    key(UI_BACK);
    CHECK(u->dv.halt == 1);
    hub_ui_draw(&app);
    tap(BJ_IN_FIRE);
    CHECK(!u->dv.halt && u->dv.card);
    tap(BJ_IN_FIRE);
    CHECK(!u->dv.card && !du.running);
    frames(80);
    CHECK(!du.intro);
    x_walks();
    key(UI_BACK);
    i = du.ticks;
    frames(300);
    CHECK(du.ticks == i);                        /* it really is on hold */
    key(UI_BACK);

    /* The deck takes over, and hands back at a touch. */
    press('r');
    CHECK(du.running && u->dv.autorun);
    frames(30);
    tap(BJ_IN_LEFT);
    CHECK(!du.running && !u->dv.autorun);
    hub_ui_click(&app, PANE_X + 100, PANE_Y + 146);
    CHECK(du.running);
    du.f[DU_SYSOP].hp = 1;                       /* as good as won */
    round_out();
    if (u->m.rounds_won) {
        CHECK(u->m.rounds_won == 1 && u->m.hold && !u->paused);
        key(UI_OK);                              /* still hammering it */
        CHECK(u->m.phase == MIS_COMBAT && !u->paused);
        for (i = 0; i < 12 && u->view != MV_DUEL; ++i) {
            hub_ui_draw(&app);
            frames(200);
        }
        CHECK(u->view == MV_DUEL && !u->dv.card && u->dv.won == 1);
        CHECK(du.running);                       /* it keeps the controls */
        du.f[DU_SYSOP].hp = 1;
        round_out();
        if (u->m.rounds_won == MIS_ROUNDS) {     /* the room is still to do */
            CHECK(!u->m.sysop && u->view == MV_MENU);
            CHECK(u->m.phase == MIS_COMBAT || !mission_locked_out(&u->m));
            hub_ui_draw(&app);
            CHECK(!hub_ui_clipped(&app));
        }
    }
    CHECK(u->m.phase != MIS_COMBAT || u->m.hold || !u->m.sysop);
    sit_it_out();

    /* Lose two and they are out, with no more to be done about it. */
    roll_out(24);
    go_in();
    u->m.sysop = 1 + DS_ARCHITECT;
    for (i = 0; i < 12 && u->m.phase == MIS_COMBAT; ++i) {
        frames(200);
        if (u->view == MV_DUEL) {
            tap(BJ_IN_FIRE);
            du.f[DU_YOU].hp = 1;
            round_out();
        }
    }
    CHECK(u->m.phase == MIS_LOST);
    CHECK(u->m.aborted || !u->m.rounds_lost);
    if (mission_locked_out(&u->m)) {
        key(UI_OK);                              /* it stays to be read */
        CHECK(u->view == MV_MENU);
        frames(90);
        CHECK(strstr(hub_ui_selected(&app), "SETTLE UP"));
        hub_ui_draw(&app);
        CHECK(!hub_ui_clipped(&app));
        for (i = 0; i <= WHO_VIP; ++i) {         /* and they have all left */
            CHECK(u->x[i] < 0);
        }
    }
    sit_it_out();

    /* Pulling out from the fight itself. */
    roll_out(25);
    go_in();
    u->m.sysop = 1 + DS_HIVE;
    CHECK(choose("FACE THE SYS-OP"));
    CHECK(u->view == MV_DUEL);
    frames(3);
    key(UI_BACK);
    tap(BJ_IN_DOWN);
    CHECK(u->dv.halt == 2);
    tap(BJ_IN_FIRE);
    CHECK(u->view == MV_MENU && u->m.phase == MIS_LOST && u->m.aborted);
    sit_it_out();
}

#endif

static void test_mission_screens(void)
{
    int i;

    /* The macro does the scouting. */
    roll_out(11);
    CHECK(choose("AUTORUN"));
    CHECK(app.screen == SCR_MISSION && app.mission.view == MV_HACK &&
          bj_result.used_autorun);
    key(UI_OK);
    read_intel();
    go_in();
    sit_it_out();

    /* Playing the scout by hand: back out once, then jack in and let go. */
    roll_out(12);
    CHECK(choose("PLANT"));
    CHECK(app.mission.view == MV_HACK && app.mission.sh.phase == PHASE_READY);
    frames(30);
    CHECK(app.mission.sh.phase == PHASE_READY);     /* waits for the player */
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP && !app.c.job.intel);  /* nothing spent */
    CHECK(choose("PLANT"));
    frames(2);
    tap(BJ_IN_UP);
    CHECK(app.mission.sh.phase == PHASE_RUN);
    for (i = 0; i < 4000 && app.mission.sh.phase == PHASE_RUN; ++i) {
        frames(1);
    }
    CHECK(app.mission.sh.phase == PHASE_RESULT);
    frames(120);
    tap(BJ_IN_FIRE);
    read_intel();

    /* The shops and the crew visited from prep lead back to it. */
    press('m');
    CHECK(choose("PATCH"));
    CHECK(app.screen == SCR_PATCH);
    key(UI_BACK);
    CHECK(app.screen == SCR_SHOPS);
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP);
    press('c');
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP);
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);
    /* From the phone, the shops lead back to the phone. */
    press('m');
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);
    press('j');
    go_in();
    sit_it_out();

    test_the_hud();

    /* Jacking straight out still gets the backdoor in, with little more. */
    roll_out(13);
    CHECK(choose("PLANT"));
    frames(2);
    tap(BJ_IN_UP);
    frames(2);
    tap(BJ_IN_ABORT);                 /* Esc */
    CHECK(app.mission.sh.phase == PHASE_RESULT);
    frames(120);
    tap(BJ_IN_FIRE);
    read_intel();
    CHECK(app.c.job.data <= 1 && !app.c.job.payload);
    go_in();
    CHECK(!app.mission.m.mapped && app.mission.m.scout_bonus <= 1 &&
          !app.mission.m.payload);
    sit_it_out();

    /* All the way to .BIN: a payload goes in, and is set off once. */
    roll_out(16);
    CHECK(choose("PLANT"));
    frames(2);
    tap(BJ_IN_UP);
    frames(2);
    tap(BJ_IN_ABORT);                 /* Esc */
    bj_result.reach = 100;               /* as if the run had made it */
    bj_result.wave_skill_bonus = 5;
    bj_result.ram_discount_pct = 50;
    frames(120);
    tap(BJ_IN_FIRE);
    CHECK(app.screen == SCR_PAYLOAD && app.c.job.data == BJ_MARKS);
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    hub_ui_draw(&app);
    CHECK(choose("BLACKOUT"));
    CHECK(app.c.job.payload == PAY_BLACKOUT && saved_matches());
    CHECK(choose("READ THE INTEL"));
    CHECK(app.screen == SCR_INTEL && !hub_ui_clipped(&app));
    hub_ui_draw(&app);
    CHECK(choose("PREP THE CREW"));
    CHECK(choose("PAYLOAD: BLACKOUT"));
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP);
    go_in();
    CHECK(app.mission.m.mapped && app.mission.m.scout_bonus == 5 &&
          app.mission.m.payload == PAY_BLACKOUT);
    CHECK(choose("SET OFF BLACKOUT"));
    CHECK(app.mission.order == DO_PAYLOAD);
    hub_ui_draw(&app);
    CHECK(choose("RUN THE CLOCK"));
    for (i = 0; i < 2000 && app.mission.m.payload; ++i) {
        frames(1);
    }
    CHECK(!app.mission.m.payload && app.mission.m.turn >= 1);
    CHECK(!choose_quietly("SET OFF"));
    sit_it_out();

    /* A dropped job takes its backdoor with it. */
    roll_out(15);
    CHECK(choose("AUTORUN"));
    key(UI_OK);
    read_intel();
    CHECK(choose("DROP THIS JOB"));
    CHECK(app.c.job.active);                        /* asks first */
    CHECK(choose("PRESS AGAIN"));
    CHECK(app.screen == SCR_PHONE && !app.c.job.active && !app.c.job.intel);
    remove(SAVE);
    remove(SAVE_CFG);
}

/* The screen options, kept beside the save. */
static void test_options(void)
{
    FILE *f;

    remove(SAVE);
    remove(SAVE_CFG);
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.scanlines == SCAN_LIGHT && !app.curve && !app.border &&
          app.window == WINDOW_DEF);
    CHECK(choose("OPTIONS"));
    CHECK(choose("CRT CURVE"));
    CHECK(choose("BORDER"));
    CHECK(choose("WINDOW"));
    CHECK(app.curve && app.border && app.window == WINDOW_DEF + 1);
    CHECK(choose("WINDOW"));                  /* round to the smallest */
    CHECK(app.window == WINDOW_MIN);
    key(UI_LEFT);
    CHECK(app.window == WINDOW_MAX);
    CHECK(choose("SCANLINES"));
    CHECK(choose("SCANLINES"));
    CHECK(app.scanlines == SCAN_OFF);
    CHECK(app.speed == 1);
    app.speed = 3;                            /* as a job would leave it */
    CHECK(choose("SCANLINES"));
    CHECK(choose("SCANLINES"));
    CHECK(choose("SCANLINES"));
    CHECK(app.scanlines == SCAN_OFF);
    hub_ui_draw(&app);
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.curve && app.border && app.window == WINDOW_MAX &&
          app.scanlines == SCAN_OFF && app.speed == 3 && !app.lead);
    app.lead = 1;
    CHECK(choose("OPTIONS"));
    CHECK(choose("BORDER"));
    CHECK(choose("BORDER"));
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.lead == 1 && app.border && app.speed == 3);
    hub_ui_next_window(&app);                 /* F2 */
    CHECK(app.window == WINDOW_MIN);
    CHECK(hub_ui_border(&app) == C_LBLUE);

    /* A file from before the new options still counts. */
    f = fopen(SAVE_CFG, "w");
    CHECK(f != 0);
    if (f) {
        fprintf(f, "2 1 1 0\n");
        fclose(f);
    }
    hub_ui_init(&app, SAVE, 7);
    CHECK(app.difficulty == DIFF_HARD && app.scanlines == SCAN_LIGHT &&
          !app.curve && !app.border && app.window == WINDOW_DEF);
    remove(SAVE_CFG);
}

/* A pad has no letters: handles to pick from and shoulders for the tabs. */
static void test_pad(void)
{
    int i;

    remove(SAVE);
    remove(SAVE_CFG);
    hub_ui_init(&app, SAVE, 7);
    CHECK(choose("NEW GAME"));
    CHECK(strstr(hub_ui_selected(&app), "HANDLE") != 0);
    key(UI_RIGHT);
    CHECK(!strcmp(app.handle, "ZERO"));
    key(UI_RIGHT);
    CHECK(!strcmp(app.handle, "NULLBYTE"));
    key(UI_LEFT);
    key(UI_LEFT);
    CHECK(!strcmp(app.handle, "SECTOR7"));
    key(UI_NEXT_TAB);                         /* no tabs out here */
    CHECK(app.screen == SCR_CREATE);
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_PHONE && !strcmp(app.c.netrunner.handle, "SECTOR7"));

    for (i = 0; i < 2; ++i) {                 /* no job, so no tab for it */
        app.c.job.active = (uint8_t)i;
        key(UI_NEXT_TAB);
        if (i) {
            CHECK(app.screen == SCR_PREP);
            key(UI_NEXT_TAB);
        }
        CHECK(app.screen == SCR_SHOPS);
        key(UI_PREV_TAB);
        CHECK(app.screen == (i ? SCR_PREP : SCR_PHONE));
        key(UI_NEXT_TAB);
        key(UI_NEXT_TAB);
        CHECK(app.screen == SCR_CREW);
        key(UI_NEXT_TAB);
        CHECK(app.screen == SCR_PHONE);
    }
    app.c.job.active = 0;
    key(UI_PREV_TAB);
    CHECK(app.screen == SCR_CREW);
    CHECK(choose("BACK"));
    CHECK(app.screen == SCR_PHONE);

    /* On the job the shoulders pick who to look at, T goes round the pages,
     * and with a page open the shoulders do too. */
    roll_out(11);
    go_in();
    CHECK(app.mission.tab == UI_MODE_CAM);
    i = app.mission.target;
    key(UI_NEXT_TAB);
    CHECK(app.mission.tab == UI_MODE_CAM && app.mission.target != i);
    key(UI_PREV_TAB);
    CHECK(app.mission.target == i);
    press('t');
    CHECK(app.mission.tab == UI_MODE_DOSSIER);
    key(UI_NEXT_TAB);
    CHECK(app.mission.tab == UI_MODE_MAP);
    key(UI_NEXT_TAB);
    CHECK(app.mission.tab == UI_MODE_CAM);
    press('m');
    CHECK(app.mission.tab == UI_MODE_MAP);
    key(UI_BACK);
    CHECK(app.mission.tab == UI_MODE_CAM);

    /* And they turn the ledger's pages. */
    for (i = 0; i < 200 && app.mission.view != MV_TALLY; ++i) {
        if (app.mission.m.phase == MIS_CLEARED) {
            CHECK(choose("PUSH ON"));
        } else if (app.mission.view == MV_DUEL) {
            /* Let the deck fight, or stand there and take it. */
            if (!du.running) {
                press('r');
            }
            if (app.mission.dv.card) {
                tap(BJ_IN_FIRE);
            }
            frames(3000);
        } else if (mission_duel_due(&app.mission.m)) {
            answered();
            frames(100);
        } else if (app.mission.m.phase == MIS_COMBAT) {
            run_clock();
            frames(400);
        } else {
            CHECK(choose("DEBRIEF"));
        }
    }
    CHECK(app.mission.view == MV_TALLY);
    key(UI_NEXT_TAB);
    CHECK(app.mission.page == 1);
    key(UI_PREV_TAB);
    CHECK(app.mission.page == 0);
}

/* All of it with a stick and one button: up from the top of a page goes on to
 * the tabs. */
static void test_stick(void)
{
    static const uint8_t screen[4] = {
        SCR_PREP, SCR_SHOPS, SCR_CREW, SCR_PHONE
    };
    static uint8_t list[SCREEN_W * SCREEN_H];
    MissionUi *u = &app.mission;
    uint8_t row = 0;
    int i, n;

    roll_out(11);
    for (i = 0; i < 4; ++i) {
        for (n = 0; n < 9 && !app.panel; ++n) {   /* up, and off the top */
            row = app.cursor[app.screen];
            hub_ui_draw(&app);
            memcpy(list, gfx_fb, sizeof list);
            key(UI_UP);
        }
        CHECK(app.panel && app.cursor[app.screen] == row);
        CHECK(memcmp(list, gfx_fb, sizeof list));
        n = app.panel;
        key(UI_UP);                              /* nowhere to go */
        CHECK(app.panel == n);
        key(UI_DOWN);                            /* and back, as it was */
        CHECK(!app.panel && !memcmp(list, gfx_fb, sizeof list));
        key(UI_UP);
        CHECK(app.panel == n);
        while (app.panel != i + 1) {
            key(i & 1 ? UI_LEFT : UI_RIGHT);
        }
        key(UI_OK);
        CHECK(!app.panel && app.screen == screen[i]);
    }
    while (!app.panel) {
        key(UI_UP);
    }
    key(UI_BACK);                                /* off it, not off the page */
    CHECK(!app.panel && app.screen == SCR_PHONE);
    while (!app.panel) {
        key(UI_UP);
    }
    press('m');                                  /* the letters still work */
    CHECK(!app.panel && app.screen == SCR_SHOPS);

    /* Down goes to the tile below, and the button changes a value. */
    key(UI_DOWN);
    CHECK(strstr(hub_ui_selected(&app), "GARAGE"));
    key(UI_UP);
    key(UI_OK);
    CHECK(app.screen == SCR_MARKET);
    key(UI_DOWN);
    CHECK(strstr(hub_ui_selected(&app), "ORDNANCE"));
    CHECK(choose("WEAPONS"));
    key(UI_DOWN);
    CHECK(strstr(hub_ui_selected(&app), "T4"));
    key(UI_UP);
    key(UI_UP);
    CHECK(strstr(hub_ui_selected(&app), "CONDITION"));
    i = app.cond;
    key(UI_OK);
    CHECK(app.cond != i && !app.panel);

    /* On a job it is all on the icons: every one of them with a stick and a
     * button. Up and down are for who, left and right for what. */
    roll_out(11);
    app.c.deck.roms |= (1u << ROM_OPTIC_GLITCH) | (1u << ROM_SERVO_LOCK);
    app.c.items[ITEM_FRAG] = app.c.items[ITEM_EMP] = 2;
    go_in();
    CHECK(u->m.phase == MIS_COMBAT && u->tab == UI_MODE_CAM);
    hub_ui_selected(&app);
    row = u->target;
    for (i = 0; i < u->count; ++i) {             /* all the way round */
        key(UI_RIGHT);
        CHECK(u->target == row && !u->panel);
    }
    hub_ui_selected(&app);
    CHECK(u->cursor == 0);
    key(UI_LEFT);
    CHECK(u->chosen == CMD_MORE);
    key(UI_OK);
    key(UI_OK);
    CHECK(u->tab == UI_MODE_MAP);
    key(UI_OK);
    CHECK(u->tab == UI_MODE_CAM);

    /* With the crew in hand. */
    CHECK(choose("GIVE THE ORDERS"));
    CHECK(mission_ui_leading(u));
    CHECK(choose("YOUR DECK"));
    CHECK(u->deck);
    hub_ui_selected(&app);
    row = u->target;
    key(UI_DOWN);
    CHECK(u->target != row);
    CHECK(choose("BACK"));
    CHECK(!u->deck);
    CHECK(choose("MOVE"));
    told();
    CHECK(u->pick == PICK_MOVE);
    for (i = 0; i < FIELD_ROWS && !u->cursor; ++i) {     /* off the floor */
        key(UI_DOWN);
        hub_ui_selected(&app);
    }
    CHECK(strstr(hub_ui_selected(&app), "BACK"));
    key(UI_UP);
    CHECK(u->pick && strstr(hub_ui_selected(&app), "BACK") == 0);
    key(UI_DOWN);
    while (!strstr(hub_ui_selected(&app), "BACK")) {
        key(UI_DOWN);
    }
    key(UI_OK);
    CHECK(!u->pick);
    if (mission_best_shot(&u->m, &app.c, u->seat) != MIS_NONE) {
        CHECK(choose("SHOOT"));
        CHECK(u->pick == PICK_SHOT);
        key(UI_DOWN);
        CHECK(!strstr(hub_ui_selected(&app), "FIRE"));
        key(UI_UP);
        CHECK(strstr(hub_ui_selected(&app), "FIRE"));
        key(UI_BACK);
    }
    CHECK(choose("MAP, CREW"));
    CHECK(choose("ON AUTO"));
    CHECK(!u->lead);
    remove(SAVE_CFG);
}

/* Nobody the bar or the phone can offer goes without a face of their own. */
static void test_faces(void)
{
    static Campaign c;
    Recruit r;
    Driver d;
    int world, i;

    campaign_new(&c, "ZERO", BJ_SKILL_CARRIER_STAB, DIFF_NORMAL, 5);
    for (world = 0; world < 2000; ++world) {
        c.world = (uint16_t)world;
        for (i = 0; i < HUB_RECRUITS; ++i) {
            hub_recruit(&c, (uint8_t)i, &r);
            CHECK(portrait_named(r.name));
        }
        for (i = 0; i < HUB_DRIVERS; ++i) {
            hub_driver(&c, (uint8_t)i, &d);
            CHECK(portrait_named(d.name));
        }
    }
    CHECK(portrait_named(c.driver.name));
}

/* Nobody you like at the bar: a day later there are others, and you are still
 * there with the crew you had. */
static void test_bar_waits(void)
{
    char was[HUB_RECRUITS][CAM_NAME_LEN];
    Recruit r;
    int i, fresh = 0;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    press('c');
    CHECK(choose("1 OPEN SLOT"));        /* an empty slot leads there too */
    CHECK(app.screen == SCR_RICK);
    key(UI_OK);
    CHECK(app.c.squad[0].level);
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(&app.c, (uint8_t)i, &r);
        snprintf(was[i], sizeof was[i], "%s", r.name);
    }
    CHECK(choose("WAIT A DAY"));
    CHECK(app.screen == SCR_RICK && app.c.day == 2 && app.c.squad[0].level);
    CHECK(strstr(hub_ui_selected(&app), "WAIT A DAY"));
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(&app.c, (uint8_t)i, &r);
        fresh += strcmp(was[i], r.name) != 0;
    }
    CHECK(fresh);
}

/* Laid up is so many days, spent on jobs or on waiting; the phone waits for
 * whoever is back first. */
static void test_recovery(void)
{
    Campaign *c = &app.c;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    app.screen = SCR_CALLS;
    CHECK(!choose_quietly("WAIT FOR"));            /* nobody to wait for */
    campaign_hire(c, "KESTREL", 3);
    campaign_lay_up(c, 0);
    CHECK(c->contacts[0].away == CAM_LAID_UP);
    app.screen = SCR_RICK;
    CHECK(choose("WAIT A DAY"));
    CHECK(c->day == 2 && c->contacts[0].away == CAM_LAID_UP - 1);
    campaign_hire(c, "IVY", 2);
    campaign_lay_up(c, 0);

    app.screen = SCR_CALLS;
    app.cursor[SCR_CALLS] = 0;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    CHECK(choose("KESTREL"));
    CHECK(!c->squad[0].level && c->day == 2);
    CHECK(choose("WAIT FOR KESTREL: 6 DAYS"));
    CHECK(c->day == 8 && !c->contacts[0].away && c->contacts[1].away == 1);
    CHECK(strstr(app.log[HUB_LOG - 2], "KESTREL IS WELL AGAIN"));
    CHECK(saved_matches());
    CHECK(choose("WAIT FOR IVY: 1 DAY"));
    CHECK(c->day == 9 && !c->contacts[1].away);
    CHECK(!choose_quietly("WAIT FOR"));
    CHECK(choose("KESTREL") && c->squad[0].level == 3);
}

/* Win the finale on this day, and read what the ledger makes of it. */
static void win_it_all(uint8_t difficulty, uint16_t day)
{
    int i;

    hub_ui_init(&app, SAVE, 21);
    campaign_new(&app.c, "NEO", BJ_SKILL_CARRIER_STAB, difficulty, 21);
    app.c.netrunner.level = CAM_FINALE_LEVEL;
    app.c.story_done = CAM_ARCS - 1;
    app.c.day = day;
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        campaign_hire(&app.c, "KESTREL", 5);
    }
    app.screen = SCR_FIXER;
    app.fixer = STORY_ARCS[CAM_ARCS - 1].fixer;
    CHECK(choose("/"));
    CHECK(choose("TAKE THE JOB"));
    go_in();
    app.mission.m.phase = MIS_WON;
    for (i = 0; i < 9 && app.mission.view != MV_TALLY; ++i) {
        frames(400);
        if (choose_quietly("DEBRIEF")) {
            key(UI_OK);
        }
    }
    CHECK(app.mission.tally.act_done == CAM_ARCS && app.c.day == day + 1);
    app.mission.page = 1;
    hub_ui_draw(&app);
}

/* The fewest days a win took is kept for each difficulty, beside the save. */
static void test_best_win(void)
{
    remove(SAVE);
    remove(SAVE_CFG);
    win_it_all(DIFF_NORMAL, 300);
    CHECK(app.mission.best == 0 && app.best[DIFF_NORMAL] == 300);
    win_it_all(DIFF_NORMAL, 310);                  /* slower: no change  */
    CHECK(app.mission.best == 300 && app.best[DIFF_NORMAL] == 300);
    win_it_all(DIFF_NORMAL, 41);
    CHECK(app.mission.best == 300 && app.best[DIFF_NORMAL] == 41);
    win_it_all(DIFF_HARD, 80);
    CHECK(app.mission.best == 0);
    hub_ui_init(&app, SAVE, 21);
    CHECK(app.best[DIFF_NORMAL] == 41 && app.best[DIFF_HARD] == 80 &&
          !app.best[DIFF_EASY] && !app.best[DIFF_CYBERPSYCHOSIS]);
    CHECK(app.speed == 1 && app.window == WINDOW_DEF);
    CHECK(choose("NEW GAME"));
    app.cursor[SCR_CREATE] = 7;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    remove(SAVE_CFG);
}

#ifdef CAM_SCENES
/* The scripts fit under their pictures whoever you are, and everybody in them
 * says it in letters there are. */
static void test_reels(void)
{
    static const char widest[] = "WWWWWWWWWW";
    char line[REEL_LINES][REEL_COLS + 1];
    static Campaign c, d;
    static uint8_t buf[CAM_SAVE_MAX];
    uint8_t shown[SHOT_COUNT];
    const char *s;
    int i, j, k, b;
    uint16_t n;

    memset(shown, 0, sizeof shown);
    for (i = 0; i < REEL_COUNT; ++i) {
        const Reel *r = &REELS[i];

        CHECK(strlen(r->title) <= 14 && r->beats);
        CHECK(reel_says(r->beat[0].voice, 0));
        CHECK(!r->pick[0] == !r->then[0] && !r->pick[1] == !r->then[1]);
        for (b = 0; b < 3; ++b) {
            const Beat *beat = b ? r->then[b - 1] : r->beat;
            int beats = b ? r->thens[b - 1] : r->beats;

            for (j = 0; j < beats; ++j) {
                k = cut_lines(&beat[j], widest, line);
                CHECK(k > 0);
                CHECK(beat[j].shot < SHOT_COUNT &&
                      SAY_WHO(beat[j].voice) < SAY_COUNT);
                /* What hangs on a choice comes after all three of them. */
                CHECK(beat[j].voice < 16 || i >= REEL_LAST);
                shown[beat[j].shot] = 1;
                for (s = beat[j].text; *s; ++s) {
                    CHECK(*s >= ' ' && *s <= '_');
                }
            }
            if (b && r->pick[b - 1]) {
                CHECK(strlen(r->pick[b - 1]) <= 16);
                CHECK(ui_tiny_wide(r->means[b - 1], 99) <= 140);
            }
        }
    }
    for (i = 0; i < SHOT_COUNT; ++i) {
        CHECK(shown[i]);
    }

    /* When they come. */
    fresh(&c);
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_VEX_MEET);
    CHECK(reel_on_call(&c, 1) == REEL_NONE && reel_on_call(&c, 2) == REEL_NONE);
    c.netrunner.level = CAM_LEVEL_MAX;       /* those two pick up now */
    CHECK(reel_on_call(&c, 1) == REEL_ZERA_MEET &&
          reel_on_call(&c, 2) == REEL_ZERO_MEET);
    c.trust[1] = campaign_fixer_needs(1);    /* but Vex's story is first */
    CHECK(reel_on_call(&c, 1) == REEL_NONE);
    c.story_done = 1;
    CHECK(reel_on_call(&c, 1) == REEL_ZERA_TRUST);
    c.story_done = 0;
    CHECK(reel_known(&c, REEL_OPENING) && !reel_known(&c, REEL_VEX_MEET));
    reel_seen(&c, REEL_VEX_MEET);
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    CHECK(reel_known(&c, REEL_VEX_MEET) && !reel_known(&c, REEL_VEX_TRUST));
    c.trust[FIXER_VEX] = campaign_fixer_needs(FIXER_VEX);
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_VEX_TRUST);
    c.story_part = 1;                        /* not half way through it */
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    c.story_part = 0;
    reel_seen(&c, REEL_VEX_TRUST);
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    reel_choose(&c, REEL_VEX_TRUTH, VOW_LET_GO);     /* not before he says */
    CHECK(!c.vows && hub_pay(&c, FIXER_VEX, 10) == 18700);

    /* A game from before there were any: nobody introduces himself twice, and
     * a story that is over still has its ending. */
    fresh(&c);
    c.job.active = 1;
    c.job.fixer = FIXER_VEX;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    fresh(&c);
    c.trust[FIXER_VEX] = 1;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    c.story_done = 3;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_VEX_TRUTH);
    CHECK(reel_on_arc(&c, 0) == REEL_NONE);
    CHECK(reel_on_arc(&c, 1) == REEL_VEX_TRUTH && reel_on_arc(&c, 2) ==
          REEL_ZERA_TRUTH && reel_on_arc(&c, 3) == REEL_ZERO_TRUTH &&
          reel_on_arc(&c, 4) == REEL_MORNING);

    /* What comes of each choice, and that it is kept. */
    for (i = 0; i < 3 * 2; ++i) {
        static const uint8_t tells[3] = {
            REEL_VEX_TRUTH, REEL_ZERA_TRUTH, REEL_ZERO_TRUTH
        };
        static const uint16_t pays[3] = { CAM_VEX_PAYS, 0, CAM_ZERO_PAYS };
        uint8_t f = (uint8_t)(i / 2), pick = (uint8_t)(1 + i % 2), ram;
        uint32_t had;

        fresh(&c);
        c.netrunner.level = CAM_FINALE_LEVEL - 1;
        c.story_done = f;
        reel_choose(&c, tells[f], pick);                 /* too early */
        CHECK(!c.vows);
        c.story_done = (uint8_t)(f + 1);
        had = c.nuyen;
        ram = campaign_ram(&c);
        reel_choose(&c, tells[f], pick);
        reel_choose(&c, tells[f], (uint8_t)(3 - pick));          /* too late */
        CHECK(reel_chosen(&c, tells[f]) == pick);
        for (j = 0; j < 3; ++j) {
            static const uint16_t most[3][2] = {
                { 18700, 19800 }, { 18040, 19140 }, { 19800, 20900 }
            };

            CHECK(hub_pay(&c, (uint8_t)j, 10) ==
                  most[j][j == f && pick == VOW_LET_GO]);
            CHECK(!reel_talk(&c, (uint8_t)j, 0) == (j != f));
        }
        CHECK(c.nuyen == had + (pick == VOW_TOOK ? pays[f] : 0u));
        CHECK(campaign_ram(&c) ==
              ram + (f == 1 && pick == VOW_TOOK ? CAM_RIG_MU : 0));
        CHECK(reel_on_call(&c, f) == REEL_NONE &&
              reel_on_arc(&c, (uint8_t)(f + 1)) == REEL_NONE);
        for (j = 0; j < TALK_WAYS; ++j) {
            const char *const *t = reel_talk(&c, f, (uint16_t)j);

            CHECK(t && strlen(t[0]) <= 26 && strlen(t[1]) <= 26);
        }
        reel_seen(&c, tells[f]);
        CHECK(reel_known(&c, tells[f]) && reel_known(&c, tells[f] - 1) &&
              reel_known(&c, tells[f] - 2));
        CHECK(!reel_known(&c, REEL_LAST) && !reel_known(&c, REEL_MORNING));
        n = campaign_save(&c, buf, sizeof buf);
        CHECK(n && campaign_load(&d, buf, n) == CAM_LOAD_OK);
        CHECK(d.vows == c.vows && d.scenes == c.scenes && c.scenes);
    }
    c.story_done = 0;                        /* it has not told you yet */
    n = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&d, buf, n) == CAM_LOAD_DAMAGED);
    c.story_done = 1;
    c.vows = 3;
    n = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&d, buf, n) == CAM_LOAD_DAMAGED);

    /* The night of it: once the finale is open, from Vex, and only once. Then
     * the morning, straight after it or from Vex if that was missed. */
    fresh(&c);
    c.netrunner.level = CAM_FINALE_LEVEL - 1;
    c.story_done = 3;
    c.vows = 0x19;
    c.scenes = 0x3F;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE);
    c.netrunner.level = CAM_FINALE_LEVEL;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_LAST);
    CHECK(reel_on_call(&c, 1) == REEL_NONE && reel_on_call(&c, 2) == REEL_NONE);
    reel_seen(&c, REEL_LAST);
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE &&
          reel_known(&c, REEL_LAST) && !reel_known(&c, REEL_MORNING));
    n = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&d, buf, n) == CAM_LOAD_OK && d.scenes == c.scenes);
    c.story_done = 4;
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_MORNING);
    c.vows = 0x01;                           /* with two still to tell you */
    CHECK(reel_on_call(&c, FIXER_VEX) == REEL_NONE &&
          reel_on_call(&c, 1) == REEL_ZERA_TRUTH);
    reel_seen(&c, REEL_MORNING);
    CHECK(reel_on_arc(&c, 4) == REEL_NONE && reel_known(&c, REEL_MORNING));
    n = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&d, buf, n) == CAM_LOAD_OK && d.scenes == c.scenes);
    c.story_done = 3;                        /* before the night of it */
    n = campaign_save(&c, buf, sizeof buf);
    CHECK(campaign_load(&d, buf, n) == CAM_LOAD_DAMAGED);

    /* Each of the three is in the morning once, whichever way they went. */
    for (i = 0; i < 3; ++i) {
        int kind = 0, hard = 0;

        for (j = 0; j < REELS[REEL_MORNING].beats; ++j) {
            uint8_t v = REELS[REEL_MORNING].beat[j].voice;

            kind += v >= 16 && reel_says(v, (uint8_t)(VOW_LET_GO << 2 * i));
            hard += v >= 16 && reel_says(v, (uint8_t)(VOW_TOOK << 2 * i));
        }
        CHECK(kind == 2 && hard == 2);
    }
}

/* How many beats of a scene somebody sees who chose like this. */
static int beats_of(int reel, uint8_t vows)
{
    const Reel *r = &REELS[reel];
    int i, n = 0;

    for (i = 0; i < r->beats; ++i) {
        n += reel_says(r->beat[i].voice, vows);
    }
    if (r->pick[0]) {
        n += r->thens[(vows >> (reel - REEL_VEX_TRUTH) / 3 * 2 & 3) - 1];
    }
    return n;
}

static void wait_ticks(int n)
{
    while (n-- > 0) {
        hub_ui_tick(&app);
    }
}

/* Through a scene as somebody would read it, as far as its end or a choice.
 * Returns how many beats went by. */
static int read_scene(void)
{
    int n = 0;

    while (app.screen == SCR_SCENE && !app.scene.asking && n < 20) {
        uint8_t beat = app.scene.beat;

        CHECK(frame_differs_after(8));           /* it comes up, and types  */
        key(UI_OK);                              /* all of it at once       */
        CHECK(app.screen == SCR_SCENE && app.scene.beat == beat);
        CHECK(frame_differs_after(61));          /* and something moves     */
        key(UI_OK);
        ++n;
    }
    return n;
}

static void test_scenes(void)
{
    static uint8_t was[SCREEN_H][SCREEN_W];
    uint32_t had;
    int i;

    keep_scenes = 1;
    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_OPENING);
    CHECK(app.has_save);                         /* quitting here is safe   */
    press('j');                                  /* there are no tabs here  */
    key(UI_LEFT);
    key(UI_DEBUG_CASH);
    CHECK(app.screen == SCR_SCENE && !app.scene.beat);
    CHECK(read_scene() == REELS[REEL_OPENING].beats);
    CHECK(app.screen == SCR_PHONE);

    /* He introduces himself once, and it is skipped with one key. */
    wait_ticks(20);
    CHECK(choose("VEX"));
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_VEX_MEET);
    key(UI_BACK);
    CHECK(app.screen == SCR_FIXER && saved_matches());
    key(UI_BACK);
    wait_ticks(20);
    CHECK(choose("VEX") && app.screen == SCR_FIXER);
    key(UI_BACK);

    app.c.trust[FIXER_VEX] = campaign_fixer_needs(FIXER_VEX);
    wait_ticks(20);
    CHECK(choose("VEX"));
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_VEX_TRUST);
    CHECK(read_scene() == REELS[REEL_VEX_TRUST].beats);
    CHECK(app.screen == SCR_FIXER);

    /* His story over: home from the job, and he has something to say. No key
     * gets out of answering, and a press too soon does not count. */
    app.c.netrunner.level = CAM_LEVEL_MAX;
    app.c.story_active = 1;
    app.c.story_part = 2;
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        campaign_hire(&app.c, "KESTREL", 5);
    }
    wait_ticks(20);
    CHECK(choose("3/3 "));
    CHECK(choose("TAKE THE JOB"));
    go_in();
    app.mission.m.phase = MIS_WON;
    for (i = 0; i < 9 && app.mission.view != MV_TALLY; ++i) {
        frames(400);
        if (choose_quietly("DEBRIEF")) {
            key(UI_OK);
        }
    }
    CHECK(app.mission.tally.act_done == 1 && app.c.story_done == 1);
    for (i = 0; i < 9 && app.screen == SCR_MISSION; ++i) {
        frames(60);
        key(UI_OK);
    }
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_VEX_TRUTH);
    key(UI_BACK);
    CHECK(app.screen == SCR_SCENE && app.scene.asking);
    had = app.c.nuyen;
    key(UI_OK);
    key(UI_BACK);
    wait_ticks(CUT_GUARD);
    key(UI_BACK);
    CHECK(app.scene.asking && !app.c.vows);
    memcpy(was, gfx_fb, sizeof was);
    CHECK(!strcmp(hub_ui_selected(&app), "LET IT GO"));
    hub_ui_click(&app, 160, 20);                 /* not on either */
    CHECK(app.scene.asking);
    hub_ui_hover(&app, 250, 170);
    CHECK(!strcmp(hub_ui_selected(&app), "MAKE HIM PAY"));
    hub_ui_draw(&app);
    CHECK(memcmp(was, gfx_fb, sizeof was));
    hub_ui_click(&app, 250, 170);
    CHECK(CAM_VOW(&app.c, FIXER_VEX) == VOW_TOOK &&
          app.c.nuyen == had + CAM_VEX_PAYS && saved_matches());
    CHECK(app.screen == SCR_SCENE && app.scene.branch == 2);
    CHECK(read_scene() == REELS[REEL_VEX_TRUTH].thens[1]);
    CHECK(app.screen == SCR_PHONE);

    /* Mama Zera's rig is worth something to you, and it says so. */
    app.c.story_done = 2;
    wait_ticks(20);
    CHECK(choose("ZERA") && app.scene.reel == REEL_ZERA_TRUTH);
    key(UI_BACK);
    wait_ticks(CUT_GUARD);
    key(UI_RIGHT);
    i = campaign_ram(&app.c);
    key(UI_OK);
    CHECK(campaign_ram(&app.c) == i + CAM_RIG_MU);
    CHECK(strstr(app.log[HUB_LOG - 1], "RIG") ||
          strstr(app.log[HUB_LOG - 2], "RIG"));
    key(UI_BACK);
    CHECK(app.screen == SCR_FIXER && app.c.nuyen == had + CAM_VEX_PAYS);
    key(UI_BACK);

    /* The last night comes before the finale's page does. */
    app.c.story_done = 3;
    reel_choose(&app.c, REEL_ZERO_TRUTH, VOW_LET_GO);
    app.c.scenes = 0x3F;
    wait_ticks(20);
    CHECK(choose("VEX") && app.scene.reel == REEL_LAST);
    CHECK(read_scene() == beats_of(REEL_LAST, app.c.vows));
    CHECK(app.screen == SCR_FIXER && app.c.scenes & CAM_SAW_LAST);
    wait_ticks(20);
    CHECK(choose("1/1 "));
    CHECK(choose("TAKE THE JOB"));
    go_in();
    app.mission.m.phase = MIS_WON;
    for (i = 0; i < 9 && app.mission.view != MV_TALLY; ++i) {
        frames(400);
        if (choose_quietly("DEBRIEF")) {
            key(UI_OK);
        }
    }
    CHECK(app.mission.tally.act_done == 4);
    for (i = 0; i < 9 && app.screen == SCR_MISSION; ++i) {
        frames(60);
        key(UI_OK);
    }
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_MORNING);
    CHECK(read_scene() == beats_of(REEL_MORNING, app.c.vows));
    CHECK(app.screen == SCR_PHONE && app.c.scenes == 0xFF && saved_matches());
    had = app.c.nuyen - CAM_VEX_PAYS;

    /* All of them can be seen again, as they went, and that changes nothing. */
    wait_ticks(20);
    CHECK(choose("SCENES") && app.screen == SCR_REELS);
    for (i = 0; i < REEL_COUNT; ++i) {
        CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
        wait_ticks(20);
        CHECK(choose(REELS[i].title));
        CHECK(app.screen == SCR_SCENE && app.scene.reel == i);
        CHECK(read_scene() == beats_of(i, app.c.vows));
        CHECK(app.screen == SCR_REELS);
    }
    CHECK(app.c.nuyen == had + CAM_VEX_PAYS);
    key(UI_BACK);
    CHECK(app.screen == SCR_PHONE);

    /* Gone before he was answered: he asks when you ring. */
    app.c.vows = 0;
    wait_ticks(20);
    app.cursor[SCR_PHONE] = 0;
    CHECK(choose("VEX"));
    CHECK(app.screen == SCR_SCENE && app.scene.reel == REEL_VEX_TRUTH);
    keep_scenes = 0;
    skip_scene();
    CHECK(app.screen == SCR_FIXER && hub_pay(&app.c, FIXER_VEX, 10) == 19800);
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    remove(SAVE);
    remove(SAVE_CFG);
}
#endif

/* Late in the game a driver has two perks and up to two flaws. The bar has
 * room for whoever turns up, and names both perks on the row. */
static void test_bar_drivers(void)
{
    static const uint16_t two = DRV_CASUAL | DRV_EXTRACT;
    Driver d;
    int day, i, rows = 0, pair = 0;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    app.c.netrunner.level = CAM_LEVEL_MAX;
    app.screen = SCR_RICK;
    for (day = 0; day < 300; ++day) {
        for (i = 0; i < 16; ++i) {
            app.cursor[SCR_RICK] = (uint8_t)i;
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
        }
        for (i = 0; i < HUB_DRIVERS; ++i) {
            hub_driver(&app.c, (uint8_t)i, &d);
            app.cursor[SCR_RICK] = (uint8_t)(7 + i);
            CHECK(strstr(hub_ui_selected(&app), d.name));
            CHECK(strchr(hub_ui_selected(&app), '+'));
            ++rows;
            if ((d.traits & DRV_PERKS) == two) {
                CHECK(strstr(hub_ui_selected(&app), "CASUAL+EXTRACT"));
                ++pair;
            }
        }
        hub_next_day(&app.c);
    }
    CHECK(rows == 900 && pair > 50);
}

/* The garage: the whole list shows under the picture whatever you drive, the
 * picture stays in its place, and the cursor tries things on the car. */
static void test_garage(void)
{
    static uint8_t was[SCREEN_H][SCREEN_W];
    int chassis, mods, cousin, row, x, y, diff;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    app.screen = SCR_GARAGE;
    app.c.nuyen = 65000;
    for (chassis = 1; chassis <= 4; ++chassis) {
        for (mods = 0; mods <= VAN_ALL_MODS; ++mods) {
            for (cousin = 0; cousin < 2; ++cousin) {
                app.c.vehicle.chassis = (uint8_t)chassis;
                app.c.vehicle.mods = (uint8_t)mods;
                app.c.driver.traits = cousin ? DRV_COUSIN : DRV_PARKING;
                for (row = 0; row < 9; ++row) {
                    app.cursor[SCR_GARAGE] = (uint8_t)row;
                    CHECK(hub_ui_all_visible(&app) && !hub_ui_clipped(&app));
                }
            }
        }
    }
    /* Nothing is drawn outside the frame it is given. */
    for (chassis = 1; chassis <= 4; ++chassis) {
        memset(gfx_fb, 77, sizeof gfx_fb);
        for (row = 0; row < 300; row += 7) {
            garage_draw(40, 60, (uint8_t)chassis, VAN_ALL_MODS,
                        (unsigned)row, 1);
        }
        for (y = 0, diff = 0; y < SCREEN_H; ++y) {
            for (x = 0; x < SCREEN_W; ++x) {
                int in = x >= 40 && x < 40 + GARAGE_W && y >= 60 &&
                         y < 60 + GARAGE_TALL;

                diff += (gfx_fb[y][x] != 77) != in;
            }
        }
        CHECK(!diff);
    }
    /* A dish, tried on and then bought. */
    app.c.vehicle.chassis = 1;
    app.c.vehicle.mods = 0;
    app.cursor[SCR_GARAGE] = 0;
    hub_ui_draw(&app);
    memcpy(was, gfx_fb, sizeof was);
    CHECK(choose_quietly("SIGINT DISH"));
    hub_ui_draw(&app);
    CHECK(memcmp(was[31], gfx_fb[31], GARAGE_TALL * SCREEN_W));
    CHECK(!app.c.vehicle.mods);
    memcpy(was, gfx_fb, sizeof was);
    key(UI_OK);
    CHECK(app.c.vehicle.mods == VAN_SIGINT_DISH);
    app.cursor[SCR_GARAGE] = 0;
    hub_ui_draw(&app);
    for (y = 31, diff = 0; y < 31 + GARAGE_TALL; ++y) {
        diff += memcmp(was[y] + 8, gfx_fb[y] + 8, GARAGE_W) != 0;
    }
    CHECK(!diff);
}

/* Go through everything there is to pick on this page: nothing it says about
 * any of them is cut short or runs over the edge of the card or the log. */
static void sweep(void)
{
    char first[64];
    int i, y, over, bad = 0;

    snprintf(first, sizeof first, "%s", hub_ui_selected(&app));
    for (i = 0; i < 40; ++i) {
        int cut = hub_ui_clipped(&app), mixed = hub_ui_mixed(&app);

        hub_ui_draw(&app);
        for (over = 0, y = 18; y < 116; ++y) {
            over += gfx_fb[y][SCREEN_W - 1] != gfx_fb[17][SCREEN_W - 1];
        }
        for (y = 119; y < SCREEN_H - 1; ++y) {
            over += gfx_fb[y][SCREEN_W - 1] != gfx_fb[118][SCREEN_W - 1];
        }
        if (cut || mixed || over) {
            printf("screen %d, \"%s\":%s%s%s\n", app.screen,
                   hub_ui_selected(&app), cut ? " cut" : "",
                   mixed ? " muddled" : "", over ? " over the edge" : "");
            ++bad;
        }
        key(UI_RIGHT);
        if (!strcmp(first, hub_ui_selected(&app))) {
            break;
        }
    }
    CHECK(!bad);
}

static int on_phone(const char *name)
{
    int i;

    for (i = 0; i < campaign_contacts(&app.c); ++i) {
        if (!strcmp(app.c.contacts[i].name, name)) {
            return i;
        }
    }
    return -1;
}

/* Swapping a merc for somebody on the phone or at the bar. */
static void test_replace(void)
{
    const uint8_t gun2 = PG_GEAR(GEAR_WEAPON, 2, BJ_COND_MINT);
    const uint8_t gun3 = PG_GEAR(GEAR_WEAPON, 3, BJ_COND_MINT);
    const uint8_t vest2 = PG_GEAR(GEAR_ARMOR, 2, BJ_COND_MINT);
    Campaign *c = &app.c;
    Recruit r;
    char stranger[24];
    int i;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 5);
    CHECK(choose("NEW GAME") && choose("JACK IN"));
    if (app.screen == SCR_CREATE) {
        key(UI_OK);
    }
    CHECK(app.screen == SCR_PHONE);
    memset(c->squad, 0, sizeof c->squad);
    memset(c->contacts, 0, sizeof c->contacts);
    memset(c->stash, 0, sizeof c->stash);
    CHECK(campaign_hire(c, "KESTREL", 2) == 0 && campaign_fire(c, 0));
    CHECK(campaign_hire(c, "IVY", 3) == 0 && campaign_fire(c, 0));
    campaign_hire(c, "RIVET", 3);
    campaign_hire(c, "JUNO", 2);
    c->contacts[on_phone("KESTREL")].weapon = gun3;
    c->contacts[on_phone("KESTREL")].xp = 9;
    c->squad[1].weapon = gun2;
    c->squad[1].armor = vest2;

    /* Somebody from the phone, into the same seat. Each piece of gear goes
     * its own way: the better gun is theirs, the better vest was JUNO's. */
    hub_ui_key(&app, UI_CHAR, '2');
    CHECK(app.screen == SCR_MERC && choose("REPLACE THEM"));
    CHECK(app.screen == SCR_REPLACE);
    sweep();
    CHECK(choose("KESTREL"));
    CHECK(app.screen == SCR_MERC && app.seat == 1);
    CHECK(!strcmp(c->squad[1].name, "KESTREL") && c->squad[1].xp == 9);
    CHECK(c->squad[1].weapon == gun3 && c->squad[1].armor == vest2);
    CHECK(c->stash[0] == gun2 && !c->stash[1]);
    CHECK(on_phone("KESTREL") < 0 && on_phone("JUNO") >= 0);
    CHECK(!strcmp(c->squad[0].name, "RIVET") && !c->squad[2].level);
    CHECK(saved_matches());

    /* A stranger, who is then not at the bar twice. */
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(c, (uint8_t)i, &r);
        if (!r.taken) {
            break;
        }
    }
    CHECK(i < HUB_RECRUITS);
    snprintf(stranger, sizeof stranger, "%s, LEVEL", r.name);
    CHECK(choose("REPLACE THEM") && choose(stranger));
    CHECK(!strcmp(c->squad[1].name, r.name) && c->squad[1].weapon == gun3);
    CHECK((c->hired_today >> i) & 1);
    CHECK(choose("REPLACE THEM"));
    CHECK(!choose_quietly(stranger));

    /* Not somebody laid up, */
    c->contacts[on_phone("IVY")].away = 3;
    CHECK(choose("IVY"));
    CHECK(app.screen == SCR_REPLACE && !strcmp(c->squad[1].name, r.name));
    sweep();
    /* and nothing is lost to a full stash. */
    c->contacts[on_phone("IVY")].away = 0;
    c->contacts[on_phone("IVY")].weapon = gun2;
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        c->stash[i] = gun2;
    }
    CHECK(choose("IVY"));
    CHECK(!strcmp(c->squad[1].name, r.name) && on_phone("IVY") >= 0);
    CHECK(c->squad[1].weapon == gun3);
    c->stash[4] = 0;
    CHECK(choose("IVY"));
    CHECK(!strcmp(c->squad[1].name, "IVY") && c->squad[1].weapon == gun3);
    CHECK(c->stash[4] == gun2);

    /* With the phone full, the greenest number makes way, and never the one
     * who was called. */
    memset(c->contacts, 0, sizeof c->contacts);
    for (i = 0; i < CAM_CONTACTS; ++i) {
        snprintf(c->contacts[i].name, sizeof c->contacts[i].name, "M%d", i);
        c->contacts[i].level = 1;
        c->contacts[i].weapon = CAM_STARTER_WEAPON;
        c->contacts[i].armor = CAM_STARTER_ARMOR;
    }
    CHECK(choose("REPLACE THEM"));
    sweep();
    CHECK(choose("M0, "));
    CHECK(!strcmp(c->squad[1].name, "M0") && on_phone("IVY") >= 0);
    CHECK(campaign_contacts(c) == CAM_CONTACTS && on_phone("M1") >= 0);

    /* Or nobody at all. */
    memset(c->stash, 0, sizeof c->stash);
    CHECK(choose("REPLACE THEM") && choose("JUST LET THEM GO"));
    CHECK(c->squad[1].level);
    key(UI_OK);
    CHECK(!c->squad[1].level && app.screen == SCR_CREW);
    /* Backing out changes nothing. */
    hub_ui_key(&app, UI_CHAR, '1');
    CHECK(choose("REPLACE THEM"));
    key(UI_BACK);
    CHECK(app.screen == SCR_MERC && !strcmp(c->squad[0].name, "RIVET"));
}

/* The cache: what a job calls for is starred and comes first, once there is
 * the data to say so, and is bought on the spot. */
static void test_cache(void)
{
    Campaign *c = &app.c;
    int i, n, have, seen, starred = 0, all = 0, none = 0;
    uint32_t cash;

    roll_out(11);
    c->nuyen = 5000;
    CHECK(choose("THE CACHE") && app.screen == SCR_PACK);
    CHECK(!hub_ui_stars(&app));                  /* nobody knows yet */
    sweep();
    CHECK(choose("EMP GRENADE"));
    CHECK(c->items[ITEM_EMP] == 1 && c->nuyen == 5000 - 300);
    key(UI_OK);
    CHECK(c->items[ITEM_EMP] == 2 && app.screen == SCR_PACK);
    CHECK(strstr(hub_ui_selected(&app), "EMP GRENADE"));
    CHECK(saved_matches());
    CHECK(choose("SERVO_LOCK") && c->deck.roms & (1 << ROM_SERVO_LOCK));
    cash = c->nuyen;
    key(UI_OK);                                  /* one is all there is */
    CHECK(c->nuyen == cash);
    c->nuyen = 10;
    have = c->items[ITEM_FRAG];
    CHECK(choose("THERMAL FRAG"));
    CHECK(c->items[ITEM_FRAG] == have && c->nuyen == 10);

    /* To the guns and back, and out to the plan. */
    CHECK(choose("GUNS") && app.screen == SCR_GEAR && !app.kind);
    key(UI_BACK);
    CHECK(app.screen == SCR_PACK);
    key(UI_BACK);
    CHECK(app.screen == SCR_PREP);
    press('m');
    CHECK(choose("SHADOW-MARKET") && choose("WEAPONS"));
    key(UI_BACK);
    CHECK(app.screen == SCR_MARKET);

    /* Some of it, not all of it, on every job there is. */
    app.screen = SCR_PACK;
    c->job.story = 0;
    c->job.intel = INTEL_DONE;
    for (i = 0; i < 2000; ++i) {
        c->job.corp = (uint8_t)(i % CORP_COUNT);
        c->job.sec = (uint8_t)(1 + i / 4 % 10);
        c->job.seed = (uint16_t)(i * 211 + 1);
        c->job.data = 1;
        CHECK(!hub_ui_stars(&app));
        c->job.data = 2;
        app.cursor[SCR_PACK] = 0;
        n = hub_ui_stars(&app);
        seen = 0;
        hub_ui_selected(&app);
        do {
            ++seen;
            key(UI_RIGHT);
        } while (app.cursor[SCR_PACK]);
        none += !n;
        starred += n;
        all += seen - 3;                         /* less the three keys */
        CHECK(n < seen - 3);
    }
    CHECK(!none && starred * 2 < all);
}

#ifdef CAM_POCKETS
/* Buy it, hand it out, take it back, and what happens when it is too much. */
static void test_pocket_gear(void)
{
    Campaign *c = &app.c;
    SquadMember *s = &c->squad[0];
    uint8_t mask = PG_GEAR(GEAR_POCKET, POCKET_MASK, BJ_COND_MINT);
    uint8_t hood = PG_GEAR(GEAR_PROTO, PROTO_HOOD, BJ_COND_MINT);
    int i, j;

    roll_out(13);
    c->nuyen = 20000;
    memset(c->stash, 0, sizeof c->stash);
    strcpy(s->name, "MASON");                /* no Heavy */
    s->armor = PG_GEAR(GEAR_ARMOR, 3, BJ_COND_MINT);
    CHECK(!strcmp(hub_gear_name(mask), "REBREATHER"));
    CHECK(hub_buy_gear(c, hood) == HUB_NOT_OWNED && !c->stash[0]);
    CHECK(hub_sell_price(hood) > 2000);

    press('m');
    CHECK(choose("SHADOW-MARKET"));
    sweep();
    CHECK(choose("POCKET GEAR") && app.screen == SCR_GEAR);
    sweep();
    CHECK(choose("REBREATHER") && c->stash[0] == mask);
    CHECK(c->nuyen == 20000 - hub_gear_price(mask) && saved_matches());
    CHECK(choose("SHIELD TAP") && choose("JAMMER PATCH"));
    key(UI_BACK);
    CHECK(app.screen == SCR_MARKET);

    press('1');
    CHECK(app.screen == SCR_MERC);
    sweep();
    CHECK(choose("POCKET 1") && app.screen == SCR_PICK);
    sweep();
    CHECK(choose("REBREATHER") && app.screen == SCR_MERC);
    CHECK(s->pocket[0] == mask && !c->stash[0] && saved_matches());
    CHECK(choose("POCKET 2") && choose("SHIELD TAP"));
    CHECK(campaign_load_of(s) == 5);
    sweep();

    /* No room, and then heavier armor, which makes some in the stash. */
    c->stash[0] = PG_GEAR(GEAR_ARMOR, 4, BJ_COND_MINT);
    CHECK(choose(hub_gear_name(s->armor)));
    CHECK(app.screen == SCR_PICK && choose(hub_gear_name(c->stash[0])));
    CHECK(app.screen == SCR_MERC && PG_GEAR_TIER(s->armor) == 4);
    CHECK(s->pocket[0] == mask && !s->pocket[1]);
    CHECK(choose("POCKET 2") && choose("JAMMER PATCH"));
    CHECK(app.screen == SCR_PICK && !s->pocket[1]);      /* too heavy */
    sweep();
    key(UI_BACK);
    CHECK(choose("POCKET 1") && choose("TAKE IT OUT"));
    CHECK(app.screen == SCR_MERC && !s->pocket[0]);

    /* Every piece, in the shop, in the stash and on somebody, fits. */
    for (i = GEAR_POCKET; i <= GEAR_PROTO; ++i) {
        for (j = 1; campaign_is_pocket(PG_GEAR(i, j, 0)); ++j) {
            c->stash[j - 1] = PG_GEAR(i, j, 0);
            s->armor = PG_GEAR(GEAR_ARMOR, 1, BJ_COND_MINT);
            s->pocket[0] = s->pocket[1] = PG_GEAR(i, j, 0);
            app.screen = SCR_MERC;
            sweep();
        }
        s->pocket[1] = 0;
        app.kind = GEAR_POCKET;
        app.pocket = 1;
        app.screen = SCR_PICK;
        sweep();
        app.screen = SCR_SELL;
        sweep();
        app.screen = SCR_CREW;
        sweep();
    }
    /* A star on what this Sys-Op calls for. */
    app.screen = SCR_GEAR;
    app.kind = GEAR_POCKET;
    c->job.story = 0;
    c->job.intel = INTEL_DONE;
    c->job.data = 2;
    c->job.sec = 5;
    for (i = j = 0; i < 400; ++i) {
        c->job.corp = (uint8_t)(i % CORP_COUNT);
        c->job.seed = (uint16_t)(i * 211 + 1);
        if (mission_sysop(c->job.corp, 5, c->job.seed, 0, 0)) {
            ++j;
            CHECK(hub_ui_stars(&app) == 2);  /* it, and a charge */
        } else {
            CHECK(!hub_ui_stars(&app));
        }
    }
    CHECK(j > 50);
}
#endif

#ifdef CAM_POCKETS
static void (*seen)(const char *what);   /* for taking pictures */

static void look(const char *what)
{
    hub_ui_draw(&app);
    CHECK(!hub_ui_clipped(&app));
    if (seen) {
        seen(what);
    }
}

/* The same in a fight: a charge on the pod, a mask in the gas, a visor in the
 * lights, and a prototype to take home. */
static void test_pocket_fight(void)
{
    MissionUi *u = &app.mission;
    SquadMember *s = app.c.squad;
    int i;

    roll_out(27);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        while (campaign_specialty(s[i].name) == SPEC_BREACHER) {
            ++s[i].name[0];
        }
        s[i].armor = PG_GEAR(GEAR_ARMOR, 2, BJ_COND_MINT);
    }
    s[0].pocket[0] = PG_GEAR(GEAR_POCKET, POCKET_CHARGE, 0);
    s[0].pocket[1] = PG_GEAR(GEAR_PROTO, PROTO_HOOD, 0);
    go_in();
    in_hand(1);
    haunt_room(DS_STROBE);
    nobody_falls();
    told();
    u->m.at[0] = MIS_CONSOLE_CELL - 2;
    memset(u->m.ground, 0, sizeof u->m.ground);
    u->seat = 0;
    CHECK(mission_ui_can_hit(u, &app.c, MIS_TGT_POD));

    /* Where they stand: gas and light, and neither matters to them. */
    u->m.gas = u->gas = MIS_GAS_TURNS;
    u->m.gas_at = u->gas_at = u->m.at[0];
    CHECK(choose("MOVE"));
    look("masked");
    key(UI_BACK);
    u->m.gas = u->gas = 0;
    u->m.lights = u->lights = 3;
    CHECK(choose("MOVE"));
    look("visor");
    key(UI_BACK);

    /* The charge. */
    CHECK(choose("SHOOT"));
    for (i = 0; i < 12 && u->target != MIS_TGT_POD; ++i) {
        key(UI_RIGHT);
    }
    CHECK(u->target == MIS_TGT_POD);
    look("charge");
    u->m.rng = 5;                            /* not a 1 */
    u->m.signal[GHOST_OP] = u->signal[GHOST_OP] = MIS_CHARGE_DMG;
    for (i = 1; i; ++i) {                    /* a job that pays out one */
        uint8_t dice = (uint8_t)((uint16_t)((i + 77u) * 40503u) >> 8);

        if (!(dice % MIS_PROTO_ODDS)) {
            app.c.job.seed = (uint16_t)i;
            break;
        }
    }
    key(UI_OK);
    CHECK(!u->m.sysop && !s[0].pocket[0] && u->m.hauls);
    frames(30);
    look("boom");
    told();
    look("found");

    /* As many finds as there can be, on their page. */
    u->m.hauls = MIS_HAULS;
    for (i = 0; i < MIS_HAULS; ++i) {
        u->m.haul[i].kind = HAUL_GEAR;
        u->m.haul[i].item = PG_GEAR(GEAR_PROTO, 1 + i, BJ_COND_MINT);
    }
    u->m.phase = MIS_WON;
    told();
    for (i = 0; i < 400 && !u->tally.hauls; ++i) {
        frames(1);
        key(UI_OK);
    }
    CHECK(u->tally.hauls == MIS_HAULS);
    for (i = 0; i < 6; ++i) {
        look("ledger");
        u->page = (uint8_t)i;
    }
}
#endif

/* Every screen inside the frame fits its pane; the tabs and the squad list
 * get you around. */
static void test_frame(void)
{
    static const int places[] = {
        SCR_PHONE, SCR_FIXER, SCR_SHOPS, SCR_MARKET, SCR_GEAR, SCR_ORDNANCE, SCR_SELL,
        SCR_GARAGE, SCR_REPAIR, SCR_PATCH, SCR_LOADOUT, SCR_RICK, SCR_CREW,
        SCR_MERC, SCR_PICK, SCR_DRIVER, SCR_PAYLOAD, SCR_RUNNER
    };
    int i, kind, act, part, chassis, x, y;

    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    press('c');
    CHECK(choose("SLICK-RICK"));
    for (i = 0; i < 4; ++i) {            /* as many as the van takes */
        key(UI_OK);
        key(UI_RIGHT);
    }
    press('p');

    /* Rich, well known, every chip owned, a stash of worn gear. */
    app.c.nuyen = 999999;
    app.c.cred = 200;
    app.c.deck.roms = 0xFFFF;
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        app.c.stash[i] = PG_GEAR(i % GEAR_KINDS, 1 + i % 5, i % 3);
    }
    app.c.deck.gear = PG_GEAR(GEAR_DECK, 5, BJ_COND_JUNK);
    app.c.squad[0].weapon = PG_GEAR(GEAR_WEAPON, 3, BJ_COND_JUNK);
    app.c.squad[0].armor = PG_GEAR(GEAR_ARMOR, 3, BJ_COND_JUNK);
    app.c.squad[0].level = 5;
    app.c.squad[0].hp = campaign_max_hp(5);

    for (chassis = 1; chassis <= 4; ++chassis) {
        app.c.vehicle.chassis = (uint8_t)chassis;
        for (i = 0; i < (int)(sizeof places / sizeof places[0]); ++i) {
            for (kind = 0; kind < GEAR_KINDS; ++kind) {
                app.screen = (uint8_t)places[i];
                app.kind = (uint8_t)kind;
                app.cond = (uint8_t)kind;
                app.fixer = (uint8_t)kind;
                app.seat = 0;
                CHECK(!hub_ui_clipped(&app) && !hub_ui_mixed(&app));
                sweep();
            }
        }
    }
    app.screen = SCR_MERC;               /* down to the way back */
    CHECK(hub_ui_all_visible(&app));
    app.screen = SCR_KIT;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    sweep();
    /* The most a driver can show still fits, at the wheel and at the bar. */
    app.c.driver.level = CAM_LEVEL_MAX;
    app.c.driver.xp = 999;
    app.c.driver.traits = DRV_PARKING | DRV_CASUAL | DRV_PLATES | DRV_SKIMS |
                          DRV_LEADFOOT;
    app.screen = SCR_DRIVER;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    sweep();
    app.screen = SCR_RICK;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    sweep();
    app.screen = SCR_CREW;
    sweep();
    app.screen = SCR_PHONE;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    sweep();

    /* A full contact list scrolls, and nothing on a row is cut off. */
    memset(app.c.stash, 0, sizeof app.c.stash);
    memset(app.c.squad, 0, sizeof app.c.squad);
    memset(app.c.contacts, 0, sizeof app.c.contacts);
    for (i = 0; i < CAM_CONTACTS; ++i) {
        CHECK(campaign_hire(&app.c, "KESTREL", 5) == 0);
        CHECK(campaign_fire(&app.c, 0));
    }
    app.c.contacts[0].away = CAM_LAID_UP;
    while (campaign_drivers(&app.c) < CAM_DRIVERS) {
        Driver d = app.c.driver;

        campaign_new_wheel(&app.c, &d);
    }
    app.screen = SCR_CALLS;
    CHECK(!hub_ui_clipped(&app));
    sweep();
    app.screen = SCR_WHEELS;
    CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
    sweep();

    /* Laid up does not pick up; the next one does, and leaves the phone. */
    app.screen = SCR_CALLS;
    app.cursor[SCR_CALLS] = 0;
    CHECK(choose("KESTREL"));
    CHECK(campaign_contacts(&app.c) == CAM_CONTACTS && !app.c.squad[0].level);
    key(UI_DOWN);
    key(UI_OK);
    CHECK(campaign_contacts(&app.c) == CAM_CONTACTS - 1 &&
          app.c.squad[0].level == 5);

    /* A story briefing is read, not scrolled: all of it shows. */
    app.c.netrunner.level = CAM_FINALE_LEVEL;
    for (act = 0; act < CAM_ARCS; ++act) {
        for (part = 0; part < STORY_ARCS[act].parts; ++part) {
            app.c.story_done = (uint8_t)act;
            app.c.story_part = (uint8_t)part;
            app.c.story_active = 1;
            app.c.job.active = 0;
            app.screen = SCR_PHONE;          /* all three, one starred */
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            hub_ui_draw(&app);
            app.screen = SCR_FIXER;
            app.fixer = STORY_ARCS[act].fixer;
            app.cursor[SCR_FIXER] = 0;
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            hub_ui_draw(&app);
            sweep();
            CHECK(choose("/"));
            CHECK(app.screen == SCR_BRIEF);
            sweep();
            CHECK(hub_ui_all_visible(&app) && !hub_ui_clipped(&app) &&
                  !hub_ui_mixed(&app));
            CHECK(choose("TAKE THE JOB"));
            CHECK(app.screen == SCR_PREP);
            CHECK(!hub_ui_clipped(&app) && !hub_ui_mixed(&app));
            sweep();
            app.screen = SCR_INTEL;
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            app.c.job.intel = INTEL_DONE | INTEL_MAPPED | INTEL_ALERT;
            for (i = 0; i <= BJ_MARKS; ++i) {   /* it grows mark by mark */
                app.c.job.data = (uint8_t)i;
                app.cursor[SCR_INTEL] = 0;
                CHECK(!hub_ui_clipped(&app) && !hub_ui_mixed(&app));
                sweep();
                app.screen = SCR_PREP;
                sweep();
                app.screen = SCR_INTEL;
            }
            app.screen = SCR_PACK;
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            sweep();
        }
    }
    /* An ordinary job from each corp, as deep as they go. */
    app.c.story_active = 0;
    for (i = 0; i < 400; ++i) {
        memset(&app.c.job, 0, sizeof app.c.job);
        app.c.job.active = 1;
        app.c.job.corp = (uint8_t)(i % CORP_COUNT);
        app.c.job.sec = (uint8_t)(1 + i / 4 % 10);
        app.c.job.seed = (uint16_t)(i * 211 + 1);
        app.c.job.intel = INTEL_DONE | (i & 1 ? INTEL_ALERT : 0);
        app.c.job.data = (uint8_t)(i / 40 % (BJ_MARKS + 1));
        for (kind = 0; kind < 3; ++kind) {
            app.screen = kind == 0 ? SCR_PREP : kind == 1 ? SCR_INTEL
                                                          : SCR_PACK;
            CHECK(hub_ui_all_visible(&app));
            sweep();
        }
    }
    /* Every fixer's page, however far along you are with them. */
    app.c.job.active = 0;
    for (i = 0; i < 5 * 2 * 5 * HUB_FIXERS; ++i) {
        int f = i / 50;

        app.c.netrunner.level = (uint8_t)(1 + i % 5);
        app.c.trust[f] = (uint8_t)(i / 5 % 2 ? 9 : 0);
        app.c.story_done = (uint8_t)(i / 10 % 5);
        app.c.story_part = app.c.story_active = 0;
        app.c.day = (uint16_t)(1 + i % TALK_WAYS);
        app.screen = SCR_PHONE;
        app.cursor[SCR_PHONE] = (uint8_t)f;
        CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
        app.screen = SCR_FIXER;
        app.fixer = (uint8_t)f;
        app.cursor[SCR_FIXER] = 0;
        CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
        sweep();
        if (hub_offer(&app.c, (uint8_t)(f * HUB_PER_FIXER), &app.offer)) {
            app.screen = SCR_BRIEF;
            sweep();
        }
    }
    app.c.story_done = app.c.story_active = app.c.story_part = 0;

    /* The four tabs, by click and by letter. */
    app.screen = SCR_PHONE;
    {
        static const int to[4] = { SCR_PREP, SCR_SHOPS, SCR_CREW, SCR_PHONE };

        for (kind = 0; kind < 2; ++kind) {   /* without a job, and with one */
            app.c.job.active = (uint8_t)kind;
            for (i = 0; i < 4; ++i) {
                hub_ui_click(&app, PANE_X + 26 + i * 52, PANE_Y + 6);
                CHECK(app.screen == (i || kind ? to[i] : SCR_PHONE));
            }
        }
    }
    hub_ui_key(&app, UI_CHAR, 'j');
    CHECK(app.screen == SCR_PREP);
    hub_ui_key(&app, UI_CHAR, 'M');
    CHECK(app.screen == SCR_SHOPS);
    hub_ui_key(&app, UI_CHAR, 'c');
    CHECK(app.screen == SCR_CREW);
    hub_ui_key(&app, UI_CHAR, 'p');
    CHECK(app.screen == SCR_PHONE);

    /* The squad list: the deck, a merc, the driver. */
    mission_ui_strip_at(UI_SLOT_DECK, &x, &y);
    hub_ui_click(&app, x + 20, y + 8);
    CHECK(app.screen == SCR_RUNNER && strstr(hub_ui_selected(&app), "DECK"));
    hub_ui_draw(&app);
    CHECK(choose("DECK LOADOUT") && app.screen == SCR_LOADOUT);
    key(UI_BACK);
    CHECK(app.screen == SCR_RUNNER);
    CHECK(choose("SWAP THE DECK") && app.screen == SCR_PICK);
    key(UI_BACK);
    CHECK(app.screen == SCR_RUNNER);
    mission_ui_strip_at(1, &x, &y);
    hub_ui_click(&app, x + 20, y + 8);
    CHECK(app.screen == SCR_MERC && app.seat == 0);
    hub_ui_draw(&app);
    mission_ui_strip_at(UI_SLOT_DRV, &x, &y);
    hub_ui_click(&app, x + 20, y + 8);
    CHECK(app.screen == SCR_DRIVER);
    hub_ui_key(&app, UI_CHAR, '1');
    CHECK(app.screen == SCR_MERC);
    app.c.squad[1].level = 0;
    memset(app.c.contacts, 0, sizeof app.c.contacts);
    hub_ui_key(&app, UI_CHAR, '2');                /* empty: go and hire */
    CHECK(app.screen == SCR_RICK);
    campaign_fire(&app.c, 0);
    hub_ui_key(&app, UI_CHAR, '2');                /* or call someone    */
    CHECK(app.screen == SCR_CALLS);

    /* The mouse over a tile lights it, and a click picks it. */
    hub_ui_key(&app, UI_CHAR, 'm');
    hub_ui_draw(&app);
    hub_ui_hover(&app, PANE_X + 60, PANE_Y + 70);
    CHECK(app.screen == SCR_SHOPS &&
          strstr(hub_ui_selected(&app), "SPARKY"));
    hub_ui_hover(&app, 300, 190);                  /* over nothing */
    CHECK(strstr(hub_ui_selected(&app), "SPARKY"));
    hub_ui_click(&app, PANE_X + 60, PANE_Y + 30);
    CHECK(app.screen == SCR_MARKET);

    /* A crowd in the phone: a click on what says so brings the rest in. */
    memset(app.c.squad, 0, sizeof app.c.squad);
    for (i = 0; i < CAM_CONTACTS; ++i) {
        CHECK(campaign_hire(&app.c, "KESTREL", 5) == 0);
        CHECK(campaign_fire(&app.c, 0));
    }
    app.screen = SCR_CALLS;
    app.cursor[SCR_CALLS] = 0;
    CHECK(!hub_ui_all_visible(&app) && !hub_ui_mixed(&app));
    CHECK(app.scroll == 0);
    hub_ui_click(&app, PANE_X + 190, PANE_Y + 142);
    CHECK(app.screen == SCR_CALLS && campaign_contacts(&app.c) ==
                                     CAM_CONTACTS);
    CHECK(!hub_ui_mixed(&app) && app.scroll == 1);
    memset(app.c.contacts, 0, sizeof app.c.contacts);

    /* W, A, S and D stand in for the arrows. */
    hub_ui_key(&app, UI_CHAR, 'm');
    CHECK(strstr(hub_ui_selected(&app), "SHADOW-MARKET"));
    hub_ui_key(&app, UI_CHAR, 's');
    CHECK(strstr(hub_ui_selected(&app), "SPARKY"));
    hub_ui_key(&app, UI_CHAR, 'w');
    hub_ui_key(&app, UI_CHAR, ' ');
    CHECK(app.screen == SCR_MARKET);
    remove(SAVE);
    remove(SAVE_CFG);
}

/* What is on disk, byte for byte. */
static size_t on_disk(uint8_t *buf, size_t cap)
{
    FILE *f = fopen(SAVE, "rb");
    size_t n = f ? fread(buf, 1, cap, f) : 0;

    if (f) {
        fclose(f);
    }
    return n;
}

/* A bout on the training page, to the end, with every round going one way. */
static void bout(int who, uint8_t winner)
{
    MissionUi *u = &app.mission;
    int i;

    CHECK(choose(DUEL_NAME[who]));
    CHECK(app.screen == SCR_MISSION && u->view == MV_DUEL && u->dv.card);
    CHECK(du.cfg.style == who);
    frames(3);
    tap(BJ_IN_FIRE);
    CHECK(!u->dv.card);
    for (i = 0; i < 6000 && app.screen == SCR_MISSION; ++i) {
        if (!du.outro) {
            du.f[winner].hp = 60;
            du.f[!winner].hp = 1;
        }
        if (!du.running) {
            press('r');
        }
        frames(1);
    }
    CHECK(app.screen == SCR_TRAIN);
}

/* Whether a daemon would run, in a dash and in a fight alike. */
static int kit_has(int which)
{
    BitJumperConfig cfg;
    DuelConfig duel;
    int dash;

    campaign_deck_config(&app.c, &cfg, BJ_CTX_PRE_SCOUT, 3, 0);
    bit_jumper_init(&cfg);
    dash = bj.daemon_mask >> which & 1;
    duel_config(&duel, &cfg, DS_HIVE, 20, 0);
    CHECK((duel.kit >> which & 1) == dash);
    return dash;
}

/* Training: both minigames, on a loaner and on your own deck, and nothing of
 * it finds its way into the saved game. */
static void test_training(void)
{
    static uint8_t before[CAM_SAVE_MAX + 64], after[CAM_SAVE_MAX + 64];
    static Campaign own;
    static const uint8_t from_tier[3] = { 1, 2, 4 };
    MissionUi *u = &app.mission;
    char buf[16];
    size_t n;
    uint16_t seed;
    int i, j, on, tunes = 0;

    /* With no game to its name. */
    remove(SAVE);
    remove(SAVE_CFG);
    hub_ui_init(&app, SAVE, 5);
    CHECK(choose("TRAINING"));
    CHECK(app.screen == SCR_TRAIN && app.loaner == 1 && app.c.job.sec == 2);
    CHECK(!hub_ui_clipped(&app) && !hub_ui_mixed(&app));
    for (i = 0; i < 10; ++i) {
        CHECK(choose("SECURITY") && !hub_ui_clipped(&app));
    }
    for (i = 0; i < DIFF_COUNT; ++i) {
        CHECK(choose("LEVEL <") && !hub_ui_clipped(&app));
        CHECK(strchr(hub_ui_selected(&app), '>'));    /* all of it fits */
    }
    CHECK(app.c.job.sec == 2 && app.c.difficulty == DIFF_NORMAL);
    CHECK(choose("SECURITY") && choose("LEVEL <"));
    CHECK(app.c.job.sec == 3 && app.c.difficulty == DIFF_HARD);
    CHECK(app.difficulty == DIFF_NORMAL);      /* a new game's is its own */

    /* Every deck, in every condition. There is none of yours to have. */
    key(UI_NEXT_TAB);
    CHECK(app.screen == SCR_RIGS && !choose_quietly("YOUR OWN"));
    for (i = 0; i < 15; ++i) {
        if (i && i % 5 == 0) {
            CHECK(choose("CONDITION"));
        }
        snprintf(buf, sizeof buf, "TIER %d", i % 5 + 1);
        CHECK(choose(buf) && !hub_ui_clipped(&app));
        CHECK(app.c.deck.gear == PG_GEAR(GEAR_DECK, i % 5 + 1, i / 5));
        for (j = 0; j < 3; ++j) {              /* as many as it has room for */
            on = i % 5 + 1 >= from_tier[j];
            CHECK(kit_has(j) == on);
        }
    }
    CHECK(choose("CONDITION"));                /* and mint again, in place */
    CHECK(app.c.deck.gear == PG_GEAR(GEAR_DECK, 5, BJ_COND_MINT));
    CHECK(app.c.job.sec == 3 && app.c.difficulty == DIFF_HARD);

    /* Every program, and they stay on from deck to deck. */
    key(UI_NEXT_TAB);
    CHECK(app.screen == SCR_PROGS);
    CHECK(choose("ARC WAVE") && app.c.deck.attack_program == BJ_ATK_ARC);
    CHECK(choose("PULSE") && app.c.deck.attack_program == BJ_ATK_PULSE);
    CHECK(choose("PIERCE") && app.c.deck.attack_program == BJ_ATK_PIERCE);
    CHECK(choose("NO AUTORUN") && app.c.deck.autorun_tier == 0);
    CHECK(choose("AUTORUN V1") && app.c.deck.autorun_tier == 1);
    CHECK(choose("AUTORUN V3") && app.c.deck.autorun_tier == 3);
    CHECK(choose("AUTORUN V2") && app.c.deck.autorun_tier == 2);
    CHECK(choose("GROUND") && !kit_has(0) && kit_has(1) && kit_has(2));
    CHECK(choose("GROUND") && kit_has(0));
    CHECK(choose("GROUND") && !hub_ui_clipped(&app));
    for (i = 0; i < 40 && !strstr(hub_ui_selected(&app), "BACK"); ++i) {
        CHECK(!hub_ui_clipped(&app));
        next_pick();
    }
    for (i = 0; i < BJ_SID_COUNT; ++i) {       /* every tune comes round */
        key(UI_LEFT);
        key(UI_OK);
        CHECK(!hub_ui_clipped(&app));
        tunes |= 1 << app.c.deck.sid_track;
        key(UI_RIGHT);
    }
    CHECK(tunes == (1 << BJ_SID_COUNT) - 1);
    key(UI_PREV_TAB);
    CHECK(app.screen == SCR_RIGS && choose("TIER 2"));
    CHECK(!kit_has(0) && kit_has(1) && kit_has(2));      /* room for two */
    CHECK(app.c.deck.attack_program == BJ_ATK_PIERCE &&
          app.c.deck.autorun_tier == 2);

    /* No way from here into a game that is not one. */
    for (i = 0; i < 10; ++i) {
        press("jmcp012345"[i]);
        CHECK(app.screen >= SCR_TRAIN && app.screen <= SCR_PROGS);
    }
    for (i = 0; i < 6; ++i) {
        key(UI_NEXT_TAB);
        CHECK(app.screen >= SCR_TRAIN && app.screen <= SCR_PROGS);
    }
    for (i = 0; i < 40 * 25; ++i) {
        if (i / 40 < 21 && i / 40 > 3) {       /* the tiles start games */
            continue;
        }
        hub_ui_click(&app, i % 40 * 8 + 4, i / 40 * 8 + 4);
        CHECK(app.screen >= SCR_TRAIN && app.screen <= SCR_PROGS);
    }
    for (i = 0; i < 4 && app.screen != SCR_TRAIN; ++i) {
        key(UI_BACK);
    }
    CHECK(app.screen == SCR_TRAIN && app.c.job.sec == 3);

    /* The dash: backed out of, crashed, and left half way. */
    CHECK(choose("BACKDOOR DASH"));
    CHECK(app.screen == SCR_MISSION && u->view == MV_HACK && u->sh.cfg.dash);
    CHECK(u->sh.cfg.sec_level == 3);
    seed = u->sh.cfg.prng_seed;
    key(UI_BACK);
    frames(1);
    CHECK(app.screen == SCR_TRAIN);
    key(UI_OK);                                /* still hammering it */
    CHECK(app.screen == SCR_TRAIN);
    frames(60);
    key(UI_OK);
    CHECK(app.screen == SCR_MISSION && u->sh.cfg.prng_seed != seed);
    frames(2);
    tap(BJ_IN_UP);
    CHECK(u->sh.phase == PHASE_RUN);
    for (i = 0; i < 8000 && u->sh.phase == PHASE_RUN; ++i) {
        frames(1);
    }
    CHECK(u->sh.phase == PHASE_RESULT);
    frames(120);
    key(UI_OK);
    CHECK(app.screen == SCR_TRAIN && strstr(app.log[HUB_LOG - 1], "DASH: "));
    frames(60);

    /* Every Sys-Op, to a win and to a loss, straight from round to round. */
    for (i = 0; i < DS_COUNT; ++i) {
        CHECK(choose_quietly(DUEL_NAME[i]) && !hub_ui_clipped(&app));
        bout(i, i & 1 ? DU_SYSOP : DU_YOU);
        CHECK(strstr(app.log[HUB_LOG - 1], i & 1 ? "BEAT YOU, 2-0" : "YOU BEAT"));
        CHECK(!app.c.trace);
        CHECK(!strcmp(hub_ui_selected(&app), DUEL_NAME[i]));
        frames(60);
    }

    /* Leaving in the middle of one. */
    CHECK(choose("BULWARK"));
    frames(3);
    key(UI_BACK);
    tap(BJ_IN_DOWN);
    tap(BJ_IN_FIRE);
    CHECK(app.screen == SCR_TRAIN);
    frames(60);
    CHECK(on_disk(before, sizeof before) == 0);          /* still no save */

    /* With a game: its own deck, and the file is left alone. */
    key(UI_BACK);
    CHECK(app.screen == SCR_TITLE);
    CHECK(choose("NEW GAME"));
    CHECK(!app.training || app.screen == SCR_CREATE);
    CHECK(choose("JACK IN"));
    CHECK(!app.training && app.screen == SCR_PHONE);
    app.c.deck.gear = PG_GEAR(GEAR_DECK, 3, BJ_COND_WORN);
    app.c.netrunner.level = 3;
    app.c.netrunner.xp = 0;
    app.c.job.seed = 0;
    key(UI_DOWN);
    CHECK(choose("SAVE AND QUIT"));
    CHECK(app.screen == SCR_TITLE && saved_matches());
    own = app.c;
    n = on_disk(before, sizeof before);
    CHECK(n);
    CHECK(choose("TRAINING"));
    CHECK(!app.loaner && app.c.job.sec == 6 &&
          app.c.deck.gear == own.deck.gear);
    CHECK(choose("BACKDOOR DASH"));
    frames(2);
    press('a');
    frames(60);
    key(UI_OK);
    CHECK(app.screen == SCR_TRAIN);
    frames(60);
    bout(DS_HIVE, DU_YOU);
    frames(60);

    /* A loaner and back: yours is as it was, with every program to try. */
    CHECK(!kit_has(1));
    key(UI_NEXT_TAB);
    CHECK(choose("TIER 5") && kit_has(0) && kit_has(1) && kit_has(2));
    CHECK(choose("YOUR OWN") && !hub_ui_clipped(&app));
    CHECK(app.c.deck.gear == own.deck.gear && !app.loaner);
    CHECK(app.c.netrunner.level == 3 && kit_has(0) && !kit_has(1));
    CHECK(app.c.deck.autorun_tier == own.deck.autorun_tier);
    key(UI_NEXT_TAB);
    CHECK(choose("CLOCK") && kit_has(1));
    key(UI_BACK);
    CHECK(app.screen == SCR_TRAIN);
    CHECK(on_disk(after, sizeof after) == n && !memcmp(before, after, n));
    key(UI_BACK);
    CHECK(choose("LOAD GAME"));
    CHECK(app.screen == SCR_PHONE && !app.training && saved_matches());
    CHECK(app.c.day == own.day && app.c.nuyen == own.nuyen);
    remove(SAVE);
    remove(SAVE_CFG);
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
    for (i = 0; i < 140000; ++i) {  /* the shops are three doors in */
        int k = keys[rand() % (sizeof keys / sizeof keys[0])];

        if (rand() % 20 == 0 && app.screen != SCR_CREATE) {
            hub_ui_key(&app, UI_CHAR, "jmcpwasd012345 "[rand() % 15]);
        } else if (rand() % 6 == 0) {
            hub_ui_click(&app, rand() % SCREEN_W, rand() % SCREEN_H);
        } else {
            hub_ui_key(&app, k, 0);
        }
        if (app.screen == SCR_MISSION) {       /* the deck needs time */
            if (rand() % 3 == 0) {
                hub_ui_key(&app, UI_CHAR, "aaapp+-cmvhet012345oo"[rand() % 21]);
            }
            app.pad_tapped = rand() % 4 ? 0 : BJ_IN_UP;
            for (n = (uint16_t)(rand() % 40); n; --n) {
                hub_ui_tick(&app);
            }
        }
        hub_ui_tick(&app);
        app.quit = 0;
        /* Random thumbs never reach .BIN: hand them a full dash. */
        if (app.screen == SCR_PREP && app.c.job.active && rand() % 8 == 0) {
            app.c.job.intel = INTEL_DONE | INTEL_MAPPED;
            app.c.job.data = BJ_MARKS;
        }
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
    remove(SAVE_CFG);
}

/* Every pair of implants fits the pages that name them. */
static void test_cyber_pages(void)
{
    Campaign *c = &app.c;
    int i, k, world, level;
    long named = 0;

    for (i = 0; i < CYB_COUNT; ++i) {
        CHECK(strlen(hub_cyber_name((uint8_t)i)) <= 12);
        CHECK(strlen(hub_cyber_what((uint8_t)i)) <= 24);
        CHECK(strrchr(hub_cyber_name((uint8_t)i), ' ') &&
              strlen(strrchr(hub_cyber_name((uint8_t)i), ' ')) <= 8);
        for (k = 0; k < i; ++k) {
            CHECK(strlen(hub_cyber_name((uint8_t)i)) +
                  strlen(hub_cyber_name((uint8_t)k)) + 1 <= 26);
        }
    }
    remove(SAVE);
    hub_ui_init(&app, SAVE, 21);
    CHECK(choose("NEW GAME"));
    CHECK(choose("JACK IN"));
    app.seat = 0;
    for (world = 0; world < 300; ++world) {
        c->world = (uint16_t)(world * 211);
        for (level = 1; level <= CAM_LEVEL_MAX; ++level) {
            memset(c->squad, 0, sizeof c->squad);
            memset(c->contacts, 0, sizeof c->contacts);
            campaign_hire(c, "KESTREL", (uint8_t)level);
            app.screen = SCR_MERC;
            app.cursor[SCR_MERC] = 0;
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            app.screen = SCR_CREW;
            app.cursor[SCR_CREW] = 2;
            CHECK(strstr(hub_ui_selected(&app), "KESTREL"));
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            campaign_fire(c, 0);
            app.screen = SCR_CALLS;
            app.cursor[SCR_CALLS] = 1;
            CHECK(strstr(hub_ui_selected(&app), "KESTREL"));
            CHECK(!hub_ui_clipped(&app) && hub_ui_all_visible(&app));
            named += campaign_cyber(c, "KESTREL", (uint8_t)level) != 0;
            hub_ui_draw(&app);
        }
    }
    CHECK(named == 300 * (CAM_LEVEL_MAX - 1));
}

/* All of it, or with two numbers every so many-th test from that one on:
 * "0 3", "1 3" and "2 3" can run side by side. */
int main(int argc, char **argv)
{
    static void (*const test[])(void) = {
        test_board,
        test_jobs_and_story,
        test_hiring,
        test_shops,
        test_software,
        test_screens,
        test_mission_screens,
        test_sysop,
#ifdef MIS_POD
        test_pod, test_gear,
#endif
        test_the_orders,
        test_leading,
        test_faces,
        test_garage,
        test_frame,
#ifdef CAM_POCKETS
        test_pocket_gear, test_pocket_fight,
#endif
        test_cache,
        test_replace,
        test_bar_waits,
        test_bar_drivers,
        test_recovery,
        test_best_win,
#ifdef CAM_SCENES
        test_reels, test_scenes,
#endif
        test_cyber_pages,
        test_options,
        test_pad,
        test_stick,
        test_training,
        test_random_play
    };
    int i, from = argc == 3 ? atoi(argv[1]) : 0;
    int step = argc == 3 && atoi(argv[2]) > 0 ? atoi(argv[2]) : 1;

    if (argc == 3) {
        snprintf(SAVE, sizeof SAVE, "build/test_hub%d.sav", from);
        snprintf(SAVE_CFG, sizeof SAVE_CFG, "%s.cfg", SAVE);
    }
    for (i = from; i < (int)(sizeof test / sizeof test[0]); i += step) {
        test[i]();
    }
    if (failures) {
        printf("%d hub checks failed\n", failures);
        return 1;
    }
    printf("all hub tests passed\n");
    return 0;
}
