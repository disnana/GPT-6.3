#include "game.h"
#include <stddef.h>

static RenderTexture2D frame, glow[2], shadow;
static Shader world, sky, post;
static int shadowReady;
static bool basic;
static V last;
static float running;
static Vector3 point(V p, float y) { return (Vector3){p.x, y, p.z}; }
static float hp(const Unit *u) { return u->maxhp > 0 ? u->hp / u->maxhp : 1; }
static void scalar(Shader sh, const char *key, float v) {
  SetShaderValue(sh, GetShaderLocation(sh, key), &v, SHADER_UNIFORM_FLOAT);
}
static void integer(Shader sh, const char *key, int v) {
  SetShaderValue(sh, GetShaderLocation(sh, key), &v, SHADER_UNIFORM_INT);
}

// raylib can return either program 0 (compile failure) or its stock
// program (link failure). Neither has the custom uniform layout.
static bool custom(Shader shader) {
  return IsShaderValid(shader) && shader.id != rlGetShaderIdDefault();
}

void scene_init(int width, int height) {
  basic = true;
  if (safe_mode) {
    TraceLog(LOG_INFO, "Basic renderer / safe mode");
    return;
  }
  sky = LoadShaderFromMemory(NULL, (const char *)sky_code);
  world = LoadShaderFromMemory((const char *)vertex, (const char *)material);
  post = LoadShaderFromMemory(NULL, (const char *)post_code);
  if (!custom(world) || !custom(sky) || !custom(post)) {
    TraceLog(LOG_WARNING,
             "Basic renderer / shader failure (world %u, sky %u, post %u)",
             world.id, sky.id, post.id);
    return;
  }
  basic = false;
  TraceLog(LOG_INFO, "Custom renderer ready");
  frame = LoadRenderTexture(width, height);
  SetTextureFilter(frame.texture, TEXTURE_FILTER_BILINEAR);
  for (int i = 0; i < 2; i++) {
    glow[i] = LoadRenderTexture(width / 4, height / 4);
    SetTextureFilter(glow[i].texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(glow[i].texture, TEXTURE_WRAP_CLAMP);
  }
  shadow.id = rlLoadFramebuffer();
  if (shadow.id) {
    shadow.texture.width = shadow.texture.height = 1536;
    rlEnableFramebuffer(shadow.id);
    shadow.depth.id = rlLoadTextureDepth(1536, 1536, false);
    rlFramebufferAttach(shadow.id, shadow.depth.id, RL_ATTACHMENT_DEPTH,
                        RL_ATTACHMENT_TEXTURE2D, 0);
    shadowReady = rlFramebufferComplete(shadow.id);
    rlDisableFramebuffer();
  }
  integer(world, "shadows", shadowReady);
  integer(world, "shadowMap", 6);
  integer(post, "bloom", 6);
}

void scene_close(void) {
  if (custom(post))
    UnloadShader(post);
  if (custom(world))
    UnloadShader(world);
  if (custom(sky))
    UnloadShader(sky);
  post = world = sky = (Shader){0};
  if (basic)
    return;
  UnloadRenderTexture(frame);
  for (int i = 0; i < 2; i++)
    UnloadRenderTexture(glow[i]);
  if (shadow.id)
    rlUnloadFramebuffer(shadow.id);
  shadow = (RenderTexture2D){0};
  shadowReady = 0;
}

// Keep auxiliary samplers across automatic flushes of rlgl's geometry batch.
static void auxiliary(unsigned texture) {
  rlActiveTextureSlot(6);
  if (texture)
    rlEnableTexture(texture);
  else
    rlDisableTexture();
  rlActiveTextureSlot(0);
}

static float ramp(float v, float a, float b) {
  float x = Clamp((v - a) / (b - a), 0, 1);
  return x * x * (3 - 2 * x);
}
static Camera3D finale_camera(Game *g) {
  float u = g->judgment < 0 ? 1 - g->fx[72].life / 7 : 1;
  Vector3 hero = point(g->hero.p, 1.4f);
  float side = hero.x > 0 ? -1 : 1;
  float angle = (.82f - u * 4.f) * side;
  Vector3 eye =
      Vector3Add(hero, (Vector3){7 * sinf(angle), 3.6f, 7 * cosf(angle)});
  Vector3 mid = {side * 5.f, 14.5f, 19};
  float widen = ramp(u, .13f, .31f);
  Vector3 focus = Vector3Lerp(hero, (Vector3){0, 3, -4}, widen);
  eye = Vector3Lerp(eye, mid, widen);
  float attack = ramp(u, .40f, .60f);
  Vector3 orbit = {8.f * sinf(7.f * (u - .65f)) * side, 7, 7};
  eye = Vector3Lerp(eye, orbit, attack);
  focus = Vector3Lerp(focus, (Vector3){0, 4, -9}, attack);
  float drop = ramp(u, .72f, .92f);
  eye = Vector3Lerp(eye, (Vector3){0, 9, 14}, drop);
  focus.y += 1.2f * drop;
  float pull = g->judgment < 0 ? 0 : ramp(g->death, .28f, 1.7f);
  eye = Vector3Lerp(eye, (Vector3){0, 29, 38}, pull);
  focus = Vector3Lerp(focus, (Vector3){0, 2, -1.8f}, pull);
  float tilt = .09f * sinf(u * 4 * PI) * side;
  return (Camera3D){
      eye, focus, {tilt, 1, 0}, 42 - 13.5f * pull, CAMERA_PERSPECTIVE};
}
static Camera3D camera(Game *g, float t, int title) {
  if (title) {
    float x = -4.8f + 1.6f * sinf(t * .19f);
    return (Camera3D){{x, 6.85f + .38f * sinf(t * .35f), 3.45f},
                      {-3.25f, 4.85f, -9},
                      {0, 1, 0},
                      43.5f,
                      CAMERA_PERSPECTIVE};
  }
  if (cinematic(g))
    return finale_camera(g);
  if (g->phase == 8) {
    float zoom = sinf(PI * g->death / 1.8f);
    return (Camera3D){{-4 * zoom, 29 - 22 * zoom, 38 - 32 * zoom},
                      {0, 2 + 2.4f * zoom, -1.8f - 6.8f * zoom},
                      {0, 1, 0},
                      28.5f + 11 * zoom,
                      CAMERA_PERSPECTIVE};
  }
  float sx = g->shake * .14f * sinf(t * 61),
        sy = g->shake * .11f * cosf(t * 79);
  return (Camera3D){{sx, 29 + sy, 38},
                    {sx, 2 + sy, -1.8f},
                    {0, 1, 0},
                    28.5f,
                    CAMERA_PERSPECTIVE};
}

static void models(Game *g, float t, int title) {
  draw_arena(t, g->stage, hp(&g->core), g->core.hit);
  if (title) {
    if (title >= 3) {
      rlPushMatrix();
      rlTranslatef(0, .6f, -9);
      float size = title == 4 ? 2.54f : 3.1f;
      rlScalef(size, size, size);
      draw_unit((Vector3){0}, (int[]){0, 7, 8}[title - 3],
                -.46f + .23f * sinf(t * .9f), t, .08f, 0, 0, 1);
      rlPopMatrix();
    } else if (title == 2)
      draw_mirror((Vector3){0, 0, -9}, t, 1, 0, .3f + .28f * sinf(t * .77f), 0);
    else
      draw_god((Vector3){0, 0, -9}, 1, t, 1, 0, .3f + .3f * sinf(t * .77f), 0);
    return;
  }
  if (g->phase == 8) {
    float u = Clamp(g->death / 1.8f, 0, 1);
    float slide = u * u * (3 - 2 * u);
    if (u < .7f)
      draw_god(point(g->god.p, 0), g->stage, t, 0, 1 - u, 0, u / .7f);
    draw_mirror((Vector3){8 * (1 - slide), 2 * (1 - slide), -7 - 2 * slide}, t,
                1, 0, 1 - u, 0);
  }
  if (g->god.hp > 0 || g->phase == 3) {
    if (g->god.kind == 4)
      draw_mirror(point(g->god.p, 0), t, hp(&g->god), g->god.hit,
                  Clamp(g->warn / 2, 0, 1), Clamp(g->death * .65f, 0, 1));
    else
      draw_god(point(g->god.p, 0), g->stage, t, hp(&g->god), g->god.hit,
               Clamp(g->warn * 2, 0, 1), Clamp(g->death * .65f, 0, 1));
  }
  for (int i = 0; i < 59; i++) {
    Unit *u = i < 48 ? &g->mob[i] : i < 58 ? &g->tower[i - 48] : &g->hero;
    if (u->hp <= 0)
      continue;
    if (u->kind == 9) {
      rlPushMatrix();
      rlTranslatef(u->p.x, 0, u->p.z);
      rlScalef(.48f, .48f, .48f);
      draw_mirror((Vector3){0}, t, hp(u), u->hit, u->swing, 0);
      rlPopMatrix();
      continue;
    }
    float move = i == 58 ? running : (u->slow > 0 ? .32f : 1);
    draw_unit(point(u->p, 0), u->kind, u->yaw, t + i * .79f, move, u->swing,
              u->hit, u->tier);
  }
}

static void placement(Game *g, V p, float t) {
  int fee = cost(g, p), tier = 1;
  for (int i = 0; i < 10; i++) {
    Unit *u = &g->tower[i];
    if (u->hp > 0 && hypotf(p.x - u->p.x, p.z - u->p.z) < 1.55f) {
      tier = u->tier + 1;
      p = u->p;
      break;
    }
  }
  Color c = fee < 0 || fee > g->gold ? (Color){255, 67, 70, 255}
                                     : (Color){43, 247, 232, 255};
  if (fee >= 0)
    DrawCircle3D(point(p, .04f), 8 + .7f * tier, (Vector3){1, 0, 0}, 90,
                 Fade(c, .68f));
  DrawCircle3D(point(p, .06f), 1, (Vector3){1, 0, 0}, 90, c);
  for (int i = 0; i < 8; i++) {
    float a = PI * i / 4 + t * .57f;
    Vector3 d = {cosf(a), 0, sinf(a)}, q = point(p, .09f);
    DrawLine3D(Vector3Add(q, Vector3Scale(d, .89f)),
               Vector3Add(q, Vector3Scale(d, 1.19f)), c);
  }
}

static void particles(Game *g, float t, int title) {
  if (!title && g->phase == 0 && !cinematic(g))
    for (int i = 0; i < 48; i++) {
      Unit u = g->mob[i];
      if (u.hp <= 0 || u.tier != 2)
        continue;
      for (int k = 0; k < 3; k++)
        DrawCircle3D(point(u.p, .08f + k * .08f),
                     1.23f + .09f * sinf(5 * t + k), (Vector3){1, 0, 0}, 90,
                     GOLD);
      DrawLine3D(point(u.p, 1.9f), point(g->god.p, 4), GOLD);
    }
  if (!title && g->phase == 0 && (g->condition == 5 || g->condition == 12)) {
    float radius = g->condition == 5 ? 6.f : 2.5f;
    for (int j = 0; j < 2; j++)
      DrawCircle3D(point(g->anchor, .16f), radius + j * .05f,
                   (Vector3){1, 0, 0}, 90, g->met ? GREEN : GOLD);
  }
  effects_begin();
  if (!title)
    for (int i = 0; i < 160; i++) {
      Effect f = g->fx[i];
      if (f.life > 0 && f.duration > 0)
        draw_effect(f.kind, point(f.a, 0), point(f.b, 0),
                    (f.kind == 31 && f.duration - f.life < .5f) ? -f.radius
                                                                : f.radius,
                    1 - f.life / f.duration, t);
    }
  // Slow motes rise into the high vaults. No simulation RNG is consumed.
  for (int i = 0; i < 230; i++) {
    float s = i * 1.61803f,
          u = fmodf(i * .76f + t * (.054f + .025f * sinf(i)), 1.f);
    float x = 17 * sinf(s) + .55f * sinf(t + s), y = u * 11,
          z = 12 * cosf(2.39f * i) - 2;
    float w = (.011f + .008f * cosf(i)) * sinf(u * PI);
    rlColor4ub(255, 181, 75, (unsigned char)(204 * sinf(u * PI)));
    rlVertex3f(x - w, y, z);
    rlVertex3f(x + w, y, z);
    rlVertex3f(x + w, y + w * 4, z);
  }
  effects_end();
}

static void composite(Texture2D source, int pass, int w, int h) {
  BeginShaderMode(post);
  integer(post, "pass", pass);
  DrawTexturePro(source, (Rectangle){0, 0, source.width, -source.height},
                 (Rectangle){0, 0, w, h}, (Vector2){0}, 0, WHITE);
  EndShaderMode();
}

static void bars(Game *g, Camera3D cam, int w, int h) {
  for (int i = 0; i < 58; i++) {
    Unit *u = i < 48 ? &g->mob[i] : &g->tower[i - 48];
    if (u->hp <= 0)
      continue;
    int tower = i >= 48;
    float lift = u->kind == 9   ? 4.6f
                 : tower        ? 3.62f
                 : u->kind == 1 ? 1.44f
                 : u->kind == 2 ? 2.22f
                                : 2.79f;
    Vector2 p = GetWorldToScreenEx(point(u->p, lift), cam, w, h);
    int width = (tower ? 42 : 31) * w / 1600, height = 2 + h / 600;
    int x = (int)p.x - width / 2, y = (int)p.y;
    Color c = tower         ? (Color){255, 196, 91, 255}
              : u->slow > 0 ? SKYBLUE
                            : (Color){253, 69, 107, 255};
    DrawRectangle(x - 1, y - 1, width + 2, height + 2, (Color){6, 10, 20, 233});
    DrawRectangle(x, y, (int)ceilf(width * hp(u)), height, c);
    if (tower)
      for (int j = 0; j < u->tier; j++)
        DrawRectangle(x + j * 6, y - 5, 4, 3, c);
  }
}

V scene_draw(Game *g, float t, int title, Vector2 mouse) {
  Camera3D cam = camera(g, t, title);
  if (!title && g->judgment < 0)
    t = g->time;
  Ray ray = GetScreenToWorldRayEx(mouse, cam, 1600, 900);
  Vector3 target =
      Vector3Add(ray.position, Vector3Scale(ray.direction,
                                            -ray.position.y / ray.direction.y));
  V aim = cinematic(g) ? g->god.p : (V){target.x, target.z};
  running = hypotf(last.x - g->hero.p.x, last.z - g->hero.p.z) > .0001f
                ? 1.f
                : running * .82f;
  last = g->hero.p;
  if (basic) {
    // Direct to the window. No custom programs, auxiliary textures or FBOs.
    int w = GetScreenWidth(), h = GetScreenHeight();
    DrawRectangleGradientV(0, 0, w, h, (Color){5, 9, 22, 255},
                           (Color){44, 38, 68, 255});
    BeginMode3D(cam);
    models(g, t, title);
    if (!title && g->phase == 2)
      placement(g, aim, t);
    particles(g, t, title);
    EndMode3D();
    if (!title && !cinematic(g))
      bars(g, cam, w, h);
    return aim;
  }
  if (shadowReady) {
    Camera3D light = {
        {-19, 32, 12}, {0, 0, 0}, {0, 1, 0}, 41, CAMERA_ORTHOGRAPHIC};
    BeginTextureMode(shadow);
    ClearBackground(WHITE);
    BeginMode3D(light);
    Matrix vp = MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection());
    models(g, t, title);
    EndMode3D();
    EndTextureMode();
    SetShaderValueMatrix(world, GetShaderLocation(world, "lightVP"), vp);
  }
  BeginTextureMode(frame);
  ClearBackground((Color){6, 12, 25, 255});
  BeginShaderMode(sky);
  scalar(sky, "time", t);
  scalar(sky, "stage", g->stage);
  DrawTexturePro((Texture2D){rlGetTextureIdDefault(), 1, 1, 1,
                             PIXELFORMAT_UNCOMPRESSED_R8G8B8A8},
                 (Rectangle){0, 0, 1, 1},
                 (Rectangle){0, 0, frame.texture.width, frame.texture.height},
                 (Vector2){0}, 0, WHITE);
  EndShaderMode();
  BeginMode3D(cam);
  BeginShaderMode(world);
  if (shadowReady)
    auxiliary(shadow.depth.id);
  scalar(world, "time", t);
  const Vector3 flames[] = {{1, .32f, .07f}, {1, .08f, .26f}, {.46f, .16f, 1}};
  SetShaderValue(world, GetShaderLocation(world, "eye"), &cam.position,
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(world, GetShaderLocation(world, "hero"), &g->hero.p,
                 SHADER_UNIFORM_VEC2);
  SetShaderValue(world, GetShaderLocation(world, "ember"),
                 &flames[g->stage > 0 ? (g->stage - 1) % 3 : 0],
                 SHADER_UNIFORM_VEC3);
  models(g, t, title);
  EndShaderMode();
  auxiliary(0);
  if (!title && g->phase == 2)
    placement(g, aim, t);
  particles(g, t, title);
  EndMode3D();
  EndTextureMode();
  for (int i = 0; i < 3; i++) {
    RenderTexture2D dst = glow[i % 2];
    BeginTextureMode(dst);
    composite(i ? glow[1 - i % 2].texture : frame.texture, i + 1,
              dst.texture.width, dst.texture.height);
    EndTextureMode();
  }
  int w = GetScreenWidth(), h = GetScreenHeight();
  auxiliary(glow[0].texture.id);
  scalar(post, "slicer",
         !title && g->judgment < 0 ? 1 - g->fx[72].life / 7 : 0);
  scalar(post, "hit", title ? 0 : g->hero.hit);
  scalar(post, "flash", title ? 0 : g->shake * g->shake * .64f);
  composite(frame.texture, 0, w, h);
  auxiliary(0);
  if (!title && !cinematic(g))
    bars(g, cam, w, h);
  return aim;
}
