/*
 * The Dead Drop on the PC: a window around pc_shell/hub_ui.c.
 *
 * Keys: arrows, Enter, Esc, Tab and Shift+Tab, F2 for the window size. A pad
 * does the same with the cross or left stick, A, B and the shoulders; on a
 * job Y looks at the target, Start pauses, the triggers set the clock and X
 * runs AUTORUN.SH at the deck.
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

#include "crt.h"
#include "gfx.h"
#include "hub_ui.h"
#include "savefile.h"
#include "sid_audio.h"
#include "sid_synth.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

#include "web.h"

#define ZOOM_MAX 12
#define AS_TEXT(x) #x
#define TEXT_OF(x) AS_TEXT(x)
#endif

#define AUDIO_FRAMES 1536      /* about 35 ms a buffer                     */
#define BORDER_X 16            /* the Commodore border, in picture pixels  */
#define BORDER_Y 14
#define STICK    0.5f          /* how far is a push                        */

/* Of 255: how much a dark line takes, by SCAN_*. */
static const int scan_alpha[SCAN_COUNT] = { 0, 82, 150 };

static HubApp app;
static int zoom;               /* window pixels to a pixel of the picture  */
static int bordered, sound;
static SidSynth synth;
static AudioStream stream;
static Texture2D screen;

/* Called by the synth fifty times a second of audio. */
static void audio_frame(void)
{
    sid_audio_tick(0);
}

#ifdef __EMSCRIPTEN__
/* The browser asks for as much sound as it wants, and how much that is differs
 * from one to the next: a buffer of our own size would leave holes. This runs
 * between pictures, never during one. A hidden page goes quiet; one that is
 * only drawn slowly plays on. */
static void web_audio(void *out, unsigned int count)
{
    if (web_hidden()) {
        memset(out, 0, count * sizeof(int16_t));
    } else {
        sid_synth_render(&synth, out, (int)count, audio_frame);
    }
}
#endif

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

#define TOLD_FRAMES 60

static int told;               /* frames left of showing the volume        */

static void volume_key(int step)
{
    hub_ui_volume(&app, step);
    told = TOLD_FRAMES;
}

/* Over whatever is on, since the keys work anywhere. */
static void show_volume(void)
{
    int i;

    gfx_noclip();
    gfx_rect(76, 84, 168, 32, C_BLACK);
    gfx_rect(78, 86, 164, 28, C_DGREY);
    gfx_rect(79, 87, 162, 26, C_BLACK);
    gfx_text(88, 96, app.volume ? "VOLUME" : "SILENT", C_WHITE);
    for (i = 0; i < VOLUME_MAX; ++i) {
        gfx_rect(144 + i * 9, 95, 7, 10, i < app.volume ? C_LGREEN : C_DGREY);
    }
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
        int i, keep = 255 - scan_alpha[app.scanlines];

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

/* 0..3: up, down, left, right, on the cross or the left stick. */
static int pad_toward(int dir)
{
    static const int button[4] = {
        GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
        GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT
    };
    float push;

    if (!IsGamepadAvailable(0)) {
        return 0;
    }
    push = GetGamepadAxisMovement(0, dir < 2 ? GAMEPAD_AXIS_LEFT_Y
                                             : GAMEPAD_AXIS_LEFT_X);
    return IsGamepadButtonDown(0, button[dir]) ||
           (dir & 1 ? push > STICK : push < -STICK);
}

static int pad(int button)
{
    return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button);
}

/* The minigame wants to know what is held down, not just what was pressed. */
static void read_pad(void)
{
    static const struct {
        int key, alt, pad;
        uint8_t bit;
    } binds[] = {
        { KEY_UP, KEY_W, 0, BJ_IN_UP },
        { KEY_DOWN, KEY_S, 0, BJ_IN_DOWN },
        { KEY_LEFT, KEY_A, 0, BJ_IN_LEFT },
        { KEY_RIGHT, KEY_D, 0, BJ_IN_RIGHT },
        { KEY_SPACE, KEY_F, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, BJ_IN_FIRE },
        { KEY_ENTER, KEY_KP_ENTER, GAMEPAD_BUTTON_RIGHT_FACE_DOWN,
          BJ_IN_FIRE },
        { KEY_ESCAPE, KEY_ESCAPE, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
          BJ_IN_ABORT }
    };
    static uint8_t pushed;
    uint8_t push = 0;
    size_t i;
    int gamepad = IsGamepadAvailable(0);

    app.pad_held = 0;
    for (i = 0; i < sizeof binds / sizeof binds[0]; ++i) {
        if (IsKeyDown(binds[i].key) || IsKeyDown(binds[i].alt) ||
            (gamepad && binds[i].pad &&
             IsGamepadButtonDown(0, binds[i].pad))) {
            app.pad_held |= binds[i].bit;
        }
        if (IsKeyPressed(binds[i].key) || IsKeyPressed(binds[i].alt) ||
            (binds[i].pad && pad(binds[i].pad))) {
            app.pad_tapped |= binds[i].bit;
        }
    }
    /* The first four bindings are the directions, in pad_toward's order. */
    for (i = 0; i < 4; ++i) {
        if (pad_toward((int)i)) {
            push |= binds[i].bit;
        }
    }
    app.pad_held |= push;
    app.pad_tapped |= (uint8_t)(push & ~pushed);
    pushed = push;
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        app.pad_held |= BJ_IN_FIRE;
    }
}

/* Moving and erasing repeat when held; choosing must not, or holding Enter
 * would keep buying. */
static int pressed(int key)
{
    return IsKeyPressed(key) ||
           (key != KEY_ENTER && key != KEY_KP_ENTER && key != KEY_ESCAPE &&
            IsKeyPressedRepeat(key));
}

/* A direction held on the pad repeats as a held key does. */
static int pad_stepped(int dir)
{
    static int frames[4];

    if (!pad_toward(dir)) {
        frames[dir] = 0;
        return 0;
    }
    ++frames[dir];
    return frames[dir] == 1 || (frames[dir] > 24 && frames[dir] % 6 == 0);
}

/* What the rest of the pad does out on a job. */
static void pad_on_job(void)
{
    if (mission_ui_hacking(&app.mission)) {
        if (pad(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            hub_ui_key(&app, UI_CHAR,                     /* AUTORUN.SH */
                       app.mission.view == MV_DUEL ? 'r' : 'a');
        }
        return;
    }
    if (pad(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
        hub_ui_key(&app, UI_CHAR, 'e');                   /* the target */
    }
    if (pad(GAMEPAD_BUTTON_MIDDLE_RIGHT)) {
        hub_ui_key(&app, UI_CHAR, 'p');                   /* pause      */
    }
    if (pad(GAMEPAD_BUTTON_LEFT_TRIGGER_2)) {
        hub_ui_key(&app, UI_CHAR, '-');
    }
    if (pad(GAMEPAD_BUTTON_RIGHT_TRIGGER_2)) {
        hub_ui_key(&app, UI_CHAR, '+');
    }
}

/* The framebuffer pixel under the mouse. 0 if it is off the picture. */
static int pointed(int *x, int *y)
{
    Vector2 at = GetMousePosition();
    float scale = (float)zoom;
    float u = (at.x - (app.border ? BORDER_X : 0) * scale) /
              (SCREEN_W * scale);
    float v = (at.y - (app.border ? BORDER_Y : 0) * scale) /
              (SCREEN_H * scale);

    if (u < 0 || u >= 1 || v < 0 || v >= 1) {
        return 0;
    }
    crt_bend(app.curve, &u, &v);
    if (u < 0 || u >= 1 || v < 0 || v >= 1) {
        return 0;
    }
    *x = (int)(u * SCREEN_W);
    *y = (int)(v * SCREEN_H);
    return 1;
}

static void read_input(void)
{
    static const struct {
        int key, alt, pad, dir, ui;
    } binds[] = {
        { KEY_UP, 0, 0, 1, UI_UP },
        { KEY_DOWN, 0, 0, 2, UI_DOWN },
        { KEY_LEFT, 0, 0, 3, UI_LEFT },
        { KEY_RIGHT, 0, 0, 4, UI_RIGHT },
        { KEY_ENTER, KEY_KP_ENTER, GAMEPAD_BUTTON_RIGHT_FACE_DOWN, 0, UI_OK },
        { KEY_ESCAPE, 0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, 0, UI_BACK },
        { KEY_BACKSPACE, 0, 0, 0, UI_ERASE },
        { 0, 0, GAMEPAD_BUTTON_LEFT_TRIGGER_1, 0, UI_PREV_TAB },
        { 0, 0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1, 0, UI_NEXT_TAB },
        { KEY_F5, 0, 0, 0, UI_DEBUG_WIN },
        { KEY_F6, 0, 0, 0, UI_DEBUG_CASH },
        { KEY_F7, 0, 0, 0, UI_DEBUG_CRED }
    };
    size_t i;
    int ch, x, y;

    for (i = 0; i < sizeof binds / sizeof binds[0]; ++i) {
        int hit = (binds[i].key && pressed(binds[i].key)) ||
                  (binds[i].alt && pressed(binds[i].alt)) ||
                  (binds[i].pad && pad(binds[i].pad));

        /* Always count the pad's frames, whether or not a key hit. */
        if (binds[i].dir && pad_stepped(binds[i].dir - 1)) {
            hit = 1;
        }
        if (hit) {
            hub_ui_key(&app, binds[i].ui, 0);
        }
    }
    if (pressed(KEY_TAB)) {
        hub_ui_key(&app, IsKeyDown(KEY_LEFT_SHIFT) ||
                         IsKeyDown(KEY_RIGHT_SHIFT) ? UI_PREV_TAB
                                                    : UI_NEXT_TAB, 0);
    }
    if (app.screen == SCR_MISSION) {
        pad_on_job();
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
        } else if (IsKeyPressed(KEY_F7)) {
            hub_ui_key(&app, UI_CHAR, '4');
        }
    }
    if ((GetMouseDelta().x != 0 || GetMouseDelta().y != 0) && pointed(&x, &y)) {
        hub_ui_hover(&app, x, y);
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && pointed(&x, &y)) {
        hub_ui_click(&app, x, y);
    }
}

/* The window follows the options, or in a browser the page. */
static void fit_window(void)
{
    int w = SCREEN_W + (app.border ? 2 * BORDER_X : 0);
    int h = SCREEN_H + (app.border ? 2 * BORDER_Y : 0);
#ifdef __EMSCRIPTEN__
    int want = web_zoom(w, h, ZOOM_MAX);
#else
    int want = app.window;
#endif

    if (want != zoom || app.border != bordered) {
        zoom = want;
        bordered = app.border;
        SetWindowSize(w * zoom, h * zoom);
    }
#ifdef __EMSCRIPTEN__
    web_fit(w * zoom, h * zoom);       /* the page's own zoom may change */
#endif
}

/* Put the framebuffer in the window: the border round it, then the tube. */
static void present(void)
{
    static Color pixels[SCREEN_W * SCREEN_H];
    const uint8_t *edge = gfx_palette[hub_ui_border(&app) & 15];
    int scale = zoom;
    Rectangle picture = {
        (float)((app.border ? BORDER_X : 0) * scale),
        (float)((app.border ? BORDER_Y : 0) * scale),
        (float)(SCREEN_W * scale), (float)(SCREEN_H * scale)
    };

    hub_ui_draw(&app);
    if (told) {
        --told;
        show_volume();
    }
    to_rgba(pixels);
    UpdateTexture(screen, pixels);

    BeginDrawing();
    ClearBackground(app.border ? (Color){ edge[0], edge[1], edge[2], 255 }
                               : BLACK);
    crt_draw(screen, picture, scale, scan_alpha[app.scanlines] / 255.0f,
             app.curve);
    EndDrawing();
}

/* One sixtieth of a second, or a few of them if the last came late. */
static void run(int ticks)
{
#ifndef __EMSCRIPTEN__
    static int16_t audio[AUDIO_FRAMES];
#endif
    static uint8_t playing = BJ_SID_SFX_ONLY;

    if (IsKeyPressed(KEY_F2)) {
        hub_ui_next_window(&app);
    }
    if (pressed(KEY_F9)) {
        volume_key(-1);
    } else if (pressed(KEY_F10)) {
        volume_key(1);
    }
    /* Half the steps should sound half as loud, which takes a quarter of it. */
    synth.gain = SID_SYNTH_GAIN * app.volume * app.volume /
                 (VOLUME_MAX * VOLUME_MAX);
    fit_window();
    read_input();
    read_pad();
    while (ticks--) {
        hub_ui_tick(&app);
    }
    if (sound && wanted_track() != playing) {
        playing = wanted_track();
        sid_audio_set_track(playing);
    }
#ifndef __EMSCRIPTEN__
    while (sound && IsAudioStreamProcessed(stream)) {
        sid_synth_render(&synth, audio, AUDIO_FRAMES, audio_frame);
        UpdateAudioStream(stream, audio, AUDIO_FRAMES);
    }
#endif
    present();
}

#ifdef __EMSCRIPTEN__
/* The browser calls as often as its screen is drawn, which may be 144 times a
 * second or 30. The game always runs at 60. */
static void on_frame(void)
{
    static double last, owed;
    double now = emscripten_get_now();
    int ticks;

    owed += last ? (now - last) * 60.0 / 1000.0 : 1.0;
    last = now;
    ticks = (int)(owed + 0.1);         /* a hair early is on time */
    if (ticks < 1) {
        return;                        /* keys pressed wait for the next */
    }
    owed -= ticks;
    run(ticks > 4 ? 4 : ticks);        /* back from another tab */
}
#endif

int main(int argc, char **argv)
{
    const char *save = SAVEFILE_NAME, *keys = 0, *shot = 0;
    int debug = 0, mute = 0, i;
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
#ifdef __EMSCRIPTEN__
    web_fetch(SAVEFILE_NAME);
    web_fetch(SAVEFILE_NAME ".cfg");
#endif
    hub_ui_init(&app, save, shot ? 64 : (uint16_t)time(0));
    app.debug = (uint8_t)debug;
    if (keys) {
        script(keys);
    }
    if (shot) {
        return screenshot(shot);
    }

    InitWindow(SCREEN_W * app.window, SCREEN_H * app.window,
               "GHOSTWIRE//64 - THE DEAD DROP");
    zoom = 0;                         /* not fitted yet */
    crt_load();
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
#ifdef __EMSCRIPTEN__
        SetAudioStreamCallback(stream, web_audio);
#endif
        PlayAudioStream(stream);
    }

#ifdef __EMSCRIPTEN__
    web_ready(TEXT_OF(GW_BUILD));
    emscripten_set_main_loop(on_frame, 0, 1);          /* does not return */
#endif
    while (!WindowShouldClose() && !app.quit) {
        run(1);
    }

    if (sound) {
        UnloadAudioStream(stream);
        CloseAudioDevice();
    }
    crt_unload();
    UnloadTexture(screen);
    CloseWindow();
    return 0;
}
