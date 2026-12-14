# ARM architecture backend

This directory is the AArch32 counterpart to the existing AArch64-specific
low-level implementation. It is part of the same KernelPatch source tree and
uses the common interfaces under `kernel/include`.

## Current backend pieces

- `cache.S`: ARMv7-A CP15 cache range maintenance and I-cache invalidation.
- `kernel/include/cache.h` and `kernel/include/barrier.h`: shared APIs with ARMv7-specific branches.
- `puff/setjmp.S`: AAPCS32 context save/restore for the common puff inflater.
- `pgtable.h`: ARMv7 short-descriptor and 4 KiB-granule LPAE descriptor definitions and index helpers.
- `pgtable_walk.c`: read-only VA-to-PA walkers for short-descriptor sections/supersections/coarse tables and LPAE block/table/page walks; child table PAs are translated through a caller callback.

The public cache and memory-barrier headers select the ARMv7 instruction
sequences only when `CONFIG_ARM32` is defined. The ARM64 branches are retained
without instruction or behavior changes.

## Not yet integrated

The page-table header is a format-definition layer only. It does not yet
walk, allocate, modify, or activate translation tables. Production payload
integration still requires the ARMv7 bootstrap, linker layout, runtime
short-descriptor/LPAE selection, table walker and allocator, TLB maintenance,
text patching/hook engine, and KPM/tool architecture support. The current CI validates assembly and header compilation
only. It does not mean an ARM32 `kpimg` can be built or booted.
