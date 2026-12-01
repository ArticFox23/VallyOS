#include "partition.h"
#include "ide_disk.h"
#define SECTOR_SIZE 512U
#define GPT_ENTRY_BYTES_MAX (VALLY_PARTITION_LIMIT * 512U)
static vally_partition partitions[VALLY_PARTITION_LIMIT];
static vally_u32 partition_total;
static vally_partition_scan_result scan_result;
static vally_u32 r32(const vally_u8*p){return (vally_u32)p[0]|((vally_u32)p[1]<<8)|((vally_u32)p[2]<<16)|((vally_u32)p[3]<<24);}
static vally_u64 r64(const vally_u8*p){return (vally_u64)r32(p)|((vally_u64)r32(p+4)<<32);}
static vally_u32 crc32(const vally_u8*p,vally_u32 n){vally_u32 c=0xffffffffU;for(vally_u32 i=0;i<n;++i){c^=p[i];for(vally_u32 b=0;b<8;++b)c=(c>>1)^(0xedb88320U&(0U-(c&1U)));}return ~c;}
static int zero_guid(const vally_u8*p){for(vally_u32 i=0;i<16;++i)if(p[i])return 0;return 1;}
static int bytes_equal(const vally_u8*a,const vally_u8*b,vally_u32 n){for(vally_u32 i=0;i<n;++i)if(a[i]!=b[i])return 0;return 1;}
static int overlap(vally_u64 a,vally_u64 b,vally_u64 c,vally_u64 d){return a<=d&&c<=b;}
static int header_crc_valid(vally_u8 *header,vally_u32 size,vally_u32 expected){
    vally_u8 saved[4]={header[16],header[17],header[18],header[19]};
    for(vally_u32 i=0;i<4;++i)header[16+i]=0;
    vally_u32 actual=crc32(header,size);
    for(vally_u32 i=0;i<4;++i)header[16+i]=saved[i];
    return actual==expected;
}
static int read_gpt(void){
    static vally_u8 primary_entries[GPT_ENTRY_BYTES_MAX];
    static vally_u8 backup_entries[GPT_ENTRY_BYTES_MAX];
    vally_u8 primary[SECTOR_SIZE],backup_header[SECTOR_SIZE];
    if(!ide_disk_read_sector(1,primary))return 0;
    static const vally_u8 sig[8]={'E','F','I',' ','P','A','R','T'};
    for(vally_u32 i=0;i<8;++i)if(primary[i]!=sig[i])return 0;
    vally_u32 disk=ide_disk_sectors(),hs=r32(primary+12),count=r32(primary+80),esize=r32(primary+84);
    vally_u64 backup_lba=r64(primary+32),usable_first=r64(primary+40),usable_last=r64(primary+48),entry_lba=r64(primary+72);
    vally_u32 entry_bytes=r32(primary+88);
    if(hs<92||hs>SECTOR_SIZE||r64(primary+24)!=1||backup_lba!=(vally_u64)disk-1||
       usable_first<2||usable_first>usable_last||usable_last>=backup_lba||
       !count||count>VALLY_PARTITION_LIMIT||esize<128||esize>SECTOR_SIZE||(esize&7U)||
       !header_crc_valid(primary,hs,r32(primary+16)))return 0;
    vally_u64 bytes=(vally_u64)count*esize,sectors=(bytes+SECTOR_SIZE-1)/SECTOR_SIZE;
    if(bytes>sizeof(primary_entries)||entry_lba<2||entry_lba+sectors<entry_lba||
       entry_lba+sectors>usable_first||entry_lba+sectors>disk)return 0;
    for(vally_u64 i=0;i<sectors;++i)
        if(!ide_disk_read_sector((vally_u32)(entry_lba+i),primary_entries+i*SECTOR_SIZE))return 0;
    if(crc32(primary_entries,(vally_u32)bytes)!=entry_bytes)return 0;

    /* Require a matching, independently checksummed backup GPT before trusting any entry. */
    if(!ide_disk_read_sector((vally_u32)backup_lba,backup_header))return 0;
    for(vally_u32 i=0;i<8;++i)if(backup_header[i]!=sig[i])return 0;
    vally_u32 backup_hs=r32(backup_header+12),backup_count=r32(backup_header+80),backup_esize=r32(backup_header+84);
    vally_u64 backup_entry_lba=r64(backup_header+72);
    if(backup_hs<92||backup_hs>SECTOR_SIZE||r64(backup_header+24)!=backup_lba||
       r64(backup_header+32)!=1||r64(backup_header+40)!=usable_first||r64(backup_header+48)!=usable_last||
       backup_count!=count||backup_esize!=esize||r32(backup_header+88)!=entry_bytes||
       !bytes_equal(primary+56,backup_header+56,16)||
       !header_crc_valid(backup_header,backup_hs,r32(backup_header+16))||
       backup_entry_lba<=usable_last||backup_entry_lba+sectors<backup_entry_lba||
       backup_entry_lba+sectors>backup_lba)return 0;
    for(vally_u64 i=0;i<sectors;++i)
        if(!ide_disk_read_sector((vally_u32)(backup_entry_lba+i),backup_entries+i*SECTOR_SIZE))return 0;
    if(crc32(backup_entries,(vally_u32)bytes)!=entry_bytes||
       !bytes_equal(primary_entries,backup_entries,(vally_u32)bytes))return 0;

    partition_total=0;
    for(vally_u32 i=0;i<count;++i){
        const vally_u8*e=primary_entries+i*esize;if(zero_guid(e))continue;
        vally_u64 first=r64(e+32),last=r64(e+40);
        if(first<usable_first||first>last||last>usable_last||last>=disk)return 0;
        for(vally_u32 j=0;j<partition_total;++j){
            vally_u64 prior=partitions[j].first_lba+partitions[j].sector_count-1;
            if(overlap(first,last,partitions[j].first_lba,prior))return 0;
        }
        vally_partition*part=&partitions[partition_total++];
        part->first_lba=first;part->sector_count=last-first+1;
        for(vally_u32 j=0;j<16;++j)part->type_guid[j]=e[j];
    }
    return 1;
}
vally_partition_scan_result partition_scan(void){
    partition_total=0;scan_result=VALLY_PARTITION_SCAN_NONE;vally_u32 sectors=ide_disk_sectors();vally_u8 mbr[SECTOR_SIZE];
    if(sectors<2||!ide_disk_read_sector(0,mbr)||mbr[510]!=0x55||mbr[511]!=0xaa){scan_result=VALLY_PARTITION_SCAN_ERROR;return scan_result;}
    int protective=0,hybrid=0;
    for(vally_u32 i=0;i<4;++i){
        const vally_u8*entry=mbr+446+i*16;vally_u8 type=entry[4];
        if(type==0xee){
            if(protective||r32(entry+8)!=1||r32(entry+12)!=sectors-1)hybrid=1;
            protective=1;
        }else if(type!=0)hybrid=1;
    }
    if(hybrid){scan_result=VALLY_PARTITION_SCAN_ERROR;return scan_result;}
    if(protective){
        if(read_gpt())scan_result=VALLY_PARTITION_SCAN_GPT;
        else{partition_total=0;scan_result=VALLY_PARTITION_SCAN_ERROR;}
    }
    return scan_result;
}
vally_u32 partition_count(void){return partition_total;}
int partition_get(vally_u32 i,vally_partition*out){if(scan_result!=VALLY_PARTITION_SCAN_GPT||!out||i>=partition_total)return 0;*out=partitions[i];return 1;}
int partition_find_vally_data(vally_partition*out){
    /* 7c6f4d11-2a56-4f41-9d56-56414c4c5946 in GPT byte order. */
    static const vally_u8 guid[16]={0x11,0x4d,0x6f,0x7c,0x56,0x2a,0x41,0x4f,0x9d,0x56,0x56,0x41,0x4c,0x4c,0x59,0x46};
    if(scan_result!=VALLY_PARTITION_SCAN_GPT)return 0;
    vally_u32 found=~0U;
    for(vally_u32 i=0;i<partition_total;++i){vally_u32 j=0;while(j<16&&partitions[i].type_guid[j]==guid[j])++j;if(j==16){if(found!=~0U)return 0;found=i;}}
    return found!=~0U&&partition_get(found,out);
}
