/*
 * Shared flash layout for the AxxBeam bootloader + application. These addresses
 * are also encoded in the two linker scripts and the build/metadata tool
 * (tools/mkfirmware.py) — keep all three in sync.
 *
 *   0x08000000  Bootloader        pages 0-7   (16 KB, write-protected)
 *   0x08004000  Application        pages 8-58  (102 KB)
 *   0x0801D800  App metadata       page 59     (2 KB)
 *   0x0801E000  User data          pages 60-63 (health/flags/settings/last power)
 */

#ifndef BL_LAYOUT_H
#define BL_LAYOUT_H

#define FLASH_PAGE_BYTES     0x0800U       /* 2 KB */
#define BL_BASE              0x08000000U
#define BL_PAGES             8U            /* pages 0-7 reserved for the bootloader */

#define APP_BASE             0x08004000U   /* page 8 */
#define APP_START_PAGE       8U
#define META_ADDR            0x0801D800U   /* page 59 */
#define META_PAGE            59U
#define APP_MAX_LEN          (META_ADDR - APP_BASE)  /* 102 KB usable for the image */

/* Metadata written by the bootloader after a verified image is stored, and by
 * the build tool for the SWD first-install image. Layout: 4 x uint32 (LE). */
#define APP_META_MAGIC       0xA778B3A5U

typedef struct {
    uint32_t magic;   /* APP_META_MAGIC when a valid image is present */
    uint32_t length;  /* image length in bytes (CRC32 covers [APP_BASE, APP_BASE+length)) */
    uint32_t crc32;   /* standard zlib CRC-32 of the image */
    uint32_t reserved;
} AppMeta;

/* Backup-register slots (survive soft/IWDG reset, cleared on power loss). */
#define BKP_OTA_REQUEST      0   /* TAMP->BKP0R: OTA_REQUEST_MAGIC = enter OTA mode */
#define BKP_BOOT_ATTEMPTS    1   /* TAMP->BKP1R: consecutive boot attempts not yet confirmed */
#define BKP_BOOT_REQUEST     2   /* TAMP->BKP2R: BOOT_REQUEST_* below, written on every boot */
#define BKP_APP_UNREADABLE   3   /* TAMP->BKP3R: APP_UNREADABLE_MAGIC = flash ECC error in the app slot */
#define OTA_REQUEST_MAGIC    0x07A00007U
#define BOOT_REQUEST_MENU    0x3E9B0001U   /* app opens its settings menu */
#define BOOT_REQUEST_NONE    0x3E9B0000U   /* normal start, whatever the button does */
#define APP_UNREADABLE_MAGIC 0xECCDBAD1U

/* A CRC-valid image that keeps resetting before confirming a good boot is
 * treated as broken and traps into OTA mode instead of looping forever. */
#define MAX_BOOT_ATTEMPTS    3

#endif /* BL_LAYOUT_H */
