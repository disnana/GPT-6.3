#include "star.h"
#include <ft2build.h>
#include <math.h>
#include <stdio.h>
#include FT_FREETYPE_H

Vertex batch[MAX_VERTS];
int used;
static unsigned char atlas[ATLAS * ATLAS];
typedef struct {
    int x, y, w, h, left, top;
    float advance;
} Glyph;
static Glyph glyph[65536];
enum { EM = 44, BLUR = 128 };

// Two periodic 256² R8 maps share the existing atlas upload: brushed alloy
// roughness and stamped panel relief. One-texel gutters keep filtering local.
static void alloy_maps(void) {
    uint32_t seed = 31;
    for (int y = 0; y < 256; y++) {
        seed = seed * 1664525u + 1013904223u;
        int grain = (int)(seed >> 27) - 16;
        for (int x = 0; x < 256; x++) {
            seed = seed * 1664525u + 1013904223u;
            int u = (x + ((y / 64) & 1) * 48) % 128, v = y % 64;
            int dx = SDL_min(u, 127 - u), dy = SDL_min(v, 63 - v);
            int edge = SDL_min(dx, dy);
            int bolt = (dx - 6)*(dx - 6) + (dy - 6)*(dy - 6);
            int level = edge == 0 ? 38 : edge == 1 ? 192 : bolt < 4 ? 46 : bolt < 9 ? 182 : 128;
            if (v >= 22 && v < 42 && u > 92 && u < 116 && v % 4 < 2)
                level = 88;
            int patina = ((y / 64 * 5 + (x + 48 * (y / 64 % 2)) / 128 % 2 * 3) % 8) * 6;
            atlas[(y+1)*ATLAS + 133+x] = 105 + patina + grain + (int)(seed >> 26) - 32;
            atlas[(y+1)*ATLAS + 391+x] = level;
        }
    }
    for (int start = 133; start <= 391; start += 258)
        for (int y = -1; y <= 256; y++)
            for (int x = -1; x <= 256; x++)
                if (x < 0 || x == 256 || y < 0 || y == 256)
                    atlas[(y+1)*ATLAS+start+x] = atlas[((y+256)%256+1)*ATLAS+start+(x+256)%256];
}

const uint8_t *font_init(void) {
    FT_Library lib;
    FT_Face font;
    if (FT_Init_FreeType(&lib) || FT_New_Face(lib, "Pilot.otf", 0, &font) || FT_Set_Pixel_Sizes(font, 0, EM))
        return NULL;
    alloy_maps();
    int x = 650, y = 1;
    FT_UInt index;
    for (FT_ULong c = FT_Get_First_Char(font, &index); index; c = FT_Get_Next_Char(font, c, &index)) {
        if (c >= 65536 || FT_Load_Glyph(font, index, FT_LOAD_RENDER | FT_LOAD_NO_HINTING))
            continue;
        FT_GlyphSlot g = font->glyph;
        int w = g->bitmap.width, h = g->bitmap.rows;
        if (x + w >= ATLAS) {
            y += EM + 12;
            x = y < 260 ? 650 : 1;
        }
        if (y + h >= ATLAS || h > EM + 10) {
            fprintf(stderr, "Atlas overflow %d %d\n", y, h);
            return NULL;
        }
        glyph[c] = (Glyph){x, y, w, h, g->bitmap_left, g->bitmap_top, g->advance.x / 64.f};
        for (int i = 0; i < h; i++)
            memcpy(atlas + (y + i) * ATLAS + x, g->bitmap.buffer + i * g->bitmap.pitch, w);
        x += w + 3;
    }
    FT_Done_Face(font);
    FT_Done_FreeType(lib);
    for (int j = 0; j < BLUR; j++)
        for (int i = 0; i < BLUR; i++) {
            float r = hypotf(i - 63.5f, j - 63.5f) / 64;
            atlas[j * ATLAS + i] = 255 * powf(fmaxf(0, 1 - r), 3);
        }
    return atlas;
}
static uint32_t pack(Color c) { return SDL_SwapBE32(c); }
static void quad(float x, float y, float w, float h, float u, float v, float du, float dv, Color col) {
    if (used > MAX_VERTS - 6)
        return;
    uint32_t c = pack(col);
    Vertex a = {x, y, u, v, c}, b = {x + w, y, u + du, v, c}, d = {x, y + h, u, v + dv, c},
           e = {x + w, y + h, u + du, v + dv, c};
    batch[used++] = a;
    batch[used++] = b;
    batch[used++] = d;
    batch[used++] = d;
    batch[used++] = b;
    batch[used++] = e;
}
static float glow_scale = 1.f;

void draw_glow(float fraction) { glow_scale = fminf(1.5f, fmaxf(0.f, fraction)); }

void glow(float x, float y, float r, Color c) {
    unsigned alpha = (unsigned)((c & 255u) * glow_scale + .5f);
    if (!alpha)
        return;
    // Above full opacity grow the halo rather than wrapping the alpha byte.
    if (alpha > 255u) {
        r *= sqrtf(alpha / 255.f);
        alpha = 255u;
    }
    c = (c & 0xffffff00u) | alpha;
    quad(x - r, y - r, r * 2, r * 2, 0, 0, (float)BLUR / ATLAS, (float)BLUR / ATLAS, c);
}
void box(float x, float y, float w, float h, Color c) { quad(x, y, w, h, -1, 0, 0, 0, c); }
void tri(float x, float y, float a, float b, float u, float v, Color c) {
    if (used > MAX_VERTS - 3)
        return;
    c = pack(c);
    batch[used++] = (Vertex){x, y, -1, 0, c};
    batch[used++] = (Vertex){a, b, -1, 0, c};
    batch[used++] = (Vertex){u, v, -1, 0, c};
}
void line(float x, float y, float a, float b, float w, Color c) {
    float len = hypotf(a - x, b - y);
    if (len < .001f)
        return;
    float dx = (y - b) * .5f * w / len, dy = (a - x) * .5f * w / len;
    tri(x - dx, y - dy, x + dx, y + dy, a + dx, b + dy, c);
    tri(x - dx, y - dy, a - dx, b - dy, a + dx, b + dy, c);
}
static void circle(float x, float y, float r, float w, Color c) {
    int n = r < 5 ? 12 : r < 30 ? 32 : 80;
    float a = x + r, b = y, cs = cosf(6.2831853f / n), sn = sinf(6.2831853f / n);
    for (int i = 0; i < n; i++) {
        float u = x + (a - x) * cs - (b - y) * sn, v = y + (a - x) * sn + (b - y) * cs;
        if (w)
            line(a, b, u, v, w, c);
        else
            tri(x, y, a, b, u, v, c);
        a = u;
        b = v;
    }
}
void disk(float x, float y, float r, Color c) { circle(x, y, r, 0, c); }
void ring(float x, float y, float r, float w, Color c) { circle(x, y, r, w, c); }
static float typeset(float x, float y, float size, Color color, const char *s) {
    if (english)
        s = translated(s);
    const unsigned char *p = (const unsigned char *)s;
    float scale = size / EM, pen = x;
    while (*p) {
        unsigned c = *p++;
        if (c >= 192) {
            c &= c >= 240 ? 7 : c >= 224 ? 15 : 31;
            while ((*p & 192) == 128)
                c = c * 64 + (*p++ & 63);
        }
        Glyph g = glyph[c < 65536 ? c : 63];
        if (!g.advance)
            g = glyph[63];
        if (color && g.w)
            quad(pen + g.left * scale, y + size * .875f - g.top * scale, g.w * scale, g.h * scale,
                 (float)g.x / ATLAS, (float)g.y / ATLAS, (float)g.w / ATLAS, (float)g.h / ATLAS, color);
        pen += scale * g.advance;
    }
    return pen - x;
}
float measure(float size, const char *s) { return typeset(0, 0, size, 0, s); }
void text(float x, float y, float size, Color c, const char *s) { typeset(x, y, size, c, s); }
