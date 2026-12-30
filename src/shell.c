#include "shell.h"

/* Desktop shell: desktop presentation and desktop-level hit testing live here,
   separate from kernel boot and device polling. */
extern void gfx_desktop(void);
extern int gfx_active(void);

static unsigned int clouds_rename_stage;
static const char *clouds_names[3] = {
    "and now, the moment you've all been waiting for",
    "we proudly present for your viewing pleasure",
    "The Microsoft Windows 95 Product Team!"
};

int shell_folder_rename(const char *new_name) {
    const char *expected = clouds_names[clouds_rename_stage];
    unsigned int i = 0;
    while (new_name[i] && expected[i] && new_name[i] == expected[i]) i++;
    if (new_name[i] != expected[i]) { clouds_rename_stage = 0; return 0; }
    clouds_rename_stage++;
    if (clouds_rename_stage == 3) { clouds_rename_stage = 0; return 2; }
    return 1;
}

void shell_draw_desktop(void) {
    gfx_desktop();
}

int shell_hit_test(int mouse_x, int mouse_y) {
    if (mouse_y >= 23 && mouse_x < 11)
        return SHELL_HIT_START;
    if (!gfx_active())
        return SHELL_HIT_NONE;
    if (mouse_x >= 1 && mouse_x <= 8 && mouse_y >= 2 && mouse_y <= 5)
        return SHELL_HIT_MY_COMPUTER;
    if (mouse_x >= 1 && mouse_x <= 8 && mouse_y >= 6 && mouse_y <= 9)
        return SHELL_HIT_RECYCLE_BIN;
    if (mouse_x >= 10 && mouse_x <= 17 && mouse_y >= 2 && mouse_y <= 5)
        return SHELL_HIT_PAINT;
    if (mouse_x >= 10 && mouse_x <= 17 && mouse_y >= 6 && mouse_y <= 9)
        return SHELL_HIT_NOTEPAD;
    if (mouse_x >= 10 && mouse_x <= 17 && mouse_y >= 10 && mouse_y <= 13)
        return SHELL_HIT_NEW_FOLDER;
    if (mouse_x >= 2 && mouse_x <= 8 && mouse_y >= 15 && mouse_y <= 18)\n        return SHELL_HIT_INTERNET_EXPLORER;\n    if (mouse_x >= 10 && mouse_x <= 17 && mouse_y >= 15 && mouse_y <= 18)\n        return SHELL_HIT_NEWS;\n    if (mouse_x >= 1 && mouse_x <= 8 && mouse_y >= 11 && mouse_y <= 14)
        return SHELL_HIT_PROGRAM_MANAGER;
    return SHELL_HIT_NONE;
}
