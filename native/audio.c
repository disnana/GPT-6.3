// "Afterglow" — sample-clocked score and cockpit synthesizer. All oscillators
// and delay lines belong to the mixer. Game writes use the SDL device lock.
#include "star.h"
#include <math.h>
#include <string.h>

enum { RATE = 48000, STEP = RATE / 8, DELAY = STEP * 3, VOICES = 48 };
static const float tau = 6.28318530718f;
static SDL_AudioDeviceID device;
static bool own_audio;

typedef struct {
    int age, length;
    float phase, freq, sweep, detune, amplitude, decay, noise, pan;
    float attack, release, drift;
    bool pad;
} Voice;
static struct {
    Voice voices[VOICES];
    uint32_t seed;
    int tick, remaining, echo_index;
    float echo[DELAY][2][2], level[2], target[2], air, rumble, phase, gain, volume, drive, rpm, intensity,
        engine_gain;
    bool flying, cold, scoring;
} mix;

static float clamp01(float x) { return x > 1 ? 1 : (x > 0 ? x : 0); }
static float hz(int note) { return 440.f * exp2f((note - 69) / 12.f); }

// Sweep and amplitude decay are expressed per sample. Reserve quiet tails
// for voice stealing; unplayed arpeggio notes count at their full amplitude.
static Voice *tone(float freq, float sweep, float gain, float seconds, float air, float pan, float delay,
                   bool pad) {
    // Independent pools prevent a busy firefight from dropping the melody.
    int base = mix.scoring ? 0 : VOICES / 2;
    Voice *v = &mix.voices[base];
    for (int i = base; i < base + VOICES / 2; ++i) {
        Voice *a = &mix.voices[i];
        if (!a->length) {
            v = a;
            break;
        }
        if (a->amplitude < v->amplitude)
            v = a;
    }
    *v = (Voice){.age = -(int)(delay * RATE),
                 .length = (int)(seconds * RATE),
                 .freq = freq * tau / RATE,
                 .sweep = sweep * tau / RATE,
                 .amplitude = gain,
                 .decay = expf(-5.f / (seconds * RATE)),
                 .noise = air,
                 .pan = pan,
                 .pad = pad};
    return v;
}

// Hydraulic and turbine sweeps follow the full motion rather than the
// short pitch transient used for impacts. Negative air selects a low roar.
static void motor(float start, float end, float gain, float air, float pan, float drift, float delay,
                  float duration, float attack, float release) {
    Voice *v = tone(start, end - start, gain, duration, air, pan, delay, false);
    v->attack = 1.f / (attack * RATE);
    v->release = 1.f / (release * RATE);
    v->drift = drift;
}

static void bell(int note, float gain, float pan, float delay) {
    tone(hz(note), 0, gain, 1.25f, 0, pan, delay, false);
}

static void pulse(void) {
    // Two bars per chord. A second, quieter motif answers every eight bars.
    static const int chords[8][5] = {{28, 55, 59, 62, 66}, {36, 55, 59, 62, 64}, {31, 54, 59, 62, 69},
                                     {38, 54, 57, 62, 64}, {28, 55, 59, 64, 67}, {33, 55, 60, 64, 71},
                                     {36, 55, 59, 64, 67}, {35, 54, 57, 63, 66}};
    static const int motif[16] = {3, 0, 0, 2, 0, 4, 0, 0, 1, 0, 2, 0, 0, 0, 4, 0};
    int t = mix.tick;
    int beat = t % 32;
    const int *chord = chords[t / 32];
    if (beat == 0) {
        for (int i = 0; i < 5; ++i)
            tone(hz(chord[i]), 0, i ? .057f : .105f, 7.8f, 0, (i % 2 ? -.48f : .48f), 0, true);
    }
    int degree = motif[(t / 2 + (t >= 128 ? 5 : 0)) % 16];
    if (!(t % 2) && degree)
        bell(chord[degree] + 12, .076f, (beat < 16 ? -.32f : .32f), 0);
    float e = mix.intensity;
    if (e > .02f) {
        if (t % 4 == 0)
            tone(52, 118, .20f * e, .38f, .13f, 0, 0, false);
        if (t % 4 == 2)
            tone(hz(chord[0] + (t % 8 == 2 ? 12 : 0)), 0, .125f * e, .35f, 0, 0, 0, false);
        if (t % 8 == 4)
            tone(160, 32, .055f * e, .24f, 1.8f, .2f, 0, false);
        if (t % 4 == 3)
            tone(hz(chord[1 + (t / 4) % 4] + 12), 0, .032f * e, .22f, .35f, -.4f, 0, false);
    }
    mix.tick = (t + 1) % 256;
    mix.remaining = STEP;
}

static void SDLCALL render(void *unused, Uint8 *stream, int bytes) {
    (void)unused;
    float *out = (float *)stream;
    for (int frame = 0; frame < bytes / (int)(2 * sizeof(float)); ++frame) {
        if (mix.remaining == 0) {
            mix.scoring = true;
            pulse();
            mix.scoring = false;
        }
        --mix.remaining;
        mix.gain += .002f * (mix.volume - mix.gain);
        mix.intensity += .00005f * ((mix.flying ? 1.f : 0.f) - mix.intensity);
        mix.engine_gain += .0004f * ((mix.cold ? .08f : 1.f) - mix.engine_gain);
        mix.rpm += .00021f * (mix.drive - mix.rpm);
        mix.seed = mix.seed * 1664525u + 1013904223u;
        float noise = (float)(mix.seed >> 8) / 8388608.f - 1.f;
        mix.air += .21f * (noise - mix.air);
        mix.rumble += .014f * (noise - mix.rumble);
        mix.phase += (40.f + 47.f * mix.rpm) * tau / RATE;
        if (mix.phase > tau)
            mix.phase -= tau;
        float engine = (.025f + .048f * mix.rpm) * mix.intensity * mix.engine_gain *
                       (sinf(mix.phase) + .42f * sinf(2 * mix.phase) + 3 * mix.rumble + .25f * mix.air);
        float stereo[2][2] = {{0}};
        for (int i = 0; i < VOICES; ++i) {
            Voice *v = &mix.voices[i];
            if (!v->length)
                continue;
            int age = v->age++;
            if (age < 0)
                continue;
            float p = v->phase;
            float y;
            float pan = v->pan;
            if (v->attack > 0) {
                float t = (float)age / v->length;
                float speed = t * t * (3 - 2 * t);
                float envelope = clamp01(age * v->attack) * clamp01((v->length - age) * v->release);
                float air = v->noise < 0 ? -v->noise * (4 * mix.rumble + .38f * mix.air)
                                         : v->noise * (mix.air - mix.rumble);
                y = (sinf(p) + .17f * sinf(2 * p) + air) * v->amplitude * envelope;
                pan += speed * v->drift;
                v->phase += v->freq + speed * v->sweep;
            } else if (v->pad) {
                float swell = sinf(3.14159265f * age / v->length);
                y = (.58f * sinf(p) + .42f * sinf(v->detune) + .19f * sinf(2 * p)) * swell * swell *
                    v->amplitude;
                v->detune += v->freq * 1.003f;
                if (v->detune > tau)
                    v->detune -= tau;
            } else {
                y = (sinf(p) + .23f * sinf(3 * p) + v->noise * (mix.air + mix.rumble)) * v->amplitude *
                    clamp01(age / 84.f) * clamp01((v->length - age) / 160.f);
                v->amplitude *= v->decay;
                v->sweep *= .9991f;
            }
            if (!v->attack)
                v->phase += v->freq + v->sweep;
            if (v->phase > tau)
                v->phase -= tau;
            int bus = i >= VOICES / 2;
            stereo[bus][0] += y * (1 - pan);
            stereo[bus][1] += y * (1 + pan);
            if (v->age >= v->length)
                v->length = 0;
        }
        // Dotted eighth cross-delay. Saturate before the master fader so
        // even simultaneous impacts can never exceed the requested ceiling.
        float left = 0, right = 0;
        for (int bus = 0; bus < 2; bus++) {
            float *tap = mix.echo[mix.echo_index][bus];
            float l = stereo[bus][0] + .27f * tap[1];
            float r = stereo[bus][1] + .27f * tap[0];
            tap[0] = l;
            tap[1] = r;
            float diff = mix.target[bus] - mix.level[bus];
            mix.level[bus] = fabsf(diff) < .00001f ? mix.target[bus] : mix.level[bus] + .003f * diff;
            left += l * mix.level[bus];
            right += r * mix.level[bus];
        }
        engine *= mix.level[1];
        mix.echo_index = (mix.echo_index + 1) % DELAY;
        *out++ = .82f * mix.gain * tanhf(left + engine);
        *out++ = .82f * mix.gain * tanhf(right + engine);
    }
}

void audio_init(void) {
    if (device)
        return;
    own_audio = !SDL_WasInit(SDL_INIT_AUDIO);
    if (own_audio && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        own_audio = false;
        return;
    }
    memset(&mix, 0, sizeof mix);
    mix.seed = 99;
    mix.target[0] = mix.target[1] = 1;
    SDL_AudioSpec spec = {
        .freq = RATE, .format = AUDIO_F32SYS, .channels = 2, .samples = 512, .callback = render};
    device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (!device) {
        SDL_Log("Audio unavailable: %s", SDL_GetError());
        audio_close();
        return;
    }
    SDL_PauseAudioDevice(device, 0);
}

void audio_mix(float music, float effects) {
    if (!device)
        return;
    SDL_LockAudioDevice(device);
    mix.target[0] = clamp01(music);
    mix.target[1] = clamp01(effects);
    SDL_UnlockAudioDevice(device);
}

void audio_close(void) {
    if (device)
        SDL_CloseAudioDevice(device);
    device = 0;
    if (own_audio)
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    own_audio = false;
}

void audio_module(int slot, int variant) {
    if (!device || (unsigned)slot >= 4 || (unsigned)variant >= 4)
        return;
    float note = (float[]){440, 660, 196, 330}[slot] * (float[]){1, 1.25f, 1.5f, .75f}[variant];
    SDL_LockAudioDevice(device);
    if (variant == 3) {
        float glide = (float[]){480, -310, 190, -150}[slot];
        tone(note * 1.5f, glide, slot ? .08f : .035f, slot ? .28f : .09f, .06f, .3f, .014f, false);
        if (slot == 3)
            tone(note, -80, .065f, .33f, .03f, -.4f, .16f, false);
    }
    tone(note, variant == 1 ? 320 : -130, slot ? .105f : .05f, slot ? .32f : .12f, .12f, -.15f, 0, false);
    tone(note * .5f, variant == 2 ? 230 : -95, slot ? .09f : .04f, slot ? .44f : .16f, .25f, .28f, .027f,
         false);
    SDL_UnlockAudioDevice(device);
}
void audio_event(int event) {
    if (!device)
        return;
    SDL_LockAudioDevice(device);
    switch (event) {
    case SOUND_EXIT:
        // A centred pressure pulse, then two collapsing wakes converge on
        // E and B. Upper partials linger in the existing stereo delay.
        tone(55, 168, .255f, .81f, .57f, 0, 0, false);
        motor(145, 41, .13f, -1.65f, 0, 0, .015f, .96f, .056f, .84f);
        motor(620, hz(52), .054f, 1.2f, -.67f, .58f, 0, .49f, .012f, .41f);
        motor(917, hz(59), .037f, 1.05f, .67f, -.58f, .018f, .52f, .018f, .42f);
        tone(hz(88), 68, .042f, 1.23f, .08f, -.47f, .127f, false);
        tone(hz(95), 41, .027f, 1.39f, .06f, .49f, .204f, false);
        break;
    case SOUND_INTERDICT:
        // A forced drop tears the sweep into two noisy, detuned impacts.
        tone(61, 295, .255f, .48f, 1.66f, 0, 0, false);
        motor(730, 87, .078f, 1.8f, -.62f, 1.1f, 0, .19f, .005f, .083f);
        tone(94, 399, .145f, .31f, 1.95f, .44f, .061f, false);
        motor(208, 53, .101f, -2.1f, .18f, -.42f, .067f, .37f, .013f, .32f);
        break;
    case SOUND_PRESSURE:
        // Solenoid, filtered air rushing across the lock, regulator settling.
        tone(226, 381, .086f, .086f, 1.87f, -.23f, 0, false);
        motor(0, 0, .32f, 1, -.34f, .59f, .024f, 1.076f, .064f, .83f);
        motor(117, 60, .052f, -1.7f, .13f, -.19f, .044f, .92f, .12f, .65f);
        tone(283, 93, .056f, .09f, .91f, .19f, .945f, false);
        break;
    case SOUND_HATCH:
        // Twin sliding leaves travel outwards before hitting the stops.
        tone(101, 198, .117f, .122f, 1.4f, 0, 0, false);
        motor(128, 69, .077f, 2.4f, -.05f, -.69f, .036f, .48f, .075f, .108f);
        motor(251, 142, .048f, 1.2f, .05f, .69f, .047f, .49f, .068f, .112f);
        tone(86, 98, .119f, .17f, .86f, -.57f, .51f, false);
        tone(120, 132, .101f, .145f, 1.19f, .57f, .535f, false);
        break;
    case SOUND_RELEASE:
        // Sequential port and starboard clamp impacts, resonating hull.
        tone(181, 311, .139f, .11f, 1.78f, -.65f, 0, false);
        tone(72, 118, .156f, .38f, .64f, -.36f, .012f, false);
        tone(195, 295, .132f, .12f, 1.78f, .65f, .125f, false);
        tone(64, 125, .164f, .51f, .69f, .36f, .14f, false);
        motor(0, 0, .135f, 1, .32f, -.41f, .16f, .49f, .026f, .43f);
        break;
    case SOUND_LAUNCH:
        // The compressor climbs to E as the bass wash takes over.
        motor(83, 330, .058f, .72f, -.42f, .56f, 0, 1.28f, .43f, .64f);
        motor(126, 494, .034f, .61f, .47f, -.64f, .052f, 1.16f, .48f, .52f);
        motor(39, 82, .186f, -1.73f, 0, 0, .10f, 1.55f, .63f, .73f);
        tone(51, 108, .146f, .93f, 1.64f, 0, .60f, false);
        break;
    case SOUND_DEPLOY:
        // A central release, two sliding rails and staggered left/right detents.
        tone(154, 312, .114f, .095f, 1.8f, 0, 0, false);
        tone(392, -214, .065f, .35f, .91f, -.37f, .014f, false);
        tone(494, -262, .059f, .34f, .85f, .37f, .035f, false);
        tone(784, -90, .069f, .18f, .48f, -.64f, .152f, false);
        tone(988, -96, .062f, .23f, .42f, .64f, .187f, false);
        break;
    case SOUND_RETRACT:
        // Reverse the stereo motion and settle into a single latch.
        tone(392, 392, .057f, .24f, .87f, .6f, 0, false);
        tone(247, 247, .062f, .24f, .92f, -.6f, .018f, false);
        tone(101, 117, .133f, .164f, 1.05f, 0, .145f, false);
        break;
    case SOUND_ROCKER:
        tone(832, 360, .077f, .034f, 2.4f, -.11f, 0, false);
        tone(177, 92, .112f, .084f, 1.32f, .11f, .019f, false);
        break;
    case SOUND_COUNTER:
        // A passing rush followed by a bright fifth above the score's E.
        tone(98, 482, .151f, .31f, 2.41f, -.48f, 0, false);
        tone(131, 356, .118f, .28f, 2.08f, .48f, .035f, false);
        tone(hz(76), -195, .122f, .48f, .11f, -.23f, .047f, false);
        tone(hz(83), -126, .107f, .55f, .06f, .23f, .105f, false);
        break;
    case SOUND_DECK_L:
    case SOUND_DECK_R:
    case SOUND_PORT_L:
    case SOUND_PORT_R: {
        bool port = event >= SOUND_PORT_L;
        float side = (event == SOUND_DECK_L || event == SOUND_PORT_L) ? -.22f : .22f;
        // Short boot contact and a lower resonance from the deck plate.
        tone(136 + 12 * side, 80, .062f, .075f, 2.1f, side, 0, false);
        tone(port ? 71 : 94, 45, .091f, port ? .27f : .16f, .56f, side, .018f, false);
        break;
    }
    case SOUND_SEAL:
        tone(69, 48, .066f, .48f, 2.1f, 0, 0, false);
        tone(523, 0, .041f, .22f, .1f, -.2f, .04f, false);
        tone(784, 0, .039f, .36f, .1f, .2f, .14f, false);
        break;
    case SOUND_PANEL:
        tone(238, 84, .06f, .058f, 1.2f, 0, 0, false);
        tone(880, -44, .048f, .125f, .08f, 0, .045f, false);
        break;
    case 5:
        tone(622, -134, .068f, .096f, .66f, -.12f, 0, false);
        tone(830, 0, .048f, .125f, .25f, .12f, .064f, false);
        break;
    case 0:
        tone(740, 24, .085f, .10f, 0, 0, 0, false);
        break;
    case 1:
        bell(76, .135f, -.12f, 0);
        bell(83, .105f, .12f, .067f);
        break;
    case 2:
        tone(66, 240, .34f, 1.8f, 2, 0, 0, false);
        tone(329, -220, .115f, .85f, 1, .2f, .035f, false);
        break;
    case 3:
    case 4: {
        static const int finish[2][5] = {{64, 71, 76, 80, 83}, {64, 59, 55, 54, 52}};
        for (int i = 0; i < 5; ++i)
            bell(finish[event - 3][i], .18f, .14f * (i - 2), .125f * i);
        break;
    }
    }
    SDL_UnlockAudioDevice(device);
}

void audio_update(const Game *g, float volume) {
    if (!device)
        return;
    // Frame snapshots are private to the game thread, never read by render().
    static Game prev;
    static bool boosting;
    SDL_LockAudioDevice(device);
    mix.volume = clamp01(volume);
    bool live = g && !g->status;
    if (live && mix.flying && g->time > prev.time) {
        if (g->shot > prev.shot || g->fire_cd > prev.fire_cd)
            tone(195 + 24.f * g->model, 883, .205f, .23f, .66f, 0, 0, false);
        if (g->fire_cd > .2f && prev.fire_cd <= .2f) {
            tone(370, 0, .126f, .21f, 0, 0, 0, false);
            tone(247, 0, .144f, .35f, 0, 0, .13f, false);
        }
        if (g->hurt > prev.hurt)
            tone(89, 174, .225f, .39f, 2.2f, 0, 0, false);
        if (g->kills > prev.kills) {
            tone(49, 157, .325f, 1.24f, 2.23f, 0, 0, false);
            tone(109, 58, .15f, .42f, 2.8f, -.31f, .073f, false);
        }
        if (g->rescued > prev.rescued) {
            bell(71, .17f, -.24f, 0);
            bell(76, .15f, 0, .092f);
            bell(83, .14f, .24f, .184f);
        }
        if (g->target != prev.target && g->target >= 0)
            tone(988, -141, .109f, .16f, 0, 0, 0, false);
        if (g->assist != prev.assist || g->formation != prev.formation || g->inertia != prev.inertia ||
            g->priority != prev.priority)
            bell(64 + g->priority * 3, .127f, 0, 0);
        if (g->energy < prev.energy - 37.f)
            bell(76, .14f, 0, .02f);
        if (g->hyper > prev.hyper) {
            tone(65, 560, .29f, 1.45f, 1.65f, 0, 0, false);
            tone(494, -391, .11f, .88f, .51f, -.25f, .056f, false);
        }
        if (!boosting && g->boost < prev.boost)
            tone(131, -88, .127f, .68f, 2.6f, 0, 0, false);
        boosting = g->boost < prev.boost;
        if (g->cold && !prev.cold)
            tone(196, 51, .145f, .32f, .29f, 0, 0, false);
    } else if (!live || !mix.flying || g->time < prev.time) {
        boosting = false;
    }
    mix.flying = live;
    mix.cold = live && g->cold;
    if (live) {
        Vec v = g->vel;
        mix.drive = clamp01(sqrtf(v.x * v.x + v.y * v.y + v.z * v.z) / 310.f);
        prev = *g;
    } else
        mix.drive = 0;
    SDL_UnlockAudioDevice(device);
}
