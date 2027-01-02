/*
 * The Dead Drop's screens. Every screen is a list of rows: build() lays one
 * out from the campaign, hub_ui_key() moves through it and activate() acts.
 *
 * In the game they sit in the same frame as a job (hud.c): the list in the
 * middle pane, an icon on every row, details under it. The two screens reached
 * from the title, before there is a game, keep a plain 40-column layout: a
 * status row, the title, the list, details, key hints and the log.
 */
#include "hub_ui.h"
#include "hub_tiles.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "deaddrop.h"
#include "garage.h"
#include "gfx.h"
#include "hud.h"
#include "portrait.h"
#include "savefile.h"
#include "sid_audio.h"
#include "title.h"

#define PANE_COLS  26
#define LIST_ROW   3         /* the plain layout                            */
#define LIST_ROWS  14
#define INFO_ROW   17
#define PANE_LIST_Y 8        /* under the title bar, pane-local             */
#define YEN        GLYPH_YEN

static Menu menu;            /* rebuilt on every use                        */

HUB_OWN const char *cond_name[3] = { "MINT", "FAIR", "JUNK" };
HUB_OWN const char *corp_name[CORP_COUNT] = {
    "KUROGANE", "AETHER-SYNTH", "VANGUARD", "OMNI-BANK"
};
/* For a fixer's columns, and the top of the screen. */
HUB_OWN const char *short_corp[CORP_COUNT] = {
    "KUROGANE", "AETHER", "VANGUARD", "OMNIBANK"
};
static const char *fixer_what[HUB_FIXERS] = {
    "STREET BROKER.",
    "SHADOW-DOC.",
    "ONLY A TERMINAL."
};
/* How they pay, next to each other, and once you have done right by them. */
HUB_OWN const char *fixer_pays(const Campaign *c, uint8_t f)
{
    static const char *how[HUB_FIXERS] = { "FAIR", "LITTLE", "BEST" };

    (void)c;
    return campaign_favor(c, f) ? "YOU EXTRA" : how[f % HUB_FIXERS];
}

/* The names their portraits go by. */
HUB_OWN const char *fixer_face[HUB_FIXERS] = { "VEX", "ZERA", "ZERO" };
HUB_OWN const char *district_name[CORP_COUNT] = {
    "THE RUST SPRAWL", "NEON BAZAAR", "SILICON FOUNDRY", "THE SPIRE"
};
HUB_OWN const char *objective_name[OBJ_COUNT] = {
    "DATA SIPHON", "SERVER SABOTAGE", "ASSET HEIST", "VIP EXTRACT"
};
const char *hub_ui_corp(uint8_t corp)
{
    return corp_name[corp % CORP_COUNT];
}

const char *hub_ui_objective(uint8_t kind)
{
    return objective_name[kind % OBJ_COUNT];
}

static const char *difficulty_name[DIFF_COUNT] = {
    "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
};
/* By DRV_* bit. */
static const char *trait_what[DRV_TRAITS] = {
    "+10% HEAD START, +4 MU",
    "+5% START, LESS TRACE",
    "+5% START, +2 MU, LESS TRACE, EATS A FUMBLE",
    "A PULL-OUT STILL PAYS 1/4",
    "1/4 OFF VANS AND MODS",
    "TAKES 5% MORE OF THE PAY",
    "BILLS YOU " YEN "150 EVERY JOB",
    "THEIR HEAD START IS GONE",
    "THEIR TRACE COVER IS GONE"
};static const char *daemon_name[BJ_DMN_COUNT] = {
    "GROUND_SLAM", "CLOCK_SLIP", "PHASE_DASH"
};
static const char *program_name[BJ_ATK_COUNT] = {
    "PULSE_SHOT", "PIERCE_BEAM", "ARC_WAVE"
};
static const char *const daemon_what[BJ_DMN_COUNT] = {
    "BREAKS THE WALLS IN FRONT OF YOU, OR HITS A SYS-OP FROM THE AIR.",
    "SLOWS THE BUS IN THE DASH, OR A SYS-OP IN A FIGHT.",
    "BLINKS YOU FORWARD: OVER A PIT, OR RIGHT THROUGH A SYS-OP."
};
static const char *const program_what[BJ_ATK_COUNT] = {
    "QUICK.", "GOES THROUGH, AND BREAKS WALLS.", "TALL: HARD TO JUMP."
};
static const char *track_name[SID_TRACK_ALL] = {
    "NEON_DRIFT.SID", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID",
    "SFX ONLY", "HANDSHAKE_9600", "COBALT_WALK.SID"
};
static const char *mod_what[4] = {
    "+10% HEAD START", "+6 MU RAM, -10% TRACE",
    "-25% TRACE, +5% START", "RECOVERS HALF A LOST VAULT"
};
HUB_OWN const char *item_what[ITEM_COUNT] = {
    "RESTORES ONE CONDITION STEP (GARAGE)",
    "12 EMP DAMAGE, STUNS MACHINES",
    "10 AREA DAMAGE, STRIPS 2 ARMOR",
    "+10 MU OF RAM IN THE MIDDLE OF A JOB",
    "BREAKS INTO AIR-GAPPED SUBNETS",
    "SUPPRESSES TURRETS AND BOTS",
    "SQUAD TOOL: -2 ARMOR ON MACHINES",
    "BREACHER: +3 MORE PIERCE AND TURRET DAMAGE",
    "TECHIE: THEIR HITS DROP A MACHINE FOR A TURN",
    "HEAVY: TWO FRAGS OF THEIR OWN FOR CROWDS",
    "MEDIC: A SECOND REVIVE",
    "FACE: SHIELDS A STORY CAPTIVE"
};
HUB_OWN const char *spec_what[SPEC_COUNT] = {
    "BEATS TURRETS AND ARMOR",
    "HITS MACHINES HARDER",
    "HITS SPILL TO A 2ND GUARD",
    "GETS ONE OF YOURS BACK UP",
    "SHIELDS VIPS, ADDS PAY"
};

/* --- building rows -------------------------------------------------------- */

static void set_title(const char *s)
{
    snprintf(menu.title, sizeof menu.title, "%s", s);
}

/* Takes as much of *s as fits in width, breaking at a space. */
static void take_line(const char **s, char *out, int width)
{
    int len = (int)strlen(*s), end = len;

    if (len > width) {
        for (end = width; end > 0 && (*s)[end] != ' '; --end) {
        }
        if (!end) {
            end = width;
        }
    }
    memcpy(out, *s, (size_t)end);
    out[end] = 0;
    *s += end;
    while (len > width && **s == ' ') {
        ++*s;
    }
}

/* A row. Plain text wraps over several; anything that can be chosen is one,
 * and has two columns fewer in the frame, where its icon goes. */
static void add(int act, int arg, int color, const char *fmt, ...)
{
    char buf[256];
    const char *rest = buf;
    int width = menu.width;
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (act > A_HEAD && width == PANE_COLS) {
        width -= 2;
    }
    do {
        Row *r;

        if (menu.n >= MAX_ROWS) {
            return;
        }
        r = &menu.row[menu.n++];
        take_line(&rest, r->text, width);
        r->act = (uint8_t)act;
        r->arg = (uint8_t)arg;
        r->color = (uint8_t)color;
        if (act > A_HEAD && *rest) {
            menu.clipped = 1;
            return;
        }
    } while (*rest);
}

/* What is to be read comes first on a page, what can be chosen after it. */
#define TEXT(color, ...) add(A_TEXT, 0, color, __VA_ARGS__)
#define HEAD(...)        add(A_HEAD, 0, C_LBLUE, __VA_ARGS__)
#define BLANK()          add(A_HEAD, 0, C_BLACK, "%s", "")
#define BACK()           add(A_BACK, 0, C_LBLUE, "%s", "BACK")
/* How a page speaks of a tab: the C64 shows its letter, the PC its name. */
#ifdef MIS_ICONS
#define TAB(letter, name) name
#else
#define TAB(letter, name) letter
#endif
/* The same, for what the tiles show as a picture. */
#ifdef MIS_ICONS
#define LISTED(...)      (void)0
#else
#define LISTED           TEXT
#endif
/* Reading matter down to where a big face ends. */
#define UNDER_FACE()     while (menu.n < FACE_ROWS) add(A_TEXT, 0, 0, "%s", "")

static void info(int color, const char *fmt, ...)
{
    char buf[256];
    const char *rest = buf;
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    do {
        if (menu.lines >= INFO_ROWS) {
            return;
        }
#ifdef MIS_ICONS                     /* the card wraps it to fit */
        take_line(&rest, menu.info[menu.lines],
                  menu.width == PANE_COLS ? INFO_COLS : menu.width);
#else
        take_line(&rest, menu.info[menu.lines], menu.width);
#endif
        menu.info_color[menu.lines++] = (uint8_t)color;
    } while (*rest);
}

/* What a merc has under the skin, for the blue panel: a line for each, by
 * name or by what it does, or both names on one line. */
enum { CYBER_NAMES, CYBER_WHAT, CYBER_LINE };

static void info_cyber(uint8_t chrome, int how)
{
    char both[PANE_COLS + 1];
    uint8_t i, n = 0;

    for (i = 0; i < CYB_COUNT; ++i) {
        if (!(chrome & (1u << i))) {
            continue;
        }
        if (how == CYBER_LINE) {
            n = (uint8_t)(n + snprintf(both + n, sizeof both - n, "%s%s",
                                       n ? "+" : "", hub_cyber_name(i)));
        } else {
            info(C_CYAN, "%s", how == CYBER_WHAT ? hub_cyber_what(i)
                                                 : hub_cyber_name(i));
        }
    }
    if (n) {
        info(C_CYAN, "%s", both);
    }
}

/* A row's price, or "-" colouring when it is out of reach. */
static int afford(const HubApp *app, uint32_t price)
{
    return app->c.nuyen >= price ? C_WHITE : C_MGREY;
}

HUB_OWN int cond_color(uint8_t gear)
{
    int c = PG_GEAR_COND(gear);

    return c == BJ_COND_MINT ? C_WHITE : c == BJ_COND_WORN ? C_YELLOW : C_LRED;
}

HUB_OWN int stash_count(const Campaign *c)
{
    int i, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        n += c->stash[i] != 0;
    }
    return n;
}

HUB_OWN int crew_count(const Campaign *c)
{
    int i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n += c->squad[i].level != 0;
    }
    return n;
}

/* The gear a repair row stands for. */
HUB_OWN uint8_t gear_at(const Campaign *c, uint8_t arg)
{
    int i = arg & 15;

    switch (arg >> 4) {
    case REPAIR_DECK:   return c->deck.gear;
    case REPAIR_WEAPON: return c->squad[i].weapon;
    case REPAIR_ARMOR:  return c->squad[i].armor;
    default:            return c->stash[i];
    }
}

/* The offer behind a row. */
HUB_OWN int row_offer(const Campaign *c, int slot, Offer *o)
{
    if (slot == HUB_OFFERS) {
        return hub_story_offer(c, o);
    }
    return hub_offer(c, (uint8_t)slot, o);
}

HUB_OWN int same_job(const Campaign *c, const Offer *o)
{
    return c->job.active && c->job.story == o->story &&
           c->job.seed == o->seed && c->job.sec == o->sec &&
           c->job.fixer == o->fixer;
}

/* Contract details under the list: what it is and what you keep. */
static void money_info(const Campaign *c, const Offer *o)
{
    uint32_t pay = hub_pay(c, o->fixer, o->sec);
    unsigned crew = campaign_payroll_pct(c);
    unsigned driver = campaign_driver_cut(c);
    uint32_t bill = campaign_driver_has(c, DRV_EXPENSES) ? DRV_EXPENSE : 0;
    uint32_t keep = pay - pay * crew / 100 - pay * driver / 100;

    info(C_YELLOW, "PAY " YEN "%lu  KEEP " YEN "%lu", (unsigned long)pay,
         (unsigned long)(keep > bill ? keep - bill : 0));
    info(C_MGREY, "CREW %u%% DRIVER %u%%", crew, driver);
}

/* Say so when the crew is not up to a job. 1 if it did. */
static int risk_info(const Campaign *c, uint8_t sec, uint8_t story)
{
    uint8_t risk = hub_risk(c, sec, story);

    if (risk == RISK_TOO_HARD) {
        info(C_LRED, "TOO HARD FOR THIS CREW!");
    } else if (risk == RISK_RISKY) {
        info(C_ORANGE, "RISKY FOR THIS CREW.");
    }
    return risk != RISK_NONE;
}

/* Who has the system on this job, and how the deck stands up to them. marks is
 * how far the backdoor got. 1 if there is anyone. */
HUB_OWN int sysop_line(const Campaign *c, const Offer *o, uint8_t marks,
                      char *buf, int size, int *color)
{
    uint8_t who = mission_sysop(o->corp, o->sec, o->seed, o->story,
                                c->story_part);

    if (!who) {
        return 0;
    }
    {
        static const char *const odds[3] = { "GOOD", "EVEN", "BAD" };
        static const uint8_t shade[3] = { C_LGREEN, C_YELLOW, C_LRED };
        const char *name = DUEL_NAME[who - 1];
        uint8_t how = mission_duel_odds(c, who, o->sec, marks);

        snprintf(buf, (size_t)size, "SYS-OP %s%s %s ODDS", name,
                 strlen(name) < 9 ? ":" : "", odds[how]);
        *color = shade[how];
    }
    return 1;
}

#ifdef __CC65__                         /* no room to keep these for good */
#pragma static-locals(push, off)
#endif
static void sysop_info(const Campaign *c, const Offer *o)
{
    char buf[COLS + 1];
    int color;

    if (sysop_line(c, o, 0, buf, sizeof buf, &color)) {
        info(color, "%s", buf);
    }
}
#ifdef __CC65__
#pragma static-locals(pop)
#endif

/* --- the screens ---------------------------------------------------------- */

/* The pages of Training. They come one after another in the enum. */
static int training_page(int screen)
{
    return screen >= SCR_TRAIN && screen <= SCR_PROGS;
}

/* How many daemons the deck can run at once. */
static int daemon_room(const Campaign *c)
{
    int tier = campaign_deck_tier(c);

    return tier >= 4 ? 3 : tier >= 2 ? 2 : 1;
}

/* How a daemon stands, as the colour for it: on, off, loaded with no room for
 * it, or not there at all. */
HUB_OWN int daemon_color(const Campaign *c, int which)
{
    int i, room = daemon_room(c);

    if (!(c->deck.roms & (1u << (ROM_GROUND_SLAM + which)))) {
        return C_MGREY;
    }
    if (!c->deck.daemon_slots[which]) {
        return C_WHITE;
    }
    for (i = 0; i < which; ++i) {
        room -= c->deck.daemon_slots[i] &&
                (c->deck.roms & (1u << (ROM_GROUND_SLAM + i))) != 0;
    }
    return room > 0 ? C_LGREEN : C_YELLOW;
}

/* title.c draws this one; the rows are what the keys move through. */
static void build_title(void)
{
    set_title("");
    add(A_NEW, 0, C_WHITE, "NEW GAME");
    add(A_LOAD, 0, C_WHITE, "LOAD GAME");
    add(A_TRAIN, 0, C_WHITE, "TRAINING");
    add(A_GO, SCR_OPTIONS, C_WHITE, "OPTIONS");
}

/* The two minigames with nothing round them. The set-up is all in app->c. */
static void build_train(const HubApp *app, int selected)
{
    static const char *const odds[3] = { "GOOD ODDS", "EVEN ODDS", "BAD ODDS" };
    static const uint8_t shade[3] = { C_LGREEN, C_YELLOW, C_LRED };
    const Campaign *c = &app->c;
    const Row *r;
    int i;

    set_title("TRAINING");
    add(A_DRILL, 0, C_WHITE, "BACKDOOR DASH");
    for (i = 0; i < DS_COUNT; ++i) {
        add(A_DRILL, 1 + i, C_WHITE, "%s", DUEL_NAME[i]);
    }
    add(A_LEVEL, 0, C_WHITE, "SECURITY <SEC %u>", c->job.sec);
    add(A_PACE, 0, C_WHITE, "LEVEL <%s>", difficulty_name[c->difficulty]);
#ifndef MIS_ICONS                            /* those are its tabs */
    add(A_GO, SCR_RIGS, C_WHITE, "DECK");
    add(A_GO, SCR_PROGS, C_WHITE, "PROGRAMS");
#endif
    BACK();

    r = &menu.row[selected];
    if (r->act == A_LEVEL) {
        info(C_WHITE, "HOW GOOD THE SYSTEM AND ITS SYS-OP ARE.");
        info(C_MGREY, "PRESS FOR THE NEXT.");
        return;
    }
    if (r->act == A_PACE) {
        info(C_WHITE, "HOW FAST THEY ARE, AS IN A NEW GAME.");
        info(C_MGREY, "PRESS FOR THE NEXT.");
        return;
    }
    if (r->act == A_DRILL && r->arg) {
        i = mission_duel_odds(c, r->arg, r->arg - 1 == DS_ARCHITECT
                                             ? 10 : c->job.sec, 0);
        info(C_WHITE, "%s.", DUEL_HABIT[r->arg - 1]);
        info(shade[i], "%s FOR THIS DECK", odds[i]);
        if (r->arg - 1 == DS_ARCHITECT) {
            info(C_ORANGE, "ALWAYS AT SEC 10");
        }
        return;
    }
    if (r->act == A_DRILL) {
        info(C_WHITE, "RUN THE BUS TO THEIR CORE.");
    }
    info(C_MGREY, "NO JOB, NO CREW, AND NOTHING IS SAVED.");
}

/* Every deck there is. */
static void build_rigs(const HubApp *app, int selected)
{
    int t;

    set_title("TRAINING DECK");
    add(A_CONDITION, 0, C_WHITE, "CONDITION <%s>", cond_name[app->cond]);
    for (t = 1; t <= 5; ++t) {
        add(A_RIG, t, t == app->loaner ? C_LGREEN : C_WHITE, "TIER %d %s", t,
            hub_gear_name(PG_GEAR(GEAR_DECK, t, 0)));
    }
    if (app->own_deck) {
        add(A_RIG, 0, app->loaner ? C_WHITE : C_LGREEN, "YOUR OWN DECK");
    }
    BACK();
    if (menu.row[selected].act == A_CONDITION) {
        info(C_WHITE, "FOR ALL OF THESE BUT YOUR OWN.");
        info(C_MGREY, "PRESS FOR THE NEXT.");
    } else if (menu.row[selected].act == A_BACK) {
        info(C_MGREY, "NOTHING HERE COSTS OR COUNTS.");
    }
}

/* And every program that does anything in a dash or a fight. */
static void build_progs(const HubApp *app, int selected)
{
    static const char *const attack[BJ_ATK_COUNT] = {
        "PULSE SHOT", "PIERCE BEAM", "ARC WAVE"
    };
    static const char *const runs[4] = {
        "NOTHING TO PLAY FOR YOU.", "RUNS THE DASH TO 25%, FIGHTS BADLY.",
        "RUNS THE DASH TO 50%, FIGHTS FAIR.",
        "RUNS THE DASH TO 75%, FIGHTS WELL."
    };
    const Cyberdeck *d = &app->c.deck;
    const Row *r;
    char *tune;
    int i;

    set_title("TRAINING PROGRAMS");
    for (i = 0; i < BJ_ATK_COUNT; ++i) {
        add(A_ATTACK, i, i == d->attack_program ? C_LGREEN : C_WHITE, "%s",
            attack[i]);
    }
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        add(A_DAEMON, i, daemon_color(&app->c, i), "%s%s", daemon_name[i],
            d->daemon_slots[i] ? " LOADED" : "");
    }
    for (i = 0; i < 4; ++i) {
        add(A_AUTORUN, i, i == d->autorun_tier ? C_LGREEN : C_WHITE,
            i ? "AUTORUN V%d" : "NO AUTORUN", i);
    }
    add(A_TRACK, 0, C_WHITE, "%s", track_name[d->sid_track]);
    tune = menu.row[menu.n - 1].text;
    while (*tune) {                          /* small letters have no _ */
        if (*tune == '_') {
            *tune = ' ';
        }
        ++tune;
    }
    BACK();

    r = &menu.row[selected];
    switch (r->act) {
    case A_ATTACK:
        info(C_WHITE, "YOUR SHOT IN BOTH. %s", program_what[r->arg]);
        break;
    case A_DAEMON:
        info(C_WHITE, "%s", daemon_what[r->arg]);
        if (r->color == C_YELLOW) {
            info(C_ORANGE, "THIS DECK HAS NO ROOM FOR IT.");
        } else {
            info(C_MGREY, "PRESS TO LOAD OR UNLOAD.");
        }
        break;
    case A_AUTORUN:
        info(C_WHITE, "%s", runs[r->arg]);
        break;
    case A_TRACK:
        info(C_WHITE, "PLAYS IN THE DASH AND IN A SYS-OP FIGHT.");
        info(C_MGREY, "PRESS FOR THE NEXT.");
        break;
    default:
        info(C_MGREY, "NOTHING HERE COSTS OR COUNTS.");
        break;
    }
}

static void build_options(HubApp *app, int selected)
{
    static const char *const scan_name[SCAN_COUNT] = {
        "OFF", "LIGHT", "HEAVY"
    };

    set_title("OPTIONS");
    add(A_DIFFICULTY, 0, C_WHITE, "DIFFICULTY  < %s >",
        difficulty_name[app->difficulty]);
    add(A_TITLE_TRACK, 0, C_WHITE, "SID TRACK   < %s >",
        app->title_track == BJ_SID_SFX_ONLY ? "OFF"
                                            : track_name[app->title_track]);
#ifndef GW_C64                      /* it has the real thing */
    add(A_VOLUME, 0, C_WHITE, app->volume ? "VOLUME      < %u%% >"
                                          : "VOLUME      < OFF >",
        app->volume * 100u / VOLUME_MAX);
    add(A_SCANLINES, 0, C_WHITE, "SCANLINES   < %s >",
        scan_name[app->scanlines % SCAN_COUNT]);
    add(A_CURVE, 0, C_WHITE, "CRT CURVE   < %s >",
        app->curve ? "ON" : "OFF");
    add(A_BORDER, 0, C_WHITE, "BORDER      < %s >",
        app->border ? "ON" : "OFF");
#ifndef __EMSCRIPTEN__              /* there the page sets the size */
    add(A_WINDOW, 0, C_WHITE, "WINDOW      < %uX >", app->window);
#endif
#endif
    add(A_STYLE, 0, C_WHITE, "TITLE       < %s >",
        app->title_style == TITLE_C64 ? "COMMODORE 64" : "PC SHELL");
#ifndef __EMSCRIPTEN__              /* closing the tab does it */
    add(A_QUIT, 0, C_LRED, "QUIT GAME");
#endif
    BACK();
    BLANK();
    TEXT(C_LBLUE, "CONTROLS");
#ifdef GW_C64
    TEXT(C_MGREY, "KEYS: CURSORS, RETURN, \\ BACK, F5, F7");
    TEXT(C_MGREY, "OR A JOYSTICK IN PORT 2");
#else
#ifdef __EMSCRIPTEN__
    TEXT(C_MGREY, "KEYS: ARROWS, ENTER, ESC, TAB");
#else
    TEXT(C_MGREY, "KEYS: ARROWS, ENTER, ESC, TAB, F2");
#endif
    TEXT(C_MGREY, "PAD: A PICK, B BACK, LB/RB TABS");
#endif
    if (menu.row[selected].act == A_DIFFICULTY) {
        info(C_MGREY, "WHAT A NEW GAME STARTS WITH.");
    } else if (menu.row[selected].act == A_TITLE_TRACK) {
        info(C_MGREY, "PLAYS ON THE TITLE SCREEN.");
#ifndef GW_C64
    } else if (menu.row[selected].act == A_VOLUME) {
        info(C_MGREY, "F9 AND F10 CHANGE IT ANYWHERE.");
#endif
    }
}

/* The netrunner's starting edges, in the order the row steps through. */
#define EDGE_RUNS "BACKDOOR RUNS"
static const struct {
    uint8_t flag;
    const char *name, *where, *perk;
    const char *brief;          /* on the netrunner's own page */
    const char *fight;          /* and what it does to a Sys-Op */
} edges[] = {
    { BJ_SKILL_CARRIER_STAB, "CARRIER STABILIZER", EDGE_RUNS,
      "LONGER PLATFORMS, SO FEWER PITS", "LONGER PLATFORMS ON RUNS",
      "NO DAMAGE THROUGH A GUARD" },
    { BJ_SKILL_RIG_JOCKEY, "RIG-JOCKEY", EDGE_RUNS,
      "+40 THRUST, SO YOU FLY LONGER", "+40 THRUST ON RUNS",
      "POWER COMES BACK FASTER" },
    { BJ_SKILL_LATENCY, "LATENT LATENCY", EDGE_RUNS,
      "RUNS SCROLL 10% SLOWER, SO EASIER", "RUNS SCROLL 10% SLOWER",
      "THE SYS-OP IS SLOWER" },
    { BJ_SKILL_BUFFER, "BIG BUFFER", "EVERY MISSION",
      "+4 RAM, SO MORE QUICK-HACKS", "+4 RAM ON EVERY MISSION",
      "MORE POWER, STARTS FULL" },
};
#define EDGE_COUNT ((int)(sizeof edges / sizeof edges[0]))

static int edge_index(uint8_t flag)
{
    int i;

    for (i = EDGE_COUNT - 1; i > 0 && edges[i].flag != flag; --i) {
    }
    return i;
}

static void build_create(HubApp *app, int selected)
{
    set_title("WHO ARE YOU?");
    TEXT(C_CYAN, "YOU ARE THE NETRUNNER. YOU WATCH FROM");
    TEXT(C_CYAN, "THE VAN AND HACK. YOUR CREW FIGHTS.");
    BLANK();
    add(A_HANDLE, 0, C_WHITE, "HANDLE      %s%s", app->handle,
        selected == 3 && strlen(app->handle) < CAM_NAME_LEN - 1 ? "_" : "");
    add(A_SKILL, 0, C_WHITE, "EDGE        < %s >",
        edges[edge_index(app->skill)].name);
    /* Said here as well as under the menu, so it shows before the row is
     * picked. */
    TEXT(C_MGREY, "  YOUR PERK ON %s:", edges[edge_index(app->skill)].where);
    TEXT(C_YELLOW, "  %s", edges[edge_index(app->skill)].perk);
    TEXT(C_MGREY, "  AND IN A FIGHT WITH A SYS-OP:");
    TEXT(C_YELLOW, "  %s", edges[edge_index(app->skill)].fight);
    add(A_DIFFICULTY, 0, C_WHITE, "DIFFICULTY  < %s >",
        difficulty_name[app->difficulty]);
    BLANK();
    add(A_START, 0, C_LGREEN, app->confirm == A_START
        ? "PRESS AGAIN: ERASE THE OLD GAME" : "JACK IN");
    BACK();

    if (menu.row[selected].act == A_HANDLE) {
        info(C_WHITE, "TYPE A HANDLE, OR LEFT/RIGHT TO PICK.");
    } else if (menu.row[selected].act == A_SKILL) {
        info(C_WHITE, "LEFT / RIGHT TO CHANGE");
        info(C_MGREY, "IT STAYS WITH YOU ALL GAME.");
    } else if (menu.row[selected].act == A_DIFFICULTY) {
        info(C_WHITE, "PAY, ENEMIES AND HACK DIFFICULTY");
        info(C_MGREY, "LEFT / RIGHT TO CHANGE");
        if (app->best[app->difficulty]) {
            info(C_LGREEN, "YOUR BEST WIN: %u DAYS",
                 app->best[app->difficulty]);
        }
    } else if (app->has_save) {
        info(C_LRED, "A NEW GAME REPLACES YOUR SAVED GAME.");
    }
}

/* How many jobs this fixer has for you today, and whether the story is one. */
HUB_OWN int fixer_jobs(const Campaign *c, int fixer, int *story)
{
    static Offer o;
    int i, n = 0;

    *story = hub_story_offer(c, &o) && o.fixer == fixer;
    for (i = 0; i < HUB_PER_FIXER; ++i) {
        n += hub_offer(c, (uint8_t)(fixer * HUB_PER_FIXER + i), &o);
    }
    return n + *story;
}

/* The netrunner's phone: where work comes from, and where a day ends. */
/* What stands between the netrunner and the next story job. */
static void story_hint(const Campaign *c)
{
    uint8_t next = c->story_done;
    Offer o;

    if (next >= CAM_ARCS) {
        info(C_LGREEN, "THE PROTOCOL IS BROKEN. YOU WON.");
    } else if (hub_story_offer(c, &o)) {
        info(C_YELLOW, "%s HAS A STORY JOB.", hub_fixer_name(o.fixer));
    } else if (next >= CAM_BROKERS) {
        info(C_MGREY, "THE FINALE: LEVEL %u.", CAM_FINALE_LEVEL);
    } else if (!campaign_fixer_answers(c, next)) {
        info(C_MGREY, "%s PICKS UP AT LEVEL %u.", hub_fixer_name(next),
             campaign_fixer_level(next));
    } else {
        info(C_MGREY, "%s'S TRUST: %u OF %u.", hub_fixer_name(next),
             c->trust[next], campaign_fixer_needs(next));
    }
}

static void build_phone(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int f, n, story;

    set_title("YOUR PHONE");
    for (f = 0; f < HUB_FIXERS; ++f) {
        n = fixer_jobs(c, f, &story);
        if (!campaign_fixer_answers(c, (uint8_t)f)) {
            add(A_FIXER, f, C_MGREY, "%-9s LEVEL %u",
                hub_fixer_name((uint8_t)f), campaign_fixer_level((uint8_t)f));
        } else {
            add(A_FIXER, f, story ? C_YELLOW : C_WHITE, "%-9s %d JOB%s%s",
                hub_fixer_name((uint8_t)f), n, n == 1 ? "" : "S",
                story ? " *STORY" : "");
        }
    }
    add(A_GO, SCR_CALLS, C_WHITE, "MERCS YOU KNOW %u", campaign_contacts(c));
    add(A_GO, SCR_WHEELS, C_WHITE, "DRIVERS YOU KNOW %u", campaign_drivers(c));
#ifdef CAM_SCENES
    add(A_GO, SCR_REELS, C_WHITE, "SCENES");
#endif
    add(A_SLEEP, 0, C_WHITE, "WAIT A DAY");
    add(A_TITLE, 0, C_LBLUE, "SAVE AND QUIT");

    if (menu.row[selected].act == A_FIXER) {
        f = menu.row[selected].arg;
        info(C_WHITE, "%s", fixer_what[f]);
    }
#ifdef MIS_ICONS
#ifdef CAM_SCENES
    if (menu.row[selected].act == A_GO &&
        menu.row[selected].arg == SCR_REELS) {
        info(C_WHITE, "WATCH WHAT YOU HAVE SEEN AGAIN.");
    } else
#endif
    if (menu.row[selected].act == A_GO) {
        info(C_WHITE, menu.row[selected].arg == SCR_CALLS
             ? "ANYONE WHO HAS WORKED FOR YOU." : "WHO HAS DRIVEN FOR YOU.");
    } else if (menu.row[selected].act == A_SLEEP) {
        info(C_WHITE, "NEW FACES, NEW JOBS. TODAY'S JOBS WILL BE GONE.");
    } else if (menu.row[selected].act == A_TITLE) {
        info(C_WHITE, "YOUR GAME IS KEPT.");
    }
#endif
    if (c->job.active) {
        info(C_LGREEN, TAB("JOB ON THE BOOKS: [J]", "YOU HAVE A JOB TO DO."));
    } else {
        story_hint(c);
    }
}

/* The job being looked at, by whichever of the next two pages is up. */
static MissionDef plan;

#ifdef CAM_SCENES
static void build_reels(HubApp *app, int selected)
{
    int i;

    set_title("SCENES");
    for (i = 0; i < REEL_COUNT; ++i) {
        if (reel_known(&app->c, (uint8_t)i)) {
            add(A_REEL, i, C_WHITE, "%s", REELS[i].title);
        }
    }
    BACK();
    if (menu.row[selected].act == A_REEL) {
        const Reel *r = &REELS[menu.row[selected].arg];
        uint8_t was = reel_chosen(&app->c, menu.row[selected].arg);

        info(C_WHITE, "%s", r->about);
        if (was) {
            info(C_YELLOW, "YOU CHOSE: %s.", r->pick[was - 1]);
        }
    }
}
#endif

static void build_fixer(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    uint8_t f = app->fixer, next = c->story_done;
    uint8_t answers = campaign_fixer_answers(c, f);
    uint8_t trusted = c->trust[f] >= campaign_fixer_needs(f);
    const char *const *talk = FIXER_TALK[f]
        [!answers ? TALK_GREEN : trusted ? TALK_TRUSTED : TALK_STRANGER]
        [c->day % TALK_WAYS];
    Offer o;
    int i;

#ifdef CAM_SCENES
    if (reel_talk(c, f, c->day)) {
        talk = reel_talk(c, f, c->day);
    }
#endif

    set_title(hub_fixer_name(f));
    /* Beside the face: the terms, and where you stand. */
    TEXT(C_MGREY, "     PAYS %s.", fixer_pays(c, f));
    TEXT(C_MGREY, "     %s", fixer_what[f]);
    if (!answers) {
        TEXT(C_LRED, "     ANSWERS AT LEVEL %u.", campaign_fixer_level(f));
    } else if (trusted) {
        TEXT(C_LGREEN, "     TRUSTS YOU.");
    } else {
        TEXT(C_WHITE, "     TRUST %u OF %u.", c->trust[f],
             campaign_fixer_needs(f));
    }
    if (next > f) {
        TEXT(C_LGREEN, "     STORY: DONE.");
    } else if (next < f) {
        TEXT(C_MGREY, "     %s GOES FIRST.", hub_fixer_name(next));
    } else if (c->story_active) {
        TEXT(C_YELLOW, "     STORY: %u OF %u DONE.", c->story_part,
             STORY_ARCS[f].parts);
    } else if (campaign_story_unlocked(c)) {
        TEXT(C_YELLOW, "     STORY: READY.");
    } else {
        TEXT(C_MGREY, "     STORY: LATER.");
    }
    TEXT(C_CYAN, "%s", "");
    TEXT(C_CYAN, "%s", talk[0]);
    TEXT(C_CYAN, "%s", talk[1]);
    if (!answers) {
        BLANK();
        BACK();
        return;
    }
    if (hub_story_offer(c, &o) && o.fixer == f) {
        add(A_OFFER, HUB_OFFERS, C_YELLOW, "%u/%u %s", c->story_part + 1,
            STORY_ARCS[o.story - 1].parts,
            story_mission(o.story, c->story_part)->title);
    }
    HEAD("  SEC TARGET      PAY");
    for (i = 0; i < HUB_PER_FIXER; ++i) {
        int slot = app->fixer * HUB_PER_FIXER + i;

        if (hub_offer(c, (uint8_t)slot, &o)) {
            uint8_t risk = crew_count(c) ? hub_risk(c, o.sec, 0) : RISK_NONE;

            add(A_OFFER, slot, same_job(c, &o) ? C_LGREEN
                : risk == RISK_TOO_HARD ? C_LRED
                : risk == RISK_RISKY ? C_ORANGE : C_WHITE,
                "%3u %-8s %8u", o.sec, short_corp[o.corp],
                hub_pay(c, o.fixer, o.sec));
        }
    }
    BACK();

    if (menu.row[selected].act == A_OFFER &&
        row_offer(c, menu.row[selected].arg, &o)) {
        if (o.story) {
            info(C_YELLOW, "STORY, SEC %u, %s", o.sec,
                 corp_name[o.corp]);
        } else {
            procgen_generate_mission(&plan, o.corp, o.sec, o.seed);
            info(C_CYAN, "%s, %u ROOMS", objective_name[plan.objective_type],
                 plan.room_count);
        }
        money_info(c, &o);
        if (mission_sysop(o.corp, o.sec, o.seed, o.story, c->story_part)) {
            menu.lines = 2;      /* the cuts are on the next page as well */
            sysop_info(c, &o);
        }
        if (c->job.active) {
            info(C_LGREEN, same_job(c, &o) ? "THIS IS YOUR JOB."
                                           : "YOU ALREADY HAVE A JOB.");
        } else if (crew_count(c)) {
            risk_info(c, o.sec, o.story);
        }
    }
}

static void build_brief(HubApp *app)
{
    const Campaign *c = &app->c;
    const Offer *o = &app->offer;
    char story[200];
    int i;

    if (o->story) {
        const StoryArc *a = &STORY_ARCS[o->story - 1];
        const StoryMission *job = story_mission(o->story, c->story_part);

        /* One paragraph, wrapped to the pane. */
        story[0] = 0;
        for (i = 0; i < STORY_BRIEF_LINES && job->brief[i][0]; ++i) {
            snprintf(story + strlen(story), sizeof story - strlen(story),
                     "%s%s", i ? " " : "", job->brief[i]);
        }
        set_title(job->title);
        TEXT(C_WHITE, "%s", story);
        if (a->parts > 1) {
            TEXT(C_YELLOW, "%d/%u %s", c->story_part + 1, a->parts, a->title);
        }
        for (i = 0; i < 3 && job->line[i][0]; ++i) {
            TEXT(C_CYAN, "%s", job->line[i]);
        }
        TEXT(C_LGREEN, "BONUS " YEN "%u%s%s", job->reward,
             job->prize[0] ? ", " : "", job->prize);
    } else {
        procgen_generate_mission(&plan, o->corp, o->sec, o->seed);
        set_title("CONTRACT");
        TEXT(C_WHITE, "BROKER     %s", hub_fixer_name(o->fixer));
        TEXT(C_WHITE, "TARGET     %s", corp_name[o->corp]);
        TEXT(C_WHITE, "DISTRICT   %s", district_name[plan.district_id]);
        TEXT(C_WHITE, "OBJECTIVE  %s", objective_name[plan.objective_type]);
        TEXT(C_WHITE, "SECURITY   SEC %u, %u ROOMS", o->sec, plan.room_count);
        TEXT(C_WHITE, "VAULT      " YEN "%u OR LOOT", plan.vault_bonus);
    }
    if (c->job.active && !same_job(c, o)) {
        TEXT(C_YELLOW, "FINISH OR DROP YOUR JOB.");
    }
    if (menu.n < (same_job(c, o) ? 12 : 13) -
                 (o->story && mission_sysop(o->corp, o->sec, o->seed,
                                            o->story, c->story_part))) {
        BLANK();                 /* a long briefing needs the row */
    }
    if (same_job(c, o)) {
        add(A_GO, SCR_PREP, C_LGREEN, "PREP THIS JOB");
        add(A_DROP, 0, C_LRED, app->confirm == A_DROP ? "PRESS AGAIN TO DROP IT"
                                                      : "DROP THIS JOB");
    } else if (!c->job.active) {
        add(A_ACCEPT, 0, C_LGREEN, "TAKE THE JOB");
    }
    BACK();

    money_info(c, o);
    if (o->story) {
        /* The briefing needs the room, and the finale's all of it. */
        menu.lines = story_map(o->story, c->story_part)->rule != RULE_BOSS;
    }
    sysop_info(c, o);
    if (!crew_count(c)) {
        info(C_LRED, "NO CREW! SEE SLICK-RICK.");
    } else {
        risk_info(c, o->sec, o->story);
    }
}

static const char *planted(const Campaign *c)
{
    static char marks[20];

    if (!(c->job.intel & INTEL_DONE)) {
        return "NOT PLANTED";
    }
    if (c->job.intel & INTEL_ALERT) {
        return "TRACED! GUARDS READY";
    }
    snprintf(marks, sizeof marks, "%u OF %u MARKS", c->job.data, BJ_MARKS);
    return marks;
}

static void build_prep(HubApp *app)
{
    const Campaign *c = &app->c;
    uint8_t done = (c->job.intel & INTEL_DONE) != 0;
    static Offer o;
    char buf[COLS + 1];
    int color;

    set_title("MISSION PREP");
    TEXT(C_WHITE, "%s  SEC %u", corp_name[c->job.corp], c->job.sec);
    if (c->job.story) {
        TEXT(C_YELLOW, "%s",
             story_mission(c->job.story, c->story_part)->title);
    }
    o.corp = c->job.corp;
    o.sec = c->job.sec;
    o.seed = c->job.seed;
    o.story = c->job.story;
    if (sysop_line(c, &o, c->job.data, buf, sizeof buf, &color)) {
        TEXT(color, "%s", buf);
    }
    TEXT(done ? C_LGREEN : C_YELLOW, "BACKDOOR: %s", planted(c));
    if (done && c->job.data < BJ_MARKS && c->job.edge) {
        TEXT(C_LGREEN, "+%u ON EVERY QUICK-HACK", c->job.edge);
    }
    if (!crew_count(c)) {
        TEXT(C_LRED, TAB("NO CREW. SEE [C] CREW.", "NO CREW. HIRE SOME FIRST."));
    }
    BLANK();
    if (!done) {
        add(A_PLANT, 0, C_LGREEN, "PLANT THE BACKDOOR");
        if (c->deck.autorun_tier) {
            add(A_PLANT_AUTO, 0, C_LGREEN, "AUTORUN.SH PLANTS IT");
        }
    } else if (c->job.data >= BJ_MARKS) {
        if (c->job.payload) {
            add(A_GO, SCR_PAYLOAD, C_CYAN, "PAYLOAD: %s",
                hub_payload_name(c->job.payload));
        } else {
            add(A_GO, SCR_PAYLOAD, C_LGREEN, "INSTALL A PAYLOAD");
        }
    }
    add(A_GO, SCR_INTEL, C_WHITE, "INTEL REPORT");
#ifdef MIS_ICONS
    add(A_GO, SCR_PACK, C_WHITE, "THE CACHE");
#endif
    if (done && crew_count(c)) {
        add(A_ROLL, 0, C_LGREEN, "ROLL OUT");
    }
    BLANK();
    add(A_DROP, 0, C_LRED, app->confirm == A_DROP ? "PRESS AGAIN TO DROP IT"
                                                  : "DROP THIS JOB");
    BACK();
    if (crew_count(c) && risk_info(c, c->job.sec, c->job.story)) {
#ifdef MIS_ICONS
        info(C_LGREY, "HIRE UNDER CREW, BUY GEAR UNDER SHOP, OR DROP THE JOB.");
#else
        info(C_MGREY, "HIRE AT [C], SHOP AT [M],");
        info(C_MGREY, "OR DROP THE JOB.");
#endif
    } else if (done) {
#ifdef MIS_ICONS
        info(C_LGREY, "CHECK THE INTEL, FILL THE CACHE, THEN GO.");
#else
        info(C_MGREY, "CHECK THE INTEL. KIT UP AT");
        info(C_MGREY, "[M] AND [C]. ROLL OUT.");
#endif
    } else {
        info(C_MGREY, "PLANT THE BACKDOOR FIRST:");
        info(C_MGREY, "FURTHER MEANS MORE INTEL.");
    }
}

/* A merc in the phone who would pick up and has this trade. */
static int on_call(const Campaign *c, int spec)
{
    int i;

    for (i = 0; i < campaign_contacts(c); ++i) {
        if (!c->contacts[i].away &&
            campaign_specialty(c->contacts[i].name) == spec) {
            return 1;
        }
    }
    return 0;
}

/* Anyone at all who would pick up. */
static int anyone_free(const Campaign *c)
{
    int i;

    for (i = 0; i < campaign_contacts(c); ++i) {
        if (!c->contacts[i].away) {
            return 1;
        }
    }
    return 0;
}

HUB_OWN const Site *survey(const Campaign *c)
{
    static Site s;
    const StoryMap *map = 0;
    int r, i, n;

    memset(&s, 0, sizeof s);
    procgen_generate_mission(&s.def, c->job.corp, c->job.sec, c->job.seed);
    if (c->job.story) {
        map = story_map(c->job.story, c->story_part);
    }
    s.rooms = map ? map->rooms : s.def.room_count;
    s.rule = map ? map->rule : RULE_NONE;
    s.captive = s.rule == RULE_VIP;
    s.sysop = mission_sysop(c->job.corp, c->job.sec, c->job.seed,
                            c->job.story, c->story_part);
    s.extraction = !c->job.story && s.def.objective_type == OBJ_VIP_EXTRACT;
    s.mapped = (c->job.intel & INTEL_DONE) != 0;    /* guards, at least */

    /* Vex's street ear knows who is in the first room, dash or no dash. */
    s.ear = (c->perks & PERK_STREET_EAR) != 0;
    for (r = 0; r < (s.mapped ? s.rooms : s.ear); ++r) {
        if (map && map->rule == RULE_AIRGAP && r + 1 == s.rooms) {
            s.dark = 1;
            continue;
        }
        n = map ? MIS_GUARDS : s.def.rooms[r].enemy_count;
        for (i = 0; i < n; ++i) {
            uint8_t kind = map ? map->room[r].foe[i]
                               : s.def.rooms[r].enemies[i].archetype_id;
            const ArchetypeDef *foe;

            if (kind == MIS_NONE) {
                break;
            }
            foe = &CORP_ENEMY_TABLE[kind];
            s.bots[r] += foe->is_tech != 0;
            s.guards[r] += foe->is_tech == 0;
            s.boss |= foe->tier == PG_BOSS_TIER;
            s.blades |= kind >= PG_BLADES;
            if (foe->armor > s.armor) {
                s.armor = foe->armor;
            }
        }
        s.gun[r] = (map ? map->room[r].turret : s.def.rooms[r].has_turret) != 0;
        s.humans += s.guards[r];
        s.machines += s.bots[r];
        s.turrets += s.gun[r];
        s.crowd |= s.guards[r] >= 2;
    }
    /* The second mark names the machines, the third the surprises. */
    if (c->job.data < 1) {
        for (r = s.ear; r < PG_MAX_ROOMS; ++r) {
            s.bots[r] = s.gun[r] = 0;
        }
    }
    if (c->job.data < 2) {
        s.boss = 0;
        s.captive = 0;
    }
    return &s;
}

/* Whether the site calls for this trade, and what for. */
static const char *calls_for(const Site *s, int spec)
{
    switch (spec) {
    case SPEC_BREACHER:
        return s->turrets ? "TURRET" : s->armor >= 2 ? "ARMOR" : 0;
    case SPEC_TECHIE:
        return s->machines ? "BOTS" : 0;
    case SPEC_HEAVY:
        return s->crowd ? "CROWD" : 0;
    case SPEC_MEDIC:
        return s->boss ? "BOSS"
             : s->humans + s->machines >= 5 ? "LONG" : 0;
    default:
        return s->captive ? "VIP" : s->extraction ? "PAY" : 0;
    }
}

/* Something that would help, and whether it is to hand. */
static void advise(const char *what, const char *against, int have)
{
#ifdef MIS_ICONS
    if (menu.needs < MAX_NEEDS) {
        Need *n = &menu.need[menu.needs++];

        snprintf(n->what, sizeof n->what, "%s", what);
        snprintf(n->against, sizeof n->against, "%s", against);
        n->have = (uint8_t)have;
    }
#else
    TEXT(have == 1 ? C_WHITE : have ? C_LGREEN : C_YELLOW,
         "%-14.14s%-7.7s%s", what, against,
         have == 1 ? "READY" : have ? "CALL" : "NEED");
#endif
}

/* The twist, from the third mark. */
static void intel_twist(const Site *s)
{
    int any = s->boss || s->captive;

    if (s->boss) {
        TEXT(C_LRED, "A HEAVY HITTER INSIDE.");
    }
    if (s->captive) {
        TEXT(C_YELLOW, "A CAPTIVE TO WALK OUT.");
    }
    switch (s->rule) {
    case RULE_TIMED_SWEEP:
        TEXT(C_LRED, "SWEEPERS AFTER %d TURNS.", MIS_SWEEP_TURNS);
        break;
    case RULE_UPLINK:
        TEXT(C_LRED, "THE SYS-OP HAS THE VAULT.");
        break;
    case RULE_BOSS:
        TEXT(C_LRED, "A MECH, THEN A DUEL.");
        break;
    case RULE_AIRGAP:
        TEXT(C_LRED, "THE VAULT IS AIR-GAPPED.");
        break;
    case RULE_SURGE:
        TEXT(C_LRED, "THE SYS-OP RUNS THE VATS.");
        break;
    default:
        if (s->sysop) {
#ifdef MIS_POD
            TEXT(C_LRED, "%s", OP_GEAR[mission_gear(s->sysop)].known);
#else
            TEXT(C_LRED, "A SYS-OP IN THE LAST ROOM");
#endif
        } else if (!any) {
            TEXT(C_MGREY, "NO SURPRISES.");
        }
        break;
    }
}

/* What is in the vault rack, from the fourth mark. */
static void intel_vault(const Site *s)
{
    if (s->def.loot_drop_type == LOOT_GEAR) {
        TEXT(C_YELLOW, "VAULT: %s", hub_gear_name(s->def.loot_item_id));
    } else if (s->def.loot_drop_type == LOOT_ROM) {
        TEXT(C_YELLOW, "VAULT: %s", hub_rom_name(s->def.loot_item_id));
    } else {
        TEXT(C_YELLOW, "VAULT: CASH PAYDATA");
    }
}

static void build_payload(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int p, owned = 0;

    set_title("INSTALL A PAYLOAD");
    TEXT(C_LGREEN, "CORE BREACHED. PICK ONE.");
    BLANK();
    for (p = PAY_NONE + 1; p < PAY_COUNT; ++p) {
        if (c->payloads & (1u << p)) {
            ++owned;
            add(A_INSTALL, p, c->job.payload == p ? C_LGREEN : C_WHITE,
                "%-12s%s", hub_payload_name((uint8_t)p),
                c->job.payload == p ? " LOADED" : "");
        }
    }
    BLANK();
    add(A_GO, SCR_INTEL, C_WHITE, "READ THE INTEL");
    add(A_GO, SCR_PREP, C_LGREEN, "PREP THE CREW");
    BACK();
    if (menu.row[selected].act == A_INSTALL) {
        info(C_WHITE, "%s", hub_payload_what((uint8_t)menu.row[selected].arg));
        info(C_MGREY, "SET IT OFF ON ANY TURN.");
    }
    if (owned < PAY_COUNT - 1) {
        info(C_MGREY, "PATCH SELLS MORE.");
    }
}

static void build_intel(HubApp *app)
{
    const Campaign *c = &app->c;
    const Site *s = survey(c);
    int r, i, any = 0, call = 0;

    set_title("INTEL REPORT");
    LISTED(C_WHITE, "%s", corp_name[c->job.corp]);
    LISTED(C_CYAN, "%s", objective_name[s->def.objective_type]);
    if (!(c->job.intel & INTEL_DONE)) {
        TEXT(C_MGREY, "NO BACKDOOR YET. ONLY THE");
        TEXT(C_MGREY, "FIXER'S WORD: %d ROOMS.", s->rooms);
        if (s->ear) {
            LISTED(C_LGREEN, "YOUR STREET EAR HEARS:");
            LISTED(C_WHITE, "R1  %d GUARD%s %d BOT%s%s", s->guards[0],
                 s->guards[0] == 1 ? "" : "S", s->bots[0],
                 s->bots[0] == 1 ? "" : "S", s->gun[0] ? " GUN" : "");
        }
    } else {
        LISTED(C_LGREEN, "%u OF %u MARKS OF DATA.", c->job.data, BJ_MARKS);
        for (r = 0; r < s->rooms; ++r) {
            if (s->dark && r + 1 == s->rooms) {
                LISTED(C_LRED, "R%d AIR-GAPPED. UNKNOWN.", r + 1);
                continue;
            }
            if (c->job.data < 1 && !(s->ear && !r)) {
                LISTED(C_WHITE, "R%d  %d GUARD%s", r + 1, s->guards[r],
                     s->guards[r] == 1 ? "" : "S");
                continue;
            }
            LISTED(C_WHITE, "R%d  %d GUARD%s %d BOT%s%s", r + 1, s->guards[r],
                 s->guards[r] == 1 ? "" : "S", s->bots[r],
                 s->bots[r] == 1 ? "" : "S", s->gun[r] ? " GUN" : "");
        }
    }
    if (s->blades && c->job.data >= 1) {
        TEXT(C_LRED, "ARMORED BLADES CLOSE IN.");
    }
    if (c->job.intel & INTEL_ALERT) {
        TEXT(C_LRED, "THEY SAW YOU: MORE GUARDS");
    }
    if (c->job.data >= 2) {
        intel_twist(s);
    }
    if (c->job.data >= 3) {
        intel_vault(s);
    }
    for (i = 0; i < SPEC_COUNT; ++i) {
        const char *why = c->job.data >= 1 ? calls_for(s, i) : 0;

        if (why) {
            if (!any++) {
                LISTED(C_LBLUE, "WHO TO BRING");
            }
            if (campaign_has_specialty(c, (uint8_t)i)) {
                advise(hub_specialty_name((uint8_t)i), why, 1);
            } else {
                call |= on_call(c, i);
                advise(hub_specialty_name((uint8_t)i), why,
                       on_call(c, i) ? 2 : 0);
            }
        }
    }
    BLANK();
    if (call) {
        add(A_GO, SCR_PHONE, C_LGREEN, "CALL SOMEONE");
    }
#ifdef MIS_ICONS
    add(A_GO, SCR_PACK, C_WHITE, "THE CACHE");
#else
    if (c->job.data >= 2 && (any || s->dark)) {
        add(A_GO, SCR_PACK, C_WHITE, "WHAT TO PACK");
    }
#endif
    if (c->job.data >= BJ_MARKS) {
        if (c->job.payload) {
            add(A_GO, SCR_PAYLOAD, C_CYAN, "PAYLOAD: %s",
                hub_payload_name(c->job.payload));
        } else {
            add(A_GO, SCR_PAYLOAD, C_LGREEN, "INSTALL A PAYLOAD");
        }
    }
    add(A_GO, SCR_PREP, C_LGREEN, "PREP THE CREW");
    BACK();
}

#ifdef MIS_ICONS
static int crowd_line(char *buf, int size, int n, const char *who)
{
    snprintf(buf, size, "%d %s%s IN THERE.", n, who, n == 1 ? "" : "S");
    return 1;
}

/* Whether this would be extra useful on the job in hand, going by what the
 * backdoor found, and why. */
int fits_job(const Campaign *c, const Row *r, char *why, int size)
{
    const Site *s;
    int bots;                            /* more of them than of guards     */

    why[0] = 0;
    if (!c->job.active || c->job.data < 2) {
        return 0;
    }
    s = survey(c);
    bots = s->machines > s->humans;
#ifdef CAM_POCKETS
    if ((r->act == A_BUY_GEAR || r->act == A_CATEGORY) &&
        (r->act == A_CATEGORY ? r->arg == GEAR_POCKET
                              : campaign_is_pocket(r->arg))) {
        uint8_t has = mission_gear(s->sysop);

        if (!s->sysop) {
            return 0;
        }
        snprintf(why, size, "THERE IS A SYS-OP IN THERE.");
        if (r->act == A_CATEGORY) {
            return 1;
        }
        switch (PG_GEAR_TIER(r->arg)) {
        case POCKET_MASK:   return has == GEAR_GAS || has == GEAR_ALL;
        case POCKET_VISOR:  return has == GEAR_LIGHTS || has == GEAR_ALL;
        case POCKET_JAMMER: return has == GEAR_DRONES || has == GEAR_ALL;
        case POCKET_TAP:    return has == GEAR_WARD || has == GEAR_ALL;
        default:            return 1;
        }
    }
#endif
    if (r->act == A_CATEGORY) {
        snprintf(why, size, "SOME WEAR ARMOR %d.", s->armor);
        return s->armor >= 2;
    }
    if (r->act == A_SOFTWARE) {
        return (HUB_STOCK[r->arg].id == ROM_SERVO_LOCK) == bots &&
               crowd_line(why, size, bots ? s->machines : s->humans,
                          bots ? "BOT" : "GUARD");
    }
    if (r->act != A_BUY_ITEM) {
        return 0;
    }
    switch (r->arg) {
    case ITEM_EMP:
#ifdef MIS_POD
        if (mission_gear(s->sysop) == GEAR_DRONES) {
            snprintf(why, size, "ONE DROPS A SYS-OP'S DRONE.");
            return 1;
        }
        if (mission_gear(s->sysop) == GEAR_WARD) {
            snprintf(why, size, "IT SHORTS THEIR SHIELDS.");
            return 1;
        }
        if (mission_gear(s->sysop) == GEAR_ALL) {
            snprintf(why, size, "GOOD FOR SHIELDS AND DRONES");
            return 1;
        }
#endif
        return bots && crowd_line(why, size, s->machines, "BOT");
    case ITEM_FRAG:
        return !bots && crowd_line(why, size, s->humans, "GUARD");
    case ITEM_JAMMER:
        return s->turrets && crowd_line(why, size, s->turrets, "TURRET");
    case ITEM_BREACH_SPIKE:
        snprintf(why, size, "THE VAULT IS AIR-GAPPED.");
        return s->dark;
    case ITEM_AP_ROUNDS:
#ifdef MIS_POD
        if (s->sysop) {
            snprintf(why, size, "THEY GET INTO A SYS-OP'S POD.");
            return 1;
        }
#endif
        if (s->turrets) {
            return crowd_line(why, size, s->turrets, "TURRET");
        }
        snprintf(why, size, "SOME WEAR ARMOR %d.", s->armor);
        return s->armor >= 2;
    case ITEM_SHOCK_ROUNDS:
        return bots && crowd_line(why, size, s->machines, "BOT");
    case ITEM_FRAG_PACK:
        snprintf(why, size, "THE GUARDS STAND IN GROUPS.");
        return s->crowd;
    case ITEM_TRAUMA_KIT:
        snprintf(why, size, s->boss ? "THERE IS A HEAVY HITTER INSIDE."
                                    : "IT WILL BE A LONG FIGHT.");
        return s->boss || s->humans + s->machines >= 5;
    case ITEM_CLOAK:
        snprintf(why, size, "THERE IS A CAPTIVE TO WALK OUT.");
        return s->captive;
    default:
        return 0;
    }
}

/* The cache: all that can go along on a job, to buy on the spot. What suits
 * this one comes first. */
static void build_pack(HubApp *app, int selected)
{
    static const uint8_t tool[] = {
        ITEM_EMP, ITEM_FRAG, ITEM_JAMMER, ITEM_RAM_BATTERY, ITEM_BREACH_SPIKE,
        ITEM_SPLICER, ITEM_AP_ROUNDS, ITEM_SHOCK_ROUNDS, ITEM_FRAG_PACK,
        ITEM_TRAUMA_KIT, ITEM_CLOAK
    };
    const Campaign *c = &app->c;
    const Row *at;
    char why[INFO_COLS + 1];
    int i, pass;

    set_title("THE CACHE");
    for (pass = 1; pass >= 0; --pass) {
        for (i = 0; i < HUB_SOFTWARE + (int)sizeof tool; ++i) {
            Row r;

            r.act = i < HUB_SOFTWARE ? A_SOFTWARE : A_BUY_ITEM;
            r.arg = (uint8_t)(i < HUB_SOFTWARE ? i : tool[i - HUB_SOFTWARE]);
            if (r.act == A_SOFTWARE
                    ? HUB_STOCK[i].kind != SOFT_ROM ||
                      (HUB_STOCK[i].id != ROM_SERVO_LOCK &&
                       HUB_STOCK[i].id != ROM_OPTIC_GLITCH)
                    : r.arg >= ITEM_AP_ROUNDS &&      /* nobody to use it */
                      !campaign_has_specialty(
                          c, (uint8_t)(r.arg - ITEM_AP_ROUNDS))) {
                continue;
            }
            if (fits_job(c, &r, why, sizeof why) == pass) {
                add(r.act, r.arg, C_WHITE, "%s", r.act == A_SOFTWARE
                    ? HUB_STOCK[i].name : hub_item_name(r.arg));
            }
        }
    }
    BLANK();
    add(A_GO, SCR_INTEL, C_WHITE, "READ THE INTEL");
    add(A_CATEGORY, GEAR_WEAPON, C_WHITE, "GUNS");
#ifdef CAM_POCKETS
    add(A_CATEGORY, GEAR_POCKET, C_WHITE, "POCKETS");
#endif
    BACK();

    at = &menu.row[selected];
    if (at->act == A_BUY_ITEM) {
        info(C_WHITE, "%s", item_what[at->arg]);
        info(c->items[at->arg] ? C_LGREEN : C_LGREY, "YOU HAVE %d.",
             c->items[at->arg]);
    } else if (at->act == A_SOFTWARE) {
        info(C_WHITE, "%s", HUB_STOCK[at->arg].what);
        if (hub_owns(c, at->arg)) {
            info(C_LGREEN, "ON YOUR DECK.");
        }
#ifdef CAM_POCKETS
    } else if (at->act == A_CATEGORY && at->arg == GEAR_POCKET) {
        info(C_WHITE, "MASKS, VISORS AND THE LIKE, FOR THE CREW'S POCKETS.");
#endif
    } else if (at->act == A_CATEGORY) {
        for (i = 0, pass = 0; i < CAM_SQUAD_MAX; ++i) {
            pass += c->squad[i].level &&
                    PG_GEAR_TIER(c->squad[i].weapon) >= 3;
        }
        info(C_WHITE, "TIER 3 AND UP GET THROUGH ARMOR.");
        info(pass ? C_LGREEN : C_LGREY, "%d OF YOUR CREW %s ONE.", pass,
             pass == 1 ? "HAS" : "HAVE");
    }
    if (fits_job(c, at, why, sizeof why)) {
        info(C_YELLOW, "%s", why);
    }
}
#else
static void build_pack(HubApp *app)
{
    const Campaign *c = &app->c;
    const Site *s = survey(c);
    int i, ap = 0;

    set_title("WHAT TO PACK");
    if (s->turrets) {
        advise("IFF_FLIP", "GUN", (c->deck.roms >> ROM_IFF_FLIP) & 1);
    }
    if (s->machines) {
        advise("SERVO_LOCK", "BOTS", (c->deck.roms >> ROM_SERVO_LOCK) & 1);
        advise("EMP GRENADE", "BOTS", c->items[ITEM_EMP] > 0);
    }
    if (s->humans) {
        advise("OPTIC_GLITCH", "GUARDS",
               (c->deck.roms >> ROM_OPTIC_GLITCH) & 1);
        advise("THERMAL FRAG", "GUARDS", c->items[ITEM_FRAG] > 0);
    }
    if (s->armor >= 2) {
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            ap += c->squad[i].level && PG_GEAR_TIER(c->squad[i].weapon) >= 3;
        }
        advise("T3+ GUNS", "ARMOR", ap > 0);
    }
    if (s->dark) {
        advise("BREACH SPIKE", "VAULT", c->items[ITEM_BREACH_SPIKE] > 0);
    }
    for (i = 0; i < SPEC_COUNT; ++i) {
        /* A cloak is for a captive, not for a pay rise. */
        if (calls_for(s, i) && (i != SPEC_FACE || s->captive)) {
            advise(hub_item_name((uint8_t)(ITEM_AP_ROUNDS + i)), "KIT",
                   c->items[ITEM_AP_ROUNDS + i] > 0);
        }
    }
    BLANK();
    add(A_GO, SCR_PREP, C_LGREEN, "PREP THE CREW");
    BACK();
    info(C_MGREY, "QUICK-HACKS: PATCH'S STALL");
    info(C_MGREY, "THE REST: SHADOW-MARKET");
}
#endif

static void build_shops(HubApp *app, int selected)
{
    (void)app;
    set_title("THE SHOPS");
    add(A_GO, SCR_MARKET, C_WHITE, "SHADOW-MARKET");
    add(A_GO, SCR_GARAGE, C_WHITE, "SPARKY'S GARAGE");
    add(A_GO, SCR_PATCH, C_WHITE, "PATCH'S STALL");
    BACK();
    switch (menu.row[selected].act == A_GO ? menu.row[selected].arg : 0) {
    case SCR_MARKET: info(C_WHITE, "GUNS, ARMOR, DECKS, KIT."); break;
    case SCR_GARAGE: info(C_WHITE, "VANS, VAN MODS AND REPAIRS."); break;
    case SCR_PATCH:  info(C_WHITE, "QUICK-HACKS AND PIRATE CHIPS."); break;
    default:         break;
    }
}

static void build_market(void)
{
    set_title("SHADOW-MARKET");
    TEXT(C_CYAN, "NO RECEIPTS. NO REFUNDS.");
    BLANK();
    add(A_CATEGORY, GEAR_WEAPON, C_WHITE, "WEAPONS");
    add(A_CATEGORY, GEAR_ARMOR, C_WHITE, "ARMOR");
    add(A_CATEGORY, GEAR_DECK, C_WHITE, "CYBERDECKS");
#ifdef CAM_POCKETS
    add(A_CATEGORY, GEAR_POCKET, C_WHITE, "POCKET GEAR");
#endif
    add(A_GO, SCR_ORDNANCE, C_WHITE, "ORDNANCE AND TOOLS");
    add(A_GO, SCR_KIT, C_WHITE, "SPECIALIST KIT");
    add(A_GO, SCR_SELL, C_WHITE, "SELL FROM THE STASH");
    BLANK();
    BACK();
    info(C_MGREY, "GEAR GOES TO YOUR STASH.");
    info(C_MGREY, TAB("HAND IT OUT AT [C] CREW.",
                      "HAND IT OUT UNDER CREW."));
}

/* By tier. */
HUB_OWN const int gear_ram[5] = { 12, 16, 24, 32, 40 };
HUB_OWN const int gear_prog[5] = { 1, 1, 2, 2, 3 };
HUB_OWN const int gear_dmg[5] = { 6, 8, 10, 11, 15 };
HUB_OWN const int gear_pierce[5] = { 0, 0, 1, 2, 5 };

/* What is on sale there. Pocket gear says so itself. */
HUB_OWN uint8_t ware_of(const HubApp *app, const Row *r)
{
#ifdef CAM_POCKETS
    if (campaign_is_pocket(r->arg)) {
        return r->arg;
    }
#endif
    return PG_GEAR(app->kind, r->arg, app->cond);
}

static void gear_info(uint8_t gear)
{
    int t = PG_GEAR_TIER(gear);

#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {          /* the card says what it does  */
        return;
    }
#endif
    switch (PG_GEAR_KIND(gear)) {
    case GEAR_WEAPON:
        info(C_WHITE, "DAMAGE %d  PIERCE %d", gear_dmg[t - 1],
             gear_pierce[t - 1]);
        break;
    case GEAR_ARMOR:
        info(C_WHITE, "ARMOR %d", t);
        break;
    default:
        info(C_WHITE, "%d MU  CPU +%d  PROG +%d", gear_ram[t - 1],
             t - 1, gear_prog[t - 1]);
        info(C_WHITE, "THRUST %d  DAEMONS %d", 40 + t * 20,
             t >= 4 ? 3 : t >= 2 ? 2 : 1);
        break;
    }
    info(cond_color(gear), "%s: %d TO D20%s",
         cond_name[PG_GEAR_COND(gear)], campaign_roll_mod(gear),
         PG_GEAR_COND(gear) == BJ_COND_JUNK ? ", GLITCHES" : " ROLLS");
}

static void build_gear(HubApp *app, int selected)
{
    static const char *title[GEAR_KINDS] = { "WEAPONS", "ARMOR", "CYBERDECKS" };
    int tier;

#ifdef CAM_POCKETS
    if (app->kind == GEAR_POCKET) {
        set_title("POCKET GEAR");
        for (tier = 1; tier < POCKET_END; ++tier) {
            uint8_t gear = PG_GEAR(GEAR_POCKET, tier, BJ_COND_MINT);

            add(A_BUY_GEAR, gear, C_WHITE, "%-15.15s" YEN "%5lu",
                hub_gear_name(gear), (unsigned long)hub_gear_price(gear));
        }
        BACK();
        return;
    }
#endif
    set_title(title[app->kind]);
    add(A_CONDITION, 0, C_CYAN, "CONDITION  < %s >", cond_name[app->cond]);
    BLANK();
    for (tier = HUB_FROM_TIER(app->kind); tier <= 5; ++tier) {
        uint8_t gear = PG_GEAR(app->kind, tier, app->cond);
        uint32_t price = hub_gear_price(gear);

        add(A_BUY_GEAR, tier, afford(app, price), "T%d %-15.15s" YEN "%5lu",
            tier, hub_gear_name(gear), (unsigned long)price);
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_BUY_GEAR) {
        gear_info(PG_GEAR(app->kind, menu.row[selected].arg, app->cond));
    } else {
#ifdef MIS_ICONS
        info(C_WHITE, "PRESS TO CHANGE IT.");
        info(C_LGREY, "FAIR AND JUNK COST LESS, BUT TAKE 1 OR 3 OFF ROLLS.");
#else
        info(C_MGREY, "LEFT/RIGHT CHANGES IT.");
#endif
    }
}

static void build_ordnance(HubApp *app, int selected)
{
    int i;

    set_title("ORDNANCE AND TOOLS");
    HEAD("  ITEM          PRICE HAVE");
    for (i = 0; i < ITEM_AP_ROUNDS; ++i) {
        add(A_BUY_ITEM, i, afford(app, hub_item_price((uint8_t)i)),
            "%-14.14s" YEN "%5u %2u", hub_item_name((uint8_t)i),
            hub_item_price((uint8_t)i), app->c.items[i]);
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_BUY_ITEM) {
        info(C_WHITE, "%s", item_what[menu.row[selected].arg]);
    }
}

static void build_kit(HubApp *app, int selected)
{
    int i;

    set_title("SPECIALIST KIT");
    HEAD("  ITEM           COST HAVE");
    for (i = ITEM_AP_ROUNDS; i < ITEM_COUNT; ++i) {
        add(A_BUY_ITEM, i, afford(app, hub_item_price((uint8_t)i)),
            "%-15.15s" YEN "%3u %2u", hub_item_name((uint8_t)i),
            hub_item_price((uint8_t)i), app->c.items[i]);
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_BUY_ITEM) {
        uint8_t spec = (uint8_t)(menu.row[selected].arg - ITEM_AP_ROUNDS);
        int have = campaign_has_specialty(&app->c, spec);

        info(C_WHITE, "%s", item_what[menu.row[selected].arg]);
        info(have ? C_LGREEN : C_YELLOW,
             have ? "YOU HAVE A %s." : "NO %s ON THE CREW.",
             hub_specialty_name(spec));
    }
}

#define ANY_KIND 0xFF

/* One row per stashed item of the given kind, or of ANY_KIND. */
static int stash_rows(const Campaign *c, int act, int kind, int with_price)
{
    int i, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        uint8_t g = c->stash[i];

        if (!g || (kind != ANY_KIND && PG_GEAR_KIND(g) != kind
#ifdef CAM_POCKETS
                   && !(kind == GEAR_POCKET && campaign_is_pocket(g))
#endif
                   )) {
            continue;
        }
        if (with_price) {
            add(act, i, cond_color(g), "%-15.15s  " YEN "%5lu",
                hub_gear_name(g), (unsigned long)hub_sell_price(g));
        } else {
            add(act, i, cond_color(g), "%-15.15s %s", hub_gear_name(g),
                cond_name[PG_GEAR_COND(g)]);
        }
        ++n;
    }
    return n;
}

static void build_sell(HubApp *app, int selected)
{
    set_title("SELL FROM THE STASH");
    if (!stash_rows(&app->c, A_SELL, ANY_KIND, 1)) {
        TEXT(C_MGREY, "YOUR STASH IS EMPTY.");
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_SELL) {
        gear_info(app->c.stash[menu.row[selected].arg]);
    }
    info(C_MGREY, "YOU GET HALF THE PRICE.");
}

static void build_garage(HubApp *app, int selected)
{
    static const uint8_t mods[4] = {
        VAN_SIGINT_DISH, VAN_TRUNK_MAINFRAME, VAN_FARADAY_HULL, VAN_LOOT_MULE
    };
    const Campaign *c = &app->c;
    int i, used = 0;

    set_title("SPARKY'S GARAGE");
    add(A_BUY_ITEM, ITEM_REPAIR_KIT, afford(app, 350),
        "%-16s " YEN "%6u", "BUY REPAIR KIT",
        hub_item_price(ITEM_REPAIR_KIT));
    add(A_GO, SCR_REPAIR, C_WHITE, "REPAIR SOMETHING");
    HEAD(campaign_driver_has(c, DRV_COUSIN) ? "  MODS: COUSIN, 1/4 OFF"
                                            : "  VAN MODS");
    for (i = 0; i < 4; ++i) {
        if (c->vehicle.mods & mods[i]) {
            ++used;
            add(A_MOD, i, C_LGREEN, "%-16s FITTED", hub_mod_name(mods[i]));
        } else {
            uint16_t price = hub_garage_price(c, hub_mod_price(mods[i]));

            add(A_MOD, i, afford(app, price), "%-16s " YEN "%6u",
                hub_mod_name(mods[i]), price);
        }
    }
    if (c->vehicle.chassis < 4) {
        uint8_t next = (uint8_t)(c->vehicle.chassis + 1);

        uint16_t price = hub_garage_price(c, hub_chassis_price(next));

        add(A_CHASSIS, 0, afford(app, price), "GET %-13.13s" YEN "%6u",
            hub_chassis_name(next), price);
    } else {
        HEAD("  NOTHING BEATS YOUR APC.");
    }
    BACK();

    if (menu.row[selected].act == A_MOD) {
        info(C_WHITE, "%s", mod_what[menu.row[selected].arg]);
    } else if (menu.row[selected].act == A_CHASSIS) {
        info(C_WHITE, "ONE MORE MOD SLOT");
    }
    info(C_MGREY, "%s %d/%u MODS",
         hub_chassis_name(c->vehicle.chassis), used,
         campaign_mod_slots(c));
}

static void build_repair(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int i, before;

    set_title("REPAIR");
    TEXT(C_CYAN, "REPAIR KITS: %u", c->items[ITEM_REPAIR_KIT]);
    before = menu.n;
    if (PG_GEAR_COND(c->deck.gear)) {
        add(A_REPAIR, REPAIR_DECK << 4, cond_color(c->deck.gear),
            "DECK    %-15.15s", hub_gear_name(c->deck.gear));
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *m = &c->squad[i];

        if (m->level && PG_GEAR_COND(m->weapon)) {
            add(A_REPAIR, REPAIR_WEAPON << 4 | i, cond_color(m->weapon),
                "%-7.7s %-15.15s", m->name, hub_gear_name(m->weapon));
        }
        if (m->level && PG_GEAR_COND(m->armor)) {
            add(A_REPAIR, REPAIR_ARMOR << 4 | i, cond_color(m->armor),
                "%-7.7s %-15.15s", m->name, hub_gear_name(m->armor));
        }
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        uint8_t g = c->stash[i];

        if (g && PG_GEAR_COND(g)) {
            add(A_REPAIR, REPAIR_STASH << 4 | i, cond_color(g),
                "STASH   %-15.15s", hub_gear_name(g));
        }
    }
    if (menu.n == before) {
        TEXT(C_LGREEN, "EVERYTHING IS MINT.");
    }
    BLANK();
    BACK();
    if (menu.row[selected].act == A_REPAIR) {
        uint8_t g = gear_at(c, menu.row[selected].arg);

        info(cond_color(g), "IT IS %s NOW.", cond_name[PG_GEAR_COND(g)]);
    }
    info(C_MGREY, "ONE KIT LIFTS IT ONE STEP.");
}

static void build_patch(HubApp *app, int selected)
{
    int i;

    set_title("PATCH'S STALL");
    add(A_GO, SCR_LOADOUT, C_CYAN, "SET YOUR LOADOUT >");
    for (i = 0; i < HUB_SOFTWARE; ++i) {
        if (hub_owns(&app->c, (uint8_t)i)) {
            add(A_SOFTWARE, i, C_LGREEN, "%-18s OWNED", HUB_STOCK[i].name);
        } else {
            add(A_SOFTWARE, i, afford(app, HUB_STOCK[i].price),
                "%-17.17s" YEN "%5u", HUB_STOCK[i].name, HUB_STOCK[i].price);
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
    int i;

    set_title("LOADOUT");
    HEAD("  DAEMONS: DECK RUNS %d", daemon_room(c));
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        int color = daemon_color(c, i);

        add(A_DAEMON, i, color, "%-5s %-11s %s", button[i], daemon_name[i],
            color == C_LGREEN ? "ON" : color == C_WHITE ? "OFF"
            : color == C_YELLOW ? "FULL" : "NONE");
    }
    BLANK();
    add(A_PROGRAM, 0, C_WHITE, "ATTACK <%s>",
        program_name[c->deck.attack_program]);
    add(A_TRACK, 0, C_WHITE, "MUSIC <%s>", track_name[c->deck.sid_track]);
    BLANK();
    BACK();
#ifdef MIS_ICONS
    switch (menu.row[selected].act) {
    case A_DAEMON:
        info(C_WHITE, "%s", daemon_what[menu.row[selected].arg % 3]);
        break;
    case A_PROGRAM:
        info(C_WHITE, "%s", program_what[c->deck.attack_program % 3]);
        break;
    case A_TRACK:
        info(C_WHITE, "PLAYS IN THE DASH AND IN A SYS-OP FIGHT.");
        break;
    default:
        break;
    }
#endif
    info(C_CYAN, "AUTORUN V%u  SAFE_TRACE %s", c->deck.autorun_tier,
         c->deck.safe_trace ? "ON" : "OFF");
    info(C_MGREY, menu.row[selected].act == A_DAEMON
         ? "PRESS TO LOAD OR UNLOAD." : "PRESS TO CHANGE.");
}

static int trait_color(uint16_t bit)
{
    return bit & DRV_FLAWS ? C_LRED : C_LGREEN;
}

/* The traits among these that a driver shows: one by its name, more by a word
 * each, joined up. */
static const char *driver_traits(const Driver *d, uint16_t among)
{
    static const char *const word[DRV_TRAITS] = {
        "PARKS", "CASUAL", "PLATES", "EXTRACT", "CHOP",
        "SKIMS", "BILLS", "NODS", "LEADFOOT"
    };
    static char all[COLS + 1];
    uint16_t bits = (uint16_t)(d->traits & among);
    int k;

    if (!(bits & (uint16_t)(bits - 1))) {
        return bits ? hub_trait_name(bits) : "";
    }
    all[0] = 0;
    for (k = 0; k < DRV_TRAITS; ++k) {
        if (bits & (1u << k)) {
            snprintf(all + strlen(all), sizeof all - strlen(all), "%s%s",
                     all[0] ? "+" : "", word[k]);
        }
    }
    return all;
}

/* A driver at the bar, in three lines: the page is full. */
static void driver_brief(const Driver *d)
{
    uint16_t perks = (uint16_t)(d->traits & DRV_PERKS);
    uint16_t flaws = (uint16_t)(d->traits & DRV_FLAWS);
    int k;

    for (k = 0; k < DRV_TRAITS; ++k) {
        if (perks & (1u << k)) {
            /* Alone it has room for all it does. */
            info(C_LGREEN, "%s", (1u << k) == DRV_PLATES &&
                 perks != DRV_PLATES ? "+5%, +2 MU, EATS A FUMBLE"
                                     : trait_what[k]);
        }
    }
    info(flaws ? C_LRED : C_MGREY, "TAKES %u%%. %s", campaign_driver_rate(d),
         driver_traits(d, DRV_FLAWS));
}

/* What has shown about a driver, and the price. */
static void driver_info(const Driver *d)
{
    uint16_t bit;
    int k, shown = 0;

    for (k = 0; k < DRV_TRAITS; ++k) {
        bit = (uint16_t)(1u << k);
        if (!(d->traits & bit)) {
            continue;
        }
        if (!shown++) {
            info(trait_color(bit), "%s", trait_what[k]);
        } else {
            info(trait_color(bit), "ALSO %s", hub_trait_name(bit));
        }
    }
    info(C_MGREY, "TAKES %u%% OF THE PAY.", campaign_driver_rate(d));
}

/* Which contact is the next one well again, or how many there are if nobody is
 * laid up. */
static int next_well(const Campaign *c)
{
    int i, n = campaign_contacts(c), next = n;

    for (i = 0; i < n; ++i) {
        if (c->contacts[i].away &&
            (next == n || c->contacts[i].away < c->contacts[next].away)) {
            next = i;
        }
    }
    return next;
}

static void build_calls(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int i, n = campaign_contacts(c), next = next_well(c);

    set_title("MERCS YOU KNOW");
    if (!n) {
        TEXT(C_MGREY, "NO MERCS YET. ANYONE YOU LET GO, OR WHO GOES DOWN, "
             "IS IN HERE.");
    } else {
        HEAD("  NAME    TRADE    LV");
    }
    for (i = 0; i < n; ++i) {
        const Contact *k = &c->contacts[i];

        if (k->away) {
            add(A_CALL, i, C_MGREY, "%-7.7s OUT %u DAY%s", k->name,
                k->away, k->away == 1 ? "" : "S");
        } else {
            add(A_CALL, i, C_WHITE, "%-7.7s %-8s %u", k->name,
                hub_specialty_name(campaign_specialty(k->name)), k->level);
        }
    }
    BLANK();
    if (next < n) {
        add(A_HEAL, 0, C_WHITE, "WAIT FOR %.7s: %u DAY%s",
            c->contacts[next].name, c->contacts[next].away,
            c->contacts[next].away == 1 ? "" : "S");
    }
    BACK();
    if (menu.row[selected].act == A_HEAL) {
        info(C_WHITE, "TODAY'S JOBS WILL BE GONE.");
    }
    if (menu.row[selected].act == A_CALL) {
        const Contact *k = &c->contacts[menu.row[selected].arg];

        if (k->away) {
            info(C_LRED, "LAID UP FOR %u MORE DAY%s.", k->away,
                 k->away == 1 ? "" : "S");
            info(C_MGREY, "A JOB TAKES A DAY TOO.");
        } else {
            info(C_WHITE, "%s", spec_what[campaign_specialty(k->name)]);
            info(C_WHITE, "HP %u  ATTACK +%u  CUT %u%%",
                 campaign_max_hp(k->level), campaign_attack(k->level),
                 campaign_cut_pct(k->level));
            info(C_LGREEN, "SEARCH %u  LOCKS %u",
                 campaign_search(k->name, k->level),
                 campaign_locks(k->name, k->level));
            info_cyber(campaign_cyber(c, k->name, k->level), CYBER_LINE);
        }
    }
    info(C_MGREY, "CREW %d/%d", crew_count(c), CAM_SQUAD_MAX);
}

static void build_wheels(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int i, n = campaign_drivers(c);

    set_title("DRIVERS YOU KNOW");
    add(A_GO, SCR_DRIVER, C_LGREEN, "%-8.8s%2u YOURS", c->driver.name,
        c->driver.level);
    for (i = 0; i < n; ++i) {
        add(A_CALL_DRIVER, i, C_WHITE, "%-8.8s%2u",
            c->drivers[i].name, c->drivers[i].level);
    }
    BLANK();
    BACK();
    if (!n) {
        info(C_MGREY, "NO OTHERS YET.");
    }
    if (menu.row[selected].act == A_CALL_DRIVER) {
        driver_info(&c->drivers[menu.row[selected].arg]);
    }
}

static void build_driver(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    const Driver *d = &c->driver;
    int i;

    set_title(d->name);
    TEXT(C_CYAN, "THE DRIVER");
    TEXT(C_CYAN, "LEVEL %u/5", d->level);
    TEXT(C_WHITE, "XP %u", d->xp);
    TEXT(C_WHITE, "TAKES %u%%", campaign_driver_cut(c));
    BLANK();
    for (i = 0; i < DRV_TRAITS; ++i) {
        uint16_t bit = (uint16_t)(1u << i);

        if (d->traits & bit) {
            add(A_TRAIT, i, trait_color(bit), "%s", hub_trait_name(bit));
        }
    }
    /* The rest is as wide as the pane, so it starts under the face. */
    while (menu.n < FACE_ROWS) {
        BLANK();
    }
    add(A_GO, SCR_WHEELS, C_WHITE, "DRIVERS YOU KNOW");
    add(A_GO, SCR_RICK, C_WHITE, "FIND ANOTHER DRIVER");
    BACK();
    if (menu.row[selected].act == A_TRAIT) {
        info(C_WHITE, "%s", trait_what[menu.row[selected].arg]);
    }
    if (d->level < CAM_LEVEL_MAX) {
        info(C_MGREY, "MORE SHOWS AS THEY LEVEL.");
    }
}

static void build_runner(HubApp *app)
{
    const Campaign *c = &app->c;
    char line[PANE_COLS + 1];
    int p, n = 0;

    set_title(c->netrunner.handle);
    TEXT(C_YELLOW, "NETRUNNER");
    TEXT(C_CYAN, "LEVEL %u  XP %u", c->netrunner.level, c->netrunner.xp);
    TEXT(C_CYAN, "REF %u", c->netrunner.ref);
    TEXT(cond_color(c->deck.gear), "DECK T%u %s", campaign_deck_tier(c),
         cond_name[PG_GEAR_COND(c->deck.gear)]);
    TEXT(C_WHITE, "CPU +%u", campaign_deck_cpu(c));
    UNDER_FACE();
    /* Under the face, where a row is the pane's full width. */
    p = edge_index(c->netrunner.skill_flags);
    TEXT(C_YELLOW, "EDGE: %s", edges[p].name);
    TEXT(C_WHITE, "%s", edges[p].brief);
    TEXT(C_WHITE, "%s", edges[p].fight);
    add(A_GO, SCR_LOADOUT, C_WHITE, "DECK LOADOUT");
    add(A_DECK, 0, C_WHITE, "SWAP THE DECK");
    BACK();

    info(C_MGREY, "PAYLOADS YOU OWN");
    line[0] = 0;
    for (p = PAY_NONE + 1; p < PAY_COUNT; ++p) {
        if (!(c->payloads & (1u << p))) {
            continue;
        }
        snprintf(line + strlen(line), sizeof line - strlen(line), "%s%s",
                 n & 1 ? "  " : "", hub_payload_name((uint8_t)p));
        if (++n % 2 == 0) {
            info(C_WHITE, "%s", line);
            line[0] = 0;
        }
    }
    if (line[0]) {
        info(C_WHITE, "%s", line);
    }
}

static void build_rick(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    Recruit r;
    int i;

    set_title("SLICK-RICK'S BAR");
    HEAD("  MERC   LV TRADE");
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(c, (uint8_t)i, &r);
        add(A_RECRUIT, i, r.taken ? C_MGREY : C_WHITE, "%-7.7s%2u %s",
            r.name, r.level, r.taken ? "ON CREW"
            : hub_specialty_name(campaign_specialty(r.name)));
    }
    HEAD("  DRIVER LV PERKS");
    add(A_GO, SCR_DRIVER, C_LGREEN, "%-7.7s%2u YOURS", c->driver.name,
        c->driver.level);
    for (i = 0; i < HUB_DRIVERS; ++i) {
        Driver d;

        if (!hub_driver(c, (uint8_t)i, &d)) {
            add(A_DRIVER, i, C_WHITE, "%-7.7s%2u %s", d.name, d.level,
                driver_traits(&d, DRV_PERKS));
        }
    }
    BLANK();
    add(A_SLEEP, 0, C_WHITE, "WAIT A DAY");
    BACK();
    if (menu.row[selected].act == A_DRIVER) {
        Driver d;

        hub_driver(c, menu.row[selected].arg, &d);
        driver_brief(&d);
        return;
    }
    if (menu.row[selected].act == A_RECRUIT) {
        hub_recruit(c, menu.row[selected].arg, &r);
        info(C_WHITE, "%s", spec_what[campaign_specialty(r.name)]);
        info(C_WHITE, "HP %u  ATK +%u  CUT %u%%", campaign_max_hp(r.level),
             campaign_attack(r.level), campaign_cut_pct(r.level));
        info(C_LGREEN, "SEARCH %u  LOCKS %u",
             campaign_search(r.name, r.level),
             campaign_locks(r.name, r.level));
        info_cyber(campaign_cyber(c, r.name, r.level), CYBER_LINE);
        return;
    }
    if (menu.row[selected].act == A_SLEEP) {
        info(C_WHITE, "NEW FACES, NEW JOBS.");
        info(C_CYAN, "NEW HIRES ARE LEVEL %u-%u.", hub_recruit_low(c),
             hub_recruit_low(c) + 1);
    }
    info(C_MGREY, "NO FEE. CREW %d/%d AT %u%%", crew_count(c),
         CAM_SQUAD_MAX, campaign_payroll_pct(c));
}

static void build_crew(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    int i;

    set_title("CREW AND GEAR");
    add(A_GO, SCR_RUNNER, C_CYAN, "%s  NETRUNNER L%u", c->netrunner.handle,
        c->netrunner.level);
    BLANK();
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *m = &c->squad[i];

        if (m->level) {
            add(A_MERC, i, C_WHITE, "%d %-8.8s %-8s L%u", i + 1, m->name,
                hub_specialty_name(campaign_specialty(m->name)), m->level);
        } else {
            add(A_GO, SCR_RICK, C_MGREY, "%d OPEN SLOT", i + 1);
        }
    }
    BLANK();
    add(A_DECK, 0, cond_color(c->deck.gear), "DECK %s %s",
        hub_gear_name(c->deck.gear), cond_name[PG_GEAR_COND(c->deck.gear)]);
    add(A_GO, SCR_DRIVER, C_WHITE, "DRIVER %s L%u", c->driver.name,
        c->driver.level);
    add(A_GO, SCR_RICK, C_WHITE, "SLICK-RICK'S: HIRE");
    BLANK();
    BACK();
    if (menu.row[selected].act == A_MERC) {
        const SquadMember *m = &c->squad[menu.row[selected].arg];

        info(cond_color(m->weapon), "%s %s", hub_gear_name(m->weapon),
             cond_name[PG_GEAR_COND(m->weapon)]);
        info(cond_color(m->armor), "%s %s", hub_gear_name(m->armor),
             cond_name[PG_GEAR_COND(m->armor)]);
#ifdef CAM_POCKETS
        for (i = 0; i < CAM_POCKETS; ++i) {
            if (m->pocket[i]) {
                info(C_YELLOW, "%s", hub_gear_name(m->pocket[i]));
            }
        }
#endif
        info_cyber(campaign_cyber(c, m->name, m->level), CYBER_NAMES);
    } else if (menu.row[selected].act == A_DECK) {
        info(C_WHITE, "SWAP IN A DECK FROM THE STASH");
    }
#ifdef MIS_ICONS
    if (menu.row[selected].act == A_GO) {
        switch (menu.row[selected].arg) {
        case SCR_DRIVER:
            driver_info(&c->driver);
            break;
        case SCR_RUNNER:
            i = edge_index(c->netrunner.skill_flags);
            info(C_YELLOW, "%s", edges[i].name);
            info(C_WHITE, "%s", edges[i].brief);
            break;
        default:
            info(C_WHITE, "MEET NEW PEOPLE AT THE BAR.");
            info(C_MGREY, "CREW %d/%d", crew_count(c), CAM_SQUAD_MAX);
            break;
        }
    }
#endif
}

static void build_merc(HubApp *app)
{
    const SquadMember *m = &app->c.squad[app->seat];
    uint8_t chrome = campaign_cyber(&app->c, m->name, m->level), i;

    set_title(m->name);
    /* Short lines: the face stands beside them. */
    TEXT(C_YELLOW, "%s",
         hub_specialty_name(campaign_specialty(m->name)));
    TEXT(C_CYAN, "LEVEL %u  XP %u", m->level, m->xp);
    TEXT(C_CYAN, "TAKES %u%%", campaign_cut_pct(m->level));
    TEXT(C_WHITE, "HP %u/%u  ATK +%u", m->hp, campaign_max_hp(m->level),
         campaign_attack(m->level));
    TEXT(C_WHITE, "DMG %u  PIERCE %u", campaign_damage(m),
         campaign_pierce(m));
    TEXT(C_WHITE, "ARMOR %u", campaign_armor(m));
    TEXT(C_LGREEN, "SEARCH %u  LOCKS %u",
         campaign_search(m->name, m->level),
         campaign_locks(m->name, m->level));
    for (i = 0; i < CYB_COUNT; ++i) {
        if (chrome & (1u << i)) {
            TEXT(C_CYAN, "%s", hub_cyber_name(i));
        }
    }
    if (m->level < CYB_SECOND) {
        TEXT(C_MGREY, "CYBER AT LV %u",
             m->level < CYB_FIRST ? CYB_FIRST : CYB_SECOND);
    }
    UNDER_FACE();
    add(A_SWAP, GEAR_WEAPON, cond_color(m->weapon), "%s %s",
        hub_gear_name(m->weapon), cond_name[PG_GEAR_COND(m->weapon)]);
    add(A_SWAP, GEAR_ARMOR, cond_color(m->armor), "%s %s",
        hub_gear_name(m->armor), cond_name[PG_GEAR_COND(m->armor)]);
#ifdef CAM_POCKETS
    for (i = 0; i < CAM_POCKETS; ++i) {      /* arg: GEAR_POCKET, and on    */
        add(A_SWAP, GEAR_POCKET + i, C_WHITE, "POCKET %u %s", i + 1,
            m->pocket[i] ? hub_gear_name(m->pocket[i]) : "EMPTY");
    }
#endif
    BLANK();
#ifdef MIS_ICONS
    add(A_GO, SCR_REPLACE, C_WHITE, "REPLACE THEM");
#else
    add(A_DISMISS, 0, C_LRED, app->confirm == A_DISMISS
        ? "PRESS AGAIN TO LET GO" : "LET THEM GO");
#endif
    BACK();
#ifdef MIS_ICONS
    if (menu.row[app->cursor[SCR_MERC]].act == A_GO) {
        info(C_WHITE, "SOMEBODY FROM YOUR PHONE OR THE BAR TAKES THEIR SEAT, "
             "AND THE BETTER GEAR.");
        return;
    }
#endif
    info(C_WHITE, "%s", spec_what[campaign_specialty(m->name)]);
    info_cyber(chrome, CYBER_WHAT);
    /* Three lines are all there is room for under the rows. */
    if (menu.lines < 3) {
        i = (uint8_t)(ITEM_AP_ROUNDS + campaign_specialty(m->name));
        info(C_WHITE, "%s: %u", hub_item_name(i), app->c.items[i]);
    }
    if (menu.lines < 3) {
        info(C_MGREY, "PRESS GEAR TO SWAP IT.");
    }
}

#ifdef MIS_ICONS
/* Everyone who could have this seat: the phone, then the bar, then whoever is
 * laid up. Or nobody. */
static void build_replace(HubApp *app, int selected)
{
    const Campaign *c = &app->c;
    const SquadMember *m = &c->squad[app->seat];
    const Row *r;
    int i, pass, n = campaign_contacts(c);

    set_title("REPLACE");
    snprintf(menu.title, sizeof menu.title, "REPLACE %s", m->name);
    for (pass = 0; pass < 2; ++pass) {
        for (i = 0; i < n; ++i) {
            const Contact *k = &c->contacts[i];

            if (!k->away == !pass) {
                add(A_STEP_IN, i, pass ? C_MGREY : C_WHITE, "%s, LEVEL %u",
                    k->name, k->level);
            }
        }
        for (i = 0; !pass && i < HUB_RECRUITS; ++i) {
            Recruit k;

            hub_recruit(c, (uint8_t)i, &k);
            if (!k.taken) {
                add(A_STEP_IN, CAM_CONTACTS + i, C_WHITE, "%s, LEVEL %u",
                    k.name, k.level);
            }
        }
    }
    add(A_DISMISS, 0, C_LRED, app->confirm == A_DISMISS
        ? "PRESS AGAIN TO LET GO" : "JUST LET THEM GO");
    BACK();
    r = &menu.row[selected];
    if (r->act == A_STEP_IN && r->arg < CAM_CONTACTS &&
        c->contacts[r->arg].away) {
        info(C_LRED, "LAID UP FOR %u MORE DAY%s.", c->contacts[r->arg].away,
             c->contacts[r->arg].away == 1 ? "" : "S");
    } else if (r->act == A_DISMISS) {
        info(C_WHITE, "%s GOES INTO YOUR PHONE, AND THEIR GEAR TO THE STASH.",
             m->name);
        info(C_LGREY, "THE SEAT STAYS OPEN.");
    } else if (r->act == A_BACK) {
        info(C_WHITE, "%s STAYS.", m->name);
    }
}
#endif

static void build_pick(HubApp *app)
{
    static const char *title[GEAR_KINDS] = {
        "CHOOSE A WEAPON", "CHOOSE ARMOR", "CHOOSE A DECK"
    };

#ifdef CAM_POCKETS
    if (app->kind == GEAR_POCKET) {
        set_title("CHOOSE FOR A POCKET");
        if (!stash_rows(&app->c, A_EQUIP, GEAR_POCKET, 0)) {
            TEXT(C_MGREY, "NO POCKET GEAR IN YOUR STASH.");
            TEXT(C_MGREY, "THE SHADOW-MARKET HAS IT.");
        }
        if (app->c.squad[app->seat].pocket[app->pocket]) {
            add(A_UNPOCKET, 0, C_WHITE, "TAKE IT OUT");
        }
        BACK();
        return;
    }
#endif
    set_title(title[app->kind]);
    if (!stash_rows(&app->c, A_EQUIP, app->kind, 0)) {
        TEXT(C_MGREY, "NOTHING IN YOUR STASH FITS.");
        TEXT(C_MGREY, "THE SHADOW-MARKET HAS IT.");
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
        menu.width = app->screen == SCR_CREATE ||
                     app->screen == SCR_OPTIONS ||
#ifndef MIS_ICONS
                     training_page(app->screen) ||
#endif
                     app->screen == SCR_TITLE ? COLS : PANE_COLS;
        switch (app->screen) {
        case SCR_TITLE:    build_title(); break;
        case SCR_OPTIONS:  build_options(app, sel); break;
        case SCR_TRAIN:    build_train(app, sel); break;
        case SCR_RIGS:     build_rigs(app, sel); break;
        case SCR_PROGS:    build_progs(app, sel); break;
        case SCR_CREATE:   build_create(app, sel); break;
        case SCR_PHONE:    build_phone(app, sel); break;
        case SCR_FIXER:    build_fixer(app, sel); break;
        case SCR_SHOPS:    build_shops(app, sel); break;
        case SCR_BRIEF:    build_brief(app); break;
        case SCR_PREP:     build_prep(app); break;
        case SCR_INTEL:    build_intel(app); break;
#ifdef MIS_ICONS
        case SCR_PACK:     build_pack(app, sel); break;
#else
        case SCR_PACK:     build_pack(app); break;
#endif
        case SCR_KIT:      build_kit(app, sel); break;
        case SCR_DRIVER:   build_driver(app, sel); break;
        case SCR_CALLS:    build_calls(app, sel); break;
        case SCR_WHEELS:   build_wheels(app, sel); break;
        case SCR_PAYLOAD:  build_payload(app, sel); break;
        case SCR_MARKET:   build_market(); break;
        case SCR_GEAR:     build_gear(app, sel); break;
        case SCR_ORDNANCE: build_ordnance(app, sel); break;
        case SCR_SELL:     build_sell(app, sel); break;
        case SCR_GARAGE:   build_garage(app, sel); break;
        case SCR_REPAIR:   build_repair(app, sel); break;
        case SCR_PATCH:    build_patch(app, sel); break;
        case SCR_LOADOUT:  build_loadout(app, sel); break;
        case SCR_RICK:     build_rick(app, sel); break;
        case SCR_CREW:     build_crew(app, sel); break;
        case SCR_MERC:     build_merc(app); break;
        case SCR_RUNNER:   build_runner(app); break;
#ifdef MIS_ICONS
        case SCR_REPLACE:  build_replace(app, sel); break;
#endif
#ifdef CAM_SCENES
        case SCR_REELS:    build_reels(app, sel); break;
#endif
        default:           build_pick(app); break;
        }
        if (sel >= menu.n) {
            sel = menu.n - 1;
        }
        while (sel < menu.n && !PICKS(&menu.row[sel])) {
            ++sel;
        }
        if (sel >= menu.n) {
            sel = menu.n - 1;
            while (sel > 0 && !PICKS(&menu.row[sel])) {
                --sel;
            }
        }
        if (sel == app->cursor[app->screen]) {
            break;
        }
        app->cursor[app->screen] = (uint8_t)sel;
    }
#ifdef MIS_ICONS
    if (menu.width == PANE_COLS) {
        tiles_lay(app, &menu);
    }
#endif
}

/* --- acting --------------------------------------------------------------- */

static void say(HubApp *app, const char *fmt, ...)
{
    va_list ap;

    memmove(app->log[0], app->log[1],
            sizeof app->log[0] * (HUB_LOG - 1));
    va_start(ap, fmt);
    vsnprintf(app->log[HUB_LOG - 1], sizeof app->log[0], fmt, ap);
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

/* The theme was number 5 in options files before there was HANDSHAKE_9600, so
 * in them the two are the other way about. */
static uint8_t filed_track(uint8_t track)
{
    return track == SID_TRACK_COBALT ? BJ_SID_HANDSHAKE
         : track == BJ_SID_HANDSHAKE ? SID_TRACK_COBALT : track;
}

/* What the options file holds: the best wins come last, each as two numbers,
 * since the C64 keeps a byte for each. */
#define OPT_BEST 8
#define OPT_LEAD (OPT_BEST + 2 * DIFF_COUNT)
#define OPT_VOLUME (OPT_LEAD + 1)
#ifdef GW_C64
#define OPT_COUNT OPT_VOLUME
#else
#define OPT_COUNT (OPT_VOLUME + 1)
#endif
static unsigned filed[OPT_COUNT];

static void save_options(const HubApp *app)
{
    unsigned *v = filed;
    uint8_t i;

    v[0] = app->difficulty;
    v[1] = filed_track(app->title_track);
    v[2] = app->scanlines;
    v[3] = app->title_style;
    v[4] = app->curve;
    v[5] = app->border;
    v[6] = app->window;
    v[7] = app->speed;
    for (i = 0; i < DIFF_COUNT; ++i) {
        v[OPT_BEST + 2 * i] = app->best[i] & 0xFFu;
        v[OPT_BEST + 1 + 2 * i] = app->best[i] >> 8;
    }
#ifdef MIS_ORDERS
    v[OPT_LEAD] = app->lead;
#endif
#ifndef GW_C64
    v[OPT_VOLUME] = app->volume;
#endif
    savefile_write_options(app->save_path, v, OPT_COUNT);
}

static void load_options(HubApp *app)
{
    unsigned *v = filed;
    int got = savefile_read_options(app->save_path, v, OPT_COUNT);
    uint8_t i;

    /* The first four are all an older file has. */
    if (got >= 4 && v[0] < DIFF_COUNT && v[1] < SID_TRACK_ALL &&
        v[2] < SCAN_COUNT && v[3] < TITLE_STYLES) {
        app->difficulty = (uint8_t)v[0];
        app->title_track = filed_track((uint8_t)v[1]);
        app->scanlines = (uint8_t)v[2];
        app->title_style = (uint8_t)v[3];
    }
    if (got >= 7 && v[4] < 2 && v[5] < 2 && v[6] >= WINDOW_MIN &&
        v[6] <= WINDOW_MAX) {
        app->curve = (uint8_t)v[4];
        app->border = (uint8_t)v[5];
        app->window = (uint8_t)v[6];
    }
    if (got >= 8 && v[7] < MU_SPEEDS) {
        app->speed = (uint8_t)v[7];
    }
    for (i = 0; got >= OPT_LEAD && i < DIFF_COUNT; ++i) {
        app->best[i] = (uint16_t)((v[OPT_BEST + 2 * i] & 0xFFu) |
                                  (v[OPT_BEST + 1 + 2 * i] & 0xFFu) << 8);
    }
#ifdef MIS_ORDERS
    app->lead = got > OPT_LEAD && v[OPT_LEAD] == 1;
#endif
#ifndef GW_C64
    if (got > OPT_VOLUME && v[OPT_VOLUME] <= VOLUME_MAX) {
        app->volume = (uint8_t)v[OPT_VOLUME];
    }
#endif
}

static void save(HubApp *app)
{
    if (app->training) {
        return;
    }
    if (savefile_write(app->save_path, &app->c)) {
        summarize(app, &app->c);
    } else {
        say(app, "SAVE FAILED!");
    }
}

/* Let days go by, and say who is on their feet again. */
static void wait_days(HubApp *app, uint8_t days)
{
    Campaign *c = &app->c;
    uint8_t i;

    /* Before the last night: those with a day to go are who comes back. */
    while (--days) {
        hub_next_day(c);
    }
    for (i = 0; i < campaign_contacts(c); ++i) {
        if (c->contacts[i].away == 1) {
            say(app, "%s IS WELL AGAIN.", c->contacts[i].name);
        }
    }
    hub_next_day(c);
    say(app, "DAY %u. NEW WORK, NEW FACES.", c->day);
    save(app);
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

/* Prep lasts until the player wanders off to their phone. */
static void note_prep(HubApp *app, int screen)
{
    if (screen == SCR_PREP) {
        app->prepping = 1;
    } else if (screen == SCR_PHONE || screen == SCR_FIXER ||
               screen == SCR_TITLE) {
        app->prepping = 0;
    }
}

/* The screens that sit in the frame and are this file's to draw. */
static int framed(int screen)
{
    return screen != SCR_TITLE && screen != SCR_CREATE &&
           screen != SCR_OPTIONS && screen != SCR_MISSION
#ifdef CAM_SCENES
           && screen != SCR_SCENE
#endif
#ifndef MIS_ICONS
           && !training_page(screen)
#endif
           ;
}

static void go(HubApp *app, int screen)
{
    note_prep(app, screen);
    if (screen == SCR_LOADOUT || screen == SCR_PICK) {
        app->deck_from = app->screen;
    }
    app->screen = (uint8_t)screen;
    app->cursor[screen] = 0;
    app->scroll = 0;
    app->confirm = 0;
    app->note[0] = 0;
#ifdef MIS_ICONS
    if (framed(screen)) {                /* on the first tile, not row */
        build(app);
        app->cursor[screen] = (uint8_t)tiles_first(&menu);
    }
#endif
}

/* Return to a screen with its cursor where it was. */
static void back_to(HubApp *app, int screen)
{
    note_prep(app, screen);
    app->screen = (uint8_t)screen;
    app->scroll = 0;
    app->confirm = 0;
}

static void back(HubApp *app)
{
    /* cc65 has no designated initializers, so the C64 needs pairs. */
    static const uint8_t parent[][2] = {
        { SCR_CREATE, SCR_TITLE }, { SCR_OPTIONS, SCR_TITLE },
        { SCR_TRAIN, SCR_TITLE }, { SCR_RIGS, SCR_TRAIN },
        { SCR_PROGS, SCR_TRAIN },
        { SCR_FIXER, SCR_PHONE }, { SCR_BRIEF, SCR_FIXER },
        { SCR_SHOPS, SCR_PHONE }, { SCR_MARKET, SCR_SHOPS },
        { SCR_GARAGE, SCR_SHOPS }, { SCR_PATCH, SCR_SHOPS },
        { SCR_GEAR, SCR_MARKET }, { SCR_ORDNANCE, SCR_MARKET },
        { SCR_SELL, SCR_MARKET }, { SCR_KIT, SCR_MARKET },
        { SCR_REPAIR, SCR_GARAGE }, { SCR_LOADOUT, SCR_PATCH },
        { SCR_RICK, SCR_CREW }, { SCR_CREW, SCR_PHONE },
        { SCR_MERC, SCR_CREW }, { SCR_PICK, SCR_MERC },
#ifdef MIS_ICONS
        { SCR_REPLACE, SCR_MERC },
#endif
        { SCR_DRIVER, SCR_CREW }, { SCR_RUNNER, SCR_CREW },
        { SCR_PREP, SCR_PHONE }, { SCR_INTEL, SCR_PREP },
#ifdef MIS_ICONS
        { SCR_PACK, SCR_PREP },
#else
        { SCR_PACK, SCR_INTEL },
#endif
        { SCR_PAYLOAD, SCR_PREP },
        { SCR_CALLS, SCR_PHONE }, { SCR_WHEELS, SCR_PHONE },
#ifdef CAM_SCENES
        { SCR_REELS, SCR_PHONE },
#endif
        { SCR_MISSION, SCR_MISSION }
    };
    uint8_t i;

    if (app->screen == SCR_PHONE || app->screen == SCR_TITLE) {
        return;              /* leaving is a deliberate row */
    }
    if ((app->screen == SCR_PICK && app->kind == GEAR_DECK) ||
        (app->screen == SCR_LOADOUT && app->deck_from == SCR_RUNNER)) {
        back_to(app, app->deck_from);
        return;
    }
#ifdef MIS_ICONS
    if (app->screen == SCR_GEAR && app->gear_from == SCR_PACK) {
        back_to(app, SCR_PACK);
        return;
    }
#endif
    if (app->prepping && (app->screen == SCR_CREW ||
                          app->screen == SCR_SHOPS)) {
        back_to(app, SCR_PREP);
        return;
    }
    for (i = 0; i < sizeof parent / sizeof parent[0]; ++i) {
        if (parent[i][0] == app->screen) {
            back_to(app, parent[i][1]);
            return;
        }
    }
}

#ifdef CAM_SCENES
/* --- scenes --------------------------------------------------------------- */

/* Play one, if there is one, and then come back to this screen. */
static void play(HubApp *app, uint8_t reel)
{
    if (reel == REEL_NONE) {
        return;
    }
    cut_start(&app->scene, reel, &app->c);
    app->scene_to = app->screen;
    app->screen = SCR_SCENE;
    app->panel = 0;
}

/* After a key or a click: what you chose, and then whether it is over. */
static void after_scene(HubApp *app, uint8_t pick)
{
    Campaign *c = &app->c;
    uint8_t f;

    if (pick) {                      /* kept at once: there is no going back */
        reel_choose(c, app->scene.reel, pick);
        f = (uint8_t)((app->scene.reel - REEL_VEX_TRUTH) /
                      (REEL_ZERA_TRUTH - REEL_VEX_TRUTH));
        if (pick == VOW_LET_GO) {
            say(app, "%s PAYS YOU MORE FROM NOW ON.", hub_fixer_name(f));
        } else if (f == FIXER_ZERA) {
            say(app, "ISAAC'S RIG: +%u MU ON EVERY JOB.", CAM_RIG_MU);
        } else {
            say(app, "%s PAID YOU " YEN "%u.", hub_fixer_name(f),
                f == FIXER_VEX ? CAM_VEX_PAYS : CAM_ZERO_PAYS);
        }
        reel_seen(c, app->scene.reel);
        save(app);
    }
    if (app->scene.done) {
        app->screen = app->scene_to;
        app->deaf = 12;                      /* that press was for the scene */
        if (app->screen != SCR_REELS) {
            reel_seen(c, app->scene.reel);
            save(app);
        }
    }
}
#endif

/* --- training ------------------------------------------------------------- */

/* A deck to train with. Tier 0 is the saved game's, set up as it is there. The
 * first loaner after that has every program on it, and the ones after it keep
 * what you make of them. Either way there is a copy of all of them to try. A
 * pace of DIFF_COUNT is whatever that game is played at. */
static void fit_out(HubApp *app, uint8_t tier, uint8_t sec, uint8_t pace)
{
    Campaign *c = &app->c;
    uint8_t i, own = !tier;

    if (own && savefile_read(app->save_path, c) != CAM_LOAD_OK) {
        tier = 1;
        own = 0;
    }
    if (own) {
        app->own_deck = c->deck.gear;
        for (i = 0; i < BJ_DMN_COUNT; ++i) {     /* what is not there is off */
            c->deck.daemon_slots[i] = c->deck.daemon_slots[i] &&
                (c->deck.roms & (1u << (ROM_GROUND_SLAM + i))) != 0;
        }
    } else if (!app->loaner) {
        campaign_new(c, app->handle, app->skill, app->difficulty,
                     app->new_seed);
        c->deck.autorun_tier = 3;
        memset(c->deck.daemon_slots, 1, sizeof c->deck.daemon_slots);
    }
    if (!own) {
        c->deck.gear = PG_GEAR(GEAR_DECK, tier, app->cond);
    }
    app->loaner = tier;
    c->deck.roms = (uint16_t)((1u << ROM_END) - 2u);
    c->programs = (1u << BJ_ATK_COUNT) - 1u;
    memset(&c->job, 0, sizeof c->job);
    c->job.sec = sec;
    if (pace < DIFF_COUNT) {
        c->difficulty = pace;
    }
}

static void open_training(HubApp *app)
{
    Campaign *c = &app->c;

    if (!app->training) {                /* to suit your own game, if any */
        app->training = 1;
        app->own_deck = app->loaner = 0;
        app->cond = BJ_COND_MINT;
        fit_out(app, 0, 1, DIFF_COUNT);
        c->job.sec = (uint8_t)(2 * c->netrunner.level);
    }
    go(app, SCR_TRAIN);
}

static void start_drill(HubApp *app, uint8_t sysop)
{
    /* A new run each time, not the one the save would give. */
    app->c.seed = (uint16_t)(app->c.seed + app->tick * 2u + 1u);
    mission_ui_drill(&app->mission, &app->c, sysop);
    app->mission.speed = app->speed;
    app->screen = SCR_MISSION;
}

/* Back from a dash or a fight, with word of how it went. */
static void end_drill(HubApp *app)
{
    const MissionUi *u = &app->mission;
    const char *name;

    app->mission.done = 0;
    app->deaf = 40;                      /* still hammering the button */
    app->screen = SCR_TRAIN;
    if (u->pending == DO_COUNT) {
        if (bj_result.completed) {
            say(app, "DASH: %u%% OF THE DATA%s", bj_result.reach,
                bj_result.reach >= 100 ? ". ALL THE WAY!" : ".");
        }
        return;
    }
    name = DUEL_NAME[(u->m.sysop + DS_COUNT - 1u) % DS_COUNT];
    if (u->m.rounds_won >= MIS_ROUNDS) {
        say(app, "YOU BEAT %s, %u-%u.", name, u->m.rounds_won,
            u->m.rounds_lost);
    } else if (u->m.rounds_lost >= MIS_ROUNDS) {
        say(app, "%s BEAT YOU, %u-%u.", name, u->m.rounds_lost,
            u->m.rounds_won);
    }
}

static void start_game(HubApp *app)
{
    app->training = 0;
    campaign_new(&app->c, app->handle, app->skill, app->difficulty,
                 app->new_seed);
    memset(app->cursor, 0, sizeof app->cursor);
    go(app, SCR_PHONE);
    say(app, "WELCOME TO THE DEAD DROP, %s.", app->c.netrunner.handle);
    say(app, TAB("[C] HIRE A CREW. THEN RING A FIXER.",
                 "HIRE A CREW, THEN RING A FIXER."));
    save(app);
#ifdef CAM_SCENES
    play(app, REEL_OPENING);
#endif
}

static void load_game(HubApp *app)
{
    int result = savefile_read(app->save_path, &app->c);

    app->training = 0;
    if (result != CAM_LOAD_OK) {
        app->has_save = 0;
        snprintf(app->note, sizeof app->note, "SAVE IS UNREADABLE");
        return;
    }
    memset(app->cursor, 0, sizeof app->cursor);
    go(app, SCR_PHONE);
    say(app, "WELCOME BACK, %s.", app->c.netrunner.handle);
}

#ifndef GW_C64
void hub_ui_volume(HubApp *app, int step)
{
    int v = app->volume + step;

    if (v >= 0 && v <= VOLUME_MAX) {
        app->volume = (uint8_t)v;
        save_options(app);
    }
}
#endif

/* Left and right change the value on a row; OK steps it forward. */
static int adjust(HubApp *app, int act, int step)
{
    switch (act) {
    case A_TITLE_TRACK:
        app->title_track = (uint8_t)((app->title_track + SID_TRACK_ALL +
                                      step) % SID_TRACK_ALL);
        save_options(app);
        return 1;
#ifndef GW_C64
    case A_VOLUME:
        /* Past the top comes silence, as a mouse can only step it up; but
         * nothing below that, or going quieter would end in a bang. */
        if (step > 0 && app->volume == VOLUME_MAX) {
            app->volume = 0;
            save_options(app);
        } else {
            hub_ui_volume(app, step);
        }
        return 1;
#endif
    case A_SCANLINES:
        app->scanlines = (uint8_t)((app->scanlines + SCAN_COUNT + step) %
                                   SCAN_COUNT);
        save_options(app);
        return 1;
    case A_CURVE:
        app->curve = !app->curve;
        save_options(app);
        return 1;
    case A_BORDER:
        app->border = !app->border;
        save_options(app);
        return 1;
    case A_WINDOW:
        app->window = (uint8_t)(WINDOW_MIN +
            (app->window - WINDOW_MIN + (WINDOW_MAX - WINDOW_MIN + 1) + step) %
            (WINDOW_MAX - WINDOW_MIN + 1));
        save_options(app);
        return 1;
    case A_STYLE:
        app->title_style = (uint8_t)((app->title_style + 1) % TITLE_STYLES);
        save_options(app);
        return 1;
    case A_SKILL:
        app->skill = edges[(edge_index(app->skill) + EDGE_COUNT + step) %
                           EDGE_COUNT].flag;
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
        if (app->screen == SCR_RIGS && app->loaner) {
            fit_out(app, app->loaner, app->c.job.sec, app->c.difficulty);
        }
        return 1;
    case A_LEVEL:
        app->c.job.sec = (uint8_t)((app->c.job.sec + 9 + step) % 10 + 1);
        return 1;
    case A_PACE:
        app->c.difficulty = (uint8_t)((app->c.difficulty + DIFF_COUNT +
                                       step) % DIFF_COUNT);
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
    case A_TRAIN:
        open_training(app);
        break;
    case A_DRILL:
        start_drill(app, r->arg);
        break;
    case A_RIG:
        fit_out(app, r->arg, c->job.sec, c->difficulty);
        break;
    case A_ATTACK:
        c->deck.attack_program = r->arg;
        break;
    case A_AUTORUN:
        c->deck.autorun_tier = r->arg;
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
        wait_days(app, 1);
        break;
    case A_HEAL:
        wait_days(app, c->contacts[next_well(c)].away);
        break;
    case A_TITLE:
        save(app);
        go(app, SCR_TITLE);
        break;
    case A_FIXER:
        app->fixer = r->arg;
        go(app, SCR_FIXER);
#ifdef CAM_SCENES
        play(app, reel_on_call(c, app->fixer));
        break;
    case A_REEL:
        play(app, r->arg);
#endif
        break;
    case A_OFFER:
        if (row_offer(c, r->arg, &app->offer)) {
            go(app, SCR_BRIEF);
            app->cursor[SCR_BRIEF] = 255;         /* settle on an action */
            build(app);
            /* The first of the actions: take it, or roll out. */
            while (app->cursor[SCR_BRIEF] > 0 &&
                   PICKS(&menu.row[app->cursor[SCR_BRIEF] - 1])) {
                --app->cursor[SCR_BRIEF];
            }
        }
        break;
    case A_ACCEPT:
        answer(app, hub_accept(c, &app->offer), "JOB TAKEN.");
        if (c->job.active) {
            go(app, SCR_PREP);           /* the backdoor is next */
        }
        break;
    case A_DROP:
        if (app->confirm != A_DROP) {
            app->confirm = A_DROP;
        } else {
            hub_drop_job(c);
            app->confirm = 0;
            say(app, "JOB DROPPED.");
            save(app);
            if (app->screen == SCR_PREP) {
                go(app, SCR_PHONE);
            }
        }
        break;
    case A_PLANT:
    case A_PLANT_AUTO:
        mission_ui_backdoor(&app->mission, c, r->act == A_PLANT_AUTO);
        app->mission.speed = app->speed;
        app->screen = SCR_MISSION;
        app->confirm = 0;
        save(app);                       /* the dice have moved on */
        break;
    case A_ROLL:
#ifdef MIS_ORDERS
        app->mission.lead = app->lead;
#endif
        mission_ui_begin(&app->mission, c);
        app->mission.speed = app->speed;
        app->screen = SCR_MISSION;
        app->confirm = 0;
        save(app);                       /* the dice have moved on */
        break;
    case A_CATEGORY:
        app->kind = r->arg;
#ifdef MIS_ICONS
        app->gear_from = app->screen;
#endif
        go(app, SCR_GEAR);
#ifdef CAM_POCKETS
        if (app->kind == GEAR_POCKET) {      /* no condition to skip over */
            break;
        }
#endif
        app->cursor[SCR_GEAR] = 2;
        break;
    case A_BUY_GEAR:
        answer(app, hub_buy_gear(c, ware_of(app, r)),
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
        if (app->training) {                 /* it shows; no need to say it */
            hub_toggle_daemon(c, r->arg);
            break;
        }
        answer(app, hub_toggle_daemon(c, r->arg), "LOADOUT CHANGED.");
        break;
    case A_RECRUIT:
        answer(app, hub_hire_recruit(c, r->arg), "THEY'RE IN.");
        break;
    case A_DRIVER:
        answer(app, hub_hire_driver(c, r->arg),
               "NEW DRIVER. OLD ONE'S ON YOUR PHONE.");
        break;
    case A_CALL:
        if (hub_call(c, r->arg) == HUB_NO_ROOM) {
#ifdef MIS_ICONS
            say(app, "THE CREW IS FULL. REPLACE SOMEBODY.");
#else
            say(app, "THE CREW IS FULL. LET SOMEONE GO.");
#endif
        } else if (c->contacts[r->arg].away) {
            say(app, "THEY'RE STILL LAID UP.");
        } else {
            say(app, "THEY'RE ON THEIR WAY.");
            save(app);
        }
        break;
    case A_CALL_DRIVER:
        answer(app, hub_call_driver(c, r->arg), "THEY'RE WARMING UP THE VAN.");
        break;
    case A_INSTALL:
        if (hub_install(c, r->arg) == HUB_OK) {
            say(app, "%s INSTALLED.", hub_payload_name(r->arg));
            save(app);
        }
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
#ifdef CAM_POCKETS
        if (app->kind >= GEAR_POCKET) {
            app->pocket = (uint8_t)(app->kind - GEAR_POCKET);
            app->kind = GEAR_POCKET;
        }
#endif
        go(app, SCR_PICK);
        break;
#ifdef CAM_POCKETS
    case A_UNPOCKET:
        if (campaign_unpocket(c, app->seat, app->pocket)) {
            say(app, "IT IS IN YOUR STASH.");
            save(app);
            back(app);
        } else {
            say(app, "MAKE ROOM IN THE STASH FIRST.");
        }
        break;
#endif
    case A_DISMISS:
        if (app->confirm != A_DISMISS) {
            app->confirm = A_DISMISS;
        } else if (campaign_fire(c, app->seat)) {
            say(app, "THEY'RE IN YOUR PHONE.");
            save(app);
            back_to(app, SCR_CREW);
        } else {
            app->confirm = 0;
            say(app, "MAKE ROOM IN THE STASH FIRST.");
        }
        break;
#ifdef MIS_ICONS
    case A_STEP_IN: {
        char out[CAM_NAME_LEN];

        memcpy(out, c->squad[app->seat].name, sizeof out);
        switch (hub_replace(c, app->seat, r->arg)) {
        case HUB_OK:
            say(app, "%s IS IN FOR %s.", c->squad[app->seat].name, out);
            save(app);
            back_to(app, SCR_MERC);          /* here they are */
            break;
        case HUB_LAID_UP:
            say(app, "THEY'RE STILL LAID UP.");
            break;
        case HUB_NO_ROOM:
            say(app, "MAKE ROOM IN THE STASH FIRST.");
            break;
        default:
            break;
        }
        break;
    }
#endif
    case A_EQUIP:
#ifdef CAM_POCKETS
        if (app->kind == GEAR_POCKET) {
            switch (campaign_pocket(c, r->arg, app->seat, app->pocket)) {
            case POCKET_OK:
                say(app, "EQUIPPED.");
                save(app);
                back(app);
                break;
            case POCKET_HEAVY:
                say(app, "TOO HEAVY. LIGHTER ARMOR MAKES ROOM.");
                break;
            case POCKET_TWICE:
                say(app, "THEIR OTHER POCKET DOES THAT.");
                break;
            default:
                break;
            }
            break;
        }
        if (app->kind == GEAR_ARMOR) {
            uint8_t *in = c->squad[app->seat].pocket;
            int had = !!in[0] + !!in[1];

            if (!campaign_equip(c, r->arg, app->seat)) {
                say(app, "MAKE ROOM IN THE STASH FIRST.");
                break;
            }
            say(app, had > !!in[0] + !!in[1]
                ? "ON. TOO HEAVY FOR THE REST: TO THE STASH." : "EQUIPPED.");
            save(app);
            back(app);
            break;
        }
#endif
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

/* --- getting about -------------------------------------------------------- */

/* The squad list, 0-5: the deck, the four mercs and the driver. */
static void open_slot(HubApp *app, int slot)
{
    app->panel = 0;
    if (training_page(app->screen)) {    /* it is what you train with */
        go(app, slot ? SCR_PROGS : SCR_RIGS);
    } else if (slot == 0) {
        go(app, SCR_RUNNER);
    } else if (slot == 5) {
        go(app, SCR_DRIVER);
    } else if (app->c.squad[slot - 1].level) {
        app->seat = (uint8_t)(slot - 1);
        go(app, SCR_MERC);
    } else if (anyone_free(&app->c)) {
        go(app, SCR_CALLS);              /* someone who would come */
    } else {
        go(app, SCR_RICK);               /* someone to meet */
    }
}

static const uint8_t tab_screen[HUD_TABS] = {
    SCR_PREP, SCR_SHOPS, SCR_CREW, SCR_PHONE
};

/* How many tabs are over a screen: training has its own. */
HUB_OWN int tab_count(int screen)
{
    return training_page(screen) ? 3 : HUD_TABS;
}

/* The tab this screen sits under, or -1. */
HUB_OWN int tab_of(int screen)
{
    switch (screen) {
    case SCR_TRAIN:
        return 0;
    case SCR_RIGS:
        return 1;
    case SCR_PROGS:
        return 2;
    case SCR_PREP: case SCR_INTEL: case SCR_PACK: case SCR_PAYLOAD:
        return 0;
    case SCR_SHOPS: case SCR_MARKET: case SCR_GEAR: case SCR_ORDNANCE:
    case SCR_SELL: case SCR_KIT: case SCR_GARAGE: case SCR_REPAIR:
    case SCR_PATCH:
        return 1;
    case SCR_CREW: case SCR_MERC: case SCR_PICK: case SCR_DRIVER:
    case SCR_RUNNER: case SCR_RICK: case SCR_LOADOUT:
#ifdef MIS_ICONS
    case SCR_REPLACE:
#endif
        return 2;
    case SCR_PHONE: case SCR_FIXER: case SCR_BRIEF: case SCR_CALLS:
    case SCR_WHEELS:
#ifdef CAM_SCENES
    case SCR_REELS:
#endif
        return 3;
    default:
        return -1;
    }
}

/* There is no job to show: the phone, and somebody on it who has one. */
static void find_job(HubApp *app)
{
    static const char hint[] = "NO JOB. CALL A FIXER.";
    int f, story, who = -1;

    go(app, SCR_PHONE);
    for (f = 0; f < HUB_FIXERS; ++f) {
        if (fixer_jobs(&app->c, f, &story) && (who < 0 || story)) {
            who = f;
        }
    }
    app->cursor[SCR_PHONE] = (uint8_t)(who < 0 ? 0 : who);
    if (strcmp(app->log[HUB_LOG - 1], hint)) {
        say(app, "%s", hint);
    }
}

static void open_tab(HubApp *app, int tab)
{
    app->panel = 0;
    if (training_page(app->screen)) {
        go(app, SCR_TRAIN + tab);
    } else if (tab_screen[tab] == SCR_PREP && !app->c.job.active) {
        find_job(app);
    } else if (tab_screen[tab] == SCR_PHONE) {
        back_to(app, SCR_PHONE);         /* where you left it */
    } else {
        go(app, tab_screen[tab]);
    }
}

/* Letters on the framed screens. */
static void hotkey(HubApp *app, char ch)
{
    static const char tabs[HUD_TABS + 1] = "jmcp";
    int i;

    if (ch >= 'A' && ch <= 'Z') {
        ch = (char)(ch + 32);
    }
    if (ch >= '0' && ch <= '5') {
        open_slot(app, ch - '0');
        return;
    }
    for (i = 0; i < HUD_TABS && !training_page(app->screen); ++i) {
        if (ch == tabs[i]) {
            open_tab(app, i);
            return;
        }
    }
    if (ch == 'w') {
        hub_ui_key(app, UI_UP, 0);
    } else if (ch == 's') {
        hub_ui_key(app, UI_DOWN, 0);
    } else if (ch == 'a') {
        hub_ui_key(app, UI_LEFT, 0);
    } else if (ch == 'd') {
        hub_ui_key(app, UI_RIGHT, 0);
    } else if (ch == ' ') {
        hub_ui_key(app, UI_OK, 0);
    }
}

/* --- testing shortcuts ---------------------------------------------------- */

/* A name for yourself, on the spot: cred, experience and every fixer's
 * trust, so their stories can be reached. */
static void debug_rep(Campaign *c)
{
    uint8_t i, level;

    c->cred = (uint16_t)(c->cred + 10);
    c->netrunner.xp = (uint16_t)(c->netrunner.xp + 10);
    level = campaign_level_for_xp(c->netrunner.xp);
    if (level > c->netrunner.level) {
        c->netrunner.level = level;
    }
    for (i = 0; i < CAM_BROKERS; ++i) {
        campaign_trust_won(c, i);
    }
}

/* Stands in for the Phase 3 mission: the job succeeds and pays out. */
static void debug_win(HubApp *app)
{
    Campaign *c = &app->c;
    uint32_t pay, share;

    if (!c->job.active) {
        say(app, "[DEBUG] NO JOB TO WIN.");
        return;
    }
    pay = hub_pay(c, c->job.fixer, c->job.sec);
    share = pay - pay * campaign_payroll_pct(c) / 100;
    c->nuyen += share;
    campaign_contract_won(c, c->job.sec);
    say(app, "[DEBUG] JOB WON, " YEN "%lu.", (unsigned long)share);
    if (c->job.story) {
        static Tally prizes;
        uint8_t i = story_index(c->job.story, c->story_part);

        memset(&prizes, 0, sizeof prizes);
        mission_story_prize(c, i, &prizes);
        c->nuyen += STORY_MISSIONS[i].reward + prizes.bonus;
        if (campaign_story_part_won(c, STORY_ARCS[c->job.story - 1].parts)) {
            say(app, "[DEBUG] STORY DONE.");
        }
    } else {
        campaign_trust_won(c, c->job.fixer);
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

    if (app->mission.drill) {
        if (app->mission.done) {
            end_drill(app);
        }
        return;
    }
#ifdef GW_C64                   /* no waiting for the disk in a fight */
    if (app->mission.view == MV_TALLY)
#endif
    {
        uint8_t changed = app->mission.speed != app->speed;

        app->speed = app->mission.speed;     /* they changed the clock */
#ifdef MIS_ORDERS
        if (app->mission.lead != app->lead) {
            app->lead = app->mission.lead;   /* and who runs the crew */
            changed = 1;
        }
#endif
        if (changed) {
            save_options(app);
        }
    }
    if (view_before != MV_TALLY && app->mission.view == MV_TALLY) {
        say(app, t->won ? "JOB DONE." : "THE JOB WENT BAD.");
        if (t->act_done && t->act_done < CAM_ARCS) {
            say(app, "%s'S STORY IS DONE.",
                hub_fixer_name(STORY_ARCS[t->act_done - 1].fixer));
        }
        if (t->act_done == CAM_ARCS) {
            uint16_t *best = &app->best[app->c.difficulty];

            app->mission.best = *best;
            if (!*best || app->c.day <= *best) {
                *best = (uint16_t)(app->c.day - 1);
                save_options(app);
            }
        }
        save(app);
    }
    if (app->mission.done && app->mission.pending == DO_COUNT) {
        app->mission.done = 0;           /* off the deck, not off a job */
        if (app->c.job.intel & INTEL_DONE) {
            say(app, "BACKDOOR: %s", planted(&app->c));
            save(app);
            go(app, app->c.job.data >= BJ_MARKS ? SCR_PAYLOAD : SCR_INTEL);
        } else {
            back_to(app, SCR_PREP);
        }
    } else if (app->mission.done) {
        app->mission.done = 0;
        app->screen = SCR_PHONE;
        app->cursor[SCR_PHONE] = 0;
        app->scroll = 0;
#ifdef CAM_SCENES
        if (t->act_done) {
            play(app, reel_on_arc(&app->c, t->act_done));
        }
#endif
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
    app->scanlines = SCAN_LIGHT;
    app->window = WINDOW_DEF;
    app->speed = 1;
#ifndef GW_C64
    app->volume = VOLUME_DEF;
#endif
    load_options(app);
    if (savefile_read(save_path, &probe) == CAM_LOAD_OK) {
        summarize(app, &probe);
    }
    say(app, "DECK ONLINE.");
}

/* Step to the ready-made handle before or after the one showing. */
static void next_handle(HubApp *app, int by)
{
    static const char *const names[] = {
        "ZERO", "NULLBYTE", "PHANTOM", "VECTOR", "GLITCH", "CIPHER",
        "WRAITH", "SECTOR7"
    };
    int n = (int)(sizeof names / sizeof names[0]);
    int i;

    for (i = 0; i < n && strcmp(names[i], app->handle); ++i) {
    }
    i = i == n ? (by > 0 ? 0 : n - 1) : (i + n + by) % n;
    snprintf(app->handle, sizeof app->handle, "%s", names[i]);
}

void hub_ui_next_window(HubApp *app)
{
    adjust(app, A_WINDOW, 1);
}

uint8_t hub_ui_border(const HubApp *app)
{
    const UiState *ui = &app->mission.sh.ui;

    if (app->screen == SCR_MISSION && ui->alert_ticks &&
        ((ui->alert_ticks / 6) & 1)) {
        return ui->alert_color;
    }
    return C_LBLUE;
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
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        if (key == UI_CHAR && ch == ' ') {
            key = UI_OK;
        }
        after_scene(app, cut_key(&app->scene, key));
        return;
    }
#endif

    if (app->deaf && key == UI_OK) {
        return;
    }
    if (app->panel) {
        if (key <= UI_RIGHT) {
#ifdef MIS_ICONS                             /* a row of them, on top */
            if (key == UI_DOWN) {
                app->panel = 0;
            } else if (key != UI_UP) {
                step = tab_count(app->screen);
                app->panel = (uint8_t)((app->panel - 1 +
                    (key == UI_LEFT ? step - 1 : 1)) % step + 1);
            }
#else
            app->panel = hud_tab_step(app->panel, key);
#endif
            return;
        }
        if (key == UI_OK) {
            open_tab(app, app->panel - 1);
            return;
        }
        if (key == UI_BACK) {
            app->panel = 0;
            return;
        }
    }
    build(app);
    sel = app->cursor[app->screen];
    r = &menu.row[sel];

#ifdef MIS_ICONS
    if (key <= UI_RIGHT && framed(app->screen)) {
        sel = tiles_step(&menu, sel, key);
        app->confirm = 0;
        if (sel < 0) {                       /* off the top: the tabs */
            sel = tab_of(app->screen);
            app->panel = (uint8_t)(1 + (sel < 0 ? HUD_TABS - 1 : sel));
        } else {
            app->cursor[app->screen] = (uint8_t)sel;
        }
        return;
    }
#endif
    switch (key) {
    case UI_UP:
    case UI_DOWN:
        step = key == UI_UP ? menu.n - 1 : 1;
        do {
            sel = (sel + step) % menu.n;
        } while (!PICKS(&menu.row[sel]));
        app->cursor[app->screen] = (uint8_t)sel;
        app->confirm = 0;
        app->note[0] = 0;
        break;
    case UI_LEFT:
    case UI_RIGHT:
        if (app->screen == SCR_CREATE && r->act == A_HANDLE) {
            next_handle(app, key == UI_LEFT ? -1 : 1);
        } else if (!adjust(app, r->act, key == UI_LEFT ? -1 : 1) &&
                   key == UI_RIGHT && framed(app->screen)) {
            app->panel = 1;
            app->confirm = 0;
        }
        break;
    case UI_PREV_TAB:
    case UI_NEXT_TAB:
        if (framed(app->screen)) {
            /* Off every tab, the shoulders start from the phone. */
            int tab = tab_of(app->screen);

            step = tab_count(app->screen);
            tab = tab < 0 ? step - 1 : tab;
            sel = key == UI_PREV_TAB ? step - 1 : 1;
            tab = (tab + sel) % step;
            if (!tab && step == HUD_TABS && !app->c.job.active) {
                tab = (tab + sel) % step;    /* that one is the phone too */
            }
            open_tab(app, tab);
        }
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
            /* 1-4 pick a line outright; W, S and space also work. */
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
        if (framed(app->screen)) {
            hotkey(app, ch);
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
            app->screen == SCR_CREATE || app->screen == SCR_OPTIONS ||
            training_page(app->screen)) {
            break;
        }
        if (key == UI_DEBUG_WIN) {
            debug_win(app);
            back_to(app, SCR_PHONE);
        } else if (key == UI_DEBUG_CASH) {
            app->c.nuyen += 5000;
            say(app, "[DEBUG] +" YEN "5000.");
            save(app);
        } else {
            debug_rep(&app->c);
            say(app, "[DEBUG] LEVEL %u, CRED %u.", app->c.netrunner.level,
                app->c.cred);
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

#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        cut_hover(&app->scene, x, y);
        return;
    }
#endif
#ifdef MIS_ICONS                 /* the card is about what is under it */
    if (framed(app->screen)) {
        build(app);
        i = tiles_hit(&menu, x, y);
        if (i >= 0 && (i != app->cursor[app->screen] || app->panel)) {
            app->cursor[app->screen] = (uint8_t)i;
            app->confirm = 0;
            app->panel = 0;
        }
        return;
    }
#endif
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
    if (app->deaf) {
        --app->deaf;
    }
    if (app->screen == SCR_MISSION) {
        uint8_t before = app->mission.view;

        mission_ui_frame(&app->mission, &app->c, app->pad_held,
                         app->pad_tapped);
        if (app->mission.view != before || app->mission.done ||
            app->mission.speed != app->speed) {
            after_mission(app, before);
        }
    }
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        cut_tick(&app->scene);
    }
#endif
    app->pad_tapped = 0;
}

/* How tall a row is in the frame. The two menus of places have big icons. */
static int row_height(const HubApp *app, int i)
{
    return app->screen == SCR_SHOPS && PICKS(&menu.row[i]) ? 16 : 8;
}

/* The C64 wants its rows on whole cells, so it does without the gap. */
#ifdef GW_C64
#define BAR_GAP 0
#else
#define BAR_GAP 2
#endif

/* Pane-local y of the first row. Home has the bar's picture over it. */
static int list_top(const HubApp *app)
{
    return app->screen == SCR_PHONE ? PANE_LIST_Y + DEADDROP_TALL + BAR_GAP
         : app->screen == SCR_GARAGE ? PANE_LIST_Y + GARAGE_TALL + BAR_GAP
                                     : PANE_LIST_Y;
}

/* Pane-local y under the list: the details sit below it. */
static int list_bottom(void)
{
    return BJ_PANE_H - (menu.lines ? menu.lines * 8 + 3 : 0);
}

static int rows_height(const HubApp *app, int from, int to)
{
    int i, h = 0;

    for (i = from; i <= to; ++i) {
        h += row_height(app, i);
    }
    return h;
}

/* Keep the cursor in view, with any heading above it. */
static void keep_in_view(HubApp *app)
{
    int sel = app->cursor[app->screen];
    int room = list_bottom() - list_top(app);

#ifdef MIS_ICONS                             /* tiles_lay() has seen to it */
    if (framed(app->screen)) {
        return;
    }
#endif
    if (!framed(app->screen)) {
        if (menu.n <= LIST_ROWS) {
            app->scroll = 0;
        } else if (sel < app->scroll) {
            app->scroll = (uint8_t)sel;
        } else if (sel >= app->scroll + LIST_ROWS) {
            app->scroll = (uint8_t)(sel - LIST_ROWS + 1);
        }
        return;
    }
    if (rows_height(app, 0, menu.n - 1) <= room) {
        app->scroll = 0;
        return;
    }
    if (sel < app->scroll) {
        app->scroll = (uint8_t)sel;
    }
    while (app->scroll < sel && rows_height(app, app->scroll, sel) > room) {
        ++app->scroll;
    }
    while (app->scroll && !PICKS(&menu.row[app->scroll - 1]) &&
           rows_height(app, app->scroll - 1, sel) <= room) {
        --app->scroll;
    }
}

/* The row at a point, or -1. */
static int row_at(const HubApp *app, int x, int y)
{
    int i, top, px = x - PANE_X, py = y - PANE_Y;

#ifdef MIS_ICONS
    if (framed(app->screen)) {
        return tiles_hit(&menu, x, y);
    }
#endif
    if (!framed(app->screen)) {
        i = y / 8 - LIST_ROW + app->scroll;
        return x >= 0 && x < SCREEN_W && y >= LIST_ROW * 8 &&
               y < (LIST_ROW + LIST_ROWS) * 8 && i < menu.n ? i : -1;
    }
    if (px < 0 || px >= BJ_PANE_W) {
        return -1;
    }
    for (i = app->scroll, top = list_top(app); i < menu.n; ++i) {
        int h = row_height(app, i);

        if (top + h > list_bottom()) {
            break;
        }
        if (py >= top && py < top + h) {
            return i;
        }
        top += h;
    }
    return -1;
}

void hub_ui_click(HubApp *app, int x, int y)
{
    int i;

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
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        after_scene(app, cut_click(&app->scene, x, y));
        return;
    }
#endif
    app->panel = 0;
#ifdef MIS_ICONS
    if (framed(app->screen)) {
        if (tiles_slot_hit(x, y) >= 0) {
            open_slot(app, tiles_slot_hit(x, y));
            return;
        }
        if (tiles_tab_hit(app->screen, x, y) >= 0) {
            open_tab(app, tiles_tab_hit(app->screen, x, y));
            return;
        }
        build(app);
        i = tiles_more_hit(&menu, x, y);
        if (i >= 0) {                        /* bring more of them in */
            app->cursor[app->screen] = (uint8_t)i;
            app->confirm = 0;
            return;
        }
    }
#else
    if (framed(app->screen)) {
        if (hud_rail_hit(x, y) >= 0) {
            open_slot(app, hud_rail_hit(x, y));
            return;
        }
        if (hud_tab_hit(x, y) >= 0) {
            open_tab(app, hud_tab_hit(x, y));
            return;
        }
    }
#endif
    build(app);
    keep_in_view(app);
    i = row_at(app, x, y);
    if (i < 0 || !PICKS(&menu.row[i])) {
        return;
    }
    if (app->cursor[app->screen] != i) {
        app->confirm = 0;
        app->cursor[app->screen] = (uint8_t)i;
    }
    hub_ui_key(app, UI_OK, 0);
}

uint8_t hub_ui_clipped(HubApp *app)
{
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        return 0;
    }
#endif
    build(app);
#ifdef MIS_ICONS                             /* found out by drawing it */
    if (framed(app->screen)) {
        return tiles_draw(app, &menu, app->cursor[app->screen]);
    }
#endif
    return menu.clipped;
}

#ifdef MIS_ICONS
int hub_ui_stars(HubApp *app)
{
    char why[INFO_COLS + 1];
    int i, n = 0;

    build(app);
    for (i = 0; i < menu.n; ++i) {
        n += menu.row[i].act != A_CATEGORY &&
             fits_job(&app->c, &menu.row[i], why, sizeof why);
    }
    return n;
}
#endif

uint8_t hub_ui_mixed(HubApp *app)
{
    int i;

#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        return 0;
    }
#endif
    build(app);
#ifdef MIS_ICONS
    if (framed(app->screen)) {
        return tiles_muddled(&menu);
    }
#endif
    for (i = 1; i < menu.n; ++i) {
        if (menu.row[i].act == A_TEXT && menu.row[i - 1].act != A_TEXT) {
            return 1;
        }
    }
    return 0;
}

uint8_t hub_ui_all_visible(HubApp *app)
{
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        return 1;
    }
#endif
    build(app);
#ifdef MIS_ICONS
    if (framed(app->screen)) {
        return !tiles_hidden(&menu);
    }
#endif
    return !framed(app->screen) ||
           rows_height(app, 0, menu.n - 1) <= list_bottom() - list_top(app);
}

const char *hub_ui_selected(HubApp *app)
{
    if (app->screen == SCR_MISSION) {
        return mission_ui_selected(&app->mission, &app->c);
    }
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        const char *pick = REELS[app->scene.reel].pick[app->scene.at];

        return app->scene.asking ? pick : "";
    }
#endif
    build(app);
    return menu.row[app->cursor[app->screen]].text;
}

/* --- drawing -------------------------------------------------------------- */

static int gear_icon(int kind)
{
#ifdef CAM_POCKETS
    if (kind >= GEAR_POCKET) {
        return IC_CRATE;
    }
#endif
    return kind == GEAR_WEAPON ? IC_GUN
         : kind == GEAR_ARMOR ? IC_ARMOR : IC_DECK;
}

static int place_icon(int screen)
{
    switch (screen) {
    case SCR_FIXER:
    case SCR_BRIEF:
    case SCR_PREP:     return IC_JOBS;
    case SCR_INTEL:    return IC_DISH;
    case SCR_PACK:
    case SCR_KIT:      return IC_KIT;
    case SCR_DRIVER:
    case SCR_WHEELS:   return IC_VAN;
    case SCR_PHONE:    return IC_DISH;
    case SCR_CALLS:    return IC_CREW;
    case SCR_SHOPS:    return IC_SHOP;
    case SCR_PAYLOAD:  return IC_CHIP;
    case SCR_MARKET:
    case SCR_GEAR:     return IC_SHOP;
    case SCR_ORDNANCE: return IC_BOMB;
    case SCR_SELL:     return IC_CASH;
    case SCR_GARAGE:   return IC_WRENCH;
    case SCR_REPAIR:   return IC_KIT;
    case SCR_PATCH:    return IC_CHIP;
    case SCR_LOADOUT:  return IC_DECK;
    case SCR_RICK:     return IC_GLASS;
    case SCR_CREW:
    case SCR_MERC:
    case SCR_PICK:     return IC_CREW;
    case SCR_RUNNER:   return IC_DECK;
#ifdef MIS_ICONS
    case SCR_REPLACE:  return IC_LOOP;
#endif
#ifdef CAM_SCENES
    case SCR_REELS:    return IC_PLAY;
#endif
    default:           return IC_CONSOLE;
    }
}

HUB_OWN int row_icon(const HubApp *app, const Row *r)
{
    static const uint8_t item[ITEM_COUNT] = {
        IC_KIT, IC_BOLT, IC_BOMB, IC_CHIP, IC_WRENCH, IC_DISH, IC_WRENCH,
        IC_BOLT, IC_BOLT, IC_BOMB, IC_KIT, IC_ARMOR
    };
    static const uint8_t mod[4] = { IC_DISH, IC_CHIP, IC_ARMOR, IC_BOT };
    static const uint8_t rival[DS_COUNT] = {
        IC_ARMOR, IC_BOLT, IC_BOT, IC_JOBS, IC_SKULL
    };
    static const uint8_t shot[BJ_ATK_COUNT] = { IC_BOLT, IC_AIM, IC_CLOUD };
    const Campaign *c = &app->c;

    switch (r->act) {
    case A_GO:        return place_icon(r->arg);
    case A_BACK:      return IC_BACK;
    case A_SLEEP:
    case A_HEAL:      return IC_CLOCK;
    case A_TITLE:     return IC_DISK;
    case A_FIXER:     return r->color == C_YELLOW ? IC_STAR
                           : r->color == C_MGREY ? IC_CROSS : IC_JOBS;
    case A_OFFER:     return r->arg == HUB_OFFERS ? IC_STAR : IC_JOBS;
    case A_ACCEPT:    return IC_CHECK;
    case A_PLANT:
    case A_PLANT_AUTO: return IC_CHIP;
    case A_DROP:
    case A_DISMISS:   return IC_CROSS;
    case A_ROLL:
    case A_CHASSIS:
    case A_CALL_DRIVER:
    case A_DRIVER:    return IC_VAN;
    case A_TRAIT:
        return (1u << r->arg) & DRV_FLAWS ? IC_CROSS : IC_STAR;
    case A_CALL:      return IC_CREW;
    case A_INSTALL:   return IC_CHIP;
    case A_CATEGORY:
    case A_SWAP:      return gear_icon(r->arg);
    case A_BUY_GEAR:  return gear_icon(app->kind);
    case A_CONDITION: return IC_WRENCH;
    case A_BUY_ITEM:  return item[r->arg];
    case A_SELL:
    case A_EQUIP:     return gear_icon(PG_GEAR_KIND(c->stash[r->arg]));
    case A_REPAIR:    return gear_icon(PG_GEAR_KIND(gear_at(c, r->arg)));
    case A_MOD:       return mod[r->arg];
    case A_SOFTWARE:
        return strstr(HUB_STOCK[r->arg].name, ".SID") ? IC_NOTE
             : HUB_STOCK[r->arg].kind == SOFT_PROGRAM ? IC_BOLT : IC_CHIP;
    case A_DAEMON:    return IC_CHIP;
    case A_DRILL:     return r->arg ? rival[r->arg - 1] : IC_CONSOLE;
    case A_LEVEL:     return IC_LOCK;
    case A_PACE:      return IC_SKULL;
    case A_ATTACK:    return shot[r->arg];
    case A_AUTORUN:   return r->arg ? IC_PLAY : IC_RUNNER;
    case A_PROGRAM:   return IC_BOLT;
    case A_TRACK:     return IC_NOTE;
#ifdef CAM_SCENES
    case A_REEL:      return IC_PLAY;
#endif
    case A_RECRUIT:
    case A_MERC:      return IC_RUNNER;
    default:          return IC_DECK;
    }
}

static void line(int row, const char *s, int fg, int bg)
{
    char buf[COLS + 1];

    snprintf(buf, sizeof buf, "%-40.40s", s);
    gfx_cells(0, row, buf, fg, bg);
}

/* A line of reading matter, on its blue panel, w wide. Warnings are tags: red
 * and orange letters would not stand out there. */
static void draw_read(int x, int y, int w, const char *s, int color)
{
    gfx_rect(x, y, w, 8, C_BLUE);
    if (color == C_LRED || color == C_ORANGE) {
        while (*s == ' ') {              /* beside a face */
            ++s;
            x += 8;
        }
        gfx_rect(x, y, (int)strlen(s) * 8, 8,
                 color == C_LRED ? C_RED : C_ORANGE);
        color = C_WHITE;
    } else if (color == C_MGREY || color == C_LBLUE) {
        color = C_LGREY;
    }
    gfx_text(x, y, s, color);
}

/* Before there is a game: Options and making the netrunner. */
static void draw_plain(HubApp *app, int sel)
{
    int i, shown = menu.n - app->scroll;

    line(0, "GHOSTWIRE//64", C_WHITE, C_BLUE);
    line(1, "", C_BLACK, C_LBLUE);
    gfx_cells((COLS - (int)strlen(menu.title)) / 2, 1, menu.title, C_BLACK,
              C_LBLUE);
    for (i = 0; i < LIST_ROWS && i < shown; ++i) {
        const Row *r = &menu.row[app->scroll + i];
        char buf[COLS + 1];

        snprintf(buf, sizeof buf, " %.39s", r->text);
        if (app->scroll + i == sel) {
            line(LIST_ROW + i, buf, C_BLACK,
                 r->color == C_MGREY ? C_LGREY : C_LBLUE);
        } else if (r->act == A_TEXT) {
            draw_read(0, (LIST_ROW + i) * 8, SCREEN_W, buf, r->color);
        } else {
            gfx_cells(0, LIST_ROW + i, buf, r->color, C_BLACK);
        }
    }

    if (app->screen == SCR_CREATE) {     /* the face the handle gets */
        portrait_draw(SCREEN_W - PORTRAIT_BOX(1) - 7, 97, app->handle,
                      FACE_RUNNER, 1, C_LBLUE, 0);
    }
    for (i = 0; i < menu.lines; ++i) {
        char buf[COLS + 1];

        snprintf(buf, sizeof buf, " %.39s", menu.info[i]);
        draw_read(0, (INFO_ROW + i) * 8, SCREEN_W, buf, menu.info_color[i]);
    }

    line(22, app->screen == SCR_CREATE ? "UP/DOWN  ENTER  ESC BACK"
                                       : "UP/DOWN  ENTER PICK  ESC BACK",
         C_WHITE, C_BLUE);
    gfx_cells(0, 23, app->log[HUB_LOG - 2], C_LBLUE, C_BLACK);
    gfx_cells(0, 24, app->log[HUB_LOG - 1], C_LGREEN, C_BLACK);
}

#ifndef MIS_ICONS                            /* hub_tiles.c has it instead */
/* Everything around the pane. */
static void draw_frame(const HubApp *app)
{
    static const char *const key[HUD_TABS] = { "[J]", "[M]", "[C]", "[P]" };
    static const char *const label[HUD_TABS] = {
        "JOB", "SHOP", "CREW", "PHONE"
    };
    const Campaign *c = &app->c;
    int screen = app->screen;
    int marked = HUD_NO_SLOT, tab = tab_of(screen);
    uint8_t hp[CAM_SQUAD_MAX], sum[4];
    char buf[COLS + 1];
    int i;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        hp[i] = c->squad[i].level ? c->squad[i].hp : 0;
    }
    if (screen == SCR_LOADOUT || screen == SCR_RUNNER ||
        (screen == SCR_PICK && app->kind == GEAR_DECK)) {
        marked = 0;
    } else if (screen == SCR_MERC || screen == SCR_PICK) {
        marked = app->seat + 1;
    }
    /* Each part again only when what it shows has changed. */
    gfx_mix(c, sizeof *c);
    gfx_take(sum);
    gfx_mix(sum, sizeof sum);
    if (gfx_panel(PN_TOP)) {
        snprintf(buf, sizeof buf, "D%u", c->day);
        hud_top(c, buf, "DEAD DROP");
    }
    gfx_mix(sum, sizeof sum);
    gfx_mix(&marked, sizeof marked);
    gfx_mix(&tab, sizeof tab);
    gfx_mix(&app->panel, sizeof app->panel);
    if (gfx_panel(PN_RAIL)) {
        hud_borders(C_LBLUE);
        hud_rail(c, hp, marked);
        hud_tabs(key, label, tab, app->panel);
    }
    gfx_mix(sum, sizeof sum);
    gfx_mix(&app->debug, sizeof app->debug);
    gfx_mix(app->log, sizeof app->log);
    if (!gfx_panel(PN_BOTTOM)) {
        return;
    }
    /* Grey, to stand apart from the panel over it. */
    gfx_rect(0, HUD_STATUS_Y, SCREEN_W, 8, C_DGREY);
    if (app->debug) {
        gfx_text(0, HUD_STATUS_Y, "DEBUG: F5 WIN  F6 CASH  F7 REP",
                 C_YELLOW);
    } else {
        snprintf(buf, sizeof buf, "STASH %d/%d", stash_count(c),
                 CAM_STASH_MAX);
        gfx_text(0, HUD_STATUS_Y, buf, C_WHITE);
        snprintf(buf, sizeof buf, "EMP:%u", c->items[ITEM_EMP]);
        gfx_text(112, HUD_STATUS_Y, buf, C_LGREEN);
        snprintf(buf, sizeof buf, "FRAG:%u", c->items[ITEM_FRAG]);
        gfx_text(168, HUD_STATUS_Y, buf, C_LGREEN);
        snprintf(buf, sizeof buf, "KIT:%u", c->items[ITEM_REPAIR_KIT]);
        gfx_text(248, HUD_STATUS_Y, buf, C_LGREEN);
    }
    for (i = 0; i < HUD_LOG_LINES; ++i) {
        gfx_text(0, HUD_LOG_Y + i * 8, app->log[i],
                 i == HUD_LOG_LINES - 1 ? C_LGREEN : C_LBLUE);
    }
}

/* Whoever the page, or the row under the cursor, is about. */
static void draw_face(const HubApp *app, const Row *r)
{
    const Campaign *c = &app->c;
    char name[CAM_NAME_LEN];
    int kind = FACE_MERC, scale = 1, frame = C_LBLUE, level = 0;
    int y = PANE_Y + PANE_LIST_Y;
    Recruit recruit;
    Driver driver;

    if (app->screen == SCR_FIXER) {      /* on the left, the terms beside it */
        if (!app->scroll) {
            snprintf(name, sizeof name, "%s", fixer_face[app->fixer]);
            portrait_draw(PANE_X, y, name, FACE_FIXER, 1, C_LBLUE, 0);
        }
        return;
    }
    name[0] = 0;
    switch (app->screen) {
    case SCR_MERC:
        snprintf(name, sizeof name, "%s", c->squad[app->seat].name);
        level = c->squad[app->seat].level;
        frame = c->squad[app->seat].hp ? C_LBLUE : C_RED;
        scale = 2;
        break;
    case SCR_DRIVER:
        snprintf(name, sizeof name, "%s", c->driver.name);
        kind = FACE_DRIVER;
        scale = 2;
        break;
    case SCR_RUNNER:
        snprintf(name, sizeof name, "%s", c->netrunner.handle);
        kind = FACE_RUNNER;
        scale = 2;
        break;
    case SCR_RICK:
    case SCR_CALLS:
    case SCR_WHEELS:
    case SCR_CREW:
        if (r->act == A_RECRUIT) {
            hub_recruit(c, r->arg, &recruit);
            snprintf(name, sizeof name, "%s", recruit.name);
            level = recruit.level;
        } else if (r->act == A_DRIVER) {
            hub_driver(c, r->arg, &driver);
            snprintf(name, sizeof name, "%s", driver.name);
            kind = FACE_DRIVER;
        } else if (r->act == A_CALL) {
            snprintf(name, sizeof name, "%s", c->contacts[r->arg].name);
            level = c->contacts[r->arg].level;
        } else if (r->act == A_CALL_DRIVER) {
            snprintf(name, sizeof name, "%s", c->drivers[r->arg].name);
            kind = FACE_DRIVER;
        } else if (r->act == A_MERC) {
            snprintf(name, sizeof name, "%s", c->squad[r->arg].name);
            level = c->squad[r->arg].level;
            frame = c->squad[r->arg].hp ? C_LBLUE : C_RED;
        } else if (r->act == A_GO && r->arg == SCR_DRIVER) {
            snprintf(name, sizeof name, "%s", c->driver.name);
            kind = FACE_DRIVER;
        } else if (r->act == A_GO && r->arg == SCR_RUNNER) {
            snprintf(name, sizeof name, "%s", c->netrunner.handle);
            kind = FACE_RUNNER;
        }
        break;
    default:
        break;
    }
    if (!name[0]) {
        return;
    }
    if (app->screen == SCR_CREW) {       /* its top is all list */
        y = PANE_Y + BJ_PANE_H - PORTRAIT_BOX(scale);
    } else if (app->scroll) {
        return;
    }
    portrait_draw(PANE_X + BJ_PANE_W - PORTRAIT_BOX(scale), y, name, kind,
                  scale, frame, campaign_cyber(c, name, (uint8_t)level));
}

static void draw_pane_list(const HubApp *app, int sel)
{
    int i, y = list_top(app);

    gfx_rect(PANE_X, PANE_Y, BJ_PANE_W, 8, C_BLUE);
    hud_icon(PANE_X + 1, PANE_Y, place_icon(app->screen), 1, C_YELLOW);
    gfx_text(PANE_X + 16, PANE_Y, menu.title, C_YELLOW);

    for (i = app->scroll; i < menu.n; ++i) {
        const Row *r = &menu.row[i];
        int h = row_height(app, i), color = r->color;
        int on = i == sel && !app->panel;

        if (y + h > list_bottom()) {
            break;
        }
        if (on) {
            gfx_rect(PANE_X, PANE_Y + y, BJ_PANE_W, h,
                     color == C_MGREY ? C_LGREY : C_LBLUE);
            color = C_BLACK;
        }
        if (r->act == A_TEXT) {
            draw_read(PANE_X, PANE_Y + y, BJ_PANE_W, r->text, color);
        } else if (r->act == A_HEAD) {
            gfx_text(PANE_X, PANE_Y + y, r->text, color);
        } else if (h == 16) {
            hud_icon(PANE_X + 2, PANE_Y + y, row_icon(app, r), 2,
                     on ? C_BLACK : C_CYAN);
            gfx_text(PANE_X + 24, PANE_Y + y + 4, r->text, color);
        } else {
            hud_icon(PANE_X + 1, PANE_Y + y, row_icon(app, r), 1, color);
            gfx_text(PANE_X + 16, PANE_Y + y, r->text, color);
        }
        y += h;
    }

    if (menu.lines) {
        int top = BJ_PANE_H - menu.lines * 8;

        gfx_rect(PANE_X, PANE_Y + top - 2, BJ_PANE_W, 1, C_LBLUE);
        for (i = 0; i < menu.lines; ++i) {
            draw_read(PANE_X, PANE_Y + top + i * 8, BJ_PANE_W, menu.info[i],
                      menu.info_color[i]);
        }
    }
    draw_face(app, &menu.row[sel]);      /* last, over the rule */
}

/* Your wheels, or the ones or the mod under the cursor, to see it on. */
static void draw_garage(const HubApp *app, int fresh)
{
    const Row *r = &menu.row[app->cursor[SCR_GARAGE]];
    const Vehicle *v = &app->c.vehicle;

    garage_draw(PANE_X, PANE_Y + PANE_LIST_Y,
                (uint8_t)(v->chassis + (r->act == A_CHASSIS)),
                (uint8_t)(r->act == A_MOD ? v->mods | 1 << r->arg : v->mods),
                app->tick, fresh);
}
#endif

void hub_ui_draw(HubApp *app)
{
    int sel, fresh;

    if (app->screen == SCR_MISSION) {
        mission_ui_draw(&app->mission, &app->c);
        return;
    }
#ifdef CAM_SCENES
    if (app->screen == SCR_SCENE) {
        gfx_layout(LY_NONE);
        cut_draw(&app->scene, app->tick);
        return;
    }
#endif
    gfx_layout(app->screen == SCR_TITLE ? LY_TITLE
               : framed(app->screen) ? LY_FRAME : LY_PLAIN);
    /* All that a menu can show, which is everything but the clock. */
    gfx_mix(app, offsetof(HubApp, tick));
    gfx_mix(app->log, sizeof app->log);
    gfx_mix(&app->has_save, sizeof app->has_save);
    gfx_mix(&app->debug, sizeof app->debug);
    if (app->screen == SCR_TITLE) {
        fresh = gfx_panel(PN_SCREEN);
        if (fresh) {
            build(app);
        }
        title_draw(app, app->cursor[SCR_TITLE], fresh);
        return;
    }
#ifdef MIS_ICONS                             /* each part sees to itself */
    fresh = gfx_panel(framed(app->screen) ? PN_ROWS : PN_SCREEN);
#else
    fresh = gfx_panel(framed(app->screen) ? PN_PANE : PN_SCREEN);
#endif
    if (fresh) {
        build(app);
        sel = app->cursor[app->screen];
        keep_in_view(app);
        if (!framed(app->screen)) {
            draw_plain(app, sel);
            return;
        }
#ifdef MIS_ICONS
        tiles_draw(app, &menu, sel);
    }
#ifdef GW_C64
    if (framed(app->screen)) {
        tiles_tick(app);
    }
#endif
#else
        draw_frame(app);
        gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
        draw_pane_list(app, sel);
    }
    if (app->screen == SCR_PHONE) {
        gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
        deaddrop_draw(PANE_X, PANE_Y + PANE_LIST_Y, app->tick);
    }
    if (app->screen == SCR_GARAGE) {
        gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
        draw_garage(app, fresh);
    }
    gfx_noclip();
#endif
}
