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

template uint8_t Memory::readFallback(CpuId, uint32_t);
template uint16_t Memory::readFallback(CpuId, uint32_t);
template uint32_t Memory::readFallback(CpuId, uint32_t);
template void Memory::writeFallback(CpuId, uint32_t, uint8_t);
template void Memory::writeFallback(CpuId, uint32_t, uint16_t);
template void Memory::writeFallback(CpuId, uint32_t, uint32_t);

Memory::~Memory() {
    // Free extended FCRAM and VRAM
    delete[] fcramExt;
    delete[] vramExt;
}

bool Memory::init() {
    // Allocate extended FCRAM and VRAM if running in new 3DS mode
    if (core.n3dsMode) {
        fcramExt = new uint8_t[0x8000000];
        memset(fcramExt, 0, 0x8000000);
        vramExt = new uint8_t[0x400000];
        memset(vramExt, 0, 0x400000);
    }

    // Initialize the memory maps
    updateMap(false, 0x0, 0xFFFFFFFF);
    updateMap(true, 0x0, 0xFFFFFFFF);

    // Try to load the ARM11 boot ROM
    FILE *file = fopen(core.bootConfig.boot11.c_str(), "rb");
    if (!file) return false;
    fread(boot11, sizeof(uint8_t), 0x10000, file);
    fclose(file);

    // Try to load the ARM9 boot ROM
    file = fopen(core.bootConfig.boot9.c_str(), "rb");
    if (!file) return false;
    fread(boot9, sizeof(uint8_t), 0x10000, file);
    fclose(file);
    return true;
}

void Memory::reset() {
    // Reset relevant state for a system reboot
    LOG_INFO("Performing system reboot with BOOTENV 0x%X\n", cfg9Bootenv);
    memset(cfg11Wram32kCode, 0, sizeof(cfg11Wram32kCode));
    memset(cfg11Wram32kData, 0, sizeof(cfg11Wram32kData));
    cfg11BrOverlayCnt = cfg11BrOverlayVal = cfg11MpCnt = 0;
    cfg9Sysprot9 = cfg9Sysprot11 = cfg9Extmemcnt9 = 0;
    updateMap(false, 0x0, 0xFFFFFFFF);
    updateMap(true, 0x0, 0xFFFFFFFF);
}

void Memory::saveState(RebootState &state, bool keepFcram) const {
    // Internal RAM keeps its contents while the SoC is held in reset
    state.arm9Ram.assign(arm9Ram, arm9Ram + sizeof(arm9Ram));
    state.vram.assign(vram, vram + sizeof(vram));
    state.dspWram.assign(dspWram, dspWram + sizeof(dspWram));
    state.axiWram.assign(axiWram, axiWram + sizeof(axiWram));
    if (vramExt) state.vramExt.assign(vramExt, vramExt + 0x400000);
    if (keepFcram) {
        state.fcram.assign(fcram, fcram + sizeof(fcram));
        if (fcramExt) state.fcramExt.assign(fcramExt, fcramExt + 0x8000000);
    }
    state.bootenv = cfg9Bootenv;
}

void Memory::restoreState(const RebootState &state) {
    // Copy retained RAM into a newly-constructed core of the same model
    std::copy(state.arm9Ram.begin(), state.arm9Ram.end(), arm9Ram);
    std::copy(state.vram.begin(), state.vram.end(), vram);
    std::copy(state.dspWram.begin(), state.dspWram.end(), dspWram);
    std::copy(state.axiWram.begin(), state.axiWram.end(), axiWram);
    std::copy(state.fcram.begin(), state.fcram.end(), fcram);
    if (vramExt) std::copy(state.vramExt.begin(), state.vramExt.end(), vramExt);
    if (fcramExt) std::copy(state.fcramExt.begin(), state.fcramExt.end(), fcramExt);
    cfg9Bootenv = state.bootenv;
}

void Memory::resetFcram() {
    // Clear FCRAM once GPU work is done, and drop textures cached from it
    core.gpu.syncRender();
    memset(fcram, 0, sizeof(fcram));
    invalidateRange(0x20000000, 0, sizeof(fcram));
    if (!fcramExt) return;
    memset(fcramExt, 0, 0x8000000);
    invalidateRange(0x28000000, 0, 0x8000000);
}

void Memory::loadOtp(const uint32_t *data) {
    // Load encrypted OTP data from a file
    memcpy(otpEncrypted, data, sizeof(otpEncrypted));

    // Use OTP data to seed the PRNG registers
    for (int i = 0; i < 0x10; i++) {
        prngSource[0] ^= otpEncrypted[0x00 + i];
        prngSource[1] ^= otpEncrypted[0x10 + i];
        prngSource[2] ^= otpEncrypted[0x20 + i];
    }
}

void Memory::updateMap(bool arm9, uint32_t start, uint32_t end) {
    // Update the ARM9 or ARM11 physical memory map with 4KB pages
    bool extend = (core.interrupts.readCfg11MpClkcnt() & 0x70000);
    for (uint64_t address = start; address <= end; address += 0x1000) {
        // Look up and reset pointers for the current address
        MemMap &map = (arm9 ? memMap9 : memMap11)[address >> 12];
        map.read = map.write = nullptr;

        // Map DSP WRAM based on the code and data 32KB block registers
        if (address >= 0x1FF00000 && address < 0x1FF80000) { // 512KB area
            uint8_t slot = (address >> 15) & 0x7;
            if (address < 0x1FF40000) { // 256KB code
                for (int i = 0; i < 8; i++) {
                    if (!(cfg11Wram32kCode[i] & BIT(7)) || ((cfg11Wram32kCode[i] >> 2) & 0x7) != slot) continue;
                    map.read = map.write = &dspWram[(i << 15) | (address & 0x7FFF)];
                    break;
                }
            }
            else { // 256KB data
                for (int i = 0; i < 8; i++) {
                    if (!(cfg11Wram32kData[i] & BIT(7)) || ((cfg11Wram32kData[i] >> 2) & 0x7) != slot) continue;
                    map.read = map.write = &dspWram[(i << 15) | (address & 0x47FFF)];
                    break;
                }
            }
            continue;
        }

        // Set a pointer to readable memory if it exists at the current address
        if (arm9 && address >= 0x8000000 && address < (cfg9Extmemcnt9 ? 0x8180000 : 0x8100000))
            map.read = &arm9Ram[address & 0x1FFFFF]; // 1.5MB ARM9 internal RAM
        else if (address >= 0x18000000 && address < 0x18600000)
            map.read = &vram[address & 0x7FFFFF]; // 6MB VRAM
        else if (!arm9 && (cfg11MpCnt & BIT(0)) && address >= 0x1F000000 && address < 0x1F400000)
            map.read = &vramExt[address & 0x3FFFFF]; // 4MB extended VRAM
        else if (address >= 0x1FF80000 && address < 0x20000000)
            map.read = &axiWram[address & 0x7FFFF]; // 512KB AXI WRAM
        else if (address >= 0x20000000 && address < 0x28000000)
            map.read = &fcram[address & 0x7FFFFFF]; // 128MB FCRAM
        else if (extend && address >= 0x28000000 && address < 0x30000000)
            map.read = &fcramExt[address & 0x7FFFFFF]; // 128MB extended FCRAM
        else if (!arm9 && (address < 0x20000 || address >= 0xFFFF0000) && (!cfg11BrOverlayCnt || (address & 0xF000)))
            map.read = &(((cfg9Sysprot11 & BIT(0)) && (address & 0x8000)) ? empty : boot11)[address & 0xFFFF]; // 64KB ARM11 boot ROM
        else if (arm9 && address >= 0xFFFF0000)
            map.read = &(((cfg9Sysprot9 & BIT(0)) && (address & 0x8000)) ? empty : boot9)[address & 0xFFFF]; // 64KB ARM9 boot ROM

        // Set a pointer to writable memory if it exists at the current address
        if (arm9 && address >= 0x8000000 && address < (cfg9Extmemcnt9 ? 0x8180000 : 0x8100000))
            map.write = &arm9Ram[address & 0x1FFFFF]; // 1.5MB ARM9 internal RAM
        else if (address >= 0x18000000 && address < 0x18600000)
            map.write = &vram[address & 0x7FFFFF]; // 6MB VRAM
        else if (!arm9 && (cfg11MpCnt & BIT(0)) && address >= 0x1F000000 && address < 0x1F400000)
            map.write = &vramExt[address & 0x3FFFFF]; // 4MB extended VRAM
        else if (address >= 0x1FF80000 && address < 0x20000000)
            map.write = &axiWram[address & 0x7FFFF]; // 512KB AXI WRAM
        else if (address >= 0x20000000 && address < 0x28000000)
            map.write = &fcram[address & 0x7FFFFFF]; // 128MB FCRAM
        else if (extend && address >= 0x28000000 && address < 0x30000000)
            map.write = &fcramExt[address & 0x7FFFFFF]; // 128MB extended FCRAM

        // Use a hack to work around boot9strap 1.4's uninitialized stack
        // TODO: fix this properly (it works on hardware)
        else if (!arm9 && address >= 0xFFFFF000)
            map.write = &empty[address & 0xFFFF];
    }

    // Update the virtual memory maps as well
    if (arm9) return core.cp15.updateMap9(start, end);
    for (int i = 0; i < MAX_CPUS - 1; i++)
        core.cp15.mmuInvalidate(CpuId(i));
}

uint32_t Memory::decodeBusFault(CpuId id, uint32_t address, unsigned width, bool write, bool instruction) {
    // Decode documented physical bus windows, independently of implemented host
    // pointers/registers. AXI routes an address with no slave to DECERR.
    uint64_t end = uint64_t(address) + width;
    auto overlaps = [&](uint32_t lo, uint32_t hi) { return address < hi && end > lo; };
    if (id != ARM9) {
        if (overlaps(0x10000000,0x10100000)) return 8; // ARM9-private register bus.
        if (!instruction && address < 0x1000) {
            cfg11NullpageCnt |= BIT(16);
            if (cfg11NullpageCnt & 1) return 0x1008; // Console's ExT qualifier for the null-page slave.
        }
        if (overlaps(0x17E00B00, 0x17E01000)) return 8; // MPCore reserved: DECERR.
        if (overlaps(0x10400000, 0x10420000)) {
            if (!write && end > 0x10404000) return 8; // Write-only GPU mirrors.
            uint32_t offset = (address - 0x10400000) & 0x3FFF;
            if ((offset < 0xC00 && uint64_t(offset) + width > 0x800) ||
                (offset < 0x4000 && uint64_t(offset) + width > 0x2000)) return 8;
        }
        if (overlaps(0x17E10000, 0x17E11000) &&
            (!(core.interrupts.readCfg11MpClkcnt() & 0x70000) || (!instruction && !write && width != 4))) return 8;
        if (overlaps(0x1F000000, 0x1F400000) && !(cfg11MpCnt & 1)) return 8;
    }
    if (!write && overlaps(0x10310000, 0x10312000)) return 8; // CDMA-only capture FIFOs.
    if (overlaps(0x1FF00000, 0x1FF80000)) {
        const auto& map = (id == ARM9 ? memMap9 : memMap11)[address >> 12];
        if (!(write ? map.write : map.read)) return 8; // No enabled DSP bank supplies this slot.
    }
    if (overlaps(0x28000000, 0x30000000) && !(core.interrupts.readCfg11MpClkcnt() & 0x70000)) return 8;
    if (id == ARM9 && overlaps(0x08100000, 0x08180000) && !cfg9Extmemcnt9) return 8;
    if (id == ARM9 && overlaps(0x10200000,0x18000000)) return 8; // ARM11-only register bus.

    auto contains = [&](uint32_t lo, uint64_t hi) { return address >= lo && end <= hi; };
    if (contains(0x10000000,0x18000000)) return 0; // I/O aperture; register coverage is separate.
    if (id != ARM9 && contains(0,0x20000)) return 0; // Boot11 and its low mirror/overlay.
    if (id == ARM9 && contains(0x08000000,0x08180000)) return 0;
    if (contains(0x18000000,0x18600000)) return 0; // VRAM.
    if (id != ARM9 && contains(0x1F000000,0x1F400000)) return 0;
    if (contains(0x1FF00000,0x30000000)) return 0; // DSP/AXI WRAM and FCRAM, including gated regions above.
    if (contains(0xFFFF0000,UINT64_C(0x100000000))) return 0; // High boot-ROM mirror.
    // TCM overlays are selected before this external-bus decoder. With no
    // enabled overlay or physical slave, even an MPU-permitted access fails.
    return 8;
}

void Memory::writeCfg11NullpageCnt(uint32_t mask, uint32_t value) {
    cfg11NullpageCnt = (cfg11NullpageCnt & ~(mask & 1)) | (value & mask & 1);
    // Access flag is W0C: software can clear, but cannot manufacture an access.
    if ((mask & BIT(16)) && !(value & BIT(16))) cfg11NullpageCnt &= ~BIT(16);
}

template <typename T> T Memory::readFallback(CpuId id, uint32_t address) {
    // Forward a read to I/O registers if within range
    if (address >= 0x10000000 && address < 0x18000000)
        return ioRead<T>(id, address);

    // Handle the ARM11 bootrom overlay if reads to it have fallen through
    if (id != ARM9 && (address < 0x20000 || address >= 0xFFFF0000))
        return (address == *core.arms[id].registers[15]) ? 0xE59FF018 : cfg11BrOverlayVal;

    // Catch reads from unmapped memory
    if (id == ARM9)
        LOG_CRIT("Unmapped ARM9 memory read: 0x%X\n", address);
    else
        LOG_CRIT("Unmapped ARM11 core %d memory read: 0x%X\n", id, address);
    return 0;
}

template <typename T> void Memory::writeFallback(CpuId id, uint32_t address, T value) {
    // Forward a write to I/O registers if within range
    if (address >= 0x10000000 && address < 0x18000000)
        return ioWrite<T>(id, address, value);

    // Catch writes to unmapped memory
    if (id == ARM9)
        LOG_CRIT("Unmapped ARM9 memory write: 0x%X\n", address);
    else
        LOG_CRIT("Unmapped ARM11 core %d memory write: 0x%X\n", id, address);
}

uint8_t Memory::readCfg9Unitinfo() {
    // Read the unit type, which needs to be changed for development systems
    return core.bootConfig.unitType;
}

uint32_t Memory::readPrngSource(int i) {
    // Use a made-up pseudo-random formula to adjust PRNG registers in a reproducible way
    // TODO: figure out what formula they actually use
    if (i < 2) prngSource[i] = (((prngSource[i] >> 2) + 0x800000) ^ ((prngSource[i] << 3) - (i + 1))) * 3;
    return prngSource[i];
}

uint32_t Memory::readOtpEncrypted(int i) {
    // Read encrypted OTP data if it's not disabled
    return (cfg9Sysprot9 & BIT(1)) ? 0 : otpEncrypted[i];
}

void Memory::writeCfg11Wram32kCode(int i, uint8_t value) {
    // Write to one of the CFG11_WRAM_32K_CODE registers
    // TODO: handle the ARM-only bit
    cfg11Wram32kCode[i] = (value & 0x9D);
    if (value & BIT(7))
        LOG_INFO("Remapping DSP WRAM code block %d to slot %d\n", i, (value >> 2) & 0x7);
    else
        LOG_INFO("Unmapping DSP WRAM code block %d\n", i);

    // Update the ARM11 and ARM9 memory maps in DSP code regions
    updateMap(false, 0x1FF00000, 0x1FF3FFFF);
    updateMap(true, 0x1FF00000, 0x1FF3FFFF);
}

void Memory::writeCfg11Wram32kData(int i, uint8_t value) {
    // Write to one of the CFG11_WRAM_32K_DATA registers
    // TODO: handle the ARM-only bit
    cfg11Wram32kData[i] = (value & 0x9D);
    if (value & BIT(7))
        LOG_INFO("Remapping DSP WRAM data block %d to slot %d\n", i, (value >> 2) & 0x7);
    else
        LOG_INFO("Unmapping DSP WRAM data block %d\n", i);

    // Update the ARM11 and ARM9 memory maps in DSP data regions
    updateMap(false, 0x1FF40000, 0x1FF7FFFF);
    updateMap(true, 0x1FF40000, 0x1FF7FFFF);
}

void Memory::writeCfg11CdmaPeripherals(uint32_t mask, uint32_t value) {
    if (!core.n3dsMode) return;
    mask &= 0x3FFFF;
    uint32_t next = (cfg11CdmaPeripherals & ~mask) | (value & mask);
    if (next == cfg11CdmaPeripherals) return;
    cfg11CdmaPeripherals = next;
    // The producer's physical readiness is unchanged. Reconsider waiting
    // channels on both sides of the request mux, including already-high DRQs.
    core.cdmas[CDMA0].updateDrqRouting();
    core.cdmas[CDMA1].updateDrqRouting();
}

void Memory::writeCfg11BrOverlayCnt(uint32_t mask, uint32_t value) {
    // Write to the CFG11_BR_OVERLAY_CNT register
    if (!core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x1;
    cfg11BrOverlayCnt = (cfg11BrOverlayCnt & ~mask) | (value & mask);

    // Update the ARM11 memory map in affected regions
    updateMap(false, 0x0, 0xFFF);
    updateMap(false, 0x10000, 0x10FFF);
    updateMap(false, 0xFFFF0000, 0xFFFF0FFF);
}

void Memory::writeCfg11BrOverlayVal(uint32_t mask, uint32_t value) {
    // Write to the CFG11_BR_OVERLAY_VAL register
    if (!core.n3dsMode) return; // N3DS-exclusive
    cfg11BrOverlayVal = (cfg11BrOverlayVal & ~mask) | (value & mask);
}

void Memory::writeCfg11MpCnt(uint32_t mask, uint32_t value) {
    // Write to the CFG11_MP_CNT register
    if (!core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x101;
    cfg11MpCnt = (cfg11MpCnt & ~mask) | (value & mask);

    // Update the ARM11 memory map in affected regions
    updateMap(false, 0x1F000000, 0x1F3FFFFF);
}

void Memory::writeCfg9Sysprot9(uint8_t value) {
    // Set bits in the CFG9_SYSPROT9 register without clearing
    cfg9Sysprot9 |= (value & 0x3);

    // Update the ARM9 memory map in affected regions
    updateMap(true, 0xFFFF8000, 0xFFFFFFFF);
}

void Memory::writeCfg9Sysprot11(uint8_t value) {
    // Set bits in the CFG9_SYSPROT11 register without clearing
    cfg9Sysprot11 |= (value & 0x1);

    // Update the ARM11 memory map in affected regions
    updateMap(false, 0x8000, 0xFFFF);
    updateMap(false, 0x18000, 0x1FFFF);
    updateMap(false, 0xFFFF8000, 0xFFFFFFFF);
}

void Memory::writeCfg9Extmemcnt9(uint32_t mask, uint32_t value) {
    // Write to the CFG9_EXTMEMCNT9 register
    if (!core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x1;
    cfg9Extmemcnt9 = (cfg9Extmemcnt9 & ~mask) | (value & mask);

    // Update the ARM9 memory map in affected regions
    updateMap(true, 0x8100000, 0x817FFFF);
}

void Memory::writeCfg9Bootenv(uint32_t mask, uint32_t value) {
    // Write to the CFG9_BOOTENV register
    cfg9Bootenv = (cfg9Bootenv & ~mask) | (value & mask);
}

void Memory::invalidateRange(uint32_t base, uint32_t offset, uint32_t length) {
    if (!length) return;
    // Only ARM11 physical tags are consumed by the GPU texture cache.
    if (base == 0x1FF00000) {
        uintptr_t begin = reinterpret_cast<uintptr_t>(dspWram + offset);
        uintptr_t end = begin + length;
        // DSP WRAM has configurable aliases in this 512 KiB window.
        for (unsigned page = 0x1FF00; page < 0x1FF80; ++page) {
            uintptr_t mapped = reinterpret_cast<uintptr_t>(memMap11[page].write);
            if (mapped && mapped < end && mapped + 0x1000 > begin) ++memMap11[page].tag;
        }
        return;
    }
    uint64_t begin = uint64_t(base) + offset;
    uint64_t end = begin + length - 1;
    for (uint64_t page = begin >> 12; page <= end >> 12; ++page) ++memMap11[page].tag;
}
