/*
 * State behind the persistent 40x25 split-screen UI.
 * Portable: stdint.h only, fixed sizes, no heap. The PC shell draws it now;
 * the C64 build will draw it later.
 */
#ifndef UI_STATE_H
#define UI_STATE_H

#include <stdint.h>

#define UI_COLS 40
#define UI_ROWS 25

/* Primary pane modes, in rail order. */
#define UI_MODE_DOSSIER 0
#define UI_MODE_HACK    1
#define UI_MODE_MAP     2
#define UI_MODE_CAM     3
#define UI_MODE_COUNT   4

/* Roster slots: 0 is the deck, 1-4 are runners, 5 is the wheelman. */
#define UI_SLOT_DECK    0
#define UI_SLOT_DRV     5
#define UI_SLOT_COUNT   6
#define UI_CREW_COUNT   5     /* slots 1..5 */

#define UI_LOG_LINES    2

typedef struct {
    char name[6];
    char intent[7];
    uint8_t hp;
    uint8_t hp_max;
} UiRunner;

typedef struct {
    uint8_t mode;             /* UI_MODE_*                                  */
    uint8_t slot;             /* selected roster slot                       */

    uint8_t level;
    uint8_t rep;
    uint16_t nuyen;
    char arc[6];
    uint8_t trace_pct;
    uint8_t heat_pct;

    uint8_t mu_used;
    uint8_t mu_max;
    uint8_t cool;
    uint8_t cap;

    UiRunner crew[UI_CREW_COUNT];
    char log[UI_LOG_LINES][UI_COLS + 1];

    uint8_t alert_color;      /* pane frame flash, VIC-II colour            */
    uint8_t alert_ticks;
} UiState;

#endif
