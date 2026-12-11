// diskio.c
// FatFs low-level disk glue for one SD card on SPI1 (read-only build: FF_FS_READONLY = 1).
// DISCLAIMER: LLM GENERATED BASED ON SAMPLE DISKIO.C

#include "ff.h"
#include "diskio.h"
#include "sd.h"

static DSTATUS card_status = STA_NOINIT;

DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != 0) return STA_NOINIT;
    return card_status;
}

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv != 0) return STA_NOINIT;
    card_status = (sd_init() == 0) ? 0 : STA_NOINIT;
    return card_status;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || count == 0) return RES_PARERR;
    if (card_status & STA_NOINIT) return RES_NOTRDY;

    while (count--) {
        if (sd_read_block((uint32_t)sector, buff) != 0) return RES_ERROR;
        sector++;
        buff += 512;
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    (void)buff;
    if (pdrv != 0) return RES_PARERR;
    if (card_status & STA_NOINIT) return RES_NOTRDY;
    return (cmd == CTRL_SYNC) ? RES_OK : RES_PARERR;  // nothing to flush when read-only
}