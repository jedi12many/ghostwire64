/*
 * The cutscenes: what is said in them, and when they come. The pictures are
 * in pc_shell/cut_art.c, and cutscene.c plays them.
 *
 * An opening, three for each fixer, and two for the night of the finale. Each
 * fixer has a pair of bits in Campaign.scenes for the first two of theirs, and
 * their third ends in a choice, which is kept in Campaign.vows and which the
 * last two remember. None of it is on the C64 yet.
 */
#ifndef REELS_H
#define REELS_H

#include "campaign.h"

#ifdef CAM_SCENES

enum ReelId {
    REEL_OPENING = 0,        /* as a new game starts                        */
    REEL_VEX_MEET,           /* the first time you ring him                 */
    REEL_VEX_TRUST,          /* and the first once he trusts you            */
    REEL_VEX_TRUTH,          /* after Pier Zero Burn                        */
    REEL_ZERA_MEET,          /* and the same for the others, in order       */
    REEL_ZERA_TRUST,
    REEL_ZERA_TRUTH,
    REEL_ZERO_MEET,
    REEL_ZERO_TRUST,
    REEL_ZERO_TRUTH,
    REEL_LAST,               /* ringing Vex once the finale is open         */
    REEL_MORNING,            /* and after it                                */
    REEL_COUNT,
    REEL_NONE = 0xFF
};

enum Voice {
    SAY_NOBODY = 0, SAY_YOU, SAY_VEX, SAY_SATO, SAY_ZERA, SAY_ZERO, SAY_THORNE,
    SAY_VANCE, SAY_VANE, SAY_COUNT
};
/* Something that is only said if you let that fixer off, or if you did not. */
#define IF_KIND(f) ((f) << 6 | VOW_LET_GO << 4)
#define IF_HARD(f) ((f) << 6 | VOW_TOOK << 4)
#define SAY_WHO(v) ((v) & 15)

/* The pictures. */
enum Shot {
    SHOT_CITY = 0, SHOT_VAN, SHOT_DECK, SHOT_GHOST, SHOT_BAR,
    SHOT_BOOTH,              /* one glass on the table                      */
    SHOT_BOOTH_TWO,          /* and two                                     */
    SHOT_VEX,                /* close to                                    */
    SHOT_VEX_DOWN,           /* and not looking at you                      */
    SHOT_HAND, SHOT_STACKS, SHOT_PIER, SHOT_TAPE, SHOT_FIRE, SHOT_SATO,
    SHOT_CLINIC,             /* somebody on the table                       */
    SHOT_CLINIC_TEA,         /* two cups                                    */
    SHOT_CLINIC_CASE,        /* the case                                    */
    SHOT_CLINIC_OPEN,        /* and the morning                             */
    SHOT_ZERA, SHOT_ZERA_DOWN,
    SHOT_RACKS, SHOT_RACKS_OUT,
    SHOT_CASE_SHUT, SHOT_CASE_OPEN, SHOT_THORNE,
    SHOT_TIDE,               /* the pier, and the two of you                */
    SHOT_BOX,
    SHOT_ZERO, SHOT_ZERO_DEAD,                   /* the window, and static  */
    SHOT_FACES,              /* who he was                                  */
    SHOT_CROWD, SHOT_VANCE, SHOT_VAULT, SHOT_VANE, SHOT_VANE_GONE,
    SHOT_THREE,              /* all in one booth                            */
    SHOT_SPIRE, SHOT_SPIRE_OUT, SHOT_CREW, SHOT_DAWN, SHOT_FREIGHTER,
    SHOT_COUNT
};

#define REEL_COLS   33       /* of text beside a face                       */
#define REEL_LINES  4

/* One thing said over one picture. A @ is the netrunner's handle. */
typedef struct {
    uint8_t shot;
    uint8_t voice;           /* SAY_*, and perhaps IF_*                     */
    const char *text;
} Beat;

typedef struct {
    const char *title;       /* in the list of them                         */
    const char *about;
    const Beat *beat;
    uint8_t beats;
    /* Then what you choose between, if anything, and how it goes on. */
    const char *pick[2];     /* 16 columns at most                          */
    const char *means[2];
    const Beat *then[2];
    uint8_t thens[2];
} Reel;

extern const Reel REELS[REEL_COUNT];

/* Who is speaking, as it is put over the words. */
const char *reel_voice(uint8_t voice);
/* Whether it is said at all, going by what you chose: Campaign.vows. */
uint8_t reel_says(uint8_t voice, uint8_t vows);

/* The scene that comes before this fixer's page, or REEL_NONE. */
uint8_t reel_on_call(const Campaign *c, uint8_t fixer);
/* The one that comes after a job that ended this arc (1..4), or REEL_NONE. */
uint8_t reel_on_arc(const Campaign *c, uint8_t arc);
/* It has been shown. Any that should have come before it have too. */
void reel_seen(Campaign *c, uint8_t reel);
/* Whether it can be watched again. */
uint8_t reel_known(const Campaign *c, uint8_t reel);
/* What was chosen at the end of it, 1 or 2, or 0. */
uint8_t reel_chosen(const Campaign *c, uint8_t reel);
/* Choose, and take what comes with it. Only the first time counts. */
void reel_choose(Campaign *c, uint8_t reel, uint8_t pick);

/* What a fixer says on the phone after you chose, or 0 if you have not. */
const char *const *reel_talk(const Campaign *c, uint8_t fixer, uint16_t day);

#endif
#endif
