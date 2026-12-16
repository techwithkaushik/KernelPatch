# ARM architecture backend

This directory is the AArch32 counterpart to the existing AArch64-specific
low-level implementation. It is part of the same KernelPatch source tree and
uses the common interfaces under `kernel/include`.

## Current backend pieces

- `cache.S`: ARMv7-A CP15 cache range maintenance and I-cache invalidation.
- `kernel/include/cache.h` and `kernel/include/barrier.h`: shared APIs with ARMv7-specific branches.
- `puff/setjmp.S`: AAPCS32 context save/restore for the common puff inflater.
- `pgtable.h`: ARMv7 short-descriptor and 4 KiB-granule LPAE descriptor definitions and index helpers.
- `pgtable_walk.c`: read-only VA-to-PA walkers for short-descriptor sections/supersections/coarse tables and LPAE block/table/page walks. Failure paths clear result outputs; the walker never allocates or edits page tables.
- `mmu.c` / `mmu.h`: privileged TTBCR/TTBR0/TTBR1 snapshot and short-descriptor/LPAE root selection, including T0SZ/T1SZ windows and reduced root tables. The selected-root walkers remain read-only and require a caller-supplied, bounds-aware physical-to-virtual resolver.
- `insn.c` / `insn.h`: conservative A32 B/BL and Thumb-1 B/conditional-B decoding; unsupported PC-relative instructions are rejected.
- `insn_reloc.c`: bounded single-branch and multi-instruction relocation for the supported subset. It preserves instruction sizes and remaps internal branches only to decoded instruction boundaries.
- `hook_patch.c`: A32 and Thumb absolute entry patch encoders plus a bounded trampoline byte builder. The builder relocates a caller-supplied whole-instruction span and appends an absolute jump back to the first untouched instruction. It emits no veneers or expanded instructions.

The public cache and memory-barrier headers select ARMv7 sequences only when
`CONFIG_ARM32` is defined. The ARM64 branches are retained unchanged.

## Not yet integrated

The relocator supports only a narrow A32/Thumb-1 instruction subset. Thumb-2
wide branches, BLX immediate, literal loads, ADR, and other PC-relative forms
are rejected. The trampoline builder does not select the stolen span, allocate
executable memory, install text patches, synchronize other CPUs, or maintain
cache/TLB state. It is not yet connected to shared `hook()` / `hook_wrap()`.
AAPCS32 transit stubs, function-pointer hooks, safe text patching, ARMv7
bootstrap/linker integration, runtime page-table mapping, and KPM/tool ABI
support remain outstanding. CI smoke tests do not mean an ARM32 `kpimg` can
be built or booted.

## Isolated backend compile check

The ARMv7 backend can be cross-compiled independently of the still
AArch64-specific payload bootstrap and linker script. From the repository root:

```sh
make -C kernel arm32-backend-check TARGET_COMPILE=arm-linux-gnueabihf-
```

This compiles the ARM32 MMU snapshot, page-table walker, instruction decoder
and relocator, patch encoder, cache routines, AAPCS32 setjmp/longjmp, and a
compile-only translation unit that instantiates the 32-bit and 64-bit atomic
operations. Objects are isolated under `kernel/.arm32obj`.

A successful check is **not** an ARM32 `kpimg` build. The current
`kernel/base/setup1.S`, `kernel/base/map.c`, `kernel/base/map1.S`,
`kernel/base/cache.S`, and `kernel/kpimg.lds` still contain AArch64-specific
bootstrap, system-register, or linker assumptions. They must receive dedicated
AArch32 implementations before the full payload can be enabled.
