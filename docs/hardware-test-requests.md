# Hardware tests for emulator implementation

## Delivered: CP14 writes, transfers and permission controls

D106–D108 provide the requested baseline and transfer captures on Old 3DS XL.
The newest paired runs `261029-025915` / `261029-030453` agree, including raw
per-instruction `.dev` records. The test project's `docs/observations/cp14.md`
is the consolidated interpretation. The emulator's independent fixture imports
7,905 records from that pair, with permission setup tested separately.

Two results supersede the earlier manual-based expectations below: a User
Jazelle ID write completes and is ignored, and the DTR's long-transfer bit does
not increase the one-word transfer length. D107/D108 also identify COMMTX:
SPI `32+2n+1` is high while core n's wDTR is empty and falls after MCR or LDC.
SPI 33 and 35 are measured; cores 2/3 and presumed COMMRX lines remain unmeasured.

The baseline requests below are retained as harness specifications and capture
history. Remaining optional work is the unexecuted MCR field space (trace
opcode1=1, other opcode1 values and Jazelle registers above c3), Monitor debug
variants, debugger receive/consume behavior and New 3DS confirmation. These
are follow-up fidelity probes rather than a request to rerun the baseline.

## Original baseline request

The next useful capture is a small CP14 write and transfer suite. Existing
captures classify the conditional CP14 register-read field space with an
ordinary destination register, but exclude most write forms. A read that faults
does not establish whether a write to the same
encoding faults, completes, or changes a write-only register.

Native 3DS behavior is the priority. GBA execution remains a stretch goal.
The privileged tests below need the bare-metal firmware harness; a test run
inside a 3DS application must identify Horizon exception handling separately
from the processor's exception entry.
Use `3ds-instruction-test-firm` for ARM9 and privileged mode variants; the
`Crucible/3ds-instruction-test` application can supply User-mode controls.

## Capture order

| Priority | Addition | Implementation decision it resolves |
| --- | --- | --- |
| First | CP14 writes to documented debug and Jazelle registers | Mandatory Undefined traps versus valid but unimplemented instructions; mode permissions |
| First | CP14 short and long transfers, CDP, MCRR and unconditional forms | Which encodings reach a coprocessor or touch memory before faulting |
| Next | Controlled DSCR permission changes | Whether debug access classification must depend on writable state |
| Later | Memory fault partial effects and exclusive monitor interactions | Register writeback, partially completed transfers and monitor lifetime |
| Optional peripheral suite | Read-only SD card detection and removal observations | Qualification timing, reset behavior and FIFO/DMA cancellation |

One Old 3DS capture is useful immediately. Repeat the first two groups on a
New 3DS when convenient, identifying the CPU/core in each record.

## What the latest paired captures already establish

The corrected `261020-214209` and `261020-214800` captures, build
`7e4d611e75e1`, provide useful write evidence outside `CP14_CENSUS`:

- `DEBUG-SYS` writes DSCR to enable Monitor debug-mode and reads the enable
  back. It also observes BCR0 writes faulting with debug disabled, then uses
  breakpoint/watchpoint register writes successfully with Monitor enabled.
- `JAZELLE_JE-SYS` executes privileged writes to Main Configuration and OS
  Control before reaching BXJ, and verifies that both registers are restored.
  These cases establish those privileged writes; they do not classify User
  writes, neighboring fields or other configuration registers.
- `CP14_CENSUS` enumerates MRC, not MCR. `COPROC_SPACE` excludes CP14 from its
  broad register-transfer sweep. The ARM9 all-Undefined read result therefore
  does not classify its writes. In particular, a helper named
  `insn_jazelle_mcr_read` still contains an MRC, not a write probe.

The source at the captured build, rather than the helper name or an archive
summary, determines which instruction actually ran. Keep the known DSCR and
privileged Jazelle writes as controls in the new suite. There is no need to
repeat the full breakpoint/watchpoint suite for the first write capture.

## Harness observations to include

Keep the raw per-case records alongside any summarized ranges. For each case,
record the instruction word, decoded fields, CPU, processor mode, input
registers/CPSR, output registers/CPSR, exception vector, saved CPSR and return
address. On ARM11 also record DFSR, IFSR and fault addresses before and after;
an Undefined instruction must be distinguishable from a data or prefetch abort.
For memory instructions, include the base register and arena bytes before and
after the instruction.

Distinguish `completed`, `undefined`, `data_abort`, `prefetch_abort`, `timeout`,
`skipped` and `excluded`. Include the exact exclusion reason. An unexecuted
encoding must never enter the completed class. Log the case identifier before
execution so a watchdog or reboot can identify the stalled instruction.

Reinitialize banked exception registers, input flags and the test arena for
each case. Restore any debug/Jazelle control state between cases. Flush the
generated instruction buffer and synchronize execution before entering it;
otherwise an older cached opcode can produce a convincing but incorrect map.

Include firmware revision/build options, binary hash, model, MIDR, boot method,
CPU frequency, initial CP15 control and initial DSCR/Jazelle controls. Supply
two consecutive runs of the same build. Identify superseded captures explicitly;
use the actual run order rather than a console RTC timestamp to order results.

## CP14 write probes

Start with the following allowlist, using an ordinary source register such as
R0. Run each in System and User mode, with an executing AL condition and a
failed EQ condition with Z clear. A failed condition is an isolation control.

| CPU | Instruction fields | Values and observations |
| --- | --- | --- |
| ARM9 | `MCR p14,0,r0,CRn,c0,0`, CRn=0,1,2 | One zero write per case; distinguish the read-only status register, data write and debug status write. The all-Undefined read census does not answer these write cases. |
| ARM11 | `MCR p14,0,r0,c0,c0,0` | Write to DIDR, a read-only identification register; record the actual exception class. |
| ARM11 | `MCR p14,0,r0,c0,c1,0` | DSCR write. Begin with debug modes disabled and preserve that condition. Record DSCR before/after in privileged code. |
| ARM11 | `MCR p14,0,r0,c0,c5,0` | DTR write in each mode. Isolate each attempt so an earlier write cannot leave the channel full and change the next result. |
| ARM11 | `MCR p14,7,r0,CRn,c0,0`, CRn=0,1,2,3 | Jazelle ID, OS control, main configuration and the additional observed register. Keep JE clear in main-configuration writes. Read back from privileged mode after a User write. |
| ARM11 | Neighboring debug fields | Vary CRn, CRm and opcode2 around DSCR/DTR with zero input. This separates exact decoding from ignored fields. |

The ten baseline encodings below use R0 and condition AL. Each gets a System
case, a User case, and a failed-EQ control in each mode: 40 executions before
adding neighboring fields. Change only the condition nibble to zero for EQ,
and clear CPSR.Z before entering it. Log the actual word executed.

| CPU | Register | AL word |
| --- | --- | --- |
| ARM9 | Status, c0 | `EE000E10` |
| ARM9 | Data write, c1 | `EE010E10` |
| ARM9 | Debug status, c2 | `EE020E10` |
| ARM11 | DIDR | `EE000E10` |
| ARM11 | DSCR | `EE000E11` |
| ARM11 | DTR | `EE000E15` |
| ARM11 | Jazelle ID | `EEE00E10` |
| ARM11 | Jazelle OS Control | `EEE10E10` |
| ARM11 | Jazelle Main Configuration | `EEE20E10` |
| ARM11 | Additional Jazelle register, c3 | `EEE30E10` |

For the ARM11 DSCR control, use the saved value with Monitor enable clear;
for Main Configuration, use the saved value with JE clear. Run the baseline
Jazelle cases with JOSCR.CD clear, and restore saved controls in privileged
code even when the probe traps. A zero write to an unknown configuration
register should be isolated from later cases; a successful write can change
state even if the matching read faults.

Keep the first capture small. Do not make a blind write sweep of every debug,
trace and Jazelle register the default: some writes change access policy or
stall a DCC transfer. Export progress before each case and use an independent
watchdog/other-core observer for a transfer that might not retire. Label timeout
separately from Undefined.

A later opt-in sweep can classify all MCR fields, including opcode1=1 trace
accesses and opcode1=7 write-only configuration registers. Reset between groups
that cannot reliably restore state. This is especially useful for determining
whether the privileged zero-valued trace read bank also accepts writes, and
whether any registers are writable despite rejecting reads.

## CP14 instruction classes and memory transfers

Run these on both CPU types in System and User mode. Use a mapped, aligned arena
and ordinary base/source registers before introducing faulting addresses.

- Test `CDP p14` over opcode1/opcode2 and representative CRn/CRd/CRm values.
- Test MCRR and MRRC over their 4-bit opcode and CRm fields, using R0/R1 as
  the general-purpose pair. Include unconditional MCRR2/MRRC2 separately.
- Test LDC/STC with coprocessor CRd=0, 1, 5 and 15, both values of the long
  transfer bit, and every P/U/W combination. Include offset zero and nonzero,
  and capture base writeback plus the arena. CRd is a coprocessor register,
  separate from the ARM base register.
- Repeat representative MRC/MCR/CDP/LDC/STC encodings with condition 1111
  (MRC2/MCR2/CDP2/LDC2/STC2). The earlier broad census excluded most CP14 forms;
  these need explicit executed records.
- For a transfer that completes with a mapped arena, repeat with an unaligned
  base, an unmapped base, and a page boundary. Record whether the transfer
  faults before touching memory and whether base writeback survives.

Use the instruction encoding definitions in the firmware assembler, with the
raw word logged as an independent check. For reference, the register-transfer
form is:

```text
MCR: cond<<28 | 0x0E000E10 | opc1<<21 | CRn<<16 | Rt<<12 | opc2<<5 | CRm
MRC: the same word with bit 20 set
```

An empty DTR can return unspecified data or have channel-dependent behavior;
do not turn a particular returned value into a fixed reset-value expectation.

## Debug state and access permissions

After the baseline probes, change DSCR's User DCC disable bit in privileged
mode, then repeat User DIDR/DSCR reads and DTR reads/writes. Restore the original
control value afterward. Record whether User accesses are rejected before
touching the channel.

Add a separate Jazelle permission control with JE kept clear throughout:
set JOSCR.CD (bit 0) first to zero, then to one in privileged code. In each
state try a User JIDR read and a User Main Configuration write of the saved
JE-clear value. Read Main Configuration back from privileged code, and restore
the controls afterward. DDI0100I A2.10.5 requires both User accesses to fault
when CD is one; with CD zero, Main Configuration is normally writable from
User mode even though its User read is not generally supported. Include a
User JOSCR write, which must fault in either state, and privileged accesses as
controls. This separates a writable permission gate from a fixed mode rule.

Monitor debug-mode can be a separate opt-in experiment. If added, log the
mode enable, User disable and vector-catch settings for every case, and restore
them explicitly. Do not mix those results into a capture labelled debug-disabled.
This would support a future stateful CP14 implementation; the current emulator
does not execute a debug monitor.

## Later memory and monitor probes

For LDM/STM, LDRD/STRD, VFP multiple transfers, SRS and RFE, place a permission
or external-abort boundary after each possible transferred word. Capture all
registers, memory and the saved fault state. Include increment/decrement and
before/after modes, base writeback on/off, and a base that aliases a transferred
register. These results distinguish precise fault reporting from partial effects.

For exclusives, perform LDREX/STREX through two virtual aliases of one physical
word, then interpose an ordinary store, another CPU's store, DMA, an exception,
CLREX or cache maintenance. Test a word inside and just outside the reservation
granule. Record STREX status and final bytes, with cacheability/shareability and
clean/invalidate sequences explicit. Successful DMA completion alone is not a
coherence observation.

For cache-policy probes, also record SCU control and each ARM11's ACTLR.SMP
bit. Compare Shared Normal write-back/write-allocate memory with coherency
disabled and enabled, using a controlled setup that cleans and invalidates
caches before changing those controls. DDI0360F section 5.7.1 makes this memory
noncacheable unless both the local SMP setting and SCU coherency are enabled;
with coherency enabled, distinguish ARM11 peer traffic from ARM9/DMA traffic.

Include both inner WB encodings: MPCore treats no-write-allocate WB as WBWA
(DDI0360F Tables 3-32 and 5-5). Add asymmetric inner/outer policies so a PAR-field
mix-up is visible: inner WBWA / outer NC versus inner NC / outer WBWA. Record
the descriptor or PRRR/NMRR and PAR; PAR bits 5:4 are inner, bits 3:2 outer.

The remaining exclusive-monitor question is the **noncoherent Shared** path.
Uncontended pairs on all seven memory types are already captured. New trials
should interpose another ARM11's store, ARM9's store or DMA between LDREX and
STREX on Shared Normal NC/WT, Shared Device and Strongly Ordered memory. Test
the same word, other words in its 32-byte block, and adjacent blocks. Record
SMP/C/SCU controls on both ARM11 cores and use explicit cache maintenance for
ARM9/DMA. Keep coherent Shared WB and Non-Shared WB as controls. This would
establish which external transactions invalidate tags and the external granule;
the internal coherent 32-byte granule does not prove those external rules.

A useful three-CPU case would prime a clean Shared WBWA line on both ARM11
cores, have ARM9 write and clean a new value, then invalidate only one ARM11
copy and record that core's first read. Compare with invalidating both ARM11
copies before either reads. This distinguishes a refill from external memory
from a possible stale clean-peer refill through direct data intervention. Use
separate trials with clean versus dirty primed ARM11 lines and record every
maintenance operation; the existing ARM9/ARM11 cases do not isolate this path.

An optional SCU register probe would resolve two remaining register details:

- With a recovery path on the other core, attempt to clear every SCU write
  permission in control bits 4:1 and record exact readback. The manual promises
  to prevent lockout but does not specify which permission bits survive. Restore
  the saved control before proceeding.
- Independently clear the calling core's GIC alias permission (bit `cpu+5`)
  and timer alias permission (bit `cpu+9`). Compare the dedicated interfaces
  (`+0x100`, `+0x600`) with fixed-core aliases (`+0x200..0x5FF`,
  `+0x700..0xAFF`). Record returned values, side effects and full abort state;
  the manual says access is denied but does not specify the bus response.
  Use the saved entry control and another permitted core to restore access.

These are control-register experiments, not a request to disable a running
system's coherency. Keep SCU enable and cache policy unchanged during them.

## Optional SD observations

In a bare-metal peripheral suite, read both controllers' STATUS, masks, option,
extended status and reset registers while inserting/removing a card and changing
the lock tab. Measure the first qualified-presence transition with a hardware
timer and state its clock rate. Repeat with detect-counter codes 0,
14 and 15, and with one controller held in reset. Record removal during pending
qualification and status while the NAND port is selected.

For a read-only transfer, remove the SD after FIFO-ready and before draining
the FIFO or running a queued NDMA request. Record remaining FIFO bytes,
DATAEND/error flags and whether DRQ continues. Do not add SD or NAND writes for
this capture; physical lock-tab write semantics are already specified by the
SD Association, and these observations concern host signals and cancellation.

## Normal-boot follow-ups (2026-10-29)

The [chainloader investigation](instruction-test-chainloader.md) now reaches
instruction FIRM through the normal NAND/boot9strap/Luma path. These additions
would help validate the newly exercised behavior on the physical Old 3DS:

- **Dirty eviction against ARM9 writes.** In a dedicated arena, let ARM11 hold
  a dirty Non-Shared WB line, then have ARM9 change a different word of its RAM
  backing. Have ARM11 access increasing numbers of lines spaced 4 KiB apart,
  recording ARM9's physical readback after each access. Include explicit clean,
  invalidate, and clean/invalidate controls, and repeat with one allocatable
  cache way. Record all 32 bytes, not just the word ARM11 changed: boot9strap's
  handoff depends on a dirty line publishing older neighboring bytes. Use a
  separate noncacheable mailbox for synchronization and a bounded watchdog;
  report replacement/race observations as INFO rather than assuming a fixed
  eviction point. Capture cache type, descriptors, SCTLR, ACTLR, SCU and way
  lockdown alongside each variant.
- **Set/way maintenance and lockdown.** Fill distinct patterns into every way
  of one set, clean or invalidate one selected way, and record physical and
  cached views. Cover clean-only, discard-only and clean/invalidate, plus all
  ways locked (the TRM specifies that way 0 remains allocatable). Restore and
  clean the arena before changing attributes or leaving the entry.
- **Monitor debug-register masks.** The current captures establish accesses
  with debug mode disabled. Add a guarded Monitor-mode read/write/reset sweep
  of VCR, six BVR/BCR pairs and two WVR/WCR pairs. Preserve their original state,
  keep comparators disabled while checking address/control masks, and clear
  VCR before intentionally provoking an exception. Label these separately
  from actual breakpoint/watchpoint hit tests. New 3Beans state/masks currently
  follow DDI0360F; these variants have not yet been replayed from hardware.
- **Startup progress records.** Persist small phase markers before and after
  `run_reset`, before `ident.txt`, and before the first entry. Include the FIRM
  build ID and inherited DSCR/SCTLR/ACTLR state. The first real chainload failed
  while clearing BCR0, before an entry name existed; such markers would make
  startup failures easier to distinguish from a test-case failure.

## Runner features suggested by the complete emulator run

The [369-entry run report](instruction-test-run-2026-10-29.md) includes paired
hardware evidence for the failing cases. These runner changes would make
future emulator investigations easier:

- **Progress outside `tc_run`.** Publish the active entry at the privileged
  entry boundary, and identify helper calls that run outside an exception-
  guarded case. The `EXCL_PROBES` sleep hang left the heartbeat naming the last
  `UNALIGNED_ACCESS` case. Keep instrumentation outside live exclusive-access
  sequences and temporary MMU/interrupt configurations.
- **Independent diagnostics for polling helpers.** Optionally bound a runner
  helper's CCNT polling loop with a private-timer/watchdog-counter observation,
  and record PMNC/CCNT plus the helper name if no progress occurs. With CCNT
  unimplemented, `svcSleepThread(2 ms)` loops in SVC mode while the ordinary
  case watchdog is inactive. This should diagnose runner infrastructure without
  altering the instruction sequence being measured.
- **Explicit autorun entry/mode filters.** An entry list and CPU/mode selection
  recorded in the run header would make physical replays of a failing group
  easier. `profile` currently records a label and does not change selection.
  Preserve the current default selection and export the requested entry list
  so the integrity checker can detect an omitted requested entry.
- **First differing generated vector.** Retain the aggregate count/hash, but
  also export the first few differing opcodes, operand registers, incoming
  NZCV and expected/actual results. The nine `INT_SWEEP` failures share the
  RSCS flag bug; a concrete vector makes that much faster to establish than
  comparing aggregate hashes. Keep random seeds and generator versions in the
  record so vectors can become independent emulator regressions.
- **Secondary-core timeout state.** Add a per-core phase marker around mailbox
  preparation, waiter-ready, first release, second release and return. On a
  timeout, export the last phase, mailbox sequence/ready/done/alive, private
  timer load/counter/control, PMNC/CCNT and GIC state from the last successful
  peer observation. Do not require another mailbox reply to diagnose a stuck
  mailbox. This distinguishes a core that never started from a core stuck
  inside an otherwise successful command.
- **Census restoration diagnostics.** Check runner A/I/F state at a safe
  boundary after each encoding, and record the first offending encoding,
  preset, mode and saved/returned CPSR before restoring it. The current
  `THUMB_CENSUS_P2` guard only identifies the leak after 65,536 encodings.
  Keep these diagnostics outside the measured instruction window.
- **Assert established unused-word behavior.** Existing physical captures
  establish that FLDMX/FSTMX do not access the trailing unused word. Promote
  the guard-page and sentinel-word observations to explicit checks, including
  the 33-word encoding for all D0-D15, little/big endian and abort/reissue.
  Preserve partial-register snapshots as observations where the architecture
  leaves their contents unspecified.

## References

- ARM11 MPCore TRM DDI0360F, sections 12.3 and 12.5, especially Tables 12-13/14.
- [ARM debug supplement DDI0379A baseline CP14 interface](https://developer.arm.com/documentation/ddi0379/a/Debug-Register-Interfaces/Coprocessor-interface/Baseline-CP14-interface)
  and [extended interface](https://support.arm.com/documentation/ddi0379/a/Debug-Register-Interfaces/Coprocessor-interface/Extended-CP14-interface).
- [ARM946E-S DDI0201D DCC register map](https://support.arm.com/documentation/ddi0201/d/debug-support/the-debug-communication-channel/debug-communication-channel-registers).
  The [complete DDI0201D manual](https://documentation-service.arm.com/static/5e8e3ee588295d1e18d3aa82),
  sections 9.9–9.10, describes the generic core's debug channel; it does not
  explain the console's all-Undefined ARM9 read census or independently prove
  its write behavior.
- ARM ARM DDI0100I, A2.10.5, for Jazelle control access and User-mode restrictions.
- [GBATEK SD host registers](https://problemkaputt.de/gbatek.htm#dsisdmmcioportsinterruptstatus)
  and [3dbrew EMMC registers](https://www.3dbrew.org/wiki/EMMC_Registers).
- The current hardware archive's CP14 read census, coprocessor census generator
  and raw exclusions; these establish which cases still need execution.
