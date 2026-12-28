/* A trial: the Sys-Op fight, on a C64 with no REU and no turbo. */
#include <string.h>

#include "bit_jumper_core.h"
#include "duel.h"
#include "fight.h"
#include "gfx.h"
#include "low.h"
#include "sid_audio.h"

BitJumperResult bj_result;               /* the dash's: sid_audio.c asks */

static uint8_t rival, sec = 3, robot;
static uint16_t dice = 1;

static void tune(uint8_t track)
{
    __asm__("sei");
    sid_audio_init(track);
    __asm__("cli");
}

static uint8_t press(void)
{
    uint8_t got;

    __asm__("sei");
    got = tapped;
    tapped = 0;
    __asm__("cli");
    return got;
}

/* A number of two figures at the end of a line. */
static void number(uint8_t row, uint8_t col, uint8_t n, uint8_t color)
{
    static char two[3];

    two[0] = n > 9 ? (char)('0' + n / 10) : ' ';
    two[1] = (char)('0' + n % 10);
    at_row = row;
    at_col = col;
    at_ink = (uint8_t)(color << 4);
    put_text(two);
}

/* --- before a fight ------------------------------------------------------- */

static void line(uint8_t row, uint8_t color, const char *a, const char *b)
{
    at_row = row;
    at_col = 5;
    at_ink = (uint8_t)(color << 4);
    put_text(a);
    at_col = 21;
    put_text(b);
}

static void pick(void)
{
    static const char *const keys[9] = {
        "HOLD AWAY", "FIRE", "TOWARD+FIRE", "DOWN+FIRE", "UP, THEN FIRE",
        "AWAY+FIRE", "UP, DOWN+FIRE", "TOWARD TWICE", "AWAY TWICE"
    };
    static const char *const what[9] = {
        "GUARD", "PUNCH", "KICK", "SWEEP", "JUMP KICK",
        "SHOOT", "GROUND_SLAM", "PHASE_DASH", "CLOCK_SLIP"
    };
    uint8_t i, got, fresh = 1;

    sh_on = 0;
    sh_roll = 0xC8;
    sh_ready = 1;
    wipe();
    say(0, C_CYAN, "GHOSTWIRE//64: SYS-OP FIGHT");
    say(1, C_DGREY, "A TRIAL FOR A C64 WITH NOTHING ADDED");
    for (i = 0; i < 9; ++i) {
        line((uint8_t)(11 + i), i < 5 ? C_LGREY : C_CYAN, keys[i], what[i]);
    }
    say(21, C_GREEN, "UP/DOWN: WHO   LEFT/RIGHT: SEC");
    say(22, C_LGREEN, "FIRE: FIGHT   R: AUTORUN.SH FIGHTS");
    say(24, C_DGREY, "STICK IN PORT 2, OR W A S D AND SPACE");
    press();
    for (;;) {
        if (fresh) {
            fresh = 0;
            for (i = 0; i < DS_COUNT; ++i) {
                line((uint8_t)(3 + i), i == rival ? C_WHITE : C_DGREY,
                     DUEL_NAME[i], "");
                at_col = 3;
                put_text(i == rival ? ">" : " ");
            }
            say(9, C_YELLOW, "                          ");
            say(9, C_YELLOW, DUEL_HABIT[rival]);
            line(5, C_WHITE, "", "    SEC");
            number(5, 29, sec, C_WHITE);
        }
        ++dice;
        got = press();
        if (got & BJ_IN_UP) {
            rival = rival ? rival - 1 : DS_COUNT - 1;
            fresh = 1;
        }
        if (got & BJ_IN_DOWN) {
            rival = rival < DS_COUNT - 1 ? rival + 1 : 0;
            fresh = 1;
        }
        if (got & BJ_IN_LEFT && sec > 1) {
            --sec;
            fresh = 1;
        }
        if (got & BJ_IN_RIGHT && sec < 10) {
            ++sec;
            fresh = 1;
        }
        if (got & (BJ_IN_FIRE | IN_R)) {
            robot = got & IN_R;
            return;
        }
    }
}

/* --- a fight -------------------------------------------------------------- */

static void noise(void)
{
    static const uint16_t events[7] = {  /* the one that matters most first */
        DU_EV_KO | DU_EV_HIT | DU_EV_BREAK, DU_EV_SLAM, DU_EV_SLIP,
        DU_EV_BLOCK | DU_EV_CAST, DU_EV_SHOT, DU_EV_DASH | DU_EV_SWING,
        DU_EV_JUMP
    };
    static const uint8_t sfx[7] = {
        SID_SFX_EXPLODE, SID_SFX_SLAM, SID_SFX_SLIP, SID_SFX_GLITCH,
        SID_SFX_SHOT, SID_SFX_DASH, SID_SFX_JUMP
    };
    uint8_t i;

    for (i = 0; i < 7; ++i) {
        if (du.events & events[i]) {
            sid_audio_sfx(sfx[i]);
            return;
        }
    }
}

static void deck(DuelConfig *cfg)
{
    static BitJumperConfig d;
    uint8_t good = (uint8_t)((sec - 1) / 2);     /* 0 to 4 */

    memset(&d, 0, sizeof d);
    d.sec_level = sec;
    d.deck_tier = (uint8_t)(1 + good);
    d.deck_cpu = good;
    d.prog_tier = good;
    d.autorun_tier = (uint8_t)(1 + (sec > 3) + (sec > 7));
    d.attack_program = (uint8_t)(good % BJ_ATK_COUNT);
    d.pace = BJ_PACE_NORMAL;
    memset(d.daemon_slots, 1, sizeof d.daemon_slots);
    d.prng_seed = dice;
    duel_config(cfg, &d, rival, (uint8_t)(8 + 6 * good), 0);
    cfg->seed = dice;
}

/* 0 if it was given up. */
static uint8_t round_of(const DuelConfig *cfg)
{
    static uint8_t due, stick, tap, pictures, count;

    duel_init(cfg);
    duel_autorun(robot != 0);
    view_open();
    press();
    ticks = pictures = count = 0;
    for (;;) {
        while (!ticks) {
        }
        due = ticks;
        ticks -= due;
        if (due > 4) {
            due = 4;                     /* it goes slower, then */
        }
        count += due;
        do {
            tap = press();
            stick = held & (BJ_IN_UP | BJ_IN_DOWN | BJ_IN_LEFT |
                            BJ_IN_RIGHT | BJ_IN_FIRE);
            if (tap & BJ_IN_ABORT) {
                return 0;
            }
            if (tap & IN_R) {
                robot = !du.running;
                duel_autorun(robot);
            } else if (du.running && tap && !du.intro && !du.outro) {
                robot = 0;
                duel_autorun(0);
            }
            duel_update((uint8_t)(stick | (tap & 0x3B)));
            view_tick();
            if (du.events) {
                noise();
            }
            if (du.over) {
                return 1;
            }
        } while (--due);
        view_draw();
        ++pictures;
        if (count >= 50) {
            count -= 50;
            number(24, 26, pictures, C_MGREY);
            pictures = 0;
        }
    }
}

int main(void)
{
    static DuelConfig cfg;
    static const uint8_t track[DS_COUNT] = {
        BJ_SID_BLACK_ICE, BJ_SID_ZERO_COOL, BJ_SID_NEON_DRIFT,
        BJ_SID_GHOST_DUB, BJ_SID_HANDSHAKE
    };

    tune(SID_TRACK_COBALT);
    for (;;) {
        pick();
        wipe();
        say(0, C_DGREY, "GHOSTWIRE//64");
        say(22, C_DGREY, "R: AUTORUN.SH   RUN/STOP: LEAVE");
        at_row = 24;
        at_col = 6;
        at_ink = C_DGREY << 4;
        put_text("PICTURES A SECOND:");
        tune(track[rival]);
        view.won = view.lost = 0;
        deck(&cfg);
        while (view.won < 2 && view.lost < 2) {
            ++cfg.seed;
            if (!round_of(&cfg)) {
                break;
            }
            if (du.winner == DU_YOU) {
                ++view.won;
            } else {
                ++view.lost;
            }
        }
        tune(SID_TRACK_COBALT);
    }
}
