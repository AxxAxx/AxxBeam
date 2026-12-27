/*
 * AxxBeam OTA protocol — the wire contract between the Android app and the lamp
 * bootloader, carried over the RN4871 transparent UART (8N1, 115200) via BLE.
 *
 * This header is the single source of truth for the firmware side. The Android
 * app mirrors these constants in OtaProtocol.java — keep the two in sync.
 *
 * Frame:  SOF | TYPE | LEN_L | LEN_H | PAYLOAD[LEN] | CRC_L | CRC_H
 *   SOF   = 0x7E
 *   TYPE  = one of the OTA_* message types below
 *   LEN   = payload length, little-endian uint16 (0..OTA_MAX_PAYLOAD)
 *   CRC   = CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no xorout)
 *           computed over TYPE, LEN_L, LEN_H and PAYLOAD (little-endian on the wire)
 *
 * The RN4871 injects ASCII status strings (e.g. "%REBOOT%") into the same byte
 * stream; those never start with SOF and, if one happens to, fail the CRC — the
 * receiver's length-based framer resyncs on the next SOF after a timeout.
 *
 * Image CRC used for the whole firmware image is standard CRC-32 (zlib/PKZIP:
 * poly 0x04C11DB7 reflected, init 0xFFFFFFFF, xorout 0xFFFFFFFF) so the app can
 * use java.util.zip.CRC32 and the bootloader a matching software implementation.
 */

#ifndef OTA_PROTOCOL_H
#define OTA_PROTOCOL_H

#define OTA_SOF              0x7E
/* Reported in HELLO. 1 = bootloaders shipped with firmware 4.3-4.5; those from
 * 4.3 and 4.4 cannot write the valid-marker, so an OTA started on them can never
 * complete. 2 = fixed bootloader (firmware 4.6 and later). The wire format is
 * unchanged. */
#define OTA_PROTO_VERSION    2

/* Chunk sizing. DATA payload = 4-byte offset + up to OTA_MAX_CHUNK data bytes.
 * Chunk kept small (<= RN4871 128-byte buffer) for reliable BLE transfer. */
#define OTA_MAX_CHUNK        64
#define OTA_MAX_PAYLOAD      (4 + OTA_MAX_CHUNK)

/* App -> bootloader */
#define OTA_CMD_PING         0x05  /* payload: none. Reply: HELLO */
#define OTA_CMD_START        0x01  /* payload: u32 image_len, u32 image_crc32 (LE) */
#define OTA_CMD_DATA         0x02  /* payload: u32 offset (LE) + data bytes */
#define OTA_CMD_END          0x03  /* payload: none. Triggers verify + activate */
#define OTA_CMD_ABORT        0x04  /* payload: none. Leaves app invalid, stays in BL */

/* Bootloader -> app */
#define OTA_RSP_HELLO        0x83  /* payload: u8 proto_version, u8 app_valid */
#define OTA_RSP_ACK          0x81  /* payload: u32 offset echoed (for DATA), else none */
#define OTA_RSP_NACK         0x82  /* payload: u8 reason (OTA_ERR_*) */
#define OTA_RSP_DONE         0x84  /* payload: none. Verify ok; about to reset into new app */
#define OTA_RSP_ERROR        0x85  /* payload: u8 reason (OTA_ERR_*) */

/* NACK / ERROR reasons */
#define OTA_ERR_BAD_CRC      0x01  /* frame CRC16 mismatch */
#define OTA_ERR_BAD_STATE    0x02  /* command not valid in the current state */
#define OTA_ERR_TOO_BIG      0x03  /* image_len exceeds the app slot */
#define OTA_ERR_BAD_OFFSET   0x04  /* DATA offset not the expected next offset */
#define OTA_ERR_FLASH        0x05  /* flash erase/program failed */
#define OTA_ERR_VERIFY       0x06  /* whole-image CRC32 mismatch after write */
#define OTA_ERR_BAD_LEN      0x07  /* malformed payload length for the type */

#endif /* OTA_PROTOCOL_H */
