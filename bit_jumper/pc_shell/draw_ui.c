/* The persistent rails around the Primary Detail Pane. */
#include <stdio.h>

#include "gfx.h"
#include "shell.h"

static void bar(int x, int y, int w, int value, int max, int color)
{
    gfx_rect(x, y + 1, w, 6, C_DGREY);
    if (max > 0) {
        gfx_rect(x, y + 1, w * (value > max ? max : value) / max, 6, color);
    }
}

static void draw_top(const Shell *sh)
{
    const UiState *ui = &sh->ui;
    char buf[48];
    int hot = ui->trace_pct >= 60;

    gfx_rect(0, 0, SCREEN_W, 8, C_BLUE);
    gfx_cells(0, 0, "GHOSTWIRE//64", C_WHITE, C_BLUE);
    snprintf(buf, sizeof buf, "L%u", ui->level);
    gfx_cells(14, 0, buf, C_LGREY, C_BLUE);
    snprintf(buf, sizeof buf, "R%u", ui->rep);
    gfx_cells(17, 0, buf, C_CYAN, C_BLUE);
    snprintf(buf, sizeof buf, GLYPH_YEN "%u", (unsigned)ui->nuyen);
    gfx_cells(21, 0, sh->nuyen_text ? sh->nuyen_text : buf, C_YELLOW, C_BLUE);
    gfx_cells(27, 0, ui->arc, C_LGREEN, C_BLUE);
    gfx_cells(33, 0, "T", hot ? C_LRED : C_LBLUE, C_BLUE);
    bar(34 * 8, 0, 23, ui->trace_pct, 100, hot ? C_LRED : C_ORANGE);
    snprintf(buf, sizeof buf, "%3u%%", ui->trace_pct > 99 ? 99 : ui->trace_pct);
    if (ui->trace_pct >= 100) {
        snprintf(buf, sizeof buf, "100");
    }
    gfx_text(36 * 8 + (ui->trace_pct >= 100 ? 8 : 0), 0, buf,
             hot ? C_LRED : C_WHITE);
}

/* Double-line box on columns 0 and 27, rows 1 and 21. */
static void draw_frame(const Shell *sh)
{
    int color = C_LBLUE;
    int i;

    if (sh->ui.alert_ticks && ((sh->ui.alert_ticks / 6) & 1)) {
        color = sh->ui.alert_color;
    }
    for (i = 0; i < 2; ++i) {
        int in = 2 + i * 3;

        gfx_rect(in, 8 + in, 224 - in * 2, 1, color);          /* top    */
        gfx_rect(in, 176 - in - 1, 224 - in * 2, 1, color);    /* bottom */
        gfx_rect(in, 8 + in, 1, 168 - in * 2, color);          /* left   */
        gfx_rect(224 - in - 1, 8 + in, 1, 168 - in * 2, color);/* right  */
    }
}

static void draw_slot(const Shell *sh, int slot, int row)
{
    static const char *cond[3] = { "MINT", "FAIR", "JUNK" };
    char buf[32];
    int sel = sh->ui.slot == slot;
    int fg = sel ? C_BLACK : C_WHITE;
    int bg = sel ? C_LBLUE : C_BLACK;

    if (slot == UI_SLOT_DECK) {
        snprintf(buf, sizeof buf, "0 DECK   T%d ", sh->cfg.deck_tier);
        gfx_cells(28, row, buf, fg, bg);
        snprintf(buf, sizeof buf, "  %s CPU%d", cond[sh->cfg.deck_condition],
                 sh->cfg.deck_cpu);
        gfx_cells(28, row + 1, buf,
                  sh->cfg.deck_condition == BJ_COND_JUNK ? C_LRED : C_MGREY,
                  C_BLACK);
    } else {
        const UiRunner *r = &sh->ui.crew[slot - 1];
        int pct = r->hp_max ? r->hp * 100 / r->hp_max : 0;
        int color = pct > 50 ? C_LGREEN : pct > 25 ? C_YELLOW : C_LRED;

        snprintf(buf, sizeof buf, "%d %-5s%2d/%-2d", slot, r->name, r->hp,
                 r->hp_max);
        gfx_cells(28, row, buf, fg, bg);
        /* No hp_max means nobody is in the slot. */
        snprintf(buf, sizeof buf, " %-6s",
                 r->hp || !r->hp_max ? r->intent : "DOWN");
        gfx_cells(28, row + 1, buf,
                  r->hp ? C_CYAN : r->hp_max ? C_LRED : C_DGREY, C_BLACK);
        bar(35 * 8 + 4, (row + 1) * 8, 34, r->hp, r->hp_max, color);
    }
}

static void draw_right(const Shell *sh)
{
    static const char *tab[UI_MODE_COUNT] = {
        "[C] DOSSIER ", "[H] HACK    ", "[M] MAP     ", "[V] CAM     "
    };
    int i;

    gfx_rect(224, 8, 96, 168, C_BLACK);
    gfx_cells(28, 1, "   SQUAD    ", C_WHITE, C_BLUE);
    for (i = 0; i < UI_SLOT_COUNT; ++i) {
        draw_slot(sh, i, 2 + i * 2);
    }
    gfx_cells(28, 15, "    MODE    ", C_WHITE, C_BLUE);
    for (i = 0; i < UI_MODE_COUNT; ++i) {
        int on = sh->ui.mode == i;

        gfx_cells(28, 16 + i, tab[i], on ? C_BLACK : C_LBLUE,
                  on ? C_LBLUE : C_BLACK);
    }
    if (sh->ui.mode != UI_MODE_HACK && sh->phase == PHASE_RUN) {
        gfx_cells(28, 21, "HACK PAUSED ", C_YELLOW, C_BLACK);
    }
}

static void draw_bottom(const Shell *sh)
{
    const UiState *ui = &sh->ui;
    char buf[32];
    int hot = ui->heat_pct >= 70;
    int i;

    gfx_rect(0, 176, SCREEN_W, 8, C_BLUE);
    gfx_text(0, 176, "MU", C_WHITE);
    bar(2 * 8, 176, 34, ui->mu_used, ui->mu_max, C_CYAN);
    snprintf(buf, sizeof buf, "%u/%u", ui->mu_used, ui->mu_max);
    gfx_text(6 * 8 + 4, 176, buf, C_WHITE);   /* room for "40/40" */
    gfx_text(12 * 8, 176, "HEAT", hot ? C_LRED : C_WHITE);
    bar(16 * 8, 176, 38, ui->heat_pct, 100, hot ? C_LRED : C_ORANGE);
    snprintf(buf, sizeof buf, "%u%%", ui->heat_pct);
    gfx_text(21 * 8, 176, buf, C_WHITE);
    snprintf(buf, sizeof buf, "%s:%u",
             sh->cool_label ? sh->cool_label : "COOL", ui->cool);
    gfx_text(27 * 8, 176, buf, C_LGREEN);
    snprintf(buf, sizeof buf, "%s:%u",
             sh->cap_label ? sh->cap_label : "CAP", ui->cap);
    gfx_text(34 * 8, 176, buf, C_YELLOW);

    gfx_rect(0, 184, SCREEN_W, 16, C_BLACK);
    for (i = 0; i < UI_LOG_LINES; ++i) {
        gfx_text(0, 184 + i * 8, ui->log[i],
                 i == UI_LOG_LINES - 1 ? C_LGREEN : C_LBLUE);
    }
}

void draw_rails(const Shell *sh)
{
    gfx_noclip();
    gfx_rect(0, 8, 224, 8, C_BLACK);       /* frame cells, around the pane */
    gfx_rect(0, 168, 224, 8, C_BLACK);
    gfx_rect(0, 16, 8, 152, C_BLACK);
    gfx_rect(216, 16, 8, 152, C_BLACK);
    draw_top(sh);
    draw_frame(sh);
    draw_right(sh);
    draw_bottom(sh);
}
