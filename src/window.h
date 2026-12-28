#ifndef SYDNEY_WINDOW_H
#define SYDNEY_WINDOW_H
void window_open(const char *title);
int window_close_hit(int mouse_x, int mouse_y);
int window_is_open(void);
void window_close(void);
#endif
