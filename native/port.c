#include "interior.h"

int port_id(const App *a) {
    return SDL_clamp(a->page == FLIGHT ? a->mission : a->p.port, 0, 2);
}

void port_save(App *a) {
    if (!a->preview)
        save_profile(a);
}

void port_key(App *a, SDL_Keycode key) {
    if (a->port_ui == DECK_ATLAS) {
        directory_key(a, key);
        return;
    }
    if (key == SDLK_ESCAPE) {
        a->port_ui = 0;
        a->port_row = 0;
        audio_event(SOUND_RETRACT);
    } else if (a->port_ui == 1)
        dispatch_key(a, key);
    else if (a->port_ui == 2)
        port_parts_key(a, key);
    else if (a->port_ui == 3)
        port_race_key(a, key);
}

void port_click(App *a, float x, float y) {
    if (a->port_ui == DECK_ATLAS) {
        directory_click(a, x, y);
        return;
    }
    if (a->port_ui == 1 && x >= 272 && x < 1328) {
        if (y >= 294 && y < 418)
            port_key(a, SDLK_1);
        else if (y >= 432 && y < 556)
            port_key(a, SDLK_2);
        else if (y >= 650 && y < 720) {
            if (x >= 764)
                port_key(a, SDLK_RETURN);
            else if (x < 732 && a->p.parcel_to)
                port_key(a, SDLK_x);
        }
    } else if (a->port_ui == 2 && x >= 274 && x < 1326 && y >= 235 && y < 683) {
        int row = (int)(y - 235) / 64;
        if (y < 295 + row * 64) {
            port_key(a, SDLK_1 + row);
            if (x >= 1110)
                port_key(a, SDLK_RETURN);
        }
    }
}

void port_draw(const App *a) {
    if (a->port_ui == DECK_ATLAS) {
        directory_draw(a);
        return;
    }
    if (a->port_ui == 1)
        dispatch_draw(a);
    else if (a->port_ui == 2)
        port_parts_draw(a);
    else if (a->port_ui == 3)
        port_race_draw(a);
    if (a->save_error)
        text(640, 22, 20, 0xffab6aff, english ? "Unable to save" : "保存できません");
}
