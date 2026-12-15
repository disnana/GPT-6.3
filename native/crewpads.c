#include "app.h"

// An unplugged operator should never transfer the other operator's controls.
// Keep slots stable across SDL device index changes, using instance IDs for events.
typedef struct {
    SDL_GameController *controller;
    SDL_JoystickID id;
    Uint32 held;
} CrewPad;

static CrewPad pads[2];
static bool initialized;

static bool connected(const CrewPad *p) {
    return p->controller && SDL_GameControllerGetAttached(p->controller);
}

static void release(CrewPad *p) {
    if (p->controller)
        SDL_GameControllerClose(p->controller);
    *p = (CrewPad){0};
}

static CrewPad *find_pad(SDL_JoystickID id) {
    for (int i = 0; i < 2; ++i)
        if (pads[i].controller && pads[i].id == id)
            return &pads[i];
    return NULL;
}

static void refresh(void) {
    for (int i = 0; i < 2; ++i)
        if (!connected(&pads[i]))
            release(&pads[i]);
    int count = SDL_NumJoysticks();
    for (int i = 0; i < count; ++i) {
        CrewPad *p = pads[0].controller ? &pads[1] : &pads[0];
        if (p->controller)
            break;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (id < 0 || find_pad(id) || !SDL_IsGameController(i))
            continue;
        SDL_GameController *controller = SDL_GameControllerOpen(i);
        if (!controller)
            continue;
        p->controller = controller;
        p->id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
        // Ignore buttons already depressed at connection until their first release.
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX && b < 32; ++b)
            if (SDL_GameControllerGetButton(controller, (SDL_GameControllerButton)b))
                p->held |= 1u << b;
    }
}

void crew_pads_open(void) {
    if (!initialized)
        initialized = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;
    if (initialized)
        refresh();
}

void crew_pads_close(void) {
    if (!initialized)
        return;
    for (int i = 0; i < 2; ++i)
        release(&pads[i]);
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    initialized = false;
}

int crew_pads(void) { return connected(&pads[0]) + connected(&pads[1]); }

void crew_pad_event(const SDL_Event *e) {
    if (!initialized || !e)
        return;
    if (e->type == SDL_CONTROLLERDEVICEADDED || e->type == SDL_CONTROLLERDEVICEREMOVED ||
        e->type == SDL_CONTROLLERDEVICEREMAPPED)
        refresh();
    else if (e->type == SDL_CONTROLLERBUTTONUP && e->cbutton.button < 32) {
        CrewPad *p = find_pad(e->cbutton.which);
        if (p)
            p->held &= ~(1u << e->cbutton.button);
    }
}

SDL_Keycode crew_pad_key(const App *a, const SDL_Event *e) {
    if (!a || !e || e->type != SDL_CONTROLLERBUTTONDOWN || e->cbutton.button >= 32)
        return 0;
    CrewPad *p = find_pad(e->cbutton.which);
    Uint32 bit = 1u << e->cbutton.button;
    if (!p || !connected(p) || (p->held & bit))
        return 0;
    p->held |= bit;
    if (a->page != FLIGHT || a->op || a->walk.active)
        return 0;
    static const SDL_Keycode tactical[SDL_CONTROLLER_BUTTON_MAX] = {[SDL_CONTROLLER_BUTTON_X] = SDLK_TAB,
                                                                    [SDL_CONTROLLER_BUTTON_Y] = SDLK_y,
                                                                    [SDL_CONTROLLER_BUTTON_B] = SDLK_z,
                                                                    [SDL_CONTROLLER_BUTTON_A] = SDLK_m};
    static const SDL_Keycode engineering[SDL_CONTROLLER_BUTTON_MAX] = {[SDL_CONTROLLER_BUTTON_X] = SDLK_5,
                                                                       [SDL_CONTROLLER_BUTTON_Y] = SDLK_6,
                                                                       [SDL_CONTROLLER_BUTTON_B] = SDLK_7,
                                                                       [SDL_CONTROLLER_BUTTON_A] = SDLK_8,
                                                                       [SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] =
                                                                           SDLK_j};
    if (e->cbutton.button >= SDL_CONTROLLER_BUTTON_MAX)
        return 0;
    bool tactics = a->p.seat[1] == 3;
    if (tactics && p == &pads[0])
        return tactical[e->cbutton.button];
    if (a->p.seat[2] == 3 && p == &pads[tactics])
        return engineering[e->cbutton.button];
    return 0;
}
