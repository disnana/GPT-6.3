#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "platform.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

// SF2/SF3/SF4/SF5 use a fixed sequence of little endian 32-bit words. Both supported targets are x86-64.
_Static_assert(sizeof(int) == 4 && sizeof(Wing) == 24 && SDL_BYTEORDER == SDL_LIL_ENDIAN,
               "unsupported profile ABI");
static uint32_t checksum(const Profile *p, size_t size) {
    const unsigned char *bytes = (const unsigned char *)p;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
static bool valid(const Profile *p) {
    if ((unsigned)p->structures > 1)
        return false;
    if ((unsigned)p->realistic > 1 || (unsigned)p->detailed > 1 || (unsigned)p->fov > 6 ||
        (unsigned)p->adaptive > 1 || (unsigned)p->preload > 3)
        return false;
    if ((unsigned)p->chapter > 5)
        return false;
    if ((unsigned)p->drive > 2 || (unsigned)p->route > 1)
        return false;
    if ((unsigned)p->estate > 3 || (unsigned)p->staff > 7 || (unsigned)p->claims > 999999)
        return false;
    if (p->count < 0 || p->count > 120 || p->owned < 1 || p->owned > 31 || !(p->owned & 1) || p->model < 0 ||
        p->model > 4 || !(p->owned & (1 << p->model)))
        return false;
    if ((unsigned)p->level > 4 || (unsigned)p->deal > 5 || (unsigned)p->reactor > 3 ||
        (unsigned)p->carrier > 1 || (unsigned)p->freight > 99 || (unsigned)p->port > 2 ||
        (unsigned)p->destination > 2 || p->mask < 1 || p->mask > 15 || (unsigned)p->volume > 10 ||
        (unsigned)p->view > 3 || (unsigned)p->range > 3 || p->sensitivity < 1 || p->sensitivity > 10 ||
        (unsigned)p->limit > 8 || (unsigned)p->missions > 999999 || (unsigned)p->credits > 9999999 ||
        (unsigned)p->rep > 9999999 || (unsigned)p->trips > 9999999 || (unsigned)p->linked > 1)
        return false;
    if ((unsigned)p->music > 10 || (unsigned)p->effects > 10 || (unsigned)p->vsync > 1 ||
        (unsigned)p->aa > 2 || (unsigned)p->quality > 2 || (unsigned)p->glow > 6 ||
        (unsigned)p->motion > 10 || (unsigned)p->language > 1)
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
static void defaults(App *a) {
    Profile p = {.owned = 1,
                 .volume = 6,
                 .range = 1,
                 .sensitivity = 5,
                 .limit = 1,
                 .level = 1,
                 .count = 2,
                 .mask = 15,
                 .music = 8,
                 .effects = 10,
                 .quality = 2,
                 .aa = 2,
                 .glow = 4,
                 .motion = 5,
                 .fov = 3,
                 .detailed = 1,
                 .adaptive = 1,
                 .preload = 1,
                 .structures = 1};
    for (int i = 0; i < 2; i++)
        p.wing[i] = (Wing){.active = 1, .chips = 1, .parts = 1};
    a->p = p;
}

void load_profile(App *a) {
    defaults(a);
    Profile p = a->p;
    if (a->preview && !a->dir)
        return;
    if (!a->preview)
        a->dir = SDL_GetPrefPath("Starfall", "Native");
    char path[4096];
    if (!a->dir || snprintf(path, sizeof path, "%spilot-rework.dat", a->dir) >= (int)sizeof path)
        goto failed;
    FILE *f = profile_file(path, 0);
    if (!f && errno == ENOENT && !a->preview) {
        // Only read the stable pilot. Rework never writes to its file.
        snprintf(path, sizeof path, "%spilot.dat", a->dir);
        f = profile_file(path, 0);
    }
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
        size_t size = (ok && !memcmp(magic, "SF2 ", 4))   ? offsetof(Profile, music)
                      : (ok && !memcmp(magic, "SF3 ", 4)) ? offsetof(Profile, estate)
                      : (ok && !memcmp(magic, "SF4 ", 4)) ? offsetof(Profile, realistic)
                                                          : sizeof p;
        ok = ok && (size < sizeof p || !memcmp(magic, "SF5 ", 4)) && fread(&p, size, 1, f) == 1 &&
             fread(&sum, 4, 1, f) == 1 && checksum(&p, size) == sum && fgetc(f) == EOF;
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
    snprintf(path, sizeof path, "%spilot-rework.dat", a->dir);
    snprintf(tmp, sizeof tmp, "%spilot-rework.tmp", a->dir);
    FILE *f = profile_file(tmp, 1);
    if (!f)
        return;
    uint32_t sum = checksum(&a->p, sizeof a->p);
    bool ok =
        fwrite("SF5 ", 1, 4, f) == 4 && fwrite(&a->p, sizeof a->p, 1, f) == 1 && fwrite(&sum, 4, 1, f) == 1;
    if (fclose(f) == 0 && ok && replace_file(tmp, path) == 0)
        a->save_error = false;
}

int import_profile(const char *filename) {
    App a = {0};
    defaults(&a);
    a.dir = SDL_GetPrefPath("Starfall", "Native");
    if (!a.dir || a.save_error) {
        fprintf(stderr, "Profile folder unavailable or profile invalid.\n");
        return 1;
    }
    char path[4096];
    snprintf(path, sizeof path, "%spilot-rework.dat", a.dir);
    FILE *existing = profile_file(path, 0);
    int result = 1;
    if (existing || errno != ENOENT) {
        if (existing)
            fclose(existing);
        fprintf(stderr, "An existing profile cannot be replaced by import.\n");
    } else if (!read_godot(&a.p, filename) || !valid(&a.p)) {
        fprintf(stderr, "Cannot read this Starfall pilot.cfg.\n");
    } else {
        save_profile(&a);
        result = a.save_error;
        if (!result)
            printf("Imported %d CR, %d pilots, %d REP\n", a.p.credits, a.p.count, a.p.rep);
    }
    SDL_free(a.dir);
    return result;
}

bool legacy_profile_test(App *a, const char *path) {
    if (!a->preview || !a->dir)
        return false;
    Profile stable = a->p;
    stable.view = 2;
    size_t n = offsetof(Profile, realistic);
    uint32_t check = checksum(&stable, n);
    FILE *out = profile_file(path, 1);
    if (!out)
        return false;
    bool wrote =
        fwrite("SF4 ", 1, 4, out) == 4 && fwrite(&stable, n, 1, out) == 1 && fwrite(&check, 4, 1, out) == 1;
    if (fclose(out) || !wrote)
        return false;
    load_profile(a);
    if (a->save_error || memcmp(&stable, &a->p, n) || a->p.realistic || !a->p.detailed || !a->p.structures ||
        a->p.fov != 3 || !a->p.adaptive || a->p.preload != 1)
        return false;
    n = offsetof(Profile, estate);
    uint32_t sum = checksum(&a->p, n);
    Profile saved = a->p;
    FILE *f = profile_file(path, 1);
    if (!f)
        return false;
    bool ok = fwrite("SF3 ", 1, 4, f) == 4 && fwrite(&saved, n, 1, f) == 1 && fwrite(&sum, 4, 1, f) == 1;
    if (fclose(f) || !ok)
        return false;
    load_profile(a);
    return !a->save_error && !memcmp(&saved, &a->p, n) && !a->p.estate && !a->p.staff && !a->p.claims &&
           !a->p.drive && !a->p.route && !a->p.chapter;
}
