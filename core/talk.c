/*
 * What the fixers say on the phone and after a job, from
 * ghostwire_64_fixer_story_arcs_finale_bible.md, and what the cyberware is
 * called. Only the screens want these, so they stay out of story.c and hub.c,
 * and out of builds that draw nothing.
 */
#include "hub.h"

const char *const FIXER_TALK[HUB_FIXERS][TALK_COUNT][TALK_WAYS][2] = {
    {                                    /* Vex */
      { { "VEX HERE. TALK FAST.",
          "CLOCK IS RUNNING." },
        { "YOU GOT CRED OR",
          "JUST WASTING MY AIR?" },
        { "NEW VOICE ON THE LINE.",
          "MAKE IT WORTH MY CUT." },
        { "DEAD DROP BOOTH FOUR.",
          "STATE YOUR BUSINESS." } },
      { { "GOOD TIMING, RUNNER.",
          "GOT FRESH TAPE FOR YOU." },
        { "VEX ON THE WIRE.",
          "YOUR CREW STILL BREATHING?" },
        { "POURED TWO DRINKS.",
          "WE GOT WORK TO DO." },
        { "MY FAVORITE GHOST.",
          "READY TO EARN SOME YEN?" } },
      { { "TOO GREEN FOR MY LIST.",
          "COME BACK WITH SCARS." },
        { "MY JOBS EAT ROOKIES.",
          "GET SOME CRED FIRST." },
        { "WRONG NUMBER, KID.",
          "TRY THE DOCK BOARDS." },
        { "NO CRED, NO CONTRACT.",
          "CLICK." } },
      { { "CLEAN WORK. YEN WIRED.",
          "MY FIFTEEN IS TAKEN." },
        { "NOT BAD AT ALL.",
          "KEPT THE HEAT OFF ME." },
        { "SMOOTH EXTRACTION.",
          "SAME BOOTH TOMORROW." },
        { "YOU EARNED YOUR CUT.",
          "DRINKS ARE ON ME." } },
      { { "SLOPPY. REAL SLOPPY.",
          "CORPS ARE SNIFFING AROUND." },
        { "YOU BURNED THE BLOCK.",
          "DONT CALL FOR A DAY." },
        { "LOST THE EDGE OUT THERE.",
          "FIX YOUR CREW." },
        { "BAD FOR BUSINESS.",
          "MY CUT STILL STANDS." } }
    },
    {                                    /* Mama Zera */
      { { "MAMA ZERA SPEAKING.",
          "KEEP YOUR HANDS STEADY." },
        { "YOU CALL MY CLINIC",
          "ONLY WHEN IT BLEEDS." },
        { "STATE YOUR NAME, RUNNER.",
          "MY TIME SAVES LIVES." },
        { "I FIX MEAT AND WIRE.",
          "WHAT DO YOU NEED?" } },
      { { "BLESSINGS, CHILD.",
          "THE CLINIC DOOR IS OPEN." },
        { "GOOD TO HEAR YOUR PULSE.",
          "READY FOR A MERCY RUN?" },
        { "TEA IS WARM, RUNNER.",
          "VANGUARD MADE A MISTAKE." },
        { "MY FAVORITE SURGEONS.",
          "LET US SAVE SOME SOULS." } },
      { { "YOU ARE NOT READY, CHILD.",
          "COME BACK ALIVE LATER." },
        { "VANGUARD WILL EAT YOU.",
          "BUILD YOUR CREW FIRST." },
        { "TOO YOUNG FOR MY TABLE.",
          "EARN MORE CRED." },
        { "CALL ME WHEN YOUR HANDS",
          "STOP SHAKING." } },
      { { "CLEAN INCISION, RUNNER.",
          "YOUR CREW IS PATCHED." },
        { "WELL DONE, CHILD.",
          "MY CUT COVERS THE STIMS." },
        { "NOBODY LEFT BEHIND.",
          "THAT IS HOW WE WORK." },
        { "THEIR HEARTS STILL BEAT.",
          "YEN IS IN YOUR ACCOUNT." } },
      { { "TOO MUCH BLOOD TODAY.",
          "BRING THEM TO MY TABLE." },
        { "A MESSY OPERATION.",
          "DO NOT RUSH NEXT TIME." },
        { "YOU LOST YOUR NERVE.",
          "REST YOUR CREW." },
        { "VANGUARD LAUGHS TONIGHT.",
          "WE DO BETTER NEXT RUN." } }
    },
    {                                    /* Mr. Zero */
      { { "CARRIER DETECTED.",
          "IDENTIFY OR DISCONNECT." },
        { "CHANNEL ZERO IS OPEN.",
          "STATE CAPABILITY." },
        { "ANOMALY LOGGED.",
          "DO YOU SEEK CONTRACT?" },
        { "NO NAMES ON THIS LINE.",
          "ONLY BANDWIDTH." } },
      { { "NODE RECOGNIZED.",
          "UPLOADING TARGET DATA." },
        { "SIGNAL CLARITY: OPTIMAL.",
          "NEXT VECTOR IS READY." },
        { "WELCOME BACK, GHOST.",
          "THE SPIRE IS LISTENING." },
        { "SYNCHRONIZED.",
          "PROCEED TO BRIEFING." } },
      { { "INSUFFICIENT CLEARANCE.",
          "TERMINATING LINK." },
        { "PROBABILITY OF SURVIVAL:",
          "BELOW THRESHOLD." },
        { "UPGRADE HARDWARE FIRST.",
          "CARRIER DROPPED." },
        { "ACCESS DENIED.",
          "RETURN AT HIGHER TIER." } },
      { { "OBJECTIVE VERIFIED.",
          "FUNDS TRANSFERRED." },
        { "CLEAN EXECUTION.",
          "TRACE SIGNATURE: ZERO." },
        { "ANOMALY CONTAINED.",
          "STANDBY FOR NEXT NODE." },
        { "EFFICIENCY EXCEEDS",
          "PROJECTED PARAMETERS." } },
      { { "SUBOPTIMAL OUTCOME.",
          "TRACE ELEVATED." },
        { "PARAMETERS COMPROMISED.",
          "RECALIBRATE CREW." },
        { "NOISE DETECTED ON BUS.",
          "PURGING LOCAL LOGS." },
        { "FAILURE LOGGED.",
          "DO NOT REPEAT." } }
    }
};

/* Cyberware, and what it does. The level up page has room for the last word of
 * a name, so there are always two. */
static const char *cyber_names[CYB_COUNT] = {
    "TARGET EYES", "REFLEX WIRE", "KILL CHIP", "SKIN PLATE",
    "SECOND HEART", "ARM BLADES", "NANO BLOOD", "RELAY PORT"
};
static const char *cyber_what[CYB_COUNT] = {
    "HITS MORE OFTEN: +2 AIM", "1 TURN IN 5: FIRES TWICE",
    "CRITICAL HIT ON 17 TO 20", "SOAKS 1 MORE FROM A HIT",
    "SHRUGS OFF 1 KNOCKOUT", "CUTS BACK, HAND TO HAND",
    "HEALS UP BETWEEN ROOMS", "+3 MU FOR YOUR HACKS"
};

const char *hub_cyber_name(uint8_t which)
{
    return cyber_names[which % CYB_COUNT];
}

const char *hub_cyber_what(uint8_t which)
{
    return cyber_what[which % CYB_COUNT];
}
