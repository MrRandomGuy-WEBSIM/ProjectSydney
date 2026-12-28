#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((volatile uint16_t*)0xB8000)

enum {
    BLACK = 0, BLUE = 1, GREEN = 2, CYAN = 3,
    RED = 4, MAGENTA = 5, BROWN = 6, LIGHT_GREY = 7,
    DARK_GREY = 8, LIGHT_BLUE = 9, LIGHT_GREEN = 10,
    LIGHT_CYAN = 11, LIGHT_RED = 12, LIGHT_MAGENTA = 13,
    YELLOW = 14, WHITE = 15
};

static size_t cursor_x = 0;
static size_t cursor_y = 0;
static uint8_t colour = 0x07;
static uint8_t desktop_bg = BLUE;
static uint8_t desktop_fg = LIGHT_GREY;

int fs_init(void);
void gfx_init(uint32_t); int gfx_active(void); void gfx_desktop(void); void gfx_mouse_draw(int,int,int); void gfx_window_begin(const char*); void gfx_clear(void); void gfx_cell(unsigned int,unsigned int,char,uint8_t);
static int application_open;
static int mouse_x=400, mouse_y=300;
static uint8_t mouse_packet[3], mouse_packet_pos;
static int mouse_left_down;
static void draw_desktop(void);
static void opl3_write(uint16_t reg, uint8_t value) {
    uint16_t address_port = (reg & 0x100) ? 0x38A : 0x388;
    uint16_t data_port = (reg & 0x100) ? 0x38B : 0x389;
    outb(address_port, (uint8_t)reg);
    for (volatile int wait = 0; wait < 24; ++wait) { }
    outb(data_port, value);
    for (volatile int wait = 0; wait < 72; ++wait) { }
}

static void opl3_init(void) {
    /* Enable OPL3 mode and reset both timer flags. */
    opl3_write(0x04, 0x60);
    opl3_write(0x04, 0x80);
    opl3_write(0x105, 0x01);

    /* Set up channel 0 as a simple two-operator FM voice. */
    opl3_write(0x20, 0x01);
    opl3_write(0x23, 0x01);
    opl3_write(0x40, 0x3F);
    opl3_write(0x43, 0x00);
    opl3_write(0x60, 0xF2);
    opl3_write(0x63, 0xF2);
    opl3_write(0x80, 0x74);
    opl3_write(0x83, 0x74);
    opl3_write(0xE0, 0x00);
    opl3_write(0xE3, 0x00);
    opl3_write(0xC0, 0x01);
}

static void opl3_play_a4(void) {
    /* A4: F-number 580, block 4. */
    opl3_write(0xA0, 0x44);
    opl3_write(0xB0, 0x32);
}

static void opl3_stop(void) {
    opl3_write(0xB0, 0x12);
}

static char read_key(void);

static char app_wait_key(void) {
    for (;;) {
        if (mouse_poll()) {
            if (mouse_x >= 710 && mouse_y >= 35 && mouse_y <= 70) return 27;
        }
        char key=read_key();
        if(key) return key;
    }
}
void app_page(const char* title) { clear_screen(); gfx_window_begin(title); colour=make_colour(BLACK,LIGHT_GREY); }
void app_print(const char* text) { colour=make_colour(BLACK,LIGHT_GREY); print(text); }
char app_key(void) { return app_wait_key(); }
void app_write(unsigned int x,unsigned int y,char c,unsigned char attr) { put_cell(x,y,c,attr); }
int app_wait(unsigned int ticks) { for(volatile unsigned int i=0;i<ticks;i++) { if(inb(0x64)&1) { (void)inb(0x60); return 1; } } return 0; }
void app_set_desktop(unsigned char fg,unsigned char bg) { desktop_fg=fg; desktop_bg=bg; }
void app_sound_test(void) { opl3_init(); opl3_play_a4(); for(volatile uint32_t delay=0;delay<12000000;delay++){} opl3_stop(); }


static char read_key(void) {
    static const char keys[128] = {
        0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
        '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
        'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
        'z','x','c','v','b','n','m',',','.','/',0,'*',0,' '
    };
    if (!(inb(0x64) & 1) || (inb(0x64) & 0x20)) return 0;
    uint8_t scan = inb(0x60);
    if (scan == 0x3C) return 2;
    if (scan == 0x3D) return 3;
    if (scan & 0x80) return 0;
    if (scan >= 128) return 0;
    return keys[scan];
}

void kernel_main(uint32_t magic, uint32_t multiboot_info) {
    (void)magic;
    gfx_init(multiboot_info);
    (void)fs_init();
    clear_screen();
    clear_area(0, VGA_HEIGHT, make_colour(LIGHT_GREY, BLACK));
    write_at(2, 2, "Microsoft(R) Windows 96", make_colour(WHITE, BLACK));
    write_at(2, 4, "Project Sydney - x86 System Startup", make_colour(LIGHT_GREY, BLACK));
    write_at(2, 7, "Starting Windows 96...", make_colour(LIGHT_GREY, BLACK));
    write_at(2, 9, "Loading protected-mode kernel", make_colour(LIGHT_GREY, BLACK));
    write_at(2, 11, "Initialising video subsystem", make_colour(LIGHT_GREY, BLACK));
    write_at(2, 13, "System ready.", make_colour(LIGHT_GREEN, BLACK));
    for (volatile uint32_t delay = 0; delay < 18000000; ++delay) { }

    draw_desktop();
    mouse_init();

    /* Desktop-first interface: continuously poll the mouse.
       No command prompt is displayed over the desktop. */
    for (;;) {
        if (mouse_poll()) handle_mouse_click();
        for (volatile unsigned int wait=0; wait<12000; ++wait) { }
    }
}
