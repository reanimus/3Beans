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
#include <chrono>
#include <functional>
#include <vector>
#include <set>
#include <tuple>
#include <stdexcept>
#include <cstring>

#include "defines.h"
#include "settings.h"
#include "boot_config.h"
#include "reboot_state.h"
#include "arm/arm_interp.h"
#include "arm/cp15.h"
#include "arm/interrupts.h"
#include "arm/timers.h"
#include "arm/vfp11_interp.h"
#include "convert/aes.h"
#include "convert/rsa.h"
#include "convert/sha.h"
#include "convert/y2r.h"
#include "dsp/csnd.h"
#include "dsp/dsp_hle.h"
#include "dsp/dsp_lle.h"
#include "dsp/teak_interp.h"
#include "gpu/gpu.h"
#include "gpu/pdc.h"
#include "io/cartridge.h"
#include "io/i2c.h"
#include "io/input.h"
#include "io/legacy.h"
#include "io/pxi.h"
#include "io/sd_mmc.h"
#include "io/wifi.h"
#include "memory/cdma.h"
#include "memory/memory.h"
#include "memory/ndma.h"

struct UnknownRegisterError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

enum CoreError {
    ERROR_BOOTROM
};

enum Task {
    RESET_CYCLES,
    END_FRAME,
    REBOOT_SYSTEM,
    UPDATE_RUN_FUNC,
    ARM_STOP_CYCLES,
    TEAK_STOP_CYCLES,
    ARM11A_INTERRUPT,
    ARM11B_INTERRUPT,
    ARM11C_INTERRUPT,
    ARM11D_INTERRUPT,
    ARM9_INTERRUPT,
    TEAK_INTERRUPT0,
    TEAK_INTERRUPT1,
    TEAK_INTERRUPT2,
    TEAK_INTERRUPT3,
    TMR11A_UNDERFLOW0,
    TMR11A_UNDERFLOW1,
    TMR11B_UNDERFLOW0,
    TMR11B_UNDERFLOW1,
    TMR11C_UNDERFLOW0,
    TMR11C_UNDERFLOW1,
    TMR11D_UNDERFLOW0,
    TMR11D_UNDERFLOW1,
    TMR9_OVERFLOW0,
    TMR9_OVERFLOW1,
    TMR9_OVERFLOW2,
    TMR9_OVERFLOW3,
    DSP_UNDERFLOW0,
    DSP_UNDERFLOW1,
    DSP_UNSIGNAL0,
    DSP_UNSIGNAL1,
    DSP_SEND_AUDIO,
    DSP_HLE_UPDATE,
    AES_UPDATE,
    CDMA0_UPDATE,
    CDMA1_UPDATE,
    XDMA_UPDATE,
    NDMA_UPDATE,
    SHA0_UPDATE,
    SHA1_UPDATE,
    Y2R0_UPDATE,
    Y2R1_UPDATE,
    GPU_END_FILL0,
    GPU_END_FILL1,
    GPU_END_COPY,
    CSND_SAMPLE,
    SDMMC0_READ_BLOCK,
    SDMMC1_READ_BLOCK,
    SDMMC0_WRITE_BLOCK,
    SDMMC1_WRITE_BLOCK,
    SDMMC0_CARD_DETECT,
    SDMMC1_CARD_DETECT,
    WIFI_READ_BLOCK,
    WIFI_WRITE_BLOCK,
    NTR_WORD_READY,
    CTR_WORD_READY,
    INPUT_POWER_PRESS,
    INPUT_POWER_HOLD,
    PDC0_END_VBLANK,
    PDC1_END_VBLANK,
    LEGACY0_UPDATE,
    LEGACY1_UPDATE,
    MAX_TASKS
};

struct Event {
    std::function<void()> *task;
    uint64_t cycles;

    Event(std::function<void()> *task, uint64_t cycles): task(task), cycles(cycles) {}
    bool operator<(const Event &event) const { return cycles < event.cycles; }
};

class Core {
public:
    const BootConfig bootConfig;
    uint64_t frameCounter = 0;
    uint64_t elapsedCycles = 0;
    // Execution hooks are called only by the emulation thread.
    std::function<bool(CpuId)> beforeInstruction;
    std::function<bool(CpuId)> afterInstruction;
    std::function<void(CpuId, uint32_t, unsigned, bool, uint32_t)> memoryAccess;
    std::function<void(const DmaAccess&)> dmaAccess;
    std::function<bool()> shouldYield;
    bool observingData = false;
    uint8_t watchReads = 0, watchWrites = 0;
    uint8_t beforeMask = 0, afterMask = 0;
    void setDebugging(bool enabled);
    void setCacheDiagnostics(bool enabled);
    uint32_t instructionAddress = 0;
    int schedulerCpu = 0;
    unsigned pollInstructions = 0;
    uint64_t currentCycle() const { return elapsedCycles + globalCycles; }
    template <typename T> T deviceRead(const char* engine, CpuId bus, uint32_t address) {
        T value = memory.read<T>(bus, address);
        if (cp15.cacheDiagnostics) cp15.diagnoseDeviceAccess(engine, bus, address, sizeof(T), false);
        return value;
    }
    template <typename T> void deviceWrite(const char* engine, CpuId bus, uint32_t address, T value) {
        memory.write<T>(bus, address, value);
        if (cp15.cacheDiagnostics) cp15.diagnoseDeviceAccess(engine, bus, address, sizeof(T), true);
    }
    template <typename T> T dmaRead(const char* engine, unsigned channel, CpuId cpu, uint32_t address,
                                  int prot = -1, unsigned cache = 0) {
        T value = cpu != ARM9 && Legacy::fifoAddress(address) &&
            (!std::strcmp(engine, "CDMA0") || !std::strcmp(engine, "CDMA1")) ?
            T(legacy.readFifo(address, sizeof(T))) : deviceRead<T>(engine, cpu, address);
        if (dmaAccess) dmaAccess({engine, channel, cpu, address, value, sizeof(T), false, currentCycle(),
            prot >= 0, uint8_t(prot >= 0 ? prot : 0), uint8_t(cache)});
        return value;
    }
    template <typename T> void dmaWrite(const char* engine, unsigned channel, CpuId cpu, uint32_t address, T value,
                                      int prot = -1, unsigned cache = 0) {
        deviceWrite<T>(engine, cpu, address, value);
        if (dmaAccess) dmaAccess({engine, channel, cpu, address, value, sizeof(T), true, currentCycle(),
            prot >= 0, uint8_t(prot >= 0 ? prot : 0), uint8_t(cache)});
    }

    int renderer() const { return (bootConfig.headless || bootConfig.forceSoftware) ? 0 : Settings::gpuRenderer; }
    int threadedRenderer() const { return (bootConfig.headless || diagnosticGpuSync) ? 0 : Settings::threadedGpu; }

    int fps = 0;
    bool n3dsMode = false;

    Aes aes;
    ArmInterp arms[MAX_CPUS];
    Cartridge cartridge;
    Cdma cdmas[MAX_DMAS];
    Cp15 cp15;
    Csnd csnd;
    Dsp *dsp = nullptr;
    Gpu gpu;
    I2c i2c;
    Input input;
    Interrupts interrupts;
    Legacy legacy;
    Memory memory;
    Ndma ndma;
    Pdc pdc;
    Pxi pxi;
    Rsa rsa;
    SdMmc sdMmcs[2];
    Sha shas[2];
    Timers timers;
    Vfp11Interp vfp11s[MAX_CPUS - 1];
    Wifi wifi;
    Y2r y2rs[2];

    std::atomic<bool> running{false};
    std::vector<Event> events;
    uint64_t globalCycles = 0;

    Core(std::string &cartPath, std::function<void()> *contextFunc = nullptr, const BootConfig &config = BootConfig(),
        const RebootState *retained = nullptr);
    ~Core();

    void runFrame() { (*runFunc)(*this); }
    // Collect what survives the pending MCU reboot request, and the
    // configuration of the hardware that should come back up.
    RebootState retainState();
    BootConfig rebootConfig() const;
    void schedule(Task task, uint64_t cycles);
    void cancel(Task task);
    void initDsp();
    void unknownRegister(const char* space, CpuId cpu, uint32_t address, unsigned width, bool write, uint32_t value = 0);

private:
    std::set<std::tuple<std::string, CpuId, uint32_t, unsigned, bool>> unknownRegisters;
    bool debugging = false;
    bool diagnosticGpuSync = false;
    std::function<void()> tasks[MAX_TASKS];
    void (*runFunc)(Core&) = &ArmInterp::runFrame<false, false>;
    int dspCurrent = 0;

    std::chrono::steady_clock::time_point lastFpsTime;
    int fpsCount = 0;

    void resetCycles();
    void endFrame();
    void rebootSystem();
    void updateRunFunc();
};
