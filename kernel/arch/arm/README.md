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
- `insn.c` / `insn.h`: conservative A32 B/BL, Thumb-1 B/conditional-B, and Thumb-2 B.W/B<cond>.W decoding; unsupported PC-relative instructions are rejected.
- `insn_reloc.c`: bounded single-branch and multi-instruction relocation for A32 B/BL, Thumb-1 B/conditional-B, and Thumb-2 B.W/B<cond>.W. It preserves instruction sizes and remaps internal branches only to decoded instruction boundaries. Thumb BL/BLX, other Thumb-2 PC-relative forms, A32 PC-relative data accesses, and unrecognized encodings remain rejected.
  Relocated blocks and trampolines are staged privately and copied to caller buffers only after complete success; output lengths are cleared on failure.
- `hook_patch.c`: A32 and Thumb absolute entry patch encoders plus a bounded trampoline byte builder. The builder relocates a caller-supplied whole-instruction span and appends an absolute jump back to the first untouched instruction. It emits no veneers or expanded instructions.
- `hook_abi.h`: fixed-width AAPCS32 entry-frame and callback-facing `fargs0/4/8/12` layouts, with compile-time size/offset assertions and a host regression test. These are not drop-in `hook_chain_t` layouts; they do not implement transit assembly or enable the shared hook API. The separate dispatcher is not yet connected to a transit entry.
- `hook_dispatch.c` / `hook_dispatch.h`: bounded before-callback dispatch in registration order and after-callback dispatch in reverse order for inline and function-pointer chain metadata. Slot state is acquired before reading callback data; 32-bit callback pointers retain the Thumb-state bit. The dispatcher assumes the caller keeps the chain and callback code alive for the full dispatch and does not provide removal quiescence, origin invocation, transit assembly, or installation.

The public cache and memory-barrier headers select ARMv7 sequences only when
`CONFIG_ARM32` is defined. The ARM64 branches are retained unchanged.


The setup arithmetic helpers in `setup_prepare.c` are fail-closed: output
values are reset before validation, all signed setup offsets/sizes consumed by
the staged start metadata are checked for negativity before widening, and
physical-range end overflow is checked before a plan is returned. Their plans
are still descriptions only; they do not perform the physical copy, reserve
memory, or install mappings.

## Not yet integrated

The relocator supports a bounded subset: A32 B/BL, Thumb-1 B/conditional-B,
and Thumb-2 B.W/B<cond>.W. BLX immediate, Thumb BL, literal loads, ADR,
other PC-relative forms, and unrecognized encodings are rejected. The
trampoline builder does not select the stolen span, allocate executable memory,
install text patches, synchronize other CPUs, or maintain cache/TLB state. It
is not yet connected to shared `hook()` / `hook_wrap()`.
AAPCS32 transit stubs and origin-call marshalling, function-pointer hook installation/removal, safe text patching, ARMv7
bootstrap/linker integration, runtime page-table mapping, and KPM/tool ABI
support remain outstanding. In particular, `kernel/include/hook.h` currently
rejects `CONFIG_ARM32`: its non-x86 branch describes the AArch64 x16 transit
ABI and AArch64 instruction words. `base/hook.c` and `base/fphook.c` therefore
must not be compiled for ARM32 until dedicated AAPCS32 chain layouts, transit
stubs, instruction relocation integration, and text-patch synchronization
exist. `setup1.S` currently provides only bounded byte
copy primitives; it is included in the isolated backend compile check, not in
the production payload entry path. CI smoke tests do not mean an ARM32 `kpimg` can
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


## Full-payload integration gates (must all pass before enabling patching)

The current ARM32 branch is intentionally **not patch-ready**. The following
source-level blockers are confirmed in this branch and are tracked separately
from the isolated backend:

1. `kernel/arch/arm/setup1.S` exports only the byte-copy helpers
   `memcpy8` and `rmemcpy32`; it does not yet provide `setup_entry`,
   `setup`, `start_prepare`, or `map_prepare`.
2. The active `kernel/base/setup1.S` remains AArch64 assembly. Its entry
   receives the FDT pointer in `x0`, preserves the AArch64 bootloader
   argument registers, and branches into the AArch64 setup path. This is not
   an AAPCS32 entry contract and must not be mechanically translated.
3. `kernel/kpimg.lds` still declares `OUTPUT_ARCH(aarch64)` and places the
   AArch64 setup/map/start sections. A separate ARM32 linker layout and
   verified linker-symbol bounds are required.
4. `kernel/base/setup.c` currently implements
   `setup_find_kallsyms_lookup_name_offset()` as a zero-returning placeholder.
   A real ARM32 symbol-discovery path is required before runtime initialization.
5. `kernel/base/start.c`, `kernel/base/map.c`, and `kernel/base/map1.S`
   still contain AArch64 system-register, descriptor, and bootstrap assumptions.
   The ARM32 read-only MMU/page-table helpers are not substitutes for a live
   page-table mapper, allocator, or architecture-specific mapping transition.
6. `tools/patch.c` deliberately rejects a validated ARM32 zImage and ARM32
   kpimg. The rejection is a safety boundary, not evidence that an image can
   already be patched.
7. APatch packaging must not enable the ARM32 patch flow until the complete
   ARM32 kpimg, kptools, kpatch runtime, busybox, and bootctl payloads have
   matching ABI and end-to-end validation.

### Required acceptance sequence

- Document and verify the actual bootloader-to-zImage entry state for the
  target device and the KernelPatch setup hand-off. Do not assume the AArch64
  FDT-register convention or Linux decompressor convention is the KernelPatch
  loader contract.
- Implement an AAPCS32 entry and setup relocation with explicit register,
  stack, exception-level/processor-mode, MMU, cache, and physical-address
  preconditions.
- Add a dedicated ARM32 linker script; assert every setup/map/start symbol
  range and image-layout boundary at link time.
- Port the map transition, page-table mutation, cache/TLB maintenance,
  allocation lifecycle, and runtime start path. The existing ARM32 walker
  remains read-only until those pieces are implemented and tested.
- Add host-side tests for image layout and relocation arithmetic, cross-built
  ELF32 symbol/relocation checks (the read-only structural gate is
  `tools/arm32-elf-audit.py`), and emulator/device tests before changing
  the fail-closed patch guard.
- Only then connect the verified payload to APatch packaging and exercise
  patch/restore on disposable image copies. Do not flash an unverified image.

Run the read-only source audit from the repository root with
\`python3 tools/arm32-port-audit.py\`. It lists the currently detected blockers;
add \`--strict\` when a non-zero exit status is desired while blockers remain.
The audit does not build, patch, or flash anything.

A successful backend compile or APK build is not an acceptance criterion for
bootability or root availability. Root-management features should be tested
as normal, user-authorized functionality; this port does not implement
security-check evasion or concealment from other apps.


## ARMv7 shared MMIO and maintenance interfaces

`CONFIG_ARM32` now has a dedicated branch in `kernel/include/io.h` using
ordinary volatile byte/halfword/word/doubleword accesses. It deliberately does
not use AArch64 `LDAR*` instructions; ordered accessors use the ARMv7 DMB
definitions in `barrier.h`.

`kernel/include/pgtable.h` has a separate ARM32 branch and does not inherit
AArch64 TLBI mnemonics or descriptor bit definitions. Short-descriptor and
LPAE descriptor formats remain separate. ARMv7 TLB maintenance is backed by
`cache.S`: local `TLBIALL`, inner-shareable `TLBIALLIS`, and per-MVA
inner-shareable invalidation. Executable-code range maintenance cleans data
lines to the point of unification and uses `ICIALLUIS` for inner-shareable
instruction-cache invalidation, because ARMv7 has no broadcast range form of
`ICIMVAU`. Range helpers reject arithmetic wrap and avoid address-loop wrap. Range invalidation falls back to a full
inner-shareable flush for ranges larger than 64 pages.

`atomic_check.c` instantiates the MMIO, cache and TLB interfaces in the
isolated backend compile target. This is compile coverage only; it is not a
runtime validation of cache coherency, SMP shootdown behaviour, or device
register semantics. A real kernel integration must verify that patched
mappings are global or otherwise use the correct ASID for per-MVA invalidation.

## Executable start-image relocation helper

`setup_prepare.c` now contains `kp_arm32_execute_start_copy()`, the execution
half of the previously plan-only relocation helper. It accepts the validated
64-bit plan plus explicit caller-provided source and destination mappings.
Before the first write it checks the source interval against the image length,
the destination against its mapped capacity, and both host pointer intervals
for address wrap. It performs a freestanding volatile-byte move with
`memmove` overlap semantics, so the operation does not rely on libc or an
implicit 32-bit cast of the physical destination address.

This routine does not create either mapping and does not discover the
bootloader's physical entry state. Its caller must prove that the source image
mapping covers the complete source interval and that the destination mapping
really refers to `plan.destination_pa`. The host tests exercise disjoint,
forward-overlap, backward-overlap, and pre-write rejection cases. They have
been added to `tools/arm32-test.sh`; they have not been executed in this work
session.

## ARM/Thumb entry-patch state validation

The offline entry-patch builder now validates the interworking state of its
literal target before emitting any bytes: A32 patches require a word-aligned
ARM-state target, while Thumb patches require bit[0] set to request Thumb
state on the load-to-PC interworking branch. This prevents a caller from
silently generating a patch that branches into the wrong instruction set.
The output buffer and reported patch length remain unchanged/zero on these
validation failures. This is still a byte-builder only; it does not make live
text modification safe or provide CPU rendezvous, writable aliases, or
instruction-cache synchronization.
