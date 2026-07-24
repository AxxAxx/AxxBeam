#!/usr/bin/env python3
"""
Package AxxBeam firmware release artifacts.

Produces two files from the built bootloader and application binaries:

  AxxBeam-<ver>.bin        the application image only, loaded at 0x08004000.
                           This is what the phone downloads and flashes over BLE;
                           the bootloader computes/writes the metadata itself.

  AxxBeam-<ver>-full.bin   bootloader + application + a valid metadata marker,
                           a single image flashed once via SWD at 0x08000000 for
                           the first install (or factory programming). Ends before
                           the user-data pages (0x0801E000), so settings/health are
                           preserved.

The metadata marker is a 16-byte record at 0x0801D800 (page 59):
    uint32 magic (0xA778B3A5), uint32 length, uint32 crc32 (zlib), uint32 reserved
The bootloader boots the app only if this marker is present and the CRC matches.

Addresses mirror bl_layout.h — keep them in sync.
"""

import argparse
import zlib

BL_BASE   = 0x08000000
APP_BASE  = 0x08004000
META_ADDR = 0x0801D800
META_MAGIC = 0xA778B3A5
APP_MAX_LEN = META_ADDR - APP_BASE


def u32(v):
    return v.to_bytes(4, "little")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bootloader", required=True, help="bootloader .bin (loads at 0x08000000)")
    ap.add_argument("--app", required=True, help="application .bin (loads at 0x08004000)")
    ap.add_argument("--version", required=True, help="release tag, e.g. v4.3")
    ap.add_argument("--outdir", default=".")
    args = ap.parse_args()

    with open(args.bootloader, "rb") as f:
        bl = f.read()
    with open(args.app, "rb") as f:
        app = f.read()

    if len(bl) > (APP_BASE - BL_BASE):
        raise SystemExit(f"bootloader too large: {len(bl)} > {APP_BASE - BL_BASE}")
    if len(app) > APP_MAX_LEN:
        raise SystemExit(f"application too large: {len(app)} > {APP_MAX_LEN}")

    app_crc = zlib.crc32(app) & 0xFFFFFFFF
    meta = u32(META_MAGIC) + u32(len(app)) + u32(app_crc) + u32(0)

    # OTA image: the app only.
    ota_path = f"{args.outdir}/AxxBeam-{args.version}.bin"
    with open(ota_path, "wb") as f:
        f.write(app)

    # Combined SWD image: bootloader | 0xFF pad | app | 0xFF pad | metadata.
    combined = bytearray(b"\xFF" * (META_ADDR - BL_BASE + len(meta)))
    combined[0:len(bl)] = bl
    combined[APP_BASE - BL_BASE: APP_BASE - BL_BASE + len(app)] = app
    combined[META_ADDR - BL_BASE: META_ADDR - BL_BASE + len(meta)] = meta
    full_path = f"{args.outdir}/AxxBeam-{args.version}-full.bin"
    with open(full_path, "wb") as f:
        f.write(combined)

    print(f"app length : {len(app)} bytes")
    print(f"app crc32  : 0x{app_crc:08X}")
    print(f"bootloader : {len(bl)} bytes")
    print(f"wrote {ota_path}")
    print(f"wrote {full_path} (flash at 0x08000000 via SWD for first install)")


if __name__ == "__main__":
    main()
