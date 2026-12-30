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
#include <queue>

class Core;

class SdMmc {
public:
    SdMmc(Core &core): core(core) {}
    ~SdMmc();
    void reset();

    enum class Fault { None, Crc, Timeout };
    void injectFault(Fault fault);
    void setCardState(bool inserted, bool writeProtected);
    bool isCardInserted() const;
    bool isCardWriteProtected() const;
    void detectCard();
    bool init(SdMmc &other);
    void readBlock();
    void writeBlock();

    uint16_t readClockCtl() { return sdClockCtl; }
    uint16_t readOption() { return sdOption; }
    uint16_t readStopAction() { return sdStopAction; }
    uint16_t readSoftReset() { return sdSoftReset; }
    void writeClockCtl(uint16_t mask, uint16_t value);
    void writeOption(uint16_t mask, uint16_t value);
    void writeStopAction(uint16_t mask, uint16_t value);
    void writeSoftReset(uint16_t mask, uint16_t value);

    uint16_t readCmd() { return sdCmd; }
    uint16_t readPortSelect() { return sdPortSelect; }
    uint32_t readCmdParam() { return sdCmdParam; }
    uint16_t readData16Blkcnt() { return sdData16Blkcnt; }
    uint32_t readResponse(int i) { return sdResponse[i]; }
    uint32_t readIrqStatus() const;
    uint32_t readIrqMask() { return sdIrqMask; }
    uint16_t readMmcWriteProtect() const { return 0; }
    uint32_t readExtIrqStatus() const { return nand ? 4 : 0; }
    uint32_t readExtIrqMask() const { return sdExtIrqMask; }
    uint16_t readData16Blklen() { return sdData16Blklen; }
    uint32_t readErrDetail() { return sdErrDetail; }
    uint16_t readData16Fifo();
    uint16_t readDataCtl() { return sdDataCtl; }
    uint16_t readData32Irq() { return sdData32Irq; }
    uint16_t readData32Blklen() { return sdData32Blklen; }
    uint32_t readData32Fifo();

    void writeCmd(uint16_t mask, uint16_t value);
    void writePortSelect(uint16_t mask, uint16_t value);
    void writeCmdParam(uint32_t mask, uint32_t value);
    void writeData16Blkcnt(uint16_t mask, uint16_t value);
    void writeIrqStatus(uint32_t mask, uint32_t value);
    void writeIrqMask(uint32_t mask, uint32_t value);
    void writeExtIrqMask(uint32_t mask, uint32_t value);
    void writeData16Blklen(uint16_t mask, uint16_t value);
    void writeData16Fifo(uint16_t mask, uint16_t value);
    void writeDataCtl(uint16_t mask, uint16_t value);
    void writeData32Irq(uint16_t mask, uint16_t value);
    void writeData32Blklen(uint16_t mask, uint16_t value);
    void writeData32Fifo(uint32_t mask, uint32_t value);

private:
    Core &core;
    int id = 0;

    FILE *nand = nullptr;
    FILE *sd = nullptr;
    uint64_t sdSize = 0, nandSize = 0;
    bool sdInserted = false, sdWriteProtected = false; // Physical slot, owned by controller zero.
    bool cardDetected = false; // Per-controller qualified detect input.
    void startCardDetection();
    bool statusIrqActive() const { return sdIrqStatus & ~sdIrqMask & 0x8B7F031D; }
    struct Card {
        uint32_t status = 0, blockLength = 512;
        bool highCapacity = false, highSpeed = false;
    } cards[2]; // Controller zero owns the two physical cards.
    Card& card(int port);
    Card& card();
    uint64_t capacity(int port) const;
    void pushCardStatus(uint32_t errors = 0);
    uint32_t transferError(uint64_t address, uint32_t length, int port, bool hc, bool write) const;
    void dataError(uint32_t errors, bool crc = false);
    void beginTransfer(bool write, bool multiple);

    Fault nextFault = Fault::None;
    unsigned responseType = 0;
    void commandError(bool crc);
    unsigned nativeResponseType() const;
    uint32_t opCond = 0x80000000;
    uint64_t curAddress = 0;
    uint16_t curBlock = 0;
    bool transferActive = false, fifoReadData = false;
    int transferPort = 0;
    uint32_t transferLength = 512;
    bool transferHc = false, transferWrite = false, firstReadBlock = true;
    bool registerRead = false; // Card register data, already in the FIFO
    void abortTransfer();
    void prepareRead();
    void scheduleRegisterEnd();
    void prepareWrite();
    void clearFifos();
    uint16_t sdClockCtl = 0, sdOption = 0x40EE, sdStopAction = 0, sdSoftReset = 7;

    std::queue<uint16_t> dataFifo16;
    std::queue<uint32_t> dataFifo32;

    uint32_t mmcCid[0x4] = {};
    uint16_t sdCmd = 0;
    uint16_t sdPortSelect = 0x200;
    uint32_t sdCmdParam = 0;
    uint16_t sdData16Blkcnt = 0;
    uint32_t sdResponse[4] = {};
    uint32_t sdIrqStatus = 0;
    uint32_t sdIrqMask = 0;
    uint32_t sdExtIrqMask = 0x00240024;
    uint16_t sdData16Blklen = 0;
    uint32_t sdErrDetail = 0x2000;
    uint16_t sdData16Fifo = 0;
    uint32_t sdDataCtl = 0x1010;
    uint16_t sdData32Irq = 0;
    uint32_t sdData32Blklen = 0;
    uint32_t sdData32Fifo = 0;

    void sendInterrupt(int bit);
    void startWrite();
    uint32_t popFifo(unsigned bytes = 4);
    void pushFifo(uint32_t value, unsigned bytes = 4);
    void pushResponse(uint32_t value);
    void pushLongResponse(const uint32_t words[4]);
    void runCommand();
    void runAppCommand();

    void setIfCond();
    void getCid();
    void getCsd();
    void getStatus();
    void setBlocklen();
    void readSingleBlock();
    void readMultiBlock();
    void writeSingleBlock();
    void writeMultiBlock();
    void appCmd();
    void sdStatus();
    void sdSendOpCond();
    void getScr();
    void switchFunction();
};
