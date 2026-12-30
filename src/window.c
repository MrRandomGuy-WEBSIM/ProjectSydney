#include "window.h"
#include <stddef.h>

/* The window manager owns the active window's state and close-button routing.
   Applications request a window; they do not draw the outer window frame. */
extern void gfx_window_begin(const char *title);
static const char *active_title;
static int active;

void window_open(const char *title) {
    active_title = title;
    active = 1;
    gfx_window_begin(active_title);
}

int window_close_hit(int mouse_x, int mouse_y) {
    if (!active) return 0;
    if (mouse_y == 0) return mouse_x >= 75;
    return mouse_x >= 75 && mouse_x <= 76 &&
           (mouse_y == 2 || mouse_y == 3);
}

int window_is_open(void) {
    return active;
}

void window_close(void) {
    active = 0;
    active_title = NULL;
}
