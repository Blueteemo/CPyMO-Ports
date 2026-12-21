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
static bool s60_menu_key_pending;
static bool s60_cancel_key_pending;

enum s60_press { S60_UP, S60_DOWN, S60_LEFT, S60_RIGHT, S60_OK };
static unsigned char s60_initial_presses[32];
static unsigned char *s60_presses = s60_initial_presses;
static size_t s60_press_capacity = sizeof(s60_initial_presses);
static size_t s60_press_head, s60_press_count;
static bool s60_keys_down[SDLK_LAST];
static bool s60_input_active = true;

void cpymo_s60_input_reset(void)
{
    if (s60_presses != s60_initial_presses) free(s60_presses);
    s60_presses = s60_initial_presses;
    s60_press_capacity = sizeof(s60_initial_presses);
    s60_press_head = s60_press_count = 0;
    s60_menu_key_pending = s60_cancel_key_pending = false;
    const Uint8 *keys = SDL_GetKeyState(NULL);
    for (size_t i = 0; i < SDLK_LAST; ++i) s60_keys_down[i] = keys[i] != 0;
}

void cpymo_s60_input_focus(bool active)
{
    s60_input_active = active;
    cpymo_s60_input_reset();
}

void cpymo_s60_input_key_event(int key, bool down)
{
    if (key < 0 || key >= SDLK_LAST || !s60_input_active) return;
    const bool was_down = s60_keys_down[key];
    s60_keys_down[key] = down;
    if (!down || was_down) return; /* OS repeat is not another physical press. */

    unsigned char action;
    switch (key) {
    case SDLK_UP: case SDLK_2: case SDLK_KP2: case SDLK_t: action = S60_UP; break;
    case SDLK_DOWN: case SDLK_8: case SDLK_KP8: case SDLK_b: action = S60_DOWN; break;
    case SDLK_LEFT: case SDLK_4: case SDLK_KP4: case SDLK_f: action = S60_LEFT; break;
    case SDLK_RIGHT: case SDLK_6: case SDLK_KP6: case SDLK_h: action = S60_RIGHT; break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
    case SDLK_5: case SDLK_KP5: case SDLK_g: action = S60_OK; break;
    case SDLK_SPACE: case SDLK_LMETA:
        if (engine.interpreter) {
            s60_menu_key_pending = true;
            return; /* In-game softkey still opens the menu, even for a short tap. */
        }
        action = S60_OK;
        break;
    default: return;
    }

    if (s60_press_count == s60_press_capacity) {
        if (s60_press_capacity > (size_t)-1 / 2) return;
        const size_t capacity = s60_press_capacity * 2;
        unsigned char *presses = malloc(capacity);
        if (!presses) {
            fprintf(stderr, "[S60] Not enough memory to retain a key press.\n");
            return;
        }
        for (size_t i = 0; i < s60_press_count; ++i)
            presses[i] = s60_presses[(s60_press_head + i) % s60_press_capacity];
        if (s60_presses != s60_initial_presses) free(s60_presses);
        s60_presses = presses;
        s60_press_capacity = capacity;
        s60_press_head = 0;
    }
    s60_presses[(s60_press_head + s60_press_count) % s60_press_capacity] = action;
    ++s60_press_count;
}

static void s60_take_press(cpymo_input *input)
{
    if (!s60_press_count) return;
    const unsigned char action = s60_presses[s60_press_head];
    s60_press_head = (s60_press_head + 1) % s60_press_capacity;
    --s60_press_count;
    input->queued_navigation = true;
    /* One ordered action per update: up/down together must not consume and
     * lose one another in list widgets' mutually exclusive branches. */
#define S60_PRESS(KEY) input->KEY = input->pressed.KEY = true
    switch (action) {
    case S60_UP: S60_PRESS(up); break;
    case S60_DOWN: S60_PRESS(down); break;
    case S60_LEFT: S60_PRESS(left); break;
    case S60_RIGHT: S60_PRESS(right); break;
    case S60_OK: S60_PRESS(ok); break;
    }
#undef S60_PRESS
}

void cpymo_s60_latch_menu_key(void)
{
    s60_menu_key_pending = true;
}

void cpymo_s60_latch_cancel_key(void)
{
    s60_cancel_key_pending = true;
}
#endif

cpymo_input cpymo_input_snapshot() 
{ 
    cpymo_input x;
    memset(&x, 0, sizeof(x));
#ifdef S60V3
    if (!s60_input_active) return x;
#endif

#if !(defined __WII__ || defined __PSP__)

    Uint8 *keystate = SDL_GetKeyState(NULL);
#ifdef S60V3
    x.event_driven.up = x.event_driven.down = true;
    x.event_driven.left = x.event_driven.right = x.event_driven.ok = true;
#endif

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

#ifdef S60V3
    /* E63 printed digits, alongside the numeric keypad and D-pad. */
    x.up |= keystate[SDLK_2] || keystate[SDLK_KP2] || keystate[SDLK_t];
    x.down |= keystate[SDLK_8] || keystate[SDLK_KP8] || keystate[SDLK_b];
    x.left |= keystate[SDLK_4] || keystate[SDLK_KP4] || keystate[SDLK_f];
    x.right |= keystate[SDLK_6] || keystate[SDLK_KP6] || keystate[SDLK_h];
    /* The Symbian SDL cursor map emits Space for the left softkey. */
    const bool left_softkey = keystate[SDLK_SPACE] || keystate[SDLK_LMETA];
    x.ok = keystate[SDLK_RETURN] || keystate[SDLK_KP_ENTER] ||
        keystate[SDLK_5] || keystate[SDLK_KP5] || keystate[SDLK_g] || (!engine.interpreter && left_softkey);
    x.menu = left_softkey || keystate[SDLK_0] || keystate[SDLK_KP0] || keystate[SDLK_m] || s60_menu_key_pending;
    s60_menu_key_pending = false;
    x.cancel |= s60_cancel_key_pending;
    s60_cancel_key_pending = false;
    if (engine.say.active && !cpymo_ui_enabled(&engine)) {
        x.ok |= x.cancel;
        x.cancel = false;
    }
    x.skip |= keystate[SDLK_1] || keystate[SDLK_KP1] || keystate[SDLK_r];
    x.toggle_auto = keystate[SDLK_3] || keystate[SDLK_KP3] || keystate[SDLK_y];
    x.volume_down = keystate[SDLK_ASTERISK] || keystate[SDLK_KP_MULTIPLY];
    x.volume_up = keystate[SDLK_HASH];
    s60_take_press(&x);
#else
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
#endif /* !S60V3: navigation keys must not compete with stale mouse coordinates. */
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
}



