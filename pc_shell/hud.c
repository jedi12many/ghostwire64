/* The frame and icons shared by the job and the Dead Drop. See hud.h. */
#include "hud.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "ui_keys.h"
#include "ui_state.h"

/* The C64 has two colours to an 8x8 cell. There each button has cells of its
 * own, outlined in the colour of its lettering. */
#ifdef GW_C64
#define TAB_Y     112
#define TAB_STEP   32
#define TAB_EDGE  C_CYAN
#else
#define TAB_Y     116
#define TAB_STEP   26
#define TAB_EDGE  C_LBLUE
#endif

static const uint8_t icons[IC_COUNT][8] = {
    { 0x7E, 0x42, 0x5A, 0x42, 0x7E, 0x00, 0xFF, 0x00 },   /* deck     */
    { 0x3C, 0x7E, 0x42, 0x7E, 0x3C, 0x7E, 0xFF, 0x00 },   /* runner   */
    { 0x00, 0x7C, 0x46, 0x47, 0xFF, 0xFF, 0x66, 0x00 },   /* van      */
    { 0x03, 0x0E, 0x3C, 0x78, 0x30, 0x30, 0x78, 0xFC },   /* turret   */
    { 0x3C, 0xFF, 0xDB, 0xFF, 0x7E, 0x66, 0x66, 0xE7 },   /* mech     */
    { 0x3C, 0x7E, 0xDB, 0xDB, 0xFF, 0x7E, 0x5A, 0x5A },   /* skull    */
    { 0xFF, 0x81, 0xBD, 0x81, 0xFF, 0x18, 0x3C, 0x7E },   /* console  */
    { 0xFF, 0x81, 0xBD, 0xA5, 0xA5, 0xBD, 0x81, 0xFF },   /* vault    */
    { 0x3C, 0x3C, 0x18, 0x7E, 0xBD, 0x3C, 0x24, 0x66 },   /* guard    */
    { 0x24, 0x18, 0x7E, 0x5A, 0x7E, 0x3C, 0x5A, 0x42 },   /* bot      */
    { 0x7C, 0x46, 0x5F, 0x41, 0x5D, 0x41, 0x7F, 0x00 },   /* jobs     */
    { 0x3C, 0x24, 0x7E, 0xFF, 0xDB, 0xFF, 0x7E, 0x00 },   /* shop     */
    { 0x66, 0xC3, 0xC3, 0x7E, 0x3C, 0x18, 0x18, 0x00 },   /* wrench   */
    { 0x5A, 0xFF, 0xDB, 0xDB, 0x7E, 0xFF, 0x5A, 0x00 },   /* chip     */
    { 0xFF, 0x81, 0x7E, 0x3C, 0x18, 0x18, 0x7E, 0x00 },   /* glass    */
    { 0x66, 0xFF, 0x66, 0x00, 0x66, 0xFF, 0xFF, 0x00 },   /* crew     */
    { 0x3C, 0x52, 0x91, 0x9D, 0x81, 0x42, 0x3C, 0x00 },   /* clock    */
    { 0xFE, 0xA5, 0xBD, 0x81, 0xBD, 0xA5, 0xFF, 0x00 },   /* disk     */
    { 0x10, 0x30, 0x7E, 0xFE, 0x7E, 0x32, 0x12, 0x00 },   /* back     */
    { 0x00, 0xFF, 0xFF, 0x1F, 0x3C, 0x30, 0x60, 0x60 },   /* gun      */
    { 0x66, 0xFF, 0xFF, 0x7E, 0x7E, 0x7E, 0x7E, 0x3C },   /* armor    */
    { 0x0C, 0x10, 0x3C, 0x7E, 0xDF, 0xFF, 0x7E, 0x3C },   /* bomb     */
    { 0x3C, 0x24, 0xFF, 0xE7, 0x81, 0xE7, 0xE7, 0xFF },   /* kit      */
    { 0x0E, 0x1C, 0x38, 0x7E, 0x0C, 0x18, 0x30, 0x40 },   /* bolt     */
    { 0x18, 0x18, 0xFF, 0x7E, 0x3C, 0x7E, 0x66, 0x00 },   /* star     */
    { 0x00, 0x01, 0x03, 0x06, 0x8C, 0xD8, 0x70, 0x20 },   /* check    */
    { 0xC3, 0xE7, 0x7E, 0x3C, 0x3C, 0x7E, 0xE7, 0xC3 },   /* cross    */
    { 0x0C, 0x0E, 0x0B, 0x08, 0x08, 0x78, 0xF8, 0x70 },   /* note     */
    { 0x66, 0x3C, 0x18, 0xFF, 0x18, 0xFF, 0x18, 0x18 },   /* cash     */
    { 0x78, 0x84, 0x8A, 0x91, 0x61, 0x3E, 0x18, 0x7E },   /* dish     */
    { 0x08, 0x0C, 0xFE, 0xFF, 0xFE, 0x0C, 0x08, 0x00 },   /* move     */
    { 0x3C, 0x66, 0x06, 0x0C, 0x18, 0x00, 0x18, 0x00 },   /* ask      */
    { 0x3D, 0x43, 0x87, 0x80, 0x01, 0xE1, 0xC2, 0xBC },   /* loop     */
    { 0x00, 0x00, 0x00, 0xDB, 0xDB, 0x00, 0x00, 0x00 },   /* dots     */
    { 0x40, 0x70, 0x7C, 0x7F, 0x7C, 0x70, 0x40, 0x00 },   /* play     */
    { 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x00 },   /* pause    */
    { 0x88, 0xCC, 0xEE, 0xFF, 0xEE, 0xCC, 0x88, 0x00 },   /* skip     */
    { 0xE7, 0xBD, 0xE7, 0x42, 0x42, 0xE7, 0xBD, 0xE7 },   /* map      */
    { 0x00, 0x3C, 0x7E, 0xDB, 0xDB, 0x7E, 0x3C, 0x00 },   /* eye      */
    { 0x3C, 0x66, 0x66, 0xFF, 0xE7, 0xE7, 0xFF, 0xFF },   /* lock     */
    { 0x20, 0x7F, 0x20, 0x00, 0x04, 0xFE, 0x04, 0x00 },   /* flip     */
    { 0x18, 0x7E, 0x42, 0xDB, 0xDB, 0x42, 0x7E, 0x18 },   /* aim      */
    { 0x7E, 0xFF, 0x7E, 0x7E, 0xFF, 0x7E, 0x7E, 0xFF },   /* drum     */
    { 0x00, 0x38, 0x7C, 0x7E, 0xFF, 0xFF, 0x7E, 0x00 },   /* cloud    */
    { 0xFF, 0xC3, 0xA5, 0x99, 0x99, 0xA5, 0xC3, 0xFF }    /* crate    */
};

void hud_icon(int x, int y, int which, int scale, int color)
{
    gfx_glyph(x, y, icons[which], scale, color);
}

uint8_t hud_icon_row(int which, uint8_t row)
{
    return icons[which][row];
}

void hud_box(int x, int y, int w, int h, int color)
{
    gfx_rect(x, y, w, 1, color);
    gfx_rect(x, y + h - 1, w, 1, color);
    gfx_rect(x, y, 1, h, color);
    gfx_rect(x + w - 1, y, 1, h, color);
}

void hud_portrait(int x, int y, int which, int color)
{
    int i, j;

#ifdef GW_C64                   /* no frame, and on whole cells */
    x = (x & ~7) - 2;
#else
    hud_box(x, y, 36, 36, C_LBLUE);
#endif
    for (j = 0; j < 8; ++j) {
        for (i = 0; i < 8; ++i) {
            if (icons[which][j] & (0x80 >> i)) {
                gfx_rect(x + 2 + i * 4, y + 2 + j * 4, 4, 4, color);
            }
        }
    }
}

void hud_bar(int x, int y, int w, int h, int value, int max, int color)
{
    gfx_rect(x, y, w, h, C_DGREY);
    if (max > 0 && value > 0) {
        int fill = w * (value > max ? max : value) / max;

        gfx_rect(x, y, fill ? fill : 1, h, color);
    }
}

int hud_health_color(int hp, int max)
{
    int pct = max ? hp * 100 / max : 0;

    return pct > 50 ? C_LGREEN : pct > 25 ? C_YELLOW : C_LRED;
}

static void scr(int x, int y, int color, const char *fmt, ...)
{
    char buf[UI_COLS + 1];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    gfx_text(x, y, buf, color);
}

void hud_top(const Campaign *c, const char *right, const char *view)
{
    int i, lit = c->trace / 5, hot = c->trace >= 60;

    gfx_rect(0, 0, SCREEN_W, 16, C_BLUE);
    scr(0, 0, C_CYAN, "GHOSTWIRE//64");
    scr(112, 0, C_WHITE, "L%u", c->netrunner.level);
    scr(144, 0, C_LBLUE, "CR%u", c->cred);
    if (c->nuyen < 1000000u) {
        scr(192, 0, C_YELLOW, GLYPH_YEN "%lu", (unsigned long)c->nuyen);
    } else {
        scr(192, 0, C_YELLOW, GLYPH_YEN "%luK",
            (unsigned long)(c->nuyen / 1000u));
    }
    gfx_text(SCREEN_W - (int)strlen(right) * 8, 0, right, C_LGREEN);
    scr(0, 8, C_YELLOW, "TRACE");
    for (i = 0; i < 20; ++i) {
        gfx_rect(48 + i * 4, 9, 2, 6,
                 i < lit ? (hot ? C_LRED : C_LGREEN) : C_DGREY);
    }
    scr(136, 8, hot ? C_LRED : C_WHITE, "%u%%", c->trace);
    gfx_text(SCREEN_W - (int)strlen(view) * 8, 8, view, C_CYAN);
}

void hud_borders(int color)
{
    gfx_rect(2, 16, 1, 152, color);
    gfx_rect(5, 16, 1, 152, color);
    gfx_rect(218, 16, 1, 152, color);
    gfx_rect(221, 16, 1, 152, color);
}

/* The picture at the head of a slot, and round it if that slot is picked. */
static void badge(int slot, int which, int color, int marked)
{
    int y = 16 + slot * 16;

#ifdef GW_C64
    if (marked == slot) {
        gfx_rect(HUD_RAIL_X, y, 16, 16, C_YELLOW);
        color = C_BLACK;
    }
    hud_icon(HUD_RAIL_X, y, which, 2, color);
#else
    hud_icon(HUD_RAIL_X, y, which, 2, color);
    if (marked == slot) {
        hud_box(HUD_RAIL_X - 1, y, 17, 16, C_YELLOW);
    }
#endif
}

void hud_rail(const Campaign *c, const uint8_t *hp, int marked)
{
    int i, y;

    badge(0, IC_DECK, C_CYAN, marked);
    scr(HUD_RAIL_X + 16, 16, C_WHITE, "0 DECK");
    scr(HUD_RAIL_X + 16, 24, C_MGREY, "T%u CPU+%u", campaign_deck_tier(c),
        campaign_deck_cpu(c));

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        const SquadMember *s = &c->squad[i];
        int max = s->level ? campaign_max_hp(s->level) : 0;

        y = 16 + (i + 1) * 16;
        if (!s->level) {
            badge(i + 1, IC_RUNNER, C_DGREY, marked);
            scr(HUD_RAIL_X + 16, y, C_DGREY, "%d --", i + 1);
        } else {
            badge(i + 1, IC_RUNNER, hp[i] ? C_LGREEN : C_RED, marked);
            scr(HUD_RAIL_X + 16, y, hp[i] ? C_WHITE : C_LRED, "%d %.8s",
                i + 1, s->name);
            if (hp[i]) {
                hud_bar(HUD_RAIL_X + 16, y + 9, 54, 6, hp[i], max,
                        hud_health_color(hp[i], max));
                scr(HUD_RAIL_X + 72, y + 8, hud_health_color(hp[i], max),
                    "%3d", hp[i]);
            } else {
                scr(HUD_RAIL_X + 16, y + 8, C_LRED, "DOWN");
            }
        }
    }

    y = 16 + 5 * 16;
    badge(5, IC_VAN, C_LBLUE, marked);
    scr(HUD_RAIL_X + 16, y, C_WHITE, "5 %.8s", c->driver.name);
    scr(HUD_RAIL_X + 16, y + 8, C_MGREY, "DRIVER L%u", c->driver.level);
}

void hud_tabs(const char *const key[HUD_TABS],
              const char *const label[HUD_TABS], int active, uint8_t at)
{
    int i;

    for (i = 0; i < HUD_TABS; ++i) {
        int x = HUD_RAIL_X + (i & 1) * 48, y = TAB_Y + (i / 2) * TAB_STEP;
        int on = i == active || i + 1 == at;

        if (on) {                            /* the cursor is as in a list */
            gfx_rect(x + 1, y, 46, 23, i + 1 == at ? C_LBLUE : C_YELLOW);
        } else {
            hud_box(x + 1, y, 46, 23, TAB_EDGE);
        }
        gfx_text(x + 24 - (int)strlen(key[i]) * 4, y + 3, key[i],
                 on ? C_BLACK : C_CYAN);
        gfx_text(x + 24 - (int)strlen(label[i]) * 4, y + 13, label[i],
                 on ? C_BLACK : C_CYAN);
    }
}

uint8_t hud_tab_step(uint8_t at, int key)
{
    uint8_t i = (uint8_t)(at - 1);

    switch (key) {
    case UI_UP:    i &= 1; break;
    case UI_DOWN:  i |= 2; break;
    case UI_RIGHT: i |= 1; break;
    default:
        if (!(i & 1)) {
            return 0;
        }
        --i;
        break;
    }
    return (uint8_t)(i + 1);
}

int hud_rail_hit(int x, int y)
{
    if (x < HUD_RAIL_X || x >= SCREEN_W || y < 16 || y >= 112) {
        return -1;
    }
    return (y - 16) / 16;
}

int hud_tab_hit(int x, int y)
{
    if (x < HUD_RAIL_X || x >= SCREEN_W || y < TAB_Y || y >= HUD_STATUS_Y) {
        return -1;
    }
    return (x >= HUD_RAIL_X + 48) + 2 * (y >= TAB_Y + TAB_STEP);
}
