/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../core.h"

uint32_t Legacy::captureMask(uint32_t offset) {
    switch (offset) {
    case 0: return 0x19F37;
    case 4: return 0x1FF01FF;
    case 8: return 0x1F80007;
    case 0xC: return 7;
    case 0x10: return UINT32_MAX; // FIFO flush strobe (libn3ds).
    case 0x20: return 0xFF;
    case 0xF0: return 0xF;
    case 0x100: case 0x108: case 0x110: case 0x118: return 0xCCCC;
    case 0x200: case 0x300: return 7;
    case 0x204: case 0x304: return 0xFF;
    }
    if ((offset >= 0x240 && offset < 0x300) || (offset >= 0x340 && offset < 0x400)) return 0xFFF0;
    return 0;
}

uint32_t* Legacy::state(CpuId cpu, uint32_t address, uint32_t& mask) {
    if (cpu == ARM9) {
        if (address == 0x10018000) { mask = 3; return &mode; }
        if (address >= 0x10018080 && address < 0x100180A0) {
            mask = UINT32_MAX; return &bootcode[(address - 0x10018080) / 4];
        }
        if (address == 0x10018100) { mask = 0xF; return &saveType; }
        if (address == 0x10018104) { mask = 1; return &saveCnt; }
        if (address >= 0x10018120 && address <= 0x1001812C) {
            mask = address < 0x10018128 ? 0xFFFFFF : 0xFFFFF;
            return &saveTiming[(address - 0x10018120) / 4];
        }
    } else {
        if (address == 0x10141100) { mask = 0x8003; return &boot; }
        if (address == 0x10141104) { mask = 0x8000; return &sleep; }
        if (address == 0x10141110) { mask = 0x0FFF0FFF; return &hid; }
        if (address == 0x10141114) { mask = 0x03870287; return &gpio; }
    }
    // Capture control registers are visible on both buses (3dbrew IO table).
    if ((address & 0xFFFFE000) == 0x10110000 && (address & 0xFFF) < 0x400) {
        if ((mask = captureMask(address & 0xFFF)))
            return &captures[(address >> 12) & 1].regs[(address & 0xFFF) / 4];
    }
    return nullptr;
}

bool Legacy::readRegister(CpuId cpu, uint32_t address, uint32_t& value) {
    uint32_t mask;
    uint32_t* reg = state(cpu, address, mask);
    if (!reg) return false;
    value = address == 0x10141100 ? ((boot & 0x8000) | mode) : *reg;
    return true;
}

bool Legacy::writeRegister(CpuId cpu, uint32_t address, uint32_t mask, uint32_t value) {
    uint32_t allowed;
    uint32_t* reg = state(cpu, address, allowed);
    if (!reg) return false;
    uint32_t old = *reg;
    if ((address & 0xFFFFE000) == 0x10110000) {
        unsigned screen = (address >> 12) & 1, offset = address & 0xFFF;
        if (offset == 8) *reg &= ~(mask & value & 7); // W1C; line number is read-only.
        else if (offset == 0x10) clearFrame(screen);
        else {
            mask &= allowed;
            *reg = (old & ~mask) | (value & mask);
            if (offset == 0 && (old & 1) && !(*reg & 1)) clearFrame(screen);
        }
        updateSignals(screen);
        if ((captures[screen].regs[0] & 1) && !captures[screen].request) update(screen);
        return true;
    }
    if (address == 0x10141100) allowed = 0x8000; // Mode bits mirror ARM7_CNT.
    mask &= allowed;
    *reg = (old & ~mask) | (value & mask);
    if (address == 0x10018000 && mode == 3) mode = 0;
    if (!mode) boot = 0;
    for (unsigned i = 0; i < 2; ++i) {
        updateSignals(i);
        if (!captures[i].request) update(i);
    }
    return true;
}

void Legacy::queueFrame(unsigned screen, const uint8_t* bytes, size_t size) {
    if (screen >= 2) throw std::runtime_error("Capture screen must be 0 (bottom) or 1 (top)");
    Capture& c = captures[screen];
    unsigned width = (c.regs[1] & 0x1FF) + 1, height = ((c.regs[1] >> 16) & 0x1FF) + 1;
    unsigned format = (c.regs[0] >> 8) & 3;
    unsigned bpp = format == 0 ? 4 : format == 1 ? 3 : 2;
    if (height % 8 || size != size_t(width) * height * bpp)
        throw std::runtime_error("Capture frame must match SIZE/format and contain complete 8-line blocks");
    if (!c.frame.empty()) throw std::runtime_error("Capture frame is still pending");
    // Bytes are already in capture output order: no invented scaling/rotation.
    c.frame.assign(bytes, bytes + size);
    c.blockBytes = size_t(width) * 8 * bpp;
    c.cursor = c.blockEnd = 0;
    update(screen);
}

void Legacy::updateSignals(unsigned screen) {
    Capture& c = captures[screen];
    bool active = mode && (boot & 0x8000) && (c.regs[0] & 1);
    core.interrupts.setInputLevel(0x4C + screen, active && (c.regs[2] & c.regs[3] & 7));
    for (unsigned engine = CDMA0; engine <= CDMA1; ++engine) {
        if (active && c.request && c.cursor < c.blockEnd && (c.regs[0] & BIT(15)))
            core.cdmas[engine].setDrq(13 + screen, true, c.blockEnd == c.frame.size());
        else core.cdmas[engine].clearDrq(13 + screen);
    }
}

void Legacy::update(unsigned screen) {
    Capture& c = captures[screen];
    if (!c.request && !c.frame.empty() && c.cursor == c.blockEnd && c.cursor < c.frame.size() &&
            mode && (boot & 0x8000) && (c.regs[0] & 1) && (c.regs[0xF0 / 4] & 15)) {
        unsigned block = c.cursor / c.blockBytes;
        c.blockEnd = c.cursor + c.blockBytes;
        c.request = true;
        c.regs[2] = (c.regs[2] & 7) | (block ? 2 : 1) | ((block * 8) << 16);
    }
    updateSignals(screen);
}

uint32_t Legacy::readFifo(uint32_t address, unsigned width) {
    unsigned screen = (address >> 12) & 1;
    Capture& c = captures[screen];
    uint32_t value = 0;
    for (unsigned i = 0; i < width && c.request && c.cursor < c.blockEnd; ++i)
        value |= uint32_t(c.frame[c.cursor++]) << (8 * i);
    if (c.request && c.cursor == c.frame.size()) c.regs[2] |= 4;
    updateSignals(screen);
    return value;
}

void Legacy::ackRequest(unsigned peripheral) {
    if (peripheral < 13 || peripheral > 14) return;
    unsigned screen = peripheral - 13;
    Capture& c = captures[screen];
    // The peripheral acknowledgement retires an eight-line request. Partial
    // drains keep the current block; a wrong transfer length cannot skip data.
    if (!c.request || c.cursor != c.blockEnd) return;
    c.request = false;
    if (c.cursor == c.frame.size()) c.frame.clear();
    updateSignals(screen);
    core.schedule(Task(LEGACY0_UPDATE + screen), 1);
}

void Legacy::clearFrame(unsigned screen) {
    Capture& c = captures[screen];
    core.cancel(Task(LEGACY0_UPDATE + screen));
    c.frame.clear(); c.cursor = c.blockEnd = 0; c.request = false;
    updateSignals(screen);
}

void Legacy::clearFrames() {
    clearFrame(0); clearFrame(1);
}
