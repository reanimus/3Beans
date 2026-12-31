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
#include <algorithm>
#include "../core.h"

void Cp15::reset() {
    // Reset relevant state for a system reboot
    memset(exceptAddrs, 0, sizeof(exceptAddrs));
    memset(mmuMaps, 0, sizeof(mmuMaps));
    dataCacheOff = false;
    memset(tcmMap, 0, sizeof(tcmMap));
    memset(mmuEnables, 0, sizeof(mmuEnables));
    memset(tlbBase0Regs, 0, sizeof(tlbBase0Regs));
    memset(tlbBase1Regs, 0, sizeof(tlbBase1Regs));
    memset(tlbCtrlRegs, 0, sizeof(tlbCtrlRegs));
    memset(physAddrRegs, 0, sizeof(physAddrRegs));
    memset(threadIdRegs, 0, sizeof(threadIdRegs));
    ctrlRegs[ARM11A] = ctrlRegs[ARM11B] = ctrlRegs[ARM11C] = ctrlRegs[ARM11D] = 0x54078;
    ctrlRegs[ARM9] = 0x78;
    dtcmRead = dtcmWrite = itcmRead = itcmWrite = false;
    dtcmAddr = dtcmSize = itcmSize = 0;
    dtcmReg = itcmReg = 0;
}

// Memory and peripheral storage use little-endian bus values. CPU data
// accesses convert at the boundary; instruction fetches never use CPSR.E.
template <typename T> static T reverseBytes(T value) {
    T result = 0;
    for (unsigned i = 0; i < sizeof(T); ++i) {
        result = T((result << 8) | (value & 0xFF));
        value >>= 8;
    }
    return result;
}

template uint16_t Cp15::readCode(CpuId, uint32_t);
template uint32_t Cp15::readCode(CpuId, uint32_t);

template uint8_t Cp15::read(CpuId, uint32_t, bool);
template uint16_t Cp15::read(CpuId, uint32_t, bool);
template uint32_t Cp15::read(CpuId, uint32_t, bool);
template void Cp15::write(CpuId, uint32_t, uint8_t, bool);
template void Cp15::write(CpuId, uint32_t, uint16_t, bool);
template void Cp15::write(CpuId, uint32_t, uint32_t, bool);

void Cp15::setCacheDiagnostics(bool enabled) {
    cacheDiagnostics = enabled;
    invalidateFast();
    cacheLines.clear(); cacheIssues.clear(); cacheOverflow = false;
}

std::vector<Cp15::CacheIssue> Cp15::takeCacheIssues() {
    // A truncated trace must never be mistaken for a successful coherence test.
    if (cacheOverflow) throw std::runtime_error("Cache diagnostics capacity exceeded; disable and re-enable to reset");
    std::vector<CacheIssue> result;
    result.swap(cacheIssues);
    return result;
}

void Cp15::cacheIssue(const char *kind, const char *engine, CpuId id, CpuId owner,
                     uint32_t address, unsigned width) {
    if (cacheIssues.size() >= 65536) { cacheOverflow = true; return; }
    cacheIssues.push_back({kind, engine, id, owner, address,
        engine || !core.observingData ? 0 : core.instructionAddress, width, core.currentCycle()});
}

unsigned Cp15::cachePolicy(CpuId id, uint32_t address, const MmuMap *mapping) {
    if (!(ctrlRegs[id] & BIT(2))) return 0;
    if (id == ARM9) {
        if (!(ctrlRegs[id] & BIT(0))) return 0;
        for (int region = 7; region >= 0; --region) {
            uint32_t entry = mpuRegions[region];
            unsigned size = (entry >> 1) & 31;
            if (!(entry & 1) || size < 11) continue;
            uint32_t mask = size == 31 ? 0 : ~uint32_t((uint64_t(1) << (size + 1)) - 1);
            if ((address & mask) != (entry & mask)) continue;
            if (!(mpuCacheable[0] & BIT(region))) return 0;
            return (mpuBufferable & BIT(region)) ? 2 : 1; // WB / WT
        }
        return 0;
    }
    if (!mapping) return 0; // ARM11 MMU off is noncacheable.
    return cachePolicy11(id, memoryAttributes(id, *mapping));
}

unsigned Cp15::cachePolicy11(CpuId id, uint32_t attributes) const {
    if (!mmuEnables[id] || !(ctrlRegs[id] & BIT(2)) || !(attributes & 0x80)) return 0;
    // PAR[5:4] is inner, PAR[3:2] outer (DDI0360F Table 3-32). MPCore
    // treats both inner WB encodings as WBWA, and WT as noncacheable (5-5).
    unsigned inner = (attributes >> 4) & 3;
    if (inner != 1 && inner != 3) return 0;
    // Shared Normal also needs local SMP and SCU coherency (5.7.1).
    // Policy 3 identifies these coherent lines for the diagnostic tracker.
    if (attributes & 0x100)
        return smpEnabled(id) && (core.interrupts.readMpScuControl() & 1) ? 3 : 0;
    return 2;
}

void Cp15::cleanDataLine(unsigned id, unsigned set, unsigned way) {
    uint32_t &tag = dataTags[id][set][way];
    if ((tag & (LINE_VALID | LINE_DIRTY)) != (LINE_VALID | LINE_DIRTY)) return;
    auto &map = core.memory.memMap11[tag >> 12];
    if (map.write) {
        memcpy(map.write + (tag & 0xFE0), dataLines[id][set][way], 32);
        ++map.tag;
    }
    tag &= ~LINE_DIRTY;
}

void Cp15::updateSnoopPeers() {
    for (unsigned id = 0; id < 4; ++id) {
        snoopPeers[id] = 0;
        for (unsigned peer = 0; peer < 4; ++peer)
            if (peer != id && smpEnabled(CpuId(peer))) snoopPeers[id] |= BIT(peer);
    }
}

void Cp15::snoopDataLine(unsigned peer, unsigned set, uint32_t base, bool write) {
    for (unsigned way = 0; way < 4; ++way) {
        uint32_t &tag = dataTags[peer][set][way];
        if ((tag & ~LINE_DIRTY) != (base | LINE_VALID | LINE_COHERENT)) continue;
        cleanDataLine(peer, set, way);
        if (write) tag = 0;
    }
}

uint8_t *Cp15::fillDataLine(CpuId id, uint32_t physical, bool write, unsigned policy) {
    const uint32_t base = physical & ~31U;
    const unsigned set = (physical >> 5) & 127;
    unsigned locked = dataCacheLockdown[id] & 15;
    if (locked == 15) locked = 14; // All locked behaves as way 0 unlocked.
    auto &victim = dataVictim[id][set];
    while (locked & BIT(victim)) victim = (victim + 1) & 3;
    unsigned way = victim;
    victim = (victim + 1) & 3;
    cleanDataLine(id, set, way);
    dataTags[id][set][way] = base | LINE_VALID | (policy == 3 ? LINE_COHERENT : 0) | (write ? LINE_DIRTY : 0);
    const auto &map = core.memory.memMap11[physical >> 12];
    memcpy(dataLines[id][set][way], map.read + (base & 0xFFF), 32);
    return dataLines[id][set][way] + (physical & 31);
}

FORCE_INLINE uint8_t *Cp15::dataCacheAccess(CpuId id, uint32_t physical, uint8_t *memory, bool write, unsigned policy) {
    // Debugger/host memory inspection keeps its physical-memory view and must
    // not allocate or evict guest lines.
    if (!policy || dataCacheOff || !core.arms[id].executingInstruction) return memory;
    const uint32_t base = physical & ~31U;
    const unsigned set = (physical >> 5) & 127;
    // Only participating ARM11 caches snoop Shared Normal transactions. The
    // ARM9 and devices reach RAM and cannot see a dirty ARM11 line.
    if (policy == 3) {
        const uint32_t held = base | LINE_VALID | LINE_COHERENT;
        for (unsigned peers = snoopPeers[id]; peers; peers &= peers - 1) {
            const unsigned peer = __builtin_ctz(peers);
            const uint32_t *tags = dataTags[peer][set];
            if (((tags[0] & ~LINE_DIRTY) == held) | ((tags[1] & ~LINE_DIRTY) == held) |
                ((tags[2] & ~LINE_DIRTY) == held) | ((tags[3] & ~LINE_DIRTY) == held))
                snoopDataLine(peer, set, base, write);
        }
    }
    uint32_t *tags = dataTags[id][set];
    for (unsigned way = 0; way < 4; ++way) {
        if ((tags[way] & ~(LINE_DIRTY | LINE_COHERENT)) != (base | LINE_VALID)) continue;
        if (write) tags[way] |= LINE_DIRTY;
        return dataLines[id][set][way] + (physical & 31);
    }
    return fillDataLine(id, physical, write, policy);
}

void Cp15::stopDataCache() {
    // Write every dirty line back so that memory is current, and leave the caches empty
    for (int id = 0; id < MAX_CPUS - 1; ++id) maintainDataCache(CpuId(id), 14, 0, 0);
    dataCacheOff = true;
    invalidateFast();
}

void Cp15::maintainDataCache(CpuId id, unsigned cm, unsigned cp, uint32_t physical) {
    if (id == ARM9 || dataCacheOff) return;
    bool clean = cm == 10 || cm == 14;
    bool invalidate = cm == 6 || cm == 7 || cm == 14;
    for (unsigned set = 0; set < 128; ++set) {
        if (cp && set != ((physical >> 5) & 127)) continue;
        for (unsigned way = 0; way < 4; ++way) {
            uint32_t &tag = dataTags[id][set][way];
            if (cp == 1 && (tag & ~(LINE_DIRTY | LINE_COHERENT)) != ((physical & ~31U) | LINE_VALID)) continue;
            if (cp == 2 && way != (physical >> 30)) continue;
            if (clean) cleanDataLine(id, set, way);
            if (invalidate) tag = 0;
        }
    }
}

void Cp15::diagnoseCpuAccess(CpuId id, uint32_t address, unsigned width, bool write) {
    uint32_t physical = address;
    const MmuMap *mapping = nullptr;
    if (id != ARM9 && mmuEnables[id]) {
        mapping = &mmuMaps[id][address >> 12]; // Access has already checked/filled it.
        physical = mapping->addr | (address & 0xFFF);
    }
    auto &bus = (id == ARM9 ? core.memory.memMap9 : core.memory.memMap11)[physical >> 12];
    uint8_t *data = write ? bus.write : bus.read;
    if (!data) return;
    if (id == ARM9) {
        const auto &tcm = tcmMap[address >> 12];
        // TCM is private storage and bypasses data-cache allocation.
        if ((write ? tcm.write : tcm.read) != data) return;
    }
    diagnoseAccess(nullptr, id, physical, data + (physical & 0xFFF), width, write,
                   cachePolicy(id, address, mapping));
}

void Cp15::diagnoseDeviceAccess(const char *engine, CpuId bus, uint32_t address, unsigned width, bool write) {
    if (!cacheDiagnostics) return;
    // Cover page boundaries and physical aliases without touching MMIO.
    for (unsigned i = 0; i < width;) {
        uint32_t physical = address + i;
        unsigned chunk = std::min(width - i, 0x1000U - (physical & 0xFFF));
        auto &map = (bus == ARM9 ? core.memory.memMap9 : core.memory.memMap11)[physical >> 12];
        uint8_t *data = write ? map.write : map.read;
        if (data) diagnoseAccess(engine, bus, physical, data + (physical & 0xFFF), chunk, write, 0);
        i += chunk;
    }
}

void Cp15::diagnoseAccess(const char *engine, CpuId id, uint32_t physical, uint8_t *data,
                         unsigned width, bool write, unsigned policy) {
    for (unsigned offset = 0; offset < width;) {
        // Backing arrays need not have 32-byte host alignment. Subtract the
        // guest line offset instead of rounding the host pointer down.
        uintptr_t key = uintptr_t(data + offset) - ((physical + offset) & 31);
        unsigned chunk = std::min(width - offset, 32U - ((physical + offset) & 31));
        auto found = cacheLines.find(key);
        if (found == cacheLines.end()) {
            if (!policy) { offset += chunk; continue; }
            if (cacheLines.size() >= 1048576) { cacheOverflow = true; return; }
            found = cacheLines.emplace(key, CacheLine{}).first;
            found->second.physical = (physical + offset) & ~31U;
        }
        auto &line = found->second;
        uint8_t self = engine ? 0 : BIT(id);
        uint8_t peers = 0;
        if (policy == 3) {
            unsigned count = core.n3dsMode ? 4 : 2;
            for (unsigned cpu = 0; cpu < count; ++cpu)
                if (smpEnabled(CpuId(cpu))) peers |= line.coherent & BIT(cpu);
            peers &= ~self;
        }
        uint8_t dirty = line.dirty & ~((policy ? self : 0) | peers);
        for (int owner = 0; owner < MAX_CPUS; ++owner)
            if (dirty & BIT(owner))
                cacheIssue(write ? "dirty-overwrite" : "dirty-read", engine, id, CpuId(owner), physical + offset, chunk);
        // Snooping cannot repair data made stale by a noncoherent master.
        // Both dirty migration and clean direct data intervention can supply
        // an externally stale peer's data. Report even this first fill.
        if (policy && !(line.valid & self) && (line.stale & peers)) line.stale |= self;
        if (policy && (line.stale & self))
            cacheIssue(write ? "stale-write" : "stale-read", engine, id, id, physical + offset, chunk);
        // A first fill from memory while another cache owns dirty data is
        // itself stale, even after that owner subsequently cleans the line.
        if (policy && dirty && !write) line.stale |= self;
        if (write) {
            // Coherent writes invalidate peer copies and hand off dirty
            // ownership. ARM9, DMA and noncoherent copies still need software
            // maintenance. Keep dirty obligations until an explicit clean;
            // this tracker does not predict MESI writebacks or replacement.
            line.valid &= ~peers; line.dirty &= ~peers;
            line.stale &= ~peers; line.coherent &= ~peers;
            line.stale |= line.valid & ~self;
            // An uncached alias does not snoop even this CPU's cached copy.
            if (!policy) line.stale |= line.valid;
            if (policy >= 2) line.dirty |= self;
        }
        if (policy) {
            line.valid |= self;
            if (policy == 3) line.coherent |= self;
            else line.coherent &= ~self;
        }
        offset += chunk;
    }
}

bool Cp15::cacheMaintenance(CpuId id, unsigned cm, unsigned cp, uint32_t value) {
    // Documented D-cache maintenance only. I-cache, BTAC, barriers and the
    // undocumented c7 aliases must not silently clean dirty data.
    bool invalidate = cm == 6 || cm == 7 || cm == 14;
    bool clean = cm == 10 || cm == 14;
    if ((!invalidate && !clean) || cp > (id == ARM9 ? 1U : 2U) || (cm == 7 && cp != 0)) return false;
    bool monitor = invalidate && id != ARM9 && core.arms[id].exclusive;
    uintptr_t key = 0;
    uint32_t physical = value;
    if (cp == 2) {
        const uint32_t tag = dataTags[id][(value >> 5) & 127][value >> 30];
        if (tag & LINE_VALID) {
            auto *data = core.memory.memMap11[tag >> 12].read;
            if (data) key = uintptr_t(data + (tag & 0xFE0));
            if (monitor && ((tag & ~31U) == (core.arms[id].excAddress & ~31U)))
                core.arms[id].exclusive = false;
        }
        maintainDataCache(id, cm, cp, value);
        if (!key) return true;
    }
    else if (cp == 1) {
        uint32_t address = modifiedAddress(id, value); physical = address;
        if (id != ARM9 && mmuEnables[id]) {
            try {
                auto &map = mmuMaps[id][address >> 12];
                if (!mapValid(id, map))
                    updateEntry(id, address);
                physical = map.addr | (address & 0xFFF);
            } catch (const ArmMemoryFault&) { return true; }
        }
        // Invalidation loses the local tag for the whole 32-byte cache line,
        // even when the maintained byte lies outside the tagged access itself.
        if (monitor && (physical & ~31U) == (core.arms[id].excAddress & ~31U))
            core.arms[id].exclusive = false;
        maintainDataCache(id, cm, cp, physical);
        if (!cacheDiagnostics) return true;
        uint8_t *data = (id == ARM9 ? core.memory.memMap9 : core.memory.memMap11)[physical >> 12].read;
        if (!data) return true;
        key = uintptr_t(data + (physical & 0xFFF)) - (physical & 31);
    }
    else {
        if (monitor) core.arms[id].exclusive = false;
        maintainDataCache(id, cm, cp, physical);
    }
    if (!cacheDiagnostics) return true;
    auto it = cp ? cacheLines.find(key) : cacheLines.begin();
    while (it != cacheLines.end()) {
        auto &line = it->second;
        uint8_t self = BIT(id);
        if (invalidate && !clean && (line.dirty & self))
            cacheIssue("dirty-invalidate", nullptr, id, id, line.physical, 32);
        if (clean) line.dirty &= ~self;
        if (invalidate) {
            line.valid &= ~self; line.dirty &= ~self; line.stale &= ~self;
            line.coherent &= ~self;
        }
        if (!line.valid) it = cacheLines.erase(it);
        else ++it;
        if (cp) break;
    }
    return true;
}

uint32_t Cp15::modifiedAddress(CpuId id, uint32_t address) const {
    return id != ARM9 && mmuEnables[id] && address < 0x02000000 ? address | fcseRegs[id] : address;
}

uint8_t *Cp15::getReadPtr(CpuId id, uint32_t address, bool instruction, unsigned width) {
    if (id != ARM9 && instruction) {
        // Skip the checks for code in a page that was found not to need them
        MmuMap &map = mmuMaps[id][address >> 12];
        if (fastAccess(id, map, FAST_EXEC << ((core.arms[id].cpsr & 31) == 0x10))) return map.read;
    }
    address = modifiedAddress(id, address);
    uint32_t physical = address, domain = 0;
    uint8_t *data;
    // Direct data spans must use data permissions, including on ARM9. Callers
    // bound spans to 1KB so legacy ARM11 subpage permissions cannot be skipped.
    if (id == ARM9) {
        checkMpu9(address, false, instruction, false);
        data = tcmMap[address >> 12].read;
    }
    else if (mmuEnables[id]) {
        MmuMap &map = mmuMaps[id][address >> 12];
        if (!mapValid(id, map))
            updateEntry(id, address);
        if (map.fastTag != fastTags[id]) resolveFast(id, map, address);
        checkAccess(id, address, map, false, instruction, (core.arms[id].cpsr & 31) == 0x10);
        physical = map.addr | (address & 0xFFF);
        domain = (map.attributes & 15) << 4;
        data = map.read;
    }
    else data = core.memory.memMap11[address >> 12].read;
    if (id != ARM9 || !data)
        if (uint32_t fault = core.memory.cpuBusFault(id, physical, width, false, instruction))
            throw ArmMemoryFault(address, fault | domain);
    return data;
}

uint32_t Cp15::mmuTranslate(CpuId id, uint32_t address, MmuMap *mapping) {
    // Check control value X to determine the table base address
    uint32_t base;
    if (tlbCtrlRegs[id]) {
        // Use base 1 if any upper X bits are set, or use base 0 with X extra bits
        uint32_t mask = ((1 << tlbCtrlRegs[id]) - 1) << (32 - tlbCtrlRegs[id]);
        base = (address & mask) ? (tlbBase1Regs[id] & 0xFFFFC000) : (tlbBase0Regs[id] & (0xFFFFC000 | (mask >> 18)));
    }
    else {
        // Always use base 0 if X is zero
        base = (tlbBase0Regs[id] & 0xFFFFC000);
    }

    // Cache descriptor permissions alongside the mapping. Domain control is
    // consulted on every access; S/R and descriptor format are TLB attributes.
    auto permissions = [&](uint32_t descriptor, unsigned domain, bool page, bool large) {
        // Access-bit faults occur during the walk, before domain/AP checks.
        // Do not cache the failed descriptor: software can set AP[0] and retry
        // without invalidating the TLB (DDI 0360F, sections 5.5.4 and 5.9.4).
        if ((ctrlRegs[id] & (BIT(29) | BIT(23))) == (BIT(29) | BIT(23)) &&
            !(descriptor & (page ? BIT(4) : BIT(10))))
            throw ArmMemoryFault(address, page ? 6 | (domain << 4) : 3);
        if (!mapping) return;
        mapping->descriptor = descriptor;
        mapping->attributes = domain | (page ? BIT(4) : 0) | (large ? BIT(5) : 0) |
            ((ctrlRegs[id] & BIT(23)) ? BIT(6) : 0) | (ctrlRegs[id] & 0x300) |
            ((ctrlRegs[id] & BIT(23)) && (descriptor & (page ? BIT(11) : BIT(17))) ? BIT(7) : 0);
    };
    // Translate a virtual address using first- and second-level descriptors.
    auto descriptor = [&](uint32_t physical, uint32_t status) {
        if (uint32_t fault = core.memory.cpuBusFault(id, physical, 4, false, false))
            throw ArmMemoryFault(address, status | (fault & BIT(12)));
        return core.memory.read<uint32_t>(id, physical);
    };
    uint32_t entry = descriptor(base + ((address >> 18) & 0x3FFC), 12);
    if (ctrlRegs[id] & BIT(25)) entry = reverseBytes(entry);
    switch (entry & 0x3) {
    case 0x1: { // Coarse
        uint32_t domain = (entry >> 5) & 15;
        entry = descriptor((entry & 0xFFFFFC00) + ((address >> 10) & 0x3FC), 14 | (domain << 4));
        if (ctrlRegs[id] & BIT(25)) entry = reverseBytes(entry);
        switch (entry & 0x3) {
        case 0x1: // 64KB large page
            permissions(entry, domain, true, true);
            return (entry & 0xFFFF0000) | (address & 0xFFFF);
        case 0x2: case 0x3: // 4KB small page
            permissions(entry, domain, true, false);
            return (entry & 0xFFFFF000) | (address & 0xFFF);
        }
        throw ArmMemoryFault(address, 7 | (domain << 4));
    }

    case 0x2: // Section
        permissions(entry, (entry & BIT(18)) ? 0 : (entry >> 5) & 15, false, false);
        if (entry & BIT(18)) // 16MB supersection
            return (entry & 0xFF000000) | (address & 0xFFFFFF);
        else // 1MB section
            return (entry & 0xFFF00000) | (address & 0xFFFFF);
    }

    // Invalid descriptors never fall back to an identity mapping.
    throw ArmMemoryFault(address, 5);
}

static bool accessAllowed(uint32_t address, const MmuMap &map, bool write, bool instruction, bool user) {
    bool page = map.attributes & BIT(4), large = map.attributes & BIT(5), extended = map.attributes & BIT(6);
    unsigned ap;
    bool xn = false;
    if (!page) {
        ap = (map.descriptor >> 10) & 3;
        if (extended) { ap |= (map.descriptor >> 13) & 4; xn = map.descriptor & BIT(4); }
    } else if (extended) {
        ap = ((map.descriptor >> 4) & 3) | ((map.descriptor >> 7) & 4);
        xn = map.descriptor & (large ? BIT(15) : BIT(0));
    } else {
        unsigned subpage = (address >> (large ? 14 : 10)) & 3;
        ap = (map.descriptor >> (4 + subpage * 2)) & 3;
    }
    bool allowed = false;
    switch (ap) {
    case 0: // Legacy S/R combinations, retained with the cached translation
        allowed = !write && ((map.attributes & 0x300) == 0x200 ||
                             (!user && (map.attributes & 0x300) == 0x100));
        break;
    case 1: allowed = !user; break;
    case 2: allowed = !user || !write; break;
    case 3: allowed = true; break;
    case 5: allowed = !user && !write; break;
    case 6: case 7: allowed = !write; break;
    }
    return allowed && !(instruction && xn);
}

void Cp15::checkAccess(CpuId id, uint32_t address, const MmuMap &map, bool write, bool instruction, bool user) {
    unsigned domain = map.attributes & 15;
    bool page = map.attributes & BIT(4);
    unsigned mode = (domainRegs[id] >> (domain * 2)) & 3;
    if (mode == 0 || mode == 2) throw ArmMemoryFault(address, (page ? 11 : 9) | (domain << 4), write);
    if (mode == 3) return; // Domain manager bypasses access permissions.
    if (!accessAllowed(address, map, write, instruction, user))
        throw ArmMemoryFault(address, (page ? 15 : 13) | (domain << 4), write);
}

void Cp15::resolveFast(CpuId id, MmuMap &map, uint32_t address) {
    map.fastTag = fastTags[id];
    map.fast = 0;
    map.policy = 0;
    // Cache diagnostics and OS logging observe each access
    if (cacheDiagnostics || LOG_LEVEL > 3) return;
    // Only AXI WRAM and FCRAM respond to every access, so anything else may raise a bus fault
    if (map.addr < 0x1FF80000 || map.addr >= 0x28000000) return;
    unsigned mode = (domainRegs[id] >> ((map.attributes & 15) * 2)) & 3;
    if (mode != 1 && mode != 3) return;
    for (unsigned kind = 0; kind < 6; ++kind) {
        // Legacy subpages can differ in permissions, so require all four to agree
        bool user = kind & 1, write = (kind >> 1) == 1, instruction = (kind >> 1) == 2;
        bool allowed = write ? map.write : map.read;
        for (uint32_t subpage = 0; mode == 1 && subpage < 0x1000; subpage += 0x400)
            allowed = allowed && accessAllowed((address & ~0xFFFU) | subpage, map, write, instruction, user);
        if (allowed) map.fast |= BIT(kind);
    }
    if (map.attributes & BIT(7)) map.fast |= FAST_ASID;
    map.policy = dataCacheOff ? 0 : cachePolicy11(id, memoryAttributes(id, map));
}

void Cp15::recordFault(CpuId id, uint32_t address, uint32_t status, bool instruction, bool write) {
    if (id == ARM9) return;
    // MPCore records ordinary aborts in DSCR even with debug disabled.
    auto &dscr = core.arms[id].debugStatus;
    bool debug = (status & 0x40F) == 2;
    dscr = (dscr & ~0x3CU) | ((debug ? (instruction ? 3U : 2U) : (instruction ? 7U : 6U)) << 2);
    if (!debug) dscr |= (status & 0x40F) == 0x406 ? BIT(7) : BIT(6);
    if (instruction) instructionFaultRegs[id] = status & 0x140F;
    else {
        dataFaultRegs[id] = status | (write ? BIT(11) : 0);
        if ((status & 0x40F) == 0x406) return; // Imprecise external abort: neither FAR nor WFAR is written.
        faultAddressRegs[id] = address;
        // DDI0360F Table 5-12: MMU/alignment and external table-walk
        // faults update WFAR (architecturally unpredictable). The console
        // also uses this PC value for precise external data aborts.
        if (core.arms[id].executingInstruction)
            watchFaultAddressRegs[id] = core.arms[id].executingAddress + ((core.arms[id].cpsr & BIT(5)) ? 4 : 8);
    }
}

bool Cp15::dataBusFault(CpuId id, uint32_t address, uint32_t status, uint32_t attributes, bool write) {
    auto& cpu = core.arms[id];
    // Debugger/logical inspection always reports a synchronous host fault.
    if (id == ARM9 || !cpu.executingInstruction) throw ArmMemoryFault(address,status,write);
    bool writeback = cachePolicy11(id,attributes) >= 2;
    bool swap = !(cpu.cpsr & BIT(5)) && (cpu.executingOpcode & 0x0FB00FF0) == 0x01000090;
    if (!(attributes & 0xC0) || (swap && !writeback)) throw ArmMemoryFault(address,status,write);
    cpu.dataAccessFailed = true;
    if (!cpu.pendingAbort) {
        // Imprecise status 0b10110 has no meaningful address/domain. A WB
        // store/SWP fails on its linefill read, so reports WnR=0.
        cpu.pendingAbort = (status & BIT(12)) | 0x406 | (write && !writeback ? BIT(11) : 0);
        // Synchronous transactions retire here; one subsequent instruction
        // represents buffered completion. DSB can drain this delay explicitly.
        cpu.abortDelay = write || writeback ? 1 : 0;
    }
    return true;
}

void Cp15::prefetchData(CpuId id, uint32_t address) {
    if (id == ARM9 || !mmuEnables[id] || !(ctrlRegs[id] & BIT(2))) return;
    address = modifiedAddress(id,address);
    try {
        auto& map = mmuMaps[id][address >> 12];
        if (!mapValid(id, map))
            updateEntry(id,address);
        checkAccess(id,address,map,false,false,(core.arms[id].cpsr&31) == 0x10);
        if (cachePolicy(id,address,&map) < 2) return;
        // PLD can initiate a WB linefill, including the null-access latch,
        // but an unsuccessful hint never generates an architectural abort.
        core.memory.cpuBusFault(id,map.addr|(address&0xFFF),1,false,false);
    } catch (const ArmMemoryFault&) {}
}

void Cp15::invalidateFast(CpuId id) {
    // Have fast accesses resolved again, and on overflow drop them all to avoid false positives
    if (++fastTags[id]) return;
    for (auto &map : mmuMaps[id]) map.fastTag = 0;
    fastTags[id] = 1;
}

void Cp15::mmuInvalidate(CpuId id) {
    // Increment the MMU tag to invalidate maps and reset on overflow to avoid false positives
    core.arms[id].invalidatePc();
    invalidateFast(id);
    if (++mmuTags[id]) return;
    memset(mmuMaps[id], 0, sizeof(mmuMaps[id]));
    mmuTags[id] = 1;
}

void Cp15::invalidateAsid(CpuId id, uint8_t asid) {
    for (auto& locked : lockedTranslations[id])
        if ((locked.mapping.attributes & BIT(7)) && uint8_t(locked.mapping.asidTag) == asid) locked.mapping.tag = 0;
    // Start a new generation of the ASID so its entries no longer match, sparing global ones.
    // Entries hold 24 bits of it, so drop everything on overflow to avoid false positives.
    if (!(++asidGenerations[id][asid] & 0xFFFFFF)) mmuInvalidate(id);
    updateAsidTag(id);
    core.arms[id].invalidatePc();
}

void Cp15::invalidateMva(CpuId id, uint32_t value, bool allAsids) {
    for (auto& locked : lockedTranslations[id])
        if (locked.mapping.tag && (value & locked.mask) == locked.virtualBase &&
            (allAsids || !(locked.mapping.attributes & BIT(7)) || uint8_t(locked.mapping.asidTag) == uint8_t(value)))
            locked.mapping.tag = 0;
    // A cached descriptor can cover up to a 16 MiB supersection. Invalidate
    // every cached 4 KiB fragment of the matching architectural translation.
    uint32_t first = (value & 0xFF000000) >> 12;
    for (uint32_t i = first; i < first + 0x1000; ++i) {
        auto& map = mmuMaps[id][i];
        if (map.tag != mmuTags[id]) continue;
        uint32_t mask = (map.attributes & BIT(4)) ?
            ((map.attributes & BIT(5)) ? 0xFFFF0000 : 0xFFFFF000) :
            ((map.descriptor & BIT(18)) ? 0xFF000000 : 0xFFF00000);
        if (((i << 12) & mask) != (value & mask)) continue;
        if (allAsids || !(map.attributes & BIT(7)) || uint8_t(map.asidTag) == uint8_t(value)) map.tag = map.fastTag = 0;
    }
    core.arms[id].invalidatePc();
}

void Cp15::updateEntry(CpuId id, uint32_t address) {
    // Cache an MMU read/write mapping with the current tag
    MmuMap &map = mmuMaps[id][address >> 12];
    uint32_t virtualAddress = address;
    bool hit = false;
    for (const auto& locked : lockedTranslations[id]) {
        if (!locked.mapping.tag || (address & locked.mask) != locked.virtualBase ||
            ((locked.mapping.attributes & BIT(7)) && uint8_t(locked.mapping.asidTag) != uint8_t(contextIdRegs[id]))) continue;
        map = locked.mapping;
        address = locked.physicalBase | (address & ~locked.mask);
        hit = true;
        break;
    }
    if (!hit) {
        address = mmuTranslate(id, address, &map);
        map.asidTag = currentAsidTag(id);
        if (lockdownRegs[id] & 1) {
            auto& locked = lockedTranslations[id][(lockdownRegs[id] >> 26) & 7];
            // Retire fragments of the replaced victim only. Invalidating every
            // translation here makes the next instruction fetch walk again and
            // overwrite the data entry while P is still set.
            if (locked.mapping.tag)
                for (uint32_t page = locked.virtualBase >> 12;
                     page <= ((locked.virtualBase | ~locked.mask) >> 12); ++page)
                    mmuMaps[id][page].tag = mmuMaps[id][page].fastTag = 0;
            locked.mapping = map;
            locked.mapping.tag = 1;
            locked.mask = (map.attributes & BIT(4)) ?
                ((map.attributes & BIT(5)) ? 0xFFFF0000 : 0xFFFFF000) :
                ((map.descriptor & BIT(18)) ? 0xFF000000 : 0xFFF00000);
            locked.virtualBase = virtualAddress & locked.mask;
            locked.physicalBase = address & locked.mask;
            map = locked.mapping;
        }
    }
    map.read = core.memory.memMap11[address >> 12].read;
    map.write = core.memory.memMap11[address >> 12].write;
    map.memTag = &core.memory.memMap11[address >> 12].tag;
    map.addr = (address & ~0xFFF);
    map.tag = mmuTags[id];
    map.asidTag = currentAsidTag(id);
    map.fastTag = 0; // Resolved by the access that asked for the entry
}

void Cp15::updateMap9(uint32_t start, uint32_t end) {
    // Rebuild part of the ARM9 TCM memory map
    core.arms[ARM9].invalidatePc();
    for (uint64_t address = start; address <= end; address += 0x1000) {
        // Use the ARM9 physical memory map as a base
        TcmMap &map = tcmMap[address >> 12];
        map.read = core.memory.memMap9[address >> 12].read;
        map.write = core.memory.memMap9[address >> 12].write;
        map.memTag = &core.memory.memMap9[address >> 12].tag;

        // ITCM wins writes on overlap, but its load mode passes reads to DTCM.
        if (address >= dtcmAddr && address < dtcmAddr + dtcmSize) {
            if (dtcmRead) map.read = &dtcm[(address - dtcmAddr) & 0x3FFF];
            if (dtcmWrite) map.write = &dtcm[(address - dtcmAddr) & 0x3FFF];
        }
        if (address < itcmSize) {
            if (itcmRead) map.read = &itcm[address & 0x7FFF];
            if (itcmWrite) map.write = &itcm[address & 0x7FFF];
        }
    }
}

void Cp15::checkMpu9(uint32_t address, bool write, bool instruction, bool forceUser) {
    if (!(ctrlRegs[ARM9] & BIT(0))) return;
    bool user = forceUser || (core.arms[ARM9].cpsr & 31) == 0x10;
    for (int region = 7; region >= 0; --region) {
        uint32_t entry = mpuRegions[region];
        unsigned size = (entry >> 1) & 31;
        if (!(entry & 1) || size < 11) continue; // Reserved sizes: no match
        uint32_t mask = size == 31 ? 0 : ~uint32_t((uint64_t(1) << (size + 1)) - 1);
        if ((address & mask) != (entry & mask)) continue;
        unsigned ap = (mpuPermissions[instruction] >> (region * 4)) & 15;
        bool allowed = false;
        switch (ap) {
        case 1: allowed = !user; break;
        case 2: allowed = !user || !write; break;
        case 3: allowed = true; break;
        case 5: allowed = !user && !write; break;
        case 6: allowed = !write; break;
        }
        if (allowed) return;
        break; // A denied high-priority region cannot fall through to another.
    }
    // ARM946E-S has no fault-status/address registers; the common exception
    // transport uses a nonzero status to defer instruction faults in the pipeline.
    throw ArmMemoryFault(address, 13, write);
}

template <typename T> T Cp15::readCode(CpuId id, uint32_t address) {
    return readImpl<T>(id, address, false, true);
}

template <typename T> T Cp15::read(CpuId id, uint32_t address, bool forceUser) {
    if (id != ARM9) {
        // Skip the checks for an aligned access to a page that was found not to need them
        ArmInterp &cpu = core.arms[id];
        MmuMap &map = mmuMaps[id][address >> 12];
        bool user = forceUser || (cpu.cpsr & 31) == 0x10;
        if (fastAccess(id, map, FAST_READ << user) && !(address & (sizeof(T) - 1))) {
            cpu.dataAccessFailed = false;
            uint8_t *data = map.read + (address & 0xFFF);
            if (map.policy) data = dataCacheAccess(id, map.addr | (address & 0xFFF), data, false, map.policy);
            T value = 0;
            for (uint32_t i = 0; i < sizeof(T); i++)
                value |= T(data[i]) << (i << 3);
            if (cpu.cpsr & BIT(9)) value = reverseBytes(value);
            if ((core.watchReads & BIT(id)) && core.observingData)
                core.memoryAccess(id, address, sizeof(T), false, value);
            return value;
        }
    }
    core.arms[id].dataAccessFailed = false;
    T value = readImpl<T>(id, address, forceUser);
    if (id != ARM9 && (core.arms[id].cpsr & BIT(9))) value = reverseBytes(value);
    if ((core.watchReads & BIT(id)) && core.observingData && !core.arms[id].dataAccessFailed)
        core.memoryAccess(id, id == ARM9 ? address & ~(sizeof(T) - 1) : address, sizeof(T), false, value);
    return value;
}

template <typename T> T Cp15::readImpl(CpuId id, uint32_t address, bool forceUser, bool instruction) {
    const uint32_t faultAddress = modifiedAddress(id, address);
    if (!instruction) checkDataAlignment(id, address, sizeof(T), false);
    // Lua/debugger ranges retain their byte-addressed view. Alignment and
    // rotation here describe guest transfers, not host memory inspection.
    if (id != ARM9 && !instruction && core.arms[id].executingInstruction && !(ctrlRegs[id] & BIT(22)))
        address &= ~(sizeof(T) - 1);
    if (id != ARM9 && (address & 31) + sizeof(T) > 32) {
        T value = 0;
        for (unsigned i = 0; i < sizeof(T); ++i) value |= T(readImpl<uint8_t>(id, address + i, forceUser, instruction)) << (8 * i);
        return value;
    }
    address = modifiedAddress(id, address);
    uint32_t physicalAddress = address, domain = 0, attributes = 0x100;
    // Get a pointer to mapped readable memory if it exists
    uint8_t *data;
    if (id == ARM9) {
        checkMpu9(address, false, instruction, forceUser);
        // Align the address and read from ARM9 memory with TCM
        address &= ~(sizeof(T) - 1);
        physicalAddress = address;
        data = tcmMap[address >> 12].read;
    }
    else if (mmuEnables[id]) {
        // Read from ARM11 virtual memory, updating the cache if necessary
        MmuMap &map = mmuMaps[id][address >> 12];
        if (!mapValid(id, map))
            updateEntry(id, address);
        if (map.fastTag != fastTags[id]) resolveFast(id, map, address);
        checkAccess(id, address, map, false, instruction, forceUser || (core.arms[id].cpsr & 31) == 0x10);
        physicalAddress = map.addr | (address & 0xFFF);
        domain = (map.attributes & 15) << 4;
        attributes = memoryAttributes(id,map);
        if (!(data = map.read)) address = map.addr | (address & 0xFFF);
    }
    else {
        // Read from ARM11 physical memory
        data = core.memory.memMap11[address >> 12].read;
        attributes = defaultMemoryAttributes(id);
    }

    // A TCM hit never reaches the ARM9 external bus. ARM11 mappings must be
    // checked by physical address even when a direct host pointer is cached.
    if (id != ARM9 || !data)
        if (uint32_t fault = core.memory.cpuBusFault(id, physicalAddress, sizeof(T), false, instruction)) {
            if (instruction) throw ArmMemoryFault(faultAddress,fault|domain);
            if (dataBusFault(id,faultAddress,fault|domain,attributes,false)) return 0;
        }

    if (data && !instruction && cacheDiagnostics && core.observingData)
        diagnoseCpuAccess(id, address, sizeof(T), false);

    // Fall back to read handlers for special cases
    if (!data)
        return core.memory.readFallback<T>(id, address);

    // Load an LSB-first value from a direct memory pointer
    T value = 0;
    data += (address & 0xFFF);
    if (id != ARM9 && !instruction && mmuEnables[id])
        data = dataCacheAccess(id, physicalAddress, data, false, cachePolicy11(id, attributes));
    for (uint32_t i = 0; i < sizeof(T); i++)
        value |= data[i] << (i << 3);
    return value;
}

template <typename T> void Cp15::write(CpuId id, uint32_t address, T value, bool forceUser) {
    if (id != ARM9) {
        // Skip the checks as for reads, unless another core's exclusive reservation could be affected
        ArmInterp &cpu = core.arms[id];
        MmuMap &map = mmuMaps[id][address >> 12];
        bool user = forceUser || (cpu.cpsr & 31) == 0x10;
        bool reserved = false;
        for (int i = ARM11A; i < ARM9; ++i)
            reserved |= core.arms[i].exclusive && i != id;
        if (fastAccess(id, map, FAST_WRITE << user) && !(address & (sizeof(T) - 1)) && !reserved) {
            cpu.dataAccessFailed = false;
            T busValue = (cpu.cpsr & BIT(9)) ? reverseBytes(value) : value;
            ++*map.memTag;
            uint8_t *data = map.write + (address & 0xFFF);
            if (map.policy) data = dataCacheAccess(id, map.addr | (address & 0xFFF), data, true, map.policy);
            for (uint32_t i = 0; i < sizeof(T); i++)
                data[i] = busValue >> (i << 3);
            if ((core.watchWrites & BIT(id)) && core.observingData)
                core.memoryAccess(id, address, sizeof(T), true, value);
            return;
        }
    }
    core.arms[id].dataAccessFailed = false;
    T busValue = (id != ARM9 && (core.arms[id].cpsr & BIT(9))) ? reverseBytes(value) : value;
    try { writeImpl<T>(id, address, busValue, forceUser); }
    catch (ArmMemoryFault& fault) { fault.write = true; throw; }
    if ((core.watchWrites & BIT(id)) && core.observingData && !core.arms[id].dataAccessFailed)
        core.memoryAccess(id, id == ARM9 ? address & ~(sizeof(T) - 1) : address, sizeof(T), true, value);
}

template <typename T> void Cp15::writeImpl(CpuId id, uint32_t address, T value, bool forceUser) {
    const uint32_t faultAddress = modifiedAddress(id, address);
    checkDataAlignment(id, address, sizeof(T), true);
    if (id != ARM9 && core.arms[id].executingInstruction && !(ctrlRegs[id] & BIT(22)))
        address &= ~(sizeof(T) - 1);
    if (id != ARM9 && (address & 31) + sizeof(T) > 32) {
        for (unsigned i = 0; i < sizeof(T); ++i) writeImpl<uint8_t>(id, address + i, value >> (8 * i), forceUser);
        return;
    }
    address = modifiedAddress(id, address);
    uint32_t physicalAddress = address, domain = 0, attributes = 0x100;
    uint32_t* memTag;
    // Get a pointer to mapped writable memory and adjust its tag to signal change
    uint8_t *data;
    if (id == ARM9) {
        checkMpu9(address, true, false, forceUser);
        // Align the address and write to ARM9 memory with TCM
        address &= ~(sizeof(T) - 1);
        physicalAddress = address;
        TcmMap &map = tcmMap[address >> 12];
        data = map.write;
        memTag = map.memTag;
    }
    else if (mmuEnables[id]) {
        // Write to ARM11 virtual memory, updating the cache if necessary
        MmuMap &map = mmuMaps[id][address >> 12];
        if (!mapValid(id, map))
            updateEntry(id, address);
        if (map.fastTag != fastTags[id]) resolveFast(id, map, address);
        checkAccess(id, address, map, true, false, forceUser || (core.arms[id].cpsr & 31) == 0x10);
        physicalAddress = map.addr | (address & 0xFFF);
        domain = (map.attributes & 15) << 4;
        attributes = memoryAttributes(id,map);
        if (!(data = map.write)) address = map.addr | (address & 0xFFF);
        memTag = map.memTag;

#if LOG_LEVEL > 3
        // Catch writes to special memory used by the 3DS OS
        if (address == 0xFFFF9004 && value) {
            // Detect name location, which differs based on console type and version
            uint32_t kCodeSet = read<uint32_t>(id, value + (core.n3dsMode ? 0xB8 : 0xB0));
            if (read<uint8_t>(id, kCodeSet + 0x50) - 0x20 > 0x5FU)
                kCodeSet = read<uint32_t>(id, value + 0xA8); // Pre-8.0.0

            // Log process names when the active 3DS kernel process struct changes
            uint8_t procName[9] = {};
            for (int i = 0; i < 8; i++)
                procName[i] = read<uint8_t>(id, kCodeSet + 0x50 + i);
            LOG_OS("ARM11 core %d kernel switching to process '%s'\n", id, procName);
        }
        else if (address >= threadIdRegs[id][1] + 0x80 && address < threadIdRegs[id][1] + 0x180) {
            // Log IPC commands when the TLS buffer is written to
            LOG_OS("ARM11 core %d writing IPC command: 0x%X @ 0x%X\n", id, value, address - threadIdRegs[id][1] - 0x80);
        }
#endif
    }
    else {
        // Write to ARM11 physical memory
        MemMap &map = core.memory.memMap11[address >> 12];
        data = map.write;
        memTag = &map.tag;
        attributes = defaultMemoryAttributes(id);
    }

    if (id != ARM9 || !data)
        if (uint32_t fault = core.memory.cpuBusFault(id, physicalAddress, sizeof(T), true, false))
            if (dataBusFault(id,faultAddress,fault|domain,attributes,true)) return;

    // Non-Shared reservations use only a local monitor. A coherent peer store
    // invalidates the reserved aligned 32-byte line, not just the loaded bytes
    // (DDI0360F 8.3; corrected SMP captures cases 42-44). Same-CPU STR retains
    // its monitor. Noncacheable Shared still uses the existing logical external
    // path; ARM9/device/external-monitor fidelity needs separate evidence.
    if (id != ARM9) {
        bool coherent = cachePolicy11(id, attributes) == 3;
        for (int i = ARM11A; i < ARM9; ++i) {
            auto &cpu = core.arms[i];
            if (i == id || !cpu.exclusive || cpu.excPolicy == ExclusivePolicy::Local) continue;
            uint64_t start = cpu.excAddress, size = cpu.excSize;
            if (cpu.excPolicy == ExclusivePolicy::Coherent) {
                if (!coherent || !smpEnabled(CpuId(i))) continue;
                start &= ~UINT64_C(31); size = 32;
            } else if (coherent || !(attributes & 0x100)) continue;
            if (uint64_t(physicalAddress) < start + size && start < uint64_t(physicalAddress) + sizeof(T))
                cpu.exclusive = false;
        }
    }
    ++*memTag;

    if (data && cacheDiagnostics && core.observingData)
        diagnoseCpuAccess(id, address, sizeof(T), true);

    // Fall back to write handlers for special cases
    if (!data)
        return core.memory.writeFallback<T>(id, address, value);

    // Write an LSB-first value to a direct memory pointer
    data += (address & 0xFFF);
    if (id != ARM9 && mmuEnables[id])
        data = dataCacheAccess(id, physicalAddress, data, true, cachePolicy11(id, attributes));
    for (uint32_t i = 0; i < sizeof(T); i++)
        data[i] = value >> (i << 3);
}

bool Cp15::coprocessorAllowed(CpuId id, unsigned number, bool user) const {
    unsigned access = (coprocessorAccess[id] >> (number * 2)) & 3;
    return access == 3 || (access == 1 && !user);
}

void Cp15::countPmu(CpuId id, unsigned cycles) {
    auto &p = pmu[id];
    // DDI0360F 3.4.27: three CPU clocks from enable until counting starts.
    unsigned delayed = std::min(cycles, p.enableDelay);
    p.enableDelay -= delayed; cycles -= delayed;
    auto add = [&](unsigned counter, uint32_t amount, unsigned flag) {
        uint32_t before = p.counter[counter];
        p.counter[counter] += amount;
        if (p.counter[counter] < before) p.control |= BIT(flag);
    };
    unsigned ccnt = cycles;
    if (p.control & BIT(3)) {
        ccnt = (p.divider + cycles) / 64;
        p.divider = (p.divider + cycles) % 64;
    }
    add(0, ccnt, 10);
    // Only the clock event is modeled. Pipeline/cache/stall event sources and
    // PMUIRQ routing remain separate fidelity work.
    if (((p.control >> 20) & 255) == 255) add(1, cycles, 8);
    if (((p.control >> 12) & 255) == 255) add(2, cycles, 9);
}

uint32_t Cp15::readReg(CpuId id, uint8_t cn, uint8_t cm, uint8_t cp, uint8_t opcode1) {
    // Read a value from a CP15 register
    if (id != ARM9) { // ARM11
        if (cn == 15 && cm == 12 && cp < 4) {
            // The console's full MRC census reads zero in opcode1 banks 1-7.
            if (opcode1) return 0;
            return cp ? pmu[id].counter[cp - 1] : pmu[id].control;
        }
        if (cn == 1 && cm == 0) cp &= 3; // Hardware aliases opc2 4-7.
        switch ((cn << 16) | (cm << 8) | cp) {
            case 0x000002: case 0x000004: case 0x000006: case 0x000007:
            case 0x000000: return 0x410FB025; // Main ID and hardware aliases
            case 0x000003: return 0x00000800; // TLB type
            case 0x000100: return 0x00000111; // Processor features 0
            case 0x000101: return 0x00000001; // Processor features 1
            case 0x000102: return 0x00000002; // Debug features
            case 0x000103: case 0x000205: case 0x000206: case 0x000207: return 0;
            case 0x000001: return 0x1D152152; // Cache type
            case 0x000005: return id; // CPU ID
            case 0x000104: return 0x01100103; // Memory features 0
            case 0x000105: return 0x10020302; // Memory features 1
            case 0x000106: return 0x01222000; // Memory features 2
            case 0x000107: return 0x00000000; // Memory features 3
            case 0x000200: return 0x00100011; // ISA features 0
            case 0x000201: return 0x12002111; // ISA features 1
            case 0x000202: return 0x11221011; // ISA features 2
            case 0x000203: return 0x01102131; // ISA features 3
            case 0x000204: return 0x00000141; // ISA features 4
            case 0x010001: return auxiliaryRegs[id]; // Auxiliary control
            case 0x010002: return coprocessorAccess[id]; // CPACR
            case 0x010000: return ctrlRegs[id]; // Control
            case 0x020000: return tlbBase0Regs[id]; // TLB base 0
            case 0x020001: return tlbBase1Regs[id]; // TLB base 1
            case 0x020002: return tlbCtrlRegs[id]; // TLB control
            case 0x030000: return domainRegs[id];
            case 0x050000: return dataFaultRegs[id];
            case 0x050001: return instructionFaultRegs[id];
            case 0x060000: return faultAddressRegs[id];
            case 0x060001: return watchFaultAddressRegs[id];
            case 0x070400: return physAddrRegs[id]; // Physical address
            case 0x090000: return dataCacheLockdown[id] | 0xFFFFFFF0;
            case 0x0A0000: return lockdownRegs[id];
            case 0x0A0200: return primaryRemap[id];
            case 0x0A0201: return normalRemap[id];
            case 0x0D0000: return fcseRegs[id]; // FCSE PID
            case 0x0D0001: return contextIdRegs[id]; // Context ID / ASID
            case 0x0D0002: return threadIdRegs[id][0]; // Thread ID 0
            case 0x0D0003: return threadIdRegs[id][1]; // Thread ID 1
            case 0x0D0004: return threadIdRegs[id][2]; // Thread ID 2
        }
    }
    else { // ARM9
        if (cn == 6 && cm < 8 && cp < 2) return mpuRegions[cm];
        if (cn == 5 && cm == 0 && cp < 4) {
            uint32_t value = mpuPermissions[cp & 1];
            if (cp >= 2) return value;
            uint32_t packed = 0;
            for (unsigned n = 0; n < 8; ++n) packed |= ((value >> (n * 4)) & 3) << (n * 2);
            return packed;
        }
        switch ((cn << 16) | (cm << 8) | cp) {
            case 0x020000: return mpuCacheable[0];
            case 0x020001: return mpuCacheable[1];
            case 0x030000: return mpuBufferable;
            case 0x000000: return 0x41059461; // Main ID
            case 0x000001: return 0x0F0D2112; // Cache type
            case 0x010000: return ctrlRegs[id]; // Control
            case 0x090100: return dtcmReg; // DTCM base/size
            case 0x090101: return itcmReg; // ITCM size
            case 0x0D0001: case 0x0D0101: return processId9; // ARM946 process ID aliases
        }
    }

    core.unknownRegister("CP15", id, (cn << 16) | (cm << 8) | cp, 4, false);
    return 0;
}

void Cp15::writeReg(CpuId id, uint8_t cn, uint8_t cm, uint8_t cp, uint32_t value, uint8_t opcode1) {
    // Write a value to a CP15 register
    if (cn == 7 && cacheMaintenance(id, cm, cp, value)) return;
    if (id != ARM9) { // ARM11
        if (!opcode1 && cn == 15 && cm == 12 && cp < 4) {
            auto &p = pmu[id];
            if (cp) p.counter[cp - 1] = value;
            else {
                if ((value & 1) && !(p.control & 1)) p.enableDelay = 3;
                if (value & BIT(2)) { p.counter[0] = 0; p.divider = 0; }
                if (value & BIT(1)) p.counter[1] = p.counter[2] = 0;
                // Event selectors/interrupt enables/D/E, W1C overflow flags;
                // P/C self-clear and reserved bits read zero (3.4.27).
                p.control = (value & 0x0FFFF079) | (p.control & ~value & 0x700);
            }
            return;
        }
        switch ((cn << 16) | (cm << 8) | cp) {
            // ACTLR stores prediction, cache policy, SMP and parity controls.
            // SMP participates in data-cache policy; prediction timing is absent.
            case 0x010001: auxiliaryRegs[id] = value & 0x7F; updateSnoopPeers(); invalidateFast(); return;
            case 0x010002: coprocessorAccess[id] = value & 0x00F00000; return;
            case 0x090000: dataCacheLockdown[id] = value & 0xF; return;
            case 0x0A0000: lockdownRegs[id] = value & 0x1C000001; return;
            case 0x0A0200:
                primaryRemap[id] = value & 0x000FCFFF;
                // Reserved type 3 reads as zero in the all-ones hardware probe.
                for (unsigned shift = 0; shift < 16; shift += 2)
                    if (((primaryRemap[id] >> shift) & 3) == 3) primaryRemap[id] &= ~(3U << shift);
                invalidateFast(id);
                return;
            case 0x0A0201: normalRemap[id] = value & 0xCFFFCFFF; invalidateFast(id); return;
            case 0x010000: return writeCtrl11(id, value); // Control
            case 0x020000: return writeTlbBase0(id, value); // TLB base 0
            case 0x020001: return writeTlbBase1(id, value); // TLB base 1
            case 0x020002: return writeTlbCtrl(id, value); // TLB control
            case 0x030000: domainRegs[id] = value; core.arms[id].invalidatePc(); invalidateFast(id); return;
            case 0x050000: dataFaultRegs[id] = value & 0x1CFF; return;
            case 0x050001: instructionFaultRegs[id] = value & 0x100F; return;
            case 0x060000: faultAddressRegs[id] = value; return;
            case 0x060001: watchFaultAddressRegs[id] = value; return;
            case 0x070004: return writeWfi(id, value); // Wait for interrupt
            case 0x070501: return; // Invalidate i-cache line (stub)
            case 0x070800: return writeAddrTrans(id, value, 0); // Privileged read address translation
            case 0x070801: return writeAddrTrans(id, value, 1); // Privileged write address translation
            case 0x070802: return writeAddrTrans(id, value, 2); // User read address translation
            case 0x070803: return writeAddrTrans(id, value, 3); // User write address translation
            case 0x070504: core.arms[id].invalidatePc(); return; // Prefetch flush / IMB
            case 0x070A04: // Drain buffered external errors at the next instruction boundary.
                if (core.arms[id].executingInstruction) core.arms[id].abortDelay = 0;
                return;
            case 0x070A05: return; // Data memory barrier (stub)
            case 0x080500: return mmuInvalidate(id); // Invalidate i-TLB (stub)
            case 0x080501: return invalidateMva(id, value, false); // Invalidate i-TLB by MVA+ASID (stub)
            case 0x080502: return invalidateAsid(id, uint8_t(value)); // Invalidate i-TLB by ASID (stub)
            case 0x080503: return invalidateMva(id, value, true); // Invalidate i-TLB by MVA (stub)
            case 0x080600: return mmuInvalidate(id); // Invalidate d-TLB (stub)
            case 0x080601: return invalidateMva(id, value, false); // Invalidate d-TLB by MVA+ASID (stub)
            case 0x080602: return invalidateAsid(id, uint8_t(value)); // Invalidate d-TLB by ASID (stub)
            case 0x080603: return invalidateMva(id, value, true); // Invalidate d-TLB by MVA (stub)
            case 0x080700: return mmuInvalidate(id); // Invalidate TLB (stub)
            case 0x080701: return invalidateMva(id, value, false); // Invalidate TLB by MVA+ASID (stub)
            case 0x080702: return invalidateAsid(id, uint8_t(value)); // Invalidate TLB by ASID (stub)
            case 0x080703: return invalidateMva(id, value, true); // Invalidate TLB by MVA (stub)
            case 0x0D0000: fcseRegs[id] = value & 0xFE000000; core.arms[id].invalidatePc(); invalidateFast(id); return;
            case 0x0D0001: contextIdRegs[id] = value; core.arms[id].invalidatePc(); updateAsidTag(id); return;
            case 0x0D0002: return writeThreadId(id, 0, value); // Thread ID 0
            case 0x0D0003: return writeThreadId(id, 1, value); // Thread ID 1
            case 0x0D0004: return writeThreadId(id, 2, value); // Thread ID 2
        }
    }
    else { // ARM9
        if (cn == 6 && cm < 8 && cp == 0) {
            mpuRegions[cm] = value & 0xFFFFF03F;
            core.arms[id].invalidatePc();
            return;
        }
        if (cn == 5 && cm == 0 && cp < 4) {
            uint32_t expanded = value;
            if (cp < 2) {
                expanded = 0;
                for (unsigned n = 0; n < 8; ++n) expanded |= ((value >> (n * 2)) & 3) << (n * 4);
            }
            mpuPermissions[cp & 1] = expanded;
            core.arms[id].invalidatePc();
            return;
        }
        switch ((cn << 16) | (cm << 8) | cp) {
            case 0x020000: mpuCacheable[0] = value; return;
            case 0x020001: mpuCacheable[1] = value; return;
            case 0x030000: mpuBufferable = value; return;
            case 0x010000: return writeCtrl9(id, value); // Control
            case 0x070004: return writeWfi(id, value); // Wait for interrupt
            case 0x070501: return; // Invalidate i-cache line (stub)
            case 0x070601: return; // Invalidate d-cache line (stub)
            case 0x070802: return writeWfi(id, value); // Wait for interrupt
            case 0x0F0802: return writeWfi(id, value); // ARM946 alternate WFI
            case 0x070A01: return; // Clean d-cache line (stub)
            case 0x070A04: return; // Drain write buffer (stub)
            case 0x070E01: return; // Clean+invalidate d-cache line (stub)
            case 0x090100: return writeDtcm(id, value); // DTCM base/size
            case 0x090101: return writeItcm(id, value); // ITCM size
            case 0x0D0001: case 0x0D0101: processId9 = value; return;
        }
    }

    core.unknownRegister("CP15", id, (cn << 16) | (cm << 8) | cp, 4, true, value);

}

uint32_t Cp15::exclusiveAddress(CpuId id, uint32_t address, bool write, ExclusivePolicy *policy) {
    // Tags identify physical ranges, including across different virtual aliases.
    // STREX checks translation/write permission even with an open monitor. This
    // probe never reads target memory or changes cache tags/data watchpoints.
    if (!mmuEnables[id]) {
        if (policy) *policy = defaultMemoryAttributes(id) & 0x100 ? ExclusivePolicy::External : ExclusivePolicy::Local;
        return address;
    }
    address = modifiedAddress(id, address);
    try {
        MmuMap &map = mmuMaps[id][address >> 12];
        if (!mapValid(id, map))
            updateEntry(id, address);
        checkAccess(id, address, map, write, false, (core.arms[id].cpsr & 31) == 0x10);
        if (policy) {
            uint32_t attributes = memoryAttributes(id, map);
            *policy = !(attributes & 0x100) ? ExclusivePolicy::Local :
                cachePolicy11(id, attributes) == 3 ? ExclusivePolicy::Coherent : ExclusivePolicy::External;
        }
        return map.addr | (address & 0xFFF);
    } catch (ArmMemoryFault& fault) { fault.write = write; throw; }
}

uint32_t Cp15::defaultMemoryAttributes(CpuId id) const {
    if (!(ctrlRegs[id] & BIT(28))) return 0x100;
    // DDI0360F Table 3-39: MMU-off data defaults to shared Strongly Ordered,
    // even with C set. TRE may remap that default through PRRR/NMRR slot zero.
    MmuMap mapping = {};
    mapping.descriptor = BIT(16);
    mapping.attributes = BIT(6);
    return memoryAttributes(id, mapping);
}

void Cp15::checkDataAlignment(CpuId id, uint32_t address, unsigned size, bool write) {
    if (id == ARM9 || !(address & (size - 1))) return;
    uint32_t modified = modifiedAddress(id, address);
    // Strict alignment precedes translation. With U=1,A=0 the memory type is
    // needed, so resolve it before checking access permissions or splitting a
    // boundary-crossing operation into byte accesses.
    if (ctrlRegs[id] & BIT(1)) throw ArmMemoryFault(modified, 1, write);
    if (!(ctrlRegs[id] & BIT(22))) return;
    uint32_t attributes;
    if (mmuEnables[id]) {
        MmuMap &map = mmuMaps[id][modified >> 12];
        if (!mapValid(id, map))
            updateEntry(id, modified);
        attributes = memoryAttributes(id, map);
    } else attributes = defaultMemoryAttributes(id);
    if (!(attributes & 0x80)) throw ArmMemoryFault(modified, 1, write);
}

void Cp15::checkNaturalAlignment(CpuId id, uint32_t address, unsigned size, bool write) {
    // Multi-word and synchronization accesses require alignment when either A or U
    // is set. Unlike LDRD/STRD, doubleword exclusives always require eight bytes.
    if (id != ARM9 && (ctrlRegs[id] & (BIT(1) | BIT(22))) && (address & (size - 1)))
        throw ArmMemoryFault(modifiedAddress(id, address), 1, write);
}

void Cp15::checkDoubleAlignment(CpuId id, uint32_t address, bool write) {
    if (id == ARM9) return;
    // ARM11 TRM 4.2: U=1 requires word alignment; U=0,A=1 requires
    // doubleword alignment. Validate the whole operation before either word.
    uint32_t control = ctrlRegs[id];
    unsigned mask = (control & BIT(22)) ? 3 : 7;
    if ((control & (BIT(1) | BIT(22))) && (address & mask))
        throw ArmMemoryFault(modifiedAddress(id, address), 1, write);
}

void Cp15::writeCtrl11(CpuId id, uint32_t value) {
    // Set writable control bits on the ARM11
    ctrlRegs[id] = (ctrlRegs[id] & ~0x32C0BB07) | (value & 0x32C0BB07);
    invalidateFast(id);
    mmuEnables[id] = (ctrlRegs[id] & BIT(0));
    core.arms[id].invalidatePc();
    exceptAddrs[id] = (ctrlRegs[id] & BIT(13)) ? 0xFFFF0000 : 0x00000000;
}

void Cp15::writeCtrl9(CpuId id, uint32_t value) {
    // Set writable control bits on the ARM9
    ctrlRegs[id] = (ctrlRegs[id] & ~0xFF085) | (value & 0xFF085);
    exceptAddrs[id] = (ctrlRegs[id] & BIT(13)) ? 0xFFFF0000 : 0x00000000;
    dtcmRead = (ctrlRegs[id] & BIT(16)) && !(ctrlRegs[id] & BIT(17));
    dtcmWrite = (ctrlRegs[id] & BIT(16));
    itcmRead = (ctrlRegs[id] & BIT(18)) && !(ctrlRegs[id] & BIT(19));
    itcmWrite = (ctrlRegs[id] & BIT(18));

    // Update the memory map at the current TCM locations
    updateMap9(dtcmAddr, dtcmAddr + dtcmSize);
    updateMap9(0, itcmSize);
}

void Cp15::writeTlbBase0(CpuId id, uint32_t value) {
    // Set a core's translation table base 0 register
    tlbBase0Regs[id] = value;
    LOG_INFO("Changing ARM11 core %d translation table base 0 to 0x%X\n", id, tlbBase0Regs[id] & 0xFFFFFF80);
    // Table selection changes affect future walks, not existing TLB entries.
}

void Cp15::writeTlbBase1(CpuId id, uint32_t value) {
    // Set a core's translation table base 1 register
    tlbBase1Regs[id] = value & 0xFFFFC01A;
    LOG_INFO("Changing ARM11 core %d translation table base 1 to 0x%X\n", id, tlbBase1Regs[id] & 0xFFFFC000);
    // Table selection changes affect future walks, not existing TLB entries.
}

void Cp15::writeTlbCtrl(CpuId id, uint32_t value) {
    // Set a core's translation table control register
    tlbCtrlRegs[id] = value & 0x7;
    LOG_INFO("Changing ARM11 core %d translation table control to %d\n", id, tlbCtrlRegs[id]);
    // Table selection changes affect future walks, not existing TLB entries.
}

uint32_t Cp15::memoryAttributes(CpuId id, const MmuMap &mapping) const {
    bool page = mapping.attributes & BIT(4), large = mapping.attributes & BIT(5);
    bool extended = mapping.attributes & BIT(6);
    uint32_t descriptor = mapping.descriptor;
    unsigned tex = (!page || large) ? (descriptor >> 12) & 7 :
        extended ? (descriptor >> 6) & 7 : 0;
    unsigned cb = (descriptor >> 2) & 3;
    unsigned shared = extended && (descriptor & (page ? BIT(10) : BIT(16))) ? 0x100 : 0;
    unsigned attributes = 0;
    // DDI0360F Tables 5-3/5-4 and 3-32. PAR reports the descriptor's
    // policy, including WT, even though L1 treats WT as noncacheable.
    if (tex >= 4) attributes = 0x80 | shared | (cb << 4) | ((tex & 3) << 2);
    else if (tex == 0) {
        const unsigned policies[] = {0x100, 0x140, 0xA8, 0xBC};
        attributes = policies[cb] | (cb >= 2 ? shared : 0);
    } else if (tex == 1 && (cb == 0 || cb == 3))
        attributes = (cb ? 0x94 : 0x80) | shared;
    else if (tex == 2 && cb == 0) attributes = 0x40;
    if (ctrlRegs[id] & BIT(28)) {
        unsigned index = ((tex & 1) << 2) | cb;
        unsigned type = (primaryRemap[id] >> (index * 2)) & 3;
        unsigned s = shared ? 1 : 0;
        if (index == 6) attributes = 0; // Reserved remapping slot.
        else if (type == 0) attributes = 0x100;
        else if (type == 1) attributes = 0x40 | (((primaryRemap[id] >> (16 + s)) & 1) << 8);
        else if (type == 2) attributes = 0x80 | (((primaryRemap[id] >> (18 + s)) & 1) << 8) |
            (((normalRemap[id] >> (index * 2)) & 3) << 4) |
            (((normalRemap[id] >> (16 + index * 2)) & 3) << 2);
        else attributes = 0;
    }
    return attributes;
}

void Cp15::writeAddrTrans(CpuId id, uint32_t value, uint8_t access) {
    // Address-translation operations take a VA, before FCSE modification.
    value = modifiedAddress(id, value);
    try {
        MmuMap mapping = {};
        uint32_t physical;
        if (mmuEnables[id]) {
            MmuMap &cached = mmuMaps[id][value >> 12];
            if (!mapValid(id, cached)) updateEntry(id, value);
            mapping = cached;
            physical = cached.addr | (value & 0xFFF);
        } else physical = mmuTranslate(id, value, &mapping);
        checkAccess(id, value, mapping, access & 1, false, access & 2);
        // Reserved TEX/C/B combinations retain a deterministic zero encoding.
        physAddrRegs[id] = (physical & ~0xFFFU) | memoryAttributes(id, mapping);
    }
    catch (const ArmMemoryFault& fault) {
        // PAR.F and FS report translation failures without taking an exception.
        physAddrRegs[id] = 1 | ((fault.status & 15) << 1) | ((fault.status & BIT(10)) >> 5);
    }
}

void Cp15::writeThreadId(CpuId id, int i, uint32_t value) {
    // Set one of a core's thread ID registers
    // Guest instruction permissions are checked by the coprocessor dispatcher.
    threadIdRegs[id][i] = value;
}

void Cp15::writeWfi(CpuId id, uint32_t value) {
    // Halt the CPU
    auto& cpu = core.arms[id];
    if (!cpu.pendingAbort || cpu.abortDelay || (cpu.cpsr & BIT(8))) core.interrupts.halt(id);
}

void Cp15::writeDtcm(CpuId id, uint32_t value) {
    // Set the DTCM address and size with a minimum of 4KB
    dtcmReg = value;
    uint32_t oldAddr = dtcmAddr, oldSize = dtcmSize;
    dtcmAddr = dtcmReg & 0xFFFFF000;
    dtcmSize = std::max(0x1000, 0x200 << ((dtcmReg >> 1) & 0x1F));
    LOG_INFO("Remapping ARM9 DTCM to 0x%X with size 0x%X\n", dtcmAddr, dtcmSize);

    // Update the memory map at the old and new DTCM areas
    updateMap9(oldAddr, oldAddr + oldSize);
    updateMap9(dtcmAddr, dtcmAddr + dtcmSize);
}

void Cp15::writeItcm(CpuId id, uint32_t value) {
    // Set the ITCM size with a minimum of 4KB
    itcmReg = value;
    uint32_t oldSize = itcmSize;
    itcmSize = std::max(0x1000, 0x200 << ((itcmReg >> 1) & 0x1F));
    LOG_INFO("Remapping ARM9 ITCM with size 0x%X\n", itcmSize);

    // Update the memory map at the old and new ITCM areas
    updateMap9(0, std::max(oldSize, itcmSize));
}
