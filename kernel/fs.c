#include "fs.h"
#include "ide_disk.h"
#include "partition.h"

static int fs2_active,fs2_valid;
static int fs2_mount(void);
static int fs2_migrate(void);

#define FS_MAX_ENTRIES 16
#define FS_DATA_CAPACITY 4096
#define FS_SECTOR_SIZE 512
#define FS_SUPER_LBA 2048
#define FS_META_LBA 2049
#define FS_META_SECTORS 2
#define FS_DATA_LBA 2051
#define FS_FILE_SECTORS (FS_DATA_CAPACITY / FS_SECTOR_SIZE)
#define FS_REQUIRED_SECTORS (FS_DATA_LBA + FS_MAX_ENTRIES * FS_FILE_SECTORS)

typedef struct {
    char parent[VALLY_FS_NAME_CAPACITY];
    char name[VALLY_FS_NAME_CAPACITY];
    char data[FS_DATA_CAPACITY];
    vally_u32 size;
    vally_u32 used;
    vally_u32 directory;
} fs_node;

typedef struct {
    char parent[VALLY_FS_NAME_CAPACITY];
    char name[VALLY_FS_NAME_CAPACITY];
    vally_u32 size;
    vally_u32 used;
    vally_u32 directory;
} fs_disk_entry;

typedef union {
    vally_u32 align[FS_META_SECTORS * FS_SECTOR_SIZE / sizeof(vally_u32)];
    vally_u8 bytes[FS_META_SECTORS * FS_SECTOR_SIZE];
    fs_disk_entry entries[FS_MAX_ENTRIES];
} fs_metadata;

static fs_node nodes[FS_MAX_ENTRIES];
static char fs_merge_buffer[FS_DATA_CAPACITY];
static vally_u64 bytes_read, bytes_written;
static vally_u32 disk_backed;
static vally_u32 fs_boot_status;
static vally_u64 fs_disk_base;
static vally_u64 fs_disk_sector_count;
static vally_u32 fs_partition_mode;
static int fs_translate_lba(vally_u32 lba,vally_u32 *absolute){
    vally_u64 relative=lba;
    if(fs_partition_mode){
        if(lba<FS_SUPER_LBA)return 0;
        relative=(vally_u64)lba-FS_SUPER_LBA;
    }
    if(relative>=fs_disk_sector_count||fs_disk_base+relative>=ide_disk_sectors())return 0;
    *absolute=(vally_u32)(fs_disk_base+relative);return 1;
}
static int fs_disk_read(vally_u32 lba,void *sector){vally_u32 absolute;return sector&&fs_translate_lba(lba,&absolute)&&ide_disk_read_sector(absolute,sector);}
static int fs_disk_write(vally_u32 lba,const void *sector){vally_u32 absolute;return sector&&fs_translate_lba(lba,&absolute)&&ide_disk_write_sector(absolute,sector);}

static int string_equal(const char *a,const char *b) {
    vally_u32 i=0;
    while(a[i]&&b[i]&&a[i]==b[i])++i;
    return a[i]==b[i];
}
static int string_copy(char *out,const char *in,vally_u32 capacity) {
    if(!out||!in||!capacity)return 0;
    vally_u32 i=0;
    while(in[i]&&i+1<capacity){out[i]=in[i];++i;}
    if(in[i])return 0;
    out[i]=0;
    return 1;
}
static int find_node(const char *parent,const char *name) {
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
        if(nodes[i].used&&string_equal(nodes[i].parent,parent)&&string_equal(nodes[i].name,name))return (int)i;
    return -1;
}
static int save_metadata(void) {
    fs_metadata meta={0};
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){
        fs_disk_entry *entry=&meta.entries[i];
        if(!string_copy(entry->parent,nodes[i].parent,sizeof(entry->parent))||
           !string_copy(entry->name,nodes[i].name,sizeof(entry->name)))return 0;
        entry->size=nodes[i].size;entry->used=nodes[i].used;entry->directory=nodes[i].directory;
    }
    for(vally_u32 i=0;i<FS_META_SECTORS;++i)
        if(!fs_disk_write(FS_META_LBA+i,&meta.bytes[i*FS_SECTOR_SIZE]))return 0;
    return 1;
}
static int load_metadata(void) {
    fs_metadata meta={0};
    for(vally_u32 i=0;i<FS_META_SECTORS;++i)
        if(!fs_disk_read(FS_META_LBA+i,&meta.bytes[i*FS_SECTOR_SIZE]))return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){
        fs_disk_entry *entry=&meta.entries[i];
        if(entry->used>1||entry->directory>1||entry->size>FS_DATA_CAPACITY||
           entry->parent[VALLY_FS_NAME_CAPACITY-1]||entry->name[VALLY_FS_NAME_CAPACITY-1])return 0;
        nodes[i].used=entry->used;nodes[i].directory=entry->directory;nodes[i].size=entry->size;
        if(!string_copy(nodes[i].parent,entry->parent,sizeof(nodes[i].parent))||
           !string_copy(nodes[i].name,entry->name,sizeof(nodes[i].name)))return 0;
        if(nodes[i].used&&(!nodes[i].name[0]||(nodes[i].directory&&nodes[i].size)))return 0;
    }
    return 1;
}
static int partition_table_empty(const vally_u8 *sector) {
    for(vally_u32 i=446;i<510;++i)if(sector[i])return 0;
    return 1;
}
static int region_is_blank(void) {
    vally_u16 words[256];
    vally_u8 *bytes=(vally_u8 *)words;
    for(vally_u32 lba=FS_SUPER_LBA;lba<FS_REQUIRED_SECTORS;++lba){
        if(!fs_disk_read(lba,bytes))return 0;
        for(vally_u32 i=0;i<FS_SECTOR_SIZE;++i)if(bytes[i])return 0;
    }
    return 1;
}
static int prepare_disk(void) {
    vally_partition partition;
    fs_boot_status=0;
    if(partition_find_vally_data(&partition)){
        if(partition.sector_count<(FS_REQUIRED_SECTORS-FS_SUPER_LBA)){fs_boot_status=2;return 0;}
        fs_disk_base=partition.first_lba;fs_disk_sector_count=partition.sector_count;fs_partition_mode=1;
    }else{
        /* Legacy raw-disk mode: only accept an empty MBR and blank VOFS area. */
        fs_disk_base=0;fs_disk_sector_count=ide_disk_sectors();fs_partition_mode=0;
        if(ide_disk_sectors()<FS_REQUIRED_SECTORS){fs_boot_status=1;return 0;}
        vally_u16 first[256];
        if(!fs_disk_read(0,first)||!partition_table_empty((const vally_u8 *)first)){fs_boot_status=1;return 0;}
    }

    vally_u16 super[256];
    if(!fs_disk_read(FS_SUPER_LBA,super)){fs_boot_status=3;return 0;}
    static const vally_u8 magic[8]={'V','A','L','L','Y','F','S','1'};
    vally_u8 *sb=(vally_u8 *)super;
    int valid=1;
    for(vally_u32 i=0;i<8;++i)if(sb[i]!=magic[i])valid=0;
    vally_u32 *fields=(vally_u32 *)&sb[8];
    if(valid&&fields[0]==2&&fields[1]==32){fs2_active=1;return 1;}
    if(valid&&fields[0]==1&&fields[1]==FS_MAX_ENTRIES){if(load_metadata()){fs_boot_status=8;return 1;}fs_boot_status=7;return 0;}
    if(!region_is_blank()){fs_boot_status=4;return 0;}

    for(vally_u32 i=0;i<8;++i)sb[i]=magic[i];
    fields[0]=1;fields[1]=FS_MAX_ENTRIES;
    for(vally_u32 i=16;i<FS_SECTOR_SIZE;++i)sb[i]=0;
    if(!fs_disk_write(FS_SUPER_LBA,super)){fs_boot_status=5;return 0;}
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){nodes[i].used=0;nodes[i].size=0;nodes[i].directory=0;nodes[i].parent[0]=0;nodes[i].name[0]=0;}
    if(!save_metadata()){fs_boot_status=6;return 0;}fs_boot_status=8;return 1;
}
vally_u32 legacy_fs_write(const char *,const char *,const char *,vally_u32);
static int create_node(const char *parent,const char *name,vally_u32 directory) {
    if(!parent||!name||!name[0]||find_node(parent,name)>=0)return -1;
    if(parent[0]){
        int parent_index=find_node("",parent);
        if(parent_index<0)for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
            if(nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,parent)){parent_index=(int)i;break;}
        if(parent_index<0||!nodes[parent_index].directory)return -1;
    }
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)if(!nodes[i].used){
        fs_node *node=&nodes[i];
        if(!string_copy(node->parent,parent,sizeof(node->parent))||
           !string_copy(node->name,name,sizeof(node->name)))return -1;
        node->used=1;node->directory=directory;node->size=0;
        if(disk_backed&&!save_metadata()){node->used=0;return -1;}
        return (int)i;
    }
    return -1;
}
int legacy_fs_init(void) {
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)nodes[i].used=0;
    bytes_read=bytes_written=0;disk_backed=0;fs2_active=fs2_valid=0;fs_disk_base=0;fs_disk_sector_count=ide_disk_sectors();fs_partition_mode=0;
    (void)partition_scan();
    disk_backed=(vally_u32)prepare_disk();
    if(fs2_active)return fs2_mount();
    if(!disk_backed){
        for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){nodes[i].size=0;nodes[i].directory=0;nodes[i].parent[0]=0;nodes[i].name[0]=0;}
    }
    static const char *directories[]={"DOCUMENTS","DESKTOP","DOWNLOADS","APPLICATIONS"};
    for(vally_u32 i=0;i<4;++i)
        if(find_node("",directories[i])<0&&create_node("",directories[i],1)<0)return 0;
    if(find_node("DOCUMENTS","WELCOME.TXT")<0){
        static const char welcome[]="VALLYOS DISK FILE SYSTEM";
        if(legacy_fs_write("DOCUMENTS","WELCOME.TXT",welcome,sizeof(welcome)-1)!=sizeof(welcome)-1)return 0;
    }
    if(find_node("","SYSTEM.LOG")<0){
        static const char log_header[]="VALLYOS SYSTEM LOG\n";
        if(legacy_fs_write("","SYSTEM.LOG",log_header,sizeof(log_header)-1)!=sizeof(log_header)-1)return 0;
    }
    if(find_node("","PERF.LOG")<0){
        static const char performance_header[]="VALLYOS PERFORMANCE LOG\n";
        (void)legacy_fs_write("","PERF.LOG",performance_header,sizeof(performance_header)-1);
    }
    return 1;
}
int legacy_fs_is_disk_backed(void){return disk_backed!=0;}
vally_u32 legacy_fs_list(const char *directory,vally_fs_entry *entries,vally_u32 capacity) {
    if(!directory||(!entries&&capacity))return 0;
    vally_u32 count=0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES&&count<capacity;++i){
        if(!nodes[i].used||!string_equal(nodes[i].parent,directory))continue;
        vally_fs_entry *entry=&entries[count++];
        if(!string_copy(entry->name,nodes[i].name,sizeof(entry->name)))entry->name[0]=0;
        entry->size=nodes[i].size;entry->is_directory=nodes[i].directory;
        bytes_read+=sizeof(*entry);
    }
    return count;
}
vally_u32 legacy_fs_read(const char *directory,const char *name,char *buffer,vally_u32 capacity) {
    if(!buffer)return 0;
    int index=find_node(directory,name);
    if(index<0||nodes[index].directory)return 0;
    vally_u32 length=nodes[index].size<capacity?nodes[index].size:capacity;
    if(disk_backed){
        vally_u16 sector[256];vally_u8 *bytes=(vally_u8 *)sector;
        vally_u32 done=0;
        while(done<length){
            vally_u32 part=length-done;if(part>FS_SECTOR_SIZE)part=FS_SECTOR_SIZE;
            if(!fs_disk_read(FS_DATA_LBA+(vally_u32)index*FS_FILE_SECTORS+done/FS_SECTOR_SIZE,bytes))return done;
            for(vally_u32 i=0;i<part;++i)buffer[done+i]=(char)bytes[i];
            done+=part;
        }
    }else{
        for(vally_u32 i=0;i<length;++i)buffer[i]=nodes[index].data[i];
    }
    bytes_read+=length;
    return length;
}
vally_u32 legacy_fs_write(const char *directory,const char *name,const char *buffer,vally_u32 length) {
    if(!buffer||length>FS_DATA_CAPACITY)return 0;
    int index=find_node(directory,name);
    if(index>=0&&nodes[index].directory)return 0;
    vally_u32 previous_size=index>=0?nodes[index].size:0;
    if(index<0)index=create_node(directory,name,0);
    if(index<0)return 0;
    if(disk_backed){
        vally_u16 sector[256];vally_u8 *bytes=(vally_u8 *)sector;
        vally_u32 done=0;
        while(done<length){
            vally_u32 part=length-done;if(part>FS_SECTOR_SIZE)part=FS_SECTOR_SIZE;
            for(vally_u32 i=0;i<FS_SECTOR_SIZE;++i)bytes[i]=0;
            for(vally_u32 i=0;i<part;++i)bytes[i]=(vally_u8)buffer[done+i];
            if(!fs_disk_write(FS_DATA_LBA+(vally_u32)index*FS_FILE_SECTORS+done/FS_SECTOR_SIZE,bytes))return 0;
            done+=part;
        }
        if(previous_size>length){
            vally_u16 zero_sector[256]={0};
            vally_u32 first_unused=(length+FS_SECTOR_SIZE-1)/FS_SECTOR_SIZE;
            for(vally_u32 sector=first_unused;sector<FS_FILE_SECTORS;++sector)
                if(!fs_disk_write(FS_DATA_LBA+(vally_u32)index*FS_FILE_SECTORS+sector,zero_sector))return 0;
        }
    }else{
        for(vally_u32 i=0;i<length;++i)nodes[index].data[i]=buffer[i];
        if(previous_size>length)for(vally_u32 i=length;i<FS_DATA_CAPACITY;++i)nodes[index].data[i]=0;
    }
    nodes[index].size=length;
    if(disk_backed&&!save_metadata())return 0;
    bytes_written+=length;
    return length;
}
vally_u64 legacy_fs_bytes_read(void){return bytes_read;}
vally_u64 legacy_fs_bytes_written(void){return bytes_written;}

vally_u32 legacy_fs_append(const char *directory,const char *name,const char *buffer,vally_u32 length){
    if(!directory||!name||!buffer||!length||length>FS_DATA_CAPACITY)return 0;
    int index=find_node(directory,name);
    if(index<0)return legacy_fs_write(directory,name,buffer,length);
    if(nodes[index].directory)return 0;
    char *merged=fs_merge_buffer;
    vally_u32 old=nodes[index].size;
    if(old>FS_DATA_CAPACITY-length)old=FS_DATA_CAPACITY-length;
    vally_u32 skip=nodes[index].size-old;
    if(old&&legacy_fs_read(directory,name,merged,skip+old)!=skip+old)return 0;
    for(vally_u32 i=0;i<old;++i)merged[i]=merged[skip+i];
    for(vally_u32 i=0;i<length;++i)merged[old+i]=buffer[i];
    vally_u32 result=legacy_fs_write(directory,name,merged,old+length);
    for(vally_u32 i=0;i<old+length;++i)merged[i]=0;
    return result;
}

static char fs_copy_buffer[FS_DATA_CAPACITY];
int legacy_fs_delete(const char *directory,const char *name){
    int index=find_node(directory,name);
    if(index<0)return 0;
    if(nodes[index].directory){
        for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
            if(nodes[i].used&&string_equal(nodes[i].parent,nodes[index].name))return 0;
    }else if(disk_backed){
        vally_u16 zero_sector[256]={0};
        for(vally_u32 sector=0;sector<FS_FILE_SECTORS;++sector)
            if(!fs_disk_write(FS_DATA_LBA+(vally_u32)index*FS_FILE_SECTORS+sector,zero_sector))return 0;
    }else{
        for(vally_u32 i=0;i<FS_DATA_CAPACITY;++i)nodes[index].data[i]=0;
    }
    char old_parent[VALLY_FS_NAME_CAPACITY],old_name[VALLY_FS_NAME_CAPACITY];
    vally_u32 old_size=nodes[index].size,old_directory=nodes[index].directory;
    if(!string_copy(old_parent,nodes[index].parent,sizeof(old_parent))||
       !string_copy(old_name,nodes[index].name,sizeof(old_name)))return 0;
    nodes[index].used=0;nodes[index].size=0;nodes[index].directory=0;nodes[index].parent[0]=0;nodes[index].name[0]=0;
    if(disk_backed&&!save_metadata()){
        nodes[index].used=1;nodes[index].size=old_size;nodes[index].directory=old_directory;
        string_copy(nodes[index].parent,old_parent,sizeof(nodes[index].parent));
        string_copy(nodes[index].name,old_name,sizeof(nodes[index].name));
        return 0;
    }
    return 1;
}
int legacy_fs_create_directory(const char *parent,const char *name){
    if(!name||!name[0])return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
        if(nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,name))return 0;
    return create_node(parent,name,1)>=0;
}
int legacy_fs_get_parent_directory(const char *directory,char *parent,vally_u32 capacity){
    if(!directory||!directory[0]||!parent||!capacity)return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){
        if(nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,directory))
            return string_copy(parent,nodes[i].parent,capacity);
    }
    return string_copy(parent,"",capacity);
}
int legacy_fs_rename(const char *directory,const char *old_name,const char *new_name){
    int index=find_node(directory,old_name);
    char safe_name[VALLY_FS_NAME_CAPACITY],previous_name[VALLY_FS_NAME_CAPACITY];
    if(index<0||!new_name||!new_name[0]||
       !string_copy(safe_name,new_name,sizeof(safe_name)))return 0;
    if(string_equal(nodes[index].name,safe_name))return 1;
    if(find_node(directory,safe_name)>=0||
       !string_copy(previous_name,nodes[index].name,sizeof(previous_name)))return 0;
    if(nodes[index].directory)for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
        if((int)i!=index&&nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,safe_name))return 0;
    nodes[index].name[0]=0;
    if(!string_copy(nodes[index].name,safe_name,sizeof(nodes[index].name)))return 0;
    if(nodes[index].directory){
        for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
            if(nodes[i].used&&string_equal(nodes[i].parent,previous_name))
                string_copy(nodes[i].parent,safe_name,sizeof(nodes[i].parent));
    }
    if(disk_backed&&!save_metadata()){
        string_copy(nodes[index].name,previous_name,sizeof(nodes[index].name));
        if(nodes[index].directory)for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
            if(nodes[i].used&&string_equal(nodes[i].parent,safe_name))
                string_copy(nodes[i].parent,previous_name,sizeof(nodes[i].parent));
        return 0;
    }
    return 1;
}
int legacy_fs_copy(const char *source_directory,const char *source_name,const char *destination_directory,const char *destination_name){
    int index=find_node(source_directory,source_name);
    if(index<0||nodes[index].directory||find_node(destination_directory,destination_name)>=0)return 0;
    vally_u32 size=legacy_fs_read(source_directory,source_name,fs_copy_buffer,sizeof(fs_copy_buffer));
    if(size!=nodes[index].size)return 0;
    return legacy_fs_write(destination_directory,destination_name,fs_copy_buffer,size)==size;
}
int legacy_fs_move(const char *source_directory,const char *source_name,const char *destination_directory){
    int index=find_node(source_directory,source_name);
    if(index<0||nodes[index].directory||find_node(destination_directory,source_name)>=0)return 0;
    char old_parent[VALLY_FS_NAME_CAPACITY];
    if(!string_copy(old_parent,nodes[index].parent,sizeof(old_parent))||
       !string_copy(nodes[index].parent,destination_directory,sizeof(nodes[index].parent)))return 0;
    if(disk_backed&&!save_metadata()){
        string_copy(nodes[index].parent,old_parent,sizeof(nodes[index].parent));
        return 0;
    }
    return 1;
}

/* VOFS2 keeps two checksummed metadata snapshots and copy-on-write file extents.
   The original VOFS1 data area remains untouched during migration. */
#define V2_ENTRIES 32U
#define V2_BANK_SECTORS 8U
#define V2_BANK_LBA FS_REQUIRED_SECTORS
#define V2_DATA_LBA (V2_BANK_LBA+2*V2_BANK_SECTORS)
#define V2_MAX_FILE (256U*1024U*1024U)
#define V2_MAGIC 0x32534656U
#define V2_USED 1U
#define V2_DIR 2U
#define V2_TRASH 4U
typedef struct {
    char parent[VALLY_FS_NAME_CAPACITY],name[VALLY_FS_NAME_CAPACITY];
    vally_u32 flags,size,lba,sectors,old_size,old_lba,old_sectors;
} v2_entry;
typedef struct {
    vally_u32 magic,generation,crc,reserved;
    v2_entry entries[V2_ENTRIES];
} v2_header;
typedef union {
    vally_u32 words[V2_BANK_SECTORS*FS_SECTOR_SIZE/4];
    vally_u8 bytes[V2_BANK_SECTORS*FS_SECTOR_SIZE];
    v2_header h;
} v2_bank;
typedef char v2_bank_fits[sizeof(v2_header)<=sizeof(v2_bank)?1:-1];
static v2_bank banks[2],draft;
static int bank_valid[2],active_bank;
static vally_u8 v2_sector[FS_SECTOR_SIZE];

static void v2_copy(void *dst,const void *src,vally_u32 n){
    vally_u8 *d=dst;const vally_u8 *s=src;while(n--)*d++=*s++;
}
static void v2_zero(void *dst,vally_u32 n){vally_u8 *d=dst;while(n--)*d++=0;}
static vally_u32 v2_crc(v2_bank *b){
    vally_u32 saved=b->h.crc,c=~0U;b->h.crc=0;
    for(vally_u32 i=0;i<sizeof(*b);++i){
        c^=b->bytes[i];for(int j=0;j<8;++j)c=(c>>1)^((0U-(c&1U))&0xedb88320U);
    }
    b->h.crc=saved;return ~c;
}
static vally_u64 v2_end(void){return (vally_u64)FS_SUPER_LBA+fs_disk_sector_count;}
static int v2_extent(vally_u32 lba,vally_u32 sectors,vally_u32 size){
    if(!size)return !lba&&!sectors;
    if(size>V2_MAX_FILE||sectors!=(size+511U)/512U)return 0;
    if(lba>=FS_DATA_LBA&&lba<FS_REQUIRED_SECTORS)
        return (vally_u64)lba+sectors<=FS_REQUIRED_SECTORS;
    return lba>=V2_DATA_LBA&&(vally_u64)lba+sectors<=v2_end();
}
static int v2_validate(v2_bank *b){
    if(b->h.magic!=V2_MAGIC||!b->h.generation||b->h.reserved||b->h.crc!=v2_crc(b))return 0;
    for(vally_u32 i=0;i<V2_ENTRIES;++i){
        v2_entry *e=&b->h.entries[i];
        if(!e->flags)continue;
        if(!(e->flags&V2_USED)||(e->flags&~(V2_USED|V2_DIR|V2_TRASH))||
           !e->name[0]||e->name[VALLY_FS_NAME_CAPACITY-1]||e->parent[VALLY_FS_NAME_CAPACITY-1]||
           !v2_extent(e->lba,e->sectors,e->size)||!v2_extent(e->old_lba,e->old_sectors,e->old_size)||
           ((e->flags&V2_DIR)&&(e->size||e->old_size)))return 0;
    }
    return 1;
}
static int v2_write_bank(int index,v2_bank *b){
    b->h.crc=v2_crc(b);
    /* Commit the checksum-bearing first sector last. */
    for(vally_u32 i=1;i<V2_BANK_SECTORS;++i)
        if(!fs_disk_write(V2_BANK_LBA+index*V2_BANK_SECTORS+i,b->bytes+i*FS_SECTOR_SIZE))return 0;
    return fs_disk_write(V2_BANK_LBA+index*V2_BANK_SECTORS,b->bytes);
}
static int fs2_mount(void){
    if(v2_end()<V2_DATA_LBA)return 0;
    for(int k=0;k<2;++k){
        bank_valid[k]=1;
        for(vally_u32 i=0;i<V2_BANK_SECTORS;++i)
            if(!fs_disk_read(V2_BANK_LBA+k*V2_BANK_SECTORS+i,banks[k].bytes+i*FS_SECTOR_SIZE)){bank_valid[k]=0;break;}
        if(bank_valid[k])bank_valid[k]=v2_validate(&banks[k]);
    }
    if(!bank_valid[0]&&!bank_valid[1])return 0;
    active_bank=!bank_valid[0]?1:!bank_valid[1]?0:
        ((int)(banks[1].h.generation-banks[0].h.generation)>0?1:0);
    fs2_valid=1;return 1;
}
static int fs2_migrate(void){
    if(!fs_partition_mode||v2_end()<V2_DATA_LBA+8)return 0;
    /* Never overwrite unknown data after the old volume. */
    for(vally_u32 l=V2_BANK_LBA;l<V2_DATA_LBA;++l){
        if(!fs_disk_read(l,v2_sector))return 0;
        for(vally_u32 j=0;j<FS_SECTOR_SIZE;++j)if(v2_sector[j])return 0;
    }
    v2_zero(&draft,sizeof(draft));draft.h.magic=V2_MAGIC;draft.h.generation=1;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)if(nodes[i].used){
        v2_entry *e=&draft.h.entries[i];
        string_copy(e->name,nodes[i].name,sizeof(e->name));
        string_copy(e->parent,nodes[i].parent,sizeof(e->parent));
        e->flags=V2_USED|(nodes[i].directory?V2_DIR:0);
        e->size=nodes[i].size;e->sectors=(e->size+511U)/512U;
        e->lba=e->size?FS_DATA_LBA+i*FS_FILE_SECTORS:0;
    }
    if(!v2_write_bank(0,&draft))return 0;
    vally_u16 super[256];if(!fs_disk_read(FS_SUPER_LBA,super))return 0;
    vally_u32 *fields=(vally_u32 *)((vally_u8 *)super+8);
    fields[0]=2;fields[1]=V2_ENTRIES;
    if(!fs_disk_write(FS_SUPER_LBA,super))return 0;
    fs2_active=1;return fs2_mount();
}
static int v2_commit(void){
    int target=1-active_bank;
    draft.h.magic=V2_MAGIC;draft.h.generation=banks[active_bank].h.generation+1;
    if(!draft.h.generation)draft.h.generation=1;
    if(!v2_write_bank(target,&draft))return 0;
    v2_copy(&banks[target],&draft,sizeof(draft));bank_valid[target]=1;active_bank=target;return 1;
}
static int v2_find(const char *parent,const char *name,int trash){
    if(!fs2_valid||!parent||!name)return -1;
    for(vally_u32 i=0;i<V2_ENTRIES;++i){
        v2_entry *e=&banks[active_bank].h.entries[i];
        if((e->flags&V2_USED)&&!!(e->flags&V2_TRASH)==trash&&
           (trash||string_equal(e->parent,parent))&&string_equal(e->name,name))return (int)i;
    }
    return -1;
}
static int v2_directory(const char *name){
    if(!name)return 0;if(!*name)return 1;
    for(vally_u32 i=0;i<V2_ENTRIES;++i){
        v2_entry *e=&banks[active_bank].h.entries[i];
        if((e->flags&(V2_USED|V2_DIR|V2_TRASH))==(V2_USED|V2_DIR)&&string_equal(e->name,name))return 1;
    }
    return 0;
}
static int v2_slot(void){
    for(vally_u32 i=0;i<V2_ENTRIES;++i)if(!banks[active_bank].h.entries[i].flags)return (int)i;
    return -1;
}
static int v2_overlap(vally_u32 a,vally_u32 n,vally_u32 b,vally_u32 m){
    return n&&m&&(vally_u64)a+n>b&&(vally_u64)b+m>a;
}
static vally_u32 v2_allocate(vally_u32 sectors){
    if(!sectors)return 0;
    vally_u64 start=V2_DATA_LBA;
    while(start+sectors<=v2_end()&&start+sectors<=0x10000000ULL){
        vally_u64 next=start;
        for(int k=0;k<2;++k)if(bank_valid[k])for(vally_u32 i=0;i<V2_ENTRIES;++i){
            v2_entry *e=&banks[k].h.entries[i];
            if(!(e->flags&V2_USED))continue;
            if(v2_overlap((vally_u32)start,sectors,e->lba,e->sectors)&&(vally_u64)e->lba+e->sectors>next)
                next=(vally_u64)e->lba+e->sectors;
            if(v2_overlap((vally_u32)start,sectors,e->old_lba,e->old_sectors)&&(vally_u64)e->old_lba+e->old_sectors>next)
                next=(vally_u64)e->old_lba+e->old_sectors;
        }
        if(next==start)return (vally_u32)start;
        start=next;
    }
    return 0;
}
static int v2_name(v2_entry *e,const char *parent,const char *name){
    return name&&*name&&string_copy(e->parent,parent,sizeof(e->parent))&&string_copy(e->name,name,sizeof(e->name));
}
static void v2_begin(void){v2_copy(&draft,&banks[active_bank],sizeof(draft));}
static vally_u32 v2_read_entry(const v2_entry *e,vally_u32 offset,char *buffer,vally_u32 capacity){
    if(!buffer||offset>=e->size)return 0;
    vally_u32 length=e->size-offset;if(length>capacity)length=capacity;
    vally_u32 done=0;
    while(done<length){
        vally_u32 at=offset+done,within=at%512,part=512-within;
        if(part>length-done)part=length-done;
        if(!fs_disk_read(e->lba+at/512,v2_sector))break;
        v2_copy(buffer+done,v2_sector+within,part);done+=part;
    }
    bytes_read+=done;return done;
}
static int v2_write_data(vally_u32 lba,const char *buffer,vally_u32 size,const v2_entry *source){
    for(vally_u32 off=0;off<size;off+=512){
        vally_u32 n=size-off;if(n>512)n=512;
        v2_zero(v2_sector,512);
        if(source){
            /* Read directly into the sector buffer to avoid aliasing v2_read_entry. */
            if(!fs_disk_read(source->lba+off/512,v2_sector))return 0;
            for(vally_u32 j=n;j<512;++j)v2_sector[j]=0;
        }else v2_copy(v2_sector,buffer+off,n);
        vally_u32 absolute;
        if(!fs_translate_lba(lba+off/512,&absolute)||!ide_disk_write_sector_cached(absolute,v2_sector))return 0;
    }
    return !size||ide_disk_flush();
}

int fs_init(void){
    int ok=legacy_fs_init();
    if(ok&&disk_backed&&!fs2_active&&!fs2_migrate())fs_boot_status=9;
    if(fs2_active&&!fs2_valid){fs_boot_status=10;disk_backed=0;return 0;}
    if(fs2_active&&fs2_valid)fs_boot_status=11;
    return ok;
}
vally_u32 fs_debug_status(void){return fs_boot_status;}
int fs_is_disk_backed(void){return legacy_fs_is_disk_backed();}
vally_u32 fs_max_file_size(void){return fs2_active?V2_MAX_FILE:FS_DATA_CAPACITY;}
vally_u64 fs_bytes_read(void){return legacy_fs_bytes_read();}
vally_u64 fs_bytes_written(void){return legacy_fs_bytes_written();}
vally_u32 fs_list(const char *directory,vally_fs_entry *entries,vally_u32 capacity){
    if(!fs2_active)return legacy_fs_list(directory,entries,capacity);
    if(!fs2_valid||!directory||(!entries&&capacity))return 0;
    int trash=string_equal(directory,"$TRASH");vally_u32 n=0;
    for(vally_u32 i=0;i<V2_ENTRIES&&n<capacity;++i){
        v2_entry *e=&banks[active_bank].h.entries[i];
        if(!(e->flags&V2_USED)||!!(e->flags&V2_TRASH)!=trash||(!trash&&!string_equal(e->parent,directory)))continue;
        string_copy(entries[n].name,e->name,sizeof(entries[n].name));
        entries[n].size=e->size;entries[n].is_directory=!!(e->flags&V2_DIR);++n;
    }
    return n;
}
vally_u32 fs_read_at(const char *dir,const char *name,vally_u32 offset,char *buffer,vally_u32 cap){
    if(!fs2_active){
        static char old[FS_DATA_CAPACITY];
        vally_u32 n=legacy_fs_read(dir,name,old,sizeof(old));
        if(offset>=n)return 0;if(cap>n-offset)cap=n-offset;
        if(buffer)v2_copy(buffer,old+offset,cap);return buffer?cap:0;
    }
    int i=v2_find(dir,name,0);
    return i<0||(banks[active_bank].h.entries[i].flags&V2_DIR)?0:v2_read_entry(&banks[active_bank].h.entries[i],offset,buffer,cap);
}
vally_u32 fs_read(const char *dir,const char *name,char *buffer,vally_u32 cap){return fs_read_at(dir,name,0,buffer,cap);}
vally_u32 fs_write(const char *dir,const char *name,const char *buffer,vally_u32 size){
    if(!fs2_active)return legacy_fs_write(dir,name,buffer,size);
    if(!fs2_valid||!buffer||size>V2_MAX_FILE||!v2_directory(dir)||!name||!*name)return 0;
    int i=v2_find(dir,name,0);if(i<0)i=v2_slot();
    if(i<0)return 0;
    v2_entry *old=&banks[active_bank].h.entries[i];
    if(old->flags&V2_DIR)return 0;
    vally_u32 sectors=(size+511U)/512U,lba=v2_allocate(sectors);
    if((sectors&&!lba)||!v2_write_data(lba,buffer,size,0))return 0;
    v2_begin();v2_entry *e=&draft.h.entries[i];
    if(e->flags){e->old_size=e->size;e->old_lba=e->lba;e->old_sectors=e->sectors;}
    else{v2_zero(e,sizeof(*e));if(!v2_name(e,dir,name))return 0;e->flags=V2_USED;}
    e->size=size;e->lba=lba;e->sectors=sectors;
    if(!v2_commit())return 0;bytes_written+=size;return size;
}
vally_u32 fs_append(const char *dir,const char *name,const char *data,vally_u32 length){
    /* System logs remain bounded, even on a large volume. */
    if(!fs2_active)return legacy_fs_append(dir,name,data,length);
    static char log_buffer[FS_DATA_CAPACITY];
    if(!data||!length||length>sizeof(log_buffer))return 0;
    int i=v2_find(dir,name,0);vally_u32 old=0;
    if(i>=0){v2_entry *e=&banks[active_bank].h.entries[i];old=e->size;
        vally_u32 keep=old>sizeof(log_buffer)-length?(vally_u32)sizeof(log_buffer)-length:old;
        if(keep&&v2_read_entry(e,old-keep,log_buffer,keep)!=keep)return 0;old=keep;
    }
    v2_copy(log_buffer+old,data,length);
    return fs_write(dir,name,log_buffer,old+length);
}
int fs_create_directory(const char *parent,const char *name){
    if(!fs2_active)return legacy_fs_create_directory(parent,name);
    if(!fs2_valid||!v2_directory(parent)||!name||!*name||v2_directory(name)||v2_find(parent,name,0)>=0)return 0;
    int i=v2_slot();if(i<0)return 0;
    v2_begin();v2_entry *e=&draft.h.entries[i];v2_zero(e,sizeof(*e));
    if(!v2_name(e,parent,name))return 0;e->flags=V2_USED|V2_DIR;return v2_commit();
}
int fs_get_parent_directory(const char *dir,char *parent,vally_u32 cap){
    if(!fs2_active)return legacy_fs_get_parent_directory(dir,parent,cap);
    if(!dir||!*dir||!parent)return 0;
    if(string_equal(dir,"$TRASH"))return string_copy(parent,"",cap);
    for(vally_u32 i=0;i<V2_ENTRIES;++i){
        v2_entry *e=&banks[active_bank].h.entries[i];
        if((e->flags&(V2_USED|V2_DIR|V2_TRASH))==(V2_USED|V2_DIR)&&string_equal(e->name,dir))
            return string_copy(parent,e->parent,cap);
    }
    return 0;
}
int fs_rename(const char *dir,const char *name,const char *new_name){
    if(!fs2_active)return legacy_fs_rename(dir,name,new_name);
    int i=v2_find(dir,name,0);if(i<0||!new_name||!*new_name)return 0;
    if(string_equal(name,new_name))return 1;
    if(v2_find(dir,new_name,0)>=0||((banks[active_bank].h.entries[i].flags&V2_DIR)&&v2_directory(new_name)))return 0;
    v2_begin();if(!string_copy(draft.h.entries[i].name,new_name,VALLY_FS_NAME_CAPACITY))return 0;
    if(draft.h.entries[i].flags&V2_DIR)for(vally_u32 j=0;j<V2_ENTRIES;++j)
        if((draft.h.entries[j].flags&V2_USED)&&string_equal(draft.h.entries[j].parent,name))
            string_copy(draft.h.entries[j].parent,new_name,VALLY_FS_NAME_CAPACITY);
    return v2_commit();
}
int fs_move(const char *dir,const char *name,const char *dest){
    if(!fs2_active)return legacy_fs_move(dir,name,dest);
    int i=v2_find(dir,name,0);if(i<0||!v2_directory(dest)||v2_find(dest,name,0)>=0)return 0;
    if(banks[active_bank].h.entries[i].flags&V2_DIR){
        char at[VALLY_FS_NAME_CAPACITY],up[VALLY_FS_NAME_CAPACITY];
        if(!string_copy(at,dest,sizeof(at)))return 0;
        for(vally_u32 n=0;at[0]&&n<V2_ENTRIES;++n){
            if(string_equal(at,name))return 0;
            if(!fs_get_parent_directory(at,up,sizeof(up)))return 0;
            string_copy(at,up,sizeof(at));
        }
        if(at[0])return 0;
    }
    v2_begin();return string_copy(draft.h.entries[i].parent,dest,VALLY_FS_NAME_CAPACITY)&&v2_commit();
}
int fs_copy(const char *dir,const char *name,const char *dest,const char *new_name){
    if(!fs2_active)return legacy_fs_copy(dir,name,dest,new_name);
    int i=v2_find(dir,name,0),slot=v2_slot();
    if(i<0||slot<0||!v2_directory(dest)||v2_find(dest,new_name,0)>=0||
       (banks[active_bank].h.entries[i].flags&V2_DIR))return 0;
    v2_entry *src=&banks[active_bank].h.entries[i];
    vally_u32 lba=v2_allocate(src->sectors);
    if((src->sectors&&!lba)||!v2_write_data(lba,0,src->size,src))return 0;
    v2_begin();v2_entry *e=&draft.h.entries[slot];v2_zero(e,sizeof(*e));
    if(!v2_name(e,dest,new_name))return 0;
    e->flags=V2_USED;e->size=src->size;e->sectors=src->sectors;e->lba=lba;return v2_commit();
}
int fs_delete(const char *dir,const char *name){
    if(!fs2_active)return legacy_fs_delete(dir,name);
    int trash=string_equal(dir,"$TRASH"),i=v2_find(dir,name,trash);
    if(i<0)return 0;
    v2_entry *old=&banks[active_bank].h.entries[i];
    if(old->flags&V2_DIR)for(vally_u32 j=0;j<V2_ENTRIES;++j)
        if((banks[active_bank].h.entries[j].flags&V2_USED)&&string_equal(banks[active_bank].h.entries[j].parent,name))return 0;
    v2_begin();
    if(trash)v2_zero(&draft.h.entries[i],sizeof(v2_entry));
    else{if(v2_find("",name,1)>=0)return 0;draft.h.entries[i].flags|=V2_TRASH;}
    return v2_commit();
}
int fs_restore(const char *name){
    if(!fs2_active)return 0;int i=v2_find("",name,1);if(i<0)return 0;
    v2_entry *e=&banks[active_bank].h.entries[i];
    if(!v2_directory(e->parent)||v2_find(e->parent,name,0)>=0)return 0;
    v2_begin();draft.h.entries[i].flags&=~V2_TRASH;return v2_commit();
}
int fs_restore_version(const char *dir,const char *name){
    if(!fs2_active)return 0;int i=v2_find(dir,name,0);if(i<0)return 0;
    v2_entry *old=&banks[active_bank].h.entries[i];if(!old->old_size)return 0;
    v2_begin();v2_entry *e=&draft.h.entries[i];e->size=old->old_size;e->lba=old->old_lba;e->sectors=old->old_sectors;
    e->old_size=old->size;e->old_lba=old->lba;e->old_sectors=old->sectors;return v2_commit();
}
int fs_has_history(const char *dir,const char *name){
    if(!fs2_active)return 0;int i=v2_find(dir,name,0);return i>=0&&banks[active_bank].h.entries[i].old_size!=0;
}
