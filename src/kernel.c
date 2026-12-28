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
static void prompt(void);
void app_control(void); void app_paint(void); void app_notepad(void); void app_files(void);
void app_clock(void); void app_calc(const char*); void app_sound(void); void app_saver(void);
void app_clouds(void); void app_about(void); void app_halloween(void);

static void ps2_wait_write(void) { for(unsigned int i=0;i<100000;i++) if(!(inb(0x64)&2)) return; }
static void ps2_mouse_command(uint8_t value) { ps2_wait_write(); outb(0x64,0xD4); ps2_wait_write(); outb(0x60,value); }
static void mouse_init(void) {
 ps2_wait_write(); outb(0x64,0xA8); /* enable auxiliary device */
 ps2_wait_write(); outb(0x64,0x20);
 for(unsigned int i=0;i<100000;i++) if(inb(0x64)&1) { uint8_t cfg=inb(0x60); cfg|=2; cfg&=(uint8_t)~0x20; ps2_wait_write(); outb(0x64,0x60); ps2_wait_write(); outb(0x60,cfg); break; }
 ps2_mouse_command(0xF4); /* begin sending mouse packets */
 mouse_x=400; mouse_y=300; mouse_packet_pos=0; mouse_left_down=0;
 gfx_mouse_draw(mouse_x,mouse_y,1);
}
/* Returns 1 when the left button has just been pressed. */
static int mouse_poll(void) {
 if(!(inb(0x64)&1)) return 0;
 uint8_t status=inb(0x64);
 if(!(status&0x20)) return 0;
 uint8_t data=inb(0x60);
 if(mouse_packet_pos==0 && !(data&0x08)) return 0;
 mouse_packet[mouse_packet_pos++]=data;
 if(mouse_packet_pos<3) return 0;
 mouse_packet_pos=0;
 int dx=(int)(int8_t)mouse_packet[1], dy=(int)(int8_t)mouse_packet[2];
 mouse_x+=dx; mouse_y-=dy;
 if(mouse_x<0) mouse_x=0;
 if(mouse_y<0) mouse_y=0;
 if(mouse_x>=800) mouse_x=799;
 if(mouse_y>=600) mouse_y=599;
 gfx_mouse_draw(mouse_x,mouse_y,1);
 int pressed=(mouse_packet[0]&1)!=0;
 int clicked=pressed&&!mouse_left_down;
 mouse_left_down=pressed;
 return clicked;
}

static void handle_mouse_click(void) {
 if(mouse_y>=48&&mouse_y<112&&mouse_x>=12&&mouse_x<100) { application_open=1; app_files(); }
 else if(mouse_y>=120&&mouse_y<190&&mouse_x>=12&&mouse_x<100) { application_open=1; app_files(); }
 else if(mouse_y>=45&&mouse_y<112&&mouse_x>=105&&mouse_x<170) { application_open=1; app_paint(); }
 else if(mouse_y>=120&&mouse_y<190&&mouse_x>=105&&mouse_x<170) { application_open=1; app_notepad(); }
 else if(mouse_y>=(int)566&&mouse_x<70) { application_open=1; app_control(); }
 if(application_open) { draw_desktop(); application_open=0; prompt(); gfx_mouse_draw(mouse_x,mouse_y,1); }
}

void app_control(void); void app_paint(void); void app_notepad(void); void app_files(void);
void app_clock(void); void app_calc(const char*); void app_sound(void); void app_saver(void);
void app_clouds(void); void app_about(void); void app_halloween(void);

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}


static uint8_t make_colour(uint8_t foreground, uint8_t background) {
    return (uint8_t)(foreground | (background << 4));
}

static void put_cell(size_t x, size_t y, char c, uint8_t attr) {
    VGA_MEMORY[y * VGA_WIDTH + x] = (uint16_t)c | ((uint16_t)attr << 8);
    gfx_cell((unsigned int)x,(unsigned int)y,c,attr);
}

static void clear_area(size_t y, size_t rows, uint8_t attr) {
    for (size_t row = y; row < y + rows && row < VGA_HEIGHT; ++row)
        for (size_t col = 0; col < VGA_WIDTH; ++col)
            put_cell(col, row, ' ', attr);
}

static void clear_screen(void) {
    clear_area(0, VGA_HEIGHT, make_colour(LIGHT_GREY, BLUE));
    gfx_clear();
    cursor_x = 0;
    cursor_y = 0;
}

static void write_at(size_t x, size_t y, const char* text, uint8_t attr) {
    while (*text && x < VGA_WIDTH) put_cell(x++, y, *text++, attr);
}

static void print(const char* text) {
    while (*text) {
        if (*text == '\n') {
            cursor_x = 0;
            ++cursor_y;
        } else {
            put_cell(cursor_x, cursor_y, *text, colour);
            if (++cursor_x >= VGA_WIDTH) { cursor_x = 0; ++cursor_y; }
        }
        if (cursor_y >= VGA_HEIGHT) cursor_y = VGA_HEIGHT - 1;
        ++text;
    }
}

static int equals(const char* a, const char* b) {
    while (*a && *b) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca -= 32;
        if (cb >= 'a' && cb <= 'z') cb -= 32;
        if (ca != cb) return 0;
        ++a; ++b;
    }
    return *a == 0 && *b == 0;
}

static int starts_with(const char* text, const char* prefix) {
    while (*prefix) {
        char a=*text++, b=*prefix++;
        if (a>='a' && a<='z') a-=32;
        if (b>='a' && b<='z') b-=32;
        if (a!=b) return 0;
    }
    return 1;
}

static void draw_desktop(void) {
    clear_screen();
    gfx_desktop();
    clear_area(0, 1, make_colour(WHITE, BLUE));
    write_at(2, 0, "Windows 96", make_colour(WHITE, BLUE));
    write_at(64, 0, "Project Sydney", make_colour(LIGHT_CYAN, BLUE));
    clear_area(2, 20, make_colour(desktop_fg, desktop_bg));
    write_at(3, 3, "[ My Computer ]", make_colour(WHITE, desktop_bg));
    write_at(3, 5, "[ Recycle Bin ]", make_colour(WHITE, desktop_bg));
    write_at(28, 8, "Welcome to Windows 96", make_colour(WHITE, desktop_bg));
    write_at(28, 10, "A Windows 95 + Windows NT 3.5 inspired OS", make_colour(LIGHT_CYAN, desktop_bg));
    write_at(28, 12, "Type HELP to see available commands.", make_colour(WHITE, desktop_bg));
    clear_area(22, 3, make_colour(BLACK, LIGHT_GREY));
    write_at(1, 23, " Start ", make_colour(WHITE, BLUE));
    write_at(11, 23, "Windows 96", make_colour(BLACK, LIGHT_GREY));
    write_at(68, 23, "SYDNEY", make_colour(BLACK, LIGHT_GREY));
    cursor_x = 0;
    cursor_y = 2;
    colour = make_colour(WHITE, BLUE);
}

static void prompt(void) {
    cursor_x = 0;
    cursor_y = 21;
    colour = make_colour(WHITE, BLUE);
    print("C:\\SYDNEY> ");
}

static void command_help(void) {
    print("\n  HELP     - Show this command list");
    print("\n  VER      - Display Windows 96 version");
    print("\n  CLS      - Clear the command area");
    print("\n  DIR      - List the prototype system folders");
    print("\n  ABOUT    - About Project Sydney");
    print("\n  SHUTDOWN - Open the shutdown confirmation");
    print("\n  REBOOT   - Open the reboot confirmation");
    print("\n  CONTROL  - Open Control Panel");
    print("\n  PAINT    - Open Sydney Paint");
    print("\n  NOTEPAD  - Open Sydney Notepad");
    print("\n  FILES    - Open File Manager");
    print("\n  CLOCK    - Open System Clock");
    print("\n  CALC     - Open Calculator");
    print("\n  SOUND    - Open Sound Settings");
    print("\n  SAVER    - Run Screen Saver");
    print("\n  CLOUDS   - Windows 95 tribute easter egg");
    print("\n  HALLOWEEN - Open the HelloWeen easter egg");
    print("\n  OPL3     - Initialise the OPL3 FM synthesiser");
}

static void reboot(void) {
    __asm__ volatile ("cli");
    while (inb(0x64) & 0x02) { }
    outb(0x64, 0xFE);
    for (;;) __asm__ volatile ("hlt");
}

static void power_off(void) {
    __asm__ volatile ("cli");

    /* Common ACPI shutdown command used by QEMU and compatible emulators. */
    __asm__ volatile ("outw %0, %1" : : "a"((uint16_t)0x2000), "Nd"((uint16_t)0x0604));

    /* Fallback shutdown ports used by Bochs and VirtualBox. */
    __asm__ volatile ("outw %0, %1" : : "a"((uint16_t)0x2000), "Nd"((uint16_t)0xB004));
    __asm__ volatile ("outw %0, %1" : : "a"((uint16_t)0x3400), "Nd"((uint16_t)0x4004));

    /* If the platform does not support these ports, stop the CPU safely. */
    for (;;) __asm__ volatile ("hlt");
}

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

static int confirm_action(const char* first_line, const char* second_line) {
    const uint8_t frame = make_colour(WHITE, BLUE);
    const uint8_t inside = make_colour(BLACK, LIGHT_GREY);
    clear_area(7, 11, inside);
    for (size_t x = 12; x < 68; ++x) {
        put_cell(x, 7, '=', frame);
        put_cell(x, 17, '=', frame);
    }
    for (size_t y = 8; y < 17; ++y) {
        put_cell(12, y, '|', frame);
        put_cell(67, y, '|', frame);
    }
    write_at(14, 8, "Windows 96 - System", frame);
    write_at(15, 11, first_line, inside);
    write_at(15, 12, second_line, inside);
    write_at(15, 13, "Any unsaved changes will be lost.", inside);
    write_at(25, 15, "[ OK ]", make_colour(WHITE, BLUE));
    write_at(42, 15, "[ Cancel ]", make_colour(BLACK, LIGHT_GREY));

    for (;;) {
        if(mouse_poll()) handle_mouse_click();
        char key = read_key();
        if (key == '\n' || key == 'o' || key == 'O') return 1;
        if (key == 27 || key == 'c' || key == 'C') return 0;
    }
}

static void request_reboot(void) {
    if (confirm_action("It looks like you want to reboot", "your computer!!!!!"))
        reboot();
    draw_desktop();
    prompt();
}

static void request_shutdown(void) {
    if (confirm_action("It looks like you want to shut down", "your computer!!!!!"))
        power_off();
    draw_desktop();
    prompt();
}

static char app_wait_key(void) { char key=0; while(!key) key=read_key(); return key; }
void app_page(const char* title) { clear_screen(); gfx_window_begin(title); colour=make_colour(WHITE,BLUE); print("Windows 96 - "); print(title); print("\n"); for(int i=0;i<78;i++) print("="); print("\n\n"); colour=make_colour(BLACK,LIGHT_GREY); }
void app_print(const char* text) { colour=make_colour(BLACK,LIGHT_GREY); print(text); }
char app_key(void) { return app_wait_key(); }
void app_write(unsigned int x,unsigned int y,char c,unsigned char attr) { put_cell(x,y,c,attr); }
int app_wait(unsigned int ticks) { for(volatile unsigned int i=0;i<ticks;i++) { if(inb(0x64)&1) { (void)inb(0x60); return 1; } } return 0; }
void app_set_desktop(unsigned char fg,unsigned char bg) { desktop_fg=fg; desktop_bg=bg; }
void app_sound_test(void) { opl3_init(); opl3_play_a4(); for(volatile uint32_t delay=0;delay<12000000;delay++){} opl3_stop(); }

static void run_command(char* command) {
    if (equals(command, "")) return;
    if (equals(command, "CONTROL")) { application_open=1; app_control(); }
    else if (equals(command, "PAINT")) { application_open=1; app_paint(); }
    else if (equals(command, "NOTEPAD")) { application_open=1; app_notepad(); }
    else if (equals(command, "FILES") || equals(command, "DIR")) { application_open=1; app_files(); }
    else if (equals(command, "CLOCK")) { application_open=1; app_clock(); }
    else if (starts_with(command, "CALC")) { application_open=1; app_calc(command + 4); }
    else if (equals(command, "SOUND")) { application_open=1; app_sound(); }
    else if (equals(command, "SAVER")) { application_open=1; app_saver(); }
    else if (equals(command, "CLOUDS")) { application_open=1; app_clouds(); }
    else if (equals(command, "HALLOWEEN")) { application_open=1; app_halloween(); }
    else if (equals(command, "HELP")) command_help();
    else if (equals(command, "VER")) print("\nWindows 96 [Version 4.0.96] - Project Sydney");
    else if (equals(command, "CLS")) {
        clear_area(2, 19, make_colour(LIGHT_GREY, BLUE));
        cursor_y = 3;
        cursor_x = 0;
    }
    else if (equals(command, "DIR")) {
        print("\n Volume in drive C is SYDNEY");
        print("\n Directory of C:\\");
        print("\n");
        print("\n  [SYSTEM]       <DIR>");
        print("\n  [WINDOWS]      <DIR>");
        print("\n  [PROGRAMS]     <DIR>");
        print("\n  0 files");
    }
    else if (equals(command, "ABOUT")) { application_open=1; app_about(); }
    /* Legacy ABOUT body retained below for source compatibility. */
    else if (equals(command, "ABOUT-LEGACY")) {
        print("\nWindows 96");
        print("\nCodename: Project Sydney");
        print("\nA 32-bit x86 operating system prototype.");
        print("\nInspired by Windows 95 and Windows NT 3.5.");
    }
    else if (equals(command, "OPL3")) {
        opl3_init();
        opl3_play_a4();
        for (volatile uint32_t delay = 0; delay < 12000000; ++delay) { }
        opl3_stop();
        print("\\nOPL3 initialised. Played a short A4 test tone.");
        print("\\nThis uses an OPL3-compatible device at ports 388h/389h.");
    }
    else if (equals(command, "REBOOT")) request_reboot();
    else if (equals(command, "SHUTDOWN")) request_shutdown();
    else print("\nBad command or file name.");
}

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
    prompt();
    mouse_init();
    char command[64];
    size_t length = 0;
    for (;;) {
        char key = read_key();
        if (!key) continue;
        if (key == '\n') {
            command[length] = 0;
            run_command(command);
            if (application_open) { draw_desktop(); application_open = 0; }
            length = 0;
            prompt();
        } else if (key == '\b') {
            if (length) {
                --length;
                if (cursor_x) --cursor_x;
                put_cell(cursor_x, cursor_y, ' ', colour);
            }
        } else if (key >= 32 && key <= 126 && length < sizeof(command) - 1) {
            command[length++] = key;
            print((char[]){key, 0});
        }
    }
}
