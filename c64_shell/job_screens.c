/* Overlay 2: the job. The curb, then the mission cam: the crew fights on its
 * own while the netrunner picks targets, uploads quick-hacks and watches the
 * clock. The flow and the words follow pc_shell/mission_ui.c. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "shell64.h"
#include "procgen.h"

#define CMDS     10
#define CMD_ROWS 8               /* rows 16 to 23                           */
#define SPEEDS   4

/* Commands that are not quick-hacks or orders. */
enum {
    CMD_SCOUT = 20, CMD_AUTORUN, CMD_BLIND, CMD_NEXT, CMD_SETTLE, CMD_RUN,
    CMD_SPEED, CMD_NOTE
};

enum Fx { FX_NONE = 0, FX_SHOT, FX_MISS, FX_BLAST, FX_POP, FX_HACK, FX_FAIL };

/* Spots on the cam: the four seats, the captive, the foes, the turret and
 * the console. */
#define WHO_SEAT     0
#define WHO_VIP      4
#define WHO_FOE      5
#define WHO_TURRET   (WHO_FOE + MIS_FOES)
#define WHO_CONSOLE  (WHO_TURRET + 1)

#define DIRTY_CAM    1
#define DIRTY_MENU   2
#define DIRTY_LOG    4
#define DIRTY_STATUS 8
#define DIRTY_ALL    15

static const uint8_t spot_x[WHO_CONSOLE + 1] = {
    2, 2, 10, 10, 2, 27, 27, 27, 27, 18, 17
};
static const uint8_t spot_y[WHO_CONSOLE + 1] = {
    4, 8, 3, 10, 6, 3, 5, 7, 9, 9, 11
};

static const char *const foe_name[PG_ARCHETYPES] = {
    "DOCK GUARD", "WELDER-BOT", "ENFORCER", "LOADER-MECH", "HEAVY",
    "SIEGE DRONE", "ONI MECH",
    "MALL SENTRY", "CAM-DRONE", "OPTIC AGENT", "PULSE-BOT", "SONIC TRPR",
    "STROBE-BOT", "GHOSTBLADE",
    "LAB GUARD", "CHEM-BOT", "BIO-TROOPER", "CYBER-HOUND", "TOXIN GUARD",
    "VAT-BRUTE", "JUGGERNAUT",
    "LOBBY GUARD", "TELLER-BOT", "VLT OFFICER", "SEC-WALKER", "VLT SARGE",
    "BIPEDAL", "CAPTAIN"
};

/* Frames a turn lasts at each speed, at 50 a second. */
static const uint8_t turn_frames[SPEEDS] = { 250, 125, 62, 31 };
static const char *const speed_name[SPEEDS] = { "1/2X", "1X", "2X", "4X" };

/* Everything here is BSS, so it rides out a trip to the deck. */
static uint8_t paused, speed, order, target, cursor, chosen, confirm, shown;
static uint8_t wait, frames, count, dirty, at_curb, flash_ticks, flash_color;
static uint8_t fx, fx_age, fx_from, fx_to, fx_color;
static uint8_t cmd[CMDS], dim[CMDS];
static char label[CMDS][39];
static uint8_t seat_hp[CAM_SQUAD_MAX], foe_hp[MIS_FOES], turret_hp, vip_hp;
static char names[MIS_FOES][12];
static char cam_log[2][39];

/* --- words --------------------------------------------------------------- */

static void tellf(const char *fmt, ...)
{
    va_list ap;

    strcpy(cam_log[0], cam_log[1]);
    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[38] = 0;
    strcpy(cam_log[1], line);
    dirty |= DIRTY_LOG;
}

static void flash(uint8_t color)
{
    flash_color = color;
    flash_ticks = 40;
}

static const char *hack_name(uint8_t action)
{
    return action == DO_IFF ? "IFF_FLIP"
         : action == DO_OPTIC ? "OPTIC_GLITCH"
         : action == DO_SERVO ? "SERVO_LOCK" : "CONSOLE";
}

static const char *foe_called(uint8_t slot)
{
    return slot < MIS_FOES ? names[slot] : "TURRET";
}

static const char *seat_name(uint8_t seat)
{
    static char buf[9];

    if (seat == MIS_VIP) {
        return "CAPTIVE";
    }
    sprintf(buf, "%.7s", camp.squad[seat].name);
    return buf;
}

/* --- what the cam has seen ----------------------------------------------- */

static void remember_names(void)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        strcpy(names[i],
               mis.foe[i].max_hp ? foe_name[mis.foe[i].archetype] : "");
    }
}

static void catch_up(void)
{
    uint8_t i;

    for (i = 0; i < MIS_FOES; ++i) {
        foe_hp[i] = mis.foe[i].hp;
    }
    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        seat_hp[i] = camp.squad[i].level ? camp.squad[i].hp : 0;
    }
    turret_hp = mis.turret_hp;
    vip_hp = mis.vip_hp;
    dirty |= DIRTY_CAM;
}

static void take_off(uint8_t *hp, uint8_t dmg)
{
    *hp = *hp > dmg ? (uint8_t)(*hp - dmg) : 0;
}

static uint8_t *seen_seat(uint8_t seat)
{
    return seat == MIS_VIP ? &vip_hp : &seat_hp[seat];
}

static uint8_t who_seat(uint8_t seat)
{
    return seat == MIS_VIP ? WHO_VIP : (uint8_t)(WHO_SEAT + seat);
}

static uint8_t who_target(uint8_t t)
{
    return t < MIS_FOES ? (uint8_t)(WHO_FOE + t) : WHO_TURRET;
}

/* --- the cam ------------------------------------------------------------- */

static uint8_t standing(uint8_t t)
{
    if (t == MIS_TGT_TURRET) {
        return mis.turret_hp != 0;
    }
    return t < MIS_FOES && mis.foe[t].hp != 0;
}

static uint8_t uploading_to(uint8_t t)
{
    uint8_t i;

    for (i = 0; i < MIS_UPLOADS; ++i) {
        if (mis.up[i].action && mis.up[i].target == t) {
            return 1;
        }
    }
    return 0;
}

static uint8_t health_color(uint8_t hp, uint8_t max)
{
    return !hp ? DGREY : (uint8_t)(hp * 2) > max ? LGREEN
         : (uint8_t)(hp * 4) > max ? YELLOW : LRED;
}

static void draw_unit(uint8_t who, uint8_t mark, uint8_t color,
                      const char *name, uint8_t hp, uint8_t rev)
{
    uint8_t x = spot_x[who], y = spot_y[who];

    chr(x, y, hp ? mark : 0x18, hp ? color : RED);       /* 0x18 is an X */
    field((uint8_t)(x + 1), y, (uint8_t)strlen(name), name,
          hp ? color : DGREY, rev);
    if (hp) {
        sprintf(line, "%u", hp);
        put((uint8_t)(x + 1), (uint8_t)(y + 1), line, color);
    }
}

static void draw_crew(void)
{
    uint8_t i;
    const SquadMember *m;

    for (i = 0; i < CAM_SQUAD_MAX; ++i) {
        m = &camp.squad[i];
        if (m->level) {
            draw_unit(i, G_DOT,
                      health_color(seat_hp[i], campaign_max_hp(m->level)),
                      seat_name(i), seat_hp[i], 0);
        }
    }
    if (mis.vip_max) {
        draw_unit(WHO_VIP, G_DOT, YELLOW, "VIP", vip_hp, 0);
    }
}

static void draw_foes(void)
{
    uint8_t i, color;
    const Foe *f;

    for (i = 0; i < MIS_FOES; ++i) {
        f = &mis.foe[i];
        if (!f->max_hp) {
            continue;
        }
        color = f->is_tech ? CYAN : LRED;
        /* The heavy ones get a block, not a dot. */
        draw_unit(who_target(i), f->max_hp >= 24 ? G_BLOCK : G_DOT, color,
                  names[i], foe_hp[i], i == target);
        if (uploading_to(i)) {
            chr((uint8_t)(spot_x[who_target(i)] - 1), spot_y[who_target(i)],
                0x1E, LGREEN);
        }
    }
    if (mis.turret_max) {
        draw_unit(WHO_TURRET, G_CROSS,
                  mis.turret_ours ? LGREEN : ORANGE, "TURRET", turret_hp,
                  target == MIS_TGT_TURRET);
        if (uploading_to(MIS_TGT_TURRET)) {
            chr(spot_x[WHO_TURRET] - 1, spot_y[WHO_TURRET], 0x1E, LGREEN);
        }
    }
}

static void curb_line(uint8_t y, uint8_t color, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[36] = 0;
    put(2, y, line, color);
}

static void draw_curb(void)
{
    static const char *const perk[WHEEL_COUNT] = {
        "NO PERKS. MAY BE TROUBLE.", "+2 SCOUT, +4 MU",
        "+1 SCOUT, -25% TRACE", "BLOCKS ONE NAT 1"
    };
    static const char *const rule[] = {
        "", "CLEAR IT IN 12 TURNS", "HOLD THE CONSOLE AT END",
        "WALK THE CAPTIVE OUT", "THE VAULT IS AIR-GAPPED",
        "SOMETHING BIG ON THE ROOF"
    };
    static const char *const corp_name[CORP_COUNT] = {
        "KUROGANE", "AETHER-SYNTH", "VANGUARD", "OMNI-BANK"
    };
    static const char *const district_name[CORP_COUNT] = {
        "THE RUST SPRAWL", "NEON BAZAAR", "SILICON FOUNDRY", "THE SPIRE"
    };

    curb_line(3, CYAN, "%s", district_name[mis.def.district_id]);
    curb_line(4, WHITE, "%s  SEC %u  %u ROOMS", corp_name[mis.def.corp_id],
              mis.def.sec_level, mis.def.room_count);
    if (mis.story) {
        curb_line(5, LGREEN, "PART %u OF %u", mis.part + 1,
                  STORY_ACTS[mis.story - 1].parts);
        curb_line(6, LRED, "%s", rule[mis.rule]);
    }
    curb_line(7, LBLUE, "DRIVER: %s", perk[camp.vehicle.wheelman]);
    curb_line(8, LRED,
              camp.vehicle.mishap == MISHAP_COPS ? "COPS AT THE VAN! TRACE+15"
              : camp.vehicle.mishap == MISHAP_DEAD_BATTERY
                    ? "AUX BATTERY FLAT: -4 MU" : "");
    curb_line(9, WHITE, "REMOTE RAM %u MU", mis.ram);
    curb_line(10, MGREY, "A GOOD SCOUT MAKES HACKS");
    curb_line(11, MGREY, "CHEAPER AND SURER INSIDE.");
}

/* The cam is put together out of sight and copied up whole, so a redraw does
 * not blink. */
#define CAM_TOP   2
#define CAM_ROWS  11
static uint8_t cam_chars[CAM_ROWS * COLS], cam_colors[CAM_ROWS * COLS];

static void cam_begin(void)
{
    draw_chars = cam_chars - CAM_TOP * COLS;
    draw_colors = cam_colors - CAM_TOP * COLS;
}

static void cam_show(void)
{
    draw_chars = SCREEN;
    draw_colors = COLOR;
    memcpy(SCREEN + CAM_TOP * COLS, cam_chars, sizeof cam_chars);
    memcpy(COLOR + CAM_TOP * COLS, cam_colors, sizeof cam_colors);
}

static void draw_cam(void)
{
    uint8_t y;

    cam_begin();
    for (y = 3; y < 12; ++y) {
        fill(1, y, 38, G_SPACE, BLACK);
    }
    box(0, 2, 40, 11, BLUE);
    if (at_curb) {
        put(2, 2, " AT THE CURB ", YELLOW);
        draw_curb();
        cam_show();
        return;
    }
    sprintf(line, " CAM: %.28s ", mission_room_name(&mis));
    put(2, 2, line, YELLOW);
    chr(19, 6, G_CHECK, DGREY);
    chr(19, 7, G_CHECK, DGREY);
    chr(16, 4, G_CHECK, DGREY);
    chr(16, 9, G_CHECK, DGREY);
    draw_crew();
    draw_foes();
    if (mis.console) {
        put(spot_x[WHO_CONSOLE], spot_y[WHO_CONSOLE],
            mis.uploading ? "SENDING" : "CONSOLE", YELLOW);
    }
    cam_show();
}

/* --- effects ------------------------------------------------------------- */

static void effect(uint8_t kind, uint8_t from, uint8_t to, uint8_t color)
{
    if (fx) {
        draw_cam();              /* clear the last one */
    }
    fx = kind;
    fx_from = from;
    fx_to = to;
    fx_color = color;
    fx_age = 0;
}

/* One quarter of a tracer's way from fx_from to fx_to. */
static void tracer(uint8_t quarter)
{
    int x0 = spot_x[fx_from], y0 = spot_y[fx_from];
    int dx = spot_x[fx_to] - x0, dy = spot_y[fx_to] - y0;
    int n = dx < 0 ? -dx : dx;
    int i, from, to;

    if ((dy < 0 ? -dy : dy) > n) {
        n = dy < 0 ? -dy : dy;
    }
    if (fx == FX_MISS) {
        dy -= 1;                 /* past the ear */
    }
    from = n * quarter / 4;
    to = n * (quarter + 1) / 4;
    for (i = from + 1; i <= to && i < n; ++i) {
        chr((uint8_t)(x0 + dx * i / n), (uint8_t)(y0 + dy * i / n), 0x2E,
            fx_color);
    }
}

static void fx_tick(void)
{
    uint8_t i, x, y;

    if (!fx) {
        return;
    }
    x = spot_x[fx_to];
    y = spot_y[fx_to];
    if (fx == FX_SHOT || fx == FX_MISS) {
        if (fx_age < 4) {
            tracer(fx_age);
        } else if (fx_age == 4 && fx == FX_SHOT) {
            chr(x, y, 0x2A, ORANGE);                     /* impact */
        }
    } else if (fx == FX_BLAST) {
        if (fx_age == 0 || fx_age == 4 || fx_age == 8) {
            for (i = 0; i < MIS_FOES; ++i) {
                if (mis.foe[i].max_hp) {
                    chr(spot_x[who_target(i)], spot_y[who_target(i)], 0x2A,
                        fx_age == 4 ? YELLOW : ORANGE);
                }
            }
            chr(x, y, 0x2A, fx_age == 4 ? YELLOW : ORANGE);
        }
    } else if (!(fx_age & 3)) {
        /* Blink the mark: a hack landing or failing, or someone going. */
        chr(x, y, fx == FX_HACK ? 0xD1 : 0x18,
            (fx_age & 4) ? WHITE : fx_color);
    }
    if (++fx_age >= 16) {
        fx = FX_NONE;
        dirty |= DIRTY_CAM;
    }
}

/* One thing that happened: the line, the picture and the noise. */
static void tell(const MisEvent *e)
{
    uint8_t i;

    /* Show where things stand before drawing what just happened. */
    switch (e->type) {
    case EV_SHOT:
        tellf("%s HITS %s -%u", seat_name(e->a), names[e->b], e->v);
        take_off(&foe_hp[e->b], e->v);
        draw_cam();
        effect(FX_SHOT, who_seat(e->a), who_target(e->b), YELLOW);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_MISS:
        tellf("%s MISSES", seat_name(e->a));
        effect(FX_MISS, who_seat(e->a), who_target(e->b), MGREY);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_JAM:
        tellf("%s: GUN JAMMED", seat_name(e->a));
        break;
    case EV_EMP:
        tellf("%s: EMP ON %s", seat_name(e->a), names[e->b]);
        take_off(&foe_hp[e->b], e->v);
        draw_cam();
        effect(FX_BLAST, who_seat(e->a), who_target(e->b), LBLUE);
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_FRAG:
        tellf("%s: FRAG OUT!", seat_name(e->a));
        for (i = 0; i < MIS_FOES; ++i) {
            take_off(&foe_hp[i], e->v);
        }
        draw_cam();
        effect(FX_BLAST, who_seat(e->a), WHO_FOE, ORANGE);
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_SHOT_TURRET:
        tellf("%s HITS TURRET -%u", seat_name(e->a), e->v);
        take_off(&turret_hp, e->v);
        draw_cam();
        effect(FX_SHOT, who_seat(e->a), WHO_TURRET, YELLOW);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_FOE_DOWN:
        tellf("%s DOWN", names[e->b]);
        foe_hp[e->b] = 0;
        draw_cam();
        effect(FX_POP, who_target(e->b), who_target(e->b), WHITE);
        break;
    case EV_TURRET_DOWN:
        tellf("TURRET DESTROYED");
        turret_hp = 0;
        draw_cam();
        effect(FX_BLAST, WHO_TURRET, WHO_TURRET, ORANGE);
        sid_audio_sfx(SID_SFX_EXPLODE);
        break;
    case EV_FOE_HIT:
        tellf("%s HITS %s -%u", names[e->a], seat_name(e->b), e->v);
        take_off(seen_seat(e->b), e->v);
        draw_cam();
        effect(FX_SHOT, who_target(e->a), who_seat(e->b), LRED);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_FOE_MISS:
        tellf("%s MISSES", names[e->a]);
        effect(FX_MISS, who_target(e->a), who_seat(e->b), MGREY);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_TURRET_HIT:
        tellf("TURRET HITS %s -%u", seat_name(e->b), e->v);
        take_off(seen_seat(e->b), e->v);
        draw_cam();
        effect(FX_SHOT, WHO_TURRET, who_seat(e->b), LRED);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_SEAT_DOWN:
        tellf("%s IS DOWN!", seat_name(e->b));
        *seen_seat(e->b) = 0;
        draw_cam();
        effect(FX_POP, who_seat(e->b), who_seat(e->b), LRED);
        flash(LRED);
        break;
    case EV_HACK_OK:
        flash(LGREEN);
        sid_audio_sfx(SID_SFX_DASH);
        if (e->v == DO_CONSOLE) {
            tellf("CONSOLE BREACHED. TRACE %u%%.", camp.trace);
            effect(FX_HACK, WHO_CONSOLE, WHO_CONSOLE, LGREEN);
            break;
        }
        tellf("%s ON %s: %u, IN!", hack_name(e->v), foe_called(e->a), e->b);
        effect(FX_HACK, who_target(e->a), who_target(e->a), LGREEN);
        break;
    case EV_HACK_FAIL:
        flash(LRED);
        sid_audio_sfx(SID_SFX_GLITCH);
        if (e->v == DO_CONSOLE) {
            tellf("CONSOLE DENIED. TRACE %u%%.", camp.trace);
            effect(FX_FAIL, WHO_CONSOLE, WHO_CONSOLE, LRED);
            break;
        }
        tellf("%s ON %s: %u, DENIED", hack_name(e->v), foe_called(e->a), e->b);
        effect(FX_FAIL, who_target(e->a), who_target(e->a), LRED);
        break;
    case EV_HACK_LOST:
        tellf("%s IS GONE. RAM RETURNED.", foe_called(e->a));
        break;
    case EV_TURNCOAT:
        tellf("OUR TURRET HITS %s -%u", names[e->b], e->v);
        take_off(&foe_hp[e->b], e->v);
        draw_cam();
        effect(FX_SHOT, WHO_TURRET, who_target(e->b), LGREEN);
        sid_audio_sfx(SID_SFX_SHOT);
        break;
    case EV_WAVE:
        strcpy(names[e->b], foe_name[mis.foe[e->b].archetype]);
        foe_hp[e->b] = mis.foe[e->b].hp;
        tellf("BACKUP: %s", names[e->b]);
        dirty |= DIRTY_CAM;
        break;
    case EV_SWEEP:
        tellf("CORPORATE SWEEPERS! TRACE +%d", MIS_SWEEP_TRACE);
        flash(LRED);
        break;
    case EV_UPLINK:
        tellf("UPLOAD COMPLETE");
        flash(LGREEN);
        break;
    case EV_PHASE_TWO:
        tellf("BLACK ICE ARCHITECT ON THE LINE!");
        flash(PURPLE);
        break;
    case EV_ROOM_CLEAR:
        tellf("ROOM CLEAR");
        break;
    case EV_VAULT:
        tellf(e->v == 1 ? "VAULT CPU SIPHONED" : "LOOT-MULE HAULS HALF");
        break;
    case EV_WIPE:
        tellf("THE CREW IS DOWN. NO ONE ANSWERS.");
        flash(LRED);
        break;
    case EV_ABORT:
        tellf("PULLING THEM OUT");
        break;
    default:
        break;
    }
}

static void tell_next(void)
{
    tell(&mis.event[shown++]);
    dirty |= DIRTY_STATUS | DIRTY_MENU;
    if (shown >= mis.events) {
        /* Let the last effect finish before the cam is tidied. */
        turret_hp = mis.turret_hp;
        vip_hp = mis.vip_hp;
    }
}

static void finish_playback(void)
{
    while (shown < mis.events) {
        tell_next();
    }
    fx = FX_NONE;
    catch_up();
}

/* --- targets ------------------------------------------------------------- */

static void keep_target(void)
{
    uint8_t i;

    if (standing(target)) {
        return;
    }
    target = MIS_NONE;
    for (i = 0; i <= MIS_TGT_TURRET; ++i) {
        if (standing(i)) {
            target = i;
            chosen = MIS_NONE;
            dirty |= DIRTY_CAM;
            return;
        }
    }
}

static void cycle_target(int8_t step)
{
    uint8_t i, t = target <= MIS_TGT_TURRET ? target : 0;

    for (i = 0; i <= MIS_TGT_TURRET; ++i) {
        t = (uint8_t)((t + step + MIS_TGT_TURRET + 1) % (MIS_TGT_TURRET + 1));
        if (standing(t)) {
            target = t;
            chosen = MIS_NONE;
            confirm = 0;
            dirty = DIRTY_ALL;
            return;
        }
    }
}

/* --- the command list ---------------------------------------------------- */

static void row(uint8_t c, uint8_t off, const char *fmt, ...)
{
    va_list ap;

    if (count >= CMDS) {
        return;
    }
    cmd[count] = c;
    dim[count] = off;
    va_start(ap, fmt);
    vsprintf(line, fmt, ap);
    va_end(ap);
    line[38] = 0;
    strcpy(label[count], line);
    ++count;
}

/* A quick-hack that fits this target, whether or not it can go right now. */
static uint8_t fits(uint8_t action)
{
    uint8_t rom = action == DO_IFF ? ROM_IFF_FLIP
                : action == DO_OPTIC ? ROM_OPTIC_GLITCH : ROM_SERVO_LOCK;

    if (!(camp.deck.roms & (1u << rom))) {
        return 0;
    }
    if (target == MIS_TGT_TURRET) {
        return action != DO_OPTIC && !mis.turret_ours;
    }
    if (target >= MIS_FOES) {
        return 0;
    }
    return action == (mis.foe[target].is_tech ? DO_SERVO : DO_OPTIC);
}

static void commands(void)
{
    static const uint8_t hacks[3] = { DO_IFF, DO_SERVO, DO_OPTIC };
    uint8_t i, a;
    const char *queued;

    count = 0;
    if (at_curb) {
        row(CMD_SCOUT, 0, "JACK IN: SCOUT THE SITE");
        if (camp.deck.autorun_tier) {
            row(CMD_AUTORUN, 0, "AUTORUN.SH V%u.0 SCOUT",
                camp.deck.autorun_tier);
        }
        row(CMD_BLIND, 0, "SEND THEM IN BLIND");
    } else if (mis.phase == MIS_WON || mis.phase == MIS_LOST) {
        row(CMD_SETTLE, 0, "DEBRIEF AND SETTLE UP");
    } else {
        if (mis.phase == MIS_CLEARED) {
            row(CMD_NEXT, 0, "PUSH ON TO THE NEXT ROOM");
        } else {
            keep_target();
            if (uploading_to(target)) {
                row(CMD_NOTE, 1, "UPLOADING...");
            } else if (target != MIS_NONE && !fits(DO_IFF) &&
                       !fits(DO_SERVO) && !fits(DO_OPTIC)) {
                row(CMD_NOTE, 1, "NO QUICK-HACK FOR THAT TARGET");
            }
            for (i = 0; i < 3; ++i) {
                a = hacks[i];
                if (!fits(a) || uploading_to(target)) {
                    continue;
                }
                row(a, !mission_can_hack(&mis, &camp, a, target),
                    "%-13s%2uMU %uT %2u%%", hack_name(a),
                    mission_cost(&mis, a), mission_hack_time(&mis, a, target),
                    mission_hack_odds(&mis, &camp));
            }
            if (mission_can(&mis, &camp, DO_CONSOLE)) {
                row(DO_CONSOLE, 0, mis.rule == RULE_BOSS
                    ? "DUEL THE ARCHITECT" : "JACK INTO THE CONSOLE");
            }
            for (i = DO_BATTERY; i <= DO_SPIKE; ++i) {
                if (!mission_can(&mis, &camp, i)) {
                    continue;
                }
                queued = order == i ? " *NEXT" : "";
                row(i, 0, "%s (%u)%s",
                    i == DO_BATTERY ? "RAM BATTERY"
                    : i == DO_JAMMER ? "JAMMER BEACON" : "BREACH SPIKE",
                    camp.items[i == DO_BATTERY ? ITEM_RAM_BATTERY
                               : i == DO_JAMMER ? ITEM_JAMMER
                                                : ITEM_BREACH_SPIKE],
                    queued);
            }
            row(CMD_RUN, 0, paused ? "RUN THE CLOCK" : "PAUSE");
            row(CMD_SPEED, 0, "SPEED %s", speed_name[speed]);
        }
        row(DO_ABORT, 0,
            confirm ? "PRESS AGAIN TO PULL OUT" : "PULL THEM OUT");
    }
    /* Keep the cursor on its command; failing that, the first real one. */
    cursor = count > 1 && cmd[0] == CMD_NOTE;
    for (i = 0; i < count; ++i) {
        if (cmd[i] == chosen) {
            cursor = i;
        }
    }
    chosen = cmd[cursor];
}

/* --- drawing ------------------------------------------------------------- */

static void draw_status(void)
{
    uint8_t i, lit;

    if (mis.story) {
        sprintf(line, "ACT %u.%u", mis.story, mis.part + 1);
    } else {
        sprintf(line, "SEC %u", mis.def.sec_level);
    }
    field(0, 0, 10, line, LGREEN, 1);
    sprintf(line, "ROOM %u/%u", mis.room + 1, mis.def.room_count);
    field(10, 0, 10, line, LGREEN, 1);
    if (mis.rule == RULE_TIMED_SWEEP && !mis.swept) {
        sprintf(line, "SWEEP IN %d", MIS_SWEEP_TURNS - mis.total_turns);
    } else {
        sprintf(line, "TURN %u", mis.total_turns);
    }
    field(20, 0, 12, line, LGREEN, 1);
    sprintf(line, "TR %u%%", camp.trace);
    field(32, 0, 8, line, camp.trace >= 70 ? LRED : LGREEN, 1);

    put(0, 1, "RAM", WHITE);
    lit = mis.ram_max ? (uint8_t)(mis.ram * 16 / mis.ram_max) : 0;
    for (i = 0; i < 16; ++i) {
        chr((uint8_t)(4 + i), 1, i < lit ? G_LHALF : G_CHECK,
            i < lit ? CYAN : DGREY);
    }
    sprintf(line, "%u/%u", mis.ram, mis.ram_max);
    field(21, 1, 6, line, CYAN, 0);
    if (mis.phase == MIS_COMBAT && !at_curb) {
        field(28, 1, 8, paused ? "PAUSED" : "RUNNING",
              paused ? YELLOW : LGREEN, 0);
        field(36, 1, 4, speed_name[speed], WHITE, 0);
    } else {
        field(27, 1, 13, "", BLACK, 0);
    }
}

static void draw_target(void)
{
    const Foe *f;

    line[0] = 0;
    if (!at_curb && mis.phase == MIS_COMBAT) {
        if (target == MIS_TGT_TURRET) {
            sprintf(line, ">TURRET HP%u %s", mis.turret_hp,
                    mis.turret_ours ? "OURS"
                    : mis.turret_stun ? "FROZEN" : "");
        } else if (target < MIS_FOES) {
            f = &mis.foe[target];
            sprintf(line, ">%s HP%u AR%u %s %s", names[target], f->hp,
                    f->armor, f->is_tech ? "MACHINE" : "HUMAN",
                    f->frozen ? "FROZEN" : f->blinded ? "BLINDED" : "");
        }
    }
    field(0, 15, 40, line, ORANGE, 0);
}

static void draw_menu(void)
{
    uint8_t i, at, top = cursor >= CMD_ROWS ? (uint8_t)(cursor - CMD_ROWS + 1)
                                            : 0;

    draw_target();
    for (i = 0; i < CMD_ROWS; ++i) {
        at = (uint8_t)(top + i);
        if (at < count) {
            field(0, (uint8_t)(16 + i), 40, label[at],
                  dim[at] ? DGREY : cmd[at] == DO_ABORT ? LRED : WHITE,
                  at == cursor);
        } else {
            field(0, (uint8_t)(16 + i), 40, "", BLACK, 0);
        }
    }
}

static void draw(void)
{
    if (dirty & DIRTY_CAM) {
        draw_cam();
    }
    if (dirty & DIRTY_STATUS) {
        draw_status();
    }
    if (dirty & DIRTY_LOG) {
        field(0, 13, 40, cam_log[0], LBLUE, 0);
        field(0, 14, 40, cam_log[1], LGREEN, 0);
    }
    if (dirty & DIRTY_MENU) {
        commands();
        draw_menu();
    }
    dirty = 0;
}

/* --- the clock and the commands ------------------------------------------ */

static void take_turn(uint8_t action, const BitJumperResult *r)
{
    finish_playback();
    remember_names();
    mission_turn(&mis, &camp, action, r);
    shown = 0;
    wait = 0;
    frames = 0;
    dirty |= DIRTY_STATUS | DIRTY_MENU;
}

/* A new room: everything on show, and time to think. */
static void open_room(void)
{
    remember_names();
    catch_up();
    fx = FX_NONE;
    shown = mis.events;
    frames = 0;
    paused = 1;
    order = DO_WATCH;
    target = MIS_NONE;
    chosen = MIS_NONE;
    keep_target();
    dirty = DIRTY_ALL;
}

static void go_inside(const BitJumperResult *r)
{
    mission_scout(&mis, &camp, r);
    at_curb = 0;
    open_room();
    if (mis.mapped) {
        tellf("SITE MAPPED: HACKS COST HALF%s",
            mis.rule == RULE_AIRGAP ? ", VAULT DARK" : ".");
    } else {
        tellf("NO MAP. HACKS COST FULL.");
    }
    if (mis.alert) {
        tellf("THE GUARDS ARE ON HIGH ALERT.");
    } else if (mis.scout_bonus) {
        tellf("SCOUT EDGE: +%u ON EVERY QUICK-HACK.", mis.scout_bonus);
    }
    tellf("PICK TARGETS, THEN RUN THE CLOCK.");
}

static void open_deck(uint8_t why, uint8_t automatic)
{
    mission_hack_config(&mis, &camp, &deck_cfg,
                        why == DECK_SCOUT ? BJ_CTX_PRE_SCOUT
                                          : BJ_CTX_LIVE_HACK);
    deck_why = why;
    deck_auto = automatic;
    VREG(0x20) = BLACK;
}

static void upload(uint8_t action)
{
    uint8_t turns;

    if (mission_hack(&mis, &camp, action, target)) {
        turns = mission_hack_time(&mis, action, target);
        tellf("%s > %s: %u TURN%s", hack_name(action), foe_called(target), turns,
            turns > 1 ? "S" : "");
    } else if (mission_cost(&mis, action) > mis.ram) {
        tellf("NOT ENOUGH RAM YET. IT TRICKLES BACK.");
    } else if (mis.uploading) {
        tellf("YOU ARE IN THE CONSOLE. HANDS FULL.");
    } else {
        tellf("THE DECK HAS NO THREAD FREE.");
    }
    dirty = DIRTY_ALL;
}

/* The command under the cursor. Returns the next Where, or W_JOB to stay;
 * *leave is set when the overlay has to go. */
static uint8_t choose(uint8_t *leave)
{
    uint8_t c = chosen;

    dirty |= DIRTY_MENU | DIRTY_STATUS;
    if (c != DO_ABORT) {
        confirm = 0;
    }
    switch (c) {
    case CMD_NOTE:
        tellf(uploading_to(target) ? "THAT ONE IS ALREADY BEING SEEN TO."
                                 : "BUY QUICK-HACKS AT THE SHADOW-MARKET.");
        break;
    case CMD_SCOUT:
    case CMD_AUTORUN:
        open_deck(DECK_SCOUT, c == CMD_AUTORUN);
        *leave = 1;
        return W_DECK;
    case CMD_BLIND:
        go_inside(0);
        break;
    case CMD_RUN:
        paused = !paused;
        break;
    case CMD_SPEED:
        speed = (uint8_t)((speed + 1) % SPEEDS);
        frames = 0;
        break;
    case CMD_NEXT:
        finish_playback();
        mission_next_room(&mis, &camp);
        open_room();
        tellf("NEXT ROOM: %s", mission_room_name(&mis));
        break;
    case CMD_SETTLE:
        finish_playback();
        VREG(0x20) = BLACK;
        *leave = 1;
        return W_SETTLE;
    case DO_ABORT:
        if (!confirm) {
            confirm = 1;
        } else {
            confirm = 0;
            take_turn(DO_ABORT, 0);
            finish_playback();
        }
        break;
    case DO_IFF:
    case DO_OPTIC:
    case DO_SERVO:
        upload(c);
        break;
    case DO_CONSOLE:
        finish_playback();
        open_deck(DECK_CONSOLE, 0);
        *leave = 1;
        return W_DECK;
    default:                             /* a gadget, with the next turn */
        order = order == c ? DO_WATCH : c;
        if (order) {
            tellf("READY FOR THE NEXT TURN.");
        }
        break;
    }
    return W_JOB;
}

static void clock_tick(void)
{
    uint8_t o;

    if (flash_ticks) {
        --flash_ticks;
        VREG(0x20) = (flash_ticks & 4) ? flash_color : BLACK;
    }
    fx_tick();
    if (at_curb || (paused && mis.phase == MIS_COMBAT)) {
        return;
    }
    if (shown < mis.events) {
        if (wait) {
            --wait;
        } else {
            o = (uint8_t)(turn_frames[speed] / (mis.events + 1));
            wait = o < 2 ? 1 : (uint8_t)(o - 1);
            tell_next();
        }
    } else if (!fx && mis.phase != MIS_COMBAT) {
        return;
    }
    if (mis.phase != MIS_COMBAT) {
        return;
    }
    if (frames < turn_frames[speed]) {
        ++frames;
    }
    if (frames >= turn_frames[speed] && shown >= mis.events) {
        o = order && mission_can(&mis, &camp, order) ? order : DO_WATCH;
        order = DO_WATCH;
        take_turn(o, 0);
    }
}

/* Back from the deck, or just arrived. */
static void arrive(void)
{
    if (!job_resume) {
        job_resume = 1;
        mission_start(&mis, &camp);
        memset(cam_log, 0, sizeof cam_log);
        at_curb = 1;
        speed = 1;
        paused = 1;
        target = MIS_NONE;
        chosen = MIS_NONE;
        confirm = 0;
        fx = FX_NONE;
        flash_ticks = 0;
        shown = mis.events;
        catch_up();
        tellf("THE VAN IS PARKED. SCOUT OR GO.");
        if (camp.vehicle.mishap == MISHAP_COPS) {
            tellf("COPS AT THE WINDOW! TRACE +15%%.");
            flash(LRED);
        } else if (camp.vehicle.mishap == MISHAP_DEAD_BATTERY) {
            tellf("AUX BATTERIES ARE FLAT: -4 MU.");
            flash(LRED);
        }
        save_game();             /* the dice have moved on */
        return;
    }
    if (!deck_played) {
        tellf("BACKED OUT.");
    } else if (deck_why == DECK_SCOUT) {
        go_inside(&bj_result);
    } else {
        take_turn(DO_CONSOLE, &bj_result);
    }
}

uint8_t job_run(void)
{
    uint8_t k, next, leave = 0;

    cls();
    arrive();
    music(BJ_SID_SFX_ONLY);
    split_scroll = 0xC8;
    dirty = DIRTY_ALL;
    put(0, 24, "L/R TARGET   STOP PAUSE   +/- SPEED", DGREY);
    flush_keys();

    for (;;) {
        if (dirty) {
            draw();
        }
        frame();
        k = get_key();
        switch (k) {
        case K_UP:
        case K_DOWN:
            cursor = (uint8_t)((cursor + count + (k == K_UP ? -1 : 1)) % count);
            chosen = cmd[cursor];
            confirm = 0;
            draw_menu();
            break;
        case K_LEFT:
        case K_RIGHT:
            if (!at_curb && mis.phase == MIS_COMBAT) {
                cycle_target(k == K_LEFT ? -1 : 1);
            }
            break;
        case K_OK:
        case ' ':
            next = choose(&leave);
            if (leave) {
                return next;
            }
            break;
        case K_BACK:
        case 'p':
            confirm = 0;
            if (!at_curb && mis.phase == MIS_COMBAT) {
                paused = !paused;
                dirty |= DIRTY_MENU | DIRTY_STATUS;
            }
            break;
        case '+':
        case '-':
            if (k == '+' ? speed < SPEEDS - 1 : speed > 0) {
                speed = (uint8_t)(speed + (k == '+' ? 1 : -1));
                frames = 0;
                dirty |= DIRTY_MENU | DIRTY_STATUS;
            }
            break;
        default:
            break;
        }
        clock_tick();
    }
}
