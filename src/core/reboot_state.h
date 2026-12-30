#pragma once

#include <cstdint>
#include <vector>

// Host-side input is held by the user, not by the console, so it outlives a reboot.
struct HostInputState {
    uint8_t homeState = 0;
    uint16_t hidPad = 0xFFF, scriptKeys = 0;
    bool hostHome = false, scriptHome = false, scriptPower = false;
    bool scriptTouch = false, scriptStick = false, hostTouch = false, touchActive = false;
    int hostTouchX = 0, hostTouchY = 0, hostStickX = 0, hostStickY = 0;
    uint16_t stickLX = 0x7FF, stickLY = 0x7FF, touchX = 0xFFF, touchY = 0xFFF;
};

// Everything a guest-requested MCU reboot carries into the replacement core.
// State not listed here is reset by construction. Empty RAM starts cleared.
struct RebootState {
    std::vector<uint8_t> arm9Ram, vram, vramExt, dspWram, axiWram, fcram, fcramExt;
    std::vector<uint8_t> itcm, dtcm, mcuRam;
    bool mcuRamDirty = false;
    uint32_t bootenv = 0;
    uint64_t frameCounter = 0, elapsedCycles = 0;
    HostInputState input;
};
