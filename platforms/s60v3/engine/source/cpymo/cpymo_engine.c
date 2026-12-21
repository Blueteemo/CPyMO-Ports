#include "cpymo_prelude.h"
#include "cpymo_engine.h"
#include "cpymo_interpreter.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "cpymo_msgbox_ui.h"
#include "cpymo_save_global.h"
#ifdef S60V3
#include "cpymo_save.h"
#include "cpymo_rmenu.h"
#include "../cpymo-backends/sdl1/cpymo_s60_app.h"
#include "../cpymo-backends/sdl1/cpymo_s60_diagnostics.h"
#endif
#include "cpymo_localization.h"

static void cpymo_logo() {
#ifdef S60V3
	if (!cpymo_s60_diagnostics_enabled()) return;
#endif
	static bool logo_printed = false;
	if (logo_printed) return;
	logo_printed = true;

	puts("   __________        __  _______");
	puts("  / ____/ __ \\__  __/  |/  / __ \\");
	puts(" / /   / /_/ / / / / /|_/ / / / /");
	puts("/ /___/ ____/ /_/ / /  / / /_/ /");
	puts("\\____/_/    \\__, /_/  /_/\\____/");
	puts("           /____/");
	puts("");
}

#ifdef S60V3
bool cpymo_engine_s60_uses_legacy_script(const cpymo_gameconfig *config)
{
	return config->scripttype[0] != 'p'
		|| config->scripttype[1] != 'y'
		|| config->scripttype[2] != 'm'
		|| config->scripttype[3] != '\0';
}
#define cpymo_game_uses_legacy_script cpymo_engine_s60_uses_legacy_script
#else
static bool cpymo_game_uses_legacy_script(const cpymo_gameconfig *config)
{
	return config->scripttype[0] != 'p'
		|| config->scripttype[1] != 'y'
		|| config->scripttype[2] != 'm'
		|| config->scripttype[3] != '\0';
}
#endif

#ifdef S60V3
static error_t cpymo_s60_choose_legacy_game(cpymo_engine *e, void *data, bool proceed)
{
	if (proceed) cpymo_s60_open_game_audio();
	else cpymo_s60_request_game_list();
	return CPYMO_ERR_SUCC;
}
static error_t cpymo_s60_legacy_fallback(cpymo_engine *e)
{
	const cpymo_localization *l = cpymo_localization_get(e);
	return cpymo_msgbox_ui_enter_s60_legacy_choice(e, cpymo_str_pure(l->mo2pymo_required),
		&cpymo_s60_choose_legacy_game);
}
#endif

static error_t cpymo_engine_non_pymo_warning(cpymo_engine *e) 
{
#ifdef S60V3
	const int choice = cpymo_s60_native_confirm_legacy_mo();
	if (choice >= 0) {
		e->prev_input = e->input = cpymo_input_snapshot();
		e->ignore_next_mouse_button_flag = e->input.mouse_button;
		if (choice) cpymo_s60_open_game_audio();
		else cpymo_s60_request_game_list();
		return CPYMO_ERR_SUCC;
	}
	return cpymo_s60_legacy_fallback(e);
#else
	const cpymo_localization *l = cpymo_localization_get(e);
	return cpymo_msgbox_ui_enter(
		e, cpymo_str_pure(l->mo2pymo_required), NULL, NULL);
#endif
}

static error_t cpymo_engine_version_warning(cpymo_engine *e) 
{
	const cpymo_localization *l = cpymo_localization_get(e);
	char *out = NULL;
	error_t err = l->pymo_version_not_compatible_message(
			&out, e->gameconfig.engineversion);
	CPYMO_THROW(err);

	err = cpymo_msgbox_ui_enter(
		e,
		cpymo_str_pure(out),
		NULL,
		NULL);
	free(out);

	return err;
}

#ifdef S60V3
error_t cpymo_engine_s60_read_gameconfig(cpymo_gameconfig *out, const char *gamedir)
#else
static error_t cpymo_engine_read_gameconfig(cpymo_gameconfig *out, const char *gamedir)
#endif
{
	const size_t gamedir_strlen = strlen(gamedir);
	char *path = (char *)malloc(gamedir_strlen + 16);
	if (path == NULL) return CPYMO_ERR_OUT_OF_MEM;

	strcpy(path, gamedir);
	strcpy(path + gamedir_strlen, "/gameconfig.txt");
	error_t err = cpymo_gameconfig_parse_from_file(out, path);
	free(path);
	return err;
}

#ifdef S60V3
/* 2 means no preflight was run; -1 means the native prompt failed. */
static error_t cpymo_engine_init_impl(cpymo_engine *out, const char *gamedir,
	const cpymo_gameconfig *loaded_config, int legacy_decision)
#else
error_t cpymo_engine_init(cpymo_engine *out, const char *gamedir)
#endif
{
	cpymo_audio_init(&out->audio);
	error_t err = CPYMO_ERR_SUCC;
#ifdef S60V3
	if (loaded_config) out->gameconfig = *loaded_config;
	else err = cpymo_engine_s60_read_gameconfig(&out->gameconfig, gamedir);
#else
	err = cpymo_engine_read_gameconfig(&out->gameconfig, gamedir);
#endif
	if (err != CPYMO_ERR_SUCC) return err;
#ifdef S60V3
	/* The selector has already dismissed the native prompt on continue.
	 * Without that affirmative choice, leave PCM closed for legacy prompts. */
	if (!cpymo_game_uses_legacy_script(&out->gameconfig) || legacy_decision == 1)
		cpymo_s60_open_game_audio();
	if (cpymo_gameconfig_is_symbian(&out->gameconfig) &&
			out->gameconfig.imagesize_w == 320 && out->gameconfig.imagesize_h == 240)
		out->gameconfig.fontsize = 16;
#endif

	// set default volume for audio system
	{
		float v = cpymo_utils_clamp(out->gameconfig.bgmvolume, 0, 5) * 0.2f;
		cpymo_audio_set_channel_volume(CPYMO_AUDIO_CHANNEL_BGM, &out->audio, v);
		cpymo_audio_set_channel_volume(CPYMO_AUDIO_CHANNEL_SE, &out->audio, v);
		v = cpymo_utils_clamp(out->gameconfig.vovolume, 0, 5) * 0.2f;
		cpymo_audio_set_channel_volume(CPYMO_AUDIO_CHANNEL_VO, &out->audio, v);
	}

	// create asset loader
	err = cpymo_assetloader_init(&out->assetloader, &out->gameconfig, gamedir);
	if (err != CPYMO_ERR_SUCC) return err;

	// create vars
	cpymo_vars_init(&out->vars);

	// create script interpreter
	out->interpreter = (cpymo_interpreter *)malloc(sizeof(cpymo_interpreter));
	if (out->interpreter == NULL) {
		cpymo_assetloader_free(&out->assetloader);
		return CPYMO_ERR_OUT_OF_MEM;
	}

	cpymo_script *boot_script;
	err = cpymo_script_create_bootloader(&boot_script, out->gameconfig.startscript);
	if (err != CPYMO_ERR_SUCC) {
		free(out->interpreter);
		cpymo_vars_free(&out->vars);
		cpymo_assetloader_free(&out->assetloader);
		return err;
	}

	cpymo_interpreter_init(out->interpreter, boot_script, true, NULL);

	// create title
	out->title = (char *)malloc(1);
	if (out->title == NULL) {
		cpymo_interpreter_free(out->interpreter);
		free(out->interpreter);
		cpymo_vars_free(&out->vars);
		cpymo_assetloader_free(&out->assetloader);
		return CPYMO_ERR_OUT_OF_MEM;
	}
	out->title[0] = '\0';

	// init wait
	cpymo_wait_reset(&out->wait);

	// init flash
	cpymo_flash_reset(&out->flash);

	// init fade 
	cpymo_fade_reset(&out->fade);

	// init bg
	cpymo_bg_init(&out->bg);

	// init anime
	cpymo_anime_init(&out->anime);

	// init select_img/select_imgs
	cpymo_select_img_init(&out->select_img);

	// init charas
	cpymo_charas_init(&out->charas);

	// init scroll
	cpymo_scroll_init(&out->scroll);

	// init floating hint
	cpymo_floating_hint_init(&out->floating_hint);

	// init say
	cpymo_say_init(&out->say);

	// init text
	cpymo_text_init(&out->text);

	// init hash flags
	cpymo_hash_flags_init(&out->flags);

	// init ui
	out->ui = NULL;
#ifdef S60V3
    out->restore_file = NULL;
    out->restoring = false;
#endif

	// init backlog
	err = cpymo_backlog_init(&out->backlog);
	if (err != CPYMO_ERR_SUCC) {
		free(out->title);
		cpymo_interpreter_free(out->interpreter);
		free(out->interpreter);
		cpymo_vars_free(&out->vars);
		cpymo_assetloader_free(&out->assetloader);
		return err;
	}

	// states
	out->skipping = false;
	out->redraw = true;
	out->ignore_next_mouse_button_flag = false;

	// default config
	out->config_skip_already_read_only = true;

	// text extract buffer
	#ifdef ENABLE_TEXT_EXTRACT
	out->text_extract_buffer = NULL;
	out->text_extract_buffer_size = 0;
	out->text_extract_buffer_maxsize = 0;
	#endif

	// load config
	err = cpymo_save_config_load(out);
	if (err != CPYMO_ERR_SUCC && err != CPYMO_ERR_CAN_NOT_OPEN_FILE) {
		printf("[Error] Config data broken! %s\n", cpymo_error_message(err));
	}

	// load global save data
	err = cpymo_save_global_load(out);
	if (err != CPYMO_ERR_SUCC && err != CPYMO_ERR_CAN_NOT_OPEN_FILE) {
		printf("[Error] Global save data broken! %s\n", cpymo_error_message(err));
	}

#ifdef S60V3
	cpymo_s60_input_reset();
#endif
	out->input = out->prev_input = cpymo_input_snapshot();
	out->ignore_next_mouse_button_flag = out->input.mouse_button;

	cpymo_logo();

	// checks
	if (cpymo_game_uses_legacy_script(&out->gameconfig)) {
#ifdef S60V3
		if (legacy_decision < 0)
			cpymo_wait_callback_after_seconds(&out->wait, 0, &cpymo_s60_legacy_fallback);
		else if (legacy_decision != 1)
#endif
			cpymo_wait_callback_after_seconds(&out->wait, 0, &cpymo_engine_non_pymo_warning);
	} else if (!cpymo_pymo_version_compatible(
			out->gameconfig.engineversion, cpymo_pymo_version_current)) {
		cpymo_wait_callback_after_seconds(
			&out->wait, 0, 
			&cpymo_engine_version_warning);
	}

	return CPYMO_ERR_SUCC;
}

#ifdef S60V3
error_t cpymo_engine_init(cpymo_engine *out, const char *gamedir)
{
	return cpymo_engine_init_impl(out, gamedir, NULL, 2);
}

error_t cpymo_engine_s60_init_from_list(cpymo_engine *out, const char *gamedir,
	const cpymo_gameconfig *loaded_config, int legacy_decision)
{
	return cpymo_engine_init_impl(out, gamedir, loaded_config, legacy_decision);
}
#endif

void cpymo_engine_free(cpymo_engine *engine)
{
#ifdef S60V3
    cpymo_s60_input_reset();
    if (engine->restore_file) fclose(engine->restore_file);
#endif
	while (engine->ui) cpymo_ui_exit(engine);

	if (engine->assetloader.gamedir) {
		error_t err = cpymo_save_global_save(engine);
		if (err != CPYMO_ERR_SUCC)
			printf("[Error] Can not save global savedata. %s\n", cpymo_error_message(err));

		err = cpymo_save_config_save(engine);
		if (err != CPYMO_ERR_SUCC)
			printf("[Error] Can not save config. %s\n", cpymo_error_message(err));
	}
	
	cpymo_hash_flags_free(&engine->flags);
	cpymo_text_free(&engine->text);
	cpymo_say_free(&engine->say);
	cpymo_backlog_free(&engine->backlog);
	cpymo_floating_hint_free(&engine->floating_hint);
	cpymo_scroll_free(&engine->scroll);
	cpymo_charas_free(&engine->charas);
	cpymo_select_img_free(&engine->select_img);
	cpymo_anime_free(&engine->anime);
	cpymo_bg_free(&engine->bg);
	if (engine->interpreter) {
		cpymo_interpreter_free(engine->interpreter);
		free(engine->interpreter);
	}
	cpymo_vars_free(&engine->vars);
	cpymo_assetloader_free(&engine->assetloader);
	if (engine->title) free(engine->title);
	cpymo_audio_free(&engine->audio);

	#ifdef ENABLE_TEXT_EXTRACT
	if (engine->text_extract_buffer) free(engine->text_extract_buffer);
	#endif
}

bool cpymo_engine_skipping(cpymo_engine *e)
{
	bool skipping = e->input.skip || e->skipping;
	if (e->config_skip_already_read_only) {
		if (!e->say.current_say_is_already_read) {
			e->skipping = false;
			return false;
		}
	}
	return skipping;
}

void cpymo_engine_request_redraw(cpymo_engine *engine)
{
	engine->redraw = true;
}

static error_t cpymo_engine_exit_update(
	struct cpymo_engine *e, void *ui_data, float d)
{ return CPYMO_ERR_NO_MORE_CONTENT; }

void cpymo_engine_exit(cpymo_engine *e)
{
	void *dummy;
	cpymo_ui_enter(
		&dummy, e, 0, 
		&cpymo_engine_exit_update, 
		&cpymo_ui_empty_drawer,
		&cpymo_ui_empty_deleter);
}

#ifdef S60V3
static error_t s60_update_game_shortcuts(cpymo_engine *engine)
{
    if (!engine->interpreter || cpymo_ui_enabled(engine) || engine->restoring)
        return CPYMO_ERR_SUCC;

    if (CPYMO_INPUT_JUST_RELEASED(engine, menu) &&
            (engine->say.active || engine->select_img.save_enabled)) {
        cpymo_say_stop_auto_mode(engine);
        return cpymo_rmenu_enter(engine);
    }
    if (engine->say.active) {
        if (CPYMO_INPUT_JUST_RELEASED(engine, left)) {
            engine->say.hide_window = !engine->say.hide_window;
            cpymo_engine_request_redraw(engine);
        }
        if (CPYMO_INPUT_JUST_RELEASED(engine, toggle_auto)) {
            if (engine->say.auto_mode) {
                cpymo_say_stop_auto_mode(engine);
            } else {
                engine->say.auto_mode = true;
                engine->say.auto_mode_timer = -1;
                cpymo_engine_request_redraw(engine);
            }
        }
    }
    const int volume_step = CPYMO_INPUT_JUST_RELEASED(engine, volume_up) -
        CPYMO_INPUT_JUST_RELEASED(engine, volume_down);
    if (volume_step) {
        const size_t channels[] = {CPYMO_AUDIO_CHANNEL_BGM, CPYMO_AUDIO_CHANNEL_SE, CPYMO_AUDIO_CHANNEL_VO};
        for (size_t i = 0; i < sizeof(channels) / sizeof(*channels); ++i) {
            const float current = cpymo_audio_get_channel_volume(channels[i], &engine->audio);
            cpymo_audio_set_channel_volume(channels[i], &engine->audio,
                cpymo_utils_clampf(current + volume_step * 0.2f, 0.0f, 1.0f));
        }
    }
    return CPYMO_ERR_SUCC;
}

static const float s60_load_fade_seconds = 0.35f;

void cpymo_s60_restore_with_fade(cpymo_engine *engine, FILE *file)
{
    engine->restore_file = file;
    engine->restoring = true;
    engine->restore_at_black = false;
    engine->restore_frames = 0;
    engine->restore_fade = cpymo_tween_create_value(s60_load_fade_seconds, 0.0f, 1.0f);
    cpymo_engine_request_redraw(engine);
}

static error_t s60_update_restore(cpymo_engine *engine, float dt)
{
    if (engine->restore_at_black) {
        FILE *file = engine->restore_file;
        engine->restore_file = NULL;
        engine->restore_at_black = false;
        CPYMO_S60_TRACE("[S60] load fade-out: %u steps.\n", engine->restore_frames);
        const error_t err = cpymo_save_load_savedata(engine, file);
        fclose(file);
        engine->restoring = err == CPYMO_ERR_SUCC;
        engine->restore_frames = 0;
        engine->restore_fade = cpymo_tween_create_value(s60_load_fade_seconds, 1.0f, 0.0f);
        return err;
    }
    engine->restore_fade.current_time += dt;
    if (dt > 0.0f) ++engine->restore_frames;
    if (!cpymo_tween_finished(&engine->restore_fade)) return CPYMO_ERR_SUCC;
    if (engine->restore_file) {
        engine->restore_at_black = true;
        return CPYMO_ERR_SUCC;
    }
    CPYMO_S60_TRACE("[S60] load fade-in: %u steps.\n", engine->restore_frames);
    engine->restoring = false;
    return CPYMO_ERR_SUCC;
}
#endif

error_t cpymo_engine_update(cpymo_engine *engine, float delta_time_sec, bool * redraw)
{
	error_t err = CPYMO_ERR_SUCC;
	*redraw |= engine->redraw; engine->redraw = false;

	engine->prev_input = engine->input;
	engine->input = cpymo_input_snapshot();
#ifdef S60V3
    if (engine->input.s60_input_epoch != engine->prev_input.s60_input_epoch)
        engine->prev_input = engine->input;
    if (!engine->input.s60_input_active) return CPYMO_ERR_SUCC;
#endif

	if (!engine->prev_input.mouse_button && !engine->input.mouse_button)
		engine->ignore_next_mouse_button_flag = false;

	if (engine->skipping) {
		if (engine->input.ok ||
			engine->input.cancel ||
			engine->input.down ||
			engine->input.hide_window ||
			engine->input.left ||
			engine->input.mouse_button ||
			fabs(engine->input.mouse_wheel_delta) > 0 ||
			engine->input.ok ||
			engine->input.right ||
			engine->input.skip ||
			engine->input.up)
			engine->skipping = false;
	}

	if (engine->input.hide_window != engine->prev_input.hide_window)
		cpymo_engine_request_redraw(engine);

#ifdef S60V3
    if (engine->restoring) {
        *redraw = true;
        return s60_update_restore(engine, delta_time_sec);
    }
    err = s60_update_game_shortcuts(engine);
    CPYMO_THROW(err);
#endif

	if (cpymo_ui_enabled(engine))
		err = cpymo_ui_update(engine, delta_time_sec);
	else {

		cpymo_anime_update(
			engine, 
			&engine->anime, 
			delta_time_sec);

		err = cpymo_select_img_update(
			engine, 
			&engine->select_img, 
			delta_time_sec);
		CPYMO_THROW(err);

		err = cpymo_wait_update(
			&engine->wait, 
			engine, 
			delta_time_sec);
		CPYMO_THROW(err);

#ifdef S60V3
		/* A wait callback can open the legacy notice before the first script step. */
		if (cpymo_ui_enabled(engine) || cpymo_s60_game_list_requested()) {
			*redraw = true;
			return CPYMO_ERR_SUCC;
		}
#endif

		if (!cpymo_wait_is_wating(&engine->wait)) {
			if (engine->interpreter)
				err = cpymo_interpreter_execute_step(
					engine->interpreter, engine);
			else return CPYMO_ERR_NO_MORE_CONTENT;

			if (cpymo_wait_is_wating(&engine->wait)) {
				if (err == CPYMO_ERR_NO_MORE_CONTENT) 
					err = CPYMO_ERR_SUCC;
			}

			CPYMO_THROW(err);
		}
	}

	*redraw |= engine->redraw; engine->redraw = false;

	return err;
}

static void cpymo_engine_draw_scene(const cpymo_engine *engine)
{
	if (cpymo_ui_enabled(engine)) {
		cpymo_ui_draw(engine);
		return;
	}

	cpymo_bg_draw(engine);
	cpymo_scroll_draw(&engine->scroll);
	cpymo_charas_draw(engine);
	cpymo_anime_draw(&engine->anime);
	cpymo_select_img_draw(
		&engine->select_img, 
		engine->gameconfig.imagesize_w, 
		engine->gameconfig.imagesize_h,
		engine->gameconfig.grayselected);

	cpymo_floating_hint_draw(&engine->floating_hint);
	cpymo_flash_draw(engine);
	cpymo_bg_draw_transform_effect(engine);
	cpymo_fade_draw(engine);

	cpymo_text_draw(engine);
	cpymo_say_draw(engine);
}

void cpymo_engine_draw(const cpymo_engine *engine)
{
    cpymo_engine_draw_scene(engine);
}

void cpymo_engine_trim_memory(cpymo_engine *e)
{
	extern void cpymo_bg_transfer_operate(cpymo_engine *e);
	cpymo_bg_transfer_operate(e);

	extern void cpymo_charas_gc(cpymo_charas *p, bool trim_memory);
	cpymo_charas_gc(&e->charas, true);

	cpymo_anime_off(&e->anime);

	cpymo_audio_se_stop(e);
	cpymo_audio_vo_stop(e);

	#ifdef ENABLE_TEXT_EXTRACT
	e->text_extract_buffer_size = 0;
	e->text_extract_buffer_maxsize = 0;
	free(e->text_extract_buffer);
	e->text_extract_buffer = NULL;
	#endif
}

#ifdef ENABLE_TEXT_EXTRACT
void cpymo_engine_extract_text(cpymo_engine *e, cpymo_str str)
{
	size_t new_size = e->text_extract_buffer_size + str.len + 1;
	if (e->text_extract_buffer_maxsize < new_size) {
		new_size *= 2;
		char *new_buf = (char *)realloc(e->text_extract_buffer, new_size);
		if (new_buf == NULL) return;
		e->text_extract_buffer = new_buf;
		e->text_extract_buffer_maxsize = new_size;
	}

	memcpy(
		e->text_extract_buffer + e->text_extract_buffer_size, 
		str.begin, str.len);
	e->text_extract_buffer_size += str.len;
}

void cpymo_engine_extract_text_submit(cpymo_engine *e)
{
	e->text_extract_buffer[e->text_extract_buffer_size] = '\0';
	cpymo_backend_text_extract(e->text_extract_buffer);
	e->text_extract_buffer_size = 0;
}

#endif
