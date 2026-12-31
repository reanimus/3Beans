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
#include <exception>
#include <map>
#include <vector>
#include "../defines.h"

class Core;

struct ArmMemoryFault: std::exception {
    uint32_t address, status;
    bool write;
    ArmMemoryFault(uint32_t address, uint32_t status, bool write = false):
        address(address), status(status), write(write) {}
    const char* what() const noexcept override { return "ARM virtual address translation failed"; }
};

struct MmuMap {
    uint8_t *read, *write;
    uint32_t *memTag;
    uint32_t addr, tag;
    uint32_t descriptor;
    uint16_t attributes;
    uint8_t fast; // FastAccess kinds that need no checks, if fastTag is current
    uint8_t policy; // Data cache policy of the page, resolved along with them
    uint32_t asidTag; // Generation of the ASID above its low 8 bits
    uint32_t fastTag;
};

struct TcmMap {
    uint8_t *read, *write;
    uint32_t *memTag;
};

class Cp15 {
public:
    struct CacheIssue {
        const char *kind, *engine;
        CpuId cpu, owner;
        uint32_t address, pc;
        unsigned width;
        uint64_t cycle;
    };
    bool cacheDiagnostics = false;
    std::vector<CacheIssue> takeCacheIssues();
    void diagnoseDeviceAccess(const char *engine, CpuId bus, uint32_t address, unsigned width, bool write);
    uint32_t exceptAddrs[MAX_CPUS] = {};

    Cp15(Core &core): core(core) {}
    void reset();
    bool coprocessorAllowed(CpuId id, unsigned number, bool user) const;
    bool smpEnabled(CpuId id) const { return id != ARM9 && (auxiliaryRegs[id] & BIT(5)); }
    bool legacyUnaligned(CpuId id) const { return id == ARM9 || !(ctrlRegs[id] & BIT(22)); }
    bool loadInterworking(CpuId id) const { return !(ctrlRegs[id] & BIT(15)); }
    uint8_t *getReadPtr(CpuId id, uint32_t address, bool instruction = true, unsigned width = 1);

    void mmuInvalidate(CpuId id);
    void stopDataCache();
    bool dataCacheStopped() const { return dataCacheOff; }
    void invalidateFast(CpuId id);
    void invalidateFast() { for (int i = 0; i < MAX_CPUS - 1; ++i) invalidateFast(CpuId(i)); }
    void recordFault(CpuId id, uint32_t address, uint32_t status, bool instruction, bool write = false);
    uint32_t exclusiveAddress(CpuId id, uint32_t address, bool write, ExclusivePolicy *policy = nullptr);
    void checkDoubleAlignment(CpuId id, uint32_t address, bool write);
    void checkNaturalAlignment(CpuId id, uint32_t address, unsigned size, bool write);
    void prefetchData(CpuId id, uint32_t address);
    void updateMap9(uint32_t start, uint32_t end);

    template <typename T> T readCode(CpuId id, uint32_t address);
    template <typename T> T read(CpuId id, uint32_t address, bool forceUser = false);
    template <typename T> void write(CpuId id, uint32_t address, T value, bool forceUser = false);

    uint32_t readReg(CpuId id, uint8_t cn, uint8_t cm, uint8_t cp, uint8_t opcode1 = 0);
    void writeReg(CpuId id, uint8_t cn, uint8_t cm, uint8_t cp, uint32_t value, uint8_t opcode1 = 0);
    void advancePmu(CpuId id, unsigned cycles) { if (pmu[id].control & 1) countPmu(id, cycles); }

private:
    friend class Core;
    friend class ScriptSession;
    void setCacheDiagnostics(bool enabled); // Core drains GPU work before changing this state.
    template <typename T> T readImpl(CpuId id, uint32_t address, bool forceUser, bool instruction = false);
    template <typename T> void writeImpl(CpuId id, uint32_t address, T value, bool forceUser);
    Core &core;

    struct Pmu {
        uint32_t control = 0, counter[3] = {}; // CCNT, PMN0, PMN1.
        unsigned divider = 0, enableDelay = 0;
    } pmu[4];
    void countPmu(CpuId id, unsigned cycles);

    struct CacheLine {
        uint8_t valid = 0, dirty = 0, stale = 0, coherent = 0;
        uint32_t physical = 0;
    };
    std::map<uintptr_t, CacheLine> cacheLines;
    std::vector<CacheIssue> cacheIssues;
    bool cacheOverflow = false;
    unsigned cachePolicy(CpuId id, uint32_t address, const MmuMap *mapping);
    unsigned cachePolicy11(CpuId id, uint32_t attributes) const;
    // ARM11 MPCore: 16 KiB PIPT, four ways, 32-byte lines (DDI0360F 1.2/7.2).
    // Tags are apart from the data so that lookups and snoops touch little memory.
    enum DataTag : uint32_t { LINE_VALID = 1, LINE_DIRTY = 2, LINE_COHERENT = 4 }; // Below the address
    uint32_t dataTags[4][128][4] = {};
    uint8_t dataLines[4][128][4][32] = {};
    uint8_t dataVictim[4][128] = {};
    bool dataCacheOff = false; // Accesses go straight to memory, with every line invalid
    uint8_t snoopPeers[4] = {}; // Other cores taking part in coherency
    void updateSnoopPeers();
    uint8_t *dataCacheAccess(CpuId id, uint32_t physical, uint8_t *memory, bool write, unsigned policy);
    void snoopDataLine(unsigned peer, unsigned set, uint32_t base, bool write);
    uint8_t *fillDataLine(CpuId id, uint32_t physical, bool write, unsigned policy);
    void cleanDataLine(unsigned id, unsigned set, unsigned way);
    void maintainDataCache(CpuId id, unsigned cm, unsigned cp, uint32_t physical);
    uint32_t memoryAttributes(CpuId id, const MmuMap &mapping) const;
    uint32_t defaultMemoryAttributes(CpuId id) const;
    void checkDataAlignment(CpuId id, uint32_t address, unsigned size, bool write);
    bool dataBusFault(CpuId id, uint32_t address, uint32_t status, uint32_t attributes, bool write);
    void diagnoseCpuAccess(CpuId id, uint32_t address, unsigned width, bool write);
    void diagnoseAccess(const char *engine, CpuId id, uint32_t physical, uint8_t *data,
                        unsigned width, bool write, unsigned policy);
    void cacheIssue(const char *kind, const char *engine, CpuId id, CpuId owner, uint32_t address, unsigned width);
    bool cacheMaintenance(CpuId id, unsigned cm, unsigned cp, uint32_t value);

    MmuMap mmuMaps[MAX_CPUS - 1][0x100000] = {};
    struct LockedTranslation {
        MmuMap mapping = {};
        uint32_t virtualBase = 0, physicalBase = 0, mask = 0;
    };
    LockedTranslation lockedTranslations[4][8];
    uint32_t lockdownRegs[4] = {};
    TcmMap tcmMap[0x100000] = {};

    uint32_t mmuTags[MAX_CPUS - 1] = { 1, 1, 1, 1 };
    uint32_t asidGenerations[MAX_CPUS - 1][0x100] = {};
    uint32_t asidTags[MAX_CPUS - 1] = {};
    uint32_t fastTags[MAX_CPUS - 1] = { 1, 1, 1, 1 };
    bool mmuEnables[MAX_CPUS - 1] = {};
    uint8_t itcm[0x8000] = {};
    uint8_t dtcm[0x4000] = {};

    bool dtcmRead = false, dtcmWrite = false;
    bool itcmRead = false, itcmWrite = false;
    uint32_t dtcmAddr = 0, dtcmSize = 0;
    uint32_t itcmSize = 0;

    uint32_t mpuRegions[8] = {};
    uint32_t mpuPermissions[2] = {}; // Data/instruction, expanded four-bit fields
    uint8_t mpuCacheable[2] = {};
    uint8_t mpuBufferable = 0;
    void checkMpu9(uint32_t address, bool write, bool instruction, bool forceUser);

    uint32_t ctrlRegs[MAX_CPUS] = { 0x54078, 0x54078, 0x54078, 0x54078, 0x78 };
    uint32_t primaryRemap[4] = {0x98AA4, 0x98AA4, 0x98AA4, 0x98AA4};
    uint32_t normalRemap[4] = {0x44E048E0, 0x44E048E0, 0x44E048E0, 0x44E048E0};
    uint32_t dataCacheLockdown[4] = {}; // Four way-lock bits; upper bits read as ones.
    uint32_t auxiliaryRegs[4] = {0xF, 0xF, 0xF, 0xF};
    uint32_t coprocessorAccess[MAX_CPUS - 1] = {};
    uint32_t domainRegs[MAX_CPUS - 1] = {};
    uint32_t contextIdRegs[MAX_CPUS - 1] = {};
    uint32_t fcseRegs[MAX_CPUS - 1] = {};
    uint32_t tlbBase0Regs[MAX_CPUS - 1] = {};
    uint32_t tlbBase1Regs[MAX_CPUS - 1] = {};
    uint32_t tlbCtrlRegs[MAX_CPUS - 1] = {};
    uint32_t physAddrRegs[MAX_CPUS - 1] = {};
    uint32_t dataFaultRegs[MAX_CPUS - 1] = {};
    uint32_t instructionFaultRegs[MAX_CPUS - 1] = {};
    uint32_t faultAddressRegs[MAX_CPUS - 1] = {};
    uint32_t watchFaultAddressRegs[MAX_CPUS - 1] = {};
    uint32_t threadIdRegs[MAX_CPUS - 1][3] = {};
    uint32_t dtcmReg = 0;
    uint32_t itcmReg = 0;
    uint32_t processId9 = 0;

    uint32_t modifiedAddress(CpuId id, uint32_t address) const;
    uint32_t mmuTranslate(CpuId id, uint32_t address, MmuMap *mapping = nullptr);
    void checkAccess(CpuId id, uint32_t address, const MmuMap &map, bool write, bool instruction, bool user);
    uint32_t currentAsidTag(CpuId id) const { return asidTags[id]; }
    void updateAsidTag(CpuId id) {
        uint8_t asid = contextIdRegs[id];
        asidTags[id] = (asidGenerations[id][asid] << 8) | asid;
    }
    bool mapValid(CpuId id, const MmuMap &map) const {
        // Global entries match every ASID
        return map.tag == mmuTags[id] && (!(map.attributes & BIT(7)) || map.asidTag == currentAsidTag(id));
    }

    // Accesses that a cached translation allows without any further checks. They are resolved
    // once per page, and again after a change to anything they depend on besides the entry.
    enum FastAccess : uint8_t {
        FAST_READ = BIT(0), FAST_WRITE = BIT(2), FAST_EXEC = BIT(4), // Shifted left by one for user mode
        FAST_ASID = BIT(7) // The entry only matches its own ASID
    };
    bool fastAccess(CpuId id, const MmuMap &map, unsigned kind) const {
        return map.fastTag == fastTags[id] && (map.fast & kind) &&
            (!(map.fast & FAST_ASID) || map.asidTag == currentAsidTag(id));
    }
    void resolveFast(CpuId id, MmuMap &map, uint32_t address);
    void updateEntry(CpuId id, uint32_t address);
    void invalidateAsid(CpuId id, uint8_t asid);
    void invalidateMva(CpuId id, uint32_t value, bool allAsids);

    void writeCtrl11(CpuId id, uint32_t value);
    void writeCtrl9(CpuId id, uint32_t value);
    void writeTlbBase0(CpuId id, uint32_t value);
    void writeTlbBase1(CpuId id, uint32_t value);
    void writeTlbCtrl(CpuId id, uint32_t value);
    void writeAddrTrans(CpuId id, uint32_t value, uint8_t access);
    void writeThreadId(CpuId id, int i, uint32_t value);
    void writeWfi(CpuId id, uint32_t value);
    void writeDtcm(CpuId id, uint32_t value);
    void writeItcm(CpuId id, uint32_t value);
};
