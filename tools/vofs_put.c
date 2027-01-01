/* Host tool: copy a file into the VALLY_DATA (VOFS) partition of a raw GPT disk image.
   Uses the kernel's own fs.c/partition.c, so the result is exactly what the kernel would write.
   Build: cc -std=c11 -Ikernel tools/vofs_put.c kernel/fs.c kernel/partition.c -o vofs_put
   Usage: vofs_put disk.img DIRECTORY NAME source-file */
#include "fs.h"
#include "ide_disk.h"
#include <stdio.h>
#include <stdlib.h>

static FILE *image;
static vally_u32 sectors;
vally_u32 ide_disk_sectors(void){return sectors;}
int ide_disk_read_sector(vally_u32 lba,void *out){
    return lba<sectors&&!fseek(image,(long)lba*512L,SEEK_SET)&&fread(out,512,1,image)==1;
}
int ide_disk_write_sector(vally_u32 lba,const void *in){
    return lba<sectors&&!fseek(image,(long)lba*512L,SEEK_SET)&&fwrite(in,512,1,image)==1;
}
int ide_disk_write_sector_cached(vally_u32 lba,const void *in){return ide_disk_write_sector(lba,in);}
int ide_disk_flush(void){return fflush(image)==0;}

int main(int argc,char **argv){
    if(argc!=5){fprintf(stderr,"usage: %s disk.img DIRECTORY NAME source\n",argv[0]);return 2;}
    image=fopen(argv[1],"r+b");
    if(!image){perror(argv[1]);return 1;}
    fseek(image,0,SEEK_END);sectors=(vally_u32)(ftell(image)/512);
    FILE *source=fopen(argv[4],"rb");
    if(!source){perror(argv[4]);return 1;}
    fseek(source,0,SEEK_END);long size=ftell(source);fseek(source,0,SEEK_SET);
    char *data=malloc((size_t)size);
    if(!data||fread(data,1,(size_t)size,source)!=(size_t)size){fprintf(stderr,"read failed\n");return 1;}
    fs_init();
    if(!fs_is_disk_backed()){fprintf(stderr,"no VOFS partition on image\n");return 1;}
    if(fs_write(argv[2],argv[3],data,(vally_u32)size)!=(vally_u32)size){fprintf(stderr,"write failed (max %u)\n",fs_max_file_size());return 1;}
    printf("wrote %ld bytes to %s/%s\n",size,argv[2],argv[3]);
    fclose(image);return 0;
}
