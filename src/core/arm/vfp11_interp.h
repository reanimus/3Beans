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
#include "../defines.h"

class Core;

class Vfp11Interp {
public:
    Vfp11Interp(Core &core, CpuId id): core(core), id(id) {}
    void reset();

    // False means an unhandled encoding; callers apply the diagnostic trap policy.
    bool readSingleS(uint8_t cpopc, uint32_t *rd, uint8_t cn, uint8_t cm, uint8_t cp);
    bool readSingleD(uint8_t cpopc, uint32_t *rd, uint8_t cn, uint8_t cm, uint8_t cp);
    bool writeSingleS(uint8_t cpopc, uint32_t rd, uint8_t cn, uint8_t cm, uint8_t cp);
    bool writeSingleD(uint8_t cpopc, uint32_t rd, uint8_t cn, uint8_t cm, uint8_t cp);

    bool readDoubleS(uint8_t cpopc, uint32_t *rd, uint32_t *rn, uint8_t cm);
    bool readDoubleD(uint8_t cpopc, uint32_t *rd, uint32_t *rn, uint8_t cm);
    bool writeDoubleS(uint8_t cpopc, uint32_t rd, uint32_t rn, uint8_t cm);
    bool writeDoubleD(uint8_t cpopc, uint32_t rd, uint32_t rn, uint8_t cm);

    bool loadMemoryS(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs);
    bool loadMemoryD(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs);
    bool storeMemoryS(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs);
    bool storeMemoryD(uint8_t cpopc, uint8_t cd, uint32_t *rn, uint8_t ofs);

    bool dataOperS(uint8_t cpopc, uint8_t cd, uint8_t cn, uint8_t cm, uint8_t cp);
    bool dataOperD(uint8_t cpopc, uint8_t cd, uint8_t cn, uint8_t cm, uint8_t cp);

private:
    Core &core;
    CpuId id;

    union {
        uint32_t u32[32] = {};
        int32_t i32[32];
        float flt[32];
        double dbl[16];
    } regs;

    uint32_t fpscr = 0;
    uint32_t dataInstruction = 0;
    uint32_t fpexc = 0;
    uint32_t fpinst = 0xEE000A00, fpinst2 = 0;

    uint8_t vecLength = 1;
    bool vecStride = false;

    bool completeData();
    bool checkEnable();
    bool checkDataEnable();
    bool checkPairEncoding(uint8_t cpopc, bool wide);
    bool checkPrivileged();
    void copySign(uint8_t fd, uint8_t fm, bool wide, unsigned operation);
    enum ArithmeticOp { Multiply, NegatedMultiply, Add, Subtract, Divide,
        MultiplyAccumulate, NegatedMultiplyAccumulate, MultiplySubtract, NegatedMultiplySubtract };
    void arithmetic(uint8_t fd, uint8_t fn, uint8_t fm, bool wide, ArithmeticOp operation);
    uint64_t multiplyBits(uint64_t a, uint64_t b, bool wide, bool *flushed = nullptr);
    uint64_t addBits(uint64_t a, uint64_t b, bool wide, bool subtract, int preliminaryExponent = -1);
    uint64_t accumulateBits(uint64_t a, uint64_t b, uint64_t accumulator, bool wide, unsigned variant);
    uint64_t divideBits(uint64_t a, uint64_t b, bool wide);
    void squareRoot(uint8_t fd, uint8_t fm, bool wide);
    uint64_t squareRootBits(uint64_t input, bool wide);
    void compare(uint64_t a, uint64_t b, bool wide, bool exceptional);
    void raiseException(uint32_t flags);
    void toInteger(uint8_t fd, uint8_t fm, bool wide, bool signedOutput, bool zero);
    void fromInteger(uint8_t fd, uint8_t fm, bool wide, bool signedInput);

    void fmrs(uint32_t *rd, uint8_t sn);
    bool fmrx(uint32_t *rd, uint8_t sys);
    void fmsr(uint8_t sn, uint32_t rd);
    bool fmxr(uint8_t sys, uint32_t rd);

    void fldsP(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fldsM(uint8_t fd, uint32_t rn, uint8_t ofs);
    void flddP(uint8_t fd, uint32_t rn, uint8_t ofs);
    void flddM(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fldmia(uint8_t fd, uint32_t rn, uint8_t ofs, bool wide = false);
    void fldmiaW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide = false);
    void fldmdbW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide = false);

    void fstsP(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fstsM(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fstdP(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fstdM(uint8_t fd, uint32_t rn, uint8_t ofs);
    void fstmia(uint8_t fd, uint32_t rn, uint8_t ofs, bool wide = false);
    void fstmiaW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide = false);
    void fstmdbW(uint8_t fd, uint32_t *rn, uint8_t ofs, bool wide = false);

    void fadds(uint8_t fd, uint8_t fn, uint8_t fm);
    void fsubs(uint8_t fd, uint8_t fn, uint8_t fm);
    void fdivs(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmuls(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmuls(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmacs(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmacs(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmscs(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmscs(uint8_t fd, uint8_t fn, uint8_t fm);

    void faddd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fsubd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fdivd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmuld(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmuld(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmacd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmacd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fmscd(uint8_t fd, uint8_t fn, uint8_t fm);
    void fnmscd(uint8_t fd, uint8_t fn, uint8_t fm);

    void fcpys(uint8_t fd, uint8_t fm);
    void fabss(uint8_t fd, uint8_t fm);
    void fnegs(uint8_t fd, uint8_t fm);
    void fsqrts(uint8_t fd, uint8_t fm);
    void fcmps(uint8_t fd, uint8_t fm, bool exceptional = false);
    void fcmpzs(uint8_t fd, uint8_t fm, bool exceptional = false);
    void fcvtds(uint8_t fd, uint8_t fm);
    void fuitos(uint8_t fd, uint8_t fm);
    void fsitos(uint8_t fd, uint8_t fm);
    void ftouis(uint8_t fd, uint8_t fm, bool zero = false);
    void ftosis(uint8_t fd, uint8_t fm, bool zero = false);

    void fcpyd(uint8_t fd, uint8_t fm);
    void fabsd(uint8_t fd, uint8_t fm);
    void fnegd(uint8_t fd, uint8_t fm);
    void fsqrtd(uint8_t fd, uint8_t fm);
    void fcmpd(uint8_t fd, uint8_t fm, bool exceptional = false);
    void fcmpzd(uint8_t fd, uint8_t fm, bool exceptional = false);
    void fcvtsd(uint8_t fd, uint8_t fm);
    void fuitod(uint8_t fd, uint8_t fm);
    void fsitod(uint8_t fd, uint8_t fm);
    void ftouid(uint8_t fd, uint8_t fm, bool zero = false);
    void ftosid(uint8_t fd, uint8_t fm, bool zero = false);
};
