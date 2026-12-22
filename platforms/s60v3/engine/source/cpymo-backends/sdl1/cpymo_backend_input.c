#include "../../cpymo/cpymo_prelude.h"
#include "../../cpymo/cpymo_engine.h"
#include "../include/cpymo_backend_input.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <SDL/SDL_events.h>

#ifdef __WII__
#include <gccore.h>
#include <wiiuse/wpad.h>
#endif

extern cpymo_engine engine;
const extern SDL_Surface *framebuffer;

int mouse_wheel = 0;

#ifdef S60V3
#include "cpymo_s60_app.h"
/* Keep physical presses AND releases in order. A release-driven choice must
 * consume OK-up before any later navigation. Never merge queued input with
 * SDL's final held state from the end of the event pump. */
typedef struct { unsigned short key; bool down; } s60_key_event;
static s60_key_event s60_initial_events[32];
static s60_key_event *s60_events = s60_initial_events;
static size_t s60_event_capacity = sizeof(s60_initial_events) / sizeof(*s60_initial_events);
static size_t s60_event_head, s60_event_count;
static bool s60_keys_down[SDLK_LAST];
static bool s60_delivered_keys[SDLK_LAST];
static bool s60_blocked_keys[SDLK_LAST];
static bool s60_input_active = true;
static unsigned long s60_input_epoch = 1;

void cpymo_s60_input_reset(void)
{
    /* Native focus callbacks already run inside the pump. Do not pump again.
     * Discard only keyboard records, leaving quit/resize/focus events intact.
     * Account for discarded key-ups before quarantining still-held keys. */
    SDL_Event pending;
    while (SDL_PeepEvents(&pending, 1, SDL_GETEVENT,
            SDL_EVENTMASK(SDL_KEYDOWN) | SDL_EVENTMASK(SDL_KEYUP)) > 0) {
        const int key = pending.key.keysym.sym;
        if (key >= 0 && key < SDLK_LAST)
            s60_keys_down[key] = pending.type == SDL_KEYDOWN;
    }
    if (s60_events != s60_initial_events) free(s60_events);
    s60_events = s60_initial_events;
    s60_event_capacity = sizeof(s60_initial_events) / sizeof(*s60_initial_events);
    s60_event_head = s60_event_count = 0;
    const Uint8 *keys = SDL_GetKeyState(NULL);
    for (size_t i = 0; i < SDLK_LAST; ++i) {
        s60_blocked_keys[i] = keys[i] != 0 || s60_keys_down[i];
        s60_keys_down[i] = s60_blocked_keys[i];
        s60_delivered_keys[i] = false;
    }
    /* A reset is not a physical key-up. Do not compare snapshots across it. */
    if (++s60_input_epoch == 0) ++s60_input_epoch;
}

void cpymo_s60_input_focus(bool active)
{
    s60_input_active = active;
    cpymo_s60_input_reset();
}

static bool s60_game_key(int key)
{
    switch (key) {
    case SDLK_UP: case SDLK_2: case SDLK_KP2: case SDLK_t:
    case SDLK_DOWN: case SDLK_8: case SDLK_KP8: case SDLK_b:
    case SDLK_LEFT: case SDLK_4: case SDLK_KP4: case SDLK_f:
    case SDLK_RIGHT: case SDLK_6: case SDLK_KP6: case SDLK_h:
    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_5: case SDLK_KP5: case SDLK_g:
    case SDLK_SPACE: case SDLK_LMETA: case SDLK_ESCAPE: case SDLK_MENU:
    case SDLK_0: case SDLK_KP0: case SDLK_m:
    case SDLK_LSHIFT: case SDLK_RSHIFT: case SDLK_LCTRL: case SDLK_RCTRL:
    case SDLK_1: case SDLK_KP1: case SDLK_r:
    case SDLK_3: case SDLK_KP3: case SDLK_y:
    case SDLK_ASTERISK: case SDLK_KP_MULTIPLY: case SDLK_HASH:
        return true;
    default: return false;
    }
}

bool cpymo_s60_input_key_event(int key, bool down)
{
    if (key < 0 || key >= SDLK_LAST) return false;
    const bool was_down = s60_keys_down[key];
    s60_keys_down[key] = down;
    if (s60_blocked_keys[key]) {
        if (!down) s60_blocked_keys[key] = false;
        return false;
    }
    if (!s60_input_active || was_down == down) return false;
    if (!s60_game_key(key)) return true;
    if (s60_event_count == s60_event_capacity) {
        if (s60_event_capacity > (size_t)-1 / (2 * sizeof(*s60_events))) {
            cpymo_s60_input_reset();
            return false;
        }
        const size_t capacity = s60_event_capacity * 2;
        s60_key_event *events = malloc(capacity * sizeof(*events));
        if (!events) {
            fprintf(stderr, "[S60] Not enough memory to retain key transitions.\n");
            cpymo_s60_input_reset();
            return false;
        }
        for (size_t i = 0; i < s60_event_count; ++i)
            events[i] = s60_events[(s60_event_head + i) % s60_event_capacity];
        if (s60_events != s60_initial_events) free(s60_events);
        s60_events = events;
        s60_event_capacity = capacity;
        s60_event_head = 0;
    }
    const size_t tail = (s60_event_head + s60_event_count) % s60_event_capacity;
    s60_events[tail].key = (unsigned short)key;
    s60_events[tail].down = down;
    ++s60_event_count;
    return true;
}

static void s60_delivered_buttons(cpymo_input *x)
{
    const bool *k = s60_delivered_keys;
    x->up = k[SDLK_UP] || k[SDLK_2] || k[SDLK_KP2] || k[SDLK_t];
    x->down = k[SDLK_DOWN] || k[SDLK_8] || k[SDLK_KP8] || k[SDLK_b];
    x->left = k[SDLK_LEFT] || k[SDLK_4] || k[SDLK_KP4] || k[SDLK_f];
    x->right = k[SDLK_RIGHT] || k[SDLK_6] || k[SDLK_KP6] || k[SDLK_h];
    const bool softkey = k[SDLK_SPACE] || k[SDLK_LMETA];
    x->ok = k[SDLK_RETURN] || k[SDLK_KP_ENTER] || k[SDLK_5] ||
        k[SDLK_KP5] || k[SDLK_g] || (!engine.interpreter && softkey);
    x->cancel = k[SDLK_ESCAPE] || k[SDLK_MENU];
    x->menu = softkey || k[SDLK_0] || k[SDLK_KP0] || k[SDLK_m];
    if (engine.say.active && !cpymo_ui_enabled(&engine)) {
        x->ok |= x->cancel;
        x->cancel = false;
    }
    x->hide_window = k[SDLK_LSHIFT] || k[SDLK_RSHIFT];
    x->skip = k[SDLK_LCTRL] || k[SDLK_RCTRL] || k[SDLK_1] || k[SDLK_KP1] || k[SDLK_r];
    x->toggle_auto = k[SDLK_3] || k[SDLK_KP3] || k[SDLK_y];
    x->volume_down = k[SDLK_ASTERISK] || k[SDLK_KP_MULTIPLY];
    x->volume_up = k[SDLK_HASH];
}

static cpymo_input s60_input_snapshot(void)
{
    cpymo_input x, before;
    memset(&x, 0, sizeof(x));
    memset(&before, 0, sizeof(before));
    x.s60_input_epoch = s60_input_epoch;
    x.s60_input_active = s60_input_active;
    if (!s60_input_active) return x;
    s60_delivered_buttons(&before);
    if (s60_event_count) {
        const s60_key_event event = s60_events[s60_event_head];
        s60_event_head = (s60_event_head + 1) % s60_event_capacity;
        --s60_event_count;
        s60_delivered_keys[event.key] = event.down;
        x.queued_navigation = true;
    }
    s60_delivered_buttons(&x);
#define S60_EDGE(KEY) x.event_driven.KEY = true; x.pressed.KEY = !before.KEY && x.KEY
    S60_EDGE(up); S60_EDGE(down); S60_EDGE(left); S60_EDGE(right);
    S60_EDGE(ok); S60_EDGE(cancel); S60_EDGE(menu); S60_EDGE(skip);
    S60_EDGE(hide_window); S60_EDGE(toggle_auto);
    S60_EDGE(volume_down); S60_EDGE(volume_up);
#undef S60_EDGE
    return x;
}
#endif

cpymo_input cpymo_input_snapshot() 
{ 
#ifdef S60V3
    return s60_input_snapshot();
#else
    cpymo_input x;
    memset(&x, 0, sizeof(x));

#if !(defined __WII__ || defined __PSP__)

    Uint8 *keystate = SDL_GetKeyState(NULL);

    x.left = keystate[SDLK_LEFT];
    x.right = keystate[SDLK_RIGHT];
    x.up = keystate[SDLK_UP];
    x.down = keystate[SDLK_DOWN];

    x.ok = 
        keystate[SDLK_RETURN] ||
        keystate[SDLK_KP_ENTER] || 
        keystate[SDLK_SPACE];

    x.cancel = 
        keystate[SDLK_ESCAPE] || 
        keystate[SDLK_MENU];

    x.hide_window = 
        keystate[SDLK_LSHIFT] |
        keystate[SDLK_RSHIFT];

    x.skip = 
        keystate[SDLK_LCTRL] |
        keystate[SDLK_RCTRL];

    int mouse_x, mouse_y;
    Uint8 mouse_button_state = SDL_GetMouseState(&mouse_x, &mouse_y);

    x.mouse_button = (mouse_button_state & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    x.cancel |= (mouse_button_state & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;

    x.mouse_wheel_delta = (int)mouse_wheel;
    mouse_wheel = 0;

    if (framebuffer) {
        x.mouse_position_useable = true;
        x.mouse_x = mouse_x - (framebuffer->w - engine.gameconfig.imagesize_w) / 2;
        x.mouse_y = mouse_y - (framebuffer->h - engine.gameconfig.imagesize_h) / 2;    
    }

#endif
    
#ifdef __WII__
    WPAD_ScanPads();
    u32 pressed = WPAD_ButtonsHeld(0);

    if (pressed & WPAD_BUTTON_A) x.ok |= true;
    if (pressed & (WPAD_BUTTON_B | WPAD_BUTTON_MINUS | WPAD_BUTTON_PLUS)) 
        x.cancel |= true;
    if (pressed & WPAD_BUTTON_UP) x.up |= true;
    if (pressed & WPAD_BUTTON_DOWN) x.down |= true;
    if (pressed & WPAD_BUTTON_LEFT) x.left |= true;
    if (pressed & WPAD_BUTTON_RIGHT) x.right |= true;
    if (pressed & WPAD_BUTTON_1) x.hide_window |= true;
    if (pressed & WPAD_BUTTON_2) x.skip |= true;
    if (pressed & WPAD_BUTTON_HOME) cpymo_engine_exit(&engine);
#endif

#ifdef __PSP__
    static SDL_Joystick *pspctrl = NULL;
    if (pspctrl == NULL) 
        pspctrl = SDL_JoystickOpen(0);
    
    if (pspctrl) {
        x.cancel |= SDL_JoystickGetButton(pspctrl, 0);
        x.ok |= SDL_JoystickGetButton(pspctrl, 1);
        x.cancel |= SDL_JoystickGetButton(pspctrl, 2);
        x.ok |= SDL_JoystickGetButton(pspctrl, 3);
        x.hide_window |= SDL_JoystickGetButton(pspctrl, 4);
        x.skip |= SDL_JoystickGetButton(pspctrl, 5);

        x.down |= SDL_JoystickGetButton(pspctrl, 6);
        x.up |= SDL_JoystickGetButton(pspctrl, 8);
        x.left |= SDL_JoystickGetButton(pspctrl, 7);
        x.right |= SDL_JoystickGetButton(pspctrl, 9);

        Sint16 cx = SDL_JoystickGetAxis(pspctrl, 0),
               cy = SDL_JoystickGetAxis(pspctrl, 1);

        if (cx >= 32000) x.right = true;
        else if (cx < -32000) x.left = true;

        if (cy > 32000) x.down = true;
        else if (cy < -32000) x.up = true;

        if (SDL_JoystickGetButton(pspctrl, 11))
            cpymo_engine_exit(&engine);
    }
#endif

    

    return x;
#endif /* S60V3 */
}



