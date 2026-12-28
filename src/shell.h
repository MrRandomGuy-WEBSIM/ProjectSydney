#ifndef SYDNEY_SHELL_H
#define SYDNEY_SHELL_H
enum {
    SHELL_HIT_NONE = 0,
    SHELL_HIT_START = 1,
    SHELL_HIT_PROGRAM_MANAGER = 2
};
void shell_draw_desktop(void);
int shell_hit_test(int mouse_x, int mouse_y);
#endif
