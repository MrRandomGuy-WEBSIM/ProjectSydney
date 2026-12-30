#include <stdint.h>
#include <stddef.h>
#include "window.h"

extern void app_page(const char *);
extern void app_print(const char *);
extern char app_key(void);
extern char app_key_poll(void);
extern void app_write(unsigned int,unsigned int,char,unsigned char);
extern int app_wait(unsigned int);
extern void app_set_desktop(unsigned char,unsigned char);
extern void app_sound_test(void);
extern int midi_play_clouds(void);
extern int shell_folder_rename(const char *);
extern void app_mouse_show(void);
extern int app_mouse_poll(int *,int *,int *);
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
 static unsigned char canvas[10][52];
 static const unsigned char palette[8]={0x70,0x1F,0x2F,0x4F,0x5F,0x2A,0x3E,0x7F};
 int tool=0,colour_index=1,px=-1,py=-1;
 for(int y=0;y<10;y++)for(int x=0;x<52;x++)canvas[y][x]=0;
 app_page("Sydney Paint");
 app_print("Pencil   Eraser   Fill   Save   Clear\n");
 app_print("Colours: ");
 for(int i=0;i<8;i++){app_write(10+(unsigned)i*3,3,' ',palette[i]);app_write(11+(unsigned)i*3,3,' ',palette[i]);}
 app_print("\nChoose a tool, then draw by holding the left mouse button.");
 app_print("\nThe canvas uses solid colour blocks, not text symbols.");
 for(int y=0;y<10;y++)for(int x=0;x<52;x++)app_write(2+(unsigned)x,7+(unsigned)y,' ',palette[0]);
 for(;;){
  int mx=0,my=0,buttons=0;
  int clicked=app_mouse_poll(&mx,&my,&buttons);
  if(clicked==2)return;
  if(app_key_poll()==27)return;
  int inside=(mx>=2&&mx<54&&my>=7&&my<17);
  if(clicked){
   if(my==2){
    if(mx>=2&&mx<=9)tool=0;
    else if(mx>=11&&mx<=18)tool=1;
    else if(mx>=20&&mx<=25)tool=2;
    else if(mx>=27&&mx<=32){
     char out[530];size_t n=0;
     for(int y=0;y<10;y++){for(int x=0;x<52;x++)out[n++]=(char)('0'+canvas[y][x]);out[n++]='\n';}
     if(fs_write("PAINT.TXT",(const uint8_t*)out,n))app_print("\nSaved PAINT.TXT");
     else app_print("\nNo writable FAT16 disk found.");
    }else if(mx>=34&&mx<=40){
     for(int y=0;y<10;y++)for(int x=0;x<52;x++){canvas[y][x]=0;app_write(2+(unsigned)x,7+(unsigned)y,' ',palette[0]);}
    }
   }else if(my==3&&mx>=10&&mx<34){
    int p=(mx-10)/3;if(p>=0&&p<8)colour_index=p;
   }
   if(inside&&tool==2){
    for(int y=0;y<10;y++)for(int x=0;x<52;x++){canvas[y][x]=(unsigned char)colour_index;app_write(2+(unsigned)x,7+(unsigned)y,' ',palette[colour_index]);}
   }
  }
  if(buttons&&inside&&tool!=2){
   int x=mx-2,y=my-7;
   if(x!=px||y!=py){
    px=x;py=y;
    unsigned char c=(unsigned char)(tool==0?colour_index:0);
    canvas[y][x]=c;
    app_write((unsigned)mx,(unsigned)my,' ',palette[c]);
   }
  }else{px=-1;py=-1;}
  app_mouse_show();
  for(volatile unsigned int wait=0;wait<30000;wait++)__asm__ volatile("pause");
 }
}
static char note[512];static size_t note_len;
static void note_cursor(unsigned int *x,unsigned int *y){
 *x=2;*y=5;
 for(size_t i=0;i<note_len;i++){
  if(note[i]=='\n'){*x=0;(*y)++;}
  else if(++(*x)>=80){*x=0;(*y)++;}
 }
}
static void notepad_status(const char *message){
 for(unsigned int i=0;i<72;i++)app_write(i,23,' ',0x70);
 for(unsigned int i=0;message[i]&&i<72;i++)app_write(i,23,message[i],0x70);
}
static void notepad_redraw(unsigned int *x,unsigned int *y){
 app_page("Sydney Notepad");
 app_print("F2 = save NOTE.TXT   F3 = load NOTE.TXT   ESC = close\nENTER = newline, BACKSPACE = erase\n\n");
 app_print(note);
 note_cursor(x,y);
}
void app_notepad(void){
 unsigned int x=2,y=5;
 app_page("Sydney Notepad");
 app_print("F2 = save NOTE.TXT   F3 = load NOTE.TXT   ESC = close\nENTER = newline, BACKSPACE = erase\n\n");
 int loaded=fs_read("NOTE.TXT",(uint8_t*)note,sizeof(note)-1);
 if(loaded>0){note_len=(size_t)loaded;note[note_len]=0;app_print(note);}
 else{note_len=0;note[0]=0;}
 note_cursor(&x,&y);
 for(;;){
  char k=app_key();
  if(k==27)return;
  if(k==2){
   notepad_status(fs_write("NOTE.TXT",(const uint8_t*)note,note_len)?"Saved NOTE.TXT":"No writable FAT16 disk found.");
   continue;
  }
  if(k==3){
   int n=fs_read("NOTE.TXT",(uint8_t*)note,sizeof(note)-1);
   if(n>=0){
    note_len=(size_t)n;note[note_len]=0;
    notepad_redraw(&x,&y);
    notepad_status("Loaded NOTE.TXT");
   }else notepad_status("NOTE.TXT was not found.");
   continue;
  }
  if(k=='\b'){
   if(note_len){
    char removed=note[--note_len];note[note_len]=0;
    if(removed=='\n')notepad_redraw(&x,&y);
    else{note_cursor(&x,&y);app_write(x,y,' ',0x70);}
   }
  }else if(k=='\n'){
   if(note_len<sizeof(note)-1){note[note_len++]='\n';note[note_len]=0;x=0;y++;}
  }else if(k>=32&&k<=126&&note_len<sizeof(note)-1&&y<22){
   note[note_len++]=k;note[note_len]=0;app_write(x,y,k,0x70);
   if(++x>=80){x=0;y++;}
  }
 }
}

void app_recycle_bin(void){
 app_page("Recycle Bin");
 app_print("THE RECYCLE BIN IS EMPTY.");
 app_pause();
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

typedef struct {const char *cursor;int error;} CalcParser;
static void calc_spaces(CalcParser *p){while(*p->cursor==' ')p->cursor++;}
static int32_t calc_expression(CalcParser *p);
static int32_t calc_primary(CalcParser *p){
 calc_spaces(p);
 if(*p->cursor=='('){
  p->cursor++;
  int32_t value=calc_expression(p);
  calc_spaces(p);
  if(*p->cursor!=')')p->error=1;
  else p->cursor++;
  return value;
 }
 if(*p->cursor<'0'||*p->cursor>'9'){p->error=1;return 0;}
 uint32_t value=0;
 while(*p->cursor>='0'&&*p->cursor<='9'){
  uint32_t digit=(uint32_t)(*p->cursor-'0');
  if(value>((uint32_t)INT32_MAX-digit)/10u){p->error=1;return 0;}
  value=value*10u+digit;
  p->cursor++;
 }
 return (int32_t)value;
}
static int32_t calc_factor(CalcParser *p){
 calc_spaces(p);
 int negative=0;
 while(*p->cursor=='+'||*p->cursor=='-'){
  if(*p->cursor=='-')negative=!negative;
  p->cursor++;calc_spaces(p);
 }
 int32_t value=calc_primary(p);
 if(negative){
  if(value==INT32_MIN){p->error=1;return 0;}
  value=-value;
 }
 return value;
}
static int32_t calc_term(CalcParser *p){
 int32_t value=calc_factor(p);
 while(!p->error){
  calc_spaces(p);
  char op=*p->cursor;
  if(op!='*'&&op!='/')break;
  p->cursor++;
  int32_t right=calc_factor(p);
  if(p->error)break;
  if(op=='*'){
   int64_t result=(int64_t)value*(int64_t)right;
   if(result>INT32_MAX||result<INT32_MIN){p->error=1;break;}
   value=(int32_t)result;
  }else{
   if(right==0||(value==INT32_MIN&&right==-1)){p->error=1;break;}
   value/=right;
  }
 }
 return value;
}
static int32_t calc_expression(CalcParser *p){
 int32_t value=calc_term(p);
 while(!p->error){
  calc_spaces(p);
  char op=*p->cursor;
  if(op!='+'&&op!='-')break;
  p->cursor++;
  int32_t right=calc_term(p);
  if(p->error)break;
  int64_t result=op=='+'?(int64_t)value+right:(int64_t)value-right;
  if(result>INT32_MAX||result<INT32_MIN){p->error=1;break;}
  value=(int32_t)result;
 }
 return value;
}
static void calc_print_number(int32_t result){
 char digits[16];unsigned int n=0;
 uint32_t value;
 if(result<0){digits[n++]='-';value=(uint32_t)(-(result+1))+1u;}
 else value=(uint32_t)result;
 char rev[12];unsigned int r=0;
 do{rev[r++]=(char)('0'+value%10u);value/=10u;}while(value&&r<11);
 while(r)digits[n++]=rev[--r];
 digits[n]=0;
 app_print(digits);
}
void app_calc(const char *initial){
 char expression[64];size_t length=0;
 app_page("Sydney Calculator");
 app_print("Enter an integer expression (+ - * / and parentheses).\\n");
 app_print("ENTER = calculate, ESC = close\\n\\n> ");
 if(initial){
  while(initial[length]&&length<sizeof(expression)-1){
   expression[length]=initial[length];
   app_write(4+(unsigned)length,5,initial[length],0x70);
   length++;
  }
 }else{
  for(;;){
   char k=app_key();
   if(k==27)return;
   if(k=='\\n')break;
   if(k=='\\b'){
    if(length){length--;app_write(4+(unsigned)length,5,' ',0x70);}
   }else if(k>=32&&k<=126&&length<sizeof(expression)-1){
    expression[length]=k;
    app_write(4+(unsigned)length,5,k,0x70);
    length++;
   }
  }
 }
 expression[length]=0;
 CalcParser parser={expression,0};
 int32_t result=calc_expression(&parser);
 calc_spaces(&parser);
 if(parser.error||*parser.cursor){
  app_print("\\n\\nInvalid expression, division by zero, or 32-bit overflow.");
 }else{
  app_print("\\n\\nRESULT: ");
  calc_print_number(result);
 }
 app_pause();
}


void app_sound(void){
 app_page("Sound Settings");app_print("OPL3 FM SYNTHESISER\n\n1 - Play CLOUDS.MID\nESC - Return\n\nPlace CLOUDS.MID in the FAT16 root directory.\nSome modern PCs do not expose OPL3 hardware.");
 for(;;){char k=app_key();if(k==27)return;if(k=='1')app_sound_test();}
}
void app_saver(void){
 int x=2,y=4,dx=1,dy=1;
 app_page("Screen Saver");
 for(;;){
  app_write((unsigned)x,(unsigned)y,'S',0x0B);
  app_mouse_show();
  if(app_wait(120000)){app_write((unsigned)x,(unsigned)y,' ',0x70);window_close();return;}
  app_write((unsigned)x,(unsigned)y,' ',0x70);
  if(x<=1||x>=76)dx=-dx;
  if(y<=2||y>=20)dy=-dy;
  x+=dx;y+=dy;
 }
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
 app_print("THE MICROSOFT WINDOWS 95 PRODUCT TEAM!\n\n");
 app_print("A hidden tribute to the people who made Windows 95.\n\n");
 app_print("PROJECT SYDNEY - WINDOWS 96\n\n");
 app_print("Playing CLOUDS.MID through the OPL3 synthesiser...\n");
 (void)midi_play_clouds();
 app_print("\nPress any key to return.");
 app_key();
}
void app_clouds_folder(void){
 char entered[96];
 for(unsigned int stage=0;stage<3;stage++){
  const char *prompt=stage==0?
   "Rename the ordinary desktop folder named NEW FOLDER.\nEnter its new name, then press ENTER:\n\n":
   "Rename the same folder again. Enter the next name, then press ENTER:\n\n";
  if(!enter_folder_name(prompt,entered,sizeof(entered))){(void)shell_folder_rename("");return;}
  int result=shell_folder_rename(entered);
  if(result==0){
   app_page("Folder Rename");
   app_print("That folder name is not correct.\n\nThe rename sequence has been reset.\n\nPress any key to return.");
   app_key();return;
  }
 }
 app_page("The Microsoft Windows 95 Product Team!");
 app_clouds();
}
void app_about(void){
 app_page("About Project Sydney");app_print("WINDOWS 96\nCODENAME: PROJECT SYDNEY\n\nA 32-BIT X86 OPERATING SYSTEM PROTOTYPE.\nINSPIRED BY WINDOWS 95 AND WINDOWS NT 3.5.\n\nINDEPENDENT HOBBY PROJECT.");app_pause();
}


/* Internet Explorer shell. Network transport is not implemented yet. */
void app_internet_explorer(void){
 char address[96]="http://www.microsoft.com/";
 size_t length=25;
 app_page("Microsoft Internet Explorer");
 app_print("File   Edit   View   Favorites   Tools   Help\n");
 app_print("Back   Forward   Stop   Refresh   Home\n\n");
 app_print("Address: ");
 for(size_t i=0;i<length;i++)app_write(11+(unsigned)i,3,address[i],0x70);
 app_print("\n\n");
 app_print("Microsoft Internet Explorer\n");
 app_print("Welcome to the World Wide Web\n\n");
 app_print("Type a web address and press ENTER.\n");
 app_print("This browser interface is an early prototype.\n");
 app_print("Internet networking is not available in this build yet.\n");
 app_print("\nESC = close   F2 = home page\n");
 for(;;){
  char k=app_key();
  if(k==27)return;
  if(k==2){length=25;address[length]=0;app_page("Microsoft Internet Explorer");app_print("Address: ");for(size_t i=0;i<length;i++)app_write(11+(unsigned)i,3,address[i],0x70);app_print("\n\nInternet Explorer\nHome page: http://www.microsoft.com/\n\nNetwork access is not available in this build.");continue;}
  if(k=='\\b'){if(length){length--;app_write(11+(unsigned)length,3,' ',0x70);}continue;}
  if(k=='\\n'){
   address[length]=0;
   app_page("Microsoft Internet Explorer");
   app_print("Address: ");app_print(address);
   app_print("\n\nInternet Explorer cannot display this page.\n\nThe network stack and HTTP client are not implemented\nin this Project Sydney build.\n\nThe address has been retained in the address bar.");
   continue;
  }
  if(k>=32&&k<=126&&length<sizeof(address)-1){address[length++]=k;app_write(11+(unsigned)length-1,3,k,0x70);}
 }
}
