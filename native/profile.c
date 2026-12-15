#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "platform.h"
#include <errno.h>
#include <stddef.h>
#include <string.h>

// SF2 through SF14 use a fixed sequence of little endian 32-bit words. Both supported targets are x86-64.
_Static_assert(sizeof(int) == 4 && sizeof(Wing) == 24 && SDL_BYTEORDER == SDL_LIL_ENDIAN,
               "unsupported profile ABI");
static uint32_t checksum(const Profile *p, size_t size) {
    const unsigned char *bytes = (const unsigned char *)p;
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ bytes[i]) * 16777619u;
    return hash;
}
static void clamp_layout(Profile *p) {
    for (size_t i = 0; i < SDL_arraysize(p->hud_x); ++i) {
        p->hud_x[i] = SDL_clamp(p->hud_x[i], -1450, 1450);
        p->hud_y[i] = SDL_clamp(p->hud_y[i], -850, 850);
        p->hud_yaw[i] = SDL_clamp(p->hud_yaw[i], -30, 30);
        p->hud_pitch[i] = SDL_clamp(p->hud_pitch[i], -30, 30);
        p->hud_roll[i] = SDL_clamp(p->hud_roll[i], -30, 30);
        p->hud_orbit[i] = SDL_clamp(p->hud_orbit[i], -180, 180);
    }
}
static bool valid(const Profile *p) {
    if ((unsigned)p->deck_hidden > 1 || (unsigned)p->deck_left > 1)
        return false;
    // Port IDs are one-based on an active waybill. Only the pair (0, 0) means no parcel.
    if ((unsigned)p->parcel_from > 3 || (unsigned)p->parcel_to > 3 ||
        ((p->parcel_from == 0) != (p->parcel_to == 0)) || (p->parcel_from && p->parcel_from == p->parcel_to) ||
        (unsigned)p->deliveries > 9999)
        return false;
    for (int i = 0; i < 3; ++i)
        if ((unsigned)p->race_best[i] > 1000000 || (unsigned)p->port_tier[i] > 3 || (unsigned)p->survey[i] > 4)
            return false;
    if ((unsigned)p->furniture > 0x3fffffffu || (unsigned)p->annex > 1 || (p->annex && p->estate < 2) ||
        (unsigned)p->prizes > 99 || (unsigned)p->spares > 999)
        return false;
    for (size_t i = 0; i < SDL_arraysize(p->parts); ++i)
        for (size_t j = 0; j < SDL_arraysize(p->parts[i]); ++j)
            if ((unsigned)p->parts[i][j] > (p->refit[i] == 3 ? 3u : 2u))
                return false;
    for (size_t i = 0; i < SDL_arraysize(p->refit); ++i)
        if ((unsigned)p->refit[i] > 3 || (p->refit[i] && !(p->owned & (1 << i))))
            return false;
    for (int i = 0; i < 3; i++)
        if ((unsigned)p->stock[i] > 9 || (unsigned)p->experience[i] > 999)
            return false;
    for (size_t i = 0; i < SDL_arraysize(p->module); ++i)
        if ((unsigned)p->module[i] > 3)
            return false;
    if ((unsigned)p->structures > 1 || (unsigned)p->wrist_mission > 1)
        return false;
    if ((unsigned)p->realistic > 1 || (unsigned)p->detailed > 2 || (unsigned)p->fov > 6 ||
        (unsigned)p->adaptive > 1 || (unsigned)p->preload > 3)
        return false;
    if ((unsigned)p->chapter > 5)
        return false;
    if ((unsigned)p->drive > 2 || (unsigned)p->route > 1)
        return false;
    if ((unsigned)p->estate > 3 || (unsigned)p->staff > 7 || (unsigned)p->claims > 999999)
        return false;
    static const int staff_bit[] = {1, 4, 2};
    for (size_t i = 0; i < SDL_arraysize(p->seat); ++i) {
        int role = p->seat[i];
        if ((unsigned)role > 3 || (role == 3 && i == 0) || (role == 2 && !(p->staff & staff_bit[i])))
            return false;
    }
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
                 .stock = {2, 2, 2},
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
                      : (ok && !memcmp(magic, "SF5 ", 4)) ? offsetof(Profile, seat)
                      : (ok && !memcmp(magic, "SF6 ", 4)) ? offsetof(Profile, wrist_mission)
                      : (ok && !memcmp(magic, "SF7 ", 4)) ? offsetof(Profile, module)
                      : (ok && !memcmp(magic, "SF8 ", 4)) ? offsetof(Profile, stock)
                      : (ok && !memcmp(magic, "SF9 ", 4)) ? offsetof(Profile, refit)
                      : (ok && !memcmp(magic, "SF10", 4)) ? offsetof(Profile, hud_yaw)
                      : (ok && !memcmp(magic, "SF11", 4)) ? offsetof(Profile, furniture)
                      : (ok && !memcmp(magic, "SF12", 4)) ? offsetof(Profile, parcel_from)
                      : (ok && !memcmp(magic, "SF13", 4)) ? offsetof(Profile, survey)
                                                          : sizeof p;
        if (ok && size == sizeof p)
            ok = !memcmp(magic, "SF14", 4);
        else if (ok && size == offsetof(Profile, refit)) {
            // Early SF9 builds omitted HUD offsets. Select the exact prefix
            // before checking its checksum.
            ok = fseek(f, 0, SEEK_END) == 0;
            if (ok && ftell(f) == (long)(sizeof magic + offsetof(Profile, hud_x) + sizeof sum))
                size = offsetof(Profile, hud_x);
            ok = ok && fseek(f, sizeof magic, SEEK_SET) == 0;
        }
        ok = ok && fread(&p, size, 1, f) == 1 && fread(&sum, 4, 1, f) == 1 &&
             checksum(&p, size) == sum && fgetc(f) == EOF && !ferror(f);
    }
    fclose(f);
    if (ok && valid(&p)) {
        clamp_layout(&p);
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
    clamp_layout(&a->p);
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
        fwrite("SF14", 1, 4, f) == 4 && fwrite(&a->p, sizeof a->p, 1, f) == 1 && fwrite(&sum, 4, 1, f) == 1;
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

// Earlier saves are exact prefixes. Build a fixture using the old checksum
// boundary and verify that loading it retains the entire prefix.
static bool load_fixture(App *a, const char *path, const char *magic, size_t n) {
    Profile saved = a->p;
    uint32_t sum = checksum(&saved, n);
    FILE *f = profile_file(path, 1);
    if (!f)
        return false;
    bool ok = fwrite(magic, 1, 4, f) == 4 && fwrite(&saved, n, 1, f) == 1 && fwrite(&sum, 4, 1, f) == 1;
    if (fclose(f) || !ok)
        return false;
    load_profile(a);
    return !a->save_error && !memcmp(&saved, &a->p, n);
}

bool legacy_profile_test(App *a, const char *path) {
    if (!a->preview || !a->dir)
        return false;
    // Exercise the SF8 extension before loading the SF7 prefix.
    for (size_t i = 0; i < SDL_arraysize(a->p.module); ++i) {
        a->p.module[i] = 4;
        if (valid(&a->p))
            return false;
        a->p.module[i] = 3;
    }
    a->p.refit[0] = 4;
    if (valid(&a->p))
        return false;
    a->p.refit[0] = 3;
    for (size_t i = 0; i < SDL_arraysize(a->p.parts); ++i)
        for (size_t j = 0; j < SDL_arraysize(a->p.parts[i]); ++j) {
            a->p.parts[i][j] = j == 1 ? -1 : 4;
            if (valid(&a->p))
                return false;
            a->p.parts[i][j] = 1 + (i + j) % 2;
        }
    a->p.parts[0][0] = 3;
    a->p.refit[0] = 2;
    if (valid(&a->p))
        return false;
    a->p.refit[0] = 3;
    a->p.hud_x[0] = -1500;
    a->p.hud_x[1] = 1500;
    a->p.hud_x[2] = -125;
    a->p.hud_y[0] = 900;
    a->p.hud_y[1] = -900;
    a->p.hud_y[2] = 47;
    for (int i = 0; i < 3; ++i) {
        a->p.hud_yaw[i] = (int[]){-75, 9, 31}[i];
        a->p.hud_pitch[i] = (int[]){4, 40, -90}[i];
        a->p.hud_roll[i] = (int[]){70, -31, -17}[i];
        a->p.hud_orbit[i] = (int[]){-185, 216, 130}[i];
    }
    a->p.stock[2] = 8;
    a->p.experience[1] = 35;
    a->p.wrist_mission = 1;
    a->p.staff |= 4;
    a->p.seat[0] = 1;
    a->p.seat[1] = 2;
    a->p.seat[2] = 3;
    a->p.detailed = 3;
    if (valid(&a->p))
        return false;
    a->p.detailed = 2;
    a->p.estate = 3;
    a->p.furniture = 0x3fffffff;
    a->p.annex = 1;
    a->p.prizes = 99;
    a->p.spares = 999;
    for (int from = -1; from <= 4; ++from)
        for (int to = -1; to <= 4; ++to) {
            a->p.parcel_from = from;
            a->p.parcel_to = to;
            bool route = from >= 1 && from <= 3 && to >= 1 && to <= 3 && from != to;
            if (valid(&a->p) != (route || (!from && !to)))
                return false;
        }
    a->p.parcel_from = 1;
    a->p.parcel_to = 3;
    a->p.deliveries = 10000;
    if (valid(&a->p))
        return false;
    a->p.deliveries = 9999;
    for (int i = 0; i < 3; ++i) {
        a->p.race_best[i] = 1000001;
        if (valid(&a->p))
            return false;
        a->p.race_best[i] = 1000000 - i;
        a->p.port_tier[i] = 4;
        if (valid(&a->p))
            return false;
        a->p.port_tier[i] = 3 - i;
        for (int n = -1; n <= 5; ++n) {
            a->p.survey[i] = n;
            if (valid(&a->p) != (n >= 0 && n <= 4))
                return false;
        }
        a->p.survey[i] = 4 - i;
    }
    for (int n = -1; n <= 2; ++n) {
        a->p.deck_hidden = n;
        if (valid(&a->p) != (n == 0 || n == 1))
            return false;
    }
    a->p.deck_hidden = 1;
    a->p.deck_left = 1;
    Profile saved = a->p;
    saved.hud_x[0] = -1450;
    saved.hud_x[1] = 1450;
    saved.hud_y[0] = 850;
    saved.hud_y[1] = -850;
    saved.hud_yaw[0] = saved.hud_pitch[2] = saved.hud_roll[1] = -30;
    saved.hud_yaw[2] = saved.hud_pitch[1] = saved.hud_roll[0] = 30;
    saved.hud_orbit[0] = -180;
    saved.hud_orbit[1] = 180;
    save_profile(a);
    if (a->save_error)
        return false;
    load_profile(a);
    if (a->save_error || memcmp(&saved, &a->p, sizeof saved))
        return false;
    if (!load_fixture(a, path, "SF13", offsetof(Profile, survey)) || a->p.deck_hidden || a->p.deck_left)
        return false;
    for (int i = 0; i < 3; ++i)
        if (a->p.survey[i])
            return false;
    a->p = saved;
    if (!load_fixture(a, path, "SF12", offsetof(Profile, parcel_from)) ||
        a->p.parcel_from || a->p.parcel_to || a->p.deliveries)
        return false;
    for (int i = 0; i < 3; ++i)
        if (a->p.race_best[i] || a->p.port_tier[i])
            return false;
    a->p = saved;
    if (!load_fixture(a, path, "SF11", offsetof(Profile, furniture)) || a->p.furniture || a->p.annex ||
        a->p.prizes || a->p.spares || memcmp(&saved, &a->p, offsetof(Profile, furniture)))
        return false;
    a->p = saved;
    a->p.detailed = saved.detailed = 1;
    if (!load_fixture(a, path, "SF10", offsetof(Profile, hud_yaw)))
        return false;
    for (int i = 0; i < 3; ++i)
        if (a->p.hud_yaw[i] || a->p.hud_pitch[i] || a->p.hud_roll[i] || a->p.hud_orbit[i])
            return false;
    a->p = saved;
    const int empty[5][3] = {{0}};
    if (!load_fixture(a, path, "SF9 ", offsetof(Profile, refit)) || a->p.refit[0] ||
        memcmp(a->p.parts, empty, sizeof empty))
        return false;
    a->p = saved;
    if (!load_fixture(a, path, "SF9 ", offsetof(Profile, hud_x)) || a->p.refit[0])
        return false;
    for (int i = 0; i < 3; ++i)
        if (a->p.hud_x[i] || a->p.hud_y[i])
            return false;
    a->p = saved;
    if (!load_fixture(a, path, "SF8 ", offsetof(Profile, stock)))
        return false;
    for (int i = 0; i < 3; ++i)
        if (a->p.stock[i] != 2 || a->p.experience[i] || a->p.hud_x[i] || a->p.hud_y[i])
            return false;
    if (!load_fixture(a, path, "SF7 ", offsetof(Profile, module)))
        return false;
    for (size_t i = 0; i < SDL_arraysize(a->p.module); ++i)
        if (a->p.module[i] != 0)
            return false;
    if (!load_fixture(a, path, "SF6 ", offsetof(Profile, wrist_mission)) || a->p.wrist_mission)
        return false;
    if (!load_fixture(a, path, "SF5 ", offsetof(Profile, seat)) || a->p.seat[0] || a->p.seat[1] ||
        a->p.seat[2])
        return false;
    a->p.view = 2;
    if (!load_fixture(a, path, "SF4 ", offsetof(Profile, realistic)) || a->p.realistic || !a->p.detailed ||
        !a->p.structures || a->p.fov != 3 || !a->p.adaptive || a->p.preload != 1)
        return false;
    return load_fixture(a, path, "SF3 ", offsetof(Profile, estate)) && !a->p.estate && !a->p.staff &&
           !a->p.claims && !a->p.drive && !a->p.route && !a->p.chapter;
}
