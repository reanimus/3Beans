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
#include "../core.h"

#define IRQ_NONE 0x3FF

void Interrupts::reset() {
    // Reset relevant state for a system reboot
    memset(cfg11MpBootcnt, 0, sizeof(cfg11MpBootcnt));
    memset(scheduled, 0, sizeof(scheduled));
    memset(sources, 0, sizeof(sources));
    memset(mpIle, 0, sizeof(mpIle));
    memset(mpIp, 0, sizeof(mpIp));
    memset(mpIa, 0, sizeof(mpIa));
    memset(mpPriorityL, 0, sizeof(mpPriorityL));
    memset(mpPriorityG, 0, sizeof(mpPriorityG));
    memset(mpTarget, 0, sizeof(mpTarget));
    mpPrioMask[ARM11A] = mpPrioMask[ARM11B] = mpPrioMask[ARM11C] = mpPrioMask[ARM11D] = 0xF0;
    mpIe[0] = 0xFFFF, mpIe[1] = mpIe[2] = mpIe[3] = 0;
    mpIge = irqIe = irqIf = 0;
    cfg11MpClkcnt = 0;
}

void Interrupts::sampleLevel(unsigned type) {
    unsigned bank = type / 32;
    uint32_t mask = BIT(type & 31);
    if (edgeTriggered(type) || !(inputLevels[bank - 1] & mpIe[bank] & mask)) return;
    // Do not change a request's target list once Pending/Active (10.5.7), or
    // mark a level Pending while Active on any CPU (10.3.2).
    for (int cpu = 0; cpu < 4; ++cpu)
        if ((pending(CpuId(cpu), bank) | mpIa[cpu][bank]) & mask) return;
    for (int cpu = 0; cpu < 4; ++cpu)
        if (mpTarget[type] & BIT(cpu)) levelPending[cpu][bank - 1] |= mask;
}

void Interrupts::setInputLevel(unsigned type, bool high) {
    // Shared peripheral inputs only. SGIs and private timer events use pulses.
    if (type < 32 || type >= 128) return;
    uint32_t &levels = inputLevels[(type >> 5) - 1], mask = BIT(type & 31);
    bool old = levels & mask;
    if (old == high) return;
    levels = (levels & ~mask) | (high ? mask : 0);
    if (high && edgeTriggered(type)) sendInterrupt(ARM11, type);
    else {
        if (high) sampleLevel(type);
        else for (auto &pending : levelPending) pending[(type / 32) - 1] &= ~mask;
        checkInterrupt(ARM11);
    }
}

void Interrupts::sendInterrupt(CpuId id, int type) {
    // Send an interrupt to the ARM9
    if (id == ARM9) {
        // Set the interrupt's request bit
        if (type != -1)
            irqIf |= BIT(type);

        // Schedule an interrupt if any requested interrupts are enabled
        if (scheduled[ARM9] || !(irqIe & irqIf)) return;
        core.schedule(ARM9_INTERRUPT, 2);
        scheduled[ARM9] = true;
        return;
    }

    // Record requests independently of the distributor/interface delivery gates.
    for (int i = 0; i < MAX_CPUS - 1; i++) {
        // Set the interrupt's pending bit on targeted cores
        if (type != -1 && (readMpTarget(id, type) & BIT(i)))
            mpIp[i][type >> 5] |= BIT(type & 0x1F);

        // Schedule an interrupt if any pending interrupts are enabled
        if (!mpIge || !mpIle[i] || scheduled[i] || eligibleInterrupt(CpuId(i)) == IRQ_NONE) continue;
        core.schedule(Task(ARM11A_INTERRUPT + i), 1);
        scheduled[i] = true;
    }
}

void Interrupts::interrupt(CpuId id) {
    // Delivery was queued earlier; masks or pending state may have changed.
    if (id == ARM9 ? !(irqIe & irqIf) :
        (!mpIge || !mpIle[id] || eligibleInterrupt(id) == IRQ_NONE)) {
        scheduled[id] = false;
        return;
    }
    // Set the unhalted bit for extra ARM11 cores if started, or ignore the interrupt
    // exception() changes CPSR and rechecks IRQs; do not queue this delivery again.
    scheduled[id] = true;
    bool takeIrq = !(core.arms[id].cpsr & BIT(7));
    if (id == ARM11C || id == ARM11D) {
        if (!(cfg11MpBootcnt[id - 2] & BIT(4))) { scheduled[id] = false; return; }
        if (takeIrq || !(core.arms[id].halted & BIT(1)))
            cfg11MpBootcnt[id - 2] |= BIT(5);
    }

    // An asserted IRQ wakes WFI even with CPSR.I set. WFE only ends if
    // the IRQ is taken; masked pending IRQs do not generate events.
    if (takeIrq) core.arms[id].exception(0x18);
    core.arms[id].unhalt(BIT(0) | (takeIrq ? BIT(1) : 0));
    scheduled[id] = false;
}

void Interrupts::halt(CpuId id, uint8_t type) {
    // Halt a CPU and make sure it should stay halted
    core.arms[id].halt(BIT(type));
    // A previously delivered but still-pending IRQ must also wake a new wait.
    checkInterrupt(id);
    if (id != ARM9) tryClockSwitch();

    // Clear the unhalted bit for extra ARM11 cores
    if (id != ARM11C && id != ARM11D) return;
    cfg11MpBootcnt[id - 2] &= ~BIT(5);

    // Disable an extra ARM11 core if newly stopped
    if ((cfg11MpBootcnt[id - 2] & (BIT(0) | BIT(4))) != BIT(4)) return;
    cfg11MpBootcnt[id - 2] &= ~BIT(4);
    LOG_INFO("Disabling ARM11 core %d\n", id);
    core.schedule(UPDATE_RUN_FUNC, 0);
}

uint16_t Interrupts::readCfg11Socinfo() {
    // Read a value indicating the console type
    return core.n3dsMode ? 0x7 : 0x1;
}

uint8_t Interrupts::readCfg11MpBootcnt(int i) {
    // Read from a CFG11_MP_BOOTCNT register or a dummy value depending on ID
    if (!core.n3dsMode) return 0; // N3DS-exclusive
    return (i >= 2) ? cfg11MpBootcnt[i - 2] : 0x30;
}

uint32_t Interrupts::readMpScuConfig() {
    // SMP bits reflect ACTLR on each physically present core (Table 9-4).
    uint32_t value = core.n3dsMode ? 0x5003 : 1;
    for (unsigned cpu = 0; cpu < (core.n3dsMode ? 4U : 2U); ++cpu)
        if (core.cp15.smpEnabled(CpuId(cpu))) value |= BIT(cpu + 4);
    return value;
}

void Interrupts::writeMpScuControl(CpuId id, uint32_t mask, uint32_t value) {
    if (!(mpScuControl & BIT(id + 1))) return;
    mask &= 0x3FFF;
    uint32_t next = (mpScuControl & ~mask) | (value & mask);
    // The architecture prevents clearing every SCU write permission. Retain
    // the previous permissions for this unspecified all-zero case.
    if (!(next & 0x1E)) next |= mpScuControl & 0x1E;
    mpScuControl = next;
    core.cp15.invalidateFast(); // Coherency is part of each page's cache policy
}

uint32_t Interrupts::readMpAck(CpuId id) {
    // Read the next pending interrupt and switch it to active state
    uint32_t value = eligibleInterrupt(id);
    if (value == IRQ_NONE) return value;
    activeStack[id].push_back({value, priority(id, value & 0x3FF)});
    int i = (value >> 5) & 0x3;
    uint32_t mask = BIT(value & 0x1F);
    mpIa[id][i] |= mask;

    unsigned type = value & 0x3FF, source = value >> 10;
    if (type < 16) activeSources[id][type] |= BIT(source);
    bool oneOfN = type < 16 ? (sgiConfig[source] & BIT(type * 2)) :
        type >= 32 && (sharedConfig[type / 16 - 2] & BIT((type & 15) * 2));
    // 1-N acknowledgement removes this request from every target. For SGIs,
    // only the acknowledged source is removed; other senders remain pending.
    for (int peer = 0; peer < 4; ++peer) {
        if (!oneOfN && peer != id) continue;
        if (type >= 16 || !(sources[peer][type] &= ~BIT(source)))
            mpIp[peer][i] &= ~mask;
        if (type >= 32) levelPending[peer][i - 1] &= ~mask;
    }
    return value;
}

uint32_t Interrupts::eligibleInterrupt(CpuId id) {
    uint32_t pending = selectPending(id, true);
    if (pending == IRQ_NONE || priority(id, pending & 0x3FF) >= mpPrioMask[id]) return IRQ_NONE;
    if (activeStack[id].empty()) return pending;
    unsigned shift = mpBinary[id] + 1;
    return (priority(id, pending & 0x3FF) >> shift) < (readMpRunning(id) >> shift) ? pending : IRQ_NONE;
}

uint32_t Interrupts::readMpPending(CpuId id) {
    return selectPending(id, false);
}

uint32_t Interrupts::selectPending(CpuId id, bool acknowledge) {
    // Find the lowest enabled and pending interrupt type with the highest priority
    uint32_t type = IRQ_NONE, prio = 0xF0, mask;
    for (int i = 0; i < MAX_CPUS - 1; i++) {
        mask = mpIe[i] & pending(id, i);
        if (acknowledge) mask &= ~(mpIa[id][i] & (i ? UINT32_MAX : 0xFFFF0000));
        if (!mask) continue;
        for (int bit = 0; mask >> bit; bit++) {
            if (~mask & BIT(bit)) continue;
            uint32_t t = (i << 5) + bit;
            if (t < 16 && !(sources[id][t] & ~(acknowledge ? activeSources[id][t] : 0))) continue;
            if (acknowledge && t >= 32 && oneOfN(t) && ((mpIa[0][i] | mpIa[1][i] | mpIa[2][i] | mpIa[3][i]) & BIT(bit))) continue;
            uint32_t p = (t < 0x20) ? mpPriorityL[id][t] : mpPriorityG[t - 0x20];
            if (p < prio) type = t, prio = p;
        }
    }

    // HPPIR includes Pending+Active requests and ignores the CPU priority mask.
    // IAR selection excludes active instances before choosing the best candidate.
    if (type >= 0x10) return type;

    // Append the lowest source core ID for software interrupts
    for (int i = 0; i < MAX_CPUS - 1; i++)
        if (sources[id][type] & ~(acknowledge ? activeSources[id][type] : 0) & BIT(i)) return (i << 10) | type;
    return IRQ_NONE;
}

uint32_t Interrupts::readMpCtrlType() {
    // Read a value indicating IRQ features based on console type
    return core.n3dsMode ? 0x63 : 0x23;
}

uint8_t Interrupts::readMpTarget(CpuId id, int i) {
    // Read from one of the MP_TARGET registers, or special-case private sources
    return (i >= 0x1D && i <= 0x1F) ? BIT(id) : mpTarget[i];
}

void Interrupts::tryClockSwitch() {
    if (!core.n3dsMode) return;
    for (int i = 0; i < ARM9; ++i) {
        if (i >= ARM11C && !(cfg11MpBootcnt[i - 2] & BIT(4))) continue;
        if (!(core.arms[i].halted & BIT(0))) return; // WFI, not WFE
    }
    unsigned mode = cfg11MpClkcnt & 7;
    if (mode > 3 && mode != 5) return; // Undocumented modes do not select a clock.
    if (mode == ((cfg11MpClkcnt >> 16) & 7)) return;
    LOG_INFO("Changing to clock/FCRAM mode %u\n", mode);
    cfg11MpClkcnt = (cfg11MpClkcnt & ~0x70000) | (mode << 16) | BIT(15);
    unsigned scale = mode == 5 ? 3 : mode == 3 ? 2 : 1;
    for (int i = 0; i < ARM9; ++i) core.arms[i].setClockScale(scale);
    core.timers.setMpScale(scale);
    core.memory.updateMap(false, 0x28000000, 0x2FFFFFFF);
    core.memory.updateMap(true, 0x28000000, 0x2FFFFFFF);
    sendInterrupt(ARM11, 0x58);
}

void Interrupts::writeCfg11MpClkcnt(uint32_t mask, uint32_t value) {
    // Write to the CFG11_MP_CLKCNT register
    if (!core.n3dsMode) return; // N3DS-exclusive
    uint32_t mask2 = (mask & 0x7);
    cfg11MpClkcnt = (cfg11MpClkcnt & ~mask2) | (value & mask2);

    // Acknowledge the interrupt bit if it's set
    if (value & mask & BIT(15))
        cfg11MpClkcnt &= ~BIT(15);
    tryClockSwitch();
}

void Interrupts::writeCfg11MpBootcnt(int i, uint8_t value) {
    // Write to one of the CFG11_MP_BOOTCNT registers
    if (!core.n3dsMode) return; // N3DS-exclusive
    cfg11MpBootcnt[i - 2] = (cfg11MpBootcnt[i - 2] & ~0x3) | (value & 0x3);

    // Enable an extra ARM11 core if newly started
    if ((cfg11MpBootcnt[i - 2] & (BIT(0) | BIT(4))) != BIT(0)) return;
    core.arms[i].unhalt(BIT(0) | BIT(1));
    cfg11MpBootcnt[i - 2] |= (BIT(4) | BIT(5));
    LOG_INFO("Enabling ARM11 core %d\n", i);
    core.schedule(UPDATE_RUN_FUNC, 0);
}

void Interrupts::writeMpIle(CpuId id, uint32_t mask, uint32_t value) {
    // Write to a core's local interrupt enable bit
    mask &= 0x1;
    mpIle[id] = (mpIle[id] & ~mask) | (value & mask);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpPrioMask(CpuId id, uint32_t mask, uint32_t value) {
    // Write to a core's local priority mask register
    mask &= 0xF0;
    mpPrioMask[id] = (mpPrioMask[id] & ~mask) | (value & mask);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpConfig(CpuId id, unsigned index, uint32_t mask, uint32_t value) {
    if (index == 0) {
        mask &= 0x55555555; // SGIs are always edge-triggered; model is source-banked.
        sgiConfig[id] = (sgiConfig[id] & ~mask) | (value & mask);
    } else if (index >= 2 && index < 8)
        sharedConfig[index - 2] = (sharedConfig[index - 2] & ~mask) | (value & mask);
    if (index >= 2 && index < 8)
        for (unsigned type = index * 16; type < index * 16 + 16; ++type) sampleLevel(type);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpBinary(CpuId id, uint32_t mask, uint32_t value) {
    unsigned bits = (mpBinary[id] & ~(mask & 7)) | (value & mask & 7);
    mpBinary[id] = bits < 3 ? 3 : bits;
    checkInterrupt(ARM11);
}

void Interrupts::writeMpEoi(CpuId id, uint32_t mask, uint32_t value) {
    // Hardware drops running priority on every EOI, independently of whether
    // the named ID/source is active. Deactivation is a separate operation.
    auto& stack = activeStack[id];
    if (!stack.empty()) stack.pop_back();
    uint32_t acknowledge = value & mask;
    unsigned type = acknowledge & 0x3FF, source = (acknowledge >> 10) & 7;
    if (type < 16) {
        activeSources[id][type] &= ~BIT(source);
        if (!activeSources[id][type]) mpIa[id][0] &= ~BIT(type);
    } else if (type < 128)
        mpIa[id][type >> 5] &= ~BIT(type & 31);
    if (type >= 32 && type < 128) sampleLevel(type);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpIge(uint32_t mask, uint32_t value) {
    // Write to the global interrupt enable bit
    mask &= 0x1;
    mpIge = (mpIge & ~mask) | (value & mask);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpIeSet(int i, uint32_t mask, uint32_t value) {
    // Set interrupt enable bits and check if any should trigger
    mpIe[i] |= (value & mask);
    if (i) for (unsigned bit = 0; bit < 32; ++bit)
        if (value & mask & BIT(bit)) sampleLevel(i * 32 + bit);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpIeClear(int i, uint32_t mask, uint32_t value) {
    // Clear interrupt enable bits
    if (!i) mask &= ~0xFFFF;
    mpIe[i] &= ~(value & mask);
}

void Interrupts::writeMpIpSet(int i, uint32_t mask, uint32_t value) {
    // Set interrupt pending bits on targeted ARM11 cores and check if any should trigger
    for (int j = 0; (value & mask) >> j; j++)
        if (value & mask & BIT(j))
            for (CpuId id = ARM11A; id < ARM9; id = CpuId(id + 1))
                if (mpTarget[(i << 5) + j] & BIT(id))
                    mpIp[id][i] |= BIT(j);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpIpClear(int i, uint32_t mask, uint32_t value) {
    // Clear interrupt pending bits on all ARM11 cores
    if (!i) mask &= ~0xFFFF;
    for (int id = 0; id < MAX_CPUS - 1; id++)
        mpIp[id][i] &= ~(value & mask);
    if (i) {
        for (auto &pending : levelPending) pending[i - 1] &= ~(value & mask);
        for (unsigned bit = 0; bit < 32; ++bit)
            if (value & mask & BIT(bit)) sampleLevel(i * 32 + bit);
    }
    checkInterrupt(ARM11);
}

void Interrupts::writeMpPriorityL(CpuId id, int i, uint8_t value) {
    // Write to one of the local MP_PRIORITY registers if it's writable
    if (i >= 0x10 && i <= 0x1C) return;
    mpPriorityL[id][i] = (value & 0xF0);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpPriorityG(int i, uint8_t value) {
    // Write to one of the global MP_PRIORITY registers
    mpPriorityG[i - 0x20] = (value & 0xF0);
    checkInterrupt(ARM11);
}

void Interrupts::writeMpTarget(int i, uint8_t value) {
    // Write to one of the MP_TARGET registers if it's writable
    if (i >= 0x20) {
        mpTarget[i] = (value & 0xF);
        sampleLevel(i);
        checkInterrupt(ARM11);
    }
}

void Interrupts::writeMpSoftIrq(CpuId id, uint32_t mask, uint32_t value) {
    // Verify the software interrupt type
    uint16_t type = (value & mask & 0x1FF);
    if (type >= 0x10) {
        LOG_CRIT("ARM11 core %d triggered software interrupt with unhandled type: 0x%X\n", id, type);
        return;
    }

    // Get a target mask of cores to send the interrupt to
    uint8_t cores;
    switch (((value & mask) >> 24) & 0x3) {
        case 0: cores = ((value & mask) >> 16) & 0xF; break;
        case 1: cores = ~BIT(id) & 0xF; break; // Other CPUs
        case 2: cores = BIT(id); break; // Local CPU

    default:
        LOG_CRIT("ARM11 core %d triggered software interrupt with unhandled target mode\n", id);
        return;
    }

    // Preserve software requests and their sources even while delivery is disabled.
    for (int i = 0; cores >> i; i++) {
        if (!(cores & BIT(i))) continue;
        mpIp[i][type >> 5] |= BIT(type & 0x1F);
        sources[i][type] |= BIT(id);
    }
    checkInterrupt(ARM11);
}

void Interrupts::writeIrqIe(uint32_t mask, uint32_t value) {
    // Write to the IRQ_IE register and check if an interrupt should occur
    mask &= 0x3FFFFFFF;
    irqIe = (irqIe & ~mask) | (value & mask);
    checkInterrupt(ARM9);
}

void Interrupts::writeIrqIf(uint32_t mask, uint32_t value) {
    // Clear bits in the IRQ_IF register
    irqIf &= ~(value & mask);
}
