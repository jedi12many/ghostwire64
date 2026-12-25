/*
 * The Dead Drop on the PC: a window around pc_shell/hub_ui.c.
 *
 * Options:
 *   --save PATH     use this save file (default savegame.dat)
 *   --debug         F5 wins the job, F6 gives cash, F7 gives Street Cred
 *   --mute          no sound
 *   --keys LIST     press keys before showing anything, comma separated:
 *                   up down left right ok back erase win cash cred
 *                   type:TEXT, jump (tap Up at the deck), wait:FRAMES
 *   --shot PATH     write a picture and exit, without opening a window
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "raylib.h"

#include "gfx.h"
#include "hub_ui.h"
#include "savefile.h"
#include "sid_audio.h"
#include "sid_synth.h"

#define AUDIO_FRAMES 1536      /* about 35 ms a buffer                     */
#define SCANLINE_ALPHA 82      /* of 255: how much a dark line takes       */

static HubApp app;

/* Called by the synth fifty times a second of audio. */
static void audio_frame(void)
{
    sid_audio_tick(0);
}

/* The theme (or what Options put in its place) plays on the title screens and
 * around the Dead Drop. On a job there is only the deck's own tune, while a
 * hack is on. */
static uint8_t wanted_track(void)
{
    if (app.screen != SCR_MISSION) {
        return app.title_track;
    }
    return mission_ui_hacking(&app.mission) ? app.c.deck.sid_track
                                            : BJ_SID_SFX_ONLY;
}

static void to_rgba(Color *out)
{
    int x, y;

    for (y = 0; y < SCREEN_H; ++y) {
        for (x = 0; x < SCREEN_W; ++x) {
            const uint8_t *c = gfx_palette[gfx_fb[y][x] & 15];

            *out++ = (Color){ c[0], c[1], c[2], 255 };
        }
    }
}

static void script(const char *list)
{
    static const struct {
        const char *name;
        int key;
    } keys[] = {
        { "up", UI_UP }, { "down", UI_DOWN }, { "left", UI_LEFT },
        { "right", UI_RIGHT }, { "ok", UI_OK }, { "back", UI_BACK },
        { "erase", UI_ERASE }, { "win", UI_DEBUG_WIN },
        { "cash", UI_DEBUG_CASH }, { "cred", UI_DEBUG_CRED }
    };
    char word[32];
    size_t n, i;

    while (*list) {
        n = strcspn(list, ",");
        snprintf(word, sizeof word, "%.*s", (int)n, list);
        list += n + (list[n] == ',');
        if (!strcmp(word, "jump")) {
            app.pad_tapped = BJ_IN_UP;
            hub_ui_tick(&app);
            hub_ui_tick(&app);
            continue;
        }
        if (!strncmp(word, "wait:", 5)) {
            for (i = (size_t)atoi(word + 5); i; --i) {
                hub_ui_tick(&app);
            }
            continue;
        }
        if (!strncmp(word, "type:", 5)) {
            for (i = 5; word[i]; ++i) {
                hub_ui_key(&app, UI_CHAR, word[i]);
            }
            continue;
        }
        for (i = 0; i < sizeof keys / sizeof keys[0]; ++i) {
            if (!strcmp(word, keys[i].name)) {
                hub_ui_key(&app, keys[i].key, 0);
                break;
            }
        }
        if (i == sizeof keys / sizeof keys[0]) {
            fprintf(stderr, "unknown key: %s\n", word);
        }
    }
}

static int screenshot(const char *path)
{
    static Color pixels[SCREEN_W * SCREEN_H];
    Image img = { pixels, SCREEN_W, SCREEN_H, 1,
                  PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    Image big;
    int ok;

    hub_ui_draw(&app);
    to_rgba(pixels);
    big = ImageCopy(img);
    ImageResizeNN(&big, SCREEN_W * 3, SCREEN_H * 3);
    if (app.scanlines) {
        Color *p = (Color *)big.data;
        int i, keep = 255 - SCANLINE_ALPHA;

        for (i = 0; i < big.width * big.height; ++i) {
            if (i / big.width % 3 == 2) {
                p[i].r = (unsigned char)(p[i].r * keep / 255);
                p[i].g = (unsigned char)(p[i].g * keep / 255);
                p[i].b = (unsigned char)(p[i].b * keep / 255);
            }
        }
    }
    ok = ExportImage(big, path);
    UnloadImage(big);
    return ok ? 0 : 1;
}

/* The minigame wants to know what is held down, not just what was pressed. */
static void read_pad(void)
{
    static const struct {
        int key, alt, pad;
        uint8_t bit;
    } binds[] = {
        { KEY_UP, KEY_W, GAMEPAD_BUTTON_LEFT_FACE_UP, BJ_IN_UP },
        { KEY_DOWN, KEY_S, GAMEPAD_BUTTON_LEFT_FACE_DOWN, BJ_IN_DOWN },
        { KEY_LEFT, KEY_A, GAMEPAD_BUTTON_LEFT_FACE_LEFT, BJ_IN_LEFT },
        { KEY_RIGHT, KEY_D, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, BJ_IN_RIGHT },
        { KEY_SPACE, KEY_F, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, BJ_IN_FIRE },
        { KEY_ENTER, KEY_KP_ENTER, GAMEPAD_BUTTON_RIGHT_FACE_DOWN,
          BJ_IN_FIRE },
        { KEY_ESCAPE, KEY_ESCAPE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
          BJ_IN_ABORT }
    };
    size_t i;
    int pad = IsGamepadAvailable(0);

    app.pad_held = 0;
    for (i = 0; i < sizeof binds / sizeof binds[0]; ++i) {
        if (IsKeyDown(binds[i].key) || IsKeyDown(binds[i].alt) ||
            (pad && IsGamepadButtonDown(0, binds[i].pad))) {
            app.pad_held |= binds[i].bit;
        }
        if (IsKeyPressed(binds[i].key) || IsKeyPressed(binds[i].alt) ||
            (pad && IsGamepadButtonPressed(0, binds[i].pad))) {
            app.pad_tapped |= binds[i].bit;
        }
    }
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        app.pad_held |= BJ_IN_FIRE;
    }
}

/* Moving and erasing repeat when held; choosing must not, or holding Enter
 * would keep buying. */
static int pressed(int key)
{
    return IsKeyPressed(key) ||
           (key != KEY_ENTER && key != KEY_ESCAPE && IsKeyPressedRepeat(key));
}

static int pad(int button)
{
    return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button);
}

static void read_input(int scale)
{
    static const struct {
        int key, pad, ui;
    } binds[] = {
        { KEY_UP, GAMEPAD_BUTTON_LEFT_FACE_UP, UI_UP },
        { KEY_DOWN, GAMEPAD_BUTTON_LEFT_FACE_DOWN, UI_DOWN },
        { KEY_LEFT, GAMEPAD_BUTTON_LEFT_FACE_LEFT, UI_LEFT },
        { KEY_RIGHT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT, UI_RIGHT },
        { KEY_ENTER, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, UI_OK },
        { KEY_ESCAPE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, UI_BACK },
        { KEY_BACKSPACE, 0, UI_ERASE },
        { KEY_F5, 0, UI_DEBUG_WIN },
        { KEY_F6, 0, UI_DEBUG_CASH },
        { KEY_F7, 0, UI_DEBUG_CRED }
    };
    size_t i;
    int ch;

    for (i = 0; i < sizeof binds / sizeof binds[0]; ++i) {
        if (pressed(binds[i].key) || (binds[i].pad && pad(binds[i].pad))) {
            hub_ui_key(&app, binds[i].ui, 0);
        }
    }
    while ((ch = GetCharPressed()) != 0) {
        if (ch < 127) {
            hub_ui_key(&app, UI_CHAR, (char)ch);
        }
    }
    /* The C64 title's function keys. */
    if (app.screen == SCR_TITLE) {
        if (IsKeyPressed(KEY_F1)) {
            hub_ui_key(&app, UI_CHAR, '1');
        } else if (IsKeyPressed(KEY_F3)) {
            hub_ui_key(&app, UI_CHAR, '2');
        } else if (IsKeyPressed(KEY_F5)) {
            hub_ui_key(&app, UI_CHAR, '3');
        }
    }
    if (GetMouseDelta().x != 0 || GetMouseDelta().y != 0) {
        Vector2 over = GetMousePosition();

        hub_ui_hover(&app, (int)over.x / scale, (int)over.y / scale);
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 at = GetMousePosition();

        hub_ui_click(&app, (int)at.x / scale, (int)at.y / scale);
    }
}

int main(int argc, char **argv)
{
    static Color pixels[SCREEN_W * SCREEN_H];
    const char *save = SAVEFILE_NAME, *keys = 0, *shot = 0;
    static SidSynth synth;
    static int16_t audio[AUDIO_FRAMES];
    int debug = 0, mute = 0, sound = 0, scale = 3, applied = 3, i;
    uint8_t playing = BJ_SID_SFX_ONLY;
    AudioStream stream = { 0 };
    Texture2D screen;
    Image blank;

    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--debug")) {
            debug = 1;
        } else if (!strcmp(argv[i], "--mute")) {
            mute = 1;
        } else if (i + 1 < argc && !strcmp(argv[i], "--save")) {
            save = argv[++i];
        } else if (i + 1 < argc && !strcmp(argv[i], "--keys")) {
            keys = argv[++i];
        } else if (i + 1 < argc && !strcmp(argv[i], "--shot")) {
            shot = argv[++i];
        } else {
            /* Refuse rather than open a window nobody asked for. */
            fprintf(stderr, "usage: %s [--save PATH] [--debug] [--mute] "
                            "[--keys LIST] [--shot PATH]\n", argv[0]);
            return 2;
        }
    }

    SetTraceLogLevel(LOG_WARNING);
    hub_ui_init(&app, save, shot ? 64 : (uint16_t)time(0));
    app.debug = (uint8_t)debug;
    if (keys) {
        script(keys);
    }
    if (shot) {
        return screenshot(shot);
    }

    InitWindow(SCREEN_W * scale, SCREEN_H * scale,
               "GHOSTWIRE//64 - THE DEAD DROP");
    SetExitKey(KEY_NULL);             /* Esc goes back, it does not quit */
    SetTargetFPS(60);
    blank = GenImageColor(SCREEN_W, SCREEN_H, BLACK);
    screen = LoadTextureFromImage(blank);
    UnloadImage(blank);
    SetTextureFilter(screen, TEXTURE_FILTER_POINT);

    if (!mute) {
        InitAudioDevice();
        sound = IsAudioDeviceReady();
    }
    if (sound) {
        sid_audio_init(BJ_SID_SFX_ONLY);
        sid_synth_init(&synth, SID_SYNTH_RATE);
        SetAudioStreamBufferSizeDefault(AUDIO_FRAMES);
        stream = LoadAudioStream(SID_SYNTH_RATE, 16, 1);
        PlayAudioStream(stream);
    }

    while (!WindowShouldClose() && !app.quit) {
        if (IsKeyPressed(KEY_F2)) {
            scale = scale == 3 ? 4 : 3;
        }
        if (scale != applied) {
            SetWindowSize(SCREEN_W * scale, SCREEN_H * scale);
            applied = scale;
        }
        read_input(scale);
        read_pad();
        hub_ui_tick(&app);
        if (sound && wanted_track() != playing) {
            playing = wanted_track();
            sid_audio_set_track(playing);
        }
        while (sound && IsAudioStreamProcessed(stream)) {
            sid_synth_render(&synth, audio, AUDIO_FRAMES, audio_frame);
            UpdateAudioStream(stream, audio, AUDIO_FRAMES);
        }
        hub_ui_draw(&app);
        to_rgba(pixels);
        UpdateTexture(screen, pixels);

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(screen, (Rectangle){ 0, 0, SCREEN_W, SCREEN_H },
                       (Rectangle){ 0, 0, (float)(SCREEN_W * scale),
                                    (float)(SCREEN_H * scale) },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        if (app.scanlines) {
            for (i = 0; i < SCREEN_H; ++i) {
                DrawRectangle(0, i * scale + scale - 1, SCREEN_W * scale, 1,
                              (Color){ 0, 0, 0, SCANLINE_ALPHA });
            }
        }
        EndDrawing();
    }

    if (sound) {
        UnloadAudioStream(stream);
        CloseAudioDevice();
    }
    UnloadTexture(screen);
    CloseWindow();
    return 0;
}
