/* Overlay 1: the Dead Drop and its shops, and settling up after a job. The
 * words follow the PC shell's screens. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell64.h"
#include "procgen.h"

#define PANE     26              /* columns left of the squad rail          */
#define ROWS_MAX 28
#define LIST_TOP 3
#define LIST_H   16              /* rows 3 to 18                            */

enum Screen {
    SCR_HUB = 0, SCR_BOARD, SCR_BRIEF,
    SCR_MARKET, SCR_GEAR, SCR_ORDNANCE, SCR_SELL, SCR_GARAGE, SCR_REPAIR,
    SCR_PATCH, SCR_LOADOUT, SCR_RICK, SCR_CREW, SCR_MERC, SCR_PICK,
    SCR_COUNT
};

enum Act {
    A_TEXT = 0, A_BACK, A_GO, A_SLEEP, A_TITLE, A_OFFER, A_ACCEPT, A_DROP,
    A_ROLL, A_CATEGORY, A_CONDITION, A_BUY_GEAR, A_BUY_ITEM, A_SELL, A_MOD,
    A_CHASSIS, A_REPAIR, A_SOFTWARE, A_DAEMON, A_PROGRAM, A_TRACK, A_RECRUIT,
    A_DRIVER, A_MERC, A_DECK, A_SWAP, A_DISMISS, A_EQUIP
};

typedef struct {
    uint8_t act;
    uint8_t arg;
    uint8_t color;
    char label[PANE + 1];
} Row;

/* All of this stays put while the job is on, being BSS. */
static Row rows[ROWS_MAX];
static uint8_t n_rows;
static const char *title;
static char info_text[2][40];
static uint8_t info_color[2], n_info;
static uint8_t screen, confirm, kind, cond, seat, top;
static uint8_t cursor[SCR_COUNT];
static Offer offer, scratch;
static MissionDef def;
static Tally tally;
static char text[200];

static const char *const cond_name[3] = { "MINT", "WORN", "JUNK" };
static const char *const corp_name[CORP_COUNT] = {
    "KUROGANE", "AETHER-SYNTH", "VANGUARD", "OMNI-BANK"
};
static const char *const short_corp[CORP_COUNT] = {
    "KUROGANE", "AETHER", "VANGUARD", "OMNIBANK"
};
static const char *const broker_name[CAM_FIXERS] = {
    "VEX", "ZERA", "ZERO", "STORY"
};
static const char *const district_name[CORP_COUNT] = {
    "THE RUST SPRAWL", "NEON BAZAAR", "SILICON FOUNDRY", "THE SPIRE"
};
static const char *const objective_name[OBJ_COUNT] = {
    "DATA SIPHON", "SERVER SABOTAGE", "ASSET HEIST", "VIP EXTRACT"
};
static const char *const wheel_name[WHEEL_COUNT] = {
    "FLAKY ROOKIE", "CLOSE_SPOT", "DRIVE_CASUAL", "NO_ENTANGLEMENTS"
};
static const char *const wheel_what[WHEEL_COUNT] = {
    "35% CHANCE OF TROUBLE ON A JOB",
    "+2 SCOUT ROLL, +4 MU REMOTE RAM",
    "+1 SCOUT ROLL, -25% TRACE",
    "BLOCKS ONE NATURAL 1, -15% TRACE"
};
static const char *const daemon_name[BJ_DMN_COUNT] = {
    "GROUND_SLAM", "CLOCK_SLIP", "PHASE_DASH"
};
static const char *const program_name[BJ_ATK_COUNT] = {
    "PULSE_SHOT", "PIERCE_BEAM", "ARC_WAVE"
};
static const char *const track_name[SID_TRACK_ALL] = {
    "NEON_DRIFT.SID", "BLACK_ICE.SID", "ZERO_COOL.SID", "GHOST_DUB.SID",
    "SFX ONLY", "COBALT_WALK.SID"
};
static const char *const mod_what[4] = {
    "+2 SCOUT ROLL", "+6 MU REMOTE RAM, -10% TRACE",
    "-25% TRACE, +1 SCOUT ROLL", "RECOVERS HALF A LOST VAULT"
};
static const uint8_t mods[4] = {
    VAN_SIGINT_DISH, VAN_TRUNK_MAINFRAME, VAN_FARADAY_HULL, VAN_LOOT_MULE
};
static const char *const item_what[ITEM_COUNT] = {
    "UP ONE CONDITION (GARAGE)", "12 EMP, STUNS MACHINES",
    "10 AREA, STRIPS 2 ARMOR", "+10 MU IN THE MIDDLE OF A JOB",
    "BREAKS AIR-GAPPED SUBNETS", "HOLDS TURRETS AND BOTS",
    "-2 ARMOR ON MACHINES"
};

/* --- words --------------------------------------------------------------- */

static void add(uint8_t act, uint8_t arg, uint8_t color, const char *fmt, ...)
{
    va_list ap;
    Row *r;

    if (n_rows >= ROWS_MAX) {
        return;
    }
    r = &rows[n_rows++];
    r->act = act;
    r->arg = arg;
    r->color = color;
    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[PANE] = 0;
    strcpy(r->label, line);
}

#define BLANK()  add(A_TEXT, 0, BLACK, "")
#define BACK()   add(A_BACK, 0, LBLUE, "< BACK")

static void info(uint8_t color, const char *fmt, ...)
{
    va_list ap;

    if (n_info >= 2) {
        return;
    }
    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[39] = 0;
    strcpy(info_text[n_info], line);
    info_color[n_info++] = color;
}

/* A paragraph, broken at spaces into rows of the pane. */
static void paragraph(uint8_t color, const char *s)
{
    uint8_t len, end;

    while (*s) {
        len = (uint8_t)strlen(s);
        end = len;
        if (len > PANE) {
            for (end = PANE; end && s[end] != ' '; --end) {
            }
            if (!end) {
                end = PANE;
            }
        }
        add(A_TEXT, 0, color, "%.*s", end, s);
        for (s += end; *s == ' '; ++s) {
        }
    }
}

/* --- small facts --------------------------------------------------------- */

static uint8_t afford(uint32_t price)
{
    return camp.nuyen >= price ? WHITE : MGREY;
}

static uint8_t cond_color(uint8_t gear)
{
    return PG_GEAR_COND(gear) == BJ_COND_MINT ? LGREEN
         : PG_GEAR_COND(gear) == BJ_COND_WORN ? YELLOW : LRED;
}

static uint8_t crew_count(void)
{
    uint8_t i, n = 0;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        n += camp.squad[i].level != 0;
    }
    return n;
}

static uint8_t board_offer(uint8_t slot, Offer *o)
{
    return slot == HUB_OFFERS ? hub_story_offer(&camp, o)
                              : hub_offer(&camp, slot, o);
}

static uint8_t same_job(const Offer *o)
{
    return camp.job.active && camp.job.story == o->story &&
           camp.job.seed == o->seed && camp.job.sec == o->sec &&
           camp.job.fixer == o->fixer;
}

static void money_info(const Offer *o)
{
    uint32_t pay = hub_pay(&camp, o->sec);
    uint8_t fixer = hub_fixer_cut(o->fixer);
    uint8_t crew = campaign_payroll_pct(&camp);

    info(YELLOW, "PAY $%lu  KEEP $%lu", pay,
         pay - pay * fixer / 100 - pay * crew / 100);
    info(MGREY, "FIXER %u%%  CREW %u%%", fixer, crew);
}

/* --- the screens --------------------------------------------------------- */

static void build_hub(void)
{
    title = "THE DEAD DROP";
    add(A_TEXT, 0, CYAN, "%s  L%u  REF %u", camp.netrunner.handle,
        camp.netrunner.level, camp.netrunner.ref);
    if (camp.job.active) {
        add(A_TEXT, 0, LGREEN, "JOB: %s SEC %u", corp_name[camp.job.corp],
            camp.job.sec);
    } else {
        add(A_TEXT, 0, MGREY, "NO JOB ON THE BOOKS");
    }
    add(A_GO, SCR_BOARD, WHITE, "CONTRACT BOARD%s",
        hub_story_offer(&camp, &scratch) && !camp.job.story ? "  *STORY" : "");
    add(A_GO, SCR_MARKET, WHITE, "SHADOW-MARKET");
    add(A_GO, SCR_GARAGE, WHITE, "SPARKY'S GARAGE");
    add(A_GO, SCR_PATCH, WHITE, "PATCH'S STALL");
    add(A_GO, SCR_RICK, WHITE, "SLICK-RICK'S BAR");
    add(A_GO, SCR_CREW, WHITE, "CREW AND GEAR");
    add(A_SLEEP, 0, WHITE, "WAIT A DAY");
    add(A_TITLE, 0, LBLUE, "SAVE AND QUIT");
}

static void build_board(void)
{
    uint8_t i, at;
    Offer *o = &scratch;

    title = "CONTRACT BOARD";
    if (hub_story_offer(&camp, o)) {
        add(A_OFFER, HUB_OFFERS, YELLOW, "ACT %u %s", o->story,
            STORY_ACTS[o->story - 1].title);
    } else if (camp.story_done >= CAM_ACTS) {
        add(A_TEXT, 0, LGREEN, "PROTOCOL BROKEN. YOU WON.");
    } else {
        add(A_TEXT, 0, MGREY, "* ACT %u OPENS AT CRED %u",
            camp.story_done + 1, STORY_ACTS[camp.story_done].cred);
    }
    BLANK();
    add(A_TEXT, 0, LBLUE, "  WHO  SC TARGET      PAY");
    for (i = 0; i < HUB_OFFERS; ++i) {
        if (!hub_offer(&camp, i, o)) {
            add(A_TEXT, 0, MGREY, "  %-4s NOT DEALING YET",
                broker_name[i == 2 ? FIXER_ZERA : FIXER_ZERO]);
            continue;
        }
        add(A_OFFER, i, same_job(o) ? LGREEN : WHITE, "%-4s %2u %-8s %6u",
            broker_name[o->fixer], o->sec, short_corp[o->corp],
            hub_pay(&camp, o->sec));
    }
    BLANK();
    BACK();

    at = cursor[SCR_BOARD];
    if (rows[at].act == A_OFFER && board_offer(rows[at].arg, o)) {
        if (o->story) {
            info(YELLOW, "STORY CONTRACT, SEC %u, %s", o->sec,
                 corp_name[o->corp]);
        } else {
            procgen_generate_mission(&def, o->corp, o->sec, o->seed);
            info(CYAN, "%s, %u ROOMS", objective_name[def.objective_type],
                 def.room_count);
        }
        money_info(o);
    }
}

static void build_brief(void)
{
    const Offer *o = &offer;
    const StoryAct *a;
    uint8_t i, part;

    if (o->story) {
        a = &STORY_ACTS[o->story - 1];
        part = camp.story_active ? camp.story_part : 0;
        text[0] = 0;
        for (i = 0; i < STORY_BRIEF_LINES && a->brief[i][0]; ++i) {
            if (i) {
                strcat(text, " ");
            }
            strcat(text, a->brief[i]);
        }
        title = a->title;
        paragraph(WHITE, text);
        add(A_TEXT, 0, YELLOW, "%u/%u %s", part + 1, a->parts,
            a->part_name[part]);
        paragraph(CYAN, a->part_line[part]);
        sprintf(text, "BONUS $%u, %s", a->reward, a->prize);
        paragraph(LGREEN, text);
    } else {
        procgen_generate_mission(&def, o->corp, o->sec, o->seed);
        title = "CONTRACT";
        add(A_TEXT, 0, WHITE, "BROKER    %s", hub_fixer_name(o->fixer));
        add(A_TEXT, 0, WHITE, "TARGET    %s", corp_name[o->corp]);
        add(A_TEXT, 0, WHITE, "DISTRICT  %s", district_name[def.district_id]);
        add(A_TEXT, 0, WHITE, "GOAL      %s",
            objective_name[def.objective_type]);
        add(A_TEXT, 0, WHITE, "SEC %u, %u ROOMS", o->sec, def.room_count);
        add(A_TEXT, 0, WHITE, "VAULT     $%u OR LOOT", def.vault_bonus);
        BLANK();
    }
    if (same_job(o)) {
        if (crew_count()) {
            add(A_ROLL, 0, LGREEN, "ROLL OUT");
        }
        add(A_DROP, 0, LRED,
            confirm == A_DROP ? "PRESS AGAIN TO DROP IT" : "DROP THIS JOB");
    } else if (camp.job.active) {
        add(A_TEXT, 0, MGREY, "FINISH OR DROP YOUR JOB");
    } else {
        add(A_ACCEPT, 0, LGREEN, "TAKE THE JOB");
    }
    BACK();

    if (!crew_count()) {
        info(LRED, "NO CREW! SEE SLICK-RICK.");
    }
    money_info(o);
}

static void build_market(void)
{
    title = "SHADOW-MARKET";
    add(A_TEXT, 0, CYAN, "NO RECEIPTS. NO REFUNDS.");
    BLANK();
    add(A_CATEGORY, GEAR_WEAPON, WHITE, "WEAPONS");
    add(A_CATEGORY, GEAR_ARMOR, WHITE, "ARMOR");
    add(A_CATEGORY, GEAR_DECK, WHITE, "CYBERDECKS");
    add(A_GO, SCR_ORDNANCE, WHITE, "ORDNANCE AND TOOLS");
    add(A_GO, SCR_SELL, WHITE, "SELL FROM THE STASH");
    BLANK();
    BACK();
    info(MGREY, "GEAR YOU BUY GOES TO YOUR STASH.");
}

static void gear_info(uint8_t gear)
{
    static const uint8_t ram[5] = { 12, 16, 24, 32, 40 };
    static const uint8_t prog[5] = { 1, 1, 2, 2, 3 };
    static const uint8_t dmg[5] = { 6, 8, 10, 11, 15 };
    static const uint8_t pierce[5] = { 0, 0, 1, 2, 5 };
    uint8_t t = PG_GEAR_TIER(gear);
    int roll = campaign_roll_mod(gear);

    switch (PG_GEAR_KIND(gear)) {
    case GEAR_WEAPON:
        info(WHITE, "DAMAGE %u  PIERCE %u", dmg[t - 1], pierce[t - 1]);
        break;
    case GEAR_ARMOR:
        info(WHITE, "ARMOR %u", t);
        break;
    default:
        info(WHITE, "%u MU CPU +%u PRG +%u DAEMONS %u", ram[t - 1], t - 1,
             prog[t - 1], t >= 4 ? 3 : t >= 2 ? 2 : 1);
        break;
    }
    info(cond_color(gear), "%s: %d TO D20 ROLLS",
         cond_name[PG_GEAR_COND(gear)], roll);
}

static void build_gear(void)
{
    static const char *const heading[GEAR_KINDS] = {
        "WEAPONS", "ARMOR", "CYBERDECKS"
    };
    uint8_t tier, gear, at;
    uint32_t price;

    title = heading[kind];
    add(A_CONDITION, 0, CYAN, "CONDITION  < %s >", cond_name[cond]);
    BLANK();
    for (tier = 1; tier <= 5; ++tier) {
        gear = PG_GEAR(kind, tier, cond);
        price = hub_gear_price(gear);
        add(A_BUY_GEAR, tier, afford(price), "T%u %-15.15s$%5lu", tier,
            hub_gear_name(gear), price);
    }
    BLANK();
    BACK();
    at = cursor[SCR_GEAR];
    if (rows[at].act == A_BUY_GEAR) {
        gear_info(PG_GEAR(kind, rows[at].arg, cond));
    } else {
        info(MGREY, "LEFT / RIGHT CHANGES CONDITION.");
    }
}

static void build_ordnance(void)
{
    uint8_t i;

    title = "ORDNANCE AND TOOLS";
    add(A_TEXT, 0, LBLUE, "  ITEM          PRICE HAVE");
    for (i = 0; i < ITEM_COUNT; ++i) {
        add(A_BUY_ITEM, i, afford(hub_item_price(i)), "%-14.14s$%5u %2u",
            hub_item_name(i), hub_item_price(i), camp.items[i]);
    }
    BLANK();
    BACK();
    if (rows[cursor[SCR_ORDNANCE]].act == A_BUY_ITEM) {
        info(WHITE, "%s", item_what[rows[cursor[SCR_ORDNANCE]].arg]);
    }
}

static uint8_t stash_rows(uint8_t act, uint8_t wanted, uint8_t with_price)
{
    uint8_t i, g, n = 0;

    for (i = 0; i < CAM_STASH_MAX; ++i) {
        g = camp.stash[i];
        if (!g || (wanted != GEAR_KINDS && PG_GEAR_KIND(g) != wanted)) {
            continue;
        }
        if (with_price) {
            add(act, i, cond_color(g), "%-15.15s  $%5lu", hub_gear_name(g),
                hub_sell_price(g));
        } else {
            add(act, i, cond_color(g), "%-15.15s %s", hub_gear_name(g),
                cond_name[PG_GEAR_COND(g)]);
        }
        ++n;
    }
    return n;
}

static void build_sell(void)
{
    title = "SELL FROM THE STASH";
    if (!stash_rows(A_SELL, GEAR_KINDS, 1)) {
        add(A_TEXT, 0, MGREY, "YOUR STASH IS EMPTY.");
    }
    BLANK();
    BACK();
    if (rows[cursor[SCR_SELL]].act == A_SELL) {
        gear_info(camp.stash[rows[cursor[SCR_SELL]].arg]);
    } else {
        info(MGREY, "HALF PRICE. HANDOUTS ARE WORTHLESS.");
    }
}

static void build_garage(void)
{
    uint8_t i, next, used = 0, at;

    title = "SPARKY'S GARAGE";
    add(A_BUY_ITEM, ITEM_REPAIR_KIT, afford(350), "%-16s $%6u",
        "BUY REPAIR KIT", hub_item_price(ITEM_REPAIR_KIT));
    add(A_GO, SCR_REPAIR, WHITE, "REPAIR SOMETHING");
    BLANK();
    add(A_TEXT, 0, LBLUE, "VAN MODS");
    for (i = 0; i < 4; ++i) {
        if (camp.vehicle.mods & mods[i]) {
            ++used;
            add(A_MOD, i, LGREEN, "%-16s FITTED", hub_mod_name(mods[i]));
        } else {
            add(A_MOD, i, afford(hub_mod_price(mods[i])), "%-16s $%6u",
                hub_mod_name(mods[i]), hub_mod_price(mods[i]));
        }
    }
    BLANK();
    if (camp.vehicle.chassis < 4) {
        next = (uint8_t)(camp.vehicle.chassis + 1);
        add(A_CHASSIS, 0, afford(hub_chassis_price(next)), "GET %-13.13s$%6u",
            hub_chassis_name(next), hub_chassis_price(next));
    } else {
        add(A_TEXT, 0, LGREEN, "NOTHING BIGGER THAN AN APC.");
    }
    BACK();
    at = cursor[SCR_GARAGE];
    if (rows[at].act == A_MOD) {
        info(WHITE, "%s", mod_what[rows[at].arg]);
    } else if (rows[at].act == A_CHASSIS) {
        info(WHITE, "MORE SEATS OR MOD SLOTS");
    }
    info(MGREY, "%s: %u SEATS, %u/%u MODS",
         hub_chassis_name(camp.vehicle.chassis), campaign_seats(&camp), used,
         campaign_mod_slots(&camp));
}

static uint8_t gear_at(uint8_t arg)
{
    uint8_t where = (uint8_t)(arg >> 4), i = (uint8_t)(arg & 15);

    return where == REPAIR_DECK ? camp.deck.gear
         : where == REPAIR_WEAPON ? camp.squad[i].weapon
         : where == REPAIR_ARMOR ? camp.squad[i].armor : camp.stash[i];
}

static void build_repair(void)
{
    uint8_t i, before, g;
    const SquadMember *m;

    title = "REPAIR";
    add(A_TEXT, 0, CYAN, "REPAIR KITS: %u", camp.items[ITEM_REPAIR_KIT]);
    before = n_rows;
    if (PG_GEAR_COND(camp.deck.gear)) {
        add(A_REPAIR, REPAIR_DECK << 4, cond_color(camp.deck.gear),
            "DECK    %-15.15s", hub_gear_name(camp.deck.gear));
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &camp.squad[i];
        if (m->level && PG_GEAR_COND(m->weapon)) {
            add(A_REPAIR, (uint8_t)(REPAIR_WEAPON << 4 | i),
                cond_color(m->weapon), "%-7.7s %-15.15s", m->name,
                hub_gear_name(m->weapon));
        }
        if (m->level && PG_GEAR_COND(m->armor)) {
            add(A_REPAIR, (uint8_t)(REPAIR_ARMOR << 4 | i),
                cond_color(m->armor), "%-7.7s %-15.15s", m->name,
                hub_gear_name(m->armor));
        }
    }
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        g = camp.stash[i];
        if (g && PG_GEAR_COND(g)) {
            add(A_REPAIR, (uint8_t)(REPAIR_STASH << 4 | i), cond_color(g),
                "STASH   %-15.15s", hub_gear_name(g));
        }
    }
    if (n_rows == before) {
        add(A_TEXT, 0, LGREEN, "EVERYTHING IS MINT.");
    }
    BLANK();
    BACK();
    if (rows[cursor[SCR_REPAIR]].act == A_REPAIR) {
        g = gear_at(rows[cursor[SCR_REPAIR]].arg);
        info(cond_color(g), "IT IS %s NOW.", cond_name[PG_GEAR_COND(g)]);
    }
    info(MGREY, "ONE KIT LIFTS ONE ITEM ONE STEP.");
}

static void build_patch(void)
{
    uint8_t i;

    title = "PATCH'S STALL";
    add(A_GO, SCR_LOADOUT, CYAN, "SET YOUR LOADOUT >");
    for (i = 0; i < HUB_SOFTWARE; ++i) {
        if (hub_owns(&camp, i)) {
            add(A_SOFTWARE, i, LGREEN, "%-18s OWNED", HUB_STOCK[i].name);
        } else {
            add(A_SOFTWARE, i, afford(HUB_STOCK[i].price), "%-17.17s$%5u",
                HUB_STOCK[i].name, HUB_STOCK[i].price);
        }
    }
    BACK();
    if (rows[cursor[SCR_PATCH]].act == A_SOFTWARE) {
        info(WHITE, "%s", HUB_STOCK[rows[cursor[SCR_PATCH]].arg].what);
    }
}

static void build_loadout(void)
{
    static const char *const button[BJ_DMN_COUNT] = { "DOWN", "LEFT", "RIGHT" };
    uint8_t tier = campaign_deck_tier(&camp);
    uint8_t room = tier >= 4 ? 3 : tier >= 2 ? 2 : 1;
    uint8_t i, color;
    const char *state;

    title = "LOADOUT";
    add(A_TEXT, 0, LBLUE, "DAEMONS: YOUR DECK RUNS %u", room);
    for (i = 0; i < BJ_DMN_COUNT; ++i) {
        state = "NONE";
        color = MGREY;
        if (camp.deck.roms & (1u << (ROM_GROUND_SLAM + i))) {
            if (!camp.deck.daemon_slots[i]) {
                state = "OFF";
                color = WHITE;
            } else if (room) {
                state = "ON";
                color = LGREEN;
                --room;
            } else {
                state = "FULL";
                color = YELLOW;
            }
        }
        add(A_DAEMON, i, color, "%-5s %-11s %s", button[i], daemon_name[i],
            state);
    }
    BLANK();
    add(A_PROGRAM, 0, WHITE, "ATTACK <%s>",
        program_name[camp.deck.attack_program]);
    add(A_TRACK, 0, WHITE, "MUSIC <%s>", track_name[camp.deck.sid_track]);
    BLANK();
    add(A_TEXT, 0, MGREY, "AUTORUN.SH V%u.0", camp.deck.autorun_tier);
    add(A_TEXT, 0, MGREY, "SAFE_TRACE %s",
        camp.deck.safe_trace ? "ON" : "OFF");
    BACK();
    info(MGREY, "PRESS TO CHANGE.");
}

static void build_rick(void)
{
    Recruit r;
    uint8_t i, w, at;

    title = "SLICK-RICK'S BAR";
    add(A_TEXT, 0, LBLUE, "  MERC    LV HP AT CUT");
    for (i = 0; i < HUB_RECRUITS; ++i) {
        hub_recruit(&camp, i, &r);
        add(A_RECRUIT, i, r.taken ? MGREY : WHITE, "%-8.8s%2u %2u %2u %2u%%%s",
            r.name, r.level, campaign_max_hp(r.level),
            campaign_attack(r.level), campaign_cut_pct(r.level),
            r.taken ? " IN" : "");
    }
    BLANK();
    add(A_TEXT, 0, LBLUE, "DRIVERS");
    for (i = 0; i <= HUB_DRIVERS; ++i) {
        w = i ? hub_driver(&camp, (uint8_t)(i - 1)) : WHEEL_FLAKY;
        if (camp.vehicle.wheelman == w) {
            add(A_DRIVER, w, LGREEN, "%-17s YOURS", wheel_name[w]);
        } else {
            add(A_DRIVER, w, afford(hub_driver_fee(w)), "%-17s $%5u",
                wheel_name[w], hub_driver_fee(w));
        }
    }
    BLANK();
    BACK();
    at = cursor[SCR_RICK];
    if (rows[at].act == A_DRIVER) {
        info(WHITE, "%s", wheel_what[rows[at].arg]);
    } else if (rows[at].act == A_RECRUIT) {
        info(WHITE, "NO FEE UP FRONT. THEY TAKE A CUT.");
    }
    info(MGREY, "CREW %u/%u SEATS, TAKING %u%%", crew_count(),
         campaign_seats(&camp), campaign_payroll_pct(&camp));
}

static void build_crew(void)
{
    uint8_t i, at;
    const SquadMember *m;

    title = "CREW AND GEAR";
    add(A_TEXT, 0, CYAN, "%s  L%u XP %u", camp.netrunner.handle,
        camp.netrunner.level, camp.netrunner.xp);
    BLANK();
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &camp.squad[i];
        if (m->level) {
            add(A_MERC, i, WHITE, "%u %-8.8s L%u HP %u/%u", i + 1, m->name,
                m->level, m->hp, campaign_max_hp(m->level));
        } else {
            add(A_TEXT, 0, MGREY, i < campaign_seats(&camp)
                ? "%u EMPTY SEAT" : "%u NEEDS CARGO VAN", i + 1);
        }
    }
    BLANK();
    add(A_DECK, 0, cond_color(camp.deck.gear), "DECK %s %s",
        hub_gear_name(camp.deck.gear),
        cond_name[PG_GEAR_COND(camp.deck.gear)]);
    BLANK();
    BACK();
    at = cursor[SCR_CREW];
    if (rows[at].act == A_MERC) {
        m = &camp.squad[rows[at].arg];
        info(cond_color(m->weapon), "%s %s", hub_gear_name(m->weapon),
             cond_name[PG_GEAR_COND(m->weapon)]);
        info(cond_color(m->armor), "%s %s", hub_gear_name(m->armor),
             cond_name[PG_GEAR_COND(m->armor)]);
    } else if (rows[at].act == A_DECK) {
        info(WHITE, "SWAP IN A DECK FROM THE STASH");
    }
}

static void build_merc(void)
{
    const SquadMember *m = &camp.squad[seat];

    title = m->name;
    add(A_TEXT, 0, CYAN, "LEVEL %u  XP %u", m->level, m->xp);
    add(A_TEXT, 0, CYAN, "TAKES %u%%", campaign_cut_pct(m->level));
    add(A_TEXT, 0, WHITE, "HP %u/%u  ATK +%u", m->hp,
        campaign_max_hp(m->level), campaign_attack(m->level));
    add(A_TEXT, 0, WHITE, "DMG %u  PIERCE %u", campaign_damage(m),
        campaign_pierce(m));
    add(A_TEXT, 0, WHITE, "ARMOR %u", campaign_armor(m));
    BLANK();
    add(A_SWAP, GEAR_WEAPON, cond_color(m->weapon), "%s %s",
        hub_gear_name(m->weapon), cond_name[PG_GEAR_COND(m->weapon)]);
    add(A_SWAP, GEAR_ARMOR, cond_color(m->armor), "%s %s",
        hub_gear_name(m->armor), cond_name[PG_GEAR_COND(m->armor)]);
    BLANK();
    add(A_DISMISS, 0, LRED,
        confirm == A_DISMISS ? "PRESS AGAIN TO DISMISS" : "DISMISS");
    BACK();
    info(MGREY, "PRESS A WEAPON OR ARMOR TO SWAP.");
}

static void build_pick(void)
{
    static const char *const heading[GEAR_KINDS] = {
        "CHOOSE A WEAPON", "CHOOSE ARMOR", "CHOOSE A DECK"
    };

    title = heading[kind];
    if (!stash_rows(A_EQUIP, kind, 0)) {
        add(A_TEXT, 0, MGREY, "NOTHING SUITABLE STASHED.");
        add(A_TEXT, 0, MGREY, "THE SHADOW-MARKET SELLS IT.");
    }
    BLANK();
    BACK();
}

static void lay_out(void)
{
    n_rows = 0;
    n_info = 0;
    switch (screen) {
    case SCR_HUB:      build_hub();      break;
    case SCR_BOARD:    build_board();    break;
    case SCR_BRIEF:    build_brief();    break;
    case SCR_MARKET:   build_market();   break;
    case SCR_GEAR:     build_gear();     break;
    case SCR_ORDNANCE: build_ordnance(); break;
    case SCR_SELL:     build_sell();     break;
    case SCR_GARAGE:   build_garage();   break;
    case SCR_REPAIR:   build_repair();   break;
    case SCR_PATCH:    build_patch();    break;
    case SCR_LOADOUT:  build_loadout();  break;
    case SCR_RICK:     build_rick();     break;
    case SCR_CREW:     build_crew();     break;
    case SCR_MERC:     build_merc();     break;
    default:           build_pick();     break;
    }
}

/* Lay the screen out with the cursor on a row that can be picked. The info
 * lines depend on where it is, so settle it first. */
static void build(void)
{
    uint8_t at, i;

    lay_out();
    at = cursor[screen];
    if (at >= n_rows) {
        at = (uint8_t)(n_rows - 1);
    }
    for (i = 0; i < n_rows && rows[at].act == A_TEXT; ++i) {
        at = (uint8_t)((at + 1) % n_rows);
    }
    if (at != cursor[screen]) {
        cursor[screen] = at;
        lay_out();
    }
}

/* --- drawing ------------------------------------------------------------- */

static uint8_t tab_of(uint8_t s)
{
    switch (s) {
    case SCR_BOARD: case SCR_BRIEF:
        return 0;
    case SCR_MARKET: case SCR_GEAR: case SCR_ORDNANCE: case SCR_SELL:
        return 1;
    case SCR_CREW: case SCR_MERC: case SCR_PICK:
        return 2;
    case SCR_HUB:
        return 3;
    default:
        return 4;
    }
}

static void draw_status(void)
{
    uint8_t i, lit = (uint8_t)(camp.trace / 10);

    sprintf(line, "%s L%u  CR %u  $%lu", camp.netrunner.handle,
            camp.netrunner.level, camp.cred, camp.nuyen);
    field(0, 0, 33, line, LGREEN, 1);
    sprintf(line, "DAY %u", camp.day);
    field(33, 0, 7, line, LGREEN, 1);
    put(0, 1, "TRACE", YELLOW);
    for (i = 0; i < 10; ++i) {
        chr((uint8_t)(6 + i), 1, i < lit ? G_LHALF : G_CHECK,
            i < lit ? (camp.trace >= 70 ? LRED : ORANGE) : DGREY);
    }
    sprintf(line, "%u%%", camp.trace);
    field(17, 1, 5, line, WHITE, 0);
    field(27, 1, 13, "    DEAD DROP", CYAN, 0);
}

static void rail_slot(uint8_t y, uint8_t icon, uint8_t color, const char *a,
                      const char *b)
{
    chr(27, y, icon, color);
    field(29, y, 11, a, color == DGREY ? DGREY : WHITE, 0);
    field(29, (uint8_t)(y + 1), 11, b, color == DGREY ? DGREY : MGREY, 0);
}

static void tab_box(uint8_t x, uint8_t y, const char *key, const char *name,
                    uint8_t lit)
{
    field(x, y, 6, key, lit ? YELLOW : CYAN, lit);
    field(x, (uint8_t)(y + 1), 6, name, lit ? YELLOW : CYAN, lit);
}

static void draw_rail(void)
{
    uint8_t i, y, frags, tab = tab_of(screen);
    const SquadMember *m;
    char second[12];

    for (i = 2; i < 19; ++i) {
        chr(26, i, G_VLINE, BLUE);
    }
    sprintf(second, "T%u CPU+%u", campaign_deck_tier(&camp),
            campaign_deck_cpu(&camp));
    rail_slot(2, 0x51, CYAN, "0 DECK", second);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        y = (uint8_t)(4 + i * 2);
        m = &camp.squad[i];
        if (m->level) {
            sprintf(line, "%u %.8s", i + 1, m->name);
            sprintf(second, "L%u HP%u", m->level, m->hp);
            rail_slot(y, G_DOT, LGREEN, line, second);
        } else {
            sprintf(line, "%u --", i + 1);
            rail_slot(y, G_DOT, DGREY, line,
                      i < campaign_seats(&camp) ? "" : "NEEDS VAN");
        }
    }
    rail_slot(12, 0x5A, LBLUE, "5 DRIVER",
              camp.vehicle.wheelman == WHEEL_FLAKY ? "ROOKIE"
              : camp.vehicle.wheelman == WHEEL_CLOSE_SPOT ? "SPOTTER"
              : camp.vehicle.wheelman == WHEEL_DRIVE_CASUAL ? "CASUAL"
              : "CLEAN");
    tab_box(27, 15, "  [J]", " JOBS", tab == 0);
    tab_box(34, 15, "  [M]", " SHOP", tab == 1);
    tab_box(27, 17, "  [C]", " CREW", tab == 2);
    tab_box(34, 17, "  [H]", " HOME", tab == 3);

    frags = camp.items[ITEM_FRAG];
    y = 0;
    for (i = 0; i < CAM_STASH_MAX; ++i) {
        y += camp.stash[i] != 0;
    }
    sprintf(line, "STASH %u/%u  EMP:%u FRAG:%u KIT:%u", y, CAM_STASH_MAX,
            camp.items[ITEM_EMP], frags, camp.items[ITEM_REPAIR_KIT]);
    field(0, 19, 40, line, LBLUE, 1);
}

static void draw_list(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
    uint8_t i, row, at = cursor[screen];

    if (at < top) {
        top = at;
    } else if (at >= (uint8_t)(top + h)) {
        top = (uint8_t)(at - h + 1);
    }
    if (n_rows <= h) {
        top = 0;
    } else if (top > (uint8_t)(n_rows - h)) {
        top = (uint8_t)(n_rows - h);
    }
    for (i = 0; i < h; ++i) {
        row = (uint8_t)(top + i);
        if (row < n_rows) {
            field(x, (uint8_t)(y + i), w, rows[row].label, rows[row].color,
                  row == at);
        } else {
            field(x, (uint8_t)(y + i), w, "", BLACK, 0);
        }
    }
}

static void draw_info(uint8_t y)
{
    uint8_t i;

    for (i = 0; i < 2; ++i) {
        field(0, (uint8_t)(y + i), 40, i < n_info ? info_text[i] : "",
              info_color[i], 0);
    }
}

static void draw_log(void)
{
    static const uint8_t shade[3] = { BLUE, LBLUE, LGREEN };
    uint8_t i;

    for (i = 0; i < 3; ++i) {
        field(0, (uint8_t)(22 + i), 40, log_text[i], shade[i], 0);
    }
}

static void draw(void)
{
    draw_status();
    field(0, 2, PANE, title, YELLOW, 1);
    draw_list(0, LIST_TOP, PANE, LIST_H);
    draw_rail();
    draw_info(20);
    draw_log();
}

static void change_screen(uint8_t to)
{
    screen = to;
    confirm = 0;
    top = 0;
    cls();
}

static void go(uint8_t to)
{
    cursor[to] = 0;
    change_screen(to);
}

/* --- acting -------------------------------------------------------------- */

static void answer(uint8_t result, const char *done)
{
    static const char *const why[] = {
        "", "NOT ENOUGH NUYEN.", "NO ROOM FOR THAT.",
        "YOU HAVE IT ALREADY.", "NOTHING TO DO THERE.",
        "YOU HAVE A JOB ALREADY."
    };

    if (result == HUB_OK) {
        say("%s", done);
        save_now();
    } else {
        say("%s", why[result]);
    }
}

static void back(void)
{
    switch (screen) {
    case SCR_BOARD: case SCR_MARKET: case SCR_GARAGE: case SCR_PATCH:
    case SCR_RICK: case SCR_CREW:
        change_screen(SCR_HUB);
        break;
    case SCR_BRIEF:
        change_screen(SCR_BOARD);
        break;
    case SCR_GEAR: case SCR_ORDNANCE: case SCR_SELL:
        change_screen(SCR_MARKET);
        break;
    case SCR_REPAIR:
        change_screen(SCR_GARAGE);
        break;
    case SCR_LOADOUT:
        change_screen(SCR_PATCH);
        break;
    case SCR_MERC:
        change_screen(SCR_CREW);
        break;
    case SCR_PICK:
        change_screen(kind == GEAR_DECK ? SCR_CREW : SCR_MERC);
        break;
    default:
        break;
    }
}

/* Rows that left and right change. 1 if this was one. */
static uint8_t adjust(uint8_t act, int8_t step)
{
    switch (act) {
    case A_CONDITION:
        cond = (uint8_t)((cond + 3 + step) % 3);
        return 1;
    case A_PROGRAM:
        hub_next_program(&camp);
        save_now();
        return 1;
    case A_TRACK:
        hub_next_track(&camp);
        save_now();
        return 1;
    default:
        return 0;
    }
}

/* W_HUB to stay, or where to go. */
static uint8_t activate(void)
{
    const Row *r = &rows[cursor[screen]];
    uint8_t arg = r->arg, i;

    if (adjust(r->act, 1)) {
        return W_HUB;
    }
    switch (r->act) {
    case A_GO:
        go(arg);
        break;
    case A_BACK:
        back();
        break;
    case A_SLEEP:
        hub_next_day(&camp);
        say("DAY %u. NEW WORK, NEW FACES.", camp.day);
        save_now();
        break;
    case A_TITLE:
        save_now();
        return W_TITLE;
    case A_OFFER:
        if (board_offer(arg, &offer)) {
            go(SCR_BRIEF);
            lay_out();
            /* Start on the first of the actions. */
            for (i = (uint8_t)(n_rows - 1);
                 i && rows[i - 1].act != A_TEXT; --i) {
            }
            cursor[SCR_BRIEF] = i;
        }
        break;
    case A_ACCEPT:
        answer(hub_accept(&camp, &offer), "JOB TAKEN.");
        break;
    case A_DROP:
        if (confirm != A_DROP) {
            confirm = A_DROP;
        } else {
            hub_drop_job(&camp);
            confirm = 0;
            say("JOB DROPPED.");
            save_now();
        }
        break;
    case A_ROLL:
        job_resume = 0;
        return W_JOB;
    case A_CATEGORY:
        kind = arg;
        go(SCR_GEAR);
        cursor[SCR_GEAR] = 2;
        break;
    case A_BUY_GEAR:
        answer(hub_buy_gear(&camp, PG_GEAR(kind, arg, cond)),
               "BOUGHT. IT IS IN YOUR STASH.");
        break;
    case A_BUY_ITEM:
        answer(hub_buy_item(&camp, arg), "BOUGHT.");
        break;
    case A_SELL:
        answer(hub_sell(&camp, arg), "SOLD.");
        break;
    case A_MOD:
        answer(hub_buy_mod(&camp, mods[arg]), "SPARKY BOLTS IT ON.");
        break;
    case A_CHASSIS:
        answer(hub_upgrade_chassis(&camp), "NEW WHEELS.");
        break;
    case A_REPAIR:
        if (!camp.items[ITEM_REPAIR_KIT]) {
            say("BUY A REPAIR KIT FIRST.");
        } else {
            answer(hub_repair(&camp, (uint8_t)(arg >> 4),
                              (uint8_t)(arg & 15)), "REPAIRED.");
        }
        break;
    case A_SOFTWARE:
        answer(hub_buy_software(&camp, arg), "PATCH BURNS IT TO A CART.");
        break;
    case A_DAEMON:
        answer(hub_toggle_daemon(&camp, arg), "LOADOUT CHANGED.");
        break;
    case A_RECRUIT:
        answer(hub_hire_recruit(&camp, arg), "THEY'RE IN.");
        break;
    case A_DRIVER:
        answer(hub_hire_driver(&camp, arg), "YOU HAVE A NEW DRIVER.");
        break;
    case A_MERC:
        seat = arg;
        go(SCR_MERC);
        break;
    case A_DECK:
        kind = GEAR_DECK;
        go(SCR_PICK);
        break;
    case A_SWAP:
        kind = arg;
        go(SCR_PICK);
        break;
    case A_DISMISS:
        if (confirm != A_DISMISS) {
            confirm = A_DISMISS;
        } else if (campaign_fire(&camp, seat)) {
            say("THEY WALK.");
            save_now();
            change_screen(SCR_CREW);
        } else {
            confirm = 0;
            say("MAKE ROOM IN THE STASH FIRST.");
        }
        break;
    case A_EQUIP:
        if (campaign_equip(&camp, arg, seat)) {
            say("EQUIPPED.");
            save_now();
            back();
        }
        break;
    default:
        break;
    }
    return W_HUB;
}

static void move(int8_t by)
{
    uint8_t at = cursor[screen], i;

    for (i = 0; i < n_rows; ++i) {
        at = (uint8_t)((at + n_rows + by) % n_rows);
        if (rows[at].act != A_TEXT) {
            break;
        }
    }
    cursor[screen] = at;
    confirm = 0;
}

/* --- settling up --------------------------------------------------------- */

static uint8_t ledger_row;

static void entry(uint8_t color, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[36] = 0;
    put(2, ledger_row++, line, color);
}

static void ledger_money(void)
{
    const Tally *t = &tally;
    uint32_t in = t->pay + t->vault + t->bonus + t->siphon;
    uint32_t out = t->fixer + t->crew + t->medivac;

    if (t->pay) {
        entry(WHITE, "CONTRACT PAY     +$%lu", t->pay);
    }
    if (t->vault) {
        entry(WHITE, "FROM THE VAULT   +$%lu", t->vault);
    }
    if (t->bonus) {
        entry(LGREEN, "ACT BONUS        +$%lu", t->bonus);
    }
    if (t->siphon) {
        entry(CYAN, "PAYDATA SIPHON   +$%u", t->siphon);
    }
    if (t->won) {
        entry(MGREY, "FIXER CUT %2u%%    -$%lu", t->fixer_pct, t->fixer);
        entry(MGREY, "CREW CUTS %2u%%    -$%lu", t->crew_pct, t->crew);
    }
    if (t->downs && t->free_care) {
        entry(LGREEN, "%u DOWN: PATCHED FREE", t->downs);
    } else if (t->downs) {
        entry(LRED, "MEDIVAC X%u       -$%lu", t->downs, t->medivac);
    }
    ++ledger_row;
    entry(in >= out ? YELLOW : LRED, "NET              %c$%lu",
          in >= out ? '+' : '-', in >= out ? in - out : out - in);
    entry(WHITE, "IN THE BANK       $%lu", camp.nuyen);
}

static void gear_entry(uint8_t gear)
{
    entry(WHITE, "%s", hub_gear_name(gear));
    entry(MGREY, "TIER %u, %s", PG_GEAR_TIER(gear),
          cond_name[PG_GEAR_COND(gear)]);
}

static void ledger_spoils(void)
{
    const Tally *t = &tally;

    entry(YELLOW, "THE VAULT RACK");
    switch (t->cache) {
    case CACHE_CASH:
        entry(WHITE, "PAYDATA $%lu", t->vault);
        break;
    case CACHE_MULE:
        entry(WHITE, "NO RAM TO SIPHON IT.");
        entry(WHITE, "THE MULE HAULED HALF.");
        break;
    case CACHE_GEAR:
    case CACHE_GEAR_SOLD:
        gear_entry(t->cache_item);
        entry(t->cache == CACHE_GEAR ? LGREEN : LRED,
              t->cache == CACHE_GEAR ? "IN THE STASH" : "STASH FULL: SOLD");
        break;
    case CACHE_ROM:
    case CACHE_ROM_SPARE:
        entry(CYAN, "%s", hub_rom_name(t->cache_item));
        entry(t->cache == CACHE_ROM ? LGREEN : MGREY,
              t->cache == CACHE_ROM ? "NOW ON YOUR DECK"
                                    : "A SPARE: SOLD FOR CASH");
        break;
    default:
        entry(MGREY, t->won ? "NO RAM TO SIPHON IT." : "LEFT BEHIND.");
        break;
    }
    if (!t->act_done) {
        return;
    }
    ++ledger_row;
    entry(LGREEN, "ACT %u COMPLETE", t->act_done);
    if (t->prize_rom) {
        entry(CYAN, "%s", hub_rom_name(t->prize_rom));
    }
    if (t->prize_autorun) {
        entry(CYAN, "AUTORUN.SH V%u.0", t->prize_autorun);
    }
    if (t->prize_gear) {
        gear_entry(t->prize_gear);
        if (t->prize_sold) {
            entry(LRED, "STASH FULL: SOLD");
        }
    }
    if (t->prize_care) {
        entry(LGREEN, "FREE TRAUMA CARE");
    } else if (t->act_done == 3) {
        entry(LRED, "CAPTIVE FELL: NO CARE");
    } else if (t->act_done == CAM_ACTS) {
        entry(YELLOW, "THE STORY IS TOLD.");
        entry(YELLOW, "CAMPAIGN COMPLETE.");
    }
}

static void crew_entry(const char *name, uint8_t level, uint8_t up)
{
    if (tally.won) {
        entry(up ? LGREEN : WHITE, "%-10s L%u +%u XP%s", name, level,
              tally.xp, up ? "  UP!" : "");
    } else {
        entry(WHITE, "%-10s L%u", name, level);
    }
}

static void ledger_crew(void)
{
    static const char *const turf[4] = {
        "KUROGANE", "AETHER", "VANGUARD", "OMNI-BANK"
    };
    uint8_t i;

    crew_entry(camp.netrunner.handle, camp.netrunner.level,
               (uint8_t)(tally.levelled & 1));
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (camp.squad[i].level) {
            crew_entry(camp.squad[i].name, camp.squad[i].level,
                       (uint8_t)(tally.levelled & (2 << i)));
        }
    }
    ++ledger_row;
    entry(YELLOW, "STREET CRED %u > %u", tally.cred, camp.cred);
    entry(ORANGE, "TRACE %u%% > %u%%", tally.trace, camp.trace);
    if (tally.new_act) {
        entry(LGREEN, "NEW STORY ON THE BOARD");
    }
    if (tally.new_district) {
        entry(LGREEN, "%s TURF IS OPEN",
              turf[(tally.new_district - 1) & 3]);
    }
}

static void wait_ok(void)
{
    flush_keys();
    while (get_key() != K_OK) {
        frame();
    }
}

/* Pay out, then read the ledger through. */
static void settle(void)
{
    static const char *const heading[3] = {
        "THE MONEY", "THE SPOILS", "THE CREW"
    };
    uint8_t page, won = mis.phase == MIS_WON;

    mission_settle(&mis, &camp, &tally);
    cls();
    save_now();
    say(won ? "CONTRACT CLOSED." : "CONTRACT LOST.");
    music(theme());
    for (page = 0; page < 3; ++page) {
        cls();
        sprintf(line, "%s  %u/3", heading[page], page + 1);
        field(0, 0, 40, line, YELLOW, 1);
        put(2, 2, won ? "JOB DONE" : mis.aborted ? "YOU PULLED THEM OUT"
                                                : "THE CREW WENT DOWN",
            won ? LGREEN : LRED);
        ledger_row = 4;
        if (page == 0) {
            ledger_money();
        } else if (page == 1) {
            ledger_spoils();
        } else {
            ledger_crew();
        }
        put(2, 23, page < 2 ? "FIRE OR RETURN: NEXT"
                            : "FIRE OR RETURN: THE DEAD DROP", LBLUE);
        wait_ok();
    }
}

/* ------------------------------------------------------------------------- */

#define MOVED 2

uint8_t hub_run(uint8_t where)
{
    uint8_t k, next, redraw = 1;

    if (fresh_hub) {
        fresh_hub = 0;
        memset(cursor, 0, sizeof cursor);
        screen = SCR_HUB;
    }
    if (where == W_SETTLE) {
        settle();
        cursor[SCR_HUB] = 0;
    }
    screen = SCR_HUB;
    top = 0;
    music(theme());
    split_scroll = 0xC8;
    confirm = 0;
    cls();
    flush_keys();

    for (;;) {
        if (redraw) {
            build();
            if (redraw == MOVED) {      /* only the cursor: draw less */
                draw_list(0, LIST_TOP, PANE, LIST_H);
                draw_info(20);
            } else {
                draw();
            }
            redraw = 0;
        }
        frame();
        k = get_key();
        if (k == K_NONE) {
            continue;
        }
        redraw = 1;
        switch (k) {
        case K_UP:
            move(-1);
            redraw = MOVED;
            break;
        case K_DOWN:
            move(1);
            redraw = MOVED;
            break;
        case K_LEFT:
        case K_RIGHT:
            adjust(rows[cursor[screen]].act, k == K_LEFT ? -1 : 1);
            break;
        case K_OK:
            next = activate();
            if (next != W_HUB) {
                return next;
            }
            break;
        case K_BACK:
        case K_DEL:
            back();
            break;
        case 'j':
            go(SCR_BOARD);
            break;
        case 'm':
            go(SCR_MARKET);
            break;
        case 'c':
            go(SCR_CREW);
            break;
        case 'h':
            go(SCR_HUB);
            break;
        default:
            break;
        }
    }
}
