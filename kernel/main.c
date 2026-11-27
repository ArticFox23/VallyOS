#include "boot_info.h"

static void halt_cpu(void) {
    for (;;) {
        __asm__ volatile ("hlt");
    }
}

void kernel_main(const vally_boot_info *boot_info) {
    if (boot_info == 0 ||
        boot_info->magic != VALLY_BOOT_INFO_MAGIC ||
        boot_info->version != VALLY_BOOT_INFO_VERSION ||
        boot_info->structure_size < sizeof(vally_boot_info)) {
        halt_cpu();
    }

    /*
     * The kernel entry contract is in place. Hardware setup and the
     * framebuffer console will be added before this is launched.
     */
    halt_cpu();
}
