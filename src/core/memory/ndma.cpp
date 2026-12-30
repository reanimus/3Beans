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

void Ndma::reset() {
    // Reset relevant state for a system reboot
    memset(srcAddrs, 0, sizeof(srcAddrs));
    memset(dstAddrs, 0, sizeof(dstAddrs));
    memset(ndmaSad, 0, sizeof(ndmaSad));
    memset(ndmaDad, 0, sizeof(ndmaDad));
    memset(ndmaTcnt, 0, sizeof(ndmaTcnt));
    memset(ndmaWcnt, 0, sizeof(ndmaWcnt));
    memset(ndmaFdata, 0, sizeof(ndmaFdata));
    memset(ndmaCnt, 0, sizeof(ndmaCnt));
    drqMask = 0xFFFF0000;
    runMask = 0;
}

bool Ndma::shouldTransfer(int i, uint8_t type) {
    // Check if a channel is enabled and using the triggered DRQ type
    if (~ndmaCnt[i] & BIT(31)) return false;
    uint8_t mode = (ndmaCnt[i] >> 24) & 0x1F;
    if (mode != 0xF) return mode == type;

    // Device-to-device transfers require both the producer and consumer.
    // 3dbrew NDMA Registers / libn3ds NDMA_START_* request pairings.
    static const uint8_t requests[][2] = {
        {4,8}, {5,8}, {9,4}, {9,5},   // CTRCARD <-> AES
        {4,10}, {5,10}, {11,4}, {11,5}, // CTRCARD <-> SHA
        {6,8}, {7,8}, {9,6}, {9,7},   // SDMMC <-> AES
        {6,10}, {7,10}, {11,6}, {11,7}, // SDMMC <-> SHA
        {9,10}, {11,8}               // AES <-> SHA
    };
    unsigned sub = ndmaCnt[i] & 0x1F;
    if (sub >= sizeof(requests) / sizeof(requests[0])) return false;
    uint32_t mask = BIT(requests[sub][0]) | BIT(requests[sub][1]);
    return (mask & BIT(type)) && (drqMask & mask) == mask;
}

bool Ndma::requestActive(int i) {
    unsigned mode = (ndmaCnt[i] >> 24) & 0x1F;
    if (mode < 4 || mode >= 16) return true; // Timer events / immediate mode.
    for (unsigned type = 4; type <= 12; ++type)
        if ((drqMask & BIT(type)) && shouldTransfer(i, type)) return true;
    return false;
}

void Ndma::setDrq(uint8_t type) {
    // Set a DRQ type's active bit
    drqMask |= BIT(type);
    bool scheduled = runMask;

    // Schedule transfers on newly activated channels
    for (int i = 0; i < 8; i++)
        if (shouldTransfer(i, type)) runMask |= BIT(i);
    if (!scheduled && runMask)
        core.schedule(NDMA_UPDATE, 1);
}

void Ndma::clearDrq(uint8_t type) {
    // Clear a DRQ type's active bit
    drqMask &= ~BIT(type);
}

void Ndma::update() {
    // Consume this batch before touching peripherals: their FIFO accesses can
    // raise requests for the next batch while a transfer is executing.
    uint8_t pending = runMask;
    runMask = 0;
    for (int i = 0; pending >> i; i++) {
        if (~pending & BIT(i) || !(ndmaCnt[i] & BIT(31)) || !requestActive(i)) continue;
        transferBlock(i);
    }
}

void Ndma::transferBlock(int i) {
    // Set the destination address step or handle special cases
    int dstStep;
    switch ((ndmaCnt[i] >> 10) & 0x3) {
        case 0: dstStep = 4; break; // Increment
        case 1: dstStep = -4; break; // Decrement
        case 2: dstStep = 0; break; // Fixed

    default: // Reserved
        LOG_CRIT("NDMA channel %d triggered with unhandled destination step\n", i);
        return;
    }

    // Set the source address step or handle special cases
    int srcStep;
    switch ((ndmaCnt[i] >> 13) & 0x3) {
        case 0: srcStep = 4; break; // Increment
        case 1: srcStep = -4; break; // Decrement
        case 2: srcStep = 0; break; // Fixed

    default: // Fill
        srcStep = 0;
        break;
    }

    // Perform an NDMA transfer based on the repeat mode
    uint32_t count = ndmaWcnt[i] ? ndmaWcnt[i] : 0x1000000;
    wordCounts[i] = ndmaWcnt[i];
    bool fill = ((ndmaCnt[i] >> 13) & 3) == 3;
    if (ndmaCnt[i] & (BIT(28) | BIT(29))) { // Immediate/infinite
        // Transfer a block and adjust source and destination addresses
        while (count--) {
            uint32_t value = fill ? ndmaFdata[i] : core.dmaRead<uint32_t>("NDMA", i, ARM9, srcAddrs[i]);
            core.dmaWrite<uint32_t>("NDMA", i, ARM9, dstAddrs[i], value);
            srcAddrs[i] += srcStep;
            dstAddrs[i] += dstStep;
            wordCounts[i] = (wordCounts[i] - 1) & 0xFFFFFF;
        }

        // Trigger an interrupt if enabled and end if immediate
        if (ndmaCnt[i] & BIT(30))
            core.interrupts.sendInterrupt(ARM9, i);
        if (ndmaCnt[i] & BIT(28))
            ndmaCnt[i] &= ~BIT(31);
    }
    else { // Repeat until total
        while (count--) {
            // Transfer a word and adjust source and destination addresses
            uint32_t value = fill ? ndmaFdata[i] : core.dmaRead<uint32_t>("NDMA", i, ARM9, srcAddrs[i]);
            core.dmaWrite<uint32_t>("NDMA", i, ARM9, dstAddrs[i], value);
            srcAddrs[i] += srcStep;
            dstAddrs[i] += dstStep;
            wordCounts[i] = (wordCounts[i] - 1) & 0xFFFFFF;

            // Trigger an interrupt and end if the word total is reached
            if (--totalCounts[i] &= 0xFFFFFFF) continue;
            LOG_INFO("NDMA channel %d finished transferring\n", i);
            if (ndmaCnt[i] & BIT(30))
                core.interrupts.sendInterrupt(ARM9, i);
            ndmaCnt[i] &= ~BIT(31);
            break;
        }
    }

    // Reload destination and source addresses if enabled
    if (ndmaCnt[i] & BIT(12)) dstAddrs[i] = ndmaDad[i];
    if (ndmaCnt[i] & BIT(15)) srcAddrs[i] = ndmaSad[i];
}

void Ndma::writeGcnt(uint32_t mask, uint32_t value) {
    // Arbitration/cycle fields are retained; block timing is not modeled yet.
    mask &= 0x800F0001;
    ndmaGcnt = (ndmaGcnt & ~mask) | (value & mask);
}

void Ndma::writeSad(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxSAD registers
    mask &= 0xFFFFFFFC;
    ndmaSad[i] = (ndmaSad[i] & ~mask) | (value & mask);
}

void Ndma::writeDad(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxDAD registers
    mask &= 0xFFFFFFFC;
    ndmaDad[i] = (ndmaDad[i] & ~mask) | (value & mask);
}

void Ndma::writeTcnt(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxTCNT registers
    mask &= 0xFFFFFFF;
    ndmaTcnt[i] = (ndmaTcnt[i] & ~mask) | (value & mask);
}

void Ndma::writeWcnt(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxWCNT registers
    mask &= 0xFFFFFF;
    ndmaWcnt[i] = (ndmaWcnt[i] & ~mask) | (value & mask);
}

void Ndma::writeFdata(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxFDATA registers
    ndmaFdata[i] = (ndmaFdata[i] & ~mask) | (value & mask);
}

void Ndma::writeCnt(int i, uint32_t mask, uint32_t value) {
    // Write to one of the NDMAxCNT registers and check if a transfer started
    mask &= 0xFF0FFFFF;
    uint32_t old = ndmaCnt[i];
    ndmaCnt[i] = (ndmaCnt[i] & ~mask) | (value & mask);
    if (!(ndmaCnt[i] & BIT(31))) runMask &= ~BIT(i);
    if (!(~old & ndmaCnt[i] & BIT(31))) return;

    // Reload internal addresses and trigger immediate transfers right away
    srcAddrs[i] = ndmaSad[i];
    dstAddrs[i] = ndmaDad[i];
    totalCounts[i] = ndmaTcnt[i];
    wordCounts[i] = ndmaWcnt[i];
    uint8_t mode = (ndmaCnt[i] >> 24) & 0x1F;
    if (mode >= 0x10) setDrq(mode);

    // Other modes wait for the next startup event, even if a request is already
    // active. Process9 relies on this: it enables SDMMC DMA for later blocks while
    // the first is still in the FIFO, and AES DMA before starting (and flushing) AES.

    // Log started channel information and catch unimplemented modes
    if (mode == 0xF) {
        uint8_t sub = (ndmaCnt[i] & 0x1F);
        LOG_INFO("NDMA channel %d starting in sub-mode 0x%X, transferring from 0x%X to 0x%X with size "
            "0x%X in blocks of 0x%X\n", i, sub, ndmaSad[i], ndmaDad[i], ndmaTcnt[i] << 2, ndmaWcnt[i] << 2);
        if (sub >= 0x12)
            LOG_CRIT("NDMA channel %d started in unimplemented sub-mode: 0x%X\n", i, sub);
    }
    else {
        LOG_INFO("NDMA channel %d starting in mode 0x%X, transferring from 0x%X to 0x%X with size "
            "0x%X in blocks of 0x%X\n", i, mode, ndmaSad[i], ndmaDad[i], ndmaTcnt[i] << 2, ndmaWcnt[i] << 2);
        if (mode == 0x5 || (mode > 0xC && mode < 0xF))
            LOG_CRIT("NDMA channel %d started in unimplemented mode: 0x%X\n", i, mode);
    }
}
