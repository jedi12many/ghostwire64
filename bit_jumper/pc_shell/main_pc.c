/*
 * PC shell: window, input, the 50 Hz clock, a mock parent game and the debug
 * HUD. Everything that is not Raylib-specific lives in core/ or draw_*.c.
 *
 *   bitjumper                  play
 *   bitjumper --shot f.png     render the 320x200 screen without a window
 *   bitjumper --winshot f.png  open the window, save one frame, exit
 *   options for both shots: --ticks N --sec N --tier N --mode C|H|M|V
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"

#include "gfx.h"
#include "shell.h"

#define HUD_W 300
#define TICK_SECONDS (1.0 / BJ_TICK_HZ)

static Shell sh;
static unsigned dice_state = 1;
static int scale = 3;

/* ---- terminal log ------------------------------------------------------- */

static void ui_log(const char *text)
{
    memmove(sh.ui.log[0], sh.ui.log[1], sizeof sh.ui.log[0]);
    snprintf(sh.ui.log[1], sizeof sh.ui.log[1], "%.*s", UI_COLS, text);
}

/* ---- mock parent game --------------------------------------------------- */

static void new_run(void)
{
    bit_jumper_init(&sh.cfg);
    sh.ui.heat_pct = sh.cfg.heat_pct;
    sh.phase = PHASE_READY;
    sh.phase_ticks = 0;
    sh.puff_ticks = 0;
}

static void shell_init(void)
{
    static const UiRunner crew[UI_CREW_COUNT] = {
        { "VEX",  "BREACH", 7, 9 },
        { "MOTH", "COVER",  9, 9 },
        { "JUNO", "PATCH",  4, 8 },
        { "BRAK", "FLANK",  2, 10 },
        { "DRV",  "IDLING", 6, 6 }
    };

    memset(&sh, 0, sizeof sh);
    sh.ui.mode = UI_MODE_HACK;
    sh.ui.level = 3;
    sh.ui.rep = 12;
    sh.ui.nuyen = 4200;
    strcpy(sh.ui.arc, "ARC:2");
    sh.ui.mu_used = 6;
    sh.ui.mu_max = 8;
    sh.ui.cool = 2;
    sh.ui.cap = 1;
    memcpy(sh.ui.crew, crew, sizeof crew);

    sh.cfg.sec_level = 2;
    sh.cfg.deck_tier = 3;
    sh.cfg.deck_cpu = 2;
    sh.cfg.runner_ref = 3;
    sh.cfg.prng_seed = 0xACE1;
    sh.prog_tier = 2;
    sh.attr_skill = 4;
    sh.node_dc = (uint8_t)(10 + sh.cfg.sec_level);

    new_run();
    ui_log("DECK ONLINE. SUBNET HANDSHAKE OK.");
    ui_log("PRESS JUMP TO JACK IN.");
}

static int roll_d20(void)
{
    dice_state ^= dice_state << 13;
    dice_state ^= dice_state >> 17;
    dice_state ^= dice_state << 5;
    return 1 + (int)(dice_state % 20u);
}

/* 1d20 + EffectiveDeckCPU + ProgTier + Attr/Skill + wave bonus vs NodeDC */
static void resolve_run(void)
{
    static const char *outcome[5] = {
        ".BIN CAPTURED", "DROPPED 0V", "HIT FIREWALL", "HIT ICE", "JACKED OUT"
    };
    char line[64];
    int bonus = bj_result.wave_skill_bonus;
    int total, dc;

    sh.phase = PHASE_RESULT;
    sh.phase_ticks = 0;

    sh.roll_d20 = (uint8_t)roll_d20();
    total = sh.roll_d20 + bj.eff_cpu + sh.prog_tier + sh.attr_skill + bonus;
    dc = sh.node_dc + (bj.cfg.context == BJ_CTX_LIVE_HACK ? 1 : 0);
    sh.roll_total = (uint8_t)(total < 0 ? 0 : total);
    sh.roll_dc = (uint8_t)dc;
    sh.roll_ok = total >= dc;

    snprintf(line, sizeof line, "%s. WAVE %+d",
             outcome[bj_result.fail_reason], bonus);
    ui_log(line);
    snprintf(line, sizeof line, "D20 %d%+d=%d VS DC%d %s", sh.roll_d20,
             total - sh.roll_d20, total, dc, sh.roll_ok ? "BREACH" : "DENIED");
    ui_log(line);

    if (!sh.roll_ok) {
        sh.ui.trace_pct = (uint8_t)(sh.ui.trace_pct > 85
                                        ? 100 : sh.ui.trace_pct + 15);
    }
    if (sh.roll_d20 == 20) {
        sh.ui.alert_color = C_LGREEN;
        sh.ui.alert_ticks = 75;
    } else if (!sh.roll_ok || (!bj_result.reached_bin &&
                               bj_result.fail_reason != BJ_FAIL_JACKED_OUT)) {
        sh.ui.alert_color = C_LRED;
        sh.ui.alert_ticks = 75;
    }
}

/* One 50 Hz step of the whole shell. */
static void tick(uint8_t input, int jump_pressed)
{
    ++sh.clock;
    if (sh.ui.alert_ticks) {
        --sh.ui.alert_ticks;
    }
    if (sh.ui.mode != UI_MODE_HACK) {
        return;                       /* the hack waits for you */
    }
    if (sh.puff_ticks) {
        --sh.puff_ticks;
    }
    if (sh.phase_ticks < 0xFFFF) {
        ++sh.phase_ticks;
    }

    switch (sh.phase) {
    case PHASE_READY:
        if (jump_pressed) {
            sh.phase = PHASE_RUN;
            sh.phase_ticks = 0;
            ui_log("JACKED IN. RIDE THE CARRIER.");
        }
        break;
    case PHASE_RUN:
        bit_jumper_update(input);
        if (bj.events & BJ_EV_AIR_HOP) {
            sh.puff_ticks = 8;
        }
        if (bj.events & BJ_EV_SHIELD) {
            ui_log("ECC SHIELD BURNED.");
        }
        if (bj.events & BJ_EV_WALL_DOWN) {
            ui_log("FIREWALL PURGED.");
        }
        if (bj_result.done) {
            resolve_run();
        }
        break;
    default:
        if (jump_pressed && sh.phase_ticks > RESTART_DELAY) {
            ++sh.cfg.prng_seed;
            new_run();
        }
        break;
    }
}

static void plant_firewall(void)
{
    int cell = (bj.scroll_px + 170) / BJ_CELL_W;
    int i;

    for (i = 0; i < 6 && cell + i < 255; ++i) {
        if (bit_jumper_erect_firewall((uint8_t)(cell + i))) {
            ui_log("DEBUG: FIREWALL ERECTED.");
            return;
        }
    }
}

/* ---- rendering ---------------------------------------------------------- */

static void compose(void)
{
    draw_rails(&sh);
    draw_pane(&sh);
}

static void to_rgba(Color *out)
{
    int x, y;

    for (y = 0; y < SCREEN_H; ++y) {
        for (x = 0; x < SCREEN_W; ++x) {
            const uint8_t *c = gfx_palette[gfx_fb[y][x] & 15];

            out[y * SCREEN_W + x] = (Color){ c[0], c[1], c[2], 255 };
        }
    }
}

/* ---- debug HUD (window space, outside the C64 screen) ------------------- */

static int button(int x, int y, int w, const char *label)
{
    Rectangle r = { (float)x, (float)y, (float)w, 18.0f };
    int over = CheckCollisionPointRec(GetMousePosition(), r);

    DrawRectangleRec(r, over ? (Color){ 90, 90, 130, 255 }
                             : (Color){ 50, 50, 75, 255 });
    DrawText(label, x + (w - MeasureText(label, 10)) / 2, y + 4, 10, RAYWHITE);
    return over && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

/* A "label  [-] value [+]" row. Returns -1, 0 or +1. */
static int stepper(int x, int y, const char *label, const char *value)
{
    int delta = 0;

    DrawText(label, x, y + 4, 10, LIGHTGRAY);
    if (button(x + 110, y, 20, "-")) {
        delta = -1;
    }
    DrawText(value, x + 170 - MeasureText(value, 10) / 2, y + 4, 10, YELLOW);
    if (button(x + 210, y, 20, "+")) {
        delta = 1;
    }
    return delta;
}

static int bounded(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Draws one config row; changing it restarts the run. */
static int cfg_row(int x, int y, const char *label, uint8_t *field, int lo,
                   int hi, int step, const char *value)
{
    int d = stepper(x, y, label, value ? value : TextFormat("%d", *field));

    if (d) {
        *field = (uint8_t)bounded(*field + d * step, lo, hi);
    }
    return d != 0;
}

static void draw_hud(int x)
{
    static const char *cond[3] = { "MINT", "WORN", "JUNK" };
    int y = 8;
    int d, restart = 0;
    uint8_t old_sec = sh.cfg.sec_level;

    DrawText("DEBUG HUD", x, y, 20, SKYBLUE);
    y += 28;
#define ROW(call) do { restart |= (call); y += 20; } while (0)
    ROW(cfg_row(x, y, "Security level", &sh.cfg.sec_level, 1, 10, 1, 0));
    ROW(cfg_row(x, y, "Deck tier", &sh.cfg.deck_tier, 1, 5, 1, 0));
    ROW(cfg_row(x, y, "Deck CPU", &sh.cfg.deck_cpu, 0, 4, 1, 0));
    ROW(cfg_row(x, y, "Condition", &sh.cfg.deck_cond, 0, 2, 1,
                cond[sh.cfg.deck_cond]));
    ROW(cfg_row(x, y, "Runner REF", &sh.cfg.runner_ref, 1, 6, 1, 0));
    ROW(cfg_row(x, y, "Context", &sh.cfg.context, 0, 1, 1,
                sh.cfg.context ? "LIVE-HACK" : "PRE-SCOUT"));
    ROW(cfg_row(x, y, "Heat %", &sh.cfg.heat_pct, 0, 100, 10, 0));

    d = stepper(x, y, "Carrier Stabilizer",
                sh.cfg.skill_flags & BJ_SKILL_CARRIER_STAB ? "ON" : "off");
    if (d) {
        sh.cfg.skill_flags ^= BJ_SKILL_CARRIER_STAB;
        restart = 1;
    }
    y += 20;
    d = stepper(x, y, "Arena Rig-Jockey",
                sh.cfg.skill_flags & BJ_SKILL_RIG_JOCKEY ? "ON" : "off");
    if (d) {
        sh.cfg.skill_flags ^= BJ_SKILL_RIG_JOCKEY;
        restart = 1;
    }
    y += 20;
    d = stepper(x, y, "Seed", TextFormat("%04X", sh.cfg.prng_seed));
    if (d) {
        sh.cfg.prng_seed = (uint16_t)(sh.cfg.prng_seed + d);
        restart = 1;
    }
    y += 26;

    DrawText("Physics (live, 8.8 fixed)", x, y, 10, SKYBLUE);
    y += 14;
    d = stepper(x, y, "Gravity", TextFormat("%d", bj_tuning.gravity));
    bj_tuning.gravity = (int16_t)bounded(bj_tuning.gravity + d * 2, 8, 160);
    y += 20;
    d = stepper(x, y, "Jump adjust",
                TextFormat("%+d", bj_tuning.jump_adjust));
    bj_tuning.jump_adjust =
        (int16_t)bounded(bj_tuning.jump_adjust + d * 16, -320, 640);
    y += 20;
    d = stepper(x, y, "Air hop", TextFormat("%d", bj_tuning.air_hop));
    bj_tuning.air_hop = (int16_t)bounded(bj_tuning.air_hop + d * 16, 0, 1200);
    y += 26;

    DrawText("Parent game d20 roll", x, y, 10, SKYBLUE);
    y += 14;
    (void)cfg_row(x, y, "ProgTier", &sh.prog_tier, 0, 5, 1, 0);
    y += 20;
    (void)cfg_row(x, y, "Attr/Skill", &sh.attr_skill, 0, 12, 1, 0);
    y += 20;
    (void)cfg_row(x, y, "NodeDC", &sh.node_dc, 1, 40, 1, 0);
    y += 26;

    if (button(x, y, 74, "Restart (R)")) {
        restart = 1;
    }
    if (button(x + 78, y, 92, "Firewall (B)") && sh.phase == PHASE_RUN) {
        plant_firewall();
    }
    if (button(x + 174, y, 56, "Trace 0")) {
        sh.ui.trace_pct = 0;
    }
    y += 22;
    if (button(x, y, 74, "Scale (F2)")) {
        scale = scale == 3 ? 4 : 3;
    }
    if (button(x + 78, y, 92, "Reset physics")) {
        bit_jumper_reset_tuning();
    }
    y += 26;

    DrawText(TextFormat("feet y %d  vy %d  speed %d", bj.y >> 8, bj.vy,
                        bj.scroll_spd),
             x, y, 10, GRAY);
    y += 14;
    DrawText(TextFormat("cell %d/%d  time %.1fs  cooldown %d",
                        (bj.scroll_px + BJ_FOOT_MID) / BJ_CELL_W,
                        bj.cell_count, bj.ticks / (double)BJ_TICK_HZ,
                        bj.cooldown),
             x, y, 10, GRAY);
#undef ROW

    if (sh.cfg.sec_level != old_sec) {
        sh.node_dc = (uint8_t)(10 + sh.cfg.sec_level);
    }
    if (restart) {
        new_run();
    }
}

/* ---- input -------------------------------------------------------------- */

static int mouse_in_pane(void)
{
    Vector2 m = GetMousePosition();

    return m.x >= PANE_X * scale && m.x < (PANE_X + BJ_PANE_W) * scale &&
           m.y >= PANE_Y * scale && m.y < (PANE_Y + BJ_PANE_H) * scale;
}

static void rail_click(void)
{
    Vector2 m = GetMousePosition();
    int col = (int)m.x / scale / 8;
    int row = (int)m.y / scale / 8;

    if (col < 28 || col >= UI_COLS) {
        return;
    }
    if (row >= 2 && row < 2 + UI_SLOT_COUNT * 2) {
        sh.ui.slot = (uint8_t)((row - 2) / 2);
    } else if (row >= 16 && row < 16 + UI_MODE_COUNT) {
        sh.ui.mode = (uint8_t)(row - 16);
    }
}

static int any_down(const int *keys)
{
    for (; *keys; ++keys) {
        if (IsKeyDown(*keys)) {
            return 1;
        }
    }
    return 0;
}

static int any_pressed(const int *keys)
{
    for (; *keys; ++keys) {
        if (IsKeyPressed(*keys)) {
            return 1;
        }
    }
    return 0;
}

/* held: bits down right now. tapped: bits pressed since the last frame. */
static void read_input(uint8_t *held, uint8_t *tapped)
{
    static const int jump[] = { KEY_SPACE, KEY_W, KEY_UP, 0 };
    static const int fire[] = { KEY_F, KEY_X, KEY_ENTER, KEY_KP_ENTER, 0 };
    static const int abort_keys[] = { KEY_ESCAPE, 0 };
    static const int mode_key[UI_MODE_COUNT] = { KEY_C, KEY_H, KEY_M, KEY_V };
    int i;

    *held = 0;
    *tapped = 0;

    for (i = 0; i < UI_MODE_COUNT; ++i) {
        if (IsKeyPressed(mode_key[i])) {
            sh.ui.mode = (uint8_t)i;
        }
    }
    for (i = 0; i < UI_SLOT_COUNT; ++i) {
        if (IsKeyPressed(KEY_ZERO + i) || IsKeyPressed(KEY_KP_0 + i)) {
            sh.ui.slot = (uint8_t)i;
        }
    }
    if (IsKeyPressed(KEY_R)) {
        new_run();
    }
    if (IsKeyPressed(KEY_B) && sh.phase == PHASE_RUN) {
        plant_firewall();
    }
    if (IsKeyPressed(KEY_F2)) {
        scale = scale == 3 ? 4 : 3;
    }

    if (any_down(jump)) *held |= BJ_IN_JUMP;
    if (any_pressed(jump)) *tapped |= BJ_IN_JUMP;
    if (any_down(fire)) *held |= BJ_IN_FIRE;
    if (any_pressed(fire)) *tapped |= BJ_IN_FIRE;
    if (any_down(abort_keys)) *held |= BJ_IN_ABORT;
    if (any_pressed(abort_keys)) *tapped |= BJ_IN_ABORT;

    if (mouse_in_pane()) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) *held |= BJ_IN_JUMP;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) *tapped |= BJ_IN_JUMP;
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) *held |= BJ_IN_FIRE;
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) *tapped |= BJ_IN_FIRE;
    } else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        rail_click();
    }

    if (IsGamepadAvailable(0)) {
        const int a = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
        const int up = GAMEPAD_BUTTON_LEFT_FACE_UP;
        const int x = GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
        const int back = GAMEPAD_BUTTON_MIDDLE_LEFT;

        if (IsGamepadButtonDown(0, a) || IsGamepadButtonDown(0, up))
            *held |= BJ_IN_JUMP;
        if (IsGamepadButtonPressed(0, a) || IsGamepadButtonPressed(0, up))
            *tapped |= BJ_IN_JUMP;
        if (IsGamepadButtonDown(0, x)) *held |= BJ_IN_FIRE;
        if (IsGamepadButtonPressed(0, x)) *tapped |= BJ_IN_FIRE;
        if (IsGamepadButtonDown(0, back)) *held |= BJ_IN_ABORT;
        if (IsGamepadButtonPressed(0, back)) *tapped |= BJ_IN_ABORT;
    }
}

/* ---- screenshots -------------------------------------------------------- */

/* Good enough to get a run moving for a picture. */
static void autoplay(int ticks)
{
    int hold = 0;
    int t;

    if (ticks <= 0) {
        return;
    }
    tick(BJ_IN_JUMP, 1);
    for (t = 0; t < ticks; ++t) {
        int cell = (bj.scroll_px + BJ_FOOT_X1 + 8) / BJ_CELL_W;

        if (bj.grounded && !hold && cell < bj.cell_count &&
            !(bj.segments[cell] & BJ_CELL_HIGH)) {
            hold = 10;
        }
        tick(hold ? BJ_IN_JUMP : 0, 0);
        if (hold) {
            --hold;
        }
    }
}

static int headless_shot(const char *path)
{
    static Color pixels[SCREEN_W * SCREEN_H];
    Image img = { pixels, SCREEN_W, SCREEN_H, 1,
                  PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    Image big;
    int ok;

    compose();
    to_rgba(pixels);
    big = ImageCopy(img);
    ImageResizeNN(&big, SCREEN_W * 3, SCREEN_H * 3);
    ok = ExportImage(big, path);
    UnloadImage(big);
    return ok ? 0 : 1;
}

/* ---- main --------------------------------------------------------------- */

int main(int argc, char **argv)
{
    static Color pixels[SCREEN_W * SCREEN_H];
    const char *shot = 0, *winshot = 0;
    int ticks = 0, frames = 0, applied_scale = 0, i;
    uint8_t pending = 0;
    double behind = 0.0;
    Texture2D screen;
    Image blank;

    SetTraceLogLevel(LOG_WARNING);
    shell_init();

    for (i = 1; i + 1 < argc; i += 2) {
        const char *key = argv[i], *val = argv[i + 1];

        if (!strcmp(key, "--shot")) {
            shot = val;
        } else if (!strcmp(key, "--winshot")) {
            winshot = val;
        } else if (!strcmp(key, "--ticks")) {
            ticks = atoi(val);
        } else if (!strcmp(key, "--sec")) {
            sh.cfg.sec_level = (uint8_t)bounded(atoi(val), 1, 10);
            sh.node_dc = (uint8_t)(10 + sh.cfg.sec_level);
        } else if (!strcmp(key, "--tier")) {
            sh.cfg.deck_tier = (uint8_t)bounded(atoi(val), 1, 5);
        } else if (!strcmp(key, "--mode")) {
            const char *at = strchr("CHMV", val[0]);

            if (at && *at) {
                sh.ui.mode = (uint8_t)(at - "CHMV");
            }
        }
    }
    if (shot || winshot) {
        uint8_t mode = sh.ui.mode;

        new_run();
        sh.ui.mode = UI_MODE_HACK;
        autoplay(ticks);
        sh.ui.mode = mode;
        if (shot) {
            return headless_shot(shot);
        }
    } else {
        dice_state = (unsigned)time(0) | 1u;
    }

    InitWindow(SCREEN_W * scale + HUD_W, SCREEN_H * scale,
               "GHOSTWIRE//64 - BIT JUMPER");
    SetExitKey(KEY_NULL);             /* Esc jacks out, it does not quit */
    SetTargetFPS(60);
    applied_scale = scale;

    blank = GenImageColor(SCREEN_W, SCREEN_H, BLACK);
    screen = LoadTextureFromImage(blank);
    UnloadImage(blank);
    SetTextureFilter(screen, TEXTURE_FILTER_POINT);

    while (!WindowShouldClose()) {
        uint8_t held, tapped;

        if (scale != applied_scale) {
            SetWindowSize(SCREEN_W * scale + HUD_W, SCREEN_H * scale);
            applied_scale = scale;
        }

        read_input(&held, &tapped);
        pending |= tapped;          /* a tap between ticks is not lost */
        if (!winshot) {
            behind += GetFrameTime();
            if (behind > 0.1) {
                behind = 0.1;       /* after a stall, do not fast-forward */
            }
        }
        while (behind >= TICK_SECONDS) {
            tick((uint8_t)(held | pending), pending & BJ_IN_JUMP);
            pending = 0;
            behind -= TICK_SECONDS;
        }

        compose();
        to_rgba(pixels);
        UpdateTexture(screen, pixels);

        BeginDrawing();
        ClearBackground((Color){ 24, 24, 32, 255 });
        DrawTextureEx(screen, (Vector2){ 0, 0 }, 0.0f, (float)scale, WHITE);
        draw_hud(SCREEN_W * scale + 12);
        EndDrawing();

        if (winshot && ++frames == 3) {
            TakeScreenshot(winshot);
            break;
        }
    }

    UnloadTexture(screen);
    CloseWindow();
    return 0;
}
