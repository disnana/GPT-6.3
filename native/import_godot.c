#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "platform.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

// Accept the data-only subset emitted by Starfall's ConfigFile. No Variant
// evaluation. Parse into a copy and commit only after all cross-checks pass.
static void spaces(const char **s) {
    while (**s == ' ' || **s == '\t' || **s == '\r' || **s == '\n')
        (*s)++;
}
static bool take(const char **s, char c) {
    spaces(s);
    if (**s != c)
        return false;
    (*s)++;
    return true;
}
static bool token(const char **s, char out[40]) {
    spaces(s);
    bool quoted = **s == '"';
    if (quoted)
        (*s)++;
    int n = 0;
    while (**s && (quoted ? **s != '"' : !strchr(" \t\r\n=]:,}", **s))) {
        if (n >= 39 || **s < 32)
            return false;
        out[n++] = *(*s)++;
    }
    if (quoted) {
        if (**s != '"')
            return false;
        (*s)++;
    }
    out[n] = 0;
    return n != 0;
}
static int index_of(const char *key, const char *const *names, int count) {
    for (int i = 0; i < count; i++)
        if (!strcmp(key, names[i]))
            return i;
    return -1;
}
#define FIND(k, a) index_of(k, a, (int)(sizeof(a) / sizeof(*(a))))
static bool number(const char *v, int max, int *out) {
    int n = 0;
    if (!*v)
        return false;
    for (; *v; v++) {
        int d = *v - '0';
        if (d < 0 || d > 9 || n > max / 10 || (n == max / 10 && d > max % 10))
            return false;
        n = n * 10 + d;
    }
    *out = n;
    return true;
}
static bool boolean(const char *v, int *out) {
    if (strcmp(v, "true") && strcmp(v, "false"))
        return false;
    *out = !strcmp(v, "true");
    return true;
}
static bool wings(const char **s, Profile *p) {
    static const char *const names[] = {"frame", "chip", "part", "active", "chips", "parts"};
    if (!take(s, '['))
        return false;
    p->count = 0;
    do {
        if (p->count == 120 || !take(s, '{'))
            return false;
        Wing w = {0};
        int *fields[] = {&w.model, &w.chip, &w.part, &w.active, &w.chips, &w.parts};
        int mask = 0;
        do {
            char key[40], val[40];
            if (!token(s, key) || !take(s, ':') || !token(s, val))
                return false;
            int i = FIND(key, names);
            if (i < 0 || (mask & (1 << i)))
                return false;
            mask |= 1 << i;
            if (i == 3) {
                if (!boolean(val, &w.active))
                    return false;
            } else if (!number(val, (int[]){4, 4, 3, 1, 31, 15}[i], fields[i]))
                return false;
        } while (take(s, ','));
        if (!take(s, '}') || mask != 63 || !(w.chips & 1) || !(w.parts & 1) || !(w.chips & (1 << w.chip)) ||
            !(w.parts & (1 << w.part)))
            return false;
        p->wing[p->count++] = w;
    } while (take(s, ','));
    return take(s, ']') && p->count >= 2;
}

enum { FLEET, HUNT, CONTRACTS, CAREER, GEAR, CLEARS, RECORDS, EXCHANGE, SETTINGS, MOBILE, GAME };
static const char *const groups[] = {"fleet",   "hunt",     "contracts", "career",          "gear", "clears",
                                     "records", "exchange", "settings",  "settings_mobile", "game"};
static const char *const levels[] = {"CADET", "PILOT", "VETERAN", "ACE", "ECLIPSE"};
static const char *const keys[][10] = {
    [FLEET] = {"owned", "frame", "wing"},
    [CONTRACTS] = {"active", "1", "2", "3", "4", "5"},
    [CAREER] = {"rep", "carrier", "credits", "difficulty"},
    [GEAR] = {"FLUX ARRAY", "HEAT SINK", "AEGIS", "VECTOR DRIVE", "WING LINK", "SERAPH CORE", "generator"},
    [EXCHANGE] = {"port", "shipments"},
    [SETTINGS] = {"scale", "aa", "glow", "vsync", "fps", "master", "music", "effects", "motion"},
    [GAME] = {"best", "sense", "language", "view", "radar", "links"}};

static bool setting(Profile *p, int id, const char *v, bool mobile) {
    int n;
    if (!number(v, (int[]){100, 3, 150, 1, 8, 100, 100, 100, 100}[id], &n))
        return false;
    if ((id == 0 && (n < 50 || n % 5)) || (id == 2 && n % 25) || (id >= 5 && n % 5))
        return false;
    if (mobile)
        return true;
    switch (id) {
    case 0:
        break; // Native renderer has no separate 3D resolution scale.
    case 1:
        p->aa = (int[]){0, 1, 1, 2}[n];
        break;
    case 2:
        p->glow = n / 25;
        break;
    case 3:
        p->vsync = n;
        break;
    case 4:
        p->limit = (int[]){3, 4, 0, 5, 6, 1, 7, 8, 2}[n];
        break;
    default:
        *(int *[]){&p->volume, &p->music, &p->effects, &p->motion}[id - 5] = (n + 5) / 10;
    }
    return true;
}
static bool apply(Profile *p, int section, int id, const char *v) {
    int n;
    switch (section) {
    case FLEET:
        return id == 0 ? number(v, 31, &p->owned) : number(v, 4, &p->model);
    case HUNT:
        return number(v, 7, &p->trophies[id]);
    case CLEARS:
        return number(v, 7, &p->medals[id]);
    case RECORDS:
        return number(v, INT_MAX, &p->records[id]);
    case CONTRACTS:
        return id ? number(v, 999999, &p->fulfilled[id]) : number(v, 5, &p->deal);
    case CAREER:
        if (id == 1)
            return boolean(v, &p->carrier);
        return number(v, id == 3 ? 4 : 9999999, (int *[]){&p->rep, NULL, &p->credits, &p->level}[id]);
    case GEAR:
        return number(v, id == 5 ? 1 : 3, id == 6 ? &p->reactor : &p->gear[id]);
    case EXCHANGE:
        return id ? number(v, 9999999, &p->trips) : number(v, 2, &p->port);
    case SETTINGS:
    case MOBILE:
        return setting(p, id, v, section == MOBILE);
    case GAME:
        switch (id) {
        case 0:
            return number(v, INT_MAX, &n);
        case 1: {
            if (v[0] < '0' || v[0] > '3' || (v[1] && v[1] != '.'))
                return false;
            double value = v[0] - '0', place = .1;
            if (v[1]) {
                if (!v[2])
                    return false;
                for (int j = 2; v[j]; j++) {
                    if (v[j] < '0' || v[j] > '9')
                        return false;
                    value += (v[j] - '0') * place;
                    place *= .1;
                }
            }
            if (value < .19999 || value > 3.00001)
                return false;
            p->sensitivity = SDL_clamp((int)(value * 5 + .5), 1, 10);
            return true;
        }
        case 2:
            p->language = !strcmp(v, "en");
            return p->language || !strcmp(v, "ja");
        case 3:
            return number(v, 2, &p->view);
        case 4:
            if (!number(v, 3, &n))
                return false;
            p->range = (int[]){1, 2, 0, 3}[n];
            return true;
        case 5:
            return number(v, 15, &p->mask) && p->mask > 0;
        }
    }
    return false;
}

static bool parse(Profile *p, const char *s) {
    int section = -1, seen = 0, fields[GAME + 1] = {0};
    for (;;) {
        spaces(&s);
        if (!*s)
            break;
        char key[40], value[40];
        if (take(&s, '[')) {
            if (!token(&s, key) || !take(&s, ']'))
                return false;
            section = FIND(key, groups);
            if (section < 0 || (seen & (1 << section)))
                return false;
            seen |= 1 << section;
        } else {
            if (section < 0 || !token(&s, key) || !take(&s, '='))
                return false;
            int id = -1;
            if (section == HUNT || section == CLEARS || section == RECORDS)
                id = FIND(key, levels);
            else {
                const char *const *names = keys[section == MOBILE ? SETTINGS : section];
                for (int i = 0; names[i]; i++)
                    if (!strcmp(key, names[i])) {
                        id = i;
                        break;
                    }
            }
            if (id < 0 || (fields[section] & (1 << id)))
                return false;
            fields[section] |= 1 << id;
            if (section == FLEET && id == 2) {
                if (!wings(&s, p))
                    return false;
            } else if (!token(&s, value) || !apply(p, section, id, value))
                return false;
        }
        while (*s == ' ' || *s == '\t' || *s == '\r')
            s++;
        if (*s && *s != '\n')
            return false;
    }
    if ((fields[CAREER] & 12) != 12 || ((seen & (1 << FLEET)) && fields[FLEET] != 7))
        return false;
    return (p->owned & 1) && (p->owned & (1 << p->model)) && (p->deal != 4 || p->rep >= 260) &&
           (p->deal != 5 || p->rep >= 950);
}
static bool import_stream(Profile *p, FILE *f) {
    char *buf = malloc(65537);
    if (!buf)
        return false;
    size_t n = fread(buf, 1, 65537, f);
    bool ok = n > 0 && n <= 65536 && feof(f) && !ferror(f) && !memchr(buf, 0, n);
    if (ok) {
        buf[n] = 0;
        Profile next = *p;
        ok = parse(&next, buf);
        if (ok)
            *p = next;
    }
    free(buf);
    return ok;
}
bool read_godot(Profile *p, const char *filename) {
    if (!p || !filename)
        return false;
    FILE *f = profile_file(filename, 0);
    if (!f)
        return false;
    bool ok = import_stream(p, f);
    fclose(f);
    return ok;
}
static bool check(Profile *p, const char *sample, bool expected) {
    FILE *f = tmpfile();
    if (!f)
        return false;
    Profile before = *p;
    bool ok = fputs(sample, f) >= 0 && fseek(f, 0, SEEK_SET) == 0 && import_stream(p, f) == expected;
    fclose(f);
    return ok && (expected || memcmp(&before, p, sizeof before) == 0);
}
int import_test(void) {
    Profile p = {.owned = 1, .mask = 15, .sensitivity = 5};
    const char *sample =
        "[fleet]\nowned=5\nframe=2\nwing=[{\n\"frame\":2,\"chip\":3,\"active\":true,\"chips\":9,\"part\":0,"
        "\"parts\":1\n}, {\n\"active\":false,\"frame\":0,\"chip\":0,\"chips\":1,\"part\":1,\"parts\":3\n}]\n"
        "[career]\r\ncredits=1801\r\ndifficulty=2\ncarrier=true\nrep=300\n[contracts]\nactive=4\n1=13\n["
        "clears]\nACE=7\n[gear]\n\"FLUX ARRAY\"=2\ngenerator=3\n"
        "[settings]\nfps=4\nmaster=75\n[game]\nsense=1.2\nlanguage=\"en\"\nradar=0\n";
    if (!check(&p, sample, true) || p.count != 2 || p.model != 2 || p.wing[0].chip != 3 || p.wing[1].active ||
        p.credits != 1801 || p.gear[0] != 2 || p.reactor != 3 || p.medals[3] != 7 || p.deal != 4 ||
        p.fulfilled[1] != 13 || p.limit != 6 || p.volume != 8 || p.language != 1 || p.sensitivity != 6 ||
        p.range != 1)
        return 1;
    return !check(&p, "[career]\ncredits=88\ndifficulty=1\n[fleet]\nowned=1\nframe=0\nwing=[{", false) ||
           !check(&p, "[career]\ncredits=999999999999999999\ndifficulty=0", false) ||
           !check(&p, "[career]\ncredits=5\ndifficulty=2\ncredits=6", false) ||
           !check(&p, "[career]\ncredits=1\ndifficulty=5", false) || !check(&p, "[game]\nview=2", false);
}
