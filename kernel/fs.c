#include "fs.h"

#define FS_MAX_ENTRIES 16
#define FS_DATA_CAPACITY 512

typedef struct {
    char parent[VALLY_FS_NAME_CAPACITY];
    char name[VALLY_FS_NAME_CAPACITY];
    char data[FS_DATA_CAPACITY];
    vally_u32 size;
    vally_u32 used;
    vally_u32 directory;
} fs_node;

static fs_node nodes[FS_MAX_ENTRIES];
static vally_u64 bytes_read;
static vally_u64 bytes_written;

static vally_u32 string_length(const char *text) {
    vally_u32 length=0;
    if(text) while(text[length]) ++length;
    return length;
}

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
        if(nodes[i].used&&string_equal(nodes[i].parent,parent)&&string_equal(nodes[i].name,name))
            return (int)i;
    return -1;
}

static int create_node(const char *parent,const char *name,vally_u32 directory) {
    if(!parent||!name||!name[0]||find_node(parent,name)>=0)return -1;
    if(parent[0]){
        int parent_index=find_node("",parent);
        if(parent_index<0||!nodes[parent_index].directory)return -1;
    }
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)if(!nodes[i].used){
        fs_node *node=&nodes[i];
        if(!string_copy(node->parent,parent,sizeof(node->parent))||
           !string_copy(node->name,name,sizeof(node->name)))return -1;
        node->used=1;node->directory=directory;node->size=0;
        return (int)i;
    }
    return -1;
}

int fs_init(void) {
    for(vally_u32 i=0;i<FS_MAX_ENTRIES;++i)nodes[i].used=0;
    bytes_read=0;bytes_written=0;
    if(create_node("","DOCUMENTS",1)<0)return 0;
    static const char welcome[]="VALLYOS RAM FILE SYSTEM";
    return fs_write("DOCUMENTS","WELCOME.TXT",welcome,sizeof(welcome)-1)==sizeof(welcome)-1;
}

vally_u32 fs_list(const char *directory,vally_fs_entry *entries,vally_u32 capacity) {
    if(!directory||(!entries&&capacity))return 0;
    vally_u32 count=0;
    for(vally_u32 i=0;i<FS_MAX_ENTRIES&&count<capacity;++i){
        if(!nodes[i].used||!string_equal(nodes[i].parent,directory))continue;
        vally_fs_entry *entry=&entries[count++];
        if(!string_copy(entry->name,nodes[i].name,sizeof(entry->name)))entry->name[0]=0;
        entry->size=nodes[i].size;
        entry->is_directory=nodes[i].directory;
        bytes_read+=sizeof(*entry);
    }
    return count;
}

vally_u32 fs_read(const char *directory,const char *name,char *buffer,vally_u32 capacity) {
    if(!buffer)return 0;
    int index=find_node(directory,name);
    if(index<0||nodes[index].directory)return 0;
    vally_u32 length=nodes[index].size<capacity?nodes[index].size:capacity;
    for(vally_u32 i=0;i<length;++i)buffer[i]=nodes[index].data[i];
    bytes_read+=length;
    return length;
}

vally_u32 fs_write(const char *directory,const char *name,const char *buffer,vally_u32 length) {
    if(!buffer||length>FS_DATA_CAPACITY)return 0;
    int index=find_node(directory,name);
    if(index>=0&&nodes[index].directory)return 0;
    if(index<0)index=create_node(directory,name,0);
    if(index<0)return 0;
    for(vally_u32 i=0;i<length;++i)nodes[index].data[i]=buffer[i];
    nodes[index].size=length;
    bytes_written+=length;
    return length;
}

vally_u64 fs_bytes_read(void){return bytes_read;}
vally_u64 fs_bytes_written(void){return bytes_written;}
