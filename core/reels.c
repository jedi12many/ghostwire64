/* The cutscenes' scripts. See reels.h. From the character sheets in
 * ghostwire_64_fixer_story_arcs_finale_bible.md. */
#include "reels.h"

#ifdef CAM_SCENES

#include "hub.h"

static const Beat opening[] = {
    { SHOT_CITY, SAY_NOBODY,
      "NEW COBALT CITY, 2084. FOUR COMPANIES OWN THE STREETS, THE AIR, AND "
      "MOST OF THE PEOPLE." },
    { SHOT_VAN, SAY_NOBODY,
      "YOU OWN A SET OF WHEELS. THE ROOF LEAKS." },
    { SHOT_DECK, SAY_NOBODY,
      "IN THE BACK THERE IS A DECK. ON A GOOD NIGHT IT OPENS ANY DOOR IN "
      "TOWN." },
    { SHOT_GHOST, SAY_NOBODY,
      "YOUR BODY STAYS IN THE SEAT. THE REST OF YOU GOES DOWN THE WIRE. "
      "PEOPLE CALL THAT A GHOST." },
    { SHOT_GHOST, SAY_YOU,
      "A GHOST CAN OPEN A DOOR. IT CAN'T WALK THROUGH AND CARRY ANYTHING "
      "OUT." },
    { SHOT_BAR, SAY_NOBODY,
      "SO YOU NEED PEOPLE WHO CAN. THEY DRINK AT THE DEAD DROP, AND THEY "
      "WORK FOR A CUT." },
    { SHOT_BAR, SAY_NOBODY,
      "THERE'S A MAN IN BOOTH FOUR WHO KNOWS YOUR NAME, @. HIRE A CREW, THEN "
      "GIVE HIM A RING." }
};

static const Beat vex_meet[] = {
    { SHOT_BOOTH, SAY_NOBODY,
      "BOOTH FOUR. THE ASHTRAY IS FULL. THE GLASS ISN'T." },
    { SHOT_VEX, SAY_VEX,
      "YOU'RE THE ONE WITH THE DECK. SIT. NO, NOT THERE. THAT'S WHERE IT "
      "DRIPS." },
    { SHOT_VEX, SAY_VEX,
      "VEX. CORPS HAVE THINGS. PEOPLE PAY ME SO THEY DON'T. YOU'RE HOW THAT "
      "HAPPENS." },
    { SHOT_HAND, SAY_NOBODY,
      "HIS LEFT HAND IS TWO FINGERS SHORT." },
    { SHOT_HAND, SAY_VEX,
      "KUROGANE DOCK CLAMP. TWENTY YEARS BACK. THEY BILLED ME FOR CLEANING "
      "IT." },
    { SHOT_BOOTH, SAY_YOU,
      "WHAT DO YOU TAKE?" },
    { SHOT_VEX, SAY_VEX,
      "FIFTEEN PERCENT. YOU GET THE REST, AND THE BULLETS." },
    { SHOT_VEX, SAY_VEX,
      "DO RIGHT BY ME THREE TIMES AND WE'LL TALK LIKE PEOPLE. TILL THEN THE "
      "CLOCK'S RUNNING." }
};

static const Beat vex_trust[] = {
    { SHOT_BOOTH_TWO, SAY_NOBODY,
      "THREE JOBS IN. TONIGHT THERE ARE TWO GLASSES ON THE TABLE." },
    { SHOT_VEX, SAY_VEX,
      "YOU KEEP COMING BACK. MOST DON'T. I QUIT LEARNING NAMES, @, AND THEN "
      "YOU GO AND SPOIL IT." },
    { SHOT_STACKS, SAY_VEX,
      "MY SISTER LIVES DOWN THERE, UNDER THE STACKS. HER LUNGS ARE GOING." },
    { SHOT_STACKS, SAY_VEX,
      "THERE'S A BERTH ON AN OLD FREIGHTER, OUT PAST THE SMOG. I'M BUYING IT. "
      "THAT'S WHERE MY CUT GOES." },
    { SHOT_PIER, SAY_VEX,
      "NOW, WORK. THE TIDE LEFT A DEAD RUNNER AT PIER NINE. HE'D SWALLOWED A "
      "TAPE SOONER THAN HAND IT OVER." },
    { SHOT_TAPE, SAY_VEX,
      "I HAVE THE TAPE. KUROGANE CUSTOMS HAS THE KEY THAT READS IT. SAME "
      "PEOPLE WHO TOOK MY FINGERS." },
    { SHOT_BOOTH_TWO, SAY_YOU,
      "DID YOU KNOW HIM?" },
    { SHOT_VEX_DOWN, SAY_NOBODY,
      "VEX LOOKS AT HIS CIGARETTE FOR A WHILE." },
    { SHOT_VEX, SAY_VEX,
      "NOBODY KNOWS ANYBODY ON THE PIERS. YOU WANT THE JOB OR NOT?" }
};

static const Beat vex_truth[] = {
    { SHOT_FIRE, SAY_NOBODY,
      "PIER ZERO BURNS UNTIL MORNING. YOU CAN SEE IT FROM THE DEAD DROP." },
    { SHOT_SATO, SAY_NOBODY,
      "SOMEBODY ELSE CAN SEE IT TOO. KENJI SATO, DIRECTOR, KUROGANE HEAVY "
      "INDUSTRIES." },
    { SHOT_SATO, SAY_SATO,
      "THIRTY YEARS I HAVE SPENT TAKING PEOPLE OUT OF MY MACHINES. FIND ME "
      "THE PEOPLE WHO DID THIS." },
    { SHOT_BOOTH_TWO, SAY_NOBODY,
      "BOOTH FOUR. VEX HASN'T TOUCHED HIS DRINK." },
    { SHOT_VEX_DOWN, SAY_VEX,
      "THE RUNNER WITH THE TAPE. HE WAS COUNTING THE CRATES WITH PEOPLE IN "
      "THEM. ONLY ONE MAN KNEW HIS ROUTE." },
    { SHOT_BOOTH_TWO, SAY_YOU,
      "HIS FIXER." },
    { SHOT_VEX_DOWN, SAY_VEX,
      "I OWED MONEY. CARDS. A CUSTOMS MAN BOUGHT THE ROUTE OFF ME. SAID THEY "
      "ONLY WANTED THE CARGO." },
    { SHOT_VEX, SAY_VEX,
      "I SOLD HIM. THEN I SENT YOU IN THERE AND NEVER SAID. SO SAY "
      "SOMETHING, @." }
};
static const Beat vex_let_go[] = {
    { SHOT_BOOTH_TWO, SAY_YOU,
      "YOU'LL CARRY THAT FURTHER THAN I COULD THROW YOU. DRINK UP." },
    { SHOT_VEX_DOWN, SAY_VEX,
      "TEN PERCENT FROM NOW ON. DON'T ARGUE WITH ME." },
    { SHOT_VEX, SAY_VEX,
      "THE TRAINS ON THAT MANIFEST RUN TO VANGUARD. MAMA ZERA KNOWS WHAT THEY "
      "DO THERE. ASK HER." }
};
static const Beat vex_pay_up[] = {
    { SHOT_BOOTH_TWO, SAY_YOU,
      "HE HAD A PRICE, THEN. SO DO I." },
    { SHOT_HAND, SAY_VEX,
      "THREE THOUSAND. THAT WAS THE DEPOSIT ON THE BERTH. WE'RE SQUARE." },
    { SHOT_VEX_DOWN, SAY_VEX,
      "THE TRAINS RUN TO VANGUARD. ASK ZERA. SHUT THE DOOR ON YOUR WAY OUT." }
};

#define BEATS(a) a, (uint8_t)(sizeof a / sizeof a[0])
#define NO_PICK  { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }

const Reel REELS[REEL_COUNT] = {
    { "THE WIRE", "WHERE YOU CAME IN.", BEATS(opening), NO_PICK },
    { "BOOTH FOUR", "MEETING VEX.", BEATS(vex_meet), NO_PICK },
    { "TWO GLASSES", "VEX STARTS TO TRUST YOU.", BEATS(vex_trust), NO_PICK },
    { "THE ROUTE", "WHAT VEX SOLD, AND WHAT YOU DID ABOUT IT.",
      BEATS(vex_truth),
      { "LET IT GO", "MAKE HIM PAY" },
      { "HIS CUT DROPS TO 10%, FOR GOOD.",
        "\x01" "3000 NOW. HE WON'T FORGET IT." },
      { vex_let_go, vex_pay_up },
      { sizeof vex_let_go / sizeof vex_let_go[0],
        sizeof vex_pay_up / sizeof vex_pay_up[0] } }
};

/* 26 columns, like the rest of what they say in talk.c. */
static const char *const vex_after[2][TALK_WAYS][2] = {
    { { "SIT. I ORDERED FOR YOU.", "TEN PERCENT. DON'T ARGUE." },
      { "MY SISTER SAYS HELLO.", "SHE THINKS YOU'RE A MYTH." },
      { "THE BERTH'S PAID FOR.", "SHE SAILS IN SPRING." },
      { "SLEPT SIX HOURS, RUNNER.", "I BLAME YOU." } },
    { { "FIFTEEN, SAME AS EVER.", "WHAT DO YOU WANT?" },
      { "WE'RE SQUARE, REMEMBER?", "SO IT'S JUST WORK." },
      { "NO DRINKS TONIGHT.", "THE LIST'S ON THE TABLE." },
      { "SHE'S STILL COUGHING.", "TAKE A JOB OR DON'T." } }
};

/* Bits of Campaign.scenes. */
#define MET(f)     (uint8_t)(1u << (f))
#define TRUSTED(f) (uint8_t)(1u << (CAM_BROKERS + (f)))

const char *reel_voice(uint8_t voice)
{
    static const char *const name[SAY_COUNT] = { "", "YOU", "VEX", "SATO" };

    return name[voice % SAY_COUNT];
}

uint8_t reel_on_arc(const Campaign *c, uint8_t arc)
{
    return arc == 1 && !CAM_VOW(c, FIXER_VEX) ? REEL_VEX_TRUTH : REEL_NONE;
}

uint8_t reel_on_call(const Campaign *c, uint8_t fixer)
{
    if (fixer != FIXER_VEX) {
        return REEL_NONE;                    /* the others' are to come */
    }
    if (c->story_done > fixer) {             /* a game from before these */
        return reel_on_arc(c, (uint8_t)(fixer + 1));
    }
    if (c->scenes & TRUSTED(fixer)) {
        return REEL_NONE;
    }
    if (c->trust[fixer] >= campaign_fixer_needs(fixer)) {
        /* Not once the work it leads to is under way. */
        return c->story_part || (c->job.active && c->job.story)
                   ? REEL_NONE : REEL_VEX_TRUST;
    }
    /* Somebody who has worked for him has met him. */
    return c->scenes & MET(fixer) || c->trust[fixer] ||
           (c->job.active && c->job.fixer == fixer) ? REEL_NONE
                                                    : REEL_VEX_MEET;
}

void reel_seen(Campaign *c, uint8_t reel)
{
    if (reel >= REEL_VEX_MEET) {
        c->scenes |= MET(FIXER_VEX);
    }
    if (reel >= REEL_VEX_TRUST) {
        c->scenes |= TRUSTED(FIXER_VEX);
    }
}

uint8_t reel_known(const Campaign *c, uint8_t reel)
{
    switch (reel) {
    case REEL_OPENING:
        return 1;
    case REEL_VEX_MEET:
        return (c->scenes & MET(FIXER_VEX)) != 0;
    case REEL_VEX_TRUST:
        return (c->scenes & TRUSTED(FIXER_VEX)) != 0;
    case REEL_VEX_TRUTH:
        return CAM_VOW(c, FIXER_VEX) != 0;
    default:
        return 0;
    }
}

uint8_t reel_chosen(const Campaign *c, uint8_t reel)
{
    return reel == REEL_VEX_TRUTH ? CAM_VOW(c, FIXER_VEX) : 0;
}

void reel_choose(Campaign *c, uint8_t reel, uint8_t pick)
{
    if (reel != REEL_VEX_TRUTH || pick < 1 || pick > 2 ||
        c->story_done <= FIXER_VEX || CAM_VOW(c, FIXER_VEX)) {
        return;
    }
    c->vows |= (uint8_t)(pick << (2 * FIXER_VEX));
    if (pick == VOW_PAID) {
        c->nuyen += CAM_VEX_PAYS;
    }
}

const char *const *reel_talk(const Campaign *c, uint8_t fixer, uint16_t day)
{
    if (fixer != FIXER_VEX || !CAM_VOW(c, fixer)) {
        return 0;
    }
    return vex_after[CAM_VOW(c, fixer) - 1][day % TALK_WAYS];
}

#endif
