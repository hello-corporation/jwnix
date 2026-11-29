#!/usr/bin/env python3
"""Point the hybrid ISO's MBR EFI partition at its El Torito FAT image."""

import struct
import sys


ISO_BLOCK = 2048
DISK_SECTOR = 512
MBR_TABLE = 446

with open(sys.argv[1], "r+b") as iso:
    iso.seek(17 * ISO_BLOCK)
    record = iso.read(ISO_BLOCK)
    if not record.startswith(b"\x00CD001\x01EL TORITO SPECIFICATION"):
        sys.exit("ISO is missing its El Torito boot record")

    catalog_lba, = struct.unpack_from("<I", record, 71)
    iso.seek(catalog_lba * ISO_BLOCK)
    catalog = iso.read(ISO_BLOCK)
    # The EFI section follows the validation header and default BIOS entry.
    if catalog[64:68] != b"\x91\xef\x01\x00" or catalog[96:98] != b"\x88\x00":
        sys.exit("ISO is missing its EFI boot entry")
    sectors, image_lba = struct.unpack_from("<HI", catalog, 96 + 6)
    start = image_lba * (ISO_BLOCK // DISK_SECTOR)
    if not start or not sectors or (start + sectors) * DISK_SECTOR > iso.seek(0, 2):
        sys.exit("EFI boot image lies outside the ISO")

    iso.seek(MBR_TABLE)
    if iso.read(66) != bytes(64) + b"\x55\xaa":
        sys.exit("Expected an empty partition table in the BIOS boot sector")

    # Firmware uses the LBA fields. The CHS fields use the saturated encoding.
    chs = b"\xfe\xff\xff"
    iso.seek(MBR_TABLE)
    iso.write(struct.pack("<B3sB3sII", 0, chs, 0xef, chs, start, sectors))
