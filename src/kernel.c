#include <stdint.h>
#include <stddef.h>

#define W 80
#define H 25
#define VGA ((volatile uint16_t*)0xB8000)
enum { BLACK=0, BLUE=1, GREEN=2, CYAN=3, RED=4, MAGENTA=5, BROWN=6, LIGHT_GREY=7, DARK_GREY=8, LIGHT_BLUE=9, LIGHT_GREEN=10, LIGHT_CYAN=11, LIGHT_RED=12, LIGHT_MAGENTA=13, YELLOW=14, WHITE=15 };
static uint8_t attr=0x07;
static uint8_t desktop_fg=WHITE,desktop_bg=BLUE;
static unsigned int cx,cy;
static int mouse_x=40,mouse_y=12,mouse_left,mouse_ready;
static uint8_t mouse_packet[3],mouse_cycle;
static int mouse_accum_x,mouse_accum_y;
static uint16_t cursor_saved;
static int cursor_visible;

int fs_init(void);
int fs_install_image(const uint8_t *,size_t);
void gfx_init(uint32_t);
int gfx_active(void);
void gfx_desktop(void);
void gfx_mouse_draw(int,int,int);
void gfx_clear(void);
void gfx_cell(unsigned int,unsigned int,char,uint8_t);
void gfx_window_begin(const char*);
void gfx_set_desktop(uint8_t);
#include "window.h"
#include "shell.h"
void app_control(void); void app_paint(void); void app_notepad(void); void app_files(void);
void app_clock(void); void app_calc(const char*); void app_sound(void); void app_saver(void);
void app_clouds_folder(void); void app_about(void); void app_recycle_bin(void); void app_internet_explorer(void);
int midi_play_clouds(void);

static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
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
static void clear(uint8_t a){cursor_visible=0;fill(0,0,W,H,' ',a);cx=cy=0;attr=a;gfx_clear();}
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

/* Polling PS/2 auxiliary-port mouse driver. */
static int ps2_wait_write(void){for(int i=0;i<100000;i++)if(!(inb(0x64)&2))return 1;return 0;}
static int ps2_wait_read(void){for(int i=0;i<100000;i++)if(inb(0x64)&1)return 1;return 0;}
static void mouse_write(uint8_t v){if(!ps2_wait_write())return;outb(0x64,0xD4);if(!ps2_wait_write())return;outb(0x60,v);}
static uint8_t mouse_read(void){if(!ps2_wait_read())return 0;return inb(0x60);}
static void mouse_init(void){
 if(!ps2_wait_write())return;
 outb(0x64,0xA8);
 if(!ps2_wait_write())return;
 outb(0x64,0x20);
 uint8_t status=mouse_read();
 status|=2;status&=(uint8_t)~0x20;
 if(!ps2_wait_write())return;
 outb(0x64,0x60);
 if(!ps2_wait_write())return;
 outb(0x60,status);
 mouse_write(0xF6);(void)mouse_read();
 mouse_write(0xF4);(void)mouse_read();
 mouse_ready=1;
}
static void cursor_hide(void){
 if(gfx_active()){gfx_mouse_draw(mouse_x*10,mouse_y*20,0);cursor_visible=0;return;}
 if(cursor_visible){VGA[mouse_y*W+mouse_x]=cursor_saved;cursor_visible=0;}
}
static void cursor_draw(void){
 if(!mouse_ready||cursor_visible)return;
 if(gfx_active()){gfx_mouse_draw(mouse_x*10,mouse_y*20,1);cursor_visible=1;return;}
 cursor_saved=VGA[mouse_y*W+mouse_x];
 uint8_t a=(uint8_t)(cursor_saved>>8);
 VGA[mouse_y*W+mouse_x]=(uint16_t)0xDB|((uint16_t)((a&0x0F)<<4|(a>>4))<<8);
 cursor_visible=1;
}
static int mouse_poll(void){
 if(!mouse_ready)return 0;
 int clicked=0;
 while((inb(0x64)&1)&&(inb(0x64)&0x20)){
  uint8_t v=inb(0x60);
  if(mouse_cycle==0){if(!(v&8))continue;mouse_packet[0]=v;mouse_cycle=1;}
  else if(mouse_cycle==1){mouse_packet[1]=v;mouse_cycle=2;}
  else{
   mouse_packet[2]=v;mouse_cycle=0;
   mouse_accum_x+=(int8_t)mouse_packet[1];
   mouse_accum_y+=(int8_t)mouse_packet[2];
   int move_x=mouse_accum_x/4,move_y=mouse_accum_y/4;
   mouse_accum_x-=move_x*4;mouse_accum_y-=move_y*4;
   int nx=mouse_x+move_x;
   int ny=mouse_y-move_y;
   if(nx<0)nx=0;
   if(nx>=W)nx=W-1;
   if(ny<0)ny=0;
   if(ny>=H)ny=H-1;
   int old_left=mouse_left;
   mouse_left=(mouse_packet[0]&1)!=0;
   if(nx!=mouse_x||ny!=mouse_y){cursor_hide();mouse_x=nx;mouse_y=ny;}
   if(mouse_left&&!old_left)clicked=1;
  }
 }
 return clicked;
}
static void taskbar(void){
 fill(0,23,W,2,' ',colour(BLACK,LIGHT_GREY));
 fill(1,23,9,1,' ',colour(WHITE,LIGHT_GREY));
 text(2,23,"Start",colour(BLACK,LIGHT_GREY));
 fill(11,23,15,1,' ',colour(BLACK,LIGHT_GREY));
 text(12,23,"Windows 96",colour(BLACK,LIGHT_GREY));
 text(68,23,"Ready",colour(BLACK,LIGHT_GREY));
}
static void desktop(void){
 clear(colour(desktop_fg,desktop_bg));
 if(gfx_active())shell_draw_desktop();
 taskbar();
}
static void start_menu(void){
 fill(0,8,27,15,' ',colour(BLACK,LIGHT_GREY));
 fill(0,8,5,15,' ',colour(WHITE,BLUE));
 text(1,10,"W",colour(WHITE,BLUE));text(1,12,"I",colour(WHITE,BLUE));
 text(1,14,"N",colour(WHITE,BLUE));text(1,16,"9",colour(WHITE,BLUE));text(1,18,"6",colour(WHITE,BLUE));
 text(6,9,"Windows 96",colour(WHITE,BLUE));
 text(7,11,"Programs       >",colour(BLACK,LIGHT_GREY));
 text(7,13,"Documents",colour(BLACK,LIGHT_GREY));
 text(7,14,"Settings       >",colour(BLACK,LIGHT_GREY));
 text(7,16,"Find",colour(BLACK,LIGHT_GREY));text(7,17,"Help",colour(BLACK,LIGHT_GREY));
 text(7,19,"Run...",colour(BLACK,LIGHT_GREY));
 fill(6,20,20,1,' ',colour(WHITE,LIGHT_GREY));
 text(7,21,"Shut Down...",colour(BLACK,LIGHT_GREY));
}
static void programs_menu(void){
 fill(26,9,30,13,' ',colour(BLACK,LIGHT_GREY));
 text(28,10,"Programs",colour(WHITE,BLUE));
 text(28,12,"Program Manager",colour(BLACK,LIGHT_GREY));
 text(28,13,"Paint",colour(BLACK,LIGHT_GREY));text(28,14,"Notepad",colour(BLACK,LIGHT_GREY));
 text(28,15,"File Manager",colour(BLACK,LIGHT_GREY));text(28,16,"Control Panel",colour(BLACK,LIGHT_GREY));
 text(28,17,"Clock",colour(BLACK,LIGHT_GREY));text(28,18,"Sound Settings",colour(BLACK,LIGHT_GREY));
 text(28,19,"Screen Saver",colour(BLACK,LIGHT_GREY));text(28,20,"Calculator",colour(BLACK,LIGHT_GREY));
 text(28,21,"Internet Explorer",colour(BLACK,LIGHT_GREY));
}
static char read_key(void){
 static const char keys[128]={0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s','d','f','g','h','j','k','l',';','\'',0,0,'\\','z','x','c','v','b','n','m',',','.','/',0,'*',0,' '};
 static int shift;
 if(!(inb(0x64)&1)||(inb(0x64)&0x20))return 0;
 uint8_t sc=inb(0x60);
 if(sc==0x3C)return 2;
 if(sc==0x3D)return 3;
 if(sc==0x2A||sc==0x36){shift=1;return 0;}
 if(sc==0xAA||sc==0xB6){shift=0;return 0;}
 if(sc&0x80||sc>=128)return 0;
 char key=keys[sc];
 if(shift&&key>='a'&&key<='z')key=(char)(key-'a'+'A');
 if(shift){
  if(key=='1')key='!';
  else if(key=='8')key='*';
  else if(key=='9')key='(';
  else if(key=='0')key=')';
  else if(key=='=')key='+';
 }
 return key;
}

static int contains_text(const char *s,const char *needle) {
 if(!s||!needle)return 0;
 for(;*s;s++){const char *a=s,*b=needle;while(*a&&*b&&*a==*b){a++;b++;}if(!*b)return 1;}
 return 0;
}
static void setup_reboot(void) {
 __asm__ volatile("cli");
 for(unsigned int i=0;i<100000;i++)if(!(inb(0x64)&2))break;
 outb(0x64,0xFE);
 for(;;)__asm__ volatile("hlt");
}
static void setup_message(const char *a,const char *b,const char *c) {
 clear(colour(BLACK,LIGHT_GREY));
 fill(0,0,W,1,' ',colour(WHITE,BLUE));
 text(2,0,"Windows 96 Setup",colour(WHITE,BLUE));
 text(3,3,a,colour(BLACK,LIGHT_GREY));
 if(b)text(3,5,b,colour(BLACK,LIGHT_GREY));
 if(c)text(3,7,c,colour(BLACK,LIGHT_GREY));
 text(3,23,"Windows 96  |  Setup",colour(BLACK,LIGHT_GREY));
}
static int setup_from_multiboot(uint32_t mbi) {
 uint32_t flags=*(volatile uint32_t *)(uintptr_t)mbi;
 if(!(flags&(1u<<2)))return 0;
 const char *command=(const char *)(uintptr_t)*(volatile uint32_t *)(uintptr_t)(mbi+16);
 if(!contains_text(command,"setup"))return 0;
 const uint8_t *image=0;size_t image_bytes=0;
 if(flags&(1u<<3)) {
  uint32_t count=*(volatile uint32_t *)(uintptr_t)(mbi+20);
  uint32_t address=*(volatile uint32_t *)(uintptr_t)(mbi+24);
  for(uint32_t i=0;i<count;i++) {
   const uint32_t *module=(const uint32_t *)(uintptr_t)(address+i*16);
   const char *name=(const char *)(uintptr_t)module[2];
   if(contains_text(name,"windows96-install")&&module[1]>module[0]) {
    image=(const uint8_t *)(uintptr_t)module[0];
    image_bytes=(size_t)(module[1]-module[0]);
    break;
   }
  }
 }
 setup_message("Welcome to Windows 96 Setup.","This installs Windows 96 on the primary-master IDE hard disk.","Its partition table and first 32 MB will be overwritten.");
 text(3,10,"Target: Primary Master (IDE)",colour(BLACK,LIGHT_GREY));
 text(3,12,"Connect a virtual hard disk of at least 32 MB.",colour(BLACK,LIGHT_GREY));
 text(3,16,"ENTER = Install     ESC = Cancel",colour(WHITE,BLUE));
 for(;;) {
  char key=read_key();
  if(key==27)setup_reboot();
  if(key=='\n')break;
 }
 if(!image||image_bytes<512) {
  setup_message("Setup cannot find its installation image.","The boot media is incomplete. No disk has been changed.","Restart and use the complete Windows 96 installation ISO.");
  text(3,16,"Press ENTER to restart.",colour(WHITE,BLUE));
  while(read_key()!='\n'){}
  setup_reboot();
 }
 setup_message("Installing Windows 96...","Writing the bootable system image to the hard disk.","Do not switch off the computer.");
 int result=fs_install_image(image,image_bytes);
 if(result!=1) {
  const char *reason=result==-2?"The installation image is invalid.":result==-3?"The hard disk is too small or not detected.":result==-4?"A disk write failed.":result==-5?"Disk verification failed.":"The installation image could not be used.";
  setup_message("Windows 96 could not be installed.",reason,"The disk may contain incomplete data. Check the virtual disk and try again.");
  text(3,16,"Press ENTER to restart.",colour(WHITE,BLUE));
  while(read_key()!='\n'){}
  setup_reboot();
 }
 setup_message("Windows 96 has been installed successfully.","Remove the installation CD/ISO from the virtual machine.","Press ENTER to restart and boot from the hard disk.");
 while(read_key()!='\n'){}
 setup_reboot();
 return 1;
}

static void program_manager(void);
static void launch_program(unsigned int n){
 switch(n){
 case 1:program_manager();break;case 2:app_paint();break;case 3:app_notepad();break;
 case 4:app_files();break;case 5:app_control();break;case 6:app_clock();break;
 case 7:app_sound();break;case 8:app_saver();break;case 9:app_calc(NULL);break;case 10:app_internet_explorer();break;
 }
}
void app_page(const char*title){
 window_close();
 clear(colour(BLACK,LIGHT_GREY));fill(0,0,W,1,' ',colour(WHITE,BLUE));
 if(!gfx_active()){text(1,0,title,colour(WHITE,BLUE));text(76,0,"[X]",colour(WHITE,RED));}
 fill(0,24,W,1,' ',colour(BLACK,LIGHT_GREY));text(1,24,"Windows 96",colour(BLACK,LIGHT_GREY));
 cx=2;cy=2;attr=colour(BLACK,LIGHT_GREY);window_open(title);
}
void app_print(const char*s){attr=colour(BLACK,LIGHT_GREY);print(s);}
char app_key_poll(void){
 char k=read_key();
 if(k==27)window_close();
 return k;
}
char app_key(void){
 for(;;){
  if(mouse_poll()){
   if(window_close_hit(mouse_x,mouse_y)){window_close();return 27;}
   if(mouse_y>=23&&mouse_x<10){window_close();return 27;}
  }
  cursor_draw();
  char k=read_key();
  if(k==27){window_close();return 27;}
  if(k)return k;
 }
}
void app_write(unsigned int x,unsigned int y,char c,unsigned char a){cell(x,y,c,a);}
void app_mouse_show(void){cursor_draw();}
int app_mouse_poll(int *x,int *y,int *buttons){
 cursor_hide();
 int clicked=mouse_poll();
 if(clicked&&window_close_hit(mouse_x,mouse_y)){
  window_close();
  if(x)*x=-1;
  if(y)*y=-1;
  if(buttons)*buttons=mouse_left;
  return 2;
 }
 if(x)*x=mouse_x-6;
 if(y)*y=mouse_y-4;
 if(buttons)*buttons=mouse_left;
 return clicked;
}
int app_wait(unsigned int ticks){
 int start_x=mouse_x,start_y=mouse_y;
 for(volatile unsigned int i=0;i<ticks;i++){
  if(mouse_poll()||mouse_x!=start_x||mouse_y!=start_y)return 1;
  if(inb(0x64)&1){(void)inb(0x60);return 1;}
 }
 return 0;
}
void app_set_desktop(unsigned char fg,unsigned char bg){
 desktop_fg=(uint8_t)(fg&15);
 desktop_bg=(uint8_t)(bg&15);
 gfx_set_desktop(desktop_bg);
}
void app_sound_test(void){ (void)midi_play_clouds(); }

static void program_manager_draw(void){
 clear(colour(BLACK,LIGHT_GREY));fill(0,0,W,1,' ',colour(WHITE,BLUE));
 text(1,0,"Program Manager",colour(WHITE,BLUE));
 text(2,2,"File   Options   Window   Help",colour(BLACK,LIGHT_GREY));
 box(2,4,36,15,"Main");text(4,6,"Control Panel",colour(BLACK,LIGHT_GREY));
 text(4,8,"File Manager",colour(BLACK,LIGHT_GREY));text(4,10,"About Windows 96",colour(BLACK,LIGHT_GREY));
 box(42,4,36,15,"Accessories");text(44,6,"Paint",colour(BLACK,LIGHT_GREY));
 text(44,8,"Notepad",colour(BLACK,LIGHT_GREY));text(44,10,"Clock",colour(BLACK,LIGHT_GREY));
 text(44,12,"Sound Settings",colour(BLACK,LIGHT_GREY));text(44,14,"Screen Saver",colour(BLACK,LIGHT_GREY));
 text(44,16,"Calculator",colour(BLACK,LIGHT_GREY));text(2,21,"Click a program to open it. Click [X] to close.",colour(BLACK,LIGHT_GREY));taskbar();
}
static void program_manager(void){
 for(;;){
  program_manager_draw();
  for(;;){
   if(mouse_poll()){
    int x=mouse_x,y=mouse_y;
    if(y>=23&&x<10)return;
    if(x>=4&&x<34&&y==6){app_control();break;}
    if(x>=4&&x<34&&y==8){app_files();break;}
    if(x>=4&&x<34&&y==10){app_about();break;}
    if(x>=44&&x<75&&y==6){app_paint();break;}
    if(x>=44&&x<75&&y==8){app_notepad();break;}
    if(x>=44&&x<75&&y==10){app_clock();break;}
    if(x>=44&&x<75&&y==12){app_sound();break;}
    if(x>=44&&x<75&&y==14){app_saver();break;}
    if(x>=44&&x<75&&y==16){app_calc(NULL);break;}
   }
   cursor_draw();
   if(read_key()==27)return;
  }
 }
}
static void handle_start(void){
 start_menu();int submenu=0;
 for(;;){
  if(mouse_poll()){
   int x=mouse_x,y=mouse_y;
   if(y>=23&&x<10)return;
   if(x>=7&&x<27&&y==11){programs_menu();submenu=1;continue;}
   if(submenu&&x>=28&&x<56&&y>=12&&y<=21){launch_program((unsigned)(y-11));return;}
   if(x>=7&&x<27&&y==13){app_files();return;}
   if(x>=7&&x<27&&y==14){app_control();return;}
   if(x>=7&&x<27&&y==17){app_about();return;}
   if(x>=7&&x<27&&y==19){app_calc(NULL);return;}
   if(x>=7&&x<27&&y==21){clear(colour(WHITE,BLUE));text(2,2,"It is now safe to turn off your computer.",colour(BLACK,LIGHT_GREY));for(;;)__asm__ volatile("hlt");}
   if(x>=0&&x<6&&y>=8&&y<=22)return;
  }
  cursor_draw();
  if(read_key()==27)return;
 }
}
void kernel_main(uint32_t magic,uint32_t mbi){
 if(magic!=0x2BADB002){clear(colour(WHITE,RED));text(2,2,"BOOT ERROR: INVALID MULTIBOOT HANDOFF",colour(WHITE,RED));for(;;)__asm__ volatile("hlt");}
 gfx_init(mbi);
 if(setup_from_multiboot(mbi))for(;;)__asm__ volatile("hlt");
 (void)fs_init();mouse_init();desktop();
 for(;;){
  if(mouse_poll()){
   int hit=shell_hit_test(mouse_x,mouse_y);
   if(hit==SHELL_HIT_START){handle_start();desktop();}
   else if(hit==SHELL_HIT_PROGRAM_MANAGER){program_manager();desktop();}
   else if(hit==SHELL_HIT_NEW_FOLDER){app_clouds_folder();desktop();}
   else if(hit==SHELL_HIT_MY_COMPUTER){app_files();desktop();}
   else if(hit==SHELL_HIT_RECYCLE_BIN){app_recycle_bin();desktop();}
   else if(hit==SHELL_HIT_PAINT){app_paint();desktop();}
   else if(hit==SHELL_HIT_NOTEPAD){app_notepad();desktop();}
   else if(hit==SHELL_HIT_INTERNET_EXPLORER){app_internet_explorer();desktop();}
   else if(hit==SHELL_HIT_NEWS){app_internet_explorer();desktop();}
  }
  cursor_draw();
 }
}
