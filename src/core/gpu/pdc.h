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

#pragma once

#include <atomic>
#include <cstdint>
#include <queue>
#include <mutex>
#include <vector>
#include <memory>

class Core;

class Pdc {
public:
    Pdc(Core &core): core(core) {}
    ~Pdc() = default;
    void reset();

    uint32_t *getFrame();
    std::vector<uint32_t> latestFrame();
    void drawFrame();
    void endVblank(int i);

    uint32_t readLcdSignal() { return lcdSignal; }
    uint32_t readLcdReset() { return lcdReset; }
    uint32_t readLcdFill(int i) { return lcdFill[i]; }
    uint32_t readLcdBrightness(int i) { return lcdBrightness[i]; }
    uint32_t readLcdPwm(int i) { return lcdPwm[i]; }
    void writeLcdSignal(uint32_t mask, uint32_t value);
    void writeLcdReset(uint32_t mask, uint32_t value);
    void writeLcdFill(int i, uint32_t mask, uint32_t value);
    void writeLcdBrightness(int i, uint32_t mask, uint32_t value);
    void writeLcdPwm(int i, uint32_t mask, uint32_t value);

    uint32_t readFramebufLt0(int i) { return pdcFramebufLt0[i]; }
    uint32_t readFramebufLt1(int i) { return pdcFramebufLt1[i]; }
    uint32_t readFramebufFormat(int i) { return pdcFramebufFormat[i]; }
    uint32_t readInterruptType(int i) { return pdcInterruptType[i]; }
    uint32_t readFramebufSelAck(int i) { return pdcFramebufSelAck[i]; }
    bool irqAsserted(int i) const { return (pdcInterruptType[i] & 1) && ((pdcFramebufSelAck[i] >> 16) & ~(pdcInterruptType[i] >> 8) & 7); }
    uint32_t readFramebufStep(int i) { return pdcFramebufStep[i]; }
    uint32_t readTiming(int i, int reg) { return pdcTiming[i][reg]; }
    uint32_t readLutData(int i) { return pdcLut[i][pdcLutIndex[i]++]; }
    uint32_t readFramebufRt(int i, int buffer) { return pdcFramebufRt[i][buffer]; }
    void writeTiming(int i, int reg, uint32_t mask, uint32_t value);
    void writeLutIndex(int i, uint32_t mask, uint32_t value);
    void writeLutData(int i, uint32_t mask, uint32_t value);
    void writeFramebufRt(int i, int buffer, uint32_t mask, uint32_t value);

    void writeFramebufLt0(int i, uint32_t mask, uint32_t value);
    void writeFramebufLt1(int i, uint32_t mask, uint32_t value);
    void writeFramebufFormat(int i, uint32_t mask, uint32_t value);
    void writeInterruptType(int i, uint32_t mask, uint32_t value);
    void writeFramebufSelAck(int i, uint32_t mask, uint32_t value);
    void writeFramebufStep(int i, uint32_t mask, uint32_t value);

private:
    Core &core;

    std::queue<std::shared_ptr<std::vector<uint32_t>>> buffers;
    std::shared_ptr<std::vector<uint32_t>> latest;
    std::atomic<bool> ready{false};
    std::mutex mutex;
    uint32_t screenBases[2] = {};
    uint32_t lcdSignal = 0x10001;
    uint32_t lcdReset = 0;
    uint32_t lcdFill[2] = {};
    uint32_t lcdBrightness[2] = {};
    uint32_t lcdPwm[2] = {};

    uint32_t pdcFramebufLt0[2] = {};
    uint32_t pdcFramebufLt1[2] = {};
    uint32_t pdcFramebufFormat[2] = {};
    uint32_t pdcInterruptType[2] = {};
    uint32_t pdcFramebufSelAck[2] = {};
    uint32_t pdcFramebufStep[2] = {};
    uint32_t pdcTiming[2][0x1A] = {};
    uint32_t pdcLut[2][256] = {};
    uint8_t pdcLutIndex[2] = {};
    uint32_t pdcFramebufRt[2][2] = {};

    void drawScreen(int i, uint32_t *buffer);
};
