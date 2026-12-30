/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "../defines.h"

class Core;

// Register state and an explicit, script-supplied post-conversion video source.
// This does not execute an ARM7 or emulate a GBA/DS, its scaler, or its LCD clock.
class Legacy {
public:
    explicit Legacy(Core& core): core(core) {}
    bool readRegister(CpuId cpu, uint32_t address, uint32_t& value);
    bool writeRegister(CpuId cpu, uint32_t address, uint32_t mask, uint32_t value);
    static bool fifoAddress(uint32_t address) { return (address & 0xFFFFE000) == 0x10310000; }
    uint32_t readFifo(uint32_t address, unsigned width);
    void queueFrame(unsigned screen, const uint8_t* bytes, size_t size);
    void clearFrames();
    bool dsRunning() const { return mode == 1 && (boot & 0x8000); }
    void update(unsigned screen);
    void ackRequest(unsigned peripheral);

private:
    Core& core;
    uint32_t mode = 0, boot = 0, sleep = 0;
    uint32_t bootcode[8] = {};
    uint32_t saveType = 0, saveCnt = 0;
    uint32_t saveTiming[4] = {0x7FD000, 0x7FD000, 0xE0, 0x51000};
    uint32_t hid = 0, gpio = 0;
    struct Capture {
        uint32_t regs[0x100] = {};
        std::vector<uint8_t> frame;
        size_t cursor = 0, blockEnd = 0, blockBytes = 0;
        bool request = false;
        Capture() { regs[0xF0 / 4] = 0xF; }
    } captures[2];
    uint32_t* state(CpuId cpu, uint32_t address, uint32_t& mask);
    static uint32_t captureMask(uint32_t offset);
    void updateSignals(unsigned screen);
    void clearFrame(unsigned screen);
};
