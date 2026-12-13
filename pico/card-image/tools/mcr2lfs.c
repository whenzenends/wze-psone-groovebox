#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lfs.h"
#define BS 4096
#define BC 70
static unsigned char disk[BS*BC];
static int rd(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,void*buf,lfs_size_t s){memcpy(buf,disk+b*BS+o,s);return 0;}
static int pr(const struct lfs_config*c,lfs_block_t b,lfs_off_t o,const void*buf,lfs_size_t s){memcpy(disk+b*BS+o,buf,s);return 0;}
static int er(const struct lfs_config*c,lfs_block_t b){memset(disk+b*BS,0xff,BS);return 0;}
static int sy(const struct lfs_config*c){return 0;}
static const struct lfs_config cfg={.read=rd,.prog=pr,.erase=er,.sync=sy,.read_size=256,.prog_size=256,.block_size=BS,.block_count=BC,.cache_size=256,.lookahead_size=64,.block_cycles=500};
int main(int argc,char**argv){
  FILE*f=fopen(argv[1],"rb"); static unsigned char data[131072]; size_t n=fread(data,1,sizeof data,f); fclose(f);
  if(n!=131072){fprintf(stderr,"bad size %zu\n",n);return 1;}
  memset(disk,0xff,sizeof disk);
  lfs_t lfs; lfs_file_t fl;
  if(lfs_format(&lfs,&cfg)) return 2;
  if(lfs_mount(&lfs,&cfg)) return 3;
  if(lfs_file_open(&lfs,&fl,"memcard.mcr",LFS_O_RDWR|LFS_O_CREAT)) return 4;
  if(lfs_file_write(&lfs,&fl,data,n)!=(lfs_ssize_t)n) return 5;
  lfs_file_close(&lfs,&fl); lfs_unmount(&lfs);
  /* verify */
  static unsigned char back[131072];
  if(lfs_mount(&lfs,&cfg)) return 6;
  if(lfs_file_open(&lfs,&fl,"memcard.mcr",LFS_O_RDONLY)) return 7;
  lfs_ssize_t r=lfs_file_read(&lfs,&fl,back,sizeof back); lfs_file_close(&lfs,&fl); lfs_unmount(&lfs);
  if(r!=131072||memcmp(back,data,n)) return 8;
  f=fopen(argv[2],"wb"); fwrite(disk,1,sizeof disk,f); fclose(f);
  printf("ok, verified\n"); return 0;
}
