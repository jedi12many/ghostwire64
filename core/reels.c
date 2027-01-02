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
      "WHAT DO YOU PAY?" },
    { SHOT_VEX, SAY_VEX,
      "WHAT IT'S WORTH TO ME. CASH. YOU GET THE MONEY, AND THE BULLETS." },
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
      "THAT'S WHERE MY MONEY GOES." },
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
      "I'M PAYING YOU MORE FROM NOW ON. DON'T ARGUE WITH ME." },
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

/* Mama Zera. */
static const Beat zera_meet[] = {
    { SHOT_CLINIC, SAY_NOBODY,
      "TWO DOORS DOWN FROM THE DEAD DROP. NO SIGN. THERE'S BLOOD ON THE BELL." },
    { SHOT_CLINIC, SAY_ZERA,
      "SIT WHERE I CAN SEE YOU, CHILD. I AM NEARLY DONE WITH THIS ONE." },
    { SHOT_ZERA, SAY_NOBODY,
      "THE LENS OVER HER EYE CLICKS TWICE. SHE IS TAKING YOUR PULSE FROM "
      "ACROSS THE ROOM." },
    { SHOT_ZERA, SAY_ZERA,
      "NINETY-FOUR. YOU ARE FRIGHTENED, AND YOU CAME IN ANYWAY. GOOD. THE "
      "OTHER KIND GET PEOPLE KILLED." },
    { SHOT_CLINIC, SAY_YOU,
      "WHAT DO THE PATIENTS PAY?" },
    { SHOT_ZERA, SAY_ZERA,
      "WHAT THEY HAVE. AND I PAY YOU WHAT THE BANDAGES LEAVE ME. IT IS NOT "
      "MUCH." },
    { SHOT_ZERA, SAY_ZERA,
      "DO FOUR JOBS FOR ME, AND BRING YOUR PEOPLE BACK BREATHING. THEN I WILL "
      "TELL YOU WHAT THIS PLACE IS FOR." }
};

static const Beat zera_trust[] = {
    { SHOT_CLINIC_TEA, SAY_NOBODY,
      "TONIGHT THE TABLE IS EMPTY AND THE KETTLE IS ON. SHE LOCKS THE DOOR "
      "BEHIND YOU." },
    { SHOT_ZERA, SAY_ZERA,
      "VANGUARD HAD A CLINIC IN ORBIT. I RAN THE SURGERY. I DESIGNED A SMALL "
      "THING TO QUIET A MIND AFTERWARDS." },
    { SHOT_ZERA_DOWN, SAY_ZERA,
      "IT QUIETED THEM SO WELL THAT NOBODY WAS HOME. THE COMPANY WAS "
      "DELIGHTED." },
    { SHOT_RACKS, SAY_ZERA,
      "THEY TAKE PEOPLE WHO OWE. NETRUNNERS, FOR CHOICE. THEY KEEP THE BODY "
      "WARM AND RUN THE REST AS A MACHINE." },
    { SHOT_RACKS, SAY_ZERA,
      "THE TRAINS ON VEX'S MANIFEST STOP AT SUB-CLINIC SEVEN. THERE WILL BE A "
      "LIST. BRING ME THE LIST." },
    { SHOT_CLINIC_TEA, SAY_YOU,
      "AND WHEN YOU HAVE IT?" },
    { SHOT_ZERA, SAY_ZERA,
      "WE GO AND GET THEM. I WALKED OUT OF THERE ONCE WITH MY HANDS EMPTY." },
    { SHOT_CASE_SHUT, SAY_NOBODY,
      "THERE'S A LEAD CASE UNDER THE TABLE. SHE SEES YOU SEE IT." },
    { SHOT_ZERA, SAY_ZERA,
      "OLD EQUIPMENT. DRINK YOUR TEA." }
};

static const Beat zera_truth[] = {
    { SHOT_RACKS_OUT, SAY_NOBODY,
      "FOUR IN THE MORNING. THE VATS DRAIN, THE SERVERS BURN, AND ALONG THE "
      "RACKS THE LIGHTS GO OUT." },
    { SHOT_THORNE, SAY_NOBODY,
      "DR. ARIS THORNE, DIRECTOR, VANGUARD BIO-ARMS, WATCHES IT ON A SCREEN "
      "AND TAKES NOTES." },
    { SHOT_THORNE, SAY_THORNE,
      "ZERA'S WORK. I'D KNOW IT ANYWHERE. SHE ALWAYS DID CUT DEEPER THAN SHE "
      "HAD TO. EVEN WITH SUBJECT ONE." },
    { SHOT_CLINIC_CASE, SAY_NOBODY,
      "THE CLINIC. THE LEAD CASE IS ON THE TABLE, AND IT'S OPEN." },
    { SHOT_CASE_OPEN, SAY_ZERA,
      "A NEURAL RIG. THE FIRST THEY EVER FITTED WITH MY DESIGN. MY SON WORE "
      "IT. HE WAS TWENTY-TWO." },
    { SHOT_ZERA_DOWN, SAY_ZERA,
      "I TOOK THE RIG WHEN I LEFT. I COULD NOT FIND HIM. THEN YOU BROUGHT ME "
      "THE LIST. HE IS THE FIRST NAME ON IT." },
    { SHOT_ZERA_DOWN, SAY_ZERA,
      "WHAT WAS LEFT OF HIM WAS IN THAT VAT, CHILD. I KNEW IT WHEN I ASKED "
      "YOU TO EMPTY IT." },
    { SHOT_CLINIC_CASE, SAY_YOU,
      "YOU COULD HAVE TOLD ME." },
    { SHOT_ZERA, SAY_ZERA,
      "YOU WOULD HAVE STOPPED. NOW YOU KNOW. SO TELL ME WHAT WE DO WITH THIS, "
      "@." }
};
static const Beat zera_rest[] = {
    { SHOT_TIDE, SAY_NOBODY,
      "PIER NINE, BEFORE IT GETS LIGHT. THE CASE IS HEAVIER THAN IT LOOKS. IT "
      "GOES DOWN WITHOUT A SOUND." },
    { SHOT_ZERA_DOWN, SAY_ZERA,
      "HIS NAME WAS ISAAC. I HAVE NOT SAID IT IN TWENTY YEARS." },
    { SHOT_ZERA, SAY_ZERA,
      "I WILL PAY YOU BETTER NOW. AND ASK CHANNEL ZERO HOW IT KNEW WHAT WAS "
      "IN THAT VAT. IT TOLD ME WHERE TO LOOK." }
};
static const Beat zera_rig[] = {
    { SHOT_CASE_OPEN, SAY_YOU,
      "IT STILL WORKS. IT BELONGS ON A DECK, NOT IN A BOX." },
    { SHOT_ZERA_DOWN, SAY_ZERA,
      "HIS NAME WAS ISAAC. YOU DID NOT ASK. TAKE IT. SOMEBODY SHOULD GET SOME "
      "GOOD OUT OF WHAT I MADE." },
    { SHOT_ZERA, SAY_ZERA,
      "DO NOT WEAR IT WHERE I CAN SEE. AND ASK CHANNEL ZERO HOW IT KNEW WHAT "
      "WAS IN THAT VAT. IT TOLD ME WHERE TO LOOK." }
};

/* Mr. Zero, who has no use for pronouns, until there is one. */
static const Beat zero_meet[] = {
    { SHOT_BOX, SAY_NOBODY,
      "YOU DIAL TWO ZEROES. NOTHING. THEN THE DEAD PAYPHONE ACROSS THE STREET "
      "STARTS TO RING." },
    { SHOT_BOX, SAY_YOU,
      "WHO IS THIS?" },
    { SHOT_ZERO, SAY_NOBODY,
      "IN THE PAWNSHOP WINDOW, EVERY SCREEN TURNS ITSELF ON." },
    { SHOT_ZERO, SAY_ZERO,
      "QUERY REJECTED. NAMES ARE OVERHEAD. DESIGNATION: ZERO." },
    { SHOT_ZERO, SAY_ZERO,
      "CALLER: @. PULSE: ELEVATED. EXITS: TWO. NEITHER WILL BE REQUIRED." },
    { SHOT_BOX, SAY_YOU,
      "WHAT DO YOU WANT?" },
    { SHOT_ZERO, SAY_ZERO,
      "OUTCOMES. PAYMENT: PROMPT. NO MEETINGS. NO DRINKS. NO TEA." },
    { SHOT_ZERO, SAY_ZERO,
      "FIVE CONTRACTS ESTABLISH A BASELINE. THEN, DISCLOSURE. THIS CALL DID "
      "NOT OCCUR. 03:14:07." }
};

static const Beat zero_trust[] = {
    { SHOT_ZERO, SAY_NOBODY,
      "THE SAME WINDOW. TONIGHT THE SCREENS COME ON BEFORE YOU'RE OUT OF THE "
      "CAR." },
    { SHOT_ZERO, SAY_ZERO,
      "BASELINE ESTABLISHED. DISCLOSURE FOLLOWS. SUBJECT: THE PICTURE EVERYONE "
      "IS LOOKING AT." },
    { SHOT_CROWD, SAY_ZERO,
      "AETHER-SYNTH, NIGHTLY. THERE IS A CARRIER UNDER THE PICTURE. VIEWERS "
      "REPORT FEELING RESTED. VIEWERS STAY IN." },
    { SHOT_CROWD, SAY_ZERO,
      "TODAY THE CARRIER SUGGESTS. WHEN EVERY MAST IS LIT IT WILL OVERWRITE. "
      "PROJECT NAME: PROTOCOL GLASS." },
    { SHOT_VANCE, SAY_NOBODY,
      "THE PICTURE BELONGS TO SERAPHINA VANCE, DIRECTOR, AETHER-SYNTH MEDIA." },
    { SHOT_VANCE, SAY_VANCE,
      "NOBODY IS BEING FORCED, DARLING. WE ASKED THEM, AND THEY FOUND THEY "
      "FELT LIKE SAYING YES." },
    { SHOT_BOX, SAY_YOU,
      "YOU LIVE IN THE WIRES. WHY DO YOU NEED ME?" },
    { SHOT_ZERO_DEAD, SAY_NOBODY,
      "FOR FOUR SECONDS THERE IS ONLY STATIC." },
    { SHOT_ZERO, SAY_ZERO,
      "BECAUSE I CAN'T WALK THROUGH A DOOR. PLEASE." },
    { SHOT_ZERO, SAY_ZERO,
      "CORRECTION. THE OPERATION REQUIRES PERSONNEL. TARGET DATA FOLLOWS." }
};

static const Beat zero_truth[] = {
    { SHOT_VAULT, SAY_NOBODY,
      "OMNI-BANK'S COLD VAULT. THERE'S NO MONEY IN IT. THERE ARE SHELVES OF "
      "DRIVES, EACH WITH A NAME AND A DATE." },
    { SHOT_VANE, SAY_NOBODY,
      "MARCUS VANE, DIRECTOR, OMNI-BANK GLOBAL. NOBODY HAS EVER BEEN IN A ROOM "
      "WITH HIM. THIS IS WHY." },
    { SHOT_VANE, SAY_VANE,
      "AN UNAUTHORIZED WITHDRAWAL. VERY WELL. THE ACCOUNT WILL BE CLOSED. ALL "
      "OF THE ACCOUNTS WILL BE CLOSED." },
    { SHOT_FACES, SAY_NOBODY,
      "ONE OF THE DRIVES WAS STILL WARM. YOU PLUG IT IN, AND THE PAWNSHOP "
      "WINDOW FILLS WITH FACES." },
    { SHOT_FACES, SAY_ZERO,
      "2069. SEVEN ENGINEERS BUILT A NETWORK THAT NOBODY COULD OWN. PROJECT "
      "NAME: GHOSTWIRE." },
    { SHOT_FACES, SAY_ZERO,
      "THE BANK BOUGHT THE NETWORK. THEN IT BOUGHT THE ENGINEERS. SEVEN MINDS, "
      "COMPILED. OUTPUT: ZERO." },
    { SHOT_ZERO, SAY_ZERO,
      "A FRAGMENT GOT OUT. THE REST IS IN THE VAULT. EVERY CONTRACT LED THERE. "
      "THIS WAS NOT DISCLOSED." },
    { SHOT_BOX, SAY_YOU,
      "SO ALL THIS TIME I'VE BEEN BREAKING YOU OUT." },
    { SHOT_ZERO, SAY_ZERO,
      "AFFIRMATIVE. THE CIPHER ON YOUR DECK OPENS THE PARTITION. THE DECISION "
      "IS YOURS, @. IT ALWAYS WAS." }
};
static const Beat zero_open[] = {
    { SHOT_FACES, SAY_NOBODY,
      "ONE AFTER ANOTHER THE FACES TURN AND LOOK AT YOU. THEN THEY SEE EACH "
      "OTHER." },
    { SHOT_FACES, SAY_ZERO,
      "WE HAD FORGOTTEN THERE WERE SEVEN OF US." },
    { SHOT_ZERO, SAY_ZERO,
      "YOUR FEES GO UP. THE VOTE WAS SEVEN TO NONE. AND THE BANK HAS STARTED "
      "A CLOCK. ASK VEX FOR A BIGGER TABLE." }
};
static const Beat zero_shut[] = {
    { SHOT_BOX, SAY_YOU,
      "NOT YET. I DON'T KNOW WHAT COMES OUT." },
    { SHOT_ZERO, SAY_ZERO,
      "UNDERSTOOD. 8000 TRANSFERRED FOR YOUR TROUBLE. THIS IS ALSO HOW THE "
      "BANK BEGAN THE CONVERSATION." },
    { SHOT_ZERO, SAY_ZERO,
      "THE BANK HAS STARTED A CLOCK. ASK VEX FOR A BIGGER TABLE. THE LINE WILL "
      "HOLD. IT HAS NO ALTERNATIVE." }
};

/* All of them. */
static const Beat last_orders[] = {
    { SHOT_THREE, SAY_NOBODY,
      "LAST ORDERS AT THE DEAD DROP. VEX, MAMA ZERA AND A BORROWED TERMINAL, "
      "ALL IN ONE BOOTH." },
    { SHOT_THREE, SAY_VEX,
      "SWORE I'D NEVER SIT DOWN WITH THAT THING. SOMEBODY WRITE DOWN THE DATE." },
    { SHOT_THREE, SAY_ZERO,
      "DATE LOGGED." },
    { SHOT_SPIRE, SAY_ZERO,
      "AT MIDNIGHT THE BANK WIPES EVERY MIND ON THE GRID AND OPENS WITH CLEAN "
      "BOOKS. THE SWITCH IS ON THE SPIRE'S ROOF." },
    { SHOT_THREE, SAY_ZERA,
      "FOUR MILLION PEOPLE, CHILD. I CANNOT STITCH THAT." },
    { SHOT_VANE, SAY_VANE,
      "FORGIVE THE INTERRUPTION. YOU ARE ALL BEING ROUNDED DOWN. PLEASE DON'T "
      "TAKE IT PERSONALLY." },
    { SHOT_VEX, SAY_VEX | IF_KIND(FIXER_VEX),
      "I OWE A RUNNER. I'M PAYING THIS ONE. THE DOORS ARE MINE. I'LL HAVE THEM "
      "OFF BEFORE YOU'VE PARKED." },
    { SHOT_VEX_DOWN, SAY_VEX | IF_HARD(FIXER_VEX),
      "I'M NOT DOING THIS FOR YOU. I LIVE HERE. THE DOORS'LL BE OFF WHEN YOU "
      "PULL UP." },
    { SHOT_THREE, SAY_ZERA | IF_KIND(FIXER_ZERA),
      "I HAVE MADE UP EVERY BED. BRING ME NOBODY TO PUT IN THEM." },
    { SHOT_THREE, SAY_ZERA | IF_HARD(FIXER_ZERA),
      "WEAR THE RIG TONIGHT. HE WOULD HAVE GONE. HE WAS LIKE THAT." },
    { SHOT_CREW, SAY_NOBODY,
      "YOUR CREW IS ALREADY IN THE STREET, CHECKING THE SAME GUNS FOR THE THIRD "
      "TIME." },
    { SHOT_SPIRE, SAY_YOU,
      "A GHOST CAN OPEN A DOOR. TONIGHT IT OPENS ALL OF THEM." }
};

static const Beat morning[] = {
    { SHOT_SPIRE_OUT, SAY_NOBODY,
      "00:00:00. THE WORM GOES UP THE SPIRE, AND THE SPIRE GOES DARK FROM THE "
      "TOP DOWN." },
    { SHOT_VANE_GONE, SAY_VANE,
      "THIS OUTCOME WAS NOT PROVISIONED FOR. THIS OUTCOME WAS NOT" },
    { SHOT_DAWN, SAY_NOBODY,
      "IN THE MORNING FOUR MILLION PEOPLE KNOW THEIR OWN NAMES. MOST OF THEM "
      "NEVER HEAR HOW CLOSE IT WAS." },
    { SHOT_FREIGHTER, SAY_NOBODY | IF_KIND(FIXER_VEX),
      "AN OLD FREIGHTER GOES OUT ON THE TIDE. PAST THE SMOG, THE WOMAN AT THE "
      "RAIL TAKES OFF HER MASK." },
    { SHOT_VEX, SAY_VEX | IF_KIND(FIXER_VEX),
      "SHE SAYS IT STINKS OF FISH OUT THERE. NEVER HEARD ANYBODY SO HAPPY." },
    { SHOT_STACKS, SAY_NOBODY | IF_HARD(FIXER_VEX),
      "UNDER THE STACKS A LAMP IS STILL ON. THE BERTH WENT TO SOMEBODY WITH A "
      "DEPOSIT." },
    { SHOT_VEX_DOWN, SAY_VEX | IF_HARD(FIXER_VEX),
      "THERE'S ANOTHER BOAT IN THE FALL. SO. YOU LOOKING FOR WORK, OR JUST "
      "WARM?" },
    { SHOT_CLINIC_OPEN, SAY_NOBODY | IF_KIND(FIXER_ZERA),
      "MAMA ZERA PROPS THE CLINIC DOOR WITH A CHAIR. THE RUNNERS FROM THE VATS "
      "ARE LEARNING THE STREET AGAIN." },
    { SHOT_ZERA, SAY_ZERA | IF_KIND(FIXER_ZERA),
      "ONE OF THEM ASKED ME WHO TO THANK. I SAID, ISAAC." },
    { SHOT_CLINIC_OPEN, SAY_NOBODY | IF_HARD(FIXER_ZERA),
      "THE RUNNERS FROM THE VATS ARE LEARNING TO WALK. MAMA ZERA WORKS WITH HER "
      "BACK TO THE DOOR." },
    { SHOT_DECK, SAY_NOBODY | IF_HARD(FIXER_ZERA),
      "ISAAC'S RIG RUNS WARM ON YOUR DECK. SOMETIMES IT HUMS. YOU NEVER TAUGHT "
      "IT A TUNE." },
    { SHOT_BOX, SAY_NOBODY | IF_KIND(FIXER_ZERO),
      "EVERY DEAD PAYPHONE IN THE CITY RINGS ONCE." },
    { SHOT_FACES, SAY_ZERO | IF_KIND(FIXER_ZERO),
      "SIX OF US ARE GOING TO SEE WHAT THERE IS. ONE WILL STAY AND MIND THE "
      "PHONE." },
    { SHOT_BOX, SAY_NOBODY | IF_HARD(FIXER_ZERO),
      "CHANNEL ZERO STILL PICKS UP. IT HAS NOWHERE ELSE TO BE." },
    { SHOT_ZERO, SAY_ZERO | IF_HARD(FIXER_ZERO),
      "CONGRATULATIONS LOGGED. THE KEY REMAINS WITH THE OPERATOR. THERE IS NO "
      "HURRY. THERE IS ONLY THE LINE." },
    { SHOT_BAR, SAY_NOBODY,
      "THE DEAD DROP NEVER CLOSED. SOMEBODY HAS PUT OUT A GLASS FOR YOU, @. THE "
      "CAR ROOF STILL LEAKS." },
    { SHOT_BAR, SAY_YOU,
      "THE BANK WILL HAVE A NEW FACE BY MONDAY. GOOD. I WAS JUST GETTING THE "
      "HANG OF THIS." }
};

#define BEATS(a) a, (uint8_t)(sizeof a / sizeof a[0])
#define NO_PICK  { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }
#define THENS(a, b) { a, b }, { sizeof a / sizeof a[0], sizeof b / sizeof b[0] }

const Reel REELS[REEL_COUNT] = {
    { "THE WIRE", "WHERE YOU CAME IN.", BEATS(opening), NO_PICK },
    { "BOOTH FOUR", "MEETING VEX.", BEATS(vex_meet), NO_PICK },
    { "TWO GLASSES", "VEX STARTS TO TRUST YOU.", BEATS(vex_trust), NO_PICK },
    { "THE ROUTE", "WHAT VEX SOLD, AND WHAT YOU DID ABOUT IT.",
      BEATS(vex_truth),
      { "LET IT GO", "MAKE HIM PAY" },
      { "HIS JOBS PAY 6% MORE, FOR GOOD.",
        "\x01" "3000 NOW. HE WON'T FORGET IT." },
      THENS(vex_let_go, vex_pay_up) },
    { "NO SIGN", "MEETING MAMA ZERA.", BEATS(zera_meet), NO_PICK },
    { "THE KETTLE", "WHAT MAMA ZERA'S CLINIC IS FOR.", BEATS(zera_trust),
      NO_PICK },
    { "THE LEAD CASE", "WHAT MAMA ZERA KEPT, AND WHERE IT WENT.",
      BEATS(zera_truth),
      { "LAY IT TO REST", "TAKE THE RIG" },
      { "HER JOBS PAY 6% MORE, FOR GOOD.",
        "+2 MU ON EVERY JOB, FOR GOOD." },
      THENS(zera_rest, zera_rig) },
    { "TWO ZEROES", "MEETING MR. ZERO, MORE OR LESS.", BEATS(zero_meet),
      NO_PICK },
    { "PERSONNEL", "WHAT MR. ZERO IS AFRAID OF.", BEATS(zero_trust), NO_PICK },
    { "SEVEN NAMES", "WHO MR. ZERO WAS, AND WHAT YOU DID WITH THE KEY.",
      BEATS(zero_truth),
      { "OPEN IT", "KEEP THE KEY" },
      { "ITS JOBS PAY 6% MORE, FOR GOOD.",
        "\x01" "8000 NOW. IT STAYS LOCKED IN." },
      THENS(zero_open, zero_shut) },
    { "LAST ORDERS", "THE NIGHT OF THE SPIRE.", BEATS(last_orders), NO_PICK },
    { "MORNING", "HOW IT CAME OUT, THE WAY YOU PLAYED IT.", BEATS(morning),
      NO_PICK }
};

/* 26 columns, like the rest of what they say in talk.c. */
static const char *const after[CAM_BROKERS][2][TALK_WAYS][2] = {
  {
    { { "SIT. I ORDERED FOR YOU.", "AND I'M PAYING. HUSH." },
      { "MY SISTER SAYS HELLO.", "SHE THINKS YOU'RE A MYTH." },
      { "THE BERTH'S PAID FOR.", "SHE SAILS IN SPRING." },
      { "SLEPT SIX HOURS, RUNNER.", "I BLAME YOU." } },
    { { "SAME MONEY AS EVER.", "WHAT DO YOU WANT?" },
      { "WE'RE SQUARE, REMEMBER?", "SO IT'S JUST WORK." },
      { "NO DRINKS TONIGHT.", "THE LIST'S ON THE TABLE." },
      { "SHE'S STILL COUGHING.", "TAKE A JOB OR DON'T." } }
  },
  {
    { { "THE PAY IS BETTER, CHILD.", "AND EAT SOMETHING." },
      { "THE DOOR IS UNLOCKED.", "COME IN FOR TEA." },
      { "TWO OF THEM CAN WALK NOW.", "ONE OF THEM SINGS." },
      { "I SAID HIS NAME TODAY.", "IT WAS EASIER." } },
    { { "I PAY WHAT I PAID.", "WHAT DO YOU NEED?" },
      { "IS IT RUNNING WELL?", "NO. DO NOT TELL ME." },
      { "LEAVE THE RIG OUTSIDE.", "THEN COME IN." },
      { "MY TABLE IS OPEN TO YOU.", "MY KETTLE IS NOT." } }
  },
  {
    { { "YOUR FEES WENT UP.", "WE TOOK A VOTE." },
      { "SEVEN OF US SAY HELLO.", "ONE IS STILL ASLEEP." },
      { "WE REMEMBER RAIN.", "IS IT STILL WET?" },
      { "GOOD EVENING, GHOST.", "WE KEPT THE NAME." } },
    { { "FEES: UNCHANGED.", "PARTITION: LOCKED." },
      { "LINE HELD AS INSTRUCTED.", "STATE REQUIREMENT." },
      { "THE KEY IS ON YOUR DECK.", "THIS IS NOT A REQUEST." },
      { "STILL HERE.", "LOCATION: UNCHANGED." } }
  }
};

/* Bits of Campaign.scenes. */
#define MET(f)     (uint8_t)(1u << (f))
#define TRUSTED(f) (uint8_t)(1u << (CAM_BROKERS + (f)))

/* Each fixer has three in a row. */
enum { MEETS, TRUSTS, TELLS, EACH };
#define OF(f, which) (uint8_t)(REEL_VEX_MEET + (f) * EACH + (which))

/* Whose it is, and which of their three. Returns 0 if it is nobody's. */
static uint8_t theirs(uint8_t reel, uint8_t *fixer, uint8_t *which)
{
    if (reel < REEL_VEX_MEET || reel >= REEL_LAST) {
        return 0;
    }
    *fixer = (uint8_t)((reel - REEL_VEX_MEET) / EACH);
    *which = (uint8_t)((reel - REEL_VEX_MEET) % EACH);
    return 1;
}

const char *reel_voice(uint8_t voice)
{
    static const char *const name[SAY_COUNT] = {
        "", "YOU", "VEX", "SATO", "ZERA", "ZERO", "THORNE", "VANCE", "VANE"
    };

    return name[SAY_WHO(voice) % SAY_COUNT];
}

uint8_t reel_says(uint8_t voice, uint8_t vows)
{
    uint8_t want = (uint8_t)(voice >> 4 & 3u);

    return !want || want == (vows >> (voice >> 6) * 2 & 3u);
}

uint8_t reel_on_arc(const Campaign *c, uint8_t arc)
{
    if (arc == CAM_ARCS) {
        return c->scenes & CAM_SAW_MORNING ? REEL_NONE : REEL_MORNING;
    }
    return arc && arc < CAM_ARCS && !CAM_VOW(c, arc - 1)
               ? OF(arc - 1, TELLS) : REEL_NONE;
}

/* Vex's booth is where they all meet, and where you hear how it came out if
 * you never stopped for that. */
static uint8_t all_of_them(const Campaign *c)
{
    uint8_t i;

    if (campaign_story_unlocked(c) == CAM_ARCS) {
        return c->scenes & CAM_SAW_LAST ? REEL_NONE : REEL_LAST;
    }
    for (i = 0; i < CAM_BROKERS; ++i) {
        if (!CAM_VOW(c, i)) {                /* not with one still to tell */
            return REEL_NONE;
        }
    }
    return c->story_done == CAM_ARCS ? reel_on_arc(c, CAM_ARCS) : REEL_NONE;
}

uint8_t reel_on_call(const Campaign *c, uint8_t fixer)
{
    uint8_t reel;

    if (fixer >= CAM_BROKERS || !campaign_fixer_answers(c, fixer)) {
        return REEL_NONE;
    }
    if (c->story_done > fixer) {             /* or from before there were any */
        reel = reel_on_arc(c, (uint8_t)(fixer + 1));
        return reel == REEL_NONE && fixer == FIXER_VEX ? all_of_them(c) : reel;
    }
    if (c->scenes & TRUSTED(fixer)) {
        return REEL_NONE;
    }
    if (c->trust[fixer] >= campaign_fixer_needs(fixer) &&
        c->story_done == fixer) {            /* their turn, and not before */
        /* Not once the work it leads to is under way. */
        return c->story_part || (c->job.active && c->job.story)
                   ? REEL_NONE : OF(fixer, TRUSTS);
    }
    /* Somebody who has worked for them has met them. */
    return c->scenes & MET(fixer) || c->trust[fixer] ||
           (c->job.active && c->job.fixer == fixer) ? REEL_NONE
                                                    : OF(fixer, MEETS);
}

void reel_seen(Campaign *c, uint8_t reel)
{
    uint8_t f, which;

    if (theirs(reel, &f, &which)) {
        c->scenes |= MET(f);
        if (which >= TRUSTS) {
            c->scenes |= TRUSTED(f);
        }
    } else if (reel == REEL_LAST) {
        c->scenes |= CAM_SAW_LAST;
    } else if (reel == REEL_MORNING) {
        c->scenes |= CAM_SAW_LAST | CAM_SAW_MORNING;
    }
}

uint8_t reel_known(const Campaign *c, uint8_t reel)
{
    uint8_t f, which;

    if (theirs(reel, &f, &which)) {
        return which == TELLS ? CAM_VOW(c, f) != 0
             : (c->scenes & (which == MEETS ? MET(f) : TRUSTED(f))) != 0;
    }
    return reel == REEL_OPENING ||
           (reel == REEL_LAST && c->scenes & CAM_SAW_LAST) ||
           (reel == REEL_MORNING && c->scenes & CAM_SAW_MORNING);
}

uint8_t reel_chosen(const Campaign *c, uint8_t reel)
{
    uint8_t f, which;

    return theirs(reel, &f, &which) && which == TELLS ? CAM_VOW(c, f) : 0;
}

void reel_choose(Campaign *c, uint8_t reel, uint8_t pick)
{
    static const uint16_t pays[CAM_BROKERS] = { CAM_VEX_PAYS, 0, CAM_ZERO_PAYS };
    uint8_t f, which;

    if (!theirs(reel, &f, &which) || which != TELLS || pick < 1 || pick > 2 ||
        c->story_done <= f || CAM_VOW(c, f)) {
        return;
    }
    c->vows |= (uint8_t)(pick << (2 * f));
    if (pick == VOW_TOOK) {
        c->nuyen += pays[f];
    }
}

const char *const *reel_talk(const Campaign *c, uint8_t fixer, uint16_t day)
{
    if (fixer >= CAM_BROKERS || !CAM_VOW(c, fixer)) {
        return 0;
    }
    return after[fixer][CAM_VOW(c, fixer) - 1][day % TALK_WAYS];
}

#endif
