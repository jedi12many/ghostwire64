/* Drawing the job: the HUD frame, the cam and the netrunner's other pages.
 * See mission_ui.h. Everyone on the cam is a dot with a name, walking the
 * ground in scene.c; only the big threats and defences get an icon. */
#include "mission_ui.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "hub.h"
#include "hud.h"
#include "portrait.h"
#ifdef GW_C64
#include "shell64.h"
#endif
#ifdef MIS_ICONS
#include "mission_card.h"
#endif

/* The room on the cam, pane-local. */
#define ROOM_Y       SCENE_Y
#define INFO_Y       104
#define CMD_Y        112

static const char *cond_name[3] = { "MINT", "FAIR", "JUNK" };

/* --- small tools ---------------------------------------------------------- */

/* Pane-local text. */
static void text(int col, int y, const char *s, int color)
{
    gfx_text(PANE_X + col * 8, PANE_Y + y, s, color);
}

static void textf(int col, int y, int color, const char *fmt, ...)
{
    char buf[MU_COLS + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    text(col, y, buf, color);
}

#ifndef MIS_ICONS
static void scr(int x, int y, int color, const char *fmt, ...)
{
    char buf[UI_COLS + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    gfx_text(x, y, buf, color);
}
#endif

/* --- the frame ------------------------------------------------------------ */

#ifndef MIS_ICONS
static void top_bar(const MissionUi *u, const Campaign *c)
{
    static const char *title[UI_MODE_COUNT] = {
        "DOSSIER", "DECK", "MAP", "MISSION CAM"
    };
    char right[8];

    if (u->m.story) {
        if (u->m.story >= CAM_ARCS) {
            snprintf(right, sizeof right, "END");
        } else {
            snprintf(right, sizeof right, "ARC%u", u->m.story % 10u);
        }
    } else {
        snprintf(right, sizeof right, "SEC%u", u->m.def.sec_level % 100u);
    }
    hud_top(c, right, u->drill ? "TRAINING"
                      : u->view == MV_TALLY ? "LEDGER"
                                          : title[u->tab % UI_MODE_COUNT]);
}

/* The borders either side of the middle pane; they flash on an alarm. */
static void borders(const MissionUi *u)
{
    int color = C_LBLUE;

    if (u->sh.ui.alert_ticks && ((u->sh.ui.alert_ticks / 6) & 1)) {
        color = u->sh.ui.alert_color;
    }
    hud_borders(color);
}

#ifdef MIS_ORDERS
/* The rail's slot for whoever is up: the netrunner at the deck, one of the
 * crew, or nobody while the others have their turn. */
static int whose(const MissionUi *u)
{
    if (mission_ui_playing(u) && !u->m.open) {
        return HUD_NO_SLOT;
    }
    return u->deck ? 0 : 1 + u->seat;
}
#endif

static void rail(const MissionUi *u, const Campaign *c)
{
    static const char *const key[HUD_TABS] = { "[C]", "[H]", "[M]", "[V]" };
    static const char *const tab[HUD_TABS] = { "CHAR", "HACK", "MAP", "CAM" };
    static const uint8_t mode[HUD_TABS] = {
        UI_MODE_DOSSIER, UI_MODE_HACK, UI_MODE_MAP, UI_MODE_CAM
    };
    int i, active = -1;

    for (i = 0; i < HUD_TABS; ++i) {
        if (u->tab == mode[i]) {
            active = i;
        }
    }
    if (u->view == MV_TALLY) {             /* the ledger is none of these */
        active = -1;
    }
#ifdef MIS_ORDERS
    if (u->tab == UI_MODE_CAM && mission_ui_leading(u)) {
        hud_rail(c, u->seat_hp, whose(u));
        hud_tabs(key, tab, active, u->panel);
        return;
    }
#endif
    hud_rail(c, u->seat_hp,
             u->tab == UI_MODE_DOSSIER ? u->slot : HUD_NO_SLOT);
    hud_tabs(key, tab, active, u->panel);
}

static void bottom(const MissionUi *u, const Campaign *c)
{
    int i;

    gfx_rect(0, HUD_STATUS_Y, SCREEN_W, 8, C_BLUE);
    gfx_text(0, HUD_STATUS_Y, "MU", C_WHITE);
    hud_bar(18, HUD_STATUS_Y + 1, 40, 6, u->m.ram, u->m.ram_max, C_CYAN);
    scr(60, HUD_STATUS_Y, C_WHITE, "%u/%u", u->m.ram, u->m.ram_max);
    scr(112, HUD_STATUS_Y, C_LGREEN, "EMP:%u", c->items[ITEM_EMP]);
    scr(168, HUD_STATUS_Y, C_LGREEN, "FRAG:%u", c->items[ITEM_FRAG]);
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        scr(224, HUD_STATUS_Y, C_YELLOW, "TURN %u",
            u->m.turn + (u->m.open || mission_ui_playing(u) ? 0u : 1u));
        scr(288, HUD_STATUS_Y, C_WHITE, "%s", mission_ui_speed_name(u));
    } else
#endif
    if (u->view == MV_MENU && u->m.phase == MIS_COMBAT) {
        scr(224, HUD_STATUS_Y, u->paused ? C_YELLOW : C_LGREEN,
            u->paused ? "PAUSED" : "RUNNING");
        scr(288, HUD_STATUS_Y, C_WHITE, "%s", mission_ui_speed_name(u));
    }
    for (i = 0; i < MU_LOG; ++i) {
        gfx_text(0, HUD_LOG_Y + i * 8, u->log[i],
                 i == MU_LOG - 1 ? C_LGREEN : C_LBLUE);
    }
}
#endif

/* --- the cam -------------------------------------------------------------- */

/* Names on the cam in a letter three pixels wide, so that eight people can
 * walk past each other and still be told apart. */
static uint16_t glyph3(char ch)
{
    /* five rows of three, from the top bit down */
    static const uint16_t az[26] = {
        0x57DA, 0xD75C, 0x7246, 0xD6DC, 0xF34E, 0xF348,
        0x72D6, 0xB7DA, 0xE92E, 0x24D4, 0xB75A, 0x924E,
        0xBFDA, 0xD6DA, 0x56D4, 0xD748, 0x56F6, 0xD75A,
        0x711C, 0xE924, 0xB6DE, 0xB6D4, 0xB7FA, 0xB55A,
        0xB524, 0xE54E
    };
    static const uint16_t digit[10] = {
        0xF6DE, 0x592E, 0xC54E, 0xC51C, 0xB792,
        0xF31C, 0x73DE, 0xE524, 0xF7DE, 0xF79C
    };

    if (ch >= 'A' && ch <= 'Z') {
        return az[ch - 'A'];
    }
    if (ch >= 'a' && ch <= 'z') {
        return az[ch - 'a'];
    }
    if (ch >= '0' && ch <= '9') {
        return digit[ch - '0'];
    }
    return ch == '-' ? 0x0380 : ch == '.' ? 0x0004 : 0;
}

#ifdef MIS_ICONS
uint16_t mission_glyph(char ch)
{
    return ch == ',' ? 0x0028 : ch == '\'' ? 0x4800 : glyph3(ch);
}
#endif

/* Pane-local, centred on x, kept inside the walls, with a shadow. Two letters
 * make one pattern. */
static void tiny(int x, int y, const char *s, int color)
{
    int w = (int)strlen(s) * 4 - 1, left = x - w / 2;
    uint8_t bits[8], i;

    if (left < 2) {
        left = 2;
    }
    if (left + w > BJ_PANE_W - 3) {
        left = BJ_PANE_W - 3 - w;
    }
    left += PANE_X;
    y += PANE_Y;
    bits[5] = bits[6] = bits[7] = 0;
    while (*s) {
        uint16_t a = glyph3(*s++), b = 0;

        if (*s) {
            b = glyph3(*s++);
        }
        for (i = 0; i < 5; ++i) {
            bits[i] = (uint8_t)((uint8_t)(a >> 8) & 0xE0) |
                      (uint8_t)((uint8_t)(b >> 12) & 0x0E);
            a <<= 3;
            b <<= 3;
        }
        gfx_glyph(left + 1, y + 1, bits, 1, C_BLACK);
        gfx_glyph(left, y, bits, 1, color);
        left += 8;
    }
}

/* A dot with cut corners. */
static void dot(int x, int y, int color)
{
    gfx_rect(x - 2, y - 3, 5, 7, color);
    gfx_rect(x - 3, y - 2, 7, 5, color);
}

static void cross(int x, int y, int color)
{
    int i;

    for (i = -3; i <= 3; ++i) {
        gfx_px(x + i, y + i, color);
        gfx_px(x + i, y - i, color);
    }
}

/* Flickering over a wrecked machine. */
static void flames(int x, int y, unsigned clock)
{
    int i;

    for (i = -3; i <= 3; ++i) {
        int h = 2 + (int)((clock / 6 + (unsigned)(i * 5 + 20)) * 7 % 6);

        gfx_rect(x + i, y + 3 - h, 1, h, C_ORANGE);
        gfx_rect(x + i, y + 3 - h / 2, 1, h / 2, C_YELLOW);
    }
}

/* The last of each corp's seven. */
static int boss(const Foe *f)
{
    return f->archetype < PG_BLADES &&
           f->archetype % PG_CORP_UNITS == PG_CORP_UNITS - 1;
}

/* Short enough to walk about with, in CORP_ENEMY_TABLE order. */
static const char *const tag[PG_ARCHETYPES] = {
    "GUARD", "WELDER", "ENFRCR", "LOADER", "HEAVY", "DRONE", "ONI",
    "SENTRY", "CAM", "AGENT", "PULSE", "SONIC", "STROBE", "BLADE",
    "GUARD", "CHEM", "TROOPR", "HOUND", "TOXIN", "BRUTE", "JUGGER",
    "GUARD", "TELLER", "OFFICR", "WALKER", "SARGE", "BIPED", "CAPTN",
    "RONIN", "MIRROR", "SABER", "DUELST",
#ifdef PG_SWARM
    "HIVE"
#endif
};

/* The ones who carry a blade: the Ghost-Blade and every corp's swordsman. */
static int swordsman(const Foe *f)
{
    return (f->archetype >= PG_BLADES && mission_melee(f->archetype)) ||
           (f->archetype == 13 && mission_melee(f->archetype));
}

#ifndef GW_C64
/* Held up beside them: hilt, guard and a long edge. */
static void sword(int x, int y)
{
    int i;

    for (i = 0; i < 9; ++i) {
        gfx_px(x + 4 + i / 2, y + 1 - i, C_WHITE);
        gfx_px(x + 5 + i / 2, y + 1 - i, C_LGREY);
    }
    gfx_rect(x + 2, y + 2, 5, 1, C_YELLOW);
    gfx_rect(x + 3, y + 3, 2, 2, C_BROWN);
}

#endif

/* A hit throws them off their feet for a moment. */
static int stagger(const MissionUi *u, int who)
{
    return u->reel[who] ? (u->reel[who] & 2 ? 2 : -1) : 0;
}

static void corpses(const MissionUi *u, const Campaign *c)
{
    int i, x, y;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (c->squad[i].level && !u->seat_hp[i]) {
            mission_ui_spot(u, (uint8_t)(WHO_SEAT + i), &x, &y);
            cross(PANE_X + x, PANE_Y + y, C_RED);
            tiny(x, y + 5, c->squad[i].name, C_DGREY);
        }
    }
    if (u->m.vip_max && !u->vip_hp) {
        mission_ui_spot(u, WHO_VIP, &x, &y);
        cross(PANE_X + x, PANE_Y + y, C_RED);
    }
    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &u->m.foe[i];

        if (!f->max_hp || u->foe_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_FOE + i), &x, &y);
        if (f->is_tech) {
            flames(PANE_X + x, PANE_Y + y, u->sh.clock);
        } else {
            cross(PANE_X + x, PANE_Y + y, C_DGREY);
        }
    }
}

static int foe_color(const Foe *f)
{
    return f->frozen ? C_LBLUE : f->blinded ? C_YELLOW
         : f->is_tech ? C_CYAN : C_LRED;
}

#ifdef MIS_ICONS
int mission_boss(const Foe *f)
{
    return boss(f);
}

int mission_foe_color(const Foe *f)
{
    return foe_color(f);
}
#endif

#ifdef MIS_ORDERS
/* One of the crew, going by whether they have had their turn. */
static int seat_ink(const MissionUi *u, int i)
{
    if (mission_ui_leading(u) && !u->deck && u->seat == i &&
        (!mission_ui_playing(u) || u->m.open)) {
        return C_WHITE;
    }
    return u->m.acted & (1 << i) ? C_MGREY
         : u->m.hiding & (1 << i) ? C_GREEN : C_LGREEN;
}
#else
#define seat_ink(u, i) ((u)->m.hiding & (1 << (i)) ? C_GREEN : C_LGREEN)
#endif

#ifdef GW_C64
/* On the C64 everybody is a sprite: a dot or an icon, their health over it and
 * their name under it, all in one colour. They smear nothing they walk past. */
enum { KIND_PLATE = 1, KIND_SWORD = 2, KIND_ICE = 4 };

static void set(uint8_t *to, uint8_t x, uint8_t y)
{
    to[y * 3 + (x >> 3)] |= (uint8_t)(0x80 >> (x & 7));
}

/* icon is IC_COUNT for a dot. */
static void compose(uint8_t *to, uint8_t bar, const char *name, uint8_t icon,
                    uint8_t kind)
{
    static const uint8_t body[7] = { 0x3E, 0x7F, 0x7F, 0x7F, 0x7F, 0x7F,
                                     0x3E };
    uint8_t i, j, x, bits;

    memset(to, 0, 63);
    for (i = 0; i < 13; ++i) {
        set(to, (uint8_t)(6 + i), 1);
        if (i < bar) {
            set(to, (uint8_t)(6 + i), 0);
        }
    }
    if (icon != IC_COUNT) {
        for (j = 0; j < 8; ++j) {
            bits = hud_icon_row(icon, j);
            for (i = 0; i < 16; ++i) {
                if (bits & (0x80 >> (i >> 1))) {
                    set(to, (uint8_t)(4 + i), (uint8_t)(3 + j * 2));
                    set(to, (uint8_t)(4 + i), (uint8_t)(4 + j * 2));
                }
            }
        }
        return;
    }
    for (j = 0; j < 7; ++j) {
        for (i = 0; i < 8; ++i) {
            if (body[j] & (0x80 >> i)) {
                set(to, (uint8_t)(8 + i), (uint8_t)(3 + j));
            }
        }
    }
    if (kind & (KIND_PLATE | KIND_ICE)) {              /* a shell round them */
        for (j = 2; j < 11; ++j) {
            set(to, 6, j);
            set(to, 18, j);
        }
        for (i = 7; i < 18 && kind & KIND_ICE; ++i) {
            set(to, i, 10);
        }
    }
    if (kind & KIND_SWORD) {
        for (i = 0; i < 7; ++i) {
            set(to, (uint8_t)(17 + i / 2), (uint8_t)(8 - i));
            set(to, (uint8_t)(18 + i / 2), (uint8_t)(8 - i));
        }
        for (i = 16; i < 21; ++i) {
            set(to, i, 9);
        }
    }
    for (i = 0; i < 6 && name[i]; ++i) {
    }
    x = (uint8_t)(12 - i * 2);
    for (; i && *name; --i, ++name, x += 4) {
        uint16_t g = glyph3(*name);

        for (j = 0; j < 15; ++j, g <<= 1) {
            if (g & 0x8000u) {
                set(to, (uint8_t)(x + j % 3), (uint8_t)(12 + j / 3));
            }
        }
    }
}

/* Whoever has no sprite is drawn the old way. key says who it is. */
static void person(uint8_t i, uint8_t key, int x, int y, uint8_t hp,
                   uint8_t max, const char *name, uint8_t icon, uint8_t kind,
                   uint8_t ink)
{
    uint8_t bar = (uint8_t)(hp * 13u / max);
    uint8_t *to;

    if (!bar) {
        bar = 1;
    }
    if (i == SPRITES) {
        dot(PANE_X + x, PANE_Y + y, ink);
        hud_bar(PANE_X + x - 6, PANE_Y + y - 6, 13, 2, hp, max, ink);
        tiny(x, y + 6, name, ink);
        return;
    }
    to = spr_new(i, PANE_X + x - 12, PANE_Y + y - (icon == IC_COUNT ? 6 : 11),
                 ink);
    bar |= (uint8_t)(kind << 4);
    if (spr_key[i] != key || spr_bar[i] != bar) {
        spr_key[i] = key;
        spr_bar[i] = bar;
        compose(to, bar & 15, name, icon, kind);
    }
    if (icon != IC_COUNT) {
        tiny(x, y + 10, name, ink);
    }
}

/* One that nobody has, or SPRITES. */
static uint8_t spare(void)
{
    uint8_t i;

    for (i = SPRITES; i && spr_on & (1 << (i - 1)); --i) {
    }
    return i ? (uint8_t)(i - 1) : SPRITES;
}

static void people(const MissionUi *u, const Campaign *c)
{
    static char label[8];        /* names the other pages of code can read */
    uint8_t i, blink = u->sh.clock >> 3 & 1;
    int x, y;
    uint16_t caught = 0;         /* by what is about to be thrown */

#ifdef MIS_ORDERS
    if (mission_ui_leading(u) && u->pick && !mission_ui_playing(u)) {
        caught = u->hurt;
    }
#endif
    spr_on = 0;
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &c->squad[i];

        if (!s->level || !u->seat_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_SEAT + i), &x, &y);
        person(i, (uint8_t)(1 + i), x + stagger(u, WHO_SEAT + i), y,
               u->seat_hp[i], campaign_max_hp(s->level), s->name, IC_COUNT, 0,
               u->reel[i] > 10 ? C_WHITE
               : caught & (1u << i) ? (blink ? C_WHITE : C_LRED)
               : (uint8_t)seat_ink(u, i));
    }
    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &u->m.foe[i];

        if (!f->max_hp || !u->foe_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_FOE + i), &x, &y);
        strcpy(label, tag[f->archetype]);
        person((uint8_t)(CAM_SQUAD_MAX + i), (uint8_t)(16 + f->archetype),
               x + stagger(u, WHO_FOE + i), y, u->foe_hp[i], f->max_hp,
               label, !boss(f) ? IC_COUNT : f->is_tech ? IC_MECH : IC_SKULL,
               (uint8_t)((f->archetype >= PG_BLADES ? KIND_PLATE : 0) |
                         (swordsman(f) ? KIND_SWORD : 0) |
                         (f->frozen ? KIND_ICE : 0)),
               u->reel[WHO_FOE + i] > 10 ? C_WHITE
               : caught & (1u << (MIS_BODY_FOE + i))
                   ? (blink ? C_WHITE : C_YELLOW)
               : (uint8_t)foe_color(f));
    }
    if (u->m.vip_max && u->vip_hp) {
        mission_ui_spot(u, WHO_VIP, &x, &y);
        strcpy(label, "VIP");
        person(spare(), 9, x + stagger(u, WHO_VIP), y, u->vip_hp,
               u->m.vip_max, label, IC_COUNT, 0,
               caught & (1u << MIS_VIP) && blink ? C_LRED : C_YELLOW);
    }
}
#else
static void crew_marks(const MissionUi *u, const Campaign *c)
{
    int i, x, y;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &c->squad[i];
        uint8_t max;

        if (!s->level || !u->seat_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_SEAT + i), &x, &y);
        x += stagger(u, WHO_SEAT + i);
        /* somebody lying low is drawn low and dark */
        dot(PANE_X + x, PANE_Y + y, u->reel[i] > 10 ? C_WHITE
            : u->m.hiding & (1 << i) ? C_GREEN : C_LGREEN);
        max = campaign_max_hp(s->level);
        hud_bar(PANE_X + x - 6, PANE_Y + y - 6, 13, 2, u->seat_hp[i], max,
                hud_health_color(u->seat_hp[i], max));
    }
    if (u->m.vip_max && u->vip_hp) {
        mission_ui_spot(u, WHO_VIP, &x, &y);
        x += stagger(u, WHO_VIP);
        dot(PANE_X + x, PANE_Y + y, C_YELLOW);
        hud_bar(PANE_X + x - 6, PANE_Y + y - 6, 13, 2, u->vip_hp,
                u->m.vip_max, C_YELLOW);
    }
}

#ifdef MIS_POD
/* One of Hive's: four rotors on a cross, and a shadow under it. */
static void drone(const MissionUi *u, int i, int x, int y, int color)
{
    unsigned clock = u->sh.clock + (unsigned)i * 7;
    int k, up = (int)(clock / 10 & 1);

    gfx_rect(x - 3, y + 4, 7, 1, C_DGREY);
    y -= 1 + up;
    for (k = -3; k <= 3; ++k) {
        gfx_px(x + k, y + k, C_WHITE);
        gfx_px(x + k, y - k, C_WHITE);
    }
    gfx_rect(x - 2, y - 1, 5, 3, color);
    gfx_px(x, y, C_LRED);
    for (k = 0; k < 4; ++k) {
        int wide = (clock / 3 + (unsigned)k) & 1 ? 7 : 3;

        gfx_rect(x + (k & 1 ? 5 : -5) - wide / 2, y + (k & 2 ? 3 : -4), wide,
                 1, color);
    }
}
#endif

#ifdef MIS_POD
/* A shield round one of the guards: a ring with a glint going round it, and
 * thinner once most of it is gone. */
static void shield(const MissionUi *u, int i, int x, int y, int half)
{
    static const int8_t ring[16][2] = {
        { 0, -8 }, { 3, -7 }, { 6, -6 }, { 7, -3 }, { 8, 0 }, { 7, 3 },
        { 6, 6 }, { 3, 7 }, { 0, 8 }, { -3, 7 }, { -6, 6 }, { -7, 3 },
        { -8, 0 }, { -7, -3 }, { -6, -6 }, { -3, -7 }
    };
    int k, more = half > 4 ? half - 4 : 0;
    int glint = (int)(u->sh.clock / 5 + (unsigned)i * 5) & 15;

    for (k = 0; k < 16; ++k) {
        int dx = ring[k][0], dy = ring[k][1];
        int lit = ((k - glint) & 15) < 2;

        if (u->shield[i] < 6 && k & 1 && !lit) {
            continue;
        }
        dx += dx > 0 ? more : dx < 0 ? -more : 0;
        dy += dy > 0 ? more : dy < 0 ? -more : 0;
        gfx_rect(x + dx - (dx < 0), y + dy - (dy < 0), 2, 2,
                 lit ? C_WHITE : C_LBLUE);
    }
}
#endif

static void foe_marks(const MissionUi *u)
{
    int i, x, y;

    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &u->m.foe[i];
        int big, color, half;

        if (!f->max_hp || !u->foe_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_FOE + i), &x, &y);
        big = boss(f);
        half = big ? 8 : 3;
        color = foe_color(f);
        x += stagger(u, WHO_FOE + i);
        if (u->reel[WHO_FOE + i] > 10) {
            color = C_WHITE;
        }
#ifdef MIS_POD
        if (f->archetype == PG_SWARM) {
            drone(u, i, PANE_X + x, PANE_Y + y, color);
            half = 5;
        } else
#endif
        if (big) {
            hud_icon(PANE_X + x - 8, PANE_Y + y - 8,
                     f->is_tech ? IC_MECH : IC_SKULL, 2, color);
        } else {
            dot(PANE_X + x, PANE_Y + y, color);
        }
        if (swordsman(f) && f->archetype >= PG_BLADES) {          /* plate */
            hud_box(PANE_X + x - 5, PANE_Y + y - 4, 10, 9, C_LGREY);
        }
        if (swordsman(f)) {
            sword(PANE_X + x, PANE_Y + y);
        }
        hud_bar(PANE_X + x - 6, PANE_Y + y - half - 3, 13, 2, u->foe_hp[i],
                f->max_hp, C_LRED);
#ifdef MIS_POD
        if (u->shield[i]) {
            shield(u, i, PANE_X + x, PANE_Y + y, half);
        }
#endif
        if (f->frozen) {
            hud_box(PANE_X + x - half - 2, PANE_Y + y - half - 1,
                    half * 2 + 4, half * 2 + 3, C_LBLUE);
        }
    }
}

#endif

#ifdef MIS_GHOSTS
static void line(int x0, int y0, int x1, int y1, int from, int to, int color);

#ifdef GW_C64
/* There they are two cells by two and keep to those, so that they smear nothing
 * and nothing smears them: a cell at a time, top left, top right, and the same
 * under that. The two lines left free at the top are for what they have left. */
void mission_ghost_draw(int x, int y, int scale, uint8_t which,
                        unsigned clock)
{
    static const uint8_t shape[GHOST_COUNT][32] = {
        {                                    /* a hood and a visor */
            0x00, 0x00, 0x07, 0x1F, 0x3C, 0x30, 0x27, 0x27,
            0x00, 0x00, 0xE0, 0xF8, 0x3C, 0x0C, 0xE4, 0xE4,
            0x30, 0x1F, 0x7F, 0xFF, 0xFF, 0xFF, 0xE7, 0x42,
            0x0C, 0xF8, 0xFE, 0xFF, 0xFF, 0xFF, 0xE7, 0x42
        }, {                                 /* horns, two eyes and teeth */
            0x00, 0x00, 0x40, 0x67, 0x7F, 0x3F, 0x33, 0x39,
            0x00, 0x00, 0x02, 0xE6, 0xFE, 0xFC, 0xCC, 0x9C,
            0x3F, 0x35, 0x15, 0x7F, 0xFF, 0xFF, 0xEE, 0x44,
            0xFC, 0xAC, 0xA8, 0xFE, 0xFF, 0xFF, 0x77, 0x22
        }
    };
    uint8_t cell[8], i, j, gap = (uint8_t)(3 - (clock >> 3 & 3));
    uint8_t ink = which & 2 ? C_YELLOW : which ? C_PURPLE : C_CYAN;
    const uint8_t *from = shape[which & 1];

    x = (x - 8 * scale + 4) & ~7;
    y = (y - 8 * scale + 4) & ~7;
    gfx_rect(x, y, 16 * scale, 16 * scale, C_BLACK);
    for (i = 0; i < 4; ++i) {
        for (j = 0; j < 8; ++j, ++from) {    /* every fourth line is thin */
            cell[j] = (j & 3) == gap ? (uint8_t)(*from & 0x55) : *from;
        }
        gfx_glyph(x + (i & 1 ? 8 * scale : 0), y + (i & 2 ? 8 * scale : 0),
                  cell, scale, ink);
    }
}

#else
#define GHOST_W 11
#define GHOST_H 14

/* Yours has a hood and a visor; theirs has horns and two eyes. */
static const char *const shape[GHOST_COUNT][GHOST_H] = {
    {
        "...#####...", "..#######..", ".#########.", ".##ooooo##.",
        ".##ooooo##.", ".#########.", "..#######..", ".#########.",
        "###########", "###########", "###########", "###########",
        "###.###.###", ".#...#...#."
    }, {
        "#.........#", "##.#####.##", "###########", ".##o###o##.",
        ".##oo#oo##.", ".#########.", "..#o#o#o#..", ".#########.",
        "###########", "###########", "###########", "###########",
        "###.###.###", ".#...#...#."
    }
};

/* Not all there: every fourth line is missing, and the gaps run down it. Now
 * and then a band of it slips sideways. */
void mission_ghost_draw(int x, int y, int scale, uint8_t which,
                        unsigned clock)
{
    static const uint8_t ink[GHOST_COUNT][3] = {     /* body, dim, eyes */
        { C_LBLUE, C_BLUE, C_WHITE }, { C_PURPLE, C_RED, C_YELLOW }
    };
    unsigned beat = clock + which * 47u, slip = beat % 97 < 7;
    int i, j, from;

    x -= GHOST_W * scale / 2;
    y -= GHOST_H * scale / 2;
    for (j = 0; j < GHOST_H; ++j) {
        const char *s = shape[which][j];
        int dim = ((unsigned)j + 64 - beat / 6 % 64) % 4 == 0;
        int off = slip && (j / 3 + beat / 97) % 4 == 1 ? 2 * scale : 0;

        for (i = 0; i < GHOST_W; i = from) {
            for (from = i + 1; from < GHOST_W && s[from] == s[i]; ++from) {
            }
            if (s[i] != '.') {
                gfx_rect(x + off + i * scale, y + j * scale,
                         (from - i) * scale, scale,
                         s[i] == 'o' ? ink[which][2] : ink[which][dim]);
            }
        }
    }
}
#endif

static int ghost_shown(const MissionUi *u, int i)
{
    return u->signal[i] && !(u->m.aborted && u->shown >= u->m.events);
}

/* The line your ghost hangs on, back to the van. */
static void ghost_wire(const MissionUi *u)
{
    int x, y, p, len;

    if (!ghost_shown(u, GHOST_YOU)) {
        return;
    }
    mission_ui_spot(u, WHO_GHOST + GHOST_YOU, &x, &y);
    len = abs(x - 3) > abs(y - 52) ? abs(x - 3) : abs(y - 52);
#ifdef GW_C64
    gfx_polite = 1;                          /* only over the bare floor */
    for (p = (int)(u->sh.clock / 3 % 8); p < len; p += 8) {
        gfx_rect(PANE_X + 3 + (x - 3) * p / len,
                 PANE_Y + 52 + (y - 52) * p / len, 3, 1, C_CYAN);
    }
    gfx_polite = 0;
#else
    for (p = (int)(u->sh.clock / 3 % 6) - 6; p < len; p += 6) {
        line(3, 52, x, y, p, p + 3, C_LBLUE);
    }
#endif
}

static void ghosts(const MissionUi *u)
{
    int i, x, y;

    for (i = 0; i < GHOST_COUNT; ++i) {
        if (!ghost_shown(u, i)) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_GHOST + i), &x, &y);
#ifdef GW_C64
        {
            uint8_t stuck = u->m.held[i] && u->shown >= u->m.events;
            uint8_t ink = stuck ? C_YELLOW : i ? C_PURPLE : C_CYAN;
            uint8_t left = (uint8_t)(u->signal[i] * 16u / u->m.signal_max[i]);

            x = (x + PANE_X - 4) & ~7;       /* as mission_ghost_draw() does */
            y = (y + PANE_Y - 4) & ~7;
            mission_ghost_draw(x + 8, y + 8, 1,
                               (uint8_t)(i | (stuck ? 2 : 0)),
                               u->sh.clock + (i ? 40u : 0u));
            gfx_rect(x, y + 1, 16, 1, ink);
            gfx_rect(x, y, left ? left : 1, 1, ink);
        }
#else
        y += PANE_Y - 2 - (int)((u->sh.clock / 24 + (unsigned)i) & 1);
        x += PANE_X;
        mission_ghost_draw(x, y, 1, (uint8_t)i, u->sh.clock);
        gfx_rect(x - 9, y - 12, 19, 4, C_BLACK);
        hud_bar(x - 9, y - 12, 19, 4, u->signal[i], u->m.signal_max[i],
                i ? C_PURPLE : C_CYAN);
        if (u->m.held[i] && u->shown >= u->m.events) {
            hud_box(x - 9, y - 8, 19, 17, C_YELLOW);
        }
#endif
    }
}
#endif

static int stash_color(const MissionUi *u)
{
    return u->stash_mark == STASH_OPEN ? C_LGREEN
         : u->stash_mark == STASH_JAMMED ? C_RED : C_YELLOW;
}

#ifdef MIS_POD
#define POD_W 17
#define POD_H 23

/* The Sys-Op's pod: an armored shell with them in it behind the glass. */
static const char *const pod_shape[POD_H] = {
    ".....#######.....", "...##-------##...", "..#-----------#..",
    ".#--ggggggggg--#.", ".#-ggggggggggg-#.", "##-gggghhhgggg-##",
    "#--ggghhhhhggg--#", "#--ggghohohggg--#", "#--ggghhhhhggg--#",
    "#--gggghhhgggg--#", "#--ggghhhhhggg--#", "#--gghhhhhhhgg--#",
    "#--gghhhhhhhgg--#", "##-gghhhhhhhgg-##", ".#-gghhhhhhhgg-#.",
    ".#--ggggggggg--#.", ".#-------------#.", "##-l-l-----l-l-##",
    "#---------------#", "#-#############-#", "#################",
    ".##...........##.", ".##...........##."
};

static void pod(const MissionUi *u)
{
    const Mission *m = &u->m;
    int up = u->signal[GHOST_OP] != 0, x, y, i, j, from, color;
    unsigned clock = u->sh.clock;

    mission_ui_spot(u, WHO_CONSOLE, &x, &y);
    x += PANE_X - POD_W / 2;
    y += PANE_Y - POD_H / 2;
    for (j = 0; j < POD_H; ++j) {
        const char *s = pod_shape[j];

        for (i = 0; i < POD_W; i = from) {
            for (from = i + 1; from < POD_W && s[from] == s[i]; ++from) {
            }
            switch (s[i]) {
            case '.':
                continue;
            case '#':
                color = up ? C_LGREY : C_DGREY;
                break;
            case 'g':                        /* lit from inside */
                color = !up ? C_BLACK : (clock / 20 + (unsigned)j) % 9
                        ? C_PURPLE : C_LRED;
                break;
            case 'h':
                color = up ? C_BLACK : C_DGREY;
                break;
            case 'o':
                color = up ? C_YELLOW : C_RED;
                break;
            case 'l':
                color = !up ? C_BLACK
                      : (clock / 12 + (unsigned)i) % 4 ? C_LRED : C_YELLOW;
                break;
            default:
                color = up ? C_MGREY : C_BLACK;
                break;
            }
            gfx_rect(x + i, y + j, from - i, 1, color);
        }
    }
    if (!up) {                               /* split from top to bottom */
        for (j = 3; j < 16; ++j) {
            gfx_rect(x + 8 + (j / 2 & 1 ? 1 : -1) * (j % 3), y + j, 1, 1,
                     C_WHITE);
        }
        if (clock / 7 % 5 < 2) {
            gfx_rect(x + 4 + (int)(clock / 7 % 9), y + 2 + (int)(clock / 5 % 12),
                     2, 1, C_YELLOW);
        }
        return;
    }
    /* what has been eaten away runs down the sides of it */
    for (i = 0; i < m->melted * 3; ++i) {
        int at = i * 7 % POD_W, len = 5 + i * 5 % 7;
        int drop = (int)((clock / 6 + (unsigned)i * 5) % 14);

        gfx_rect(x + at, y + 4 + i % 3, 1, len, C_LGREEN);
        gfx_rect(x + at, y + 4 + i % 3 + drop, 1, 2, C_GREEN);
    }
}
#endif

/* The turret, the stash, the console and what they came for. */
static void fixtures(const MissionUi *u)
{
    int x, y;

    if (u->m.turret_max) {
        mission_ui_spot(u, WHO_TURRET, &x, &y);
        if (u->turret_hp) {
            hud_icon(PANE_X + x - 8, PANE_Y + y - 8, IC_TURRET, 2,
                     u->m.turret_ours ? C_LGREEN
                     : u->m.turret_stun ? C_LBLUE : C_ORANGE);
            hud_bar(PANE_X + x - 8, PANE_Y + y + 9, 16, 2, u->turret_hp,
                    u->m.turret_max, C_ORANGE);
        } else {
            flames(PANE_X + x, PANE_Y + y, u->sh.clock);
        }
    }
    if (u->stash_mark != STASH_HIDDEN) {
        int color = stash_color(u);

        x = PANE_X + SCENE_CELL_X(u->m.stash_cell);
        y = PANE_Y + SCENE_CELL_Y(u->m.stash_cell);
        gfx_rect(x - 5, y - 5, 11, 11, C_BLACK);
        hud_icon(x - 4, y - 4, IC_VAULT, 1, color);
        if (u->stash_mark == STASH_FOUND && (u->sh.clock / 20 & 1)) {
            hud_box(x - 6, y - 6, 13, 13, color);
        }
    }
#ifdef MIS_POD
    if (u->podded) {                         /* whole, or what is left of it */
        pod(u);
    }
#else
    if (u->m.sysop) {
        mission_ui_spot(u, WHO_CONSOLE, &x, &y);
        hud_icon(PANE_X + x - 8, PANE_Y + y - 8, IC_CONSOLE, 2, C_LRED);
    }
#endif
    if (u->m.room + 1 == u->m.def.room_count) {
        /* the vault CPU they came for */
        hud_icon(PANE_X + SCENE_CELL_X(MIS_VAULT_CELL) - 8,
                 PANE_Y + SCENE_CELL_Y(MIS_VAULT_CELL) - 8, IC_VAULT, 2,
                 u->m.phase == MIS_WON && u->m.vault ? C_LGREEN : C_YELLOW);
    }
}

/* Every name goes on after every mark, so that names stay readable. */
static void name_tags(const MissionUi *u, const Campaign *c)
{
    int x, y;
#if defined(MIS_GHOSTS) || !defined(GW_C64)
    int i;
#endif

#ifndef GW_C64                           /* there they are on the sprites */
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        char short_name[7];

        if (!c->squad[i].level || !u->seat_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_SEAT + i), &x, &y);
        memcpy(short_name, c->squad[i].name, 6);
        short_name[6] = 0;
        tiny(x, y + 5, short_name, seat_ink(u, i));
    }
    if (u->m.vip_max && u->vip_hp) {
        mission_ui_spot(u, WHO_VIP, &x, &y);
        tiny(x, y + 5, "VIP", C_YELLOW);
    }
    for (i = 0; i < MIS_FOES; ++i) {
        const Foe *f = &u->m.foe[i];

        if (!f->max_hp || !u->foe_hp[i]) {
            continue;
        }
        mission_ui_spot(u, (uint8_t)(WHO_FOE + i), &x, &y);
        tiny(x, y + (boss(f) ? 10 : 5), tag[f->archetype], foe_color(f));
    }
#else
    (void)c;
#endif
    if (u->stash_mark != STASH_HIDDEN) {
        tiny(SCENE_CELL_X(u->m.stash_cell),
             SCENE_CELL_Y(u->m.stash_cell) - 11,
             u->m.stash == STASH_SAFE ? "SAFE" : "LOCKER", stash_color(u));
    }
#ifdef MIS_POD
    if (u->signal[GHOST_OP]) {               /* the pod, and what it soaks */
        char soak[12];

        mission_ui_spot(u, WHO_CONSOLE, &x, &y);
        snprintf(soak, sizeof soak, "SOAKS %u", mission_pod_soak(&u->m));
        gfx_rect(PANE_X + x - 2 * (int)strlen(soak) - 1, PANE_Y + y + 12,
                 4 * (int)strlen(soak) + 1, 7, C_BLACK);
        tiny(x, y + 13, soak, u->m.melted ? C_LGREEN : C_LGREY);
    }
#endif
#ifdef MIS_GHOSTS
    for (i = 0; i < GHOST_COUNT; ++i) {
#ifdef MIS_POD                           /* not over who is in there */
        if (i && u->haunt[i] == MIS_CONSOLE_CELL) {
            continue;
        }
#endif
#ifdef GW_C64                            /* side by side only yours has room */
        if (i && ghost_shown(u, 0) && u->gy[0] == u->gy[1] &&
            abs(u->gx[0] - u->gx[1]) < 32) {
            continue;
        }
#endif
        if (ghost_shown(u, i)) {
            char short_name[7];

            snprintf(short_name, sizeof short_name, "%.6s",
                     i ? "SYS-OP" : c->netrunner.handle);
            mission_ui_spot(u, (uint8_t)(WHO_GHOST + i), &x, &y);
            tiny(x, y + 9, short_name, i ? C_LRED : C_CYAN);
        }
    }
#else
    if (u->m.sysop) {
        char next[12];

        mission_ui_spot(u, WHO_CONSOLE, &x, &y);
        snprintf(next, sizeof next, "ROUND IN %u", u->m.hold % 10u);
        tiny(x, y + 10, u->m.hold ? next : "SYS-OP", C_LRED);
    }
#endif
}

static void line(int x0, int y0, int x1, int y1, int from, int to, int color)
{
    int steps = x1 > x0 ? x1 - x0 : x0 - x1;
    int rise = y1 > y0 ? y1 - y0 : y0 - y1;
    int i;

    if (rise > steps) {
        steps = rise;
    }
    for (i = from; i <= to && i <= steps; ++i) {
        if (i >= 0) {
            int d = steps ? steps : 1;

            gfx_rect(PANE_X + x0 + (x1 - x0) * i / d,
                     PANE_Y + y0 + (y1 - y0) * i / d, 2, 1, color);
        }
    }
}

/* Every dot whose distance squared is within r of r squared. Working out from
 * the top row, each row's run starts and ends further from the middle. */
static void ring(int x, int y, int r, int color)
{
    int j, least = r * r - r, most = r * r + r;
    int in = 0, out = 0, in2 = 0, out2 = 0;  /* and their squares */

    x += PANE_X;
    y += PANE_Y;
    for (j = r; j >= 0; --j) {
        int j2 = j * j;

        while (in2 + j2 < least) {
            in2 += in + in + 1;
            ++in;
        }
        while (out2 + j2 <= most) {          /* one past the end */
            out2 += out + out + 1;
            ++out;
        }
        if (out <= in) {
            continue;
        }
        if (in) {
            gfx_rect(x + in, y + j, out - in, 1, color);
            gfx_rect(x - out + 1, y + j, out - in, 1, color);
            if (j) {
                gfx_rect(x + in, y - j, out - in, 1, color);
                gfx_rect(x - out + 1, y - j, out - in, 1, color);
            }
        } else {
            gfx_rect(x - out + 1, y + j, out + out - 1, 1, color);
            if (j) {
                gfx_rect(x - out + 1, y - j, out + out - 1, 1, color);
            }
        }
    }
}

/* Each kind has its own function so that the C64 fetches only what it is
 * about to draw. They get it with x and y, where it lands, and its age. */
static void fx_shot(const Fx *f, int x, int y, int a)
{
    int dx = x > f->x0 ? x - f->x0 : f->x0 - x;
    int dy = y > f->y0 ? y - f->y0 : f->y0 - y;
    int len = dx > dy ? dx : dy;
    int head = len * (a + 2) / 9;

    line(f->x0, f->y0, x, y, head - 14, head, f->color);
    line(f->x0, f->y0, x, y, head - 34, head - 24, f->color);
    if (a < 4) {                               /* muzzle flash */
        gfx_rect(PANE_X + f->x0 - 3, PANE_Y + f->y0 - 1, 7, 3, C_YELLOW);
        gfx_rect(PANE_X + f->x0 - 1, PANE_Y + f->y0 - 3, 3, 7, C_WHITE);
    }
    if (f->kind == FX_SHOT && a >= 7) {
        cross(PANE_X + x, PANE_Y + y, a & 2 ? C_WHITE : C_ORANGE);
    }
}

/* A blade swung round them. */
static void fx_slash(const Fx *f, int x, int y, int a)
{
    static const int8_t arc[8][2] = {
        { -2, -9 }, { 3, -8 }, { 7, -5 }, { 9, 0 }, { 7, 5 },
        { 3, 8 }, { -2, 9 }, { -6, 7 }
    };
    int side = x > f->x0 ? -1 : 1;             /* the side it comes from */
    int i;

    for (i = 0; i < 7; ++i) {
        if (i > a || i + 4 < a) {
            continue;
        }
        line(x + side * arc[i][0], y + arc[i][1], x + side * arc[i + 1][0],
             y + arc[i + 1][1], 0, 16, a - i < 2 ? f->color : C_MGREY);
    }
}

/* Splinters. */
static void fx_chip(const Fx *f, int x, int y, int a)
{
    static const int8_t way[9][2] = {
        { -2, -2 }, { 0, -3 }, { 2, -2 }, { -3, 0 }, { 3, 0 },
        { -2, 1 }, { 2, 1 }, { -1, -2 }, { 1, -1 }
    };
    int i;

    for (i = 0; i < 9; ++i) {
        gfx_rect(PANE_X + x + way[i][0] * (a + 2) / 2,
                 PANE_Y + y + way[i][1] * (a + 2) / 2 + a * a / 24, 2, 1,
                 i & 1 ? C_BROWN : f->color);
    }
}

static void fx_boom(int x, int y, int a)
{
    static const int8_t way[8][2] = {
        { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 },
        { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 }
    };
    int i;

    if (a < 10) {
        gfx_rect(PANE_X + x - a, PANE_Y + y - a / 2, a * 2 + 1, a + 1,
                 C_ORANGE);
        gfx_rect(PANE_X + x - a / 2, PANE_Y + y - a, a + 1, a * 2 + 1,
                 C_YELLOW);
    }
    for (i = 0; i < 8; ++i) {
        gfx_rect(PANE_X + x + way[i][0] * (4 + a / 2),
                 PANE_Y + y + way[i][1] * (4 + a / 2), 2, 2,
                 a & 4 ? C_RED : C_ORANGE);
    }
}

/* A cloud of it, hanging about and thinning out. */
static void fx_cloud(int x, int y, int a)
{
    static const uint8_t ink[4] = { C_CYAN, C_LGREY, C_WHITE, C_LBLUE };
    int i, reach = a < 12 ? a * 2 : 24;

    for (i = a / 3 - 4 < 0 ? 0 : a / 3 - 4; i < 20; ++i) {
        int dx = (i * i * 7 + i * 13) % 49 - 24;
        int dy = (i * i * 11 + i * 5 + 9) % 41 - 20;

        dx = dx * reach / 24 + ((a + i * 5) / 8 & 3) - 1;
        dy = dy * reach / 24 - a / 14;
        gfx_rect(PANE_X + x + dx - 3, PANE_Y + y + dy, 7, 3, ink[i & 3]);
        gfx_rect(PANE_X + x + dx - 1, PANE_Y + y + dy - 1, 4, 5, ink[i & 3]);
    }
}

static void fx_hack(const Fx *f, int x, int y, int a)
{
    int i;

    for (i = 0; i < 10; ++i) {
        unsigned h = (unsigned)(i * 37 + a / 3 * 61);

        gfx_rect(PANE_X + x - 10 + (int)(h % 21),
                 PANE_Y + y - 9 + (int)(h / 21 % 19), 2, 1,
                 i & 1 ? C_WHITE : f->color);
    }
    if (a & 4) {
        hud_box(PANE_X + x - 10, PANE_Y + y - 9, 21, 19, f->color);
    }
}

static void fx_draw(const Fx *f)
{
    int a = f->age, x = f->x1, y = f->y1;

    switch (f->kind) {
    case FX_SHOT:
    case FX_MISS:
        fx_shot(f, x, y, a);
        break;
    case FX_SLASH:
        fx_slash(f, x, y, a);
        break;
    case FX_CHIP:
        fx_chip(f, x, y, a);
        break;
    case FX_HURT: {                            /* the number floats off */
        char n_hurt[6];

        snprintf(n_hurt, sizeof n_hurt, "-%u", f->value);
        tiny(x + 7, y - a / 3, n_hurt, a < 6 ? C_YELLOW : C_WHITE);
        break;
    }
    case FX_RING:
        ring(x, y, 2 + a, f->color);
        ring(x, y, 2 + a / 2, C_WHITE);
        break;
    case FX_BOOM:
        fx_boom(x, y, a);
        break;
    case FX_HACK:
        fx_hack(f, x, y, a);
        break;
    case FX_CLOUD:
        fx_cloud(x, y, a);
        break;
    case FX_FAIL:
        if (a & 4) {
            cross(PANE_X + x, PANE_Y + y, f->color);
            cross(PANE_X + x + 1, PANE_Y + y, f->color);
            hud_box(PANE_X + x - 9, PANE_Y + y - 8, 19, 17, f->color);
        }
        break;
    case FX_POP:
        ring(x, y, 2 + a / 2, f->color);
        break;
    default:
        break;
    }
}

/* Quick-hacks on their way: a running line from the door, and how far. */
static void uploads(const MissionUi *u)
{
    int i, x, y, p;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        const Upload *up = &u->m.up[i];
        int total, done, len;

        if (!up->action) {
            continue;
        }
        mission_ui_spot(u, up->target < MIS_FOES
                            ? (uint8_t)(WHO_FOE + up->target) : WHO_TURRET,
                        &x, &y);
#ifdef MIS_GHOSTS                            /* out of your ghost's hands */
        {
            int x0, y0;

            mission_ui_spot(u, WHO_GHOST + GHOST_YOU, &x0, &y0);
            len = abs(x - x0) > abs(y - y0) ? abs(x - x0) : abs(y - y0);
            for (p = (int)(u->sh.clock / 2 % 8); p < len; p += 8) {
                line(x0, y0, x, y, p, p + 3, C_LGREEN);
            }
        }
#else
        len = x - 3;
        for (p = (int)(u->sh.clock / 2 % 8); p < len; p += 8) {
            line(3, 52, x, y, p, p + 2, C_PURPLE);
        }
#endif
        total = up->time * mission_ui_turn_frames(u);
        done = (up->time - up->left) * mission_ui_turn_frames(u) + u->frames;
        hud_bar(PANE_X + x - 9, PANE_Y + y - 12, 19, 3, done, total, C_PURPLE);
    }
}

#ifdef MIS_ORDERS
/* Four corners round something on the cam. */
static void corners(int x, int y, int half, int color)
{
    int i;

    for (i = 0; i < 4; ++i) {
        int cx = PANE_X + x + (i & 1 ? half : -half);
        int cy = PANE_Y + y + (i & 2 ? half : -half);

        gfx_rect(i & 1 ? cx - 2 : cx, cy, 3, 1, color);
        gfx_rect(cx, i & 2 ? cy - 2 : cy, 1, 3, color);
    }
}

/* A cell of the floor lit up, from its corner: a tint of every other pixel. */
static void lit_cell(int x, int y, int tint)
{
    int i;
#ifdef GW_C64
    static const uint8_t dots[8] = { 0xAA, 0, 0x55, 0, 0xAA, 0, 0x55, 0 };

    for (i = 0; i < 4; ++i) {   /* it stands on whole cells */
        gfx_glyph(x + (i & 1) * 8, y + (i & 2) * 4, dots, 1, tint);
    }
#else
    int j;

    for (j = 1; j < 15; ++j) {
        for (i = 1 + (j & 1); i < 15; i += 2) {
            gfx_rect(x + i, y + j, 1, 1, tint);
        }
    }
#endif
}

/* Where an order can go, or all that a throw or a shot would set off, under
 * the people. */
static void lit_floor(const MissionUi *u)
{
    uint8_t i = 0, col, row, lit;
    uint8_t moving = u->pick == PICK_MOVE || u->pick == PICK_GHOST;
    uint8_t shot = u->pick == PICK_SHOT;
    int bright = u->sh.clock / 10 & 1, x, y = PANE_Y + SCENE_ROW - 8;
    int color = u->pick == PICK_GHOST ? C_LBLUE : moving ? C_GREEN : u->pick == PICK_FRAG ? C_ORANGE : C_LBLUE;
    const uint8_t *hit = moving ? u->lit : u->area;

    if (!mission_ui_leading(u) || mission_ui_playing(u) || !u->pick ||
        (shot && !MU_RIG(u->target))) {
        return;
    }
    for (row = 0; row < FIELD_ROWS; ++row, y += 16) {
        x = PANE_X + 8;
        for (col = 0; col < FIELD_COLS; ++col, ++i, x += 16) {
            lit = hit[i];
            if (moving && lit) {
                lit_cell(x, y, color);
            } else if (u->m.ground[i] >= CELL_RIG && !moving &&
                       (lit || shot)) {
                continue;                    /* to be seen for what it is */
            } else if (lit & (HARM_BLAST | HARM_SHORT | HARM_FOG)) {
                lit_cell(x, y, lit & HARM_BLAST ? C_ORANGE
                               : lit & HARM_SHORT ? C_LBLUE : C_CYAN);
#ifndef GW_C64                               /* it would take the cars' colors */
            } else if (!shot && u->lit[i]) {          /* it could go here too */
                gfx_rect(x + 7, y + 7, 2, 2, C_MGREY);
#endif
            }
        }
    }
    if (shot) {
        return;                              /* that has marks of its own */
    }
    hud_box(PANE_X + SCENE_CELL_X(u->spot) - 8,
            PANE_Y + SCENE_CELL_Y(u->spot) - 8, 16, 16,
            bright ? C_WHITE : moving ? C_LGREEN : color);
}

#ifdef MIS_POD
/* The gas, rolling about on the floor, with a line round what it gets this
 * turn and dots where it is off to next. */
static void gas(const MissionUi *u)
{
    unsigned clock = u->sh.clock;
    int cell, k, x, y;

#define OVER(cell_) mission_gas_over(&u->m, u->gas, u->gas_at, \
                                     (uint8_t)(cell_))
    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        uint8_t here = OVER(cell);
        int col = cell % FIELD_COLS;

        if (!here) {
            continue;
        }
        x = PANE_X + SCENE_CELL_X(cell) - 8;
        y = PANE_Y + SCENE_CELL_Y(cell) - 8;
        if (here == 1) {                     /* thin, so they show in it */
            for (k = 0; k < 16; ++k) {
                int dx = (k * 4 + (k & 1) * 2 + (int)(clock / 12)) & 15;

                if (((unsigned)(cell * 5 + k) + clock / 40) % 5) {
                    gfx_rect(x + dx, y + k, dx < 15 ? 2 : 1, 1, C_BROWN);
                }
                if (((unsigned)(cell * 3 + k * 7) + clock / 25) % 6 == 0) {
                    gfx_rect(x + ((dx + 7) & 15), y + k,
                             ((dx + 7) & 15) < 15 ? 2 : 1, 1, C_ORANGE);
                }
            }
        } else {
            for (k = 0; k < 3; ++k) {
                gfx_rect(x + 2 + (cell * 5 + k * 6) % 12, y + 2 + k * 5, 2, 1,
                         C_BROWN);
            }
        }
        if (here != 1) {
            continue;
        }
        if (cell < FIELD_COLS || OVER(cell - FIELD_COLS) != 1) {
            gfx_rect(x, y, 16, 1, C_ORANGE);
        }
        if (cell >= FIELD_CELLS - FIELD_COLS || OVER(cell + FIELD_COLS) != 1) {
            gfx_rect(x, y + 15, 16, 1, C_ORANGE);
        }
        if (!col || OVER(cell - 1) != 1) {
            gfx_rect(x, y, 1, 16, C_ORANGE);
        }
        if (col == FIELD_COLS - 1 || OVER(cell + 1) != 1) {
            gfx_rect(x + 15, y, 1, 16, C_ORANGE);
        }
    }
#undef OVER
}
#endif

#ifdef MIS_POD
/* The lights on the pod: the floor is bright wherever they reach, with two slow
 * beams going round. Nothing flickers: it is bright, not a strobe. */
static void lights(const MissionUi *u)
{
    int cell, k, j, x, y, px, py;
    unsigned clock = u->sh.clock;

    if (!u->lights) {
        return;
    }
    mission_ui_spot(u, WHO_CONSOLE, &px, &py);
    for (cell = 0; cell < FIELD_CELLS; ++cell) {
        if (!mission_in_light(&u->m, (uint8_t)cell)) {
            continue;
        }
        x = SCENE_CELL_X(cell) - 8;
        y = SCENE_CELL_Y(cell) - 8;
        for (k = 0; k < 16; ++k) {
            for (j = k & 1; j < 16; j += 2) {
                /* how far round from the beam, in 256ths of a turn or so */
                int ax = x + j - px, ay = y + k - py;
                int far = abs(ax) + abs(ay) + 1;
                int turn = ay >= 0
                    ? (ax >= 0 ? ay * 64 / far : 128 - ay * 64 / far)
                    : ax < 0 ? 128 - ay * 64 / far : 256 + ay * 64 / far;
                int beam = ((turn - (int)(clock / 3)) & 127) < 10;

                if (beam || (k & 1) == 0) {
                    gfx_px(PANE_X + x + j, PANE_Y + y + k,
                           beam ? C_YELLOW : C_BROWN);
                }
            }
        }
    }
}
#endif

/* Who is up, what they are aiming at, and who a throw would catch. */
static void lead_marks(const MissionUi *u)
{
    int x, y, x1, y1, i, n;
    uint16_t caught;

    if (mission_ui_playing(u)) {
        return;
    }
    if (!u->deck) {
        mission_ui_spot(u, (uint8_t)(WHO_SEAT + u->seat), &x, &y);
        i = y - 12 + (u->sh.clock / 12 & 1);         /* an arrow, bobbing */
        gfx_rect(PANE_X + x - 3, PANE_Y + i, 7, 1, C_WHITE);
        gfx_rect(PANE_X + x - 2, PANE_Y + i + 1, 5, 1, C_WHITE);
        gfx_rect(PANE_X + x - 1, PANE_Y + i + 2, 3, 1, C_WHITE);
        gfx_rect(PANE_X + x, PANE_Y + i + 3, 1, 1, C_WHITE);
    }
    if (u->pick == PICK_SHOT) {              /* the line of fire */
        mission_ui_spot(u, WHO_TARGET(u->target), &x1, &y1);
        n = abs(x1 - x) > abs(y1 - y) ? abs(x1 - x) : abs(y1 - y);
        for (i = 9 + (int)(u->sh.clock / 4 % 5); i < n - 8; i += 5) {
            gfx_rect(PANE_X + x + (x1 - x) * i / n,
                     PANE_Y + y + (y1 - y) * i / n, 2, 1, C_YELLOW);
        }
    }
    caught = u->pick ? u->hurt : 0;
#ifdef MIS_POD
    if (caught & MIS_POD_BIT) {
        mission_ui_spot(u, WHO_CONSOLE, &x, &y);
        corners(x, y, 12, C_YELLOW);
    }
#endif
#ifdef GW_C64                            /* the others change colour there */
    for (i = MIS_BODIES; i <= MIS_BODIES; ++i) {
#else
    for (i = 0; i <= MIS_BODIES; ++i) {
#endif
        if (caught & (1u << i)) {
            mission_ui_spot(u, (uint8_t)i, &x, &y);
            corners(x, y, i == MIS_BODIES || (i >= MIS_BODY_FOE &&
                    boss(&u->m.foe[i - MIS_BODY_FOE])) ? 10 : 6,
                    i < MIS_BODY_FOE ? (u->sh.clock / 8 & 1 ? C_WHITE : C_LRED)
                                     : C_YELLOW);
        }
    }
}

#ifndef MIS_ICONS                            /* there it is on the card */
/* The line over the menu: who is up, or what they are about to do. */
static void lead_line(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;
    const SquadMember *s = &c->squad[u->seat];
    int i, seen = 0, safe = 0, foes = 0, ours = 0, own = MIS_NONE;
    uint16_t caught;
    const char *what;

    if (u->pick == PICK_MOVE) {
        for (i = 0; i < FIELD_CELLS; ++i) {
            if (m->ground[i] >= CELL_RIG &&
                RIG_KIND(m->ground[i]) == RIG_FUEL &&
                field_dist((uint8_t)i, u->spot) <= MIS_BLAST) {
                textf(0, INFO_Y, C_ORANGE, "THAT %s CAN BLOW UP!",
                      mission_ui_rig_name(u, RIG_FUEL));
                return;
            }
        }
        for (i = 0; i < MIS_FOES; ++i) {
            if (m->foe[i].hp && field_sees(m->ground, u->spot,
                                           m->at[MIS_BODY_FOE + i])) {
                ++seen;
                safe += field_cover(m->ground, u->spot,
                                    m->at[MIS_BODY_FOE + i]) != FIELD_NONE;
            }
        }
        textf(0, INFO_Y, safe < seen ? C_YELLOW : C_LGREEN,
              !seen ? "OUT OF SIGHT THERE"
              : safe ? "SEES %d, COVER FROM %d" : "SEES %d, NO COVER",
              seen, safe);
        return;
    }
    if (u->pick) {
        caught = u->hurt;
        for (i = 0; i <= MIS_BODIES; ++i) {
            if (caught & (1u << i)) {
                if (i >= MIS_BODY_FOE) {
                    ++foes;
                } else {
                    own = i;
                    ++ours;
                }
            }
        }
        what = u->pick == PICK_SHOT
            ? mission_ui_rig_name(u, RIG_KIND(m->ground[u->target -
                                                        MIS_TGT_RIG]))
            : u->pick == PICK_EMP ? "EMP" : "FRAG";
        if (ours > 1) {
            textf(0, INFO_Y, C_LRED, "%s: %d, AND %d OURS!", what, foes, ours);
        } else if (ours) {
            textf(0, INFO_Y, C_LRED, "%s: %d, AND %.8s!", what, foes,
                  own == MIS_VIP ? "CAPTIVE" : c->squad[own].name);
        } else {
            textf(0, INFO_Y, foes ? C_YELLOW : C_MGREY, "%s: CATCHES %d",
                  what, foes);
        }
        return;
    }
    if (mission_ui_playing(u) && !m->open) {
        textf(0, INFO_Y, C_LRED, "THEIR TURN");
        return;
    }
    if ((m->fogged & (1u << u->seat))
#ifdef MIS_POD
        || mission_lit(m, m->at[u->seat])
#endif
        ) {
        textf(0, INFO_Y, C_CYAN, "%.8s CAN HARDLY SEE", s->name);
        return;
    }
    textf(0, INFO_Y, C_LGREEN, "%.8s %s HP%u/%u", s->name,
          hub_specialty_name(campaign_specialty(s->name)), s->hp,
          campaign_max_hp(s->level));
}
#endif
#endif

static void target_marks(const MissionUi *u)
{
    int x, y, half, i;

    if (u->m.phase != MIS_COMBAT || u->target == MIS_NONE) {
        return;
    }
#ifdef MIS_ORDERS
    if (mission_ui_leading(u) && (mission_ui_playing(u) ||
                                  (!u->deck && u->pick != PICK_SHOT))) {
        return;
    }
#endif
    mission_ui_spot(u, WHO_TARGET(u->target), &x, &y);
#ifdef MIS_POD
    if (u->target == MIS_TGT_POD) {
        corners(x, y, 13, C_YELLOW);
        return;
    }
#endif
    half = u->target >= MIS_TGT_TURRET || boss(&u->m.foe[u->target]) ? 10 : 6;
#ifdef GW_C64
    i = spare();
    if (i < SPRITES) {
        uint8_t *to = spr_new((uint8_t)i, PANE_X + x - 10, PANE_Y + y - 10,
                              C_YELLOW);
        /* outside the health bar and clear of the name */
        uint8_t j, big = half == 10, west = (uint8_t)(big ? 0 : 1);
        uint8_t east = (uint8_t)(20 - west), top = (uint8_t)(big ? 0 : 2);
        uint8_t low = (uint8_t)(big ? 20 : 14);

        if (spr_key[i] != 60 + half) {
            spr_key[i] = (uint8_t)(60 + half);
            memset(to, 0, 63);
            for (j = 0; j < 3; ++j) {
                set(to, west + j, top);
                set(to, west, top + j);
                set(to, east - j, top);
                set(to, east, top + j);
                set(to, west + j, low);
                set(to, west, low - j);
                set(to, east - j, low);
                set(to, east, low - j);
            }
        }
        return;
    }
#endif
    for (i = 0; i < 4; ++i) {                         /* four corners */
        int cx = PANE_X + x + (i & 1 ? half : -half);
        int cy = PANE_Y + y + (i & 2 ? half : -half);

        gfx_rect(i & 1 ? cx - 2 : cx, cy, 3, 1, C_YELLOW);
        gfx_rect(cx, i & 2 ? cy - 2 : cy, 1, 3, C_YELLOW);
    }
}

#ifndef MIS_ICONS
/* The line between the picture and the commands: what is targeted. */
static void target_line(const MissionUi *u, const Campaign *c)
{
    const Mission *m = &u->m;

#ifdef MIS_ORDERS
    if (mission_ui_leading(u) && (mission_ui_playing(u) ||
                                  (!u->deck && (u->pick != PICK_SHOT ||
                                      u->target >= MIS_TGT_RIG)))) {
        lead_line(u, c);
        return;
    }
#else
    (void)c;
#endif
    if (m->phase == MIS_CLEARED) {
        textf(0, INFO_Y, C_LGREEN, "ROOM CLEAR");
    } else if (m->phase == MIS_WON) {
        textf(0, INFO_Y, C_LGREEN, "THE JOB IS DONE");
    } else if (m->phase == MIS_LOST) {
        textf(0, INFO_Y, C_LRED,
#ifndef MIS_GHOSTS
                               mission_locked_out(m)
                                     ? "HACK FAILED: PULLING OUT" :
#endif
                               m->aborted ? "THEY'RE PULLING OUT"
                                            : "THE CREW IS DOWN");
    } else if (u->target == MIS_TGT_TURRET) {
        textf(0, INFO_Y, C_ORANGE, ">TURRET HP%u %s", m->turret_hp,
              m->turret_ours ? "OURS" : m->turret_stun ? "FROZEN" : "");
    } else if (u->target < MIS_FOES) {
        const Foe *f = &m->foe[u->target];

        textf(0, INFO_Y, f->is_tech ? C_CYAN : C_LRED, ">%s HP%u AR%u",
              u->names[u->target], f->hp, f->armor);
    }
}
#endif

static void commands(MissionUi *u)
{
    int rows = u->count < MU_ROWS ? u->count : MU_ROWS;
    int i;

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
        int color = u->dim[n] ? C_DGREY
                  : u->cmd[n] == DO_ABORT ? C_LRED : C_WHITE;

        if (n == u->cursor && !u->panel) {
            gfx_rect(PANE_X, PANE_Y + CMD_Y + i * 8, BJ_PANE_W, 8, C_LBLUE);
            color = C_BLACK;
        }
        text(0, CMD_Y + i * 8, u->label[n], color);
        /* there is more than this */
        if ((i == 0 && u->scroll) || (i == rows - 1 && n + 1 < u->count)) {
            int j, down = i != 0;

            for (j = 0; j < 4; ++j) {
                gfx_rect(PANE_X + BJ_PANE_W - 8 + (down ? j : 3 - j),
                         PANE_Y + CMD_Y + i * 8 + 2 + j,
                         1 + 2 * (down ? 3 - j : j), 1,
                         n == u->cursor && !u->panel ? C_BLACK : C_YELLOW);
            }
        }
    }
}

static void heading(const MissionUi *u)
{
    const Mission *m = &u->m;

    textf(0, 0, C_WHITE, "R%u/%u %s", m->room + 1u, m->def.room_count,
          mission_room_name(m));
    if (m->rule == RULE_TIMED_SWEEP) {
        textf(21, 0, m->swept ? C_LRED : C_YELLOW,
              m->swept ? "SWEPT" : "T-%d",
              MIS_SWEEP_TURNS - m->total_turns);
    }
}

#ifdef MIS_ICONS
static void middle(int y, const char *s, int color)
{
    gfx_text(PANE_X + (BJ_PANE_W - 8 * (int)strlen(s)) / 2, PANE_Y + y, s,
             color);
}

#ifdef GW_C64                                /* on whole cells */
#define VERDICT(pc, c64) (c64)
#else
#define VERDICT(pc, c64) (pc)
#endif
#ifdef MIS_GHOSTS
#define VERDICT_LOST "LOCKED OUT"
#define VERDICT_NEXT "NO HACKS AND HALF PAY"
#else
#define VERDICT_LOST "HACK FAILED"
#define VERDICT_NEXT "THE CREW ABORTS THE JOB"
#endif

/* How the Sys-Op fight came out, across the room: for a moment after a win,
 * and for good when it has cost them the job, which without ghosts it does. */
static void verdict(const MissionUi *u)
{
    static const uint8_t blood[2] = { C_LRED, C_RED };
    static const uint8_t lime[2] = { C_LGREEN, C_GREEN };
#ifdef MIS_GHOSTS
    int lost = mission_locked_out(&u->m);
#else
    int lost = mission_locked_out(&u->m) && u->shown >= u->m.events;
#endif
    int edge = lost ? C_LRED : C_LGREEN;
    char beaten[MU_COLS + 1];
    int i;

#ifdef MIS_GHOSTS
    (void)i;
    if (!u->rooted || u->m.phase != MIS_COMBAT) {
        return;
    }
#else
    for (i = 0; lost && i <= WHO_VIP; ++i) {
        lost = u->x[i] < 0;              /* once they are all out of there */
    }
    if (!lost && !(u->rooted && u->m.phase == MIS_COMBAT)) {
        return;
    }
#endif
#ifdef GW_C64                                /* nobody stands in front of it */
    for (i = 0; i < SPRITES; ++i) {
        if (spr_y[i] > PANE_Y + 50 + 32 - 21 &&
            spr_y[i] < PANE_Y + 50 + 32 + (lost ? 48 : 40)) {
            spr_on &= (uint8_t)~(1 << i);
        }
    }
#endif
#ifdef MIS_GHOSTS
    snprintf(beaten, sizeof beaten, "%s BEAT YOU",
             DUEL_NAME[(u->m.sysop + DS_COUNT - 1u) % DS_COUNT]);
#else
    snprintf(beaten, sizeof beaten, "%s BEAT YOU %u-%u",
             DUEL_NAME[(u->m.sysop + DS_COUNT - 1u) % DS_COUNT],
             u->m.rounds_lost, u->m.rounds_won);
#endif
#ifdef GW_C64
    gfx_rect(PANE_X, PANE_Y + 32, BJ_PANE_W, lost ? 48 : 40, C_BLACK);
    gfx_rect(PANE_X, PANE_Y + 34, BJ_PANE_W, 2, edge);
#else
    gfx_rect(PANE_X, PANE_Y + 34, BJ_PANE_W, lost ? 46 : 34, C_BLACK);
    gfx_rect(PANE_X, PANE_Y + 34, BJ_PANE_W, 1, edge);
    gfx_rect(PANE_X, PANE_Y + (lost ? 79 : 67), BJ_PANE_W, 1, edge);
#endif
    gfx_text_big(PANE_X + (lost ? 16 : 8), PANE_Y + VERDICT(38, 40),
                 lost ? VERDICT_LOST : "SYSTEM TAKEN", 2,
                 lost ? blood : lime, 2);
    if (lost) {
        middle(VERDICT(57, 56), beaten, C_WHITE);
        middle(VERDICT(68, 64), VERDICT_NEXT, C_YELLOW);
    } else {
        middle(VERDICT(57, 56), "NOW CLEAR THE ROOM", C_WHITE);
    }
}
#endif

static void draw_cam(const MissionUi *u, const Campaign *c, uint8_t place)
{
    const Mission *m = &u->m;
    int i;

    scene_back(place, u->ground, u->sh.clock, &u->damage,
               m->phase == MIS_CLEARED || m->phase == MIS_WON);
    corpses(u, c);
#ifdef MIS_ORDERS
    lit_floor(u);
#endif
#ifdef MIS_POD
    lights(u);
    gas(u);
#endif
#ifdef GW_C64
    people(u, c);
#else
    crew_marks(u, c);
    foe_marks(u);
#endif
    fixtures(u);
#ifdef MIS_GHOSTS
    ghost_wire(u);
    ghosts(u);
#endif
    for (i = 0; i < MIS_UPLOADS; ++i) {      /* asked here, so that the C64 need */
        if (m->up[i].action) {               /* not bring it in to draw nothing  */
            uploads(u);
            break;
        }
    }
    name_tags(u, c);
    for (i = 0; i < MU_FX; ++i) {
        if (u->fx[i].kind) {
            fx_draw(&u->fx[i]);
        }
    }
    if (place == PLACE_ALLEY || place == PLACE_ROOF) {
        scene_front(place, u->sh.clock);     /* the weather */
    }
    target_marks(u);
#ifdef MIS_ICONS
#ifdef MIS_GHOSTS
    if (u->rooted)                           /* as with the uploads */
#endif
    {
        verdict(u);
    }
#endif
#ifdef MIS_ORDERS
    if (mission_ui_leading(u)) {
        lead_marks(u);
        return;
    }
#endif
#ifdef MIS_GHOSTS
    if (mission_dared(m) && u->shown >= m->events) {     /* they are waiting for you */
        return;
    }
#endif
#ifdef MIS_GHOSTS
    if (m->phase == MIS_COMBAT && u->paused && u->ask == ASK_WAITING) {
        gfx_rect(PANE_X + 32, PANE_Y + ROOM_Y, 144, 8, C_BLACK);
        text(4, ROOM_Y, "YOUR GHOST'S TURN", C_CYAN);
        return;
    }
#endif
    if (m->phase == MIS_COMBAT && u->paused && (u->sh.clock / 30 & 1) == 0) {
        gfx_rect(PANE_X + 40, PANE_Y + ROOM_Y, 48, 8, C_BLACK);
        text(5, ROOM_Y, "PAUSED", C_YELLOW);
    }
}

/* --- the debrief ---------------------------------------------------------- */

/* --- the after-action ledger ---------------------------------------------- */

static void icon(int y, int which, int color)
{
    hud_icon(PANE_X, PANE_Y + y, which, 1, color);
}

static void money(int y, int which, const char *what, uint32_t v, int sign,
                  int color)
{
    icon(y, which, color);
    textf(2, y, color, "%-16s%c" GLYPH_YEN "%lu", what, sign,
          (unsigned long)v);
}

static void ledger_money(const MissionUi *u, const Campaign *c)
{
    const Tally *t = &u->tally;
    uint32_t in = t->pay + t->vault + t->bonus + t->siphon + t->found;
    uint32_t out = t->fixer + t->crew + t->driver + t->expenses + t->medivac;
    char what[20];
    int y = t->found ? 16 : 24;

    if (t->pay) {
        money(y, IC_JOBS, t->hot ? "HOT EXTRACT"
#ifdef MIS_GHOSTS
              : t->wiped ? "HALF PAY"
#endif
              : "CONTRACT PAY", t->pay, '+', C_WHITE);
        y += 8;
    }
    if (t->vault) {
        money(y, IC_VAULT, "FROM THE VAULT", t->vault, '+', C_WHITE);
        y += 8;
    }
    if (t->bonus) {
        money(y, IC_STAR, "STORY BONUS", t->bonus, '+', C_LGREEN);
        y += 8;
    }
    if (t->siphon) {
        money(y, IC_BOLT, "PAYDATA SIPHON", t->siphon, '+', C_CYAN);
        y += 8;
    }
    if (t->found) {
        money(y, IC_STAR, "HIDDEN STASH", t->found, '+', C_WHITE);
        y += 8;
    }
    if (t->won || t->hot) {
        snprintf(what, sizeof what, "FIXER CUT %u%%", t->fixer_pct);
        money(y, IC_GLASS, what, t->fixer, '-', C_MGREY);
        snprintf(what, sizeof what, "CREW CUTS %u%%", t->crew_pct);
        money(y += 8, IC_CREW, what, t->crew, '-', C_MGREY);
        snprintf(what, sizeof what, "DRIVER CUT %u%%", t->driver_pct);
        money(y += 8, IC_VAN, what, t->driver, '-', C_MGREY);
        y += 8;
    }
    if (t->expenses) {
        /* By the flaw's name, or it looks like a second cut. */
        money(y, IC_CROSS, hub_trait_name(DRV_EXPENSES), t->expenses, '-',
              C_LRED);
        y += 8;
    }
    if (t->downs && t->free_care) {
        icon(y, IC_KIT, C_LGREEN);
        textf(2, y, C_LGREEN, "%u DOWN: PATCHED FREE", t->downs);
        y += 8;
    } else if (t->downs) {
        snprintf(what, sizeof what, "MEDIVAC X%u", t->downs);
        money(y, IC_KIT, what, t->medivac, '-', C_LRED);
        y += 8;
    }
    if (y + 24 <= CMD_Y) {                 /* a rule, if there is room */
        gfx_rect(PANE_X, PANE_Y + y + 3, BJ_PANE_W, 1, C_DGREY);
    } else {
        y -= 8;
    }
    money(y + 8, IC_CASH, "NET", in >= out ? in - out : out - in,
          in >= out ? '+' : '-', in >= out ? C_YELLOW : C_LRED);
    money(y + 16, IC_DISK, "IN THE BANK", c->nuyen, ' ', C_WHITE);
}

static int gear_icon(uint8_t gear)
{
#ifdef CAM_POCKETS
    if (campaign_is_pocket(gear)) {
        return PG_GEAR_KIND(gear) == GEAR_PROTO ? IC_STAR : IC_CRATE;
    }
#endif
    return PG_GEAR_KIND(gear) == GEAR_WEAPON ? IC_GUN
         : PG_GEAR_KIND(gear) == GEAR_ARMOR ? IC_ARMOR : IC_DECK;
}

static int rom_icon(uint8_t rom)
{
    return rom <= ROM_SID_GHOST_DUB ? IC_NOTE : IC_CHIP;
}

static void gear_lines(int y, uint8_t gear)
{
    icon(y, gear_icon(gear), C_WHITE);
    textf(2, y, C_WHITE, "%s", hub_gear_name(gear));
    textf(2, y + 8, C_MGREY, "TIER %u, %s", PG_GEAR_TIER(gear),
          cond_name[PG_GEAR_COND(gear) % 3]);
}

static void ledger_vault(const MissionUi *u)
{
    const Tally *t = &u->tally;

    icon(24, IC_VAULT, C_YELLOW);
    textf(2, 24, C_YELLOW, "THE VAULT RACK");
    switch (t->cache) {
    case CACHE_CASH:
        icon(32, IC_CASH, C_WHITE);
        textf(2, 32, C_WHITE, "PAYDATA " GLYPH_YEN "%lu",
              (unsigned long)t->vault);
        break;
    case CACHE_MULE:
        icon(32, IC_VAN, C_WHITE);
        textf(2, 32, C_WHITE, "NO RAM TO SIPHON IT.");
        textf(2, 40, C_WHITE, "THE MULE HAULED HALF.");
        break;
    case CACHE_GEAR:
    case CACHE_GEAR_SOLD:
        gear_lines(32, t->cache_item);
        if (t->cache == CACHE_GEAR) {
            textf(2, 48, C_LGREEN, "IN THE STASH");
        } else {
            textf(2, 48, C_LRED, "STASH FULL: SOLD");
        }
        break;
    case CACHE_ROM:
    case CACHE_ROM_SPARE:
        icon(32, rom_icon(t->cache_item), C_CYAN);
        textf(2, 32, C_CYAN, "%s", hub_rom_name(t->cache_item));
        if (t->cache == CACHE_ROM) {
            textf(2, 40, C_LGREEN, "NOW ON YOUR DECK");
        } else {
            textf(2, 40, C_MGREY, "A SPARE: SOLD FOR CASH");
        }
        break;
    default:
        textf(2, 32, C_MGREY, !t->won ? "LEFT BEHIND."
              : "NO RAM TO SIPHON IT.");
        break;
    }
}

/* What came out of the lockers and safes. */
static void ledger_finds(const MissionUi *u, const Campaign *c)
{
    const Tally *t = &u->tally;
    int i, y = 24;

    icon(y, IC_STAR, C_YELLOW);
    textf(2, y, C_YELLOW, "OUT OF HIDING");
    if (t->hauls > 4) {                      /* no gap, or the menu is on it */
        y -= 8;
    }
    for (i = 0; i < t->hauls; ++i) {
        const Haul *h = &t->haul[i];
        char what[24];

        y += 16;
        mission_ui_haul_name(c, h, what, sizeof what);
        icon(y, h->kind == HAUL_GEAR ? gear_icon(h->item)
                : h->kind == HAUL_ROM ? rom_icon(h->item)
                : h->kind == HAUL_ITEM ? IC_KIT : IC_CASH, C_WHITE);
        textf(2, y, C_WHITE, "%s", what);
        if (h->kind == HAUL_CASH) {
            continue;
        }
        textf(2, y + 8, h->sold ? C_MGREY : C_LGREEN, "%s",
              h->sold ? (h->kind == HAUL_ROM ? "A SPARE: SOLD"
                                             : "NO ROOM: SOLD")
              : h->kind == HAUL_GEAR ? "IN THE STASH"
              : h->kind == HAUL_ITEM ? "ON THE SHELF" : "NOW ON YOUR DECK");
    }
}

static void ledger_prize(const MissionUi *u, const Campaign *c)
{
    const Tally *t = &u->tally;
    int y = 64;

    if (!t->mission) {
        return;
    }
    icon(y, IC_STAR, C_LGREEN);
    textf(2, y, C_LGREEN, "%s", STORY_MISSIONS[t->mission - 1].title);
    y += 8;
    if (t->prize_rom) {
        icon(y, rom_icon(t->prize_rom), C_CYAN);
        textf(2, y, C_CYAN, "%s", hub_rom_name(t->prize_rom));
        y += 8;
    }
    if (t->prize_autorun) {
        icon(y, IC_CHIP, C_CYAN);
        textf(2, y, C_CYAN, "AUTORUN.SH V%u.0", t->prize_autorun);
        y += 8;
    }
    if (t->prize_gear) {
        gear_lines(y, t->prize_gear);
        y += 16;
        if (t->prize_sold) {
            textf(2, y, C_LRED, "STASH FULL: SOLD");
            y += 8;
        }
    }
    if (t->prize_kits) {
        icon(y, IC_KIT, C_CYAN);
        textf(2, y, C_CYAN, "%u TRAUMA KITS", t->prize_kits);
        y += 8;
    }
    if (t->prize_perk) {
        icon(y, IC_STAR, C_YELLOW);
        textf(2, y, C_YELLOW, "%s",
              t->prize_perk == PERK_STREET_EAR ? "STREET EAR"
              : t->prize_perk == PERK_TRAUMA_CARE ? "ZERA TRAUMA CARE"
              : "ZERO DAY CACHE");
        textf(2, y + 8, C_MGREY, "%s",
              t->prize_perk == PERK_STREET_EAR ? "REVEALS ONE ENEMY ROOM"
              : t->prize_perk == PERK_TRAUMA_CARE ? "HALVES ALL MEDIVAC FEES"
              : "PLUS 4 STARTING DECK RAM");
        y += 16;
    }
    if (t->act_done == CAM_ARCS) {
        textf(2, y, C_YELLOW, "NEW COBALT LIBERATED.");
        textf(2, y + 8, C_YELLOW, "CAMPAIGN COMPLETE");
        textf(2, y + 16, C_YELLOW, "IN %u DAYS.", c->day - 1);
        if (u->best && u->best < c->day) {
            textf(2, y + 24, C_MGREY, "YOUR BEST: %u DAYS", u->best);
        } else {
            textf(2, y + 24, C_LGREEN, "A NEW BEST!");
        }
    } else if (t->act_done) {
        textf(2, y, C_LGREEN, "%s'S STORY IS DONE.",
              hub_fixer_name(STORY_ARCS[t->act_done - 1].fixer));
    }
}

static void crew_line(const Tally *t, int y, int which, const char *name,
                      uint8_t level, int up, int laid)
{
    icon(y, which, laid ? C_LRED : up ? C_LGREEN : C_WHITE);
    textf(2, y, C_WHITE, "%-10s L%u", name, level);
    if (laid) {
        textf(16, y, C_LRED, "LAID UP");
    } else if (t->won) {
        textf(16, y, C_CYAN, "+%u XP", t->xp);
    }
    if (up) {
        textf(23, y, C_LGREEN, "UP!");
    }
}

static void ledger_crew(const MissionUi *u, const Campaign *c)
{
    const Tally *t = &u->tally;
    int i, y = 24;

    crew_line(t, y, IC_RUNNER, c->netrunner.handle, c->netrunner.level,
              t->levelled & 1, 0);
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        if (t->was[i].level) {
            y += 8;
            crew_line(t, y, IC_CREW, t->was[i].name, t->was[i].level,
                      t->levelled & (2 << i), t->laid & (1 << i));
        }
    }
    crew_line(t, 64, IC_VAN, c->driver.name, c->driver.level, t->driver_up,
              0);
    for (i = 0, y = 72; i < DRV_TRAITS; ++i) {
        uint16_t bit = (uint16_t)(1u << i);

        if (t->driver_new & bit) {
            textf(0, y, bit & DRV_FLAWS ? C_LRED : C_LGREEN, "%s: %s",
                  c->driver.name, hub_trait_name(bit));
            y += 8;
        }
    }
    icon(80, IC_STAR, C_YELLOW);
    textf(2, 80, C_YELLOW, "STREET CRED %u > %u", t->cred, c->cred);
    icon(88, IC_BOLT, C_ORANGE);
    textf(2, 88, C_ORANGE, "TRACE %u%% > %u%%", t->trace, c->trace);
    if (t->new_act) {
        icon(96, IC_JOBS, C_LGREEN);
        textf(2, 96, C_LGREEN, "A FIXER HAS A NEW STORY");
    } else if (t->new_fixer) {
        icon(96, IC_JOBS, C_LGREEN);
        textf(2, 96, C_LGREEN, "%s PICKS UP NOW",
              hub_fixer_name((uint8_t)(t->new_fixer - 1)));
    }
    if (t->new_district) {
        /* The corps hold the districts in order. */
        static const char *const turf[4] = {
            "KUROGANE", "AETHER", "VANGUARD", "OMNI-BANK"
        };

        icon(104, IC_STAR, C_LGREEN);
        textf(2, 104, C_LGREEN, "%s TURF IS OPEN",
              turf[(t->new_district - 1) & 3]);
    }
}

/* One face of up to six, in two columns. */
static void level_up(int n, const char *name, int kind, int level,
                     const char *what, int chrome, int fresh)
{
    int x = (n & 1) * 104, y = 9 + (n / 2) * 34;

    portrait_draw(PANE_X + x, PANE_Y + y, name, kind, 1, C_LGREEN,
                  chrome);
    textf(x / 8 + 5, y + 2, C_WHITE, "%s", name);
    textf(x / 8 + 5, y + 11, C_LGREEN, "LEVEL %u", level);
    textf(x / 8 + 5, y + 20, fresh ? C_CYAN : C_MGREY,
          fresh ? "+%s" : "%s", what);
}

static void ledger_levels(const MissionUi *u, const Campaign *c)
{
    const Tally *t = &u->tally;
    int i, n = 0;

    if (t->levelled & 1) {
        level_up(n++, c->netrunner.handle, FACE_RUNNER, c->netrunner.level,
                 "RUNNER", 0, 0);
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &t->was[i];

        if (s->level && (t->levelled & (2 << i))) {
            uint8_t chrome = campaign_cyber(c, s->name, s->level), k;

            uint8_t fresh = chrome ^
                campaign_cyber(c, s->name, (uint8_t)(s->level - 1));

            /* Their trade, or the cyberware that came with this level: room
             * for the last word of its name. */
            for (k = 0; k < CYB_COUNT && !(fresh & (1u << k)); ++k) {
            }
            level_up(n++, s->name, FACE_MERC, s->level, fresh
                     ? strrchr(hub_cyber_name(k), ' ') + 1
                     : hub_specialty_name(campaign_specialty(s->name)),
                     chrome, fresh);
        }
    }
    if (t->driver_up) {
        level_up(n, c->driver.name, FACE_DRIVER, c->driver.level, "DRIVER",
                 0, 0);
    }
}

static void draw_tally(const MissionUi *u, const Campaign *c)
{
    static const char *const title[PAGE_KINDS] = {
        "THE MONEY", "THE SPOILS", "THE FINDS", "THE CREW", "LEVEL UP"
    };
    static const uint8_t mark[PAGE_KINDS] = {
        IC_CASH, IC_VAULT, IC_STAR, IC_CREW, IC_STAR
    };
    const Tally *t = &u->tally;
    uint8_t kind = mission_ui_page_kind(t, u->page) % PAGE_KINDS;

    gfx_rect(PANE_X, PANE_Y, BJ_PANE_W, 8, C_BLUE);
    icon(0, mark[kind], C_YELLOW);
    textf(2, 0, C_YELLOW, "%s", title[kind]);
    textf(23, 0, C_YELLOW, "%u/%u", u->page + 1, mission_ui_pages(t));
    if (kind == PAGE_LEVELS) {           /* the faces take the whole pane */
        ledger_levels(u, c);
        return;
    }
    textf(0, 8, t->won ? C_LGREEN : C_LRED,
          t->won ? "JOB DONE"
#ifndef MIS_GHOSTS
          : mission_locked_out(&u->m) ? "HACK FAILED, JOB ABORTED"
#endif
          : u->m.aborted ? "YOU PULLED THEM OUT" : "THE CREW WENT DOWN");
    if (kind == PAGE_MONEY) {
        ledger_money(u, c);
    } else if (kind == PAGE_SPOILS) {
        ledger_vault(u);
        ledger_prize(u, c);
    } else if (kind == PAGE_FINDS) {
        ledger_finds(u, c);
    } else {
        ledger_crew(u, c);
    }
}

/* --- the other pages ------------------------------------------------------ */

static void portrait(int which, int color)
{
    hud_portrait(PANE_X + 2, PANE_Y + 14, which, color);
}

/* One of ours, in the dossier. */
static void face(const char *name, int kind, int frame, int chrome)
{
    portrait_draw(PANE_X + 1, PANE_Y + 10, name, kind, 2, frame, chrome);
}

/* The lower lines, moved down onto the C64's rows of cells. */
#ifdef GW_C64
#define LOWER 4
#else
#define LOWER 0
#endif

static void draw_dossier(const MissionUi *u, const Campaign *c)
{
    int i, y;

    const Mission *m = &u->m;
    int slot = u->slot;

    textf(0, 0, C_YELLOW, "DOSSIER");
#ifdef MIS_ICONS
    textf(9, 0, C_MGREY, "LEFT/RIGHT: WHO");
#else
    textf(9, 0, C_DGREY, "0-5 CREW E:TARGET");
#endif

    if (slot == UI_SLOT_DECK) {
        uint16_t roms = c->deck.roms;

        face(c->netrunner.handle, FACE_RUNNER, C_LBLUE, 0);
        textf(9, 16, C_WHITE, "%s", c->netrunner.handle);
        textf(9, 24, C_CYAN, "NETRUNNER L%u", c->netrunner.level);
        textf(9, 32, C_WHITE, "DECK T%u %s", campaign_deck_tier(c),
              cond_name[PG_GEAR_COND(c->deck.gear) % 3]);
        textf(9, 40, C_WHITE, "CPU+%u REF %u", campaign_deck_cpu(c),
              c->netrunner.ref);
        textf(0, 80, C_WHITE, "RAM %u/%u MU", m->ram, m->ram_max);
        textf(0, 88, C_WHITE, "BACKDOOR EDGE +%u", m->scout_bonus);
        textf(0, 96, C_LGREEN, "QUICK-HACKS LAND %u%%",
              mission_hack_odds(m, c));
        textf(0, 104, m->payload ? C_LGREEN : C_DGREY, "PAYLOAD %s",
              hub_payload_name(m->payload));
        textf(0, 112, C_CYAN, "LOADED");
        textf(0, 120, roms & (1u << ROM_IFF_FLIP) ? C_WHITE : C_DGREY,
              "IFF_FLIP      TURRET");
        textf(0, 128, roms & (1u << ROM_OPTIC_GLITCH) ? C_WHITE : C_DGREY,
              "OPTIC_GLITCH  HUMANS");
        textf(0, 136, roms & (1u << ROM_SERVO_LOCK) ? C_WHITE : C_DGREY,
              "SERVO_LOCK    MACHINES");
    } else if (slot == UI_SLOT_DRV) {
        face(c->driver.name, FACE_DRIVER, C_LBLUE, 0);
        textf(9, 16, C_WHITE, "%s", c->driver.name);
        textf(9, 24, C_CYAN, "THE DRIVER");
        textf(9, 32, C_WHITE, "LEVEL %u/5", c->driver.level);
        textf(9, 40, C_WHITE, "TAKES %u%%", campaign_driver_cut(c));
        for (i = 0, y = 80; i < DRV_TRAITS; ++i) {
            if (c->driver.traits & (1u << i)) {
                textf(0, y, (1u << i) & DRV_FLAWS ? C_LRED : C_LGREEN, "%s",
                      hub_trait_name((uint16_t)(1u << i)));
                y += 8;
            }
        }
    } else if (slot >= 1 && slot <= CAM_SQUAD_MAX) {
        const SquadMember *s = &c->squad[slot - 1];
        uint8_t chrome;
        int max;

        if (!s->level) {
            portrait(IC_RUNNER, C_DGREY);
            textf(6, 16, C_DGREY, "OPEN SLOT");
            return;
        }
        max = campaign_max_hp(s->level);
        chrome = campaign_cyber(c, s->name, s->level);
        face(s->name, FACE_MERC, u->seat_hp[slot - 1] ? C_LBLUE : C_RED,
             chrome);
        for (i = 0, y = 56; i < CYB_COUNT; ++i) {
            if (chrome & (1u << i)) {
                textf(9, y, C_CYAN, "%s", hub_cyber_name((uint8_t)i));
                y += 8;
            }
        }
        textf(9, 16, C_WHITE, "%s", s->name);
        textf(9, 24, C_CYAN, "%s", slot <= 2 ? "HOLDS COVER" : "FLANKS");
        textf(9, 32, C_WHITE, "LEVEL %u/5", s->level);
        textf(9, 40, C_WHITE, "XP %u", s->xp);
        textf(9, 48, C_YELLOW, "%s",
              hub_specialty_name(campaign_specialty(s->name)));
        textf(0, 80, C_WHITE, "HP %u/%u", u->seat_hp[slot - 1], max);
        hud_bar(PANE_X + 104, PANE_Y + 81, 100, 6, u->seat_hp[slot - 1], max,
            hud_health_color(u->seat_hp[slot - 1], max));
        textf(0, 96, C_CYAN, "WEAPON");
        textf(8, 96, C_WHITE, "T%u %s", PG_GEAR_TIER(s->weapon),
              cond_name[PG_GEAR_COND(s->weapon) % 3]);
        textf(8, 104, C_MGREY, "DMG %u PIERCE %u", campaign_damage(s),
              campaign_pierce(s));
        textf(0, 116 + LOWER, C_CYAN, "ARMOR");
        textf(8, 116 + LOWER, C_WHITE, "T%u %s", PG_GEAR_TIER(s->armor),
              cond_name[PG_GEAR_COND(s->armor) % 3]);
        textf(8, 124 + LOWER, C_MGREY, "SOAKS %u", campaign_armor(s));
        textf(0, 132 + LOWER, C_LGREEN, "SEARCH %u  LOCKS %u",
              campaign_search(s->name, s->level),
              campaign_locks(s->name, s->level));
        textf(0, 140 + LOWER, C_CYAN, "CUT");
        textf(8, 140 + LOWER, C_WHITE, "%u%%", campaign_cut_pct(s->level));
    } else if (u->target < MIS_FOES && m->foe[u->target].max_hp &&
               m->phase != MIS_SCOUT) {
        const Foe *f = &m->foe[u->target];

        portrait(boss(f) ? (f->is_tech ? IC_MECH : IC_SKULL)
                         : (f->is_tech ? IC_BOT : IC_GUARD),
                 f->is_tech ? C_CYAN : C_LRED);
        textf(6, 16, C_WHITE, "%s", u->names[u->target]);
        textf(6, 24, C_CYAN, f->is_tech ? "MACHINE" : "HUMAN");
        textf(6, 32, C_WHITE, "HP %u/%u", f->hp, f->max_hp);
        textf(0, 60 + LOWER, C_WHITE, "ARMOR  %u", f->armor);
#ifdef MIS_POD
        if (f->shield) {
            textf(12, 60 + LOWER, C_LBLUE, "SHIELD %u", f->shield);
        }
#endif
        textf(0, 68 + LOWER, C_WHITE, "ATTACK +%u", f->atk);
        textf(0, 76 + LOWER, C_WHITE, "DAMAGE %u", f->dmg);
        textf(0, 92 + LOWER, C_YELLOW, "%s", f->frozen ? "FROZEN"
              : f->blinded ? "BLINDED" : "");
        textf(0, 104, C_MGREY, f->is_tech ? "SERVO_LOCK STOPS IT"
                                          : "OPTIC_GLITCH BLINDS THEM");
    } else if (u->target == MIS_TGT_TURRET && m->turret_max) {
        portrait(IC_TURRET, C_ORANGE);
        textf(6, 16, C_WHITE, "CEILING TURRET");
        textf(6, 24, C_CYAN, "DEFENSE");
        textf(6, 32, C_WHITE, "HP %u/%u", m->turret_hp, m->turret_max);
        textf(0, 60 + LOWER, C_MGREY, "IFF_FLIP TURNS IT, THEN IT");
        textf(0, 68 + LOWER, C_MGREY, "BURNS OUT. SERVO_LOCK");
        textf(0, 76 + LOWER, C_MGREY, "HOLDS ITS FIRE.");
#ifdef MIS_GHOSTS
    } else if (u->target == MIS_TGT_OP && m->sysop &&
               !mission_locked_out(m)) {
        portrait(IC_CONSOLE, C_PURPLE);
        textf(6, 16, C_WHITE, "%s", DUEL_NAME[(m->sysop - 1u) % DS_COUNT]);
        textf(6, 24, C_CYAN, "SYS-OP");
        textf(6, 32, C_WHITE, "SIGNAL %u/%u", m->signal[GHOST_OP],
              m->signal_max[GHOST_OP]);
#ifdef MIS_POD
        textf(0, 60 + LOWER, C_MGREY, "IN A POD THAT SOAKS %u OF",
              mission_pod_soak(m));
        textf(0, 68 + LOWER, C_MGREY, "EVERY HIT. MELT IT, AND");
        textf(0, 76 + LOWER, C_MGREY, "THE CREW GETS AT THEM TOO.");
        textf(0, 92 + LOWER, C_YELLOW, "%s",
              OP_GEAR[mission_gear(m->sysop)].file[0]);
        textf(0, 100 + LOWER, C_YELLOW, "%s",
              OP_GEAR[mission_gear(m->sysop)].file[1]);
#else
        textf(0, 60 + LOWER, C_MGREY, "ONLY YOUR GHOST CAN HURT");
        textf(0, 68 + LOWER, C_MGREY, "THEIRS. UNTIL IT DOES THEY");
        textf(0, 76 + LOWER, C_MGREY, "HELP THE GUARDS.");
#endif
#endif
    } else {
        textf(0, 24, C_MGREY, "NOTHING TARGETED.");
    }
}

/* On the C64 each room is one colour, on cells of its own. */
#ifdef GW_C64
enum { MAP_TOP = 16, MAP_STEP = 32, MAP_H = 24, MAP_LINK = 8, MAP_STATE = 13 };
#define MAP_INK(c)   ((void)(c), color)
#else
enum { MAP_TOP = 14, MAP_STEP = 34, MAP_H = 28, MAP_LINK = 6, MAP_STATE = 16 };
#define MAP_INK(c)   (c)
#endif

static void draw_map(const MissionUi *u)
{
    const Mission *m = &u->m;
    int i, k;

    textf(0, 0, C_YELLOW, "SITE MAP");
    for (i = 0; i < m->def.room_count; ++i) {
        int y = MAP_TOP + i * MAP_STEP;
        int here = m->phase != MIS_SCOUT && i == m->room;
        int done = m->phase != MIS_SCOUT &&
                   (i < m->room || (here && m->phase != MIS_COMBAT &&
                                    m->phase != MIS_LOST));
        int known = done || here || ((m->mapped >> i) & 1u);
        int color = done ? C_LGREEN : here ? C_YELLOW : C_LBLUE;
        int foes = 0, turret = 0;

#ifdef GW_C64
        if (known && color == C_LBLUE) {
            color = C_CYAN;
        }
#endif
        if (m->story) {
            const StoryRoom *s = &story_map(m->story, m->part)->room[i];

            for (k = 0; k < MIS_GUARDS && s->foe[k] != MIS_NONE; ++k) {
                ++foes;
            }
            turret = s->turret;
        } else {
            foes = m->def.rooms[i].enemy_count;
            turret = m->def.rooms[i].has_turret;
        }
        hud_box(PANE_X + 2, PANE_Y + y, 204, MAP_H, color);
        if (i) {
            gfx_rect(PANE_X + 100, PANE_Y + y - MAP_LINK, 4, MAP_LINK,
                     C_MGREY);
        }
        textf(1, y + 4, color, "%d %s", i + 1,
              mission_room_name_at(m, (uint8_t)i));
        if (done) {
            textf(1, y + MAP_STATE, MAP_INK(C_LGREEN), "CLEARED");
        } else if (known) {
            textf(1, y + MAP_STATE, MAP_INK(C_WHITE), "%d DEFENDERS%s",
                  foes, turret ? " +TURRET" : "");
        } else {
            textf(1, y + MAP_STATE, MAP_INK(C_DGREY), "NOT MAPPED");
        }
        if (here) {
            textf(21, y + 4, MAP_INK(C_YELLOW), "HERE");
        } else if (!done && ((m->mapped >> i) & 1u)) {
            textf(21, y + 4, MAP_INK(C_CYAN), "-50%");
        }
    }
}

#ifndef MIS_ICONS                            /* those have it all on the cam */
static void draw_deck(const MissionUi *u, const Campaign *c)
{
    textf(0, 0, C_YELLOW, "THE DECK");
    textf(0, 24, C_WHITE, "THE DASH RUNS HERE: THE");
    textf(0, 32, C_WHITE, "BACKDOOR, AND WHAT THE");
    textf(0, 40, C_WHITE, "SYS-OP HAS FOR YOU.");
    textf(0, 56, C_WHITE, "INSIDE, PICK A TARGET ON");
    textf(0, 64, C_WHITE, "THE CAM AND UPLOAD A HACK.");
    textf(0, 80, C_LGREEN, "BACKDOOR EDGE  +%u", u->m.scout_bonus);
    textf(0, 88, C_LGREEN, "HACKS LAND  %u%%", mission_hack_odds(&u->m, c));
    textf(0, 104, u->m.payload ? C_CYAN : C_DGREY, "PAYLOAD  %s",
          hub_payload_name(u->m.payload));
}
#endif

/* --- all of it ------------------------------------------------------------ */

/* Whose turn it is, and what they are picking. */
static void mix_lead(const MissionUi *u)
{
#ifdef MIS_ORDERS
    uint8_t busy = mission_ui_playing(u);

    gfx_mix(&busy, sizeof busy);
    gfx_mix(&u->lead, sizeof *u - offsetof(MissionUi, lead));
#else
    (void)u;
#endif
}

/* All the words and numbers on the netrunner's pages: everything but the
 * clocks and the positions on the cam. */
static void mix_pages(const MissionUi *u, const uint8_t sum[4])
{
    gfx_mix(sum, 4);
#ifdef MIS_ICONS
    mix_lead(u);
#endif
    gfx_mix(u, offsetof(MissionUi, sh));
    gfx_mix(&u->view, offsetof(MissionUi, frames) - offsetof(MissionUi, view));
    gfx_mix(u->foe_hp, offsetof(MissionUi, log) - offsetof(MissionUi, foe_hp));
#ifdef MIS_GHOSTS
    gfx_mix(u->signal, sizeof u->signal);
#endif
}

/* Around the pane, each part only when what it shows has changed. */
static void draw_frame(const MissionUi *u, const Campaign *c,
                       const uint8_t sum[4])
{
#ifdef MIS_ICONS
    mission_card_frame(u, c, sum);
    mix_pages(u, sum);
    if (gfx_panel(PN_RAIL)) {
        mission_card_draw(u, c);
    }
#ifdef GW_C64
    mission_card_edge(u);
#endif
#else
    uint8_t flash = (uint8_t)(u->sh.ui.alert_ticks / 6 & 1);

    gfx_mix(sum, 4);
    gfx_mix(&u->view, sizeof u->view);
    gfx_mix(&u->tab, sizeof u->tab);
    gfx_mix(&u->m.story, sizeof u->m.story);
    gfx_mix(&u->m.def.sec_level, sizeof u->m.def.sec_level);
    if (gfx_panel(PN_TOP)) {
        top_bar(u, c);
    }
    gfx_mix(sum, 4);
    gfx_mix(&u->view, sizeof u->view);
    gfx_mix(&u->tab, sizeof u->tab);
    gfx_mix(&u->slot, sizeof u->slot);
    gfx_mix(&u->panel, sizeof u->panel);
    gfx_mix(u->seat_hp, sizeof u->seat_hp);
    gfx_mix(&flash, sizeof flash);
    if (gfx_panel(PN_RAIL)) {
        borders(u);
        rail(u, c);
    }
    gfx_mix(sum, 4);
    gfx_mix(&u->view, sizeof u->view);
    gfx_mix(&u->m.ram, sizeof u->m.ram);
    gfx_mix(&u->m.ram_max, sizeof u->m.ram_max);
    gfx_mix(&u->m.phase, sizeof u->m.phase);
    gfx_mix(&u->paused, sizeof u->paused);
    gfx_mix(&u->speed, sizeof u->speed);
    gfx_mix(u->log, sizeof u->log);
    gfx_mix(&u->m.turn, sizeof u->m.turn);
    if (gfx_panel(PN_BOTTOM)) {
        bottom(u, c);
    }
#endif
}

/* Work the orders out again if anything they hang on has changed, and add them
 * up in page. */
static void mix_orders(MissionUi *u, const Campaign *c, const uint8_t sum[4],
                       uint8_t page[4])
{
    mix_pages(u, sum);
    gfx_take(page);
    gfx_mix(page, 4);
    if (gfx_panel(PN_ROWS)) {
        mission_ui_commands(u, c);
        mix_pages(u, sum);
        gfx_take(page);
    }
}

/* The van's pages. page is the sum of the orders on it. */
static void draw_van(MissionUi *u, const Campaign *c, const uint8_t page[4])
{
    static uint8_t place;                    /* for as long as the heading */

    if (u->view != MV_TALLY && u->tab == UI_MODE_CAM) {
        gfx_mix(&u->m.room, sizeof u->m.room);
        gfx_mix(&u->m.def, sizeof u->m.def);
        gfx_mix(&u->m.story, sizeof u->m.story);
        gfx_mix(&u->m.part, sizeof u->m.part);
        gfx_mix(&u->m.swept, sizeof u->m.swept);
        gfx_mix(&u->m.total_turns, sizeof u->m.total_turns);
        if (gfx_panel(PN_HEAD)) {
            heading(u);
            place = mission_place_at(&u->m, u->m.room);
        }
#ifdef GW_C64
        gfx_clip(PANE_X, PANE_Y + 8, BJ_PANE_W, 96);
#else
        gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
#endif
        draw_cam(u, c, place);
        gfx_noclip();
        gfx_mix(page, 4);
        if (gfx_panel(PN_ORDERS)) {
#ifdef MIS_ICONS
            mission_card_keys(u);
#else
            target_line(u, c);
            commands(u);
#endif
        }
        return;
    }
    gfx_mix(page, 4);
    if (!gfx_panel(PN_PANE)) {
        return;
    }
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    if (u->view == MV_TALLY) {
        draw_tally(u, c);
        commands(u);
    } else if (u->tab == UI_MODE_DOSSIER) {
        draw_dossier(u, c);
#ifdef MIS_ICONS
    } else {
        draw_map(u);
    }
#else
    } else if (u->tab == UI_MODE_MAP) {
        draw_map(u);
    } else {
        draw_deck(u, c);
    }
#endif
    gfx_noclip();
}

void mission_ui_draw(MissionUi *u, const Campaign *c)
{
    uint8_t sum[4], page[4];

    gfx_layout(LY_FRAME);
    gfx_mix(c, sizeof *c);
#ifndef MIS_ICONS
    mix_lead(u);
#endif
    gfx_take(sum);
    if (u->view == MV_HACK || u->view == MV_DUEL) {
        draw_frame(u, c, sum);
        if (u->view == MV_HACK) {
            draw_pane(&u->sh);
        } else {
            duel_draw(&u->dv);
        }
        return;
    }
    mix_orders(u, c, sum, page);
    draw_frame(u, c, sum);
    draw_van(u, c, page);
}
