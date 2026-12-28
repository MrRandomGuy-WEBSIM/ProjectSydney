#ifndef SYDNEY_SHELL_H
#define SYDNEY_SHELL_H
enum {
    SHELL_HIT_NONE = 0,
    SHELL_HIT_START = 1,
    SHELL_HIT_PROGRAM_MANAGER = 2,
    SHELL_HIT_NEW_FOLDER = 3
};
void shell_draw_desktop(void);
int shell_hit_test(int mouse_x, int mouse_y);
int shell_folder_rename(const char *new_name);
#endif
