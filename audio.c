// GODBREAK — "Procession of Glass". All notes, percussion, room reflections
// and effects are synthesised locally, on the audio device's sample clock.
#include "game.h"
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

enum { HZ = 32000, TABLE = 2048, SCORE = 52, VOICES = 96 };
enum Timbre { FUND, CELLO, CHANT, GLASS, BRASS, AIR };

typedef struct {
  float phase, rate, end, glide;
  float level, peak, rise, fade, l, r;
  float previous, vibrato, wobble;
  int wait, hold, timbre;
} Voice;
typedef struct {
  float taps[2029], lp;
  int pos;
} Pipe;
typedef struct {
  Voice notes[VOICES];
  Pipe hall[4];
  uint32_t seed, pulse;
  int countdown, cooldown[16];
  float drive, music, fx;
} Ensemble;

static AudioStream stream;
static bool running, own_device;
// The main thread only posts commands. The callback owns all synthesis state.
// Repeated impacts within one device period share a single transient.
static atomic_uint requests, controls;
static Ensemble band;
static float waves[AIR][TABLE + 1];

static float unit(float x) { return x > 1 ? 1 : x > 0 ? x : 0; }
static float random_signed(void) {
  band.seed = 1664525u * band.seed + 1013904223u;
  return (int)(band.seed >> 8) / 8388608.f - 1;
}
static float pitch(int midi) { return 440.f * exp2f((midi - 69) / 12.f); }

static void timbres(void) {
  // Rounded bowed waveform and two formant peaks for the choir.
  for (int i = 0; i <= TABLE; ++i) {
    float x = 6.28318530718f * i / TABLE;
    waves[FUND][i] = sinf(x);
    waves[CELLO][i] = .61f * sinf(x) + .24f * sinf(2 * x + .2f) +
                      .16f * sinf(3 * x) + .11f * sinf(4 * x) +
                      .073f * sinf(6 * x) + .047f * sinf(8 * x + .9f);
    waves[CHANT][i] = .53f * sinf(x) + .31f * sinf(2 * x + .6f) +
                      .21f * sinf(3 * x) + .064f * sinf(5 * x) +
                      .094f * sinf(6 * x + 1.1f) + .062f * sinf(7 * x);
    waves[GLASS][i] = .75f * sinf(x) + .18f * sinf(3 * x) + .07f * sinf(5 * x);
    waves[BRASS][i] = .68f * sinf(x) + .26f * sinf(2 * x) + .21f * sinf(3 * x) +
                      .15f * sinf(5 * x) + .1f * sinf(7 * x) +
                      .07f * sinf(9 * x);
  }
}

// Frequency arguments for AIR control a low-pass cutoff rather than pitch.
// Reserve independent voice pools so that a swarm cannot steal the harmony.
static Voice *sound_note(bool effect, int wave, float hz, float end, float gain,
                         float attack, float sustain, float tail, float pan,
                         float delay) {
  int first = effect ? SCORE : 0, last = effect ? VOICES : SCORE;
  Voice *v = band.notes + first;
  for (int i = first; i < last; ++i) {
    Voice *p = &band.notes[i];
    if (!p->peak) {
      v = p;
      break;
    }
    if (!p->wait && !p->hold && (v->wait || v->hold || p->level < v->level))
      v = p;
  }
  float scale = wave == AIR ? 6.2831853f / HZ : (float)TABLE / HZ;
  *v = (Voice){.rate = hz * scale,
               .end = end * scale,
               .glide = 1.f / (HZ * .038f),
               .peak = gain,
               .rise = gain / fmaxf(1, attack * HZ),
               .fade = expf(-6.f / (HZ * tail)),
               .hold = (int)(sustain * HZ),
               .wait = (int)(delay * HZ),
               .timbre = wave,
               .l = sqrtf(.5f - .5f * pan),
               .r = sqrtf(.5f + .5f * pan)};
  return v;
}

static void chorale(int wave, int midi, float gain, float attack, float hold,
                    float tail, float pan, float delay) {
  float hz = pitch(midi);
  Voice *v =
      sound_note(false, wave, hz, hz, gain, attack, hold, tail, pan, delay);
  v->phase = (1 + random_signed()) * TABLE * .5f;
  if (wave == CHANT || wave == CELLO) {
    v->vibrato = v->phase;
    v->wobble = (4.5f + random_signed() * .45f) * TABLE / HZ;
    v->rate *= 1 + .0025f * random_signed();
    v->end = v->rate;
  }
}

static void score_step(void) {
  // Bass, three inner parts, soprano. Eight eighth-notes to a bar.
  static const unsigned char hymn[][5] = {
      {38, 50, 53, 57, 64}, {34, 50, 53, 57, 65}, {31, 46, 50, 53, 62},
      {33, 45, 52, 55, 61}, {38, 50, 53, 57, 69}, {41, 48, 53, 57, 67},
      {39, 46, 51, 55, 65}, {33, 49, 52, 57, 64}, {34, 46, 50, 53, 62},
      {36, 48, 52, 55, 64}, {38, 50, 53, 57, 65}, {41, 48, 53, 57, 69},
      {31, 46, 50, 55, 70}, {39, 46, 51, 55, 67}, {33, 45, 52, 57, 64},
      {33, 49, 52, 55, 61}};
  static const int picking[2][8] = {{1, 3, 2, 3, 1, 2, 3, 2},
                                    {3, 1, 2, 1, 3, 2, 1, 3}};
  int bar = (band.pulse >> 3) % 16, beat = band.pulse & 7;
  int variation = (band.pulse >> 7) & 1;
  const unsigned char *ch = hymn[bar];
  float heat = band.drive;
  if (!beat) {
    chorale(CELLO, ch[0], .177f, .22f, 2.12f, 1.2f, -.10f, 0);
    for (int i = 1; i <= 3; ++i)
      chorale(CHANT, ch[i], .10f, .47f, 1.68f, 1.65f, (i - 2) * .67f,
              .057f * i);
    chorale(CHANT, ch[4], .106f, .58f, 1.42f, 2.f, .26f, .08f);
    chorale(FUND, ch[4], .057f, .62f, 1.27f, 1.9f, -.42f, .14f);
    if (!(bar % 4))
      chorale(GLASS, ch[1] + 12, .128f, .01f, 0, 4.2f, -.54f, 0);
    if (heat > .35f)
      chorale(BRASS, ch[0] + 12, .125f * heat, .12f, 1.13f, .9f, .33f, 0);
  }
  if (heat > .22f || !(beat & 1)) {
    int note = ch[picking[variation][beat]];
    chorale(GLASS, note + 12, .043f + .036f * heat, .008f, 0, 1.02f,
            (beat & 1) ? -.54f : .52f, .015f * (beat & 1));
  }
  if (heat > .06f) {
    chorale(CELLO, ch[0] + (beat == 3 || beat == 7 ? 12 : 0),
            heat * ((beat & 1) ? .082f : .153f), .012f, .05f, .36f, -.24f, 0);
    if (beat == 0 || beat == 3 || beat == 4 || (heat > .67f && beat == 6)) {
      float power = heat * (beat % 4 ? .19f : .39f);
      sound_note(false, FUND, 146, 48, power, .002f, .025f, .63f, 0, 0);
      sound_note(false, AIR, 3300, 180, power * .65f, .002f, 0, .25f, -.1f, 0);
    }
    if (beat == 2 || beat == 6)
      sound_note(false, AIR, 5400, 740, heat * .135f, .002f, 0, .35f, .42f, 0);
    if (bar % 4 == 3 && beat == 7)
      sound_note(false, AIR, 850, 4300, .13f * heat, .27f, 0, 1.1f, .26f, 0);
  }
  band.pulse++;
  band.countdown = 10000; // 96 BPM at 32 kHz
}

static void fx_note(int wave, float hz, float end, float gain, float attack,
                    float release, float pan, float delay) {
  sound_note(true, wave, hz, end, gain, attack, 0, release, pan, delay);
}

static void effect(int id) {
  static const int interval[] = {55,  60,  65,  48,  115, 55,  64,  165,
                                 210, 120, 500, 500, 500, 100, 100, 190};
  if (band.cooldown[id])
    return;
  band.cooldown[id] = interval[id] * HZ / 1000;
  float k = 1 + .048f * random_signed(), p = random_signed() * .45f;
  switch (id) {
  case 0:
    fx_note(FUND, 980, 880, .126f, .003f, .10f, 0, 0);
    break;
  case 1:
    fx_note(GLASS, 587, 587, .25f, .003f, .42f, -.24f, 0);
    fx_note(GLASS, 880, 880, .19f, .002f, .55f, .24f, .054f);
    break;
  case 2:
    fx_note(AIR, 1000, 5400, .4f, .024f, .21f, p, 0);
    fx_note(CELLO, 340 * k, 68, .21f, .009f, .18f, -p, 0);
    break;
  case 3:
    fx_note(AIR, 6050, 210, .38f, .001f, .16f, p, 0);
    fx_note(FUND, 210 * k, 69, .48f, .001f, .21f, p, 0);
    fx_note(GLASS, 1475 * k, 1370 * k, .09f, .001f, .35f, -p, 0);
    break;
  case 4:
    fx_note(AIR, 500, 4000, .36f, .074f, .33f, 0, 0);
    for (int i = 0; i < 4; i++)
      fx_note(GLASS, 197 * (i + 1), pitch(62 + 5 * i), .165f, .014f, .96f,
              (i - 1.5f) * .42f, i * .046f);
    break;
  case 5:
    fx_note(AIR, 3750, 170, .27f, .002f, .13f, p, 0);
    fx_note(FUND, 690 * k, 142 * k, .244f, .003f, .18f, p, 0);
    break;
  case 6:
    fx_note(BRASS, 185 * k, 39, .228f, .01f, .41f, p, 0);
    fx_note(AIR, 1420, 420, .43f, .012f, .55f, -p, 0);
    break;
  case 7:
    fx_note(BRASS, 226, 45, .44f, .002f, .46f, 0, 0);
    fx_note(AIR, 5200, 560, .55f, .001f, .39f, 0, 0);
    fx_note(FUND, 110, 47, .32f, .008f, .3f, 0, .105f);
    break;
  case 8:
    for (int i = 0; i < 2; i++) {
      fx_note(BRASS, 92, 146.83f, .31f, .075f, .87f, -.25f, .26f * i);
      fx_note(BRASS, 91, 155.56f, .25f, .1f, .72f, .25f, .26f * i);
    }
    break;
  case 9:
  case 10:
    fx_note(FUND, 175, 40, .82f, .002f, 1.22f, 0, 0);
    fx_note(AIR, 5650, 285, .68f, .002f, 1.44f, 0, 0);
    if (id == 10) {
      for (int i = 0; i < 7; i++) {
        fx_note(BRASS, 192 * k, 45 + i, .17f, .05f, 1.8f,
                random_signed() * .74f, .125f * i);
        fx_note(AIR, 2200, 100, .35f, .016f, 1.f, random_signed() * .87f,
                .132f * i);
      }
      fx_note(GLASS, 587, 587, .207f, .023f, 2.5f, 0, .7f);
    }
    break;
  case 11:
  case 12: {
    const int phrase[2][6] = {{50, 57, 62, 65, 69, 74},
                              {57, 53, 52, 49, 45, 38}};
    for (int i = 0; i < 6; i++) {
      float hz = pitch(phrase[id - 11][i]);
      fx_note(GLASS, hz, hz, .28f, .012f, 1.9f, (i % 2 ? .38f : -.38f),
              .16f * i);
      fx_note(CHANT, hz * .5f, hz * .501f, .25f, .16f, 2.12f, 0, .16f * i);
    }
    break;
  }
  case 13:
    fx_note(FUND, 175, 58, .52f, .003f, .44f, 0, 0);
    for (int i = 0; i < 3; i++)
      fx_note(GLASS, 440 * (i + 1), 440 * (i + 1), .20f, .002f, .47f,
              i * .45f - .45f, i * .073f);
    break;
  case 14:
    fx_note(AIR, 4200, 460, .46f, .04f, .25f, -p, 0);
    fx_note(AIR, 3700, 310, .37f, .035f, .27f, p, .054f);
    break;
  case 15:
    for (int i = 0; i < 5; i++) {
      float hz = pitch((int[]){62, 65, 69, 76, 81}[i]);
      fx_note(GLASS, hz, hz, .19f, .006f, 1.35f, (i - 2) * .33f, .08f * i);
    }
    break;
  }
}

static float sample_voice(Voice *v) {
  if (v->wait) {
    --v->wait;
    return 0;
  }
  float sample;
  v->rate += (v->end - v->rate) * v->glide;
  if (v->timbre == AIR) {
    float value = random_signed();
    v->previous += (value - v->previous) * fminf(v->rate, 1);
    sample = v->previous;
  } else {
    int n = (int)v->phase;
    float *w = waves[v->timbre];
    sample = w[n] + (w[n + 1] - w[n]) * (v->phase - n);
    float step = v->rate;
    if (v->wobble) {
      step *= 1 + .0041f * waves[FUND][(int)v->vibrato];
      v->vibrato += v->wobble;
      if (v->vibrato >= TABLE)
        v->vibrato -= TABLE;
    }
    v->phase += step;
    if (v->phase >= TABLE)
      v->phase -= TABLE;
  }
  if (v->rise) {
    v->level += v->rise;
    if (v->level >= v->peak) {
      v->level = v->peak;
      v->rise = 0;
    }
  } else if (v->hold)
    --v->hold;
  else {
    v->level *= v->fade;
    if (v->level < .00004f)
      v->peak = 0;
  }
  return sample * v->level;
}

// A damped four-line feedback network, with orthogonal scattering.
static void chapel(float l, float r, float *out) {
  static const int len[] = {1151, 1429, 1699, 2029};
  float s[4];
  for (int j = 0; j < 4; j++) {
    Pipe *p = &band.hall[j];
    p->lp += .46f * (p->taps[p->pos] - p->lp);
    if (fabsf(p->lp) < 1e-14f)
      p->lp = 0;
    s[j] = p->lp;
  }
  float a = s[0] + s[1], b = s[0] - s[1], c = s[2] + s[3], d = s[2] - s[3];
  const float mix[] = {a + c, b + d, a - c, b - d};
  for (int j = 0; j < 4; j++) {
    Pipe *p = &band.hall[j];
    p->taps[p->pos] = .41f * mix[j] + (j < 2 ? l : r) * .19f;
    if (++p->pos == len[j])
      p->pos = 0;
  }
  l += .74f * (s[0] - s[2]);
  r += .74f * (s[1] + s[3]);
  out[0] = l / (1 + fabsf(l));
  out[1] = r / (1 + fabsf(r));
}

static void render_audio(void *output, unsigned int frames) {
  float *out = output;
  unsigned int c = atomic_load(&controls);
  float drive = (c & 255) / 255.f, music = ((c >> 8) & 255) / 255.f,
        fx = ((c >> 16) & 255) / 255.f;
  unsigned int pending = atomic_exchange(&requests, 0);
  for (int i = 0; i < 16; i++) {
    if (band.cooldown[i] > 0)
      band.cooldown[i] = frames < (unsigned)band.cooldown[i]
                             ? band.cooldown[i] - (int)frames
                             : 0;
    if (pending & (1u << i))
      effect(i);
  }
  for (unsigned int f = 0; f < frames; f++) {
    band.drive += (drive - band.drive) * .000055f;
    band.music += (music - band.music) * .002f;
    band.fx += (fx - band.fx) * .002f;
    if (band.countdown <= 0)
      score_step();
    --band.countdown;
    float l = 0, r = 0;
    for (int i = 0; i < VOICES; i++) {
      Voice *v = &band.notes[i];
      if (!v->peak)
        continue;
      float s = sample_voice(v) * (i < SCORE ? band.music : band.fx);
      l += s * v->l;
      r += s * v->r;
    }
    chapel(l, r, out + f * 2);
  }
}

void music_tick(float intensity, float music_volume, float fx_volume) {
  unsigned int settings = (unsigned)(unit(intensity) * 255) |
                          ((unsigned)(unit(music_volume) * 255) << 8) |
                          ((unsigned)(unit(fx_volume) * 255) << 16);
  atomic_store(&controls, settings);
}

void sfx(int id) {
  if (running && (unsigned)id < 16)
    atomic_fetch_or(&requests, 1u << id);
}

void music_init(void) {
  if (running)
    return;
  own_device = !IsAudioDeviceReady();
  if (own_device)
    InitAudioDevice();
  if (!IsAudioDeviceReady())
    return;
  memset(&band, 0, sizeof band);
  band.seed = 1893581u;
  timbres();
  atomic_store(&requests, 0);
  music_tick(0, .65f, .8f);
  SetAudioStreamBufferSizeDefault(512);
  stream = LoadAudioStream(HZ, 32, 2);
  if (!IsAudioStreamValid(stream)) {
    if (own_device)
      CloseAudioDevice();
    own_device = false;
    return;
  }
  SetAudioStreamCallback(stream, render_audio);
  PlayAudioStream(stream);
  running = true;
}

void music_close(void) {
  if (!running)
    return;
  running = false;
  StopAudioStream(stream);
  UnloadAudioStream(stream);
  if (own_device)
    CloseAudioDevice();
  own_device = false;
}
