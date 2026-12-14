# ARM32 architecture audit — current findings

This document records source-level findings from the first ARMv7 port audit. It is not a declaration of ARM32 support.

## Confirmed architecture boundaries

| Area | Current source | ARM32 requirement |
|---|---|---|
| Build selection | `kernel/Makefile` | Separate `CONFIG_ARM32`/architecture target; do not route ARM32 through the current default ARM64 branch. |
| Bootstrap | `kernel/base/setup1.S` | AArch32 entry, register/stack contract, relocation and address materialization. |
| Cache maintenance | `kernel/base/cache.S`, `kernel/include/cache.h` | ARMv7 cache-line discovery and correct CP15 maintenance/barriers; EL1 system-register instructions are not valid AArch32. |
| Page tables | `kernel/base/map.c`, `kernel/include/pgtable.h` | Short-descriptor and LPAE support must be explicitly scoped; current code reads TTBR1_EL1/TCR_EL1 and assumes 64-bit descriptors. |
| Hook relocation | `kernel/base/hook.c` | New ARM/Thumb instruction decoder and relocation engine; AArch64 32-bit instruction words are not ARMv7 instructions. |
| Hook transit | `kernel/base/fphook.c`, `kernel/include/hook.h` | AAPCS32 argument/return handling, scratch-register contract and ARM/Thumb interworking. |
| Text patching | `kernel/base/hotpatch.c` | ARMv7-safe writable mapping, synchronization, SMP rendezvous and interrupt-state handling. |
| Atomics | `kernel/linux/arch/arm64/include/asm/atomic.h`, `cmpxchg.h` | ARMv7 LDREX/STREX family and memory-ordering implementation; current LDXR/STXR instructions are AArch64. |
| Type model | `kernel/include/ktypes.h` | Audit every pointer-sized and `unsigned long` assumption; current `BITS_PER_LONG` is fixed at 64. |
| Kernel image layout | `kernel/kpimg.lds` | ELF32 ARM linker script and a separately specified ARM32 image layout. |
| Host tooling | `tools/CMakeLists.txt` and image/patch parsers | Audit ELFCLASS32, EM_ARM, ARM relocations, ARM boot image details and ARM32 payload metadata. |

## First isolated implementation: puff setjmp/longjmp

`kernel/base/puff/puff_port.h` defines `jmp_buf` as `unsigned long[16]`. The new `setjmp_arm32.S` saves the AAPCS32 callee-saved core registers r4-r11, SP and LR. It implements the required `longjmp(env, 0) -> setjmp returns 1` rule.

This file is intentionally not wired into the production kernel build yet. The dedicated CI smoke test only assembles the object for ARMv7-A and checks its ELF machine type and undefined symbols. It does not validate kernel boot or runtime behavior.

## ABI decisions still required before the kernel payload

- Specify ARM state versus Thumb-2 entry and which instruction sets may be hooked.
- Specify supported ARMv7 profiles and whether LPAE is mandatory or optional.
- Specify physical-address width independently of 32-bit virtual pointers.
- Define 32-bit setup/start structures and versioned offsets; do not reuse AArch64 assembly offsets.
- Specify kernel page sizes, VA split and page-table format per supported kernel configuration.
- Specify KPM ABI and reject modules built for a different architecture.

## Safety boundary

No ARM32 `kpimg`, bootable image, root-capable release or APatch integration is produced by this change. Do not flash or install this experimental object.
