/* The card, the crew strip and the orders. See mission_card.h. */
#include "mission_card.h"

#ifdef MIS_ICONS                             /* the C64 has a list instead */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "card.h"
#include "gfx.h"
#include "hub.h"
#include "hub_ui.h"
#include "hud.h"
#include "portrait.h"

/* A chance in a hundred, as large as it matters. */
static void odds(int y, int pct)
{
    static const uint8_t ink[1] = { C_YELLOW };
    char n[8];

    snprintf(n, sizeof n, "%d", pct);
    gfx_text_big(IN_X, y, n, 3, ink, 1);
    gfx_text(IN_X + 24 * (int)strlen(n), y + 16, "%", C_YELLOW);
}

static int foe_icon(const Foe *f)
{
    return mission_boss(f) ? (f->is_tech ? IC_MECH : IC_SKULL)
                           : (f->is_tech ? IC_BOT : IC_GUARD);
}

static const char *short_seat(const Campaign *c, int seat)
{
    return seat == MIS_VIP ? "CAPTIVE" : c->squad[seat].name;
}

static int rig_icon(const MissionUi *u, uint8_t kind)
{
    const char *what = mission_ui_rig_name(u, kind);

    return kind == RIG_POWER ? IC_BOLT : kind == RIG_COOLANT ? IC_CLOUD
         : !strcmp(what, "CAR") ? IC_VAN : IC_DRUM;
}

/* --- the frame ------------------------------------------------------------ */

static int flashing(const MissionUi *u)
{
    return u->sh.ui.alert_ticks && ((u->sh.ui.alert_ticks / 6) & 1);
}

static void top_lines(const MissionUi *u, const Campaign *c)
{
    int hot = c->trace >= 60;

    gfx_rect(0, 0, SCREEN_W, 16, C_BLUE);
    gfx_text(0, 0, u->drill ? "TRAINING"
             : u->view == MV_TALLY ? "THE LEDGER"
             : hub_ui_corp(u->view == MV_HACK && u->pending == DO_COUNT
                           ? c->job.corp : u->m.def.corp_id), C_CYAN);
    if (!u->m.story) {
        ui_text(112, 0, C_LGREEN, "SEC%u", u->m.def.sec_level % 100u);
    } else if (u->m.story >= CAM_ARCS) {
        ui_text(112, 0, C_LGREEN, "END");
    } else {
        ui_text(112, 0, C_LGREEN, "ARC%u", u->m.story);
    }
    ui_text(152, 0, C_WHITE, "DAY%u", c->day);
    ui_text(224, 0, hot ? C_LRED : C_YELLOW, "TRACE");
    hud_bar(267, 1, 22, 6, c->trace, 100, hot ? C_LRED : C_LGREEN);
    ui_text(292, 0, hot ? C_LRED : C_WHITE, "%u%%", c->trace);

    gfx_text(0, 8, "MU", C_WHITE);
    hud_bar(18, 9, 40, 6, u->m.ram, u->m.ram_max, C_CYAN);
    ui_text(60, 8, C_WHITE, "%u/%u", u->m.ram, u->m.ram_max);
    hud_icon(113, 8, IC_BOMB, 1, C_LGREEN);
    ui_text(123, 8, C_LGREEN, "FRAG%u", c->items[ITEM_FRAG] + u->m.frags);
    hud_icon(169, 8, IC_BOLT, 1, C_LGREEN);
    ui_text(178, 8, C_LGREEN, "EMP%u", c->items[ITEM_EMP]);
    if (u->view != MV_MENU || u->m.phase != MIS_COMBAT) {
        return;
    }
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        ui_text(224, 8, C_YELLOW, "TURN %u",
            u->m.turn + (u->m.open || mission_ui_playing(u) ? 0u : 1u));
    } else
#endif
    ui_text(224, 8, u->paused ? C_YELLOW : C_LGREEN,
        u->paused ? "PAUSED" : "RUNNING");
    ui_text(288, 8, C_WHITE, "%s", mission_ui_speed_name(u));
}

/* Which of them the strip has lit: whoever is up, or whose page is open. */
static int lit_slot(const MissionUi *u)
{
    if (u->view != MV_MENU) {
        return u->view == MV_TALLY ? HUD_NO_SLOT : UI_SLOT_DECK;
    }
    if (u->tab == UI_MODE_DOSSIER) {
        return u->slot;
    }
#ifdef MIS_ORDERS
    if (mission_ui_leading(u) && (!mission_ui_playing(u) || u->m.open)) {
        return u->deck ? UI_SLOT_DECK : 1 + u->seat;
    }
#endif
    return HUD_NO_SLOT;
}

void mission_card_frame(const MissionUi *u, const Campaign *c)
{
    unsigned done = 0;

    top_lines(u, c);
    if (flashing(u)) {
        hud_box(PANE_X - 3, PANE_Y - 1, BJ_PANE_W + 5, BJ_PANE_H + 1,
                u->sh.ui.alert_color);
    }
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        done = u->m.acted;
    }
#endif
    ui_strip(c, u->seat_hp, lit_slot(u), done);
    ui_log(u->log[0], sizeof u->log[0], MU_LOG);
}

/* --- the orders ----------------------------------------------------------- */

/* An icon for it, and a word of seven letters at most. */
static int key_look(const MissionUi *u, uint8_t cmd, const char **word)
{
#ifdef MIS_ORDERS
    if (cmd == CMD_DO) {
        *word = u->pick == PICK_SHOT ? "FIRE"
              : u->pick == PICK_MOVE ? "GO" : "THROW";
        return u->pick == PICK_SHOT ? IC_AIM : u->pick == PICK_MOVE ? IC_CHECK
             : u->pick == PICK_EMP ? IC_BOLT : IC_BOMB;
    }
    if (cmd == CMD_OTHER) {
        *word = u->pick == PICK_SHOT ? "NEXT" : u->pick == PICK_FRAG
                                              ? "USE EMP" : "USE FRAG";
        return u->pick == PICK_SHOT ? IC_LOOP
             : u->pick == PICK_FRAG ? IC_BOLT : IC_BOMB;
    }
    if (cmd == CMD_LEAD) {
        *word = u->lead ? "AUTO" : "ORDERS";
        return u->lead ? IC_LOOP : IC_CREW;
    }
#endif
    switch (cmd) {
    case CMD_SHOOT:   *word = "SHOOT";   return IC_GUN;
    case CMD_MOVE:    *word = "MOVE";    return IC_MOVE;
    case CMD_THROW:   *word = "THROW";   return IC_BOMB;
    case CMD_DOWN:    *word = "DUCK";    return IC_ARMOR;
    case CMD_DECIDE:  *word = "DECIDE";  return IC_ASK;
    case CMD_DECK:    *word = "HACK";    return IC_DECK;
    case CMD_MORE:    *word = "MORE";    return IC_DOTS;
    case CMD_MAP:     *word = "MAP";     return IC_MAP;
    case CMD_CREW:    *word = "CREW";    return IC_RUNNER;
    case CMD_BACK:    *word = "BACK";    return IC_BACK;
    case CMD_SKIP:    *word = "SKIP";    return IC_SKIP;
    case CMD_SPEED:   *word = "SPEED";   return IC_CLOCK;
    case CMD_RUN:     *word = u->paused ? "RUN" : "PAUSE";
                      return u->paused ? IC_PLAY : IC_PAUSE;
    case CMD_NEXT:    *word = "GO ON";   return IC_MOVE;
    case CMD_CRACK:   *word = "SAFE";    return IC_VAULT;
    case CMD_SETTLE:  *word = "SETTLE";  return IC_CASH;
    case CMD_DUEL:    *word = "FIGHT";   return IC_CONSOLE;
    case CMD_NOTE:    *word = "NO HACK"; return IC_CROSS;
    case DO_IFF:      *word = "TURN IT"; return IC_FLIP;
    case DO_OPTIC:    *word = "BLIND";   return IC_EYE;
    case DO_SERVO:    *word = "FREEZE";  return IC_LOCK;
    case DO_PAYLOAD:  *word = "PAYLOAD"; return IC_STAR;
    case DO_BATTERY:  *word = "RAM";     return IC_CHIP;
    case DO_JAMMER:   *word = "JAMMER";  return IC_DISH;
    case DO_SPIKE:    *word = "SPIKE";   return IC_BOLT;
    case DO_ABORT:    *word = "LEAVE";   return IC_VAN;
    default:          *word = "";        return IC_DOTS;
    }
}

void mission_card_keys(MissionUi *u)
{
    int step, n = mission_ui_keys(u, &step), i;

    for (i = 0; i < n; ++i) {
        int at = u->scroll + i, on = at == u->cursor;
        int x = PANE_X + i * step, y = PANE_Y + MU_KEYS_Y, w = step - 2;
        uint8_t cmd = u->cmd[at], dim = u->dim[at];
        const char *word;
        int icon = key_look(u, cmd, &word);
        int ink = dim ? C_DGREY : cmd == DO_ABORT ? C_LRED : C_WHITE;
        int edge = dim ? C_DGREY : cmd == DO_ABORT ? C_RED : C_LBLUE;

        if (on) {
            gfx_rect(x, y, w, MU_KEYS_TALL, dim ? C_MGREY : C_YELLOW);
            ink = C_BLACK;
        } else {
            hud_box(x, y, w, MU_KEYS_TALL, edge);
        }
        hud_icon(x + (w - 16) / 2, y + 4, icon, 2, ink);
        ui_tiny(x + (w + 1 - ui_tiny_wide(word, 9)) / 2, y + 23,
             on ? C_BLACK : dim ? C_DGREY : C_CYAN, "%s", word);
        if (cmd == u->order && cmd != DO_WATCH && cmd < DO_COUNT) {
            hud_icon(x + w - 9, y + 2, IC_CHECK, 1, on ? C_BLACK : C_LGREEN);
        }
    }
    if (u->scroll) {                         /* there are more that way */
        gfx_text(PANE_X - 8, PANE_Y + MU_KEYS_Y + 11, "<", C_YELLOW);
    }
    if (u->scroll + n < u->count) {
        gfx_text(PANE_X + BJ_PANE_W - 6, PANE_Y + MU_KEYS_Y + 11, ">",
                 C_YELLOW);
    }
    if (u->count) {
        gfx_text(PANE_X, PANE_Y + MU_HINT_Y, u->label[u->cursor],
                 u->confirm ? C_LRED : u->dim[u->cursor] ? C_MGREY : C_WHITE);
    }
}

/* --- the card ------------------------------------------------------------- */

/* One of the crew at its head. */
static void head_seat(const MissionUi *u, const Campaign *c, int seat)
{
    const SquadMember *s = &c->squad[seat];
    int hp = u->seat_hp[seat], max = campaign_max_hp(s->level);

    portrait_draw(IN_X, CARD_Y + 5, s->name, FACE_MERC, 1,
                  hp ? C_LGREEN : C_RED,
                  campaign_cyber(c, s->name, s->level));
    ui_name(SIDE_X, CARD_Y + 5, SIDE_W, C_WHITE, s->name);
#ifdef MIS_ORDERS
    if (u->m.fogged & (1u << seat)) {
        ui_tiny(SIDE_X, CARD_Y + 15, C_YELLOW, "CAN'T SEE");
    } else
#endif
    ui_tiny(SIDE_X, CARD_Y + 15, C_CYAN, "%s",
         hub_specialty_name(campaign_specialty(s->name)));
    hud_bar(SIDE_X, CARD_Y + 23, SIDE_W, 5, hp, max,
            hud_health_color(hp, max));
    ui_tiny(SIDE_X, CARD_Y + 31, C_LGREY, "HP %d OF %d", hp, max);
    ui_rule(BODY_Y - 4);
}

static void head_icon(int icon, int color, const char *who)
{
    gfx_rect(IN_X, CARD_Y + 5, 34, 34, C_BLACK);
    hud_box(IN_X, CARD_Y + 5, 34, 34, C_LBLUE);
    hud_portrait(IN_X - 1, CARD_Y + 4, icon, color);
    ui_name(SIDE_X, CARD_Y + 5, SIDE_W, C_WHITE, who);
    ui_rule(BODY_Y - 4);
}

static void head_target(const MissionUi *u)
{
    const Mission *m = &u->m;
    const Foe *f;

    if (u->target >= MIS_FOES) {
        head_icon(IC_TURRET, m->turret_ours ? C_LGREEN : C_ORANGE, "TURRET");
        ui_tiny(SIDE_X, CARD_Y + 15, C_CYAN, m->turret_ours ? "OURS FOR NOW"
             : m->turret_stun ? "FROZEN" : "DEFENSE");
        hud_bar(SIDE_X, CARD_Y + 23, SIDE_W, 5, u->turret_hp, m->turret_max,
                C_ORANGE);
        ui_tiny(SIDE_X, CARD_Y + 31, C_LGREY, "HP %u OF %u", u->turret_hp,
             m->turret_max);
        return;
    }
    f = &m->foe[u->target];
    head_icon(foe_icon(f), mission_foe_color(f), u->names[u->target]);
    ui_tiny(SIDE_X, CARD_Y + 15, f->frozen || f->blinded ? C_YELLOW : C_CYAN,
         f->frozen ? "FROZEN" : f->blinded ? "BLINDED"
         : f->is_tech ? "MACHINE" : "HUMAN");
    hud_bar(SIDE_X, CARD_Y + 23, SIDE_W, 5, u->foe_hp[u->target], f->max_hp,
            C_LRED);
    ui_tiny(SIDE_X, CARD_Y + 31, C_LGREY, "HP %u OF %u", u->foe_hp[u->target],
         f->max_hp);
}

/* An icon, what it is, and up to three lines about it. */
static void body_note(int icon, int color, const char *title, const char *a,
                      const char *b, const char *d)
{
    hud_icon(IN_X, BODY_Y, icon, 2, color);
    ui_name(IN_X + 21, BODY_Y + 4, IN_W - 21, C_YELLOW, title);
    ui_tiny(IN_X, BODY_Y + 23, C_WHITE, "%s", a);
    ui_tiny(IN_X, BODY_Y + 32, C_WHITE, "%s", b ? b : "");
    ui_tiny(IN_X, BODY_Y + 41, C_WHITE, "%s", d ? d : "");
}

/* The job itself, for when nobody in particular is being looked at. */
static void card_job(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    int i, y = CARD_Y + 5;

    if (u->drill) {
        gfx_text(IN_X, y, "TRAINING", C_YELLOW);
        ui_tiny(IN_X, y + 14, C_WHITE, "NOTHING HERE COUNTS.");
        return;
    }
    ui_name(IN_X, y, IN_W, C_YELLOW, hub_ui_corp(m->def.corp_id));
    ui_tiny(IN_X, y + 11, C_CYAN, "%s", m->story ? "A STORY JOB"
         : hub_ui_objective(m->def.objective_type));
    ui_tiny(IN_X, y + 22, C_LGREY, "SECURITY");
    ui_pips(IN_X, y + 29, m->def.sec_level, 10, 9, C_YELLOW);
    ui_tiny(IN_X, y + 41, C_LGREY, "ROOM");
    for (i = 0; i < m->def.room_count; ++i) {
        int done = i < m->room || (i == m->room && (m->phase == MIS_CLEARED ||
                                                    m->phase == MIS_WON));

        gfx_rect(IN_X + 22 + i * 14, y + 39, 12, 9, done ? C_LGREEN
                 : i == m->room ? C_YELLOW : C_DGREY);
        ui_tiny(IN_X + 27 + i * 14, y + 41, C_BLACK, "%d", i + 1);
    }
    ui_rule(y + 53);
    if (m->phase == MIS_WON || u->view == MV_TALLY) {
        gfx_text(IN_X, y + 66, m->phase == MIS_WON ? "JOB DONE" : "JOB LOST",
                 m->phase == MIS_WON ? C_LGREEN : C_LRED);
        return;
    }
    ui_tiny(IN_X, y + 59, C_LGREY, "HACKS LAND");
    ui_text(IN_X + 52, y + 57, C_LGREEN, "%u%%", mission_hack_odds(m, c));
    ui_tiny(IN_X, y + 70, C_LGREY, "BACKDOOR");
    ui_text(IN_X + 52, y + 68, C_LGREEN, "+%u", m->scout_bonus);
    if (m->payload) {
        ui_tiny(IN_X, y + 82, C_CYAN, "%s", hub_payload_name(m->payload));
    }
}

/* Whose round was whose. */
static void score(const MissionUi *u, int y)
{
    int i;

    for (i = 0; i < 2; ++i) {
        ui_name(IN_X, y + i * 14, 48, i ? C_LRED : C_LGREEN,
                i ? "SYS-OP" : "YOU");
        ui_pips(IN_X + 55, y + 1 + i * 14, i ? u->m.rounds_lost
                                             : u->m.rounds_won,
                MIS_ROUNDS, 14, i ? C_LRED : C_LGREEN);
    }
}

/* The netrunner, beaten, and the job with them. */
static void card_beaten(const MissionUi *u, const Campaign *c)
{
    portrait_draw(IN_X, CARD_Y + 5, c->netrunner.handle, FACE_RUNNER, 1,
                  C_LRED, 0);
    ui_name(SIDE_X, CARD_Y + 5, SIDE_W, C_WHITE, c->netrunner.handle);
    ui_tiny(SIDE_X, CARD_Y + 15, C_LRED, "BEATEN BY");
    ui_tiny(SIDE_X, CARD_Y + 23, C_LRED, "%s",
            DUEL_NAME[(u->m.sysop + DS_COUNT - 1u) % DS_COUNT]);
    ui_rule(BODY_Y - 4);
    score(u, BODY_Y + 3);
    ui_tiny(IN_X, BODY_Y + 34, C_WHITE, "NO SYSTEM, NO JOB.");
    ui_tiny(IN_X, BODY_Y + 43, C_LRED, "JOB LOST");
}

/* The netrunner at the deck, in the dash or against the Sys-Op. */
static void card_runner(const MissionUi *u, const Campaign *c)
{
    portrait_draw(IN_X, CARD_Y + 5, c->netrunner.handle, FACE_RUNNER, 1,
                  C_LBLUE, 0);
    ui_name(SIDE_X, CARD_Y + 5, SIDE_W, C_WHITE, c->netrunner.handle);
    ui_tiny(SIDE_X, CARD_Y + 15, C_CYAN, "NETRUNNER");
    ui_tiny(SIDE_X, CARD_Y + 23, C_LGREY, "LEVEL %u", c->netrunner.level);
    ui_tiny(SIDE_X, CARD_Y + 31, C_LGREY, "DECK T%u CPU %u",
         campaign_deck_tier(c), campaign_deck_cpu(c));
    ui_rule(BODY_Y - 4);
    if (u->view != MV_DUEL) {
        int dash = u->pending == DO_COUNT;

        ui_tiny(IN_X, BODY_Y + 3, C_WHITE, dash ? "THE FURTHER YOU GET,"
                                             : "AT THE CONSOLE");
        ui_tiny(IN_X, BODY_Y + 12, C_WHITE, dash ? "THE MORE YOU LEARN." : "");
        return;
    }
    ui_tiny(IN_X, BODY_Y + 3, C_LGREY, "ROUNDS WON");
    score(u, BODY_Y + 15);
}

/* What a quick-hack on this target would cost, and its chances. */
static void body_hack(const MissionUi *u, const Campaign *c, uint8_t action)
{
    const Mission *m = &u->m;
    int cost = mission_cost(m, action);
    int turns = mission_hack_time(m, action, u->target);
    int full = m->up[0].action && m->up[MIS_UPLOADS - 1].action;

    ui_name(IN_X, BODY_Y - 1, IN_W, C_CYAN, mission_ui_hack_name(action));
    odds(BODY_Y + 9, mission_hack_odds(m, c));
    ui_text(BY_X, BODY_Y + 11, cost > m->ram ? C_LRED : C_WHITE, "%dMU", cost);
    ui_tiny(BY_X, BODY_Y + 25, C_LGREY, "%d TURN%s", turns,
            turns > 1 ? "S" : "");
    ui_tiny(IN_X, BODY_Y + 36, full ? C_LRED : C_WHITE, "%s",
         full ? "NO THREAD FREE" : action == DO_IFF
         ? "FIRES FOR THE CREW" : action == DO_OPTIC
         ? "CAN'T SEE TO AIM" : "CAN'T MOVE OR FIRE");
    hud_bar(IN_X, BODY_Y + 45, IN_W, 6, m->ram, m->ram_max, C_CYAN);
    if (cost <= m->ram && m->ram_max) {      /* what it would eat of it */
        gfx_rect(IN_X + IN_W * (m->ram - cost) / m->ram_max, BODY_Y + 45,
                 IN_W * cost / m->ram_max, 6, C_LRED);
    }
}

/* What the netrunner is looking at, with the clock or at the deck. */
static void card_target(const MissionUi *u, const Campaign *c)
{
    const Foe *f = u->target < MIS_FOES ? &u->m.foe[u->target] : 0;
    int i;

    if (u->target > MIS_TGT_TURRET) {
        card_job(u, c);
        return;
    }
    head_target(u);
    if (u->chosen >= DO_IFF && u->chosen <= DO_SERVO) {
        body_hack(u, c, u->chosen);
        return;
    }
    if (f) {
        static const char *const what[3] = { "ATTACK", "DAMAGE", "ARMOR" };
        static const uint8_t mark[3] = { IC_AIM, IC_GUN, IC_ARMOR };
        int v[3];

        v[0] = f->atk;
        v[1] = f->dmg;
        v[2] = f->armor;
        for (i = 0; i < 3; ++i) {
            hud_icon(IN_X, BODY_Y + i * 10, mark[i], 1, C_LGREY);
            ui_tiny(IN_X + 13, BODY_Y + 2 + i * 10, C_LGREY, "%s", what[i]);
            ui_text(IN_X + 52, BODY_Y + i * 10, C_WHITE, "%d", v[i]);
        }
    } else {
        ui_tiny(IN_X, BODY_Y + 4, C_WHITE, "FIRES ON THE CREW");
        ui_tiny(IN_X, BODY_Y + 13, C_WHITE, "EVERY TURN");
    }
    for (i = 0; i < u->count; ++i) {
        if (u->cmd[i] >= DO_IFF && u->cmd[i] <= DO_SERVO) {
            ui_tiny(IN_X, BODY_Y + 35, C_LGREY, "HACK WITH");
            ui_tiny(IN_X, BODY_Y + 43, u->dim[i] ? C_MGREY : C_LGREEN, "%s",
                 mission_ui_hack_name(u->cmd[i]));
            break;
        }
        if (u->cmd[i] == CMD_NOTE) {
            ui_tiny(IN_X, BODY_Y + 38, C_YELLOW, "%s", u->label[i]);
            break;
        }
    }
}

#ifdef MIS_ORDERS
/* How many of them can see somebody there, and how many are kept off by
 * something in between. */
static int seen_from(const Mission *m, uint8_t cell, int *safe)
{
    int i, seen = 0;

    *safe = 0;
    for (i = 0; i < MIS_FOES; ++i) {
        if (m->foe[i].hp && field_sees(m->ground, cell,
                                       m->at[MIS_BODY_FOE + i])) {
            ++seen;
            *safe += field_cover(m->ground, cell,
                                 m->at[MIS_BODY_FOE + i]) != FIELD_NONE;
        }
    }
    return seen;
}

/* What standing there is, or would be, like. */
static void body_ground(const MissionUi *u, uint8_t cell)
{
    const Mission *m = &u->m;
    int i, safe, seen = seen_from(m, cell, &safe), y = BODY_Y + 20;

    ui_tiny(IN_X, BODY_Y, C_LGREY, cell == m->at[u->seat] ? "WHERE THEY ARE NOW"
                                                       : "OVER THERE");
    gfx_text(IN_X, BODY_Y + 8, !seen ? "UNSEEN" : safe == seen ? "GOOD COVER"
             : safe ? "SOME COVER" : "IN THE OPEN",
             safe == seen ? C_LGREEN : safe ? C_YELLOW : C_LRED);
    if (!seen) {
        ui_tiny(IN_X, y, C_WHITE, "NOBODY TO SHOOT AT,");
        ui_tiny(IN_X, y + 8, C_WHITE, "AND NOBODY WHO CAN.");
    } else {
        for (i = 0; i < seen && i < 7; ++i) {    /* a guard, or a shield */
            hud_icon(IN_X + i * 13, y, i < safe ? IC_ARMOR : IC_GUARD, 1,
                     i < safe ? C_LGREEN : C_LRED);
        }
        ui_tiny(IN_X, y + 11, C_WHITE, safe ? "SEEN BY %d, COVER: %d"
                                         : "SEEN BY %d, NO COVER", seen, safe);
    }
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (m->ground[i] >= CELL_RIG && RIG_KIND(m->ground[i]) == RIG_FUEL &&
            field_dist((uint8_t)i, cell) <= MIS_BLAST) {
            gfx_rect(IN_X - 1, y + 22, IN_W + 2, 10, C_RED);
            ui_tiny(IN_X + 1, y + 24, C_YELLOW, "%s CAN BLOW!",
                 mission_ui_rig_name(u, RIG_FUEL));
            break;
        }
    }
}

/* Everybody a blast would catch: theirs, then a warning about ours. */
static void caught_lines(const MissionUi *u, const Campaign *c, int y)
{
    const Mission *m = &u->m;
    int i, n = 0, own = MIS_NONE, ours = 0;
    char s[UI_COLS + 1];

    for (i = 0; i < MIS_BODY_FOE; ++i) {
        if (u->hurt & (1u << i)) {
            own = i;
            ++ours;
        }
    }
    for (i = MIS_BODY_FOE; i <= MIS_BODIES; ++i) {
        if (u->hurt & (1u << i)) {
            const Foe *f = i < MIS_BODIES ? &m->foe[i - MIS_BODY_FOE] : 0;

            hud_icon(IN_X + 37 + n * 9, y, f ? foe_icon(f) : IC_TURRET, 1,
                     f ? mission_foe_color(f) : C_ORANGE);
            ++n;
        }
    }
    ui_tiny(IN_X, y + 2, n ? C_YELLOW : C_LGREY,
         n ? "CATCHES" : "CATCHES NONE OF THEM");
    if (ours) {
        gfx_rect(IN_X - 1, y + 9, IN_W + 2, 10, u->sh.clock / 8 & 1 ? C_RED
                                                                   : C_LRED);
        if (ours > 1) {
            snprintf(s, sizeof s, "HITS %d OURS", ours);
        } else {
            snprintf(s, sizeof s, "HITS %s", short_seat(c, own));
        }
        ui_name(IN_X, y + 10, IN_W + 1, C_WHITE, s);
    } else {
        ui_tiny(IN_X, y + 12, C_LGREEN, "NONE OF OURS");
    }
}

/* What a shot would do. */
static void body_shot(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    uint8_t dmg, pct = mission_shot(m, c, u->seat, u->target, &dmg);
    const Foe *f = u->target < MIS_FOES ? &m->foe[u->target] : 0;

    odds(BODY_Y + 9, pct);
    if (u->target >= MIS_TGT_RIG) {
        uint8_t kind = RIG_KIND(m->ground[u->target - MIS_TGT_RIG]);

        hud_icon(IN_X, BODY_Y - 1, rig_icon(u, kind), 1, C_ORANGE);
        gfx_text(IN_X + 12, BODY_Y - 1, mission_ui_rig_name(u, kind),
                 C_ORANGE);
        ui_tiny(BY_X, BODY_Y + 13, C_WHITE, kind == RIG_FUEL ? "BLAST"
             : kind == RIG_POWER ? "FREEZE" : "BLIND");
        if (kind == RIG_FUEL) {
            ui_text(BY_X, BODY_Y + 21, C_WHITE, "-%u", MIS_RIG_DMG);
        } else {
            ui_tiny(BY_X, BODY_Y + 21, C_WHITE, "2 TURNS");
        }
        caught_lines(u, c, BODY_Y + 34);
    } else {
        int hp = f ? f->hp : m->turret_hp, max = f ? f->max_hp : m->turret_max;
        int left = hp > dmg ? hp - dmg : 0, y = BODY_Y;

        hud_icon(IN_X, y - 1, f ? foe_icon(f) : IC_TURRET, 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_name(IN_X + 12, y - 1, IN_W - 12, C_WHITE,
             f ? u->names[u->target] : "TURRET");
        ui_text(BY_X, y + 11, left ? C_WHITE : C_LGREEN, "-%u", dmg);
        ui_tiny(BY_X, y + 22, left ? C_LGREY : C_LGREEN,
             left ? "IF HIT" : "KILLS");
        hud_bar(IN_X, y + 36, IN_W, 7, hp, max, C_YELLOW);
        if (left && max) {                   /* what would be left of it */
            gfx_rect(IN_X, y + 36, IN_W * left / max, 7, C_LRED);
        }
        ui_tiny(IN_X, y + 47, C_LGREY, "HP %d/%d", hp, max);
        if (f && field_cover(m->ground, m->at[MIS_BODY_FOE + u->target],
                             m->at[u->seat]) != FIELD_NONE) {
            hud_icon(IN_X + 45, y + 45, IC_ARMOR, 1, C_YELLOW);
            ui_tiny(IN_X + 56, y + 47, C_YELLOW, "IN COVER");
        }
    }
}

static void body_throw(const MissionUi *u, const Campaign *c)
{
    int emp = u->pick == PICK_EMP;

    hud_icon(IN_X, BODY_Y, emp ? IC_BOLT : IC_BOMB, 2,
             emp ? C_CYAN : C_ORANGE);
    ui_text(IN_X + 21, BODY_Y, emp ? C_CYAN : C_ORANGE, emp ? "EMP -%u"
        : "FRAG -%u", emp ? MIS_EMP_DMG : MIS_THROW_DMG);
    ui_tiny(IN_X + 21, BODY_Y + 10, C_LGREY, emp ? "MACHINES ONLY"
                                              : "ALL LIT UP");
    if (emp) {
        ui_tiny(IN_X, BODY_Y + 21, C_LGREY, "FREEZES THEM TOO");
    }
    caught_lines(u, c, BODY_Y + 33);
}

/* Everything the seat up could shoot at from there, and the odds. */
static void body_sights(const MissionUi *u, const Campaign *c)
{
    int i, n = 0, y = BODY_Y;
    uint8_t dmg;

    for (i = 0; i < MIS_TARGETS; ++i) {
        const Foe *f = i < MIS_FOES ? &u->m.foe[i] : 0;
        uint8_t kind = 0;

        if (!mission_ui_can_hit(u, c, (uint8_t)i)) {
            continue;
        }
        if (++n > 6) {
            continue;
        }
        if (i >= MIS_TGT_RIG) {
            kind = RIG_KIND(u->m.ground[i - MIS_TGT_RIG]);
        }
        hud_icon(IN_X, y, f ? foe_icon(f) : i < MIS_TGT_RIG ? IC_TURRET
                            : rig_icon(u, kind), 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_tiny(IN_X + 12, y + 2, C_WHITE, "%.12s", f ? u->names[i]
             : i < MIS_TGT_RIG ? "TURRET" : mission_ui_rig_name(u, kind));
        ui_text(IN_X + IN_W - 23, y, C_YELLOW, "%2u%%",
            mission_shot(&u->m, c, u->seat, (uint8_t)i, &dmg));
        y += n < 6 ? 9 : 0;
    }
    if (n > 6) {                             /* the last line gives way */
        gfx_rect(IN_X, y, IN_W, 8, C_BLUE);
        ui_tiny(IN_X + 12, y + 2, C_LGREY, "AND %d MORE", n - 5);
    }
    if (!n) {
        body_note(IC_GUN, C_MGREY, "NO SHOT", "NOBODY IN SIGHT FROM",
                  "HERE. MOVE FIRST.", 0);
    }
}

/* Who is left, and how they are, as the cam has seen it. */
static void foe_bars(const MissionUi *u, int y, int step)
{
    int i;

    for (i = 0; i <= MIS_FOES; ++i) {
        const Foe *f = i < MIS_FOES ? &u->m.foe[i] : 0;
        int hp = f ? (f->max_hp ? u->foe_hp[i] : 0) : u->turret_hp;

        if (!hp) {
            continue;
        }
        hud_icon(IN_X, y, f ? foe_icon(f) : IC_TURRET, 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_tiny(IN_X + 12, y, C_WHITE, "%s", f ? u->names[i] : "TURRET");
        hud_bar(IN_X + 12, y + 6, IN_W - 12, 3, hp,
                f ? f->max_hp : u->m.turret_max, f ? C_LRED : C_ORANGE);
        y += step;
    }
}

/* Whoever is up, and what the icon under the cursor would have them do. */
static void card_seat(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;

    head_seat(u, c, u->seat);
    if (u->pick == PICK_SHOT) {
        body_shot(u, c);
        return;
    }
    if (u->pick == PICK_MOVE) {
        body_ground(u, u->spot);
        return;
    }
    if (u->pick) {
        body_throw(u, c);
        return;
    }
    if (mission_ui_playing(u)) {
        foe_bars(u, BODY_Y, 11);
        return;
    }
    switch (u->chosen) {
    case CMD_SHOOT:
        body_sights(u, c);
        break;
    case CMD_MOVE:
        body_ground(u, m->at[u->seat]);
        break;
    case CMD_THROW:
        hud_icon(IN_X, BODY_Y, IC_BOMB, 2, C_ORANGE);
        ui_text(IN_X + 21, BODY_Y, C_WHITE, "%u FRAG",
            mission_throws(m, c, u->seat, ORD_FRAG));
        ui_tiny(IN_X + 21, BODY_Y + 10, C_LGREY, "%u TO EVERYONE",
             MIS_THROW_DMG);
        hud_icon(IN_X, BODY_Y + 24, IC_BOLT, 2, C_CYAN);
        ui_text(IN_X + 21, BODY_Y + 24, C_WHITE, "%u EMP",
            mission_throws(m, c, u->seat, ORD_EMP));
        ui_tiny(IN_X + 21, BODY_Y + 34, C_LGREY, "%u TO MACHINES",
             MIS_EMP_DMG);
        break;
    case CMD_DOWN:
        body_note(IC_ARMOR, C_LGREEN, "KEEP DOWN", "HARDER TO HIT UNTIL",
                  "THEIR NEXT TURN.", "THEY WON'T SHOOT.");
        break;
    case CMD_DECIDE:
        body_note(IC_ASK, C_WHITE, "THEIR CALL", "THEY MOVE AND SHOOT",
                  "AS THEY SEE FIT.", 0);
        break;
    case CMD_DECK:
        body_note(IC_DECK, C_CYAN, "YOUR DECK", "BLIND GUARDS, FREEZE",
                  "MACHINES, TURN THEIR", "TURRET. COSTS NO TURN.");
        break;
    case CMD_LEAD:
        body_note(IC_LOOP, C_WHITE, "AUTO", "THE CREW FIGHTS ON", "ITS OWN.",
                  "O BRINGS IT BACK.");
        break;
    case CMD_SPEED:
        body_note(IC_CLOCK, C_WHITE, "SPEED", "HOW FAST IT IS ALL",
                  "ACTED OUT.", 0);
        break;
    case DO_ABORT:
        body_note(IC_VAN, C_LRED, "LEAVE", "EVERYBODY OUT, AND",
                  "THE JOB IS LOST.", 0);
        break;
    default:
        body_note(IC_DOTS, C_WHITE, "MORE", "THE MAP, THE CREW,", "THE CLOCK, AUTO AND",
                  "THE WAY OUT.");
        break;
    }
}
#endif

void mission_card_draw(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    int edge = flashing(u) ? u->sh.ui.alert_color : C_LBLUE;

#ifdef MIS_ORDERS
    if (u->pick && !mission_ui_playing(u) && !flashing(u)) {
        edge = C_YELLOW;
    }
#endif
    ui_card(edge);
    if (u->view == MV_HACK || u->view == MV_DUEL) {
        card_runner(u, c);
    } else if (u->view == MV_TALLY || u->tab != UI_MODE_CAM ||
               m->phase != MIS_COMBAT || mission_duel_due(m)) {
        if (u->chosen == CMD_CRACK && m->phase != MIS_COMBAT &&
            u->view != MV_TALLY && u->tab == UI_MODE_CAM) {
            head_icon(IC_VAULT, C_YELLOW, "SAFE");
            ui_tiny(SIDE_X, CARD_Y + 15, C_CYAN, "ONE TRY");
            odds(BODY_Y + 3, u->safe_odds);
            ui_text(BY_X, BODY_Y + 5, C_WHITE, "%uMU", mission_crack_cost(m));
            ui_tiny(BY_X, BODY_Y + 19, C_LGREY, "OF %u", m->ram);
        } else if (mission_locked_out(m)) {
            card_beaten(u, c);
        } else {
            card_job(u, c);
        }
#ifdef MIS_ORDERS
    } else if (mission_ui_leading(u) && mission_ui_playing(u) && !m->open) {
        gfx_text(IN_X, CARD_Y + 6, "THEIR TURN", C_LRED);
        ui_rule(CARD_Y + 17);
        foe_bars(u, CARD_Y + 24, 15);
    } else if (mission_ui_leading(u) && (!u->deck || mission_ui_playing(u))) {
        card_seat(u, c);
#endif
    } else {
        card_target(u, c);
    }
}

#endif
