# KernelPatch ARM32 Port — Test Toolkit

This toolkit tests the current ARM32 backend without flashing or modifying a device.

## Run on Termux / Linux

From the repository root:

```sh
chmod +x tools/arm32-test.sh
./tools/arm32-test.sh
```

You can pass a boot image path for read-only inspection:

```sh
./tools/arm32-test.sh /sdcard/Download/boot.img
```

The inspector reads the Android boot header and kernel segment. It does not patch, repack, sign, or write the image.

## What is tested

- setup/start metadata arithmetic and copy-plan bounds, including stale-output clearing and rejection of negative signed offsets/sizes
- short-descriptor and LPAE TTBR/root selection policy
- short-descriptor and LPAE descriptor encoding
- physical table-memory resolver bounds and alignment
- page-table page allocation callback contract and rollback
- read-only short-descriptor/LPAE translation walkers
- A32 B/BL, Thumb-1 B/conditional-B, and Thumb-2 B.W/B<cond>.W relocation and trampoline encoding; Thumb BL/BLX and other PC-relative forms remain rejected
- relocation output reset, transactional block/trampoline publication, and 32-bit PC-overflow rejection
- ARM32 zImage header/entry-branch parser
- fail-closed zImage parser output reset on invalid headers/branches
- read-only Android boot-image structure inspection
- Python syntax checks for the source-readiness and ELF audit utilities

## Readiness and linked-ELF audits

The source audit lists full-payload integration blockers without changing files:

```sh
python3 tools/arm32-port-audit.py --strict
```

After a genuine ARM32 static ELF has been linked (not before), inspect its
architecture, entry alignment, dynamic sections, relocation sections, and
unresolved global/weak symbols:

```sh
python3 tools/arm32-elf-audit.py path/to/kpimg-arm32.elf
```

The ELF audit does not prove that the entry contract, relocation semantics,
runtime mapping, or boot flow are correct. It is an additional structural
gate, not a replacement for emulation and device validation.

## Optional stronger checks

Install the matching tools, then rerun the same script:

- `arm-none-eabi-gcc` and binutils: compile the isolated ARM32 backend objects.
- `arm-linux-gnueabihf-gcc`: compile the AAPCS32 structure-layout assertions against a real 32-bit ABI.
- `arm-linux-gnueabihf-gcc` plus `qemu-user`: execute the AArch32 setup-copy test under QEMU.
- `file`, `readelf`, `objdump`, `nm`: inspect ELF class, machine, symbols, and disassembly manually.

On Debian/Ubuntu, typical packages are `gcc-arm-none-eabi binutils-arm-none-eabi gcc-arm-linux-gnueabihf qemu-user file binutils`. On Termux, availability of ARM cross packages varies; the host tests only require a working C compiler and Python 3.

## Current limitations — important

This is a real test harness, not a claim that ARM32 boot patching is finished.

- `arm32-backend-check` compiles isolated objects; it does **not** link a complete ARM32 `kpimg`.
- The current image patcher deliberately rejects ARM32 zImage patching until the full backend is integrated.
- The page-table allocator is a callback contract, not yet the live kernel physical-page allocator.
- Page-table translation is read-only; no live descriptor publication or TLB shootdown is performed.
- A passing host test does not prove device boot, root activation, or APatch compatibility.

Never flash a test output. Keep an untouched copy of the original boot image and use only offline inspection until a complete, validated ARM32 payload exists.


### AArch32 copy-routine test coverage

When both `arm-linux-gnueabihf-gcc` and `qemu-arm` are installed, the runner
builds `kernel/arch/arm/setup1.S` with the host-side test program and executes
it under QEMU user mode. The reverse-copy test checks byte lengths that are
not multiples of four and an overlapping destination-above-source case. This
validates only the two standalone copy primitives; it does not validate the
KernelPatch setup entry, relocation, linker layout, or boot flow.

The setup-preparation host test also exercises the physical-address relocation
plan using the current function signature. These are source-level tests; they
must still be executed in a suitable host/cross environment before their
results can be relied on.
