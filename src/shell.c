#include "shell.h"

/* Desktop shell: desktop presentation and desktop-level hit testing live here,
   separate from kernel boot and device polling. */
extern void gfx_desktop(void);

void shell_draw_desktop(void) {
    gfx_desktop();
}

int shell_hit_test(int mouse_x, int mouse_y) {
    if (mouse_y >= 23 && mouse_x < 11)
        return SHELL_HIT_START;
    if (mouse_x >= 2 && mouse_x < 34 && mouse_y >= 11 && mouse_y <= 16)
        return SHELL_HIT_PROGRAM_MANAGER;
    return SHELL_HIT_NONE;
}
