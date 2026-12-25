/* The job on screen. See mission_ui.h. */
#include "mission_ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "sid_audio.h"

#define YEN        GLYPH_YEN

/* Menu rows that are not netrunner actions. */
enum {
    GO_SCOUT = DO_COUNT + 1, GO_AUTORUN, GO_BLIND, GO_NEXT, GO_SETTLE,
    GO_HOME
};

#define MENU_Y     104       /* pane-local                                 */
#define FEED_Y      62
#define FEED_PACE   16       /* frames between lines                       */

static const char *corp_name[CORP_COUNT] = {
    "KUROGANE", "AETHER-SYNTH", "VANGUARD", "OMNI-BANK"
};
static const char *district_name[CORP_COUNT] = {
    "THE RUST SPRAWL", "NEON BAZAAR", "SILICON FOUNDRY", "THE SPIRE"
};
/* Short enough for the cam, in CORP_ENEMY_TABLE order. */
static const char *foe_name[PG_ARCHETYPES] = {
    "DOCK GUARD", "WELDER-BOT", "ENFORCER", "LOADER-MECH", "HEAVY",
    "SIEGE DRONE", "ONI MECH",
    "MALL SENTRY", "CAM-DRONE", "OPTIC AGENT", "PULSE-BOT", "SONIC TRPR",
    "STROBE-BOT", "GHOSTBLADE",
    "LAB GUARD", "CHEM-BOT", "BIO-TROOPER", "CYBER-HOUND", "TOXIN GUARD",
    "VAT-BRUTE", "JUGGERNAUT",
    "LOBBY GUARD", "TELLER-BOT", "VLT OFFICER", "SEC-WALKER", "VLT SARGE",
    "BIPEDAL", "CAPTAIN"
};
static const char *hack_name[DO_COUNT] = {
    "", "IFF_FLIP.EXE", "OPTIC_GLITCH.SYS", "SERVO_LOCK.BIN", "CONSOLE",
    "", "", "", ""
};

/* --- words ---------------------------------------------------------------- */

static void ui_say(MissionUi *u, const char *fmt, ...)
{
    UiState *ui = &u->sh.ui;
    va_list ap;

    memcpy(ui->log[0], ui->log[1], sizeof ui->log[0]);
    va_start(ap, fmt);
    vsnprintf(ui->log[1], sizeof ui->log[1], fmt, ap);
    va_end(ap);
}

static void feed(MissionUi *u, const char *fmt, ...)
{
    va_list ap;

    memmove(u->feed[0], u->feed[1], sizeof u->feed[0] * (MU_FEED_LINES - 1));
    va_start(ap, fmt);
    vsnprintf(u->feed[MU_FEED_LINES - 1], sizeof u->feed[0], fmt, ap);
    va_end(ap);
}

static void flash(MissionUi *u, int color)
{
    u->sh.ui.alert_color = (uint8_t)color;
    u->sh.ui.alert_ticks = 45;
}

/* Who is standing where, for the lines about them. */
static void remember_names(MissionUi *u)
{
    int i;

    for (i = 0; i < MIS_FOES; ++i) {
        snprintf(u->names[i], sizeof u->names[i], "%s",
                 u->m.foe[i].max_hp ? foe_name[u->m.foe[i].archetype] : "");
    }
}

static const char *seat_name(const Campaign *c, uint8_t seat, char *buf)
{
    if (seat == MIS_VIP) {
        return "CAPTIVE";
    }
    snprintf(buf, 7, "%.6s", c->squad[seat].name);
    return buf;
}

static void tell(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[8];
    const char *foe;

    switch (e->type) {
    case EV_SHOT:
        feed(u, "%s HITS %s -%u", seat_name(c, e->a, who), u->names[e->b],
             e->v);
        break;
    case EV_MISS:
        feed(u, "%s MISSES", seat_name(c, e->a, who));
        break;
    case EV_JAM:
        feed(u, "%s: GUN JAMMED", seat_name(c, e->a, who));
        break;
    case EV_EMP:
        feed(u, "%s: EMP ON %s", seat_name(c, e->a, who), u->names[e->b]);
        break;
    case EV_FRAG:
        feed(u, "%s: FRAG OUT!", seat_name(c, e->a, who));
        break;
    case EV_SHOT_TURRET:
        feed(u, "%s HITS TURRET -%u", seat_name(c, e->a, who), e->v);
        break;
    case EV_FOE_DOWN:
        feed(u, "%s DOWN", u->names[e->b]);
        break;
    case EV_TURRET_DOWN:
        feed(u, "TURRET DESTROYED");
        break;
    case EV_FOE_HIT:
        feed(u, "%s HITS %s -%u", u->names[e->a], seat_name(c, e->b, who),
             e->v);
        break;
    case EV_FOE_MISS:
        feed(u, "%s MISSES", u->names[e->a]);
        break;
    case EV_TURRET_HIT:
        feed(u, "TURRET HITS %s -%u", seat_name(c, e->b, who), e->v);
        break;
    case EV_SEAT_DOWN:
        feed(u, "%s IS DOWN!", seat_name(c, e->b, who));
        ui_say(u, "%s IS DOWN!", seat_name(c, e->b, who));
        flash(u, C_LRED);
        break;
    case EV_HACK_OK:
        feed(u, "HACK LANDS: %s", hack_name[e->v]);
        ui_say(u, "%s LANDED. TRACE %u%%.", hack_name[e->v], c->trace);
        flash(u, C_LGREEN);
        break;
    case EV_HACK_FAIL:
        feed(u, "DENIED: %s", hack_name[e->v]);
        ui_say(u, "%s DENIED. TRACE %u%%.", hack_name[e->v], c->trace);
        flash(u, C_LRED);
        break;
    case EV_TURNCOAT:
        foe = e->b < MIS_FOES ? u->names[e->b] : "NOBODY";
        feed(u, "TURRET TURNS ON %s", foe);
        break;
    case EV_WAVE:
        snprintf(u->names[e->b], sizeof u->names[0], "%s",
                 foe_name[u->m.foe[e->b].archetype]);
        feed(u, "BACKUP: %s", u->names[e->b]);
        break;
    case EV_SWEEP:
        feed(u, "SWEEPERS! TRACE +%d", MIS_SWEEP_TRACE);
        ui_say(u, "CORPORATE SWEEPERS ARE ON SITE.");
        flash(u, C_LRED);
        break;
    case EV_UPLINK:
        feed(u, "UPLOAD COMPLETE");
        flash(u, C_LGREEN);
        break;
    case EV_PHASE_TWO:
        feed(u, "THE ARCHITECT WAKES");
        ui_say(u, "BLACK ICE ARCHITECT ON THE LINE: SEC 10.");
        flash(u, C_PURPLE);
        break;
    case EV_ROOM_CLEAR:
        feed(u, "ROOM CLEAR");
        break;
    case EV_VAULT:
        feed(u, e->v == 1 ? "VAULT CPU SIPHONED" : "LOOT-MULE HAULS HALF");
        break;
    case EV_WIPE:
        feed(u, "THE CREW IS DOWN");
        ui_say(u, "NO ONE IS ANSWERING.");
        flash(u, C_LRED);
        break;
    case EV_ABORT:
        feed(u, "PULLING THEM OUT");
        break;
    default:
        break;
    }
}

/* --- the rails ------------------------------------------------------------ */

static void rails(MissionUi *u, const Campaign *c)
{
    static const char *wheel[] = { "ROOKIE", "PARKED", "COOL", "ALERT" };
    UiState *ui = &u->sh.ui;
    int i;

    ui->level = c->netrunner.level;
    ui->rep = c->cred > 255 ? 255 : (uint8_t)c->cred;
    if (c->nuyen < 100000u) {
        snprintf(u->purse, sizeof u->purse, YEN "%u",
                 (unsigned)(c->nuyen % 100000u));
    } else {
        snprintf(u->purse, sizeof u->purse, YEN "%uK",
                 (unsigned)(c->nuyen / 1000u % 10000u));
    }
    u->sh.nuyen_text = u->purse;
    if (u->m.story) {
        snprintf(ui->arc, sizeof ui->arc, "ACT:%u", u->m.story % 10u);
    } else {
        snprintf(ui->arc, sizeof ui->arc, "SEC%u", u->m.def.sec_level % 100u);
    }
    ui->trace_pct = c->trace;
    ui->mu_used = u->m.ram;
    ui->mu_max = u->m.ram_max;
    ui->cool = c->items[ITEM_EMP];
    ui->cap = c->items[ITEM_RAM_BATTERY];
    u->sh.cool_label = "EMP";
    u->sh.cap_label = "BAT";
    u->sh.result_hint = "UP/FIRE: CONTINUE";
    u->sh.cfg.deck_tier = campaign_deck_tier(c);
    u->sh.cfg.deck_cpu = campaign_deck_cpu(c);
    u->sh.cfg.deck_condition = PG_GEAR_COND(c->deck.gear);

    memset(ui->crew, 0, sizeof ui->crew);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &c->squad[i];
        UiRunner *r = &ui->crew[i];

        if (!s->level) {
            snprintf(r->name, sizeof r->name, "--");
            snprintf(r->intent, sizeof r->intent, "EMPTY");
            continue;
        }
        snprintf(r->name, sizeof r->name, "%.5s", s->name);
        r->hp = s->hp;
        r->hp_max = campaign_max_hp(s->level);
        snprintf(r->intent, sizeof r->intent,
                 u->m.phase == MIS_SCOUT ? "READY" : i < 2 ? "COVER" : "FLANK");
    }
    snprintf(ui->crew[4].name, sizeof ui->crew[4].name, "DRV");
    snprintf(ui->crew[4].intent, sizeof ui->crew[4].intent, "%s",
             c->vehicle.mishap == MISHAP_COPS ? "COPS!"
             : c->vehicle.mishap ? "OOPS" : wheel[c->vehicle.wheelman]);
    ui->crew[4].hp = ui->crew[4].hp_max = 6;
}

/* --- the menu ------------------------------------------------------------- */

static void item(MissionUi *u, int id, const char *fmt, ...)
{
    va_list ap;

    if (u->count >= MU_ITEMS) {
        return;
    }
    u->item[u->count] = (uint8_t)id;
    va_start(ap, fmt);
    vsnprintf(u->label[u->count], sizeof u->label[0], fmt, ap);
    va_end(ap);
    ++u->count;
}

static void build_menu(MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    uint8_t a;

    u->count = 0;
    if (u->view == MV_TALLY) {
        item(u, GO_HOME, "BACK TO THE DEAD DROP");
    } else if (m->phase == MIS_SCOUT) {
        item(u, GO_SCOUT, "JACK IN: SCOUT THE SITE");
        if (c->deck.autorun_tier) {
            item(u, GO_AUTORUN, "AUTORUN.SH V%u.0 SCOUT",
                 c->deck.autorun_tier);
        }
        item(u, GO_BLIND, "SEND THEM IN BLIND");
    } else if (m->phase == MIS_CLEARED) {
        item(u, GO_NEXT, "PUSH ON TO THE NEXT ROOM");
    } else if (m->phase == MIS_WON || m->phase == MIS_LOST) {
        item(u, GO_SETTLE, "DEBRIEF AND SETTLE UP");
    } else {
        for (a = 0; a < DO_COUNT; ++a) {
            if (!mission_can(m, c, a)) {
                continue;
            }
            switch (a) {
            case DO_WATCH:
                item(u, a, m->uploading ? "HOLD THE LINK" : "WATCH THE CAM");
                break;
            case DO_IFF:
            case DO_OPTIC:
            case DO_SERVO:
                item(u, a, "%-18s%2u MU", hack_name[a], mission_cost(m, a));
                break;
            case DO_CONSOLE:
                item(u, a, m->rule == RULE_BOSS ? "DUEL THE ARCHITECT"
                                                : "JACK INTO THE CONSOLE");
                break;
            case DO_BATTERY:
                item(u, a, "RAM BATTERY +10 MU (%u)",
                     c->items[ITEM_RAM_BATTERY]);
                break;
            case DO_JAMMER:
                item(u, a, "JAMMER BEACON (%u)", c->items[ITEM_JAMMER]);
                break;
            case DO_SPIKE:
                item(u, a, "BREACH-TAP SPIKE (%u)",
                     c->items[ITEM_BREACH_SPIKE]);
                break;
            default:
                item(u, a, u->confirm ? "PRESS AGAIN TO PULL OUT"
                                      : "PULL THEM OUT");
                break;
            }
        }
    }
    if (u->cursor >= u->count) {
        u->cursor = (uint8_t)(u->count - 1);
    }
}

/* --- the deck ------------------------------------------------------------- */

static void open_deck(MissionUi *u, Campaign *c, uint8_t pending)
{
    Shell *sh = &u->sh;

    mission_hack_config(&u->m, c, &sh->cfg,
                        pending == DO_COUNT ? BJ_CTX_PRE_SCOUT
                                            : BJ_CTX_LIVE_HACK);
    bit_jumper_init(&sh->cfg);
    sh->phase = PHASE_READY;
    sh->phase_ticks = 0;
    sh->shock_ticks = sh->strike_ticks = 0;
    sh->ui.mode = UI_MODE_HACK;
    u->pending = pending;
    u->view = MV_HACK;
    u->deaf = 1;
    u->tapped = 0;
    ui_say(u, "PUSH UP TO JACK IN. ESC BACKS OUT.");
}

static void start_feed(MissionUi *u)
{
    u->view = MV_FEED;
    u->shown = 0;
    u->wait = 0;
    u->cursor = 0;
    u->sh.ui.mode = UI_MODE_CAM;
}

static void take_turn(MissionUi *u, Campaign *c, uint8_t action,
                      const BitJumperResult *r)
{
    remember_names(u);
    mission_turn(&u->m, c, action, r);
    start_feed(u);
}

static void go_inside(MissionUi *u, Campaign *c, const BitJumperResult *r)
{
    mission_scout(&u->m, c, r);
    memset(u->feed, 0, sizeof u->feed);
    feed(u, u->m.mapped ? "SITE MAPPED: HACKS -50%%"
                        : "NO MAP. FULL PRICE.");
    if (u->m.rule == RULE_AIRGAP && u->m.mapped) {
        feed(u, "THE VAULT STAYS DARK");
    }
    if (u->m.alert) {
        feed(u, "GUARDS ON HIGH ALERT");
    }
    feed(u, "THEY'RE THROUGH THE DOOR");
    ui_say(u, "THE CREW FIGHTS. YOU HACK.");
    u->view = MV_MENU;
    u->cursor = 0;
    u->sh.ui.mode = UI_MODE_CAM;
}

/* The result on screen has been read: act on it. */
static void close_deck(MissionUi *u, Campaign *c)
{
    BitJumperResult r = bj_result;

    u->tapped = 0;
    if (u->pending == DO_COUNT) {
        go_inside(u, c, &r);
    } else {
        u->view = MV_MENU;
        take_turn(u, c, u->pending, &r);
    }
}

static void deck_resolved(MissionUi *u)
{
    static const char *verdict[4] = {
        "BLACK ICE FEEDBACK!", "DENIED, BLIND", "BREACH, RAM-50%",
        "CRITICAL ROOT!"
    };
    const BitJumperResult *r = &bj_result;

    u->sh.phase = PHASE_RESULT;
    u->sh.phase_ticks = 0;
    ui_say(u, "D20:%d CPU+%d PRG+%d WAV%+d CND%+d VAN%+d", r->raw_d20,
           r->cpu_bonus, r->prog_tier, r->wave_skill_bonus,
           r->condition_roll_mod, r->van_scout_mod);
    ui_say(u, "%s=%d VS DC%d %s", r->entanglement_used ? "NAT1 BLOCKED. " : "",
           r->total_roll, r->target_dc, verdict[r->outcome_tier]);
}

static void autorun(MissionUi *u)
{
    if (u->sh.phase == PHASE_READY && bit_jumper_autorun()) {
        deck_resolved(u);
    }
}

/* One 50 Hz step at the deck. */
static void deck_tick(MissionUi *u, Campaign *c)
{
    static const char *cast[BJ_SYS_COUNT] = {
        "", "SYS-OP > CARVE_MOAT.SYS", "SYS-OP > FIREWALL_BLK.EXE",
        "SYS-OP > HUNTER_ICE.BIN", "SYS-OP > CLOCK_SURGE.OVR",
        "SYS-OP > SIGNAL_INVERT.DAT"
    };
    Shell *sh = &u->sh;
    int start = (u->tapped & (BJ_IN_UP | BJ_IN_FIRE)) != 0;

    if (sh->shock_ticks) {
        --sh->shock_ticks;
    }
    if (sh->strike_ticks) {
        --sh->strike_ticks;
    }
    if (sh->phase_ticks < 0xFFFF) {
        ++sh->phase_ticks;
    }

    switch (sh->phase) {
    case PHASE_READY:
        if (start) {
            sh->phase = PHASE_RUN;
            sh->phase_ticks = 0;
            ui_say(u, bj.sys_period ? "JACKED IN. SYS-OP ON THE LINE."
                                    : "JACKED IN. RIDE THE CARRIER.");
        }
        break;
    case PHASE_RUN:
        bit_jumper_update((uint8_t)(u->held | u->tapped));
        sid_audio_events(bj.events);
        if (bj.events & BJ_EV_SHOCKWAVE) {
            sh->shock_ticks = 12;
        }
        if (bj.events & BJ_EV_GLITCH) {
            ui_say(u, "JUNK GLITCH: DAEMON JAMMED.");
        }
        if (bj.events & BJ_EV_SHIELD) {
            ui_say(u, "ECC SHIELD BURNED.");
        }
        if (bj.events & BJ_EV_SYSOP) {
            ui_say(u, "%s", cast[bj.sys_action]);
            sh->strike_ticks = 40;
            flash(u, C_LRED);
        }
        if (bj_result.completed) {
            deck_resolved(u);
        }
        break;
    default:
        if (start && sh->phase_ticks > RESTART_DELAY) {
            close_deck(u, c);
        }
        break;
    }
    u->tapped = 0;
}

/* --- acting --------------------------------------------------------------- */

void mission_ui_begin(MissionUi *u, Campaign *c)
{
    memset(u, 0, sizeof *u);
    mission_start(&u->m, c);
    u->sh.ui.mode = UI_MODE_CAM;
    u->pending = DO_COUNT;
    ui_say(u, "THE VAN IS PARKED. SCOUT OR GO.");
    if (c->vehicle.mishap == MISHAP_COPS) {
        ui_say(u, "COPS AT THE WINDOW! TRACE +15%%.");
        flash(u, C_LRED);
    } else if (c->vehicle.mishap == MISHAP_DEAD_BATTERY) {
        ui_say(u, "AUX BATTERIES ARE FLAT: -4 MU.");
        flash(u, C_LRED);
    }
    rails(u, c);
}

static void choose(MissionUi *u, Campaign *c)
{
    uint8_t id = u->item[u->cursor];

    switch (id) {
    case GO_SCOUT:
        open_deck(u, c, DO_COUNT);
        break;
    case GO_AUTORUN:
        open_deck(u, c, DO_COUNT);
        autorun(u);
        break;
    case GO_BLIND:
        go_inside(u, c, 0);
        break;
    case GO_NEXT:
        mission_next_room(&u->m, c);
        memset(u->feed, 0, sizeof u->feed);
        feed(u, "NEXT ROOM");
        u->cursor = 0;
        break;
    case GO_SETTLE:
        mission_settle(&u->m, c, &u->tally);
        u->view = MV_TALLY;
        u->cursor = 0;
        ui_say(u, u->tally.won ? "CONTRACT CLOSED." : "CONTRACT LOST.");
        break;
    case GO_HOME:
        u->done = 1;
        break;
    case DO_ABORT:
        if (!u->confirm) {
            u->confirm = 1;
        } else {
            u->confirm = 0;
            take_turn(u, c, DO_ABORT, 0);
        }
        break;
    default:
        if (mission_is_hack(id)) {
            open_deck(u, c, id);
        } else {
            take_turn(u, c, id, 0);
        }
        break;
    }
}

static void finish_feed(MissionUi *u, const Campaign *c)
{
    while (u->shown < u->m.events) {
        tell(u, c, &u->m.event[u->shown++]);
    }
    u->view = MV_MENU;
    u->cursor = 0;
}

void mission_ui_key(MissionUi *u, Campaign *c, int key, char ch)
{
    if (u->view == MV_HACK) {
        if (key == UI_BACK && u->sh.phase == PHASE_READY) {
            u->view = MV_MENU;                   /* nothing spent */
            u->sh.ui.mode = UI_MODE_CAM;
            ui_say(u, "BACKED OUT.");
        } else if (key == UI_CHAR && (ch == 'a' || ch == 'A')) {
            autorun(u);
        } else if (key == UI_OK && u->sh.phase == PHASE_RESULT &&
                   (u->sh.phase_ticks > RESTART_DELAY ||
                    bj_result.used_autorun)) {
            close_deck(u, c);
        }
    } else if (u->view == MV_FEED) {
        if (key == UI_OK || key == UI_BACK) {
            finish_feed(u, c);
        }
    } else {
        build_menu(u, c);
        if (key == UI_UP || (key == UI_CHAR && (ch == 'w' || ch == 'W'))) {
            u->cursor = (uint8_t)((u->cursor + u->count - 1) % u->count);
            u->confirm = 0;
        } else if (key == UI_DOWN ||
                   (key == UI_CHAR && (ch == 's' || ch == 'S'))) {
            u->cursor = (uint8_t)((u->cursor + 1) % u->count);
            u->confirm = 0;
        } else if (key == UI_OK || (key == UI_CHAR && ch == ' ')) {
            choose(u, c);
        } else if (key == UI_BACK) {
            u->confirm = 0;
        }
    }
    rails(u, c);
}

void mission_ui_click(MissionUi *u, Campaign *c, int x, int y)
{
    int row;

    if (u->view == MV_HACK) {
        u->tapped |= BJ_IN_FIRE;
        return;
    }
    if (u->view == MV_FEED) {
        finish_feed(u, c);
        rails(u, c);
        return;
    }
    build_menu(u, c);
    row = (y - PANE_Y - MENU_Y) / 8 + u->scroll;
    if (x >= PANE_X && x < PANE_X + BJ_PANE_W && y >= PANE_Y + MENU_Y &&
        row < u->count) {
        if (u->cursor != row) {
            u->confirm = 0;
            u->cursor = (uint8_t)row;
        }
        choose(u, c);
        rails(u, c);
    }
}

void mission_ui_frame(MissionUi *u, Campaign *c, uint8_t held,
                      uint8_t tapped)
{
    ++u->sh.clock;
    if (u->sh.ui.alert_ticks) {
        --u->sh.ui.alert_ticks;
    }
    if (u->view == MV_FEED) {
        if (u->shown >= u->m.events) {
            u->view = MV_MENU;
            u->cursor = 0;
        } else if (!u->wait) {
            tell(u, c, &u->m.event[u->shown++]);
            u->wait = FEED_PACE;
        } else {
            --u->wait;
        }
        rails(u, c);
        return;
    }
    if (u->view != MV_HACK) {
        return;
    }
    if (u->deaf) {
        u->deaf = 0;
        tapped = 0;
    }
    u->held = held;
    u->tapped |= tapped;
    u->clock = (uint8_t)(u->clock + 5);          /* five steps in six frames */
    if (u->clock >= 6) {
        u->clock = (uint8_t)(u->clock - 6);
        deck_tick(u, c);
        rails(u, c);
    }
}

uint8_t mission_ui_hacking(const MissionUi *u)
{
    return u->view == MV_HACK;
}

const char *mission_ui_selected(MissionUi *u, const Campaign *c)
{
    build_menu(u, c);
    return u->label[u->cursor];
}

/* --- drawing -------------------------------------------------------------- */

static void text(int col, int y, const char *s, int color)
{
    gfx_text(PANE_X + col * 8, PANE_Y + y, s, color);
}

static void textf(int col, int y, int color, const char *fmt, ...)
{
    char buf[MU_FEED_COLS + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    text(col, y, buf, color);
}

static void meter(int y, int hp, int max, int color)
{
    gfx_rect(PANE_X + 112, PANE_Y + y + 1, 56, 6, C_DGREY);
    if (max > 0 && hp > 0) {
        gfx_rect(PANE_X + 112, PANE_Y + y + 1, 56 * (hp > max ? max : hp) / max,
                 6, color);
    }
}

static void draw_curb(const MissionUi *u, const Campaign *c)
{
    static const char *wheel[] = {
        "FLAKY ROOKIE", "CLOSE_SPOT", "DRIVE_CASUAL", "NO_ENTANGLEMENTS"
    };
    static const char *perk[] = {
        "NO PERKS. MAY BE TROUBLE.", "+2 SCOUT, +4 MU",
        "+1 SCOUT, -25% TRACE", "BLOCKS ONE NAT 1"
    };
    static const char *rule[] = {
        "", "CLEAR IT IN 12 TURNS", "HOLD THE CONSOLE AT END",
        "WALK THE CAPTIVE OUT", "THE VAULT IS AIR-GAPPED",
        "SOMETHING BIG ON THE ROOF"
    };
    const Mission *m = &u->m;

    textf(0, 0, C_YELLOW, "AT THE CURB");
    textf(0, 16, C_CYAN, "%s", district_name[m->def.district_id]);
    textf(0, 24, C_WHITE, "%s  SEC %u", corp_name[m->def.corp_id],
          m->def.sec_level);
    textf(0, 32, C_WHITE, "%u ROOMS", m->def.room_count);
    if (m->story) {
        textf(0, 40, C_LGREEN, "PART %u OF %u", m->part + 1u,
              STORY_ACTS[m->story - 1].parts);
        textf(0, 48, C_LRED, "%s", rule[m->rule]);
    }
    textf(0, 64, C_LBLUE, "DRIVER %s", wheel[c->vehicle.wheelman]);
    if (c->vehicle.mishap == MISHAP_COPS) {
        textf(0, 72, C_LRED, "COPS AT THE VAN! TRACE+15");
    } else if (c->vehicle.mishap == MISHAP_DEAD_BATTERY) {
        textf(0, 72, C_LRED, "AUX BATTERY FLAT: -4 MU");
    } else {
        textf(0, 72, C_MGREY, "%s", perk[c->vehicle.wheelman]);
    }
    textf(0, 80, C_WHITE, "REMOTE RAM %u MU", m->ram);
    textf(0, 88, C_MGREY, "A SCOUT HALVES HACK COSTS");
}

static void draw_room(const MissionUi *u)
{
    const Mission *m = &u->m;
    int i, y;

    textf(0, 0, C_MGREY, "ROOM %u/%u  TURN %u", m->room + 1u,
          m->def.room_count, m->turn);
    if (m->rule == RULE_TIMED_SWEEP) {
        textf(20, 0, m->swept ? C_LRED : C_YELLOW,
              m->swept ? "SWEPT" : "T-%d",
              MIS_SWEEP_TURNS - m->total_turns);
    }
    textf(0, 8, C_YELLOW, "%s", mission_room_name(m));

    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &m->foe[i];

        y = 16 + i * 8;
        if (!f->max_hp) {
            continue;
        }
        textf(0, y, !f->hp ? C_DGREY : f->is_tech ? C_CYAN : C_WHITE, "%s",
              u->view == MV_FEED && u->names[i][0] ? u->names[i]
                                                   : foe_name[f->archetype]);
        meter(y, f->hp, f->max_hp, C_LRED);
        if (!f->hp) {
            textf(22, y, C_DGREY, "DOWN");
        } else if (f->frozen) {
            textf(22, y, C_LBLUE, "FRZN");
        } else if (f->blinded) {
            textf(22, y, C_YELLOW, "BLND");
        } else {
            textf(22, y, C_LGREY, "%u", f->hp);
        }
    }
    if (m->turret_max) {
        textf(0, 48, m->turret_hp ? C_ORANGE : C_DGREY, "TURRET");
        meter(48, m->turret_hp, m->turret_max, C_ORANGE);
        if (m->turret_hp && m->turret_stun) {
            textf(22, 48, C_LBLUE, "FRZN");
        } else {
            textf(22, 48, C_LGREY, "%u", m->turret_hp);
        }
    }
    if (m->vip_max) {
        textf(0, 56, C_LGREEN, "CAPTIVE");
        meter(56, m->vip_hp, m->vip_max, C_LGREEN);
        textf(22, 56, C_LGREY, "%u", m->vip_hp);
    } else if (m->uploading) {
        textf(0, 56, C_LGREEN, "UPLOADING... %u", m->uploading);
    } else if (m->console) {
        textf(0, 56, C_LGREEN, "CONSOLE IS OPEN");
    }
}

static void money(int y, const char *label, uint32_t v, int sign, int color)
{
    textf(0, y, color, "%-16s%c" YEN "%lu", label, sign, (unsigned long)v);
}

static void draw_tally(const MissionUi *u)
{
    const Tally *t = &u->tally;
    uint32_t in = t->pay + t->vault + t->bonus + t->siphon;
    uint32_t out = t->fixer + t->crew + t->medivac;
    int y = 16;

    textf(0, 0, t->won ? C_LGREEN : C_LRED,
          t->won ? "JOB DONE" : u->m.aborted ? "YOU PULLED THEM OUT"
                                             : "THE CREW WENT DOWN");
    if (t->won) {
        money(y, "CONTRACT PAY", t->pay, '+', C_WHITE);
        money(y += 8, "VAULT", t->vault, '+', C_WHITE);
        if (t->bonus) {
            money(y += 8, "ACT BONUS", t->bonus, '+', C_LGREEN);
        }
        y += 8;
    }
    if (t->siphon) {
        money(y, "PAYDATA SIPHON", t->siphon, '+', C_CYAN);
        y += 8;
    }
    if (t->won) {
        money(y, "FIXER CUT", t->fixer, '-', C_MGREY);
        money(y += 8, "CREW CUTS", t->crew, '-', C_MGREY);
        y += 8;
    }
    if (t->downs) {
        textf(0, y, C_LRED, "%u DOWN", t->downs);
        money(y += 8, "MEDIVAC", t->medivac, '-', C_LRED);
        y += 8;
    }
    money(y + 8, "NET", in >= out ? in - out : out - in,
          in >= out ? '+' : '-', in >= out ? C_YELLOW : C_LRED);
    if (t->act_done) {
        textf(0, y + 24, C_LGREEN, "ACT %u COMPLETE", t->act_done);
    }
}

void mission_ui_draw(MissionUi *u, const Campaign *c)
{
    int i, rows;

    gfx_noclip();
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, C_BLACK);
    rails(u, c);
    draw_rails(&u->sh);
    if (u->view == MV_HACK) {
        draw_pane(&u->sh);
        return;
    }

    build_menu(u, c);
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    gfx_rect(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H, C_BLACK);
    if (u->view == MV_TALLY) {
        draw_tally(u);
    } else if (u->m.phase == MIS_SCOUT) {
        draw_curb(u, c);
    } else {
        draw_room(u);
        gfx_rect(PANE_X, PANE_Y + FEED_Y - 1, BJ_PANE_W, 1, C_DGREY);
        for (i = 0; i < MU_FEED_LINES; ++i) {
            text(0, FEED_Y + i * 8, u->feed[i],
                 i == MU_FEED_LINES - 1 ? C_WHITE : C_MGREY);
        }
    }

    gfx_rect(PANE_X, PANE_Y + MENU_Y - 1, BJ_PANE_W, 1, C_BLUE);
    if (u->view == MV_FEED) {
        text(0, MENU_Y + 16, "...", C_MGREY);
        text(0, MENU_Y + 32, "ENTER SKIPS", C_DGREY);
    } else {
        rows = u->count < MU_MENU_ROWS ? u->count : MU_MENU_ROWS;
        if (u->cursor < u->scroll) {
            u->scroll = u->cursor;
        }
        if (u->cursor >= u->scroll + rows) {
            u->scroll = (uint8_t)(u->cursor - rows + 1);
        }
        if (u->scroll + rows > u->count) {
            u->scroll = (uint8_t)(u->count - rows);
        }
        for (i = 0; i < rows; ++i) {
            int n = u->scroll + i;

            if (n == u->cursor) {
                gfx_rect(PANE_X, PANE_Y + MENU_Y + i * 8, BJ_PANE_W, 8,
                         C_LBLUE);
            }
            text(0, MENU_Y + i * 8, u->label[n],
                 n == u->cursor ? C_BLACK
                 : u->item[n] == DO_ABORT ? C_LRED : C_WHITE);
        }
    }
    gfx_noclip();
}
