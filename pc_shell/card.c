/* The pieces the pages share. See card.h. */
#include "card.h"

#include "mission_card.h"

#ifdef MIS_ICONS                             /* the C64 has lists instead */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "hud.h"

#define TEXT_MAX  96
#define LOG_STEP  7
#define LOG_ROWS  ((LOG_H - 5) / LOG_STEP)
#define LOG_PARTS 5

/* --- small tools ---------------------------------------------------------- */

void ui_text(int x, int y, int color, const char *fmt, ...)
{
    char buf[TEXT_MAX];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    gfx_text(x, y, buf, color);
}

/* Small letters, three pixels wide. An M, a W and an N need more to be told
 * apart from each other. Draws one, if it is to be seen, and says how far it is
 * to the next. */
static int tiny_letter(int x, int y, int color, char ch)
{
    static const char mark[] = "%!:+/=>?<[]()_*" GLYPH_YEN;
    static const uint16_t marks[] = {
        0xA54A, 0x4904, 0x0820, 0x0BA0, 0x2548, 0x1C70, 0x88A8, 0xC504,
        0x2A22, 0xD24C, 0x6496, 0x5244, 0x4494, 0x000E, 0xAA80, 0xABA4
    };
    static const uint8_t wide[3][5] = {
        { 0x88, 0xD8, 0xA8, 0x88, 0x88 },    /* M */
        { 0x88, 0x88, 0xA8, 0xD8, 0x88 },    /* W */
        { 0x90, 0xD0, 0xB0, 0x90, 0x90 }     /* N */
    };
    const char *at = ch ? strchr(mark, ch) : 0;
    uint16_t a = at ? marks[at - mark] : mission_glyph(ch);
    int w = ch == 'M' ? 0 : ch == 'W' ? 1 : ch == 'N' ? 2 : 3, i;
    uint8_t bits[8];

    memset(bits, 0, sizeof bits);
    for (i = 0; i < 5; ++i, a <<= 3) {
        bits[i] = w < 3 ? wide[w][i] : (uint8_t)((a >> 8) & 0xE0);
    }
    if (color >= 0) {
        gfx_glyph(x, y, bits, 1, color);
    }
    return w < 2 ? 6 : w == 2 ? 5 : ch == ' ' ? 3 : 4;
}

int ui_tiny_wide(const char *s, int n)
{
    int w = 0;

    while (n-- && *s) {
        w += tiny_letter(0, 0, -1, *s++);
    }
    return w;
}

void ui_tiny(int x, int y, int color, const char *fmt, ...)
{
    char buf[TEXT_MAX];
    const char *s;
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (s = buf; *s; ++s) {
        x += tiny_letter(x, y, color, *s);
    }
}

/* In full size letters if they fit, and small ones if not. */
void ui_name(int x, int y, int w, int color, const char *s)
{
    if ((int)strlen(s) * 8 <= w) {
        gfx_text(x, y, s, color);
    } else {
        ui_tiny(x, y + 1, color, "%s", s);
    }
}

/* n of max, a block each. */
void ui_pips(int x, int y, int n, int max, int step, int color)
{
    int i;

    for (i = 0; i < max; ++i) {
        gfx_rect(x + i * step, y, step - 1, 6, i < n ? color : C_DGREY);
    }
}

void ui_rule(int y)
{
    gfx_rect(IN_X, y, IN_W, 1, C_LBLUE);
}

int ui_tiny_fit(const char *s, int w)
{
    int fit = 0, cut;

    while (s[fit] && ui_tiny_wide(s, fit + 1) <= w) {
        ++fit;
    }
    if (!s[fit] || s[fit] == ' ') {
        return fit;
    }
    for (cut = fit; cut && s[cut - 1] != ' '; --cut) {
    }
    return cut ? cut : fit;
}

int ui_para(int x, int y, int w, int step, int floor, int color,
            const char *s)
{
    while (*s && y <= floor) {
        int n = ui_tiny_fit(s, w);

        ui_tiny(x, y, color, "%.*s", n, s);
        for (s += n; *s == ' '; ++s) {
        }
        y += step;
    }
    return y;
}

void ui_card(int edge)
{
    gfx_rect(CARD_X, CARD_Y, CARD_W, CARD_H, C_BLUE);
    hud_box(CARD_X, CARD_Y, CARD_W, CARD_H, edge);
}

/* --- the crew and the log ------------------------------------------------- */

void ui_strip(const Campaign *c, const uint8_t *hps, int marked,
              unsigned done)
{
    int i, x, y;

    for (i = 0; i <= UI_SLOT_DRV; ++i) {
        const SquadMember *s = i && i <= CAM_SQUAD_MAX ? &c->squad[i - 1] : 0;
        int on = i == marked, over = 0;
        int ink = on ? C_BLACK : C_WHITE;
        int hp = s ? hps[i - 1] : 0;
        int icon = !i ? IC_DECK : s ? IC_RUNNER : IC_VAN;
        int color = !i ? C_CYAN : !s ? C_LBLUE
                  : !s->level ? C_DGREY : hp ? C_LGREEN : C_RED;

        mission_ui_strip_at(i, &x, &y);
        if (s && hp && (done >> (i - 1) & 1)) {
            color = C_MGREY;                 /* they have had their turn */
            over = 1;
        }
        if (on) {
            gfx_rect(x, y, MU_STRIP_STEP - 1, MU_STRIP_TALL, C_YELLOW);
            color = C_BLACK;
        }
        hud_icon(x + 1, y, icon, 2, color);
        if (s && !s->level) {
            ui_tiny(x + 19, y + 5, C_DGREY, "OPEN");
            continue;
        }
        ui_tiny(x + 19, y + 2, over && !on ? C_MGREY : ink, "%.8s",
             !i ? c->netrunner.handle : s ? s->name : c->driver.name);
        if (!s) {
            ui_tiny(x + 19, y + 9, on ? C_BLACK : C_MGREY,
                 i ? "DRIVER" : "LEVEL %u", c->netrunner.level);
        } else if (!hp) {
            ui_tiny(x + 19, y + 9, on ? C_BLACK : C_LRED, "DOWN");
        } else {
            int max = campaign_max_hp(s->level);

            if (on) {
                gfx_rect(x + 18, y + 8, 37, 7, C_BLACK);
            }
            hud_bar(x + 19, y + 9, 35, 5, hp, max, hud_health_color(hp, max));
            ui_tiny(x + 57, y + 9, on ? C_BLACK : C_LGREY, "%d", hp);
        }
    }
}

/* A line of the log. "HITS" and a figure go shorter, or the figure would sit on
 * a line of its own half the time. */
static void log_line(char *to, const char *from)
{
    const char *hits = strstr(from, " HITS "), *end = strrchr(from, ' ');

    if (hits && end[1] == '-') {
        snprintf(to, TEXT_MAX, "%.*s > %s", (int)(hits - from), from,
                 hits + 6);
    } else {
        snprintf(to, TEXT_MAX, "%s", from);
    }
}

/* What has happened, the latest at the foot of it and lit. A line too long for
 * the box goes on under itself, a little further in. */
void ui_log(const char *log, unsigned size, int lines)
{
    int at = lines, row = LOG_ROWS - 1;

    gfx_rect(CARD_X, LOG_Y, CARD_W, LOG_H, C_BLACK);
    hud_box(CARD_X, LOG_Y, CARD_W, LOG_H, C_LBLUE);
    while (row >= 0 && at-- > 0 && log[(unsigned)at * size]) {
        char line[TEXT_MAX];
        const char *part[LOG_PARTS], *s = line;
        int len[LOG_PARTS], n = 0;

        log_line(line, log + (unsigned)at * size);
        while (*s && n < LOG_PARTS) {
            part[n] = s;
            len[n] = ui_tiny_fit(s, CARD_W - 4 - (n ? 4 : 0));
            for (s += len[n++]; *s == ' '; ++s) {
            }
        }
        while (n-- && row >= 0) {
            ui_tiny(CARD_X + 3 + (n ? 4 : 0), LOG_Y + 4 + row-- * LOG_STEP,
                    at == lines - 1 ? C_LGREEN : C_LGREY, "%.*s", len[n],
                    part[n]);
        }
    }
}

#endif
