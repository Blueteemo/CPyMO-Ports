#ifndef INCLUDE_CPYMO_BACKEND_INPUT
#define INCLUDE_CPYMO_BACKEND_INPUT

#include <stdbool.h>

#ifdef S60V3
typedef struct {
	bool up, down, left, right, ok, cancel, skip, hide_window;
	bool mouse_button, menu, toggle_auto, volume_down, volume_up;
} cpymo_input_s60_buttons;
#endif

typedef struct {
	float mouse_x;
	float mouse_y;

	bool mouse_position_useable : 1;
	bool mouse_button : 1;

	float mouse_wheel_delta;

	bool up : 1;
	bool down : 1;
	bool left : 1;
	bool right : 1;
	bool ok : 1;
	bool cancel : 1;
	bool skip : 1;
	bool hide_window : 1;
#ifdef S60V3
	bool menu : 1;
	bool toggle_auto : 1;
	bool volume_down : 1;
	bool volume_up : 1;
	/* Ordered transitions; never infer releases across a reset epoch. */
	cpymo_input_s60_buttons pressed, event_driven;
	bool queued_navigation;
	bool s60_input_active;
	unsigned long s60_input_epoch;
#endif
} cpymo_input;

/* Mouse Coord
 *
 * LeftTop - (0, 0)
 * RightBottom - (gameconfig.imagesize.w - 1, gameconfig.imagesize.h - 1)
 *
 * returns true if mouse position is useable.
 * returns false if mouse position is not useable.
 */
cpymo_input cpymo_input_snapshot();

#endif
