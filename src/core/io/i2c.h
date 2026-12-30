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
#include "../defines.h"

class Core;
struct RebootState;

class I2c {
public:
    I2c(Core &core);
    ~I2c();
    void reset();

    void updateMcuRam();
    void mcuInterrupt(uint32_t mask);
    void initFirmLcd();
    void resetLcd();
    bool lcdPowered(int i) const;
    uint8_t powerRequest() const { return mcuPowerRequest; }
    bool ntrMode() const;
    void saveState(RebootState &state) const;
    void restoreState(const RebootState &state);

    uint8_t readBusData(int i) { return i2cBusData[i]; }
    uint8_t readBusCnt(int i) { return i2cBusCnt[i]; }

    void writeBusData(int i, uint8_t value);
    void writeBusCnt(int i, uint8_t value, CpuId cpu = ARM9);

private:
    Core &core;

    uint32_t writeCounts[3] = {};
    uint8_t devAddrs[3] = {};
    uint8_t regAddrs[3] = {};
    CpuId accessCpu = ARM9;
    bool mcuInc = false;
    bool ramDirty = false;
    uint8_t mcuTwlFlags = 0; // MCU 0x02 bits 5:7; bit 6 selects TWL over NTR
    uint8_t mcuPowerRequest = 0; // First system power request; retained until core replacement.

    uint8_t i2cBusData[3] = {};
    uint8_t i2cBusCnt[3] = {};

    uint32_t mcuIrqFlags = 0;
    uint32_t mcuIrqMask = 0;
    uint8_t mcuRamIdx = 0;
    uint8_t mcuRamData[0xC8] = {};
    uint8_t mcuLcdState = 0; // MCU 0x0F bits 5:7: bottom/top backlight, panel voltage
    struct Lcd {
        uint8_t power = 0, status = 1, reset = 0, readAddr = 0;
        bool readData = false;
    } lcd[2];

    uint8_t readLcd(int i);
    void writeLcd(int i, uint8_t value);

    uint8_t readMcu();
    void writeMcu(uint8_t value);

    uint8_t readMcuIrqFlags(int i);
    void updateMcuIrq();
    uint8_t readMcuIrqMask(int i);
    uint8_t readMcuRtcVal(int i);
    uint8_t readMcuRamData();

    void writeMcuIrqMask(int i, uint8_t value);
    void writeMcuPowerCnt(uint8_t value);
    void writeMcuLcdPower(uint8_t value);
    void writeMcuRamIdx(uint8_t value);
    void writeMcuRamData(uint8_t value);

    uint8_t readCam(int i);
    void writeCam(int i, uint8_t value);
};
