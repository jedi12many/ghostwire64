/*
 * The pages of the Dead Drop as data, and how they look. hub_ui.c lays a page
 * out as rows: what there is to read, and what there is to pick. hub_tiles.c
 * gives each pick a picture and a place of its own, with a card on the right
 * about the one under the cursor. With MIS_LIST the rows are shown as they are.
 */
#ifndef HUB_TILES_H
#define HUB_TILES_H

#include "hub_ui.h"

#define COLS       40
#define INFO_ROWS  8
#define MAX_ROWS   40
#define FACE_ROWS  9         /* rows beside a full-size face                */
#ifdef MIS_ICONS
#define HUB_OWN              /* hub_tiles.c wants it as well                */
#ifdef GW_C64
#define INFO_COLS  92         /* so that Menu fits in a MissionUi: pager.py  */
#else
#define INFO_COLS  120
#endif
#define MAX_NEEDS  12
#else
#define HUB_OWN    static
#define INFO_COLS  COLS
#endif

/* What a row does when chosen. */
enum {
    A_TEXT,                  /* something to read: goes on a blue panel     */
    A_HEAD,                  /* a heading or a gap among the choices        */
    A_GO,                    /* arg: screen                                 */
    A_BACK,
    A_NEW, A_LOAD, A_QUIT,
    A_TITLE_TRACK, A_VOLUME, A_SCANLINES, A_CURVE, A_BORDER, A_WINDOW, A_STYLE,
    A_HANDLE, A_SKILL, A_DIFFICULTY, A_START,
    A_SLEEP, A_HEAL, A_TITLE,
    A_FIXER,                 /* arg: FIXER_*                                */
    A_OFFER,                 /* arg: offer slot, HUB_OFFERS = story         */
    A_ACCEPT, A_DROP, A_ROLL, A_PLANT, A_PLANT_AUTO,
    A_CATEGORY,              /* arg: GEAR_*                                 */
    A_CONDITION, A_BUY_GEAR, /* arg: tier                                   */
    A_BUY_ITEM, A_SELL,
    A_MOD, A_CHASSIS, A_REPAIR,          /* arg: where << 4 | index         */
    A_SOFTWARE, A_DAEMON, A_TRACK, A_PROGRAM,
    A_RECRUIT, A_DRIVER, A_CALL, A_CALL_DRIVER, A_INSTALL,
    A_MERC, A_DECK, A_DISMISS, A_SWAP,   /* arg: GEAR_*                     */
    A_TRAIT,                 /* arg: driver trait, picked to read about it  */
    A_EQUIP,                 /* arg: stash slot                             */
    A_TRAIN,
    A_DRILL,                 /* arg: 0 the dash, or 1 + the Sys-Op          */
    A_LEVEL, A_PACE,
    A_RIG,                   /* arg: tier, or 0 for your own                */
    A_ATTACK, A_AUTORUN      /* arg: BJ_ATK_*, version                      */
#ifdef MIS_ICONS
    , A_STEP_IN              /* arg: hub_replace()'s who                    */
#endif
#ifdef CAM_POCKETS
    , A_UNPOCKET             /* empty the pocket                            */
#endif
#ifdef CAM_SCENES
    , A_REEL                 /* arg: REEL_*                                 */
#endif
};

typedef struct {
    char text[COLS + 1];
    uint8_t color;
    uint8_t act;
    uint8_t arg;
} Row;

#ifdef MIS_ICONS
/* Something that would help on the job: 0 is not to hand, 1 is, 2 is a call
 * away. */
typedef struct {
    char what[13], against[8];
    uint8_t have;
} Need;
#endif

typedef struct {
    char title[COLS + 1];       /* a copy: on the C64 the words move away  */
    Row row[MAX_ROWS];
    int n;
    char info[INFO_ROWS][INFO_COLS + 1];
    uint8_t info_color[INFO_ROWS];
    int lines;
    int width;               /* columns the rows are laid out for           */
    uint8_t clipped;         /* a row did not fit and was cut               */
#ifdef MIS_ICONS
    Need need[MAX_NEEDS];
    int needs;
#endif
} Menu;

/* Whether a row can be chosen. */
#define PICKS(r) ((r)->act > A_HEAD)

/* What the netrunner knows of the job: the fixer's word, and whatever the
 * backdoor saw. */
typedef struct {
    int rooms, mapped, dark;             /* dark: an air-gapped last room  */
    int guards[PG_MAX_ROOMS], bots[PG_MAX_ROOMS], gun[PG_MAX_ROOMS];
    int humans, machines, turrets, crowd, armor, boss;
    int blades;                          /* swordsmen among the guards     */
    int captive;                         /* a story captive to walk out    */
    int rule;                            /* the story's special rule       */
    int sysop;                           /* one has the last room          */
    int extraction;                      /* a paying VIP extraction        */
    int ear;                             /* the first room is always known */
    MissionDef def;
} Site;

#ifdef MIS_ICONS

/* --- from hub_ui.c -------------------------------------------------------- */

const char *fixer_pays(const Campaign *c, uint8_t f);
extern const char *corp_name[], *short_corp[], *fixer_face[], *district_name[];
extern const char *objective_name[], *cond_name[], *item_what[], *spec_what[];
extern const int gear_ram[], gear_prog[], gear_dmg[], gear_pierce[];
int cond_color(uint8_t gear);
int stash_count(const Campaign *c);
int crew_count(const Campaign *c);
uint8_t gear_at(const Campaign *c, uint8_t arg);
uint8_t ware_of(const HubApp *app, const Row *r);
int row_offer(const Campaign *c, int slot, Offer *o);
int same_job(const Campaign *c, const Offer *o);
int sysop_line(const Campaign *c, const Offer *o, uint8_t marks, char *buf,
               int size, int *color);
int fixer_jobs(const Campaign *c, int fixer, int *story);
const Site *survey(const Campaign *c);
int tab_of(int screen);
int tab_count(int screen);
int row_icon(const HubApp *app, const Row *r);
int daemon_color(const Campaign *c, int which);
int fits_job(const Campaign *c, const Row *r, char *why, int size);

/* --- from hub_tiles.c ----------------------------------------------------- */

/* Find every pick a place, with the one under the cursor in sight. */
void tiles_lay(HubApp *app, const Menu *m);
/* The pick nearest the top left. */
int tiles_first(const Menu *m);
/* Where UI_UP..UI_RIGHT goes from there, or -1 for up off the top. */
int tiles_step(const Menu *m, int from, int key);
/* The pick, crew slot or tab at a point, or -1. */
int tiles_hit(const Menu *m, int x, int y);
int tiles_slot_hit(int x, int y);
int tiles_tab_hit(int screen, int x, int y);
/* The first pick out of sight, if the arrow to it is at that point. */
int tiles_more_hit(const Menu *m, int x, int y);
/* 1 if any pick is out of sight; and if any has no place, is over the edge or
 * is on top of another. */
int tiles_hidden(const Menu *m);
int tiles_muddled(const Menu *m);
/* The deck and what is on it, where the crew would be: for Training. */
void tiles_kit(const Campaign *c);
/* The whole screen. 1 if there were words that did not fit. */
int tiles_draw(const HubApp *app, const Menu *m, int sel);
#ifdef GW_C64
/* What moves on it, when nothing else has changed. */
void tiles_tick(const HubApp *app);
#endif

#endif
#endif
