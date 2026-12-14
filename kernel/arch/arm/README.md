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
- `mmu.c` / `mmu.h`: privileged TTBCR/TTBR0/TTBR1 snapshot and safe short-descriptor TTBR selection. LPAE format detection is present, but root selection intentionally returns unsupported until T0SZ/T1SZ and reduced L1-table layouts are implemented.
- `insn.c` / `insn.h`: conservative A32 B/BL and Thumb-1 B/conditional-B decoding; A32 BLX-immediate, PC-relative literal loads/ADR, and Thumb-2 wide branches are explicitly rejected.
- `insn_reloc.c`: bounded single-branch and multi-instruction block relocation for the supported A32/Thumb-1 subset. The block relocator first decodes the complete block, preserves instruction sizes, copies ordinary instructions, and remaps internal branch targets only when they point to a decoded instruction boundary. Unsupported PC-relative instructions, truncated blocks, out-of-range branches, and invalid internal targets are rejected. It emits neither a jump-back nor veneers/literal pools and is not yet a complete hook trampoline.
- `hook_patch.c`: absolute A32 and Thumb entry-redirection encodings using PC-relative literal loads. Thumb entries at both word-aligned and 2-mod-4 addresses are handled without clobbering an argument register; the target function-pointer state bit is preserved. This is an encoder only, not a hook installer or trampoline.

The public cache and memory-barrier headers select the ARMv7 instruction
sequences only when `CONFIG_ARM32` is defined. The ARM64 branches are retained
without instruction or behavior changes.

## Not yet integrated

The block relocator and entry-patch encoder are bounded foundations, not a
production hook engine. They are not yet connected to the shared `hook()` and
`hook_wrap()` API. AAPCS32 transit stubs, full Thumb-2/A32 PC-relative
relocation, jump-back/veneer generation, safe text patching, and function
pointer hook support remain outstanding. The page-table walkers are read-only
and do not allocate, modify, or activate translation tables. MMU register
detection does not change the active translation regime. LPAE root selection
is deliberately not enabled yet; the T0SZ/T1SZ split and reduced first-level
table layouts must be implemented and tested first. Production payload
integration still requires the ARMv7 bootstrap, linker layout, runtime
short-descriptor/LPAE selection, table walker and allocator, TLB maintenance,
text patching/hook engine, and KPM/tool architecture support. CI smoke tests do
not mean an ARM32 `kpimg` can be built or booted.
