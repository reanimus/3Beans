# ARM instruction coverage audit

Recorded 2026-09-20 against the working tree containing the CP15 readback, UDF,
and `--trap-unhandled-instructions` changes. This is a source audit, not an
exhaustive instruction-conformance or hardware-validation report.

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

## Missing ARM11 integer instructions

The following valid ARMv6 instruction encodings reach the emulator's unhandled
ARM instruction path. They are ARM11 requirements, not ARM9 requirements.

| Category | Missing instructions |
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

Source: [ARM/Thumb lookup tables](../src/core/arm/arm_interp_lookup.cpp) and
[integer implementations](../src/core/arm/arm_interp_alu.cpp).

## Missing ARM11 control instructions

| Instruction | Current gap | Qualification |
| --- | --- | --- |
| `SETEND` | Unhandled in ARM and Thumb state | Implementing the instruction also requires honoring the selected data endianness. |
| Thumb `CPSIE` / `CPSID` | Unhandled Thumb encodings | ARM-state `CPS` is implemented. Tests must account for privilege restrictions. |
| `BXJ` | Unhandled ARM encoding | 3DS-specific documentation reports that it behaves like `BX`, without entering Jazelle execution. |

**Correction to the initial audit:** listing `BXJ` as missing does not establish
that 3Beans needs a Java-bytecode execution engine. The
[3DS ARM documentation](https://lioncash.github.io/ARMBook/apsr_and_cpsr_flags.html)
states that the console supports `BXJ` with `BX` behavior despite lacking Jazelle
execution. This is a documented console-specific claim, not a hardware observation
made during this audit.

Sources: [unconditional ARM decoding](../src/core/arm/arm_interp.cpp),
[Thumb lookup table](../src/core/arm/arm_interp_lookup.cpp), and
[implemented control operations](../src/core/arm/arm_interp_control.cpp).

## Missing VFP register transfers

| Instruction | Operation |
| --- | --- |
| `FMDLR` | ARM register to lower half of a VFP double-precision register |
| `FMDHR` | ARM register to upper half of a VFP double-precision register |
| `FMRDL` | Lower half of a VFP double-precision register to an ARM register |
| `FMRDH` | Upper half of a VFP double-precision register to an ARM register |

The ARM11 MPCore manual explicitly documents these operations in section 17.3.
The emulator's `readSingleD` and `writeSingleD` decoders currently reject all
encodings. This is **documented VFP11 support with a source-confirmed emulator gap;
console-specific hardware verification remains pending**.

Source: [VFP decoder and implementation](../src/core/arm/vfp11_interp.cpp).

## Implemented instructions with incomplete behavior

These are distinct from missing decoder entries. The diagnostic trap switch will
not generally detect them.

| Area | Observed limitation |
| --- | --- |
| `LDRT`, `STRT`, `LDRBT`, `STRBT` | Share ordinary load/store handlers; special unprivileged-access semantics are missing. |
| VFP comparisons | Exception-raising variants share ordinary comparison implementations. |
| VFP float-to-integer conversions | Rounding variants share implementations using host casts; the required rounding distinctions are not modeled. |
| VFP environment | Floating-point exceptions and several FPSCR modes are incomplete. `FPINST` / `FPINST2` register accesses are missing. |
| CP15 | Many register operations are absent or stubbed. MPU enforcement and MMU permission/translation fault exceptions are missing. |
| Cache and barrier operations | Several are explicit no-ops. Targeted TLB invalidations invalidate the whole emulated mapping cache. |
| Exclusive accesses | `LDREX*` / `STREX*` exist but use a simplified exclusive-monitor model. |
| Hints | `PLD` and `YIELD` are no-ops; this alone is not evidence of an architectural correctness bug. |

Sources: [transfer instructions](../src/core/arm/arm_interp_transfer.cpp),
[lookup-table T-variant TODO](../src/core/arm/arm_interp_lookup.cpp),
[VFP implementation](../src/core/arm/vfp11_interp.cpp), and
[CP15 implementation](../src/core/arm/cp15.cpp).

For ARM9, this pass did not identify a comparable missing group of ordinary
ARMv5TE integer/Thumb mnemonics. That is not a completeness claim: substantial
system-behavior gaps remain, particularly MPU protection, aborts, and CP15
functionality. MPU/MMU fault implementation is deferred to a separate pass.

## Current diagnostic behavior

Explicit ARM/Thumb `UDF` instructions always raise the undefined-instruction
exception. Other unhandled instructions normally log a diagnostic and continue.
The process-only option below enables undefined-instruction exceptions for
unhandled decodes on the selected CPU types:

```sh
3beans --firm homebrew.firm --trap-unhandled-instructions ARM9,ARM11
```

Either CPU type can be selected alone. `ARM11` includes all its cores, including
ones started later. This also covers unhandled coprocessor/VFP instruction
decodes. Supported stubs and unknown CP15 register accesses retain their existing
behavior. See [scripting and CLI documentation](scripting.md#unhandled-instruction-diagnostics).

The option can trap valid hardware instructions missing from the emulator; such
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
