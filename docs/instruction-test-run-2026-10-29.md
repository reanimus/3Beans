# Instruction FIRM: complete normal-boot run, 2026-10-29

**Latest follow-up:** run `261029-110910` completes with **357 PASS, 12 FAIL,
42 failed assertions and no unexpected exceptions**. See
[the resolution audit below](#follow-up-357-pass-12-fail) and its
[JSON companion](instruction-test-followup-2026-10-29.json). The original
`261029-102725` report follows as the baseline.

Run **261029-102725 completed all 369 selected entry-runs and powered off normally**:
**333 PASS, 36 FAIL, 0 ABORTED**. The logs contain **73,063 passing assertions,
244 failing assertions, 3,830 INFO records and 1 unexpected exception**. The
unexpected exception was contained within an entry; it did not abort the entry
or prevent the run from finishing.

The firmware reports `evidence: all outputs written`. Its official integrity
checker validates all 369 entry records and 38 census tables with **0 errors
and 0 warnings**. The selected entries and their order exactly match the
same-build hardware reference, which passes all 369 entries.

## Results by CPU and mode

| CPU/mode | Entries | PASS | FAIL | ABORTED | Failed assertions | Unexpected exceptions |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| ARM11 SYS | 190 | 167 | 23 | 0 | 166 | 0 |
| ARM11 USR | 121 | 119 | 2 | 0 | 6 | 0 |
| ARM9 SYS | 58 | 47 | 11 | 0 | 72 | 1 |
| **Total** | **369** | **333** | **36** | **0** | **244** | **1** |

An entry-run is one registry entry in one selected CPU/mode. Assertions can
aggregate many generated instruction vectors; these totals are not an
instruction-coverage percentage. Some entries return early after a failed
setup check, particularly the secondary-core tests below.

## Executed configuration and completion evidence

- Emulator code: `6151d0a4de7cd181bdff4f1109e07b0c0335c590`. Boot fixes were committed first as
  `9957669`; the cycle-counter follow-up is `6151d0a`.
- Executed production binary SHA256:
  `d361d8e59a9866f8b7d084ad09797e24cb84c394196a91096dadc769a0d3a419`.
- Instruction FIRM build: `d31741e1b921`, libn3ds
  `ccbb6a94d60bea2e6a1901263251636b192bad3f`; FIRM SHA256:
  `9768341b619b6907fb0dcd350291d21dc1cc5a71b7755ed23630434afe44e816`.
- Old 3DS mode, Luma3DS 13.4, normal Boot ROM → NAND boot9strap → Luma payload
  chainloader. The launch command does not use `--firm`. Unimplemented-instruction
  traps remain enabled; the runner script uses input and read-only observations.
- Fresh NAND clone, copied configuration/MCU RAM, and a new sparse **2 GiB FAT32**
  SD image containing the Luma distribution and `luma/payloads/insntest.firm`.
  Original user assets remain unchanged.
- `autorun.ini`: `profile=full`, `cpu=both`, `poweroff=1`. In this firmware,
  `profile` is a label; the default selected registries supply the 369 entry-runs.
- START held at power-on reaches first-time Luma configuration; D-pad/A selects
  **Boot chainloader**. SELECT is Luma's configuration key. With one payload,
  Luma launches the instruction FIRM.
- No host deadline or frame-count cutoff was supplied. The firmware issued
  poweroff after its run completed. The CLI exited **0**.
- Terminal observation: `RUN_STATE_COMPLETE` (2), result `00000000`, frame
  counter **12,159**, poweroff at `2026-10-29T17:33:50Z`. Wall time from runner
  start was approximately **6 minutes 30 seconds**.

The saved summary ends with:

```text
TOTAL: 369 entries run, 333 passed, 36 failed, 0 aborted
evidence: all outputs written
```

## Blocking issue found and fixed before the completed run

The first attempt, using the committed boot fixes and the earlier binary,
completed 147 entries (142 PASS, 5 FAIL) and stalled in entry 148,
`EXCL_PROBES`. Its User-mode `svcSleepThread(2000000)` enters a 2 ms polling
loop in SVC mode. The loop reads CP15 CCNT, which the emulator returned as zero;
the loop could not finish. That attempt was stopped with SIGINT and preserved
separately. It has no TOTAL and is not included in the completed-run counts.

Commit `6151d0a` implements per-core PMNC/CCNT, enable delay, reset, /64 division,
overflow flags, counter read/write state and clock event 0xFF. Counting uses
interpreter CPU clocks and stops during WFI/WFE standby. Nonzero opcode1 read
banks remain zero, following the existing hardware census. The regression runs
a guest CCNT polling delay to completion. The full run was then restarted from
fresh images. No guest instruction, handshake value or result was patched.

PMU instruction/cache/stall events, PMUIRQ routing and exact pipeline timing
remain incomplete. The new counter supplies functional time progression; it
is not evidence of cycle-accurate timing.

## Main implementation gaps exposed

1. **Shared integer flag behavior.** `INT_SWEEP`, `DP_FLAGS`, `THUMB_DP_SWEEP`
   and `THUMB_ALU` fail on both CPUs. For example, RSCS differs in 1,286 of
   2,304 vectors on each CPU, and Thumb NEGS differs in 88 of 1,936. The paired
   failures make common arithmetic/flag paths a useful first triage target.
2. **CPSR writes and privilege masks.** `PSR_EDGE`, `MSR_USER` and `MSR_FIELDS`
   show User writes changing T or interrupt-mask state that hardware preserves.
   `THUMB_CENSUS_P2` also reports changed A/I/F state on return. A census word
   `E1212304` completes on hardware but causes a prefetch abort on both emulated
   CPUs in the User/preset-2 sample.
3. **Legacy alignment and transfer details.** `ALIGN_UA` accounts for 72 failed
   assertions, largely U=0,A=0 rotated/aligned accesses versus byte-spanning
   behavior. STR/STM R15 offsets differ on both CPUs. VFP extended loads affect
   an extra register, including after abort/reissue; BE-8 extended-load contents
   and deferred vector-trigger FPINST2/FP2V behavior also differ.
4. **Secondary-core availability.** `WFE_WAKE`, `SMP_LITMUS`, `XC_PUBLISH`,
   `IRQ_WAKE`, `CP14_WRITE` and `GIC_STATES` encounter core-1 release/mailbox
   timeouts. Several stop at their first setup check (`alive=0`, `done=0`).
   This is a prerequisite failure: deeper SMP ordering, publication and per-core
   COMMTX checks are not established by this run. The underlying startup or
   wake failure has not been isolated.
5. **Memory-system controls.** `MMU_EXTRA` loses a locked translation after its
   descriptor is removed and TLB invalidation runs. `CP15_OP_SCOPE` fails its
   no-operation and documented-operation controls; its later undocumented scope
   rows are explicitly **not interpretable**. ARM9 cache tests expose absent
   dirty-data and stale-instruction visibility.
6. **Debug and peripheral details.** DEBUG sees completion where programmed
   breakpoint/watchpoint events should occur. `MPCORE_PERIPH` still has 10
   failures: three PMU overflow-flag checks, three private-timer checks and four
   watchdog-mode checks. Missing instruction-event counting explains a remaining
   PMN overflow gap, but the timer/watchdog results require separate investigation.
7. **ARM9 controls.** Process-ID-to-NZCV MRC behavior, high-vector redirects,
   control-bit-15 load-PC interworking, TCM load mode and the CP15 WFI form differ.
   The sole unexpected exception is a Data Abort during `CTRL_TCM` case 23's
   setup, at `0802AC30`, with DTCM overlapping ITCM in ITCM load mode.

These are observations and triage targets, not independently proven fixes or
36 unrelated implementation tasks. The JSON companion retains every failed
assertion line so related symptoms can be traced to their original cases.

## Every failing entry-run

| CPU/mode | Entry | Failed assertions | Unexpected | Observed area |
| --- | --- | ---: | ---: | --- |
| ARM11 SYS | `INT_SWEEP` | 9 | 0 | Arithmetic/shift flag vectors |
| ARM11 SYS | `PSR_EDGE` | 4 | 0 | User CPSR.T write handling |
| ARM11 SYS | `MPCORE_PERIPH` | 10 | 0 | PMU event flags, private timer and watchdog |
| ARM11 SYS | `MMU_EXTRA` | 1 | 0 | Locked translation lost after descriptor removal |
| ARM11 USR | `MSR_USER` | 3 | 0 | User writes change privileged CPSR bits |
| ARM11 USR | `VFP_VEC_BOUNCE` | 3 | 0 | Deferred trigger / FPINST2 / FP2V |
| ARM11 SYS | `VFP_VEC_BOUNCE` | 3 | 0 | Deferred trigger / FPINST2 / FP2V |
| ARM11 SYS | `ALIGN_UA` | 72 | 0 | Legacy U=0 unaligned transfer behavior |
| ARM11 SYS | `MSR_FIELDS` | 33 | 0 | CPSR field privilege masks |
| ARM11 SYS | `ENDIAN_SETEND` | 2 | 0 | Big-endian FLDMIAX register contents |
| ARM11 SYS | `DP_FLAGS` | 1 | 0 | RSCS flag vectors |
| ARM11 SYS | `THUMB_DP_SWEEP` | 1 | 0 | Thumb ALU vectors |
| ARM11 SYS | `THUMB_ALU` | 1 | 0 | Thumb NEGS flag vectors |
| ARM11 SYS | `PC_WRITE` | 1 | 0 | STR/STM R15 offsets differ |
| ARM11 SYS | `VFP_LS` | 3 | 0 | FLDMIAX extra-word/register handling |
| ARM11 SYS | `VFP_ABORT_MID` | 2 | 0 | FLDMIAX reissue changes an outside register |
| ARM11 SYS | `THUMB_CENSUS_P2` | 1 | 0 | CPSR A/I/F changed on return |
| ARM11 SYS | `DEBUG` | 8 | 0 | Breakpoint/watchpoint events missing |
| ARM11 SYS | `CP15_OP_SCOPE` | 8 | 0 | Control probes fail; scope rows uninterpretable |
| ARM11 SYS | `WFE_WAKE` | 1 | 0 | Secondary-core release timed out |
| ARM11 SYS | `SMP_LITMUS` | 1 | 0 | Core 1 mailbox did not answer |
| ARM11 SYS | `XC_PUBLISH` | 1 | 0 | Core 1 mailbox did not answer |
| ARM11 SYS | `IRQ_WAKE` | 1 | 0 | Core 1 mailbox did not answer |
| ARM11 SYS | `CP14_WRITE` | 1 | 0 | Core 1 mailbox did not answer |
| ARM11 SYS | `GIC_STATES` | 1 | 0 | Core 1 mailbox did not answer |
| ARM9 SYS | `INT_SWEEP` | 9 | 0 | Arithmetic/shift flag vectors |
| ARM9 SYS | `MRC_PC_FLAGS` | 15 | 0 | ARM9 process-ID readback / NZCV |
| ARM9 SYS | `CTRL_TCM` | 4 | 1 | Load-PC interworking control and TCM load mode |
| ARM9 SYS | `ARM9_BE_CACHE` | 7 | 0 | ARM9 dirty/stale cache visibility |
| ARM9 SYS | `MSR_FIELDS` | 24 | 0 | CPSR field privilege masks |
| ARM9 SYS | `VECTORS_LOW` | 6 | 0 | ARM9 high-vector redirect tag missing |
| ARM9 SYS | `DP_FLAGS` | 1 | 0 | RSCS flag vectors |
| ARM9 SYS | `THUMB_DP_SWEEP` | 1 | 0 | Thumb ALU vectors |
| ARM9 SYS | `THUMB_ALU` | 1 | 0 | Thumb NEGS flag vectors |
| ARM9 SYS | `PC_WRITE` | 1 | 0 | STR/STM R15 offsets differ |
| ARM9 SYS | `WFI9` | 3 | 0 | ARM9 CP15 wait behavior |

## Census comparison with physical hardware

Reference: physical run `261029-030453` in the instruction-FIRM repository,
with the same recorded FIRM build and libn3ds revision. Its official integrity
check also reports 369 entries, 38 census tables, 0 errors and 0 warnings; its
TOTAL is 369 PASS / 0 FAIL / 0 ABORTED. Every entry key and its order match.

Across **721,920 census records**, **100 records in 8 tables** have different
completion/exception classes. These are records repeated across CPU/mode/preset
combinations, not 100 unique instruction words.

| Table | Records | Completion/exception-class differences |
| --- | ---: | ---: |
| `census-arm-arm11-usr-p2.bin` | 4,096 | 1 |
| `census-arm-arm9-usr-p2.bin` | 4,096 | 1 |
| `census-cop-arm11-sys.bin` | 7,168 | 5 |
| `census-cop-arm11-usr.bin` | 7,168 | 5 |
| `census-thumb-arm11-sys-p2.bin` | 65,536 | 30 |
| `census-thumb-arm11-sys.bin` | 65,536 | 14 |
| `census-thumb-arm11-usr-p2.bin` | 65,536 | 30 |
| `census-thumb-arm11-usr.bin` | 65,536 | 14 |

The transitions from hardware to emulator are: 56 completes → UND,
32 Data Abort → completes, 10 UND → completes, and 2 completes → Prefetch Abort.
For example, `ECC10B02`, `ECE10B02`, `ED410B02`, `ED610B02` and `EDC10B02`
are UND on hardware but complete in the emulated CP11 census, in both modes.
All 100 indexed differences are included in the JSON companion.

Result fingerprints differ more broadly. They include register/memory state,
clock-dependent values and effects of earlier state changes. The canonical
comparison has 271 identical common files and 195 different common files,
plus differing deviation-file inventories. Those counts are not interpreted
as independent instruction failures. INFO-only census entries can report PASS
while still differing from hardware in their recorded observations.

## Validation and retained evidence

- Full emulator build: `nix build path:. -L --keep-failed` passed all five numeric
  reference verifiers, native session tests (**43.03 seconds**) and CLI scripting
  checks. Check phase: **2 minutes 5 seconds**.
- Focused ASan/UBSan PMU tests pass, including disable/reset, per-core counts,
  /64 phase, overflow W1C flags, opcode1 separation, WFI standby and the guest
  polling delay. The earlier boot/cache/debug regressions remain in the full suite.
- Official `tools/check-run.py`: **369 entries, 38 census tables, 0 errors,
  0 warnings**. Summary rows, TOTAL, per-entry RESULT lines, canonical copies,
  declared outputs and raw census records reconcile.
- Independent analysis checks that all 244 FAIL lines agree with the summary,
  and that the selected entry keys/order and census layouts/presets match the
  hardware reference.
- One full completed emulator run was collected. Repeat-run determinism and
  cycle-accurate performance are not established. GBA mode remains a stretch goal.

Tracked, machine-readable results: [instruction-test-run-2026-10-29.json](instruction-test-run-2026-10-29.json).
It contains all 369 rows, all failing assertion lines, per-mode totals and every
census class difference.

Raw logs, canonical files, census tables, runner script, screenshots, build log,
integrity output and a SHA256 file inventory are retained locally in the ignored
workspace directory:

```text
reference/instruction-test-runs/261029-102725/
  summary.txt
  arm11/  arm9/  census/  canon/
  emulator-evidence/
```

The writable SD/NAND/configuration and original extraction remain under
`/tmp/3beans-instruction-full-run/`; the first stalled attempt is under
`attempt1-results/insntest/runs/261029-101325`. Boot setup and existing boot-ROM
compatibility limits are in [the boot report](instruction-test-chainloader.md).

Summary SHA256:
`5efcf27dbe9757a27a14e0d7d8c78e8a8e8139bf1d872b11c7cf556fcbc559f3`.
Hardware-reference summary SHA256:
`8a8fda2d9191a304896d626fbe72d5f022ef5f8bd7acc7f029ac06044f770f93`.

Reproduction with the retained isolated assets and committed code:

```sh
result/bin/3beans --headless \
  --config-dir /tmp/3beans-instruction-full-run/config \
  --sd /tmp/3beans-instruction-full-run/sd.img \
  --script /tmp/3beans-instruction-full-run/full-run.lua
```

The runner has no host deadline or frame cutoff. It observes the firmware's
completion marker and power request. The firmware creates a new run directory.

## Follow-up: 357 PASS, 12 FAIL

The fixes in `a56a98c` and `aff1414` were followed by another complete normal
Boot ROM → NAND boot9strap → Luma chainloader run. **Run `261029-110910`
completed all 369 entries and powered off naturally: 357 PASS, 12 FAIL,
0 ABORTED.** It contains **73,247 passing assertions, 42 failing assertions,
3,816 INFO records and no unexpected exceptions**. The official integrity
checker validates 369 entries and 38 census tables with **0 errors and
0 warnings**.

| Measurement | Baseline `261029-102725` | Follow-up `261029-110910` |
| --- | ---: | ---: |
| Passing entry-runs | 333 | 357 |
| Failing entry-runs | 36 | 12 |
| Failing assertions | 244 | 42 |
| Unexpected exceptions | 1 | 0 |
| Census completion/exception-class differences | 100 | 32 |

All **202 resolved failing assertions** belong to the original baseline.
The 42 remaining failure lines exactly match the unresolved subset of that
baseline; this run introduces no additional failed assertions. Assertion
counts include generated vector groups and are not an instruction-coverage
percentage.

The [follow-up JSON](instruction-test-followup-2026-10-29.json) records every
entry, every current failure line, a disposition for **each of the original
244 failing assertions**, the contained ARM9 exception, and **each of the
original 100 census class differences**. The earlier JSON remains the
unaltered baseline.

### Fixes confirmed by the full run

- **Eight arithmetic entry-runs:** both CPUs' `INT_SWEEP`, `DP_FLAGS`,
  `THUMB_DP_SWEEP` and `THUMB_ALU` now pass. RSCS cleared only N/Z before
  combining its result flags, retaining old C/V bits; it now replaces NZCV.
  Thumb NEG now sets V for the most-negative operand and reports borrow
  correctly.
- **Five CPSR entry-runs:** `PSR_EDGE`, `MSR_USER`, both `MSR_FIELDS` runs and
  `THUMB_CENSUS_P2` now pass. User MSR register/immediate field writes apply
  the CPU-specific UserMask, preserving T, A/I/F and processor mode. The
  census's aggregate interrupt-mask restoration guard also passes.
- **Three alignment/PC-store entry-runs:** `ALIGN_UA` and both `PC_WRITE`
  runs now pass. ARM11 U=0 guest accesses align their memory transfers;
  ordinary word loads and SWP rotate the aligned word. Lua's byte-addressed
  inspection view is preserved. STR and STM store PC+8 on ARM11 and PC+12
  on ARM9, matching the physical captures.
- **Three VFP transfer entry-runs:** `VFP_LS`, `VFP_ABORT_MID` and
  `ENDIAN_SETEND` now pass. Extended FLDMX/FSTMX transfer the register words
  and skip the unused trailing word, while retaining its space in the
  writeback distance. Offset 33 no longer wraps that word into s0, and
  abort/reissue preserves registers outside the load list.
- **One locked-TLB entry-run:** `MMU_EXTRA` now passes. Installing a locked
  entry invalidates fragments of the replaced victim only. The former
  whole-map invalidation caused a subsequent instruction fetch to walk and
  overwrite the preserved data entry while P was still set.
- **Four ARM9 control entry-runs:** `MRC_PC_FLAGS`, `VECTORS_LOW`,
  `CTRL_TCM` and `WFI9` now pass. Process-ID storage implements both measured
  c13 aliases, making the high-vector recorder tags readable. SCTLR.L4
  inhibits load-PC interworking. ITCM load mode passes overlapping reads to
  DTCM while writes still reach ITCM, eliminating the sole unexpected
  exception. The alternate WFI form decodes c15,c8,2.

Within the still-failing `MPCORE_PERIPH` entry, the three private-timer
assertions also pass: expiry sets the event flag independently of interrupt
enable. Hardware-census fixes additionally reject VFPv2 D=1 memory encodings
and accept all B650–B65F SETEND aliases on ARM11.

### Every remaining failing entry-run

| CPU/mode | Entry | Failed assertions | Explanation |
| --- | --- | ---: | --- |
| ARM11 SYS | `MPCORE_PERIPH` | 7 | Three PMN1 overflow checks require instruction event 0x08; only clock event 0xFF is implemented. Four watchdog checks require mode bit 3 and Disable-register sequence state; the control mask currently drops bit 3. |
| ARM11 USR | `VFP_VEC_BOUNCE` | 3 | Serialized VFP execution lacks the measured pretrigger instruction queue, FPINST2 capture and FP2V state. |
| ARM11 SYS | `VFP_VEC_BOUNCE` | 3 | Same pretrigger gap in privileged execution. |
| ARM11 SYS | `DEBUG` | 8 | CP14 comparator registers and permissions exist; fetch/data accesses do not yet match comparators and generate Monitor breakpoint/watchpoint exceptions. |
| ARM11 SYS | `CP15_OP_SCOPE` | 8 | A single software translation per VA cannot retain two non-global ASID translations simultaneously; an instruction cache is also absent. Seven controls fail and the eighth assertion summarizes them. |
| ARM11 SYS | `WFE_WAKE` | 1 | Initial core-1 INFO succeeds, but the C1_RELEASE completion is not observed within 60 ms. |
| ARM11 SYS | `SMP_LITMUS` | 1 | Subsequent core-1 INFO setup times out. |
| ARM11 SYS | `XC_PUBLISH` | 1 | Same mailbox prerequisite fails before publication trials. |
| ARM11 SYS | `IRQ_WAKE` | 1 | Same mailbox prerequisite fails before wake trials. |
| ARM11 SYS | `CP14_WRITE` | 1 | Same prerequisite blocks the core-1 COMMTX check. |
| ARM11 SYS | `GIC_STATES` | 1 | Same prerequisite blocks the peer-dependent section. |
| ARM9 SYS | `ARM9_BE_CACHE` | 7 | Six checks need dirty write-back data and discard/clean behavior; one needs stale instruction-cache contents. ARM9 currently accesses RAM directly. |
| **Total** | **12 entry-runs** | **42** | |

The secondary core **does start**. Later register snapshots locate it at
`1FF932C8`, immediately after the service-loop WFE, with `r7=1` holding the
last sequence number. It is not still executing the release loop at these
snapshots. Wake/publication visibility across the Shared-WB mailbox and its
reset sequence remains unisolated. The six failures share this prerequisite;
they do not establish the deeper SMP, per-core COMMTX or GIC outcomes. The
[firmware diagnostic requests](hardware-test-requests.md#runner-features-suggested-by-the-complete-emulator-run)
include phase markers and timeout state that distinguish these possibilities.

For `CP15_OP_SCOPE`, the no-operation result `II--|-|I` already exposes the
missing simultaneous-ASID retention and stale instruction contents. The
later undocumented scope rows remain uninterpretable because their controls
fail; they are not independent evidence for additional undocumented behavior.

### Census differences and intermediate attempts

The same **721,920 records in 38 tables** were compared with physical run
`261029-030453`, whose 369 selected entries all pass. **68 of the original
100 completion/exception-class differences are resolved:** 2 User-MSR
records, 10 VFP memory-decoding records and 56 SETEND alias records.

The **32 remaining records** are the 16 empty-list Thumb encodings C000,
C100, …, CF00 in ARM11 User and System preset 2. The emulator transfers no
words. Physical hardware performs an access even for these empty lists;
the preset-2 bases are unmapped and raise Data Abort. The physical
load/store observations also document a User-SP store/dummy transfer and
base-update behavior for empty lists, including pipeline-sensitive values.
These are measured UNPREDICTABLE encodings, not an assertion that the ARM
architecture mandates those side effects. Their exact silicon behavior
remains an implementation gap. Result-fingerprint differences also include
recorded timing/state observations and are tracked separately in the JSON.

The load-only candidates `261029-105900` and `261029-110447` were preserved
as **incomplete attempts**, each with 280 completed entries (277 PASS,
3 FAIL) and no TOTAL. After `VFP_ABORT_MID`'s body, ARM11 waited in
`PXI_sendCmd` while ARM9 waited in `TMIO_sendCommand`: a 70-block CMD25
had response-complete status but no observed DATA_END and no ARM9 interrupt
pending. Stable PCs and advancing frame counts established a deadlock;
those attempts were stopped for diagnosis. They are excluded from completed
run totals. The paired FLDMX/FSTMX candidate completes through natural
poweroff. A separate SD-controller root cause has not been established by
this comparison; the intermediate storage stall remains recorded evidence.

### Validation and retained follow-up evidence

- Code commits: `a56a98c27eb41dc88f418c2c12bfb159e04e96c5` and
  `aff14147a39b2d82ba340ebf0e89bd8a3c540ed2`.
- Executed production binary SHA256:
  `dad57942a6b5edce265657219cbeb2de0b9df0aedf66b9303c40e2710667e8d8`.
  The binary was built before the final commit; its recorded source hashes
  match the committed code. Build identity is retained in the JSON.
- Full Nix build/check passes, including native session tests (**45.42 s**),
  CLI integration and all five VFP reference verifiers. Check phase:
  **2 minutes 12 seconds**. Focused ASan/UBSan regressions cover arithmetic
  boundary/flag vectors, User field masks, legacy loads, stored PC offsets,
  ARM9 PID/L4/TCM/WFI, SETEND aliases, VFP padding and locked-TLB fetches.
- FIRM and libn3ds hashes/builds match the baseline. Fresh task-specific NAND,
  MCU/configuration and 2 GiB FAT32 SD images use the same full selection,
  Luma 13.4 and normal input-driven chainload. The runner performs read-only
  observations; guest code and test selection are unchanged.
- Terminal: poweroff, CLI exit **0**, RunMarker **COMPLETE (2)**, result **0**,
  frame **12,063**, UTC `2026-10-29T18:15:29Z`, approximately **385 s**.
- Original NAND, SD, Boot ROM, MCU RAM, FIRM and Luma ZIP hashes remain
  unchanged. Raw output, screenshots, scripts, integrity/build logs, source
  hashes and a file manifest are retained under the ignored local directory
  `reference/instruction-test-runs/261029-110910/`. NAND/ROM/SD images are
  excluded from that evidence archive and from the commit.

For planning, the remaining measured gaps suggest roughly **2–4 focused
engineering weeks**, with the multicore integration and VFP pipeline behavior
carrying the most uncertainty. This estimate covers the gaps listed here;
whole-system compatibility needs its own software/boot audit. Native 3DS
behavior remains the primary target, and GBA execution remains a stretch goal.
