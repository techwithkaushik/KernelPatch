#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read-only structural inspection of the checked-in Android boot image."""

import zlib
import pathlib
import struct
import sys

path = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "arm32/boot_cattail.img")
data = path.read_bytes()
if len(data) < 44 or data[:8] != b"ANDROID!":
    raise SystemExit(f"invalid Android boot image: {path} ({len(data)} bytes)")

kernel_size = struct.unpack_from("<I", data, 8)[0]
header_version = struct.unpack_from("<I", data, 40)[0]
if header_version >= 3:
    page_size = 4096
    kernel_offset = 4096
else:
    page_size = struct.unpack_from("<I", data, 36)[0]
    if page_size < 2048 or page_size > 65536 or page_size & (page_size - 1):
        raise SystemExit(f"invalid legacy boot page_size: {page_size}")
    kernel_offset = page_size

kernel_end = kernel_offset + kernel_size
if kernel_size == 0 or kernel_end > len(data):
    raise SystemExit(
        f"kernel segment outside image: offset={kernel_offset}, "
        f"size={kernel_size}, image={len(data)}"
    )

kernel = data[kernel_offset:kernel_end]
kernel_payload = kernel
compression = "none"
if kernel.startswith(bytes((0x1f, 0x8b))):
    compression = "gzip"
    try:
        # ARM32 Android boot images commonly store a gzip-compressed zImage.
        # Inspect the decompressed payload without changing the boot image.
        # Boot image kernel regions are page-aligned and may contain non-gzip
        # padding after the first gzip member. Decode one member only.
        decoder = zlib.decompressobj(16 + zlib.MAX_WBITS)
        kernel_payload = decoder.decompress(kernel) + decoder.flush()
    except (zlib.error, OSError, EOFError) as exc:
        raise SystemExit(f"invalid gzip kernel segment: {exc}") from exc
elif kernel.startswith((bytes((0x04, 0x22, 0x4d, 0x18)), bytes((0x02, 0x21, 0x4c, 0x18)))):
    compression = "lz4"

zimage_info = None
if len(kernel_payload) >= 0x30 and kernel_payload[0x24:0x28] == bytes((0x18, 0x28, 0x6f, 0x01)):
    start_address, end_address = struct.unpack_from("<II", kernel_payload, 0x28)
    if start_address and end_address > start_address:
        zimage_info = (start_address, end_address, end_address - start_address)
        kernel_format = "ARM32-zImage"
    else:
        kernel_format = "ARM32-zImage-invalid-header"
elif len(kernel_payload) >= 0x3c and kernel_payload[0x38:0x3c] == bytes((0x41, 0x52, 0x4d, 0x64)):
    kernel_format = "ARM64-Image"
elif compression == "gzip":
    kernel_format = "gzip-stream (payload format unknown)"
elif compression == "lz4":
    kernel_format = "lz4-stream (payload not decompressed)"
else:
    kernel_format = "unknown/raw"

print(f"boot_image={path}")
print(f"image_size={len(data)}")
print(f"header_version={header_version}")
print(f"page_size={page_size}")
print(f"kernel_offset={kernel_offset}")
print(f"kernel_size={kernel_size}")
print(f"compression={compression}")
print(f"kernel_format={kernel_format}")
print(f"kernel_prefix={kernel[:16].hex()}")
print(f"kernel_payload_size={len(kernel_payload)}")
print(f"zimage_magic_at_0x24={kernel_payload[0x24:0x28].hex() if len(kernel_payload) >= 0x28 else 'truncated'}")
if zimage_info:
    print(f"zimage_start_address=0x{zimage_info[0]:08x}")
    print(f"zimage_end_address=0x{zimage_info[1]:08x}")
    print(f"zimage_linked_size=0x{zimage_info[2]:08x}")
