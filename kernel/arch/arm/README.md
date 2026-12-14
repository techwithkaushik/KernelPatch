# ARM architecture backend

This directory is the AArch32 counterpart to the existing AArch64-specific
low-level implementation. It is part of the same KernelPatch source tree and
uses the common interfaces under `kernel/include`.

## Current backend pieces

- `cache.S`: ARMv7-A CP15 cache range maintenance and I-cache invalidation.
- `kernel/include/cache.h` and `kernel/include/barrier.h`: shared APIs with ARMv7-specific branches.
- `puff/setjmp.S`: AAPCS32 context save/restore for the common puff inflater.

The public cache and memory-barrier headers select the ARMv7 instruction
sequences only when `CONFIG_ARM32` is defined. The ARM64 branches are retained
without instruction or behavior changes.

## Not yet integrated

The production payload still requires the ARMv7 bootstrap, linker layout,
page-table implementation, atomics, text patching/hook engine, and KPM/tool
architecture support. The current CI validates assembly and header compilation
only. It does not mean an ARM32 `kpimg` can be built or booted.
