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

// Define functions for each ARM offset variation (half type)
#define HALF_FUNCS(func) \
    int ArmInterp::func##Ofrm(uint32_t opcode) { return func##Of(opcode, -rp(opcode)); } \
    int ArmInterp::func##Ofim(uint32_t opcode) { return func##Of(opcode, -ipH(opcode)); } \
    int ArmInterp::func##Ofrp(uint32_t opcode) { return func##Of(opcode, rp(opcode)); } \
    int ArmInterp::func##Ofip(uint32_t opcode) { return func##Of(opcode, ipH(opcode)); } \
    int ArmInterp::func##Prrm(uint32_t opcode) { return func##Pr(opcode, -rp(opcode)); } \
    int ArmInterp::func##Prim(uint32_t opcode) { return func##Pr(opcode, -ipH(opcode)); } \
    int ArmInterp::func##Prrp(uint32_t opcode) { return func##Pr(opcode, rp(opcode)); } \
    int ArmInterp::func##Prip(uint32_t opcode) { return func##Pr(opcode, ipH(opcode)); } \
    int ArmInterp::func##Ptrm(uint32_t opcode) { return func##Pt(opcode, -rp(opcode)); } \
    int ArmInterp::func##Ptim(uint32_t opcode) { return func##Pt(opcode, -ipH(opcode)); } \
    int ArmInterp::func##Ptrp(uint32_t opcode) { return func##Pt(opcode, rp(opcode)); } \
    int ArmInterp::func##Ptip(uint32_t opcode) { return func##Pt(opcode, ipH(opcode)); }

// Define functions for each ARM offset variation (full type)
#define FULL_FUNCS(func) \
    int ArmInterp::func##Ofim(uint32_t opcode) { return func##Of(opcode, -ip(opcode)); } \
    int ArmInterp::func##Ofip(uint32_t opcode) { return func##Of(opcode, ip(opcode)); } \
    int ArmInterp::func##Ofrmll(uint32_t opcode) { return func##Of(opcode, -rpll(opcode)); } \
    int ArmInterp::func##Ofrmlr(uint32_t opcode) { return func##Of(opcode, -rplr(opcode)); } \
    int ArmInterp::func##Ofrmar(uint32_t opcode) { return func##Of(opcode, -rpar(opcode)); } \
    int ArmInterp::func##Ofrmrr(uint32_t opcode) { return func##Of(opcode, -rprr(opcode)); } \
    int ArmInterp::func##Ofrpll(uint32_t opcode) { return func##Of(opcode, rpll(opcode)); } \
    int ArmInterp::func##Ofrplr(uint32_t opcode) { return func##Of(opcode, rplr(opcode)); } \
    int ArmInterp::func##Ofrpar(uint32_t opcode) { return func##Of(opcode, rpar(opcode)); } \
    int ArmInterp::func##Ofrprr(uint32_t opcode) { return func##Of(opcode, rprr(opcode)); } \
    int ArmInterp::func##Prim(uint32_t opcode) { return func##Pr(opcode, -ip(opcode)); } \
    int ArmInterp::func##Prip(uint32_t opcode) { return func##Pr(opcode, ip(opcode)); } \
    int ArmInterp::func##Prrmll(uint32_t opcode) { return func##Pr(opcode, -rpll(opcode)); } \
    int ArmInterp::func##Prrmlr(uint32_t opcode) { return func##Pr(opcode, -rplr(opcode)); } \
    int ArmInterp::func##Prrmar(uint32_t opcode) { return func##Pr(opcode, -rpar(opcode)); } \
    int ArmInterp::func##Prrmrr(uint32_t opcode) { return func##Pr(opcode, -rprr(opcode)); } \
    int ArmInterp::func##Prrpll(uint32_t opcode) { return func##Pr(opcode, rpll(opcode)); } \
    int ArmInterp::func##Prrplr(uint32_t opcode) { return func##Pr(opcode, rplr(opcode)); } \
    int ArmInterp::func##Prrpar(uint32_t opcode) { return func##Pr(opcode, rpar(opcode)); } \
    int ArmInterp::func##Prrprr(uint32_t opcode) { return func##Pr(opcode, rprr(opcode)); } \
    int ArmInterp::func##Ptim(uint32_t opcode) { return func##Pt(opcode, -ip(opcode)); } \
    int ArmInterp::func##Ptip(uint32_t opcode) { return func##Pt(opcode, ip(opcode)); } \
    int ArmInterp::func##Ptrmll(uint32_t opcode) { return func##Pt(opcode, -rpll(opcode)); } \
    int ArmInterp::func##Ptrmlr(uint32_t opcode) { return func##Pt(opcode, -rplr(opcode)); } \
    int ArmInterp::func##Ptrmar(uint32_t opcode) { return func##Pt(opcode, -rpar(opcode)); } \
    int ArmInterp::func##Ptrmrr(uint32_t opcode) { return func##Pt(opcode, -rprr(opcode)); } \
    int ArmInterp::func##Ptrpll(uint32_t opcode) { return func##Pt(opcode, rpll(opcode)); } \
    int ArmInterp::func##Ptrplr(uint32_t opcode) { return func##Pt(opcode, rplr(opcode)); } \
    int ArmInterp::func##Ptrpar(uint32_t opcode) { return func##Pt(opcode, rpar(opcode)); } \
    int ArmInterp::func##Ptrprr(uint32_t opcode) { return func##Pt(opcode, rprr(opcode)); }

// Create functions for instructions that have offset variations (half type)
HALF_FUNCS(ldrsb)
HALF_FUNCS(ldrsh)
HALF_FUNCS(ldrh)
HALF_FUNCS(strh)
HALF_FUNCS(ldrd)
HALF_FUNCS(strd)

// Create functions for instructions that have offset variations (full type)
FULL_FUNCS(ldrb)
FULL_FUNCS(strb)
FULL_FUNCS(ldr)
FULL_FUNCS(str)

FORCE_INLINE uint32_t ArmInterp::ip(uint32_t opcode) { // #i (B/_)
    // Immediate offset for byte and word transfers
    return opcode & 0xFFF;
}

FORCE_INLINE uint32_t ArmInterp::ipH(uint32_t opcode) { // #i (SB/SH/H/D)
    // Immediate offset for signed, half-word, and double word transfers
    return ((opcode >> 4) & 0xF0) | (opcode & 0xF);
}

FORCE_INLINE uint32_t ArmInterp::rp(uint32_t opcode) { // Rm
    // Register offset for signed and half-word transfers
    return *registers[opcode & 0xF];
}

FORCE_INLINE uint32_t ArmInterp::rpll(uint32_t opcode) { // Rm,LSL #i
    // Logical shift left by immediate
    uint32_t value = *registers[opcode & 0xF];
    uint8_t shift = (opcode >> 7) & 0x1F;
    return value << shift;
}

FORCE_INLINE uint32_t ArmInterp::rplr(uint32_t opcode) { // Rm,LSR #i
    // Logical shift right by immediate
    // A shift of 0 translates to a shift of 32
    uint32_t value = *registers[opcode & 0xF];
    uint8_t shift = (opcode >> 7) & 0x1F;
    return shift ? (value >> shift) : 0;
}

FORCE_INLINE uint32_t ArmInterp::rpar(uint32_t opcode) { // Rm,ASR #i
    // Arithmetic shift right by immediate
    // A shift of 0 translates to a shift of 32
    int32_t value = *registers[opcode & 0xF];
    uint8_t shift = (opcode >> 7) & 0x1F;
    return value >> (shift ? shift : 31);
}

FORCE_INLINE uint32_t ArmInterp::rprr(uint32_t opcode) { // Rm,ROR #i
    // Rotate right by immediate
    // A shift of 0 translates to a1 rotate with carry of 1
    uint32_t value = *registers[opcode & 0xF];
    uint8_t shift = (opcode >> 7) & 0x1F;
    return shift ? (ROR32(value, shift)) : (((cpsr & BIT(29)) << 2) | (value >> 1));
}

FORCE_INLINE int ArmInterp::ldrsbOf(uint32_t opcode, uint32_t op2) { // LDRSB Rd,[Rn,op2]
    // Signed byte load, pre-adjust without writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    *op0 = (int8_t)core.cp15.read<uint8_t>(id, op1 + op2);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrshOf(uint32_t opcode, uint32_t op2) { // LDRSH Rd,[Rn,op2]
    // Signed half-word load, pre-adjust without writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    *op0 = (int16_t)core.cp15.read<uint16_t>(id, op1 += op2);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrbOf(uint32_t opcode, uint32_t op2) { // LDRB Rd,[Rn,op2]
    // Byte load, pre-adjust without writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    *op0 = core.cp15.read<uint8_t>(id, op1 + op2);

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strbOf(uint32_t opcode, uint32_t op2) { // STRB Rd,[Rn,op2]
    // Byte store, pre-adjust without writeback
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint8_t>(id, op1 + op2, op0);
    return 1;
}

FORCE_INLINE int ArmInterp::ldrhOf(uint32_t opcode, uint32_t op2) { // LDRH Rd,[Rn,op2]
    // Half-word load, pre-adjust without writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    *op0 = core.cp15.read<uint16_t>(id, op1 += op2);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strhOf(uint32_t opcode, uint32_t op2) { // STRH Rd,[Rn,op2]
    // Half-word store, pre-adjust without writeback
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint16_t>(id, op1 + op2, op0);
    return 1;
}

FORCE_INLINE int ArmInterp::ldrOf(uint32_t opcode, uint32_t op2) { // LDR Rd,[Rn,op2]
    // Word load, pre-adjust without writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    *op0 = core.cp15.read<uint32_t>(id, op1 += op2);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op1 & 0x3)) {
        uint8_t shift = (op1 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    if (core.cp15.loadInterworking(id)) cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strOf(uint32_t opcode, uint32_t op2) { // STR Rd,[Rn,op2]
    // Word store, pre-adjust without writeback
    // ARM9 stores PC+12; MPCore stores PC+8.
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + ((id == ARM9 && (opcode & 0xF000) == 0xF000) << 2);
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint32_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::loadDouble(uint32_t opcode, uint32_t address, bool writeback, uint32_t newBase) {
    unsigned rd = (opcode >> 12) & 15;
    uint32_t *baseRegister = registers[(opcode >> 16) & 15];
    core.cp15.checkDoubleAlignment(id, address, false);
    uint32_t low = core.cp15.read<uint32_t>(id, address);
    // The memory address stays fixed even when Rn aliases a loaded register.
    // ARM9 writes back between the words; on MPCore the loaded values win.
    if (writeback && id != ARM9) *baseRegister = newBase;
    *registers[rd] = low;
    if (writeback && id == ARM9) *baseRegister = newBase;
    uint32_t high = core.cp15.read<uint32_t>(id, address + 4);
    if (rd != 14) *registers[rd + 1] = high;
    else if (id == ARM9) {
        *registers[15] = high;
        cpsr |= (high & 1) << 5;
        flushPipeline();
        return 6;
    }
    // MPCore reads both words but ignores the PC destination in the r14 pair.
    return 2;
}

int ArmInterp::storeDouble(uint32_t opcode, uint32_t address, bool writeback, uint32_t newBase) {
    unsigned rd = (opcode >> 12) & 15;
    uint32_t *baseRegister = registers[(opcode >> 16) & 15];
    // Register pointers select banks independently; banked LR is not adjacent
    // to R15 in host storage. Snapshot both operands before any writeback.
    uint32_t low = *registers[rd], high = *registers[rd + 1];
    if (rd == 14 && id == ARM9) high += 4; // ARM9 stores instruction + 12.
    core.cp15.checkDoubleAlignment(id, address, true);
    core.cp15.write<uint32_t>(id, address, low);
    core.cp15.write<uint32_t>(id, address + 4, high);
    if (writeback) *baseRegister = newBase;
    return 2;
}

FORCE_INLINE int ArmInterp::ldrdOf(uint32_t opcode, uint32_t op2) { // LDRD Rd,[Rn,op2]
    uint32_t base = *registers[(opcode >> 16) & 15];
    return loadDouble(opcode, base + op2, false, 0);
}

FORCE_INLINE int ArmInterp::strdOf(uint32_t opcode, uint32_t op2) { // STRD Rd,[Rn,op2]
    uint32_t base = *registers[(opcode >> 16) & 15];
    return storeDouble(opcode, base + op2, false, 0);
}

FORCE_INLINE int ArmInterp::ldrsbPr(uint32_t opcode, uint32_t op2) { // LDRSB Rd,[Rn,op2]!
    // Signed byte load, pre-adjust with writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    *op0 = (int8_t)core.cp15.read<uint8_t>(id, *op1 += op2);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrshPr(uint32_t opcode, uint32_t op2) { // LDRSH Rd,[Rn,op2]!
    // Signed half-word load, pre-adjust with writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = *op1 += op2;
    *op0 = (int16_t)core.cp15.read<uint16_t>(id, address);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrbPr(uint32_t opcode, uint32_t op2) { // LDRB Rd,[Rn,op2]!
    // Byte load, pre-adjust with writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    *op0 = core.cp15.read<uint8_t>(id, *op1 += op2);

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    if (core.cp15.loadInterworking(id)) cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strbPr(uint32_t opcode, uint32_t op2) { // STRB Rd,[Rn,op2]!
    // Byte store, pre-adjust with writeback
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint8_t>(id, *op1 += op2, op0);
    return 1;
}

FORCE_INLINE int ArmInterp::ldrhPr(uint32_t opcode, uint32_t op2) { // LDRH Rd,[Rn,op2]!
    // Half-word load, pre-adjust with writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = *op1 += op2;
    *op0 = core.cp15.read<uint16_t>(id, address);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strhPr(uint32_t opcode, uint32_t op2) { // STRH Rd,[Rn,op2]!
    // Half-word store, pre-adjust with writeback
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint16_t>(id, *op1 += op2, op0);
    return 1;
}

FORCE_INLINE int ArmInterp::ldrPr(uint32_t opcode, uint32_t op2) { // LDR Rd,[Rn,op2]!
    // Word load, pre-adjust with writeback
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = *op1 += op2;
    *op0 = core.cp15.read<uint32_t>(id, address);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (address & 0x3)) {
        uint8_t shift = (address & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    if (core.cp15.loadInterworking(id)) cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strPr(uint32_t opcode, uint32_t op2) { // STR Rd,[Rn,op2]!
    // Word store, pre-adjust with writeback
    // ARM9 stores PC+12; MPCore stores PC+8.
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + ((id == ARM9 && (opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint32_t>(id, *op1 += op2, op0);
    return 1;
}

FORCE_INLINE int ArmInterp::ldrdPr(uint32_t opcode, uint32_t op2) { // LDRD Rd,[Rn,op2]!
    uint32_t base = *registers[(opcode >> 16) & 15];
    return loadDouble(opcode, base + op2, true, base + op2);
}

FORCE_INLINE int ArmInterp::strdPr(uint32_t opcode, uint32_t op2) { // STRD Rd,[Rn,op2]!
    uint32_t base = *registers[(opcode >> 16) & 15];
    return storeDouble(opcode, base + op2, true, base + op2);
}

FORCE_INLINE int ArmInterp::ldrsbPt(uint32_t opcode, uint32_t op2) { // LDRSB Rd,[Rn],op2
    // Signed byte load, post-adjust
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = (*op1 += op2) - op2;
    *op0 = (int8_t)core.cp15.read<uint8_t>(id, address);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrshPt(uint32_t opcode, uint32_t op2) { // LDRSH Rd,[Rn],op2
    // Signed half-word load, post-adjust
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = (*op1 += op2) - op2;
    *op0 = (int16_t)core.cp15.read<uint16_t>(id, address);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::ldrbPt(uint32_t opcode, uint32_t op2) { // LDRB Rd,[Rn],op2
    // P=0,W=1 selects the T variant: only the data access uses User permissions.
    // Byte load, post-adjust
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = (*op1 += op2) - op2;
    *op0 = core.cp15.read<uint8_t>(id, address, opcode & BIT(21));

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    if (core.cp15.loadInterworking(id)) cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strbPt(uint32_t opcode, uint32_t op2) { // STRB Rd,[Rn],op2
    // P=0,W=1 selects the T variant: only the data access uses User permissions.
    // Byte store, post-adjust
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint8_t>(id, *op1, op0, opcode & BIT(21));
    *op1 += op2;
    return 1;
}

FORCE_INLINE int ArmInterp::ldrhPt(uint32_t opcode, uint32_t op2) { // LDRH Rd,[Rn],op2
    // Half-word load, post-adjust
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = (*op1 += op2) - op2;
    *op0 = core.cp15.read<uint16_t>(id, address);

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strhPt(uint32_t opcode, uint32_t op2) { // STRH Rd,[Rn],op2
    // Half-word store, post-adjust
    // When used as Rd, the program counter is read with +4
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + (((opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint16_t>(id, *op1, op0);
    *op1 += op2;
    return 1;
}

FORCE_INLINE int ArmInterp::ldrPt(uint32_t opcode, uint32_t op2) { // LDR Rd,[Rn],op2
    // P=0,W=1 selects the T variant: only the data access uses User permissions.
    // Word load, post-adjust
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    uint32_t address = (*op1 += op2) - op2;
    *op0 = core.cp15.read<uint32_t>(id, address, opcode & BIT(21));

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (address & 0x3)) {
        uint8_t shift = (address & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    if (core.cp15.loadInterworking(id)) cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

FORCE_INLINE int ArmInterp::strPt(uint32_t opcode, uint32_t op2) { // STR Rd,[Rn],op2
    // P=0,W=1 selects the T variant: only the data access uses User permissions.
    // Word store, post-adjust
    // ARM9 stores PC+12; MPCore stores PC+8.
    uint32_t op0 = *registers[(opcode >> 12) & 0xF] + ((id == ARM9 && (opcode & 0xF000) == 0xF000) << 2);
    uint32_t *op1 = registers[(opcode >> 16) & 0xF];
    core.cp15.write<uint32_t>(id, *op1, op0, opcode & BIT(21));
    *op1 += op2;
    return 1;
}

FORCE_INLINE int ArmInterp::ldrdPt(uint32_t opcode, uint32_t op2) { // LDRD Rd,[Rn],op2
    uint32_t base = *registers[(opcode >> 16) & 15];
    return loadDouble(opcode, base, true, base + op2);
}

FORCE_INLINE int ArmInterp::strdPt(uint32_t opcode, uint32_t op2) { // STRD Rd,[Rn],op2
    uint32_t base = *registers[(opcode >> 16) & 15];
    return storeDouble(opcode, base, true, base + op2);
}

int ArmInterp::ldmda(uint32_t opcode) { // LDMDA Rn, <Rlist>
    // Block load, post-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, op0 += 4);
    }

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmda(uint32_t opcode) { // STMDA Rn, <Rlist>
    // Block store, post-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0 += 4, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    return m + (m < 2);
}

int ArmInterp::ldmia(uint32_t opcode) { // LDMIA Rn, <Rlist>
    // Block load, post-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, op0);
        op0 += 4;
    }

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmia(uint32_t opcode) { // STMIA Rn, <Rlist>
    // Block store, post-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        op0 += 4;
    }
    return m + (m < 2);
}

int ArmInterp::ldmdb(uint32_t opcode) { // LDMDB Rn, <Rlist>
    // Block load, pre-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, op0);
        op0 += 4;
    }

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdb(uint32_t opcode) { // STMDB Rn, <Rlist>
    // Block store, pre-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        op0 += 4;
    }
    return m + (m < 2);
}

int ArmInterp::ldmib(uint32_t opcode) { // LDMIB Rn, <Rlist>
    // Block load, pre-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, op0 += 4);
    }

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmib(uint32_t opcode) { // STMIB Rn, <Rlist>
    // Block store, pre-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0 += 4, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    return m + (m < 2);
}

int ArmInterp::ldmdaW(uint32_t opcode) { // LDMDA Rn!, <Rlist>
    // Block load, post-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] -= (m << 2));
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, address += 4);
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address - (m << 2);

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdaW(uint32_t opcode) { // STMDA Rn!, <Rlist>
    // Block store, post-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address += 4, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    *registers[op0] = address - (m << 2);
    return m + (m < 2);
}

int ArmInterp::ldmiaW(uint32_t opcode) { // LDMIA Rn!, <Rlist>
    // Block load, post-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] += (m << 2)) - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, address);
        address += 4;
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address;

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmiaW(uint32_t opcode) { // STMIA Rn!, <Rlist>
    // Block store, post-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        address += 4;
    }
    *registers[op0] = address;
    return m + (m < 2);
}

int ArmInterp::ldmdbW(uint32_t opcode) { // LDMDB Rn!, <Rlist>
    // Block load, pre-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] -= (m << 2));
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, address);
        address += 4;
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address - (m << 2);

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdbW(uint32_t opcode) { // STMDB Rn!, <Rlist>
    // Block store, pre-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        address += 4;
    }
    *registers[op0] = address - (m << 2);
    return m + (m < 2);
}

int ArmInterp::ldmibW(uint32_t opcode) { // LDMIB Rn!, <Rlist>
    // Block load, pre-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] += (m << 2)) - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, address += 4);
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address;

    // Handle pipelining and THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    if (core.cp15.loadInterworking(id)) cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmibW(uint32_t opcode) { // STMIB Rn!, <Rlist>
    // Block store, pre-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address += 4, *registers[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    *registers[op0] = address;
    return m + (m < 2);
}

int ArmInterp::ldmdaU(uint32_t opcode) { // LDMDA Rn, <Rlist>^
    // User block load, post-decrement without writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, op0 += 4);
    }

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdaU(uint32_t opcode) { // STMDA Rn, <Rlist>^
    // User block store, post-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0 += 4, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    return m + (m < 2);
}

int ArmInterp::ldmiaU(uint32_t opcode) { // LDMIA Rn, <Rlist>^
    // User block load, post-increment without writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, op0);
        op0 += 4;
    }

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmiaU(uint32_t opcode) { // STMIA Rn, <Rlist>^
    // User block store, post-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        op0 += 4;
    }
    return m + (m < 2);
}

int ArmInterp::ldmdbU(uint32_t opcode) { // LDMDB Rn, <Rlist>^
    // User block load, pre-decrement without writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, op0);
        op0 += 4;
    }

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdbU(uint32_t opcode) { // STMDB Rn, <Rlist>^
    // User block store, pre-decrement without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        op0 += 4;
    }
    return m + (m < 2);
}

int ArmInterp::ldmibU(uint32_t opcode) { // LDMIB Rn, <Rlist>^
    // User block load, pre-increment without writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, op0 += 4);
    }

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmibU(uint32_t opcode) { // STMIB Rn, <Rlist>^
    // User block store, pre-increment without writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint32_t op0 = *registers[(opcode >> 16) & 0xF];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, op0 += 4, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    return m + (m < 2);
}

int ArmInterp::ldmdaUW(uint32_t opcode) { // LDMDA Rn!, <Rlist>^
    // User block load, post-decrement with writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] -= (m << 2));
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, address += 4);
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address - (m << 2);

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdaUW(uint32_t opcode) { // STMDA Rn!, <Rlist>^
    // User block store, post-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address += 4, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    *registers[op0] = address - (m << 2);
    return m + (m < 2);
}

int ArmInterp::ldmiaUW(uint32_t opcode) { // LDMIA Rn!, <Rlist>^
    // User block load, post-increment with writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] += (m << 2)) - (m << 2);
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, address);
        address += 4;
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address;

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmiaUW(uint32_t opcode) { // STMIA Rn!, <Rlist>^
    // User block store, post-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        address += 4;
    }
    *registers[op0] = address;
    return m + (m < 2);
}

int ArmInterp::ldmdbUW(uint32_t opcode) { // LDMDB Rn!, <Rlist>^
    // User block load, pre-decrement with writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] -= (m << 2));
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, address);
        address += 4;
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address - (m << 2);

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmdbUW(uint32_t opcode) { // STMDB Rn!, <Rlist>^
    // User block store, pre-decrement with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0] - (m << 2);
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
        address += 4;
    }
    *registers[op0] = address - (m << 2);
    return m + (m < 2);
}

int ArmInterp::ldmibUW(uint32_t opcode) { // LDMIB Rn!, <Rlist>^
    // User block load, pre-increment with writeback; normal registers if branching
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = (*registers[op0] += (m << 2)) - (m << 2);
    uint32_t **regs = &registers[(~opcode & BIT(15)) >> 11];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        *regs[i] = core.cp15.read<uint32_t>(id, address += 4);
    }

    // Load the writeback value if it's not last or is the only listed register
    if ((opcode & 0xFFFF & ~(BIT(op0 + 1) - 1)) || (opcode & 0xFFFF) == BIT(op0))
        *registers[op0] = address;

    // Handle pipelining and mode/THUMB switching
    if (~opcode & BIT(15)) return m + (m < 2);
    restoreSpsr();
    cpsr |= (*registers[15] & 0x1) << 5;
    flushPipeline();
    return m + 4;
}

int ArmInterp::stmibUW(uint32_t opcode) { // STMIB Rn!, <Rlist>^
    // User block store, pre-increment with writeback
    uint8_t m = bitCount[opcode & 0xFF] + bitCount[(opcode >> 8) & 0xFF];
    uint8_t op0 = (opcode >> 16) & 0xF;
    uint32_t address = *registers[op0];
    for (int i = 0; i < 16; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address += 4, registersUsr[i] + ((id == ARM9 && i == 15) ? 4 : 0));
    }
    *registers[op0] = address;
    return m + (m < 2);
}

int ArmInterp::msrRc(uint32_t opcode) { // MSR CPSR,Rm
    // UserMask (DDI0100I A4.1.39): User writes cannot change T, A/I/F or mode.
    if ((cpsr & 0x1F) == 0x10) {
        uint32_t mask = 0;
        for (unsigned i = 0; i < 4; ++i)
            if (opcode & BIT(16 + i)) mask |= 0xFFu << (i * 8);
        mask &= id == ARM9 ? 0xF8000000 : 0xF80F0200;
        cpsr = (cpsr & ~mask) | (*registers[opcode & 0xF] & mask);
        return 1;
    }
    // Write the first 8 bits of the status flags, only changing the CPU mode when not in user mode
    uint32_t op1 = *registers[opcode & 0xF];
    if (opcode & BIT(16)) {
        uint8_t mask = ((cpsr & 0x1F) == 0x10) ? 0xE0 : 0xFF;
        setCpsr((cpsr & ~mask) | (op1 & mask));
    }

    // Write the remaining 8-bit blocks of the status flags
    for (int i = 1; i < 4; i++) {
        if (opcode & BIT(16 + i))
            cpsr = (cpsr & ~(0xFF << (i << 3))) | (op1 & (0xFF << (i << 3)));
    }
    return 1;
}

int ArmInterp::msrRs(uint32_t opcode) { // MSR SPSR,Rm
    // Write the saved status flags in 8-bit blocks
    if (!spsr) return 1;
    uint32_t op1 = *registers[opcode & 0xF];
    for (int i = 0; i < 4; i++) {
        if (opcode & BIT(16 + i))
            *spsr = (*spsr & ~(0xFF << (i << 3))) | (op1 & (0xFF << (i << 3)));
    }
    return 1;
}

int ArmInterp::msrIc(uint32_t opcode) { // MSR CPSR,#i
    // Redirect ARM11 hint opcodes
    if (id != ARM9 && !(opcode & 0xF0000)) {
        switch (opcode & 0xFF) {
            case 0x00: return 1; // NOP
            case 0x01: return 1; // YIELD (stub)
            case 0x02: return wfe(opcode); // WFE
            case 0x03: return wfi(opcode); // WFI
            case 0x04: return sev(opcode); // SEV
            default: return 1; // Unallocated ARM hints execute as NOP on ARMv6K.
        }
    }

    // Rotate the immediate value
    uint32_t value = opcode & 0xFF;
    uint8_t shift = (opcode >> 7) & 0x1E;
    uint32_t op1 = ROR32(value, shift);

    if ((cpsr & 0x1F) == 0x10) {
        uint32_t mask = 0;
        for (unsigned i = 0; i < 4; ++i)
            if (opcode & BIT(16 + i)) mask |= 0xFFu << (i * 8);
        mask &= id == ARM9 ? 0xF8000000 : 0xF80F0200;
        cpsr = (cpsr & ~mask) | (op1 & mask);
        return 1;
    }

    // Write the first 8 bits of the status flags, only changing the CPU mode when not in user mode
    if (opcode & BIT(16)) {
        uint8_t mask = ((cpsr & 0x1F) == 0x10) ? 0xE0 : 0xFF;
        setCpsr((cpsr & ~mask) | (op1 & mask));
    }

    // Write the remaining 8-bit blocks of the status flags
    for (int i = 1; i < 4; i++) {
        if (opcode & BIT(16 + i))
            cpsr = (cpsr & ~(0xFF << (i << 3))) | (op1 & (0xFF << (i << 3)));
    }
    return 1;
}

int ArmInterp::msrIs(uint32_t opcode) { // MSR SPSR,#i
    // Rotate the immediate value
    if (!spsr) return 1;
    uint32_t value = opcode & 0xFF;
    uint8_t shift = (opcode >> 7) & 0x1E;
    uint32_t op1 = ROR32(value, shift);

    // Write the saved status flags in 8-bit blocks
    for (int i = 0; i < 4; i++) {
        if (opcode & BIT(16 + i))
            *spsr = (*spsr & ~(0xFF << (i << 3))) | (op1 & (0xFF << (i << 3)));
    }
    return 1;
}

int ArmInterp::mrsRc(uint32_t opcode) { // MRS Rd,CPSR
    // Copy the status flags to a register
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    *op0 = cpsr;
    return 2;
}

int ArmInterp::mrsRs(uint32_t opcode) { // MRS Rd,SPSR
    // Copy the saved status flags to a register
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    if (spsr) *op0 = *spsr;
    return 2;
}

int ArmInterp::mrc(uint32_t opcode) { // MRC Pn,<cpopc>,Rd,Cn,Cm,<cp>
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 21) & 0x7;
    uint32_t *rd = registers[(opcode >> 12) & 0xF];
    uint8_t cn = (opcode >> 16) & 0xF;
    uint8_t cm = (opcode & 0xF);
    uint8_t cp = (opcode >> 5) & 0x7;

    // Read a single value from a coprocessor if it exists
    switch (pn) {
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].readSingleS(cpopc, rd, cn, cm, cp) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].readSingleD(cpopc, rd, cn, cm, cp) ? 1 : undefinedInstruction();

    case 14: { // CP14, after the permission/decode check in runOpcode.
        uint32_t value;
        if (!cpopc && !cn && !cp && (cm == 0 || cm == 1 || cm == 5))
            value = cm == 0 ? 0x15110005 : cm == 1 ? debugStatus : 0;
        else if (!cpopc && !cn && !cp && cm == 7) value = debugVectorCatch;
        else if (!cpopc && !cn && cp == 4 && cm < 6) value = debugBreakpointValue[cm];
        else if (!cpopc && !cn && cp == 5 && cm < 6) value = debugBreakpointControl[cm];
        else if (!cpopc && !cn && cp == 6 && cm < 2) value = debugWatchpointValue[cm];
        else if (!cpopc && !cn && cp == 7 && cm < 2) value = debugWatchpointControl[cm];
        else if (cpopc == 1 && !cn) value = 0; // Measured privileged trace read bank.
        else if (cpopc == 7 && !cm && !cp && cn < 4)
            value = cn == 0 ? 0x74100064 : cn == 1 ? jazelleOs : cn == 2 ? jazelleMain : jazelleConfig;
        else break;
        if (((opcode >> 12) & 15) == 15)
            cpsr = (cpsr & 0x0FFFFFFF) | (value & 0xF0000000);
        else *rd = value;
        return 1;
    }

    case 15: { // CP15
        if (id != ARM9) {
            // Complete ARM11 MRC decode census. c15 is decoded for every
            // opcode1; other banks require opcode1=0 and the listed fields.
            bool decoded = cn == 15;
            if (!cpopc) switch (cn) {
                case 0: decoded = cm <= 2; break;
                case 1: case 2: case 3: decoded = cm == 0; break;
                case 5: case 6: decoded = cm == 0 && cp <= 1; break;
                case 7: decoded = cm == 4; break;
                case 9: decoded = cm == 0 && cp == 0; break;
                case 10: decoded = cm == 0 || cm == 2; break;
                case 13: decoded = cm == 0 && cp <= 4; break;
            }
            if (!decoded) return undefinedInstruction();
        }
        if (id != ARM9 && (cpsr & 31) == 0x10 &&
            !(cpopc == 0 && cn == 13 && cm == 0 && (cp == 2 || cp == 3)))
            return undefinedInstruction();
        uint32_t value = core.cp15.readReg(id, cn, cm, cp, cpopc);
        if (((opcode >> 12) & 15) == 15)
            cpsr = (cpsr & 0x0FFFFFFF) | (value & 0xF0000000);
        else *rd = value;
        return 1;
    }
    }

    // Catch single reads from invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Single read from invalid ARM9 coprocessor: CP%d\n", pn);
    else
        LOG_CRIT("Single read from invalid ARM11 core %d coprocessor: CP%d\n", id, pn);
    return unhandledInstruction();
}

int ArmInterp::mcr(uint32_t opcode) { // MCR Pn,<cpopc>,Rd,Cn,Cm,<cp>
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 21) & 0x7;
    uint32_t rd = *registers[(opcode >> 12) & 0xF];
    uint8_t cn = (opcode >> 16) & 0xF;
    uint8_t cm = (opcode & 0xF);
    uint8_t cp = (opcode >> 5) & 0x7;

    // Write a single value to a coprocessor if it exists
    switch (pn) {
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].writeSingleS(cpopc, rd, cn, cm, cp) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].writeSingleD(cpopc, rd, cn, cm, cp) ? 1 : undefinedInstruction();

    case 14:
        if (!cpopc && !cn && !cp) {
            if (cm == 1) {
                constexpr uint32_t writable = BIT(15) | BIT(12) | 0x3C;
                debugStatus = (debugStatus & ~writable) | (rd & writable);
                return 1;
            }
            if (cm == 5) { writeDebugData(rd); return 1; }
            if (cm == 7) { debugVectorCatch = rd & 0xDF; return 1; }
        }
        // DDI0360F 12.3.5-12.3.9. The decode/privilege gate requires
        // Monitor mode before these register accesses reach execution.
        // Comparator-triggered debug exceptions remain unimplemented.
        if (!cpopc && !cn) {
            if (cp == 4 && cm < 6) {
                debugBreakpointValue[cm] = rd & (cm < 4 ? ~3U : ~0U); return 1;
            }
            if (cp == 5 && cm < 6) {
                debugBreakpointControl[cm] = rd & (cm < 4 ? 0x001F01E7U : 0x003F01E7U); return 1;
            }
            if (cp == 6 && cm < 2) { debugWatchpointValue[cm] = rd & ~3U; return 1; }
            if (cp == 7 && cm < 2) { debugWatchpointControl[cm] = rd & 0x001F01FF; return 1; }
        }
        if (cpopc == 7 && !cm && !cp && cn < 4) {
            if (cn == 1) jazelleOs = rd & 3;
            else if (cn == 2) jazelleMain = (jazelleMain & ~1U) | (rd & 1);
            else if (cn == 3) jazelleConfig = rd;
            return 1; // JIDR writes are ignored, including from User mode.
        }
        break;

    case 15: // CP15
        // Ordinary MPCore register banks require opcode1=0. c15 contains
        // implementation-specific operations with other opcode1 values.
        if (id != ARM9 && cpopc && cn != 15) return undefinedInstruction();
        if (id != ARM9 && cn == 7) {
            // ARM11 MPCore c7 decode, including undocumented encodings that
            // complete in the hardware CACHE_OPS census. Reserved encodings
            // are architectural undefined instructions even in skip mode.
            static const uint8_t accepted[16] = {
                0x10, 0, 0, 0, 0, 0xD7, 0x07, 0xFF,
                0xFF, 0, 0x37, 0xFF, 0, 0, 0x07, 0xFF
            };
            if (!(accepted[cm] & BIT(cp))) return undefinedInstruction();
        }
        if (id != ARM9 && (cpsr & 31) == 0x10) {
            bool thread = cpopc == 0 && cn == 13 && cm == 0 && cp == 2;
            bool barrier = cpopc == 0 && cn == 7 &&
                ((cm == 5 && cp == 4) || (cm == 10 && (cp == 4 || cp == 5)));
            if (!thread && !barrier) return undefinedInstruction();
        }
        core.cp15.writeReg(id, cn, cm, cp, rd, cpopc);
        return 1;
    }

    // Catch single writes to invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Single write to invalid ARM9 coprocessor: CP%d\n", pn);
    else
        LOG_CRIT("Single write to invalid ARM11 core %d coprocessor: CP%d\n", id, pn);
    return unhandledInstruction();
}

int ArmInterp::mrrc(uint32_t opcode) { // MRRC Pn,<cpopc>,Rd,Rn,Cm
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 4) & 0xF;
    uint32_t *rd = registers[(opcode >> 12) & 0xF];
    uint32_t *rn = registers[(opcode >> 16) & 0xF];
    uint8_t cm = (opcode & 0xF);

    // Read a double value from a coprocessor if it exists
    switch (pn) {
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].readDoubleS(cpopc, rd, rn, cm) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].readDoubleD(cpopc, rd, rn, cm) ? 1 : undefinedInstruction();
    }

    // Catch double reads from unhandled/invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Double read from %s ARM9 coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", pn);
    else
        LOG_CRIT("Double read from %s ARM11 core %d coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", id, pn);
    return unhandledInstruction();
}

int ArmInterp::mcrr(uint32_t opcode) { // MCRR Pn,<cpopc>,Rd,Rn,Cm
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 4) & 0xF;
    uint32_t rd = *registers[(opcode >> 12) & 0xF];
    uint32_t rn = *registers[(opcode >> 16) & 0xF];
    uint8_t cm = (opcode & 0xF);

    // Write a double value to a coprocessor if it exists
    switch (pn) {
    case 15: return undefinedInstruction(); // No CP15 block-cache operations on either core.
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].writeDoubleS(cpopc, rd, rn, cm) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].writeDoubleD(cpopc, rd, rn, cm) ? 1 : undefinedInstruction();
    }

    // Catch double writes to unhandled/invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Double write to %s ARM9 coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", pn);
    else
        LOG_CRIT("Double write to %s ARM11 core %d coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", id, pn);
    return unhandledInstruction();
}

void ArmInterp::writeDebugData(uint32_t value) {
    debugWriteData = value;
    debugStatus |= BIT(29); // A full wDTR is overwritten; it does not stall.
    core.interrupts.setInputLevel(33 + 2 * id, false);
}

int ArmInterp::dtrTransfer(uint32_t opcode, bool load) {
    uint32_t *base = registers[(opcode >> 16) & 15];
    uint32_t offset = (opcode & 255) * 4;
    uint32_t updated = *base + ((opcode & BIT(23)) ? offset : 0U - offset);
    uint32_t address = (opcode & BIT(24)) ? updated : *base;
    // The hardware transfers one word even with N=1. Check before touching
    // memory or wDTR, and commit writeback only after a successful transfer.
    core.cp15.checkNaturalAlignment(id, address, 4, !load);
    if (load) writeDebugData(core.cp15.read<uint32_t>(id, address));
    else core.cp15.write<uint32_t>(id, address, 0); // No debugger has filled rDTR.
    if (opcode & BIT(21)) {
        *base = updated;
        if (((opcode >> 16) & 15) == 15) flushPipeline();
    }
    return 1;
}

int ArmInterp::ldc(uint32_t opcode) { // LDC Pn,Cd,<Address>
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 21) & 0xF;
    uint8_t cd = (opcode >> 12) & 0xF;
    uint32_t *rn = registers[(opcode >> 16) & 0xF];
    uint8_t ofs = (opcode & 0xFF);

    // Perform a memory load on a coprocessor if it exists
    switch (pn) {
    case 14: return dtrTransfer(opcode, true);
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].loadMemoryS(cpopc, cd, rn, ofs) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].loadMemoryD(cpopc, cd, rn, ofs) ? 1 : undefinedInstruction();
    }

    // Catch memory loads to unhandled/invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Memory load to %s ARM9 coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", pn);
    else
        LOG_CRIT("Memory load to %s ARM11 core %d coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", id, pn);
    return unhandledInstruction();
}

int ArmInterp::stc(uint32_t opcode) { // STC Pn,Cd,<Address>
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 21) & 0xF;
    uint8_t cd = (opcode >> 12) & 0xF;
    uint32_t *rn = registers[(opcode >> 16) & 0xF];
    uint8_t ofs = (opcode & 0xFF);

    // Perform a memory store on a coprocessor if it exists
    switch (pn) {
    case 14: return dtrTransfer(opcode, false);
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].storeMemoryS(cpopc, cd, rn, ofs) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].storeMemoryD(cpopc, cd, rn, ofs) ? 1 : undefinedInstruction();
    }

    // Catch memory stores from unhandled/invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Memory store from %s ARM9 coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", pn);
    else
        LOG_CRIT("Memory store from %s ARM11 core %d coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", id, pn);
    return unhandledInstruction();
}

int ArmInterp::cdp(uint32_t opcode) { // CDP Pn,<cpopc>,Cd,Cn,Cm,<cp>
    // Decode the operands
    uint8_t pn = (opcode >> 8) & 0xF;
    uint8_t cpopc = (opcode >> 20) & 0xF;
    uint8_t cd = (opcode >> 12) & 0xF;
    uint8_t cn = (opcode >> 16) & 0xF;
    uint8_t cm = (opcode & 0xF);
    uint8_t cp = (opcode >> 5) & 0x7;

    // Perform a data operation on a coprocessor if it exists
    switch (pn) {
    case 10: // VFP11 (single)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].dataOperS(cpopc, cd, cn, cm, cp) ? 1 : undefinedInstruction();

    case 11: // VFP11 (double)
        if (id == ARM9) break; // ARM11-exclusive
        if (!core.cp15.coprocessorAllowed(id, pn, (cpsr & 31) == 0x10)) return undefinedInstruction();
        return core.vfp11s[id].dataOperD(cpopc, cd, cn, cm, cp) ? 1 : undefinedInstruction();
    }

    // Catch data operations on unhandled/invalid coprocessors
    if (id == ARM9)
        LOG_CRIT("Data operation on %s ARM9 coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", pn);
    else
        LOG_CRIT("Data operation on %s ARM11 core %d coprocessor: CP%d\n", pn == 15 ? "unhandled" : "invalid", id, pn);
    return unhandledInstruction();
}

int ArmInterp::swpb(uint32_t opcode) { // SWPB Rd,Rm,[Rn]
    // Swap byte
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[opcode & 0xF];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    try {
        uint32_t value = core.cp15.read<uint8_t>(id, op2);
        core.cp15.write<uint8_t>(id, op2, op1);
        *op0 = value;
    } catch (ArmMemoryFault& fault) {
        if (id != ARM9) fault.write = true; // MPCore reports all SWP aborts as writes.
        throw;
    }
    return 2;
}

int ArmInterp::swp(uint32_t opcode) { // SWP Rd,Rm,[Rn]
    // Swap word
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[opcode & 0xF];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    try {
        // Synchronization alignment applies even with A=0, U=1.
        core.cp15.checkNaturalAlignment(id, op2, 4, false);
        uint32_t value = core.cp15.read<uint32_t>(id, op2);
        core.cp15.write<uint32_t>(id, op2, op1);
        *op0 = value;
    } catch (ArmMemoryFault& fault) {
        if (id != ARM9) fault.write = true;
        throw;
    }

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op2 & 0x3)) {
        uint8_t shift = (op2 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }
    return 2;
}

void ArmInterp::reserveExclusive(uint32_t address, unsigned size) {
    excAddress = core.cp15.exclusiveAddress(id, address, false, &excPolicy);
    excSize = size;
    exclusive = true;
}

bool ArmInterp::consumeExclusive(uint32_t address, unsigned size) {
    uint32_t physical = core.cp15.exclusiveAddress(id, address, true);
    // ARMv6 permits a store wholly covered by the tagged access. MPCore uses
    // that access's range, rather than requiring identical address/size. Every
    // nonfaulting STREX attempt opens the local monitor (DDI0360F Figure 8-1).
    bool pass = exclusive && physical >= excAddress &&
        uint64_t(physical) + size <= uint64_t(excAddress) + excSize;
    exclusive = false;
    return pass;
}

int ArmInterp::ldrexb(uint32_t opcode) { // LDREXB Rd,[Rn]
    // Load byte exclusively
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    uint32_t value = core.cp15.read<uint8_t>(id, op1);
    reserveExclusive(op1, 1);
    *op0 = value;

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

int ArmInterp::strexb(uint32_t opcode) { // STREXB Rd,Rm,[Rn]
    // Store byte exclusively if the monitor still covers this physical range
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[opcode & 0xF];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    if (!consumeExclusive(op2, 1)) { *op0 = 1; return 1; }
    core.cp15.write<uint8_t>(id, op2, op1);
    *op0 = 0;
    return 1;
}

int ArmInterp::ldrexh(uint32_t opcode) { // LDREXH Rd,[Rn]
    // Load half-word exclusively
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op1, 2, false);
    uint32_t value = core.cp15.read<uint16_t>(id, op1);
    reserveExclusive(op1, 2);
    *op0 = value;

    // Handle pipelining
    if (op0 != registers[15]) return 1;
    flushPipeline();
    return 5;
}

int ArmInterp::strexh(uint32_t opcode) { // STREXH Rd,Rm,[Rn]
    // Store half-word exclusively if the monitor still covers this physical range
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[opcode & 0xF];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op2, 2, true);
    if (!consumeExclusive(op2, 2)) { *op0 = 1; return 1; }
    core.cp15.write<uint16_t>(id, op2, op1);
    *op0 = 0;
    return 1;
}

int ArmInterp::ldrex(uint32_t opcode) { // LDREX Rd,[Rn]
    // Load word exclusively
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op1, 4, false);
    uint32_t value = core.cp15.read<uint32_t>(id, op1);
    reserveExclusive(op1, 4);
    *op0 = value;

    // Handle pipelining and THUMB switching
    if (op0 != registers[15]) return 1;
    cpsr |= (*op0 & 0x1) << 5;
    flushPipeline();
    return 5;
}

int ArmInterp::strex(uint32_t opcode) { // STREX Rd,Rm,[Rn]
    // Store word exclusively if the monitor still covers this physical range
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t op1 = *registers[opcode & 0xF];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op2, 4, true);
    if (!consumeExclusive(op2, 4)) { *op0 = 1; return 1; }
    core.cp15.write<uint32_t>(id, op2, op1);
    *op0 = 0;
    return 1;
}

int ArmInterp::ldrexd(uint32_t opcode) { // LDREXD Rd,[Rn]
    // Load double words exclusively
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    unsigned rd = (opcode >> 12) & 15;
    if (rd & 1) return undefinedInstruction();
    uint32_t op1 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op1, 8, false);
    uint32_t low = core.cp15.read<uint32_t>(id, op1);
    uint32_t high = core.cp15.read<uint32_t>(id, op1 + 4);
    reserveExclusive(op1, 8);
    *registers[rd] = low;
    if (rd != 14) *registers[rd + 1] = high;
    return 2;
}

int ArmInterp::strexd(uint32_t opcode) { // STREXD Rd,Rm,[Rn]
    // Store double words exclusively if the monitor still covers this physical range
    if (id == ARM9) return undefinedInstruction(); // Not implemented by ARMv5TE.
    unsigned rm = opcode & 15;
    if (rm & 1) return undefinedInstruction();
    uint32_t *op0 = registers[(opcode >> 12) & 0xF];
    uint32_t low = *registers[rm], high = *registers[rm + 1];
    uint32_t op2 = *registers[(opcode >> 16) & 0xF];
    core.cp15.checkNaturalAlignment(id, op2, 8, true);
    if (!consumeExclusive(op2, 8)) { *op0 = 1; return 1; }
    core.cp15.write<uint32_t>(id, op2, low);
    core.cp15.write<uint32_t>(id, op2 + 4, high);
    *op0 = 0;
    return 2;
}

int ArmInterp::clrex(uint32_t opcode) { // CLREX
    // Clear exclusive state
    exclusive = false;
    return 1;
}

int ArmInterp::ldrsbRegT(uint16_t opcode) { // LDRSB Rd,[Rb,Ro]
    // Signed byte load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    *op0 = (int8_t)core.cp15.read<uint8_t>(id, op1 + op2);
    return 1;
}

int ArmInterp::ldrshRegT(uint16_t opcode) { // LDRSH Rd,[Rb,Ro]
    // Signed half-word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    *op0 = (int16_t)core.cp15.read<uint16_t>(id, op1 += op2);
    return 1;
}

int ArmInterp::ldrbRegT(uint16_t opcode) { // LDRB Rd,[Rb,Ro]
    // Byte load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    *op0 = core.cp15.read<uint8_t>(id, op1 + op2);
    return 1;
}

int ArmInterp::strbRegT(uint16_t opcode) { // STRB Rd,[Rb,Ro]
    // Byte write, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    core.cp15.write<uint8_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrhRegT(uint16_t opcode) { // LDRH Rd,[Rb,Ro]
    // Half-word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    *op0 = core.cp15.read<uint16_t>(id, op1 += op2);
    return 1;
}

int ArmInterp::strhRegT(uint16_t opcode) { // STRH Rd,[Rb,Ro]
    // Half-word write, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    core.cp15.write<uint16_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrRegT(uint16_t opcode) { // LDR Rd,[Rb,Ro]
    // Word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    *op0 = core.cp15.read<uint32_t>(id, op1 += op2);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op1 & 0x3)) {
        uint8_t shift = (op1 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }
    return 1;
}

int ArmInterp::strRegT(uint16_t opcode) { // STR Rd,[Rb,Ro]
    // Word write, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = *registers[(opcode >> 6) & 0x7];
    core.cp15.write<uint32_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrbImm5T(uint16_t opcode) { // LDRB Rd,[Rb,#i]
    // Byte load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode & 0x07C0) >> 6;
    *op0 = core.cp15.read<uint8_t>(id, op1 + op2);
    return 1;
}

int ArmInterp::strbImm5T(uint16_t opcode) { // STRB Rd,[Rb,#i]
    // Byte store, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode & 0x07C0) >> 6;
    core.cp15.write<uint8_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrhImm5T(uint16_t opcode) { // LDRH Rd,[Rb,#i]
    // Half-word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode >> 5) & 0x3E;
    *op0 = core.cp15.read<uint16_t>(id, op1 += op2);
    return 1;
}

int ArmInterp::strhImm5T(uint16_t opcode) { // STRH Rd,[Rb,#i]
    // Half-word store, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode >> 5) & 0x3E;
    core.cp15.write<uint16_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrImm5T(uint16_t opcode) { // LDR Rd,[Rb,#i]
    // Word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode >> 4) & 0x7C;
    *op0 = core.cp15.read<uint32_t>(id, op1 += op2);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op1 & 0x3)) {
        uint8_t shift = (op1 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }
    return 1;
}

int ArmInterp::strImm5T(uint16_t opcode) { // STR Rd,[Rb,#i]
    // Word store, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[opcode & 0x7];
    uint32_t op1 = *registers[(opcode >> 3) & 0x7];
    uint32_t op2 = (opcode >> 4) & 0x7C;
    core.cp15.write<uint32_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldrPcT(uint16_t opcode) { // LDR Rd,[PC,#i]
    // PC-relative word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[(opcode >> 8) & 0x7];
    uint32_t op1 = *registers[15] & ~0x3;
    uint32_t op2 = (opcode & 0xFF) << 2;
    *op0 = core.cp15.read<uint32_t>(id, op1 += op2);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op1 & 0x3)) {
        uint8_t shift = (op1 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }
    return 1;
}

int ArmInterp::ldrSpT(uint16_t opcode) { // LDR Rd,[SP,#i]
    // SP-relative word load, pre-adjust without writeback (THUMB)
    uint32_t *op0 = registers[(opcode >> 8) & 0x7];
    uint32_t op1 = *registers[13];
    uint32_t op2 = (opcode & 0xFF) << 2;
    *op0 = core.cp15.read<uint32_t>(id, op1 += op2);

    // Legacy word loads rotate the aligned word (ARM9, or ARM11 U=0).
    if (core.cp15.legacyUnaligned(id) && (op1 & 0x3)) {
        uint8_t shift = (op1 & 0x3) << 3;
        *op0 = (*op0 << (32 - shift)) | (*op0 >> shift);
    }
    return 1;
}

int ArmInterp::strSpT(uint16_t opcode) { // STR Rd,[SP,#i]
    // SP-relative word store, pre-adjust without writeback (THUMB)
    uint32_t op0 = *registers[(opcode >> 8) & 0x7];
    uint32_t op1 = *registers[13];
    uint32_t op2 = (opcode & 0xFF) << 2;
    core.cp15.write<uint32_t>(id, op1 + op2, op0);
    return 1;
}

int ArmInterp::ldmiaT(uint16_t opcode) { // LDMIA Rb!,<Rlist>
    // Block load, post-increment with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF];
    uint32_t *op0 = registers[(opcode >> 8) & 0x7];
    uint32_t address = (*op0 += (m << 2)) - (m << 2);
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, address);
        address += 4;
    }
    return m + (m < 2);
}

int ArmInterp::stmiaT(uint16_t opcode) { // STMIA Rb!,<Rlist>
    // Block store, post-increment with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF];
    uint8_t op0 = (opcode >> 8) & 0x7;
    uint32_t address = *registers[op0];
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, *registers[i]);
        address += 4;
    }
    *registers[op0] = address;
    return m + (m < 2);
}

int ArmInterp::popT(uint16_t opcode) { // POP <Rlist>
    // SP-relative block load, post-increment with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF];
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, *registers[13]);
        *registers[13] += 4;
    }
    return m + (m < 2);
}

int ArmInterp::pushT(uint16_t opcode) { // PUSH <Rlist>
    // SP-relative block store, pre-decrement with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF];
    uint32_t address = (*registers[13] -= (m << 2));
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, *registers[i]);
        address += 4;
    }
    return m + (m < 2);
}

int ArmInterp::popPcT(uint16_t opcode) { // POP <Rlist>,PC
    // SP-relative block load, post-increment with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF] + 1;
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        *registers[i] = core.cp15.read<uint32_t>(id, *registers[13]);
        *registers[13] += 4;
    }

    // Load the program counter and handle pipelining
    *registers[15] = core.cp15.read<uint32_t>(id, *registers[13]);
    *registers[13] += 4;
    cpsr &= ~((~(*registers[15]) & 0x1) << 5);
    flushPipeline();
    return m + 4;
}

int ArmInterp::pushLrT(uint16_t opcode) { // PUSH <Rlist>,LR
    // SP-relative block store, pre-decrement with writeback (THUMB)
    uint8_t m = bitCount[opcode & 0xFF] + 1;
    uint32_t address = (*registers[13] -= (m << 2));
    for (int i = 0; i < 8; i++) {
        if (~opcode & BIT(i)) continue;
        core.cp15.write<uint32_t>(id, address, *registers[i]);
        address += 4;
    }

    // Store the link register
    core.cp15.write<uint32_t>(id, address, *registers[14]);
    return m + (m < 2);
}
