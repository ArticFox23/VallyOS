#ifndef VALLY_UPDATE_STAGE_H
#define VALLY_UPDATE_STAGE_H
#include "boot_info.h"
enum { VUS_STAGE_OK=1,VUS_STAGE_NO_KEY=-1,VUS_STAGE_FILES=-2,
       VUS_STAGE_INVALID=-3,VUS_STAGE_STORAGE=-4,VUS_STAGE_MEMORY=-5,VUS_STAGE_OLD=-6 };
/* Verifies manifest, signature and image, writes them to the free update slot on disk
   and marks them as the next boot's trial. Does nothing to the running system. */
int vus_install_package(const vally_u8 *manifest,const vally_u8 *signature,const void *image,vally_u32 size);
/* Same, reading DOCUMENTS/UPDATE.EFI, UPDATE.VUS and UPDATE.SIG (manual sideload). */
int vus_stage_local(void);
/* Called once the new system reached its first screen: makes a trial update permanent. */
int vus_confirm_boot(void);
/* Highest build number that must not be downgraded below. */
vally_u32 vus_minimum_version(void);
/* Version of an update that is staged and waits for a restart, or 0. */
vally_u32 vus_staged_version(void);
int vus_key_available(void);
#endif
