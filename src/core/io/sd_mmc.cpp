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

SdMmc::~SdMmc() {
    // Close the NAND and SD files
    if (id == 1) return;
    if (nand) fclose(nand);
    if (sd) fclose(sd);
}

void SdMmc::reset() {
    // Reset relevant state for a system reboot
    memset(sdResponse, 0, sizeof(sdResponse));
    dataFifo16 = {}, dataFifo32 = {};
    cards[0] = cards[1] = Card();
    curAddress = curBlock = 0;
    sdCmd = sdCmdParam = 0;
    sdData16Blkcnt = sdIrqMask = 0;
    sdData16Blklen = sdErrDetail = sdData16Fifo = 0;
    sdData32Irq = sdData32Blklen = sdData32Fifo = 0;
    opCond = 0x80000000;
    sdPortSelect = 0x200;
    sdIrqStatus = 0; // Slot pins are merged in readIrqStatus
    sdDataCtl = 0x1010;
}

SdMmc::Card& SdMmc::card(int port) { return core.sdMmcs[0].cards[port]; }
SdMmc::Card& SdMmc::card() { return card(sdPortSelect & 1); }

bool SdMmc::isCardInserted() const { return core.sdMmcs[0].sdInserted; }
bool SdMmc::isCardWriteProtected() const { return core.sdMmcs[0].sdWriteProtected; }

uint32_t SdMmc::readIrqStatus() const {
    // These pins describe the external SD slot, even when NAND is selected.
    // The mechanical lock tab is a host input, not a card-internal lock.
    return sdIrqStatus | (cardDetected ? BIT(5) : 0) |
        (isCardInserted() && !isCardWriteProtected() ? BIT(7) : 0);
}

void SdMmc::startCardDetection() {
    if (!isCardInserted() || cardDetected || !(sdSoftReset & 1)) return;
    core.cancel(Task(SDMMC0_CARD_DETECT + id));
    unsigned count = sdOption & 15;
    // HCLK = master/4. The default count 14 qualifies an insertion in ~250ms.
    uint64_t delay = uint64_t(count == 15 ? 256 : 1024U << count) * 4;
    core.schedule(Task(SDMMC0_CARD_DETECT + id), delay);
}

void SdMmc::detectCard() {
    if (!isCardInserted() || cardDetected || !(sdSoftReset & 1)) return;
    cardDetected = true;
    sendInterrupt(4);
}

void SdMmc::setCardState(bool inserted, bool writeProtected) {
    auto& owner = core.sdMmcs[0];
    if (inserted && !owner.sd) throw std::runtime_error("Cannot insert SD card without an open SD image");
    owner.sdWriteProtected = writeProtected;
    if (owner.sdInserted == inserted) return; // A lock-tab change is not a card edge.
    owner.sdInserted = inserted;
    owner.cards[0] = Card(); // Removing power resets this physical card's protocol state.
    for (int i = 0; i < 2; ++i) {
        auto& controller = core.sdMmcs[i];
        core.cancel(Task(SDMMC0_CARD_DETECT + i));
        if (inserted) controller.startCardDetection();
        else {
            if (controller.transferActive && controller.transferPort == 0) controller.abortTransfer();
            bool wasDetected = controller.cardDetected;
            controller.cardDetected = false;
            if (wasDetected && (controller.sdSoftReset & 1)) controller.sendInterrupt(3);
        }
    }
}

static uint64_t legacyCapacity(uint64_t bytes, unsigned& length, unsigned& mult) {
    bytes = std::max<uint64_t>(2048, std::min<uint64_t>(bytes, UINT64_C(0x80000000)));
    length = 9; mult = 0;
    while ((bytes >> (length + mult + 2)) > 4096) {
        if (mult < 7) ++mult;
        else ++length;
    }
    return (bytes >> (length + mult + 2)) << (length + mult + 2);
}

uint64_t SdMmc::capacity(int port) const {
    uint64_t bytes = port ? nandSize : sdSize;
    if (!port && bytes > UINT64_C(0x80000000))
        return std::min<uint64_t>(bytes >> 19, UINT64_C(1) << 22) << 19;
    unsigned length, mult;
    // Never expose an image tail beyond the geometry reported in CSD, or
    // extend tiny synthetic images to the minimum encodable 2 KiB capacity.
    return std::min(bytes, legacyCapacity(bytes, length, mult));
}

void SdMmc::pushCardStatus(uint32_t errors) {
    card().status |= errors & 0xE0000000U;
    pushResponse(card().status | errors);
    // Clear when the card reports status, even if the host did not capture
    // its R1. These are independent of sticky controller IRQ/error bits.
    card().status &= ~0xE0000000U;
}

uint32_t SdMmc::transferError(uint64_t address, uint32_t length, int port, bool hc, bool write) const {
    uint64_t offset = hc ? address << 9 : address, size = capacity(port);
    uint32_t errors = offset >= size || length > size - offset ? BIT(31) : 0;
    // SD 2.00 4.3.4: a first misaligned write is rejected in TRAN state.
    // Read misalignment is handled separately, per Table 4-2.
    if (!port && !hc && write && (offset % 512) + length > 512) errors |= BIT(30);
    return errors;
}

void SdMmc::dataError(uint32_t errors, bool crc) {
    card(transferPort).status |= errors;
    bool write = transferWrite;
    abortTransfer(); // Keep the card in DATA/RCV until a stop command.
    sdErrDetail |= BIT(crc ? 10 : write ? 21 : 20);
    sendInterrupt(crc ? 17 : 19);
}

bool SdMmc::init(SdMmc &other) {
    // Try to open an SD image to share between ports
    other.sd = sd = fopen(core.bootConfig.sd.c_str(), core.bootConfig.storage ? "rb" : "rb+");
    other.id = 1;

    auto imageSize = [](FILE* file) -> uint64_t {
        if (!file) return 0;
#ifdef WINDOWS
        if (_fseeki64(file, 0, SEEK_END)) return 0;
        int64_t size = _ftelli64(file);
#else
        if (fseeko(file, 0, SEEK_END)) return 0;
        int64_t size = ftello(file);
#endif
        return size < 0 ? 0 : uint64_t(size);
    };
    other.sdSize = sdSize = imageSize(sd);
    // Configured images begin as already inserted, qualified cards. Runtime
    // insertions use the controller's detect counter; missing images are absent.
    sdInserted = cardDetected = other.cardDetected = sd && core.bootConfig.sdInserted;
    sdWriteProtected = core.bootConfig.sdWriteProtected;

    // Try to open a GM9 NAND dump and load CID and OTP data
    if (!(other.nand = nand = fopen(core.bootConfig.nand.c_str(), core.bootConfig.storage ? "rb" : "rb+"))) return false;
    other.nandSize = nandSize = imageSize(nand);
    auto readNand = [&](uint64_t offset, void* data, size_t size) {
        if (core.bootConfig.storage) core.bootConfig.storage->read(core.bootConfig.nand, nand, offset, data, size);
        else StorageOverlay::readBase(nand, offset, data, size);
    };
    readNand(0xC00, mmcCid, sizeof(mmcCid));
    memcpy(other.mmcCid, mmcCid, sizeof(mmcCid));
    uint32_t otp[0x40];
    readNand(0xE00, otp, sizeof(otp));
    core.memory.loadOtp(otp);

    // Determine if this is a new 3DS NAND by checking for data in sector 0x96
    uint32_t sect96[8];
    readNand(0x12C00, sect96, sizeof(sect96));
    for (int i = 0; i < 8; i++)
        if (sect96[i] != 0 && sect96[i] != -1) return true;
    return false;
}

void SdMmc::sendInterrupt(int bit) {
    bool active = statusIrqActive();
    // Set the interrupt's request bit
    sdIrqStatus |= BIT(bit);

    // Send an interrupt to the ARM9 if the new bit is unmasked
    if (!active && statusIrqActive())
        core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
}

void SdMmc::abortTransfer() {
    core.cancel(Task(SDMMC0_READ_BLOCK + id));
    core.cancel(Task(SDMMC0_WRITE_BLOCK + id));
    core.ndma.clearDrq(0x6 + id);
    curBlock = 0;
    transferActive = false;
}

void SdMmc::clearFifos() {
    dataFifo16 = {};
    dataFifo32 = {};
    sdData32Irq &= ~(BIT(8) | BIT(9));
}

void SdMmc::prepareRead() {
    abortTransfer();
    clearFifos();
    fifoReadData = transferActive = true;
    transferPort = sdPortSelect & 1;
    transferHc = card().highCapacity;
    transferLength = transferHc ? 512 : card().blockLength;
    transferWrite = false;
    firstReadBlock = true;
    registerRead = false;
}

void SdMmc::scheduleRegisterEnd() {
    // DATAEND marks the end of the data block from the card (GBATEK), not of the
    // host draining the FIFO; GodMode9 never reads its CMD6 data. Allow for the
    // CRC and end bit after the last data. Draining the FIFO first ends it sooner.
    registerRead = true;
    unsigned divider = (sdClockCtl & 0xFF) ? (sdClockCtl & 0xFF) * 4 : 2;
    core.schedule(Task(SDMMC0_READ_BLOCK + id), 17 * divider * 4);
}

void SdMmc::prepareWrite() {
    // A preceding read must not become the payload of a new write. Preserve
    // host write data prefetched into the FIFO before CMD24/CMD25.
    if (fifoReadData) clearFifos();
    fifoReadData = false;
}

void SdMmc::writeClockCtl(uint16_t mask, uint16_t value) {
    mask &= 0x7FF;
    sdClockCtl = (sdClockCtl & ~mask) | (value & mask);
    if (!(sdSoftReset & 1)) sdClockCtl &= ~0x500;
}

void SdMmc::writeOption(uint16_t mask, uint16_t value) {
    uint16_t previous = sdOption;
    mask &= 0x81FF;
    sdOption = (sdOption & ~mask) | (value & mask);
    if (!(sdSoftReset & 1)) sdOption = 0x40EE;
    if ((previous ^ sdOption) & 15) startCardDetection();
}

void SdMmc::writeStopAction(uint16_t mask, uint16_t value) {
    mask &= 0x101;
    sdStopAction = (sdStopAction & ~mask) | (value & mask);
    if (!(sdSoftReset & 1)) sdStopAction = 0;
    else if (value & mask & 1) {
        int port = transferActive ? transferPort : sdPortSelect & 1;
        abortTransfer();
        card(port).status = (card(port).status & ~0x1E00) | (4 << 9) | BIT(8);
    }
}

void SdMmc::writeSoftReset(uint16_t mask, uint16_t value) {
    bool enabled = sdSoftReset & 1;
    sdSoftReset = 6 | (((sdSoftReset & ~mask) | (value & mask)) & 1);
    if (sdSoftReset & 1) {
        if (!enabled) startCardDetection();
        return;
    }
    core.cancel(Task(SDMMC0_CARD_DETECT + id));
    abortTransfer();
    sdStopAction = 0;
    memset(sdResponse, 0, sizeof(sdResponse));
    sdIrqStatus = 0; // Physical status inputs survive host reset.
    sdErrDetail = BIT(13);
    sdClockCtl &= ~0x500;
    sdOption = 0x40EE;
    // Host reset does not reset the card's negotiated addressing or erase FIFO
    // contents. The queue model cannot reproduce hardware's FIFO pointer rewind.
}

void SdMmc::startWrite() {
    prepareWrite();
    transferActive = true;
    transferPort = sdPortSelect & 1;
    transferHc = card().highCapacity;
    transferLength = transferHc ? 512 : card().blockLength;
    transferWrite = true;
    // Change to write state and trigger an initial DRQ
    card().status = (card().status & ~0x1E00) | (0x6 << 9);
    core.ndma.setDrq(0x6 + id);

    // Write a block right away if the FIFO is full, or trigger a FIFO empty interrupt
    if (sdDataCtl & BIT(1)) { // 32-bit
        if ((dataFifo32.size() << 2) >= sdData32Blklen)
            core.schedule(Task(SDMMC0_WRITE_BLOCK + id), 1);
        else if (dataFifo32.empty() && (sdData32Irq & BIT(12)))
            core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
    }
    else { // 16-bit
        if ((dataFifo16.size() << 1) >= sdData16Blklen)
            core.schedule(Task(SDMMC0_WRITE_BLOCK + id), 1);
        else if (dataFifo16.empty())
            sendInterrupt(25);
    }
}

uint32_t SdMmc::popFifo(unsigned bytes) {
    // Handle 32-bit FIFO mode
    if (sdDataCtl & BIT(1)) {
        // Pop a value from the 32-bit FIFO and check if empty
        if (dataFifo32.empty()) return 0;
        uint32_t value = dataFifo32.front();
        dataFifo32.pop();
        sdData32Irq &= ~BIT(8); // Not full
        if (!dataFifo32.empty()) return value;

        // Trigger a 32-bit FIFO empty interrupt if enabled and finish a block
        sdData32Irq &= ~BIT(9); // Empty
        if (sdData32Irq & BIT(12))
            core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
        return value;
    }

    // Pop two values from the 16-bit FIFO and check if empty
    if (dataFifo16.empty()) return 0;
    uint32_t value = dataFifo16.front();
    dataFifo16.pop();
    if (bytes > 2 && !dataFifo16.empty()) {
        value |= dataFifo16.front() << 16;
        dataFifo16.pop();
    }
    if (!dataFifo16.empty()) return value;

    // Trigger a 16-bit FIFO empty interrupt and finish a block
    sendInterrupt(25);
    return value;
}

void SdMmc::pushFifo(uint32_t value, unsigned bytes) {
    // Handle 32-bit FIFO mode
    if (sdDataCtl & BIT(1)) {
        // Push a value to the 32-bit FIFO and check if full
        uint32_t size = (dataFifo32.size() << 2);
        if (size >= 0x200) return;
        dataFifo32.push(value);
        sdData32Irq |= BIT(9); // Not empty
        if (size + 4 < sdData32Blklen) return;

        // Trigger a 32-bit FIFO full interrupt if enabled and finish a block
        sdData32Irq |= BIT(8);
        if (sdData32Irq & BIT(11))
            core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
        return;
    }

    // Push two values to the 16-bit FIFO and check if full
    uint32_t size = (dataFifo16.size() << 1);
    if (size >= 0x200) return;
    dataFifo16.push(value);
    if (bytes > 2) dataFifo16.push(value >> 16);
    if (size + (bytes > 2 ? 4 : 2) < sdData16Blklen) return;

    // Trigger a 16-bit FIFO full interrupt and finish a block
    sendInterrupt(24);
}

void SdMmc::pushResponse(uint32_t value) {
    if (responseType == 3) return; // Host requested no response.
    // Push a value to the response registers, shifting old data over
    sdResponse[3] = sdResponse[2];
    sdResponse[2] = sdResponse[1];
    sdResponse[1] = sdResponse[0];
    sdResponse[0] = value;
}

void SdMmc::pushLongResponse(const uint32_t words[4]) {
    // Native CID/CSD words are little-word order. TMIO exposes bits 127:8;
    // the controller removes the CRC/end byte from its R2 response registers.
    for (int i = 3; i >= 0; --i)
        pushResponse((words[i] >> 8) | (i == 3 ? 0 : words[i + 1] << 24));
}

void SdMmc::readBlock() {
    if (!transferActive || !(sdSoftReset & 1)) return;
    if (registerRead) {
        transferActive = false;
        return sendInterrupt(2);
    }
    uint32_t len = transferLength;
    uint64_t offset = transferHc ? curAddress << 9 : curAddress;
    uint32_t errors = transferError(curAddress, len, transferPort, transferHc, false);
    bool misaligned = !transferPort && !transferHc && (offset % 512) + len > 512;
    if (misaligned && !firstReadBlock) errors |= BIT(30);
    if (errors) {
        card(transferPort).status = (card(transferPort).status & ~0x1E00) | (5 << 9);
        return dataError(errors);
    }
    // Table 4-2 permits a first partial read at any byte address. On a
    // boundary crossing only the prefix is valid; this profile supplies zero
    // invalid bytes and a bad data CRC, with ADDRESS_ERROR in the next R1.
    unsigned valid = misaligned ? 512 - (offset % 512) : len;
    uint8_t data[512] = {};
    if (FILE *src = transferPort ? nand : sd) {
        if (core.bootConfig.storage)
            core.bootConfig.storage->read(transferPort ? core.bootConfig.nand : core.bootConfig.sd,
                src, offset, data, valid);
        else StorageOverlay::readBase(src, offset, data, valid);
    }

    for (unsigned i = 0; i < len; i += 4) {
        uint32_t value = 0;
        unsigned count = std::min(4U, len - i);
        for (unsigned b = 0; b < count; ++b) value |= uint32_t(data[i+b]) << (b*8);
        pushFifo(value, count);
    }
    --curBlock;
    firstReadBlock = false;
    curAddress += transferHc ? 1 : len;
    card(transferPort).status = (card(transferPort).status & ~0x1E00) | ((curBlock || misaligned ? 5 : 4) << 9);
    if (misaligned) dataError(BIT(30), true);
    core.ndma.setDrq(0x6 + id);
}

void SdMmc::writeBlock() {
    if (!transferActive || !(sdSoftReset & 1)) return;
    uint32_t len = transferLength;
    uint32_t errors = transferError(curAddress, len, transferPort, transferHc, true);
    if (errors) return dataError(errors);

    uint8_t data[512];
    for (unsigned i = 0; i < len; i += 4) {
        uint32_t value = popFifo(std::min(4U, len - i));
        for (unsigned b = 0; b < std::min(4U, len - i); ++b) data[i+b] = value >> (b*8);
    }

    if (FILE *dst = transferPort ? nand : sd) {
        uint64_t offset = transferHc ? curAddress << 9 : curAddress;
        if (core.bootConfig.storage) {
            core.bootConfig.storage->write(transferPort ? core.bootConfig.nand : core.bootConfig.sd,
                dst, offset, data, len);
        } else {
#ifdef WINDOWS
            int status = _fseeki64(dst, offset, SEEK_SET);
#else
            int status = fseeko(dst, offset, SEEK_SET);
#endif
            if (status || fwrite(data, 1, len, dst) != len)
                throw std::runtime_error("Storage image write failed");
        }
    }

    --curBlock;
    card(transferPort).status = (card(transferPort).status & ~0x1E00) | ((curBlock ? 6 : 4) << 9);
    curAddress += transferHc ? 1 : len;
    if (!curBlock) {
        transferActive = false;
        core.ndma.clearDrq(0x6 + id);
        return sendInterrupt(2);
    }
    core.ndma.setDrq(0x6 + id);
}

void SdMmc::runCommand() {
    if (!(sdCmd & 0x3F)) { // GO_IDLE_STATE also cancels a pending APP_CMD.
        abortTransfer();
        auto& other = core.sdMmcs[!id];
        if (other.transferActive && other.transferPort == (sdPortSelect & 1)) other.abortTransfer();
        card() = Card();
        return; // No response.
    }
    // Ensure the command is being run in normal mode
    if (card().status & BIT(5)) {
        LOG_WARN("Tried to run %s port %d CMD in app mode\n", (sdPortSelect & BIT(0)) ? "MMC" : "SD", id);
        card().status &= ~BIT(5);
        return;
    }

    // Execute a normal SD/MMC command
    switch (uint8_t cmd = sdCmd & 0x3F) {
        case 2: return getCid(); // ALL_GET_CID
        case 3:
            if (sdPortSelect & 1) return pushResponse(0x80000000); // Existing MMC RCA behavior
            card().status = (card().status & ~0x1F00) | (3 << 9) | BIT(8); // Standby, ready for data
            return pushResponse(0x00010000 | card().status);
        case 6: return switchFunction(); // SD SWITCH_FUNC
        case 7:
            card().status = (card().status & ~0x1F00) | ((sdCmdParam ? 4 : 3) << 9) | BIT(8);
            return pushCardStatus();
        case 8: return setIfCond(); // SET_IF_COND
        case 9: return getCsd(); // GET_CSD
        case 10: return getCid(); // GET_CID
        case 12: // STOP_TRANSMISSION
            abortTransfer();
            if (core.sdMmcs[!id].transferActive && core.sdMmcs[!id].transferPort == (sdPortSelect & 1))
                core.sdMmcs[!id].abortTransfer();
            card().status = (card().status & ~0x1E00) | (4 << 9) | BIT(8);
            return pushCardStatus();
        case 13: return getStatus(); // GET_STATUS
        case 16: return setBlocklen(); // SET_BLOCKLEN
        case 17: return readSingleBlock(); // READ_SINGLE_BLOCK
        case 18: return readMultiBlock(); // READ_MULTIPLE_BLOCK
        case 24: return writeSingleBlock(); // WRITE_SINGLE_BLOCK
        case 25: return writeMultiBlock(); // WRITE_MULTIPLE_BLOCK
        case 55: return appCmd(); // APP_CMD

    case 1: // SEND_OP_COND
        // Stub commands that want response bit 31 to be set
        LOG_WARN("Stubbed %s port %d command: CMD%d\n", (sdPortSelect & BIT(0)) ? "MMC" : "SD", id, cmd);
        return pushResponse(0x80000000);

    default:
        // Assume response R1 for unknown commands
        LOG_WARN("Unknown %s port %d command: CMD%d\n", (sdPortSelect & BIT(0)) ? "MMC" : "SD", id, cmd);
        return pushCardStatus();
    }
}

void SdMmc::runAppCommand() {
    // Ensure the command is being run in app mode
    if (~card().status & BIT(5)) {
        LOG_WARN("Tried to run %s port %d ACMD in normal mode\n", (sdPortSelect & BIT(0)) ? "MMC" : "SD", id);
        return;
    }

    // Return to normal mode for the next command
    card().status &= ~BIT(5);

    // Execute an app SD/MMC command
    switch (uint8_t cmd = sdCmd & 0x3F) {
        case 6: // SET_BUS_WIDTH (no serial-bus timing model)
        case 42: // SET_CLR_CARD_DETECT
            return pushCardStatus();
        case 13: return sdStatus(); // SD_STATUS
        case 41: return sdSendOpCond(); // SD_SEND_OP_COND
        case 51: return getScr(); // GET_SCR

    default:
        // Assume response R1 for unknown commands
        LOG_WARN("Unknown %s port %d command: ACMD%d\n", (sdPortSelect & BIT(0)) ? "MMC" : "SD", id, cmd);
        return pushCardStatus();
    }
}

void SdMmc::setIfCond() {
    // Respond with the same voltage and check pattern that was input
    pushResponse(sdCmdParam & 0xFFF);
}

void SdMmc::getCsd() {
    // Build the native 128-bit CSD in little-word order, then remove its
    // CRC/end byte as the TMIO long-response registers do.
    uint32_t csd[4] = {};
    auto field = [&](unsigned bit, unsigned width, uint32_t value) {
        for (unsigned i = 0; i < width; ++i)
            if (value & BIT(i)) csd[(bit + i) / 32] |= BIT((bit + i) % 32);
    };
    bool mmc = sdPortSelect & 1;
    uint64_t bytes = mmc ? nandSize : sdSize;
    bool highCapacity = !mmc && bytes > UINT64_C(0x80000000);
    field(96, 8, (!mmc && card().highSpeed) ? 0x5A : 0x32); // 50 or 25 MHz
    field(84, 12, BIT(0) | BIT(2) | BIT(4) | (mmc ? 0 : BIT(8) | BIT(10))); // Basic/read/write; SD application/switch commands
    field(46, 1, 1); // Single-block erase unit
    field(39, 7, 0x7F);
    field(26, 3, 2); // Write speed factor
    if (highCapacity) {
        field(126, 2, 1); // SD CSD v2
        field(80, 4, 9);
        field(22, 4, 9);
        uint64_t units = std::min<uint64_t>(bytes >> 19, UINT64_C(1) << 22);
        field(48, 22, units - 1); // 512 KiB units
    } else {
        // MMC keeps SPEC_VERS=0 with the legacy structure; do not advertise EXT_CSD support.
        field(112, 8, 0x0E); // Nominal access time
        // Legacy geometry: (C_SIZE+1) * 2^(C_SIZE_MULT+2+READ_BL_LEN).
        // Round down to an encodable capacity; tiny synthetic images report 2 KiB.
        bytes = std::max<uint64_t>(2048, std::min<uint64_t>(bytes, UINT64_C(0x80000000)));
        unsigned length, mult;
        bytes = legacyCapacity(bytes, length, mult);
        field(80, 4, length);
        field(22, 4, length);
        field(62, 12, (bytes >> (length + mult + 2)) - 1);
        field(47, 3, mult);
        field(79, 1, 1); // Partial read/write blocks
        field(21, 1, 1);
    }
    pushLongResponse(csd);
}

void SdMmc::getCid() {
    if (sdPortSelect & 1) {
        // NAND dumps supply CID in TMIO response format. Preserve those
        // exact words: consumers also use this identity for NAND encryption.
        for (int i = 3; i >= 0; --i) pushResponse(mmcCid[i]);
        return;
    }
    // A raw SD image contains no CID. Give the virtual card its own stable
    // identity, independent of NAND, image contents and SDHC negotiation.
    // The configured path and logical size distinguish virtual media; moving
    // or resizing an image represents a different card under this profile.
    std::string identity = core.bootConfig.sd;
    identity.push_back(0);
    for (unsigned i = 0; i < 8; ++i) identity.push_back(uint8_t(sdSize >> (i * 8)));
    auto digest = Sha::digest256(reinterpret_cast<const uint8_t*>(identity.data()), identity.size());
    uint32_t serial = uint32_t(digest[0]) | (uint32_t(digest[1]) << 8) |
        (uint32_t(digest[2]) << 16) | (uint32_t(digest[3]) << 24);
    if (!serial) serial = 1;
    const uint32_t cid[4] = {
        (serial << 24) | 0x00017100, // Reserved=0; synthetic date January 2023; CRC/end byte omitted.
        0x10000000 | (serial >> 8), // Revision 1.0 and 32-bit serial.
        0x4245414E,                // Product name "3BEAN" (continuation).
        0xFF334233                 // Synthetic MID 0xFF, OEM "3B", product-name first byte.
    };
    // SD 2.00 4.2: a successful ALL_SEND_CID advances a ready card to IDENT;
    // SEND_CID only reads its identity. Full illegal-state rejection is separate.
    if ((sdCmd & 0x3F) == 2 && (card().status & 0x1E00) == (1 << 9))
        card().status = (card().status & ~0x1E00) | (2 << 9);
    pushLongResponse(cid);
}

void SdMmc::getStatus() {
    // Get the status register without doing anything else
    pushCardStatus();
}

void SdMmc::setBlocklen() {
    // SD 2.00 Tables 4-2/4-19: byte granularity, 1..512. A rejected
    // command retains the previous length, including UINT32_MAX arguments.
    if (!sdCmdParam || (!(sdPortSelect & 1) && sdCmdParam > 512))
        return pushCardStatus(BIT(29));
    // The legacy MMC profile still limits transfers to the host FIFO size;
    // larger MMC block lengths/EXT_CSD remain outside this model.
    card().blockLength = std::min(512U, sdCmdParam);
    pushCardStatus();
}

void SdMmc::beginTransfer(bool write, bool multiple) {
    abortTransfer();
    uint32_t length = card().highCapacity ? 512 : card().blockLength;
    uint32_t errors = transferError(sdCmdParam, length, sdPortSelect & 1, card().highCapacity, write);
    if (errors) return pushCardStatus(errors);
    curAddress = sdCmdParam;
    if (!write) prepareRead();
    curBlock = multiple ? sdData16Blkcnt : 1;
    pushCardStatus();
    if (write) startWrite();
    else core.schedule(Task(SDMMC0_READ_BLOCK + id), 1);
}

void SdMmc::readSingleBlock() { beginTransfer(false, false); }
void SdMmc::readMultiBlock() { beginTransfer(false, true); }
void SdMmc::writeSingleBlock() { beginTransfer(true, false); }
void SdMmc::writeMultiBlock() { beginTransfer(true, true); }

void SdMmc::appCmd() {
    // Switch to app command mode
    card().status |= BIT(5);
    pushCardStatus();
}

void SdMmc::sdStatus() {
    prepareRead();
    // Pretend to read the 512-bit SD status register
    curBlock = 0;
    for (int i = 0; i < 16; i++)
        pushFifo(0);
    pushCardStatus();
    scheduleRegisterEnd();
}

void SdMmc::sdSendOpCond() {
    // SDHC/SDXC requires host HCS support. An OCR inquiry (zero voltage
    // window) reports capability but does not finish initialization.
    constexpr uint32_t voltage = 0x00FF8000;
    bool highCapacity = sdSize > UINT64_C(0x80000000);
    bool ready = (sdCmdParam & voltage) && (!highCapacity || (sdCmdParam & BIT(30)));
    if (!(sdPortSelect & 1)) {
        if (ready) card().highCapacity = highCapacity;
        if (ready) card().status = (1 << 9); // Ready
    }
    opCond = voltage | (ready ? BIT(31) : 0) | ((ready && highCapacity) ? BIT(30) : 0);
    pushResponse(opCond);

}

void SdMmc::getScr() {
    prepareRead();
    // SCR bytes are transmitted MSB first: SD_SPEC=2 (2.00), 1/4-bit bus.
    // Keep the legacy MMC profile's zero discovery block: advertising SD2
    // there makes Boot9 request an SD-only switch-function data transfer.
    curBlock = 0;
    card().status = (card().status & ~0x1E00) | (4 << 9);
    pushFifo((sdPortSelect & 1) ? 0 : 0x00000502);
    pushFifo(0);
    pushCardStatus();
    core.ndma.setDrq(0x6 + id);
    scheduleRegisterEnd();
}

void SdMmc::switchFunction() {
    // SD Physical Layer 2.00, section 4.3.10. MMC SWITCH is a different
    // command and is not supported by the legacy MMC profile advertised here.
    if ((sdPortSelect & 1) || (sdCmdParam & 0x7F000000) ||
        (card().status & 0x1E00) != (4 << 9)) {
        return pushCardStatus(BIT(22)); // Card ILLEGAL_COMMAND
    }
    uint8_t data[64] = {};
    bool valid = true;
    unsigned selected = card().highSpeed;
    for (unsigned group = 0; group < 6; ++group) {
        unsigned requested = (sdCmdParam >> (group * 4)) & 15;
        unsigned result = requested == 15 ? (group ? 0 : card().highSpeed) : requested;
        if (result > (group ? 0U : 1U)) { result = 15; valid = false; }
        // Support bitmaps [495:400], and selections [399:376], MSB first.
        data[13 - group * 2] = group ? 1 : 3;
        data[16 - group / 2] |= result << ((group & 1) * 4);
        if (!group) selected = result;
    }
    data[1] = valid ? 100 : 0; // Synthetic profile's maximum current: 100 mA.
    data[17] = 1; // Status structure v1; all supported functions are ready.
    if (valid && (sdCmdParam & BIT(31)))
        card().highSpeed = selected;

    prepareRead();
    curBlock = 0;
    for (unsigned i = 0; i < sizeof(data); i += 4)
        pushFifo(uint32_t(data[i]) | (uint32_t(data[i + 1]) << 8) |
            (uint32_t(data[i + 2]) << 16) | (uint32_t(data[i + 3]) << 24));
    pushCardStatus();
    core.ndma.setDrq(0x6 + id);
    scheduleRegisterEnd();
}

uint16_t SdMmc::readData16Fifo() {
    if (!(sdSoftReset & 1)) return 0;
    // Pop a value from the 16-bit FIFO and check if empty
    if (dataFifo16.empty()) return sdData16Fifo;
    sdData16Fifo = dataFifo16.front();
    dataFifo16.pop();
    if (!dataFifo16.empty()) return sdData16Fifo;

    core.ndma.clearDrq(0x6 + id);
    if (!transferActive || transferWrite) return sdData16Fifo;

    // Trigger a 16-bit FIFO empty interrupt and read another block or finish with a data end interrupt
    sendInterrupt(25);
    if (curBlock) core.schedule(Task(SDMMC0_READ_BLOCK + id), 1);
    else { transferActive = false; sendInterrupt(2); }
    return sdData16Fifo;
}

uint32_t SdMmc::readData32Fifo() {
    // Pop a value from the 32-bit read FIFO and check if empty
    if (dataFifo32.empty()) return sdData32Fifo;
    sdData32Fifo = dataFifo32.front();
    dataFifo32.pop();
    sdData32Irq &= ~BIT(8); // Not full
    if (!dataFifo32.empty()) return sdData32Fifo;

    sdData32Irq &= ~BIT(9);
    core.ndma.clearDrq(0x6 + id);
    if (!transferActive || transferWrite) return sdData32Fifo;

    // Trigger a 32-bit FIFO empty interrupt if enabled
    if (sdData32Irq & BIT(12))
        core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
    // Read another block or finish with a data end interrupt
    if (curBlock) core.schedule(Task(SDMMC0_READ_BLOCK + id), 1);
    else { transferActive = false; sendInterrupt(2); }
    return sdData32Fifo;
}

void SdMmc::injectFault(Fault fault) {
    if (fault != Fault::None && nextFault != Fault::None)
        throw std::runtime_error("SD controller already has a pending injected fault");
    nextFault = fault;
}

unsigned SdMmc::nativeResponseType() const {
    unsigned command = sdCmd & 0x3F;
    if ((sdCmd & 0xC0) == 0x40) return command == 41 ? 7 : 4;
    switch (command) {
        case 0: case 4: case 15: return 3; // No response
        case 2: case 9: case 10: return 6; // R2
        case 1: return 7; // MMC OCR
        case 7: case 12: return 5; // R1b
        default: return 4; // R1/R6/R7
    }
}

void SdMmc::commandError(bool crc) {
    sdErrDetail |= BIT(crc ? 8 : 16);
    // A failed application-command attempt consumes APP_CMD.
    if ((sdCmd & 0xC0) == 0x40) card().status &= ~BIT(5);
    sendInterrupt(crc ? 17 : 22);
}

void SdMmc::writeCmd(uint16_t mask, uint16_t value) {
    sdCmd = (sdCmd & ~mask) | (value & mask);
    if (!(sdSoftReset & 1)) return;
    sdErrDetail = BIT(13); // Detail flags clear on a new command; IRQ status is sticky.
    unsigned native = nativeResponseType();
    responseType = (sdCmd >> 8) & 7;
    bool automatic = !responseType;
    if (automatic) responseType = native; // Automatic response selection
    if (((sdCmd >> 6) & 3) > 1 || responseType < 3 ||
        (!automatic && responseType == 3 && (sdCmd & BIT(11)))) {
        sendInterrupt(31); // Illegal command configuration
        return;
    }
    if (!(sdPortSelect & 1) && !isCardInserted()) {
        // A no-response command can finish on the bus without a card, but
        // must not dispatch card logic or start a storage transfer.
        if (responseType == 3) sendInterrupt(0);
        else commandError(false);
        return;
    }
    if (responseType != 3) {
        if (native == 3) return commandError(false);
        if ((responseType == 6) != (native == 6) || (native == 7 && responseType != 7))
            return commandError(true);
        // Injection targets the next eligible response, not no-response commands.
        // R3 has no CRC, so a CRC fault remains pending until a checked response.
        if (nextFault == Fault::Timeout || (nextFault == Fault::Crc && responseType != 7)) {
            bool crc = nextFault == Fault::Crc;
            nextFault = Fault::None;
            return commandError(crc);
        }
    }
    switch ((sdCmd >> 6) & 3) {
        case 0: runCommand(); break;
        case 1: runAppCommand(); break;
        default:
            sendInterrupt(31);
            return;
    }
    sendInterrupt(0); // Command/response complete, including no-response commands
}

void SdMmc::writePortSelect(uint16_t mask, uint16_t value) {
    // Write to the SD_PORT_SELECT register
    mask &= 0xF;
    sdPortSelect = (sdPortSelect & ~mask) | (value & mask);
}

void SdMmc::writeCmdParam(uint32_t mask, uint32_t value) {
    // Write to the SD_CMD_PARAM parameter
    sdCmdParam = (sdCmdParam & ~mask) | (value & mask);
}

void SdMmc::writeData16Blkcnt(uint16_t mask, uint16_t value) {
    // Write to the SD_DATA16_BLKCNT block count
    sdData16Blkcnt = (sdData16Blkcnt & ~mask) | (value & mask);
}

void SdMmc::writeIrqStatus(uint32_t mask, uint32_t value) {
    // Acknowledge bits in the SD_IRQ_STATUS register
    mask &= 0x8B7F031D; // Only latched IRQ flags; detect/lock pins are read-only.
    sdIrqStatus = (sdIrqStatus & ~mask) | (sdIrqStatus & value & mask);
}

void SdMmc::writeIrqMask(uint32_t mask, uint32_t value) {
    // Write to the SD_IRQ_MASK register
    mask &= 0x8B7F031D;
    bool active = statusIrqActive();
    sdIrqMask = (sdIrqMask & ~mask) | (value & mask);

    // Trigger an ARM9 interrupt if a requested bit was newly unmasked
    if (!active && statusIrqActive())
        core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
}

void SdMmc::writeExtIrqMask(uint32_t mask, uint32_t value) {
    mask &= 0x00DB00DB;
    sdExtIrqMask = (sdExtIrqMask & ~mask) | (value & mask);
}

void SdMmc::writeData16Blklen(uint16_t mask, uint16_t value) {
    // Write to the SD_DATA16_BLKLEN block length, clipping past 0x200
    mask &= 0x3FF;
    sdData16Blklen = std::min(0x200, (sdData16Blklen & ~mask) | (value & mask));
}

void SdMmc::writeData16Fifo(uint16_t mask, uint16_t value) {
    if (!(sdSoftReset & 1)) return;
    prepareWrite();
    // Push a value to the 16-bit FIFO and check if full
    uint32_t size = (dataFifo16.size() << 1);
    if (size >= 0x200) return;
    dataFifo16.push(value & mask);
    if (size + 2 < sdData16Blklen) return;

    // Trigger a 16-bit FIFO full interrupt and write a block if in write mode
    sendInterrupt(24);
    core.ndma.clearDrq(0x6 + id);
    if (transferActive && transferWrite)
        core.schedule(Task(SDMMC0_WRITE_BLOCK + id), 1);
}

void SdMmc::writeDataCtl(uint16_t mask, uint16_t value) {
    // Write to the SD_DATA_CTL register
    mask &= 0x22;
    sdDataCtl = (sdDataCtl & ~mask) | (value & mask);
}

void SdMmc::writeData32Irq(uint16_t mask, uint16_t value) {
    // Empty the 32-bit FIFO if requested
    if (value & mask & BIT(10)) {
        sdData32Irq &= ~(BIT(8) | BIT(9)); // Not full, empty
        dataFifo32 = {};
    }

    // Write to the SD_DATA32_IRQ register
    mask &= 0x1802;
    sdData32Irq = (sdData32Irq & ~mask) | (value & mask);
}

void SdMmc::writeData32Blklen(uint16_t mask, uint16_t value) {
    // Write to the SD_DATA32_BLKLEN block length
    mask &= 0x3FF;
    sdData32Blklen = (sdData32Blklen & ~mask) | (value & mask);
}

void SdMmc::writeData32Fifo(uint32_t mask, uint32_t value) {
    if (!(sdSoftReset & 1)) return;
    prepareWrite();
    // Push a value to the 32-bit FIFO and check if full
    uint32_t size = (dataFifo32.size() << 2);
    if (size >= 0x200) return;
    dataFifo32.push(value & mask);
    sdData32Irq |= BIT(9); // Not empty
    if (size + 4 < sdData32Blklen) return;

    // Trigger a 32-bit FIFO full interrupt if enabled
    sdData32Irq |= BIT(8);
    if (sdData32Irq & BIT(11))
        core.interrupts.sendInterrupt(ARM9, 16 + (id << 1));
    core.ndma.clearDrq(0x6 + id);

    // Write a block if in write mode
    if (transferActive && transferWrite)
        core.schedule(Task(SDMMC0_WRITE_BLOCK + id), 1);
}
