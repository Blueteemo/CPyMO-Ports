/* Real release backend + widgets, with only physical SDL key state controlled. */
#include <SDL/SDL.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cpymo/cpymo_engine.h"
#include "cpymo/cpymo_config_ui.h"
#include "cpymo/cpymo_list_ui.h"
#include "cpymo/cpymo_save_global.h"
#include "cpymo/cpymo_movie.h"
#include "cpymo-backends/sdl1/cpymo_s60_app.h"

extern cpymo_engine engine;
extern SDL_Surface *framebuffer;
extern error_t cpymo_backend_font_init(const char *);
extern void cpymo_backend_font_free(void);
static Uint8 keys[SDLK_LAST];
static bool movie_finished;
static int movie_starts;

int __wrap_cpymo_s60_movie_start(const char *path)
{
    assert(strstr(path, "/video/probe.mp4"));
    ++movie_starts;
    return 0;
}

int __wrap_cpymo_s60_movie_result(int *status)
{
    if (!movie_finished) return 0;
    *status = 0;
    return 1;
}

Uint8 *__wrap_SDL_GetKeyState(int *count)
{
    if (count) *count = SDLK_LAST;
    return keys;
}

static void event(SDLKey key, bool down)
{
    keys[key] = down;
    cpymo_s60_input_key_event(key, down);
}

static void tap(SDLKey key) { event(key, true); event(key, false); }

static void step(float dt)
{
    bool redraw = false;
    assert(cpymo_engine_update(&engine, dt, &redraw) == CPYMO_ERR_SUCC);
}

static size_t selection(void)
{
    return cpymo_list_ui_encode_uint_node_dec(cpymo_list_ui_get_current_selected_const(&engine));
}

static void expect_tap(SDLKey key, size_t expected)
{
    tap(key);
    step(0.016f);
    assert(selection() == expected);
}

int main(void)
{
    assert(SDL_Init(SDL_INIT_VIDEO) == 0);
    framebuffer = SDL_CreateRGBSurface(SDL_SWSURFACE, 320, 240, 16,
        0xf800, 0x07e0, 0x001f, 0);
    assert(framebuffer);
    assert(cpymo_backend_font_init(NULL) == CPYMO_ERR_SUCC);
    engine.gameconfig.imagesize_w = 320;
    engine.gameconfig.imagesize_h = 240;
    engine.gameconfig.fontsize = 16;
    engine.gameconfig.textspeed = 3;
    memcpy(engine.gameconfig.platform, "s60v3", 6);
    engine.assetloader.gamedir = ".";
    engine.assetloader.game_config = &engine.gameconfig;
    cpymo_s60_input_reset();
    assert(cpymo_config_ui_enter(&engine) == CPYMO_ERR_SUCC);

    expect_tap(SDLK_DOWN, 1);
    tap(SDLK_DOWN); tap(SDLK_DOWN);
    step(0.016f); assert(selection() == 2);
    step(0.016f); assert(selection() == 3);
    step(0.016f); assert(selection() == 3);
    puts("PASS: short tap and consecutive taps, no duplicate movement");

    tap(SDLK_UP); tap(SDLK_DOWN); tap(SDLK_UP);
    step(0.016f); assert(selection() == 2);
    step(0.016f); assert(selection() == 3);
    step(0.016f); assert(selection() == 2);
    expect_tap(SDLK_8, 3);
    expect_tap(SDLK_KP2, 2);
    expect_tap(SDLK_b, 3);
    expect_tap(SDLK_t, 2);
    puts("PASS: ordered opposite directions, numeric keypad and E63 aliases");

    event(SDLK_DOWN, true);
    event(SDLK_DOWN, true); event(SDLK_DOWN, true);
    step(0.016f); assert(selection() == 3);
    for (int i = 0; i < 4; ++i) { step(0.1f); assert(selection() == 3); }
    step(0.1f); assert(selection() == 4);
    step(0.05f); assert(selection() == 5);
    event(SDLK_DOWN, false); step(0.016f);
    assert(selection() == 5);
    puts("PASS: immediate first press; 500/50 ms repeat; duplicate OS downs ignored");

    /* Exercise queue growth and wraparound beyond SDL's usual event batch. */
    for (int i = 0; i < 1000; ++i) tap(SDLK_DOWN);
    for (int i = 0; i < 1000; ++i) {
        step(0.001f);
        assert(selection() == (size_t)((6 + i) % 7));
    }
    step(0.016f); assert(selection() == 4);
    puts("PASS: 1000 queued taps retained in order, no counter/queue overflow");

    expect_tap(SDLK_UP, 3);
    const unsigned speed = engine.gameconfig.textspeed;
    tap(SDLK_RIGHT); tap(SDLK_RIGHT);
    step(0.016f); assert(engine.gameconfig.textspeed == (speed + 1) % 6);
    step(0.016f); assert(engine.gameconfig.textspeed == (speed + 2) % 6);
    tap(SDLK_LEFT); step(0.016f);
    assert(engine.gameconfig.textspeed == (speed + 1) % 6);
    tap(SDLK_5); step(0.016f);
    assert(engine.gameconfig.textspeed == (speed + 2) % 6);
    step(0.016f);
    assert(cpymo_save_config_save(&engine) == CPYMO_ERR_SUCC);
    engine.gameconfig.textspeed = 0;
    assert(cpymo_save_config_load(&engine) == CPYMO_ERR_SUCC);
    assert(engine.gameconfig.textspeed == (speed + 2) % 6);
    puts("PASS: settings left/right/confirm, persist and reload");

    tap(SDLK_DOWN); tap(SDLK_5);
    cpymo_ui_exit(&engine);
    assert(cpymo_config_ui_enter(&engine) == CPYMO_ERR_SUCC);
    step(0.016f); assert(selection() == 0);
    puts("PASS: opening/closing a modal drops stale pending actions");

    tap(SDLK_DOWN);
    cpymo_s60_input_focus(false);
    tap(SDLK_DOWN);
    assert(!cpymo_input_snapshot().down);
    cpymo_s60_input_focus(true);
    step(0.016f); assert(selection() == 0);
    expect_tap(SDLK_DOWN, 1);
    puts("PASS: focus loss clears queued keys; focus return accepts fresh taps");

    tap(SDLK_5); tap(SDLK_DOWN);
    cpymo_s60_input_reset();
    step(0.016f); assert(selection() == 1);
    event(SDLK_DOWN, true);
    cpymo_s60_input_reset(); /* Returning with a key held must not press again. */
    step(0.016f); assert(selection() == 1);
    event(SDLK_DOWN, false); step(0.016f);
    expect_tap(SDLK_DOWN, 2);
    puts("PASS: reset/movie handoff drops pending taps and suppresses held entry key");

    cpymo_s60_latch_cancel_key();
    step(0.016f);
    assert(cpymo_ui_enabled(&engine));
    step(0.016f);
    assert(!cpymo_ui_enabled(&engine));
    puts("PASS: existing cancel-on-release behavior retained");

    assert(cpymo_config_ui_enter(&engine) == CPYMO_ERR_SUCC);
    event(SDLK_DOWN, true); step(0.016f); assert(selection() == 1);
    tap(SDLK_UP); step(0.6f); assert(selection() == 0);
    event(SDLK_DOWN, false); step(0.016f); assert(selection() == 0);
    puts("PASS: a fresh opposite-direction tap takes priority over held repeat");

    assert(cpymo_movie_play(&engine, cpymo_str_pure("probe")) == CPYMO_ERR_SUCC);
    step(0.016f); assert(movie_starts == 1);
    tap(SDLK_DOWN); tap(SDLK_5); tap(SDLK_DOWN);
    movie_finished = true;
    step(0.016f);
    assert(cpymo_s60_movie_take_time_reset());
    step(0.016f); assert(selection() == 0);
    puts("PASS: actual movie UI return clears pending actions and restores parent UI");

    /* The left softkey remains a menu action while a game interpreter exists. */
    engine.interpreter = (cpymo_interpreter *)&movie_starts;
    tap(SDLK_SPACE);
    cpymo_input softkey = cpymo_input_snapshot();
    assert(softkey.menu && !softkey.ok && !softkey.pressed.ok);
    assert(!cpymo_input_snapshot().menu);
    engine.interpreter = NULL;
    puts("PASS: short in-game softkey opens menu without confirming or advancing");
    cpymo_ui_exit(&engine);

    cpymo_s60_input_reset();
    cpymo_backend_font_free();
    SDL_FreeSurface(framebuffer);
    SDL_Quit();
    return 0;
}
