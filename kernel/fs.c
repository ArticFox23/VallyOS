#include "fs.h"
#include "ide_disk.h"
#include "partition.h"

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
static vally_u64 fs_disk_base;
static vally_u64 fs_disk_sector_count;
static vally_u32 fs_partition_mode;
static int fs_translate_lba(vally_u32 lba,vally_u32 *absolute){
    vally_u64 relative=lba;
    if(fs_partition_mode){
        if(lba<FS_SUPER_LBA||lba>=FS_REQUIRED_SECTORS)return 0;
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
           !entry->parent[VALLY_FS_NAME_CAPACITY-1]||!entry->name[VALLY_FS_NAME_CAPACITY-1])return 0;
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
    if(partition_find_vally_data(&partition)){
        if(partition.sector_count<(FS_REQUIRED_SECTORS-FS_SUPER_LBA))return 0;
        fs_disk_base=partition.first_lba;fs_disk_sector_count=partition.sector_count;fs_partition_mode=1;
    }else{
        /* Legacy raw-disk mode: only accept an empty MBR and blank VallyFS area. */
        fs_disk_base=0;fs_disk_sector_count=ide_disk_sectors();fs_partition_mode=0;
        if(ide_disk_sectors()<FS_REQUIRED_SECTORS)return 0;
        vally_u16 first[256];
        if(!fs_disk_read(0,first)||!partition_table_empty((const vally_u8 *)first))return 0;
    }

    vally_u16 super[256];
    if(!fs_disk_read(FS_SUPER_LBA,super))return 0;
    static const vally_u8 magic[8]={'V','A','L','L','Y','F','S','1'};
    vally_u8 *sb=(vally_u8 *)super;
    int valid=1;
    for(vally_u32 i=0;i<8;++i)if(sb[i]!=magic[i])valid=0;
    vally_u32 *fields=(vally_u32 *)&sb[8];
    if(valid&&fields[0]==1&&fields[1]==FS_MAX_ENTRIES)return load_metadata();
    if(!region_is_blank())return 0;

    for(vally_u32 i=0;i<8;++i)sb[i]=magic[i];
    fields[0]=1;fields[1]=FS_MAX_ENTRIES;
    for(vally_u32 i=16;i<FS_SECTOR_SIZE;++i)sb[i]=0;
    if(!fs_disk_write(FS_SUPER_LBA,super))return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){nodes[i].used=0;nodes[i].size=0;nodes[i].directory=0;nodes[i].parent[0]=0;nodes[i].name[0]=0;}
    return save_metadata();
}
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
int fs_init(void) {
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)nodes[i].used=0;
    bytes_read=bytes_written=0;disk_backed=0;fs_disk_base=0;fs_disk_sector_count=ide_disk_sectors();fs_partition_mode=0;
    (void)partition_scan();
    disk_backed=(vally_u32)prepare_disk();
    if(!disk_backed){
        for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){nodes[i].size=0;nodes[i].directory=0;nodes[i].parent[0]=0;nodes[i].name[0]=0;}
    }
    static const char *directories[]={"DOCUMENTS","DESKTOP","DOWNLOADS","APPLICATIONS"};
    for(vally_u32 i=0;i<4;++i)
        if(find_node("",directories[i])<0&&create_node("",directories[i],1)<0)return 0;
    if(find_node("DOCUMENTS","WELCOME.TXT")<0){
        static const char welcome[]="VALLYOS DISK FILE SYSTEM";
        if(fs_write("DOCUMENTS","WELCOME.TXT",welcome,sizeof(welcome)-1)!=sizeof(welcome)-1)return 0;
    }
    if(find_node("","SYSTEM.LOG")<0){
        static const char log_header[]="VALLYOS SYSTEM LOG\n";
        if(fs_write("","SYSTEM.LOG",log_header,sizeof(log_header)-1)!=sizeof(log_header)-1)return 0;
    }
    if(find_node("","PERF.LOG")<0){
        static const char performance_header[]="VALLYOS PERFORMANCE LOG\n";
        (void)fs_write("","PERF.LOG",performance_header,sizeof(performance_header)-1);
    }
    return 1;
}
int fs_is_disk_backed(void){return disk_backed!=0;}
vally_u32 fs_list(const char *directory,vally_fs_entry *entries,vally_u32 capacity) {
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
vally_u32 fs_read(const char *directory,const char *name,char *buffer,vally_u32 capacity) {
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
vally_u32 fs_write(const char *directory,const char *name,const char *buffer,vally_u32 length) {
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
vally_u64 fs_bytes_read(void){return bytes_read;}
vally_u64 fs_bytes_written(void){return bytes_written;}

vally_u32 fs_append(const char *directory,const char *name,const char *buffer,vally_u32 length){
    if(!directory||!name||!buffer||!length||length>FS_DATA_CAPACITY)return 0;
    int index=find_node(directory,name);
    if(index<0)return fs_write(directory,name,buffer,length);
    if(nodes[index].directory)return 0;
    char *merged=fs_merge_buffer;
    vally_u32 old=nodes[index].size;
    if(old>FS_DATA_CAPACITY-length)old=FS_DATA_CAPACITY-length;
    vally_u32 skip=nodes[index].size-old;
    if(old&&fs_read(directory,name,merged,skip+old)!=skip+old)return 0;
    for(vally_u32 i=0;i<old;++i)merged[i]=merged[skip+i];
    for(vally_u32 i=0;i<length;++i)merged[old+i]=buffer[i];
    vally_u32 result=fs_write(directory,name,merged,old+length);
    for(vally_u32 i=0;i<old+length;++i)merged[i]=0;
    return result;
}

static char fs_copy_buffer[FS_DATA_CAPACITY];
int fs_delete(const char *directory,const char *name){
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
int fs_create_directory(const char *parent,const char *name){
    if(!name||!name[0])return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)
        if(nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,name))return 0;
    return create_node(parent,name,1)>=0;
}
int fs_get_parent_directory(const char *directory,char *parent,vally_u32 capacity){
    if(!directory||!directory[0]||!parent||!capacity)return 0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i){
        if(nodes[i].used&&nodes[i].directory&&string_equal(nodes[i].name,directory))
            return string_copy(parent,nodes[i].parent,capacity);
    }
    return string_copy(parent,"",capacity);
}
int fs_rename(const char *directory,const char *old_name,const char *new_name){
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
int fs_copy(const char *source_directory,const char *source_name,const char *destination_directory,const char *destination_name){
    int index=find_node(source_directory,source_name);
    if(index<0||nodes[index].directory||find_node(destination_directory,destination_name)>=0)return 0;
    vally_u32 size=fs_read(source_directory,source_name,fs_copy_buffer,sizeof(fs_copy_buffer));
    if(size!=nodes[index].size)return 0;
    return fs_write(destination_directory,destination_name,fs_copy_buffer,size)==size;
}
int fs_move(const char *source_directory,const char *source_name,const char *destination_directory){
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
