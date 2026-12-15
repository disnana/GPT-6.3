#include "interior.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NEAR_PLANE .05f
typedef struct {
    Vec pos;
    Color color;
    char label[128];
} Sign;

// Procedural fixtures are emitted in local groups. Keep their order stable so
// flush panels and overlays composite identically on cache hits and misses.
enum { CHUNK_SIZE = 16, MAX_CHUNKS = 256 };
typedef struct {
    Vec pos, half;
    Color color;
} Block;
typedef struct {
    Block blocks[CHUNK_SIZE];
    int n;
    Vec center, half;
    float idle;
    bool touched;
} Chunk;
typedef struct {
    Chunk *chunks[MAX_CHUNKS];
    int high;
    Sign signs[64];
    int count;
} Room;
static Room rooms[3];

// Like the vertex batch, the room projection is valid for one draw at a time.
// Axes are world unit vectors rotated into camera coordinates.
static struct {
    Vec eye, axis[3];
    float focal;
    bool adjacent, dock;
    Room *room;
    Chunk staging;
    int next;
    float margin, cutoff, expiry, sill;
} camera;

void room_stream_tick(float dt) {
    for (unsigned r = 0; r < SDL_arraysize(rooms); ++r) {
        Room *room = &rooms[r];
        for (int i = 0; i < room->high; ++i) {
            Chunk *c = room->chunks[i];
            if (!c)
                continue;
            c->idle = c->touched ? 0 : c->idle + fmaxf(dt, 0);
            c->touched = false;
            if (c->idle >= camera.expiry) {
                free(c);
                room->chunks[i] = NULL;
            }
        }
        while (room->high && !room->chunks[room->high - 1])
            --room->high;
    }
}
void room_stream_close(void) {
    for (unsigned r = 0; r < SDL_arraysize(rooms); ++r)
        for (int i = 0; i < rooms[r].high; ++i)
            free(rooms[r].chunks[i]);
    memset(rooms, 0, sizeof rooms);
}

void room_begin(const App *a, bool adjacent) {
    camera.eye = (Vec){a->walk.x, 1.62f + a->walk.bob, a->walk.z};
    camera.adjacent = adjacent;
    camera.dock = false;
    camera.room = &rooms[a->walk.yard ? 2 : !!a->walk.station];
    camera.sill = a->walk.station ? -10.9f : -5.f - deck_extension(a->p.model);
    camera.room->count = 0;
    camera.next = camera.staging.n = 0;
    int level = SDL_clamp(a->p.preload, 0, 3);
    camera.margin = (float[]){0, .8f, 3.f, 12.f}[level];
    camera.cutoff = (float[]){.8f, .5f, .25f, 0}[level];
    camera.expiry = (float[]){1, 2, 3, 4}[level];
    camera.focal = a->g.focal > 0 ? a->g.focal : 730.f;
    float yaw = a->walk.yaw;
    if (adjacent) {
        camera.eye.x = -camera.eye.x;
        camera.eye.z = -15.9f - deck_extension(a->p.model) - camera.eye.z;
        yaw += 3.14159265f;
    }
    float c = cosf(yaw), s = sinf(yaw), p = cosf(a->walk.pitch), q = sinf(a->walk.pitch);
    camera.axis[0] = (Vec){c, -s * q, s * p};
    camera.axis[1] = (Vec){0, p, q};
    camera.axis[2] = (Vec){-s, -c * q, c * p};
}

static Vec offset(Vec origin, Vec axis, float scale) {
    return (Vec){origin.x + axis.x * scale, origin.y + axis.y * scale, origin.z + axis.z * scale};
}
void room_begin_space(const App *a) {
    room_begin(a, false);
    camera.room = &rooms[2];
    camera.room->count = 0;
    const Game *g = &a->g;
    camera.eye = g->pos;
    float c = cosf(g->yaw), s = sinf(g->yaw), p = cosf(g->pitch), q = sinf(g->pitch);
    camera.axis[0] = (Vec){c, -s * q, s * p};
    camera.axis[1] = (Vec){0, p, q};
    camera.axis[2] = (Vec){-s, -c * q, c * p};
    c = cosf(g->bank);
    s = sinf(g->bank);
    for (int i = 0; i < 3; i++) {
        Vec t = camera.axis[i];
        camera.axis[i] = (Vec){c * t.x + s * t.y, -s * t.x + c * t.y, t.z};
    }
}
DockFrame dock_frame;
void room_dock(Mount m) {
    camera.dock = true;
    Vec axes[] = {m.right, m.up, m.forward}, eye = offset(camera.eye, m.center, -1);
    for (int i = 0; i < 3; ++i) {
        Vec u = axes[i];
        Vec q = offset(offset(offset((Vec){0}, camera.axis[0], u.x), camera.axis[1], u.y), camera.axis[2], u.z);
        float *row = &dock_frame.row[i * 4];
        row[0] = q.x;
        row[1] = q.y;
        row[2] = q.z;
        row[3] = eye.x*u.x + eye.y*u.y + eye.z*u.z;
    }
}
static Vec local(float x, float y, float z) {
    Vec p = {0};
    p = offset(p, camera.axis[0], x - camera.eye.x);
    p = offset(p, camera.axis[1], y - camera.eye.y);
    return offset(p, camera.axis[2], z - camera.eye.z);
}

static void face(const Vec *corners, int first, int u, int v, Vec normal, Color tint) {
    // Clip in camera space before dividing. A convex quad produces at most
    // five vertices; suppress panel seams on the new clipped perimeter.
    int ids[] = {first, first | u, first | u | v, first | v};
    Vec poly[6], prev = corners[ids[3]];
    int n = 0;
    bool clipped = false;
    for (int i = 0; i < 4; i++) {
        Vec cur = corners[ids[i]];
        if ((cur.z >= NEAR_PLANE) != (prev.z >= NEAR_PLANE)) {
            float t = (NEAR_PLANE - prev.z) / (cur.z - prev.z);
            poly[n++] = (Vec){prev.x + t * (cur.x - prev.x), prev.y + t * (cur.y - prev.y), NEAR_PLANE};
            clipped = true;
        }
        if (cur.z >= NEAR_PLANE)
            poly[n++] = cur;
        prev = cur;
    }
    if (n < 3 || used > MAX_VERTS - 3 * (n - 2))
        return;
    // Reserve alpha 253 for dock solids. 254 is the existing emissive flag.
    if (camera.dock && (tint & 255) == 255)
        tint -= 2;
    unsigned nx = (unsigned)lroundf((normal.x * .5f + .5f) * 1023.f);
    unsigned ny = (unsigned)lroundf((normal.y * .5f + .5f) * 1023.f);
    Vertex vertices[6];
    unsigned outside = 15;
    for (int i = 0; i < n; i++) {
        float k = camera.focal / poly[i].z;
        float x = 800 + poly[i].x * k, y = 450 - poly[i].y * k;
        outside &= (x < 0 ? 1u : x > 1600 ? 2u : 0u) | (y < 0 ? 4u : y > 900 ? 8u : 0u);
        unsigned packed =
            nx + (ny << 10) + ((unsigned)((camera.room == rooms + 2 ? 0 : 8) + (clipped ? 4 : i)) << 20);
        vertices[i] = (Vertex){x, y, -2.f - poly[i].z, (float)packed, SDL_SwapBE32(tint)};
    }
    if (outside)
        return;
    for (int i = 1; i + 1 < n; i++) {
        batch[used++] = vertices[0];
        batch[used++] = vertices[i];
        batch[used++] = vertices[i + 1];
    }
}

// Use the same near plane and depth buffer for the touring deck and the full-size ship.
void room_hull_face(Vec a, Vec b, Vec c, Vec d, Color color) {
    Vec p[] = {local(a.x, a.y, a.z), local(b.x, b.y, b.z), local(d.x, d.y, d.z), local(c.x, c.y, c.z)};
    Vec u = offset(p[1], p[0], -1), v = offset(p[2], p[0], -1);
    Vec n = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    float length = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length < 1e-7f || mesh_count >= MAX_MESHES)
        return;
    n = offset((Vec){0}, n, (n.z > 0 ? -1 : 1) / length);
    int start = used;
    face(p, 0, 1, 2, n, color);
    if (start == used)
        return;
    if (mesh_count && !meshes[mesh_count - 1].monitor &&
        meshes[mesh_count - 1].first + meshes[mesh_count - 1].count == start)
        meshes[mesh_count - 1].count += used - start;
    else
        meshes[mesh_count++] = (MeshRun){start, used - start, false};
}

// Conservative camera-space AABB. Expanding it in metres gives the
// prefetch region; the draw frustum itself always includes the whole portal.
static bool visible(Vec p, Vec h, float margin, float cutoff) {
    Vec a = camera.axis[0], b = camera.axis[1], c = camera.axis[2];
    float rz = fabsf(a.z) * h.x + fabsf(b.z) * h.y + fabsf(c.z) * h.z + margin;
    if (p.z + rz < NEAR_PLANE)
        return false;
    float rx = fabsf(a.x) * h.x + fabsf(b.x) * h.y + fabsf(c.x) * h.z + margin;
    float ry = fabsf(a.y) * h.x + fabsf(b.y) * h.y + fabsf(c.y) * h.z + margin;
    float k = (p.z + rz) / camera.focal;
    if (fabsf(p.x) > rx + 800 * k || fabsf(p.y) > ry + 450 * k)
        return false;
    // Include the perspective shift across the depth of slanted boxes.
    if (cutoff > 0 && p.z - rz > NEAR_PLANE && 2 * (camera.focal * rx + 800 * rz) < cutoff * (p.z - rz) &&
        2 * (camera.focal * ry + 450 * rz) < cutoff * (p.z - rz))
        return false;
    return true;
}

static void draw_box(const Block *box, const Mount *mount) {
    float x = box->pos.x, y = box->pos.y, z = box->pos.z;
    Color color = box->color;
    const float half[] = {box->half.x, box->half.y, box->half.z};
    Vec mid = local(x, y, z);
    Vec extent = box->half;
    if (mount) {
        float r = half[0] + half[1] + half[2];
        extent = (Vec){r, r, r};
    }
    if (!visible(mid, extent, 0, camera.cutoff))
        return;
    int begin = used;
    bool merge = mesh_count > 0 && !meshes[mesh_count - 1].monitor &&
                 meshes[mesh_count - 1].first + meshes[mesh_count - 1].count == begin;
    if (!merge && mesh_count >= MAX_MESHES)
        return;
    // Bit i selects the upper extremum along world axis i.
    Vec corners[8] = {mid}, rotated[3];
    const Vec *axis = camera.axis;
    float eye[] = {camera.eye.x - x, camera.eye.y - y, camera.eye.z - z};
    if (mount) {
        Vec basis[] = {mount->right, mount->up, mount->forward};
        Vec delta = {eye[0], eye[1], eye[2]};
        for (int i = 0; i < 3; i++) {
            Vec v = basis[i];
            rotated[i] = offset(offset(offset((Vec){0}, axis[0], v.x), axis[1], v.y), axis[2], v.z);
            eye[i] = v.x * delta.x + v.y * delta.y + v.z * delta.z;
        }
        axis = rotated;
    }
    for (int i = 0; i < 3; i++) {
        int bit = 1 << i;
        for (int j = 0; j < bit; j++) {
            corners[j + bit] = offset(corners[j], axis[i], half[i]);
            corners[j] = offset(corners[j], axis[i], -half[i]);
        }
    }

    for (int i = 0; i < 3; i++) {
        if (fabsf(eye[i]) <= half[i])
            continue;
        int first = eye[i] > 0 ? 1 << i : 0;
        Vec normal = offset((Vec){0}, axis[i], eye[i] > 0 ? 1.f : -1.f);
        face(corners, first, 1 << ((i + 1) % 3), 1 << ((i + 2) % 3), normal, color);
    }
    if (used == begin)
        return;
    if (merge)
        meshes[mesh_count - 1].count += used - begin;
    else
        meshes[mesh_count++] = (MeshRun){begin, used - begin, false};
}

void mount_box(Mount m, float x, float y, float z, float w, float h, float d, Color color) {
    Block b = {mounted(m, x, y, z), {w * .5f, h * .5f, d * .5f}, color};
    draw_box(&b, &m);
}
void angled_box(Vec center, Vec size, float yaw, float pitch, float roll, Color color) {
    Mount m = basis_at(center, yaw, pitch, roll);
    mount_box(m, 0, 0, 0, size.x, size.y, size.z, color);
}

static void bounds(Chunk *c) {
    Vec lo = c->blocks[0].pos, hi = lo;
    for (int i = 0; i < c->n; ++i) {
        Vec p = c->blocks[i].pos, h = c->blocks[i].half;
        lo = (Vec){fminf(lo.x, p.x - h.x), fminf(lo.y, p.y - h.y), fminf(lo.z, p.z - h.z)};
        hi = (Vec){fmaxf(hi.x, p.x + h.x), fmaxf(hi.y, p.y + h.y), fmaxf(hi.z, p.z + h.z)};
    }
    c->center = (Vec){(lo.x + hi.x) * .5f, (lo.y + hi.y) * .5f, (lo.z + hi.z) * .5f};
    c->half = (Vec){(hi.x - lo.x) * .5f, (hi.y - lo.y) * .5f, (hi.z - lo.z) * .5f};
}

static void flush_chunk(void) {
    Chunk *src = &camera.staging;
    if (!src->n)
        return;
    Room *r = camera.room;
    int id = camera.next++;
    Chunk *saved = id < MAX_CHUNKS ? r->chunks[id] : NULL;
    // Live display bars, hatch changes and altered fixtures invalidate only
    // their respective groups. Never wait a frame to fill a newly visible gap.
    bool hit = saved && saved->n == src->n && !memcmp(saved->blocks, src->blocks, sizeof(Block) * src->n);
    Chunk *draw = hit ? saved : src;
    if (!hit)
        bounds(draw);
    Vec pos = local(draw->center.x, draw->center.y, draw->center.z);
    if (visible(pos, draw->half, camera.margin, 0)) {
        if (!saved && id < MAX_CHUNKS) {
            saved = r->chunks[id] = malloc(sizeof *saved);
            if (saved && id >= r->high)
                r->high = id + 1;
        }
        // On overflow or allocation failure render directly from staging.
        if (saved) {
            if (!hit)
                *saved = *src;
            saved->touched = true;
            draw = saved;
        }
        if (visible(pos, draw->half, 0, 0))
            for (int i = 0; i < draw->n; i++)
                draw_box(&draw->blocks[i], NULL);
    }
    src->n = 0;
}

void room_box(float x, float y, float z, float width, float height, float depth, Color color) {
    Chunk *src = &camera.staging;
    src->blocks[src->n++] = (Block){{x, y, z}, {width * .5f, height * .5f, depth * .5f}, color};
    if (src->n == CHUNK_SIZE)
        flush_chunk();
}

void room_sign(float x, float y, float z, const char *label, Color color) {
    Room *r = camera.room;
    // Screen-space placards are not depth tested. Fade them in after
    // crossing the sill so they never show through the other room's walls.
    float distance = camera.eye.z - camera.sill;
    if (camera.adjacent || distance <= 0 || r->count >= (int)SDL_arraysize(r->signs))
        return;
    Sign *s = &r->signs[r->count++];
    s->pos = (Vec){x, y, z};
    s->color = (color & 0xffffff00u) | (unsigned)((color & 255) * fminf(distance, 1));
    if (strcmp(s->label, label))
        snprintf(s->label, sizeof s->label, "%s", label);
}

void room_end(void) {
    flush_chunk();
    // Sign text uses the UI pipeline and follows all depth-tested geometry.
    Room *r = camera.room;
    for (int i = 0; i < r->count; i++) {
        const Sign *s = &r->signs[i];
        Vec p = local(s->pos.x, s->pos.y, s->pos.z);
        if (p.z < .3f || p.x * p.x + p.y * p.y + p.z * p.z > 196.f)
            continue;
        float k = camera.focal / p.z;
        float sx = 800 + p.x * k, sy = 450 - p.y * k;
        if (sx < 0 || sx > 1600 || sy < 0 || sy > 900)
            continue;
        float size = SDL_clamp(.135f * k, 13.f, 30.f);
        float x = sx - measure(size, s->label) * .5f, y = sy - size * .5f;
        text(x + 1, y + 2, size, 0x020b1800u | ((s->color & 255) * 238 / 255), s->label);
        text(x, y, size, s->color, s->label);
    }
    r->count = 0;
}

// In-world wayfinding uses the same depth-tested typography as the cockpit.
// The lettering is on both faces of the gantry, never mirrored.
enum { GANTRY = 16 };
static void transit_board(const App *a, bool reverse) {
    static const char *const ports[] = {"MERIDIAN", "RING", "UMBRA"};
    int port = a->page == FLIGHT ? a->mission : a->p.port;
    Color accent = (Color[]){0x56e6ffff, 0xffad53ff, 0xc399ffff}[port];
    const Color white = 0xf5fbffff;
    box(0, 0, 600, 150, 0x061627ff);
    box(0, 0, 128, 150, accent);
    text(18, 10, 25, 0x122233ff, "DOCK");
    text(13, 25, 88, 0x071227ff, "07");
    text(148, 4, 65, white, ports[port]);
    // A stylised orbit, with a moving light tracking the local shuttle.
    float theta = a->time * .72f;
    ring(540, 52, 33, 3, accent);
    disk(540, 52, 18, accent);
    line(492, 71, 588, 33, 4, white);
    disk(540 + 33 * cosf(theta), 52 + 33 * sinf(theta), 5, white);
    box(148, 94, 435, 2, 0x577087ff);
    for (int side = -1; side <= 1; side += 2) {
        int x = side < 0 ? 159 : 568;
        line(x, 123, x - side * 12, 112, 5, accent);
        line(x, 123, x - side * 12, 134, 5, accent);
        line(x, 123, x - side * 24, 123, 5, accent);
        const char *destination =
            reverse ? (side < 0 ? (english ? "HANGAR" : "格納庫") : (english ? "TRADE" : "交易所"))
                    : (side < 0 ? (english ? "GUILD" : "傭兵ギルド") : (english ? "CREW" : "居住区"));
        text(side < 0 ? 196 : 528 - measure(29, destination), 101, 29, white, destination);
    }
}

// Project the existing text/line batch onto a physical screen in the room.
// Each vertex retains reciprocal depth for perspective-correct atlas sampling.
static void monitor(const App *a, int id, Vec center, int side, float width, float height) {
    Vec mid = local(center.x, center.y, center.z);
    if (mid.z < .06f || camera.focal * width < mid.z * 40 || mesh_count >= MAX_MESHES)
        return;
    Vec h = (side == -1 || side == 1) ? camera.axis[2] : camera.axis[0];
    if (side > 0)
        h = (Vec){-h.x, -h.y, -h.z};
    Vec v = camera.axis[1];
    if (id >= 6 && id < GANTRY) {
        Mount m = instrument((id - 6) % 5);
        h = offset(offset(offset((Vec){0}, camera.axis[0], m.right.x), camera.axis[1], m.right.y),
                   camera.axis[2], m.right.z);
        v = offset(offset(offset((Vec){0}, camera.axis[0], m.up.x), camera.axis[1], m.up.y), camera.axis[2],
                   m.up.z);
    }
    if (!visible(mid, (Vec){width / 2, height / 2, width / 2}, 0, 0))
        return;
    int first = used;
    if (id == GANTRY)
        transit_board(a, side == 2);
    else if (id > GANTRY)
        quarters_panel(a, id - GANTRY);
    else if (id < 6)
        display_panel(a, id);
    else if (id < 11)
        bridge_panel(a, id - 6);
    else {
        static const char *const codes[] = {"PWR",  "AUX", "DMP", "SYS",  "AUTO", "REV", "NAV",
                                            "BASE", "RDR", "HUD", "WING", "CMD",  "PWR", "AUX",
                                            "FTL",  "SYS", "TGT", "RNG",  "RDR",  "HUD"};
        for (int j = 0; j < 4; j++) {
            int n = (id - 11) * 4 + j;
            const char *label = codes[n];
            text(75 + 150 * j - measure(29, label) * .5f, 2, 29, 0xcfe1eaff, label);
        }
    }
    int stop = used;
    used = first;
    float canvas = id == GANTRY ? 150.f : (id < 6 || id > GANTRY) ? 330.f : id < 11 ? 220.f : 40.f;
    for (int i = first; i < stop; i += 3) {
        Vertex tri[3];
        bool keep = true;
        for (int j = 0; j < 3; j++) {
            Vertex t = batch[i + j];
            float dx = (t.x / 600.f - .5f) * width, dy = (.5f - t.y / canvas) * height;
            Vec p = offset(offset(mid, h, dx), v, dy);
            if (p.z < NEAR_PLANE) {
                keep = false;
                break;
            }
            int tex = t.u < 0 ? 0 : 1 + (int)roundf(t.u * 4096) + 4096 * (int)roundf(t.v * 4096);
            tri[j] = (Vertex){800 + camera.focal * p.x / p.z, 450 - camera.focal * p.y / p.z, -2 - p.z,
                              -1 - tex, t.rgba};
        }
        if (keep) {
            memcpy(batch + used, tri, sizeof tri);
            used += 3;
        }
    }
    if (used > first)
        meshes[mesh_count++] = (MeshRun){first, used - first, true};
}
void room_monitors(const App *a) {
    bool hall = a->walk.station;
    if (hall && a->p.structures) {
        bool reverse = camera.eye.z > 1;
        monitor(a, GANTRY, (Vec){0, 4.46f, reverse ? 1.13f : .87f}, reverse ? 2 : 0, 5.46f, 1.41f);
    }
    for (int s = -1; s <= 1; s += 2) {
        float x = s * ((hall ? 8.f : 3.2f) - .42f);
        if (hall) {
            monitor(a, s < 0 ? 2 : 4, (Vec){x, 1.6f, -3.23f}, s, 1.16f, .64f);
            monitor(a, s < 0 ? 3 : 5, (Vec){x, 1.6f, 4.77f}, s, 1.16f, .64f);
        } else {
            monitor(a, s < 0 ? 0 : 1, (Vec){x, 1.6f, -.23f}, s, 1.16f, .64f);
            monitor(a, GANTRY + (s > 0 ? 1 : 2), (Vec){s * 1.91f, 1.493f, 4.28f}, 0, 1.08f, .594f);
        }
    }
    if (!hall)
        for (int i = 0; i < 5; i++) {
            Mount m = instrument(i);
            monitor(a, 6 + i, m.center, 0, m.width, m.height);
            monitor(a, 11 + i, mounted(m, 0, -m.height * .5f - .018f, .002f), 0, m.width, .022f);
        }
}
