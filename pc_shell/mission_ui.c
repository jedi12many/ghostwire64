/* Running the job on screen. See mission_ui.h; the drawing is in
 * mission_draw.c. */
#include "mission_ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "portrait.h"
#include "hud.h"
#include "sid_audio.h"

/* Short enough for the cam, in CORP_ENEMY_TABLE order. */
static const char *foe_name[PG_ARCHETYPES] = {
    "DOCK GUARD", "WELDER-BOT", "ENFORCER", "LOADER-MECH", "HEAVY",
    "SIEGE DRONE", "ONI MECH",
    "MALL SENTRY", "CAM-DRONE", "OPTIC AGENT", "PULSE-BOT", "SONIC TRPR",
    "STROBE-BOT", "GHOSTBLADE",
    "LAB GUARD", "CHEM-BOT", "BIO-TROOPER", "CYBER-HOUND", "TOXIN GUARD",
    "VAT-BRUTE", "JUGGERNAUT",
    "LOBBY GUARD", "TELLER-BOT", "VLT OFFICER", "SEC-WALKER", "VLT SARGE",
    "BIPEDAL", "CAPTAIN",
    "IRON RONIN", "MIRRORBLADE", "BONE SABER", "DUELIST",
#ifdef PG_SWARM
    "HIVE DRONE"
#endif
};

/* Frames a turn lasts at each speed, at 60 a second. */
static const uint16_t turn_frames[MU_SPEEDS] = { 360, 200, 100, 50 };
static const char *speed_name[MU_SPEEDS] = { "1/2X", "1X", "2X", "4X" };

#define NO_CHOICE  0xFF      /* put the cursor on the top row */
#define DUE_FRAMES 90        /* of the room, before the fight opens */
#define ROOTED_FRAMES 110    /* that the news of a win stays up */

uint16_t mission_ui_turn_frames(const MissionUi *u)
{
    return turn_frames[u->speed];
}

const char *mission_ui_speed_name(const MissionUi *u)
{
    return speed_name[u->speed];
}

const char *mission_ui_hack_name(uint8_t action)
{
    return action == DO_IFF ? "IFF_FLIP"
         : action == DO_OPTIC ? "OPTIC_GLITCH"
         : "SERVO_LOCK";
}

uint8_t mission_ui_page_kind(const Tally *t, uint8_t page)
{
    uint8_t kind;

    for (kind = PAGE_MONEY; kind < PAGE_KINDS; ++kind) {
        if ((kind == PAGE_FINDS && !t->hauls) ||
            (kind == PAGE_LEVELS && !t->levelled && !t->driver_up)) {
            continue;
        }
        if (!page--) {
            break;
        }
    }
    return kind;
}

uint8_t mission_ui_pages(const Tally *t)
{
    uint8_t n = 0;

    while (mission_ui_page_kind(t, n) < PAGE_KINDS) {
        ++n;
    }
    return n;
}

void mission_ui_haul_name(const Campaign *c, const Haul *h, char *buf,
                          int size)
{
    switch (h->kind) {
    case HAUL_CASH:
        snprintf(buf, (size_t)size, GLYPH_YEN "%lu",
                 (unsigned long)campaign_contract_pay(c, h->cash));
        break;
    case HAUL_GEAR:
        snprintf(buf, (size_t)size, "%s", hub_gear_name(h->item));
        break;
    case HAUL_ITEM:
        snprintf(buf, (size_t)size, "%s", hub_item_name(h->item));
        break;
    default:
        snprintf(buf, (size_t)size, "%s", hub_rom_name(h->item));
        break;
    }
}

void mission_ui_spot(const MissionUi *u, uint8_t who, int *x, int *y)
{
    uint8_t cell = who == WHO_TURRET ? MIS_TURRET_CELL
                 : who >= WHO_RIG ? (uint8_t)(who - WHO_RIG)
                                  : MIS_CONSOLE_CELL;

    if (who < MIS_BODIES) {
        *x = u->x[who];
        *y = u->y[who];
        return;
    }
#ifdef MIS_GHOSTS
    if (who >= WHO_GHOST) {
        *x = u->gx[who - WHO_GHOST];
        *y = u->gy[who - WHO_GHOST];
        return;
    }
#endif
    *x = SCENE_CELL_X(cell);
    *y = SCENE_CELL_Y(cell);
    if (who >= WHO_RIG && cell < FIELD_COLS * 4 && !(cell / FIELD_COLS % 3) &&
        mission_place_at(&u->m, u->m.room) == PLACE_GARAGE) {
        *y += 8;                             /* the middle of the car */
    }
}

const char *mission_ui_rig_name(const MissionUi *u, uint8_t kind)
{
    if (kind == RIG_POWER) {
        return "FUSE BOX";
    }
    if (kind == RIG_COOLANT) {
        return "COOLANT";
    }
    switch (mission_place_at(&u->m, u->m.room)) {
    case PLACE_GARAGE:
        return "CAR";
    case PLACE_ALLEY:
    case PLACE_YARD:
    case PLACE_ROOF:
        return "FUEL DRUM";
    default:
        return "BATTERY";
    }
}

/* Where somebody is walking to: their cell, or once the room is won and seen
 * to be won, the crew make for the way on. Whoever found a safe stands by it
 * until it has been tried. */
static void goal(const MissionUi *u, uint8_t who, int *x, int *y)
{
    uint8_t col, row = 0;

    if (who <= WHO_VIP && u->shown >= u->m.events &&
        !(who == WHO_SEAT + u->finder && mission_safe_waiting(&u->m)) &&
        (u->m.phase == MIS_CLEARED || u->m.phase == MIS_WON)) {
        *x = who & 1 ? 180 : 192;
        *y = 30 + who * 12;
        return;
    }
#ifdef MIS_ICONS
    /* Called off: out by the door they came in at, and out of sight. */
    if (who <= WHO_VIP && u->shown >= u->m.events && u->m.aborted) {
#ifdef GW_C64
        *x = -20;                            /* a sprite is wider */
#else
        *x = -14;
#endif
        *y = SCENE_ROW + 32;
        return;
    }
#endif
    /* the middle of their cell, without dividing: this runs all the time */
    col = u->at[who];
    while (col >= FIELD_COLS) {
        col -= FIELD_COLS;
        ++row;
    }
    *x = SCENE_CELL_X(col);
    *y = SCENE_CELL_Y(FIELD_CELL(0, row));
}

static int16_t nearer(int16_t from, int to, int by)
{
    if (from < to) {
        return (int16_t)(from + by > to ? to : from + by);
    }
    return (int16_t)(from - by < to ? to : from - by);
}

#ifdef MIS_GHOSTS
/* Theirs comes out at the top of the pod. */
static int ghost_y(const MissionUi *u, uint8_t i)
{
#ifdef MIS_POD
    if (i && u->haunt[i] == MIS_CONSOLE_CELL) {
        return SCENE_CELL_Y(MIS_CONSOLE_CELL) - 14;
    }
#endif
    return SCENE_CELL_Y(u->haunt[i]);
}
#endif

static void walk(MissionUi *u)
{
    uint8_t i;
    int x, y;

    for (i = 0; i < MIS_BODIES; ++i) {
        int by = u->pace[i] ? u->pace[i] : 2;

        goal(u, i, &x, &y);
        if (u->x[i] != x) {
            u->x[i] = nearer(u->x[i], x, by);
        }
        if (u->y[i] != y) {
            u->y[i] = nearer(u->y[i], y, by);
        }
        if (u->reel[i]) {
            --u->reel[i];
        }
    }
#ifdef MIS_GHOSTS
    for (i = 0; i < GHOST_COUNT; ++i) {      /* straight through the lot */
        u->gx[i] = nearer(u->gx[i], SCENE_CELL_X(u->haunt[i]), 3);
        u->gy[i] = nearer(u->gy[i], ghost_y(u, i), 3);
    }
#endif
}
/* With a pod a ghost does one thing a turn, and some lines say so. */
#ifdef MIS_POD
#define AS_POD(now, was) (now)
#else
#define AS_POD(now, was) (was)
#endif

/* --- words ---------------------------------------------------------------- */

static void say(MissionUi *u, const char *fmt, ...)
{
    va_list ap;

    memmove(u->log[0], u->log[1], sizeof u->log[0] * (MU_LOG - 1));
    va_start(ap, fmt);
    vsnprintf(u->log[MU_LOG - 1], sizeof u->log[0], fmt, ap);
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

static const char *foe_called(const MissionUi *u, uint8_t slot)
{
    return slot < MIS_FOES ? u->names[slot] : "TURRET";
}

static const char *seat_name(const Campaign *c, uint8_t seat, char *buf)
{
    if (seat == MIS_VIP) {
        return "CAPTIVE";
    }
    snprintf(buf, 9, "%.8s", c->squad[seat].name);
    return buf;
}

/* --- what the cam has seen ------------------------------------------------ */

static void catch_up(MissionUi *u, const Campaign *c)
{
    int i;

    for (i = 0; i < MIS_FOES; ++i) {
        u->foe_hp[i] = u->m.foe[i].hp;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        u->seat_hp[i] = c->squad[i].level ? c->squad[i].hp : 0;
    }
    u->turret_hp = u->m.turret_hp;
    u->vip_hp = u->m.vip_hp;
    u->stash_mark = u->m.stash_state;
#ifdef MIS_GHOSTS
    memcpy(u->haunt, u->m.haunt, sizeof u->haunt);
    memcpy(u->signal, u->m.signal, sizeof u->signal);
    if (!u->m.sysop) {
        u->signal[GHOST_OP] = 0;
    }
#endif
#ifdef MIS_POD
    u->gas = u->m.gas;
    u->gas_at = u->m.gas_at;
    u->lights = u->m.lights;
    for (i = 0; i < MIS_FOES; ++i) {
        u->shield[i] = u->m.foe[i].shield;
    }
#endif
    memcpy(u->at, u->m.at, sizeof u->at);
    memcpy(u->ground, u->m.ground, sizeof u->ground);
}

static void take_off(uint8_t *hp, uint8_t dmg)
{
    *hp = *hp > dmg ? (uint8_t)(*hp - dmg) : 0;
}

static uint8_t *seen_seat(MissionUi *u, uint8_t seat)
{
    return seat == MIS_VIP ? &u->vip_hp : &u->seat_hp[seat];
}

/* --- effects -------------------------------------------------------------- */

static Fx *effect_at(MissionUi *u, uint8_t kind, int x0, int y0, int x1,
                     int y1, int color)
{
    static const uint8_t life[] = { 0, 14, 14, 20, 26, 36, 36, 12, 14, 40, 12, 70 };
    int i, use = 0;

    for (i = 0; i < MU_FX; ++i) {
        if (!u->fx[i].kind) {
            use = i;
            break;
        }
        if (u->fx[i].age > u->fx[use].age) {
            use = i;                      /* or push out the oldest */
        }
    }
    u->fx[use].kind = kind;
    u->fx[use].age = 0;
    u->fx[use].life = life[kind];
    u->fx[use].color = (uint8_t)color;
    u->fx[use].value = 0;
    u->fx[use].x0 = (int16_t)x0;
    u->fx[use].y0 = (int16_t)y0;
    u->fx[use].x1 = (int16_t)x1;
    u->fx[use].y1 = (int16_t)y1;
    return &u->fx[use];
}

/* Something the fight leaves lying there. */
static void leaves(MissionUi *u, int x, int y, int kind)
{
    scene_hurt(&u->damage, mission_place_at(&u->m, u->m.room), x, y, kind);
}

static void effect(MissionUi *u, uint8_t kind, uint8_t from, uint8_t to,
                   int color)
{
    int x0, y0, x1, y1;

    mission_ui_spot(u, from, &x0, &y0);
    mission_ui_spot(u, to, &x1, &y1);
    if (kind == FX_MISS) {                /* past the ear */
        x1 += x1 > x0 ? 10 : -10;
        y1 -= 7;
        leaves(u, x1, y1, MARK_HOLE);
    }
    if (kind == FX_SHOT || kind == FX_MISS) {
        leaves(u, x0 + (x1 > x0 ? -5 : 5), y0 + 4, MARK_CASING);
    }
    if (kind == FX_BOOM) {
        leaves(u, x1, y1, MARK_SCORCH);
    }
    effect_at(u, kind, x0, y0, x1, y1, color);
}

/* Somebody is hit: they stagger, and the number floats off them. */
static void hurt(MissionUi *u, uint8_t who, uint8_t dmg)
{
    int x, y;

    mission_ui_spot(u, who, &x, &y);
    if (who < MIS_BODIES) {
        u->reel[who] = 14;
    }
    effect_at(u, FX_HURT, x, y - 8, x, y - 8, C_WHITE)->value = dmg;
}
static uint8_t who_seat(uint8_t seat)
{
    return seat == MIS_VIP ? WHO_VIP : (uint8_t)(WHO_SEAT + seat);
}

static uint8_t who_target(uint8_t target)
{
    return WHO_TARGET(target);
}

/* A blast that reaches the cells beside it: the middle and four corners. */
static void booms(MissionUi *u, int x0, int y0, uint8_t cell, uint8_t kind,
                  int color)
{
    uint8_t k;

    for (k = 0; k < FIELD_CELLS; ++k) {
        uint8_t off = field_dist(k, cell);

        if (off > MIS_BLAST || (off && (k % FIELD_COLS == cell % FIELD_COLS ||
                                    k / FIELD_COLS == cell / FIELD_COLS))) {
            continue;
        }
#ifdef GW_C64
        if (kind == FX_RING && off) {        /* rings are slow to draw there */
            continue;
        }
#endif
        effect_at(u, kind, x0, y0, SCENE_CELL_X(k), SCENE_CELL_Y(k), color);
        if (kind == FX_BOOM) {
            leaves(u, SCENE_CELL_X(k), SCENE_CELL_Y(k), MARK_SCORCH);
        }
    }
    sid_audio_sfx(SID_SFX_EXPLODE);
}

/* A drum, a fuse box or a coolant pipe goes. */
static void gone(MissionUi *u, uint8_t kind, uint8_t cell)
{
    int x = SCENE_CELL_X(cell), y = SCENE_CELL_Y(cell);

    if (u->ground[cell] == CELL_FLOOR) {
        return;                              /* the back end of a car */
    }
    u->ground[cell] = CELL_FLOOR;
    leaves(u, x, y, MARK_RUBBLE);
    if (mission_place_at(&u->m, u->m.room) == PLACE_GARAGE &&
        cell < FIELD_CELLS - FIELD_COLS) {
        u->ground[cell + FIELD_COLS] = CELL_FLOOR;       /* all at once */
        effect_at(u, FX_BOOM, x, y + 16, x, y + 16, C_ORANGE);
        leaves(u, x, y + 16, MARK_SCORCH);
    }
    if (kind == RIG_COOLANT) {
        say(u, "COOLANT EVERYWHERE!");
        effect_at(u, FX_CLOUD, x, y, x, y, C_CYAN);
        sid_audio_sfx(SID_SFX_GLITCH);
    } else {
        say(u, "THE %s BLOWS!", mission_ui_rig_name(u, kind));
        if (kind == RIG_FUEL) {
            booms(u, x, y, cell, FX_BOOM, C_ORANGE);
            flash(u, C_ORANGE);
        } else {
            effect_at(u, FX_RING, x, y, x, y, C_LBLUE);
            effect_at(u, FX_CHIP, x, y, x, y, C_YELLOW);
            sid_audio_sfx(SID_SFX_GLITCH);
        }
    }
}

#ifdef MIS_GHOSTS
/* What one ghost has done to the other, or to the room. */
static void tell_ghost(MissionUi *u, const MisEvent *e)
{
    uint8_t it = (uint8_t)(WHO_GHOST + !e->a);        /* who it was done to */
    int x, y, x1, y1;

    switch (e->type) {
    case EV_DRIFT:
        u->haunt[e->a] = e->v;
        break;
    case EV_GHOST:
        mission_ui_spot(u, (uint8_t)(WHO_GHOST + e->a), &x, &y);
        mission_ui_spot(u, it, &x1, &y1);
        if (e->b == DO_JOLT) {
            say(u, e->a ? "THE SYS-OP JOLTS YOU -%u"
                        : "YOU JOLT THE SYS-OP -%u", e->v);
            effect_at(u, FX_SHOT, x, y, x1, y1, e->a ? C_PURPLE : C_CYAN);
            effect_at(u, FX_HACK, x1, y1, x1, y1, e->a ? C_LRED : C_CYAN);
        } else if (e->b == DO_SNARE) {
            say(u, e->a ? "THE SYS-OP HAS YOUR GHOST SNARED."
                        : "THE SYS-OP IS SNARED FOR A TURN.");
            effect_at(u, FX_RING, x1, y1, x1, y1, C_YELLOW);
        } else {
            say(u, e->a ? "THE SYS-OP THROWS YOU BACK -%u"
                        : "YOU THROW THE SYS-OP BACK -%u", e->v);
            effect_at(u, FX_RING, x, y, x, y, C_WHITE);
        }
        take_off(&u->signal[!e->a], e->v);
        if (e->v) {
            hurt(u, it, e->v);
        }
        if (e->a) {
            flash(u, C_PURPLE);
        }
        sid_audio_sfx(e->b == DO_SHOVE ? SID_SFX_DASH : SID_SFX_GLITCH);
        break;
    case EV_UNDO:
        say(u, e->v ? "THE SYS-OP CUTS YOUR HACK ON %s."
                    : "THE SYS-OP GETS %s GOING AGAIN.",
            foe_called(u, e->a));
        effect(u, FX_HACK, who_target(e->a), who_target(e->a), C_PURPLE);
        sid_audio_sfx(SID_SFX_GLITCH);
        break;
    case EV_TAMPER:
        say(u, "THE SYS-OP SETS OFF THE %s!",
            mission_ui_rig_name(u, RIG_KIND(u->ground[e->b])));
        effect(u, FX_HACK, (uint8_t)(WHO_RIG + e->b),
               (uint8_t)(WHO_RIG + e->b), C_PURPLE);
        break;
    case EV_DARE:
        say(u, "THE SYS-OP WANTS A DUEL. TAKE IT?");
        flash(u, C_PURPLE);
        u->numb = 30;                        /* a yes has to be meant */
        break;
    default:
        say(u, "YOU TURN THEM DOWN. -%u SIGNAL", e->v);
        take_off(&u->signal[GHOST_YOU], e->v);
        hurt(u, WHO_GHOST + GHOST_YOU, e->v);
        break;
    }
}
#endif

#ifdef MIS_POD
/* The crew at the pod, and yours. */
static void tell_pod(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[10];

    if (e->type == EV_BACK_IN) {
        say(u, "THE LOCK IS OFF: YOU ARE BACK IN. +%u", e->v);
        u->signal[GHOST_YOU] = e->v;
        effect(u, FX_RING, WHO_GHOST + GHOST_YOU, WHO_GHOST + GHOST_YOU,
               C_CYAN);
        return;
    }
    if (e->type == EV_CHARGE) {
        say(u, "%s PUTS THE CHARGE ON THE POD!", seat_name(c, e->a, who));
        effect(u, FX_BOOM, WHO_CONSOLE, WHO_CONSOLE, C_ORANGE);
        sid_audio_sfx(SID_SFX_EXPLODE);
        return;
    }
    if (e->type == EV_PROTO) {
        say(u, "IN THE POD, A PROTOTYPE: %s",
            hub_gear_name(u->m.haul[e->b].item));
        effect(u, FX_RING, WHO_CONSOLE, WHO_CONSOLE, C_YELLOW);
        sid_audio_sfx(SID_SFX_DASH);
        return;
    }
    if (e->type == EV_MELT) {
        say(u, "THE POD'S ARMOR MELTS. IT SOAKS %u NOW.", e->v);
        effect(u, FX_HACK, WHO_CONSOLE, WHO_CONSOLE, C_LGREEN);
        effect(u, FX_RING, WHO_CONSOLE, WHO_CONSOLE, C_LGREEN);
        sid_audio_sfx(SID_SFX_GLITCH);
        return;
    }
    if (e->a != MIS_NONE) {
        effect(u, e->b ? FX_MISS : FX_SHOT, e->a, WHO_CONSOLE,
               e->b ? C_MGREY : C_YELLOW);
        sid_audio_sfx(SID_SFX_SHOT);
    }
    if (e->b) {
        say(u, "%s MISSES THE POD", seat_name(c, e->a, who));
        return;
    }
    if (e->a == MIS_NONE) {
        say(u, "IT GETS INTO THE POD! SYS-OP -%u", e->v);
    } else {
        say(u, "%s HITS THE POD: SYS-OP -%u", seat_name(c, e->a, who), e->v);
    }
    effect(u, FX_CHIP, WHO_CONSOLE, WHO_CONSOLE, C_WHITE);
    take_off(&u->signal[GHOST_OP], e->v);
    hurt(u, WHO_CONSOLE, e->v);
}
#endif

#ifdef MIS_POD
const OpGearText OP_GEAR[GEAR_KINDS_OP] = {
    { 0, 0, "", "", "", "", "A SYS-OP IN THE LAST ROOM", { "", "" },
      { "", "" } },
    { IC_CLOUD, C_ORANGE, "VENT", "CLEARS GAS", "GAS", "WATCH FOR GAS.",
      "A SYS-OP WITH GAS IN THERE", { "CLEARS THE GAS. IT", "" },
      { "THEY HAVE GAS. VENT IT, OR", "WALK THE CREW OUT OF IT." } },
    { IC_BOT, C_CYAN, "CRASH", "ALL DRONES", "DRONES", "WATCH FOR DRONES.",
      "A SYS-OP WITH DRONES",
      { "EVERY DRONE OF THEIRS", "FALLS OUT OF THE AIR." },
      { "THEY HAVE DRONES. CRASH", "THEM, OR SHOOT THEM DOWN." } },
    { IC_ARMOR, C_LBLUE, "BREAK", "ALL SHIELDS", "SHIELDS",
      "WATCH FOR SHIELDS.", "A SYS-OP WITH SHIELDS",
      { "EVERY SHIELD ROUND", "THEIR GUARDS IS GONE." },
      { "THEY SHIELD THE GUARDS.", "BREAK THEM, OR USE AN EMP." } },
    { IC_EYE, C_YELLOW, "DIM", "THE LIGHTS", "LIGHTS",
      "WATCH FOR THE LIGHTS.", "A SYS-OP WITH FLOODLIGHTS",
      { "THE LIGHTS GO OUT, AND", "THE CREW CAN AIM AGAIN." },
      { "THEIR LIGHTS BLIND. DIM", "THEM, OR GO BEHIND A WALL." } },
    { IC_SKULL, C_PURPLE, "PURGE", "ALL OF IT", "LOT",
      "THEY HAVE IT ALL IN HERE.", "A SYS-OP WITH ALL OF IT",
      { "EVERYTHING THEY HAVE", "RUNNING GOES DEAD." },
      { "GAS, DRONES, SHIELDS AND", "LIGHTS. PURGE WHAT IS ON." } }
};

/* What the Sys-Op has in the room, and what comes of it. */
static void tell_gear(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[10];
    int x, y;

    switch (e->type) {
    case EV_GAS:
        say(u, "GAS! GET THE CREW OUT OF IT.");
        u->gas = MIS_GAS_TURNS;
        u->gas_at = e->b;
        x = SCENE_CELL_X(e->b);
        y = SCENE_CELL_Y(e->b);
        effect_at(u, FX_RING, x, y, x, y, C_ORANGE);
        flash(u, C_PURPLE);
        sid_audio_sfx(SID_SFX_DASH);
        break;
    case EV_CHOKE:
        say(u, "%s BREATHES GAS -%u", seat_name(c, e->b, who), e->v);
        take_off(seen_seat(u, e->b), e->v);
        hurt(u, who_seat(e->b), e->v);
        break;
    case EV_CLEAR:
        if (e->b == GEAR_WARD) {
            say(u, e->a ? "YOU BREAK THEIR SHIELDS."
                        : "THEIR SHIELDS GIVE OUT.");
            memset(u->shield, 0, sizeof u->shield);
            break;
        }
        if (e->b == GEAR_LIGHTS) {
            say(u, e->a ? "YOU KILL THE LIGHTS." : "THE LIGHTS GO OUT.");
            u->lights = 0;
            break;
        }
        say(u, e->a ? "THE VENTS OPEN. THE GAS IS GONE."
                    : "THE GAS THINS OUT.");
        if (e->a) {
            x = SCENE_CELL_X(u->gas_at);
            y = SCENE_CELL_Y(u->gas_at);
            effect_at(u, FX_RING, x, y, x, y, C_CYAN);
        }
        u->gas = 0;
        break;
    case EV_WARD:
        say(u, "SHIELDS! EVERY GUARD HAS ONE.");
        for (x = 0; x < MIS_GUARDS; ++x) {
            if (u->foe_hp[x]) {
                u->shield[x] = e->v;
                effect(u, FX_RING, who_target(x), who_target(x), C_LBLUE);
            }
        }
        flash(u, C_PURPLE);
        sid_audio_sfx(SID_SFX_DASH);
        break;
    case EV_BLOCK:
        take_off(&u->shield[e->b], e->v);
        if (e->a < CAM_SQUAD_MAX) {
            say(u, "%s HITS A SHIELD -%u", seat_name(c, e->a, who), e->v);
            effect(u, FX_SHOT, who_seat(e->a), who_target(e->b), C_YELLOW);
            sid_audio_sfx(SID_SFX_SHOT);
        }
        effect(u, FX_CHIP, who_target(e->b), who_target(e->b), C_LBLUE);
        if (!u->shield[e->b]) {
            say(u, "%s LOSES THEIR SHIELD.", u->names[e->b]);
            effect(u, FX_RING, who_target(e->b), who_target(e->b), C_WHITE);
        }
        break;
    case EV_LIGHTS:
        say(u, "LIGHTS! THE CREW CAN'T AIM IN THAT.");
        u->lights = 1;
        flash(u, C_PURPLE);
        sid_audio_sfx(SID_SFX_DASH);
        break;
    case EV_LAUNCH:
        say(u, "THE POD LAUNCHES %u DRONES!", e->v);
        effect(u, FX_RING, WHO_CONSOLE, WHO_CONSOLE, C_CYAN);
        flash(u, C_PURPLE);
        sid_audio_sfx(SID_SFX_DASH);
        break;
    default:
        say(u, "THE DRONES DROP OUT OF THE AIR.");
        effect(u, FX_RING, WHO_CONSOLE, WHO_CONSOLE, C_LGREEN);
        sid_audio_sfx(SID_SFX_GLITCH);
        break;
    }
}
#endif

/* One thing that happened: the line, the picture and the noise. In three parts,
 * the last of them first, as one would take two thirds of what the C64 keeps of
 * the program at a time. Here the room and how the job goes. */
static void tell_room(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[10];

    switch (e->type) {
    case EV_ROOM_CLEAR:
        say(u, "ROOM CLEAR");
        break;
    case EV_SEARCH:
        say(u, "THE CREW TURNS THE ROOM OVER.");
        break;
    case EV_NOTHING:
        say(u, "%s FINDS NOTHING.", seat_name(c, e->a, who));
        break;
    case EV_FOUND:
        u->finder = e->a;
        u->stash_mark = STASH_FOUND;
        say(u, e->v == STASH_SAFE ? "%s FINDS A SAFE! CRACK IT?"
                                  : "%s FINDS A LOCKER!",
            seat_name(c, e->a, who));
        effect_at(u, FX_RING, SCENE_CELL_X(e->b), SCENE_CELL_Y(e->b),
                  SCENE_CELL_X(e->b), SCENE_CELL_Y(e->b), C_YELLOW);
        flash(u, C_YELLOW);
        break;
    case EV_OPENED: {
        char what[24];

        u->stash_mark = STASH_OPEN;
        mission_ui_haul_name(c, &u->m.haul[e->b], what, sizeof what);
        if (e->a == MIS_NONE) {
            say(u, "SAFE OPEN: %s", what);
        } else {
            say(u, "%s PICKS IT: %s", seat_name(c, e->a, who), what);
        }
        sid_audio_sfx(SID_SFX_DASH);
        flash(u, C_LGREEN);
        break;
    }
    case EV_STUCK:
        u->stash_mark = STASH_JAMMED;
        if (e->a == MIS_NONE) {
            say(u, "THE SAFE SEALS. TRACE %u%%.", c->trace);
            sid_audio_sfx(SID_SFX_GLITCH);
            flash(u, C_LRED);
        } else {
            say(u, "%s CAN'T BEAT THE LOCK.", seat_name(c, e->a, who));
        }
        break;
    case EV_VAULT:
        say(u, e->v == 1 ? "VAULT CPU SIPHONED" : "LOOT-MULE HAULS HALF");
        break;
#ifdef MIS_ORDERS
    case EV_THROW: {
        int x0, y0, emp = e->v == ORD_EMP;

        say(u, "%s: %s", seat_name(c, e->a, who),
            emp ? "EMP OUT!" : "FRAG OUT!");
        mission_ui_spot(u, who_seat(e->a), &x0, &y0);
        booms(u, x0, y0, e->b, emp ? FX_RING : FX_BOOM,
              emp ? C_LBLUE : C_ORANGE);
        break;
    }
#endif
    case EV_BLAST:
        if (e->a >= MIS_BODIES) {
            say(u, "THE BLAST HITS TURRET -%u", e->v);
            take_off(&u->turret_hp, e->v);
        } else if (e->a >= MIS_BODY_FOE) {
            say(u, "THE BLAST HITS %s -%u", u->names[e->a - MIS_BODY_FOE],
                e->v);
            take_off(&u->foe_hp[e->a - MIS_BODY_FOE], e->v);
        } else {
            say(u, "%s IS CAUGHT IN IT! -%u", seat_name(c, e->a, who), e->v);
            take_off(seen_seat(u, e->a), e->v);
        }
        hurt(u, e->a, e->v);                /* bodies are numbered as WHO_* */
        break;
#ifdef MIS_ORDERS
    case EV_DOWN:
        say(u, "%s KEEPS DOWN.", seat_name(c, e->a, who));
        break;
#endif
    case EV_WIPE:
        say(u, "THE CREW IS DOWN. NO ONE ANSWERS.");
        flash(u, C_LRED);
        break;
    case EV_ABORT:
        say(u, "PULLING THEM OUT");
        break;
    default:
        break;
    }
}

/* What goes off, the net and the ghosts. */
static void tell_net(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[10];

    switch (e->type) {
    case EV_SHOT_RIG:                       /* a body is numbered as WHO_* */
        say(u, e->v ? "%s HITS THE %s" : "%s MISSES THE %s",
            e->a >= WHO_FOE ? u->names[e->a - WHO_FOE]
                            : seat_name(c, e->a, who),
            mission_ui_rig_name(u, RIG_KIND(u->ground[e->b])));
        effect(u, e->v ? FX_SHOT : FX_MISS, e->a, (uint8_t)(WHO_RIG + e->b),
               !e->v ? C_MGREY : e->a >= WHO_FOE ? C_LRED : C_YELLOW);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_RIG:
        gone(u, e->a, e->b);
        break;
    case EV_SHORT:
        say(u, "%s SHORTS OUT", e->a < MIS_BODIES
            ? u->names[e->a - MIS_BODY_FOE] : "TURRET");
        effect(u, FX_HACK, e->a, e->a, C_LBLUE);
        break;
    case EV_FOG:
        say(u, "%s CAN'T SEE!", e->a >= MIS_BODY_FOE
            ? u->names[e->a - MIS_BODY_FOE] : seat_name(c, e->a, who));
        break;
    case EV_SWEEP:
        say(u, "CORPORATE SWEEPERS! TRACE +%d", MIS_SWEEP_TRACE);
        flash(u, C_LRED);
        break;
    case EV_SURGE: {
        int i;

        for (i = 0; i < MIS_FOES; ++i) {
            if (u->foe_hp[i]) {
                int hp = u->foe_hp[i] + e->v;

                u->foe_hp[i] = (uint8_t)(hp > u->m.foe[i].max_hp
                                         ? u->m.foe[i].max_hp : hp);
            }
        }
        say(u, "THE VATS KNIT THEM BACK. +%u", e->v);
        flash(u, C_PURPLE);
        break;
    }
    case EV_ROOTED:
        say(u, "THE SYS-OP IS BEATEN!");
        say(u, u->m.rule == RULE_SURGE ? "THE VAT FEED IS CUT."
                                       : "THE SYSTEM IS YOURS.");
        if (u->m.phase == MIS_COMBAT
#ifdef MIS_POD
            && !mission_room_quiet(&u->m)
#endif
            ) {
            say(u, "NOW THE CREW HAS TO CLEAR THE ROOM.");
        }
#ifdef MIS_GHOSTS
        say(u, "+%u MU OF THEIR RAM.", e->v);
        u->signal[GHOST_OP] = 0;
        effect(u, FX_POP, WHO_GHOST + GHOST_OP, WHO_GHOST + GHOST_OP, C_WHITE);
#endif
#ifdef MIS_ICONS
        u->rooted = ROOTED_FRAMES;
#endif
        effect(u, FX_HACK, WHO_CONSOLE, WHO_CONSOLE, C_LGREEN);
        flash(u, C_LGREEN);
        break;
    case EV_LOCKED_OUT:
#ifdef MIS_GHOSTS
        say(u, "LOCKED OUT! NO MORE HACKS IN HERE.");
        say(u, "THEY KEEP HALF THE PAY.");
        say(u, "THE CREW FIGHTS ON.");
#ifdef MIS_ORDERS
        u->deck = 0;                         /* nothing to do from in there */
        u->chosen = NO_CHOICE;
#endif
#ifdef MIS_ICONS
        u->rooted = ROOTED_FRAMES;
#endif
#else
        say(u, "LOCKED OUT! THE HACK HAS FAILED.");
        say(u, "NO SYSTEM, NO JOB. THE CREW PULLS OUT.");
#endif
#ifdef MIS_GHOSTS
        u->signal[GHOST_YOU] = 0;
        effect(u, FX_POP, WHO_GHOST, WHO_GHOST, C_WHITE);
#endif
        effect(u, FX_FAIL, WHO_CONSOLE, WHO_CONSOLE, C_LRED);
        flash(u, C_LRED);
        sid_audio_sfx(SID_SFX_GLITCH);
        break;
#ifdef MIS_GHOSTS
    case EV_DRIFT:
    case EV_GHOST:
    case EV_UNDO:
    case EV_TAMPER:
    case EV_DARE:
    case EV_REFUSE:
        tell_ghost(u, e);
        break;
#ifdef MIS_POD
    case EV_POD:
    case EV_MELT:
    case EV_BACK_IN:
    case EV_CHARGE:
    case EV_PROTO:
        tell_pod(u, c, e);
        break;
    case EV_GAS:
    case EV_CHOKE:
    case EV_CLEAR:
    case EV_LAUNCH:
    case EV_CRASH:
    case EV_WARD:
    case EV_BLOCK:
    case EV_LIGHTS:
        tell_gear(u, c, e);
        break;
#endif
    case EV_DAZZLE:
        say(u, "THE SYS-OP BLINDS %s.", seat_name(c, e->a, who));
        effect(u, FX_HACK, e->a, e->a, C_PURPLE);
        sid_audio_sfx(SID_SFX_GLITCH);
        break;
    case EV_ROUND:
        say(u, e->a ? "DUEL WON. SYS-OP -%u"
                    : "DUEL LOST. YOU -%u", e->v);
        take_off(&u->signal[e->a ? GHOST_OP : GHOST_YOU], e->v);
        hurt(u, (uint8_t)(WHO_GHOST + (e->a ? GHOST_OP : GHOST_YOU)), e->v);
        flash(u, e->a ? C_LGREEN : C_LRED);
        break;
#else
    case EV_ROUND:
        say(u, e->a ? "ROUND TO YOU. THE SYS-OP REBOOTS."
                    : "ROUND LOST. YOUR DECK REBOOTS.");
        say(u, "CREW HOLDS THE DOOR: %u TURN%s.", e->v,
            e->v > 1 ? "S" : "");
        break;
#endif
    case EV_PHASE_TWO:
#ifdef MIS_GHOSTS
        u->signal[GHOST_OP] = u->m.signal[GHOST_OP];
        u->haunt[GHOST_OP] = MIS_CONSOLE_CELL;
        u->gx[GHOST_OP] = SCENE_CELL_X(MIS_CONSOLE_CELL);
        u->gy[GHOST_OP] = (int16_t)ghost_y(u, GHOST_OP);
#ifdef MIS_POD
        u->podded = 1;
#endif
#endif
        say(u, "BLACK ICE ARCHITECT ON THE LINE: SEC 10");
#ifdef MIS_POD
        say(u, "%s", OP_GEAR[mission_gear(u->m.sysop)].watch);
#endif
        flash(u, C_PURPLE);
        break;
    default:
        tell_room(u, c, e);
        break;
    }
}

/* Who shoots at whom, and how they are. */
static void tell(MissionUi *u, const Campaign *c, const MisEvent *e)
{
    char who[10];
    uint8_t i;

    switch (e->type) {
    case EV_SHOT:
        say(u, "%s HITS %s -%u", seat_name(c, e->a, who), u->names[e->b],
            e->v);
        take_off(&u->foe_hp[e->b], e->v);
        effect(u, FX_SHOT, who_seat(e->a), who_target(e->b), C_YELLOW);
        hurt(u, who_target(e->b), e->v);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_MISS:
        say(u, "%s MISSES", seat_name(c, e->a, who));
        effect(u, FX_MISS, who_seat(e->a), who_target(e->b), C_MGREY);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_JAM:
        say(u, "%s: GUN JAMMED", seat_name(c, e->a, who));
        break;
    case EV_EMP:
        say(u, "%s: EMP ON %s", seat_name(c, e->a, who), u->names[e->b]);
        take_off(&u->foe_hp[e->b], e->v);
        effect(u, FX_RING, who_seat(e->a), who_target(e->b), C_LBLUE);
        hurt(u, who_target(e->b), e->v);
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_FRAG:
        say(u, "%s: FRAG OUT!", seat_name(c, e->a, who));
        for (i = 0; i < MIS_FOES; ++i) {
            if (u->foe_hp[i]) {
#ifdef MIS_POD
                take_off(&u->foe_hp[i], e->v > u->shield[i]
                         ? (uint8_t)(e->v - u->shield[i]) : 0);
#else
                take_off(&u->foe_hp[i], e->v);
#endif
                effect(u, FX_BOOM, who_seat(e->a), who_target(i), C_ORANGE);
                hurt(u, who_target(i), e->v);
            }
        }
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_SHOT_TURRET:
        say(u, "%s HITS TURRET -%u", seat_name(c, e->a, who), e->v);
        take_off(&u->turret_hp, e->v);
        effect(u, FX_SHOT, who_seat(e->a), WHO_TURRET, C_YELLOW);
        hurt(u, WHO_TURRET, e->v);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_FOE_DOWN:
        say(u, "%s DOWN", u->names[e->b]);
        u->foe_hp[e->b] = 0;
        effect(u, FX_POP, who_target(e->b), who_target(e->b), C_WHITE);
        {
            int x, y;

            mission_ui_spot(u, who_target(e->b), &x, &y);
            leaves(u, x, y, u->m.foe[e->b].is_tech ? MARK_OIL : MARK_BLOOD);
        }
        break;
    case EV_TURRET_DOWN:
        say(u, "TURRET DESTROYED");
        u->turret_hp = 0;
        effect(u, FX_BOOM, WHO_TURRET, WHO_TURRET, C_ORANGE);
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_FOE_HIT:
        say(u, "%s HITS %s -%u", u->names[e->a], seat_name(c, e->b, who),
            e->v);
        take_off(seen_seat(u, e->b), e->v);
        if (mission_melee(u->m.foe[e->a].archetype)) {
            effect(u, FX_SLASH, who_target(e->a), who_seat(e->b), C_WHITE);
            sid_audio_sfx(SID_SFX_DASH);
        } else {
            effect(u, FX_SHOT, who_target(e->a), who_seat(e->b), C_LRED);
            sid_audio_sfx(SID_SFX_SHOT);
        }
        hurt(u, who_seat(e->b), e->v);
        break;
    case EV_FOE_MISS:
        say(u, "%s MISSES", u->names[e->a]);
        if (mission_melee(u->m.foe[e->a].archetype)) {
            effect(u, FX_SLASH, who_target(e->a), who_seat(e->b), C_MGREY);
            sid_audio_sfx(SID_SFX_DASH);
        } else {
            effect(u, FX_MISS, who_target(e->a), who_seat(e->b), C_MGREY);
            sid_audio_sfx(SID_SFX_SHOT);
        }
        break;
    case EV_TURRET_HIT:
        say(u, "TURRET HITS %s -%u", seat_name(c, e->b, who), e->v);
        take_off(seen_seat(u, e->b), e->v);
        effect(u, FX_SHOT, WHO_TURRET, who_seat(e->b), C_LRED);
        hurt(u, who_seat(e->b), e->v);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_SEAT_DOWN:
        say(u, "%s IS DOWN!", seat_name(c, e->b, who));
        *seen_seat(u, e->b) = 0;
        effect(u, FX_POP, who_seat(e->b), who_seat(e->b), C_LRED);
        {
            int x, y;

            mission_ui_spot(u, who_seat(e->b), &x, &y);
            leaves(u, x, y, MARK_BLOOD);
        }
        flash(u, C_LRED);
        break;
    case EV_PAYLOAD:
        say(u, "PAYLOAD: %s.PKG!", hub_payload_name(e->a));
        flash(u, C_CYAN);
        sid_audio_sfx(SID_SFX_DASH);
        break;
    case EV_SEALED:
        say(u, "%s IS SEALED OUT.", u->names[e->b]);
        u->foe_hp[e->b] = 0;
        effect(u, FX_RING, who_target(e->b), who_target(e->b), C_CYAN);
        break;
    case EV_CYBER:
        if (e->b == CYB_HEART) {
            say(u, "%s: SECOND HEART KICKS IN!", seat_name(c, e->a, who));
            *seen_seat(u, e->a) = e->v;
            effect(u, FX_RING, who_seat(e->a), who_seat(e->a), C_LRED);
            flash(u, C_LRED);
        } else if (e->b == CYB_BLADES) {
            say(u, "%s: ARM BLADES! %s -%u", seat_name(c, e->a, who),
                u->names[e->v], MIS_BLADE_DMG);
            take_off(&u->foe_hp[e->v], MIS_BLADE_DMG);
            effect(u, FX_SLASH, who_seat(e->a), who_target(e->v), C_CYAN);
            hurt(u, who_target(e->v), MIS_BLADE_DMG);
        } else {
            say(u, e->b == CYB_WIRE ? "%s: REFLEX WIRE!" : "%s: KILL CHIP!",
                seat_name(c, e->a, who));
            effect(u, FX_RING, who_seat(e->a), who_seat(e->a), C_CYAN);
        }
        sid_audio_sfx(SID_SFX_DASH);
        break;
    case EV_HIDE:
        say(u, "%s IS HURT: TAKING COVER.", seat_name(c, e->a, who));
        break;
    case EV_PATCH:
        say(u, "MEDIC PATCHES UP %s.", seat_name(c, e->b, who));
        *seen_seat(u, e->b) = e->v;
        effect(u, FX_RING, who_seat(e->b), who_seat(e->b), C_LGREEN);
        break;
    case EV_REVIVE:
        say(u, e->a ? "%s IS PATCHED UP." : "MEDIC: %s IS BACK UP!",
            seat_name(c, e->b, who));
        *seen_seat(u, e->b) = e->v;
        effect(u, FX_RING, who_seat(e->b), who_seat(e->b), C_LGREEN);
        flash(u, C_LGREEN);
        break;
    case EV_HACK_OK:
        flash(u, C_LGREEN);
        sid_audio_sfx(SID_SFX_DASH);
        say(u, "%s ON %s: %u, IN!", mission_ui_hack_name(e->v),
            foe_called(u, e->a), e->b);
        effect(u, FX_HACK, who_target(e->a), who_target(e->a), C_LGREEN);
        break;
    case EV_HACK_FAIL:
        flash(u, C_LRED);
        sid_audio_sfx(SID_SFX_GLITCH);
        say(u, "%s ON %s: %u, DENIED", mission_ui_hack_name(e->v),
            foe_called(u, e->a), e->b);
        effect(u, FX_FAIL, who_target(e->a), who_target(e->a), C_LRED);
        break;
    case EV_HACK_LOST:
        say(u, "%s IS GONE. RAM RETURNED.", foe_called(u, e->a));
        break;
    case EV_TURNCOAT:
        say(u, "OUR TURRET HITS %s -%u", u->names[e->b], e->v);
        take_off(&u->foe_hp[e->b], e->v);
        effect(u, FX_SHOT, WHO_TURRET, who_target(e->b), C_LGREEN);
        hurt(u, who_target(e->b), e->v);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_WAVE:
        snprintf(u->names[e->b], sizeof u->names[0], "%s",
                 foe_name[u->m.foe[e->b].archetype]);
        u->foe_hp[e->b] = u->m.foe[e->b].hp;
        /* in through the far door, and on to where they are needed */
        u->at[WHO_FOE + e->b] = e->v;
        u->x[WHO_FOE + e->b] = BJ_PANE_W - 6;
        u->y[WHO_FOE + e->b] = (int16_t)SCENE_CELL_Y(e->v);
        u->pace[WHO_FOE + e->b] = 2;
#ifdef MIS_POD
        if (e->b >= MIS_GUARDS) {        /* or up out of the pod */
            u->x[WHO_FOE + e->b] = (int16_t)SCENE_CELL_X(MIS_CONSOLE_CELL);
            u->y[WHO_FOE + e->b] = (int16_t)SCENE_CELL_Y(MIS_CONSOLE_CELL);
            break;
        }
#endif
        say(u, e->a ? "THE SYS-OP LETS IN: %s" : "BACKUP: %s",
            u->names[e->b]);
        break;
    case EV_MOVE:
        u->at[e->a] = e->v;
        break;
    case EV_COVER: {
        int x = SCENE_CELL_X(e->b), y = SCENE_CELL_Y(e->b);

        u->ground[e->b] = e->v;
        effect_at(u, FX_CHIP, x, y, x, y, C_ORANGE);
        if (!e->v) {
            leaves(u, x, y, MARK_RUBBLE);
            say(u, "COVER SHOT TO PIECES");
        } else if (e->v >= CELL_RIG) {
            say(u, "THE %s IS HIT!", mission_ui_rig_name(u, RIG_KIND(e->v)));
        }
        break;
    }
    default:
        tell_net(u, c, e);
        break;
    }
}

static void tell_next(MissionUi *u, const Campaign *c)
{
    tell(u, c, &u->m.event[u->shown++]);
    if (u->shown >= u->m.events) {
        catch_up(u, c);
    }
}

static void finish_playback(MissionUi *u, const Campaign *c)
{
    while (u->shown < u->m.events) {
        tell_next(u, c);
    }
    catch_up(u, c);
}

/* --- targets -------------------------------------------------------------- */

static uint8_t standing(const MissionUi *u, uint8_t target)
{
    if (target == MIS_TGT_TURRET) {
        return u->m.turret_hp != 0;
    }
#ifdef MIS_GHOSTS
    if (target == MIS_TGT_OP) {
        return u->m.sysop && !mission_locked_out(&u->m);
    }
#endif
    return target < MIS_FOES && u->m.foe[target].hp != 0;
}

static void keep_target(MissionUi *u)
{
    uint8_t i;

    if (standing(u, u->target)) {
        return;
    }
    u->target = MIS_NONE;
    for (i = 0; i <= MIS_TGT_TURRET; ++i) {
        if (standing(u, i)) {
            u->target = i;
            u->chosen = NO_CHOICE;
            return;
        }
    }
#ifdef MIS_GHOSTS
    if (standing(u, MIS_TGT_OP)) {
        u->target = MIS_TGT_OP;
        u->chosen = NO_CHOICE;
    }
#endif
}

static void aim(MissionUi *u, uint8_t target)
{
    if (u->target != target && standing(u, target)) {
        u->target = target;
        u->chosen = NO_CHOICE;
        u->confirm = 0;
    }
}

#ifdef MIS_GHOSTS
#define LAST_TARGET (MIS_TGT_TURRET + 1)     /* that is their ghost */
#define NTH_TARGET(n) \
    ((uint8_t)((n) > MIS_TGT_TURRET ? MIS_TGT_OP : (n)))
#else
#define LAST_TARGET MIS_TGT_TURRET
#define NTH_TARGET(n) ((uint8_t)(n))
#endif

static void cycle_target(MissionUi *u, int step)
{
    int i, t = u->target <= MIS_TGT_TURRET ? u->target : 0;

#ifdef MIS_GHOSTS
    if (u->target == MIS_TGT_OP) {
        t = LAST_TARGET;
    }
#endif
    for (i = 0; i <= LAST_TARGET; ++i) {
        t = (t + step + LAST_TARGET + 1) % (LAST_TARGET + 1);
        if (standing(u, NTH_TARGET(t))) {
            aim(u, NTH_TARGET(t));
            return;
        }
    }
}

/* --- the command list ----------------------------------------------------- */

static void row(MissionUi *u, int cmd, int dim, const char *fmt, ...)
{
    va_list ap;

    if (u->count >= MU_CMDS) {
        return;
    }
    u->cmd[u->count] = (uint8_t)cmd;
    u->dim[u->count] = (uint8_t)dim;
    va_start(ap, fmt);
    vsnprintf(u->label[u->count], sizeof u->label[0], fmt, ap);
    va_end(ap);
    ++u->count;
}

/* A quick-hack that fits this target, whether or not it can go right now. */
static int fits(const MissionUi *u, const Campaign *c, uint8_t action)
{
    static const uint8_t rom[] = {
        0, ROM_IFF_FLIP, ROM_OPTIC_GLITCH, ROM_SERVO_LOCK
    };

    if (!(c->deck.roms & (1u << rom[action]))) {
        return 0;
    }
    if (u->target == MIS_TGT_TURRET) {
        return action != DO_OPTIC && !u->m.turret_ours;
    }
    if (u->target >= MIS_FOES) {
        return 0;
    }
    return action == (u->m.foe[u->target].is_tech ? DO_SERVO : DO_OPTIC);
}

static int uploading_to(const MissionUi *u, uint8_t target)
{
    int i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (u->m.up[i].action && u->m.up[i].target == target) {
            return 1;
        }
    }
    return 0;
}

static int any_fit(const MissionUi *u, const Campaign *c)
{
    return fits(u, c, DO_IFF) || fits(u, c, DO_SERVO) ||
           fits(u, c, DO_OPTIC);
}

/* Why there is nothing to upload to this target. */
static const char *no_hack(const MissionUi *u)
{
    if (u->target == MIS_TGT_TURRET) {
        return u->m.turret_ours ? "THE TURRET IS YOURS" : "NO ROM FOR A TURRET";
    }
    return u->m.foe[u->target].is_tech ? "NO SERVO_LOCK ROM"
                                       : "NO OPTIC_GLITCH ROM";
}

#ifdef MIS_GHOSTS
/* What your ghost can do to theirs, and if it can't just now, why. */
static void ghost_rows(MissionUi *u, const Campaign *c)
{
    static const char *const name[] = { "JOLT",
#ifdef MIS_POD
        "MELT",
#endif
        "SNARE", "SHOVE", "DUEL" };
    static const uint8_t what[] = { DO_JOLT,
#ifdef MIS_POD
        DO_MELT,
#endif
        DO_SNARE, DO_SHOVE, DO_DUEL };
    const Mission *m = &u->m;
    uint8_t i, a, dmg;
    const char *next;

    for (i = 0; i < sizeof what; ++i) {
        a = what[i];
#ifdef MIS_POD
        /* whatever they have set on the crew, right after the jolt */
        if (i == 1 && mission_gear_up(m)) {
            const OpGearText *gear = &OP_GEAR[mission_gear_up(m)];
            const char *name_it = gear->verb;

            if (mission_can(m, c, DO_COUNTER)) {
                row(u, DO_COUNTER, 0, "%s %uMU: %s%s", name_it,
                    mission_cost(m, DO_COUNTER),
                    gear->does,
                    u->order == DO_COUNTER ? " *" : "");
            } else {
                row(u, DO_COUNTER, 1, m->held[GHOST_YOU]
                    ? "%s: YOU ARE SNARED" : m->spent
                    ? "%s: DONE THIS TURN" : "%s: NEEDS %u MU", name_it,
                    mission_cost(m, DO_COUNTER));
            }
        }
        if (a == DO_MELT) {
            if (m->melted >= MIS_MELT) {
                row(u, a, 1, "MELT: NOTHING LEFT TO");
                continue;
            }
            if (mission_can(m, c, a)) {
                row(u, a, 0, "MELT %uMU: POD %u TO %u", mission_cost(m, a),
                    mission_pod_soak(m), mission_pod_next(m));
                continue;
            }
        }
#endif
        dmg = mission_strike_dmg(m, c, a);
        next = u->order == a ? " *NEXT" : "";
        if (!mission_can(m, c, a)) {
            if (mission_cost(m, a) > m->ram && !MIS_DID(m, DID_NET) &&
                !m->held[GHOST_YOU]) {
                row(u, a, 1, "%s: NEEDS %u MU", name[i], mission_cost(m, a));
            } else {
                row(u, a, 1, "%s: %s", name[i],
                    m->held[GHOST_YOU] ? "YOU ARE SNARED"
                    : MIS_DID(m, DID_NET) ? AS_POD("DONE THIS TURN",
                                                 "DONE FOR THIS TURN")
                                         : "TOO FAR OFF");
            }
        } else if (a == DO_JOLT) {
            row(u, a, 0, "JOLT %uMU -%u SIGNAL%s", mission_cost(m, a), dmg,
                next);
        } else if (a == DO_SNARE) {
            row(u, a, 0, "SNARE %uMU: %s", mission_cost(m, a),
                *next ? "NEXT" : "HOLDS THEM");
        } else if (a == DO_SHOVE) {
            row(u, a, 0, "SHOVE %uMU -%u, THROWN%s", mission_cost(m, a), dmg,
                next);
        } else {
            row(u, a, 0, "DUEL: LOSER DROPS HALF%s", *next ? " *" : "");
        }
    }
}
#endif

/* The safe waiting in a room just won, above the way on so that it is not
 * walked past. */
static void safe_row(MissionUi *u)
{
    const Mission *m = &u->m;

    if (!mission_safe_waiting(m)) {
        return;
    }
    if (mission_can_crack(m)) {
        row(u, CMD_CRACK, 0, "CRACK THE SAFE  %uMU %2u%%",
            mission_crack_cost(m), u->safe_odds);
    } else {
        row(u, CMD_CRACK, 1, "THE SAFE NEEDS %u MU", mission_crack_cost(m));
    }
}

#ifdef MIS_ORDERS
/* --- the crew in hand ----------------------------------------------------- */

uint8_t mission_ui_leading(const MissionUi *u)
{
    return u->lead && u->view == MV_MENU && u->m.phase == MIS_COMBAT &&
           !mission_duel_due(&u->m);
}

uint8_t mission_ui_playing(const MissionUi *u)
{
    return u->shown < u->m.events || u->wait || u->want;
}

/* Nothing more in there for the crew to do anything about. */
static uint8_t crew_done(const MissionUi *u, const Campaign *c)
{
#ifdef MIS_POD
    if (u->m.sysop && mission_pod_open(&u->m, c)) {
        return 0;
    }
#else
    (void)c;
#endif
    return mission_room_quiet(&u->m);
}

static uint8_t thrown(const MissionUi *u)
{
    return u->pick == PICK_EMP ? ORD_EMP : ORD_FRAG;
}

/* Bodies hurt by the throw or the shot being lined up, as mission_caught().
 * Worked out when the aim changes, for the pictures to look at as it is. */
static uint16_t would_catch(MissionUi *u, const Campaign *c)
{
    uint8_t order = ORD_SHOOT, cell = u->spot;

    if (u->pick == PICK_SHOT) {
        cell = !MU_RIG(u->target) || u->target >= MIS_TARGETS
            ? MIS_NONE : (uint8_t)(u->target - MIS_TGT_RIG);
    } else if (u->pick == PICK_FRAG || u->pick == PICK_EMP) {
        order = thrown(u);
    } else {
        cell = MIS_NONE;
    }
    if (u->aimed[0] == u->pick && u->aimed[1] == cell) {
        return u->hurt;
    }
    u->aimed[0] = u->pick;
    u->aimed[1] = cell;
    u->hurt = 0;
    if (cell != MIS_NONE) {
        u->hurt = mission_caught(&u->m, c, order, cell);
        memcpy(u->area, mission_spread(&u->m, order, cell), sizeof u->area);
    }
    return u->hurt;
}

/* On to the next of the crew with something left to do. */
static void next_seat(MissionUi *u, const Campaign *c, int step)
{
    int i, s = u->seat;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        s = (s + step + CAM_SQUAD_MAX) % CAM_SQUAD_MAX;
        if (mission_can_order(&u->m, c, (uint8_t)s, ORD_DECIDE)) {
            if (s != u->seat) {
                u->seat = (uint8_t)s;
                u->chosen = NO_CHOICE;
            }
            return;
        }
    }
}

/* A target for this seat. Most cells have nothing in them: no need to ask. */
static uint8_t can_hit(const MissionUi *u, const Campaign *c, uint8_t seat,
                       uint8_t target)
{
    return !(MU_RIG(target) &&
             (target >= MIS_TARGETS ||
              u->m.ground[target - MIS_TGT_RIG] < CELL_RIG)) &&
           mission_in_sight(&u->m, c, seat, target);
}

static int in_sight(const MissionUi *u, const Campaign *c, uint8_t seat)
{
    int n = 0;
    uint8_t i;

    for (i = 0; i < MIS_TARGETS; ++i) {
        n += can_hit(u, c, seat, i);
    }
    return n;
}

/* What the seat up can shoot at, and whether a throw would do anything. The
 * menu wants to know sixty times a second, and working it out takes the C64
 * longer than that: only when somebody has done something. */
static void look_round(MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    uint8_t now[sizeof u->asked];

    now[0] = (uint8_t)(u->seat + 1);     /* never what a new job starts with */
    now[1] = m->room;
    now[2] = m->turn;
    now[3] = m->open;
    now[4] = m->moved;
#ifdef MIS_POD
    now[4] |= (uint8_t)(m->melted << 4 | (m->sysop != 0) << 7);
#endif
    now[5] = m->acted;
    now[6] = m->at[u->seat];
    now[7] = m->events;
    if (!memcmp(now, u->asked, sizeof now)) {
        return;
    }
    memcpy(u->asked, now, sizeof now);
    u->aimed[0] = PICK_COUNT;
    u->shots = (uint8_t)in_sight(u, c, u->seat);
    u->throws =
        mission_best_throw(m, c, u->seat, ORD_FRAG) != MIS_NONE ||
        mission_best_throw(m, c, u->seat, ORD_EMP) != MIS_NONE;
}

#ifdef MIS_ICONS
uint8_t mission_ui_can_hit(const MissionUi *u, const Campaign *c,
                           uint8_t target)
{
    return can_hit(u, c, u->seat, target);
}
#endif

static int hack_ready(const MissionUi *u, const Campaign *c)
{
    return mission_can(&u->m, c, DO_IFF) || mission_can(&u->m, c, DO_SERVO) ||
           mission_can(&u->m, c, DO_OPTIC);
}

#ifdef GW_C64
#define TAB_KEY ""
#else
#define TAB_KEY "TAB: "
#endif

#ifdef MIS_ICONS
/* The second row: what is not wanted every turn. */
static void more_rows(MissionUi *u)
{
    row(u, CMD_MAP, 0, "SITE MAP");
    row(u, CMD_CREW, 0, "THE CREW, UP CLOSE");
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        row(u, CMD_SPEED, 0, "SPEED %s", speed_name[u->speed]);
        row(u, CMD_LEAD, 0, "PUT THE CREW ON AUTO");
    }
#endif
    row(u, DO_ABORT, 0, u->confirm ? "PRESS AGAIN TO PULL OUT"
                                   : "PULL THEM OUT");
    row(u, CMD_BACK, 0, "BACK");
}
#endif

static void lead_rows(MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    uint8_t dmg, pct, frags, emps, moved;
    int n;

    if (mission_ui_playing(u)) {
        row(u, CMD_SKIP, 0, "SKIP AHEAD");
        return;
    }
    if (!mission_can_order(m, c, u->seat, ORD_DECIDE)) {
        next_seat(u, c, 1);
    }
    look_round(u, c);
    if (u->pick == PICK_SHOT && !can_hit(u, c, u->seat, u->target)) {
        u->pick = PICK_NONE;
    }
    would_catch(u, c);
    if (u->pick == PICK_SHOT) {
        pct = mission_shot(m, c, u->seat, u->target, &dmg);
        if (u->confirm) {
            row(u, CMD_DO, 0, "PRESS AGAIN TO FIRE");
#ifdef MIS_POD
        } else if (u->target == MIS_TGT_POD) {
            row(u, CMD_DO, 0, "FIRE: %u%%, -%u SIGNAL", pct, dmg);
#endif
        } else if (u->target >= MIS_TGT_RIG) {
            row(u, CMD_DO, 0, "FIRE: %u%% TO SET IT OFF", pct);
        } else {
            row(u, CMD_DO, 0, "FIRE: %u%% TO HIT, -%u", pct, dmg);
        }
        n = u->shots;
        row(u, CMD_OTHER, n < 2, n < 2 ? "NO OTHER TARGET"
                                       : "NEXT TARGET (%d IN SIGHT)", n);
        row(u, CMD_BACK, 0, "BACK");
        return;
    }
#ifdef MIS_GHOSTS
    if (u->pick == PICK_GHOST) {
        row(u, CMD_DO, u->spot == m->haunt[GHOST_YOU],
            u->spot == m->haunt[GHOST_YOU] ? "PICK A LIT SPACE"
                                           : "YOUR GHOST GOES HERE");
        row(u, CMD_BACK, 0, "BACK");
        return;
    }
#endif
    if (u->pick == PICK_MOVE) {
        row(u, CMD_DO, u->spot == m->at[u->seat],
            u->spot == m->at[u->seat] ? "PICK A LIT SPACE" : "MOVE HERE");
        row(u, CMD_BACK, 0, "BACK");
        return;
    }
#ifdef MIS_ICONS
    if (u->more && !u->pick) {
        more_rows(u);
        return;
    }
#endif
    frags = mission_throws(m, c, u->seat, ORD_FRAG);
    emps = mission_throws(m, c, u->seat, ORD_EMP);
    if (u->pick) {
        row(u, CMD_DO, !would_catch(u, c),
            u->confirm ? "PRESS AGAIN TO THROW IT" : "THROW IT HERE");
        if (u->pick == PICK_FRAG ? emps : frags) {
            row(u, CMD_OTHER, 0, u->pick == PICK_FRAG
                ? TAB_KEY "SWAP TO AN EMP" : TAB_KEY "SWAP TO A FRAG");
        }
        row(u, CMD_BACK, 0, "BACK");
        return;
    }
    n = u->shots;
    row(u, CMD_SHOOT, !n, n ? "SHOOT  %d IN SIGHT" : "SHOOT  NONE IN SIGHT", n);
    moved = !mission_can_order(m, c, u->seat, ORD_MOVE);
    row(u, CMD_MOVE, moved, moved ? "MOVE  DONE" : "MOVE");
    if (!u->throws) {
        if (frags || emps) {
            row(u, CMD_THROW, 1, "THROW  NONE IN REACH");
        }
    } else if (frags && emps) {
        row(u, CMD_THROW, 0, "THROW  FRAG %u  EMP %u", frags, emps);
    } else if (frags || emps) {
        row(u, CMD_THROW, 0, frags ? "THROW  FRAG %u" : "THROW  EMP %u",
            frags + emps);
    }
#ifdef MIS_ICONS
    if (!frags && !emps) {                   /* the icons keep their places */
        row(u, CMD_THROW, 1, "THROW  NO GRENADES");
    }
#endif
    row(u, CMD_DOWN, 0, "KEEP DOWN");
    row(u, CMD_DECIDE, 0, "LET THEM DECIDE");
#ifdef MIS_GHOSTS
    if (mission_locked_out(m)) {
        row(u, CMD_DECK, !mission_can(m, c, DO_JAMMER),
            "YOUR GHOST IS LOCKED OUT");
    } else if (m->sysop) {
        row(u, CMD_DECK, 0, "YOUR GHOST%s", m->held[GHOST_YOU] ? "  SNARED"
#ifdef MIS_POD
            : m->spent ? "  DONE" : "  READY TO ACT");
#else
            : m->spent == (DID_WORLD | DID_NET) ? "  DONE"
            : m->spent & DID_NET ? "  CAN HACK"
            : m->spent ? "  CAN ATTACK" : "  READY TO ACT");
#endif
    } else
#endif
    row(u, CMD_DECK, 0, "YOUR DECK%s", hack_ready(u, c) ? "  HACK READY" : "");
#ifdef MIS_ICONS
    row(u, CMD_MORE, 0, "MAP, CREW, SPEED, AUTO...");
#else
    row(u, CMD_LEAD, 0, "PUT THE CREW ON AUTO");
    row(u, DO_ABORT, 0, u->confirm ? "PRESS AGAIN TO PULL OUT"
                                   : "PULL THEM OUT");
#endif
}
#endif

void mission_ui_commands(MissionUi *u, const Campaign *c)
{
    static const uint8_t hacks[] = { DO_IFF, DO_SERVO, DO_OPTIC };
    const Mission *m = &u->m;
    const char *queued;
    int i;

    if (u->view == MV_MENU && m->phase == MIS_COMBAT
#ifdef MIS_ORDERS
        && u->pick != PICK_SHOT              /* it has targets of its own */
#endif
        ) {
        keep_target(u);
    }
    u->safe_odds = mission_hack_odds(m, c);
    u->count = 0;
#ifdef MIS_ORDERS
    if (mission_ui_leading(u) && (!u->deck || u->pick ||
                                  mission_ui_playing(u))) {
        lead_rows(u, c);
    } else
#endif
    if (u->view == MV_TALLY) {
        static const char *const turn[PAGE_KINDS] = {
            "BACK TO THE MONEY", "NEXT: THE SPOILS", "NEXT: WHAT THEY FOUND",
            "NEXT: THE CREW", "NEXT: WHO LEVELLED UP"
        };
        int pages = mission_ui_pages(&u->tally);
        const char *next = u->page + 1 < pages
            ? turn[mission_ui_page_kind(&u->tally, (uint8_t)(u->page + 1))]
            : turn[PAGE_MONEY];

        /* Enter reads the ledger through, then goes home. */
        if (u->page + 1 < pages) {
            row(u, CMD_PAGE, 0, "%s", next);
            row(u, CMD_HOME, 0, "BACK TO THE DEAD DROP");
        } else {
            row(u, CMD_HOME, 0, "BACK TO THE DEAD DROP");
            row(u, CMD_PAGE, 0, "%s", next);
        }
    } else if (m->phase == MIS_WON || m->phase == MIS_LOST) {
        safe_row(u);
        row(u, CMD_SETTLE, 0, "DEBRIEF AND SETTLE UP");
    } else {
#ifdef MIS_GHOSTS
        if (mission_dared(m)) {
            if (u->shown < m->events) {
                row(u, CMD_SKIP, 0, "SKIP AHEAD");
                goto listed;
            }
            row(u, CMD_ACCEPT, 0, "TAKE THE DUEL");
            row(u, CMD_REFUSE, 0, "TURN IT DOWN: -%u SIGNAL",
                mission_refusal(m));
        } else
#endif
        if (mission_duel_due(m)) {
            row(u, CMD_DUEL, 0, "FACE THE SYS-OP");
        } else if (m->phase == MIS_CLEARED) {
            safe_row(u);
            row(u, CMD_NEXT, 0, "PUSH ON TO THE NEXT ROOM");
#ifdef MIS_ICONS
            row(u, CMD_MAP, 0, "SITE MAP");
            row(u, CMD_CREW, 0, "THE CREW, UP CLOSE");
        } else if (u->more) {
            more_rows(u);
            goto listed;
#endif
        } else {
#ifdef MIS_GHOSTS
            if (u->target == MIS_TGT_OP) {
                ghost_rows(u, c);
            } else if (mission_locked_out(m)) {
                row(u, CMD_NOTE, 1, "YOU ARE LOCKED OUT");
            } else
#endif
            if (uploading_to(u, u->target)) {
                row(u, CMD_NOTE, 1, "UPLOADING...");
            } else if (u->target != MIS_NONE && !any_fit(u, c)) {
                row(u, CMD_NOTE, 1, "%s", no_hack(u));
            }
            for (i = 0; i < 3; ++i) {
                uint8_t a = hacks[i];

                if (!fits(u, c, a) ||
#ifdef MIS_GHOSTS
                    mission_locked_out(m) ||
#endif
                    uploading_to(u, u->target)) {
                    continue;
                }
                row(u, a, !mission_can_hack(m, c, a, u->target),
                    "%-13s%2uMU %uT %2u%%", mission_ui_hack_name(a),
                    mission_cost(m, a), mission_hack_time(m, a, u->target),
                    mission_hack_odds(m, c));
            }
            if (mission_can(m, c, DO_PAYLOAD)) {
                row(u, DO_PAYLOAD, 0,
                    "SET OFF %s%s", hub_payload_name(m->payload),
                    u->order == DO_PAYLOAD ? " *NEXT" : "");
            }
            for (i = DO_BATTERY; i <= DO_SPIKE; ++i) {
                if (!mission_can(m, c, (uint8_t)i)) {
                    continue;
                }
                queued = u->order == i ? " *NEXT" : "";
                if (i == DO_BATTERY) {
                    row(u, i, 0, "RAM BATTERY (%u)%s",
                        c->items[ITEM_RAM_BATTERY], queued);
                } else if (i == DO_JAMMER) {
                    row(u, i, 0, "JAMMER BEACON (%u)%s",
                        c->items[ITEM_JAMMER], queued);
                } else {
                    row(u, i, 0, "BREACH SPIKE (%u)%s",
                        c->items[ITEM_BREACH_SPIKE], queued);
                }
            }
#ifdef MIS_ORDERS
            if (mission_ui_leading(u)) {           /* and no clock to run */
#ifdef MIS_GHOSTS
                if (!mission_locked_out(m)) {
                    row(u, CMD_HAUNT, !m->drift || m->held[GHOST_YOU],
                        m->held[GHOST_YOU] ? "YOUR GHOST IS SNARED"
                        : m->drift ? "MOVE YOUR GHOST"
                                   : "YOUR GHOST HAS MOVED");
                }
                if (crew_done(u, c)) {
                    row(u, CMD_WAIT, 0, "LET THE TURN GO BY");
                    row(u, DO_ABORT, 0, u->confirm ? "PRESS AGAIN TO PULL OUT"
                                                   : "PULL THEM OUT");
                    goto listed;
                }
#endif
                row(u, CMD_BACK, 0, "BACK TO THE CREW");
                goto listed;
            }
#endif
#ifdef MIS_GHOSTS
            if (u->paused && u->ask == ASK_WAITING) {
                row(u, CMD_RUN, 0, AS_POD("NOTHING THIS TURN",
                                          "NO ATTACK THIS TURN"));
            } else
#endif
            row(u, CMD_RUN, 0, u->paused ? "RUN THE CLOCK" : "PAUSE");
            row(u, CMD_SPEED, 0, "SPEED %s", speed_name[u->speed]);
#ifdef MIS_ORDERS
            row(u, CMD_LEAD, 0, "GIVE THE ORDERS YOURSELF");
#endif
            /* Loaded, but no use in this room: out of the way. */
            if (m->payload && !mission_can(m, c, DO_PAYLOAD)) {
                row(u, DO_PAYLOAD, 1, "%s: NOT HERE",
                    hub_payload_name(m->payload));
            }
#ifdef MIS_ICONS
            row(u, CMD_MORE, 0, "MAP, CREW, PULL OUT...");
            goto listed;
#endif
        }
        row(u, DO_ABORT, 0, u->confirm ? "PRESS AGAIN TO PULL OUT"
                                       : "PULL THEM OUT");
    }
#ifdef MIS_ORDERS
listed:
#endif
    /* Keep the cursor on its command; failing that, the first real one. */
    u->cursor = u->count > 1 && (u->cmd[0] == CMD_NOTE ||
                                 (u->cmd[0] == CMD_CRACK && u->dim[0]));
#ifdef MIS_ORDERS
    while (mission_ui_leading(u) && u->dim[u->cursor] &&
           u->cursor + 1 < u->count && !u->pick) {
        ++u->cursor;
    }
#endif
    for (i = 0; i < u->count; ++i) {
        if (u->cmd[i] == u->chosen) {
            u->cursor = (uint8_t)i;
        }
    }
    u->chosen = u->count ? u->cmd[u->cursor] : NO_CHOICE;
}

#ifdef MIS_ICONS
int mission_ui_keys(MissionUi *u, int *step)
{
    static const uint8_t wide[MU_KEYS + 1] = { 52, 52, 52, 52, 52, 41, 34, 29 };
    int n = u->count < MU_KEYS ? u->count : MU_KEYS;

    if (u->cursor < u->scroll) {
        u->scroll = u->cursor;
    }
    if (u->cursor >= u->scroll + n) {
        u->scroll = (uint8_t)(u->cursor - n + 1);
    }
    if (u->scroll + n > u->count) {
        u->scroll = (uint8_t)(u->count - n);
    }
    *step = wide[n];
    return n;
}
#endif

static void point_at(MissionUi *u, int index)
{
    u->cursor = (uint8_t)index;
    u->chosen = u->cmd[index];
    u->confirm = 0;
}

/* --- the clock ------------------------------------------------------------ */

static void take_turn(MissionUi *u, Campaign *c, uint8_t action)
{
    finish_playback(u, c);
    remember_names(u);
    mission_turn(&u->m, c, action);
    u->shown = 0;
    u->wait = 0;
    u->frames = 0;
}

/* A new room: everything on show, and time to think. */
static void open_room(MissionUi *u, const Campaign *c)
{
    uint8_t i;

    remember_names(u);
    catch_up(u, c);
    memset(u->fx, 0, sizeof u->fx);
    memset(&u->damage, 0, sizeof u->damage);
    for (i = 0; i < MIS_BODIES; ++i) {
        u->x[i] = (int16_t)(i <= WHO_VIP ? 5 : SCENE_CELL_X(u->at[i]));
        u->y[i] = (int16_t)(i <= WHO_VIP ? SCENE_ROW + 32
                                       : SCENE_CELL_Y(u->at[i]));
        u->pace[i] = 1;
        u->reel[i] = 0;
    }
#ifdef MIS_GHOSTS
    for (i = 0; i < GHOST_COUNT; ++i) {      /* yours comes in with them */
        u->gx[i] = (int16_t)(i ? SCENE_CELL_X(u->haunt[i]) : 5);
        u->gy[i] = (int16_t)(i ? ghost_y(u, i) : SCENE_ROW + 32);
    }
#endif
#ifdef MIS_POD
    u->podded = u->m.sysop != 0;
#endif
    u->shown = u->m.events;
    u->frames = 0;
    u->paused = 1;
    u->order = DO_WATCH;
    u->target = MIS_NONE;
#ifdef MIS_GHOSTS
    if (u->m.sysop) {                        /* that comes first in there */
        u->target = MIS_TGT_OP;
    }
    u->ask = ASK_OVER;
#endif
    u->chosen = NO_CHOICE;
    u->tab = UI_MODE_CAM;
#ifdef MIS_ORDERS
    u->seat = 0;
    u->pick = u->deck = u->want = 0;
    u->asked[0] = 0;
#endif
#ifdef MIS_ICONS
    u->more = u->rooted = 0;
#endif
}

/* --- the deck ------------------------------------------------------------- */

static void open_deck(MissionUi *u, Campaign *c, uint8_t pending)
{
    Shell *sh = &u->sh;

    if (pending == DO_COUNT) {
        mission_backdoor_config(c, &sh->cfg);
    } else {
        mission_hack_config(&u->m, c, &sh->cfg, BJ_CTX_LIVE_HACK);
    }
    bit_jumper_init(&sh->cfg);
    sh->phase = PHASE_READY;
    sh->phase_ticks = 0;
    sh->shock_ticks = sh->strike_ticks = 0;
    sh->ui.mode = UI_MODE_HACK;
    u->pending = pending;
    u->view = MV_HACK;
    u->tab = UI_MODE_HACK;
    u->deaf = 1;
    u->tapped = 0;
    u->mark = 0;
    say(u, "PUSH UP TO JACK IN. ESC BACKS OUT.");
    if (u->drill) {
        say(u, "TRAINING. NOTHING HERE COUNTS.");
    } else if (sh->cfg.dash) {
        say(u, "ESC JACKS OUT CLEAN. A CRASH IS TRACED.");
    }
}

static void go_inside(MissionUi *u, Campaign *c)
{
    mission_scout(&u->m, c, 0);      /* does nothing with a backdoor in */
    u->view = MV_MENU;
    open_room(u, c);
    if (u->m.mapped) {
        say(u, "SITE MAPPED: HACKS COST HALF%s",
            u->m.rule == RULE_AIRGAP ? ", VAULT DARK" : ".");
    } else {
        say(u, "NO MAP. HACKS COST FULL.");
    }
    if (u->m.alert) {
        say(u, "THE GUARDS ARE ON HIGH ALERT.");
    } else if (u->m.scout_bonus) {
        say(u, "BACKDOOR: +%u ON EVERY QUICK-HACK.", u->m.scout_bonus);
    }
#ifdef MIS_GHOSTS
    say(u, "YOUR GHOST GOES IN WITH THE CREW.");
#endif
#ifdef MIS_ORDERS
    say(u, u->lead ? "THE CREW IS WAITING FOR YOUR ORDERS."
                   : "RUN THE CLOCK, OR PRESS O FOR ORDERS.");
#else
    say(u, "PICK TARGETS, THEN RUN THE CLOCK.");
#endif
}

static void open_duel(MissionUi *u, Campaign *c);

/* A round is over: back to the cam, and see how the crew holds out. */
static void end_round(MissionUi *u, Campaign *c, uint8_t won, uint16_t ticks)
{
    if (u->drill) {                          /* no crew: straight on */
        if (won) {
            ++u->m.rounds_won;
        } else {
            ++u->m.rounds_lost;
        }
        if (u->m.rounds_won < MIS_ROUNDS && u->m.rounds_lost < MIS_ROUNDS) {
            open_duel(u, c);
        } else {
            u->done = 1;
        }
        return;
    }
    finish_playback(u, c);
    remember_names(u);
    mission_round(&u->m, c, won, ticks);
    u->view = MV_MENU;
    u->tab = UI_MODE_CAM;
    u->shown = 0;
    u->wait = 20;
    u->frames = 0;
    u->paused = 0;
    u->order = DO_WATCH;
    /* longer when that was the last of it, so that it gets read */
    u->numb = mission_locked_out(&u->m) ? 100 : 40;
    u->tapped = 0;
}

/* The result on screen has been read: act on it. */
static void close_deck(MissionUi *u, Campaign *c)
{
    BitJumperResult r;

    r = bj_result;
    u->tapped = 0;
    if (u->pending == DO_COUNT) {
        if (!u->drill) {
            mission_backdoor(c, &r);
        }
        u->done = 1;
    } else {
        end_round(u, c, r.ram_discount_pct != 0, MIS_HOLD_TICKS);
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
    if (u->sh.cfg.dash) {
        say(u, "DATA %u%%: %u OF %u MARKS BANKED.", r->reach,
            r->reach / BJ_MARK_PCT, BJ_MARKS);
        if (!u->drill) {
            say(u, "QUICK-HACKS %+d. TRACE +%u%%.", r->wave_skill_bonus,
                r->trace_delta);
        }
        return;
    }
    say(u, "D20:%d CPU+%d PRG+%d WAV%+d CND%+d VAN%+d", r->raw_d20,
        r->cpu_bonus, r->prog_tier, r->wave_skill_bonus,
        r->condition_roll_mod, r->van_scout_mod);
    say(u, "%s=%d VS DC%d %s", r->entanglement_used ? "NAT1 BLOCKED. " : "",
        r->total_roll, r->target_dc, verdict[r->outcome_tier]);
}

/* The Sys-Op's programs, by BJ_SYS_*. */
static const char *const cast[BJ_SYS_COUNT] = {
    "", "SYS-OP > CARVE_MOAT.SYS", "SYS-OP > FIREWALL_BLK.EXE",
    "SYS-OP > HUNTER_ICE.BIN", "SYS-OP > CLOCK_SURGE.OVR",
    "SYS-OP > SIGNAL_INVERT.DAT"
};

static void autorun(MissionUi *u)
{
    if (u->sh.phase == PHASE_READY && bit_jumper_autorun()) {
        deck_resolved(u);
    }
}

/* One 50 Hz step at the deck. */
static void deck_tick(MissionUi *u, Campaign *c)
{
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
            say(u, bj.sys_period ? "JACKED IN. SYS-OP ON THE LINE."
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
            say(u, "JUNK GLITCH: DAEMON JAMMED.");
        }
        if (bj.events & BJ_EV_SHIELD) {
            say(u, "ECC SHIELD BURNED.");
        }
        if (bj.events & BJ_EV_SYSOP) {
            say(u, "%s", cast[bj.sys_action]);
            sh->strike_ticks = 40;
            flash(u, C_LRED);
        }
        if (bj_result.completed) {
            deck_resolved(u);
        } else if (sh->cfg.dash) {
            uint8_t mark = (uint8_t)(bit_jumper_reach() / BJ_MARK_PCT);

            if (mark > u->mark) {
                u->mark = mark;
                say(u, "%u%% OF THE DATA IS BANKED.", mark * BJ_MARK_PCT);
                flash(u, C_LGREEN);
            }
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

/* --- the Sys-Op ----------------------------------------------------------- */

#define STICK (BJ_IN_UP | BJ_IN_DOWN | BJ_IN_LEFT | BJ_IN_RIGHT | BJ_IN_FIRE)

static void open_duel(MissionUi *u, Campaign *c)
{
    static DuelConfig cfg;
    DuelView *v = &u->dv;
    uint8_t first = !u->m.rounds_won && !u->m.rounds_lost;
    uint8_t keep = !first && v->autorun;

    u->due = 0;
    finish_playback(u, c);
    mission_duel_config(&u->m, c, &cfg);
    duel_init(&cfg);
    memset(v, 0, sizeof *v);
    snprintf(v->name, sizeof v->name, "%s", c->netrunner.handle);
    portrait_runner(c->netrunner.handle, &v->eyes, &v->skin);
    v->card = first;                 /* the moves, before the first round */
    v->drill = u->drill;
    v->won = u->m.rounds_won;
    v->lost = u->m.rounds_lost;
    v->odds = duel_odds(&cfg);
#ifdef MIS_GHOSTS
    if (!u->drill) {
        v->lone = DV_LONE;
        if (u->m.signal[GHOST_OP] * 2 <= u->m.signal_max[GHOST_OP] + 1) {
            v->lone |= DV_ENDS;
        }
        if (u->m.signal[GHOST_YOU] * 2 <= u->m.signal_max[GHOST_YOU] + 1) {
            v->lone |= DV_FATAL;
        }
    }
#endif
    v->autorun = keep && duel_autorun(1);
    u->view = MV_DUEL;
    u->tab = UI_MODE_HACK;
    u->deaf = 1;
    u->tapped = 0;
    if (first) {
        say(u, "%s IS ON THE LINE.", DUEL_NAME[cfg.style]);
#ifdef GW_C64
        say(u, u->drill ? "BEST OF THREE. RUN/STOP HOLDS IT."
                        : "ONE ROUND. RUN/STOP HOLDS IT.");
#else
        say(u, u->drill ? "BEST OF THREE. ESC PUTS IT ON HOLD."
                        : "ONE ROUND. ESC PUTS IT ON HOLD.");
#endif
    }
}

static void toggle_autorun(MissionUi *u)
{
    DuelView *v = &u->dv;

    if (!du.cfg.autorun || v->halt) {
        return;
    }
    v->card = 0;
    v->autorun = duel_autorun(!du.running);
    say(u, v->autorun ? "AUTORUN.SH TAKES THE CONTROLS."
                      : "YOU HAVE THE CONTROLS.");
}

static void duel_key(MissionUi *u, int key, char ch)
{
    if (key == UI_BACK) {
        u->dv.halt = !u->dv.halt;
    } else if (key == UI_CHAR &&
               (ch == 'r' || ch == 'R' ||
                (u->dv.card && (ch == 'a' || ch == 'A')))) {
        toggle_autorun(u);
    }
}

/* The mouse, or a finger: the hints at the foot of it hand over to AUTORUN.SH,
 * and anywhere else is the button. */
static void duel_click(MissionUi *u, int px, int py)
{
    DuelView *v = &u->dv;

    if (v->halt) {
        if (duel_view_way(py)) {
            v->halt = (uint8_t)duel_view_way(py);
            u->tapped |= BJ_IN_FIRE;
        }
    } else if (px >= 0 && px < BJ_PANE_W && py >= 0 && py < BJ_PANE_H) {
        if (v->card ? py >= 120 && py < 134 && px >= 104 : py >= 134) {
            toggle_autorun(u);
        } else {
            u->tapped |= BJ_IN_FIRE;
        }
    }
}

static void duel_noise(MissionUi *u)
{
    static const struct {
        uint16_t events;
        uint8_t sfx;
    } noise[] = {                        /* the one that matters most first */
        { DU_EV_KO | DU_EV_HIT | DU_EV_BREAK, SID_SFX_EXPLODE },
        { DU_EV_SLAM, SID_SFX_SLAM },
        { DU_EV_SLIP, SID_SFX_SLIP },
        { DU_EV_BLOCK | DU_EV_CAST, SID_SFX_GLITCH },
        { DU_EV_SHOT, SID_SFX_SHOT },
        { DU_EV_DASH | DU_EV_SWING, SID_SFX_DASH },
        { DU_EV_JUMP, SID_SFX_JUMP }
    };
    unsigned i;

    for (i = 0; i < sizeof noise / sizeof noise[0]; ++i) {
        if (du.events & noise[i].events) {
            sid_audio_sfx(noise[i].sfx);
            break;
        }
    }
    if (du.events & DU_EV_CAST) {
        say(u, "%s", cast[du.cast % BJ_SYS_COUNT]);
        flash(u, C_LRED);
    }
}

/* One 50 Hz step of the fight. */
static void duel_tick(MissionUi *u, Campaign *c)
{
    DuelView *v = &u->dv;
    uint8_t tapped = u->tapped & STICK, held = u->held & STICK;

    u->tapped = 0;
    ++v->clock;
    if (v->halt) {
        if (tapped & (BJ_IN_UP | BJ_IN_DOWN)) {
            v->halt ^= 3;
        } else if (tapped & BJ_IN_FIRE) {
            if (v->halt == 2 && u->drill) {
                u->done = 1;
            } else if (v->halt == 2) {
                u->view = MV_MENU;
                u->tab = UI_MODE_CAM;
                u->numb = 40;
                take_turn(u, c, DO_ABORT);
                finish_playback(u, c);
            }
            v->halt = 0;
        }
        return;
    }
    if (v->card) {
        if (tapped & BJ_IN_FIRE) {
            v->card = 0;
        }
        return;
    }
    if (du.running && tapped && !du.intro && !du.outro) {
        v->autorun = duel_autorun(0);
        say(u, "YOU HAVE THE CONTROLS.");
    }
    duel_update((uint8_t)(held | tapped));
    duel_view_tick(v);
    duel_noise(u);
    if (du.over) {
        end_round(u, c, du.winner == DU_YOU, du.ticks);
    }
}

/* --- acting --------------------------------------------------------------- */

/* Not const, so that on the C64 it stays put while the pane reads it. */
static char go_on[] = "UP/FIRE: CONTINUE";

/* At the deck, with no site to look at. */
static void deck_alone(MissionUi *u, Campaign *c)
{
    memset(u, 0, sizeof *u);
    u->m.story = c->job.story;
    u->m.def.sec_level = c->job.sec;
    u->m.ram = u->m.ram_max = campaign_ram(c);
    u->speed = 1;
    u->paused = 1;
    u->target = MIS_NONE;
    u->sh.result_hint = go_on;
    catch_up(u, c);
}

void mission_ui_backdoor(MissionUi *u, Campaign *c, uint8_t quick)
{
    deck_alone(u, c);
    open_deck(u, c, DO_COUNT);
    if (quick) {
        autorun(u);
    }
}

void mission_ui_drill(MissionUi *u, Campaign *c, uint8_t sysop)
{
    deck_alone(u, c);
    u->m.story = 0;                      /* whatever your own game is up to */
    u->drill = 1;
    if (sysop) {
        u->m.sysop = sysop;
        u->pending = CMD_DUEL;
        open_duel(u, c);
    } else {
        open_deck(u, c, DO_COUNT);
    }
}

static void tell_paced(MissionUi *u, const Campaign *c, int gap);
static uint8_t clicked_target(const MissionUi *u, int x, int y);

void mission_ui_begin(MissionUi *u, Campaign *c)
{
#ifdef MIS_ORDERS
    uint8_t lead = u->lead;              /* as they left it */

    memset(u, 0, sizeof *u);
    u->lead = lead;
#else
    memset(u, 0, sizeof *u);
#endif
    mission_start(&u->m, c);
    u->tab = UI_MODE_CAM;
    u->speed = 1;
    u->paused = 1;
    u->target = MIS_NONE;
    u->sh.result_hint = go_on;
    catch_up(u, c);
    go_inside(u, c);                         /* no waiting at the curb */
}

#ifdef MIS_ORDERS
/* Everything told so far, and what comes next started on. */
static void tell_from(MissionUi *u)
{
    u->shown = 0;
    u->wait = 0;
    u->frames = 0;
    u->confirm = 0;
}

static void give(MissionUi *u, Campaign *c, uint8_t order, uint8_t where)
{
    uint8_t seat = u->seat;

    remember_names(u);
    if (!mission_order(&u->m, c, seat, order, where)) {
        say(u, "THAT CAN'T BE DONE FROM THERE.");
        return;
    }
    u->pick = PICK_NONE;
    u->chosen = NO_CHOICE;
    tell_from(u);
}

#ifdef MIS_GHOSTS
/* Somewhere for your ghost to go. */
static void pick_haunt(MissionUi *u)
{
    uint8_t i;

    if (!u->m.drift || u->m.held[GHOST_YOU]) {
        say(u, u->m.drift ? "YOUR GHOST IS SNARED THIS TURN."
                          : "YOUR GHOST HAS GONE AS FAR AS IT CAN.");
        return;
    }
    for (i = 0; i < FIELD_CELLS; ++i) {
        u->lit[i] = field_dist(i, u->m.haunt[GHOST_YOU]) <= u->m.drift;
    }
    u->pick = PICK_GHOST;
    u->spot = u->m.haunt[GHOST_YOU];
    u->chosen = NO_CHOICE;
}
#endif

/* The spot goes to the nearest cell it can be on, that way. 0 if there is
 * none. */
static int step_spot(MissionUi *u, int dx, int dy)
{
    int i, best = -1, least = 1000;
    int x = u->spot % FIELD_COLS, y = u->spot / FIELD_COLS;

    for (i = 0; i < FIELD_CELLS; ++i) {
        int ax = i % FIELD_COLS - x, ay = i / FIELD_COLS - y;
        int along = ax * dx + ay * dy, off = abs(ax * dy) + abs(ay * dx);

        if (u->lit[i] && along > 0 && along + 3 * off < least) {
            least = along + 3 * off;
            best = i;
        }
    }
    if (best < 0) {
        return 0;
    }
    u->spot = (uint8_t)best;
    u->confirm = 0;
    return 1;
}

static void next_shot(MissionUi *u, const Campaign *c, int step)
{
    int i, t = u->target;

    u->confirm = 0;
    for (i = 0; i < MIS_TARGETS; ++i) {
        t += step;
        t = t < 0 ? MIS_TARGETS - 1 : t >= MIS_TARGETS ? 0 : t;
        if (can_hit(u, c, u->seat, (uint8_t)t)) {
            u->target = (uint8_t)t;
            return;
        }
    }
}

static void pick_throw(MissionUi *u, const Campaign *c, uint8_t pick)
{
    uint8_t i;

    u->pick = pick;
    for (i = 0; i < FIELD_CELLS; ++i) {
        u->lit[i] = mission_can_throw(&u->m, u->seat, i);
    }
    u->spot = mission_best_throw(&u->m, c, u->seat, thrown(u));
    if (u->spot == MIS_NONE) {              /* nobody worth it: as far out */
        u->spot = u->m.at[u->seat];
        step_spot(u, 1, 0);
        step_spot(u, 1, 0);
        step_spot(u, 1, 0);
    }
}

/* What was asked for, now that everything up to here has been told. */
static void start_on(MissionUi *u, Campaign *c, uint8_t cmd)
{
    const Mission *m = &u->m;
    uint8_t i;

    u->want = 0;
    if (!m->open || crew_done(u, c) ||
        !mission_can_order(m, c, u->seat, ORD_DECIDE)) {
        return;
    }
    u->chosen = NO_CHOICE;
    switch (cmd) {
    case CMD_SHOOT:
        i = mission_best_shot(m, c, u->seat);
        if (i != MIS_NONE) {
            u->pick = PICK_SHOT;
            u->target = i;
        }
        break;
    case CMD_MOVE:
        if (!mission_can_order(m, c, u->seat, ORD_MOVE)) {
            break;
        }
        mission_reach(m, c, u->seat, u->lit);
        for (i = 0; i < FIELD_CELLS; ++i) {
            u->lit[i] = u->lit[i] != FIELD_NONE;
        }
        u->pick = PICK_MOVE;
        u->spot = mission_best_move(m, c, u->seat);
        break;
    case CMD_THROW:
        pick_throw(u, c, PICK_FRAG);
        if (!mission_throws(m, c, u->seat, ORD_FRAG) ||
            (!would_catch(u, c) &&
             mission_throws(m, c, u->seat, ORD_EMP))) {
            pick_throw(u, c, PICK_EMP);
        }
        break;
    case CMD_DOWN:
        give(u, c, ORD_KEEP_DOWN, 0);
        break;
    default:
        give(u, c, ORD_DECIDE, 0);
        break;
    }
}

/* The first order of a turn starts it: the uploads land and the gadget goes
 * off before anybody moves, and that is worth seeing first. */
static void ask_for(MissionUi *u, Campaign *c, uint8_t cmd)
{
    if (!u->m.open) {
        uint8_t order = u->order && mission_can(&u->m, c, u->order)
                            ? u->order : DO_WATCH;

        u->order = DO_WATCH;
        remember_names(u);
        mission_open_turn(&u->m, c, order);
        tell_from(u);
    }
    u->want = cmd;
    if (u->shown >= u->m.events) {
        catch_up(u, c);
        start_on(u, c, cmd);
    }
}

static void end_crew_turn(MissionUi *u, Campaign *c)
{
    remember_names(u);
    mission_close_turn(&u->m, c);
    tell_from(u);
    u->seat = 0;
    u->pick = u->deck = 0;
    u->chosen = NO_CHOICE;
}

/* The crew in the player's hands, or back on their own. */
static void set_lead(MissionUi *u, Campaign *c, uint8_t on)
{
    finish_playback(u, c);
    u->wait = 0;
    u->want = 0;
    u->pick = u->deck = 0;
    u->confirm = 0;
    u->chosen = NO_CHOICE;
#ifdef MIS_ICONS
    u->more = 0;
#endif
    if (!on && u->m.open) {
        end_crew_turn(u, c);
    }
    u->lead = on;
#ifdef MIS_GHOSTS
    u->ask = u->m.turn ? ASK_NOT_YET : ASK_OVER;
#endif
    u->paused = on || !u->m.turn;           /* a new room waits, as ever */
    u->frames = 0;
    if (u->m.phase == MIS_COMBAT) {
        say(u, on ? "THE CREW IS YOURS. ONE AT A TIME."
                  : "THE CREW IS ON ITS OWN.");
    }
}

/* How many it would catch on our side, and the last of them. */
static int own_caught(MissionUi *u, const Campaign *c, uint8_t *who)
{
    uint16_t caught = would_catch(u, c);
    int i, n = 0;

    for (i = 0; i < MIS_BODY_FOE; ++i) {
        if (caught & (1u << i)) {
            *who = (uint8_t)i;
            ++n;
        }
    }
    return n;
}

static void go_ahead(MissionUi *u, Campaign *c)
{
    char who[10];
    uint8_t own = 0;

#ifdef MIS_GHOSTS
    if (u->pick == PICK_GHOST) {
        if (mission_haunt(&u->m, u->spot)) {
            u->haunt[GHOST_YOU] = u->m.haunt[GHOST_YOU];
            u->pick = PICK_NONE;
            u->chosen = NO_CHOICE;
        } else {
            say(u, "PICK ONE OF THE LIT SPACES.");
        }
        return;
    }
#endif
    if (u->pick == PICK_MOVE) {
        if (u->spot == u->m.at[u->seat]) {
            say(u, "PICK ONE OF THE LIT SPACES.");
        } else {
            give(u, c, ORD_MOVE, u->spot);
        }
    } else if (u->pick != PICK_SHOT && !would_catch(u, c)) {
        say(u, "THERE IS NOTHING THERE TO HIT.");
    } else if (!u->confirm && own_caught(u, c, &own)) {
        u->confirm = 1;
        if (own_caught(u, c, &own) > 1) {
            say(u, "THE CREW ARE TOO CLOSE!");
        } else {
            say(u, "%s IS TOO CLOSE!", seat_name(c, own, who));
        }
    } else if (u->pick == PICK_SHOT) {
        give(u, c, ORD_SHOOT, u->target);
    } else {
        give(u, c, thrown(u), u->spot);
    }
}

static void lead_choose(MissionUi *u, Campaign *c, uint8_t cmd)
{
    switch (cmd) {
    case CMD_SKIP:
        finish_playback(u, c);
        u->wait = 0;
        u->numb = 8;
        break;
    case CMD_SHOOT:
        if (!in_sight(u, c, u->seat)) {
            say(u, "NOBODY IN SIGHT. MOVE FIRST.");
            break;
        }
        ask_for(u, c, cmd);
        break;
    case CMD_MOVE:
        if (!mission_can_order(&u->m, c, u->seat, ORD_MOVE)) {
            say(u, "THEY HAVE MOVED THIS TURN.");
            break;
        }
        ask_for(u, c, cmd);
        break;
#ifdef MIS_ICONS
    case CMD_THROW:
        if (!mission_throws(&u->m, c, u->seat, ORD_FRAG) &&
            !mission_throws(&u->m, c, u->seat, ORD_EMP)) {
            say(u, "THERE IS NOTHING LEFT TO THROW.");
            break;
        }
        ask_for(u, c, cmd);
        break;
#endif
    case CMD_DECK:
        u->deck = 1;
        u->chosen = NO_CHOICE;
        break;
    case CMD_LEAD:
        set_lead(u, c, !u->lead);
        break;
    case CMD_DO:
        go_ahead(u, c);
        break;
#ifdef MIS_GHOSTS
    case CMD_HAUNT:
        pick_haunt(u);
        break;
    case CMD_WAIT:
        take_turn(u, c, DO_WATCH);
        break;
#endif
    case CMD_OTHER:
        u->confirm = 0;
#ifdef MIS_GHOSTS
        if (u->pick == PICK_GHOST) {
            break;
        }
#endif
        if (u->pick == PICK_SHOT) {
            next_shot(u, c, 1);
        } else if (mission_throws(&u->m, c, u->seat, u->pick == PICK_FRAG
                                  ? ORD_EMP : ORD_FRAG)) {
            pick_throw(u, c, u->pick == PICK_FRAG ? PICK_EMP : PICK_FRAG);
        }
        u->chosen = CMD_DO;
        break;
    case CMD_BACK:
#ifdef MIS_ICONS
        if (u->more && !u->pick) {
            u->more = u->confirm = 0;
            u->chosen = CMD_MORE;
            break;
        }
#endif
#ifdef MIS_GHOSTS
        if (u->pick == PICK_GHOST) {
            u->pick = PICK_NONE;
            u->chosen = CMD_HAUNT;
            break;
        }
#endif
        u->chosen = u->deck ? CMD_DECK : u->pick == PICK_SHOT ? CMD_SHOOT
                  : u->pick == PICK_MOVE ? CMD_MOVE : CMD_THROW;
        u->deck = u->pick = u->confirm = 0;
        break;
    default:
        ask_for(u, c, cmd);
        break;
    }
}

/* Frames to take in one thing that happens, at each speed. */
static const uint8_t lead_gap[MU_SPEEDS] = { 48, 28, 15, 7 };

static void lead_frame(MissionUi *u, Campaign *c)
{
    uint8_t i;

    if (u->wait) {
        --u->wait;
        return;
    }
    if (u->shown < u->m.events) {
        tell_paced(u, c, lead_gap[u->speed]);
        return;
    }
    if (u->want) {
        start_on(u, c, u->want);
        return;
    }
#ifdef MIS_GHOSTS
    /* Only the ghosts are left: yours has its turn, and then theirs. */
    if (crew_done(u, c) && u->m.sysop && !u->m.open &&
        !mission_locked_out(&u->m) &&
        !MIS_DID(&u->m, DID_NET) && !u->m.held[GHOST_YOU]) {
        if (!u->deck) {
            u->deck = 1;
            u->pick = PICK_NONE;
            u->chosen = NO_CHOICE;
            u->target = MIS_TGT_OP;
        }
        return;
    }
#endif
    if (crew_done(u, c)) {
        /* nobody to give orders about: on to the end of it */
        if (u->m.open) {
            end_crew_turn(u, c);
        } else {
            take_turn(u, c, DO_WATCH);
        }
        return;
    }
    if (u->m.open) {
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            if (mission_can_order(&u->m, c, i, ORD_DECIDE)) {
                return;
            }
        }
        end_crew_turn(u, c);
    }
}

/* The arrows are for the cam while something is being picked on it, and
 * otherwise for the menu and whose turn it is. So that a stick and a button
 * will do, down goes on from the last space to the menu under it, and up comes
 * back; targets only need left and right. 0 if it is not our key. */
static int lead_key(MissionUi *u, Campaign *c, int key)
{
    static const int8_t way[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
    int d = key == UI_UP ? 0 : key == UI_DOWN ? 1 : key == UI_LEFT ? 2
          : key == UI_RIGHT ? 3 : -1;

    if (mission_ui_playing(u)) {
        if (key == UI_OK) {
            lead_choose(u, c, CMD_SKIP);
        }
        return key != UI_PREV_TAB && key != UI_NEXT_TAB;
    }
    if (key == UI_BACK) {
#ifdef MIS_ICONS
        if (u->pick || u->deck || u->more) {
#else
        if (u->pick || u->deck) {
#endif
            lead_choose(u, c, CMD_BACK);
        }
        u->confirm = 0;
        return 1;
    }
    if (u->pick && (key == UI_PREV_TAB || key == UI_NEXT_TAB)) {
        lead_choose(u, c, CMD_OTHER);
        return 1;
    }
#ifdef MIS_ICONS
    /* The icons lie side by side: down goes to them, left and right along
     * them, and up back to the cam. Without a pick, up and down are for whose
     * turn it is. */
    if (u->pick && d >= 0 && u->cursor) {
        if (d == 0) {
            point_at(u, 0);
        }
        return d < 2;
    }
    if (u->pick == PICK_SHOT && d >= 0 && d < 2) {
        if (d == 1) {
            point_at(u, u->dim[1] ? 2 : 1);
        }
        return 1;
    }
    if (!u->pick && !u->deck && (key == UI_PREV_TAB || key == UI_NEXT_TAB)) {
        d = key == UI_PREV_TAB ? 0 : 1;
    }
    if (!u->pick) {
        if (u->deck || d < 0 || d >= 2) {
            return 0;
        }
        next_seat(u, c, d ? 1 : -1);
        u->confirm = 0;
        return 1;
    }
#else
    if (u->pick && d >= 0) {
        if (d < 2 && (u->pick == PICK_SHOT || u->cursor)) {
            return 0;
        }
    }
#endif
    if (u->pick && d >= 0) {
        if (u->pick == PICK_SHOT) {
            next_shot(u, c, d & 1 ? 1 : -1);
        } else if (!step_spot(u, way[d][0], way[d][1]) && d == 1) {
            point_at(u, 1);
            return 1;
        }
        u->chosen = CMD_DO;
        return 1;
    }
#ifndef MIS_ICONS
    if (!u->deck && d >= 2) {
        int was = u->seat;

        /* the netrunner comes after the last of them, and before the first */
        next_seat(u, c, d == 2 ? -1 : 1);
        u->confirm = 0;
        if (d == 2 ? u->seat >= was : u->seat <= was) {
            u->seat = (uint8_t)was;
            lead_choose(u, c, CMD_DECK);
        }
        return 1;
    }
#endif
    return 0;
}

/* Somebody or somewhere on the cam: once to pick it, again to go ahead. */
static void lead_click(MissionUi *u, Campaign *c, int x, int y)
{
    uint8_t t = clicked_target(u, x, y), i, cell;
    int cx = (x - 8) / 16, cy = (y - (SCENE_ROW - 8)) / 16, bx, by;

    if (mission_ui_playing(u)) {
        lead_choose(u, c, CMD_SKIP);
        return;
    }
#ifdef MIS_GHOSTS
    if (!u->pick) {
        if (t == MIS_TGT_OP) {
            u->deck = 1;
            u->more = 0;
            aim(u, t);
            return;
        }
        if (u->signal[GHOST_YOU] && abs(x - u->gx[GHOST_YOU]) <= 8 && abs(y - u->gy[GHOST_YOU]) <= 8) {
            u->deck = 1;
            u->more = 0;
            pick_haunt(u);
            return;
        }
    } else if (u->pick == PICK_SHOT && t == MIS_TGT_OP) {
        say(u, "BULLETS GO RIGHT THROUGH A GHOST.");
        return;
    }
#endif
    if ((u->pick == PICK_SHOT || !u->pick) && !u->deck && x >= 8 &&
        cx < FIELD_COLS && y >= SCENE_ROW - 8 && cy < FIELD_ROWS) {
        cell = (uint8_t)(MIS_TGT_RIG + FIELD_CELL(cx, cy));
        if (can_hit(u, c, u->seat, cell)) {
            t = cell;
        } else if (cy && u->m.ground[FIELD_CELL(cx, cy)] >= CELL_RIG &&
                   can_hit(u, c, u->seat, (uint8_t)(cell - FIELD_COLS))) {
            t = (uint8_t)(cell - FIELD_COLS);   /* the back end of a car */
        }
    }
    if (u->pick == PICK_SHOT || !u->pick) {
        if (t != MIS_NONE && u->deck) {
            aim(u, t);
        } else if (t != MIS_NONE && !mission_in_sight(&u->m, c, u->seat, t)) {
            say(u, "THEY CAN'T SEE THAT ONE FROM THERE.");
        } else if (t != MIS_NONE && !u->pick) {
            ask_for(u, c, CMD_SHOOT);
            if (u->pick == PICK_SHOT) {
                u->target = t;
            }
        } else if (t != MIS_NONE && t == u->target) {
            go_ahead(u, c);
        } else if (t != MIS_NONE) {
            u->target = t;
            u->confirm = 0;
        } else {
            for (i = 0; i < CAM_SQUAD_MAX; ++i) {
                mission_ui_spot(u, who_seat(i), &bx, &by);
                if (abs(x - bx) <= 10 && abs(y - by) <= 10 &&
                    mission_can_order(&u->m, c, i, ORD_DECIDE)) {
                    u->seat = i;
                    u->deck = 0;
                    u->pick = PICK_NONE;
                    u->chosen = NO_CHOICE;
                    break;
                }
            }
        }
        return;
    }
    if (x < 8 || cx >= FIELD_COLS || y < SCENE_ROW - 8 || cy >= FIELD_ROWS) {
        return;
    }
    cell = FIELD_CELL(cx, cy);
    if (cell == u->spot) {
        go_ahead(u, c);
    } else if (u->lit[cell]) {
        u->spot = cell;
        u->confirm = 0;
    }
}
#endif

#ifdef MIS_GHOSTS
/* Your ghost at theirs: now if nothing else is going on, or as soon as the
 * turn comes round. */
static void ghost_act(MissionUi *u, Campaign *c, uint8_t cmd)
{
    int now = u->shown >= u->m.events && (u->paused || mission_ui_leading(u));

    if (!mission_can(&u->m, c, cmd)) {
        say(u, u->m.held[GHOST_YOU] ? "YOUR GHOST IS SNARED THIS TURN."
               : MIS_DID(&u->m, DID_NET) ? AS_POD("YOUR GHOST HAS HAD ITS TURN.",
                                                  "ONE ATTACK A TURN.")
#ifdef MIS_POD
               : cmd == DO_MELT && u->m.melted >= MIS_MELT
                   ? "THERE IS NO MORE ARMOR TO MELT."
#endif
               : mission_cost(&u->m, cmd) > u->m.ram
                   ? "NOT ENOUGH RAM YET. IT TRICKLES BACK."
#ifdef MIS_POD
               : cmd == DO_MELT ? "THE POD IS TOO FAR OFF FOR THAT."
#endif
                   : "THE SYS-OP IS TOO FAR OFF FOR THAT.");
        return;
    }
    if (u->ask == ASK_WAITING && !mission_ui_leading(u)) {
        u->paused = 0;                       /* that is what it waited for */
    }
    if (cmd == DO_DUEL && now) {
        mission_dare(&u->m, c);
        open_duel(u, c);
        return;
    }
    if (mission_ui_leading(u)) {
        remember_names(u);
        mission_strike(&u->m, c, cmd);
        tell_from(u);
        u->chosen = NO_CHOICE;
#ifdef MIS_POD
        u->deck = 0;                         /* that was it: to the crew */
#endif
        return;
    }
    u->order = u->order == cmd ? DO_WATCH : cmd;
#ifdef MIS_POD
    if (u->order == DO_COUNTER) {
        say(u, "YOUR GHOST SEES TO THE %s.",
            OP_GEAR[mission_gear_up(&u->m)].thing);
    } else
#endif
    if (u->order) {
        say(u, u->ask == ASK_WAITING ? "YOUR GHOST GOES FOR THEM."
                                     : "YOUR GHOST GOES FOR THEM NEXT TURN.");
    }
}

static void answer(MissionUi *u, Campaign *c, uint8_t yes)
{
    remember_names(u);
    mission_answer(&u->m, yes);
    u->shown = 0;
    u->wait = 0;
    u->frames = 0;
    u->paused = 0;
    u->chosen = NO_CHOICE;
    if (yes) {
        open_duel(u, c);
    }
}
#endif

static void upload(MissionUi *u, Campaign *c, uint8_t action)
{
    if (mission_hack(&u->m, c, action, u->target)) {
        uint8_t turns = mission_hack_time(&u->m, action, u->target);

#ifdef MIS_GHOSTS
        u->haunt[GHOST_YOU] = u->m.haunt[GHOST_YOU];
#endif
#ifdef MIS_POD
        if (u->m.sysop) {                    /* that is its turn */
            if (u->order >= DO_JOLT) {
                u->order = DO_WATCH;
            }
            if (!mission_ui_leading(u) && u->ask == ASK_WAITING) {
                u->paused = 0;
            }
        }
#endif
#ifdef MIS_ORDERS
        if (u->deck) {
            u->chosen = CMD_BACK;          /* not on to the next gadget */
        }
#ifdef MIS_POD
        if (u->m.sysop && u->deck) {
            u->deck = 0;
            u->chosen = NO_CHOICE;
        }
#endif
        if (u->lead && !u->m.open && turns == 1) {
            say(u, "%s > %s: LANDS FIRST", mission_ui_hack_name(action),
                foe_called(u, u->target));
            return;
        }
#endif
        say(u, "%s > %s: %u TURN%s", mission_ui_hack_name(action),
            foe_called(u, u->target), turns, turns > 1 ? "S" : "");
#ifdef MIS_GHOSTS
    } else if (mission_locked_out(&u->m)) {
        say(u, "YOU ARE LOCKED OUT OF THIS ROOM.");
#endif
    } else if (mission_cost(&u->m, action) > u->m.ram) {
        say(u, "NOT ENOUGH RAM YET. IT TRICKLES BACK.");
#ifdef MIS_GHOSTS
    } else if (u->m.sysop && u->m.held[GHOST_YOU]) {
        say(u, "YOUR GHOST IS SNARED THIS TURN.");
    } else if (u->m.sysop && MIS_DID(&u->m, DID_WORLD)) {
        say(u, AS_POD("YOUR GHOST HAS HAD ITS TURN.",
                      "ONE HACK A TURN, WITH A SYS-OP ABOUT."));
#endif
    } else {
        say(u, "THE DECK HAS NO THREAD FREE.");
    }
}

static void show_slot(MissionUi *u, int slot)
{
    u->slot = (uint8_t)slot;
    u->tab = UI_MODE_DOSSIER;
}

static void turn_page(MissionUi *u, int by)
{
    int pages = mission_ui_pages(&u->tally);

    u->page = (uint8_t)((u->page + pages + by) % pages);
    u->chosen = u->page + 1 < pages ? CMD_PAGE : CMD_HOME;
    u->scroll = 0;
}

static void choose(MissionUi *u, Campaign *c)
{
    uint8_t cmd = u->chosen;
    int i;

#ifdef MIS_ORDERS
    if (cmd >= CMD_SHOOT && cmd <= CMD_SKIP) {
        lead_choose(u, c, cmd);
        return;
    }
#endif
    if (cmd != DO_ABORT) {
        u->confirm = 0;
    }
    switch (cmd) {
    case CMD_NOTE:
        say(u, u->m.foe[u->target % MIS_FOES].frozen ||
               uploading_to(u, u->target)
                   ? "THAT ONE IS ALREADY BEING SEEN TO."
                   : "BUY QUICK-HACKS AT PATCH'S STALL.");
        break;
#ifdef MIS_ICONS
    case CMD_MORE:
        u->more = 1;
        u->chosen = NO_CHOICE;
        break;
    case CMD_MAP:
        u->tab = UI_MODE_MAP;
        break;
    case CMD_CREW:
        show_slot(u, UI_SLOT_DECK);
#ifdef MIS_ORDERS
        if (mission_ui_leading(u)) {
            show_slot(u, u->seat + 1);
        }
#endif
        break;
#endif
    case CMD_RUN:
        u->paused = !u->paused;
        break;
    case CMD_SPEED:
        u->speed = (uint8_t)((u->speed + 1) % MU_SPEEDS);
        u->frames = 0;
        break;
    case CMD_NEXT:
        finish_playback(u, c);
        mission_next_room(&u->m, c);
        open_room(u, c);
        say(u, "NEXT ROOM: %s", mission_room_name(&u->m));
        if (u->m.sysop) {
#ifdef MIS_GHOSTS
            say(u, "A SYS-OP HAUNTS THIS ROOM. TAKE THEIR");
            say(u, "SIGNAL TO ZERO, AND THE SYSTEM IS YOURS.");
#ifdef MIS_POD
            say(u, "THEY SIT IN THAT POD. IT SOAKS %u.",
                mission_pod_soak(&u->m));
            if (mission_gear(u->m.sysop)) {
                say(u, "%s", OP_GEAR[mission_gear(u->m.sysop)].watch);
            }
#endif
#else
            say(u, "A SYS-OP HAS THE SYSTEM. YOU ARE");
            say(u, "JACKED IN. BEAT THEM TO TAKE IT.");
#endif
        }
        break;
    case CMD_SETTLE:
        finish_playback(u, c);
        mission_settle(&u->m, c, &u->tally);
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {      /* everyone is patched up */
            u->seat_hp[i] = c->squad[i].level ? c->squad[i].hp : 0;
        }
        u->view = MV_TALLY;
        u->page = 0;
        u->tab = UI_MODE_CAM;
        say(u, u->tally.won ? "CONTRACT CLOSED." : "CONTRACT LOST.");
        for (i = 0; i < CAM_SQUAD_MAX; ++i) {
            if (u->tally.laid & (1 << i)) {
                say(u, "%s IS LAID UP: %u DAYS.", u->tally.was[i].name,
                    CAM_LAID_UP);
            }
        }
        if (u->tally.fixer_id < HUB_FIXERS) {      /* and they call it in  */
            const char *const *talk = FIXER_TALK[u->tally.fixer_id]
                [u->tally.won ? TALK_GOOD : TALK_BAD][c->day % TALK_WAYS];

            say(u, "%s: %s", hub_fixer_name(u->tally.fixer_id), talk[0]);
            say(u, "%s", talk[1]);
        }
        break;
    case CMD_PAGE:
        turn_page(u, 1);
        break;
    case CMD_CRACK:
        finish_playback(u, c);
        if (!mission_can_crack(&u->m)) {
            say(u, "NOT ENOUGH RAM FOR THE SAFE.");
            break;
        }
        remember_names(u);
        mission_crack(&u->m, c);
        u->shown = 0;
        u->wait = 0;
        break;
    case CMD_HOME:
        u->done = 1;
        break;
    case DO_ABORT:
        if (!u->confirm) {
            u->confirm = 1;
        } else {
            u->confirm = 0;
            take_turn(u, c, DO_ABORT);
            finish_playback(u, c);
        }
        break;
    case DO_IFF:
    case DO_OPTIC:
    case DO_SERVO:
        upload(u, c, cmd);
        break;
    case CMD_DUEL:
        open_duel(u, c);
        break;
#ifdef MIS_GHOSTS
    case DO_JOLT:
    case DO_SNARE:
    case DO_SHOVE:
    case DO_DUEL:
#ifdef MIS_POD
    case DO_MELT:
    case DO_COUNTER:
#endif
        ghost_act(u, c, cmd);
        break;
    case CMD_ACCEPT:
        answer(u, c, 1);
        break;
    case CMD_REFUSE:
        answer(u, c, 0);
        break;
#endif
    default:                        /* a payload or gadget, next turn */
        if (cmd == DO_PAYLOAD && !mission_can(&u->m, c, cmd)) {
            say(u, "NOTHING HERE FOR IT TO HIT.");
            break;
        }
        u->order = u->order == cmd ? DO_WATCH : cmd;
        if (u->order) {
#ifdef MIS_ORDERS
            if (u->lead && !u->m.open) {
                say(u, "READY. IT GOES BEFORE THE CREW DO.");
                break;
            }
#endif
            say(u, "READY FOR THE NEXT TURN.");
        }
        break;
    }
}

static void faster(MissionUi *u, int step)
{
    int s = u->speed + step;

    if (s >= 0 && s < MU_SPEEDS) {
        u->speed = (uint8_t)s;
        u->frames = 0;
    }
}

static int fighting(const MissionUi *u)
{
    return u->view == MV_MENU && u->m.phase == MIS_COMBAT;
}

/* The views in the order their buttons are drawn. */
static const uint8_t views[HUD_TABS] = {
    UI_MODE_DOSSIER, UI_MODE_HACK, UI_MODE_MAP, UI_MODE_CAM
};

static void step_tab(MissionUi *u, int by)
{
    int i = 0;

    while (i < HUD_TABS - 1 && views[i] != u->tab) {
        ++i;
    }
    u->tab = views[(i + HUD_TABS + by) % HUD_TABS];
#ifdef MIS_ICONS
    if (u->tab == UI_MODE_HACK) {            /* that is on the cam's icons */
        step_tab(u, by);
    }
#endif
}

#ifndef MIS_ICONS
/* 1 if right has nothing left to go through in the pane, so that it goes on
 * to the buttons beside it: how a joystick gets to them. */
static int off_the_pane(const MissionUi *u)
{
    uint8_t t;

    if (u->tab == UI_MODE_DOSSIER) {
        return u->slot == SLOT_TARGET;
    }
    if (u->tab == UI_MODE_CAM && fighting(u)) {
        t = u->target <= MIS_TGT_TURRET ? (uint8_t)(u->target + 1) : 0;
        for (; t <= MIS_TGT_TURRET; ++t) {
            if (standing(u, t)) {
                return 0;
            }
        }
    }
    return 1;
}
#endif

#ifdef MIS_ICONS
/* On the cam, for whatever lead_key() has no use for: left and right go along
 * the icons, up and down through the targets. */
static void cam_key(MissionUi *u, Campaign *c, int key)
{
    int on = key == UI_DOWN || key == UI_RIGHT || key == UI_NEXT_TAB;

    switch (key) {
    case UI_UP:
    case UI_DOWN:
    case UI_PREV_TAB:
    case UI_NEXT_TAB:
        if (fighting(u)) {
            cycle_target(u, on ? 1 : -1);
            break;
        }
        /* fall through */
    case UI_LEFT:
    case UI_RIGHT:
        point_at(u, (u->cursor + u->count + (on ? 1 : -1)) % u->count);
        break;
    case UI_OK:
        choose(u, c);
        break;
    case UI_BACK:
        u->confirm = 0;
        if (u->more) {
            u->more = 0;
            u->chosen = CMD_MORE;
        } else if (fighting(u)) {
            u->paused = !u->paused;
        }
        break;
    default:
        break;
    }
}
#endif

static void van_key(MissionUi *u, Campaign *c, int key, char ch)
{
    mission_ui_commands(u, c);
    if (key == UI_CHAR) {
        switch (ch) {
        case 'w': case 'W': key = UI_UP; break;
        case 's': case 'S': key = UI_DOWN; break;
        case 'a': case 'A': key = UI_LEFT; break;
        case 'd': case 'D': key = UI_RIGHT; break;
        case ' ': key = UI_OK; break;
        case 'p': case 'P':
#ifdef MIS_ORDERS
            if (mission_ui_leading(u)) {
                return;                      /* there is no clock to stop */
            }
#endif
            if (fighting(u)) {
                u->paused = !u->paused;
            }
            return;
#ifdef MIS_ORDERS
        case 'o': case 'O':
            if (u->view == MV_MENU) {
                u->tab = UI_MODE_CAM;
                u->panel = 0;
                set_lead(u, c, !u->lead);
            }
            return;
#endif
        case '+': case '=': faster(u, 1); return;
        case '-': case '_': faster(u, -1); return;
        default: break;
        }
    }
    if (u->view == MV_TALLY) {
        if (key == UI_PREV_TAB || key == UI_NEXT_TAB) {
            turn_page(u, key == UI_PREV_TAB ? -1 : 1);
        } else if (key == UI_OK) {
            choose(u, c);
        } else if ((key == UI_UP || key == UI_DOWN) && u->count > 1) {
            point_at(u, !u->cursor);
        } else if (key == UI_LEFT || key == UI_RIGHT) {
            turn_page(u, key == UI_LEFT ? -1 : 1);
        }
        return;
    }
    if (u->panel && key != UI_ERASE) {
        if (key <= UI_RIGHT) {
            u->panel = hud_tab_step(u->panel, key);
            return;
        }
        if (key == UI_OK) {
            u->tab = views[u->panel - 1];
        }
        u->panel = 0;
        if (key == UI_OK || key == UI_BACK) {
            return;
        }
    }
    if (key == UI_CHAR) {
        if (ch == 'c' || ch == 'C') {
            u->tab = UI_MODE_DOSSIER;
        } else if (ch == 'h' || ch == 'H') {
#ifdef MIS_ICONS
            u->tab = UI_MODE_CAM;
#ifdef MIS_ORDERS
            if (mission_ui_leading(u) && !mission_ui_playing(u)) {
                u->pick = u->more = u->confirm = 0;
                u->deck = 1;
                u->chosen = NO_CHOICE;
            }
#endif
#else
            u->tab = UI_MODE_HACK;
#endif
        } else if (ch == 'm' || ch == 'M') {
            u->tab = UI_MODE_MAP;
        } else if (ch == 'v' || ch == 'V') {
            u->tab = UI_MODE_CAM;
        } else if (ch == 't' || ch == 'T') {
#ifdef MIS_ICONS
            step_tab(u, 1);
#else
            u->tab = (uint8_t)((u->tab + 1) % UI_MODE_COUNT);
#endif
        } else if (ch == 'e' || ch == 'E') {
            show_slot(u, SLOT_TARGET);
        } else if (ch >= '0' && ch <= '5') {
            show_slot(u, ch - '0');
        }
        return;
    }
#ifdef MIS_ORDERS
    if (u->tab == UI_MODE_CAM && mission_ui_leading(u) &&
        lead_key(u, c, key)) {
        return;
    }
#endif
#ifdef MIS_ICONS
    if (u->tab == UI_MODE_CAM) {
        cam_key(u, c, key);
        return;
    }
#endif
    if (key == UI_PREV_TAB || key == UI_NEXT_TAB) {
        step_tab(u, key == UI_PREV_TAB ? -1 : 1);
        return;
    }
#ifndef MIS_ICONS
    if (key == UI_RIGHT && off_the_pane(u)) {
        u->panel = 1;
        u->confirm = 0;
        return;
    }
#endif
    if (u->tab != UI_MODE_CAM) {           /* a page over the cam */
#ifdef MIS_ICONS
        u->more = 0;
#endif
        if (key == UI_OK || key == UI_BACK) {
            u->tab = UI_MODE_CAM;
        } else if (u->tab == UI_MODE_DOSSIER &&
                   (key == UI_LEFT || key == UI_RIGHT)) {
            u->slot = (uint8_t)((u->slot + (key == UI_LEFT ? 6 : 1)) % 7);
        }
        return;
    }
    switch (key) {
    case UI_UP:
        point_at(u, (u->cursor + u->count - 1) % u->count);
        break;
    case UI_DOWN:
        point_at(u, (u->cursor + 1) % u->count);
        break;
    case UI_LEFT:
    case UI_RIGHT:
        if (fighting(u)) {
            cycle_target(u, key == UI_LEFT ? -1 : 1);
        }
        break;
    case UI_OK:
        choose(u, c);
        break;
    case UI_BACK:
        u->confirm = 0;
        if (fighting(u)) {
            u->paused = !u->paused;
        }
        break;
    default:
        break;
    }
}

void mission_ui_key(MissionUi *u, Campaign *c, int key, char ch)
{
    if (u->view == MV_DUEL) {
        duel_key(u, key, ch);
        return;
    }
    /* Still hammering the button when the round ended. */
    if (u->numb && (key == UI_OK || (key == UI_CHAR && ch == ' '))) {
        return;
    }
#ifdef MIS_ICONS
    u->rooted = 0;                           /* read, and on with it */
#endif
    if (u->view != MV_HACK) {
        van_key(u, c, key, ch);
        return;
    }
    if (key == UI_BACK && u->sh.phase == PHASE_READY) {
        u->view = MV_MENU;                   /* nothing spent */
        u->tab = UI_MODE_CAM;
        say(u, "BACKED OUT.");
        u->done = u->pending == DO_COUNT;
    } else if (key == UI_CHAR && (ch == 'a' || ch == 'A')) {
        autorun(u);
    } else if (key == UI_OK && u->sh.phase == PHASE_RESULT &&
               (u->sh.phase_ticks > RESTART_DELAY || bj_result.used_autorun)) {
        close_deck(u, c);
    }
}

/* The cam: who was clicked on, by their mark or the name under it. */
static uint8_t clicked_target(const MissionUi *u, int x, int y)
{
    uint8_t i, best = MIS_NONE;
    int bx, by, d, nearest = 10000;

    for (i = 0; i <= LAST_TARGET; ++i) {
        if (!standing(u, NTH_TARGET(i))) {
            continue;
        }
        mission_ui_spot(u, who_target(NTH_TARGET(i)), &bx, &by);
        if (x >= bx - 24 && x <= bx + 24 && y >= by - 10 && y <= by + 14) {
            d = (x - bx) * (x - bx) + (y - by - 3) * (y - by - 3);
            if (d < nearest) {
                nearest = d;
                best = NTH_TARGET(i);
            }
        }
    }
    return best;
}

#ifdef MIS_ICONS
/* You, the crew or the driver, along the foot. Once is whose turn it is to be,
 * if it can be; otherwise, and again, it is their page. */
void mission_ui_strip_at(int slot, int *x, int *y)
{
    int crew = slot && slot != UI_SLOT_DRV;

    *x = crew ? (1 + ((slot - 1) & 1)) * MU_STRIP_STEP : 0;
    *y = MU_STRIP_Y + ((crew ? slot > 2 : slot) ? MU_STRIP_TALL : 0);
}

static void strip_click(MissionUi *u, Campaign *c, int slot)
{
    if (u->view == MV_TALLY || slot > UI_SLOT_DRV) {
        return;
    }
#ifdef MIS_ORDERS
    if (u->tab == UI_MODE_CAM && mission_ui_leading(u) &&
        !mission_ui_playing(u) && slot != UI_SLOT_DRV) {
        uint8_t seat = (uint8_t)(slot - 1);

        if (!slot && !u->deck) {
            u->pick = u->more = u->confirm = 0;
            u->deck = 1;
            u->chosen = NO_CHOICE;
            return;
        }
        if (slot && (u->deck || seat != u->seat) &&
            mission_can_order(&u->m, c, seat, ORD_DECIDE)) {
            u->pick = u->more = u->deck = u->confirm = 0;
            u->seat = seat;
            u->chosen = NO_CHOICE;
            return;
        }
    }
#endif
    show_slot(u, slot);
}

/* On an icon, or the words under them for the one picked. */
static void key_click(MissionUi *u, Campaign *c, int px, int py)
{
    int step, n = mission_ui_keys(u, &step), i = px / step;

    if (py >= MU_KEYS_Y + MU_KEYS_TALL) {
        i = u->cursor - u->scroll;
    }
    if (i < n) {
        if (u->cursor != u->scroll + i) {
            point_at(u, u->scroll + i);
        }
        choose(u, c);
    }
}
#endif

void mission_ui_click(MissionUi *u, Campaign *c, int x, int y)
{
    int i, px = x - PANE_X, py = y - PANE_Y;

    if (u->view == MV_DUEL) {
        duel_click(u, px, py);
        return;
    }
    if (u->view == MV_HACK) {
        u->tapped |= BJ_IN_FIRE;
        return;
    }
#ifdef MIS_ICONS
    u->rooted = 0;
#endif
    mission_ui_commands(u, c);
    u->panel = 0;
#ifdef MIS_ICONS
    if (y >= MU_STRIP_Y && x < MU_STRIP_STEP * 3) {
        int slot, left, top;

        for (slot = 0; slot <= UI_SLOT_DRV; ++slot) {
            mission_ui_strip_at(slot, &left, &top);
            if (x >= left && x < left + MU_STRIP_STEP && y >= top &&
                y < top + MU_STRIP_TALL) {
                strip_click(u, c, slot);
                break;
            }
        }
        return;
    }
    if (y >= 8 && y < 16 && x >= 224 && fighting(u)) {          /* the clock */
        if (x >= 288) {
            u->speed = (uint8_t)((u->speed + 1) % MU_SPEEDS);
            u->frames = 0;
#ifdef MIS_ORDERS
        } else if (mission_ui_leading(u)) {
            return;
#endif
        } else {
            u->paused = !u->paused;
        }
        return;
    }
#else
    if (hud_rail_hit(x, y) >= 0) {                     /* the squad */
        if (u->view != MV_TALLY) {
            show_slot(u, hud_rail_hit(x, y));
        }
        return;
    }
    if (hud_tab_hit(x, y) >= 0) {                      /* the views */
        if (u->view != MV_TALLY) {
            u->tab = views[hud_tab_hit(x, y)];
        }
        return;
    }
    if (y >= 168 && y < 176) {                         /* the clock */
        if (fighting(u) && x >= 288) {
            u->speed = (uint8_t)((u->speed + 1) % MU_SPEEDS);
            u->frames = 0;
#ifdef MIS_ORDERS
        } else if (mission_ui_leading(u)) {
            return;
#endif
        } else if (fighting(u) && x >= 224) {
            u->paused = !u->paused;
        }
        return;
    }
#endif
    if (px < 0 || px >= BJ_PANE_W || py < 0 || py >= BJ_PANE_H) {
        return;
    }
    if (u->view == MV_MENU && u->tab != UI_MODE_CAM) {
        u->tab = UI_MODE_CAM;
        return;
    }
#ifdef MIS_ICONS
    if (py >= MU_KEYS_Y && u->view != MV_TALLY) {
        key_click(u, c, px, py);
        return;
    }
#endif
    if (py >= 112) {                                   /* the commands */
        i = u->scroll + (py - 112) / 8;
#ifdef MIS_ORDERS
        /* the arrows at the end of the list's top and bottom rows */
        if (px >= BJ_PANE_W - 16) {
            if (i == u->scroll && u->scroll) {
                point_at(u, u->scroll - 1);
                return;
            }
            if (i == u->scroll + MU_ROWS - 1 && i + 1 < u->count) {
                point_at(u, i + 1);
                return;
            }
        }
#endif
        if (i < u->count) {
            if (u->cursor != i) {
                point_at(u, i);
            }
            choose(u, c);
        }
#ifdef MIS_ORDERS
    } else if (mission_ui_leading(u)) {
        lead_click(u, c, px, py);
#endif
    } else if (fighting(u)) {
        uint8_t t = clicked_target(u, px, py);

        if (t != MIS_NONE) {
            aim(u, t);
        }
    }
}

/* The turn on the cam: what happened in it one thing at a time, then the
 * next one. */
static void play_turn(MissionUi *u, Campaign *c);
static void van_frame(MissionUi *u, Campaign *c);

/* What goes on whether or not anyone is told of it: shots fade, people walk. */
static void linger(MissionUi *u)
{
    uint8_t i;

    for (i = 0; i < MU_FX; ++i) {
        if (u->fx[i].kind && ++u->fx[i].age >= u->fx[i].life) {
            u->fx[i].kind = FX_NONE;
        }
    }
    walk(u);
}

/* In the dash, or up against the Sys-Op. */
static void deck_frame(MissionUi *u, Campaign *c, uint8_t held,
                       uint8_t tapped)
{
    if (u->deaf) {
        u->deaf = 0;
        tapped = 0;
    }
    u->held = held;
    u->tapped |= tapped;
    u->clock = (uint8_t)(u->clock + 5);          /* five steps in six frames */
    if (u->clock >= 6) {
        u->clock = (uint8_t)(u->clock - 6);
        if (u->view == MV_DUEL) {
            duel_tick(u, c);
        } else {
            deck_tick(u, c);
        }
    }
}

/* The parts are apart so that the C64 need not bring in the one it is not
 * going to use. */
void mission_ui_frame(MissionUi *u, Campaign *c, uint8_t held,
                      uint8_t tapped)
{
    uint8_t deck = u->view == MV_HACK || u->view == MV_DUEL;

    ++u->sh.clock;
    if (u->sh.ui.alert_ticks) {
        --u->sh.ui.alert_ticks;
    }
#ifdef GW_C64
    /* Nobody sees them move from the deck, so the C64 lets them wait. */
    if (!deck) {
        linger(u);
    }
#else
    linger(u);
#endif
    if (deck) {
        deck_frame(u, c, held, tapped);
    } else {
        van_frame(u, c);
    }
}

static void van_frame(MissionUi *u, Campaign *c)
{
    if (u->numb) {
        --u->numb;
    }
#ifdef MIS_ICONS
    /* The room waits while the news of a win is up. */
    if (u->rooted && u->view == MV_MENU && u->shown >= u->m.events) {
        --u->rooted;
        return;
    }
#endif

#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        if (u->tab == UI_MODE_CAM) {
            lead_frame(u, c);
        }
        return;
    }
#endif
    /* Time only passes on the cam: the other pages hold it. */
    if (u->view != MV_MENU || u->tab != UI_MODE_CAM ||
        (u->paused && u->m.phase == MIS_COMBAT &&
         !mission_duel_due(&u->m))) {
        return;
    }
    /* The Sys-Op does not wait to be asked, only for the room to be seen. */
#ifdef MIS_POD
    if (u->shown >= u->m.events) {           /* it has spread since */
        u->gas = u->m.gas;
        u->lights = u->m.lights;
    }
#endif
    if (u->shown >= u->m.events && mission_duel_due(&u->m)) {
#ifdef MIS_GHOSTS
        if (mission_dared(&u->m)) {          /* it is up to you */
            return;
        }
#endif
        if (++u->due >= DUE_FRAMES) {
            open_duel(u, c);
        }
        return;
    }
    /* most of the time there is only waiting to do */
    if (u->shown < u->m.events ? u->wait != 0
        : u->m.phase != MIS_COMBAT ||
          u->frames + 1u < turn_frames[u->speed]) {
        if (u->shown < u->m.events) {
            --u->wait;
        }
        if (u->m.phase == MIS_COMBAT &&
            u->frames < turn_frames[u->speed]) {
            ++u->frames;
        }
        return;
    }
    play_turn(u, c);
}

/* The next thing that happened, and this many frames to take it in. */
static void tell_paced(MissionUi *u, const Campaign *c, int gap)
{
    const MisEvent *e = &u->m.event[u->shown];

    if (e->type == EV_MOVE) {
        int x, y, dist;

        mission_ui_spot(u, e->a, &x, &y);
        dist = abs(SCENE_CELL_X(e->v) - x);
        if (abs(SCENE_CELL_Y(e->v) - y) > dist) {
            dist = abs(SCENE_CELL_Y(e->v) - y);
        }
        /* there by the time the next thing happens */
        u->pace[e->a] = (uint8_t)(dist / (gap < 1 ? 1 : gap) + 1);
    }
    u->wait = gap < 2 ? 1 : (uint8_t)(gap - 1);
    tell_next(u, c);
}

#ifdef MIS_GHOSTS
/* Before a turn starts: if your ghost could go for theirs and nobody has said
 * anything, the clock stops to ask. 1 if it has. */
static uint8_t ask_ghost(MissionUi *u, const Campaign *c)
{
    uint8_t a;

    if (u->ask != ASK_NOT_YET) {
        return 0;
    }
    for (a = DO_JOLT; a < DO_COUNT && !mission_can(&u->m, c, a); ++a) {
    }
    if (a >= DO_COUNT) {
        return 0;
    }
    u->ask = ASK_WAITING;
    u->ask_from = u->target;
    u->paused = 1;
    u->target = MIS_TGT_OP;
    u->chosen = a;                           /* on one that can be done */
    u->confirm = 0;
#ifdef MIS_ICONS
    u->more = 0;
#endif
    return 1;
}

/* Answered: back to whoever was in the sights. */
static void asked_ghost(MissionUi *u)
{
    if (u->ask == ASK_WAITING && u->target == MIS_TGT_OP) {
        aim(u, u->ask_from);
    }
    u->ask = ASK_NOT_YET;
}
#endif

static void play_turn(MissionUi *u, Campaign *c)
{
    if (u->shown < u->m.events) {
        int k, moves = 0, gap;

        for (k = 0; k < u->m.events; ++k) {
            moves += u->m.event[k].type == EV_MOVE;
        }
        /* a move counts for three of anything else */
        gap = turn_frames[u->speed] / (u->m.events + 2 * moves + 1);
        tell_paced(u, c, u->m.event[u->shown].type == EV_MOVE ? 3 * gap : gap);
    }
    if (u->m.phase != MIS_COMBAT) {
        return;
    }
    if (u->frames < turn_frames[u->speed]) {
        ++u->frames;
    }
    if (u->frames >= turn_frames[u->speed] && u->shown >= u->m.events) {
        uint8_t order = u->order && mission_can(&u->m, c, u->order)
                            ? u->order : DO_WATCH;

        u->order = DO_WATCH;
#ifdef MIS_GHOSTS
        if (mission_duel_due(&u->m) || (!order && ask_ghost(u, c))) {
            return;
        }
        if (order == DO_DUEL) {
            mission_dare(&u->m, c);
            open_duel(u, c);
            return;
        }
        asked_ghost(u);
#endif
        take_turn(u, c, order);
    }
}

uint8_t mission_ui_hacking(const MissionUi *u)
{
    return u->view == MV_HACK || u->view == MV_DUEL;
}

const char *mission_ui_selected(MissionUi *u, const Campaign *c)
{
    mission_ui_commands(u, c);
    return u->label[u->cursor];
}
