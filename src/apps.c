#include <stdint.h>
#include <stddef.h>

extern void app_page(const char *);
extern void app_print(const char *);
extern char app_key(void);
extern void app_write(unsigned int,unsigned int,char,unsigned char);
extern int app_wait(unsigned int);
extern void app_set_desktop(unsigned char,unsigned char);
extern void app_sound_test(void);
extern void app_mouse_show(void);
extern int fs_is_mounted(void);
extern int fs_list(char *,size_t);
extern int fs_read(const char *,uint8_t *,size_t);
extern int fs_write(const char *,const uint8_t *,size_t);

static void app_pause(void){app_print("\n\nSelect the close button to return to the desktop.");app_key();}

void app_control(void){
 app_page("Control Panel");
 app_print("DISPLAY SETTINGS\n\n1 - Blue desktop\n2 - Black desktop\n3 - Green desktop\n4 - Grey desktop\n\nPress 1-4, or ESC.");
 for(;;){char k=app_key();if(k==27)return;if(k>='1'&&k<='4'){static const unsigned char bg[4]={1,0,2,7};static const unsigned char fg[4]={7,7,15,0};app_set_desktop(fg[k-'1'],bg[k-'1']);return;}}
}

void app_paint(void){
 static char canvas[10][52]; static unsigned char shades[10][52];
 static const unsigned char palette[8]={0x70,0x1F,0x2F,0x4F,0x5F,0x2A,0x3E,0x7F};
 int tool=0,colour_index=1,px=-1,py=-1;
 for(int y=0;y<10;y++)for(int x=0;x<52;x++){canvas[y][x]=' ';shades[y][x]=palette[colour_index];}
 app_page("Sydney Paint");
 app_print(" [Pencil]  [Eraser]  [Fill]  [Save]  [Clear]\n");
 app_print("Colours: ");
 for(int i=0;i<8;i++){app_write(10+(unsigned)i*3,3,' ',palette[i]);app_write(11+(unsigned)i*3,3,' ',palette[i]);}
 app_print("\nClick and drag to draw. Select a tool or colour with the mouse.");
 for(int y=0;y<10;y++)for(int x=0;x<52;x++)app_write(2+(unsigned)x,6+(unsigned)y,'.',0x70);
 for(;;){ int mx=0,my=0,buttons=0; int clicked=app_mouse_poll(&mx,&my,&buttons);
  int inside=(mx>=2&&mx<54&&my>=6&&my<16);
  if(clicked){
   if(my==2){
    if(mx>=3&&mx<=10)tool=0; else if(mx>=13&&mx<=20)tool=1; else if(mx>=23&&mx<=28)tool=2;
    else if(mx>=31&&mx<=36){ char out[530];size_t n=0; for(int y=0;y<10;y++){for(int x=0;x<52;x++)out[n++]=canvas[y][x];out[n++]='\n';}
     if(fs_write("PAINT.TXT",(const uint8_t*)out,n)){app_print("\nSaved PAINT.TXT");}else{app_print("\nNo writable FAT16 disk found.");}
    }else if(mx>=39&&mx<=45){for(int y=0;y<10;y++)for(int x=0;x<52;x++){canvas[y][x]=' ';shades[y][x]=palette[colour_index];app_write(2+(unsigned)x,6+(unsigned)y,'.',0x70);}}
   }else if(my==3&&mx>=10&&mx<34){int p=(mx-10)/3;if(p>=0&&p<8)colour_index=p;}
   else if(inside&&tool==2){for(int y=0;y<10;y++)for(int x=0;x<52;x++){canvas[y][x]='#';shades[y][x]=palette[colour_index];app_write(2+(unsigned)x,6+(unsigned)y,'#',palette[colour_index]);}}
  }
  if(buttons&&inside&&tool!=2){int x=mx-2,y=my-6;if(x!=px||y!=py){px=x;py=y;if(tool==0){canvas[y][x]='#';shades[y][x]=palette[colour_index];app_write((unsigned)mx,(unsigned)my,'#',palette[colour_index]);}else{canvas[y][x]=' ';shades[y][x]=palette[colour_index];app_write((unsigned)mx,(unsigned)my,'.',0x70);}}}else{px=-1;py=-1;}
  app_mouse_show();
  for(volatile unsigned int wait=0;wait<12000;wait++)__asm__ volatile("pause");
 }
}
static char note[512];static size_t note_len;
void app_notepad(void){
 unsigned int x=0,y=8;
 app_page("Sydney Notepad");
 app_print("F2 = save NOTE.TXT   F3 = load NOTE.TXT   ESC = close\nENTER = newline, BACKSPACE = erase\n\n");
 int loaded=fs_read("NOTE.TXT",(uint8_t*)note,sizeof(note)-1);
 if(loaded>0){note_len=(size_t)loaded;note[note_len]=0;app_print(note);}else note_len=0;
 for(;;){
  char k=app_key();
  if(k==27)return;
  if(k==2){if(fs_write("NOTE.TXT",(const uint8_t*)note,note_len))app_print("\nSaved NOTE.TXT");else app_print("\nNo writable FAT16 disk found.");continue;}
  if(k==3){int n=fs_read("NOTE.TXT",(uint8_t*)note,sizeof(note)-1);if(n>=0){note_len=(size_t)n;note[note_len]=0;app_page("Sydney Notepad");app_print("F2 = save NOTE.TXT   F3 = load NOTE.TXT   ESC = close\n\n");app_print(note);}continue;}
  if(k=='\b'){if(note_len){note_len--;if(x)x--;else if(y>8){y--;x=0;}app_write(x,y,' ',0x70);}}
  else if(k=='\n'){if(note_len<sizeof(note)-1){note[note_len++]='\n';x=0;y++;}}
  else if(k>=32&&k<=126&&note_len<sizeof(note)-1&&y<22){note[note_len++]=k;app_write(x,y,k,0x70);if(++x>=72){x=0;y++;}}
 }
}

void app_files(void){
 app_page("File Manager");
 app_print("MY COMPUTER\n\nC:\\ (FAT16 ROOT)\n");
 if(fs_is_mounted()){char listing[480];int n=fs_list(listing,sizeof(listing));if(n>0)app_print(listing);else app_print("(No files in root directory)");}
 else app_print("No FAT16 disk detected.\nAttach a FAT16-formatted primary-master IDE disk\nto enable persistent file storage.");
 app_pause();
}

static inline void clock_out(unsigned short p,unsigned char v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline unsigned char clock_in(unsigned short p){unsigned char v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static int from_bcd(unsigned char v){return (v&15)+((v>>4)*10);}
void app_clock(void){
 app_page("System Clock");
 clock_out(0x70,4);unsigned char h=clock_in(0x71);
 clock_out(0x70,2);unsigned char m=clock_in(0x71);
 clock_out(0x70,0);unsigned char sec=clock_in(0x71);
 clock_out(0x70,7);unsigned char d=clock_in(0x71);
 clock_out(0x70,8);unsigned char mo=clock_in(0x71);
 clock_out(0x70,9);unsigned char yr=clock_in(0x71);
 clock_out(0x70,0x0B);unsigned char mode=clock_in(0x71);
 if(!(mode&4)){h=from_bcd(h);m=from_bcd(m);sec=from_bcd(sec);d=from_bcd(d);mo=from_bcd(mo);yr=from_bcd(yr);}
 char out[32];unsigned int i=0;unsigned char vals[6]={h,m,sec,d,mo,yr};
 for(unsigned int j=0;j<6;j++){unsigned char v=vals[j];out[i++]=(char)('0'+(v/10)%10);out[i++]=(char)('0'+v%10);if(j==0||j==1)out[i++]=':';else if(j==2||j==3)out[i++]='/';}
 out[i]=0;app_print("PC HARDWARE CLOCK\n\nTIME: ");app_print(out);app_print("\n\nDATE FORMAT: DD/MM/YY");app_pause();
}

static int read_number(const char **p,int *ok){int sign=1,v=0;if(**p=='-'){sign=-1;(*p)++;}if(**p<'0'||**p>'9'){*ok=0;return 0;}while(**p>='0'&&**p<='9'){v=v*10+(*(*p)++-'0');}return v*sign;}
void app_calc(const char *s){
 app_page("Sydney Calculator");while(*s==' ')s++;
 int ok=1,a=read_number(&s,&ok);char op=*s++;int b=read_number(&s,&ok);while(*s==' '){s++;}if(*s)ok=0;
 if(!ok){app_print("Usage: CALC 12+4 (integer arithmetic)");app_pause();return;}
 int result=0;if(op=='+')result=a+b;else if(op=='-')result=a-b;else if(op=='*')result=a*b;else if(op=='/'&&b)result=a/b;else ok=0;
 if(!ok){app_print("Unsupported operation or division by zero.");app_pause();return;}
 char digits[16];unsigned int n=0,v;if(result<0){digits[n++]='-';v=(unsigned int)(-(result+1))+1;}else v=(unsigned int)result;
 char rev[12];unsigned int r=0;do{rev[r++]=(char)('0'+v%10);v/=10;}while(v&&r<11);while(r){digits[n++]=rev[--r];}digits[n]=0;
 app_print("RESULT: ");app_print(digits);app_pause();
}

void app_sound(void){
 app_page("Sound Settings");app_print("OPL3 FM SYNTHESISER\n\n1 - Play test tone\nESC - Return\n\nSome modern PCs do not expose OPL3 hardware.");
 for(;;){char k=app_key();if(k==27)return;if(k=='1')app_sound_test();}
}
void app_saver(void){
 int x=2,y=4,dx=1,dy=1;app_page("Screen Saver");
 for(int i=0;i<180;i++){app_write((unsigned)x,(unsigned)y,' ',0x70);app_write((unsigned)x,(unsigned)y,'S',0x0B);if(app_wait(120000))return;if(x<=1||x>=76)dx=-dx;if(y<=2||y>=20)dy=-dy;x+=dx;y+=dy;}
}
static int enter_folder_name(const char *prompt,char *out,size_t cap){
 app_page("Desktop - New Folder");
 app_print(prompt);
 size_t n=0;
 for(;;){
  char k=app_key();
  if(k==27)return 0;
  if(k=='\n'){out[n]=0;return 1;}
  if(k=='\b'){if(n){n--;app_write(2+(unsigned)n,5,' ',0x70);}continue;}
  if(k>=32&&k<=126&&n+1<cap){out[n++]=k;app_write(2+(unsigned)n-1,5,k,0x70);}
 }
}
void app_clouds(void){
 app_page("Windows 95 Product Team");
 app_print("THE MICROSOFT WINDOWS 95 PRODUCT TEAM\n\n");
 app_print("A hidden tribute to the people who made Windows 95.\n\n");
 app_print("PROJECT SYDNEY - WINDOWS 96\n\n");
 app_print("Press any key to return.");
 app_key();
}
void app_clouds_folder(void){
 static const char *names[3]={
  "and now, the moment you've been waiting for",
  "we proudly present for your viewing pleasure",
  "The Microsoft Windows 95 Product Team!"
 };
 char entered[96];
 for(unsigned int stage=0;stage<3;stage++){
  const char *prompt=stage==0?
   "Create a new folder on the desktop.\nType its name, then press ENTER:\n\n":
   "Rename the folder. Type the next exact name, then press ENTER:\n\n";
  if(!enter_folder_name(prompt,entered,sizeof(entered)))return;
  unsigned int i=0;while(entered[i]&&names[stage][i]&&entered[i]==names[stage][i])i++;
  if(entered[i]!=names[stage][i]){
   app_page("Folder Rename");
   app_print("That folder name is not correct.\n\nThe Windows 95 sequence has been reset.\n\nPress any key to return.");
   app_key();return;
  }
 }
 app_page("Desktop");
 app_print("The Microsoft Windows 95 Product Team!\n\nFolder renamed successfully.\n\nPress ENTER to open the folder.");
 if(app_key()=='\n')app_clouds();
}
void app_about(void){
 app_page("About Project Sydney");app_print("WINDOWS 96\nCODENAME: PROJECT SYDNEY\n\nA 32-BIT X86 OPERATING SYSTEM PROTOTYPE.\nINSPIRED BY WINDOWS 95 AND WINDOWS NT 3.5.\n\nINDEPENDENT HOBBY PROJECT.");app_pause();
}

