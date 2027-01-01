#ifndef VALLY_UPDATE_BOOT_H
#define VALLY_UPDATE_BOOT_H
#include "../boot/uefi/gop.h"
/* Called first thing in efi_main, while UEFI boot services are still available.
   If a signed update image is installed (or a newly staged one is on trial) it is
   verified and started here and this function does not return on success. */
void vus_chain_boot(void *image_handle, efi_system_table *system_table);
/* -1 when running the boot-media kernel, otherwise the update slot (0/1) in use. */
int vus_boot_slot(void);
#endif
