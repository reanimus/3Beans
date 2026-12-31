/*
    Copyright 2023-2026 Hydr8gon

    This file is part of 3Beans.

    3Beans is free software: you can redistribute it and/or modify it
    under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    3Beans is distributed in the hope that it will be useful, but
    WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
    General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with 3Beans. If not, see <https://www.gnu.org/licenses/>.
*/

#include <cstring>

#include "arm_interp.h"
#include "../core.h"
#include <stdexcept>

template void ArmInterp::runFrame<false, false, false>(Core&);
template void ArmInterp::runFrame<false, false, true>(Core&);
template void ArmInterp::runFrame<false, true, false>(Core&);
template void ArmInterp::runFrame<false, true, true>(Core&);
template void ArmInterp::runFrame<true, false, false>(Core&);
template void ArmInterp::runFrame<true, false, true>(Core&);
template void ArmInterp::runFrame<true, true, false>(Core&);
template void ArmInterp::runFrame<true, true, true>(Core&);


ArmInterp::ArmInterp(Core &core, CpuId id): core(core), id(id) {
    // Initialize the registers for user mode
    for (int i = 0; i < 32; i++)
        registers[i] = &registersUsr[i & 0xF];
}

void ArmInterp::init() {
    // Prepare to execute the boot ROM
    init((id == ARM9) ? 0xFFFF0000 : 0x10000, 0xD3);

    // Don't start extra ARM11 cores right away
    if (id == ARM11C || id == ARM11D)
        halt(BIT(0));
}

void ArmInterp::init(uint32_t entry, uint32_t status) {
    exclusive = false;
    pendingAbort = 0; abortDelay = 0;
    setCpsr(status);
    registersUsr[15] = entry;
    flushPipeline();
}

void ArmInterp::reset() {
    // Reset relevant state for a system reboot
    memset(registersUsr, 0, sizeof(registersUsr));
    memset(registersFiq, 0, sizeof(registersFiq));
    memset(registersSvc, 0, sizeof(registersSvc));
    memset(registersAbt, 0, sizeof(registersAbt));
    memset(registersIrq, 0, sizeof(registersIrq));
    memset(registersUnd, 0, sizeof(registersUnd));
    cpsr = spsrFiq = spsrSvc = spsrAbt = spsrIrq = spsrUnd = 0;
    excAddress = excSize = 0;
    exclusive = event = false;
    pendingAbort = abortDelay = 0;
    unhalt(BIT(0) | BIT(1));
    init();
}

void ArmInterp::resetCycles() {
    // Adjust CPU cycles for a global cycle reset
    if (cycles != -1)
        cycles -= std::min(core.globalCycles, cycles);
}

void ArmInterp::stopCycles(Core *core) {
    // Set the next cycle of halted CPUs to an unreachable value
    for (int i = 0; i < MAX_CPUS; i++)
        if (core->arms[i].halted)
            core->arms[i].cycles = -1;
}

template <bool debug> FORCE_INLINE bool ArmInterp::stepCpu(Core &core, int i, int &cursor) {
    // Run an instruction on a CPU that is due, and report whether execution has to stop there
    if (debug && (core.beforeMask & BIT(i)) && core.beforeInstruction(CpuId(i))) return true;
    if (debug) core.instructionAddress = core.arms[i].debugPc();
    int ticks = core.arms[i].runOpcode<debug>();
    if (debug) core.observingData = false;
    ArmInterp& cpu = core.arms[i];
    if (i == ARM9) cpu.cycles = core.globalCycles + ticks * 2;
    else {
        // CPU clocks, before scaling to scheduler master clocks.
        // Halted WFI/WFE cores retire no instructions and do not
        // advance their counters while in standby.
        core.cp15.advancePmu(CpuId(i), ticks);
        // Carry fractional master cycles across instructions at 2x/3x.
        if (cpu.clockScale == 1) {
            cpu.cycles = core.globalCycles + ticks; // The phase stays at zero
        }
        else {
            unsigned scaled = ticks + cpu.clockPhase;
            cpu.cycles = core.globalCycles + scaled / cpu.clockScale;
            cpu.clockPhase = scaled % cpu.clockScale;
        }
    }
    cursor = i + 1;
    if (debug && (core.afterMask & BIT(i)) && core.afterInstruction(CpuId(i))) return true;
    if (core.i2c.powerRequest()) {
        core.running.store(false);
        return true;
    }
    return false;
}

template <bool cores, bool dsp, bool debug> void ArmInterp::runFrame(Core &core) {
    if (core.i2c.powerRequest()) {
        core.running.store(false);
        return;
    }
    core.running.store(true);
    int cursor = core.schedulerCpu;
    unsigned polls = core.pollInstructions;
    while (core.running.load()) {
        while (core.events[0].cycles > core.globalCycles) {
            auto stop = [&]() {
                // Keep the cursor across debugger/host yields, including mid-cycle stops.
                core.schedulerCpu = cursor;
                core.pollInstructions = polls;
            };
            if (!debug && cursor == 0) {
                // A pass usually runs from the start, so the CPUs can be named instead of looked up
                polls += cores ? 5 : 3;
                if (polls >= 1024) {
                    polls = 0;
                    if (core.shouldYield && core.shouldYield()) return stop();
                }
                for (int i : { ARM11A, ARM11B })
                    if (core.globalCycles >= core.arms[i].cycles && stepCpu<false>(core, i, cursor)) return stop();
                if (cores)
                    for (int i : { ARM11C, ARM11D })
                        if (core.globalCycles >= core.arms[i].cycles && stepCpu<false>(core, i, cursor)) return stop();
                if (core.globalCycles >= core.arms[ARM9].cycles && stepCpu<false>(core, ARM9, cursor)) return stop();
                cursor = MAX_CPUS;
            }
            while (cursor < MAX_CPUS) {
                if (++polls >= 1024) {
                    polls = 0;
                    if (core.shouldYield && core.shouldYield()) return stop();
                }
                int i = cursor;
                if ((i < 2 || i == ARM9 || cores) && core.globalCycles >= core.arms[i].cycles) {
                    if (stepCpu<debug>(core, i, cursor)) return stop();
                } else ++cursor;
                if (!cores && cursor == ARM11C) cursor = ARM9;
            }
            if (dsp) {
                TeakInterp &teak = ((DspLle*)core.dsp)->teak;
                if (core.globalCycles >= teak.cycles)
                    teak.cycles = core.globalCycles + (teak.runOpcode() << 1);

                // The DSP is often the only thing due for a while, so let it continue for as long as
                // the next passes would run nothing else. Stop regularly so that the host is polled.
                for (int count = 0; count < 256; count++) {
                    uint64_t others = std::min(core.arms[ARM9].cycles, core.events[0].cycles);
                    for (int i = 0; i < (cores ? 4 : 2); i++)
                        others = std::min(others, core.arms[i].cycles);
                    if (teak.cycles >= others) break;
                    core.globalCycles = teak.cycles;
                    teak.cycles = core.globalCycles + (teak.runOpcode() << 1);
                    polls++;
                }
                core.globalCycles = std::min(core.arms[ARM9].cycles, teak.cycles);
            } else core.globalCycles = core.arms[ARM9].cycles;
            for (int i = 0; i < (cores ? 4 : 2); i++)
                core.globalCycles = std::min(core.globalCycles, core.arms[i].cycles);
            cursor = 0;
        }
        core.globalCycles = core.events[0].cycles;
        while (!core.events.empty() && core.events[0].cycles <= core.globalCycles) {
            // Retire this event before invoking it. A device callback may
            // cancel/requeue its own task or insert another same-cycle event.
            // Erasing afterward could erase an unrelated event instead.
            auto *task = core.events[0].task;
            core.events.erase(core.events.begin());
            (*task)();
        }
    }
    core.schedulerCpu = cursor;
    core.pollInstructions = polls;
}

template <bool debug> FORCE_INLINE int ArmInterp::runOpcode() {
    struct ExecuteScope {
        bool &flag, previous;
        ExecuteScope(bool &flag): flag(flag), previous(flag) { flag = true; }
        ~ExecuteScope() { flag = previous; }
    } executeScope(executingInstruction);
    if (debug) core.observingData = false;
    const uint32_t instruction = debugPc();
    executingAddress = instruction; executingOpcode = 0;
    if (pendingAbort && !abortDelay && !(cpsr & BIT(8))) {
        uint32_t status = pendingAbort; pendingAbort = 0;
        core.cp15.recordFault(id,0,status,false);
        *registers[15] = instruction + 8 - ((cpsr & BIT(5)) ? 2 : 0);
        return exception(0x10);
    }
    if (abortDelay) --abortDelay;
    if (pipelineFaults[0]) {
        core.cp15.recordFault(id, instruction, pipelineFaults[0], true);
        *registers[15] = instruction + 4 - ((cpsr & BIT(5)) ? 2 : 0);
        return exception(0x0C);
    }
    // Keep faults with their prefetched instructions, including across branches.
    pipelineFaults[0] = pipelineFaults[1];
    fetchFault = 0;
    uint32_t opcode = pipeline[0];
    executingOpcode = opcode;
    bool thumb = cpsr & BIT(5);
    bool thumbBlock = thumb && ((opcode & 0xF000) == 0xC000 ||
        (opcode & 0xF600) == 0xB400);
    unsigned baseIndex = thumbBlock ? ((opcode & 0xF000) == 0xC000 ? (opcode >> 8) & 7 : 13) :
        (opcode >> 16) & 15;
    uint32_t *baseRegister = registers[baseIndex];
    uint32_t base = *baseRegister;
    try {
        pipeline[0] = pipeline[1];

        // Execute an instruction
        if (cpsr & BIT(5)) { // THUMB mode
            // Increment the program counter and fill the pipeline from pointer or fallback
            pipeline[1] = (((*registers[15] += 2) & 0x3FE) && pcData) ? U8TO16(pcData += 2, 0) : getOpcode16();

            pipelineFaults[1] = fetchFault;
            if (debug) core.observingData = true;
            // Execute a THUMB instruction
            if (thumbBlock) checkBlockAlignment(opcode, true);
            return (this->*thumbInstrs[(opcode >> 6) & 0x3FF])(opcode);
        }
        else { // ARM mode
            // Increment the program counter and fill the pipeline from pointer or fallback
            pipeline[1] = (((*registers[15] += 4) & 0x3FC) && pcData) ? U8TO32(pcData += 4, 0) : getOpcode32();

            pipelineFaults[1] = fetchFault;
            if (debug) core.observingData = true;
            // Execute an ARM instruction based on its condition
            switch (condition[((opcode >> 24) & 0xF0) | (cpsr >> 28)]) {
                case 0: return 1; // False
                case 2: return handleReserved(opcode); // Reserved
                default:
                    // Only coprocessor encodings need to be checked for acceptance
                    if ((opcode & 0x0C000000) == 0x0C000000 && undefinedCoprocessor(opcode)) return undefinedInstruction();
                    if ((opcode & 0x0E000090) == 0x00000090 && (opcode & 0x60)) {
                        // Addressing mode 3: odd doubleword pairs are Undefined
                        // on both cores. ARM946E-S also rejects P=0,W=1 for all
                        // six extra load/store forms; MPCore aliases ordinary
                        // post-indexing. Check before any operand or bus access.
                        bool oddDouble = !(opcode & BIT(20)) && (opcode & BIT(6)) && (opcode & BIT(12));
                        bool reserved9 = id == ARM9 && (opcode & (BIT(24) | BIT(21))) == BIT(21);
                        if (oddDouble || reserved9) return undefinedInstruction();
                    }
                    if ((opcode & 0x0E000000) == 0x08000000) checkBlockAlignment(opcode, false);
                    return (this->*armInstrs[((opcode >> 16) & 0xFF0) | ((opcode >> 4) & 0xF)])(opcode);
            }
        }
    } catch (const ArmMemoryFault& fault) {
        // Both CPUs use the base-restored abort model, including block
        // transfers that updated the base or loaded it before a later fault.
        if (thumbBlock || (!thumb && ((opcode & 0x0C000000) == 0x04000000 ||
                       (opcode & 0x0E000000) == 0x08000000 ||
                       (opcode & 0x0E000090) == 0x00000090)))
            *baseRegister = base;
        core.cp15.recordFault(id, fault.address, fault.status, false, fault.write);
        *registers[15] = instruction + 8 - (thumb ? 2 : 0);
        return exception(0x10);
    }
}

uint16_t ArmInterp::getOpcode16() {
    struct FetchScope {
        bool &flag; bool previous;
        FetchScope(bool &flag): flag(flag), previous(flag) { flag = false; }
        ~FetchScope() { flag = previous; }
    } fetchScope(core.observingData);
    fetchFault = 0;
    try {
        // Set the opcode pointer or fall back to a regular 16-bit opcode read
        if (!(pcData = core.cp15.getReadPtr(id, *registers[15])))
            return core.cp15.readCode<uint16_t>(id, *registers[15]);
        pcData += (*registers[15] & 0xFFE);
        return U8TO16(pcData, 0);
    } catch (const ArmMemoryFault& fault) {
        pcData = nullptr;
        fetchFault = fault.status;
        return 0;
    }
}

uint32_t ArmInterp::getOpcode32() {
    struct FetchScope {
        bool &flag; bool previous;
        FetchScope(bool &flag): flag(flag), previous(flag) { flag = false; }
        ~FetchScope() { flag = previous; }
    } fetchScope(core.observingData);
    fetchFault = 0;
    try {
        // Set the opcode pointer or fall back to a regular 32-bit opcode read
        if (!(pcData = core.cp15.getReadPtr(id, *registers[15])))
            return core.cp15.readCode<uint32_t>(id, *registers[15]);
        pcData += (*registers[15] & 0xFFC);
        return U8TO32(pcData, 0);
    } catch (const ArmMemoryFault& fault) {
        pcData = nullptr;
        fetchFault = fault.status;
        return 0;
    }
}

void ArmInterp::halt(uint8_t mask) {
    // Set a halt bit and disable the CPU if newly halted
    bool before = halted;
    halted |= mask;
    if (!before && halted)
        core.schedule(ARM_STOP_CYCLES, 0);
}

void ArmInterp::unhalt(uint8_t mask) {
    // Clear a halt bit and enable the CPU if newly unhalted
    bool before = halted;
    halted &= ~mask;
    if (before && !halted)
        cycles = 0;
}

int ArmInterp::exception(uint8_t vector) {
    // Switch the CPU mode, save the return address, and jump to the exception vector
    static const uint8_t modes[] = { 0x13, 0x1B, 0x13, 0x17, 0x17, 0x13, 0x12, 0x11 };
    uint32_t state = cpsr;
    if (id != ARM9) state = (state & ~BIT(9)) | ((core.cp15.readReg(id, 1, 0, 0) & BIT(25)) >> 16);
    setCpsr((state & ~0x3F) | BIT(7) | modes[vector >> 2] |
        ((id != ARM9 && (vector == 0x0C || vector == 0x10 || vector == 0x18 || vector == 0x1C)) ? BIT(8) : 0), true); // ARM, interrupts off, new mode
    *registers[14] = *registers[15] + ((*spsr & BIT(5)) >> 4);
    *registers[15] = core.cp15.exceptAddrs[id] + vector;
    flushPipeline();
    return 3;
}

void ArmInterp::flushPipeline() {
    struct FetchScope {
        bool &flag; bool previous;
        FetchScope(bool &flag): flag(flag), previous(flag) { flag = false; }
        ~FetchScope() { flag = previous; }
    } fetchScope(core.observingData);
    // Adjust the program counter and refill the pipeline after a jump
    if (cpsr & BIT(5)) { // THUMB mode
        *registers[15] &= ~0x1;
        pipeline[0] = getOpcode16(); pipelineFaults[0] = fetchFault;
        // Fetch the second opcode as when running from one to the next
        pipeline[1] = (((*registers[15] += 2) & 0x3FE) && pcData) ? U8TO16(pcData += 2, 0) : getOpcode16();
        pipelineFaults[1] = fetchFault;
    }
    else { // ARM mode
        *registers[15] &= ~0x3;
        pipeline[0] = getOpcode32(); pipelineFaults[0] = fetchFault;
        pipeline[1] = (((*registers[15] += 4) & 0x3FC) && pcData) ? U8TO32(pcData += 4, 0) : getOpcode32();
        pipelineFaults[1] = fetchFault;
    }
}

void ArmInterp::setCpsr(uint32_t value, bool save) {
    // Swap banked registers if the CPU mode changed
    if ((value & 0x1F) != (cpsr & 0x1F)) {
        invalidatePc();
        switch (value & 0x1F) {
        case 0x10: // User
        case 0x1F: // System
            registers[8] = &registersUsr[8];
            registers[9] = &registersUsr[9];
            registers[10] = &registersUsr[10];
            registers[11] = &registersUsr[11];
            registers[12] = &registersUsr[12];
            registers[13] = &registersUsr[13];
            registers[14] = &registersUsr[14];
            spsr = nullptr;
            break;

        case 0x11: // FIQ
            registers[8] = &registersFiq[0];
            registers[9] = &registersFiq[1];
            registers[10] = &registersFiq[2];
            registers[11] = &registersFiq[3];
            registers[12] = &registersFiq[4];
            registers[13] = &registersFiq[5];
            registers[14] = &registersFiq[6];
            spsr = &spsrFiq;
            break;

        case 0x12: // IRQ
            registers[8] = &registersUsr[8];
            registers[9] = &registersUsr[9];
            registers[10] = &registersUsr[10];
            registers[11] = &registersUsr[11];
            registers[12] = &registersUsr[12];
            registers[13] = &registersIrq[0];
            registers[14] = &registersIrq[1];
            spsr = &spsrIrq;
            break;

        case 0x13: // Supervisor
            registers[8] = &registersUsr[8];
            registers[9] = &registersUsr[9];
            registers[10] = &registersUsr[10];
            registers[11] = &registersUsr[11];
            registers[12] = &registersUsr[12];
            registers[13] = &registersSvc[0];
            registers[14] = &registersSvc[1];
            spsr = &spsrSvc;
            break;

        case 0x17: // Abort
            registers[8] = &registersUsr[8];
            registers[9] = &registersUsr[9];
            registers[10] = &registersUsr[10];
            registers[11] = &registersUsr[11];
            registers[12] = &registersUsr[12];
            registers[13] = &registersAbt[0];
            registers[14] = &registersAbt[1];
            spsr = &spsrAbt;
            break;

        case 0x1B: // Undefined
            registers[8] = &registersUsr[8];
            registers[9] = &registersUsr[9];
            registers[10] = &registersUsr[10];
            registers[11] = &registersUsr[11];
            registers[12] = &registersUsr[12];
            registers[13] = &registersUnd[0];
            registers[14] = &registersUnd[1];
            spsr = &spsrUnd;
            break;

        default:
            if (id == ARM9)
                LOG_CRIT("Unknown ARM9 CPU mode: 0x%X\n", value & 0x1F);
            else
                LOG_CRIT("Unknown ARM11 core %d CPU mode: 0x%X\n", id, value & 0x1F);
            break;
        }
    }

    // Set the CPSR, save the old value, and check if an interrupt should occur
    if (save && spsr) *spsr = cpsr;
    cpsr = value;
    core.interrupts.checkInterrupt(id);
}

bool ArmInterp::undefinedCoprocessor(uint32_t opcode) const {
    bool memory = (opcode & 0x0E000000) == 0x0C000000;
    bool operation = (opcode & 0x0F000000) == 0x0E000000;
    if (!memory && !operation) return false;
    unsigned pn = (opcode >> 8) & 15;
    // No external coprocessors are connected. Only ARM11 has VFP, and its
    // VFPv2 interface does not accept the unconditional coprocessor forms.
    if (pn < 14) return id == ARM9 || (pn != 10 && pn != 11) || (opcode >> 28) == 15;
    // DDI0100I B3.2.1 and DDI0379A 5.6.1: neither internal coprocessor
    // accepts unconditional instructions. This includes the CP14 debug forms.
    if ((opcode >> 28) == 15) return true;
    if (memory) {
        // Neither implements MCRR/MRRC. ARM946E-S has no CP14 LDC/STC;
        // measured MPCore DTR transfers ignore N and transfer one word.
        if (pn == 15 || id == ARM9 || (opcode & 0x0FE00000) == 0x0C400000) return true;
        return ((opcode >> 12) & 15) != 5 || !(opcode & (BIT(24) | BIT(23) | BIT(21))) ||
            ((cpsr & 31) == 0x10 && (debugStatus & BIT(12)));
    }
    // CP14 exists internally, but ARM946E-S exposes no MRC debug-channel
    // access: the hardware census rejects every CP14 MRC encoding.
    if (pn == 14) {
        // D106/D108 writes confirm the ARM9's absent console DCC as well.
        if (id == ARM9) return true;
        if (!(opcode & BIT(4))) return true; // No CDP debug instruction exists.
        unsigned op = (opcode >> 21) & 7, cn = (opcode >> 16) & 15;
        unsigned cm = opcode & 15, cp = (opcode >> 5) & 7;
        bool user = (cpsr & 31) == 0x10;
        if (!(opcode & BIT(20))) {
            if (op == 0) {
                if (cn) return true;
                if (!cp && cm == 1) return user; // DSCR is privileged.
                if (!cp && cm == 5) return user && (debugStatus & BIT(12));
                // Implemented debug registers are accessible in Monitor mode.
                bool other = (!cp && cm == 7) ||
                    ((cp == 4 || cp == 5) && cm < 6) || (cp >= 6 && cm < 2);
                return !other || user || !(debugStatus & BIT(15));
            }
            // Silicon deviation, paired D107/D108: JIDR writes complete and
            // are ignored in both modes, contrary to DDI0100I A2.10.5.
            if (op == 7 && !cm && !cp && cn < 4)
                return user && (cn == 1 || (cn >= 2 && (jazelleOs & 1)));
            return false; // Unexecuted write banks retain diagnostic handling.
        }
        if (op == 0) {
            if (cn || (user && (debugStatus & BIT(12)))) return true;
            if (!cp && (cm == 0 || cm == 1 || cm == 5)) return false;
            bool other = (!cp && cm == 7) ||
                ((cp == 4 || cp == 5) && cm < 6) || (cp >= 6 && cm < 2);
            return !other || user || !(debugStatus & BIT(15));
        }
        // The full console census also exposes a privileged opcode1=1 bank
        // and four Jazelle registers (only the ID is User-accessible).
        if (op == 1) return user || cn;
        if (op == 7) return cm || cp || cn > 3 || (user && (cn != 0 || (jazelleOs & 1)));
        return true;
    }
    // Both reject CDP; ARM9 also rejects every User-mode CP15 register access.
    // ARM11 has specific User-accessible registers/barriers decoded separately.
    return !(opcode & BIT(4)) || (id == ARM9 && (cpsr & 31) == 0x10);
}

int ArmInterp::handleReserved(uint32_t opcode) {
    if (undefinedCoprocessor(opcode)) return undefinedInstruction();
    // Check for special opcodes that use the reserved condition code
    if ((opcode & 0xE000000) == 0xA000000)
        return blx(opcode); // BLX label
    else if ((opcode & 0x0FF00000) == 0x01000000) { // CPS / SETEND
        if (id == ARM9) return undefinedInstruction();
        if (opcode & BIT(5)) return undefinedInstruction();
        // The hardware field census decodes imod=00, mmod=0 as SETEND,
        // regardless of bit 16 and the other SBZ fields.
        if (!(opcode & 0xE0000)) {
            cpsr = (cpsr & ~BIT(9)) | (opcode & BIT(9));
            return 1;
        }
        return cps(opcode);
    }
    else if ((opcode & 0x0FF000F0) == 0x05700010)
        return id == ARM9 ? undefinedInstruction() : clrex(opcode); // SBO/SBZ fields ignored.
    else if ((opcode & 0x0C70F000) == 0x0450F000 &&
        (id == ARM9 || (opcode & BIT(24))) && (!(opcode & BIT(25)) || !(opcode & BIT(4))))
        return pld(opcode); // ARM946E-S also accepts the P=0 PLD shapes.
    else if (id == ARM9 && (opcode & 0x0FF000F0) == 0x01200070)
        return bkpt(opcode); // ARM946E-S recognizes the cond=1111 BKPT shape.
    else if ((opcode & 0xE5FFFE0) == 0x84D0500)
        return id == ARM9 ? undefinedInstruction() : srs(opcode); // SRS[DA/IA/DB/IB] sp!,#mode
    else if ((opcode & 0xE50FFFF) == 0x8100A00)
        return id == ARM9 ? undefinedInstruction() : rfe(opcode); // RFE[DA/IA/DB/IB] Rn!
    return unkArm(opcode);
}

void ArmInterp::checkBlockAlignment(uint32_t opcode, bool thumb) {
    if (id == ARM9) return;
    uint32_t address;
    bool write;
    if (!thumb) {
        if ((opcode & 0x0E000000) != 0x08000000) return;
        unsigned count = bitCount[opcode & 255] + bitCount[(opcode >> 8) & 255];
        if (!count) return; // Empty lists are architecturally unpredictable.
        address = *registers[(opcode >> 16) & 15];
        if (opcode & BIT(23)) address += (opcode & BIT(24)) ? 4 : 0;
        else address -= count * 4 - ((opcode & BIT(24)) ? 0 : 4);
        write = !(opcode & BIT(20));
    } else if ((opcode & 0xF000) == 0xC000) {
        if (!(opcode & 255)) return;
        address = *registers[(opcode >> 8) & 7];
        write = !(opcode & BIT(11));
    } else if ((opcode & 0xF600) == 0xB400) { // PUSH/POP, including LR/PC.
        unsigned count = bitCount[opcode & 255] + bool(opcode & BIT(8));
        if (!count) return;
        address = *registers[13];
        write = !(opcode & BIT(11));
        if (write) address -= count * 4;
    } else return;
    // Check the first bus address before any handler modifies registers or SP.
    core.cp15.checkNaturalAlignment(id, address, 4, write);
}

int ArmInterp::undefinedInstruction() {
    // exception() includes the saved Thumb state when calculating LR_und.
    *registers[15] -= 4;
    return exception(0x04);
}

int ArmInterp::unhandledInstruction() {
    return (core.bootConfig.trapUnhandled & (id == ARM9 ? TrapArm9 : TrapArm11))
        ? undefinedInstruction() : 1;
}

int ArmInterp::unkArm(uint32_t opcode) {
    // Remaining primary/secondary integer slots are Undefined on these cores.
    // Supported hardware awaiting implementation uses unhandledInstruction().
    if (id == ARM9)
        LOG_CRIT("Unknown ARM9 ARM opcode: 0x%X\n", opcode);
    else
        LOG_CRIT("Unknown ARM11 core %d ARM opcode: 0x%X\n", id, opcode);
    return undefinedInstruction();
}

int ArmInterp::unkThumb(uint16_t opcode) {
    // Handle an unknown THUMB opcode
    if (id == ARM9)
        LOG_CRIT("Unknown ARM9 THUMB opcode: 0x%X\n", opcode);
    else
        LOG_CRIT("Unknown ARM11 core %d THUMB opcode: 0x%X\n", id, opcode);
    return undefinedInstruction();
}

uint32_t ArmInterp::debugReadRegister(const std::string &name) const {
    if (name == "pc" || name == "r15") return debugPc();
    if (name == "cpsr") return cpsr;
    if (name == "spsr") {
        if (!spsr) throw std::runtime_error("SPSR is unavailable in this CPU mode");
        return *spsr;
    }
    int index = name == "sp" ? 13 : name == "lr" ? 14 : -1;
    for (int i = 0; i < 15; ++i) if (name == "r" + std::to_string(i)) index = i;
    if (index < 0) throw std::runtime_error("Unknown ARM register: " + name);
    return *registers[index];
}

void ArmInterp::debugWriteRegister(const std::string &name, uint32_t value) {
    if (name == "pc" || name == "r15") {
        *registers[15] = value; flushPipeline(); return;
    }
    if (name == "cpsr") {
        unsigned mode = value & 31;
        if (mode != 0x10 && mode != 0x11 && mode != 0x12 && mode != 0x13 &&
            mode != 0x17 && mode != 0x1B && mode != 0x1F)
            throw std::runtime_error("Invalid CPSR processor mode");
        uint32_t pc = debugPc(); setCpsr(value); *registers[15] = pc; flushPipeline(); return;
    }
    if (name == "spsr") {
        if (!spsr) throw std::runtime_error("SPSR is unavailable in this CPU mode");
        *spsr = value; return;
    }
    int index = name == "sp" ? 13 : name == "lr" ? 14 : -1;
    for (int i = 0; i < 15; ++i) if (name == "r" + std::to_string(i)) index = i;
    if (index < 0) throw std::runtime_error("Unknown ARM register: " + name);
    *registers[index] = value;
}
