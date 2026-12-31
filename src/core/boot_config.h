#pragma once

#include <string>
#include <memory>
#include <array>
#include <cstdint>
#include <map>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <stdexcept>
#include "settings.h"

class FirmImage;

enum UnhandledTrap { TrapArm9 = 1, TrapArm11 = 2 };

// Session-owned sparse storage. All access occurs on the emulation thread.
// The backing file is never opened writable when this overlay is attached.
struct StorageOverlay {
    using Page = std::array<uint8_t, 512>;
    std::map<std::string, std::map<uint64_t, Page>> files;

    static void readBase(FILE* file, uint64_t offset, void* data, size_t size) {
        memset(data, 0, size);
        if (!file) return;
#ifdef WINDOWS
        int status = _fseeki64(file, offset, SEEK_SET);
#else
        int status = fseeko(file, offset, SEEK_SET);
#endif
        if (status != 0) throw std::runtime_error("Storage image seek failed");
        clearerr(file);
        size_t count = fread(data, 1, size, file);
        if (count < size && ferror(file)) throw std::runtime_error("Storage image read failed");
    }
    void read(const std::string& path, FILE* file, uint64_t offset, void* data, size_t size) {
        readBase(file, offset, data, size);
        auto found = files.find(path);
        if (found == files.end()) return;
        auto* bytes = static_cast<uint8_t*>(data);
        while (size) {
            size_t within = offset % 512, count = std::min(size, 512 - within);
            auto page = found->second.find(offset / 512);
            if (page != found->second.end()) memcpy(bytes, page->second.data() + within, count);
            offset += count; bytes += count; size -= count;
        }
    }
    void write(const std::string& path, FILE* file, uint64_t offset, const void* data, size_t size) {
        auto& pages = files[path];
        const auto* bytes = static_cast<const uint8_t*>(data);
        while (size) {
            size_t within = offset % 512, count = std::min(size, 512 - within);
            auto page = pages.find(offset / 512);
            if (page == pages.end()) {
                Page initial;
                readBase(file, offset - within, initial.data(), initial.size());
                page = pages.emplace(offset / 512, initial).first;
            }
            memcpy(page->second.data() + within, bytes, count);
            offset += count; bytes += count; size -= count;
        }
    }
};

// A boot owns a snapshot of its paths and hardware model. Session overrides never enter Settings.
struct BootConfig {
    std::string sd, nand, boot9, boot11, stateDirectory;
    std::shared_ptr<const FirmImage> firm;
    std::shared_ptr<StorageOverlay> storage;
    int systemType = Settings::systemType;
    int unitType = Settings::unitType;
    int dataCacheModel = Settings::dataCacheModel; // 0: Throughout, 1: Until the ARM11 leaves its boot ROM
    bool trapUnknownRegisters = false;
    bool sdInserted = true, sdWriteProtected = false;
    unsigned trapUnhandled = TrapArm9 | TrapArm11;
    bool headless = false;
    bool forceSoftware = false;
    bool audioPacing = true;
    BootConfig(): sd(Settings::sdPath), nand(Settings::nandPath),
        boot9(Settings::boot9Path), boot11(Settings::boot11Path), stateDirectory(Settings::basePath) {}
};
