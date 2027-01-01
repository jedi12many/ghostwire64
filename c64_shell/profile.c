/* Plays the C64 build unattended, on the PC, and writes down which function
 * runs after which, so that pager.py can keep together what is used together.
 * Built with gcc -finstrument-functions; see "make c64-layout".
 *
 * The output is 16 bit numbers: addresses as offsets into a table at the end.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hub_ui.h"
#include "bit_jumper_core.h"
#include "gfx.h"
#include "shell64.h"

#define SAVE "build/c64/profile.sav"
#define QUIET __attribute__((no_instrument_function))
#define DASHES 12
#define JOBS 14                  /* the rooms take turns being fought in      */
#define MAX_EVENTS 60000000u

static void *where[4096];
static unsigned count;
static unsigned short *event, stack[256];
static unsigned events, depth;
static int on;
static HubApp app;

static QUIET unsigned short number(void *f)
{
    static unsigned short hash[16384];
    unsigned h = (unsigned)((size_t)f >> 2) * 2654435761u >> 18;

    while (hash[h]) {
        if (where[hash[h]] == f) {
            return hash[h];
        }
        h = (h + 1) & 16383;
    }
    where[++count] = f;
    return hash[h] = (unsigned short)count;
}

static QUIET void now(unsigned short n)
{
    if (on && events < MAX_EVENTS && (!events || event[events - 1] != n)) {
        event[events++] = n;
    }
}

QUIET void __cyg_profile_func_enter(void *f, void *from)
{
    (void)from;
    stack[++depth] = number(f);
    now(stack[depth]);
}

QUIET void __cyg_profile_func_exit(void *f, void *from)
{
    (void)f;
    (void)from;
    --depth;
    now(stack[depth]);
}

/* In place of the assembly, which stays in memory and so does not count.
 * Nothing is drawn, but draw64.c still finds out what would have to be. */
const uint8_t gfx_font[65][8] = { { 0x5A } };
const uint8_t chunk_count = 20;
const unsigned duel_page = 0, dash_page = 0;
uint8_t gfx_sum[4], gfx_polite, gfx_now, gfx_drawn;
uint8_t spr_on, spr_hi, spr_big, spr_multi, spr_wide, reu_at;
uint8_t spr_x[8], spr_y[8], spr_ink[8];
uint8_t spr_key[8], spr_bar[8];

uint8_t blk_col, blk_row, blk_cols, blk_rows;
unsigned blk_page;

QUIET void gfx_mix(const void *what, unsigned len)
{
    const uint8_t *p = what;

    while (len--) {
        gfx_sum[0] = (uint8_t)(gfx_sum[0] + *p++);
        gfx_sum[1] = (uint8_t)(gfx_sum[1] * 3 ^ gfx_sum[0]);
        gfx_sum[2] = (uint8_t)(gfx_sum[2] + gfx_sum[1]);
    }
}
QUIET void spr_show(void) { }
QUIET void gfx_touch(uint8_t row) { (void)row; }
QUIET void reu_get(void *to, unsigned page, unsigned len)
{
    (void)to; (void)page; (void)len;
}
QUIET void reu_put(const void *from, unsigned page, unsigned len)
{
    (void)from; (void)page; (void)len;
}
QUIET void gfx_block(uint8_t way) { (void)way; }
QUIET void gfx_fill(const uint8_t *t, uint8_t c) { (void)t; (void)c; }
QUIET void gfx_clip(int x, int y, int w, int h)
{
    (void)x; (void)y; (void)w; (void)h;
}
QUIET void gfx_noclip(void) { }
QUIET void gfx_px(int x, int y, int c) { (void)x; (void)y; (void)c; }
QUIET void gfx_rect(int x, int y, int w, int h, int c)
{
    (void)x; (void)y; (void)w; (void)h; (void)c;
}
QUIET void gfx_text(int x, int y, const char *s, int c)
{
    (void)x; (void)y; (void)s; (void)c;
}
QUIET void gfx_cells(int x, int y, const char *s, int f, int b)
{
    (void)x; (void)y; (void)s; (void)f; (void)b;
}
QUIET void gfx_glyph(int x, int y, const uint8_t *b, int s, int c)
{
    (void)x; (void)y; (void)b; (void)s; (void)c;
}
QUIET void gfx_cell_put(int x, int y, const uint8_t *b, uint8_t c)
{
    (void)x; (void)y; (void)b; (void)c;
}

/* These stand in for main64.c's, and count as them. */
static uint8_t pad_bit(uint8_t code)
{
    return code;
}

static void press(uint8_t code)
{
    pad_bit(code);
}

static void read_held(void)
{
    pad_bit(64);
}

static void read_keys(void)
{
    if (app.tick % 8 == 0) {
        press(0);
    }
    read_held();
}

static uint8_t wanted_track(void)
{
    return app.screen == SCR_MISSION && mission_ui_hacking(&app.mission);
}

/* Once round main64.c's loop. */
static QUIET void picture(void)
{
    wanted_track();
    hub_ui_border(&app);
    hub_ui_draw(&app);
    read_keys();
}

/* A picture for every few ticks, as the C64 manages. */
static QUIET void frames(int n)
{
    int i;

    for (i = 0; i < n && app.screen < SCR_COUNT; ++i) {
        hub_ui_tick(&app);
        if (i % 6 == 5) {
            picture();
        }
    }
}

static QUIET void key(int k)
{
    hub_ui_key(&app, k, 0);
    frames(12);
}

/* On to the next of what there is to pick. */
static QUIET void next_pick(void)
{
    int list = app.screen == SCR_MISSION ? app.mission.view != MV_MENU
             : app.screen == SCR_TITLE || app.screen == SCR_CREATE ||
               app.screen == SCR_OPTIONS;

    key(list ? UI_DOWN : UI_RIGHT);
}

static QUIET int choose(const char *text)
{
    int i;

    for (i = 0; i < 40; ++i) {
        const char *row;

        on = 0;
        row = hub_ui_selected(&app);
        on = 1;
        if (strstr(row, text)) {
            key(UI_OK);
            return 1;
        }
        next_pick();
    }
    fprintf(stderr, "no row %s on screen %d\n", text, app.screen);
    return 0;
}

static QUIET void type(char ch)
{
    hub_ui_key(&app, UI_CHAR, ch);
    frames(12);
}

/* For Training: it sees where it is going, and nothing stops it. All the way
 * to their core there is something to draw. */
static QUIET void long_dash(void)
{
    int i, hold = 0;

    frames(30);
    for (i = 0; i < 4000 && app.mission.view == MV_HACK &&
                app.screen == SCR_MISSION; ++i) {
        uint8_t under = (uint8_t)((bj.scroll_px + 50) >> 4);
        uint8_t next = (uint8_t)((bj.scroll_px + 70) >> 4);

        if (!(bj.segments[next] & BJ_CELL_HIGH) ||
            (bj.segments[next] | bj.segments[next + 1]) & BJ_CELL_WALL) {
            hold = 14;
        }
        app.pad_held = 0;
        if (hold || (!bj.grounded && !(bj.segments[under] & BJ_CELL_HIGH) &&
                     bj.fuel > 10)) {
            app.pad_held = BJ_IN_UP;
            hold -= hold > 0;
        }
        app.pad_tapped = i % 40 == 0 ? BJ_IN_UP : 0;
        app.pad_tapped |= i % 32 == 0 ? BJ_IN_FIRE : 0;
        app.pad_tapped |= i % 300 == 77 ? BJ_IN_DOWN
                        : i % 300 == 150 ? BJ_IN_LEFT
                        : i % 300 == 220 ? BJ_IN_RIGHT : 0;
        bj.shield = 1;
        hub_ui_tick(&app);
        if (i % 2 == 0) {
            picture();
        }
    }
}

static QUIET void dash(void)
{
    int i;

    frames(30);
    for (i = 0; i < 4000 && app.mission.view == MV_HACK &&
                app.screen == SCR_MISSION; ++i) {
        app.pad_held = i % 40 < 14 ? BJ_IN_UP : i % 7 == 0 ? BJ_IN_FIRE : 0;
        app.pad_tapped = i % 40 == 0 ? BJ_IN_UP : 0;
        frames(1);
        if (i % 6 == 0) {
            picture();
        }
    }
}

/* A round with the Sys-Op, or more. AUTORUN.SH takes turns with nobody, which
 * is as good as you are. */
static QUIET void duel(void)
{
    int i;

    frames(20);
    type('r');
    for (i = 0; i < 9000 && app.mission.view == MV_DUEL &&
                app.screen == SCR_MISSION; ++i) {
        if (i % 1000 == 500) {
            type('r');
        }
        frames(1);
        if (i % 3 == 0) {
            picture();
        }
    }
}

static uint8_t been[PLACE_COUNT];

/* Somewhere new to fight in, so that every kind of room gets its turn. */
static QUIET void move_house(void)
{
    MissionDef *d = &app.mission.m.def;
    int i, least = 1000, was = on;

    on = 0;
    for (i = 0; i < PLACE_COUNT; ++i) {
        least = been[i] < least ? been[i] : least;
    }
    if (!app.mission.m.story) {
        for (i = 0; i < 4000; ++i) {
            d->seed = (uint16_t)rand();
            d->corp_id = (uint8_t)(rand() % CORP_COUNT);
            d->objective_type = (uint8_t)(rand() & 1 ? OBJ_ASSET_HEIST
                                                     : OBJ_SERVER_SABOTAGE);
            if (been[mission_place_at(&app.mission.m,
                                      app.mission.m.room)] <= least) {
                break;
            }
        }
        ++been[mission_place_at(&app.mission.m, app.mission.m.room)];
    }
    on = was;
}

#ifdef MIS_ORDERS
/* The crew in hand: a bit of everything, and a good look at each choice. */
static QUIET void lead(void)
{
    static const int way[4] = { UI_LEFT, UI_UP, UI_RIGHT, UI_DOWN };
    static int n;
    MissionUi *u = &app.mission;
    int i;

    frames(30);
    if (!u->pick && !u->deck) {
        for (i = 0; i < n % 5; ++i) {
            key(UI_RIGHT);
        }
    }
    key(UI_OK);
    for (i = 0; u->pick && i < 5; ++i) {
        key(way[(n + i) % 4]);
        frames(u->pick == PICK_FRAG || u->pick == PICK_EMP ? 24 : 12);
    }
    if (u->pick) {
        i = u->pick == PICK_FRAG || u->pick == PICK_EMP;
        key(n % 7 ? UI_OK : UI_BACK);
        frames(i ? 30 : 0);                  /* see the blast */
        key(UI_OK);
    } else if (u->deck) {
        key(UI_BACK);
        key(UI_LEFT);
    }
    if (n % 4 == 3) {
        key(UI_RIGHT);
    }
    ++n;
}
#endif

#ifdef MIS_GHOSTS
static int haunted, dared, dueled;

/* Your ghost at work: each of its attacks in turn, and a walk now and then. In
 * between there is the rest of the menu to go along. 0 if there is nothing for
 * it to do. */
static QUIET int haunt(void)
{
    static const uint8_t act[5] = { DO_JOLT, DO_SNARE, DO_SHOVE, CMD_HAUNT,
                                    DO_JOLT };
    static int n;
    MissionUi *u = &app.mission;
    int i;

    if (!u->m.sysop || mission_locked_out(&u->m)) {
        return 0;
    }
    ++haunted;
    if (mission_dared(&u->m)) {
        ++dared;
        frames(30);
        if (dared % 3 == 0) {
            key(UI_RIGHT);
        }
        key(UI_OK);
        return 1;
    }
    if (mission_ui_leading(u) && !u->deck) {
        return 0;
    }
    if (u->m.signal[GHOST_YOU] < 9 && n % 4) {       /* make it last */
        u->m.signal[GHOST_YOU] = u->signal[GHOST_YOU] = 20;
    }
    u->target = MIS_TGT_OP;
    for (i = 0; i < 8 && u->chosen != act[n % 5]; ++i) {
        key(UI_RIGHT);
    }
    ++n;
    key(UI_OK);
    if (u->pick) {
        key(UI_RIGHT);
        key(UI_UP);
        key(UI_OK);
    }
    frames(40);
    return 1;
}
#endif

static QUIET void fight(void)
{
    static int jobs;
    int i;

    ++jobs;

    for (i = 0; i < 400 && app.mission.view != MV_TALLY; ++i) {
        if (app.mission.view == MV_DUEL) {
#ifdef MIS_GHOSTS
            ++dueled;
#endif
            duel();
        } else if (app.mission.view == MV_HACK) {
            dash();
#ifdef MIS_GHOSTS
        } else if (app.mission.m.phase == MIS_COMBAT && i % 3 && haunt()) {
            continue;
#endif
#ifdef MIS_ORDERS
        } else if (mission_ui_leading(&app.mission)) {
            lead();
            if (i % 40 == 39) {              /* see it out */
                type('o');
            }
        } else if (app.mission.m.phase == MIS_COMBAT && jobs % 2 &&
                   i % 60 == 2) {
            app.c.items[ITEM_FRAG] = app.c.items[ITEM_EMP] = 3;
            type('o');
#endif
        } else if (app.mission.m.phase == MIS_COMBAT) {
            if (app.mission.paused) {
                type('p');
            }
            if (i % 2) {
                move_house();
            }
            if (i % 5 == 0) {
                type("tht2cv"[i / 5 % 6]);
            }
            frames(60);
        } else {
            key(UI_OK);
        }
    }
    for (i = 0; i < 8 && app.screen == SCR_MISSION; ++i) {
        frames(60);
        key(UI_OK);
    }
}

static QUIET void job(int plan)
{
    static const char *const fixer[3] = { "VEX", "ZERA", "MR" };
    int i;

    type('c');
    choose("SLICK-RICK");
    for (i = 0; i < 4; ++i) {
        key(UI_OK);
        key(UI_RIGHT);
    }
    type('p');
    choose(fixer[plan % 2]);
    for (i = 0; i < plan % 3; ++i) {
        key(UI_RIGHT);
    }
    key(UI_OK);
    choose("TAKE THE JOB");
    choose("PLANT");
    dash();
    for (i = 0; i < 8 && app.screen != SCR_PREP; ++i) {
        key(i < 2 ? UI_OK : UI_BACK);        /* by way of the intel */
    }
    app.c.job.intel |= INTEL_DONE;
    choose("ROLL OUT");
    fight();
}

QUIET int main(int argc, char **argv)
{
    static const char tabs[] = "jmcp012345";
    static const int keys[] = { UI_DOWN, UI_DOWN, UI_DOWN, UI_UP, UI_LEFT,
                                UI_RIGHT, UI_OK, UI_OK, UI_BACK };
    FILE *f;
    int i;

    if (argc != 2) {
        return 2;
    }
    event = malloc(MAX_EVENTS * sizeof *event);
    remove(SAVE);
    on = 1;
    hub_ui_init(&app, SAVE, 64);
    frames(120);
    choose("NEW GAME");
    choose("JACK IN");
    app.debug = 1;
    for (i = 0; i < 12; ++i) {
        hub_ui_key(&app, UI_DEBUG_CASH, 0);
        hub_ui_key(&app, UI_DEBUG_CRED, 0);
    }
    srand(1);
    for (i = 0; i < 260; ++i) {              /* window shopping */
        if (rand() % 9 == 0) {
            type(tabs[rand() % 10]);
        } else {
            key(keys[rand() % 9]);
        }
        if (app.screen == SCR_MISSION) {
            fight();
        }
        app.quit = 0;
        if (app.screen == SCR_TITLE) {
            choose("LOAD GAME");
        }
    }
    hub_ui_init(&app, SAVE, 77);
    choose("TRAINING");
    for (i = 0; i < 36; ++i) {               /* its decks and programs */
        key(i % 12 == 11 ? UI_NEXT_TAB : i % 3 == 2 ? UI_OK : UI_RIGHT);
        if (app.screen == SCR_MISSION) {
            key(UI_BACK);
            frames(60);
        }
    }
    hub_ui_init(&app, SAVE, 77);
    choose("TRAINING");
    for (i = 0; i < 8 * DS_COUNT; ++i) {     /* the one that has to be quick */
        choose(DUEL_NAME[i % DS_COUNT]);
        duel();
    }
    hub_ui_init(&app, SAVE, 77);
    choose("TRAINING");
    choose("SECURITY");                      /* up to where it does most */
    for (i = 0; i < 5; ++i) {
        choose("SECURITY");
    }
    for (i = 0; i < DASHES; ++i) {           /* and so does this */
        choose("BACKDOOR");
        long_dash();
        for (; app.screen == SCR_MISSION; ) {
            key(UI_OK);
        }
    }
    hub_ui_init(&app, SAVE, 77);
    choose("LOAD GAME");
    for (i = 0; i < JOBS; ++i) {
        hub_drop_job(&app.c);
        app.screen = SCR_PHONE;
        job(i);
    }
    on = 0;
    f = fopen(argv[1], "wb");
    where[0] = (void *)hub_ui_init;          /* finds the load address */
    fwrite(&count, 4, 1, f);
    fwrite(where, sizeof where[0], count + 1, f);
    fwrite(event, 2, events, f);
    fclose(f);
    for (i = 0; i < PLACE_COUNT; ++i) {
        fprintf(stderr, "place %d: %d times\n", i, been[i]);
    }
#ifdef MIS_GHOSTS
    fprintf(stderr, "ghosts at work %d times, dared %d, dueled %d\n", haunted,
            dared, dueled);
#endif
    fprintf(stderr, "%u events, %u functions%s\n", events, count,
            events == MAX_EVENTS ? ", cut short" : "");
    remove(SAVE);
    remove(SAVE ".cfg");
    return 0;
}
