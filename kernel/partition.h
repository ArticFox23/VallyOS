#ifndef VALLY_PARTITION_H
#define VALLY_PARTITION_H
#include "boot_info.h"
#define VALLY_PARTITION_LIMIT 128
typedef struct { vally_u64 first_lba, sector_count; vally_u8 type_guid[16]; } vally_partition;
typedef enum { VALLY_PARTITION_SCAN_ERROR=-1, VALLY_PARTITION_SCAN_NONE=0, VALLY_PARTITION_SCAN_GPT=1 } vally_partition_scan_result;
/* Read-only GPT validation: this module never changes partition metadata. */
vally_partition_scan_result partition_scan(void);
vally_u32 partition_count(void);
int partition_get(vally_u32 index, vally_partition *out);
int partition_find_vally_data(vally_partition *out);
#endif
