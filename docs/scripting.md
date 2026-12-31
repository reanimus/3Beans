# Lua scripting

3Beans embeds Lua 5.4.7 on every target, with mGBA-style `emu`, `callbacks`, `console`, and `C` objects.
Use colon calls (`emu:runFrame()`). GB/GBA scripts need changes for 3DS addresses,
CPU selection, and keys. Standard Lua libraries are available; scripts run with your
normal filesystem permissions. Scripting is not a sandbox.

## Build identity

`3beans --version` prints the source commit, `clean`/`dirty`/`unknown` state,
UTC date, and date kind, then exits before opening a GUI, configuration or boot
assets. It also works with `--headless` without a script. Unknown options still
produce an argument error.

Make builds identify HEAD and changes to tracked files; untracked files do not
change the dirty flag. The date is build time unless `SOURCE_DATE_EPOCH` is set,
in which case `date-kind: source-epoch` identifies the reproducible timestamp.
Nix supplies the flake revision/dirty state and last-modified source timestamp;
these are not the wall-clock time when a cached build was downloaded. Flatpak
builds via `make flatpak` carry the outer build's metadata into the source copy.
Archives without Git or supplied metadata report unknown revision/state.
Packagers can override `BUILD_REVISION`, `BUILD_DIRTY`, `BUILD_DATE` (UTC ISO 8601),
and `BUILD_DATE_KIND` through Make/environment variables. Generated metadata
refreshes on incremental builds; `meta/build-identity.mk` is an ignored Flatpak
transport file, not source-controlled version information.

## Launch and lifetime

**File → Scripting** opens the console. Load files with **Load script**, or enter Lua
in the command field and press Return. **Cancel execution** interrupts Lua and emulator
advancement. **Reset scripting** clears globals, callbacks, breakpoints, text buffers,
and script-held input. Closing the console hides it; scripts remain active.

```sh
3beans --headless --script scripts/boot-test.lua --sd test.img --timeout 60
```

`--script` can repeat; files execute in order in one Lua environment. In headless mode
there is no implicit boot or execution after scripts return. Use `emu:start()`, explicit
frame/instruction advancement, and assertions. Exit status is 0 for success, 1 for
script/runtime failure, 2 for invalid command-line syntax or values,
3 when the top-level script file cannot be loaded (open/read failure),
4 for the overall script deadline, 5 for session cancellation, 6 for native
boot-asset open/access failure, and 7 for an invalid boot image or failed core
initialization. CLI path preflight uses the same asset/boot codes as Lua calls.
Script syntax errors and Lua `io`/`require` failures remain runtime failures (1).
These codes come from error types and loader/terminal state, not diagnostic-text
matching; an ordinary Lua error saying "timed out" still returns 1.

Native asset/boot errors caught by `pcall` are opaque userdata with `__tostring`;
use `tostring(err)` for their message. This differs from ordinary Lua string
errors. Catching an error does not itself fail the run. Rethrowing with
`error(err)` preserves its category, including through coroutine boundaries;
converting it to text and then throwing that text produces runtime code 1.
A subsequent unrelated script error is never classified using an earlier caught
host failure. `--timeout` applies only to headless mode and bounds total execution in
seconds (up to 86400); it interrupts Lua bytecode and emulator execution, but cannot
interrupt a blocking external library or OS call. Catching a timeout with `pcall` or
`xpcall` does not permit continued execution; the next Lua instruction is interrupted. No display or audio device is opened.
Software rendering and disabled audio pacing are runtime-only choices.
Use an external process watchdog when a hard wall-clock deadline is required.
Headless script errors (including tracebacks), `console:warn`, and `console:error`
are written to stderr. `print`, `console:log`, and text buffers use stdout.
Logging through `console:error` does not itself fail the script; use `error` or
an assertion to fail a test. Emulator hardware logs may still appear on stdout.

Without `--headless`, scripts run on the desktop emulation thread. `emu:resume()` enables
continuous desktop execution after the current script returns. Scripts and GUI input
are serialized. Commands queued while a script runs execute after it returns. Pause/Restart/Stop
queue behind the script. Cancel interrupts the active script and discards previously
queued script commands; new commands can run afterward. Settings dialogs queue at a
worker boundary, pause emulation while open, and restore the previous run state on
close. A running script must finish or be cancelled before its queued dialog opens. Keep automation loops bounded when using the desktop.

`--config-dir DIR` selects the settings directory. Otherwise 3Beans uses `3beans.ini`
in the working directory if present, then the platform's application settings directory.
Headless startup reports the selected absolute directory on stderr, before loading
settings. If the file cannot be opened, it also reports that defaults are in use.
Headless mode does not create or save `3beans.ini`. MCU RAM in the configuration
directory and mounted SD/NAND contents retain normal writable behavior unless
`--copy-on-write` is selected. Cartridge saves retain normal writable behavior. Script-directory Lua
module paths are added to `package.path`; filesystem paths remain relative to the process
working directory.

`--system-type 0|1|2` temporarily selects automatic detection, Old 3DS, or New 3DS.
`--unit-type 0|1|2|3` temporarily selects retail (0) or a development unit type
(1–3, matching the saved hardware setting). Both work in desktop and headless
mode, take effect at start/reset, and persist across resets and stop/start within
the process. Repeated options use the last value. Omitting an option inherits its
saved setting; explicitly specifying `0` overrides a nonzero saved value.

`--data-cache 0|1` temporarily selects how long the ARM11 data caches are modelled:
throughout (0, accurate), or only until the ARM11 first leaves its boot ROM (1,
faster). It follows the same rules as the options above, and corresponds to the
saved "ARM11 Data Cache" setting. With 1, the first frame to end with ARM11 core 0
outside its boot ROM writes every dirty line back and ends the model. boot9strap
needs it before then, and software that relies on cache contents after that
point behaves as it would with an idealised cache.

These options never change `3beans.ini`. Hardware settings dialogs continue to
edit saved values; an active command-line override takes precedence on subsequent
boots. A running core keeps its model snapshot until reset.

```sh
3beans --headless --script scripts/boot-test.lua --system-type 1 --unit-type 0
```

## Unhandled-instruction diagnostics

Unhandled ARM/Thumb instructions raise undefined-instruction exceptions by default
on ARM9 and every ARM11 core. This includes unimplemented coprocessor decodes
and can trap instructions that are valid on hardware but missing from 3Beans.

`--skip-unhandled-instructions ARM9,ARM11` opts selected CPU types into logging
and skipping unimplemented hardware instructions. Primary integer fallback
decodes always raise Undefined; skipping does not bypass those traps.
Either type can be selected alone; `ARM11`
includes every core, including cores started later. Names are case-insensitive.
`--trap-unhandled-instructions` accepts the same list and re-enables traps.
Options are processed left to right; the last selection for each CPU type wins.
Individual core names and empty list entries are rejected.

Explicit ARM/Thumb `UDF` instructions always trap, even with skipping enabled.
Odd-register `LDRD`/`STRD` pairs and Thumb `BLX` suffixes with bit 0 set also
always trap on both CPU families. ARM9 rejects the reserved `P=0,W=1`
halfword/signed/doubleword addressing forms; ARM11 treats those as ordinary
post-indexed accesses, following the console captures. These checks precede
operand memory accesses, and failed ARM conditions still skip them.
Recognized ARMv6-only instructions also always trap on ARM9: extend/reverse,
packing/selection, saturation, parallel arithmetic, exclusive loads/stores,
CPS, SRS, RFE, CLREX and SETEND, including the available Thumb forms. A failed
ARM condition still skips the instruction. Skipping unknown implementations
does not enable instructions absent from the selected CPU architecture.
Absent CP0–CP9/CP12/CP13 accesses always trap on both CPU types. ARM9 also rejects
CP10/CP11 because it has no VFP unit. ARM11's reserved VFPv2 decoder slots and
unconditional VFP forms always trap; reserved arithmetic slots preserve the
floating-point exception context even with IXE set. Both CPU types reject
CP14/CP15 MRRC, CP15 CDP/LDC/STC/MCRR and every unconditional CP15 form.
ARM9 additionally rejects every CP14 form
and every User-mode CP15 MRC/MCR. CP14 debug hardware is present; its remaining
valid unimplemented decodes follow the selected policy. With debug mode disabled,
ARM11 conditional CP14 MRC reads reject reserved fields and privileged-only
registers in User mode, matching the complete console read census. The accepted
reads are DIDR/DSCR/DTR, a privileged opcode1=1 bank and the accessible Jazelle
registers. These reads now return captured IDs, per-core state, empty rDTR data
or the measured zero-valued trace-bank reads.
Both CPU types also reject CP14 CDP/MCRR and all unconditional CP14 forms.
ARM11 DTR LDC/STC uses one word for either long-bit value, with ordinary
addressing/writeback and precise memory faults. P/U/W=000 and CRd other than
c5 always trap before memory access. DSCR's User DCC disable bit rejects User
debug reads, DTR writes and DTR memory transfers. DSCR writes are privileged;
bits 15, 12 and 5:2 are writable. wDTRfull is sticky without a debugger, including
after repeated writes; a core/pipeline entry-point reinit does not empty it.
Jazelle OS Control is privileged; CD gates User ID reads and configuration
writes. User writes to Jazelle ID complete and are ignored on the measured
silicon, despite the manual's Undefined rule. Main Configuration models JE;
the observed c3 configuration supports write/readback. BXJ with JE=1 remains
diagnostic; JE=0 follows BX. Unexecuted conditional CP14 write banks and Monitor
debug-register operations retain diagnostic policy. The
[hardware capture document](hardware-test-requests.md) records measured scope
and optional follow-ups.
Failed ARM conditions still skip execution. Supported stubs, unknown CP15 register accesses,
and DSP instructions retain their existing behavior.

On ARM11, Thumb `BF20`/`BF30`/`BF40` execute WFE/WFI/SEV, including event
consumption, broadcast and interrupt wake behavior. Other `BFxx` encodings,
including `BF00`/`BF10`, raise Undefined on this processor. ARM hints have
different allocation rules: unallocated ARM hint values execute as NOP.
The corrected hardware census also supplies the accepted CPS/SETEND, CLREX,
BXJ and packed-arithmetic field aliases and the processor-specific PLD shapes.

These process-only options work in desktop and headless modes, survive emulator
and scripting resets, and are never saved to `3beans.ini`.

```sh
3beans --firm homebrew.firm --skip-unhandled-instructions ARM9,ARM11
```

## Unknown-register diagnostics

`--trap-unknown-registers` stops on unknown CPU MMIO, CP15, and I2C register/device
accesses. It applies in desktop and headless mode, survives emulator resets and
stop/start, and is never saved to the settings file.

```sh
3beans --headless --trap-unknown-registers --copy-on-write --script test.lua
```

This is a host diagnostic, not a guest undefined-instruction or abort exception.
Desktop execution pauses; a headless script fails even if it catches the access
error with `pcall`. Direct Lua accesses and guest instructions use the same
checks. The message includes the register space, CPU, address, access width in
bytes, direction, and write value (zero for reads).

For MMIO, the address and CPU identify the original access, before alias resolution.
For CP15 it encodes `CRn << 16 | CRm << 8 | opcode2`; the emulator's CP15 dispatch
does not distinguish opcode1. For I2C it encodes
`bus << 24 | deviceWriteAddress << 16 | register`. An unknown device has its own
`I2C-device` space and no register component. I2C reads are diagnosed when the
bus read transaction runs, rather than when software reads the resulting data latch.
Camera addressing retains the current parser's 8-bit address limitation.

Without the option, unknown accesses retain their existing read-zero/ignored-write
behavior (camera reads return `0xFF`). When warning logging is built in, repeated
warnings are suppressed per core lifetime for each space/CPU/register/width/direction
combination. This suppression covers these diagnostic sites, not every device log.

Known stubs and writes of reserved bits to recognized registers are not rejected.
The option does not diagnose unmapped memory outside MMIO or validate all peripheral
semantics. A reported unknown register may be real hardware that is not implemented.
The diagnostic does not roll back an instruction or an I2C transaction's earlier
effects; use it to identify the access, then fix or implement it and restart.

## Temporary boot paths

CLI options `--sd`, `--nand`, `--boot9`, `--boot11`, and `--firm` set session overrides before scripts
load. Lua can change or clear them:

```lua
emu:setPathOverride('sd', 'alternate.img')
emu:start()  -- or emu:reset() if already booted
local paths = emu:getPaths()
console:log(paths.mounted.sd)
emu:clearPathOverride('sd')
emu:reset()  -- now uses the saved SD path
```

Names are `sd`, `nand`, `boot9`, `boot11`, and `firm`. `getPaths()` returns `saved`, `effective`
(next boot), and `mounted` tables; `mounted` is empty without a core. Overrides are
resolved to absolute paths when supplied, validated, and checked again before reboot.
Preflight validation failure preserves the current core. A later construction failure
(for example a file disappearing after validation) leaves the session stopped.
Boot ROMs must contain at least 64 KiB. SD/NAND overrides must open read/write, or read-only with `--copy-on-write`.

Changing a path never hot-swaps an image. Overrides survive emulator resets, script
reloads, and scripting-environment resets, until explicitly cleared or process exit.
Saved Path Settings still edits the persistent values. The title indicates active
overrides; saving settings never persists those overrides. The images themselves retain
normal writable behavior unless `--copy-on-write` is selected. `firm` is always empty in `saved`; it has no persistent setting.

## Copy-on-write storage for testing

`--copy-on-write` keeps guest SD, NAND, and MCU RAM writes in a sparse in-memory
overlay. It opens SD/NAND backing images read-only and does not create or update
`mcu_ram.bin`. Guest writes still succeed and subsequent reads see them.

```sh
3beans --headless --copy-on-write --firm homebrew.firm --script test.lua
```

Both SD/MMC controllers share the overlay. It survives emulator resets, stop/start,
and scripting resets for the lifetime of the session; starting a new process
starts from the backing files again. Mounted path reporting continues to show
the backing image paths. Changing to another path selects a separate overlay;
returning to the same path restores its pending writes.

Overlay pages are allocated only when written, so memory use grows with modified
storage. They are never committed or exported, including on script failure or
application exit. This is writable guest storage with discarded persistence,
not a simulation of a card's physical write-protect switch. It is not a snapshot
against another process changing the backing files while the emulator is running.

This process-only option applies in both desktop and headless mode and is not
saved to `3beans.ini`. It covers SD, NAND and MCU RAM; cartridge saves and explicit
Lua filesystem operations retain their normal behavior.

## Direct homebrew FIRM loading

Load a host build directly without copying it into your SD image:

```sh
3beans --firm build/my-homebrew.firm --sd test.img
```

On desktop, this starts the FIRM automatically when no `--script` is supplied.
**System → Restart** rereads the FIRM file, so rebuilding and restarting is sufficient
to test the next version. Boot ROM paths still come from saved settings or `--boot9`
and `--boot11`. The SD/NAND images remain available to the payload as storage.

For automated tests:

```sh
3beans --headless --firm build/my-homebrew.firm --sd test.img --script test.lua --timeout 60
```

```lua
emu:start()  -- loads the --firm selection, initially paused
for i = 1, 120 do emu:runFrame() end
emu:screenshot('ui.png')
emu:loadFirm('build/another.firm')  -- selects and boots immediately, initially paused
emu:reset()                       -- rereads that same host file
emu:clearPathOverride('firm')
emu:reset()                       -- returns to the normal boot-ROM/SD/NAND boot chain
```

`emu:setPathOverride('firm', path)` selects the next boot without replacing the current
core. `emu:loadFirm(path)` also reboots, returns true on success, and restores the previous
selection on failure. Header, range, entrypoint, overlap, and SHA-256 checks happen before
the current core is destroyed. Clearing the override does not reboot until requested.
The FIRM selection survives Stop, emulator resets, and Reset scripting, and never enters
`3beans.ini`. A failed rebuild or truncated FIRM leaves the current core available.

This is a homebrew handoff, with these conventions:

- Unencrypted FIRM sections load into ARM9 RAM (first 1 MiB), VRAM, DSP/AXI WRAM,
  or the first 128 MiB of FCRAM. Section offsets/sizes use 512-byte alignment and
  destinations use 4-byte alignment. RSA signatures are not required.
- ARM9 starts in supervisor mode with IRQ/FIQ disabled and MPU/caches disabled.
  ITCM/DTCM are enabled; `r0` is argc, `r1` points to argv in the `0x01FF8000` ITCM
  mirror, and `r2` is `0xBEEF`. `argv[0]` is the conventional `sdmc:/boot.firm` name;
  it does **not** create a file on the SD or expose the host path to the guest filesystem.
- FIRM header byte `0x10`, bit 0 requests initialized BGR8 framebuffers. When set,
  argc is 2 and `argv[1]` describes two framebuffer sets at `0x18300000`/`0x18400000`,
  with bottom screens at `+0x46500`. GPU engines are enabled (`CFG11_GPU_CNT = 0x1007F`)
  for fills and copies as well as display output. LCD controllers are out of reset,
  signals are routed, PWM is enabled at Luma's default brightness, and MCU panel and
  backlight rails are on. Boot power operations are complete with no stale completion
  interrupts. Otherwise argc is 1 and GPU/LCD setup belongs to the payload. Sections
  must not overlap requested framebuffers.
- ARM11A starts at its entrypoint with MMU/caches and interrupts disabled. A zero
  entrypoint leaves it polling `0x1FFFFFFC`, allowing ARM9 to launch it later. The top
  1 KiB of AXI WRAM is reserved for this handoff.
  Both ARM and Thumb entrypoints are supported; ARM9 must have a nonzero entrypoint.
- ARM11B (core 1) starts in standby with interrupts masked in CPSR, its interrupt
  interface enabled, and the global distributor enabled. To launch it, write an ARM
  or Thumb entrypoint to `0x1FFFFFDC` and send SGI 1 to core 1. A mailbox write alone,
  an unrelated interrupt, or a zero entrypoint does not launch it. The boot SGI remains
  pending for the payload to acknowledge, as with boot11. On New 3DS, cores 2/3 remain
  powered off until the payload starts them through the normal hardware registers.
- Both 64 KiB boot ROM dumps are still required: payloads such as GodMode9 call
  unprotected boot-ROM routines. Protected halves are locked at handoff. Direct loading
  skips boot-ROM execution and does not reproduce its AES key setup, OTP caches, or the
  entire hardware state left by boot9strap. NAND decryption and payloads relying on that
  state may require normal boot instead. This does not add Horizon or GBA-mode support.

### Entry-state reference

These values describe a fresh direct boot, before any payload instruction or
mailbox stub executes. They are 3Beans conventions, not promises made by every
console loader. A payload should establish its own stack, exception vectors and
memory protection before relying on them.

| State | ARM9 | ARM11A |
| --- | --- | --- |
| CPSR, ARM entry | `0xD3` (Supervisor, IRQ/FIQ masked) | `0x1D3` (Supervisor, A/I/F masked) |
| Thumb entry | Add `0x20` to the CPSR above | Add `0x20` to the CPSR above |
| Supervisor SP | `0x08000000`, descending into the top of the ITCM mirror | `0`; payload must initialize it before using a stack |
| LR | `0` | `0` |
| General registers | `r0=argc`, `r1=0x01FF8000`, `r2=0xBEEF`; `r3`–`r12=0` | `r0`–`r12=0` |
| CP15 control (`c1,c0,0`) | `0x52078`: high vectors, TCMs enabled, MPU/caches disabled | `0x54078`: low vectors, MMU/caches disabled |
| TCM configuration | DTCM `c9,c1,0=0xFFF0000A`; ITCM `c9,c1,1=0x24` | Not applicable |
| Protection configuration | Region enable bits and permission registers initially zero | TTBR0/TTBR1, TTBCR and DACR initially zero |

ARM11B starts at the standby stub with CPSR `0xD3`, SP/LR and general registers
zero, and the same CP15 control value as ARM11A. ARM11C/D remain halted. Unused
banked registers and SPSRs start at zero in the emulator. No ARM11 stack or
translation table is supplied. A zero ARM11A entry selects the polling stub;
its instructions subsequently change `r0`/`r1` before jumping to the mailbox entry.

FIRM section copy-method values 0/1/2 are accepted but all sections are copied
directly into RAM by the loader. This does not exercise NDMA/XDMA or generate DMA
watchpoints. CPU copying also occurs in the inspected
[Luma chainloader](https://github.com/LumaTeam/Luma3DS/blob/144f55305ec3e62b6e25207865df527b31abae1e/arm9/source/chainloader.c)
and [boot9strap copy routine](https://github.com/SciresM/boot9strap/blob/934e10092a9caab0dbc83038449878862b7fc7f7/stage2/arm9/source/chainloader_entry.s).

### Loader profiles

There is currently no `--handoff luma|gm9|b9s` selector. Such profiles are deferred:
matching a loader requires a pinned version and its boot history, not just a
different `r2` or stack constant. For example, the inspected Luma revision sets
an ITCM stack top at `0x01FFB800`, then runs C chainloader code whose local argument
arrays and call frames determine the actual handoff SP and argv. Its final jump
sets `r2=0x4BEEF`; ARM11 uses a loader-initialized stack and polling code.
See its [ARM9 entry assembly](https://github.com/LumaTeam/Luma3DS/blob/144f55305ec3e62b6e25207865df527b31abae1e/arm9/source/start.s),
[linker script](https://github.com/LumaTeam/Luma3DS/blob/144f55305ec3e62b6e25207865df527b31abae1e/arm9/linker.ld),
and [ARM11 entry assembly](https://github.com/LumaTeam/Luma3DS/blob/144f55305ec3e62b6e25207865df527b31abae1e/arm11/source/start.s).

The pinned boot9strap assembly encodes its minor version in the high half of
`r2` and translates argv pointers between ITCM mirrors. Consequently 3Beans'
`0xBEEF` describes the argument convention, not an exact boot9strap version or
complete machine-state snapshot. Use normal NAND/SD boot through the desired
loader when testing dependencies on its actual entry state. Future synthetic
profiles need captured hardware entry records and versioned fixtures covering
banked registers, CP15, shared memory and peripheral state; no GodMode9-specific
profile is claimed by the generic handoff.

### Memory faults and instruction diagnostics

ARM and Thumb `UDF` instructions enter the undefined-instruction exception on ARM9
and ARM11, preserving the saved status and return address. Other unimplemented
instructions trap by default, or can be logged and skipped using
`--skip-unhandled-instructions`. Invalid ARM11 first- and second-level
translation descriptors now raise data or prefetch aborts, with DFSR/IFSR and FAR
reporting. Prefetched faults are committed only when the faulting instruction
reaches execution, so a branch can discard them. Debugger/Lua virtual reads of
unmapped translations report a host error without injecting a guest abort; physical
memory access remains available for inspecting and repairing page tables.

ARM11 domain, AP/APX and execute-never checks now raise section/page faults for
the current CPU privilege. Legacy page subregion permissions are checked at
1 KiB boundaries; domain-manager access bypasses permissions. Debugger/Lua
virtual accesses also respect the selected CPU's permissions and report host
errors without changing guest fault registers. CP15 translation queries check
their requested privilege and read/write access, reporting failures in PAR.

With XP and ForceAP enabled, cleared AP[0] bits raise access-bit faults during
table walks, before domain checks. Repairing AP[0] does not require a TLB flush.

ARM11 data MMU/alignment faults and external descriptor-walk failures write
WFAR with the access PC + 8 in ARM state or + 4 in Thumb state. This follows
DDI0360F Table 5-12's processor update (architecturally UNPREDICTABLE), with
marker-preset console probes confirming both-state translation faults and an
ARM alignment fault. Guest abort handlers can read and save the updated value.
Prefetch aborts preserve DFSR/FAR/WFAR; BKPT writes instruction debug-event
status 2 to IFSR while preserving those data registers. Its saved abort LR is
the instruction + 4 in both ARM and Thumb state on ARM9/ARM11. UND and SVC
preserve all four fault registers. Logical inspection and condition-failed
accesses do not commit guest fault-register updates.

ARM9 MPU checks now enforce eight regions with separate instruction/data
permissions, including TCM accesses. The highest-numbered matching region wins;
uncovered addresses abort when the MPU is enabled. Standard and extended CP15
permission views share state. ARM9 does not have ARM11-style fault-status registers.
Cacheable/bufferable attribute registers retain values. The optional
[cache coherence diagnostics](#cache-coherence-diagnostics) use those policies
to track maintenance hazards; memory values remain flat.

ARM11's SCTLR A bit enables strict halfword/word data-alignment checks before
translation, permissions or split accesses. Rejected accesses raise a data abort
with alignment DFSR status, read/write direction and the original FAR address.
With U=1,A=0, unaligned halfword/word scalar accesses are allowed only to Normal
memory. Strongly Ordered and either Device type raise alignment aborts before
the access can split into bytes, including at page and legacy subpage boundaries.
The memory type follows the cached descriptor and current TEX remapping controls.
MMU-off data defaults to shared Strongly Ordered memory even with the data cache
enabled; TRE can remap that default through PRRR/NMRR slot zero. The resulting
type governs both alignment and modeled external-abort precision. Tests needing
byte-exact unaligned Normal access must establish that memory type explicitly.
LDRD/STRD check the whole access before either word: U=0,A=1 requires eight-byte
alignment, while U=1 requires four-byte alignment even with A=0. ARM946E-S
reserves the A bit and does not gain this ARM11 control. These rules follow the
[ARM11 MPCore TRM, chapter 4](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2).
Exclusive halfword/word/doubleword accesses require natural 2/4/8-byte alignment
when either A or U is set; byte exclusives have no alignment restriction.
Alignment is checked before changing load destinations, store status, or memory,
including STREX with no matching reservation. STREX checks translation and write
permission even when its reservation fails; a failed reservation issues no target
data access.
CLREX is decoded before the overlapping PLD pattern and clears the local
reservation; it no longer silently behaves as a prefetch hint.
Exclusive monitors tag physical address ranges with the access size. A smaller
STREX wholly covered by that range can succeed, including through a virtual alias.
Ordinary stores by the same CPU retain its local reservation, and every nonfaulting
STREX attempt consumes it. In coherent Shared memory, a store by another
participating ARM11 anywhere in the reserved physical address's aligned 32-byte
line invalidates it, even when writing the same bytes. Non-Shared memory uses
only the local monitor, so peer stores leave that reservation intact. Coherent
qualification uses MMU/C, effective inner WB, ACTLR.SMP and SCU enable when
LDREX establishes the tag. Successful STREX does not read memory for a value
comparison. Explicit D-cache invalidation clears local reservations for the
selected 32-byte physical cache line or whole cache, with or without diagnostics;
cleaning alone, I-cache operations and barriers preserve them. Cache contents
and eviction remain unmodelled. The noncoherent Shared path retains a logical
CPU-only external monitor over the loaded byte range; exact external-monitor
granules, ARM9 and device transactions are not established by the available
captures. Uncontended LDREX/STREX remains supported on all seven observed
memory types, including Strongly Ordered and both Device types.
ARM LDM/STM and Thumb LDM/STM/PUSH/POP check word alignment when A or U is set
before any transfer or writeback, including user-register forms and stack
operations with LR/PC. Their alignment faults report the first transfer address
and preserve the caller's registers and stack pointer.
RFE and SRS apply the same word-alignment rule to the first word of the return
frame before changing PC/CPSR, storing return state, or updating the base/stack.
SRS in a mode without an SPSR and RFE in User mode raise Undefined, including
when instruction skipping is enabled. System-mode SRS follows the captured
MPCore result; rejecting the architecturally UNPREDICTABLE User forms prevents
access to privileged return state. RFE reads both frame words in the source
mode's byte order before restoring CPSR, forces its mode bit 4 to one, and writes
back to the original register bank. Failed frame accesses preserve that base.
LDRD/STRD use architectural register pairs across register banks and retain
their original memory addresses when the base overlaps the pair. ARM9 LDRD
writeback occurs between the two destination writes; ARM11's loaded values win.
Stores snapshot both source words before writeback. The captured r14 pair loads
LR and ignores the PC destination on ARM11; ARM9 branches through its second
word. STRD stores PC as instruction + 8 on ARM11 and + 12 on ARM9. ARM11 LDREXD/
STREXD reject odd pairs; their r14 form ignores the PC load and stores the
architectural PC-read value. These restricted forms follow console observations
where the architecture leaves the result UNPREDICTABLE.
Unaligned PC-load corner cases and legacy U=0 data layout remain incomplete.
Physical bus decode and its modeled failing slaves are
described below. LDRT/STRT and their byte variants
now force User permissions for ARM9/ARM11 data accesses even from privileged code;
instruction fetch and CPU mode retain the executing privilege.
Multi-access instructions and cross-page partial-access restart semantics require
further coverage.

CPU bus accesses now raise external aborts for these documented cases:

The physical decoder also rejects addresses outside the published ROM, RAM and
I/O windows with a decode-error external abort (status 8, ExT/SD clear). This
includes `0xF0000000` with the MMU/MPU disabled, and MMU mappings that point there.
The decoder covers low/high ARM11 boot-ROM mirrors, high ARM9 boot ROM, ARM9
internal RAM, VRAM, gated extra memory, DSP/AXI WRAM, FCRAM and the I/O aperture.
TCM selection precedes ARM9 external-bus decoding; an enabled private TCM overlay
remains usable, while MPU permission alone cannot make an external slave exist.
ARM11 accesses to `0x10000000`–`0x100FFFFF` fail on the ARM9-private register bus;
ARM9 accesses to `0x10200000`–`0x17FFFFFF` fail on the ARM11-only register bus.
An unknown register within an accessible I/O window retains the unknown-register
diagnostic behavior. Register implementation coverage does not define bus decode.

This decoder follows the [3dbrew physical memory map](https://www.3dbrew.org/wiki/Memory_layout),
[GBATEK memory/I/O map](https://problemkaputt.de/gbatek.htm#3dsmemoryandiomap), and
the [AXI default-slave decode-error rule](https://documentation-service.arm.com/static/5f915920f86e16515cdc3342)
(IHI0022B 7.2.4). It is a documented-map model, not a console measurement of every
address. Undocumented physical mirrors and fine-grained unused I/O slave slots
can require further decode rules.

| Physical region or condition | Failing CPU accesses |
| --- | --- |
| `0x17E00B00`–`0x17E00FFF`, MPCore reserved | ARM11 reads, writes and instruction fetches |
| `0x10400800`–`0x10400BFF`, `0x10402000`–`0x10403FFF`, GPU holes | ARM11 reads/writes; corresponding holes in GPU write aliases also fail |
| `0x10404000`–`0x1041FFFF`, GPU write-only mirrors | ARM11 reads; valid register writes reach the canonical GPU register |
| `0x1FF00000`–`0x1FF7FFFF`, DSP WRAM slot with no enabled bank | ARM9/ARM11 reads, writes and instruction fetches |
| `0x28000000`–`0x2FFFFFFF`, extended FCRAM with New-3DS clock mode off | ARM9/ARM11 accesses |
| `0x1F000000`–`0x1F3FFFFF`, QTM without `CFG11_MPCORE_CNT.bit0` | ARM11 accesses |
| `0x08100000`–`0x0817FFFF`, extended ARM9 RAM without `CFG9_EXTMEMCNT9.bit0` | ARM9 external-bus accesses; an enabled TCM overlay remains usable |
| `0x17E10000`–`0x17E10FFF`, L2C | ARM11 accesses outside New-3DS clock mode, plus byte/halfword data reads even when enabled; L2C register contents are still unimplemented |
| `0x10310000`–`0x10311FFF`, capture FIFO | CPU reads; use CDMA to consume capture output |

`CFG11_NULLPAGE_CNT` (`0x10140100`) traps ARM11 **data** accesses to physical
`0x00000000`–`0x00000FFF` when bit 0 is set. Instruction fetches and boot-ROM
mirrors at `0x10000`/`0xFFFF0000` are exempt. Bit 16 latches a null-page data
access and is cleared by writing zero; writing one does not set/clear it. Reset
readback is `0x10000`. Byte-lane writes retain the other fields. Selection uses
the translated physical address: a high VA mapped to physical zero is trapped,
and a low VA mapped to RAM is not. Permission-denied accesses do not reach this
bus trap or latch its flag.

ARM9 and Strongly-ordered ARM11 data bus failures are precise: status 8 with the
decoded domain and WnR. The null-page trap also sets the observed ExT bit 12.
FAR retains the modified virtual address. Precise ARM11 external aborts write
WFAR as the access PC + 8 in ARM state, matching the console captures; the Thumb
choice is PC + 4. This does not implement hardware watchpoint exceptions.

ARM11 Device and Normal-memory failures instead queue an imprecise external
abort (status `0x16`, encoded as `0x406` in DFSR). Delivery occurs at an instruction
boundary with CPSR.A clear, without writing FAR or WFAR. Device/noncacheable
reads become ready at the next boundary. Buffered writes and enabled inner-WB
linefills allow one following instruction to retire; DSB explicitly drains the
delay. CPSR.A holds a ready abort until unmasked. SWP to Device/noncacheable
memory remains precise. A WB store/SWP reports its failed linefill read, WnR = 0.
Memory types include PRRR/NMRR remapping and SCTLR.C. One pending cause is
retained per core (first error wins), and CPU initialization clears it. Pending
unmasked errors cannot strand a CPU in WFI/WFE. Failed imprecise loads return a
deterministic zero filler; guest software must not rely on that value.

Prefetch aborts preserve DFSR/FAR. Failed first/second-level descriptor reads report status 12/14, with
the domain on second-level data walk failures, and translation queries report
the walk status in PAR. These are distinct from invalid-descriptor faults.
Faulting bus transactions do not notify data watchpoints, and faulting writes do
not update destination memory, its write tag or peer exclusive monitors. Prefetch
faults can be discarded by a branch, and repairing a DSP mapping permits a guest
abort handler to return and retry.

An ARM11 stack crossing an unmapped guard page raises a guest data abort even
when physical DSP RAM exists underneath it. Recursive ARM/Thumb probes exercise
this with guest-written abort handlers, separate banked exception stacks and
high/low vectors. The host interpreter does not recurse for guest `BL` calls.
These tests verify exception transport and protected memory; they do not make
a guest handler safe if it overwrites its own live exception stack.

PLD can set the null-access latch for an enabled inner-WB mapping but never
raises an abort. SO, Device and noncacheable hints do not reach the data bus.

Logical debugger/Lua accesses use CPU bus checks and can therefore set the
null-page access flag, but report errors without recording or queuing a guest
exception, including from an instruction or watchpoint callback.
Raw physical/domain inspection bypasses these checks and does not set the flag;
it can inspect or repair memory without a guest abort. Device/DMA accesses retain
their separate paths. The pending model reproduces the selected console access/
DSB/unmask sequences; it is not a cycle-accurate cache or write-buffer model.
Undocumented decode aliases, finer I/O slave coverage, other hardware SLVERR/
DECERR qualifiers, outstanding transaction queues and full multi-access partial
effects remain open. Raw device/DMA paths do not yet share this CPU decoder.

GPU external controls at `+0x100`–`+0x3FF` and copy controls at `+0xD00`–`+0xFFF`
also use their documented 256-byte aliases, including through write-only mirrors.

Sources: [GBATEK CONFIG11](https://problemkaputt.de/gbatek.htm#3dsconfigconfig11registers),
[3dbrew CONFIG11](https://www.3dbrew.org/wiki/CONFIG11_Registers), and
[ARM11 MPCore TRM](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2),
sections 3.4.14–16, 5.10 and table 9-1; ARM DDI0100I A2.6.7; and the archived
instruction-test FIRM's `EXT_ABORT-SYS` captures from `261020-214209` and
`261020-214800` (build `7e4d611e75e1`). The corrected marker-preserving results
take precedence over older captures with stale FAR/WFAR values. Thumb external-abort WFAR and
the fixed buffered-completion delay are emulator choices, not direct console
measurements. No new physical-console measurements are claimed.

The ABI follows [boot9strap's chainloader](https://github.com/SciresM/boot9strap/blob/934e10092a9caab0dbc83038449878862b7fc7f7/stage2/arm9/source/chainloader.c)
and [entry handoff](https://github.com/SciresM/boot9strap/blob/934e10092a9caab0dbc83038449878862b7fc7f7/stage2/arm9/source/chainloader_entry.s).
Automated tests cover synthetic payloads on Old and New 3DS, delayed ARM11 launch,
core 1 mailbox/SGI handoff (including ARM/Thumb, early interrupts, null entrypoints,
and reset), GPU fills/copies, framebuffer output, rebuilding/reset, malformed files,
and returning to normal boot. They also cover
the fixed ARM11 interrupt-controller aliases used by GodMode9 during LCD initialization
and reading an SD card with its default block length, as open_agb_firm does.
LCD reset, signal blanking, color fill, PWM enable/zero duty, controller power, and
MCU backlight power affect captured and displayed output. LCD I2C reads use address/data
pairs via register `0x40`; the controllers report revision 1. MCU power changes complete
synchronously. Analog startup delays, calibrated luminance, and adaptive backlight
processing are not modeled.
GodMode9 v2.2.3 (20260331144941) has been checked on macOS for direct boot, browsing
the SD card, and resetting. open_agb_firm nightly `401c3dff900f658d3edf77ababcfaf5dca54a0a8`
has been checked for reaching its file selector, navigating directories, and resetting.
These checks do not establish full crypto/NAND functionality or GBA game support.

## Execution and events

| Method | Result |
|---|---|
| `emu:start()` | Boot if no core exists; initially paused |
| `emu:reset()` | Reconstruct the core with effective paths; initially paused |
| `emu:stop()` | Unload the core |
| `emu:pause()` / `resume()` | Pause execution / enable continuous desktop execution |
| `emu:runFrame()` | Advance to the next completed frame; return `"frame"`, `"paused"`, `"poweroff"`, or `"reboot"` |
| `cpu:step([timeoutMs])` | Advance until this CPU executes one instruction; return `"step"`, `"paused"`, `"timeout"`, `"poweroff"`, or `"reboot"`; default 1000 ms |
| `emu:getPowerRequest()` | First MCU system-power command byte, or zero if none; reset or the reboot itself clears it |
| `emu:currentFrame()` / `currentCycle()` | Frame and master-clock counts since boot/reset, continuing across guest reboots |
| `emu:frequency()` / `frameCycles()` | Master clock frequency and integer cycles per frame |
| `emu:loadFile(path)` | Select a cartridge and reboot; returns true |
| `emu:loadFirm(path)` | Select a host homebrew FIRM and reboot; returns true |
| `emu:screenshot(path)` | Write the latest completed combined 400×480 display as PNG |

Stepping advances the shared scheduler: other CPUs and devices can progress before the
selected CPU's next instruction. While a halted selected CPU waits for its host-time deadline, other CPUs, devices,
and frame callbacks continue to advance. Halted CPUs time out; ARM11C/D are unavailable in Old
3DS mode. `runFrame()` starts explicit execution even if paused. Screenshots require a
completed captured frame and do not consume the desktop presentation queue. Captures
remain current even if the desktop presenter falls behind.

```lua
local id = callbacks:add('frame', function()
    if emu:currentFrame() == 120 then emu:pause() end
end)
callbacks:remove(id)
```

Emitted events are `start` (new boot, including `reset()` without a core), `reset`
(restart of an existing core), `stop` (before unload), and
`frame` (after completed display capture), `poweroff`, `reboot`, and `dma` (data access records described below). Registrations run in registration order.
New callbacks wait until the next event; removed callbacks are skipped immediately.
Other event names may be registered for script compatibility, but are not emitted.
Lua state and registrations survive resets; frame/cycle counts reset.

Callbacks may inspect/mutate memory and registers, change input, update registrations,
and request pause. They may not start/stop/reset/load a core, step, or advance a frame
recursively. Uncaught errors produce tracebacks, disable the failing registration, and
pause desktop execution. They fail a headless run even if a surrounding `pcall` catches
the frame-advancement error.

### DSP data-port reads

DSP_PDATA (`0x10203000`) consumes one halfword from the DSP read FIFO. Check
DSP_PSTS (`0x1020300C`) bit 6 (not empty) before reading. Both LLE and HLE return
zero for an empty read and leave the FIFO, transfer address, configuration and
status unchanged. This is a deterministic emulator fallback: the hardware value
of an empty read is undocumented. It is not evidence that firmware can safely
omit the readiness check. Valid transfers can be started again after an empty
read, and draining a transfer still clears the full/not-empty flags normally.

References: [3dbrew DSP registers](https://www.3dbrew.org/wiki/DSP_Registers)
and [GBATEK Teak host ports](https://problemkaputt.de/gbatek.htm#dsiteakioportsonarm9side).
Neither source specifies the empty-read value. Guest misuse of this port must
not corrupt the host's FIFO storage or terminate the emulator.

### Y2R conversion coverage

Both converters implement all five input formats: 8-bit planar 4:2:2/4:2:0
(0/1), padded 16-bit planar 4:2:2/4:2:0 (2/3), and packed YUYV (4). Padded
samples use their low byte; packed input uses the independent FIFO at
`0x10302180` (Y2R0) or `0x10332180` (Y2R1), with 128-byte register windows.
Y2R1 writes are ignored on Old 3DS. Width-register zero represents 1024 pixels;
readback retains the encoded zero.

Programmable coefficients include the documented conversion bias. RGBA8, RGB8,
RGB5A1 and RGB565 output, clockwise rotation of each eight-line strip, and 8x8
Morton layout are supported. Rotation rearranges each strip independently;
software still needs to arrange the strips into a rotated complete frame.
Linear output emits only the declared final lines. Packed camera input requires
one line of lookahead before each non-final strip, retaining it for the next.

Input requests select the active format's FIFOs. Packed YUYV uses request 9 on
CDMA0/1 for Y2R0, or request `0x15` on CDMA1 for Y2R1. Output uses `0x0A`/`0x16`.
The New 3DS clock/FCRAM mode must enable CDMA1 before accessing that controller.
Route Y2R0's shared request lines through `CFG11_CDMA_PERIPHERALS` when choosing
CDMA1; see the CoreLink routing details below. Y2R1's request inputs are fixed
to CDMA1.
Control bits 22/23 gate the external request lines independently of latched
status bits 24–28. Completion interrupts `0x4B`/`0x4E`, when enabled by bit 30,
occur when the finished conversion's last output word is read. Stopping a
conversion lowers input requests; FIFO contents are retained in this model.

Limits: FIFOs are unbounded, conversion advances by strips, and cycle timing,
backpressure, full FIFO-reset semantics and planar lookahead are unverified.
Spatial/temporal dithering and the strobe register remain unimplemented. Tiled
output requires a height divisible by eight; unsupported partial tiles stop
without output. Zero height also stops without output. These deterministic
choices do not define hardware's invalid-configuration behavior. Odd-height
90/270-degree rotations use regular rectangular output; hardware's reported
misalignment quirks are not reproduced.

References: [GBATEK Y2R registers](https://problemkaputt.de/gbatek.htm#3dsvideoy2rregistersyuvtorgbaconverter),
[3dbrew register inventory](https://www.3dbrew.org/wiki/Y2R_Registers),
[libctru Y2R interface](https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/y2r.h),
and [Azahar's width encoding note](https://github.com/azahar-emu/azahar/blob/master/src/core/hle/service/cam/y2r_u.cpp).
Tests are reference-derived emulator regressions, not new console measurements.

### SD/MMC capacity and initialization

CMD9 now returns a nonzero, image-derived CSD in the controller's shifted long-response
layout. SD images up to 2 GiB use legacy CSD geometry; larger images use SD CSD v2
with 512-KiB capacity units. Legacy geometry rounds down to an encodable size;
images smaller than 2 KiB report the minimum 2-KiB geometry. V2 capacity rounds
down to 512 KiB and saturates at 2 TiB. NAND uses legacy MMC geometry, capped at
2 GiB. These are synthetic card descriptions, not copied physical-card registers.

CMD2 and CMD10 return a separate synthetic SD CID through either controller.
The profile uses MID `0xFF`, OEM `3B`, product `3BEAN`, revision 1.0 and a fixed
January 2023 date. These are emulator identity fields, not an allocated physical
manufacturer identity. Its nonzero 32-bit serial is derived from the configured
SD path and logical image size, so data writes, resets, reinsertion and bus-mode
negotiation retain the identity; changing the configured path or resizing the
image represents different virtual media. The serial uses the first four
SHA-256 bytes in little-endian order over the path bytes, a NUL separator and
the eight-byte little-endian size, with zero replaced by one.

SD CID and CSD expose native bits 127:8 in the shifted TMIO R2 register layout;
the controller omits the CRC/end byte. Selecting the NAND port returns the exact
CID response words stored in the NAND dump, preserving NAND encryption inputs.
CID fields follow section 5.2 of the SD Association's
[Physical Layer Simplified Specification 2.00](https://www.sdcard.org/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver2.00.pdf)
and [GBATEK's CID description](https://problemkaputt.de/gbatek.htm#dsisdmmcprotocolcidregister128bitcardidentification).

SDHC sector addressing is enabled only after ACMD41 with both a supported voltage
window and HCS set, for an image larger than 2 GiB. A high-capacity image does not
report ready when HCS is missing. Zero-voltage OCR inquiries do not initialize the
card. Negotiated addressing is shared between controllers and cleared by CMD0,
including when CMD0 cancels a pending APP_CMD. Smaller cards stay byte-addressed
even when the host offers HCS.

SD CMD2 advances a ready card to identification state; CMD10 preserves its state.
CMD3 assigns RCA 1; CMD7 updates select/deselect status. ACMD6 and ACMD42 are
accepted without modelling serial-bus electrical behavior. CSD fields and capacity
formulas follow [GBATEK's SD/MMC reference](https://problemkaputt.de/gbatek.htm);
response packing is also checked against libn3ds's TMIO reconstruction.

SD CMD6 returns a 64-byte switch-status block through either FIFO width. Group 1
supports default (0) and high-speed (1) modes; other groups support only their
default function. Check mode leaves selection unchanged; set mode cancels all
changes if any group requests an unsupported function. `0xF` retains the current
selection. The synthetic profile reports 100 mA maximum current for valid
selections, zero for invalid ones, and no busy functions. CSD advertises class 10
and reports 25/50 MHz according to the selected mode. The SD SCR reports SD 2.00 with
1-bit and 4-bit bus support. This is a partial protocol model, not full SD 2.00
conformance.

CMD6, ACMD13 and ACMD51 data ends with DATAEND shortly after it reaches the FIFO,
even if the host never reads it, or once the FIFO is drained if that happens first.
GBATEK describes DATAEND as marking the end of the data block; GodMode9 relies on it
by ignoring its CMD6 data. Sector reads still end only when the FIFO is drained.

Selection is shared between controllers, survives host-controller reset, and
returns to default on CMD0. CMD6 outside transfer state, with reserved argument
bits set, or on the legacy MMC profile returns card-status ILLEGAL_COMMAND.
The legacy NAND profile retains a zero SCR discovery block. Advertising the
SD-only capability bits there makes Boot9 request an unsupported switch-function
data transfer and stalls normal boot. This compatibility behavior does not
implement a complete eMMC command set. A normal-boot chainloader investigation
is recorded in [instruction-test-chainloader.md](instruction-test-chainloader.md).
Switching takes effect at command dispatch: serial timing, the eight-clock
post-data switching interval, and high-speed throughput are not simulated.
Layouts and query/set rules follow the SD Association's
[Physical Layer Simplified Specification 2.00](https://users.ece.utexas.edu/~valvano/EE345M/SD_Physical_Layer_Spec.pdf),
sections 4.3.10 and 5.3/5.6; libn3ds's driver provides an independent consumer of
the high-speed support bit.

For SDHC tests without a large physical allocation, use a sparse image with a
logical size above 2 GiB on a filesystem that supports it. The regression suite
uses sparse 3-GiB and 5-GiB images on POSIX. Storage contents still need a suitable
partition/filesystem if the guest mounts one; raw-block tests need neither.

Full command-state validation remains incomplete, and commands not listed here
may retain their earlier stubs. Capacity/alignment errors and physical slot
inputs are described below.

### SD card insertion, removal and lock tab

With a running emulator, use strict boolean arguments to control the single
physical SD slot shared by both controllers:

```lua
emu:start()
local state = emu:getSdCardState() -- fresh {inserted = true, writeProtected = false} table
emu:setSdCardState(false, false)  -- remove the configured card
emu:setSdCardState(true, true)    -- reinsert it with the mechanical lock tab set
emu:runFrame()
```

These methods also work in Lua callbacks. The selected slot state survives
`emu:reset()` and stop/start within the session, without changing saved settings.
Insertion requires an already open configured SD image; a failed insertion
leaves both inputs unchanged. This API reuses that image rather than replacing
its contents or path. Initially, an available image is already inserted and
qualified; a missing optional image starts absent. This initial-state choice
preserves the existing boot contract rather than simulating power-on debounce.

At either controller's `+0x1C`, bit 3 latches qualified-card removal and bit 4
latches qualified insertion. Read-only bit 5 is qualified presence; bit 7 is one
when a card is connected and unlocked, and zero when locked or absent. These
inputs always describe the SD slot, including while the NAND port is selected.
The getter reports physical connection immediately, before bit 5 qualifies.
Each host qualifies insertion independently using option (`+0x28`) bits 0–3:
codes 0–14 wait `1024 << code` HCLK cycles; code 15 waits 256 HCLK cycles.
HCLK is one quarter of the master clock, so the default code 14 takes about
250 ms of emulated time. Changing that field restarts an outstanding counter.
Host reset holds off qualification; removal cancels it. Already-qualified switch
levels survive host reset. A lock-tab change alone does not generate a card edge.

Event flags are write-zero-to-clear and honor the IRQ mask. A new STATUS event
raises an IRQ only when the aggregate unmasked STATUS request changes from low
to high; clearing ARM9 IF alone cannot retrigger a held request. Masking all
active events and unmasking them can produce another edge. FIFO32 interrupt
edge detection remains a separate domain. At `+0xF6`, the nonremovable eMMC
write-protect input reads zero; `+0xF8` reports its presence in bit 2.

Removal cancels queued SD blocks and withdraws their DMA request on either
controller, even if its selected port changed after dispatch. Completed blocks
and prefetched host FIFO bytes remain available; draining them cannot complete
or restart the aborted transfer. eMMC operations remain independent. Removal
also clears the SD card's negotiated protocol state. While absent, commands
requesting a response time out without dispatch or response-register changes;
no-response commands still complete. Absence does not consume a pending
injected response fault.

The mechanical tab is a host sensor: card circuitry does not know its position,
so a raw write command that ignores the locked input can still write. This is
independent of `--copy-on-write`, which protects backing files. Register bits and
counter units follow [GBATEK](https://problemkaputt.de/gbatek.htm#dsisdmmcioportsinterruptstatus)
and [3dbrew](https://www.3dbrew.org/wiki/EMMC_Registers); the tab's advisory
behavior follows section 4.3.6 of the SD Association's
[Physical Layer Simplified Specification 2.00](https://www.sdcard.org/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver2.00.pdf).
Switch bounce, partial insertion, image replacement, serial-line timing and
card-internal permanent/temporary write protection are not simulated.

### SD/MMC error-path testing

`emu:injectSdFault(controller, kind)` arms one fault on controller 0 or 1.
`kind` is `"crc"` or `"timeout"`; `"none"` cancels a pending fault.
Arming a second fault before the first is consumed is an error. The other
controller is unaffected. The selected SD/NAND port is determined when the
command is issued. Emulator reset/stop-start clears pending faults.

The next eligible response-bearing command fails before command dispatch.
No-response commands do not consume a fault; CRC faults also skip R3 responses,
which have no CRC. A failed application-command attempt consumes APP_CMD, so
retry it with a fresh CMD55 prefix. Injection is available from Lua callbacks.

```lua
emu:start()
emu:injectSdFault(0, "timeout")
-- Advance the guest; its next response-bearing command on controller 0 fails.
emu:runFrame()
```

Injected CRC errors set IRQ-status bit 17 and error-detail bit 8; command timeouts
set status bit 22 and detail bit 16. Error-detail bit 13 reads as one. Details
clear on the next command, while IRQ status remains sticky until acknowledged
by writing zero to its bits. Error interrupts honor the controller mask, including
delivery when a pending error is unmasked. These fields follow
[GBATEK's SD/MMC error-status description](https://problemkaputt.de/gbatek.htm)
and the libn3ds TMIO register definitions.

The response selector supports automatic, none, 48-bit, 48-bit/busy, 136-bit,
and OCR-without-CRC modes. Explicit “none” preserves response registers.
Requesting a response from a no-response command produces a command timeout;
a 48/136-bit length mismatch produces a response CRC error. Reserved response
selectors, unsupported command types, and explicit no-response plus data-transfer
configurations report illegal-command status (bit 31). Auto mode ignores the
manual data flags.

Failures do not publish command-complete or start a new data transfer, and leave
the previous response available. This is deterministic transport-failure injection,
not electrical fault simulation: error reporting is immediate, busy periods and
SDCLK-based timeout durations are not modelled, and previously queued transfers
are not cancelled by injecting a fault into a later command. Injection of
data-phase CRC/timeout faults remains unimplemented; automatic card capacity
and alignment errors are described below.

Controller soft reset (`+0xE0`, active-low bit 0), CMD12, and stop-action bit 0
cancel queued block reads/writes and withdraw the controller's DMA request.
Draining old read data after an abort does not complete or restart the transfer.
Soft reset clears response/error/IRQ flags, resets option to `0x40EE`, clears
stop-action and clock-control bits 8/10, and inhibits commands while held.
It preserves card addressing negotiation, image contents, and pending injected
faults. Resetting the emulated machine still clears injected faults.

Clock (`+0x24`), option (`+0x28`), and stop-action (`+0x08`) registers have
masked readback, including byte writes. Clock divisors, bus width, timeout fields,
and automatic-stop selection do not yet change serial-bus timing or block-count
termination. Option bit 14 reads as one; the undocumented bit 8 is retained.
The reset behavior follows [GBATEK's TMIO description](https://problemkaputt.de/gbatek.htm),
with 3DS offsets and stop-bit meaning checked against libn3ds `drivers/tmio.h`.
FIFO contents survive soft reset and FIFO16 reads zero while reset is held, but
hardware's FIFO pointer rewind and dual buffers are not modelled. A new read
replaces stale FIFO data; a new write discards old read data while retaining
host-prefilled write data. Precise automatic-CMD12 response/interrupt behavior
remains unimplemented.

The SD card accepts CMD16 byte lengths 1–512 without rounding. Zero and larger
values report R1 `BLOCK_LEN_ERROR` (bit 29) and retain the previous length.
SDHC memory commands always transfer 512 bytes. SD and NAND maintain separate
card status/length state shared by both controller interfaces. Host soft reset
preserves it; CMD0 restores the selected card's default state and block length.
Each memory command captures its port, addressing mode and byte length, so later
port/length writes cannot redirect an already queued storage operation.

Memory accesses stay within the capacity reported in CSD and the backing file.
An initially invalid range reports R1 `OUT_OF_RANGE` (bit 31), with command
completion and no data operation. A later invalid block in a multiple-block
transfer preserves prior blocks, latches the card error, and reports controller
data timeout (IRQ bit 19; detail bit 20 for reads, bit 21 for writes). The card
remains in DATA/RCV until stopped. The timeout is reported when that block is
scheduled; SDCLK-based timeout durations remain unmodelled. These are card/data
failures, separate from injected command-response failures.

The SDSC profile advertises partial writes and disallows block misalignment.
A write crossing a 512-byte boundary reports R1 `ADDRESS_ERROR` (bit 30).
For a first partial read crossing that boundary, only the prefix is valid:
the model supplies zero for the invalid tail, signals a read-data CRC error
(IRQ bit 17, detail bit 10), and reports `ADDRESS_ERROR` in the next R1.
Later misaligned blocks abort before another packet and report data timeout.
The three high card error bits clear when reported in an R1, independently of
controller IRQ acknowledgement; receiving an error on either controller sees
the same physical card status. CMD12/CMD0 stop pending work for that card on
both interfaces.

These paths follow the SD Association
[Physical Layer Simplified Specification 2.00](https://www.sdcard.org/wp-content/themes/sdcard-org/dl.php?f=Part1_Physical_Layer_Simplified_Specification_Ver2.00.pdf),
sections 4.3.2–4.3.4, Table 4-2 and card-status definitions, with TMIO bits from
[GBATEK](https://problemkaputt.de/gbatek.htm#dsisdmmcioportsinterruptstatus) and
3DS register locations from [3dbrew](https://www.3dbrew.org/wiki/EMMC_Registers).
The invalid-byte pattern and immediate error timing are emulator choices.
MMC blocks larger than the 512-byte FIFO still clip to 512; EXT_CSD, host/card
length mismatches, FIFO double buffering and a full command/state machine remain
unfinished. Tiny files below 2 KiB retain the minimum CSD geometry, but accesses
are also bounded by their actual byte size.

### NDMA behavior and limits

NDMA supports incrementing, decrementing and fixed destinations, with those
source modes plus fill-data transfers. Destination mode 3 is reserved according
to GBATEK, not an additional supported transfer mode. Disabling a channel before
its queued transfer runs cancels the work without a completion interrupt.
Requests raised by MMIO accesses during an NDMA transfer remain queued for a
subsequent update instead of being lost at the end of the current batch.
All 18 documented device-to-device startup modes require both their producer
and consumer requests. Unrelated requests cannot start them. Peripheral modes
wait for a startup event after the channel is enabled, even if a request is already
asserted: Process9 enables SDMMC and AES channels in that state and hangs if they
start early. Readiness is rechecked before a queued block runs. A withdrawn request delays that block
until readiness is asserted again. These checks cover request routing; they do
not add missing cartridge devices or implement the full FIFO/bus handshake.
ARM9 timer overflows generate NDMA startup events for modes 0–3, including
cascaded count-up overflows, independently of timer IRQ enable. These are
events rather than latched peripheral readiness: enabling DMA after an old
overflow waits for a new one. Stopping a timer or changing its clock source
retires stale scheduled overflows, and disabled count-up timers do not advance.

NDMAGCNT bit 0 selects programmed versus current SAD/DAD/TCNT/WCNT readback.
Enabling a channel loads its internal addresses and counts; transfers preserve
the programmed values so restarting a channel reloads the original transfer.
The current total count decreases only in finite hardware-request mode. The
current logical-block count decreases per word and reloads at the next block;
a short final block leaves the untransferred remainder visible. Fill mode uses
FDATA directly, without replacing the current source address with a synthetic
MMIO address. Arbitration and cycle-selection bits read back but do not yet
change scheduling. Sub-block timing and hardware-exact counter reload phases
have not been validated on a console.

Transfers still execute synchronously by logical block. Physical-block arbitration,
interval timing and complete peripheral handshakes remain incomplete. Direct
FIRM loading still copies sections without running the NDMA engine.
Register definitions follow [GBATEK's NDMA descriptions](https://problemkaputt.de/gbatek.htm#3dsdmandmaregisters).
The device-to-device request pairings follow [3dbrew's startup table](https://www.3dbrew.org/wiki/NDMA_Registers#Device_to_device_startup_modes_(4-0))
and the matching libn3ds NDMA constants.

### CoreLink DMA behavior and limits

On New3DS, `CFG11_CDMA_PERIPHERALS` (`0x10140410`) selects the destination engine
for peripheral request inputs 0–17: clear bit N selects CDMA0 and set bit N
selects CDMA1. Bits 18–31 read zero and ignore writes; peripheral inputs 18–31
are specific to CDMA1. The register supports byte/halfword/word lanes and is
shared between ARM11 cores. The emulator initializes it to zero; Old3DS reads
zero and ignores writes. This follows
[GBATEK's CFG11 register description](https://problemkaputt.de/gbatek.htm#10140410h---new3ds---cfg11_cdma_peripherals-rw).
Only the selected engine's DMAWFP can accept a shared physical request.
Changing the selector reconsiders waiting channels against an already-high
producer level, retaining its single/burst and last flags; it does not restart
or cancel a transfer that already accepted a request. Y2R0, ARM11 SHA, WiFi and
legacy-capture producers all use this routing. XDMA requests are independent.

CDMA0, CDMA1 and XDMA use channel-local peripheral request flags. Unconditional
DMALD/DMAST use the configured burst length; conditional single transfers use one
beat and conditional burst transfers use the full length. Beat sizes through
16 bytes are supported; 8/16-byte beats are split into 32-bit memory accesses.
A store without enough FIFO data faults before writing or advancing its
destination (channel fault bit 13). Undefined opcodes fault instead of silently
stopping. CR0 reports the console configurations (`0x001F1075` for CDMA0,
`0x003FF075` for CDMA1 and `0x00167035` for XDMA). Their boot-manager-non-secure
tie-off sets manager DSR bit 9 at reset and remains set after DMAKILL. Plain
DMAGO requesting a secure channel faults the non-secure manager (fault bit 4)
before changing the target channel. Use DMAGO with its `ns` bit set; the channel
then reports non-secure state in CSR bit 21.
A non-secure channel attempting to program secure source or destination accesses
in CCR faults with channel fault bit 7, leaving the old CCR unchanged. Both
source/destination non-secure bits (CCR 9/23) must be set. Instruction/operand/security faults
report the faulting instruction address; FIFO/data faults remain imprecise.
Address-specific security filtering and event/peripheral security remain
incomplete. DMAGO targeting a non-stopped
channel faults the manager before modifying the target. This includes waiting
and faulting channels, whose PC, registers, security and fault state survive the
rejected launch. Fault-type bit 30 identifies debug-interface instructions;
normal memory instructions leave it clear.

DMAWFE supports channel and manager threads. An event-mode DMASEV wakes all
threads already waiting on that event and consumes the notification; with no
waiters, it stays latched for a later DMAWFE. Late waiters cannot reuse a consumed
event. INTEN selects event versus interrupt delivery: DMAWFE cannot consume an
interrupt-mode notification, which must be acknowledged through INTCLR. Invalid
event operands fault. The optional instruction-cache invalidation bit is accepted;
instruction fetches already read memory directly. Notification consumption is
immediate in the interpreter, without modelling the hardware's one-clock pulse.

ARM11 CDMA interrupt outputs drive the GIC's physical inputs. CDMA0 events 0–8
have separate lines 48–56; its remaining events have no external IRQ wiring.
CDMA1 combines all 32 event outputs onto line 58. Event lines stay asserted
until INTCLR clears their sources; clearing one CDMA1 event preserves the shared
line while another is active. Fault lines 57/59 stay asserted while any manager
or channel is faulting, and fall after the last faulting thread is killed.
GIC acknowledgement/EOI does not clear a DMA source: a level-configured GIC
re-pends it after EOI. With an edge-configured GIC, repeated DMASEV while the
output is already high does not produce another rising edge. These routes follow
[3dbrew's ARM11 interrupt map](https://www.3dbrew.org/wiki/ARM11_Interrupts).
XDMA continues to use the ARM9 interrupt controller's latched IF path; ARM9
level-input sampling has not been established. Dynamic changes between event
and interrupt mode while a notification is pending remain unverified.

Memory operations complete synchronously. DMARMB/DMAWMB therefore have no pending
bus transactions to wait for, but reject execution in the manager thread.
Debug DMAKILL stops the target and discards its FIFO/fault state; it does not undo
writes already completed. DMALDP/DMASTP send single/burst completion messages
after the matching successful transfer's final data beat. Conditional skips and
faulting transfers send none. Each peripheral has one retained control-message
slot; a full slot stalls the issuing channel in Queue busy (CSR state 6), without
repeating its completed data access. Other channels can continue.

DMAFLUSHP clears the DMAC's observed status for that peripheral and sends a flush
request. It waits at a barrier (CSR state 5) until the receiver accepts the request
and acknowledges it. Old status updates arriving before that reply are discarded;
a fresh single/burst/last status must follow the reply. Flushes to one interface
serialize. DMAKILL cancels an unsent flush; an already issued handshake remains
valid until accepted/replied to, and a late reply cannot resume a reused channel.
The built-in level-request bridge is always ready, acknowledges flushes and
re-reports its actual FIFO level. It never clears a producer-owned asserted DRQ
or discards peripheral FIFO data just because software flushes the interface.
Core-internal peripheral receivers can defer acceptance/replies; physical bus
clock phases and the console's control-queue depth are not measured here.

DMAWFP's peripheral variant samples the peripheral's
single/burst and last-request flags at wakeup. Forced single/burst variants clear
the last-request flag, and burst waits do not accept single-only readiness.
Endian conversion supports 16/32/64/128-bit natural data widths independently
of transfer beat size. Partial swap groups are retained per channel across loads;
stores cannot consume them until complete. Changing DAR or the CCR destination
mapping retires the old FIFO data, and DMAKILL also discards partial swap groups.
This is tested for aligned streams and valid fixed-address beat sizes; invalid
alignment/configuration behavior has not been established on hardware.
MFIFO capacity, slave-side AXI protection/cache behavior, instruction-cache
behavior, exact debug-PC reporting and DMA timing remain incomplete. These limits prevent using
this model as a complete DMA/cache-coherence validator.

Instruction semantics follow the ARM
[PL330 Technical Reference Manual](https://documentation-service.arm.com/static/5e8e23bffd977155116a5342)
and [GBATEK's CoreLink DMA register/opcode tables](https://problemkaputt.de/gbatek.htm).

DMALPEND supports both counters, unconditional and single/burst-conditional
forms, and forever-loop forms. A nonmatching condition leaves the counter
unchanged; reaching zero does not wrap the counter. Forever loops ignore both
counters and terminate on a last request captured by DMAWFP periph. Each runnable DMA thread executes at most 1,024 microinstructions per
update before scheduling continuation one master cycle later. This keeps loops
without waits interruptible by the host and lets other emulated tasks run; it
is a scheduling safeguard, not a calibrated DMA instruction rate. Long finite
loops likewise retain their PC/counters/FIFO across these boundaries.

DMALDP, DMASTP, DMAWFP and DMAFLUSHP reject nonzero reserved operand bits
and peripheral numbers outside each engine's supported range before any
transfer, wait-state change or conditional skip. Invalid operands report the
faulting instruction address and operand-invalid fault type. Peripheral
acknowledgement signals retire complete blocks in the synthetic legacy capture
source below. Other built-in peripherals retain their level-based bridge.

DMASTZ writes zero using the destination size, burst length and increment mode.
It works with an empty FIFO and leaves queued data and partial endian-conversion
groups intact for later DMAST instructions. It generates write-only DMA access
records. Like ordinary stores, it is valid only in channel threads.

### Legacy capture test source

`emu:queueCaptureFrame(screen, bytes)` supplies one frame of **already converted
capture output**, as a binary Lua string. Screen 0 is bottom (`0x10110000`, FIFO
`0x10310000`, peripheral 13, IRQ 76); screen 1 is top (`0x10111000`, FIFO
`0x10311000`, peripheral 14, IRQ 77). Configure SIZE and CNT first. The byte count
must equal width × height × output bytes per pixel (4/3/2/2 for CNT formats
0/1/2/3); height must be a multiple of eight. A second pending frame, invalid
screen, non-string data, or wrong length raises a script error. Storage is bounded
to one frame per screen (at most 1 MiB).

For example, after the guest configures native 240×160, 16-bit top capture:

```lua
-- Supply a uniform prepacked RGB565 test picture; guest DMA drains it normally.
emu:queueCaptureFrame(1, string.rep(string.char(0x00, 0xF8), 240 * 160))
emu:runFrame()
```

The source offers eight output lines per request, reports first/next block status
and line number, and marks the last request so a DMA LPFE frame loop can exit.
After a block is fully read, DMALDP acknowledges it; the next block becomes
available one master cycle later. Draining the final block sets end status.
IRQ status is W1C, IRQ enables gate the shared GIC input, and CNT's DMA enable
gates requests to the engine selected by `CFG11_CDMA_PERIPHERALS`. Mode, CFG11_TWLMODE_BOOT.bit15, CNT.bit0
and nonzero PREFETCH must permit capture. CPU FIFO reads raise an external data
abort even when bytes are queued, preserving a translated virtual FAR. DMA data
reads use the existing `dma` callback. A partial block does not advance on an
acknowledgement. An empty synthetic FIFO returns zero to CDMA; it never reads
beyond its host buffer.

No frame is generated implicitly. Supply another frame after the guest has
acknowledged the previous one; the injection's timing is controlled by the test,
not the GBA LCD clock. Stopping capture, writing the FIFO flush strobe at `+0x10`,
Reset scripting, or replacing the core discards pending injected bytes and
scheduled block deliveries. Status already latched survives a source flush until
guest acknowledgement. Pausing DMA preserves the block for later consumption.

Register state includes ARM9 mode, 32-byte vector overlay, save type/mapping
control and save timing fields; ARM11 mode mirror/enable, sleep IRQ enable,
HID/GPIO override words; and both capture blocks' control, dimensions, status,
IRQ enables, alpha, prefetch, dither and scaler coefficients. Masks are retained,
and SIZE halfword stores reproduce the documented duplication into both halves.
GBA-mode execution is a stretch goal; native 3DS emulation and firmware testing
are the primary target.

The legacy registers model configuration state. ARM7 execution, GBA/DS memory
handoff and save mapping, legacy RTC, sleep transitions and actual input
forwarding remain open.
Scaler coefficients are stored with their documented masks; their restricted
tap ranges and hardware faults are not implemented. Injected bytes bypass
scaling, dithering, alpha generation, rotation and swizzling; the test must
provide the desired final output order. This API verifies capture-to-DMA and
downstream firmware conversion without claiming GBA execution or capture-scaler
fidelity. Exact FIFO capacity, physical request/acknowledgement timing, overrun
behavior and LCD phase remain unmodelled.

Register evidence: [3dbrew IO](https://www.3dbrew.org/wiki/IO),
[GBATEK LGYFB](https://problemkaputt.de/gbatek.htm#3dsvideolgyregisterslegacygbandsvideotoframebuffer)
and the reporting firmware's `platform/src/lgycap.rs`/`dma330.rs`.

### DMA access callbacks

```lua
local trace = callbacks:add('dma', function(e)
    if e.engine == 'NDMA' and e.accessType == 1 then
        console:log(string.format('channel %d wrote %08x at %08x',
            e.channel, e.value, e.address))
    end
end)
-- callbacks:remove(trace) disables this registration.
```

Tracing is enabled only while a `dma` listener exists. Each event contains:

| Field | Meaning |
|---|---|
| `engine` | `NDMA`, `XDMA`, `CDMA0`, or `CDMA1` |
| `channel` | Zero-based channel number |
| `bus` | `ARM9` or `ARM11A`: the physical address map used, not an executing CPU |
| `address` | Physical bus address |
| `width` | 1, 2, or 4 bytes; 8/16-byte CoreLink beats are reported as consecutive 4-byte pieces |
| `value` | Little-endian bus value; independent of CPU CPSR.E |
| `accessType` | 1 for writes, 2 for reads |
| `cycle` | Scheduler master cycle at the access; not a bus-cycle timing model |
| `axiProt` | CoreLink only: raw ARPROT/AWPROT bits 2:0; bit 0 privileged, bit 1 non-secure, bit 2 instruction |
| `axiCache` | CoreLink only: raw ARCACHE/AWCACHE bits 3:0, including their tied-low bits |

CoreLink captures the protection/cache fields from the CCR used by each load
or store. ARCACHE[3] and AWCACHE[2] are tied low; destination CCR[27] therefore
appears as AWCACHE[3], not bit 2. These fields are absent for NDMA. `axiProt`'s
instruction bit describes a data transaction's programmed AXI attribute; DMA
microinstruction fetches remain excluded from this callback. The records expose
requested attributes for driver assertions; physical slave security, DMA caches
and coherent interconnect behavior remain incomplete.

Records follow emulator access order. CoreLink source values precede FIFO endian
conversion; destination values include that conversion. NDMA fill generates
writes only. DMA instruction/operand fetches, CPU/Lua inspection, GPU and DSP
traffic are excluded. No CPU PC or virtual address is attributed to DMA.

Callbacks run after `runFrame` returns to the scripting execution loop, before
that loop's frame/power events. They do not run inside a transfer. Memory may
already reflect later accesses, and completion interrupts or guest instructions
may already have executed. Use recorded values/cycles rather than callback-time
memory to reconstruct transfers; equal-cycle records preserve access order.
Pausing from a callback stops subsequent execution, not the already completed
transfer. The normal callback mutation/reentrancy/error rules apply.

At most 65,536 records are queued between delivery points. Exceeding that limit
raises an explicit execution error and discards that batch, rather than silently
returning an incomplete trace. Removing the last listener, resetting scripts,
replacing the core or stopping clears pending records. This is access tracing,
not a cycle-accurate DMA or cache-coherence model.

### Emulated clocks and timing limits

The scheduler uses a fixed **268,111,856 Hz master clock**. `currentCycle()` counts
these master cycles, and `frequency()` returns that fixed rate even when ARM11
frequency changes. Host execution speed, GUI frame limiting, and audio pacing do
not change the units.

| Component | Relationship to the master clock |
|---|---|
| ARM9 | One interpreter instruction tick takes two master cycles |
| ARM11 | One instruction tick takes 1, 1/2, or 1/3 master cycle according to the applied SoC mode |
| ARM11 private timer counters | Half the applied ARM11 clock, then the programmed prescaler |
| ARM9 timers | Master / 4, then the selected 1/64/256/1024 prescaler, or cascade counting |
| LCD capture/VBlank | One frame every `floor(268111856 / 60)` master cycles; PDC timing registers do not change this yet |
| SD/MMC | Command handling is synchronous; queued block transfers run after one master cycle; insertion qualifies using the HCLK detect counter; no baud-rate or timeout timing fidelity |
| Other scheduled devices | Delays use master cycles; individual transfer/compute costs remain approximations |

On New 3DS, the SoC-mode register at `0x10141300` changes ARM11 CPU execution
speed as well as private-timer speed. Modes 0/1/2 use 1×, mode 3 uses 2×, and
mode 5 uses 3×. Nonzero supported modes also enable the FCRAM extension in the
existing mapping model. A change waits for every powered-on ARM11 core to enter
WFI; WFE alone is insufficient. Completion sets status bit 15 and raises IRQ
`0x58`. Bit 15 is write-one-to-clear. Old 3DS ignores the register.
Modes 4/6/7 are undocumented and do not change the applied mode in this emulator.
See [3dbrew's SoC-mode description](https://www.3dbrew.org/wiki/PDN_Registers#PDN_LGR_SOCMODE).

Fractional CPU ticks carry across instructions and debugger yields, avoiding a
rounding loss at 2×/3×. Clock changes preserve running private-timer counts and
reschedule their deadlines. Timer deadlines round up to a whole master cycle;
in particular, a zero-reload timer at 3× fires once per master cycle rather than
modelling multiple sub-cycle expirations. Timer readback is monotonic between
reloads and never exceeds the loaded count.

These relationships provide consistent frequency scaling, not cycle-accurate
hardware timing. Instruction costs do not account for pipelines, cache misses,
bus contention or real peripheral latency, and clock switches have no PLL-lock
delay. Emulator-measured polling budgets and deadlines still need hardware
validation.

### Display-controller register coverage

`PSC_IRQ_STAT` (`0x10400034`) is a read-only GPU interrupt summary. Bits 26–31
report fill 0, fill 1, PDC 0, PDC 1, transfer (PPF), and P3D respectively.
Byte and halfword reads are supported. Status follows the existing peripheral
completion/acknowledgement registers, independently of GIC acknowledgement;
PDC status respects its interrupt masks. P3D bit 31 remains set while any of
the 64 P3D interrupt status bits remain set, allowing command-list completion
polling. Writes are ignored. Undocumented bits 0–1 read zero. This exposes the
existing engine models; it does not add cycle-accurate GPU IRQ timing.

Both PDC blocks now retain timing/configuration words at offsets `0x00–0x4C`
and `0x5C–0x64`, with byte and halfword writes preserving other lanes.
The sync-disable register at `0x48` retains bits 0 and 8; the overscan color at
`0x4C` retains 24 bits. Framebuffer B addresses at `0x94/0x98` also read back.

Each controller has a separate 256-entry, 24-bit color LUT. Write its 8-bit index
at `0x80`, then read or write entries through `0x84`; each access advances the
index and wraps after 255. The index register is write-only (emulator reads
return zero). These register behaviors follow the
[3dbrew PDC reference](https://www.3dbrew.org/wiki/GPU/External_Registers#LCD_Source_Framebuffer_Setup).

At each emulated frame boundary, an enabled controller latches its selected
buffer into status bit 4 and sets the model's VBlank flag at bit 17. Delivery of its VBlank
interrupt requires control bit 0 set and mask bit 9 clear; HBlank and error masks
do not enable VBlank. Status bits 16–18 are write-one-to-clear, independently of
buffer selection. The VBlank flag and IRQ line also clear automatically when
the emulated IRQ area ends. Normal periodic operation produces a fresh edge
each frame even when the guest acknowledges only at the GIC, as the supplied
firmware and libn3ds do. The area's duration uses the range at `0x40` and total
at `0x24` within the fixed 60-Hz frame, with a one-line default for zeroed
timing. This follows GBATEK's distinction between a periodic IRQ mode and
the modes requiring explicit rearming; special one-shot/HBlank/error modes
remain unmodelled. Request/busy semantics of the other ACK bits still need
hardware validation.

This is still frame-based scanout: timing values and LUT contents do not yet
affect rendering, and framebuffer B/3D output is not rendered. H/V counters at
`0x50/0x54` are read-only zero placeholders. HBlank/error events, FIFO reset,
programmable refresh timing, and precise interrupt-line timing are not modelled.

### GPU display transfers

Display-transfer format restrictions follow the
[GBATEK copy-engine reference](https://mgba-emu.github.io/gbatek/#3dsgpuexternalregistersmemfillandmemcopy):

| Input | Supported output |
| --- | --- |
| RGBA8 (32-bit) | All formats |
| RGB8 (24-bit) | RGB8 |
| RGB565, RGB5A1, RGBA4 (16-bit) | Any 16-bit format |

Format codes 4–7 select RGBA4. An incompatible display conversion keeps busy
bit 0 at `0x10400C18` set and produces no new completion or IRQ. A previously
latched IRQ remains until acknowledged. Raw texture copies ignore these pixel
format fields. Valid copies clear busy and set completion bit 8 after their
size-based delay and completion of queued host work; software can also poll
`PSC_IRQ_STAT` bit 30. Core reset clears a stuck engine. Repeated submissions
replace the scheduled completion; exact restart/abort and partial-write
behavior still need hardware validation.

Queued transfers retain their own flags, including tiling and vertical flip,
even if software changes registers before the worker executes them. Completion
waits for queued RAM writes; the delay remains an approximation rather than
cycle-accurate GPU/bus timing. Live OpenGL transfer timing is not validated by
the headless/software-renderer tests.

### Interrupt-controller inputs

Shared interrupt inputs support rising-edge and high-level configuration.
`0x17E01D00–0x17E01D0C` expose read-only line levels independently of pending,
active or enable state. Private interrupt line bits read zero.
CP14 COMMTX drives SPI `33+2n`: high while core n's wDTR is empty, low after
its first MCR/LDC write. Initial line readback therefore includes `0xA` on
Old 3DS or `0xAA` on New 3DS. A system reset empties the channels. The SPI
33/35 mapping is measured on Old 3DS; the extra-core mapping follows the same
per-core rule and awaits New 3DS confirmation. COMMRX wiring is not assumed.
GPU fills,
PDCs, transfers and P3D drive IDs 40–45 from their existing status flags;
acknowledging the peripheral lowers its line. PDC masks gate its line too,
and its periodic IRQ area ends automatically.

A held level can repend after EOI; a held edge cannot. Disabled level inputs
cannot create new requests, but disabling preserves an existing pending
request. Targets already assigned to a request are retained. These rules
follow [ARM11 MPCore TRM 10.3 and 10.5](https://documentation-service.arm.com/static/5e8e1e0388295d1e18d368b2).
HPPIR includes Pending+Active requests; IAR selects an eligible inactive
instance and applies priority/preemption checks. Hardware captures in
`3ds-instruction-test-firm`'s `GIC_STATES` suite provide the Pending+Active
readback cases.

N-N recipients retain their pending instances independently. A new held-level
request waits until the previous request has no pending/active recipients;
1-N acknowledgement clears all recipients. Pending-clear does not deactivate
an interrupt. Software pending is retained when the physical source is removed.

Pulse sources, including PXI, private timer expiries and GPIO edge detectors,
retain their pulse API. Other peripheral flags are not yet wired as persistent
inputs. Unconnected GIC inputs read low; the unexplained high lines 33/35
recorded on hardware are not synthesized. There is no distributor-clock
sampling or simultaneous multi-core acknowledge model.

### GPIO and MCU interrupts

GPIO0 at `0x10147000` exposes the touch pen state and a fixed shell-open state.
GPIO2 at `0x10147010–0x10147013` has two configurable pins; GPIO3 at
`0x10147020–0x10147027` has twelve. Both retain separate output latches,
direction, edge selection and interrupt enables. Direction 0 selects input,
edge 0 selects falling, and enable 1 allows an edge request. Reserved bits
read zero. GPIO2 pins 0/1 route to IRQs 100/102; GPIO3 pins 0–11 route to
IRQs 104–115. Layout and polarity follow the
[GBATEK GPIO reference](https://mgba-emu.github.io/gbatek/#3dsgpioregisters).

The MCU drives GPIO3.9 low while any unmasked MCU status bit is pending.
Configure that pin as a falling-edge input and enable its GPIO interrupt to
receive IRQ 113. Reading MCU status bytes `0x10–0x13` clears the corresponding
events; reading the last enabled event or masking all remaining events releases
the pin. Events arriving while it is already low coalesce into the MCU status
bits. GIC acknowledgement/EOI does not clear those bits or release the pin.
Unmasking a retained event can generate a new falling edge.

GPIO configuration resets to input, falling edge and interrupts disabled.
The MCU pin starts high with no pending events. Changing configuration while a
pin is stationary does not synthesize an edge in this model. Output-mode pins
read their output latches and do not generate input interrupts. The fixed
outputs at `0x10147014/0x10147028` retain bit 0 but do not control WiFi hardware.
Other external pin changes, GPIO0 interrupts, legacy RTC, electrical contention,
and GPIO pulse-width/configuration timing are not implemented or validated on
hardware. Unconnected GPIO inputs use GBATEK's published post-boot values;
these are not measured cold-reset values.

### MCU power requests

A write to MCU register `0x20` follows the
[3dbrew MCU register description](https://www.3dbrew.org/wiki/I2C_Registers#Device_0):

| Bit | Request | Effect |
|---|---|---|
| 0 | Power-off | Ends the run |
| 1 | Full reboot | Clears FCRAM and `CFG9_BOOTENV`, then re-enters boot |
| 2 | Normal reboot | Preserves FCRAM and `CFG9_BOOTENV`, then re-enters boot; FCRAM is cleared in NTR mode |
| 3 | FCRAM reset | Clears FCRAM; alone, the guest keeps running |
| 4 | Entering sleep mode | Accepted without effect; the MCU watchdog is not emulated |

NTR mode means a running DS-mode legacy session with MCU register `0x02` bit 6 clear.
FCRAM contents after its reset are undefined on hardware; the emulator zeroes them.

Requests in bits 0-2 stop the guest after the requesting instruction. `runFrame()`
and `cpu:step()` return `"poweroff"` or `"reboot"`, and the matching callback runs
once per request, outside the CPU/MMIO call stack. The requesting core remains
available for inspecting registers, memory, and screenshots. Requests written by Lua
are observable immediately through `getPowerRequest()`; their callbacks are deferred
until the next advancement. The first request wins. For a command with both power-off
and reboot bits, the emulator reports `"poweroff"` and retains the full byte; this is
an emulator convention, not a claim about hardware priority.

After `"poweroff"`, further advances return the same reason and `resume()` is rejected;
use `reset()` or stop/start outside the callback to begin another run. Continuous
desktop execution unloads the core once the callback returns, as with Stop.

After `"reboot"`, the next advance performs the reboot and continues, so a loop that
ignores the reason, and continuous desktop execution, follow the guest through it. The
guest re-enters its original boot source: the boot ROMs, or the FIRM override if it was
started with one. Paths and cartridge are those of the running guest; overrides changed
since still wait for `reset()`. Internal RAM, VRAM, TCMs, MCU RAM, held input, frame and
cycle counts carry over, and the cycle count includes the 5 ms reset pulse. All other
state is reset. Retaining internal RAM and TCMs, and resetting the remaining MCU
registers, are assumptions rather than hardware measurements. The MCU's own register
reinitialization 100 ms later is not modelled separately.

```lua
callbacks:add("reboot", function()
    console:log(string.format("MCU reboot request: %02x", emu:getPowerRequest()))
end)
while true do
    local reason = emu:runFrame()
    if reason == "poweroff" or reason == "reboot" then break end
end
```

### MCU register coverage

The emulated MCU is on I2C bus 1, device address `0x4A` (write) / `0x4B` (read).
This inventory describes emulator behavior, not complete MCU hardware support.

| Registers | Emulated behavior |
|---|---|
| `00–01` | Fixed firmware version bytes `13 41` |
| `02` | TWL/NTR mode flags in bits 5–7, cleared by a reboot; reset-event bits 0–1 read as zero |
| `0B` | Fixed battery percentage: 100 |
| `0F` | Shell-open bit and current panel/backlight power bits |
| `10–13` | Interrupt flags; reads clear the corresponding byte |
| `18–1B` | Interrupt masks |
| `20` | Write-only system power request, as described above |
| `22` | Panel/backlight rail requests complete synchronously; reads return zero |
| `30–36` | RTC values from host local time; day-of-week byte is zero |
| `60–61` | Index and data for 200-byte persistent MCU RAM |
| Other addresses | Log an unknown-register diagnostic; reads return zero and writes have no effect |

LCD controllers at `0x2C/0x2E` are separate I2C devices. Camera devices and other
MCU functions, including LEDs and battery/charger dynamics, are not fully modelled.

## CPUs, memory, and registers

`C.CPU` values are string names; `emu:getCPU(C.CPU.ARM9)` returns a CPU object. Other names are `ARM11A`, `ARM11B`,
`ARM11C`, and `ARM11D`. Unqualified memory/register/debugger methods on `emu` target ARM11A.
CPU and memory-domain handles resolve to the current core after reset; access without a
core fails safely.

Each CPU provides `read8/16/32(address)`, `write8/16/32(address, value)`,
`readRange(address, length)`, and `writeRange(address, binaryString)`. These use the
CPU's virtual MMU/TCM address space, including existing emulator alignment and MMIO
behavior. Reads of MMIO can have side effects. `cpu.physical` exposes the same methods
on the physical bus. Addresses/values are unsigned; overflowing ranges are rejected.
Ranges are limited to 16 MiB per call and are binary Lua strings, including NUL bytes.

`emu.memory` exposes raw `arm9ram`, `vram`, `dspwram`, `axiwram`, `fcram`, `boot9`,
`boot11`, `itcm`, `dtcm`, `fcramExt`, and `vramExt` domains. The extended domains require
New 3DS. Each provides the memory methods with offsets relative to the raw backing
region, plus `name()`, `base()`, `bound()` (exclusive), and `size()`. Raw domains bypass
mapping/protection; boot-ROM domains are read-only. Not every byte of a raw backing
region is necessarily currently mapped into a CPU's address space.

`cpu:readRegister(name)` / `writeRegister(name, value)` support `r0`–`r15`, `sp`, `lr`,
`pc`, `cpsr`, and the current mode's `spsr`. PC is the address of the **next instruction**,
not the pipeline-adjusted hardware register. CPSR mode changes switch register banks;
PC and ARM/Thumb changes refill the pipeline. SPSR is unavailable in user/system mode.
Script memory writes refresh instruction pipelines so code patches take effect.

## ARM breakpoints and watchpoints

```lua
local cpu = emu:getCPU('ARM9')
local bp = cpu:setBreakpoint(function(info)
    console:log(string.format('PC = %08X', info.pc))
    emu:pause()
end, 0xFFFF0000)
local wp = cpu:setRangeWatchpoint(function(info)
    console:log(string.format('%08X = %08X', info.address, info.value))
end, 0x08000000, 0x08000004, C.WATCHPOINT_TYPE.WRITE)
cpu:clearBreakpoint(bp) -- also removes watchpoints by ID
```

`setWatchpoint(callback, address, type)` watches one byte; `setRangeWatchpoint` uses an
exclusive upper bound. Types match mGBA: `C.WATCHPOINT_TYPE.WRITE = 1`, `READ = 2`, and `RW = 3`.
`WRITE_CHANGE` is unsupported.
Any overlapping CPU data access matches, including direct-memory and MMIO paths.

Execution callbacks fire before an instruction; data callbacks fire after the instruction
completes. They continue execution unless they request pause. Resuming/stepping past a
paused breakpoint suppresses that same hit once. Callback fields are `cpu` (name), `pc`,
`address`, `width` (bytes), `value` (transferred data), and `accessType` (READ or WRITE).
Writes also expose `newValue`. Unlike mGBA, execution callbacks have `width = 0` and
`accessType = 0`; `segment` and `oldValue` are unavailable. Reading MMIO to obtain an
old value could itself change emulated device state. ARM9 watch addresses are aligned
to the access width; ARM11 addresses retain their byte offset.

Only ARM CPU data accesses trigger watchpoints. Instruction fetches, Lua inspection,
physical device/DMA traffic, GPU, and DSP accesses do not. This implementation does not
add a remote debugger or DSP stepping. Use the separate `dma` event for DMA data accesses.

## ARM11 cycle counter

The per-core CP15 PMNC/CCNT registers (`c15,c12,0/1`, opcode1=0) now count
emulated CPU clocks. PMNC.E enables counting after three CPU clocks; D divides
CCNT by 64, C resets CCNT, P resets the two PMN counters, and overflow flags
are sticky/write-one-to-clear. Reserved bits and reset commands read zero.
CCNT and both PMNs support writes; PMNs currently count only event `0xFF`
(CPU clocks). Nonzero opcode1 read banks remain zero, matching the console
census. User-mode accesses retain the normal privileged CP15 fault behavior.

Counting uses interpreter instruction cycles before master-clock scaling, so
2x/3x CPU modes naturally count faster and WFI/WFE standby does not count.
This lets guest CCNT-based delays terminate, including the instruction FIRM's
User-mode `svcSleepThread`. Instruction/cache/stall event sources, PMUIRQ
routing and exact pipeline/exception-entry counting remain unimplemented;
these counters do not establish cycle-accurate instruction timing.
Reference: DDI0360F sections 3.4.27–3.4.29.

## ARM11 data cache

Guest ARM11 data accesses now use a 16 KiB, four-way, physically indexed and
tagged write-back cache with 32-byte lines and round-robin replacement. Its
capacity matches the reported Cache Type register. Effective MMU attributes,
SCTLR.C, ACTLR.SMP and SCU enable determine allocation and coherent peer access.
Dirty private lines reach RAM on eviction or explicit clean; ARM9 and devices
do not snoop them. CPU reads can therefore differ from RAM inspected through
Lua or consumed by DMA. Debugger inspection does not allocate or evict lines.
Whole-cache, MVA and set/way clean/invalidate operate on actual ARM11 bytes;
way lockdown constrains allocation, with all ways locked leaving way 0 usable.

This supplies the dirty eviction and set/way maintenance needed by the normal
Boot ROM/boot9strap/Luma path; see the
[instruction-FIRM boot report](instruction-test-chainloader.md). ARM9 cache
contents, instruction caches, store buffers, bus timing and exact SCU
ownership/migration are still incomplete. Shared peer reads currently publish
dirty data to RAM before supplying the peer. PLD does not allocate actual data
lines. This is functional cache visibility, not a cycle-accurate memory system.

## Cache coherence diagnostics

Enable the optional CPU/DMA diagnostic mode before the accesses under test:

```lua
emu:setCacheDiagnostics(true) -- may precede emu:start()
emu:start()
emu:runFrame()
local issues = emu:getCacheIssues()
for _, issue in ipairs(issues) do
    console:warn(string.format('%s: %s accessed %08X; cache owner %s',
        issue.kind, issue.engine, issue.address, issue.owner))
end
assert(#issues == 0, 'Cache maintenance hazard')
```

`getCacheIssues()` drains the reports while retaining tracked cache state.
`setCacheDiagnostics(boolean)` clears both reports and state, even when called
with the current value. The enable choice survives emulator resets, which start
with empty state; resetting scripts disables it. This choice is never saved in
the application configuration. Enabling starts a new observation history and
cannot reconstruct lines cached earlier.

The tracker uses 32-byte RAM lines, keyed by underlying storage so virtual and
physical aliases meet. It observes guest CPU data accesses on all five cores
and NDMA/CDMA/XDMA data beats through the device bus helpers. GPU memory accesses
also feed this tracker: command-list reads (`GPU-CMD`), fills (`GPU-PSC`),
display/texture transfers (`GPU-PPF`), vertex/index, texture and render-target
accesses (`GPU-P3D`), and display reads (`GPU-PDC`). These use physical ARM11 bus
addresses and do not generate the separate `dma` callback. DSP traffic is
labelled `DSP-DATA` for LLE data-memory accesses, `DSP-CODE` for program-memory
fetches/reads, `DSP-DMA` for LLE DMA and HPI FIFO transfers, and `DSP-HLE` for
the HLE backend's memory accesses. `CSND` identifies hardware audio sample
reads. These paths also use the ARM11 physical bus and produce cache reports
without invoking Lua from inside a device operation. The DSP's instruction
fetches can therefore expose a missing CPU data-cache clean after writing DSP
code. ARM9 cacheability
comes from the highest-priority MPU region's C/B settings; ARM11 uses the
cached translation's TEX/C/B policy, including TEX remapping. SCTLR.C is
required. ARM11 inner write-through is treated as noncacheable; ARM9
write-through lines can become stale but do not become dirty. TCM, MMIO,
ARM instruction fetches, page-table walks and Lua inspection do not allocate
tracked data-cache lines.

ARM11 Normal memory allocates lines with the MMU and SCTLR.C enabled and an
inner write-back policy. Both inner WB encodings are treated as WBWA by MPCore;
inner WT is noncacheable. PAR bits 5:4 describe inner policy, bits 3:2 outer.
Shared Normal additionally requires ACTLR.SMP on the accessing core and SCU
control bit 0; otherwise it is noncacheable. Non-Shared write-back does not
require SMP or SCU enable. TEX
remapping is applied before this decision; PAR still reports descriptor
attributes. The same effective policy controls PLD linefill hints and whether
an external store abort represents a write or a write-back linefill read.

Among participating ARM11 cores, Shared coherent reads do not report another
coherent core's dirty obligation. A coherent write invalidates peer shadow
copies and transfers dirty ownership to the writer. ARM9, AMP cores, uncached
accesses and devices do not snoop those lines. External writes still make
coherent copies stale. A first fill from an externally stale peer reports a
stale access too, including the possibility of clean direct data intervention;
invalidate all participating copies before consuming an external write.
Cleaning and invalidating remain local to the issuing core.
Use consistent attributes for each physical buffer and clean/invalidate before
changing memory policy or coherency controls; mixed Shared/Non-Shared aliases
are architecturally unpredictable.

SCU control at `0x17E00000` resets to `0x1FFE`; bit 0 enables coherency. Byte
lanes, reserved-bit masking and per-core SCU write permissions are stored.
For the architecturally unspecified attempt to remove every SCU writer, the
model retains the previous permission bits. Configuration at `0x17E00004` is
read-only and reports the model's core count/tag sizes plus live ACTLR.SMP
bits for present cores. Duplicate-tag invalidation at `0x17E0000C` reads zero
and is a no-op: it does not clean or invalidate a CPU's shadow data-cache line.
SCU CPU power-status, performance counters, parity faults and permission-based
blocking of GIC/timer aliases are not implemented by this increment. Alias
permission bits have readback only.

| `kind` | Potential hazard |
| --- | --- |
| `dirty-read` | A peer, device, or uncached alias reads memory while a cache owns dirty data |
| `dirty-overwrite` | A peer, device, or uncached alias writes a line with outstanding dirty data |
| `stale-read` / `stale-write` | A CPU accesses a cached copy after an external/uncached write, without invalidation |
| `dirty-invalidate` | Invalidation discards a dirty line without cleaning it |

Each report has `engine` (`cpu` or the device engine name), `cpu` (accessor or device
bus), `owner` (affected cache), physical `address`, aligned `lineAddress`,
`width` in bytes, `cycle`, and `pc` (guest CPU instruction, zero for device or
maintenance outside guest execution). Accesses spanning lines can produce
multiple reports. Reports are not deduplicated.

CP15 c7,c6,{0,1}, c7,c10,{0,1}, c7,c14,{0,1} update the accessing CPU's shadow
state for whole-cache or MVA maintenance; c7,c7,0 invalidates its data state too.
ARM11 set/way operations (opcode2=2) update the shadow entry selected by its
actual resident cache tag, as well as maintaining that data line.
MVA maintenance resolves the current translation and affects just that physical
line. Clean preserves validity; invalidate clears validity and staleness;
clean-and-invalidate performs both. Barriers, instruction-cache and TLB
maintenance do not clean data. Unmapped maintenance operands leave state alone.

While diagnostics are enabled, GPU worker tasks execute synchronously on the
emulation thread. Enabling or resetting the mode drains and joins an existing
worker before changing tracker state; disabling it restores the effective
threading choice. The selected renderer and saved settings are preserved.
This observation mode can change host throughput and the relative timing of GPU
work; it does not establish hardware bus ordering. OpenGL uploads/readbacks are
observed when the backend accesses emulated RAM, including deferred writeback;
the host's internal texture/framebuffer caches are not simulated by this tracker.
Scanout follows the current frame-based display model, including panel blanking.

The diagnostic tracker remains conservative and separate from actual ARM11
cache contents. Enabling or resetting diagnostics does not reset guest caches.
Cacheable writes are treated as allocating and resident lines persist until
explicit or coherent-peer invalidation. Dirty obligations persist until an
explicit clean or ownership transfer; the tracker does not predict the MESI
writebacks or migratory-line choices that can occur on a coherent peer read.
The tracker does not retire obligations on incidental replacement or peer-read
writeback. Actual SCU tag RAMs, instruction caches and write-buffer ordering
are not modelled here.
DSP/HLE/audio accesses follow the existing emulated access paths and do not add
DSP cache or DMA timing fidelity. These limitations can produce extra reports
to noncoherent consumers after hardware might have written a line back. A clean trace does not establish hardware
coherence for unobserved access paths. There is a limit of 65,536 pending reports
and 1,048,576 tracked lines; exceeding either makes `getCacheIssues()` fail until
the mode is reset, rather than silently returning an incomplete trace.

## Input and console

`C.KEY` contains zero-based indices: A, B, SELECT, START, RIGHT, LEFT, UP, DOWN, R, L,
X, Y. Use `setKeys(mask)`, `addKeys(mask)`, `clearKeys(mask)`, `addKey(index)`,
`clearKey(index)`, `getKeys()`, and `getKey(index)`. Queries reflect combined host/script
input; `getKey` returns integer 0 or 1, matching mGBA. Script key releases never release a physically held key.

3DS controls: `pressScreen(x, y)` (x 0–319, y 0–239), `releaseScreen()`,
`setLStick(x, y)` (each −2047…2047), `releaseLStick()`, `pressHome()`, `releaseHome()`.
Script touch/stick ownership overrides the corresponding host position until released.
Resetting scripting releases script input and restores host input.

`pressPower()` holds the MCU POWER input; `releasePower()` releases it. A hold
generates MCU event bit 0 after approximately 0.216 emulated seconds (27 MCU
ticks), then bit 1 after 3 seconds (375 ticks), following
[GBATEK's MCU interrupt description](https://mgba-emu.github.io/gbatek/#3dsi2cmcu10h1fhinterruptflags).
At 60 frames per second, hold for at least 13 completed frames for the press
event and 181 for the held event. Repeated presses do not restart the timer;
release cancels future events and does not generate a release event. Event
flags already latched in the MCU survive release or scripting reset. These
events use the MCU mask and GPIO3.9 route described above; they do not directly
request system shutdown. Guest firmware must handle them and write its power
request. Core reset clears held input and timers. Tick phase, custom MCU
firmware debounce settings, and forced shutdown after a prolonged hold are not
modelled.

The codec's five X and five Y touch samples use bit 12 for pen-up, including
while idle or after scripted release. Samples retain the existing 12-bit
coordinate approximation; Circle Pad samples do not carry pen state. Codec
page 103 register 38 retains software enable bit 7 independently of touch.
The model supplies fresh samples synchronously (status bit 1 remains clear);
ADC conversion timing and the full codec enable/configuration sequence are
not modelled.

`console:log/warn/error(text)` and `print(...)` write to the desktop console or headless
stdout. Logging an error message does not throw; use Lua `error()`/`assert()` for test
failures. `console:createBuffer([name])` creates a named monospace text buffer with
`print`, `clear`, `setSize(cols, rows)`, `moveCursor(x, y)`, `advance(columns)`, `setName`,
`getX`, `getY`, `cols`, and `rows` methods. Buffers wrap and scroll within their bounds;
headless output includes text snapshots. Buffer names must be unique. A completely
filled buffer scrolls only when another character or cursor advance needs space. At
exact fill, `(getX(), getY())` is `(0, rows())`, a pending-wrap position beyond the
last visible row. `moveCursor` accepts only visible positions and cancels that wrap.

Savestates, graphical overlays, sockets, persistent script storage, platform-specific
GB/GBA peripherals, and full mGBA script compatibility are not included.
