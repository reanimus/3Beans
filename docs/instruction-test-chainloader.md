# Instruction-test FIRM through the NAND/Luma boot chain

The subsequent [complete 369-entry run](instruction-test-run-2026-10-29.md)
finishes and powers off: 333 PASS, 36 FAIL, 0 ABORTED, with validated output.
The bounded boot investigations below explain the prerequisite fixes.

Verified 2026-10-29 after commit `7057f82`. The instruction FIRM now boots through
Boot ROM → NAND boot9strap → Luma3DS 13.4 → payload chainloader, mounts SD, and
begins its autorun selection. A bounded production run completes the first eight
ARM11 entry-runs: 1,394 assertions pass, with zero failures or unexpected
exceptions. This investigation uses normal
Boot9/Boot11 execution, the configured Old 3DS NAND, a newly prepared SD image,
Luma3DS 13.4 and instruction-test FIRM build `d31741e1b921`. It never supplies
`--firm` or calls `loadFirm`.

## Assets and isolation

- Original NAND, boot ROMs and settings come from the existing 3Beans application
  support directory. A verified APFS clone of NAND and a copied configuration/
  MCU RAM file are used for writable runs. The original SD control uses COW.
- The new sparse 512 MiB FAT32 SD contains the cached Luma3DS 13.4 distribution,
  `luma/payloads/insntest.firm`, and `insntest/autorun.ini` selecting both CPUs
  with `poweroff=1`. `profile=full` is a recorded label in this firmware; it does
  not independently enlarge its default selection.
- FIRM SHA256: `9768341b619b6907fb0dcd350291d21dc1cc5a71b7755ed23630434afe44e816`.
  The binary matches its supplied manifest. Its default registry selection,
  results format and run checking are defined by the external test project.
- Image construction, hash inventory, logs, scripts, screenshots and the
  extractor are under `/tmp/3beans-chainloader-probe/`. No boot ROM/NAND bytes
  are added to this repository.

## Boot controls

Stock Luma uses SELECT at power-on for configuration and START for the payload
selection menu. First-time configuration can appear before the requested menu.
The configuration screen also provides a “Boot chainloader” entry. Source:
[Luma optional features](https://github.com/LumaTeam/Luma3DS/wiki/Optional-features#firm-payload-chainloader).

The requested SELECT + injected POWER attempt was captured first. Controls
using START or SELECT without injecting a runtime POWER event behave the same
on the current build. `emu:start()` already performs the emulator's power-on;
the separate POWER API models a running system's MCU button events.

## Findings

### 1. SD capability discovery leaked onto the legacy NAND profile

The committed binary (`0c983b02`, before the local fix) stalls during Boot9 card
initialization. It returns an SD 2.00 SCR on port 1 (NAND), after which Boot9
issues command `0x1C06`, SD SWITCH_FUNC with a read data phase. The emulator
rejects that command on its legacy MMC profile with R1 `0x00400900` (card
ILLEGAL_COMMAND) and never supplies the data phase. ARM9 waits at `FFFF428C`,
then both CPUs enter their boot-ROM failure loops. Using the original SD image
produces the same result, so the prepared FAT32 image is not the cause.

The local fix keeps the SD2 capability bytes on the SD profile and preserves
the legacy NAND profile's zero discovery block. The existing command model
already advertises legacy MMC geometry without SD switch support. A regression
checks both controllers and both FIFO widths, then switches back to SD and
checks that SD's capability bytes remain intact. The fix gets beyond the card
initialization stall without injecting faults or changing guest registers.

### 2. Boot9strap depends on real dirty cache eviction

After correcting discovery, boot9strap's ARM9 hook initially waits at
`08000244`: it writes `1FF80000` to shared function pointer `1FFE802C`, then
waits for Boot11 to overwrite it. Boot11 instead waits for ARM9's PXI byte to
become 1. The upstream hook explicitly describes this as a ToCToU race while
Boot11 finishes a task:
[boot9strap first-stage hook](https://github.com/SciresM/boot9strap/blob/934e10092a9caab0dbc83038449878862b7fc7f7/boot9strap.s).

The cause is cache visibility. Boot11 holds a dirty cache line containing the
pointer. Its final data-copy work evicts that line, publishing the old cached
value over ARM9's first write. ARM9 observes that change, installs the hook a
second time, and resumes its PXI handshake. Flat-memory stores erase this
sequence: there is no later writeback, so ARM9 waits forever. The optional
cache tracker first identifies the dirty ARM11 owner; modeling cache contents
and replacement then reproduces the expected second ARM9 write at `08000250`.
Boot11 also uses set/way clean-and-invalidate before disabling its cache; this
must publish its saved stack/register state.

ARM11 guest data accesses now use 16 KiB/four-way PIPT caches with 32-byte lines,
round-robin replacement, way lockdown and whole-cache/MVA/set-way maintenance.
The size agrees with the existing Cache Type register and Boot11's set/way
loop. Effective attributes select allocation and coherent ARM11 peer traffic;
ARM9 and devices consume RAM. The implementation follows DDI0360F 1.2,
the c7/c9 register descriptions and 7.2. Instruction caches, ARM9 cache
contents, store buffers, exact SCU migration and transaction timing remain
incomplete. No guest code patch, forced pointer write, PC rewrite or selective
fault suppression is used.

The dependence ends with the hook: the saved "ARM11 Data Cache" setting, or
`--data-cache 1`, can limit the model to the time before the ARM11 first leaves
its boot ROM. That trades the cache behaviour described here for speed in later
software, and is not suitable for runs of the instruction-test FIRM.

The pre-existing high Boot11 ROM write-alias workaround for boot9strap's
uninitialized stack remains in `Memory::updateMap`. This run does not validate
ROM write protection or remove that compatibility workaround.

### 3. The test FIRM resets Monitor debug registers before running

The first successful chainload reaches the firmware but records a fatal
Undefined Instruction at `1FF9659C`, opcode `EE004EB0`: clearing BCR0 during
`run_reset`. Permission decoding already recognizes the
Monitor-mode access, but its execution falls through to unimplemented handling.
Per-core VCR, six BVR/BCR pairs and two WVR/WCR pairs now store their documented
register values and writable masks (DDI0360F 12.3.5–12.3.9). Existing mode gates
remain active. This lets the ordinary run reset complete. Comparator-triggered
debug exceptions are still a coverage gap; register read/write support does
not establish those events.

### Historical image control

The pre-change executable from commit `f7de024` (SHA256 `43afa5ca…345f8a`)
reaches the Luma3DS 13.4 configuration screen with the exact same prepared SD
and NAND clone. Its trace does not execute the boot9strap data-abort hooks,
consistent with its missing memory aborts. It is an image/control check, not
evidence that the current precise-fault boot path works.

In a further control, selecting “Boot chainloader” in that configuration screen
loads the exact instruction-test FIRM from SD. The firmware reports the SD as
mounted, begins its 369-entry-run default selection, and writes run
`261029-091711`. Its first User-mode `SELFTEST_TRAP` completes with 18 passing
assertions, 3 failures and 1 unexpected exception; the failures concern missing
memory aborts. Execution is then still in the System-mode self-test when the
bounded control ends. There is no completed-run TOTAL. These are old-build
control results, not current-build instruction coverage.

The partial control results are extracted under
`/tmp/3beans-chainloader-probe/sd-after-control/insntest/runs/261029-091711`;
their writable image is retained as `sd-control-results.img`. The primary
`sd.img` is regenerated with the minimal input files for a fresh reproduction.

## Current boot evidence and validation

The normal chainload uses only `emu:start()`, START held at power-on, and
ordinary D-pad/A input to select “Boot chainloader” in the first-time Luma
configuration screen. With one payload on SD, it launches the test FIRM.
The sanitizer run reaches the instruction UI with `SD: mounted`, shared
identity magic `544E4449`, run marker `4D4E5552` and heartbeat magic `54424548`.
Run `261029-094847` records:

```text
SELFTEST_TRAP arm11 USR PASS passed=27 failed=0 info=3 unexpected=0
```

That entry exercises deliberate undefined, memory and nested exceptions, and
watchdog timeouts. It finishes before the bounded observation ends during the
System-mode self-test. The log is under
`/tmp/3beans-chainloader-probe/sd-normal-cp14-results/insntest/runs/261029-094847`.
This is a partial run, not a 369-entry completion result or TOTAL.

A production build repeats the normal boot with a fresh NAND clone and freshly
created SD. After 603 frames, run `261029-095921` has completed eight ARM11
entry-runs: `SELFTEST_TRAP` in User and System modes, `EXC_ENTRY`, `EXC_RETURN`,
`ABORT_MID`, `LDM_USER`, `THUMB_FLOW` and `DP_OPERAND`. All pass: 1,394 assertions,
183 INFO records, zero failures and zero unexpected exceptions. Entry 9,
`INT_SWEEP`, is in progress when observation ends. ARM9 entries and the rest of
the 369-entry selection are not yet measured by this bounded sample.
Results are extracted under
`/tmp/3beans-chainloader-probe/sd-production-results/insntest/runs/261029-095921`;
`sd-prod.img` retains the writable results image, and
`production-chainload.lua` reproduces the menu input and bounded run.

Native regressions cover delayed visibility to RAM/DMA, clean/invalidate,
line-spanning accesses, dirty four-way eviction over an external write,
lockdown/set-way selection and coherent peer access. Debug-register checks cover
per-core masks, reset and User-mode rejection. Existing exclusive-monitor tests
now clean caches before changing attributes and before checking physical RAM;
Non-Shared dirty lines correctly overwrite conflicting external bytes when
published. The SD/NAND discovery regression covers both controllers/FIFO widths.

`nix build path:. -L --keep-failed` passes all five numeric reference verifiers,
the native session suite (44.58 seconds), and CLI scripting checks; check phase
time is 2 minutes 8 seconds. Focused ASan/UBSan checks also pass cache data,
8,736 peer/42 solo exclusive cases, 4,152 CP14 instructions, and GPU/DSP/audio
visibility checks. The GPU and DSP regressions now check stale physical values
before a CPU clean and the updated values afterward.

The installed `result/bin/3beans` has SHA256
`11c5ec25fdc1ff6955edee88f69951ffdf9297301c9ecb0fa4c90e7316ba0237`.
A final normal-boot replay of that exact binary with another fresh NAND clone
and SD again reaches the suite and records User `SELFTEST_TRAP` PASS, 27/0/0
(passed/failed/unexpected), in run `261029-100525`. Its image, script and
extracted results are `sd-final.img`, `final-chainload.lua` and
`sd-final-results/`, under the task directory. Build output is
`nix-cache-build5.log`. This validation covers the boot fixes described above.

The isolated NAND/SD/MCU files are the only writable boot assets. Original NAND,
ROMs, SD and MCU files remain untouched. The historical control's modified NAND
is retained separately as `nand-after-control.bin`; the new cache investigation
began from a fresh verified clone. No firmware binaries or console dumps are
added to the repository.

Example normal-boot command, using the isolated configuration and prepared SD:

```sh
CHAIN_FRAMES=8 result/bin/3beans --headless \
  --config-dir /tmp/3beans-chainloader-probe/config \
  --sd /tmp/3beans-chainloader-probe/sd.img \
  --script /tmp/3beans-chainloader-probe/boot-menu.lua --timeout 60
```
