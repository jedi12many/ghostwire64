/* The picture tube. See crt.h. */
#include "crt.h"

/* How far the glass bows, across and down. */
#define BOW_X 0.012f
#define BOW_Y 0.020f

static const char *glass =
#ifdef __EMSCRIPTEN__
    "#version 300 es\n"
    "precision highp float;\n"
#else
    "#version 330\n"
#endif
    "in vec2 fragTexCoord;\n"
    "in vec4 fragColor;\n"
    "out vec4 finalColor;\n"
    "uniform sampler2D texture0;\n"
    "uniform float dark;\n"              /* of a scanline                 */
    "uniform float thin;\n"              /* its share of a picture row    */
    "uniform float rows;\n"
    "uniform vec2 bow;\n"
    "void main() {\n"
    "    vec2 c = fragTexCoord * 2.0 - 1.0;\n"
    "    c *= 1.0 + bow * c.yx * c.yx;\n"
    "    vec2 uv = c * 0.5 + 0.5;\n"
    "    if (any(lessThan(uv, vec2(0.0))) ||\n"
    "        any(greaterThan(uv, vec2(1.0)))) {\n"
    "        finalColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
    "        return;\n"
    "    }\n"
    "    vec3 rgb = texture(texture0, uv).rgb;\n"
    "    if (fract(uv.y * rows) > 1.0 - thin) rgb *= 1.0 - dark;\n"
    "    if (bow.x > 0.0) {\n"           /* and dim towards the corners   */
    "        vec2 e = uv * (1.0 - uv);\n"
    "        rgb *= clamp(pow(e.x * e.y * 40.0, 0.12), 0.0, 1.0);\n"
    "    }\n"
    "    finalColor = vec4(rgb, 1.0) * fragColor;\n"
    "}\n";

static Shader shader;
static int at_dark, at_thin, at_rows, at_bow;
static int ready;

void crt_load(void)
{
    shader = LoadShaderFromMemory(0, glass);
    at_dark = GetShaderLocation(shader, "dark");
    at_thin = GetShaderLocation(shader, "thin");
    at_rows = GetShaderLocation(shader, "rows");
    at_bow = GetShaderLocation(shader, "bow");
    ready = at_dark >= 0 && at_bow >= 0;
}

void crt_unload(void)
{
    if (ready) {
        UnloadShader(shader);
        ready = 0;
    }
}

void crt_bend(int curve, float *u, float *v)
{
    float x, y;

    if (!curve || !ready) {
        return;
    }
    x = *u * 2.0f - 1.0f;
    y = *v * 2.0f - 1.0f;
    *u = x * (1.0f + BOW_X * y * y) * 0.5f + 0.5f;
    *v = y * (1.0f + BOW_Y * x * x) * 0.5f + 0.5f;
}

void crt_draw(Texture2D picture, Rectangle dst, int scale, float dark,
              int curve)
{
    Rectangle src = { 0, 0, (float)picture.width, (float)picture.height };
    Vector2 origin = { 0, 0 };
    int i;

    if (scale < 2) {                  /* no room for lines between rows */
        dark = 0.0f;
    }
    if (ready) {
        float thin = 1.0f / (float)scale;
        float rows = (float)picture.height;
        float bow[2] = { curve ? BOW_X : 0.0f, curve ? BOW_Y : 0.0f };

        SetShaderValue(shader, at_dark, &dark, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader, at_thin, &thin, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader, at_rows, &rows, SHADER_UNIFORM_FLOAT);
        SetShaderValue(shader, at_bow, bow, SHADER_UNIFORM_VEC2);
        BeginShaderMode(shader);
        DrawTexturePro(picture, src, dst, origin, 0.0f, WHITE);
        EndShaderMode();
        return;
    }
    DrawTexturePro(picture, src, dst, origin, 0.0f, WHITE);
    for (i = 0; i < picture.height && dark > 0.0f; ++i) {
        DrawRectangle((int)dst.x, (int)dst.y + i * scale + scale - 1,
                      (int)dst.width, 1,
                      (Color){ 0, 0, 0, (unsigned char)(dark * 255.0f) });
    }
}
