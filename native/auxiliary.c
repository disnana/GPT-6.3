#include "star.h"

// Separate presentation surface. Never read back the flight view or wait for
// the other monitor's refresh before submitting the next Vulkan frame.
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *font;

Uint32 aux_id(void) { return window ? SDL_GetWindowID(window) : 0; }

void aux_close(void) {
    if (font)
        SDL_DestroyTexture(font);
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    font = NULL;
    renderer = NULL;
    window = NULL;
}

static bool upload(const uint8_t *atlas) {
    font = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, ATLAS, ATLAS);
    if (!font || SDL_SetTextureBlendMode(font, SDL_BLENDMODE_BLEND) < 0 ||
        SDL_SetTextureScaleMode(font, SDL_ScaleModeLinear) < 0)
        return false;
    // One upload per window. Convert the single-channel glyph and glow mask in
    // strips to keep scratch space independent of the full atlas height.
    enum { ROWS = 32 };
    SDL_Color *strip = SDL_malloc(ATLAS * ROWS * sizeof *strip);
    if (!strip)
        return false;
    bool ok = true;
    for (int y = 0; y < ATLAS && ok; y += ROWS) {
        SDL_Rect r = {0, y, ATLAS, SDL_min(ROWS, ATLAS - y)};
        for (int i = 0; i < ATLAS * r.h; ++i)
            strip[i] = (SDL_Color){255, 255, 255, atlas[y * ATLAS + i]};
        ok = SDL_UpdateTexture(font, &r, strip, ATLAS * sizeof *strip) == 0;
    }
    SDL_free(strip);
    return ok;
}

bool aux_toggle(SDL_Window *main_window, const uint8_t *atlas) {
    if (window) {
        aux_close();
        return true;
    }
    if (!main_window || !atlas)
        return false;
    int primary = SDL_GetWindowDisplayIndex(main_window);
    int displays = SDL_GetNumVideoDisplays();
    int target = displays > 1 && primary == 0 ? 1 : 0;
    SDL_Rect screen;
    if (SDL_GetDisplayUsableBounds(target, &screen) < 0 && SDL_GetDisplayBounds(target, &screen) < 0)
        return false;
    bool separate = displays > 1 && target != primary;
    int units = SDL_min(screen.w / 16, screen.h / 9);
    units = separate ? units * 9 / 10 : SDL_min(60, units * 3 / 4);
    int w = 16 * units, h = 9 * units;
    int x = screen.x + (screen.w - w) / 2;
    int y = screen.y + (screen.h - h) / 2;
    window = SDL_CreateWindow("STARFALL   /   TELEMETRY", x, y, w, h,
                              SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window)
        return false;
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer)
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer || SDL_RenderSetLogicalSize(renderer, 1600, 900) < 0 ||
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) < 0 || !upload(atlas)) {
        aux_close();
        return false;
    }
    SDL_SetWindowMinimumSize(window, SDL_min(w, 480), SDL_min(h, 270));
    SDL_ShowWindow(window);
    SDL_RaiseWindow(main_window);
    return true;
}

bool aux_frame(const Vertex *v, int count) {
    if (!window || count < 0 || count > MAX_VERTS || count % 3 || (count && !v))
        return false;
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)
        return true;
    if (SDL_SetRenderDrawColor(renderer, 2, 8, 18, 255) < 0 || SDL_RenderClear(renderer) < 0)
        return false;
    // Preserve alpha ordering. Consecutive triangles sharing an atlas binding
    // use the original interleaved UI buffer, including the RGBA bytes.
    for (int i = 0; i < count;) {
        bool textured = v[i].u >= 0;
        int end = i + 3;
        while (end < count && (v[end].u >= 0) == textured)
            end += 3;
        int stride = sizeof *v;
        if (SDL_RenderGeometryRaw(renderer, textured ? font : NULL, &v[i].x, stride,
                                  (const SDL_Color *)&v[i].rgba, stride, textured ? &v[i].u : NULL, stride,
                                  end - i, NULL, 0, 0) < 0)
            return false;
        i = end;
    }
    SDL_RenderPresent(renderer);
    return true;
}
