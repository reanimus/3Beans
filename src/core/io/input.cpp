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

#include "../core.h"

void Input::reset() {
    // Reset relevant state for a system reboot
    spiCount = spiTotal = spiIndex = spiPage = 0;
    spiFifoCnt = spiFifoSelect = spiFifoBlklen = 0;
    spiFifoIntMask = spiFifoIntStat = 0;
}

void Input::setGpioInput(GpioBank bank, uint16_t mask, uint16_t value) {
    mask &= gpioMask(bank);
    uint16_t old = gpioInputs[bank];
    gpioInputs[bank] = (old & ~mask) | (value & mask);
    uint16_t changed = (old ^ gpioInputs[bank]) & gpioEnables[bank] & ~gpioDirections[bank];
    uint16_t selected = changed & ~(gpioInputs[bank] ^ gpioEdges[bank]);
    // GPIO edge detectors produce pulse requests; there is no separate GPIO
    // pending/ack register. Device pin state remains visible in DATA_IN.
    for (unsigned pin = 0; pin < (bank == GPIO2 ? 2U : 12U); ++pin)
        if (selected & BIT(pin))
            core.interrupts.sendInterrupt(ARM11, bank == GPIO2 ? 100 + pin * 2 : 104 + pin);
}

void Input::writeGpioData(GpioBank bank, uint16_t mask, uint16_t value) {
    mask &= gpioMask(bank);
    gpioOutputs[bank] = (gpioOutputs[bank] & ~mask) | (value & mask);
}

void Input::writeGpioDirection(GpioBank bank, uint16_t mask, uint16_t value) {
    mask &= gpioMask(bank);
    gpioDirections[bank] = (gpioDirections[bank] & ~mask) | (value & mask);
}

void Input::writeGpioEdge(GpioBank bank, uint16_t mask, uint16_t value) {
    mask &= gpioMask(bank);
    gpioEdges[bank] = (gpioEdges[bank] & ~mask) | (value & mask);
}

void Input::writeGpioEnable(GpioBank bank, uint16_t mask, uint16_t value) {
    mask &= gpioMask(bank);
    gpioEnables[bank] = (gpioEnables[bank] & ~mask) | (value & mask);
}

void Input::writeGpioFixedOutput(unsigned i, uint16_t mask, uint16_t value) {
    mask &= 1;
    gpioFixedOutputs[i] = (gpioFixedOutputs[i] & ~mask) | (value & mask);
}

void Input::pressKey(int key) {
    // Clear key bits to indicate presses
    if (key < 12)
        hidPad &= ~BIT(key);
}

void Input::releaseKey(int key) {
    // Set key bits to indicate releases
    if (key < 12)
        hidPad |= BIT(key);
}

void Input::pressScreen(int x, int y) {
    // Set the touch state to active, with coordinates converted to 12-bit
    hostTouchX = x; hostTouchY = y; hostTouch = true;
    if (scriptTouch) return;
    touchX = std::min(0xFFF, std::max(0, x * 0xFFF / 320));
    touchY = std::min(0xFFF, std::max(0, y * 0xFFF / 240));
    touchActive = true;
}

void Input::releaseScreen() {
    // Set the touch state to inactive and reset coordinates
    hostTouch = false;
    if (scriptTouch) return;
    touchX = touchY = 0xFFF;
    touchActive = false;
}

void Input::setLStick(int x, int y) {
    // Set the left stick coordinates, converting them to unsigned
    hostStickX = x; hostStickY = y;
    if (scriptStick) return;
    stickLX = std::min(0xFFF, std::max(0, x + 0x7FF));
    stickLY = std::min(0xFFF, std::max(0, y + 0x7FF));
}

void Input::pressHome() {
    // Set a bit to request a home button press
    if (!hostHome && !scriptHome) homeState |= BIT(0);
    hostHome = true;
}

void Input::releaseHome() {
    // Set a bit to request a home button release
    if (hostHome && !scriptHome) homeState |= BIT(1);
    hostHome = false;
}

void Input::setScriptTouch(int x, int y, bool active) {
    scriptTouch = active;
    if (active) {
        touchX = x * 0xFFF / 320; touchY = y * 0xFFF / 240; touchActive = true;
    } else if (hostTouch) pressScreen(hostTouchX, hostTouchY);
    else releaseScreen();
}

void Input::setScriptStick(int x, int y, bool active) {
    scriptStick = active;
    if (active) { stickLX = x + 0x7FF; stickLY = y + 0x7FF; }
    else setLStick(hostStickX, hostStickY);
}

void Input::setScriptHome(bool pressed) {
    if (scriptHome != pressed && !hostHome) homeState |= BIT(pressed ? 0 : 1);
    scriptHome = pressed;
}

void Input::setScriptPower(bool pressed) {
    if (scriptPower == pressed) return;
    scriptPower = pressed;
    if (pressed) {
        // MCU firmware samples at approximately 125 Hz: press after 27 ticks,
        // held after 375 ticks. Use master cycles, independent of CPU speed.
        core.schedule(INPUT_POWER_PRESS, (268111856ULL * 27 + 124) / 125);
        core.schedule(INPUT_POWER_HOLD, 268111856ULL * 3);
    } else {
        core.cancel(INPUT_POWER_PRESS);
        core.cancel(INPUT_POWER_HOLD);
    }
}

void Input::powerPress() {
    if (scriptPower) core.i2c.mcuInterrupt(BIT(0));
}

void Input::powerHold() {
    if (scriptPower) core.i2c.mcuInterrupt(BIT(1));
}

void Input::clearScriptInput() {
    scriptKeys = 0; setScriptTouch(0, 0, false);
    setScriptStick(0, 0, false); setScriptHome(false); setScriptPower(false);
}

HostInputState Input::saveHost() const {
    // Collect the input currently held by the user or a script
    HostInputState state;
    state.homeState = homeState;
    state.hidPad = hidPad;
    state.scriptKeys = scriptKeys;
    state.hostHome = hostHome;
    state.scriptHome = scriptHome;
    state.scriptPower = scriptPower;
    state.scriptTouch = scriptTouch;
    state.scriptStick = scriptStick;
    state.hostTouch = hostTouch;
    state.touchActive = touchActive;
    state.hostTouchX = hostTouchX;
    state.hostTouchY = hostTouchY;
    state.hostStickX = hostStickX;
    state.hostStickY = hostStickY;
    state.stickLX = stickLX;
    state.stickLY = stickLY;
    state.touchX = touchX;
    state.touchY = touchY;
    return state;
}

void Input::restoreHost(const HostInputState &state) {
    // Resume held input without replaying presses; a POWER button that stays
    // down across a reboot raises no new MCU events until it is released
    homeState = state.homeState;
    hidPad = state.hidPad;
    scriptKeys = state.scriptKeys;
    hostHome = state.hostHome;
    scriptHome = state.scriptHome;
    scriptPower = state.scriptPower;
    scriptTouch = state.scriptTouch;
    scriptStick = state.scriptStick;
    hostTouch = state.hostTouch;
    touchActive = state.touchActive;
    hostTouchX = state.hostTouchX;
    hostTouchY = state.hostTouchY;
    hostStickX = state.hostStickX;
    hostStickY = state.hostStickY;
    stickLX = state.stickLX;
    stickLY = state.stickLY;
    touchX = state.touchX;
    touchY = state.touchY;
}

void Input::updateHome() {
    // Trigger MCU interrupts for home button presses and releases
    for (int i = 0; i < 2; i++) {
        if (~homeState & BIT(i)) continue;
        core.i2c.mcuInterrupt(BIT(2 + i));
        homeState &= ~BIT(i);
    }
}

uint8_t Input::spiTransfer(uint8_t value) {
    // End an SPI bus 1 transfer and trigger an interrupt when its length is reached
    if (--spiCount == 0) {
        spiFifoCnt &= ~BIT(15);
        if (spiFifoIntMask & BIT(0)) {
            spiFifoIntStat |= BIT(0);
            core.interrupts.sendInterrupt(ARM11, 0x57);
        }
    }

    // Catch SPI accesses with unknown devices
    if (uint8_t dev = (spiFifoCnt >> 6) & 0x3) {
        LOG_WARN("Accessing SPI bus 1 with unknown device: 0x%X\n", dev);
        return 0;
    }

    // Set the index byte on first write, and the page byte on index zero
    if (++spiTotal == 1) {
        spiIndex = value;
        return 0;
    }
    else if (spiIndex == 0) {
        spiPage = value;
        return 0;
    }

    // Handle SPI bus 1 accesses based on the page and index bytes
    switch ((spiPage << 8) | spiIndex) {
    case 0x674C: // Touchscreen control write (page 103, register 38)
        codecTouchControl = value & BIT(7);
        return 0;

    case 0x674D: // Touchscreen control/status read
        // Bit 7 retains the software enable, not pen state. Samples are
        // supplied synchronously, so bit 1 (data unavailable) stays clear.
        return codecTouchControl;

    case 0xFB03: // Touch/stick data
        // Five big-endian samples per touch axis, followed by eight per stick
        // axis. Bit 12 indicates pen up on every touch sample. Saturate noise
        // within 12 bits so a held pen at full scale cannot look released.
        if (spiTotal <= 21) {
            uint16_t sample = std::min(0xFFF, int(spiTotal <= 11 ? touchX : touchY) + int((spiTotal >> 1) & 1));
            sample |= touchActive ? 0 : BIT(12);
            return sample >> ((~spiTotal & 1) * 8);
        }
        if (spiTotal <= 37) return stickLY >> ((~spiTotal & 0x1) * 8);
        if (spiTotal <= 53) return stickLX >> ((~spiTotal & 0x1) * 8);
        return 0;

    default:
        // Catch SPI bus 1 accesses with unknown registers
        LOG_WARN("Accessing unknown SPI bus 1 register: 0x%X:0x%X\n", spiPage, spiIndex);
        return 0;
    }
}

uint32_t Input::readSpiFifoData() {
    // Read up to 4 bytes from SPI bus 1 if transferring in the read direction
    uint32_t value = 0;
    if ((spiFifoCnt & 0xA000) == 0x8000 && spiFifoSelect)
        for (int i = 0; i < 32 && spiCount; i += 8)
            value |= (spiTransfer(0) << i);
    return value;
}

void Input::writeSpiFifoCnt(uint32_t mask, uint32_t value) {
    // Write to the SPIBUS1_FIFO_CNT register
    mask &= 0xB0C7;
    uint32_t old = spiFifoCnt;
    spiFifoCnt = (spiFifoCnt & ~mask) | (value & mask);

    // Reload SPI bus 1 transfer length and chip select if the start bit was newly set
    if (!(~old & spiFifoCnt & BIT(15))) return;
    spiCount = spiFifoBlklen;
    spiFifoSelect |= BIT(0);
}

void Input::writeSpiFifoSelect(uint32_t mask, uint32_t value) {
    // Write to the SPIBUS1_FIFO_SELECT register
    mask &= 0x1;
    spiFifoSelect = (spiFifoSelect & ~mask) | (value & mask);

    // Reset SPI bus 1 transfer state when the chip is deselected
    if (!spiFifoSelect)
        spiTotal = 0;
}

void Input::writeSpiFifoBlklen(uint32_t mask, uint32_t value) {
    // Write to the SPIBUS1_FIFO_BLKLEN register
    mask &= 0x1FFFFF;
    spiFifoBlklen = (spiFifoBlklen & ~mask) | (value & mask);
}

void Input::writeSpiFifoData(uint32_t mask, uint32_t value) {
    // Write up to 4 bytes to SPI bus 1 if transferring in the write direction
    if ((spiFifoCnt & 0xA000) == 0xA000 && spiFifoSelect)
        for (int i = 0; i < 32 && spiCount; i += 8)
            spiTransfer((value & mask) >> i);
}

void Input::writeSpiFifoIntMask(uint32_t mask, uint32_t value) {
    // Write to the SPIBUS1_FIFO_INT_MASK register
    mask &= 0xF;
    spiFifoIntMask = (spiFifoIntMask & ~mask) | (value & mask);
}

void Input::writeSpiFifoIntStat(uint32_t mask, uint32_t value) {
    // Acknowledge bits in the SPIBUS1_FIFO_INT_STAT register
    spiFifoIntStat &= ~(value & mask);
}
