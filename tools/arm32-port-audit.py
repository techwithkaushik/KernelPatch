#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read-only audit of the KernelPatch ARM32 full-payload integration gates."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


def read(root: Path, relative: str) -> str:
    path = root / relative
    try:
        return path.read_text(encoding="utf-8")
    except OSError as exc:
        raise RuntimeError(f"cannot read {relative}: {exc}") from exc


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "repository",
        nargs="?",
        type=Path,
        default=Path(__file__).resolve().parents[1],
        help="KernelPatch repository root (default: parent of this script)",
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="return exit status 1 when any full-payload blocker remains",
    )
    args = parser.parse_args()
    root = args.repository.resolve()

    try:
        linker = read(root, "kernel/kpimg.lds")
        arm_setup = read(root, "kernel/arch/arm/setup1.S")
        active_setup = read(root, "kernel/base/setup1.S")
        setup_c = read(root, "kernel/base/setup.c")
        makefile = read(root, "kernel/Makefile")
        patch_c = read(root, "tools/patch.c")
        hook_h = read(root, "kernel/include/hook.h")
        io_h = read(root, "kernel/include/io.h")
        pgtable_h = read(root, "kernel/include/pgtable.h")
        cache_s = read(root, "kernel/arch/arm/cache.S")
        image_c = read(root, "tools/image.c")
    except RuntimeError as exc:
        print(f"AUDIT ERROR: {exc}", file=sys.stderr)
        return 2

    blockers: list[str] = []

    if re.search(r"OUTPUT_ARCH\s*\(\s*aarch64\s*\)", linker, re.I):
        blockers.append("kpimg.lds still links an AArch64 payload")
    else:
        print("PASS: linker script is not explicitly AArch64")

    if not re.search(r"\.global\s+setup_entry\b", arm_setup):
        blockers.append("AArch32 setup1.S has no exported setup_entry")
    else:
        print("PASS: AArch32 setup_entry symbol is present")

    if re.search(r"\b[wx](?:[0-9]|[12][0-9]|30)\b", active_setup):
        blockers.append("active base/setup1.S still contains AArch64 registers")
    else:
        print("PASS: active setup assembly has no obvious AArch64 register operands")

    if re.search(
        r"setup_find_kallsyms_lookup_name_offset[\s\S]*?return\s+0\s*;",
        setup_c,
    ):
        blockers.append("kallsyms lookup offset discovery is still a zero-return stub")
    else:
        print("PASS: no obvious zero-return kallsyms discovery stub")

    arm32_sources = makefile.split("ARM32_SRCS :=", 1)[-1].split("\n", 1)[0]
    if "arch/arm/setup1.S" not in arm32_sources:
        blockers.append("AArch32 setup copy assembly is not part of the backend compile target")
    else:
        print("PASS: AArch32 setup copy assembly is included in backend compile target")

    if "arm32-backend-check: $(ARM32_OBJS)" not in makefile:
        blockers.append("isolated ARM32 backend compile target changed; review build gating")
    else:
        blockers.append("ARM32 Makefile target is only an isolated backend object check")

    if '"#error \\"CONFIG_ARM32 hook ABI is not implemented"' in hook_h or "CONFIG_ARM32 hook ABI is not implemented" in hook_h:
        blockers.append("shared hook-chain ABI and transit engine are not ported to AAPCS32")
    else:
        print("PASS: shared hook header has no ARM32 fail-closed guard; review its ABI before use")

    arm32_io = io_h.split("#elif defined(CONFIG_ARM32)", 1)
    if len(arm32_io) != 2 or "ldarb" in arm32_io[1].split("#else /* ARM64 */", 1)[0]:
        blockers.append("ARM32 MMIO path is missing or uses AArch64-only acquire-load instructions")
    else:
        print("PASS: ARM32 MMIO uses ordinary ARMv7 accesses")

    arm32_pg = pgtable_h.split("#elif defined(CONFIG_ARM32)", 1)
    if len(arm32_pg) != 2:
        blockers.append("ARM32 page-table/TLB maintenance branch is missing")
    else:
        arm32_pg_body = arm32_pg[1].split("#else /* ARM64 */", 1)[0]
        if "vaale1is" in arm32_pg_body or "vmalle1is" in arm32_pg_body:
            blockers.append("ARM32 page-table branch contains AArch64 TLBI mnemonics")
        elif "__arm32_flush_tlb_all" not in arm32_pg_body or "c8, c3, 1" not in arm32_pg_body:
            blockers.append("ARM32 TLB maintenance path is incomplete")
        else:
            print("PASS: ARM32 page-table branch uses ARMv7 TLBI operations")

    if "ICIALLUIS" not in cache_s or "DCCMVAU" not in cache_s:
        blockers.append("ARM32 executable-code cache maintenance lacks PoU clean or inner-shareable I-cache invalidation")
    elif ".Lflush_dcache_overflow" not in cache_s or ".Lclean_area_overflow" not in cache_s:
        blockers.append("ARM32 cache range helpers lack explicit overflow exits")
    else:
        print("PASS: ARM32 cache maintenance cleans to PoU and broadcasts I-cache invalidation")
    if "__arm32_flush_tlb_local" not in cache_s or "__arm32_flush_tlb_all" not in cache_s:
        blockers.append("ARM32 local/broadcast TLB assembly helpers are missing")
    else:
        print("PASS: ARM32 local and inner-shareable TLB helpers are present")

    setup_h = read(root, "kernel/arch/arm/setup_prepare.h")
    setup_c = read(root, "kernel/arch/arm/setup_prepare.c")
    if "kp_arm32_execute_start_copy" not in setup_h or "kp_arm32_execute_start_copy" not in setup_c:
        blockers.append("ARM32 start relocation has no executable bounded copy helper")
    elif "destination_address >" not in setup_c or "source_end > image_size" not in setup_c:
        blockers.append("ARM32 start relocation executor is missing source/destination bounds checks")
    else:
        print("PASS: ARM32 start relocation has bounded mapped-copy execution")
    if "ARM32 patching is not integrated yet" in patch_c:
        blockers.append("host patcher intentionally rejects ARM32 zImage payloads")
    else:
        print("PASS: no known ARM32 zImage fail-closed marker; review before enabling")

    parser_start = image_c.find("int get_arm32_zimage_info(")
    parser_body = image_c[parser_start:] if parser_start >= 0 else ""
    clear_at = parser_body.find("memset(info, 0, sizeof(*info))")
    validate_at = parser_body.find("if (!img || !is_arm32_zimage")
    if parser_start < 0 or clear_at < 0 or validate_at < 0 or clear_at > validate_at:
        blockers.append("ARM32 zImage parser does not clear output metadata before validation")
    else:
        print("PASS: ARM32 zImage parser clears output metadata before validation")

    print()
    if blockers:
        print(f"ARM32 FULL-PAYLOAD STATUS: NOT READY ({len(blockers)} blocker(s))")
        for index, item in enumerate(blockers, 1):
            print(f"  BLOCK {index}: {item}")
        print("This audit is read-only. It does not build, patch, flash, or modify images.")
        return 1 if args.strict else 0

    print("ARM32 FULL-PAYLOAD STATUS: source gates look clear; this is not proof of bootability.")
    print("Continue with cross-link, relocation, emulator, and device validation.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
