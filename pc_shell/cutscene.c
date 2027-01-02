/* The cutscenes' player. See cutscene.h. */
#include "cutscene.h"

#ifdef CAM_SCENES

#include <string.h>

#include "card.h"
#include "gfx.h"
#include "hud.h"
#include "portrait.h"
#include "ui_keys.h"

#define FADE      20         /* ticks a picture takes to come up            */
#define NAME_Y    149
#define TEXT_Y    161
#define STEP      9          /* from line to line                           */
#define FACE_X    8
#define FACE_Y    155
#define PICK_Y    150
#define PICK_W    148
#define PICK_H    44

static const Beat *beats(const Cutscene *s, uint8_t *n)
{
    const Reel *r = &REELS[s->reel];

    *n = s->branch ? r->thens[s->branch - 1] : r->beats;
    return s->branch ? r->then[s->branch - 1] : r->beat;
}

static const Beat *now(const Cutscene *s)
{
    uint8_t n;
    const Beat *b = beats(s, &n);

    return &b[s->beat < n ? s->beat : n - 1];
}

int cut_lines(const Beat *b, const char *handle,
              char out[REEL_LINES][REEL_COLS + 1])
{
    const char *p = b->text;
    int line = 0, at = 0;

    memset(out, 0, (size_t)REEL_LINES * (REEL_COLS + 1));
    while (*p) {
        char word[REEL_COLS + CAM_NAME_LEN + 1];
        size_t n = 0;

        while (*p && *p != ' ') {
            if (*p == '@') {
                memcpy(word + n, handle, strlen(handle));
                n += strlen(handle);
            } else {
                word[n++] = *p;
            }
            ++p;
            if (n > REEL_COLS) {
                return 0;
            }
        }
        while (*p == ' ') {
            ++p;
        }
        if (at && at + 1 + (int)n > REEL_COLS) {
            ++line;
            at = 0;
        }
        if (line >= REEL_LINES) {
            return 0;
        }
        if (at) {
            out[line][at++] = ' ';
        }
        memcpy(out[line] + at, word, n);
        at += (int)n;
    }
    return line + 1;
}

/* How many letters there are in all, and how many have been typed. */
static int letters(const Cutscene *s)
{
    char text[REEL_LINES][REEL_COLS + 1];
    int i, n = 0;

    cut_lines(now(s), s->handle, text);
    for (i = 0; i < REEL_LINES; ++i) {
        n += (int)strlen(text[i]);
    }
    return n;
}

static int typed(const Cutscene *s)
{
    return s->typed * 2 / 3;
}

void cut_start(Cutscene *s, uint8_t reel, const Campaign *c)
{
    memset(s, 0, sizeof *s);
    s->reel = reel;
    s->chosen = reel_chosen(c, reel);
    s->vows = c->vows;
    memcpy(s->handle, c->netrunner.handle, sizeof s->handle);
    s->handle[sizeof s->handle - 1] = 0;
}

static void show(Cutscene *s, uint8_t branch, uint8_t beat)
{
    uint8_t before = now(s)->shot;

    s->branch = branch;
    s->beat = beat;
    s->asking = 0;
    s->typed = 0;
    if (now(s)->shot != before) {
        s->age = 0;
    }
}

/* Past the last beat of a branch. */
static void run_out(Cutscene *s)
{
    if (s->branch || !REELS[s->reel].pick[0]) {
        s->done = 1;
    } else if (s->chosen) {
        show(s, s->chosen, 0);
    } else {
        s->asking = 1;
        s->at = 0;
        s->typed = 0;
    }
}

static uint8_t choose(Cutscene *s)
{
    if (s->typed < CUT_GUARD) {              /* still hammering the button */
        return 0;
    }
    s->chosen = (uint8_t)(s->at + 1);
    show(s, s->chosen, 0);
    return s->chosen;
}

uint8_t cut_key(Cutscene *s, int key)
{
    const Beat *b;
    uint8_t n, next = (uint8_t)(s->beat + 1);

    if (s->done) {
        return 0;
    }
    b = beats(s, &n);
    while (next < n && !reel_says(b[next].voice, s->vows)) {
        ++next;                              /* it went the other way */
    }
    if (s->asking) {
        if (key == UI_LEFT || key == UI_UP) {
            s->at = 0;
        } else if (key == UI_RIGHT || key == UI_DOWN) {
            s->at = 1;
        } else if (key == UI_OK) {
            return choose(s);
        }
        return 0;                            /* there is no way round it */
    }
    if (key == UI_BACK) {
        if (!s->branch && !s->chosen && REELS[s->reel].pick[0]) {
            s->beat = (uint8_t)(n - 1);
            s->age = FADE;
            run_out(s);
        } else {
            s->done = 1;
        }
    } else if (key == UI_OK) {
        if (typed(s) < letters(s)) {
            s->typed = 9999;
        } else if (next < n) {
            show(s, s->branch, next);
        } else {
            run_out(s);
        }
    }
    return 0;
}

static int pick_x(int i)
{
    return i ? CUT_W - 8 - PICK_W : 8;
}

static int pick_at(int x, int y)
{
    int i;

    for (i = 0; i < 2; ++i) {
        if (x >= pick_x(i) && x < pick_x(i) + PICK_W && y >= PICK_Y &&
            y < PICK_Y + PICK_H) {
            return i;
        }
    }
    return -1;
}

void cut_hover(Cutscene *s, int x, int y)
{
    int i = pick_at(x, y);

    if (s->asking && i >= 0) {
        s->at = (uint8_t)i;
    }
}

uint8_t cut_click(Cutscene *s, int x, int y)
{
    if (s->asking && pick_at(x, y) < 0) {
        return 0;
    }
    cut_hover(s, x, y);
    return cut_key(s, UI_OK);
}

void cut_tick(Cutscene *s)
{
    if (s->typed < 9999) {
        ++s->typed;
    }
    if (s->age < 9999) {
        ++s->age;
    }
}

/* --- drawing -------------------------------------------------------------- */

static const uint8_t ink[SAY_COUNT] = {
    C_LGREY, C_CYAN, C_YELLOW, C_LRED, C_LRED, C_LBLUE, C_LGREEN, C_PURPLE,
    C_LGREY
};

/* The picture comes up a dot in sixteen at a time. */
static void fade(int age)
{
    static const uint8_t order[16] = {
        0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5
    };
    int x, y, upto = age * 16 / FADE;

    for (y = 0; y < CUT_H && upto < 16; ++y) {
        for (x = 0; x < CUT_W; ++x) {
            if (order[(y & 3) * 4 + (x & 3)] >= upto) {
                gfx_fb[y][x] = C_BLACK;
            }
        }
    }
}

static void draw_words(const Cutscene *s, uint32_t clock)
{
    const Beat *b = now(s);
    char text[REEL_LINES][REEL_COLS + 1];
    int n = cut_lines(b, s->handle, text), left = typed(s), i, x = 50;
    int y = TEXT_Y, who = SAY_WHO(b->voice);

    if (who == SAY_NOBODY) {
        x = (CUT_W - REEL_COLS * 8) / 2;
        y = CUT_H + (200 - CUT_H - n * STEP) / 2 + 1;
    } else {
        static const char *const full[2] = { "MAMA ZERA", "MR. ZERO" };
        const char *name = who == SAY_YOU ? s->handle : reel_voice(b->voice);

        portrait_draw(FACE_X, FACE_Y, name,
                      who == SAY_YOU ? FACE_RUNNER : FACE_FIXER, 1, ink[who],
                      0);
        gfx_text(x, NAME_Y, who == SAY_ZERA || who == SAY_ZERO
                                ? full[who - SAY_ZERA] : name, ink[who]);
    }
    for (i = 0; i < n && left > 0; ++i) {
        int len = (int)strlen(text[i]);

        if (left < len) {
            text[i][left] = 0;
        }
        left -= len;
        gfx_text(x, y + i * STEP, text[i],
                 who == SAY_NOBODY ? C_LGREY : C_WHITE);
    }
    if (left >= 0 && typed(s) >= letters(s) && clock / 20 % 2) {
        hud_icon(308, 189, IC_PLAY, 1, C_YELLOW);
    }
    if (!s->beat && !s->branch) {
        ui_tiny(CUT_W - 4 - ui_tiny_wide("ESC SKIPS", 9), CUT_H + 4, C_MGREY,
                "ESC SKIPS");
    }
}

static void draw_picks(const Cutscene *s)
{
    const Reel *r = &REELS[s->reel];
    int i;

    for (i = 0; i < 2; ++i) {
        int x = pick_x(i), on = s->at == i;
        int w = (int)strlen(r->pick[i]) * 8;

        gfx_rect(x, PICK_Y, PICK_W, PICK_H, on ? C_BLUE : C_BLACK);
        hud_box(x, PICK_Y, PICK_W, PICK_H, on ? C_YELLOW : C_MGREY);
        gfx_text(x + (PICK_W - w) / 2, PICK_Y + 9, r->pick[i],
                 on ? C_WHITE : C_CYAN);
        w = ui_tiny_wide(r->means[i], (int)strlen(r->means[i]));
        ui_tiny(x + (PICK_W - w) / 2, PICK_Y + 27, on ? C_YELLOW : C_LGREY,
                "%s", r->means[i]);
    }
}

void cut_draw(const Cutscene *s, uint32_t clock)
{
    gfx_noclip();
    gfx_clip(0, 0, CUT_W, CUT_H);
    cut_picture(now(s)->shot, s->handle, clock);
    gfx_noclip();
    fade(s->age);
    gfx_rect(0, CUT_H, CUT_W, 200 - CUT_H, C_BLACK);
    gfx_rect(0, CUT_H, CUT_W, 1, s->asking ? C_YELLOW
                                             : ink[SAY_WHO(now(s)->voice)]);
    if (s->asking) {
        draw_picks(s);
    } else {
        draw_words(s, clock);
    }
}

#endif
