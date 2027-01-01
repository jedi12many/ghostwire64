/* The card, the crew strip and the orders. See mission_card.h. */
#include "mission_card.h"

#ifdef MIS_ICONS                             /* a list instead */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "card.h"
#include "gfx.h"
#include "hub.h"
#include "hub_tiles.h"
#include "hud.h"
#include "portrait.h"
#ifdef GW_C64
#include "shell64.h"
#endif

/* The four lines beside a face. */
#define HEAD_1 (CARD_Y + AT(5, 0))
#define HEAD_2 (CARD_Y + AT(15, 9))
#define HEAD_3 (CARD_Y + AT(23, 17))
#define HEAD_4 (CARD_Y + AT(31, 25))

/* A chance in a hundred, as large as it matters. */
static void odds(int y, int pct)
{
    static const uint8_t ink[1] = { C_YELLOW };
    char n[8];

#ifdef GW_C64
    y = y + 3 & ~7;
#endif
    snprintf(n, sizeof n, "%d", pct);
    gfx_text_big(IN_X, y, n, 3, ink, 1);
    ui_word(IN_X + 24 * (int)strlen(n), y + 16, "%", C_YELLOW);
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

#ifdef MIS_GHOSTS
/* What is being told is between the ghosts, and not somebody's turn. */
static int ghostly(const MissionUi *u)
{
    const MisEvent *e = &u->m.event[0];

    return u->m.events && mission_ui_playing(u) && !u->m.open &&
           (e->type == EV_ROUND || e->type == EV_REFUSE ||
            ((e->type == EV_GHOST || e->type == EV_DRIFT) &&
             e->a == GHOST_YOU));
}
#else
#define ghostly(u) 0
#endif

static void top_lines(const MissionUi *u, const Campaign *c)
{
    int hot = c->trace >= 60;

    gfx_rect(0, 0, SCREEN_W, 16, C_BLUE);
    ui_word(0, 0, u->drill ? "TRAINING"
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
    ui_text(AT(292, 288), 0, hot ? C_LRED : C_WHITE, "%u%%", c->trace);
    ui_word(0, 8, "MU", C_WHITE);
#ifdef GW_C64
    ui_bar(265, 1, 22, c->trace, 100, hot ? C_LRED : C_LGREEN);
    ui_bar(17, 9, 38, u->m.ram, u->m.ram_max, C_CYAN);
#else
    hud_bar(267, 1, 22, 6, c->trace, 100, hot ? C_LRED : C_LGREEN);
    hud_bar(18, 9, 40, 6, u->m.ram, u->m.ram_max, C_CYAN);
#endif
    ui_text(60, 8, C_WHITE, "%u/%u", u->m.ram, u->m.ram_max);
    ui_icon(113, 8, IC_BOMB, 1, C_LGREEN);
    ui_text(123, 8, C_LGREEN, "FRAG%u", c->items[ITEM_FRAG] + u->m.frags);
    ui_icon(169, 8, IC_BOLT, 1, C_LGREEN);
    ui_text(178, 8, C_LGREEN, "EMP%u", c->items[ITEM_EMP]);
    if (u->view != MV_MENU || u->m.phase != MIS_COMBAT) {
        return;
    }
#ifdef MIS_GHOSTS
    if (mission_dared(&u->m) && u->shown >= u->m.events) {
        ui_text(224, 8, C_YELLOW, "DUEL?");
    } else
#endif
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        ui_text(224, 8, C_YELLOW, "TURN %u",
            u->m.turn + (u->m.open || (mission_ui_playing(u) && !ghostly(u))
                             ? 0u : 1u));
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

/* Each part again only when what it shows has changed. sum is of c. */
void mission_card_frame(const MissionUi *u, const Campaign *c,
                        const uint8_t sum[4])
{
    unsigned done = 0;
    int lit = lit_slot(u);

    gfx_mix(sum, 4);
    gfx_mix(&u->view, sizeof u->view);
    gfx_mix(&u->pending, sizeof u->pending);
    gfx_mix(&u->m.story, sizeof u->m.story);
    gfx_mix(&u->m.def, sizeof u->m.def);
    gfx_mix(&u->m.ram, sizeof u->m.ram);
    gfx_mix(&u->m.ram_max, sizeof u->m.ram_max);
    gfx_mix(&u->m.frags, sizeof u->m.frags);
    gfx_mix(&u->m.phase, sizeof u->m.phase);
    gfx_mix(&u->m.turn, sizeof u->m.turn);
    gfx_mix(&u->paused, sizeof u->paused);
    gfx_mix(&u->speed, sizeof u->speed);
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        uint8_t busy = (uint8_t)(1 + (u->m.open || mission_ui_playing(u)));

        gfx_mix(&busy, sizeof busy);
        done = u->m.acted;
    }
#endif
    if (gfx_panel(PN_TOP)) {
        top_lines(u, c);
    }
#ifndef GW_C64                               /* there the card's edge does */
    if (flashing(u)) {
        hud_box(PANE_X - 3, PANE_Y - 1, BJ_PANE_W + 5, BJ_PANE_H + 1,
                u->sh.ui.alert_color);
    }
#endif
    gfx_mix(sum, 4);
    gfx_mix(u->seat_hp, sizeof u->seat_hp);
    gfx_mix(&lit, sizeof lit);
    gfx_mix(&done, sizeof done);
    if (gfx_panel(PN_BOTTOM)) {
        if (u->drill) {
            tiles_kit(c);
        } else {
            ui_strip(c, u->seat_hp, lit, done);
        }
    }
    gfx_mix(u->log, sizeof u->log);
    if (gfx_panel(PN_LOG)) {
        ui_log(u->log[0], sizeof u->log[0], MU_LOG);
    }
}

/* --- the orders ----------------------------------------------------------- */

/* A word for it, of seven letters at most, and an icon. */
static const char *key_look(const MissionUi *u, uint8_t cmd, int *icon)
{
#ifdef MIS_ORDERS
    if (cmd == CMD_DO) {
        *icon = u->pick == PICK_SHOT ? IC_AIM : u->pick == PICK_MOVE ? IC_CHECK
             : u->pick == PICK_EMP ? IC_BOLT : IC_BOMB;
#ifdef MIS_GHOSTS
        if (u->pick == PICK_GHOST) {
            *icon = IC_CHECK;
            return "GO";
        }
#endif
        return u->pick == PICK_SHOT ? "FIRE"
              : u->pick == PICK_MOVE ? "GO" : "THROW";
    }
    if (cmd == CMD_OTHER) {
        *icon = u->pick == PICK_SHOT ? IC_LOOP
             : u->pick == PICK_FRAG ? IC_BOLT : IC_BOMB;
        return u->pick == PICK_SHOT ? "NEXT" : u->pick == PICK_FRAG
                                              ? "USE EMP" : "USE FRAG";
    }
    if (cmd == CMD_LEAD) {
        *icon = u->lead ? IC_LOOP : IC_CREW;
        return u->lead ? "AUTO" : "ORDERS";
    }
#endif
#ifdef MIS_GHOSTS
    if (cmd == CMD_DECK && u->m.sysop) {
        *icon = IC_DECK;
        return "GHOST";
    }
#endif
    switch (cmd) {
#ifdef MIS_GHOSTS
    case DO_JOLT:     *icon = IC_BOLT;     return "JOLT";
    case DO_SNARE:    *icon = IC_LOCK;     return "SNARE";
    case DO_SHOVE:    *icon = IC_SKIP;     return "SHOVE";
    case DO_DUEL:     *icon = IC_CONSOLE;  return "DUEL";
#ifdef MIS_POD
    case DO_MELT:  *icon = IC_DRUM;     return "MELT";
    case DO_COUNTER:
        *icon = OP_GEAR[mission_gear_up(&u->m)].icon;
        return OP_GEAR[mission_gear_up(&u->m)].verb;
#endif
    case CMD_HAUNT:   *icon = IC_MOVE;     return "MOVE";
    case CMD_WAIT:    *icon = IC_CLOCK;    return "WAIT";
    case CMD_ACCEPT:  *icon = IC_CONSOLE;  return "DUEL";
    case CMD_REFUSE:  *icon = IC_CROSS;    return "REFUSE";
#endif
    case CMD_SHOOT:   *icon = IC_GUN;      return "SHOOT";
    case CMD_MOVE:    *icon = IC_MOVE;     return "MOVE";
    case CMD_THROW:   *icon = IC_BOMB;     return "THROW";
    case CMD_DOWN:    *icon = IC_ARMOR;    return "DUCK";
    case CMD_DECIDE:  *icon = IC_ASK;      return "DECIDE";
    case CMD_DECK:    *icon = IC_DECK;     return "HACK";
    case CMD_MORE:    *icon = IC_DOTS;     return "MORE";
    case CMD_MAP:     *icon = IC_MAP;      return "MAP";
    case CMD_CREW:    *icon = IC_RUNNER;   return "CREW";
    case CMD_BACK:    *icon = IC_BACK;     return "BACK";
    case CMD_SKIP:    *icon = IC_SKIP;     return "SKIP";
    case CMD_SPEED:   *icon = IC_CLOCK;    return "SPEED";
    case CMD_RUN:
#ifdef MIS_GHOSTS
                      if (u->paused && u->ask == ASK_WAITING) {
                          *icon = IC_SKIP;
                          return "PASS";
                      }
#endif
                      *icon = u->paused ? IC_PLAY : IC_PAUSE;
                      return u->paused ? "RUN" : "PAUSE";
    case CMD_NEXT:    *icon = IC_MOVE;     return "GO ON";
    case CMD_CRACK:   *icon = IC_VAULT;    return "SAFE";
    case CMD_SETTLE:  *icon = IC_CASH;     return "SETTLE";
    case CMD_DUEL:    *icon = IC_CONSOLE;  return "FIGHT";
    case CMD_NOTE:    *icon = IC_CROSS;    return "NO HACK";
    case DO_IFF:      *icon = IC_FLIP;     return "TURN IT";
    case DO_OPTIC:    *icon = IC_EYE;      return "BLIND";
    case DO_SERVO:    *icon = IC_LOCK;     return "FREEZE";
    case DO_PAYLOAD:  *icon = IC_STAR;     return "PAYLOAD";
    case DO_BATTERY:  *icon = IC_CHIP;     return "RAM";
    case DO_JAMMER:   *icon = IC_DISH;     return "JAMMER";
    case DO_SPIKE:    *icon = IC_BOLT;     return "SPIKE";
    case DO_ABORT:    *icon = IC_VAN;      return "LEAVE";
    default:          *icon = IC_DOTS;     return "";
    }
}

#ifdef GW_C64
/* How many cells wide each of n is. With seven of them the two with the least
 * to say get three, and the rest four. */
static void key_widths(const MissionUi *u, uint8_t *wide, uint8_t n)
{
    uint8_t len[MU_KEYS], i, k, least;
    const char *word;
    int icon;

    for (i = 0; i < n; ++i) {
        word = key_look(u, u->cmd[u->scroll + i], &icon);
        len[i] = (uint8_t)ui_tiny_wide(word, 9);
        wide[i] = n > 5 ? 4 : n > 4 ? 5 : 6;
    }
    for (k = n > 6 ? 2 : 0; k; --k) {
        least = 0;
        for (i = 1; i < n; ++i) {
            if (len[i] < len[least]) {
                least = i;
            }
        }
        len[least] = 255;
        wide[least] = 3;
    }
}
#endif

void mission_card_keys(MissionUi *u)
{
    int step, n = mission_ui_keys(u, &step), i, x = PANE_X;
#ifdef GW_C64
    uint8_t wide[MU_KEYS];

    key_widths(u, wide, (uint8_t)n);
#endif

    for (i = 0; i < n; ++i, x += step) {
#ifdef GW_C64
        int at = u->scroll + i, on = at == u->cursor;
        int y = PANE_Y + MU_KEYS_Y, w = (step = wide[i] * 8) - 1;
#else
        int at = u->scroll + i, on = at == u->cursor;
        int y = PANE_Y + MU_KEYS_Y, w = step - 2;
#endif
        uint8_t cmd = u->cmd[at], dim = u->dim[at];
        int icon;
        const char *word = key_look(u, cmd, &icon);
        int ink = dim ? C_DGREY : cmd == DO_ABORT ? C_LRED : C_WHITE;
        int edge = dim ? C_DGREY : cmd == DO_ABORT ? C_RED : C_LBLUE;
        int given = cmd == u->order && cmd != DO_WATCH && cmd < DO_COUNT;

#ifdef GW_C64                                /* one colour for all of it */
        ink = dim ? C_DGREY : cmd == DO_ABORT ? C_LRED
            : given ? C_LGREEN : C_CYAN;
        edge = ink;
#endif
        if (on) {
            gfx_rect(x, y, w, MU_KEYS_TALL - AT(0, 1),
                     dim ? C_MGREY : C_YELLOW);
            ink = C_BLACK;
        } else {
            hud_box(x, y, w, MU_KEYS_TALL - AT(0, 1), edge);
        }
        hud_icon(x + (w - 16) / 2, y + 4, icon, 2, ink);
        ui_loose(x + (w + 1 - ui_tiny_wide(word, 9)) / 2, y + 23,
                 on ? C_BLACK : dim ? C_DGREY : AT(C_CYAN, ink), word);
        if (given) {
            hud_icon(x + w - 9, y + 2, IC_CHECK, 1, on ? C_BLACK : C_LGREEN);
        }
    }
    if (u->scroll) {                         /* there are more that way */
        ui_word(AT(PANE_X - 8, PANE_X), PANE_Y + AT(MU_KEYS_Y + 11, 144), "<",
                C_YELLOW);
    }
    if (u->scroll + n < u->count) {
        ui_word(PANE_X + BJ_PANE_W - AT(6, 8),
                PANE_Y + AT(MU_KEYS_Y + 11, 144), ">", C_YELLOW);
    }
    if (u->count) {
        ui_word(PANE_X, PANE_Y + MU_HINT_Y, u->label[u->cursor],
                 u->confirm ? C_LRED : u->dim[u->cursor] ? C_MGREY : C_WHITE);
    }
}

/* --- the card ------------------------------------------------------------- */

/* A face at its head. On the C64 the room has all the sprites. */
static void portrait(const char *name, int kind, int frame, int chrome)
{
#ifdef GW_C64
    spr_first = SPRITES;
#endif
    portrait_draw(IN_X, HEAD_1, name, kind, 1, frame, chrome);
#ifdef GW_C64
    spr_first = 0;
#endif
}

/* One of the crew at its head. */
static void head_seat(const MissionUi *u, const Campaign *c, int seat)
{
    const SquadMember *s = &c->squad[seat];
    int hp = u->seat_hp[seat], max = campaign_max_hp(s->level);

    portrait(s->name, FACE_MERC, hp ? C_LGREEN : C_RED,
             campaign_cyber(c, s->name, s->level));
    ui_name(SIDE_X, HEAD_1, SIDE_W, C_WHITE, s->name);
#ifdef MIS_ORDERS
    if ((u->m.fogged & (1u << seat))
#ifdef MIS_POD
        || (hp && mission_lit(&u->m, u->m.at[seat]) &&
            !(campaign_can(s) & CAN_VISOR))
#endif
        ) {
        ui_tiny(SIDE_X, HEAD_2, C_YELLOW, "CAN'T SEE");
    } else
#endif
    ui_tiny(SIDE_X, HEAD_2, C_CYAN, "%s",
         hub_specialty_name(campaign_specialty(s->name)));
    ui_bar(SIDE_X, HEAD_3, SIDE_W, hp, max, hud_health_color(hp, max));
    ui_tiny(SIDE_X, HEAD_4, C_LGREY, "HP %d OF %d", hp, max);
    ui_rule(BODY_Y - 4);
}

static void head_icon(int icon, int color, const char *who)
{
#ifdef GW_C64
    gfx_rect(IN_X, CARD_Y, 32, 32, C_BLACK);
    hud_portrait(IN_X, CARD_Y - 2, icon, color);
#else
    gfx_rect(IN_X, HEAD_1, 34, 34, C_BLACK);
    hud_box(IN_X, HEAD_1, 34, 34, C_LBLUE);
    hud_portrait(IN_X - 1, CARD_Y + 4, icon, color);
#endif
    ui_name(SIDE_X, HEAD_1, SIDE_W, C_WHITE, who);
    ui_rule(BODY_Y - 4);
}

static void head_target(const MissionUi *u)
{
    const Mission *m = &u->m;
    const Foe *f;

    if (u->target >= MIS_FOES) {
        head_icon(IC_TURRET, m->turret_ours ? C_LGREEN : C_ORANGE, "TURRET");
        ui_tiny(SIDE_X, HEAD_2, C_CYAN, m->turret_ours ? "OURS FOR NOW"
             : m->turret_stun ? "FROZEN" : "DEFENSE");
        ui_bar(SIDE_X, HEAD_3, SIDE_W, u->turret_hp, m->turret_max,
               C_ORANGE);
        ui_tiny(SIDE_X, HEAD_4, C_LGREY, "HP %u OF %u", u->turret_hp,
             m->turret_max);
        return;
    }
    f = &m->foe[u->target];
    head_icon(foe_icon(f), mission_foe_color(f), u->names[u->target]);
    ui_tiny(SIDE_X, HEAD_2, f->frozen || f->blinded ? C_YELLOW : C_CYAN,
         f->frozen ? "FROZEN" : f->blinded ? "BLINDED"
         : f->is_tech ? "MACHINE" : "HUMAN");
#ifdef MIS_POD
    if (u->shield[u->target]) {
        gfx_rect(SIDE_X, HEAD_2, SIDE_W, 7, C_BLUE);
        ui_tiny(SIDE_X, HEAD_2, C_LBLUE, "SHIELD %u", u->shield[u->target]);
    }
#endif
    ui_bar(SIDE_X, HEAD_3, SIDE_W, u->foe_hp[u->target], f->max_hp, C_LRED);
    ui_tiny(SIDE_X, HEAD_4, C_LGREY, "HP %u OF %u", u->foe_hp[u->target],
         f->max_hp);
}

/* An icon, what it is, and up to three lines about it. */
static void body_note(int icon, int color, const char *title, const char *a,
                      const char *b, const char *d)
{
    ui_icon(IN_X, BODY_Y, icon, 2, color);
    ui_name(IN_X + 21, BODY_Y + 4, AT(IN_W - 21, 71), C_YELLOW, title);
    ui_tiny(IN_X, BODY_Y + 23, C_WHITE, "%s", a);
    ui_tiny(IN_X, BODY_Y + 32, C_WHITE, "%s", b ? b : "");
    ui_tiny(IN_X, BODY_Y + 41, C_WHITE, "%s", d ? d : "");
}

/* The job itself, for when nobody in particular is being looked at. */
static void card_job(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    int i, y = HEAD_1;

    if (u->drill) {
        ui_word(IN_X, y, "TRAINING", C_YELLOW);
        ui_tiny(IN_X, y + 14, C_WHITE, "NOTHING HERE COUNTS.");
        return;
    }
    ui_name(IN_X, y, IN_W, C_YELLOW, hub_ui_corp(m->def.corp_id));
    ui_tiny(IN_X, y + AT(11, 9), C_CYAN, "%s", m->story ? "A STORY JOB"
         : hub_ui_objective(m->def.objective_type));
    ui_tiny(IN_X, y + 22, C_LGREY, "SECURITY");
    ui_pips(IN_X, y + AT(29, 33), m->def.sec_level, 10, 9, C_YELLOW);
    ui_tiny(IN_X, y + 41, C_LGREY, "ROOM");
    for (i = 0; i < m->def.room_count; ++i) {
        int done = i < m->room || (i == m->room && (m->phase == MIS_CLEARED ||
                                                    m->phase == MIS_WON));

        gfx_rect(IN_X + AT(22 + i * 14, 24 + i * 16), y + AT(39, 40),
                 AT(12, 8), AT(9, 8), done ? C_LGREEN
                 : i == m->room ? C_YELLOW : C_DGREY);
        ui_tiny(IN_X + AT(27 + i * 14, 27 + i * 16), y + 41, C_BLACK, "%d",
                i + 1);
    }
    ui_rule(y + 53);
    if (m->phase == MIS_WON || u->view == MV_TALLY) {
        ui_word(IN_X, y + 66, m->phase == MIS_WON ? "JOB DONE" : "JOB LOST",
                 m->phase == MIS_WON ? C_LGREEN : C_LRED);
        return;
    }
    ui_tiny(IN_X, y + 59, C_LGREY, "HACKS LAND");
    ui_text(IN_X + 52, y + 57, C_LGREEN, "%u%%", mission_hack_odds(m, c));
    ui_tiny(IN_X, y + AT(70, 65), C_LGREY, "BACKDOOR");
    ui_text(IN_X + 52, y + AT(68, 64), C_LGREEN, "+%u", m->scout_bonus);
    if (m->payload) {
        ui_tiny(IN_X, y + AT(82, 73), C_CYAN, "%s",
                hub_payload_name(m->payload));
    }
}

#ifdef MIS_GHOSTS
/* A ghost at the head of the card. */
static void head_ghost(const MissionUi *u, uint8_t which, const char *who,
                       const char *what)
{
#ifdef GW_C64
    mission_ghost_draw(IN_X + 16, HEAD_1 + 16, 2, which, 0);
#else
    gfx_rect(IN_X, HEAD_1, 34, 34, C_BLACK);
    hud_box(IN_X, HEAD_1, 34, 34, which ? C_PURPLE : C_LBLUE);
    mission_ghost_draw(IN_X + 17, HEAD_1 + 17, 2, which, u->sh.clock);
#endif
    ui_name(SIDE_X, HEAD_1, SIDE_W, C_WHITE, who);
    ui_tiny(SIDE_X, HEAD_2, u->m.held[which] ? C_YELLOW : C_CYAN, "%s",
            u->m.held[which] ? "SNARED" : what);
    ui_bar(SIDE_X, HEAD_3, SIDE_W, u->signal[which], u->m.signal_max[which],
           which ? C_PURPLE : C_CYAN);
    ui_tiny(SIDE_X, HEAD_4, C_LGREY, "SIGNAL %u/%u", u->signal[which],
            u->m.signal_max[which]);
    ui_rule(BODY_Y - 4);
}

/* Theirs, what yours could do to it, and what yours has left. */
static void card_op(const MissionUi *u)
{
    int cmd = u->chosen;

    head_ghost(u, GHOST_OP, "SYS-OP",
               !u->m.sysop ? "BEATEN"
               : DUEL_NAME[(u->m.sysop - 1u) % DS_COUNT]);
    switch (cmd) {
    case DO_SNARE:
        body_note(IC_LOCK, C_YELLOW, "SNARE", "THEY LOSE A TURN. THE",
                  "NEXT JOLT DOES DOUBLE.", 0);
        break;
    case DO_SHOVE:
        body_note(IC_SKIP, C_WHITE, "SHOVE", "FROM BESIDE THEM. HURTS",
                  "A LITTLE, 4 SPACES BACK", 0);
        break;
#ifdef MIS_POD
    case DO_MELT: {
        char now[28], then[28];

        snprintf(now, sizeof now, "POD SOAKS %u OF A HIT.",
                 mission_pod_soak(&u->m));
        if (u->m.melted < MIS_MELT) {
            snprintf(then, sizeof then, "AFTER THIS ONLY %u.",
                     mission_pod_next(&u->m));
        } else {
            snprintf(then, sizeof then, "THE CREW CAN GET IN.");
        }
        body_note(IC_DRUM, C_LGREEN, "MELT", now, then, 0);
        break;
    }
    case DO_COUNTER: {
        uint8_t up = mission_gear_up(&u->m);
        const OpGearText *gear = &OP_GEAR[up];
        char hurts[28];

        snprintf(hurts, sizeof hurts, "DOES %u A TURN IN THERE.",
                 mission_gas_dmg(&u->m));
        body_note(gear->icon, gear->color, gear->verb, gear->note[0],
                  up == GEAR_GAS ? hurts : gear->note[1], 0);
        break;
    }
#endif
    case DO_DUEL:
    case CMD_ACCEPT:
        body_note(IC_CONSOLE, C_LRED, "DUEL", "ONE ROUND. THE LOSER",
                  "DROPS HALF THEIR SIGNAL", 0);
        break;
    case CMD_REFUSE:
        body_note(IC_CROSS, C_LRED, "REFUSE", "IT STINGS A LITTLE, AND",
                  "THEY LET YOU BE A WHILE", 0);
        break;
    default:
        body_note(IC_BOLT, C_CYAN, "JOLT", u->m.open_to[GHOST_OP]
                  ? "THEY ARE SNARED, SO IT" : "FROM 3 SPACES. IT DOES",
                  u->m.open_to[GHOST_OP] ? "DOES DOUBLE THIS TURN."
                                         : "HALF BY THEIR CONSOLE.", 0);
        break;
    }
    ui_tiny(IN_X, BODY_Y + 45, C_LGREY, "YOU");
    ui_bar(IN_X + 16, BODY_Y + 44, IN_W - 40, u->signal[GHOST_YOU],
           u->m.signal_max[GHOST_YOU], C_CYAN);
    ui_tiny(IN_X + IN_W - 20, BODY_Y + 45, C_WHITE, "%u/%u",
            u->signal[GHOST_YOU], u->m.signal_max[GHOST_YOU]);
}

/* Yours, on its way somewhere. */
static void card_haunt(const MissionUi *u, const Campaign *c)
{
    char left[24];

    head_ghost(u, GHOST_YOU, c->netrunner.handle, "YOUR GHOST");
    snprintf(left, sizeof left, "%u SPACE%s LEFT", u->m.drift,
             u->m.drift == 1 ? "" : "S");
    body_note(IC_MOVE, C_CYAN, "MOVE", left, "THROUGH WALLS AND ALL.",
              "IT ALSO GOES BY ITSELF");
}
#endif

/* Whose round was whose. */
static void score(const MissionUi *u, int y)
{
    int i;

#ifdef MIS_GHOSTS
    if (!u->drill) {                         /* or what is left of whom */
        for (i = 0; i < 2; ++i) {
            ui_name(IN_X, y + i * AT(14, 16), 48, i ? C_LRED : C_LGREEN,
                    i ? "SYS-OP" : "YOU");
            ui_bar(IN_X + 52, y + 1 + i * AT(14, 16), IN_W - 52,
                   u->m.signal[i ? GHOST_OP : GHOST_YOU],
                   u->m.signal_max[i ? GHOST_OP : GHOST_YOU],
                   i ? C_PURPLE : C_CYAN);
        }
        return;
    }
#endif
    for (i = 0; i < 2; ++i) {
        ui_name(IN_X, y + i * AT(14, 16), 48, i ? C_LRED : C_LGREEN,
                i ? "SYS-OP" : "YOU");
        ui_pips(IN_X + 55, y + 1 + i * AT(14, 16), i ? u->m.rounds_lost
                                             : u->m.rounds_won,
                MIS_ROUNDS, 14, i ? C_LRED : C_LGREEN);
    }
}

/* The netrunner, beaten. */
static void card_beaten(const MissionUi *u, const Campaign *c)
{
    portrait(c->netrunner.handle, FACE_RUNNER, C_LRED, 0);
    ui_name(SIDE_X, HEAD_1, SIDE_W, C_WHITE, c->netrunner.handle);
    ui_tiny(SIDE_X, HEAD_2, C_LRED, "BEATEN BY");
    ui_tiny(SIDE_X, HEAD_3, C_LRED, "%s",
            DUEL_NAME[(u->m.sysop + DS_COUNT - 1u) % DS_COUNT]);
    ui_rule(BODY_Y - 4);
    score(u, BODY_Y + 3);
#ifdef MIS_GHOSTS
    ui_tiny(IN_X, BODY_Y + 34, C_WHITE, "LOCKED OUT OF THE SYSTEM");
    ui_tiny(IN_X, BODY_Y + 43, C_LRED, u->m.phase == MIS_LOST ? "JOB LOST"
                                                              : "HALF PAY");
#else
    ui_tiny(IN_X, BODY_Y + 34, C_WHITE, "NO SYSTEM, NO JOB.");
    ui_tiny(IN_X, BODY_Y + 43, C_LRED, "JOB LOST");
#endif
}

/* The netrunner at the deck, in the dash or against the Sys-Op. */
static void card_runner(const MissionUi *u, const Campaign *c)
{
    portrait(c->netrunner.handle, FACE_RUNNER, C_LBLUE, 0);
    ui_name(SIDE_X, HEAD_1, SIDE_W, C_WHITE, c->netrunner.handle);
    ui_tiny(SIDE_X, HEAD_2, C_CYAN, "NETRUNNER");
    ui_tiny(SIDE_X, HEAD_3, C_LGREY, "LEVEL %u", c->netrunner.level);
    ui_tiny(SIDE_X, HEAD_4, C_LGREY, "DECK T%u CPU %u",
         campaign_deck_tier(c), campaign_deck_cpu(c));
    ui_rule(BODY_Y - 4);
    if (u->view != MV_DUEL) {
        int dash = u->pending == DO_COUNT;

        ui_tiny(IN_X, BODY_Y + 3, C_WHITE, dash ? "THE FURTHER YOU GET,"
                                             : "AT THE CONSOLE");
        ui_tiny(IN_X, BODY_Y + 12, C_WHITE, dash ? "THE MORE YOU LEARN." : "");
        return;
    }
#ifdef MIS_GHOSTS
    ui_tiny(IN_X, BODY_Y + 3, C_LGREY, u->drill ? "ROUNDS WON"
                                                : "SIGNAL LEFT");
#else
    ui_tiny(IN_X, BODY_Y + 3, C_LGREY, "ROUNDS WON");
#endif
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
#ifdef GW_C64
    if (m->ram_max) {                        /* and what it would eat of it */
        ui_part(IN_X, BODY_Y + 45, 88,
                88 * (cost <= m->ram ? m->ram - cost : m->ram) / m->ram_max,
                cost <= m->ram ? 88 * m->ram / m->ram_max : 0, C_CYAN, C_LRED);
    }
#else
    hud_bar(IN_X, BODY_Y + 45, IN_W, 6, m->ram, m->ram_max, C_CYAN);
    if (cost <= m->ram && m->ram_max) {      /* what it would eat of it */
        gfx_rect(IN_X + IN_W * (m->ram - cost) / m->ram_max, BODY_Y + 45,
                 IN_W * cost / m->ram_max, 6, C_LRED);
    }
#endif
}

/* What the netrunner is looking at, with the clock or at the deck. */
static void card_target(const MissionUi *u, const Campaign *c)
{
    const Foe *f = u->target < MIS_FOES ? &u->m.foe[u->target] : 0;
    int i;

#ifdef MIS_GHOSTS
    if (u->pick == PICK_GHOST || u->chosen == CMD_HAUNT) {
        card_haunt(u, c);
        return;
    }
    if (u->target == MIS_TGT_OP) {
        card_op(u);
        return;
    }
#endif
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
            int y = BODY_Y + i * AT(10, 8);

            ui_icon(IN_X, y, mark[i], 1, C_LGREY);
            ui_tiny(IN_X + 13, y + 2, C_LGREY, "%s", what[i]);
            ui_text(IN_X + 52, y, C_WHITE, "%d", v[i]);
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
static void body_ground(const MissionUi *u, const Campaign *c, uint8_t cell)
{
    const Mission *m = &u->m;
#ifdef MIS_POD
    uint8_t can = campaign_can(&c->squad[u->seat]);
#endif
    int i, safe, seen = seen_from(m, cell, &safe);
    int y = BODY_Y + AT(20, 17);

    ui_tiny(IN_X, BODY_Y, C_LGREY, cell == m->at[u->seat] ? "WHERE THEY ARE NOW"
                                                       : "OVER THERE");
    ui_word(IN_X, BODY_Y + 8, !seen ? "UNSEEN" : safe == seen ? "GOOD COVER"
             : safe ? "SOME COVER" : "IN THE OPEN",
             safe == seen ? C_LGREEN : safe ? C_YELLOW : C_LRED);
    if (!seen) {
        ui_tiny(IN_X, y, C_WHITE, "NOBODY TO SHOOT AT,");
        ui_tiny(IN_X, y + 8, C_WHITE, "AND NOBODY WHO CAN.");
    } else {
        for (i = 0; i < seen && i < 7; ++i) {    /* a guard, or a shield */
            ui_icon(IN_X + i * AT(13, 8), y, i < safe ? IC_ARMOR : IC_GUARD, 1,
                     i < safe ? C_LGREEN : C_LRED);
        }
        ui_tiny(IN_X, y + 11, C_WHITE, safe ? "SEEN BY %d, COVER: %d"
                                         : "SEEN BY %d, NO COVER", seen, safe);
    }
#ifdef MIS_POD
    if (mission_gassed(m, cell) && (can & CAN_MASK)) {
        gfx_rect(IN_X - 1, y + 22, IN_W + 2, 10, C_BLACK);
        ui_tiny(IN_X + 1, y + 24, C_LGREEN, "GAS, BUT THEY'RE MASKED");
        return;
    }
    if (mission_gassed(m, cell)) {
        gfx_rect(IN_X - 1, y + 22, IN_W + 2, 10, C_BROWN);
        if (mission_gassed(m, cell) == 1) {
            ui_tiny(IN_X + 1, y + 24, C_YELLOW, "GAS: -%u THIS TURN",
                    mission_gas_dmg(m));
        } else {
            ui_tiny(IN_X + 1, y + 24, C_WHITE, "GAS GETS HERE NEXT");
        }
        return;
    }
    if (m->lights) {
        uint8_t lit = mission_lit(m, cell) && !(can & CAN_VISOR);

        gfx_rect(IN_X - 1, y + 22, IN_W + 2, 10, lit ? C_BROWN : C_BLACK);
        ui_tiny(IN_X + 1, y + 24, lit ? C_YELLOW : C_LGREEN,
                lit ? "IN THE LIGHT: AIM -%u%%"
                : mission_lit(m, cell) ? "LIT, BUT THEY'VE A VISOR"
                                       : "OUT OF THE LIGHT",
                MIS_LIGHT_AIM);
        return;
    }
#endif
    for (i = 0; i < FIELD_CELLS; ++i) {
        if (m->ground[i] >= CELL_RIG && RIG_KIND(m->ground[i]) == RIG_FUEL &&
            field_dist((uint8_t)i, cell) <= MIS_BLAST) {
            gfx_rect(IN_X - AT(1, 0), y + AT(22, 23), AT(IN_W + 2, 96),
                     AT(10, 8), C_RED);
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
#ifdef MIS_POD
    if (u->hurt & MIS_POD_BIT) {
        ui_icon(IN_X + 37, y, IC_CONSOLE, 1, C_PURPLE);
        ++n;
    }
#endif
    for (i = MIS_BODY_FOE; i <= MIS_BODIES; ++i) {
        if (u->hurt & (1u << i)) {
            const Foe *f = i < MIS_BODIES ? &m->foe[i - MIS_BODY_FOE] : 0;

            ui_icon(IN_X + AT(37 + n * 9, 40 + n * 8), y, f ? foe_icon(f) : IC_TURRET, 1,
                     f ? mission_foe_color(f) : C_ORANGE);
            ++n;
        }
    }
    ui_tiny(IN_X, y + 2, n ? C_YELLOW : C_LGREY,
         n ? "CATCHES" : "CATCHES NONE OF THEM");
    if (ours) {
#ifdef GW_C64
        gfx_rect(IN_X, (y & ~7) + 8, 96, 8, C_RED);
#else
        gfx_rect(IN_X - 1, y + 9, IN_W + 2, 10, u->sh.clock / 8 & 1 ? C_RED
                                                                   : C_LRED);
#endif
        if (ours > 1) {
            snprintf(s, sizeof s, "HITS %d OURS", ours);
        } else {
            snprintf(s, sizeof s, "HITS %s", short_seat(c, own));
        }
        ui_name(IN_X, y + 10, IN_W + 1, C_WHITE, s);
    } else {
        ui_tiny(IN_X, y + AT(12, 8), C_LGREEN, "NONE OF OURS");
    }
}

/* What a shot would do. */
static void body_shot(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    uint8_t dmg, pct = mission_shot(m, c, u->seat, u->target, &dmg);
    const Foe *f = u->target < MIS_FOES ? &m->foe[u->target] : 0;

    odds(BODY_Y + 9, pct);
#ifdef MIS_POD
    if (u->target == MIS_TGT_POD) {
        int all = u->signal[GHOST_OP], max = m->signal_max[GHOST_OP];
        int left = all > dmg ? all - dmg : 0;

        ui_icon(IN_X, BODY_Y - 1, IC_CONSOLE, 1, C_PURPLE);
        ui_name(IN_X + 12, BODY_Y - 1, IN_W - 12, C_WHITE, "SYS-OP'S POD");
        ui_text(BY_X, BODY_Y + 11, left ? C_WHITE : C_LGREEN, "-%u", dmg);
        ui_tiny(BY_X, BODY_Y + 22, left ? C_LGREY : C_LGREEN,
                left ? "SIGNAL" : "BREAKS");
        hud_bar(IN_X, BODY_Y + 36, IN_W, 7, all, max, C_YELLOW);
        if (left && max) {
            gfx_rect(IN_X, BODY_Y + 36, IN_W * left / max, 7, C_PURPLE);
        }
        ui_tiny(IN_X, BODY_Y + 47, C_LGREY, "%d/%d", all, max);
        if (mission_charge(m, c, u->seat)) {
            ui_icon(IN_X + 45, BODY_Y + 45, IC_BOMB, 1, C_ORANGE);
            ui_tiny(IN_X + 56, BODY_Y + 47, C_YELLOW, "CHARGE");
            return;
        }
        ui_icon(IN_X + 45, BODY_Y + 45, IC_ARMOR, 1, C_YELLOW);
        ui_tiny(IN_X + 56, BODY_Y + 47, C_YELLOW, "SOAKS %u",
                mission_pod_soak(m));
        return;
    }
#endif
    if (u->target >= MIS_TGT_RIG) {
        uint8_t kind = RIG_KIND(m->ground[u->target - MIS_TGT_RIG]);

        ui_icon(IN_X, BODY_Y - 1, rig_icon(u, kind), 1, C_ORANGE);
        ui_word(IN_X + 12, BODY_Y - 1, mission_ui_rig_name(u, kind),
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

        ui_icon(IN_X, y - 1, f ? foe_icon(f) : IC_TURRET, 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_name(IN_X + 12, y - 1, IN_W - 12, C_WHITE,
             f ? u->names[u->target] : "TURRET");
        ui_text(BY_X, y + 11, left ? C_WHITE : C_LGREEN, "-%u", dmg);
        ui_tiny(BY_X, y + 22, left ? C_LGREY : C_LGREEN,
             left ? "IF HIT" : "KILLS");
#ifdef GW_C64                                /* what would be left of it */
        if (max) {
            ui_part(IN_X, y + 36, 88, 88 * left / max, 88 * hp / max, C_LRED,
                    C_YELLOW);
        }
#else
        hud_bar(IN_X, y + 36, IN_W, 7, hp, max, C_YELLOW);
        if (left && max) {
            gfx_rect(IN_X, y + 36, IN_W * left / max, 7, C_LRED);
        }
#endif
        ui_tiny(IN_X, y + 47, C_LGREY, "HP %d/%d", hp, max);
        if (f && field_cover(m->ground, m->at[MIS_BODY_FOE + u->target],
                             m->at[u->seat]) != FIELD_NONE) {
            ui_icon(IN_X + 45, y + 45, IC_ARMOR, 1, C_YELLOW);
            ui_tiny(IN_X + 56, y + 47, C_YELLOW, "IN COVER");
        }
    }
}

static void body_throw(const MissionUi *u, const Campaign *c)
{
    int emp = u->pick == PICK_EMP;

    ui_icon(IN_X, BODY_Y, emp ? IC_BOLT : IC_BOMB, 2,
             emp ? C_CYAN : C_ORANGE);
    ui_text(IN_X + 21, BODY_Y, emp ? C_CYAN : C_ORANGE, emp ? "EMP -%u"
        : "FRAG -%u", emp ? MIS_EMP_DMG : MIS_THROW_DMG);
    ui_tiny(IN_X + 21, BODY_Y + 10, C_LGREY, emp ? "MACHINES ONLY"
                                              : "ALL LIT UP");
#ifdef MIS_POD
    if (u->hurt & MIS_POD_BIT) {
        ui_tiny(IN_X, BODY_Y + 21, C_WHITE, "SYS-OP'S POD: -%u SIGNAL",
                mission_pod_throw(&u->m, emp ? ORD_EMP : ORD_FRAG));
    } else
#endif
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
#ifdef MIS_POD
        if (i == MIS_TGT_POD) {
            ui_icon(IN_X, y, IC_CONSOLE, 1, C_PURPLE);
            ui_tiny(IN_X + 12, y + 2, C_WHITE, "POD");
            ui_text(IN_X + IN_W - 23, y, C_YELLOW, "%2u%%",
                    mission_shot(&u->m, c, u->seat, (uint8_t)i, &dmg));
            y += n < 6 ? 9 : 0;
            continue;
        }
#endif
        if (i >= MIS_TGT_RIG) {
            kind = RIG_KIND(u->m.ground[i - MIS_TGT_RIG]);
        }
        ui_icon(IN_X, y, f ? foe_icon(f) : i < MIS_TGT_RIG ? IC_TURRET
                            : rig_icon(u, kind), 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_tiny(IN_X + 12, y + 2, C_WHITE, "%.12s", f ? u->names[i]
             : i < MIS_TGT_RIG ? "TURRET" : mission_ui_rig_name(u, kind));
        ui_text(IN_X + IN_W - 23, y, C_YELLOW, "%2u%%",
            mission_shot(&u->m, c, u->seat, (uint8_t)i, &dmg));
        y += n < 6 ? AT(9, 8) : 0;
    }
    if (n > 6) {                             /* the last line gives way */
        gfx_rect(IN_X, y, IN_W, 8, C_BLUE);
        ui_tiny(IN_X + 12, y + 2, C_LGREY, "AND %d MORE", n - 5);
    }
#ifdef MIS_POD
    if (!n && u->m.sysop && !mission_pod_shot(&u->m, c, u->seat) &&
        mission_room_quiet(&u->m)) {
        body_note(IC_ARMOR, C_YELLOW, "TOO TOUGH", "THE POD SOAKS ALL THEIR",
                  "GUN DOES. MELT IT.", 0);
        return;
    }
#endif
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
        ui_icon(IN_X, y, f ? foe_icon(f) : IC_TURRET, 1,
                 f ? mission_foe_color(f) : C_ORANGE);
        ui_tiny(IN_X + 12, y, C_WHITE, "%s", f ? u->names[i] : "TURRET");
#ifdef GW_C64                                /* beside it */
        ui_bar(IN_X + 64, y, 31, hp, f ? f->max_hp : u->m.turret_max,
               f ? C_LRED : C_ORANGE);
#else
        hud_bar(IN_X + 12, y + 6, IN_W - 12, 3, hp,
                f ? f->max_hp : u->m.turret_max, f ? C_LRED : C_ORANGE);
#endif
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
        body_ground(u, c, u->spot);
        return;
    }
    if (u->pick) {
        body_throw(u, c);
        return;
    }
    if (mission_ui_playing(u)) {
        foe_bars(u, BODY_Y, AT(11, 8));
        return;
    }
    switch (u->chosen) {
    case CMD_SHOOT:
        body_sights(u, c);
        break;
    case CMD_MOVE:
        body_ground(u, c, m->at[u->seat]);
        break;
    case CMD_THROW:
        ui_icon(IN_X, BODY_Y, IC_BOMB, 2, C_ORANGE);
        ui_text(IN_X + 21, BODY_Y, C_WHITE, "%u FRAG",
            mission_throws(m, c, u->seat, ORD_FRAG));
        ui_tiny(IN_X + 21, BODY_Y + 10, C_LGREY, "%u TO EVERYONE",
             MIS_THROW_DMG);
        ui_icon(IN_X, BODY_Y + 24, IC_BOLT, 2, C_CYAN);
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
#ifdef MIS_GHOSTS
        if (mission_locked_out(m)) {
            body_note(IC_DECK, C_LRED, "YOUR GHOST", "BEATEN. THE SYS-OP HAS",
                      "THE PLACE TO THEMSELF.", 0);
            break;
        }
        if (m->sysop) {
#ifdef MIS_POD
            body_note(IC_DECK, C_CYAN, "YOUR GHOST", "ONE THING A TURN: HELP",
                      "THE CREW WITH A HACK, OR", "GO FOR THE SYS-OP.");
#else
            body_note(IC_DECK, C_CYAN, "YOUR GHOST", "A TURN: ONE HACK FOR",
                      "THE CREW, ONE ATTACK ON", "THE SYS-OP. SAME RAM.");
#endif
            break;
        }
#endif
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

static int card_edge(const MissionUi *u)
{
    if (flashing(u)) {
        return u->sh.ui.alert_color;
    }
#ifdef MIS_ORDERS
    if (u->pick && !mission_ui_playing(u)) {
        return C_YELLOW;
    }
#endif
    return C_LBLUE;
}

#ifdef GW_C64
static uint8_t edge_shown;

void mission_card_edge(const MissionUi *u)
{
    uint8_t edge = (uint8_t)card_edge(u);

    if (edge != edge_shown) {
        edge_shown = edge;
        ui_edge(edge);
    }
}
#endif

void mission_card_draw(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    int edge = card_edge(u);

#ifdef GW_C64
    edge_shown = (uint8_t)edge;
#endif
    ui_card(edge);
    if (u->view == MV_HACK || u->view == MV_DUEL) {
        card_runner(u, c);
#ifdef MIS_GHOSTS
    } else if (u->view == MV_MENU && u->tab == UI_MODE_CAM &&
               mission_dared(m) && u->shown >= m->events) {
        card_op(u);
#endif
    } else if (u->view == MV_TALLY || u->tab != UI_MODE_CAM ||
               m->phase != MIS_COMBAT || mission_duel_due(m)) {
        if (u->chosen == CMD_CRACK && m->phase != MIS_COMBAT &&
            u->view != MV_TALLY && u->tab == UI_MODE_CAM) {
            head_icon(IC_VAULT, C_YELLOW, "SAFE");
            ui_tiny(SIDE_X, HEAD_2, C_CYAN, "ONE TRY");
            odds(BODY_Y + 3, u->safe_odds);
            ui_text(BY_X, BODY_Y + 5, C_WHITE, "%uMU", mission_crack_cost(m));
            ui_tiny(BY_X, BODY_Y + 19, C_LGREY, "OF %u", m->ram);
        } else if (mission_locked_out(m)) {
            card_beaten(u, c);
        } else {
            card_job(u, c);
        }
#ifdef MIS_GHOSTS
    } else if (mission_locked_out(m) && (u->rooted || ghostly(u))) {
        card_beaten(u, c);
    } else if (mission_ui_leading(u) && ghostly(u)) {
        card_op(u);
#endif
#ifdef MIS_ORDERS
    } else if (mission_ui_leading(u) && mission_ui_playing(u) && !m->open) {
        ui_word(IN_X, CARD_Y + 6, "THEIR TURN", AT(C_LRED, C_YELLOW));
        ui_rule(CARD_Y + 17);
        foe_bars(u, CARD_Y + 24, AT(15, 8));
    } else if (mission_ui_leading(u) && (!u->deck || mission_ui_playing(u))) {
        card_seat(u, c);
#endif
    } else {
        card_target(u, c);
    }
}

#endif
