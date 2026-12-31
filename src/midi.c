#include <stdint.h>
#include <stddef.h>

#define MIDI_LIMIT 65536
#define MIDI_TRACKS 16
#define MIDI_VOICES 18

extern int fs_read(const char *,uint8_t *,size_t);
extern void app_print(const char *);

static uint8_t file_data[MIDI_LIMIT];
static uint8_t opl_voice_used[MIDI_VOICES];
static uint8_t opl_voice_channel[MIDI_VOICES],opl_voice_note[MIDI_VOICES];
static uint8_t programs[16];

static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static void opl_write(uint16_t reg,uint8_t value){
 uint16_t a=(reg&0x100)?0x38A:0x388, d=(reg&0x100)?0x38B:0x389;
 outb(a,(uint8_t)reg);for(volatile int i=0;i<24;i++)__asm__ volatile("pause");
 outb(d,value);for(volatile int i=0;i<72;i++)__asm__ volatile("pause");
}
static void opl_init(void){
 opl_write(0x04,0x60);opl_write(0x04,0x80);opl_write(0x105,0x01);opl_write(0x001,0x20);
 for(int i=0;i<MIDI_VOICES;i++){opl_voice_used[i]=0;uint16_t bank=(i>=9)?0x100:0;int ch=i%9;opl_write(bank+0xB0+ch,0);}
}
static void wait_us(uint32_t us){
 while(us){
  uint32_t part=us>50000?50000:us;uint16_t count=(uint16_t)((part*1193u)/1000u);
  if(!count)count=1;
  uint8_t gate=inb(0x61);outb(0x61,(uint8_t)((gate&~2u)|1u));
  outb(0x43,0xB0);outb(0x42,(uint8_t)count);outb(0x42,(uint8_t)(count>>8));
  while(!(inb(0x61)&0x20))__asm__ volatile("pause");
  outb(0x61,gate);us-=part;
 }
}
static const uint8_t op_offset[9]={0,1,2,8,9,10,16,17,18};
static uint32_t divide_u64_u32(uint64_t numerator,uint32_t denominator);
static const uint8_t patches[16][8]={
 {1,0,0xF2,0xF2,0x24,0x24,0,1},{3,0,0xE2,0xE2,0x34,0x34,0,1},
 {5,1,0xD3,0xE2,0x45,0x35,0,2},{2,0,0xF3,0xD2,0x24,0x35,0,1},
 {7,1,0xC2,0xD2,0x35,0x25,1,3},{4,0,0xE2,0xC2,0x35,0x35,0,2},
 {8,0,0xF2,0xF2,0x24,0x24,0,1},{6,1,0xD2,0xE2,0x35,0x35,1,2},
 {1,0,0xB2,0xD2,0x45,0x35,0,3},{3,1,0xD2,0xC2,0x35,0x25,0,2},
 {2,0,0xF2,0xE2,0x24,0x24,0,1},{5,1,0xC2,0xD2,0x45,0x35,1,3},
 {9,0,0xE2,0xF2,0x34,0x24,0,1},{4,1,0xD2,0xD2,0x35,0x35,0,2},
 {7,0,0xF2,0xE2,0x24,0x34,0,1},{2,1,0xC2,0xE2,0x45,0x25,1,3}
};
static void set_voice(int v,int program,int velocity,int note){
 int bank=v>=9?0x100:0,ch=v%9,off=op_offset[ch],mod=off,car=off+3;
 const uint8_t*p=patches[(program/8)%16];
 opl_write(bank+0x20+mod,(uint8_t)(0x20|(p[0]&15)));
 opl_write(bank+0x20+car,(uint8_t)(0x20|(p[1]&15)));
 opl_write(bank+0x40+mod,(uint8_t)(0x3F));
 int attenuation=(127-velocity)*40/127;
 opl_write(bank+0x40+car,(uint8_t)((p[1]&0xC0)|((p[1]+attenuation)&0x3F)));
 opl_write(bank+0x60+mod,p[2]);opl_write(bank+0x60+car,p[3]);
 opl_write(bank+0x80+mod,p[4]);opl_write(bank+0x80+car,p[5]);
 opl_write(bank+0xE0+mod,p[6]);opl_write(bank+0xE0+car,p[6]);
 opl_write(bank+0xC0+ch,(uint8_t)(0x30|(p[7]&15)));
 uint64_t hz=(uint64_t)440<<16;
 int semitone=note-69;
 while(semitone>0){hz=(hz*69433u)>>16;semitone--;}
 while(semitone<0){hz=(hz*61858u)>>16;semitone++;}
 int block=0;while(block<7&&divide_u64_u32(hz*(1u<<(20-block)),49716u<<16)>1023u)block++;
 int fnum=(int)divide_u64_u32(hz*(1u<<(20-block))+(49716u<<15),49716u<<16);
 if(fnum>1023)fnum=1023;
 opl_write(bank+0xA0+ch,(uint8_t)fnum);
 opl_write(bank+0xB0+ch,(uint8_t)(((fnum>>8)&3)|(block<<2)|0x20));
}
static void note_on(uint8_t channel,uint8_t note,uint8_t velocity){
 if(!velocity){for(int i=0;i<MIDI_VOICES;i++)if(opl_voice_used[i]&&opl_voice_channel[i]==channel&&opl_voice_note[i]==note){uint16_t b=i>=9?0x100:0;opl_write(b+0xB0+i%9,0);opl_voice_used[i]=0;}return;}
 int v=-1;for(int i=0;i<MIDI_VOICES;i++)if(!opl_voice_used[i]){v=i;break;}
 if(v<0)v=0;
 if(opl_voice_used[v]){uint16_t b=v>=9?0x100:0;opl_write(b+0xB0+v%9,0);}
 opl_voice_used[v]=1;opl_voice_channel[v]=channel;opl_voice_note[v]=note;
 set_voice(v,programs[channel],velocity,note);
}
static void note_off(uint8_t channel,uint8_t note){
 for(int i=0;i<MIDI_VOICES;i++)if(opl_voice_used[i]&&opl_voice_channel[i]==channel&&opl_voice_note[i]==note){
  uint16_t b=i>=9?0x100:0;opl_write(b+0xB0+i%9,0);opl_voice_used[i]=0;
 }
}
static void stop_all(void){for(int i=0;i<MIDI_VOICES;i++)if(opl_voice_used[i])note_off(opl_voice_channel[i],opl_voice_note[i]);}
static uint32_t be32(const uint8_t*p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static uint16_t be16(const uint8_t*p){return (uint16_t)(((uint16_t)p[0]<<8)|p[1]);}
static uint32_t vlq(const uint8_t*d,size_t end,size_t*pos){
 uint32_t v=0;for(int i=0;i<4&&*pos<end;i++){uint8_t b=d[(*pos)++];v=(v<<7)|(b&0x7F);if(!(b&0x80))break;}return v;
}
static uint32_t divide_u64_u32(uint64_t numerator,uint32_t denominator){
 if(!denominator)return 0;
 uint64_t remainder=0;
 uint32_t quotient=0;
 for(int bit=63;bit>=0;bit--){
  remainder=(remainder<<1)|((numerator>>(unsigned)bit)&1u);
  if(remainder>=denominator){
   remainder-=denominator;
   if(bit<32)quotient|=(uint32_t)1u<<(unsigned)bit;
  }
 }
 return quotient;
}
typedef struct {size_t pos,end;uint32_t tick;uint8_t running,active;} Track;
static void dispatch_event(const uint8_t*d,size_t end,size_t*pos,uint8_t*running,uint32_t*tempo){
 if(*pos>=end)return;
 uint8_t s=d[*pos++];if(s&0x80){if(s<0xF0)*running=s;}else{if(!*running)return;(*pos)--;s=*running;}
 if(s==0xFF){
  if(*pos>=end)return;
  uint8_t type=d[(*pos)++];uint32_t n=vlq(d,end,pos);
  if(n>end-*pos)n=(uint32_t)(end-*pos);
  if(type==0x51&&n==3)*tempo=((uint32_t)d[*pos]<<16)|((uint32_t)d[*pos+1]<<8)|d[*pos+2];
  *pos+=n;return;
 }
 if(s==0xF0||s==0xF7){uint32_t n=vlq(d,end,pos);if(n>end-*pos)n=(uint32_t)(end-*pos);*pos+=n;return;}
 uint8_t kind=s&0xF0,ch=s&15;if(*pos>=end)return;
 uint8_t a=d[(*pos)++],b=0;if(kind!=0xC0&&kind!=0xD0){if(*pos>=end)return;b=d[(*pos)++];}
 if(kind==0x90)note_on(ch,a,b);
 else if(kind==0x80)note_off(ch,a);
 else if(kind==0xC0)programs[ch]=a;
}
int midi_play_clouds(void){
 int size=fs_read("CLOUDS.MID",file_data,sizeof(file_data));
 if(size<14||file_data[0]!='M'||file_data[1]!='T'||file_data[2]!='h'||file_data[3]!='d'){
  app_print("\nCLOUDS.MID was not found in the FAT16 root directory.");return 0;
 }
 uint32_t hlen=be32(file_data+4);uint16_t format=be16(file_data+8),tracks=be16(file_data+10),division=be16(file_data+12);
 if(format>1||!tracks||tracks>MIDI_TRACKS||!division||(division&0x8000)||8+hlen>(uint32_t)size){app_print("\\nCLOUDS.MID has an unsupported MIDI format.");return 0;}
 Track t[MIDI_TRACKS];size_t p=8+hlen;uint32_t tempo=500000,current=0;
 for(int i=0;i<16;i++)programs[i]=0;
 for(int i=0;i<tracks;i++){
  if(p+8>(size_t)size||file_data[p]!='M'||file_data[p+1]!='T'||file_data[p+2]!='r'||file_data[p+3]!='k')return 0;
  uint32_t n=be32(file_data+p+4);p+=8;if(n>(size_t)size-p)return 0;
  t[i].pos=p;t[i].end=p+n;t[i].running=0;t[i].active=1;
  t[i].tick=vlq(file_data,t[i].end,&t[i].pos);p+=n;
 }
 opl_init();
 for(;;){
  int selected=-1;uint32_t next=0xFFFFFFFF;
  for(int i=0;i<tracks;i++)if(t[i].active&&t[i].tick<next){next=t[i].tick;selected=i;}
  if(selected<0)break;
  if(next>current){uint32_t ticks=next-current;uint32_t us=(ticks/division)*tempo+((ticks%division)*tempo)/division;while(us){uint32_t part=us>50000?50000:us;wait_us(part);us-=part;}current=next;}
  int processed=0;
  for(int i=0;i<tracks;i++)if(t[i].active&&t[i].tick==current){
   dispatch_event(file_data,t[i].end,&t[i].pos,&t[i].running,&tempo);processed++;
   if(t[i].pos>=t[i].end)t[i].active=0;
   else t[i].tick=current+vlq(file_data,t[i].end,&t[i].pos);
  }
  if(!processed)break;
 }
 stop_all();opl_write(0x105,0);return 1;
}
