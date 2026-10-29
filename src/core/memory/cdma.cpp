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

Cdma::Cdma(Core &core, CdmaId id): core(core), id(id) {
    // Set the CPU for memory accesses
    cpu = (id == XDMA) ? ARM9 : ARM11;
    // CR0 records the boot_manager_ns tie-off. Its security state cannot
    // change until reset, including after a debug instruction or DMAKILL.
    if (readCr0() & BIT(2)) csrs[8] = BIT(9);
    for (auto& channel : flushChannel) channel = -1;
}

void Cdma::reset() {
    // Reset relevant state for a system reboot
    for (int i = 0; i < 8; i++) fifos[i] = {};
    memset(ftrs, 0, sizeof(ftrs));
    memset(csrs, 0, sizeof(csrs));
    memset(cpcs, 0, sizeof(cpcs));
    memset(sars, 0, sizeof(sars));
    memset(dars, 0, sizeof(dars));
    memset(ccrs, 0, sizeof(ccrs));
    memset(lc0s, 0, sizeof(lc0s));
    memset(lc1s, 0, sizeof(lc1s));
    inten = intEventRis = intmis = fsrc = 0;
    dbgstatus = dbginst0 = dbginst1 = 0;
    drqMask = dbgId = 0;
    memset(burstReq, 0, sizeof(burstReq));
    scheduled = false;

    // Restore the constructor's nonzero state
    if (readCr0() & BIT(2)) csrs[8] = BIT(9);
    for (auto& channel : flushChannel) channel = -1;
}

void Cdma::setPeripheralHandler(uint8_t peripheral, std::function<bool(uint8_t)> handler) {
    if (peripheral >= (id == XDMA ? 8 : id == CDMA0 ? 18 : 32)) return;
    peripheralHandlers[peripheral] = std::move(handler);
    peripheralReady(peripheral);
}

void Cdma::peripheralReady(uint8_t peripheral) {
    if (peripheral >= (id == XDMA ? 8 : id == CDMA0 ? 18 : 32)) return;
    deliverPeripheral(peripheral);
    for (unsigned i = 0; i < 8; ++i)
        if (pendingPeripheral[i].valid && !pendingPeripheral[i].sent &&
            pendingPeripheral[i].peripheral == peripheral) return triggerUpdate();
}

bool Cdma::peripheralRequest(uint8_t peripheral, uint8_t type, bool last) {
    if (peripheral >= (id == XDMA ? 8 : id == CDMA0 ? 18 : 32) || type > 2) return false;
    uint32_t bit = BIT(peripheral);
    if (type == 2) {
        int channel = flushChannel[peripheral];
        if (channel == -1 || !flushAccepted[peripheral]) return false;
        flushChannel[peripheral] = -1;
        flushAccepted[peripheral] = false;
        if (channel >= 0) {
            auto& pending = pendingPeripheral[channel];
            if (pending.valid && pending.sent && pending.type == 2 && pending.peripheral == peripheral) {
                csrs[channel] = (csrs[channel] & ~0xC1FF) | pending.resume;
                pending.valid = false;
            }
        }
        triggerUpdate();
        return true;
    }
    // Discard old level updates until the peripheral acknowledges its flush.
    // A fresh status must follow that acknowledgement, never precede it.
    if (flushChannel[peripheral] != -1) return true;
    requestMask |= bit;
    requestBurstMask = (requestBurstMask & ~bit) | (type == 1 ? bit : 0);
    requestLastMask = (requestLastMask & ~bit) | (last ? bit : 0);
    if (requestRouted(peripheral)) {
        for (unsigned i = 0; i < 8; ++i)
            if ((csrs[i] & 0x1FF) == ((peripheral << 4) | 7)) { triggerUpdate(); break; }
    }
    return true;
}

void Cdma::notifyPeripheral(int channel, uint8_t peripheral, uint8_t type) {
    auto& pending = pendingPeripheral[channel];
    pending.valid = true; pending.sent = false;
    pending.peripheral = peripheral; pending.type = type;
    pending.resume = debugInstruction ? 0 : 1;
    queuePeripheral(channel);
}

void Cdma::queuePeripheral(int channel) {
    auto& pending = pendingPeripheral[channel];
    if (!pending.valid || pending.sent) return;
    unsigned peripheral = pending.peripheral;
    if (pending.type == 2 && flushChannel[peripheral] == -1) {
        flushChannel[peripheral] = channel;
        flushAccepted[peripheral] = false;
        requestMask &= ~BIT(peripheral);
        requestBurstMask &= ~BIT(peripheral);
        requestLastMask &= ~BIT(peripheral);
    }
    if (peripheralMessages[peripheral].valid ||
        (pending.type == 2 && flushChannel[peripheral] != channel)) {
        csrs[channel] = (csrs[channel] & ~0xC1FF) | 6; // Queue busy.
        return;
    }
    if (pending.type == 2) {
        pending.sent = true;
        csrs[channel] = (csrs[channel] & ~0xC1FF) | 5; // At barrier until flush acknowledgement.
    } else {
        pending.valid = false;
        csrs[channel] = (csrs[channel] & ~0xC1FF) | pending.resume;
    }
    auto& message = peripheralMessages[peripheral];
    message.type = pending.type; message.valid = true;
    deliverPeripheral(peripheral);
}

void Cdma::deliverPeripheral(uint8_t peripheral) {
    auto& message = peripheralMessages[peripheral];
    if (!message.valid || deliveringPeripheral[peripheral]) return;
    struct DeliveryScope {
        bool& flag;
        DeliveryScope(bool& flag): flag(flag) { flag = true; }
        ~DeliveryScope() { flag = false; }
    } scope(deliveringPeripheral[peripheral]);
    uint8_t type = message.type;
    auto handler = peripheralHandlers[peripheral]; // Keep a receiver alive if it replaces itself.
    bool accepted = !handler || handler(type);
    if (accepted) {
        message.valid = false;
        if (type == 2) flushAccepted[peripheral] = true;
        if (!handler) {
            if (type == 2) peripheralRequest(peripheral,2);
            else if (id != XDMA) core.legacy.ackRequest(peripheral);
            // The built-in bridge is always ready and re-reports its actual
            // FIFO level. Flush never clears the producer-owned physical DRQ.
            if (flushChannel[peripheral] == -1 && (drqMask & BIT(peripheral)))
                peripheralRequest(peripheral,(burstMask & BIT(peripheral)) ? 1 : 0,lastMask & BIT(peripheral));
        }
        for (unsigned i = 0; i < 8; ++i)
            if (pendingPeripheral[i].valid && !pendingPeripheral[i].sent &&
                pendingPeripheral[i].peripheral == peripheral) { triggerUpdate(); break; }
    }
}

void Cdma::cancelPeripheral(int channel) {
    auto& pending = pendingPeripheral[channel];
    for (unsigned p = 0; p < 32; ++p) if (flushChannel[p] == channel) {
        flushChannel[p] = pending.sent ? -2 : -1;
        if (!pending.sent && !peripheralHandlers[p] && (drqMask & BIT(p)))
            peripheralRequest(p,(burstMask & BIT(p)) ? 1 : 0,lastMask & BIT(p));
    }
    pending.valid = false;
    // Already valid output must stay stable until the receiver accepts it,
    // even when DMAKILL cancels the thread that originally issued it.
}

void Cdma::setDrq(uint8_t type, bool burst, bool last) {
    if (type >= 32) return;
    // Set a DRQ type's active bit
    drqMask |= BIT(type);
    burstMask = (burstMask & ~BIT(type)) | (burst ? BIT(type) : 0);
    lastMask = (lastMask & ~BIT(type)) | (last ? BIT(type) : 0);
    peripheralRequest(type,burst ? 1 : 0,last);

    // Keep physical producer state even when this engine is deselected.
    // Changing CFG11_CDMA_PERIPHERALS can route an already-high request here.
    if (!requestRouted(type)) return;
    // Update if a channel should be unhalted
    for (int i = 0; i < 8; i++)
        if ((csrs[i] & 0x1FF) == ((type << 4) | 0x7))
            return triggerUpdate();
}

void Cdma::clearDrq(uint8_t type) {
    if (type >= 32) return;
    // Clear a DRQ type's active bit
    drqMask &= ~BIT(type);
    burstMask &= ~BIT(type);
    lastMask &= ~BIT(type);
    requestMask &= ~BIT(type);
    requestBurstMask &= ~BIT(type);
    requestLastMask &= ~BIT(type);
}

bool Cdma::requestRouted(unsigned peripheral) const {
    if (id == XDMA) return true;
    if (id == CDMA1 && !core.n3dsMode) return false;
    if (peripheral >= 18) return id == CDMA1; // New3DS-only peripheral inputs.
    bool useNew = core.memory.readCfg11CdmaPeripherals() & BIT(peripheral);
    return id == (useNew ? CDMA1 : CDMA0);
}

void Cdma::updateDrqRouting() {
    for (unsigned p = 0; p < 32; ++p) deliverPeripheral(p);
    for (unsigned i = 0; i < 8; ++i) {
        unsigned peripheral = (csrs[i] >> 4) & 31;
        if ((csrs[i] & 15) == 7 && (requestMask & BIT(peripheral)) && requestRouted(peripheral))
            return triggerUpdate();
    }
}

void Cdma::triggerUpdate() {
    // Schedule a CDMA update if one hasn't been already
    if (scheduled) return;
    core.schedule(Task(CDMA0_UPDATE + id), 1);
    scheduled = true;
}

void Cdma::updateInterrupts() {
    // PL330 irq outputs are held until INTCLR; irq_abort is held while any
    // thread is faulting. CDMA0 wires nine separate event lines, while CDMA1
    // ORs all 32 event outputs onto one GIC input.
    if (id == XDMA) return; // ARM9 INTC still uses latched requests.
    if (id == CDMA0) {
        for (unsigned event = 0; event < 9; ++event)
            core.interrupts.setInputLevel(0x30 + event, intmis & BIT(event));
    }
    else core.interrupts.setInputLevel(0x3A, intmis != 0);
    core.interrupts.setInputLevel(id == CDMA0 ? 0x39 : 0x3B, fsrc != 0);
}

void Cdma::update() {
    // Completion messages occupy a bounded control slot. An independent
    // channel can continue while another waits for its receiver or flush reply.
    for (unsigned p = 0; p < 32; ++p) deliverPeripheral(p);
    for (unsigned i = 0; i < 8; ++i)
        if (!dbgstatus || dbgId != i) queuePeripheral(i);
    // Unhalt any channels that were waiting for an active DRQ
    for (int i = 0; i < 8; i++)
        if ((csrs[i] & 0xF) == 0x7 && (requestMask & BIT((csrs[i] >> 4) & 0x1F)) &&
                requestRouted((csrs[i] >> 4) & 0x1F)) {
            unsigned periph = (csrs[i] >> 4) & 0x1F;
            if ((csrs[i] & BIT(14)) && !(requestBurstMask & BIT(periph))) continue;
            // Only WFP periph samples the peripheral's type and last flags.
            // WFP single/burst force the type and clear request_last (PL330 2.6).
            bool peripheral = csrs[i] & BIT(15);
            burstReq[i] = peripheral ? bool(requestBurstMask & BIT(periph)) : bool(csrs[i] & BIT(14));
            lastReq[i] = peripheral && (requestLastMask & BIT(periph));
            csrs[i] = (csrs[i] & ~0xC1FF) | 0x1; // Executing
        }

    // Run any channels that are now executing
    scheduled = false;
    for (int i = 0; i < 9; i++)
        if ((csrs[i] & 0xF) == 0x1) runOpcodes(i);
}

void Cdma::runOpcodes(int i) {
    // Run a CDMA thread until it's no longer in executing state
    unsigned budget = 1024;
    while ((csrs[i] & 0xF) == 0x1) {
        // A forever loop without waits must not monopolize the host scheduler.
        if (!budget--) { triggerUpdate(); return; }
        // Only run one opcode if debugging
        debugInstruction = dbgstatus && dbgId == i;
        if (debugInstruction) {
            dbgstatus &= ~BIT(0); // Debug idle
            csrs[i] &= ~0xC1FF; // Stopped
        }

        // Preserve the instruction address for precise abort reporting.
        instructionPc = cpcs[i];
        // Decode and execute a CDMA opcode
        switch (uint8_t op = core.memory.read<uint8_t>(cpu, cpcs[i]++)) {
            case 0x00: dmaEnd(i); break; // DMAEND
            case 0x01: dmaEnd(i); break; // DMAKILL: synchronous bus has no in-flight transactions
            case 0x04: dmaLd(i); break; // DMALD
            case 0x05: dmaLds(i); break; // DMALDS
            case 0x07: dmaLdb(i); break; // DMALDB
            case 0x08: dmaSt(i); break; // DMAST
            case 0x09: dmaSts(i); break; // DMASTS
            case 0x0B: dmaStb(i); break; // DMASTB
            case 0x0C: dmaSt(i, true, true); break; // DMASTZ
            case 0x12: dmaBarrier(i); break; // DMARMB
            case 0x13: dmaBarrier(i); break; // DMAWMB
            case 0x18: break; // DMANOP
            case 0x20: dmaLp0(i); break; // DMALP lpc0,len
            case 0x22: dmaLp1(i); break; // DMALP lpc1,len
            case 0x25: dmaLdps(i); break; // DMALDPS periph
            case 0x27: dmaLdpb(i); break; // DMALDPB periph
            case 0x29: dmaStps(i); break; // DMASTPS periph
            case 0x2B: dmaStpb(i); break; // DMASTPB periph
            case 0x30: dmaWfp(i, 0); break; // DMAWFP periph,single
            case 0x31: dmaWfp(i, BIT(15)); break; // DMAWFP periph,periph
            case 0x32: dmaWfp(i, BIT(14)); break; // DMAWFP periph,burst
            case 0x34: dmaSev(i); break; // DMASEV event
            case 0x35: dmaFlushp(i); break; // DMAFLUSHP
            case 0x36: dmaWfe(i); break; // DMAWFE event[,invalid]
            case 0x28: case 0x2C: case 0x2D: case 0x2F: // Forever loop forms
            case 0x38: case 0x39: case 0x3B: // DMALPEND[S/B] lpc0
            case 0x3C: case 0x3D: case 0x3F: // DMALPEND[S/B] lpc1
                dmaLpend(i, op); break;
            case 0x54: dmaAddhS(i); break; // DMAADDH SAR,imm16
            case 0x56: dmaAddhD(i); break; // DMAADDH DAR,imm16
            case 0xA0: dmaGo(i, false); break; // DMAGO chan,imm32
            case 0xA2: dmaGo(i, true); break; // DMAGO chan,imm32,ns
            case 0xBC: dmaMov(i); break; // DMAMOV reg,imm32

        default:
            // Catch unknown CDMA opcodes
            if (id == XDMA)
                LOG_CRIT("Unknown XDMA channel %d opcode: 0x%X\n", i, op);
            else
                LOG_CRIT("Unknown CDMA%d channel %d opcode: 0x%X\n", id, i, op);
            return fault(i, 0); // Undefined instruction
        }
    }
}

void Cdma::fault(int i, int type) {
    if (i < 8) cancelPeripheral(i);
    // Put a channel in faulting mode and set the type
    csrs[i] = (csrs[i] & ~0xC1FF) | 0xF;
    ftrs[i] = BIT(type) | (debugInstruction ? BIT(30) : 0);
    fsrc |= BIT(i);
    // Instruction/operand/security and instruction-fetch aborts are precise.
    // FIFO and data-bus faults are architecturally imprecise.
    if (type <= 7 || type == 16) cpcs[i] = instructionPc;

    if (id == XDMA) core.interrupts.sendInterrupt(ARM9, 29);
    else updateInterrupts();
}

void Cdma::dmaBarrier(int i) {
    if (i == 8) return fault(i, 0); // Channel-exclusive
    // Loads/stores finish synchronously, so all earlier transactions on this
    // channel are already complete. No bus queue or instruction cache is modelled.
}

void Cdma::dmaFlushp(int i) {
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    unsigned periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    notifyPeripheral(i,periph,2);
}

void Cdma::dmaEnd(int i) { // DMAEND
    // Stop a thread and reset it
    if (i < 8) { cancelPeripheral(i); clearFifo(i); burstReq[i] = lastReq[i] = false; }
    csrs[i] &= ~0xC1FF; // Stopped
    ftrs[i] = 0;
    fsrc &= ~BIT(i);
    updateInterrupts();

    // Log the end of a channel's execution
    if (i == 8) return;
    if (id == XDMA)
        LOG_INFO("Stopping XDMA channel %d execution\n", i);
    else
        LOG_INFO("Stopping CDMA%d channel %d execution\n", id, i);
}

void Cdma::clearFifo(int i) {
    fifos[i] = {};
    swapCount[i] = 0;
}

void Cdma::pushByte(int i, uint8_t value) {
    unsigned width = 1U << ((ccrs[i] >> 28) & 7);
    if (width == 1) { fifos[i].push(value); return; }
    // Group by the natural data width, independently of bus beat size and
    // instruction boundaries. Do not expose a partly loaded group to DMAST.
    swapBytes[i][swapCount[i]++] = value;
    if (swapCount[i] != width) return;
    while (swapCount[i]) fifos[i].push(swapBytes[i][--swapCount[i]]);
}

template <typename T> T Cdma::readData(int i, uint32_t address, uint32_t control) {
    return core.dmaRead<T>(id == XDMA ? "XDMA" : id == CDMA0 ? "CDMA0" : "CDMA1", i, cpu, address,
        (control >> 8) & 7, (control >> 11) & 7); // ARCACHE[3] is tied low.
}

template <typename T> void Cdma::writeData(int i, uint32_t address, T value, uint32_t control) {
    // CCR[27:25] maps to AWCACHE[3,1,0]; AWCACHE[2] is tied low.
    unsigned cache = ((control >> 25) & 3) | ((control >> 24) & 8);
    core.dmaWrite<T>(id == XDMA ? "XDMA" : id == CDMA0 ? "CDMA0" : "CDMA1", i, cpu, address, value,
        (control >> 22) & 7, cache);
}

void Cdma::dmaLd(int i, bool burst) { // DMALD
    // Get the configured load size and length
    if (i == 8) return fault(i, 0); // Channel-exclusive
    const uint32_t control = ccrs[i];
    uint8_t size = 1 << ((control >> 1) & 0x7);
    uint8_t len = burst ? (((control >> 4) & 0xF) + 1) : 1;

    // Load values depending on size and increment the address if enabled
    // Protection/cache attributes are carried in the bus trace; address-specific
    // AXI security and cache behavior still require a bus/slave model.
    switch (size) {
    case 1: // 8-bit
        for (int j = 0; j < len; j++) {
            pushByte(i, readData<uint8_t>(i, sars[i], control));
            if (control & BIT(0)) sars[i]++;
        }
        return;

    case 2: // 16-bit
        for (int j = 0; j < len; j++) {
            uint16_t value = readData<uint16_t>(i, sars[i], control);
            for (int k = 0; k < 16; k += 8)
                pushByte(i, value >> k);
            if (control & BIT(0)) sars[i] += 2;
        }
        return;

    case 4: // 32-bit
        for (int j = 0; j < len; j++) {
            uint32_t value = readData<uint32_t>(i, sars[i], control);
            for (int k = 0; k < 32; k += 8)
                pushByte(i, value >> k);
            if (control & BIT(0)) sars[i] += 4;
        }
        return;

    case 8: // 64-bit
    case 16: // 128-bit, split into accesses supported by the memory bus API
        for (int j = 0; j < len; j++) {
            for (unsigned offset = 0; offset < size; offset += 4) {
                uint32_t value = readData<uint32_t>(i, sars[i] + offset, control);
                for (int k = 0; k < 32; k += 8) pushByte(i, value >> k);
            }
            if (control & BIT(0)) sars[i] += size;
        }
        return;

    default:
        if (id == XDMA)
            LOG_CRIT("XDMA channel %d loading with invalid size: %d\n", i, size);
        else
            LOG_CRIT("CDMA%d channel %d loading with invalid size: %d\n", id, i, size);
        return fault(i, 1);
    }
}

void Cdma::dmaLds(int i) { // DMALDS
    // Perform a single load if requested
    if (i == 8) return fault(i, 0); // Channel-exclusive
    if (!burstReq[i]) dmaLd(i, false);
}

void Cdma::dmaLdb(int i) { // DMALDB
    // Perform a burst load if requested
    if (i == 8) return fault(i, 0); // Channel-exclusive
    if (burstReq[i]) dmaLd(i);
}

void Cdma::dmaSt(int i, bool burst, bool zero) { // DMAST / DMASTZ
    // Get the configured store size and length
    if (i == 8) return fault(i, 0); // Channel-exclusive
    const uint32_t control = ccrs[i];
    uint8_t size = 1 << ((control >> 15) & 0x7);
    uint8_t len = burst ? (((control >> 18) & 0xF) + 1) : 1;

    if (size > 16) return fault(i, 1); // Reserved burst-size encoding.
    if (!zero && fifos[i].size() < unsigned(size) * len) return fault(i, 13);
    // DMASTZ neither waits for nor consumes FIFO data (including partial swap groups).
    auto nextByte = [&]() -> uint8_t {
        if (zero) return 0;
        uint8_t value = fifos[i].front();
        fifos[i].pop();
        return value;
    };

    // Store values depending on size and increment the address if enabled
    // Protection/cache attributes accompany each write in the bus trace.
    switch (size) {
    case 1: // 8-bit
        for (int j = 0; j < len; j++) {
            writeData<uint8_t>(i, dars[i], nextByte(), control);
            if (control & BIT(14)) dars[i]++;
        }
        return;

    case 2: // 16-bit
        for (int j = 0; j < len; j++) {
            uint16_t value = 0;
            for (int k = 0; k < 16; k += 8) {
                value |= uint32_t(nextByte()) << k;
            }
            writeData<uint16_t>(i, dars[i], value, control);
            if (control & BIT(14)) dars[i] += 2;
        }
        return;

    case 4: // 32-bit
        for (int j = 0; j < len; j++) {
            uint32_t value = 0;
            for (int k = 0; k < 32; k += 8) {
                value |= uint32_t(nextByte()) << k;
            }
            writeData<uint32_t>(i, dars[i], value, control);
            if (control & BIT(14)) dars[i] += 4;
        }
        return;

    case 8: // 64-bit
    case 16: // 128-bit
        for (int j = 0; j < len; j++) {
            for (unsigned offset = 0; offset < size; offset += 4) {
                uint32_t value = 0;
                for (int k = 0; k < 32; k += 8) {
                    value |= uint32_t(nextByte()) << k;
                }
                writeData<uint32_t>(i, dars[i] + offset, value, control);
            }
            if (control & BIT(14)) dars[i] += size;
        }
        return;

    default:
        if (id == XDMA)
            LOG_CRIT("XDMA channel %d storing with invalid size: %d\n", i, size);
        else
            LOG_CRIT("CDMA%d channel %d storing with invalid size: %d\n", id, i, size);
        return;
    }
}

void Cdma::dmaSts(int i) { // DMASTS
    // Perform a single store if requested
    if (i == 8) return fault(i, 0); // Channel-exclusive
    if (!burstReq[i]) dmaSt(i, false);
}

void Cdma::dmaStb(int i) { // DMASTB
    // Perform a burst store if requested
    if (i == 8) return fault(i, 0); // Channel-exclusive
    if (burstReq[i]) dmaSt(i);
}

void Cdma::dmaLp0(int i) { // DMALP lpc0,len
    // Set a channel's loop count 0 register
    if (i == 8) return fault(i, 0); // Channel-exclusive
    lc0s[i] = core.memory.read<uint8_t>(cpu, cpcs[i]++);
}

void Cdma::dmaLp1(int i) { // DMALP lpc1,len
    // Set a channel's loop count 1 register
    if (i == 8) return fault(i, 0); // Channel-exclusive
    lc1s[i] = core.memory.read<uint8_t>(cpu, cpcs[i]++);
}

void Cdma::dmaLdps(int i) { // DMALDPS periph
    // Perform a single load and acknowledge the peripheral if requested.
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    uint8_t periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    if (!burstReq[i]) {
        dmaLd(i, false);
        if ((csrs[i] & 15) != 15) notifyPeripheral(i,periph,0);
    }
}

void Cdma::dmaLdpb(int i) { // DMALDPB periph
    // Perform a burst load and acknowledge the peripheral if requested.
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    uint8_t periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    if (burstReq[i]) {
        dmaLd(i);
        if ((csrs[i] & 15) != 15) notifyPeripheral(i,periph,1);
    }
}

void Cdma::dmaStps(int i) { // DMASTPS periph
    // Notify only after the matching single store finishes successfully.
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    uint8_t periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    if (!burstReq[i]) {
        dmaSt(i, false);
        if ((csrs[i] & 15) != 15) notifyPeripheral(i,periph,0);
    }
}

void Cdma::dmaStpb(int i) { // DMASTPB periph
    // Notify only after the matching burst store finishes successfully.
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    uint8_t periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    if (burstReq[i]) {
        dmaSt(i);
        if ((csrs[i] & 15) != 15) notifyPeripheral(i,periph,1);
    }
}

void Cdma::dmaWfp(int i, uint16_t burst) { // DMAWFP periph,type
    // Put a channel in peripheral wait mode and set its burst state
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    uint8_t periph = operand >> 3;
    if ((operand & 7) || (id == XDMA && periph >= 8) || (id == CDMA0 && periph >= 18))
        return fault(i, 1);
    csrs[i] = (csrs[i] & ~0xC1FF) | burst | (periph << 4) | 0x7;

    // Update right away if the DRQ is already active
    if ((requestMask & BIT(periph)) && requestRouted(periph))
        triggerUpdate();

    // Log unimplemented peripheral DRQs
    if (id == XDMA) {
        if (periph >= 0x4) return;
        LOG_CRIT("XDMA channel %d waiting for unimplemented DRQ type: 0x%X\n", i, periph);
    }
    else {
        if (periph == 0x4 || (periph >= 0x6 && periph <= 0xE) ||
            (id == CDMA1 && periph >= 0x12 && periph <= 0x16)) return;
        LOG_CRIT("CDMA%d channel %d waiting for unimplemented DRQ type: 0x%X\n", id, i, periph);
    }
}

void Cdma::dmaSev(int i) { // DMASEV event
    // Send an event and check if it's in interrupt mode
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    unsigned event = operand >> 3;
    if ((operand & 7) || (id == XDMA && event >= 12) || (id == CDMA0 && event >= 16)) return fault(i, 1);
    intEventRis |= BIT(event);
    if (~inten & BIT(event)) return wakeEvent(event);

    // Keep the interrupt asserted until software clears the DMA source.
    intmis |= BIT(event);
    if (id == XDMA && event < 5)
        core.interrupts.sendInterrupt(ARM9, 28);
    else updateInterrupts();
}

void Cdma::wakeEvent(unsigned event) {
    if (!(intEventRis & ~inten & BIT(event))) return;
    bool consumed = false;
    // Broadcast to all threads already waiting, then consume once. A later WFE
    // must wait for a new event rather than seeing the same notification twice.
    for (int thread = 0; thread < 9; ++thread) {
        if ((csrs[thread] & 0x1FF) != ((event << 4) | 4)) continue;
        csrs[thread] = (csrs[thread] & ~0xC1FF) | 1;
        consumed = true;
    }
    if (consumed) {
        intEventRis &= ~BIT(event);
        triggerUpdate();
    }
}

void Cdma::dmaWfe(int i) {
    uint8_t operand = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    unsigned event = operand >> 3;
    if ((operand & 5) || (id == XDMA && event >= 12) || (id == CDMA0 && event >= 16)) return fault(i, 1);
    // Operand bit 1 requests instruction-cache invalidation. Instruction fetches
    // already read memory directly, so there is no cached code to invalidate.
    csrs[i] = (csrs[i] & ~0xC1FF) | (event << 4) | 4;
    wakeEvent(event);
}

void Cdma::dmaLpend(int i, uint8_t opcode) {
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t jump = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    if ((opcode & 1) && burstReq[i] != bool(opcode & 2)) return;
    bool counted = opcode & BIT(4);
    if (!counted && lastReq[i]) return;
    uint32_t& count = (opcode & BIT(2)) ? lc1s[i] : lc0s[i];
    if (counted && !count) return; // Zero is a NOP, not a decrement to 255.
    if (counted) --count;
    cpcs[i] -= jump + 2;
}

void Cdma::dmaAddhS(int i) { // DMAADDH SAR,imm16
    // Add a positive 16-bit immediate to a channel's source address register
    if (i == 8) return fault(i, 0); // Channel-exclusive
    sars[i] += core.memory.read<uint16_t>(cpu, cpcs[i]);
    cpcs[i] += 2;
}

void Cdma::dmaAddhD(int i) { // DMAADDH DAR,imm16
    // Add a positive 16-bit immediate to a channel's destination address register
    if (i == 8) return fault(i, 0); // Channel-exclusive
    dars[i] += core.memory.read<uint16_t>(cpu, cpcs[i]);
    cpcs[i] += 2;
    clearFifo(i); // A new destination stream discards the previous MFIFO entry.
}

void Cdma::dmaGo(int i, bool nonSecure) { // DMAGO chan,imm32[,ns]
    // Set a channel's program counter and security-state readback
    if (i != 8) return fault(i, 0); // Manager-exclusive
    uint8_t chan = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    if (chan >= (8 >> (id == XDMA))) return fault(i, 1);
    // PL330 2.9.2: a non-secure manager cannot start a secure channel.
    // The rejected GO leaves every target register and queued byte intact.
    if ((csrs[8] & BIT(9)) && !nonSecure) return fault(i, 4);
    // DMAGO is only valid for a stopped channel. Reject before touching the
    // target PC, security state, FIFO, or its existing fault diagnostics.
    if (csrs[chan] & 0xF) return fault(i, 1);
    cpcs[chan] = core.memory.read<uint32_t>(cpu, (cpcs[i] += 4) - 4);
    csrs[chan] = (csrs[chan] & ~(0xC1FF | BIT(21))) | (nonSecure ? BIT(21) : 0) | 0x1; // Executing
    triggerUpdate();

    // Log the start of a channel's execution
    if (id == XDMA)
        LOG_INFO("Starting XDMA channel %d execution at 0x%X\n", chan, cpcs[chan]);
    else
        LOG_INFO("Starting CDMA%d channel %d execution at 0x%X\n", id, chan, cpcs[chan]);
}

void Cdma::dmaMov(int i) { // DMAMOV reg,imm32
    // Set one of a channel's registers
    if (i == 8) return fault(i, 0); // Channel-exclusive
    uint8_t reg = core.memory.read<uint8_t>(cpu, cpcs[i]++);
    if (reg >= 3) return fault(i, 1);
    uint32_t value = core.memory.read<uint32_t>(cpu, (cpcs[i] += 4) - 4);
    // Non-secure channels cannot program secure source or destination accesses.
    // Validate before committing CCR: the faulting MOV has no register effect.
    if (reg == 1 && (csrs[i] & BIT(21)) && (value & (BIT(9) | BIT(23))) != (BIT(9) | BIT(23)))
        return fault(i, 7);
    if (reg == 1 && ((value >> 28) & 7) > 4) return fault(i, 1);
    // PL330 2.11.3: a new destination/byte-lane mapping retires the old
    // MFIFO entry. All prior bus transactions are synchronous in this model.
    uint32_t mappingMask = BIT(0) | BIT(14) | 0x70000000;
    if (!(value & BIT(14))) mappingMask |= 7 << 15;
    if (reg == 2 || (reg == 1 && ((ccrs[i] ^ value) & mappingMask))) clearFifo(i);
    uint32_t *regs[] = { sars, ccrs, dars };
    regs[reg][i] = value;
}

void Cdma::writeInten(uint32_t mask, uint32_t value) {
    // Ensure the new CDMA engine is enabled if accessed
    if (id == CDMA1 && !(core.interrupts.readCfg11MpClkcnt() & 0x70000))
        return;

    // Write to the CDMA INTEN register
    inten = (inten & ~mask) | (value & mask);
}

void Cdma::writeIntclr(uint32_t mask, uint32_t value) {
    // Ensure the new CDMA engine is enabled if accessed
    if (id == CDMA1 && !(core.interrupts.readCfg11MpClkcnt() & 0x70000))
        return;

    // Clear enabled interrupt bits in the CDMA registers
    mask &= inten;
    intEventRis &= ~(value & mask);
    intmis &= ~(value & mask);
    updateInterrupts();
}

void Cdma::writeDbgcmd(uint32_t mask, uint32_t value) {
    // Ensure the new CDMA engine is enabled if accessed
    if (id == CDMA1 && !(core.interrupts.readCfg11MpClkcnt() & 0x70000))
        return;

    // Start executing a DMA channel or manager thread from the DBGINST registers
    // TODO: handle this better (these registers shouldn't be readable)
    dbgId = (dbginst0 & BIT(0)) ? ((dbginst0 >> 8) & 0x7) : 8;
    const uint32_t starts[] = { 0x10200D0A, 0x10206D0A, 0x1000CD0A };
    cpcs[dbgId] = starts[id];
    csrs[dbgId] = (csrs[dbgId] & ~0xC1FF) | 0x1; // Executing
    dbgstatus |= BIT(0); // Debug busy
    triggerUpdate();
}

void Cdma::writeDbginst0(uint32_t mask, uint32_t value) {
    // Ensure the new CDMA engine is enabled if accessed
    if (id == CDMA1 && !(core.interrupts.readCfg11MpClkcnt() & 0x70000))
        return;

    // Write to one of the CDMA DBGINST0 registers
    mask &= 0xFFFF0701;
    dbginst0 = (dbginst0 & ~mask) | (value & mask);
}

void Cdma::writeDbginst1(uint32_t mask, uint32_t value) {
    // Ensure the new CDMA engine is enabled if accessed
    if (id == CDMA1 && !(core.interrupts.readCfg11MpClkcnt() & 0x70000))
        return;

    // Write to one of the CDMA DBGINST1 registers
    dbginst1 = (dbginst1 & ~mask) | (value & mask);
}
