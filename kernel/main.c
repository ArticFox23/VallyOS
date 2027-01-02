#include "boot_info.h"
#include "royal_ui.h"
#include "ui_scale.h"
#include "password.h"
#include "process.h"
#include "audio.h"
#include "camera.h"
#include "usb_ohci.h"
#include "xhci.h"
#include "vault.h"
#include "vems.h"
#include "framebuffer.h"
#include "memory.h"
#include "keyboard.h"
#include "interrupts.h"
#include "mouse.h"
#include "fs.h"
#include "partition.h"
#include "ide_disk.h"
#include "pcnet.h"
#include "network.h"
#include "web.h"
#include "web_worker.h"
#include "github_logs.h"
#include "update_stage.h"
#include "update_client.h"
#include "update_boot.h"
#include "update.h"
#include "wallpaper_eisverna.h"
#include "wallpaper_palace.h"

#define GOP_PIXEL_RGB 0
#define GOP_PIXEL_BGR 1
#define VALLY_UI_ROW_HEIGHT (VALLY_UI_SPACE_UNIT * 14U)
#define VALLY_UI_NAV_ROW (VALLY_UI_SPACE_UNIT * 11U)
#define VALLY_ROYAL_NAVY 0x00172A46

typedef struct {
    vally_u32 background;
    vally_u32 foreground;
    vally_u32 accent;
    vally_u32 mountain;
    vally_u32 sunlight;
    vally_u32 error;
} vally_graphics_theme;

#define PROMPT_HISTORY_LIMIT 12
typedef struct {char command[160];char result[96];} vally_prompt_entry;
static vally_prompt_entry prompt_history[PROMPT_HISTORY_LIMIT];
static vally_u32 prompt_history_count,prompt_history_next,prompt_history_cursor=~0U;
static vally_u32 ui_language, mouse_enabled, cursor_drawn, cursor_saved_x, cursor_saved_y;
static vally_u32 wallpaper_index;
static vally_u32 update_channel;
static vally_u32 settings_child_page;
static vally_u32 login_options_active, task_tab, ide_available, pcnet_available, network_configured, power_status;
static vally_u32 task_selected,task_confirm,task_message;
static vally_u64 window_animation_start;
static vally_u32 window_animation_page,window_animation_active;
static vally_u64 github_log_due_ms;
static vally_u32 github_upload_status;
static vally_u32 quick_original_theme;
static vally_u32 fs_context,fs_context_selected;
static char fs_context_name[VALLY_FS_NAME_CAPACITY];
static vally_u32 startup_timer_hz = VALLY_TIMER_HZ;
static vally_u32 prompt_cursor,login_text_cursor,setup_text_cursor;
#define VALLY_TASKBAR_HEIGHT 40
#define VALLY_TOPBAR_HEIGHT 42
#define MOUSE_CURSOR_WIDTH 20
#define MOUSE_CURSOR_HEIGHT 28
static vally_u32 cursor_saved[MOUSE_CURSOR_HEIGHT][MOUSE_CURSOR_WIDTH];
static char notepad_content[4032],notepad_name[VALLY_FS_NAME_CAPACITY],notepad_directory[VALLY_FS_NAME_CAPACITY];
static vally_u32 notepad_length,notepad_status=1,notepad_runtime_error,notepad_cursor,last_file_click_index=~0U,notepad_process;
static char clipboard_name[VALLY_FS_NAME_CAPACITY],clipboard_dir[VALLY_FS_NAME_CAPACITY];
static char media_name[VALLY_FS_NAME_CAPACITY],media_dir[VALLY_FS_NAME_CAPACITY];
static vally_u32 clipboard_mode,process_selected,media_status,camera_status;
static vally_u64 last_file_click_ms;
static vally_u32 saved_window_valid[26],saved_window_x[26],saved_window_y[26],saved_window_width[26],saved_window_height[26];
static void draw_text_cursor(const vally_boot_info *boot,vally_u32 x,vally_u32 y,vally_u32 color,vally_u32 focused);
static vally_u32 saved_window_maximized[26],saved_restore_x[26],saved_restore_y[26],saved_restore_width[26],saved_restore_height[26];
static vally_u32 log_view_file,log_view_offset=~0U;
static vally_u32 opened_length;
static vally_mouse_state mouse_state;
static vally_boot_info app_window_view;
static vally_u32 app_window_x,app_window_y,app_window_width,app_window_height;
static vally_u32 restore_window_x,restore_window_y,restore_window_width,restore_window_height;
static vally_u32 app_window_maximized;
#define VISIBLE_WINDOW_LIMIT 3
static vally_u32 visible_pages[VISIBLE_WINDOW_LIMIT],visible_x[VISIBLE_WINDOW_LIMIT],visible_y[VISIBLE_WINDOW_LIMIT];
static vally_u32 visible_width[VISIBLE_WINDOW_LIMIT],visible_height[VISIBLE_WINDOW_LIMIT],visible_count;
#define MINIMIZED_WINDOW_LIMIT 3
static vally_u32 minimized_pages[MINIMIZED_WINDOW_LIMIT];
static vally_u32 minimized_x[MINIMIZED_WINDOW_LIMIT],minimized_y[MINIMIZED_WINDOW_LIMIT];
static vally_u32 minimized_width[MINIMIZED_WINDOW_LIMIT],minimized_height[MINIMIZED_WINDOW_LIMIT];
static vally_u32 minimized_count;
static vally_u32 start_menu_page;
static void minimize_window(vally_u32 page,vally_u32 x,vally_u32 y,vally_u32 width,vally_u32 height);
static void remove_minimized_window(vally_u32 index);
static const char *ui_text(const char *en,const char *it){return ui_language?it:en;}
static vally_u32 append_value(char *text,vally_u32 pos,vally_u64 value);
static void fill_round_rect(const vally_boot_info *boot,vally_u32 x,vally_u32 y,
                            vally_u32 width,vally_u32 height,vally_u32 radius,vally_u32 color);
static void draw_taskbar(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 page);
static void focus_application(vally_u32 target,vally_u32 *page,const vally_boot_info *boot);
static void draw_start_icon(const vally_boot_info *boot,const vally_graphics_theme *theme,
                            vally_u32 x,vally_u32 y,vally_u32 kind,int selected);
static void draw_start_icon_large(const vally_boot_info *boot,const vally_graphics_theme *theme,
                                  vally_u32 x,vally_u32 y,vally_u32 kind,int selected);
static void draw_startup_splash(const vally_boot_info *boot,const vally_graphics_theme *theme,const char *status,vally_u32 progress);

static const vally_graphics_theme kernel_themes[] = {
    /* Eisverna: ivory desktop, deep institutional blue and satin gold. */
    { VALLY_UI_COLOR_IVORY, VALLY_UI_COLOR_CHARCOAL, VALLY_UI_COLOR_GOLD, VALLY_UI_COLOR_BLUE, VALLY_UI_COLOR_GOLD, 0x00a94442 },
    { 0x00f5f0e6, 0x00312d28, 0x00866a36, 0x00e8dfd0, 0x00bc984e, 0x009a413a },
    { 0x0016100d, 0x00eaddc6, 0x00b78c4b, 0x0035271d, 0x00d8af5a, 0x00ce776d },
    { 0x00000000, 0x00ffffff, 0x00ffd166, 0x00ffffff, 0x00ffdb70, 0x00ff6b6b }
};
static const vally_boot_info *password_ui_boot;
static const vally_graphics_theme *password_ui_theme;
static void password_progress(vally_u32 done,vally_u32 total){
    static vally_u64 last;
    vally_u64 now=timer_milliseconds();
    if(!password_ui_boot||!password_ui_theme||!total||now-last<80)return;
    last=now;
    vally_u32 w=password_ui_boot->framebuffer.width,h=password_ui_boot->framebuffer.height;
    vally_u32 x=(w-200)/2,y=h/2+52;
    framebuffer_fill_rect(password_ui_boot,x,y,200,4,password_ui_theme->mountain);
    framebuffer_fill_rect(password_ui_boot,x,y,200*done/total,4,password_ui_theme->accent);
}
static const char *kernel_theme_names[] = {
    "ROYAL NAVY", "IVORY AND BRASS", "WALNUT GOLD", "HIGH CONTRAST"
};
#define KERNEL_THEME_COUNT VALLY_THEME_COUNT

typedef char check_kernel_theme_count[(sizeof(kernel_themes) / sizeof(kernel_themes[0]) == VALLY_THEME_COUNT) ? 1 : -1];

static void draw_centered_text(const vally_boot_info *boot, vally_u32 y,
                                const char *text, vally_u32 color) {
    vally_u32 width = 0;
    while (text[width]) ++width;
    vally_u32 text_width=width*6;
    vally_u32 x=boot->framebuffer.width>text_width?(boot->framebuffer.width-text_width)/2:0;
    framebuffer_draw_text(boot,x,y,1,text,color);
}

static vally_u32 append_page_count(char *text, vally_u64 free_pages) {
    char digits[20];
    vally_u32 count = 0;
    do {
        digits[count++] = (char)('0' + free_pages % 10);
        free_pages /= 10;
    } while (free_pages);
    for (vally_u32 i = 0; i < count; ++i)
        text[11 + i] = digits[count - 1 - i];
    text[11 + count] = '\0';
    return 11 + count;
}

static void draw_appearance(const vally_boot_info *boot, const vally_graphics_theme *theme,
                            vally_u32 theme_index, vally_u64 free_pages, vally_u32 save_status) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 scale = (fb->width - 40) / 69;
    vally_u32 height_scale = (fb->height - 86) / 18;
    if (scale > height_scale) scale = height_scale;
    if (scale > 8) scale = 8;

    vally_u32 icon_size = 18 * scale;
    vally_u32 word_width = 47 * scale;
    vally_u32 total_width = icon_size + 4 * scale + word_width;
    vally_u32 x0 = (fb->width - total_width) / 2;
    vally_u32 total_height = icon_size + 86;
    vally_u32 y0 = (fb->height - total_height) / 2;
    int center_x = (int)(x0 + 9 * scale);
    int center_y = (int)(y0 + 9 * scale);
    vally_u32 text_x = x0 + icon_size + 6 * scale;
    vally_u32 text_y = y0 + (icon_size - 7 * scale) / 2;

    framebuffer_clear(boot, theme->background);
    framebuffer_draw_circle(boot, center_x, center_y, (int)(9 * scale), theme->accent);
    framebuffer_draw_circle(boot, center_x, center_y, (int)(9 * scale - 2), theme->accent);
    framebuffer_fill_circle(boot, center_x, center_y - (int)(2 * scale),
                            (int)(2 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x, center_y - (int)(7 * scale),
                          center_x, center_y - (int)(5 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x - (int)(6 * scale), center_y - (int)(6 * scale),
                          center_x - (int)(4 * scale), center_y - (int)(4 * scale), theme->sunlight);
    framebuffer_draw_line(boot, center_x + (int)(6 * scale), center_y - (int)(6 * scale),
                          center_x + (int)(4 * scale), center_y - (int)(4 * scale), theme->sunlight);

    framebuffer_draw_line(boot, center_x - (int)(7 * scale), center_y + (int)(4 * scale),
                          center_x - (int)(3 * scale), center_y - (int)(2 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x - (int)(3 * scale), center_y - (int)(2 * scale),
                          center_x + (int)(2 * scale), center_y + (int)(4 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x + (int)(2 * scale), center_y + (int)(4 * scale),
                          center_x + (int)(6 * scale), center_y - (int)(1 * scale), theme->mountain);
    framebuffer_draw_line(boot, center_x + (int)(6 * scale), center_y - (int)(1 * scale),
                          center_x + (int)(8 * scale), center_y + (int)(4 * scale), theme->mountain);

    vally_u32 bar_y = y0 + icon_size + 8;
    vally_u32 ready_y = bar_y + 11;
    vally_u32 pages_y = ready_y + 12;
    vally_u32 theme_y = pages_y + 12;
    vally_u32 hint_y = theme_y + 12;
    vally_u32 status_y = hint_y + 12;
    vally_u32 controls_y = status_y + 12;
    char page_text[32] = "FREE PAGES ";
    vally_u32 page_length = append_page_count(page_text, free_pages);

    vally_u32 theme_width = 0;
    while (kernel_theme_names[theme_index][theme_width]) ++theme_width;
    framebuffer_draw_text(boot, text_x, text_y, scale, "VALLYOS", theme->foreground);
    framebuffer_fill_rect(boot, x0, bar_y, total_width, 3, theme->accent);
    draw_centered_text(boot, ready_y, "APPEARANCE", theme->foreground);
    vally_u32 page_text_width = page_length * 6;
    framebuffer_draw_text(boot, (fb->width - page_text_width) / 2, pages_y,
                          1, page_text, theme->foreground);
    framebuffer_draw_text(boot, (fb->width - theme_width * 6) / 2, theme_y,
                          1, kernel_theme_names[theme_index], theme->foreground);
    draw_centered_text(boot, hint_y, "ARROWS PREVIEW ENTER SAVE", theme->foreground);
    const char *status_text = save_status == 1 ? "THEME SAVED" :
                              save_status == 2 ? "SAVE FAILED" : "PREVIEW THEME";
    vally_u32 status_width = 0;
    while (status_text[status_width]) ++status_width;
    framebuffer_draw_text(boot, (fb->width - status_width * 6) / 2, status_y,
                          1, status_text, save_status == 2 ? theme->error : theme->foreground);
    draw_centered_text(boot, controls_y, "ESC BACK", theme->foreground);
}

static const char *region_name(vally_u32 region){
    static const char *names[]={"UTC","ROME CET","NEW YORK EST"};
    return region<3?names[region]:names[0];
}
static short region_offset(vally_u32 region){return region==1?60:region==2?-300:0;}
static void copy_text(char *out,const char *in,vally_u32 cap);
/* Context actions are shared by the desktop and application windows. */
enum { CT_OPEN,CT_COPY,CT_CUT,CT_PASTE,CT_RENAME,CT_TRASH,CT_RESTORE,CT_VERSION,
       CT_SETTINGS,CT_APPEARANCE,CT_FOLDER,CT_REFRESH,CT_CUSTOMIZE,CT_MINIMIZE,CT_MAXIMIZE,CT_VAULT,
       CT_CLOSE,CT_TASKS,CT_BACK,CT_FORWARD,CT_AUDIO_STOP,CT_CAMERA_STOP,CT_PIN,CT_UNPIN };
enum { CT_DESKTOP,CT_FILE,CT_TRASH_FILE,CT_WINDOW,CT_FOLDER_VIEW,CT_TITLE,CT_TASKBAR };
static vally_u32 context_mask=4095,context_customizing,context_option,context_active;
static vally_u32 reduced_motion;
static vally_u32 taskbar_pin_mask=127;
static const vally_u32 taskbar_app_pages[7]={9,17,23,6,15,16,14};
static vally_u32 taskbar_pin_count(void);
static vally_u32 context_app;
static vally_u32 context_x,context_y,context_selected,context_count,context_actions[16],context_kind;
static vally_u32 context_row,context_header;
static char context_dir[VALLY_FS_NAME_CAPACITY],context_name[VALLY_FS_NAME_CAPACITY];
static vally_u32 vault_active,vault_decrypt,vault_status;
static vally_u32 camera_usb_found,camera_host_types;
static vally_xhci_info camera_xhci;
static vally_uvc_info camera_video_info;
static char vault_dir[VALLY_FS_NAME_CAPACITY],vault_name[VALLY_FS_NAME_CAPACITY],vault_password[80];
static const char *context_label(vally_u32 action){
    static const char *en[]={"OPEN","COPY","CUT","PASTE","RENAME","TRASH / ERASE","RESTORE","PREVIOUS VERSION",
        "SETTINGS","APPEARANCE","NEW FOLDER","REFRESH","CUSTOMIZE MENU","MINIMIZE","MAXIMIZE / RESTORE","ENCRYPT / DECRYPT COPY",
        "CLOSE WINDOW","TASK MANAGER","BACK","FORWARD","STOP AUDIO","STOP CAMERA","PIN TO TASKBAR","UNPIN FROM TASKBAR"};
    static const char *it[]={"APRI","COPIA","TAGLIA","INCOLLA","RINOMINA","CESTINO / ELIMINA","RIPRISTINA","VERSIONE PRECEDENTE",
        "IMPOSTAZIONI","ASPETTO","NUOVA CARTELLA","AGGIORNA","PERSONALIZZA MENU","MINIMIZZA","INGRANDISCI / RIPRISTINA","COPIA CIFRATA / DECIFRATA",
        "CHIUDI FINESTRA","GESTIONE ATTIVITA","INDIETRO","AVANTI","FERMA AUDIO","FERMA CAMERA","AGGIUNGI ALLA BARRA","RIMUOVI DALLA BARRA"};
    return action<=CT_UNPIN?(ui_language?it[action]:en[action]):"";
}
static void context_add(vally_u32 action){if(context_count<16)context_actions[context_count++]=action;}
static void context_open(vally_u32 kind,const char *dir,const char *name,vally_u32 x,vally_u32 y,
                         const vally_framebuffer_info *fb){
    context_kind=kind;context_count=0;context_selected=0;
    copy_text(context_dir,dir?dir:"",sizeof(context_dir));
    copy_text(context_name,name?name:"",sizeof(context_name));
    if(kind==CT_FILE){context_add(CT_OPEN);
        if(context_mask&16){context_add(CT_COPY);context_add(CT_CUT);}
        if(context_mask&32)context_add(CT_RENAME);
        if(context_mask&64)context_add(CT_TRASH);
        if((context_mask&128)&&fs_has_history(dir,name))context_add(CT_VERSION);
        context_add(CT_VAULT);
    }
    if(kind==CT_TRASH_FILE){context_add(CT_RESTORE);}
    if((kind==CT_DESKTOP||kind==CT_FILE||kind==CT_FOLDER_VIEW)&&clipboard_mode)context_add(CT_PASTE);
    if(kind==CT_TITLE){
        if(context_mask&256){context_add(CT_MINIMIZE);context_add(CT_MAXIMIZE);}
        context_add(CT_CLOSE);
    }
    if((context_mask&512)&&(kind==CT_TITLE||kind==CT_WINDOW)&&context_app==23){
        context_add(CT_BACK);context_add(CT_FORWARD);context_add(CT_REFRESH);
    }
    if((context_mask&2048)&&(kind==CT_TITLE||kind==CT_WINDOW)&&context_app==14)context_add(CT_AUDIO_STOP);
    if((context_mask&2048)&&(kind==CT_TITLE||kind==CT_WINDOW)&&context_app==24)context_add(CT_CAMERA_STOP);
    if((kind==CT_TITLE||kind==CT_WINDOW)&&context_app==6&&(context_mask&2))context_add(CT_APPEARANCE);
    if(kind==CT_TITLE&&context_app==9){
        if(context_mask&4)context_add(CT_FOLDER);
        if(context_mask&8)context_add(CT_REFRESH);
    }
    if((context_mask&1024)&&kind==CT_TASKBAR){
        vally_u32 app_index=7;
        for(vally_u32 i=0;i<7;++i)if(taskbar_app_pages[i]==context_app)app_index=i;
        if(app_index<7){if(taskbar_pin_mask&(1U<<app_index))context_add(CT_UNPIN);else if(taskbar_pin_count()<7)context_add(CT_PIN);}
        else{context_add(CT_SETTINGS);context_add(CT_TASKS);context_add(CT_APPEARANCE);}
    }
    if((context_mask&1)&&kind==CT_DESKTOP)context_add(CT_SETTINGS);
    if((context_mask&2)&&kind==CT_DESKTOP)context_add(CT_APPEARANCE);
    if((context_mask&4)&&(kind==CT_DESKTOP||kind==CT_FILE||kind==CT_FOLDER_VIEW))context_add(CT_FOLDER);
    if((context_mask&8)&&(kind==CT_DESKTOP||kind==CT_FOLDER_VIEW))context_add(CT_REFRESH);
    context_add(CT_CUSTOMIZE);
    context_row=fb->height<220?10:16;context_header=fb->height<220?2:20;
    vally_u32 h=context_count*context_row+context_header+8,w=190;
    context_x=x+w>fb->width?fb->width-w:x;
    context_y=y+h>fb->height?fb->height-h:y;
    context_active=1;
}
static void draw_context_overlay(const vally_boot_info *boot,const vally_graphics_theme *theme){
    if(!context_active)return;
    vally_u32 h=context_count*context_row+context_header+8;
    framebuffer_fill_rect(boot,context_x+2,context_y+2,190,h,0x00091220);
    framebuffer_fill_rect(boot,context_x,context_y,190,h,theme->foreground);
    framebuffer_fill_rect(boot,context_x+1,context_y+1,188,h-2,theme->background);
    if(context_header>2){
        const char *title=context_kind==CT_TITLE?ui_text("WINDOW","FINESTRA"):
            context_kind==CT_TASKBAR?ui_text("TASKBAR","BARRA APPLICAZIONI"):
            context_kind==CT_FILE||context_kind==CT_TRASH_FILE?ui_text("FILE","FILE"):ui_text("ACTIONS","AZIONI");
        framebuffer_draw_text(boot,context_x+9,context_y+5,1,title,theme->accent);
        framebuffer_fill_rect(boot,context_x+5,context_y+context_header,180,1,theme->accent);
    }
    for(vally_u32 i=0;i<context_count;++i){
        vally_u32 y=context_y+context_header+4+i*context_row;
        if(i==context_selected)framebuffer_fill_rect(boot,context_x+3,y,184,context_row,theme->accent);
        framebuffer_draw_text(boot,context_x+8,y+(context_row-8)/2,1,context_label(context_actions[i]),
                              i==context_selected?theme->background:theme->foreground);
    }
}
static void draw_vault_overlay(const vally_boot_info *boot,const vally_graphics_theme *t){
    if(!vault_active)return;
    vally_u32 w=boot->framebuffer.width<320?boot->framebuffer.width:320;
    vally_u32 x=(boot->framebuffer.width-w)/2,y=boot->framebuffer.height/2-48;
    framebuffer_fill_rect(boot,x,y,w,96,t->accent);
    framebuffer_fill_rect(boot,x+2,y+22,w-4,72,t->background);
    framebuffer_draw_text(boot,x+10,y+7,1,ui_text("ENCRYPTED FILE COPY","COPIA CIFRATA"),t->background);
    framebuffer_draw_text(boot,x+10,y+30,1,vault_name,t->foreground);
    char mask[81];unsigned n=0;while(n<80&&vault_password[n]){mask[n]='*';++n;}mask[n]=0;
    framebuffer_draw_text(boot,x+10,y+44,1,mask,t->foreground);
    const char *msg=vault_status==VAULT_OK?ui_text("COPY CREATED","COPIA CREATA"):
        vault_status==VAULT_EXISTS?ui_text("DESTINATION EXISTS","DESTINAZIONE ESISTENTE"):
        vault_status==VAULT_RANDOM?ui_text("SECURE RANDOM UNAVAILABLE","CASUALITA SICURA ASSENTE"):
        vault_status==VAULT_IO?ui_text("STORAGE ERROR","ERRORE ARCHIVIO"):
        vault_status==VAULT_INVALID?ui_text("INVALID FILE OR PASSPHRASE","FILE O FRASE NON VALIDI"):
        ui_text("ENTER PASSPHRASE (12+ CHARS)","FRASE SEGRETA (12+ CARATTERI)");
    framebuffer_draw_text(boot,x+10,y+60,1,msg,vault_status&&vault_status!=VAULT_OK?t->error:t->accent);
    framebuffer_draw_text(boot,x+10,y+78,1,ui_text("ENTER CONFIRM   ESC CLOSE","INVIO CONFERMA   ESC CHIUDI"),t->foreground);
}
static void context_load(void){
    char data[3]={0};vally_u32 n=fs_read("","MENU.CFG",data,3);
    if(n==2&&data[0]==1)context_mask=496U|((unsigned char)data[1]&15U);
    if(n==3&&data[0]==2)context_mask=3584U|(((unsigned char)data[1]|((unsigned)(unsigned char)data[2]<<8))&511U);
    if(n==3&&data[0]==3)context_mask=((unsigned char)data[1]|((unsigned)(unsigned char)data[2]<<8))&4095U;
    char access=0;if(fs_read("","ACCESS.CFG",&access,1)==1)reduced_motion=access==1;
}
static int context_save(void){
    char data[3]={3,(char)context_mask,(char)(context_mask>>8)};return fs_write("","MENU.CFG",data,3)==3;
}
static const vally_u32 settings_items[5][13]={
    {0,1,3,11,14,22},{2,4,6,22},{5,22},{7,8,10,12,13,15,16,17,18,19,20,21,22},{9,22}
};
static vally_u32 settings_group(vally_u32 item){
    for(vally_u32 g=0;g<5;++g)for(vally_u32 j=0;j<13;++j)if(settings_items[g][j]==item)return g;
    return 0;
}
static vally_u32 settings_step(vally_u32 item,int direction){
    vally_u32 g=settings_group(item),n=0,at=0;
    while(n<13&&settings_items[g][n]<22){if(settings_items[g][n]==item)at=n;++n;}
    return settings_items[g][(at+n+(direction<0?n-1:1))%n];
}
static const char *context_options[2][12]={
    {"SETTINGS","APPEARANCE","NEW FOLDER","REFRESH","COPY / CUT","RENAME","TRASH","FILE HISTORY","WINDOW CONTROLS","BROWSER NAVIGATION","TASKBAR ACTIONS","MEDIA CONTROLS"},
    {"IMPOSTAZIONI","ASPETTO","NUOVA CARTELLA","AGGIORNA","COPIA / TAGLIA","RINOMINA","CESTINO","CRONOLOGIA FILE","CONTROLLI FINESTRA","NAVIGAZIONE BROWSER","AZIONI BARRA","CONTROLLI MEDIA"}
};
static vally_u32 settings_rows(vally_u32 height,vally_u32 row){
    return height>78?(height-78)/row:1;
}
static vally_u32 settings_first(vally_u32 selected,vally_u32 height){
    vally_u32 g=settings_group(selected),i=0;
    vally_u32 rows=height>110?(height-110)/56:1;
    if(!rows)rows=1;
    while(i<13&&settings_items[g][i]<22&&settings_items[g][i]!=selected)++i;
    return i>=rows?i-rows+1:0;
}
static vally_u32 context_first(vally_u32 height){
    vally_u32 rows=settings_rows(height,18);if(!rows)rows=1;
    return context_option>=rows?context_option-rows+1:0;
}
static void draw_limited(const vally_boot_info *b,vally_u32 x,vally_u32 y,vally_u32 width,
                         const char *s,vally_u32 color){
    char line[121];vally_u32 n=0,limit=width/12;if(limit>120)limit=120;
    while(n<limit&&s[n]){line[n]=s[n];++n;}line[n]=0;
    framebuffer_draw_text_aa(b,x,y,1,line,color);
}
static void draw_settings(const vally_boot_info *boot,const vally_graphics_theme *theme,
                          vally_u32 selected,vally_u32 save_status,vally_u32 region,vally_u32 profile){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 local_mouse_x=mouse_state.x>=app_window_x?mouse_state.x-app_window_x:~0U;
    vally_u32 local_mouse_y=mouse_state.y>=app_window_y+VALLY_TOPBAR_HEIGHT?mouse_state.y-app_window_y-VALLY_TOPBAR_HEIGHT:~0U;
    static const char *labels[2][22]={
      {"Appearance","Language","Date and time","Region","Performance","Users","System information","Logs","Task manager","Network","Files","Context menus","Camera","Audio studio","Reduced motion","Web browser","Calculator","Calendar","Terminal","Notepad","About VallyOS","Updates"},
      {"Aspetto","Lingua","Data e ora","Regione","Prestazioni","Utenti","Informazioni sistema","Registri","Gestione attivita","Rete","File","Menu contestuali","Fotocamera","Studio audio","Movimento ridotto","Browser web","Calcolatrice","Calendario","Terminale","Blocco note","Info VallyOS","Aggiornamenti"}};
    const char *descriptions[2][22]={
      {"Theme and colors","Interface language","System clock","Time zone","Timer profile","Local accounts","Hardware and version","Diagnostic events","Windows and processes","Connection status","Browse stored files","Right click actions","Camera preview","Record and play sound",reduced_motion?"Animations off":"Animations on","Browse secure pages","Arithmetic","Events and dates","System commands","Edit text","Project information","Select channel and check GitHub releases"},
      {"Tema e colori","Lingua interfaccia","Orologio di sistema","Fuso orario","Profilo timer","Account locali","Hardware e versione","Eventi diagnostici","Finestre e processi","Stato connessione","Esplora archivio","Azioni clic destro","Anteprima fotocamera","Registra e riproduci",reduced_motion?"Animazioni disattivate":"Animazioni attive","Naviga pagine sicure","Operazioni aritmetiche","Eventi e date","Comandi di sistema","Modifica testo","Informazioni progetto","Scegli canale e controlla le release GitHub"}};
    static const char *groups[2][5]={
      {"Personalization","System","Accounts","Tools","Network"},
      {"Personalizza","Sistema","Account","Strumenti","Rete"}};
    static const char *group_help[2][5]={
      {"Choose the look and feel of VALLYOS","Display, time and performance","Local users and sign-in","Built-in apps and diagnostics","Connection and network options"},
      {"Scegli l'aspetto di VALLYOS","Schermo, ora e prestazioni","Utenti locali e accesso","App integrate e diagnostica","Connessione e rete"}};
    vally_u32 lang=ui_language?1:0,group=settings_group(selected),active_theme=0;
    vally_u32 nav_w=fb->width/3;
    if(nav_w<132)nav_w=fb->width/3;
    if(nav_w>210)nav_w=210;
    if(nav_w<1)nav_w=1;
    for(vally_u32 i=0;i<KERNEL_THEME_COUNT;++i)if(theme==&kernel_themes[i])active_theme=i;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,26,theme->mountain);
    framebuffer_draw_text_aa(boot,12,6,1,ui_text("SETTINGS","IMPOSTAZIONI"),theme->background);
    framebuffer_fill_rect(boot,0,26,nav_w,fb->height-26,theme->mountain);
    if(context_customizing&&selected==11){
        draw_limited(boot,nav_w+16,40,fb->width-nav_w-24,
                     ui_text("Choose visible actions","Scegli le azioni visibili"),theme->foreground);
        vally_u32 first=context_first(fb->height),rows=settings_rows(fb->height,22);
        for(vally_u32 j=0;j<rows&&first+j<12;++j){
            vally_u32 k=first+j,y=76+j*22;
            if(k==context_option)fill_round_rect(boot,nav_w+10,y,fb->width-nav_w-20,20,5,theme->mountain);
            vally_u32 c=k==context_option?theme->background:theme->foreground;
            framebuffer_draw_text(boot,nav_w+18,y+6,1,(context_mask&(1U<<k))?"[X]":"[ ]",c);
            draw_limited(boot,nav_w+46,y+6,fb->width-nav_w-56,context_options[lang][k],c);
        }
    }else{
        for(vally_u32 g=0;g<5;++g){
            vally_u32 y=42+g*VALLY_UI_NAV_ROW;
            int hovered=local_mouse_x>=8&&local_mouse_x<nav_w-8&&local_mouse_y>=y&&local_mouse_y<y+35;
            if(g==group)fill_round_rect(boot,8,y,nav_w>16?nav_w-16:1,35,VALLY_UI_RADIUS_CARD,theme->accent);
            else if(hovered)fill_round_rect(boot,8,y,nav_w>16?nav_w-16:1,35,VALLY_UI_RADIUS_CARD,theme->sunlight);
            vally_u32 c=g==group?theme->foreground:hovered?theme->background:theme->background;
            framebuffer_draw_text_aa(boot,18,y+10,1,groups[lang][g],c);
        }
        vally_u32 content_x=nav_w+18;
        vally_u32 content_w=fb->width>content_x+16?fb->width-content_x-16:1;
        framebuffer_draw_text_aa(boot,content_x,37,1,groups[lang][group],theme->foreground);
        draw_limited(boot,content_x,55,content_w,group_help[lang][group],theme->mountain);
        framebuffer_draw_line(boot,(int)content_x,71,(int)(fb->width-12),71,theme->mountain);
        vally_u32 rows=fb->height>110?(fb->height-110)/VALLY_UI_ROW_HEIGHT:1;
        vally_u32 first=0,index=0;
        while(index<13&&settings_items[group][index]<22&&settings_items[group][index]!=selected)++index;
        if(index>=rows)first=index-rows+1;
        for(vally_u32 j=0;j<rows&&first+j<13&&settings_items[group][first+j]<22;++j){
            vally_u32 item=settings_items[group][first+j],y=82+j*VALLY_UI_ROW_HEIGHT;
            vally_u32 card_x=nav_w+10,card_w=fb->width>card_x+10?fb->width-card_x-10:1;
            int active=item==selected;
            int hovered=local_mouse_x>=card_x&&local_mouse_x<card_x+card_w&&local_mouse_y>=y&&local_mouse_y<y+50;
            if(active)fill_round_rect(boot,card_x,y,card_w,50,6,theme->mountain);
            else if(hovered)fill_round_rect(boot,card_x,y,card_w,50,6,theme->sunlight);
            else framebuffer_draw_line(boot,(int)card_x,(int)(y+51),(int)(card_x+card_w),(int)(y+51),theme->mountain);
            if(active)fill_round_rect(boot,card_x,y+8,3,34,1,theme->accent);
            const char *state=ui_text("Open","Apri");
            static const char *profiles[3][2]={{"Performance","Prestazioni"},{"Balanced","Bilanciato"},{"Power save","Risparmio"}};
            if(item==0)state=kernel_theme_names[active_theme];
            else if(item==1)state=ui_language?ui_text("Italiano","Italiano"):ui_text("English","English");
            else if(item==3)state=region==0?"UTC":region==1?ui_text("Rome CET","Roma CET"):ui_text("New York EST","New York EST");
            else if(item==4)state=profiles[profile<3?profile:1][lang];
            else if(item==9)state=network_configured?ui_text("DHCP ready","DHCP attivo"):ui_text("Not set","Non attiva");
            else if(item==11)state=ui_text("Configure","Configura");
            else if(item==14)state=reduced_motion?ui_text("On","Attivo"):ui_text("Off","Disattivo");
            vally_u32 state_x=fb->width>96?fb->width-96:0;
            vally_u32 text_w=state_x>card_x+24?state_x-card_x-24:1;
            vally_u32 title_color=active?theme->background:theme->foreground;
            vally_u32 detail_color=active?theme->sunlight:theme->mountain;
            draw_limited(boot,card_x+12,y+9,text_w,labels[lang][item],title_color);
            fill_round_rect(boot,state_x,y+8,82,20,6,active?theme->background:theme->mountain);
            draw_limited(boot,state_x+7,y+14,68,state,active?theme->foreground:theme->background);
            if(item==0&&active){
                draw_limited(boot,card_x+12,y+29,text_w,kernel_theme_names[active_theme],theme->sunlight);
                for(vally_u32 sw=0;sw<KERNEL_THEME_COUNT;++sw){
                    vally_u32 sx=fb->width-78+sw*16;
                    fill_round_rect(boot,sx,y+30,13,13,4,kernel_themes[sw].mountain);
                    if(sw==active_theme)framebuffer_draw_line(boot,(int)sx+2,(int)y+45,(int)sx+11,(int)y+45,theme->sunlight);
                }
            }else draw_limited(boot,card_x+12,y+29,text_w,descriptions[lang][item],detail_color);
        }
    }
    if(save_status==2)
        draw_limited(boot,nav_w+12,fb->height-14,fb->width-nav_w-20,
                     ui_text("Could not save this setting","Impossibile salvare questa impostazione"),theme->error);

}

static vally_u32 month_days(vally_u32 year,vally_u32 month){
    static const vally_u8 days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(month<1||month>12)return 31;
    if(month==2&&(!(year%4)&&(year%100||!(year%400))))return 29;
    return days[month-1];
}
static void draw_clock_settings(const vally_boot_info *boot,const vally_graphics_theme *theme,
                                const vally_system_time *time,vally_u32 valid,vally_u32 field,
                                vally_u32 region,vally_u32 status){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,26,theme->accent);
    draw_centered_text(boot,9,ui_text("DATE AND TIME","DATA E ORA"),theme->background);
    if(valid){
        static const char *labels[]={"YEAR","MONTH","DAY","HOUR","MINUTE","SECOND"};
        for(vally_u32 i=0;i<6;++i){
            vally_u32 y=32+i*13;
            if(i==field)framebuffer_fill_rect(boot,85,y-1,260,12,theme->accent);
            const char *label=ui_language?
                (i==0?"ANNO":i==1?"MESE":i==2?"GIORNO":i==3?"ORA":i==4?"MINUTI":"SECONDI"):labels[i];
            framebuffer_draw_text(boot,94,y+2,1,label,i==field?theme->background:theme->foreground);
            vally_u32 value=i==0?time->year:i==1?time->month:i==2?time->day:
                            i==3?time->hour:i==4?time->minute:time->second;
            char number[12];number[0]=0;append_value(number,0,value);
            framebuffer_draw_text(boot,270,y+2,1,number,i==field?theme->background:theme->foreground);
        }
        draw_centered_text(boot,111,region_name(region),theme->accent);
        if(status)draw_centered_text(boot,119,status==1?ui_text("CLOCK SAVED","ORA SALVATA"):ui_text("SAVE FAILED","SALVATAGGIO FALLITO"),status==1?theme->foreground:theme->error);
    }else{
        draw_centered_text(boot,66,ui_text("UEFI CLOCK NOT AVAILABLE","OROLOGIO UEFI NON DISPONIBILE"),theme->error);
    }
    framebuffer_fill_rect(boot,0,fb->height-20,fb->width,20,theme->accent);
    draw_centered_text(boot,fb->height-13,ui_text("LEFT RIGHT FIELD UP DOWN CHANGE ENTER SAVE","SX DX CAMPO SU GIU CAMBIA INVIO SALVA"),theme->background);
}

static int mouse_cursor_contains(int x,int y){
    static const signed char px[7]={1,1,6,10,14,10,18};
    static const signed char py[7]={1,21,16,25,23,14,14};
    int inside=0;
    for(int i=0,j=6;i<7;j=i++){
        int yi=py[i],yj=py[j],xi=px[i],xj=px[j];
        if((yi>y)!=(yj>y)){
            int cross_x=xi+(xj-xi)*(y-yi)/(yj-yi);
            if(x<cross_x)inside=!inside;
        }
    }
    return inside;
}
static void erase_mouse_cursor(const vally_boot_info *boot){
    if(!cursor_drawn)return;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    for(vally_u32 y=0;y<MOUSE_CURSOR_HEIGHT;++y)for(vally_u32 x=0;x<MOUSE_CURSOR_WIDTH;++x){
        vally_u64 index=(vally_u64)(cursor_saved_y+y)*fb->pixels_per_scanline+cursor_saved_x+x;
        if(cursor_saved_x+x<fb->width&&cursor_saved_y+y<fb->height&&index<fb->buffer_size/4)
            framebuffer_put_pixel(boot,cursor_saved_x+x,cursor_saved_y+y,cursor_saved[y][x]);
    }
    cursor_drawn=0;
}
static void draw_mouse_cursor(const vally_boot_info *boot,const vally_graphics_theme *theme){
    (void)theme;
    if(!mouse_enabled)return;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    erase_mouse_cursor(boot);
    cursor_saved_x=mouse_state.x;cursor_saved_y=mouse_state.y;
    for(vally_u32 y=0;y<MOUSE_CURSOR_HEIGHT;++y)for(vally_u32 x=0;x<MOUSE_CURSOR_WIDTH;++x){
        vally_u32 px=cursor_saved_x+x,py=cursor_saved_y+y;
        vally_u64 index=(vally_u64)py*fb->pixels_per_scanline+px;
        if(px<fb->width&&py<fb->height&&index<fb->buffer_size/4)
            cursor_saved[y][x]=framebuffer_get_pixel(boot,px,py);
    }
    /* A clean ivory arrow with a dark outline; no offset trail or decoration. */
    for(vally_u32 y=0;y<MOUSE_CURSOR_HEIGHT;++y)for(vally_u32 x=0;x<MOUSE_CURSOR_WIDTH;++x){
        vally_u32 px=cursor_saved_x+x,py=cursor_saved_y+y;
        if(px>=fb->width||py>=fb->height)continue;
        if(!mouse_cursor_contains((int)x,(int)y))continue;
        int edge=!mouse_cursor_contains((int)x-1,(int)y)||!mouse_cursor_contains((int)x+1,(int)y)||
                 !mouse_cursor_contains((int)x,(int)y-1)||!mouse_cursor_contains((int)x,(int)y+1);
        framebuffer_put_pixel(boot,px,py,edge?0x00101927:0x00fffdf7);
    }
    cursor_drawn=1;
}

static void draw_power_options(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 selected){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    const char *items[]={ui_text("LOCK","BLOCCA"),ui_text("RESTART","RIAVVIA"),ui_text("SHUT DOWN","ARRESTA")};
    vally_u32 x=(fb->width-260)/2,y=(fb->height-104)/2;
    erase_mouse_cursor(boot);
    framebuffer_fill_rect(boot,x+3,y+4,260,104,0x00091220);
    framebuffer_fill_rect(boot,x,y,260,104,theme->accent);
    framebuffer_fill_rect(boot,x+1,y+1,258,102,theme->background);
    framebuffer_fill_rect(boot,x+1,y+1,258,22,theme->accent);
    draw_centered_text(boot,y+8,ui_text("POWER","ALIMENTAZIONE"),theme->background);
    for(vally_u32 i=0;i<3;++i){
        vally_u32 row_y=y+28+i*18;
        if(i==selected)framebuffer_fill_rect(boot,x+18,row_y,224,16,theme->accent);
        draw_centered_text(boot,row_y+4,items[i],i==selected?theme->background:theme->foreground);
    }
    draw_centered_text(boot,y+72,power_status?ui_text("POWER REQUEST FAILED - INPUT RESTORED","ARRESTO NON RIUSCITO - INPUT ATTIVO"):ui_text("ESC CANCEL","ESC ANNULLA"),power_status?theme->error:theme->foreground);
    draw_centered_text(boot,y+91,ui_text("ESC CANCEL","ESC ANNULLA"),theme->foreground);
    cursor_drawn=0;draw_mouse_cursor(boot,theme);
}
static void draw_quick_settings(const vally_boot_info *boot,const vally_graphics_theme *theme,
                                vally_u32 theme_index,vally_u32 selected,vally_u32 status){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static const char *theme_names[]={"MIDNIGHT BLUE","SOFT LIGHT","WARM AMBER","HIGH CONTRAST"};
    const char *rows[]={ui_text("AUDIO DRIVER NOT AVAILABLE","DRIVER AUDIO NON DISPONIBILE"),
        theme_names[theme_index],ui_text("NETWORK STATUS","STATO RETE")};
    vally_u32 width=fb->width<376?fb->width-24:352;
    vally_u32 x=(fb->width-width)/2,y=(fb->height-122)/2;
    erase_mouse_cursor(boot);
    framebuffer_fill_rect(boot,x+3,y+4,width,122,0x00091220);
    framebuffer_fill_rect(boot,x,y,width,122,theme->accent);
    framebuffer_fill_rect(boot,x+1,y+1,width-2,120,theme->background);
    framebuffer_fill_rect(boot,x+1,y+1,width-2,22,theme->accent);
    draw_centered_text(boot,y+8,ui_text("QUICK SETTINGS","IMPOSTAZIONI RAPIDE"),theme->background);
    for(vally_u32 i=0;i<3;++i){
        vally_u32 row_y=y+31+i*20;
        if(i==selected)framebuffer_fill_rect(boot,x+10,row_y,width-20,17,theme->accent);
        draw_centered_text(boot,row_y+5,rows[i],i==selected?theme->background:theme->foreground);
    }
    if(status)draw_centered_text(boot,y+94,ui_text("SETTING SAVED","IMPOSTAZIONE SALVATA"),theme->foreground);
    draw_centered_text(boot,y+108,ui_text("ESC CLOSE","ESC CHIUDI"),theme->foreground);
    cursor_drawn=0;draw_mouse_cursor(boot,theme);
}
static void format_ipv4(vally_u32 address,char out[16]){
    vally_u32 n=0;
    for(vally_u32 part=0;part<4;++part){if(part)out[n++]='.';n=append_value(out,n,(address>>(24-part*8))&255U);}
    out[n]=0;
}
static void draw_network_page(const vally_boot_info *boot,const vally_graphics_theme *theme){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    char mac_line[24]="MAC ";static const char hex[]="0123456789ABCDEF";
    const vally_u8 *mac=pcnet_available?pcnet_mac_address():0;vally_u32 n=4;
    if(mac){for(vally_u32 i=0;i<6;++i){mac_line[n++]=hex[mac[i]>>4];mac_line[n++]=hex[mac[i]&15];if(i<5)mac_line[n++]=':';}}
    else{mac_line[n++]='N';mac_line[n++]='/';mac_line[n++]='A';}mac_line[n]=0;
    vally_ipv4_config cfg={0};int configured=network_get_ipv4_config(&cfg);
    char ip[16],mask[16],gateway[16],dns[16];format_ipv4(cfg.address,ip);format_ipv4(cfg.netmask,mask);format_ipv4(cfg.gateway,gateway);format_ipv4(cfg.dns,dns);
    cursor_drawn=0;framebuffer_clear(boot,theme->background);framebuffer_fill_rect(boot,0,0,fb->width,26,theme->accent);
    vally_u32 y=fb->height/2-48;
    draw_centered_text(boot,y,pcnet_available?ui_text("AMD PCNET ETHERNET DETECTED","SCHEDA ETHERNET AMD PCNET RILEVATA"):ui_text("PCNET ETHERNET NOT DETECTED","SCHEDA ETHERNET PCNET NON RILEVATA"),pcnet_available?theme->accent:theme->error);
    draw_centered_text(boot,y+13,mac_line,theme->foreground);
    draw_centered_text(boot,y+26,configured?ui_text("DHCP LEASE ACTIVE","LEASE DHCP ATTIVO"):pcnet_available?ui_text("DHCP: NO LEASE","DHCP: NESSUN LEASE"):ui_text("ETHERNET TX/RX UNAVAILABLE","ETHERNET TX/RX NON DISPONIBILI"),configured?theme->accent:theme->error);
    if(configured){
        char line[48]="IP ";vally_u32 p=3;for(vally_u32 i=0;ip[i];++i)line[p++]=ip[i];line[p]=0;draw_centered_text(boot,y+39,line,theme->foreground);
        char maskline[48]="MASK ";p=5;for(vally_u32 i=0;mask[i];++i)maskline[p++]=mask[i];maskline[p]=0;draw_centered_text(boot,y+52,maskline,theme->foreground);
        char gwline[48]="GATEWAY ";p=8;for(vally_u32 i=0;gateway[i];++i)gwline[p++]=gateway[i];gwline[p]=0;draw_centered_text(boot,y+65,gwline,theme->foreground);
        char dnsline[48]="DNS ";p=4;for(vally_u32 i=0;dns[i];++i)dnsline[p++]=dns[i];dnsline[p]=0;draw_centered_text(boot,y+78,dnsline,theme->foreground);
        draw_centered_text(boot,y+91,ui_text("DHCP IPV4 UDP DNS TCP TLS HTTPS BROWSER READY","DHCP IPV4 UDP DNS TCP TLS HTTPS BROWSER PRONTO"),theme->accent);
    }else{
        draw_centered_text(boot,y+39,ui_text("IPV4: NO DHCP CONFIGURATION","IPV4: DHCP NON CONFIGURATO"),theme->error);
        draw_centered_text(boot,y+52,ui_text("GATEWAY: UNAVAILABLE","GATEWAY: NON DISPONIBILE"),theme->foreground);
        draw_centered_text(boot,y+65,ui_text("DNS: UNAVAILABLE","DNS: NON DISPONIBILE"),theme->foreground);
        draw_centered_text(boot,y+78,ui_text("INTERNET: NETWORK CONFIGURATION REQUIRED","INTERNET: CONFIGURAZIONE RETE RICHIESTA"),theme->error);
    }
    draw_centered_text(boot,fb->height-13,ui_text("ESC BACK","ESC INDIETRO"),theme->foreground);
}

static int text_equal(const char *a,const char *b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
static int command_equal(const char *a,const char *b){
    vally_u32 i=0;
    while(a[i]&&b[i]){
        char x=a[i],y=b[i];
        if(x>='a'&&x<='z')x=(char)(x-'a'+'A');
        if(y>='a'&&y<='z')y=(char)(y-'a'+'A');
        if(x!=y)return 0;
        ++i;
    }
    return a[i]==b[i];
}
static void copy_text(char *out,const char *in,vally_u32 cap){
    vally_u32 i=0;
    while(in[i]&&i+1<cap){out[i]=in[i];++i;}
    out[i]=0;
}
static int filename_exists(const char *directory,const char *name){
    static vally_fs_entry entries[128];
    vally_u32 count=fs_list(directory,entries,128);
    for(vally_u32 i=0;i<count;++i)if(command_equal(entries[i].name,name))return 1;
    return 0;
}
static int choose_new_filename(const char *directory,const char *prefix,const char *extension,char *out,vally_u32 capacity){
    for(vally_u32 value=1;value<10000;++value){
        char digits[5];
        digits[4]=0;
        vally_u32 n=value;
        for(vally_u32 i=0;i<4;++i){digits[3-i]=(char)('0'+n%10);n/=10;}
        vally_u32 at=0;
        while(prefix[at]&&at+1<capacity){out[at]=prefix[at];++at;}
        for(vally_u32 i=0;i<4&&at+1<capacity;++i)out[at++]=digits[i];
        if(at+1<capacity)out[at++]='.';
        for(vally_u32 i=0;extension[i]&&at+1<capacity;++i)out[at++]=extension[i];
        out[at]=0;
        if(!filename_exists(directory,out))return 1;
    }
    return 0;
}
static int save_notepad_file(void){
    if(!notepad_name[0]){
        copy_text(notepad_directory,"DOCUMENTS",sizeof(notepad_directory));
        if(!choose_new_filename(notepad_directory,"NOTE","TXT",notepad_name,sizeof(notepad_name)))return 0;
    }
    return fs_write(notepad_directory,notepad_name,notepad_content,notepad_length)==notepad_length;
}
static const char *prompt_argument(const char *command,const char *verb){
    vally_u32 i=0;
    while(verb[i]){
        char a=command[i],b=verb[i];
        if(a>='a'&&a<='z')a=(char)(a-'a'+'A');
        if(a!=b)return 0;
        ++i;
    }
    return command[i]==' '?command+i+1:command[i]?0:command+i;
}
static int parse_ipv4_text(const char *text,vally_u32 *address){
    if(!text||!address)return 0;
    vally_u32 value=0;
    for(vally_u32 part=0;part<4;++part){
        if(text[0]<'0'||text[0]>'9')return 0;
        vally_u32 octet=0,digits=0;
        while(text[0]>='0'&&text[0]<='9'){
            if(++digits>3)return 0;
            octet=octet*10+(vally_u32)(text[0]-'0');++text;
        }
        if(octet>255)return 0;
        value=(value<<8)|octet;
        if(part<3){if(*text!='.')return 0;++text;}
        else if(*text)return 0;
    }
    *address=value;return 1;
}
static int parse_ping_target(const char *arg,vally_u32 *address,vally_u32 *count){
    static char token[128];
    if(!arg||!address||!count)return 0;
    vally_u32 n=0;
    while(*arg&&*arg!=' '){if(n+1>=sizeof(token))return 0;token[n++]=*arg++;}
    token[n]=0;
    while(*arg==' ')++arg;
    *count=4;
    if(*arg){
        if(arg[0]=='-'&&(arg[1]=='n'||arg[1]=='N')&&arg[2]==' ')arg+=3;
        vally_u32 value=0,digits=0;
        while(*arg>='0'&&*arg<='9'){if(++digits>2)return 0;value=value*10U+(vally_u32)(*arg++-'0');}
        while(*arg==' ')++arg;
        if(!digits||*arg||value<1||value>10)return 0;
        *count=value;
    }
    const char *host=token;
    static const char https[]="https://",http[]="http://";
    const char *schemes[2]={https,http};
    for(vally_u32 s=0;s<2;++s){
        vally_u32 i=0;
        while(schemes[s][i]){
            char a=host[i],b=schemes[s][i];
            if(a>='A'&&a<='Z')a=(char)(a-'A'+'a');
            if(a!=b)break;
            ++i;
        }
        if(!schemes[s][i]){host+=i;break;}
    }
    char hostname[128];n=0;
    while(host[n]&&host[n]!='/'&&host[n]!='?'&&host[n]!='#'&&host[n]!=':'){
        if(n+1>=sizeof(hostname)||(unsigned char)host[n]<33||(unsigned char)host[n]>126)return 0;
        hostname[n]=host[n];++n;
    }
    hostname[n]=0;
    if(!n)return 0;
    if(parse_ipv4_text(hostname,address))return 1;
    return network_dns_resolve(hostname,address);
}
static vally_u32 append_prompt_text(char *out,vally_u32 pos,vally_u32 cap,const char *text){
    while(*text&&pos+1<cap)out[pos++]=*text++;
    out[pos]=0;return pos;
}

static int parse_unsigned_token(const char **cursor,vally_u32 *value){
    const char *p=*cursor;vally_u32 n=0,digits=0;
    while(*p>='0'&&*p<='9'){if(++digits>5)return 0;n=n*10+(vally_u32)(*p-'0');++p;}
    if(!digits||(*p&&*p!=' '))return 0;
    while(*p==' ')++p;*cursor=p;*value=n;return 1;
}
static int parse_ipv4_token(const char **cursor,vally_u32 *address){
    const char *p=*cursor;char token[16];vally_u32 n=0;
    while(*p&&*p!=' '&&n+1<sizeof(token))token[n++]=*p++;
    if(*p&&*p!=' ')return 0;token[n]=0;
    if(!parse_ipv4_text(token,address))return 0;
    while(*p==' ')++p;*cursor=p;return 1;
}

static vally_u32 prompt_strlen(const char *text){vally_u32 n=0;while(text[n])++n;return n;}
static void prompt_history_record(const char *command,const char *result){
    if(!command||!command[0]){prompt_history_cursor=~0U;return;}
    copy_text(prompt_history[prompt_history_next].command,command,sizeof(prompt_history[0].command));
    copy_text(prompt_history[prompt_history_next].result,result,sizeof(prompt_history[0].result));
    prompt_history_next=(prompt_history_next+1)%PROMPT_HISTORY_LIMIT;
    if(prompt_history_count<PROMPT_HISTORY_LIMIT)++prompt_history_count;
    prompt_history_cursor=~0U;
}
static void prompt_history_recall(int direction,char *line,vally_u32 *length,vally_u32 capacity){
    if(!prompt_history_count||!line||!length)return;
    if(direction<0){
        if(prompt_history_cursor==~0U)prompt_history_cursor=prompt_history_count-1;
        else if(prompt_history_cursor) --prompt_history_cursor;
    }else{
        if(prompt_history_cursor==~0U)return;
        if(prompt_history_cursor+1<prompt_history_count)++prompt_history_cursor;
        else{prompt_history_cursor=~0U;line[0]=0;*length=0;return;}
    }
    vally_u32 first=(prompt_history_next+PROMPT_HISTORY_LIMIT-prompt_history_count)%PROMPT_HISTORY_LIMIT;
    vally_u32 index=(first+prompt_history_cursor)%PROMPT_HISTORY_LIMIT;
    copy_text(line,prompt_history[index].command,capacity);*length=prompt_strlen(line);
}
static void execute_prompt_command(const char *command,const char *username,char *directory,char *output,vally_u32 cap){
    output[0]=0;
    const char *arg;
    if(command_equal(command,"HELP"))copy_text(output,"HELP DIR CD TYPE ECHO WRITE DEL COPY MOVE WHOAMI RAM NET DNS UDPSEND UDPRECV TCPSEND LOGTOKEN LOGREPO LOGBRANCH LOGUPLOAD TIME REBOOT SHUTDOWN",cap);
    else if(command_equal(command,"WHOAMI"))copy_text(output,username,cap);
    else if(command_equal(command,"RAM")){
        vally_u32 n=0;copy_text(output,"FREE RAM MB: ",cap);
        while(output[n])++n;append_value(output,n,memory_available_pages()/256);
    }else if(command_equal(command,"DIR")||command_equal(command,"FILES")){
        static vally_fs_entry entries[16];vally_u32 count=fs_list(directory,entries,16),p=0;
        copy_text(output,"FILES: ",cap);while(output[p])++p;
        for(vally_u32 i=0;i<count&&p+2<cap;++i){
            if(i)output[p++]=' ';
            for(vally_u32 j=0;entries[i].name[j]&&p+1<cap;++j)output[p++]=entries[i].name[j];
            if(entries[i].is_directory&&p+1<cap)output[p++]='/';
        }
        output[p]=0;
    }else if((arg=prompt_argument(command,"CD"))!=0){
        if(!arg[0])copy_text(output,directory[0]?directory:"ROOT",cap);
        else if(command_equal(arg,".."))directory[0]=0;
        else{
            static vally_fs_entry entries[16];vally_u32 count=fs_list(directory,entries,16),found=0;
            for(vally_u32 i=0;i<count;++i)if(entries[i].is_directory&&command_equal(entries[i].name,arg)){
                copy_text(directory,entries[i].name,VALLY_FS_NAME_CAPACITY);found=1;break;
            }
            copy_text(output,found?"DIRECTORY CHANGED":"PATH NOT FOUND",cap);
        }
    }else if((arg=prompt_argument(command,"TYPE"))!=0){
        static char data[64];vally_u32 size=fs_read(directory,arg,data,cap-1);
        data[size]=0;copy_text(output,size?data:"EMPTY OR FILE NOT FOUND",cap);
    }else if((arg=prompt_argument(command,"ECHO"))!=0)copy_text(output,arg,cap);
    else if((arg=prompt_argument(command,"WRITE"))!=0){
        char name[VALLY_FS_NAME_CAPACITY];vally_u32 i=0;
        while(arg[i]&&arg[i]!=' '&&i+1<sizeof(name)){name[i]=arg[i];++i;}name[i]=0;
        const char *data=arg[i]==' '?arg+i+1:"";
        vally_u32 size=0;while(data[size]&&size<cap-1)++size;
        copy_text(output,fs_write(directory,name,data,size)==size?"FILE SAVED":"WRITE FAILED",cap);
    }else if((arg=prompt_argument(command,"DEL"))!=0)
        copy_text(output,fs_delete(directory,arg)?"FILE DELETED":"DELETE FAILED",cap);
    else if((arg=prompt_argument(command,"COPY"))!=0||(arg=prompt_argument(command,"MOVE"))!=0){
        int move=prompt_argument(command,"MOVE")!=0;char source[VALLY_FS_NAME_CAPACITY];vally_u32 i=0;
        while(arg[i]&&arg[i]!=' '&&i+1<sizeof(source)){source[i]=arg[i];++i;}source[i]=0;
        const char *destination=arg[i]==' '?arg+i+1:"";
        int ok=move?fs_move(directory,source,destination):fs_copy(directory,source,directory,destination);
        copy_text(output,ok?(move?"FILE MOVED":"FILE COPIED"):"FILE OPERATION FAILED",cap);
    }else if(command_equal(command,"VERIFY")){
        static vally_fs_entry entries[16];static char data[4096];vally_u32 count=fs_list(directory,entries,16);
        vally_u64 hash=14695981039346656037ULL;vally_u32 checked=0;
        for(vally_u32 i=0;i<count;++i){
            if(entries[i].is_directory)continue;
            vally_u32 size=fs_read(directory,entries[i].name,data,sizeof(data));
            if(size!=entries[i].size){copy_text(output,"FILE VERIFY FAILED",cap);return;}
            for(vally_u32 j=0;entries[i].name[j];++j){hash^=(vally_u8)entries[i].name[j];hash*=1099511628211ULL;}
            hash^=0xffU;hash*=1099511628211ULL;
            for(vally_u32 j=0;j<size;++j){hash^=(vally_u8)data[j];hash*=1099511628211ULL;}
            ++checked;
        }
        vally_u32 p=0;copy_text(output,"CHECKSUM NOT CRYPTO: ",cap);while(output[p])++p;
        append_value(output,p,hash);while(output[p])++p;output[p++]=' ';append_value(output,p,checked);
    }else if((arg=prompt_argument(command,"LOGTOKEN"))!=0){
        if(!github_logs_set_token(arg))copy_text(output,"TOKEN INVALID; USE LOGTOKEN OFF TO CLEAR",cap);
        else if(!github_logs_configured()){github_log_due_ms=~0ULL;copy_text(output,github_logs_has_token()?"TOKEN IN RAM; NOW SET LOGREPO OWNER/NAME":"GITHUB LOG UPLOAD DISABLED",cap);}
        else{github_log_due_ms=~0ULL;copy_text(output,"TOKEN IN RAM; PRESS U IN LOGS OR LOGUPLOAD",cap);}
    }else if((arg=prompt_argument(command,"LOGREPO"))!=0){
        if(!github_logs_set_repository(arg))copy_text(output,"REPOSITORY INVALID; USE OWNER/NAME OR OFF",cap);
        else{github_log_due_ms=~0ULL;copy_text(output,github_logs_configured()?"LOG REPOSITORY SET; PRESS U IN LOGS OR LOGUPLOAD":"LOG REPOSITORY CLEARED OR TOKEN MISSING",cap);}
    }else if((arg=prompt_argument(command,"LOGBRANCH"))!=0){
        if(!github_logs_set_branch(arg))copy_text(output,"BRANCH INVALID; USE A NAME OR OFF",cap);
        else copy_text(output,"LOG BRANCH SET (EMPTY OR OFF = DEFAULT BRANCH)",cap);
    }else if(command_equal(command,"LOGUPLOAD")){
        if(!github_logs_configured())copy_text(output,"SET LOGTOKEN AND LOGREPO FIRST",cap);
        else{github_log_due_ms=timer_milliseconds();copy_text(output,"LOG UPLOAD QUEUED",cap);}
    }else if((arg=prompt_argument(command,"PING"))!=0){
        vally_u32 target=0,count=4,replies=0,total_ms=0;
        interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
        if(!parse_ping_target(arg,&target,&count)){
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
            copy_text(output,"USAGE: PING IP OR HOSTNAME [-n 1..10]",cap);
        }else{
            for(vally_u32 i=0;i<count;++i){
                vally_u32 rtt=0;
                if(network_ping(target,&rtt)){++replies;total_ms+=rtt;}
            }
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
            char ip[16];format_ipv4(target,ip);vally_u32 pos=append_prompt_text(output,0,cap,"PING ");
            pos=append_prompt_text(output,pos,cap,ip);pos=append_prompt_text(output,pos,cap,": ");
            pos=append_value(output,pos,replies);if(pos+1<cap)output[pos++]='/';
            pos=append_value(output,pos,count);pos=append_prompt_text(output,pos,cap," REPLIES");
            if(replies){pos=append_prompt_text(output,pos,cap," AVG ");pos=append_value(output,pos,total_ms/replies);append_prompt_text(output,pos,cap," MS");}
        }
    }else if((arg=prompt_argument(command,"TCPSEND"))!=0){
        const char *cursor=arg;vally_u32 destination=0,port=0,received=0;static char response[192];
        if(!parse_ipv4_token(&cursor,&destination)||!parse_unsigned_token(&cursor,&port)||port>65535||!cursor[0])
            copy_text(output,"USAGE: TCPSEND IP PORT MESSAGE",cap);
        else{
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
            int connected=network_tcp_connect(destination,(vally_u16)port,5000);
            int sent=connected?network_tcp_send(cursor,(vally_u32)prompt_strlen(cursor)):0;
            int got=connected&&sent==(int)prompt_strlen(cursor)?network_tcp_receive(response,sizeof(response)-1,&received,3000):-1;
            network_tcp_close();
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
            vally_u32 out=0;
            if(!connected)copy_text(output,"TCP CONNECT FAILED",cap);
            else if(sent!=(int)prompt_strlen(cursor))copy_text(output,"TCP SEND FAILED",cap);
            else{
                out=append_prompt_text(output,out,cap,"TCP SENT ");out=append_value(output,out,(vally_u32)sent);
                out=append_prompt_text(output,out,cap,got>0?" RX ":" RX NONE ");
                for(vally_u32 i=0;got>0&&i<received&&out+1<cap;++i){
                    char ch=response[i];output[out++]=(ch>=32&&ch<127)?ch:'.';
                }
                output[out]=0;
            }
        }
    }else if((arg=prompt_argument(command,"UDPSEND"))!=0){
        const char *cursor=arg;vally_u32 destination=0,port=0;
        if(!parse_ipv4_token(&cursor,&destination)||!parse_unsigned_token(&cursor,&port)||port>65535||!cursor[0])
            copy_text(output,"USAGE: UDPSEND IP PORT MESSAGE",cap);
        else{
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
            int sent=network_udp_send(destination,49152,(vally_u16)port,cursor,(vally_u32)prompt_strlen(cursor));
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
            copy_text(output,sent?"UDP DATAGRAM SENT":"UDP SEND FAILED",cap);
        }
    }else if((arg=prompt_argument(command,"UDPRECV"))!=0){
        const char *cursor=arg;vally_u32 port=0,source=0,length=0;vally_u16 source_port=0;
        static char payload[192];payload[0]=0;
        if(!parse_unsigned_token(&cursor,&port)||port>65535||port==0)copy_text(output,"USAGE: UDPRECV PORT",cap);
        else{
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
            int received=network_udp_receive((vally_u16)port,&source,&source_port,payload,sizeof(payload)-1,&length,15000);
            interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
            if(received>0){
                payload[length]=0;char ip[16];format_ipv4(source,ip);vally_u32 out=append_prompt_text(output,0,cap,"UDP FROM ");
                out=append_prompt_text(output,out,cap,ip);out=append_prompt_text(output,out,cap,":");
                if(out+1<cap)out=append_value(output,out,source_port);
                out=append_prompt_text(output,out,cap," ");
                for(vally_u32 i=0;i<length&&out+1<cap;++i){char ch=payload[i];output[out++]=(ch>=32&&ch<127)?ch:'.';}
                output[out]=0;
            }else copy_text(output,received==0?"UDP RECEIVE TIMEOUT":"UDP RECEIVE FAILED",cap);
        }
    }else if(command_equal(command,"UPDATESTAGE")){
        int status=vus_stage_local();
        copy_text(output,status==VUS_STAGE_OK?"VERIFIED CANDIDATE STAGED - BOOT UNCHANGED":
            status==VUS_STAGE_NO_KEY?"NO TRUSTED UPDATE KEY IN BUILD":
            status==VUS_STAGE_FILES?"UPDATE FILES MISSING OR TOO LARGE":
            status==VUS_STAGE_INVALID?"SIGNATURE OR IMAGE INVALID":
            status==VUS_STAGE_MEMORY?"INSUFFICIENT MEMORY":"UPDATE STORAGE FAILED",cap);
    }else if(command_equal(command,"USBSCAN")){
        if(!usb_ohci_scan())copy_text(output,"OHCI CONTROLLER UNAVAILABLE",cap);
        else{
            vally_u32 pos=append_prompt_text(output,0,cap,"OHCI ROOT DEVICES ");
            (void)append_value(output,pos,usb_ohci_count());
        }
    }else if(command_equal(command,"NET"))copy_text(output,network_configured?"DHCP IPV4 UDP DNS TCP TLS HTTPS BROWSER READY":pcnet_available?"PCNET READY; DHCP UNAVAILABLE":"PCNET UNAVAILABLE",cap);
    else if((arg=prompt_argument(command,"DNS"))!=0){
        vally_u32 address=0;
        interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
        int resolved=network_dns_resolve(arg,&address);
        interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
        if(resolved)format_ipv4(address,output);
        else copy_text(output,network_configured?"DNS LOOKUP FAILED":"NETWORK NOT CONFIGURED",cap);
    }
    else if(command_equal(command,"TIME")){
        vally_system_time t={0};
        if(efi_get_time(&t)){output[0]=(char)('0'+t.hour/10);output[1]=(char)('0'+t.hour%10);output[2]=':';output[3]=(char)('0'+t.minute/10);output[4]=(char)('0'+t.minute%10);output[5]=0;}
        else copy_text(output,"TIME UNAVAILABLE",cap);
    }else if(command_equal(command,"CLEAR")||command_equal(command,"CLS"))output[0]=0;
    else if(command_equal(command,"VER"))copy_text(output,"VALLYOS KERNEL FOUNDATION",cap);
    else if(command_equal(command,"REBOOT"))copy_text(output,"USE REBOOT KEY COMMAND",cap);
    else if(command_equal(command,"SHUTDOWN")||command_equal(command,"OFF"))copy_text(output,"USE SHUTDOWN KEY COMMAND",cap);
    else if(command[0])copy_text(output,"UNKNOWN COMMAND - TYPE HELP",cap);
}
static void draw_prompt_input_text(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 x,vally_u32 y,const char *input,vally_u32 cursor,vally_u32 focused){
    vally_u32 length=prompt_strlen(input),secret_at=~0U;
    const char *secret=prompt_argument(input,"LOGTOKEN");
    char display[160];
    for(vally_u32 i=0;i<length&&i+1<sizeof(display);++i)display[i]=input[i];
    display[length<sizeof(display)?length:sizeof(display)-1]=0;
    if(secret){
        secret_at=(vally_u32)(secret-input);
        for(vally_u32 i=secret_at;i<length&&i<sizeof(display)-1;++i)display[i]='*';
    }
    vally_u32 available=boot->framebuffer.width>x+6?(boot->framebuffer.width-x-6)/6:1;
    vally_u32 start=cursor>available?cursor-available+1:0;
    if(start>length)start=length;
    char row[160];vally_u32 n=0;
    while(start+n<length&&n<available&&n+1<sizeof(row)){row[n]=display[start+n];++n;}row[n]=0;
    framebuffer_draw_text(boot,x,y,1,row,theme->foreground);
    if(cursor>=start&&cursor-start<=available)draw_text_cursor(boot,x+(cursor-start)*6,y,theme->foreground,focused);
}

static void draw_command_prompt(const vally_boot_info *boot,const vally_graphics_theme *theme,
                                const char *input,const char *output){
    (void)output;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,boot->framebuffer.width,26,theme->accent);
    framebuffer_draw_text(boot,10,38,1,"HELP DNS UDP TCP LOGTOKEN LOGREPO LOGUPLOAD",theme->foreground);
    vally_u32 input_y=boot->framebuffer.height>42?boot->framebuffer.height-30:12;
    vally_u32 rows=input_y>58?(input_y-58)/22:1;
    vally_u32 count=prompt_history_count<rows?prompt_history_count:rows;
    vally_u32 first=(prompt_history_next+PROMPT_HISTORY_LIMIT-count)%PROMPT_HISTORY_LIMIT;
    static char row[192];
    for(vally_u32 i=0;i<count;++i){
        vally_prompt_entry *entry=&prompt_history[(first+i)%PROMPT_HISTORY_LIMIT];
        vally_u32 y=58+i*22,n=0;
        copy_text(row,"VALLYOS> ",sizeof(row));while(row[n])++n;
        for(vally_u32 j=0;entry->command[j]&&n+1<sizeof(row);++j)row[n++]=entry->command[j];
        row[n]=0;framebuffer_draw_text(boot,10,y,1,row,theme->accent);
        if(entry->result[0])framebuffer_draw_text(boot,10,y+10,1,entry->result,theme->sunlight);
    }
    framebuffer_draw_text(boot,10,input_y,1,"VALLYOS>",theme->accent);
    draw_prompt_input_text(boot,theme,68,input_y,input,prompt_cursor,1);
    draw_centered_text(boot,boot->framebuffer.height-13,"UP DOWN HISTORY  ENTER RUN  BACKSPACE EDIT  ESC CLOSE",theme->foreground);
}

static void draw_text_cursor(const vally_boot_info *boot,vally_u32 x,vally_u32 y,vally_u32 color,vally_u32 focused){
    if(focused)framebuffer_fill_rect(boot,x,y,1,9,color);
}
/* Use the same wrapping rule for display and scrolling. */
static vally_u32 browser_next_line(const char *text,vally_u32 pos,vally_u32 cols,vally_u32 *end){
    vally_u32 start=pos,last_space=~0U;
    while(text[pos]&&text[pos]!='\n'&&pos-start<cols){
        if(text[pos]==' ')last_space=pos;
        ++pos;
    }
    if(text[pos]&&text[pos]!='\n'&&last_space!=~0U&&last_space>start)pos=last_space;
    *end=pos;
    if(text[pos]=='\n'||text[pos]==' ')++pos;
    return pos;
}
static const char *browser_link_at(const char *text,vally_u32 line,vally_u32 cols,vally_u32 column){
    vally_u32 pos=0,end=0,row=0;
    while(text[pos]&&row<line){pos=browser_next_line(text,pos,cols,&end);++row;}
    if(!text[pos])return 0;
    (void)browser_next_line(text,pos,cols,&end);
    if(column<end-pos){
        const char *link=web_link_at_offset(pos+column);
        if(link)return link;
    }
    for(vally_u32 i=pos;i<end;++i){
        if(text[i]!='[')continue;
        vally_u32 j=i+1,num=0;
        while(j<end&&text[j]>='0'&&text[j]<='9'&&j-i<=2){num=num*10+(vally_u32)(text[j++]-'0');}
        if(j>i+1&&j<end&&text[j]==']'&&num&&column>=i-pos&&column<=j-pos+1)
            return web_link_url(num-1);
    }
    return 0;
}
static void draw_browser(const vally_boot_info *boot,const vally_graphics_theme *theme,const char *address,vally_u32 editing,vally_u32 cursor,vally_u32 scroll,vally_u32 tab_count,vally_u32 active_tab){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 length=0;while(address[length])++length;
    vally_u32 visible=fb->width>30?(fb->width-30)/6:1;if(visible>120)visible=120;
    vally_u32 start=cursor>visible?cursor-visible+1:0;
    if(start>length)start=length;
    framebuffer_clear(boot,theme->background);
    vally_u32 tabs_width=fb->width>34?fb->width-34:1;
    vally_u32 tab_cell=tabs_width/(tab_count+1);if(tab_cell<28)tab_cell=28;
    for(vally_u32 i=0;i<tab_count&&6+i*tab_cell<fb->width-24;++i){
        vally_u32 x=6+i*tab_cell,w=tab_cell>3?tab_cell-3:1;
        framebuffer_fill_rect(boot,x,30,w,16,i==active_tab?theme->accent:theme->mountain);
        char label[6]={'T','A','B',' ','1',0};label[4]=(char)('1'+i);
        framebuffer_draw_text(boot,x+4,34,1,label,i==active_tab?theme->background:theme->foreground);
    }
    vally_u32 plus_x=6+tab_count*tab_cell;
    if(plus_x+22<fb->width){framebuffer_fill_rect(boot,plus_x,30,20,16,theme->mountain);framebuffer_draw_text(boot,plus_x+6,34,1,"+",theme->foreground);}
    framebuffer_fill_rect(boot,6,50,fb->width>12?fb->width-12:fb->width,18,theme->accent);
    char address_row[121];vally_u32 n=0;
    while(start+n<length&&n<visible){address_row[n]=address[start+n];++n;}address_row[n]=0;
    framebuffer_draw_text(boot,12,55,1,address_row,editing?theme->background:theme->foreground);
    if(cursor>=start&&cursor-start<=visible)draw_text_cursor(boot,12+(cursor-start)*6,54,theme->background,editing);
    framebuffer_draw_text(boot,12,74,1,web_worker_busy()?ui_text("LOADING - USE OTHER WINDOWS OR ESC TO CANCEL","CARICAMENTO - ALTRE FINESTRE O ESC PER ANNULLARE"):web_status(),theme->accent);
    const char *text=web_page_text();
    vally_u32 cols=fb->width>24?(fb->width-24)/6:1;if(cols>120)cols=120;
    vally_u32 max_lines=fb->height>112?(fb->height-112)/10:1;
    vally_u32 pos=0,line=0,end=0;
    while(text[pos]&&line<scroll){pos=browser_next_line(text,pos,cols,&end);++line;}
    while(text[pos]&&line<scroll+max_lines){
        char row[121];n=0;vally_u32 next=browser_next_line(text,pos,cols,&end);
        while(pos<end&&n<120)row[n++]=text[pos++];
        pos=next;
        row[n]=0;framebuffer_draw_text(boot,12,94+(line-scroll)*10,1,row,theme->foreground);++line;
    }
    draw_centered_text(boot,fb->height-13,editing?"TYPE URL  LEFT/RIGHT MOVE  ENTER OPEN  TAB PAGE  ESC CLOSE":"TAB URL  LEFT/RIGHT BACK/FORWARD  1-9 LINK  UP/DOWN SCROLL  ESC CLOSE",theme->foreground);
}

static void draw_prompt_input(const vally_boot_info *boot,const vally_graphics_theme *theme,const char *input,vally_u32 cursor,vally_u32 focused){
    vally_u32 width=boot->framebuffer.width>70?boot->framebuffer.width-70:1;
    vally_u32 y=boot->framebuffer.height>42?boot->framebuffer.height-30:12;
    framebuffer_fill_rect(boot,64,y-2,width,10,theme->background);
    draw_prompt_input_text(boot,theme,68,y,input,cursor,focused);
}
static void draw_calendar_editor_line(const vally_boot_info *boot,const vally_graphics_theme *theme,const char *event_text){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 step=fb->height<150?8:fb->height<190?10:13;
    vally_u32 grid_y=fb->height<150?40:fb->height<190?44:56;
    vally_u32 event_y=grid_y+step*6+2;
    framebuffer_fill_rect(boot,0,event_y,fb->width,10,theme->background);
    framebuffer_draw_text(boot,8,event_y,1,ui_text("EVENT:","EVENTO:"),theme->accent);
    framebuffer_draw_text(boot,56,event_y,1,event_text,theme->foreground);
}
static vally_u32 calendar_date_key(vally_u32 year,vally_u32 month,vally_u32 day){
    return year*10000+month*100+day;
}
static vally_u32 calendar_weekday(vally_u32 year,vally_u32 month,vally_u32 day){
    int y=(int)year,m=(int)month;
    if(m<3){--y;m+=12;}
    int k=y%100,j=y/100;
    int z=(int)day+13*(m+1)/5+k+k/4+j/4+5*j;
    return (vally_u32)((z%7+5)%7);
}
static int find_calendar_event(const vally_calendar_event *events,vally_u32 count,vally_u32 key){
    for(vally_u32 i=0;i<count;++i)if(events[i].date_key==key)return (int)i;
    return -1;
}
static void draw_calendar(const vally_boot_info *boot,const vally_graphics_theme *theme,
                          vally_u32 year,vally_u32 month,vally_u32 selected_day,
                          const vally_calendar_event *events,vally_u32 event_count,
                          const char *event_text,vally_u32 editing,vally_u32 status){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static const char *months_en[]={"JANUARY","FEBRUARY","MARCH","APRIL","MAY","JUNE","JULY",
        "AUGUST","SEPTEMBER","OCTOBER","NOVEMBER","DECEMBER"};
    static const char *months_it[]={"GENNAIO","FEBBRAIO","MARZO","APRILE","MAGGIO","GIUGNO","LUGLIO",
        "AGOSTO","SETTEMBRE","OTTOBRE","NOVEMBRE","DICEMBRE"};
    static const char *weekdays_en[]={"M","T","W","T","F","S","S"};
    static const char *weekdays_it[]={"L","M","M","G","V","S","D"};
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,26,theme->accent);

    vally_u32 step=fb->height<150?8:fb->height<190?10:13;
    vally_u32 grid_y=fb->height<150?40:fb->height<190?44:56;
    vally_u32 cell_w=(fb->width-24)/7;if(cell_w>40)cell_w=40;
    vally_u32 grid_x=(fb->width-cell_w*7)/2;
    framebuffer_fill_rect(boot,grid_x,28,38,13,theme->accent);
    framebuffer_fill_rect(boot,fb->width-grid_x-38,28,38,13,theme->accent);
    framebuffer_draw_text(boot,grid_x+3,31,1,ui_text("PREV","PREC"),theme->background);
    framebuffer_draw_text(boot,fb->width-grid_x-35,31,1,ui_text("NEXT","SUCC"),theme->background);
    char heading[32];vally_u32 n=0;
    const char *name=ui_language?months_it[month-1]:months_en[month-1];
    while(name[n]&&n<20){heading[n]=name[n];++n;}
    heading[n++]=' ';n=append_value(heading,n,year);
    draw_centered_text(boot,31,heading,theme->foreground);
    for(vally_u32 col=0;col<7;++col)
        framebuffer_draw_text(boot,grid_x+col*cell_w+3,grid_y-9,1,
                              ui_language?weekdays_it[col]:weekdays_en[col],theme->accent);
    vally_u32 first=calendar_weekday(year,month,1),days=month_days(year,month);
    for(vally_u32 cell=0;cell<42;++cell){
        int day=(int)cell-(int)first+1;
        if(day<1||day>(int)days)continue;
        vally_u32 x=grid_x+(cell%7)*cell_w,y=grid_y+(cell/7)*step;
        if((vally_u32)day==selected_day)framebuffer_fill_rect(boot,x,y,cell_w-1,step-1,theme->accent);
        char number[4];append_value(number,0,(vally_u32)day);
        framebuffer_draw_text(boot,x+3,y,1,number,
            (vally_u32)day==selected_day?theme->background:theme->foreground);
        int event=find_calendar_event(events,event_count,calendar_date_key(year,month,(vally_u32)day));
        if(event>=0)framebuffer_fill_rect(boot,x+cell_w/2,y+step-3,3,2,theme->sunlight);
    }
    vally_u32 event_y=grid_y+step*6+2;
    if(editing){
        framebuffer_draw_text(boot,8,event_y,1,ui_text("EVENT:","EVENTO:"),theme->accent);
        framebuffer_draw_text(boot,56,event_y,1,event_text,theme->foreground);
        draw_centered_text(boot,fb->height-13,ui_text("TYPE EVENT ENTER SAVE ESC CANCEL","SCRIVI EVENTO INVIO SALVA ESC ANNULLA"),theme->foreground);
    }else{
        int selected=find_calendar_event(events,event_count,calendar_date_key(year,month,selected_day));
        framebuffer_draw_text(boot,8,event_y,1,ui_text("EVENT:","EVENTO:"),theme->accent);
        if(selected>=0)framebuffer_draw_text(boot,56,event_y,1,events[selected].title,theme->foreground);
        else framebuffer_draw_text(boot,56,event_y,1,ui_text("NONE - N TO ADD","NESSUNO - N PER AGGIUNGERE"),theme->foreground);
        if(status)draw_centered_text(boot,event_y+10,status==1?ui_text("EVENT SAVED","EVENTO SALVATO"):ui_text("SAVE FAILED","SALVATAGGIO FALLITO"),
                                    status==1?theme->foreground:theme->error);
        draw_centered_text(boot,fb->height-13,ui_text("LEFT RIGHT MONTH UP DOWN DAY ENTER EDIT ESC BACK","SX DX MESE SU GIU GIORNO INVIO MODIFICA ESC INDIETRO"),theme->foreground);
    }
}

static void draw_calculator(const vally_boot_info *boot,const vally_graphics_theme *theme,
                            const char *left,const char *right,vally_u32 operand,
                            vally_u32 operation,const char *result){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static const char *buttons[]={"7","8","9","+","4","5","6","-","1","2","3","*","C","0","=","/"};
    vally_u32 cell_w=(fb->width-32)/4;if(cell_w>64)cell_w=64;
    vally_u32 cell_h=fb->height<150?14:fb->height<190?18:25;
    vally_u32 x0=(fb->width-cell_w*4)/2,grid_y=66;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,x0,28,cell_w*4,31,theme->foreground);
    char display[64];vally_u32 n=0;
    for(vally_u32 i=0;left[i]&&n<18;++i)display[n++]=left[i];
    if(operand&&n<20)display[n++]=' ';
    if(operand&&n<20)display[n++]=buttons[operation==0?3:operation==1?7:operation==2?11:15][0];
    if(operand&&n<20)display[n++]=' ';
    for(vally_u32 i=0;right[i]&&n<28;++i)display[n++]=right[i];
    display[n]=0;
    framebuffer_draw_text(boot,x0+5,34,1,display,theme->background);
    if(result[0]){
        vally_u32 len=0;while(result[len])++len;
        framebuffer_draw_text(boot,x0+cell_w*4-5-(len*6),45,1,result,theme->background);
    }
    for(vally_u32 i=0;i<16;++i){
        vally_u32 col=i%4,row=i/4,x=x0+col*cell_w,y=grid_y+row*cell_h;
        framebuffer_fill_rect(boot,x+1,y+1,cell_w-3,cell_h-2,theme->foreground);
        framebuffer_draw_text(boot,x+cell_w/2-3,y+(cell_h>10?4:1),1,buttons[i],theme->background);
    }
    draw_centered_text(boot,fb->height-13,ui_text("TAB VALUE  CLICK KEYS  ENTER CALCULATE  ESC CLOSE","TAB VALORE  CLICCA TASTI  INVIO CALCOLA  ESC CHIUDI"),theme->foreground);
}
static vally_u64 parse_decimal(const char *text){
    vally_u64 value=0;
    for(vally_u32 i=0;text[i];++i)if(text[i]>='0'&&text[i]<='9')value=value*10+(vally_u32)(text[i]-'0');
    return value;
}
static void draw_media_player(const vally_boot_info *boot,const vally_graphics_theme *theme){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,26,theme->accent);
    draw_centered_text(boot,9,ui_text("Audio Studio","Studio audio"),theme->background);
    int st=audio_state();
    const char *label=media_status==2?ui_text("ACTION FAILED","OPERAZIONE FALLITA"):
        media_status==3?ui_text("SHORT MONO PREVIEW SAVED - LEGACY STORAGE","ANTEPRIMA MONO BREVE SALVATA - VOFS LEGACY"):
        media_status==1?ui_text("RECORDING SAVED","REGISTRAZIONE SALVATA"):
        st==AUDIO_UNAVAILABLE?ui_text("NO SUPPORTED AUDIO DEVICE","NESSUN DISPOSITIVO AUDIO SUPPORTATO"):
        st==AUDIO_RECORDING?ui_text("RECORDING","REGISTRAZIONE"):
        st==AUDIO_PLAYING?ui_text("PLAYING","RIPRODUZIONE"):
        st==AUDIO_READY&&!audio_recorded_peak()?ui_text("NO SIGNAL IN RECORDING","NESSUN SEGNALE REGISTRATO"):
        st==AUDIO_READY?ui_text("RECORDING READY","REGISTRAZIONE PRONTA"):
        st==AUDIO_ERROR?ui_text("AUDIO DEVICE ERROR","ERRORE AUDIO"):ui_text("READY","PRONTO");
    draw_centered_text(boot,34,label,media_status==2||st==AUDIO_ERROR?theme->error:theme->accent);
    draw_centered_text(boot,48,audio_backend(),theme->foreground);
    if(st==AUDIO_RECORDING){
        vally_u32 level=audio_level();if(level>32768)level=32768;
        framebuffer_fill_rect(boot,12,59,fb->width-24,4,theme->mountain);
        framebuffer_fill_rect(boot,12,59,(fb->width-24)*level/32768,4,theme->accent);
    }
    static const char *en[]={"R RECORD","P PLAY FILE","T TEST TONE","X STOP","S SAVE RECORD.WAV"};
    static const char *it[]={"R REGISTRA","P RIPRODUCI","T TONO TEST","X FERMA","S SALVA RECORD.WAV"};
    vally_u32 w=(fb->width-40)/3;
    for(vally_u32 k=0;k<5;++k){
        vally_u32 x=10+(k%3)*(w+10),y=70+(k/3)*22;
        framebuffer_fill_rect(boot,x,y,w,19,theme->accent);
        framebuffer_draw_text(boot,x+4,y+6,1,ui_language?it[k]:en[k],theme->background);
    }
    if(fb->height>140)draw_centered_text(boot,fb->height-12,ui_text("PCM WAV 48 KHZ STEREO 16 BIT","WAV PCM 48 KHZ STEREO 16 BIT"),theme->foreground);
}
static void draw_camera(const vally_boot_info *boot,const vally_graphics_theme *theme){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,25,theme->accent);
    draw_centered_text(boot,9,ui_text("Camera","Fotocamera"),theme->background);
    int mode=camera_state();
    const char *label=camera_status==1?ui_text("PHOTO SAVED","FOTO SALVATA"):
        camera_status==2?ui_text("SAVE FAILED","SALVATAGGIO FALLITO"):
        camera_status==3?ui_text("SMALL BMP SAVED - LEGACY STORAGE","BMP RIDOTTO SALVATO - VOFS LEGACY"):
        mode==CAMERA_TEST?ui_text("TEST PATTERN","IMMAGINE DI PROVA"):
        mode==CAMERA_WAITING?(camera_usb_found?ui_text("USB CAMERA FOUND - STREAM NOT AVAILABLE","CAMERA USB RILEVATA - FLUSSO NON DISPONIBILE"):
            (camera_host_types&(USB_HOST_XHCI|USB_HOST_EHCI|USB_HOST_UHCI))?
            ui_text("USB HOST DRIVER MISSING FOR SOME CONTROLLERS","DRIVER ASSENTE PER ALCUNI CONTROLLER USB"):
            ui_text("NO USB VIDEO DEVICE FOUND","NESSUNA CAMERA USB RILEVATA")):
        mode==CAMERA_LIVE?ui_text("LIVE","ANTEPRIMA"):ui_text("CAMERA OFF","FOTOCAMERA SPENTA");
    draw_centered_text(boot,30,label,theme->accent);
    if(mode==CAMERA_WAITING&&(camera_host_types&USB_HOST_XHCI))
        draw_centered_text(boot,43,camera_xhci.connected?
            ui_text("XHCI PORT DEVICE PRESENT - TRANSFER DRIVER PENDING","DISPOSITIVO SU XHCI - DRIVER TRASFERIMENTI IN SVILUPPO"):
            ui_text("XHCI DETECTED - TRANSFER DRIVER PENDING","XHCI RILEVATO - DRIVER TRASFERIMENTI IN SVILUPPO"),theme->foreground);
    if(mode==CAMERA_WAITING&&camera_usb_found&&camera_video_info.yuy2_frames)
        draw_centered_text(boot,54,ui_text("UVC YUY2 FORMAT FOUND","FORMATO UVC YUY2 RILEVATO"),theme->foreground);
    if(camera_has_frame()&&fb->height>100){
        vally_u32 cols=(fb->width-16)/2,rows=(fb->height-88)/2;
        if(cols>80)cols=80;if(rows>60)rows=60;
        vally_u32 x0=(fb->width-cols*2)/2;
        for(vally_u32 y=0;y<rows;++y)for(vally_u32 x=0;x<cols;++x){
            vally_u32 color=camera_pixel(x*camera_width()/cols,y*camera_height()/rows);
            framebuffer_fill_rect(boot,x0+x*2,43+y*2,2,2,color);
        }
    }
    static const char *en[]={"C CAMERA","T TEST","X STOP","S SAVE BMP"};
    static const char *it[]={"C AVVIA","T PROVA","X FERMA","S SALVA BMP"};
    vally_u32 w=(fb->width-30)/2;
    for(vally_u32 k=0;k<4;++k){
        vally_u32 x=10+(k%2)*(w+10),y=fb->height-40+(k/2)*19;
        framebuffer_fill_rect(boot,x,y,w,17,theme->accent);
        framebuffer_draw_text(boot,x+5,y+5,1,ui_language?it[k]:en[k],theme->background);
    }
}
static void draw_logs(const vally_boot_info *boot,const vally_graphics_theme *theme,
                       vally_u32 file_index,vally_u32 *offset){
    static char data[4096];static vally_u16 starts[512],lengths[512];
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 size=fs_read("",file_index?"PERF.LOG":"SYSTEM.LOG",data,sizeof(data));
    if(size>sizeof(data))size=sizeof(data);
    vally_u32 columns=fb->width>30?(fb->width-24)/6:20;
    if(columns>120)columns=120;if(columns<20)columns=20;
    vally_u32 count=0,pos=0;
    while(pos<size&&count<512){
        vally_u32 begin=pos,n=0;
        while(pos<size&&data[pos]!='\n'&&data[pos]!='\r'&&n<columns){++pos;++n;}
        starts[count]=(vally_u16)begin;lengths[count]=(vally_u16)n;++count;
        while(pos<size&&(data[pos]=='\n'||data[pos]=='\r'))++pos;
    }
    framebuffer_clear(boot,theme->background);
    vally_u32 half=fb->width/2;
    framebuffer_fill_rect(boot,0,0,half,20,file_index?theme->background:theme->accent);
    framebuffer_fill_rect(boot,half,0,fb->width-half,20,file_index?theme->accent:theme->background);
    framebuffer_draw_text(boot,(half-60)/2,6,1,"SYSTEM.LOG",file_index?theme->foreground:theme->background);
    framebuffer_draw_text(boot,half+(fb->width-half-48)/2,6,1,"PERF.LOG",file_index?theme->background:theme->foreground);
    vally_u32 rows=fb->height>70?(fb->height-64)/12:1;
    vally_u32 max_offset=count>rows?count-rows:0;
    if(*offset==~0U)*offset=max_offset;
    if(*offset>max_offset)*offset=max_offset;
    for(vally_u32 row=0;row<rows&&*offset+row<count;++row){
        char line[128];vally_u32 len=lengths[*offset+row];
        if(len>sizeof(line)-1)len=sizeof(line)-1;
        for(vally_u32 i=0;i<len;++i)line[i]=data[starts[*offset+row]+i];
        line[len]=0;framebuffer_draw_text(boot,10,30+row*12,1,line,theme->foreground);
    }
    if(github_upload_status)draw_centered_text(boot,fb->height-25,
        github_upload_status==1?ui_text("LOGS UPLOADED TO GITHUB","LOG INVIATI A GITHUB"):
        github_upload_status==2?ui_text("GITHUB UPLOAD FAILED","INVIO GITHUB NON RIUSCITO"):
        github_upload_status==4?ui_text("UPLOADING TO GITHUB","INVIO A GITHUB IN CORSO"):
                               ui_text("SET LOGTOKEN AND LOGREPO IN PROMPT","IMPOSTA LOGTOKEN E LOGREPO NEL PROMPT"),
        github_upload_status==1||github_upload_status==4?theme->accent:theme->error);
    draw_centered_text(boot,fb->height-13,ui_text("LEFT RIGHT FILE UP DOWN SCROLL U UPLOAD ESC BACK","SX DX FILE SU GIU SCORRI U INVIA ESC INDIETRO"),theme->foreground);
}
static void draw_update_center(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 channel){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static const char *names[2][3]={{"Stable","Beta","Insider"},{"Stabile","Beta","Insider"}};
    static const char *branches[3]={"main","beta","deve"};
    vally_u32 state=update_client_state(),remote=update_client_remote_version();
    /* Text on the card must stay readable whatever the theme: pick by the card colour's brightness. */
    vally_u32 mountain=theme->mountain,brightness=(((mountain>>16)&255)*30+((mountain>>8)&255)*59+(mountain&255)*11)/100;
    vally_u32 card_text=brightness<140?theme->background:theme->foreground;
    char line[96];vally_u32 n;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,32,theme->accent);
    draw_centered_text(boot,12,ui_text("VALLYOS UPDATE CENTER","CENTRO AGGIORNAMENTI VALLYOS"),theme->background);
    framebuffer_draw_text(boot,20,45,1,ui_text("UPDATE CHANNEL  (LEFT / RIGHT)","CANALE  (SINISTRA / DESTRA)"),theme->accent);
    framebuffer_draw_text_aa(boot,20,62,1,names[ui_language?1:0][channel%3],theme->foreground);
    framebuffer_draw_text(boot,150,64,1,ui_text("BRANCH ","RAMO "),theme->foreground);
    framebuffer_draw_text(boot,198,64,1,branches[channel%3],theme->accent);
    line[0]=0;n=0;{const char *l=ui_text("THIS SYSTEM: BUILD ","QUESTO SISTEMA: BUILD ");while(*l)line[n++]=*l++;}
    n=append_value(line,n,update_client_local_version());
    {const char *l=vus_boot_slot()>=0?ui_text("  (INSTALLED UPDATE)","  (AGGIORNAMENTO INSTALLATO)"):ui_text("  (BOOT MEDIA)","  (SUPPORTO DI AVVIO)");while(*l)line[n++]=*l++;}
    line[n]=0;framebuffer_draw_text(boot,20,88,1,line,theme->foreground);
    vally_u32 card_x=20,card_y=108,card_w=fb->width>40?fb->width-40:1;
    framebuffer_fill_rect(boot,card_x,card_y,card_w,76,theme->mountain);
    const char *head,*detail;vally_u32 head_color=theme->foreground;
    if(state==UPDATE_CHECKING){head=ui_text("CHECKING FOR UPDATES...","RICERCA AGGIORNAMENTI...");detail=ui_text("Contacting GitHub over HTTPS.","Connessione a GitHub via HTTPS.");}
    else if(state==UPDATE_UP_TO_DATE){head=ui_text("VALLYOS IS UP TO DATE","VALLYOS E AGGIORNATO");detail=ui_text("No newer update on this channel.","Nessun aggiornamento piu recente su questo canale.");head_color=theme->accent;}
    else if(state==UPDATE_AVAILABLE){
        n=0;{const char *l=ui_text("NEW UPDATE: BUILD ","NUOVO AGGIORNAMENTO: BUILD ");while(*l)line[n++]=*l++;}
        n=append_value(line,n,remote);line[n++]=' ';line[n++]='(';n=append_value(line,n,(update_client_remote_size()+1023)/1024);line[n++]=' ';line[n++]='K';line[n++]='B';line[n++]=')';line[n]=0;
        head=line;head_color=theme->accent;detail=ui_text("Only the update is downloaded, not the whole ISO.","Si scarica solo l'aggiornamento, non tutta la ISO.");
    }else if(state==UPDATE_DOWNLOADING){head=ui_text("DOWNLOADING UPDATE...","DOWNLOAD AGGIORNAMENTO...");detail=ui_text("It is checked against the official signature.","Viene verificato con la firma ufficiale.");}
    else if(state==UPDATE_READY_RESTART){
        n=0;{const char *l=ui_text("READY: BUILD ","PRONTO: BUILD ");while(*l)line[n++]=*l++;}
        n=append_value(line,n,remote);{const char *l=ui_text(" WILL START AFTER RESTART"," PARTE AL RIAVVIO");while(*l)line[n++]=*l++;}line[n]=0;
        head=line;head_color=theme->accent;detail=ui_text("Save your work first. Files and settings are kept.","Salva il lavoro prima. File e impostazioni restano.");
    }else if(state==UPDATE_ERROR){head=ui_text("UPDATE NOT POSSIBLE","AGGIORNAMENTO NON POSSIBILE");detail=vus_key_available()?update_client_message():ui_text("Owner: add the VUS_SIGNING_KEY secret on GitHub, then build a new ISO.","Proprietario: aggiungi il secret VUS_SIGNING_KEY su GitHub e rifai la ISO.");head_color=theme->error;}
    else{head=ui_text("PRESS ENTER TO CHECK FOR UPDATES","PREMI INVIO PER CERCARE AGGIORNAMENTI");detail=ui_text("Updates are signed and verified before use.","Gli aggiornamenti sono firmati e verificati.");}
    framebuffer_draw_text(boot,card_x+12,card_y+14,1,head,head_color==theme->foreground?card_text:head_color);
    framebuffer_draw_text(boot,card_x+12,card_y+34,1,detail,card_text);
    framebuffer_draw_text(boot,card_x+12,card_y+54,1,
        ui_text("If a new version does not start, VallyOS returns to the old one.",
                "Se la nuova versione non parte, VallyOS torna alla vecchia."),card_text);
    framebuffer_draw_text(boot,20,196,1,ui_text("STATUS","STATO"),theme->accent);
    framebuffer_draw_text(boot,92,196,1,update_client_message()[0]?update_client_message():ui_text("READY","PRONTO"),theme->foreground);
    vally_u32 by=fb->height>64?fb->height-58:8;
    const char *action=state==UPDATE_AVAILABLE?ui_text("ENTER: DOWNLOAD UPDATE","INVIO: SCARICA AGGIORNAMENTO"):
                       state==UPDATE_READY_RESTART?ui_text("ENTER: RESTART AND INSTALL","INVIO: RIAVVIA E INSTALLA"):
                       state==UPDATE_CHECKING||state==UPDATE_DOWNLOADING?ui_text("PLEASE WAIT   ESC: CANCEL","ATTENDI   ESC: ANNULLA"):
                       ui_text("ENTER: CHECK FOR UPDATES","INVIO: CERCA AGGIORNAMENTI");
    framebuffer_fill_rect(boot,20,by,card_w,26,theme->accent);
    draw_centered_text(boot,by+9,action,theme->background);
    draw_centered_text(boot,fb->height-22,ui_text("I: FULL ISO RELEASES   ESC: BACK","I: RELEASE ISO COMPLETE   ESC: INDIETRO"),theme->foreground);
}
static int is_window_app(vally_u32 page){
    return page==1||page==2||page==5||page==6||page==7||page==9||page==10||page==12||page==13||page==14||page==15||page==16||page==17||page==20||page==21||page==22||page==23||page==24||page==25;
}
static void remember_window_geometry(vally_u32 page){
    if(page>=26)return;
    saved_window_valid[page]=1;saved_window_x[page]=app_window_x;saved_window_y[page]=app_window_y;
    saved_window_width[page]=app_window_width;saved_window_height[page]=app_window_height;
    saved_window_maximized[page]=app_window_maximized;
    saved_restore_x[page]=restore_window_x;saved_restore_y[page]=restore_window_y;
    saved_restore_width[page]=restore_window_width;saved_restore_height[page]=restore_window_height;
}
static void restore_window_state(vally_u32 page){
    if(page>=26)return;
    app_window_maximized=saved_window_maximized[page];
    restore_window_x=saved_restore_x[page];restore_window_y=saved_restore_y[page];
    restore_window_width=saved_restore_width[page];restore_window_height=saved_restore_height[page];
}
static void open_window_geometry(vally_u32 page,const vally_boot_info *boot){
    if(!is_window_app(page))return;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 width=480,height=320;
    vally_u32 work_height=fb->height>VALLY_TOPBAR_HEIGHT+VALLY_TASKBAR_HEIGHT?fb->height-VALLY_TOPBAR_HEIGHT-VALLY_TASKBAR_HEIGHT:1;
    if(saved_window_valid[page]){
        app_window_x=saved_window_x[page];app_window_y=saved_window_y[page];
        app_window_width=saved_window_width[page];app_window_height=saved_window_height[page];
    }else{
        switch(page){
            case 2:width=500;height=330;break;
            case 6:width=430;height=260;break;
            case 7:width=560;height=360;break;
            case 9:width=560;height=400;break;
            case 10:width=430;height=280;break;
            case 12:width=430;height=250;break;
            case 13:width=620;height=400;break;
            case 15:width=450;height=340;break;
            case 16:width=360;height=300;break;
            case 17:width=600;height=400;break;
            case 22:width=600;height=400;break;
            case 23:width=640;height=440;break;
            case 24:width=430;height=330;break;
            case 25:width=520;height=300;break;
        }
        app_window_width=width<fb->width?width:fb->width;
        app_window_height=height<work_height?height:work_height;
        app_window_x=(fb->width-app_window_width)/2;
        app_window_y=VALLY_TOPBAR_HEIGHT+(work_height-app_window_height)/2;
    }
    if(app_window_x+app_window_width>fb->width)app_window_x=fb->width-app_window_width;
    if(app_window_y<VALLY_TOPBAR_HEIGHT)app_window_y=VALLY_TOPBAR_HEIGHT;
    if(app_window_y+app_window_height>VALLY_TOPBAR_HEIGHT+work_height)
        app_window_y=VALLY_TOPBAR_HEIGHT+work_height-app_window_height;
    restore_window_state(page);
}
static int snap_window_to_edge(const vally_framebuffer_info *fb,vally_u32 mouse_x,vally_u32 mouse_y,
                               vally_u32 *x,vally_u32 *y,vally_u32 *width,vally_u32 *height,
                               vally_u32 *maximized){
    vally_u32 work_height=fb->height>VALLY_TOPBAR_HEIGHT+VALLY_TASKBAR_HEIGHT?fb->height-VALLY_TOPBAR_HEIGHT-VALLY_TASKBAR_HEIGHT:1;
    vally_u32 half_width=fb->width/2,half_height=work_height/2;
    int left=mouse_x<=12,right=mouse_x+12>=fb->width;
    int top=mouse_y<=12,bottom=mouse_y+12>=VALLY_TOPBAR_HEIGHT+work_height;
    if(!left&&!right&&!top&&!bottom)return 0;
    if(left||right){
        *x=left?0:half_width;*width=left?half_width:fb->width-half_width;
        if(top||bottom){*y=top?VALLY_TOPBAR_HEIGHT:VALLY_TOPBAR_HEIGHT+half_height;*height=top?half_height:work_height-half_height;}
        else{*y=VALLY_TOPBAR_HEIGHT;*height=work_height;}
        *maximized=0;
    }else return 0;
    return 1;
}

static void activate_minimized_window(vally_u32 index,vally_u32 *page){
    if(index>=minimized_count)return;
    vally_u32 restored_page=minimized_pages[index],x=minimized_x[index],y=minimized_y[index];
    vally_u32 width=minimized_width[index],height=minimized_height[index];
    remove_minimized_window(index);
    if(is_window_app(*page)){
        remember_window_geometry(*page);
        minimize_window(*page,app_window_x,app_window_y,app_window_width,app_window_height);
    }
    *page=restored_page;app_window_x=x;app_window_y=y;app_window_width=width;app_window_height=height;
    restore_window_state(*page);
}
static void prepare_window_view(const vally_boot_info *boot){
    app_window_view.magic=boot->magic;
    app_window_view.version=boot->version;
    app_window_view.structure_size=boot->structure_size;
    app_window_view.framebuffer.base_address=boot->framebuffer.base_address;
    app_window_view.framebuffer.buffer_size=boot->framebuffer.buffer_size;
    app_window_view.framebuffer.width=boot->framebuffer.width;
    app_window_view.framebuffer.height=boot->framebuffer.height;
    app_window_view.framebuffer.pixels_per_scanline=boot->framebuffer.pixels_per_scanline;
    app_window_view.framebuffer.pixel_format=boot->framebuffer.pixel_format;
    app_window_view.memory_map.buffer=boot->memory_map.buffer;
    app_window_view.memory_map.size=boot->memory_map.size;
    app_window_view.memory_map.descriptor_size=boot->memory_map.descriptor_size;
    app_window_view.memory_map.descriptor_version=boot->memory_map.descriptor_version;
    app_window_view.memory_map.reserved=boot->memory_map.reserved;
    app_window_view.theme_index=boot->theme_index;
    app_window_view.tpm2_interface_available=boot->tpm2_interface_available;
    vally_framebuffer_info *fb=&app_window_view.framebuffer;
    vally_u64 offset=(vally_u64)(app_window_y+25)*fb->pixels_per_scanline+app_window_x+3;
    vally_u64 bytes=offset*sizeof(vally_u32);
    fb->base_address+=bytes;
    fb->buffer_size=fb->buffer_size>bytes?fb->buffer_size-bytes:0;
    fb->width=app_window_width>6?app_window_width-6:1;
    fb->height=app_window_height>28?app_window_height-28:1;
}
static void draw_window_chrome(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 page){
    static const char *titles[2][26]={
        {"","Appearance","System Information","","","About VallyOS","Settings","Task Manager","","Documents","Date and Time","","Network","Command Prompt","Audio Studio","Calendar","Calculator","Notepad","","","User Accounts","Change Password","System Logs","Web Browser","Camera","Updates"},
        {"","Aspetto","Informazioni di sistema","","","Info VallyOS","Impostazioni","Gestione attività","","Documenti","Data e ora","","Rete","Terminale","Studio audio","Calendario","Calcolatrice","Blocco note","","","Account utenti","Cambia password","Registri di sistema","Browser web","Fotocamera","Aggiornamenti"}};
    fill_round_rect(boot,app_window_x+2,app_window_y+2,app_window_width-4,22,6,theme->mountain);
    framebuffer_fill_rect(boot,app_window_x+7,app_window_y+6,13,13,theme->background);
    if(page==settings_child_page&&page!=1){
        framebuffer_draw_line(boot,app_window_x+10,app_window_y+12,app_window_x+17,app_window_y+12,theme->accent);
        framebuffer_draw_line(boot,app_window_x+10,app_window_y+12,app_window_x+14,app_window_y+8,theme->accent);
        framebuffer_draw_line(boot,app_window_x+10,app_window_y+12,app_window_x+14,app_window_y+16,theme->accent);
    }else{
        framebuffer_draw_line(boot,app_window_x+10,app_window_y+9,app_window_x+13,app_window_y+16,theme->accent);
        framebuffer_draw_line(boot,app_window_x+13,app_window_y+16,app_window_x+17,app_window_y+9,theme->accent);
    }
    if(page<26){
        const char *title=titles[ui_language?1:0][page];vally_u32 title_len=0;
        while(title[title_len])++title_len;
        if(title_len>(app_window_width>100?(app_window_width-100)/12:0))title_len=0;
        if(title_len)framebuffer_draw_text_aa(boot,app_window_x+27,app_window_y+5,1,title,theme->background);
    }
    vally_u32 minx=app_window_x+app_window_width-63;
    vally_u32 mx=app_window_x+app_window_width-43,cx=app_window_x+app_window_width-23;
    framebuffer_fill_rect(boot,minx,app_window_y+4,18,18,theme->background);
    framebuffer_draw_line(boot,minx+5,app_window_y+14,minx+13,app_window_y+14,theme->foreground);
    framebuffer_fill_rect(boot,mx,app_window_y+4,18,18,theme->background);
    framebuffer_draw_line(boot,mx+5,app_window_y+9,mx+13,app_window_y+9,theme->foreground);
    framebuffer_draw_line(boot,mx+5,app_window_y+9,mx+5,app_window_y+17,theme->foreground);
    framebuffer_draw_line(boot,mx+13,app_window_y+9,mx+13,app_window_y+17,theme->foreground);
    framebuffer_draw_line(boot,mx+5,app_window_y+17,mx+13,app_window_y+17,theme->foreground);
    framebuffer_fill_rect(boot,cx,app_window_y+4,18,18,theme->error);
    framebuffer_draw_line(boot,cx+5,app_window_y+9,cx+13,app_window_y+17,theme->background);
    framebuffer_draw_line(boot,cx+13,app_window_y+9,cx+5,app_window_y+17,theme->background);
    vally_u32 gx=app_window_x+app_window_width-13,gy=app_window_y+app_window_height-13;
    framebuffer_draw_line(boot,(int)gx,(int)(gy+7),(int)(gx+7),(int)gy,theme->accent);
    framebuffer_draw_line(boot,(int)gx,(int)(gy+11),(int)(gx+11),(int)gy,theme->accent);
}
static void draw_window_frame(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 page){
    fill_round_rect(boot,app_window_x+4,app_window_y+5,app_window_width,app_window_height,9,0x00070b12);
    fill_round_rect(boot,app_window_x,app_window_y,app_window_width,app_window_height,9,theme->accent);
    fill_round_rect(boot,app_window_x+1,app_window_y+1,app_window_width-2,app_window_height-2,8,theme->background);
    framebuffer_draw_line(boot,app_window_x+10,app_window_y+app_window_height-2,
                          app_window_x+app_window_width-11,app_window_y+app_window_height-2,theme->sunlight);
    draw_window_chrome(boot,theme,page);
}
static const char *window_short_name(vally_u32 page){
    switch(page){
        case 1:return "Theme";case 2:return "PC";case 5:return "About";
        case 6:return "Settings";case 7:return "Tasks";case 9:return "Files";
        case 10:return "Clock";case 12:return "Network";case 13:return "Terminal";
        case 14:return "Audio";case 15:return "Calendar";case 16:return "Calc";case 17:return "Notepad";case 20:return "Users";case 21:return "Password";case 22:return "Logs";case 23:return "Browser";case 24:return "Camera";case 25:return "Updates";default:return "App";
    }
}
static void minimize_window(vally_u32 page,vally_u32 x,vally_u32 y,vally_u32 width,vally_u32 height){
    for(vally_u32 i=0;i<minimized_count;++i)if(minimized_pages[i]==page){
        minimized_x[i]=x;minimized_y[i]=y;minimized_width[i]=width;minimized_height[i]=height;return;
    }
    if(minimized_count==MINIMIZED_WINDOW_LIMIT){
        for(vally_u32 i=1;i<minimized_count;++i){
            minimized_pages[i-1]=minimized_pages[i];minimized_x[i-1]=minimized_x[i];
            minimized_y[i-1]=minimized_y[i];minimized_width[i-1]=minimized_width[i];
            minimized_height[i-1]=minimized_height[i];
        }
        --minimized_count;
    }
    vally_u32 i=minimized_count++;
    minimized_pages[i]=page;minimized_x[i]=x;minimized_y[i]=y;
    minimized_width[i]=width;minimized_height[i]=height;
}
static void remove_minimized_window(vally_u32 index){
    if(index>=minimized_count)return;
    for(vally_u32 i=index+1;i<minimized_count;++i){
        minimized_pages[i-1]=minimized_pages[i];minimized_x[i-1]=minimized_x[i];
        minimized_y[i-1]=minimized_y[i];minimized_width[i-1]=minimized_width[i];
        minimized_height[i-1]=minimized_height[i];
    }
    --minimized_count;
}
static int visible_window_index(vally_u32 page){
    for(vally_u32 i=0;i<visible_count;++i)if(visible_pages[i]==page)return (int)i;
    return -1;
}
static void visible_store(vally_u32 page,vally_u32 x,vally_u32 y,vally_u32 width,vally_u32 height){
    if(!is_window_app(page)||visible_window_index(page)>=0||visible_count>=VISIBLE_WINDOW_LIMIT)return;
    vally_u32 i=visible_count++;
    visible_pages[i]=page;visible_x[i]=x;visible_y[i]=y;visible_width[i]=width;visible_height[i]=height;
    saved_window_valid[page]=1;saved_window_x[page]=x;saved_window_y[page]=y;
    saved_window_width[page]=width;saved_window_height[page]=height;
}
static void visible_remove(vally_u32 index){
    if(index>=visible_count)return;
    for(vally_u32 i=index+1;i<visible_count;++i){
        visible_pages[i-1]=visible_pages[i];visible_x[i-1]=visible_x[i];visible_y[i-1]=visible_y[i];
        visible_width[i-1]=visible_width[i];visible_height[i-1]=visible_height[i];
    }
    --visible_count;
}
static void visible_swap_active(vally_u32 index,vally_u32 *page,vally_u32 *x,vally_u32 *y,vally_u32 *width,vally_u32 *height){
    if(index>=visible_count)return;
    vally_u32 target_page=visible_pages[index],target_x=visible_x[index],target_y=visible_y[index];
    vally_u32 target_width=visible_width[index],target_height=visible_height[index];
    vally_u32 old_page=*page,old_x=*x,old_y=*y,old_width=*width,old_height=*height;
    if(is_window_app(old_page))remember_window_geometry(old_page);
    visible_remove(index);
    if(is_window_app(old_page))visible_store(old_page,old_x,old_y,old_width,old_height);
    *page=target_page;*x=target_x;*y=target_y;*width=target_width;*height=target_height;
    restore_window_state(*page);
}
static void visible_promote(vally_u32 index,vally_u32 *page,vally_u32 *x,vally_u32 *y,vally_u32 *width,vally_u32 *height){
    if(index>=visible_count)return;
    *page=visible_pages[index];*x=visible_x[index];*y=visible_y[index];
    *width=visible_width[index];*height=visible_height[index];visible_remove(index);
    restore_window_state(*page);
}
static int find_minimized_window(vally_u32 page){
    for(vally_u32 i=0;i<minimized_count;++i)if(minimized_pages[i]==page)return (int)i;
    return -1;
}

static vally_u32 taskbar_icon_kind(vally_u32 app){
    return app==9?1:app==17?0:app==23?5:app==6?2:app==15?3:app==16?4:app==14?6:8;
}
static vally_u32 taskbar_pin_slot(vally_u32 slot){
    vally_u32 seen=0;
    for(vally_u32 i=0;i<7;++i)if(taskbar_pin_mask&(1U<<i)){
        if(seen++==slot)return i;
    }
    return 7;
}
static vally_u32 taskbar_pin_count(void){
    vally_u32 count=0;for(vally_u32 i=0;i<7&&count<7;++i)if(taskbar_pin_mask&(1U<<i))++count;return count;
}
static int taskbar_save_pins(void){
    char value=(char)taskbar_pin_mask;
    return fs_write("","TASKBAR.CFG",&value,1)==1;
}
static int taskbar_is_pinned(vally_u32 app){
    for(vally_u32 slot=0;slot<taskbar_pin_count();++slot)
        if(taskbar_app_pages[taskbar_pin_slot(slot)]==app)return 1;
    return 0;
}
static int activate_taskbar_window(vally_u32 mouse_x,vally_u32 screen_width,const vally_boot_info *boot,vally_u32 *page,vally_u32 *x,vally_u32 *y,vally_u32 *width,vally_u32 *height){
    vally_u32 slot_x=60;
    for(vally_u32 slot=0;slot<taskbar_pin_count();++slot,slot_x+=36){
        if(mouse_x>=slot_x&&mouse_x<slot_x+32){
            vally_u32 index=taskbar_pin_slot(slot);
            focus_application(taskbar_app_pages[index],page,boot);
            *x=app_window_x;*y=app_window_y;*width=app_window_width;*height=app_window_height;
            return 1;
        }
    }
    vally_u32 tab_x=60+taskbar_pin_count()*36+16;
    if(is_window_app(*page)&&!taskbar_is_pinned(*page)){if(mouse_x>=tab_x&&mouse_x<tab_x+36)return 1;tab_x+=40;}
    for(vally_u32 i=0;i<visible_count;++i){
        vally_u32 app=visible_pages[i];
        if(app==*page||taskbar_is_pinned(app))continue;
        if(tab_x+36>=screen_width-92)break;
        if(mouse_x>=tab_x&&mouse_x<tab_x+36){visible_swap_active(i,page,x,y,width,height);return 1;}
        tab_x+=40;
    }
    for(vally_u32 i=0;i<minimized_count;++i){
        vally_u32 app=minimized_pages[i];
        if(app==*page||taskbar_is_pinned(app))continue;
        if(tab_x+36>=screen_width-92)break;
        if(mouse_x>=tab_x&&mouse_x<tab_x+36){activate_minimized_window(i,page);return 1;}
        tab_x+=40;
    }
    return 0;
}
static vally_u32 taskbar_page_at(vally_u32 mouse_x,vally_u32 page,vally_u32 screen_width){
    vally_u32 x=60;
    for(vally_u32 slot=0;slot<taskbar_pin_count();++slot,x+=36)
        if(mouse_x>=x&&mouse_x<x+32)return taskbar_app_pages[taskbar_pin_slot(slot)];
    x=60+taskbar_pin_count()*36+16;
    if(is_window_app(page)&&!taskbar_is_pinned(page)){if(mouse_x>=x&&mouse_x<x+36)return page;x+=40;}
    for(vally_u32 i=0;i<visible_count;++i){
        vally_u32 app=visible_pages[i];
        if(app==page||taskbar_is_pinned(app))continue;
        if(x+36>=screen_width-92)break;
        if(mouse_x>=x&&mouse_x<x+36)return app;
        x+=40;
    }
    for(vally_u32 i=0;i<minimized_count;++i){
        vally_u32 app=minimized_pages[i];
        if(app==page||taskbar_is_pinned(app))continue;
        if(x+36>=screen_width-92)break;
        if(mouse_x>=x&&mouse_x<x+36)return app;
        x+=40;
    }
    return 0;
}
static void draw_taskbar(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 page){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 y=fb->height-VALLY_TASKBAR_HEIGHT;
    fill_round_rect(boot,8,y+2,fb->width-16,38,16,0x00070b12);
    fill_round_rect(boot,5,y,fb->width-10,40,16,theme->mountain);
    framebuffer_draw_line(boot,20,y+1,fb->width-21,y+1,theme->accent);
    fill_round_rect(boot,12,y+4,40,32,8,theme->accent);
    framebuffer_fill_rect(boot,20,y+10,7,7,theme->background);
    framebuffer_fill_rect(boot,31,y+10,7,7,theme->background);
    framebuffer_fill_rect(boot,20,y+21,7,7,theme->background);
    framebuffer_fill_rect(boot,31,y+21,7,7,theme->background);

    vally_u32 pin_count=taskbar_pin_count(),pin_x=60;
    for(vally_u32 slot=0;slot<pin_count;++slot,pin_x+=36){
        vally_u32 app=taskbar_app_pages[taskbar_pin_slot(slot)];
        int active=page==app,open=active;
        int hovered=mouse_state.x>=pin_x&&mouse_state.x<pin_x+32&&mouse_state.y>=y+4&&mouse_state.y<y+36;
        if(hovered&&!active)fill_round_rect(boot,pin_x-2,y+2,36,36,8,theme->accent);
        for(vally_u32 i=0;i<visible_count&&!open;++i)if(visible_pages[i]==app)open=1;
        for(vally_u32 i=0;i<minimized_count&&!open;++i)if(minimized_pages[i]==app)open=1;
        draw_start_icon_large(boot,theme,pin_x,y+4,taskbar_icon_kind(app),active);
        if(active)framebuffer_fill_rect(boot,pin_x+7,y+36,18,2,theme->sunlight);
        else if(open)framebuffer_fill_circle(boot,(int)(pin_x+16),(int)(y+37),2,theme->sunlight);
    }
    framebuffer_draw_line(boot,(int)pin_x+5,(int)y+7,(int)pin_x+5,(int)y+33,theme->accent);
    vally_system_time now={0};
    char clock[6]={'-','-',':','-','-',0};
    if(efi_get_time(&now)){
        clock[0]=(char)('0'+now.hour/10);clock[1]=(char)('0'+now.hour%10);
        clock[3]=(char)('0'+now.minute/10);clock[4]=(char)('0'+now.minute%10);
        char date[6]={(char)('0'+now.day/10),(char)('0'+now.day%10),'.',
                      (char)('0'+now.month/10),(char)('0'+now.month%10),0};
        framebuffer_draw_text_aa(boot,fb->width-110,y+23,1,date,theme->foreground);
    }
    framebuffer_draw_text_aa(boot,fb->width-170,y+5,2,clock,theme->sunlight);
    framebuffer_draw_text_aa(boot,fb->width-48,y+7,1,ui_text("Network","Rete"),
                          network_configured?theme->sunlight:theme->error);
    framebuffer_draw_text_aa(boot,fb->width-42,y+21,1,ui_language?"IT":"EN",theme->sunlight);

    vally_u32 next_x=pin_x+16;
    if(is_window_app(page)&&!taskbar_is_pinned(page)){
        int hovered=mouse_state.x>=next_x&&mouse_state.x<next_x+32&&mouse_state.y>=y+4&&mouse_state.y<y+36;
        if(hovered)fill_round_rect(boot,next_x-2,y+2,36,36,8,theme->accent);
        draw_start_icon_large(boot,theme,next_x,y+4,taskbar_icon_kind(page),1);
        framebuffer_fill_rect(boot,next_x+7,y+36,18,2,theme->sunlight);
        next_x+=40;
    }
    for(vally_u32 i=0;i<visible_count;++i){
        vally_u32 app=visible_pages[i];
        if(app==page||taskbar_is_pinned(app))continue;
        if(next_x+36>=fb->width-92)break;
        int hovered=mouse_state.x>=next_x&&mouse_state.x<next_x+32&&mouse_state.y>=y+4&&mouse_state.y<y+36;
        if(hovered)fill_round_rect(boot,next_x-2,y+2,36,36,8,theme->accent);
        draw_start_icon_large(boot,theme,next_x,y+4,taskbar_icon_kind(app),0);
        framebuffer_fill_circle(boot,(int)(next_x+16),(int)(y+37),2,theme->sunlight);
        next_x+=40;
    }
    for(vally_u32 i=0;i<minimized_count;++i){
        vally_u32 app=minimized_pages[i];
        if(app==page||taskbar_is_pinned(app))continue;
        if(next_x+36>=fb->width-92)break;
        draw_start_icon_large(boot,theme,next_x,y+4,taskbar_icon_kind(app),0);
        framebuffer_fill_circle(boot,(int)(next_x+16),(int)(y+37),2,theme->sunlight);
        next_x+=40;
    }
}
static void draw_startup_splash(const vally_boot_info *boot,const vally_graphics_theme *theme,const char *status,vally_u32 progress){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,4,theme->accent);
    framebuffer_draw_circle(boot,(int)(fb->width/2),(int)(fb->height/2-35),18,theme->accent);
    framebuffer_draw_line(boot,(int)(fb->width/2-12),(int)(fb->height/2-29),(int)(fb->width/2-2),(int)(fb->height/2-42),theme->sunlight);
    framebuffer_draw_line(boot,(int)(fb->width/2-2),(int)(fb->height/2-42),(int)(fb->width/2+11),(int)(fb->height/2-27),theme->sunlight);
    draw_centered_text(boot,fb->height/2-8,"VALLYOS",theme->foreground);
    draw_centered_text(boot,fb->height/2+18,status,theme->foreground);
    vally_u32 width=fb->width/2,x=(fb->width-width)/2,y=fb->height/2+36;
    framebuffer_fill_rect(boot,x,y,width,4,theme->foreground);
    framebuffer_fill_rect(boot,x+1,y+1,(width-2)*progress/100,2,theme->accent);
    draw_centered_text(boot,fb->height-30,"BUILT IN THE PRINCIPALITY OF EISVERNA",theme->foreground);
}

static int desktop_hit_test(const vally_framebuffer_info *fb,vally_u32 x,vally_u32 y){
    if(fb->height<=VALLY_TASKBAR_HEIGHT)return -1;
    vally_desktop_grid grid=vally_ui_desktop_grid(fb->width,VALLY_UI_SCALE_DEFAULT);
    return vally_ui_desktop_hit(&grid,fb->width,fb->height-VALLY_TASKBAR_HEIGHT,x,y);
}
static vally_u32 ui_mix_color(vally_u32 a,vally_u32 b,vally_u32 amount){
    vally_u32 r=(((a>>16)&255)*(1000-amount)+((b>>16)&255)*amount)/1000;
    vally_u32 g=(((a>>8)&255)*(1000-amount)+((b>>8)&255)*amount)/1000;
    vally_u32 bl=((a&255)*(1000-amount)+(b&255)*amount)/1000;
    return (r<<16)|(g<<8)|bl;
}
static void fill_round_rect(const vally_boot_info *boot,vally_u32 x,vally_u32 y,
                            vally_u32 width,vally_u32 height,vally_u32 radius,vally_u32 color){
    if(!width||!height)return;
    if(radius>height/2)radius=height/2;
    if(radius>width/2)radius=width/2;
    framebuffer_fill_rect(boot,x+radius,y,width-2*radius,height,color);
    framebuffer_fill_rect(boot,x,y+radius,width,height-2*radius,color);
    if(radius){
        framebuffer_fill_circle(boot,(int)(x+radius),(int)(y+radius),(int)radius,color);
        framebuffer_fill_circle(boot,(int)(x+width-radius-1),(int)(y+radius),(int)radius,color);
        framebuffer_fill_circle(boot,(int)(x+radius),(int)(y+height-radius-1),(int)radius,color);
        framebuffer_fill_circle(boot,(int)(x+width-radius-1),(int)(y+height-radius-1),(int)radius,color);
    }
}
static void draw_start_icon(const vally_boot_info *boot,const vally_graphics_theme *theme,
                            vally_u32 x,vally_u32 y,vally_u32 kind,int selected){
    vally_u32 plate=selected?theme->accent:theme->mountain;
    vally_u32 ink=selected?theme->foreground:theme->sunlight;
    fill_round_rect(boot,x,y,20,20,5,plate);
    if(kind==0){
        fill_round_rect(boot,x+5,y+3,10,14,2,ink);
        for(vally_u32 r=0;r<3;++r)framebuffer_draw_line(boot,x+7,y+7+r*3,x+13,y+7+r*3,plate);
    }else if(kind==1){
        framebuffer_fill_rect(boot,x+3,y+7,14,10,ink);
        framebuffer_fill_rect(boot,x+4,y+5,7,3,ink);
        framebuffer_draw_line(boot,x+3,y+8,x+17,y+8,plate);
    }else if(kind==2){
        framebuffer_draw_circle(boot,x+10,y+10,5,ink);
        framebuffer_fill_circle(boot,x+10,y+10,2,ink);
        for(vally_u32 a=0;a<8;++a){
            int dx=(a==0||a==4)?1:0,dy=(a==2||a==6)?1:0;
            if(a==1||a==7)dx=1;if(a==3||a==5)dx=-1;
            if(a==1||a==3)dy=-1;if(a==5||a==7)dy=1;
            framebuffer_draw_line(boot,x+10+dx*6,y+10+dy*6,x+10+dx*8,y+10+dy*8,ink);
        }
    }else if(kind==3){
        fill_round_rect(boot,x+3,y+4,14,13,2,ink);
        framebuffer_fill_rect(boot,x+3,y+7,14,2,plate);
        framebuffer_draw_line(boot,x+7,y+2,x+7,y+6,ink);
        framebuffer_draw_line(boot,x+13,y+2,x+13,y+6,ink);
        framebuffer_fill_rect(boot,x+6,y+11,2,2,plate);
        framebuffer_fill_rect(boot,x+11,y+11,2,2,plate);
    }else if(kind==4){
        fill_round_rect(boot,x+4,y+2,12,16,2,ink);
        framebuffer_fill_rect(boot,x+6,y+4,8,3,plate);
        for(vally_u32 yy=0;yy<3;++yy)for(vally_u32 xx=0;xx<2;++xx)
            framebuffer_fill_rect(boot,x+6+xx*5,y+9+yy*3,2,2,plate);
    }else if(kind==5){
        framebuffer_draw_circle(boot,x+10,y+10,7,ink);
        framebuffer_draw_line(boot,x+3,y+10,x+17,y+10,ink);
        framebuffer_draw_line(boot,x+10,y+3,x+10,y+17,ink);
        framebuffer_draw_line(boot,x+6,y+4,x+6,y+16,ink);
        framebuffer_draw_line(boot,x+14,y+4,x+14,y+16,ink);
    }else if(kind==6){
        framebuffer_draw_line(boot,x+7,y+4,x+15,y+10,ink);
        framebuffer_draw_line(boot,x+15,y+10,x+7,y+16,ink);
        framebuffer_draw_line(boot,x+7,y+16,x+7,y+4,ink);
    }else if(kind==7){
        framebuffer_draw_circle(boot,x+10,y+11,6,ink);
        framebuffer_fill_rect(boot,x+9,y+2,3,9,plate);
        framebuffer_draw_line(boot,x+10,y+3,x+10,y+10,ink);
    }else if(kind==8){
        for(vally_u32 yy=0;yy<2;++yy)for(vally_u32 xx=0;xx<2;++xx)
            fill_round_rect(boot,x+5+xx*6,y+5+yy*6,4,4,1,ink);
    }else{
        fill_round_rect(boot,x+3,y+6,14,10,2,ink);
        framebuffer_fill_circle(boot,x+10,y+11,3,plate);
        framebuffer_draw_line(boot,x+6,y+6,x+8,y+4,ink);
        framebuffer_draw_line(boot,x+8,y+4,x+13,y+4,ink);
    }
}
static void draw_start_icon_large(const vally_boot_info *boot,const vally_graphics_theme *theme,
                                   vally_u32 x,vally_u32 y,vally_u32 kind,int selected){
    vally_u32 plate=selected?theme->background:theme->accent;
    vally_u32 ink=selected?theme->accent:theme->background;
    fill_round_rect(boot,x,y,32,32,7,plate);
    if(kind==0){
        fill_round_rect(boot,x+8,y+5,16,22,3,ink);
        for(vally_u32 r=0;r<3;++r)framebuffer_draw_line(boot,x+11,y+12+r*5,x+21,y+12+r*5,plate);
    }else if(kind==1){
        fill_round_rect(boot,x+5,y+12,22,15,3,ink);
        fill_round_rect(boot,x+7,y+8,12,6,2,ink);
        framebuffer_draw_line(boot,x+7,y+16,x+25,y+16,plate);
    }else if(kind==2){
        framebuffer_draw_circle(boot,x+16,y+16,8,ink);
        framebuffer_fill_circle(boot,x+16,y+16,3,ink);
        for(vally_u32 a=0;a<8;++a){
            int dx=(a==0||a==4)?1:0,dy=(a==2||a==6)?1:0;
            if(a==1||a==7)dx=1;if(a==3||a==5)dx=-1;
            if(a==1||a==3)dy=-1;if(a==5||a==7)dy=1;
            framebuffer_draw_line(boot,x+16+dx*9,y+16+dy*9,x+16+dx*12,y+16+dy*12,ink);
        }
    }else if(kind==3){
        fill_round_rect(boot,x+6,y+7,20,20,3,ink);
        framebuffer_fill_rect(boot,x+6,y+12,20,3,plate);
        framebuffer_draw_line(boot,x+12,y+4,x+12,y+10,ink);
        framebuffer_draw_line(boot,x+21,y+4,x+21,y+10,ink);
        framebuffer_fill_rect(boot,x+10,y+19,3,3,plate);
        framebuffer_fill_rect(boot,x+18,y+19,3,3,plate);
    }else if(kind==4){
        fill_round_rect(boot,x+8,y+4,16,24,3,ink);
        framebuffer_fill_rect(boot,x+11,y+7,10,5,plate);
        for(vally_u32 yy=0;yy<3;++yy)for(vally_u32 xx=0;xx<2;++xx)
            framebuffer_fill_rect(boot,x+11+xx*7,y+16+yy*4,3,3,plate);
    }else if(kind==5){
        framebuffer_draw_circle(boot,x+16,y+16,11,ink);
        framebuffer_draw_line(boot,x+5,y+16,x+27,y+16,ink);
        framebuffer_draw_line(boot,x+16,y+5,x+16,y+27,ink);
        framebuffer_draw_line(boot,x+10,y+6,x+10,y+26,ink);
        framebuffer_draw_line(boot,x+22,y+6,x+22,y+26,ink);
    }else if(kind==6){
        framebuffer_draw_line(boot,x+11,y+7,x+25,y+16,ink);
        framebuffer_draw_line(boot,x+25,y+16,x+11,y+25,ink);
        framebuffer_draw_line(boot,x+11,y+25,x+11,y+7,ink);
    }else if(kind==7){
        framebuffer_draw_circle(boot,x+16,y+17,9,ink);
        framebuffer_fill_rect(boot,x+14,y+3,4,13,plate);
        framebuffer_draw_line(boot,x+16,y+4,x+16,y+15,ink);
    }else if(kind==8){
        for(vally_u32 yy=0;yy<2;++yy)for(vally_u32 xx=0;xx<2;++xx)
            fill_round_rect(boot,x+8+xx*9,y+8+yy*9,6,6,1,ink);
    }else{
        fill_round_rect(boot,x+5,y+11,22,15,3,ink);
        framebuffer_fill_circle(boot,x+16,y+18,5,plate);
        framebuffer_draw_line(boot,x+11,y+11,x+14,y+8,ink);
        framebuffer_draw_line(boot,x+14,y+8,x+22,y+8,ink);
    }
}
static unsigned short wallpaper_cache[2][VALLY_WALLPAPER_WIDTH*VALLY_WALLPAPER_HEIGHT];
static vally_u32 wallpaper_cache_ready;
static unsigned char wallpaper_hex_nibble(char c){
    if(c>='0'&&c<='9')return (unsigned char)(c-'0');
    if(c>='A'&&c<='F')return (unsigned char)(c-'A'+10);
    if(c>='a'&&c<='f')return (unsigned char)(c-'a'+10);
    return 0;
}
static void wallpaper_decode(void){
    if(wallpaper_cache_ready)return;
    const char *encoded[2]={vally_wallpaper_rgb565_hex,vally_wallpaper_palace_rgb565_hex};
    for(vally_u32 image=0;image<2;++image){
        for(vally_u32 i=0;i<VALLY_WALLPAPER_WIDTH*VALLY_WALLPAPER_HEIGHT;++i){
            const char *p=encoded[image]+i*4;
            wallpaper_cache[image][i]=(unsigned short)((wallpaper_hex_nibble(p[0])<<12)|
                (wallpaper_hex_nibble(p[1])<<8)|(wallpaper_hex_nibble(p[2])<<4)|wallpaper_hex_nibble(p[3]));
        }
    }
    wallpaper_cache_ready=1;
}
static void draw_wallpaper(const vally_boot_info *boot,const vally_graphics_theme *theme){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    if(fb->height<300||fb->width<500){framebuffer_clear(boot,theme->background);return;}
    wallpaper_decode();
    const unsigned short *image=wallpaper_cache[wallpaper_index?1:0];
    vally_u32 image_w=VALLY_WALLPAPER_WIDTH,image_h=VALLY_WALLPAPER_HEIGHT;
    vally_u32 draw_w=fb->width,draw_h=fb->height>VALLY_TASKBAR_HEIGHT?fb->height-VALLY_TASKBAR_HEIGHT:fb->height;
    for(vally_u32 y=0;y<draw_h;++y){
        vally_u64 fy=draw_h>1?(vally_u64)y*(image_h-1)*256/(draw_h-1):0;
        vally_u32 sy=(vally_u32)(fy>>8),sy1=sy+1<image_h?sy+1:sy,wy=(vally_u32)(fy&255);
        for(vally_u32 x=0;x<draw_w;++x){
            vally_u64 fx=draw_w>1?(vally_u64)x*(image_w-1)*256/(draw_w-1):0;
            vally_u32 sx=(vally_u32)(fx>>8),sx1=sx+1<image_w?sx+1:sx,wx=(vally_u32)(fx&255);
            unsigned short p00=image[sy*image_w+sx],p10=image[sy*image_w+sx1];
            unsigned short p01=image[sy1*image_w+sx],p11=image[sy1*image_w+sx1];
            vally_u32 r00=((p00>>11)&31)*255/31,r10=((p10>>11)&31)*255/31;
            vally_u32 r01=((p01>>11)&31)*255/31,r11=((p11>>11)&31)*255/31;
            vally_u32 g00=((p00>>5)&63)*255/63,g10=((p10>>5)&63)*255/63;
            vally_u32 g01=((p01>>5)&63)*255/63,g11=((p11>>5)&63)*255/63;
            vally_u32 b00=(p00&31)*255/31,b10=(p10&31)*255/31;
            vally_u32 b01=(p01&31)*255/31,b11=(p11&31)*255/31;
            vally_u32 top_r=(r00*(256-wx)+r10*wx)>>8,bot_r=(r01*(256-wx)+r11*wx)>>8;
            vally_u32 top_g=(g00*(256-wx)+g10*wx)>>8,bot_g=(g01*(256-wx)+g11*wx)>>8;
            vally_u32 top_b=(b00*(256-wx)+b10*wx)>>8,bot_b=(b01*(256-wx)+b11*wx)>>8;
            vally_u32 red=(top_r*(256-wy)+bot_r*wy)>>8;
            vally_u32 green=(top_g*(256-wy)+bot_g*wy)>>8;
            vally_u32 blue=(top_b*(256-wy)+bot_b*wy)>>8;
            framebuffer_put_pixel(boot,x,y,(red<<16)|(green<<8)|blue);
        }
    }
}
static void draw_desktop(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 selected_menu,const char *username){
    cursor_drawn=0;
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static vally_fs_entry entries[16];
    vally_u32 count=fs_list("DESKTOP",entries,16);
    vally_desktop_grid grid=vally_ui_desktop_grid(fb->width,VALLY_UI_SCALE_DEFAULT);
    vally_u32 columns=grid.columns;
    draw_wallpaper(boot,theme);
    framebuffer_fill_rect(boot,0,0,fb->width,42,VALLY_ROYAL_NAVY);
    framebuffer_fill_rect(boot,0,40,fb->width,2,theme->accent);
    framebuffer_draw_line(boot,12,9,35,9,theme->sunlight);
    framebuffer_draw_line(boot,12,9,12,32,theme->sunlight);
    framebuffer_draw_line(boot,35,9,35,32,theme->sunlight);
    framebuffer_draw_line(boot,12,32,35,32,theme->sunlight);
    framebuffer_draw_text(boot,19,17,1,"V",theme->sunlight);
    framebuffer_draw_text_aa(boot,44,12,1,"VALLYOS",theme->background);
    if(fb->width>500)
        draw_limited(boot,142,18,fb->width-430,"PRINCIPATO DI EISVERNA",theme->foreground);
    const char *account=(username&&username[0])?username:ui_text("Guest","Ospite");
    draw_limited(boot,fb->width-174,10,118,ui_text("USER","UTENTE"),theme->sunlight);
    draw_limited(boot,fb->width-174,24,118,account,theme->background);
    draw_start_icon(boot,theme,fb->width-42,10,2,0);
    static const char *shell_labels[4]={"Questo PC","Documenti","Download","Cestino"};
    vally_u32 total=count+4;
    for(vally_u32 item=0;item<total;++item){
        vally_u32 x=grid.left+(item%columns)*grid.cell_width,y=grid.top+(item/columns)*grid.cell_height;
        if(y+72>=fb->height-VALLY_TASKBAR_HEIGHT)break;
        int active=item==selected_menu;
        vally_u32 ix=x+21,iy=y+2;
        if(active){
            fill_round_rect(boot,x+2,y,72,70,8,ui_mix_color(theme->mountain,theme->background,280));
            framebuffer_draw_line(boot,x+19,y+1,x+57,y+1,theme->sunlight);
        }
        if(item<4){
            if(item==0)draw_start_icon_large(boot,theme,ix,iy,8,active);
            else if(item==1||item==2)draw_start_icon_large(boot,theme,ix,iy,1,active);
            else draw_start_icon_large(boot,theme,ix,iy,4,active);
            draw_limited(boot,x+1,y+37,74,shell_labels[item],active?theme->sunlight:theme->foreground);
        }else{
            vally_u32 entry=item-4;
            draw_start_icon_large(boot,theme,ix,iy,entries[entry].is_directory?1:0,active);
            char label[17];vally_u32 n=0;
            while(n<16&&entries[entry].name[n]){label[n]=entries[entry].name[n];++n;}label[n]=0;
            draw_limited(boot,x+1,y+37,74,label,active?theme->sunlight:theme->foreground);
        }
    }
    draw_taskbar(boot,theme,0);
    draw_mouse_cursor(boot,theme);
}
static void draw_start_menu(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 selected,const char *username){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    static const char *en[]={"Notepad","File Explorer","Settings","Calendar","Calculator","Web Browser","Media Player"};
    static const char *it[]={"Blocco note","Esplora file","Impostazioni","Calendario","Calcolatrice","Browser web","Lettore multimediale"};
    vally_u32 wide=fb->height>=400;
    vally_u32 panel_w=wide?(fb->width>344?320:fb->width>32?fb->width-24:fb->width):(fb->width>228?204:fb->width>32?fb->width-24:fb->width),panel_h=wide?286:164;
    vally_u32 item_count=wide?9:start_menu_page?4:6;
    vally_u32 menu_x=12,menu_y=fb->height-VALLY_TASKBAR_HEIGHT-panel_h;
    fill_round_rect(boot,menu_x+4,menu_y+5,panel_w,panel_h,12,0x00070b12);
    fill_round_rect(boot,menu_x,menu_y,panel_w,panel_h,12,theme->accent);
    fill_round_rect(boot,menu_x+1,menu_y+1,panel_w-2,panel_h-2,11,theme->mountain);
    fill_round_rect(boot,menu_x+3,menu_y+3,panel_w-6,panel_h-6,10,theme->background);
    fill_round_rect(boot,menu_x+4,menu_y+4,panel_w-8,26,8,theme->foreground);
    const char *heading=ui_text("Favourite apps","App preferite");
    framebuffer_draw_text_aa(boot,menu_x+16,menu_y+6,1,heading,theme->background);
    framebuffer_draw_text(boot,menu_x+panel_w-31,menu_y+10,1,"...",theme->sunlight);
    framebuffer_fill_rect(boot,menu_x+12,menu_y+30,panel_w-24,1,theme->accent);
    vally_u32 row_top=menu_y+(wide?64:32),row_step=wide?23:20;
    for(vally_u32 i=0;i<item_count;++i){
        vally_u32 row_y=row_top+i*row_step,app_index=wide?(i==7?9:i==8?7:i):
            start_menu_page?(i<2?i+5:i==2?9:7):(i<5?i:8);
        const char *label=app_index<7?(ui_language?it[app_index]:en[app_index]):
                          app_index==7?(wide?ui_text("Power / Lock","Blocca / arresto"):ui_text("Back","Indietro")):
                          app_index==8?ui_text("More apps","Altre app"):app_index==9?ui_text("Camera","Fotocamera"):"";
        if(i==selected)fill_round_rect(boot,menu_x+10,row_y,panel_w-20,row_step-1,5,theme->accent);
        vally_u32 icon_x=menu_x+17,icon_y=row_y+(row_step-20)/2;
        draw_start_icon(boot,theme,icon_x,icon_y,app_index,i==selected);
        if(wide)framebuffer_draw_text_aa(boot,menu_x+48,row_y+(row_step-14)/2,1,label,
                     i==selected?theme->background:theme->foreground);
        else draw_limited(boot,menu_x+44,row_y+(row_step-14)/2,panel_w-54,label,
                     i==selected?theme->background:theme->foreground);
    }
    if(wide){
        fill_round_rect(boot,menu_x+12,menu_y+36,panel_w-24,22,8,theme->mountain);
        framebuffer_draw_circle(boot,(int)(menu_x+27),(int)(menu_y+47),6,theme->sunlight);
        framebuffer_draw_text(boot,menu_x+43,menu_y+39,1,ui_text("ACCOUNT","ACCOUNT"),theme->background);
        draw_limited(boot,menu_x+101,menu_y+39,panel_w-117,username,theme->background);
    }
}
static vally_u32 explorer_rows(vally_u32 height);
static vally_u32 explorer_first(vally_u32 selected,vally_u32 height);
static void draw_documents(const vally_boot_info *boot,const vally_graphics_theme *theme,
                            const char *directory,const char *draft,vally_u32 editing,vally_u32 status,vally_u32 selected){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_fs_entry entries[32];
    vally_u32 count=fs_list(directory,entries,32),rows=explorer_rows(fb->height),first=explorer_first(selected,fb->height);
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,fb->width,26,theme->accent);
    draw_centered_text(boot,9,directory[0]?directory:ui_text("This PC","Questo PC"),theme->background);
    if(directory[0])framebuffer_draw_text(boot,7,9,1,"<",theme->background);
    draw_centered_text(boot,38,fs_is_disk_backed()?ui_text("VALLYOS FILES","FILE VALLYOS"):ui_text("RAM ONLY","SOLO RAM"),theme->accent);
    for(vally_u32 row=0;row<rows&&first+row<count;++row){
        vally_u32 i=first+row,y=58+row*12;
        if(i==selected)framebuffer_fill_rect(boot,18,y-1,fb->width-36,11,theme->accent);
        char line[48];vally_u32 n=0;
        line[n++]=entries[i].is_directory?'>':' ';
        for(vally_u32 j=0;entries[i].name[j]&&n<25;++j)line[n++]=entries[i].name[j];
        line[n++]=' ';n=append_value(line,n,entries[i].size);line[n++]='B';line[n]=0;
        framebuffer_draw_text(boot,22,y,1,line,i==selected?theme->background:theme->foreground);
    }
    if(editing){
        draw_centered_text(boot,fb->height-34,editing==1?ui_text("NEW NOTE","NUOVA NOTA"):
            editing==2?ui_text("NEW FOLDER","NUOVA CARTELLA"):ui_text("RENAME","RINOMINA"),theme->accent);
        framebuffer_draw_text(boot,20,fb->height-23,1,draft,theme->foreground);
    }else{
        const char *message=status==1?ui_text("DONE","OPERAZIONE COMPLETATA"):
            status==2?ui_text("OPERATION FAILED","OPERAZIONE FALLITA"):
            status==4?ui_text("NO ASSOCIATED APPLICATION","NESSUNA APPLICAZIONE ASSOCIATA"):
            status==5?ui_text("TEXT FILE TOO LARGE","FILE DI TESTO TROPPO GRANDE"):
            status==6?ui_text("APPLICATION OR SAVE FAILED","AVVIO O SALVATAGGIO FALLITO"):0;
        if(message&&fb->height>=120)draw_centered_text(boot,fb->height-34,message,status==1?theme->accent:theme->error);
        if(clipboard_mode&&fb->height>=150)draw_centered_text(boot,fb->height-46,ui_text("CLIPBOARD READY","APPUNTI PRONTI"),theme->accent);
    }
    draw_centered_text(boot,fb->height-13,ui_text("ENTER OPEN  CTRL C/X/V  T TRASH  RIGHT CLICK MENU",
        "INVIO APRI  CTRL C/X/V  T CESTINO  TASTO DESTRO MENU"),theme->foreground);
}

static void draw_notepad(const vally_boot_info *boot,const vally_graphics_theme *theme,
                         const char *name,const char *content,vally_u32 length,vally_u32 cursor,vally_u32 status){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    framebuffer_clear(boot,theme->background);
    framebuffer_draw_text(boot,10,8,1,name[0]?name:"UNTITLED.TXT",theme->accent);
    vally_u32 columns=(fb->width-20)/6;if(columns>120)columns=120;
    vally_u32 max_lines=fb->height>38?(fb->height-38)/9:0,line_no=0,index=0;
    char line[121];
    while(index<length&&line_no<max_lines){
        vally_u32 n=0;
        while(index<length&&content[index]!='\n'&&n<columns)line[n++]=content[index++];
        if(index<length&&content[index]=='\n')++index;
        line[n]=0;
        framebuffer_draw_text(boot,10,22+line_no*9,1,line,theme->foreground);
        ++line_no;
    }
    vally_u32 caret_line=0,caret_col=0;
    for(vally_u32 i=0;i<cursor&&i<length;++i){
        if(content[i]=='\n'||caret_col>=columns){++caret_line;caret_col=0;if(content[i]=='\n')continue;}
        ++caret_col;
    }
    if(caret_col>=columns){++caret_line;caret_col=0;}
    if(caret_line<max_lines)draw_text_cursor(boot,10+caret_col*6,22+caret_line*9,theme->foreground,1);
    const char *status_text=status==3?ui_text("EDITOR PROCESS UNAVAILABLE","PROCESSO EDITOR NON DISPONIBILE"):status==2?ui_text("SAVE FAILED","SALVATAGGIO FALLITO"):
                             status==1?ui_text("SAVED  F2 SAVE  ESC CLOSE","SALVATO  F2 SALVA  ESC CHIUDI"):
                                       ui_text("UNSAVED  F2 SAVE  ESC CLOSE","NON SALVATO  F2 SALVA  ESC CHIUDI");
    draw_centered_text(boot,fb->height-13,status_text,status>=2?theme->error:status?theme->foreground:theme->sunlight);
}

static void draw_file_context(const vally_boot_info *boot,const vally_graphics_theme *theme,vally_u32 selected){
    static const char *en[]={"OPEN","COPY","CUT","PASTE","RENAME","TRASH / ERASE","RESTORE","PREVIOUS VERSION"};
    static const char *it[]={"APRI","COPIA","TAGLIA","INCOLLA","RINOMINA","CESTINO / ELIMINA","RIPRISTINA","VERSIONE PRECEDENTE"};
    framebuffer_fill_rect(boot,14,28,174,84,theme->foreground);
    framebuffer_fill_rect(boot,15,29,172,82,theme->background);
    for(vally_u32 i=0;i<8;++i){
        vally_u32 y=30+i*10;
        if(i==selected)framebuffer_fill_rect(boot,17,y,168,10,theme->accent);
        framebuffer_draw_text(boot,21,y+1,1,ui_language?it[i]:en[i],
                              i==selected?theme->background:theme->foreground);
    }
}

static void draw_about(const vally_boot_info *boot, const vally_graphics_theme *theme) {
    framebuffer_clear(boot, theme->background);
    draw_centered_text(boot,boot->framebuffer.height/2-32,ui_text("ABOUT VALLYOS","INFO VALLYOS"),theme->accent);
    draw_centered_text(boot, boot->framebuffer.height / 2 - 12,
                       "EXPERIMENTAL X86 64 OPERATING SYSTEM", theme->foreground);
    draw_centered_text(boot, boot->framebuffer.height / 2 + 4,
                       ui_text("BUILT IN THE PRINCIPALITY OF EISVERNA","COSTRUITO NEL PRINCIPATO DI EISVERNA"),theme->foreground);
    draw_centered_text(boot, boot->framebuffer.height / 2 + 28, "ESC BACK", theme->foreground);
}

static vally_u32 append_value(char *text,vally_u32 pos,vally_u64 value);

static void draw_information(const vally_boot_info *boot, const vally_graphics_theme *theme,
                             vally_u32 theme_index, vally_u64 free_pages,
                             vally_u32 tpm2_available, vally_u64 uptime_seconds) {
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 top=fb->height>136?(fb->height-136)/2:0,n;
    (void)theme_index;
    vally_u64 total_pages=memory_total_pages();
    vally_u64 used_pages=total_pages>free_pages?total_pages-free_pages:0;
    char line[48];
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,fb->width/4,top+18,fb->width/2,3,theme->accent);
    
    draw_centered_text(boot,top+28,"CPU X86 64",theme->foreground);

    line[0]=0;n=0;const char *label=ui_text("RAM TOTAL ","RAM TOTALE ");
    while(*label)line[n++]=*label++;
    n=append_value(line,n,total_pages/256);line[n++]=' ';line[n++]='M';line[n++]='B';line[n]=0;
    draw_centered_text(boot,top+40,line,theme->foreground);

    line[0]=0;n=0;label=ui_text("RAM FREE ","RAM LIBERA ");
    while(*label)line[n++]=*label++;
    n=append_value(line,n,free_pages/256);line[n++]=' ';line[n++]='M';line[n++]='B';line[n]=0;
    draw_centered_text(boot,top+52,line,theme->foreground);

    line[0]=0;n=0;label=ui_text("KERNEL ALLOC ","RAM KERNEL ");
    while(*label)line[n++]=*label++;
    n=append_value(line,n,used_pages/256);line[n++]=' ';line[n++]='M';line[n++]='B';line[n]=0;
    draw_centered_text(boot,top+64,line,theme->foreground);

    draw_centered_text(boot,top+76,tpm2_available?"TPM2 UEFI INTERFACE":"TPM2 NOT DETECTED",theme->foreground);
    line[0]=0;n=0;label=ui_text("GPU GOP MODE ","VIDEO GOP ");
    while(*label)line[n++]=*label++;
    n=append_value(line,n,fb->width);line[n++]='X';n=append_value(line,n,fb->height);line[n]=0;
    draw_centered_text(boot,top+88,line,theme->foreground);
    draw_centered_text(boot,top+100,ui_text("DISK/NETWORK DRIVERS NOT READY","DRIVER DISCO/RETE NON PRONTI"),theme->foreground);
    draw_centered_text(boot,top+112,ui_text("GPU LOAD NOT AVAILABLE","CARICO GPU NON DISPONIBILE"),theme->foreground);

    line[0]=0;n=0;label=ui_text("UPTIME ","TEMPO ATTIVO ");
    while(*label)line[n++]=*label++;
    n=append_value(line,n,uptime_seconds);line[n++]=' ';line[n++]='S';line[n]=0;
    draw_centered_text(boot,top+124,line,theme->foreground);
}

static vally_u32 append_value(char *text,vally_u32 pos,vally_u64 value){
    char digits[20];vally_u32 count=0;do{digits[count++]=(char)('0'+value%10);value/=10;}while(value);
    while(count)text[pos++]=digits[--count];text[pos]='\0';return pos;
}
static const char *cpu_model_name(void){
    static char model[49];
    static vally_u32 ready;
    if(ready)return model;
    vally_u32 a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000U),"c"(0));
    if(a>=0x80000004U){
        for(vally_u32 leaf=0;leaf<3;++leaf){
            __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000002U+leaf),"c"(0));
            vally_u32 words[4]={a,b,c,d};
            for(vally_u32 word=0;word<4;++word)
                for(vally_u32 byte=0;byte<4;++byte)
                    model[leaf*16+word*4+byte]=(char)(words[word]>>(byte*8));
        }
        model[48]=0;
        for(vally_u32 i=0;i<48;++i)if(model[i]>='a'&&model[i]<='z')model[i]=(char)(model[i]-'a'+'A');
    }else{
        const char *fallback="CPU MODEL UNAVAILABLE";vally_u32 i=0;
        while(fallback[i]){model[i]=fallback[i];++i;}model[i]=0;
    }
    ready=1;
    return model;
}
static vally_u32 cpu_logical_processors(void){
    vally_u32 a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
    (void)c;(void)d;
    vally_u32 count=(b>>16)&0xff;
    return count?count:1;
}
static const char *task_window_name(vally_u32 page){
    switch(page){
        case 1:return ui_text("Appearance","Aspetto");
        case 2:return ui_text("System information","Informazioni sistema");
        case 5:return ui_text("About VallyOS","Informazioni VallyOS");
        case 6:return ui_text("Settings","Impostazioni");
        case 9:return ui_text("Documents","Documenti");
        case 10:return ui_text("Date and time","Data e ora");
        case 12:return ui_text("Network","Rete");
        case 13:return ui_text("Command prompt","Prompt comandi");
        case 14:return ui_text("Media player","Lettore multimediale");
        case 15:return ui_text("Calendar","Calendario");
        case 16:return ui_text("Calculator","Calcolatrice");
        case 17:return "Notepad";
        case 20:return ui_text("User accounts","Account utente");
        case 21:return ui_text("Change password","Cambia password");
        case 22:return ui_text("System logs","Registri di sistema");
        case 23:return ui_text("Web browser","Browser web");
        case 24:return ui_text("Camera","Fotocamera");
        case 25:return ui_text("Updates","Aggiornamenti");
        default:return ui_text("Window","Finestra");
    }
}
static vally_u32 task_window_count(void){
    vally_u32 n=0;
    for(vally_u32 i=0;i<visible_count;++i)if(visible_pages[i]!=7)++n;
    for(vally_u32 i=0;i<minimized_count;++i)if(minimized_pages[i]!=7)++n;
    return n;
}
static int task_window_at(vally_u32 row,int *minimized,vally_u32 *index){
    for(vally_u32 i=0;i<visible_count;++i)if(visible_pages[i]!=7){
        if(!row--){*minimized=0;*index=i;return 1;}
    }
    for(vally_u32 i=0;i<minimized_count;++i)if(minimized_pages[i]!=7){
        if(!row--){*minimized=1;*index=i;return 1;}
    }
    return 0;
}
static vally_u32 task_rows(vally_u32 height){
    return height>92?(height-76)/16:1;
}
static vally_u32 task_first(vally_u32 height){
    vally_u32 rows=task_rows(height);
    return task_selected>=rows?task_selected-rows+1:0;
}
static void task_bar(const vally_boot_info *b,const vally_graphics_theme *t,
                     vally_u32 y,const char *label,vally_u32 percent){
    vally_u32 w=b->framebuffer.width;
    framebuffer_draw_text(b,12,y,1,label,t->foreground);
    if(w>32){
        framebuffer_fill_rect(b,12,y+10,w-24,5,t->mountain);
        framebuffer_fill_rect(b,12,y+10,(w-24)*(percent>100?100:percent)/100,5,t->accent);
    }
}
static void draw_task_manager(const vally_boot_info *boot,const vally_graphics_theme *theme,
                              vally_u32 cpu,vally_u64 uptime,vally_u64 total,vally_u64 free,vally_u32 tab){
    const vally_framebuffer_info *fb=&boot->framebuffer;
    vally_u32 w=fb->width,h=fb->height;
    framebuffer_clear(boot,theme->background);
    framebuffer_fill_rect(boot,0,0,w,25,theme->accent);
    vally_u32 third=w/3;
    framebuffer_draw_text(boot,8,9,1,ui_text("PERFORMANCE","PRESTAZIONI"),tab==0?theme->background:theme->foreground);
    framebuffer_draw_text(boot,third+8,9,1,ui_text("WINDOWS","FINESTRE"),tab==1?theme->background:theme->foreground);
    framebuffer_draw_text(boot,third*2+8,9,1,ui_text("PROCESSES","PROCESSI"),tab==2?theme->background:theme->foreground);
    if(tab==2){
        if(!process_available()){
            draw_centered_text(boot,38,ui_text("CPU OR PAGING FEATURES UNAVAILABLE","FUNZIONI CPU O PAGING NON DISPONIBILI"),theme->error);
        }else{
            for(vally_u32 i=0;i<VALLY_PROCESS_COUNT;++i){
                vally_process_info p;process_info(i,&p);
                vally_u32 y=30+i*17;
                const char *state=p.state==PROCESS_READY?ui_text("READY","PRONTO"):
                    (p.state==PROCESS_SLEEPING||p.state==PROCESS_WAITING)?ui_text("WAITING","IN ATTESA"):
                    p.state==PROCESS_EXITED?ui_text("EXITED","TERMINATO"):
                    p.state==PROCESS_FAULTED?ui_text("FAULT CONTAINED","ERRORE ISOLATO"):ui_text("EMPTY","VUOTO");
                if(i==process_selected)framebuffer_fill_rect(boot,6,y-2,w-12,16,theme->accent);
                char line[32];vally_u32 n=0;const char *name=ui_text("PROCESS ","PROCESSO ");
                while(*name)line[n++]=*name++;
                n=append_value(line,n,p.id);line[n]=0;
                framebuffer_draw_text(boot,12,y+2,1,line,i==process_selected?theme->background:theme->foreground);
                framebuffer_draw_text(boot,w>220?w-160:100,y+2,1,state,i==process_selected?theme->background:theme->accent);
            }
            if(h>=145)draw_centered_text(boot,h-36,ui_text("UP/DOWN SELECT  K TWICE TO STOP","SU/GIU SELEZIONA  K DUE VOLTE PER FERMARE"),theme->foreground);
            vally_u32 bw=(w-18)/2;
            framebuffer_fill_rect(boot,6,h-23,bw,19,theme->accent);
            framebuffer_fill_rect(boot,12+bw,h-23,bw,19,theme->accent);
            framebuffer_draw_text(boot,12,h-17,1,ui_text("R START DEMO","R AVVIA DEMO"),theme->background);
            framebuffer_draw_text(boot,18+bw,h-17,1,ui_text("X STOP ALL","X FERMA TUTTI"),theme->background);
        }
        return;
    }
    if(!tab){
        char line[64];vally_u32 n=0;
        const char *label=ui_text("CPU BUSY ","CPU OCCUPATA ");
        while(*label)line[n++]=*label++;
        n=append_value(line,n,cpu);line[n++]='%';line[n]=0;
        task_bar(boot,theme,33,line,cpu);
        vally_u64 used=total>free?total-free:0;
        n=0;label=ui_text("RAM USED ","RAM USATA ");while(*label)line[n++]=*label++;
        n=append_value(line,n,used/256);line[n++]='/';n=append_value(line,n,total/256);
        line[n++]=' ';line[n++]='M';line[n++]='i';line[n++]='B';line[n]=0;
        task_bar(boot,theme,56,line,total?(vally_u32)(used*100/total):0);
        n=0;label=ui_text("UPTIME ","TEMPO ATTIVO ");while(*label)line[n++]=*label++;
        n=append_value(line,n,uptime);line[n++]=' ';line[n++]='s';line[n]=0;
        framebuffer_draw_text(boot,12,80,1,line,theme->foreground);
        if(h>=125){
            framebuffer_draw_text(boot,12,96,1,cpu_model_name(),theme->foreground);
            n=0;label=ui_text("LOGICAL CPUS ","CPU LOGICHE ");while(*label)line[n++]=*label++;
            n=append_value(line,n,cpu_logical_processors());line[n]=0;
            framebuffer_draw_text(boot,12,108,1,line,theme->foreground);
        }
        if(h>=145)framebuffer_draw_text(boot,12,120,1,
            fs_is_disk_backed()?ui_text("STORAGE: DISK","ARCHIVIO: DISCO"):ui_text("STORAGE: RAM","ARCHIVIO: RAM"),theme->foreground);
        draw_centered_text(boot,h-12,ui_text("TAB: WINDOWS   ESC: BACK","TAB: FINESTRE   ESC: INDIETRO"),theme->foreground);
        return;
    }
    vally_u32 count=task_window_count();
    if(task_selected>=count)task_selected=count?count-1:0;
    vally_u32 first=task_first(h),rows=task_rows(h);
    if(!count)framebuffer_draw_text(boot,12,36,1,ui_text("NO OTHER WINDOWS OPEN","NESSUN'ALTRA FINESTRA APERTA"),theme->foreground);
    for(vally_u32 row=0;row<rows&&first+row<count;++row){
        vally_u32 index;int minimized;
        if(!task_window_at(first+row,&minimized,&index))break;
        vally_u32 page=minimized?minimized_pages[index]:visible_pages[index];
        vally_u32 y=34+row*16;int selected=first+row==task_selected;
        if(selected)framebuffer_fill_rect(boot,6,y-2,w-12,15,theme->accent);
        vally_u32 color=selected?theme->background:theme->foreground;
        framebuffer_draw_text(boot,12,y,1,task_window_name(page),color);
        framebuffer_draw_text(boot,w-94,y,1,minimized?ui_text("MINIMIZED","RIDOTTA"):ui_text("OPEN","APERTA"),color);
    }
    if(h>=100)draw_centered_text(boot,h-37,task_confirm?
        ui_text("CLOSE? PRESS CLOSE AGAIN","CHIUDERE? RIPREMI CHIUDI"):
        task_message?ui_text("ACTION UNAVAILABLE","AZIONE NON DISPONIBILE"):
        ui_text("SELECT A WINDOW","SELEZIONA UNA FINESTRA"),task_confirm||task_message?theme->error:theme->foreground);
    const char *actions[3]={ui_text("F FOCUS","F APRI"),ui_text("M MIN / RESTORE","M RIDUCI / RIPRISTINA"),ui_text("C CLOSE","C CHIUDI")};
    vally_u32 bw=(w-12)/3;
    for(vally_u32 i=0;i<3;++i){
        vally_u32 x=6+i*bw;framebuffer_fill_rect(boot,x,h-23,bw-3,19,theme->accent);
        vally_u32 len=0;while(actions[i][len])++len;
        framebuffer_draw_text(boot,x+(bw>len*6?(bw-len*6)/2:0),h-17,1,actions[i],theme->background);
    }
}
static void draw_field_contents(const vally_boot_info *boot, const vally_graphics_theme *theme,
                                  vally_u32 x, vally_u32 y, vally_u32 width, vally_u32 height,
                                  const char *value, vally_u32 length, int masked) {
    framebuffer_fill_rect(boot, x + 3, y + 3, width - 6, height - 6, theme->background);
    if (masked) {
        for (vally_u32 i = 0; i < length; ++i)
            framebuffer_fill_circle(boot, (int)(x + 10 + i * 12),
                                    (int)(y + height / 2), 3, theme->foreground);
    } else {
        framebuffer_draw_text(boot, x + 6, y + 5, 1, value, theme->foreground);
    }
}

static void draw_field(const vally_boot_info *,const vally_graphics_theme *,vally_u32,const char *,const char *,vally_u32,int,int);
static void draw_user_selection(const vally_boot_info *b,const vally_graphics_theme *t,const vally_user_record *u,vally_u32 n,vally_u32 sel){
 const vally_framebuffer_info *f=&b->framebuffer;framebuffer_clear(b,t->background);framebuffer_fill_rect(b,0,0,f->width,26,t->accent);draw_centered_text(b,9,ui_text("CHOOSE A USER","SCEGLI UTENTE"),t->background);
 vally_u32 rows=n,top=(f->height-rows*20)/2;if(top<34)top=34;for(vally_u32 i=0;i<rows;++i){vally_u32 y=top+i*20;if(i==sel)framebuffer_fill_rect(b,(f->width-260)/2,y,260,17,t->accent);draw_centered_text(b,y+5,u[i].username,i==sel?t->background:t->foreground);}
 draw_centered_text(b,f->height-13,ui_text("UP DOWN SELECT ENTER SIGN IN ESC POWER","SU GIU SCEGLI INVIO ACCEDI ESC ALIMENTAZIONE"),t->foreground);
}
static void draw_user_manager(const vally_boot_info *b,const vally_graphics_theme *t,const vally_user_record *u,vally_u32 n,vally_u32 sel,vally_u32 st){
 const vally_framebuffer_info *f=&b->framebuffer;framebuffer_clear(b,t->background);draw_centered_text(b,10,ui_text("UP DOWN SELECT A ADD D REMOVE P PASSWORD","SU GIU SCEGLI A AGGIUNGI D RIMUOVI P PASSWORD"),t->accent);
 for(vally_u32 i=0;i<n;++i){vally_u32 y=28+i*18;if(i==sel)framebuffer_fill_rect(b,(f->width-280)/2,y,280,16,t->accent);draw_centered_text(b,y+4,u[i].username,i==sel?t->background:t->foreground);}
 if(st)draw_centered_text(b,33+n*18,st==1?ui_text("USER ADDED","UTENTE AGGIUNTO"):st==2?ui_text("USER REMOVED","UTENTE RIMOSSO"):st==3?ui_text("CANNOT REMOVE ACTIVE OR LAST USER","IMPOSSIBILE RIMUOVERE UTENTE ATTIVO O UNICO"):st==4?ui_text("SAVE FAILED","SALVATAGGIO FALLITO"):st==5?ui_text("MAXIMUM USERS REACHED","NUMERO MASSIMO UTENTI"):st==6?ui_text("SELECT A USER","SELEZIONA UN UTENTE"):ui_text("PASSWORD CHANGED","PASSWORD MODIFICATA"),st==3||st==4?t->error:t->foreground);draw_centered_text(b,f->height-13,ui_text("ESC BACK","ESC INDIETRO"),t->foreground);
}
static void draw_password_change(const vally_boot_info *b,const vally_graphics_theme *t,const char *p,const char *c,vally_u32 field,vally_u32 st){
 const vally_framebuffer_info *f=&b->framebuffer;vally_u32 top=(f->height-112)/2,n=0;while(p[n])++n;framebuffer_clear(b,t->background);draw_field(b,t,top,"NEW PASSWORD",p,n,1,field==0);n=0;while(c[n])++n;draw_field(b,t,top+36,"CONFIRM PASSWORD",c,n,1,field==1);
 draw_centered_text(b,top+74,st==1?ui_text("PASSWORD MIN 8 CHARS","PASSWORD MINIMO 8 CARATTERI"):st==2?ui_text("PASSWORDS DO NOT MATCH","PASSWORD DIVERSE"):st==3?ui_text("SAVE FAILED","SALVATAGGIO FALLITO"):st==4?ui_text("SECURE RANDOM SOURCE UNAVAILABLE","SORGENTE CASUALE SICURA NON DISPONIBILE"):ui_text("TAB NEXT ENTER SAVE ESC CANCEL","TAB AVANTI INVIO SALVA ESC ANNULLA"),st?t->error:t->foreground);
}
static void draw_setup_status(const vally_boot_info *boot, const vally_graphics_theme *theme,
                              vally_u32 top, vally_u32 status) {
    const char *message = status == 1 ? "NAME REQUIRED" :
                          status == 2 ? "PASSWORD MIN 8 CHARS" :
                          status == 3 ? "PASSWORDS DO NOT MATCH" :
                          status == 4 ? "SAVE FAILED" :
                          status == 5 ? "USER ALREADY EXISTS" :
                          status == 6 ? "MAXIMUM USERS REACHED" :
                          status == 7 ? "SECURE RANDOM SOURCE UNAVAILABLE" : "TAB NEXT ENTER SAVE";
    framebuffer_fill_rect(boot, 0, top + 94, boot->framebuffer.width, 10, theme->background);
    draw_centered_text(boot, top + 96, message, status ? theme->error : theme->foreground);
}

static void draw_login_status(const vally_boot_info *boot, const vally_graphics_theme *theme,
                              vally_u32 top, vally_u32 status) {
    const char *message = status == 1 ? "INCORRECT PASSWORD" :
                          status == 2 ? "ENTER PASSWORD FIRST" :
                          status == 3 ? "ACCOUNT SAVED SIGN IN" :
                          status == 4 ? "TOO MANY TRIES - WAIT 30 SECONDS" :
                          status == 5 ? "PASSWORD UPGRADE FAILED - CHECK UEFI RNG / STORAGE" : "ENTER PASSWORD";
    framebuffer_fill_rect(boot, 0, top + 82, boot->framebuffer.width, 10, theme->background);
    draw_centered_text(boot, top + 84, message,
                       status == 1 || status == 2 || status == 4 || status == 5 ? theme->error : theme->foreground);
}

static void draw_field(const vally_boot_info *boot, const vally_graphics_theme *theme,
                       vally_u32 y, const char *label, const char *value, vally_u32 length,
                       int masked, int selected) {
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 width = 260;
    vally_u32 x = (fb->width - width) / 2;
    vally_u32 color = selected ? theme->accent : theme->foreground;
    draw_centered_text(boot, y, label, color);
    framebuffer_fill_rect(boot, x, y + 9, width, 2, color);
    framebuffer_fill_rect(boot, x, y + 25, width, 2, color);
    framebuffer_fill_rect(boot, x, y + 9, 2, 18, color);
    framebuffer_fill_rect(boot, x + width - 2, y + 9, 2, 18, color);
    draw_field_contents(boot, theme, x, y + 9, width, 18, value, length, masked);
}

static void draw_startup_time(const vally_boot_info *boot, const vally_graphics_theme *theme,
                              vally_u32 y, vally_u64 startup_ticks) {
    char time_text[32] = "KERNEL START 0.0S";
    char digits[20];
    vally_u64 seconds = startup_ticks / startup_timer_hz;
    vally_u32 count = 0;
    do {
        digits[count++] = (char)('0' + seconds % 10);
        seconds /= 10;
    } while (seconds);
    vally_u32 pos = 13;
    for (vally_u32 i = 0; i < count; ++i) time_text[pos++] = digits[count - 1 - i];
    time_text[pos++] = '.';
    time_text[pos++] = (char)('0' + (startup_ticks % startup_timer_hz) * 10 / startup_timer_hz);
    time_text[pos++] = 'S';
    time_text[pos] = '\0';
    draw_centered_text(boot, y, time_text, theme->foreground);
}

static void draw_setup(const vally_boot_info *boot, const vally_graphics_theme *theme,
                       const char *username, const char *password, const char *confirmation,
                       vally_u32 field, vally_u32 status, vally_u64 startup_ticks) {
    cursor_drawn=0;
    vally_u32 top = (boot->framebuffer.height - 134) / 2;
    vally_u32 password_length = 0, confirmation_length = 0;
    while (password[password_length]) ++password_length;
    while (confirmation[confirmation_length]) ++confirmation_length;
    framebuffer_clear(boot, theme->background);
    vally_u32 card_width=boot->framebuffer.width<460?boot->framebuffer.width-16:444;
    vally_u32 card_x=(boot->framebuffer.width-card_width)/2;
    vally_u32 card_y=top>28?top-28:0;
    framebuffer_fill_rect(boot,card_x+4,card_y+5,card_width,170,0x00070b12);
    framebuffer_fill_rect(boot,card_x,card_y,card_width,170,theme->accent);
    framebuffer_fill_rect(boot,card_x+1,card_y+1,card_width-2,168,theme->mountain);
    framebuffer_fill_rect(boot,card_x+2,card_y+2,card_width-4,166,theme->background);
    framebuffer_fill_rect(boot,card_x+2,card_y+2,card_width-4,2,theme->sunlight);
    draw_centered_text(boot, top, "CREATE YOUR USER", theme->accent);
    draw_field(boot, theme, top + 14, "USER NAME", username, 0, 0, field == 0);
    draw_field(boot, theme, top + 40, "PASSWORD", password, password_length, 1, field == 1);
    draw_field(boot, theme, top + 66, "CONFIRM PASSWORD", confirmation, confirmation_length, 1, field == 2);
    const char *active_value=field==0?username:field==1?password:confirmation;
    vally_u32 active_length=0;while(active_value[active_length])++active_length;
    vally_u32 caret=setup_text_cursor<active_length?setup_text_cursor:active_length;
    vally_u32 field_x=(boot->framebuffer.width-260)/2;
    draw_text_cursor(boot,field_x+6+caret*(field?12:6),top+28+field*26,theme->foreground,1);
    draw_centered_text(boot,top+99,keyboard_caps_lock_enabled()?"CAPS LOCK ON":"CAPS LOCK OFF",keyboard_caps_lock_enabled()?theme->accent:theme->foreground);
    draw_setup_status(boot, theme, top, status);
    draw_centered_text(boot, top + 110, "F2 SYSTEM OPTIONS", theme->foreground);
    draw_startup_time(boot, theme, top + 124, startup_ticks);
    draw_mouse_cursor(boot,theme);
}

static void draw_login(const vally_boot_info *boot, const vally_graphics_theme *theme,
                       const char *username, vally_u32 password_length,
                       vally_u32 status, vally_u64 startup_ticks) {
    cursor_drawn=0;
    const vally_framebuffer_info *fb = &boot->framebuffer;
    vally_u32 top = (fb->height - 118) / 2;
    vally_u32 field_width = 260;
    vally_u32 field_x = (fb->width - field_width) / 2;
    framebuffer_clear(boot, theme->background);
    vally_u32 card_width=fb->width<460?fb->width-16:444;
    vally_u32 card_x=(fb->width-card_width)/2;
    vally_u32 card_y=top>28?top-28:0;
    framebuffer_fill_rect(boot,card_x+4,card_y+5,card_width,154,0x00070b12);
    framebuffer_fill_rect(boot,card_x,card_y,card_width,154,theme->accent);
    framebuffer_fill_rect(boot,card_x+1,card_y+1,card_width-2,152,theme->mountain);
    framebuffer_fill_rect(boot,card_x+2,card_y+2,card_width-4,150,theme->background);
    framebuffer_fill_rect(boot,card_x+2,card_y+2,card_width-4,2,theme->sunlight);
    draw_centered_text(boot, top, "VALLYOS", theme->accent);
    draw_centered_text(boot, top + 18, username, theme->foreground);
    framebuffer_fill_rect(boot, fb->width / 2 - 80, top + 31, 160, 2, theme->accent);
    draw_centered_text(boot, top + 42, "PASSWORD", theme->foreground);
    framebuffer_fill_rect(boot, field_x, top + 56, field_width, 2, theme->accent);
    framebuffer_fill_rect(boot, field_x, top + 76, field_width, 2, theme->accent);
    framebuffer_fill_rect(boot, field_x, top + 56, 2, 22, theme->accent);
    framebuffer_fill_rect(boot, field_x + field_width - 2, top + 56, 2, 22, theme->accent);
    draw_field_contents(boot, theme, field_x, top + 56, field_width, 22,
                        "", password_length, 1);
    draw_text_cursor(boot,field_x+7+login_text_cursor*12,top+63,theme->foreground,1);
    vally_u32 submit_x=field_x+field_width+8;
    if(submit_x+50<fb->width-8){
        framebuffer_fill_rect(boot,submit_x,top+56,50,22,theme->accent);
        framebuffer_draw_text(boot,submit_x+10,top+64,1,"ENTER",theme->background);
    }
    draw_login_status(boot, theme, top, status);
    draw_centered_text(boot,top+99,keyboard_caps_lock_enabled()?"CAPS LOCK ON":"CAPS LOCK OFF",keyboard_caps_lock_enabled()?theme->accent:theme->foreground);
    vally_u32 button_y=fb->height-38,button_w=(fb->width-30)/2;
    framebuffer_fill_rect(boot,8,button_y,button_w,16,theme->accent);
    framebuffer_fill_rect(boot,22+button_w,button_y,button_w,16,theme->accent);
    const char *button_labels[]={ui_text("POWER (F2)","ALIMENTAZIONE (F2)"),ui_text("QUICK (F3)","RAPIDE (F3)")};
    vally_u32 button_x[]={8,22+button_w};
    for(vally_u32 i=0;i<2;++i){
        vally_u32 length=0;while(button_labels[i][length])++length;
        framebuffer_draw_text(boot,button_x[i]+(button_w-length*6)/2,button_y+5,1,
                              button_labels[i],theme->background);
    }
    draw_startup_time(boot, theme, fb->height-12, startup_ticks);
    draw_mouse_cursor(boot,theme);
}

static int check_page_allocator(void) {
    vally_u64 block = memory_alloc_pages(2);
    if (!block || !memory_free_pages(block, 2)) return 0;
    vally_u64 first = memory_alloc_page();
    vally_u64 second = memory_alloc_page();
    return first == block + 4096 && second == block;
}

#define KERNEL_IDLE_HALT() do { interrupts_set_idle(1); __asm__ volatile ("hlt"); interrupts_set_idle(0); } while (0)

static void documents_go_parent(char *current_directory,vally_u32 *selected,
                                  vally_u32 *preview_length,vally_u32 *status){
    char parent[VALLY_FS_NAME_CAPACITY]={0};
    if(fs_get_parent_directory(current_directory,parent,sizeof(parent)))
        copy_text(current_directory,parent,VALLY_FS_NAME_CAPACITY);
    else current_directory[0]=0;
    *selected=0;*preview_length=0;*status=0;
}
static vally_u32 log_append_text(char *out,vally_u32 pos,const char *text){
    while(*text)out[pos++]=*text++;
    return pos;
}
static vally_u32 log_append_hex64(char *out,vally_u32 pos,vally_u64 value){
    static const char digits[]="0123456789ABCDEF";
    for(vally_u32 i=0;i<16;++i)out[pos++]=digits[(value>>((15-i)*4))&15];
    return pos;
}
static const char *crash_context_text(vally_u32 context){
    static const char *names[]={"KERNEL","MEMORY","STORAGE","NETWORK","UI"};
    return context<5?names[context]:"UNKNOWN";
}
static void append_pending_crash(void){
    vally_crash_record crash={0};
    if(!efi_load_crash_record(&crash))return;
    char line[256]="CRASH vector=0x";vally_u32 pos=15;
    pos=log_append_hex64(line,pos,crash.vector);pos=log_append_text(line,pos," error=0x");
    pos=log_append_hex64(line,pos,crash.error_code);pos=log_append_text(line,pos," rip=0x");
    pos=log_append_hex64(line,pos,crash.instruction_pointer);pos=log_append_text(line,pos," cr2=0x");
    pos=log_append_hex64(line,pos,crash.cr2);pos=log_append_text(line,pos," subsystem=");
    pos=log_append_text(line,pos,crash_context_text(crash.context));pos=log_append_text(line,pos," crash_uptime_ms=");
    pos=append_value(line,pos,crash.uptime_ms);pos=log_append_text(line,pos," recovered_uptime_ms=");
    pos=append_value(line,pos,timer_milliseconds());line[pos++]='\n';
    if(fs_append("","SYSTEM.LOG",line,pos))(void)efi_clear_crash_record();
}
static vally_u32 log_append_pair(char *out,vally_u32 pos,vally_u32 value);
static void append_session_start(const vally_boot_info *boot){
    char line[192]="SESSION_START time=";vally_u32 pos=19;vally_system_time now={0};
    if(efi_get_time(&now)&&now.year>=2020){
        pos=append_value(line,pos,now.year);line[pos++]='-';pos=log_append_pair(line,pos,now.month);
        line[pos++]='-';pos=log_append_pair(line,pos,now.day);line[pos++]='T';
        pos=log_append_pair(line,pos,now.hour);line[pos++]=':';pos=log_append_pair(line,pos,now.minute);
        line[pos++]=':';pos=log_append_pair(line,pos,now.second);
    }else pos=append_value(line,pos,timer_milliseconds());
    pos=log_append_text(line,pos," uptime_ms=");pos=append_value(line,pos,timer_milliseconds());
    pos=log_append_text(line,pos," timer_hz=");pos=append_value(line,pos,timer_frequency());
    pos=log_append_text(line,pos," framebuffer=");
    pos=append_value(line,pos,boot->framebuffer.width);line[pos++]='x';pos=append_value(line,pos,boot->framebuffer.height);
    pos=log_append_text(line,pos," ram_total_pages=");pos=append_value(line,pos,memory_total_pages());
    pos=log_append_text(line,pos," ram_free_pages=");pos=append_value(line,pos,memory_available_pages());
    line[pos++]='\n';(void)fs_append("","SYSTEM.LOG",line,pos);
}
static vally_u32 log_append_pair(char *out,vally_u32 pos,vally_u32 value){
    if(value<10)out[pos++]='0';
    return append_value(out,pos,value);
}
static const char *ui_page_name(vally_u32 page){
    static const char *names[]={"DESKTOP","APPEARANCE","SYSTEM_INFO","LOGIN","USER_SETUP","ABOUT",
        "SETTINGS","TASK_MANAGER","START_MENU","DOCUMENTS","DATE_TIME","POWER_MENU","NETWORK",
        "COMMAND_PROMPT","MEDIA_PLAYER","CALENDAR","CALCULATOR","NOTEPAD","QUICK_SETTINGS",
        "USER_SELECT","USER_MANAGER","PASSWORD_CHANGE","SYSTEM_LOGS","WEB_BROWSER","CAMERA","UPDATES"};
    return page<sizeof(names)/sizeof(names[0])?names[page]:"UNKNOWN";
}
static char pending_ui_log[4096];
static vally_u32 pending_ui_log_length;
static void queue_ui_log(const char *line,vally_u32 length){
    if(length>sizeof(pending_ui_log))return;
    if(length>sizeof(pending_ui_log)-pending_ui_log_length)pending_ui_log_length=0;
    for(vally_u32 i=0;i<length;++i)pending_ui_log[pending_ui_log_length++]=line[i];
}
static void flush_ui_log(void){
    if(pending_ui_log_length&&fs_append("","SYSTEM.LOG",pending_ui_log,pending_ui_log_length))
        pending_ui_log_length=0;
}
static void append_ui_transition(vally_u32 from,vally_u32 to,vally_u32 key){
    char line[256]="UI_TRANSITION uptime_ms=";vally_u32 pos=24;
    pos=append_value(line,pos,timer_milliseconds());pos=log_append_text(line,pos," from=");
    pos=log_append_text(line,pos,ui_page_name(from));pos=log_append_text(line,pos," to=");
    pos=log_append_text(line,pos,ui_page_name(to));pos=log_append_text(line,pos," key=");
    pos=append_value(line,pos,key);pos=log_append_text(line,pos," mouse=");
    pos=append_value(line,pos,mouse_state.x);line[pos++]=',';pos=append_value(line,pos,mouse_state.y);
    line[pos++]=',';pos=append_value(line,pos,mouse_state.buttons);
    pos=log_append_text(line,pos," ram_free_pages=");pos=append_value(line,pos,memory_available_pages());
    pos=log_append_text(line,pos," fs_read=");pos=append_value(line,pos,fs_bytes_read());
    pos=log_append_text(line,pos," fs_written=");pos=append_value(line,pos,fs_bytes_written());
    line[pos++]='\n';queue_ui_log(line,pos);
    if(is_window_app(from)&&to!=from){
        char close_line[192]="APP_LEAVE uptime_ms=";vally_u32 close_pos=sizeof("APP_LEAVE uptime_ms=")-1;
        close_pos=append_value(close_line,close_pos,timer_milliseconds());
        close_pos=log_append_text(close_line,close_pos," app=");
        close_pos=log_append_text(close_line,close_pos,ui_page_name(from));
        close_pos=log_append_text(close_line,close_pos," return_to=");
        close_pos=log_append_text(close_line,close_pos,ui_page_name(to));
        close_pos=log_append_text(close_line,close_pos," key=");
        close_pos=append_value(close_line,close_pos,key);
        close_pos=log_append_text(close_line,close_pos," mouse=");
        close_pos=append_value(close_line,close_pos,mouse_state.x);close_line[close_pos++]=',';
        close_pos=append_value(close_line,close_pos,mouse_state.y);close_line[close_pos++]=',';
        close_pos=append_value(close_line,close_pos,mouse_state.buttons);close_line[close_pos++]='\n';
        queue_ui_log(close_line,close_pos);
    }
}
static void append_network_snapshot(const char *event){
    char line[256]="NET_STATE uptime_ms=";vally_u32 pos=20;
    vally_ipv4_config cfg={0};int ready=network_get_ipv4_config(&cfg);
    char ip[16],mask[16],gateway[16],dns[16];
    format_ipv4(cfg.address,ip);format_ipv4(cfg.netmask,mask);
    format_ipv4(cfg.gateway,gateway);format_ipv4(cfg.dns,dns);
    pos=append_value(line,pos,timer_milliseconds());pos=log_append_text(line,pos," event=");
    pos=log_append_text(line,pos,event);pos=log_append_text(line,pos," pcnet=");
    pos=append_value(line,pos,pcnet_available);pos=log_append_text(line,pos," dhcp=");
    pos=append_value(line,pos,(vally_u32)ready);pos=log_append_text(line,pos," ip=");
    pos=log_append_text(line,pos,ip);pos=log_append_text(line,pos," mask=");
    pos=log_append_text(line,pos,mask);pos=log_append_text(line,pos," gateway=");
    pos=log_append_text(line,pos,gateway);pos=log_append_text(line,pos," dns=");
    pos=log_append_text(line,pos,dns);pos=log_append_text(line,pos," mac=");
    const vally_u8 *mac=pcnet_available?pcnet_mac_address():0;
    static const char hex[]="0123456789ABCDEF";
    if(mac){for(vally_u32 i=0;i<6;++i){if(i)line[pos++]=':';line[pos++]=hex[mac[i]>>4];line[pos++]=hex[mac[i]&15];}}
    else pos=log_append_text(line,pos,"NA");
    pos=log_append_text(line,pos," ram_free_pages=");
    pos=append_value(line,pos,memory_available_pages());pos=log_append_text(line,pos," ram_total_pages=");
    pos=append_value(line,pos,memory_total_pages());pos=log_append_text(line,pos," disk_fs=");
    pos=append_value(line,pos,(vally_u32)fs_is_disk_backed());line[pos++]='\n';
    (void)fs_append("","SYSTEM.LOG",line,pos);
}
static void append_performance_log(vally_u32 cpu,vally_u64 uptime){
    char line[320]="PERF time=";vally_u32 pos=10;vally_system_time now={0};
    if(efi_get_time(&now)&&now.year>=2020){
        pos=append_value(line,pos,now.year);line[pos++]='-';pos=log_append_pair(line,pos,now.month);
        line[pos++]='-';pos=log_append_pair(line,pos,now.day);line[pos++]='T';
        pos=log_append_pair(line,pos,now.hour);line[pos++]=':';pos=log_append_pair(line,pos,now.minute);
        line[pos++]=':';pos=log_append_pair(line,pos,now.second);
    }else pos=append_value(line,pos,uptime/1000);
    pos=log_append_text(line,pos," uptime_ms=");pos=append_value(line,pos,uptime);
    pos=log_append_text(line,pos," cpu_pct=");pos=append_value(line,pos,cpu);
    pos=log_append_text(line,pos," timer_hz=");pos=append_value(line,pos,timer_frequency());
    pos=log_append_text(line,pos," ram_free_pages=");pos=append_value(line,pos,memory_available_pages());
    pos=log_append_text(line,pos," ram_total_pages=");pos=append_value(line,pos,memory_total_pages());
    pos=log_append_text(line,pos," fs_read=");pos=append_value(line,pos,fs_bytes_read());
    pos=log_append_text(line,pos," fs_written=");pos=append_value(line,pos,fs_bytes_written());
    pos=log_append_text(line,pos," disk_fs=");pos=append_value(line,pos,(vally_u32)fs_is_disk_backed());
    pos=log_append_text(line,pos," pcnet_tx_busy=");pos=append_value(line,pos,pcnet_transmit_busy_count());
    pos=log_append_text(line,pos," pcnet_tx_error=");pos=append_value(line,pos,pcnet_transmit_error_count());
    pos=log_append_text(line,pos," pcnet=");pos=append_value(line,pos,pcnet_available);
    pos=log_append_text(line,pos," dhcp=");pos=append_value(line,pos,network_configured);
    vally_ipv4_config cfg={0};(void)network_get_ipv4_config(&cfg);
    char ip[16],gateway[16],dns[16];format_ipv4(cfg.address,ip);
    format_ipv4(cfg.gateway,gateway);format_ipv4(cfg.dns,dns);
    pos=log_append_text(line,pos," ip=");pos=log_append_text(line,pos,ip);
    pos=log_append_text(line,pos," gateway=");pos=log_append_text(line,pos,gateway);
    pos=log_append_text(line,pos," dns=");pos=log_append_text(line,pos,dns);
    line[pos++]='\n';(void)fs_append("","PERF.LOG",line,pos);
}


static void kernel_debug_marker(const char *marker) {
    while (*marker) {
        vally_u8 byte = (vally_u8)*marker++;
        __asm__ volatile ("outb %0, %1" : : "a"(byte), "Nd"((vally_u16)0x00e9));
    }
}

static int file_extension(const char *name,const char *ext){
    const char *last=0;
    for(const char *p=name;*p;++p)if(*p=='.')last=p+1;
    return last&&command_equal(last,ext);
}
static vally_u32 explorer_rows(vally_u32 height){
    vally_u32 n=height>94?(height-94)/12:1;
    return n>10?10:n?n:1;
}
static vally_u32 explorer_first(vally_u32 selected,vally_u32 height){
    vally_u32 rows=explorer_rows(height);return selected>=rows?selected-rows+1:0;
}
static void focus_application(vally_u32 target,vally_u32 *page,const vally_boot_info *boot){
    if(*page==target)return;
    int visible=visible_window_index(target);
    if(visible>=0){
        visible_swap_active((vally_u32)visible,page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);return;
    }
    for(vally_u32 i=0;i<minimized_count;++i)if(minimized_pages[i]==target){
        activate_minimized_window(i,page);return;
    }
    if(is_window_app(*page)){
        remember_window_geometry(*page);
        visible_store(*page,app_window_x,app_window_y,app_window_width,app_window_height);
    }
    *page=target;open_window_geometry(target,boot);
}
static int explorer_open(const char *dir,const char *name,vally_u32 *page,const vally_boot_info *boot){
    if(file_extension(name,"TXT")||file_extension(name,"MD")||file_extension(name,"LOG")||file_extension(name,"CSV")){
        static char incoming[sizeof(notepad_content)];
        vally_u32 n=fs_read(dir,name,incoming,sizeof(incoming));
        if(n>=sizeof(incoming))return 5;
        if(notepad_status==0&&!save_notepad_file())return 6;
        if(notepad_process){process_close(notepad_process);notepad_process=0;}
        for(vally_u32 i=0;i<n;++i)notepad_content[i]=incoming[i];
        notepad_content[n]=0;notepad_length=notepad_cursor=n;
        copy_text(notepad_name,name,sizeof(notepad_name));copy_text(notepad_directory,dir,sizeof(notepad_directory));
        notepad_status=1;notepad_runtime_error=0;focus_application(17,page,boot);return 1;
    }
    if(file_extension(name,"WAV")){
        copy_text(media_name,name,sizeof(media_name));copy_text(media_dir,dir,sizeof(media_dir));media_status=0;
        focus_application(14,page,boot);return 1;
    }
    if(file_extension(name,"VEX")){
        static unsigned char image[sizeof(vally_executable_header)+8192];
        vally_u32 n=fs_read(dir,name,(char *)image,sizeof(image));
        return process_launch_image(image,n,0)?1:6;
    }
    return 4;
}
static int explorer_clipboard(const char *dest){
    if(!clipboard_mode)return 0;
    int ok=clipboard_mode==1?fs_copy(clipboard_dir,clipboard_name,dest,clipboard_name):
                            fs_move(clipboard_dir,clipboard_name,dest);
    if(ok&&clipboard_mode==2)clipboard_mode=0;
    return ok;
}
static void explorer_copy(const char *dir,const char *name,vally_u32 mode){
    copy_text(clipboard_dir,dir,sizeof(clipboard_dir));copy_text(clipboard_name,name,sizeof(clipboard_name));clipboard_mode=mode;
}

static int desktop_activate(vally_u32 index,vally_u32 *page,const vally_boot_info *boot,
                            char *directory,vally_u32 *selected,vally_u32 *status){
    vally_fs_entry entries[32];vally_u32 count=fs_list("DESKTOP",entries,16);
    if(index==0)copy_text(directory,"",VALLY_FS_NAME_CAPACITY);
    else if(index==1)copy_text(directory,"DOCUMENTS",VALLY_FS_NAME_CAPACITY);
    else if(index==2)copy_text(directory,"DOWNLOADS",VALLY_FS_NAME_CAPACITY);
    else if(index==3)copy_text(directory,"$TRASH",VALLY_FS_NAME_CAPACITY);
    else if(index<4+count){
        vally_u32 file_index=index-4;
        if(entries[file_index].is_directory)copy_text(directory,entries[file_index].name,VALLY_FS_NAME_CAPACITY);
        else{
            *status=explorer_open("DESKTOP",entries[file_index].name,page,boot);
            if(*status!=1){copy_text(directory,"DESKTOP",VALLY_FS_NAME_CAPACITY);*selected=file_index;}
            else return 1;
        }
    }else return 0;
    *selected=0;focus_application(9,page,boot);*status=0;return 1;
}

void kernel_main(const vally_boot_info *boot_info) {
    if (!boot_info || boot_info->magic != VALLY_BOOT_INFO_MAGIC ||
        boot_info->version != VALLY_BOOT_INFO_VERSION ||
        boot_info->structure_size < sizeof(vally_boot_info) ||
        boot_info->theme_index >= KERNEL_THEME_COUNT ||
        (boot_info->framebuffer.pixel_format != GOP_PIXEL_BGR &&
         boot_info->framebuffer.pixel_format != GOP_PIXEL_RGB) ||
        boot_info->framebuffer.pixels_per_scanline < boot_info->framebuffer.width ||
        !boot_info->framebuffer.base_address ||
        boot_info->framebuffer.width < 430 || boot_info->framebuffer.height < 140) {
        for (;;) KERNEL_IDLE_HALT();
    }

    interrupts_init(boot_info);
    vally_u32 performance_profile = efi_load_performance();
    timer_set_frequency(vems_timer_rate(performance_profile,0,1));
    startup_timer_hz = timer_frequency();
    vally_u64 kernel_start_ticks = timer_ticks();
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING KERNEL",10);
    vally_u64 splash_start=timer_milliseconds();
    while(timer_milliseconds()-splash_start<1000){
        interrupts_set_idle(1);__asm__ volatile("hlt");interrupts_set_idle(0);
    }
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING MEMORY",45);
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_MEMORY);
    int memory_ready = memory_init(boot_info) && check_page_allocator();
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_KERNEL);
    if (!memory_ready) kernel_panic(boot_info);
    (void)process_init();
    (void)audio_init();
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING IDE DISK",68);
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_STORAGE);
    ide_available=(vally_u32)ide_disk_init();
    kernel_debug_marker(ide_available?"VALLY_IDE_PRESENT\n":"VALLY_IDE_NOT_FOUND\n");
    vally_partition_scan_result partition_status=partition_scan();
    kernel_debug_marker(partition_status==VALLY_PARTITION_SCAN_GPT?"VALLY_GPT_VALID\n":"VALLY_GPT_INVALID\n");
    vally_partition data_partition;
    kernel_debug_marker(partition_find_vally_data(&data_partition)?"VALLY_DATA_PARTITION_FOUND\n":"VALLY_DATA_PARTITION_MISSING\n");
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_KERNEL);
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING PCNET",72);
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
    pcnet_available=(vally_u32)pcnet_init();
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_KERNEL);
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING FILE SYSTEM",76);
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_STORAGE);
    (void)fs_init();
    vally_u32 fs_stage=fs_debug_status();
    static const char *fs_markers[]={"VALLY_FS_STAGE_UNKNOWN","VALLY_FS_NO_SAFE_DISK","VALLY_FS_PARTITION_TOO_SMALL","VALLY_FS_SUPER_READ_FAILED","VALLY_FS_NONBLANK_UNKNOWN_DATA","VALLY_FS_SUPER_WRITE_FAILED","VALLY_FS_METADATA_WRITE_FAILED","VALLY_FS_METADATA_INVALID","VALLY_FS_V1_READY","VALLY_FS_V2_MIGRATION_FAILED","VALLY_FS_V2_MOUNT_FAILED","VALLY_FS_V2_READY"};
    kernel_debug_marker(fs_markers[fs_stage<12?fs_stage:0]);
    context_load();
    char wallpaper_saved=0;
    if(fs_read("","WALLPAPER.CFG",&wallpaper_saved,1)==1&&(unsigned char)wallpaper_saved<2)
        wallpaper_index=(unsigned char)wallpaper_saved;
    char update_saved=0;if(fs_read("","UPDATE.CFG",&update_saved,1)==1&&(unsigned char)update_saved<3)update_channel=(unsigned char)update_saved;
    if(fs_is_disk_backed())kernel_debug_marker("VALLY_VOFS_DISK_READY");
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_KERNEL);
    append_pending_crash();
    append_session_start(boot_info);
    static const char log_boot[]="BOOT: kernel initialized\n";
    static const char log_disk[]="STORAGE: IDE master detected\n";
    static const char log_no_disk[]="STORAGE: IDE master unavailable\n";
    fs_append("","SYSTEM.LOG",log_boot,sizeof(log_boot)-1);
    fs_append("","SYSTEM.LOG",ide_available?log_disk:log_no_disk,ide_available?sizeof(log_disk)-1:sizeof(log_no_disk)-1);
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"CONFIGURING DHCP IPV4",74);
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_NETWORK);
    network_configured=(vally_u32)(pcnet_available&&network_dhcp_configure(2500));
    interrupts_set_crash_context(VALLY_CRASH_CONTEXT_KERNEL);
    static const char log_net[]="NETWORK: DHCP IPv4, UDP, DNS, TCP, TLS/HTTPS browser ready\n";
    static const char log_no_net[]="NETWORK: PCnet or DHCP unavailable\n";
    fs_append("","SYSTEM.LOG",network_configured?log_net:log_no_net,network_configured?sizeof(log_net)-1:sizeof(log_no_net)-1);
    append_network_snapshot(network_configured?"DHCP_OK":"DHCP_FAIL");
    static const char log_fs[]="FILESYSTEM: VallyOS volume mounted\n";
    static const char log_ram[]="FILESYSTEM: RAM fallback\n";
    fs_append("","SYSTEM.LOG",fs_is_disk_backed()?log_fs:log_ram,fs_is_disk_backed()?sizeof(log_fs)-1:sizeof(log_ram)-1);
    char saved_note[128]={0};
    vally_u32 saved_note_length=efi_load_note(saved_note,sizeof(saved_note));
    if(saved_note_length&&!fs_is_disk_backed())fs_write("DOCUMENTS","NOTE.TXT",saved_note,saved_note_length);

    ui_language = efi_load_language();
    mouse_state.x = boot_info->framebuffer.width - 12;
    mouse_state.y = boot_info->framebuffer.height - 28;
    draw_startup_splash(boot_info,&kernel_themes[boot_info->theme_index],"INITIALIZING INPUT",88);
    mouse_enabled = mouse_init();
    vally_u32 theme_index = boot_info->theme_index;
    vally_u32 saved_theme_index = theme_index;
    vally_u32 region_index = efi_load_region();
    vally_user_record users[VALLY_USER_LIMIT]={0};vally_u32 user_count=efi_load_users(users,VALLY_USER_LIMIT);
    if(user_count>VALLY_USER_LIMIT){
        framebuffer_clear(boot_info,kernel_themes[theme_index].background);
        draw_centered_text(boot_info,40,ui_text("ACCOUNT DATABASE UNAVAILABLE","ARCHIVIO UTENTI NON DISPONIBILE"),kernel_themes[theme_index].error);
        draw_centered_text(boot_info,54,ui_text("STARTUP LOCKED - CHECK FIRMWARE STORAGE","AVVIO BLOCCATO - CONTROLLARE ARCHIVIO UEFI"),kernel_themes[theme_index].foreground);
        for(;;)KERNEL_IDLE_HALT();
    }
    vally_user_record saved_user={0};if(user_count)saved_user=users[0];vally_u32 page=user_count?19:4;int user_exists=user_count!=0;
    vally_u32 selected_user=0,managed_user=0,setup_return_page=0,user_status=0,password_field=0;char new_password[20]={0},confirm_password[20]={0};
    char login_password[20] = { 0 };
    vally_u32 login_length = 0;
    vally_u32 login_status = 0, login_failed_attempts = 0;
    vally_u64 login_lock_until = 0;
    char setup_username[VALLY_USER_NAME_CAPACITY] = { 0 };
    char setup_password[20] = { 0 };
    char setup_confirmation[20] = { 0 };
    vally_u32 setup_field = 0;
    vally_u32 setup_status = 0;
    vally_u32 selected_menu = 0, start_selected = 0;
    vally_u32 power_selected = 0, power_return_page = 3, appearance_return_page = 6;
    vally_u32 quick_selected=0,quick_status=0,quick_return_page=3;
    char note_draft[128] = { 0 };
    vally_u32 note_length = 0, note_editing = 0, documents_status = 0, fs_selected = 0;
    char fs_current_directory[VALLY_FS_NAME_CAPACITY]={0};
    vally_u32 settings_return_page = 0, selected_setting = 0, save_status = 0,info_return_page=0;
    vally_system_time clock_time = {0};
    vally_u32 clock_valid = 0, clock_field = 0, clock_dirty = 0, clock_status = 0;
    vally_u64 clock_second = ~0ULL;
    vally_u64 cpu_sample_ticks = timer_ticks(), cpu_sample_idle_ticks = timer_idle_ticks();
    vally_u32 cpu_load = 0, previous_mouse_buttons = 0;
    vally_u32 file_drag=0,file_drag_y=0;char drag_file_name[VALLY_FS_NAME_CAPACITY],drag_file_dir[VALLY_FS_NAME_CAPACITY];
    vally_u64 task_second = ~0ULL;
    vally_u64 free_pages = memory_available_pages();
    vally_u64 info_second = ~0ULL, desktop_second = ~0ULL;
    vally_u64 update_second = ~0ULL;
    app_window_x=24;app_window_y=12;
    app_window_width=boot_info->framebuffer.width-48;
    app_window_height=boot_info->framebuffer.height-34;
    restore_window_x=app_window_x;restore_window_y=app_window_y;
    restore_window_width=app_window_width;restore_window_height=app_window_height;
    vally_u32 window_drag_mode=0,window_drag_offset_x=0,window_drag_offset_y=0;
    vally_u64 window_drag_last_frame=0,window_animation_last_frame=0;
    vally_u32 drag_x=0,drag_y=0,drag_w=0,drag_h=0;
    vally_u32 page_before_start=0;
    char prompt_line[160]={0},prompt_output[96]={0};
    static char browser_address[256]="https://";
    static char browser_tab_urls[4][256]={{"https://"}};
    vally_u32 browser_tab_count=1,browser_tab_active=0;
    vally_u32 browser_editing=1,browser_scroll=0,browser_cursor=8;
    vally_u32 prompt_length=0;
    vally_system_time calendar_time={0};
    vally_calendar_event calendar_events[VALLY_CALENDAR_EVENT_CAPACITY]={0};
    vally_u32 calendar_event_count=0,calendar_valid=0,calendar_year=0,calendar_month=1,calendar_day=1;
    vally_u32 calendar_editing=0,calendar_status=0,calendar_event_length=0;
    char calendar_event_text[VALLY_CALENDAR_TITLE_CAPACITY]={0};
    calendar_event_count=efi_load_calendar_events(calendar_events,VALLY_CALENDAR_EVENT_CAPACITY);
    
    char calc_left[10]={0},calc_right[10]={0},calc_result[32]={0};
    vally_u32 calc_operand=0,calc_operation=0;
#define DRAW_WINDOW_AT(target_page,target_x,target_y,target_w,target_h) do { \
        vally_u32 saved_page=page,saved_x=app_window_x,saved_y=app_window_y,saved_w=app_window_width,saved_h=app_window_height; \
        page=(target_page);app_window_x=(target_x);app_window_y=(target_y);app_window_width=(target_w);app_window_height=(target_h); \
        prepare_window_view(boot_info);draw_window_frame(boot_info,&kernel_themes[theme_index],page); \
        if(page==1)draw_appearance(&app_window_view,&kernel_themes[theme_index],theme_index,free_pages,save_status); \
        else if(page==2)draw_information(&app_window_view,&kernel_themes[theme_index],theme_index,free_pages,boot_info->tpm2_interface_available,info_second); \
        else if(page==5)draw_about(&app_window_view,&kernel_themes[theme_index]); \
        else if(page==6)draw_settings(&app_window_view,&kernel_themes[theme_index],selected_setting,save_status,region_index,performance_profile); \
        else if(page==7)draw_task_manager(&app_window_view,&kernel_themes[theme_index],cpu_load,task_second,memory_total_pages(),memory_available_pages(),task_tab); \
        else if(page==9){draw_documents(&app_window_view,&kernel_themes[theme_index],fs_current_directory,note_draft,note_editing,documents_status,fs_selected); \
            if(fs_context)draw_file_context(&app_window_view,&kernel_themes[theme_index],fs_context_selected);} \
        else if(page==10)draw_clock_settings(&app_window_view,&kernel_themes[theme_index],&clock_time,clock_valid,clock_field,region_index,clock_status); \
        else if(page==12)draw_network_page(&app_window_view,&kernel_themes[theme_index]); \
        else if(page==13)draw_command_prompt(&app_window_view,&kernel_themes[theme_index],prompt_line,prompt_output); \
        else if(page==14)draw_media_player(&app_window_view,&kernel_themes[theme_index]); \
        else if(page==15)draw_calendar(&app_window_view,&kernel_themes[theme_index],calendar_year,calendar_month,calendar_day,calendar_events,calendar_event_count,calendar_event_text,calendar_editing,calendar_status); \
        else if(page==16)draw_calculator(&app_window_view,&kernel_themes[theme_index],calc_left,calc_right,calc_operand,calc_operation,calc_result); \
        else if(page==17)draw_notepad(&app_window_view,&kernel_themes[theme_index],notepad_name,notepad_content,notepad_length,notepad_cursor,notepad_runtime_error?3:notepad_status); \
        else if(page==20)draw_user_manager(&app_window_view,&kernel_themes[theme_index],users,user_count,selected_user,user_status); \
        else if(page==21)draw_password_change(&app_window_view,&kernel_themes[theme_index],new_password,confirm_password,password_field,user_status); \
        else if(page==22)draw_logs(&app_window_view,&kernel_themes[theme_index],log_view_file,&log_view_offset); \
        else if(page==24)draw_camera(&app_window_view,&kernel_themes[theme_index]); \
        else if(page==25)draw_update_center(&app_window_view,&kernel_themes[theme_index],update_channel); \
        else if(page==23)draw_browser(&app_window_view,&kernel_themes[theme_index],browser_address,browser_editing,browser_cursor,browser_scroll,browser_tab_count,browser_tab_active); \
        page=saved_page;app_window_x=saved_x;app_window_y=saved_y;app_window_width=saved_w;app_window_height=saved_h; \
    } while(0)
#define RENDER_ACTIVE_WINDOW() do { \
        if(login_options_active&&page==1){ \
            draw_appearance(boot_info,&kernel_themes[theme_index],theme_index,free_pages,save_status); \
            cursor_drawn=0;draw_mouse_cursor(boot_info,&kernel_themes[theme_index]); \
        }else{ \
            framebuffer_begin_frame(boot_info); \
            vally_u32 mouse_was_enabled=mouse_enabled;mouse_enabled=0; \
            draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);mouse_enabled=mouse_was_enabled; \
            for(vally_u32 i=0;i<visible_count;++i)DRAW_WINDOW_AT(visible_pages[i],visible_x[i],visible_y[i],visible_width[i],visible_height[i]); \
            if(page==8){if(is_window_app(page_before_start))DRAW_WINDOW_AT(page_before_start,app_window_x,app_window_y,app_window_width,app_window_height);} \
            else DRAW_WINDOW_AT(page,app_window_x,app_window_y,app_window_width,app_window_height); \
            draw_taskbar(boot_info,&kernel_themes[theme_index],page==8?page_before_start:page); \
            if(page==8)draw_start_menu(boot_info,&kernel_themes[theme_index],start_selected,saved_user.username); \
            draw_context_overlay(boot_info,&kernel_themes[theme_index]); \
            draw_vault_overlay(boot_info,&kernel_themes[theme_index]); \
            cursor_drawn=0;draw_mouse_cursor(boot_info,&kernel_themes[theme_index]); \
            framebuffer_end_frame(boot_info); \
        } \
    } while(0)
#define RENDER_CONTEXT_BASE() do { \
        if(is_window_app(page))RENDER_ACTIVE_WINDOW(); \
        else { \
            framebuffer_begin_frame(boot_info); \
            vally_u32 old_mouse=mouse_enabled;mouse_enabled=0; \
            draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);mouse_enabled=old_mouse; \
            draw_context_overlay(boot_info,&kernel_themes[theme_index]); \
            draw_vault_overlay(boot_info,&kernel_themes[theme_index]); \
            cursor_drawn=0;draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);framebuffer_end_frame(boot_info); \
        } \
    } while(0)
    if(page==19)draw_user_selection(boot_info,&kernel_themes[theme_index],users,user_count,selected_user);
    else if (page == 3)
        draw_login(boot_info, &kernel_themes[theme_index], saved_user.username, login_length, login_status, 0);
    else
        draw_setup(boot_info, &kernel_themes[theme_index], setup_username, setup_password,
                   setup_confirmation, setup_field, setup_status, 0);
    vally_u64 first_screen_ticks = timer_ticks() - kernel_start_ticks;
    if(page==19)draw_user_selection(boot_info,&kernel_themes[theme_index],users,user_count,selected_user);
    else if (page == 3)
        draw_login(boot_info, &kernel_themes[theme_index], saved_user.username, login_length, login_status, first_screen_ticks);
    else
        draw_setup(boot_info, &kernel_themes[theme_index], setup_username, setup_password,
                   setup_confirmation, setup_field, setup_status, first_screen_ticks);
    password_ui_boot=boot_info;password_set_progress(password_progress);
    kernel_debug_marker("VALLYOS_UI_READY");
    {
        char version_marker[40]={0};vally_u32 marker_length=0;
        { const char *label="VALLY_BUILD ";while(*label)version_marker[marker_length++]=*label++; }
        marker_length=append_value(version_marker,marker_length,VALLY_BUILD_VERSION);
        version_marker[marker_length++]='\n';version_marker[marker_length]=0;
        kernel_debug_marker(version_marker);
#ifdef VALLY_UPDATE_TEST_HANG
        /* Test only: an update image that never finishes starting must be rolled back by the next boot. */
        if(vus_boot_slot()>=0){kernel_debug_marker("VALLY_UPDATE_HANG\n");for(;;)__asm__ volatile("hlt");}
#endif
        /* A trial update that reached its first screen becomes the confirmed system. */
        if(vus_confirm_boot())kernel_debug_marker("VALLY_UPDATE_CONFIRMED\n");
#ifdef VALLY_UPDATE_SELFTEST
        if(vus_boot_slot()<0&&!vus_staged_version()){
            int staged=vus_stage_local();
            kernel_debug_marker(staged==VUS_STAGE_OK?"VALLY_UPDATE_STAGED\n":"VALLY_UPDATE_STAGE_FAILED\n");
            if(staged==VUS_STAGE_OK)efi_reset_system(0);
        }
#endif
    }
#ifdef VALLY_USB_SELFTEST
    if(usb_ohci_scan()&&usb_ohci_count())kernel_debug_marker("VALLY_USB_ENUM_OK");
    else kernel_debug_marker("VALLY_USB_ENUM_FAILED");
#endif
#ifdef VALLY_PROCESS_SELFTEST
    {
        char sample[16]="ab";vally_u32 length=2,cursor=2;
        int id=process_editor_start(sample,length);
        int ok=id&&process_editor_event(id,4,0,sample,sizeof(sample),&length,&cursor)&&cursor==1&&
            process_editor_event(id,1,'X',sample,sizeof(sample),&length,&cursor)&&
            length==3&&cursor==2&&sample[0]=='a'&&sample[1]=='X'&&sample[2]=='b'&&
            process_editor_event(id,2,0,sample,sizeof(sample),&length,&cursor)&&
            length==2&&cursor==1&&sample[0]=='a'&&sample[1]=='b';
        if(id)process_close(id);
        if(ok)kernel_debug_marker("VALLY_EDITOR_OK");
        unsigned char image[]={0x56,0x45,0x58,0x31,1,0,0,0,9,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
                               0xb8,1,0,0,0,0xcd,0x80,0x0f,0x0b};
        int pid=process_launch_image(image,sizeof(image),0);
        if(pid){
            process_step();vally_process_info info;process_info((vally_u32)pid-1,&info);
            if(info.state==PROCESS_EXITED)kernel_debug_marker("VALLY_VEX_OK");
        }
    }
    if(!process_start_demo())kernel_debug_marker("VALLY_PROCESS_START_FAILED");
#endif
#ifdef VALLY_AUDIO_SELFTEST
    static const unsigned char test_wav[44+1920]={
        'R','I','F','F',0xa4,0x07,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        1,0,2,0,0x80,0xbb,0,0,0x00,0xee,0x02,0,4,0,16,0,'d','a','t','a',0x80,0x07,0,0
    };
    static int audio_test_phase;
    vally_u64 audio_test_start=timer_milliseconds();
    if(fs_write("DOCUMENTS","AUDIOCHK.WAV",(const char *)test_wav,sizeof(test_wav))==sizeof(test_wav)&&audio_record())
        audio_test_phase=1;
#endif
    vally_u64 last_activity=timer_milliseconds();
    for (;;) {
        process_step();
        web_worker_step();
        int completed_job=web_worker_take_result();
        if(completed_job){
            if(completed_job==WEB_JOB_LOGS){
                github_upload_status=web_worker_succeeded()?1:2;
                static const char upload_ok[]="GITHUB: system logs uploaded\n";
                static const char upload_fail[]="GITHUB: requested upload failed\n";
                (void)fs_append("","SYSTEM.LOG",github_upload_status==1?upload_ok:upload_fail,
                                github_upload_status==1?sizeof(upload_ok)-1:sizeof(upload_fail)-1);
                if(page==22)RENDER_ACTIVE_WINDOW();
            }else if(completed_job==WEB_JOB_UPDATE_CHECK||completed_job==WEB_JOB_UPDATE_DOWNLOAD){
                if(page==25)RENDER_ACTIVE_WINDOW();
            }else{
                if(web_current_url()[0])copy_text(browser_address,web_current_url(),sizeof(browser_address));
                copy_text(browser_tab_urls[browser_tab_active],browser_address,sizeof(browser_tab_urls[0]));
                browser_cursor=0;while(browser_address[browser_cursor])++browser_cursor;
                browser_scroll=0;browser_editing=0;
                if(page==23||page==25)RENDER_ACTIVE_WINDOW();
            }
        }
        if(page==25&&web_worker_busy()){
            vally_u64 update_now=timer_milliseconds()/1000;
            if(update_now!=update_second){update_second=update_now;RENDER_ACTIVE_WINDOW();}
        }
        int audio_before=audio_state();audio_poll();
#ifdef VALLY_AUDIO_SELFTEST
        if(audio_test_phase==1&&timer_milliseconds()-audio_test_start>=250){
            audio_stop();
            if(audio_state()==AUDIO_READY){
                kernel_debug_marker("VALLY_AUDIO_INPUT_OK");
                if(audio_play("DOCUMENTS","AUDIOCHK.WAV"))audio_test_phase=2;else audio_test_phase=0;
            }else audio_test_phase=0;
        }else if(audio_test_phase==2&&audio_state()==AUDIO_IDLE){
            kernel_debug_marker("VALLY_AUDIO_OUTPUT_OK");audio_test_phase=0;
        }
#endif
        if(page==14&&audio_before!=audio_state()){media_status=0;RENDER_ACTIVE_WINDOW();}
        static vally_u64 audio_draw_time;
        if(page==14&&audio_state()==AUDIO_RECORDING&&timer_milliseconds()-audio_draw_time>=500){
            audio_draw_time=timer_milliseconds();RENDER_ACTIVE_WINDOW();
        }
        password_ui_theme=&kernel_themes[theme_index];
        if(window_animation_active){
            vally_u64 ms=timer_milliseconds(),elapsed=ms-window_animation_start;
            if(page!=window_animation_page||window_drag_mode)window_animation_active=0;
            else if(elapsed>=180||ms-window_animation_last_frame>=30){
                const vally_graphics_theme *theme=&kernel_themes[theme_index];
                vally_u32 width=app_window_width>8?app_window_width-8:0;
                vally_u32 lit=elapsed>=180?0:(vally_u32)(width*elapsed/180);
                erase_mouse_cursor(boot_info);
                framebuffer_fill_rect(boot_info,app_window_x+4,app_window_y+22,width,2,theme->accent);
                if(lit)framebuffer_fill_rect(boot_info,app_window_x+4,app_window_y+22,lit,2,theme->foreground);
                draw_mouse_cursor(boot_info,theme);
                window_animation_last_frame=ms;
                if(elapsed>=180)window_animation_active=0;
            }
        }
        /* Capture the active window before input can change its geometry or focus. */
        if(is_window_app(page))remember_window_geometry(page);
        vally_u32 page_before_input=page;
        int prompt_output_changed=0,calendar_input_only=0,window_focus_changed=0;
        interrupts_set_idle(0);
        interrupts_set_crash_context(VALLY_CRASH_CONTEXT_UI);
        static vally_u64 diagnostics_ms=0,diagnostics_ticks=0,diagnostics_idle=0;
        vally_u64 diagnostic_now=timer_milliseconds();
        if(!diagnostics_ms){diagnostics_ms=diagnostic_now;diagnostics_ticks=timer_ticks();diagnostics_idle=timer_idle_ticks();}
        else if(diagnostic_now-diagnostics_ms>=60000){
            vally_u64 ticks=timer_ticks(),idle=timer_idle_ticks(),elapsed=ticks-diagnostics_ticks,idle_elapsed=idle-diagnostics_idle;
            vally_u32 load=elapsed?(vally_u32)(100-(idle_elapsed>elapsed?100:idle_elapsed*100/elapsed)):0;
            append_performance_log(load,diagnostic_now);
            diagnostics_ms=diagnostic_now;diagnostics_ticks=ticks;diagnostics_idle=idle;
        }
        if(!web_worker_busy()&&github_logs_configured()&&diagnostic_now>=github_log_due_ms){
            if(web_worker_start(WEB_JOB_LOGS,0)){github_upload_status=4;github_log_due_ms=~0ULL;}
        }
        char character = 0;
        int mouse_updated = mouse_enabled && mouse_poll(&mouse_state, boot_info->framebuffer.width,
                                                         boot_info->framebuffer.height);
        vally_key key = keyboard_poll(&character);
        vally_u64 activity_now=timer_milliseconds();
        if(mouse_updated||key!=VALLY_KEY_NONE||character)last_activity=activity_now;
        int system_busy=audio_state()==AUDIO_RECORDING||audio_state()==AUDIO_PLAYING;
        if(!system_busy&&activity_now-last_activity>=1000){
            for(unsigned i=0;i<VALLY_PROCESS_COUNT;++i){
                vally_process_info info;process_info(i,&info);
                if(info.state==PROCESS_READY){system_busy=1;break;}
            }
        }
        vally_u32 rate=vems_timer_rate(performance_profile,activity_now-last_activity,system_busy);
        if(rate!=timer_frequency())timer_set_frequency(rate);
        static int previous_caps_state;
        int caps_state=keyboard_caps_lock_enabled();
        if(caps_state!=previous_caps_state){
            previous_caps_state=caps_state;
            if(page==3)draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,login_length,login_status,first_screen_ticks);
            else if(page==4)draw_setup(boot_info,&kernel_themes[theme_index],setup_username,setup_password,setup_confirmation,setup_field,setup_status,first_screen_ticks);
            else if(page==8)RENDER_ACTIVE_WINDOW();
            else if(page==0||is_window_app(page)){
                erase_mouse_cursor(boot_info);draw_taskbar(boot_info,&kernel_themes[theme_index],page);
                draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);
            }
        }
        int mouse_pressed=mouse_updated&&(mouse_state.buttons&1)&&!(previous_mouse_buttons&1);
        int mouse_right_pressed=mouse_updated&&(mouse_state.buttons&2)&&!(previous_mouse_buttons&2);
        if(vault_active){
            unsigned n=0;while(vault_password[n])++n;
            if(key==VALLY_KEY_ESCAPE||(key==VALLY_KEY_ENTER&&vault_status)){
                password_wipe(vault_password,sizeof(vault_password));vault_active=vault_status=0;
            }else if(key==VALLY_KEY_BACKSPACE&&n){vault_password[n-1]=0;vault_status=0;}
            else if(key==VALLY_KEY_ENTER){
                vault_status=vault_transform(vault_dir,vault_name,vault_password,(int)vault_decrypt);
                password_wipe(vault_password,sizeof(vault_password));
            }else if(character&&n+1<sizeof(vault_password)){
                vault_password[n]=character;vault_password[n+1]=0;vault_status=0;
            }else{if(!mouse_updated&&key==VALLY_KEY_NONE&&!character)KERNEL_IDLE_HALT();continue;}
            RENDER_CONTEXT_BASE();continue;
        }
        if(context_active){
            int redraw=0,choose=0;
            if(mouse_right_pressed){context_active=0;redraw=1;}
            else if(key==VALLY_KEY_ESCAPE){context_active=0;redraw=1;}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){
                context_selected=(context_selected+context_count+(key==VALLY_KEY_UP?context_count-1:1))%context_count;
                redraw=1;
            }else if(key==VALLY_KEY_ENTER)choose=1;
            else if(mouse_updated){
                int inside=mouse_state.x>=context_x&&mouse_state.x<context_x+190&&
                    mouse_state.y>=context_y+context_header+4&&
                    mouse_state.y<context_y+context_header+4+context_count*context_row;
                if(inside){
                    vally_u32 n=(mouse_state.y-context_y-context_header-4)/context_row;
                    if(n!=context_selected){context_selected=n;redraw=1;}
                    if(mouse_pressed)choose=1;
                }else if(mouse_pressed){context_active=0;redraw=1;}
            }
            if(choose){
                vally_u32 action=context_actions[context_selected];context_active=0;redraw=1;
                if(action==CT_PIN||action==CT_UNPIN){
                    for(vally_u32 i=0;i<7;++i)if(taskbar_app_pages[i]==context_app){
                        if(action==CT_PIN&&taskbar_pin_count()<7)taskbar_pin_mask|=1U<<i;
                        if(action==CT_UNPIN)taskbar_pin_mask&=~(1U<<i);
                        (void)taskbar_save_pins();
                        break;
                    }
                }else if(action==CT_VAULT){
                    copy_text(vault_dir,context_dir,sizeof(vault_dir));copy_text(vault_name,context_name,sizeof(vault_name));
                    unsigned n=prompt_strlen(vault_name);vault_decrypt=n>4&&command_equal(vault_name+n-4,".VLT");
                    password_wipe(vault_password,sizeof(vault_password));vault_status=0;vault_active=1;
                }else if(action==CT_REFRESH&&context_app==9){
                    fs_selected=0;documents_status=0;
                }else if(action==CT_REFRESH&&context_app==23){
                    web_worker_start(WEB_JOB_RELOAD,0);
                    browser_scroll=0;
                }else if((action==CT_BACK||action==CT_FORWARD)&&context_app==23){
                    web_worker_start(action==CT_BACK?WEB_JOB_BACK:WEB_JOB_FORWARD,0);
                    browser_editing=0;browser_scroll=0;
                }else if(action==CT_AUDIO_STOP)audio_stop();
                else if(action==CT_CAMERA_STOP)camera_stop();
                else if(action==CT_TASKS){task_tab=task_selected=task_confirm=task_message=0;task_second=~0ULL;focus_application(7,&page,boot_info);}
                else if(action==CT_CLOSE&&is_window_app(page)){
                    vally_u32 closing=page;
                    remember_window_geometry(page);
                    if(page==17&&notepad_status==0)notepad_status=save_notepad_file()?1:2;
                    if(page==17&&notepad_status!=2){if(notepad_process)process_close(notepad_process);notepad_process=0;}
                    if(page==6)context_customizing=0;
                    if(page==14)audio_stop();
                    if(page==24)camera_stop();
                    if(page==23)web_worker_cancel();
                    if(page==17&&notepad_status==2){/* Keep unsaved work open. */}
                    else if(page==21)page=20;
                    else if(page==20||page==22)page=6;
                    else if(page==2){page=info_return_page;info_return_page=0;}
                    else if(page==1){page=appearance_return_page;}
                    else page=0;
                    if(settings_child_page&&closing==settings_child_page&&closing!=1){
                        settings_child_page=0;page=0;focus_application(6,&page,boot_info);
                    }
                }else if(action==CT_OPEN){
                    vally_fs_entry list[32];vally_u32 n=fs_list(context_dir,list,32),dir=0;
                    for(vally_u32 k=0;k<n;++k)if(command_equal(list[k].name,context_name))dir=list[k].is_directory;
                    if(dir){copy_text(fs_current_directory,context_name,sizeof(fs_current_directory));fs_selected=0;focus_application(9,&page,boot_info);}
                    else documents_status=explorer_open(context_dir,context_name,&page,boot_info);
                }else if(action==CT_COPY||action==CT_CUT)explorer_copy(context_dir,context_name,action==CT_COPY?1:2);
                else if(action==CT_PASTE)documents_status=explorer_clipboard(context_dir)?1:2;
                else if(action==CT_TRASH)documents_status=fs_delete(context_dir,context_name)?1:2;
                else if(action==CT_RESTORE)documents_status=fs_restore(context_name)?1:2;
                else if(action==CT_VERSION)documents_status=fs_restore_version(context_dir,context_name)?1:2;
                else if(action==CT_RENAME||action==CT_FOLDER){
                    copy_text(fs_current_directory,context_dir,sizeof(fs_current_directory));fs_selected=0;
                    if(action==CT_RENAME){
                        copy_text(fs_context_name,context_name,sizeof(fs_context_name));
                        copy_text(note_draft,context_name,sizeof(note_draft));note_length=0;
                        while(note_draft[note_length])++note_length;note_editing=3;
                    }else{note_draft[0]=0;note_length=0;note_editing=2;}
                    documents_status=0;focus_application(9,&page,boot_info);
                }else if(action==CT_SETTINGS||action==CT_CUSTOMIZE){
                    settings_return_page=0;selected_setting=action==CT_CUSTOMIZE?11:0;
                    context_customizing=action==CT_CUSTOMIZE;context_option=0;save_status=0;
                    focus_application(6,&page,boot_info);
                }else if(action==CT_APPEARANCE){appearance_return_page=0;focus_application(1,&page,boot_info);}
                else if(action==CT_MINIMIZE&&is_window_app(page)){
                    remember_window_geometry(page);minimize_window(page,app_window_x,app_window_y,app_window_width,app_window_height);
                    page=0;if(visible_count)visible_promote(visible_count-1,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                }else if(action==CT_MAXIMIZE&&is_window_app(page)){
                    if(app_window_maximized){
                        vally_u32 sw=boot_info->framebuffer.width,sh=boot_info->framebuffer.height-VALLY_TASKBAR_HEIGHT;
                        if(!restore_window_width||!restore_window_height||restore_window_width>sw||
                           restore_window_height>sh||(restore_window_width==sw&&restore_window_height==sh)){
                            restore_window_width=sw*3/4;restore_window_height=sh*3/4;
                            restore_window_x=(sw-restore_window_width)/2;restore_window_y=(sh-restore_window_height)/2;
                        }
                        app_window_width=restore_window_width;app_window_height=restore_window_height;
                        app_window_x=restore_window_x>sw-app_window_width?sw-app_window_width:restore_window_x;
                        app_window_y=restore_window_y>sh-app_window_height?sh-app_window_height:restore_window_y;
                        app_window_maximized=0;
                    }else{
                        restore_window_x=app_window_x;restore_window_y=app_window_y;restore_window_width=app_window_width;restore_window_height=app_window_height;
                        app_window_x=0;app_window_y=VALLY_TOPBAR_HEIGHT;app_window_width=boot_info->framebuffer.width;
                        app_window_height=boot_info->framebuffer.height-VALLY_TOPBAR_HEIGHT-VALLY_TASKBAR_HEIGHT;app_window_maximized=1;
                    }
                }
            }
            if(redraw)RENDER_CONTEXT_BASE();
            if(!mouse_updated&&key==VALLY_KEY_NONE&&!character)KERNEL_IDLE_HALT();
            continue;
        }
        if(mouse_right_pressed&&(page==0||(is_window_app(page)&&page!=21))){
            vally_u32 kind=CT_DESKTOP;const char *dir="DESKTOP",*name="";
            char target_name[VALLY_FS_NAME_CAPACITY]={0},target_dir[VALLY_FS_NAME_CAPACITY]={0};
            int on_taskbar=mouse_state.y>=boot_info->framebuffer.height-VALLY_TASKBAR_HEIGHT;
            int in_window=!on_taskbar&&is_window_app(page)&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&
                mouse_state.y>=app_window_y&&mouse_state.y<app_window_y+app_window_height;
            if(!in_window&&!on_taskbar){
                for(vally_u32 n=visible_count;n>0;--n){
                    vally_u32 i=n-1;
                    if(mouse_state.x>=visible_x[i]&&mouse_state.x<visible_x[i]+visible_width[i]&&
                       mouse_state.y>=visible_y[i]&&mouse_state.y<visible_y[i]+visible_height[i]){
                        visible_swap_active(i,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                        in_window=1;break;
                    }
                }
            }
            if(on_taskbar){kind=CT_TASKBAR;dir="";}
            else if(in_window){
                kind=CT_WINDOW;dir="";
                if(mouse_state.y<app_window_y+25){kind=CT_TITLE;if(page==9)dir=fs_current_directory;}
                else if(page==9){
                    kind=CT_FOLDER_VIEW;dir=fs_current_directory;
                    if(mouse_state.y>=app_window_y+83&&mouse_state.y<app_window_y+83+12*explorer_rows(app_window_height-25)){
                        vally_fs_entry entries[32];vally_u32 n=fs_list(dir,entries,32);
                        vally_u32 index=explorer_first(fs_selected,app_window_height-25)+(mouse_state.y-app_window_y-83)/12;
                        if(index<n){fs_selected=index;kind=command_equal(dir,"$TRASH")?CT_TRASH_FILE:CT_FILE;
                            copy_text(target_name,entries[index].name,sizeof(target_name));name=target_name;}
                    }
                }
            }else{
                int hit=desktop_hit_test(&boot_info->framebuffer,mouse_state.x,mouse_state.y);
                vally_fs_entry entries[32];vally_u32 n=fs_list("DESKTOP",entries,32);
                if(hit>=0&&(vally_u32)hit<n){kind=CT_FILE;selected_menu=(vally_u32)hit;
                    copy_text(target_name,entries[hit].name,sizeof(target_name));name=target_name;}
            }
            copy_text(target_dir,dir,sizeof(target_dir));
            context_app=on_taskbar?taskbar_page_at(mouse_state.x,page,boot_info->framebuffer.width):in_window?page:0;
            context_open(kind,target_dir,name,mouse_state.x,mouse_state.y,&boot_info->framebuffer);
            RENDER_CONTEXT_BASE();continue;
        }
        if((page==0||is_window_app(page))&&!(login_options_active&&page==1)){
            vally_u64 seconds=timer_milliseconds()/1000;
            if(seconds!=desktop_second){
                desktop_second=seconds;
                erase_mouse_cursor(boot_info);
                draw_taskbar(boot_info,&kernel_themes[theme_index],page);
                draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);
            }
        }
        if(mouse_pressed&&settings_child_page&&page==settings_child_page&&page!=1&&
           mouse_state.x>=app_window_x+5&&mouse_state.x<app_window_x+23&&
           mouse_state.y>=app_window_y+3&&mouse_state.y<app_window_y+23){
            key=VALLY_KEY_ESCAPE;mouse_pressed=0;
        }
        if(mouse_updated){
            if(page==0){
                int hit=desktop_hit_test(&boot_info->framebuffer,mouse_state.x,mouse_state.y);
                static vally_fs_entry desktop_hover_entries[16];
                vally_u32 desktop_hover_count=fs_list("DESKTOP",desktop_hover_entries,16)+4;
                vally_u32 hover=hit>=0&&(vally_u32)hit<desktop_hover_count?(vally_u32)hit:~0U;
                if(hover!=selected_menu){erase_mouse_cursor(boot_info);selected_menu=hover;draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);cursor_drawn=0;}
            }else if(page==18){
                vally_u32 row_top=boot_info->framebuffer.height/2-30;
                if(mouse_state.y>=row_top&&mouse_state.y<row_top+60){
                    vally_u32 hover=(mouse_state.y-row_top)/20;
                    if(hover!=quick_selected){erase_mouse_cursor(boot_info);quick_selected=hover;draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);cursor_drawn=0;}
                }
            }
            if(page==0||page==3||page==4||page==8||page==11||page==18||page==19||page==20||page==21||is_window_app(page))
                draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);
            vally_u32 bar_y=boot_info->framebuffer.height-VALLY_TASKBAR_HEIGHT;
            if(file_drag&&!(mouse_state.buttons&1)&&(previous_mouse_buttons&1)){
                if(page==9&&mouse_state.y>file_drag_y+8&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width){
                    static vally_fs_entry listed[32];vally_u32 count=fs_list(fs_current_directory,listed,32);
                    vally_u32 y=mouse_state.y;
                    if(y>=app_window_y+83){
                        vally_u32 index=explorer_first(fs_selected,app_window_view.framebuffer.height)+(y-app_window_y-83)/12;
                        if(y<app_window_y+83+12*explorer_rows(app_window_height-25)&&index<count&&listed[index].is_directory){
                            documents_status=fs_move(drag_file_dir,drag_file_name,listed[index].name)?1:2;
                            RENDER_ACTIVE_WINDOW();
                        }
                    }
                }
                file_drag=0;
            }
            if(mouse_pressed){
                if(page==3){
                    vally_u32 login_top=(boot_info->framebuffer.height-118)/2,login_x=(boot_info->framebuffer.width-260)/2;
                    if(mouse_state.y>=login_top+56&&mouse_state.y<login_top+78&&mouse_state.x>=login_x+268&&mouse_state.x<login_x+318){
                        key=VALLY_KEY_ENTER;
                    }else if(mouse_state.y>=login_top+56&&mouse_state.y<login_top+78&&mouse_state.x>=login_x+6&&mouse_state.x<login_x+260){
                        vally_u32 click=(mouse_state.x-(login_x+10))/12;login_text_cursor=click<login_length?click:login_length;
                    }
                }else if(page==4&&mouse_state.y>=((boot_info->framebuffer.height-134)/2)+23&&mouse_state.y<((boot_info->framebuffer.height-134)/2)+93){
                    vally_u32 setup_top=(boot_info->framebuffer.height-134)/2;
                    if(mouse_state.y<setup_top+41)setup_field=0;else if(mouse_state.y<setup_top+67)setup_field=1;else setup_field=2;
                    vally_u32 text_start=(boot_info->framebuffer.width-260)/2+6;
                    vally_u32 step=setup_field?12:6,click=mouse_state.x>text_start?(mouse_state.x-text_start)/step:0;
                    const char *v=setup_field==0?setup_username:setup_field==1?setup_password:setup_confirmation;
                    vally_u32 n=0;while(v[n])++n;setup_text_cursor=click<n?click:n;
                }else if(page==23&&mouse_state.y>=app_window_y+55&&mouse_state.y<app_window_y+74&&mouse_state.x>=app_window_x+15&&mouse_state.x<app_window_x+app_window_width-12){
                    browser_editing=1;vally_u32 click=(mouse_state.x-(app_window_x+15))/6,n=0;while(browser_address[n])++n;browser_cursor=click<n?click:n;
                }else if(page==13&&mouse_state.y>=app_window_y+app_window_height-40&&mouse_state.y<app_window_y+app_window_height-24&&mouse_state.x>=app_window_x+71){
                    vally_u32 click=(mouse_state.x-(app_window_x+71))/6;prompt_cursor=click<prompt_length?click:prompt_length;
                }else if(page==19){vally_u32 rows=user_count,top=(boot_info->framebuffer.height-rows*20)/2;if(top<34)top=34;if(mouse_state.y>=top&&mouse_state.y<top+rows*20){selected_user=(mouse_state.y-top)/20;key=VALLY_KEY_ENTER;}}
                else if(page==20&&mouse_state.y>=50&&mouse_state.y<50+user_count*18)selected_user=(mouse_state.y-50)/18;
                else if((page==3||page==4)&&mouse_state.y>=boot_info->framebuffer.height-38){
                    if(mouse_state.x<boot_info->framebuffer.width/2){
                        login_options_active=1;
                        power_return_page=page;power_selected=0;page=11;
                        draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);
                    }else{
                        quick_return_page=page;quick_selected=0;quick_status=0;quick_original_theme=theme_index;login_options_active=1;page=18;
                        draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);
                    }
                }else if(page==6){
                    vally_u32 local_x=mouse_state.x>=app_window_x?mouse_state.x-app_window_x:~0U;
                    vally_u32 local_y=mouse_state.y>=app_window_y+VALLY_TOPBAR_HEIGHT?mouse_state.y-app_window_y-VALLY_TOPBAR_HEIGHT:~0U;
                    vally_u32 nav_w=app_window_view.framebuffer.width/3;
                    if(nav_w>210)nav_w=210;
                    if(local_x< nav_w && local_y>=42 && local_y<42+5*VALLY_UI_NAV_ROW){
                        vally_u32 group=(local_y-42)/VALLY_UI_NAV_ROW;
                        if(group<5){selected_setting=settings_items[group][0];save_status=0;RENDER_ACTIVE_WINDOW();}
                    }else if(local_x>=nav_w+10 && local_y>=82){
                        vally_u32 row=(local_y-82)/VALLY_UI_ROW_HEIGHT;
                        vally_u32 rows=app_window_view.framebuffer.height>110?(app_window_view.framebuffer.height-110)/VALLY_UI_ROW_HEIGHT:1;
                        vally_u32 first=0,index=0,group=settings_group(selected_setting);
                        while(index<13&&settings_items[group][index]<22&&settings_items[group][index]!=selected_setting)++index;
                        if(index>=rows)first=index-rows+1;
                        if(row<rows&&first+row<13&&settings_items[group][first+row]<22){
                            selected_setting=settings_items[group][first+row];save_status=0;key=VALLY_KEY_ENTER;
                        }
                    }
                }else if(page==0){
                    if(mouse_state.y<42&&mouse_state.x>=boot_info->framebuffer.width-48){
                        focus_application(6,&page,boot_info);window_focus_changed=1;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=12&&mouse_state.x<52){
                        page_before_start=page;page=8;start_menu_page=0;start_selected=0;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=boot_info->framebuffer.width-48){
                        focus_application(12,&page,boot_info);window_focus_changed=1;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=boot_info->framebuffer.width-84){
                        focus_application(15,&page,boot_info);window_focus_changed=1;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&activate_taskbar_window(mouse_state.x,boot_info->framebuffer.width,boot_info,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height)){
                        window_focus_changed=page_before_input!=page;RENDER_ACTIVE_WINDOW();
                    }else{
                        int hit=desktop_hit_test(&boot_info->framebuffer,mouse_state.x,mouse_state.y);
                        static vally_fs_entry desktop_click_entries[16];
                        vally_u32 count=fs_list("DESKTOP",desktop_click_entries,16)+4;
                        if(hit>=0&&(vally_u32)hit<count){
                            selected_menu=(vally_u32)hit;
                            desktop_activate((vally_u32)hit,&page,boot_info,fs_current_directory,&fs_selected,&documents_status);
                            window_focus_changed=1;
                        }
                    }
                }else if(page==8){
                    vally_u32 wide=boot_info->framebuffer.height>=400;
                    vally_u32 panel_w=wide?(boot_info->framebuffer.width>344?320:boot_info->framebuffer.width>32?boot_info->framebuffer.width-24:boot_info->framebuffer.width):(boot_info->framebuffer.width>228?204:boot_info->framebuffer.width>32?boot_info->framebuffer.width-24:boot_info->framebuffer.width),panel_h=wide?286:164;
                    vally_u32 menu_y=boot_info->framebuffer.height-VALLY_TASKBAR_HEIGHT-panel_h;
                    vally_u32 menu_x=12;
                    vally_u32 row_top=menu_y+(wide?64:32),row_step=wide?23:20;
                    if(mouse_state.x>=menu_x&&mouse_state.x<menu_x+panel_w&&mouse_state.y>=row_top&&mouse_state.y<row_top+(wide?9:start_menu_page?4:6)*row_step){
                        start_selected=(mouse_state.y-row_top)/row_step;
                        key=VALLY_KEY_ENTER;
                    }else if(mouse_state.x<menu_x||mouse_state.x>=menu_x+panel_w||mouse_state.y<menu_y||mouse_state.y>=bar_y){
                        page=page_before_start;page_before_start=0;start_menu_page=0;
                        if(page==0)draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);
                        else RENDER_ACTIVE_WINDOW();
                    }
                }else if(page==18){
                    vally_u32 row_top=boot_info->framebuffer.height/2-30;
                    if(mouse_state.y>=row_top&&mouse_state.y<row_top+60){
                        quick_selected=(mouse_state.y-row_top)/20;
                        if(quick_selected==1){
                            theme_index=(theme_index+(mouse_state.x<boot_info->framebuffer.width/2?KERNEL_THEME_COUNT-1:1))%KERNEL_THEME_COUNT;
                            if(login_options_active)quick_status=1;
                            else{quick_status=efi_save_theme(theme_index)?1:0;if(quick_status)saved_theme_index=theme_index;}
                        }
                        draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);
                    }
                }else if(page==11){
                    vally_u32 start_y=boot_info->framebuffer.height/2-22;
                    if(mouse_state.x>=(boot_info->framebuffer.width-260)/2&&mouse_state.x<(boot_info->framebuffer.width+260)/2&&mouse_state.y>=start_y&&mouse_state.y<start_y+54){
                        power_selected=(mouse_state.y-start_y)/18;if(power_selected>2)power_selected=2;key=VALLY_KEY_ENTER;
                    }
                }else if(page==1&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height){
                    if(mouse_state.y>=app_window_y+app_window_height-24)
                        key=mouse_state.x<app_window_x+app_window_width/2?VALLY_KEY_ENTER:VALLY_KEY_ESCAPE;
                    else key=mouse_state.x<app_window_x+app_window_width/2?VALLY_KEY_LEFT:VALLY_KEY_RIGHT;
                }else if(is_window_app(page)&&!(login_options_active&&page==1)){
                    int background_selected=0;
                    if(mouse_state.x<app_window_x||mouse_state.x>=app_window_x+app_window_width||
                       mouse_state.y<app_window_y||mouse_state.y>=app_window_y+app_window_height){
                        for(vally_u32 n=visible_count;n>0;--n){vally_u32 i=n-1;
                            if(mouse_state.x>=visible_x[i]&&mouse_state.x<visible_x[i]+visible_width[i]&&
                               mouse_state.y>=visible_y[i]&&mouse_state.y<visible_y[i]+visible_height[i]){
                                visible_swap_active(i,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                                window_focus_changed=1;background_selected=1;
                                RENDER_ACTIVE_WINDOW();break;
                            }
                        }
                    }
                    if(!background_selected){
                    vally_u32 minx=app_window_x+app_window_width-63;
                    vally_u32 mx=app_window_x+app_window_width-43,cx=app_window_x+app_window_width-23;
                    if(mouse_state.y>=app_window_y&&mouse_state.y<app_window_y+25&&mouse_state.x>=minx&&mouse_state.x<minx+18){
                        remember_window_geometry(page);minimize_window(page,app_window_x,app_window_y,app_window_width,app_window_height);
                        page=0;
                        app_window_maximized=0;
                        if(page==0)draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);
                        else RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=app_window_y&&mouse_state.y<app_window_y+25&&mouse_state.x>=cx&&mouse_state.x<cx+18){
                         vally_u32 closing=page;
                         remember_window_geometry(page);
                         if(page==17&&notepad_status==0)notepad_status=save_notepad_file()?1:2;
                         if(page==17&&notepad_status!=2){if(notepad_process)process_close(notepad_process);notepad_process=0;}
                         if(page==6)context_customizing=0;
                         if(page==14)audio_stop();
                         if(page==24)camera_stop();
                         if(page==23)web_worker_cancel();
                        if(page==17&&notepad_status==2){/* Keep the editor open after a failed save. */}
                        else if(page==21)page=20;
                        else if(page==20||page==22)page=6;
                         else if(page==2){page=info_return_page;info_return_page=0;}
                         else if(page==1){page=appearance_return_page;}
                        else page=0;
                        if(settings_child_page&&closing==settings_child_page&&closing!=1){
                            settings_child_page=0;page=0;focus_application(6,&page,boot_info);
                        }
                    }else if(mouse_state.y>=app_window_y&&mouse_state.y<app_window_y+25&&mouse_state.x>=mx&&mouse_state.x<mx+18){
                        int fills_screen=app_window_x==0&&app_window_y==0&&app_window_width==boot_info->framebuffer.width&&app_window_height==bar_y;
                        if(!app_window_maximized&&!fills_screen){
                            restore_window_x=app_window_x;restore_window_y=app_window_y;restore_window_width=app_window_width;restore_window_height=app_window_height;
                            app_window_x=0;app_window_y=VALLY_TOPBAR_HEIGHT;app_window_width=boot_info->framebuffer.width;app_window_height=bar_y-VALLY_TOPBAR_HEIGHT;app_window_maximized=1;
                        }else{
                            if(!restore_window_width||!restore_window_height||
                               restore_window_width>boot_info->framebuffer.width||restore_window_height>bar_y||
                               (restore_window_width==boot_info->framebuffer.width&&restore_window_height==bar_y)){
                                restore_window_width=boot_info->framebuffer.width*3/4;restore_window_height=bar_y*3/4;
                                restore_window_x=(boot_info->framebuffer.width-restore_window_width)/2;
                                restore_window_y=(bar_y-restore_window_height)/2;
                            }
                            app_window_width=restore_window_width;app_window_height=restore_window_height;
                            app_window_x=restore_window_x>boot_info->framebuffer.width-app_window_width?boot_info->framebuffer.width-app_window_width:restore_window_x;
                            app_window_y=restore_window_y>bar_y-app_window_height?bar_y-app_window_height:restore_window_y;app_window_maximized=0;
                        }
                        remember_window_geometry(page);
                        RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=boot_info->framebuffer.width-48){
                        focus_application(12,&page,boot_info);window_focus_changed=page_before_input!=page;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=boot_info->framebuffer.width-84){
                        focus_application(15,&page,boot_info);window_focus_changed=page_before_input!=page;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&activate_taskbar_window(mouse_state.x,boot_info->framebuffer.width,boot_info,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height)){
                        window_focus_changed=page_before_input!=page;RENDER_ACTIVE_WINDOW();
                    }else if(mouse_state.y>=bar_y&&mouse_state.x>=12&&mouse_state.x<52){
                        page_before_start=page;page=8;start_menu_page=0;start_selected=0;RENDER_ACTIVE_WINDOW();
                    }else if(page==25&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height){
                        vally_u32 local_y=mouse_state.y-app_window_y-25;
                        if(local_y>=app_window_height-78)key=VALLY_KEY_ENTER;
                        else if(local_y>=35&&local_y<75)key=mouse_state.x<app_window_x+app_window_width/2?VALLY_KEY_LEFT:VALLY_KEY_RIGHT;
                    }else if(page==23&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height){
                        vally_u32 local_y=mouse_state.y-(app_window_y+25);
                        if(local_y>=30&&local_y<48){
                            vally_u32 tabs_width=app_window_view.framebuffer.width>34?app_window_view.framebuffer.width-34:1;
                            vally_u32 tab_cell=tabs_width/(browser_tab_count+1);if(tab_cell<28)tab_cell=28;
                            vally_u32 x=mouse_state.x-app_window_x;
                            if(x>=6){vally_u32 target_tab=(x-6)/tab_cell;
                                if(target_tab<browser_tab_count&&target_tab!=browser_tab_active){
                                    if(web_current_url()[0])copy_text(browser_tab_urls[browser_tab_active],web_current_url(),sizeof(browser_tab_urls[0]));
                                    web_worker_cancel();browser_tab_active=target_tab;web_reset();
                                    copy_text(browser_address,browser_tab_urls[browser_tab_active],sizeof(browser_address));
                                    browser_cursor=0;while(browser_address[browser_cursor])++browser_cursor;browser_scroll=0;
                                    browser_editing=browser_cursor<=8;
                                    if(browser_cursor>8)web_worker_start(WEB_JOB_NAVIGATE,browser_address);
                                }else if(target_tab==browser_tab_count&&browser_tab_count<4){
                                    if(web_current_url()[0])copy_text(browser_tab_urls[browser_tab_active],web_current_url(),sizeof(browser_tab_urls[0]));
                                    web_worker_cancel();++browser_tab_count;browser_tab_active=browser_tab_count-1;web_reset();
                                    browser_tab_urls[browser_tab_active][0]=0;copy_text(browser_address,"https://",sizeof(browser_address));
                                    browser_cursor=8;browser_scroll=0;browser_editing=1;
                                }
                            }
                        }else if(local_y>=52&&local_y<70){browser_editing=1;vally_u32 click=(mouse_state.x-(app_window_x+12))/6,n=0;while(browser_address[n])++n;browser_cursor=click<n?click:n;}
                        else if(!web_worker_busy()&&local_y>=94){
                            vally_u32 cols=app_window_view.framebuffer.width>24?(app_window_view.framebuffer.width-24)/6:1;if(cols>120)cols=120;
                            const char *target=browser_link_at(web_page_text(),browser_scroll+(local_y-94)/10,cols,
                                mouse_state.x>app_window_x+12?(mouse_state.x-app_window_x-12)/6:0);
                            if(target){copy_text(browser_address,target,sizeof(browser_address));copy_text(browser_tab_urls[browser_tab_active],browser_address,sizeof(browser_tab_urls[0]));web_worker_start(WEB_JOB_NAVIGATE,browser_address);browser_scroll=0;browser_editing=0;}
                        }
                        RENDER_ACTIVE_WINDOW();
                    }else if(page==9&&fs_current_directory[0]&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+30&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+50){
                        key=VALLY_KEY_BACKSPACE;
                    }else if(page==22&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+48){
                        log_view_file=mouse_state.x>=app_window_x+app_window_width/2;log_view_offset=~0U;RENDER_ACTIVE_WINDOW();
                    }else if(page==15&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height){
                        vally_u32 cx=mouse_state.x-(app_window_x+3),cy=mouse_state.y-(app_window_y+25);
                        vally_u32 fw=app_window_view.framebuffer.width,fh=app_window_view.framebuffer.height;
                        vally_u32 cellw=(fw-24)/7;if(cellw>40)cellw=40;
                        vally_u32 gridx=(fw-cellw*7)/2;
                        vally_u32 step=fh<150?8:fh<190?10:13;
                        vally_u32 gridy=fh<150?40:fh<190?44:56;
                        if(cy>=28&&cy<41){
                            if(cx<gridx+38){if(calendar_month==1){calendar_month=12;if(calendar_year>1900)--calendar_year;}else --calendar_month;}
                            else if(cx>=fw-gridx-38){if(calendar_month==12){calendar_month=1;++calendar_year;}else ++calendar_month;}
                            if(calendar_day>month_days(calendar_year,calendar_month))calendar_day=month_days(calendar_year,calendar_month);
                            calendar_status=0;RENDER_ACTIVE_WINDOW();
                        }else if(cy>=gridy&&cy<gridy+step*6&&cx>=gridx&&cx<gridx+cellw*7){
                            vally_u32 col=(cx-gridx)/cellw,row=(cy-gridy)/step;
                            int selected=(int)(row*7+col)-(int)calendar_weekday(calendar_year,calendar_month,1)+1;
                            if(selected>=1&&selected<=(int)month_days(calendar_year,calendar_month)){calendar_day=(vally_u32)selected;calendar_status=0;RENDER_ACTIVE_WINDOW();}
                        }else if(cy>=gridy+step*6){
                            int at=find_calendar_event(calendar_events,calendar_event_count,calendar_date_key(calendar_year,calendar_month,calendar_day));
                            calendar_event_text[0]=0;calendar_event_length=0;
                            if(at>=0){copy_text(calendar_event_text,calendar_events[at].title,sizeof(calendar_event_text));while(calendar_event_text[calendar_event_length])++calendar_event_length;}
                            calendar_editing=1;calendar_status=0;RENDER_ACTIVE_WINDOW();
                        }
                    }else if(page==24&&mouse_state.x>=app_window_x+10&&mouse_state.x<app_window_x+app_window_width-10&&mouse_state.y>=app_window_y+app_window_height-40&&mouse_state.y<app_window_y+app_window_height){
                        vally_u32 col=mouse_state.x<app_window_x+app_window_width/2?0:1,row=(mouse_state.y-(app_window_y+app_window_height-40))/19;
                        static const char actions[]={'c','t','x','s'};character=actions[(row>1?1:row)*2+col];
                    }else if(page==14&&mouse_state.x>=app_window_x+10&&mouse_state.x<app_window_x+app_window_width-10&&
                             mouse_state.y>=app_window_y+25+70&&mouse_state.y<app_window_y+25+111){
                        vally_u32 col=(mouse_state.x-app_window_x-10)/((app_window_width-40)/3+10);if(col>2)col=2;
                        vally_u32 row=(mouse_state.y-app_window_y-25-70)/22;
                        static const char actions[]={'r','p','t','x','s','s'};character=actions[(row>1?1:row)*3+col];
                    }else if(page==16&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height){
                        vally_u32 cx=mouse_state.x-(app_window_x+3),cy=mouse_state.y-(app_window_y+25);
                        vally_u32 fw=app_window_view.framebuffer.width,fh=app_window_view.framebuffer.height;
                        vally_u32 cellw=(fw-32)/4;if(cellw>64)cellw=64;
                        vally_u32 cellh=fh<150?14:fh<190?18:25,x0=(fw-cellw*4)/2;
                        if(cy>=66&&cy<66+cellh*4&&cx>=x0&&cx<x0+cellw*4){
                            vally_u32 col=(cx-x0)/cellw,row=(cy-66)/cellh,index=row*4+col;
                            static const char keys[]={'7','8','9','+','4','5','6','-','1','2','3','*',0,'0','=','/'};
                            char chosen=keys[index];
                            if(chosen=='+'||chosen=='-'||chosen=='*'||chosen=='/'){
                                calc_operation=chosen=='+'?0:chosen=='-'?1:chosen=='*'?2:3;
                                calc_operand=1;calc_right[0]=0;calc_result[0]=0;
                            }else if(chosen=='=')key=VALLY_KEY_ENTER;
                            else if(chosen=='0'||(chosen>='1'&&chosen<='9'))character=chosen;
                            else if(index==12){calc_left[0]=calc_right[0]=calc_result[0]=0;calc_operand=0;}
                        }

                    }else if(page==7&&mouse_state.x>=app_window_x+3&&mouse_state.x<app_window_x+app_window_width-3&&
                             mouse_state.y>=app_window_y+25&&mouse_state.y<app_window_y+app_window_height-3){
                        vally_u32 cx=mouse_state.x-app_window_x-3,cy=mouse_state.y-app_window_y-25;
                        vally_u32 cw=app_window_width-6,ch=app_window_height-28;
                        if(cy<25){task_tab=cx/(cw/3);if(task_tab>2)task_tab=2;task_confirm=task_message=0;RENDER_ACTIVE_WINDOW();}
                        else if(task_tab==2&&cy>=ch-23){character=cx<cw/2?'r':'x';}
                        else if(task_tab==2&&cy>=28&&cy<28+17*VALLY_PROCESS_COUNT){process_selected=(cy-28)/17;task_confirm=0;RENDER_ACTIVE_WINDOW();}
                        else if(task_tab==1&&cy>=32&&cy<34+task_rows(ch)*16){
                            vally_u32 row=(cy-32)/16,idx=task_first(ch)+row;
                            if(idx<task_window_count()){task_selected=idx;task_confirm=task_message=0;RENDER_ACTIVE_WINDOW();}
                        }else if(task_tab==1&&cy>=ch-23){
                            vally_u32 action=cx/((cw-12)/3);
                            character=action==0?'f':action==1?'m':'c';
                        }
                    }else if(page==6&&context_customizing&&selected_setting==11&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&mouse_state.y>=app_window_y+73&&mouse_state.y<app_window_y+app_window_height-18){
                        vally_u32 option=context_first(app_window_view.framebuffer.height)+(mouse_state.y-app_window_y-73)/18;
                        if(option<12){context_option=option;key=VALLY_KEY_ENTER;}
                    }else if(page==6&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&
                             mouse_state.y>=app_window_y+57&&mouse_state.y<app_window_y+app_window_height-18){
                        vally_u32 cx=mouse_state.x-app_window_x,cy=mouse_state.y-(app_window_y+25);
                        vally_u32 group=settings_group(selected_setting);
                        vally_u32 nav_w=app_window_view.framebuffer.width/3;
                        if(nav_w>210)nav_w=210;
                        if(cx<nav_w){
                            vally_u32 g=cy>=42?(cy-42)/43:5;if(g<5)selected_setting=settings_items[g][0];
                            save_status=0;RENDER_ACTIVE_WINDOW();
                        }else{
                            if(cy>=82){
                                vally_u32 j=settings_first(selected_setting,app_window_view.framebuffer.height)+(cy-82)/56;
                                if(j<13&&settings_items[group][j]<22){
                                    selected_setting=settings_items[group][j];
                                    if(selected_setting==0&&mouse_state.x-app_window_x>=app_window_view.framebuffer.width-80){
                                        vally_u32 sw=(mouse_state.x-app_window_x-(app_window_view.framebuffer.width-80))/16;
                                        if(sw<KERNEL_THEME_COUNT){
                                            theme_index=sw;save_status=efi_save_theme(theme_index)?1:2;
                                            if(save_status==1)saved_theme_index=theme_index;
                                        }
                                    }else key=VALLY_KEY_ENTER;
                                }
                            }
                        }
                    }else if(page==9&&fs_context&&mouse_state.x>=app_window_x+17&&
                             mouse_state.x<app_window_x+189&&mouse_state.y>=app_window_y+55&&
                             mouse_state.y<app_window_y+135){
                        fs_context_selected=(mouse_state.y-(app_window_y+55))/10;
                        if(fs_context_selected>7)fs_context_selected=7;
                        key=VALLY_KEY_ENTER;
                    }else if(page==9&&fs_context){
                        fs_context=0;RENDER_ACTIVE_WINDOW();
                    }else if(page==9&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&
                             mouse_state.y>=app_window_y+83&&mouse_state.y<app_window_y+83+12*explorer_rows(app_window_view.framebuffer.height)){
                        static vally_fs_entry listed[32];vally_u32 count=fs_list(fs_current_directory,listed,32);
                        vally_u32 index=explorer_first(fs_selected,app_window_view.framebuffer.height)+(mouse_state.y-app_window_y-83)/12;
                        if(index<count){
                            vally_u64 now=timer_milliseconds();fs_selected=index;documents_status=0;
                            file_drag=1;file_drag_y=mouse_state.y;
                            copy_text(drag_file_name,listed[index].name,sizeof(drag_file_name));
                            copy_text(drag_file_dir,fs_current_directory,sizeof(drag_file_dir));
                            if(last_file_click_index==index&&now-last_file_click_ms<500){
                                key=VALLY_KEY_ENTER;last_file_click_index=~0U;file_drag=0;
                            }else last_file_click_index=index,last_file_click_ms=now;
                            RENDER_ACTIVE_WINDOW();
                        }
                    }else if(page==10&&clock_valid&&mouse_state.x>=app_window_x&&mouse_state.x<app_window_x+app_window_width&&
                             mouse_state.y>=app_window_y+56&&mouse_state.y<app_window_y+134){
                        clock_field=(mouse_state.y-(app_window_y+56))/13;
                        key=mouse_state.x<app_window_x+app_window_width/2?VALLY_KEY_DOWN:VALLY_KEY_UP;
                    }else if(!app_window_maximized&&mouse_state.x>=app_window_x+app_window_width-18&&mouse_state.y>=app_window_y+app_window_height-18){
                        drag_x=app_window_x;drag_y=app_window_y;drag_w=app_window_width;drag_h=app_window_height;
                        window_drag_mode=2;
                    }else if(mouse_state.y>=app_window_y&&mouse_state.y<app_window_y+25&&mouse_state.x<mx){
                        if(app_window_maximized&&restore_window_width&&restore_window_height){
                            vally_u32 offset=app_window_width?(vally_u32)((vally_u64)(mouse_state.x-app_window_x)*restore_window_width/app_window_width):0;
                            app_window_width=restore_window_width;app_window_height=restore_window_height;
                            app_window_x=mouse_state.x>offset?mouse_state.x-offset:0;
                            app_window_y=mouse_state.y>12?mouse_state.y-12:0;app_window_maximized=0;
                            if(app_window_x+app_window_width>boot_info->framebuffer.width)app_window_x=boot_info->framebuffer.width-app_window_width;
                            if(app_window_y+app_window_height>bar_y)app_window_y=bar_y-app_window_height;
                        }
                        drag_x=app_window_x;drag_y=app_window_y;drag_w=app_window_width;drag_h=app_window_height;
                        window_drag_mode=1;window_drag_offset_x=mouse_state.x-app_window_x;window_drag_offset_y=mouse_state.y-app_window_y;
                    }
                    }
                }
            }else if(is_window_app(page)&&(mouse_state.buttons&1)&&window_drag_mode){
                if(window_drag_mode==1){
                    app_window_x=mouse_state.x>window_drag_offset_x?mouse_state.x-window_drag_offset_x:0;
                    app_window_y=mouse_state.y>window_drag_offset_y?mouse_state.y-window_drag_offset_y:0;
                }else{
                    app_window_width=mouse_state.x>app_window_x?mouse_state.x-app_window_x:336;
                    app_window_height=mouse_state.y>app_window_y?mouse_state.y-app_window_y:156;
                    if(app_window_width<336)app_window_width=336;
                    if(app_window_height<156)app_window_height=156;
                    if(app_window_width>boot_info->framebuffer.width)app_window_width=boot_info->framebuffer.width;
                    if(app_window_height>bar_y)app_window_height=bar_y-VALLY_TOPBAR_HEIGHT;
                }
                if(app_window_x+app_window_width>boot_info->framebuffer.width)app_window_x=boot_info->framebuffer.width-app_window_width;
                if(app_window_y+app_window_height>bar_y)app_window_y=bar_y-app_window_height;
                vally_u64 drag_ms=timer_milliseconds();
                if(drag_ms-window_drag_last_frame>=30){
                    window_drag_last_frame=drag_ms;RENDER_ACTIVE_WINDOW();
                }
            }else if(is_window_app(page)&&!(mouse_state.buttons&1)){
                if(window_drag_mode==1){
                    if(mouse_state.y<=12&&mouse_state.x>12&&mouse_state.x+12<boot_info->framebuffer.width){
                        restore_window_x=drag_x;restore_window_y=drag_y;restore_window_width=drag_w;restore_window_height=drag_h;
                        app_window_x=0;app_window_y=VALLY_TOPBAR_HEIGHT;app_window_width=boot_info->framebuffer.width;app_window_height=bar_y-VALLY_TOPBAR_HEIGHT;
                        app_window_maximized=1;
                    }else (void)snap_window_to_edge(&boot_info->framebuffer,mouse_state.x,mouse_state.y,
                        &app_window_x,&app_window_y,&app_window_width,&app_window_height,&app_window_maximized);
                    remember_window_geometry(page);RENDER_ACTIVE_WINDOW();
                }else if(window_drag_mode==2){
                    if(app_window_x==0&&app_window_y==0&&app_window_width==boot_info->framebuffer.width&&app_window_height==bar_y){
                        restore_window_x=drag_x;restore_window_y=drag_y;restore_window_width=drag_w;restore_window_height=drag_h;
                        app_window_maximized=1;
                    }
                    remember_window_geometry(page);RENDER_ACTIVE_WINDOW();
                }
                window_drag_mode=0;
            }
            previous_mouse_buttons=mouse_state.buttons;
        }
        if(key==VALLY_KEY_ESCAPE&&settings_child_page&&page==settings_child_page&&page!=1){
            if(page==14)audio_stop();
            if(page==24)camera_stop();
            if(page==23)web_worker_cancel();
            if(page==17&&notepad_status==0){
                notepad_status=save_notepad_file()?1:2;
                if(notepad_status==2){RENDER_ACTIVE_WINDOW();continue;}
            }
            settings_child_page=0;page=0;focus_application(6,&page,boot_info);RENDER_ACTIVE_WINDOW();continue;
        }
        if (page == 10) {
            vally_u64 seconds = timer_milliseconds() / 1000;
            if (seconds != clock_second && !clock_dirty) {
                clock_valid = efi_get_time(&clock_time);
                clock_second = seconds;
                erase_mouse_cursor(boot_info);
                draw_clock_settings(&app_window_view,&kernel_themes[theme_index],&clock_time,clock_valid,
                                    clock_field,region_index,clock_status);
                draw_window_chrome(boot_info,&kernel_themes[theme_index],page);
                draw_taskbar(boot_info,&kernel_themes[theme_index],page);
                draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);
            }
        }
        if (page == 7) {
            vally_u64 now = timer_ticks(), seconds = timer_milliseconds() / 1000;
            if (seconds != task_second) {
                vally_u64 elapsed = now - cpu_sample_ticks;
                vally_u64 idle = timer_idle_ticks() - cpu_sample_idle_ticks;
                cpu_load = elapsed ? (vally_u32)(100 - (idle > elapsed ? 100 : idle * 100 / elapsed)) : 0;
                cpu_sample_ticks = now;
                cpu_sample_idle_ticks = timer_idle_ticks();
                task_second = seconds;
                free_pages = memory_available_pages();
                erase_mouse_cursor(boot_info);
                draw_task_manager(&app_window_view, &kernel_themes[theme_index], cpu_load, seconds,
                                  memory_total_pages(), free_pages,task_tab);
                draw_window_chrome(boot_info,&kernel_themes[theme_index],page);
                draw_taskbar(boot_info,&kernel_themes[theme_index],page);
                draw_mouse_cursor(boot_info,&kernel_themes[theme_index]);
            }
        }
        if (page == 2) {
            vally_u64 seconds = timer_milliseconds() / 1000;
            if (seconds != info_second) {
                info_second = seconds;
                free_pages = memory_available_pages();
                erase_mouse_cursor(boot_info);
                draw_information(&app_window_view, &kernel_themes[theme_index], theme_index, free_pages,
                                 boot_info->tpm2_interface_available, seconds);
                draw_window_chrome(boot_info,&kernel_themes[theme_index],page);
                draw_taskbar(boot_info,&kernel_themes[theme_index],page);
            }
        }
        if(key==VALLY_KEY_LOCK&&(page==0||is_window_app(page)||page==8)){
            if(page==8){page=page_before_start;page_before_start=0;}
            if(is_window_app(page)){remember_window_geometry(page);visible_store(page,app_window_x,app_window_y,app_window_width,app_window_height);}
            page=3;login_length=0;login_text_cursor=0;login_password[0]=0;login_status=0;
            append_ui_transition(page_before_input,page,key);draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,login_length,login_status,first_screen_ticks);continue;
        }
        if(key==VALLY_KEY_START&&(page==0||is_window_app(page))){
            page_before_start=page;page=8;start_menu_page=0;start_selected=0;
            append_ui_transition(page_before_input,page,key);RENDER_ACTIVE_WINDOW();continue;
        }else if(key==VALLY_KEY_START&&page==8){
            page=page_before_start;page_before_start=0;start_menu_page=0;
            append_ui_transition(page_before_input,page,key);RENDER_ACTIVE_WINDOW();continue;
        }
        if(page==19){
            if(key==VALLY_KEY_ESCAPE){power_return_page=19;power_selected=0;page=11;}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){if(user_count)selected_user=(selected_user+(key==VALLY_KEY_UP?user_count-1:1))%user_count;}
            else if(key==VALLY_KEY_ENTER&&selected_user<user_count){saved_user=users[selected_user];login_length=0;login_text_cursor=0;login_status=0;login_failed_attempts=0;page=3;}
            else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
            if(page==19)draw_user_selection(boot_info,&kernel_themes[theme_index],users,user_count,selected_user);
            else if(page==3)draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,login_length,login_status,first_screen_ticks);
            else if(page==4)draw_setup(boot_info,&kernel_themes[theme_index],setup_username,setup_password,setup_confirmation,setup_field,setup_status,first_screen_ticks);
            else if(page==11)draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);
            continue;
        } else if (page == 3) {
            if (key == VALLY_KEY_QUICK_OPTIONS) {
                quick_return_page=3;quick_selected=0;quick_status=0;quick_original_theme=theme_index;login_options_active=1;page=18;
                draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);continue;
            }
            if (key == VALLY_KEY_OPTIONS) {
                login_options_active=1;
                power_return_page = 3; power_selected = 0; page = 11;
                draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);
                continue;
            }
            if(timer_milliseconds()<login_lock_until){
                login_status=4;
            }else if(key==VALLY_KEY_LEFT){if(login_text_cursor)--login_text_cursor;}
            else if(key==VALLY_KEY_RIGHT){if(login_text_cursor<login_length)++login_text_cursor;}
            else if(key==VALLY_KEY_HOME)login_text_cursor=0;
            else if(key==VALLY_KEY_END)login_text_cursor=login_length;
            else if(key==VALLY_KEY_BACKSPACE&&login_text_cursor){
                for(vally_u32 j=login_text_cursor;j<login_length;++j)login_password[j-1]=login_password[j];
                --login_text_cursor;--login_length;login_password[login_length]=0;login_status=0;
            }else if(key==VALLY_KEY_DELETE&&login_text_cursor<login_length){
                for(vally_u32 j=login_text_cursor;j<login_length;++j)login_password[j]=login_password[j+1];
                --login_length;login_password[login_length]=0;login_status=0;
            }else if(character&&login_length<sizeof(login_password)-1){
                for(vally_u32 j=login_length;j>login_text_cursor;--j)login_password[j]=login_password[j-1];
                login_password[login_text_cursor++]=character;++login_length;login_password[login_length]=0;login_status=0;
            } else if (key == VALLY_KEY_ENTER) {
                int had_password = login_length != 0;
                int login_ok=had_password&&password_verify(&saved_user,login_password);
                int upgrade_failed=0;
                if(login_ok&&saved_user.version==1){
                    vally_user_record upgraded=saved_user;
                    if(password_set(&upgraded,login_password)){
                        vally_u32 index=0;
                        while(index<user_count&&!command_equal(users[index].username,saved_user.username))++index;
                        if(index<user_count){
                            vally_user_record old=users[index];users[index]=upgraded;
                            if(efi_save_users(users,user_count))saved_user=upgraded;
                            else{users[index]=old;upgrade_failed=1;}
                        }else upgrade_failed=1;
                    }else upgrade_failed=1;
                    password_wipe(&upgraded,sizeof(upgraded));
                    if(upgrade_failed)login_ok=0;
                }
                for (vally_u32 i = 0; i < sizeof(login_password); ++i) login_password[i] = 0;
                login_length = 0;login_text_cursor=0;
                draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,0,0,first_screen_ticks);
                static const char login_ok_log[]="AUTH: login accepted\n";
                static const char login_fail_log[]="AUTH: login rejected\n";
                fs_append("","SYSTEM.LOG",login_ok?login_ok_log:login_fail_log,
                          login_ok?sizeof(login_ok_log)-1:sizeof(login_fail_log)-1);
                if (login_ok) {
                    login_failed_attempts=0;
                    login_options_active=0;
                    page = 0;
                    login_status = 0;
                    if(visible_count)visible_promote(visible_count-1,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                    if(is_window_app(page))RENDER_ACTIVE_WINDOW();
                    else draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);
                    continue;
                }
                if(had_password&&++login_failed_attempts>=5){
                    login_failed_attempts=0;login_lock_until=timer_milliseconds()+30000;login_status=4;
                }else login_status = upgrade_failed ? 5 : had_password ? 1 : 2;
            }
            if (character || key == VALLY_KEY_BACKSPACE || key == VALLY_KEY_ENTER) {
                const vally_graphics_theme *theme = &kernel_themes[theme_index];
                vally_u32 top = (boot_info->framebuffer.height - 118) / 2;
                vally_u32 x = (boot_info->framebuffer.width - 260) / 2;
                draw_field_contents(boot_info, theme, x, top + 56, 260, 22,
                                    "", login_length, 1);
                draw_login_status(boot_info, theme, top, login_status);
            } else if (key != VALLY_KEY_OPTIONS) {
                KERNEL_IDLE_HALT();
            }
            continue;
        }
        if (page == 4) {
            if(key==VALLY_KEY_ESCAPE){page=setup_return_page?setup_return_page:(user_count?19:4);for(vally_u32 i=0;i<sizeof(setup_password);++i){setup_password[i]=0;setup_confirmation[i]=0;}setup_username[0]=0;setup_field=0;setup_status=0;continue;}
            if (key == VALLY_KEY_QUICK_OPTIONS) {
                quick_return_page=4;quick_selected=0;quick_status=0;quick_original_theme=theme_index;login_options_active=1;page=18;
                draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);continue;
            }
            if (key == VALLY_KEY_OPTIONS) {
                login_options_active=1;
                power_return_page = 4; power_selected = 0; page = 11;
                draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);
                continue;
            }
            char *field_value = setup_field == 0 ? setup_username :
                                setup_field == 1 ? setup_password : setup_confirmation;
            vally_u32 field_capacity = setup_field == 0 ? sizeof(setup_username) - 1 :
                                      sizeof(setup_password) - 1;
            vally_u32 field_length = 0;
            while (field_value[field_length]) ++field_length;
            if(key==VALLY_KEY_LEFT){if(setup_text_cursor)--setup_text_cursor;}
            else if(key==VALLY_KEY_RIGHT){if(setup_text_cursor<field_length)++setup_text_cursor;}
            else if(key==VALLY_KEY_HOME)setup_text_cursor=0;
            else if(key==VALLY_KEY_END)setup_text_cursor=field_length;
            else if(key==VALLY_KEY_BACKSPACE&&setup_text_cursor){
                for(vally_u32 j=setup_text_cursor;j<field_length;++j)field_value[j-1]=field_value[j];
                --setup_text_cursor;--field_length;field_value[field_length]=0;setup_status=0;
            }else if(key==VALLY_KEY_DELETE&&setup_text_cursor<field_length){
                for(vally_u32 j=setup_text_cursor;j<field_length;++j)field_value[j]=field_value[j+1];
                --field_length;field_value[field_length]=0;setup_status=0;
            }else if(key==VALLY_KEY_TAB){
                setup_field=(setup_field+1)%3;setup_text_cursor=0;
                char *next=setup_field==0?setup_username:setup_field==1?setup_password:setup_confirmation;
                while(next[setup_text_cursor])++setup_text_cursor;setup_status=0;
            }else if(character&&field_length<field_capacity){
                for(vally_u32 j=field_length;j>setup_text_cursor;--j)field_value[j]=field_value[j-1];
                field_value[setup_text_cursor++]=character;++field_length;field_value[field_length]=0;setup_status=0;
            } else if (key == VALLY_KEY_ENTER) {
                if (setup_field < 2) {
                    ++setup_field;setup_text_cursor=0;
                    char *next=setup_field==0?setup_username:setup_field==1?setup_password:setup_confirmation;
                    while(next[setup_text_cursor])++setup_text_cursor;
                } else if (!setup_username[0]) {
                    setup_status = 1;
                } else if (field_length < 8) {
                    setup_status = 2;
                } else {
                    int matches = 1;
                    for (vally_u32 i = 0; i < sizeof(setup_password); ++i)
                        if (setup_password[i] != setup_confirmation[i]) matches = 0;
                    if (!matches) {
                        setup_status = 3;
                    } else {
                        vally_user_record new_user={.magic=VALLY_USER_MAGIC,.version=VALLY_USER_VERSION};
                        for(vally_u32 i=0;i<sizeof(new_user.username)-1&&setup_username[i];++i)new_user.username[i]=setup_username[i];
                        int duplicate=0;for(vally_u32 i=0;i<user_count;++i)if(command_equal(users[i].username,new_user.username))duplicate=1;
                        if(duplicate)setup_status=5;else if(user_count>=VALLY_USER_LIMIT)setup_status=6;
                        else if(!password_set(&new_user,setup_password))setup_status=7;
                        else{users[user_count]=new_user;
                            if(efi_save_users(users,user_count+1)){++user_count;user_exists=1;if(!setup_return_page)saved_user=new_user;
                                if(setup_return_page==20){selected_user=user_count-1;user_status=1;page=20;}else if(setup_return_page==19){selected_user=user_count-1;page=19;}else{page=3;login_status=3;}
                                setup_status=0;for(vally_u32 i=0;i<sizeof(setup_password);++i){setup_password[i]=0;setup_confirmation[i]=0;}setup_username[0]=0;setup_field=0;setup_text_cursor=0;login_length=0;login_text_cursor=0;
                            }else{users[user_count]=(vally_user_record){0};setup_status=4;}}
                    }
                }
            }
            if (page == 4) {
                if (key == VALLY_KEY_TAB || key == VALLY_KEY_ENTER) {
                    draw_setup(boot_info, &kernel_themes[theme_index], setup_username,
                               setup_password, setup_confirmation, setup_field, setup_status,
                               first_screen_ticks);
                } else if (character || key == VALLY_KEY_BACKSPACE) {
                    const vally_graphics_theme *theme = &kernel_themes[theme_index];
                    vally_u32 top = (boot_info->framebuffer.height - 134) / 2;
                    vally_u32 field_y = top + 14 + setup_field * 26;
                    vally_u32 x = (boot_info->framebuffer.width - 260) / 2;
                    draw_field_contents(boot_info, theme, x, field_y + 9, 260, 18,
                                        field_value, field_length, setup_field != 0);
                    draw_setup_status(boot_info, theme, top, setup_status);
                }
            } else if(page==3) {
                draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,login_length,login_status,first_screen_ticks);
            } else if(page==19) {
                draw_user_selection(boot_info,&kernel_themes[theme_index],users,user_count,selected_user);
            } else if(page==20) {
                RENDER_ACTIVE_WINDOW();
            }
            if (!character && key == VALLY_KEY_NONE)
                KERNEL_IDLE_HALT();
            continue;
        }
        if(page==20){
            if(key==VALLY_KEY_ESCAPE){page=6;user_status=0;}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){if(user_count)selected_user=(selected_user+(key==VALLY_KEY_UP?user_count-1:1))%user_count;user_status=0;}
            else if(character=='a'||character=='A'){if(user_count>=VALLY_USER_LIMIT)user_status=5;else{setup_username[0]=setup_password[0]=setup_confirmation[0]=0;setup_field=0;setup_status=0;setup_return_page=20;page=4;}}
            else if((character=='d'||character=='D')&&user_count){if(user_count<=1||command_equal(users[selected_user].username,saved_user.username))user_status=3;else{vally_user_record removed=users[selected_user];for(vally_u32 i=selected_user;i+1<user_count;++i)users[i]=users[i+1];--user_count;if(efi_save_users(users,user_count)){if(selected_user>=user_count)selected_user=user_count-1;user_status=2;}else{for(vally_u32 i=user_count;i>selected_user;--i)users[i]=users[i-1];users[selected_user]=removed;++user_count;user_status=4;}}}
            else if((character=='p'||character=='P')&&user_count){managed_user=selected_user;new_password[0]=confirm_password[0]=0;password_field=0;user_status=0;page=21;}
            else if(!character&&key==VALLY_KEY_NONE&&!mouse_pressed){KERNEL_IDLE_HALT();continue;}
        }else if(page==22){
            if(key==VALLY_KEY_ESCAPE)page=6;
            else if(key==VALLY_KEY_LEFT||key==VALLY_KEY_RIGHT){log_view_file=1-log_view_file;log_view_offset=~0U;}
            else if(key==VALLY_KEY_UP&&log_view_offset!=~0U&&log_view_offset)--log_view_offset;
            else if(key==VALLY_KEY_DOWN&&log_view_offset!=~0U)++log_view_offset;
            else if(character=='u'||character=='U'){
                if(!github_logs_configured())github_upload_status=3;
                else github_upload_status=web_worker_start(WEB_JOB_LOGS,0)?4:2;
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        }else if(page==25){
            vally_u32 update_state=update_client_state();
            if(key==VALLY_KEY_ESCAPE){if(web_worker_busy())web_worker_cancel();else page=6;}
            else if(web_worker_busy()){ /* wait for the network worker */ }
            else if(key==VALLY_KEY_LEFT||key==VALLY_KEY_RIGHT){
                update_channel=(update_channel+(key==VALLY_KEY_RIGHT?1:2))%3;
                char saved=(char)update_channel;(void)fs_write("","UPDATE.CFG",&saved,1);
                update_client_select_channel(update_channel);
            }else if(character=='i'||character=='I'){
                const char *release_url=update_channel==0?
                    "https://github.com/ArticFox23/VallyOS/releases/latest":
                    update_channel==1?"https://github.com/ArticFox23/VallyOS/releases?q=beta":
                    "https://github.com/ArticFox23/VallyOS/releases?q=insider";
                copy_text(browser_address,release_url,sizeof(browser_address));
                browser_cursor=0;while(browser_address[browser_cursor])++browser_cursor;
                browser_editing=0;browser_scroll=0;
                copy_text(browser_tab_urls[browser_tab_active],browser_address,sizeof(browser_tab_urls[0]));
                if(web_worker_start(WEB_JOB_NAVIGATE,browser_address))page=23;
            }else if(key==VALLY_KEY_ENTER||character=='c'||character=='C'||character=='d'||character=='D'||character=='r'||character=='R'){
                int want_check=character=='c'||character=='C';
                int want_download=character=='d'||character=='D';
                int want_restart=character=='r'||character=='R';
                if(key==VALLY_KEY_ENTER){
                    want_download=update_state==UPDATE_AVAILABLE;
                    want_restart=update_state==UPDATE_READY_RESTART;
                    want_check=!want_download&&!want_restart;
                }
                if(want_restart&&update_state==UPDATE_READY_RESTART){
                    if(notepad_status==0)notepad_status=save_notepad_file()?1:2;
                    efi_reset_system(0);
                }else if(want_download&&update_state==UPDATE_AVAILABLE){
                    update_client_select_channel(update_channel);
                    web_worker_start(WEB_JOB_UPDATE_DOWNLOAD,0);
                }else if(want_check){
                    update_client_select_channel(update_channel);
                    web_worker_start(WEB_JOB_UPDATE_CHECK,0);
                }
                RENDER_ACTIVE_WINDOW();
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        }else if(page==23){
            if(key==VALLY_KEY_ESCAPE&&web_worker_busy()){web_worker_cancel();}
            else if(web_worker_busy()){ /* Other windows remain available while loading. */ }
            else if(key==VALLY_KEY_ESCAPE){page=0;browser_editing=0;}
            else if(key==VALLY_KEY_TAB){browser_editing=1;vally_u32 n=0;while(browser_address[n])++n;browser_cursor=n;}
            else if(browser_editing&&key==VALLY_KEY_LEFT){if(browser_cursor)--browser_cursor;}
            else if(browser_editing&&key==VALLY_KEY_RIGHT){vally_u32 n=0;while(browser_address[n])++n;if(browser_cursor<n)++browser_cursor;}
            else if(browser_editing&&key==VALLY_KEY_HOME)browser_cursor=0;
            else if(browser_editing&&key==VALLY_KEY_END){browser_cursor=0;while(browser_address[browser_cursor])++browser_cursor;}
            else if(browser_editing&&key==VALLY_KEY_BACKSPACE&&browser_cursor){vally_u32 n=browser_cursor;while(browser_address[n]){browser_address[n-1]=browser_address[n];++n;}browser_address[n-1]=0;--browser_cursor;}
            else if(browser_editing&&key==VALLY_KEY_DELETE){vally_u32 n=browser_cursor;while(browser_address[n]){browser_address[n]=browser_address[n+1];++n;}}
            else if(browser_editing&&key==VALLY_KEY_ENTER){
                copy_text(browser_tab_urls[browser_tab_active],browser_address,sizeof(browser_tab_urls[0]));
                web_worker_start(WEB_JOB_NAVIGATE,browser_address);
                browser_cursor=0;while(browser_address[browser_cursor])++browser_cursor;
                browser_editing=0;browser_scroll=0;
            }else if(!browser_editing&&key==VALLY_KEY_LEFT){web_worker_start(WEB_JOB_BACK,0);}
            else if(!browser_editing&&key==VALLY_KEY_RIGHT){web_worker_start(WEB_JOB_FORWARD,0);}
            else if(!browser_editing&&(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)){if(key==VALLY_KEY_UP&&browser_scroll)--browser_scroll;else if(key==VALLY_KEY_DOWN&&browser_scroll<8191)++browser_scroll;}
            else if(!browser_editing&&character>='1'&&character<='9'){
                const char *target=web_link_url((vally_u32)(character-'1'));
                if(target){copy_text(browser_address,target,sizeof(browser_address));web_worker_start(WEB_JOB_NAVIGATE,browser_address);browser_scroll=0;}
            }else if(browser_editing&&character){
                vally_u32 n=0;while(browser_address[n])++n;
                if(n<sizeof(browser_address)-1&&browser_cursor<=n){for(vally_u32 j=n;j>browser_cursor;--j)browser_address[j]=browser_address[j-1];browser_address[browser_cursor++]=character;browser_address[n+1]=0;}
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        }else if(page==21){
            char *value=password_field?confirm_password:new_password;vally_u32 length=0;while(value[length])++length;
            if(key==VALLY_KEY_ESCAPE){page=20;user_status=0;new_password[0]=confirm_password[0]=0;}
            else if(key==VALLY_KEY_TAB)password_field=1-password_field;
            else if(key==VALLY_KEY_BACKSPACE&&length)value[--length]=0;
            else if(character&&length<sizeof(new_password)-1){value[length]=character;value[length+1]=0;}
            else if(key==VALLY_KEY_ENTER){if(!password_field)password_field=1;else{vally_u32 n=0;while(new_password[n])++n;if(n<8)user_status=1;else if(!text_equal(new_password,confirm_password))user_status=2;else{vally_user_record updated=users[managed_user];
                if(!password_set(&updated,new_password))user_status=4;
                else{
                    vally_user_record old=users[managed_user];users[managed_user]=updated;
                    if(efi_save_users(users,user_count)){
                        if(command_equal(users[managed_user].username,saved_user.username))saved_user=updated;
                        user_status=7;page=20;
                    }else{users[managed_user]=old;user_status=3;}
                    password_wipe(&old,sizeof(old));
                }
                password_wipe(&updated,sizeof(updated));
                password_wipe(new_password,sizeof(new_password));password_wipe(confirm_password,sizeof(confirm_password));}}}
            else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        }else if (page == 10) {
            if (key == VALLY_KEY_ESCAPE) { page = 6; clock_dirty = 0; }
            else if ((key == VALLY_KEY_LEFT || key == VALLY_KEY_RIGHT) && clock_valid) {
                clock_field = (clock_field + (key == VALLY_KEY_RIGHT ? 1 : 5)) % 6;
            } else if ((key == VALLY_KEY_UP || key == VALLY_KEY_DOWN) && clock_valid) {
                int step = key == VALLY_KEY_UP ? 1 : -1;
                switch(clock_field){
                    case 0: if(step>0&&clock_time.year<9999)++clock_time.year; else if(step<0&&clock_time.year>1900)--clock_time.year; break;
                    case 1: clock_time.month=(vally_u8)(clock_time.month==1&&step<0?12:clock_time.month==12&&step>0?1:clock_time.month+step); break;
                    case 2: { vally_u32 max_day=month_days(clock_time.year,clock_time.month); clock_time.day=(vally_u8)(clock_time.day==1&&step<0?max_day:clock_time.day>=max_day&&step>0?1:clock_time.day+step); break; }
                    case 3: clock_time.hour=(vally_u8)(clock_time.hour==0&&step<0?23:clock_time.hour==23&&step>0?0:clock_time.hour+step); break;
                    case 4: clock_time.minute=(vally_u8)(clock_time.minute==0&&step<0?59:clock_time.minute==59&&step>0?0:clock_time.minute+step); break;
                    case 5: clock_time.second=(vally_u8)(clock_time.second==0&&step<0?59:clock_time.second==59&&step>0?0:clock_time.second+step); break;
                }
                vally_u32 max_day=month_days(clock_time.year,clock_time.month);
                if(clock_time.day>max_day)clock_time.day=(vally_u8)max_day;
                clock_dirty=1;clock_status=0;
            } else if (key == VALLY_KEY_ENTER && clock_valid) {
                clock_time.timezone=region_offset(region_index);
                clock_status=efi_set_time(&clock_time)?1:2;
                clock_valid=efi_get_time(&clock_time);
                clock_dirty=0;clock_second=timer_milliseconds()/1000;
            } else {
                KERNEL_IDLE_HALT();continue;
            }
        } else if (page == 11) {
            if(key==VALLY_KEY_ESCAPE){page=power_return_page;login_options_active=0;}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)
                power_selected=(power_selected+(key==VALLY_KEY_UP?2:1))%3;
            else if(key==VALLY_KEY_ENTER){
                if(power_selected==0){
                    page=user_exists?19:4;login_options_active=0;login_length=0;selected_user=0;
                    for(vally_u32 i=0;i<sizeof(login_password);++i)login_password[i]=0;
                }else{
                    if(notepad_status==0)notepad_status=save_notepad_file()?1:2;
                    static const char log_restart[]="POWER: restart requested\n";
                    static const char log_shutdown[]="POWER: shutdown requested\n";
                    fs_append("","SYSTEM.LOG",power_selected==1?log_restart:log_shutdown,
                              power_selected==1?sizeof(log_restart)-1:sizeof(log_shutdown)-1);
                    power_status=0;efi_reset_system(power_selected==1?0:2);power_status=1;page=11;
                }
            }else {KERNEL_IDLE_HALT();continue;}
        } else if(page==18){
            if(key==VALLY_KEY_ESCAPE){page=quick_return_page;if(login_options_active){theme_index=quick_original_theme;login_options_active=0;}}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)
                quick_selected=(quick_selected+(key==VALLY_KEY_UP?2:1))%3;
            else if(key==VALLY_KEY_LEFT||key==VALLY_KEY_RIGHT){
                if(quick_selected==1)theme_index=(theme_index+(key==VALLY_KEY_RIGHT?1:KERNEL_THEME_COUNT-1))%KERNEL_THEME_COUNT;
                quick_status=0;
            }else if(key==VALLY_KEY_ENTER&&quick_selected==1){
                if(login_options_active)quick_status=1;
                else{quick_status=efi_save_theme(theme_index)?1:0;if(quick_status)saved_theme_index=theme_index;}
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if(page==13){
            if(key==VALLY_KEY_ESCAPE)page=0;
            else if(key==VALLY_KEY_LEFT){if(prompt_cursor)--prompt_cursor;}
            else if(key==VALLY_KEY_RIGHT){if(prompt_cursor<prompt_length)++prompt_cursor;}
            else if(key==VALLY_KEY_HOME)prompt_cursor=0;
            else if(key==VALLY_KEY_END)prompt_cursor=prompt_length;
            else if(key==VALLY_KEY_BACKSPACE&&prompt_cursor){for(vally_u32 j=prompt_cursor;j<prompt_length;++j)prompt_line[j-1]=prompt_line[j];--prompt_cursor;--prompt_length;prompt_line[prompt_length]=0;}
            else if(key==VALLY_KEY_DELETE&&prompt_cursor<prompt_length){for(vally_u32 j=prompt_cursor;j<prompt_length;++j)prompt_line[j]=prompt_line[j+1];--prompt_length;prompt_line[prompt_length]=0;}
            else if(key==VALLY_KEY_ENTER){
                if(command_equal(prompt_line,"REBOOT")){if(notepad_status==0)notepad_status=save_notepad_file()?1:2;efi_reset_system(0);copy_text(prompt_output,"RESET REQUEST RETURNED",sizeof(prompt_output));}
                else if(command_equal(prompt_line,"OFF")||command_equal(prompt_line,"SHUTDOWN")){if(notepad_status==0)notepad_status=save_notepad_file()?1:2;efi_reset_system(2);copy_text(prompt_output,"SHUTDOWN FAILED - INPUT RESTORED",sizeof(prompt_output));}
                else execute_prompt_command(prompt_line,saved_user.username,fs_current_directory,prompt_output,sizeof(prompt_output));
                prompt_history_record(prompt_line,prompt_output);
                prompt_length=0;prompt_cursor=0;prompt_line[0]=0;prompt_output_changed=1;
            }else if(key==VALLY_KEY_UP){
                prompt_history_recall(-1,prompt_line,&prompt_length,sizeof(prompt_line));prompt_cursor=prompt_length;prompt_output_changed=1;
            }else if(key==VALLY_KEY_DOWN){
                prompt_history_recall(1,prompt_line,&prompt_length,sizeof(prompt_line));prompt_cursor=prompt_length;prompt_output_changed=1;
            }else if(character&&prompt_length<sizeof(prompt_line)-1){
                for(vally_u32 j=prompt_length;j>prompt_cursor;--j)prompt_line[j]=prompt_line[j-1];
                prompt_line[prompt_cursor++]=character;++prompt_length;prompt_line[prompt_length]=0;
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 12) {
            if(key==VALLY_KEY_ESCAPE)page=0;
            else {KERNEL_IDLE_HALT();continue;}
        } else if (page == 15) {
            if(calendar_editing){
                if(key==VALLY_KEY_ESCAPE){calendar_editing=0;calendar_event_length=0;calendar_event_text[0]=0;}
                else if(key==VALLY_KEY_BACKSPACE&&calendar_event_length){calendar_event_text[--calendar_event_length]=0;calendar_input_only=1;}
                else if(key==VALLY_KEY_ENTER){
                    vally_u32 date=calendar_date_key(calendar_year,calendar_month,calendar_day);
                    int at=find_calendar_event(calendar_events,calendar_event_count,date);
                    int can_save=1;
                    if(!calendar_event_length){
                        if(at>=0){for(vally_u32 i=(vally_u32)at;i+1<calendar_event_count;++i)calendar_events[i]=calendar_events[i+1];--calendar_event_count;}
                    }else if(at>=0){
                        copy_text(calendar_events[at].title,calendar_event_text,sizeof(calendar_events[at].title));
                    }else if(calendar_event_count<VALLY_CALENDAR_EVENT_CAPACITY){
                        calendar_events[calendar_event_count].date_key=date;
                        copy_text(calendar_events[calendar_event_count].title,calendar_event_text,sizeof(calendar_events[calendar_event_count].title));
                        ++calendar_event_count;
                    }else {calendar_status=2;can_save=0;}
                    if(can_save)calendar_status=efi_save_calendar_events(calendar_events,calendar_event_count)?1:2;
                    calendar_editing=0;calendar_event_length=0;
                }else if(character&&calendar_event_length<VALLY_CALENDAR_TITLE_CAPACITY-1){
                    calendar_event_text[calendar_event_length++]=character;calendar_event_text[calendar_event_length]=0;calendar_input_only=1;
                }
            }else if(key==VALLY_KEY_ESCAPE)page=0;
            else if(key==VALLY_KEY_LEFT||key==VALLY_KEY_RIGHT){
                if(key==VALLY_KEY_LEFT){if(calendar_month==1){calendar_month=12;if(calendar_year>1900)--calendar_year;}else --calendar_month;}
                else {if(calendar_month==12){calendar_month=1;++calendar_year;}else ++calendar_month;}
                if(calendar_day>month_days(calendar_year,calendar_month))calendar_day=month_days(calendar_year,calendar_month);
                calendar_status=0;
            }else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){
                vally_u32 days=month_days(calendar_year,calendar_month);
                calendar_day=key==VALLY_KEY_UP?(calendar_day<=1?days:calendar_day-1):(calendar_day>=days?1:calendar_day+1);
                calendar_status=0;
            }else if(key==VALLY_KEY_ENTER||character=='n'||character=='N'){
                int at=find_calendar_event(calendar_events,calendar_event_count,calendar_date_key(calendar_year,calendar_month,calendar_day));
                calendar_event_text[0]=0;calendar_event_length=0;
                if(at>=0){copy_text(calendar_event_text,calendar_events[at].title,sizeof(calendar_event_text));while(calendar_event_text[calendar_event_length])++calendar_event_length;}
                calendar_editing=1;calendar_status=0;
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 16) {
            char *value=calc_operand?calc_right:calc_left;
            vally_u32 length=0;while(value[length])++length;
            if(key==VALLY_KEY_ESCAPE)page=0;
            else if(key==VALLY_KEY_TAB){calc_operand=1-calc_operand;calc_result[0]=0;}
            else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){
                calc_operation=(calc_operation+(key==VALLY_KEY_UP?3:1))%4;calc_result[0]=0;
            }else if(character=='c'||character=='C'){calc_left[0]=calc_right[0]=calc_result[0]=0;calc_operand=0;calc_operation=0;}
            else if((character=='+'||character=='-'||character=='*'||character=='/')&&!calc_operand){
                calc_operation=character=='+'?0:character=='-'?1:character=='*'?2:3;calc_operand=1;calc_result[0]=0;
            }else if(key==VALLY_KEY_BACKSPACE&&length){value[--length]=0;calc_result[0]=0;}
            else if(character>='0'&&character<='9'&&length<9){
                value[length++]=character;value[length]=0;calc_result[0]=0;
            }else if(key==VALLY_KEY_ENTER){
                vally_u64 left=parse_decimal(calc_left),right=parse_decimal(calc_right),answer=0;
                calc_result[0]=0;
                if(calc_operation==3&&!right)copy_text(calc_result,"DIVISION BY ZERO",sizeof(calc_result));
                else if(!process_calculate(calc_operation,left,right,&answer))copy_text(calc_result,"SERVICE UNAVAILABLE",sizeof(calc_result));
                else if(calc_operation==1&&right>left){calc_result[0]='-';append_value(calc_result,1,right-left);}
                if(!calc_result[0])append_value(calc_result,0,answer);
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 17) {
            if(key==VALLY_KEY_ESCAPE){
                if(notepad_status==0)notepad_status=save_notepad_file()?1:2;
                if(notepad_status!=2){if(notepad_process)process_close(notepad_process);notepad_process=0;page=0;}
            }else if(key==VALLY_KEY_OPTIONS)notepad_status=save_notepad_file()?1:2;
            else{
                vally_u32 action=key==VALLY_KEY_BACKSPACE?2:key==VALLY_KEY_DELETE?3:
                    key==VALLY_KEY_LEFT?4:key==VALLY_KEY_RIGHT?5:key==VALLY_KEY_HOME?6:key==VALLY_KEY_END?7:
                    (key==VALLY_KEY_ENTER||character)?1:0;
                if(action){
                    if(!notepad_process)notepad_process=process_editor_start(notepad_content,notepad_length);
                    int ok=notepad_process&&process_editor_event(notepad_process,action,key==VALLY_KEY_ENTER?'\n':character,
                        notepad_content,sizeof(notepad_content),&notepad_length,&notepad_cursor);
                    if(!ok){
                        if(notepad_process)process_close(notepad_process);
                        notepad_process=process_editor_start(notepad_content,notepad_length);
                        ok=notepad_process&&process_editor_event(notepad_process,action,key==VALLY_KEY_ENTER?'\n':character,
                            notepad_content,sizeof(notepad_content),&notepad_length,&notepad_cursor);
                    }
                    notepad_runtime_error=!ok;
                    if(ok&&action<=3)notepad_status=0;
                }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
            }
        } else if (page == 24) {
            if(key==VALLY_KEY_ESCAPE){camera_stop();camera_status=0;page=0;}
            else if(character=='c'||character=='C'){
                camera_request();camera_status=0;camera_usb_found=0;camera_video_info=(vally_uvc_info){0};
                camera_host_types=usb_host_types();
                xhci_probe(&camera_xhci);
                (void)usb_ohci_scan();
                for(unsigned i=0;i<usb_ohci_count();++i){
                    vally_usb_device d;if(usb_ohci_device(i,&d)&&d.interface_class==0x0e){
                        camera_usb_found=1;camera_video_info=d.video;
                    }
                }
            }
            else if(character=='t'||character=='T'){camera_test_pattern();camera_status=0;}
            else if(character=='x'||character=='X'){camera_stop();camera_status=0;}
            else if(character=='s'||character=='S'){
                char photo_name[VALLY_FS_NAME_CAPACITY];
                camera_status=choose_new_filename("DOCUMENTS","CAMERA","BMP",photo_name,sizeof(photo_name))&&
                    camera_save("DOCUMENTS",photo_name)?(camera_saved_scaled()?3:1):2;
            }
            else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 14) {
            if(key==VALLY_KEY_ESCAPE){audio_stop();page=0;}
            else if(character=='r'||character=='R'){media_status=audio_record()?0:2;}
            else if(character=='p'||character=='P'){
                int ok=audio_state()==AUDIO_READY?audio_play_recording():(media_name[0]&&audio_play(media_dir,media_name));
                media_status=ok?0:2;
            }
            else if(character=='x'||character=='X'){audio_stop();media_status=0;}
            else if(character=='t'||character=='T'){media_status=audio_test_tone()?0:2;}
            else if(character=='s'||character=='S'){
                if(audio_state()==AUDIO_RECORDING)audio_stop();
                char recording_name[VALLY_FS_NAME_CAPACITY];
                if(choose_new_filename("DOCUMENTS","RECORD","WAV",recording_name,sizeof(recording_name))&&audio_save("DOCUMENTS",recording_name)){
                    copy_text(media_name,recording_name,sizeof(media_name));copy_text(media_dir,"DOCUMENTS",sizeof(media_dir));media_status=audio_saved_preview()?3:1;
                }else media_status=2;
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 6) {
            if(context_customizing&&selected_setting==11){
                if(key==VALLY_KEY_ESCAPE){context_customizing=0;save_status=0;}
                else if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)context_option=(context_option+(key==VALLY_KEY_UP?11:1))%12;
                else if(key==VALLY_KEY_ENTER){context_mask^=1U<<context_option;save_status=context_save()?1:2;}
                else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
            }else if (key == VALLY_KEY_ESCAPE) { page = settings_return_page; save_status = 0; }
            else if (key == VALLY_KEY_UP || key == VALLY_KEY_DOWN) {
                selected_setting=settings_step(selected_setting,key==VALLY_KEY_UP?-1:1);save_status=0;
            } else if(key==VALLY_KEY_LEFT||key==VALLY_KEY_RIGHT||key==VALLY_KEY_TAB){
                vally_u32 g=settings_group(selected_setting);
                selected_setting=settings_items[(g+(key==VALLY_KEY_LEFT?4:1))%5][0];save_status=0;
            } else if (key == VALLY_KEY_ENTER) {
                if (selected_setting == 0) {
                    theme_index=(theme_index+1)%KERNEL_THEME_COUNT;
                    save_status=efi_save_theme(theme_index)?1:2;
                    if(save_status==1)saved_theme_index=theme_index;
                }
                else if (selected_setting == 1) {
                    ui_language = 1 - ui_language; save_status = efi_save_language(ui_language) ? 1 : 2;
                } else if (selected_setting == 2) {
                    page=10;clock_field=0;clock_status=0;clock_dirty=0;
                    clock_valid=efi_get_time(&clock_time);clock_second=timer_milliseconds()/1000;
                } else if (selected_setting == 3) {
                    region_index=(region_index+1)%3;
                    save_status=efi_save_region(region_index)?1:2;
                    if(efi_get_time(&clock_time)){
                        clock_time.timezone=region_offset(region_index);
                        if(!efi_set_time(&clock_time))save_status=2;
                    }
                } else if(selected_setting==4) {
                    performance_profile=(performance_profile+1)%3;timer_set_frequency(vems_timer_rate(performance_profile,0,1));
                    save_status=efi_save_performance(performance_profile)?1:2;cpu_sample_ticks=timer_ticks();cpu_sample_idle_ticks=timer_idle_ticks();task_second=~0ULL;
                }else if(selected_setting==5){
                    if(user_count&&command_equal(saved_user.username,users[0].username)){selected_user=0;user_status=0;page=20;}
                    else save_status=3;
                }else if(selected_setting==6){info_return_page=6;page=2;}
                else if(selected_setting==7){flush_ui_log();log_view_file=0;log_view_offset=~0U;page=22;}
                else if(selected_setting==8){task_tab=0;task_selected=task_confirm=task_message=0;task_second=~0ULL;page=7;}
                else if(selected_setting==12){focus_application(24,&page,boot_info);window_focus_changed=1;}
                else if(selected_setting==13){focus_application(14,&page,boot_info);window_focus_changed=1;}
                else if(selected_setting==14){
                    vally_u32 next=1-reduced_motion;char value=(char)next;
                    if(fs_write("","ACCESS.CFG",&value,1)==1){reduced_motion=next;save_status=1;}else save_status=2;
                }
                else if(selected_setting==11){context_customizing=1;context_option=0;save_status=0;}
                else if(selected_setting==9){page=12;}
                else if(selected_setting==15){page=23;}
                else if(selected_setting==16){page=16;}
                else if(selected_setting==17){page=15;}
                else if(selected_setting==18){page=13;}
                else if(selected_setting==19){page=17;}
                else if(selected_setting==20){page=5;}
                else if(selected_setting==21){page=25;update_client_select_channel(update_channel);}
                else{fs_current_directory[0]=0;fs_selected=0;documents_status=0;page=9;}
                if(page!=6&&page!=1)settings_child_page=page;
            } else {
                KERNEL_IDLE_HALT();
                continue;
            }
        } else if(page==2){
            if(key==VALLY_KEY_ESCAPE){page=info_return_page;info_return_page=0;}
            else{KERNEL_IDLE_HALT();continue;}
        } else if (page == 8) {
            if (key == VALLY_KEY_ESCAPE) { page=page_before_start;page_before_start=0;start_menu_page=0; }
            else if (key == VALLY_KEY_UP || key == VALLY_KEY_DOWN)
                start_selected = (start_selected + (key == VALLY_KEY_UP ?
                    ((boot_info->framebuffer.height>=400?9:start_menu_page?4:6)-1) : 1)) %
                    (boot_info->framebuffer.height>=400?9:start_menu_page?4:6);
            else if (key == VALLY_KEY_ENTER) {
                if(boot_info->framebuffer.height<400&&!start_menu_page&&start_selected==5){
                    start_menu_page=1;start_selected=0;
                    RENDER_ACTIVE_WINDOW();
                    continue;
                }
                vally_u32 app_index=boot_info->framebuffer.height>=400?(start_selected==7?9:start_selected==8?7:start_selected):
                    start_menu_page?(start_selected<2?start_selected+5:start_selected==2?9:7):start_selected;
                if(boot_info->framebuffer.height>=400&&app_index==7){
                    power_return_page=0;power_selected=0;page=11;
                    draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);continue;
                }
                vally_u32 old_page=page_before_start,old_x=app_window_x,old_y=app_window_y;
                vally_u32 old_width=app_window_width,old_height=app_window_height;
                if(boot_info->framebuffer.height<400&&start_menu_page&&app_index==7){start_menu_page=0;start_selected=0;RENDER_ACTIVE_WINDOW();continue;}
                vally_u32 target_page=app_index==0?17:app_index==1?9:app_index==2?6:app_index==3?15:
                       app_index==4?16:app_index==5?23:app_index==6?14:app_index==9?24:0;
                int shown_index=visible_window_index(target_page);
                if(shown_index>=0){
                    page=old_page;visible_swap_active((vally_u32)shown_index,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                }else if(target_page==old_page){
                    page=target_page;
                }else{
                    page=target_page;
                    int minimized_index=find_minimized_window(page);
                    if(minimized_index>=0){
                        app_window_x=minimized_x[minimized_index];app_window_y=minimized_y[minimized_index];
                        app_window_width=minimized_width[minimized_index];app_window_height=minimized_height[minimized_index];
                        remove_minimized_window((vally_u32)minimized_index);
                    }else{
                        open_window_geometry(page,boot_info);
                        if(is_window_app(old_page)&&!saved_window_valid[page]){
                            vally_u32 shift=(visible_count+1)*20;
                            vally_u32 max_x=boot_info->framebuffer.width-app_window_width;
                            vally_u32 max_y=boot_info->framebuffer.height-VALLY_TASKBAR_HEIGHT-app_window_height;
                            app_window_x=app_window_x+shift<max_x?app_window_x+shift:max_x;
                            app_window_y=app_window_y+shift<max_y?app_window_y+shift:max_y;
                        }
                    }
                    if(is_window_app(old_page)){
                        if(visible_count<VISIBLE_WINDOW_LIMIT)visible_store(old_page,old_x,old_y,old_width,old_height);
                        else minimize_window(old_page,old_x,old_y,old_width,old_height);
                    }
                }
                if(is_window_app(page))restore_window_state(page);
                if(page==23&&page!=old_page){browser_editing=1;browser_scroll=0;if(!browser_address[0])copy_text(browser_address,"https://",sizeof(browser_address));}
                if (page == 7) { task_second = ~0ULL; cpu_sample_ticks = timer_ticks(); cpu_sample_idle_ticks = timer_idle_ticks(); }
                if(page==15&&page!=old_page){calendar_valid=efi_get_time(&calendar_time);if(calendar_valid){calendar_year=calendar_time.year;calendar_month=calendar_time.month;calendar_day=calendar_time.day;}}
                page_before_start=0;start_menu_page=0;
                if (page == 6) settings_return_page = 0;
            } else {
                KERNEL_IDLE_HALT(); continue;
            }
        } else if (page == 7) {
            vally_u32 count=task_window_count();
            if(key==VALLY_KEY_ESCAPE)page=0;
            else if(key==VALLY_KEY_TAB){task_tab=(task_tab+1)%3;task_confirm=task_message=0;}
            else if(task_tab==2&&(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)){
                process_selected=(process_selected+(key==VALLY_KEY_UP?VALLY_PROCESS_COUNT-1:1))%VALLY_PROCESS_COUNT;
                task_confirm=0;
            }else if(task_tab==2&&(character=='k'||character=='K'||key==VALLY_KEY_DELETE)){
                if(task_confirm==process_selected+1){(void)process_terminate(process_selected+1);task_confirm=0;}
                else task_confirm=process_selected+1;
            }
            else if(task_tab==2&&(character=='r'||character=='R')){(void)process_start_demo();}
            else if(task_tab==2&&(character=='x'||character=='X')){process_stop_all();}
            else if(task_tab==1&&count&&(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)){
                task_selected=(task_selected+(key==VALLY_KEY_UP?count-1:1))%count;
                task_confirm=task_message=0;
            }else if(task_tab==1&&count&&(key==VALLY_KEY_ENTER||key==VALLY_KEY_DELETE||
                     character=='f'||character=='F'||character=='m'||character=='M'||character=='c'||character=='C')){
                int minimized=0;vally_u32 index=0;
                if(task_window_at(task_selected,&minimized,&index)){
                    vally_u32 target=minimized?minimized_pages[index]:visible_pages[index];
                    if(key==VALLY_KEY_ENTER||character=='f'||character=='F'||
                       ((character=='m'||character=='M')&&minimized)){
                        if(minimized)activate_minimized_window(index,&page);
                        else visible_swap_active(index,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
                        window_focus_changed=1;task_confirm=task_message=0;
                    }else if(character=='m'||character=='M'){
                        if(minimized_count>=MINIMIZED_WINDOW_LIMIT)task_message=1;
                        else{
                            vally_u32 x=visible_x[index],y=visible_y[index],w=visible_width[index],h=visible_height[index];
                            visible_remove(index);minimize_window(target,x,y,w,h);task_message=0;
                        }
                        task_confirm=0;
                    }else if(task_confirm!=target+1){task_confirm=target+1;task_message=0;}
                    else{
                        int can_close=1;
                        if(target==17&&notepad_status==0){notepad_status=save_notepad_file()?1:2;can_close=notepad_status==1;}
                        if(can_close){
                            if(target==17&&notepad_process){process_close(notepad_process);notepad_process=0;}
                            if(target==6)context_customizing=0;
                            if(target==14)audio_stop();
                            if(target==24)camera_stop();
                            if(minimized)remove_minimized_window(index);else visible_remove(index);
                            if(target==21){password_wipe(new_password,sizeof(new_password));password_wipe(confirm_password,sizeof(confirm_password));}
                        }
                        task_message=!can_close;task_confirm=0;
                    }
                    count=task_window_count();if(task_selected>=count)task_selected=count?count-1:0;
                }
            }else {KERNEL_IDLE_HALT();continue;}
        } else if (page == 9) {
            static vally_fs_entry listed[32];vally_u32 count=fs_list(fs_current_directory,listed,32);
            if(fs_selected>=count)fs_selected=0;
            if(fs_context&&key==VALLY_KEY_ESCAPE)fs_context=0;
            else if(fs_context&&(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN))
                fs_context_selected=(fs_context_selected+(key==VALLY_KEY_UP?7:1))%8;
            else if(fs_context&&key==VALLY_KEY_ENTER){
                vally_u32 action=fs_context_selected;fs_context=0;documents_status=0;
                if(action==0){
                    if(listed[fs_selected].is_directory){
                        copy_text(fs_current_directory,fs_context_name,sizeof(fs_current_directory));fs_selected=0;
                    }else{
                        documents_status=explorer_open(fs_current_directory,fs_context_name,&page,boot_info);
                        window_focus_changed=page!=9;
                    }
                }
                else if(action==1||action==2){explorer_copy(fs_current_directory,fs_context_name,action);documents_status=1;}
                else if(action==3)documents_status=explorer_clipboard(fs_current_directory)?1:2;
                else if(action==4&&!command_equal(fs_current_directory,"$TRASH")){
                    copy_text(note_draft,fs_context_name,sizeof(note_draft));note_length=0;
                    while(note_draft[note_length])++note_length;note_editing=3;
                }else if(action==5)documents_status=fs_delete(fs_current_directory,fs_context_name)?1:2;
                else if(action==6)documents_status=fs_restore(fs_context_name)?1:2;
                else if(action==7)documents_status=fs_restore_version(fs_current_directory,fs_context_name)?1:2;
                else documents_status=2;
                if(action!=0)key=VALLY_KEY_NONE;
            }else if(key==VALLY_KEY_ESCAPE){
                if(fs_current_directory[0])documents_go_parent(fs_current_directory,&fs_selected,&opened_length,&documents_status);
                else page=0;
            }else if(!note_editing&&key==VALLY_KEY_BACKSPACE&&fs_current_directory[0])
                documents_go_parent(fs_current_directory,&fs_selected,&opened_length,&documents_status);
            else if(!note_editing&&(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN)){
                if(count)fs_selected=(fs_selected+(key==VALLY_KEY_UP?count-1:1))%count;
                documents_status=0;
            }else if(!note_editing&&(key==VALLY_KEY_COPY||key==VALLY_KEY_CUT)){
                if(count){explorer_copy(fs_current_directory,listed[fs_selected].name,key==VALLY_KEY_COPY?1:2);documents_status=1;}
            }else if(!note_editing&&key==VALLY_KEY_PASTE)documents_status=explorer_clipboard(fs_current_directory)?1:2;
            else if(!note_editing&&(character=='t'||character=='T')){
                copy_text(fs_current_directory,"$TRASH",sizeof(fs_current_directory));fs_selected=0;documents_status=0;
            }else if(!note_editing&&(character=='n'||character=='N')){
                note_editing=1;note_length=0;note_draft[0]=0;documents_status=0;
            }else if(!note_editing&&(character=='m'||character=='M')){
                note_editing=2;note_length=0;note_draft[0]=0;documents_status=0;
            }else if(!note_editing&&(character=='r'||character=='R')){
                if(count&&!command_equal(fs_current_directory,"$TRASH")){
                    copy_text(fs_context_name,listed[fs_selected].name,sizeof(fs_context_name));
                    copy_text(note_draft,fs_context_name,sizeof(note_draft));note_length=0;
                    while(note_draft[note_length])++note_length;note_editing=3;documents_status=0;
                }
            }else if(note_editing&&character&&note_length<(note_editing==1?sizeof(note_draft)-1:VALLY_FS_NAME_CAPACITY-1)){
                note_draft[note_length++]=character;note_draft[note_length]=0;
            }else if(note_editing&&key==VALLY_KEY_BACKSPACE&&note_length)note_draft[--note_length]=0;
            else if(note_editing&&key==VALLY_KEY_ESCAPE)note_editing=0;
            else if(note_editing&&key==VALLY_KEY_ENTER){
                if(note_editing==1){
                    char new_note_name[VALLY_FS_NAME_CAPACITY];
                    if(!choose_new_filename(fs_current_directory,"NOTE","TXT",new_note_name,sizeof(new_note_name)))documents_status=2;
                    else documents_status=fs_write(fs_current_directory,new_note_name,note_draft,note_length)==note_length?1:2;
                    if(documents_status==1&&!fs_is_disk_backed()&&command_equal(fs_current_directory,"DOCUMENTS"))
                        documents_status=efi_save_note(note_draft,note_length)?3:2;
                }else if(note_editing==2)documents_status=fs_create_directory(fs_current_directory,note_draft)?1:2;
                else documents_status=fs_rename(fs_current_directory,fs_context_name,note_draft)?1:2;
                note_editing=0;if(documents_status==1)fs_selected=0;
            }else if(!note_editing&&key==VALLY_KEY_ENTER&&count){
                if(listed[fs_selected].is_directory){
                    copy_text(fs_current_directory,listed[fs_selected].name,sizeof(fs_current_directory));
                    fs_selected=0;documents_status=0;
                }else{
                    documents_status=explorer_open(fs_current_directory,listed[fs_selected].name,&page,boot_info);
                    window_focus_changed=page!=9;
                }
            }else if(!character&&key==VALLY_KEY_NONE){KERNEL_IDLE_HALT();continue;}
        } else if (page == 0) {
            static vally_fs_entry desktop_keys[16];
            vally_u32 desktop_count=fs_list("DESKTOP",desktop_keys,16)+4;
            if(key==VALLY_KEY_UP||key==VALLY_KEY_DOWN){
                if(desktop_count){if(selected_menu>=desktop_count)selected_menu=0;
                    else selected_menu=(selected_menu+(key==VALLY_KEY_UP?desktop_count-1:1))%desktop_count;}
            }else if(key==VALLY_KEY_ENTER&&desktop_count){
                if(selected_menu>=desktop_count)selected_menu=0;
                desktop_activate(selected_menu,&page,boot_info,fs_current_directory,&fs_selected,&documents_status);
                window_focus_changed=1;
            }else if(character=='w'||character=='W'){
                wallpaper_index^=1U;
                char wallpaper_saved=(char)wallpaper_index;
                (void)fs_write("","WALLPAPER.CFG",&wallpaper_saved,1);
            }else if(key==VALLY_KEY_OPTIONS){
                settings_return_page=0;page=6;save_status=0;
            }else if(!character&&key==VALLY_KEY_NONE&&!mouse_updated){KERNEL_IDLE_HALT();continue;
            }else if(key!=VALLY_KEY_NONE&&key!=VALLY_KEY_ESCAPE){
                KERNEL_IDLE_HALT();continue;
            }
        } else if (page == 1) {
            if (key == VALLY_KEY_LEFT || key == VALLY_KEY_UP) {
                theme_index = (theme_index + KERNEL_THEME_COUNT - 1) % KERNEL_THEME_COUNT;
                save_status = 0;
            } else if (key == VALLY_KEY_RIGHT || key == VALLY_KEY_DOWN) {
                theme_index = (theme_index + 1) % KERNEL_THEME_COUNT;
                save_status = 0;
            } else if (key == VALLY_KEY_ENTER) {
                save_status = efi_save_theme(theme_index) ? 1 : 2;
                if (save_status == 1) saved_theme_index = theme_index;
            } else if (key == VALLY_KEY_ESCAPE) {
                theme_index = saved_theme_index;
                save_status = 0;
                page = appearance_return_page;
            } else {
                KERNEL_IDLE_HALT();
                continue;
            }
        } else if (key == VALLY_KEY_ESCAPE) {
            page = 0;
        } else {
            KERNEL_IDLE_HALT();
            continue;
        }

        if(page_before_input!=page){
            if(is_window_app(page)&&!performance_profile&&!reduced_motion&&!login_options_active){
                window_animation_start=timer_milliseconds();window_animation_last_frame=window_animation_start;
                window_animation_page=page;window_animation_active=1;
            }else window_animation_active=0;
            if(is_window_app(page_before_input)&&is_window_app(page)&&!window_focus_changed&&!login_options_active)
                open_window_geometry(page,boot_info);
            append_ui_transition(page_before_input,page,key);
        }
        if(page==0&&visible_count){
            visible_promote(visible_count-1,&page,&app_window_x,&app_window_y,&app_window_width,&app_window_height);
        }
        if(is_window_app(page)){
            if(page==13&&page_before_input==13&&!mouse_updated&&!prompt_output_changed)
                draw_prompt_input(&app_window_view,&kernel_themes[theme_index],prompt_line,prompt_cursor,1);
            else if(page==15&&page_before_input==15&&!mouse_updated&&calendar_input_only)
                draw_calendar_editor_line(&app_window_view,&kernel_themes[theme_index],calendar_event_text);
            else RENDER_ACTIVE_WINDOW();
        }else if(page==19){
            draw_user_selection(boot_info,&kernel_themes[theme_index],users,user_count,selected_user);
        }else if(page==20){
            draw_user_manager(boot_info,&kernel_themes[theme_index],users,user_count,selected_user,user_status);
        }else if(page==21){
            draw_password_change(boot_info,&kernel_themes[theme_index],new_password,confirm_password,password_field,user_status);
        }else if(page==22){
            prepare_window_view(boot_info);draw_window_frame(boot_info,&kernel_themes[theme_index],page);
            draw_logs(&app_window_view,&kernel_themes[theme_index],log_view_file,&log_view_offset);
        }else if(page==3){
            draw_login(boot_info,&kernel_themes[theme_index],saved_user.username,login_length,login_status,first_screen_ticks);
        }else if(page==4){
            draw_setup(boot_info,&kernel_themes[theme_index],setup_username,setup_password,setup_confirmation,setup_field,setup_status,first_screen_ticks);
        }else if(page==8){
            RENDER_ACTIVE_WINDOW();
        }else if(page==11){
            draw_power_options(boot_info,&kernel_themes[theme_index],power_selected);
        }else if(page==18){
            draw_quick_settings(boot_info,&kernel_themes[theme_index],theme_index,quick_selected,quick_status);
        }else if(page!=0||page_before_input!=page||key!=VALLY_KEY_NONE){
            draw_desktop(boot_info,&kernel_themes[theme_index],selected_menu,saved_user.username);
        }
    }
}
