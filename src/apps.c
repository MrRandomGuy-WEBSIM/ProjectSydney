#include <stdint.h>
#include <stddef.h>

extern void app_page(const char *);
extern void app_print(const char *);
extern char app_key(void);
extern void app_write(unsigned int, unsigned int, char, unsigned char);
extern int app_wait(unsigned int);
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
 unsigned int x=0,y=8;
 app_page("Sydney Notepad");
 app_print("Session note (RAM only; cleared on reboot)\nType text. ENTER = newline, BACKSPACE = erase,\nESC = exit.\n\n");
 for (;;) {
  char k=app_key();
  if(k==27) return;
  if(k=='\b') { if(note_len) { note_len--; if(x) x--; else if(y>6) { y--; x=0; } app_write(x,y,' ',0x70); } }
  else if(k=='\n') { if(note_len<sizeof(note)-1) { note[note_len++]='\n'; x=0; y++; } }
  else if(k>=32&&k<=126&&note_len<sizeof(note)-1&&y<22) { note[note_len++]=k; app_write(x,y,k,0x70); if(++x>=78) { x=0; y++; } }
 }
}
void app_files(void) {
 app_page("File Manager");
 app_print("My Computer\n\nC:\\\n +-- SYSTEM\\\n +-- WINDOWS\\\n +-- PROGRAMS\\\n +-- DOCUMENTS\\\n +-- TEMP\\\n\nVirtual directory listing only. Disk and filesystem\ndrivers are not implemented, so files cannot yet be\ncreated, opened or saved on storage.");
 app_pause();
}
static inline void clock_out(unsigned short p,unsigned char v) { __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline unsigned char clock_in(unsigned short p) { unsigned char v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }
static int from_bcd(unsigned char v) { return (v&15)+((v>>4)*10); }
void app_clock(void) {
 app_page("System Clock");
 clock_out(0x70,4); unsigned char h=clock_in(0x71);
 clock_out(0x70,2); unsigned char m=clock_in(0x71);
 clock_out(0x70,0); unsigned char sec=clock_in(0x71);
 clock_out(0x70,7); unsigned char d=clock_in(0x71);
 clock_out(0x70,8); unsigned char mo=clock_in(0x71);
 clock_out(0x70,9); unsigned char yr=clock_in(0x71);
 clock_out(0x70,0x0B); unsigned char mode=clock_in(0x71);
 if(!(mode&4)) { h=from_bcd(h);m=from_bcd(m);sec=from_bcd(sec);d=from_bcd(d);mo=from_bcd(mo);yr=from_bcd(yr); }
 char out[32]; unsigned int i=0; unsigned char vals[6]={h,m,sec,d,mo,yr};
 for(unsigned int j=0;j<6;j++) { unsigned char v=vals[j]; out[i++]=(char)('0'+(v/10)%10); out[i++]=(char)('0'+v%10); if(j==0||j==1)out[i++]=':'; else if(j==2||j==3)out[i++]='/'; }
 out[i]=0; app_print("PC hardware clock\n\nTime: "); app_print(out); app_print("\n\nDate format: DD/MM/YY\nThis reads the motherboard RTC.");
 app_pause();
}
static int read_number(const char **p,int *ok) {
 int sign=1,v=0; if(**p=='-'){sign=-1;(*p)++;}
 if(**p<'0'||**p>'9'){*ok=0;return 0;}
 while(**p>='0'&&**p<='9'){v=v*10+(**p-'0');(*p)++;} return v*sign;
}
void app_calc(const char *s) {
 app_page("Sydney Calculator");
 while(*s==' ')s++;
 int ok=1,a=read_number(&s,&ok); char op=*s++; int b=read_number(&s,&ok);
 while(*s==' ') { s++; }
 if(*s) ok=0;
 if(!ok) app_print("Usage: CALC 12+4 (integer arithmetic)");
 else {
  int result=0;
  if(op=='+')result=a+b; else if(op=='-')result=a-b; else if(op=='*')result=a*b; else if(op=='/'&&b)result=a/b; else ok=0;
  if(!ok) app_print("Unsupported operation or division by zero.");
  else {
   char digits[16]; unsigned int n=0; unsigned int v;
   if(result<0){digits[n++]='-';v=(unsigned int)(-(result+1))+1;}else v=(unsigned int)result;
   char rev[12];unsigned int r=0;do{rev[r++]=(char)('0'+v%10);v/=10;}while(v&&r<11);
   while(r) { digits[n++]=rev[--r]; }
   digits[n]=0; app_print("Result: "); app_print(digits);
  }
 }
 app_pause();
}
void app_sound(void) {
 app_page("Sound Settings");
 app_print("OPL3 FM synthesiser\n\n1 - Play test tone\nESC - Return\n\nMany modern PCs do not expose OPL3 hardware.");
 for (;;) { char k=app_key(); if(k==27) return; if(k=='1') app_sound_test(); }
}
void app_saver(void) {
 int x=2,y=4,dx=1,dy=1;
 app_page("Screen Saver");
 for(int i=0;i<180;i++) { app_write((unsigned)x,(unsigned)y,' ',0x00); app_write((unsigned)x,(unsigned)y,'S',0x0B); if(app_wait(120000)) return; if(x<=1||x>=76)dx=-dx; if(y<=2||y>=20)dy=-dy; x+=dx;y+=dy; }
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
