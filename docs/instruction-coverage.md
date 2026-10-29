# ARM instruction coverage audit

Recorded 2026-09-20 against the working tree containing the CP15 readback, UDF,
and `--trap-unhandled-instructions` changes. This is a source audit, not an
exhaustive instruction-conformance or hardware-validation report.

The [2026-10-29 normal-boot run](instruction-test-run-2026-10-29.md) now executes
all 369 selected firmware entry-runs: 333 PASS, 36 FAIL, 0 ABORTED. It exposes
remaining flag, privilege, alignment, transfer, control and secondary-core gaps;
the report and JSON companion list their cases and hardware census differences.

## Targets and evidence

- **ARM9:** ARM946E-S, ARMv5TE.
- **ARM11:** ARM11 MPCore, ARMv6K with VFPv2. The findings apply to the CPU type,
  across its cores. Thumb-2 and NEON are not requirements for these processors.

The audit inspected the instruction lookup tables, secondary decoders, and
implementations. Representative ARM/Thumb integer encodings were also assembled
with Clang using `-target arm-none-eabi -mcpu=mpcore` and matched to the decoder.
Assembler acceptance establishes an encoding for the selected architecture; it
does not establish successful execution on a physical 3DS.

Evidence is distinguished as follows:

- **Source-confirmed gap:** the emulator lacks the implementation or explicitly
  substitutes incomplete behavior.
- **Documented processor support:** the processor documentation specifies the
  instruction. This is the basis for the ARM11 arithmetic and control findings.
- **Console-specific documentation:** a source describes a 3DS-specific behavior,
  notably the `BXJ` fallback below.
- **Hardware-tested:** no instruction-by-instruction console testing was performed
  for this audit. Do not treat the lists below as hardware-tested results.

An implemented decoder entry is not proof that all operands, flags, privilege
checks, timing, or exceptional cases are correct.

## ARM11 integer instructions identified by the original audit

The original audit found the following ARMv6 instructions missing. As of
2026-10-21, **all 41 listed integer instructions are implemented**: 20 packed
arithmetic instructions and 21 multiply/absolute-difference instructions.
These are ARM11 requirements, not ARM9 requirements.

| Category | Originally missing instructions (now implemented) |
| --- | --- |
| Signed packed arithmetic | `SASX`, `SSAX` |
| Signed packed saturating arithmetic | `QADD8`, `QADD16`, `QASX`, `QSAX` |
| Signed packed halving arithmetic | `SHADD8`, `SHADD16`, `SHSUB8`, `SHSUB16`, `SHASX`, `SHSAX` |
| Unsigned packed arithmetic | `UASX`, `USAX` |
| Unsigned packed saturating arithmetic | `UQASX`, `UQSAX` |
| Unsigned packed halving arithmetic | `UHSUB8`, `UHSUB16`, `UHASX`, `UHSAX` |
| Unsigned multiply/accumulate | `UMAAL` |
| Dual signed multiply/accumulate | `SMLAD`, `SMLADX`, `SMLSD`, `SMLSDX`, `SMUAD`, `SMUADX`, `SMUSD`, `SMUSDX` |
| Long dual signed multiply/accumulate | `SMLALD`, `SMLALDX`, `SMLSLD`, `SMLSLDX` |
| Most-significant-word multiplication | `SMMLA`, `SMMLAR`, `SMMLS`, `SMMLSR`, `SMMUL`, `SMMULR` |
| Sum of absolute differences | `USAD8`, `USADA8` |

This lists **20 packed-arithmetic instructions and 21 multiply/absolute-difference
instructions**, counting the named exchange and rounding variants separately.
These are ARMv6 media/DSP operations on general-purpose registers, not NEON.

The packed-arithmetic regression tests use expected results generated from the
independent `3ds-instruction-test/source/insn_int.c` reference models, including
saturation boundaries, halving borrows, GE polarity, and Q preservation. Tests
exercise all four ARM11 cores, aliased destinations, failed conditions, and
ARM9 undefined exceptions for these newly decoded instructions. This is emulator
validation against reference models, not a new physical-hardware test.

The multiply tests compare against independently generated reference-model
digests for 228 operand/accumulator combinations under three flag presets.
They include final-sum Q behavior for SMLAD, unsigned UMAAL addends, signed
high-product rounding, and 64-bit wraparound, across every ARM11 core. Single
register destinations alias each source and the accumulator; long destination
registers are tested in both orders. Failed conditions preserve state, and ARM9
rejects these encodings even with diagnostic trapping disabled. Instruction
cycle costs remain approximate, as with existing multiply instructions.

Source: [ARM/Thumb lookup tables](../src/core/arm/arm_interp_lookup.cpp) and
[integer implementations](../src/core/arm/arm_interp_alu.cpp).

### Slint text-layout regression

The reported ARM-state text clipping was caused by missing `QADD16` support.
The saved D116 ARM image (`895e6eb0…019de`) reproduces both right-aligned
`"2 B"` becoming `"2"` and a help sentence being cut instead of wrapping on
the original `f7de024` executable. The current interpreter renders both fully.
Disassembly places five `QADD16` sites in Slint's text-width/line-fragment path.
Emulating only these sites through diagnostic breakpoints on the original
emulator produces pixel-identical results to the current interpreter. Skipping
the same sites on the current interpreter produces pixel-identical results to
the original. The FIRM bytes and ARM instruction state are unchanged.

The existing packed-arithmetic implementation supplies the fix. A reduced
caller regression now exercises the three dependent saturating additions used
for glyph widths and pending whitespace, including empty fragments, signed
advances, two-stage saturation, aliased instruction operands and preservation
of comparison/Q/GE flags. Its independently specified metrics run on all four
ARM11 cores. The hand-written assembly in
[slint_width.s](../tests/fixtures/slint_width.s) documents the embedded probe;
the test suite does not require a cross-assembler or the Slint runtime.
These application replays and synthetic tests are not new physical-console
measurements. Full image hashes, commands, screenshots and control runs are
recorded in [the work ledger](shortcomings-work.md).

## ARM11 control instructions identified by the original audit

| Instruction | Current gap | Qualification |
| --- | --- | --- |
| `SETEND` | ARM and Thumb forms implemented | ARM11 BE-8 data accesses, VFP double word order, SCTLR.EE exception entry and descriptor walks are implemented. Instruction fetch remains little-endian. ARM9 rejects SETEND even with skipping enabled. |
| Thumb `CPSIE` / `CPSID` | Implemented 2026-10-21 | ARM and Thumb CPS now preserve all state in User mode; privileged A/I/F mask changes are tested. |
| `BXJ` | BX fallback implemented 2026-10-21 | Tested for ARM/Thumb targets, failed conditions, and ARM9 undefined exception. Jazelle execution is not supported on the 3DS. |

**Correction to the initial audit:** listing `BXJ` as missing does not establish
that 3Beans needs a Java-bytecode execution engine. The
[3DS ARM documentation](https://lioncash.github.io/ARMBook/apsr_and_cpsr_flags.html)
states that the console supports `BXJ` with `BX` behavior despite lacking Jazelle
execution. This is a documented console-specific claim, not a hardware observation
made during this audit.

Sources: [unconditional ARM decoding](../src/core/arm/arm_interp.cpp),
[Thumb lookup table](../src/core/arm/arm_interp_lookup.cpp), and
[implemented control operations](../src/core/arm/arm_interp_control.cpp).

## VFP register transfers identified by the original audit

| Instruction | Operation |
| --- | --- |
| `FMDLR` | ARM register to lower half of a VFP double-precision register |
| `FMDHR` | ARM register to upper half of a VFP double-precision register |
| `FMRDL` | Lower half of a VFP double-precision register to an ARM register |
| `FMRDH` | Upper half of a VFP double-precision register to an ARM register |

The ARM11 MPCore manual explicitly documents these operations in section 17.3.
Implemented 2026-10-21 in `readSingleD` and `writeSingleD`. Guest-instruction
regressions exercise all 16 double registers on all four ARM11 cores, paired
writes and reads, independent FMRRD readback, failed conditions, disabled-VFP
exceptions, and invalid N-bit exceptions. Operand pairs follow the external
`3ds-instruction-test/source/insn_vfp.c` tests. The intermediate value between
FMDLR and FMDHR is not asserted as an architectural guarantee. Full VFP exception
and privilege behavior remains incomplete; these tests do not establish VFP
conformance or replace hardware testing.

Source: [VFP decoder and implementation](../src/core/arm/vfp11_interp.cpp).

## Implemented instructions with incomplete behavior

These are distinct from missing decoder entries. The diagnostic trap switch will
not generally detect them.

| Area | Observed limitation |
| --- | --- |
| `LDRT`, `STRT`, `LDRBT`, `STRBT` | ARM9/ARM11 accesses now force User permissions without changing CPU mode. |
| Doubleword register pairs | LDRD/STRD select architectural registers across bank boundaries, retain stable addresses with overlapping bases, and follow captured CPU-specific writeback and r14/PC behavior. ARM11 doubleword exclusives also use bank-aware pairs and reject odd pairs. |
| Scalar data alignment | ARM11 U=1,A=0 permits unaligned halfword/word accesses only to Normal memory. Device and Strongly Ordered mappings fault before byte splitting, including across 1 KiB/4 KiB boundaries. TEX remapping and the MMU-off Strongly Ordered default are honored. Legacy U=0 guest transfers align their words, with rotation for ordinary LDR/SWP; the full FIRM ALIGN_UA entry passes. Broader PC-load corner cases remain open. |
| `SRS` / `RFE` | SRS without an SPSR and RFE in User mode trap. Completed RFE reads both words before restoring state, forces M[4] to one and applies writeback to the source bank. Defined modes, byte order, first/second-word faults and base restoration are regression-tested; general reserved-mode and pipeline behavior remains open. |
| VFP comparisons | Single/double normal/E/zero forms classify raw NaNs and subnormals, honor DN/FZ, set IOC/IDC, and capture scalar exceptional state for later triggering. IOE and IDE paths are modeled. Pipeline/pretrigger timing and mixed exceptional-input priority need further validation. |
| VFP IXE trapping | All single/double CDP operations take a precise undefined exception with EX set when IXE is enabled, preserving instruction context and operands. Transfers do not trap solely because of IXE. |
| VFP integer-to-float conversions | Signed/unsigned single/double conversions honor FPSCR rounding and IXC, with precise IXE support-code exceptions; regression coverage includes extrema, ties and register aliasing. |
| VFP float-to-integer conversions | Single/double signed/unsigned forms use bit-based rounding, saturation and cumulative flags; Z variants force truncation. Input exceptions and IOE thresholds are modeled, with broader hardware-vector replay still pending. |
| VFP multiply | Single/double `FMUL`/`FNMUL` use exact integer products and FPSCR rounding, DN/FZ and cumulative flags. Input/invalid/pessimistic overflow/underflow bounces and vector iteration context are modeled. Archived VFP11 results select positive default NaNs and positive flushed tiny FNMUL results; exact zeros still negate. Pipeline/pretrigger timing and other mixed exceptional-input priorities remain open. |
| VFP add/subtract | Single/double `FADD`/`FSUB` use integer alignment, cancellation and FPSCR rounding, DN/FZ and sticky flags. Signed zeros, invalid infinity operations, input exceptions, pessimistic overflow/underflow and exceptional vector iteration context are modeled. Console-observed zero operands suppress underflow ranges while retaining OFE checks. Pipeline/pretrigger behavior and other mixed exceptional-input priorities remain open. |
| VFP divide | Single/double `FDIV` use integer quotient/remainder generation and explicit FPSCR rounding, DN/FZ and cumulative flags. Divide-by-zero, invalid zero/infinity operations, input exceptions, pessimistic exponent bounces and exceptional vector iteration context are modeled. Pipeline/pretrigger behavior and mixed exceptional-input priority remain open. |
| VFP square root | Single/double `FSQRT` use integer bit-pair root generation and explicit FPSCR rounding, DN/FZ and sticky flags. Signed zero, negative invalid inputs, NaNs, input subnormal exceptions and unary vector fault context are modeled. Pipeline/pretrigger timing and hardware confirmation of contested input-exception priorities remain open. |
| VFP mixed double vectors | Add/subtract/divide and multiply select scalar D0-D3 using the decoded double-register index. Regressions cover wrapping, in-place operands and exceptional iterations. |
| VFP multiply-accumulate | Single/double `FMAC`/`FNMAC`/`FMSC`/`FNMSC` use separate integer-based product and sum rounding stages, with optional bitwise negations between them. DN/FZ, cumulative flags, either-stage input/invalid/exponent bounces and vector fault context are modeled. Preliminary MAC exponent detection and possible product overflow opposite an infinity are covered; mixed exceptional-input priority and pipeline/pretrigger behavior remain open. |
| VFP input priority and intermediate results | Archived paired console results take INV for a NaN input with DN clear, including SNaN with IOE, leaving FPSCR unchanged. MAC checks all original inputs before either stage, flushes its accumulator before optional negation, and handles a generated NaN without treating it as a new instruction input. Other mixed exceptional inputs and multi-detector priorities remain open. |
| VFP environment | Floating-point exceptions and several FPSCR modes are incomplete. `FPINST` / `FPINST2` context read/write and privilege checks are implemented, as is triggering undefined on an ordinary VFP access with restored FPEXC.EX. Comparison exception capture and MVFR0/MVFR1 reads are implemented; FPSID writes serialize without changing the ID. Other arithmetic exception detection/capture and pipeline/pretrigger timing remain incomplete. |
| CP15 | Many register operations are absent or stubbed. ARM11 translation, access-bit, domain/AP/APX/XN and alignment faults, plus ARM9 MPU checks, are implemented. Physical CPU accesses outside documented bus windows and to known failing slaves raise external aborts, including table-walk failures. ARM11 data bus failures use memory-type precision, pending CPSR.A masking, DSB draining, and console-observed FAR/WFAR preservation. Undocumented physical aliases, fine I/O slave decoding and actual transaction timing remain incomplete. |
| Cache and barrier operations | ARM11 data accesses use a 16 KiB, four-way PIPT WBWA cache with 32-byte lines, round-robin eviction, way lockdown and whole-cache/MVA/set-way maintenance. Coherent Shared peer traffic sees dirty data and invalidates stale peer copies; ARM9/devices use RAM. Optional CPU/device coherence diagnostics remain conservative. ARM9 cache contents, instruction caches, store-buffer ordering, exact SCU migration and bus timing remain incomplete. ARM11 reserved c7 encodings raise undefined according to the hardware census. Unified TLB maintenance supports full, MVA/ASID, ASID-only and MVA/all-ASID invalidation. |
| Exclusive accesses | Physical-address reservations cover the loaded byte range, allowing covered smaller stores. Same-CPU stores preserve the local monitor. Non-Shared tags are local; coherent Shared tags are invalidated by participating ARM11 stores anywhere in their aligned 32-byte line, using MMU/cache policy, SMP and SCU qualification. Nonfaulting `STREX*` consumes the reservation without reading memory. Explicit D-cache invalidation clears local tags by cache line or whole cache. Natural alignment is enforced when SCTLR A or U is set. Cache eviction and exact ARM9/device/noncoherent external-monitor behavior remain incomplete. |
| Hints | `PLD` observes the null-access latch for enabled inner-WB mappings without raising an abort; it does not fill real cache contents. `YIELD` is a no-op. |
| Fault-register capture | Synchronous ARM11 data MMU/alignment and descriptor-walk faults update WFAR with the instruction's PC-read value; imprecise external aborts preserve it. BKPT sets ARM11 IFSR to debug-event status 2 and saves instruction + 4 as LR on both CPUs and instruction states. Hardware watchpoint exceptions remain unimplemented. |
| ARM11 PMU | Per-core PMNC/CCNT count interpreter CPU cycles with enable delay, /64 division, reset, writeback, overflow flags and WFI/WFE standby exclusion. PMN0/1 have read/write/reset state and count event 0xFF. Other event sources, PMUIRQ routing and exact pipeline/exception-entry counting remain incomplete. |

Sources: [transfer instructions](../src/core/arm/arm_interp_transfer.cpp),
[instruction lookup table](../src/core/arm/arm_interp_lookup.cpp),
[VFP implementation](../src/core/arm/vfp11_interp.cpp), and
[CP15 implementation](../src/core/arm/cp15.cpp).

For ARM9, this pass did not identify a comparable missing group of ordinary
ARMv5TE integer/Thumb mnemonics. That is not a completeness claim: substantial
system-behavior gaps remain, particularly undocumented physical aliases, fine
I/O slave decoding and CP15 functionality. ARM9 MPU regions now enforce separate
instruction/data permissions,
with higher-numbered regions taking priority. The broader memory-fault work remains
unfinished.

ARM11 strict data alignment (SCTLR A) now raises data aborts before translation
or partial writes. LDRD/STRD additionally check eight-byte alignment with U=0,A=1
and four-byte alignment with U=1. ARM946E-S reserves the A bit. ARM11 legacy U=0 guest transfers now use aligned memory accesses, with
rotation for ordinary word loads and SWP; the complete FIRM ALIGN_UA entry
passes. Other silicon-specific transfer corner cases remain open.

## Current diagnostic behavior

Explicit ARM/Thumb `UDF` instructions always raise the undefined-instruction
exception. Odd-register `LDRD`/`STRD` pairs and Thumb `BLX` suffixes with bit 0
set always raise Undefined on both CPU families, independently of diagnostic
skipping. ARM9 also rejects the reserved `P=0,W=1` miscellaneous-transfer
addressing forms; the ARM11 retains ordinary post-indexed access for them,
matching the corrected paired field census and twin captures. Undefined is
checked before address generation or data faults, after ARM conditions.
Recognized ARMv6 extend/reverse, packing/selection, saturation,
parallel arithmetic and exclusive-access instructions, plus CPS/SRS/RFE/CLREX/
SETEND, also always raise undefined on ARM9, including their Thumb forms.
Failed ARM conditions still skip those instructions. Absent coprocessors
CP0–CP9/CP12/CP13 always trap on both CPU types; ARM9 also rejects CP10/CP11
(VFP). ARM11 rejects unconditional VFP forms and reserved VFPv2 decoder slots,
including unknown or read-only system-register writes and reserved memory
addressing forms. Reserved arithmetic slots preserve FPEXC/FPINST context even
with IXE set. Both CPU types reject CP14/CP15 MRRC, CP15 CDP/LDC/STC/MCRR
and every unconditional CP15 form;
ARM9 additionally rejects every User-mode CP15 MRC/MCR and every CP14 form.
Failed ARM conditions still skip these instructions. CP14 is real internal
debug hardware. ARM11 conditional CP14 MRC reads now match the complete hardware
read census in the modeled debug-disabled state: reserved fields and inaccessible
User-mode registers always trap. The 135 accepted privileged and four accepted
User encodings now return the captured IDs, per-core debug/Jazelle state,
empty rDTR data or zero-valued trace-bank reads.
Both CPU types also reject CP14 CDP/MCRR and every unconditional CP14 form.
ARM11 implements DTR LDC/STC at CRd=c5 in all seven valid addressing modes;
both N values transfer one word. P/U/W=000 and other targets trap before memory
access. Alignment/translation/permission aborts preserve the base and channel.
DSCR permits privileged writes to bits 15, 12 and 5:2; its User DCC disable bit
gates reads, writes and memory transfers. wDTR writes overwrite a full channel,
set DSCR[29], and lower that core's COMMTX line (SPI 33+2n). No external debugger
fills rDTR or consumes wDTR. Jazelle OS Control is privileged and its CD bit
gates User ID reads and configuration writes. Main Configuration models JE;
the observed c3 configuration register supports captured writes and readback.
User JIDR writes complete and are ignored, following the measured silicon
deviation from DDI0100I. JE=0 BXJ uses BX; JE=1 execution remains diagnostic.
Monitor-mode VCR, BVR/BCR and WVR/WCR registers now retain per-core state with
the DDI0360F writable masks; User access and access with no debug mode selected
remain Undefined. Comparator-triggered debug exceptions are not implemented.
Unexecuted conditional write banks retain diagnostic handling.
[Hardware test requests](hardware-test-requests.md)
records the completed D106–D108 captures and optional follow-up spaces.
Primary integer fallback decodes always raise Undefined. ARM11 Thumb
`BF20`/`BF30`/`BF40` execute WFE/WFI/SEV, with other `BFxx` encodings Undefined,
including NOP/YIELD encodings that belong to later architectures. Unallocated
ARM hint values execute as NOP. The decoder accepts measured field aliases of
BXJ, packed arithmetic, CPS/SETEND and CLREX, while rejecting reserved PLD
shapes; ARM9 retains its measured P=0 PLD and unconditional BKPT behavior.
Other unimplemented hardware instructions raise Undefined by default.
The process-only option below instead logs and skips those unimplemented
decodes on selected CPU types; it does not suppress primary integer fallbacks
or the architectural traps listed above:

```sh
3beans --firm homebrew.firm --skip-unhandled-instructions ARM9,ARM11
```

Either CPU type can be selected alone. `ARM11` includes all its cores, including
ones started later. Supported stubs and unknown CP15 register accesses retain their existing
behavior. See [scripting and CLI documentation](scripting.md#unhandled-instruction-diagnostics).

The default can trap valid hardware instructions missing from the emulator; such
a trap is not evidence that the physical CPU considers that instruction undefined.

## Hardware verification still needed

A diagnostic FIRM should record processor identity and feature registers, then
run isolated assembly probes with known operands and exception handlers. Capture
raw registers, CPSR/SPSR, exception return addresses, and relevant memory changes
before recovering to the runner and exporting results to SD. The same FIRM can
run in the emulator, with Lua extracting the same RAM records.

Test ARM9 and ARM11 separately, and record console model and execution privilege.
Prioritize the unusual VFP transfers, `BXJ` fallback, ARM/Thumb control variants,
and arithmetic flags/edge cases. Compare physical-hardware results against the
architectural requirements and emulator behavior; retain raw observations rather
than treating emulator output as the reference.

## Architecture references

- [ARM946E-S Technical Reference Manual](https://documentation-service.arm.com/static/5e8e3ee588295d1e18d3aa82)
- [ARM11 MPCore Technical Reference Manual](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2): architecture/features, VFP11 register transfers in section 17.3, and VFP programmer's model in chapter 18.
- [Nintendo 3DS ARM documentation: APSR/CPSR flags and `BXJ` note](https://lioncash.github.io/ARMBook/apsr_and_cpsr_flags.html)
