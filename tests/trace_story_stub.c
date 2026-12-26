/* The fixers' stories, without their words. With them the mission trace does
 * not fit a 64K machine, and the trace only needs each mission's numbers; the
 * hub trace compares the real story.c. */
#include "hub.h"

#define M(corp, sec, reward) \
    { "", corp, sec, reward, "", { "", "", "", "", "" }, { "", "", "" } }

const StoryArc STORY_ARCS[CAM_ARCS] = {
    { "", FIXER_VEX,  CAM_ARC_PARTS },
    { "", FIXER_ZERA, CAM_ARC_PARTS },
    { "", FIXER_ZERO, CAM_ARC_PARTS },
    { "", FIXER_VEX,  1 }
};

const StoryMission STORY_MISSIONS[CAM_MISSIONS] = {
    M(CORP_KUROGANE, 2, 2400),  M(CORP_KUROGANE, 3, 3600),
    M(CORP_KUROGANE, 4, 5000),  M(CORP_VANGUARD, 4, 4800),
    M(CORP_VANGUARD, 6, 7500),  M(CORP_VANGUARD, 7, 10500),
    M(CORP_AETHER,   5, 6800),  M(CORP_AETHER,   7, 10200),
    M(CORP_OMNIBANK, 8, 16000), M(CORP_OMNIBANK, 10, 50000u)
};

uint8_t story_index(uint8_t arc, uint8_t part)
{
    uint8_t i = (uint8_t)((uint8_t)(arc - 1) * CAM_ARC_PARTS + part);

    return i < CAM_MISSIONS ? i : CAM_MISSIONS - 1;
}

const StoryMission *story_mission(uint8_t arc, uint8_t part)
{
    return &STORY_MISSIONS[story_index(arc, part)];
}
