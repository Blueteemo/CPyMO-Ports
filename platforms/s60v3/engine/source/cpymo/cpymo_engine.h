#ifndef INCLUDE_CPYMO_ENGINE
#define INCLUDE_CPYMO_ENGINE

#include "../cpymo-backends/include/cpymo_backend_input.h"
#include "cpymo_assetloader.h"
#include "cpymo_gameconfig.h"
#include "cpymo_error.h"
#include "cpymo_interpreter.h"
#include "cpymo_vars.h"
#include "cpymo_wait.h"
#include "cpymo_flash.h"
#include "cpymo_fade.h"
#include "cpymo_bg.h"
#include "cpymo_anime.h"
#include "cpymo_select_img.h"
#include "cpymo_charas.h"
#include "cpymo_scroll.h"
#include "cpymo_floating_hint.h"
#include "cpymo_say.h"
#include "cpymo_text.h"
#include "cpymo_hash_flags.h"
#include "cpymo_ui.h"
#include "cpymo_audio.h"
#include "cpymo_backlog.h"
#ifdef S60V3
#include <stdio.h>
#endif

struct cpymo_engine {
	cpymo_gameconfig gameconfig;
	cpymo_assetloader assetloader;
	cpymo_vars vars;
	cpymo_interpreter *interpreter;
	cpymo_input prev_input, input;
	cpymo_wait wait;
	cpymo_flash flash;
	cpymo_fade fade;
#ifdef S60V3
    FILE *restore_file;
    cpymo_tween restore_fade;
    bool restoring;
    bool restore_at_black;
    unsigned restore_frames;
#endif
	cpymo_bg bg;
	cpymo_anime anime;
	cpymo_select_img select_img;
	cpymo_charas charas;
	cpymo_scroll scroll;
	cpymo_floating_hint floating_hint;
	cpymo_say say;
	cpymo_text text;
	cpymo_hash_flags flags;
	struct cpymo_ui *ui;
	cpymo_audio_system audio;
	cpymo_backlog backlog;

	bool skipping;
	char *title;

	bool redraw;
	bool ignore_next_mouse_button_flag;

	bool config_skip_already_read_only;

#ifdef ENABLE_TEXT_EXTRACT
	char *text_extract_buffer;
	size_t text_extract_buffer_size, text_extract_buffer_maxsize;
#endif
};

typedef struct cpymo_engine cpymo_engine;

error_t cpymo_engine_init(cpymo_engine *out, const char *gamedir);
#ifdef S60V3
/* Before leaving the list: negative = native unavailable, 0 = back, 1 = continue.
 * The return value is only meaningful for legacy games. */
error_t cpymo_engine_s60_read_gameconfig(cpymo_gameconfig *out, const char *gamedir);
bool cpymo_engine_s60_uses_legacy_script(const cpymo_gameconfig *config);
error_t cpymo_engine_s60_init_from_list(cpymo_engine *out, const char *gamedir,
	const cpymo_gameconfig *loaded_config, int legacy_decision);
#endif
void cpymo_engine_free(cpymo_engine *engine);
error_t cpymo_engine_update(cpymo_engine *engine, float delta_time_sec, bool *redraw);
void cpymo_engine_draw(const cpymo_engine *engine);
#ifdef S60V3
void cpymo_s60_restore_with_fade(cpymo_engine *, FILE *);
#endif

bool cpymo_engine_skipping(cpymo_engine *engine);

void cpymo_engine_trim_memory(cpymo_engine *e);
void cpymo_engine_request_redraw(cpymo_engine *engine);
void cpymo_engine_exit(cpymo_engine *e);

#ifdef S60V3
#define CPYMO_INPUT_JUST_PRESSED(PENGINE, KEY) \
	((PENGINE)->input.pressed.KEY || \
	 (!(PENGINE)->input.event_driven.KEY && \
	  !(PENGINE)->prev_input.KEY && (PENGINE)->input.KEY))
#else
#define CPYMO_INPUT_JUST_PRESSED(PENGINE, KEY) \
	(!(PENGINE)->prev_input.KEY && (PENGINE)->input.KEY)
#endif

/* Preserve explicit S60 press edges, including consecutive taps whose release
 * happened between updates. Other platforms retain their existing repeat path. */
#ifdef S60V3
#define CPYMO_KEY_PULSE_UPDATE_INPUT(PULSE, DT, ENGINE, KEY) do { \
	if ((ENGINE)->input.event_driven.KEY) \
		cpymo_key_pluse_update_event((PULSE), (DT), (ENGINE)->input.KEY, \
			(ENGINE)->input.pressed.KEY, (ENGINE)->input.queued_navigation); \
	else cpymo_key_pluse_update((PULSE), (DT), (ENGINE)->input.KEY); \
} while (0)
#else
#define CPYMO_KEY_PULSE_UPDATE_INPUT(PULSE, DT, ENGINE, KEY) \
	cpymo_key_pluse_update((PULSE), (DT), (ENGINE)->input.KEY)
#endif

#ifdef S60V3
#define CPYMO_INPUT_JUST_RELEASED(PENGINE, KEY) \
    ((PENGINE)->input.s60_input_epoch == (PENGINE)->prev_input.s60_input_epoch && \
     (PENGINE)->prev_input.KEY && !(PENGINE)->input.KEY && \
     !(PENGINE)->ignore_next_mouse_button_flag)
#else
#define CPYMO_INPUT_JUST_RELEASED(PENGINE, KEY) \
	(PENGINE->prev_input.KEY && !PENGINE->input.KEY && \
	!PENGINE->ignore_next_mouse_button_flag)
#endif

static inline void cpymo_input_ignore_next_mouse_button_event(cpymo_engine *e)
{ e->ignore_next_mouse_button_flag = e->input.mouse_button; }

static inline bool cpymo_input_mouse_moved(cpymo_engine *engine)
{
	if (engine->input.mouse_position_useable && engine->prev_input.mouse_position_useable) {
		return engine->input.mouse_x != engine->prev_input.mouse_x
			|| engine->input.mouse_y != engine->prev_input.mouse_y;
	}
	else {
		return engine->prev_input.mouse_position_useable != engine->input.mouse_position_useable;
	}
}

static inline bool cpymo_input_foward_key_just_pressed(cpymo_engine *e)
{
	return
		CPYMO_INPUT_JUST_PRESSED(e, ok) ||
		CPYMO_INPUT_JUST_PRESSED(e, mouse_button) ||
		CPYMO_INPUT_JUST_PRESSED(e, down) ||
#ifndef S60V3
		CPYMO_INPUT_JUST_PRESSED(e, cancel) ||
#endif
		CPYMO_INPUT_JUST_PRESSED(e, up) ||
		cpymo_engine_skipping(e) ||
		e->input.mouse_wheel_delta < 0;
}

static inline bool cpymo_engine_skip_visual_effect(cpymo_engine *e)
{
#ifdef S60V3
	if (cpymo_gameconfig_is_symbian(&e->gameconfig))
		return e->input.skip || cpymo_engine_skipping(e);
#endif
	return cpymo_input_foward_key_just_pressed(e);
}

static inline bool cpymo_input_foward_key_just_released(cpymo_engine *e)
{
	return
		CPYMO_INPUT_JUST_RELEASED(e, ok) ||
		CPYMO_INPUT_JUST_RELEASED(e, mouse_button) ||
		CPYMO_INPUT_JUST_RELEASED(e, down) ||
#ifndef S60V3
		CPYMO_INPUT_JUST_RELEASED(e, cancel) ||
#endif
		CPYMO_INPUT_JUST_RELEASED(e, up) ||
		cpymo_engine_skipping(e) ||
		e->input.mouse_wheel_delta < 0;
}

#ifdef ENABLE_TEXT_EXTRACT
void cpymo_engine_extract_text(cpymo_engine *e, cpymo_str str);
void cpymo_engine_extract_text_submit(cpymo_engine *e);

static inline void cpymo_engine_extract_text_cstr(cpymo_engine *e, const char *str)
{ cpymo_engine_extract_text(e, cpymo_str_pure(str)); }

#else
#define cpymo_engine_extract_text(A, B)
static inline void cpymo_engine_extract_text_submit(cpymo_engine *e) {}
#define cpymo_engine_extract_text_cstr(A, B)
#endif

#endif

