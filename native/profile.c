#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "platform.h"
#include <errno.h>
#include <string.h>

// SF2 is a fixed sequence of little endian 32-bit words. Both supported targets are x86-64.
_Static_assert(sizeof(int) == 4 && sizeof(Wing) == 24 && SDL_BYTEORDER == SDL_LIL_ENDIAN,
               "unsupported profile ABI");
static uint32_t checksum(const Profile *p) {
    const unsigned char *bytes = (const unsigned char *)p;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < sizeof(*p); i++)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
static bool valid(const Profile *p) {
    if (p->count < 0 || p->count > 120 || p->owned < 1 || p->owned > 31 || !(p->owned & 1) || p->model < 0 ||
        p->model > 4 || !(p->owned & (1 << p->model)))
        return false;
    if ((unsigned)p->level > 4 || (unsigned)p->deal > 5 || (unsigned)p->reactor > 3 ||
        (unsigned)p->carrier > 1 || (unsigned)p->freight > 99 || (unsigned)p->port > 2 ||
        (unsigned)p->destination > 2 || p->mask < 1 || p->mask > 15 || (unsigned)p->volume > 10 ||
        (unsigned)p->view > 2 || (unsigned)p->range > 3 || p->sensitivity < 1 || p->sensitivity > 10 ||
        (unsigned)p->limit > 2 || (unsigned)p->missions > 999999 || (unsigned)p->credits > 9999999 ||
        (unsigned)p->rep > 9999999 || (unsigned)p->trips > 9999999 || (unsigned)p->linked > 1)
        return false;
    for (int i = 0; i < 6; i++)
        if ((unsigned)p->gear[i] > (i == 5 ? 1u : 3u) || (unsigned)p->fulfilled[i] > 999999)
            return false;
    for (int i = 0; i < p->count; i++) {
        Wing w = p->wing[i];
        if ((unsigned)w.model > 4 || (unsigned)w.chip > 4 || (unsigned)w.part > 3 || (unsigned)w.active > 1 ||
            !(w.chips & (1 << w.chip)) || !(w.parts & (1 << w.part)))
            return false;
    }
    return true;
}
void load_profile(App *a) {
    Profile p = {.owned = 1,
                 .volume = 6,
                 .range = 1,
                 .sensitivity = 5,
                 .limit = 1,
                 .level = 1,
                 .count = 2,
                 .mask = 15};
    for (int i = 0; i < 2; i++)
        p.wing[i] = (Wing){.active = 1, .chips = 1, .parts = 1};
    a->p = p;
    if (a->preview && !a->dir)
        return;
    if (!a->preview)
        a->dir = SDL_GetPrefPath("Starfall", "Native");
    char path[4096];
    if (!a->dir || snprintf(path, sizeof path, "%spilot.dat", a->dir) >= (int)sizeof path)
        goto failed;
    FILE *f = profile_file(path, 0);
    if (!f) {
        if (errno == ENOENT)
            return;
        goto failed;
    }
    char magic[4];
    uint32_t sum = 0;
    bool ok = fread(magic, 1, 4, f) == 4;
    if (ok && !memcmp(magic, "SF1 ", 4)) {
        ok = fscanf(f, "%9d %9d %9d %9d %9d %9d %9d %9d %9d %9d", &p.credits, &p.owned, &p.model, &p.missions,
                    &p.volume, &p.view, &p.range, &p.sensitivity, &p.limit, &p.reactor) == 10;
    } else {
        ok = ok && !memcmp(magic, "SF2 ", 4) && fread(&p, sizeof p, 1, f) == 1 && fread(&sum, 4, 1, f) == 1 &&
             checksum(&p) == sum && fgetc(f) == EOF;
    }
    fclose(f);
    if (ok && valid(&p)) {
        a->p = p;
        return;
    }
failed:
    a->save_error = true;
    if (!a->preview)
        SDL_free(a->dir);
    a->dir = NULL;
}
void save_profile(App *a) {
    if (!a->dir)
        return;
    a->save_error = true;
    if (!valid(&a->p))
        return;
    char path[4096], tmp[4096];
    snprintf(path, sizeof path, "%spilot.dat", a->dir);
    snprintf(tmp, sizeof tmp, "%spilot.tmp", a->dir);
    FILE *f = profile_file(tmp, 1);
    if (!f)
        return;
    uint32_t sum = checksum(&a->p);
    bool ok =
        fwrite("SF2 ", 1, 4, f) == 4 && fwrite(&a->p, sizeof a->p, 1, f) == 1 && fwrite(&sum, 4, 1, f) == 1;
    if (fclose(f) == 0 && ok && replace_file(tmp, path) == 0)
        a->save_error = false;
}
