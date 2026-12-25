/* The 26x19 Primary Detail Pane: Bit Jumper and the placeholder views. */
#include <stdio.h>
#include <string.h>

#include "gfx.h"
#include "shell.h"

/* Netrunner, multicolour style: 12x21 double-wide pixels.
 * c = cyan, b = light blue, w = white. */
static const char *runner_top[13] = {
    "....bbbb....",
    "...bbbbbb...",
    "..bbbbccc...",
    "..bbbcwwwc..",
    "..bbbbccc...",
    "...bbbbb....",
    "....cc......",
    "...bccb.....",
    "..bbccbb....",
    ".cbbcccbcc..",
    ".cbbccccccww",
    ".cbbccc...w.",
    "..bbbbbb...."
};

static const char *runner_legs[3][8] = {
    { "...ccccc....", "...cc.cc....", "..cc...cc...", "..cc....cc..",
      ".cc.....cc..", ".cc......cc.", "cc.......cc.", "ww.......ww." },
    { "...ccccc....", "....cccc....", "....ccc.....", "...cccc.....",
      "...cc.cc....", "...cc..c....", "....cc......", "....www....." },
    { "...ccccc....", "...cc.cccc..", "..cc.....cc.", ".cc......cc.",
      ".cc.....ww..", "ww..........", "............", "............" }
};

static void ptext(int x, int y, const char *s, int color)
{
    gfx_text(PANE_X + x, PANE_Y + y, s, color);
}

static void prect(int x, int y, int w, int h, int color)
{
    gfx_rect(PANE_X + x, PANE_Y + y, w, h, color);
}

static void centred(int y, const char *s, int color)
{
    int w = (int)strlen(s) * 8;
    int x = (BJ_PANE_W - w) / 2;

    prect(x - 2, y - 2, w + 4, 12, C_BLACK);
    ptext(x, y, s, color);
}

static unsigned hash2(unsigned a, unsigned b)
{
    unsigned h = a * 374761393u + b * 668265263u;

    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* burst > 0 scatters the pixels: the wipe-out dissolve. */
static void draw_runner(int x, int top, int frame, int burst)
{
    int row, col;

    for (row = 0; row < BJ_SPRITE_H; ++row) {
        const char *line = row < 13 ? runner_top[row]
                                    : runner_legs[frame][row - 13];

        for (col = 0; col < 12; ++col) {
            int color, px = x + col * 2, py = top + row;

            switch (line[col]) {
            case 'c': color = C_CYAN;  break;
            case 'b': color = C_LBLUE; break;
            case 'w': color = C_WHITE; break;
            default: continue;
            }
            if (burst) {
                unsigned h = hash2((unsigned)col, (unsigned)row);

                if ((int)(h % 40u) < burst) {
                    continue;
                }
                px += ((int)((h >> 8) % 7u) - 3) * burst / 4;
                py += ((int)((h >> 16) % 7u) - 3) * burst / 4;
            }
            prect(px, py, 2, 1, color);
        }
    }
}

static void draw_graticule(void)
{
    int x, y;
    int offset = bj.scroll_px % 16;

    for (y = 10; y < BJ_PANE_H; y += 16) {
        for (x = 0; x < BJ_PANE_W; x += 4) {
            prect(x, y, 1, 1, C_DGREY);
        }
    }
    for (x = 16 - offset; x < BJ_PANE_W; x += 16) {
        for (y = 2; y < BJ_PANE_H; y += 4) {
            prect(x, y, 1, 1, C_DGREY);
        }
    }
}

/* Surface height at a pane column, or -1 past the end of the bus. */
static int trace_y(int x)
{
    int cell = (bj.scroll_px + x) / BJ_CELL_W;

    if (cell >= bj.cell_count) {
        return -1;
    }
    return (bj.segments[cell] & BJ_CELL_HIGH) ? BJ_Y_HIGH : BJ_Y_LOW;
}

static void draw_trace(void)
{
    int x;
    int prev = trace_y(0);

    for (x = 0; x < BJ_PANE_W; ++x) {
        int y = trace_y(x);

        if (y < 0) {
            break;
        }
        prect(x, y, 1, 1, C_WHITE);
        prect(x, y + 1, 1, 2, C_YELLOW);
        if (prev >= 0 && y != prev) {
            /* A crisp 2px edge, on the plateau side of the step. */
            int edge = y > prev ? x - 2 : x;

            prect(edge, BJ_Y_HIGH, 2, BJ_Y_LOW - BJ_Y_HIGH + 3, C_YELLOW);
            prect(edge, BJ_Y_HIGH, 2, 1, C_WHITE);
        }
        prev = y;
    }
}

static void draw_wall(int x)
{
    int row;
    int top = BJ_Y_HIGH - BJ_WALL_H;

    prect(x, top, BJ_WALL_W, BJ_WALL_H, C_LRED);
    for (row = 3; row < BJ_WALL_H; row += 4) {
        prect(x, top + row, BJ_WALL_W, 1, C_RED);
    }
    for (row = 0; row < BJ_WALL_H; row += 4) {
        prect(x + ((row & 4) ? 1 : 4), top + row, 1, 3, C_RED);
    }
}

static void draw_cartridge(int x, uint16_t clock)
{
    static const char *letters[5] = {
        "##..###.#..#", "#.#..#..##.#", "##...#..#.##",
        "#.#..#..#..#", "##..###.#..#"
    };
    int top = BJ_Y_HIGH - 18;
    int row, col;

    prect(x, top, 16, 15, (clock / 12) & 1 ? C_WHITE : C_LGREEN);
    prect(x + 1, top + 1, 14, 13, C_GREEN);
    prect(x + 2, top + 3, 12, 9, C_BLACK);
    for (row = 0; row < 5; ++row) {
        for (col = 0; col < 12; ++col) {
            if (letters[row][col] == '#') {
                prect(x + 2 + col, top + 5 + row, 1, 1, C_LGREEN);
            }
        }
    }
    for (col = 3; col < 13; col += 3) {
        prect(x + col, top + 15, 2, 3, C_LGREEN);
    }
}

static void draw_shield(int x, int top, uint16_t clock)
{
    /* Dotted octagon around the sprite, slowly rotating. */
    static const signed char ring[][2] = {
        { 7, -1 }, { 11, -1 }, { 15, -1 }, { 19, 1 }, { 22, 4 }, { 24, 8 },
        { 24, 12 }, { 22, 16 }, { 19, 19 }, { 15, 21 }, { 11, 21 },
        { 7, 21 }, { 3, 19 }, { 0, 16 }, { -2, 12 }, { -2, 8 }, { 0, 4 },
        { 3, 1 }
    };
    int i;

    for (i = 0; i < (int)(sizeof ring / sizeof ring[0]); ++i) {
        if (((i + clock / 6) % 3) != 0) {
            int y = top + ring[i][1];

            prect(x + ring[i][0], y < 0 ? 0 : y, 2, 1,
                  (i & 1) ? C_LGREEN : C_GREEN);
        }
    }
}

static const char *fail_text(uint8_t reason)
{
    switch (reason) {
    case BJ_FAIL_DROPPED_0V: return "FLATLINE: DROPPED 0V";
    case BJ_FAIL_HIT_WALL:   return "FLATLINE: FIREWALL";
    case BJ_FAIL_HIT_ICE:    return "FLATLINE: ICE";
    case BJ_FAIL_JACKED_OUT: return "JACKED OUT";
    default:                 return ".BIN CAPTURED";
    }
}

static void draw_status(const Shell *sh)
{
    char buf[40];
    int i, pct, done_w;

    snprintf(buf, sizeof buf, "SEC%d", bj.cfg.sec_level);
    ptext(2, 1, buf, C_MGREY);
    snprintf(buf, sizeof buf, "%s",
             bj.cfg.context == BJ_CTX_LIVE_HACK ? "LIVE-HACK" : "PRE-SCOUT");
    ptext(BJ_PANE_W - 2 - (int)strlen(buf) * 8, 1, buf,
          bj.cfg.context == BJ_CTX_LIVE_HACK ? C_LRED : C_CYAN);

    ptext(2, 130, "ECC", bj.shield ? C_LGREEN : C_DGREY);
    ptext(42, 130, "HOP", bj.air_hops_max ? C_CYAN : C_DGREY);
    for (i = 0; i < bj.air_hops_max; ++i) {
        prect(70 + i * 7, 132, 5, 5, i < bj.air_hops ? C_CYAN : C_DGREY);
    }
    ptext(96, 130, "PULSE", C_MGREY);
    snprintf(buf, sizeof buf, "%u/%u", (unsigned)bj_result.pulses_crossed,
             (unsigned)bj_result.total_pulses);
    ptext(BJ_PANE_W - 2 - (int)strlen(buf) * 8, 130, buf, C_LGREY);

    pct = bj_result.total_pulses
              ? bj_result.pulses_crossed * 100 / bj_result.total_pulses : 0;
    if (pct > 100) {
        pct = 100;
    }
    ptext(2, 142, "BIN", C_GREEN);
    done_w = 140 * pct / 100;
    prect(30, 143, 140, 5, C_DGREY);
    prect(30, 143, done_w, 5, C_LGREEN);
    snprintf(buf, sizeof buf, "%3d%%", pct);
    ptext(BJ_PANE_W - 34, 142, buf, C_LGREY);
    (void)sh;
}

static void draw_hack(const Shell *sh)
{
    char buf[40];
    int i, x, top, frame, burst = 0;
    int wiped = bj_result.done && !bj_result.reached_bin &&
                bj_result.fail_reason != BJ_FAIL_JACKED_OUT;

    draw_graticule();
    ptext(2, BJ_Y_HIGH - 11, "+5V", C_MGREY);
    ptext(2, BJ_Y_LOW + 6, "0V", C_MGREY);
    draw_trace();

    for (i = bj.scroll_px / BJ_CELL_W;
         i < bj.cell_count && i * BJ_CELL_W - bj.scroll_px < BJ_PANE_W; ++i) {
        x = i * BJ_CELL_W - bj.scroll_px;
        if (bj.segments[i] & BJ_CELL_WALL) {
            draw_wall(x + BJ_WALL_DX);
        }
        if (bj.segments[i] & BJ_CELL_BIN) {
            draw_cartridge(x, sh->clock);
        }
    }

    for (i = 0; i < BJ_MAX_BOLTS; ++i) {
        if (bj.bolts[i].active) {
            prect(bj.bolts[i].x, bj.bolts[i].y, BJ_BOLT_W, 2, C_CYAN);
            prect(bj.bolts[i].x + BJ_BOLT_W, bj.bolts[i].y, 2, 2, C_WHITE);
        }
    }

    top = (bj.y >> 8) - BJ_SPRITE_H;
    if (!bj.grounded) {
        frame = 2;
    } else if (sh->phase == PHASE_RUN) {
        frame = (bj.scroll_px / 8) & 1;
    } else {
        frame = 0;
    }
    if (wiped) {
        burst = sh->phase_ticks < 40 ? 1 + sh->phase_ticks : 40;
    }
    draw_runner(BJ_ANCHOR_X, top, frame, burst);
    if (bj.shield && !wiped) {
        draw_shield(BJ_ANCHOR_X, top, sh->clock);
    }
    if (sh->puff_ticks) {
        for (i = 0; i < 6; ++i) {
            unsigned h = hash2((unsigned)i, sh->puff_ticks);

            prect(BJ_ANCHOR_X + 4 + (int)(h % 12u),
                  top + BJ_SPRITE_H + (int)((h >> 8) % 6u), 2, 2,
                  (i & 1) ? C_WHITE : C_LGREY);
        }
    }

    draw_status(sh);

    if (sh->phase == PHASE_READY) {
        centred(20, "BIT JUMPER", C_YELLOW);
        if ((sh->clock / 25) & 1) {
            centred(82, "JUMP TO JACK IN", C_WHITE);
        }
        centred(96, "F:PULSE  ESC:OUT", C_MGREY);
    } else if (sh->phase == PHASE_RESULT && sh->phase_ticks > 20) {
        prect(12, 58, 184, 72, bj_result.reached_bin ? C_GREEN : C_RED);
        prect(13, 59, 182, 70, C_BLACK);
        centred(64, fail_text(bj_result.fail_reason),
                bj_result.reached_bin ? C_LGREEN : C_LRED);
        snprintf(buf, sizeof buf, "WAVE BONUS %+d",
                 bj_result.wave_skill_bonus);
        centred(78, buf, C_YELLOW);
        snprintf(buf, sizeof buf, "D20:%d  %d VS DC%d", sh->roll_d20,
                 sh->roll_total, sh->roll_dc);
        centred(92, buf, C_WHITE);
        centred(106, sh->roll_ok ? "NODE BREACHED" : "ACCESS DENIED",
                sh->roll_ok ? C_LGREEN : C_LRED);
        if (sh->phase_ticks > RESTART_DELAY) {
            centred(118, "JUMP TO RETRY", C_MGREY);
        }
    }
}

static void draw_dossier(const Shell *sh)
{
    char buf[40];
    int slot = sh->ui.slot;

    ptext(8, 8, "DOSSIER", C_YELLOW);
    prect(8, 18, 192, 1, C_DGREY);
    if (slot == UI_SLOT_DECK) {
        static const char *cond[3] = { "MINT", "WORN", "JUNK" };

        ptext(8, 28, "CYBERDECK", C_CYAN);
        snprintf(buf, sizeof buf, "TIER %d  %s", sh->cfg.deck_tier,
                 cond[sh->cfg.deck_cond]);
        ptext(8, 44, buf, C_WHITE);
        snprintf(buf, sizeof buf, "CPU %d", sh->cfg.deck_cpu);
        ptext(8, 56, buf, C_WHITE);
        snprintf(buf, sizeof buf, "MEMORY %d/%d MU", sh->ui.mu_used,
                 sh->ui.mu_max);
        ptext(8, 68, buf, C_WHITE);
    } else {
        const UiRunner *r = &sh->ui.crew[slot - 1];

        ptext(8, 28, r->name, C_CYAN);
        snprintf(buf, sizeof buf, "HP %d/%d", r->hp, r->hp_max);
        ptext(8, 44, buf, C_WHITE);
        snprintf(buf, sizeof buf, "INTENT %s", r->intent);
        ptext(8, 56, buf, C_WHITE);
    }
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

static void draw_map(void)
{
    static const int node[5][2] = {
        { 24, 112 }, { 72, 72 }, { 72, 120 }, { 128, 88 }, { 176, 48 }
    };
    static const int link[5][2] = {
        { 0, 1 }, { 0, 2 }, { 1, 3 }, { 2, 3 }, { 3, 4 }
    };
    int i, t;

    ptext(8, 8, "SUBNET MAP", C_YELLOW);
    for (i = 0; i < 5; ++i) {
        const int *a = node[link[i][0]], *b = node[link[i][1]];

        for (t = 0; t <= 24; ++t) {
            prect(a[0] + (b[0] - a[0]) * t / 24,
                  a[1] + (b[1] - a[1]) * t / 24, 1, 1, C_LBLUE);
        }
    }
    for (i = 0; i < 5; ++i) {
        prect(node[i][0] - 5, node[i][1] - 5, 11, 11,
              i == 4 ? C_LRED : C_CYAN);
        prect(node[i][0] - 3, node[i][1] - 3, 7, 7, C_BLACK);
    }
    ptext(150, 30, "NODE", C_LRED);
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

static void draw_cam(const Shell *sh)
{
    int x, y;

    for (y = 20; y < 130; y += 2) {
        for (x = 4; x < 204; x += 2) {
            unsigned h = hash2((unsigned)(x + y * 211),
                               (unsigned)(sh->clock / 3));

            if ((h & 7u) < 2u) {
                prect(x, y, 2, 1, (h & 8u) ? C_DGREY : C_MGREY);
            }
        }
    }
    ptext(8, 8, "MISSION CAM", C_YELLOW);
    centred(72, "NO SIGNAL", C_WHITE);
    ptext(8, 134, "PLACEHOLDER VIEW", C_DGREY);
}

void draw_pane(const Shell *sh)
{
    gfx_clip(PANE_X, PANE_Y, BJ_PANE_W, BJ_PANE_H);
    prect(0, 0, BJ_PANE_W, BJ_PANE_H, C_BLACK);
    switch (sh->ui.mode) {
    case UI_MODE_HACK:    draw_hack(sh);    break;
    case UI_MODE_DOSSIER: draw_dossier(sh); break;
    case UI_MODE_MAP:     draw_map();       break;
    default:              draw_cam(sh);     break;
    }
    gfx_noclip();
}
