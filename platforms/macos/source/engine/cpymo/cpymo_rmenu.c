#include "cpymo_prelude.h"
#include "cpymo_rmenu.h"
#include "cpymo_engine.h"
#include "cpymo_config_ui.h"
#include "cpymo_msgbox_ui.h"
#include "cpymo_save_ui.h"
#include "cpymo_save.h"
#include "cpymo_localization.h"
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

extern void cpymo_macos_text_draw_plain_at_ink_origin(cpymo_backend_text,float,float);
extern bool cpymo_macos_menu_skin_band(const cpymo_assetloader *,int *,int *,int *,int *);

#ifdef __3DS__
extern bool fill_screen_enabled;
const extern bool fill_screen;
const extern bool enhanced_3ds_display_mode;
#endif

#ifdef ENABLE_TEXT_EXTRACT_ANDROID_ACCESSIBILITY
#include "../cpymo-backends/android/app/src/main/cpp/include/cpymo_android.h"
#endif

typedef struct {
	cpymo_backend_image bg;
	int bg_w, bg_h;

	cpymo_select_img menu;
	cpymo_wait menu_waiter;

	cpymo_key_hold touch;
	float bg_zoom_out;

	bool alive;
    float panel[4], clock_elapsed;
    cpymo_backend_text clock;
    char clock_label[6];
    int skin_top, skin_bottom, skin_sample, skin_body_end;
} cpymo_rmenu;

static void cpymo_rmenu_refresh_clock(cpymo_engine *e, cpymo_rmenu *r)
{
    const time_t now = time(NULL);
    struct tm local;
    char label[6] = "--:--";
    if (localtime_r(&now, &local)) strftime(label, sizeof(label), "%H:%M", &local);
    if (!strcmp(r->clock_label, label)) return;
    cpymo_backend_text next = NULL;
    float width;
    const float size = roundf(e->gameconfig.imagesize_h / 24.0f);
    if (cpymo_backend_text_create(&next, &width, cpymo_str_pure(label), size)) return;
    if (r->clock) cpymo_backend_text_free(r->clock);
    r->clock = next;
    memcpy(r->clock_label, label, sizeof(label));
    cpymo_engine_request_redraw(e);
}

static error_t cpymo_rmenu_update(cpymo_engine *e, void *ui_data, float dt)
{
	cpymo_rmenu *r = (cpymo_rmenu *)ui_data;

	if (CPYMO_INPUT_JUST_RELEASED(e, cancel) || CPYMO_INPUT_JUST_RELEASED(e, game_menu)) {
		cpymo_ui_exit(e);
		return CPYMO_ERR_SUCC;
	}
    r->clock_elapsed += dt;
    if (r->clock_elapsed >= 1.0f) {
        r->clock_elapsed = 0;
        cpymo_rmenu_refresh_clock(e, r);
    }
	enum cpymo_key_hold_result result = cpymo_key_hold_update(
		e, &r->touch, dt, e->input.mouse_button);
	if (result == cpymo_key_hold_result_just_hold) {
		cpymo_ui_exit(e);
		return CPYMO_ERR_SUCC;
	}

	if (r->alive) {
		error_t err = cpymo_wait_update(&r->menu_waiter, e, dt);
		CPYMO_THROW(err);

		if (r->alive) {
			err = cpymo_select_img_update(e, &r->menu, dt);
			CPYMO_THROW(err);
		}
	}

	return CPYMO_ERR_SUCC;
}

static void cpymo_rmenu_draw(const cpymo_engine *e, const void *ui_data)
{
	const cpymo_rmenu *r = (const cpymo_rmenu *)ui_data;

	cpymo_bg_draw(e);
	cpymo_scroll_draw(&e->scroll);

	#ifdef __3DS__
	if (fill_screen && !enhanced_3ds_display_mode)
		fill_screen_enabled = false;
	#endif

    const float *p = r->panel;
    const float scale = p[2] / r->bg_w;
    const float top = roundf(r->skin_top * scale);
    const float bottom = roundf((r->bg_h - r->skin_bottom) * scale);
    const float mid = p[3] - top - bottom;
    const enum cpymo_backend_image_draw_type type = cpymo_backend_image_draw_type_ui_element_bg;
    if (r->bg && r->skin_top && mid > 0 && top > 0 && bottom > 0) {
        cpymo_backend_image_draw(p[0], p[1], p[2], top, r->bg,
            0, 0, r->bg_w, r->skin_top, 1, type);
        cpymo_backend_image_draw(p[0], p[1]+top, p[2], mid, r->bg,
            0, r->skin_sample, r->bg_w, 1, 1, type);
        cpymo_backend_image_draw(p[0], p[1]+top+mid, p[2], bottom, r->bg,
            0, r->skin_bottom, r->bg_w, r->bg_h-r->skin_bottom, 1, type);
    } else if (r->bg) {
        /* Keep all artwork visible, without distortion, inside the menu. */
        const float fit = fminf(scale, p[3] / r->bg_h);
        const float w = roundf(r->bg_w*fit), h = roundf(r->bg_h*fit);
        if (w < p[2] || h < p[3])
            cpymo_backend_image_fill_rects(p,1,cpymo_color_black,.78f,type);
        cpymo_backend_image_draw(p[0]+roundf((p[2]-w)*.5f),
            p[1]+roundf((p[3]-h)*.5f),w,h,r->bg,0,0,r->bg_w,r->bg_h,1,type);
        cpymo_backend_image_fill_rects(p,1,cpymo_color_black,.26f,type);
    } else cpymo_backend_image_fill_rects(p,1,cpymo_color_black,.75f,type);
    if (r->clock) {
        const float inset = fmaxf(3, roundf(e->gameconfig.imagesize_h * (16.0f/600.0f)));
        cpymo_macos_text_draw_plain_at_ink_origin(r->clock,p[0]+inset,p[1]+inset);
    }

	cpymo_select_img_draw(&r->menu, e->gameconfig.imagesize_w, e->gameconfig.imagesize_h, false);

	#ifdef __3DS__
	fill_screen_enabled = true;
	#endif
}

static void cpymo_rmenu_delete(cpymo_engine *e, void *ui_data)
{
	cpymo_rmenu *r = (cpymo_rmenu *)ui_data;
	r->alive = false;

	if (r->bg) cpymo_backend_image_free(r->bg);
    if (r->clock) cpymo_backend_text_free(r->clock);

	cpymo_select_img_free(&r->menu);
}

error_t cpymo_rmenu_restart_game(cpymo_engine *e, void *data, bool confirm)
{
	if (!confirm) return CPYMO_ERR_SUCC;
	char *gamedir = 
		cpymo_str_copy_malloc(cpymo_str_pure(e->assetloader.gamedir));
	if (gamedir == NULL) return CPYMO_ERR_OUT_OF_MEM;

	cpymo_engine_free(e);
	error_t err = cpymo_engine_init(e, gamedir);
	free(gamedir);

	return err;
}

static error_t cpymo_rmenu_ok(cpymo_engine *e, int sel, uint64_t hash, bool _)
{
	switch (sel) {
	case 0: cpymo_ui_exit(e); e->say.auto_mode = true; e->say.auto_mode_timer = -1; break;
	case 1: cpymo_ui_exit(e); cpymo_save_ui_enter(e, false); break;
	case 2: cpymo_ui_exit(e); cpymo_save_ui_enter(e, true); break;
	case 3: cpymo_ui_exit(e); e->skipping = true; break;
	case 4: cpymo_say_hidewindow_until_click(e); cpymo_ui_exit(e); break;
	case 5: cpymo_ui_exit(e); cpymo_backlog_ui_enter(e); break;
	case 6: cpymo_ui_exit(e); cpymo_config_ui_enter(e); break;
	case 7: 
		cpymo_ui_exit(e);
		cpymo_msgbox_ui_enter(
			e, 
			cpymo_str_pure(
				cpymo_localization_get(e)->rmenu_restat_game_confirm_message), 
			&cpymo_rmenu_restart_game, 
			NULL);
		break;
	
	case 8: cpymo_ui_exit(e); break;
	default:
		assert(false);
	}

	return CPYMO_ERR_SUCC;
}

static inline float cpymo_rmenu_bg_zoom(
	const cpymo_rmenu *r,
	float font_size)
{
	#ifdef DISABLE_IMAGE_SCALING
	return 1.0f;
	#else
	const size_t menu_items = 9;
	const float menu_item_padding = 2.0f;
	const float menu_padding = 16.0f;
	const float menu_height =
		(menu_item_padding + font_size) * menu_items + 2.0f * menu_padding;

	float zoom_out = (menu_height / r->bg_h);
	if (zoom_out < 1.0f) zoom_out = 1.0f;
	return zoom_out;
	#endif
}

error_t cpymo_rmenu_enter(cpymo_engine *e)
{
	cpymo_rmenu *rmenu = NULL;
	error_t err = cpymo_ui_enter(
		(void **)&rmenu,
		e,
		sizeof(cpymo_rmenu),
		&cpymo_rmenu_update,
		&cpymo_rmenu_draw,
		&cpymo_rmenu_delete);
	CPYMO_THROW(err);

#ifdef ENABLE_TEXT_EXTRACT_ANDROID_ACCESSIBILITY
	cpymo_android_play_sound(SOUND_MENU);
#endif

	rmenu->alive = true;
    rmenu->clock = NULL;
    rmenu->clock_label[0] = '\0';
    rmenu->clock_elapsed = 0;
    rmenu->skin_top = rmenu->skin_bottom = rmenu->skin_sample = rmenu->skin_body_end = 0;
    cpymo_rmenu_refresh_clock(e, rmenu);

	cpymo_key_hold_init(&rmenu->touch, e->input.mouse_button);

	cpymo_select_img_init(&rmenu->menu);
	cpymo_wait_reset(&rmenu->menu_waiter);

	rmenu->bg = NULL;
	err = cpymo_assetloader_load_system_image(
		&rmenu->bg,
		&rmenu->bg_w,
		&rmenu->bg_h,
		cpymo_str_pure("menu"),
		&e->assetloader,
		true);

	if (err != CPYMO_ERR_SUCC) {
		rmenu->bg = NULL;

		if (strcmp(e->gameconfig.platform, "s60v3") == 0) {
			rmenu->bg_w = 240;
			rmenu->bg_h = 144;
		}
		else if (strcmp(e->gameconfig.platform, "s60v5") == 0) {
			rmenu->bg_w = 360;
			rmenu->bg_h = 216;
		}
		else {
			rmenu->bg_w = (int)((float)e->gameconfig.imagesize_w * 0.75f);
			rmenu->bg_h = (int)((float)e->gameconfig.imagesize_h * 0.6f);
		}
	}

	err = cpymo_select_img_configuare_begin(
		&rmenu->menu,
		9,
		cpymo_str_pure(""),
		&e->assetloader,
		&e->gameconfig);
	if (err != CPYMO_ERR_SUCC) {
		cpymo_ui_exit(e);
		return err;
	}

    const float sw = e->gameconfig.imagesize_w, sh = e->gameconfig.imagesize_h;
    const int count = e->select_img.selections ? 6 : 9;
    const float width_limit = sw * .94f, height_limit = floorf(sh * .94f);
    const float requested = cpymo_gameconfig_font_size(&e->gameconfig);
    rmenu->bg_w = rmenu->bg_w > 0 ? rmenu->bg_w : 1;
    rmenu->bg_h = rmenu->bg_h > 0 ? rmenu->bg_h : 1;
    if (rmenu->bg && !cpymo_macos_menu_skin_band(&e->assetloader,
            &rmenu->skin_top, &rmenu->skin_bottom, &rmenu->skin_sample, &rmenu->skin_body_end))
        rmenu->skin_top = rmenu->skin_bottom = rmenu->skin_sample = rmenu->skin_body_end = 0;
    const float zoom = fminf(cpymo_rmenu_bg_zoom(rmenu, requested),
        fminf(width_limit/rmenu->bg_w, height_limit/rmenu->bg_h));
    const float width = fmaxf(1, roundf(rmenu->bg_w * zoom));
    const float header = fmaxf(roundf(sh * .075f),
        rmenu->skin_top ? roundf(rmenu->skin_top * width/rmenu->bg_w) : 0);
    const float top_gap = roundf(sh * (5.0f/600.0f));
    const float bottom_gap = roundf(sh * (16.0f/600.0f));
    const float content_budget = height_limit - header - top_gap - bottom_gap;
    const float font_size = fminf(requested,fmaxf(1,floorf(content_budget/count) - 1.0f));
    const float rows = count * ((int)font_size + 1);
    const float height = fminf(height_limit, fmaxf(roundf(rmenu->bg_h * zoom),
        rows + header + top_gap + bottom_gap + roundf(sh/30.0f)));
    const float left = roundf((sw-width)*.5f), top = roundf((sh-height)*.5f);
    rmenu->panel[0]=left; rmenu->panel[1]=top;
    rmenu->panel[2]=width; rmenu->panel[3]=height;
    rmenu->menu.mac_menu_highlight = true;

	#define RMENU_ITEM(_, TEXT, ENABLED) \
		err = cpymo_select_img_configuare_select_text( \
			&rmenu->menu, \
			&e->assetloader, \
			&e->gameconfig, \
			&e->flags, \
			cpymo_str_pure(TEXT), \
			ENABLED, \
			cpymo_select_img_selection_nohint, \
			0xFFFFFFFFFFFFFFFF, \
			font_size); \
		if (err != CPYMO_ERR_SUCC) { \
			cpymo_ui_exit(e); \
			return err; \
		}

	cpymo_select_img_configuare_set_ok_callback(&rmenu->menu, &cpymo_rmenu_ok);

	const cpymo_localization *l = cpymo_localization_get(e);

	RMENU_ITEM(0, l->rmenu_auto, e->select_img.selections == NULL);
	RMENU_ITEM(1, l->rmenu_save, true);
	RMENU_ITEM(2, l->rmenu_load, true);
	RMENU_ITEM(3, l->rmenu_skip, e->select_img.selections == NULL);
	RMENU_ITEM(4, l->rmenu_hide_window, e->select_img.selections == NULL);
	RMENU_ITEM(5, l->rmenu_backlog, true);
	RMENU_ITEM(6, l->rmenu_config, true)
	RMENU_ITEM(7, l->rmenu_restart, true);
	RMENU_ITEM(8, l->rmenu_back_to_game, true);

    const float xywh[4] = {left, top + header + top_gap,
        width, height - header - top_gap - bottom_gap};

	cpymo_select_img_configuare_end_select_text(
		&rmenu->menu,
		&rmenu->menu_waiter,
		e,
		xywh[0],
		xywh[1],
		xywh[0] + xywh[2],
		xywh[1] + xywh[3],
		cpymo_color_white,
		0,
		false);

    extern void cpymo_macos_center_menu_rows(cpymo_select_img *,float,float);
    float visible_top = top + header, visible_bottom = top + height;
    if (rmenu->skin_top > 1 && rmenu->skin_bottom < rmenu->bg_h) {
        const float scale = width / rmenu->bg_w;
        const float cap_top = roundf(rmenu->skin_top * scale);
        const float cap_bottom = roundf((rmenu->bg_h-rmenu->skin_bottom) * scale);
        visible_top -= cap_top / rmenu->skin_top;
        visible_bottom -= (rmenu->bg_h-rmenu->skin_body_end) * cap_bottom /
            (rmenu->bg_h-rmenu->skin_bottom);
    }
    cpymo_macos_center_menu_rows(&rmenu->menu, visible_top, visible_bottom);
	rmenu->menu.draw_type = cpymo_backend_image_draw_type_ui_element;

	return CPYMO_ERR_SUCC;
}
