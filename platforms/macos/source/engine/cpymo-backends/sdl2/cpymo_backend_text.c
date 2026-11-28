#include "../../cpymo/cpymo_prelude.h"
#ifndef DISABLE_STB_TRUETYPE

#include "../../cpymo/cpymo_utils.h"
#include "../../cpymo/cpymo_parser.h"
#include "../../stb/stb_truetype.h"
#include "../include/cpymo_backend_text.h"
#include "../include/cpymo_backend_image.h"
#include "cpymo_import_sdl2.h"
#include <stdlib.h>
#include <memory.h>
#include <math.h>
#include <string.h>
#include <assert.h>

extern stbtt_fontinfo font;

typedef struct {
    float scale;
    int ascent;
    float baseline;
    int width, height;
    float center_x, center_y, ink_left, ink_top, ink_bottom;
    cpymo_backend_image img;
#ifdef CPYMO_MAC_LIBRARY_PREVIEW
    char *utf8;
    size_t utf8_len;
    cpymo_backend_image hd_img;
    int hd_density, hd_w, hd_h;
#endif
} cpymo_backend_text_internal;


void cpymo_backend_font_render(void *out_or_null, int *w, int *h, cpymo_str text, float scale, float baseline);

error_t cpymo_backend_text_create(
    cpymo_backend_text *out,
    float *out_width,
    cpymo_str utf8_string,
    float single_character_size_in_logical_screen)
{
    cpymo_str text = utf8_string;
    if (text.len == 0) 
        return CPYMO_ERR_INVALID_ARG;

    cpymo_backend_text_internal *t = 
        (cpymo_backend_text_internal *)malloc(sizeof(cpymo_backend_text_internal));
    if (t == NULL) return CPYMO_ERR_OUT_OF_MEM;

    t->scale = stbtt_ScaleForPixelHeight(&font, single_character_size_in_logical_screen);
    stbtt_GetFontVMetrics(&font, &t->ascent, NULL, NULL);
    t->baseline = t->scale * t->ascent;

    cpymo_backend_font_render(NULL, &t->width, &t->height, text, t->scale, t->baseline);
    
    assert(t->width > 0 && t->height > 0);

    t->height += 8; // MAGIC FOR MORE MEMORY
    t->width += 4;  // MAGIC FOR EDGE CLAMP
    
    void *screen = malloc(t->width * t->height);
    if (screen == NULL) {
        free(t);
        return CPYMO_ERR_OUT_OF_MEM;
    }

    memset(screen, 0, t->width * t->height);

    int w = t->width, h = t->height;
    cpymo_backend_font_render(screen, &w, &h, text, t->scale, t->baseline);

    int left = t->width, right = -1, top = t->height, bottom = -1;
    for (int y = 0; y < t->height; ++y) for (int x = 0; x < t->width; ++x) {
        if (((unsigned char *)screen)[y * t->width + x] <= 16) continue;
        if (x < left) left = x;
        if (x > right) right = x;
        if (y < top) top = y;
        if (y > bottom) bottom = y;
    }
    t->ink_left = right < left ? 0.0f : (float)left;
    t->ink_top = bottom < top ? 0.0f : (float)top;
    t->ink_bottom = bottom < top ? t->baseline : (float)(bottom + 1);
    t->center_x = right < left ? w * .5f : (left + right + 1) * .5f;
    t->center_y = bottom < top ? -t->baseline * .35f : (top + bottom + 1) * .5f - t->baseline;

    void *screen2 = malloc(t->width * t->height * 4);
    if (screen2 == NULL) {
        free(screen);
        free(t);
        return CPYMO_ERR_OUT_OF_MEM;
    }

    memset(screen2, 255, t->width * t->height * 4);

    cpymo_utils_attach_mask_to_rgba(screen2, screen, t->width, t->height);
    free(screen);

    error_t err = cpymo_backend_image_load(&t->img, screen2, t->width, t->height, cpymo_backend_image_format_rgba);
    if (err != CPYMO_ERR_SUCC) {
        free(screen2);
        free(t);
        return CPYMO_ERR_UNKNOWN;
    }

#ifdef CPYMO_MAC_LIBRARY_PREVIEW
    t->hd_img = NULL;
    t->hd_density = 0;
    t->utf8_len = (size_t)text.len;
    t->utf8 = malloc(t->utf8_len + 1);
    if (t->utf8) {
        memcpy(t->utf8, text.begin, t->utf8_len);
        t->utf8[t->utf8_len] = 0;
    }
#endif
    *out = t;
    *out_width = (float)w;

    return CPYMO_ERR_SUCC;
}

void cpymo_macos_text_ink_y(cpymo_backend_text text, float *top, float *bottom)
{
    const cpymo_backend_text_internal *t = (const cpymo_backend_text_internal *)text;
    *top = t->ink_top - t->baseline;
    *bottom = t->ink_bottom - t->baseline;
}

void cpymo_macos_text_center(cpymo_backend_text text, float *x, float *y)
{
    const cpymo_backend_text_internal *t = (const cpymo_backend_text_internal *)text;
    *x = t->center_x;
    *y = t->center_y;
}

#ifdef CPYMO_MAC_LIBRARY_PREVIEW
extern SDL_Renderer *renderer;

static void cpymo_mac_prepare_hd_text(cpymo_backend_text_internal *t, int d)
{
    if (t->hd_density == d || !t->utf8) return;
    t->hd_density = d;
    if (t->hd_img) {
        cpymo_backend_image_free(t->hd_img);
        t->hd_img = NULL;
    }
    const int w = t->width * d, h = t->height * d;
    if (w <= 0 || h <= 0 || (size_t)w * h > 8000000) return;
    int max_w = w, max_h = h;
    const size_t n = (size_t)w * h;
    unsigned char *mask = calloc(n, 1), *rgba = malloc(n * 4);
    if (!mask || !rgba) { free(mask); free(rgba); return; }
    cpymo_backend_font_render(mask, &max_w, &max_h, cpymo_str_pure(t->utf8),
        t->scale * d, t->baseline * d);
    memset(rgba, 255, n * 4);
    cpymo_utils_attach_mask_to_rgba(rgba, mask, w, h);
    free(mask);
    if (cpymo_backend_image_load(&t->hd_img, rgba, w, h, cpymo_backend_image_format_rgba)) {
        free(rgba);
        t->hd_img = NULL;
        return;
    }
    t->hd_w = w; t->hd_h = h;
}

static void cpymo_mac_draw_ui_text_pixels(cpymo_backend_text_internal *t,
    float x, float y, cpymo_color c, float alpha, enum cpymo_backend_image_draw_type type)
{
    float sx, sy;
    SDL_RenderGetScale(renderer, &sx, &sy);
    float scale = fmaxf(sx, sy);
    float capped = fminf(4.0f, scale - .001f);
    int density = capped > 1 ? (int)ceilf(capped) : 1;
    if (density > 1) cpymo_mac_prepare_hd_text(t, density);
    const bool hd = density > 1 && t->hd_img && t->hd_density == density;
    cpymo_backend_image img = hd ? t->hd_img : t->img;
    const int w = hd ? t->hd_w : t->width, h = hd ? t->hd_h : t->height;
    if (sx > 0) x = roundf(x * sx) / sx;
    if (sy > 0) y = roundf(y * sy) / sy;
    SDL_SetTextureColorMod((SDL_Texture *)img, c.r, c.g, c.b);
    cpymo_backend_image_draw(x,y,t->width,t->height,img,0,0,w,h,alpha,type);
}

void cpymo_macos_text_draw_ui(cpymo_backend_text text, float x, float baseline,
    cpymo_color c, float alpha, enum cpymo_backend_image_draw_type type, bool shadow)
{
    cpymo_backend_text_internal *t = (cpymo_backend_text_internal *)text;
    if (shadow) {
        cpymo_color sh = cpymo_color_inv(c);
        cpymo_mac_draw_ui_text_pixels(t,x+1,baseline-t->baseline+1,sh,alpha,type);
    }
    cpymo_mac_draw_ui_text_pixels(t,x,baseline-t->baseline,c,alpha,type);
}

void cpymo_macos_text_draw_plain_at_ink_origin(cpymo_backend_text text, float x, float y)
{
    cpymo_backend_text_internal *t = (cpymo_backend_text_internal *)text;
    cpymo_mac_draw_ui_text_pixels(t,x-t->ink_left,y-t->ink_top,cpymo_color_white,1,
        cpymo_backend_image_draw_type_ui_element);
}
#endif

void cpymo_backend_text_free(cpymo_backend_text t)
{
    cpymo_backend_text_internal *tt = (cpymo_backend_text_internal *)t;
#ifdef CPYMO_MAC_LIBRARY_PREVIEW
    if (tt->hd_img) cpymo_backend_image_free(tt->hd_img);
    free(tt->utf8);
#endif
    cpymo_backend_image_free(tt->img);
    free(t);
}

void cpymo_backend_text_draw(
    cpymo_backend_text text,   
    float x, float y_baseline,
    cpymo_color col, float alpha,
    enum cpymo_backend_image_draw_type draw_type)
{
    cpymo_backend_text_internal *t = (cpymo_backend_text_internal *)text;

#ifdef CPYMO_MAC_LIBRARY_PREVIEW
    if (draw_type == cpymo_backend_image_draw_type_ui_element) {
        float sx, sy;
        SDL_RenderGetScale(renderer,&sx,&sy);
        if (fmaxf(sx,sy) > 1.001f) {
            cpymo_macos_text_draw_ui(text,x,y_baseline,col,alpha,draw_type,true);
            return;
        }
    }
    if (draw_type == cpymo_backend_image_draw_type_text_say ||
        draw_type == cpymo_backend_image_draw_type_text_text) {
        cpymo_macos_text_draw_ui(text, x, y_baseline, col, alpha, draw_type, true);
        return;
    }
#endif
    SDL_SetTextureColorMod((SDL_Texture *)t->img, 255 - col.r, 255 - col.g, 255 - col.b);
    cpymo_backend_image_draw(
        x + 1,
        y_baseline - t->baseline + 1,
        (float)t->width,
        (float)t->height,
        t->img,
        0,
        0,
        t->width,
        t->height,
        alpha,
        draw_type);

    SDL_SetTextureColorMod((SDL_Texture *)t->img, col.r, col.g, col.b);
    cpymo_backend_image_draw(
        x,
        y_baseline - t->baseline,
        (float)t->width,
        (float)t->height,
        t->img,
        0,
        0,
        t->width,
        t->height,
        alpha,
        draw_type);
}

float cpymo_backend_text_width(cpymo_str t, float single_character_size_in_logical_screen)
{
    float scale = stbtt_ScaleForPixelHeight(&font, single_character_size_in_logical_screen);
    int ascent;
    stbtt_GetFontVMetrics(&font, &ascent, NULL, NULL);
    float baseline = scale * ascent;

    int w, h;
    cpymo_backend_font_render(NULL, &w, &h, t, scale, baseline);

    return (float)w;
}

#endif

#ifdef ENABLE_TEXT_EXTRACT
void cpymo_backend_text_extract(const char *text)
{
#ifdef ENABLE_TEXT_EXTRACT_ANDROID_ACCESSIBILITY
    extern void cpymo_android_text_to_speech(const char *text);

    cpymo_android_text_to_speech(text);
#endif

#ifdef ENABLE_TEXT_EXTRACT_COPY_TO_CLIPBOARD
    SDL_SetClipboardText(text);
#endif
}
#endif
