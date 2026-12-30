# Firmware-testing shortcomings work

Scope: all requests in
`/Users/animus/Developer/3ds-firm-rs/docs/emulator-shortcomings.md`, inspected
2026-10-21 against clean emulator commit `f7de024`. This is a work ledger, not a
claim of completion. The external report and test project remain unmodified.

Primary target: native 3DS emulation and firmware testing. Per the user's
2026-10-28 scope decision, GBA mode is a stretch goal and is not required for
primary completion. GBA execution, GBA memory handoff and GBA video conversion
are deferred until the primary 3DS requirements are verified. Existing
3DS-visible legacy register and capture/DMA observability remain available.

## Requirements and completion evidence

| Report items | Required work / evidence | Current state |
| --- | --- | --- |
| 1, 2, 18 | Precise data/prefetch aborts; ARM9 MPU regions/permissions; ARM11 translation, domain, AP/XN and alignment faults; fault register state; guest-handler regression tests including fault recovery and debug access separation | ARM11 descriptor/access/domain/permission/alignment faults, ARM9 MPU checks and documented physical-window/slave decoding are implemented. The original F0000000 probe now aborts; MMU aliases and CPU-private I/O are checked. ARM11 pending aborts and corrected fault registers are modeled. Undocumented mirrors, fine I/O decode, transaction timing and multi-access partial effects remain open |
| 3 | Missing 41 integer instructions; architectural undefined encodings trap without diagnostic opt-in; distinguish valid-but-unimplemented instructions; control/VFP gaps and partial semantics from the instruction audit | All 41 listed integer instructions, BXJ, CPS, SETEND and four VFP transfers implemented and regression-tested. VFP conversions/arithmetic/context and physical-range exclusive monitors cover additional cases. The current correction distinguishes Non-Shared local tags from coherent Shared 32-byte granules and fixes inner/outer cache-policy selection; validation is recorded below. D108 CP14 write/transfer state and silicon exceptions are implemented and validated with the full build, native/CLI suites, sanitizers and production payload replay. Exact external-monitor/device behavior and broader conformance remain follow-up work |
| 4, 18 | Optional cache-coherence instrumentation with Lua observations, clean/invalidate tracking for CPU/peer/device traffic; CP15 cache/attribute registers and maintenance decoding | Diagnostic tracking and Lua reports cover CPU, DMA, GPU, DSP and CSND dirty/stale lines and maintenance. Shared Normal requires effective inner WBWA plus SMP/SCU; both inner WB encodings normalize to WBWA. The current correction selects inner policy from PAR bits 5:4 and expands the matrix to 736 policy/14 peer/130 bus cases. The normal-boot follow-up below adds ARM11 data-cache contents, replacement and set/way maintenance. ARM9 cache contents, instruction visibility and exact SCU/bus timing remain follow-up fidelity work; CP15 requirements are audited with items 1/2/18 |
| 5 | CDMA command/access-type completion; observable DMA transfers; ordering/interrupt tests. Preserve/document CPU-copy FIRM loader behavior | DMA callbacks, burst/request isolation, FIFO/endian behavior, event/loop semantics and NDMA timer/peripheral paths tested. Console CR0/manager security, AXI attribute observations, held event/abort IRQs, request routing, completion messages and flush/status handshakes are implemented. Control backpressure and kill/reuse cases are tested; slave protection/cache effects, actual bus queues and physical handshake timing remain open |
| 6 | Document device/master-clock relationships; implement ARM11 clock switching; validate timer/CPU ratios | CPU scaling and powered-core WFI handshake implemented; clock units/limits documented; validation below |
| 7 | Document exact FIRM handoff, ARM11 CP15 and SP; evaluate loader-specific profiles using actual loader sources | Entry-state table and CPU-copy behavior documented; loader profiles explicitly deferred after pinned source comparison; regression validation below |
| 8 | Machine-observable unknown MMIO/CP15 access diagnostics with address/register, width, value, direction | --trap-unknown-registers implemented for MMIO, CP15 and I2C; strict failures and diagnostic fields regression-tested below |
| 9, 17, 17a | SD response types, command/error state, image-derived CSD, HCS/CCS negotiation, CRC/timeout injection; MCU coverage; missing Y2R formats/control behavior | MCU inventory documented; SD capacity/negotiation, response selection, command fault injection, reset/abort recovery, CMD6/SCR, distinct SD/eMMC CID responses, byte-exact short blocks and card range/alignment errors implemented. Scripted physical insertion/removal and lock-tab inputs, per-host qualification counters and SD-only transfer cancellation are implemented; validation below. Card state is shared across controllers and separate by device. Y2R supports all five inputs, output packing, rotation/swizzle and partial linear blocks; FIFO/timing, larger MMC blocks and broader peripheral gaps remain open |
| 10 | Read-only or copy-on-write SD/NAND/MCU storage mode; verify original bytes remain unchanged | Session-owned copy-on-write overlays implemented; backing-file preservation and normal writable-mode tests below |
| 11 | Nonpersistent system/unit model overrides; model isolation and saved-config tests | Implemented through CLI/session BootConfig snapshots; validation recorded below |
| 12 | stderr diagnostics and machine-readable failure classification; CLI regressions | Headless errors/warnings use stderr; script-file/deadline/cancellation and typed boot/asset exit codes implemented; validation below |
| 13 | Document inability to interrupt blocking host calls and external watchdog requirement | Documented in scripting.md, including explicit external watchdog guidance |
| 14 | Make effective configuration discovery visible/predictable; startup regression | Headless startup reports absolute selected directory and unavailable-config fallback; validation below |
| 15 | Build identity/version with commit, dirty state, date; build-system coverage | Implemented for Make/Nix/Flatpak metadata paths; macOS build and CLI tests passed; native Windows/Linux execution remains unverified |
| 16 | PDC timing/LUT readback and interrupt enables; observable MCU power/reboot event; evaluate deduplicated register warnings | Register storage, VBlank masks/status, and MCU events implemented; repeated unknown MMIO/CP15/I2C warnings suppressed per register/access type |
| 19 | Native 3DS-visible legacy register state, synthetic capture FIFO and DMA request/last-request handshake; GBA mode is a stretch goal | Register state and explicit post-conversion capture source implemented with eight-line DMA requests, final-request loop termination and CPU FIFO aborts; validation below. GBA execution, memory handoff and video conversion are deferred stretch work and do not block primary completion |
| 20 | Resolve ARM-state Slint text measurement discrepancy against the hardware/Thumb result | Resolved to missing QADD16 support using the saved D116 ARM image: wrapping and right-aligned text both reproduced on the original executable; QADD16-only and inverse control runs match the corrected/original pixels exactly. Reduced caller regression added; evidence below |
| 21 | Codec pen-up sample flag and independent enable/status readback | Implemented and SPI/Lua regression-tested; payload validation below |
| 22 | Scripted POWER input, press/held MCU events and guest shutdown sequence | Implemented with emulated debounce/hold delays and reset cancellation; regression-tested; payload validation below |
| 23 | Investigate reported host crash on ARM11 stack guard overflow using a guest exception handler | Original crash reports identify empty DSP FIFO underflow; fixed in both backends and reproduced with a reduced guest program. Recursive guest stack guards and real payload exception handling verified under sanitizers; historical D120 reconstruction limits recorded below |

Requests described as considerations (loader profiles and warning deduplication)
need an explicit technical disposition, not silent omission. Peripheral and
timing implementation must follow hardware evidence; unknown bus addresses must
not all be assumed to fault without checking the console's bus behavior.

### Completion boundaries from the original report

The primary completion audit uses the report's requested resolutions. Broader
emulator conformance work is tracked separately from those requirements:

- Item 4 explicitly requests cache-discipline instrumentation, "not full cache
  emulation". `testCacheDiagnostics` checks dirty device/peer reads, stale CPU
  reads after device writes, clean/invalidate effects and Lua event fields;
  GPU/DSP diagnostic suites extend the device coverage. Actual cache contents,
  replacement and SCU timing are follow-up fidelity work.
- Item 6 requests documented device/master-clock relationships and consistent
  ARM11 frequency switching. It does not specify calibrated bus-cycle timing.
  The clock contract and switching tests are the completion gate.
- Item 7 requests handoff-state documentation and consideration of loader
  profiles. The recorded source comparison and explicit profile disposition
  satisfy the consideration step; a selector is not an unconditional feature
  requirement.
- Item 13 requests documentation of blocking-host-call timeout limits and the
  external-watchdog requirement. It does not require interrupting arbitrary
  host library calls.

These boundaries do not waive the native fault, instruction, DMA, storage,
device, automation or payload regressions requested elsewhere in the report.
GBA mode remains a stretch goal under the user's scope decision above.

The native SD card-state gap identified in the source audit now has scripted
physical inputs, delayed insertion qualification and removal cancellation;
see the 2026-10-28 SD card-state increment below. Copy-on-write remains a
separate backing-file policy, and the mechanical lock tab remains a host input.
The CPU, DMA and storage requested-resolution audits are recorded below.
D106–D108 now supply the requested CP14 write/transfer evidence. Integration
and final validation are recorded below; wider unexecuted write banks remain
follow-up fidelity work. GBA execution remains a stretch goal.

[Hardware test requests](hardware-test-requests.md) specifies the next useful
console captures, starting with CP14 writes and transfer classes excluded by
the existing censuses. It includes exact fields, initial-state controls and
observations needed to distinguish retirement, exceptions and stalled transfers.

## Evidence sources

- [3dbrew hardware overview](https://www.3dbrew.org/wiki/Hardware): processor
  identities, core counts, and clock relationships.
- [GBATEK](https://problemkaputt.de/gbatek.htm): 3DS memory maps and peripheral
  registers; ARM CP15 MPU/MMU and cache descriptions. Distinguish its ARM9-era
  tables from ARM11 extended translation formats.
- `/Users/animus/Crucible/3ds-instruction-test/docs/REFERENCES.md`: architecture
  citations, console observations, and documented conflicts. Its
  `source/insn_int.c` provides independent arithmetic reference models and
  targeted boundary vectors. No raw console result files were found during the
  initial inventory; statements in this work must distinguish documented
  observations from independently rerun hardware tests.
- [Instruction coverage audit](instruction-coverage.md) tracks missing and
  partially implemented CPU behavior separately.

## Packed arithmetic implementation

One decoder implements the 20 previously missing packed arithmetic operations.
It preserves Q/NZCV, updates GE only for ordinary signed/unsigned arithmetic,
and computes halving results without relying on signed host right shifts.
Source operands are captured before writing an aliased destination. ARM9 takes
undefined instruction for these ARMv6-only encodings regardless of the diagnostic
trap option; failed ARM conditions still skip execution.

`testPackedArithmetic` executes 28 operand pairs from the external reference
suite with three flag presets and three destination choices, across four ARM11
cores and ARM9. It also checks condition-failed instructions. Expected constants
were generated from that suite's independently maintained C models, and opcodes
assembled with Clang targeting `mpcore`; neither is described as silicon output.

Validation (2026-10-21): `nix build -L --keep-failed` passed the complete app
build, session tests (including the new packed arithmetic cases), and CLI
scripting tests. Build log: `/tmp/3beans-shortcomings-build.log`. Subsequent
changes were documentation-only. `git diff --check` passed. Remaining report
items above are not implied to be validated by this build.

## Multiply and absolute-difference implementation

Implemented UMAAL, all dual signed multiply/accumulate forms, long dual forms,
high-word forms (including rounding), and USAD8/USADA8. Unsigned host arithmetic
provides defined modulo-64-bit accumulator behavior. SMLAD uses the final
three-term sum for Q, as clarified by the reference project's documented
architecture conflict. SMUSD does not introduce an overflowing intermediate.

`testMediaMultiply` compares independent model digests across 20 targeted
boundary cases, the full 12-by-12 edge-word matrix, and 64 deterministic random
cases, under three flag presets. It exercises all cores, ARM9 rejection,
condition-failed execution, single-result source/accumulator aliasing, and both
long-result register orders. Reference generation ran under UBSan. The digest
format is FNV-1a with one 32-bit word per XOR/multiply step, in the order
Rd/RdLo/RdHi/flags, cases outermost and flag presets innermost. Expected values
come from the external project's models, not the emulator's arithmetic helpers.

Multiply validation (2026-10-21): full `nix build -L --keep-failed` succeeded,
including session and CLI scripting tests. Log:
`/tmp/3beans-multiply-build.log`. Documentation was updated after that build;
`git diff --check` passed. No claim of cycle accuracy or full ISA conformance
is made by these arithmetic regressions.

## Control instructions and VFP register transfers

Added BXJ's documented BX fallback, Thumb CPSIE/CPSID, and FMDLR/FMDHR/FMRDL/FMRDH.
Fixed ARM CPS to use bits 8/7/6 for A/I/F (the old mask used bits 7/6/5),
and to do nothing in User mode, matching the architecture and external
`insn_ctrl.c` suite. Thumb CPS shares that privilege behavior. BXJ and Thumb CPS
are undefined on ARM9 independently of the diagnostic trap option.

`testControlAndVfpTransfers` checks ARM/Thumb branch targets, failed conditions,
privilege and A/I/F mask combinations, all 16 double registers across all four
ARM11 cores, paired half-register writes/readback, FMRRD interoperability,
disabled VFP and invalid N-bit exceptions. Existing unhandled-decode tests now
use genuinely unimplemented double-transfer opcode slots rather than the newly
implemented half-register opcodes. ARM9 coprocessor default rejection remains
part of the unfinished general undefined-encoding work.

Control/VFP-transfer validation (2026-10-21): `nix build -L --keep-failed`
passed after the CPS mask regression exposed and corrected the pre-existing
A/I/F bit-position bug. Session and CLI scripting tests passed; log:
`/tmp/3beans-control-build.log`. `git diff --check` passed. General VFP exception
semantics, SETEND/data endianness, and MPU/MMU faults remain unfinished.

## ARM11 descriptor faults

Invalid first/second-level descriptors no longer alias virtual addresses onto
physical memory. Data accesses propagate faults to the instruction boundary;
prefetch faults travel with the two instruction slots and are discarded on a
branch refill. DFSR/IFSR/FAR/WFAR state is retained per core; translation queries
report failures through PAR without aborting. Debugger accesses throw host errors
without updating guest fault registers. ARM single-transfer base writeback is
restored on abort, and exception return can retry after descriptor repair.

`testTranslationFaults` covers all four ARM11 cores, ARM/Thumb load/store faults,
section/page status and write bits, pre-index writeback, independent fault-register
state, guest handler return/retry, host-read isolation, and a branch discarding a
speculatively fetched section fault. It does not establish MPU protection,
permissions, physical bus errors, multi-transfer/cross-page restart semantics,
or fault-producing hardware watchpoints (WFAR currently has register state only).

Reference: [ARM11 MPCore TRM](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2),
sections 3.4.14–17, 3.4.19, 5.9–10. GBATEK's CP15 register overview independently
identifies these register encodings. Hardware bus-error coverage needs a separate
mapping audit; it cannot be inferred simply from missing host memory pointers.

Descriptor-fault validation (2026-10-21): full `nix build -L --keep-failed`
passed with the new guest-abort tests, existing session tests, and CLI scripting
tests. Log: `/tmp/3beans-mmu-build.log`. `git diff --check` passed. The broader
requirements in items 1, 2 and 18 remain open as recorded above.

## ARM11 access permissions

TLB entries now retain descriptor permissions, format and S/R attributes.
Data accesses check current CPU privilege and domain control; instruction
fetches also enforce XN. The fetch fast path rechecks at 1 KiB boundaries so
legacy small-page subregions cannot share an inappropriate permission result.
Domain changes and CPU mode changes invalidate the instruction pointer cache.
Translation queries use the requested read/write and privilege combination.

`testMmuPermissions` exercises section, large-page and small-page mappings on
all four ARM11 cores across AP/APX values, domain modes, privilege and direction.
It checks fault classification/address, denied-write isolation, PAR, XN versus
data access, domain-manager bypass and legacy subpage instruction fetches.
Additional tests cover S/R read-only permissions, cached S/R attributes and
DACR changes without invalidation. These are architecture-based emulator
regressions, not observations from a new hardware run.

Reference: ARM11 MPCore TRM sections 5.5.1–5.5.3 and Table 5-1. The subsequent
sections below record ForceAP and unprivileged-transfer completion. ARM9 MPU,
alignment, physical bus faults and multi-access restart semantics remain open.

Permission-matrix validation (2026-10-21): full `nix build -L --keep-failed`
passed session and CLI tests; log `/tmp/3beans-permissions-build.log`.
The expanded S/R and cached-permission regressions also passed the full build
and both test suites; log `/tmp/3beans-permissions-cache-build.log`.
`git diff --check` passed. Coverage documents now distinguish implemented
permissions from the remaining fault and access-semantics gaps.


## Unprivileged word/byte transfers

LDRT, LDRBT, STRT and STRBT now pass an explicit User-access request through
CP15 reads/writes, including split accesses. This does not change CPSR or use
a shared privilege override that could leak into instruction fetch, exception
entry, subsequent instructions or debugger operations. ARM9 will use this
request when MPU checks are implemented; its protection is still unfinished.

The guest regression matrix covers all four ARM11 cores, User/Supervisor mode,
ordinary versus T transfers, byte/word width, immediate/shifted-register offsets,
increment/decrement, failed conditions, and privileged-only/user-read-only/user-RW
mappings. Assertions include data, unchanged CPU mode, post-index writeback,
DFSR/FAR/SPSR/LR on abort, and absence of leaked User privilege after a fault.

Reference: [ARM Architecture Reference Manual DDI 0100I](https://documentation-service.arm.com/static/5f8dacc8f86e16515cdb865a),
LDRT/LDRBT/STRT/STRBT descriptions and Addressing Mode 2. These instruction
semantics are distinct from the still-open multi-access/unaligned restart work.

Validation (2026-10-21): full `nix build -L --keep-failed` passed the session
and CLI scripting tests, including the new T-variant matrix. Log:
`/tmp/3beans-unprivileged-build.log`. `git diff --check` passed.


## ARM11 access-bit faults

SCTLR ForceAP (bit 29) now checks descriptor AP[0] during table walks when XP
is enabled. Failing descriptors are not cached, so software can repair AP[0]
without invalidating the TLB. Access-bit faults precede domain and permission
checks, including domain-manager access; invalid descriptors still produce
translation faults. Section and page faults report status 3 and 6 respectively.

Tests cover all four ARM11 cores, section/large/small mappings, denied/client/
manager domains, loads/stores, deferred prefetch faults, PAR reporting, repair
without invalidation and the XP/ForceAP disable cases. These tests are based on
ARM11 MPCore TRM sections 5.5.4 and 5.9.4 and its fault-status table; they are not a
new hardware measurement. The remaining MPU/alignment/bus and restart gaps
are unchanged.

Access-bit validation (2026-10-21): `nix build -L --keep-failed` passed the
complete app build, session regressions and CLI scripting tests. Log:
`/tmp/3beans-access-bit-build.log`. `git diff --check` passed.


## ARM9 MPU enforcement

Implemented eight region registers, standard/extended instruction and data
permission views, and cacheable/bufferable register readback. Region 7 has the
highest priority; denied overlays do not fall through, and uncovered addresses
abort while the MPU is enabled. All legal sizes, including a 4 GiB background,
use bounded host arithmetic. Reserved sizes are treated as disabled and reserved
AP values deny access; these deterministic choices do not define hardware behavior
for architecturally unpredictable configurations. Misaligned region bases are
masked to region alignment, also without a hardware guarantee.

Checks apply to TCM as well as external memory. Instruction fallback reads now
use an explicit fetch path, keeping instruction permission separate from data
permission. The ARM9 T variants use the same User-access request as ARM11.
Guest faults use the existing deferred prefetch/data-abort transport; ARM9 has
no architectural DFSR/FAR added. Cache attributes are retained only; cache
coherence instrumentation and alignment/bus fault work remain open.

`testMpu9` covers standard/extended aliases, separate AP values and modes,
ARM/Thumb load/store aborts and saved state, highest-region denial, executable-only
memory and execution revocation, missing regions and disabled protection.
Additional cases cover every legal region size and outside boundary, 4 GiB
coverage, disabled overlays, ITCM read/write/fetch protection, and all four
unprivileged word/byte transfer variants.

Source: ARM946E-S TRM DDI 0201D, sections 2.3.6–2.3.9, chapter 4, and section
5.5. The official PDF was downloaded and read locally after web extraction timed
out. The initial full `nix build -L --keep-failed` passed session/CLI tests
(`/tmp/3beans-mpu-build.log`). The expanded boundary/TCM suite also passed the
full app build and both test suites (`/tmp/3beans-mpu-boundaries-build.log`).
`git diff --check` passed. These are synthetic guest tests, not hardware runs or
a claim of complete ARM9 abort/restart semantics.

## Per-run system and unit types

Added `--system-type 0|1|2` (automatic/Old/New) and `--unit-type 0|1|2|3`
(retail/development variants). Absence inherits saved settings; explicit zero is
an override. Values are retained by the session across resets and stop/start,
then copied into BootConfig. Neither option mutates Settings. Unit-info reads
now use the boot snapshot, so later GUI edits cannot silently change a running
core's identity. The hardware dialog identifies active temporary overrides and
continues to edit saved defaults. Repeated options use the last supplied value.

CLI regressions cover every combination, reset/stop-start lifetime, explicit zero
against nonzero saved settings, a subsequent process inheriting unchanged saved
defaults, repeated options, missing values and invalid values. Session regressions
check Settings isolation, boot snapshot stability and inheritance after clearing
the overrides. The full application build also compiles the desktop integration.

Validation (2026-10-21): `nix build -L --keep-failed` passed the complete
application build, session tests and CLI scripting suite; log
`/tmp/3beans-model-overrides-build.log`. `git diff --check` passed. Item 11 is
complete; this does not close the other automation and hardware requirements.

## Configuration discovery and diagnostic streams

Headless startup prints the absolute selected configuration directory on stderr
before loading it, and identifies fallback to defaults if the file cannot be
opened. Discovery precedence is retained: explicit directory, local ini, platform
directory. No settings file or directory is created by discovery.

A dedicated optional error-output sink routes headless script failures and
tracebacks, console warnings and console errors to stderr. Desktop and embedded
session users retain the existing output callback unless they supply the new
sink. Normal print/log/buffer output remains on stdout. This does not yet reroute
the core's hardware logging macros or classify failures; item 12 remains open.

CLI tests inspect stdout and stderr independently, verify unchanged settings,
exercise all three discovery branches, and verify that missing defaults are not
created. The scripting guide explicitly calls for an external watchdog when host
calls must be bounded, completing the documentation request in item 13.

Validation (2026-10-21): full `nix build -L --keep-failed` passed session and
CLI scripting tests; log `/tmp/3beans-diagnostics-build.log`. `git diff --check`
passed. Item 14 is complete; item 12 still needs failure classification.

## Direct-FIRM entry-state audit

The scripting guide now records ARM9/ARM11A CPSR, SP, LR, general registers,
CP15 control and TCM/protection defaults, plus secondary-core and polling-stub
qualifications. It explicitly documents that all FIRM copy methods use a direct
RAM copy and do not test guest DMA drivers.

The original local Luma checkout was absent during this audit. Read upstream
revision `144f55305ec3e62b6e25207865df527b31abae1e` instead, and compared the
already-cited boot9strap revision `934e10092a9caab0dbc83038449878862b7fc7f7`.
Pinned links are in scripting.md. This Luma revision places chainloader locals
on an ITCM stack, so the report's FCRAM argv description must not be generalized
to it. Its stack-top symbol is not necessarily the final SP after compiled C
frames. boot9strap's r2 also contains its minor version. No claim is made about
an uninspected GodMode9 revision or captured silicon state.

Disposition of the requested profile consideration: defer named profiles until
versioned loader entry records exist. Preserve the explicit generic ABI and
normal boot through actual loader code for loader-dependent tests. A few changed
register constants would not reproduce inherited boot-ROM and peripheral state.

FIRM Lua tests now assert initial stacks, zero registers and argv placement;
session tests check fresh ARM9 TCM/control and all ARM11 control/TTBR0/DACR
values after reboot. The existing Old/New FIRM test loop covers both models.

Validation (2026-10-21): full `nix build -L --keep-failed` passed session and CLI
tests; log `/tmp/3beans-handoff-audit-build.log`. `git diff --check` passed. Item 7's
documentation and profile-consideration requests are complete. The CPU-copy
documentation portion of item 5 is complete; DMA implementation remains open.

## ARM9 architectural coprocessor rejection

Absent ARM9 coprocessors CP0–CP13 now raise undefined without diagnostic opt-in,
including VFP and unconditional coprocessor forms. ARM946E-S CP15 CDP/LDC/STC
and User-mode MRC/MCR also raise undefined, as explicitly required by DDI 0201D
section 2.3 (page 2-7). CP14 debug hardware is present (section 2.1), so it stays
separate from absent units; no claim is made that its operations are implemented.
CP15 MRRC/MCRR are not conflated with the overlapping LDC/STC encoding class.

The guard runs after condition evaluation and before register or memory effects.
The trap-policy matrix now distinguishes architectural faults from selected
diagnostic faults, tests CP14 separately, and still exercises exception return.
A dedicated ARM9 matrix covers all 14 absent coprocessor numbers, all seven
dispatch families, conditional/unconditional and failed-condition encodings,
plus User-mode CP15 reads/writes and unchanged control/destination registers.
General ARMv5TE undefined-space auditing and the remaining VFP/control behavior
are still open under item 3.

The coprocessor changes passed the full macOS Nix build and both session/CLI
regression suites (log: /tmp/3beans-arm9-coprocessors-build.log).

## Default undefined exceptions and explicit skipping

Unknown ARM/Thumb instruction fallbacks now trap by default on both CPU types.
The process-only `--skip-unhandled-instructions ARM9,ARM11` option enables
logging/skipping for selected types; `--trap-unhandled-instructions` can re-enable
traps. Options are applied in order, with the last selection per type winning.
All ARM11 cores share the policy. Neither option suppresses explicit ARM/Thumb
UDF or the architectural ARM9 coprocessor exceptions described above.

CLI tests cover the default, each CPU type, combined/repeated lists, mixed option
ordering, invalid inputs, start/reset/restart persistence, and UDF exception entry
and return addresses while skipping is enabled. The existing session matrix covers
all five cores and both policies. Tests restore their original session policy.

Validation: full `nix build -L --keep-failed` succeeded on macOS, including session
and CLI scripting suites (log: /tmp/3beans-skip-instructions-build.log).

## MCU power events and register inventory (items 9/16, partial)

MCU register 0x20 now latches the first command containing power-off (bit 0),
full reboot (bit 1), or normal reboot (bit 2), following 3dbrew's I2C register
reference: https://www.3dbrew.org/wiki/I2C_Registers#Device_0 . The scheduler
stops after the requesting instruction in debug and normal execution; direct
core execution cannot resume a terminated core. Guest state stays inspectable.
Lua runFrame/step return poweroff/reboot, matching callbacks run once per core
lifetime outside the MMIO stack, and getPowerRequest returns the raw command.
Resume rejects the terminal state; explicit reset or stop/start clears it.
Simultaneous power-off/reboot bits use a documented reporting convention while
retaining the raw bits, not a claim about hardware priority. Physical reset
latencies, reboot retention, FCRAM-only reset and sleep notification remain
unmodelled. (Superseded: reboots now continue into a new boot with the retention
rules in docs/scripting.md, and bits 3/4 are handled.) Added the requested inventory of supported MCU registers.

Validation: full macOS nix build succeeded with session and CLI scripting suites
(/tmp/3beans-mcu-power-build.log). Guest STRB tests on ARM9/ARM11 exercise normal
and debug scheduler paths, both reboot bits and power-off, no execution after the
request, retained reasons, repeat requests and reset. Lua tests cover once-only
callbacks, callback lifecycle restrictions, raw request access, callback failures,
resume rejection, and reset/stop/start. PDC timing/LUT and IRQ enables, unknown
access deduplication, and the other peripheral requirements remain open.

## PDC register storage and VBlank masking (item 16)

Both PDC blocks now store the timing/configuration words at 00–4C and 5C–64,
plus framebuffer B addresses. Sync-disable and overscan-color masks follow
3dbrew's external GPU register reference. The 256-entry 24-bit LUT has separate
state per controller, indexed access, increment-on-read/write, and 8-bit wrap.
The index is write-only; its emulator read value is zero. H/V counters are
explicit read-only zero placeholders rather than unknown-register accesses.
Source: https://www.3dbrew.org/wiki/GPU/External_Registers#LCD_Source_Framebuffer_Setup
The local open_agb_firm_cn/libn3ds lcd.h and gfx.c independently identify the
VBlank mask and the register upload sequence.

VBlank delivery now requires controller enable and its own mask (bit 9) clear;
unmasking HBlank/error cannot accidentally enable it. Enabled controllers latch
current-buffer status and VBlank status at the frame boundary. Status bits are
write-one-to-clear without changing buffer selection. This does not model exact
interrupt-line timing, HBlank/error events, or changing refresh rates. LUT,
timing, and framebuffer B storage does not imply those fields affect rendering.
Warning deduplication remains open pending the broader structured-diagnostic work.

Validation: full macOS nix build succeeded, including both session/CLI suites
(/tmp/3beans-pdc-registers-build.log). Tests exercise every retained timing word
on each screen, byte/halfword lane preservation, masked bits, counter write
protection, all 256 LUT entries, read/write wrap and partial entry writes,
framebuffer B readback, all eight interrupt-mask combinations with controller
enable on/off, separate interrupt routing, status acknowledgement, and reset.


## Copy-on-write storage (item 10)

Added process-only --copy-on-write for SD, NAND and MCU RAM. A session-owned sparse
512-byte-page overlay intercepts writes while backing SD/NAND files are opened
read-only. Both controllers and resets share the same overlay keyed by mounted
path. Stop/start and scripting resets do not discard it; process/session teardown
does. MCU RAM writes update the overlay immediately, never create/update the
backing file, and reload correctly even when no MCU file exists. NAND CID/OTP/model
metadata reads also use the overlay on reboot. Overlays are not exported or
committed. Cartridge saves and explicit Lua file operations are outside its scope.

Storage reads now zero-fill short/EOF reads rather than exposing uninitialized
stack data. Overlay reads use 64-bit file seeks on Windows and POSIX; normal
persistent write paths retain their existing behavior. This does not implement
SD card write-protect semantics or the pending SD protocol/error-state changes.

Integration tests issue SD/MMC commands through ARM9 MMIO, write across page
boundaries to SD and NAND through both controllers, read via the other controller,
verify neighboring bytes, and check persistence across reset/stop/start. Tests
use read-only backing permissions on POSIX, existing and missing MCU files, normal
exit and script failure, and verify original bytes (or file absence) afterward.
A fresh process sees the original images. Dedicated normal-mode images confirm
SD/NAND/MCU writes still persist without the flag.

Validation: final full macOS `nix build -L --keep-failed` passed, including session
and CLI scripting suites (/tmp/3beans-cow-final-build.log). Windows/Linux runtime
validation of the new option has not been performed in this environment.


## Strict unknown-register diagnostics (items 8/16)

Added process-only --trap-unknown-registers. Unknown CPU MMIO, CP15, and I2C
MCU/camera/LCD registers or device accesses raise a typed host error with space,
initiating CPU, address/register selector, width, direction, and write value.
MMIO reports the original address/CPU before existing alias resolution.
This pauses desktop execution and marks headless scripts failed even if Lua
pcall catches the access exception. It does not inject a guest exception or
roll back earlier instruction/transaction effects. Default behavior remains
warning-only, with unknown MMIO/CP15/I2C warnings deduplicated per core lifetime
by space/CPU/register/width/direction when warning logging is compiled in.

CP15 selectors encode CRn/CRm/opcode2; existing opcode1-insensitive dispatch is
not expanded by this diagnostic. Known stubs and reserved bits of recognized
registers are not rejected. I2C addresses encode bus/device/register; the existing
camera parser's 8-bit address limitation remains. Other device warnings are
not globally deduplicated. This explicitly resolves the report's suggestion
to consider repeated unknown-register warning suppression without hiding
different widths or read/write mistakes.

CLI regressions exercise MMIO reads/writes of several widths, guest LDR/STR,
CP15 MRC/MCR on all five CPU cores, retained policy on reset/stop/start,
unknown MCU reads/writes, camera writes and unknown devices with initiator
identity, and MMIO aliases. Tests check diagnostic fields, unsuppressible
headless failure through pcall, and default zero/ignored behavior.

Validation: final full macOS nix build and session/CLI scripting suites passed
(/tmp/3beans-register-diagnostics-alias-build.log). Release tests use LOG_LEVEL=0;
strict diagnostics are tested independently of logging, while warning-mode
suppression is source-reviewed and compiled but not runtime-tested in that build.

## ARM11 clock switching and timing contract (item 6)

ARM11 instruction scheduling now scales at 1x/2x/3x while the master clock stays
268111856 Hz. Per-core fractional remainders carry across instructions and debugger
yields. ARM9, LCD frame intervals and the device scheduler keep their base units.
Supported SoC modes 0/1/2/3/5 follow 3dbrew PDN_LGR_SOCMODE and the local libn3ds
pdn.h mode definitions; mode 2 is no longer incorrectly treated as mode 0.
Undocumented modes 4/6/7 retain the last applied mode. Old 3DS ignores requests.
Source: https://www.3dbrew.org/wiki/PDN_Registers#PDN_LGR_SOCMODE

Switching requires WFI (not merely WFE) on every powered-on ARM11 core; powered-off
cores do not block it. A request made after cores entered WFI is also applied.
The existing status/IRQ and FCRAM mapping updates remain. Active private timers
retain their counts and reschedule at the new scale. Private timer readback now
accounts for the terminal tick and does not exceed the loaded value. Deadlines
round up to master-cycle resolution, fixing the zero-delay autoreload scheduler
loop at 3x with a zero reload. Sub-master-cycle timer periods are explicitly
quantized; this is not a cycle-accurate timer or PLL model.

Documented master/CPU/timer/LCD/SD units and the limits of timing fidelity in
scripting.md. Tests cover all five processors in every supported mode, exact
instruction-count/master-cycle ratios across debugger yields, scaled ARM11 timers,
unchanged ARM9 timers, pre-WFI and WFE gating, powered secondary-core gating,
requests made while idle, completion acknowledgement, invalid modes, Old 3DS,
active timer count preservation, and progress with a fast zero-reload timer.
An initial test incorrectly expected timer IRQ status with IRQ generation disabled;
the setup was corrected to enable it. Final full macOS nix build and both session
and CLI suites passed (/tmp/3beans-clock-switch-final-build.log).

## SD/MMC capacity and HCS negotiation (items 9/17, partial)

CMD9 now builds an image-derived CSD and packs it as shifted TMIO R2 words,
matching the reconstruction in local libn3ds source/drivers/tmio.c and capacity
parser in source/drivers/mmc/sdmmc.c. SD images up to 2 GiB use legacy geometry;
larger images use SD CSD v2. NAND uses a conservative legacy MMC description
without advertising MMC v4/EXT_CSD support. Geometry rounding and saturation
are documented, including tiny synthetic images. Image sizes are queried with
64-bit file APIs on Windows/POSIX.

ACMD41 requires voltage negotiation and host HCS for high-capacity images before
setting ready/CCS and enabling sector addressing. Both controllers share the
negotiated addressing mode; CMD0 clears it and can cancel APP_CMD. Added SD RCA
assignment and select/deselect state, plus quiet acceptance of ACMD6/ACMD42.
These do not establish a complete protocol state machine. CID generation,
response-type controls, transfer error/status handling, CRC/timeout injection,
card detect/write protection and command timing remain open.

Reference: GBATEK SD/MMC register/CSD sections (https://problemkaputt.de/gbatek.htm),
with the local libn3ds driver providing an independent decoding implementation.
The attempted 3dbrew SD/MMC page was empty; no claim relies on it.
Tests reconstruct and decode CSD fields independently, covering 4-KiB/unaligned/
16-MiB images and POSIX sparse 1/2/3/5-GiB images, including size beyond 4 GiB.
They verify NAND geometry, absent/present HCS, OCR inquiries, SDHC sector versus
SDSC byte addressing through the other controller, RCA/select state, and CMD0
addressing reset. Sparse large-image tests are not run on Windows to avoid
allocating multi-gigabyte non-sparse fixtures.

Validation: final full macOS nix build and session/CLI scripting suites passed
(/tmp/3beans-sd-capacity-final-build.log). No new physical-card or Windows runtime
comparison was performed for this change.

## SD command fault injection and response modes (items 9/17, partial)

Added emu:injectSdFault(controller, "crc"|"timeout"|"none"). Each controller holds
one pending injected fault, consumed by its next eligible response; no-response
commands skip both faults and CRC-free R3 skips CRC faults. Failures occur before
card command dispatch, leave the prior response intact, and do not start a data
transfer or publish command-complete. Pending faults are cleared by core replacement.
The API can be called from callbacks; duplicate pending requests and invalid
controllers/kinds are rejected.

Modelled response CRC and command timeout status/detail bits, detail reset on the
next command, and fixed detail bit 13. Existing W0C status acknowledgement and
mask/unmask IRQ paths now carry these errors. Added explicit response selection,
no-response suppression, length-mismatch CRC errors, missing-response timeouts,
and illegal configuration/type status. Automatic mode ignores manual data flags.
Sources: GBATEK SD_CMD and SD_ERROR_DETAIL_STATUS descriptions, and local libn3ds
include/drivers/tmio.h. GBATEK says error detail is read-only/auto-cleared, whereas
the local header's W0C comment is tentative; implementation follows GBATEK here.

Timeout injection reports immediately, without SDCLK delay. Busy signaling,
data-phase errors, complete command-state validation, cancellation of earlier
queued transfers, soft-reset recovery, and peripheral command coverage remain
open; this is not a complete SD/MMC transport model.

Validation: full macOS nix build and session/CLI suites passed
(/tmp/3beans-sd-faults-build.log). Lua/MMIO tests exercise both controllers,
isolation, one-shot consumption, no-response/R3 exclusions, duplicate/cancel
handling, status/detail fields, IRQ masking/unmasking, W0C acknowledgement,
response preservation, retry success, no data activity on failed reads/writes,
explicit response mismatch errors and illegal modes, auto behavior, and reset.

## SD/MMC controller reset and abort recovery (items 9/17, partial)

Both TMIO controllers now expose clock/option/stop/soft-reset registers, with
byte-write masks. Active-low software reset clears responses, error/IRQ flags,
stop action, clock bits 8/10 and restores option 0x40EE. Commands cannot execute
while held. Reset, explicit CMD12 and stop bit 0 cancel queued block tasks and
withdraw DRQ; draining retained read data cannot restart/complete an aborted
transfer. New reads replace stale FIFO contents, and new writes discard stale
read data without losing host-prefilled write payloads. Core scheduler task
cancellation removes only the selected controller's pending read/write events.

Soft reset preserves negotiated SDHC addressing and pending injected faults.
FIFO16 reads zero while held; contents remain available after release. Exact
FIFO pointer rewind/dual buffering are still absent. Clock/timeout/bus-width
fields are stored without serial timing. Auto-stop selection is retained but
block-count termination still follows the existing model, without precise
automatic CMD12 response/interrupt behavior. Card detect/write protect and
data-phase faults remain open.

Evidence: GBATEK TMIO reset/clock/option register description (local scrape
/tmp/3beans-gbatek.md); libn3ds include/drivers/tmio.h confirms 3DS offsets,
active-low reset, and stop bit 0's transfer-abort meaning. GBATEK labels several
option fields unknown; bit14 is held at one and bit8 retained, not claimed as
hardware-verified behavior.

CLI tests cover both controllers/FIFO widths, queued-write cancellation with
image readback, queued-read cancellation, post-abort draining, reset-held
register/command behavior, recovery, prefilled writes following reads, retained
fault injection, and SDHC-addressing retention using sparse image fixtures.

Validation: full macOS `nix build -L --keep-failed` passed, including session
and CLI scripting tests, with the final FIFO-status regression included. Log:
`/tmp/3beans-sd-reset-verified-build.log`. `git diff --check` passed.

## Build identity (item 15)

`--version` prints commit, clean/dirty/unknown state, UTC date and date kind before
GUI/configuration/asset initialization. It works with `--headless` without a
script. Make generates a header used by the CLI and refreshes it on incremental
builds. Git-backed builds count tracked-file changes; untracked files do not
alter the dirty flag. An archive without metadata reports unknown, not clean.

Nix passes flake revision/dirty state and lastModified via SOURCE_DATE_EPOCH;
reproducible dates are labelled source-epoch rather than build-time. The Flatpak
wrapper carries validated metadata in ignored meta/build-identity.mk so stripping
.git from its source copy does not lose provenance. Native Make builds use UTC
build time unless SOURCE_DATE_EPOCH is provided. Explicit packaging overrides
are supported and documented in scripting.md. Windows and Linux use the same
Make/CLI implementation; native platform reruns remain to be performed.

Validation includes CLI subprocess checks for ordinary/headless version output,
no stderr, field syntax, ignored missing script/assets, and unchanged settings.
A temporary Make fixture also verified unknown archives, Flatpak metadata,
explicit overrides, clean/dirty Git state, precedence over stale transport
metadata, SOURCE_DATE_EPOCH formatting on macOS, and unchanged header timestamps for
reproducible inputs. The fixture did not build a complete Flatpak package.

Full macOS `nix build -L --keep-failed` passed, including session and CLI
scripting suites (log: `/tmp/3beans-version-build.log`). The installed executable
reports revision f7de0243918443a34b351e3aebed92e8bf4538c7, state dirty, and a
source-epoch timestamp. `git diff --check` passed.


## SD CMD6 and SCR discovery (item 17a)

SD CSD now advertises class 10. CMD6 supplies the 64-byte switch status for default
and high-speed group-1 functions, with check/set/no-change semantics. Unsupported
function requests return F in the affected group and cancel all state changes;
other groups support only function zero. Selected speed is shared by controllers,
survives host reset, resets on CMD0, and changes CSD TRAN_SPEED between 32h/5Ah.
SCR now reports SD_SPEC=2 and 1/4-bit bus support instead of all zeroes. This
allows drivers checking SCR before CMD6, as well as libn3ds checking CSD class 10,
to discover the feature. FIFO/DRQ and data-end behavior use the existing transport.

Evidence: SD Association Physical Layer Simplified Specification 2.00, sections
4.3.10, 5.3 and 5.6 (university-hosted PDF linked in scripting.md, local parsed
copy /tmp/3beans-sd-spec.md); GBATEK class-10 command listing and CMD0 reset notes;
libn3ds source/drivers/mmc/sdmmc.c consumes support bit [401] and requests function
1. The synthetic profile uses 100mA for supported combinations and zero for
invalid combinations; this is not a measured physical card value. Function
selection is immediate, without serial-bus timing, busy delays or speed-dependent
throughput. Precise switching after the data phase remains unmodelled. MMC's
separate SWITCH/EXT_CSD protocol remains unsupported by its legacy profile.

Regression coverage: both controllers and FIFO widths, check versus set, all
unsupported groups, cancellation atomicity, no-change queries, CSD discovery and
speed, shared selection, host reset versus CMD0, injected CRC failure, invalid
state/reserved argument/MMC rejection, SCR contents, and data-end IRQ timing.

Validation: macOS `nix build -L --keep-failed` passed the full application
build and session/CLI suites, including CMD6/SCR regressions (log:
`/tmp/3beans-sd-switch-build.log`). Subsequent edits were documentation-only;
`git diff --check` passed. No physical-card or native Windows/Linux run is claimed.

## Failure classification, first stage (item 12, partial)

Headless exit codes now distinguish top-level script-file load errors (3),
terminal deadlines (4) and session cancellation (5) from runtime errors (1) and
argument errors (2). Classification uses LUA_ERRFILE and explicit session
terminal state; it does not parse diagnostic strings. Codes reset at the next
script run, preserving desktop recovery. Lua syntax errors, nested io/require
errors, and boot failures still use runtime code 1. Full boot/asset-versus-runtime
classification remains open: the binding currently converts host exceptions to
Lua strings, so preserving an error category across traceback/pcall without
misclassifying handled failures requires a further design change.

CLI regressions cover missing top-level files, syntax/runtime failures,
misleading error messages, ordinary/pcall/coroutine deadlines, and caught boot
errors recovering successfully. Session tests assert cancellation code 5 and
successful subsequent execution returning code 0. No claim of complete item-12
coverage is made by this first stage.

Validation: final macOS `nix build -L --keep-failed` passed, including session
cancellation/recovery assertions and CLI classification tests. Log:
`/tmp/3beans-failure-codes-final-build.log`. The first test run correctly exposed
a fixture that failed during CLI preflight instead of inside Lua; the fixture
was corrected to remove the boot-path override from within Lua before startup.
`git diff --check` passed.


## Boot/asset failure classification (item 12, second stage)

Native asset-open failures now use exit code 6, invalid boot images and core
initialization failures use 7, including CLI preflight and Lua boot/path methods.
Typed C++ exceptions become opaque Lua userdata carrying the code and message;
traceback handling preserves the category without matching diagnostic strings.
Caught failures do not mark the session failed. Rethrowing the original value
preserves its code; converting to text loses it by design. Ordinary Lua io/require
errors remain runtime code 1. This changes caught native error values from
strings to userdata: callers must use tostring(err) to inspect/format a message.
The scripting reference documents this compatibility detail.

CLI coverage includes missing assets, short boot ROMs, malformed FIRM images,
pcall/xpcall rethrows, coroutine propagation, callback failures, caught recovery,
and converting a native error to a string or raising a later unrelated error.
The first-stage deadline and cancellation tests remain enabled. This does not
claim that arbitrary script-created errors or all underlying device exceptions
are assigned an I/O category; those remain general runtime failures unless the
specific host boundary supplies a typed exception.

Validation: final macOS `nix build -L --keep-failed` passed all session/CLI
regressions (log: `/tmp/3beans-host-errors-final-build.log`). The first run found
an existing FIRM test indexing the former string error; its message assertion now
uses tostring, matching the documented typed-error API. `git diff --check` passed.


## DMA control and transfer correctness (item 5, partial)

Inspection of the stubbed instructions exposed a shared burstReq variable: one
waiting channel could overwrite another's request type, and even unconditional
DMALD/DMAST chose their lengths from it. Request flags are now per channel;
unconditional transfers use CCR burst lengths, single conditional transfers use
one beat, and burst conditional transfers use CCR lengths. 128-bit beats join the
existing widths, split into 32-bit memory operations. DMAST validates FIFO data
availability before popping/writing, raising fault bit13 with unchanged DAR and
destination instead of invoking queue::front on an empty queue. Reserved sizes
and undefined opcodes raise instruction/operand faults.

DMAGO A0/A2 now distinguish the channel's secure-state readback. This does not yet
enforce AXI security permissions or reject an already-active destination channel.
DMARMB/DMAWMB explicitly complete under the synchronous memory model, rejecting
manager execution. Debug DMAKILL's existing synchronous cleanup is now exercised
for fault recovery, FIFO discard and preventing a killed waiter from restarting.
DMAFLUSHP now parses/validates its operand, but actual peripheral flush/acknowledge
protocol remains absent; an asserted external DRQ must not simply be cleared by
an instruction in the controller. MFIFO capacity/cache/access attributes, endian
swapping, precise debug PC and DMA watchpoints remain open.

Evidence: ARM PL330 TRM DDI0424A, instruction sections 4.3.4/5/10/13/15/20 and
fault-register definitions (local scrape /tmp/3beans-pl330.md, official ARM PDF
linked in scripting.md); GBATEK CoreLink register fields/opcode table. The
reference instruction-test project supplies CPU tests, not DMA vectors. No
physical DMA traces are claimed.

Validation: full macOS nix build passed, including session/CLI suites (log:
/tmp/3beans-dma-control-build.log). New session microprograms cover all three
controllers, beat sizes 1/2/4/8/16, secure-state readback, barriers, two concurrent
single/burst waiters, data underflow with no destination write, debug kill/recovery,
manager-only restrictions, invalid flush operands and undefined instructions.
Subsequent changes were documentation-only; git diff --check passed.


## DMA launch rejection and debug fault origin (item 5, partial)

DMAGO rejects a target whose status is not Stopped before changing its PC or
security state. The manager faults; the existing channel's wait/fault, registers
and FIFO remain intact. Fault-type bit30 now records execution from the debug
interface for channel and manager faults, and is cleared for subsequent
system-memory instruction faults. Debug DMAKILL still clears fault state.

Evidence: ARM PL330 TRM section 4.3.4 explicitly requires a manager abort for
DMAGO to a non-stopped channel. FTM/FTC bit30 definitions identify debug-origin
faults. The model uses operand_invalid (bit1) for the rejected target state, as
for an invalid channel number; the manual's state rule requires the abort but
does not explicitly name that fault bit in the extracted instruction description.
An independent cross-check against [QEMU’s PL330 model](https://github.com/qemu/qemu/blob/master/hw/dma/pl330.c) (retrieved 2026-10-21; local copy /tmp/3beans-qemu-pl330.md) confirms it also uses operand_invalid for this condition. This is model agreement, not a hardware comparison. Security permission
faults and exact debug PC reporting remain open.

Regression microprograms cover CDMA0/CDMA1/XDMA: attempts to restart waiting and
faulting channels, unchanged target PC/CSR/SAR/DAR/CCR and fault metadata,
manager fault IRQ pending on ARM11/ARM9, recovery with DMAKILL and normal target
continuation, out-of-range/reserved channel operands, and debug-versus-memory
fault origins. This extends the prior transfer/kill/barrier tests rather than
claiming complete CoreLink emulation.

Validation: full macOS `nix build -L --keep-failed` succeeded with all session
and CLI scripting tests (log: `/tmp/3beans-dma-start-build.log`). Documentation
was updated afterward; `git diff --check` passed.


## DMA event synchronization (item 5, partial)

DMAWFE is now decoded for channel and manager threads. In event mode, DMASEV
broadcasts to all existing matching waiters and consumes the notification; when
there are no waiters it remains pending for a later WFE. Newly arriving waiters
cannot consume an already-delivered broadcast. Interrupt-mode SEV remains an
interrupt and WFE neither resumes from it nor clears it. INTCLR only clears
notifications configured as interrupts. WFE/SEV reserved operand bits and event
numbers outside the controller's configured range fault. WFE's optional cache
invalidation operand is accepted because instruction fetches are uncached in
this model.

Evidence: ARM PL330 TRM 2.7.1/2.7.2 and 4.3.18 describe broadcast, retained events,
interrupt separation and manager/channel availability; GBATEK supplies controller
register/state encoding and event counts. QEMU's independent PL330 model was
also inspected for operand masking and event-mode checks. Events are consumed
immediately in the interpreter, not as timed one-clock hardware pulses; precise
DMA timing, cache effects and event security permissions remain open.

Tests extend the existing three-controller microprogram matrix: multiple waiters,
late waiters, pre-latched events, unchanged memory while waiting, optional cache
invalidation, event-mode INTCLR immunity, interrupt-mode WFE immunity and CPU IRQ
pending, acknowledgement followed by event-mode delivery, a channel waking the
manager, and invalid operands/unavailable events.

Validation: full macOS `nix build -L --keep-failed` succeeded, including session
and CLI suites (log: `/tmp/3beans-dma-events-build.log`). Subsequent changes were
documentation-only; `git diff --check` passed. No hardware event-timing comparison
or native Windows/Linux run is claimed.


## DMA CCR security and precise instruction aborts (item 5, partial)

Non-secure channels now reject DMAMOV CCR if either source ARPROT[1] (CCR bit9)
or destination AWPROT[1] (bit23) requests a secure access. The attempted CCR write
is not committed; channel fault bit7 and the fault IRQ are raised. Secure channels
may program either combination. This is controller-side validation, not complete
memory/peripheral security enforcement. Source/destination privilege and
instruction/data attributes, address-specific filtering, event/peripheral
security tie-offs and cache attributes remain open.

The interpreter now saves the current instruction address before decoding and
restores it in CPC for precise instruction/operand/security faults. FIFO/data-bus
faults retain imprecise behavior. Debug-origin identification remains supported,
but the PC representation of debug instructions still uses the emulator's mapped
DBGINST register address rather than claiming hardware-exact debug-PC behavior.

Evidence: ARM PL330 TRM sections 2.8.1/2.8.2 and CCR/FTC register descriptions
explicitly specify precise, side-effect-free aborts for non-secure programming of
secure AXI transactions, and imprecise FIFO/data faults. GBATEK matches CCR bits
9/23 and channel fault bit7. Tests cover all four source/destination security
combinations in secure and non-secure channels on CDMA0/CDMA1/XDMA, prior-CCR and
DAR preservation, no destination write, retained earlier SAR write, fault IRQ,
recovery, and exact PC for security, undefined-opcode and invalid-operand faults.

Validation: full macOS `nix build -L --keep-failed` passed the application build
and all session/CLI tests (log: `/tmp/3beans-dma-security-build.log`). Subsequent
changes were documentation-only; `git diff --check` passed. No physical-hardware
comparison or native Windows/Linux execution is claimed.


## DMA endian conversion and FIFO mapping (item 5, partial)

CDMA0/CDMA1/XDMA now implement no-swap and 16/32/64/128-bit byte reversal
independently of the source and destination beat sizes. Each channel retains
its own incomplete natural-width group across loads, exposing only complete
groups to stores. DMAKILL/DMAEND discard both queued bytes and partial groups.
Changing DAR (including DMAADDH) or CCR fields that change the destination
mapping retires the old FIFO entry. Because bus transactions are synchronous,
there is no outstanding transaction to wait for before retirement.

Evidence: ARM PL330 TRM 3.3.15 (endian swap table), 2.11.2 (alignment and
fixed-address restrictions), and 2.11.3 (mapping changes and MFIFO retirement),
from https://documentation-service.arm.com/static/5e8e23bffd977155116a5342.
GBATEK identifies bits30:28 as the endian field and bit31 as unused/undefined;
the implementation uses that three-bit field and does not invent an additional
fault for bit31. Reserved endian modes5–7 are rejected before CCR commits.
The PL330 register overview labels the field31:28 but its mode table enumerates
three-bit values; physical bit31 behavior is not asserted here.

Regression microprograms cover all five modes against all supported source and
destination beat sizes on all three controllers, fixed-address transfers,
partial groups spanning instructions, independent channel state, kill cleanup
without intervening register reinitialization, reserved mode rejection, and
FIFO retirement on endian-mode and destination changes. Tests use aligned
streams and legal fixed-address sizes. Invalid alignment/configuration behavior,
finite MFIFO capacity/watchdog, exact timing, security tie-offs/cache attributes,
and DMA watchpoint observations remain open.

Validation: full macOS `nix build -L --keep-failed` succeeded with all session
and CLI scripting tests (log: `/tmp/3beans-dma-endian-final-build.log`).
Documentation was updated afterward; `git diff --check` passed. No physical
hardware or native Windows/Linux validation is claimed.


## NDMA queued work and channel cancellation (item 5, partial)

The report's unhandled destination-step warning corresponds to destination mode3,
which GBATEK marks reserved. Increment/decrement/fixed destinations and
increment/decrement/fixed/fill sources were already implemented; this pass adds
an all-eight-channel regression matrix for those modes, immediate completion,
unchanged total count in immediate mode, and channel completion IRQs.

Two scheduling bugs are fixed: clearing enable now removes pending work, and
the update loop consumes its current batch before executing transfers. Requests
raised by transfer-side MMIO accesses therefore remain queued for another update.
Disabled channels in the current batch are skipped as well. A regression chains
channel1 through an MMIO write to channel0's enable register, proving that work
for a previously visited channel survives, completes and does not repeat.
Cancellation tests check both destination memory and interrupt status.

Evidence: GBATEK's 3DS NDMA register description delegates the shared register
layout to its DSi NDMA description, where CNT bit31 disables/enables the channel,
destination mode3 is reserved, immediate mode transfers one logical block and
ignores TCNT, and fill mode selects FDATA. The lost-request failure also follows
directly from the prior runMask loop: channel0's bit was set after its iteration
and erased by the final runMask=0. No hardware timing claim follows from fixing
this scheduler bookkeeping. Physical-block arbitration, timing, global-control
readback selection, peripheral handshake completeness, and DMA observations
remain open. The instruction-test project is a CPU test source, not hardware
validation of these DMA changes.

Validation: full macOS `nix build -L --keep-failed` passed, including all session
and CLI scripting tests, with the earlier-channel chaining regression
(log: `/tmp/3beans-ndma-scheduling-final-build.log`). `git diff --check` passed.
Native Windows/Linux and physical-hardware runs were not performed.


## NDMA programmed/current register readback (item 5, partial)

NDMAGCNT is now mapped at 0x10002000 with writable bits31,19:16,0. Bit0
selects programmed versus internal SAD/DAD/TCNT/WCNT values on all eight
channels. The engine retains programmed total counts instead of decrementing
the configuration itself; enabling/restarting loads separate internal counts.
Finite requests decrease the internal total. Immediate/infinite modes leave
that total unchanged. Logical-block remaining words decrease on each transfer,
reload at the next block, and retain a remainder for a shortened final block.
Fill transfers select FDATA directly rather than substituting its MMIO address
into the internal source register.

Evidence: [GBATEK's 3DS NDMA section](https://problemkaputt.de/gbatek.htm#3dsdmandmaregisters)
identifies bit0 as programmed/current read selection; its linked DSi section
specifies count widths, zero-as-maximum encoding, finite short final blocks,
and immediate/infinite modes ignoring total count. libn3ds
`include/arm9/drivers/ndma.h` independently names bit0 NDMA_REG_READBACK and
lists SAD/DAD/TCNT/WCNT. [3dbrew](https://www.3dbrew.org/wiki/NDMA_Registers)
was checked (local snapshot `/tmp/3beans-ndma-3dbrew.md`): it agrees on register
locations/widths and arbitration fields, but still labels bit0 “Global enable?”.
The corroborated GBATEK/libn3ds interpretation is used instead of that tentative
label. This is not a new physical-hardware measurement.

Tests cover global reset and writable masks, byte-write preservation, both
readback views after every source/destination mode on all channels, finite
3-word blocks with a 5-word total, address reload combinations, final remainder,
interrupt/completion status, restart without rewriting counts, and zero-total
wraparound. The model exposes synchronous block-boundary snapshots: hardware
counter reload phases and writes to active channel configuration are not
verified. Arbitration/cycle fields are stored but do not yet change scheduling;
physical block arbitration/timing, peripheral handshake completeness, and DMA
watchpoint observation remain open.

Validation: full macOS `nix build -L --keep-failed` succeeded, including all
session and CLI scripting tests (log: `/tmp/3beans-ndma-readback-build.log`).
Subsequent changes were documentation-only; `git diff --check` passed.
Native Windows/Linux and physical hardware were not tested in this pass.


## NDMA peripheral request routing (item 5, partial)

All 18 documented device-to-device startup sub-modes now pair the appropriate
producer and consumer request lines. Previously only SDMMC-to-AES, AES-to-SDMMC
and AES-to-SHA worked. Unknown sub-modes do not start, including when an invalid
raw request for startup ID15 is asserted. Ordinary peripheral modes and paired
modes recognize requests that predate channel enable. (Superseded: this kept
NATIVE_FIRM from booting, so channels now wait for an event after enable.) A queued block rechecks
peripheral readiness before executing, so withdrawing a request before service
prevents an invalid FIFO transfer; reasserting readiness schedules it again.
Timer events remain distinct from these peripheral level checks.

Evidence: 3dbrew NDMA Registers device-to-device startup table lists all18 pairs,
and libn3ds include/arm9/drivers/ndma.h agrees on the corresponding request IDs.
The cached GBATEK table corroborates the established modes but marks several
other pairings as uncertain; those are resolved here using 3dbrew/libn3ds
agreement, not claimed as newly measured hardware behavior. Readiness is modeled
at synchronous block boundaries, not as a cycle-accurate bus handshake.

Regression tests exercise every pair on every channel with either assertion
order, unrelated active requests, only one endpoint ready, readiness withdrawal
after queuing, restoration, both endpoints ready before enable, destination
contents, completion and IRQ. Additional cases cover undocumented sub-modes
and single peripheral request readiness. They drive request lines and use RAM
payloads; this verifies routing rather than end-to-end cryptographic/card FIFO
behavior. Missing cartridge devices, timer request generation, physical-block
backpressure/timing, full FIFO handshakes and DMA watchpoints remain open.

Validation: full macOS `nix build -L --keep-failed` passed, including all
session and CLI scripting tests (log: `/tmp/3beans-ndma-requests-build.log`).
Subsequent changes were documentation-only; `git diff --check` passed. No
physical-hardware or native Windows/Linux validation is claimed.


## ARM9 timer-driven NDMA (items 5/6, partial)

ARM9 timer overflows now pulse NDMA startup requests0–3 independently of
timer interrupt enable. Cascaded timers produce their own requests on overflow.
The request is not retained as peripheral readiness, so enabling DMA after a
past timer overflow waits for a new event. Timer/DMA interrupts remain separate.

Related cascade/scheduling fixes prevent false triggers: disabled count-up
timers no longer increment; switching into count-up mode cancels the old
scheduled-clock event; switching back schedules the remaining count; stopping
or rescheduling a timer retires its old scheduled events.

Evidence: GBATEK's 3DS NDMA startup table identifies TIMER0–3 at10003000h through
1000300Ch, as do 3dbrew NDMA Registers and libn3ds NDMA_START_TIMER0–3. The
implementation connects those modes to the existing ARM9 overflow/reload path.
This adds functional triggering, not a hardware-calibrated DMA latency model.

Tests run actual scheduler events while stepping an ARM11 loop. They check all
four timers with timer IRQs enabled and disabled, selection of the matching DMA
channel, three paced words with a protected fourth word, independent IRQ bits,
stopping/restarting, a four-timer count-up chain, clock-source transitions with
no enable toggle, and disabled cascade counters. Physical-block arbitration,
interval timing, request overrun behavior and complete FIFO handshakes remain
open; neither instruction-test CPU vectors nor these regressions establish
physical DMA timing.

Validation: full macOS `nix build -L --keep-failed` passed, including session
and CLI scripting suites (log: `/tmp/3beans-ndma-timers-build.log`).
Subsequent changes were documentation-only; `git diff --check` passed.
No physical-hardware or native Windows/Linux timing comparison was performed.


## ARM11 strict data-alignment faults (items 1/2, partial)

ARM11 CP15 data accesses now enforce SCTLR A before translation, permissions or
byte splitting. Misaligned halfwords/words raise alignment data aborts, reporting
DFSR status1, WnR, and the original FAR address. Byte accesses remain permitted.
LDRD/STRD validate their combined access before either word: U=0,A=1 requires
eight-byte alignment; U=1 requires word alignment independently of A. All six
pre/post/no-writeback doubleword handlers perform this check, preserving the
existing abort path's base-register restoration. ARM946E-S reserves A, so ARM9
behavior is not changed by setting that bit.

Evidence: ARM11 MPCore TRM DDI0360F sections4.2.1–4.2.6, control register table,
and5.9 alignment/translation checks (snapshot `/tmp/3beans-mpcore-alignment.md`,
https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2).
ARM946E-S DDI0201D Table2-9 marks control bit1 reserved SBZ. GBATEK's generic
alignment section describes ARM7/ARM9 legacy behavior and must not be applied
as the ARM11 rule. The independent instruction-test `insn_probe.c:t_unaligned`
checks the ARM11 U/A distinction through LDRT/STRT; it corroborates the access
model but is not a new hardware run for this change.

Tests cover all four ARM11 cores, both vector locations, ARM/Thumb byte/halfword/
word transfers, ARM doubleword transfers, U/A combinations, offsets including
page-crossing addresses, permitted byte layouts, unchanged memory/registers on
fault, exception status/return address, DFSR/FAR and preserved IFSR, pre/post-index
base restoration, alignment priority over invalid translation, and ARM9's
reserved A bit. A=0 special-access alignment (multiple/exclusive/coprocessor/PC/
Device), legacy U=0 layouts, precise multi-access restart and physical bus aborts
remain open. No complete CPU alignment-conformance claim is made.

Validation: full macOS `nix build -L --keep-failed` passed with all session
and CLI scripting tests, including pre/post-index regressions
(log: `/tmp/3beans-alignment-final-build.log`). `git diff --check` passed.
No physical-hardware or native Windows/Linux validation was performed.


## ARM11 exclusive-access alignment (items 1/2/3, partial)

LDREXH/STREXH, LDREX/STREX and LDREXD/STREXD now check natural2/4/8-byte
alignment when either SCTLR A or U is enabled. The doubleword exclusive rule
is distinct from LDRD/STRD's word alignment in U mode. Checks precede updates
to the destination, reservation address, status register or memory; STREX
alignment faults report WnR=1 even though its old implementation first read
memory to validate the reservation. Byte exclusives remain unrestricted.

Evidence: ARM11 MPCore DDI0360F Table4-3 defines HWSync/WSync/DWSync alignment
under A/U; the existing external instruction-test insn_probe.c exclusive probes
explicitly test LDREX at word+2 and LDREXD at eight-byte+4, inspecting FSR/FAR.
The current regressions extend those documented cases across all four ARM11
cores, offsets0–7, A/U combinations, load/store widths, open and held monitors,
aligned success, failed store status, unchanged memory/destinations on fault,
exception return state and failed ARM conditions. Legacy A=U=0 misaligned
exclusives are architecturally unpredictable and are not asserted by the tests.

The general exclusive monitor still compares saved address/value rather than
modeling all architectural local/global monitor rules. Translation faults when
STREX has no reservation, reservation granules and invalidation by all masters
remain separate work. This pass does not claim full exclusive conformance or
a new physical-hardware run.

The new tests also exposed an existing CLREX decoder ordering bug: its exact
opcode matched the broader PLD predicate first, making the CLREX handler
unreachable. The exact ARM11 CLREX match now precedes PLD. The test sequence
clears a prior reservation before expecting an aligned STREX failure, covering
this correction as well as alignment.

Validation: the initial regression exposed the CLREX failure (an open-monitor
STREX returned success). After correcting decoder ordering, full macOS
`nix build -L --keep-failed` passed all session/CLI tests
(log: `/tmp/3beans-exclusive-alignment-final-build.log`). `git diff --check`
passed. Native Windows/Linux and physical hardware were not tested.


## ARM11 multi-register alignment (items 1/2, partial)

ARM LDM/STM now check their first transfer address for word alignment when
SCTLR A or U is set, before the instruction handler can modify registers. The
check covers all increment/decrement, before/after, writeback and user-register
forms. Thumb LDM/STM and PUSH/POP, including LR/PC variants, use the same
pre-transfer check. This specifically avoids premature base/SP writeback in
handlers that calculate it before issuing their first memory access.

Evidence: ARM11 MPCore DDI0360F Table4-3 requires word alignment for Multi-word
accesses with A=1 or U=1; its definition uses the lowest/first transfer address
followed by successive four-byte increments. The natural-alignment helper is
shared with exclusive accesses; doubleword non-exclusive accesses retain their
separate U-dependent rule. ARM9 is unaffected.

Regressions exercise all four ARM11 cores, all32 ARM mode/load-store/writeback/
user-register combinations, six Thumb block/stack forms, offsets0–3 and all
A/U configurations requiring alignment. They check fault status/direction/FAR,
exception return state, no partial register or memory changes, caller banked
SP/LR preservation, and aligned payload/writeback/POP-PC behavior. Empty lists
are unpredictable and not redefined. Translation/bus abort restart after a
later word, SRS/RFE and VFP/coprocessor alignment, SWP, PC loads, Device memory,
and legacy U=0 layouts remain outside this completed check.

Validation: full macOS `nix build -L --keep-failed` succeeded, including all
session and CLI scripting tests (log: `/tmp/3beans-block-alignment-build.log`).
Subsequent changes were documentation-only; `git diff --check` passed. No
physical-hardware or native Windows/Linux comparison is claimed.


## ARM11 return-frame alignment (items 1/2, partial)

RFE and SRS now validate the first return-frame word for four-byte alignment
when A or U is set, before either memory access or any PC/CPSR/base update.
This extends multi-register alignment to the separately decoded unconditional
exception-return/save instructions. SRS checks the selected mode's stack rather
than the current mode's stack.

Evidence: ARM11 MPCore DDI0360F Table4-2 classifies RFE and SRS as Multi-word;
Table4-3 requires word alignment with A or U. This avoids conflating them with
LDRD/STRD's separate legacy eight-byte rule. The same manual marks some
misaligned single LDR-to-PC cases unpredictable in4.4, despite4.2's stronger
restriction wording; those cases are not assigned a mandatory result in this
pass. Physical testing would help resolve that discrepancy.

Regressions cover every ARM11 core, A/U combinations requiring alignment, all
four addressing modes, writeback enabled/disabled, offsets0–3, SRS to FIQ/IRQ/
SVC/Abort/Undefined/System stacks, and aligned RFE restoring ARM/Thumb state.
They check first-address FAR, DFSR direction, exception saved state, unchanged
caller return state, no partial SRS frame writes and preserved target-stack/base
on alignment faults. Abort handling for a later failed access and privilege/
unpredictable operand auditing remain separate gaps.

Validation: full macOS `nix build -L --keep-failed` passed all session and CLI
scripting tests (log: `/tmp/3beans-return-alignment-build.log`). Subsequent
changes were documentation-only; `git diff --check` passed. No physical-hardware
or native Windows/Linux validation was performed.

## ARM11 VFP transfer alignment (items 1/2, partial)

VFP scalar single/double and multiple-register loads/stores now check the first
address for word alignment when SCTLR.A or SCTLR.U is set. Checks precede all
memory accesses, register updates and base writeback. Disabled VFP still takes
its undefined-instruction path first; failed ARM conditions skip both checks.
Double-precision VFP transfers require four-byte alignment, independently of
the legacy eight-byte rule for integer LDRD/STRD.

Evidence: ARM11 MPCore DDI0360F sections 4.2.2 and Tables 4-2/4-3 classify
coprocessor LDC/STC transfers as Multi-word and require word alignment with A
or U set. Source: https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2

Regressions exercise all four ARM11 cores, all A/U combinations requiring
alignment, offsets 0–3, single/double precision, loads/stores, scalar positive/
negative offsets, increment-after with/without writeback and decrement-before
with writeback. They verify DFSR/FAR, saved exception state, base preservation,
all VFP registers and guarded memory, including disabled-VFP exception priority
and failed conditions. Aligned double transfers at addresses four modulo eight
are included. Legacy A=U=0 behavior, later-access abort recovery and VFP access
permissions remain separate gaps.

Validation: full macOS `nix build -L --keep-failed` passed all session and CLI
scripting tests (log: `/tmp/3beans-vfp-alignment-build.log`). Subsequent changes
were documentation-only; `git diff --check` passed. No physical-hardware or
native Windows/Linux validation was performed.

## ARM11 SWP alignment (items 1/2, partial)

Word SWP now validates alignment before the read or write when SCTLR.A or U
is set. Previously A=0,U=1 went through the ordinary unaligned word path and
silently exchanged bytes at a misaligned address. The initial read supplies
the alignment fault direction. SWPB remains byte-addressable.

Evidence: ARM11 MPCore DDI0360F Tables 4-2/4-3 classify both SWP accesses as
WSync with U=1, requiring word alignment; with U=0 the ordinary WLoad/WStore
alignment rules apply. See the ARM documentation link in the preceding section.

Regression coverage includes all four ARM11 cores, all A/U settings, offsets
0–3, SWP/SWPB, failed conditions, separate destination and destination/source
aliasing. It checks fault PC/DFSR/FAR/saved state, unchanged registers and guarded
memory on faults, and successful byte/aligned-word swaps. Architecturally
unpredictable base/destination aliases are excluded. Legacy A=U=0 misaligned
word rotation, write-stage abort recovery, and atomicity against other bus
masters remain open; this change does not claim a complete SWP model.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting suites with the final regression matrix (log:
`/tmp/3beans-swap-alignment-final-build.log`). Subsequent changes were
documentation-only; `git diff --check` passed. Physical hardware and native
Windows/Linux validation remain outstanding.

## SETEND and ARM11 BE-8 data (item 3, partial)

ARM and Thumb SETEND now set/clear only CPSR.E, including in User mode. ARM9
raises undefined even with the diagnostic skip policy. ARM11 CPU data accesses
convert halfwords/words at the CP15 memory boundary, including MMIO fallback
and accesses split across mapping boundaries; byte accesses are unchanged.
Instruction fetch remains little-endian, and watchpoint values retain CPU
register byte order. Devices and raw physical storage retain their bus view.
VFP double transfers additionally exchange the two word positions, including
multiple-register forms; single-precision lists retain register order.

Exception entry saves the original E in SPSR and sets E from SCTLR.EE.
Both descriptor levels use EE rather than the current CPSR.E; exception return
restores E through the existing SPSR path.

Evidence: ARM11 MPCore DDI0360F sections 4.5–4.7 and the double-precision word
layout in 17.6; the instruction-test project's `source/insn_ctrl.c` and
`source/insn_asm.s` SETEND probes independently specify byte-reversed loads/
stores and preservation of CPSR bits. The VFP chapter uses older B-bit/word-
invariant terminology; the ARM11 BE-8 byte rules are taken from chapter 4.

Regressions cover all ARM11 cores, ARM/Thumb, User/SVC, byte/halfword/word,
both endian settings and direction, unaligned offsets and 1KB/4KB crossings;
VFP single/double scalar and multiple loads/stores; both descriptor levels
with independent E/EE; SVC entry/return and ARM9 rejection. This does not
claim full legacy U=0 unaligned behavior, ARM9 BE-32, exclusive-monitor
coherence, all abort/restart cases, or hardware comparison.

Validation: full macOS `nix build -L --keep-failed` passed all session and CLI
scripting tests (log: `/tmp/3beans-endian-verified-build.log`). An intermediate
build caught a test fixture assigning immutable BootConfig; the fixture now
sets the session policy before core construction. Subsequent changes were
documentation-only; `git diff --check` passed. No new physical-hardware or
native Windows/Linux validation is claimed.

## DMA data-access observability (item 5, partial)

NDMA and all three CoreLink engines now expose optional physical data access
records through `callbacks:add('dma', fn)`. Records include engine/channel,
physical map, address, width, bus value, direction and scheduler cycle. They
are emitted only for data reads/writes, not microcode fetches or NDMA fill
sources, and do not masquerade as CPU watchpoints. Wider CoreLink beats use
the emulator's existing four-byte bus pieces. The hook is absent without a
listener. This follows the engines' existing transfer paths and their documented
GBATEK/3dbrew and PL330 semantics rather than inventing a separate copy model.

Lua delivery is deferred until control returns to the scripting execution loop;
callbacks cannot interrupt or replace a core inside an in-progress transfer.
A 65,536-record bound reports overflow explicitly. Listener removal, failure,
script reset and core lifetime changes clean up hooks and pending data. Recorded
cycle/order does not imply cycle-accurate beats or delivery before guest IRQ
handling; callback-time memory may already contain later writes.

Regressions cover CoreLink engines, all supported beat widths and security modes,
read-before-write sequences, bus values and exclusion of microcode fetches;
NDMA channels, copy/fill Lua records, deferred delivery, listener self-removal,
callback failure, script reset, and explicit overflow. Remaining DMA protocol,
cache/coherence, timing, and FIRM copy-method execution gaps stay open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-dma-observation-build.log`). Subsequent
changes were documentation and indentation only; `git diff --check` passed.
Native Windows/Linux and physical-hardware comparison were not performed.

## CoreLink zero-fill stores (item 5, partial)

DMASTZ (0x0C) now executes on CDMA0, CDMA1 and XDMA. It uses the existing
store transfer path with a zero source, so destination size/burst/increment,
width validation and DMA access tracing stay consistent with DMAST. It does
not require, consume or discard FIFO data, including partial endian-swap
groups. Manager execution faults as a channel-only instruction.

Evidence: PL330 TRM section 4.3.17 specifies zero writes using DAR/CCR and
channel-only execution; GBATEK's 3DS CoreLink opcode table identifies opcode
0x0C. The cached QEMU PL330 implementation independently uses the configured
destination transaction without loading source data. Source links appear in
the CoreLink section of `docs/scripting.md`.

Regressions cover all engines/channels, supported beat widths, burst lengths
1/3/16, fixed/incrementing destinations, empty and populated FIFO, guarded
memory, source/destination readback, zero-only trace records and manager
rejection. A partial endian-conversion group survives a zero store and is
subsequently completed/stored in the correct order. DMA timing, cache effects,
remaining loop variants, and hardware validation remain open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting suites (log: `/tmp/3beans-dmastz-final-build.log`). The initial matrix
incorrectly exercised eight XDMA channels; diagnostic output identified engine
2/channel 4, and the final matrix uses XDMA's four supported channels and eight
for each CDMA engine. Subsequent edits were documentation-only;
`git diff --check` passed. No hardware or native Windows/Linux validation claimed.

## CoreLink loop-end semantics and execution yielding (item 5, partial)

Unified DMALPEND handling now supports both counters, conditional single/burst
variants and forever forms. Failed request conditions leave counters unchanged;
a zero counted loop falls through without wrapping to 0xFFFFFFFF. Forever
forms branch without touching counters. Manager execution remains invalid.

A per-thread 1,024-instruction execution budget yields back to the scheduler
and schedules continuation one master cycle later. This makes a wait-free
forever loop host-interruptible and prevents it from monopolizing all CPUs and
devices. It also preserves state across long nested finite loops. This does
not implement the hardware DMA watchdog or establish a physical instruction
rate; burst transactions are still synchronous.

Evidence: PL330 TRM 4.3.8 specifies conditional NOP behavior, zero-counter NOP,
nonzero decrement/branch, and nf=0 forever behavior; 4.3.9 describes assembler
DMALPFE. GBATEK lists the conditional counted encodings and canonical forever
0x2C. The alternate nf=0/lc=0 unconditional 0x28 follows the encoding fields
and matches the QEMU PL330 decoder. Peripheral 0x29/0x2B opcodes retain their
existing decode precedence.

Regressions exercise every supported channel/engine, both counters, request
states, counted conditions and counts 0/1/15/255. They verify iteration counts,
unchanged unrelated counters, a 256-by-256 nested loop spanning execution
quanta, forever conditional fallthrough/yield/resume/kill, and manager faults.
Hardware timing, DMA watchdog behavior, request acknowledgements and remaining
AXI/cache attributes are still open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-dma-loops-build.log`). Subsequent edits were
documentation-only; `git diff --check` passed. No native Windows/Linux or
physical-hardware validation was performed.

## CoreLink peripheral operand validation (item 5, partial)

DMALDPS/B, DMASTPS/B and all DMAWFP variants now reject nonzero reserved low
operand bits before discarding them to obtain the peripheral number. Validation
runs before request-condition checks, FIFO/data changes or entering a wait.
Previously malformed instructions silently selected the same peripheral as a
valid encoding, including conditional forms that did not execute a transfer.
Existing engine-specific peripheral limits and precise operand faults are kept.
DMAFLUSHP already checked these bits and is covered by the same regression.

Evidence: PL330 TRM encodings in 4.3.6, 4.3.16 and 4.3.19 reserve operand bits
[2:0] as zero; GBATEK's 3DS opcode table encodes each peripheral operand as
`periph*8`. This validation does not implement peripheral acknowledgement or
security tie-offs.

Regressions exhaust all 256 operand bytes for eight opcode variants, both
single/burst request states, and each engine. They check valid transfer/wait
behavior, zero data/address changes on invalid operands beyond the deliberate
FIFO-seeding load, exact fault type/CPC, and destination guard bytes. Conditional
mismatches must still reject malformed operands.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-dma-operands-build.log`). Subsequent edits
were documentation-only; `git diff --check` passed. Native Windows/Linux and
physical-hardware validation remain outstanding.

## VFP ordered-comparison flags (item 3, partial)

Single/double FCMP register comparisons now compare operands directly instead
of subtracting them first. The previous infinity-minus-infinity intermediate
was NaN, so equal positive or negative infinities incorrectly produced unordered
NZCV rather than equal. The direct comparison also avoids an unnecessary host
floating-point arithmetic operation and its rounding/overflow side effects.

Evidence: the instruction-test project's `insn_vfp2.c::t_fcmp_extra` explicitly
includes equal infinities, signed zero and quiet-NaN comparisons. ARM11 MPCore
TRM 18.2.3/Table18-2 permits quiet-NaN unordered comparisons in default-NaN mode;
without that mode NaNs require a support-code bounce. The regression therefore
enables default-NaN mode for its quiet-NaN cases rather than asserting the
currently missing bounce behavior.

Regressions cover all ARM11 cores, single/double register and zero compares,
normal/E forms for non-NaNs, failed conditions, both infinities, finite extremes,
minimum normals, both signed zeros, and quiet NaNs in normal comparisons.
An explicit semantic-rank table supplies expectations independently of host
subtraction. Tests check NZCV, preservation of other FPSCR bits and operands,
and subsequent FMSTAT copying to CPSR. Signaling-NaN flags, E-form NaN exceptions,
subnormal flushing/bounces, FPEXC/FPINST delayed exceptions and remaining VFP
rounding modes are still open; this is not full VFP comparison conformance.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests with the final default-NaN fixture settings (log:
`/tmp/3beans-vfp-compare-final-build.log`). Subsequent edits were documentation-
only; `git diff --check` passed. No new hardware or native Windows/Linux
validation was performed.

## VFP exception context and restored exceptional state (item 3, partial)

FPINST and FPINST2 now retain software-readable/writable context. FPINST resets
to the documented 0xEE000A00; FPINST2 uses zero as a deterministic choice for
its architecturally unpredictable reset value. FPEXC, FPINST and FPINST2 require
privileged mode, including with EN clear. FPSID is accessible in User mode only
when EN is set; privileged FPSID reads remain available when disabled.

Ordinary VFP accesses now reject a restored FPEXC.EX state through the undefined
instruction path before any data/register/FPSCR change. FPSCR access is a trigger;
privileged FPEXC/FPINST/FPINST2 accesses and permitted FPSID reads bypass EX so
support code can inspect/save/clear it. Clearing EX restores normal execution.
No arithmetic operation generates EX or captures FPINST yet; this change supplies
context handling and the trigger path required for that next stage.

Evidence: ARM11 MPCore DDI0360F Tables18-3/18-4 give reset/access rules;
18.4.3/18.4.4 describe context save/restore; 20.4.1 distinguishes trigger accesses
from context-register and FPSID accesses. The instruction-test project's
`insn_vfp.c` includes User-mode FPEXC/FPINST/FPINST2 rejection probes.

Regressions cover every ARM11 core, all processor modes, EN/EX states, system
reads/writes, failed conditions and diagnostic skipping enabled. They assert
precise undefined saved state, unchanged rejected destinations/context, ordinary
transfer/CDP trigger suppression, preserved memory/writeback, and recovery after
clearing EX. Automatic exceptional instruction capture, FPINST2 pretrigger
pipelines, exception generation/rounding, CPACR access control, MVFR registers,
and reserved-field behavior remain incomplete. FPEXC reserved SBZ fields are
not assigned new architectural readback guarantees in this pass.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-vfp-context-build.log`). Subsequent edits were
documentation-only; `git diff --check` passed. No new physical-hardware or native
Windows/Linux validation was performed.

## VFP comparison exception generation (item 3, partial)

FCMP/FCMPE and zero-compare forms now share bit-pattern classification for single
and double precision. In default-NaN mode quiet FCMP NaNs are unordered, signaling
NaNs set IOC, and E forms set IOC for either NaN kind. IOE enters exceptional
state; NaNs without DN and subnormals without FZ enter input exceptional state.
With FZ, subnormals become positive zero and set IDC; IDE enters exceptional
state. Operands are never overwritten by these comparisons.

Exceptional comparisons preserve NZCV, capture FPINST with condition AL, set
FPEXC.EX and a scalar remaining-iteration count of zero, and clear FP2V. They
retire without immediately taking undefined; an ensuing ordinary VFP access
triggers it, while integer instructions and permitted FPSID/context accesses
can proceed. This serial model has no pretrigger instruction or FPINST2 capture.
The existing context machinery allows support code to inspect and clear EX.

Evidence: DDI0360F Table18-2 and sections18.2.3,20.4–20.6, together with
`insn_vfp2.c::t_fcmp_extra`, specify NaN kinds, default-NaN input exceptions,
subnormal handling and delayed triggering. Table18-2 explicitly identifies IOC
as FPSCR[0]; initially the model set it even on an enabled invalid-operation path
(corrected against hardware below). The
instruction-test project's `insn_vfp.c::t_vfp_trap_ide` documents conflicting
manual wording for FZ+IDE: this implementation follows its DDI0274H-based
interpretation (EX set, INV clear, initially IDC set). The cumulative-flag
assumption is superseded by the hardware correction below. Priority when
operands combine different exception classes still needs validation.
IXE behavior and pipelined trigger selection remain separate gaps.

Regressions cover all ARM11 cores, both precisions, normal/E and register/zero
forms, quiet/signaling NaNs in either operand, positive/negative subnormals,
DN/FZ/IOE/IDE paths and failed conditions. They check cumulative flags and NZCV,
FPEXC cause/VECITR, conditional-to-AL FPINST capture, untouched operands, integer
execution and FPSID reads between exception and trigger, and the trigger PC
saved by the undefined exception rather than the earlier comparison PC.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-vfp-exceptions-final-build.log`). The initial
regression incorrectly ORed AL into a conditional instruction instead of replacing
the condition field; the corrected expectation now verifies normalized capture.
Subsequent edits were documentation-only; `git diff --check` passed. No new
physical-hardware or native Windows/Linux validation was performed.

## VFP feature registers and system-transfer decoding (item 3, partial)

MVFR0 now reads 0x11111111 and MVFR1 reads zero, describing the target's VFPv2
capabilities and absence of media extensions. Like FPSID, reads are permitted
in any mode with EN set and privileged modes with EN clear. These identify the
emulated hardware; they do not claim that every advertised operation is already
fully implemented. The existing VFP limitations remain applicable.

Writing FPSID now leaves the identity unchanged rather than taking the generic
unhandled path; it serves as a serializing instruction in this already serialized
interpreter. FPSID writes follow the same enabled/privileged access table. Reserved
opcode2/CRm fields in VFP system-register transfers now take undefined before
aliasing a valid register, even with diagnostic skipping enabled.

Evidence: ARM11 MPCore TRM Tables18-4,18-9,18-10 give access rules and feature
fields; 17.3 Table17-1 explicitly permits FPSID writes as serialization without
changing its contents. GBATEK independently lists MVFR0=0x11111111 and MVFR1=0.
The instruction-test project's FPSID probe expects the retained 0x410120B4 ID.
Feature reads are treated as nontriggering serializing identity accesses, consistent
with 19.2/20.4.1; those sections do not separately name MVFR in the trigger list,
so physical validation of MVFR reads during EX remains outstanding.

Regressions extend the system-register matrix across all cores/modes/EN/EX and
failed conditions, and exhaust nonzero opcode2/CRm combinations for known system
registers in both directions. They check correct values, rejected destinations,
exception context preservation, and unchanged FPEXC after malformed writes.
MVFR writes, CPACR permissions, other arithmetic exception paths and hardware
pipeline timing remain outside this change.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (log: `/tmp/3beans-vfp-features-build.log`). Subsequent edits were
documentation-only; `git diff --check` passed. No new physical-hardware or native
Windows/Linux validation was performed.

## VFP integer-to-float conversion (item 3, partial)

FUITOS/FSITOS/FUITOD/FSITOD now construct IEEE results from integer bits instead
of host casts. Single-precision results honor all four FPSCR rounding modes,
including ties-to-even and carry into a larger exponent; inexact results set
sticky IXC. Every 32-bit integer converts exactly to double precision. Source/
destination aliases are safe, including INT_MIN magnitude handling without
signed overflow. No host floating-point environment changes are needed.

IXE causes a precise undefined-instruction support-code trap before calculation,
even for exact inputs, preserving destination, FPSCR and FPINST and setting
FPEXC.EX (corrected against the hardware archive below). This is
deliberately distinct from the deferred exceptional-state path for comparisons.

Evidence: ARM11 MPCore TRM 20.10.1 specifies that IXE bounces CDP instructions
precisely, with the instruction found at LR-4 rather than FPINST; 20.10.2 gives
IXC behavior and 20.12.9 excludes overflow/underflow for integer-to-float.
FPSCR's rounding fields supply the four rounding directions. The instruction-test
project documents precise IXE behavior on other CDPs. Hardware results are in
the separate `3ds-instruction-test-firm` repository, identified below.

Regressions use stored IEEE bit patterns generated independently via Python's
IEEE binary32 packing plus directed neighboring representable values, and exact
binary64 packing. Cases include zero, ties of both parities, positive/negative
integers, signed extrema, unsigned values rounding to 2^32, and inexact results.
They cover all ARM11 cores, rounding modes, signedness, precision, aliasing,
failed conditions and IXE settings, checking payloads, flags and precise trap
state. Float-to-integer rounding/invalid conversions, other arithmetic rounding
and exceptions, and hardware pipeline timing remain open.

Validation before the hardware correction: full macOS `nix build -L --keep-failed`
passed session and CLI scripting tests (`/tmp/3beans-vfp-intfloat-build.log`).

### Hardware archive located and precise IXE correction

The hardware archive is at
`/Users/animus/Developer/3ds-instruction-test-firm/docs/observations/runs`.
Its companion `docs/observations/arm11/vfp.md` indexes the experiments and their
limitations. These are observations from one Old 3DS XL, not New 3DS validation.
The earlier statement about missing logs applied only to the different
`/Users/animus/Crucible/3ds-instruction-test` source tree.

`261015-221630/canon/arm11/VFP_TRAP_IXE-SYS.log` cases 1–3 explicitly confirm
EX is set on precise IXE traps and FPINST retains its poison value. This corrects
the new integer conversion implementation: set EX before taking undefined,
without capturing an instruction or overwriting the remaining FPEXC fields.
The test checks EX and FPINST before clearing EX to inspect destinations/FPSCR.
The probe uses other CDPs; applying this rule to integer conversions follows
the documented all-CDP IXE rule, not a claim of a conversion-specific hardware run.

The archive also confirms MVFR0/MVFR1 identity values and nontriggering MVFR0
reads during EX. Additional actionable context differences remain: masked FPEXC
writes, forced AL on software FPINST writes, and completed CDPs updating
VECITR/cause fields and FPINST/FPINST2. Precise IXE VECITR/cause fields must not
be assigned a universal constant: archived cases show different preexisting
state (see the companion VFP document's bounce-state table). Full comparison
against this extensive archive remains ongoing.

Another discrepancy to resolve next is enabled-exception cumulative flags:
the hardware summary reports no trapped exception's own FPSCR cumulative bit
in its bounce sweeps, whereas the current comparison helper sets IOC/IDC before
checking IOE/IDE. The per-instruction bounce census and handler code should be
used to distinguish those flags from flags accumulated by earlier operations
before changing the comparison expectations.

Validation after the EX correction: full macOS `nix build -L --keep-failed`
passed session and CLI scripting tests (log:
`/tmp/3beans-vfp-hardware-ixe-build.log`). `git diff --check` passed.
No new hardware run or native Windows/Linux validation was performed.

## VFP software context-register writes matched to hardware (item 3, partial)

FPEXC writes now retain only EX, EN, FP2V, VECITR and INV/UFC/OFC/IOC
(mask `0xD000078D`); reserved bits read zero. FPINST software writes force the
condition field to AL while preserving the low 28 bits. FPINST2 remains writable
without condition normalization. Existing privilege and condition checks still
apply before these transformations.

Evidence: the separate hardware archive's
`261015-221630/canon/arm11/VFP_FPEXC_WRITE-SYS.log`, case 1 (build
`16e254c844f6`, Old 3DS XL), records the full write/readback vectors. In particular,
`6FFFF872` reads `40000000`, `FFFFFFFF` reads `D000078D`, FPINST written
`1E123A45` reads `EE123A45`, and FPINST2 written `2E654B32` reads unchanged.
The FPEXC fields agree with DDI0360F Table 18-8; the software FPINST asymmetry
is an observed silicon choice rather than a newly claimed architectural rule.

Regression tests replay all 15 recorded FPEXC values on all emulated ARM11 cores,
checking readback immediately and after an integer MOV, and preserving the two
instruction-context words. The existing access matrix also checks normalization
on accepted writes and unchanged state on rejected or condition-failed writes.
Applying the Old 3DS observation to New 3DS cores remains unverified on hardware.
Completed-CDP context updates and enabled-exception cumulative flags remain open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-write-mask-build.log`). `git diff --check`
passed. No new hardware run or native Windows/Linux validation was performed.

## VFP comparison cumulative flags on enabled traps (item 3, partial)

Comparisons now check IOE/IDE before setting their corresponding IOC/IDC sticky
bits. An enabled exception enters exceptional state without adding its own
cumulative bit; previously set bits remain set. Disabled exceptions still set
IOC or IDC as appropriate. Other already-accumulated flags and NZCV survive a
bounce, and the operands remain unchanged.

Evidence: `261015-221630/canon/arm11/VFP_TRAPS-SYS.log` in the hardware archive
records FCMPE single (`EEB40AC1`) and double (`EEB40BC2`) outcomes. With IOE,
keys `04042B01`/`04043B01` each report FPEXC `C0000701` and handler FPSCR XOR
input zero. With IDE, key `06000780` reports FPEXC `C0000700` and the same zero
FPSCR difference. The corresponding source's `b_add` records `r->fpscr ^ f`;
`arm11/source/vectors.s` clears FPEXC.EX, reads FPSCR into the exception record,
without writing FPSCR before that read. Thus the observation is the trapped
guest's state rather than the handler's startup FPSCR.

Regression expectations now follow those observations for IOE/IDE, both
precisions and all emulated cores. Each case also runs with IOC/IDC preset to
verify that a trap does not clear existing cumulative bits. Failed conditions,
nontrapping cases, deferred trigger state and unchanged operands remain covered.
This resolves the earlier enabled-comparison flag uncertainty; mixed exceptional
input priority, IXE comparisons and other arithmetic paths remain open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-trap-flags-build.log`). `git diff --check`
passed. Hardware evidence is from the existing Old 3DS XL archive; no new
hardware run or native Windows/Linux validation was performed.

## Precise IXE across VFP data processing (item 3, partial)

When IXE is set, both single- and double-precision CDP entry paths first test
VFP availability and pending EX. IXE enters EX and takes undefined at the CDP itself
before decoding/executing its arithmetic. This covers comparisons, copies,
absolute/negation, arithmetic, square root and conversions, including exact
operations. The conversion-specific check was removed. It preserves FPSCR,
register payloads, FPINST/FPINST2 and the other FPEXC fields. Ordinary register
and memory transfers do not acquire an IXE-only exception.

Evidence: DDI0360F 20.10.1 and the hardware archive's companion VFP observations
report all-CDP precise IXE behavior, including FCPY/FABS/FNEG. The archived
`261015-221630/canon/arm11/VFP_TRAPS-SYS.log` includes FCMPE single/double
precise outcomes with FPEXC EX and unchanged handler FPSCR. `VFP_TRAP_IXE`
records preserved FPINST; `VFP_XFER_NONARITH` establishes unaffected transfers.
The observation document also relates the all-CDP rule to MP002 336141; the
erratum's malformed-CDP software-handler loop is not modeled as a new handler.

Tests cover all 24 decoded operation families in both precisions on all emulated
ARM11 cores, failed conditions, disabled VFP, preexisting EX, vector FPSCR fields,
zero or stale FPEXC flags/iteration/FP2V, all register payloads, FPSCR and both
instruction context registers. Existing ordinary-operation tests exercise IXE
clear; the conversion matrix separately exercises exact and inexact inputs.
Other arithmetic exception classes, completed-CDP context updates and physical
pipeline timing remain open.

The first full build caught a diagnostic-policy regression: unconditionally
checking availability at CDP entry made an unknown disabled-VFP instruction
trap even when unknown-instruction skipping was selected and IXE was clear.
The centralized check now applies only with IXE set; existing decoded handlers
retain their ordinary availability checks. The original diagnostic-policy
regression suite covers this distinction. Initial log:
`/tmp/3beans-vfp-all-ixe-build.log`.

Final validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-all-ixe-final-build.log`). `git diff --check`
passed. No new hardware or native Windows/Linux run was performed.

## ARM11 CPACR access control (items 2–3, partial)

CP15 c1,c0,2 now stores a per-core CPACR, reset to zero and writable only in
its CP10/CP11 fields (mask `00F00000`). Guest User-mode MRC/MCR accesses to
this register take undefined. All seven VFP dispatcher families check the
encoded CP10 or CP11 permission before entering the VFP implementation:
00 denies access, 01 permits privileged modes, 11 permits both. Reserved 10
is conservatively denied; no hardware claim is made for that reserved value.
Denied access takes undefined even with diagnostic unknown-instruction skipping,
without entering VFP exceptional state. Failed conditions still skip the access.

Evidence: cached DDI0360F 3.4.9 specifies reset, writable fields and permissions.
The hardware archive companion `docs/observations/arm11/vfp.md` describes
`VFP_ACCESS`: denied access includes FPSID/FPEXC, privileged-only mode denies
User accesses, and mismatched CP10/CP11 fields gate by the instruction's own
coprocessor encoding on the observed Old 3DS XL (architecturally UNPREDICTABLE).
Changes take effect immediately in the serialized interpreter; the documented
IMB requirement does not currently model a delayed permission transition.

Existing VFP test fixtures now explicitly grant CP10/CP11 access before guest
VFP instructions. New coverage checks reset, writable fields and the 3x3
permission matrix with User/System mode, both condition outcomes, both
coprocessor encodings, identity/context, one/two-register transfers, loads,
stores and data processing on all emulated ARM11 cores. Other CP15 access
permissions and general CP14 behavior remain separate work.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-cpacr-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## ARM11 CP15 User-mode permissions (item 2, partial)

The MRC/MCR dispatcher now rejects ARM11 User-mode CP15 accesses before they
read or mutate registers, regardless of diagnostic skipping. Exceptions are
opcode1=0 reads of c13,c0,2/3, writes of c13,c0,2, and writes for prefetch flush
(c7,c5,4), DSB (c7,c10,4) and DMB (c7,c10,5). Nonzero opcode1 cannot alias these
permitted User operations. The missing prefetch-flush decode now invalidates
the interpreter's cached PC mapping. DSB/DMB retain the serialized memory
model's current behavior; this does not add cache/coherence simulation.

Evidence: the hardware archive's `docs/observations/arm11/cp15.md` summarizes
DDI0360F 3.4.18/3.4.26 and the `CP15_TLS_C13`, `CP15_BARRIERS`,
`CP15_PRIV_C7`, `CP15_PRIV_REGS` runs. Main ID/control are privileged, TLS c13,0,3
is User-readable but not User-writable, and exactly the three named c7
operations are accepted from User mode.

Regressions exercise all emulated ARM11 cores, 23 register/operation encodings,
all opcode1 values, read/write and passed/failed conditions with diagnostic
skipping enabled. They verify exception PC/LR/SPSR, destination preservation,
TLS write/readback, read-only TLS protection and unchanged SCTLR/CPACR after
rejected writes. Existing privileged-mode tests remain applicable. ARM9 CP15
permissions, CP14 access and privileged malformed opcode1 decoding remain open.

Initial validation caught a fixture assumption that writing zero to SCTLR
reads back zero. Its fixed/reserved readback bits remain, so the invariant now
compares against the actual pre-access SCTLR value. Initial log:
`/tmp/3beans-cp15-user-build.log`.

Final validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-cp15-user-final-build.log`). `git diff --check`
passed. No new hardware or native Windows/Linux validation was performed.

## ARM9 hardware-mandated coprocessor faults (item 3, partial)

Audit correction: ordinary ARM9 User-mode CP15 MRC/MCR was already rejected by
`undefinedCoprocessor9`, with a regression in `testArm9Coprocessors`. Recent
sections listing ARM9 CP15 permissions as wholly open overstated that gap.
The hardware's two-instruction post-MSR privilege-delay erratum (5.5) remains
unmodeled; the normal User-mode rule is present.

CP14 MRC and CP15 MCRR now always take undefined on ARM9 even with diagnostic
unknown-instruction skipping. The prior CP14 exclusion was too broad: internal
debug hardware exists, but the ARM946E-S does not expose a readable CP14 debug
communications channel. Other CP14 instruction classes and CP15 MRRC retain
their existing handling pending separate evidence.

Evidence: the separate hardware archive's `docs/observations/arm9/mpu.md`,
CP15/CP14 section, records every CP14 MRC encoding as undefined in both modes
and CP15 MCRR as undefined in both modes. Its run `510815-135025` and
DDI0201D 2.3.1 provide the access-control context. The same document records
the post-MSR erratum separately; it is not inferred to be solved by this patch.

Regression coverage samples coprocessor opcode/register fields independently
for CP14 MRC and CP15 MCRR in User and System modes with passed/failed conditions
and diagnostic skipping enabled. It verifies vector/LR/SPSR, unchanged r0 and
SCTLR. The generic policy test now expects the hardware-required CP14 MRC fault
on ARM9 while preserving its current ARM11 behavior.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-arm9-cp14-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## Context ID and ASID-tagged translations (items 2/4, partial)

ARM11 Context ID (c13,c0,1) now has per-core full 32-bit storage, reset zero.
Its low byte selects the address space. Extended-format section, large-page and
small-page descriptors cache their nG attribute and ASID. Data reads/writes and
instruction lookup rewalk a non-global entry on ASID mismatch; global entries
match every ASID. Changing Context ID invalidates the interpreter's cached PC
pointer so it cannot bypass this check. Changing only the high process-ID bits
does not discard translations.

ASID invalidation (c8,c5/6/7,2) now removes only matching non-global entries;
operand bits above the low byte are ignored. Global mappings and other ASIDs
survive. The existing unified instruction/data translation cache means the
instruction-only/data-only forms still share invalidation scope; separate TLBs
and exact capacity/replacement remain unmodeled. One cached translation per
virtual page means another ASID can replace that page's older entry; retaining
multiple ASIDs simultaneously is not claimed. FCSE relocation remains open.

Evidence: hardware archive `docs/observations/arm11/mmu.md`, MMU_EXTRA ASID/nG
and TLB-survival sections, with DDI0360F 3.4.20/3.4.25. A changed ASID must not
reuse a previous non-global translation, global entries match all ASIDs, and
TLBIASID explicitly spares globals. The observations caution that retaining an
old ASID's entry depends on capacity, replacement and instruction/data footprint;
the interpreter's cache is not a hardware replacement model.

Regression tests cover all emulated ARM11 cores and three descriptor formats,
global/non-global mappings, high process-ID vs low ASID changes, descriptor
updates without maintenance, matching/nonmatching ASID invalidation, full
invalidation, instruction reads and data writes. They verify the old or new
physical backing at each stage. User-mode CP15 gating applies to Context ID.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-asid-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## Address-specific TLB invalidation (item 4, partial)

ARM11 c8,c5/6/7,1 now invalidates a matching address's global entry or an entry
with the operand's ASID. c8,c5/6/7,3 ignores ASID and invalidates matching
addresses. These no longer flush unrelated translations. Matching uses the
cached descriptor's size (4 KiB, 64 KiB, 1 MiB or 16 MiB), removing all cached
4 KiB fragments of that architectural mapping. The operand's low byte is ASID
for operation 1; bits 11:8 are ignored. Cached instruction pointers are cleared
so the next fetch rechecks the translation.

Evidence: DDI0360F 3.4.20/Table 3-33 defines address/ASID matching and global
entry behavior. Hardware observations in the separate archive's ARM11 MMU
notes confirm address invalidation rewalks descriptors. The hardware erratum
721879 with overlapping mixed-size entries remains unmodeled: this cache holds
one translation per virtual page, not simultaneous overlapping hardware entries.
Instruction/data invalidations still share the unified emulator cache; FCSE,
TLB lockdown and exact replacement/capacity remain open.

Regressions cover all emulated ARM11 cores, four mapping sizes, global/non-global
entries, all three c8 banks and both address invalidation forms. After changing
page tables without maintenance, they verify matching/wrong ASIDs, ignored
operand bits, sibling fragments, unchanged unrelated mappings, and instruction
reads after invalidation. The tests deliberately depend on stale translations
surviving unrelated maintenance, rather than merely checking final memory.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-tlbi-mva-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## ARM11 FCSE relocation (items 2/4, partial)

CP15 c13,c0,0 now stores each core's FCSE PID (bits31:25), reset zero. With
the MMU enabled, virtual addresses below 32 MiB are relocated by that PID
before translation/cache lookup; higher addresses remain unchanged. Translation
cache entries are indexed by MVA, so changing PID preserves their contents
while invalidating the interpreter's cached instruction pointer. Instruction
fetches, data reads/writes and VA-to-PA queries all apply relocation. TLB
maintenance operands are already MVAs and are not relocated again.

Alignment and translation/permission fault transport reports the MVA for ARM11.
Unaligned accesses spanning a split are relocated per original virtual byte,
including the 32 MiB boundary. Debug memory callbacks retain their original
CPU virtual address. A nonzero PID with the MMU disabled is outside the
required software contract (DDI0360F says clear PID before disabling MMU);
the emulator currently leaves physical accesses unchanged in that case.

Evidence: DDI0360F 3.4.24 describes the PID mask, address mapping, retained TLB
entries and instruction-prefetch synchronization requirement. The hardware
archive's ARM11 MMU notes confirm PID1 relocation, FAR=MVA, and VA-to-PA queries
using the original VA as input. Cache/TLB maintenance uses modified addresses.
The real core's prefetched old-PID instructions and BTAC timing remain unmodeled.

Tests cover every emulated ARM11 core, PID reset/readback, PID0/1/2 switching,
instruction/data pointer lookup, writes, translation queries, stale translation
survival across PID switches, MVA-targeted invalidation, a read crossing 32 MiB,
and translation/alignment faults carrying the modified address. TLB lockdown,
separate instruction/data TLBs and cache/coherence instrumentation remain open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-fcse-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## Unified TLB audit and table-register write semantics (item 4, partial)

Correction to earlier ledger entries and status reports: separate instruction
and data TLB maintenance is NOT a missing feature for this core. DDI0360F
Table3-34's following note explicitly says the processor has a unified TLB and
instruction/data operations perform the equivalent unified operation. Retain
that behavior. Modeling separate microTLB timing/capacity is a different issue;
splitting maintenance into independent instruction/data mappings would be wrong.

TTBR0, TTBR1 and TTBCR writes no longer implicitly invalidate translations.
They select the tables used by future misses; cached mappings continue to apply
until matching maintenance or replacement. This also lets firmware tests expose
missing TLB maintenance after replacing a page-table base. Evidence: DDI0360F's
MMU descriptor-walk description explicitly selects the table on a TLB miss;
3.4.20 defines separate maintenance operations. Section5's MMU-disable note
explicitly says disabling/re-enabling preserves TLB contents. No hardware
TTBR-write-only experiment is claimed here.

New regressions exercise TTBR0 replacement, TTBR1 replacement and switching
TTBCR's table selection on every emulated ARM11 core. They verify stale data
and instruction translations survive the register write and MMU disable/re-enable,
then refresh after explicit address invalidation using the instruction-bank
encoding. That last assertion also protects the documented unified behavior.
Existing address/ASID tests cover all three maintenance banks. Lockdown,
replacement capacity/timing and cache/coherence instrumentation remain open.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-ttbr-preserve-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## Reserved ARM11 CP15 opcode1 and MCRR decoding (items 2/3, partial)

ARM11 CP15 MRC with nonzero opcode1 and CRn other than c15 now takes undefined.
Nonzero-opcode1 MCR to c7/c8 also takes undefined before reaching maintenance,
translation-query or WFI handlers. CP15 MCRR is always undefined on ARM11 as
well as ARM9. These are architectural/hardware-required faults, unaffected by
diagnostic skipping. Failed instruction conditions still prevent execution.

Evidence: hardware archive `docs/observations/arm11/cp15.md` and its
`510815-135025/arm11/CP15_CENSUS-SYS.log` census. All nonzero-opcode1 c7/c8
writes and all 256 CP15 MCRR encodings fault; completing nonzero-opcode1 MRC
encodings are confined to c15. The c15 exception is retained. This does not
claim a complete CP15 decode map: nonzero-opcode1 writes outside c7/c8,
c15 implementation-defined registers and opcode1=0 reserved encodings still
need separate auditing. ARM9's different read-alias behavior is unchanged.

Regressions on all emulated ARM11 cores exhaust c7/c8 nonzero-opcode1 writes
and CP15 MCRR opcode/CRm combinations, and sample every nonzero opcode1 with
CRn0–14 for reads. Each runs with passed/failed conditions and diagnostic
skipping enabled, checking exception vector, LR/SPSR and destination preservation.
This includes malformed WFI/cache/TLB commands that previously reached valid
handlers because opcode1 was discarded.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-cp15-opcode-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## CP15 MRC to R15 updates NZCV (items 2/3, partial)

CP15 MRC with Rd=15 now copies only result bits31:28 into CPSR.NZCV. It leaves
CPSR[27:0] and the PC unchanged, and execution continues sequentially. Ordinary
MRC destinations still receive the complete value. Privilege/encoding rejection
happens before the read or flag update. The prior implementation wrote through
the register pointer and therefore corrupted the PC instead of updating flags.

Evidence: GBATEK's MRC/MCR description explicitly specifies the R15 flag form.
The hardware archive's `arm9/mpu.md` MRC_PC_FLAGS section records all 16 flag
patterns, Q preservation and no branch (DDI0100E A4.1.30). That hardware probe
uses the ARM9 process-ID register; the emulator regression uses an implemented
MPU-region register for ARM9 and Context ID for ARM11 to supply the same result
flag patterns, without claiming that ARM9's process-ID register is implemented.

Regressions cross all 16 returned flag patterns with all 16 initial patterns,
R0/R15 destinations and passed/failed conditions on every emulated CPU. They
check lower CPSR bits, ordinary destinations, sequential execution of the next
instruction, and User-mode rejection before flags are committed. VFP-specific
R15 decode forms and other coprocessor transfers remain separate audit work.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-mrc-flags-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## VFP single-register transfer reserved fields (item 3, partial)

FMRS/FMSR (CP10 opcode1=0) now reject nonzero CRm or opcode2 bits1:0 before
moving data. Opcode2 bit2 remains the valid N bit selecting an odd single
register. Malformed transfers take undefined regardless of diagnostic skipping;
failed ARM conditions do not execute the check. Existing system-register and
CP11 transfer reserved-field checks remain in place.

Evidence: the separate hardware archive's `docs/observations/census.md` VFP
MRC decode section records only CRm=0 and opcode2=0/4 as completing FMRS forms,
including odd single registers. The FMSR check uses the corresponding reserved
fields of the register-transfer encoding; the read census is not claimed to be
a hardware sweep of writes. Both forms remain non-arithmetic, so IXE and the
other FPSCR trap-enable bits alone do not make a valid transfer fault.

Regressions exhaust CRm/opcode2 combinations at the first, middle and last
single-register pairs on all emulated ARM11 cores, in both directions, with
passed/failed conditions and diagnostic skipping enabled. They verify the
selected payload, all other register payloads, FPSCR/FPEXC preservation and
precise undefined context. Other reserved opcode1 forms, two-register transfers
and unsupported VFP system-register numbers remain separate decoding work.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-single-decode-build.log`). `git diff --check`
passed. No new physical-hardware or native Windows/Linux validation was performed.

## VFP two-register transfer opcode validation (item 3, partial)

FMRRS/FMSRR now require opcode bits7:4 to be 0001 or 0011; the latter selects
an odd single-register pair. FMRRD/FMDRR require 0001. Reserved forms take
undefined before any payload transfer even with diagnostic skipping enabled.
The checks leave FPEXC/FPSCR unchanged and do not treat arithmetic enable bits
as transfer exceptions. Existing enable/EX checks still apply to valid forms.

Evidence: DDI0360F Chapter18's FMDRR/FMRRD/FMSRR/FMRRS encoding formats, and the
hardware archive's `docs/observations/census.md` coprocessor-space results:
CP10 MRRC completes only for 0001/0011, CP11 only for 0001. Write validation
follows the corresponding documented encoding, not a claim that the read-only
census swept writes. Undefined/UNPREDICTABLE general-register aliases and
single pairs starting at s31 remain outside this change.

Tests cover all 16 opcode values, first/middle/last register positions, both
precisions, directions and conditions on all emulated ARM11 cores. They check
all VFP payloads, both ARM destinations, FPSCR/FPEXC, vector/LR/SPSR and valid
odd pairs crossing double-register boundaries. Existing direct test setup calls
now use valid opcode1 rather than relying on the old decoder accepting opcode0.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-pair-decode-build.log`). `git diff --check`
passed. No new physical-hardware or native Windows/Linux validation was performed.

## FPSCR implemented-field write mask (item 3, partial)

FPSCR writes retain the implemented VFPv2 fields (mask `F3F79F9F`) and clear
reserved bits27:26,19,14:13,6:5. Rounding, DN/FZ, both STRIDE bits, LEN,
exception enables, cumulative flags and NZCV remain writable. Existing EN/EX
checks still precede writes; vector length/stride are derived from the retained
control fields.

Evidence: DDI0360F Table18-6 identifies these implemented fields and marks the
others Should Be Zero. Clearing invalid writes to SBZ fields is an explicit
modeling choice, not a claim of a complete hardware write/readback sweep: the
inspected archive confirms valid field behavior but does not establish arbitrary
reserved-bit write results. A future physical probe could refine this choice.

Regression coverage walks all 32 input bits and all-ones/all-zero writes in
User/System mode on every emulated ARM11 core, including failed conditions and
guest FMRX readback. This verifies implemented controls survive independently,
reserved bits do not become persistent state, and failed writes preserve FPSCR.
The existing operation matrices continue to test valid rounding/vector/exception
control values. Remaining arithmetic and context-capture gaps are unchanged.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-fpscr-mask-build.log`). `git diff --check` passed.
No new physical-hardware or native Windows/Linux validation was performed.

## Deterministic VFP float-to-integer conversion (item 3, partial)

All eight FTOUI/FTOUIZ/FTOSI/FTOSIZ single/double forms now convert IEEE bit
patterns to integer magnitudes, independent of the host floating environment.
They honor FPSCR rounding or the Z form's forced truncation, including ties to
even, negative values rounding to zero, and signed/unsigned limits. Invalid
results saturate (NaNs produce zero) with IOC; ordinary inexact results set IXC.
Invalid results do not add IXC. No host floating-to-integer casts remain in
these operations, avoiding undefined behavior for NaNs/infinities/out-of-range
inputs. Aliased source/destination payloads are read before committing output.

NaNs with DN clear and subnormals with FZ clear enter deferred input-exception
state. FZ inputs become zero with IDC unless IDE traps; IOE traps preserve
FPSCR and destination and include the VFP11 pessimistic threshold rules. IXE
continues to use the common precise CDP entry path. Other arithmetic and
completed-CDP context updates remain open.

Evidence: DDI0360F 20.12.10 Tables20-12/13 defines saturation and the different
IOE thresholds for signed/unsigned and truncating/nontruncating conversions.
Hardware archive `arm11/vfp.md` documents FTOSIZS/D, FTOUID and FCVT_EXTRA
results across rounding modes, negative zero, limits, NaNs, infinities and
subnormal inputs. The hardware contradicts the table's literal unsigned -0
bounce wording; zero is accepted here, consistent with the archive.

Regression cases use independently generated Python Fraction integer-rounding
expectations and IEEE-encoded inputs. The matrix covers both precisions,
signedness, all rounding modes, both Z variants, IOE settings, failed conditions,
all emulated ARM11 cores, and aliased destination/source. It checks saturation,
output high-word preservation, cumulative flags and deferred IOE exceptional
state. These regressions are not a full replay of every hardware vector.

Validation: full macOS `nix build -L --keep-failed` passed session and CLI
scripting tests (`/tmp/3beans-vfp-tointeger-build.log`). Subsequent edits were
documentation-only; `git diff --check` passed. No new physical-hardware or
native Windows/Linux validation was performed.

## Replay of archived hardware float-to-integer results (item 3, partial)

Added 620 captured input/control/result/flag vectors to the session regression
suite, replayed on all four emulated ARM11 cores. Expectations are taken from
hardware output, rather than calculated using the emulator's conversion helper.
The vectors cover fractional values around signed and unsigned limits, all four
rounding modes, truncating variants, negative zero, NaNs, infinities and denormals.
All captured result and cumulative-flag pairs match the current implementation;
no additional conversion implementation change was needed in this pass.

Provenance: `/Users/animus/Developer/3ds-instruction-test-firm/docs/observations/runs/261015-221630/canon/arm11`,
build `16e254c844f6`, captured on an Old3DS XL:

- `FCVT_EXTRA-SYS.log`: 352 completed conversions.
- `FTOSIZS-SYS.log`: 84 completed conversions.
- `FTOSIZD-SYS.log`: 92 completed conversions.
- `FTOUID-SYS.log`: 92 completed conversions.

The suite additionally reproduces FCVT_EXTRA's eight FZ=0 denormal-input bounce
cases. The source fixture confirms raw input 1 for both precisions. Checks cover
deferred EX/INV state, FPINST, the next FPSCR access taking undefined exception,
and unchanged destination. Completed cases also check source preservation and
the untouched neighboring single register.

This is a replay of selected archived hardware cases, not validation of every
VFP instruction or full exception-context timing. Running them on four emulated
cores does not establish physical New3DS behavior. Completed-CDP FPINST/FPINST2
updates and other arithmetic gaps remain open.

Validation: full macOS `nix build -L --keep-failed` exited successfully with both
Session tests passed and CLI scripting tests passed
(`/tmp/3beans-vfp-hardware-conversions-build.log`). `git diff --check` passed.
No new physical-hardware run or native Windows/Linux validation was performed.

## Completed VFP data-operation context (item 3, partial)

Successful recognized VFP CDPs now write their AL-normalized encoding to both
FPINST and FPINST2, set FPEXC.VECITR to 111, clear INV/UFC/OFC/IOC and preserve
FP2V. A common completion helper covers both precisions and all recognized
arithmetic, comparison and conversion operations. Disabled accesses, pending
EX, precise IXE, deferred exceptions and unknown encodings do not take this
completion path. Register and memory transfers do not update CDP context.

Evidence: hardware run `261015-221630/canon/arm11/VFP_FPEXC_WRITE-SYS.log`,
cases 14-18, explicitly records FCPYS/FADDS completion, retained FP2V, cleared
UFC, and unchanged context when EX blocks execution. The observations document
also records completed FCPYD context through VFP_ACCESS. Tests exercise these
states plus mixed cause bits, disabled EN and failed conditions on every
emulated ARM11 core. Existing conversion and comparison matrices now assert
completed context rather than the previous untouched reset state.

This models serialized completion, not the hardware pipeline's pre-trigger
FPINST2 capture or vector exception iteration rewriting. Those remain open,
alongside incomplete arithmetic exception and rounding behavior.

Validation: full macOS `nix build -L --keep-failed` exited 0; session and CLI
scripting suites passed (`/tmp/3beans-vfp-completion-build.log`). After the build
started, only a test provenance comment and this ledger were edited.
`git diff --check` passed. No new physical-hardware or Windows/Linux run.

## ARM11 c7 write decode census (items 2/3, partial)

ARM11 MCR p15,c7 now rejects reserved CRm/opc2 combinations before register
routing. This includes attempts to write the read-only PA register c7,c4,0.
Architecturally undefined encodings trap even with unknown-instruction skipping
enabled. The existing nonzero opcode1 rejection and User-mode restrictions
remain in place. ARM9 decoding is unchanged.

Evidence: `runs/510815-135025/arm11/CACHE_OPS-SYS.log`, build `8f5142b65885`,
under the supplied hardware observations. Its complete c7/c8 census includes
undocumented accepted encodings; these are retained rather than rejected solely
because the manual omits them. Tests replay the recorded completing ranges for
all 128 opcode1=0 c7 combinations and all 128 c8 combinations, on each emulated
ARM11 with both passing and failing ARM conditions. Rejected cases check vector,
LR, SPSR and source preservation. Existing tests cover all nonzero opcode1
combinations and User-mode restrictions. WFI is allowed to halt, then explicitly
unhalted by the fixture before the next independent case.

This corrects instruction acceptance, not cache data/coherence semantics.
Accepted but unimplemented maintenance operations still use the existing stubs
or unknown-register diagnostic path. Other CP15 write banks still need an
opcode1 audit; the c7/c8 census provides no evidence for those banks.

Validation: full macOS `nix build -L --keep-failed` exited 0 and both session
and CLI scripting suites passed (`/tmp/3beans-cp15-cache-decode-build.log`).
Only documentation changed after the build began. `git diff --check` passed.
No new physical-hardware run or native Windows/Linux validation was performed.

## Complete ARM11 CP15 MRC acceptance census (items 2/3, partial)

ARM11 guest MRC p15 decoding now restricts CRn/CRm/opc2 as well as opcode1
before reading any register or changing the destination. Reserved encodings
raise undefined even in skip mode. c15 remains decoded for all opcode1 values,
as observed on hardware. Existing User-mode restrictions remain unchanged.

Added missing read-only ID_PFR0, ID_PFR1, ID_DFR0 and TLB type values, the Main
ID aliases, reserved feature-register zeros, and c1 opc2 4-7 read aliases of
opc2 0-3. The auxiliary control register remains unimplemented; aliasing its
read does not imply its state or effects are modeled.

Evidence: supplied hardware `runs/510815-135025/arm11/CP15_CENSUS-SYS.log`,
build `8f5142b65885`. The test fixture's inclusive accepted ranges were extracted
from that log, confirming 1106 accepted of 16384 encodings independently of the
decoder implementation. Tests exercise all encodings with passing and failing
conditions on all four emulated ARM11 cores in skip mode. Rejected reads check
undefined vector, LR, SPSR and unchanged destination. Accepted reads check
completion, and all 24 c0 feature/identity values are checked against captured
results (CPU ID is adjusted for the executing emulated core). c1 alias reads
are checked against their base register. Other dynamic register values are not
claimed to match the captured firmware state. PMU, lockdown and memory-attribute
registers remain incomplete, even where their encodings correctly complete.

Validation: full macOS `nix build -L --keep-failed` exited 0, with session and
CLI scripting suites passing (`/tmp/3beans-cp15-read-census-build.log`).
`git diff --check` passed. Only this documentation changed after starting the
build. No new physical-hardware run or native Windows/Linux validation.

## ARM11 auxiliary control register state (items 2/18, partial)

ACTLR (c1,c0,1) now retains independent state for each ARM11 core and resets
to 0x0000000F. Bits 6:0 retain parity reporting, SMP participation, exclusive
cache policy, instruction folding and prediction controls. Reserved bits are
kept zero. c1,c0,5 reads use the already implemented hardware read alias.
Guest User-mode writes remain undefined and cannot change the register.

Evidence: cached ARM11 MPCore DDI0360F Table 3-2 gives reset 0xF and R/W;
section 3.4.8/Table 3-21 specifies bits 6:0 and privileged access. Its prose
calling the register read-only conflicts with the table and its own MCR
instruction listing. Hardware CP15_CENSUS records 0x2F (SMP enabled by firmware)
and its read alias; SMP observations explicitly toggle bit 5. This does not
establish arbitrary reserved-bit write results. Clearing SBZ bits is a modeling
choice; the manual requires read-modify-write preservation of reserved bits.

Regression tests walk every input bit plus all-ones and the observed 0x2F,
exercise privilege and ARM conditions, verify guest MRC readback through both
aliases, check all peer cores remain unchanged, and check reset restoration.
These tests establish register storage, not implemented cache or pipeline
behavior. SMP coherency, cache inclusion, parity injection and prediction timing
remain unfinished. Nonzero opcode1 write decoding outside c7/c8 remains open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-actlr-build.log`). Only documentation
changed after starting the build. `git diff --check` passed. No new hardware
run or native Windows/Linux validation was performed.

## STREX translation and permission checks with an open monitor (item 1, partial)

All four ARM11 STREX widths now check MMU translation and write permissions
before testing the reservation or assigning the status result. The check uses
the same cached translation, ASID, FCSE and access-permission machinery as normal
writes, but performs no memory write, tag increment or data watchpoint callback.
Alignment checks retain precedence. Translation failures are marked as writes,
so DFSR.WnR is set even when translation failed before access-permission checking.

Evidence: supplied `arm11/system-corners.md`, EXCL_PROBES case 22, records
CLREX followed by STREX to unmapped address zero taking a data abort, DFSR 0x805
and FAR zero. Previously short-circuit reservation failure skipped translation.
Write permission checking uses the architecture's write access rules; the case22
capture specifically proves translation ordering, not all permission combinations.

Regression cases exercise byte, halfword, word and doubleword STREX with an open
monitor against unmapped and User read-only sections, on every emulated ARM11.
They check DFSR 0x805/0x80D, FAR, saved CPSR/LR, unchanged status destination and
unchanged memory. Failed conditions must do none of those checks. Existing
exclusive alignment and successful-access tests remain in the full suite.

This does not complete exclusive-monitor emulation: physical-address tagging,
shared/global monitor invalidation, size-overlap behavior, and removal of the
current value-comparison approximation remain open. This pass does not change
failed-store reservation transitions, which need separate evidence.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-strex-fault-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## Precise exclusive-load state updates (item 1, partial)

LDREXB/H/word previously assigned excAddress inside the read argument, before
translation could throw. A failed load with an old reservation therefore left
its Exclusive flag and value paired with the new, faulting address. Each load
now commits its destination, address, value and Exclusive flag after the read
succeeds. LDREXD stages both words before committing its register pair and
reservation, preventing partial state if a later read faults.

Regression cases take an unmapped-section fault in each width on every emulated
ARM11, both with an existing reservation and with an open monitor. They verify
DFSR/FAR, unchanged destination registers, and retry STREX to the old address
without CLREX to detect corrupted or spuriously created reservations.

Evidence boundary: hardware EXCL_EVENTS/EXCL_PROBES establish that exception
entry/return and an ordinary faulting load do not clear a local reservation.
They do not directly establish the reservation transition for a faulting LDREX.
Keeping the previous state until successful completion is the emulator's precise
fault modeling choice, not a claimed hardware measurement of that sequence.
A dedicated physical probe should check it. Doubleword second-access failure
is also not directly exercised by this naturally aligned section-fault fixture.
The broader monitor approximation and physical-memory abort gaps remain open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with both session
and CLI scripting suites passing (`/tmp/3beans-ldrex-fault-build.log`). Only this
ledger changed after the build started. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## SWP/SWPB precise abort results and WnR (item 1, partial)

SWP and SWPB now stage the loaded value until the store succeeds, leaving Rd
unchanged when write permission faults after a successful read. ARM11 marks
all swap memory aborts as writes, including read-side translation/permission
faults and SWP alignment faults. ARM9 fault direction is unchanged; its
successful misaligned word rotation still happens after the completed swap.

Evidence: supplied arm11/mmu.md MMU_EXTRA records unchanged Rd/memory on
SWP/SWPB aborts and WnR=1 on permission, translation and domain cases. The
alignment archive likewise records WnR=1 for all observed SWP alignment faults.
This follows the measured MPCore behavior, not the differing ARMv7 rule that
uses WnR=0 if a read would also have faulted.

New tests exercise SWP and SWPB against unmapped, no-access and User read-only
sections on every emulated ARM11, with both passing and failed conditions.
Checks cover PC, DFSR/FAR, saved CPSR/LR, unchanged destination/source and memory.
The existing alignment matrix now expects hardware-observed write direction.
Read-only cases distinguish the previous premature destination assignment from
faults that occur before any value is read. Physical bus aborts, transactional
MMIO side effects and broader multiword restart behavior remain open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with both session
and CLI scripting suites passing (`/tmp/3beans-swp-fault-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## PAR ordinary memory attributes (items 2/18, partial)

Successful VA-to-PA queries now report Type, Shareable, Inner and Outer policy
fields alongside the physical address. TEX/C/B decoding follows DDI0360F
Tables 5-3/5-4; PAR bit positions follow Table 3-32. Strongly ordered and shared
Device encodings force S=1; non-shared Device forces S=0; Normal memory uses
the descriptor's S bit. PAR reports the encoded WT policy even though the
MPCore's L1 treats WT as noncacheable. Reserved encodings produce deterministic
zero attribute bits, not a claim of hardware behavior for those encodings.

Evidence: hardware arm11/mmu.md MMU_XLAT records low fields 100,140,A8,BC,80,94,40
for TEX/C/B 0,1,2,3,4,7,8 respectively. The remaining TEX>=4 policies are from
the manual. Tests cover all 23 defined encodings, both S values, sections,
supersections, small pages and large pages, all four query access modes and
all emulated ARM11 cores. The supersection fixture deliberately sets descriptor
domain bits to 15 while only domain 0 is accessible, verifying the existing
domain-zero behavior. Older permission tests now include the strongly ordered
attribute bits on successful queries.

This does not yet implement TRE/PRRR/NMRR remapping or actual cached memory
behavior. Those remain open; this change reports ordinary descriptor attributes.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-par-attributes-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## TEX remapping in translation queries (items 2/18, partial)

Added per-core PRRR/NMRR register state, reset values 00098AA4/44E048E0,
and write/readback. With SCTLR.TRE set, PAR selects the type by {TEX[0],C,B},
ignores TEX[2:1], takes Normal cache policies from NMRR, and selects Device or
Normal shareability using PRRR and the descriptor S bit. Strongly ordered
memory remains shareable. Without TRE the ordinary TEX/C/B path is unchanged.

Evidence: hardware MMU_EXTRA's remap probe writes 00098866/44E248E1 and records
low PAR fields 098,140,100,098 for descriptor encodings 0,3,4,8. Regression
cases replay those and their TRE=0 counterparts for every access-query mode
on every emulated ARM11. Additional tests independently vary both shareability
selectors, verify all-ones register readback and check reset restoration.
DDI0360F Tables 3-35..38 and 5-6/5-7 define selection and field layouts.

Hardware CP15_WRITE records all-ones PRRR as 000F0000 and NMRR as CFFFCFFF.
PRRR therefore clears reserved type-3 fields here, alongside reserved bits.
Generalizing that all-ones result to individual type-3 fields is a modeling
inference; type 3 and remap slot 6 are architecturally unpredictable/reserved.
Reserved slot 6 produces deterministic zero PAR attributes.

This implements register state and translation-query reporting, not data-cache
behavior or remapped memory-type effects on actual bus transactions. Cache,
coherency and MMU-disabled memory attributes remain unfinished. Other CP15 write
opcode1 decoding outside c7/c8 remains open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-tex-remap-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## ARM11 ordinary CP15 write opcode1 rejection (items 2/3, partial)

ARM11 MCR p15 now rejects nonzero opcode1 for all ordinary banks c0-c14,
before dispatching a register write. Previously only c7/c8 had this check;
other banks discarded opcode1, allowing reserved encodings to change SCTLR,
CPACR, translation bases, fault state, remap registers or thread IDs. c15 is
excluded because it contains implementation-specific nonzero-opcode1 operations.
ARM9 decoding is unchanged.

Evidence: DDI0360F Table 3-2 and the individual register access encodings specify
opcode1=0 for the ordinary banks. Hardware CACHE_OPS confirms all nonzero c7/c8
writes are undefined. The supplied census is exhaustive for reads and c7/c8
writes, not for other write banks; rejection in those banks follows the manual,
not a claim of a complete physical MCR census.

Regression coverage enumerates all 7 nonzero opcode1 values, all 15 ordinary
banks, all 16 CRm and all 8 opcode2 values, with passing and failed conditions,
on every emulated ARM11 in skip mode. It checks exception vector/LR/SPSR and
source preservation, then verifies snapshots of all implemented mutable
ordinary-register families remain unchanged. Opcode1=0 reserved write fields
and c15 behavior still require further audit.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-cp15-write-opcode-build.log`). Only
this ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## Hardware IFSR and TTBR1 write masks (items 1/2, partial)

IFSR software writes now retain 0x100F rather than 0x140F, so bit 10 reads zero.
TTBR1 writes retain 0xFFFFC01A, clearing reserved low address/control bits while
preserving the 16-KiB table base, outer policy and shareability fields. Existing
TLB entries are still retained across TTBR writes; this changes register storage,
not maintenance semantics. TTBR0's separate, N-dependent layout is unchanged.

Evidence: hardware run 261015-221630/canon/arm11/CP15_WRITE-SYS.log cases 15/16
record IFSR FFFFFFFF -> 0000100F and zero -> zero; cases 27/28 record TTBR1
FFFFFFFF -> FFFFC01A and zero -> zero. DDI0360F Table 3-24 defines TTBR1's
base, RGN and S fields. Regression tests walk input bits and replay all-ones/zero
through guest MCR/MRC, testing privilege and failed conditions on every emulated
ARM11. Existing fault tests now expect masked IFSR readback after their poison
writes. This is no claim of a new hardware bit-by-bit sweep.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-cp15-write-masks-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## TLB lockdown slots and maintenance (items 2/4/18, partial)

Added eight architectural lockdown slots per ARM11 plus c10,c0,0 state (mask
1C000001). A successful table walk with P=1 fills the selected victim with the
whole descriptor range, permissions, ASID/global attribute and physical base.
Subsequent software-map misses can use that slot without rereading descriptors.
Full TLB invalidation discards ordinary software mappings but retains locked
slots; MVA/ASID, MVA/all-ASID and ASID-only maintenance remove matching locks,
with global entries spared by ASID-only invalidation. Replacing a victim evicts
its old descriptor; unrelated locked slots survive. Reset clears lockdown state.

Evidence: DDI0360F 3.4.22 describes eight slots and P/victim selection; 3.4.20
specifies full versus targeted maintenance. Hardware MMU_EXTRA records a locked
page surviving c8,c7,0 and being removed by c8,c7,1. CP15_WRITE records the
1C000001 all-ones readback. Tests in this pass exercise all eight slots using
sections, sibling 4-KiB software fragments, full maintenance, matching and wrong
ASIDs, all-ASID MVA maintenance, global preservation and victim replacement on
every emulated ARM11. Small/large-page and supersection lockdown fixtures still
need explicit coverage; this pass's section test is not a literal replay of the
hardware small-page fixture.

Implementation limit: victim replacement conservatively drops ordinary software
TLB fragments, since they can contain copies of the old victim; locked slots
remain. This does not model finite set-associative replacement or micro-TLB
timing. PAR queries still use the explicit table-walk path rather than consulting
lockdown slots; query-versus-TLB behavior needs separate verification. Cache
coherency and actual memory-attribute effects remain unfinished.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-tlb-lockdown-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## Lockdown mapping-format and permission validation (items 2/4/18, partial)

Extended lockdown regression coverage to 4-KiB small pages, 64-KiB large pages
and 16-MiB supersections, on every emulated ARM11 and through all three c8
maintenance banks. Fixtures remove the descriptor after locking, invalidate all,
and read the last word in the covered range. They verify retained AP/APX and
XN permissions with privileged/User data reads, denied writes and instruction
fetches. Wrong-ASID maintenance preserves the lock; matching MVA+ASID targeting
the range end removes the whole locked descriptor and cached fragments.

The small-page sequence follows the behavior recorded by hardware MMU_EXTRA:
full invalidation retains a removed page's locked translation, targeted MVA
maintenance removes it. The extra format and permission combinations are
regression coverage derived from the architecture, not new hardware captures.

Also preserve the staged descriptor when software TLB generation rollover
clears the fragment array during a lockdown fill. This is an implementation
edge-case fix; the new matrix does not force 32-bit generation rollover.
The previously listed ordinary-TLB capacity/timing and PAR query limitations
remain. Cache coherency and memory-attribute effects remain unfinished.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-lockdown-formats-build.log`). Only
this ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## VA-to-PA queries share the TLB (items 2/4/18, partial)

With the MMU enabled, VA-to-PA queries now use the current software TLB mapping
and ASID check, filling on a miss through the same path as memory accesses.
This includes lockdown lookup/fill and retained descriptor permissions. Queries
no longer bypass stale or locked translations by unconditionally rereading the
tables. They still return failures through PAR without modifying abort registers
or accessing the translated data. MMU-disabled query behavior is unchanged.

Evidence: DDI0360F 3.4.19 explicitly says VA-to-PA uses the current ASID to
perform the comparison in the TLB. The hardware archive establishes stale
translations and lockdown maintenance independently; this combination is
manual-derived, not a new captured PAR-versus-lockdown experiment.

New regressions on every emulated ARM11 verify query-fill sharing with data
accesses, stale descriptors, nG ASID switching, explicit invalidation, locked
translations after descriptor removal and full invalidation, targeted removal,
and unchanged DFSR/IFSR/FAR on successful and failed queries. Attribute fixtures
now explicitly invalidate after changing page tables rather than depending on
the old query bypass. Finite TLB replacement and micro-TLB timing remain open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-par-tlb-build.log`). Only this ledger
changed after starting the build. `git diff --check` passed. No new physical
hardware run or native Windows/Linux validation was performed.

## Bit-preserving VFP copy and sign operations (item 3, partial)

FCPY, FABS and FNEG in both precisions now operate on integer payload words.
Only the sign bit is cleared/toggled; no host float assignment or arithmetic is
needed. The shared helper retains scalar, mixed-vector and vector register-bank
selection. Double operands are staged before writes for aliased registers.
Existing CDP entry checks still handle precise IXE, and completion still updates
FPINST/FPINST2/FPEXC. Square root retains its separate arithmetic path.

Evidence: hardware FPSCR_DN_EXTRA records preservation of QNaN/SNaN fractions
with only the sign changed and no IOC/bounce; FPSCR_FZ_EXTRA records denormals
being copied rather than flushed. Regressions test NaNs, infinities, signed zero
and denormal payloads with all DN/FZ combinations and other exception enables,
checking output payload, neighboring single register, FPSCR preservation and
absence of EX on every emulated ARM11. These new payload cases are scalar;
full vector overlap/stride hardware conformance remains open. This change makes
semantics explicit across host compilers, not a claimed newly reproduced macOS
floating-point failure.

The unknown-register warning deduplication request was also rechecked:
Core::unknownRegister already uses a per-Core set keyed by space, CPU, address,
width and direction, so repeated nontrapping warnings are suppressed per run.
No change to that existing behavior was necessary.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-vfp-sign-build.log`). Only this ledger
changed after starting the build. `git diff --check` passed. No new physical
hardware run or native Windows/Linux validation was performed.

## VFP short-vector control decoding (item 3, partial)

STRIDE=01 now selects stride two, matching FPSCR_VEC_EXTRA's measured behavior;
STRIDE=00 remains one and 11 remains two. Reserved STRIDE=10 retains the previous
stride-two model (not newly established by the inspected hardware cases).
Vector configurations exceeding a bank's capacity at the selected stride now
execute one scalar iteration instead of wrapping repeatedly. FPSCR LEN/STRIDE
bits remain stored as written. The rule applies to vectorizable arithmetic and
copy/sign helpers in both precisions.

Evidence: arm11/vfp.md FPSCR_VEC_EXTRA, including its later full-state captures,
records single LEN8/stride2 and double LEN4/stride2 or LEN6 as scalar operations,
and single STRIDE=01 as stride2. These are architecturally UNPREDICTABLE cases;
the model deliberately follows this measured core rather than treating them as
normal wrapping vectors. Applying the same capacity rule across vectorizable
families is based on their common vector controls; captures cited here use FADD.

Regression tests reproduce those FADD cases plus normal single/double vector
lengths and stride-two cases on all emulated ARM11 cores. They check all 32
payload words, including untouched lanes and both halves of doubles, and exact
FPSCR readback. Inputs and expected sums are small exact integers. Remaining
vector bounce timing, FPINST iteration rewriting and overlap conformance are
not established by this matrix.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-vfp-vector-controls-build.log`). Only
this ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## Exact single-to-double VFP conversion (item 3, partial)

FCVTDS now widens normal IEEE payloads using integer bit construction, including
signed zero and infinities. NaNs with DN clear and denormals with FZ clear enter
deferred input-exception state. DN-enabled NaNs produce the double default NaN;
SNaNs set IOC or bounce when IOE is enabled. Flushed denormals produce positive
zero with IDC, or bounce without adding IDC when IDE is enabled. Source bits
are staged before writing, including aliased S0/D0 operands. Existing common
IXE entry and completed-CDP context handling remain in force.

Evidence: hardware FPSCR_DN_EXTRA cases 10/11/13 record default QNaN/SNaN results,
IOC for SNaN and DN=0 input bounce. The archived VFP input rules and DDI0360F
input-denormal handling supply the FZ/IDE behavior. Regression cases cover
normal endpoints, zeros, infinities, signed QNaNs/SNaNs and denormals across
DN/FZ/IOE/IDE combinations, aliasing and ARM conditions on every emulated ARM11.
They check result payload, FPEXC and cumulative flags without using host casts
to derive expected conversions. The narrowing FCVTSD path remains host-based
and still needs rounding and exception work.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-vfp-widen-build.log`). Only this ledger
changed after starting the build. `git diff --check` passed. No new physical
hardware run or native Windows/Linux validation was performed.

## Deterministic double-to-single VFP conversion (item 3, partial)

FCVTSD now rounds the integer significand to single precision using FPSCR's
rounding mode, independent of host casts. It implements ties-to-even, directed
rounding by sign, carry into the exponent, overflow infinity/max-finite selection
and OFC/IXC flags. Normal values below the single-normal range bounce with UFC
when FZ is clear, or flush to positive zero with UFC and no IXC when FZ is set
(UFE ignored). OFE uses the pessimistic exponent >=0x47D threshold. Zero and
infinity bypass those finite-operand ranges.

Input NaN/denormal behavior matches the widening path: DN=0/FZ=0 input bounce,
default NaN with SNaN IOC/IOE, and flushed denormal IDC/IDE. Aliased operands are
read before committing a result; exceptional paths preserve destination and
cumulative flags. Common precise IXE entry remains unchanged.

Evidence: DDI0360F Table 20-11 defines conversion bounce thresholds; sections
20.8/20.9 define overflow/underflow handling. The supplied models/vfp.h conversion
and threshold logic corroborate these rules, alongside the observed UFE-ignored
with-FZ behavior documented in arm11/vfp.md. These new boundary vectors are
independently specified bit patterns, not a full replay of captured FCVTSD data.
Tests cover all rounding modes, signed halfway cases, tiny-before-rounding,
minimum normal, conservative overflow boundary, overflow saturation, special
inputs and aliasing on every emulated ARM11. Broader arithmetic, vector exception
state and hardware replay coverage remain open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-vfp-narrow-build.log`). Only this
ledger changed after starting the build. `git diff --check` passed. No new
physical-hardware run or native Windows/Linux validation was performed.

## Hardware correction: FCVT denormal input exception causes (item 3, partial)

The archived hardware run `261015-221630`, build `16e254c844f6`, records
`FPEXC=C0000788` for denormal-input bounces in both FCVTDS and FCVTSD
(`canon/arm11/VFP_CVT-SYS.log`, outcomes 0/5 and 0/7 respectively). The previous
conversion implementation set INV alone (`C0000780`). Both conversions now set
INV and UFC when FZ is clear. NaN input bounces retain INV alone. Destination
registers and cumulative FPSCR flags remain unchanged on a bounce.

Regression expectations now match the recorded causes, with positive and negative
minimum/maximum subnormal inputs, flush controls, trap controls and aliased
operands on all four emulated ARM11 cores. This is targeted validation against
the recorded exception census, not a replay of the full hardware output hashes.

Validation: full macOS `nix build -L --keep-failed` exited 0, with session and
CLI scripting suites passing (`/tmp/3beans-vfp-cvt-input-flags-build.log`).
`git diff --check` passed. No new hardware run or Windows/Linux validation was
performed; broader VFP arithmetic and vector exception behavior remain open.

## ARM11 data-cache lockdown register (items 2/4/18, partial)

CP15 c9,c0,0 now retains four per-core data-cache way-lock bits and reads bits
31:4 as ones. Reset leaves all ways unlocked (`FFFFFFF0`); writing all ones
reads `FFFFFFFF`. Evidence: DDI0360F section 3.4.21 / Figure 3-35, and the
archived `510815-150040` CP15_WRITE hardware run summarized in
`3ds-instruction-test-firm/docs/observations/arm11/cp15.md`. The existing guest
CP15 privilege/decode checks apply to this register.

Tests execute MCR/MRC for all 16 way masks with upper bits both clear/set,
privileged/User modes and passed/failed conditions, and verify per-core
isolation and session reset. Cache allocation and coherence are still not
modeled: this implements the register interface only. In a future cache model,
all four L bits set must allocate as though way 0 were unlocked, while keeping
the written register value (DDI0360F 3.4.21).

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-dcache-lockdown-build.log`).
`git diff --check` passed. No new hardware run or Windows/Linux validation.

## Restartable VFP decrement-before transfers (items 1/3, partial)

FLDMDB/FSTMDB previously decremented the ARM base register before the first
memory access. An MMU translation/permission fault therefore exposed a changed
base to the abort handler, and a retry used the wrong address. Both now compute
the transfer address separately and commit base writeback only after all words
complete. Increment-after forms already defer writeback.

Evidence: DDI0360F 2.10.8 specifies the base-restored data-abort model for memory
access instructions; 19.3 requires interrupted VFP loads/stores to be restartable
from their initial transfer. The supplied alignment observations establish VFP
alignment aborts but do not establish cross-page partial payload behavior, so
this change does not assume multiword transfers are atomic.

Regression tests exercise single/double VFP multiple loads/stores in both IA/DB
writeback modes, translation/permission faults on the first or second page,
failed conditions, exception return state, unchanged base, and reissue after
repairing the mapping. Final register/memory payload and successful writeback
are verified on all four emulated ARM11 cores. Cross-page partial payload
semantics and external bus faults remain separate open work.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-vfp-abort-restart-build.log`).
`git diff --check` passed. No new hardware or Windows/Linux run was performed.

## ARM/Thumb block-transfer base restoration (items 1/3, partial)

The common data-abort handler now restores the saved base for ARM LDM/STM and
Thumb LDMIA/STMIA/PUSH/POP, including stack forms with LR/PC. The interpreter
previously restored only ARM single-transfer bases; several LDM paths wrote
back early, and Thumb stack operations updated SP before all accesses completed.
The saved base pointer is captured before execution so restoration targets the
interrupted register bank, before entry into Abort mode.

Evidence: DDI0360F 2.10.8 and the ARM946E-S manual both specify the base-restored
abort model. This preserves existing successful-transfer behavior and does not
roll back already completed memory stores or other loaded registers.

The new ARM11 matrix covers all four ARM addressing modes, loads/stores,
writeback on/off and User-register variants, plus all six Thumb block/stack
forms. It injects translation and permission faults on either page of a two-word
transfer, verifies DFSR/FAR and exception context, repairs the mapping and retries,
and checks successful payloads, writeback and POP-to-PC branching on all cores.
The implementation also applies to ARM9; this new cross-page MMU matrix tests
ARM11 only. ARM9 MPU-specific block-abort regression coverage remains open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-block-abort-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## ARM9 MPU block-transfer abort/retry coverage (item 1, partial)

The block-abort matrix now also executes on ARM9. Its code has a separate
executable MPU region; each word of the boundary-crossing transfer lies in a
separate 4 KiB data region. Each case removes the first/second data region or
denies its data permission, checks data-abort entry and restored base, repairs
the MPU configuration and retries. All ARM addressing modes, writeback controls,
User-register forms and Thumb LDM/STM/PUSH/POP variants share the final payload
and base assertions used by the ARM11 tests. ARM9 has no DFSR/FAR, so those
assertions remain ARM11-only. No MMU invalidation is used on ARM9.

This closes the ARM9 MPU-specific regression gap noted in the preceding entry;
it does not establish hardware-specific partial register/store behavior after a
multiword abort. The tests are based on the ARM946E-S base-restored abort model,
not a newly captured hardware run.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-arm9-block-abort-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## ARM11 exception-return events and local SEV (items 3/6, partial)

Executed data-processing instructions with S and Rd=PC, LDM with PC and `^`,
and RFE now broadcast an event after restoring status. Ordinary status writes,
exception entry, SRS and LDM User-register transfers without PC do not. The
shared SPSR-restoration helper leaves ARM9 event behavior unchanged. SEV now
also sets its own core's event register; previously it excluded the issuer.
The initial implementation consumed the event when waking a waiting peer.
The follow-up below corrects this: waking retains the event for the next WFE.

Evidence: the supplied `docs/observations/arm11/smp.md` D101-D103 observations,
including repeat hardware runs `261020-193204` and `261020-193830` (build
`ffafa5b`), establish both peer and local exception-return events, and negative
controls for condition failure, exception entry, MSR, SRS, CLREX and non-return
LDM. These are observed implementation-defined ARM11 wake-up events. Applying
the same behavior to New 3DS cores C/D is an extrapolation; those physical cores
were not tested in the supplied captures.

Regression coverage uses guest WFE instructions to drain and consume events,
then checks each core as issuer against waiting and nonwaiting peers. It covers
SEV, MOVS/ADDS/SUBS PC, LDM PC^, RFE with and without a mode change, and negative
controls. No private event state is exposed to the test. Event delivery and
one-time consumption are checked independently of host timing. PMU clock
stopping and full interrupt/timing fidelity remain open.

Validation: the initial test build exposed incorrect WFE/SEV probe encodings;
the tests were corrected to ARM11 hint encodings E320F002/E320F004. Full macOS
`nix build -L --keep-failed` then exited 0 with session and CLI scripting suites
passing (`/tmp/3beans-return-events-build-2.log`). `git diff --check` passed.
No new hardware or native Windows/Linux validation was performed.

## WFE masked IRQ and retained-event corrections (items 3/6, partial)

IRQ delivery now distinguishes WFI and WFE: an asserted IRQ can end WFI with
CPSR.I set, but WFE ends only if the IRQ is taken. An IRQ that remains masked
also no longer marks a sleeping extra ARM11 core as running in BOOTCNT. The
existing GIC priority filter remains before the scheduled delivery callback.

SEV and exception-return events now set the event register even when waking an
already-waiting core. The next WFE observes and clears that retained event; the
one after it sleeps. This corrects the consumption assumption in the previous
entry and its test. Evidence: `arm11/smp.md` D60, D86 and D97 observations record
an immediate second WFE after waking; D88 matched-peer measurements establish
that a CPSR-masked local IRQ does not end WFE. Later D97/D98 attribute apparent
peer-IRQ wakeups to exception returns, not pending interrupts.

The existing guest WFE/return-event matrix now requires retained events for both
waiting and nonwaiting peers. A separate delivery test checks masked/unmasked
IRQs during ARM11 WFI/WFE and ARM9 WFI, including exception context and extra-core
BOOTCNT state. This test calls the delivery callback directly; it does not claim
to validate all GIC priority/preemption behavior or arrival timing.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-wfe-wakeup-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Pending interrupts across disabled delivery gates (items 6/16, partial)

ARM11 hardware requests and SGIs now latch their pending bits (and SGI source
bits) independently of the global distributor and per-core interface enables.
Those enables gate scheduling, rather than discarding requests. Enabling either
gate rechecks existing pending requests. Evidence: DDI0360F 10.5.1 defines the
distributor enable as stopping interrupts sent to CPU interfaces; 10.6.1 states
that a disabled CPU interface makes no requests even when the distributor has
pending interrupts for that CPU.

The regression matrix covers a software interrupt, private interrupt and shared
interrupt, all four initial enable combinations and every emulated ARM11 core.
It verifies retained pending state, target isolation, exactly one scheduled
callback when both gates open, IRQ wake/vector entry, acknowledgement ID/source,
and pending-bit removal. It invokes each scheduled delivery directly and resets
the session before queued copies can run; this is not an interrupt-latency test.

GIC preemption, active-priority filtering, shared-interrupt ownership, edge/level
reassertion and cancellation/revalidation of an already-scheduled delivery remain
open. No complete interrupt-controller fidelity claim is made.

The new scheduling assertion also exposed reentrant IRQ delivery: exception
entry calls `setCpsr`, which checks pending interrupts while the current request
is still unacknowledged. Clearing `scheduled` before exception entry queued a
second callback for the same request. Delivery now holds that flag through
exception entry and clears it afterward (including the disabled-extra-core
return path). The regression asserts that entry itself queues no duplicate.

Validation: after the regression exposed and verified the reentrant-delivery
fix, full macOS `nix build -L --keep-failed` exited 0 with session and CLI
scripting suites passing (`/tmp/3beans-irq-delivery-gates-build-4.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Revalidate queued IRQ deliveries (items 6/16, partial)

IRQ callbacks now recheck current eligibility before changing CPU state: ARM9
IE/IF, or ARM11 distributor/interface gates and the currently highest enabled,
unmasked pending interrupt. Clearing or masking a request after scheduling but
before delivery no longer causes an obsolete exception or WFI wake. Rejected
callbacks clear their scheduled flag so later valid requests can be scheduled.
This enforces the delivery gates described in DDI0360F 10.5.1 and 10.6.1/2 at
the point of delivery, rather than only when queuing a callback.

New tests queue a request, clear pending or disable its individual enable,
distributor, CPU interface or priority mask, then invoke the delivery callback.
They check unchanged PC/CPSR, preserved sleep and extra-core BOOTCNT state, then
restore eligibility and verify exactly one new callback and successful IRQ entry.
ARM9 covers IE and IF; ARM11 covers all five cancellation paths on each core.
The prior WFI/WFE tests now create real pending requests before invoking delivery.
Callbacks are still explicitly invoked in these fixtures; they do not measure
scheduler latency or cover GIC preemption/active priorities.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-irq-cancel-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## GIC binary point and active priorities (items 6/16, partial)

Implemented the per-core binary-point register (0x17E00108, reset 3; writes
0-2 behave as 3) and running-priority register (0x17E00114, idle F0). Interrupt
acknowledgement captures the priority and source-qualified ID on a per-core
active stack. Delivery and acknowledgement require a higher priority group than
the current active IRQ, using the binary point; pending observation still shows
a waiting request. Active IDs are excluded from new selection until completion.
The initial EOI implementation completed only the matching top acknowledgement.
The hardware-driven follow-up below replaces this assumption with independent
priority dropping and ID/source deactivation.

Evidence: DDI0360F 10.6.3/Table 10-7 defines binary-point grouping and invalid
write behavior; 10.6.4-7 define acknowledge, EOI, running and highest-pending
registers. The running priority is captured at acknowledgement so changing the
distributor priority afterward does not rewrite the active context.

Tests cover all 15 deliverable priority levels against each other, all eight
binary-point writes on all cores, MMIO readback, nested completion, blocked
pending release, invalid EOI and reset. GIC shared-interrupt ownership,
edge/level reassertion, exact out-of-order EOI hardware behavior and broader
interrupt timing remain open; this is not a complete GIC conformance claim.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-gic-preemption-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## GIC 1-N/N-N software models and configuration (item 16, partial)

Implemented configuration MMIO at 0x17E01C00-0x17E01C3C. SGI model bits are
banked by sender, with fixed rising-edge bits; private timer/watchdog fields
read 28000000; implemented shared-ID fields retain masked writes and reserved
fields read zero. Shared configuration resets to zero (N-N, level).

Acknowledgement now follows the configured model: N-N removes the request only
from the acknowledging target; 1-N removes it from every target. For SGIs,
only the acknowledged sender's source bit is removed, preserving another
sender's same-ID request. Configuration target changes continue to affect future
assertions without relocating an already-pending instance.

Evidence: DDI0360F 10.3.1 and 10.5.8, plus hardware runs 261019-195252 and
261019-200226 (build 451418e), summarized in arm11/mpcore-periph.md, confirm
shared N-N versus 1-N acknowledgement behavior. The manual defines source-banked
SGI models and fixed private fields. New tests cover all emulated sender/target
pairs, both models, independent SGI sources, MMIO byte masks, readback and reset.

The edge/level configuration bit is retained but full peripheral line assertion
and level reassertion remain open. This does not model simultaneous acknowledgements
on the same hardware cycle, which the MPCore manual allows even under 1-N.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-gic-model-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Hardware EOI priority drop and per-source SGI active state (item 16, partial)

EOI now drops one running-priority level on every write, independently of the
named interrupt. Deactivation clears only the named active ID, and for SGIs
only that sender's active instance. SGI active readback is the OR of source
instances. Pending selection excludes already-active senders, rather than
excluding the whole SGI ID, so a different source can be acknowledged after a
mismatched EOI has dropped priority.

Evidence: arm11/mpcore-periph.md records D99/D100, runs 261019-195252/200226
and 261019-202201/202730 (D100 build a8cdebd). A wrong ID or wrong-source EOI
leaves the active instance but drops running priority; the captured two-source
SGI sequence demonstrates independent active sources and final cleanup.
This supersedes the prior conservative invalid-EOI behavior and its test.

New regression sequences reproduce wrong-ID/source EOI, subsequent valid EOI,
two independently active sources of one SGI, ORed active readback, and a repeated
pending request from the same active source. The priority-pair matrix continues
to verify well-formed nested returns. The tests run on all emulated ARM11 cores;
the supplied physical evidence is from an Old 3DS XL, not New 3DS cores C/D.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-gic-eoi-sources-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Shared GIC status readback (item 16, partial)

Pending and active distributor readback now ORs shared-interrupt state across
cores for IDs 32-127. IDs 0-31 retain per-core banked readback. Selection and
delivery still use per-target state, so a non-target CPU sees the shared status
without receiving the interrupt. Evidence: DDI0360F 10.5.4/5 explicitly define
shared readback as pending/active on at least one CPU, and private fields as
aliased per accessing CPU.

Tests cover every nonempty four-core target mask in all three shared-ID banks,
pending set/clear aliases, N-N acknowledgement with other targets still pending,
shared active visibility, pending clear while active, and EOI clearing the
combined active view. Private timer pending/active state is checked separately
for isolation. Existing tests that incorrectly treated shared distributor
readback as per-core were corrected to check CPU-interface pending/running state
when verifying targeting or interface aliases.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-gic-shared-readback-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Wait entry with an existing pending IRQ (item 6, partial)

Entering a CPU wait now rechecks pending interrupt eligibility. Previously, a
masked IRQ callback could run while the CPU was awake, leave its request pending
and clear the scheduled flag; a later WFI then slept without any new callback to
wake it. Wait entry now schedules that eligible request again. Delivery retains
the corrected distinction: a CPSR-masked request wakes WFI but not WFE.

Evidence: DDI0360F 11.5.2 specifies WFI wake on masked or unmasked interrupts;
the matched-peer hardware WFE observations establish the CPSR-masked WFE negative
case. Tests explicitly deliver an earlier masked callback, enter a subsequent
wait, check scheduling and wake behavior, and repeat with the source disabled or
pending cleared. Coverage includes ARM9 WFI and every ARM11's WFI/WFE.

Private-enable banking was investigated but not changed: the local MPCore TRM
and GBATEK text inspected here do not explicitly establish that register's
banking for this revision. A direct hardware probe or more specific reference
is needed before changing that behavior. This uncertainty does not block other
remaining controller or cache work.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-wfi-pending-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## Hardware PXI FIFO behavior (items 9/16, partial)

The send-FIFO interrupt now fires when the peer consumes a word from a full
16-word FIFO (16 to 15), gated by CNT bit 2. It no longer fires when enabling
bit 2 on an empty/nonfull FIFO or when draining a nonfull FIFO to empty.
Disabled receive reads now peek at the front queued word without popping it or
setting an error; empty disabled reads retain the last-received fallback.
Error acknowledgement now respects the original register write mask before
masking off non-enable fields.

Evidence: supplied docs/observations/pxi.md, D104 runs 261020-205237 and
261020-210009 (build 08c1cc8), records identical full-to-not-full interrupt and
disabled-peek results in both directions. It explicitly contradicts the older
GBATEK/3dbrew "send FIFO empty" interpretation. These interrupt outputs are
observed pulses, not held levels, so PXI remains on the pulse API.

Tests cover both CPU directions, full/empty transitions, enable changes,
overflow drop and error clearing, disabled repeated peeks, ordered drains,
underrun last-word repetition, receive-edge behavior and FFFF CNT readback
8505 with no interrupts on empty FIFOs. Flush's stale-slot readback remains a
deterministic approximation: the hardware notes label its exact value varying.
General GIC/peripheral level-line signaling remains open.

Validation: full macOS `nix build -L --keep-failed` exited 0 with session and
CLI scripting suites passing (`/tmp/3beans-pxi-fifo-hardware-build.log`).
`git diff --check` passed. No new hardware or native Windows/Linux run.

## HPPIR visibility under the CPU priority mask (item 16, partial)

HPPIR now retains distributor-selected pending requests even when the CPU
priority mask blocks acknowledgement/delivery. The priority-mask comparison is
performed in eligibleInterrupt instead of the pending-status read path.

Evidence: supplied arm11/mpcore-periph.md and run 261019-195252's MPCORE
capture record SGI 11 at priority 80: HPPIR 000B with both mask 80 and 90,
while IAR is 3FF at mask 80. DDI0360F 10.6.7 describes HPPIR as distributor
selection without acknowledgement side effects.

Regression coverage spans all four ARM11 cores, SGI (including remote source
ID), PPI and SPI requests, priorities 00-E0 and masks 00-F0. Repeated HPPIR
reads must not activate/consume requests; masked IAR must leave them pending;
opening the mask must allow acknowledgement. Priority F0 selection remains
outside this change. No new hardware or native Windows/Linux run.

Validation: full macOS `nix build -L --keep-failed` exited 0; session and
CLI scripting tests passed (`/tmp/3beans-gic-hppir-mask-build.log`).
`git diff --check` passed. Further goal work stopped when the user cleared it.

## PSC_IRQ_STAT register (item 16, partial)

Implemented read-only 0x10400034 with source-derived bits 26-31 for fill0,
fill1, PDC0, PDC1, PPF and P3D. Peripheral acknowledgements clear the summary;
GIC pending acknowledgement does not. PDC IRQ masks gate its summary, and
any latched P3D IRQ status bit contributes to bit31. Unknown low bits 0-1
remain zero. This reuses existing engine IRQ semantics and does not implement
physical level-line delivery or GPU timing changes.

Sources: supplied 3ds-instruction-test-firm/libraries/libn3ds gx.h declares
psc_irq_stat read-only and defines the six IRQ bits; gfx.c GX_processCommandList
acknowledges P3D and polls this register. The 3ds-firm-rs gx.rs driver polls
bit31 for completion. Online 3dbrew retrieval was unavailable (403; Firecrawl
DNS failure), so no additional hardware semantics are claimed.

Regression test exercises actual P3D command-list submission twice, independent
P3D banks, peripheral completion/acknowledgement, PDC masks, read-only writes,
byte/halfword lanes, cross-core reads, GIC independence, and session reset.

Validation: first build exposed a test-fixture size error (8-byte command list
rounded to zero by the existing size register); corrected to 16-byte padded
list. Full macOS `nix build -L --keep-failed` then exited 0 with session and CLI
scripting tests passing (`/tmp/3beans-psc-irq-stat-build-2.log`).
`git diff --check` passed. No new physical hardware or Windows/Linux run.

## CPU/DMA cache coherence diagnostics (items 4/18, partial)

Added opt-in emu:setCacheDiagnostics(boolean) and emu:getCacheIssues(). Shadow
32-byte RAM lines retain per-CPU valid/dirty/stale bits, keyed by backing
storage at guest line boundaries. Virtual aliases and physical bus views of
shared storage meet without relying on host allocation alignment. Guest CPU
data access tracking uses the debug execution path; instruction fetches,
inspection, TCM and MMIO are excluded. CPU reports retain the instruction PC
before pipeline advancement. NDMA/CDMA/XDMA data helpers feed physical accesses
without requiring a DMA trace listener.

Policy follows SCTLR.C, the highest matching ARM9 MPU region's C/B bits, and
ARM11 translation/TEX-remapping inner policy. ARM11 WT is noncacheable; ARM9
WT caches validity but does not become dirty. The PAR attribute decoder is
shared without changing its existing results.

Reports cover dirty-read, dirty-overwrite, stale-read, stale-write and dirty-
invalidate. Whole-cache and MVA clean/invalidate update the owner's shadow
state; clean never substitutes for invalidate, and barriers/I-cache/TLB
maintenance never substitute for data clean. A cached fill while a peer owns
dirty data remains stale even after that peer later cleans. Flat memory values
are retained. The choice is session-only; enable/reset starts a fresh history,
core replacement restores the choice with empty state, script reset disables it.
Report draining preserves line state. Overflow is explicit (65,536 queued
reports or 1,048,576 tracked lines), reset by toggling the mode.

Evidence: supplied arm11/mmu.md cache-alias observations: uncached aliases do
not snoop dirty L1 data, and external/uncached writes require invalidate for a
cached reader. arm11/cp15.md controls from runs 510826-053522 / 510826-054320
record c7,c10,1 clean, c7,c6,1 invalidate, c7,c14,1 both, and no data-line
maintenance effects for the undocumented tested aliases. The shadow mode is
instrumentation requested by item 4, not a new claim of measured cache timing.

Regression coverage executes CPU load/store and MCR on all five CPU identities,
uses real NDMA traffic as well as bus-helper accesses, checks dirty read and
stale reuse/recovery, clean vs invalidate, ownership isolation, virtual aliases,
neighboring/straddled lines, descriptor policy/cache-enable cases, ARM9 WT,
failed-condition maintenance, inspection exclusion, Lua event fields/draining,
PC attribution, boolean validation, default/disable behavior and report overflow.
Existing PAR, MMU/MPU, CPU, DMA and Lua suites remain passing.

Remaining: conservative allocation/residency (no eviction), set/way placement
and maintenance, SCU/SMP snooping (shareable ARM11 paths can over-report), GPU/
DSP and page-walk traffic, instruction-cache visibility and ordering. Thus
items 4/18 remain partial; this is a usable first instrumentation path, not
completion of all cache/coherence work.

Validation: initial full macOS build passed. Review corrected host alignment
and instruction PC attribution; a second full nix build -L --keep-failed exited
0 with session and CLI scripting suites passing
(/tmp/3beans-cache-diagnostics-build-2.log). git diff --check passed.
No new hardware or native Windows/Linux run.

## GPU traffic in cache diagnostics (items 4/18, partial)

GPU RAM traffic now uses the same diagnostic device bus as DMA, without
producing DMA trace callbacks. Labels distinguish command fetch (GPU-CMD),
fill engines (GPU-PSC), display/texture transfers (GPU-PPF), vertex/index,
texture and render-target accesses (GPU-P3D), and display reads (GPU-PDC).
Software and OpenGL memory read/write call sites are wired; existing tag
inspection and internal host-buffer copies are not treated as guest bus traffic.
This connects the existing device footprints to the hardware-supported
clean/invalidate hazard model described in the preceding section; it adds no
new claim about GPU bus timing.

Diagnostic mode now forces worker tasks onto the emulation thread while keeping
the chosen renderer. Core::setCacheDiagnostics drains and joins any existing
worker before changing the tracker, then restores effective threading when
observation is disabled. Saved Settings::threadedGpu is never overwritten.
The lower-level Cp15 mode setter is private to avoid bypassing this sequencing.
Initialized the GPU thread pointer to null; previously it had no initializer.

Regression coverage uses headless, desktop synchronous software, and desktop
threaded software execution. It starts a real worker before enabling, verifies
queued fill completion before the new history, then exercises dirty command
lists and clean recovery, both fill engines, display/texture copies and source
clean/destination invalidate recovery, an actual textured software triangle,
render-target stale reads, powered display scanout and source clean, Lua device
fields, disable/re-enable and script reset. Threading choice and RAM values are
checked before/after transitions.

Initial fixtures needed two transfer corrections (destination size register,
then the register's 8-pixel alignment) and a top-texel coordinate for the
raster test. Full macOS nix build -L --keep-failed then exited 0; session and
CLI scripting suites passed (/tmp/3beans-gpu-cache-diagnostics-build-3.log).
git diff --check passed. OpenGL paths compiled but were not runtime-tested
with a live GL context; no new hardware or native Windows/Linux run.

Limits: OpenGL traffic is observed at existing upload/readback times, including
deferred framebuffer writeback; host GPU caches are not shadow-modelled.
Scanout follows the existing frame/blanking approximation. DSP traffic,
SCU/SMP snooping, set/way maintenance and replacement remain open, along with
other outstanding goal items. Diagnostic scheduling is intentionally ordered
and can alter relative GPU timing.

Follow-up from code inspection: Core's member destruction order destroys
Memory before Gpu, while Gpu destruction drains its worker and destroys the
renderer. Extended RAM can therefore be freed before queued GPU accesses or
GL readback finish. This predates the diagnostic hooks and needs an explicit,
idempotent GPU shutdown before Memory teardown, with reset/lifetime tests.

## GPU teardown ordering and DSP/audio diagnostics (items 4/18, partial)

Resolved the GPU teardown follow-up above. Core now completes final GPU
synchronization in its destructor body, before deleting the DSP or allowing
member destruction to release RAM and scheduler state. Final renderer teardown
clears its pointers and synchronization returns immediately once it is gone,
so explicit final shutdown, Core teardown and the later Gpu destructor are
idempotent. Renderer/shader changes during ordinary synchronization retain their
existing recreation behavior.

Regression tests run synchronous and real-worker GPU fills into dynamically
allocated New 3DS extended FCRAM. A renderer cleanup probe reads the final fill
result and records whether another Core dependency (DSP) is still alive; a DSP
lifetime probe makes the old order fail deterministically without dereferencing
freed memory. Explicit shutdown twice, reset and stop each require exactly one
renderer destruction, both queued fills completed in order, and live
dependencies during renderer cleanup. This fixes a source-proven lifetime bug;
it does not establish that it caused the earlier Windows OpenGL reset report.

Extended the shared diagnostic bus to all current DSP/audio RAM access sites:
LLE data (DSP-DATA), Teak program fetch/read (DSP-CODE), LLE DMA/HPI (DSP-DMA),
HLE (DSP-HLE), and CSND sample fetch (CSND). No extra worker is introduced: these
paths execute on the emulation thread. They use existing physical mapping and
protocol behavior, without reclassifying them as NDMA/CDMA trace callbacks or
changing data values. DSP code reads observe CPU data-cache state, as GPU
command fetch does. ARM instruction fetch remains excluded.

Tests execute CPU-cached WRAM/FCRAM accesses and actual DSP data reads/writes,
NOP program fetch, DSP DMA AHB-to-data and data-to-AHB, HPI FIFO transfers on
both backends, PCM8/PCM16/ADPCM sample reads, clean/invalidate recovery, MMIO
exclusion, Lua report fields and disabled-mode behavior. HLE's complete audio
processing loop and live host playback were not separately validated. Existing
GPU, DMA, CPU and scripting tests passed alongside these regressions.

Evidence for the new lifetime fix is current Core member order, Memory's
extended-RAM destructor and Gpu's worker/readback cleanup. Diagnostic additions
apply the already documented hardware dirty/stale-line observations (supplied
arm11/mmu.md and arm11/cp15.md) to the existing DSP consumer paths; they do not
claim additional hardware timing or bus measurements.

Validation: full macOS nix build -L --keep-failed exited 0 on the first run;
session and CLI scripting suites passed
(/tmp/3beans-gpu-shutdown-dsp-cache-build.log). git diff --check passed.
No live OpenGL context, physical hardware, native Windows or Linux run.

Still open: SCU/SMP snooping, set/way cache maintenance and replacement,
instruction-cache visibility, ordering, bus faults and the other remaining
shortcomings. The broad goal is not complete.

## Shared IRQ line inputs and Pending+Active selection (item 16, partial)

Added explicit shared input levels, independent hardware-pending recipient
bitmaps and the existing pulse/software-pending state. GPU fill 0/1, PDC 0/1,
PPF and P3D now drive IDs 40-45 from their existing source flags. Source ack
lowers its line; PDC masks update it too. P3D's aggregate line stays high until
all latched banks have been acknowledged. PXI and private timer expiry remain
on their hardware-backed pulse path.

Read-only line registers 17E01D00-17E01D0C now expose these inputs; private bits
are zero. New hardware requests select current targets; pending recipients are
retained across target writes and disable/re-enable. Level sampling waits for
the prior request's recipients to finish and cannot generate a request while
any CPU has the ID Active. Edge transitions latch independently of source
removal; changing/enabling an already-high edge source does not synthesize a
new rising edge. Software pending is independent of physical source removal,
and pending-clear leaves active state intact. A queued delivery is revalidated
when a source disappears.

The raw D99 logs additionally showed HPPIR reporting Pending+Active requests
that IAR cannot yet acknowledge. Selection now has separate readback and
acknowledge paths: IAR excludes active instances before choosing a candidate,
then applies priority/preemption, so an active highest-priority HPPIR entry
cannot hide another eligible interrupt. This includes per-source SGI activity.
1-N SPI active state also blocks a sequential second core from acknowledging
the same active ID; simultaneous physical acknowledgements remain unmodelled.

Evidence: supplied arm11/mpcore-periph.md GIC_STATES D99 runs 261019-195252
and 261019-200226 (451418e), including raw canon/arm11/GIC_STATES-SYS.log.
The held-line captures use SPIs 33/35; the combined model exercises the same
controller transitions through generic test inputs and actual GPU flags.
Re-read primary DDI0360F chapter 10 at
https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2 .
Its enable/target invariants required replacing the initial live recomputation
approach with retained pending recipients. N-N held-level reassertion after
all recipients complete is the emulator's request-cycle policy; that combined
cross-core sequence was not independently captured on hardware in this pass.

Tests cover IDs37/69/113, every nonempty four-core target mask, edge/level and
N-N/1-N, global line readback and read-only writes, disabled assertions,
ack/EOI, disable/re-enable, target changes, software Pending+Active, edge during
Active, source removal, queued delivery cancellation and reset. SGI/PPI/SPI
Pending+Active readback is checked on each ARM11 with a distinct preempting
request hidden behind the active HPPIR head. Integration covers all six GPU
sources, peripheral ack versus EOI, PDC masks and multiple P3D banks. Updated
the existing PDC fixture to enable its distributor sources when asserting a
hardware-pending result.

Validation: initial controller/GPU tests and subsequent HPPIR selection build
passed. Retained-recipient refinement exposed an obsolete N-N re-enable test
expectation; the fixture now completes retained recipients first. Final full
macOS nix build -L --keep-failed exited 0; session and CLI scripting suites
passed (/tmp/3beans-gic-level-lines-build-4.log). git diff --check passed.
No new physical hardware or native Windows/Linux run.

Remaining: other peripheral level outputs and GPIO routing, unexplained high
hardware inputs33/35 (not synthesized), private-enable banking, distributor
clock/pulse-width timing and further GIC edge cases. Full goal remains active.

## GPIO register model and MCU interrupt routing (item 16, partial)

Replaced the MCU's direct IRQ113 pulse with an active-low GPIO3.9 input.
GPIO2/3 now have separate input levels, output latches, direction, edge and
interrupt-enable registers. External transitions on enabled input pins emit
the selected edge request: GPIO2 pins0/1 map to IRQ100/102, GPIO3 pins0-11 to
IRQ104-115. GPIO0 reports touch pen-up and fixed shell-open inputs. Fixed
outputs10147014/10147028 retain bit0 without implementing WiFi behavior.
Byte, halfword and word accesses preserve neighboring fields and reserved bits
are masked. Shared ARM9/ARM11 accesses use the common IO map.

MCU status and mask changes recompute its pin. Any unmasked event holds it low;
additional events coalesce without generating another falling edge. Reading
individual MCU status bytes clears only those events, and the last unmasked
acknowledgement releases the pin. Masking can release it and unmasking retained
status can produce a fresh edge. Peripheral status, GPIO configuration and
GIC pending/active state remain independent; EOI cannot acknowledge MCU flags.
GPIO detectors produce pulses rather than held GIC levels. Configuration
writes do not synthesize edges in this model. Direction/output readback and
input interrupt gating are explicit, without modelling electrical contention.

Evidence: GBATEK's GPIO register layout/polarity and IRQ mapping at
https://mgba-emu.github.io/gbatek/#3dsgpioregisters (full mirror downloaded to
/tmp/3beans-gbatek-gpio.html after Firecrawl DNS failure and 3dbrew/primary
GBATEK fetch failures). Supplied 3ds-instruction-test-firm libn3ds gpio.h,
gpio.c, mcu.c and interrupt.c independently agree on GPIO3.9 configuration,
MCU acknowledgement and edge-triggered GIC setup. GodMode9 commit
7cf777601f757472c7250c60bddd61ed1a0b639d arm11/source/hw/mcu.c mcuReset clears
MCU status and enables GPIO3.9; updated the existing cold-start fixture to
include that actual initialization step. No implicit always-enabled MCU IRQ
shortcut is retained. Published post-boot input snapshots seed unconnected
pins; the MCU idle pin is high to agree with empty initial event state.
Those snapshots do not establish hardware cold-reset values.

Tests cover every configurable GPIO pin under both directions, both edges and
both enable states; pin/IRQ mapping, unchanged-level suppression, output latch
isolation, register masks/access widths, fixed outputs and touch input. MCU
integration covers masking/unmasking, multiple event bytes, partial and final
acknowledgement, retained GIC requests after masking, EOI while low, enabling
while already low, actual I2C LCD-completion events, and reset isolation.

Initial full macOS nix build -L --keep-failed succeeded; session and CLI
scripting suites passed (/tmp/3beans-mcu-gpio-build.log), installed result
/nix/store/ipb9zf3i2ag9h7szznga73gadkvyra8k-3beans-unstable. Final source review
made MCU byte-mask shifts explicitly unsigned; final validation recorded below.

Remaining: hardware GPIO pulse/configuration timing and output contention,
GPIO0 IRQs, other board-device input changes, WiFi output effects, legacy RTC,
other peripheral level outputs, private-enable banking and unexplained GIC
inputs33/35. No physical hardware, native Windows/Linux or real payload boot
was run for this change. The broad goal is still active.

Final validation: macOS nix build -L --keep-failed exited 0 after the unsigned
mask cleanup; session and CLI scripting suites both passed
(/tmp/3beans-mcu-gpio-build-2.log). git diff --check passed. Documentation is
updated in scripting.md; the source/test result is unchanged by this ledger
entry.

## Codec pen-up flags, POWER input, and periodic PDC regression (items 21/22/16)

Added bit12 pen-up on all five X and five Y samples in the codec's 52-byte ADC
block. Coordinate variation now saturates at 0xFFF so a full-scale held touch
cannot overflow into the pen-up bit. Circle Pad samples remain independent.
Page103 register38 now retains software enable bit7 instead of returning the
pen state there. The synchronous-sample model leaves data-unavailable bit1
clear; only the documented enable bit is retained. Complete codec/ADC enable
sequencing, conversion timing and calibration are still outside this model.

Evidence: the supplied libn3ds codec.c CODEC_getRawAdcData and hid.c
rawCodec2Hid; the reporting project's platform::codec::touch reads exactly
this layout and status bit. GBATEK's page67/pageFB descriptions agree on the
control enable and 5X/5Y/8Y/8X FIFO layout. Its full previously downloaded
mirror remains at /tmp/3beans-gbatek-gpio.html. Firecrawl again failed DNS and
3dbrew's web fetch failed; no successful fresh 3dbrew scrape is claimed.

Added emu:pressPower()/releasePower() with one-shot MCU event0 after 27/125
seconds and event1 after 375/125 seconds, in master cycles independently of
ARM11 frequency. Repeated press calls do not restart the timer. Release and
script reset cancel future events without deleting already-latched MCU
status; core replacement clears the input and its tasks. POWER release has
no separate MCU event. The events go through the existing MCU mask and
GPIO3.9 edge route. Input alone never forces a power request. GBATEK's
MCU[10h-13h] table supplies the default debounce/held delays. MCU tick phase,
custom firmware delays, and forced shutdown after another prolonged hold
are not modelled.

Codec regressions use real SPI FIFO MMIO, including split command/data
transactions and odd-byte transfer boundaries, every touch sample's flag
and byte order, low/high coordinates, full-scale saturation, Circle Pad
isolation, independent enable readback, Lua presses/releases, host ownership
and reset. POWER regressions use real Lua calls and frame advancement through
the timers, GIC acknowledgement and MCU status reads: debounce/held thresholds,
repeat/idempotent calls, short taps, release cancellation, script/core reset,
latched-event preservation and event coalescing. CLI integration also calls
both new methods. The initial macOS Nix build passed both complete suites
(/tmp/3beans-touch-power-build.log).

A real payload probe then exposed a regression from the previous held-line
PDC change: the current FIRM stayed at ARM11 RECORD_COMPLETE in wait_vblank
after 120 frames (PC1FFE2BD4), while ARM9 had parked. Its vblank handlers, like
libn3ds, acknowledge at the GIC and do not rearm the PDC every frame. Re-reading
GBATEK's PDC_INTERRUPT_TYPE showed normal mode5 is periodic; only special modes
need explicit requests. A permanently latched IRQ line was therefore wrong.

PDC VBlank now ends automatically on a scheduled expiry and each new frame
produces a fresh IRQ area. The duration uses the programmed vertical IRQ range
at0x40 and total at0x24 within the existing fixed60Hz approximation; zeroed
timing defaults to one line of413. This is an approximation, not measured
cycle accuracy. PDC display-enable now gates its physical IRQ output as well.
The generic GIC held-level model is retained. New regressions exercise both
PDCs for five successive frames in edge and level mode without guest PDC ack,
and observe automatic line/summary expiry; the earlier GPU test now expects
another PDC frame to generate another edge. Special one-shot/HBlank/error
modes, precise phase/refresh programming and full SWAP request/busy semantics
remain open; previous entries describing PDC as indefinitely latched are
superseded by this correction.

Final code validation: full macOS nix build -L --keep-failed exited0, including
session and CLI suites (/tmp/3beans-touch-power-pdc-build.log), installed
/nix/store/zx8kvqkrqbyh1kqcf24z7i11nbygvrbw-3beans-unstable. git diff --check
passed. No new physical hardware or native Windows/Linux run.

Payload validation: immutable copy of the reporting project's current FIRM,
SHA256 cfef813a98dbe1ae4d83b6f7263d147a86cb6589898dbd52dfbb8726130f973c,
with its existing 1793172975-fc2097e2-gb SD fixture in --copy-on-write mode.
The custom probe only reads guest memory and drives input; it does not patch
guest state. Both CPUs parked and the browser listed at frame29. Scripted
touch at150,23 snapped the initial fraction to its grid, then lowered physical
luminance100 to99 on the next tap; touch300,23 raised it back to100. The first
probe assertion incorrectly assumed the initial snap must change the rounded
luminance; decoded guest coordinates and the configuration's rounding rule
explained that expectation. B closed settings and restored its value. POWER
then caused the guest to issue MCU power-off at frame111, with ARM9 already at
SHUT_DOWN(stage7). The probe exited0 and printed TOUCH-POWER-PAYLOAD-PASS.
Evidence: /tmp/3beans-touch-power-probe.lua,
/tmp/3beans-touch-power-payload-4.log, /tmp/3beans-touch-power-screen.png,
/tmp/3beans-touch-power-evidence.json and copied FIRM/manifest. Earlier probe
logs preserve the PDC failure and the corrected test expectation.

The report now includes items19-23; they are explicitly included in the
requirements table above. Legacy/capture, the ARM-state Slint text discrepancy
and the reported deep-stack host crash remain open. The full goal is active.

Additional GB integration exposed the next GPU issue. Adapted the project's
gb.lua in /tmp to return to the root through normal input (the fixture restores
its last directory) and use the current v14 UI GPU-frame counter. The saved
expectation's CRC was stale: compiled the current pure crates/gb host source
directly with rustc and ran the fixture and CGB boot ROM independently, using
the same algorithm as xtask::predict_gb. That yielded CRC33382530 after208
host frames. The FIRM reported CRC33382530 after198 frames; the frame-count
difference was not investigated and is not treated as hardware timing proof.

The adapted script passed its source-picture CRC and counter assertions:
198/198 frames used the GPU, reaching200 after the final two frames. This
confirms PSC_IRQ_STAT now lets this payload complete its GPU-present command
path instead of taking the CPU fallback. It does NOT establish correct final
rendering: visual inspection of /tmp/3beans-gb-present-screen.png found the
top-screen picture black apart from diagnostic text, with the diagnostic page
on the bottom. The shader/render-target/transfer output must be investigated
next; a counter success marker alone is insufficient. No claim that GPU
presentation is finished is made.

Evidence: /tmp/3beans-gb-present-payload-4.log,
/tmp/3beans-gb-present-expect.lua, /tmp/3beans-gb-present-probe.lua,
/tmp/3beans-gb-present-check.lua, /tmp/3beans-gb-host-prediction.rs,
/tmp/3beans-gb-host-prediction.log and /tmp/3beans-gb-host-frame.bin.
The settings screenshot from the touch test shows full hint text wrapping and
complete multiword row labels in this build, but the specific old Slint ARM
reproducer has not been compared and item20 remains unproven.

The SD fixture SHA256 remained
05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238
after every probe. The copy-on-write overlay protected its original bytes;
the external project, scripts and manifest were not edited. The evidence JSON
also records the tested binary SHA256/store path. git diff --check passed.

## GPU transfer completion and payload diagnosis (item16, partial)

Traced the black GB picture through captured source, tiled texture, render
buffer and both display buffers. The source CRC was33382530 and the render
buffer had22120 nonzero bytes: the PICA path was producing data. The final
transfer requested RGB8 input and RGB565 output, which startCopy rejected,
but writeCopyCnt still scheduled a successful completion. This incorrectly
prevented the payload's bounded wait from falling back to its CPU present.

GBATEK's GPU copy-engine section explicitly restricts format combinations:
32-bit input can produce any output; 24-bit input requires24-bit output;
16-bit input requires16-bit output. Other combinations hang. The emulator
now sets busy on submission, leaves incompatible display conversions busy
without RAM writes or a new completion/IRQ, and clears busy on valid
completion. Raw texture copies bypass pixel-format validation. New starts
replace the scheduled completion, so an older timer cannot falsely finish
a later invalid submission. Existing latched IRQ acknowledgement remains
independent. Exact overlapping-start/abort and partial-write hardware behavior
remain unvalidated; this is not a cycle-accurate engine model.

Also fixed a real worker-state bug: getDispSrcOfs/getDispDstOfs previously
read live gpuCopy.flags instead of the queued copy's captured flags. Both now
take the snapshot explicitly. Completion drains queued work before asserting
its flag, ensuring a guest cannot observe success before worker RAM writes.
This may stall the emulation thread on host work; its delay is approximate.

Regression coverage exercises every8x8 format-code pair on synchronous and
real-worker paths, including RGBA4 aliases4-7: busy/completion flags, source
line and PSC summary, converted red pixels, untouched destination/sentinels
for incompatible pairs, raw-copy bypass and reset. A deterministic worker
gate lets the CPU overwrite flags between two queued linear/tiled copies;
every resulting pixel is compared with an independent Morton mapping and
round-trip source. The gate also proves completion waits for worker writes.
A separate case rejects stale completion from a preceding submission.

The payload has an additional independent packing bug, not an emulator
decoder bug. Its platform::gfx::pica::pack_f24x4 puts Z's high byte at bits24-31
of the first word and W at bits0-23. The actual96-bit vector is X,Y,Z,W in
consecutive24-bit fields, sent HIGH,MID,LOW. GBATEK agrees with the pinned
citro3d implementation:
https://github.com/devkitPro/citro3d/blob/9f21cf7b380ce6f9e01a0420f19f0763e5443ca7/source/immediate.c
3dbrew again returned403; the saved full GBATEK mirror supplies its register
description. For the reporting project's packer, the correct three words are:

```rust
[(w << 8) | (z >> 16), (z << 16) | (y >> 8), (y << 24) | x]
```

For Z=W=1 this gives HIGH=3F00003F rather than3F3F0000. The existing emulator
decodes the documented layout and was deliberately not changed to accept
the malformed stream. Its current GB setup additionally uses a24-bit RGB8
render target and a16-bit scanout transfer. A firmware fix can use a GB-local
RGB565 render target (PICA color-buffer format00030000), with matching PPF
RGB565 input/output, or keep RGB8 through scanout. These are different PICA
and PPF format encodings. Citro3d framebuffer.c at the same pinned revision
corroborates the format+pixel-size packing. The shared GBA lists need not be
altered. The external firmware source was not edited by this pass.

Validation: initial macOS nix build passed; adding the worker-completion
guarantee and its regression was followed by another full nix build -L
--keep-failed, exit0. Session and CLI suites passed
(/tmp/3beans-gpu-transfer-hangs-build-2.log), installed
/nix/store/rzph626390iz6gbbxvf99nkjpispnf2p-3beans-unstable.

Re-ran the immutable cfef813a FIRM with its existing SD fixture and
--copy-on-write. The guest now takes its timeout fallback after one GPU
attempt: at the final capture,199 game frames,1 GPU frame. Source CRC33382530
matches the independent host run. Captured live RGB565 scanout and compared
all51840 game-picture pixels against the source frame using the firmware's
1.5x scaling rule: zero mismatches. Visual inspection shows the complete
dmg-acid2 picture, replacing the previous black area. This proves correct
fallback presentation, not successful GPU rendering of the invalid original
command/transfer sequence. Direct GPU output still needs valid firmware
inputs and separate validation.

Artifacts: /tmp/3beans-gpu-buffers.lua and .log, captured
/tmp/3beans-gpu-{source,texture,render,fb0,fb1,lists}.bin,
/tmp/3beans-gpu-fallback-check.lua, /tmp/3beans-gpu-fallback-final.log,
/tmp/3beans-gpu-fallback-{source,scanout}.bin,
/tmp/3beans-gpu-fallback-screen.png and /tmp/3beans-gpu-transfer-evidence.json.
The SD SHA256 remains05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238.
No physical hardware, native Windows/Linux or live OpenGL run. Documentation
updated in scripting.md; git diff --check passed. The full goal remains active.

## Legacy register state and explicit capture test source (item19, partial)

Added ARM9 mode, vector-overlay, save type/mapping-control and timing register
state, ARM11 mode mirror/enable, sleep IRQ-enable and HID/GPIO override state,
and both capture blocks' control/status, IRQ, dimension, alpha, prefetch, dither
and scaler-coefficient registers. Masks are preserved and halfword SIZE stores
replicate into both halves. The report's original item19 addresses are offset
by one FIFO window: top control is10111000 and output FIFO is10311000, as the
reporting project's current lgycap.rs now specifies, not10311000/10511000.

emu:queueCaptureFrame(screen, bytes) supplies one already-converted capture
output frame to either screen. Its exact byte count is checked against SIZE
and CNT format, height must be divisible by8, and at most one frame per screen
is retained. No pixels are invented when no source is supplied. Enabled capture
exposes eight lines at a time, with first/next block status and line number,
DMA requests13/14 and IRQ76/77. A fully drained DMALDP acknowledgement retires
the request and schedules the next block one master cycle later. The final
request terminates a DMA LPFE loop; final FIFO draining latches end status.
IRQ masks, W1C status, mode/boot enable, CNT DMA gating, stop/flush, script reset
and core replacement have explicit state. CPU FIFO loads take an external data
abort, retaining a translated virtual FAR, without consuming output. CDMA FIFO
data accesses remain visible in the existing DMA callback.

CDMA now samples peripheral single/burst and last-request flags at WFP wakeup.
Forced single/burst waits clear request_last; burst waits reject single-only
readiness. LPFE terminates on the channel's captured last flag. DMAEND/KILL
clear channel-local flags. Existing peripherals retain their prior burst-level
readiness by default. Request FIFO depth, competing consumers, generic flush
acknowledgement timing and other peripheral protocols are still approximated.

Evidence: GBATEK's ARM7/config11 and LGYFB sections in the previously downloaded
/tmp/3beans-gbatek-gpio.html; 3dbrew IO's shared-register/base-address table;
ARM DMA-330 TRM DDI0424B/C section2.6 (peripheral length management) and
instruction descriptions:
https://documentation-service.arm.com/static/5e8e2474fd977155116a5660
https://documentation-service.arm.com/static/5e8e2525fd977155116a5901
The external firmware's platform/src/lgycap.rs and dma330.rs supply an
independent44-byte libn3ds-style capture microprogram. The instruction-test
project's instruction reference material remains relevant to CPU fault
transport, but contains no capture hardware results; none are invented here.
Firecrawl failed DNS again; web search supplied indexed3dbrew IO and ARM
primary documents. Direct3dbrew fetches still returned403. No new console run.

Regressions cover masks, shared state, partial stores, every output byte in
all four formats on both blocks through both CDMA engines, block line/status,
IRQ assertion/W1C, final-request completion and destination guards. They test
single/burst/last semantics on all three DMA engines and CPU external aborts
through an MMU alias on all four ARM11 cores, including FAR, saved status/LR
and destination preservation. Lua tests cover frame injection, invalid screen,
type/length, pending-frame rejection and reset cleanup. A native240x160
128-byte-burst program, adapted only for native width and contiguous output,
transfers two distinct76800-byte frames via real scheduler events, compares
every byte and verifies frame interrupt and rearm.

This implements a source for testing the capture-to-DMA and downstream firmware
conversion path. It does not implement an ARM7/GBA/DS core, FCRAM handoff, save
mapping or RTC, LCD timing, capture scaling/dithering/alpha/rotation/swizzling,
restricted scaler-tap faults or actual overrun/FIFO capacity. Injected bytes
explicitly enter after capture conversion. Those requirements and the wider
shortcomings goal remain open.

Validation (2026-10-28): full macOS nix build path:. -L --keep-failed exited0;
session and CLI scripting suites passed, including the native two-frame and
MMU-alias abort regressions (/tmp/3beans-legacy-capture-build-3.log). Installed
/nix/store/cp984i9y3k75srqjvm8jz7cz65zqrz84-3beans-unstable. Earlier test runs
exposed the helper's missing manager-to-channel update; the corrected helper
executes the dispatched channel before checking its wait state. CDMA1 tests
also explicitly select the required New-3DS clock mode. No production change
was needed to DMA launch scheduling for that test setup. Documentation-only
ledger updates followed the successful build. git diff --check passed.
No physical hardware, real GBA payload execution, native Windows/Linux or
live OpenGL validation is claimed. The complete goal remains active.

Tested executable SHA256:
a81d593994848126893cbd2d156249e014f7eac9bef8344b9ae47232d1fda9a9.
The explicit path flake includes the new untracked source files, but supplies no
Git metadata: this artifact's --version correctly uses the unknown fallback
(and its path-flake lastModified epoch), rather than identifying this dirty
worktree as a clean revision. Source baseline is
f7de0243918443a34b351e3aebed92e8bf4538c7 with the current worktree changes;
use the executable hash for this particular validation artifact.

## Documented physical CPU bus faults and null-page trap (items1/2/18, partial)

Added a CPU bus-check layer after MPU/MMU and alignment checks, separate from
raw physical debugger/device access. It implements the documented MPCore
reserved hole17E00B00-17E00FFF, GPU holes10400800-10400BFF/10402000-10403FFF
and read failures on write-only mirrors10404000-1041FFFF, unmapped DSP WRAM
slots, gated extended FCRAM/QTM/ARM9 RAM, and L2C availability/data-read widths.
Capture FIFO CPU-read faults now share this layer and retain the decoded domain
when reached through an MMU mapping. ARM9 TCM hits bypass the external bus after
MPU checking. These are specific documented decode failures; a missing emulator
pointer alone still does not cause a new exception at every unknown address.

CFG11_NULLPAGE_CNT now has its documented10000 reset state, bit0 data trap and
bit16 access latch with write-zero acknowledgement and partial-byte writes.
ARM11 data accesses select the trap by physical address; instruction fetches
and the boot-ROM mirrors are exempt. Alignment/permission failures precede the
bus and do not set its flag. Logical debugger access follows CPU bus checks,
including the flag's side effect, but does not inject a guest exception or
write fault registers. Raw physical inspection bypasses CPU bus checking.

Synchronous external data faults report status8, current domain and WnR, with
the modified virtual FAR. Prefetch faults are deferred/discarded using the
existing pipeline transport and preserve data-fault registers. First/second-
level descriptor bus-read failures report12/14 rather than masquerading as
invalid-descriptor translation faults; second-level data failures include the
first-level domain. CP15 translation queries expose these walk statuses in PAR
without recording a guest exception. Failed writes no longer increment the
physical memory write tag. The reserved MPCore decode is documented DECERR;
other physical response qualifiers and real imprecise/posting behavior are not
established by these synthetic tests and remain outside the synchronous model.

Implemented GPU external/copy256-byte aliases and write-only14-bit mirrors so
valid writes to them reach the canonical register. Unknown-register diagnostics
retain the original access address. GPU holes within write aliases still abort
on the CPU path. This does not add GPU register functionality at previously
unmodeled canonical offsets.

Evidence: GBATEK's CONFIG11, New-3DS mode/extended-memory, GPU memory-map,
L2C and MPCore private-region sections in /tmp/3beans-gbatek-gpio.html;
3dbrew CONFIG11 (null trap/reset and shared-memory register definitions);
ARM11 MPCore TRM DDI0360F sections3.4.14-16,5.10 and table9-1:
https://www.3dbrew.org/wiki/CONFIG11_Registers
https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2
Firecrawl again failed DNS; web search supplied indexed primary3dbrew content
and the official ARM PDF. The instruction-test project's documented alignment
and fault-context rules remain relevant to access ordering, but it supplies no
new bare-metal bus-error measurements for these decodes. No console test was
performed, and synthetic expectations are not described as silicon captures.

The guest matrix covers ARM/Thumb byte/halfword/word loads/stores, physical and
virtual aliases, all four ARM11 cores and applicable ARM9 regions, domain/WnR,
base-writeback/result preservation and unchanged memory tags. It exercises
physical prefetch failures, a branch discarding a speculative bus fault,
first/second-level instruction and data walk failures, PAR and fault-register
isolation, null-page instruction/mirror exemptions, physical selection through
MMU aliases, permission priority, flag acknowledgement and debugger separation.
A real guest data-abort handler retries a DSP load successfully after its bank
is mapped. GPU alias tests verify full-word and byte-lane state across every
write-mirror window. Positive memory-gate/TCM cases are included in the final
validation run below.

Initial full macOS nix build path:. -L --keep-failed passed session and CLI
suites (/tmp/3beans-physical-bus-build.log). The expanded instruction-walk and
null-alias/permission suite also passed the full build and both suites
(/tmp/3beans-physical-bus-build-2.log). Production source is identical between
these two builds; the second adds test coverage.

Payload validation: the immutable cfef813a FIRM and existing GB SD fixture,
copy-on-write, booted both CPUs and the browser at frame29; scripted touch
lowered/raised luminance and POWER completed guest shutdown at frame111, with
ARM9 already at SHUT_DOWN. The probe exited0 with TOUCH-POWER-PAYLOAD-PASS.
The SD fixture remains SHA256
05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238.
This checks that the new physical checks do not break that payload's existing
path; it does not prove the old deep-stack reproducer or Slint discrepancy
resolved. Evidence: /tmp/3beans-physical-bus-{probe.lua,payload.log,screen.png,
evidence.json}; the JSON pins the tested executable and source image hashes.

Remaining: generic physical bus decoding (including the report's F0000000
probe), other peripheral decode/error responses, SLVERR qualification, posted
write/imprecise timing, full multi-access partial effects and the other open
report items. The full goal remains active.

Final validation (2026-10-28): nix build path:. -L --keep-failed exited0 after
adding positive gate/TCM tests; session and CLI suites both passed
(/tmp/3beans-physical-bus-build-3.log). The suite verifies enabling extended
FCRAM/QTM/ARM9 RAM restores accesses, L2C narrow loads still fault when enabled,
ARM9's aligned beat below the extended-RAM boundary remains valid, and a DTCM
overlay bypasses the disabled external region without modifying its backing RAM.
Installed /nix/store/pzml0664hnm8z1q1fva6qbvbhij10zh5-3beans-unstable.
Its executable SHA256 is identical to the payload-tested initial build:
b8f6249613b00c1e6ca5c87479fed138a4f54c22cf81ea849afb25079b04abd3.
Path-flake provenance still uses the documented unknown-metadata fallback;
the executable hash identifies this validation artifact. Only documentation
changed after the final build. git diff --check passed. The full goal remains
active, with the explicit gaps above.

## Slint ARM text-measurement root cause and regression (item20 resolved)

Replayed the saved D116-tagged ARM image from the reporting project's
out/repro/3ds-firm-rs.firm, SHA256
895e6eb0479c0b9b5e4b56838a858b9dd4c40f17679525c698c61ac87ef019de.
Its manifest identifies3ed4c20099f506648dac85acb988029c90b7759d-dirty;
this is an immutable artifact comparison, not a claim to have reconstructed
that dirty source tree. The saved ELF has1924 ARM mapping symbols and zero
Thumb mapping symbols. The baseline executable is exactly the report's
43afa5ca837e15ed5bfebab1569698782b856c68b8c32512da28cbe2da345f8a,
/nix/store/zg5s74sdnrjqhy7pxxhbiyg3adhd35c7-3beans-unstable/bin/3beans.
The current executable is the b8f62496 build pinned above. Both boot both CPUs
to PARKED with status0 on the same FIRM. Separate APFS-cloned SD/NAND fixtures
and configuration directories under /tmp protect all original assets; current
runs additionally use --copy-on-write. No FIRM bytes or external source files
were changed.

Two actual UI paths reproduce the reported problem. Opening settings on the
baseline cuts the help sentence after "bright" on one line; current rendering
wraps it and includes "brightest this console allows. Changes at once.".
Opening the fixtures directory reproduces the original right-aligned/no-wrap
case: baseline shows "2" in all seven size columns, current shows "2 B".
Their pixel differences are confined to the affected text:1609 pixels in the
settings help region and651 in the right-aligned size columns.

The cause is missing QADD16, already fixed by the packed-arithmetic work at the
start of this ledger. D116's Slint line-fragment/width path contains five sites:
1FFCE2C8,1FFCE8C0,1FFCE8E0,1FFCE8EC,1FFD0368. Its add_fragment uses three
dependent QADD16 operations to combine signed16-bit glyph advances and pending
whitespace. Missing additions leave incorrect measured line widths and cause
the observed alignment/clipping/wrapping errors. The original emulator's
--trap-unhandled-instructions ARM11 run stops with an undefined guest fault,
consistent with its documented missing ARMv6 instructions.

Causal controls isolate this instruction from all other CPU/VFP changes:

| Run | Settings image | Right-aligned sizes image |
| --- | --- | --- |
| Original executable, normal execution | Clipped | Unit missing |
| Current executable, normal execution | Correct | Correct |
| Original executable, Lua breakpoints implementing only the five QADD16 sites | Pixel-identical to current:0 differences | Pixel-identical to current:0 differences |
| Current executable, Lua breakpoints skipping only the five QADD16 sites | Pixel-identical to original:0 differences | Pixel-identical to original:0 differences |

The settings controls executed929 such sites each; the directory controls911.
These are explicit diagnostic register/PC interventions for isolation; the
normal current runs have no instruction hooks or guest-memory patches. The
instruction state and FIRM bytes stay unchanged. This explains the report's
ARM-state dependency and establishes the fix for its wrapping and right-aligned
ordinary-space symptoms. No new physical-console or original scratch-Thumb
build rerun is claimed; the report supplies those observations.

Permanent regression: testSlintWidthAccumulation runs a hand-written15-opcode
ARM reduction of the width/whitespace dependency pattern. Independent constant
cases cover first/subsequent words, whitespace-only fragments, signed advances,
positive/negative and two-stage saturation, aliased instruction operands,
comparison/Q/GE preservation, guarded output and unchanged inputs/saved stack
state. It runs13 cases under3 flag presets on each of4 ARM11 cores. Source is
tests/fixtures/slint_width.s; Clang targeting mpcore assembled it independently,
and its .text bytes were checked against the embedded C++ probe. Regular tests
need no cross-assembler or Slint runtime. This is original reduced test code,
not a copied Slint implementation or hardware capture.

Instruction semantics are grounded in the external instruction-test project's
m_qadd16 reference (source/insn_int.c), its DDI0100I A4.1.47/A2.11 citations,
and the official Arm instruction guide's QADD16 flags/operation description:
https://documentation-service.arm.com/static/6245c734b059dc5ff9a8bdab
GBATEK's ARMv6/ARM11-MPCore architecture notes corroborate the processor target.
Slint1.18.1 textlayout/linebreaker.rs and the saved ELF disassembly identify the
actual caller; they are diagnostic evidence, not the arithmetic oracle.
Firecrawl's attempted ARM11 scrape failed DNS again; official Arm documentation
was located through web search. No successful new3dbrew scrape is claimed.

Artifacts are in /tmp/3beans-slint-replay: immutable FIRM/manifest/ELF/map,
all.asm, linebreaker.asm, symbols.txt, reduced probe object, scripts/logs and
screenshots. evidence.json records all hashes, ARM/Thumb mapping counts,
instruction sites and six pixel comparisons. Native scenes are baseline and
current settings.png and baseline-right/current-right files.png; controls are
baseline/qadd-settings.png, current/skip-settings.png, qadd-right/files.png and
skip-right/files.png. These native/control captures were visually inspected and
compared over every pixel; the known initial root/browser images have no size
strings and were not used to claim this regression resolved.

Validation (2026-10-28): full nix build path:. -L --keep-failed exited0;
session and CLI scripting suites passed (/tmp/3beans-slint-width-build.log).
Installed /nix/store/rvf547x11h2qck218jw6dnzcv74bhg02-3beans-unstable.
The app executable remains byte-identical to the native/control replay binary,
SHA256 b8f6249613b00c1e6ca5c87479fed138a4f54c22cf81ea849afb25079b04abd3.
Only tests/fixtures and documentation changed in this pass; no additional CPU
implementation change was needed. The fixture's assembly/embedded-byte check
and git diff --check passed. The complete goal remains active for the other
open report items.

## ARM11 exclusive monitor ranges and CPU writes

The previous implementation used a virtual address and saved memory value for
LDREX/STREX. This disagreed with the external instruction project's documented
MPCore results: an ordinary same-CPU STR retains the local tag even if the bytes
change, and a tagged word/doubleword permits covered smaller stores. A value
comparison also missed another CPU writing identical bytes or changing and
restoring them (ABA), and failed STREX attempts retained the old reservation.

Replaced that comparison with a physical address and tagged byte count. A
nonfaulting STREX attempt consumes the local reservation; it succeeds when the
store is fully covered. CLREX and CPU initialization clear it. Successful loads
commit the tag after the complete transfer, preserving the earlier precise
LDREXD failure behavior. Translation and write permission are still checked for
STREX with an open monitor. A failing tag performs no target access. Successful
STREX writes directly without a hidden read; its status destination changes only
after the write completes. STREXD captures both source words before writing.

CPU data writes through CP15 invalidate overlapping peer ARM11 tags by physical
address, regardless of data equality; ordinary stores leave their own CPU's tag
intact. This covers different virtual aliases and overlapping access sizes.
Raw Memory writes, including physical debugger access, remain outside this
monitor path; virtual writes through CP15 participate.
Explicit D-cache invalidation also clears the local monitor, independent of the
optional shadow-cache diagnostics. MVA operations translate aliases and compare
the tagged 32-byte cache line; whole-cache invalidation clears any local tag.
Cleaning alone, a different cache line, I-cache operations and barriers preserve
the tag. This follows the cache-line invalidation transition in Figure8-1.

Evidence: the external project's docs/REFERENCES.md silicon-quirk rows,
source/insn_ctrl.c EXCL_MONITOR and source/insn_probe.c EXCL_PROBES; ARM DDI0100I
A2.9.4 (physical ranges and covered-store predicate) and STREX pseudocode
(ClearExclusiveLocal after a condition-passing attempt); the
[ARM11 MPCore TRM](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
8.3.1/Figure8-1 (ordinary STR self-loop and failed uncovered stores). The TRM's
8.3 distinction between coherent internal monitors and noncacheable external
monitors bounds this change. GBATEK's exclusive instruction table corroborates
encodings, but its explicitly uncertain exclusive explanation is not used as the
monitor oracle. No new physical-console execution is claimed.

`testExclusiveMonitors` checks 20 independent golden range/status cases on all
four ARM11 cores with two NZCV/Q/GE presets, memory guards, repeat attempts after
both success and failure, all ordinary-store widths, CLREX, replacement loads,
condition-failed STREX and ordinary LDR. It checks MMU aliases, FCSE aliases and
same-VA remapping to identical bytes at a different PA. For all 12 ordered ARM11
CPU pairs, shared WBWA aliases exercise nine peer-store size/offset cases with
same-value and ABA writes, overlapping exclusive stores and disjoint stores.
Lua data watchpoints verify that all four STREX widths emit only writes on
success and no target accesses on failure. Existing alignment, translation,
permission and precise LDREXD abort tests remain enabled.
Eighteen explicit maintenance cases run on all four CPUs with diagnostics both
off and on, including alias translation, same-line bytes outside the tagged
word, next-line controls, clean-only and I-cache/barrier controls.

Remaining limits: this is still a flat CPU monitor model. Peer invalidation is
not qualified by SCU state or memory attributes; cache replacement and broadcast
maintenance are not modeled. ARM9, DMA, and other external
transactions do not implement an external exclusive monitor. Exception/context
switch clearing still depends on guest/kernel CLREX or dummy STREX operations;
no implicit SVC clearing was added. Those gaps keep report items3/4/18 open.

Validation (2026-10-28): both the initial monitor build and final cache-integrated
`nix build path:. -L --keep-failed` completed with exit0. Full session and CLI
scripting suites passed; final check phase78s. Logs:
/tmp/3beans-exclusive-build.log and /tmp/3beans-exclusive-cache-build.log.
The final executable is
/nix/store/wdnc4w5jcb3igc6d4p0qzrxsj3zivrsi-3beans-unstable/bin/3beans,
SHA256 9edd8feba16043df39872533c4012a354211720745566fd14785ded4d9a837f1.
Thirteen embedded opcode constants were independently checked against Clang's
mpcore assembler (/tmp/3beans-exclusive-opcodes.s and .o).

The saved D116 FIRM was replayed with both the initial and final executables,
using isolated configuration/output directories and --copy-on-write. Both CPUs
reach PARKED with status0. The final settings help/wrapping image and the
200-entry directory's right-aligned size image each have zero differing pixels
against the prior corrected build. Final artifacts, logs and hashes:
/tmp/3beans-slint-replay/exclusive-cache/evidence.json,
/tmp/3beans-slint-replay/exclusive-cache and exclusive-cache-right.
`git diff --check` passed. The overall shortcomings goal remains active.

## Host crash diagnosis and guest stack guards (item 23)

The four original macOS crash reports from 2026-10-24 at 15:01:19, 15:02:07,
15:02:38 and 15:04:26 all terminate in DspLle::readPdata(), reached through
Memory::ioRead<uint32_t>, Cp15::read<uint32_t> and the interpreter. All report
SIGSEGV at host address zero. Their Mach-O UUID, 00E08821-4FB3-363B-B1E3-CBBA58D4E1EE,
matches the report's exact baseline executable (SHA256 43afa5ca...345f8a).
This supplies direct evidence for the host failure, beyond the report's initial
hypothesis that it was an unchecked MMU/exception path.

Both LLE and HLE called front()/pop() on an empty std::queue. Repeated invalid
reads corrupt its deque bookkeeping and eventually dereference an absent block.
A reduced guest ARM loop doing 1024 LDRs from DSP_PDATA reproduces exit -11 on
that baseline. No Slint, filesystem or large guest stack is needed for this
reduction. The same probe completes under ASan/UBSan after the fix.

Both DSP backends now check emptiness before consuming a slot. An empty read
returns zero without changing status, configuration, address or FIFO state.
This is an explicit deterministic fallback, not a hardware empty-read value.
3dbrew's DSP_Registers documents PSTS bit 6 as the readiness flag; GBATEK's
Teak host-port description independently describes that flag and the 16-stage
FIFO. Neither specifies the empty-read value. Firmware must still check readiness.
Firecrawl attempts failed DNS; web extraction of the original 3dbrew page was
blocked. The 3dbrew register text was available through its Mikage documentation
mirror; the existing local GBATEK HTML contains the host-port descriptions.
No new physical-console observation is claimed.

Permanent regression testDspFifoUnderflow executes byte/halfword/word guest
loads in ARM and Thumb state on both DSP backends. It also drains and restarts
1/8/16-word transfers after underflow, verifies data/full/not-empty status, and
checks that further empty reads do not move the next auto-incremented write.
There are 24,576 intentional empty reads in total, covering multiple deque
blocks and recovery after queue exhaustion.

The existing testStackGuardAbort adds a separate 64-case guard regression:
four ARM11 cores, ARM/Thumb recursion, SVC/System stacks, high/low vectors and
faults either in PUSH or the following STR. Guest instructions record the abort
through an ordinary vector and banked abort stack. Assertions check DFSR 0x807,
FAR, SPSR, abort LR, interrupted SP/LR, restored PUSH base and every physical
canary word behind the unmapped virtual guard. This establishes the requested
guest exception behavior without having a host callback synthesize the handler.

The saved cfef813a FIRM was also booted under ASan/UBSan, then an explicitly
labelled diagnostic injection replaced unused startup code with recursive ARM
frames. Its own unmodified guest exception handler records a data abort at
PC 0x1FF8000C, DFSR 0x807, FAR/SP 0x1FF00F5C, and requests ARM9 shutdown (stage 7).
The entire guard page retains its physical canaries. Its screenshot was inspected:
the bottom screen shows the actual fault report with those register values,
and the top reports ARM9 shutdown after ARM11. This is an injected stack test,
not an unmodified application smoke pass.

Historical reconstruction: /tmp/3beans-stack-guard/source is an isolated archive
of d25f156 with direct staging calls restored and the three anti-inlining
attributes removed. It builds FIRM 3289aa16...77d013 with the pinned toolchain.
On the baseline, its smoke path reaches the conflict move but fails to stage;
on the current interpreter it reaches a guest alignment abort (FAR 5), rather
than reproducing the historical host crash. This rebuilt source is not the
original dirty D120 image, and does not establish that image's exact stack
shape or first guest fault. The original crash reports plus the independent
FIFO reduction identify and verify the host defect; recursive guard tests
independently verify guest exception transport. The external firmware source
and its smoke script remain unmodified.

Artifacts: /tmp/3beans-stack-guard/original-crashes.json contains only the relevant
original crash frames/UUIDs; baseline-reduced.{json,log}, fifo-underflow.lua,
asan-reduced.{json,log}, dsp-sanitizer*.log, payload-guard.lua and
asan-payload-guard.{json,log}, asan-guard-{record.bin,screen.png} preserve the
reductions and sanitizer/payload checks. Backing images were isolated clones
or protected with --copy-on-write. Final production validation is recorded below.

## Debugger data ranges and defined Thumb backward branches

The D120 replay first exposed an inspection error: Lua readRange used the
instruction-fetch pointer path, rejecting readable XN constants. The current
worktree's pointer API now distinguishes data and instruction permission checks;
readRange requests data access and checks at each legacy 1 KiB subpage boundary.
ARM9 data/instruction MPU permissions remain separate too. The range regression
checks XN/RO data, no-access and unmapped pages, legacy subpages and unchanged
CPU/fault state. Its DFSR sentinel was corrected from 0xBAD to writable 0x8AD:
the established 0x1CFF register mask correctly discards the former's reserved bits.
A temporary physical-view inspection in the reconstructed smoke script was a
probe-only workaround; it is not required by the corrected API.

Sanitizers then detected negative signed C++ shifts in all 14 conditional Thumb
branch handlers and the BL/BLX high-displacement half. Bounded multiplication
now computes those displacements without undefined host behavior. The permanent
branch regression covers all 16 NZCV combinations, all 14 conditions and five
signed displacement boundaries across ARM9 and all four ARM11 cores (5600
cases). It also checks 120 BL/BLX two-half sequences at signed range boundaries,
including intermediate LR, final PC, return link and state/flag preservation.
BLX tests use valid even low fields. GBATEK THUMB.16/19 specifies these ranges,
condition predicates and link rules. The focused sanitizer driver exercises
these branches, both DSP FIFO backends and all 64 guest stack-guard cases with
ASAN_OPTIONS=detect_leaks=0 and UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1.
It completes with DSP-UNDERFLOW-AND-STACK-GUARD-SANITIZER-PASS and no sanitizer
report. These changes remove concrete host undefined behavior; they do not
establish complete instruction or peripheral conformance.

Validation (2026-10-28): final nix build path:. -L --keep-failed exited 0;
all session and CLI scripting tests passed (check phase 81 s). Log:
/tmp/3beans-dsp-underflow-build-final.log. Installed executable:
/nix/store/rrg0rg8qfk4qm6g211zdvww4x8pc8zh1-3beans-unstable/bin/3beans,
SHA256 a05c7a07604e016345c260fa2550f5b1c7d1f227df52b4eead39bbd66333c9fa.
It is byte-identical to the production binary that passed both the reduced
FIFO crash probe and the injected payload guard test. The sanitized binary
SHA256 is bbb98367116dc293c72458a8d1afc9bbf8396ee682aa269d73f06c4bc458bcf7;
the final focused sanitizer run exited 0 without a report. Both binaries'
104-byte payload fault records match exactly. The shared SD fixture retains
SHA256 05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238.
/tmp/3beans-stack-guard/evidence.json pins binary, FIRM, probe, record and image
hashes, original crash UUIDs, invocations, exit codes and the final build result.
Only this validation note changed after the final build; git diff --check passed.
The broader goal remains active for the open requirements in the table above.

## Y2R input formats, strip layout and DMA (item 9, partial)

Implemented padded 16-bit planar 4:2:2/4:2:0 and the separate packed camera
YUYV FIFO on both converters. Packed input has all 32 word aliases and byte
lanes in its 128-byte window. Planar padding is consumed but ignored, so a
missing high byte cannot silently complete a sample. The 4:2:0 chroma index
shares samples over a 2x2 luma area, including short final strips. Packed camera
conversion retains the documented lookahead scanline between non-final strips.
All five input formats now use one bounded strip conversion loop.

Conversion now includes the missing 0.75 bias and avoids signed shifts in color
arithmetic and signed high-byte packing. Rotation and swizzling are separate
from publishing the output, so a rotated final source pixel cannot publish a
partially populated buffer. Clockwise 90/180/270 rotation applies to each strip,
including tested even short strips; full strips support Morton texture output.
Linear tails emit their exact declared size instead of waiting for eight lines
or emitting extra pixels. Width register zero decodes as 1024 while retaining
zero readback; the existing 8192-pixel buffer covers that maximum strip exactly.

DMA requests now select planar or packed input independently and obey enable
bits even when their status flags remain latched. Y2R1 is wired to CDMA1; Y2R0
can use either ARM11 DMA engine. Stop lowers input requests. The existing
completion-on-final-output-read path is exercised with real DMA microprograms,
not just end-state CPU copies. The New 3DS DMA test explicitly enters a clock
mode that enables CDMA1; its first iteration exposed the test's omitted clock
setup rather than a converter fault.

Sources: the local GBATEK HTML's Y2R register and CoreLink peripheral-ID sections
supply the raw register scales, FIFO windows, camera lookahead observations and
request wiring. The 3dbrew register inventory was available in web search via
its Mikage mirror (labelled Camera_Registers there); the original page extraction
was blocked. libctru's public y2r.h supplies the padded sample layout, output
formats, conversion bias and strip-rotation contract. Azahar's hw/y2r.cpp was
consulted as an independent implementation comparison, including its documented
invalid-height quirks. Its cam/y2r_u.cpp explicitly records zero-as-1024 hardware
width encoding, resolving GBATEK's question mark. No code was copied from those
implementations. The external instruction-test project has CPU arithmetic
references but no Y2R silicon vectors; these tests must not be labelled as its
hardware results. Firecrawl again failed DNS; web retrieval was the fallback.

Permanent tests use a rational-arithmetic oracle in tests/fixtures/y2r_reference.py.
It constructs pixel matrices, rotates them as matrices, and recursively traverses
texture quadrants, independently of the core's fixed-point shifts, input FIFOs
and address permutations. Its two 64-bit FNV byte digests distinguish 4:2:2 and
4:2:0. Across both units, testY2rFormats checks 920 conversions: every input and
output, four full-strip rotations, linear/tiled layout, short and odd linear
heights, multi-strip images, 1023-line height, 1016/1024-pixel widths and even
partial-strip rotations. Alpha and rounding thresholds have direct constant
assertions too. Streaming tests use byte writes across FIFO aliases, require
the final 16-bit padding byte, and reproduce the camera's 9+3-line input versus
8+4-line output sequence. Reserved input formats and unsupported geometry have
bounded fallback tests; Old-3DS Y2R1 writes remain ignored.

TestY2rDma exercises Y2R0 through both CDMAs and Y2R1 through CDMA1. Microprograms
wait on the appropriate packed/output request, copy FCRAM to the packed FIFO
and the converted FIFO back to guarded RAM, then end normally. Assertions cover
request gating after disable, stop and empty output, sticky-status separation,
data and destination guards, controller fault state, and the output-drain
interrupt. Full tests, sanitizers and final artifact validation follow below.

Remaining: unbounded FIFOs and no backpressure, exact DMA/peripheral timing,
spatial/temporal dithering and strobe effects, FIFO flush/restart details, and
planar lookahead need more hardware evidence/implementation. Tiled non-multiple-
of-eight heights and zero height stop deterministically; odd-height quarter-
turns produce regular rectangular output rather than the reported hardware
misalignment. These are explicit limits, not hardware-conformance claims.
The complete shortcomings goal remains active.

Validation (2026-10-28): final nix build path:. -L --keep-failed exited 0;
complete session and CLI scripting suites passed (check phase 82 s).
Log: /tmp/3beans-y2r-build-final.log. Production executable:
/nix/store/4zpqk87gyjwmasm1c7iykg4kc1mkf75s-3beans-unstable/bin/3beans,
SHA256 c2667cc867152f6acb3f1c8d1645619357ccc0c5151e3bb16a8b7a2ae8ad925a.
The focused ASan/UBSan run of both converter tests exited 0 with
Y2R-FORMATS-SANITIZER-PASS and no report (/tmp/3beans-y2r-sanitizer-final.log).
Its app binary is e258fef81e64851d52eed79d5ec80870ccd802603fb323d3e444ac906009840a.

A separate 176-byte ARM driver assembled with Clang configures Y2R0, writes
packed samples through the final FIFO alias, polls busy, and copies all eight
output pixels to FCRAM. On sanitized and production executables it completes
Y2R-GUEST-DRIVER-PASS. CPU watchpoints observe all eight FIFO reads with exact
address, width and value. This is an explicitly injected interpreter/device
probe; ARM9 is parked and guest code replaced, so it is not a firmware smoke
pass. The executable's new behavior is tested through actual ARM instructions,
in addition to the direct register and DMA regression tests.

The separate unmodified cfef813a FIRM replay boots both CPUs, opens settings,
lowers and raises luminance by touch, and completes guest POWER shutdown with
ARM9 at stage 7 (frame 111). It exits 0 with TOUCH-POWER-PAYLOAD-PASS. Its settings
screenshot was visually inspected: text wrapping and full row labels remain
correct. This checks existing firmware behavior after the core/device changes;
that payload does not establish Y2R correctness. The SD source retains SHA256
05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238.

/tmp/3beans-y2r-probe/evidence.json pins binary/FIRM/source/oracle/probe hashes,
invocations, exit codes and output captures; driver.s/.o/.bin, driver.lua,
production-driver.log, asan.log, touch-power.lua/.log and touch-power-screen.png
retain the probes. The oracle digests are C8EC03C8598C2DEA (4:2:2) and
A53C64ACB977004E (4:2:0). Odd-height planar chroma uses a complete final sample
row; no new console evidence for that edge is claimed. Only this validation
note changed after the final build. git diff --check passed; broader open
requirements keep the goal active.

## Deterministic VFP multiply and vector exceptions (item 3, partial)

`FMULS`, `FMULD`, `FNMULS` and `FNMULD` now use exact integer significands
instead of native floating-point multiplication. Portable 32-bit limbs produce
the complete 48/106-bit product; explicit rounding handles all four FPSCR modes,
normalization, overflow saturation/infinity and sticky OFC/IXC. This does not
depend on host rounding, denormal handling, extended precision or `__int128`.

Implemented ARM11 paths include default NaNs and signaling-invalid handling,
zero-times-infinity, positive-zero replacement of subnormal inputs in FZ mode,
pre-rounding tiny-result flushing with UFC but no IXC, and deferred input,
invalid, pessimistic overflow and non-FZ underflow exceptions. Sources and the
exceptional destination remain intact. IXE continues through the existing
precise CDP exception path. `FNMUL` flips the product sign **after** rounding,
including default NaNs and flushed zeros; applying the final sign before
directed rounding would give incorrect results.

Vector multiplication now wraps each vector within its register bank and uses
the correct scalar double-register index in mixed mode. It completes iterations
before the first exception, preserves later destinations, and captures that
iteration's register fields in FPINST with remaining-iteration VECITR. An
ordinary subsequent VFP access triggers the pending exception. This follows the
existing serialized exception model, not the hardware pipeline/pretrigger model.

Sources and scope:

- [ARM11 MPCore TRM DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2),
  sections 16.5.2, 18.4.3-4 and 20.5-20.12.3: FZ, exception flags,
  instruction context and pessimistic multiply exponent thresholds.
- [ARMv6 architecture manual DDI0100I](https://www.scs.stanford.edu/~zyedidia/docs/arm/armv6.pdf),
  C2.2-C2.5 and C4.1.49-50: rounding and negation after rounding, including
  NaN sign inversion in Default NaN mode.
- [VFP11 TRM DDI0274H](https://documentation-service.arm.com/static/5e8e227c88295d1e18d377ac),
  5.5.1 and Table 3-8, plus the external test project's `docs/REFERENCES.md`:
  INV is clear for an IDE exception with FZ set. Editions disagree about
  FPSCR.IDC on that trap; the existing emulator policy preserves FPSCR there.
  Tests assert this policy, not a newly established console observation.
- `/Users/animus/Crucible/3ds-instruction-test/source/insn_vfp.c` and
  `insn_vfp2.c`: independent overflow, FZ, tiny-before-rounding and bounce
  cases. External sources and results were not modified. No new physical
  console execution is claimed. Firecrawl remained unavailable through DNS;
  official PDFs were read through the web fallback and local text extraction.

`tests/fixtures/vfp_multiply_reference.py` computes 156 pairs with exact Python
`Fraction` arithmetic and generates the checked-in C++ fixture. It includes
rounding ties of both parities, both signs, normalization carry, range edges
and seeded normal operands across the exponent ranges. `make test` verifies
that the fixture matches the independent oracle before executing regressions.
The Makefile also tracks the fixture as a test-binary dependency.

`testVfpMultiply` executes 29,952 rational-vector cases plus 6,912 special cases
through ARM instruction dispatch across four ARM11 CPUs, with FMUL/FNMUL,
single/double precision, rounding, destination/source aliases, failed conditions,
sticky flag presets, register preservation, FPINST/FPINST2, and deferred
Undefined exception return state. `testVfpMultiplyVectors` adds 8,192 runs with
all LEN/STRIDE fields, mixed/vector operands, bank wrapping, in-place sources,
and faults at first/middle/last iterations. The initial test failures exposed
two test-harness mistakes: combining condition bits instead of replacing them
with AL, and installing the trigger after the guest had prefetched it. Both
were corrected before accepting the results.

Add/subtract, divide, square root and multiply-accumulate still use native host
arithmetic. The shared add/subtract/divide double-vector macro also had the
scalar index defect; its index is corrected. `testVfpDoubleMixedOperands` adds
1,536 exact-result runs across D0-D3, LEN/STRIDE, bank wrapping, in-place source
vectors and all four ARM11 cores. Those tests establish register selection,
not full arithmetic mode or exception conformance for the native operations.
Pipeline timing, FP2V/pretrigger capture, mixed exceptional-input priority and
unverified combinations of simultaneous exception detectors remain open.
Broader CPU/cache/bus/device work in the requirement matrix remains unfinished.

Multiply validation (2026-10-28): `nix build path:. -L --keep-failed` passed
after the final shared-index correction. The rational oracle, session tests and
CLI scripting suite passed; checkPhase took 84 seconds. Log:
`/tmp/3beans-vfp-multiply-build-final.log`. Production executable:
`/nix/store/nsc8fjz2rsvqlzy62ik0l3xhgkxadncy-3beans-unstable/bin/3beans`,
SHA256 `c4d916611e45b4ab16d09dac4f7b25871b963dd570b77b426e079f00bcc5f793`.
The focused ASan/UBSan driver passed all 46,592 new runs with
`VFP-MULTIPLY-SANITIZER-PASS`, exit 0 and no sanitizer report:
`/tmp/3beans-vfp-multiply-sanitizer-final.log`.

The saved, unmodified `cfef813a` FIRM also passes its boot/settings/touch/POWER
replay on both sanitized and production executables, ending with ARM9 shutdown
stage 7 at frame 111. Logs and settings screenshots are byte-identical between
the two builds; the screenshot was visually inspected and text wrapping/labels
remain correct. The replay uses copy-on-write storage, and the SD image retains
SHA256 `05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.
This is a firmware regression check, not a hardware conformance run.

`/tmp/3beans-vfp-multiply-probe/evidence.json` pins final code/test/oracle,
binary, firmware, external-reference, log and screenshot hashes. The directory
also retains `run-replay.py`, `touch-power.lua`, both replay logs/screenshots
and the invocation metadata. The sanitized app SHA256 is
`be8309bb3c2c301aa9b37805ec0dba940efb6aaf3f76f14527e1457f0c1903ef`.
Only this validation note changed after the final build; `git diff --check`
passed. The broader goal remains active.

## SD card block errors and scheduler callback cancellation (items 9/17, partial)

SD CMD16 now accepts exact byte lengths 1–512. It no longer rounds odd lengths
to words, clips invalid SD requests, or wraps UINT32_MAX to zero. Invalid
requests report R1 BLOCK_LEN_ERROR and preserve the prior setting. FIFO packing
and storage writes transfer only the selected bytes, preserving neighboring
bytes even when the last host halfword/word contains padding. FIFO helpers no
longer decrement the remaining block count repeatedly when a threshold is
crossed; each actual block does so exactly once.

The two controller interfaces now share physical card state, with separate SD
and NAND status/block length. CMD0 resets the selected card to 512 bytes;
controller reset retains it. CMD12/CMD0 cancel that card's pending work through
either interface. Each data command snapshots the selected device, addressing
mode and byte count, preventing a later port/CMD16 change from redirecting its
pending storage job.
Stop-action also updates the original transaction's card when the host has
changed its port selector; it no longer changes the newly selected device.

Memory commands validate the first block and recheck each later block against
both reported CSD capacity and actual backing size. Initial range errors return
R1 OUT_OF_RANGE without starting data. Later errors preserve previously valid
blocks, retain DATA/RCV state for a stop, and signal a data timeout with the
read-start/write-CRC-status detail. SDSC writes crossing a 512-byte boundary
return ADDRESS_ERROR. A first partial read crossing that boundary returns its
valid prefix plus a chosen zero invalid tail, signals read-data CRC failure,
and exposes ADDRESS_ERROR on the next R1. A later misaligned block aborts before
another packet. Card high error bits clear on their R1 report; controller IRQ
bits remain sticky and error detail clears on the next command.

The newly exercised data-error callback initially exposed an existing scheduler
defect: the dispatcher invoked the front event before erasing it, while
`abortTransfer` could cancel that same event. The subsequent erase removed its
neighbor, eventually losing required periodic events and causing an ASan
container-overflow. The dispatcher now removes the event before calling it.
`testSchedulerCallbackCancellation` checks self-cancellation, same-cycle
requeue and preservation/order of neighboring events through both debug and
ordinary dispatch. This is separate from the historical empty-DSP-queue crash
in item 23; no new reproduction of that old firmware crash is claimed.

Evidence:

- [SD Association Physical Layer Simplified Specification 2.00](https://www.sdcard.org/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver2.00.pdf),
  sections 4.3.2–4.3.4, 4.3.14, Table 4-2, CMD16 and card-status fields.
  Local PDF/text: `/tmp/3beans-sd-card-spec.pdf` and `.txt`.
- [GBATEK SD/MMC](https://problemkaputt.de/gbatek.htm#dsisdmmcioportsinterruptstatus)
  specifies TMIO response/data CRC and timeout IRQ/detail bits; the cached
  source remains `/tmp/3beans-gbatek-gpio.html`.
- [3dbrew EMMC registers](https://www.3dbrew.org/wiki/EMMC_Registers)
  confirms the 3DS controller/port/response/FIFO addresses. Firecrawl's 3dbrew
  fetch succeeded this time; its PDF query failed, so the public official PDF
  was downloaded and extracted locally. No physical-card execution is claimed.
- `tests/sd-blocks.lua` executes all 512 short lengths through both FIFO widths,
  controllers and device ports (4,096 length cases per small-card run), with
  whole-block guard checks, cross-controller readback, invalid CMD16 retention,
  suppressed response capture, reset retention, card/device isolation, SDHC
  fixed blocks, immediate/deferred range errors, valid multi-block prefixes,
  misalignment, data error detail, and queued operation cancellation/snapshots.
  Invalid writes are supplied data after their rejection to prove they cannot
  reach storage. The old COW test's eight-byte write at 508 crossed the card's
  advertised boundary; it now uses the valid 504–511 range, preserving its
  persistence and reset assertions.

The invalid read-tail bytes and immediate timeout reporting are explicit model
choices. SDCLK/timeouts, busy timing, full state/command validation, arbitrary
data-fault injection, CID/card-detect/write-protect/erase behavior, and larger
MMC/EXT_CSD transfers remain open. MMC requests above 512 still clip to the
legacy FIFO limit; this increment does not establish full MMC conformance.
Tiny files below 2 KiB still report minimum CSD geometry but are bounded by
their actual byte size. Host/card block-length mismatch and true FIFO double
buffering remain unmodelled. The full objective remains active.

SD block/error validation (2026-10-28): final
`nix build path:. -L --keep-failed` passed the rational VFP oracle, full session
tests and CLI scripting suite, including the stop-action port-switch case.
checkPhase took 85 seconds; log `/tmp/3beans-sd-blocks-build-final.log`.
Installed executable:
`/nix/store/xq1v813w6f8l4zdf3my9lcj4cdnl2mq2-3beans-unstable/bin/3beans`,
SHA256 `205ab0cdb3390ef3b348f2896f3943f8655ba9c9a9ab779a1dbed97a1f5f9fc2`.

The ASan/UBSan app passed the latest small-card script in COW and persistent
modes and its sparse 3-GiB SDHC variant, with no sanitizer report. Small-card
runs exercise 4,096 short-length cases each, in addition to the error/recovery
checks. COW preserved both base images byte-for-byte; persistent writes retained
their original lengths and the SD bytes outside advertised capacity. The HC
base's size, modification time and checked edge/tail bytes remained unchanged.
The focused cold-read/scheduler driver also passed with
`SD-BLOCKS-SANITIZER-PASS`; it uses a private 0x1111 marker fixture matching the
existing test oracle. Its initial all-zero standalone fixture was corrected
without changing that oracle. The app SHA256 is
`101b7493b29405b355c61fa2a11be56764989da7d26513180f5fd2701fddec96`.

The unmodified saved `cfef813a` FIRM passes boot/settings/touch/POWER replay on
sanitized and production apps, ending in ARM9 shutdown stage 7 at frame 111.
Both logs and settings screenshots are byte-identical, including identity to
the previously visually accepted VFP replay screenshot. The source SD remains
SHA256 `05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-sd-blocks-probe/evidence.json` records final binary/source/test,
reference, replay and sanitizer hashes. `asan-results.json` retains standalone
case invocations/results; `cold-scheduler-final.log`, `asan-{cow,persistent,high}.log`,
both touch/POWER logs/screenshots and the pre-fix scheduler sanitizer trace are
retained alongside their runner scripts. Production/test sources are unchanged
after the final build; this validation note was added and the generated Python
cache removed. `git diff --check` passed; the broader goal remains active.

## DMA manager security and AXI transaction attributes (item 5, partial)

All three console DMA managers now initialize their non-secure state from the
known CR0 boot-manager tie-off. DSR bit 9 survives debug execution, faults and
DMAKILL. A secure-channel DMAGO from those managers raises precise manager
fault bit 4, preserves the target's PC/CSR/SAR/DAR/CCR, transfers no data, and
signals the fault IRQ. Non-secure DMAGO remains usable; its channels must set
both CCR non-secure access bits as already validated by the controller.
CR0 is now readable through the three MMIO mappings, including byte/halfword
lanes and strict unknown-register mode. XDMA CSR1 (`0x1000C108`) also now reads
channel 1 rather than incorrectly aliasing channel 2.

The old tests assumed secure managers and launched many otherwise valid copies
with plain DMAGO/secure CCR defaults. Their normal bytecode now uses DMAGO ns
and explicit non-secure bus accesses; the secure GO cases instead assert the
required manager fault and unchanged target. The raw CCR rejection matrix still
tests all source/destination security combinations on non-secure channels.
Y2R and legacy capture test programs also use legal launches. The existing
native capture bytecode already contained the correct CCR access bits; only
its test launcher changed. No firmware or instruction-test source was edited.

CoreLink transfer records now carry the actual protection and cache signals
decoded from the load/store's CCR. `axiProt`/`axiCache` reach Lua DMA callbacks;
NDMA records omit these AXI-only fields. Destination cache-bit routing follows
AWCACHE[3,1,0], including tied-low AWCACHE[2]; source ARCACHE[3] stays low.
This makes requested access types observable but does not invent memory-region
permissions or cache effects. Those still require an interconnect/slave model.

Evidence:

- [GBATEK CoreLink configuration and channel registers](https://problemkaputt.de/gbatek.htm#3dsdmacorelinkdmafixedconfigurationandidregisters)
  provides console CR0 values 001F1075/003FF075/00167035 and protection/cache
  field positions. All three CR0 words set boot_manager_ns.
- [ARM PL330 TRM DDI0424A](https://documentation-service.arm.com/static/5e8e23bffd977155116a5342),
  sections 2.4.1, 2.8, 2.9.2 and 3.3.15, specifies the persistent manager
  security state, rejected secure launch and AXI signal mappings. Local PDF
  and extracted text: `/tmp/3beans-pl330-trm.pdf` and `.txt`.
- [3dbrew CoreLink DMA](https://www.3dbrew.org/wiki/Corelink_DMA_Engines)
  describes peripheral bytecode; it does not provide additional CR3/CR4 tie-off
  values. Those unknown event/peripheral security policies were not invented.
- The reporting firmware's `crates/platform/src/dma330.rs` independently uses
  debug DMAGO opcode A2 in `run()` and non-secure access bits in its CCR builder.
  The instruction-test project provides CPU vectors, not a DMA reference set.

`testCdmaConfiguration` checks CR0 lanes, manager reset/kill state and all 20
implemented channel CSR/CPC mappings with distinct peripheral waits. The control
test adds 15 rejected secure launches plus the existing access-security matrix;
its AXI trace matrix checks 1,728 copies across all implemented engines, four
legal non-secure protection patterns in each direction and six legal cache
encodings per direction. AXI-invalid cache encodings 4/5 are not asserted to be
valid transactions. Existing burst/zero/endian/event/peripheral tests continue
against platform-correct programs.

`tests/fixtures/dma_security.s` is a 252-byte ARM driver that issues secure GO
through actual MMIO, records the fault, kills/restarts the manager, then copies
through channel 1 using GO ns. `tests/dma-security.lua` contains its assembled
words and verifies all 16 result words and exactly two DMA data-access records,
including asymmetric protection/cache attributes, on ARM9/XDMA and ARM11/CDMA0.
The C++ tests additionally cover CDMA1. These are synthetic guest regressions,
not new physical-console captures.

Address-specific AXI security, instruction/data bus filtering, real cache and
MFIFO behavior, event/peripheral security tie-offs, DRQ request queues/flush
handshakes, held interrupt levels until INTCLR and calibrated timing remain
open. The broader objective stays active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
session and CLI scripting checks, including the existing rational VFP oracle;
the check phase took 89 seconds. The resulting binary is
`/nix/store/52dgs8jn1mk41nq7nicj0n0p2r06lrw2-3beans-unstable/bin/3beans`, SHA256
`da932ac043347fc8274bcc33b08193844ae131cab46a39df41c593edc80e5dee`.
The focused ASan/UBSan driver passed configuration/control/attribute, DMA
callback, Y2R and legacy-capture checks without a sanitizer report. Both the
sanitized app and production binary passed the actual ARM guest regression
under strict unknown-register mode. The embedded 252 bytes match the assembled
fixture exactly. The first standalone production invocation used the repository
working directory, which cannot resolve the fixture's relative boot-ROM paths;
rerunning from the fixture directory passed without changing the test or app.

The unmodified saved `cfef813a` FIRM passed boot/settings/touch/POWER replay on
both apps, ending in ARM9 shutdown stage 7 at frame 111. Their logs and settings
screenshots are byte-identical, including the previously accepted screenshot
SHA256 `f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.
The sanitized app SHA256 is
`f84e0a78c43cb47639c8563aeb60310d2ac3bddefa95c972a2000b19ecfe4289`.

`/tmp/3beans-dma-manager-probe/evidence.json` records binary/source/fixture,
reference, build, guest, sanitizer and replay hashes/results. The full build log
is `/tmp/3beans-dma-manager-build-final.log`; the focused sanitizer log is
`/tmp/3beans-dma-manager-sanitizer-final.log`. Guest logs, replay logs/screenshots,
assembled fixture and runner remain in the probe directory. All recorded
production/test source hashes still match the final build snapshot; only this
validation note was added afterward. `git diff --check` passed.

## Held ARM11 DMA interrupt outputs (items 5 and 16, partial)

CDMA event and abort outputs now drive the GIC's existing physical input-level
model. Previously DMASEV and faults injected software-like pending pulses:
EOI could permanently discard an uncleared source, and repeated SEV could
fabricate Pending+Active while the device output should still be high.
CDMA0 events 0–8 drive separate inputs 48–56; its events 9–15 retain their
internal status without inventing external wiring. CDMA1 ORs all 32 event
outputs onto input 58. INTCLR lowers the corresponding event output, with a
shared line remaining high until its last active source is cleared. Abort
inputs 57/59 remain high while any manager/channel fault bit is set; killing
one thread does not acknowledge another thread's fault.

The implementation follows the [PL330 TRM DDI0424A](https://documentation-service.arm.com/static/5e8e23bffd977155116a5342),
section 2.7.2 (held event IRQ), sections 2.8/A.5 (abort output and DMAKILL),
and sections 3.3.4–3.3.6 (event/interrupt status and INTCLR).
[3dbrew's ARM11 interrupt table](https://www.3dbrew.org/wiki/ARM11_Interrupts)
confirms the console routing and the kernel's level-sensitive configuration
for these inputs; [GBATEK](https://problemkaputt.de/gbatek.htm#3dsarm11interrupts)
provides the same routing. The fetched 3dbrew content is retained in
`/tmp/3beans-dma-irq-probe/3dbrew-arm11-interrupts.md`; the existing manual and
GBATEK snapshots were reused. The external instruction-test project's interrupt
notes concern CPU wait instructions and do not supply DMA interrupt captures.

`testCdmaInterruptLines` drives real MMIO under strict unknown-register mode.
It checks all 48 event numbers across four target CPUs, including the seven
unwired CDMA0 events; deferred GIC enable; IAR/EOI without source acknowledgement;
pending-clear while a source is held; independent software-pended requests;
edge configuration and repeated SEV; all simultaneously active event outputs;
byte-lane INTCLR; and manager plus eight channel faults killed one at a time.
The existing DMA control tests now enable the GIC input before asserting level
pending state, rather than relying on the old pulse's disabled-input latch.
The new routing assertion rejects the pre-fix native objects with
`DMA event line routing/readback incorrect`.

`testCdmaGuestIrq` executes the ARM code in `tests/fixtures/dma_irq.s`, with a
mapped low IRQ vector and a real exception handler. Across both engines,
event/abort sources and all four CPUs (16 runs), the first handler EOIs without
clearing the DMA source and returns through `SUBS PC,LR,#4`. The IRQ repeats;
the second handler clears INTCLR or debug-kills the faulting manager before
EOI. Six recorded words check exactly two entries, the acknowledged ID and
the input levels before/after acknowledgement. The guest then runs 32 more
steps with no additional interrupt and correct restored CPSR/PC. These are
synthetic regressions, not newly captured console traces.

The focused ASan/UBSan driver passes both new tests plus existing DMA
configuration/control/attribute, callback, Y2R and legacy-capture tests. Its
expected Lua callback-error fixture still emits its intentional diagnostic;
there is no sanitizer report. XDMA still uses the ARM9 controller's latched IF path;
ARM9 level-input sampling and dynamic event/interrupt-mode changes with pending
notifications remain unverified. Bus permissions, caches/MFIFO, peripheral
request/flush handshakes and calibrated timing remain open. The broader goal
remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
session and CLI suites, including the rational VFP oracle; the check phase took
84 seconds. The production binary is
`/nix/store/5ggs0hbd87vbi5apbzn052929lf1rnaw-3beans-unstable/bin/3beans`, SHA256
`6220e6205ddd396fdb1227d1db472be3fa9f24fc10daa9217cc2572788e9e6b2`.
The fixture's 20-byte entry and 116-byte handler exactly match the assembled
source (372-byte text section including `.org` padding). The sanitized app
SHA256 is `2f8aae5d0875273acb9e5fe201be4bf59d93eabefeb1059cf52ee3991d58daa3`.

Both apps passed the unmodified saved `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Logs and screenshots are byte-identical, with screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`, also matching
the previously accepted replay. The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-dma-irq-probe/evidence.json` records source/binary/fixture,
reference, negative-regression, build, sanitizer and replay hashes/results.
`nix-build.log`, `before.log`, `focused-asan-guest.log`, both replay
logs/screenshots, the assembled object/text and runner scripts are retained in
the same directory. Recorded production/test hashes match the build snapshot;
only this validation note was edited afterward. `git diff --check` passed.

## New3DS peripheral request routing (item 5, partial)

The request-protocol investigation exposed an independent wiring error:
Y2R0, ARM11 SHA, WiFi and legacy capture published readiness to both ARM11 DMA
engines, and both could accept the same physical request. The documented
`CFG11_CDMA_PERIPHERALS` register (`0x10140410`) was missing.
[GBATEK's register description](https://problemkaputt.de/gbatek.htm#10140410h---new3ds---cfg11_cdma_peripherals-rw)
specifies one target per shared peripheral input 0–17: clear selects the old
controller, set selects the new controller; bits 18–31 are zero. The same
chapter explicitly distinguishes the muxed old peripheral inputs from the
New3DS-specific inputs. [3dbrew's CoreLink table](https://www.3dbrew.org/wiki/Corelink_DMA_Engines)
identifies the Y2R0, SHA, capture and Y2R1 request IDs.

The register is now readable/writable with byte/halfword/word lanes, shared
across ARM11 cores and masked to 18 bits. The emulator initializes it to zero;
Old3DS reads zero and ignores writes, following the existing treatment of
New3DS-only configuration registers. DMAWFP accepts a shared physical request
only on the selected engine. The existing producer state remains available
on both sides of the mux so that a selector change can wake a channel against
an already-high input without waiting for another producer update. Scheduled
updates recheck routing before accepting a request, and an already-accepted
transfer retains its sampled type/last flags and completes. Inputs 18–31 stay
specific to CDMA1, and XDMA is independent. The existing Y2R/capture/control
fixtures now select the controller they intend to exercise.

`testCdmaRequestRouting` checks model isolation, all register lanes/reserved
bits, four-core readback, all 18 shared inputs with both target choices and
single/burst requests (72 scenarios), live rerouting, a selector change after
the old update was scheduled, inactive input rerouting, last-request loop
termination and a selector change during an accepted burst. It also checks
all 14 New3DS-specific inputs with both zero/all-one selector writes.
`testY2rDmaRouting` parks both engines on the actual Y2R output FIFO: only the
selected engine copies the first pixel. After rerouting the still-high input,
the other engine copies the next pixel and the first destination stays intact.
DMA data-access records verify the engine, source/destination and pixel order.

The 44-byte ARM guest in `tests/fixtures/dma_route.s` writes the selector,
polls its selected destination and records the other engine's waiting CSR and
untouched buffer. Its embedded words exactly match the assembled source.
The same strict-register Lua probe that failed at the missing selector on the
previous production binary passes on the new sanitized app. The focused
ASan/UBSan driver passes the new routing/guest tests and existing DMA
control/configuration, held interrupt/guest handler, Y2R and capture tests.

The protocol research did not establish a console-specific request FIFO depth.
[ARM's r1p1 request acceptance description](https://support.arm.com/documentation/ddi0424/c/functional-overview/peripheral-request-interface/request-acceptance-capability-configuration)
specifies a configurable per-peripheral FIFO carrying request type and last
flags; [its handshake rules](https://support.arm.com/documentation/ddi0424/c/functional-overview/peripheral-request-interface/handshake-rules)
require valid/ready exchanges in both directions. The r0p0 TRM section 4.3.3
requires FLUSHP to clear cached DMAC peripheral state and request refreshed
level status. The inspected QEMU PL330 implementation also leaves FLUSHP
empty, so it cannot validate those semantics. No request-depth value or
flush/ack timing was inferred from the mux register or device availability.
Request FIFO acceptance, flush synchronization, generic LDP/STP notification
and bus/cache timing therefore remain open; this routing correction does not
close those requirements. The external firmware and instruction-test projects
remain unmodified, and no new physical-console captures are claimed.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
session and CLI scripting suites, including the rational VFP oracle; the check
phase took 88 seconds. The resulting production binary is
`/nix/store/myvf5jzc3waxyqy4gpdk3ra10rdfav50-3beans-unstable/bin/3beans`, SHA256
`309780b7b5971fb279b06e81aab7e23fb44b33ef4067c7f260df4b1df6edeb57`.
The strict-register probe also passes on this binary. The sanitized app SHA256
is `8fbc155e7e11bae5f2816f342e59afdb648067efc938cd3a7de93bebfa8b6d97`.

Both apps passed the unmodified saved `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical, including the previously
accepted screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-dma-protocol-probe/evidence.json` records source/binary/fixture,
reference, before/after register, build, sanitizer and replay hashes/results.
`nix-build.log`, `focused-asan-final.log`, the register and replay logs,
screenshots, reference snapshots and assembler object/text remain in that
directory. Recorded production/test hashes match the final build snapshot;
only documentation was edited afterward. `git diff --check` passed. The
broader objective remains active.

## Deterministic VFP addition and subtraction (item 3, partial)

`FADDS`, `FADDD`, `FSUBS` and `FSUBD` now use integer significands instead of
native host arithmetic. Alignment retains guard, round and sticky bits;
opposite signs select magnitude subtraction and exact cancellation, while
explicit FPSCR rounding handles ties, normalization, overflow and sticky flags.
Exact cancellation gives negative zero under round-toward-minus-infinity;
same-sign zero sums retain their sign. Input subnormals in FZ mode become
positive zero before subtraction reverses the second operand's sign. Tiny
results flush to positive zero before rounding, setting UFC without IXC.

Default-NaN mode, signaling NaNs, invalid opposite-signed infinities, input
exceptions, and ARM11 pessimistic arithmetic exceptions now have explicit
paths. The preliminary exponent is the larger input exponent: OFE bounces
at SP 0xFD / DP 0x7FD and above; with FZ clear, unlike-signed addition uses
the SP 0x20 / DP 0x40 cancellation thresholds. Such exceptions preserve the
destination and defer Undefined until a later ordinary VFP access. The shared
arithmetic vector loop also serves FMUL/FNMUL, preserving their post-rounding
negation, and captures the exceptional iteration's register fields and VECITR.

Sources: [ARM11 MPCore TRM DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2),
sections 16.5.2, 18.4.3–4 and 20.5–20.12.1, especially Tables 20-7 and 20-8;
[ARMv6 architecture manual DDI0100I](https://www.scs.stanford.edu/~zyedidia/docs/arm/armv6.pdf),
C2.2–C2.5; and the external instruction project's `insn_vfp.c`,
`insn_vfp2.c` and `docs/REFERENCES.md`. The latter supplies independent
directed-rounding, subnormal, zero-sign and pessimistic-bounce cases, with
its original distinction between assertions and recorded probes retained.
The manual's pages 20-26/27 were visually inspected, including the USA/LSA
columns and footnotes. Local source/extraction: `/tmp/3beans-vfp-multiply-trm.pdf`
and `/tmp/3beans-vfp-add-trm.txt`; rendered pages are in the latter prefix's
threshold PNGs. No external project was edited and no new console run is claimed.

`tests/fixtures/vfp_add_reference.py` computes exact rational sums/differences
and generates 288 normal-input pairs with all four rounding results and flag
masks for both operations. The cases include ties of both parities, both signs,
wide exponent gaps, deep cancellation, binade/overflow edges, tiny results and
seeded nearby/arbitrary operands. `make test` checks this independent Fraction
oracle as well as the existing multiply oracle before running regressions.

`testVfpAddSubtract` executes 55,296 rational cases, 3,168 special cases,
3,072 signed-zero cases and 64 flushed-zero cases (61,600 runs) through ARM
instruction dispatch across four CPUs, source/destination aliases and failed
conditions. It checks the complete register file, FPSCR controls/sticky flags,
FPINST/FPINST2, FPEXC and deferred exception return state. The expanded
`testVfpArithmeticVectors` runs 16,384 cases across FMUL/FNMUL/FADD/FSUB,
single/double precision, all LEN/STRIDE encodings, scalar/vector operands,
bank wrapping, in-place sources and first/middle/last exceptional iterations.
Unpredictable LEN/STRIDE combinations check the emulator's existing deterministic
fallback, not newly established hardware behavior.

The focused ASan/UBSan driver passes the add/subtract suite under both host
FE_TONEAREST and FE_DOWNWARD, the arithmetic-vector suite, existing multiply,
mixed-operand, precise IXE and exception-context tests. The same new test linked
against the previous core objects rejects exact `1.0 - 1.0` under RM: the old
host arithmetic returned positive zero where the reference requires negative
zero.

The existing policy for FPSCR.IDC on an IDE trap is retained; conflicting manual
editions and combinations of simultaneous input/exception detectors still need
hardware confirmation. Divide, square root and multiply-accumulate continue to
use native host arithmetic. Pipeline/pretrigger timing and broader CPU/cache/
device work remain open; the broader objective remains active.

Final validation: `nix build path:. -L --keep-failed` passed the complete
application, both rational-oracle verifiers and the session/CLI scripting
suites; the check phase took 89 seconds. The production binary is
`/nix/store/17vqfd9ykbr3f5bgb66q0sr54mm82v1g-3beans-unstable/bin/3beans`, SHA256
`790dbc621eb524620095fb087e6f29ce3b0d6e56aceac604c20a8abbad23b09b`.
The sanitized app SHA256 is
`20d513cf63a2cee2b8b8dca6f5ef95a62f90013725a90a06bed2d11d097d7f1d`.

Both binaries pass the unmodified saved `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Logs and screenshots are byte-identical, including the previously accepted
screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-vfp-add-probe/evidence.json` records final source/binary,
oracle/reference, negative-regression, build, sanitizer and replay hashes and
results. `before.log`, `focused-asan.log`, `nix-build.log`, both replay
logs/screenshots and the runners are retained there. The recorded production/
test sources match the build snapshot; only this documentation was edited
afterward. `git diff --check` passed. The broader goal remains active.

## Deterministic VFP division (item 3, partial)

`FDIVS` and `FDIVD` now use integer quotient/remainder generation, with explicit
rounding in all four FPSCR modes. A normalized 24/53-bit significand is divided
by restoring division, retaining guard, round and sticky information. The
remainder stays below a 53-bit divisor and the quotient fits in 56 bits, so no
host floating-point environment, extended precision or 128-bit integer type is
required. Overflow selects the correctly signed infinity/maximum finite result
and accumulates OFC/IXC; inexact normal quotients accumulate IXC. FZ tiny results
become positive zero before rounding, with UFC and no IXC.

The explicit exceptional paths distinguish zero/zero and infinity/infinity
from finite nonzero division by zero. Untrapped divide-by-zero sets FPSCR.DZC
and produces a signed infinity. With DZE set, it preserves the destination and
raises deferred EX without inventing a reserved FPEXC division-by-zero flag.
NaN/DN, signaling invalid, positive-zero input flushing, IDE and non-FZ input
bounces follow the existing arithmetic policies. Potential underflow uses the
preliminary quotient exponent, including exponent 1, rather than multiplication's
threshold. The shared arithmetic loop captures the exceptional vector iteration
and leaves later destinations untouched. The old host single/double binary
arithmetic macros are no longer needed and were removed.

Sources: [ARM11 MPCore FDIV thresholds](https://support.arm.com/documentation/ddi0360/f/vfp-exception-handling/arithmetic-exceptions/fdiv),
and [DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
sections 16.5.2, 18.4.3 and 20.5–20.12.5, including Table 20-10; ARMv6 C2.2–C2.5;
and the external instruction project's `insn_vfp.c`, `insn_vfp2.c` and
`docs/REFERENCES.md`. These supply independent 1/3 rounding, DZC/DZE, input
subnormal and pessimistic-bounce expectations. The PDF table's columns and
footnotes were visually verified against the extracted text and ARM's live
HTML. Reference snapshots include `arm-fdiv.md` in
`/tmp/3beans-vfp-divide-probe`, `/tmp/3beans-vfp-add-trm.txt`, and
`/tmp/3beans-vfp-divide-threshold-table.png`. External files were not edited;
no new physical-console run is claimed.

`vfp_divide_reference.py` generates 304 normal-input pairs using exact Python
Fraction division, independently of the emulator's restoring algorithm. It
checks all four rounding results/flag masks for each sign combination, exact
and recurring quotients, near-equal significands, exponent normalization,
minimum-normal/tiny and overflow boundaries, and seeded operands. `make test`
verifies the new fixture alongside the existing add/subtract and multiply
oracles. The full ARM-dispatch scalar suite runs 29,184 rational cases, 2,976
special cases and 6,144 signed zero/infinity/exception cases (38,304 runs)
across all four cores, aliases and failed conditions, checking all FP registers,
FPSCR, FPEXC, FPINST/FPINST2 and deferred exception return state.

`testVfpArithmeticVectors` now runs 20,480 cases over all five implemented
binary operations, including 4,096 FDIV runs, all LEN/STRIDE fields, mixed/vector
sources, bank wrapping, in-place destinations and first/middle/last invalid
iterations. Ordinary division operands here produce exact integers so the
register-selection oracle does not depend on host rounding. Unpredictable
LEN/STRIDE combinations continue to test the emulator's deterministic fallback.

The focused ASan/UBSan driver passes division under host FE_TONEAREST and
FE_UPWARD, plus the vector suite and existing add/subtract, multiply,
mixed-operand, precise IXE and exception-context tests. The same new regression
linked to the preceding core objects fails on `1.0 / 3.0`: FPSCR remains
`A3000000` rather than setting IXC (`A3000010`).

Square root and multiply-accumulate still use native host arithmetic. The
previously documented IDE/IDC flag ambiguity, mixed exceptional-input priority,
pipeline/pretrigger behavior and broader CPU/cache/device requirements remain
open. The broader objective remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full
application, all three rational-oracle verifiers and session/CLI suites; the
check phase took 91 seconds. The production binary is
`/nix/store/nd37vmr88mqf2gfm98b8fxc3s7j2lpp2-3beans-unstable/bin/3beans`, SHA256
`8eb5ec1bf99640c56887b25afaf4158ce6cbeb7d7dc04b061e6633ffdca85044`.
The sanitized app SHA256 is
`b131a1420ee67d35765f9299ca79c1f812bc777eb51e92371c1c8e41f888ee23`.

Both apps pass the unmodified saved `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical, including the previously
accepted screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-vfp-divide-probe/evidence.json` records final source/binary,
oracle/reference, negative-regression, build, sanitizer and replay hashes and
results. `before.log`, `focused-asan.log`, `nix-build.log`, both replay
logs/screenshots, the ARM HTML snapshot and runners remain there. The recorded
production/test source hashes match the final build snapshot; only
documentation changed afterward. `git diff --check` passed. The broader goal
remains active.

## Deterministic VFP square root (item 3, partial)

`FSQRTS` and `FSQRTD` now generate their roots using integer bit-pair
iterations, followed by explicit FPSCR rounding. A conceptual radicand of up to
112 bits is consumed a pair at a time; its root, trial and remainder fit in
64-bit integers. Guard, round and sticky information selects all four rounding
modes and sets IXC for inexact roots. The implementation does not call a host
square root, depend on host floating-point modes or require a 128-bit type.

Signed zero and positive infinity retain their bits. Negative nonzero normal
inputs and negative infinity produce the default NaN with IOC, or preserve the
destination and capture deferred invalid-operation state when IOE is enabled.
NaN/DN, signaling invalid, FZ input flushing, IDE and non-FZ input bounces follow
the existing arithmetic policies. Both input signs flush to positive zero with
IDC before the invalid-input test. Non-FZ positive subnormals bounce with INV
without adding a spurious underflow flag. Normal-input square root never
overflows or underflows, including with OFE/UFE enabled.

The unary execution loop handles scalar destinations, scalar source broadcast,
wrapped vector banks and in-place operands. A fault preserves the exceptional
destination and later lanes, records the remaining iteration count, and rewrites
only the destination/source fields in FPINST. FSQRT's fixed CRn/N opcode fields
remain intact. The removed native unary macros are no longer used.

Sources: [ARM11 MPCore FSQRT behavior](https://support.arm.com/documentation/ddi0360/f/vfp-exception-handling/arithmetic-exceptions/fsqrt),
[DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
Tables 17-8 and 17-10, sections 16.5.2, 18.4.3–18.4.4 and 20.5–20.12.6;
and the external instruction project's `insn_vfp.c`, `insn_vfp2.c` and
`docs/REFERENCES.md`. The PDF's unary register tables were rendered and visually
checked. Reference snapshots are `arm-fsqrt.md` in
`/tmp/3beans-vfp-sqrt-probe`, `/tmp/3beans-vfp-add-trm.txt`,
`/tmp/3beans-vfp-sqrt-unary-table.png`, and
`/tmp/3beans-vfp-sqrt-unary-double-table.png`. External files were not edited;
no new physical-console run is claimed.

`vfp_sqrt_reference.py` uses Python `isqrt` and exact Fraction comparisons of
squared rounding midpoints, independently of the emulator's streaming
algorithm. Its 390 positive normal inputs cover perfect squares and adjacent
inputs, squared rounding midpoints, minimum/maximum normal boundaries, exponent
parity and seeded significands. `make test` verifies the generated fixture
alongside the multiply, add/subtract and divide references. The ARM-dispatch
suite executes 74,880 normal and 2,400 special scalar runs across all four
cores, modes, destination aliases and failed conditions. It checks every FP
register, cumulative/control FPSCR state, FPEXC, FPINST/FPINST2, ARM flags and
the deferred Undefined exception return state.

The unary vector suite adds 3,360 runs over all LEN/STRIDE fields, both
precisions, scalar and vector destinations, source broadcast, bank wrapping,
in-place operands and first/middle/last invalid iterations. Successful lanes use
exact integer squares. Reserved LEN/STRIDE combinations retain the emulator's
existing deterministic fallback; these cases are not hardware-conformance
claims. Scalar-source invalid inputs fault on the first iteration.

The focused ASan/UBSan driver passes the square-root scalar suite under both
host FE_TONEAREST and FE_UPWARD, unary vectors, the five-operation binary vector
suite, divide, add/subtract, multiply, mixed operands, precise IXE and exception
context tests. Linked against the preceding core objects, the new tests fail on
square root of 2: the old host operation leaves FPSCR at `A0000000`, rather than
setting IXC (`A0000010`).

Multiply-accumulate still uses native host arithmetic. The previously
documented IDE/IDC ambiguity, input-exception priority for negative subnormals
outside FZ, pipeline/pretrigger behavior and broader CPU/cache/device
requirements remain open. The broader objective remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full
application, all four numeric-reference verifiers and session/CLI suites; the
check phase took 89 seconds. The production binary is
`/nix/store/9rgq3737lv5sqfacspqryfil0zfwqj79-3beans-unstable/bin/3beans`, SHA256
`330d6b3ce5332a63d2c31f7d8bdea2e8f0ed65b770e90d1e0ff4b283292fd6c7`.
The sanitized app SHA256 is
`2392d066a12d3321e4356c854f2253f2aced2f602f5815abf0ad8b7944cc523b`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical, including the previously
accepted screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-vfp-sqrt-probe/evidence.json` records final source/binary,
oracle/reference, negative-regression, build, sanitizer and replay hashes and
results. `before.log`, `focused-asan.log`, `nix-build.log`, both replay
logs/screenshots, the ARM HTML snapshot and runners remain there. The recorded
production/test source hashes match the final build snapshot; only
documentation changed afterward. `git diff --check` passed. The broader goal
remains active.

## Deterministic VFP multiply-accumulate (item 3, partial)

All eight single/double `FMAC`, `FNMAC`, `FMSC` and `FNMSC` implementations now
use the integer-based multiply and add helpers, with two separate rounding
stages. Product flags remain cumulative even if the final sum is exact, zero,
infinite or invalid. Product overflow/underflow is resolved before accumulation,
so an exact unrounded expression cannot hide a first-stage exceptional result.
The optional product sign flip occurs after product rounding; the optional
accumulator sign flip occurs before the addition. These bitwise operations also
handle zeros and NaNs. The old native accumulation macros were removed.

The addition's pessimistic exponent detector receives the larger of the
accumulator exponent and the preliminary product exponent, before product
normalization/rounding. A product normalization carry therefore does not add an
extra overflow-bounce range beyond the MAC ranges in the TRM. An infinite
accumulator opposite a potentially overflowing finite product also captures
the documented pessimistic invalid-operation condition when IOE is set. OFE
adds its overflow flag when both detectors apply. Either-stage bounces retain
the original accumulator and source registers and use the shared vector loop
to capture the exceptional iteration and stop later destination writes.
The boundary expectations are derived from the TRM's shared MAC ranges;
direct console confirmation remains open.

Sources: [ARMv6 DDI0100I](https://www.scs.stanford.edu/~zyedidia/docs/arm/armv6.pdf)
Table C3-1 and section C3.1.2 explicitly define all four sign variants as
sequences of multiply, optional negations, and add, with two full roundings;
[DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
sections 16.4.1, 20.6.1 and 20.12.4 define chained exception processing,
potential product-overflow invalidity and MAC thresholds; and
[ARM's MAC threshold page](https://support.arm.com/documentation/ddi0360/f/vfp-exception-handling/arithmetic-exceptions/fmac--fmsc--fnmac--and-fnmsc)
confirms the exponent ranges. The external instruction project's
`source/insn_vfp2.c`, `source/insn_asm.s` and `docs/REFERENCES.md` provide DN/IOE
and mixed-vector FMAC expectations. They remain unmodified. The architecture
manual's instruction sequences and two-rounding note were rendered and visually
checked in `/tmp/3beans-vfp-accumulate-instructions.png` and
`/tmp/3beans-vfp-accumulate-rounding.png`. The downloaded ARMv6 PDF/text and
`arm-mac.md` in `/tmp/3beans-vfp-accumulate-probe` retain the source snapshots.
No new physical-console execution is claimed.

`vfp_accumulate_reference.py` independently generates 288 triples using exact
Fraction multiplication and addition, rounding between them. It includes
halfway cases, exact cancellation of a rounded inexact product, first-stage
overflow/tiny results, second-stage overflow/underflow, both input signs,
seeded significands and accumulator/source aliases. It uses no host floating
arithmetic or fused multiply-add. `make test` verifies its fixture alongside
the four existing arithmetic references.

The scalar ARM-dispatch suite runs 118,784 rational cases, 17,728 special cases
and 8,192 zero/flush cases (144,704 total). All four cores, rounding modes,
opcodes, swapped sources, either source aliased to the accumulator, odd single
registers and failed conditions are covered. The 43 special rows include NaNs
in each source position, IOE/IDE, non-FZ input bounces, both-stage exceptions,
the preliminary-exponent boundary, and the possible-overflow/infinity invalid
case. Every run checks all FP registers, FPSCR controls/sticky flags, FPEXC,
FPINST/FPINST2, ARM flags and deferred Undefined exception return state.

The MAC vector suite adds 36,480 cases: all LEN/STRIDE fields, both precisions,
all sign variants, scalar and vector destinations, scalar source broadcast,
wrapped banks, either multiplicand aliased to the destination and invalid
conditions at first/middle/last iterations in either stage. Successful finite
lanes use exact integer operations. Reserved LEN/STRIDE fields continue to
exercise the existing deterministic fallback, not a hardware-conformance
guarantee.

The focused ASan/UBSan driver passes this scalar suite under both host
FE_TONEAREST and FE_UPWARD, the MAC vectors, and the previous square-root,
binary-vector, divide, add/subtract, multiply, mixed-operand, IXE and exception
context suites. Linked to the preceding core objects, the new tests reject
`(1 + 2^-23) * (1 + 2^-23) - 1`: the old implementation leaves FPSCR at
`A3000000` rather than retaining product IXC (`A3000010`).

The implemented arithmetic families no longer perform native host floating
arithmetic. Mixed exceptional-input priority, the previously documented
IDE/IDC ambiguity, exact multi-detector flag priority and pipeline/pretrigger
timing still require broader hardware validation. The original CPU, cache,
DMA, device and remaining report requirements stay in scope; the overall
objective remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full
application, all five numeric-reference verifiers and session/CLI suites; the
check phase took 91 seconds. The production binary is
`/nix/store/vfifw6vdjvvhnv9z1ci7hzal3mckskd8-3beans-unstable/bin/3beans`, SHA256
`c188b6797aa0393e54f13e045d4777058002ada7432e5e6010a09bdc1c7a317a`.
The sanitized app SHA256 is
`fa72550d12201499ad5815eca32d5854730621cd242fc10946c887a7e84399fc`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical, including the previously
accepted screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-vfp-accumulate-probe/evidence.json` records final source/binary,
oracle/reference, negative-regression, build, sanitizer and replay hashes and
results. `before.log`, `focused-asan.log`, `nix-build.log`, both replay
logs/screenshots, the ARM HTML snapshot and runners remain there. The recorded
production/test source hashes match the final build snapshot; only
documentation changed afterward. `git diff --check` passed. The broader goal
remains active.

## VFP corrections from the newest paired console results (item 3, partial)

Rechecking the original report against the current code found arithmetic
assumptions that conflict with the archived console results. The report's
generic physical-bus requirement and DMA request/flush protocol remain open;
unknown bus response behavior and request FIFO depth were not inferred from
the emulator's flat memory or level-only producer APIs. This increment fixes
the independently established VFP discrepancies.

Reference precedence follows the user's clarification: newer corrected results
take precedence when runs disagree. The selected archive is
`/Users/animus/Developer/3ds-instruction-test-firm/docs/observations/runs/261020-214209`
and `261020-214800`, build `7e4d611e75e1`, from repository head `377ffc880`.
These are the newest run identities in that archive. Their VFP_ARITH_S,
VFP_ARITH_D, VFP_MAC, VFP_TRAPS, VFP_CVT and VFP_BOUNCE_EDGE canonical bodies
are identical between the pair after excluding build-ID lines. The first five
also retain the same bodies as `261015-221630`; the newer pair is used here.
`docs/observations/arm11/vfp.md` and the corrected `models/vfp.h` explain the
model revisions and distinguish document requirements, contested rules and
recorded observations. Raw results and model expectations are tracked
separately in `/tmp/3beans-vfp-hardware-probe/reference-precedence.json`.

Corrections to the earlier implementation and regression expectations:

- NaN inputs with DN clear enter INV without setting FPSCR.IOC or adding
  FPEXC.IOC, even for an SNaN with IOE enabled. The archived arithmetic and
  conversion bounce censuses record unchanged handler FPSCR for these inputs;
  the prior add/subtract, multiply, divide, square-root and MAC paths had
  incorrectly accumulated IOC or reported INV|IOC. Comparison, precision
  conversion and integer conversion paths already preserve this priority.
- MAC validates all three original operands before either arithmetic stage.
  An accumulator input exception or trapped SNaN no longer accumulates an
  inexact product's IXC before bouncing. FZ input flushing includes the
  accumulator before FMSC/FNMSC's optional sign reversal. A flushed negative
  accumulator can therefore become negative zero after that reversal.
- A NaN generated by a MAC's `0 * infinity` product is an intermediate result,
  not a new instruction input. With IOE clear it completes with positive
  default NaN and IOC even when DN is clear. The previous composition of the
  two helpers incorrectly bounced on that generated NaN.
- FNMUL follows the recorded VFP11 choice for the contested NaN sign: it
  delivers the positive default NaN. Final FZ tiny results also stay positive
  zero. Exact zero products and products made zero by input flushing still
  undergo ordinary negation. A separate result-flush indicator avoids using
  a pre-existing sticky UFC flag to decide which zero was flushed.
- A zero operand suppresses the add/subtract pessimistic underflow range,
  including unlike-signed minimum-normal operations and MAC accumulation.
  The independent OFE check still considers a zero operand's exponent.

The first and fourth bullets supersede the earlier document-based SNaN
IOC/INV|IOC and FNMUL NaN/flush-negation claims in this ledger. The accumulator
and generated-NaN bullets refine the preceding chained-MAC implementation.
These choices follow the corrected console model and captures; the FNMUL NaN
rule remains contested between sections of the ARM documentation. The ARM
references are DDI0100I C2.1.3/C2.4/C2.5/C3.1.2 and DDI0360F
16.5.1–16.5.3, 20.5–20.11, alongside the original instruction project's
`insn_vfp.c`, `insn_vfp2.c` and `docs/REFERENCES.md`. All external projects and
captures remain unmodified. No new physical-console run is claimed.

`testVfpHardwareArithmetic` executes 70,656 NaN-input priority cases and
22,528 sign/flush/intermediate/zero-boundary cases (93,184 total). It covers
all four cores, both precisions, all four rounding modes, every applicable
NaN operand position in ten arithmetic variants, FZ/IOE/all other non-IXE
enables, clear/preset sticky flags, and failed conditions. Checks include all
32 FP words, FPSCR, FPEXC, FPINST/FPINST2, ARM flags and deferred Undefined
return state. The existing arithmetic tests now use the corrected flags and
FNMUL expectations. This is targeted coverage of the corrected rules and
selected boundaries; the original full-run hashes remain reference evidence.

The final ASan/UBSan driver passes this matrix under host FE_TONEAREST and
FE_UPWARD, plus the existing MAC/scalar/vector, square-root, divide,
add/subtract, multiply, narrowing/widening, mixed-operand, IXE and context
suites. The preceding core fails the new matrix on input-bounce FPSCR
preservation. A second negative control, after the NaN/flush fixes but before
the zero fix, reports `FPEXC=C0000708` for minimum-normal minus positive zero
with FZ clear/UFE set, where the console rule requires completion
(`40000700`). Both negative logs and binaries are retained in
`/tmp/3beans-vfp-hardware-probe`.

Remaining work includes full multi-detector cause priority, other mixed
exceptional operands, MAC exponent-edge census replay and VFP pipeline/
pretrigger timing, along with the original open CPU, DMA, cache and device
requirements. The overall goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full
application, all five numeric-reference verifiers and session/CLI suites; the
check phase took 94 seconds. The production binary is
`/nix/store/6jg5pnxjncaa3vfj6k2psccf7l62qa2h-3beans-unstable/bin/3beans`, SHA256
`601f053601c7e2ca74d98981477e3e96f8b09616bf7e34a8bbd36f2b2b0c3d41`.
The sanitized app SHA256 is
`9645c2f3602041996681274d64ca399e9788453c1bc53e3fec911d36f1e93eb8`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending in ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical, including the previously
accepted screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-vfp-hardware-probe/evidence.json` records final source/binary,
selected archive/model references, two negative controls, build, sanitizer
and replay hashes/results. The paired-result checks, `before.log`,
`before-zero.log`, `focused-asan.log`, `nix-build.log`, replay logs/screenshots
and runners remain there. Recorded production/test hashes match the build
snapshot; only documentation changed afterward. `git diff --check` passed.
The broader goal remains active.

## ARM11 external-abort precision and pending delivery

This increment addresses the remaining abort transport in report items 1, 2 and
18. It supersedes this ledger's earlier synchronous-only bus model and
register-only WFAR description. Reference precedence again follows the user's
clarification: newer corrected results take precedence over earlier runs.

The selected `EXT_ABORT-SYS` canonical captures are from the newest paired run
identities `261020-214209` and `261020-214800`, build `7e4d611e75e1`, in
`/Users/animus/Developer/3ds-instruction-test-firm` at head `377ffc880`.
Their bodies match after excluding build-ID lines. Both record an Old 3DS XL;
the emulator's additional-core regression coverage is not a claim of a New 3DS
measurement. `docs/observations/arm11/system-corners.md` D61/D63 explains why
older imprecise FAR/WFAR observations were stale values: the corrected probes
preset both registers to a marker and find neither written. Raw captures,
identities, probe sources and observation documentation are pinned separately
in `/tmp/3beans-external-abort-probe/evidence.json`. All external projects and
captures remain unmodified; no new physical-console run is claimed.

Implemented behavior:

- Strongly-ordered ARM11 data bus failures remain precise, with FS 8, WnR and
  the modified VA in FAR, regardless of CPSR.A. SWP to Device or noncacheable
  memory is also precise. The null-page trap now supplies observed ExT bit 12:
  read DFSR `0x1008`, store/SWP `0x1808`. Other bus regions retain their existing
  qualifier rather than assuming every slave produces the same ExT value.
- Device/noncacheable reads retire and queue an imprecise abort for the next
  instruction boundary. Stores and enabled inner-WB linefills have a buffered
  completion delay, drained by DSB. The selected unmasked access/DSB sequences
  therefore enter before DSB for an uncached read and after DSB for a buffered
  write or linefill. A WB store/SWP reports its failed linefill read (WnR 0).
  PRRR/NMRR remapping and SCTLR.C participate in this classification.
- A per-core pending cause is held while CPSR.A is set, then delivered at the
  first ready boundary after it is cleared. Delivery writes imprecise FS 0x16
  (`0x406` in DFSR, plus ExT/WnR), leaving FAR and WFAR unchanged. Initialization
  drops the pending cause. WFI/WFE cannot strand a ready unmasked error. ARM11
  IRQ/FIQ entry now also sets A, as required by DDI0100I A2.6.7.
- Precise ARM-state external aborts write WFAR as access PC + 8, following the
  console's observed choice. Prefetch aborts and translation/access faults keep
  their separate fault-register behavior. PLD observes the null-access latch
  for an enabled inner-WB mapping without taking an abort; SO, Device and
  noncacheable hints do not reach that data bus.
- Failed bus transactions suppress data watchpoint notifications; writes do
  not change memory, its tag or peer exclusive monitors. Logical debugger/Lua
  inspection still raises a synchronous host error and records/queues no guest
  exception, including from watchpoint callbacks. Those callbacks are delivered
  after `runOpcode` returns, outside the instruction execution scope.

The primary architectural references are ARM DDI0100I A2.6.6–7 (particularly
holding pending imprecise aborts until A clears) and DDI0360F 3.4.14–16, 5.10,
Table 5-11 and Table 9-1, alongside the existing GBATEK/3dbrew CONFIG11 register
sources linked in `scripting.md`. Console observations choose the
implementation-defined precision/qualifier/WFAR behavior where applicable.

`testExternalAbortTiming` has a 640-scenario matrix: four ARM11 cores, four
memory types, C clear/set, ten operations, and A clear/set. It includes LDR,
LDRB, LDRH, LDRD, LDM, LDREX, PLD, STR, STRB and SWP. Its checks cover retirement
boundary, DFSR/IFSR, FAR/WFAR markers, LR/SPSR/T/A, precise destination
preservation, write tags and the shared null-access latch. Another 40 scenarios
cover Thumb boundaries, remapped types/policies, both ARM WFI spellings/WFE,
callback inspection, and per-core/init isolation. The 16 opcode words in
`tests/fixtures/external_abort_ops.s` were independently assembled with Clang's
`armv6-none-eabi`/`mpcore` target and checked against the regression constants.

The preceding sanitized core fails the new matrix because a Device load aborts
synchronously. The final ASan/UBSan driver passes the external-abort matrix and
supplemental cases, the existing physical bus fault suite, and the 93,184-case
hardware-corrected VFP arithmetic suite. Negative/positive logs, binaries,
assembler object/text and build/replay runners are retained in
`/tmp/3beans-external-abort-probe`.

Limits remain explicit. There is one pending cause per core, first error wins;
DDI0100I leaves the supported pending count implementation-defined. Buffered
completion is represented by one following instruction, with explicit DSB
releasing it, rather than actual outstanding transactions or a modeled cache.
Imprecise failed loads receive deterministic zero filler, not an architectural
value guarantee. The precise Thumb WFAR choice PC + 4 follows the PC convention;
the selected external-abort captures only directly establish ARM-state PC + 8.
Cache-hit/eviction behavior, real write-buffer timing, full multi-access partial
effects, generic bus decoding (including the original arbitrary `0xF0000000`
probe), and other outstanding CPU/DMA/device work remain open. The overall goal
remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full app, all
five numeric-reference verifiers and the complete session/CLI suites; check phase
94 seconds. Production binary:
`/nix/store/8gzbwjq06mzxx3mhmpjlrm0na3rz18lj-3beans-unstable/bin/3beans`, SHA256
`f7abaad65802fbcf8d5a2dc3b9930bda6b27a69ca6a74c4d211c511ce6b3c42b`.
Sanitized app SHA256:
`c2bdb47565a3588ddc100fa75575c4009fff2f328d2a7e63d5f4e29abe9a08da`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, reaching ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots are byte-identical to each other and the accepted
previous run: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-external-abort-probe/evidence.json` records 106 source/build/test
hashes, selected capture/document/probe hashes, assembled words, the negative
control, final sanitizer/build results and both replay records. Source and
reference snapshots were verified after validation; only documentation changed
after the build snapshot. `git diff --check` passed. The broader goal remains
active.

## MMU/alignment WFAR capture and BKPT abort context

This increment corrects another guest-visible part of report items 1, 2 and 18.
The preceding external-abort change updated WFAR only for precise external data
failures. Data MMU/alignment faults still preserved a stale WFAR, and the original
translation regression incorrectly required that preservation. Synchronous data
faults now write the PC-read value, before changing exception state: access PC + 8
in ARM state, + 4 in Thumb. The imprecise-abort early return still preserves both
FAR and WFAR.

Evidence follows the newest corrected paired captures, `261020-214209` and
`261020-214800`, build `7e4d611e75e1`, in the instruction-test FIRM archive at
`377ffc8806a155e55262ef20fc5be0bbe976929e`. The ARM11 and ARM9 `EXC_ENTRY-SYS`
canonical bodies match within each pair. ARM11 cases 66–68 preset FAR and WFAR
to `FA5EFA5E` and directly distinguish updates for ARM/Thumb section translation
faults and ARM LDREX alignment faults. These supersede the early probes whose
ARM WFAR value could have been left by a preceding fault. DDI0360F Table 5-12
also specifies a processor WFAR update for data MMU, alignment and external
translation-walk faults, while marking it architecturally UNPREDICTABLE.
The PC-read choice for other synchronous data classes follows the core's
3.4.17 convention; it is not claimed as a direct measurement of every syndrome.
This section supersedes the initial ledger's register-only WFAR statement and
its old translation-test expectation.

The instruction-exception controls exposed two additional BKPT defects. ARM11
BKPT now writes IFSR debug-event status 2 and preserves DFSR/FAR/WFAR. Thumb BKPT
now saves LR as the instruction + 4, matching ARM state, on both processors.
The Thumb handler delegates to the common state-aware BKPT path. ARM9 still has
no ARM11 fault-status registers. The selected ARM11/ARM9 captures' cases 5–6
establish the breakpoint return offsets, and ARM11 records IFSR `00000002`.
UND/SVC continue to preserve all fault registers; prefetch translation failures
write only IFSR.

`testFaultRegisterHandler` adds 1,536 real guest data-abort save/return/retry
scenarios across all four ARM11 cores, twelve supported status classes, both
instruction states, reads/writes, User/System modes, low/high vectors, and
ordinary/FCSE-modified addresses. A guest handler reads DFSR, IFSR, FAR and WFAR
with MRC and stores them alongside CPSR/SPSR/LR in guest RAM. After the cause is
repaired, its `SUBS pc,lr,#8` returns and retries the access. The tests verify
unchanged failed-transfer registers, the saved record, modified FAR versus PC,
and fault-register preservation after the successful retry. Each case first
checks that the equivalent debugger fault changes no guest fault register.
The twelve classes are alignment; section/page access-bit, translation, domain
and permission faults; first/second-level external walk faults; and a precise
external data abort. The handler's fourteen opcode words were independently
assembled from `tests/fixtures/fault_register_handler.s` with Clang's
`armv6-none-eabi`/`mpcore` target and matched against the test constants.

Another 144 ARM11 controls check UND, SVC, BKPT, prefetch translation faults and
condition-failed accesses, including LR/SPSR/entry masks, plus sixteen ARM9
breakpoint context controls. Reserved ARM9 CPSR bit 8 is tested for preservation;
it is not described as an implemented ARM9 A mask. Total new scenarios: 1,696.
The older alignment/translation matrices also now check WFAR updates and
preservation on nonfaulting accesses.

Two successive negative binaries retain the original stale-WFAR failure and
the BKPT IFSR failure after WFAR was corrected. A separate four-case BKPT probe
links the saved pre-fix control interpreter into otherwise current sanitized
objects: it records Thumb LR `20030002` instead of `20030004` on both CPUs and
stale ARM11 IFSR `0000100F`. The identical probe linked with the corrected object
records the required LR on both CPUs/states and ARM11 IFSR `00000002`.

The final ASan/UBSan driver passes all 1,696 new scenarios and the existing
alignment, translation, external-abort timing and physical bus-fault suites.
Selected raw captures, identities, probe sources and architectural references
are pinned separately from emulator source/build/test hashes in
`/tmp/3beans-fault-register-probe/evidence.json`. Negative and positive binaries,
logs, handler object/text and runners remain in that directory. External
projects and captures remain unmodified; no new physical-console run is claimed.
Hardware watchpoint generation, full partial-access semantics, generic bus
coverage, actual cache/transaction timing and the other outstanding requirements
remain open. The overall goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and the complete session/CLI suites; check
phase 93 seconds. Production binary:
`/nix/store/cpyqq67zlv0fi6719sfxdpn1m8skp6zf-3beans-unstable/bin/3beans`, SHA256
`fbd9c1d0a5ce708f156bacdbd9cc07699ab8fd8f4b0bc204b73aabe2ded779bb`.
Sanitized app SHA256:
`27ec853f08a4e3610c831699f118826c9628705c6b2cd5c97a21270026cf8be0`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending at ARM9 shutdown stage 7, frame 111.
Logs and screenshots are byte-identical to each other and the accepted previous
run: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

Final evidence records 107 source/build/test hashes and eighteen selected
capture/document/probe reference hashes, independently assembled handler words,
two successive negative regressions, the isolated BKPT before/after probe,
full build/sanitizer results and both firmware replays. Source and reference
hashes were rechecked after validation. Only documentation changed after the
build snapshot; `git diff --check` passed. The broader goal remains active.

## ARM9 rejection of recognized ARMv6 instructions (item 3)

An audit against the original report found a remaining direct requirement:
architecture-defined Undefined instructions must trap even when the user asks
to skip valid-but-unimplemented instructions. Forty-seven pre-existing ARMv6
handler gates still called `unkArm` on ARM9, permitting those instructions to
silently advance with the ARM9 diagnostic disabled. The newly added 41 integer
instructions already had the correct architectural rejection; the older
handlers did not.

All 39 affected ALU/Thumb gates and eight exclusive-load/store gates now take
Undefined directly on ARM946E-S. This covers extend/add-extend (including the
no-add aliases), byte reversal, packing, selection, saturation and parallel
arithmetic, plus byte/halfword/word/doubleword exclusives. Recognized ARM
CPS/SRS/RFE/CLREX encodings now also reject ARM9 explicitly in the unconditional
decoder. SETEND's existing rejection remains. ARM conditions are still checked
before conditional instructions reach those gates, and the ARM11 implementations
are unchanged. The skip option continues to apply to other unimplemented decodes.

Evidence comes from the ARMv6 instruction architecture-version requirements,
DDI0100I A3.16.7 and its Thumb instruction pages, and the original instruction
project's `docs/REFERENCES.md` (DDI0406C.b for ARMv6K additions). The newer paired
`ARM_FIELD_CENSUS`, `ARM_CENSUS` and `THUMB_CENSUS` ARM9 canonical bodies from
`261020-214209`/`261020-214800`, build `7e4d611e75e1`, match. The archive's
corrected `docs/observations/census.md` specifically records ARM9 Undefined for
the CLREX `0x57` class and all probed CPS/SETEND field shapes. Its condition
observations agree with checking conditions before raising Undefined. These are
archived observations and architecture-based version checks, not a new console
run or a claim that every register variant was physically tested.

`tests/fixtures/arm9_extensions.s` was independently assembled with Clang's
`armv6-none-eabi`/`mpcore` target. Its 46 conditional ARM words, seven Thumb
halfwords and ten unconditional control words were extracted from their ELF
sections into the regression include and verified. `testArm9ExtensionUndefined`
checks 88,320 conditional ARM cases, 896 Thumb cases and 1,280 unconditional
cases, spanning low/high vectors, User/System mode, the ARM9 diagnostic off/on,
all sixteen NZCV combinations, and all fifteen ordinary ARM condition codes.
It checks PC, LR/SPSR, preserved flags and general registers, memory bytes and
write tags. There are 41,216 failed-condition controls in the ARM matrix.
Another 424 controls run the conditional/Thumb words on all four ARM11 cores
with the ARM11 unimplemented-instruction diagnostic always enabled, so an
unknown no-op cannot make the supported-instruction controls pass. Total new
cases: 90,920.

The preceding sanitized core fails on SXTAB16 with NE true, flags zero and the
ARM9 diagnostic disabled: PC advances instead of entering Undefined. The final
ASan/UBSan driver passes the expanded version/condition matrix, packed arithmetic,
media multiply, control/VFP transfers, fault-register handler and external-abort
timing suites. Source/build/test, assembler, raw capture and reference hashes,
the negative binary/log and final build/replay evidence are retained under
`/tmp/3beans-arm9-undefined-probe`. The external report and instruction projects
remain unmodified.

The original-report audit also revisited physical bus faults and DMA handshakes.
The [3dbrew memory map](https://www.3dbrew.org/wiki/Memory_layout), fetched with
Firecrawl into `/tmp/3beans-physical-memory-layout.md`, does not establish what
every unmapped decode returns; a missing emulator pointer remains insufficient
evidence for adding a blanket abort. PL330 DDI0424A 2.6/4.3.3 requires real
peripheral request/acknowledgement and flush state, beyond the current level
producer interface. Generic physical decoding and that handshake work remain
open. This increment addresses the established CPU version-gating defect.
An exhaustive reserved-encoding classifier and the other outstanding report
requirements also remain open; the broader goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full app, all
five numeric-reference verifiers and the complete session/CLI suites; check
phase 94 seconds. Production binary:
`/nix/store/lx4vd2dq2nmsmpjmmymxvx757y7ap71i-3beans-unstable/bin/3beans`, SHA256
`6b232d67176a14717c10f223cd843db028ea47c24413d6b16a7eb8e6d6f5a08d`.
Sanitized app SHA256:
`fbb21c960f152e9d52d9a3f4f966dd127cbc42641b2aecf725a5737e0404cf73`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, reaching ARM9 shutdown stage 7 at frame 111.
Their logs and screenshots match each other and the accepted previous run byte
for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-arm9-undefined-probe/evidence.json` records 109 source/build/test
hashes and seventeen reference hashes, assembled words, the preceding-core
negative regression, full sanitizer/build results and both replay records.
Source and reference snapshots were verified after validation. Only documentation
changed after the build snapshot; `git diff --check` passed. The broader goal
remains active.

## PL330 peripheral completion and flush handshakes (item 5)

The remaining command audit found that DMALDP only acknowledged legacy capture,
DMASTP did not notify a receiver at all, and DMAFLUSHP merely checked its operand.
The DMA model now has an actual peripheral control path on all three engines.
Matching successful single/burst loads and stores emit the corresponding
completion type after their final synchronous data beat. Skipped conditions,
invalid operands and faulting transfers emit no completion. Existing operand,
security and transfer-length validation remains in effect.

Each interface retains one outgoing control message until the receiver accepts
it. A subsequent message that cannot be queued stalls its channel in Queue busy
(CSR state 6), retaining the completed operation's addresses and avoiding repeated
data accesses. Other channels/interfaces continue. This capacity is an explicit
functional model choice, not a measurement of the console's control-queue depth.

DMAFLUSHP invalidates the DMAC's observed status, waits for earlier outgoing
completion messages, sends flush type 2, and waits at a barrier (state 5) for the
peripheral's type-2 response. Status arriving before that response is discarded;
a new level/type/last report follows it. Concurrent flushes to one interface
serialize. An unsolicited acknowledgement or reserved request type is rejected.
The physical producer DRQ is stored separately: flush never deasserts that signal
or discards a peripheral's FIFO data. The built-in level-request bridge accepts
control messages immediately, acknowledges flush and re-reports the current
physical level. Legacy capture still retires only a fully consumed eight-line
block on transfer acknowledgement.

The core interface supports receivers that delay readiness or the flush reply.
A retained output remains stable through DMAKILL once it has been offered.
Killing a flush before it is issued cancels it and releases its interface;
killing one already issued leaves an orphan handshake that can finish without
resuming a new program reusing that channel number. Debug DMAKILL can preempt a
channel blocked on the control queue. New Core instances reset all interface
state and receiver bindings. No additional Lua control/injection API is claimed;
Lua DMA callbacks retain their existing data-access meaning.

The semantic basis is [ARM PL330 DDI0424A](https://documentation-service.arm.com/static/5e8e23bffd977155116a5342)
2.3.6 (At barrier), 2.6 (peripheral protocol), 4.3.3 (flush), 4.3.6/4.3.16
(load/store notification), and A.4 (valid/ready and message types). GBATEK's
CoreLink opcode/configuration table and the reporting firmware's DMA driver
provide console context. An [upstream QEMU source cross-check](https://github.com/qemu/qemu/blob/master/hw/dma/pl330.c), fetched with
Firecrawl into `/tmp/3beans-pl330-qemu.md`, still implements flush as a no-op;
it is not used as a semantic oracle. The instruction-test archive provides CPU
observations, not a PL330 peripheral-handshake capture, and was not substituted
for missing console measurements here. No new physical-console run is claimed.

`testCdmaPeripheralHandshake` has 160 completion-type/condition/order cases
covering every implemented channel on CDMA0, CDMA1 and XDMA, all four peripheral
load/store forms, and single/burst requests. It compares notification order with
actual DMA data-access records, verifies exact lengths, and checks mismatches.
Another 27 scenarios cover blocked completion receivers, stable held messages,
no repeated transfers, delayed flush acceptance and response, discarded stale
status, fresh post-flush status, serialized flushes, unrelated-channel progress,
kill/reuse before and after issue, flush behind a blocked completion, and failed
stores without acknowledgements. Total: 187 scenarios.

The negative control compiles the new interface storage/methods consistently
into all objects but retains the original opcode paths. Its first completed
load produces no completion message and fails the new regression. The final
ASan/UBSan driver passes all new scenarios, the full existing CDMA control/
operand/attribute matrix, peripheral routing, Y2R DMA routing and legacy capture.
The negative/positive binaries, logs, source snapshot and runners are retained
under `/tmp/3beans-dma-handshake-probe`; `evidence.json` pins emulator and
reference hashes separately. External firmware and instruction projects remain
unmodified.

Actual AXI read/write queues, MFIFO capacity, calibrated bus/handshake timing,
physical acknowledgement mux wiring, peripheral security tie-offs and
slave-side cache/protection effects remain unverified or unimplemented. The
always-ready built-in bridge does not reproduce those physical timing details.
This increment supersedes the earlier statements that completion/flush control
messages are entirely absent. The broader goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and the complete session/CLI suites; check
phase 95 seconds. Production binary:
`/nix/store/8swr7z2znwia6dqs64fprqxchp01vflk-3beans-unstable/bin/3beans`, SHA256
`7fcadbed97d22dcac5a646bcced2e7ec08ba8d76f63b40e99908377b614b8a85`.
Sanitized app SHA256:
`d51cea2f171fec887b7a744b8c0515169963b3052d6d0a6727968d4a89e51393`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending at ARM9 shutdown stage 7, frame 111.
Logs and screenshots match each other and the accepted previous run byte for
byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-dma-handshake-probe/evidence.json` pins 109 source/build/test hashes,
six protocol/reference/source hashes, the pre-integration negative control,
final sanitizer/build results and both firmware replay records. Source and
reference snapshots were rechecked after validation. Only documentation changed
after the build snapshot; `git diff --check` passed. The broader goal remains
active.

## Physical CPU address decoding (items 1, 2 and 18)

The original report's `ldr [0xF0000000]` now takes a guest data abort on
both CPU families. Previously, only individually established failing slaves
were checked; a permitted address outside those regions could still fall
through to an unmapped host access. The CPU decoder now checks the documented
physical windows independently of whether a host pointer or register handler
has been implemented. Addresses without a decoded slave return an external
abort with decode-error status 8 and ExT/SD clear. The existing null-page slave's
separate ExT qualifier, specific device faults and disabled-bank checks remain.

The windows follow the [3dbrew memory map](https://www.3dbrew.org/wiki/Memory_layout)
and [GBATEK's 3DS memory and I/O map](https://problemkaputt.de/gbatek.htm).
[ARM AXI IHI0022B](https://documentation-service.arm.com/static/5f915920f86e16515cdc3342)
7.2.4 requires an undecodable transaction to reach a default slave returning
DECERR. Together these support a documented-map functional model. This revises
the earlier disposition that left all generic physical decoding open: absence
of an emulator pointer alone remains insufficient evidence, but a documented
slave map and the interconnect's default-slave behavior provide a stronger
basis. This is an inference from the documentation, not a new console
measurement of every unused address or an undocumented mirror.

ARM11 accesses to the ARM9-private register bus (`0x10000000..0x100FFFFF`)
and ARM9 accesses to the ARM11 register bus (`0x10200000..0x17FFFFFF`) also
abort. The shared register aperture retains unknown-register diagnostics,
including unimplemented registers on otherwise accessible slaves. ARM9 TCM
selection still precedes the external bus check; MPU permission alone does
not create a physical slave. ARM11 virtual accesses are checked after
translation, preserving the virtual fault address and translated domain.
Raw physical inspection and device/DMA accesses retain their own paths.

`testPhysicalDecode` covers twelve common undecoded addresses, including the
original `0xF0000000`, plus CPU-specific low memory, private I/O and RAM holes.
Its matrix spans all five cores, ARM/Thumb state, User/System mode, low/high
vectors, byte/halfword/word reads and writes, and physical or ARM11 MMU aliases.
There are 6,960 data-fault cases, 290 prefetch cases, 145 logical-debugger
isolation checks and six accessible-but-unimplemented I/O controls: 7,401 total.
It checks exception state, PC/LR/SPSR, preserved registers and write tags,
and ARM11 DFSR/domain/WnR/FAR/WFAR/IFSR behavior. Existing MPU/TCM, device-slave,
fault-register-handler and asynchronous-abort tests also pass under ASan/UBSan.
The preceding core fails the first `0xF0000000` load by advancing instead of
entering the data-abort handler.

The full checks exposed two obsolete test assumptions, corrected explicitly.
MPU region-size controls now distinguish an allowed access that encounters an
external bus error from an MPU-denied access; outside-region cases must report
permission status 13. The strict unknown-MMIO matrix now uses shared I2S
`0x10145FFC` instead of an ARM9-private address when testing ARM11 diagnostics.
The initial failing build log is retained alongside the final successful one.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and complete session/CLI suites; check
phase 92 seconds. Production binary:
`/nix/store/81c5q2kkpz2znmy9xm0294daiwk1clgk-3beans-unstable/bin/3beans`, SHA256
`8153ad3be78f82c52f9ea6884fdd2efb0b77f579f312e075313c4e6dbb0e4c3c`.
Sanitized app SHA256:
`8231fa2501156256025aac2adf924db57723eb61d9b8e58410fc576374ae5e13`.

Both apps pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, reaching ARM9 shutdown stage 7 at frame 111.
Logs and screenshots match the accepted previous run byte for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
A separate eight-frame sample starting through the boot ROMs, without a direct
FIRM load, matches the previous production build's three sampled CPU PCs and
CPSRs exactly. Its log SHA256 is
`f7931a423718da9b63fcb42b3b6ee50a9c69c2df8be4e65a902ed610dea20c39`.
That comparison checks startup regression only; the sampled PCs remain in wait
loops and it does not demonstrate a complete system boot. The source SD remains
SHA256 `05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`
after both firmware replays and both startup samples.

`/tmp/3beans-physical-decode-probe/evidence.json` pins 110 source/build/test
hashes and seven reference hashes, the negative regression, sanitizer and full
build results, firmware replays and startup comparison. Newer corrected CPU
captures remain the fault-transport reference recorded in the preceding work;
no earlier conflicting result was promoted over them. External firmware and
instruction projects remain unmodified. Source and reference snapshots were
rechecked after validation; only documentation changed after the build snapshot.
`git diff --check` passed.

Undocumented mirrors, fine decode within the broad I/O aperture, complete
multi-access partial effects, device/DMA bus-error transport and calibrated bus
timing remain open. This increment does not claim those behaviors or complete
CPU conformance. The broader goal remains active.

## Undefined miscellaneous transfers and Thumb BLX suffixes (item 3)

A further decoder audit found that implemented transfer handlers still accepted
encodings requiring Undefined exceptions. Odd-register LDRD/STRD pairs could
load or store two registers; Rd=15 instead silently advanced. Thumb BLX accepted
an odd suffix by rounding its branch target down, changing LR and instruction
state. ARM9 also executed the reserved P=0,W=1 forms of addressing mode 3.
These paths bypassed the unknown-instruction policy entirely.

Conditional ARM execution now checks miscellaneous-transfer encodings after the
condition succeeds and before operand/address handling. Odd LDRD/STRD pairs
raise Undefined on both CPU types; ARM9 rejects P=0,W=1 for LDRH, STRH, LDRSB,
LDRSH, LDRD and STRD. ARM11 retains its measured ordinary post-indexed aliases
for that field combination, without forcing User access. A Thumb BLX suffix
with bit 0 set traps before changing LR or CPSR.T. An already executed prefix
keeps its intermediate LR in the source mode; Undefined entry saves the suffix's
return address and Thumb state. Diagnostic skipping cannot suppress these traps.

[ARM DDI0100I](https://www.bitsavers.org/components/arm/ARM_Architecture_Reference_Manual_Rev_I_200507.pdf)
A4.1.26/102 names odd LDRD/STRD destinations Undefined, although its operation
pseudocode calls them UNPREDICTABLE. DDI0100E's LDRD/STRD operations require
Undefined. DDI0100I A7.1.17 explicitly makes an odd Thumb BLX suffix Undefined.
[GBATEK](https://problemkaputt.de/gbatek.htm) also specifies even doubleword
register pairs. The original instruction project's `docs/REFERENCES.md` gives
the architecture references used for CPU-specific interpretation.

The corrected newest paired console captures `261020-214209`/`261020-214800`,
build `7e4d611e75e1`, corroborate the behavior: ARM_FIELD_CENSUS covers odd
pair registers r1-r13 and addressing fields, LS_HALF_DUAL locates the exceptions at
the access, and SBZ_TWINS distinguishes ARM9 rejection from ARM11 post-indexed
aliases. All sixteen inspected canonical logs (four families on two CPU types
in two runs) match between the pair. Expanding the Thumb census's consecutive
halfword ranges verifies Undefined for every one of the 1,024 odd suffixes on
each CPU type. These are archived console results, not new console runs. The
architecture leaves the P=0,W=1 miscellaneous-transfer forms UNPREDICTABLE;
modeling their measured CPU-specific behavior does not reclassify that space
as architecturally defined.

`testExtraTransferEncodings` has 59,904 rejected-or-condition-skipped cases,
576 bad-address priority controls and 3,648 valid scalar/even-pair controls.
It spans every P/U/I/W combination, odd pair registers through r15, all five
cores, both diagnostic settings, low/high vectors and User/FIQ/System banks.
The valid controls exercise all six transfer kinds, signs/extensions, exact
memory bytes and writeback. Bad-address cases require Undefined before bus or
ARM11 strict-alignment faults. Tests preserve source banks, memory/write tags,
and ARM11 fault-register markers.

`testThumbBlxSuffixEncodings` has 82,560 cases: every suffix halfword on each
core under both diagnostic policies, low/high vectors and User/System mode,
plus complete pairs using positive and negative prefixes and suffixes at both
halfword positions. Valid suffixes must branch, link and enter ARM state;
invalid ones must save the right Undefined context and preserve source LR.
Total new cases: 146,688. The existing ASan/UBSan ARM9 extension matrix,
ordinary/exclusive alignment, control/VFP transfers, fault-register handler
and asynchronous-abort tests also pass.

The preceding core fails the first odd LDRD case (`E00410D5`, ARM11 User mode,
skipping enabled) by advancing, and separately fails the odd Thumb BLX suffix
matrix. Negative binaries/logs, snapshots, focused sanitizer evidence and
replay runners are retained in `/tmp/3beans-transfer-undefined-probe`.
The external firmware and instruction projects remain unmodified. General
reserved-encoding classification, broader alignment/monitor behavior and
multi-access partial effects remain open; this increment does not establish
complete CPU conformance. The broader goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and complete session/CLI suites; check
phase 94 seconds. Production binary:
`/nix/store/5iwfxz7803wq0m65jl8nwlnx8iprjzpj-3beans-unstable/bin/3beans`, SHA256
`1f416e920bdbaa35869653c0a1d1c3b0d01990add6d49574ed6d29b2d0e88636`.
Sanitized app SHA256:
`6e6331ae61352be9d3ec636d83dd3f4e5c4a2f4309821230e872df00e883edd4`.

Both applications pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending at ARM9 shutdown stage 7, frame 111.
Their logs and screenshots match each other and the accepted previous replay
byte for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-transfer-undefined-probe/evidence.json` pins 110 source/build/test
hashes and 27 architecture/reference/capture hashes, negative regressions,
final sanitizer/build results and both firmware replays. Source and reference
snapshots were rechecked after validation. Only documentation changed after
the build snapshot; `git diff --check` passed. The broader goal remains active.

## Banked doubleword transfers and return-state sources (items 1-3 and 18)

Doubleword transfers previously indexed the second register as `op0[1]` in
host storage. Architectural register numbers do not imply adjacent host
storage across r12/SP or banked LR/PC. In exception modes this could read or
write a different bank. Pre-indexed LDRD also calculated its second address
through a base register that the first load might have overwritten; STRD could
store an updated base instead of its original source value.

LDRD/STRD now select each architectural register pointer independently, retain
the computed addresses and snapshot store operands before writeback. ARM9
LDRD loads its first register, writes back, then loads the second; ARM11's
loaded values win when the base overlaps either destination. The measured r14
pair loads LR and ignores its PC destination on ARM11; ARM9 branches through
the second word. STRD's PC word is instruction + 8 on ARM11 and + 12 on ARM9.
ARM11 LDREXD/STREXD use the same bank-aware selection, reject odd pairs before
address/alignment checks and follow the captured r14 behavior. Completed r14
LDREXD still establishes the ordinary doubleword reservation.

SRS previously fabricated a zero SPSR in User/System mode and could use another
mode's banked stack. It now raises Undefined when no SPSR exists. RFE in User
mode also raises Undefined before reading its frame. A successful RFE reads
both words in the original mode and byte order, applies writeback to that
mode's original base register, forces CPSR.M[4] to one and then restores PC and
status. SRS snapshots LR/SPSR and its target stack before the two writes;
writeback follows successful completion. The common addressing logic also
removes an exhaustive-switch compiler warning without adding a fallback path.

The architectural basis is [ARM DDI0100I](https://www.bitsavers.org/components/arm/ARM_Architecture_Reference_Manual_Rev_I_200507.pdf)
A4.1.26/102 (LDRD/STRD), A4.1.59/90 (RFE/SRS), and A2.6.6 (aborted
instructions), alongside the original instruction project's architecture
references. [GBATEK](https://problemkaputt.de/gbatek.htm) describes the
register-pair and writeback restrictions; the [3dbrew memory map](https://www.3dbrew.org/wiki/Memory_layout)
provides the RAM context for the regression arenas. Restricted overlap/r14
forms are UNPREDICTABLE in the architecture, so the model follows the console
observations rather than presenting those outcomes as architectural guarantees.

The newer corrected paired runs `261020-214209`/`261020-214800`, build
`7e4d611e75e1`, agree in all ten inspected canonical logs. LS_HALF_DUAL on both
CPU types records the differing writeback and PC words; ARM11 LS_UNPRED records
odd exclusive pairs, r14 transfers and successful STREXD; SRS_RFE records
System-mode SRS taking Undefined and defined return frames; PSR_EDGE records
M[4] forced to one on RFE, including the actual privilege after returning.
Only System-mode SRS was directly observed without an SPSR in these records.
Undefined for the User SRS/RFE forms is an allowed model choice for their
architecturally UNPREDICTABLE behavior and prevents privilege/bank exposure;
it is not claimed as a new User-mode console measurement. No new physical
console run was performed, and the external projects remain unmodified.

The new regressions contain:

- 37,632 SRS/RFE bank cases: all seven standard source modes, all target banks,
  both instruction policies, four address forms, writeback, source byte order,
  ARM/Thumb returns, preserved frames and M[4] restoration.
- 86,240 ordinary doubleword cases: representative pairs at r0, r8, r12 and r14,
  all standard modes, each P/U/I/W shape the CPU accepts, base overlap with
  either pair member, exact store bytes, source-bank preservation and failed
  conditions. Other banks are checked independently after each instruction.
- 16,128 exclusive pair cases plus 896 follow-up reservation controls: odd and
  even pairs, open/held monitors, invalid-address priority, source/status
  preservation, byte order and banked LR/PC behavior.
- 10,200 first/second-word abort cases for LDRD, STRD, SRS and RFE, including
  overlapping/banked bases, ARM11 translation/permission faults, ARM9 MPU
  faults and source byte order. They check partial first-register/store effects,
  restored bases, the faulting word, fault-register context and unchanged
  protected backing bytes. This does not establish all physical multi-access
  ordering or partial effects for every exceptional operand combination.

Total new cases: 151,096. The preceding sanitized core fails each new group:
User RFE executes a CPSR return instead of taking Undefined; overlapping
ordinary transfers return an incorrect register result; invalid exclusive
pairs execute. The final ASan/UBSan run passes all new cases plus the existing
return-state/block/alignment/event, ARM9 extension, miscellaneous-transfer,
endianness and fault-register suites. Negative binaries, logs and original
source snapshots are retained under `/tmp/3beans-banked-state-probe`.

General reserved-mode behavior, other architectural Undefined spaces,
unaligned legacy layouts, monitor attributes, calibrated bus timing and the
remaining report requirements stay open. This increment does not claim complete
instruction conformance. The broader goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and complete session/CLI suites; check
phase 104 seconds. Production binary:
`/nix/store/mpd96rqrzfvnigs7aq6s3qrbad4mbg5b-3beans-unstable/bin/3beans`, SHA256
`a4bd44f79a2b7b0ffe0ef00f6ef05f98770e47e694470f44646cd17d9b2cfd99`.
Sanitized app SHA256:
`abc2f14fa1c07b88970f44ff2fbaf2e78aa848d89889a2a73d766eeab53f6b75`.

Both applications pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, reaching ARM9 shutdown stage 7 at frame 111.
Logs and screenshots match each other and the accepted previous replay byte
for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-banked-state-probe/evidence.json` pins 110 source/build/test hashes
and 22 architecture/reference/capture hashes, the three preceding-core negative
regressions, initial and expanded sanitizer results, full build results and
both firmware replays. Source and reference snapshots were rechecked after
validation. Only documentation changed after the build snapshot;
`git diff --check` passed. The broader goal remains active.

## Memory-type dependent scalar alignment (items 1, 2 and 18)

The scalar access path checked SCTLR.A but otherwise permitted unaligned
halfword/word accesses on every ARM11 memory type. It also split boundary
accesses into bytes before consulting the mapping. With U=1,A=0 this let Device
and Strongly Ordered accesses complete, or partially write, where MPCore takes
an alignment abort. MMU-off RAM was effectively treated as though it were
Normal in two older synthetic fixtures.

The shared data-alignment check now rejects those accesses before byte splitting
or target memory access. SCTLR.A still faults before translation; the U=1,A=0
path resolves the cached mapping's type and current TEX remapping controls
before permissions and the data transaction. Byte accesses and naturally
aligned controls remain valid. Faults report status 1 with the original address,
correct WnR, unchanged destinations/memory, and the existing exception/WFAR
context. Instruction fetch, ARM9 alignment behavior and debugger fault isolation
retain their separate paths.

MMU-off data uses the documented shared Strongly Ordered default regardless of
C. TRE can remap that default through PRRR/NMRR slot zero. That resulting type
is also supplied to the existing external-abort precision model. This keeps
physical default/remapped accesses consistent with mapped accesses; it does not
add cache contents or calibrated bus timing.

The basis is [ARM11 MPCore DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
4.2.4-4.2.6 and Table 4-3, Table 3-39 (default regions before remapping), 5.2
(disabling the MMU), and the existing PRRR/NMRR descriptions. The original
instruction project's `docs/REFERENCES.md` identifies the ARMv6 rules and
processor-specific qualification. [GBATEK](https://problemkaputt.de/gbatek.htm)
and the [3dbrew memory map](https://www.3dbrew.org/wiki/Memory_layout) supply
the console memory/register context; the processor manual supplies this
memory-type restriction.

The corrected newest paired captures `261020-214209`/`261020-214800`, build
`7e4d611e75e1`, agree in the eight inspected canonical MEM_ATTR, MMU_EXTRA,
ALIGN_UA and ENDIAN_SETEND logs. MEM_ATTR records alignment status 01 for LDR,
LDRH and STR on Strongly Ordered and both Device types, while corresponding
Normal accesses complete. MMU_EXTRA records remapped memory types. The
MMU-off default/remapping behavior here is based on the processor documentation,
not a newly measured console case. No new physical-console run is claimed.

`testMemoryTypeAlignment` checks 96,768 mapped cases and 13,824 MMU-off cases:
110,592 total. It covers all four ARM11 cores, seven canonical TEX/C/B types,
section/small-page mappings, native/Device/Normal remapping, strict and U=1
alignment, ARM/Thumb, User/System, both data byte orders, byte/halfword/word
loads and stores, and offsets including 1 KiB and 4 KiB boundaries. MMU-off
controls additionally vary C. Failed accesses preserve both relevant memory
tags, guard bytes and destinations; successful controls check exact values and
store bytes, and all paths check fault-register isolation/context.

The strict-alignment and endianness fixtures now explicitly establish Normal
identity mappings where they require byte-exact unaligned accesses, rather than
assuming MMU-off RAM is Normal. Their existing value, byte-order and fault
assertions remain. The preceding core fails the new regression's first
unaligned Strongly Ordered LDRH (`E1D200B0`, address `50000001`, U=1,A=0) by
advancing. The final ASan/UBSan driver passes the new matrix plus the existing
strict/endian/TEX/PAR, SWP/VFP/block/exclusive alignment, pending external-abort
and physical-decode suites.

A separate sanitized 64-case integration probe checks the MMU-off default and
Device/Normal-NC/Normal-WB remappings on all cores, with C off/on and reads/
writes to a physical address outside the published memory map. It verifies precise
SO errors, held imprecise errors, DSB/CPSIE-A delivery, FAR/WFAR preservation,
and writeback-linefill WnR. Its source, link command, binary and passing log
are retained with the other evidence under
`/tmp/3beans-memory-type-alignment-probe`. It is an additional integration
check, separate from the persistent session-test count above.

Legacy U=0 layouts, PC-load corner cases, accesses spanning different memory
types (architecturally UNPREDICTABLE), complete partial effects and calibrated
transactions remain open. External firmware/instruction projects remain
unmodified. The broader goal remains active.

Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and complete session/CLI suites; check
phase 100 seconds. Production binary:
`/nix/store/xcbnqalnj9mby13n03c6vf9hzh36a20k-3beans-unstable/bin/3beans`, SHA256
`70395242f65d1a1318d97a571f139e0ef2e3059fb66ab0ead20dd821e8872fde`.
Sanitized app SHA256:
`69aac0751f0a3f5ceca6a27e64ab3783392df08161f6ae378e661f94736812ad`.

Both applications pass the saved unmodified `cfef813a` FIRM's
boot/settings/touch/POWER replay, ending at ARM9 shutdown stage 7, frame 111.
Their logs and screenshots match each other and the accepted previous replay
byte for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-memory-type-alignment-probe/evidence.json` pins 110 source/build/
test hashes and 21 architecture/reference/capture hashes, the preceding-core
negative regression, final sanitizer/build results, separate default-attribute
abort probe and both firmware replays. Source and reference snapshots were
rechecked after validation. Only documentation changed after the build snapshot;
`git diff --check` passed. The broader goal remains active.


## Coprocessor Undefined traps and VFP illegal-instruction context (2026-10-28)

Item 3's diagnostic skip policy no longer suppresses the known architectural
Undefined cases in the coprocessor dispatch paths. Both CPU types reject absent
CP0-CP9/CP12/CP13, CP14/CP15 MRRC, and CP15 CDP/LDC/STC/MCRR. ARM9 continues to
reject all CP10/CP11 accesses and every CP14 MRC/User-mode CP15 register access.
ARM11 also rejects unconditional VFP forms. The guard runs after ordinary ARM
condition checks and before coprocessor dispatch or operand-memory accesses.

All fourteen VFP transfer/memory/arithmetic fallback results now enter Undefined
rather than consulting diagnostic skipping. The VFPv2 decoder implements the
allocated operations in these families; rejected slots are reserved encodings,
not an omitted supported arithmetic family. Reserved CDP primary/extension slots
are rejected before the precise IXE path, preserving FPEXC, FPSCR, FPINST,
FPINST2 and payload registers. An outstanding EX remains set; an illegal slot
with EX clear does not set it. Existing enable/privilege exceptions raised inside
recognized VFP handlers still enter exactly once. Remaining unimplemented CP14
debug operations and generic unknown integer decodes retain diagnostic policy;
this increment does not establish complete classification of the entire ISA.

The basis is DDI0100I C3.1, Tables C3-1/C3-2 and the VFPv2 transfer encodings,
plus [ARM11 MPCore DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
3.1.1 (CP15 instruction classes) and 20.3.1 (illegal VFP instructions and EX).
The original instruction project's `docs/REFERENCES.md` supplies the processor
and architecture reference context. The corrected newest paired captures
`261020-214209`/`261020-214800`, build `7e4d611e75e1`, are byte-identical in the
four inspected families: both CPUs' COPROC_CENSUS and ARM11 CP14_CENSUS and
VFP_TRAPS. The census records absent coprocessors and every CP14/CP15 MRRC as
UND, with non-excluded unconditional coprocessor forms also UND. CP14 writes
and several VFP write/arithmetic forms are excluded in that census; their
architectural classification here is documentation-based. No new physical run
or coverage of the excluded hardware cases is claimed.

`testCoprocessorUndefinedPolicies` passes 691,704 cases: all five modeled CPUs,
all four diagnostic selections, User/System, low/high vectors distributed by
CPU, ordinary executing/failed conditions and unconditional forms. It samples
the census's 448-entry family/field pattern per absent CP and the known
Undefined internal-coprocessor families, checking operand/base/memory isolation
and exact exception state. `testVfpUndefinedDecodes` passes 56,064 cases over
146 reserved encodings, all four ARM11 cores, trap/skip, User/System, EN/EX/IXE
combinations and three condition controls. It checks all 32 payload words and
the complete exposed floating-point exception context. Together: 747,768 new
persistent cases. The existing mixed unhandled-policy fixture now expects
architectural coprocessor traps independently of its skip mask while retaining
CP14 diagnostic and accepted-cache-stub controls.

The preceding core fails the first new census case: CP0 MRC `EE102010` on
ARM11A with both diagnostic traps disabled advances rather than entering UND.
A separate CLI probe of the preceding production executable also reproduces a
skipped reserved VFP transfer, skipped CP14 MRRC and illegal CDP setting EX when
IXE is enabled. Final ASan/UBSan validation passes both new matrices plus the
existing unhandled/ARM9-coprocessor, VFP transfer, IXE, exception-context,
comparison-exception and hardware-conversion suites. Evidence and baseline
snapshots are retained under `/tmp/3beans-coprocessor-undefined-probe`.

The sanitized application also passes the unmodified saved FIRM's
boot/settings/touch/POWER replay, ending at ARM9 stage 7, frame 111. Its log and
screenshot match the accepted preceding replay byte for byte.


Final validation: `nix build path:. -L --keep-failed` passed the full application,
all five numeric-reference verifiers and complete session/CLI suites; check
phase 106 seconds. Production binary:
`/nix/store/jks71nv7sskwy4wdkck0l7n08nqwgj02-3beans-unstable/bin/3beans`, SHA256
`9cc6e4c9245067310cda2e0bbbcd3c792fad5c351c6e2076e950fa483160c15b`.
Sanitized app SHA256:
`70a7bd8e3c4d526e3c0c639bad4f46187312c20cb0500ad086e116a857b81fbc`.

The production application also passes the same unmodified FIRM replay.
Both logs retain SHA256 `778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`,
and both screenshots retain SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD remains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`/tmp/3beans-coprocessor-undefined-probe/evidence.json` pins 110 source/build/test
hashes and 16 architecture/reference/capture hashes, the preceding-core negative
regression, additional preceding-production CLI probes, final sanitizer/build
results and both firmware replays. Source and reference snapshots were verified
after validation; only documentation changed after the build snapshot.
The broader goal remains active, including classification of other primary
fallback decodes and the previously recorded memory/cache/timing limits.


## Primary Undefined decoding, Thumb hints and hardware field aliases (2026-10-28)

The remaining primary integer fallback decodes now raise Undefined independently
of diagnostic skipping. This closes the generic `unkArm`/`unkThumb` bypass in
item 3. Diagnostic handling remains explicit for unimplemented operations on
present internal coprocessors, including the remaining unconditional CP14
classes; those classes are not declared fully classified by this increment.
The CLI policy regression now uses the present ARM11 CP14 DIDR access instead
of an architecturally unallocated integer opcode. That same CP14 MRC always
traps on ARM9, with all argument-selection/reset checks retained.

The prerequisite decoder corrections are in place:

- ARM11 Thumb BF20/BF30/BF40 execute WFE/WFI/SEV through the existing wait/event
  machinery. Other BFxx values, including BF00 and BF10, remain Undefined;
  ARM9 rejects the entire row. Unallocated ARM hint values execute NOP.
- BXJ ignores SBO bits 19:8, like BX/BLX. Packed arithmetic ignores SBO bits
  11:8. Thumb CPS ignores bit 3.
- ARM11 F10xxxxx decodes CPS/SETEND with bit 5 clear and rejects bit 5 set;
  imod=00/mmod=0 selects SETEND with E from bit 9, ignoring bit 16 and other
  SBZ fields. This follows the field census, including its documented
  UNPREDICTABLE combinations. Other unassigned-mode behavior remains open.
- CLREX accepts the measured ignored SBO/SBZ fields and clears the local
  exclusive monitor. Reserved PLD shapes now trap before prefetch processing;
  valid register PLD requires an immediate shift, and ARM9 additionally accepts
  the measured P=0 shapes. ARM9's cond=1111 BKPT shape takes its observed
  prefetch-abort route, while ARM11 raises Undefined.

Primary references: DDI0100I A3.16/A6.8 and the CPS/SETEND/PLD instruction
encodings, [DDI0360F](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2)
1.2 (MPCore's Thumb WFI extension), and
[DDI0406C Table 5.13](https://developer.arm.com/documentation/ddi0406/c/Application-Level-Architecture/ARM-Instruction-Set-Encoding/Data-processing-and-miscellaneous-instructions/MSR--immediate---and-hints?lang=en)
(ARM v6K hints and unallocated-hint NOP behavior). Generic architecture tables
and the processor manual disagree over the Thumb hint row; the implementation
follows the actual processor's measured extensions rather than enabling the
later architecture's entire hint allocation. The original Crucible project's
`docs/REFERENCES.md` supplies the architecture context.

Newest corrected paired runs `261020-214209` and `261020-214800`, build
`7e4d611e75e1`, supplied the oracle. All 16 inspected ARM/Thumb census tables
(two CPUs, User/System, two register presets) match byte for byte between the
runs. The old primary tables had 235 ARM fallback words, all measured UND on
both CPUs; the exhaustive 16-bit Thumb sweep had 2304 fallback words, all UND
except BF20/BF30/BF40 on ARM11. Their exception classes agree across modes and
presets. `tests/fixtures/primary-decode.h` records those independent hardware
classes, plus the 1024 PLD field-census outcomes for each CPU.

The inspected HINTS_EXTRA, SBZ_TWINS, ARM_FIELD_CENSUS and ARM_CENSUS logs and
PMU_TIMING also match between the newest pair. The latest PMU_TIMING cases
63-66 show BF20 waiting with an empty event register, BF40 causing immediate
return from a following WFE, and BF30 waiting for an interrupt. Those current
case numbers supersede the older 60-63 numbering in the hint observation
summary. No new physical-console run is claimed, and no cycle calibration is
inferred from these wait classifications.

New regressions check every primary fallback Thumb word, the ARM fallback
census words with executing/failed conditions, all four diagnostic selections,
all CPUs, User/System, distributed high/low vectors, precise exception context
and operand preservation. Separate matrices check all 256 ARM hint immediate
values and all 256 BFxx words, event presence/consumption, 32 Thumb wait/IRQ
mask/return-state cases, the CPS/PLD field space, BXJ/CLREX field variants and
canonical-versus-SBO packed arithmetic. The existing return-event matrix now
also checks Thumb SEV's broadcast, waking and single-consumption behavior.

The preceding production executable reproduces valid Thumb WFE and reserved
ARM hint FF trapping by default, primary Undefined ARM/Thumb instructions
being skipped in diagnostic mode, and a reserved ARM11 P=0 PLD shape completing.
The new sanitized run first passed primary/hint/wake checks, then exposed an
existing signed-shift error while packing halfwords in SADD16. SADD16, SSUB16
and USUB16 now convert the upper result to unsigned before shifting; the
regressions are retained without weakening sanitizer checks. A final
architecture check (DDI0100I B3.2.1) also closes every unconditional CP15 form,
including MRC2/MCR2, with 10,240 extra executing-condition cases across CPUs,
privilege modes and policy masks. These are documentation-based cases; the
hardware coprocessor census excludes those CP15 read/write families.

Baseline snapshots, the independent census evidence, build commands and
validation artifacts are under `/tmp/3beans-primary-decode-probe`.

Final validation passes 253,826 new persistent cases: 110,984 primary Undefined,
61,440 hint, 32 Thumb wait/IRQ, 71,130 field-alias/PLD/BKPT cases, plus 10,240
new unconditional CP15 cases. The existing return-event matrix adds eight
Thumb SEV broadcast/consumption cases. ASan/UBSan also passes the existing
unhandled-policy, control/VFP transfer, return-event, interrupt-wait,
coprocessor, VFP-reserved and ARM9 extension suites.

`nix build path:. -L --keep-failed` passed the application, all five numeric
reference verifiers and complete session/CLI suites; check phase 111 seconds.
Production binary:
`/nix/store/dh6j2qfhvh243mrmssbisj65icb4d0cr-3beans-unstable/bin/3beans`, SHA256
`61b178ce1f771c106583415013caa26b660b0b38edbfca8f46017166614133f0`.
Sanitized app SHA256:
`40a2eddb45ff2d50ca51410177fc7d1c5e95221a5bdf12c90dea079df41099f1`.

Both final applications pass the unmodified saved FIRM's boot/settings/touch/
POWER replay, ending at ARM9 stage 7, frame 111. The logs and screenshots match
each other and the accepted preceding replay byte for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD retains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

Eight frame-boundary PC/CPSR samples for ARM9 and ARM11A/B also match the
preceding production executable in both final applications. This is a bounded
early boot-ROM regression check, not proof of complete boot-ROM fidelity.

`evidence.json` pins 111 source/build/test files and 61 reference files, the
preceding-production negative probes, the sanitizer-discovered signed shift,
final focused/full-build results, both FIRM replays and bounded boot-ROM samples.
Source and reference hashes were rechecked after validation. Only documentation
changed after the final build snapshot; `git diff --check` passed.

The broader native 3DS goal remains active. Remaining CP14 classification and
the recorded native memory/cache/peripheral/timing limits still need work.
GBA mode remains a stretch goal under the user's 2026-10-28 scope decision;
GBA execution, memory handoff and video conversion do not block primary
completion.



## Conditional CP14 read classification (2026-10-28)

Item 3's opt-in diagnostic skipping no longer suppresses reserved ARM11 CP14
MRC reads. In the currently modeled debug-disabled state, debug opcode1=0
permits only DIDR/DSCR/DTR; the full console census additionally identifies a
privileged opcode1=1/c0 bank and four Jazelle registers, with only JIDR readable
in User mode. The other conditional read encodings now raise Undefined before
coprocessor dispatch, independently of the selected diagnostic mask. Failed ARM
conditions still skip. The accepted hardware operations retain the existing
unimplemented-operation diagnostic behavior. ARM9 still rejects all CP14 MRC.

The basis is DDI0360F 12.3.1, 12.5.1 and Tables 12-13/12-14, DDI0100I A2.10.5,
and the corrected newest full `CP14_CENSUS-SYS.log` files for ARM11/ARM9 from
paired runs `261020-214209`/`261020-214800`, build `7e4d611e75e1`. An independent
parser expands the reported ranges into all 16,384 instruction-field entries
for each mode and CPU. Every class agrees between the pair: ARM11 completes
135 privileged and four User read encodings, while ARM9 completes none. The
fixture `tests/fixtures/cp14-read-decode.h` records those measured class indices.
The full logs include the nondeterministic DSCR/Jazelle rows removed by the
canonical log filter; their classes are used, their values are not treated as
fixed reset constants. The external report and instruction projects remain
unmodified. No new physical-console test is claimed.

`testCp14ReadDecode` checks 1,310,720 cases: the complete field space, all five
modeled CPUs, User/System, all four diagnostic selections, executing/failed ARM
conditions and distributed low/high vectors. It verifies destination and other
operand preservation, exact CPSR/SPSR/LR state, all ARM11 fault-register markers
and retained VFP exceptional state. The preceding production executable skips
the three representative reserved read encodings in the saved CLI negative
probe. ASan/UBSan passes the complete new matrix plus the existing unhandled,
absent/internal-coprocessor, reserved-VFP, primary Undefined, hint and Thumb wait
suites.

The initial full build hit the existing 30-second host watchdog for the native
session suite after passing the new decode matrices. Its log is retained as a
failed validation attempt. The exhaustive suite now has a bounded 120-second
host watchdog and reports elapsed runtime; all guest-script timeout checks and
all correctness assertions remain unchanged. This is a harness runtime budget
adjustment for the expanded matrices, not a waived failed assertion.

This increment classifies conditional CP14 reads only. Debug-monitor execution,
CP14 writes/other instruction classes and configuration-state effects remain
separate unimplemented work; the classification does not pretend that those
features now exist. Validation artifacts and baseline snapshots are under
`/tmp/3beans-cp14-read-decode-probe`.

Final validation: `nix build path:. -L --keep-failed` passed the application,
all five numeric-reference verifiers and complete session/CLI suites; native
session suite 31.64 seconds, total check phase 109 seconds. Production binary:
`/nix/store/z9a8pd08agija2q9y8k39421iv99qz54-3beans-unstable/bin/3beans`, SHA256
`212b53ad4aba863306946068fbdf162ba6c1fa571192aaeaa19277a201c19fe9`.
Sanitized app SHA256:
`c1fa328c5d91fdc6b54fb6ba77b4c2e62e1784942825e2b9d97225409152111c`.

Both final applications pass the unmodified saved FIRM's boot/settings/touch/
POWER replay, ending at ARM9 stage 7, frame 111. Both logs and screenshots match
the accepted preceding replay byte for byte: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The source SD retains SHA256
`05bf7b3e3bca571bbb14421c5e83912c44adb2f0fa16296894b8ad5c3a18d238`.

`evidence.json` pins 112 source/build/test files and 11 reference files, the
independently parsed complete read classes, preceding-production negative
probes, sanitizer results, the initial host-watchdog failure, measured final
suite runtime, full build and both FIRM replays. C++ sources/fixtures were
unchanged by the Python harness watchdog adjustment. Source/reference hashes
were rechecked; documentation alone changed after the final build snapshot.
`git diff --check` passed. Native requirements closure remains active, including
other CP14 classes, SD physical card-state behavior and the final report audit;
GBA mode remains stretch work.



## Physical SD slot state and cancellation (2026-10-28)

Item 17's native card-state observation now has explicit physical inputs.
`emu:getSdCardState()` returns a fresh `{inserted, writeProtected}` table;
`emu:setSdCardState(inserted, writeProtected)` requires two booleans and works
from ordinary Lua callbacks. Both hosts see the same slot. State persists across
machine reset and stop/start in the session without changing saved settings.
Insertion without an open SD image fails atomically. Missing optional images
start absent, correcting the preceding production's fixed `0xA0` status and
successful CMD8 response without an image.

The lock tab is a host sensor, not a card-internal write prohibition. STATUS
bit 7 reports unlocked-and-connected; bit 5 is qualified presence. Bits 3/4
latch removal/insertion independently of those read-only inputs, even with the
NAND port selected. Each host qualifies a runtime insertion using its option
counter (codes 0–14: `1024 << code` HCLK; code 15: 256 HCLK; HCLK=master/4).
The default takes about 250 ms of emulated time. Reset holds qualification;
changing the option restarts a pending counter; removal cancels it. Initial
configured images start already qualified to preserve the existing boot
contract; this does not claim a simulated power-on insertion sequence.

The STATUS IRQ domain now generates an aggregate rising edge, rather than a
new IRQ for every event while another unmasked event remains asserted. Masking
all asserted events then unmasking can retrigger. FIFO32 keeps its separate
edge domain. eMMC's fixed, nonremovable presence/write-protect inputs and the
extended mask's fixed bits have native MMIO readback, including byte lanes.
No additional GPIO/MCU wiring is inferred from undocumented signals.

Removal cancels only active SD block jobs on both hosts, preserving completed
blocks and already-prefetched FIFO data. It withdraws DRQ before a queued NDMA
batch can execute. Changing the selected port after dispatch cannot redirect
cancellation; eMMC transfers continue independently. The SD card's negotiation
state resets with physical removal. Absent response-bearing commands time out
without dispatch or response changes; no-response commands complete. Absence
leaves the next-response injected fault pending. Ignoring the mechanical lock
input still permits a raw card write, independently of copy-on-write storage.

Primary references: [3dbrew EMMC registers](https://www.3dbrew.org/wiki/EMMC_Registers),
[GBATEK TMIO status/counter description](https://problemkaputt.de/gbatek.htm#dsisdmmcioportsinterruptstatus),
and section 4.3.6 of the SD Association's
[Physical Layer Simplified Specification 2.00](https://www.sdcard.org/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver2.00.pdf).
The fetched GPIO register reference supplies no documented extra SD pin.
These are documentation-grounded changes and synthetic emulator tests, not a
claim of fresh measurements on console hardware.

Focused ASan/UBSan validation passes 68 signal cases and 28 transfer cases:
both models, every counter code, both lock positions, both hosts, byte/word
acknowledgement and masks, reset/reconfiguration/cancellation, absent transport
and fault preservation, FIFO16/FIFO32, reads/writes, SD/eMMC isolation,
first-block preservation and pending NDMA withdrawal. Cold-read, scheduler
callback cancellation and NDMA request/timer controls also pass. The Lua API
probe passes argument validation, fresh-table isolation, callback control,
reset/stop-start persistence and a raw write/read with the lock tab asserted.
All card-state writes use copy-on-write and verify unchanged backing bytes.

Two failed focused attempts exposed a test harness assumption: direct
`Core::runFrame()` can host-yield before frame completion. This test now disables
host quantum yielding before checking full-frame qualification deadlines. A
third run passed all new cases but the cold-read control used the inherited
all-zero fixture instead of its expected `0x1111`; an isolated matching fixture
then passed every focused control. Failed logs are retained in the evidence.

Artifacts and source/reference hashes:
`/tmp/3beans-sd-card-state-probe/evidence.json`. This includes the preceding
production's absent-image negative control, build helpers, isolated fixtures,
focused sanitizer output and the saved boot/settings/touch/POWER replay.
Switch bounce, partial insertion, replacement image paths, card-internal write
protection and serial electrical/baud timing remain outside this model.
Remaining CP14 classes and the final native requirements audit stay active;
GBA mode remains a stretch goal.

Full validation: `nix build path:. -L --keep-failed` exits 0. All five numeric
reference verifiers and both session/CLI suites pass; native session tests took
35.32 seconds, and the complete check phase took 1 minute 59 seconds. The CLI
suite also checks absent-image startup, failed-insertion atomicity, script
state persistence and unchanged backing-file bytes. Build log:
`/tmp/3beans-sd-card-state-probe/nix-build.log`.
Production executable:
`/nix/store/rhip7fv6sqvvmd94v9mpdrdny0ipwzlx-3beans-unstable/bin/3beans`, SHA-256
`a9c89cef878c34724ed0e61fdeb76607fa003c11643d6e211dd551d2a73ec5fd`.

Both sanitized and production saved-payload replays reach settings, lower and
raise luminance by touch, and finish guest POWER shutdown at ARM9 stage 7 /
frame 111. Their logs and screenshot match the preceding accepted results:
log `778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`,
screenshot `f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
The real SD image and FIRM input hashes remain unchanged. Evidence pins 113
source/build/test files and nine references; documentation is pinned separately
after validation. `git diff --check` passes. This closes the identified native
SD physical-state gap, not the broader primary goal.


## Other CP14 Undefined classes and hardware test requests (2026-10-28)

The diagnostic skip option no longer suppresses the documented Undefined CP14
CDP, MCRR and unconditional instruction classes. ARM9 rejects CP14 LDC/STC;
ARM11 accepts only the ordinary, non-long DTR transfer target at CRd=c5 into
its existing unimplemented-operation policy. Reserved targets, long transfers
and the two-register extension take Undefined before address generation, even
with a faulting base address. Failed conditional instructions still skip.

With ARM11 debug disabled and User DCC access enabled, opcode1=0 MCR now permits
only privileged DSCR writes and DTR writes in either mode to retain diagnostic
handling. Reserved/read-only debug writes and User DSCR writes always fault.
User writes to Jazelle ID and OS control also fault. The complete prior
conditional MRC classification is retained. This does not implement DTR
communication, writable DSCR state, debug monitors or Jazelle execution.

The new classifications use DDI0360F 12.5.1 and Table 12-13, DDI0100I A2.10.5,
and ARM's [DDI0379A baseline CP14 interface](https://developer.arm.com/documentation/ddi0379/a/Debug-Register-Interfaces/Coprocessor-interface/Baseline-CP14-interface)
and [ARMv6 extended interface](https://support.arm.com/documentation/ddi0379/a/Debug-Register-Interfaces/Coprocessor-interface/Extended-CP14-interface).
The corrected newest paired hardware captures remain the read/sample oracle;
their generator excludes most CP14 writes. A rejected MRC is not evidence that
its MCR is rejected. ARM9 conditional writes and the other ARM11 trace/Jazelle
write banks therefore retain diagnostic handling until separately classified.
The ARM946E-S manual's [DCC register map](https://support.arm.com/documentation/ddi0201/d/debug-support/the-debug-communication-channel/debug-communication-channel-registers)
explicitly documents data/debug-status writes despite the console read census's
all-Undefined result. No new console measurement is claimed for these writes.

`testCp14OtherDecode` adds 1,843,800 cases across all five CPUs, User/System,
all four diagnostic masks, executing/failed conditions and low/high vectors.
It covers the complete MRC2/MCR2 field spaces, memory shape/target/long fields,
CDP fields, conditional debug writes and User Jazelle restrictions. It checks
exact CPSR/SPSR/LR and PC, operand/base preservation, retained ARM11 fault
register markers and untouched VFP exceptional state. Retained write-bank
policy controls are labelled diagnostic, not measured hardware completions.

The preceding production executable skips 14 representative newly rejected
encodings under `--skip-unhandled-instructions ARM9,ARM11`; the modified app
traps the same 14 cases. Both CLI logs are retained. ASan/UBSan passes the new
matrix and the existing CP14-read, unhandled, coprocessor-policy and reserved-VFP
controls. `nix build path:. -L --keep-failed` passes the full app, all five
numeric verifiers and the complete session/CLI suites. The native suite took
41.89 seconds; the full check phase took 2 minutes 1 second.

Production executable:
`/nix/store/m3zb0rqh3mb505qxjxa7qvl4q60qag8a-3beans-unstable/bin/3beans`, SHA256
`3cd67c94b3283936cb5b75da7a09ed8a43007f428f99176983876499a1a57d46`.
Artifacts, preceding-source snapshots, copied primary reference pages and input
hashes are under `/tmp/3beans-cp14-other-decode-probe/evidence.json`.

Per the user's offer to collect additional console data,
[Hardware test requests](hardware-test-requests.md) prioritizes exact CP14 write
and transfer probes, raw exception/operand records, independent progress and
watchdog observations, controlled DSCR state, and optional native SD signal
checks. It keeps privileged bare-metal evidence separate from Horizon's
exception handling and marks skipped/excluded/timeout cases separately from
retirement. Later memory partial-effect and exclusive-monitor tests are listed
without making them prerequisites for the first useful capture.

The primary goal remains active for unresolved write-class evidence and the
original-report closure audit. GBA mode remains a stretch goal.

Both sanitized and production applications pass the saved boot/settings/touch/
POWER replay through ARM9 stage 7 / frame 111. Logs and screenshots match the
accepted preceding run: log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, screenshot
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
FIRM and source SD hashes are unchanged. Evidence pins 113 source/build/test
files and 23 references, including the newest corrected raw captures and the
primary ARM pages. Existing session tests are byte-identical after removing
only the new test function/invocation. Documentation is pinned after the build;
`git diff --check` passes.

A source check for the forthcoming requirements audit also found that SD
CMD2/CMD10 still return `mmcCid` from the NAND dump through `getCid()` regardless
of selected device. Separate synthetic SD identity and response packing need an
explicit disposition against item 9's CID observation; this is not covered by
the successful CP14 or saved-payload checks.


## SD card identity and native audit findings (2026-10-28)

The source audit found CMD2/CMD10 returning the NAND dump's `mmcCid` even when
SD was selected. SD now has a distinct synthetic identity shared by the two
controllers, while NAND continues to return the exact stored TMIO response words
used by its encryption consumers. SD CID uses MID `0xFF`, OEM `3B`, product
`3BEAN`, revision 1.0 and a fixed January 2023 date. These fields describe the
emulator profile rather than a registered physical-card manufacturer.

The nonzero serial is the first four SHA-256 bytes, interpreted little-endian,
over configured path bytes, a NUL separator and the eight-byte little-endian
logical image size. Data writes and controller/card negotiation do not change
it. Reusing a path/size retains identity; changing that path or resizing the
image represents another virtual medium. This is a deterministic profile for
images without physical-card metadata, not recovery of the original SD's CID.

Native CID and CSD now use one TMIO long-response packing helper exposing bits
127:8 and omitting the CRC/end byte. The initial identity/transport tests passed,
but the state audit also found CMD2 leaving a ready SD in READY. A successful
CMD2 now advances READY to IDENT; CMD10 leaves state unchanged. The added guest
assertions read these states through CMD13, including Standby after CMD3/CMD7.
Illegal-state rejection and serial bus arbitration remain part of the partial
protocol model rather than a newly claimed complete SD state machine.

References are SD Physical Layer Simplified Specification 2.00 sections 4.2/5.2,
[GBATEK's CID description](https://problemkaputt.de/gbatek.htm#dsisdmmcprotocolcidregister128bitcardidentification),
and the independently maintained libn3ds TMIO driver's `getResponse()` reconstruction in
its driver source. GodMode9's CID reader confirms the stored TMIO-word consumer.
No real image files or external instruction/report projects were modified.

`tests/sd-cid.lua` plus the CLI suite validate eight combinations of hardware
model, copy-on-write policy and distinct NAND CID fixtures, with two SD paths
and both controllers. Coverage includes CID fields and driver reconstruction,
16/32-bit response register reads, CMD2/CMD10 automatic/explicit/no-response
selection, response mismatches, CRC/timeout preservation of all response words,
reset/reinsert/stop-start stability, absent-SD/eMMC isolation, actual SD writes,
unchanged NAND input bytes, COW backing preservation, normal writable controls
and changed identity after resizing. Data writes run on dedicated fixtures.
The preceding production's shared SD/NAND identity and the initial CID-only
build's missing IDENT transition have separate retained negative probes.

Final ASan/UBSan CLI coverage passes. `nix build path:. -L --keep-failed` passes
the full app, all five numeric reference verifiers and the complete session/CLI
suites. Native tests take 41.05 seconds; check phase 2 minutes 1 second.
Artifacts and source/reference pins are under
`/tmp/3beans-sd-cid-probe/evidence.json`; the initial passing identity-only build
is retained separately from the final state-corrected build.

The completion audit now records the original 24 numbered groups (1–23 and
17a) at `/tmp/3beans-final-audit/audit.json`, with unreviewed groups still marked
pending. Requested clock, handoff documentation/profile disposition, strict
register diagnostics, storage/model overrides and automation requirements have
source/assertion coverage reviewed against the current build. This is a partial
audit, not a declaration that the whole goal is complete.

A concrete item-4 gap remains. DDI0360F section 5.3 makes Shared Normal memory
noncacheable unless write-back/write-allocate policy, ACTLR.SMP and enabled SCU
coherency all qualify it. `cachePolicy()` currently ignores the Shared/SMP/SCU
conditions. The saved guest probe reproduces a dirty-read diagnostic for an
ARM9 read after an ARM11 Shared Normal store with SMP disabled, where no dirty
ARM11 cache line should exist; a Non-Shared write-back positive control also
runs. A separate strict-register probe confirms SCU control at `0x17E00000` is
unimplemented. The first probe exits 0 with both expected baseline markers;
the strict-register probe intentionally exits 1 after recording the rejection.
Scripts and logs are in `/tmp/3beans-final-audit/`. Correct cache qualification
and coherent ARM11 peer handling are required next, independently of full cache
contents/replacement or calibrated SCU timing. The hardware-test request now
asks captures to record SCU/SMP state. GBA remains a stretch goal.

Final production executable: `/nix/store/ri65lbwqr15mx4s19mwm6g60m7c4rpcw-3beans-unstable/bin/3beans`, SHA256
`558b063ceeb4f25ba451e2f2192eed4c48b059dc8b6f4d22c60cd2c500cceed3`. Both final sanitized and production applications
pass the saved boot/settings/touch/POWER payload through ARM9 stage 7 / frame
111. Their logs match
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`, and screenshots
match `f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
FIRM and real SD inputs retain their original hashes. Final evidence pins 114
source/build/test files and seven references, preserves both earlier negative
controls and the initial CID-only validation, and records the current partial
requirements audit. Documentation is pinned separately after validation;
`git diff --check` passes. The overall native goal remains active.


## Shared Normal cache qualification and SCU diagnostics (2026-10-28)

Correction: the next increment supersedes this section's original policy
interpretation and its 320-case matrix. PAR inner policy is bits 5:4, not 3:2,
and MPCore normalizes inner WB without write allocation to WBWA. The original
matrix repeated those incorrect assumptions; its passing result did not prove
the affected policies correct. The later independent field combinations and
before/after probes replace that closure evidence.

The item-4 closure audit reproduced a real false warning: Shared Normal WBWA
with ACTLR.SMP clear was tracked as dirty cached data. It also found that the
SCU control register was unknown and configuration was a fixed value unrelated
to each core's ACTLR. The saved negative probes are under
`/tmp/3beans-final-audit`; they retain the Non-Shared dirty positive control.

The correction applies DDI0360F section 5.7.1: Shared Normal is cached only as
inner WBWA, with local ACTLR.SMP and SCU enable both set. Other Shared policies
are noncacheable. Non-Shared WB remains cacheable without SMP/SCU; ARM11 WT
remains noncacheable. The decision follows TEX remapping, while PAR preserves
descriptor attributes. PLD now uses this same effective policy, and failed
Shared stores/SWP distinguish write transactions from WB linefill reads.

The diagnostic metadata now distinguishes coherent ARM11 copies. Participating
peer reads avoid false dirty-read reports; writes invalidate coherent peer
copies and hand off the dirty obligation. ARM9, AMP cores, uncached accesses
and devices still expose missing maintenance. A noncoherent write can make all
coherent copies stale. A refill from a stale peer is reported on its first
access, including the possible clean direct-data-intervention path; tests
require invalidating every participating copy before consuming such DMA data.
Local maintenance stays local. SCU duplicate-tag invalidation does not clean
or invalidate the CPU's shadow line.

SCU control at 17E00000 now resets to 1FFE, with byte lanes, SBZ masking,
coherency enable and per-core SCU write permissions. For an attempt to remove
all write permissions, the model retains the previous permission bits: the
manual promises lockout prevention but leaves its exact readback unspecified.
SCU configuration at 17E00004 is read-only and reflects the model's tag sizes,
present CPU count and live SMP bits. The manual's Table 9-4 says SMP=1; the
GBATEK table labels that direction oppositely. The corrected paired raw console
captures below agree with the manual: configuration 31 with ACTLR 2F on both
Old 3DS cores. Reset AMP mode therefore reports 1 on Old 3DS, 5003 on New 3DS;
setting all present cores SMP reports 31/50F3. New-model register behavior here
is an architecture/model regression, not a new physical New 3DS capture.

References are DDI0360F 3.4.8, 5.7.1, 7.1 and 9.1.2/9.1.3, the cached
[GBATEK SCU section](https://problemkaputt.de/gbatek.htm#arm11mpcoresnoopcontrolunitscu),
and the instruction-firmware archive's corrected D94 pair
`261016-000022` / `261016-004907`, build `4ad68e4`. Both raw SMP logs record
Non-Shared stale data, AMP reads bypassing an SMP core's dirty line, and the
SCU/ACTLR values above. The archive's later summary also distinguishes
ARM9/ARM11 noncoherency. Older superseded captures are not treated as stronger
evidence. No new physical observation was made for this increment.

Permanent `testSharedCacheDiagnostics` covers both models, 320 explicit
policy/SMP/SCU/C combinations, all 14 directed present-core peer pairs, and 32
PLD/store/SWP bus-policy configurations. It checks coherent ownership, local
maintenance, external dirty/stale hazards, first stale-peer refills, AMP peers,
MMU-off behavior, PAR attributes, SCU reset/byte lanes/permissions/RO config,
and tag invalidation versus a real CPU clean. Data and code occupy different
physical sections; the new buffer probes do not rely on mixed
Shared/Non-Shared aliases. The existing CPU/GPU/DSP cache, external-abort and
exclusive-monitor suites also pass under ASan/UBSan.

Final production build:
`/nix/store/lsdm0k9gw4jn72cjh8jdmplqa28d36cg-3beans-unstable/bin/3beans`, SHA256
`f8d838be78409b63ed0bba55bcadc0ea10340d7d0ec8f66759b5ec1240fa4515`.
`nix build path:. -L --keep-failed` passed all five numeric reference verifiers,
the native session suite (40.15 seconds), and CLI scripting tests; check phase
completed in 2 minutes 4 seconds. Both final sanitizer and production builds
pass the strict-register before/after Lua probe: the Non-Shared dirty control
remains, the SMP-disabled Shared false warning disappears, and SCU control,
read-only configuration and duplicate-tag register accesses are recognized.

Sanitizer app SHA256
`6d39bb77b67c95661c33279a1fe5ec2d50a7ba454fb9f51ee8cc06ef2f290dfc`;
focused driver SHA256
`c783ca2d49e1a38c1d5eca59cda1e1f8c9a720162ba0ead27036a8d2d763c281`.
The real saved `cfef813a` FIRM's boot/settings/touch/POWER replay passes on both
builds with the accepted log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`
and screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
ARM9 reaches shutdown stage 7 at frame 111. COW preserves the real SD image.

Evidence: `/tmp/3beans-scu-cache-probe/evidence.json` pins 114 source/build/test
files and 14 reference files, the baseline and both intermediate/final builds,
sanitizer results, before/after probes and both real-payload replays. The first
matrix passed but required test cleanup to disable the setting before another
suite's default-mode control; the corrected cleanup and later first-fill/SWP
strengthening are retained in the attempt records. Final build log SHA256 is
`ddd63643560496af8c92c500152770124d0831e06720107837bd90e9eb22269c`.

The tracker remains conservative: it does not simulate cache data, replacement,
set/way placement, exact MESI writebacks/migration, SCU duplicate tags or bus
ordering. Dirty obligations can outlive an actual hardware writeback. SCU CPU
power-status, performance counters, parity faults and GIC/timer alias permission
enforcement remain follow-up peripheral work, explicitly documented in
`scripting.md`; alias permission bits have readback only. The hardware request
document now includes optional exact lockout/denied-alias readback experiments
and a three-CPU stale clean-peer refill probe. CP14 writes remain the first
requested capture. These limits do not turn the report's instrumentation
request into full cache emulation.

The requirements audit reviewed native items 16 and 19–23 against the original
requests and current regressions. The overall goal is still active: CP14 write
classification and the remaining CPU, DMA and storage closure audit continue.
GBA remains a deferred stretch goal under the user's scope decision.


## Exclusive coherency and corrected inner cache policy (2026-10-28)

Continuing the original-report audit found two concrete exclusive-monitor
mismatches with the corrected hardware captures: a peer store wrongly cleared
a Non-Shared local reservation, while a store to another word of a coherent
32-byte line failed to clear it. The prior code compared only the loaded byte
range and ignored the memory attributes. Baseline probes on the previous
production build `f8d838be` reproduce both differences: coherent peer
store at block +4 after LDREX at +16 returns status 0, and a Non-Shared peer
store to the reserved word returns status 1. The new build returns 1 and 0
respectively. A next-block control returns 0 in both builds.

LDREX now records whether the address uses a Non-Shared local monitor,
coherent Shared monitor, or the existing logical noncoherent Shared external
path. Coherent qualification uses the effective memory policy, MMU/C,
ACTLR.SMP and SCU enable. Participating peer stores invalidate any reservation
in the same aligned 32-byte physical line, including identical-value stores.
Non-Shared tags stay local. The existing byte-range rule for covered smaller
STREX operations, one-shot consumption, physical aliases, natural alignment,
local maintenance and no-hidden-read behavior remains covered by regressions.

The policy review also corrected an error in the preceding cache increment.
The implementation and its first matrix had read PAR bits 3:2 as inner policy;
those bits are outer. DDI0360F Figure/Table 3-32 puts inner at bits 5:4.
Table 5-5 also says MPCore treats both inner WB encodings as WBWA. The earlier
Shared no-write-allocate exclusion was therefore wrong. The PDF pages were
rendered and visually checked, and independent asymmetric policies now guard
against repeating the mistake. Baseline Lua probes reproduce missed inner-WB /
outer-NC dirty warnings, false inner-NC / outer-WB warnings, and the missed
Shared WB-noWA warning. Each changes to the expected result in the new build;
a Shared WBWA positive control stays positive.

The effective policy is now shared by cache diagnostics, coherent-exclusive
qualification, PLD and external-abort write/linefill classification. Inner WT
remains noncacheable. MMU-off data is noncacheable even when the default-region
TEX remap requests Normal WB; tests check no allocation/PLD fill and correct
SWP/store abort classification for that case. PAR continues reporting the
original descriptor/remap attributes. The earlier remapped-WB abort fixture
also used NMRR's outer field as inner; its register setup is corrected.

Evidence is DDI0360F 5.4, Tables 3-32/3-38/5-3/5-4/5-5, and 8.3/8.3.1, plus
the corrected paired raw SMP and EXCL_EVENTS captures `261016-000022` /
`261016-004907`, build `4ad68e4`. SMP cases 42/43 establish the aligned 32-byte
coherent granule and case 44 records the Non-Shared local result. Newer captures
record occasional failures outside the granule as nondeterministic; the
functional model does not add spontaneous eviction failures. The EXCL_EVENTS
records show uncontended pairs succeeding on all seven memory types. The
paired MMU_EXTRA records and current MMU summary independently identify PAR
98 as inner WBWA / outer WT. No new console run is claimed, and the Old 3DS
measurements are not presented as physical New 3DS evidence.

`testExclusiveCoherency` runs on both models and all 14 directed present-core
pairs. Its 8,736 peer-store cases cover byte/halfword/word/doubleword loads and
stores, Shared and Non-Shared WB/WA policies, stores before and after the
reserved word, both line boundaries, and every resulting byte plus guards.
It also checks two simultaneous reservations and peer STREX, and 42 solo pairs
across the seven captured memory types. The existing monitor tests now
explicitly enable the SCU for their coherent phase and use the measured line
granule rather than the old byte-overlap assumption.

The cache matrix now has 736 cases, including every defined legacy type and
all 16 independently varied extended inner/outer policies, Shared state,
SMP, SCU enable and C on both models. Additional remap controls compare inner
WBWA / outer WT against inner WT / outer WBWA. The 130 bus configurations
cover asymmetric policies, both WB encodings, and MMU-off remapping for PLD,
STR and SWP. All pass, together with the existing exclusive alignment/load/
write-fault/monitor, CPU/GPU/DSP cache, PAR and external-abort suites under
ASan/UBSan. Both production and sanitizer CLI probes pass the before/after
monitor and policy controls.

Final production binary:
`/nix/store/lml8fysl1p76hjimhqzy7hv7534ffyld-3beans-unstable/bin/3beans`, SHA256
`6324c151a5b734ac3b9b1c85d7de6c4404137e92b941eb5f6a3d16d9b2855c08`.
Full `nix build path:. -L --keep-failed` passed the five numeric reference
verifiers, native session tests (40.89 seconds), and CLI scripting tests;
check phase completed in 2 minutes 6 seconds. Build log SHA256:
`1d952305e14e3011335649492199e1b1af80e36f23df7cee84566c7596c5b16a`.
Sanitizer app SHA256:
`f7f8fc329250d15a7cd63463b7fc96420f2c64f4ed68ec325ab42231fcd84944`;
focused driver SHA256:
`ae33d9b821fec056646ba4698e7c15608930fa327f29cab9357a725371978d44`.

The real saved `cfef813a` FIRM passes boot/settings/touch/POWER on production
and sanitizer builds. Both retain accepted log SHA256
`778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`
and screenshot SHA256
`f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`.
ARM9 reaches shutdown stage 7 at frame 111; both COW replays leave the real
SD and FIRM bytes unchanged. Evidence under
`/tmp/3beans-exclusive-coherency-probe/evidence.json` pins 114 source/build/test
files and 14 references, PDF-table renders, before/after probes, sanitizer
results, final build and both replays. This supersedes the preceding cache
matrix for the policies it misclassified.

The report audit also checked SD response/error injection, image-derived
CSD/HCS negotiation, CMD6 discovery/status and the MCU inventory directly
against current source and CLI assertions. The independent Y2R Fraction/matrix
oracle was rerun and still produces C8EC03C8598C2DEA / A53C64ACB977004E for
4:2:2 / 4:2:0; the full suite checks all five inputs against those values.
`/tmp/3beans-storage-audit/evidence.json` records items 9/17/17a and their
explicit protocol/timing limits. CPU fault/MPU/MMU/CP15 items 1/2/18 and DMA
item 5 were reviewed against their original requests and current source and
assertions, not only the ledger's earlier summaries. Fault handlers, recovery,
permission denial and preserved markers are checked by guest instructions.
The DMA audit includes the named KILL/barrier/flush/GO paths, CCR signal/security
semantics, real guest launch bytecode, completion handshakes and Lua data-beat
records; physical slave-security and calibrated bus queues remain broader
interconnect fidelity. The updated audit is `/tmp/3beans-final-audit/audit.json`.

Limits: actual cache contents/replacement are still absent. Noncoherent Shared
exclusives retain a CPU-only logical external monitor over the loaded byte
range; exact external granules and ARM9/DMA interaction are not established by
the available captures. The hardware request document now separates that
missing multi-master evidence from the already measured uncontended cases,
and adds asymmetric cache-policy controls. CP14 write/transfer classification
remains the first hardware request and primary classification work. The goal
is active, and GBA remains a stretch goal.

## CP14 write evidence and capture handoff (2026-10-28)

The requested-resolution audit now has only item 3's conditional CP14 write
classification open. No emulator code changed in this research pass; the
production build and validation results above remain current. The other
report gates are verified against their requested resolutions, with their
broader fidelity limits recorded rather than silently promoted to requirements.

Rechecked the corrected paired captures `261020-214209` / `261020-214800`
against test sources at their actual build `7e4d611e75e1`. Both pairs agree:
`DEBUG-SYS` already demonstrates privileged DSCR writes and Monitor-state
breakpoint/watchpoint writes; `JAZELLE_JE-SYS` reaches BXJ after privileged
Main Configuration and OS Control writes and verifies restoration. Those are
known valid writes, despite the absence of an exhaustive MCR census. The
helper `insn_jazelle_mcr_read` is an MRC and adds no write evidence. The broad
coprocessor register-transfer sweep excludes CP14, so the ARM9 read census
does not prove that all ARM9 writes fault.

Rechecked DDI0100I D3.2.2 and A2.10.5, and retrieved the complete primary
ARM946E-S manual DDI0201D. Its sections 9.9–9.10 describe a generic implemented
DCC but do not resolve the console's different read behavior or write decode.
The documented ARM11 debug-disabled permissions are already classified.
Jazelle's Main Configuration User write is normally allowed with JOSCR.CD=0;
CD=1 requires User configuration writes and JIDR reads to take Undefined.
Neither a read-only census nor an unsupported User read proves that a
configuration write is Undefined. The unmeasured write banks retain the
valid/unimplemented diagnostic path pending evidence; their classification
is not claimed complete.

Updated `docs/hardware-test-requests.md` with the already established controls,
ten exact baseline MCR words (40 mode/condition executions), and a separate
JOSCR.CD permission experiment. Requests distinguish ordinary retirement,
Undefined, abort, timeout and unexecuted cases, and restore control state.
This gives the user a small first capture without requiring another complete
Monitor-debug suite. Wider write fields remain an opt-in follow-up.

Research/capture evidence is recorded in
`/tmp/3beans-cp14-write-audit/evidence.json`. This is a capture handoff for
unresolved classification, not a completion claim. The active goal still
excludes GBA execution as a stretch goal.

## CP14 silicon writes, DTR transfers and COMMTX (2026-10-29)

The user supplied the missing CP14 observations and resumed the goal. The new
source is `3ds-instruction-test-firm/docs/observations/cp14.md`, checked against
the newest D108 paired raw captures `261029-025915` / `261029-030453` and their
test generator. All four canonical write/transfer `.dev` files match between
runs. This supersedes the pending-capture state above for the measured spaces.

ARM9 now raises Undefined for CP14 writes as well as reads and transfers.
The observed DCC c0/c1/c2 writes are rejected independently of diagnostic
policy; a failed condition still has no effects. ARM11 implements captured
DIDR/DSCR/DTR, trace-bank reads and Jazelle controls. DSCR writes are privileged
and preserve read-only status; writable bits are 15, 12 and 5:2. Its User DCC
disable bit rejects User debug reads, DTR writes and DTR memory transfers
before a memory/channel effect. Ordinary aborts also record DSCR method and
sticky abort state. MPCore's legal-instruction table excludes CP14 WFAR, even
though an earlier generic ARM debug architecture table includes it.

The silicon JIDR write deviation is implemented: a User write completes and
is ignored, as is a privileged write. User OS Control writes remain Undefined.
JOSCR.CD gates User JIDR reads and configuration writes; Main Configuration
models JE and the observed c3 register supports write/readback. With JE clear,
BXJ uses BX. With JE set, the unimplemented Jazelle engine follows diagnostic
policy rather than silently executing the JE-clear fallback.

LDC/STC at CRd=c5 transfers one word for either value of N, in all seven valid
Addressing Mode 5 forms. P/U/W=000 and other targets are Undefined before bus
access. Loads fill wDTR only after a successful memory read; stores use the
empty rDTR value. Alignment, translation and permission faults preserve the
base. Writeback commits only on success, including pre-indexed faults and the
last-word-of-page controls. A full wDTR accepts replacement data without
stalling and retains DSCR[29].

COMMTX is a physical level input: SPI 33+2n starts high while core n's wDTR is
empty and falls on its first MCR or LDC write. The model uses the existing GIC
level/target/active machinery, including re-pending on EOI while empty, and
removing the pending level when filled. A pipeline/entry-point reinit retains
channel state; a system reset empties it. No external debugger fills rDTR or
consumes wDTR. Old 3DS SPI33/35 wiring is measured; extra-core mapping follows
the per-core rule and remains unconfirmed on New 3DS. COMMRX wiring is not
assumed.

`tests/fixtures/cp14_capture_reference.py` imports 7,905 raw records into the
independent `cp14-capture.h` fixture, preserving executed outcomes, register
writeback, fault status/address and changed arena words. Stateful permission
records are separated from this extraction because they require setup.
`testCp14HardwareCaptures` replays 131,160 cases across both model settings,
available cores and all diagnostic masks. `testCp14PermissionsAndLines` checks
1,296 instructions with writable permission gates, failed conditions, full
channel replacement, aborted first loads, per-core line levels, GIC EOI and
reset controls. Existing exhaustive read and other-decode matrices now check
implemented reads/writes independently of diagnostic policy.

Integration exposed legacy fixture assumptions: the CLI trap-policy example
used now-implemented DIDR, generic software-pulse GIC tests reused the newly
physical SPI37, and a DMA guest's whole-line records assumed every unrelated
input was low. The CLI fixture now uses an unexecuted trace write; pulse tests
explicitly deassert their injected source; DMA records retain the unrelated
COMMTX bits. These changes preserve the assertions' intended distinctions.

The new CP14 matrices and the accepted real FIRM boot/settings/touch/POWER
replay pass under ASan/UBSan. The latter retains log SHA256 `778e31354146a8cab5bc543d29ce8e7da97ef00cc5e58e7d01c7499a50e55a8a`
and screenshot SHA256 `f2e886600a461fa4441286b6a2083b1db10486d362de594bdfcc601feeb9e6d1`;
COW preserves the real FIRM and SD bytes. Full integrated validation and final
build identity are recorded below.

Limits: the wider unexecuted ARM11 MCR banks retain diagnostic policy.
Monitor debug-register operations and Jazelle bytecode/handler execution are
valid but unimplemented. These are follow-up fidelity work, not measured
Undefined classes or a claim of complete Debug/Jazelle emulation. GBA remains
a deferred stretch goal. Evidence is in
`/tmp/3beans-cp14-state-probe/evidence.json`.


### Final integrated validation and requested-resolution audit

Production binary: `/nix/store/5bv4rdkdiqk717iscvq3kssi7w93npq8-3beans-unstable/bin/3beans`,
SHA256 `0c983b025fdb8cb15baeb6f3ffb0ec03882fe2f30a6a511c41eba387fd1378e5`.
`nix build path:. -L --keep-failed` passes all five rational VFP verifiers,
CLI scripting checks and the complete native session suite (45.11 seconds).
The check phase completes in 2 minutes 14 seconds. Build log SHA256:
`deb9f617825173f97c2590e43c235c6a91f62f49dac6024424dcdbbc74fcb574`.

Final ASan/UBSan driver SHA256:
`f9cc0723db876e17afda90ea7e1dd9fa7c4f65d39eff833ea92ea9a95b6cfd6d`;
app SHA256 `c5834ee3e99b08f61af40a681c9ad6e46437cfd2554e4b83e1af98ba717054a6`.
The focused driver passes the 131,160 raw capture replays, 1,296 permission/
channel instructions, 1,310,720 read decodes, 1,834,920 other decodes, diagnostic
policy controls, GIC priority/line/active/software models and the real DMA guest
IRQ handler. Both production and sanitizer builds reproduce the accepted real
FIRM log and screenshot hashes above; neither modifies the backing SD or FIRM.

A directed CLI before/after probe also distinguishes the corrections: the old
build traps User JIDR writes and long DTR loads and reports initial GIC lines 0;
the new build completes both, reports initial lines 0xA, then 0x8 after core 0
fills wDTR, with DSCR 0x20000002. Core 1's COMMTX remains asserted.

The original report hash is unchanged. The final audit in
`/tmp/3beans-final-audit/audit.json` now verifies every primary requested
resolution, including item 3 against the new physical evidence. Evidence in
`/tmp/3beans-cp14-state-probe/evidence.json` pins 116 source/build/test files,
19 reference files, all build attempts, sanitizer results, directed probes and
both real-payload replays. The hardware request document records the delivered
captures and optional remaining spaces. The primary native 3DS scope is
complete; the broader fidelity limits recorded throughout this ledger remain
explicit follow-up work, and GBA execution remains a deferred stretch goal.


## Normal NAND/Luma instruction-FIRM boot follow-up (2026-10-29)

The [chainloader report](instruction-test-chainloader.md) records the new normal
Boot ROM → NAND boot9strap → Luma → instruction-FIRM run, without direct FIRM
loading. It required isolating the legacy NAND SCR profile from SD2 discovery,
actual ARM11 dirty-cache visibility/replacement and set/way maintenance, and
Monitor-mode debug-register state for the firmware's run reset. ARM11 data
caches now model 16 KiB/four-way PIPT WBWA contents with 32-byte lines; ARM9
cache contents, instruction caches, store buffers and exact SCU migration/timing
remain incomplete. Debug-register masks/state do not implement comparator hits.

The bounded production run completes eight ARM11 entry-runs with 1,394 passing
assertions, zero failures and zero unexpected exceptions. It does not complete
the 369-entry suite. Focused sanitizer regressions cover the new cache data,
coherent/exclusive accesses, GPU visibility and CP14 register behavior; hardware
follow-up requests cover replacement, set/way/lockdown and Monitor-mode masks.
GBA execution remains a deferred stretch goal.

## Complete instruction-FIRM run (2026-10-29)

Boot fixes were committed as `9957669`. The first extended run reached entry
148 (`EXCL_PROBES`) but could not leave its 2 ms SVC sleep: CCNT was a constant
zero. Commit `6151d0a` adds per-core PMNC/CCNT and clock event 0xFF, reset,
division, overflow state and standby exclusion. Native and sanitizer regressions
include a guest counter-based polling delay. Other PMU event sources, IRQ
routing and precise pipeline timing remain incomplete.

The fresh normal-boot run `261029-102725` then completes all 369 entries and
powers off: **333 PASS, 36 FAIL, 0 ABORTED**, with 73,063 passing assertions,
244 failing assertions and one contained unexpected exception. The official
integrity check validates 369 entry logs and 38 census tables with zero errors
or warnings. The same-build physical reference passes all 369 entries; 100
completion/exception-class records differ across eight census tables.

The [complete report](instruction-test-run-2026-10-29.md) and its JSON companion
record every failed assertion and census class difference. Main follow-ups are
shared integer flags, User CPSR masks, legacy alignment, VFP transfer/trigger
semantics, ARM9 controls/cache visibility, and secondary-core availability.
Six entry-runs encounter secondary-core setup/release timeouts, limiting their
SMP coverage. This full run supplies additional conformance evidence beyond the
original scoped source audit; GBA execution remains a stretch goal.


## Instruction-FIRM failure resolution, 2026-10-29

Commits `a56a98c` and `aff1414` fix the shared RSCS/Thumb NEG flags, User MSR
masks, legacy ARM11 alignment, CPU-specific stored-PC offsets, VFP extended
transfer padding/decoding, locked-TLB installation, ARM9 PID/L4/TCM/WFI and
private-timer event flags. The fresh normal-boot run `261029-110910` completes
all 369 entries and powers off: **357 PASS, 12 FAIL**, **42 failed assertions,
0 unexpected exceptions**. Native/CLI/reference checks and focused sanitizers
pass; official run integrity reports zero errors/warnings.

The [follow-up report](instruction-test-run-2026-10-29.md#follow-up-357-pass-12-fail)
and [JSON audit](instruction-test-followup-2026-10-29.json) account for every
original failing assertion and census class difference: 202 assertions and
24 failing entry-runs are fixed; 68 census class differences are resolved.
Remaining work is PMU instruction events/watchdog mode, VFP pretrigger state,
Monitor debug events, multi-ASID TLB/instruction-cache retention, ARM9 cache
contents, empty-list silicon behavior and a six-entry core-1 mailbox
prerequisite failure. The multicore wake/publication cause remains unisolated;
register snapshots show a started core waiting in its service-loop WFE.
Two incomplete load-only attempts hit a storage DATA_END stall; their evidence
is retained separately and the paired FLDMX/FSTMX candidate completes.
GBA remains a stretch goal.
