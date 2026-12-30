#include "partition.h"
#include "fs.h"
#include "ide_disk.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TEST_SECTORS 4096U
#define SECTOR_SIZE 512U
#define TEST_VALLY_FIRST 2048U
#define TEST_VALLY_LAST 3074U
static vally_u8 disk[TEST_SECTORS][SECTOR_SIZE];
static vally_u32 writes;
static vally_u32 writes_outside_vally;

vally_u32 ide_disk_sectors(void){return TEST_SECTORS;}
int ide_disk_read_sector(vally_u32 lba,void *out){
    if(!out||lba>=TEST_SECTORS)return 0;
    memcpy(out,disk[lba],SECTOR_SIZE);return 1;
}
int ide_disk_write_sector(vally_u32 lba,const void *in){
    if(!in||lba>=TEST_SECTORS)return 0;
    ++writes;
    if(lba<TEST_VALLY_FIRST||lba>TEST_VALLY_LAST)++writes_outside_vally;
    memcpy(disk[lba],in,SECTOR_SIZE);return 1;
}
int ide_disk_write_sector_cached(vally_u32 lba,const void *in){return ide_disk_write_sector(lba,in);}
int ide_disk_flush(void){return 1;}
static void put32(vally_u8*p,vally_u32 v){for(int i=0;i<4;++i)p[i]=(vally_u8)(v>>(i*8));}
static void put64(vally_u8*p,vally_u64 v){put32(p,(vally_u32)v);put32(p+4,(vally_u32)(v>>32));}
static vally_u32 crc32(const vally_u8*p,vally_u32 n){
    vally_u32 c=0xffffffffU;
    for(vally_u32 i=0;i<n;++i){c^=p[i];for(int b=0;b<8;++b)c=(c>>1)^(0xedb88320U&(0U-(c&1U)));}
    return ~c;
}
static const vally_u8 vally_guid[16]={0x11,0x4d,0x6f,0x7c,0x56,0x2a,0x41,0x4f,0x9d,0x56,0x56,0x41,0x4c,0x4c,0x59,0x46};
static void set_partition(vally_u8*entry,const vally_u8*type,vally_u64 first,vally_u64 last){
    memcpy(entry,type,16);entry[16]=1;put64(entry+32,first);put64(entry+40,last);
}
static void refresh_gpt_crcs(void){
    vally_u8*entries=disk[2];
    put32(disk[1]+88,crc32(entries,512));
    put32(disk[1]+16,0);put32(disk[1]+16,crc32(disk[1],92));
    memcpy(disk[TEST_SECTORS-2],entries,512);
    memcpy(disk[TEST_SECTORS-1],disk[1],SECTOR_SIZE);
    put64(disk[TEST_SECTORS-1]+24,TEST_SECTORS-1);
    put64(disk[TEST_SECTORS-1]+32,1);
    put64(disk[TEST_SECTORS-1]+72,TEST_SECTORS-2);
    put32(disk[TEST_SECTORS-1]+16,0);
    put32(disk[TEST_SECTORS-1]+16,crc32(disk[TEST_SECTORS-1],92));
}
static void build_gpt(int overlapping,int duplicate_vally,int hybrid_mbr){
    memset(disk,0,sizeof(disk));writes=0;writes_outside_vally=0;
    disk[0][510]=0x55;disk[0][511]=0xaa;
    vally_u8*mbr=disk[0]+446;mbr[4]=0xee;put32(mbr+8,1);put32(mbr+12,TEST_SECTORS-1);
    if(hybrid_mbr){vally_u8*entry=disk[0]+462;entry[4]=0x83;put32(entry+8,64);put32(entry+12,100);}
    vally_u8*entries=disk[2];
    set_partition(entries,vally_guid,TEST_VALLY_FIRST,TEST_VALLY_LAST);
    static const vally_u8 other_guid[16]={0x28,0x73,0x2a,0xc1,0x1f,0xf8,0xd2,0x11,0xba,0x4b,0x00,0xa0,0xc9,0x3e,0xc9,0x3b};
    set_partition(entries+128,duplicate_vally?vally_guid:other_guid,
                  overlapping?TEST_VALLY_FIRST+100:3200,overlapping?TEST_VALLY_FIRST+200:3500);
    vally_u8*h=disk[1];memcpy(h,"EFI PART",8);put32(h+8,0x00010000);put32(h+12,92);
    put64(h+24,1);put64(h+32,TEST_SECTORS-1);put64(h+40,34);put64(h+48,TEST_SECTORS-34);
    put64(h+72,2);put32(h+80,4);put32(h+84,128);refresh_gpt_crcs();
}
static void test_valid_volume_is_confined_and_persistent(void){
    build_gpt(0,0,0);
    assert(partition_scan()==VALLY_PARTITION_SCAN_GPT);
    assert(partition_count()==2);
    vally_partition p;assert(partition_find_vally_data(&p));
    assert(p.first_lba==TEST_VALLY_FIRST&&p.sector_count==TEST_VALLY_LAST-TEST_VALLY_FIRST+1);
    assert(fs_init()&&fs_is_disk_backed());
    static const char message[]="survives reboot";
    assert(fs_write("DOCUMENTS","TEST.TXT",message,sizeof(message)-1)==sizeof(message)-1);
    assert(writes>0&&writes_outside_vally==0);
    assert(!disk[3200][0]&&!disk[3500][0]);
    assert(fs_init()&&fs_is_disk_backed());
    char readback[32]={0};assert(fs_read("DOCUMENTS","TEST.TXT",readback,sizeof(readback))==sizeof(message)-1);
    assert(!memcmp(readback,message,sizeof(message)-1));
}
static void test_rejects_bad_crc_without_writes(void){
    build_gpt(0,0,0);disk[1][16]^=1;
    assert(partition_scan()==VALLY_PARTITION_SCAN_ERROR);
    vally_u32 before=writes;
    assert(fs_init()&&!fs_is_disk_backed());
    assert(writes==before);
}
static void test_rejects_bad_backup_gpt_without_writes(void){
    build_gpt(0,0,0);disk[TEST_SECTORS-1][16]^=1;
    assert(partition_scan()==VALLY_PARTITION_SCAN_ERROR);
    vally_u32 before=writes;
    assert(fs_init()&&!fs_is_disk_backed());
    assert(writes==before);
}
static void test_rejects_divergent_backup_entries(void){
    build_gpt(0,0,0);disk[TEST_SECTORS-2][0]^=1;
    /* Refreshing its CRC proves the rejection is due to divergence, not corruption. */
    put32(disk[TEST_SECTORS-1]+88,crc32(disk[TEST_SECTORS-2],512));
    put32(disk[TEST_SECTORS-1]+16,0);
    put32(disk[TEST_SECTORS-1]+16,crc32(disk[TEST_SECTORS-1],92));
    assert(partition_scan()==VALLY_PARTITION_SCAN_ERROR);
}
static void test_rejects_hybrid_and_overlapping_tables(void){
    build_gpt(0,0,1);assert(partition_scan()==VALLY_PARTITION_SCAN_ERROR);
    build_gpt(1,0,0);assert(partition_scan()==VALLY_PARTITION_SCAN_ERROR);
}
static void test_rejects_ambiguous_data_partitions(void){
    build_gpt(0,1,0);assert(partition_scan()==VALLY_PARTITION_SCAN_GPT);
    vally_partition p;assert(!partition_find_vally_data(&p));
}
static void test_vofs2_files_and_recovery(void){
    build_gpt(0,0,0);
    assert(fs_init()&&fs_is_disk_backed());
    static char binary[8192],out[8192];
    for(unsigned i=0;i<sizeof(binary);++i)binary[i]=(char)(i*37);
    assert(fs_write("DOCUMENTS","PHOTO.PNG",binary,sizeof(binary))==sizeof(binary));
    assert(fs_read_at("DOCUMENTS","PHOTO.PNG",4093,out,4099)==4099);
    assert(!memcmp(out,binary+4093,4099));
    assert(fs_copy("DOCUMENTS","PHOTO.PNG","DESKTOP","PHOTO.PNG"));
    assert(fs_move("DESKTOP","PHOTO.PNG","DOWNLOADS"));
    assert(fs_read("DOWNLOADS","PHOTO.PNG",out,sizeof(out))==sizeof(binary));
    assert(!memcmp(out,binary,sizeof(binary)));
    assert(fs_write("DOCUMENTS","PHOTO.PNG","new",3)==3);
    assert(fs_has_history("DOCUMENTS","PHOTO.PNG"));
    assert(fs_restore_version("DOCUMENTS","PHOTO.PNG"));
    assert(fs_read("DOCUMENTS","PHOTO.PNG",out,sizeof(out))==sizeof(binary));
    assert(!memcmp(out,binary,sizeof(binary)));
    assert(fs_delete("DOCUMENTS","PHOTO.PNG"));
    assert(fs_restore("PHOTO.PNG"));
    assert(fs_create_directory("DOCUMENTS","CHILD"));
    assert(!fs_move("","DOCUMENTS","CHILD"));
    assert(fs_init()&&fs_is_disk_backed());
    assert(fs_read("DOCUMENTS","PHOTO.PNG",out,sizeof(out))==sizeof(binary));
    assert(writes_outside_vally==0);
}
static void test_vofs2_metadata_fallback(void){
    build_gpt(0,0,0);assert(fs_init()&&fs_is_disk_backed());
    assert(fs_write("DOCUMENTS","A.TXT","a",1)==1);
    /* VOFS2 banks start after the 131-sector VOFS1 region. */
    unsigned first=TEST_VALLY_FIRST+131,second=first+8;
    unsigned ga=0,gb=0;
    memcpy(&ga,disk[first]+4,4);memcpy(&gb,disk[second]+4,4);
    unsigned newest=ga>gb?first:second;
    disk[newest][8]^=0x80;
    assert(fs_init()&&fs_is_disk_backed());
    vally_fs_entry entries[32];unsigned n=fs_list("DOCUMENTS",entries,32);
    for(unsigned i=0;i<n;++i)assert(strcmp(entries[i].name,"A.TXT"));
}
int main(void){
    test_valid_volume_is_confined_and_persistent();
    test_vofs2_files_and_recovery();
    test_vofs2_metadata_fallback();
    test_rejects_bad_crc_without_writes();
    test_rejects_bad_backup_gpt_without_writes();
    test_rejects_divergent_backup_entries();
    test_rejects_hybrid_and_overlapping_tables();
    test_rejects_ambiguous_data_partitions();
    puts("GPT/VOFS safety checks passed");
    return 0;
}
