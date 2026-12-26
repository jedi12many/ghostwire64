/* The part of the C64 build that stays in memory. See c64.h. */
#include <cbm.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell64.h"

#define JOY_REPEAT_FIRST 15      /* frames a direction is held before it    */
#define JOY_REPEAT       4       /* repeats, and between repeats            */

/* KERNAL variables. */
#define K_DEVICE   (*(uint8_t *)0x00BA)
#define K_KEYCODE  (*(uint8_t *)0x00CB)   /* matrix code held down          */
#define K_BUFFERED (*(uint8_t *)0x00C6)
#define K_REPEAT   (*(uint8_t *)0x028A)
#define K_SHIFT    (*(uint8_t *)0x028D)
#define K_NOCASE   (*(uint8_t *)0x0291)   /* lock out SHIFT + C=            */

/* The linker's idea of where the high variables are. */
extern uint8_t _HIBSS_RUN__[];
extern uint8_t _HIBSS_SIZE__[];
#define KEYBUF     ((uint8_t *)0x0277)
#define CPU_PORT   (*(uint8_t *)0x0001)
#define PORT_ROMS  0x36          /* KERNAL and I/O                          */
#define PORT_RAM   0x35          /* I/O, and RAM where the KERNAL was       */

uint8_t sound_flags;
char line[64];

static uint8_t device;
static uint8_t loaded;           /* which overlay is in                     */
static uint8_t joy_was, joy_wait;

/* --- sound --------------------------------------------------------------- */

void frame(void)
{
    uint8_t was = frame_count, i;

    while (frame_count == was) {
    }
    sid_audio_tick(sound_flags);
    for (i = 0; i < SID_REG_COUNT; ++i) {
        SIDREG[i] = sid_regs[i];
    }
}

void music(uint8_t track)
{
    if (sid_audio.track != track) {
        sid_audio_set_track(track);
    }
}

void silence(void)
{
    uint8_t i;

    for (i = 0; i < SID_REG_COUNT; ++i) {
        SIDREG[i] = 0;
    }
}

/* --- input --------------------------------------------------------------- */

/* Port 2's up, down, left, right and fire, as set bits. It is in irq.s: cc65
 * would drop the read that follows the write to the same address. */
uint8_t stick(void);

void flush_keys(void)
{
    K_BUFFERED = 0;
    joy_was = stick();
    joy_wait = JOY_REPEAT_FIRST;
}

/* Take a key off the KERNAL's queue, without the KERNAL. */
static uint8_t next_key(void)
{
    uint8_t k = 0;

    __asm__("sei");
    if (K_BUFFERED) {
        k = KEYBUF[0];
        memmove(KEYBUF, KEYBUF + 1, --K_BUFFERED);
    }
    __asm__("cli");
    return k;
}

uint8_t get_key(void)
{
    uint8_t joy = stick(), fresh, k;

    if (joy) {
        K_BUFFERED = 0;          /* the stick shows up as phantom keys      */
        fresh = (uint8_t)(joy & ~joy_was);
        if (joy != joy_was) {
            joy_wait = JOY_REPEAT_FIRST;
        } else if (!(joy & 0x10) && !--joy_wait) {
            fresh = joy;
            joy_wait = JOY_REPEAT;
        }
        joy_was = joy;
        if (fresh & 0x10) {
            return K_OK;
        }
        if (fresh & 0x01) {
            return K_UP;
        }
        if (fresh & 0x02) {
            return K_DOWN;
        }
        if (fresh & 0x04) {
            return K_LEFT;
        }
        if (fresh & 0x08) {
            return K_RIGHT;
        }
        return K_NONE;
    }
    joy_was = 0;
    k = next_key();
    switch (k) {
    case 0:    return K_NONE;
    case 0x91: return K_UP;
    case 0x11: return K_DOWN;
    case 0x9D: return K_LEFT;
    case 0x1D: return K_RIGHT;
    case 0x0D: return K_OK;
    case 0x14: return K_DEL;
    case 0x03:                   /* RUN/STOP */
    case 0x5F: return K_BACK;    /* the left arrow key */
    case 0x85: return K_F1;
    case 0x86: return K_F3;
    default:
        /* A shifted letter is the same letter. */
        return k >= 0xC1 && k <= 0xDA ? (uint8_t)(k - 0x80) : k;
    }
}

uint8_t held_keys(void)
{
    uint8_t joy = stick(), in = 0, shift = (uint8_t)(K_SHIFT & 1);

    if (joy) {
        K_BUFFERED = 0;
        if (joy & 0x01) {
            in |= BJ_IN_UP;
        }
        if (joy & 0x02) {
            in |= BJ_IN_DOWN;
        }
        if (joy & 0x04) {
            in |= BJ_IN_LEFT;
        }
        if (joy & 0x08) {
            in |= BJ_IN_RIGHT;
        }
        if (joy & 0x10) {
            in |= BJ_IN_FIRE;
        }
        return in;
    }
    /* Failing that, the one key the KERNAL sees held. */
    switch (K_KEYCODE) {
    case 9:  return BJ_IN_UP;                        /* W     */
    case 13: return BJ_IN_DOWN;                      /* S     */
    case 10: return BJ_IN_LEFT;                      /* A     */
    case 18: return BJ_IN_RIGHT;                     /* D     */
    case 60:                                         /* space */
    case 1:                                          /* RETURN */
    case 21: return BJ_IN_FIRE;                      /* F     */
    case 7:  return shift ? BJ_IN_UP : BJ_IN_DOWN;   /* cursor keys */
    case 2:  return shift ? BJ_IN_LEFT : BJ_IN_RIGHT;
    default: return 0;
    }
}

/* --- text ---------------------------------------------------------------- */

uint8_t screen_code(char ch)
{
    uint8_t c = (uint8_t)ch;

    if (c >= 0x41 && c <= 0x5A) {
        return (uint8_t)(c - 0x40);
    }
    if (c >= 0xC1 && c <= 0xDA) {
        return (uint8_t)(c - 0xC0);
    }
    if (c >= 0x61 && c <= 0x7A) {
        return (uint8_t)(c - 0x60);
    }
    if (c == 0xA4 || c == 0x5F) {
        return 0x64;             /* an underline */
    }
    if (c == 0x5B) {
        return 0x1B;
    }
    if (c == 0x5D) {
        return 0x1D;
    }
    return c < 0x20 || c > 0x3F ? G_SPACE : c;
}

/* Where the drawing below goes: the screen, or a copy of a band of it. */
uint8_t *draw_chars = SCREEN, *draw_colors = COLOR;

void cls(void)
{
    memset(SCREEN, G_SPACE, COLS * ROWS);
}

void chr(uint8_t x, uint8_t y, uint8_t code, uint8_t color)
{
    unsigned at = y * COLS + x;

    draw_chars[at] = code;
    draw_colors[at] = color;
}

void put(uint8_t x, uint8_t y, const char *s, uint8_t color)
{
    unsigned at = y * COLS + x;

    for (; *s && x < COLS; ++x, ++s, ++at) {
        draw_chars[at] = screen_code(*s);
        draw_colors[at] = color;
    }
}

void field(uint8_t x, uint8_t y, uint8_t w, const char *s, uint8_t color,
           uint8_t rev)
{
    unsigned at = y * COLS + x;
    uint8_t flip = rev ? 0x80 : 0;

    for (; w; --w, ++at) {
        draw_chars[at] = (uint8_t)((*s ? screen_code(*s++) : G_SPACE) | flip);
        draw_colors[at] = color;
    }
}

void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t code, uint8_t color)
{
    unsigned at = y * COLS + x;

    memset(draw_chars + at, code, w);
    memset(draw_colors + at, color, w);
}

void box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    uint8_t i;

    fill((uint8_t)(x + 1), y, (uint8_t)(w - 2), G_HLINE, color);
    fill((uint8_t)(x + 1), (uint8_t)(y + h - 1), (uint8_t)(w - 2), G_HLINE,
         color);
    for (i = 1; i < h - 1; ++i) {
        chr(x, (uint8_t)(y + i), G_VLINE, color);
        chr((uint8_t)(x + w - 1), (uint8_t)(y + i), G_VLINE, color);
    }
    chr(x, y, G_TL, color);
    chr((uint8_t)(x + w - 1), y, G_TR, color);
    chr(x, (uint8_t)(y + h - 1), G_BL, color);
    chr((uint8_t)(x + w - 1), (uint8_t)(y + h - 1), G_BR, color);
}

/* --- what the screens share ---------------------------------------------- */

void say(const char *fmt, ...)
{
    va_list ap;

    memmove(log_text[0], log_text[1], sizeof log_text[0] * 2);
    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[39] = 0;
    strcpy(log_text[2], line);
}

void save_now(void)
{
    put(33, 24, "SAVING", LGREY);
    if (save_game()) {
        saved_game = 1;
    } else {
        say("SAVE FAILED! CHECK THE DISK.");
    }
    fill(33, 24, 6, G_SPACE, BLACK);
}

uint8_t theme(void)
{
    return music_off ? BJ_SID_SFX_ONLY : SID_TRACK_COBALT;
}

/* --- the disk ------------------------------------------------------------ */

#define SAVE_NAME "ghostsave"

/* Turn the raster interrupt and sprites off round disk work: both upset the
 * timing of the serial bus. */
static void quiet(void)
{
    silence();
    VREG(0x15) = 0;
    irq_off();
    CPU_PORT = PORT_ROMS;
}

static void resume(void)
{
    CPU_PORT = PORT_RAM;
    irq_on();
}

/* The KERNAL reads this while it is switched in, so it stays low. */
static uint8_t disk_buf[CAM_SAVE_MAX];

/* Reads the drive's status line, whole. It starts 00 when all is well. */
static uint8_t drive_ok(void)
{
    static char status[40];
    int n = cbm_read(15, status, sizeof status);

    return n >= 2 && status[0] == '0' && status[1] == '0';
}

uint8_t save_game(void)
{
    uint16_t len = campaign_save(&camp, disk_buf, sizeof disk_buf);
    uint8_t ok = 0;

    if (!len) {
        return 0;
    }
    quiet();
    /* Scratch the old one first: the drive's own replace is not safe. */
    if (cbm_open(15, device, 15, "s0:" SAVE_NAME) == 0) {
        drive_ok();
        if (cbm_open(2, device, CBM_WRITE, SAVE_NAME ",s,w") == 0) {
            if (drive_ok()) {
                ok = cbm_write(2, disk_buf, len) == (int)len;
            }
            cbm_close(2);
            ok = drive_ok() && ok;
        }
        cbm_close(15);
    }
    resume();
    return ok;
}

static int read_save(uint8_t *buf, unsigned cap)
{
    int len = -1;

    quiet();
    if (cbm_open(15, device, 15, "") == 0) {
        if (cbm_open(2, device, CBM_READ, SAVE_NAME ",s,r") == 0) {
            if (drive_ok()) {
                len = cbm_read(2, buf, cap);
            }
            cbm_close(2);
        }
        cbm_close(15);
    }
    resume();
    return len;
}

uint8_t load_game(void)
{
    int len = read_save(disk_buf, sizeof disk_buf);

    if (len <= 0) {
        return LOAD_NO_FILE;
    }
    return campaign_load(&camp, disk_buf, (uint16_t)len);
}

uint8_t has_save(void)
{
    static uint8_t first[2];

    return read_save(first, sizeof first) > 0;
}

/* --- overlays ------------------------------------------------------------ */

static const char *const overlay_name[] = {
    "", "ovl.hub", "ovl.job", "ovl.deck", "ovl.end"
};

void load_overlay(uint8_t n)
{
    unsigned got;

    if (n == loaded) {
        return;
    }
    loaded = n;
    if (cart_present()) {
        silence();
        cart_load(n);
        return;
    }
    for (;;) {
        put(14, 24, " LOADING... ", LGREY);
        quiet();
        got = cbm_load(overlay_name[n], device, 0);
        resume();
        if (got) {
            return;
        }
        put(9, 24, "INSERT THE GAME DISK, FIRE", LRED);
        flush_keys();
        while (get_key() != K_OK) {
            frame();
        }
    }
}

int main(void)
{
    uint8_t where = W_TITLE;

    device = K_DEVICE < 8 ? 8 : K_DEVICE;
    K_REPEAT = 0x80;             /* every key repeats                       */
    K_NOCASE = 0x80;             /* stay in capitals                        */
    VREG(0x18) = 0x15;            /* screen $0400, ROM capitals and graphics */
    VREG(0x20) = BLACK;
    VREG(0x21) = BLACK;
    cls();
    irq_install();               /* and the KERNAL goes out */
    memset(_HIBSS_RUN__, 0, (unsigned)_HIBSS_SIZE__);
    sid_audio_init(SID_TRACK_COBALT);

    for (;;) {
        if (where == W_DECK) {
            load_overlay(OVL_DECK);
            where = deck_run();
        } else if (where == W_JOB) {
            load_overlay(OVL_JOB);
            where = job_run();
        } else if (where == W_TITLE) {
            load_overlay(OVL_END);
            where = end_run();
        } else {
            load_overlay(OVL_HUB);
            where = hub_run(where);
        }
    }
}
