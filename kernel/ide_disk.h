#ifndef VALLY_IDE_DISK_H
#define VALLY_IDE_DISK_H
#include "boot_info.h"

/* Legacy primary IDE channel, master device, ATA LBA28 PIO. */
int ide_disk_init(void);
vally_u32 ide_disk_sectors(void);
int ide_disk_read_sector(vally_u32 lba, void *sector);
int ide_disk_write_sector_cached(vally_u32 lba, const void *sector);
int ide_disk_flush(void);
int ide_disk_write_sector(vally_u32 lba, const void *sector);

#endif
