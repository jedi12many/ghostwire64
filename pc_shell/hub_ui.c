/*
 * The Dead Drop's screens. Every screen is a list of rows: build() lays one
 * out from the campaign, hub_ui_key() moves through it and activate() acts.
 *
 * Layout on the 40x25 grid: status rail (row 0), screen title (1), list
 * (3-16), details of the selected row (17-21), key hints (22), log (23-24).
 */
#include "hub_ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "savefile.h"
#include "sid_audio.h"
#include "title.h"

#define COLS       40
#define LIST_ROW   3
#define LIST_ROWS  14
#define INFO_ROW   17
#define INFO_ROWS  5
#define MAX_ROWS   32
#define YEN        GLYPH_YEN

/* What a row does when chosen. */
enum {
    A_TEXT,                  /* not selectable                              */
    A_GO,                    /* arg: screen                                 */
    A_BACK,
    A_NEW, A_LOAD, A_QUIT,
    A_TITLE_TRACK, A_SCANLINES, A_STYLE,
    A_HANDLE, A_SKILL, A_DIFFICULTY, A_START,
    A_SLEEP, A_TITLE,
    A_OFFER,                 /* arg: board slot, HUB_OFFERS = story         */
    A_ACCEPT, A_DROP, A_ROLL,
    A_CATEGORY,              /* arg: GEAR_*                                 */
    A_CONDITION, A_BUY_GEAR, /* arg: tier                                   */
    A_BUY_ITEM, A_SELL,
    A_MOD, A_CHASSIS, A_REPAIR,          /* arg: where << 4 | index         */
    A_SOFTWARE, A_DAEMON, A_TRACK, A_PROGRAM,
    A_RECRUIT, A_DRIVER,
    A_MERC, A_DECK, A_DISMISS, A_SWAP,   /* arg: GEAR_*                     */
    A_EQUIP                  /* arg: stash slot                             */
};

typedef struct {
    char text[COLS + 1];
    uint8_t color;
    uint8_t act;
    uint8_t arg;
} Row;

typedef struct {
    const char *title;
    Row row[MAX_ROWS];
    int n;
    char info[INFO_ROWS][COLS + 1];
    uint8_t info_color[INFO_ROWS];
    int lines;
} Menu;

static Menu menu;            /* rebuilt on every use                        */

static const char *cond_name[3] = { "MINT", "WORN", "JUNK" };
static const char *corp_name[CORP_COUNT] = {
    "KUROGANE", "AETHER-SYNTH", "VANGUARD", "OMNI-BANK"
};
static const char *district_name[CORP_COUNT] = {
    "THE RUST SPRAWL", "NEON BAZAAR", "SILICON FOUNDRY", "THE SPIRE"
};
static const char *objective_name[OBJ_COUNT] = {
    "DATA SIPHON", "SERVER SABOTAGE", "ASSET HEIST", "VIP EXTRACT"
};
static const char *difficulty_name[DIFF_COUNT] = {
    "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
};
static const char *wheel_name[WHEEL_COUNT] = {
    "FLAKY ROOKIE", "CLOSE_SPOT", "DRIVE_CASUAL", "NO_ENTANGLEMENTS"
};
static const char *wheel_what[WHEEL_COUNT] = {
    "35% CHANCE OF TROUBLE ON A JOB",
    "+2 SCOUT ROLL, +4 MU REMOTE RAM",
    "+1 SCOUT ROLL, -25% TRACE",
    "BLOCKS ONE NATURAL 1, -15% TRACE"
};
static const char *daemon_name[BJ_DMN_COUNT] = {
    "GROUND_SLAM", "CLOCK_SLIP", "PHASE_DASH"
};
static const char *program_name[BJ_ATK_COUNT] = {
    "PULSE_SHOT", "PIERCE_BEAM", "ARC_WAVE"
};
static const char *track_name[SID_TRACK_ALL] = {
    "NEON_DRIFT.SID", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID",
    "SFX ONLY", "COBALT_WALK.SID"
};
static const char *mod_what[4] = {
    "+2 SCOUT ROLL", "+6 MU REMOTE RAM, -10% TRACE",
    "-25% TRACE, +1 SCOUT ROLL", "RECOVERS HALF A LOST VAULT"
};
static const char *item_what[ITEM_COUNT] = {
    "RESTORES ONE CONDITION STEP (GARAGE)",
    "12 EMP DAMAGE, STUNS MACHINES",
    "10 AREA DAMAGE, STRIPS 2 ARMOR",
    "+10 MU OF RAM IN THE MIDDLE OF A JOB",
    "BREAKS INTO AIR-GAPPED SUBNETS",
    "SUPPRESSES TURRETS AND BOTS",
    "SQUAD TOOL: -2 ARMOR ON MACHINES"
};

/* --- building rows -------------------------------------------------------- */

static void add(int act, int arg, int color, const char *fmt, ...)
{
    Row *r;
    va_list ap;

    if (menu.n >= MAX_ROWS) {
        return;
    }
    r = &menu.row[menu.n++];
    va_start(ap, fmt);
    vsnprintf(r->text, sizeof r->text, fmt, ap);
    va_end(ap);
    r->act = (uint8_t)act;
    r->arg = (uint8_t)arg;
    r->color = (uint8_t)color;
}

#define TEXT(color, ...) add(A_TEXT, 0, color, __VA_ARGS__)
#define BLANK()          add(A_TEXT, 0, C_BLACK, "%s", "")
#define BACK()           add(A_BACK, 0, C_LBLUE, "%s", "< BACK")

static void info(int color, const char *fmt, ...)
{
    va_list ap;

    if (menu.lines >= INFO_ROWS) {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(menu.info[menu.lines], sizeof menu.info[0], fmt, ap);
    va_end(ap);
    menu.info_color[menu.lines++] = (uint8_t)color;
}

/* A row's price, or "-" colouring when it is out of reach. */
static int afford(const HubApp *app, uint32_t price)
{
    return app->c.nuyen >= price ? C_WHITE : C_MGREY;
}

static int cond_color(uint8_t gear)
{
    int c = PG_GEAR_COND(gear);

    return c == BJ_COND_MINT ? C_WHITE : c == BJ_COND_WORN ? C_YELLOW : C_LRED;
}

static int stash_count(const Campaign *c)
{
    int i, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        n += c->stash[i] != 0;
    }
    return n;
}

static int crew_count(const Campaign *c)
{
    int i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n += c->squad[i].level != 0;
    }
    return n;
}

/* The offer behind a board row. */
static int board_offer(const Campaign *c, int slot, Offer *o)
{
    if (slot == HUB_OFFERS) {
        return hub_story_offer(c, o);
    }
    return hub_offer(c, (uint8_t)slot, o);
}

static int same_job(const Campaign *c, const Offer *o)
{
    return c->job.active && c->job.story == o->story &&
           c->job.seed == o->seed && c->job.sec == o->sec &&
           c->job.fixer == o->fixer;
}

/* Contract details under the list: what it is and what you keep. */
static void money_info(const Campaign *c, const Offer *o)
{
    uint32_t pay = hub_pay(c, o->sec);
    unsigned fixer = hub_fixer_cut(o->fixer);
    unsigned crew = campaign_payroll_pct(c);

    info(C_YELLOW, "PAY " YEN "%lu  FIXER %u%%  CREW %u%%",
         (unsigned long)pay, fixer, crew);
    info(C_LGREEN, "YOU KEEP ABOUT " YEN "%lu",
         (unsigned long)(pay - pay * fixer / 100 - pay * crew / 100));
}

/* --- the screens ---------------------------------------------------------- */

/* title.c draws this one; the rows are what the keys move through. */
static void build_title(void)
{
    menu.title = "";
    add(A_NEW, 0, C_WHITE, "NEW GAME");
    add(A_LOAD, 0, C_WHITE, "LOAD GAME");
    add(A_GO, SCR_OPTIONS, C_WHITE, "OPTIONS");
}

static void build_options(HubApp *app, int selected)
{
    menu.title = "OPTIONS";
    add(A_DIFFICULTY, 0, C_WHITE, "DIFFICULTY  < %s >",
        difficulty_name[app->difficulty]);
    add(A_TITLE_TRACK, 0, C_WHITE, "SID TRACK   < %s >",
        app->title_track == BJ_SID_SFX_ONLY ? "OFF"
                                            : track_name[app->title_track]);
    add(A_SCANLINES, 0, C_WHITE, "SCANLINES   < %s >",
        app->scanlines ? "ON" : "OFF");
    add(A_STYLE, 0, C_WHITE, "TITLE       < %s >",
        app->title_style == TITLE_C64 ? "COMMODORE 64" : "PC SHELL");
    BLANK();
    TEXT(C_LBLUE, "CONTROLS");
    TEXT(C_MGREY, "ARROWS MOVE, ENTER PICKS, ESC BACK");
    TEXT(C_MGREY, "F2 WINDOW SIZE. MOUSE AND PAD WORK.");
    BLANK();
    add(A_QUIT, 0, C_LRED, "QUIT GAME");
    BACK();
    if (menu.row[selected].act == A_DIFFICULTY) {
        info(C_MGREY, "WHAT A NEW GAME STARTS WITH.");
    } else if (menu.row[selected].act == A_TITLE_TRACK) {
        info(C_MGREY, "PLAYS ON THE TITLE SCREEN.");
    }
}

static void build_create(HubApp *app, int selected)
{
    menu.title = "WHO ARE YOU?";
    TEXT(C_CYAN, "YOU ARE THE NETRUNNER. YOU WATCH FROM");
    TEXT(C_CYAN, "THE VAN AND HACK. YOUR CREW FIGHTS.");
    BLANK();
    add(A_HANDLE, 0, C_WHITE, "HANDLE      %s%s", app->handle,
        selected == 3 && strlen(app->handle) < CAM_NAME_LEN - 1 ? "_" : "");
    add(A_SKILL, 0, C_WHITE, "EDGE        < %s >",
        app->skill == BJ_SKILL_RIG_JOCKEY ? "RIG-JOCKEY"
                                          : "CARRIER STABILIZER");
    add(A_DIFFICULTY, 0, C_WHITE, "DIFFICULTY  < %s >",
        difficulty_name[app->difficulty]);
    BLANK();
    add(A_START, 0, C_LGREEN, app->confirm == A_START
        ? "PRESS AGAIN: ERASE THE OLD GAME" : "JACK IN");
    BACK();

    if (menu.row[selected].act == A_HANDLE) {
        info(C_WHITE, "TYPE YOUR HANDLE. BACKSPACE ERASES.");
    } else if (menu.row[selected].act == A_SKILL) {
        info(C_WHITE, app->skill == BJ_SKILL_RIG_JOCKEY
             ? "ARENA RIG-JOCKEY: +40 THRUST FUEL"
             : "CARRIER STABILIZER: WIDER PLATEAUS");
        info(C_MGREY, "LEFT / RIGHT TO CHANGE");
    } else if (menu.row[selected].act == A_DIFFICULTY) {
        info(C_WHITE, "PAY, ENEMIES AND HACK DIFFICULTY");
        info(C_MGREY, "LEFT / RIGHT TO CHANGE");
    } else if (app->has_save) {
        info(C_LRED, "A NEW GAME REPLACES YOUR SAVED GAME.");
    }
}

static void build_hub(HubApp *app)
{
    const Campaign *c = &app->c;
    static Offer story;

    menu.title = "THE DEAD DROP";
    TEXT(C_CYAN, "%s  L%u  REF %u", c->netrunner.handle, c->netrunner.level,
         c->netrunner.ref);
    if (c->job.active) {
        TEXT(C_LGREEN, "JOB: %s SEC %u, %s", corp_name[c->job.corp],
             c->job.sec, c->job.story ? "STORY" : hub_fixer_name(c->job.fixer));
    } else {
        TEXT(C_MGREY, "NO JOB ON THE BOOKS");
    }
    BLANK();
    add(A_GO, SCR_BOARD, C_WHITE, "CONTRACT BOARD%s",
        hub_story_offer(c, &story) && c->job.story == 0 ? "   * STORY" : "");
    add(A_GO, SCR_MARKET, C_WHITE, "SHADOW-MARKET");
    add(A_GO, SCR_GARAGE, C_WHITE, "SPARKY'S GARAGE");
    add(A_GO, SCR_PATCH, C_WHITE, "PATCH'S STALL");
    add(A_GO, SCR_RICK, C_WHITE, "SLICK-RICK'S BAR   CREW %d/%u",
        crew_count(c), campaign_seats(c));
    add(A_GO, SCR_CREW, C_WHITE, "CREW AND GEAR");
    add(A_SLEEP, 0, C_WHITE, "WAIT A DAY");
    BLANK();
    add(A_TITLE, 0, C_LBLUE, "SAVE AND QUIT TO TITLE");

    info(C_MGREY, "VAN: %s", hub_chassis_name(c->vehicle.chassis));
    info(C_MGREY, "DRIVER: %s", wheel_name[c->vehicle.wheelman]);
    info(C_MGREY, "DECK: %s %s", hub_gear_name(c->deck.gear),
         cond_name[PG_GEAR_COND(c->deck.gear)]);
    if (app->debug) {
        info(C_PURPLE, "DEBUG: F5 WIN JOB  F6 CASH  F7 CRED");
    }
}

static void build_board(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    static MissionDef m;
    Offer o;
    int i;

    menu.title = "CONTRACT BOARD";
    if (hub_story_offer(c, &o)) {
        add(A_OFFER, HUB_OFFERS, C_YELLOW, "* ACT %u: %s", o.story,
            STORY_ACTS[o.story - 1].title);
    } else if (c->story_done >= CAM_ACTS) {
        TEXT(C_LGREEN, "THE PROTOCOL IS BROKEN. YOU WON.");
    } else {
        TEXT(C_MGREY, "* ACT %u OPENS AT CRED %u", c->story_done + 1,
             STORY_ACTS[c->story_done].cred);
    }
    BLANK();
    TEXT(C_LBLUE, "BROKER     SEC TARGET           PAY");
    for (i = 0; i < HUB_OFFERS; ++i) {
        if (!hub_offer(c, (uint8_t)i, &o)) {
            TEXT(C_MGREY, "%-10s NOT DEALING WITH YOU YET",
                 hub_fixer_name(i == 2 ? FIXER_ZERA : FIXER_ZERO));
            continue;
        }
        add(A_OFFER, i, same_job(c, &o) ? C_LGREEN : C_WHITE,
            "%-10s %2u  %-12s %6u", hub_fixer_name(o.fixer), o.sec,
            corp_name[o.corp], hub_pay(c, o.sec));
    }
    BLANK();
    BACK();

    if (menu.row[selected].act == A_OFFER &&
        board_offer(c, menu.row[selected].arg, &o)) {
        if (o.story) {
            info(C_YELLOW, "STORY CONTRACT, SEC %u, %s", o.sec,
                 corp_name[o.corp]);
        } else {
            procgen_generate_mission(&m, o.corp, o.sec, o.seed);
            info(C_CYAN, "%s, %u ROOMS", objective_name[m.objective_type],
                 m.room_count);
            info(C_CYAN, "%s", district_name[m.district_id]);
        }
        money_info(c, &o);
        if (c->job.active) {
            info(C_LGREEN, same_job(c, &o) ? "THIS IS YOUR JOB."
                                           : "YOU ALREADY HAVE A JOB.");
        }
    }
}

static void build_brief(HubApp *app)
{
    const Campaign *c = &app->c;
    const Offer *o = &app->offer;
    static MissionDef m;
    int i;

    if (o->story) {
        const StoryAct *a = &STORY_ACTS[o->story - 1];
        int part = c->story_active ? c->story_part : 0;

        menu.title = a->title;
        for (i = 0; i < STORY_BRIEF_LINES && a->brief[i][0]; ++i) {
            TEXT(C_WHITE, "%s", a->brief[i]);
        }
        BLANK();
        TEXT(C_YELLOW, "PART %d OF %u: %s", part + 1, a->parts,
             a->part_name[part]);
        TEXT(C_CYAN, "%s", a->part_line[part]);
        BLANK();
        TEXT(C_LGREEN, "ACT BONUS " YEN "%u AND:", a->reward);
        TEXT(C_LGREEN, "%s", a->prize);
    } else {
        procgen_generate_mission(&m, o->corp, o->sec, o->seed);
        menu.title = "CONTRACT";
        TEXT(C_WHITE, "BROKER     %s", hub_fixer_name(o->fixer));
        TEXT(C_WHITE, "TARGET     %s", corp_name[o->corp]);
        TEXT(C_WHITE, "DISTRICT   %s", district_name[m.district_id]);
        TEXT(C_WHITE, "OBJECTIVE  %s", objective_name[m.objective_type]);
        TEXT(C_WHITE, "SECURITY   SEC %u, %u ROOMS", o->sec, m.room_count);
        TEXT(C_WHITE, "VAULT      " YEN "%u", m.vault_bonus);
        BLANK();
    }
    if (same_job(c, o)) {
        if (crew_count(c)) {
            add(A_ROLL, 0, C_LGREEN, "ROLL OUT");
        }
        add(A_DROP, 0, C_LRED, app->confirm == A_DROP ? "PRESS AGAIN TO DROP IT"
                                                      : "DROP THIS JOB");
    } else if (c->job.active) {
        TEXT(C_MGREY, "FINISH OR DROP YOUR JOB FIRST");
    } else {
        add(A_ACCEPT, 0, C_LGREEN, "TAKE THE JOB");
    }
    BACK();

    money_info(c, o);
    if (!crew_count(c)) {
        info(C_LRED, "YOU HAVE NO CREW. SEE SLICK-RICK.");
    }
}

static void build_market(void)
{
    menu.title = "SHADOW-MARKET";
    TEXT(C_CYAN, "NO RECEIPTS. NO REFUNDS.");
    BLANK();
    add(A_CATEGORY, GEAR_WEAPON, C_WHITE, "WEAPONS");
    add(A_CATEGORY, GEAR_ARMOR, C_WHITE, "ARMOR");
    add(A_CATEGORY, GEAR_DECK, C_WHITE, "CYBERDECKS");
    add(A_GO, SCR_ORDNANCE, C_WHITE, "ORDNANCE AND TOOLS");
    add(A_GO, SCR_SELL, C_WHITE, "SELL FROM THE STASH");
    BLANK();
    BACK();
    info(C_MGREY, "GEAR YOU BUY GOES TO YOUR STASH.");
    info(C_MGREY, "HAND IT OUT UNDER CREW AND GEAR.");
}

static void gear_info(uint8_t gear)
{
    static const int ram[5] = { 12, 16, 24, 32, 40 };
    static const int prog[5] = { 1, 1, 2, 2, 3 };
    static const int dmg[5] = { 6, 8, 10, 11, 15 };
    static const int pierce[5] = { 0, 0, 1, 2, 5 };
    int t = PG_GEAR_TIER(gear);

    switch (PG_GEAR_KIND(gear)) {
    case GEAR_WEAPON:
        info(C_WHITE, "DAMAGE %d  PIERCE %d", dmg[t - 1], pierce[t - 1]);
        break;
    case GEAR_ARMOR:
        info(C_WHITE, "ARMOR %d", t);
        break;
    default:
        info(C_WHITE, "%d MU  CPU +%d  PROG +%d", ram[t - 1], t - 1,
             prog[t - 1]);
        info(C_WHITE, "THRUST %d  DAEMONS %d", 40 + t * 20,
             t >= 4 ? 3 : t >= 2 ? 2 : 1);
        break;
    }
    info(cond_color(gear), "%s: %d TO D20 ROLLS%s",
         cond_name[PG_GEAR_COND(gear)], campaign_roll_mod(gear),
         PG_GEAR_COND(gear) == BJ_COND_JUNK ? ", GLITCHES" : "");
}

static void build_gear(HubApp *app, int selected)
{
    static const char *title[GEAR_KINDS] = { "WEAPONS", "ARMOR", "CYBERDECKS" };
    int tier;

    menu.title = title[app->kind];
    add(A_CONDITION, 0, C_CYAN, "CONDITION  < %s >", cond_name[app->cond]);
    BLANK();
    for (tier = 1; tier <= 5; ++tier) {
        uint8_t gear = PG_GEAR(app->kind, tier, app->cond);
        uint32_t price = hub_gear_price(gear);

        add(A_BUY_GEAR, tier, afford(app, price), "T%d %-18s " YEN "%6lu",
            tier, hub_gear_name(gear), (unsigned long)price);
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_BUY_GEAR) {
        gear_info(PG_GEAR(app->kind, menu.row[selected].arg, app->cond));
    } else {
        info(C_MGREY, "LEFT / RIGHT CHANGES THE CONDITION.");
    }
    info(C_MGREY, "STASH %d/%d", stash_count(&app->c), CAM_STASH_MAX);
}

static void build_ordnance(HubApp *app, int selected)
{
    int i;

    menu.title = "ORDNANCE AND TOOLS";
    TEXT(C_LBLUE, "ITEM                PRICE   HAVE");
    for (i = 0; i < ITEM_COUNT; ++i) {
        add(A_BUY_ITEM, i, afford(app, hub_item_price((uint8_t)i)),
            "%-16s " YEN "%6u     %u", hub_item_name((uint8_t)i),
            hub_item_price((uint8_t)i), app->c.items[i]);
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_BUY_ITEM) {
        info(C_WHITE, "%s", item_what[menu.row[selected].arg]);
    }
}

/* One row per stashed item of the given kind, or of any (GEAR_KINDS). */
static int stash_rows(const Campaign *c, int act, int kind, int with_price)
{
    int i, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        uint8_t g = c->stash[i];

        if (!g || (kind != GEAR_KINDS && PG_GEAR_KIND(g) != kind)) {
            continue;
        }
        if (with_price) {
            add(act, i, cond_color(g), "%-18s %s " YEN "%5lu",
                hub_gear_name(g), cond_name[PG_GEAR_COND(g)],
                (unsigned long)hub_sell_price(g));
        } else {
            add(act, i, cond_color(g), "%-18s %s", hub_gear_name(g),
                cond_name[PG_GEAR_COND(g)]);
        }
        ++n;
    }
    return n;
}

static void build_sell(HubApp *app)
{
    menu.title = "SELL FROM THE STASH";
    if (!stash_rows(&app->c, A_SELL, GEAR_KINDS, 1)) {
        TEXT(C_MGREY, "YOUR STASH IS EMPTY.");
    }
    BLANK();
    BACK();
    info(C_MGREY, "HALF PRICE. HANDOUT KIT IS WORTHLESS.");
}

static void build_garage(HubApp *app, int selected)
{
    static const uint8_t mods[4] = {
        VAN_SIGINT_DISH, VAN_TRUNK_MAINFRAME, VAN_FARADAY_HULL, VAN_LOOT_MULE
    };
    const Campaign *c = &app->c;
    int i, used = 0;

    menu.title = "SPARKY'S GARAGE";
    add(A_BUY_ITEM, ITEM_REPAIR_KIT, afford(app, 350),
        "BUY REPAIR KIT      " YEN "%5u  (%u)",
        hub_item_price(ITEM_REPAIR_KIT), c->items[ITEM_REPAIR_KIT]);
    add(A_GO, SCR_REPAIR, C_WHITE, "REPAIR SOMETHING");
    BLANK();
    TEXT(C_LBLUE, "VAN MODS");
    for (i = 0; i < 4; ++i) {
        if (c->vehicle.mods & mods[i]) {
            ++used;
            add(A_MOD, i, C_LGREEN, "%-16s FITTED", hub_mod_name(mods[i]));
        } else {
            add(A_MOD, i, afford(app, hub_mod_price(mods[i])),
                "%-16s " YEN "%6u", hub_mod_name(mods[i]),
                hub_mod_price(mods[i]));
        }
    }
    BLANK();
    if (c->vehicle.chassis < 4) {
        uint8_t next = (uint8_t)(c->vehicle.chassis + 1);

        add(A_CHASSIS, 0, afford(app, hub_chassis_price(next)),
            "UPGRADE: %-11s " YEN "%6u", hub_chassis_name(next),
            hub_chassis_price(next));
    } else {
        TEXT(C_LGREEN, "NOTHING BIGGER THAN YOUR APC.");
    }
    BACK();

    if (menu.row[selected].act == A_MOD) {
        info(C_WHITE, "%s", mod_what[menu.row[selected].arg]);
    } else if (menu.row[selected].act == A_CHASSIS) {
        info(C_WHITE, "MORE SEATS AND MOD SLOTS");
    }
    info(C_MGREY, "%s: %u SEATS, %d/%u MODS",
         hub_chassis_name(c->vehicle.chassis), campaign_seats(c), used,
         campaign_mod_slots(c));
}

static void build_repair(HubApp *app)
{
    const Campaign *c = &app->c;
    int i, before;

    menu.title = "REPAIR";
    TEXT(C_CYAN, "REPAIR KITS: %u", c->items[ITEM_REPAIR_KIT]);
    before = menu.n;
    if (PG_GEAR_COND(c->deck.gear)) {
        add(A_REPAIR, REPAIR_DECK << 4, cond_color(c->deck.gear),
            "DECK    %-18s %s", hub_gear_name(c->deck.gear),
            cond_name[PG_GEAR_COND(c->deck.gear)]);
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *m = &c->squad[i];

        if (m->level && PG_GEAR_COND(m->weapon)) {
            add(A_REPAIR, REPAIR_WEAPON << 4 | i, cond_color(m->weapon),
                "%-7.7s %-18s %s", m->name, hub_gear_name(m->weapon),
                cond_name[PG_GEAR_COND(m->weapon)]);
        }
        if (m->level && PG_GEAR_COND(m->armor)) {
            add(A_REPAIR, REPAIR_ARMOR << 4 | i, cond_color(m->armor),
                "%-7.7s %-18s %s", m->name, hub_gear_name(m->armor),
                cond_name[PG_GEAR_COND(m->armor)]);
        }
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        uint8_t g = c->stash[i];

        if (g && PG_GEAR_COND(g)) {
            add(A_REPAIR, REPAIR_STASH << 4 | i, cond_color(g),
                "STASH   %-18s %s", hub_gear_name(g),
                cond_name[PG_GEAR_COND(g)]);
        }
    }
    if (menu.n == before) {
        TEXT(C_LGREEN, "EVERYTHING IS MINT.");
    }
    BLANK();
    BACK();
    info(C_MGREY, "ONE KIT LIFTS ONE ITEM ONE STEP.");
}

static void build_patch(HubApp *app, int selected)
{
    int i;

    menu.title = "PATCH'S STALL";
    add(A_GO, SCR_LOADOUT, C_CYAN, "SET YOUR LOADOUT >");
    for (i = 0; i < HUB_SOFTWARE; ++i) {
        if (hub_owns(&app->c, (uint8_t)i)) {
            add(A_SOFTWARE, i, C_LGREEN, "%-18s OWNED", HUB_STOCK[i].name);
        } else {
            add(A_SOFTWARE, i, afford(app, HUB_STOCK[i].price),
                "%-18s " YEN "%5u", HUB_STOCK[i].name, HUB_STOCK[i].price);
        }
    }
    BACK();
    if (menu.row[selected].act == A_SOFTWARE) {
        info(C_WHITE, "%s", HUB_STOCK[menu.row[selected].arg].what);
    }
}

static void build_loadout(HubApp *app, int selected)
{
    static const char *button[BJ_DMN_COUNT] = { "DOWN ", "LEFT ", "RIGHT" };
    const Campaign *c = &app->c;
    int tier = campaign_deck_tier(c);
    int room = tier >= 4 ? 3 : tier >= 2 ? 2 : 1;
    int i;

    menu.title = "LOADOUT";
    TEXT(C_LBLUE, "DAEMONS: YOUR DECK RUNS %d", room);
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        const char *state = "NOT OWNED";
        int color = C_MGREY;

        if (c->deck.roms & (1u << (ROM_GROUND_SLAM + i))) {
            if (!c->deck.daemon_slots[i]) {
                state = "OFF";
                color = C_WHITE;
            } else if (room) {
                state = "LOADED";
                color = C_LGREEN;
                --room;
            } else {
                state = "NO ROOM";
                color = C_YELLOW;
            }
        }
        add(A_DAEMON, i, color, "%s %-12s %s", button[i], daemon_name[i],
            state);
    }
    BLANK();
    add(A_PROGRAM, 0, C_WHITE, "ATTACK  < %s >",
        program_name[c->deck.attack_program]);
    add(A_TRACK, 0, C_WHITE, "MUSIC   < %s >", track_name[c->deck.sid_track]);
    BLANK();
    TEXT(C_MGREY, "AUTORUN.SH V%u.0   SAFE_TRACE %s", c->deck.autorun_tier,
         c->deck.safe_trace ? "ON" : "OFF");
    BACK();
    info(C_MGREY, menu.row[selected].act == A_DAEMON
         ? "PRESS TO LOAD OR UNLOAD." : "PRESS TO CHANGE.");
}

static void build_rick(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    Recruit r;
    int i;

    menu.title = "SLICK-RICK'S BAR";
    TEXT(C_LBLUE, "MERCS        LVL  HP  ATK  CUT");
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(c, (uint8_t)i, &r);
        add(A_RECRUIT, i, r.taken ? C_MGREY : C_WHITE,
            "%-10s   L%u   %2u  +%u  %2u%%%s", r.name, r.level,
            campaign_max_hp(r.level), campaign_attack(r.level),
            campaign_cut_pct(r.level), r.taken ? " HIRED" : "");
    }
    BLANK();
    TEXT(C_LBLUE, "DRIVERS");
    for (i = -1; i < HUB_DRIVERS; ++i) {
        uint8_t w = i < 0 ? WHEEL_FLAKY : hub_driver(c, (uint8_t)i);

        if (c->vehicle.wheelman == w) {
            add(A_DRIVER, w, C_LGREEN, "%-17s YOURS", wheel_name[w]);
        } else {
            add(A_DRIVER, w, afford(app, hub_driver_fee(w)),
                "%-17s " YEN "%5u", wheel_name[w], hub_driver_fee(w));
        }
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_DRIVER) {
        info(C_WHITE, "%s", wheel_what[menu.row[selected].arg]);
    } else if (menu.row[selected].act == A_RECRUIT) {
        info(C_WHITE, "NO FEE UP FRONT. THEY TAKE A CUT.");
    }
    info(C_MGREY, "CREW %d/%u SEATS, TAKING %u%%", crew_count(c),
         campaign_seats(c), campaign_payroll_pct(c));
}

static void build_crew(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int i;

    menu.title = "CREW AND GEAR";
    TEXT(C_CYAN, "%s, NETRUNNER  L%u  XP %u", c->netrunner.handle,
         c->netrunner.level, c->netrunner.xp);
    BLANK();
    for (i = 0; i < campaign_seats(c); ++i) {
        const SquadMember *m = &c->squad[i];

        if (m->level) {
            add(A_MERC, i, C_WHITE, "%d %-10s L%u  HP %u/%u", i + 1, m->name,
                m->level, m->hp, campaign_max_hp(m->level));
        } else {
            TEXT(C_MGREY, "%d EMPTY SEAT", i + 1);
        }
    }
    BLANK();
    add(A_DECK, 0, cond_color(c->deck.gear), "DECK: %s %s",
        hub_gear_name(c->deck.gear), cond_name[PG_GEAR_COND(c->deck.gear)]);
    BLANK();
    BACK();
    if (menu.row[selected].act == A_MERC) {
        const SquadMember *m = &c->squad[menu.row[selected].arg];

        info(cond_color(m->weapon), "%s %s", hub_gear_name(m->weapon),
             cond_name[PG_GEAR_COND(m->weapon)]);
        info(cond_color(m->armor), "%s %s", hub_gear_name(m->armor),
             cond_name[PG_GEAR_COND(m->armor)]);
    } else if (menu.row[selected].act == A_DECK) {
        info(C_WHITE, "PRESS TO SWAP IN A DECK FROM THE STASH");
    }
    info(C_MGREY, "STASH %d/%d", stash_count(c), CAM_STASH_MAX);
}

static void build_merc(HubApp *app)
{
    const SquadMember *m = &app->c.squad[app->seat];

    menu.title = m->name;
    TEXT(C_CYAN, "LEVEL %u  XP %u  TAKES %u%%", m->level, m->xp,
         campaign_cut_pct(m->level));
    TEXT(C_WHITE, "HP %u/%u  ATTACK +%u", m->hp, campaign_max_hp(m->level),
         campaign_attack(m->level));
    TEXT(C_WHITE, "DAMAGE %u  PIERCE %u  ARMOR %u", campaign_damage(m),
         campaign_pierce(m), campaign_armor(m));
    BLANK();
    add(A_SWAP, GEAR_WEAPON, cond_color(m->weapon), "WEAPON: %s %s",
        hub_gear_name(m->weapon), cond_name[PG_GEAR_COND(m->weapon)]);
    add(A_SWAP, GEAR_ARMOR, cond_color(m->armor), "ARMOR:  %s %s",
        hub_gear_name(m->armor), cond_name[PG_GEAR_COND(m->armor)]);
    BLANK();
    add(A_DISMISS, 0, C_LRED, app->confirm == A_DISMISS
        ? "PRESS AGAIN TO DISMISS" : "DISMISS");
    BACK();
    info(C_MGREY, "PRESS A WEAPON OR ARMOR TO SWAP IT.");
}

static void build_pick(HubApp *app)
{
    static const char *title[GEAR_KINDS] = {
        "CHOOSE A WEAPON", "CHOOSE ARMOR", "CHOOSE A DECK"
    };

    menu.title = title[app->kind];
    if (!stash_rows(&app->c, A_EQUIP, app->kind, 0)) {
        TEXT(C_MGREY, "NOTHING SUITABLE IN THE STASH.");
        TEXT(C_MGREY, "THE SHADOW-MARKET SELLS IT.");
    }
    BLANK();
    BACK();
}

/* Lay the current screen out, keeping the cursor on a selectable row. */
static void build(HubApp *app)
{
    int pass, sel;

    /* Twice: the details depend on which row the cursor lands on. */
    for (pass = 0; pass < 2; ++pass) {
        sel = app->cursor[app->screen];
        memset(&menu, 0, sizeof menu);
        switch (app->screen) {
        case SCR_TITLE:    build_title(); break;
        case SCR_OPTIONS:  build_options(app, sel); break;
        case SCR_CREATE:   build_create(app, sel); break;
        case SCR_HUB:      build_hub(app); break;
        case SCR_BOARD:    build_board(app, sel); break;
        case SCR_BRIEF:    build_brief(app); break;
        case SCR_MARKET:   build_market(); break;
        case SCR_GEAR:     build_gear(app, sel); break;
        case SCR_ORDNANCE: build_ordnance(app, sel); break;
        case SCR_SELL:     build_sell(app); break;
        case SCR_GARAGE:   build_garage(app, sel); break;
        case SCR_REPAIR:   build_repair(app); break;
        case SCR_PATCH:    build_patch(app, sel); break;
        case SCR_LOADOUT:  build_loadout(app, sel); break;
        case SCR_RICK:     build_rick(app, sel); break;
        case SCR_CREW:     build_crew(app, sel); break;
        case SCR_MERC:     build_merc(app); break;
        default:           build_pick(app); break;
        }
        if (sel >= menu.n) {
            sel = menu.n - 1;
        }
        while (sel < menu.n && menu.row[sel].act == A_TEXT) {
            ++sel;
        }
        if (sel >= menu.n) {
            sel = menu.n - 1;
            while (sel > 0 && menu.row[sel].act == A_TEXT) {
                --sel;
            }
        }
        if (sel == app->cursor[app->screen]) {
            break;
        }
        app->cursor[app->screen] = (uint8_t)sel;
    }
}

/* --- acting --------------------------------------------------------------- */

static void say(HubApp *app, const char *fmt, ...)
{
    va_list ap;

    memcpy(app->log[0], app->log[1], sizeof app->log[0]);
    va_start(ap, fmt);
    vsnprintf(app->log[1], sizeof app->log[1], fmt, ap);
    va_end(ap);
}

/* What the title screen says about a saved game. */
static void summarize(HubApp *app, const Campaign *c)
{
    app->has_save = 1;
    app->save_act = (uint8_t)(c->story_done + 1);
    app->save_nuyen = c->nuyen;
    app->save_crew = (uint8_t)crew_count(c);
}

static void options_path(const HubApp *app, char *out, size_t cap)
{
    snprintf(out, cap, "%s.cfg", app->save_path);
}

static void save_options(const HubApp *app)
{
    char path[280];
    FILE *f;

    options_path(app, path, sizeof path);
    f = fopen(path, "w");
    if (f) {
        fprintf(f, "%u %u %u %u\n", app->difficulty, app->title_track,
                app->scanlines, app->title_style);
        fclose(f);
    }
}

static void load_options(HubApp *app)
{
    char path[280];
    unsigned diff, track, scan, style;
    FILE *f;

    options_path(app, path, sizeof path);
    f = fopen(path, "r");
    if (!f) {
        return;
    }
    if (fscanf(f, "%u %u %u %u", &diff, &track, &scan, &style) == 4 &&
        diff < DIFF_COUNT && track < SID_TRACK_ALL && scan < 2 &&
        style < TITLE_STYLES) {
        app->difficulty = (uint8_t)diff;
        app->title_track = (uint8_t)track;
        app->scanlines = (uint8_t)scan;
        app->title_style = (uint8_t)style;
    }
    fclose(f);
}

static void save(HubApp *app)
{
    if (savefile_write(app->save_path, &app->c)) {
        summarize(app, &app->c);
    } else {
        say(app, "SAVE FAILED!");
    }
}

/* Report a shop action, and keep the game if it changed anything. */
static void answer(HubApp *app, uint8_t result, const char *done)
{
    static const char *why[] = {
        "", "NOT ENOUGH NUYEN.", "NO ROOM FOR THAT.", "YOU HAVE IT ALREADY.",
        "NOTHING TO DO THERE.", "YOU HAVE A JOB ALREADY."
    };

    if (result == HUB_OK) {
        say(app, "%s", done);
        save(app);
    } else {
        say(app, "%s", why[result]);
    }
}

static void go(HubApp *app, int screen)
{
    app->screen = (uint8_t)screen;
    app->cursor[screen] = 0;
    app->scroll = 0;
    app->confirm = 0;
    app->note[0] = 0;
}

/* Return to a screen with its cursor where it was. */
static void back_to(HubApp *app, int screen)
{
    app->screen = (uint8_t)screen;
    app->scroll = 0;
    app->confirm = 0;
}

static void back(HubApp *app)
{
    static const uint8_t parent[SCR_COUNT] = {
        SCR_TITLE, SCR_TITLE, SCR_HUB, SCR_HUB, SCR_BOARD, SCR_HUB,
        SCR_MARKET, SCR_MARKET, SCR_MARKET, SCR_HUB, SCR_GARAGE, SCR_HUB,
        SCR_PATCH, SCR_HUB, SCR_HUB, SCR_CREW, SCR_MERC, SCR_TITLE,
        SCR_MISSION
    };

    if (app->screen == SCR_HUB || app->screen == SCR_TITLE) {
        return;              /* leaving is a deliberate row */
    }
    if (app->screen == SCR_PICK && app->kind == GEAR_DECK) {
        back_to(app, SCR_CREW);
        return;
    }
    back_to(app, parent[app->screen]);
}

static void start_game(HubApp *app)
{
    campaign_new(&app->c, app->handle, app->skill, app->difficulty,
                 app->new_seed);
    memset(app->cursor, 0, sizeof app->cursor);
    go(app, SCR_HUB);
    say(app, "WELCOME TO THE DEAD DROP, %s.", app->c.netrunner.handle);
    say(app, "HIRE A CREW. THEN TAKE A JOB.");
    save(app);
}

static void load_game(HubApp *app)
{
    int result = savefile_read(app->save_path, &app->c);

    if (result != CAM_LOAD_OK) {
        app->has_save = 0;
        snprintf(app->note, sizeof app->note, "SAVE IS UNREADABLE");
        return;
    }
    memset(app->cursor, 0, sizeof app->cursor);
    go(app, SCR_HUB);
    say(app, "WELCOME BACK, %s.", app->c.netrunner.handle);
}

/* Left and right change the value on a row; OK steps it forward. */
static int adjust(HubApp *app, int act, int step)
{
    switch (act) {
    case A_TITLE_TRACK:
        app->title_track = (uint8_t)((app->title_track + SID_TRACK_ALL +
                                      step) % SID_TRACK_ALL);
        save_options(app);
        return 1;
    case A_SCANLINES:
        app->scanlines = !app->scanlines;
        save_options(app);
        return 1;
    case A_STYLE:
        app->title_style = (uint8_t)((app->title_style + 1) % TITLE_STYLES);
        save_options(app);
        return 1;
    case A_SKILL:
        app->skill = app->skill == BJ_SKILL_RIG_JOCKEY
            ? BJ_SKILL_CARRIER_STAB : BJ_SKILL_RIG_JOCKEY;
        return 1;
    case A_DIFFICULTY:
        app->difficulty = (uint8_t)((app->difficulty + DIFF_COUNT + step) %
                                    DIFF_COUNT);
        if (app->screen == SCR_OPTIONS) {
            save_options(app);
        }
        return 1;
    case A_CONDITION:
        app->cond = (uint8_t)((app->cond + 3 + step) % 3);
        return 1;
    case A_PROGRAM:
        hub_next_program(&app->c);
        save(app);
        return 1;
    case A_TRACK:
        hub_next_track(&app->c);
        save(app);
        return 1;
    default:
        return 0;
    }
}

static void activate(HubApp *app, const Row *r)
{
    static const uint8_t mods[4] = {
        VAN_SIGINT_DISH, VAN_TRUNK_MAINFRAME, VAN_FARADAY_HULL, VAN_LOOT_MULE
    };
    Campaign *c = &app->c;

    if (adjust(app, r->act, 1)) {
        return;
    }
    switch (r->act) {
    case A_GO:
        go(app, r->arg);
        break;
    case A_BACK:
        back(app);
        break;
    case A_NEW:
        app->handle[0] = 0;
        go(app, SCR_CREATE);
        app->cursor[SCR_CREATE] = 3;              /* the handle */
        break;
    case A_LOAD:
        if (app->has_save) {
            load_game(app);
        } else {
            snprintf(app->note, sizeof app->note, "NOTHING TO LOAD");
        }
        break;
    case A_QUIT:
        app->quit = 1;
        break;
    case A_HANDLE:
        ++app->cursor[SCR_CREATE];
        break;
    case A_START:
        if (app->has_save && app->confirm != A_START) {
            app->confirm = A_START;
        } else {
            start_game(app);
        }
        break;
    case A_SLEEP:
        hub_next_day(c);
        say(app, "DAY %u. NEW WORK, NEW FACES.", c->day);
        save(app);
        break;
    case A_TITLE:
        save(app);
        go(app, SCR_TITLE);
        break;
    case A_OFFER:
        if (board_offer(c, r->arg, &app->offer)) {
            go(app, SCR_BRIEF);
            app->cursor[SCR_BRIEF] = 255;         /* settle on an action */
            build(app);
            /* The first of the actions: take it, or roll out. */
            while (app->cursor[SCR_BRIEF] > 0 &&
                   menu.row[app->cursor[SCR_BRIEF] - 1].act != A_TEXT) {
                --app->cursor[SCR_BRIEF];
            }
        }
        break;
    case A_ACCEPT:
        answer(app, hub_accept(c, &app->offer), "JOB TAKEN.");
        break;
    case A_DROP:
        if (app->confirm != A_DROP) {
            app->confirm = A_DROP;
        } else {
            hub_drop_job(c);
            app->confirm = 0;
            say(app, "JOB DROPPED.");
            save(app);
        }
        break;
    case A_ROLL:
        mission_ui_begin(&app->mission, c);
        app->screen = SCR_MISSION;
        app->confirm = 0;
        save(app);                       /* the dice have moved on */
        break;
    case A_CATEGORY:
        app->kind = r->arg;
        go(app, SCR_GEAR);
        app->cursor[SCR_GEAR] = 2;
        break;
    case A_BUY_GEAR:
        answer(app, hub_buy_gear(c, PG_GEAR(app->kind, r->arg, app->cond)),
               "BOUGHT. IT IS IN YOUR STASH.");
        break;
    case A_BUY_ITEM:
        answer(app, hub_buy_item(c, r->arg), "BOUGHT.");
        break;
    case A_SELL:
        answer(app, hub_sell(c, r->arg), "SOLD.");
        break;
    case A_MOD:
        answer(app, hub_buy_mod(c, mods[r->arg]), "SPARKY BOLTS IT ON.");
        break;
    case A_CHASSIS:
        answer(app, hub_upgrade_chassis(c), "NEW WHEELS.");
        break;
    case A_REPAIR:
        if (!c->items[ITEM_REPAIR_KIT]) {
            say(app, "BUY A REPAIR KIT FIRST.");
        } else {
            answer(app, hub_repair(c, r->arg >> 4, r->arg & 15), "REPAIRED.");
        }
        break;
    case A_SOFTWARE:
        answer(app, hub_buy_software(c, r->arg), "PATCH BURNS IT TO A CART.");
        break;
    case A_DAEMON:
        answer(app, hub_toggle_daemon(c, r->arg), "LOADOUT CHANGED.");
        break;
    case A_RECRUIT:
        answer(app, hub_hire_recruit(c, r->arg), "THEY'RE IN.");
        break;
    case A_DRIVER:
        answer(app, hub_hire_driver(c, r->arg), "YOU HAVE A NEW DRIVER.");
        break;
    case A_MERC:
        app->seat = r->arg;
        go(app, SCR_MERC);
        break;
    case A_DECK:
        app->kind = GEAR_DECK;
        go(app, SCR_PICK);
        break;
    case A_SWAP:
        app->kind = r->arg;
        go(app, SCR_PICK);
        break;
    case A_DISMISS:
        if (app->confirm != A_DISMISS) {
            app->confirm = A_DISMISS;
        } else if (campaign_fire(c, app->seat)) {
            say(app, "THEY WALK.");
            save(app);
            back_to(app, SCR_CREW);
        } else {
            app->confirm = 0;
            say(app, "MAKE ROOM IN THE STASH FIRST.");
        }
        break;
    case A_EQUIP:
        if (campaign_equip(c, r->arg, app->seat)) {
            say(app, "EQUIPPED.");
            save(app);
            back(app);
        }
        break;
    default:
        break;
    }
}

/* --- testing shortcuts ---------------------------------------------------- */

/* Stands in for the Phase 3 mission: the job succeeds and pays out. */
static void debug_win(HubApp *app)
{
    Campaign *c = &app->c;
    uint32_t pay, share;

    if (!c->job.active) {
        say(app, "[DEBUG] NO JOB TO WIN.");
        return;
    }
    pay = hub_pay(c, c->job.sec);
    share = pay - pay * hub_fixer_cut(c->job.fixer) / 100 -
            pay * campaign_payroll_pct(c) / 100;
    c->nuyen += share;
    campaign_contract_won(c, c->job.sec);
    say(app, "[DEBUG] JOB WON, " YEN "%lu.", (unsigned long)share);
    if (c->job.story &&
        campaign_story_part_won(c, STORY_ACTS[c->job.story - 1].parts)) {
        say(app, "[DEBUG] ACT %u COMPLETE.", c->job.story);
    }
    hub_drop_job(c);
    hub_next_day(c);
    save(app);
}

/* --- out on the job ------------------------------------------------------- */

/* Keep the game once the job is settled, and come home when told. */
static void after_mission(HubApp *app, uint8_t view_before)
{
    const Tally *t = &app->mission.tally;

    if (view_before != MV_TALLY && app->mission.view == MV_TALLY) {
        say(app, t->won ? "JOB DONE." : "THE JOB WENT BAD.");
        if (t->act_done) {
            say(app, "ACT %u COMPLETE.", t->act_done);
        }
        save(app);
    }
    if (app->mission.done) {
        app->mission.done = 0;
        app->screen = SCR_HUB;
        app->cursor[SCR_HUB] = 0;
        app->scroll = 0;
    }
}

/* --- input ---------------------------------------------------------------- */

void hub_ui_init(HubApp *app, const char *save_path, uint16_t new_seed)
{
    static Campaign probe;

    memset(app, 0, sizeof *app);
    app->save_path = save_path;
    app->new_seed = new_seed;
    app->skill = BJ_SKILL_CARRIER_STAB;
    app->difficulty = DIFF_NORMAL;
    app->title_track = SID_TRACK_COBALT;
    app->scanlines = 1;
    load_options(app);
    if (savefile_read(save_path, &probe) == CAM_LOAD_OK) {
        summarize(app, &probe);
    }
    say(app, "DECK ONLINE.");
}

void hub_ui_key(HubApp *app, int key, char ch)
{
    Row *r;
    int sel, step;
    size_t len;

    if (app->screen == SCR_MISSION) {
        uint8_t before = app->mission.view;

        mission_ui_key(&app->mission, &app->c, key, ch);
        after_mission(app, before);
        return;
    }

    build(app);
    sel = app->cursor[app->screen];
    r = &menu.row[sel];

    switch (key) {
    case UI_UP:
    case UI_DOWN:
        step = key == UI_UP ? menu.n - 1 : 1;
        do {
            sel = (sel + step) % menu.n;
        } while (menu.row[sel].act == A_TEXT);
        app->cursor[app->screen] = (uint8_t)sel;
        app->confirm = 0;
        app->note[0] = 0;
        break;
    case UI_LEFT:
    case UI_RIGHT:
        adjust(app, r->act, key == UI_LEFT ? -1 : 1);
        break;
    case UI_OK:
        activate(app, r);
        break;
    case UI_BACK:
        if (app->screen == SCR_CREATE) {
            go(app, SCR_TITLE);
        } else {
            back(app);
        }
        break;
    case UI_CHAR:
        if (app->screen == SCR_TITLE) {
            /* 1-3 pick a line outright; W, S and space also work. */
            if (ch >= '1' && ch < '1' + TITLE_ITEMS) {
                app->cursor[SCR_TITLE] = (uint8_t)(ch - '1');
                hub_ui_key(app, UI_OK, 0);
            } else if (ch == 'w' || ch == 'W') {
                hub_ui_key(app, UI_UP, 0);
            } else if (ch == 's' || ch == 'S') {
                hub_ui_key(app, UI_DOWN, 0);
            } else if (ch == ' ') {
                hub_ui_key(app, UI_OK, 0);
            }
            break;
        }
        len = strlen(app->handle);
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 32);
        }
        /* The font stops at '_'. */
        if (app->screen == SCR_CREATE && r->act == A_HANDLE &&
            len < CAM_NAME_LEN - 1 && ch >= ' ' && ch <= '_') {
            app->handle[len] = ch;
            app->handle[len + 1] = 0;
        }
        break;
    case UI_ERASE:
        len = strlen(app->handle);
        if (app->screen == SCR_CREATE && r->act == A_HANDLE && len) {
            app->handle[len - 1] = 0;
        }
        break;
    case UI_DEBUG_WIN:
    case UI_DEBUG_CASH:
    case UI_DEBUG_CRED:
        if (!app->debug || app->screen == SCR_TITLE ||
            app->screen == SCR_CREATE || app->screen == SCR_OPTIONS) {
            break;
        }
        if (key == UI_DEBUG_WIN) {
            debug_win(app);
            back_to(app, SCR_HUB);
        } else if (key == UI_DEBUG_CASH) {
            app->c.nuyen += 5000;
            say(app, "[DEBUG] +" YEN "5000.");
            save(app);
        } else {
            app->c.cred = (uint16_t)(app->c.cred + 10);
            say(app, "[DEBUG] CRED %u.", app->c.cred);
            save(app);
        }
        break;
    default:
        break;
    }
}

void hub_ui_hover(HubApp *app, int x, int y)
{
    int i;

    if (app->screen != SCR_TITLE) {
        return;
    }
    i = title_hit(app, x, y);
    if (i >= 0 && app->cursor[SCR_TITLE] != i) {
        app->cursor[SCR_TITLE] = (uint8_t)i;
        app->note[0] = 0;
    }
}

void hub_ui_tick(HubApp *app)
{
    ++app->tick;
    if (app->screen == SCR_MISSION) {
        uint8_t before = app->mission.view;

        mission_ui_frame(&app->mission, &app->c, app->pad_held,
                         app->pad_tapped);
        after_mission(app, before);
    }
    app->pad_tapped = 0;
}

void hub_ui_click(HubApp *app, int x, int y)
{
    int i = y / 8 - LIST_ROW + app->scroll;

    if (app->screen == SCR_TITLE) {
        if (title_hit(app, x, y) >= 0) {
            hub_ui_hover(app, x, y);
            hub_ui_key(app, UI_OK, 0);
        }
        return;
    }
    if (app->screen == SCR_MISSION) {
        uint8_t before = app->mission.view;

        mission_ui_click(&app->mission, &app->c, x, y);
        after_mission(app, before);
        return;
    }
    build(app);
    if (x < 0 || x >= SCREEN_W || y < LIST_ROW * 8 ||
        y >= (LIST_ROW + LIST_ROWS) * 8 || i >= menu.n ||
        menu.row[i].act == A_TEXT) {
        return;
    }
    if (app->cursor[app->screen] != i) {
        app->confirm = 0;
        app->cursor[app->screen] = (uint8_t)i;
    }
    hub_ui_key(app, UI_OK, 0);
}

const char *hub_ui_selected(HubApp *app)
{
    if (app->screen == SCR_MISSION) {
        return mission_ui_selected(&app->mission, &app->c);
    }
    build(app);
    return menu.row[app->cursor[app->screen]].text;
}

/* --- drawing -------------------------------------------------------------- */

static void line(int row, const char *s, int fg, int bg)
{
    char buf[COLS + 1];

    snprintf(buf, sizeof buf, "%-40.40s", s);
    gfx_cells(0, row, buf, fg, bg);
}

static void status_rail(const HubApp *app)
{
    const Campaign *c = &app->c;
    char buf[24];

    line(0, "GHOSTWIRE//64", C_WHITE, C_BLUE);
    if (app->screen == SCR_CREATE || app->screen == SCR_OPTIONS) {
        return;
    }
    snprintf(buf, sizeof buf, "D%u", c->day);
    gfx_cells(14, 0, buf, C_LGREY, C_BLUE);
    snprintf(buf, sizeof buf, "CR%u", c->cred);
    gfx_cells(20, 0, buf, C_CYAN, C_BLUE);
    snprintf(buf, sizeof buf, YEN "%lu", (unsigned long)c->nuyen);
    gfx_cells(26, 0, buf, C_YELLOW, C_BLUE);
    snprintf(buf, sizeof buf, "T%3u%%", c->trace);
    gfx_cells(35, 0, buf, c->trace >= 60 ? C_LRED : C_LBLUE, C_BLUE);
}

void hub_ui_draw(HubApp *app)
{
    int i, sel, shown;

    if (app->screen == SCR_MISSION) {
        mission_ui_draw(&app->mission, &app->c);
        return;
    }
    build(app);
    sel = app->cursor[app->screen];

    /* Keep the cursor in view, with any heading above it. */
    if (menu.n <= LIST_ROWS) {
        app->scroll = 0;
    } else {
        if (sel < app->scroll) {
            app->scroll = (uint8_t)sel;
        }
        if (sel >= app->scroll + LIST_ROWS) {
            app->scroll = (uint8_t)(sel - LIST_ROWS + 1);
        }
    }

    gfx_noclip();
    if (app->screen == SCR_TITLE) {
        title_draw(app, sel);
        return;
    }
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_BLACK);
    status_rail(app);
    line(1, "", C_BLACK, C_LBLUE);
    gfx_cells((COLS - (int)strlen(menu.title)) / 2, 1, menu.title, C_BLACK,
              C_LBLUE);

    shown = menu.n - app->scroll;
    for (i = 0; i < LIST_ROWS && i < shown; ++i) {
        const Row *r = &menu.row[app->scroll + i];
        char buf[COLS + 1];

        snprintf(buf, sizeof buf, " %.39s", r->text);
        if (app->scroll + i == sel) {
            line(LIST_ROW + i, buf, C_BLACK,
                 r->color == C_MGREY ? C_LGREY : C_LBLUE);
        } else {
            gfx_cells(0, LIST_ROW + i, buf, r->color, C_BLACK);
        }
    }

    gfx_rect(0, INFO_ROW * 8 - 4, SCREEN_W, 1, C_BLUE);
    for (i = 0; i < menu.lines; ++i) {
        gfx_cells(1, INFO_ROW + i, menu.info[i], menu.info_color[i], C_BLACK);
    }

    line(22, app->screen == SCR_CREATE ? "UP/DOWN  ENTER  ESC BACK"
                                       : "UP/DOWN  ENTER PICK  ESC BACK",
         C_WHITE, C_BLUE);
    gfx_cells(0, 23, app->log[0], C_LBLUE, C_BLACK);
    gfx_cells(0, 24, app->log[1], C_LGREEN, C_BLACK);
}
