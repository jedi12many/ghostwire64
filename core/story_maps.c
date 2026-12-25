/*
 * The twelve story sites, room by room: hand-built, so that a story job never
 * plays like a contract. DRAFT: the layouts and room names are mine; the
 * targets, levels and special rules follow section 5 of the mission bible.
 */
#include "mission.h"

/* Archetypes: seven to a corp, in CORP_ENEMY_TABLE order. */
enum {
    DOCK = 0, WELDER, ENFORCER, LOADER, HEAVY, SIEGE, ONI,
    MALL, CAMDRONE, OPTIC, PULSEBOT, SONIC, STROBE, BLADE,
    LAB, CHEM, BIO, HOUND, TOXIN, BRUTE, JUGGER,
    LOBBY, TELLER, OFFICER, WALKER, SERGEANT, BIPEDAL, CAPTAIN
};
#define __ MIS_NONE

const StoryMap STORY_MAPS[STORY_PARTS] = {
    /* I. DEAD MAN'S TAPE */
    { 2, RULE_NONE, {
        { "CONTAINER YARD", { DOCK, DOCK, __, __ }, 0 },
        { "CUSTOMS OFFICE", { DOCK, WELDER, __, __ }, 1 },
        { "", { __, __, __, __ }, 0 } } },
    { 3, RULE_TIMED_SWEEP, {
        { "LOADING CRANES", { WELDER, WELDER, __, __ }, 0 },
        { "CUSTOMS HALL", { DOCK, DOCK, WELDER, __ }, 0 },
        { "EVIDENCE CAGE", { DOCK, WELDER, __, __ }, 1 } } },

    /* II. GLASS SIGNAL */
    { 3, RULE_NONE, {
        { "MIDTOWN ARCADE", { MALL, CAMDRONE, MALL, __ }, 0 },
        { "COURIER HUB", { OPTIC, CAMDRONE, MALL, __ }, 1 },
        { "CODE ROOM", { OPTIC, PULSEBOT, MALL, __ }, 0 } } },
    { 3, RULE_UPLINK, {
        { "SPIRE LOBBY", { OPTIC, PULSEBOT, CAMDRONE, __ }, 0 },
        { "SIGNAL DECK", { PULSEBOT, PULSEBOT, OPTIC, __ }, 1 },
        { "BROADCAST CONSOLE", { SONIC, OPTIC, __, __ }, 0 } } },

    /* III. VAT-GROWN GHOSTS */
    { 3, RULE_NONE, {
        { "CLEANROOM A", { LAB, CHEM, BIO, __ }, 0 },
        { "ARCHIVE", { BIO, HOUND, LAB, __ }, 1 },
        { "RECORDS VAULT", { TOXIN, BIO, CHEM, __ }, 0 } } },
    { 3, RULE_NONE, {
        { "LOADING BAY", { HOUND, HOUND, BIO, __ }, 0 },
        { "LIFT SHAFT", { TOXIN, CHEM, CHEM, __ }, 1 },
        { "DISPATCH", { BRUTE, BIO, HOUND, __ }, 0 } } },
    { 3, RULE_VIP, {
        { "NEURAL LAB", { TOXIN, BIO, HOUND, __ }, 1 },
        { "HOLDING PENS", { BRUTE, TOXIN, CHEM, __ }, 0 },
        { "EXTRACTION TUNNEL", { TOXIN, HOUND, BIO, __ }, 1 } } },

    /* IV. LEDGER ZERO */
    { 3, RULE_NONE, {
        { "AUDIT FLOOR", { OFFICER, WALKER, LOBBY, __ }, 0 },
        { "SERVER STACKS", { SERGEANT, BIPEDAL, TELLER, __ }, 1 },
        { "PARTNERS SUITE", { SERGEANT, BIPEDAL, OFFICER, __ }, 1 } } },
    { 3, RULE_AIRGAP, {
        { "SUB-BASEMENT", { OFFICER, WALKER, WALKER, __ }, 0 },
        { "BLAST DOORS", { SERGEANT, BIPEDAL, OFFICER, __ }, 1 },
        { "THE COLD VAULT", { ONI, SERGEANT, WALKER, __ }, 1 } } },

    /* V. GHOSTWIRE OVERRIDE */
    { 2, RULE_NONE, {
        { "TETHER BASE", { SERGEANT, BIPEDAL, BIPEDAL, __ }, 1 },
        { "FREIGHT PLATFORM", { CAPTAIN, OFFICER, SERGEANT, __ }, 1 },
        { "", { __, __, __, __ }, 0 } } },
    { 2, RULE_NONE, {
        { "DATA SPINE", { BIPEDAL, BIPEDAL, SERGEANT, __ }, 1 },
        { "BLACK ICE NURSERY", { CAPTAIN, BIPEDAL, SERGEANT, __ }, 0 },
        { "", { __, __, __, __ }, 0 } } },
    { 3, RULE_BOSS, {
        { "ROOF GARDEN", { SERGEANT, SERGEANT, BIPEDAL, __ }, 1 },
        { "ORBITAL DISH", { CAPTAIN, BIPEDAL, SERGEANT, __ }, 1 },
        { "APEX PLATFORM", { ONI, BIPEDAL, __, __ }, 1 } } }
};

const StoryMap *story_map(uint8_t act, uint8_t part)
{
    uint8_t i, index = 0;

    for (i = 1; i < act; ++i) {
        index = (uint8_t)(index + STORY_ACTS[i - 1].parts);
    }
    index = (uint8_t)(index + part);
    return &STORY_MAPS[index < STORY_PARTS ? index : STORY_PARTS - 1];
}
