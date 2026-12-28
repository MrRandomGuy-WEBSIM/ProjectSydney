#include <stdint.h>
#include <stddef.h>

static volatile uint32_t *fb;
static uint32_t pitch, screen_w, screen_h;
static int active;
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
 case '|':return 4; case '\\':return 4; default:return 0;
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
 if(!address||bpp!=32||type!=1||screen_w<640||screen_h<480)return;
 fb=(volatile uint32_t*)(uintptr_t)address; active=1;
}
int gfx_active(void){return active;}
static void rect(unsigned int x,unsigned int y,unsigned int w,unsigned int h,uint32_t c){for(unsigned int yy=y;yy<y+h;yy++)for(unsigned int xx=x;xx<x+w;xx++)pixel(xx,yy,c);}
void gfx_desktop(void) {
 if(!active)return; origin_x=origin_y=0;
 rect(0,0,screen_w,screen_h,rgb(1));
 rect(0,0,screen_w,28,rgb(9));
 rect(0,screen_h-34,screen_w,34,rgb(7));
 rect(4,screen_h-30,62,26,rgb(1));
 rect(72,screen_h-29,screen_w-76,24,rgb(7));
}
void gfx_window_begin(const char *title) {
 if(!active)return;
 origin_x=6;origin_y=3;
 rect(54,34,screen_w-108,screen_h-92,rgb(0));
 rect(58,38,screen_w-116,screen_h-100,rgb(7));
 rect(58,38,screen_w-116,28,rgb(1));
 unsigned int x=origin_x,y=origin_y;
 while(*title&&x<73){for(int r=0;r<7;r++){uint8_t bits=glyph(*title,r);for(int b=0;b<5;b++)if(bits&(1<<(4-b))){pixel(x*10+1+b*2,y*20+4+r*2,rgb(15));pixel(x*10+2+b*2,y*20+4+r*2,rgb(15));}}x++;title++;}
 rect(64,69,screen_w-128,screen_h-165,rgb(7));
}
void gfx_clear(void) {
 if(!active)return;
 rect(0,0,screen_w,screen_h,rgb(1));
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
