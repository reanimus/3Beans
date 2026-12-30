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

class Core;
struct HostInputState;

class Input {
public:
    enum GpioBank { GPIO2, GPIO3 };
    Input(Core &core): core(core) {}
    void reset();

    // GPIO0 is input-only. GPIO2/3 have separate input and output latches;
    // the two additional single-bit output registers are kept separately.
    uint16_t readGpioData0() const { return 1 | (touchActive ? 0 : 2); }
    uint16_t readGpioData(GpioBank bank) const { return (gpioInputs[bank] & ~gpioDirections[bank]) | (gpioOutputs[bank] & gpioDirections[bank]); }
    uint16_t readGpioDirection(GpioBank bank) const { return gpioDirections[bank]; }
    uint16_t readGpioEdge(GpioBank bank) const { return gpioEdges[bank]; }
    uint16_t readGpioEnable(GpioBank bank) const { return gpioEnables[bank]; }
    uint16_t readGpioFixedOutput(unsigned i) const { return gpioFixedOutputs[i]; }
    void setGpioInput(GpioBank bank, uint16_t mask, uint16_t value);
    void writeGpioData(GpioBank bank, uint16_t mask, uint16_t value);
    void writeGpioDirection(GpioBank bank, uint16_t mask, uint16_t value);
    void writeGpioEdge(GpioBank bank, uint16_t mask, uint16_t value);
    void writeGpioEnable(GpioBank bank, uint16_t mask, uint16_t value);
    void writeGpioFixedOutput(unsigned i, uint16_t mask, uint16_t value);

    void pressKey(int key);
    void releaseKey(int key);
    void pressScreen(int x, int y);
    void releaseScreen();
    void setLStick(int x, int y);

    void pressHome();
    void releaseHome();
    void updateHome();
    void setScriptPower(bool pressed);
    void powerPress();
    void powerHold();

    uint32_t readSpiFifoCnt() { return spiFifoCnt; }
    uint32_t readSpiFifoSelect() { return spiFifoSelect; }
    uint32_t readSpiFifoBlklen() { return spiFifoBlklen; }
    uint32_t readSpiFifoData();
    uint32_t readSpiFifoIntMask() { return spiFifoIntMask; }
    uint32_t readSpiFifoIntStat() { return spiFifoIntStat; }
    uint16_t readHidPad() { return hidPad & ~scriptKeys; }
    uint16_t getScriptKeys() const { return scriptKeys; }
    void setScriptKeys(uint16_t keys) { scriptKeys = keys & 0xFFF; }
    void setScriptTouch(int x, int y, bool active);
    void setScriptStick(int x, int y, bool active);
    void setScriptHome(bool pressed);
    void clearScriptInput();
    HostInputState saveHost() const;
    void restoreHost(const HostInputState &state);

    void writeSpiFifoCnt(uint32_t mask, uint32_t value);
    void writeSpiFifoSelect(uint32_t mask, uint32_t value);
    void writeSpiFifoBlklen(uint32_t mask, uint32_t value);
    void writeSpiFifoData(uint32_t mask, uint32_t value);
    void writeSpiFifoIntMask(uint32_t mask, uint32_t value);
    void writeSpiFifoIntStat(uint32_t mask, uint32_t value);

private:
    Core &core;
    // Unconnected inputs follow the published post-boot values; MCU idle is
    // high rather than the pending-event low in GBATEK's boot snapshot.
    uint16_t gpioInputs[2] = {0x2, 0xFFB};
    uint16_t gpioOutputs[2] = {}, gpioDirections[2] = {};
    uint16_t gpioEdges[2] = {}, gpioEnables[2] = {};
    uint16_t gpioFixedOutputs[2] = {};
    static uint16_t gpioMask(GpioBank bank) { return bank == GPIO2 ? 3 : 0xFFF; }
    uint8_t homeState = 0;
    uint16_t scriptKeys = 0;
    bool hostHome = false, scriptHome = false;
    bool scriptPower = false;
    bool scriptTouch = false, scriptStick = false;
    int hostTouchX = 0, hostTouchY = 0, hostStickX = 0, hostStickY = 0;
    bool hostTouch = false;

    uint16_t stickLX = 0x7FF;
    uint16_t stickLY = 0x7FF;
    uint16_t touchX = 0xFFF;
    uint16_t touchY = 0xFFF;
    bool touchActive = false;

    uint32_t spiCount = 0;
    uint32_t spiTotal = 0;
    uint8_t spiIndex = 0;
    uint8_t spiPage = 0;
    uint8_t codecTouchControl = 0; // Page 103, register 38: touchscreen enable bit 7.

    uint32_t spiFifoCnt = 0;
    uint32_t spiFifoSelect = 0;
    uint32_t spiFifoBlklen = 0;
    uint32_t spiFifoIntMask = 0;
    uint32_t spiFifoIntStat = 0;
    uint16_t hidPad = 0xFFF;

    uint8_t spiTransfer(uint8_t value);
};
