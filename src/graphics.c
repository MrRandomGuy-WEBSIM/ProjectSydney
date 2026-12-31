#include <stdint.h>
#include <stddef.h>

static volatile uint32_t *fb;
static uint32_t pitch, screen_w, screen_h;
static int active;
static uint8_t desktop_background=1;
static unsigned int origin_x, origin_y;

static const uint8_t palette[16][3] = {
 {0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},{170,85,0},{170,170,170},
 {85,85,85},{85,85,255},{85,255,85},{85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255}
};
static uint32_t rgb(uint8_t c) { return ((uint32_t)palette[c&15][0]<<16)|((uint32_t)palette[c&15][1]<<8)|palette[c&15][2]; }

static uint8_t glyph(char c, int row) {
 if(c>='a'&&c<='z') c-=32;
 static const uint8_t letters[26][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
 {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},
 {14,4,4,4,4,4,14},{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
 {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
 {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
 };
 static const uint8_t digits[10][7]={
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
 {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
 {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
 };
 if(row<0||row>6)return 0;
 if(c>='A'&&c<='Z')return letters[c-'A'][row];
 if(c>='0'&&c<='9')return digits[c-'0'][row];
 switch(c){
 case ' ':return 0; case '.':return row==6?4:0; case ',':return row==5?4:(row==6?8:0);
 case ':':return (row==2||row==5)?4:0; case ';':return row==2?4:(row==5?4:(row==6?8:0));
 case '-':return row==3?14:0; case '_':return row==6?31:0; case '+':return row==3?14:(row==1||row==2||row==4||row==5?4:0);
 case '/':return (uint8_t)(1u<<(row<4?4-row:0)); case '\\':return (uint8_t)(1u<<(row>2?row-2:2));
 case '=':return (row==2||row==4)?31:0; case '!':return row<5?4:(row==6?4:0); case '?':{static const uint8_t q[7]={14,17,1,2,4,0,4};return q[row];}
 case '\'':return row==0?4:0; case '"':return row==0?10:0; case '(':return row==0||row==6?2:4; case ')':return row==0||row==6?8:4;
 case '[':return row==0||row==6?14:8; case ']':return row==0||row==6?14:2; case '<':return row==3?16:(row==2||row==4?8:4); case '>':return row==3?1:(row==2||row==4?2:4);
 case '*':return row==1||row==5?10:(row==2||row==3||row==4?4:0); case '#':return row==2||row==4?31:10; case '%':return row==0||row==6?17:(row==1||row==5?2:4);
 case '|':return 4; default:return 0;
 }
}
static void pixel(unsigned int x,unsigned int y,uint32_t c){if(fb&&x<screen_w&&y<screen_h)*(volatile uint32_t*)((uintptr_t)fb+(uintptr_t)y*pitch+(uintptr_t)x*4)=c;}
void gfx_init(uint32_t mbi) {
 uint32_t flags=*(uint32_t*)(uintptr_t)mbi;
 if(!(flags&(1u<<12)))return;
 uint64_t address=*(uint64_t*)(uintptr_t)(mbi+88);
 pitch=*(uint32_t*)(uintptr_t)(mbi+96);
 screen_w=*(uint32_t*)(uintptr_t)(mbi+100);
 screen_h=*(uint32_t*)(uintptr_t)(mbi+104);
 uint8_t bpp=*(uint8_t*)(uintptr_t)(mbi+108);
 uint8_t type=*(uint8_t*)(uintptr_t)(mbi+109);
 if(!address||bpp!=32||type!=1||screen_w<800||screen_h<500)return;
 fb=(volatile uint32_t*)(uintptr_t)address; active=1;
}
int gfx_active(void){return active;}
void gfx_set_desktop(uint8_t background){desktop_background=(uint8_t)(background&15);}
static void rect(unsigned int x,unsigned int y,unsigned int w,unsigned int h,uint32_t c){for(unsigned int yy=y;yy<y+h;yy++)for(unsigned int xx=x;xx<x+w;xx++)pixel(xx,yy,c);}

static void icon_text(unsigned int x,unsigned int y,const char *s,uint32_t colour) {
 while(*s) { for(int r=0;r<7;r++){uint8_t bits=glyph(*s,r);for(int b=0;b<5;b++)if(bits&(1<<(4-b)))rect(x+b*2,y+r*2,2,2,colour);} x+=12; s++; }
}

extern const uint8_t nt4_folder_closed[1078];
extern const uint8_t nt4_internet[1078];
extern const uint8_t nt4_news[766];
static void draw_nt4_ico(const uint8_t *ico,unsigned int x,unsigned int y,unsigned int size) {
 unsigned int off=ico[18]|((unsigned int)ico[19]<<8)|((unsigned int)ico[20]<<16)|((unsigned int)ico[21]<<24);
 unsigned int palette=off+40;
 for(unsigned int yy=0;yy<size;yy++)for(unsigned int xx=0;xx<size;xx++){
  unsigned int sx=xx*32/size,sy=yy*32/size;
  unsigned int row=31-sy;
  unsigned int packed=ico[off+104+row*16+sx/2];
  unsigned int index=(sx&1)?(packed&15):(packed>>4);
  const uint8_t *p=ico+palette+index*4;
  unsigned int maskoff=off+616+row*4;
  if(ico[maskoff+sx/8]&(0x80>>(sx&7)))continue;
  uint32_t c=((uint32_t)p[2]<<16)|((uint32_t)p[1]<<8)|p[0];
  pixel(x+xx,y+yy,c);
 }
}
static void draw_desktop_icons(void) {
 /* My Computer */
 rect(24,48,44,29,rgb(15)); rect(28,52,36,21,rgb(9));
 rect(40,78,12,4,rgb(15)); rect(34,82,24,3,rgb(15));
 icon_text(16,91,"MY COMPUTER",rgb(15));
 /* Recycle Bin */
 rect(31,128,28,31,rgb(15)); rect(34,132,22,23,rgb(9));
 rect(28,126,34,3,rgb(15)); rect(38,122,14,3,rgb(15));
 icon_text(20,163,"RECYCLE BIN",rgb(15));
 /* Paint */
 rect(112,49,38,30,rgb(15)); rect(116,53,30,22,rgb(6));
 rect(120,57,6,6,rgb(4)); rect(132,57,6,6,rgb(14)); rect(138,66,6,6,rgb(2));
 icon_text(111,91,"PAINT",rgb(15));
 /* Notepad */
 rect(112,128,34,34,rgb(15)); rect(116,132,26,26,rgb(7));
 for(int yy=138;yy<155;yy+=6) rect(120,yy,18,2,rgb(1));
 icon_text(109,165,"NOTEPAD",rgb(15));
 /* Ordinary desktop folder: the Easter egg is found by renaming it. */
 rect(116,224,36,28,rgb(14)); rect(119,218,30,6,rgb(14));
 rect(120,228,28,20,rgb(6));
 icon_text(108,255,"NEW FOLDER",rgb(15));
 /* Original Windows NT 4.0 Internet and news icons. */
 draw_nt4_ico(nt4_internet,28,312,32);
 icon_text(19,350,"INTERNET EXPLORER",rgb(15));
 draw_nt4_ico(nt4_news,118,312,32);
 icon_text(119,350,"NEWS",rgb(15));
 /* Program Manager */
 rect(24,230,44,30,rgb(15)); rect(28,234,36,22,rgb(9));
 rect(32,238,28,3,rgb(15)); rect(32,245,20,3,rgb(15));
 icon_text(16,278,"PROGRAM MGR",rgb(15));
}
static int mouse_drawn;
static int old_mx,old_my;
static uint32_t mouse_under[12*18];
void gfx_mouse_draw(int x,int y,int visible) {
 if(!active)return;
 if(mouse_drawn) {
  for(int yy=0;yy<18;yy++)for(int xx=0;xx<12;xx++)pixel((unsigned)old_mx+xx,(unsigned)old_my+yy,mouse_under[yy*12+xx]);
  mouse_drawn=0;
 }
 if(!visible||x<0||y<0||x+12>=(int)screen_w||y+18>=(int)screen_h)return;
 for(int yy=0;yy<18;yy++)for(int xx=0;xx<12;xx++)mouse_under[yy*12+xx]=*(volatile uint32_t*)((uintptr_t)fb+(uintptr_t)(y+yy)*pitch+(uintptr_t)(x+xx)*4);
 for(int yy=0;yy<16;yy++)for(int xx=0;xx<=yy/2&&xx<9;xx++) {
  if(xx==0||xx==yy/2)pixel((unsigned)x+xx,(unsigned)y+yy,0x000000);
  else pixel((unsigned)x+xx,(unsigned)y+yy,0x00FFFFFF);
 }
 for(int yy=9;yy<17;yy++)for(int xx=0;xx<4;xx++)if(xx+yy/2<11)pixel((unsigned)x+5+xx,(unsigned)y+yy,0x000000);
 old_mx=x;old_my=y;mouse_drawn=1;
}

void gfx_desktop(void) {
 if(!active) return;
 origin_x=origin_y=0;
 rect(0,0,screen_w,screen_h,rgb(desktop_background));
 draw_desktop_icons();
}
void gfx_window_begin(const char *title) {
 if(!active)return;
 /* The text UI is 80 by 25 cells at 10 by 20 pixels per cell. Keep
    the window frame aligned with that logical desktop, not the full
    VBE mode, so the title buttons line up with mouse hit testing. */
 origin_x=6;origin_y=4;
 rect(4,4,792,492,0x000000);
 rect(6,6,788,488,0x00FFFFFF);
 rect(8,8,784,484,0x00C0C0C0);
 rect(10,10,780,24,0x00000080);

 /* NT 3.x title-bar controls: minimise, maximise and close. */
 for(unsigned int bx=704;bx<=748;bx+=22) {
  rect(bx,12,18,18,0x00C0C0C0);
  rect(bx,12,18,2,0x00FFFFFF);
  rect(bx,12,2,18,0x00FFFFFF);
  rect(bx+16,14,2,16,0x00404040);
  rect(bx+2,28,16,2,0x00404040);
 }
 rect(709,25,8,2,0x00000000);
 rect(731,17,10,9,0x00000000);
 rect(733,19,6,5,0x00C0C0C0);
 rect(753,17,10,2,0x00000000);
 rect(757,17,2,10,0x00000000);
 rect(753,25,10,2,0x00000000);

 unsigned int x=16;
 while(*title&&x<68) {
  for(int r=0;r<7;r++) {
   uint8_t bits=glyph(*title,r);
   for(int b=0;b<5;b++) if(bits&(1<<(4-b))) {
    rect(x*10+1+b*2,16+r*2,2,2,0x00FFFFFF);
   }
  }
  x++;
  title++;
 }
 /* Recessed client area, as used by classic NT applications. */
 rect(10,34,780,458,0x00808080);
 rect(12,36,776,454,0x00FFFFFF);
 rect(14,38,772,450,0x00C0C0C0);
}
void gfx_clear(void) {
 if(!active)return;
 rect(0,0,screen_w,screen_h,rgb(desktop_background));
}
void gfx_cell(unsigned int x,unsigned int y,char c,uint8_t attr) {
 if(!active)return;
 x+=origin_x;y+=origin_y;
 unsigned int px=x*10,py=y*20;
 if(px+10>screen_w||py+20>screen_h)return;
 uint32_t fg=rgb(attr&15),bg=rgb((attr>>4)&15);
 rect(px,py,10,20,bg);
 for(int r=0;r<7;r++){uint8_t bits=glyph(c,r);for(int b=0;b<5;b++)if(bits&(1<<(4-b)))rect(px+1+b*2,py+3+r*2,2,2,fg);}
}
void gfx_redraw_cell(unsigned int x,unsigned int y,char c,uint8_t attr){gfx_cell(x,y,c,attr);}
