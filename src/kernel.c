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
void app_clouds_folder(void); void app_about(void);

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
 for(unsigned int i=0;i<w;i++)cell(x+i,y+h-1,' ',colour(WHITE,DARK_GREY));
}
static void taskbar(void){
 fill(0,23,W,2,' ',colour(BLACK,LIGHT_GREY));
 fill(1,23,9,1,' ',colour(WHITE,LIGHT_GREY));
 cell(1,23,' ',colour(WHITE,LIGHT_GREY));
 text(2,23,"Start",colour(BLACK,LIGHT_GREY));
 fill(11,23,15,1,' ',colour(BLACK,LIGHT_GREY));
 text(12,23,"Windows 96",colour(BLACK,LIGHT_GREY));
 text(68,23,"Ready",colour(BLACK,LIGHT_GREY));
}
static void desktop(void){
 clear(colour(WHITE,BLUE));
 text(2,1,"Windows 96",colour(WHITE,BLUE));
 text(2,3,"Welcome to Windows 96",colour(WHITE,BLUE));
 text(2,5,"A 32-bit x86 desktop operating system.",colour(LIGHT_CYAN,BLUE));
 text(2,7,"Press S or select Start to open the Start menu.",colour(LIGHT_CYAN,BLUE));
 text(2,8,"Program Manager is available under Programs.",colour(LIGHT_CYAN,BLUE));
 text(2,10,"Classic Windows NT 3.51-style windows and groups.",colour(LIGHT_CYAN,BLUE));
 text(2,12,"",colour(WHITE,BLUE));
 taskbar();
}
static void start_menu(void){
 fill(0,8,27,15,' ',colour(BLACK,LIGHT_GREY));
 fill(0,8,5,15,' ',colour(WHITE,BLUE));
 text(1,10,"W",colour(WHITE,BLUE));
 text(1,12,"I",colour(WHITE,BLUE));
 text(1,14,"N",colour(WHITE,BLUE));
 text(1,16,"9",colour(WHITE,BLUE));
 text(1,18,"6",colour(WHITE,BLUE));
 text(6,9,"Windows 96",colour(WHITE,BLUE));
 text(7,11,"1  Programs       >",colour(BLACK,LIGHT_GREY));
 text(7,13,"2  Documents",colour(BLACK,LIGHT_GREY));
 text(7,14,"3  Settings       >",colour(BLACK,LIGHT_GREY));
 text(7,16,"4  Find",colour(BLACK,LIGHT_GREY));
 text(7,17,"5  Help",colour(BLACK,LIGHT_GREY));
 text(7,19,"6  Run...",colour(BLACK,LIGHT_GREY));
 fill(6,20,20,1,' ',colour(WHITE,LIGHT_GREY));
 text(7,21,"7  Shut Down...",colour(BLACK,LIGHT_GREY));
}
static void programs_menu(void){
 fill(26,9,30,13,' ',colour(BLACK,LIGHT_GREY));
 text(28,10,"Programs",colour(WHITE,BLUE));
 text(28,12,"1  Program Manager",colour(BLACK,LIGHT_GREY));
 text(28,13,"2  Paint",colour(BLACK,LIGHT_GREY));
 text(28,14,"3  Notepad",colour(BLACK,LIGHT_GREY));
 text(28,15,"4  File Manager",colour(BLACK,LIGHT_GREY));
 text(28,16,"5  Control Panel",colour(BLACK,LIGHT_GREY));
 text(28,17,"6  Clock",colour(BLACK,LIGHT_GREY));
 text(28,18,"7  Sound Settings",colour(BLACK,LIGHT_GREY));
 text(28,19,"8  Screen Saver",colour(BLACK,LIGHT_GREY));
 text(28,20,"9  Calculator",colour(BLACK,LIGHT_GREY));
}
static char read_key(void){
 static int shift;
 static const char keys[128]={0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '};
 if(!(inb(0x64)&1)||(inb(0x64)&0x20))return 0;
 uint8_t sc=inb(0x60);
 if(sc==0x2A||sc==0x36){shift=1;return 0;}
 if(sc==0xAA||sc==0xB6){shift=0;return 0;}
 if(sc&0x80||sc>=128)return 0;
 if(sc==0x3C)return 2;
 if(sc==0x3D)return 3;
 char k=keys[sc];
 if(shift){
  if(k>='a'&&k<='z')k=(char)(k-'a'+'A');
  else if(k=='1')k='!';else if(k=='2')k='@';else if(k=='3')k='#';
  else if(k=='4')k='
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

static void program_manager(void){
 clear(colour(BLACK,LIGHT_GREY));
 fill(0,0,W,1,' ',colour(WHITE,BLUE));
 text(1,0,"Program Manager",colour(WHITE,BLUE));
 text(2,2,"File   Options   Window   Help",colour(BLACK,LIGHT_GREY));
 box(2,4,36,15,"Main");
 text(4,6,"[1] Control Panel",colour(BLACK,LIGHT_GREY));
 text(4,8,"[2] File Manager",colour(BLACK,LIGHT_GREY));
 text(4,10,"[3] About Windows 96",colour(BLACK,LIGHT_GREY));
 box(42,4,36,15,"Accessories");
 text(44,6,"[4] Paint",colour(BLACK,LIGHT_GREY));
 text(44,8,"[5] Notepad",colour(BLACK,LIGHT_GREY));
 text(44,10,"[6] Clock",colour(BLACK,LIGHT_GREY));
 text(44,12,"[7] Sound Settings",colour(BLACK,LIGHT_GREY));
 text(44,14,"[8] Screen Saver",colour(BLACK,LIGHT_GREY));
 text(44,16,"[9] Calculator",colour(BLACK,LIGHT_GREY));
 text(2,21,"Select an icon with its number. ESC returns to desktop.",colour(BLACK,LIGHT_GREY));
 taskbar();
 for(;;){
  char k=read_key();
  if(k==27)return;
  switch(k){
   case '1':app_control();break;case '2':app_files();break;case '3':app_about();break;
   case '4':app_paint();break;case '5':app_notepad();break;case '6':app_clock();break;
   case '7':app_sound();break;case '8':app_saver();break;case '9':app_calc("12+4");break;
   default:continue;
  }
  clear(colour(BLACK,LIGHT_GREY));
  fill(0,0,W,1,' ',colour(WHITE,BLUE));text(1,0,"Program Manager",colour(WHITE,BLUE));
  text(2,2,"File   Options   Window   Help",colour(BLACK,LIGHT_GREY));
  box(2,4,36,15,"Main");text(4,6,"[1] Control Panel",colour(BLACK,LIGHT_GREY));text(4,8,"[2] File Manager",colour(BLACK,LIGHT_GREY));text(4,10,"[3] About Windows 96",colour(BLACK,LIGHT_GREY));
  box(42,4,36,15,"Accessories");text(44,6,"[4] Paint",colour(BLACK,LIGHT_GREY));text(44,8,"[5] Notepad",colour(BLACK,LIGHT_GREY));text(44,10,"[6] Clock",colour(BLACK,LIGHT_GREY));text(44,12,"[7] Sound Settings",colour(BLACK,LIGHT_GREY));text(44,14,"[8] Screen Saver",colour(BLACK,LIGHT_GREY));text(44,16,"[9] Calculator",colour(BLACK,LIGHT_GREY));
  text(2,21,"Select an icon with its number. ESC returns to desktop.",colour(BLACK,LIGHT_GREY));taskbar();
 }
}
static void launch_program(char k){
 switch(k){
 case '1':program_manager();break;case '2':app_paint();break;case '3':app_notepad();break;
 case '4':app_files();break;case '5':app_control();break;case '6':app_clock();break;
 case '7':app_sound();break;case '8':app_saver();break;case '9':app_calc("12+4");break;
 }
}
static void handle_start(void){
 start_menu();
 char k=app_key();
 if(k=='1'){
  start_menu();programs_menu();k=app_key();launch_program(k);
 }else if(k=='2')app_files();
 else if(k=='3')app_control();
 else if(k=='5')app_about();
 else if(k=='6')app_calc("12+4");
 else if(k=='7'){clear(colour(WHITE,BLUE));text(2,2,"It is now safe to turn off your computer.",colour(BLACK,LIGHT_GREY));for(;;)__asm__ volatile("hlt");}
}
void kernel_main(uint32_t magic,uint32_t mbi){
 (void)mbi;
 if(magic!=0x2BADB002){clear(colour(WHITE,RED));text(2,2,"BOOT ERROR: INVALID MULTIBOOT HANDOFF",colour(WHITE,RED));for(;;)__asm__ volatile("hlt");}
 (void)fs_init();
 desktop();
 for(;;){
  char k=read_key();
  if(k=='s'||k=='S'){handle_start();desktop();}
  else if(k=='n'||k=='N'){app_clouds_folder();desktop();}
 }
}
;else if(k=='5')k='%';else if(k=='6')k='^';
  else if(k=='7')k='&';else if(k=='8')k='*';else if(k=='9')k='(';else if(k=='0')k=')';
  else if(k=='-')k='_';else if(k=='=')k='+';else if(k=='[')k='{';else if(k==']')k='}';
  else if(k==';')k=':';else if(k=='\\'')k='"';else if(k=='`')k='~';
  else if(k=='\\\\')k='|';else if(k==',')k='<';else if(k=='.')k='>';else if(k=='/')k='?';
 }
 return k;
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

static void program_manager(void){
 clear(colour(BLACK,LIGHT_GREY));
 fill(0,0,W,1,' ',colour(WHITE,BLUE));
 text(1,0,"Program Manager",colour(WHITE,BLUE));
 text(2,2,"File   Options   Window   Help",colour(BLACK,LIGHT_GREY));
 box(2,4,36,15,"Main");
 text(4,6,"[1] Control Panel",colour(BLACK,LIGHT_GREY));
 text(4,8,"[2] File Manager",colour(BLACK,LIGHT_GREY));
 text(4,10,"[3] About Windows 96",colour(BLACK,LIGHT_GREY));
 box(42,4,36,15,"Accessories");
 text(44,6,"[4] Paint",colour(BLACK,LIGHT_GREY));
 text(44,8,"[5] Notepad",colour(BLACK,LIGHT_GREY));
 text(44,10,"[6] Clock",colour(BLACK,LIGHT_GREY));
 text(44,12,"[7] Sound Settings",colour(BLACK,LIGHT_GREY));
 text(44,14,"[8] Screen Saver",colour(BLACK,LIGHT_GREY));
 text(44,16,"[9] Calculator",colour(BLACK,LIGHT_GREY));
 text(2,21,"Select an icon with its number. ESC returns to desktop.",colour(BLACK,LIGHT_GREY));
 taskbar();
 for(;;){
  char k=read_key();
  if(k==27)return;
  switch(k){
   case '1':app_control();break;case '2':app_files();break;case '3':app_about();break;
   case '4':app_paint();break;case '5':app_notepad();break;case '6':app_clock();break;
   case '7':app_sound();break;case '8':app_saver();break;case '9':app_calc("12+4");break;
   default:continue;
  }
  clear(colour(BLACK,LIGHT_GREY));
  fill(0,0,W,1,' ',colour(WHITE,BLUE));text(1,0,"Program Manager",colour(WHITE,BLUE));
  text(2,2,"File   Options   Window   Help",colour(BLACK,LIGHT_GREY));
  box(2,4,36,15,"Main");text(4,6,"[1] Control Panel",colour(BLACK,LIGHT_GREY));text(4,8,"[2] File Manager",colour(BLACK,LIGHT_GREY));text(4,10,"[3] About Windows 96",colour(BLACK,LIGHT_GREY));
  box(42,4,36,15,"Accessories");text(44,6,"[4] Paint",colour(BLACK,LIGHT_GREY));text(44,8,"[5] Notepad",colour(BLACK,LIGHT_GREY));text(44,10,"[6] Clock",colour(BLACK,LIGHT_GREY));text(44,12,"[7] Sound Settings",colour(BLACK,LIGHT_GREY));text(44,14,"[8] Screen Saver",colour(BLACK,LIGHT_GREY));text(44,16,"[9] Calculator",colour(BLACK,LIGHT_GREY));
  text(2,21,"Select an icon with its number. ESC returns to desktop.",colour(BLACK,LIGHT_GREY));taskbar();
 }
}
static void launch_program(char k){
 switch(k){
 case '1':program_manager();break;case '2':app_paint();break;case '3':app_notepad();break;
 case '4':app_files();break;case '5':app_control();break;case '6':app_clock();break;
 case '7':app_sound();break;case '8':app_saver();break;case '9':app_calc("12+4");break;
 }
}
static void handle_start(void){
 start_menu();
 char k=app_key();
 if(k=='1'){
  start_menu();programs_menu();k=app_key();launch_program(k);
 }else if(k=='2')app_files();
 else if(k=='3')app_control();
 else if(k=='5')app_about();
 else if(k=='6')app_calc("12+4");
 else if(k=='7'){clear(colour(WHITE,BLUE));text(2,2,"It is now safe to turn off your computer.",colour(BLACK,LIGHT_GREY));for(;;)__asm__ volatile("hlt");}
}
void kernel_main(uint32_t magic,uint32_t mbi){
 (void)mbi;
 if(magic!=0x2BADB002){clear(colour(WHITE,RED));text(2,2,"BOOT ERROR: INVALID MULTIBOOT HANDOFF",colour(WHITE,RED));for(;;)__asm__ volatile("hlt");}
 (void)fs_init();
 desktop();
 for(;;){
  char k=read_key();
  if(k=='s'||k=='S'){handle_start();desktop();}
  else if(k=='n'||k=='N'){app_clouds_folder();desktop();}
 }
}
