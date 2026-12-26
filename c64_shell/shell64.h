/*
 * The Commodore 64 shell. The rules are core/, compiled as they are; this
 * draws them on the 40x25 screen at $0400 and reads the keys and the stick.
 *
 * The program is too big to sit in memory at once. Everything here and the
 * rules every screen needs stay put; the title, the hub, the job and Bit
 * Jumper take turns in one overlay slot under $D000, loaded from the disk or
 * copied from the cartridge. Anything that must outlive a swap is a plain
 * global (BSS), never an initialised one, and never a pointer into another
 * overlay.
 *
 * To make the room, the KERNAL ROM is switched out and most variables live in
 * the RAM under it (the HIBSS segment). It is switched back in only to scan
 * the keyboard and to talk to the drive, and nothing up there is read then.
 */
#ifndef SHELL64_H
#define SHELL64_H

#include <stdint.h>

#include "bit_jumper_core.h"
#include "campaign.h"
#include "mission.h"
#include "sid_audio.h"

/* --- the machine --------------------------------------------------------- */
#define SCREEN   ((uint8_t *)0x0400)
#define COLOR    ((uint8_t *)0xD800)
#define VREG(r)   (*(uint8_t *)(0xD000 + (r)))
#define SIDREG      ((uint8_t *)0xD400)
#define COLS     40
#define ROWS     25

enum {
    BLACK = 0, WHITE, RED, CYAN, PURPLE, GREEN, BLUE, YELLOW,
    ORANGE, BROWN, LRED, DGREY, MGREY, LGREEN, LBLUE, LGREY
};

/* Screen codes used for drawing. */
#define G_SPACE   0x20
#define G_HLINE   0x40
#define G_DOT     0x51
#define G_CROSS   0x5B
#define G_VLINE   0x5D
#define G_LHALF   0x61
#define G_RHALF   0xE1
#define G_LBAR    0x65          /* two pixels at the left edge             */
#define G_RBAR    0x67
#define G_CHECK   0x66
#define G_TOP     0x77          /* two pixels along the top                */
#define G_TL      0x70
#define G_TR      0x6E
#define G_BL      0x6D
#define G_BR      0x7D
#define G_BLOCK   0xA0

/* --- input --------------------------------------------------------------- */
enum Key {
    K_NONE = 0, K_UP = 1, K_DOWN, K_LEFT, K_RIGHT, K_OK, K_BACK, K_DEL,
    K_F1, K_F3
};
/* Anything else is the letter or sign itself; letters are unshifted. */

/* Wait for the next frame and keep the music going. */
void frame(void);
/* The next key or stick movement, or K_NONE. */
uint8_t get_key(void);
/* Held stick directions and keys, as BJ_IN_* bits. */
uint8_t held_keys(void);
void flush_keys(void);

/* --- text ---------------------------------------------------------------- */
uint8_t screen_code(char ch);
void cls(void);
void put(uint8_t x, uint8_t y, const char *s, uint8_t color);
/* s in exactly w cells, padded with spaces; rev shows it as a bar. */
void field(uint8_t x, uint8_t y, uint8_t w, const char *s, uint8_t color,
           uint8_t rev);
void chr(uint8_t x, uint8_t y, uint8_t code, uint8_t color);
void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t code, uint8_t color);
void box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
extern char line[64];
/* Where put, chr, fill, box and field draw: normally SCREEN and COLOR. */
extern uint8_t *draw_chars, *draw_colors;

/* --- what the screens share ---------------------------------------------- */
extern char log_text[3][40];     /* the last things that happened           */
extern uint8_t music_off;        /* no theme on the title and in the hub    */
extern uint8_t saved_game;       /* there is one on the disk                */
extern uint8_t fresh_hub;        /* a game was just started or loaded       */
void say(const char *fmt, ...);
void save_now(void);             /* save, and say if it failed              */
uint8_t theme(void);             /* the title's track, or silence           */

/* --- sound --------------------------------------------------------------- */
extern uint8_t sound_flags;      /* SID_FLAG_* for the next frames          */
void music(uint8_t track);
void silence(void);

/* --- the disk ------------------------------------------------------------ */
uint8_t save_game(void);         /* 1 if it was written                     */
uint8_t load_game(void);         /* a CAM_LOAD_* code; 4 if there is none   */
uint8_t has_save(void);
#define LOAD_NO_FILE 4

/* --- overlays ------------------------------------------------------------ */
#define OVL_HUB   1
#define OVL_JOB   2
#define OVL_DECK  3
#define OVL_END   4              /* the title, a new game, a saved one      */
void load_overlay(uint8_t n);
/* From the cartridge, if that is what booted us. */
uint8_t cart_present(void);
void cart_load(uint8_t n);

/* irq.s: a raster split that scrolls the middle of the screen, and the
 * keyboard scan. */
void irq_install(void);
void irq_off(void);
void irq_on(void);
extern uint8_t frame_count;
extern uint8_t split_scroll;     /* $D016 for the split rows                */

/* --- where to next ------------------------------------------------------- */
enum Where { W_TITLE, W_HUB, W_SETTLE, W_JOB, W_DECK };

/* Why the job overlay asked for the deck. */
#define DECK_SCOUT    0
#define DECK_CONSOLE  1

extern Campaign camp;
extern Mission mis;
extern BitJumperConfig deck_cfg;
extern uint8_t deck_why;         /* DECK_*                                  */
extern uint8_t deck_auto;        /* run AUTORUN.SH                          */
extern uint8_t deck_played;      /* 0 if the netrunner backed out           */
extern uint8_t job_resume;       /* the job overlay is coming back          */

/* Each overlay's way in. */
uint8_t end_run(void);           /* each returns the next Where             */
uint8_t hub_run(uint8_t where);
uint8_t job_run(void);
uint8_t deck_run(void);

#endif
