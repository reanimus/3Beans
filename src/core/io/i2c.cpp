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

I2c::I2c(Core &core): core(core) {
    // Try to load MCU RAM data from a file
    std::unique_ptr<FILE, decltype(&fclose)> file(
        fopen((core.bootConfig.stateDirectory + "/mcu_ram.bin").c_str(), "rb"), &fclose);
    if (file) {
        if (core.bootConfig.storage)
            core.bootConfig.storage->read(core.bootConfig.stateDirectory + "/mcu_ram.bin", file.get(), 0, mcuRamData, sizeof(mcuRamData));
        else fread(mcuRamData, sizeof(uint8_t), sizeof(mcuRamData), file.get());
    } else if (core.bootConfig.storage) {
        core.bootConfig.storage->read(core.bootConfig.stateDirectory + "/mcu_ram.bin", nullptr, 0, mcuRamData, sizeof(mcuRamData));
    }
}

I2c::~I2c() {
    // Ensure MCU RAM is written
    updateMcuRam();
}

void I2c::reset() {
    // Reset relevant state for a system reboot
    memset(writeCounts, 0, sizeof(writeCounts));
    memset(devAddrs, 0, sizeof(devAddrs));
    memset(regAddrs, 0, sizeof(regAddrs));
    memset(i2cBusData, 0, sizeof(i2cBusData));
    memset(i2cBusCnt, 0, sizeof(i2cBusCnt));
    mcuIrqFlags = mcuIrqMask = mcuRamIdx = 0;
    mcuPowerRequest = mcuTwlFlags = 0;
    mcuInc = false;
}

bool I2c::ntrMode() const {
    // The MCU flag alone also reads as NTR in native mode, so check for a DS/DSi session
    return core.legacy.dsRunning() && !(mcuTwlFlags & BIT(6));
}

void I2c::saveState(RebootState &state) const {
    // The MCU itself stays powered, including its RAM
    state.mcuRam.assign(mcuRamData, mcuRamData + sizeof(mcuRamData));
    state.mcuRamDirty = ramDirty;
}

void I2c::restoreState(const RebootState &state) {
    std::copy(state.mcuRam.begin(), state.mcuRam.end(), mcuRamData);
    ramDirty = state.mcuRamDirty;
}

void I2c::updateMcuRam() {
    // Update the MCU RAM file if its data changed
    if (!ramDirty || core.bootConfig.storage) return;
    if (FILE *file = fopen((core.bootConfig.stateDirectory + "/mcu_ram.bin").c_str(), "wb")) {
        LOG_INFO("Writing updated MCU RAM file to disk\n");
        fwrite(mcuRamData, sizeof(uint8_t), sizeof(mcuRamData), file);
        fclose(file);
        ramDirty = false;
    }
}

void I2c::mcuInterrupt(uint32_t mask) {
    mcuIrqFlags |= mask;
    updateMcuIrq();
}

void I2c::updateMcuIrq() {
    // The MCU's active-low output feeds GPIO3.9. GPIO configuration decides
    // whether a transition becomes an interrupt, independently of GIC masks.
    core.input.setGpioInput(Input::GPIO3, BIT(9), (mcuIrqFlags & ~mcuIrqMask) ? 0 : BIT(9));
}

void I2c::resetLcd() {
    // The external reset pin resets the controllers, not the MCU power rails.
    for (auto &panel : lcd) panel = Lcd();
}

void I2c::initFirmLcd() {
    // Completed Luma-style screen setup. Boot-time power events have already
    // been consumed; do not inject stale interrupts into the payload.
    mcuLcdState = 0xE0;
    for (auto &panel : lcd) {
        panel.power = 0x10;
        panel.status = 0;
        panel.reset = 0xAA;
    }
}

bool I2c::lcdPowered(int i) const {
    uint8_t rails = BIT(7) | BIT(i ? 5 : 6);
    return (mcuLcdState & rails) == rails && lcd[i].power == 0x10;
}

uint8_t I2c::readMcu() {
    // Get the MCU address and increment if enabled
    uint8_t address = regAddrs[1];
    regAddrs[1] += mcuInc;

    // Read from an MCU register at the address
    switch (address) {
        case 0x00: return 0x13; // Version high
        case 0x01: return 0x41; // Version low
        case 0x02: return mcuTwlFlags; // No RTC or watchdog reset events
        case 0x0B: return 0x64; // Battery percent
        case 0x0F: return 0x02 | mcuLcdState; // Shell open and LCD power status
        case 0x10: return readMcuIrqFlags(0);
        case 0x11: return readMcuIrqFlags(1);
        case 0x12: return readMcuIrqFlags(2);
        case 0x13: return readMcuIrqFlags(3);
        case 0x18: return readMcuIrqMask(0);
        case 0x19: return readMcuIrqMask(1);
        case 0x1A: return readMcuIrqMask(2);
        case 0x1B: return readMcuIrqMask(3);
        case 0x22: return 0; // LCD power requests complete synchronously
        case 0x30: return readMcuRtcVal(0);
        case 0x31: return readMcuRtcVal(1);
        case 0x32: return readMcuRtcVal(2);
        case 0x33: return readMcuRtcVal(3);
        case 0x34: return readMcuRtcVal(4);
        case 0x35: return readMcuRtcVal(5);
        case 0x36: return readMcuRtcVal(6);
        case 0x60: return mcuRamIdx;
        case 0x61: return readMcuRamData();

    default:
        // Catch reads from unknown MCU registers
        core.unknownRegister("I2C", accessCpu, 0x014A0000 | address, 1, false);
        return 0;
    }
}

void I2c::writeMcu(uint8_t value) {
    // Set the 8-bit MCU address and disable increment for certain values
    if (writeCounts[1] == 2) {
        regAddrs[1] = value;
        mcuInc = (value != 0x29 && value != 0x2D && value != 0x4F && value != 0x61 && value != 0x7F);
        return;
    }

    // Increment the MCU address if enabled
    uint8_t address = regAddrs[1];
    regAddrs[1] += mcuInc;

    // Write to an MCU register at the address
    switch (address) {
        case 0x02: mcuTwlFlags = value & 0xE0; return;
        case 0x18: return writeMcuIrqMask(0, value);
        case 0x19: return writeMcuIrqMask(1, value);
        case 0x1A: return writeMcuIrqMask(2, value);
        case 0x1B: return writeMcuIrqMask(3, value);
        case 0x20: return writeMcuPowerCnt(value);
        case 0x22: return writeMcuLcdPower(value);
        case 0x60: return writeMcuRamIdx(value);
        case 0x61: return writeMcuRamData(value);

    default:
        // Catch writes to unknown MCU registers
        core.unknownRegister("I2C", accessCpu, 0x014A0000 | address, 1, true, value);
        return;
    }
}

uint8_t I2c::readMcuIrqFlags(int i) {
    // Read MCU interrupt flags and clear them
    uint8_t value = mcuIrqFlags >> (i << 3);
    mcuIrqFlags &= ~(0xFFU << (i << 3));
    updateMcuIrq();
    return value;
}

uint8_t I2c::readMcuIrqMask(int i) {
    // Read part of the MCU interrupt mask
    return mcuIrqMask >> (i << 3);
}

uint8_t I2c::readMcuRtcVal(int i) {
    // Get the local time and adjust values for the DS
    std::time_t t = std::time(nullptr);
    std::tm *time = std::localtime(&t);
    time->tm_year %= 100; // 2000-2099
    time->tm_mon++; // Starts at 1

    // Read the requested value converted to BCD format
    switch (i) {
        case 0: return ((time->tm_sec / 10) << 4) | (time->tm_sec % 10);
        case 1: return ((time->tm_min / 10) << 4) | (time->tm_min % 10);
        case 2: return ((time->tm_hour / 10) << 4) | (time->tm_hour % 10);
        case 3: return 0; // TODO: day of week
        case 4: return ((time->tm_mday / 10) << 4) | (time->tm_mday % 10);
        case 5: return ((time->tm_mon / 10) << 4) | (time->tm_mon % 10);
        default: return ((time->tm_year / 10) << 4) | (time->tm_year % 10);
    }
}

uint8_t I2c::readMcuRamData() {
    // Read from indexed MCU RAM data and increment always
    if (mcuRamIdx++ < 0xC8)
        return mcuRamData[mcuRamIdx - 1];
    return 0;
}

void I2c::writeMcuIrqMask(int i, uint8_t value) {
    // Write part of the MCU interrupt mask
    mcuIrqMask = (mcuIrqMask & ~(0xFFU << (i << 3))) | (uint32_t(value) << (i << 3));
    mcuInterrupt(0);
}

void I2c::writeMcuPowerCnt(uint8_t value) {
    // Bits 0/1/2 request power-off/full reboot/normal reboot. Latch the raw
    // command; the host replaces the core outside of this I/O handler.
    if (mcuPowerRequest) return;
    if (value & 7) mcuPowerRequest = value;
    else if (value & BIT(3)) core.memory.resetFcram();

    // Bit 4 only prepares the MCU watchdog for sleep mode, which isn't emulated
    if (value & 0xE0)
        LOG_WARN("Unhandled MCU power control bits: 0x%X\n", value & 0xE0);
}

void I2c::writeMcuLcdPower(uint8_t value) {
    // Complete the requested rail changes before notifying the guest. Panel
    // power-off also disables both backlights but emits only its requested IRQ.
    if (value & BIT(0)) mcuLcdState = 0;
    if (value & BIT(1)) mcuLcdState |= BIT(7);
    if (value & BIT(2)) mcuLcdState &= ~BIT(5);
    if (value & BIT(3)) mcuLcdState |= BIT(5);
    if (value & BIT(4)) mcuLcdState &= ~BIT(6);
    if (value & BIT(5)) mcuLcdState |= BIT(6);
    mcuInterrupt(uint32_t(value & 0x3F) << 24);
}

uint8_t I2c::readLcd(int i) {
    // I2CLCD returns (register address, value) pairs, using the auto-incrementing
    // pointer set through register 0x40 rather than the ordinary I2C subaddress.
    Lcd &panel = lcd[i];
    panel.readData = !panel.readData;
    if (panel.readData) return panel.readAddr;
    switch (panel.readAddr++) {
        case 0x01: return panel.power;
        case 0x60: return panel.status;
        case 0x62: // Ready for backlight enable, not the backlight rail itself.
            return core.pdc.readLcdReset() && !(core.pdc.readLcdSignal() & BIT(i * 16)) &&
                (mcuLcdState & BIT(7)) && (panel.power & BIT(4));
        case 0xFE: return panel.reset;
        case 0xFF: return 1; // Model a revision-1 controller on each panel.
        default:
            core.unknownRegister("I2C", accessCpu, 0x01000000 | ((0x2C + i * 2) << 16) | uint8_t(panel.readAddr - 1), 1, false);
            return 0;
    }
}

void I2c::writeLcd(int i, uint8_t value) {
    if (writeCounts[1] == 2) {
        regAddrs[1] = value;
        return;
    }
    uint8_t address = regAddrs[1]++;
    Lcd &panel = lcd[i];
    if (address == 0x40) {
        panel.readAddr = value;
        panel.readData = false;
        return;
    }
    if (!core.pdc.readLcdReset()) return;
    switch (address) {
        case 0x01: panel.power = value & 0x11; break;
        case 0x60: panel.status = value & 1; break;
        case 0xFE: panel.reset = value; break;
        default:
            core.unknownRegister("I2C", accessCpu, 0x01000000 | ((0x2C + i * 2) << 16) | address, 1, true, value);
            break;
    }
}

void I2c::writeMcuRamIdx(uint8_t value) {
    // Write to the MCU RAM index register
    mcuRamIdx = value;
}

void I2c::writeMcuRamData(uint8_t value) {
    // Write to indexed MCU RAM data and increment if within bounds
    if (mcuRamIdx >= 0xC8) return;
    mcuRamData[mcuRamIdx++] = value;
    if (core.bootConfig.storage)
        core.bootConfig.storage->write(core.bootConfig.stateDirectory + "/mcu_ram.bin", nullptr, 0, mcuRamData, sizeof(mcuRamData));
    else ramDirty = true;
}

uint8_t I2c::readCam(int i) {
    // Increment the camera address and stub reads for now
    uint16_t address = regAddrs[i / 2]++;
    core.unknownRegister("I2C", accessCpu, ((i / 2) << 24) | ((devAddrs[i / 2] & 0xFE) << 16) | address, 1, false);
    return 0xFF;
}

void I2c::writeCam(int i, uint8_t value) {
    // Set the 16-bit camera address across two writes
    int j = i / 2;
    if (writeCounts[j] == 2) {
        regAddrs[j] = value;
        return;
    }
    else if (writeCounts[j] == 3) {
        regAddrs[j] = (regAddrs[j] << 8) | value;
        return;
    }

    // Increment the camera address and stub writes for now
    uint16_t address = regAddrs[j]++;
    core.unknownRegister("I2C", accessCpu, (j << 24) | ((devAddrs[j] & 0xFE) << 16) | address, 1, true, value);
}

void I2c::writeBusData(int i, uint8_t value) {
    // Write to one of the I2C_BUS_DATA registers
    i2cBusData[i] = value;
}

void I2c::writeBusCnt(int i, uint8_t value, CpuId cpu) {
    accessCpu = cpu;
    // Write to one of the I2C_BUS_CNT registers and check some bits
    i2cBusCnt[i] = value & 0x7F;
    if (~value & BIT(7)) return; // Enable
    if (value & BIT(1)) writeCounts[i] = 0; // Start

    // Trigger an interrupt for the current bus if enabled
    if (value & BIT(6)) {
        uint8_t types[] = { 0x54, 0x55, 0x5C };
        core.interrupts.sendInterrupt(ARM11, types[i]);
    }

    // Forward I2C reads to the addressed device
    if (value & BIT(5)) { // Direction
        switch ((i << 8) | devAddrs[i]) {
            case 0x079: i2cBusData[i] = readCam(0); return;
            case 0x07B: i2cBusData[i] = readCam(1); return;
            case 0x14B: i2cBusData[i] = readMcu(); return;
            case 0x12D: i2cBusData[i] = readLcd(0); return;
            case 0x12F: i2cBusData[i] = readLcd(1); return;
            case 0x179: i2cBusData[i] = readCam(2); return;

        default:
            // Catch reads from unknown devices
            core.unknownRegister("I2C-device", accessCpu, (i << 24) | ((devAddrs[i] & 0xFE) << 16), 1, false);
            i2cBusData[i] = 0;
            return;
        }
    }

    // Set the device address on first write
    i2cBusCnt[i] |= BIT(4); // Acknowledge
    if (++writeCounts[i] == 1) {
        devAddrs[i] = i2cBusData[i];
        if (i == 1 && (devAddrs[i] == 0x2D || devAddrs[i] == 0x2F))
            lcd[(devAddrs[i] - 0x2D) / 2].readData = false;
        return;
    }

    // Forward I2C writes to the addressed device
    switch ((i << 8) | devAddrs[i]) {
        case 0x078: return writeCam(0, i2cBusData[i]);
        case 0x07A: return writeCam(1, i2cBusData[i]);
        case 0x14A: return writeMcu(i2cBusData[i]);
        case 0x12C: return writeLcd(0, i2cBusData[i]);
        case 0x12E: return writeLcd(1, i2cBusData[i]);
        case 0x178: return writeCam(2, i2cBusData[i]);

    default:
        // Catch writes to unknown devices
        core.unknownRegister("I2C-device", accessCpu, (i << 24) | ((devAddrs[i] & 0xFE) << 16), 1, true, i2cBusData[i]);
        return;
    }
}
