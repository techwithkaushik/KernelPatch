# ARM32 / ARMv7 porting plan

This branch is an experimental development branch. It does not provide a usable ARM32 kernel payload yet. Do not flash a generated image or use it to root a device.

## Current upstream architecture boundary

The current KernelPatch implementation is AArch64-specific in its kernel payload:

- `kernel/Makefile` hard-codes AArch64 compiler assumptions (`-mgeneral-regs-only`, `-ffixed-x18`), AArch64 include directories, and `base/puff/setjmp_aarch64.S`.
- `kernel/kpimg.lds` declares `OUTPUT_ARCH(aarch64)` and uses an AArch64-oriented fixed layout.
- `kernel/base/setup1.S` uses AArch64 registers, instructions, and PC-relative address materialization.
- `kernel/base/cache.S` uses EL1 system registers and AArch64 cache-maintenance instructions.
- `kernel/linux/arch/arm64/include` currently supplies the architecture-specific kernel compatibility headers.

These are not safely portable by changing the cross-compiler target alone.

## Porting phases

### Phase 0 — establish a safe baseline

- Keep the existing AArch64 build unchanged.
- Add an ARMv7-specific build target and toolchain in isolation.
- Make CI compile-only until the architecture-specific implementation is complete.
- Add ELF and image-layout checks so an ARMv7 object cannot be mistaken for a bootable payload.

### Phase 1 — architecture and ABI inventory

- Identify every AArch64-only C assumption, inline assembly block, assembly source, linker symbol, and kernel compatibility header.
- Define the ARMv7 execution mode and ABI expected by supported Android kernels.
- Decide and document supported ARMv7 kernel configurations and page sizes.
- Define a versioned ARM32 setup/start structure rather than reusing AArch64 structure offsets.

### Phase 2 — ARMv7 bootstrap and memory setup

Implement and test ARMv7 equivalents for:

- Entry/bootstrap and register/stack setup.
- Position-independent address calculation and relocation.
- Kernel physical/virtual address handling and page-table walks.
- Cache and instruction synchronization using ARMv7 architectural rules.
- Memory copy/move helpers and exception-safe memory access.

### Phase 3 — runtime primitives

- Implement ARMv7 setjmp/longjmp and required calling-convention support.
- Port hook/trampoline instruction decoding and relocation.
- Port function-pointer hook and hotpatch primitives.
- Validate instruction-cache and data-cache maintenance on actual ARMv7 hardware.

### Phase 4 — kernel compatibility and tooling

- Add ARM32 kernel compatibility headers and architecture-specific helpers.
- Audit ELF parsing, relocation, symbol lookup, kallsyms, and boot-image handling in `kptools`.
- Define and test the ARM32 KPM ABI; do not load ARM64 KPM binaries.
- Add ARM32 Android NDK builds for the user-space tools separately from the kernel payload.

### Phase 5 — validation

- Build with a dedicated ARMv7 cross-toolchain.
- Verify ELF machine type, ABI, relocations, section layout, image size, and alignment.
- Test on disposable emulator/device kernels before considering any release.
- Keep ARM32 experimental until boot, runtime hooks, recovery, and uninstall paths are validated.

## Initial source audit findings

The first high-risk files to port are:

1. `kernel/base/setup1.S`
2. `kernel/base/cache.S`
3. `kernel/base/puff/setjmp_aarch64.S`
4. `kernel/base/map1.S`
5. `kernel/kpimg.lds`
6. `kernel/Makefile`
7. `kernel/linux/arch/arm64/include/asm/*`

The implementation must be reviewed at the instruction/ABI level. Do not mechanically translate AArch64 mnemonics or reuse 64-bit structure layouts on ARMv7.
