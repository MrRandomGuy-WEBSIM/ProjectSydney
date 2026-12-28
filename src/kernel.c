#include <stdint.h>
#include <stddef.h>

#define W 80
#define H 25
#define VGA ((volatile uint16_t*)0xB8000)

enum { BLACK=0, BLUE=1, GREEN=2, CYAN=3, RED=4, MAGENTA=5, BROWN=6, LIGHT_GREY=7, DARK_GREY=8, LIGHT_BLUE=9, LIGHT_GREEN=10, LIGHT_CYAN=11, LIGHT_RED=12, LIGHT_MAGENTA=13, YELLOW=14, WHITE=15 };
static uint8_t attr=0x07;
static unsigned int cx,cy;

int fs_init(void);
void gfx_init(uint32_t);
void gfx_clear(void);
void gfx_cell(unsigned int,unsigned int,char,uint8_t);
void gfx_window_begin(const char*);
void app_control(void); void app_paint(void); void app_notepad(void); void app_files(void);
void app_clock(void); void app_calc(const char*); void app_sound(void); void app_saver(void);
void app_clouds(void); void app_about(void); void app_halloween(void);

static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static uint8_t colour(uint8_t fg,uint8_t bg){return (uint8_t)(fg|(bg<<4));}
static void cell(unsigned int x,unsigned int y,char c,uint8_t a){
 if(x>=W||y>=H)return;
 VGA[y*W+x]=(uint16_t)(uint8_t)c|((uint16_t)a<<8);
 gfx_cell(x,y,c,a);
}
static void fill(unsigned int x,unsigned int y,unsigned int w,unsigned int h,char c,uint8_t a){
 for(unsigned int yy=y;yy<y+h&&yy<H;yy++)for(unsigned int xx=x;xx<x+w&&xx<W;xx++)cell(xx,yy,c,a);
}
static void text(unsigned int x,unsigned int y,const char*s,uint8_t a){while(*s&&x<W)cell(x++,y,*s++,a);}
static void clear(uint8_t a){fill(0,0,W,H,' ',a);cx=cy=0;attr=a;gfx_clear();}
static void print(const char*s){
 while(*s){
  if(*s=='\n'){cx=0;cy++;}
  else {cell(cx,cy,*s,attr);if(++cx>=W){cx=0;cy++;}}
  if(cy>=H)cy=H-1;
  s++;
 }
}
static void box(unsigned int x,unsigned int y,unsigned int w,unsigned int h,const char*title){
 fill(x,y,w,h,' ',colour(BLACK,LIGHT_GREY));
 fill(x,y,w,1,' ',colour(WHITE,BLUE));
 text(x+2,y,title,colour(WHITE,BLUE));
 for(unsigned int i=0;i<w;i++){cell(x+i,y+h-1,' ',colour(WHITE,DARK_GREY));}
}
static void desktop(void){
 clear(colour(WHITE,BLUE));
 fill(0,0,W,1,' ',colour(WHITE,DARK_GREY));
 text(1,0,"Windows 96",colour(WHITE,DARK_GREY));
 text(65,0,"Project Sydney",colour(WHITE,DARK_GREY));
 /* Program Manager-style groups and Windows 95-style desktop/taskbar. */
 text(2,2,"Program Manager",colour(WHITE,BLUE));
 box(2,4,36,9,"Main");
 text(4,6,"[1] Paint",colour(BLACK,LIGHT_GREY));
 text(4,7,"[2] Notepad",colour(BLACK,LIGHT_GREY));
 text(4,8,"[3] File Manager",colour(BLACK,LIGHT_GREY));
 text(4,9,"[4] Control Panel",colour(BLACK,LIGHT_GREY));
 text(4,10,"[5] Clock",colour(BLACK,LIGHT_GREY));
 box(42,4,34,9,"Accessories");
 text(44,6,"[6] Sound Settings",colour(BLACK,LIGHT_GREY));
 text(44,7,"[7] Screen Saver",colour(BLACK,LIGHT_GREY));
 text(44,8,"[8] About Windows 96",colour(BLACK,LIGHT_GREY));
 text(44,10,"[C] Clouds",colour(BLACK,LIGHT_GREY));
 text(44,11,"[H] HelloWeen",colour(BLACK,LIGHT_GREY));
 text(2,15,"Welcome to Windows 96",colour(WHITE,BLUE));
 text(2,17,"A 32-bit x86 desktop operating system.",colour(LIGHT_CYAN,BLUE));
 text(2,18,"Use the numbered shortcuts to open a program.",colour(LIGHT_CYAN,BLUE));
 text(2,20,"Inspired by Windows 95 and Windows NT 3.51.",colour(LIGHT_CYAN,BLUE));
 fill(0,23,W,2,' ',colour(BLACK,LIGHT_GREY));
 fill(1,23,9,1,' ',colour(WHITE,BLUE));
 text(2,23,"Start",colour(WHITE,BLUE));
 text(12,23,"Windows 96",colour(BLACK,LIGHT_GREY));
 text(68,23,"Ready",colour(BLACK,LIGHT_GREY));
 text(1,24,"Select a program with its keyboard shortcut.",colour(BLACK,LIGHT_GREY));
}
static char read_key(void){
 static const char keys[128]={0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '};
 if(!(inb(0x64)&1)||(inb(0x64)&0x20))return 0;
 uint8_t sc=inb(0x60);if(sc&0x80||sc>=128)return 0;
 if(sc==0x3C)return 2;
 if(sc==0x3D)return 3;
 return keys[sc];
}
void app_page(const char*title){
 clear(colour(BLACK,LIGHT_GREY));
 fill(0,0,W,1,' ',colour(WHITE,BLUE));
 text(1,0,title,colour(WHITE,BLUE));
 text(76,0,"[X]",colour(WHITE,RED));
 fill(0,24,W,1,' ',colour(BLACK,LIGHT_GREY));
 text(1,24,"Windows 96",colour(BLACK,LIGHT_GREY));
 cx=2;cy=2;attr=colour(BLACK,LIGHT_GREY);
 gfx_window_begin(title);
}
void app_print(const char*s){attr=colour(BLACK,LIGHT_GREY);print(s);}
char app_key(void){for(;;){char k=read_key();if(k)return k;}}
void app_write(unsigned int x,unsigned int y,char c,unsigned char a){cell(x,y,c,a);}
int app_wait(unsigned int ticks){for(volatile unsigned int i=0;i<ticks;i++)if(inb(0x64)&1){(void)inb(0x60);return 1;}return 0;}
void app_set_desktop(unsigned char fg,unsigned char bg){(void)fg;(void)bg;}
void app_sound_test(void){}

static void launch(char k){
 switch(k){
 case '1':app_paint();break;case '2':app_notepad();break;case '3':app_files();break;
 case '4':app_control();break;case '5':app_clock();break;case '6':app_sound();break;
 case '7':app_saver();break;case '8':app_about();break;case 'c':case 'C':app_clouds();break;
 case 'h':case 'H':app_halloween();break;case 'q':case 'Q':app_calc("12+4");break;
 }
}
void kernel_main(uint32_t magic,uint32_t mbi){
 (void)mbi;
 if(magic!=0x2BADB002){clear(colour(WHITE,RED));text(2,2,"BOOT ERROR: INVALID MULTIBOOT HANDOFF",colour(WHITE,RED));for(;;)__asm__ volatile("hlt");}
 (void)fs_init();
 desktop();
 for(;;){char k=read_key();if(k) {launch(k);desktop();}}
}
