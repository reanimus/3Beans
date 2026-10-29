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

void Y2r::reset() {
    // Reset relevant state for a system reboot
    for (int i = 0; i < 4; i++) inputs[i] = {};
    output = {};
    y2rCnt = y2rWidth = y2rHeight = y2rAlpha = 0;
    y2rMultiplyY = y2rMultiplyVr = y2rMultiplyVg = y2rMultiplyUg = y2rMultiplyUb = 0;
    y2rOffsetR = y2rOffsetG = y2rOffsetB = 0;
    scheduled = false;
}

void Y2r::outputPixel(uint32_t ofs, unsigned lines, uint8_t y, uint8_t u, uint8_t v) {
    // Rotation applies to each input strip, not the whole image.
    unsigned width = inputWidth(), x = ofs % width, row = ofs / width;
    switch ((y2rCnt >> 10) & 3) {
        case 1: ofs = x * lines + lines - 1 - row; width = lines; break;
        case 2: ofs = (lines - 1 - row) * width + width - 1 - x; break;
        case 3: ofs = (width - 1 - x) * lines + row; width = lines; break;
    }

    // Swizzle the pixel buffer offset if enabled
    if (y2rCnt & BIT(12)) {
        uint32_t s = (ofs % width), t = (ofs / width);
        ofs = (s & 0x1) | ((s << 1) & 0x4) | ((s << 2) & 0x10);
        ofs |= ((t << 1) & 0x2) | ((t << 2) & 0x8) | ((t << 3) & 0x20);
        ofs += ((t / 8) * (width / 8) + s / 8) * 64;
    }

    // Multipliers are 2.8 fixed point, offsets 11.5. Hardware adds 0.75
    // before truncation (libctru's documented conversion formula).
    // Clamping after division also handles negatives without signed shifts.
    auto channel = [](int product, int offset) {
        return uint32_t(std::min(255, std::max(0, (product + offset * 8 + 192) / 256)));
    };
    int luma = y * y2rMultiplyY;
    uint32_t r = channel(luma + v * y2rMultiplyVr, y2rOffsetR);
    uint32_t b = channel(luma + u * y2rMultiplyUb, y2rOffsetB);
    uint32_t g = channel(luma - v * y2rMultiplyVg - u * y2rMultiplyUg, y2rOffsetG);
    lineBuf[ofs] = (r << 24) | (g << 16) | (b << 8) | y2rAlpha;
}

void Y2r::outputBlock(unsigned pixels) {
    // Publish only after all source pixels have been converted. The last source
    // pixel need not be last in output order when rotating or swizzling.
    switch ((y2rCnt >> 8) & 0x3) {
    case 0x0: // RGBA8
        for (unsigned i = 0; i < pixels; i++) {
            output.push(lineBuf[i] >> 0);
            output.push(lineBuf[i] >> 8);
            output.push(lineBuf[i] >> 16);
            output.push(lineBuf[i] >> 24);
        }
        return;
    case 0x1: // RGB8
        for (unsigned i = 0; i < pixels; i++) {
            output.push(lineBuf[i] >> 8);
            output.push(lineBuf[i] >> 16);
            output.push(lineBuf[i] >> 24);
        }
        return;
    case 0x2: // RGB5A1
        for (unsigned i = 0; i < pixels; i++) {
            uint32_t value = lineBuf[i];
            value = ((value >> 16) & 0xF800) | ((value >> 13) & 0x7C0) | ((value >> 10) & 0x3E) | ((value >> 7) & 0x1);
            output.push(value >> 0);
            output.push(value >> 8);
        }
        return;
    default: // RGB565
        for (unsigned i = 0; i < pixels; i++) {
            uint32_t value = lineBuf[i];
            value = ((value >> 16) & 0xF800) | ((value >> 13) & 0x7E0) | ((value >> 11) & 0x1F);
            output.push(value >> 0);
            output.push(value >> 8);
        }
        return;
    }
}

void Y2r::triggerFifo() {
    // Schedule a FIFO update if one hasn't been already
    if (scheduled) return;
    core.schedule(Task(Y2R0_UPDATE + id), 1);
    scheduled = true;
}

void Y2r::update() {
    // Convert YUV input to RGBA output until finished or more input is needed
    bool conds[4] = {};
    while (y2rCnt & BIT(31)) {
        unsigned format = y2rCnt & 7;
        if (format > 4 || outputLines >= y2rHeight ||
            ((y2rCnt & BIT(12)) && (y2rHeight & 7))) {
            // Invalid/undocumented geometry must not index outside the strip
            // buffer or spin without consuming input. Width zero encodes 1024.
            y2rCnt &= ~BIT(31);
            goto finish;
        }
        unsigned lines = std::min(8U, unsigned(y2rHeight - outputLines));
        unsigned width = inputWidth(), pixels = width * lines;
        unsigned sampleBytes = format == 2 || format == 3 ? 2 : 1;
        bool subsampled = format == 1 || format == 3, packed = format == 4;
        unsigned chroma = (subsampled ? (lines + 1) / 2 : lines) * (width / 2);
        unsigned consumed[4] = {pixels * sampleBytes, chroma * sampleBytes, chroma * sampleBytes, 0};
        std::fill(conds, conds + 4, false);
        if (packed) {
            std::fill(consumed, consumed + 4, 0);
            consumed[3] = pixels * 2;
            // GBATEK's camera measurements require one scanline of lookahead
            // before a non-final eight-line strip can be received.
            unsigned lookahead = outputLines + lines < y2rHeight ? width * 2 : 0;
            conds[3] = inputs[3].size() < consumed[3] + lookahead;
        } else {
            for (unsigned i = 0; i < 3; ++i) conds[i] = inputs[i].size() < consumed[i];
        }
        if (conds[0] || conds[1] || conds[2] || conds[3]) goto finish;

        for (unsigned i = 0; i < pixels; ++i) {
            unsigned j = subsampled ? ((i / width) / 2) * (width / 2) + (i % width) / 2 : i / 2;
            if (packed) {
                unsigned pair = (i / 2) * 4;
                outputPixel(i, lines, inputs[3][i * 2], inputs[3][pair + 1], inputs[3][pair + 3]);
            } else {
                outputPixel(i, lines, inputs[0][i * sampleBytes],
                    inputs[1][j * sampleBytes], inputs[2][j * sampleBytes]);
            }
        }
        outputBlock(pixels);
        for (unsigned i = 0; i < 4; ++i)
            inputs[i].erase(inputs[i].begin(), inputs[i].begin() + consumed[i]);

        // Count the processed lines and finish converting if at the end
        outputLines += lines;
        if (outputLines < y2rHeight) continue;
        y2rCnt &= ~BIT(31);
        LOG_INFO("Y2R conversion reached end of data\n");
        break;
    }

finish:
    // Update input FIFO IRQ/DRQ states if enabled
    for (int i = 0; i < 4; i++) {
        bool requested = (y2rCnt & BIT(31)) && conds[i];
        if (requested)
            y2rCnt |= BIT(24 + i);
        for (int dma = id ? CDMA1 : CDMA0; dma <= CDMA1; ++dma) {
            if (requested && (y2rCnt & BIT(22)))
                core.cdmas[dma].setDrq((id ? 0x12 : 0x6) + i);
            else
                core.cdmas[dma].clearDrq((id ? 0x12 : 0x6) + i);
        }
    }

    // Update output FIFO IRQ/DRQ states if enabled
    if (!output.empty()) {
        y2rCnt |= BIT(28);
    }
    for (int dma = id ? CDMA1 : CDMA0; dma <= CDMA1; ++dma) {
        if (!output.empty() && (y2rCnt & BIT(23))) core.cdmas[dma].setDrq(id ? 0x16 : 0xA);
        else core.cdmas[dma].clearDrq(id ? 0x16 : 0xA);
    }

    // Trigger an ARM11 general interrupt if enabled and any condition was set
    if ((y2rCnt & BIT(29)) && (y2rCnt & 0x1F000000))
        core.interrupts.sendInterrupt(ARM11, id ? 0x4E : 0x4B);
    scheduled = false;
}

uint32_t Y2r::readOutputRgba() {
    // Trigger an ARM11 transfer end interrupt if enabled and about to run out
    if ((y2rCnt & 0xC0000000) == BIT(30) && !output.empty() && output.size() <= 4)
        core.interrupts.sendInterrupt(ARM11, id ? 0x4E : 0x4B);

    // Read up to 4 bytes from the RGBA output FIFO
    // TODO: figure out FIFO size/limits
    uint32_t value = 0;
    for (int i = 0; i < 32 && !output.empty(); i += 8)
        value |= uint32_t(output.front()) << i, output.pop();
    triggerFifo();
    return value;
}

void Y2r::writeCnt(uint32_t mask, uint32_t value) {
    // Write to the Y2R control register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    uint32_t mask2 = (mask & 0xE0C31F07), old = y2rCnt;
    y2rCnt = (y2rCnt & ~mask2) | (value & mask2);

    // Acknowledge latched conditions; a rising start resets the line counter.
    y2rCnt &= ~((value &= mask) & 0x1F000000);
    triggerFifo(); // Enable/stop and DMA gate changes also update request lines.
    if (!(~old & value & BIT(31))) return;
    outputLines = 0;
    triggerFifo();

    // Log the conversion and check for any missing features used
    LOG_INFO("Starting Y2R conversion with input format 0x%X, output format 0x%X, width %d, and height %d\n",
        y2rCnt & 0x7, (y2rCnt >> 8) & 0x3, inputWidth(), y2rHeight);
    if ((y2rCnt & 0x7) >= 5)
        LOG_CRIT("Y2R conversion using unimplemented input format: 0x%X\n", y2rCnt & 0x7);
    if (uint32_t bits = y2rCnt & 0x30000)
        LOG_WARN("Y2R conversion using unhandled control bits: 0x%X\n", bits);
}

void Y2r::writeWidth(uint16_t mask, uint16_t value) {
    // Write to the Y2R input width register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3F8;
    y2rWidth = (y2rWidth & ~mask) | (value & mask);
}

void Y2r::writeHeight(uint16_t mask, uint16_t value) {
    // Write to the Y2R input height register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rHeight = (y2rHeight & ~mask) | (value & mask);
}

void Y2r::writeMultiplyY(uint16_t mask, uint16_t value) {
    // Write to the Y2R Y-to-RGB multiplier
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rMultiplyY = (y2rMultiplyY & ~mask) | (value & mask);
}

void Y2r::writeMultiplyVr(uint16_t mask, uint16_t value) {
    // Write to the Y2R V-to-R multiplier
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rMultiplyVr = (y2rMultiplyVr & ~mask) | (value & mask);
}

void Y2r::writeMultiplyVg(uint16_t mask, uint16_t value) {
    // Write to the Y2R V-to-G multiplier
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rMultiplyVg = (y2rMultiplyVg & ~mask) | (value & mask);
}

void Y2r::writeMultiplyUg(uint16_t mask, uint16_t value) {
    // Write to the Y2R U-to-G multiplier
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rMultiplyUg = (y2rMultiplyUg & ~mask) | (value & mask);
}

void Y2r::writeMultiplyUb(uint16_t mask, uint16_t value) {
    // Write to the Y2R U-to-B multiplier
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0x3FF;
    y2rMultiplyUb = (y2rMultiplyUb & ~mask) | (value & mask);
}

void Y2r::writeOffsetR(uint16_t mask, uint16_t value) {
    // Write to the Y2R R-offset register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    y2rOffsetR = (y2rOffsetR & ~mask) | (value & mask);
}

void Y2r::writeOffsetG(uint16_t mask, uint16_t value) {
    // Write to the Y2R G-offset register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    y2rOffsetG = (y2rOffsetG & ~mask) | (value & mask);
}

void Y2r::writeOffsetB(uint16_t mask, uint16_t value) {
    // Write to the Y2R B-offset register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    y2rOffsetB = (y2rOffsetB & ~mask) | (value & mask);
}

void Y2r::writeAlpha(uint16_t mask, uint16_t value) {
    // Write to the Y2R alpha register
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    mask &= 0xFF;
    y2rAlpha = (y2rAlpha & ~mask) | (value & mask);
}

void Y2r::writeInputY(uint32_t mask, uint32_t value) {
    // Write up to 4 bytes to the Y input FIFO
    // TODO: figure out FIFO size/limits
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    for (int i = 0; i < 32; i += 8)
        if (mask & BIT(i)) inputs[0].push_back(value >> i);
    triggerFifo();
}

void Y2r::writeInputU(uint32_t mask, uint32_t value) {
    // Write up to 4 bytes to the U input FIFO
    // TODO: figure out FIFO size/limits
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    for (int i = 0; i < 32; i += 8)
        if (mask & BIT(i)) inputs[1].push_back(value >> i);
    triggerFifo();
}

void Y2r::writeInputV(uint32_t mask, uint32_t value) {
    // Write up to 4 bytes to the V input FIFO
    // TODO: figure out FIFO size/limits
    if (id && !core.n3dsMode) return; // N3DS-exclusive
    for (int i = 0; i < 32; i += 8)
        if (mask & BIT(i)) inputs[2].push_back(value >> i);
    triggerFifo();
}

void Y2r::writeInputYuyv(uint32_t mask, uint32_t value) {
    if (id && !core.n3dsMode) return;
    for (int i = 0; i < 32; i += 8)
        if (mask & BIT(i)) inputs[3].push_back(value >> i);
    triggerFifo();
}
