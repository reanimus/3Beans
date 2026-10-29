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
#include <functional>
#include <queue>

class Core;

enum CdmaId {
    CDMA0,
    CDMA1,
    XDMA,
    MAX_DMAS
};

class Cdma {
public:
    Cdma(Core &core, CdmaId id);
    void reset();

    void setDrq(uint8_t type, bool burst = true, bool last = false);
    void clearDrq(uint8_t type);
    void updateDrqRouting();
    void update();

    // PL330 control bus: 0=single completion, 1=burst completion, 2=flush.
    // The receiver returns true only when it accepts the stable message.
    // An empty receiver uses the existing always-ready level-request bridge.
    void setPeripheralHandler(uint8_t peripheral, std::function<bool(uint8_t)> handler);
    void peripheralReady(uint8_t peripheral);
    bool peripheralRequest(uint8_t peripheral, uint8_t type, bool last = false);

    uint32_t readInten() { return inten; }
    uint32_t readIntEventRis() { return intEventRis; }
    uint32_t readIntmis() { return intmis; }
    uint32_t readFsrd() { return fsrc >> 8; }
    uint32_t readFsrc() { return fsrc & 0xFF; }
    uint32_t readFtr(int i) { return ftrs[i]; }
    uint32_t readCpc(int i) { return cpcs[i]; }
    uint32_t readCsr(int i) { return csrs[i]; }
    uint32_t readSar(int i) { return sars[i]; }
    uint32_t readDar(int i) { return dars[i]; }
    uint32_t readCcr(int i) { return ccrs[i]; }
    uint32_t readLc0(int i) { return lc0s[i]; }
    uint32_t readLc1(int i) { return lc1s[i]; }
    uint32_t readDbgstatus() { return dbgstatus; }
    uint32_t readDbginst0() { return dbginst0; }
    uint32_t readDbginst1() { return dbginst1; }
    uint32_t readCr0() const {
        const uint32_t values[] = {0x001F1075, 0x003FF075, 0x00167035};
        return values[id];
    }

    void writeInten(uint32_t mask, uint32_t value);
    void writeIntclr(uint32_t mask, uint32_t value);
    void writeDbgcmd(uint32_t mask, uint32_t value);
    void writeDbginst0(uint32_t mask, uint32_t value);
    void writeDbginst1(uint32_t mask, uint32_t value);

private:
    Core &core;
    CdmaId id;
    CpuId cpu;

    std::queue<uint8_t> fifos[8];
    uint8_t swapBytes[8][16] = {}, swapCount[8] = {};
    void pushByte(int i, uint8_t value);
    void clearFifo(int i);
    template <typename T> T readData(int i, uint32_t address, uint32_t control);
    template <typename T> void writeData(int i, uint32_t address, T value, uint32_t control);
    uint32_t drqMask = 0;
    uint32_t burstMask = 0, lastMask = 0;
    uint32_t requestMask = 0, requestBurstMask = 0, requestLastMask = 0;
    std::function<bool(uint8_t)> peripheralHandlers[32];
    struct PeripheralMessage {
        bool valid = false;
        uint8_t type = 0;
    } peripheralMessages[32];
    struct PendingPeripheral {
        bool valid = false, sent = false;
        uint8_t peripheral = 0, type = 0, resume = 1;
    } pendingPeripheral[8];
    // -1 is idle; -2 retains an issued flush after its channel was killed.
    int8_t flushChannel[32];
    bool flushAccepted[32] = {};
    bool deliveringPeripheral[32] = {};
    void notifyPeripheral(int channel, uint8_t peripheral, uint8_t type);
    void queuePeripheral(int channel);
    void deliverPeripheral(uint8_t peripheral);
    void cancelPeripheral(int channel);
    uint8_t dbgId = 0;
    bool burstReq[8] = {};
    bool lastReq[8] = {};
    bool scheduled = false;
    bool debugInstruction = false;
    uint32_t instructionPc = 0;

    uint32_t inten = 0;
    uint32_t intEventRis = 0;
    uint32_t intmis = 0;
    uint32_t fsrc = 0;
    uint32_t ftrs[9] = {};
    uint32_t csrs[9] = {};
    uint32_t cpcs[9] = {};
    uint32_t sars[8] = {};
    uint32_t dars[8] = {};
    uint32_t ccrs[8] = {};
    uint32_t lc0s[8] = {};
    uint32_t lc1s[8] = {};
    uint32_t dbgstatus = 0;
    uint32_t dbginst0 = 0;
    uint32_t dbginst1 = 0;

    void triggerUpdate();
    bool requestRouted(unsigned peripheral) const;
    void updateInterrupts();
    void runOpcodes(int i);
    void fault(int i, int type);
    void dmaBarrier(int i);
    void dmaFlushp(int i);

    void dmaEnd(int i);
    void dmaLd(int i, bool burst = true);
    void dmaLds(int i);
    void dmaLdb(int i);
    void dmaSt(int i, bool burst = true, bool zero = false);
    void dmaSts(int i);
    void dmaStb(int i);
    void dmaLp0(int i);
    void dmaLp1(int i);
    void dmaLdps(int i);
    void dmaLdpb(int i);
    void dmaStps(int i);
    void dmaStpb(int i);
    void dmaWfp(int i, uint16_t burst);
    void dmaSev(int i);
    void dmaWfe(int i);
    void wakeEvent(unsigned event);
    void dmaLpend(int i, uint8_t opcode);
    void dmaAddhS(int i);
    void dmaAddhD(int i);
    void dmaGo(int i, bool nonSecure);
    void dmaMov(int i);
};
