#include <stdint.h>
#include <stddef.h>

#define ATA_DATA 0x1F0
#define ATA_ERROR 0x1F1
#define ATA_SECCOUNT 0x1F2
#define ATA_LBA0 0x1F3
#define ATA_LBA1 0x1F4
#define ATA_LBA2 0x1F5
#define ATA_DRIVE 0x1F6
#define ATA_STATUS 0x1F7
#define ATA_COMMAND 0x1F7
#define ATA_CONTROL 0x3F6

static uint32_t fat_lba, root_lba, data_lba;
static uint32_t root_sectors, fat_sectors, cluster_count;
static uint16_t root_entries;
static uint8_t sectors_per_cluster, fat_count;
static int mounted;
static uint8_t sector[512];

static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outw(uint16_t p,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static inline uint16_t inw(uint16_t p){uint16_t v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static uint16_t u16(const uint8_t*p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t u32(const uint8_t*p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static int ata_wait(int data){for(unsigned int i=0;i<1000000;i++){uint8_t s=inb(ATA_STATUS);if(s==0xFF)return 0;if(s&0x01)return 0;if(!(s&0x80)&&(!data||(s&0x08)))return 1;}return 0;}
static int ata_read(uint32_t lba,uint8_t*dst){
 if(lba>=0x10000000)return 0;
 outb(ATA_DRIVE,(uint8_t)(0xE0|((lba>>24)&0x0F)));outb(ATA_CONTROL,0);
 outb(ATA_SECCOUNT,1);outb(ATA_LBA0,(uint8_t)lba);outb(ATA_LBA1,(uint8_t)(lba>>8));outb(ATA_LBA2,(uint8_t)(lba>>16));outb(ATA_COMMAND,0x20);
 if(!ata_wait(1))return 0;
 for(int i=0;i<256;i++){uint16_t w=inw(ATA_DATA);dst[i*2]=(uint8_t)w;dst[i*2+1]=(uint8_t)(w>>8);}
 return 1;
}
static int ata_write(uint32_t lba,const uint8_t*src){
 if(lba>=0x10000000)return 0;
 outb(ATA_DRIVE,(uint8_t)(0xE0|((lba>>24)&0x0F)));outb(ATA_CONTROL,0);
 outb(ATA_SECCOUNT,1);outb(ATA_LBA0,(uint8_t)lba);outb(ATA_LBA1,(uint8_t)(lba>>8));outb(ATA_LBA2,(uint8_t)(lba>>16));outb(ATA_COMMAND,0x30);
 if(!ata_wait(1))return 0;
 for(int i=0;i<256;i++){uint16_t w=(uint16_t)src[i*2]|((uint16_t)src[i*2+1]<<8);outw(ATA_DATA,w);}
 outb(ATA_COMMAND,0xE7);return ata_wait(0);
}
static int fat_entry(uint16_t cluster,uint16_t*value){
 uint32_t lba=fat_lba+((uint32_t)cluster*2)/512;
 if(!ata_read(lba,sector))return 0;
 *value=u16(sector+(((uint32_t)cluster*2)%512));return 1;
}
static int set_fat_entry(uint16_t cluster,uint16_t value){
 uint32_t offset=(uint32_t)cluster*2,lba=fat_lba+offset/512;
 if(!ata_read(lba,sector))return 0;
 sector[offset%512]=(uint8_t)value;sector[offset%512+1]=(uint8_t)(value>>8);
 for(uint8_t f=0;f<fat_count;f++)if(!ata_write(fat_lba+(uint32_t)f*fat_sectors+offset/512,sector))return 0;
 return 1;
}
static uint32_t cluster_lba(uint16_t c){return data_lba+((uint32_t)c-2)*sectors_per_cluster;}
static void make_name(const char*name,uint8_t out[11]){
 for(int i=0;i<11;i++)out[i]=' ';
 int i=0;while(*name&&*name!='.'&&i<8){char c=*name++;if(c>='a'&&c<='z')c-=32;out[i++]=(uint8_t)c;}
 if(*name=='.'){name++;i=8;int j=0;while(*name&&j<3){char c=*name++;if(c>='a'&&c<='z')c-=32;out[i++]=(uint8_t)c;j++;}}
}
static int find_entry(const char*name,uint8_t entry[32],uint32_t*entry_lba,unsigned int*entry_off){
 uint8_t wanted[11];make_name(name,wanted);
 for(uint32_t s=0;s<root_sectors;s++){if(!ata_read(root_lba+s,sector))return 0;
  for(unsigned int o=0;o<512;o+=32){if(sector[o]==0)return 0;if(sector[o]==0xE5||sector[o+11]==0x0F)continue;
   int same=1;for(int i=0;i<11;i++)if(sector[o+i]!=wanted[i])same=0;
   if(same){for(int i=0;i<32;i++)entry[i]=sector[o+i];*entry_lba=root_lba+s;*entry_off=o;return 1;}
  }
 }return 0;
}
static int find_free_entry(uint32_t*lba,unsigned int*off){
 for(uint32_t s=0;s<root_sectors;s++){if(!ata_read(root_lba+s,sector))return 0;for(unsigned int o=0;o<512;o+=32)if(sector[o]==0||sector[o]==0xE5){*lba=root_lba+s;*off=o;return 1;}}
 return 0;
}
int fs_init(void){
 mounted=0;uint8_t b[512];if(!ata_read(0,b))return 0;uint32_t start=0;
 if(!(b[510]==0x55&&b[511]==0xAA))return 0;
 if(u16(b+11)!=512){int found=0;for(int p=0;p<4;p++){uint8_t*e=b+446+p*16;if(e[4]==0x04||e[4]==0x06||e[4]==0x0E){start=u32(e+8);found=1;break;}}if(!found||!ata_read(start,b))return 0;}
 if(u16(b+11)!=512||!b[13]||!u16(b+14)||!b[16]||!u16(b+17)||!u16(b+22))return 0;
 sectors_per_cluster=b[13];fat_count=b[16];root_entries=u16(b+17);fat_sectors=u16(b+22);
 root_sectors=((uint32_t)root_entries*32+511)/512;fat_lba=start+u16(b+14);root_lba=fat_lba+(uint32_t)fat_count*fat_sectors;data_lba=root_lba+root_sectors;
 uint32_t total=u16(b+19);if(!total)total=u32(b+32);cluster_count=(total-(data_lba-start))/sectors_per_cluster;
 if(cluster_count<4085||cluster_count>=65525)return 0;
 mounted=1;return 1;
}
int fs_is_mounted(void){return mounted;}
int fs_list(char *out,size_t cap) {
 if(!mounted||!out||!cap) return 0;
 size_t n=0;
 for(uint32_t s=0;s<root_sectors;s++) {
  if(!ata_read(root_lba+s,sector)) break;
  for(unsigned int o=0;o<512;o+=32) {
   if(sector[o]==0) { out[n]=0; return (int)n; }
   if(sector[o]==0xE5||(sector[o+11]&0x18)) continue;
   for(int i=0;i<8&&sector[o+i]!=' ';i++) if(n+1<cap) out[n++]=(char)sector[o+i];
   int ext=0;
   for(int i=8;i<11;i++) if(sector[o+i]!=' ') ext=1;
   if(ext&&n+1<cap) out[n++]='.';
   if(ext) for(int i=8;i<11&&sector[o+i]!=' ';i++) if(n+1<cap) out[n++]=(char)sector[o+i];
   if(n+1<cap) out[n++]='\n';
  }
 }
 out[n<cap?n:cap-1]=0;
 return (int)n;
}

int fs_read(const char *name,uint8_t *out,size_t cap) {
 if(!mounted||!out) return -1;
 uint8_t e[32];uint32_t el;unsigned int eo;
 if(!find_entry(name,e,&el,&eo)) return -1;
 uint32_t size=u32(e+28);
 if(size>cap) size=(uint32_t)cap;
 uint16_t c=u16(e+26);uint32_t copied=0;
 while(c>=2&&c<0xFFF0&&copied<size) {
  for(uint8_t s=0;s<sectors_per_cluster&&copied<size;s++) {
   if(!ata_read(cluster_lba(c)+s,sector)) return -1;
   for(int i=0;i<512&&copied<size;i++) out[copied++]=sector[i];
  }
  uint16_t next;
  if(!fat_entry(c,&next)) return -1;
  c=next;
 }
 return (int)copied;
}

int fs_write(const char *name,const uint8_t *data,size_t len) {
 if(!mounted||(!data&&len)||len>0x7FFFFFFF) return 0;
 uint8_t e[32];uint32_t el;unsigned int eo;
 int exists=find_entry(name,e,&el,&eo);
 uint16_t old=exists?u16(e+26):0,first=0,previous=0;
 size_t done=0;
 while(done<len) {
  uint16_t c=2;int found=0;
  while(c<0xFFF0) {
   uint16_t v;
   if(!fat_entry(c,&v)) return 0;
   if(v==0) { found=1;break; }
   c++;
  }
  if(!found) return 0;
  if(!first) first=c;
  if(previous&&!set_fat_entry(previous,c)) return 0;
  if(!set_fat_entry(c,0xFFFF)) return 0;
  for(uint8_t s=0;s<sectors_per_cluster;s++) {
   for(int i=0;i<512;i++) sector[i]=0;
   for(int i=0;i<512&&done<len;i++) sector[i]=data[done++];
   if(!ata_write(cluster_lba(c)+s,sector)) return 0;
  }
  previous=c;
 }
 if(old) {
  uint16_t c=old;
  while(c>=2&&c<0xFFF0) {
   uint16_t n;
   if(!fat_entry(c,&n)) break;
   if(!set_fat_entry(c,0)) return 0;
   if(n>=0xFFF8) break;
   c=n;
  }
 }
 if(!exists&&!find_free_entry(&el,&eo)) return 0;
 if(!ata_read(el,sector)) return 0;
 uint8_t *entry=sector+eo;
 if(!exists) {
  uint8_t nm[11];make_name(name,nm);
  for(int i=0;i<11;i++) entry[i]=nm[i];
  entry[11]=0x20;
 }
 entry[26]=(uint8_t)first;entry[27]=(uint8_t)(first>>8);
 entry[28]=(uint8_t)len;entry[29]=(uint8_t)(len>>8);
 entry[30]=(uint8_t)(len>>16);entry[31]=(uint8_t)(len>>24);
 return ata_write(el,sector);
}

static uint32_t ata_primary_master_sectors(void) {
 outb(ATA_DRIVE,0xA0);outb(ATA_CONTROL,0);
 outb(ATA_SECCOUNT,0);outb(ATA_LBA0,0);outb(ATA_LBA1,0);outb(ATA_LBA2,0);
 outb(ATA_COMMAND,0xEC);
 uint8_t status=inb(ATA_STATUS);
 if(status==0||status==0xFF||!ata_wait(1))return 0;
 uint16_t identify[256];
 for(unsigned int i=0;i<256;i++)identify[i]=inw(ATA_DATA);
 if(identify[0]&0x8000)return 0; /* Refuse ATAPI CD/DVD devices. */
 return (uint32_t)identify[60]|((uint32_t)identify[61]<<16);
}
static int ata_write_many(uint32_t lba,const uint8_t *src,uint8_t count) {
 if(!count||lba>=0x10000000||lba+(uint32_t)count>0x10000000)return 0;
 outb(ATA_DRIVE,(uint8_t)(0xE0|((lba>>24)&0x0F)));outb(ATA_CONTROL,0);
 outb(ATA_SECCOUNT,count);outb(ATA_LBA0,(uint8_t)lba);
 outb(ATA_LBA1,(uint8_t)(lba>>8));outb(ATA_LBA2,(uint8_t)(lba>>16));
 outb(ATA_COMMAND,0x30);
 for(unsigned int s=0;s<count;s++) {
  if(!ata_wait(1))return 0;
  for(unsigned int i=0;i<256;i++) {
   uint16_t w=(uint16_t)src[s*512+i*2]|((uint16_t)src[s*512+i*2+1]<<8);
   outw(ATA_DATA,w);
  }
 }
 outb(ATA_COMMAND,0xE7);
 return ata_wait(0);
}
/* Installs the complete, prebuilt BIOS/GRUB disk image onto the primary-master
   ATA disk. The boot sector is written last so a failed copy stays unbootable. */
int fs_install_image(const uint8_t *image,size_t bytes) {
 if(!image||bytes<512||bytes%512||bytes>64u*1024u*1024u)return -1;
 uint32_t sectors=(uint32_t)(bytes/512);
 if(image[510]!=0x55||image[511]!=0xAA)return -2;
 const uint8_t *partition=image+446;
 if(!(partition[4]==0x04||partition[4]==0x06||partition[4]==0x0E))return -2;
 uint32_t part_start=u32(partition+8),part_size=u32(partition+12);
 if(!part_start||!part_size||part_start>=sectors||part_size>sectors-part_start)return -2;
 uint32_t capacity=ata_primary_master_sectors();
 if(capacity<sectors)return -3;
 uint32_t lba=1;
 while(lba<sectors) {
  uint32_t remaining=sectors-lba;
  uint8_t batch=(uint8_t)(remaining>255?255:remaining);
  if(!ata_write_many(lba,image+(size_t)lba*512,batch))return -4;
  lba+=batch;
 }
 if(!ata_write(0,image))return -4;
 uint8_t verify[512];
 if(!ata_read(0,verify))return -5;
 for(unsigned int i=0;i<512;i++)if(verify[i]!=image[i])return -5;
 return 1;
}
