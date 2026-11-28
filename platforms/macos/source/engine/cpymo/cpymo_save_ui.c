#include "cpymo_prelude.h"
#include "cpymo_save_ui.h"
#include "cpymo_engine.h"
#include "cpymo_list_ui.h"
#include "cpymo_save.h"
#include "cpymo_msgbox_ui.h"
#include "cpymo_localization.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include "cpymo_mac_ui_text.h"

#ifndef CPYMO_MAX_SAVES
#define CPYMO_MAX_SAVES 31
#endif

typedef struct {
	cpymo_backend_text text, body[2], date;
#ifdef ENABLE_TEXT_EXTRACT
	char *orginal_text;
#endif
	bool is_empty_save;
} cpymo_save_ui_item;

typedef struct {
	cpymo_save_ui_item items[CPYMO_MAX_SAVES];
	bool is_load_ui;
	float font_size, inset, row_height;
} cpymo_save_ui;

#ifdef DISABLE_AUTOSAVE
const static size_t first_slot = 0;
#else
const static size_t first_slot = 1;
#endif

static void cpymo_save_ui_draw_node(const cpymo_engine *e, const void *node_to_draw, float y)
{
	const cpymo_save_ui *ui = (const cpymo_save_ui *)cpymo_list_ui_data_const(e);
	const cpymo_save_ui_item *item = &ui->items[cpymo_list_ui_encode_uint_node_dec(node_to_draw)];

	const cpymo_color secondary = {214, 222, 239};
	const float x = ui->inset, row = ui->row_height;
	if (item->text) cpymo_backend_text_draw(item->text, x, y + row * .25f, cpymo_color_white, 1, cpymo_backend_image_draw_type_ui_element);
	for (int i = 0; i < 2; ++i) if (item->body[i])
		cpymo_backend_text_draw(item->body[i], x, y + row * (.46f + i * .19f), cpymo_color_white, 1, cpymo_backend_image_draw_type_ui_element);
	if (item->date) cpymo_backend_text_draw(item->date, x, y + row * .87f, secondary, 1, cpymo_backend_image_draw_type_ui_element);
}

static error_t cpymo_save_confirm(cpymo_engine *e, void *data, bool confirm)
{
	if (!confirm) return CPYMO_ERR_SUCC;
	uintptr_t save_id = cpymo_list_ui_encode_uint_node_dec(data);
	error_t err = cpymo_save_write(e, (unsigned short)save_id);

	const cpymo_localization *l = cpymo_localization_get(e);

	char *msg = NULL;
	error_t errstr;
	if (err == CPYMO_ERR_SUCC) 
		errstr = l->save_already_save_to(&msg, (int)save_id);
	else 
		errstr = l->save_failed(&msg, err);
	
	if (errstr != CPYMO_ERR_SUCC) return errstr;

	cpymo_ui_exit(e);

	err = cpymo_msgbox_ui_enter(
		e,
		cpymo_str_pure(msg),
		NULL,
		NULL);

	free(msg);

	return err;
}

static error_t cpymo_save_ui_ok(cpymo_engine *e, void *selected)
{
	cpymo_save_ui *ui = (cpymo_save_ui *)cpymo_list_ui_data(e);

	uintptr_t save_id = cpymo_list_ui_encode_uint_node_dec(selected);

	if (ui->is_load_ui) {
		if (!ui->items[save_id].is_empty_save) {
			cpymo_list_ui_ignore_key_hold_exit_onetime(e);
			return cpymo_save_ui_load_savedata_yesnobox(e, (unsigned short)save_id);
		}
		else return CPYMO_ERR_SUCC;
	}
	else {
		char *msg = NULL;
		const cpymo_localization *l = cpymo_localization_get(e);
		error_t err = l->save_are_you_sure_save_to(&msg, (int)save_id);
		CPYMO_THROW(err);
		err = cpymo_msgbox_ui_enter(
			e,
			cpymo_str_pure(msg),
			&cpymo_save_confirm,
			selected);
		free(msg);
		return err;
	}
}

static void cpymo_save_ui_deleter(cpymo_engine *e, void *ui_data)
{
	cpymo_save_ui *ui = (cpymo_save_ui *)ui_data;

	for (size_t i = 0; i < CPYMO_MAX_SAVES; ++i) {
		if (ui->items[i].text) 
			cpymo_backend_text_free(ui->items[i].text);
		for (int j = 0; j < 2; ++j) if (ui->items[i].body[j]) cpymo_backend_text_free(ui->items[i].body[j]);
		if (ui->items[i].date) cpymo_backend_text_free(ui->items[i].date);
#ifdef ENABLE_TEXT_EXTRACT
		if (ui->items[i].orginal_text) free(ui->items[i].orginal_text);
#endif
	}
}

static void* cpymo_save_ui_get_next(const cpymo_engine *e, const void *ui_data, const void *cur)
{
	uintptr_t i = cpymo_list_ui_encode_uint_node_dec(cur);
	if (i >= CPYMO_MAX_SAVES - 1) 
		return NULL;
	else return cpymo_list_ui_encode_uint_node_enc(i + 1);
}

static void* cpymo_save_ui_get_prev(const cpymo_engine *e, const void *ui_data, const void *cur)
{
	const cpymo_save_ui *ui = (const cpymo_save_ui *)cpymo_list_ui_data_const(e);

	uintptr_t i = cpymo_list_ui_encode_uint_node_dec(cur);
	if (i == (ui->is_load_ui ? 0 : first_slot)) return NULL;
	else return cpymo_list_ui_encode_uint_node_enc(i - 1);
}

#ifdef ENABLE_TEXT_EXTRACT
static error_t cpymo_save_ui_visual_impaired_selection_changed(cpymo_engine *e, void *cur)
{
	if (cur) {
		uintptr_t i = cpymo_list_ui_encode_uint_node_dec(cur);
		const cpymo_save_ui *ui = (const cpymo_save_ui *)cpymo_list_ui_data(e);
		cpymo_backend_text_extract(ui->items[i].orginal_text);
	}
	return CPYMO_ERR_SUCC;
}
#endif

static error_t mac_ui_make_item(cpymo_engine *e, cpymo_save_ui *ui, cpymo_save_ui_item *item, unsigned slot)
{
	cpymo_save_title title = {0};
	char date[24] = {0};
	FILE *save = cpymo_save_open_read(e, slot);
	item->is_empty_save = !save;
	if (save) {
		item->is_empty_save = cpymo_save_load_title(&title, save) != CPYMO_ERR_SUCC ||
			!title.title || !title.say_name || !title.say_text;
		if (!item->is_empty_save) {
			struct stat st;
			struct tm updated;
			if (fstat(fileno(save), &st) == 0 && localtime_r(&st.st_mtime, &updated))
				strftime(date, sizeof(date), "%Y-%m-%d %H:%M", &updated);
		}
		fclose(save);

	}
	const cpymo_localization *l = cpymo_localization_get(e);
	char *heading = NULL;
	const char *chapter = item->is_empty_save ? "" : title.title;
#ifndef DISABLE_AUTOSAVE
	error_t err = slot ? l->save_title(&heading, slot, chapter) : l->save_auto_title(&heading, chapter);
#else
	error_t err = l->save_title(&heading, slot, chapter);
#endif
	const float fontsize = ui->font_size;
	const float width = e->gameconfig.imagesize_w - 2 * ui->inset - 4;
	if (!err) {
		cpymo_str text = cpymo_str_pure(heading);
		err = mac_ui_make_line(&item->text, &text, fontsize, width, true);
	}
	if (!err && !item->is_empty_save) {
		size_t len = strlen(title.say_name) + strlen(title.say_text) + 2;
		char *body = malloc(len);
		if (!body) err = CPYMO_ERR_OUT_OF_MEM;
		else {
			snprintf(body, len, "%s%s%s", title.say_name, *title.say_name ? " " : "", title.say_text);
			cpymo_utils_replace_str_newline_n(body);
			cpymo_str rest = cpymo_str_pure(body);
			for (unsigned i = 0; i < 2 && rest.len && !err; ++i)
				err = mac_ui_make_line(&item->body[i], &rest, fontsize, width, i == 1);
#ifdef ENABLE_TEXT_EXTRACT
			const size_t accessible_len = strlen(heading) + strlen(body) + strlen(date) + 3;
			item->orginal_text = malloc(accessible_len);
			if (item->orginal_text)
				snprintf(item->orginal_text, accessible_len, "%s\n%s\n%s", heading, body, date);
#endif
			free(body);
		}
		if (!err && date[0]) {
			cpymo_str text = cpymo_str_pure(date);
			err = mac_ui_make_line(&item->date, &text, fontsize, width, true);
		}
	}
#ifdef ENABLE_TEXT_EXTRACT
	if (heading && !item->orginal_text)
		item->orginal_text = cpymo_str_copy_malloc(cpymo_str_pure(heading));
#endif
	free(heading);
	free(title.title);
	free(title.say_name);
	free(title.say_text);
	return err;
}

error_t cpymo_save_ui_enter(cpymo_engine *e, bool is_load_ui)
{
	cpymo_save_ui *ui = NULL;
	uintptr_t first = is_load_ui ? 0 : first_slot;
	error_t err = cpymo_list_ui_enter(
		e,
		(void **)&ui,
		sizeof(*ui),
		&cpymo_save_ui_draw_node,
		&cpymo_save_ui_ok,
		&cpymo_save_ui_deleter,
		cpymo_list_ui_encode_uint_node_enc(first),
		&cpymo_save_ui_get_next,
		&cpymo_save_ui_get_prev,
		false,
		3);
	CPYMO_THROW(err);
	
	cpymo_list_ui_enable_loop(e);

#ifdef ENABLE_TEXT_EXTRACT
	cpymo_list_ui_set_selection_changed_callback(e, &cpymo_save_ui_visual_impaired_selection_changed);
	ui->items[0].orginal_text = NULL;
#endif

	ui->is_load_ui = is_load_ui;

	memset(ui->items, 0, sizeof ui->items);
	ui->row_height = e->gameconfig.imagesize_h / 3.0f;
	ui->inset = fminf(16.0f, e->gameconfig.imagesize_w * .045f);
	ui->font_size = fminf(cpymo_gameconfig_font_size(&e->gameconfig), ui->row_height * .18f);
	for (unsigned i = first; i < CPYMO_MAX_SAVES; ++i) {
		err = mac_ui_make_item(e, ui, &ui->items[i], i);
		if (err) { cpymo_ui_exit(e); return err; }
	}

	return CPYMO_ERR_SUCC;
}

static error_t cpymo_save_ui_load_savedata_yesnobox_confirm(
	cpymo_engine *e, void *save_id_x, bool confirm)
{
	if (!confirm) return CPYMO_ERR_SUCC;
	FILE *file = cpymo_save_open_read(e, (unsigned short)(uintptr_t)save_id_x);
	if (file == NULL) return CPYMO_ERR_CAN_NOT_OPEN_FILE;
	error_t err = cpymo_save_load_savedata(e, file);
	fclose(file);
	return err;
}

error_t cpymo_save_ui_load_savedata_yesnobox(cpymo_engine * e, unsigned short save_id)
{
	char *str = NULL;
	error_t err = CPYMO_ERR_SUCC;
	const cpymo_localization *l = cpymo_localization_get(e);

	#ifndef DISABLE_AUTOSAVE
	if (save_id) 
	#endif
	{
		err = l->save_are_you_sure_load(&str, (int)save_id);
		CPYMO_THROW(err);
	}

	err = cpymo_msgbox_ui_enter(
		e,
		cpymo_str_pure(str ? str : l->save_are_you_sure_load_auto_save),
		&cpymo_save_ui_load_savedata_yesnobox_confirm,
		(void *)(uintptr_t)save_id);

	if (str) free(str);

	return err;
}
