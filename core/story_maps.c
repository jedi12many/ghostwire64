/*
 * The ten story sites, room by room: hand-built, so that a story job never
 * plays like a contract. Rooms, guards and rules are those of
 * ghostwire_64_fixer_story_arcs_finale_bible.md, in mission order.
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
    /* Vex: DEAD MAN'S TAPE */
    { 2, RULE_TIMED_SWEEP, {
        { "PIER NINE GATE",
          { DOCK, DOCK, WELDER, __ }, 0, PLACE_YARD },
        { "CUSTOMS LOCKUP",
          { DOCK, DOCK, WELDER, __ }, 1, PLACE_SERVERS },
        { "", { __, __, __, __ }, 0, PLACE_HALL } } },

    /* IRON MANIFEST */
    { 3, RULE_UPLINK, {
        { "SWITCHYARD ALLEY",
          { DOCK, DOCK, ENFORCER, __ }, 0, PLACE_ALLEY },
        { "FREIGHT DISPATCH",
          { DOCK, LOADER, __, __ }, 0, PLACE_OFFICE },
        { "MAINFRAME ARCHIVE",
          { DOCK, ENFORCER, WELDER, __ }, 0, PLACE_SERVERS } } },

    /* PIER ZERO BURN */
    { 3, RULE_NONE, {
        { "SMELTER APPROACH",
          { DOCK, ENFORCER, __, __ }, 0, PLACE_YARD },
        { "COOLANT HALL",
          { DOCK, DOCK, LOADER, __ }, 0, PLACE_HALL },
        { "RELAY COMMAND",
          { DOCK, ENFORCER, LOADER, __ }, 0, PLACE_SERVERS } } },

    /* Mama Zera: CLINIC RAID */
    { 3, RULE_NONE, {
        { "INTAKE GARAGE",
          { LAB, LAB, BIO, __ }, 0, PLACE_GARAGE },
        { "STERILE HALL",
          { BIO, HOUND, HOUND, __ }, 1, PLACE_HALL },
        { "COLD STORAGE LAB",
          { BIO, BIO, HOUND, __ }, 1, PLACE_LAB } } },

    /* VAT GROWN GHOSTS */
    { 3, RULE_VIP, {
        { "BIO-CONTAINMENT",
          { BIO, BIO, TOXIN, __ }, 1, PLACE_LAB },
        { "NEURAL RACK BAY",
          { TOXIN, BRUTE, __, __ }, 1, PLACE_SERVERS },
        { "DECON EXIT",
          { TOXIN, TOXIN, BRUTE, __ }, 0, PLACE_HALL } } },

    /* DOCTOR THORNES LAB */
    { 2, RULE_SURGE, {
        { "FOUNDRY STAIRWELL",
          { TOXIN, BIO, BRUTE, __ }, 0, PLACE_STAIRS },
        { "SYNTHESIS CORE",
          { JUGGER, TOXIN, BRUTE, __ }, 1, PLACE_LAB },
        { "", { __, __, __, __ }, 0, PLACE_HALL } } },

    /* Mr. Zero: GLASS SIGNAL */
    { 3, RULE_UPLINK, {
        { "BROADCAST LOBBY",
          { OPTIC, OPTIC, PULSEBOT, __ }, 1, PLACE_LOBBY },
        { "MIXING SUITE",
          { SONIC, SONIC, OPTIC, __ }, 0, PLACE_OFFICE },
        { "TRANSMITTER ROOF",
          { SONIC, SONIC, STROBE, __ }, 1, PLACE_ROOF } } },

    /* SILENT BOARDROOM */
    { 3, RULE_NONE, {
        { "VIP ELEVATOR",
          { SONIC, SONIC, STROBE, __ }, 1, PLACE_STAIRS },
        { "SKYBRIDGE HALL",
          { SONIC, STROBE, BLADE, __ }, 1, PLACE_HALL },
        { "EXECUTIVE SUITE",
          { SONIC, SONIC, BLADE, __ }, 0, PLACE_SUITE } } },

    /* LEDGER ZERO */
    { 3, RULE_AIRGAP, {
        { "BULLION CHECKPOINT",
          { SERGEANT, SERGEANT, BIPEDAL, __ }, 1, PLACE_LOBBY },
        { "LASER CORRIDOR",
          { SERGEANT, BIPEDAL, BIPEDAL, __ }, 1, PLACE_HALL },
        { "COLD STORAGE VAULT",
          { CAPTAIN, BIPEDAL, BIPEDAL, __ }, 1, PLACE_VAULT } } },

    /* GHOSTWIRE OVERRIDE */
    { 3, RULE_BOSS, {
        { "SPIRE ATRIUM",
          { SERGEANT, SERGEANT, BIPEDAL, __ }, 0, PLACE_LOBBY },
        { "ORBITAL ELEVATOR",
          { CAPTAIN, BIPEDAL, SERGEANT, __ }, 1, PLACE_STAIRS },
        { "TETHER ROOFTOP",
          { ONI, CAPTAIN, __, __ }, 1, PLACE_ROOF } } }
};

const StoryMap *story_map(uint8_t arc, uint8_t part)
{
    return &STORY_MAPS[story_index(arc, part)];
}
