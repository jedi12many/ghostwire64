/* Overlay 4: the title, the options, a new netrunner and loading a game. */
#include <stdio.h>
#include <string.h>

#include "shell64.h"

enum { TITLE, OPTIONS, CREATE };

/* Rows of the create screen. */
enum { C_HANDLE, C_SKILL, C_LEVEL, C_START, C_BACK, C_ROWS };

static uint8_t screen, cursor, difficulty, skill, confirm, asked, rows_on;
static char handle[CAM_NAME_LEN];
static const char *message;

static const char *const difficulty_name[DIFF_COUNT] = {
    "EASY", "NORMAL", "HARD", "CYBERPSYCHOSIS"
};

static void item(uint8_t x, uint8_t y, uint8_t w, uint8_t n, const char *s,
                 uint8_t color)
{
    field(x, y, w, s, color, n == cursor);
}

static void draw_title(void)
{
    uint8_t i;

    box(5, 2, 30, 9, BLUE);
    put(11, 4, "G H O S T W I R E", CYAN);
    put(16, 6, "/ / 6 4", LRED);
    put(10, 8, "NEW COBALT CITY 2084", MGREY);
    for (i = 6; i < 34; ++i) {
        chr(i, 9, G_TOP, LBLUE);
    }
    item(14, 14, 12, 0, "NEW GAME", WHITE);
    item(14, 15, 12, 1, "LOAD GAME", saved_game ? WHITE : MGREY);
    item(14, 16, 12, 2, "OPTIONS", WHITE);
    put(8, 20, "STICK IN PORT 2, OR KEYS", DGREY);
    field(0, 22, 40, message ? message : "", LRED, 0);
    rows_on = 3;
}

static void draw_options(void)
{
    field(0, 0, 40, "OPTIONS", YELLOW, 1);
    sprintf(line, "DIFFICULTY  < %s >", difficulty_name[difficulty]);
    item(2, 4, 36, 0, line, WHITE);
    sprintf(line, "TITLE MUSIC < %s >", music_off ? "OFF" : "ON");
    item(2, 5, 36, 1, line, WHITE);
    item(2, 7, 36, 2, "< BACK", LBLUE);
    put(2, 11, "STICK IN PORT 2, OR KEYS:", MGREY);
    put(2, 12, "CURSOR AND RETURN", MGREY);
    put(2, 13, "LEFT ARROW OR RUN/STOP: BACK", MGREY);
    put(2, 14, "J M C: JOBS, SHOP, CREW. H: HOME", MGREY);
    rows_on = 3;
}

static void draw_create(void)
{
    field(0, 0, 40, "WHO ARE YOU?", YELLOW, 1);
    put(2, 2, "YOU ARE THE NETRUNNER. YOU WATCH", CYAN);
    put(2, 3, "FROM THE VAN AND HACK. YOUR CREW", CYAN);
    put(2, 4, "FIGHTS.", CYAN);
    sprintf(line, "HANDLE  %s%s", handle,
            cursor == C_HANDLE && strlen(handle) < CAM_NAME_LEN - 1 ? "_"
                                                                    : "");
    item(2, 7, 36, C_HANDLE, line, WHITE);
    sprintf(line, "EDGE        < %s >",
            skill == BJ_SKILL_RIG_JOCKEY ? "RIG-JOCKEY" : "STABILIZER");
    item(2, 8, 36, C_SKILL, line, WHITE);
    sprintf(line, "DIFFICULTY  < %s >", difficulty_name[difficulty]);
    item(2, 9, 36, C_LEVEL, line, WHITE);
    item(2, 11, 36, C_START,
         confirm ? "AGAIN: ERASE THE OLD GAME" : "JACK IN", LGREEN);
    item(2, 12, 36, C_BACK, "< BACK", LBLUE);
    rows_on = C_ROWS;

    field(0, 22, 40,
          cursor == C_HANDLE ? "TYPE ONE, OR LEFT/RIGHT TO PICK ONE."
          : cursor == C_SKILL
              ? (skill == BJ_SKILL_RIG_JOCKEY
                     ? "RIG-JOCKEY: +40 THRUST FUEL"
                     : "CARRIER STABILIZER: WIDER PLATEAUS")
          : saved_game ? "A NEW GAME REPLACES THE SAVED ONE." : "",
          cursor > C_SKILL ? LRED : WHITE, 0);
}

static void change_screen(uint8_t to)
{
    screen = to;
    cursor = 0;
    confirm = 0;
    message = 0;
    cls();
}

/* Ready-made handles, for those with only a stick. */
static void next_handle(int8_t by)
{
    static const char *const names[8] = {
        "ZERO", "NULLBYTE", "PHANTOM", "VECTOR", "GLITCH", "CIPHER",
        "WRAITH", "SECTOR7"
    };
    int8_t i;

    for (i = 0; i < 8 && strcmp(names[i], handle); ++i) {
    }
    i = i == 8 ? (int8_t)(by > 0 ? 0 : 7) : (int8_t)((i + 8 + by) % 8);
    strcpy(handle, names[i]);
}

static void adjust(int8_t step)
{
    if (screen == OPTIONS && cursor == 0) {
        difficulty = (uint8_t)((difficulty + DIFF_COUNT + step) % DIFF_COUNT);
    } else if (screen == OPTIONS && cursor == 1) {
        music_off = !music_off;
        music(theme());
    } else if (screen == CREATE && cursor == C_HANDLE) {
        next_handle(step);
    } else if (screen == CREATE && cursor == C_SKILL) {
        skill = skill == BJ_SKILL_RIG_JOCKEY ? BJ_SKILL_CARRIER_STAB
                                             : BJ_SKILL_RIG_JOCKEY;
    } else if (screen == CREATE && cursor == C_LEVEL) {
        difficulty = (uint8_t)((difficulty + DIFF_COUNT + step) % DIFF_COUNT);
    }
}

static void start(void)
{
    campaign_new(&camp, handle[0] ? handle : "ZERO", skill, difficulty,
                 (uint16_t)(VREG(0x12) | ((uint16_t)frame_count << 8)));
    memset(log_text, 0, sizeof log_text);
    say("WELCOME TO THE DEAD DROP, %s.", camp.netrunner.handle);
    say("HIRE A CREW. THEN TAKE A JOB.");
    cls();
    save_now();
}

/* 1 when a game is under way. */
static uint8_t activate(void)
{
    uint8_t got;

    if (screen == TITLE) {
        if (cursor == 0) {
            handle[0] = 0;
            change_screen(CREATE);
        } else if (cursor == 2) {
            change_screen(OPTIONS);
        } else {
            put(14, 24, " LOADING... ", LGREY);
            got = load_game();
            fill(14, 24, 12, G_SPACE, BLACK);
            if (got == CAM_LOAD_OK) {
                memset(log_text, 0, sizeof log_text);
                say("WELCOME BACK, %s.", camp.netrunner.handle);
                return 1;
            }
            message = got == LOAD_NO_FILE ? "         NOTHING TO LOAD"
                                          : "         SAVE IS UNREADABLE";
        }
    } else if (screen == OPTIONS) {
        if (cursor == 2) {
            change_screen(TITLE);
        } else {
            adjust(1);
        }
    } else if (cursor == C_HANDLE) {
        ++cursor;
    } else if (cursor == C_BACK) {
        change_screen(TITLE);
    } else if (cursor == C_START) {
        if (saved_game && !confirm) {
            confirm = 1;
        } else {
            start();
            return 1;
        }
    } else {
        adjust(1);
    }
    return 0;
}

static uint8_t typing(uint8_t k)
{
    uint8_t len = (uint8_t)strlen(handle);

    if (screen != CREATE || cursor != C_HANDLE) {
        return 0;
    }
    if (k == K_DEL) {
        if (len) {
            handle[len - 1] = 0;
        }
        return 1;
    }
    if ((k >= 'a' && k <= 'z') || (k >= '0' && k <= '9') || k == '-') {
        if (len < CAM_NAME_LEN - 1) {
            handle[len] = (char)k;
            handle[len + 1] = 0;
        }
        return 1;
    }
    return 0;
}

uint8_t end_run(void)
{
    uint8_t k, redraw = 1;

    cls();
    music(theme());
    split_scroll = 0xC8;
    if (!asked) {                /* once: what the game starts with */
        asked = 1;
        difficulty = DIFF_NORMAL;
        skill = BJ_SKILL_CARRIER_STAB;
        saved_game = has_save();
    }
    change_screen(TITLE);
    flush_keys();

    for (;;) {
        if (redraw) {
            if (screen == TITLE) {
                draw_title();
            } else if (screen == OPTIONS) {
                draw_options();
            } else {
                draw_create();
            }
            redraw = 0;
        }
        frame();
        k = get_key();
        if (k == K_NONE) {
            continue;
        }
        redraw = 1;
        if (typing(k)) {
            continue;
        }
        switch (k) {
        case K_UP:
            cursor = (uint8_t)((cursor + rows_on - 1) % rows_on);
            confirm = 0;
            break;
        case K_DOWN:
            cursor = (uint8_t)((cursor + 1) % rows_on);
            confirm = 0;
            break;
        case K_LEFT:
        case K_RIGHT:
            adjust(k == K_LEFT ? -1 : 1);
            break;
        case K_OK:
            if (activate()) {
                fresh_hub = 1;
                return W_HUB;
            }
            break;
        case K_BACK:
        case K_DEL:
            if (screen != TITLE) {
                change_screen(TITLE);
            }
            break;
        default:
            break;
        }
    }
}
