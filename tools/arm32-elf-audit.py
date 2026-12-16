#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read-only structural audit for a final, statically linked AArch32 kpimg ELF."""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

ELF_HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
SECTION_HEADER = struct.Struct("<IIIIIIIIII")
SYMBOL32 = struct.Struct("<IIIBBH")
SHT_SYMTAB = 2
SHT_STRTAB = 3
SHT_RELA = 4
SHT_DYNAMIC = 6
SHT_REL = 9
SHN_UNDEF = 0
SHN_XINDEX = 0xFFFF


class AuditError(Exception):
    pass


def checked_slice(data: bytes, offset: int, size: int, what: str) -> bytes:
    if offset < 0 or size < 0 or offset > len(data) or size > len(data) - offset:
        raise AuditError(f"{what} is outside the file")
    return data[offset : offset + size]


def c_string(data: bytes, offset: int, what: str) -> str:
    if offset < 0 or offset >= len(data):
        raise AuditError(f"{what} string offset is invalid")
    end = data.find(b"\0", offset)
    if end < 0:
        raise AuditError(f"{what} string is not NUL terminated")
    return data[offset:end].decode("utf-8", errors="replace")


def audit(path: Path) -> list[str]:
    data = path.read_bytes()
    if len(data) < ELF_HEADER.size:
        raise AuditError("file is smaller than an ELF32 header")

    (ident, elf_type, machine, version, entry, phoff, shoff, flags,
     ehsize, phentsize, phnum, shentsize, shnum, shstrndx) = ELF_HEADER.unpack_from(data)

    if ident[:4] != b"\x7fELF":
        raise AuditError("ELF magic is missing")
    if ident[4] != 1:
        raise AuditError("ELF class is not ELF32")
    if ident[5] != 1:
        raise AuditError("ELF byte order is not little-endian")
    if ident[6] != 1 or version != 1:
        raise AuditError("unsupported ELF version")
    if machine != 40:
        raise AuditError(f"e_machine={machine}, expected EM_ARM (40)")
    if elf_type != 2:
        raise AuditError(f"e_type={elf_type}, expected static executable ET_EXEC (2)")
    if ehsize != ELF_HEADER.size:
        raise AuditError("unexpected ELF32 header size")
    if entry == 0 or entry & 3:
        raise AuditError(f"entry point 0x{entry:08x} is zero or not A32-aligned")
    if shnum == 0 or shentsize != SECTION_HEADER.size:
        raise AuditError("missing or malformed section-header table")
    if shstrndx >= shnum:
        raise AuditError("section-name string-table index is invalid")

    table_size = shnum * shentsize
    checked_slice(data, shoff, table_size, "section-header table")
    sections = [
        SECTION_HEADER.unpack_from(data, shoff + i * shentsize)
        for i in range(shnum)
    ]
    names_header = sections[shstrndx]
    names = checked_slice(data, names_header[4], names_header[5], "section-name string table")

    problems: list[str] = []
    for index, section in enumerate(sections):
        name = c_string(names, section[0], f"section {index}")
        kind, offset, size, link, entsize = section[1], section[4], section[5], section[6], section[9]
        if kind in (SHT_REL, SHT_RELA) and size:
            problems.append(f"{name or 'unnamed relocation section'} is not empty ({size} bytes)")
        if kind == SHT_DYNAMIC and size:
            problems.append(f"{name or 'dynamic section'} is present")
        if kind == SHT_SYMTAB:
            if entsize != SYMBOL32.size or size % entsize:
                raise AuditError(f"{name or 'symbol table'} has invalid ELF32 symbol sizing")
            if link >= shnum or sections[link][1] != SHT_STRTAB:
                raise AuditError(f"{name or 'symbol table'} has an invalid string-table link")
            strings_header = sections[link]
            strings = checked_slice(data, strings_header[4], strings_header[5], "symbol string table")
            symbols = checked_slice(data, offset, size, name or "symbol table")
            for pos in range(0, size, entsize):
                st_name, _value, _size, info, _other, shndx = SYMBOL32.unpack_from(symbols, pos)
                bind = info >> 4
                if shndx == SHN_UNDEF and bind in (1, 2) and st_name:
                    symbol = c_string(strings, st_name, "symbol")
                    problems.append(f"unresolved {'global' if bind == 1 else 'weak'} symbol: {symbol}")

    eabi = (flags >> 24) & 0xFF
    print(f"ELF32 little-endian EM_ARM ET_EXEC: {path}")
    print(f"entry=0x{entry:08x}, e_flags=0x{flags:08x}, EABI={eabi or 'unspecified'}")
    if eabi not in (0, 5):
        problems.append(f"unexpected ARM EABI version {eabi}; expected 5 or unspecified")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf", type=Path, help="final ARM32 kpimg ELF (not an APK or zImage)")
    args = parser.parse_args()
    try:
        problems = audit(args.elf)
    except (OSError, AuditError, struct.error) as exc:
        print(f"ELF AUDIT ERROR: {exc}", file=sys.stderr)
        return 2
    if problems:
        print(f"ELF32 ARM PAYLOAD: NOT READY ({len(problems)} issue(s))")
        for issue in problems:
            print(f"  FAIL: {issue}")
        return 1
    print("ELF32 ARM STRUCTURE: PASS")
    print("This checks ELF structure only; it does not prove relocation, runtime, or boot correctness.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
