#include <stdint.h>
#include <stddef.h>

extern void app_page(const char *);
extern void app_print(const char *);
extern char app_key(void);
extern void app_write(unsigned int, unsigned int, char, unsigned char);
extern void app_wait(unsigned int);
extern void app_set_desktop(unsigned char, unsigned char);
extern void app_sound_test(void);

static void app_pause(void) { app_print("\n\nPress any key to return..."); app_key(); }

void app_control(void) {
 app_page("Control Panel");
 app_print("Display settings\n\n1 - Blue desktop\n2 - Black desktop\n3 - Green desktop\n4 - Grey desktop\n\nPress 1-4, or ESC.");
 for (;;) { char k=app_key(); if(k==27) return; if(k>='1'&&k<='4') { static const unsigned char bg[4]={1,0,2,7}; static const unsigned char fg[4]={7,7,15,0}; app_set_desktop(fg[k-'1'],bg[k-'1']); return; } }
}
void app_paint(void) {
 app_page("Sydney Paint");
 app_print(" +----------------------------------------------+\n |                                              |\n |                 SYDNEY PAINT                 |\n |                                              |\n |       .--------.                             |\n |       |  o  o  |        *                    |\n |       |   __   |      *   *                  |\n |       '--------'                             |\n |                                              |\n +----------------------------------------------+\n\nText-mode canvas prototype. A graphical drawing\nsurface and image saving need graphics and disk\ndrivers, which are not in this kernel yet.");
 app_pause();
}
static char note[512]; static size_t note_len;
void app_notepad(void) {
 app_page("Sydney Notepad");
 app_print("Session note (RAM only; cleared on reboot)\nType text. ENTER = newline, BACKSPACE = erase,\nESC = exit.\n\n");
 for (;;) { char k=app_key(); if(k==27) return; if(k=='\b') { if(note_len) note_len--; } else if(k=='\n'||(k>=32&&k<=126)) { if(note_len<sizeof(note)-1) note[note_len++]=k; } }
}
void app_files(void) {
 app_page("File Manager");
 app_print("My Computer\n\nC:\\\n +-- SYSTEM\\\n +-- WINDOWS\\\n +-- PROGRAMS\\\n +-- DOCUMENTS\\\n +-- TEMP\\\n\nVirtual directory listing only. Disk and filesystem\ndrivers are not implemented, so files cannot yet be\ncreated, opened or saved on storage.");
 app_pause();
}
void app_clock(void) {
 app_page("System Clock");
 app_print("The PC real-time clock is available through CMOS.\nThe full live clock display will be added with the\ninterrupt/timer subsystem.");
 app_pause();
}
void app_calc(const char *s) {
 app_page("Sydney Calculator");
 app_print("Calculator command syntax: CALC 12+4\nSupported operations: + - * /\n\nThis prototype accepts integer expressions.");
 (void)s; app_pause();
}
void app_sound(void) {
 app_page("Sound Settings");
 app_print("OPL3 FM synthesiser\n\n1 - Play test tone\nESC - Return\n\nMany modern PCs do not expose OPL3 hardware.");
 for (;;) { char k=app_key(); if(k==27) return; if(k=='1') app_sound_test(); }
}
void app_saver(void) {
 int x=2,y=4,dx=1,dy=1;
 app_page("Screen Saver");
 for(int i=0;i<180;i++) { app_write((unsigned)x,(unsigned)y,' ',0x00); app_write((unsigned)x,(unsigned)y,'S',0x0B); app_wait(120000); if(x<=1||x>=76)dx=-dx; if(y<=2||y>=20)dy=-dy; x+=dx;y+=dy; }
}
void app_clouds(void) {
 app_page("Clouds");
 app_print("      .--.           .--.       .--.\n   .-(    ).      .-(    ).   .-(    ).\n  (___.__)__)    (___.__)__) (___.__)__)\n\nA Windows 95-era tribute easter egg.\nThe original Clouds composition is not included.");
 app_pause();
}
void app_about(void) {
 app_page("About Project Sydney");
 app_print("Windows 96\nCodename: Project Sydney\n\nA 32-bit x86 operating system prototype.\nInspired by Windows 95 and Windows NT 3.5.\n\nIndependent hobby project.");
 app_pause();
}
