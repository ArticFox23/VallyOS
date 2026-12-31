#include "ide_disk.h"

#define IDE_DATA 0x1f0
#define IDE_ERROR 0x1f1
#define IDE_FEATURE 0x1f1
#define IDE_SECTOR_COUNT 0x1f2
#define IDE_LBA_LOW 0x1f3
#define IDE_LBA_MID 0x1f4
#define IDE_LBA_HIGH 0x1f5
#define IDE_DRIVE 0x1f6
#define IDE_STATUS 0x1f7
#define IDE_COMMAND 0x1f7
#define IDE_ALT_STATUS 0x3f6
#define IDE_CONTROL 0x3f6
#define ATA_CMD_IDENTIFY 0xec
#define ATA_CMD_READ 0x20
#define ATA_CMD_WRITE 0x30
#define ATA_CMD_FLUSH 0xe7
#define ATA_SR_BSY 0x80
#define ATA_SR_DRQ 0x08
#define ATA_SR_ERR 0x01
#define ATA_SR_DF 0x20
#define ATA_LBA28_LIMIT 0x10000000U

static vally_u32 disk_sector_count;

static vally_u8 in8(vally_u16 port) {
    vally_u8 value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void out8(vally_u16 port, vally_u8 value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static vally_u16 in16(vally_u16 port) {
    vally_u16 value;
    __asm__ volatile ("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void out16(vally_u16 port, vally_u16 value) {
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}

static void ide_delay(void) {
    (void)in8(IDE_ALT_STATUS);
    (void)in8(IDE_ALT_STATUS);
    (void)in8(IDE_ALT_STATUS);
    (void)in8(IDE_ALT_STATUS);
}

static int wait_status(vally_u8 mask, vally_u8 value) {
    for (vally_u32 i = 0; i < 1000000; ++i) {
        vally_u8 status = in8(IDE_STATUS);
        if (status == 0 || status == 0xff || (status & (ATA_SR_ERR | ATA_SR_DF))) return 0;
        if (!(status & ATA_SR_BSY) && (status & mask) == value) return 1;
    }
    return 0;
}

int ide_disk_init(void) {
    disk_sector_count = 0;
    out8(IDE_CONTROL, 0);
    out8(IDE_DRIVE, 0xa0);
    ide_delay();
    out8(IDE_SECTOR_COUNT, 0);
    out8(IDE_LBA_LOW, 0);
    out8(IDE_LBA_MID, 0);
    out8(IDE_LBA_HIGH, 0);
    out8(IDE_COMMAND, ATA_CMD_IDENTIFY);
    ide_delay();

    vally_u8 status = in8(IDE_STATUS);
    if (status == 0 || status == 0xff) return 0;
    for (vally_u32 i = 0; i < 1000000 && (status & ATA_SR_BSY); ++i)
        status = in8(IDE_STATUS);
    if (status == 0 || status == 0xff || (in8(IDE_LBA_MID) | in8(IDE_LBA_HIGH))) return 0;
    if (!wait_status(ATA_SR_DRQ, ATA_SR_DRQ)) return 0;

    vally_u16 identify[256];
    for (vally_u32 i = 0; i < 256; ++i) identify[i] = in16(IDE_DATA);
    if (!(identify[49] & (1U << 9))) return 0;
    disk_sector_count = (vally_u32)identify[60] | ((vally_u32)identify[61] << 16);
    if (!disk_sector_count || disk_sector_count > ATA_LBA28_LIMIT)
        disk_sector_count = ATA_LBA28_LIMIT;
    return 1;
}

vally_u32 ide_disk_sectors(void) {
    return disk_sector_count;
}

static int prepare_lba(vally_u32 lba) {
    if (!disk_sector_count || lba >= disk_sector_count || lba >= ATA_LBA28_LIMIT) return 0;
    out8(IDE_DRIVE, (vally_u8)(0xe0 | ((lba >> 24) & 0x0f)));
    ide_delay();
    out8(IDE_FEATURE, 0);
    out8(IDE_SECTOR_COUNT, 1);
    out8(IDE_LBA_LOW, (vally_u8)lba);
    out8(IDE_LBA_MID, (vally_u8)(lba >> 8));
    out8(IDE_LBA_HIGH, (vally_u8)(lba >> 16));
    return 1;
}

int ide_disk_read_sector(vally_u32 lba, void *sector) {
    if (!sector || !prepare_lba(lba)) return 0;
    out8(IDE_COMMAND, ATA_CMD_READ);
    if (!wait_status(ATA_SR_DRQ, ATA_SR_DRQ)) return 0;
    vally_u8 *bytes = (vally_u8 *)sector;
    for (vally_u32 i = 0; i < 256; ++i) {
        vally_u16 word = in16(IDE_DATA);
        bytes[i * 2] = (vally_u8)word;
        bytes[i * 2 + 1] = (vally_u8)(word >> 8);
    }
    return wait_status(ATA_SR_BSY | ATA_SR_DRQ, 0);
}

int ide_disk_write_sector_cached(vally_u32 lba, const void *sector) {
    if (!sector || !prepare_lba(lba)) return 0;
    out8(IDE_COMMAND, ATA_CMD_WRITE);
    if (!wait_status(ATA_SR_DRQ, ATA_SR_DRQ)) return 0;
    const vally_u8 *bytes = (const vally_u8 *)sector;
    for (vally_u32 i = 0; i < 256; ++i) {
        vally_u16 word = (vally_u16)bytes[i * 2] | ((vally_u16)bytes[i * 2 + 1] << 8);
        out16(IDE_DATA, word);
    }
    return wait_status(ATA_SR_BSY | ATA_SR_DRQ, 0);
}
int ide_disk_flush(void) {
    if (!disk_sector_count || !wait_status(ATA_SR_BSY | ATA_SR_DRQ, 0)) return 0;
    out8(IDE_COMMAND, ATA_CMD_FLUSH);
    return wait_status(ATA_SR_BSY | ATA_SR_DRQ, 0);
}
int ide_disk_write_sector(vally_u32 lba, const void *sector) {
    return ide_disk_write_sector_cached(lba, sector) && ide_disk_flush();
}
