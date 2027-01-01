#include "boot_info.h"
#include "password.h"
#include "update_boot.h"
#include "../boot/uefi/gop.h"

#define EFI_BUFFER_TOO_SMALL 0x8000000000000005ULL
#define EFI_INVALID_PARAMETER 0x8000000000000002ULL
#define EFI_MEMORY_TYPE_LOADER_DATA 2
#define GOP_PIXEL_RGB 0
#define GOP_PIXEL_BGR 1
#define EFI_VARIABLE_FLAGS 7

static efi_runtime_services *runtime_services;

static vally_u32 detect_tpm2_interface(efi_system_table *st) {
    static efi_guid tcg2_guid = {
        0x607f766c, 0x7455, 0x42be, {0x93,0x0b,0xe4,0xd7,0x6d,0xb2,0x72,0x0f}
    };
    void *protocol = 0;
    if (!st || !st->boot_services || !st->boot_services->locate_protocol) return 0;
    return st->boot_services->locate_protocol(&tcg2_guid, 0, &protocol) == 0 && protocol != 0;
}

static efi_guid theme_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x01}
};
static efi_char16 theme_variable_name[] = L"VallyOSTheme";

static vally_u32 load_saved_theme(void) {
    if (!runtime_services || !runtime_services->get_variable) return 0;
    u8 theme = 0;
    usize size = sizeof(theme);
    efi_status status = runtime_services->get_variable(
        theme_variable_name, &theme_guid, 0, &size, &theme);
    return status == 0 && size == sizeof(theme) && theme < VALLY_THEME_COUNT ? theme : 0;
}

/* Valid while the kernel still uses firmware's physical memory map. */
int efi_save_theme(vally_u32 theme_index) {
    if (theme_index >= VALLY_THEME_COUNT || !runtime_services || !runtime_services->set_variable) return 0;
    u8 theme = (u8)theme_index;
    return runtime_services->set_variable(theme_variable_name, &theme_guid, EFI_VARIABLE_FLAGS,
                                          sizeof(theme), &theme) == 0;
}


static efi_guid language_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x03}
};
static efi_char16 language_variable_name[] = L"VallyOSLanguage";

vally_u32 efi_load_language(void) {
    if (!runtime_services || !runtime_services->get_variable) return 0;
    u8 language = 0;
    usize size = sizeof(language);
    efi_status status = runtime_services->get_variable(
        language_variable_name, &language_guid, 0, &size, &language);
    return status == 0 && size == sizeof(language) && language <= 1 ? language : 0;
}

int efi_save_language(vally_u32 language) {
    if (language > 1 || !runtime_services || !runtime_services->set_variable) return 0;
    u8 value = (u8)language;
    return runtime_services->set_variable(language_variable_name, &language_guid,
                                          EFI_VARIABLE_FLAGS, sizeof(value), &value) == 0;
}


typedef efi_status (__attribute__((ms_abi)) *efi_get_time_fn)(vally_system_time *, void *);
typedef efi_status (__attribute__((ms_abi)) *efi_set_time_fn)(vally_system_time *);

static vally_u32 read_pci_config(vally_u8 device,vally_u8 function,vally_u8 offset) {
    u32 address=0x80000000U|((u32)device<<11)|((u32)function<<8)|(offset&0xfc);
    __asm__ volatile ("outl %0, %1" : : "a"(address), "Nd"((u16)0x0cf8));
    u32 value;
    __asm__ volatile ("inl %1, %0" : "=a"(value) : "Nd"((u16)0x0cfc));
    return value;
}

static vally_u16 piix4_pm_base(void) {
    if(read_pci_config(7,3,0)!=0x71138086U)return 0;
    u32 bar=read_pci_config(7,3,0x40);
    if(!(bar&1U))return 0;
    vally_u16 base=(vally_u16)(bar&0xffc0U);
    return base>=0x100?base:0;
}

void efi_reset_system(vally_u32 reset_type) {
    if (reset_type > 2) return;
    if (runtime_services && runtime_services->reset_system)
        runtime_services->reset_system(reset_type, 0, 0, 0);

    if (reset_type == 2) {
        vally_u16 pm_base=piix4_pm_base();
        if(pm_base){
            u16 shutdown=(u16)((5U<<10)|(1U<<13));
            __asm__ volatile ("outw %0, %1" : : "a"(shutdown), "Nd"((u16)(pm_base+4)));
        }
        u16 qemu_shutdown=0x2000;
        __asm__ volatile ("outw %0, %1" : : "a"(qemu_shutdown), "Nd"((u16)0x0604));
        __asm__ volatile ("outw %0, %1" : : "a"(qemu_shutdown), "Nd"((u16)0xb004));
    } else {
        u8 reset = 0xfe;
        __asm__ volatile ("outb %0, %1" : : "a"(reset), "Nd"((u16)0x0064));
    }
}

int efi_suspend_system(void) {
    vally_u16 pm_base=piix4_pm_base();
    if(!pm_base)return 0;
    u16 sleep=(u16)((1U<<10)|(1U<<13));
    __asm__ volatile ("outw %0, %1" : : "a"(sleep), "Nd"((u16)(pm_base+4)));
    for(volatile u32 i=0;i<100000;++i)__asm__ volatile ("pause");
    return 1;
}
int efi_get_time(vally_system_time *time) {
    if (!time || !runtime_services || !runtime_services->get_time) return 0;
    efi_get_time_fn get_time = (efi_get_time_fn)runtime_services->get_time;
    return get_time(time, 0) == 0;
}

int efi_set_time(const vally_system_time *time) {
    if (!time || !runtime_services || !runtime_services->set_time) return 0;
    efi_set_time_fn set_time = (efi_set_time_fn)runtime_services->set_time;
    return set_time((vally_system_time *)time) == 0;
}

static efi_guid preferences_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x04}
};
static efi_char16 region_variable_name[] = L"VallyOSRegion";
static efi_char16 performance_variable_name[] = L"VallyOSPerformance";

static vally_u32 load_preference(efi_char16 *name, vally_u32 maximum, vally_u32 fallback) {
    if (!runtime_services || !runtime_services->get_variable) return fallback;
    u8 value=0;usize size=sizeof(value);
    efi_status status=runtime_services->get_variable(name,&preferences_guid,0,&size,&value);
    return status==0&&size==sizeof(value)&&value<=maximum?value:fallback;
}

static int save_preference(efi_char16 *name,vally_u32 value,vally_u32 maximum) {
    if(value>maximum||!runtime_services||!runtime_services->set_variable)return 0;
    u8 stored=(u8)value;
    return runtime_services->set_variable(name,&preferences_guid,EFI_VARIABLE_FLAGS,sizeof(stored),&stored)==0;
}

vally_u32 efi_load_region(void){return load_preference(region_variable_name,2,0);}
int efi_save_region(vally_u32 region){return save_preference(region_variable_name,region,2);}
vally_u32 efi_load_performance(void){return load_preference(performance_variable_name,2,1);}
int efi_save_performance(vally_u32 profile){return save_preference(performance_variable_name,profile,2);}

static efi_guid note_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x05}
};
static efi_char16 note_variable_name[] = L"VallyOSNote";

vally_u32 efi_load_note(char *buffer,vally_u32 capacity){
    if(!buffer||!capacity||!runtime_services||!runtime_services->get_variable)return 0;
    usize size=capacity;
    efi_status status=runtime_services->get_variable(note_variable_name,&note_guid,0,&size,buffer);
    return status==0&&size<=capacity?(vally_u32)size:0;
}
int efi_save_note(const char *buffer,vally_u32 length){
    if(!runtime_services||!runtime_services->set_variable||length>=128||(length&&!buffer))return 0;
    if(!length)return runtime_services->set_variable(note_variable_name,&note_guid,0,0,0)==0;
    return runtime_services->set_variable(note_variable_name,&note_guid,EFI_VARIABLE_FLAGS,
                                          length,(void *)buffer)==0;
}

static efi_guid calendar_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x06}
};
static efi_char16 calendar_variable_name[] = L"VallyOSCalendarEvents";

vally_u32 efi_load_calendar_events(vally_calendar_event *events,vally_u32 capacity){
    if(!events||!capacity||!runtime_services||!runtime_services->get_variable)return 0;
    usize size=(usize)capacity*sizeof(*events);
    efi_status status=runtime_services->get_variable(calendar_variable_name,&calendar_guid,0,&size,events);
    if(status||size%sizeof(*events)||size>(usize)capacity*sizeof(*events))return 0;
    return (vally_u32)(size/sizeof(*events));
}
int efi_save_calendar_events(const vally_calendar_event *events,vally_u32 count){
    if(count>VALLY_CALENDAR_EVENT_CAPACITY||(count&&!events)||!runtime_services||!runtime_services->set_variable)return 0;
    if(!count)return runtime_services->set_variable(calendar_variable_name,&calendar_guid,0,0,0)==0;
    return runtime_services->set_variable(calendar_variable_name,&calendar_guid,EFI_VARIABLE_FLAGS,
                                          (usize)count*sizeof(*events),(void *)events)==0;
}

static efi_guid user_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x02}
};
static efi_char16 user_variable_name[] = L"VallyOSUser";

#define EFI_NOT_FOUND 0x800000000000000EULL
#define VALLY_USER_DATABASE_MAGIC 0x56555344U
typedef struct {
    vally_u32 magic,version;
    char username[VALLY_USER_NAME_CAPACITY];
    vally_u64 password_hash;
} legacy_user_record;
typedef struct {
    vally_u32 magic,version,count;
    legacy_user_record users[VALLY_USER_LIMIT];
} legacy_user_database;
typedef struct {
    vally_u32 magic,version,count;
    vally_user_record users[VALLY_USER_LIMIT];
} vally_user_database;
static efi_char16 users_variable_name[] = L"VallyOSUsers";
static efi_char16 users_v2_variable_name[] = L"VallyOSUsersV2";

static int valid_user_record(const vally_user_record *u){
    if(u->magic!=VALLY_USER_MAGIC||!u->username[0]||
       u->username[VALLY_USER_NAME_CAPACITY-1])return 0;
    return u->version==1||(u->version==VALLY_USER_VERSION&&
           u->iterations==VALLY_PASSWORD_ITERATIONS&&u->reserved==0&&u->password_hash==0);
}
static int import_legacy(vally_user_record *out,const legacy_user_record *old){
    if(old->magic!=VALLY_USER_MAGIC||old->version!=1||!old->username[0]||
       old->username[VALLY_USER_NAME_CAPACITY-1])return 0;
    *out=(vally_user_record){.magic=VALLY_USER_MAGIC,.version=1,.password_hash=old->password_hash};
    for(vally_u32 i=0;i<VALLY_USER_NAME_CAPACITY;++i)out->username[i]=old->username[i];
    return 1;
}
/* A count above the limit signals an unreadable database. Never offer setup in that case. */
vally_u32 efi_load_users(vally_user_record *users,vally_u32 capacity){
    if(!users||!capacity||!runtime_services||!runtime_services->get_variable)return VALLY_USER_LIMIT+1;
    vally_user_database db={0};usize size=sizeof(db);
    efi_status status=runtime_services->get_variable(users_v2_variable_name,&user_guid,0,&size,&db);
    if(status==0){
        if(size!=sizeof(db)||db.magic!=VALLY_USER_DATABASE_MAGIC||db.version!=VALLY_USER_VERSION||
           !db.count||db.count>VALLY_USER_LIMIT||db.count>capacity)return VALLY_USER_LIMIT+1;
        for(vally_u32 i=0;i<db.count;++i){
            if(!valid_user_record(&db.users[i]))return VALLY_USER_LIMIT+1;
            users[i]=db.users[i];
        }
        return db.count;
    }
    if(status!=EFI_NOT_FOUND)return VALLY_USER_LIMIT+1;
    legacy_user_database old={0};size=sizeof(old);
    status=runtime_services->get_variable(users_variable_name,&user_guid,0,&size,&old);
    if(status==0){
        if(size!=sizeof(old)||old.magic!=VALLY_USER_DATABASE_MAGIC||old.version!=1||
           !old.count||old.count>VALLY_USER_LIMIT||old.count>capacity)return VALLY_USER_LIMIT+1;
        for(vally_u32 i=0;i<old.count;++i)
            if(!import_legacy(&users[i],&old.users[i]))return VALLY_USER_LIMIT+1;
        return old.count;
    }
    if(status!=EFI_NOT_FOUND)return VALLY_USER_LIMIT+1;
    legacy_user_record single={0};size=sizeof(single);
    status=runtime_services->get_variable(user_variable_name,&user_guid,0,&size,&single);
    if(status==EFI_NOT_FOUND)return 0;
    if(status!=0||size!=sizeof(single)||!import_legacy(users,&single))return VALLY_USER_LIMIT+1;
    return 1;
}
int efi_save_users(const vally_user_record *users,vally_u32 count){
    if(!users||!count||count>VALLY_USER_LIMIT||!runtime_services||!runtime_services->set_variable)return 0;
    vally_user_database db={.magic=VALLY_USER_DATABASE_MAGIC,.version=VALLY_USER_VERSION,.count=count};
    for(vally_u32 i=0;i<count;++i){
        if(!valid_user_record(&users[i]))return 0;
        db.users[i]=users[i];
    }
    if(runtime_services->set_variable(users_v2_variable_name,&user_guid,EFI_VARIABLE_FLAGS,sizeof(db),&db)!=0)return 0;
    /* Remove old copies only after the new database has been saved. */
    (void)runtime_services->set_variable(users_variable_name,&user_guid,0,0,0);
    (void)runtime_services->set_variable(user_variable_name,&user_guid,0,0,0);
    return 1;
}

static void halt_cpu(void) {
    for (;;) __asm__ volatile ("hlt");
}

static efi_status prepare_handoff(efi_system_table *st, void *image, vally_boot_info *info) {
    efi_boot_services *bs = st->boot_services;
    if (!bs || !bs->get_memory_map || !bs->allocate_pool || !bs->exit_boot_services) return 1;

    usize map_size = 0, key = 0, descriptor_size = 0;
    u32 descriptor_version = 0;
    efi_status status = bs->get_memory_map(&map_size, 0, &key, &descriptor_size, &descriptor_version);
    if (status != EFI_BUFFER_TOO_SMALL || descriptor_size == 0) return status;

    map_size += descriptor_size * 2;
    void *map = 0;
    status = bs->allocate_pool(EFI_MEMORY_TYPE_LOADER_DATA, map_size, &map);
    if (status || !map) return status ? status : 1;

    for (u32 attempt = 0; attempt < 3; ++attempt) {
        usize actual_size = map_size;
        status = bs->get_memory_map(&actual_size, map, &key, &descriptor_size, &descriptor_version);
        if (status) return status;
        info->memory_map.buffer = (vally_u64)map;
        info->memory_map.size = actual_size;
        info->memory_map.descriptor_size = descriptor_size;
        info->memory_map.descriptor_version = descriptor_version;
        status = bs->exit_boot_services(image, key);
        if (status == 0) return 0;
        if (status != EFI_INVALID_PARAMETER) halt_cpu();
    }
    halt_cpu();
    return 1;
}

static void boot_debug_marker(void) {
    static const char marker[] = "VALLY_KERNEL_ENTER\\n";
    for (vally_u32 i = 0; marker[i]; ++i) {
        vally_u8 byte = (vally_u8)marker[i];
        __asm__ volatile ("outb %0, %1" : : "a"(byte), "Nd"((vally_u16)0x00e9));
    }
}

typedef struct efi_rng_protocol efi_rng_protocol;
struct efi_rng_protocol {
    void *get_info;
    efi_status (EFIAPI *get_rng)(efi_rng_protocol *,efi_guid *,usize,u8 *);
};
static int hardware_seed(u8 *seed){
    u32 a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    if(!(c&(1U<<30)))return 0;
    for(u32 i=0;i<4;++i){
        u64 value=0;unsigned char ok=0;
        for(u32 attempt=0;attempt<10&&!ok;++attempt)
            __asm__ volatile("rdrand %0; setc %1":"=r"(value),"=qm"(ok));
        if(!ok)return 0;
        for(u32 j=0;j<8;++j)seed[i*8+j]=(u8)(value>>(j*8));
    }
    return 1;
}
static void initialize_password_random(efi_system_table *st){
    static efi_guid rng_guid={0x3152bca5,0xeade,0x433d,{0x86,0x2e,0xc0,0x1c,0xdc,0x29,0x1f,0x44}};
    efi_rng_protocol *rng=0;u8 seed[32]={0};int ready=0;
    if(st&&st->boot_services&&st->boot_services->locate_protocol&&
       st->boot_services->locate_protocol(&rng_guid,0,(void **)&rng)==0&&rng&&rng->get_rng)
        ready=rng->get_rng(rng,0,sizeof(seed),seed)==0;
    if(!ready)ready=hardware_seed(seed);
    if(ready)password_seed(seed,sizeof(seed));
    password_wipe(seed,sizeof(seed));
}

efi_status EFIAPI efi_main(void *image_handle, efi_system_table *system_table) {
    runtime_services = system_table ? system_table->runtime_services : 0;
    /* May start an installed update image; returns when the boot-media kernel should run. */
    vus_chain_boot(image_handle, system_table);
    initialize_password_random(system_table);
    efi_graphics_output_protocol *gop = 0;
    efi_status status = efi_locate_gop(system_table, &gop);
    if (status || !gop || !gop->mode || !gop->mode->info) return status ? status : 1;
    if (gop->mode->info->pixel_format != GOP_PIXEL_BGR &&
        gop->mode->info->pixel_format != GOP_PIXEL_RGB) return 1;

    vally_boot_info boot_info = {
        .magic = VALLY_BOOT_INFO_MAGIC,
        .version = VALLY_BOOT_INFO_VERSION,
        .structure_size = sizeof(vally_boot_info),
        .framebuffer = {
            .base_address = gop->mode->framebuffer_base,
            .buffer_size = gop->mode->framebuffer_size,
            .width = gop->mode->info->horizontal_resolution,
            .height = gop->mode->info->vertical_resolution,
            .pixels_per_scanline = gop->mode->info->pixels_per_scanline,
            .pixel_format = gop->mode->info->pixel_format
        },
        .theme_index = load_saved_theme(),
        .tpm2_interface_available = detect_tpm2_interface(system_table)
    };
    status = prepare_handoff(system_table, image_handle, &boot_info);
    if (status) return status;
    boot_debug_marker();
    kernel_main(&boot_info);
    halt_cpu();
    return 1;
}

static efi_guid update_state_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x0a}
};
static efi_char16 update_state_variable_name[] = L"VallyOSUpdateState";
int efi_load_update_state(void *state,vally_u32 size){
    if(!state||!size||!runtime_services||!runtime_services->get_variable)return 0;
    usize stored=size;
    efi_status status=runtime_services->get_variable(update_state_variable_name,&update_state_guid,0,&stored,state);
    return status==0&&stored==size;
}
int efi_save_update_state(const void *state,vally_u32 size){
    if(!state||!size||!runtime_services||!runtime_services->set_variable)return 0;
    return runtime_services->set_variable(update_state_variable_name,&update_state_guid,EFI_VARIABLE_FLAGS,size,(void *)state)==0;
}

static efi_guid crash_guid = {
    0x73564c56, 0x4f53, 0x4f53, {0x91,0x2a,0x56,0x41,0x4c,0x4c,0x59,0x09}
};
static efi_char16 crash_variable_name[] = L"VallyOSLastCrash";

int efi_save_crash_record(const vally_crash_record *record){
    if(!record||!runtime_services||!runtime_services->set_variable)return 0;
    vally_crash_record saved=*record;
    saved.magic=VALLY_CRASH_MAGIC;saved.version=VALLY_CRASH_VERSION;
    return runtime_services->set_variable(crash_variable_name,&crash_guid,EFI_VARIABLE_FLAGS,
                                          sizeof(saved),&saved)==0;
}
int efi_load_crash_record(vally_crash_record *record){
    if(!record||!runtime_services||!runtime_services->get_variable)return 0;
    vally_crash_record saved={0};usize size=sizeof(saved);
    efi_status status=runtime_services->get_variable(crash_variable_name,&crash_guid,0,&size,&saved);
    if(status!=0||size!=sizeof(saved)||saved.magic!=VALLY_CRASH_MAGIC||
       saved.version!=VALLY_CRASH_VERSION)return 0;
    *record=saved;return 1;
}
int efi_clear_crash_record(void){
    if(!runtime_services||!runtime_services->set_variable)return 0;
    return runtime_services->set_variable(crash_variable_name,&crash_guid,0,0,0)==0;
}
