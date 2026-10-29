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

#include <cstdint>
#include <vector>

class Core;

class Interrupts {
public:
    uint8_t cfg11MpBootcnt[2] = {};

    Interrupts(Core &core): core(core) {}
    void reset();

    void sendInterrupt(CpuId id, int type);
    void setInputLevel(unsigned type, bool high);
    void checkInterrupt(CpuId id) { sendInterrupt(id, -1); }
    void interrupt(CpuId id);
    void halt(CpuId id, uint8_t type = 0);

    uint16_t readCfg11Socinfo();
    uint32_t readCfg11MpClkcnt() { return cfg11MpClkcnt; }
    uint8_t readCfg11MpBootcnt(int i);
    uint32_t readMpScuControl() const { return mpScuControl; }
    uint32_t readMpScuConfig();
    uint32_t readMpIle(CpuId id) { return mpIle[id]; }
    uint32_t readMpPrioMask(CpuId id) { return mpPrioMask[id]; }
    uint32_t readMpBinary(CpuId id) { return mpBinary[id]; }
    uint32_t readMpRunning(CpuId id) { return activeStack[id].empty() ? 0xF0 : activeStack[id].back().priority; }
    uint32_t readMpConfig(CpuId id, unsigned index) { return index == 0 ? sgiConfig[id] | 0xAAAAAAAA : index == 1 ? 0x28000000 : index < 8 ? sharedConfig[index - 2] : 0; }
    uint32_t readMpAck(CpuId id);
    uint32_t readMpPending(CpuId id);
    uint32_t readMpIge() { return mpIge; }
    uint32_t readMpCtrlType();
    uint32_t readMpIe(int i) { return mpIe[i]; }
    uint32_t readMpIp(CpuId id, int i) { return i ? pending(ARM11A, i) | pending(ARM11B, i) | pending(ARM11C, i) | pending(ARM11D, i) : mpIp[id][0]; }
    uint32_t readMpLine(unsigned i) { return i ? inputLevels[i - 1] : 0; }
    uint32_t readMpIa(CpuId id, int i) { return i ? mpIa[0][i] | mpIa[1][i] | mpIa[2][i] | mpIa[3][i] : mpIa[id][0]; }
    uint8_t readMpPriorityL(CpuId id, int i) { return mpPriorityL[id][i]; }
    uint8_t readMpPriorityG(int i) { return mpPriorityG[i - 0x20]; }
    uint8_t readMpTarget(CpuId id, int i);
    uint32_t readIrqIe() { return irqIe; }
    uint32_t readIrqIf() { return irqIf; }

    void writeCfg11MpClkcnt(uint32_t mask, uint32_t value);
    void writeCfg11MpBootcnt(int i, uint8_t value);
    void writeMpScuControl(CpuId id, uint32_t mask, uint32_t value);
    void writeMpIle(CpuId id, uint32_t mask, uint32_t value);
    void writeMpPrioMask(CpuId id, uint32_t mask, uint32_t value);
    void writeMpConfig(CpuId id, unsigned index, uint32_t mask, uint32_t value);
    void writeMpBinary(CpuId id, uint32_t mask, uint32_t value);
    void writeMpEoi(CpuId id, uint32_t mask, uint32_t value);
    void writeMpIge(uint32_t mask, uint32_t value);
    void writeMpIeSet(int i, uint32_t mask, uint32_t value);
    void writeMpIeClear(int i, uint32_t mask, uint32_t value);
    void writeMpIpSet(int i, uint32_t mask, uint32_t value);
    void writeMpIpClear(int i, uint32_t mask, uint32_t value);
    void writeMpPriorityL(CpuId id, int i, uint8_t value);
    void writeMpPriorityG(int i, uint8_t value);
    void writeMpTarget(int i, uint8_t value);
    void writeMpSoftIrq(CpuId id, uint32_t mask, uint32_t value);
    void writeIrqIe(uint32_t mask, uint32_t value);
    void writeIrqIf(uint32_t mask, uint32_t value);

private:
    void tryClockSwitch();
    Core &core;

    struct ActiveIrq { uint32_t acknowledge; uint8_t priority; };
    std::vector<ActiveIrq> activeStack[4];
    uint32_t sgiConfig[4] = {};
    uint32_t sharedConfig[6] = {};
    uint32_t inputLevels[3] = {};
    uint32_t levelPending[4][3] = {};
    bool oneOfN(unsigned type) const { return sharedConfig[type / 16 - 2] & BIT((type & 15) * 2); }
    bool edgeTriggered(unsigned type) const { return sharedConfig[type / 16 - 2] & BIT((type & 15) * 2 + 1); }
    uint32_t pending(CpuId id, unsigned bank) const { return mpIp[id][bank] | (bank ? levelPending[id][bank - 1] : 0); }
    void sampleLevel(unsigned type);
    uint32_t selectPending(CpuId id, bool acknowledge);
    uint8_t mpBinary[4] = {3,3,3,3};
    uint32_t eligibleInterrupt(CpuId id);
    uint8_t priority(CpuId id, unsigned type) { return type < 32 ? mpPriorityL[id][type] : mpPriorityG[type - 32]; }
    bool scheduled[MAX_CPUS] = {};
    uint8_t sources[MAX_CPUS - 1][0x10] = {};
    uint8_t activeSources[4][16] = {};

    uint32_t cfg11MpClkcnt = 0;
    uint32_t mpScuControl = 0x1FFE; // DDI0360F Table 9-2: disabled, access allowed.
    uint32_t mpIle[MAX_CPUS - 1] = {};
    uint32_t mpPrioMask[MAX_CPUS - 1] = { 0xF0, 0xF0, 0xF0, 0xF0 };
    uint32_t mpIge = 0;
    uint32_t mpIe[4] = { 0xFFFF };
    uint32_t mpIp[MAX_CPUS - 1][4] = {};
    uint32_t mpIa[MAX_CPUS - 1][4] = {};
    uint8_t mpPriorityL[MAX_CPUS - 1][0x20] = {};
    uint8_t mpPriorityG[0x60] = {};
    uint8_t mpTarget[0x80] = {};
    uint32_t irqIe = 0;
    uint32_t irqIf = 0;
};
