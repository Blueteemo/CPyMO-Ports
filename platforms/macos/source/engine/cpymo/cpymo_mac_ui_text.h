#pragma once
#include <stdlib.h>
#include <string.h>
static inline cpymo_str mac_ui_take_line(cpymo_str *rest, float fontsize, float width)
{
	cpymo_str line = {rest->begin, 0};
	float used = 0;
	while (rest->len) {
		if (rest->begin[0] == '\n' || rest->begin[0] == '\r') {
			char newline = rest->begin[0];
			++rest->begin;
			--rest->len;
			if (newline == '\r' && rest->len && rest->begin[0] == '\n') {
				++rest->begin;
				--rest->len;
			}
			break;
		}
		cpymo_str tail = *rest;
		cpymo_str ch = cpymo_str_utf8_try_head(&tail);
		float advance = cpymo_backend_text_width(ch, fontsize);
		if (!ch.len || used + advance > width) break;
		used += advance;
		line.len += ch.len;
		*rest = tail;
	}
	return line;
}

static inline error_t mac_ui_make_line(cpymo_backend_text *out, cpymo_str *rest,
	float fontsize, float width, bool final)
{
	cpymo_str original = *rest;
	cpymo_str line = mac_ui_take_line(rest, fontsize, width);
	float advance;
	if (!final || !rest->len)
		return line.len ? cpymo_backend_text_create(out, &advance, line, fontsize) : CPYMO_ERR_SUCC;
	const char *ending = "…";
	const size_t ending_len = strlen(ending);
	float ending_width = cpymo_backend_text_width(cpymo_str_pure(ending), fontsize);
	line = mac_ui_take_line(&original, fontsize, width - ending_width);
	char *display = malloc(line.len + ending_len + 1);
	if (!display) return CPYMO_ERR_OUT_OF_MEM;
	memcpy(display, line.begin, line.len);
	memcpy(display + line.len, ending, ending_len + 1);
	error_t err = cpymo_backend_text_create(out, &advance, cpymo_str_pure(display), fontsize);
	free(display);
	return err;
}
