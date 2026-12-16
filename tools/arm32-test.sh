#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Safe ARM32-port test runner. No device writes, flashing, or patching.
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/kp-arm32-tests.XXXXXX")" || exit 2
trap 'rm -rf "$TMP"' EXIT
CC="${CC:-cc}"
PYTHON="${PYTHON:-python3}"
PASS=0
FAIL=0
SKIP=0

pass() { PASS=$((PASS + 1)); printf 'PASS  %s\n' "$1"; }
fail() { FAIL=$((FAIL + 1)); printf 'FAIL  %s\n' "$1"; }
skip() { SKIP=$((SKIP + 1)); printf 'SKIP  %s\n' "$1"; }

command -v "$CC" >/dev/null 2>&1 || { echo "C compiler not found: $CC" >&2; exit 2; }
command -v "$PYTHON" >/dev/null 2>&1 || { echo "Python 3 not found: $PYTHON" >&2; exit 2; }

run_c_test() {
    name="$1"; shift
    bin="$TMP/$name"
    if "$CC" -std=c11 -Wall -Wextra -Werror "$@" -o "$bin" >"$TMP/$name.build.log" 2>&1; then
        if "$bin" >"$TMP/$name.run.log" 2>&1; then
            pass "$name"
        else
            fail "$name (runtime; log: $TMP/$name.run.log)"
            cat "$TMP/$name.run.log"
        fi
    else
        fail "$name (compile; log: $TMP/$name.build.log)"
        cat "$TMP/$name.build.log"
    fi
}

echo "KernelPatch ARM32 port test suite"
echo "repo=$ROOT"
echo "compiler=$($CC --version 2>/dev/null | head -n 1)"
echo "mode=host tests + optional cross-tool checks; no flashing"

# Execute the bounded copy plan against host memory; no physical mapping or device writes.
run_c_test setup_prepare \
    -I"$ROOT/kernel/include" -I"$ROOT/kernel/base" -I"$ROOT/kernel" \
    "$ROOT/kernel/arch/arm/setup_prepare.c" \
    "$ROOT/kernel/arch/arm/tests/setup_prepare_test.c"

run_c_test mmu_select -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/mmu.c" \
    "$ROOT/kernel/arch/arm/tests/mmu_select_test.c"

run_c_test pgtable_update -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/pgtable_update.c" \
    "$ROOT/kernel/arch/arm/tests/pgtable_update_test.c"

run_c_test pgtable_memory -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/pgtable_memory.c" \
    "$ROOT/kernel/arch/arm/tests/pgtable_memory_test.c"

run_c_test pgtable_alloc -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/pgtable_alloc.c" \
    "$ROOT/kernel/arch/arm/tests/pgtable_alloc_test.c"

run_c_test pgtable_walk -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/pgtable_walk.c" \
    "$ROOT/kernel/arch/arm/tests/pgtable_walk_test.c"

run_c_test insn_relocation -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/insn.c" \
    "$ROOT/kernel/arch/arm/insn_reloc.c" \
    "$ROOT/kernel/arch/arm/tests/insn_decode_test.c"

run_c_test hook_patch -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/insn.c" \
    "$ROOT/kernel/arch/arm/insn_reloc.c" \
    "$ROOT/kernel/arch/arm/hook_patch.c" \
    "$ROOT/kernel/arch/arm/tests/hook_patch_test.c"

run_c_test hook_abi -I"$ROOT/kernel/arch/arm" \
    "$ROOT/kernel/arch/arm/hook_dispatch.c" \
    "$ROOT/kernel/arch/arm/tests/hook_abi_test.c"

# Keep only the two parser functions under test; other image.c entry points
# belong to the ARM64 patcher and are discarded by --gc-sections.
if "$CC" -std=c11 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
    -I"$ROOT/tools" "$ROOT/tools/image.c" \
    "$ROOT/tools/tests/image_format_test.c" -Wl,--gc-sections \
    -o "$TMP/image_format" >"$TMP/image_format.build.log" 2>&1; then
    if "$TMP/image_format" >"$TMP/image_format.run.log" 2>&1; then
        pass image_format
    else
        fail "image_format (runtime)"
        cat "$TMP/image_format.run.log"
    fi
else
    fail "image_format (compile)"
    cat "$TMP/image_format.build.log"
fi

for script in \
    "$ROOT/tools/tests/inspect_android_bootimg.py" \
    "$ROOT/tools/arm32-port-audit.py" \
    "$ROOT/tools/arm32-elf-audit.py"; do
    if "$PYTHON" -c 'import pathlib,sys; p=pathlib.Path(sys.argv[1]); compile(p.read_text(), str(p), "exec")' "$script"; then
        pass "$(basename "$script")_python_syntax"
    else
        fail "$(basename "$script")_python_syntax"
    fi
done

BOOT_IMG="${1:-$ROOT/arm32/boot_cattail.img}"
if [ -f "$BOOT_IMG" ]; then
    if "$PYTHON" "$ROOT/tools/tests/inspect_android_bootimg.py" "$BOOT_IMG"; then
        pass "read_only_boot_image_inspection"
    else
        fail "read_only_boot_image_inspection"
    fi
else
    skip "boot image inspection (no image at $BOOT_IMG)"
fi

# Optional real AArch32 object compilation; this still does NOT link kpimg.
if command -v arm-none-eabi-gcc >/dev/null 2>&1 && command -v make >/dev/null 2>&1; then
    if make -C "$ROOT/kernel" arm32-backend-check TARGET_COMPILE=arm-none-eabi- \
        >"$TMP/arm32-backend.log" 2>&1; then
        pass "arm32_backend_object_compile"
    else
        fail "arm32_backend_object_compile"
        cat "$TMP/arm32-backend.log"
    fi
else
    skip "arm32 backend cross-compile (install arm-none-eabi-gcc)"
fi

# Compile the shared setup/start/map ABI assertions with a real 32-bit
# AAPCS32 compiler. This is compile-only and does not require QEMU.
if command -v arm-linux-gnueabihf-gcc >/dev/null 2>&1; then
    if arm-linux-gnueabihf-gcc -std=c11 -Wall -Wextra -Werror -march=armv7-a \
        -marm -mfloat-abi=hard -I"$ROOT/kernel/include" \
        -I"$ROOT/kernel/base" -I"$ROOT/kernel/arch/arm" \
        -c "$ROOT/kernel/arch/arm/tests/abi_layout_test.c" \
        -o "$TMP/abi_layout_arm32.o" >"$TMP/abi_layout.build.log" 2>&1; then
        pass "arm32_aapcs_layout_compile"
    else
        fail "arm32_aapcs_layout_compile"
        cat "$TMP/abi_layout.build.log"
    fi
else
    skip "AAPCS32 ABI layout compile (install arm-linux-gnueabihf-gcc)"
fi

# Optional execution of AArch32 copy routines under QEMU user mode.
if command -v arm-linux-gnueabihf-gcc >/dev/null 2>&1 && command -v qemu-arm >/dev/null 2>&1; then
    if arm-linux-gnueabihf-gcc -march=armv7-a -mfpu=vfpv3-d16 -marm -mfloat-abi=hard \
        -Wall -Wextra -Werror -static \
        "$ROOT/kernel/arch/arm/setup1.S" \
        "$ROOT/kernel/arch/arm/tests/setup1_copy_test.c" \
        -o "$TMP/setup1_copy_arm32" >"$TMP/setup1_copy.build.log" 2>&1 && \
        qemu-arm "$TMP/setup1_copy_arm32"; then
        pass "arm32_setup_copy_qemu"
    else
        fail "arm32_setup_copy_qemu"
        cat "$TMP/setup1_copy.build.log" 2>/dev/null || true
    fi
else
    skip "QEMU AArch32 execution (install arm-linux-gnueabihf-gcc and qemu-user)"
fi

echo
echo "Summary: PASS=$PASS FAIL=$FAIL SKIP=$SKIP"
echo "Important: these tests do not prove a bootable ARM32 kpimg or working device root."
[ "$FAIL" -eq 0 ]
