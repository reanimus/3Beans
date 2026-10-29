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

#include <algorithm>
#include <cstring>

#include "../core.h"

void Vfp11Interp::reset() {
    // Reset relevant state for a system reboot
    memset(regs.u32, 0, sizeof(regs.u32));
    fpscr = fpexc = 0;
    vecLength = 1;
    vecStride = false;
}

namespace {
bool validDataOperation(uint8_t cpopc, uint8_t cn, uint8_t cp) {
    unsigned operation = (cpopc & 8) | ((cpopc << 1) & 6) | ((cp >> 1) & 1);
    if (operation <= 8) return true;
    if (operation != 15) return false;
    // Allocated VFPv2 extension slots, DDI0100I. Reserved encodings are
    // illegal instructions, not floating-point operations that can raise IXE.
    return (0x0F038F0FU >> ((cn << 1) | (cp >> 2))) & 1;
}
}

bool Vfp11Interp::readSingleS(uint8_t cpopc, uint32_t *rd, uint8_t cn, uint8_t cm, uint8_t cp) {
    if ((cpopc == 7 && (cm || cp)) || (cpopc == 0 && (cm || (cp & 3)))) {
        *core.arms[id].registers[15] -= 4;
        core.arms[id].exception(0x04);
        return true;
    }
    // Execute a VFP10 single read instruction
    uint8_t sn = (cn << 1) | (cp >> 2);
    switch (cpopc) {
        case 0x0: return (fmrs(rd, sn), true);
        case 0x7: return fmrx(rd, sn);

    default:
        // Catch unknown VFP10 single read opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP10 single read opcode bits: 0x%X\n", id, cpopc);
        return false;
    }
}

bool Vfp11Interp::readSingleD(uint8_t cpopc, uint32_t *rd, uint8_t cn, uint8_t cm, uint8_t cp) {
    // Execute a VFP11 single read instruction
    switch (cpopc) {
    case 0: case 1: // FMRDL/FMRDH or FMDLR/FMDHR
        // N=1 and nonzero reserved fields are undefined for double transfers.
        if (cp || cm) {
            *core.arms[id].registers[15] -= 4;
            core.arms[id].exception(0x04);
            return true;
        }
        if (!checkEnable()) return true;
        *rd = regs.u32[(cn << 1) | cpopc];
        return true;

    default:
        // Catch unknown VFP11 single read opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP11 single read opcode bits: 0x%X\n", id, cpopc);
        return false;
    }
}

bool Vfp11Interp::writeSingleS(uint8_t cpopc, uint32_t rd, uint8_t cn, uint8_t cm, uint8_t cp) {
    if ((cpopc == 7 && (cm || cp)) || (cpopc == 0 && (cm || (cp & 3)))) {
        *core.arms[id].registers[15] -= 4;
        core.arms[id].exception(0x04);
        return true;
    }
    // Execute a VFP10 single write instruction
    uint8_t sn = (cn << 1) | (cp >> 2);
    switch (cpopc) {
        case 0x0: return (fmsr(sn, rd), true);
        case 0x7: return fmxr(sn, rd);

    default:
        // Catch unknown VFP10 single write opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP10 single write opcode bits: 0x%X\n", id, cpopc);
        return false;
    }
}

bool Vfp11Interp::writeSingleD(uint8_t cpopc, uint32_t rd, uint8_t cn, uint8_t cm, uint8_t cp) {
    // Execute a VFP11 single write instruction
    switch (cpopc) {
    case 0: case 1: // FMRDL/FMRDH or FMDLR/FMDHR
        // N=1 and nonzero reserved fields are undefined for double transfers.
        if (cp || cm) {
            *core.arms[id].registers[15] -= 4;
            core.arms[id].exception(0x04);
            return true;
        }
        if (!checkEnable()) return true;
        regs.u32[(cn << 1) | cpopc] = rd;
        return true;

    default:
        // Catch unknown VFP11 single write opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP11 single write opcode bits: 0x%X\n", id, cpopc);
        return false;
    }
}

bool Vfp11Interp::checkPairEncoding(uint8_t cpopc, bool wide) {
    if (cpopc == 1 || (!wide && cpopc == 3)) return true;
    *core.arms[id].registers[15] -= 4;
    core.arms[id].exception(0x04);
    return false;
}

bool Vfp11Interp::readDoubleS(uint8_t cpopc, uint32_t *rd, uint32_t *rn, uint8_t cm) { // FMRRS Rd,Rn,Sm
    if (!checkPairEncoding(cpopc, false)) return true;
    // Read from two single registers if enabled
    if (!checkEnable()) return true;
    uint8_t fm = (cm << 1) | ((cpopc >> 1) & 0x1);
    *rd = regs.u32[(fm + 0) & 0x1F];
    *rn = regs.u32[(fm + 1) & 0x1F];
    return true;
}

bool Vfp11Interp::readDoubleD(uint8_t cpopc, uint32_t *rd, uint32_t *rn, uint8_t cm) { // FMRRD Rd,Rn,Dm
    if (!checkPairEncoding(cpopc, true)) return true;
    // Read from a double register if enabled
    if (!checkEnable()) return true;
    *rd = regs.u32[(cm << 1) + 0];
    *rn = regs.u32[(cm << 1) + 1];
    return true;
}

bool Vfp11Interp::writeDoubleS(uint8_t cpopc, uint32_t rd, uint32_t rn, uint8_t cm) { // FMSRR Sm,Rd,Rn
    if (!checkPairEncoding(cpopc, false)) return true;
    // Write to two single registers if enabled
    if (!checkEnable()) return true;
    uint8_t fm = (cm << 1) | ((cpopc >> 1) & 0x1);
    regs.u32[(fm + 0) & 0x1F] = rd;
    regs.u32[(fm + 1) & 0x1F] = rn;
    return true;
}

bool Vfp11Interp::writeDoubleD(uint8_t cpopc, uint32_t rd, uint32_t rn, uint8_t cm) { // FMDRR Dm,Rd,Rn
    if (!checkPairEncoding(cpopc, true)) return true;
    // Write to a double register if enabled
    if (!checkEnable()) return true;
    regs.u32[(cm << 1) + 0] = rd;
    regs.u32[(cm << 1) + 1] = rn;
    return true;
}

bool Vfp11Interp::loadMemoryS(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs) {
    // Execute a VFP10 memory load instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 1) & 0x1);
    switch (uint8_t puw = ((cpopc >> 1) & 0x6) | (cpopc & 0x1)) {
        case 0x2: return (fldmia(fd, *rn, ofs), true);
        case 0x3: return (fldmiaW(fd, rn, ofs), true);
        case 0x4: return (fldsM(fd, *rn, ofs), true);
        case 0x5: return (fldmdbW(fd, rn, ofs), true);
        case 0x6: return (fldsP(fd, *rn, ofs), true);

    default:
        // Catch unknown VFP10 memory load opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP10 memory load opcode bits: 0x%X\n", id, puw);
        return false;
    }
}

bool Vfp11Interp::loadMemoryD(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs) {
    if (cpopc & 2) return false; // VFPv2 has D0-D15; D=1 is an undefined encoding.
    // Execute a VFP11 memory load instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 1) & 0x1);
    switch (uint8_t puw = ((cpopc >> 1) & 0x6) | (cpopc & 0x1)) {
        case 0x2: return (fldmia(fd, *rn, ofs, true), true);
        case 0x3: return (fldmiaW(fd, rn, ofs, true), true);
        case 0x4: return (flddM(fd, *rn, ofs), true);
        case 0x5: return (fldmdbW(fd, rn, ofs, true), true);
        case 0x6: return (flddP(fd, *rn, ofs), true);

    default:
        // Catch unknown VFP11 memory load opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP11 memory load opcode bits: 0x%X\n", id, puw);
        return false;
    }
}

bool Vfp11Interp::storeMemoryS(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs) {
    // Execute a VFP10 memory store instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 1) & 0x1);
    switch (uint8_t puw = ((cpopc >> 1) & 0x6) | (cpopc & 0x1)) {
        case 0x2: return (fstmia(fd, *rn, ofs), true);
        case 0x3: return (fstmiaW(fd, rn, ofs), true);
        case 0x4: return (fstsM(fd, *rn, ofs), true);
        case 0x5: return (fstmdbW(fd, rn, ofs), true);
        case 0x6: return (fstsP(fd, *rn, ofs), true);

    default:
        // Catch unknown VFP10 memory store opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP10 memory store opcode bits: 0x%X\n", id, puw);
        return false;
    }
}

bool Vfp11Interp::storeMemoryD(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs) {
    if (cpopc & 2) return false;
    // Execute a VFP11 memory store instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 1) & 0x1);
    switch (uint8_t puw = ((cpopc >> 1) & 0x6) | (cpopc & 0x1)) {
        case 0x2: return (fstmia(fd, *rn, ofs, true), true);
        case 0x3: return (fstmiaW(fd, rn, ofs, true), true);
        case 0x4: return (fstdM(fd, *rn, ofs), true);
        case 0x5: return (fstmdbW(fd, rn, ofs, true), true);
        case 0x6: return (fstdP(fd, *rn, ofs), true);

    default:
        // Catch unknown VFP11 memory store opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP11 memory store opcode bits: 0x%X\n", id, puw);
        return false;
    }
}

bool Vfp11Interp::dataOperS(uint8_t cpopc, uint8_t cd, uint8_t cn, uint8_t cm, uint8_t cp) {
    if (!validDataOperation(cpopc, cn, cp)) return false;
    if ((fpscr & BIT(12)) && !checkDataEnable()) return true;
    dataInstruction = 0xEE000A00 | (uint32_t(cpopc) << 20) | (cn << 16) | (cd << 12) | (cp << 5) | cm;
    // Execute a VFP10 data operation instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 2) & 0x1);
    uint8_t fn = (cn << 1) | ((cp >> 2) & 0x1);
    uint8_t fm = (cm << 1) | ((cp >> 0) & 0x1);
    switch (uint8_t pqrs = (cpopc & 0x8) | ((cpopc << 1) & 0x6) | ((cp >> 1) & 0x1)) {
        case 0x0: return (fmacs(fd, fn, fm), completeData());
        case 0x1: return (fnmacs(fd, fn, fm), completeData());
        case 0x2: return (fmscs(fd, fn, fm), completeData());
        case 0x3: return (fnmscs(fd, fn, fm), completeData());
        case 0x4: return (fmuls(fd, fn, fm), completeData());
        case 0x5: return (fnmuls(fd, fn, fm), completeData());
        case 0x6: return (fadds(fd, fn, fm), completeData());
        case 0x7: return (fsubs(fd, fn, fm), completeData());
        case 0x8: return (fdivs(fd, fn, fm), completeData());

    case 0xF:
        // Execute a VFP10 data operation extension instruction
        switch (uint8_t ext = (cn << 1) | (cp >> 2)) {
            case 0x00: return (fcpys(fd, fm), completeData());
            case 0x01: return (fabss(fd, fm), completeData());
            case 0x02: return (fnegs(fd, fm), completeData());
            case 0x03: return (fsqrts(fd, fm), completeData());
            case 0x08: return (fcmps(fd, fm), completeData());
            case 0x09: return (fcmps(fd, fm, true), completeData());
            case 0x0A: return (fcmpzs(fd, fm), completeData());
            case 0x0B: return (fcmpzs(fd, fm, true), completeData());
            case 0x0F: return (fcvtds(fd, fm), completeData());
            case 0x10: return (fuitos(fd, fm), completeData());
            case 0x11: return (fsitos(fd, fm), completeData());
            case 0x18: return (ftouis(fd, fm), completeData());
            case 0x19: return (ftouis(fd, fm, true), completeData());
            case 0x1A: return (ftosis(fd, fm), completeData());
            case 0x1B: return (ftosis(fd, fm, true), completeData());

        default:
            // Catch unknown VFP10 data operation extension bits
            LOG_CRIT("Unknown ARM11 core %d VFP10 data operation extension bits: 0x%X\n", id, ext);
            return false;
        }

    default:
        // Catch unknown VFP10 data operation opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP10 data operation opcode bits: 0x%X\n", id, pqrs);
        return false;
    }
}

bool Vfp11Interp::dataOperD(uint8_t cpopc, uint8_t cd, uint8_t cn, uint8_t cm, uint8_t cp) {
    if (!validDataOperation(cpopc, cn, cp)) return false;
    if ((fpscr & BIT(12)) && !checkDataEnable()) return true;
    dataInstruction = 0xEE000B00 | (uint32_t(cpopc) << 20) | (cn << 16) | (cd << 12) | (cp << 5) | cm;
    // Execute a VFP11 data operation instruction
    uint8_t fd = (cd << 1) | ((cpopc >> 2) & 0x1);
    uint8_t fn = (cn << 1) | ((cp >> 2) & 0x1);
    uint8_t fm = (cm << 1) | ((cp >> 0) & 0x1);
    switch (uint8_t pqrs = (cpopc & 0x8) | ((cpopc << 1) & 0x6) | ((cp >> 1) & 0x1)) {
        case 0x0: return (fmacd(fd, fn, fm), completeData());
        case 0x1: return (fnmacd(fd, fn, fm), completeData());
        case 0x2: return (fmscd(fd, fn, fm), completeData());
        case 0x3: return (fnmscd(fd, fn, fm), completeData());
        case 0x4: return (fmuld(fd, fn, fm), completeData());
        case 0x5: return (fnmuld(fd, fn, fm), completeData());
        case 0x6: return (faddd(fd, fn, fm), completeData());
        case 0x7: return (fsubd(fd, fn, fm), completeData());
        case 0x8: return (fdivd(fd, fn, fm), completeData());

    case 0xF:
        // Execute a VFP11 data operation extension instruction
        switch (uint8_t ext = (cn << 1) | (cp >> 2)) {
            case 0x00: return (fcpyd(fd, fm), completeData());
            case 0x01: return (fabsd(fd, fm), completeData());
            case 0x02: return (fnegd(fd, fm), completeData());
            case 0x03: return (fsqrtd(fd, fm), completeData());
            case 0x08: return (fcmpd(fd, fm), completeData());
            case 0x09: return (fcmpd(fd, fm, true), completeData());
            case 0x0A: return (fcmpzd(fd, fm), completeData());
            case 0x0B: return (fcmpzd(fd, fm, true), completeData());
            case 0x0F: return (fcvtsd(fd, fm), completeData());
            case 0x10: return (fuitod(fd, fm), completeData());
            case 0x11: return (fsitod(fd, fm), completeData());
            case 0x18: return (ftouid(fd, fm), completeData());
            case 0x19: return (ftouid(fd, fm, true), completeData());
            case 0x1A: return (ftosid(fd, fm), completeData());
            case 0x1B: return (ftosid(fd, fm, true), completeData());

        default:
            // Catch unknown VFP11 data operation extension bits
            LOG_CRIT("Unknown ARM11 core %d VFP11 data operation extension bits: 0x%X\n", id, ext);
            return false;
        }

    default:
        // Catch unknown VFP11 data operation opcode bits
        LOG_CRIT("Unknown ARM11 core %d VFP11 data operation opcode bits: 0x%X\n", id, pqrs);
        return false;
    }
}

bool Vfp11Interp::completeData() {
    // Hardware captures completed CDPs too. Disabled accesses and deferred
    // exceptions retain the context established by their exception paths.
    if ((fpexc & (BIT(30) | BIT(31))) == BIT(30)) {
        fpexc = (fpexc & ~0x78DU) | 0x700;
        fpinst = fpinst2 = dataInstruction;
    }
    return true;
}

bool Vfp11Interp::checkEnable() {
    // Ordinary VFP accesses trigger an outstanding exceptional state. System
    // context registers bypass this check so support code can save/clear EX.
    if ((fpexc & (BIT(30) | BIT(31))) == BIT(30)) return true;
    *core.arms[id].registers[15] -= 4;
    core.arms[id].exception(0x04);
    return false;
}

bool Vfp11Interp::checkDataEnable() {
    if (!checkEnable()) return false;
    // VFP11 IXE bounces all CDP instructions precisely, even exact operations
    // and bitwise copy/sign operations. Existing context remains stale.
    if (!(fpscr & BIT(12))) return true;
    fpexc |= BIT(31);
    *core.arms[id].registers[15] -= 4;
    core.arms[id].exception(0x04);
    return false;
}

bool Vfp11Interp::checkPrivileged() {
    if ((core.arms[id].cpsr & 31) != 0x10) return true;
    *core.arms[id].registers[15] -= 4;
    core.arms[id].exception(0x04);
    return false;
}

void Vfp11Interp::fmrs(uint32_t *rd, uint8_t sn) { // FMRS Rd,Sn
    // Read from a single register if enabled
    if (!checkEnable()) return;
    *rd = regs.u32[sn];
}

bool Vfp11Interp::fmrx(uint32_t *rd, uint8_t sys) { // FMRX Rd,sys
    // FPEXC and instruction context are privileged even when VFP is disabled.
    if ((sys == 0x10 || sys == 0x12 || sys == 0x14 || ((sys == 0 || sys == 0x0C || sys == 0x0E) && !(fpexc & BIT(30)))) &&
        !checkPrivileged()) return true;
    switch (sys) {
        case 0x00: *rd = 0x410120B4; return true; // FPSID
        case 0x0C: *rd = 0; return true; // MVFR1: no media extensions
        case 0x0E: *rd = 0x11111111; return true; // MVFR0: VFPv2, 16 D registers
        case 0x10: *rd = fpexc; return true; // FPEXC
        case 0x12: *rd = fpinst; return true; // FPINST
        case 0x14: *rd = fpinst2; return true; // FPINST2

    case 0x02: // FPSCR
        // Read from FPSCR if enabled, or move VFP flags to ARM for FMSTAT
        if (!checkEnable()) return true;
        if (rd == core.arms[id].registers[15]) // FMSTAT
            core.arms[id].cpsr = (core.arms[id].cpsr & ~0xF0000000) | (fpscr & 0xF0000000);
        else
            *rd = fpscr;
        return true;

    default:
        // Catch unknown VFP system register reads
        LOG_CRIT("Unknown read from ARM11 core %d VFP system register: 0x%X\n", id, sys);
        return false;
    }
}

void Vfp11Interp::fmsr(uint8_t sn, uint32_t rd) { // FMSR Sn,Rd
    // Write to a single register if enabled
    if (!checkEnable()) return;
    regs.u32[sn] = rd;
}

bool Vfp11Interp::fmxr(uint8_t sys, uint32_t rd) { // FMXR sys,Rd
    if ((sys == 0x10 || sys == 0x12 || sys == 0x14 || (sys == 0 && !(fpexc & BIT(30)))) &&
        !checkPrivileged()) return true;
    switch (sys) {
        case 0x00: return true; // FPSID writes serialize but never change the ID.
        case 0x10: fpexc = rd & 0xD000078D; return true; // FPEXC: reserved bits read zero.
        case 0x12: fpinst = (rd & 0x0FFFFFFF) | 0xE0000000; return true; // FPINST forces AL.
        case 0x14: fpinst2 = rd; return true; // FPINST2

    case 0x02: // FPSCR
        // Write to the FPSCR register if enabled
        if (!checkEnable()) return true;
        // VFPv2 implemented FPSCR fields (DDI0360F Table 18-6).
        fpscr = rd & 0xF3F79F9F;
        vecLength = ((fpscr >> 16) & 0x7) + 1;
        vecStride = (fpscr & (BIT(20) | BIT(21))); // Hardware also treats STRIDE=01 as two.
        return true;

    default:
        // Catch unknown VFP system register writes
        LOG_CRIT("Unknown write to ARM11 core %d VFP system register: 0x%X\n", id, sys);
        return false;
    }
}

void Vfp11Interp::fldsP(uint8_t fd, uint32_t rn, uint8_t ofs) { // FLDS Fd,[Rn,+ofs]
    // Load a single register from memory with positive offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn + (ofs << 2), 4, false);
    regs.u32[fd] = core.cp15.read<uint32_t>(id, rn + (ofs << 2));
}

void Vfp11Interp::fldsM(uint8_t fd, uint32_t rn, uint8_t ofs) { // FLDS Fd,[Rn,-ofs]
    // Load a single register from memory with negative offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn - (ofs << 2), 4, false);
    regs.u32[fd] = core.cp15.read<uint32_t>(id, rn - (ofs << 2));
}

void Vfp11Interp::flddP(uint8_t fd, uint32_t rn, uint8_t ofs) { // FLDD Fd,[Rn,+ofs]
    // Load a double register from memory with positive offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn + (ofs << 2), 4, false);
    unsigned wordXor = (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    regs.u32[(fd & ~0x1) ^ wordXor] = core.cp15.read<uint32_t>(id, rn + (ofs << 2) + 0);
    regs.u32[(fd | 0x1) ^ wordXor] = core.cp15.read<uint32_t>(id, rn + (ofs << 2) + 4);
}

void Vfp11Interp::flddM(uint8_t fd, uint32_t rn, uint8_t ofs) { // FLDD Fd,[Rn,-ofs]
    // Load a double register from memory with negative offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn - (ofs << 2), 4, false);
    unsigned wordXor = (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    regs.u32[(fd & ~0x1) ^ wordXor] = core.cp15.read<uint32_t>(id, rn - (ofs << 2) + 0);
    regs.u32[(fd | 0x1) ^ wordXor] = core.cp15.read<uint32_t>(id, rn - (ofs << 2) + 4);
}

void Vfp11Interp::fldmia(uint8_t fd, uint32_t rn, uint8_t ofs, bool wide) { // FLDMIA Rn,<Flist>
    // Load multiple VFP registers from memory with post-increment if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn, 4, false);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        regs.u32[((fd + i) & 0x1F) ^ wordXor] = core.cp15.read<uint32_t>(id, rn + (i << 2));
}

void Vfp11Interp::fldmiaW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide) { // FLDMIA Rn!,<Flist>
    // Load multiple VFP registers from memory with post-increment and writeback if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, *rn, 4, false);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        regs.u32[((fd + i) & 0x1F) ^ wordXor] = core.cp15.read<uint32_t>(id, *rn + (i << 2));
    *rn += (ofs << 2);
}

void Vfp11Interp::fldmdbW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide) { // FLDMDB Rn!,<Flist>
    // Load multiple VFP registers from memory with pre-decrement and writeback if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, *rn - (ofs << 2), 4, false);
    uint32_t address = *rn - (ofs << 2);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        regs.u32[((fd + i) & 0x1F) ^ wordXor] = core.cp15.read<uint32_t>(id, address + (i << 2));
    // Preserve the base on a data abort so the instruction can be retried.
    *rn = address;
}

void Vfp11Interp::fstsP(uint8_t fd, uint32_t rn, uint8_t ofs) { // FSTS Fd,[Rn,+ofs]
    // Store a single register to memory with positive offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn + (ofs << 2), 4, true);
    core.cp15.write<uint32_t>(id, rn + (ofs << 2), regs.u32[fd]);
}

void Vfp11Interp::fstsM(uint8_t fd, uint32_t rn, uint8_t ofs) { // FSTS Fd,[Rn,-ofs]
    // Store a single register to memory with negative offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn - (ofs << 2), 4, true);
    core.cp15.write<uint32_t>(id, rn - (ofs << 2), regs.u32[fd]);
}

void Vfp11Interp::fstdP(uint8_t fd, uint32_t rn, uint8_t ofs) { // FSTD Fd,[Rn,+ofs]
    // Store a double register to memory with positive offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn + (ofs << 2), 4, true);
    unsigned wordXor = (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    core.cp15.write<uint32_t>(id, rn + (ofs << 2) + 0, regs.u32[(fd & ~0x1) ^ wordXor]);
    core.cp15.write<uint32_t>(id, rn + (ofs << 2) + 4, regs.u32[(fd | 0x1) ^ wordXor]);
}

void Vfp11Interp::fstdM(uint8_t fd, uint32_t rn, uint8_t ofs) { // FSTD Fd,[Rn,-ofs]
    // Store a double register to memory with negative offset if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn - (ofs << 2), 4, true);
    unsigned wordXor = (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    core.cp15.write<uint32_t>(id, rn - (ofs << 2) + 0, regs.u32[(fd & ~0x1) ^ wordXor]);
    core.cp15.write<uint32_t>(id, rn - (ofs << 2) + 4, regs.u32[(fd | 0x1) ^ wordXor]);
}

void Vfp11Interp::fstmia(uint8_t fd, uint32_t rn, uint8_t ofs, bool wide) { // FSTMIA Rn,<Flist>
    // Store multiple VFP registers to memory with post-increment if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, rn, 4, true);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        core.cp15.write<uint32_t>(id, rn + (i << 2), regs.u32[((fd + i) & 0x1F) ^ wordXor]);
}

void Vfp11Interp::fstmiaW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide) { // FSTMIA Rn!,<Flist>
    // Store multiple VFP registers to memory with post-increment and writeback if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, *rn, 4, true);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        core.cp15.write<uint32_t>(id, *rn + (i << 2), regs.u32[((fd + i) & 0x1F) ^ wordXor]);
    *rn += (ofs << 2);
}

void Vfp11Interp::fstmdbW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide) { // FSTMDB Rn!,<Flist>
    // Store multiple VFP registers to memory with pre-decrement and writeback if enabled
    if (!checkEnable()) return;
    core.cp15.checkNaturalAlignment(id, *rn - (ofs << 2), 4, true);
    uint32_t address = *rn - (ofs << 2);
    unsigned wordXor = wide && (core.arms[id].cpsr & BIT(9)) ? 1 : 0;
    for (int i = 0; i < (wide ? ofs & ~1 : ofs); i++)
        core.cp15.write<uint32_t>(id, address + (i << 2), regs.u32[((fd + i) & 0x1F) ^ wordXor]);
    // Preserve the base on a data abort so the instruction can be retried.
    *rn = address;
}

void Vfp11Interp::fadds(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, Add); }
void Vfp11Interp::fsubs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, Subtract); }
void Vfp11Interp::fdivs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, Divide); }
void Vfp11Interp::fmuls(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, Multiply); }
void Vfp11Interp::fnmuls(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, NegatedMultiply); }

void Vfp11Interp::fmacs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, MultiplyAccumulate); }
void Vfp11Interp::fnmacs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, NegatedMultiplyAccumulate); }
void Vfp11Interp::fmscs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, MultiplySubtract); }
void Vfp11Interp::fnmscs(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, false, NegatedMultiplySubtract); }

void Vfp11Interp::faddd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, Add); }
void Vfp11Interp::fsubd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, Subtract); }
void Vfp11Interp::fdivd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, Divide); }
void Vfp11Interp::fmuld(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, Multiply); }
void Vfp11Interp::fnmuld(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, NegatedMultiply); }
void Vfp11Interp::fmacd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, MultiplyAccumulate); }
void Vfp11Interp::fnmacd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, NegatedMultiplyAccumulate); }
void Vfp11Interp::fmscd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, MultiplySubtract); }
void Vfp11Interp::fnmscd(uint8_t fd, uint8_t fn, uint8_t fm) { arithmetic(fd, fn, fm, true, NegatedMultiplySubtract); }

uint64_t Vfp11Interp::multiplyBits(uint64_t a, uint64_t b, bool wide, bool *flushed) {
    if (flushed) *flushed = false;
    unsigned fractionBits = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    uint64_t implicit = uint64_t(1) << fractionBits, fractionMask = implicit - 1;
    uint64_t signMask = uint64_t(1) << (wide ? 63 : 31);
    uint64_t infinity = uint64_t(maxExponent) << fractionBits, defaultNan = infinity | (implicit >> 1);
    unsigned ea = (a >> fractionBits) & maxExponent, eb = (b >> fractionBits) & maxExponent;
    uint64_t fa = a & fractionMask, fb = b & fractionMask;
    bool nanA = ea == maxExponent && fa, nanB = eb == maxExponent && fb;
    bool signaling = (nanA && !(fa & (implicit >> 1))) || (nanB && !(fb & (implicit >> 1)));
    bool subA = !ea && fa, subB = !eb && fb;
    int initialExponent = int(ea) + int(eb) - int(maxExponent >> 1);
    // VFP11 handles non-DN NaNs and non-FZ subnormals in support code.
    // A subnormal multiplicand can also set the pessimistic UFC detector.
    if (((nanA || nanB) && !(fpscr & BIT(25))) || ((subA || subB) && !(fpscr & BIT(24)))) {
        uint32_t flags = BIT(7);
        if ((subA || subB) && !(fpscr & BIT(24)) && initialExponent <= 0) flags |= BIT(3);
        raiseException(flags); return 0;
    }
    if (subA || subB) {
        // Editions disagree about FPSCR.IDC on an IDE trap. Retain the
        // existing exception policy; INV is clear in FZ mode (DDI0274H 5.5.1).
        if (fpscr & BIT(15)) { raiseException(0); return 0; }
        fpscr |= BIT(7);
        if (subA) a = 0;
        if (subB) b = 0;
    }
    bool zeroA = !(a & ~signMask), zeroB = !(b & ~signMask);
    bool infA = ea == maxExponent && !fa, infB = eb == maxExponent && !fb;
    bool invalid = signaling || (zeroA && infB) || (infA && zeroB);
    if (invalid) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return 0; }
        fpscr |= BIT(0);
    }
    if (nanA || nanB || invalid) return defaultNan;
    uint64_t sign = (a ^ b) & signMask;
    if (infA || infB) return sign | infinity;
    if (zeroA || zeroB) return sign;
    // DDI0360F Table 20-9: these tests use the initial, biased product
    // exponent, before significand normalization or rounding.
    if ((fpscr & BIT(10)) && initialExponent >= int(maxExponent) - 2) {
        raiseException(BIT(2)); return 0;
    }
    if (!(fpscr & BIT(24)) && initialExponent <= 0) { raiseException(BIT(3)); return 0; }

    // An exact 24x24 or 53x53 product, using portable 32-bit limbs. No host
    // floating-point environment, extended precision, or 128-bit type is used.
    a = implicit | fa; b = implicit | fb;
    uint64_t p0 = uint64_t(uint32_t(a)) * uint32_t(b);
    uint64_t p1 = uint64_t(uint32_t(a)) * (b >> 32);
    uint64_t p2 = (a >> 32) * uint32_t(b), p3 = (a >> 32) * (b >> 32);
    uint64_t middle = (p0 >> 32) + uint32_t(p1) + uint32_t(p2);
    uint64_t low = (middle << 32) | uint32_t(p0);
    uint64_t high = p3 + (p1 >> 32) + (p2 >> 32) + (middle >> 32);
    bool carry = wide ? bool(high & (uint64_t(1) << 41)) : bool(low & (uint64_t(1) << 47));
    int exponent = initialExponent + carry;
    if (exponent <= 0) {
        // FZ tininess is tested before rounding; UFE is ignored and IXC is
        // not set. Even a negative tiny product becomes positive zero.
        if (flushed) *flushed = true;
        fpscr |= BIT(3); return 0;
    }
    unsigned shift = fractionBits + carry, mode = (fpscr >> 22) & 3;
    uint64_t rounded = (low >> shift) | (high << (64 - shift));
    uint64_t remainder = low & ((uint64_t(1) << shift) - 1), half = uint64_t(1) << (shift - 1);
    bool increment = mode == 0 ? remainder > half || (remainder == half && (rounded & 1)) :
        mode == 1 ? !sign && remainder : mode == 2 ? sign && remainder : false;
    if (increment && ++rounded == (implicit << 1)) { rounded >>= 1; ++exponent; }
    if (exponent >= int(maxExponent)) {
        fpscr |= BIT(2) | BIT(4);
        bool toInfinity = mode == 0 || (mode == 1 && !sign) || (mode == 2 && sign);
        return sign | (toInfinity ? infinity : infinity - 1);
    }
    if (remainder) fpscr |= BIT(4);
    return sign | (uint64_t(exponent) << fractionBits) | (rounded & fractionMask);
}

uint64_t Vfp11Interp::addBits(uint64_t a, uint64_t b, bool wide, bool subtract, int preliminaryExponent) {
    unsigned fractionBits = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    uint64_t implicit = uint64_t(1) << fractionBits, fractionMask = implicit - 1;
    uint64_t signMask = uint64_t(1) << (wide ? 63 : 31);
    uint64_t infinity = uint64_t(maxExponent) << fractionBits, defaultNan = infinity | (implicit >> 1);
    unsigned ea = (a >> fractionBits) & maxExponent, eb = (b >> fractionBits) & maxExponent;
    uint64_t fa = a & fractionMask, fb = b & fractionMask;
    bool nanA = ea == maxExponent && fa, nanB = eb == maxExponent && fb;
    bool signaling = (nanA && !(fa & (implicit >> 1))) || (nanB && !(fb & (implicit >> 1)));
    bool subA = !ea && fa, subB = !eb && fb;
    if (((nanA || nanB) && !(fpscr & BIT(25))) || ((subA || subB) && !(fpscr & BIT(24)))) {
        raiseException(BIT(7)); return 0;
    }
    if (subA || subB) {
        if (fpscr & BIT(15)) { raiseException(0); return 0; }
        fpscr |= BIT(7);
        if (subA) a = 0;
        if (subB) b = 0;
    }
    // Subtraction reverses the second operand after input flushing, so a
    // flushed negative subnormal is +0 before it becomes the subtrahend.
    if (subtract) b ^= signMask;
    bool unlike = (a ^ b) & signMask;
    bool infA = ea == maxExponent && !fa, infB = eb == maxExponent && !fb;
    bool invalid = signaling || (infA && infB && unlike);
    if (invalid) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return 0; }
        fpscr |= BIT(0);
    }
    if (nanA || nanB || invalid) return defaultNan;
    if (infA) return a;
    if (infB) return b;
    unsigned mode = (fpscr >> 22) & 3;
    bool zeroA = !(a & ~signMask), zeroB = !(b & ~signMask);
    if (zeroA && zeroB) return unlike ? (mode == 2 ? signMask : 0) : a;

    unsigned initialExponent = preliminaryExponent < 0 ? std::max(ea, eb) : unsigned(preliminaryExponent);
    // DDI0360F 20.12.1, Table 20-8: USA can lose an entire significand
    // through cancellation. These are preliminary, not final-result tests.
    if ((fpscr & BIT(10)) && initialExponent >= maxExponent - 2) {
        raiseException(BIT(2)); return 0;
    }
    // The console's zero-operand sweeps bypass underflow ranges, while a
    // zero still participates in the separate OFE exponent detector above.
    if (!(fpscr & BIT(24)) && !zeroA && !zeroB && initialExponent < (unlike ? (wide ? 64U : 32U) : 1U)) {
        raiseException(BIT(3)); return 0;
    }
    if (zeroA) return b;
    if (zeroB) return a;

    // Order magnitudes, then align with guard, round and sticky bits. A large
    // exponent gap cannot cancel more than one leading bit; close operands
    // align exactly, retaining all bits needed for deep cancellation.
    if ((a & ~signMask) < (b & ~signMask)) { std::swap(a, b); std::swap(ea, eb); }
    uint64_t sign = a & signMask;
    uint64_t sa = (implicit | (a & fractionMask)) << 3;
    uint64_t sb = (implicit | (b & fractionMask)) << 3;
    auto shiftRightJam = [](uint64_t value, unsigned distance) -> uint64_t {
        if (!distance) return value;
        if (distance >= 64) return value != 0;
        return (value >> distance) | ((value & ((uint64_t(1) << distance) - 1)) != 0);
    };
    sb = shiftRightJam(sb, ea - eb);
    uint64_t sum = unlike ? sa - sb : sa + sb;
    if (!sum) return mode == 2 ? signMask : 0;
    int exponent = ea;
    if (sum & (implicit << 4)) { sum = shiftRightJam(sum, 1); ++exponent; }
    else while (!(sum & (implicit << 3))) { sum <<= 1; --exponent; }
    if (exponent <= 0) {
        if (!(fpscr & BIT(24))) { raiseException(BIT(3)); return 0; }
        fpscr |= BIT(3); return 0; // Tiny before rounding, +0, UFC without IXC.
    }
    uint64_t rounded = sum >> 3;
    unsigned remainder = sum & 7;
    bool increment = mode == 0 ? remainder > 4 || (remainder == 4 && (rounded & 1)) :
        mode == 1 ? !sign && remainder : mode == 2 ? sign && remainder : false;
    if (increment && ++rounded == (implicit << 1)) { rounded >>= 1; ++exponent; }
    if (exponent >= int(maxExponent)) {
        fpscr |= BIT(2) | BIT(4);
        bool toInfinity = mode == 0 || (mode == 1 && !sign) || (mode == 2 && sign);
        return sign | (toInfinity ? infinity : infinity - 1);
    }
    if (remainder) fpscr |= BIT(4);
    return sign | (uint64_t(exponent) << fractionBits) | (rounded & fractionMask);
}

uint64_t Vfp11Interp::divideBits(uint64_t a, uint64_t b, bool wide) {
    unsigned fractionBits = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    uint64_t implicit = uint64_t(1) << fractionBits, fractionMask = implicit - 1;
    uint64_t signMask = uint64_t(1) << (wide ? 63 : 31);
    uint64_t infinity = uint64_t(maxExponent) << fractionBits, defaultNan = infinity | (implicit >> 1);
    unsigned ea = (a >> fractionBits) & maxExponent, eb = (b >> fractionBits) & maxExponent;
    uint64_t fa = a & fractionMask, fb = b & fractionMask;
    bool nanA = ea == maxExponent && fa, nanB = eb == maxExponent && fb;
    bool signaling = (nanA && !(fa & (implicit >> 1))) || (nanB && !(fb & (implicit >> 1)));
    bool subA = !ea && fa, subB = !eb && fb;
    int initialExponent = int(ea) - int(eb) + int(maxExponent >> 1);
    if (((nanA || nanB) && !(fpscr & BIT(25))) || ((subA || subB) && !(fpscr & BIT(24)))) {
        uint32_t flags = BIT(7);
        if ((subA || subB) && !(fpscr & BIT(24)) && initialExponent <= 1) flags |= BIT(3);
        raiseException(flags); return 0;
    }
    if (subA || subB) {
        if (fpscr & BIT(15)) { raiseException(0); return 0; }
        fpscr |= BIT(7);
        if (subA) a = 0;
        if (subB) b = 0;
    }
    bool zeroA = !(a & ~signMask), zeroB = !(b & ~signMask);
    bool infA = ea == maxExponent && !fa, infB = eb == maxExponent && !fb;
    bool invalid = signaling || (zeroA && zeroB) || (infA && infB);
    if (invalid) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return 0; }
        fpscr |= BIT(0);
    }
    if (nanA || nanB || invalid) return defaultNan;
    uint64_t sign = (a ^ b) & signMask;
    if (infA) return sign | infinity;
    if (infB) return sign;
    if (zeroB) {
        // FPEXC has no division-by-zero flag. DZE raises EX without setting
        // reserved bit 1 or accumulating FPSCR.DZC (DDI0360F 18.4.3/20.7).
        if (fpscr & BIT(9)) { raiseException(0); return 0; }
        fpscr |= BIT(1); return sign | infinity;
    }
    if (zeroA) return sign;
    if ((fpscr & BIT(10)) && initialExponent >= int(maxExponent) - 2) {
        raiseException(BIT(2)); return 0;
    }
    // A quotient may require one left shift. Non-FZ hardware therefore
    // bounces at preliminary exponent 1 as well (DDI0360F Table 20-10).
    if (!(fpscr & BIT(24)) && initialExponent <= 1) { raiseException(BIT(3)); return 0; }

    uint64_t numerator = implicit | fa, denominator = implicit | fb;
    int exponent = initialExponent;
    if (numerator < denominator) { numerator <<= 1; --exponent; }
    if (exponent <= 0) { fpscr |= BIT(3); return 0; }
    // Restoring division generates the significand plus guard/round/sticky
    // bits. The remainder is always below a 53-bit denominator, so doubling
    // it and the entire 56-bit quotient fit in portable uint64_t arithmetic.
    uint64_t quotient = 1, remainder = numerator - denominator;
    for (unsigned i = 0; i < fractionBits + 3; ++i) {
        remainder <<= 1; quotient <<= 1;
        if (remainder >= denominator) { remainder -= denominator; quotient |= 1; }
    }
    if (remainder) quotient |= 1;
    uint64_t rounded = quotient >> 3;
    unsigned tail = quotient & 7, mode = (fpscr >> 22) & 3;
    bool increment = mode == 0 ? tail > 4 || (tail == 4 && (rounded & 1)) :
        mode == 1 ? !sign && tail : mode == 2 ? sign && tail : false;
    if (increment && ++rounded == (implicit << 1)) { rounded >>= 1; ++exponent; }
    if (exponent >= int(maxExponent)) {
        fpscr |= BIT(2) | BIT(4);
        bool toInfinity = mode == 0 || (mode == 1 && !sign) || (mode == 2 && sign);
        return sign | (toInfinity ? infinity : infinity - 1);
    }
    if (tail) fpscr |= BIT(4);
    return sign | (uint64_t(exponent) << fractionBits) | (rounded & fractionMask);
}

uint64_t Vfp11Interp::accumulateBits(uint64_t a, uint64_t b, uint64_t accumulator, bool wide, unsigned variant) {
    unsigned f = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    uint64_t signMask = uint64_t(1) << (wide ? 63 : 31), infinity = uint64_t(maxExponent) << f;
    uint64_t fractionMask = (uint64_t(1) << f)-1, quiet = uint64_t(1) << (f-1);
    unsigned ea = (a >> f) & maxExponent, eb = (b >> f) & maxExponent;
    unsigned ec = (accumulator >> f) & maxExponent;
    int productExponent = int(ea) + int(eb) - int(maxExponent >> 1);
    bool nanA = ea == maxExponent && (a & fractionMask), nanB = eb == maxExponent && (b & fractionMask);
    bool nanC = ec == maxExponent && (accumulator & fractionMask);
    bool subA = !ea && (a & fractionMask), subB = !eb && (b & fractionMask);
    bool subC = !ec && (accumulator & fractionMask);
    // Original instruction inputs are checked before either arithmetic
    // stage. Console bounce censuses retain FPSCR even for an SNaN and IOE.
    if (((nanA || nanB || nanC) && !(fpscr & BIT(25))) || ((subA || subB || subC) && !(fpscr & BIT(24)))) {
        uint32_t flags = BIT(7);
        if (!(fpscr & BIT(24)) && ea < maxExponent && eb < maxExponent &&
            (a & ~signMask) && (b & ~signMask) && productExponent <= 0) flags |= BIT(3);
        raiseException(flags); return 0;
    }
    if (subA || subB || subC) {
        if (fpscr & BIT(15)) { raiseException(0); return 0; }
        fpscr |= BIT(7);
        if (subA) a = 0;
        if (subB) b = 0;
        if (subC) accumulator = 0; // Input flush precedes the accumulator negation.
    }
    bool signaling = (nanA && !(a & quiet)) || (nanB && !(b & quiet)) || (nanC && !(accumulator & quiet));
    if (signaling) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return 0; }
        fpscr |= BIT(0);
    }
    uint64_t productSign = (a ^ b) & signMask;
    if (variant & 1) productSign ^= signMask;
    uint64_t accumulatorSign = accumulator & signMask;
    if (variant & 2) accumulatorSign ^= signMask;
    // DDI0360F 20.6.1: even a finite product can cause a pessimistic
    // invalid-operation bounce when it might overflow opposite an infinity.
    if ((fpscr & BIT(8)) && (accumulator & ~signMask) == infinity &&
        ea && ea < maxExponent && eb && eb < maxExponent &&
        productSign != accumulatorSign && productExponent >= int(maxExponent)-2) {
        raiseException(BIT(0) | (fpscr & BIT(10) ? BIT(2) : 0)); return 0;
    }
    // DDI0100I C3.1.2 / DDI0360F 16.4.1: two independent rounding
    // stages. A multiply bounce must leave the original accumulator intact.
    uint64_t product = multiplyBits(a,b,wide);
    if (fpexc & BIT(31)) return 0;
    // A NaN generated by 0*infinity is an intermediate result, not a new
    // instruction input. It completes with the default NaN even with DN=0.
    if ((product & infinity) == infinity && (product & fractionMask)) return infinity | quiet;
    if (variant & 1) product ^= signMask;
    if (variant & 2) accumulator ^= signMask;
    // MAC detectors use the preliminary product exponent, not the rounded
    // product's exponent after a normalization carry (DDI0360F 20.12.4).
    bool zeroProduct = !(a & ~signMask) || !(b & ~signMask);
    int initialAddExponent = std::max(int(ec),zeroProduct ? 0 : productExponent);
    return addBits(accumulator,product,wide,false,initialAddExponent);
}

void Vfp11Interp::arithmetic(uint8_t fd, uint8_t fn, uint8_t fm, bool wide, ArithmeticOp operation) {
    if (!checkEnable()) return;
    unsigned bankMask = wide ? 3 : 7, d = wide ? fd >> 1 : fd;
    unsigned n = wide ? fn >> 1 : fn, m = wide ? fm >> 1 : fm;
    unsigned count = fd < 8 || vecLength > ((bankMask + 1) >> vecStride) ? 1 : vecLength;
    auto read = [&](unsigned r) -> uint64_t {
        return wide ? uint64_t(regs.u32[r*2]) | (uint64_t(regs.u32[r*2+1]) << 32) : regs.u32[r];
    };
    for (unsigned i = 0; i < count; ++i) {
        unsigned offset = i << vecStride;
        unsigned di = (d & ~bankMask) | ((d + offset) & bankMask);
        unsigned ni = (n & ~bankMask) | ((n + offset) & bankMask);
        unsigned mi = fm < 8 ? m : (m & ~bankMask) | ((m + offset) & bankMask);
        uint64_t a = read(ni), b = read(mi), result;
        bool flushed = false;
        if (operation >= MultiplyAccumulate) result = accumulateBits(a,b,read(di),wide,operation-MultiplyAccumulate);
        else if (operation == Divide) result = divideBits(a, b, wide);
        else if (operation == Add || operation == Subtract) result = addBits(a, b, wide, operation == Subtract);
        else result = multiplyBits(a, b, wide, &flushed);
        if (fpexc & BIT(31)) {
            fpexc = (fpexc & ~0x700U) | (((count - i - 2) & 7) << 8);
            // Capture the exceptional vector iteration, preserving scalar M.
            if (wide) fpinst = (fpinst & ~0x000FF00FU) | (ni << 16) | (di << 12) | mi;
            else fpinst = (fpinst & ~0x004FF0AFU) | ((ni >> 1) << 16) | ((di >> 1) << 12) |
                (mi >> 1) | ((di & 1) << 22) | ((ni & 1) << 7) | ((mi & 1) << 5);
            return;
        }
        // VFP11 console captures resolve the contested NaN sign to positive.
        // FZ applies to the final FNMUL result; only exact zeros are negated.
        if (operation == NegatedMultiply && !flushed) {
            uint64_t infinity = wide ? 0x7FF0000000000000ULL : 0x7F800000ULL;
            uint64_t fraction = wide ? 0xFFFFFFFFFFFFFULL : 0x7FFFFFULL;
            if ((result & infinity) != infinity || !(result & fraction)) result ^= uint64_t(1) << (wide ? 63 : 31);
        }
        if (wide) { regs.u32[di*2] = result; regs.u32[di*2+1] = result >> 32; }
        else regs.u32[di] = result;
    }
}

void Vfp11Interp::fcpys(uint8_t fd, uint8_t fm) { copySign(fd, fm, false, 0); }
void Vfp11Interp::fabss(uint8_t fd, uint8_t fm) { copySign(fd, fm, false, 1); }
void Vfp11Interp::fnegs(uint8_t fd, uint8_t fm) { copySign(fd, fm, false, 2); }
void Vfp11Interp::fsqrts(uint8_t fd, uint8_t fm) { squareRoot(fd, fm, false); }

uint64_t Vfp11Interp::squareRootBits(uint64_t input, bool wide) {
    unsigned fractionBits = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    uint64_t implicit = uint64_t(1) << fractionBits, fractionMask = implicit - 1;
    uint64_t signMask = uint64_t(1) << (wide ? 63 : 31);
    uint64_t infinity = uint64_t(maxExponent) << fractionBits, defaultNan = infinity | (implicit >> 1);
    unsigned exponent = (input >> fractionBits) & maxExponent;
    uint64_t fraction = input & fractionMask;
    bool nan = exponent == maxExponent && fraction;
    bool signaling = nan && !(fraction & (implicit >> 1)), subnormal = !exponent && fraction;
    if ((nan && !(fpscr & BIT(25))) || (subnormal && !(fpscr & BIT(24)))) {
        raiseException(BIT(7)); return 0;
    }
    if (subnormal) {
        if (fpscr & BIT(15)) { raiseException(0); return 0; }
        fpscr |= BIT(7); input = 0; // ARM11 flushes either input sign to +0.
    }
    bool zero = !(input & ~signMask);
    bool invalid = signaling || (!nan && !zero && (input & signMask));
    if (invalid) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return 0; }
        fpscr |= BIT(0);
    }
    if (nan || invalid) return defaultNan;
    if (zero || exponent == maxExponent) return input; // Includes exact -0.

    int unbiased = int(exponent) - int(maxExponent >> 1);
    uint64_t significand = implicit | fraction;
    if (unbiased % 2) { significand <<= 1; --unbiased; }
    unsigned outputExponent = unbiased / 2 + int(maxExponent >> 1);
    // Compute sqrt(significand << (fractionBits + 6)), one bit-pair at a
    // time. The conceptual radicand has up to 112 bits, but the root and
    // remainder/trial fit in 56 and 58 bits. No 128-bit type is required.
    unsigned scale = fractionBits + 6;
    auto bit = [&](unsigned position) -> uint64_t {
        return position < scale ? 0 : (significand >> (position - scale)) & 1;
    };
    uint64_t root = 0, remainder = 0;
    for (int i = int(fractionBits) + 3; i >= 0; --i) {
        remainder = (remainder << 2) | (bit(unsigned(i)*2+1) << 1) | bit(unsigned(i)*2);
        uint64_t trial = (root << 2) | 1;
        root <<= 1;
        if (remainder >= trial) { remainder -= trial; root |= 1; }
    }
    if (remainder) root |= 1;
    uint64_t rounded = root >> 3;
    unsigned tail = root & 7, mode = (fpscr >> 22) & 3;
    bool increment = mode == 0 ? tail > 4 || (tail == 4 && (rounded & 1)) : mode == 1 && tail;
    if (increment && ++rounded == (implicit << 1)) { rounded >>= 1; ++outputExponent; }
    if (tail) fpscr |= BIT(4);
    // DDI0360F 20.12.6: square root cannot overflow or underflow.
    return (uint64_t(outputExponent) << fractionBits) | (rounded & fractionMask);
}

void Vfp11Interp::squareRoot(uint8_t fd, uint8_t fm, bool wide) {
    if (!checkEnable()) return;
    unsigned bankMask = wide ? 3 : 7, d = wide ? fd >> 1 : fd, m = wide ? fm >> 1 : fm;
    unsigned count = fd < 8 || vecLength > ((bankMask + 1) >> vecStride) ? 1 : vecLength;
    for (unsigned i = 0; i < count; ++i) {
        unsigned offset = i << vecStride;
        unsigned di = (d & ~bankMask) | ((d + offset) & bankMask);
        unsigned mi = fm < 8 ? m : (m & ~bankMask) | ((m + offset) & bankMask);
        uint64_t input = wide ? uint64_t(regs.u32[mi*2]) | (uint64_t(regs.u32[mi*2+1]) << 32) : regs.u32[mi];
        uint64_t result = squareRootBits(input, wide);
        if (fpexc & BIT(31)) {
            fpexc = (fpexc & ~0x700U) | (((count - i - 2) & 7) << 8);
            // FSQRT has no Fn: retain its opcode in CRn and N instead of
            // rewriting those fields as the three-operand vector path does.
            if (wide) fpinst = (fpinst & ~0x0000F00FU) | (di << 12) | mi;
            else fpinst = (fpinst & ~0x0040F02FU) | ((di >> 1) << 12) | (mi >> 1) |
                ((di & 1) << 22) | ((mi & 1) << 5);
            return;
        }
        if (wide) { regs.u32[di*2] = result; regs.u32[di*2+1] = result >> 32; }
        else regs.u32[di] = result;
    }
}

void Vfp11Interp::copySign(uint8_t fd, uint8_t fm, bool wide, unsigned operation) {
    if (!checkEnable()) return;
    unsigned d = wide ? fd >> 1 : fd, m = wide ? fm >> 1 : fm;
    unsigned bankMask = wide ? 3 : 7;
    unsigned count = (vecLength == 1 || fd < 8 || vecLength > ((wide ? 4 : 8) >> vecStride)) ? 1 : vecLength;
    for (unsigned n = 0; n < count; ++n) {
        unsigned offset = n << vecStride;
        unsigned dest = count == 1 ? d : (d & ~bankMask) | ((d + offset) & bankMask);
        unsigned source = count == 1 || fm < 8 ? m : (m & ~bankMask) | ((m + offset) & bankMask);
        if (wide) {
            uint32_t low = regs.u32[source * 2], high = regs.u32[source * 2 + 1];
            if (operation == 1) high &= 0x7FFFFFFF;
            else if (operation == 2) high ^= 0x80000000;
            regs.u32[dest * 2] = low;
            regs.u32[dest * 2 + 1] = high;
        } else {
            uint32_t value = regs.u32[source];
            if (operation == 1) value &= 0x7FFFFFFF;
            else if (operation == 2) value ^= 0x80000000;
            regs.u32[dest] = value;
        }
    }
}

void Vfp11Interp::raiseException(uint32_t flags) {
    // Scalar, serialized execution: no pretrigger instruction and no remaining
    // vector iterations. The next ordinary VFP access takes undefined.
    fpexc = (fpexc & BIT(30)) | BIT(31) | 0x700 | flags;
    fpinst = dataInstruction; // Reconstructed with AL condition as required.
}

void Vfp11Interp::compare(uint64_t a, uint64_t b, bool wide, bool exceptional) {
    if (!checkEnable()) return;
    uint64_t sign = wide ? 0x8000000000000000ULL : 0x80000000ULL;
    uint64_t exponent = wide ? 0x7FF0000000000000ULL : 0x7F800000ULL;
    uint64_t fraction = wide ? 0x000FFFFFFFFFFFFFULL : 0x007FFFFFULL;
    uint64_t quiet = wide ? 0x0008000000000000ULL : 0x00400000ULL;
    bool nanA = (a & exponent) == exponent && (a & fraction);
    bool nanB = (b & exponent) == exponent && (b & fraction);
    bool subA = !(a & exponent) && (a & fraction);
    bool subB = !(b & exponent) && (b & fraction);
    if (((nanA || nanB) && !(fpscr & BIT(25))) || ((subA || subB) && !(fpscr & BIT(24)))) {
        raiseException(BIT(7));
        return;
    }
    if (subA || subB) {
        if (fpscr & BIT(15)) { raiseException(0); return; }
        fpscr |= BIT(7); // Only accumulate an untrapped input-denormal exception.
        if (subA) a = 0;
        if (subB) b = 0;
    }
    bool unordered = nanA || nanB;
    if ((exceptional && unordered) || (nanA && !(a & quiet)) || (nanB && !(b & quiet))) {
        if (fpscr & BIT(8)) { raiseException(BIT(0)); return; }
        fpscr |= BIT(0);
    }
    uint32_t flags;
    if (unordered) flags = 0x30000000;
    else if (a == b || (!(a & ~sign) && !(b & ~sign))) flags = 0x60000000;
    else {
        bool less = ((a ^ b) & sign) ? bool(a & sign) : (a & sign) ? a > b : a < b;
        flags = less ? 0x80000000 : 0x20000000;
    }
    fpscr = (fpscr & 0x0FFFFFFF) | flags;
}

void Vfp11Interp::fcmps(uint8_t fd, uint8_t fm, bool exceptional) {
    compare(regs.u32[fd],
        regs.u32[fm], false, exceptional);
}

void Vfp11Interp::fcmpzs(uint8_t fd, uint8_t fm, bool exceptional) {
    compare(regs.u32[fd],
        0, false, exceptional);
}

void Vfp11Interp::fcvtds(uint8_t fd, uint8_t fm) { // FCVTDS Dd,Sm
    if (!checkEnable()) return;
    uint32_t input = regs.u32[fm];
    unsigned exponent = (input >> 23) & 0xFF, fraction = input & 0x7FFFFF;
    bool nan = exponent == 0xFF && fraction, subnormal = exponent == 0 && fraction;
    if ((nan && !(fpscr & BIT(25))) || (subnormal && !(fpscr & BIT(24)))) {
        raiseException(BIT(7) | (subnormal ? BIT(3) : 0)); return;
    }
    uint64_t result;
    if (nan) {
        if (!(fraction & BIT(22))) {
            if (fpscr & BIT(8)) { raiseException(BIT(0)); return; }
            fpscr |= BIT(0);
        }
        result = 0x7FF8000000000000ULL;
    } else if (subnormal) {
        if (fpscr & BIT(15)) { raiseException(0); return; }
        fpscr |= BIT(7);
        result = 0; // VFP11 flushes both signs to positive zero.
    } else {
        result = uint64_t(input & BIT(31)) << 32;
        if (exponent == 0xFF) result |= 0x7FF0000000000000ULL;
        else if (exponent) result |= (uint64_t(exponent + 896) << 52) | (uint64_t(fraction) << 29);
    }
    regs.u32[fd & ~1] = result;
    regs.u32[fd | 1] = result >> 32;
}

void Vfp11Interp::fromInteger(uint8_t fd, uint8_t fm, bool wide, bool signedInput) {
    if (!checkEnable()) return;
    uint32_t value = regs.u32[fm];
    bool negative = signedInput && (value & BIT(31));
    uint32_t magnitude = negative ? 0U - value : value;
    uint64_t bits = 0;
    if (magnitude) {
        unsigned exponent = 0;
        for (uint32_t n = magnitude; n >>= 1;) ++exponent;
        unsigned fractionBits = wide ? 52 : 23;
        uint64_t significand;
        if (exponent <= fractionBits) significand = uint64_t(magnitude) << (fractionBits - exponent);
        else {
            unsigned shift = exponent - fractionBits;
            significand = magnitude >> shift;
            uint32_t remainder = magnitude & ((1U << shift) - 1);
            if (remainder) {
                fpscr |= BIT(4);
                bool increment = false;
                switch ((fpscr >> 22) & 3) {
                case 0: { // Nearest, ties to even.
                    uint32_t half = 1U << (shift - 1);
                    increment = remainder > half || (remainder == half && (significand & 1));
                    break;
                }
                case 1: increment = !negative; break; // +infinity
                case 2: increment = negative; break; // -infinity
                case 3: break; // Toward zero
                }
                if (increment && ++significand == (uint64_t(1) << (fractionBits + 1))) {
                    significand >>= 1;
                    ++exponent;
                }
            }
        }
        bits = (uint64_t(negative) << (wide ? 63 : 31)) |
            (uint64_t(exponent + (wide ? 1023 : 127)) << fractionBits) |
            (significand & ((uint64_t(1) << fractionBits) - 1));
    }
    if (wide) {
        regs.u32[fd & ~1] = bits;
        regs.u32[fd | 1] = bits >> 32;
    } else regs.u32[fd] = bits;
}

void Vfp11Interp::fuitos(uint8_t fd, uint8_t fm) {
    fromInteger(fd, fm, false, false);
}

void Vfp11Interp::fsitos(uint8_t fd, uint8_t fm) {
    fromInteger(fd, fm, false, true);
}

void Vfp11Interp::toInteger(uint8_t fd, uint8_t fm, bool wide, bool signedOutput, bool zero) {
    if (!checkEnable()) return;
    uint64_t bits = wide ? uint64_t(regs.u32[fm & ~1]) | (uint64_t(regs.u32[fm | 1]) << 32) : regs.u32[fm];
    unsigned fractionBits = wide ? 52 : 23, maxExponent = wide ? 2047 : 255;
    bool negative = bits >> (wide ? 63 : 31);
    unsigned exponent = (bits >> fractionBits) & maxExponent;
    uint64_t fraction = bits & ((1ULL << fractionBits) - 1);
    bool nan = exponent == maxExponent && fraction;
    bool subnormal = !exponent && fraction;
    if ((nan && !(fpscr & BIT(25))) || (subnormal && !(fpscr & BIT(24)))) {
        raiseException(BIT(7)); return;
    }
    if (subnormal) {
        if (fpscr & BIT(15)) { raiseException(0); return; }
        fpscr |= BIT(7);
        regs.u32[fd] = 0; return; // VFP11 flushes either sign to +0.
    }
    unsigned mode = zero ? 3 : (fpscr >> 22) & 3;
    int e = int(exponent) - (wide ? 1023 : 127);
    uint64_t magnitude = 0;
    bool inexact = false, tooLarge = exponent == maxExponent || e > 32;
    if (exponent && !tooLarge) {
        uint64_t significand = (1ULL << fractionBits) | fraction;
        if (e >= int(fractionBits)) magnitude = significand << (e - fractionBits);
        else {
            unsigned shift = fractionBits - e;
            uint64_t remainder = shift >= 64 ? significand : significand & ((1ULL << shift) - 1);
            magnitude = shift >= 64 ? 0 : significand >> shift;
            inexact = remainder != 0;
            bool increment = mode == 1 ? !negative && inexact : mode == 2 ? negative && inexact : false;
            if (mode == 0 && shift < 64) {
                uint64_t half = 1ULL << (shift - 1);
                increment = remainder > half || (remainder == half && (magnitude & 1));
            }
            magnitude += increment;
        }
    }
    uint64_t limit = signedOutput ? (negative ? 0x80000000ULL : 0x7FFFFFFFULL) : 0xFFFFFFFFULL;
    bool invalid = tooLarge || magnitude > limit || (!signedOutput && negative && magnitude);
    // IOE uses the VFP11 pessimistic conversion bounds, not just final invalidity.
    bool bounce = invalid;
    if (exponent && !tooLarge) {
        if (!signedOutput) bounce |= negative || (e >= 31 && mode != 3);
        else if (!negative) bounce |= e >= 30 && mode != 3;
        else bounce |= e >= 31 && (fraction || mode != 3);
    }
    if ((fpscr & BIT(8)) && bounce) { raiseException(BIT(0)); return; }
    if (invalid) {
        fpscr |= BIT(0);
        regs.u32[fd] = nan ? 0 : signedOutput ? (negative ? 0x80000000 : 0x7FFFFFFF) : negative ? 0 : 0xFFFFFFFF;
    } else {
        if (inexact) fpscr |= BIT(4);
        regs.u32[fd] = negative ? 0U - uint32_t(magnitude) : uint32_t(magnitude);
    }
}

void Vfp11Interp::ftouis(uint8_t fd, uint8_t fm, bool zero) {
    toInteger(fd, fm, false, false, zero);
}

void Vfp11Interp::ftosis(uint8_t fd, uint8_t fm, bool zero) {
    toInteger(fd, fm, false, true, zero);
}

void Vfp11Interp::fcpyd(uint8_t fd, uint8_t fm) { copySign(fd, fm, true, 0); }
void Vfp11Interp::fabsd(uint8_t fd, uint8_t fm) { copySign(fd, fm, true, 1); }
void Vfp11Interp::fnegd(uint8_t fd, uint8_t fm) { copySign(fd, fm, true, 2); }
void Vfp11Interp::fsqrtd(uint8_t fd, uint8_t fm) { squareRoot(fd, fm, true); }

void Vfp11Interp::fcmpd(uint8_t fd, uint8_t fm, bool exceptional) {
    compare(uint64_t(regs.u32[fd & ~1]) | (uint64_t(regs.u32[fd | 1]) << 32),
        uint64_t(regs.u32[fm & ~1]) | (uint64_t(regs.u32[fm | 1]) << 32), true, exceptional);
}

void Vfp11Interp::fcmpzd(uint8_t fd, uint8_t fm, bool exceptional) {
    compare(uint64_t(regs.u32[fd & ~1]) | (uint64_t(regs.u32[fd | 1]) << 32),
        0, true, exceptional);
}

void Vfp11Interp::fcvtsd(uint8_t fd, uint8_t fm) { // FCVTSD Dd,Sm
    if (!checkEnable()) return;
    uint64_t input = uint64_t(regs.u32[fm & ~1]) | (uint64_t(regs.u32[fm | 1]) << 32);
    unsigned exponent = (input >> 52) & 0x7FF;
    uint64_t fraction = input & 0xFFFFFFFFFFFFFULL;
    uint32_t sign = (input >> 32) & 0x80000000;
    bool nan = exponent == 0x7FF && fraction, subnormal = !exponent && fraction;
    if ((nan && !(fpscr & BIT(25))) || (subnormal && !(fpscr & BIT(24)))) {
        raiseException(BIT(7) | (subnormal ? BIT(3) : 0)); return;
    }
    if (nan) {
        if (!(fraction & (uint64_t(1) << 51))) {
            if (fpscr & BIT(8)) { raiseException(BIT(0)); return; }
            fpscr |= BIT(0);
        }
        regs.u32[fd] = 0x7FC00000; return;
    }
    if (subnormal) {
        if (fpscr & BIT(15)) { raiseException(0); return; }
        fpscr |= BIT(7); regs.u32[fd] = 0; return;
    }
    if (!exponent || exponent == 0x7FF) {
        regs.u32[fd] = sign | (exponent ? 0x7F800000 : 0); return;
    }
    // VFP11's pessimistic ranges precede rounding (DDI0360F Table 20-11).
    if ((fpscr & BIT(10)) && exponent >= 0x47D) { raiseException(BIT(2)); return; }
    if (exponent <= 0x380) {
        if (!(fpscr & BIT(24))) { raiseException(BIT(3)); return; }
        fpscr |= BIT(3); regs.u32[fd] = 0; return; // UFE ignored with FZ.
    }
    unsigned mode = (fpscr >> 22) & 3;
    uint64_t significand = (uint64_t(1) << 52) | fraction;
    uint32_t rounded = significand >> 29;
    uint32_t remainder = significand & 0x1FFFFFFF;
    bool increment = mode == 0 ? remainder > 0x10000000 ||
        (remainder == 0x10000000 && (rounded & 1)) :
        mode == 1 ? !sign && remainder : mode == 2 ? sign && remainder : false;
    unsigned outputExponent = exponent - 896;
    if (increment && ++rounded == 0x1000000) { rounded >>= 1; ++outputExponent; }
    if (outputExponent >= 255) {
        fpscr |= BIT(2) | BIT(4);
        bool infinity = mode == 0 || (mode == 1 && !sign) || (mode == 2 && sign);
        regs.u32[fd] = sign | (infinity ? 0x7F800000 : 0x7F7FFFFF);
    } else {
        if (remainder) fpscr |= BIT(4);
        regs.u32[fd] = sign | (outputExponent << 23) | (rounded & 0x7FFFFF);
    }
}

void Vfp11Interp::fuitod(uint8_t fd, uint8_t fm) {
    fromInteger(fd, fm, true, false);
}

void Vfp11Interp::fsitod(uint8_t fd, uint8_t fm) {
    fromInteger(fd, fm, true, true);
}

void Vfp11Interp::ftouid(uint8_t fd, uint8_t fm, bool zero) {
    toInteger(fd, fm, true, false, zero);
}

void Vfp11Interp::ftosid(uint8_t fd, uint8_t fm, bool zero) {
    toInteger(fd, fm, true, true, zero);
}
