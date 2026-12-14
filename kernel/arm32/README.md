# ARM32 low-level architecture layer

This directory contains the first isolated AArch32 primitives for the ARMv7-A port. It is intentionally not wired into the production `kpimg` build yet.

## Current files

- `cache.S`: AAPCS32 cache maintenance helpers using CP15:
  - invalidate all instruction cache;
  - clean D-cache range to the point of unification;
  - clean + invalidate D-cache range to the point of coherency;
  - clean D-cache and invalidate I-cache for a code range.
- `cache.h`: prototypes and ARMv7 DMB/DSB/ISB wrappers.

The cache routines derive line sizes from the CP15 CTR fields (DminLine and IminLine); they do not assume a fixed 32-byte line size.

## Integration blockers

These symbols must not be called from the existing AArch64 build. Production integration requires all of the following to land together:

1. A dedicated ARM32 setup/bootstrap path and ARM32 linker script.
2. Explicit kernel virtual/physical address and page-table models for both short-descriptor ARMv7 and LPAE kernels (or a documented single supported profile).
3. ARM32 atomic/cmpxchg primitives and IRQ/SMP-safe patch synchronization.
4. A32/Thumb-2 instruction decoder, relocator, branch veneers, and transit stubs that obey AAPCS32 and preserve interworking state.
5. ARM32 KPM ABI and kptools ELF/boot-image handling.
6. QEMU/device boot tests, followed by non-destructive runtime hook tests.

## Validation

The ARM32 assembly smoke test workflow assembles the AArch32 sources with `-march=armv7-a -marm -mfloat-abi=soft`, checks ELF32/ARM output and undefined symbols, and compiles the public cache header. This is compile validation only; it does not execute privileged CP15 instructions or prove kernel bootability.

Do not flash or install an ARM32 payload based on these smoke tests.
