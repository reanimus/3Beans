#include "../src/scripting/session.h"
#include "../src/core/core.h"
#include "../src/core/gpu/gpu_render_soft.h"
#include "../src/core/dsp/dsp_lle.h"
#include "../src/core/dsp/dsp_hle.h"
#include <cassert>
#include <fstream>
#include <sstream>
#include <thread>
#include <stdexcept>
#include "fixtures/primary-decode.h"
#include "fixtures/cp14-read-decode.h"
#include "fixtures/cp14-capture.h"

static void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
static std::string contents(const std::string& path) {
    std::ifstream stream(path);
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
}
// Golden results generated from the independently maintained DDI 0100I models in
// 3ds-instruction-test/source/insn_int.c (2026-10-21). Includes its targeted
// boundary cases and paired edge_words. These are reference-model results,
// not a claim that this emulator test ran on physical hardware.
static void testPackedArithmetic(ScriptSession& session) {
    const uint32_t inputs[][2] = {
        {0xFFFFFFFF, 0xFFFFFFFF},
        {0x80008000, 0x7FFF7FFF},
        {0x80008000, 0x80007FFF},
        {0x80008000, 0x7FFF8000},
        {0x80000000, 0x80000000},
        {0x80000000, 0x80000000},
        {0x80000000, 0x7FFFFFFF},
        {0x00000000, 0xFFFFFFFF},
        {0x7F7F7F7F, 0x01010101},
        {0x80808080, 0xFFFFFFFF},
        {0xFFFFFFFF, 0x01010101},
        {0xFFFFFFFF, 0x02020202},
        {0x00000000, 0x02020202},
        {0x00FF00FF, 0x01000100},
        {0x7F807F80, 0x01FF01FF},
        {0x0000FFFF, 0x00000001},
        {0x00000000, 0x9ABCDEF0},
        {0xFFFFFFFF, 0x12345678},
        {0x80008000, 0xFFFF0000},
        {0x7FFF7FFF, 0x0000FFFF},
        {0x80808080, 0xFFFEFFFE},
        {0x7F7F7F7F, 0x00010001},
        {0x00010001, 0x7F7F7F7F},
        {0xFFFEFFFE, 0x80808080},
        {0x0000FFFF, 0x7FFF7FFF},
        {0xFFFF0000, 0x80008000},
        {0x12345678, 0xFFFFFFFF},
        {0x9ABCDEF0, 0x00000000},
    };
    struct Case { const char* name; uint32_t opcode; bool ge; uint32_t expected[28][2]; };
    const Case cases[] = {
        {"sasx", 0xE6110F32, true, {
            {0xFFFE0000, 0x30000}, {0xFFFF0001, 0x00000}, {0xFFFF0000, 0x30000}, {0x00000001, 0x00000},
            {0x80008000, 0x30000}, {0x80008000, 0x30000}, {0x7FFF8001, 0x00000}, {0xFFFF0001, 0x30000},
            {0x80807E7E, 0xF0000}, {0x807F8081, 0x00000}, {0x0100FEFE, 0xC0000}, {0x0201FDFD, 0xC0000},
            {0x0202FDFE, 0xC0000}, {0x01FFFFFF, 0xC0000}, {0x817F7D81, 0xF0000}, {0x0001FFFF, 0xC0000},
            {0xDEF06544, 0x30000}, {0x5677EDCB, 0xC0000}, {0x80008001, 0x00000}, {0x7FFE7FFF, 0xF0000},
            {0x807E8082, 0x00000}, {0x7F807F7E, 0xF0000}, {0x7F808082, 0xC0000}, {0x807E7F7E, 0x30000},
            {0x7FFF8000, 0xC0000}, {0x7FFF8000, 0x30000}, {0x12335679, 0xF0000}, {0x9ABCDEF0, 0x00000},
        }},
        {"ssax", 0xE6110F52, true, {
            {0x0000FFFE, 0xC0000}, {0x0001FFFF, 0x00000}, {0x00010000, 0x00000}, {0x0000FFFF, 0xC0000},
            {0x80008000, 0x00000}, {0x80008000, 0x00000}, {0x80017FFF, 0x30000}, {0x0001FFFF, 0xC0000},
            {0x7E7E8080, 0xF0000}, {0x8081807F, 0x00000}, {0xFEFE0100, 0x30000}, {0xFDFD0201, 0x30000},
            {0xFDFE0202, 0x30000}, {0xFFFF01FF, 0x30000}, {0x7D81817F, 0xF0000}, {0xFFFFFFFF, 0x00000},
            {0x21109ABC, 0xC0000}, {0xA9871233, 0x30000}, {0x80007FFF, 0x00000}, {0x80007FFF, 0xF0000},
            {0x8082807E, 0x00000}, {0x7F7E7F80, 0xF0000}, {0x80827F80, 0x30000}, {0x7F7E807E, 0xC0000},
            {0x80017FFE, 0x30000}, {0x7FFF8000, 0xC0000}, {0x12355677, 0xF0000}, {0x9ABCDEF0, 0x00000},
        }},
        {"qadd16", 0xE6210F12, false, {
            {0xFFFEFFFE, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0xFFFF8000, 0x00000},
            {0x80000000, 0x00000}, {0x80000000, 0x00000}, {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x7FFF7FFF, 0x00000}, {0x807F807F, 0x00000}, {0x01000100, 0x00000}, {0x02010201, 0x00000},
            {0x02020202, 0x00000}, {0x01FF01FF, 0x00000}, {0x7FFF7FFF, 0x00000}, {0x00000000, 0x00000},
            {0x9ABCDEF0, 0x00000}, {0x12335677, 0x00000}, {0x80008000, 0x00000}, {0x7FFF7FFE, 0x00000},
            {0x807E807E, 0x00000}, {0x7F807F80, 0x00000}, {0x7F807F80, 0x00000}, {0x807E807E, 0x00000},
            {0x7FFF7FFE, 0x00000}, {0x80008000, 0x00000}, {0x12335677, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"qasx", 0xE6210F32, false, {
            {0xFFFE0000, 0x00000}, {0xFFFF8000, 0x00000}, {0xFFFF0000, 0x00000}, {0x80008000, 0x00000},
            {0x80007FFF, 0x00000}, {0x80007FFF, 0x00000}, {0x80008001, 0x00000}, {0xFFFF0001, 0x00000},
            {0x7FFF7E7E, 0x00000}, {0x807F8081, 0x00000}, {0x0100FEFE, 0x00000}, {0x0201FDFD, 0x00000},
            {0x0202FDFE, 0x00000}, {0x01FFFFFF, 0x00000}, {0x7FFF7D81, 0x00000}, {0x0001FFFF, 0x00000},
            {0xDEF06544, 0x00000}, {0x5677EDCB, 0x00000}, {0x80008001, 0x00000}, {0x7FFE7FFF, 0x00000},
            {0x807E8082, 0x00000}, {0x7F807F7E, 0x00000}, {0x7F808082, 0x00000}, {0x807E7F7E, 0x00000},
            {0x7FFF8000, 0x00000}, {0x80007FFF, 0x00000}, {0x12335679, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"qsax", 0xE6210F52, false, {
            {0x0000FFFE, 0x00000}, {0x8000FFFF, 0x00000}, {0x80008000, 0x00000}, {0x0000FFFF, 0x00000},
            {0x80008000, 0x00000}, {0x80008000, 0x00000}, {0x80017FFF, 0x00000}, {0x0001FFFF, 0x00000},
            {0x7E7E7FFF, 0x00000}, {0x8081807F, 0x00000}, {0xFEFE0100, 0x00000}, {0xFDFD0201, 0x00000},
            {0xFDFE0202, 0x00000}, {0xFFFF01FF, 0x00000}, {0x7D817FFF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x21109ABC, 0x00000}, {0xA9871233, 0x00000}, {0x80008000, 0x00000}, {0x7FFF7FFF, 0x00000},
            {0x8082807E, 0x00000}, {0x7F7E7F80, 0x00000}, {0x80827F80, 0x00000}, {0x7F7E807E, 0x00000},
            {0x80017FFE, 0x00000}, {0x7FFF8000, 0x00000}, {0x12355677, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"qadd8", 0xE6210F92, false, {
            {0xFEFEFEFE, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0xFFFF8000, 0x00000},
            {0x80000000, 0x00000}, {0x80000000, 0x00000}, {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x7F7F7F7F, 0x00000}, {0x80808080, 0x00000}, {0x00000000, 0x00000}, {0x01010101, 0x00000},
            {0x02020202, 0x00000}, {0x01FF01FF, 0x00000}, {0x7F807F80, 0x00000}, {0x0000FF00, 0x00000},
            {0x9ABCDEF0, 0x00000}, {0x11335577, 0x00000}, {0x80FF8000, 0x00000}, {0x7FFF7EFE, 0x00000},
            {0x80808080, 0x00000}, {0x7F7F7F7F, 0x00000}, {0x7F7F7F7F, 0x00000}, {0x80808080, 0x00000},
            {0x7FFF7EFE, 0x00000}, {0x80FF8000, 0x00000}, {0x11335577, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"shadd16", 0xE6310F12, false, {
            {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0xFFFF8000, 0x00000},
            {0x80000000, 0x00000}, {0x80000000, 0x00000}, {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x40404040, 0x00000}, {0xC03FC03F, 0x00000}, {0x00800080, 0x00000}, {0x01000100, 0x00000},
            {0x01010101, 0x00000}, {0x00FF00FF, 0x00000}, {0x40BF40BF, 0x00000}, {0x00000000, 0x00000},
            {0xCD5EEF78, 0x00000}, {0x09192B3B, 0x00000}, {0xBFFFC000, 0x00000}, {0x3FFF3FFF, 0x00000},
            {0xC03FC03F, 0x00000}, {0x3FC03FC0, 0x00000}, {0x3FC03FC0, 0x00000}, {0xC03FC03F, 0x00000},
            {0x3FFF3FFF, 0x00000}, {0xBFFFC000, 0x00000}, {0x09192B3B, 0x00000}, {0xCD5EEF78, 0x00000},
        }},
        {"shasx", 0xE6310F32, false, {
            {0xFFFF0000, 0x00000}, {0xFFFF8000, 0x00000}, {0xFFFF0000, 0x00000}, {0x80008000, 0x00000},
            {0xC0004000, 0x00000}, {0xC0004000, 0x00000}, {0xBFFFC000, 0x00000}, {0xFFFF0000, 0x00000},
            {0x40403F3F, 0x00000}, {0xC03FC040, 0x00000}, {0x0080FF7F, 0x00000}, {0x0100FEFE, 0x00000},
            {0x0101FEFF, 0x00000}, {0x00FFFFFF, 0x00000}, {0x40BF3EC0, 0x00000}, {0x0000FFFF, 0x00000},
            {0xEF7832A2, 0x00000}, {0x2B3BF6E5, 0x00000}, {0xC000C000, 0x00000}, {0x3FFF3FFF, 0x00000},
            {0xC03FC041, 0x00000}, {0x3FC03FBF, 0x00000}, {0x3FC0C041, 0x00000}, {0xC03F3FBF, 0x00000},
            {0x3FFFC000, 0x00000}, {0xBFFF4000, 0x00000}, {0x09192B3C, 0x00000}, {0xCD5EEF78, 0x00000},
        }},
        {"shsax", 0xE6310F52, false, {
            {0x0000FFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0x80008000, 0x00000}, {0x0000FFFF, 0x00000},
            {0xC000C000, 0x00000}, {0xC000C000, 0x00000}, {0xC0003FFF, 0x00000}, {0x0000FFFF, 0x00000},
            {0x3F3F4040, 0x00000}, {0xC040C03F, 0x00000}, {0xFF7F0080, 0x00000}, {0xFEFE0100, 0x00000},
            {0xFEFF0101, 0x00000}, {0xFFFF00FF, 0x00000}, {0x3EC040BF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x1088CD5E, 0x00000}, {0xD4C30919, 0x00000}, {0xC000BFFF, 0x00000}, {0x40003FFF, 0x00000},
            {0xC041C03F, 0x00000}, {0x3FBF3FC0, 0x00000}, {0xC0413FC0, 0x00000}, {0x3FBFC03F, 0x00000},
            {0xC0003FFF, 0x00000}, {0x3FFFC000, 0x00000}, {0x091A2B3B, 0x00000}, {0xCD5EEF78, 0x00000},
        }},
        {"shsub16", 0xE6310F72, false, {
            {0x00000000, 0x00000}, {0x80008000, 0x00000}, {0x00008000, 0x00000}, {0x80000000, 0x00000},
            {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x80000000, 0x00000}, {0x00000000, 0x00000},
            {0x3F3F3F3F, 0x00000}, {0xC040C040, 0x00000}, {0xFF7FFF7F, 0x00000}, {0xFEFEFEFE, 0x00000},
            {0xFEFFFEFF, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x3EC03EC0, 0x00000}, {0x0000FFFF, 0x00000},
            {0x32A21088, 0x00000}, {0xF6E5D4C3, 0x00000}, {0xC000C000, 0x00000}, {0x3FFF4000, 0x00000},
            {0xC041C041, 0x00000}, {0x3FBF3FBF, 0x00000}, {0xC041C041, 0x00000}, {0x3FBF3FBF, 0x00000},
            {0xC000C000, 0x00000}, {0x3FFF4000, 0x00000}, {0x091A2B3C, 0x00000}, {0xCD5EEF78, 0x00000},
        }},
        {"shadd8", 0xE6310F92, false, {
            {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0xFFFF8000, 0x00000},
            {0x80000000, 0x00000}, {0x80000000, 0x00000}, {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000},
            {0x40404040, 0x00000}, {0xBFBFBFBF, 0x00000}, {0x00000000, 0x00000}, {0x00000000, 0x00000},
            {0x01010101, 0x00000}, {0x00FF00FF, 0x00000}, {0x40BF40BF, 0x00000}, {0x0000FF00, 0x00000},
            {0xCDDEEFF8, 0x00000}, {0x08192A3B, 0x00000}, {0xBFFFC000, 0x00000}, {0x3FFF3FFF, 0x00000},
            {0xBFBFBFBF, 0x00000}, {0x3F403F40, 0x00000}, {0x3F403F40, 0x00000}, {0xBFBFBFBF, 0x00000},
            {0x3FFF3FFF, 0x00000}, {0xBFFFC000, 0x00000}, {0x08192A3B, 0x00000}, {0xCDDEEFF8, 0x00000},
        }},
        {"shsub8", 0xE6310FF2, false, {
            {0x00000000, 0x00000}, {0x80008000, 0x00000}, {0x00008000, 0x00000}, {0x80000000, 0x00000},
            {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x80000000, 0x00000}, {0x00000000, 0x00000},
            {0x3F3F3F3F, 0x00000}, {0xC0C0C0C0, 0x00000}, {0xFFFFFFFF, 0x00000}, {0xFEFEFEFE, 0x00000},
            {0xFFFFFFFF, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x3FC03FC0, 0x00000}, {0x0000FFFF, 0x00000},
            {0x33221108, 0x00000}, {0xF6E5D4C3, 0x00000}, {0xC000C000, 0x00000}, {0x3FFF4000, 0x00000},
            {0xC0C1C0C1, 0x00000}, {0x3F3F3F3F, 0x00000}, {0xC0C1C0C1, 0x00000}, {0x3F3F3F3F, 0x00000},
            {0xC000C000, 0x00000}, {0x3FFF4000, 0x00000}, {0x091A2B3C, 0x00000}, {0xCDDEEFF8, 0x00000},
        }},
        {"uasx", 0xE6510F32, true, {
            {0xFFFE0000, 0xF0000}, {0xFFFF0001, 0x30000}, {0xFFFF0000, 0x30000}, {0x00000001, 0xF0000},
            {0x80008000, 0x00000}, {0x80008000, 0x00000}, {0x7FFF8001, 0xC0000}, {0xFFFF0001, 0x00000},
            {0x80807E7E, 0x30000}, {0x807F8081, 0xC0000}, {0x0100FEFE, 0xF0000}, {0x0201FDFD, 0xF0000},
            {0x0202FDFE, 0x00000}, {0x01FFFFFF, 0x00000}, {0x817F7D81, 0x30000}, {0x0001FFFF, 0x30000},
            {0xDEF06544, 0x00000}, {0x5677EDCB, 0xF0000}, {0x80008001, 0x00000}, {0x7FFE7FFF, 0xF0000},
            {0x807E8082, 0xC0000}, {0x7F807F7E, 0x30000}, {0x7F808082, 0x00000}, {0x807E7F7E, 0xF0000},
            {0x7FFF8000, 0x30000}, {0x7FFF8000, 0xC0000}, {0x12335679, 0xC0000}, {0x9ABCDEF0, 0x30000},
        }},
        {"usax", 0xE6510F52, true, {
            {0x0000FFFE, 0xF0000}, {0x0001FFFF, 0xC0000}, {0x00010000, 0xF0000}, {0x0000FFFF, 0xC0000},
            {0x80008000, 0xC0000}, {0x80008000, 0xC0000}, {0x80017FFF, 0x00000}, {0x0001FFFF, 0x00000},
            {0x7E7E8080, 0xC0000}, {0x8081807F, 0x30000}, {0xFEFE0100, 0xF0000}, {0xFDFD0201, 0xF0000},
            {0xFDFE0202, 0x00000}, {0xFFFF01FF, 0x00000}, {0x7D81817F, 0xC0000}, {0xFFFFFFFF, 0x00000},
            {0x21109ABC, 0x00000}, {0xA9871233, 0xF0000}, {0x80007FFF, 0xF0000}, {0x80007FFF, 0x00000},
            {0x8082807E, 0x30000}, {0x7F7E7F80, 0xC0000}, {0x80827F80, 0x00000}, {0x7F7E807E, 0xF0000},
            {0x80017FFE, 0x30000}, {0x7FFF8000, 0xC0000}, {0x12355677, 0x30000}, {0x9ABCDEF0, 0xC0000},
        }},
        {"uqasx", 0xE6610F32, false, {
            {0xFFFF0000, 0x00000}, {0xFFFF0001, 0x00000}, {0xFFFF0000, 0x00000}, {0xFFFF0001, 0x00000},
            {0x80000000, 0x00000}, {0x80000000, 0x00000}, {0xFFFF0000, 0x00000}, {0xFFFF0000, 0x00000},
            {0x80807E7E, 0x00000}, {0xFFFF0000, 0x00000}, {0xFFFFFEFE, 0x00000}, {0xFFFFFDFD, 0x00000},
            {0x02020000, 0x00000}, {0x01FF0000, 0x00000}, {0x817F7D81, 0x00000}, {0x0001FFFF, 0x00000},
            {0xDEF00000, 0x00000}, {0xFFFFEDCB, 0x00000}, {0x80000000, 0x00000}, {0xFFFF7FFF, 0x00000},
            {0xFFFF0000, 0x00000}, {0x7F807F7E, 0x00000}, {0x7F800000, 0x00000}, {0xFFFF7F7E, 0x00000},
            {0x7FFF8000, 0x00000}, {0xFFFF0000, 0x00000}, {0xFFFF0000, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"uqsax", 0xE6610F52, false, {
            {0x0000FFFF, 0x00000}, {0x0001FFFF, 0x00000}, {0x0001FFFF, 0x00000}, {0x0000FFFF, 0x00000},
            {0x80008000, 0x00000}, {0x80008000, 0x00000}, {0x00007FFF, 0x00000}, {0x0000FFFF, 0x00000},
            {0x7E7E8080, 0x00000}, {0x0000FFFF, 0x00000}, {0xFEFEFFFF, 0x00000}, {0xFDFDFFFF, 0x00000},
            {0x00000202, 0x00000}, {0x000001FF, 0x00000}, {0x7D81817F, 0x00000}, {0x0000FFFF, 0x00000},
            {0x00009ABC, 0x00000}, {0xA987FFFF, 0x00000}, {0x8000FFFF, 0x00000}, {0x00007FFF, 0x00000},
            {0x0000FFFF, 0x00000}, {0x7F7E7F80, 0x00000}, {0x00007F80, 0x00000}, {0x7F7EFFFF, 0x00000},
            {0x0000FFFF, 0x00000}, {0x7FFF8000, 0x00000}, {0x0000FFFF, 0x00000}, {0x9ABCDEF0, 0x00000},
        }},
        {"uhasx", 0xE6710F32, false, {
            {0xFFFF0000, 0x00000}, {0x7FFF0000, 0x00000}, {0x7FFF0000, 0x00000}, {0x80000000, 0x00000},
            {0x4000C000, 0x00000}, {0x4000C000, 0x00000}, {0xBFFFC000, 0x00000}, {0x7FFF8000, 0x00000},
            {0x40403F3F, 0x00000}, {0xC03FC040, 0x00000}, {0x80807F7F, 0x00000}, {0x81007EFE, 0x00000},
            {0x0101FEFF, 0x00000}, {0x00FFFFFF, 0x00000}, {0x40BF3EC0, 0x00000}, {0x00007FFF, 0x00000},
            {0x6F78B2A2, 0x00000}, {0xAB3B76E5, 0x00000}, {0x4000C000, 0x00000}, {0xBFFF3FFF, 0x00000},
            {0xC03FC041, 0x00000}, {0x3FC03FBF, 0x00000}, {0x3FC0C041, 0x00000}, {0xC03F3FBF, 0x00000},
            {0x3FFF4000, 0x00000}, {0xBFFFC000, 0x00000}, {0x8919AB3C, 0x00000}, {0x4D5E6F78, 0x00000},
        }},
        {"uhsax", 0xE6710F52, false, {
            {0x0000FFFF, 0x00000}, {0x00007FFF, 0x00000}, {0x00008000, 0x00000}, {0x00007FFF, 0x00000},
            {0x40004000, 0x00000}, {0x40004000, 0x00000}, {0xC0003FFF, 0x00000}, {0x80007FFF, 0x00000},
            {0x3F3F4040, 0x00000}, {0xC040C03F, 0x00000}, {0x7F7F8080, 0x00000}, {0x7EFE8100, 0x00000},
            {0xFEFF0101, 0x00000}, {0xFFFF00FF, 0x00000}, {0x3EC040BF, 0x00000}, {0xFFFF7FFF, 0x00000},
            {0x90884D5E, 0x00000}, {0x54C38919, 0x00000}, {0x4000BFFF, 0x00000}, {0xC0003FFF, 0x00000},
            {0xC041C03F, 0x00000}, {0x3FBF3FC0, 0x00000}, {0xC0413FC0, 0x00000}, {0x3FBFC03F, 0x00000},
            {0xC000BFFF, 0x00000}, {0x3FFF4000, 0x00000}, {0x891AAB3B, 0x00000}, {0x4D5E6F78, 0x00000},
        }},
        {"uhsub16", 0xE6710F72, false, {
            {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x00000000, 0x00000},
            {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x00008000, 0x00000}, {0x80008000, 0x00000},
            {0x3F3F3F3F, 0x00000}, {0xC040C040, 0x00000}, {0x7F7F7F7F, 0x00000}, {0x7EFE7EFE, 0x00000},
            {0xFEFFFEFF, 0x00000}, {0xFFFFFFFF, 0x00000}, {0x3EC03EC0, 0x00000}, {0x00007FFF, 0x00000},
            {0xB2A29088, 0x00000}, {0x76E554C3, 0x00000}, {0xC0004000, 0x00000}, {0x3FFFC000, 0x00000},
            {0xC041C041, 0x00000}, {0x3FBF3FBF, 0x00000}, {0xC041C041, 0x00000}, {0x3FBF3FBF, 0x00000},
            {0xC0004000, 0x00000}, {0x3FFFC000, 0x00000}, {0x891AAB3C, 0x00000}, {0x4D5E6F78, 0x00000},
        }},
        {"uhsub8", 0xE6710FF2, false, {
            {0x00000000, 0x00000}, {0x00800080, 0x00000}, {0x00000080, 0x00000}, {0x00800000, 0x00000},
            {0x00000000, 0x00000}, {0x00000000, 0x00000}, {0x00808080, 0x00000}, {0x80808080, 0x00000},
            {0x3F3F3F3F, 0x00000}, {0xC0C0C0C0, 0x00000}, {0x7F7F7F7F, 0x00000}, {0x7E7E7E7E, 0x00000},
            {0xFFFFFFFF, 0x00000}, {0xFF7FFF7F, 0x00000}, {0x3FC03FC0, 0x00000}, {0x00007F7F, 0x00000},
            {0xB3A29188, 0x00000}, {0x76655443, 0x00000}, {0xC0804000, 0x00000}, {0x3F7FC000, 0x00000},
            {0xC0C1C0C1, 0x00000}, {0x3F3F3F3F, 0x00000}, {0xC0C1C0C1, 0x00000}, {0x3F3F3F3F, 0x00000},
            {0xC0804000, 0x00000}, {0x3F7FC000, 0x00000}, {0x899AABBC, 0x00000}, {0x4D5E6F78, 0x00000},
        }},
    };
    int system = Settings::systemType;
    Settings::systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        for (const auto& test : cases) for (unsigned v = 0; v < 28; ++v)
        for (uint32_t flags : {0U, 0xF80F0000U, 0xF00F0000U})
        for (unsigned dest : {0U, 1U}) {
            uint32_t opcode = test.opcode | (dest << 12);
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("cpsr", flags | 0xD3);
            cpu.debugWriteRegister("r0", 0xDEADBEEF);
            cpu.debugWriteRegister("r1", inputs[v][0]);
            cpu.debugWriteRegister("r2", inputs[v][1]);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Packed arithmetic did not step");
            if (id == ARM9) {
                check(cpu.debugPc() == 4 && cpu.debugReadRegister("lr") == code + 4 &&
                      cpu.debugReadRegister("spsr") == (flags | 0xD3), "ARM9 accepted ARMv6 packed arithmetic");
            } else {
                uint32_t expectedFlags = test.ge ? (flags & ~0xF0000U) | test.expected[v][1] : flags;
                if (cpu.debugReadRegister("r" + std::to_string(dest)) != test.expected[v][0] ||
                    cpu.cpsr != (expectedFlags | 0xD3) || cpu.debugPc() != code + 4)
                    throw std::runtime_error(std::string("Packed arithmetic mismatch: ") + test.name +
                        " vector " + std::to_string(v) + " core " + std::to_string(i));
                if (dest != 1) check(cpu.debugReadRegister("r1") == inputs[v][0], "Packed arithmetic corrupted Rn");
                if (dest != 2) check(cpu.debugReadRegister("r2") == inputs[v][1], "Packed arithmetic corrupted Rm");
            }
        }
        for (const auto& test : cases) {
            core.memory.write<uint32_t>(id, code, test.opcode & 0x0FFFFFFF); // EQ, Z clear
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r0", 0xDEADBEEF);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4 &&
                  cpu.debugReadRegister("r0") == 0xDEADBEEF && cpu.cpsr == 0xD3,
                  "Condition-failed packed instruction executed");
        }
        cpu.halt(0xFF);
    }
    Settings::systemType = system;
    session.start(true);
}

// Reference-model digests from 3ds-instruction-test/source/insn_int.c:
// 20 targeted cases, all 12x12 edge-word pairs, and 64 deterministic random cases.
// FNV-1a over 32-bit words (Rd, RdLo, RdHi, flags), each case under three flag
// presets. The independent generator was run with UBSan; these are not silicon logs.
static void testMediaMultiply(ScriptSession& session) {
    const uint32_t inputs[][4] = {
    {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF},
    {0x80008000, 0x7FFF7FFF, 0x00000000, 0x00000000},
    {0x80008000, 0x80007FFF, 0x00000000, 0x00000000},
    {0x80008000, 0x7FFF8000, 0x00000000, 0x00000000},
    {0x80000000, 0x80000000, 0x7FFFFFFF, 0x00000000},
    {0x80000000, 0x80000000, 0x80000000, 0x00000000},
    {0x80000000, 0x7FFFFFFF, 0x80000000, 0x00000000},
    {0x00000000, 0xFFFFFFFF, 0xFFFFFC04, 0x00000000},
    {0x7F7F7F7F, 0x01010101, 0x00000000, 0x00000000},
    {0x80808080, 0xFFFFFFFF, 0x00000000, 0x00000000},
    {0xFFFFFFFF, 0x01010101, 0x00000000, 0x00000000},
    {0xFFFFFFFF, 0x02020202, 0x00000000, 0x00000000},
    {0x00000000, 0x02020202, 0x00000000, 0x00000000},
    {0x00FF00FF, 0x01000100, 0x00000000, 0x00000000},
    {0x7F807F80, 0x01FF01FF, 0x00000000, 0x00000000},
    {0x0000FFFF, 0x00000001, 0x00000000, 0x00000000},
    {0x80008000, 0x80008000, 0xFFFFFFFF, 0x00000000},
    {0x80008000, 0x80008000, 0x00000000, 0x00000000},
    {0x80008000, 0x80008000, 0x80000000, 0x00000000},
    {0x7FFF8000, 0x80007FFF, 0x80000000, 0x00000000},
    {0x00000000, 0x00000000, 0x00000000, 0x00000000},
    {0x00000000, 0xFFFFFFFF, 0xFFFFFFFF, 0x80008000},
    {0x00000000, 0x80008000, 0x80008000, 0x80808080},
    {0x00000000, 0x7FFF7FFF, 0x7FFF7FFF, 0x00010001},
    {0x00000000, 0x80808080, 0x80808080, 0x0000FFFF},
    {0x00000000, 0x7F7F7F7F, 0x7F7F7F7F, 0x12345678},
    {0x00000000, 0x00010001, 0x00010001, 0x00000000},
    {0x00000000, 0xFFFEFFFE, 0xFFFEFFFE, 0x80008000},
    {0x00000000, 0x0000FFFF, 0x0000FFFF, 0x80808080},
    {0x00000000, 0xFFFF0000, 0xFFFF0000, 0x00010001},
    {0x00000000, 0x12345678, 0x12345678, 0x0000FFFF},
    {0x00000000, 0x9ABCDEF0, 0x9ABCDEF0, 0x12345678},
    {0xFFFFFFFF, 0x00000000, 0xFFFFFFFF, 0xFFFFFFFF},
    {0xFFFFFFFF, 0xFFFFFFFF, 0x80008000, 0x7FFF7FFF},
    {0xFFFFFFFF, 0x80008000, 0x7FFF7FFF, 0x7F7F7F7F},
    {0xFFFFFFFF, 0x7FFF7FFF, 0x80808080, 0xFFFEFFFE},
    {0xFFFFFFFF, 0x80808080, 0x7F7F7F7F, 0xFFFF0000},
    {0xFFFFFFFF, 0x7F7F7F7F, 0x00010001, 0x9ABCDEF0},
    {0xFFFFFFFF, 0x00010001, 0xFFFEFFFE, 0xFFFFFFFF},
    {0xFFFFFFFF, 0xFFFEFFFE, 0x0000FFFF, 0x7FFF7FFF},
    {0xFFFFFFFF, 0x0000FFFF, 0xFFFF0000, 0x7F7F7F7F},
    {0xFFFFFFFF, 0xFFFF0000, 0x12345678, 0xFFFEFFFE},
    {0xFFFFFFFF, 0x12345678, 0x9ABCDEF0, 0xFFFF0000},
    {0xFFFFFFFF, 0x9ABCDEF0, 0x00000000, 0x9ABCDEF0},
    {0x80008000, 0x00000000, 0x80008000, 0x80008000},
    {0x80008000, 0xFFFFFFFF, 0x7FFF7FFF, 0x80808080},
    {0x80008000, 0x80008000, 0x80808080, 0x00010001},
    {0x80008000, 0x7FFF7FFF, 0x7F7F7F7F, 0x0000FFFF},
    {0x80008000, 0x80808080, 0x00010001, 0x12345678},
    {0x80008000, 0x7F7F7F7F, 0xFFFEFFFE, 0x00000000},
    {0x80008000, 0x00010001, 0x0000FFFF, 0x80008000},
    {0x80008000, 0xFFFEFFFE, 0xFFFF0000, 0x80808080},
    {0x80008000, 0x0000FFFF, 0x12345678, 0x00010001},
    {0x80008000, 0xFFFF0000, 0x9ABCDEF0, 0x0000FFFF},
    {0x80008000, 0x12345678, 0x00000000, 0x12345678},
    {0x80008000, 0x9ABCDEF0, 0xFFFFFFFF, 0x00000000},
    {0x7FFF7FFF, 0x00000000, 0x7FFF7FFF, 0x7FFF7FFF},
    {0x7FFF7FFF, 0xFFFFFFFF, 0x80808080, 0x7F7F7F7F},
    {0x7FFF7FFF, 0x80008000, 0x7F7F7F7F, 0xFFFEFFFE},
    {0x7FFF7FFF, 0x7FFF7FFF, 0x00010001, 0xFFFF0000},
    {0x7FFF7FFF, 0x80808080, 0xFFFEFFFE, 0x9ABCDEF0},
    {0x7FFF7FFF, 0x7F7F7F7F, 0x0000FFFF, 0xFFFFFFFF},
    {0x7FFF7FFF, 0x00010001, 0xFFFF0000, 0x7FFF7FFF},
    {0x7FFF7FFF, 0xFFFEFFFE, 0x12345678, 0x7F7F7F7F},
    {0x7FFF7FFF, 0x0000FFFF, 0x9ABCDEF0, 0xFFFEFFFE},
    {0x7FFF7FFF, 0xFFFF0000, 0x00000000, 0xFFFF0000},
    {0x7FFF7FFF, 0x12345678, 0xFFFFFFFF, 0x9ABCDEF0},
    {0x7FFF7FFF, 0x9ABCDEF0, 0x80008000, 0xFFFFFFFF},
    {0x80808080, 0x00000000, 0x80808080, 0x80808080},
    {0x80808080, 0xFFFFFFFF, 0x7F7F7F7F, 0x00010001},
    {0x80808080, 0x80008000, 0x00010001, 0x0000FFFF},
    {0x80808080, 0x7FFF7FFF, 0xFFFEFFFE, 0x12345678},
    {0x80808080, 0x80808080, 0x0000FFFF, 0x00000000},
    {0x80808080, 0x7F7F7F7F, 0xFFFF0000, 0x80008000},
    {0x80808080, 0x00010001, 0x12345678, 0x80808080},
    {0x80808080, 0xFFFEFFFE, 0x9ABCDEF0, 0x00010001},
    {0x80808080, 0x0000FFFF, 0x00000000, 0x0000FFFF},
    {0x80808080, 0xFFFF0000, 0xFFFFFFFF, 0x12345678},
    {0x80808080, 0x12345678, 0x80008000, 0x00000000},
    {0x80808080, 0x9ABCDEF0, 0x7FFF7FFF, 0x80008000},
    {0x7F7F7F7F, 0x00000000, 0x7F7F7F7F, 0x7F7F7F7F},
    {0x7F7F7F7F, 0xFFFFFFFF, 0x00010001, 0xFFFEFFFE},
    {0x7F7F7F7F, 0x80008000, 0xFFFEFFFE, 0xFFFF0000},
    {0x7F7F7F7F, 0x7FFF7FFF, 0x0000FFFF, 0x9ABCDEF0},
    {0x7F7F7F7F, 0x80808080, 0xFFFF0000, 0xFFFFFFFF},
    {0x7F7F7F7F, 0x7F7F7F7F, 0x12345678, 0x7FFF7FFF},
    {0x7F7F7F7F, 0x00010001, 0x9ABCDEF0, 0x7F7F7F7F},
    {0x7F7F7F7F, 0xFFFEFFFE, 0x00000000, 0xFFFEFFFE},
    {0x7F7F7F7F, 0x0000FFFF, 0xFFFFFFFF, 0xFFFF0000},
    {0x7F7F7F7F, 0xFFFF0000, 0x80008000, 0x9ABCDEF0},
    {0x7F7F7F7F, 0x12345678, 0x7FFF7FFF, 0xFFFFFFFF},
    {0x7F7F7F7F, 0x9ABCDEF0, 0x80808080, 0x7FFF7FFF},
    {0x00010001, 0x00000000, 0x00010001, 0x00010001},
    {0x00010001, 0xFFFFFFFF, 0xFFFEFFFE, 0x0000FFFF},
    {0x00010001, 0x80008000, 0x0000FFFF, 0x12345678},
    {0x00010001, 0x7FFF7FFF, 0xFFFF0000, 0x00000000},
    {0x00010001, 0x80808080, 0x12345678, 0x80008000},
    {0x00010001, 0x7F7F7F7F, 0x9ABCDEF0, 0x80808080},
    {0x00010001, 0x00010001, 0x00000000, 0x00010001},
    {0x00010001, 0xFFFEFFFE, 0xFFFFFFFF, 0x0000FFFF},
    {0x00010001, 0x0000FFFF, 0x80008000, 0x12345678},
    {0x00010001, 0xFFFF0000, 0x7FFF7FFF, 0x00000000},
    {0x00010001, 0x12345678, 0x80808080, 0x80008000},
    {0x00010001, 0x9ABCDEF0, 0x7F7F7F7F, 0x80808080},
    {0xFFFEFFFE, 0x00000000, 0xFFFEFFFE, 0xFFFEFFFE},
    {0xFFFEFFFE, 0xFFFFFFFF, 0x0000FFFF, 0xFFFF0000},
    {0xFFFEFFFE, 0x80008000, 0xFFFF0000, 0x9ABCDEF0},
    {0xFFFEFFFE, 0x7FFF7FFF, 0x12345678, 0xFFFFFFFF},
    {0xFFFEFFFE, 0x80808080, 0x9ABCDEF0, 0x7FFF7FFF},
    {0xFFFEFFFE, 0x7F7F7F7F, 0x00000000, 0x7F7F7F7F},
    {0xFFFEFFFE, 0x00010001, 0xFFFFFFFF, 0xFFFEFFFE},
    {0xFFFEFFFE, 0xFFFEFFFE, 0x80008000, 0xFFFF0000},
    {0xFFFEFFFE, 0x0000FFFF, 0x7FFF7FFF, 0x9ABCDEF0},
    {0xFFFEFFFE, 0xFFFF0000, 0x80808080, 0xFFFFFFFF},
    {0xFFFEFFFE, 0x12345678, 0x7F7F7F7F, 0x7FFF7FFF},
    {0xFFFEFFFE, 0x9ABCDEF0, 0x00010001, 0x7F7F7F7F},
    {0x0000FFFF, 0x00000000, 0x0000FFFF, 0x0000FFFF},
    {0x0000FFFF, 0xFFFFFFFF, 0xFFFF0000, 0x12345678},
    {0x0000FFFF, 0x80008000, 0x12345678, 0x00000000},
    {0x0000FFFF, 0x7FFF7FFF, 0x9ABCDEF0, 0x80008000},
    {0x0000FFFF, 0x80808080, 0x00000000, 0x80808080},
    {0x0000FFFF, 0x7F7F7F7F, 0xFFFFFFFF, 0x00010001},
    {0x0000FFFF, 0x00010001, 0x80008000, 0x0000FFFF},
    {0x0000FFFF, 0xFFFEFFFE, 0x7FFF7FFF, 0x12345678},
    {0x0000FFFF, 0x0000FFFF, 0x80808080, 0x00000000},
    {0x0000FFFF, 0xFFFF0000, 0x7F7F7F7F, 0x80008000},
    {0x0000FFFF, 0x12345678, 0x00010001, 0x80808080},
    {0x0000FFFF, 0x9ABCDEF0, 0xFFFEFFFE, 0x00010001},
    {0xFFFF0000, 0x00000000, 0xFFFF0000, 0xFFFF0000},
    {0xFFFF0000, 0xFFFFFFFF, 0x12345678, 0x9ABCDEF0},
    {0xFFFF0000, 0x80008000, 0x9ABCDEF0, 0xFFFFFFFF},
    {0xFFFF0000, 0x7FFF7FFF, 0x00000000, 0x7FFF7FFF},
    {0xFFFF0000, 0x80808080, 0xFFFFFFFF, 0x7F7F7F7F},
    {0xFFFF0000, 0x7F7F7F7F, 0x80008000, 0xFFFEFFFE},
    {0xFFFF0000, 0x00010001, 0x7FFF7FFF, 0xFFFF0000},
    {0xFFFF0000, 0xFFFEFFFE, 0x80808080, 0x9ABCDEF0},
    {0xFFFF0000, 0x0000FFFF, 0x7F7F7F7F, 0xFFFFFFFF},
    {0xFFFF0000, 0xFFFF0000, 0x00010001, 0x7FFF7FFF},
    {0xFFFF0000, 0x12345678, 0xFFFEFFFE, 0x7F7F7F7F},
    {0xFFFF0000, 0x9ABCDEF0, 0x0000FFFF, 0xFFFEFFFE},
    {0x12345678, 0x00000000, 0x12345678, 0x12345678},
    {0x12345678, 0xFFFFFFFF, 0x9ABCDEF0, 0x00000000},
    {0x12345678, 0x80008000, 0x00000000, 0x80008000},
    {0x12345678, 0x7FFF7FFF, 0xFFFFFFFF, 0x80808080},
    {0x12345678, 0x80808080, 0x80008000, 0x00010001},
    {0x12345678, 0x7F7F7F7F, 0x7FFF7FFF, 0x0000FFFF},
    {0x12345678, 0x00010001, 0x80808080, 0x12345678},
    {0x12345678, 0xFFFEFFFE, 0x7F7F7F7F, 0x00000000},
    {0x12345678, 0x0000FFFF, 0x00010001, 0x80008000},
    {0x12345678, 0xFFFF0000, 0xFFFEFFFE, 0x80808080},
    {0x12345678, 0x12345678, 0x0000FFFF, 0x00010001},
    {0x12345678, 0x9ABCDEF0, 0xFFFF0000, 0x0000FFFF},
    {0x9ABCDEF0, 0x00000000, 0x9ABCDEF0, 0x9ABCDEF0},
    {0x9ABCDEF0, 0xFFFFFFFF, 0x00000000, 0xFFFFFFFF},
    {0x9ABCDEF0, 0x80008000, 0xFFFFFFFF, 0x7FFF7FFF},
    {0x9ABCDEF0, 0x7FFF7FFF, 0x80008000, 0x7F7F7F7F},
    {0x9ABCDEF0, 0x80808080, 0x7FFF7FFF, 0xFFFEFFFE},
    {0x9ABCDEF0, 0x7F7F7F7F, 0x80808080, 0xFFFF0000},
    {0x9ABCDEF0, 0x00010001, 0x7F7F7F7F, 0x9ABCDEF0},
    {0x9ABCDEF0, 0xFFFEFFFE, 0x00010001, 0xFFFFFFFF},
    {0x9ABCDEF0, 0x0000FFFF, 0xFFFEFFFE, 0x7FFF7FFF},
    {0x9ABCDEF0, 0xFFFF0000, 0x0000FFFF, 0x7F7F7F7F},
    {0x9ABCDEF0, 0x12345678, 0xFFFF0000, 0xFFFEFFFE},
    {0x9ABCDEF0, 0x9ABCDEF0, 0x12345678, 0xFFFF0000},
    {0x51A69803, 0x9AC0DD86, 0x9293972D, 0x3F8E8EA8},
    {0x31EB21E7, 0xC470B61A, 0xE7408EB1, 0xA2D9B85C},
    {0x41EDF80B, 0x9F6BEDEE, 0x91F4DC75, 0xBD21C350},
    {0x5DC7BE6F, 0x2E4AD902, 0x99E4C479, 0x63262384},
    {0xEF695913, 0x11210B56, 0x6106CABD, 0xAB038CF8},
    {0x19FFEBF7, 0x919158EA, 0x3917B341, 0x1567F3AC},
    {0x8998DB1B, 0x8621D5BE, 0x66DE8205, 0xD0068BA0},
    {0x0B05CA7F, 0xE0CFD5D2, 0x57B07B09, 0x054BC8D4},
    {0x50009E23, 0xFCE3ED26, 0x0D35224D, 0x6D515F48},
    {0x838F7A07, 0x0005EFBA, 0x036A3BD1, 0x941242FC},
    {0x92A8C22B, 0xE290F18E, 0x14E7CB95, 0x88DEA7F0},
    {0x4D171A8F, 0xF32746A2, 0x21641599, 0xEB100224},
    {0xC29D6733, 0xE98682F6, 0x7A779DDD, 0x87FD0598},
    {0x805ACC17, 0xDC9B7A8A, 0x5AA12861, 0xFE2DA64C},
    {0x926EAD3B, 0xAFD6415E, 0xEA89B925, 0x19CF1840},
    {0x6DDCAE9F, 0xCBBE2B72, 0x98889429, 0xDE67CF74},
    {0x26B0B443, 0x35C5CCC6, 0xC6673D6D, 0x71CB7FE8},
    {0x9662E227, 0x5B5EF95A, 0x116578F1, 0x5C4F1D9C},
    {0x567B9C4B, 0x244EC52E, 0xB87D4AB5, 0xD23CDC90},
    {0xB37786AF, 0x20418442, 0xE4E6F6B9, 0xFA8830C4},
    {0xFBEB8553, 0xE39ECA96, 0xD8DD00FD, 0x66C1CE38},
    {0xCFE8BC37, 0xE79D6C2A, 0x48A02D81, 0x304BA8EC},
    {0x54A08F5B, 0x81977CFE, 0x61BB8045, 0x6ECCF4E0},
    {0x7048A2BF, 0xC59E5112, 0x44883D49, 0xFBE62614},
    {0x723EDA63, 0x684E7C66, 0xF3F1E88D, 0xB824F088},
    {0xCB6D5A47, 0xF3E3D2FA, 0xFF7A4611, 0xC538483C},
    {0xBAEE866B, 0xE48D68CE, 0x6B7D59D5, 0x69646130},
    {0x12F102CF, 0x800191E2, 0x9BB567D9, 0x9036AF64},
    {0x79DBB373, 0x7C51E236, 0x43FEF41D, 0x1C79E6D8},
    {0xCBB1BC57, 0xC9FF2DCA, 0xA35CC2A1, 0x7F69FB8C},
    {0x7FB6817B, 0x154D889E, 0x8D3BD765, 0x49282180},
    {0x3651A6DF, 0xD2D846B2, 0x04F77669, 0xA66ECCB4},
    {0xD3331083, 0xEB65FC06, 0x6F9D23AD, 0xFF85B128},
    {0xC7B6E267, 0x5AFC7C9A, 0x9FF0A331, 0x2C75C2DC},
    {0x7189808B, 0x5734DC6E, 0x40AFF8F5, 0xF27D35D0},
    {0xB18B8EEF, 0xD0CF6F82, 0x611768F9, 0xBEC37E04},
    {0x1EF5F193, 0x6487C9D6, 0x27A5773D, 0xD24D4F78},
    {0x7ABDCC77, 0x0F28BF6A, 0xEF1EE7C1, 0x53309E2C},
    {0x4738839B, 0x38E0643E, 0x51D2BE85, 0xF7089E20},
    {0xA7FFBAFF, 0xEBD40C52, 0xE71E3F89, 0x3AA9C354},
    {0xEE1556A3, 0x49F44BA6, 0xB730EECD, 0x5B15C1C8},
    {0x74477A87, 0x9610F63A, 0xA9109051, 0x83AF8D7C},
    {0xAFD48AAB, 0x642D200E, 0x6EDD2815, 0xE5AF5A70},
    {0x994F2B0F, 0xC5131D22, 0xB454FA19, 0xACD69CA4},
    {0xD1C23FB3, 0x81288176, 0x93988A5D, 0x05640818},
    {0x2814EC97, 0xB682210A, 0x942E9CE1, 0xA74790CC},
    {0x62AE95BB, 0x6E380FDE, 0xB84835A5, 0x9A966AC0},
    {0x715ADF1F, 0xFCF9A1F2, 0x5C4498A9, 0x293F09F4},
    {0x6B6DACC3, 0x42E16B46, 0xEC7549ED, 0x31FD2268},
    {0xFE2722A7, 0x1E893FDA, 0xB5220D71, 0x508DA81C},
    {0x2F57A4CB, 0xA75E33AE, 0x50CCE735, 0x8F22CF10},
    {0x9843D72F, 0x03349AC2, 0x78B61B39, 0x95180B44},
    {0x7CC89DD3, 0xEB1C0916, 0x3BA02D7D, 0x86E610B8},
    {0x62BF1CB7, 0x337352AA, 0xDED3E201, 0x0B56D36C},
    {0x0DA0B7DB, 0xEB3C8B7E, 0xED643CC5, 0x29F98760},
    {0x026B133F, 0xE6B10792, 0x39B281C9, 0xF6D6A094},
    {0xF7C412E3, 0xC9155AE6, 0xD532350D, 0x3F63D308},
    {0xD65DDAC7, 0xE1CD597A, 0x426D1A91, 0xACB812BC},
    {0x2D9ACEEB, 0x70B0174E, 0x65473655, 0x0EFF93B0},
    {0x4071934F, 0x259BE862, 0xF582CC59, 0xC62FC9E4},
    {0x0E910BF3, 0xEF4A60B6, 0x7784609D, 0x7BFB6958},
    {0xFDC45CD7, 0x6D64544A, 0xFF56B721, 0xA306660C},
    {0x0796E9FB, 0x99D5D71E, 0x41EED3E5, 0x6F59F400},
    {0x8F38575F, 0x7D623D32, 0xB8AFFAE9, 0x3C188734},
    };
    struct Case { const char* name; uint32_t opcode; bool wide; uint64_t digest; };
    const Case cases[] = {
        {"umaal", 0xE0476594, true, 0xE8C957F2E60C3933ULL},
        {"smlad", 0xE7006514, false, 0xF797B8E4C4409724ULL},
        {"smladx", 0xE7006534, false, 0x5ADB9F41D66ACFFCULL},
        {"smlsd", 0xE7006554, false, 0x77A3E9FD16F1A212ULL},
        {"smlsdx", 0xE7006574, false, 0x424CBA7B9803DCCEULL},
        {"smuad", 0xE700F514, false, 0x172E4EAB15CEE053ULL},
        {"smuadx", 0xE700F534, false, 0x7C2C7C1809C946EDULL},
        {"smusd", 0xE700F554, false, 0xDC7199A3BCE52209ULL},
        {"smusdx", 0xE700F574, false, 0x6BE7E274218D12A3ULL},
        {"smlald", 0xE7476514, true, 0xB9D4E958BBB370A6ULL},
        {"smlaldx", 0xE7476534, true, 0x2120430BDBA33B27ULL},
        {"smlsld", 0xE7476554, true, 0xAF46C839B0815D48ULL},
        {"smlsldx", 0xE7476574, true, 0x5C1AE37851B89131ULL},
        {"smmla", 0xE7506514, false, 0x04712FEAC9877A4BULL},
        {"smmlar", 0xE7506534, false, 0x0C85717CB9F048ADULL},
        {"smmls", 0xE75065D4, false, 0x9E688489F2C1AA8FULL},
        {"smmlsr", 0xE75065F4, false, 0x4516B5A49AF4FD28ULL},
        {"smmul", 0xE750F514, false, 0x6E20DFBE936C2128ULL},
        {"smmulr", 0xE750F534, false, 0xFF54D21450CADA5EULL},
        {"usad8", 0xE780F514, false, 0x61664CE143B294BAULL},
        {"usada8", 0xE7806514, false, 0x80574B7FE06BEBFDULL},
    };
    int system = Settings::systemType;
    Settings::systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        for (const auto& test : cases) for (unsigned variant = 0; variant < (test.wide ? 2U : 4U); ++variant) {
            unsigned dest = variant == 0 ? 0 : variant + 3; // r0/r4/r5/r6 alias cases
            unsigned lo = variant == 0 ? 6 : 7, hi = variant == 0 ? 7 : 6;
            uint32_t opcode = test.opcode;
            if (test.wide) opcode = (opcode & ~0xFF000U) | (lo << 12) | (hi << 16);
            else opcode |= dest << 16;
            uint64_t digest = 14695981039346656037ULL;
            for (const auto& input : inputs) for (uint32_t flags : {0U, 0xF80F0000U, 0xF00F0000U}) {
                core.memory.write<uint32_t>(id, code, opcode);
                cpu.debugWriteRegister("cpsr", flags | 0xD3);
                cpu.debugWriteRegister("r0", 0xDEADBEEF);
                cpu.debugWriteRegister("r4", input[0]);
                cpu.debugWriteRegister("r5", input[1]);
                cpu.debugWriteRegister("r" + std::to_string(test.wide ? lo : 6), input[2]);
                cpu.debugWriteRegister("r" + std::to_string(test.wide ? hi : 7), input[3]);
                cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "Media multiply did not step");
                if (id == ARM9) {
                    check(cpu.debugPc() == 4 && cpu.debugReadRegister("lr") == code + 4 &&
                          cpu.debugReadRegister("spsr") == (flags | 0xD3), "ARM9 accepted ARMv6 multiplication");
                    check(cpu.debugReadRegister("r0") == 0xDEADBEEF &&
                          cpu.debugReadRegister("r4") == input[0] && cpu.debugReadRegister("r5") == input[1],
                          "ARM9 undefined multiply changed operands");
                    continue;
                }
                check(cpu.debugPc() == code + 4, "Media multiply branched");
                uint32_t rd = test.wide ? cpu.debugReadRegister("r0") : cpu.debugReadRegister("r" + std::to_string(dest));
                uint32_t low = test.wide ? cpu.debugReadRegister("r" + std::to_string(lo)) : input[2];
                uint32_t high = test.wide ? cpu.debugReadRegister("r" + std::to_string(hi)) : input[3];
                uint32_t words[] = {rd, low, high, cpu.cpsr & ~0xD3U};
                check((cpu.cpsr & 0xD3U) == 0xD3, "Media multiply changed CPU mode");
                for (uint32_t word : words) { digest ^= word; digest *= 1099511628211ULL; }
                if (test.wide || dest != 4) check(cpu.debugReadRegister("r4") == input[0], "Multiply changed Rm");
                if (test.wide || dest != 5) check(cpu.debugReadRegister("r5") == input[1], "Multiply changed Rs");
                if (!test.wide && dest != 6) check(cpu.debugReadRegister("r6") == input[2], "Multiply changed Ra");
                if (!test.wide) check(cpu.debugReadRegister("r7") == input[3], "Multiply changed unrelated register");
            }
            if (id != ARM9 && digest != test.digest)
                throw std::runtime_error(std::string("Media multiply mismatch: ") + test.name +
                    " core " + std::to_string(i) + " variant " + std::to_string(variant));
        }
        for (const auto& test : cases) {
            core.memory.write<uint32_t>(id, code, test.opcode & 0x0FFFFFFF); // EQ with Z clear
            cpu.debugWriteRegister("cpsr", 0xD3);
            for (unsigned r = 0; r < 8; ++r) cpu.debugWriteRegister("r" + std::to_string(r), 0x12340000 + r);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4 && cpu.cpsr == 0xD3,
                  "Condition-failed media multiply executed");
            for (unsigned r = 0; r < 8; ++r)
                check(cpu.debugReadRegister("r" + std::to_string(r)) == 0x12340000 + r,
                      "Condition-failed media multiply changed a register");
        }
        cpu.halt(0xFF);
    }
    Settings::systemType = system;
    session.start(true);
}

static void testControlAndVfpTransfers(ScriptSession& session) {
    int system = Settings::systemType;
    Settings::systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, target = code + 0x100;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        auto execute = [&](uint32_t opcode, uint32_t status) {
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Control/VFP instruction did not step");
        };
        for (bool thumbTarget : {false, true}) for (bool taken : {false, true}) {
            const uint32_t status = 0xA80F00D3;
            core.memory.write<uint32_t>(id, target, 0xE3A0302A); // mov r3,#42
            if (thumbTarget) core.memory.write<uint16_t>(id, target, 0x232A); // movs r3,#42
            cpu.debugWriteRegister("r1", target | (thumbTarget ? 1 : 0));
            cpu.debugWriteRegister("lr", 0xDEADBEEF);
            execute(taken ? 0xE12FFF21 : 0x012FFF21, status); // BXJ r1 / BXJEQ r1
            if (!taken) {
                check(cpu.debugPc() == code + 4 && cpu.cpsr == status && cpu.debugReadRegister("lr") == 0xDEADBEEF,
                      "Condition-failed BXJ changed state");
            } else if (id == ARM9) {
                check(cpu.debugPc() == 4 && cpu.debugReadRegister("spsr") == status &&
                      cpu.debugReadRegister("lr") == code + 4, "ARM9 accepted BXJ");
            } else {
                check(cpu.debugPc() == target && cpu.cpsr == (status | (thumbTarget ? 0x20 : 0)) &&
                      cpu.debugReadRegister("lr") == 0xDEADBEEF, "BXJ fallback corrupted branch state");
                check(session.advance(id) == "step" && cpu.debugReadRegister("r3") == 42,
                      "BXJ did not refill the target pipeline");
            }
        }
        // DDI 0100I A4.1.16/A7.1.24: CPS is ignored in User mode, in both states.
        for (bool thumb : {false, true}) for (bool user : {false, true})
        for (bool disable : {false, true}) for (unsigned mask = 1; mask < 8; ++mask) {
            if (id == ARM9 && !thumb) continue; // ARM9 reserved decoder audited separately.
            uint32_t opcode = thumb ? 0xB660 | (disable ? 0x10 : 0) | mask :
                0xF1080000 | (disable ? BIT(18) : 0) | (mask << 6);
            uint32_t status = 0xA80F0000 | (user ? 0x10 : 0x13) | (thumb ? 0x20 : 0) |
                (disable ? 0 : 0x1C0);
            execute(opcode, status);
            if (id == ARM9) {
                check(cpu.debugPc() == 4 && cpu.debugReadRegister("spsr") == status &&
                      cpu.debugReadRegister("lr") == code + 2, "ARM9 accepted Thumb CPS");
            } else {
                uint32_t expected = user ? status : disable ? status | (mask << 6) : status & ~(mask << 6);
                if (cpu.cpsr != expected || cpu.debugPc() != code + (thumb ? 2 : 4))
                    throw std::runtime_error("CPS state mismatch: opcode " + std::to_string(opcode) +
                        " status " + std::to_string(status) + " actual " + std::to_string(cpu.cpsr) +
                        " expected " + std::to_string(expected) + " pc " + std::to_string(cpu.debugPc()));
            }
        }
        if (id != ARM9) {
            const uint32_t status = 0xA80F00D3;
            cpu.debugWriteRegister("r0", BIT(30));
            core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
            execute(0xEEE80A10, status); // FMXR FPEXC,r0
            // The same four payload pairs and all D registers as insn_vfp.c.
            const uint32_t pairs[][2] = {{0x12345678,0x9ABCDEF0},{0,0xFFFFFFFF},
                                         {0xFFFFFFFF,0},{0x80000000,0x7FFFFFFF}};
            for (unsigned d = 0; d < 16; ++d) for (const auto& pair : pairs) {
                cpu.debugWriteRegister("r1", pair[0]);
                cpu.debugWriteRegister("r2", pair[1]);
                execute(0xEE001B10 | (d << 16), status); // FMDLR Dn,r1
                execute(0xEE202B10 | (d << 16), status); // FMDHR Dn,r2
                execute(0xEE103B10 | (d << 16), status); // FMRDL r3,Dn
                execute(0xEE304B10 | (d << 16), status); // FMRDH r4,Dn
                check(cpu.debugReadRegister("r3") == pair[0] && cpu.debugReadRegister("r4") == pair[1] &&
                      cpu.cpsr == status, "VFP half transfer lost bits or changed flags");
                execute(0xEC576B10 | d, status); // FMRRD r6,r7,Dn (independent decoder)
                check(cpu.debugReadRegister("r6") == pair[0] && cpu.debugReadRegister("r7") == pair[1],
                      "VFP half transfers disagree with double-register transfer");
                // A condition-failed write must leave the D register untouched.
                cpu.debugWriteRegister("r1", ~pair[0]);
                execute(0x0E001B10 | (d << 16), status);
                execute(0xEE103B10 | (d << 16), status);
                check(cpu.debugReadRegister("r3") == pair[0], "Condition-failed VFP write executed");
            }
            for (bool enabled : {false, true}) {
                cpu.debugWriteRegister("r0", enabled ? BIT(30) : 0);
                execute(0xEEE80A10, status);
                for (uint32_t opcode : {0xEE001B10U,0xEE201B10U,0xEE101B10U,0xEE301B10U}) {
                    cpu.debugWriteRegister("r1", 0x12345678);
                    // Invalid N bit must trap even when VFP is enabled.
                    execute(enabled ? opcode | 0x80 : opcode, status);
                    check(cpu.debugPc() == 4 && cpu.debugReadRegister("lr") == code + 4 &&
                          cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("r1") == 0x12345678,
                          "Invalid/disabled VFP half transfer did not trap cleanly");
                }
            }
        }
        cpu.halt(0xFF);
    }
    Settings::systemType = system;
    session.start(true);
}

// DDI 0360F 3.4.14-17, 5.9-10: translation faults, DFSR/IFSR and FAR.
static void testAlignmentFaults(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060FF8;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        // Byte-exact U=1 controls require Normal memory: MMU-off data has
        // Strongly Ordered attributes on MPCore (DDI0360F 3.4.23/5.2.1).
        const uint32_t table = 0x20000000;
        core.memory.write<uint32_t>(id,table,0x00000C0E);
        core.memory.write<uint32_t>(id,table+0x200*4,0x20000C0E);
        core.memory.write<uint32_t>(id,table+0xFFF*4,0xFFF00C0E);
        cp.writeReg(id,2,0,0,table); cp.writeReg(id,2,0,2,0); cp.writeReg(id,3,0,0,1);
        cp.mmuInvalidate(id);
        for (bool high : {false, true})
        for (bool unaligned : {false, true})
        for (bool strict : {false, true})
        for (bool thumb : {false, true})
        for (bool write : {false, true})
        for (unsigned size : {1U, 2U, 4U, 8U})
        for (unsigned off = 0; off < 8; ++off) {
            if (thumb && size == 8) continue;
            // Legacy A=U=0 data layout is outside this strict-alignment test.
            if (!strict && !unaligned && off % size) continue;
            uint32_t address = data + off;
            uint32_t opcode;
            if (thumb) opcode = size == 1 ? (write ? 0x7010 : 0x7810) :
                size == 2 ? (write ? 0x8010 : 0x8810) : (write ? 0x6010 : 0x6810);
            else opcode = size == 1 ? (write ? 0xE5C20000 : 0xE5D20000) :
                size == 2 ? (write ? 0xE1C200B0 : 0xE1D200B0) :
                size == 4 ? (write ? 0xE5820000 : 0xE5920000) : (write ? 0xE1C200F0 : 0xE1C200D0);
            bool fault = size == 8 ? ((strict || unaligned) && (address % (unaligned ? 4 : 8))) :
                (strict && address % size);
            for (unsigned n = 0; n < 24; ++n) core.memory.write<uint8_t>(id, data + n, n + 1);
            core.memory.write<uint32_t>(id, code, opcode);
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23) | (high ? BIT(13) : 0) |
                (strict ? BIT(1) : 0) | (unaligned ? BIT(22) : 0));
            cp.writeReg(id, 5, 0, 0, 0xD);
            cp.writeReg(id, 6, 0, 0, 0xCAFEBABE);
            cp.writeReg(id, 6, 0, 1, 0xFA5EFA5E);
            cp.writeReg(id, 5, 0, 1, 0x140F);
            uint32_t status = 0xA0000053 | (thumb ? BIT(5) : 0);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x11223344);
            cpu.debugWriteRegister("r2", address);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Alignment instruction did not execute");
            if (fault) {
                check(cpu.debugPc() == (high ? 0xFFFF0010U : 0x10U), "Alignment fault selected wrong vector");
                check(cp.readReg(id, 5, 0, 0) == (1U | (write ? BIT(11) : 0)) &&
                      cp.readReg(id, 6, 0, 0) == address && cp.readReg(id, 6, 0, 1) == code + (thumb ? 4 : 8),
                      "Alignment fault status/address/WFAR incorrect");
                check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8 &&
                      cpu.cpsr == ((status & ~0x3FU) | 0x197), "Alignment abort state incorrect");
                check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x11223344,
                      "Alignment abort partially changed destination registers");
            } else {
                check(cpu.debugPc() == code + (thumb ? 2 : 4) && cp.readReg(id, 5, 0, 0) == 0xD &&
                      cp.readReg(id, 6, 0, 0) == 0xCAFEBABE && cp.readReg(id, 6, 0, 1) == 0xFA5EFA5E,
                      "Permitted alignment raised/changed fault state");
                if (!write) {
                    uint32_t expected = 0;
                    for (unsigned n = 0; n < std::min(size, 4U); ++n) expected |= (off + n + 1) << (8*n);
                    check(cpu.debugReadRegister("r0") == expected, "Permitted load used wrong bytes");
                }
            }
            check(cpu.debugReadRegister("r2") == address && cp.readReg(id, 5, 0, 1) == 0x100F,
                  "Alignment access corrupted base or instruction fault state");
            for (unsigned n = 0; n < 24; ++n) {
                uint8_t expected = n + 1;
                if (!fault && write && n >= off && n < off + size) {
                    unsigned byte = n - off;
                    expected = (byte < 4 ? 0xAABBCCDD : 0x11223344) >> (8 * (byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "Alignment access partially wrote or overran memory");
            }
        }
        // Pre/post-indexed scalar and doubleword aborts preserve the old base.
        for (uint32_t opcode : {0xE5B20004U, 0xE5A20004U, 0xE4920004U, 0xE4820004U,
                                0xE1E200D4U, 0xE1E200F4U, 0xE0C200D4U, 0xE0C200F4U}) {
            bool pre = opcode & BIT(24);
            uint32_t address = data + 1, base = pre ? address - 4 : address;
            cp.writeReg(id, 1, 0, 0, BIT(1));
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x11223344);
            cpu.debugWriteRegister("r2", base);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10 &&
                  cpu.debugReadRegister("r2") == base && cp.readReg(id, 6, 0, 0) == address,
                  "Alignment abort committed pre/post-index writeback");
        }
        // A misaligned address must fault before even an invalid translation.
        core.memory.write<uint32_t>(id, 0x20000000 + 0x500 * 4, 0);
        cp.writeReg(id, 2, 0, 0, 0x20000000);
        cp.writeReg(id, 1, 0, 0, BIT(23) | BIT(1) | BIT(0));
        cp.mmuInvalidate(id);
        for (bool write : {false, true}) for (unsigned off : {0U, 1U, 3U}) {
            bool caught = false;
            try {
                if (write) cp.write<uint32_t>(id, 0x50000000 + off, 0xDEADBEEF);
                else cp.read<uint32_t>(id, 0x50000000 + off);
            } catch (const ArmMemoryFault& fault) {
                caught = true;
                check(fault.status == (off ? 1U : 5U) && fault.address == 0x50000000 + off && fault.write == write,
                      "Alignment/translation fault priority incorrect");
            }
            check(caught, "Invalid access did not fault");
        }
        cp.writeReg(id, 1, 0, 0, 0);
        cpu.halt(0xFF);
    }
    cp.writeReg(ARM9, 1, 0, 0, BIT(1));
    check(!(cp.readReg(ARM9, 1, 0, 0) & BIT(1)), "ARM946 accepted reserved alignment-control bit");
    session.systemType = originalSystem;
    session.start(true);
}

static void testExclusiveAlignment(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000;
    const uint32_t loads[] = {0xE1D20F9F, 0xE1F20F9F, 0xE1920F9F, 0xE1B20F9F};
    const uint32_t stores[] = {0xE1C23F90, 0xE1E23F90, 0xE1823F90, 0xE1A23F90};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        auto execute = [&](uint32_t opcode) {
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Exclusive alignment instruction did not execute");
        };
        for (unsigned mode = 0; mode < 4; ++mode)
        for (unsigned kind = 0; kind < 4; ++kind)
        for (unsigned off = 0; off < 8; ++off)
        for (bool store : {false, true})
        for (bool held : {false, true}) {
            unsigned size = 1U << kind;
            if (!mode && off % size) continue; // Architecturally unpredictable legacy case.
            if (!store && held) continue;
            uint32_t address = data + off;
            bool fault = mode && off % size;
            cp.writeReg(id, 1, 0, 0, (mode & 1 ? BIT(1) : 0) | (mode & 2 ? BIT(22) : 0));
            cpu.debugWriteRegister("cpsr", 0xD3);
            for (unsigned n = 0; n < 24; ++n) core.memory.write<uint8_t>(id, data + n, n + 1);
            execute(0xF57FF01F); // CLREX
            if (held) {
                cpu.debugWriteRegister("r2", address & ~(size - 1));
                execute(loads[kind]); // A valid reservation; mismatched if the tested address is unaligned.
            }
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x11223344);
            cpu.debugWriteRegister("r2", address);
            cpu.debugWriteRegister("r3", 0x55667788);
            cp.writeReg(id, 5, 0, 0, 0xD);
            cp.writeReg(id, 6, 0, 0, 0xCAFEBABE);
            execute(store ? stores[kind] : loads[kind]);
            if (fault) {
                check(cpu.debugPc() == 0x10 && cp.readReg(id, 5, 0, 0) == (1U | (store ? BIT(11) : 0)) &&
                      cp.readReg(id, 6, 0, 0) == address, "Exclusive alignment abort status/address incorrect");
                check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x11223344 &&
                      cpu.debugReadRegister("r3") == 0x55667788, "Exclusive alignment fault changed a destination/status register");
                check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == code + 8,
                      "Exclusive alignment abort return state incorrect");
            } else {
                check(cpu.debugPc() == code + 4 && cp.readReg(id, 5, 0, 0) == 0xD,
                      "Aligned exclusive or byte exclusive incorrectly faulted");
                if (store && cpu.debugReadRegister("r3") != (held ? 0U : 1U))
                    throw std::runtime_error("Aligned STREX status incorrect: cpu=" + std::to_string(i) +
                        " mode=" + std::to_string(mode) + " kind=" + std::to_string(kind) +
                        " off=" + std::to_string(off) + " held=" + std::to_string(held) +
                        " status=" + std::to_string(cpu.debugReadRegister("r3")));
                if (!store) {
                    uint32_t expected = 0;
                    for (unsigned n = 0; n < std::min(size, 4U); ++n) expected |= (off + n + 1) << (n * 8);
                    check(cpu.debugReadRegister("r0") == expected, "Aligned LDREX value incorrect");
                }
            }
            for (unsigned n = 0; n < 24; ++n) {
                uint8_t expected = n + 1;
                if (store && held && !fault && n >= off && n < off + size) {
                    unsigned byte = n - off;
                    expected = (byte < 4 ? 0xAABBCCDD : 0x11223344) >> (8 * (byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "Exclusive alignment failure modified memory");
            }
            // Failed conditions must bypass alignment checks and preserve status.
            cpu.debugWriteRegister("cpsr", 0xD3); // Z clear.
            cpu.debugWriteRegister("r3", 0x55667788);
            cp.writeReg(id, 5, 0, 0, 0xD);
            execute((store ? stores[kind] : loads[kind]) & 0x0FFFFFFF);
            check(cpu.debugPc() == code + 4 && cpu.debugReadRegister("r3") == 0x55667788 &&
                  cp.readReg(id, 5, 0, 0) == 0xD, "Failed-condition exclusive performed alignment checking");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testRangeReadPermissions(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    const uint32_t table = 0x20080000, pages = 0x20090000, data = 0x20050000;
    const char* names[] = {"ARM11A", "ARM11B", "ARM11C", "ARM11D"};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (unsigned n = 0; n < 0x2000; ++n) mem.write<uint8_t>(ARM11A, data + n, uint8_t(n));
    mem.write<uint32_t>(ARM11A, table + 0x1000, pages | 1);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); core.arms[id].debugWriteRegister("cpsr", 0xD3);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        mem.write<uint32_t>(id, pages, data | 0x213); // XP small page: privileged RO, XN.
        mem.write<uint32_t>(id, pages + 4, (data + 0x1000) | 0x13); // Privileged RW, XN.
        mem.write<uint32_t>(id, pages + 8, 0);
        cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
        cp.writeReg(id, 5, 0, 0, 0x8AD); cp.writeReg(id, 6, 0, 0, 0xCAFEBABE);
        check(session.runString(std::string("rangeCpu = emu:getCPU('") + names[i] + "')"), "Could not select range-read CPU");
        check(session.runString("local s = rangeCpu:readRange(0x40000FFC, 8); assert(#s == 8); "
                               "for i = 1, 8 do assert(s:byte(i) == (i + 251) % 256) end"),
              "Range data read incorrectly applied execute-never permissions");
        bool xn = false;
        try { cp.getReadPtr(id, 0x40000000); }
        catch (const ArmMemoryFault& f) { xn = f.status == 15 && f.address == 0x40000000; }
        check(xn, "Instruction pointer lookup bypassed execute-never permission");
        check(session.runString("assert(not pcall(function() rangeCpu:readRange(0x40002000, 1) end))"),
              "Range read accepted an unmapped page");
        mem.write<uint32_t>(id, pages, data | 3); // XN, no access.
        cp.mmuInvalidate(id);
        check(session.runString("assert(not pcall(function() rangeCpu:readRange(0x40000000, 1) end))"),
              "Range read bypassed data access permissions");
        // Legacy small page: AP=3 for subpages 0,2,3, AP=0 for subpage 1.
        mem.write<uint32_t>(id, pages, data | 0xD32);
        cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(0));
        check(session.runString("assert(#rangeCpu:readRange(0x400003FC, 4) == 4); "
            "assert(not pcall(function() rangeCpu:readRange(0x400003FC, 8) end)); "
            "assert(#rangeCpu:readRange(0x40000800, 16) == 16)"),
            "Range read skipped legacy 1KB subpage permissions");
        check(cp.readReg(id, 5, 0, 0) == 0x8AD && cp.readReg(id, 6, 0, 0) == 0xCAFEBABE &&
              core.arms[id].cpsr == 0xD3, "Debugger range read changed guest fault or CPU state");
        cp.writeReg(id, 1, 0, 0, 0);
    }
    core.arms[ARM9].debugWriteRegister("cpsr", 0xD3);
    cp.writeReg(ARM9, 6, 0, 0, 0x20000000 | (19 << 1) | 1);
    cp.writeReg(ARM9, 5, 0, 2, 3); cp.writeReg(ARM9, 5, 0, 3, 0);
    cp.writeReg(ARM9, 1, 0, 0, 1);
    check(session.runString("rangeCpu = emu:getCPU('ARM9'); "
        "assert(rangeCpu:readRange(0x20050000, 4) == string.char(0, 1, 2, 3))"),
        "ARM9 range data read used instruction MPU permissions");
    cp.writeReg(ARM9, 5, 0, 2, 0); cp.writeReg(ARM9, 5, 0, 3, 3);
    check(cp.getReadPtr(ARM9, data) != nullptr, "ARM9 instruction MPU setup failed");
    check(session.runString("assert(not pcall(function() rangeCpu:readRange(0x20050000, 4) end))"),
          "ARM9 range read bypassed data MPU permissions");
    cp.writeReg(ARM9, 1, 0, 0, 0);
    session.resetScripts(); session.systemType = originalSystem; session.start(true);
}

// ARMv6/MPCore monitor results documented in 3ds-instruction-test's
// REFERENCES.md, EXCL_MONITOR and EXCL_PROBES. These expected statuses are
// hardware-reported/architectural cases, not a fresh run on physical hardware.
static void testExclusiveMonitors(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    const uint32_t code = 0x20030000, data = 0x20060000, table = 0x20080000;
    const uint32_t loads[] = {0xE1D20F9F, 0xE1F20F9F, 0xE1920F9F, 0xE1B20F9F};
    const uint32_t stores[] = {0xE1C23F90, 0xE1E23F90, 0xE1823F90, 0xE1A23F90};
    const uint32_t plainStores[] = {0xE5C20000, 0xE1C200B0, 0xE5820000, 0xE1C200F0};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        cp.writeReg(CpuId(i), 1, 0, 0, BIT(22));
        if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
    }
    auto execute = [&](CpuId id, uint32_t opcode) {
        auto& cpu = core.arms[id];
        mem.write<uint32_t>(id, code + 16 * id, opcode);
        cpu.debugWriteRegister("pc", code + 16 * id);
        cpu.unhalt(0xFF);
        check(session.advance(id) == "step" && cpu.debugPc() == code + 16 * id + 4,
              "Exclusive monitor instruction did not complete");
        cpu.halt(0xFF);
    };
    auto seed = [&]() {
        for (unsigned n = 0; n < 24; ++n) mem.write<uint8_t>(ARM11A, data + n, 0x40 + n);
    };
    auto reserve = [&](CpuId id, unsigned kind, uint32_t address) {
        core.arms[id].debugWriteRegister("r2", address);
        execute(id, loads[kind]);
    };
    auto store = [&](CpuId id, unsigned kind, uint32_t address, unsigned status) {
        auto& cpu = core.arms[id];
        cpu.debugWriteRegister("r0", 0xAABBCCDD); cpu.debugWriteRegister("r1", 0x11223344);
        cpu.debugWriteRegister("r2", address); cpu.debugWriteRegister("r3", 0xDEADBEEF);
        execute(id, stores[kind]);
        check(cpu.debugReadRegister("r3") == status, "Exclusive monitor status incorrect");
    };
    struct Range { unsigned load, loadOffset, store, storeOffset, status; };
    const Range ranges[] = {
        {0,0,0,0,0}, {1,0,1,0,0}, {2,0,2,0,0}, {3,0,3,0,0},
        {0,0,2,0,1}, {1,0,2,0,1}, {2,0,3,0,1}, {1,2,0,0,1},
        {2,0,0,0,0}, {2,0,0,1,0}, {2,0,0,2,0}, {2,0,0,3,0},
        {2,0,1,2,0}, {3,0,2,4,0}, {3,0,1,6,0}, {3,0,0,7,0},
        {2,0,0,4,1}, {2,0,2,8,1}, {2,8,2,0,1}, {3,0,3,8,1}
    };
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        for (uint32_t flags : {0xD3U, 0xA80F00D3U}) {
            cpu.debugWriteRegister("cpsr", flags);
            for (const auto& c : ranges) {
                seed(); reserve(id, c.load, data + c.loadOffset);
                store(id, c.store, data + c.storeOffset, c.status);
                check(cpu.cpsr == flags, "Exclusive instruction changed condition/Q/GE flags");
                for (unsigned n = 0; n < 24; ++n) {
                    uint8_t expected = 0x40 + n;
                    if (!c.status && n >= c.storeOffset && n < c.storeOffset + (1U << c.store)) {
                        unsigned byte = n - c.storeOffset;
                        expected = (byte < 4 ? 0xAABBCCDD : 0x11223344) >> (8 * (byte & 3));
                    }
                    check(mem.read<uint8_t>(id, data + n) == expected, "Exclusive store range/guard bytes incorrect");
                }
                // Both success and address/size failure consume the reservation.
                store(id, c.load, data + c.loadOffset, 1);
            }
            // A same-CPU ordinary store changes memory without losing the tag.
            for (unsigned kind = 0; kind < 4; ++kind) {
                seed(); reserve(id, 3, data);
                cpu.debugWriteRegister("r0", 0x55667788); cpu.debugWriteRegister("r1", 0x99AABBCC);
                cpu.debugWriteRegister("r2", data); execute(id, plainStores[kind]);
                store(id, 3, data, 0);
                check(mem.read<uint32_t>(id, data) == 0xAABBCCDD &&
                      mem.read<uint32_t>(id, data + 4) == 0x11223344,
                      "Ordinary STR incorrectly cleared its CPU's reservation");
            }
            seed(); reserve(id, 2, data); execute(id, 0xF57FF01F); store(id, 2, data, 1);
            reserve(id, 2, data); reserve(id, 2, data + 8); store(id, 2, data, 1);
            reserve(id, 2, data); cpu.debugWriteRegister("r2", data + 8);
            // EQ fails with Z clear: no monitor lookup or consumption.
            execute(id, stores[2] & 0x0FFFFFFF); store(id, 2, data, 0);
            reserve(id, 2, data); execute(id, 0xE5924000); store(id, 2, data, 0); // Ordinary LDR.
        }
        // Different VAs, including FCSE, must identify the same physical tag.
        mem.write<uint32_t>(id, table + 0x800, 0x20000C02);
        mem.write<uint32_t>(id, table + 0x1000, 0x20000C02);
        mem.write<uint32_t>(id, table + 0x1400, 0x20000C02);
        mem.write<uint32_t>(id, table + 0x1018, 0x20000C02);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0);
        cp.writeReg(id, 3, 0, 0, 1); cp.mmuInvalidate(id);
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(22) | BIT(23));
        seed(); reserve(id, 2, 0x40060000); store(id, 2, 0x50060000, 0);
        cp.writeReg(id, 13, 0, 0, 0x40000000);
        reserve(id, 2, 0x00660000); store(id, 2, 0x50060000, 0);
        cp.writeReg(id, 13, 0, 0, 0);
        seed(); reserve(id, 2, 0x40060000);
        mem.write<uint32_t>(id, 0x20160000, mem.read<uint32_t>(id, data));
        mem.write<uint32_t>(id, table + 0x1000, 0x20100C02); cp.mmuInvalidate(id);
        store(id, 2, 0x40060000, 1); // Same VA and bytes, different physical location.
        check(mem.read<uint32_t>(id, data) == 0x43424140 &&
              mem.read<uint32_t>(id, 0x20160000) == 0x43424140, "Remapped STREX modified either physical location");
        cp.writeReg(id, 1, 0, 0, BIT(22));
    }
    // Coherent shared WBWA aliases; all ordered pairs of the four ARM11 CPUs.
    mem.write<uint32_t>(ARM11A, 0x17E00000, 0x1FFF);
    mem.write<uint32_t>(ARM11A, table + 0x1000, 0x20011C0E);
    mem.write<uint32_t>(ARM11A, table + 0x1400, 0x20011C0E);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 1, 0x2F);
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(2) | BIT(22) | BIT(23));
        core.arms[id].debugWriteRegister("cpsr", 0xD3);
    }
    struct PeerStore { unsigned kind, offset, status; };
    const PeerStore peerStores[] = {{0,0,1}, {0,3,1}, {0,4,1}, {1,2,1}, {1,4,1}, {2,0,1}, {2,4,1}, {3,0,1}, {3,8,1}};
    for (int i = ARM11A; i < ARM9; ++i) for (int j = ARM11A; j < ARM9; ++j) {
        if (i == j) continue;
        CpuId id = CpuId(i), peer = CpuId(j); auto& other = core.arms[peer];
        for (const auto& c : peerStores) for (bool aba : {false, true}) {
            seed(); reserve(id, 2, 0x40060000);
            other.debugWriteRegister("r2", 0x50060000 + c.offset);
            uint32_t low = mem.read<uint32_t>(peer, data + c.offset);
            uint32_t high = mem.read<uint32_t>(peer, data + c.offset + 4);
            if (aba) {
                other.debugWriteRegister("r0", ~low); other.debugWriteRegister("r1", ~high);
                execute(peer, plainStores[c.kind]);
            }
            other.debugWriteRegister("r0", low); other.debugWriteRegister("r1", high);
            execute(peer, plainStores[c.kind]); // Even an identical-value write invalidates.
            store(id, 2, 0x40060000, c.status);
        }
        seed(); reserve(id, 3, 0x40060000); reserve(peer, 2, 0x50060004);
        store(peer, 2, 0x50060004, 0); store(id, 3, 0x40060000, 1);
        reserve(id, 2, 0x40060000); reserve(peer, 2, 0x50060020);
        store(peer, 2, 0x50060020, 0); store(id, 2, 0x40060000, 0);
    }
    // Explicit cache invalidation clears tags independently of diagnostics.
    // Cleaning, I-cache operations, barriers and a different D-cache line do not.
    struct Maintenance { unsigned cm, cp, offset, status; };
    const Maintenance maintenance[] = {
        {6,0,0,1}, {7,0,0,1}, {14,0,0,1}, {10,0,0,0},
        {6,1,0,1}, {6,1,31,1}, {6,1,32,0},
        {14,1,0,1}, {14,1,31,1}, {14,1,32,0},
        {10,1,0,0}, {10,1,31,0}, {10,1,32,0},
        {5,0,0,0}, {5,1,0,0}, {5,4,0,0}, {10,4,0,0}, {10,5,0,0}
    };
    for (int i = ARM11A; i < ARM9; ++i) for (bool diagnostics : {false, true}) {
        CpuId id = CpuId(i); core.setCacheDiagnostics(diagnostics);
        for (const auto& c : maintenance) {
            seed(); reserve(id, 2, 0x40060000);
            core.arms[id].debugWriteRegister("r0", 0x50060000 + c.offset);
            execute(id, 0xEE070F10 | (c.cp << 5) | c.cm); // MCR p15,0,r0,c7,cM,opc2.
            store(id, 2, 0x40060000, c.status);
        }
    }
    core.setCacheDiagnostics(false);
    // STREX must issue no hidden read, nor any data access when its tag fails.
    for (int i = ARM11A; i < ARM9; ++i) cp.writeReg(CpuId(i), 1, 0, 0, BIT(22));
    check(session.runString("exclReads = 0; exclWrites = 0; "
        "emu:getCPU('ARM11A'):setRangeWatchpoint(function(info) "
        "if info.accessType == C.WATCHPOINT_TYPE.READ then exclReads = exclReads + 1 "
        "else exclWrites = exclWrites + 1 end end, 0x20060000, 0x20060018, C.WATCHPOINT_TYPE.RW)"),
        "Could not install exclusive data-access observer");
    for (unsigned kind = 0; kind < 4; ++kind) {
        seed(); reserve(ARM11A, kind, data);
        check(session.runString("exclReads = 0; exclWrites = 0"), "Could not reset exclusive observer");
        store(ARM11A, kind, data, 0);
        check(session.runString(kind == 3 ? "assert(exclReads == 0 and exclWrites == 2)" :
                                           "assert(exclReads == 0 and exclWrites == 1)"),
              "Successful STREX performed a hidden memory read");
        check(session.runString("exclReads = 0; exclWrites = 0"), "Could not reset exclusive observer");
        store(ARM11A, kind, data, 1);
        check(session.runString("assert(exclReads == 0 and exclWrites == 0)"), "Failed STREX accessed target data");
    }
    session.resetScripts(); session.systemType = originalSystem; session.start(true);
}

static void testExclusiveCoherency(ScriptSession& session) {
    // Corrected paired SMP-SYS captures 261016-000022/-004907, cases 42-44:
    // aligned 32-byte coherent granule, versus a Non-Shared local monitor.
    int originalSystem = session.systemType;
    unsigned peerCases = 0, soloCases = 0;
    const uint32_t loads[] = {0xE1D20F9F, 0xE1F20F9F, 0xE1920F9F, 0xE1B20F9F};
    const uint32_t stores[] = {0xE1C23F90, 0xE1E23F90, 0xE1823F90, 0xE1A23F90};
    const uint32_t plain[] = {0xE5C20000, 0xE1C200B0, 0xE5820000, 0xE1C200F0};
    for (int system : {1, 2}) {
        session.systemType = system; session.start(true);
        auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
        unsigned count = system == 2 ? 4 : 2;
        const uint32_t table = 0x20080000, code = 0x20030000, data = 0x20160020;
        const uint32_t va = 0x30060020, alias = 0x40060020;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        if (count == 4) {
            core.interrupts.writeCfg11MpBootcnt(2, 1); core.interrupts.writeCfg11MpBootcnt(3, 1);
        }
        mem.write<uint32_t>(ARM11A, 0x17E00000, 0x1FFF);
        for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
        mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02);
        auto configure = [&](uint32_t attributes, bool shared) {
            for (unsigned i = 0; i < count; ++i) cp.writeReg(CpuId(i), 7, 14, 0, 0);
            for (unsigned index : {0x300U, 0x400U})
                mem.write<uint32_t>(ARM11A, table + index * 4, 0x20100C02 | attributes | (shared ? BIT(16) : 0));
            for (unsigned i = 0; i < count; ++i) {
                CpuId id = CpuId(i);
                cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 3);
                cp.writeReg(id, 1, 0, 1, 0x2F); cp.mmuInvalidate(id);
                cp.writeReg(id, 1, 0, 0, BIT(23) | BIT(22) | 5);
            }
        };
        auto step = [&](CpuId id, uint32_t opcode, uint32_t address, uint32_t low, uint32_t high) {
            auto& cpu = core.arms[id]; uint32_t pc = code + 16 * id;
            mem.write<uint32_t>(id, pc, opcode);
            cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r2", address);
            cpu.debugWriteRegister("r0", low); cpu.debugWriteRegister("r1", high);
            cpu.debugWriteRegister("r3", 0xDEADBEEF); cpu.debugWriteRegister("pc", pc); cpu.unhalt(0xFF);
            check(session.advance(id) == "step" && cpu.debugPc() == pc + 4, "Exclusive coherency step failed");
            cpu.halt(0xFF);
        };
        for (bool shared : {false,true}) for (uint32_t attributes : {12U,0x100CU}) {
            configure(attributes, shared);
            for (unsigned i = 0; i < count; ++i) for (unsigned j = 0; j < count; ++j) {
                if (i == j) continue;
                CpuId owner = CpuId(i), peer = CpuId(j);
                for (unsigned load = 0; load < 4; ++load) for (unsigned write = 0; write < 4; ++write)
                for (int offset : {-4,0,4,8,16,20,24,28,30,31,32,40}) {
                    if ((uint32_t(offset) & ((1U << write) - 1)) != 0) continue;
                    for (unsigned cpu = 0; cpu < count; ++cpu) cp.writeReg(CpuId(cpu), 7, 6, 0, 0);
                    uint8_t expected[96];
                    for (unsigned n = 0; n < sizeof(expected); ++n) {
                        expected[n] = 0x40 + n; mem.write<uint8_t>(ARM11A, data - 32 + n, expected[n]);
                    }
                    step(owner, loads[load], va + 16, 0, 0);
                    step(peer, plain[write], alias + offset, 0x22334455, 0x66778899);
                    for (unsigned n = 0; n < (1U << write); ++n)
                        expected[32 + offset + n] = (n < 4 ? 0x22334455U : 0x66778899U) >> (8 * (n & 3));
                    step(owner, stores[load], va + 16, 0xAABBCCDD, 0xEEFF0011);
                    // Outside the granule this functional model adds no
                    // spurious failure; hardware can evict a tag independently.
                    unsigned status = shared && offset >= 0 && offset < 32;
                    check(core.arms[owner].debugReadRegister("r3") == status,
                          "Coherent 32-byte granule or Non-Shared local monitor incorrect");
                    // Publish the peer first, then the owner. A Non-Shared
                    // owner's private dirty line overwrites peer bytes in that
                    // line; coherent stores instead preserve both updates.
                    if (!shared) for (unsigned n = 32; n < 64; ++n) expected[n] = 0x40 + n;
                    if (!status) for (unsigned n = 0; n < (1U << load); ++n)
                        expected[48 + n] = (n < 4 ? 0xAABBCCDDU : 0xEEFF0011U) >> (8 * (n & 3));
                    cp.writeReg(peer, 7, 14, 0, 0); cp.writeReg(owner, 7, 14, 0, 0);
                    for (unsigned n = 0; n < sizeof(expected); ++n)
                        if (mem.read<uint8_t>(ARM11A, data - 32 + n) != expected[n])
                            throw std::runtime_error("Peer store/STREX data or guards incorrect: shared=" +
                                std::to_string(shared) + " attributes=" + std::to_string(attributes) +
                                " load=" + std::to_string(load) + " write=" + std::to_string(write) +
                                " offset=" + std::to_string(offset) + " byte=" + std::to_string(n) +
                                " actual=" + std::to_string(mem.read<uint8_t>(ARM11A, data - 32 + n)) +
                                " expected=" + std::to_string(expected[n]));
                    ++peerCases;
                }
                // Two reservations can coexist; the peer's successful STREX
                // then invalidates the same coherent line, not a local-only tag.
                step(owner, loads[2], va + 16, 0, 0);
                step(peer, loads[2], alias + 20, 0, 0);
                step(peer, stores[2], alias + 20, 0x12345678, 0);
                check(core.arms[peer].debugReadRegister("r3") == 0, "Peer STREX failed without interference");
                step(owner, stores[2], va + 16, 0x87654321, 0);
                check(core.arms[owner].debugReadRegister("r3") == unsigned(shared),
                      "Peer STREX ignored coherent granule/local-only distinction");
            }
        }
        // EXCL_EVENTS cases 16-22: uncontended LDREX/STREX succeeds on all
        // seven observed memory types, including SO and both Device types.
        for (uint32_t attributes : {0U,4U,8U,12U,0x1000U,0x100CU,0x2000U}) {
            configure(attributes, false);
            for (unsigned i = 0; i < count; ++i) {
                CpuId id = CpuId(i);
                step(id, loads[2], va + 16, 0, 0); step(id, stores[2], va + 16, 0x12345678, 0);
                cp.writeReg(id, 7, 10, 1, va + 16);
                check(core.arms[id].debugReadRegister("r3") == 0 && mem.read<uint32_t>(id, data + 16) == 0x12345678,
                      "Uncontended exclusive pair failed on an observed memory type");
                ++soloCases;
            }
        }
    }
    session.systemType = originalSystem; session.start(true);
    printf("EXCLUSIVE-COHERENCY-PASS peers %u solo %u\n", peerCases, soloCases);
}

static void testPxiHardwareFifo(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& pxi = core.pxi; auto& irq = core.interrupts;
    irq.writeMpTarget(0x52, 1); irq.writeMpTarget(0x53, 1);
    auto clear = [&]() { irq.writeIrqIf(UINT32_MAX, BIT(13) | BIT(14)); irq.writeMpIpClear(2, UINT32_MAX, BIT(18) | BIT(19)); };
    auto sent = [&](bool arm9) { return arm9 ? bool(irq.readIrqIf() & BIT(13)) : bool(irq.readMpIp(ARM11A, 2) & BIT(18)); };
    auto received = [&](bool arm9) { return arm9 ? bool(irq.readIrqIf() & BIT(14)) : bool(irq.readMpIp(ARM11A, 2) & BIT(19)); };
    for (bool sender : {false,true}) {
        bool receiver = !sender;
        pxi.writeCnt(false, 0xFFFF, 0xC008); pxi.writeCnt(true, 0xFFFF, 0xC008); clear();
        pxi.writeCnt(sender, 0xFFFF, 0x8004);
        check(!sent(sender), "PXI empty FIFO enable incorrectly raised send IRQ");
        pxi.writeSend(sender, UINT32_MAX, 0x12345678);
        check(pxi.readRecv(receiver) == 0x12345678 && !sent(sender), "PXI empty transition incorrectly raised send IRQ");
        for (unsigned n = 0; n < 16; ++n) pxi.writeSend(sender, UINT32_MAX, 0xA0000000 + n);
        check((pxi.readCnt(sender) & BIT(1)) && (pxi.readCnt(receiver) & BIT(9)), "PXI full flags missing");
        pxi.writeSend(sender, UINT32_MAX, 0xDEADBEEF);
        check(pxi.readCnt(sender) & BIT(14), "PXI overflow did not set error");
        pxi.writeCnt(sender, BIT(2), BIT(14) | BIT(2));
        check(pxi.readCnt(sender) & BIT(14), "Masked PXI write acknowledged error");
        pxi.writeCnt(sender, BIT(14), BIT(14));
        check(!(pxi.readCnt(sender) & BIT(14)), "PXI W1C did not acknowledge error");
        pxi.writeCnt(receiver, BIT(15), 0);
        for (int n = 0; n < 3; ++n)
            check(pxi.readRecv(receiver) == 0xA0000000 && !(pxi.readCnt(receiver) & BIT(14)) &&
                  (pxi.readCnt(receiver) & BIT(9)) && !sent(sender), "Disabled PXI read did not peek without side effects");
        pxi.writeCnt(receiver, BIT(15), BIT(15));
        check(pxi.readRecv(receiver) == 0xA0000000 && sent(sender), "PXI full-to-not-full send IRQ missing");
        clear();
        for (unsigned n = 1; n < 16; ++n)
            check(pxi.readRecv(receiver) == 0xA0000000 + n && !sent(sender), "PXI drain data or send IRQ incorrect");
        check(pxi.readRecv(receiver) == 0xA000000F && (pxi.readCnt(receiver) & BIT(14)), "PXI underrun last-word behavior incorrect");
        pxi.writeCnt(receiver, BIT(14), BIT(14));
        pxi.writeCnt(sender, BIT(2), 0);
        for (unsigned n = 0; n < 16; ++n) pxi.writeSend(sender, UINT32_MAX, n);
        check(pxi.readRecv(receiver) == 0 && !sent(sender), "Disabled PXI send IRQ fired");
        pxi.writeCnt(sender, BIT(2), BIT(2));
        check(!sent(sender), "Enabling PXI send IRQ while not full generated an event");
        for (unsigned n = 1; n < 16; ++n) check(pxi.readRecv(receiver) == n && !sent(sender), "PXI drain repeated send IRQ");
        pxi.writeSend(sender, UINT32_MAX, 42);
        pxi.writeCnt(receiver, BIT(10), BIT(10));
        check(received(receiver), "PXI receive IRQ enabling on nonempty FIFO failed");
        clear(); pxi.writeCnt(receiver, BIT(10), BIT(10));
        check(!received(receiver) && pxi.readRecv(receiver) == 42, "PXI receive condition repeated IRQ or lost data");
        pxi.writeSend(sender, UINT32_MAX, 43);
        check(received(receiver) && pxi.readRecv(receiver) == 43, "PXI empty-to-nonempty receive IRQ failed");
    }
    pxi.writeCnt(false, 0xFFFF, 0x8008); pxi.writeCnt(true, 0xFFFF, 0x8008); clear();
    pxi.writeCnt(false, 0xFFFF, 0xFFFF); pxi.writeCnt(true, 0xFFFF, 0xFFFF);
    check(pxi.readCnt(false) == 0x8505 && pxi.readCnt(true) == 0x8505 && !sent(false) && !sent(true) &&
          !received(false) && !received(true), "PXI all-ones readback/events differ from hardware");
    session.start(true);
}

static void testWaitWithPendingInterrupt(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) irq.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        if (id != ARM9) irq.writeMpIle(id, 1, 1);
        for (unsigned wait = 0; wait < (id == ARM9 ? 1U : 2U); ++wait)
        for (unsigned control = 0; control < 3; ++control) {
            if (id == ARM9) irq.writeIrqIe(UINT32_MAX, 1);
            else irq.writeMpIeSet(0, UINT32_MAX, BIT(29));
            cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("pc", code);
            irq.sendInterrupt(id, id == ARM9 ? 0 : 29);
            // Service the earlier callback with CPSR.I set. It must leave the
            // request pending but clear its scheduled state.
            irq.interrupt(id);
            if (control == 1) {
                if (id == ARM9) irq.writeIrqIe(UINT32_MAX, 0);
                else irq.writeMpIeClear(0, UINT32_MAX, BIT(29));
            } else if (control == 2) {
                if (id == ARM9) irq.writeIrqIf(UINT32_MAX, 1);
                else irq.writeMpIpClear(0, UINT32_MAX, BIT(29));
            }
            // Keep the fixture parked on an unrelated halt bit, so only IRQ
            // scheduling changes the event count, not the cycle-stop task.
            cpu.halt(BIT(7)); cpu.unhalt(BIT(0) | BIT(1));
            size_t before = core.events.size();
            irq.halt(id, wait);
            check(core.events.size() == before + (control == 0), "Wait entry failed to reconsider pending IRQ eligibility");
            irq.interrupt(id);
            check(bool(cpu.halted & BIT(wait)) == (control != 0 || wait == 1),
                  "Existing pending IRQ used incorrect WFI/WFE wake behavior");
            check(cpu.debugPc() == code && cpu.cpsr == 0xD3, "Masked wait IRQ unexpectedly took exception");
            if (id == ARM9) irq.writeIrqIf(UINT32_MAX, 1);
            else irq.writeMpIpClear(0, UINT32_MAX, BIT(29));
            cpu.halt(0xFF);
        }
        if (id != ARM9) irq.writeMpIle(id, 1, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testPendingPriorityMask(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    irq.setInputLevel(37, false); // This software-pulse fixture must not retain core 2's physical COMMTX level.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int cpu = 0; cpu < 4; ++cpu) {
        CpuId id = CpuId(cpu), source = CpuId((cpu + 1) & 3);
        irq.writeMpIle(id, 1, 1);
        for (unsigned type : {11U, 29U, 37U}) {
            irq.writeMpIeSet(type >> 5, UINT32_MAX, BIT(type & 31));
            if (type >= 32) irq.writeMpTarget(type, BIT(cpu));
            unsigned expected = type | (type < 16 ? unsigned(source) << 10 : 0);
            for (unsigned priority = 0; priority < 0xF0; priority += 0x10)
                for (unsigned mask = 0; mask <= 0xF0; mask += 0x10) {
                    if (type < 32) irq.writeMpPriorityL(id, type, priority);
                    else irq.writeMpPriorityG(type, priority);
                    irq.writeMpPrioMask(id, UINT32_MAX, mask);
                    if (type < 16) irq.writeMpSoftIrq(source, UINT32_MAX, (BIT(cpu) << 16) | type);
                    else irq.sendInterrupt(id, type);
                    for (int repeat = 0; repeat < 2; ++repeat)
                        check(core.memory.read<uint32_t>(id, 0x17E00118) == expected,
                              "Priority mask hid HPPIR or HPPIR consumed a pending request");
                    check(irq.readMpIa(id, type >> 5) == 0 && irq.readMpRunning(id) == 0xF0,
                          "HPPIR read activated an interrupt");
                    if (priority >= mask) {
                        check(core.memory.read<uint32_t>(id, 0x17E0010C) == 0x3FF,
                              "Priority-masked interrupt was acknowledged");
                        check(core.memory.read<uint32_t>(id, 0x17E00118) == expected,
                              "Masked acknowledge consumed the request");
                        irq.writeMpPrioMask(id, UINT32_MAX, 0xF0);
                    }
                    check(core.memory.read<uint32_t>(id, 0x17E0010C) == expected,
                          "Unmasked pending interrupt was not acknowledged");
                    irq.writeMpEoi(id, UINT32_MAX, expected);
                    check(core.memory.read<uint32_t>(id, 0x17E00118) == 0x3FF,
                          "Completed request remained in HPPIR");
                }
        }
    }
    session.systemType = originalSystem; session.start(true);
}

static void testInterruptLines(ScriptSession& session) {
    int savedSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int i = 0; i < 4; ++i) irq.writeMpIle(CpuId(i), 1, 1);
    auto config = [&](unsigned type, unsigned value) {
        irq.writeMpConfig(ARM11A, type / 16, 3U << ((type & 15) * 2), value << ((type & 15) * 2));
    };
    for (unsigned type : {37U, 69U, 113U}) for (unsigned targets = 1; targets < 16; ++targets)
    for (unsigned model = 0; model < 2; ++model) for (bool edge : {false, true}) {
        unsigned bank = type / 32, bit = BIT(type & 31), owner = 0;
        while (!(targets & BIT(owner))) ++owner;
        CpuId id = CpuId(owner);
        irq.setInputLevel(type, false); irq.writeMpIpClear(bank, UINT32_MAX, bit);
        irq.writeMpIeClear(bank, UINT32_MAX, bit);
        config(type, model | (edge ? 2 : 0)); irq.writeMpTarget(type, targets);
        irq.setInputLevel(type, true);
        for (int peer = 0; peer < 4; ++peer) {
            check((core.memory.read<uint32_t>(CpuId(peer), 0x17E01D00 + bank * 4) & bit) == bit,
                  "Interrupt line readback was not global or depended on enables");
            check((irq.readMpIp(CpuId(peer), bank) & bit) == (edge ? bit : 0),
                  "Disabled level input became pending or edge latch disappeared");
        }
        core.memory.write<uint32_t>(id, 0x17E01D00 + bank * 4, 0);
        check(irq.readMpLine(bank) & bit, "Read-only interrupt line register was writable");
        irq.writeMpIeSet(bank, UINT32_MAX, bit);
        for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpPending(CpuId(peer)) == (targets & BIT(peer) ? type : 0x3FFU),
                  "Peripheral line ignored target/enable selection");
        check(irq.readMpAck(id) == type, "Line interrupt could not be acknowledged");
        unsigned others = targets & ~BIT(owner);
        check((irq.readMpIp(id, bank) & bit) == (!model && others ? bit : 0),
              "Line acknowledgement did not respect N-N/1-N model");
        check(irq.readMpAck(id) == 0x3FF, "Active line interrupt was acknowledged again");
        if (model) for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpAck(CpuId(peer)) == 0x3FF, "1-N line was active on multiple CPUs");
        irq.writeMpEoi(id, UINT32_MAX, type);
        check(irq.readMpPending(id) == (!edge && (model || !others) ? type : 0x3FFU),
              "Held level did not repend at EOI or a held edge manufactured another request");
        irq.setInputLevel(type, false);
        if (edge && !model) for (int peer = 0; peer < 4; ++peer) if (others & BIT(peer)) {
            check(irq.readMpAck(CpuId(peer)) == type, "N-N edge request lost an unacknowledged target");
            irq.writeMpEoi(CpuId(peer), UINT32_MAX, type);
        }
        check(!(irq.readMpIp(id, bank) & bit) && !(irq.readMpIa(id, bank) & bit),
              "Deasserted line retained hardware pending/active state");
        // Software pending and active survive source removal independently.
        config(type, model); irq.setInputLevel(type, true);
        check(irq.readMpAck(id) == type, "Software/level fixture failed to acknowledge");
        irq.writeMpIpSet(bank, UINT32_MAX, bit); irq.setInputLevel(type, false);
        check(irq.readMpPending(id) == type, "HPPIR hid a software Pending+Active request");
        check((irq.readMpIp(id, bank) & bit) && (irq.readMpIa(id, bank) & bit),
              "Level removal erased software-pending or active state");
        if (model) for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpAck(CpuId(peer)) == 0x3FF, "1-N software request preempted another CPU's active instance");
        irq.writeMpIpClear(bank, UINT32_MAX, bit);
        check(!(irq.readMpIp(id, bank) & bit) && (irq.readMpIa(id, bank) & bit),
              "Software pending-clear modified active state");
        irq.writeMpEoi(id, UINT32_MAX, type);
        // Disable while active, EOI with source high, then re-enable it.
        irq.setInputLevel(type, true); check(irq.readMpAck(id) == type, "Disable fixture failed");
        irq.writeMpIeClear(bank, UINT32_MAX, bit); irq.writeMpEoi(id, UINT32_MAX, type);
        check((irq.readMpIp(id, bank) & bit) == (!model && others ? bit : 0), "Disabled asserted level repended or erased existing pending targets at EOI");
        irq.writeMpIeSet(bank, UINT32_MAX, bit);
        if (!model && others) {
            check(irq.readMpAck(id) == 0x3FF, "Re-enable recreated a completed N-N instance before the other original recipients finished");
            for (int peer = 0; peer < 4; ++peer) if (others & BIT(peer)) {
                check(irq.readMpAck(CpuId(peer)) == type, "Disable/re-enable lost another N-N recipient");
                irq.writeMpEoi(CpuId(peer), UINT32_MAX, type);
            }
        }
        check(irq.readMpAck(id) == type, "Re-enabling held level did not present it after prior recipients completed");
        irq.setInputLevel(type, false); irq.writeMpEoi(id, UINT32_MAX, type);
        // Changing to edge or enabling while already high cannot create an edge.
        irq.writeMpIeClear(bank, UINT32_MAX, bit); irq.setInputLevel(type, true);
        config(type, model | 2); irq.writeMpIeSet(bank, UINT32_MAX, bit);
        check(!(irq.readMpIp(id, bank) & bit), "Edge configuration/enable generated an edge from a held line");
        irq.setInputLevel(type, false); irq.setInputLevel(type, true); irq.setInputLevel(type, false);
        check(irq.readMpAck(id) == type, "A real rising edge did not latch a request");
        irq.setInputLevel(type, true); // Another edge while active: Pending and Active.
        check((irq.readMpIp(id, bank) & bit) && (irq.readMpIa(id, bank) & bit), "Edge during Active did not latch Pending");
        irq.writeMpIpClear(bank, UINT32_MAX, bit); irq.setInputLevel(type, false);
        irq.writeMpEoi(id, UINT32_MAX, type); irq.writeMpIeClear(bank, UINT32_MAX, bit);
    }
    // Disabling an already Pending level preserves state (DDI0360F 10.5.3).
    // A target change cannot retarget that request (10.5.7).
    config(37, 0); irq.writeMpTarget(37, 1); irq.writeMpIeSet(1, UINT32_MAX, BIT(5));
    irq.setInputLevel(37, true); irq.writeMpIeClear(1, UINT32_MAX, BIT(5));
    check((irq.readMpIp(ARM11A, 1) & BIT(5)) && irq.readMpPending(ARM11A) == 0x3FF,
          "Disabling a pending level erased its pending state");
    irq.writeMpTarget(37, 2); irq.writeMpIeSet(1, UINT32_MAX, BIT(5));
    check(irq.readMpPending(ARM11A) == 37 && irq.readMpPending(ARM11B) == 0x3FF,
          "A target change moved an already pending hardware request");
    check(irq.readMpAck(ARM11A) == 37, "Preserved level request was not acknowledged by original target");
    irq.setInputLevel(37, false); irq.writeMpEoi(ARM11A, UINT32_MAX, 37);
    irq.setInputLevel(37, true);
    check(irq.readMpPending(ARM11A) == 0x3FF && irq.readMpAck(ARM11B) == 37,
          "Subsequent physical assertion did not use the new targets");
    irq.setInputLevel(37, false); irq.writeMpEoi(ARM11B, UINT32_MAX, 37);
    // N-N keeps the other original target Pending. A new level request cannot
    // be generated until that request has no pending or active recipients.
    irq.writeMpTarget(37, 3); irq.setInputLevel(37, true);
    check(irq.readMpAck(ARM11A) == 37 && irq.readMpAck(ARM11B) == 37, "N-N original targets were not acknowledged");
    irq.writeMpEoi(ARM11A, UINT32_MAX, 37);
    check(irq.readMpPending(ARM11A) == 0x3FF, "A level repended while active on another core");
    irq.writeMpEoi(ARM11B, UINT32_MAX, 37);
    check(irq.readMpPending(ARM11A) == 37 && irq.readMpPending(ARM11B) == 37,
          "N-N held level did not repend after all recipients completed");
    irq.setInputLevel(37, false);
    // A queued IRQ must disappear if its only level source is removed before delivery.
    config(37, 0); irq.writeMpTarget(37, 1); irq.writeMpIeSet(1, UINT32_MAX, BIT(5));
    auto& cpu = core.arms[ARM11A];
    core.cp15.writeReg(ARM11A, 1, 0, 0, 0);
    core.memory.write<uint32_t>(ARM11A, 0x20030000, 0xEAFFFFFE);
    cpu.debugWriteRegister("cpsr", 0x53); cpu.debugWriteRegister("pc", 0x20030000);
    cpu.halt(1); irq.setInputLevel(37, true); irq.setInputLevel(37, false);
    irq.interrupt(ARM11A);
    check(cpu.debugPc() == 0x20030000 && (cpu.halted & 1), "Removed line delivered a queued IRQ or woke WFI");
    check(core.memory.read<uint32_t>(ARM11A, 0x17E01D00) == 0, "Private/SGI line placeholders incorrect");
    session.systemType = savedSystem; session.start(true);
    check(session.core->interrupts.readMpLine(1) == (session.core->n3dsMode ? 0xAAU : 0xAU),
          "Interrupt line reset did not preserve only empty-wDTR COMMTX inputs");
}

static void testPendingActiveReadback(ScriptSession& session) {
    int savedSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    irq.setInputLevel(37, false); // This pulse-injection fixture owns SPI37, normally core 2 COMMTX.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int cpu = 0; cpu < 4; ++cpu) {
        CpuId id = CpuId(cpu); irq.writeMpIle(id, 1, 1);
        for (unsigned type : {12U, 29U, 37U}) {
            irq.writeMpIeSet(type / 32, UINT32_MAX, BIT(type & 31));
            if (type >= 32) {
                irq.writeMpTarget(type, BIT(cpu));
                irq.writeMpConfig(id, 2, 3U << 10, 1U << 10); // SPI37, 1-N.
            }
            auto priority = [&](unsigned value) {
                if (type < 32) irq.writeMpPriorityL(id, type, value);
                else irq.writeMpPriorityG(type, value);
            };
            auto raise = [&]() {
                if (type < 16) irq.writeMpSoftIrq(id, UINT32_MAX, (BIT(cpu) << 16) | type);
                else irq.sendInterrupt(id, type);
            };
            unsigned expected = type < 16 ? type | (cpu << 10) : type;
            priority(0x80); raise(); check(irq.readMpAck(id) == expected, "Pending+Active fixture failed");
            raise();
            check(core.memory.read<uint32_t>(id, 0x17E00118) == expected && irq.readMpAck(id) == 0x3FF,
                  "HPPIR hid Pending+Active or IAR re-acknowledged an active request");
            // Mutating the pending instance's priority does not change the
            // captured running priority. An active HPPIR head must not block
            // selection of a different, eligible lower-priority request.
            priority(0x10); irq.writeMpPriorityG(38, 0x20);
            irq.writeMpTarget(38, BIT(cpu)); irq.writeMpIeSet(1, UINT32_MAX, BIT(6));
            irq.sendInterrupt(id, 38);
            check(irq.readMpPending(id) == expected && irq.readMpAck(id) == 38,
                  "Active HPPIR head hid a different preempting interrupt");
            irq.writeMpEoi(id, UINT32_MAX, 38);
            check(irq.readMpAck(id) == 0x3FF && irq.readMpPending(id) == expected,
                  "Pending+Active request was consumed before its EOI");
            irq.writeMpEoi(id, UINT32_MAX, expected);
            check(irq.readMpAck(id) == expected, "Pending instance was lost after EOI");
            irq.writeMpEoi(id, UINT32_MAX, expected);
            check(irq.readMpPending(id) == 0x3FF, "Pending+Active fixture leaked an interrupt");
        }
    }
    session.systemType = savedSystem; session.start(true);
}

static void testSharedInterruptReadback(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    irq.setInputLevel(37, false); // Isolate software pulses from the physical COMMTX source.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int i = 0; i < 4; ++i) irq.writeMpIle(CpuId(i), 1, 1);
    for (unsigned type : {37U,69U,113U}) for (unsigned targets = 1; targets < 16; ++targets) {
        unsigned bank = type >> 5, bit = BIT(type & 31);
        irq.writeMpIeSet(bank, UINT32_MAX, bit); irq.writeMpTarget(type, targets);
        irq.sendInterrupt(ARM11A, type);
        unsigned owner = 0; while (!(targets & BIT(owner))) ++owner;
        for (int peer = 0; peer < 4; ++peer) {
            CpuId id = CpuId(peer);
            check(core.memory.read<uint32_t>(id, 0x17E01200 + bank * 4) == bit &&
                  core.memory.read<uint32_t>(id, 0x17E01280 + bank * 4) == bit,
                  "Shared pending status was not visible on every core");
            check(irq.readMpPending(id) == (targets & BIT(peer) ? type : 0x3FFU),
                  "Shared status visibility changed interrupt targeting");
        }
        check(irq.readMpAck(CpuId(owner)) == type, "Shared readback fixture failed to acknowledge");
        unsigned remaining = targets & ~BIT(owner); // Reset software model is N-N.
        for (int peer = 0; peer < 4; ++peer) {
            CpuId id = CpuId(peer);
            check(core.memory.read<uint32_t>(id, 0x17E01200 + bank * 4) == (remaining ? bit : 0) &&
                  core.memory.read<uint32_t>(id, 0x17E01300 + bank * 4) == bit,
                  "Shared pending/active OR readback incorrect after acknowledgement");
        }
        core.memory.write<uint32_t>(CpuId((owner + 1) & 3), 0x17E01280 + bank * 4, bit);
        for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpIp(CpuId(peer), bank) == 0 && irq.readMpIa(CpuId(peer), bank) == bit,
                  "Pending clear altered shared active state");
        irq.writeMpEoi(CpuId(owner), UINT32_MAX, type);
        for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpIa(CpuId(peer), bank) == 0, "Shared active readback survived completion");
    }
    // Private timer state remains local even though shared state is global.
    irq.writeMpIeSet(0, UINT32_MAX, BIT(29));
    for (int owner = 0; owner < 4; ++owner) {
        irq.sendInterrupt(CpuId(owner), 29);
        for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpIp(CpuId(peer), 0) == (peer == owner ? BIT(29) : 0), "Private pending status leaked across cores");
        check(irq.readMpAck(CpuId(owner)) == 29, "Private status fixture failed to acknowledge");
        for (int peer = 0; peer < 4; ++peer)
            check(irq.readMpIa(CpuId(peer), 0) == (peer == owner ? BIT(29) : 0), "Private active status leaked across cores");
        irq.writeMpEoi(CpuId(owner), UINT32_MAX, 29);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testInterruptSoftwareModels(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    irq.setInputLevel(37, false); // Isolate software pulses from the physical COMMTX source.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = 0; i < 4; ++i) {
        CpuId id = CpuId(i);
        check(core.memory.read<uint32_t>(id, 0x17E01C00) == 0xAAAAAAAA &&
              core.memory.read<uint32_t>(id, 0x17E01C04) == 0x28000000, "Private IRQ configuration reset incorrect");
        core.memory.write<uint32_t>(id, 0x17E01C04, UINT32_MAX);
        check(core.memory.read<uint32_t>(id, 0x17E01C04) == 0x28000000, "Fixed private configuration was writable");
        irq.writeMpIle(id, 1, 1);
    }
    irq.writeMpIge(1, 1); irq.writeMpIeSet(1, UINT32_MAX, BIT(5)); // SPI 37
    for (unsigned index = 2; index < 16; ++index) {
        uint32_t address = 0x17E01C00 + index * 4;
        check(core.memory.read<uint32_t>(ARM11A, address) == 0, "Shared/reserved IRQ config reset incorrect");
        core.memory.write<uint8_t>(ARM11A, address + 1, 0xA5);
        check(core.memory.read<uint32_t>(ARM11B, address) == (index < 8 ? 0xA500U : 0), "IRQ config byte mask/shared readback incorrect");
        core.memory.write<uint32_t>(ARM11A, address, 0);
    }
    for (int source = 0; source < 4; ++source) for (int first = 0; first < 4; ++first)
    for (bool shared : {false,true}) for (bool oneOfN : {false,true}) {
        CpuId a = CpuId(first), b = CpuId((first + 1) & 3);
        unsigned type = shared ? 37 : 2;
        unsigned targets = BIT(a) | BIT(b);
        if (shared) {
            core.memory.write<uint32_t>(a, 0x17E01C08, (2U | unsigned(oneOfN)) << 10);
            irq.writeMpTarget(type, targets); irq.sendInterrupt(a, type);
        } else {
            // Each sender has its own software-model field for this SGI.
            for (int peer = 0; peer < 4; ++peer)
                core.memory.write<uint32_t>(CpuId(peer), 0x17E01C00, peer == source && oneOfN ? BIT(4) : 0);
            for (int peer = 0; peer < 4; ++peer)
                check(core.memory.read<uint32_t>(CpuId(peer), 0x17E01C00) ==
                    (0xAAAAAAAA | (peer == source && oneOfN ? BIT(4) : 0)), "SGI config lost source banking or fixed edge bits");
            irq.writeMpSoftIrq(CpuId(source), UINT32_MAX, (targets << 16) | type);
        }
        unsigned expected = type | (shared ? 0 : source << 10);
        check(irq.readMpAck(a) == expected, "First target failed to acknowledge IRQ");
        check(bool(irq.readMpIp(b, type >> 5) & BIT(type & 31)) == !oneOfN,
              "IRQ acknowledgement used wrong 1-N/N-N model");
        check(irq.readMpAck(b) == (oneOfN ? 0x3FFU : expected), "Peer acknowledged wrong software-model request");
        irq.writeMpEoi(a, UINT32_MAX, expected);
        if (!oneOfN) irq.writeMpEoi(b, UINT32_MAX, expected);
        check(irq.readMpPending(a) == 0x3FF && irq.readMpPending(b) == 0x3FF, "Software-model IRQ leaked pending state");
    }
    // A 1-N acknowledgement from source 0 must not erase source 1's same SGI.
    irq.writeMpConfig(ARM11A, 0, UINT32_MAX, BIT(4));
    irq.writeMpConfig(ARM11B, 0, UINT32_MAX, BIT(4));
    irq.writeMpSoftIrq(ARM11A, UINT32_MAX, (3 << 16) | 2);
    irq.writeMpSoftIrq(ARM11B, UINT32_MAX, (3 << 16) | 2);
    check(irq.readMpAck(ARM11A) == 2 && irq.readMpAck(ARM11B) == 0x402,
          "1-N SGI acknowledgement erased another source");
    session.start(true);
    check(session.core->interrupts.readMpConfig(ARM11A, 0) == 0xAAAAAAAA &&
          session.core->interrupts.readMpConfig(ARM11A, 2) == 0, "IRQ configuration survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testHardwareEoiSources(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); irq.writeMpIle(id, 1, 1);
        for (uint32_t wrong : {13U,0x40CU,0x3FFU}) {
            irq.writeMpSoftIrq(ARM11A, UINT32_MAX, (BIT(i) << 16) | 12);
            check(irq.readMpAck(id) == 12 && irq.readMpRunning(id) == 0, "Hardware EOI fixture failed to acknowledge");
            irq.writeMpEoi(id, UINT32_MAX, wrong);
            check(irq.readMpRunning(id) == 0xF0 && (irq.readMpIa(id, 0) & BIT(12)),
                  "Wrong EOI did not drop priority while retaining active ID/source");
            check(irq.readMpAck(id) == 0x3FF, "Wrong EOI invented a pending request");
            irq.writeMpEoi(id, UINT32_MAX, 12);
            check(!(irq.readMpIa(id, 0) & BIT(12)), "Matching EOI failed after priority was already dropped");
        }
        // D99/D100: the same SGI from two sources can remain independently
        // active after a mismatched EOI has dropped the running priority.
        irq.writeMpSoftIrq(ARM11A, UINT32_MAX, (BIT(i) << 16) | 13);
        irq.writeMpSoftIrq(ARM11B, UINT32_MAX, (BIT(i) << 16) | 13);
        check(irq.readMpAck(id) == 13 && irq.readMpAck(id) == 0x3FF, "SGI source order/active priority incorrect");
        irq.writeMpEoi(id, UINT32_MAX, 0x40D);
        check(irq.readMpRunning(id) == 0xF0 && (irq.readMpIa(id, 0) & BIT(13)), "Wrong-source EOI cleared active source");
        check(irq.readMpAck(id) == 0x40D, "Second SGI source was blocked by another active source");
        irq.writeMpEoi(id, UINT32_MAX, 13);
        check(irq.readMpRunning(id) == 0xF0 && (irq.readMpIa(id, 0) & BIT(13)) && irq.readMpAck(id) == 0x3FF,
              "Active SGI readback did not retain second source");
        irq.writeMpEoi(id, UINT32_MAX, 0x40D);
        check(irq.readMpIa(id, 0) == 0, "Final source EOI failed to deactivate SGI");
        // A repeated pending instance from the active source waits for its EOI.
        irq.writeMpSoftIrq(ARM11A, UINT32_MAX, (BIT(i) << 16) | 12);
        check(irq.readMpAck(id) == 12, "Repeated-source fixture failed");
        irq.writeMpSoftIrq(ARM11A, UINT32_MAX, (BIT(i) << 16) | 12);
        irq.writeMpEoi(id, UINT32_MAX, 13);
        check(irq.readMpAck(id) == 0x3FF, "Already-active SGI source was acknowledged twice");
        irq.writeMpEoi(id, UINT32_MAX, 12);
        check(irq.readMpAck(id) == 12, "EOI lost repeated SGI source");
        irq.writeMpEoi(id, UINT32_MAX, 12);
        irq.writeMpIle(id, 1, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testInterruptPreemption(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        check(core.memory.read<uint32_t>(id, 0x17E00108) == 3 &&
              core.memory.read<uint32_t>(id, 0x17E00114) == 0xF0, "GIC binary/running priority reset incorrect");
        irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1);
        irq.writeMpIeSet(0, UINT32_MAX, BIT(29) | BIT(30));
        for (unsigned binary = 0; binary < 8; ++binary)
        for (unsigned outer = 0; outer < 15; ++outer) for (unsigned inner = 0; inner < 15; ++inner) {
            core.memory.write<uint32_t>(id, 0x17E00108, binary);
            unsigned effective = binary < 3 ? 3 : binary;
            check(core.memory.read<uint32_t>(id, 0x17E00108) == effective, "Binary point write/readback incorrect");
            irq.writeMpPriorityL(id, 29, outer << 4); irq.writeMpPriorityL(id, 30, inner << 4);
            irq.sendInterrupt(id, 29);
            check(irq.readMpAck(id) == 29 && irq.readMpRunning(id) == outer * 16,
                  "First IRQ acknowledgement/running priority incorrect");
            // Running priority is captured on acknowledgement, not reread from
            // the mutable distributor priority register.
            irq.writeMpPriorityL(id, 29, 0xE0);
            check(core.memory.read<uint32_t>(id, 0x17E00114) == outer * 16, "Active IRQ priority changed after acknowledgement");
            irq.sendInterrupt(id, 30);
            bool preempts = ((inner << 4) >> (effective + 1)) < ((outer << 4) >> (effective + 1));
            check(irq.readMpPending(id) == 30, "Non-preempting IRQ disappeared from pending view");
            check(irq.readMpAck(id) == (preempts ? 30U : 0x3FFU), "Binary point preemption comparison incorrect");
            check(irq.readMpRunning(id) == (preempts ? inner : outer) * 16, "Nested running priority incorrect");
            if (preempts) {
                irq.writeMpEoi(id, UINT32_MAX, 30);
                check(irq.readMpRunning(id) == outer * 16, "Nested EOI did not restore outer priority");
            }
            irq.writeMpEoi(id, UINT32_MAX, 29);
            check(irq.readMpRunning(id) == 0xF0, "EOI did not restore idle priority");
            if (!preempts) {
                check(irq.readMpAck(id) == 30, "EOI did not release waiting IRQ");
                irq.writeMpEoi(id, UINT32_MAX, 30);
            }
            check(irq.readMpPending(id) == 0x3FF && irq.readMpIa(id, 0) == 0, "Completed IRQ remained active/pending");
        }
        irq.writeMpIle(id, 1, 0);
    }
    session.start(true);
    for (int i = ARM11A; i < ARM9; ++i)
        check(session.core->interrupts.readMpBinary(CpuId(i)) == 3 && session.core->interrupts.readMpRunning(CpuId(i)) == 0xF0,
              "GIC active priority survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testCancelledInterruptDelivery(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) irq.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned cancel = 0; cancel < (id == ARM9 ? 2U : 5U); ++cancel) {
            if (id == ARM9) irq.writeIrqIe(UINT32_MAX, 1);
            else {
                irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1);
                irq.writeMpIeSet(0, UINT32_MAX, BIT(29)); irq.writeMpPrioMask(id, 0xFF, 0xF0);
            }
            cpu.debugWriteRegister("cpsr", 0x53); cpu.debugWriteRegister("pc", code);
            cpu.unhalt(0xFF); irq.halt(id);
            irq.sendInterrupt(id, id == ARM9 ? 0 : 29);
            if (id == ARM9) {
                if (!cancel) irq.writeIrqIf(UINT32_MAX, 1);
                else irq.writeIrqIe(UINT32_MAX, 0);
            } else switch (cancel) {
                case 0: irq.writeMpIpClear(0, UINT32_MAX, BIT(29)); break;
                case 1: irq.writeMpIeClear(0, UINT32_MAX, BIT(29)); break;
                case 2: irq.writeMpIge(1, 0); break;
                case 3: irq.writeMpIle(id, 1, 0); break;
                case 4: irq.writeMpPrioMask(id, 0xFF, 0); break;
            }
            irq.interrupt(id);
            check(cpu.debugPc() == code && cpu.cpsr == 0x53 && (cpu.halted & BIT(0)),
                  "Stale IRQ callback woke or vectored CPU");
            if (id >= ARM11C && id < ARM9)
                check(!(irq.readCfg11MpBootcnt(i) & BIT(5)), "Cancelled IRQ marked sleeping core running");
            size_t before = core.events.size();
            if (id == ARM9) irq.writeIrqIe(UINT32_MAX, 1);
            else {
                irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1);
                irq.writeMpIeSet(0, UINT32_MAX, BIT(29)); irq.writeMpPrioMask(id, 0xFF, 0xF0);
            }
            if (!cancel) irq.sendInterrupt(id, id == ARM9 ? 0 : 29);
            check(core.events.size() == before + 1, "Cancelled callback prevented later IRQ scheduling");
            irq.interrupt(id);
            check(cpu.debugPc() == 0x18 && !(cpu.halted & BIT(0)), "Restored IRQ did not deliver");
            if (id == ARM9) irq.writeIrqIf(UINT32_MAX, 1);
            else irq.writeMpIpClear(0, UINT32_MAX, BIT(29));
            cpu.halt(0xFF);
        }
        if (id != ARM9) irq.writeMpIle(id, 1, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testInterruptDeliveryGates(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) irq.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned type : {2U,29U,42U}) for (unsigned gates = 0; gates < 4; ++gates) {
            irq.writeMpIge(1, 0);
            for (int peer = ARM11A; peer < ARM9; ++peer) irq.writeMpIle(CpuId(peer), 1, 0);
            irq.writeMpIle(id, 1, gates & 1); irq.writeMpIge(1, (gates >> 1) & 1);
            irq.writeMpIeSet(type >> 5, UINT32_MAX, BIT(type & 31));
            if (type >= 32) irq.writeMpTarget(type, BIT(i));
            cpu.debugWriteRegister("cpsr", 0x53); cpu.debugWriteRegister("pc", code);
            cpu.halt(BIT(0));
            size_t before = core.events.size();
            CpuId source = CpuId((i + 1) & 3);
            if (type < 16) irq.writeMpSoftIrq(source, UINT32_MAX, (BIT(i) << 16) | type);
            else irq.sendInterrupt(id, type);
            check(irq.readMpIp(id, type >> 5) & BIT(type & 31), "Disabled delivery dropped pending interrupt");
            for (int peer = ARM11A; peer < ARM9; ++peer) if (peer != i)
                check(irq.readMpPending(CpuId(peer)) == 0x3FF, "Interrupt escaped its target mask");
            check(core.events.size() == before + (gates == 3), "Disabled gate scheduled interrupt delivery");
            // Opening both gates must schedule exactly one callback, including
            // when a request predates both enables. Repeated enables coalesce.
            irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1); irq.writeMpIle(id, 1, 1);
            check(core.events.size() == before + 1, ("Enabling delivery lost or duplicated a pending IRQ: core=" + std::to_string(i) +
                  " type=" + std::to_string(type) + " gates=" + std::to_string(gates) +
                  " count=" + std::to_string(core.events.size() - before)).c_str());
            irq.interrupt(id);
            check(core.events.size() == before + 1, "IRQ entry rescheduled its own unacknowledged request");
            check(cpu.debugPc() == 0x18 && !(cpu.halted & BIT(0)), "Retained interrupt did not wake/vector");
            uint32_t expected = type | (type < 16 ? uint32_t(source) << 10 : 0);
            check(irq.readMpAck(id) == expected, "Retained IRQ lost its ID or SGI source");
            irq.writeMpEoi(id, UINT32_MAX, expected);
            check(!(irq.readMpIp(id, type >> 5) & BIT(type & 31)), "Acknowledged IRQ remained pending");
        }
        irq.writeMpIle(id, 1, 0);
    }
    // Callbacks above were delivered directly; discard this fixture's queued
    // copies with the entire session, without executing guest code between cases.
    session.systemType = originalSystem; session.start(true);
}

static void testInterruptWaitWake(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        if (id == ARM9) core.interrupts.writeIrqIe(UINT32_MAX, 1);
        else {
            core.interrupts.writeMpIge(1, 1); core.interrupts.writeMpIle(id, 1, 1);
            core.interrupts.writeMpIeSet(0, UINT32_MAX, BIT(29));
        }
        for (unsigned wait = 0; wait < (id == ARM9 ? 1U : 2U); ++wait)
        for (bool masked : {false,true}) {
            uint32_t status = 0x53 | (masked ? BIT(7) : 0);
            cpu.debugWriteRegister("cpsr", status);
            core.memory.write<uint32_t>(id, code, 0xE1A00000);
            cpu.debugWriteRegister("pc", code); cpu.unhalt(0xFF);
            core.interrupts.halt(id, wait);
            core.interrupts.sendInterrupt(id, id == ARM9 ? 0 : 29);
            core.interrupts.interrupt(id);
            check(bool(cpu.halted & BIT(wait)) == (wait == 1 && masked), "IRQ wake ignored WFI/WFE mask rules");
            check(cpu.debugPc() == (masked ? code : 0x18U), "IRQ mask/vector incorrect during wait");
            if (!masked) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                               "Wait IRQ saved incorrect exception state");
            if (id == ARM11C || id == ARM11D)
                check(bool(core.interrupts.readCfg11MpBootcnt(i) & BIT(5)) == !(wait == 1 && masked),
                      "Masked IRQ marked WFE core as running");
            if (id == ARM9) core.interrupts.writeIrqIf(UINT32_MAX, 1);
            else core.interrupts.writeMpIpClear(0, UINT32_MAX, BIT(29));
            cpu.halt(0xFF);
        }
    }
    session.systemType = originalSystem; session.start(true);
}

static void testReturnEvents(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, data = 0x20060000, target = code + 0x100;
    struct Case { uint32_t opcode; bool event, system; };
    const Case cases[] = {
        {0xE320F004,true,false}, // SEV, including the issuing core.
        {0xBF40,true,false}, // Processor-specific Thumb SEV, same broadcast.
        {0xE1B0F000,true,false}, {0xE290F000,true,false}, {0xE250F000,true,false},
        {0xE8D28000,true,false}, // LDMIA r2,{pc}^
        {0xF8920A00,true,false}, {0xF8920A00,true,true}, // RFEIA r2
        {0x01B0F000,false,false}, // Failed EQ MOVS pc,r0
        {0xE121F001,false,false}, // MSR CPSR_c,r1
        {0xE8D20008,false,false}, // LDMIA r2,{r3}^
        {0xF57FF01F,false,false}, // CLREX
        {0xEF000000,false,false}, // Exception entry alone
        {0xF8CD051F,false,false}, // SRSIA sp,#System
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(CpuId(i), 1, 0, 0, 0);
    }
    auto wfe = [&](CpuId id) {
        auto& cpu = core.arms[id]; cpu.unhalt(0xFF);
        cpu.debugWriteRegister("cpsr", 0xDF);
        core.memory.write<uint32_t>(id, code, 0xE320F002); // WFE
        cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step", "WFE event probe did not step");
        return bool(cpu.halted & BIT(1));
    };
    for (int emitter = ARM11A; emitter < ARM9; ++emitter)
    for (const auto& c : cases) for (bool waiting : {false,true}) {
        // Drain any previous event, including the return's local event.
        for (int peer = ARM11A; peer < ARM9; ++peer) {
            wfe(CpuId(peer)); check(wfe(CpuId(peer)), "WFE failed to consume event");
            core.arms[peer].halt(0xFF);
            if (!waiting) core.arms[peer].unhalt(BIT(1));
        }
        CpuId id = CpuId(emitter); auto& cpu = core.arms[id]; cpu.unhalt(0xFF);
        cpu.debugWriteRegister("cpsr", 0xDF); cpu.debugWriteRegister("sp", data + 0x20);
        cpu.debugWriteRegister("cpsr", (c.system ? 0xDF : 0xD3) | (c.opcode <= 0xFFFF ? BIT(5) : 0));
        if (!c.system) cpu.debugWriteRegister("spsr", 0xDF);
        cpu.debugWriteRegister("r0", target); cpu.debugWriteRegister("r1", 0xD3);
        cpu.debugWriteRegister("r2", data); cpu.debugWriteRegister("lr", target);
        core.memory.write<uint32_t>(id, data, target); core.memory.write<uint32_t>(id, data + 4, 0xDF);
        core.memory.write<uint32_t>(id, code, c.opcode); cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step", "Return event instruction did not step");
        for (int peer = ARM11A; peer < ARM9; ++peer) if (peer != emitter && waiting)
            check(bool(core.arms[peer].halted & BIT(1)) == !c.event, "Return event failed to wake peer or negative control woke it");
        cpu.halt(BIT(7));
        for (int peer = ARM11A; peer < ARM9; ++peer) {
            // A wake from sleep retains the event for the following WFE too.
            bool pending = c.event;
            check(wfe(CpuId(peer)) == !pending, "Return event register mismatch");
            check(wfe(CpuId(peer)), "Return event was not consumed exactly once");
            core.arms[peer].halt(0xFF);
        }
    }
    session.systemType = originalSystem; session.start(true);
}

static void testBlockAbortRestart(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t code = 0x20030000, table = 0x20080000, coarse = 0x20090000;
    const uint32_t physical = 0x20060FFC;
    struct Case { uint32_t opcode; bool thumb, store, stack; int offset, delta; };
    std::vector<Case> cases;
    for (bool load : {false,true}) for (bool up : {false,true}) for (bool pre : {false,true})
    for (bool wb : {false,true}) for (bool user : {false,true}) {
        uint32_t opcode = 0xE8020003 | (load ? BIT(20) : 0) | (up ? BIT(23) : 0) |
            (pre ? BIT(24) : 0) | (wb ? BIT(21) : 0) | (user ? BIT(22) : 0);
        cases.push_back({opcode, false, !load, false, up ? (pre ? 4 : 0) : (pre ? -8 : -4), wb ? (up ? 8 : -8) : 0});
    }
    cases.push_back({0xCA03,true,false,false,0,8});
    cases.push_back({0xC203,true,true,false,0,8});
    cases.push_back({0xBC03,true,false,true,0,8});
    cases.push_back({0xB403,true,true,true,-8,-8});
    cases.push_back({0xBD01,true,false,true,0,8}); // POP {r0,pc}
    cases.push_back({0xB501,true,true,true,-8,-8}); // PUSH {r0,lr}
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        const uint32_t first = id == ARM9 ? physical : 0x40000FFC;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0);
        if (id == ARM9) {
            for (unsigned region = 0; region < 8; ++region) cp.writeReg(id, 6, region, 0, 0);
            cp.writeReg(id, 6, 0, 0, code | 23); // Executable 4 KiB code region.
            cp.writeReg(id, 5, 0, 3, 3);
            cp.writeReg(id, 1, 0, 0, BIT(0));
        } else {
            core.memory.write<uint32_t>(id, table + 0x800, 0x20000C02);
            core.memory.write<uint32_t>(id, table + 0x1000, coarse | 1);
            cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
        }
        for (const auto& c : cases) for (unsigned faultWord = 0; faultWord < 2; ++faultWord)
        for (bool permission : {false,true}) {
            uint32_t base = first - c.offset, status = 0xDF | (c.thumb ? BIT(5) : 0);
            bool popPc = c.opcode == 0xBD01, pushLr = c.opcode == 0xB501;
            uint32_t second = popPc ? code + 0x101 : 0x12340001;
            for (unsigned page = 0; page < 2; ++page) {
                uint32_t descriptor = (0x20060000 + page * 0x1000) | 0x32;
                if (page == faultWord) descriptor = permission ? descriptor & ~0x30U : 0;
                if (id == ARM9)
                    cp.writeReg(id, 6, page + 1, 0, page == faultWord && !permission ? 0 :
                        (0x20060000 + page * 0x1000) | 23);
                else core.memory.write<uint32_t>(id, coarse + page * 4, descriptor);
            }
            if (id == ARM9) cp.writeReg(id, 5, 0, 2, 0x333 & ~(0xFU << ((faultWord + 1) * 4)));
            core.memory.write<uint32_t>(id, physical, 0x12340000);
            core.memory.write<uint32_t>(id, physical + 4, second);
            if (id != ARM9) cp.mmuInvalidate(id);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xABCD0000); cpu.debugWriteRegister("r1", 0xABCD0001);
            cpu.debugWriteRegister("lr", 0xABCD0001);
            cpu.debugWriteRegister(c.stack ? "sp" : "r2", base);
            if (c.thumb) core.memory.write<uint16_t>(id, code, c.opcode);
            else core.memory.write<uint32_t>(id, code, c.opcode);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10, "Block transfer did not abort");
            check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8,
                  "Block abort return context incorrect");
            if (id != ARM9) check(cp.readReg(id, 5, 0, 0) == ((permission ? 15U : 7U) | (c.store ? BIT(11) : 0)) &&
                  cp.readReg(id, 6, 0, 0) == first + faultWord * 4, "Block abort status/address incorrect");
            // Restore the interrupted bank before inspecting SP and reissuing.
            cpu.debugWriteRegister("cpsr", status);
            check(cpu.debugReadRegister(c.stack ? "sp" : "r2") == base, "Block abort failed to restore base");
            for (unsigned page = 0; page < 2; ++page) {
                if (id == ARM9) cp.writeReg(id, 6, page + 1, 0, (0x20060000 + page * 0x1000) | 23);
                else core.memory.write<uint32_t>(id, coarse + page * 4, (0x20060000 + page * 0x1000) | 0x32);
            }
            if (id == ARM9) cp.writeReg(id, 5, 0, 2, 0x333);
            if (id != ARM9) cp.mmuInvalidate(id);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (popPc ? code + 0x100 : code + (c.thumb ? 2 : 4)),
                  "Block retry completion/branch incorrect");
            check(cpu.debugReadRegister(c.stack ? "sp" : "r2") == base + c.delta, "Block retry writeback incorrect");
            check(cpu.debugReadRegister("r0") == (c.store ? 0xABCD0000 : 0x12340000), "Block retry first payload incorrect");
            if (!popPc && !pushLr)
                check(cpu.debugReadRegister("r1") == (c.store ? 0xABCD0001 : second), "Block retry second payload incorrect");
            check(core.memory.read<uint32_t>(id, physical) == (c.store ? 0xABCD0000 : 0x12340000) &&
                  core.memory.read<uint32_t>(id, physical + 4) == (c.store ? 0xABCD0001 : second), "Block retry memory incorrect");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testBlockAlignment(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000;
    struct Case { uint32_t opcode; bool thumb, write, stack, wb; int first, delta; unsigned count; };
    std::vector<Case> cases;
    for (bool load : {false, true}) for (bool up : {false, true})
    for (bool pre : {false, true}) for (bool wb : {false, true}) for (bool user : {false, true}) {
        uint32_t opcode = 0xE8020003 | (load ? BIT(20) : 0) | (up ? BIT(23) : 0) |
            (pre ? BIT(24) : 0) | (wb ? BIT(21) : 0) | (user ? BIT(22) : 0);
        cases.push_back({opcode, false, !load, false, wb, up ? (pre ? 4 : 0) : (pre ? -8 : -4), up ? 8 : -8, 2});
    }
    cases.push_back({0xCA03, true, false, false, true, 0, 8, 2}); // LDMIA r2!,{r0,r1}
    cases.push_back({0xC203, true, true, false, true, 0, 8, 2});
    cases.push_back({0xBC03, true, false, true, true, 0, 8, 2});
    cases.push_back({0xB403, true, true, true, true, -8, -8, 2});
    cases.push_back({0xBD03, true, false, true, true, 0, 12, 3}); // POP with PC
    cases.push_back({0xB503, true, true, true, true, -12, -12, 3}); // PUSH with LR
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (unsigned mode = 1; mode < 4; ++mode)
        for (unsigned off = 0; off < 4; ++off)
        for (const auto& c : cases) {
            uint32_t base = data + 64 + off, first = base + c.first;
            uint32_t status = 0xD3 | (c.thumb ? BIT(5) : 0);
            cp.writeReg(id, 1, 0, 0, (mode & 1 ? BIT(1) : 0) | (mode & 2 ? BIT(22) : 0));
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x11223344);
            cpu.debugWriteRegister("r2", base);
            cpu.debugWriteRegister("sp", base);
            cpu.debugWriteRegister("lr", 0x12345679);
            for (unsigned n = 0; n < 32; ++n) core.memory.write<uint32_t>(id, data + n*4, 0x12340000 + n);
            if (!off && c.opcode == 0xBD03) core.memory.write<uint32_t>(id, first + 8, (code + 0x100) | 1);
            uint8_t before[128];
            for (unsigned n = 0; n < 128; ++n) before[n] = core.memory.read<uint8_t>(id, data + n);
            uint32_t expected0 = core.memory.read<uint32_t>(id, first & ~3U);
            uint32_t expected1 = core.memory.read<uint32_t>(id, (first & ~3U) + 4);
            cp.writeReg(id, 5, 0, 0, 0xD);
            core.memory.write<uint32_t>(id, code, c.opcode);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Block alignment instruction did not execute");
            if (off) {
                check(cpu.debugPc() == 0x10 && cp.readReg(id, 5, 0, 0) == (1U | (c.write ? BIT(11) : 0)) &&
                      cp.readReg(id, 6, 0, 0) == first, "Block alignment fault/vector/address incorrect");
                check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8,
                      "Block alignment abort saved wrong state");
                check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x11223344,
                      "Block alignment fault partially loaded registers");
                cpu.debugWriteRegister("cpsr", status); // Inspect the caller's banked SP/LR.
                check(cpu.debugReadRegister("sp") == base && cpu.debugReadRegister("lr") == 0x12345679 &&
                      cpu.debugReadRegister("r2") == base, "Block alignment fault committed writeback");
            } else {
                check(cpu.debugPc() == (c.opcode == 0xBD03 ? code + 0x100 : code + (c.thumb ? 2 : 4)) &&
                      cp.readReg(id, 5, 0, 0) == 0xD, "Aligned block transfer faulted or branched incorrectly");
                check(cpu.debugReadRegister(c.stack ? "sp" : "r2") == base + (c.wb ? c.delta : 0),
                      "Aligned block transfer writeback incorrect");
                if (!c.write) check(cpu.debugReadRegister("r0") == expected0 && cpu.debugReadRegister("r1") == expected1,
                                    "Aligned block load data incorrect");
            }
            for (unsigned n = 0; n < 128; ++n) {
                uint8_t expected = before[n];
                if (!off && c.write && data + n >= first && data + n < first + 4*c.count) {
                    unsigned byte = data + n - first;
                    uint32_t value = byte < 4 ? 0xAABBCCDD : byte < 8 ? 0x11223344 : 0x12345679;
                    expected = value >> (8*(byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "Block alignment fault/store corrupted memory");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testReturnStateAlignment(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000, target = code + 0x100;
    const int offsets[] = {-4, 0, -8, 4};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (unsigned control = 1; control < 4; ++control)
        for (unsigned off = 0; off < 4; ++off)
        for (unsigned mode = 0; mode < 4; ++mode)
        for (bool wb : {false, true})
        for (bool store : {false, true})
        for (unsigned bank : {0x11U, 0x12U, 0x13U, 0x17U, 0x1BU, 0x1FU}) {
            if (!store && bank != 0x1F) continue;
            uint32_t base = data + 64 + off, first = base + offsets[mode];
            uint32_t saved = 0x600000DF | ((mode & 1) ? BIT(5) : 0);
            cp.writeReg(id, 1, 0, 0, (control & 1 ? BIT(1) : 0) | (control & 2 ? BIT(22) : 0));
            cpu.debugWriteRegister("cpsr", 0xC0 | bank);
            cpu.debugWriteRegister("sp", base);
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r2", base);
            cpu.debugWriteRegister("lr", 0x12345678);
            cpu.debugWriteRegister("spsr", saved);
            for (unsigned n = 0; n < 128; ++n) core.memory.write<uint8_t>(id, data + n, 0xCC);
            if (!store && !off) {
                core.memory.write<uint32_t>(id, first, target);
                core.memory.write<uint32_t>(id, first + 4, saved);
            }
            uint8_t before[128];
            for (unsigned n = 0; n < 128; ++n) before[n] = core.memory.read<uint8_t>(id, data + n);
            uint32_t opcode = (store ? 0xF84D0500 | bank : 0xF8120A00) | (mode << 23) | (wb ? BIT(21) : 0);
            core.memory.write<uint32_t>(id, code, opcode);
            cp.writeReg(id, 5, 0, 0, 0xD);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "RFE/SRS alignment instruction did not execute");
            if (off) {
                check(cpu.debugPc() == 0x10 && cp.readReg(id, 5, 0, 0) == (1U | (store ? BIT(11) : 0)) &&
                      cp.readReg(id, 6, 0, 0) == first, "RFE/SRS alignment fault address/status incorrect");
                check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == code + 8,
                      "RFE/SRS alignment fault corrupted exception state");
                cpu.debugWriteRegister("cpsr", 0xD3);
                check(cpu.debugReadRegister("lr") == 0x12345678 && cpu.debugReadRegister("spsr") == saved,
                      "RFE/SRS alignment fault modified caller return state");
            } else {
                check(cpu.debugPc() == (store ? code + 4 : target) && cpu.cpsr == (store ? 0xD3U : saved) &&
                      cp.readReg(id, 5, 0, 0) == 0xD, "Aligned RFE/SRS produced wrong PC/status");
            }
            uint32_t expectedBase = base + ((!off && wb) ? ((mode & 1) ? 8 : -8) : 0);
            if (store) {
                cpu.debugWriteRegister("cpsr", 0xC0 | bank);
                check(cpu.debugReadRegister("sp") == expectedBase, "SRS alignment/writeback changed target stack incorrectly");
            } else check(cpu.debugReadRegister("r2") == expectedBase, "RFE alignment/writeback changed base incorrectly");
            for (unsigned n = 0; n < 128; ++n) {
                uint8_t expected = before[n];
                if (!off && store && data + n >= first && data + n < first + 8) {
                    unsigned byte = data + n - first;
                    expected = (byte < 4 ? 0x12345678 : saved) >> (8 * (byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "SRS alignment fault partially wrote return frame");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testCp15MrcFlags(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned bits = 0; bits < 16; ++bits) for (unsigned initial = 0; initial < 16; ++initial)
        for (bool pc : {false,true}) for (bool execute : {false,true}) {
            unsigned cn = id == ARM9 ? 6 : 13, op2 = id == ARM9 ? 0 : 1;
            core.cp15.writeReg(id, cn, 0, op2, (bits << 28) | 0x0A5A5A50);
            uint32_t value = core.cp15.readReg(id, cn, 0, op2);
            uint32_t status = (initial << 28) | 0x080F00DF;
            uint32_t condition = execute ? 14 : (initial & 4) ? 1 : 0; // EQ/NE chosen to fail.
            uint32_t opcode = (condition << 28) | 0x0E100F10 | (cn << 16) | (op2 << 5) | (pc ? 0xF000 : 0);
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xE3A0102A);
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("r0", 0x12345678);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "MRC R15 incorrectly branched");
            check(cpu.cpsr == (execute && pc ? (status & 0x0FFFFFFF) | (value & 0xF0000000) : status),
                  "MRC did not preserve CPSR outside NZCV");
            check(cpu.debugReadRegister("r0") == (execute && !pc ? value : 0x12345678), "MRC ordinary destination incorrect");
            check(session.advance(id) == "step" && cpu.debugReadRegister("r1") == 42, "MRC did not continue sequential execution");
        }
        // Privilege rejection must occur before committing the flags.
        core.memory.write<uint32_t>(id, code, 0xEE11FF10); // MRC p15,0,r15,c1,c0,0
        cpu.debugWriteRegister("cpsr", 0xA80F00D0); cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step" && cpu.debugPc() == 4 && cpu.debugReadRegister("spsr") == 0xA80F00D0,
              "Rejected MRC R15 changed flags before exception");
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testCp15ReservedOpcodes(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.systemType = 2; session.trapUnhandled = 0; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        auto fault = [&](uint32_t opcode, bool execute) {
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cpu.debugWriteRegister("cpsr", 0xDF);
            cpu.debugWriteRegister("r0", 0x12345678); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (execute ? 4U : code + 4),
                  "Reserved CP15 opcode did not honor undefined/condition");
            check(cpu.debugReadRegister("r0") == 0x12345678, "Reserved CP15 read changed destination");
            if (execute) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xDF,
                               "Reserved CP15 exception context incorrect");
        };
        // CP15_CENSUS-SYS run 510815-135025: 1106 of 16384 MRCs complete.
        // Flattened index = ((opc1*16+CRn)*16+CRm)*8+opc2.
        const unsigned readRanges[][2] = {{0,23},{128,135},{256,263},{384,391},{640,641},{768,769},{928,935},{1152,1152},{1280,1287},{1296,1303},{1664,1668},{1920,2047},{3968,4095},{6016,6143},{8064,8191},{10112,10239},{12160,12287},{14208,14335},{16256,16383}};
        const uint32_t ids[] = {0x410FB025,0x1D152152,0x410FB025,0x00000800,0x410FB025,0x00000000,0x410FB025,0x410FB025,0x00000111,0x00000001,0x00000002,0x00000000,0x01100103,0x10020302,0x01222000,0x00000000,0x00100011,0x12002111,0x11221011,0x01102131,0x00000141,0x00000000,0x00000000,0x00000000};
        for (unsigned index = 0; index < 16384; ++index) for (bool execute : {false,true}) {
            bool accepted = false;
            for (const auto& range : readRanges)
                if (index >= range[0] && index <= range[1]) accepted = true;
            unsigned op1 = index >> 11, cn = (index >> 7) & 15;
            unsigned cm = (index >> 3) & 15, cp = index & 7;
            uint32_t opcode = 0xEE100F10 | (op1 << 21) | (cn << 16) | (cp << 5) | cm;
            if (!accepted) { fault(opcode, execute); continue; }
            cpu.debugWriteRegister("cpsr", 0xDF); cpu.debugWriteRegister("r0", 0x12345678);
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4,
                  "Hardware-accepted CP15 read trapped");
            if (!execute) check(cpu.debugReadRegister("r0") == 0x12345678, "Failed CP15 condition wrote result");
            else if (index < 24) check(cpu.debugReadRegister("r0") == (index == 5 ? uint32_t(id) : ids[index]),
                                      "Hardware CP15 feature/ID result mismatch");
            else if (op1 == 0 && cn == 1 && cm == 0 && cp >= 4)
                check(cpu.debugReadRegister("r0") == core.cp15.readReg(id, 1, 0, cp - 4),
                      "CP15 control read alias mismatch");
        }
        for (unsigned op1 = 1; op1 < 8; ++op1) for (unsigned cn = 0; cn < 15; ++cn)
        for (bool execute : {false,true}) fault(0xEE100F10 | (op1 << 21) | (cn << 16), execute);
        const uint32_t protectedRegs[] = {0x010000,0x010001,0x010002,0x020000,0x020001,0x020002,
            0x030000,0x050000,0x050001,0x060000,0x060001,0x070400,0x0A0200,0x0A0201,
            0x0D0000,0x0D0001,0x0D0002,0x0D0003,0x0D0004};
        std::vector<uint32_t> before;
        for (uint32_t reg : protectedRegs)
            before.push_back(core.cp15.readReg(id, reg >> 16, (reg >> 8) & 15, reg & 7));
        // DDI0360F Table 3-2: all ordinary write banks use opcode1=0.
        // Hardware CACHE_OPS additionally confirms every c7/c8 nonzero case.
        for (unsigned op1 = 1; op1 < 8; ++op1) for (unsigned cn = 0; cn < 15; ++cn)
        for (unsigned cm = 0; cm < 16; ++cm) for (unsigned op2 = 0; op2 < 8; ++op2)
        for (bool execute : {false,true}) fault(0xEE000F10 | (op1 << 21) | (cn << 16) | (op2 << 5) | cm, execute);
        for (unsigned n = 0; n < before.size(); ++n) {
            uint32_t reg = protectedRegs[n];
            check(core.cp15.readReg(id, reg >> 16, (reg >> 8) & 15, reg & 7) == before[n],
                  "Reserved CP15 write changed control/register state");
        }
        // CACHE_OPS-SYS, run 510815-135025 build 8f5142b65885:
        // inclusive ranges of completing c7 encodings, indexed by CRm*8+opc2.
        const unsigned ranges[][2] = {{4,4},{40,42},{44,44},{46,50},
            {56,71},{80,82},{84,85},{88,95},{112,114},{120,127}};
        for (unsigned cn : {7U,8U}) for (unsigned index = 0; index < 128; ++index)
        for (bool execute : {false,true}) {
            bool accepted = cn == 8;
            for (const auto& range : ranges)
                if (cn == 7 && index >= range[0] && index <= range[1]) accepted = true;
            uint32_t opcode = 0xEE000F10 | (cn << 16) | ((index & 7) << 5) | (index >> 3);
            if (!accepted) { fault(opcode, execute); continue; }
            cpu.unhalt(0xFF);
            cpu.debugWriteRegister("cpsr", 0xDF);
            cpu.debugWriteRegister("r0", 0x12345678);
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4,
                  "Hardware-accepted c7/c8 encoding unexpectedly trapped");
            check(cpu.debugReadRegister("r0") == 0x12345678, "Cache operation changed source register");
            // WFI is accepted but halts execution until an interrupt.
            cpu.unhalt(0xFF);
        }
        for (unsigned op1 = 0; op1 < 16; ++op1) for (unsigned cm = 0; cm < 16; ++cm)
        for (bool execute : {false,true}) fault(0xEC410F00 | (op1 << 4) | cm, execute);
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testParTlbConsistency(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x21080000, va = 0x40000000;
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cp = core.cp15;
        core.arms[id].debugWriteRegister("cpsr", 0xDF);
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23)); cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        cp.writeReg(id, 5, 0, 0, 0x877); cp.writeReg(id, 5, 0, 1, 0x100F);
        cp.writeReg(id, 6, 0, 0, 0x12345678);
        core.memory.write<uint32_t>(id, 0x20000000, 0x11111111);
        core.memory.write<uint32_t>(id, 0x20100000, 0x22222222);
        auto query = [&](uint32_t expected) {
            cp.writeReg(id, 7, 8, 0, va);
            check(cp.readReg(id, 7, 4, 0) == expected, "PAR disagrees with cached translation");
            check(cp.readReg(id, 5, 0, 0) == 0x877 && cp.readReg(id, 5, 0, 1) == 0x100F &&
                  cp.readReg(id, 6, 0, 0) == 0x12345678, "PAR query changed abort registers");
        };
        cp.writeReg(id, 13, 0, 1, 1);
        core.memory.write<uint32_t>(id, table + (va >> 18), 0x20020C02); // nG, ASID 1
        query(0x20000100);
        core.memory.write<uint32_t>(id, table + (va >> 18), 0x20120C02);
        query(0x20000100);
        check(cp.read<uint32_t>(id, va) == 0x11111111, "PAR fill was not shared with data TLB");
        cp.writeReg(id, 13, 0, 1, 2); query(0x20100100);
        core.memory.write<uint32_t>(id, table + (va >> 18), 0);
        query(0x20100100);
        cp.writeReg(id, 8, 7, 1, va | 2); query(0xB);
        // A query must use a locked translation even with its descriptor gone.
        core.memory.write<uint32_t>(id, table + (va >> 18), 0x20020C02);
        cp.writeReg(id, 10, 0, 0, 1);
        check(cp.read<uint32_t>(id, va) == 0x11111111, "PAR lockdown fixture did not fill");
        cp.writeReg(id, 10, 0, 0, 0);
        core.memory.write<uint32_t>(id, table + (va >> 18), 0);
        cp.writeReg(id, 8, 7, 0, 0); query(0x20000100);
        cp.writeReg(id, 8, 7, 1, va | 2); query(0xB);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testLockdownMappingFormats(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x21080000, coarse = 0x21084000;
    const uint32_t va = 0x40000000, pa = 0x20000000;
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cp = core.cp15; auto& cpu = core.arms[id];
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23)); cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 13, 0, 1, 3);
        for (unsigned format = 0; format < 3; ++format) for (bool xn : {false,true})
        for (unsigned bank : {5U,6U,7U}) {
            cpu.debugWriteRegister("cpsr", 0xDF); cp.writeReg(id, 3, 0, 0, 1);
            cp.writeReg(id, 8, 7, 3, va); cp.writeReg(id, 10, 0, 0, 0);
            unsigned size = format == 0 ? 0x1000 : format == 1 ? 0x10000 : 0x1000000;
            uint32_t first = coarse | 1;
            // Privileged read-only, non-global descriptor, optionally XN.
            uint32_t second = pa | 0xA10 | (format == 0 ? 2 | unsigned(xn) : 1 | (xn ? BIT(15) : 0));
            if (format == 2) first = pa | BIT(18) | BIT(17) | BIT(15) | BIT(10) | 2 | (xn ? BIT(4) : 0);
            for (unsigned n = 0; n < (format == 2 ? 16U : 1U); ++n)
                core.memory.write<uint32_t>(id, table + (va >> 18) + n * 4, first);
            for (unsigned n = 0; n < (format == 1 ? 16U : 1U); ++n)
                core.memory.write<uint32_t>(id, coarse + n * 4, second);
            core.memory.write<uint32_t>(id, pa + 0x20, 0x12345678);
            core.memory.write<uint32_t>(id, pa + size - 4, 0x87654321);
            cp.writeReg(id, 10, 0, 0, 1);
            check(cp.read<uint32_t>(id, va + 0x20) == 0x12345678, "Lockdown format fill failed");
            cp.writeReg(id, 10, 0, 0, 0);
            if (format == 2) {
                for (unsigned n = 0; n < 16; ++n) core.memory.write<uint32_t>(id, table + (va >> 18) + n * 4, 0);
            } else for (unsigned n = 0; n < 16; ++n) core.memory.write<uint32_t>(id, coarse + n * 4, 0);
            cp.writeReg(id, 8, bank, 0, 0);
            check(cp.read<uint32_t>(id, va + size - 4) == 0x87654321, "Locked descriptor lost full address coverage");
            unsigned permission = format == 2 ? 13 : 15;
            bool failed = false;
            try { cp.write<uint32_t>(id, va + 0x20, 0); }
            catch (const ArmMemoryFault& e) { failed = e.status == permission && e.write; }
            check(failed && core.memory.read<uint32_t>(id, pa + 0x20) == 0x12345678, "Lockdown lost write protection");
            failed = false;
            try { cp.read<uint32_t>(id, va + 0x20, true); }
            catch (const ArmMemoryFault& e) { failed = e.status == permission; }
            check(failed, "Lockdown lost privileged-only protection");
            failed = false;
            try { check(cp.readCode<uint32_t>(id, va + 0x20) == 0x12345678, "Locked fetch used wrong physical address"); }
            catch (const ArmMemoryFault& e) { failed = e.status == permission; }
            check(failed == xn, "Lockdown lost execute-never attribute");
            cp.writeReg(id, 8, bank, 1, (va + size - 4) | 4); // Wrong ASID.
            check(cp.read<uint32_t>(id, va + 0x20) == 0x12345678, "Wrong ASID evicted locked format");
            cp.writeReg(id, 8, bank, 1, ((va + size - 4) & ~0xFFU) | 3);
            failed = false;
            try { cp.read<uint32_t>(id, va + 0x20); }
            catch (const ArmMemoryFault& e) { failed = e.status == (format == 2 ? 5U : 7U); }
            check(failed, "MVA invalidation retained locked mapping format");
        }
    }
    session.systemType = originalSystem; session.start(true);
}

static void testTlbLockdown(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x20080000;
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cp = core.cp15;
        core.arms[id].debugWriteRegister("cpsr", 0xDF);
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23)); cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1); cp.writeReg(id, 13, 0, 1, 1);
        check(cp.readReg(id, 10, 0, 0) == 0, "TLB lockdown reset incorrect");
        // A previously cached instruction translation must stay cached while a
        // data walk fills a locked entry; otherwise a fetch replaces that entry.
        core.memory.write<uint32_t>(id, table + (0x60000000 >> 18), 0x20000C02);
        cp.readCode<uint32_t>(id, 0x60030000);

        cp.writeReg(id, 10, 0, 0, UINT32_MAX);
        check(cp.readReg(id, 10, 0, 0) == 0x1C000001, "TLB lockdown write mask differs from hardware");
        for (unsigned slot = 0; slot < 8; ++slot) {
            uint32_t va = 0x40000000 + slot * 0x100000, pa = 0x20000000 + slot * 0x100000;
            core.memory.write<uint32_t>(id, table + (va >> 18), pa | 0xC02 | (slot & 1 ? BIT(17) : 0));
            core.memory.write<uint32_t>(id, pa, 0xABCD0000 + slot);
            core.memory.write<uint32_t>(id, pa + 0x1000, 0xDCBA0000 + slot);
            cp.writeReg(id, 10, 0, 0, (slot << 26) | 1);
            check(cp.read<uint32_t>(id, va) == 0xABCD0000 + slot, "Lockdown fill failed");
            cp.readCode<uint32_t>(id, 0x60030000);
            core.memory.write<uint32_t>(id, table + (va >> 18), 0);
        }
        cp.writeReg(id, 10, 0, 0, 0);
        cp.writeReg(id, 8, 7, 0, 0);
        for (unsigned slot = 0; slot < 8; ++slot) {
            uint32_t va = 0x40000000 + slot * 0x100000;
            check(cp.read<uint32_t>(id, va) == 0xABCD0000 + slot &&
                  cp.read<uint32_t>(id, va + 0x1000) == 0xDCBA0000 + slot,
                  "Full invalidation lost locked translation or descriptor coverage");
        }
        auto missing = [&](uint32_t va) {
            bool fault = false;
            try { cp.read<uint32_t>(id, va); }
            catch (const ArmMemoryFault& e) { fault = e.address == va && e.status == 5; }
            check(fault, "Targeted invalidation retained locked translation");
        };
        cp.writeReg(id, 8, 7, 1, 0x40100002); // Wrong ASID leaves slot 1.
        check(cp.read<uint32_t>(id, 0x40100000) == 0xABCD0001, "Wrong ASID invalidated locked translation");
        cp.writeReg(id, 8, 7, 1, 0x40100001); missing(0x40100000); missing(0x40101000);
        cp.writeReg(id, 8, 7, 3, 0x40200000); missing(0x40200000);
        cp.writeReg(id, 8, 7, 2, 1); missing(0x40300000);
        check(cp.read<uint32_t>(id, 0x40400000) == 0xABCD0004, "ASID invalidation removed global locked entry");
        // Reuse victim zero for another translation; old software fragments
        // must not keep the evicted mapping alive after a full invalidation.
        core.memory.write<uint32_t>(id, table + (0x50000000 >> 18), 0x20000C02);
        cp.writeReg(id, 10, 0, 0, 1);
        check(cp.read<uint32_t>(id, 0x50000000) == 0xABCD0000, "Lockdown victim replacement failed");
        cp.writeReg(id, 10, 0, 0, 0); cp.writeReg(id, 8, 7, 0, 0);
        missing(0x40000000);
        check(cp.read<uint32_t>(id, 0x40600000) == 0xABCD0006, "Victim replacement lost unrelated locked slot");
    }
    session.start(true);
    for (int i = 0; i < 4; ++i) check(session.core->cp15.readReg(CpuId(i), 10, 0, 0) == 0,
                                     "Lockdown register survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testCp15HardwareWriteMasks(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    // CP15_WRITE-SYS cases 15/16 and 27/28, run 261015-221630.
    struct Register { unsigned cn, op2; uint32_t mask; };
    const Register regs[] = {{5,1,0x100F},{2,1,0xFFFFC01A}};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& cp = core.cp15;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0);
        for (const auto& reg : regs) for (unsigned bit = 0; bit < 34; ++bit)
        for (bool user : {false,true}) for (bool execute : {false,true}) {
            cp.writeReg(id, reg.cn, 0, reg.op2, reg.mask);
            uint32_t input = bit < 32 ? BIT(bit) : bit == 32 ? UINT32_MAX : 0;
            uint32_t opcode = 0xEE000F10 | (reg.cn << 16) | (reg.op2 << 5);
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            uint32_t status = user ? 0xD0 : 0xDF;
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("r0", input);
            cpu.debugWriteRegister("pc", code);
            bool fault = execute && user;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "Masked CP15 write privilege/condition incorrect");
            if (fault) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == status,
                             "Masked CP15 write exception context incorrect");
            cpu.debugWriteRegister("cpsr", 0xDF);
            core.memory.write<uint32_t>(id, code, opcode | BIT(20) | BIT(12)); // MRC r1
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r1") ==
                (execute && !user ? input & reg.mask : reg.mask), "CP15 write mask differs from hardware");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testTexRemap(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x20080000, address = 0x40101234;
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cp = core.cp15;
        check(cp.readReg(id, 10, 2, 0) == 0x98AA4 && cp.readReg(id, 10, 2, 1) == 0x44E048E0,
              "Memory remap reset values incorrect");
        cp.writeReg(id, 10, 2, 0, UINT32_MAX); cp.writeReg(id, 10, 2, 1, UINT32_MAX);
        check(cp.readReg(id, 10, 2, 0) == 0xF0000 && cp.readReg(id, 10, 2, 1) == 0xCFFFCFFF,
              "Memory remap all-ones readback differs from hardware");
        cp.writeReg(id, 10, 2, 0, 0x98866); cp.writeReg(id, 10, 2, 1, 0x44E248E1);
        check(cp.readReg(id, 10, 2, 0) == 0x98866 && cp.readReg(id, 10, 2, 1) == 0x44E248E1,
              "Memory remap defined fields lost");
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        const unsigned encodings[] = {0,3,4,8};
        const unsigned ordinary[] = {0x100,0xBC,0x80,0x40};
        const unsigned remapped[] = {0x98,0x140,0x100,0x98};
        for (unsigned n = 0; n < 4; ++n) for (bool enabled : {false,true}) {
            core.memory.write<uint32_t>(id, table + ((address >> 18) & 0x3FFC),
                0x20000C02 | ((encodings[n] >> 2) << 12) | ((encodings[n] & 3) << 2));
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23) | (enabled ? BIT(28) : 0));
            cp.mmuInvalidate(id);
            for (unsigned access = 0; access < 4; ++access) {
                cp.writeReg(id, 7, 8, access, address);
                check(cp.readReg(id, 7, 4, 0) == (0x20001000 | (enabled ? remapped[n] : ordinary[n])),
                      "TEX remap result differs from captured hardware");
            }
        }
        // Independently vary the S=0/S=1 selectors for Normal and Device.
        for (unsigned type : {1U,2U}) for (unsigned selectors = 0; selectors < 4; ++selectors)
        for (unsigned shared = 0; shared < 2; ++shared) {
            cp.writeReg(id, 10, 2, 0, type | (selectors << (type == 1 ? 16 : 18)));
            cp.writeReg(id, 10, 2, 1, 0x00020001);
            core.memory.write<uint32_t>(id, table + ((address >> 18) & 0x3FFC), 0x20000C02 | (shared << 16));
            cp.mmuInvalidate(id);
            cp.writeReg(id, 7, 8, 0, address);
            unsigned low = (type == 1 ? 0x40 : 0x98) | (((selectors >> shared) & 1) << 8);
            check(cp.readReg(id, 7, 4, 0) == (0x20001000 | low), "TEX remap shareability selection incorrect");
        }
    }
    session.start(true);
    for (int i = 0; i < 4; ++i) check(session.core->cp15.readReg(CpuId(i), 10, 2, 0) == 0x98AA4 &&
        session.core->cp15.readReg(CpuId(i), 10, 2, 1) == 0x44E048E0, "Memory remap state survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testParAttributes(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x20080000, coarse = 0x20084000, address = 0x40101234;
    // Hardware MMU_XLAT TEX/C/B results, followed by Table 5-4 policies.
    const unsigned encodings[] = {0,1,2,3,4,7,8,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31};
    const unsigned expected[] = {0x100,0x140,0xA8,0xBC,0x80,0x94,0x40,
        0x80,0x90,0xA0,0xB0,0x84,0x94,0xA4,0xB4,0x88,0x98,0xA8,0xB8,0x8C,0x9C,0xAC,0xBC};
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cp = core.cp15;
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23)); cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        for (unsigned format = 0; format < 4; ++format) for (bool shared : {false,true})
        for (unsigned n = 0; n < sizeof(encodings)/sizeof(encodings[0]); ++n) {
            unsigned tex = encodings[n] >> 2, cb = encodings[n] & 3;
            uint32_t first = 0, second = 0;
            if (format < 2) first = 0x20000C02 | (tex << 12) | (cb << 2) |
                (shared ? BIT(16) : 0) | (format ? BIT(18) | (15 << 5) : 0);
            else {
                first = coarse | 1;
                second = 0x20000030 | (cb << 2) | (shared ? BIT(10) : 0) |
                    (format == 2 ? 2 | (tex << 6) : 1 | (tex << 12));
            }
            core.memory.write<uint32_t>(id, table + ((address >> 18) & 0x3FFC), first);
            core.memory.write<uint32_t>(id, coarse + ((address >> 10) & 0x3FC), second);
            cp.mmuInvalidate(id);
            unsigned low = expected[n] | (shared && encodings[n] != 8 ? 0x100 : 0);
            uint32_t physical = format == 1 ? 0x20101000 : format == 3 ? 0x20001000 : 0x20000000;
            // Section includes the low 20 VA bits, including bit 12.
            if (format == 0) physical = 0x20001000;
            for (unsigned access = 0; access < 4; ++access) {
                cp.writeReg(id, 7, 8, access, address);
                check(cp.readReg(id, 7, 4, 0) == (physical | low), "PAR memory attributes/physical address mismatch");
            }
        }
    }
    session.systemType = originalSystem; session.start(true);
}

static void testSwapPermissionFaults(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, table = 0x20080000, data = 0x20100000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& cp = core.cp15;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0);
        core.memory.write<uint32_t>(id, table + 0x800, 0x20000C02);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        for (unsigned access = 0; access < 3; ++access)
        for (bool byte : {false,true}) for (bool execute : {false,true}) {
            cp.writeReg(id, 1, 0, 0, 0);
            core.memory.write<uint32_t>(id, table + 0x804, access == 0 ? 0 : access == 1 ? 0x20100002 : 0x20100802);
            core.memory.write<uint32_t>(id, data, 0x11223344);
            uint32_t opcode = byte ? 0xE1420091 : 0xE1020091; // SWP[B] r0,r1,[r2]
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
            cp.writeReg(id, 5, 0, 0, 0); cp.writeReg(id, 6, 0, 0, 0);
            cpu.debugWriteRegister("cpsr", 0xD0);
            cpu.debugWriteRegister("r0", 0xAABBCCDD); cpu.debugWriteRegister("r1", 0x55667788);
            cpu.debugWriteRegister("r2", data); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (execute ? 0x10U : code + 4), "SWP permission/translation fault missing");
            check(cp.readReg(id, 5, 0, 0) == (execute ? access ? 0x80DU : 0x805U : 0) &&
                  cp.readReg(id, 6, 0, 0) == (execute ? data : 0), "SWP fault WnR/status/address incorrect");
            check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x55667788 &&
                  core.memory.read<uint32_t>(id, data) == 0x11223344, "Faulting SWP committed a partial result");
            if (execute) check(cpu.debugReadRegister("spsr") == 0xD0 && cpu.debugReadRegister("lr") == code + 8,
                               "SWP abort return state incorrect");
        }
        cp.writeReg(id, 1, 0, 0, 0); cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testExclusiveLoadFaults(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, table = 0x20080000, good = 0x20040000, bad = 0x20100000;
    const uint32_t loads[] = {0xE1D20F9F,0xE1F20F9F,0xE1920F9F,0xE1B20F9F};
    const uint32_t stores[] = {0xE1C23F90,0xE1E23F90,0xE1823F90,0xE1A23F90};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& cp = core.cp15;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0);
        core.memory.write<uint32_t>(id, table + 0x800, 0x20000C02);
        core.memory.write<uint32_t>(id, table + 0x804, 0);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
        auto step = [&](uint32_t opcode) {
            core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "Exclusive load fault probe did not step");
        };
        for (unsigned kind = 0; kind < 4; ++kind) for (bool held : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xDF); step(0xF57FF01F);
            core.memory.write<uint32_t>(id, good, 0x11223344);
            core.memory.write<uint32_t>(id, good + 4, 0x55667788);
            cpu.debugWriteRegister("r2", good);
            if (held) step(loads[kind]);
            cpu.debugWriteRegister("r0", 0xAABBCCDD); cpu.debugWriteRegister("r1", 0x12345678);
            cpu.debugWriteRegister("r2", bad); step(loads[kind]);
            check(cpu.debugPc() == 0x10 && cp.readReg(id, 5, 0, 0) == 5 && cp.readReg(id, 6, 0, 0) == bad,
                  "Exclusive load translation fault incorrect");
            check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x12345678,
                  "Faulting exclusive load changed destination");
            // Resume without CLREX: a fault must not move an old reservation
            // to the failed address or create a new reservation.
            cpu.debugWriteRegister("cpsr", 0xDF); cpu.debugWriteRegister("r2", good);
            step(stores[kind]);
            check(cpu.debugReadRegister("r3") == (held ? 0U : 1U), "Faulting LDREX corrupted reservation");
        }
        cp.writeReg(id, 1, 0, 0, 0); cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testExclusiveWriteFaults(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, table = 0x20080000, data = 0x20100000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& cp = core.cp15;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0);
        core.memory.write<uint32_t>(id, table + 0x800, 0x20000C02); // code: user RW section
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        for (bool mapped : {false,true}) for (bool execute : {false,true})
        for (uint32_t opcode : {0xE1C23F90U,0xE1E23F90U,0xE1823F90U,0xE1A23F90U}) {
            cp.writeReg(id, 1, 0, 0, 0);
            cpu.debugWriteRegister("cpsr", 0xD0);
            core.memory.write<uint32_t>(id, code, 0xF57FF01F); // CLREX
            cpu.debugWriteRegister("pc", code); check(session.advance(id) == "step", "Could not open exclusive monitor");
            core.memory.write<uint32_t>(id, table + 0x804, mapped ? 0x20100802 : 0); // user read-only or unmapped
            core.memory.write<uint32_t>(id, data, 0x11223344);
            core.memory.write<uint32_t>(id, data + 4, 0x55667788);
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
            cp.writeReg(id, 5, 0, 0, 0); cp.writeReg(id, 6, 0, 0, 0);
            cpu.debugWriteRegister("r0", 0xAAAAAAAA); cpu.debugWriteRegister("r1", 0xBBBBBBBB);
            cpu.debugWriteRegister("r2", data); cpu.debugWriteRegister("r3", 0xCCCCCCCC);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (execute ? 0x10U : code + 4),
                  "Open-monitor STREX skipped translation/write permission fault");
            check(cpu.debugReadRegister("r3") == 0xCCCCCCCC, "Faulting STREX changed status destination");
            check(cp.readReg(id, 5, 0, 0) == (execute ? mapped ? 0x80DU : 0x805U : 0) &&
                  cp.readReg(id, 6, 0, 0) == (execute ? data : 0), "STREX write fault status/address incorrect");
            if (execute) check(cpu.debugReadRegister("spsr") == 0xD0 && cpu.debugReadRegister("lr") == code + 8,
                               "STREX abort return state incorrect");
            check(core.memory.read<uint32_t>(id, data) == 0x11223344 &&
                  core.memory.read<uint32_t>(id, data + 4) == 0x55667788, "Faulting STREX modified memory");
        }
        cp.writeReg(id, 1, 0, 0, 0); cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testDataCacheLockdown(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    uint32_t retained[4] = {};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        check(core.cp15.readReg(id, 9, 0, 0) == 0xFFFFFFF0, "Data-cache lockdown reset incorrect");
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned ways = 0; ways < 16; ++ways) for (bool upper : {false,true})
        for (bool user : {false,true}) for (bool execute : {false,true}) {
            uint32_t input = ways | (upper ? 0xFFFFFFF0 : 0);
            uint32_t status = user ? 0xD0 : 0xDF;
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("r0", input);
            core.memory.write<uint32_t>(id, code, execute ? 0xEE090F10 : 0x0E090F10);
            cpu.debugWriteRegister("pc", code);
            bool fault = user && execute;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4),
                  "Data-cache lockdown write privilege/condition incorrect");
            if (execute && !user) retained[i] = ways;
            for (int peer = 0; peer < 4; ++peer)
                check(core.cp15.readReg(CpuId(peer), 9, 0, 0) == (retained[peer] | 0xFFFFFFF0),
                      "Data-cache lockdown state/read-as-one bits incorrect");
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("r1", 0x12345678);
            core.memory.write<uint32_t>(id, code, execute ? 0xEE191F10 : 0x0E191F10);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4),
                  "Data-cache lockdown read privilege/condition incorrect");
            check(cpu.debugReadRegister("r1") == (execute && !user ? retained[i] | 0xFFFFFFF0 : 0x12345678),
                  "Data-cache lockdown guest readback incorrect");
            if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                             "Data-cache lockdown fault context incorrect");
        }
        cpu.halt(0xFF);
    }
    session.start(true);
    for (int i = 0; i < 4; ++i)
        check(session.core->cp15.readReg(CpuId(i), 9, 0, 0) == 0xFFFFFFF0, "Data-cache lockdown survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testAuxiliaryControl(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    uint32_t retained[4] = {15,15,15,15};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        check(core.cp15.readReg(id, 1, 0, 1) == 15, "ACTLR reset value incorrect");
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned bit = 0; bit < 34; ++bit)
        for (bool user : {false,true}) for (bool execute : {false,true}) {
            uint32_t input = bit < 32 ? BIT(bit) : bit == 32 ? UINT32_MAX : 0x2F;
            uint32_t status = user ? 0xD0 : 0xDF;
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("r0", input);
            core.memory.write<uint32_t>(id, code, execute ? 0xEE010F30 : 0x0E010F30);
            cpu.debugWriteRegister("pc", code);
            bool fault = execute && user;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "ACTLR write privilege/condition incorrect");
            if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                             "ACTLR write fault context incorrect");
            if (execute && !user) retained[i] = input & 0x7F;
            for (int peer = 0; peer < 4; ++peer)
                check(core.cp15.readReg(CpuId(peer), 1, 0, 1) == retained[peer], "ACTLR write corrupted per-core state");
            // Privileged guest readback, including the hardware opc2=5 alias.
            cpu.debugWriteRegister("cpsr", 0xDF);
            for (uint32_t opcode : {0xEE111F30U,0xEE111FB0U}) {
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step" && cpu.debugReadRegister("r1") == retained[i], "ACTLR guest readback/alias mismatch");
            }
        }
        cpu.halt(0xFF);
    }
    session.start(true);
    for (int i = 0; i < 4; ++i) check(session.core->cp15.readReg(CpuId(i), 1, 0, 1) == 15, "ACTLR survived reset");
    session.systemType = originalSystem; session.start(true);
}

static void testCp15UserAccess(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.systemType = 2; session.trapUnhandled = 0;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    const uint32_t regs[] = {0x000000,0x000001,0x000005,0x000104,
        0x010000,0x010002,0x020000,0x020001,0x020002,0x030000,
        0x050000,0x050001,0x060000,0x060001,0x070400,0x070504,
        0x070A01,0x070A04,0x070A05,0x080700,0x0D0002,0x0D0003,0x0D0004};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        const uint32_t control = core.cp15.readReg(id, 1, 0, 0);
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        for (uint32_t reg : regs) for (bool write : {false,true})
        for (unsigned op1 = 0; op1 < 8; ++op1) for (bool execute : {false,true}) {
            core.cp15.writeReg(id, 13, 0, 2, 0x12345678);
            core.cp15.writeReg(id, 13, 0, 3, 0x87654321);
            core.cp15.writeReg(id, 13, 0, 4, 0xAABBCCDD);
            bool allowed = op1 == 0 && (write ? reg == 0x0D0002 || reg == 0x070504 ||
                reg == 0x070A04 || reg == 0x070A05 : reg == 0x0D0002 || reg == 0x0D0003);
            uint32_t op = (write ? 0x0E000F10 : 0x0E100F10) | (op1 << 21) |
                (reg & 0xF0000) | ((reg >> 8) & 15) | ((reg & 7) << 5) |
                (execute ? 0x10000000 : 0);
            core.memory.write<uint32_t>(id, code, op);
            cpu.debugWriteRegister("cpsr", 0xD0); cpu.debugWriteRegister("r0", 0x55555555);
            cpu.debugWriteRegister("pc", code);
            bool fault = execute && !allowed;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "CP15 User privilege gate incorrect");
            if (fault) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xD0,
                             "CP15 User fault context incorrect");
            uint32_t expected = execute && allowed && !write ? (reg == 0x0D0002 ? 0x12345678 : 0x87654321) : 0x55555555;
            check(cpu.debugReadRegister("r0") == expected, "CP15 User read corrupted destination");
            check(core.cp15.readReg(id, 13, 0, 2) == (execute && allowed && write && reg == 0x0D0002 ? 0x55555555U : 0x12345678U),
                  "CP15 User TLS write incorrect");
            check(core.cp15.readReg(id, 13, 0, 3) == 0x87654321 && core.cp15.readReg(id, 13, 0, 4) == 0xAABBCCDD,
                  "CP15 User wrote privileged TLS");
            check(core.cp15.readReg(id, 1, 0, 0) == control && core.cp15.readReg(id, 1, 0, 2) == 0x00F00000,
                  "CP15 User write changed control/access registers");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy;
    session.start(true);
}

static void testCpacr(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        check(core.cp15.readReg(id, 1, 0, 2) == 0, "CPACR reset did not deny access");
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        core.cp15.writeReg(id, 1, 0, 2, 0xFFFFFFFF);
        check(core.cp15.readReg(id, 1, 0, 2) == 0x00F00000, "CPACR writable fields incorrect");
        // Identity/context, ordinary transfers, memory transfers and CDP.
        const uint32_t ops[] = {0xEEF00A10, 0xEEE80A10, 0xEE100A10, 0xEE000A10,
            0xEC510A10, 0xEC410A10, 0xED920A00, 0xED820A00, 0xEEB00A40,
            0xEE100B10, 0xEE000B10, 0xEC510B10, 0xEC410B10,
            0xED920B00, 0xED820B00, 0xEEB00B40};
        for (unsigned cp10 : {0U,1U,3U}) for (unsigned cp11 : {0U,1U,3U})
        for (bool user : {false,true}) for (bool execute : {false,true}) for (uint32_t op : ops) {
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, 0x03000000, 1, 0, 0);
            vfp.writeDoubleD(1, 0x3F800000, 0x40000000, 0);
            unsigned access = ((op >> 8) & 15) == 10 ? cp10 : cp11;
            bool denied = access == 0 || (access == 1 && user) || (user && op == 0xEEE80A10);
            core.cp15.writeReg(id, 1, 0, 2, (cp10 << 20) | (cp11 << 22));
            cpu.debugWriteRegister("r0", BIT(30)); cpu.debugWriteRegister("r2", code + 0x100);
            core.memory.write<uint32_t>(id, code + 0x100, 0x3F800000);
            core.memory.write<uint32_t>(id, code, (op & 0x0FFFFFFF) | (execute ? 0x10000000 : 0));
            uint32_t status = user ? 0xD0 : 0xDF;
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("pc", code);
            bool fault = execute && denied;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "CPACR VFP access gate incorrect");
            if (fault) {
                check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == status, "CPACR fault context incorrect");
                check(cpu.debugReadRegister("r0") == BIT(30), "Denied VFP access changed ARM register");
                uint32_t value;
                vfp.readSingleS(7, &value, 8, 0, 0);
                check(value == BIT(30), "CPACR denial set VFP exceptional state");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpNarrow(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t input; uint32_t result[4]; unsigned flags, special; };
    const Case cases[] = {
        {0,{0,0,0,0},0,0},{0x8000000000000000ULL,{0x80000000,0x80000000,0x80000000,0x80000000},0,0},
        {0x3FF0000010000000ULL,{0x3F800000,0x3F800001,0x3F800000,0x3F800000},16,0},
        {0x3FF0000010000001ULL,{0x3F800001,0x3F800001,0x3F800000,0x3F800000},16,0},
        {0xBFF0000010000000ULL,{0xBF800000,0xBF800000,0xBF800001,0xBF800000},16,0},
        {0x3810000000000000ULL,{0x00800000,0x00800000,0x00800000,0x00800000},0,0},
        {0x380FFFFFFFFFFFFFULL,{0,0,0,0},8,4},
        {0x47D0000000000000ULL,{0x7E800000,0x7E800000,0x7E800000,0x7E800000},0,5},
        {0x47F0000000000000ULL,{0x7F800000,0x7F800000,0x7F7FFFFF,0x7F7FFFFF},20,5},
        {0xC7F0000000000000ULL,{0xFF800000,0xFF7FFFFF,0xFF800000,0xFF7FFFFF},20,5},
        {0x7FF0000000000000ULL,{0x7F800000,0x7F800000,0x7F800000,0x7F800000},0,0},
        {0x7FF8000012345678ULL,{0x7FC00000,0x7FC00000,0x7FC00000,0x7FC00000},0,1},
        {0xFFF0000012345678ULL,{0x7FC00000,0x7FC00000,0x7FC00000,0x7FC00000},1,2},
        {1,{0,0,0,0},128,3},{0x8000000000000001ULL,{0,0,0,0},128,3},
        {0x000FFFFFFFFFFFFFULL,{0,0,0,0},128,3},{0x800FFFFFFFFFFFFFULL,{0,0,0,0},128,3},
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (const auto& c : cases) for (unsigned mode = 0; mode < 4; ++mode)
        for (unsigned controls = 0; controls < 8; ++controls) for (bool alias : {false,true}) {
            bool dn = controls & 1, fz = controls & 2, traps = controls & 4;
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, c.input, c.input >> 32, 0); vfp.writeDoubleD(1, 0xAABBCCDD, 0x12345678, 2);
            uint32_t fpscr = 0xA0000002 | (mode << 22) | (dn ? BIT(25) : 0) | (fz ? BIT(24) : 0) |
                (traps ? BIT(8) | BIT(10) | BIT(11) | BIT(15) : 0);
            vfp.writeSingleS(7, fpscr, 1, 0, 0);
            core.memory.write<uint32_t>(id, code, 0xEEB70BC0 | (alias ? 0 : 0x2000));
            cpu.debugWriteRegister("pc", code);
            bool inputFault = ((c.special == 1 || c.special == 2) && !dn) || (c.special == 3 && !fz);
            bool bounce = inputFault || (traps && (c.special == 2 || c.special == 3 || c.special == 5)) || (c.special == 4 && !fz);
            unsigned cause = inputFault ? (c.special == 3 ? 0x88 : 0x80) : c.special == 2 ? 1 : c.special == 3 ? 0 : c.special == 5 ? 4 : 8;
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "FCVTSD did not complete/defer");
            uint32_t value; vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (bounce ? 0xC0000700 | cause : 0x40000700), "FCVTSD exception mismatch");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, alias ? 0 : 2);
            check(low == (bounce ? alias ? uint32_t(c.input) : 0xAABBCCDD : c.result[mode]) &&
                  high == (alias ? uint32_t(c.input >> 32) : 0x12345678), "FCVTSD rounding/payload mismatch");
            vfp.readSingleS(7, &value, 1, 0, 0); check(value == (fpscr | (bounce ? 0 : c.flags)), "FCVTSD flag mismatch");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpWiden(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint32_t input; uint64_t result; unsigned special; };
    const Case cases[] = {{0,0,0},{0x80000000,0x8000000000000000ULL,0},
        {0x3F800000,0x3FF0000000000000ULL,0},{0x00800000,0x3810000000000000ULL,0},
        {0x7F7FFFFF,0x47EFFFFFE0000000ULL,0},{0x7F800000,0x7FF0000000000000ULL,0},
        {0xFF800000,0xFFF0000000000000ULL,0},{0x7FC12345,0x7FF8000000000000ULL,1},
        {0xFFC12345,0x7FF8000000000000ULL,1},{0x7F812345,0x7FF8000000000000ULL,2},
        {0xFF812345,0x7FF8000000000000ULL,2},{1,0,3},{0x80000001,0,3},
        {0x007FFFFF,0,3},{0x807FFFFF,0,3}};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (const auto& c : cases) for (unsigned controls = 0; controls < 16; ++controls)
        for (bool alias : {false,true}) for (bool execute : {false,true}) {
            bool dn = controls & 1, fz = controls & 2, ioe = controls & 4, ide = controls & 8;
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, c.input, 0x12345678, 0); vfp.writeDoubleD(1, 0xAABBCCDD, 0x12345678, 2);
            uint32_t fpscr = 0xA0000002 | (dn ? BIT(25) : 0) | (fz ? BIT(24) : 0) |
                (ioe ? BIT(8) : 0) | (ide ? BIT(15) : 0);
            vfp.writeSingleS(7, fpscr, 1, 0, 0);
            uint32_t opcode = 0xEEB70AC0 | (alias ? 0 : 0x2000);
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cpu.debugWriteRegister("pc", code);
            bool inputFault = (c.special == 1 || c.special == 2) ? !dn : c.special == 3 && !fz;
            bool bounce = execute && (inputFault || (c.special == 2 && ioe) || (c.special == 3 && ide));
            unsigned cause = inputFault ? (c.special == 3 ? 0x88 : 0x80) : c.special == 2 ? 1 : 0;
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "FCVTDS completion/deferred exception incorrect");
            uint32_t value; vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (bounce ? 0xC0000700 | cause : execute ? 0x40000700 : 0x40000000), "FCVTDS FPEXC mismatch");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, alias ? 0 : 2);
            uint64_t expected = execute && !bounce ? c.result : (uint64_t(0x12345678) << 32) | (alias ? c.input : 0xAABBCCDD);
            check(low == uint32_t(expected) && high == uint32_t(expected >> 32), "FCVTDS exact payload/result mismatch");
            vfp.readSingleS(7, &value, 1, 0, 0);
            unsigned flags = execute && !bounce ? c.special == 2 ? 1 : c.special == 3 ? 0x80 : 0 : 0;
            check(value == (fpscr | flags), "FCVTDS cumulative flags mismatch");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpVectorControls(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { bool wide; unsigned length, stride, outputs, step; };
    const Case cases[] = {{false,2,0,2,1},{false,3,0,3,1},{false,8,0,8,1},
        {false,2,3,2,2},{false,4,3,4,2},{false,8,3,1,1},{false,1,3,1,1},
        {false,2,1,2,2},{true,2,0,2,1},{true,4,0,4,1},{true,2,3,2,2},
        {true,4,3,1,1},{true,6,0,1,1}};
    auto singleBits = [](unsigned n) { float f = float(n); uint32_t bits; memcpy(&bits, &f, 4); return bits; };
    auto doubleBits = [](unsigned n) { double d = double(n); uint64_t bits; memcpy(&bits, &d, 8); return bits; };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (const auto& c : cases) {
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t words[32] = {};
            for (unsigned n = 0; n < (c.wide ? 4U : 8U); ++n) {
                if (c.wide) {
                    uint64_t a = doubleBits(n + 1), b = doubleBits((n + 1) * 10);
                    words[8 + n*2] = a; words[9 + n*2] = a >> 32;
                    words[16 + n*2] = b; words[17 + n*2] = b >> 32;
                } else { words[8+n] = singleBits(n+1); words[16+n] = singleBits((n+1)*10); }
            }
            for (unsigned n = 0; n < 16; ++n) vfp.writeDoubleD(1, words[n*2], words[n*2+1], n);
            uint32_t fpscr = 0x03000000 | ((c.length - 1) << 16) | (c.stride << 20);
            vfp.writeSingleS(7, fpscr, 1, 0, 0);
            core.memory.write<uint32_t>(id, code, c.wide ? 0xEE344B08 : 0xEE344A08);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Vector-control probe did not complete");
            for (unsigned n = 0; n < c.outputs; ++n) {
                unsigned lane = n * c.step;
                if (c.wide) { uint64_t bits = doubleBits((lane+1)*11); words[8+lane*2] = bits; words[9+lane*2] = bits >> 32; }
                else words[8+lane] = singleBits((lane+1)*11);
            }
            for (unsigned n = 0; n < 16; ++n) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, n);
                check(low == words[n*2] && high == words[n*2+1], "VFP LEN/STRIDE result differs from hardware");
            }
            uint32_t value; vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == fpscr, "VFP LEN/STRIDE readback changed");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpBitwiseSign(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    const uint64_t inputs[] = {0,0x8000000000000000ULL,1,0x8000000000000001ULL,
        0x7FF0000000000000ULL,0xFFF0000000000000ULL,0x7FF0000012345678ULL,
        0xFFF8123456789ABCULL,0x000000007F812345ULL,0x00000000FFC12345ULL,
        0x0000000080000001ULL,0x0000000080000000ULL};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (uint64_t input : inputs) for (bool wide : {false,true})
        for (unsigned op = 0; op < 3; ++op) for (unsigned flags = 0; flags < 4; ++flags) {
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t fpscr = 0xA0008F93 | (flags << 24); // enables except IXE, sticky flags preserved
            vfp.writeSingleS(7, fpscr, 1, 0, 0);
            vfp.writeDoubleD(1, input, input >> 32, 0); vfp.writeDoubleD(1, 0, 0x12345678, 2);
            uint32_t opcode = 0xEEB02040 | (wide ? 0xB00 : 0xA00) | (op == 1 ? BIT(7) : op == 2 ? BIT(16) : 0);
            core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Bitwise VFP operation bounced");
            uint32_t low, high, value;
            vfp.readSingleS(7, &value, 8, 0, 0); check(value == 0x40000700, "Bitwise VFP operation set EX");
            uint64_t sign = wide ? 0x8000000000000000ULL : 0x80000000ULL;
            uint64_t expected = op == 1 ? input & ~sign : op == 2 ? input ^ sign : input;
            vfp.readDoubleD(1, &low, &high, 2);
            check(low == uint32_t(expected) && high == (wide ? uint32_t(expected >> 32) : 0x12345678),
                  "VFP copy/sign changed payload bits");
            vfp.readSingleS(7, &value, 1, 0, 0); check(value == fpscr, "VFP copy/sign changed FPSCR");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpAddSubtract(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t a,b; bool wide; uint64_t result[2][4]; uint32_t flags[2][4]; };
    const Case cases[] = {
#include "fixtures/vfp_add_cases.inc"
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        auto run = [&](uint64_t a, uint64_t b, bool wide, bool subtract, unsigned alias, bool execute,
                       uint32_t preset, uint64_t result, uint32_t flags, bool bounce, uint32_t exceptionFlags) {
            cpu.debugWriteRegister("cpsr", 0xA00000D3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0); vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0); vfp.writeSingleS(7, 0xEE111A11, 10, 0, 0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            words[0] = a; words[2] = b;
            if (wide) { words[1] = a >> 32; words[3] = b >> 32; }
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1, words[r*2], words[r*2+1], r);
            unsigned fd = alias == 0 ? 4 : alias == 1 ? 0 : 2;
            uint32_t opcode = 0x0E300001 | (execute ? 0x10000000 : 0) | (wide ? 0xB00 : 0xA00) |
                ((fd >> 1) << 12) | (subtract ? BIT(6) : 0);
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF10A10); // Deferred trigger, before prefetch.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Add/subtract did not retire before deferred bounce");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (BIT(30) | (execute ? 0x700 | (bounce ? BIT(31) | exceptionFlags : 0) : 0)),
                  "Add/subtract FPEXC flags incorrect");
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == (execute ? captured : 0xEE000A00), "Add/subtract FPINST incorrect");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == (execute && !bounce ? captured : 0xEE111A11), "Add/subtract FPINST2 changed unexpectedly");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3, "Add/subtract changed ARM status");
            if (execute && bounce) {
                check(session.advance(id) == "step" && cpu.debugPc() == 4, "Add/subtract EX did not trigger Undefined");
                check(cpu.debugReadRegister("lr") == code + 8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                      "Add/subtract deferred exception return state incorrect");
            }
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            if (execute && !bounce) { words[fd] = result; if (wide) words[fd+1] = result >> 32; }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                if (low != words[r*2] || high != words[r*2+1]) {
                    fprintf(stderr, "FADD/FSUB cpu=%d wide=%d sub=%d alias=%u execute=%d a=%016llX b=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                        i, wide, subtract, alias, execute, (unsigned long long)a, (unsigned long long)b, preset,
                        r, high, low, words[r*2+1], words[r*2]);
                    check(false, "Add/subtract result/register preservation differs from reference");
                }
            }
            vfp.readSingleS(7, &value, 1, 0, 0);
            if (value != (preset | (execute ? flags : 0))) fprintf(stderr,
                "FADD/FSUB flags a=%016llX b=%016llX wide=%d sub=%d fpscr=%08X actual=%08X expected=%08X\n",
                (unsigned long long)a, (unsigned long long)b, wide, subtract, preset, value, preset | (execute ? flags : 0));
            check(value == (preset | (execute ? flags : 0)), "Add/subtract FPSCR flags/control preservation incorrect");
        };
        for (const auto& c : cases) for (unsigned sub = 0; sub < 2; ++sub) for (unsigned mode = 0; mode < 4; ++mode)
        for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
            run(c.a,c.b,c.wide,sub,alias,execute,0xA3000002 | (mode << 22),c.result[sub][mode],c.flags[sub][mode],false,0);
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255, threshold = wide ? 64 : 32;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), one = uint64_t(maxE >> 1) << f;
            uint64_t minimum = uint64_t(1) << f, infinity = uint64_t(maxE) << f;
            uint64_t qnan = infinity | (minimum >> 1), snan = infinity | 0x12345;
            struct Special { uint64_t a,b,result; bool sub; uint32_t control,flags,exception; bool bounce; };
            const Special special[] = {
                {one,one,one+minimum,false,0,0,0,false},
                {one,one|sign,0,false,0,0,0,false}, {one,one,0,true,0,0,0,false},
                {infinity,one,infinity,false,BIT(10),0,0,false},
                {one,infinity,infinity|sign,true,0,0,0,false},
                {infinity,infinity,infinity,false,0,0,0,false},
                {infinity|sign,infinity|sign,infinity|sign,false,0,0,0,false},
                {infinity,infinity|sign,qnan,false,0,1,0,false},
                {infinity,infinity,qnan,true,0,1,0,false},
                {infinity,infinity,0,true,BIT(8),0,1,true},
                {qnan|sign|0x12345,one,qnan,false,BIT(25),0,0,false},
                {one,qnan|0x34567,qnan,true,BIT(25)|BIT(8),0,0,false},
                {snan,one,qnan,false,BIT(25),1,0,false},
                {one,snan,0,true,BIT(25)|BIT(8),0,1,true},
                {qnan,one,0,false,0,0,0x80,true},
                {one,snan,0,true,0,0,0x80,true}, {snan,one,0,false,BIT(8),0,0x80,true},
                {1,one,one,false,BIT(24),0x80,0,false},
                {sign|1,one,one,false,BIT(24),0x80,0,false},
                {one,1,one,true,BIT(24),0x80,0,false},
                {sign|1,one,0,false,BIT(24)|BIT(15),0,0,true},
                {1,0,0,false,0,0,0x80,true}, {one,1,0,true,0,0,0x80,true},
                {minimum,minimum,minimum*2,false,0,0,0,false},
                {minimum,minimum,0,true,0,0,8,true},
                {minimum+1,minimum,0,true,BIT(24)|BIT(11),8,0,false},
                {minimum,minimum+1,0,true,BIT(24),8,0,false},
                {uint64_t(threshold-1)<<f,uint64_t(threshold-2)<<f,0,true,0,0,8,true},
                {uint64_t(threshold)<<f,uint64_t(threshold-1)<<f,uint64_t(threshold-1)<<f,true,0,0,0,false},
                {uint64_t(threshold-1)<<f,uint64_t(threshold-2)<<f,uint64_t(threshold-2)<<f,true,BIT(24),0,0,false},
                {uint64_t(maxE-3)<<f,uint64_t(maxE-3)<<f,0,true,BIT(10),0,0,false},
                {uint64_t(maxE-2)<<f,uint64_t(maxE-2)<<f,0,true,BIT(10),0,4,true},
                {infinity-1,one,0,false,BIT(10)|BIT(24),0,4,true},
            };
            for (const auto& c : special) for (uint32_t sticky : {0U,0x9DU})
            for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
                run(c.a,c.b,wide,c.sub,alias,execute,0xA0000002 | c.control | sticky,c.result,c.flags,c.bounce,c.exception);
            for (unsigned sa = 0; sa < 2; ++sa) for (unsigned sb = 0; sb < 2; ++sb)
            for (bool sub : {false,true}) for (unsigned mode = 0; mode < 4; ++mode) for (bool fz : {false,true}) {
                bool resultSign = sa == (sb ^ sub) ? sa : mode == 2;
                for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
                    run(sa ? sign : 0,sb ? sign : 0,wide,sub,alias,execute,0xA0000002 | (mode << 22) | (fz ? BIT(24) : 0),
                        resultSign ? sign : 0,0,false,0);
            }
            for (bool sub : {false,true}) for (unsigned mode = 0; mode < 4; ++mode) {
                // ARM11 input subnormals flush to positive zero, before the
                // operation selects the sign of an exact-zero sum/difference.
                bool flushedSign = sub ? mode == 2 : false;
                run(sign|1,0,wide,sub,0,true,0xA1000002 | (mode << 22),flushedSign ? sign : 0,0x80,false,0);
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpHardwareArithmetic(ScriptSession& session) {
    // The newest paired archive, 261020-214209/-214800 (7e4d611e75e1),
    // confirms the corrected VFP_ARITH, VFP_MAC and VFP_TRAPS outcomes.
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    const uint32_t operations[] = {0x0E300000,0x0E300040,0x0E200000,0x0E200040,0x0E800000,
        0x0EB100C0,0x0E000000,0x0E000040,0x0E100000,0x0E100040};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id,1,0,0,0); core.cp15.writeReg(id,1,0,2,0xF00000);
        auto run = [&](unsigned op,bool wide,uint64_t a,uint64_t b,uint64_t c,uint32_t preset,
                       uint64_t result,uint32_t flags,bool bounce,uint32_t cause,bool execute) {
            cpu.debugWriteRegister("cpsr",0xA00000D3);
            vfp.writeSingleS(7,BIT(30),8,0,0); vfp.writeSingleS(7,preset,1,0,0);
            vfp.writeSingleS(7,0xEE000A00,9,0,0); vfp.writeSingleS(7,0xEE111A11,10,0,0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            words[0] = a; words[2] = b; words[4] = c;
            if (wide) { words[1] = a>>32; words[3] = b>>32; words[5] = c>>32; }
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1,words[r*2],words[r*2+1],r);
            uint32_t opcode = operations[op] | (wide ? 0xB00 : 0xA00) | 0x2001 | (execute ? 0x10000000 : 0);
            core.memory.write<uint32_t>(id,code,opcode); core.memory.write<uint32_t>(id,code+4,0xEEF10A10);
            cpu.debugWriteRegister("pc",code);
            check(session.advance(id) == "step" && cpu.debugPc() == code+4,"Hardware VFP arithmetic did not retire/defer");
            uint32_t value;
            vfp.readSingleS(7,&value,8,0,0);
            uint32_t expectedExc = BIT(30) | (execute ? 0x700 | (bounce ? BIT(31)|cause : 0) : 0);
            if (value != expectedExc) fprintf(stderr,"Hardware VFP op=%u wide=%d a=%016llX b=%016llX c=%016llX fpscr=%08X exc=%08X expected=%08X\n",
                op,wide,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c,preset,value,expectedExc);
            check(value == expectedExc,"Hardware VFP input priority/FPEXC mismatch");
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            vfp.readSingleS(7,&value,9,0,0);
            check(value == (execute ? captured : 0xEE000A00),"Hardware VFP FPINST mismatch");
            vfp.readSingleS(7,&value,10,0,0);
            check(value == (execute && !bounce ? captured : 0xEE111A11),"Hardware VFP FPINST2 mismatch");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3,"Hardware VFP changed ARM status");
            if (execute && bounce) {
                check(session.advance(id) == "step" && cpu.debugPc() == 4,"Hardware VFP bounce trigger mismatch");
                check(cpu.debugReadRegister("lr") == code+8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                    "Hardware VFP deferred return state mismatch");
            }
            vfp.writeSingleS(7,BIT(30),8,0,0);
            if (execute && !bounce) { words[4] = result; if (wide) words[5] = result>>32; }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low,high; vfp.readDoubleD(1,&low,&high,r);
                if (low != words[r*2] || high != words[r*2+1]) fprintf(stderr,
                    "Hardware VFP result op=%u wide=%d a=%016llX b=%016llX c=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                    op,wide,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c,preset,r,high,low,words[r*2+1],words[r*2]);
                check(low == words[r*2] && high == words[r*2+1],"Hardware VFP result/register mismatch");
            }
            vfp.readSingleS(7,&value,1,0,0);
            check(value == (preset | (execute ? flags : 0)),"Hardware VFP bounce/cumulative FPSCR mismatch");
        };
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), minimum = uint64_t(1)<<f;
            uint64_t one = uint64_t(maxE>>1)<<f, infinity = uint64_t(maxE)<<f;
            uint64_t qnan = infinity|(minimum>>1), snan = infinity|0x12345;
            for (unsigned op = 0; op < 10; ++op) for (unsigned slot = 0; slot < 3; ++slot) {
                if ((op == 5 && slot != 1) || (op < 6 && slot == 2)) continue;
                for (uint64_t nan : {qnan|0x12345,qnan|sign|0x34567,snan,snan|sign})
                for (uint32_t control : {0U,BIT(8),0x8F00U}) for (bool fz : {false,true})
                for (unsigned mode = 0; mode < 4; ++mode) for (uint32_t sticky : {0U,0x9FU})
                for (bool execute : {false,true}) {
                    uint64_t input[] = {one+1,one+1,one};
                    input[slot] = nan;
                    // An SNaN with DN clear still records INV only. In a MAC,
                    // the accumulator input bounce precedes product IXC.
                    run(op,wide,input[0],input[1],input[2],0xA0000000 | control | sticky | (fz ? BIT(24) : 0) | (mode<<22),
                        0,0,true,0x80,execute);
                }
            }
            for (unsigned mode = 0; mode < 4; ++mode) for (uint32_t sticky : {0U,0x9FU})
            for (bool execute : {false,true}) {
                uint32_t preset = 0xA3000000 | sticky | (mode<<22);
                for (unsigned sa = 0; sa < 2; ++sa) for (unsigned sb = 0; sb < 2; ++sb) {
                    // Final-result flush wins over FNMUL's negation. An exact
                    // zero or a flushed input still follows ordinary negation.
                    run(3,wide,minimum|(sa ? sign : 0),(one-minimum)|(sb ? sign : 0),one,preset,0,8,false,0,execute);
                    run(3,wide,sa ? sign : 0,one|(sb ? sign : 0),one,preset,sa == sb ? sign : 0,0,false,0,execute);
                    run(3,wide,1|(sa ? sign : 0),one|(sb ? sign : 0),one,preset,sb ? 0 : sign,0x80,false,0,execute);
                    for (unsigned variant = 0; variant < 4; ++variant) for (unsigned sc = 0; sc < 2; ++sc) {
                        bool pSign = sa ^ sb ^ bool(variant&1), cSign = variant&2;
                        uint64_t result = (pSign == cSign ? pSign : mode == 2) ? sign : 0;
                        run(variant+6,wide,sa ? sign : 0,one|(sb ? sign : 0),1|(sc ? sign : 0),preset,result,0x80,false,0,execute);
                    }
                }
                for (uint64_t nan : {qnan,qnan|sign,snan,snan|sign})
                    run(3,wide,nan,one,one,preset,qnan,(nan & (minimum>>1)) ? 0 : 1,false,0,execute);
                for (bool dn : {false,true}) for (bool ioe : {false,true}) {
                    uint32_t control = (preset & ~BIT(25)) | (dn ? BIT(25) : 0) | (ioe ? BIT(8) : 0);
                    run(3,wide,0,infinity,one,control,qnan,ioe ? 0 : 1,ioe,1,execute);
                    for (unsigned variant = 0; variant < 4; ++variant)
                        run(variant+6,wide,0,infinity,one,control,qnan,ioe ? 0 : 1,ioe,1,execute);
                }
                for (unsigned variant = 0; variant < 4; ++variant) {
                    run(variant+6,wide,one+1,one+1,snan,preset|BIT(8),0,0,true,1,execute);
                    run(variant+6,wide,one+1,one+1,1,preset|BIT(15),0,0,true,0,execute);
                    run(variant+6,wide,minimum,one-minimum,qnan,(preset & ~0x03000000),0,0,true,0x88,execute);
                }
                // A zero operand suppresses the underflow range, including
                // unlike-signed additions at the minimum normal exponent.
                uint32_t full = (preset & ~BIT(24)) | BIT(11);
                for (unsigned e : {1U,wide ? 63U : 31U,wide ? 64U : 32U})
                for (unsigned sa = 0; sa < 2; ++sa) for (unsigned sb = 0; sb < 2; ++sb) {
                    uint64_t value = (uint64_t(e)<<f) | (sa ? sign : 0), zero = sb ? sign : 0;
                    for (unsigned op = 0; op < 2; ++op) {
                        run(op,wide,value,zero,one,full,value,0,false,0,execute);
                        run(op,wide,zero,value,one,full,value ^ (op ? sign : 0),0,false,0,execute);
                    }
                    for (unsigned variant = 0; variant < 4; ++variant)
                        run(variant+6,wide,value,one,zero,full,value ^ (variant&1 ? sign : 0),0,false,0,execute);
                }
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpAccumulate(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t a,b,c; bool wide; uint64_t result[4][4]; uint32_t flags[4][4]; };
    const Case cases[] = {
#include "fixtures/vfp_accumulate_cases.inc"
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id,1,0,0,0); core.cp15.writeReg(id,1,0,2,0xF00000);
        auto run = [&](uint64_t a,uint64_t b,uint64_t c,bool wide,unsigned variant,unsigned layout,bool execute,
                       uint32_t preset,uint64_t result,uint32_t flags,bool bounce,uint32_t exceptionFlags) {
            if ((layout == 2 && c != a) || (layout == 3 && c != b)) return;
            unsigned n = layout == 1 ? 2 : layout == 4 && !wide ? 1 : 0;
            unsigned m = layout == 1 ? 0 : layout == 4 && !wide ? 3 : 2;
            unsigned d = layout == 2 ? 0 : layout == 3 ? 2 : layout == 4 ? (wide ? 6 : 5) : 4;
            cpu.debugWriteRegister("cpsr",0xA00000D3);
            vfp.writeSingleS(7,BIT(30),8,0,0); vfp.writeSingleS(7,preset,1,0,0);
            vfp.writeSingleS(7,0xEE000A00,9,0,0); vfp.writeSingleS(7,0xEE111A11,10,0,0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            auto store = [&](unsigned r,uint64_t value) { words[r] = value; if (wide) words[r+1] = value >> 32; };
            store(n,a); store(m,b); store(d,c);
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1,words[r*2],words[r*2+1],r);
            uint32_t opcode = 0x0E000000 | (execute ? 0x10000000 : 0) | (wide ? 0xB00 : 0xA00) |
                ((variant & 2) << 19) | ((variant & 1) << 6) | ((n >> 1) << 16) | ((d >> 1) << 12) | (m >> 1) |
                (!wide ? ((d & 1) << 22) | ((n & 1) << 7) | ((m & 1) << 5) : 0);
            core.memory.write<uint32_t>(id,code,opcode);
            core.memory.write<uint32_t>(id,code+4,0xEEF10A10);
            cpu.debugWriteRegister("pc",code);
            check(session.advance(id) == "step" && cpu.debugPc() == code+4,"Accumulate did not retire before deferred bounce");
            uint32_t value;
            vfp.readSingleS(7,&value,8,0,0);
            check(value == (BIT(30) | (execute ? 0x700 | (bounce ? BIT(31)|exceptionFlags : 0) : 0)),"Accumulate FPEXC flags incorrect");
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            vfp.readSingleS(7,&value,9,0,0);
            check(value == (execute ? captured : 0xEE000A00),"Accumulate FPINST incorrect");
            vfp.readSingleS(7,&value,10,0,0);
            check(value == (execute && !bounce ? captured : 0xEE111A11),"Accumulate FPINST2 changed unexpectedly");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3,"Accumulate changed ARM status");
            if (execute && bounce) {
                check(session.advance(id) == "step" && cpu.debugPc() == 4,"Accumulate EX did not trigger Undefined");
                check(cpu.debugReadRegister("lr") == code+8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                      "Accumulate deferred return state incorrect");
            }
            vfp.writeSingleS(7,BIT(30),8,0,0);
            if (execute && !bounce) store(d,result);
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low,high; vfp.readDoubleD(1,&low,&high,r);
                if (low != words[r*2] || high != words[r*2+1]) {
                    fprintf(stderr,"MAC cpu=%d wide=%d variant=%u layout=%u execute=%d a=%016llX b=%016llX c=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                        i,wide,variant,layout,execute,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c,preset,
                        r,high,low,words[r*2+1],words[r*2]);
                    check(false,"Accumulate result/register preservation differs from reference");
                }
            }
            vfp.readSingleS(7,&value,1,0,0);
            if (value != (preset | (execute ? flags : 0))) fprintf(stderr,
                "MAC flags wide=%d variant=%u a=%016llX b=%016llX c=%016llX fpscr=%08X actual=%08X expected=%08X\n",
                wide,variant,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c,preset,value,preset | (execute ? flags : 0));
            check(value == (preset | (execute ? flags : 0)),"Accumulate FPSCR flags/control preservation incorrect");
        };
        for (const auto& c : cases) for (unsigned variant = 0; variant < 4; ++variant)
        for (unsigned mode = 0; mode < 4; ++mode) for (unsigned layout = 0; layout < 5; ++layout)
        for (bool execute : {false,true})
            run(c.a,c.b,c.c,c.wide,variant,layout,execute,0xA3000000 | (mode<<22),c.result[variant][mode],c.flags[variant][mode],false,0);
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255, threshold = wide ? 64 : 32;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), minimum = uint64_t(1) << f;
            uint64_t one = uint64_t(maxE>>1)<<f, half = one-minimum, two = one+minimum;
            uint64_t infinity = uint64_t(maxE)<<f, maximum = infinity-1;
            uint64_t qnan = infinity | (minimum>>1), snan = infinity | 0x12345;
            struct Special { uint64_t a,b,c,result; uint32_t control,flags,exception; bool bounce; };
            const Special special[] = {
                {one,one,one,two,0,0,0,false},
                {qnan|sign|0x12345,one,one,qnan,BIT(25),0,0,false},
                {one,qnan|0x34567,one,qnan,BIT(25)|BIT(8),0,0,false},
                {one,one,qnan|0x12345,qnan,BIT(25),0,0,false},
                {snan,one,one,qnan,BIT(25),1,0,false},
                {one,one,snan,qnan,BIT(25),1,0,false},
                {snan,one,one,0,BIT(25)|BIT(8),0,1,true},
                {one,one,snan,0,BIT(25)|BIT(8),0,1,true},
                {qnan,one,one,0,0,0,0x80,true}, {one,one,qnan,0,0,0,0x80,true},
                {snan,one,one,0,0,0,0x80,true}, {one,one,snan,0,0,0,0x80,true},
                {snan,one,one,0,BIT(8),0,0x80,true}, {one,one,snan,0,BIT(8),0,0x80,true},
                {0,infinity,one,qnan,BIT(25),1,0,false},
                {0,infinity,one,0,BIT(25)|BIT(8),0,1,true},
                {infinity,one,infinity|sign,qnan,0,1,0,false},
                {infinity,one,infinity|sign,0,BIT(8),0,1,true},
                {1,one,one,one,BIT(24),0x80,0,false},
                {one,1,one,one,BIT(24),0x80,0,false},
                {one,one,sign|1,one,BIT(24),0x80,0,false},
                {1,one,one,0,BIT(24)|BIT(15),0,0,true},
                {one,one,1,0,BIT(24)|BIT(15),0,0,true},
                {1,one,one,0,0,0,0x88,true}, {one,one,1,0,0,0,0x80,true},
                {minimum,one,0,minimum,0,0,0,false},
                {minimum,half,one,0,0,0,8,true},
                {minimum,half,one,one,BIT(24)|BIT(11),8,0,false},
                {minimum+1,one,minimum|sign,0,BIT(24),8,0,false},
                {minimum+1,one,minimum|sign,0,0,0,8,true},
                {maximum,two,one,infinity,BIT(24),0x14,0,false},
                {maximum,two,maximum|sign,infinity,BIT(24),0x14,0,false},
                {maximum,one,maximum,infinity,BIT(24),0x14,0,false},
                {maximum,two,infinity|sign,qnan,BIT(24),0x15,0,false},
                // The addition detector sees the unnormalized product exponent.
                {(uint64_t(maxE-3)<<f)|(minimum>>1),one+(minimum>>1),0,
                    (uint64_t(maxE-2)<<f)|(minimum>>3),BIT(10),0,0,false},
                {uint64_t(maxE-2)<<f,one,one,0,BIT(10),0,4,true},
                {one,one,uint64_t(maxE-2)<<f,0,BIT(10),0,4,true},
                {uint64_t(threshold)<<f,one,((uint64_t(threshold)<<f)-1)|sign,
                    uint64_t(threshold-f-1)<<f,0,0,0,false},
                {uint64_t(threshold-1)<<f,one,(uint64_t(threshold-1)<<f)|sign,0,0,0,8,true},
                // 20.6.1: possible product overflow opposite an accumulator infinity.
                {uint64_t(maxE-2)<<f,one,infinity|sign,0,BIT(8),0,1,true},
                {uint64_t(maxE-2)<<f,one,infinity|sign,0,BIT(8)|BIT(10),0,5,true},
                {uint64_t(maxE-2)<<f,one,infinity|sign,infinity|sign,0,0,0,false},
                {uint64_t(maxE-2)<<f,one,infinity,infinity,BIT(8),0,0,false},
            };
            for (const auto& c : special) for (unsigned variant = 0; variant < 4; ++variant)
            for (uint32_t sticky : {0U,0x9FU}) for (unsigned layout = 0; layout < 5; ++layout)
            for (bool execute : {false,true}) {
                // In these exact/exceptional rows, undo each opcode negation in
                // its raw operand so every variant has the same expected result.
                run(c.a ^ (variant & 1 ? sign : 0),c.b,c.c ^ (variant & 2 ? sign : 0),wide,variant,
                    layout,execute,0xA0000000 | c.control | sticky,c.result,c.flags,c.bounce,c.exception);
            }
            // Explicit signed-zero rules, including FZ product +0 negated to -0.
            for (unsigned variant = 0; variant < 4; ++variant) for (unsigned mode = 0; mode < 4; ++mode)
            for (unsigned sa = 0; sa < 2; ++sa) for (unsigned sb = 0; sb < 2; ++sb)
            for (unsigned sc = 0; sc < 2; ++sc) {
                bool pSign = sa ^ sb ^ bool(variant & 1), cSign = sc ^ bool(variant & 2);
                uint64_t result = (pSign == cSign ? pSign : mode == 2) ? sign : 0;
                for (unsigned layout = 0; layout < 5; ++layout) for (bool execute : {false,true})
                    run(sa ? sign : 0,sb ? one|sign : one,sc ? sign : 0,wide,variant,layout,execute,
                        0xA3000000 | (mode<<22),result,0,false,0);
                pSign = variant & 1;
                result = (pSign == cSign ? pSign : mode == 2) ? sign : 0;
                run(minimum,half,sc ? sign : 0,wide,variant,0,true,0xA3000000 | (mode<<22),result,8,false,0);
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpAccumulateVectors(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    auto encode = [](unsigned d,unsigned n,unsigned m,bool wide,unsigned variant) {
        uint32_t base = 0xEE000000 | ((variant & 2)<<19) | ((variant & 1)<<6);
        if (wide) return base | 0xB00 | (n<<16) | (d<<12) | m;
        return base | 0xA00 | ((n>>1)<<16) | ((d>>1)<<12) | (m>>1) |
            ((d&1)<<22) | ((n&1)<<7) | ((m&1)<<5);
    };
    auto bits = [](int value,bool wide) -> uint64_t {
        uint64_t sign = value < 0 ? uint64_t(1) << (wide ? 63 : 31) : 0;
        unsigned magnitude = value < 0 ? -value : value;
        if (!magnitude) return 0;
        unsigned exponent = 0;
        for (unsigned v = magnitude; v >>= 1;) ++exponent;
        unsigned f = wide ? 52 : 23, bias = wide ? 1023 : 127;
        return sign | (uint64_t(exponent+bias)<<f) | (uint64_t(magnitude-(1U<<exponent))<<(f-exponent));
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id,1,0,0,0); core.cp15.writeReg(id,1,0,2,0xF00000);
        for (bool wide : {false,true}) for (unsigned length = 1; length <= 8; ++length)
        for (unsigned stride = 0; stride < 4; ++stride) for (bool mixed : {false,true})
        for (unsigned alias = 0; alias < 3; ++alias) for (unsigned variant = 0; variant < 4; ++variant)
        for (bool scalarDest : {false,true}) {
            if (mixed && alias == 2) continue;
            unsigned bank = wide ? 4 : 8, step = stride ? 2 : 1, count = scalarDest || length > bank/step ? 1 : length;
            unsigned d = scalarDest ? (wide ? 2 : 5) : bank*4-1, n = alias == 1 ? d : bank*3-1;
            unsigned m = mixed ? (wide ? 3 : 6) : alias == 2 ? d : bank*2-2;
            for (int fault : std::set<int>{-1,0,int(count/2),int(count-1)}) for (unsigned stage = 0; stage < 2; ++stage) {
                if (fault < 0 && stage) continue;
                uint32_t words[32]; int numeric[32];
                auto store = [&](unsigned r,uint64_t value) {
                    words[wide ? r*2 : r] = value;
                    if (wide) words[r*2+1] = value >> 32;
                };
                for (unsigned r = 0; r < (wide ? 16U : 32U); ++r) { numeric[r] = 2+r; store(r,bits(numeric[r],wide)); }
                uint64_t infinity = wide ? 0x7FF0000000000000ULL : 0x7F800000ULL;
                uint64_t sign = uint64_t(1) << (wide ? 63 : 31);
                if (fault >= 0) {
                    unsigned di = (d/bank)*bank + (d+fault*step)%bank;
                    unsigned ni = (n/bank)*bank + (n+fault*step)%bank;
                    unsigned mi = mixed ? m : (m/bank)*bank + (m+fault*step)%bank;
                    if (!stage) { store(ni,0); store(mi,infinity); }
                    else {
                        // Make the product infinite and opposite the effective
                        // accumulator, including exact source/destination aliases.
                        bool negativeInput = bool(variant&1) == bool(variant&2);
                        store(di,infinity);
                        if (alias == 2) store(ni,infinity | (negativeInput ? sign : 0));
                        else {
                            store(ni,infinity);
                            numeric[mi] = negativeInput ? -numeric[mi] : numeric[mi];
                            store(mi,bits(numeric[mi],wide));
                        }
                    }
                }
                cpu.debugWriteRegister("cpsr",0xA00000D3);
                vfp.writeSingleS(7,BIT(30),8,0,0);
                uint32_t preset = 0xA3000102 | ((length-1)<<16) | (stride<<20);
                vfp.writeSingleS(7,preset,1,0,0); vfp.writeSingleS(7,0xEE111A11,10,0,0);
                for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1,words[r*2],words[r*2+1],r);
                uint32_t opcode = encode(d,n,m,wide,variant);
                core.memory.write<uint32_t>(id,code,opcode); cpu.debugWriteRegister("pc",code);
                check(session.advance(id) == "step" && cpu.debugPc() == code+4,"Accumulate vector did not retire");
                for (unsigned lane = 0; lane < count && (fault < 0 || lane < unsigned(fault)); ++lane) {
                    unsigned di = (d/bank)*bank + (d+lane*step)%bank;
                    unsigned ni = (n/bank)*bank + (n+lane*step)%bank;
                    unsigned mi = mixed ? m : (m/bank)*bank + (m+lane*step)%bank;
                    uint64_t result;
                    if (mixed && fault >= 0 && !stage) result = infinity | (variant&1 ? sign : 0);
                    else {
                        int product = numeric[ni]*numeric[mi], accumulator = numeric[di];
                        if (variant&1) product = -product;
                        if (variant&2) accumulator = -accumulator;
                        result = bits(product+accumulator,wide);
                    }
                    store(di,result);
                }
                uint32_t value;
                vfp.readSingleS(7,&value,8,0,0);
                check(value == (BIT(30) | (fault < 0 ? 0x700 : BIT(31)|1|(((count-fault-2)&7)<<8))),
                      "Accumulate vector FPEXC/VECITR incorrect");
                unsigned offset = fault < 0 ? 0 : fault*step;
                vfp.readSingleS(7,&value,9,0,0);
                check(value == (fault < 0 ? opcode : encode((d/bank)*bank+(d+offset)%bank,
                    (n/bank)*bank+(n+offset)%bank,mixed ? m : (m/bank)*bank+(m+offset)%bank,wide,variant)),
                    "Accumulate vector FPINST iteration incorrect");
                vfp.readSingleS(7,&value,10,0,0);
                check(value == (fault < 0 ? opcode : 0xEE111A11),"Accumulate vector FPINST2 changed unexpectedly");
                vfp.writeSingleS(7,BIT(30),8,0,0); vfp.readSingleS(7,&value,1,0,0);
                check(value == preset,"Accumulate vector FPSCR changed unexpectedly");
                check(cpu.debugReadRegister("cpsr") == 0xA00000D3,"Accumulate vector changed ARM flags");
                for (unsigned r = 0; r < 16; ++r) {
                    uint32_t low,high; vfp.readDoubleD(1,&low,&high,r);
                    if (low != words[r*2] || high != words[r*2+1]) {
                        fprintf(stderr,"MAC vector cpu=%d wide=%d len=%u stride=%u mixed=%d alias=%u op=%u scalar=%d fault=%d stage=%u D%u=%08X%08X expected=%08X%08X\n",
                            i,wide,length,stride,mixed,alias,variant,scalarDest,fault,stage,r,high,low,words[r*2+1],words[r*2]);
                        check(false,"Accumulate vector result or deferred-lane preservation incorrect");
                    }
                }
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpSqrt(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t input; bool wide; uint64_t result[4]; uint32_t flags[4]; };
    const Case cases[] = {
#include "fixtures/vfp_sqrt_cases.inc"
    };
    // The oracle compares rational squares at rounding midpoints using isqrt.
    // No host floating-point square root participates in these expectations.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        auto run = [&](uint64_t input, bool wide, unsigned alias, bool execute,
                       uint32_t preset, uint64_t result, uint32_t flags, bool bounce, uint32_t exceptionFlags) {
            cpu.debugWriteRegister("cpsr", 0xA00000D3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0);
            vfp.writeSingleS(7, 0xEE111A11, 10, 0, 0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            words[2] = input;
            if (wide) words[3] = input >> 32;
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1, words[r*2], words[r*2+1], r);
            unsigned fd = alias == 0 ? 4 : alias == 1 ? 2 : wide ? 6 : 5;
            uint32_t opcode = 0x0EB100C1 | (execute ? 0x10000000 : 0) | (wide ? 0xB00 : 0xA00) |
                ((fd >> 1) << 12) | (!wide && (fd & 1) ? BIT(22) : 0); // NE/EQ, Z clear.
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF10A10); // Ordinary VFP access after a deferred EX.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Square root did not retire before deferred bounce");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            uint32_t expectedExc = BIT(30) | (execute ? 0x700 | (bounce ? BIT(31) | exceptionFlags : 0) : 0);
            check(value == expectedExc, "Square root FPEXC flags incorrect");
            vfp.readSingleS(7, &value, 9, 0, 0);
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            check(value == (execute ? captured : 0xEE000A00), "Square root FPINST incorrect");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == (execute && !bounce ? captured : 0xEE111A11), "Square root FPINST2 changed unexpectedly");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3, "Square root changed ARM status");
            if (execute && bounce) {
                check(session.advance(id) == "step" && cpu.debugPc() == 4, "Square root EX did not trigger Undefined");
                check(cpu.debugReadRegister("lr") == code + 8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                      "Square root deferred exception return state incorrect");
            }
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            if (execute && !bounce) {
                words[fd] = result;
                if (wide) words[fd+1] = result >> 32;
            }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                if (low != words[r*2] || high != words[r*2+1]) {
                    fprintf(stderr, "FSQRT cpu=%d wide=%d alias=%u execute=%d input=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                        i, wide, alias, execute, (unsigned long long)input, preset,
                        r, high, low, words[r*2+1], words[r*2]);
                    check(false, "Square root result/register preservation differs from reference");
                }
            }
            vfp.readSingleS(7, &value, 1, 0, 0);
            if (value != (preset | (execute ? flags : 0))) fprintf(stderr,
                "FSQRT flags input=%016llX wide=%d fpscr=%08X actual=%08X expected=%08X\n",
                (unsigned long long)input, wide, preset, value, preset | (execute ? flags : 0));
            check(value == (preset | (execute ? flags : 0)), "Square root FPSCR flags/control preservation incorrect");
        };
        for (const auto& c : cases) for (unsigned mode = 0; mode < 4; ++mode)
        for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
        for (uint32_t control : {0U,0x03008F00U})
            run(c.input,c.wide,alias,execute,0xA0000000 | control | (mode << 22),c.result[mode],c.flags[mode],false,0);
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255, bias = maxE >> 1;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), one = uint64_t(bias) << f;
            uint64_t minimum = uint64_t(1) << f, infinity = uint64_t(maxE) << f;
            uint64_t qnan = infinity | (minimum >> 1), snan = infinity | 0x12345;
            struct Special { uint64_t input,result; uint32_t control,flags,exception; bool bounce; };
            const Special special[] = {
                {0,0,0,0,0,false}, {sign,sign,0,0,0,false},
                {one,one,0,0,0,false}, {one+minimum*2,one+minimum,0,0,0,false},
                {infinity,infinity,BIT(15)|BIT(11)|BIT(10)|BIT(9),0,0,false},
                {sign,sign,BIT(8),0,0,false},
                {one|sign,qnan,0,1,0,false}, {infinity|sign,qnan,0,1,0,false},
                {one|sign,0,BIT(8),0,1,true}, {infinity|sign,0,BIT(8),0,1,true},
                {qnan|sign|0x12345,qnan,BIT(25),0,0,false},
                {qnan|0x34567,qnan,BIT(25)|BIT(8),0,0,false},
                {snan,qnan,BIT(25),1,0,false}, {snan,0,BIT(25)|BIT(8),0,1,true},
                {qnan,0,0,0,0x80,true},
                {snan,0,0,0,0x80,true}, {snan,0,BIT(8),0,0x80,true},
                {1,0,BIT(24),0x80,0,false}, {sign|1,0,BIT(24),0x80,0,false},
                {sign|1,0,BIT(24)|BIT(8),0x80,0,false},
                {minimum-1,0,BIT(24),0x80,0,false},
                // IDE follows the existing arithmetic bounce policy. The
                // positive non-FZ operand requires INV, without spurious UFC.
                {1,0,BIT(24)|BIT(15),0,0,true}, {1,0,0,0,0x80,true},
                {minimum,uint64_t((bias+1)/2)<<f,BIT(11)|BIT(10),0,0,false},
                {uint64_t(maxE-2)<<f,uint64_t((maxE-2-bias)/2+bias)<<f,BIT(11)|BIT(10),0,0,false},
            };
            for (const auto& c : special) for (uint32_t sticky : {0U,0x9FU})
            for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
                run(c.input,wide,alias,execute,0xA0000000 | c.control | sticky,c.result,c.flags,c.bounce,c.exception);
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpSqrtVectors(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    auto encode = [](unsigned d, unsigned m, bool wide) {
        if (wide) return 0xEEB10BC0U | (d << 12) | m;
        return 0xEEB10AC0U | ((d >> 1) << 12) | (m >> 1) | ((d & 1) << 22) | ((m & 1) << 5);
    };
    auto bits = [](unsigned value, bool wide) -> uint64_t {
        // Encode exact positive integers without host float/double arithmetic.
        unsigned exponent = 0;
        for (unsigned n = value; n >>= 1;) ++exponent;
        unsigned f = wide ? 52 : 23, bias = wide ? 1023 : 127;
        return (uint64_t(exponent + bias) << f) | (uint64_t(value - (1U << exponent)) << (f-exponent));
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (bool wide : {false,true}) for (unsigned length = 1; length <= 8; ++length)
        for (unsigned stride = 0; stride < 4; ++stride) for (bool scalarDest : {false,true})
        for (bool mixed : {false,true}) for (bool alias : {false,true}) {
            if (mixed && alias) continue;
            unsigned bank = wide ? 4 : 8, step = stride ? 2 : 1;
            unsigned d = scalarDest ? (wide ? 2 : 5) : bank*4-1;
            unsigned m = mixed ? (wide ? 3 : 6) : alias ? d : bank*2-2;
            unsigned count = scalarDest || length > bank/step ? 1 : length;
            // Reserved LEN/STRIDE combinations retain the emulator's existing
            // deterministic scalar/stride policy; these are not console traces.
            for (int fault : std::set<int>{-1,0,int(count/2),int(count-1)}) {
                if (mixed && fault > 0) continue;
                uint32_t words[32], expected[32];
                for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
                auto write = [&](unsigned r, uint64_t value) {
                    words[wide ? r*2 : r] = value;
                    if (wide) words[r*2+1] = value >> 32;
                };
                auto read = [&](const uint32_t *data, unsigned r) -> uint64_t {
                    return wide ? uint64_t(data[r*2]) | (uint64_t(data[r*2+1]) << 32) : data[r];
                };
                for (unsigned r = m & ~(bank-1); r < (m & ~(bank-1))+bank; ++r)
                    write(r,bits((r+2)*(r+2),wide));
                if (fault >= 0) {
                    unsigned mi = mixed ? m : (m & ~(bank-1)) | ((m+fault*step) & (bank-1));
                    write(mi,wide ? 0xBFF0000000000000ULL : 0xBF800000ULL);
                }
                std::copy(words,words+32,expected);
                for (unsigned n = 0; n < count && (fault < 0 || n < unsigned(fault)); ++n) {
                    unsigned di = (d & ~(bank-1)) | ((d+n*step) & (bank-1));
                    unsigned mi = mixed ? m : (m & ~(bank-1)) | ((m+n*step) & (bank-1));
                    // Every successful operand is an exact integer square.
                    check(read(expected,mi) == bits((mi+2)*(mi+2),wide), "Square-root vector input was overwritten early");
                    uint64_t value = bits(mi+2,wide);
                    expected[wide ? di*2 : di] = value;
                    if (wide) expected[di*2+1] = value >> 32;
                }
                cpu.debugWriteRegister("cpsr",0xA00000D3);
                vfp.writeSingleS(7,BIT(30),8,0,0);
                uint32_t preset = 0xA3000102 | ((length-1)<<16) | (stride<<20);
                vfp.writeSingleS(7,preset,1,0,0);
                vfp.writeSingleS(7,0xEE000A00,9,0,0);
                vfp.writeSingleS(7,0xEE111A11,10,0,0);
                for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1,words[r*2],words[r*2+1],r);
                uint32_t opcode = encode(d,m,wide);
                core.memory.write<uint32_t>(id,code,opcode);
                cpu.debugWriteRegister("pc",code);
                check(session.advance(id) == "step" && cpu.debugPc() == code+4, "Square-root vector did not retire");
                uint32_t value;
                vfp.readSingleS(7,&value,8,0,0);
                uint32_t expectedExc = BIT(30) | (fault < 0 ? 0x700 : BIT(31)|1|(((count-fault-2)&7)<<8));
                check(value == expectedExc, "Square-root vector FPEXC/VECITR incorrect");
                unsigned di = (d & ~(bank-1)) | ((d+(fault < 0 ? 0 : fault)*step) & (bank-1));
                unsigned mi = mixed ? m : (m & ~(bank-1)) | ((m+(fault < 0 ? 0 : fault)*step) & (bank-1));
                vfp.readSingleS(7,&value,9,0,0);
                check(value == (fault < 0 ? opcode : encode(di,mi,wide)), "Square-root vector FPINST lost unary opcode or lane");
                vfp.readSingleS(7,&value,10,0,0);
                check(value == (fault < 0 ? opcode : 0xEE111A11), "Square-root vector FPINST2 changed unexpectedly");
                vfp.writeSingleS(7,BIT(30),8,0,0);
                vfp.readSingleS(7,&value,1,0,0);
                check(value == preset, "Square-root vector FPSCR changed unexpectedly");
                check(cpu.debugReadRegister("cpsr") == 0xA00000D3, "Square-root vector changed ARM flags");
                for (unsigned r = 0; r < 16; ++r) {
                    uint32_t low,high; vfp.readDoubleD(1,&low,&high,r);
                    if (low != expected[r*2] || high != expected[r*2+1]) {
                        fprintf(stderr,"FSQRT vector cpu=%d wide=%d len=%u stride=%u scalar=%d mixed=%d alias=%d fault=%d D%u=%08X%08X expected=%08X%08X\n",
                            i,wide,length,stride,scalarDest,mixed,alias,fault,r,high,low,expected[r*2+1],expected[r*2]);
                        check(false,"Square-root vector result or deferred-lane preservation incorrect");
                    }
                }
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpDivide(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t a, b; bool wide; uint64_t result[4]; uint32_t flags[4]; };
    const Case cases[] = {
#include "fixtures/vfp_divide_cases.inc"
    };
    // The numeric oracle uses exact rationals, not host float/double. Exercise
    // actual ARM instruction dispatch, all rounding modes and four ARM11s.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        auto run = [&](uint64_t a, uint64_t b, bool wide, unsigned alias, bool execute,
                       uint32_t preset, uint64_t result, uint32_t flags, bool bounce, uint32_t exceptionFlags) {
            cpu.debugWriteRegister("cpsr", 0xA00000D3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0);
            vfp.writeSingleS(7, 0xEE111A11, 10, 0, 0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            words[0] = a; words[2] = b;
            if (wide) { words[1] = a >> 32; words[3] = b >> 32; }
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1, words[r*2], words[r*2+1], r);
            unsigned fd = alias == 0 ? 4 : alias == 1 ? 0 : 2;
            uint32_t opcode = 0x0E800001 | (execute ? 0x10000000 : 0) | (wide ? 0xB00 : 0xA00) |
                ((fd >> 1) << 12); // NE/EQ, Z clear.
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF10A10); // FMRX r0,FPSCR; fill before prefetch.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Division did not retire before deferred bounce");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            uint32_t expectedExc = BIT(30) | (execute ? 0x700 | (bounce ? BIT(31) | exceptionFlags : 0) : 0);
            check(value == expectedExc, "Division FPEXC flags incorrect");
            vfp.readSingleS(7, &value, 9, 0, 0);
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            check(value == (execute ? captured : 0xEE000A00), "Division FPINST incorrect");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == (execute && !bounce ? captured : 0xEE111A11), "Division FPINST2 changed unexpectedly");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3, "Division changed ARM status");
            if (execute && bounce) {
                // A subsequent ordinary VFP access triggers the pending EX.
                std::string reason = session.advance(id);
                if (reason != "step" || cpu.debugPc() != 4) fprintf(stderr,
                    "FDIV deferred reason=%s pc=%08X cpu=%d wide=%d a=%016llX b=%016llX fpscr=%08X\n",
                    reason.c_str(), cpu.debugPc(), i, wide, (unsigned long long)a, (unsigned long long)b, preset);
                check(reason == "step" && cpu.debugPc() == 4, "Division EX did not trigger Undefined");
                check(cpu.debugReadRegister("lr") == code + 8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                      "Division deferred exception return state incorrect");
            }
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            if (execute && !bounce) {
                words[fd] = result;
                if (wide) words[fd+1] = result >> 32;
            }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                if (low != words[r*2] || high != words[r*2+1]) {
                    fprintf(stderr, "FDIV cpu=%d wide=%d alias=%u execute=%d a=%016llX b=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                        i, wide, alias, execute, (unsigned long long)a, (unsigned long long)b, preset,
                        r, high, low, words[r*2+1], words[r*2]);
                    check(false, "Division result/register preservation differs from reference");
                }
            }
            vfp.readSingleS(7, &value, 1, 0, 0);
            if (value != (preset | (execute ? flags : 0))) fprintf(stderr,
                "FDIV flags a=%016llX b=%016llX wide=%d fpscr=%08X actual=%08X expected=%08X\n",
                (unsigned long long)a, (unsigned long long)b, wide, preset, value, preset | (execute ? flags : 0));
            check(value == (preset | (execute ? flags : 0)), "Division FPSCR flags/control preservation incorrect");
        };
        for (const auto& c : cases) for (unsigned mode = 0; mode < 4; ++mode)
        for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
            run(c.a,c.b,c.wide,alias,execute,0xA3000000 | (mode << 22),c.result[mode],c.flags[mode],false,0);
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), one = uint64_t(maxE >> 1) << f;
            uint64_t minimum = uint64_t(1) << f, infinity = uint64_t(maxE) << f;
            uint64_t qnan = infinity | (minimum >> 1), snan = infinity | 0x12345;
            struct Special { uint64_t a,b,result; uint32_t control,flags,exception; bool bounce; };
            const Special special[] = {
                {one,one,one,0,0,0,false},
                {0,0,qnan,0,1,0,false}, {infinity,infinity,qnan,0,1,0,false},
                {0,0,0,BIT(8)|BIT(9),0,1,true},
                {qnan|sign|0x12345,one,qnan,BIT(25),0,0,false},
                {one,qnan|0x34567,qnan,BIT(25)|BIT(8),0,0,false},
                {snan,one,qnan,BIT(25),1,0,false},
                {one,snan,0,BIT(25)|BIT(8),0,1,true},
                {qnan,one,0,0,0,0x80,true},
                {one,snan,0,0,0,0x80,true}, {snan,one,0,BIT(8),0,0x80,true},
                {1,one,0,BIT(24),0x80,0,false},
                {sign|1,one,0,BIT(24),0x80,0,false},
                {sign|1,one|sign,sign,BIT(24),0x80,0,false},
                {one,sign|1,infinity,BIT(24),0x82,0,false},
                {one|sign,1,infinity|sign,BIT(24),0x82,0,false},
                {1,1,qnan,BIT(24)|BIT(9),0x81,0,false},
                {one,1,0,BIT(24)|BIT(9),0x80,0,true},
                {1,one,0,BIT(24)|BIT(15),0,0,true},
                {one,1,0,BIT(24)|BIT(15),0,0,true},
                {1,one,0,0,0,0x88,true}, {one,1,0,0,0,0x80,true},
                {minimum,one,minimum,BIT(24),0,0,false},
                {minimum,one,0,0,0,8,true}, {minimum,one,0,BIT(11),0,8,true},
                {minimum*2,one,minimum*2,0,0,0,false},
                {minimum,one+1,0,BIT(24)|BIT(11),8,0,false},
                {minimum|sign,one+1,0,BIT(24),8,0,false},
                {uint64_t(maxE-3)<<f,one,uint64_t(maxE-3)<<f,BIT(10),0,0,false},
                {uint64_t(maxE-2)<<f,one,0,BIT(10),0,4,true},
                {uint64_t(maxE-1)<<f,one-1,0,BIT(10)|BIT(24),0,4,true},
            };
            for (const auto& c : special) for (uint32_t sticky : {0U,0x9FU})
            for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
                run(c.a,c.b,wide,alias,execute,0xA0000000 | c.control | sticky,c.result,c.flags,c.bounce,c.exception);
            // DDI0360F 20.7 and insn_vfp{,2}.c: DZC is sticky in FPSCR;
            // DZE bounces without a division-by-zero bit in FPEXC.
            for (unsigned sa = 0; sa < 2; ++sa) for (unsigned sb = 0; sb < 2; ++sb)
            for (unsigned mode = 0; mode < 4; ++mode) for (unsigned alias = 0; alias < 3; ++alias)
            for (bool execute : {false,true}) {
                uint64_t a = sa ? sign : 0, b = sb ? sign : 0, outSign = sa != sb ? sign : 0;
                uint32_t preset = 0xA3000000 | (mode << 22);
                run(a,b|one,wide,alias,execute,preset,outSign,0,false,0);
                run(a|one,b,wide,alias,execute,preset,outSign|infinity,2,false,0);
                run(a|one,b,wide,alias,execute,preset|BIT(9),0,0,true,0);
                run(a,b,wide,alias,execute,preset|BIT(9),qnan,1,false,0);
                run(a|infinity,b|infinity,wide,alias,execute,preset|BIT(8)|BIT(9),0,0,true,1);
                run(a|infinity,b,wide,alias,execute,preset|BIT(9),outSign|infinity,0,false,0);
                run(a|one,b|infinity,wide,alias,execute,preset,outSign,0,false,0);
                run(a|infinity,b|one,wide,alias,execute,preset,outSign|infinity,0,false,0);
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpMultiply(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint64_t a, b; bool wide; uint64_t result[4]; uint32_t flags[4]; };
    const Case cases[] = {
#include "fixtures/vfp_multiply_cases.inc"
    };
    // The numeric oracle uses exact rationals, not host float/double. Exercise
    // actual ARM instruction dispatch, all rounding modes and four ARM11s.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        auto run = [&](uint64_t a, uint64_t b, bool wide, bool negate, unsigned alias, bool execute,
                       uint32_t preset, uint64_t result, uint32_t flags, bool bounce, uint32_t exceptionFlags) {
            cpu.debugWriteRegister("cpsr", 0xA00000D3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0);
            vfp.writeSingleS(7, 0xEE111A11, 10, 0, 0);
            uint32_t words[32];
            for (unsigned r = 0; r < 32; ++r) words[r] = 0xA5A50000 | r;
            words[0] = a; words[2] = b;
            if (wide) { words[1] = a >> 32; words[3] = b >> 32; }
            for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1, words[r*2], words[r*2+1], r);
            unsigned fd = alias == 0 ? 4 : alias == 1 ? 0 : 2;
            uint32_t opcode = 0x0E200001 | (execute ? 0x10000000 : 0) | (wide ? 0xB00 : 0xA00) |
                ((fd >> 1) << 12) | (negate ? BIT(6) : 0); // NE/EQ, Z clear.
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF10A10); // FMRX r0,FPSCR; fill before prefetch.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Multiply did not retire before deferred bounce");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            uint32_t expectedExc = BIT(30) | (execute ? 0x700 | (bounce ? BIT(31) | exceptionFlags : 0) : 0);
            check(value == expectedExc, "Multiply FPEXC flags incorrect");
            vfp.readSingleS(7, &value, 9, 0, 0);
            uint32_t captured = (opcode & 0x0FFFFFFF) | 0xE0000000;
            check(value == (execute ? captured : 0xEE000A00), "Multiply FPINST incorrect");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == (execute && !bounce ? captured : 0xEE111A11), "Multiply FPINST2 changed unexpectedly");
            check(cpu.debugReadRegister("cpsr") == 0xA00000D3, "Multiply changed ARM status");
            if (execute && bounce) {
                // A subsequent ordinary VFP access triggers the pending EX.
                std::string reason = session.advance(id);
                if (reason != "step" || cpu.debugPc() != 4) fprintf(stderr,
                    "FMUL deferred reason=%s pc=%08X cpu=%d wide=%d a=%016llX b=%016llX fpscr=%08X\n",
                    reason.c_str(), cpu.debugPc(), i, wide, (unsigned long long)a, (unsigned long long)b, preset);
                check(reason == "step" && cpu.debugPc() == 4, "Multiply EX did not trigger Undefined");
                check(cpu.debugReadRegister("lr") == code + 8 && cpu.debugReadRegister("spsr") == 0xA00000D3,
                      "Multiply deferred exception return state incorrect");
            }
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            if (execute && !bounce) {
                if (negate) {
                    uint64_t infinity = wide ? 0x7FF0000000000000ULL : 0x7F800000ULL;
                    uint64_t fraction = wide ? 0xFFFFFFFFFFFFFULL : 0x7FFFFFULL;
                    bool nan = (result & infinity) == infinity && (result & fraction);
                    // VFP_ARITH console results: positive default NaN and
                    // positive flushed tiny result; exact zeros still negate.
                    if (!nan && !(result == 0 && (flags & 8))) result ^= uint64_t(1) << (wide ? 63 : 31);
                }
                words[fd] = result;
                if (wide) words[fd+1] = result >> 32;
            }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                if (low != words[r*2] || high != words[r*2+1]) {
                    fprintf(stderr, "FMUL cpu=%d wide=%d neg=%d alias=%u execute=%d a=%016llX b=%016llX fpscr=%08X D%u=%08X%08X expected=%08X%08X\n",
                        i, wide, negate, alias, execute, (unsigned long long)a, (unsigned long long)b, preset,
                        r, high, low, words[r*2+1], words[r*2]);
                    check(false, "Multiply result/register preservation differs from reference");
                }
            }
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == (preset | (execute ? flags : 0)), "Multiply FPSCR flags/control preservation incorrect");
        };
        for (const auto& c : cases) for (unsigned rounding = 0; rounding < 4; ++rounding)
        for (bool negate : {false,true}) for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
            run(c.a, c.b, c.wide, negate, alias, execute, 0xA3000002 | (rounding << 22),
                c.result[rounding], c.flags[rounding], false, 0);

        // DDI0360F 20.5-20.12 and the external insn_vfp{,2}.c cases. Both
        // precisions include pessimistic bounces where the true result is normal.
        for (bool wide : {false,true}) {
            unsigned f = wide ? 52 : 23, maxE = wide ? 2047 : 255;
            uint64_t sign = uint64_t(1) << (wide ? 63 : 31), one = uint64_t(maxE >> 1) << f;
            uint64_t minimum = uint64_t(1) << f, infinity = uint64_t(maxE) << f;
            uint64_t qnan = infinity | (uint64_t(1) << (f - 1)), snan = infinity | 0x12345;
            struct Special { uint64_t a,b,result; uint32_t control,flags,exception; bool bounce; };
            const Special special[] = {
                {0,one,0,0,0,0,false}, {sign,one,sign,0,0,0,false}, {one,sign,sign,0,0,0,false},
                {sign,sign,0,0,0,0,false}, {infinity,one,infinity,0,0,0,false},
                {one,one,one,BIT(15)|BIT(9)|BIT(11),0,0,false}, // enables alone do not bounce
                {infinity|sign,one,infinity|sign,0,0,0,false},
                {0,infinity,qnan,0,1,0,false}, {infinity,0,qnan,0,1,0,false},
                {0,infinity,0,BIT(8),0,1,true},
                {qnan|sign|0x12345,one,qnan,BIT(25),0,0,false},
                {one,qnan|0x34567,qnan,BIT(25)|BIT(8),0,0,false},
                {snan,one,qnan,BIT(25),1,0,false},
                {one,snan,0,BIT(25)|BIT(8),0,1,true},
                {qnan,one,0,0,0,0x80,true},
                {one,snan,0,0,0,0x80,true}, {snan,one,0,BIT(8),0,0x80,true},
                {sign|1,one,0,BIT(24),0x80,0,false},
                {one,sign|1,0,BIT(24),0x80,0,false},
                {sign|1,one|sign,sign,BIT(24),0x80,0,false},
                {1,infinity,qnan,BIT(24),0x81,0,false},
                {1,infinity,0,BIT(24)|BIT(8),0x80,1,true},
                {sign|1,one,0,BIT(24)|BIT(15),0,0,true},
                {one,1,0,0,0,0x88,true}, {1,one,0,0,0,0x88,true},
                {minimum,one,minimum,0,0,0,false},
                {minimum,one-minimum,0,0,0,8,true}, // exact tiny, UFE clear
                {minimum,one-minimum,0,BIT(11),0,8,true},
                {minimum,one-1,0,0,0,8,true}, // would round back up to MinNorm
                {minimum+minimum/2,one-1,0,0,0,8,true}, // normal product, pessimistic underflow
                {minimum+minimum/2,one-1,minimum+minimum/2-1,BIT(24),0x10,0,false},
                {minimum,one-minimum,0,BIT(24)|BIT(11),8,0,false},
                {minimum|sign,one-minimum,0,BIT(24),8,0,false},
                {uint64_t(maxE-3)<<f,one,uint64_t(maxE-3)<<f,BIT(10),0,0,false},
                {uint64_t(maxE-2)<<f,one,0,BIT(10),0,4,true},
                {infinity-1,one+minimum,0,BIT(10)|BIT(24),0,4,true},
            };
            for (const auto& c : special) for (bool negate : {false,true}) for (uint32_t sticky : {0U,0x9DU})
            for (unsigned alias = 0; alias < 3; ++alias) for (bool execute : {false,true})
                run(c.a, c.b, wide, negate, alias, execute, 0xA0000002 | c.control | sticky,
                    c.result, c.flags, c.bounce, c.exception);
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpArithmeticVectors(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    auto encode = [](unsigned d, unsigned n, unsigned m, bool wide, unsigned operation) {
        uint32_t base = operation < 2 ? 0xEE200000 : operation < 4 ? 0xEE300000 : 0xEE800000;
        if (wide) return base | 0xB00 | (n << 16) | (d << 12) | m | (operation & 1 ? BIT(6) : 0);
        return base | 0xA00 | ((n >> 1) << 16) | ((d >> 1) << 12) | (m >> 1) |
            ((d & 1) << 22) | ((n & 1) << 7) | ((m & 1) << 5) | (operation & 1 ? BIT(6) : 0);
    };
    auto bits = [](int value, bool wide) -> uint64_t {
        // These small integers, products, sums and differences are exact.
        if (wide) { double v = value; uint64_t b; memcpy(&b, &v, 8); return b; }
        float v = value; uint32_t b; memcpy(&b, &v, 4); return b;
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (bool wide : {false,true}) for (unsigned length = 1; length <= 8; ++length)
        for (unsigned stride = 0; stride < 4; ++stride) for (bool mixed : {false,true})
        for (bool alias : {false,true}) for (unsigned operation = 0; operation < 5; ++operation) {
            unsigned bank = wide ? 4 : 8, step = stride ? 2 : 1;
            unsigned count = length > bank / step ? 1 : length;
            unsigned d = bank*4-1, n = alias ? d : bank*3-1, m = mixed ? (wide ? 3 : 6) : bank*2-2;
            // Complete vectors and faults at first/middle/last iterations.
            for (int fault : {-1,0,int(count/2),int(count-1)}) {
                cpu.debugWriteRegister("cpsr", 0xD3); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
                uint32_t preset = 0xA3000102 | ((length-1) << 16) | (stride << 20); // IOE
                vfp.writeSingleS(7, preset, 1, 0, 0);
                vfp.writeSingleS(7, 0xEE111A11, 10, 0, 0);
                uint32_t words[32];
                for (unsigned r = 0; r < 32; ++r) words[r] = 0xABCD0000 | r;
                auto store = [&](unsigned r, uint64_t value) {
                    words[r * (wide ? 2 : 1)] = value;
                    if (wide) words[r*2+1] = value >> 32;
                };
                for (unsigned r = 0; r < bank; ++r) {
                    store((n / bank)*bank + r, bits(operation == 4 ? (2+r)*256 : 2+r, wide));
                    store((m / bank)*bank + r, bits(operation == 4 ? 1U<<r : 3+r, wide));
                }
                if (fault >= 0) {
                    unsigned ni = (n / bank)*bank + (n + unsigned(fault)*step) % bank;
                    unsigned mi = mixed ? m : (m / bank)*bank + (m + unsigned(fault)*step) % bank;
                    uint64_t infinity = wide ? 0x7FF0000000000000ULL : 0x7F800000;
                    store(ni, operation < 2 ? 0 : infinity);
                    store(mi, operation == 2 ? infinity | (uint64_t(1) << (wide ? 63 : 31)) : infinity);
                }
                for (unsigned r = 0; r < 16; ++r) vfp.writeDoubleD(1, words[r*2], words[r*2+1], r);
                uint32_t opcode = encode(d, n, m, wide, operation);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step" && cpu.debugPc() == code+4, "Vector arithmetic did not retire");
                unsigned completed = fault < 0 ? count : unsigned(fault);
                for (unsigned lane = 0; lane < completed; ++lane) {
                    unsigned ni = (n / bank)*bank + (n + lane*step) % bank;
                    unsigned mi = mixed ? m : (m / bank)*bank + (m + lane*step) % bank;
                    int a = operation == 4 ? (2 + ni % bank)*256 : 2 + ni % bank;
                    int b = operation == 4 ? 1U << (mi % bank) : 3 + mi % bank;
                    uint64_t result;
                    if (mixed && fault >= 0) {
                        result = wide ? 0x7FF0000000000000ULL : 0x7F800000;
                        if (operation == 4) result = 0;
                        else if (operation >= 2) result |= uint64_t(1) << (wide ? 63 : 31);
                    }
                    else result = bits(operation < 2 ? a * b : operation == 2 ? a + b : operation == 3 ? a - b : a / b, wide);
                    if (operation == 1) result ^= uint64_t(1) << (wide ? 63 : 31);
                    store((d / bank)*bank + (d + lane*step) % bank, result);
                }
                uint32_t value;
                vfp.readSingleS(7, &value, 8, 0, 0);
                uint32_t expectedExc = BIT(30) | (fault < 0 ? 0x700 : BIT(31) | 1 | (((count-unsigned(fault)-2)&7) << 8));
                check(value == expectedExc, "Vector arithmetic EX/VECITR incorrect");
                unsigned offset = fault < 0 ? 0 : unsigned(fault)*step;
                uint32_t captured = fault < 0 ? opcode : encode((d/bank)*bank+(d+offset)%bank,
                    (n/bank)*bank+(n+offset)%bank, mixed ? m : (m/bank)*bank+(m+offset)%bank, wide, operation);
                vfp.readSingleS(7, &value, 9, 0, 0);
                check(value == captured, "Vector arithmetic FPINST iteration incorrect");
                vfp.readSingleS(7, &value, 10, 0, 0);
                check(value == (fault < 0 ? opcode : 0xEE111A11), "Vector arithmetic FPINST2 corrupted");
                vfp.writeSingleS(7, BIT(30), 8, 0, 0);
                for (unsigned r = 0; r < 16; ++r) {
                    uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                    if (low != words[r*2] || high != words[r*2+1]) {
                        fprintf(stderr, "Vector arithmetic cpu=%d wide=%d len=%u stride=%u mixed=%d alias=%d op=%u fault=%d D%u=%08X%08X expected=%08X%08X\n",
                            i, wide, length, stride, mixed, alias, operation, fault, r, high, low, words[r*2+1], words[r*2]);
                        check(false, "Vector arithmetic changed an incorrect register/result");
                    }
                }
                vfp.readSingleS(7, &value, 1, 0, 0);
                check(value == preset, "Vector arithmetic trap changed FPSCR");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpDoubleMixedOperands(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0xF00000);
        for (unsigned op = 0; op < 3; ++op) for (unsigned m = 0; m < 4; ++m)
        for (unsigned length = 1; length <= 4; ++length) for (unsigned stride = 0; stride < 4; ++stride)
        for (bool alias : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xD3); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t preset = 0xA3000002 | ((length-1) << 16) | (stride << 20);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            uint64_t expected[16];
            for (unsigned r = 0; r < 16; ++r) {
                double value = r < 4 ? 1U << r : r >= 8 && r < 12 ? 8 * (r - 7) : 100 + r;
                memcpy(&expected[r], &value, 8);
                vfp.writeDoubleD(1, expected[r], expected[r] >> 32, r);
            }
            unsigned d = alias ? 11 : 7, step = stride ? 2 : 1;
            unsigned count = length > 4 / step ? 1 : length;
            uint32_t opcode = 0xEE0B0B00 | (d << 12) | m |
                (op == 0 ? 0x300000 : op == 1 ? 0x300040 : 0x800000);
            core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code+4, "Double mixed operand operation did not complete");
            for (unsigned lane = 0; lane < count; ++lane) {
                unsigned n = 8 + (3 + lane*step) % 4, di = (d/4)*4 + (d + lane*step) % 4;
                unsigned a = 8 * (n - 7), b = 1U << m;
                // Every tested arithmetic result is an exactly representable integer.
                double value = op == 0 ? a + b : op == 1 ? a - b : a / b;
                memcpy(&expected[di], &value, 8);
            }
            for (unsigned r = 0; r < 16; ++r) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, r);
                check(low == uint32_t(expected[r]) && high == uint32_t(expected[r] >> 32),
                      "Double mixed operation selected wrong scalar register");
            }
            uint32_t value; vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == preset, "Exact double mixed operation changed FPSCR");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpHardwareConversions(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    // Captured outputs, not emulator-generated expectations: Old 3DS XL run
    // 261015-221630, build 16e254c844f6, FCVT_EXTRA/FTOSIZS/FTOSIZD/FTOUID-SYS.
    struct Case { uint64_t input; uint32_t opcode, control, result, flags; };
    const Case cases[] = {
        {0x0000000080000000ULL,0xEEBD2A40,0x03000000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2A40,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2A40,0x03000000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2A40,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2A40,0x03000000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2A40,0x03000000,0x00000001,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2A40,0x03000000,0xFFFFFFFF,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2A40,0x03000000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2A40,0x03000000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2A40,0x03000000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2A40,0x03000000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2A40,0x03000000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2A40,0x03400000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2A40,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2A40,0x03400000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2A40,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2A40,0x03400000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2A40,0x03400000,0x00000001,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2A40,0x03400000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2A40,0x03400000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2A40,0x03400000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2A40,0x03400000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2A40,0x03400000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2A40,0x03400000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2A40,0x03800000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2A40,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2A40,0x03800000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2A40,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2A40,0x03800000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2A40,0x03800000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2A40,0x03800000,0xFFFFFFFF,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2A40,0x03800000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2A40,0x03800000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2A40,0x03800000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2A40,0x03800000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2A40,0x03800000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2A40,0x03C00000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2A40,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2A40,0x03C00000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2A40,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2A40,0x03C00000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2A40,0x03C00000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2A40,0x03C00000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2A40,0x03C00000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2A40,0x03C00000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2A40,0x03C00000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2A40,0x03C00000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2A40,0x03C00000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2AC0,0x03000000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2AC0,0x03000000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2AC0,0x03000000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2AC0,0x03000000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2AC0,0x03000000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03000000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2AC0,0x03000000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2AC0,0x03000000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2AC0,0x03400000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2AC0,0x03400000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2AC0,0x03400000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2AC0,0x03400000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2AC0,0x03400000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03400000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2AC0,0x03400000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2AC0,0x03400000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2AC0,0x03800000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2AC0,0x03800000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2AC0,0x03800000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2AC0,0x03800000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2AC0,0x03800000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03800000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2AC0,0x03800000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2AC0,0x03800000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000CF000001ULL,0xEEBD2AC0,0x03C00000,0x80000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBD2AC0,0x03C00000,0x80000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBD2AC0,0x03C00000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBD2AC0,0x03C00000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03C00000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2A40,0x03000000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2A40,0x03000000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2A40,0x03000000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2A40,0x03000000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2A40,0x03000000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2A40,0x03000000,0x00000001,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2A40,0x03000000,0x00000000,0x01},
        {0x000000004EFFFFFFULL,0xEEBC2A40,0x03000000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2A40,0x03000000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2A40,0x03000000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2A40,0x03000000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2A40,0x03000000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2A40,0x03400000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2A40,0x03400000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2A40,0x03400000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2A40,0x03400000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2A40,0x03400000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2A40,0x03400000,0x00000001,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2A40,0x03400000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2A40,0x03400000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2A40,0x03400000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2A40,0x03400000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2A40,0x03400000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2A40,0x03400000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2A40,0x03800000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2A40,0x03800000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2A40,0x03800000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2A40,0x03800000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2A40,0x03800000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2A40,0x03800000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2A40,0x03800000,0x00000000,0x01},
        {0x000000004EFFFFFFULL,0xEEBC2A40,0x03800000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2A40,0x03800000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2A40,0x03800000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2A40,0x03800000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2A40,0x03800000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2A40,0x03C00000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2A40,0x03C00000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2A40,0x03C00000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2A40,0x03C00000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2A40,0x03C00000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2A40,0x03C00000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2A40,0x03C00000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2A40,0x03C00000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2A40,0x03C00000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2A40,0x03C00000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2A40,0x03C00000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2A40,0x03C00000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2AC0,0x03000000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2AC0,0x03000000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2AC0,0x03000000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2AC0,0x03000000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2AC0,0x03000000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2AC0,0x03000000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2AC0,0x03000000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2AC0,0x03000000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2AC0,0x03000000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2AC0,0x03000000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2AC0,0x03000000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2AC0,0x03000000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2AC0,0x03400000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2AC0,0x03400000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2AC0,0x03400000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2AC0,0x03400000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2AC0,0x03400000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2AC0,0x03400000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2AC0,0x03400000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2AC0,0x03400000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2AC0,0x03400000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2AC0,0x03400000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2AC0,0x03400000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2AC0,0x03400000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2AC0,0x03800000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2AC0,0x03800000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2AC0,0x03800000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2AC0,0x03800000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2AC0,0x03800000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2AC0,0x03800000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2AC0,0x03800000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2AC0,0x03800000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2AC0,0x03800000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2AC0,0x03800000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2AC0,0x03800000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2AC0,0x03800000,0x00000000,0x80},
        {0x0000000080000000ULL,0xEEBC2AC0,0x03C00000,0x00000000,0x00},
        {0x000000004F7FFFFFULL,0xEEBC2AC0,0x03C00000,0xFFFFFF00,0x00},
        {0x00000000CF000001ULL,0xEEBC2AC0,0x03C00000,0x00000000,0x01},
        {0x000000007F7FFFFFULL,0xEEBC2AC0,0x03C00000,0xFFFFFFFF,0x01},
        {0x00000000FF7FFFFFULL,0xEEBC2AC0,0x03C00000,0x00000000,0x01},
        {0x000000003F7FFFFFULL,0xEEBC2AC0,0x03C00000,0x00000000,0x10},
        {0x00000000BF7FFFFFULL,0xEEBC2AC0,0x03C00000,0x00000000,0x10},
        {0x000000004EFFFFFFULL,0xEEBC2AC0,0x03C00000,0x7FFFFF80,0x00},
        {0x000000004F000000ULL,0xEEBC2AC0,0x03C00000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBC2AC0,0x03C00000,0xFFFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBC2AC0,0x03C00000,0x00000000,0x80},
        {0x0000000080000001ULL,0xEEBC2AC0,0x03C00000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2B40,0x03000000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2B40,0x03000000,0x7FFFFFFF,0x01},
        {0x41E0000000100000ULL,0xEEBD2B40,0x03000000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2B40,0x03000000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2B40,0x03000000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2B40,0x03000000,0x00000001,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2B40,0x03000000,0xFFFFFFFF,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2B40,0x03000000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2B40,0x03000000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2B40,0x03000000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2B40,0x03400000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2B40,0x03400000,0x7FFFFFFF,0x01},
        {0x41E0000000100000ULL,0xEEBD2B40,0x03400000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2B40,0x03400000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2B40,0x03400000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2B40,0x03400000,0x00000001,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2B40,0x03400000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2B40,0x03400000,0x7FFFFFFF,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2B40,0x03400000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2B40,0x03400000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2B40,0x03800000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2B40,0x03800000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2B40,0x03800000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2B40,0x03800000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2B40,0x03800000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2B40,0x03800000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2B40,0x03800000,0xFFFFFFFF,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2B40,0x03800000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2B40,0x03800000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2B40,0x03800000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2B40,0x03C00000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2B40,0x03C00000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2B40,0x03C00000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2B40,0x03C00000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2B40,0x03C00000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2B40,0x03C00000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2B40,0x03C00000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2B40,0x03C00000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2B40,0x03C00000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2B40,0x03C00000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2BC0,0x03000000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2BC0,0x03000000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03000000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03000000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2BC0,0x03000000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2BC0,0x03400000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2BC0,0x03400000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03400000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03400000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2BC0,0x03400000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2BC0,0x03800000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2BC0,0x03800000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03800000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03800000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2BC0,0x03800000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0xC1E0000000200000ULL,0xEEBD2BC0,0x03C00000,0x80000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x0000000000000001ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2B40,0x03000000,0x80000000,0x10},
        {0x41E0000000100000ULL,0xEEBC2B40,0x03000000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2B40,0x03000000,0x00000001,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x41DFFFFFFFA00000ULL,0xEEBC2B40,0x03000000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2B40,0x03000000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2B40,0x03400000,0x80000000,0x10},
        {0x41E0000000100000ULL,0xEEBC2B40,0x03400000,0x80000001,0x10},
        {0xC1E0000000200000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x01},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2B40,0x03400000,0x00000001,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2B40,0x03400000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2B40,0x03400000,0x7FFFFFFF,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x10},
        {0x0000000000000001ULL,0xEEBC2B40,0x03400000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2B40,0x03800000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2B40,0x03800000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2B40,0x03800000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x41DFFFFFFFA00000ULL,0xEEBC2B40,0x03800000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2B40,0x03800000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2B40,0x03C00000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2B40,0x03C00000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2B40,0x03C00000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2B40,0x03C00000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2B40,0x03C00000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2B40,0x03C00000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2BC0,0x03000000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2BC0,0x03000000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2BC0,0x03000000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2BC0,0x03000000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2BC0,0x03000000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03000000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03000000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2BC0,0x03000000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2BC0,0x03000000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2BC0,0x03000000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2BC0,0x03400000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2BC0,0x03400000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2BC0,0x03400000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2BC0,0x03400000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2BC0,0x03400000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03400000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03400000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2BC0,0x03400000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2BC0,0x03400000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2BC0,0x03400000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2BC0,0x03800000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2BC0,0x03800000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2BC0,0x03800000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2BC0,0x03800000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2BC0,0x03800000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03800000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03800000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2BC0,0x03800000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2BC0,0x03800000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2BC0,0x03800000,0x00000000,0x80},
        {0x8000000000000000ULL,0xEEBC2BC0,0x03C00000,0x00000000,0x00},
        {0x41DFFFFFFFE00000ULL,0xEEBC2BC0,0x03C00000,0x7FFFFFFF,0x10},
        {0x41E0000000100000ULL,0xEEBC2BC0,0x03C00000,0x80000000,0x10},
        {0xC1E0000000200000ULL,0xEEBC2BC0,0x03C00000,0x00000000,0x01},
        {0x41EFFFFFFFFFF7CFULL,0xEEBC2BC0,0x03C00000,0xFFFFFFFF,0x10},
        {0x3FEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03C00000,0x00000000,0x10},
        {0xBFEFFFFFFF768FA1ULL,0xEEBC2BC0,0x03C00000,0x00000000,0x10},
        {0x41DFFFFFFFA00000ULL,0xEEBC2BC0,0x03C00000,0x7FFFFFFE,0x10},
        {0x41EFFFFFFFD00000ULL,0xEEBC2BC0,0x03C00000,0xFFFFFFFE,0x10},
        {0x0000000000000001ULL,0xEEBC2BC0,0x03C00000,0x00000000,0x80},
        {0x0000000000000000ULL,0xEEBD2AC0,0x03000000,0x00000000,0x00},
        {0x000000003F800000ULL,0xEEBD2AC0,0x03000000,0x00000001,0x00},
        {0x00000000BF800000ULL,0xEEBD2AC0,0x03000000,0xFFFFFFFF,0x00},
        {0x000000003F000000ULL,0xEEBD2AC0,0x03000000,0x00000000,0x10},
        {0x00000000BF000000ULL,0xEEBD2AC0,0x03000000,0x00000000,0x10},
        {0x0000000040200000ULL,0xEEBD2AC0,0x03000000,0x00000002,0x10},
        {0x0000000040600000ULL,0xEEBD2AC0,0x03000000,0x00000003,0x10},
        {0x00000000C0200000ULL,0xEEBD2AC0,0x03000000,0xFFFFFFFE,0x10},
        {0x00000000402CCCCDULL,0xEEBD2AC0,0x03000000,0x00000002,0x10},
        {0x00000000C02CCCCDULL,0xEEBD2AC0,0x03000000,0xFFFFFFFE,0x10},
        {0x00000000501502F9ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000D01502F9ULL,0xEEBD2AC0,0x03000000,0x80000000,0x01},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000CF000000ULL,0xEEBD2AC0,0x03000000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03000000,0x7FFFFF80,0x00},
        {0x00000000CEFFFFFFULL,0xEEBD2AC0,0x03000000,0x80000080,0x00},
        {0x000000007FC00000ULL,0xEEBD2AC0,0x03000000,0x00000000,0x01},
        {0x000000007F800001ULL,0xEEBD2AC0,0x03000000,0x00000000,0x01},
        {0x000000007F800000ULL,0xEEBD2AC0,0x03000000,0x7FFFFFFF,0x01},
        {0x00000000FF800000ULL,0xEEBD2AC0,0x03000000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2AC0,0x03400000,0x00000000,0x00},
        {0x000000003F800000ULL,0xEEBD2AC0,0x03400000,0x00000001,0x00},
        {0x00000000BF800000ULL,0xEEBD2AC0,0x03400000,0xFFFFFFFF,0x00},
        {0x000000003F000000ULL,0xEEBD2AC0,0x03400000,0x00000000,0x10},
        {0x00000000BF000000ULL,0xEEBD2AC0,0x03400000,0x00000000,0x10},
        {0x0000000040200000ULL,0xEEBD2AC0,0x03400000,0x00000002,0x10},
        {0x0000000040600000ULL,0xEEBD2AC0,0x03400000,0x00000003,0x10},
        {0x00000000C0200000ULL,0xEEBD2AC0,0x03400000,0xFFFFFFFE,0x10},
        {0x00000000402CCCCDULL,0xEEBD2AC0,0x03400000,0x00000002,0x10},
        {0x00000000C02CCCCDULL,0xEEBD2AC0,0x03400000,0xFFFFFFFE,0x10},
        {0x00000000501502F9ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000D01502F9ULL,0xEEBD2AC0,0x03400000,0x80000000,0x01},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000CF000000ULL,0xEEBD2AC0,0x03400000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03400000,0x7FFFFF80,0x00},
        {0x00000000CEFFFFFFULL,0xEEBD2AC0,0x03400000,0x80000080,0x00},
        {0x000000007FC00000ULL,0xEEBD2AC0,0x03400000,0x00000000,0x01},
        {0x000000007F800001ULL,0xEEBD2AC0,0x03400000,0x00000000,0x01},
        {0x000000007F800000ULL,0xEEBD2AC0,0x03400000,0x7FFFFFFF,0x01},
        {0x00000000FF800000ULL,0xEEBD2AC0,0x03400000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2AC0,0x03800000,0x00000000,0x00},
        {0x000000003F800000ULL,0xEEBD2AC0,0x03800000,0x00000001,0x00},
        {0x00000000BF800000ULL,0xEEBD2AC0,0x03800000,0xFFFFFFFF,0x00},
        {0x000000003F000000ULL,0xEEBD2AC0,0x03800000,0x00000000,0x10},
        {0x00000000BF000000ULL,0xEEBD2AC0,0x03800000,0x00000000,0x10},
        {0x0000000040200000ULL,0xEEBD2AC0,0x03800000,0x00000002,0x10},
        {0x0000000040600000ULL,0xEEBD2AC0,0x03800000,0x00000003,0x10},
        {0x00000000C0200000ULL,0xEEBD2AC0,0x03800000,0xFFFFFFFE,0x10},
        {0x00000000402CCCCDULL,0xEEBD2AC0,0x03800000,0x00000002,0x10},
        {0x00000000C02CCCCDULL,0xEEBD2AC0,0x03800000,0xFFFFFFFE,0x10},
        {0x00000000501502F9ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000D01502F9ULL,0xEEBD2AC0,0x03800000,0x80000000,0x01},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000CF000000ULL,0xEEBD2AC0,0x03800000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03800000,0x7FFFFF80,0x00},
        {0x00000000CEFFFFFFULL,0xEEBD2AC0,0x03800000,0x80000080,0x00},
        {0x000000007FC00000ULL,0xEEBD2AC0,0x03800000,0x00000000,0x01},
        {0x000000007F800001ULL,0xEEBD2AC0,0x03800000,0x00000000,0x01},
        {0x000000007F800000ULL,0xEEBD2AC0,0x03800000,0x7FFFFFFF,0x01},
        {0x00000000FF800000ULL,0xEEBD2AC0,0x03800000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x00},
        {0x000000003F800000ULL,0xEEBD2AC0,0x03C00000,0x00000001,0x00},
        {0x00000000BF800000ULL,0xEEBD2AC0,0x03C00000,0xFFFFFFFF,0x00},
        {0x000000003F000000ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x10},
        {0x00000000BF000000ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x10},
        {0x0000000040200000ULL,0xEEBD2AC0,0x03C00000,0x00000002,0x10},
        {0x0000000040600000ULL,0xEEBD2AC0,0x03C00000,0x00000003,0x10},
        {0x00000000C0200000ULL,0xEEBD2AC0,0x03C00000,0xFFFFFFFE,0x10},
        {0x00000000402CCCCDULL,0xEEBD2AC0,0x03C00000,0x00000002,0x10},
        {0x00000000C02CCCCDULL,0xEEBD2AC0,0x03C00000,0xFFFFFFFE,0x10},
        {0x00000000501502F9ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000D01502F9ULL,0xEEBD2AC0,0x03C00000,0x80000000,0x01},
        {0x000000004F000000ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000CF000000ULL,0xEEBD2AC0,0x03C00000,0x80000000,0x00},
        {0x000000004F800000ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x000000004EFFFFFFULL,0xEEBD2AC0,0x03C00000,0x7FFFFF80,0x00},
        {0x00000000CEFFFFFFULL,0xEEBD2AC0,0x03C00000,0x80000080,0x00},
        {0x000000007FC00000ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x01},
        {0x000000007F800001ULL,0xEEBD2AC0,0x03C00000,0x00000000,0x01},
        {0x000000007F800000ULL,0xEEBD2AC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x00000000FF800000ULL,0xEEBD2AC0,0x03C00000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2BC0,0x03000000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBD2BC0,0x03000000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBD2BC0,0x03000000,0xFFFFFFFF,0x00},
        {0x3FE0000000000000ULL,0xEEBD2BC0,0x03000000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBD2BC0,0x03000000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBD2BC0,0x03000000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBD2BC0,0x03000000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBD2BC0,0x03000000,0xFFFFFFFE,0x10},
        {0x400599999999999AULL,0xEEBD2BC0,0x03000000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBD2BC0,0x03000000,0xFFFFFFFE,0x10},
        {0x4202A05F20000000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBD2BC0,0x03000000,0x80000000,0x01},
        {0x41E0000000000000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0xC1E0000000000000ULL,0xEEBD2BC0,0x03000000,0x80000000,0x00},
        {0x41F0000000000000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBD2BC0,0x03000000,0x80000000,0x10},
        {0x41EFFFFFFFE00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0x41EFFFFFFFF00000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBD2BC0,0x03000000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBD2BC0,0x03000000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBD2BC0,0x03000000,0x7FFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBD2BC0,0x03000000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2BC0,0x03400000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBD2BC0,0x03400000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBD2BC0,0x03400000,0xFFFFFFFF,0x00},
        {0x3FE0000000000000ULL,0xEEBD2BC0,0x03400000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBD2BC0,0x03400000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBD2BC0,0x03400000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBD2BC0,0x03400000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBD2BC0,0x03400000,0xFFFFFFFE,0x10},
        {0x400599999999999AULL,0xEEBD2BC0,0x03400000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBD2BC0,0x03400000,0xFFFFFFFE,0x10},
        {0x4202A05F20000000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBD2BC0,0x03400000,0x80000000,0x01},
        {0x41E0000000000000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0xC1E0000000000000ULL,0xEEBD2BC0,0x03400000,0x80000000,0x00},
        {0x41F0000000000000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBD2BC0,0x03400000,0x80000000,0x10},
        {0x41EFFFFFFFE00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0x41EFFFFFFFF00000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBD2BC0,0x03400000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBD2BC0,0x03400000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBD2BC0,0x03400000,0x7FFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBD2BC0,0x03400000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2BC0,0x03800000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBD2BC0,0x03800000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBD2BC0,0x03800000,0xFFFFFFFF,0x00},
        {0x3FE0000000000000ULL,0xEEBD2BC0,0x03800000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBD2BC0,0x03800000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBD2BC0,0x03800000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBD2BC0,0x03800000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBD2BC0,0x03800000,0xFFFFFFFE,0x10},
        {0x400599999999999AULL,0xEEBD2BC0,0x03800000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBD2BC0,0x03800000,0xFFFFFFFE,0x10},
        {0x4202A05F20000000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBD2BC0,0x03800000,0x80000000,0x01},
        {0x41E0000000000000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0xC1E0000000000000ULL,0xEEBD2BC0,0x03800000,0x80000000,0x00},
        {0x41F0000000000000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBD2BC0,0x03800000,0x80000000,0x10},
        {0x41EFFFFFFFE00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0x41EFFFFFFFF00000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBD2BC0,0x03800000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBD2BC0,0x03800000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBD2BC0,0x03800000,0x7FFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBD2BC0,0x03800000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBD2BC0,0x03C00000,0xFFFFFFFF,0x00},
        {0x3FE0000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBD2BC0,0x03C00000,0xFFFFFFFE,0x10},
        {0x400599999999999AULL,0xEEBD2BC0,0x03C00000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBD2BC0,0x03C00000,0xFFFFFFFE,0x10},
        {0x4202A05F20000000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBD2BC0,0x03C00000,0x80000000,0x01},
        {0x41E0000000000000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0xC1E0000000000000ULL,0xEEBD2BC0,0x03C00000,0x80000000,0x00},
        {0x41F0000000000000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBD2BC0,0x03C00000,0x80000000,0x10},
        {0x41EFFFFFFFE00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x41EFFFFFFFF00000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBD2BC0,0x03C00000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBD2BC0,0x03C00000,0x7FFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBD2BC0,0x03C00000,0x80000000,0x01},
        {0x0000000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBC2B40,0x03000000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x3FE0000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBC2B40,0x03000000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBC2B40,0x03000000,0x00000004,0x10},
        {0xC004000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x400599999999999AULL,0xEEBC2B40,0x03000000,0x00000003,0x10},
        {0xC00599999999999AULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x4202A05F20000000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x41E0000000000000ULL,0xEEBC2B40,0x03000000,0x80000000,0x00},
        {0xC1E0000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x41F0000000000000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBC2B40,0x03000000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x41EFFFFFFFE00000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x00},
        {0x41EFFFFFFFF00000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBC2B40,0x03000000,0xFFFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBC2B40,0x03000000,0x00000000,0x01},
        {0x0000000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBC2B40,0x03400000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x3FE0000000000000ULL,0xEEBC2B40,0x03400000,0x00000001,0x10},
        {0xBFE0000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBC2B40,0x03400000,0x00000003,0x10},
        {0x400C000000000000ULL,0xEEBC2B40,0x03400000,0x00000004,0x10},
        {0xC004000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x400599999999999AULL,0xEEBC2B40,0x03400000,0x00000003,0x10},
        {0xC00599999999999AULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x4202A05F20000000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x41E0000000000000ULL,0xEEBC2B40,0x03400000,0x80000000,0x00},
        {0xC1E0000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x41F0000000000000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBC2B40,0x03400000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x41EFFFFFFFE00000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x00},
        {0x41EFFFFFFFF00000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x01},
        {0x7FF8000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBC2B40,0x03400000,0xFFFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBC2B40,0x03400000,0x00000000,0x01},
        {0x0000000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBC2B40,0x03800000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x3FE0000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x4004000000000000ULL,0xEEBC2B40,0x03800000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBC2B40,0x03800000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x400599999999999AULL,0xEEBC2B40,0x03800000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x4202A05F20000000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x41E0000000000000ULL,0xEEBC2B40,0x03800000,0x80000000,0x00},
        {0xC1E0000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x41F0000000000000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBC2B40,0x03800000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x41EFFFFFFFE00000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x00},
        {0x41EFFFFFFFF00000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x10},
        {0x7FF8000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBC2B40,0x03800000,0xFFFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBC2B40,0x03800000,0x00000000,0x01},
        {0x0000000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x00},
        {0x3FF0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000001,0x00},
        {0xBFF0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x3FE0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x10},
        {0xBFE0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x10},
        {0x4004000000000000ULL,0xEEBC2B40,0x03C00000,0x00000002,0x10},
        {0x400C000000000000ULL,0xEEBC2B40,0x03C00000,0x00000003,0x10},
        {0xC004000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x400599999999999AULL,0xEEBC2B40,0x03C00000,0x00000002,0x10},
        {0xC00599999999999AULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x4202A05F20000000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x01},
        {0xC202A05F20000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x41E0000000000000ULL,0xEEBC2B40,0x03C00000,0x80000000,0x00},
        {0xC1E0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x41F0000000000000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x01},
        {0x41DFFFFFFFC00000ULL,0xEEBC2B40,0x03C00000,0x7FFFFFFF,0x00},
        {0xC1E0000000100000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x41EFFFFFFFE00000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x00},
        {0x41EFFFFFFFF00000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x10},
        {0x7FF8000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x7FF0000000000001ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
        {0x7FF0000000000000ULL,0xEEBC2B40,0x03C00000,0xFFFFFFFF,0x01},
        {0xFFF0000000000000ULL,0xEEBC2B40,0x03C00000,0x00000000,0x01},
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        unsigned index = 0;
        for (const auto& c : cases) {
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, c.input, c.input >> 32, 0);
            vfp.writeDoubleD(1, 0xAABBCCDD, 0x12345678, 2);
            vfp.writeSingleS(7, c.control, 1, 0, 0);
            core.memory.write<uint32_t>(id, code, c.opcode); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Hardware conversion replay unexpectedly trapped");
            uint32_t value; vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (BIT(30) | 0x700), "Hardware RunFast conversion entered EX");
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, 2);
            if (low != c.result || high != 0x12345678)
                throw std::runtime_error("Hardware conversion result mismatch at vector " + std::to_string(index));
            vfp.readSingleS(7, &value, 1, 0, 0);
            if (value != (c.control | c.flags))
                throw std::runtime_error("Hardware conversion flags mismatch at vector " + std::to_string(index));
            vfp.readDoubleD(1, &low, &high, 0);
            check(low == uint32_t(c.input) && high == uint32_t(c.input >> 32), "Hardware conversion replay changed source");
            ++index;
        }
        // VFP_FPEXC_WRITE cases 14-18: completion clears causes, sets
        // VECITR=111 and preserves FP2V; a rejected CDP preserves all context.
        for (uint32_t initial : {0x40000000U, 0x50000000U, 0x40000700U,
                                 0x40000208U, 0x5000038DU, 0xD0000208U, 0U})
        for (uint32_t instruction : {0xEEB00A60U, 0xEE300A20U, 0xEEB00B41U})
        for (bool execute : {false, true}) {
            cpu.debugWriteRegister("cpsr", 0xDF);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, 0x3F800000, 0x40000000, 0);
            vfp.writeDoubleD(1, 0, 0x3FF00000, 1);
            vfp.writeSingleS(7, 0x03000000, 1, 0, 0);
            vfp.writeSingleS(7, 0x1E123A45, 9, 0, 0);
            vfp.writeSingleS(7, 0x2E654B32, 10, 0, 0);
            vfp.writeSingleS(7, initial, 8, 0, 0);
            core.memory.write<uint32_t>(id, code, execute ? instruction : instruction & 0x0FFFFFFF);
            cpu.debugWriteRegister("pc", code);
            bool completed = execute && (initial & 0xC0000000) == BIT(30);
            bool fault = execute && !completed;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4),
                  "VFP completion context exception mismatch");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (completed ? (initial & ~0x78DU) | 0x700 : initial),
                  "Completed VFP did not update FPEXC fields correctly");
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == (completed ? instruction : 0xEE123A45), "Completed VFP FPINST mismatch");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == (completed ? instruction : 0x2E654B32), "Completed VFP FPINST2 mismatch");
        }
        // FCVT_EXTRA's eight FZ=0 denormal bounce cases use raw input 1.
        for (bool wide : {false,true}) for (bool sign : {false,true}) for (bool zero : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, 1, 0, 0); vfp.writeDoubleD(1, 0xAABBCCDD, 0x12345678, 2);
            vfp.writeSingleS(7, BIT(25), 1, 0, 0);
            uint32_t opcode = 0xEEBC2040 | (wide ? 0xB00 : 0xA00) | (sign ? BIT(16) : 0) | (zero ? BIT(7) : 0);
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF11A10); // FPSCR trigger.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Input bounce was not deferred");
            uint32_t value; vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == 0xC0000780, "Hardware conversion input bounce FPEXC mismatch");
            vfp.readSingleS(7, &value, 9, 0, 0); check(value == opcode, "Hardware conversion FPINST mismatch");
            check(session.advance(id) == "step" && cpu.debugPc() == 4 && cpu.debugReadRegister("lr") == code + 8,
                  "Hardware conversion input bounce trigger mismatch");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, 2);
            check(low == 0xAABBCCDD && high == 0x12345678, "Input bounce modified destination");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpFloatToInteger(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint32_t single; uint64_t wide; int64_t rounded[4]; bool inexact; unsigned special, signedBounce, unsignedBounce; };
    const Case cases[] = {
        {0x00000000,0x0000000000000000ULL,{0LL,0LL,0LL,0LL},0,0,0,0},
        {0x80000000,0x8000000000000000ULL,{0LL,0LL,0LL,0LL},0,0,0,0},
        {0x3E800000,0x3FD0000000000000ULL,{0LL,1LL,0LL,0LL},1,0,0,0},
        {0xBE800000,0xBFD0000000000000ULL,{0LL,0LL,-1LL,0LL},1,0,0,15},
        {0x3F000000,0x3FE0000000000000ULL,{0LL,1LL,0LL,0LL},1,0,0,0},
        {0xBF000000,0xBFE0000000000000ULL,{0LL,0LL,-1LL,0LL},1,0,0,15},
        {0x3FC00000,0x3FF8000000000000ULL,{2LL,2LL,1LL,1LL},1,0,0,0},
        {0xBFC00000,0xBFF8000000000000ULL,{-2LL,-1LL,-2LL,-1LL},1,0,0,15},
        {0x40200000,0x4004000000000000ULL,{2LL,3LL,2LL,2LL},1,0,0,0},
        {0xC0200000,0xC004000000000000ULL,{-2LL,-2LL,-3LL,-2LL},1,0,0,15},
        {0x40300000,0x4006000000000000ULL,{3LL,3LL,2LL,2LL},1,0,0,0},
        {0xC0300000,0xC006000000000000ULL,{-3LL,-2LL,-3LL,-2LL},1,0,0,15},
        {0x4E800000,0x41D0000000000000ULL,{1073741824LL,1073741824LL,1073741824LL,1073741824LL},0,0,7,0},
        {0x4F000000,0x41E0000000000000ULL,{2147483648LL,2147483648LL,2147483648LL,2147483648LL},0,0,15,7},
        {0xCF000000,0xC1E0000000000000ULL,{-2147483648LL,-2147483648LL,-2147483648LL,-2147483648LL},0,0,7,15},
        {0x4F800000,0x41F0000000000000ULL,{4294967296LL,4294967296LL,4294967296LL,4294967296LL},0,0,15,15},
        {0x53800000,0x4270000000000000ULL,{1099511627776LL,1099511627776LL,1099511627776LL,1099511627776LL},0,0,15,15},
        {0xD3800000,0xC270000000000000ULL,{-1099511627776LL,-1099511627776LL,-1099511627776LL,-1099511627776LL},0,0,15,15},
        {0x7FC12345,0x7FF8123456789ABCULL,{0,0,0,0},false,1,15,15},
        {0x7F800000,0x7FF0000000000000ULL,{0,0,0,0},false,2,15,15},
        {0xFF800000,0xFFF0000000000000ULL,{0,0,0,0},false,2,15,15},
        {1,1,{0,0,0,0},false,3,0,0},
        {0x80000001,0x8000000000000001ULL,{0,0,0,0},false,3,0,0},
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0); core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        for (const auto& c : cases) for (bool wide : {false,true}) for (bool sign : {false,true})
        for (unsigned mode = 0; mode < 4; ++mode) for (bool zero : {false,true})
        for (bool ioe : {false,true}) for (bool execute : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xDF); vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint64_t input = wide ? c.wide : c.single;
            vfp.writeDoubleD(1, uint32_t(input), input >> 32, 0); // Aliased source/destination S0/D0.
            uint32_t preset = 0xA3000002 | (mode << 22) | (ioe ? BIT(8) : 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            core.memory.write<uint32_t>(id, code, 0x0EBC0040 | (wide ? 0xB00 : 0xA00) |
                (sign ? BIT(16) : 0) | (zero ? BIT(7) : 0) | (execute ? 0x10000000 : 0));
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Float-to-integer did not execute/defer bounce");
            unsigned rounding = zero ? 3 : mode;
            bool bounce = execute && ioe && ((sign ? c.signedBounce : c.unsignedBounce) & (1 << rounding));
            uint32_t value; vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (bounce ? 0xC0000701U : BIT(30) | (execute ? 0x700 : 0)), "Float-to-integer IOE bounce incorrect");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            int64_t n = c.rounded[rounding]; bool negative = input >> (wide ? 63 : 31);
            int64_t minimum = sign ? -2147483648LL : 0, maximum = sign ? 2147483647LL : 4294967295LL;
            bool invalid = c.special == 1 || c.special == 2 || n < minimum || n > maximum;
            uint32_t result = c.special == 1 ? 0 : c.special == 2 ? uint32_t(negative ? minimum : maximum) :
                uint32_t(n < minimum ? minimum : n > maximum ? maximum : n);
            uint32_t flags = c.special == 3 ? BIT(7) : invalid ? BIT(0) : c.inexact ? BIT(4) : 0;
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, 0);
            check(low == (execute && !bounce ? result : uint32_t(input)) && high == uint32_t(input >> 32),
                  "Float-to-integer rounding/saturation/alias result incorrect");
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == (preset | (execute && !bounce ? flags : 0)), "Float-to-integer cumulative flags incorrect");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testFpscrWritableFields(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        for (unsigned bit = 0; bit < 34; ++bit) for (bool user : {false,true})
        for (bool execute : {false,true}) {
            uint32_t input = bit < 32 ? BIT(bit) : bit == 32 ? 0xFFFFFFFF : 0;
            bool reserved = bit == 5 || bit == 6 || bit == 13 || bit == 14 || bit == 19 || bit == 26 || bit == 27;
            uint32_t expected = bit < 32 ? (reserved ? 0 : input) : bit == 32 ? 0xF3F79F9F : 0;
            cpu.debugWriteRegister("cpsr", 0xDF);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0); vfp.writeSingleS(7, 0x60000012, 1, 0, 0);
            core.memory.write<uint32_t>(id, code, execute ? 0xEEE10A10 : 0x0EE10A10);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF11A10); // Read FPSCR to r1; not a CDP.
            cpu.debugWriteRegister("cpsr", user ? 0xD0 : 0xDF);
            cpu.debugWriteRegister("r0", input); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "FPSCR write unexpectedly faulted");
            check(session.advance(id) == "step" && cpu.debugPc() == code + 8, "FPSCR readback unexpectedly faulted");
            check(cpu.debugReadRegister("r1") == (execute ? expected : 0x60000012), "FPSCR implemented/reserved fields incorrect");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpPairTransferDecode(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.systemType = 2; session.trapUnhandled = 0; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        for (unsigned op = 0; op < 16; ++op) for (unsigned cm : {0U,7U,14U,15U})
        for (bool wide : {false,true}) for (bool write : {false,true}) for (bool execute : {false,true}) {
            if (!wide && op == 3 && cm == 15) continue; // Pair beyond s31 is not a defined payload case.
            cpu.debugWriteRegister("cpsr", 0xDF);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, 0xA300109F, 1, 0, 0);
            for (unsigned n = 0; n < 16; ++n) vfp.writeDoubleD(1, 0x11110000 + 2*n, 0x11110001 + 2*n, n);
            uint32_t opcode = (write ? 0x0C410000 : 0x0C510000) | (wide ? 0xB00 : 0xA00) |
                (op << 4) | cm | (execute ? 0x10000000 : 0);
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("r0", 0x87654321); cpu.debugWriteRegister("r1", 0x12345678); cpu.debugWriteRegister("pc", code);
            bool valid = op == 1 || (!wide && op == 3), fault = execute && !valid;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "VFP pair opcode decode incorrect");
            if (fault) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xDF,
                             "VFP pair undefined context incorrect");
            unsigned first = 2*cm + (!wide && op == 3);
            check(cpu.debugReadRegister("r0") == (execute && valid && !write ? 0x11110000 + first : 0x87654321) &&
                  cpu.debugReadRegister("r1") == (execute && valid && !write ? 0x11110001 + first : 0x12345678),
                  "VFP pair read/undefined changed wrong ARM registers");
            for (unsigned n = 0; n < 32; ++n) {
                uint32_t value; vfp.readSingleS(0, &value, n / 2, 0, (n & 1) << 2);
                uint32_t expected = execute && valid && write && n == first ? 0x87654321 :
                    execute && valid && write && n == first + 1 ? 0x12345678 : 0x11110000 + n;
                check(value == expected, "VFP pair transfer corrupted payload");
            }
            uint32_t value; vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == 0xA300109F, "VFP pair transfer changed FPSCR");
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == BIT(30), "VFP pair decode fault changed FPEXC");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testVfpSingleTransferDecode(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.systemType = 2; session.trapUnhandled = 0; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
        for (unsigned cn : {0U,7U,15U}) for (unsigned cm = 0; cm < 16; ++cm)
        for (unsigned cp = 0; cp < 8; ++cp) for (bool write : {false,true})
        for (bool execute : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xDF);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            for (unsigned n = 0; n < 16; ++n) vfp.writeDoubleD(1, 0x11110000 + 2*n, 0x11110001 + 2*n, n);
            vfp.writeSingleS(7, 0xA300109F, 1, 0, 0); // Transfers ignore arithmetic trap enables.
            core.memory.write<uint32_t>(id, code, (write ? 0x0E000A10 : 0x0E100A10) |
                (cn << 16) | (cp << 5) | cm | (execute ? 0x10000000 : 0));
            cpu.debugWriteRegister("r0", 0x87654321); cpu.debugWriteRegister("pc", code);
            bool fault = execute && (cm || (cp & 3));
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "FMRS/FMSR reserved-field decode incorrect");
            if (fault) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xDF,
                             "FMRS/FMSR malformed instruction saved wrong exception context");
            unsigned sn = 2*cn + (cp >> 2);
            check(cpu.debugReadRegister("r0") == (execute && !fault && !write ? 0x11110000 + sn : 0x87654321),
                  "FMRS read wrong register or malformed transfer changed destination");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == BIT(30), "Malformed VFP transfer changed FPEXC");
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == 0xA300109F, "VFP transfer changed FPSCR");
            for (unsigned n = 0; n < 16; ++n) {
                uint32_t low, high; vfp.readDoubleD(1, &low, &high, n);
                check(low == (execute && !fault && write && sn == 2*n ? 0x87654321 : 0x11110000 + 2*n) &&
                      high == (execute && !fault && write && sn == 2*n+1 ? 0x87654321 : 0x11110001 + 2*n),
                      "FMSR wrote wrong register or malformed transfer corrupted payload");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testVfpPreciseIxe(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    // Every decoded arithmetic family, including copy/sign and conversions.
    const uint32_t operations[] = {
        0xEE000A00, 0xEE000A40, 0xEE100A00, 0xEE100A40,
        0xEE200A00, 0xEE200A40, 0xEE300A00, 0xEE300A40, 0xEE800A00,
        0xEEB00A40, 0xEEB00AC0, 0xEEB10A40, 0xEEB10AC0,
        0xEEB40A40, 0xEEB40AC0, 0xEEB50A40, 0xEEB50AC0,
        0xEEB70AC0, 0xEEB80A40, 0xEEB80AC0,
        0xEEBC0A40, 0xEEBC0AC0, 0xEEBD0A40, 0xEEBD0AC0
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (uint32_t op : operations) for (bool wide : {false,true})
        for (bool execute : {false,true}) for (bool enabled : {false,true})
        for (bool pending : {false,true}) for (uint32_t stale : {0U, 0x1000058DU}) {
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            for (unsigned n = 0; n < 16; ++n)
                vfp.writeDoubleD(1, 0x3F800000 + n, 0x40000000 + n, n);
            const uint32_t fpscr = 0xA337109F; // IXE, vector fields, preset cumulative flags.
            vfp.writeSingleS(7, fpscr, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE123A45, 9, 0, 0);
            vfp.writeSingleS(7, 0x2E654B32, 10, 0, 0);
            uint32_t fpexc = stale | (enabled ? BIT(30) : 0) | (pending ? BIT(31) : 0);
            vfp.writeSingleS(7, fpexc, 8, 0, 0);
            core.memory.write<uint32_t>(id, code, (op & 0x0FFFFFFF) |
                (wide ? 0x100 : 0) | (execute ? 0x10000000 : 0));
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (execute ? 4U : code + 4),
                  "VFP CDP IXE did not trap precisely/conditionally");
            if (execute) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xD3,
                               "VFP CDP IXE exception context incorrect");
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (fpexc | (execute && enabled ? BIT(31) : 0)), "VFP CDP IXE corrupted FPEXC");
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == 0xEE123A45, "VFP CDP IXE captured FPINST");
            vfp.readSingleS(7, &value, 10, 0, 0);
            check(value == 0x2E654B32, "VFP CDP IXE captured FPINST2");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == fpscr, "VFP CDP IXE modified FPSCR");
            for (unsigned n = 0; n < 16; ++n) {
                uint32_t low, high;
                check(vfp.readDoubleD(1, &low, &high, n), "IXE incorrectly trapped register transfer");
                check(low == 0x3F800000 + n && high == 0x40000000 + n, "VFP CDP IXE modified operands");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpIntegerToFloat(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Case { uint32_t input; bool signedInput; uint32_t single[4]; uint64_t wide; bool inexact; };
    // Stored IEEE bit patterns include ties of either parity, both signs,
    // signed extrema, and unsigned values that round up to 2^32.
    const Case cases[] = {
        {0x00000000, false, {0x00000000, 0x00000000, 0x00000000, 0x00000000}, 0x0000000000000000ULL, false},
        {0x00000001, false, {0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000}, 0x3FF0000000000000ULL, false},
        {0xFFFFFFFF, false, {0x4F800000, 0x4F800000, 0x4F7FFFFF, 0x4F7FFFFF}, 0x41EFFFFFFFE00000ULL, true},
        {0x01000001, false, {0x4B800000, 0x4B800001, 0x4B800000, 0x4B800000}, 0x4170000010000000ULL, true},
        {0x01000003, false, {0x4B800002, 0x4B800002, 0x4B800001, 0x4B800001}, 0x4170000030000000ULL, true},
        {0x01FFFFFF, false, {0x4C000000, 0x4C000000, 0x4BFFFFFF, 0x4BFFFFFF}, 0x417FFFFFF0000000ULL, true},
        {0x7FFFFFFF, false, {0x4F000000, 0x4F000000, 0x4EFFFFFF, 0x4EFFFFFF}, 0x41DFFFFFFFC00000ULL, true},
        {0x80000000, false, {0x4F000000, 0x4F000000, 0x4F000000, 0x4F000000}, 0x41E0000000000000ULL, false},
        {0x80000001, false, {0x4F000000, 0x4F000001, 0x4F000000, 0x4F000000}, 0x41E0000000200000ULL, true},
        {0xFEFFFFFF, false, {0x4F7F0000, 0x4F7F0000, 0x4F7EFFFF, 0x4F7EFFFF}, 0x41EFDFFFFFE00000ULL, true},
        {0xFEFFFFFD, false, {0x4F7F0000, 0x4F7F0000, 0x4F7EFFFF, 0x4F7EFFFF}, 0x41EFDFFFFFA00000ULL, true},
        {0x12345678, false, {0x4D91A2B4, 0x4D91A2B4, 0x4D91A2B3, 0x4D91A2B3}, 0x41B2345678000000ULL, true},
        {0x00000000, true, {0x00000000, 0x00000000, 0x00000000, 0x00000000}, 0x0000000000000000ULL, false},
        {0x00000001, true, {0x3F800000, 0x3F800000, 0x3F800000, 0x3F800000}, 0x3FF0000000000000ULL, false},
        {0xFFFFFFFF, true, {0xBF800000, 0xBF800000, 0xBF800000, 0xBF800000}, 0xBFF0000000000000ULL, false},
        {0x01000001, true, {0x4B800000, 0x4B800001, 0x4B800000, 0x4B800000}, 0x4170000010000000ULL, true},
        {0x01000003, true, {0x4B800002, 0x4B800002, 0x4B800001, 0x4B800001}, 0x4170000030000000ULL, true},
        {0x01FFFFFF, true, {0x4C000000, 0x4C000000, 0x4BFFFFFF, 0x4BFFFFFF}, 0x417FFFFFF0000000ULL, true},
        {0x7FFFFFFF, true, {0x4F000000, 0x4F000000, 0x4EFFFFFF, 0x4EFFFFFF}, 0x41DFFFFFFFC00000ULL, true},
        {0x80000000, true, {0xCF000000, 0xCF000000, 0xCF000000, 0xCF000000}, 0xC1E0000000000000ULL, false},
        {0x80000001, true, {0xCF000000, 0xCEFFFFFF, 0xCF000000, 0xCEFFFFFF}, 0xC1DFFFFFFFC00000ULL, true},
        {0xFEFFFFFF, true, {0xCB800000, 0xCB800000, 0xCB800001, 0xCB800000}, 0xC170000010000000ULL, true},
        {0xFEFFFFFD, true, {0xCB800002, 0xCB800001, 0xCB800002, 0xCB800001}, 0xC170000030000000ULL, true},
        {0x12345678, true, {0x4D91A2B4, 0x4D91A2B4, 0x4D91A2B3, 0x4D91A2B3}, 0x41B2345678000000ULL, true},
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (const auto& c : cases) for (unsigned rounding = 0; rounding < 4; ++rounding)
        for (bool wide : {false,true}) for (bool alias : {false,true})
        for (bool ixe : {false,true}) for (bool execute : {false,true}) {
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, alias ? c.input : 0xAABBCCDD, 0x12345678, 0);
            vfp.writeDoubleD(1, c.input, 0x87654321, 1);
            uint32_t preset = 0x60000002 | (rounding << 22) | (ixe ? BIT(12) : 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0);
            uint32_t opcode = 0x0EB80040 | (wide ? 0xB00 : 0xA00) | (c.signedInput ? BIT(7) : 0) |
                (alias ? 0 : 1) | (execute ? 0x10000000 : 0); // NE/EQ with Z clear.
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("pc", code);
            bool fault = execute && ixe;
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "Integer-to-float IXE/condition handling incorrect");
            if (fault) check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == code + 4,
                             "Integer-to-float IXE was not precise");
            uint32_t low, high, value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (BIT(30) | (fault ? BIT(31) : execute ? 0x700 : 0)), "Precise IXE exceptional state incorrect");
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == (execute && !fault ? (opcode & 0x0FFFFFFF) | 0xE0000000 : 0xEE000A00), "Integer conversion FPINST incorrect");
            // Clear EX before inspecting ordinary VFP registers and FPSCR.
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.readDoubleD(1, &low, &high, 0);
            uint64_t expected = execute && !fault ? (wide ? c.wide : uint64_t(0x12345678) << 32 | c.single[rounding]) :
                (uint64_t(0x12345678) << 32) | (alias ? c.input : 0xAABBCCDD);
            check(low == uint32_t(expected) && high == uint32_t(expected >> 32), "Integer-to-float rounding/result incorrect");
            vfp.readDoubleD(1, &low, &high, 1);
            check(low == c.input && high == 0x87654321, "Integer-to-float changed source register");
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == (preset | (execute && !fault && !wide && c.inexact ? BIT(4) : 0)), "Integer-to-float cumulative/control flags incorrect");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpComparisonExceptions(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, dn = BIT(25), fz = BIT(24);
    const uint32_t singles[] = {0, 0x3F800000, 0x7FC12345, 0x7F812345, 1, 0x80000001};
    const uint64_t doubles[] = {0, 0x3FF0000000000000ULL, 0x7FF8123456789ABCULL,
        0x7FF0123456789ABCULL, 1, 0x8000000000000001ULL};
    struct Case { unsigned a, b; uint32_t control, flags, cumulative; int exception; bool exceptional; };
    const Case cases[] = {
        {2,1,dn,0x30000000,0,-1,false}, {1,2,dn,0x30000000,0,-1,false},
        {2,2,dn,0x30000000,0,-1,false}, {2,0,dn,0x30000000,0,-1,false},
        {3,1,dn,0x30000000,1,-1,false}, {1,3,dn,0x30000000,1,-1,false},
        {3,0,dn,0x30000000,1,-1,false},
        {2,1,dn,0x30000000,1,-1,true}, {2,0,dn,0x30000000,1,-1,true},
        {2,1,dn|BIT(8),0x30000000,0,-1,false},
        {3,1,dn|BIT(8),0,0,1,false}, {2,1,dn|BIT(8),0,0,1,true},
        {2,0,dn|BIT(8),0,0,1,true},
        {2,1,0,0,0,0x80,false}, {3,0,0,0,0,0x80,true},
        {4,0,0,0,0,0x80,false}, {1,4,0,0,0,0x80,false},
        {4,0,fz,0x60000000,0x80,-1,false}, {5,0,fz,0x60000000,0x80,-1,true},
        {4,1,fz,0x80000000,0x80,-1,true}, {1,5,fz,0x20000000,0x80,-1,false},
        {4,0,fz|BIT(15),0,0,0,false}, {5,1,fz|BIT(15),0,0,0,true}
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (const auto& c : cases) for (bool wide : {false,true})
        for (bool zero : {false,true}) for (bool execute : {false,true})
        for (uint32_t sticky : {0U, 0x81U}) {
            if (zero && c.b != 0) continue;
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint64_t a = wide ? doubles[c.a] : singles[c.a], b = wide ? doubles[c.b] : singles[c.b];
            vfp.writeDoubleD(1, a, a >> 32, 0); vfp.writeDoubleD(1, b, b >> 32, 1);
            uint32_t preset = 0xA0000012 | c.control | sticky;
            vfp.writeSingleS(7, preset, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE000A00, 9, 0, 0);
            uint32_t opcode = (zero ? 0x0EB50040 : 0x0EB40041) | (wide ? 0xB00 : 0xA00) |
                (c.exceptional ? BIT(7) : 0) | (execute ? 0x10000000 : 0); // NE passes, EQ fails.
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xE3A0302A); // Integer instruction may retire before trigger.
            core.memory.write<uint32_t>(id, code + 8, 0xEEF04A10); // FPSID is not a trigger.
            core.memory.write<uint32_t>(id, code + 12, 0xEEF1FA10); // FMSTAT is a trigger.
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Comparison exception was not deferred");
            bool exception = execute && c.exception >= 0;
            uint32_t value;
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == (exception ? 0xC0000700U | c.exception : BIT(30) | (execute ? 0x700 : 0)), "Comparison FPEXC cause/iteration state incorrect");
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == (execute ? (opcode & 0x0FFFFFFF) | 0xE0000000 : 0xEE000A00), "Comparison FPINST capture/AL normalization incorrect");
            check(session.advance(id) == "step" && cpu.debugReadRegister("r3") == 42, "Pending VFP exception blocked integer instruction");
            check(session.advance(id) == "step" && cpu.debugReadRegister("r4") == 0x410120B4, "FPSID incorrectly triggered pending exception");
            check(session.advance(id) == "step" && cpu.debugPc() == (exception ? 4U : code + 16), "FMSTAT trigger timing incorrect");
            if (exception) check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == code + 16,
                                 "Delayed VFP exception saved exceptional PC instead of trigger PC");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.readSingleS(7, &value, 1, 0, 0);
            uint32_t expected = execute ? (preset & 0x0FFFFFFF) | (exception ? preset & 0xF0000000 : c.flags) | c.cumulative : preset;
            check(value == expected, "Comparison FPSCR flags/cumulative state incorrect");
            uint32_t low, high;
            vfp.readDoubleD(1, &low, &high, 0);
            check(low == uint32_t(a) && high == uint32_t(a >> 32), "Exceptional compare modified operand");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpExceptionContext(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.systemType = 2;
    session.trapUnhandled = 0;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, data = 0x20060000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        cpu.debugWriteRegister("cpsr", 0xD3);
        uint32_t value;
        vfp.readSingleS(7, &value, 9, 0, 0);
        check(value == 0xEE000A00, "FPINST reset value incorrect");
        for (bool enabled : {false, true}) for (bool ex : {false, true})
        for (unsigned mode : {0x10U, 0x11U, 0x12U, 0x13U, 0x17U, 0x1BU, 0x1FU})
        for (unsigned sys : {0U, 1U, 6U, 7U, 8U, 9U, 10U})
        for (bool write : {false, true}) for (bool condition : {false, true}) {
            if ((sys == 6 || sys == 7) && write) continue; // Feature registers are read-only.
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeSingleS(7, 0x60000012, 1, 0, 0);
            vfp.writeSingleS(7, 0xEE300A01, 9, 0, 0);
            vfp.writeSingleS(7, 0xEE200B02, 10, 0, 0);
            uint32_t fpexc = (enabled ? BIT(30) : 0) | (ex ? BIT(31) : 0) | 0x1000038D;
            vfp.writeSingleS(7, fpexc, 8, 0, 0);
            const uint32_t input = 0xC000078D;
            uint32_t status = 0xA00000C0 | mode;
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", input);
            uint32_t opcode = (write ? 0xEEE00A10 : 0xEEF00A10) | (sys << 16);
            if (!condition) opcode &= 0x0FFFFFFF;
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("pc", code);
            bool fault = condition && (sys == 1 ? (!enabled || ex) : mode == 0x10 && (sys >= 8 || !enabled));
            check(session.advance(id) == "step" && cpu.debugPc() == (fault ? 4U : code + 4), "VFP system access privilege/EX handling incorrect");
            if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                             "VFP system exception saved wrong state");
            uint32_t old = sys == 0 ? 0x410120B4 : sys == 1 ? 0x60000012 : sys == 6 ? 0 :
                sys == 7 ? 0x11111111 : sys == 8 ? fpexc : sys == 9 ? 0xEE300A01 : 0xEE200B02;
            check(cpu.debugReadRegister("r0") == (!fault && condition && !write ? old : input), "VFP system access changed ARM destination incorrectly");
            cpu.debugWriteRegister("cpsr", 0xD3);
            for (unsigned reg : {8U, 9U, 10U}) {
                uint32_t expected = reg == 8 ? fpexc : reg == 9 ? 0xEE300A01 : 0xEE200B02;
                if (condition && !fault && write && sys == reg)
                    expected = reg == 9 ? (input & 0x0FFFFFFF) | 0xE0000000 : input;
                vfp.readSingleS(7, &value, reg, 0, 0);
                check(value == expected, "VFP system access corrupted saved exception context");
            }
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.readSingleS(7, &value, 1, 0, 0);
            check(value == (condition && !fault && write && sys == 1 ? input : 0x60000012), "VFP FPSCR access committed during EX/disabled state");
        }
        // Hardware VFP_FPEXC_WRITE case 1: SBZ fields and asymmetric
        // condition normalization of the two instruction-context registers.
        const uint32_t writes[] = {0, 0x40000000, 0xC0000000, 0x50000000,
            0x40000100, 0x40000200, 0x40000300, 0x40000400, 0x40000500,
            0x40000600, 0x40000700, 0x4000008D, 0x6FFFF872, 0xFFFFFFFF, 0x80000000};
        const uint32_t reads[] = {0, 0x40000000, 0xC0000000, 0x50000000,
            0x40000100, 0x40000200, 0x40000300, 0x40000400, 0x40000500,
            0x40000600, 0x40000700, 0x4000008D, 0x40000000, 0xD000078D, 0x80000000};
        for (unsigned n = 0; n < sizeof(writes) / sizeof(writes[0]); ++n) {
            cpu.debugWriteRegister("cpsr", 0xDF);
            vfp.writeSingleS(7, 0x1E123A45, 9, 0, 0);
            vfp.writeSingleS(7, 0x2E654B32, 10, 0, 0);
            cpu.debugWriteRegister("r0", writes[n]);
            core.memory.write<uint32_t>(id, code, 0xEEE80A10); // FMXR FPEXC,r0
            core.memory.write<uint32_t>(id, code + 4, 0xE1A00000); // MOV r0,r0
            cpu.debugWriteRegister("pc", code);
            for (unsigned step = 0; step < 2; ++step) {
                check(session.advance(id) == "step" && cpu.debugPc() == code + 4 * (step + 1),
                      "VFP context write/MOV unexpectedly faulted");
                vfp.readSingleS(7, &value, 8, 0, 0);
                check(value == reads[n], "FPEXC readback differs from hardware");
                vfp.readSingleS(7, &value, 9, 0, 0);
                check(value == 0xEE123A45, "FPINST software write did not force AL");
                vfp.readSingleS(7, &value, 10, 0, 0);
                check(value == 0x2E654B32, "FPINST2 software write changed condition bits");
            }
        }
        // System register transfers reserve all opcode2 and CRm bits. Do not
        // silently alias malformed encodings to a supported register.
        for (unsigned sys : {0U, 1U, 6U, 7U, 8U, 9U, 10U})
        for (unsigned cp = 0; cp < 8; ++cp) for (unsigned cm = 0; cm < 16; ++cm)
        for (bool write : {false,true}) {
            if (!cp && !cm) continue;
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            cpu.debugWriteRegister("r0", 0x12345678);
            uint32_t opcode = (write ? 0xEEE00A10 : 0xEEF00A10) | (sys << 16) | (cp << 5) | cm;
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 4 && cpu.debugReadRegister("r0") == 0x12345678,
                  "Reserved VFP system operand aliased valid register");
            vfp.readSingleS(7, &value, 8, 0, 0);
            check(value == BIT(30), "Malformed VFP system write changed FPEXC");
        }
        // Restored EX blocks the next ordinary transfer/CDP without committing it.
        for (uint32_t opcode : {0xEEB00A41U, 0xEEF1FA10U, 0xEE000A10U, 0xEE100A10U,
                                0xEC510B10U, 0xEC410B10U, 0xED920A00U, 0xED820A00U, 0xED220A02U}) {
            cpu.debugWriteRegister("cpsr", 0xD3);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, 0x11223344, 0x55667788, 0);
            vfp.writeDoubleD(1, 0x99AABBCC, 0xDDEEFF00, 1);
            vfp.writeSingleS(7, 0xEE300A01, 9, 0, 0);
            vfp.writeSingleS(7, BIT(30) | BIT(31), 8, 0, 0);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x12345678);
            cpu.debugWriteRegister("r2", data + 8);
            for (unsigned n = 0; n < 16; ++n) core.memory.write<uint8_t>(id, data + n, 0xCC);
            core.memory.write<uint32_t>(id, code, opcode);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 4, "Restored VFP EX did not bounce trigger instruction");
            check(cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == 0x12345678 &&
                  cpu.debugReadRegister("r2") == data + 8, "VFP trigger modified registers/writeback");
            for (unsigned n = 0; n < 16; ++n) check(core.memory.read<uint8_t>(id, data + n) == 0xCC, "VFP trigger wrote memory");
            vfp.readSingleS(7, &value, 9, 0, 0);
            check(value == 0xEE300A01, "Trigger replaced saved FPINST");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            uint32_t low, high;
            vfp.readDoubleD(1, &low, &high, 0);
            check(low == 0x11223344 && high == 0x55667788, "VFP trigger modified floating-point registers");
            // Retry after support code clears EX; use a simple transfer to prove recovery.
            core.memory.write<uint32_t>(id, code, 0xEE100A10); // FMRS r0,s0
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 0x11223344 && cpu.debugPc() == code + 4,
                  "VFP did not recover after clearing EX");
        }
        cpu.halt(0xFF);
    }
    session.trapUnhandled = originalPolicy;
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpComparisonFlags(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    // Explicit semantic ranks avoid using host subtraction/comparison as the oracle.
    struct Number { uint32_t single; uint64_t wide; int rank; };
    const Number values[] = {
        {0xFF800000, 0xFFF0000000000000ULL, -5}, // -infinity
        {0xFF7FFFFF, 0xFFEFFFFFFFFFFFFFULL, -4}, // largest negative finite
        {0xBF800000, 0xBFF0000000000000ULL, -3}, // -1
        {0x80800000, 0x8010000000000000ULL, -2}, // minimum negative normal
        {0x80000000, 0x8000000000000000ULL, 0},
        {0x00000000, 0x0000000000000000ULL, 0},
        {0x00800000, 0x0010000000000000ULL, 2},
        {0x3F800000, 0x3FF0000000000000ULL, 3},
        {0x7F7FFFFF, 0x7FEFFFFFFFFFFFFFULL, 4},
        {0x7F800000, 0x7FF0000000000000ULL, 5},
        {0x7FC12345, 0x7FF8123456789ABCULL, 99}, // quiet NaNs, both signs
        {0xFFC54321, 0xFFF8543212345678ULL, 99}
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        vfp.writeSingleS(7, BIT(30), 8, 0, 0);
        for (const auto& a : values) for (const auto& b : values)
        for (bool wide : {false, true}) for (bool zero : {false, true})
        for (bool exceptional : {false, true}) for (bool condition : {false, true}) {
            if (zero && b.single) continue;
            // E-variant NaN exception handling is a separate, still-open path.
            if (exceptional && (a.rank == 99 || b.rank == 99)) continue;
            uint64_t left = wide ? a.wide : a.single, right = wide ? b.wide : b.single;
            vfp.writeDoubleD(1, uint32_t(left), left >> 32, 0);
            vfp.writeDoubleD(1, uint32_t(right), right >> 32, 1);
            const uint32_t preset = 0xF0800012 | ((a.rank == 99 || b.rank == 99) ? BIT(25) | BIT(24) : 0);
            vfp.writeSingleS(7, preset, 1, 0, 0);
            cpu.debugWriteRegister("cpsr", 0xA00000D3);
            uint32_t opcode = (zero ? 0xEEB50040 : 0xEEB40041) | (wide ? 0xB00 : 0xA00) |
                (exceptional ? BIT(7) : 0);
            if (!condition) opcode &= 0x0FFFFFFF;
            core.memory.write<uint32_t>(id, code, opcode);
            core.memory.write<uint32_t>(id, code + 4, 0xEEF1FA10); // FMSTAT
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4 && cpu.cpsr == 0xA00000D3,
                  "VFP compare changed ARM flags or failed to execute");
            uint32_t flags = a.rank == 99 || b.rank == 99 ? 0x30000000 :
                a.rank == b.rank ? 0x60000000 : a.rank < b.rank ? 0x80000000 : 0x20000000;
            if (!condition) flags = preset & 0xF0000000;
            uint32_t fpscr;
            vfp.readSingleS(7, &fpscr, 1, 0, 0);
            check(fpscr == ((preset & 0x0FFFFFFF) | flags), "VFP compare produced wrong NZCV or changed other FPSCR bits");
            uint32_t low, high;
            vfp.readDoubleD(1, &low, &high, 0);
            check(low == uint32_t(left) && high == uint32_t(left >> 32), "VFP compare modified left operand");
            vfp.readDoubleD(1, &low, &high, 1);
            check(low == uint32_t(right) && high == uint32_t(right >> 32), "VFP compare modified right operand");
            check(session.advance(id) == "step" && cpu.cpsr == (0xD3 | flags), "FMSTAT did not copy compare flags");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testDataEndianness(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled;
    session.trapUnhandled = 0;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        const uint32_t normalTable = 0x20008000;
        core.memory.write<uint32_t>(id,normalTable,0x00000C0E);
        core.memory.write<uint32_t>(id,normalTable+0x200*4,0x20000C0E);
        cp.writeReg(id,2,0,0,normalTable); cp.writeReg(id,2,0,2,0); cp.writeReg(id,3,0,0,1);
        cp.mmuInvalidate(id);
        for (bool thumb : {false, true})
        for (bool user : {false, true})
        for (bool big : {false, true})
        for (bool store : {false, true})
        for (unsigned size : {1U, 2U, 4U})
        for (unsigned offset : {0U, 1U, 2U, 3U, 0x3FFU, 0xFFFU}) {
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(22) | BIT(23));
            uint32_t status = 0xA80F00D0 | (user ? 0 : 3) | (thumb ? BIT(5) : 0);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0x89ABCDEF);
            cpu.debugWriteRegister("r1", data + offset);
            for (unsigned n = 0; n < 8; ++n) core.memory.write<uint8_t>(id, data + offset + n, 0x80 + n);
            if (thumb) {
                core.memory.write<uint16_t>(id, code, big ? 0xB658 : 0xB650);
                uint16_t op = size == 1 ? 0x7808 : size == 2 ? 0x8808 : 0x6808;
                if (store) op &= ~BIT(11);
                core.memory.write<uint16_t>(id, code + 2, op);
                core.memory.write<uint16_t>(id, code + 4, 0xB650);
            } else {
                core.memory.write<uint32_t>(id, code, big ? 0xF1010200 : 0xF1010000);
                uint32_t op = size == 1 ? 0xE5D10000 : size == 2 ? 0xE1D100B0 : 0xE5910000;
                if (store) op &= ~BIT(20);
                core.memory.write<uint32_t>(id, code + 4, op);
                core.memory.write<uint32_t>(id, code + 8, 0xF1010000);
            }
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.cpsr == (status | (big ? BIT(9) : 0)), "SETEND changed wrong CPSR bits");
            check(session.advance(id) == "step", "Endian transfer did not execute");
            uint32_t loaded = 0;
            for (unsigned n = 0; n < size; ++n) loaded |= (0x80U + n) << (8 * (big ? size - 1 - n : n));
            check(cpu.debugReadRegister("r0") == (store ? 0x89ABCDEF : loaded), "Endian load returned wrong bytes");
            for (unsigned n = 0; n < 8; ++n) {
                uint8_t expected = 0x80 + n;
                if (store && n < size) expected = 0x89ABCDEF >> (8 * (big ? size - 1 - n : n));
                check(core.memory.read<uint8_t>(id, data + offset + n) == expected, "Endian store changed wrong bytes");
            }
            check(session.advance(id) == "step" && cpu.cpsr == status && cpu.debugPc() == code + (thumb ? 6 : 12),
                  "SETEND LE or little-endian instruction fetch failed");
        }
        // VFP doubles reverse word order as well as the bytes within each word.
        const uint32_t vfpModes[] = {0xEC800004, 0xECA00004, 0xED000001, 0xED200004, 0xED800001};
        const int vfpOffsets[] = {0, 0, -4, -16, 4};
        for (bool big : {false, true}) for (bool wide : {false, true})
        for (bool store : {false, true}) for (unsigned mode = 0; mode < 5; ++mode) {
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(22) | BIT(23));
            cpu.debugWriteRegister("cpsr", 0xD3 | (big ? BIT(9) : 0));
            cpu.debugWriteRegister("r2", data + 32);
            auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            for (unsigned n = 0; n < 16; ++n) vfp.writeDoubleD(1, 0x10203040 + 2 * n, 0x10203041 + 2 * n, n);
            for (unsigned n = 0; n < 64; ++n) core.memory.write<uint8_t>(id, data + n, n + 0x80);
            uint32_t first = data + 32 + vfpOffsets[mode];
            unsigned words = (mode == 2 || mode == 4) ? (wide ? 2 : 1) : 4;
            core.memory.write<uint32_t>(id, code, vfpModes[mode] | (2 << 16) | (wide ? 0xB00 : 0xA00) | (store ? 0 : BIT(20)));
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Endian VFP transfer failed");
            for (unsigned n = 0; n < 16; ++n) {
                uint32_t values[2];
                vfp.readDoubleD(1, &values[0], &values[1], n);
                for (unsigned k = 0; k < 2; ++k) {
                    unsigned reg = n * 2 + k;
                    uint32_t expected = 0x10203040 + reg;
                    if (!store && reg < words) {
                        expected = 0;
                        unsigned word = reg ^ (big && wide ? 1 : 0);
                        for (unsigned b = 0; b < 4; ++b)
                            expected |= (first - data + word * 4 + b + 0x80) << (8 * (big ? 3 - b : b));
                    }
                    check(values[k] == expected, "Endian VFP register word/byte order incorrect");
                }
            }
            for (unsigned n = 0; n < 64; ++n) {
                uint8_t expected = n + 0x80;
                if (store && data + n >= first && data + n < first + words * 4) {
                    unsigned byte = data + n - first;
                    unsigned reg = (byte / 4) ^ (big && wide ? 1 : 0);
                    expected = (0x10203040 + reg) >> (8 * (big ? 3 - (byte & 3) : byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "Endian VFP memory word/byte order incorrect");
            }
        }
        // E controls data, while EE controls both descriptor levels and exception entry.
        for (bool ee : {false, true}) for (bool big : {false, true}) for (bool page : {false, true}) {
            const uint32_t table = 0x20000000, second = 0x20004000, virtualCode = 0x40030000;
            auto descriptor = [&](uint32_t address, uint32_t value) {
                for (unsigned n = 0; n < 4; ++n)
                    core.memory.write<uint8_t>(id, address + n, value >> (8 * (ee ? 3 - n : n)));
            };
            descriptor(table + 0x400 * 4, page ? second | 1 : 0x20000C02);
            descriptor(second + 0x30 * 4, 0x20030032);
            descriptor(second + 0x60 * 4, 0x20060032);
            descriptor(table, 0x20000C02); // Exception vector mapping.
            cp.writeReg(id, 2, 0, 0, table);
            cp.writeReg(id, 3, 0, 0, 3);
            cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(22) | BIT(23) | (ee ? BIT(25) : 0));
            cp.mmuInvalidate(id);
            cpu.debugWriteRegister("cpsr", 0xD3 | (big ? BIT(9) : 0));
            cpu.debugWriteRegister("r1", 0x40060000);
            core.memory.write<uint32_t>(id, code, 0xE5910000);
            core.memory.write<uint32_t>(id, code + 4, 0xEF000000);
            core.memory.write<uint32_t>(id, table + 8, 0xE1B0F00E); // MOVS pc,lr restores E from SPSR.
            core.memory.write<uint32_t>(id, data, 0x11223344);
            cpu.debugWriteRegister("pc", virtualCode);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == (big ? 0x44332211U : 0x11223344U),
                  "Descriptor endianness incorrectly followed CPSR.E");
            check(session.advance(id) == "step" && cpu.debugPc() == 8 && cpu.cpsr == (0xD3U | (ee ? BIT(9) : 0)) &&
                  cpu.debugReadRegister("spsr") == (0xD3U | (big ? BIT(9) : 0)), "Exception EE or saved E incorrect");
            check(session.advance(id) == "step" && cpu.debugPc() == virtualCode + 8 && cpu.cpsr == (0xD3U | (big ? BIT(9) : 0)),
                  "Exception return did not restore data endianness");
        }
        cpu.halt(0xFF);
    }
    auto& arm9 = core.arms[ARM9];
    arm9.unhalt(0xFF);
    cp.writeReg(ARM9, 1, 0, 0, 0);
    for (bool thumb : {false, true}) for (bool big : {false, true}) {
        uint32_t status = 0xD3 | (thumb ? BIT(5) : 0);
        arm9.debugWriteRegister("cpsr", status);
        if (thumb) core.memory.write<uint16_t>(ARM9, code, big ? 0xB658 : 0xB650);
        else core.memory.write<uint32_t>(ARM9, code, big ? 0xF1010200 : 0xF1010000);
        arm9.debugWriteRegister("pc", code);
        check(session.advance(ARM9) == "step" && arm9.debugPc() == 4 &&
              arm9.debugReadRegister("spsr") == status && arm9.debugReadRegister("lr") == code + (thumb ? 2 : 4),
              "ARM9 SETEND did not retain undefined semantics with skipping enabled");
    }
    session.trapUnhandled = originalPolicy;
    session.systemType = originalSystem;
    session.start(true);
}

static void testSwapAlignment(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (unsigned control = 0; control < 4; ++control)
        for (unsigned off = 0; off < 4; ++off)
        for (bool byte : {false, true})
        for (bool condition : {false, true})
        for (unsigned dest : {0U, 1U}) {
            // Legacy unaligned word layout remains outside this fault-rule regression.
            if (!control && off && !byte && condition) continue;
            uint32_t address = data + 4 + off;
            cp.writeReg(id, 1, 0, 0, (control & 1 ? BIT(1) : 0) | (control & 2 ? BIT(22) : 0));
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r0", 0x87654321);
            cpu.debugWriteRegister("r1", 0xAABBCCDD);
            cpu.debugWriteRegister("r2", address);
            for (unsigned n = 0; n < 16; ++n) core.memory.write<uint8_t>(id, data + n, 0x10 + n);
            uint32_t opcode = 0xE1020091 | (dest << 12) | (byte ? BIT(22) : 0);
            if (!condition) opcode &= 0x0FFFFFFF;
            core.memory.write<uint32_t>(id, code, opcode);
            cp.writeReg(id, 5, 0, 0, 0xD);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "SWP alignment instruction did not execute");
            bool fault = condition && !byte && off;
            check(cpu.debugPc() == (fault ? 0x10U : code + 4), "SWP alignment/condition produced wrong PC");
            check(cp.readReg(id, 5, 0, 0) == (fault ? 0x801U : 0xDU), "SWP alignment fault status incorrect");
            if (fault) {
                check(cp.readReg(id, 6, 0, 0) == address && cpu.debugReadRegister("spsr") == 0xD3 &&
                      cpu.debugReadRegister("lr") == code + 8, "SWP alignment fault saved wrong state/address");
                cpu.debugWriteRegister("cpsr", 0xD3);
            }
            uint32_t regs[] = {0x87654321, 0xAABBCCDD, address};
            if (condition && !fault) regs[dest] = byte ? 0x14 + off : 0x17161514;
            check(cpu.debugReadRegister("r0") == regs[0] && cpu.debugReadRegister("r1") == regs[1] &&
                  cpu.debugReadRegister("r2") == regs[2], "SWP alignment corrupted registers");
            for (unsigned n = 0; n < 16; ++n) {
                uint8_t expected = 0x10 + n;
                if (condition && !fault && data + n >= address && data + n < address + (byte ? 1 : 4))
                    expected = 0xAABBCCDD >> (8 * (data + n - address));
                check(core.memory.read<uint8_t>(id, data + n) == expected, "SWP alignment corrupted memory");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testVfpAbortRestart(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t code = 0x20030000, table = 0x20080000, coarse = 0x20090000;
    const uint32_t va = 0x40000FFC, physical = 0x20060FFC;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, 0); cp.writeReg(id, 1, 0, 2, 0xF00000);
        core.memory.write<uint32_t>(id, table + 0x800, 0x20000C02);
        core.memory.write<uint32_t>(id, table + 0x1000, coarse | 1);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0); cp.writeReg(id, 3, 0, 0, 1);
        cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(23));
        for (bool decrement : {false,true}) for (bool store : {false,true})
        for (bool wide : {false,true}) for (unsigned faultWord = 0; faultWord < 2; ++faultWord)
        for (bool permission : {false,true}) for (bool execute : {false,true}) {
            const uint32_t base = va + (decrement ? 8 : 0);
            for (unsigned page = 0; page < 2; ++page) {
                uint32_t descriptor = 0x20060000 + page * 0x1000;
                descriptor |= page == faultWord ? (permission ? 2 : 0) : 0x32;
                if (page == faultWord && !permission) descriptor = 0;
                core.memory.write<uint32_t>(id, coarse + page * 4, descriptor);
                core.memory.write<uint32_t>(id, physical + page * 4, 0x12340000 + page);
            }
            cp.mmuInvalidate(id);
            cpu.debugWriteRegister("cpsr", 0xDF); cpu.debugWriteRegister("r2", base);
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            vfp.writeDoubleD(1, 0xABCD0000, 0xABCD0001, 0);
            uint32_t opcode = (decrement ? 0xED200000 : 0xECA00000) | (store ? 0 : BIT(20)) |
                (2 << 16) | (wide ? 0xB00 : 0xA00) | 2;
            core.memory.write<uint32_t>(id, code, execute ? opcode : opcode & 0x0FFFFFFF);
            cp.writeReg(id, 5, 0, 0, 0); cp.writeReg(id, 6, 0, 0, 0);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == (execute ? 0x10U : code + 4),
                  "VFP page-boundary abort/condition incorrect");
            check(cpu.debugReadRegister("r2") == base, "VFP abort changed base before retry");
            check(cp.readReg(id, 5, 0, 0) == (execute ? (permission ? 15U : 7U) | (store ? BIT(11) : 0) : 0) &&
                  cp.readReg(id, 6, 0, 0) == (execute ? va + faultWord * 4 : 0), "VFP abort status/address incorrect");
            if (execute) check(cpu.debugReadRegister("spsr") == 0xDF && cpu.debugReadRegister("lr") == code + 8,
                               "VFP abort return context incorrect");
            // Repair the mapping and reissue, preserving the original base and
            // any completed first transfer. Multiword payloads need not be atomic.
            for (unsigned page = 0; page < 2; ++page)
                core.memory.write<uint32_t>(id, coarse + page * 4, (0x20060000 + page * 0x1000) | 0x32);
            cp.mmuInvalidate(id); cpu.debugWriteRegister("cpsr", 0xDF);
            core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 4 &&
                  cpu.debugReadRegister("r2") == (decrement ? va : va + 8), "VFP retry/writeback incorrect");
            uint32_t low, high; vfp.readDoubleD(1, &low, &high, 0);
            check(low == (store ? 0xABCD0000 : 0x12340000) && high == (store ? 0xABCD0001 : 0x12340001),
                  "VFP retry lost register payload");
            for (unsigned n = 0; n < 2; ++n)
                check(core.memory.read<uint32_t>(id, physical + n * 4) == (store ? 0xABCD0000 : 0x12340000) + n,
                      "VFP retry used incorrect memory address");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testVfpAlignment(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    const uint32_t code = 0x20030000, data = 0x20060000;
    const uint32_t modes[] = {0xEC800000, 0xECA00000, 0xED000000, 0xED200000, 0xED800000};
    const int offsets[] = {0, 0, -4, -16, 4};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        auto& vfp = core.vfp11s[id];
        core.cp15.writeReg(id, 1, 0, 2, 0x00F00000); // Explicit VFP access for this fixture.
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (unsigned control = 1; control < 4; ++control)
        for (unsigned off = 0; off < 4; ++off)
        for (unsigned mode = 0; mode < 5; ++mode)
        for (bool store : {false, true})
        for (bool wide : {false, true})
        for (bool enabled : {false, true})
        for (bool condition : {false, true}) {
            uint32_t base = data + 64 + off, first = base + offsets[mode];
            bool scalar = mode == 2 || mode == 4;
            unsigned words = scalar ? (wide ? 2 : 1) : 4;
            cp.writeReg(id, 1, 0, 0, (control & 1 ? BIT(1) : 0) | (control & 2 ? BIT(22) : 0));
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r2", base);
            check(vfp.writeSingleS(7, BIT(30), 8, 0, 0), "Could not enable VFP fixture");
            for (unsigned n = 0; n < 16; ++n)
                check(vfp.writeDoubleD(1, 0xABCD0000 + n * 2, 0xABCD0001 + n * 2, n), "Could not seed VFP fixture");
            vfp.writeSingleS(7, enabled ? BIT(30) : 0, 8, 0, 0);
            for (unsigned n = 0; n < 128; ++n) core.memory.write<uint8_t>(id, data + n, n);
            uint32_t opcode = modes[mode] | (store ? 0 : BIT(20)) | (2 << 16) |
                (wide ? 0xB00 : 0xA00) | (scalar ? 1 : 4);
            if (!condition) opcode &= 0x0FFFFFFF; // EQ with Z clear: no access or enable check.
            core.memory.write<uint32_t>(id, code, opcode);
            cp.writeReg(id, 5, 0, 0, 0xD);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "VFP alignment instruction did not execute");
            bool fault = condition && enabled && off;
            bool undef = condition && !enabled;
            bool transferred = condition && enabled && !off;
            check(cpu.debugPc() == (fault ? 0x10U : undef ? 4U : code + 4), "VFP alignment/enable/condition produced wrong PC");
            check(cp.readReg(id, 5, 0, 0) == (fault ? 1U | (store ? BIT(11) : 0) : 0xDU),
                  "VFP alignment produced wrong DFSR");
            if (fault || undef) {
                check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == code + (fault ? 8 : 4),
                      "VFP exception saved wrong state");
                if (fault) check(cp.readReg(id, 6, 0, 0) == first, "VFP alignment FAR incorrect");
                cpu.debugWriteRegister("cpsr", 0xD3);
            }
            uint32_t expectedBase = base + (transferred ? (mode == 1 ? 16 : mode == 3 ? -16 : 0) : 0);
            check(cpu.debugReadRegister("r2") == expectedBase, "VFP alignment changed writeback incorrectly");
            vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            for (unsigned n = 0; n < 16; ++n) {
                uint32_t values[2];
                check(vfp.readDoubleD(1, &values[0], &values[1], n), "Could not read VFP fixture");
                for (unsigned k = 0; k < 2; ++k) {
                    unsigned reg = n * 2 + k;
                    uint32_t expected = 0xABCD0000 + reg;
                    if (transferred && !store && reg < words) {
                        unsigned byte = first - data + reg * 4;
                        expected = byte | ((byte + 1) << 8) | ((byte + 2) << 16) | ((byte + 3) << 24);
                    }
                    check(values[k] == expected, "VFP alignment changed register payload incorrectly");
                }
            }
            for (unsigned n = 0; n < 128; ++n) {
                uint8_t expected = n;
                if (transferred && store && data + n >= first && data + n < first + words * 4) {
                    unsigned byte = data + n - first;
                    expected = (0xABCD0000 + byte / 4) >> (8 * (byte & 3));
                }
                check(core.memory.read<uint8_t>(id, data + n) == expected, "VFP alignment changed memory incorrectly");
            }
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem;
    session.start(true);
}

static void testTranslationFaults(ScriptSession& session) {
    int system = Settings::systemType;
    Settings::systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x20000000, second = 0x20004000;
    const uint32_t code = 0x40030000, physicalCode = 0x20030000, bad = 0x50000000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.memory.write<uint32_t>(ARM11A, table, 0x20000C02);
    core.memory.write<uint32_t>(ARM11A, table + 0x400 * 4, 0x20000C02);
    core.memory.write<uint32_t>(ARM11A, table + 0x10, 0xE25EF008); // subs pc,lr,#8
    core.memory.write<uint32_t>(ARM11A, table + 0x0C, 0xE25EF004); // subs pc,lr,#4
    for (int i = 0; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cpu = core.arms[id];
        auto& cp = core.cp15;
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        cp.writeReg(id, 3, 0, 0, 0xFFFFFFFF); // Descriptor-fault tests use manager domains.
        cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 1, 0, 0, 0x800001);
        for (bool page : {false, true}) for (bool thumb : {false, true})
        for (bool write : {false, true}) for (bool indexed : {false, true}) {
            if (thumb && indexed) continue;
            uint32_t fs = page ? 0x37 : 5;
            core.memory.write<uint32_t>(id, table + 0x500 * 4, page ? second | (3 << 5) | 1 : 0);
            core.memory.write<uint32_t>(id, second, 0);
            cp.mmuInvalidate(id);
            uint32_t opcode = thumb ? (write ? 0x6008 : 0x6808) :
                indexed ? (write ? 0xE5A10004 : 0xE5B10004) : (write ? 0xE5810000 : 0xE5910000);
            core.memory.write<uint32_t>(id, physicalCode, opcode);
            uint32_t status = 0xA0000053 | (thumb ? 0x20 : 0);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", indexed ? bad - 4 : bad);
            cp.writeReg(id, 5, 0, 1, 0x140F);
            cp.writeReg(id, 6, 0, 1, 0x12345678);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10, "Translation fault missed data abort");
            check(cp.readReg(id, 5, 0, 0) == (fs | (write ? 0x800 : 0)) &&
                  cp.readReg(id, 6, 0, 0) == bad, "Wrong translation DFSR/FAR");
            check(cp.readReg(id, 5, 0, 1) == 0x100F && cp.readReg(id, 6, 0, 1) == code + (thumb ? 4 : 8),
                  "Translation abort corrupted IFSR or failed to update WFAR");
            check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8 &&
                  cpu.cpsr == ((status & ~0x3FU) | 0x197), "Data abort saved wrong state");
            check(cpu.debugReadRegister("r0") == 0xAABBCCDD &&
                  cpu.debugReadRegister("r1") == (indexed ? bad - 4 : bad), "Faulting transfer committed register writes");
            if (page) core.memory.write<uint32_t>(id, second, 0x20100032);
            else core.memory.write<uint32_t>(id, table + 0x500 * 4, 0x20100C02);
            cp.mmuInvalidate(id);
            core.memory.write<uint32_t>(id, 0x20100000, 0x11223344);
            check(session.advance(id) == "step" && cpu.debugPc() == code && cpu.cpsr == status,
                  "Data abort return failed");
            check(session.advance(id) == "step" && cpu.debugPc() == code + (thumb ? 2 : 4), "Data abort retry failed");
            check(write ? core.memory.read<uint32_t>(id, 0x20100000) == 0xAABBCCDD :
                          cpu.debugReadRegister("r0") == 0x11223344, "Repaired translation accessed wrong data");
        }
        for (bool thumb : {false, true}) {
            core.memory.write<uint32_t>(id, table + 0x500 * 4, 0);
            cp.mmuInvalidate(id);
            cp.writeReg(id, 5, 0, 0, 0x877);
            cp.writeReg(id, 6, 0, 0, 0xCFCFB53B);
            cp.writeReg(id, 5, 0, 1, 0);
            uint32_t status = 0xA0000053 | (thumb ? 0x20 : 0);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("pc", bad);
            check(cp.readReg(id, 5, 0, 1) == 0, "Speculative fetch committed IFSR before execution");
            bool failed = false;
            try { cp.read<uint32_t>(id, bad); } catch (const ArmMemoryFault&) { failed = true; }
            check(failed && cpu.debugPc() == bad && cpu.cpsr == status && cp.readReg(id, 5, 0, 1) == 0,
                  "Debugger read altered guest fault state");
            cp.writeReg(id, 7, 8, 0, bad);
            check(cp.readReg(id, 7, 4, 0) == 0xB && cp.readReg(id, 5, 0, 0) == 0x877,
                  "Translation query did not report a nontrapping PAR fault");
            check(session.advance(id) == "step" && cpu.debugPc() == 0x0C &&
                  cpu.debugReadRegister("lr") == bad + 4 && cpu.debugReadRegister("spsr") == status,
                  "Prefetch abort saved wrong return state");
            check(cp.readReg(id, 5, 0, 1) == 5 && cp.readReg(id, 5, 0, 0) == 0x877 &&
                  cp.readReg(id, 6, 0, 0) == 0xCFCFB53B, "Prefetch abort corrupted data fault state");
            core.memory.write<uint32_t>(id, table + 0x500 * 4, 0x20100C02);
            core.memory.write<uint32_t>(id, 0x20100000, thumb ? 0x202A : 0xE3A0002A);
            cp.mmuInvalidate(id);
            check(session.advance(id) == "step" && cpu.debugPc() == bad && cpu.cpsr == status,
                  "Prefetch abort return failed");
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 42,
                  "Prefetch abort retry did not execute repaired code");
        }
        core.memory.write<uint32_t>(id, table + 0x401 * 4, 0);
        core.memory.write<uint32_t>(id, 0x200FFFFC, 0xE12FFF11); // bx r1
        cp.mmuInvalidate(id);
        cp.writeReg(id, 5, 0, 1, 0);
        cpu.debugWriteRegister("cpsr", 0xD3);
        cpu.debugWriteRegister("r1", code);
        cpu.debugWriteRegister("pc", 0x400FFFFC);
        check(session.advance(id) == "step" && cpu.debugPc() == code && cp.readReg(id, 5, 0, 1) == 0,
              "Discarded speculative prefetch fault became architectural");
        cpu.halt(0xFF);
    }
    Settings::systemType = system;
    session.start(true);
}

static void testOperandRotations(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000;
    struct Rotate { unsigned amount; uint32_t value; bool carry; };
    const Rotate rotations[] = {
        {0,0x80000001,false}, {1,0xC0000000,true}, {8,0x01800000,false},
        {31,3,false}, {32,0x80000001,true}, {33,0xC0000000,true},
        {64,0x80000001,true}, {255,3,false}, {256,0x80000001,false}, {288,0x80000001,true}
    };
    struct Extend { uint32_t opcode; uint32_t plain[4], added[4]; };
    const Extend extensions[] = {
        {0xE6810072, {0xFFFEFF80,0xFF81007F,0xFF80FFFE,0x007FFF81},
                     {0x123255F8,0x11B556F7,0x11B45676,0x12B355F9}}, // SXTAB16
        {0xE6C10072, {0x00FE0080,0x0081007F,0x008000FE,0x007F0081},
                     {0x133256F8,0x12B556F7,0x12B45776,0x12B356F9}}, // UXTAB16
        {0xE6B10072, {0x00007F80,0xFFFFFE7F,0xFFFF81FE,0xFFFF8081},
                     {0x1234D5F8,0x123454F7,0x1233D876,0x1233D6F9}}, // SXTAH
        {0xE6F10072, {0x00007F80,0x0000FE7F,0x000081FE,0x00008081},
                     {0x1234D5F8,0x123554F7,0x1234D876,0x1234D6F9}}  // UXTAH
    };
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (const auto& r : rotations) for (bool carry : {false,true})
        for (unsigned form = 0; form < 3; ++form) {
            uint32_t status = 0x180F00D3 | (carry ? BIT(29) : 0) | (form == 2 ? BIT(5) : 0);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0x80000001); cpu.debugWriteRegister("r1", 0x80000001);
            cpu.debugWriteRegister("r2", r.amount);
            if (form == 2) core.memory.write<uint16_t>(id, code, 0x41D0); // rors r0,r2
            else core.memory.write<uint32_t>(id, code, form ? 0xE1B00271 : 0xE1A00271); // mov{s} r0,r1,ror r2
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == r.value,
                  "Register rotate result incorrect at zero/multiple-of-32/byte-masked amount");
            bool carryOut = (r.amount & 255) ? r.carry : carry;
            uint32_t expectedStatus = form ? (status & ~0xE0000000U) | (r.value & BIT(31)) | (carryOut ? BIT(29) : 0) : status;
            check(cpu.cpsr == expectedStatus, "Register rotate changed wrong flags");
        }
        for (bool carry : {false,true}) for (bool flags : {false,true}) {
            uint32_t status = 0x180F00D3 | (carry ? BIT(29) : 0);
            cpu.debugWriteRegister("cpsr", status);
            core.memory.write<uint32_t>(id, code, flags ? 0xE3B00042 : 0xE3A00042); // mov{s} r0,#0x42, no rotation
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 0x42 && cpu.cpsr == status,
                  "Unrotated immediate changed its result/carry");
        }
        if (id != ARM9) for (const auto& e : extensions) for (unsigned rotate = 0; rotate < 4; ++rotate)
        for (bool add : {false,true}) {
            uint32_t status = 0xB80F00D3;
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r1", 0x12345678); cpu.debugWriteRegister("r2", 0x81FE7F80);
            core.memory.write<uint32_t>(id, code, e.opcode | (rotate << 10) | (add ? 0 : 0xE0000));
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == (add ? e.added[rotate] : e.plain[rotate]),
                  "Rotated byte-pair/halfword extension or per-lane addition incorrect");
            check(cpu.cpsr == status, "Extension changed flags");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testThumbBranchOffsets(ScriptSession& session) {
    // GBATEK THUMB.16/19: signed imm8 * 2, from PC+4, and BL/BLX halves.
    // Backward branches must not use a negative signed C++ left shift.
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x21030000; // Leave room for both 4 MiB BL extremes.
    // NZCV truth tables, indexed by the four flag bits in architectural order.
    const uint16_t conditions[] = {0xF0F0, 0x0F0F, 0xCCCC, 0x3333, 0xFF00, 0x00FF,
        0xAAAA, 0x5555, 0x0C0C, 0xF3F3, 0xAA55, 0x55AA, 0x0A05, 0xF5FA};
    struct Offset { uint16_t immediate; int32_t bytes; };
    const Offset offsets[] = {{0x80, -256}, {0xFF, -2}, {0, 0}, {1, 2}, {0x7F, 254}};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i <= ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, 0);
        for (unsigned cond = 0; cond < 14; ++cond) for (unsigned flags = 0; flags < 16; ++flags)
        for (const auto& offset : offsets) {
            core.memory.write<uint16_t>(id, code, 0xD000 | (cond << 8) | offset.immediate);
            uint32_t status = (flags << 28) | 0xF3;
            cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("pc", code);
            bool taken = conditions[cond] & (1U << flags);
            uint32_t expectedPc = taken ? code + 4 + offset.bytes : code + 2;
            check(session.advance(id) == "step" && cpu.debugPc() == expectedPc && cpu.cpsr == status,
                  "Thumb conditional branch changed target/flags at a signed displacement boundary");
        }
        const Offset upper[] = {{0x400, -4194304}, {0x7FF, -4096}, {0, 0}, {0x3FF, 4190208}};
        for (const auto& high : upper) for (uint16_t low : {0, 1, 0x7FF}) for (bool exchange : {false, true}) {
            uint16_t encodedLow = exchange ? low & 0x7FE : low; // BLX requires bit 0 clear.
            core.memory.write<uint16_t>(id, code, 0xF000 | high.immediate);
            core.memory.write<uint16_t>(id, code + 2, (exchange ? 0xE800 : 0xF800) | encodedLow);
            cpu.debugWriteRegister("cpsr", 0xB00000F3); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 2 &&
                  cpu.debugReadRegister("lr") == code + 4 + high.bytes,
                  "Thumb BL/BLX high displacement was not sign-extended correctly");
            uint32_t target = code + 4 + high.bytes + encodedLow * 2;
            if (exchange) target &= ~3U;
            check(session.advance(id) == "step" && cpu.debugPc() == target &&
                  cpu.debugReadRegister("lr") == code + 5 && cpu.cpsr == (exchange ? 0xB00000D3 : 0xB00000F3),
                  "Thumb BL/BLX changed its target/link/flags at a signed displacement boundary");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testStackGuardAbort(ScriptSession& session) {
    // Item 23 in emulator-shortcomings.md: exhausting a guest stack must reach
    // its guest abort handler, including when the stack lives in banked DSP RAM.
    // DDI 0360F 2.10.8 specifies precise MMU aborts and the base-restored model.
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
    const uint32_t code = 0x20030000, handler = code + 0x200, record = 0x20061000;
    const uint32_t table = 0x20080000, coarse = 0x20090000;
    const uint32_t guard = 0x1FF00000, mappedBottom = guard + 0x1000;
    const uint32_t abortTop = guard + 0x2000, stackTop = guard + 0x9000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (unsigned bank = 0; bank < 8; ++bank)
        mem.write<uint8_t>(ARM11A, 0x10140000 + bank, 0x80 | (bank << 2));
    mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02); // Identity code/records/tables.
    mem.write<uint32_t>(ARM11A, table + 0x1FF * 4, coarse | 1);
    mem.write<uint32_t>(ARM11A, coarse, 0); // Physical RAM exists, but has no virtual mapping.
    for (unsigned page = 1; page < 9; ++page)
        mem.write<uint32_t>(ARM11A, coarse + page * 4, (guard + page * 0x1000) | 0x13); // RW, XN.

    // This ARM handler saves its own frame, reads the architectural fault
    // registers, and switches banks to capture the interrupted SP/LR. It uses
    // the same exception-stack arrangement as the reporting firmware; the
    // overflowing main stack has already overwritten that RAM, but a fresh
    // handler frame can still be built there. No host callback handles the fault.
    const uint32_t handlerWords[] = {
        0xE92D401F, // push {r0-r4,lr}
        0xE59F403C, // ldr r4,record_literal
        0xEE150F10, // mrc p15,0,r0,c5,c0,0 (DFSR)
        0xEE161F10, // mrc p15,0,r1,c6,c0,0 (FAR)
        0xE14F2000, // mrs r2,spsr
        0xE10F3000, // mrs r3,cpsr
        0xE8A4400F, // stmia r4!,{r0-r3,lr}
        0xE1A0000D, // mov r0,sp
        0xE4840004, // str r0,[r4],#4
        0xE3C22020, // bic r2,r2,#0x20 (inspect interrupted bank in ARM state)
        0xE121F002, // msr cpsr_c,r2
        0xE1A0000D, // mov r0,sp
        0xE1A0100E, // mov r1,lr
        0xE121F003, // msr cpsr_c,r3
        0xE8A40003, // stmia r4!,{r0,r1}
        0xE3A0005A, // mov r0,#0x5a
        0xE5840000, // str r0,[r4] (publish after all fields)
        0xEAFFFFFE, // b .
        record
    };
    for (unsigned word = 0; word < sizeof(handlerWords) / 4; ++word)
        mem.write<uint32_t>(ARM11A, handler + word * 4, handlerWords[word]);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 1);
        for (bool thumb : {false,true}) for (bool system : {false,true})
        for (bool highVectors : {false,true}) for (bool pushFault : {false,true}) {
            unsigned savedBytes = thumb ? 20 : 36, frameBytes = savedBytes + 256;
            // Choose the phase within the final frame to exercise both a
            // failing PUSH and a successful PUSH followed by a faulting STR.
            unsigned phase = pushFault ? 8 : savedBytes + 16;
            uint32_t initialSp = stackTop - ((stackTop - mappedBottom - phase) % frameBytes);
            uint32_t lastSp = mappedBottom + phase;
            uint32_t faultAddress = pushFault ? lastSp - savedBytes : lastSp - frameBytes;
            uint32_t faultPc = code + (pushFault ? 0 : thumb ? 6 : 12);
            uint32_t sourceStatus = (system ? 0xDF : 0xD3) | (thumb ? BIT(5) : 0);
            uint32_t vectorPhysical = highVectors ? 0x200F0010 : 0x20000010;
            mem.write<uint32_t>(id, table, 0x20000C02);
            mem.write<uint32_t>(id, table + 0xFFF * 4, 0x20000C02);
            mem.write<uint32_t>(id, vectorPhysical, 0xE51FF004); // ldr pc,[pc,#-4]
            mem.write<uint32_t>(id, vectorPhysical + 4, handler);
            for (unsigned offset = 0; offset < 0x1000; offset += 4)
                mem.write<uint32_t>(id, guard + offset, 0xC0DEF00D);
            check(mem.read<uint32_t>(id, guard) == 0xC0DEF00D &&
                  mem.read<uint32_t>(id, guard + 0xFFC) == 0xC0DEF00D,
                  "Stack guard probe did not map its physical canary RAM");
            for (unsigned offset = 0; offset <= 32; offset += 4)
                mem.write<uint32_t>(id, record + offset, 0);
            if (thumb) {
                const uint16_t words[] = {0xB5F0, 0xB0C0, 0x3001, 0x9000, 0xF7FF, 0xFFFA};
                // push {r4-r7,lr}; sub sp,#256; adds r0,#1; str r0,[sp]; bl code
                for (unsigned n = 0; n < sizeof(words) / 2; ++n) mem.write<uint16_t>(id, code + n * 2, words[n]);
            } else {
                const uint32_t words[] = {0xE92D4FF0, 0xE24DDC01, 0xE2800001, 0xE58D0000, 0xEBFFFFFA};
                // push {r4-r11,lr}; sub sp,sp,#256; add r0,r0,#1; str r0,[sp]; bl code
                for (unsigned n = 0; n < sizeof(words) / 4; ++n) mem.write<uint32_t>(id, code + n * 4, words[n]);
            }
            cp.writeReg(id, 1, 0, 0, BIT(23) | BIT(22) | (highVectors ? BIT(13) : 0) | 1);
            cp.mmuInvalidate(id);
            cpu.debugWriteRegister("cpsr", 0xD7); cpu.debugWriteRegister("sp", abortTop);
            cpu.debugWriteRegister("cpsr", sourceStatus); cpu.debugWriteRegister("sp", initialSp);
            cpu.debugWriteRegister("r0", 0); cpu.debugWriteRegister("pc", code);
            unsigned steps = 0;
            while (mem.read<uint32_t>(id, record + 32) != 0x5A && steps++ < 2000)
                check(session.advance(id) == "step", "Stack guard probe failed to advance");
            check(steps < 2000, "Stack overflow failed to reach guest abort recorder");
            check(mem.read<uint32_t>(id, record) == 0x807 &&
                  mem.read<uint32_t>(id, record + 4) == faultAddress, "Stack overflow recorded wrong DFSR/FAR");
            check(mem.read<uint32_t>(id, record + 8) == sourceStatus &&
                  mem.read<uint32_t>(id, record + 12) == ((sourceStatus & ~0x3FU) | 0x197) &&
                  mem.read<uint32_t>(id, record + 16) == faultPc + 8, "Stack overflow recorded wrong abort context");
            check(mem.read<uint32_t>(id, record + 20) == abortTop - 24 &&
                  mem.read<uint32_t>(id, record + 24) == (pushFault ? lastSp : faultAddress) &&
                  mem.read<uint32_t>(id, record + 28) == code + (thumb ? 13 : 20),
                  "Stack overflow corrupted banked exception/interrupted SP/LR");
            for (unsigned offset = 0; offset < 0x1000; offset += 4)
                check(mem.read<uint32_t>(id, guard + offset) == 0xC0DEF00D,
                      "Faulting stack write escaped the virtual guard into physical RAM");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testTtbrPreservesTlb(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t first = 0x20000000, second = 0x20004000, va = 0x80000000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); core.arms[id].debugWriteRegister("cpsr", 0xDF);
        cp.writeReg(id, 3, 0, 0, 3); cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        core.memory.write<uint32_t>(id, 0x21000000, 0x11111111);
        core.memory.write<uint32_t>(id, 0x22000000, 0x22222222);
        core.memory.write<uint32_t>(id, first + 0x800 * 4, 0x21000C02);
        core.memory.write<uint32_t>(id, second + 0x800 * 4, 0x22000C02);
        for (unsigned which = 0; which < 3; ++which) {
            cp.writeReg(id, 2, 0, 0, first);
            cp.writeReg(id, 2, 0, 1, which == 1 ? first : second);
            cp.writeReg(id, 2, 0, 2, which == 1 ? 1 : 0);
            cp.mmuInvalidate(id);
            check(cp.read<uint32_t>(id, va) == 0x11111111, "TTBR initial mapping incorrect");
            cp.writeReg(id, 2, 0, which, which == 2 ? 1 : second);
            check(cp.read<uint32_t>(id, va) == 0x11111111 && cp.readCode<uint32_t>(id, va) == 0x11111111,
                  "Table-base/control write incorrectly invalidated unified TLB");
            // Disabling/re-enabling the MMU also preserves translations.
            cp.writeReg(id, 1, 0, 0, BIT(23));
            cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
            check(cp.read<uint32_t>(id, va) == 0x11111111, "MMU toggle discarded translation");
            cp.writeReg(id, 8, 5, 1, va); // Instruction encoding also invalidates unified TLB.
            check(cp.read<uint32_t>(id, va) == 0x22222222, "Explicit invalidation did not select new table");
        }
        cp.writeReg(id, 1, 0, 0, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testFastAccessInvalidation(ScriptSession& session) {
    // Accesses to a page skip their checks after the first one, until something
    // that the checks depend on changes. No TLB maintenance takes place here.
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, va = 0x50000000, pa = 0x20100000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        auto faults = [&](bool write) {
            try {
                if (write) cp.write<uint32_t>(id, va, 0x55555555);
                else cp.read<uint32_t>(id, va);
            } catch (const ArmMemoryFault&) { return true; }
            return false;
        };
        // Privileged read/write and user read-only, in domain 1 as a client.
        cpu.debugWriteRegister("cpsr", 0xDF);
        core.memory.write<uint32_t>(id, table + 0x500 * 4, pa | (2 << 10) | (1 << 5) | 2);
        core.memory.write<uint32_t>(id, pa, 0x11111111);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 1 << 2);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        cp.mmuInvalidate(id);
        check(cp.read<uint32_t>(id, va) == 0x11111111 && cp.read<uint32_t>(id, va) == 0x11111111,
              "Privileged read of mapped page failed");
        check(!faults(true) && core.memory.read<uint32_t>(id, pa) == 0x55555555, "Privileged write of mapped page failed");
        for (int pass = 0; pass < 2; ++pass) {
            cpu.debugWriteRegister("cpsr", 0xD0);
            check(!faults(false) && faults(true), "User access used privileged permissions");
            cpu.debugWriteRegister("cpsr", 0xDF);
            check(!faults(false) && !faults(true), "Privileged access used user permissions");
        }
        // Domain access control applies to translations that are already cached.
        cp.writeReg(id, 3, 0, 0, 0);
        check(faults(false) && faults(true), "Access ignored its domain becoming inaccessible");
        cp.writeReg(id, 3, 0, 0, 3 << 2);
        cpu.debugWriteRegister("cpsr", 0xD0);
        check(!faults(true), "Manager domain did not bypass permissions");
        cp.writeReg(id, 3, 0, 0, 1 << 2);
        check(faults(true) && !faults(false), "Access ignored its domain becoming a client");
        cpu.debugWriteRegister("cpsr", 0xDF);
        // The address is not backed by anything once it is no longer translated.
        cp.writeReg(id, 1, 0, 0, 0);
        check(faults(false) && faults(true), "Access used a translation with the MMU disabled");
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        check(cp.read<uint32_t>(id, va) == 0x55555555, "Access failed after enabling the MMU again");
        cp.writeReg(id, 1, 0, 0, 0);
    }
    session.systemType = originalSystem; session.start(true);
}
static void testFcse(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t table = 0x20000000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        cpu.debugWriteRegister("cpsr", 0xDF);
        check(cp.readReg(id, 13, 0, 0) == 0, "FCSE reset incorrect");
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 3);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        core.memory.write<uint32_t>(id, table, 0x21000C02);
        core.memory.write<uint32_t>(id, table + 0x20 * 4, 0x21100C02);
        core.memory.write<uint32_t>(id, table + 0x40 * 4, 0x21200C02);
        core.memory.write<uint32_t>(id, 0x21000100, 0x11111111);
        core.memory.write<uint32_t>(id, 0x21100100, 0x22222222);
        core.memory.write<uint32_t>(id, 0x21200100, 0x33333333);
        cp.mmuInvalidate(id);
        check(cp.read<uint32_t>(id, 0x100) == 0x11111111, "FCSE zero PID mapping incorrect");
        cp.writeReg(id, 13, 0, 0, 0x03FFFFFF);
        check(cp.readReg(id, 13, 0, 0) == 0x02000000, "FCSE writable PID mask incorrect");
        check(cp.read<uint32_t>(id, 0x100) == 0x22222222 && cp.readCode<uint32_t>(id, 0x100) == 0x22222222,
              "FCSE data/instruction relocation incorrect");
        check(cp.getReadPtr(id, 0x100) == cp.getReadPtr(id, 0x02000100), "FCSE instruction cache lookup used VA");
        cp.write<uint32_t>(id, 0x104, 0xAABBCCDD);
        check(core.memory.read<uint32_t>(id, 0x21100104) == 0xAABBCCDD, "FCSE write used wrong physical address");
        cp.writeReg(id, 7, 8, 0, 0x100);
        check((cp.readReg(id, 7, 4, 0) & 0xFFFFF001) == 0x21100000, "FCSE address query did not modify VA");
        core.memory.write<uint32_t>(id, table + 0x20 * 4, 0x21200C02);
        cp.writeReg(id, 13, 0, 0, 0x04000000);
        check(cp.read<uint32_t>(id, 0x100) == 0x33333333, "FCSE PID switch retained old VA mapping");
        cp.writeReg(id, 13, 0, 0, 0x02000000);
        check(cp.read<uint32_t>(id, 0x100) == 0x22222222, "FCSE switch incorrectly flushed MVA translation");
        cp.writeReg(id, 8, 7, 1, 0x100); // Maintenance operand is already an MVA.
        check(cp.read<uint32_t>(id, 0x100) == 0x22222222, "TLBI incorrectly applied FCSE to MVA operand");
        cp.writeReg(id, 8, 7, 1, 0x02000100);
        check(cp.read<uint32_t>(id, 0x100) == 0x33333333, "FCSE MVA invalidation failed");
        // Crossing 32 MiB must relocate each side from its original VA.
        core.memory.write<uint32_t>(id, table + 0x3F * 4, 0x21300C02);
        core.memory.write<uint8_t>(id, 0x213FFFFF, 0xAA);
        core.memory.write<uint8_t>(id, 0x21200000, 0xBB);
        check(cp.read<uint16_t>(id, 0x01FFFFFF) == 0xBBAA, "FCSE boundary read relocated high VA");
        core.memory.write<uint32_t>(id, table + 0x21 * 4, 0);
        cp.mmuInvalidate(id);
        bool faulted = false;
        try { cp.read<uint32_t>(id, 0x00100000); }
        catch (const ArmMemoryFault& fault) { faulted = fault.address == 0x02100000 && fault.status == 5; }
        check(faulted, "FCSE translation fault did not report MVA");
        cp.writeReg(id, 1, 0, 0, BIT(23) | BIT(1) | 1);
        faulted = false;
        try { cp.read<uint32_t>(id, 1); }
        catch (const ArmMemoryFault& fault) { faulted = fault.address == 0x02000001 && fault.status == 1; }
        check(faulted, "FCSE alignment fault did not report MVA");
        cp.writeReg(id, 13, 0, 0, 0); cp.writeReg(id, 1, 0, 0, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testMmuMvaInvalidation(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, second = 0x20004000, va = 0x50000000, other = 0x60000000;
    const uint32_t oldPa = 0x21000000, newPa = 0x22000000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); core.arms[id].debugWriteRegister("cpsr", 0xDF);
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 3);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1); cp.writeReg(id, 13, 0, 1, 7);
        for (unsigned format = 0; format < 4; ++format) for (bool global : {false,true})
        for (unsigned bank : {5U,6U,7U}) for (unsigned operation : {1U,3U}) {
            uint32_t sibling = format == 1 ? 0x800 : 0x1000;
            auto descriptor = [&](uint32_t pa) {
                if (format == 0 || format == 3) {
                    uint32_t desc = pa | 0xC02 | (global ? 0 : BIT(17)) | (format == 3 ? BIT(18) : 0);
                    for (unsigned n = 0; n < (format == 3 ? 16U : 1U); ++n)
                        core.memory.write<uint32_t>(id, table + (0x500 + n) * 4, desc);
                } else {
                    core.memory.write<uint32_t>(id, table + 0x500 * 4, second | 1);
                    uint32_t desc = pa | 0x30 | (format == 1 ? 2 : 1) | (global ? 0 : BIT(11));
                    for (unsigned n = 0; n < (format == 1 ? 1U : 16U); ++n)
                        core.memory.write<uint32_t>(id, second + n * 4, desc);
                }
            };
            cp.mmuInvalidate(id); descriptor(oldPa);
            core.memory.write<uint32_t>(id, table + 0x600 * 4, oldPa | 0xC02);
            core.memory.write<uint32_t>(id, oldPa, 0x11111111);
            core.memory.write<uint32_t>(id, oldPa + sibling, 0x33333333);
            core.memory.write<uint32_t>(id, newPa, 0x22222222);
            core.memory.write<uint32_t>(id, newPa + sibling, 0x44444444);
            check(cp.read<uint32_t>(id, va) == 0x11111111 && cp.read<uint32_t>(id, va + sibling) == 0x33333333 &&
                  cp.read<uint32_t>(id, other) == 0x11111111, "MVA initial translation incorrect");
            descriptor(newPa);
            core.memory.write<uint32_t>(id, table + 0x600 * 4, newPa | 0xC02);
            cp.writeReg(id, 8, bank, operation, va | 0xF08); // Wrong ASID, ignored bits 11:8.
            bool removed = global || operation == 3;
            check(cp.read<uint32_t>(id, va) == (removed ? 0x22222222U : 0x11111111U), "MVA/ASID match incorrect");
            check(cp.read<uint32_t>(id, va + sibling) == (removed ? 0x44444444U : 0x33333333U), "MVA invalidation missed descriptor fragment");
            check(cp.read<uint32_t>(id, other) == 0x11111111, "MVA invalidation evicted unrelated translation");
            cp.writeReg(id, 8, bank, operation, va | 7);
            check(cp.readCode<uint32_t>(id, va) == 0x22222222 && cp.read<uint32_t>(id, va + sibling) == 0x44444444,
                  "Matching MVA invalidation did not rewalk");
        }
        cp.writeReg(id, 1, 0, 0, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testMmuAsids(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, second = 0x20004000, va = 0x50000000;
    const uint32_t oldPa = 0x20100000, newPa = 0x20200000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        core.arms[id].debugWriteRegister("cpsr", 0xDF);
        check(cp.readReg(id, 13, 0, 1) == 0, "Context ID reset incorrect");
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 3);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        for (unsigned format = 0; format < 3; ++format) for (bool global : {false,true}) {
            auto descriptor = [&](uint32_t pa) {
                if (format == 0) core.memory.write<uint32_t>(id, table + 0x500 * 4,
                    pa | 0xC02 | (global ? 0 : BIT(17)));
                else {
                    core.memory.write<uint32_t>(id, table + 0x500 * 4, second | 1);
                    core.memory.write<uint32_t>(id, second, pa | 0x30 | (format == 1 ? 2 : 1) | (global ? 0 : BIT(11)));
                }
            };
            core.memory.write<uint32_t>(id, oldPa, 0x11111111);
            core.memory.write<uint32_t>(id, newPa, 0x22222222);
            cp.mmuInvalidate(id); descriptor(oldPa);
            cp.writeReg(id, 13, 0, 1, 0x12345601);
            check(cp.readReg(id, 13, 0, 1) == 0x12345601, "Context ID lost process bits");
            check(cp.read<uint32_t>(id, va) == 0x11111111, "Initial ASID mapping incorrect");
            descriptor(newPa);
            cp.writeReg(id, 13, 0, 1, 0xABCDEF01); // Process ID changes, ASID unchanged.
            check(cp.read<uint32_t>(id, va) == 0x11111111, "Process ID change discarded translation");
            cp.writeReg(id, 13, 0, 1, 2);
            check(cp.read<uint32_t>(id, va) == (global ? 0x11111111U : 0x22222222U), "ASID/global lookup incorrect");
            descriptor(oldPa);
            cp.writeReg(id, 8, 7, 2, 1); // Another ASID must not evict this entry.
            check(cp.read<uint32_t>(id, va) == (global ? 0x11111111U : 0x22222222U), "TLBIASID evicted other ASID/global entry");
            cp.writeReg(id, 8, 7, 2, 0xFFFFFF02);
            check(cp.read<uint32_t>(id, va) == 0x11111111, "TLBIASID failed to invalidate matching entry");
            descriptor(newPa); cp.writeReg(id, 8, 7, 0, 0);
            check(cp.readCode<uint32_t>(id, va) == 0x22222222, "Full invalidation failed for global/instruction mapping");
            cp.writeReg(id, 13, 0, 1, 3);
            cp.write<uint32_t>(id, va, 0x33333333);
            check(core.memory.read<uint32_t>(id, newPa) == 0x33333333, "ASID write mapped wrong backing");
        }
        if (id == ARM11A) {
            // A stale entry must stay invalid after any number of invalidations.
            core.memory.write<uint32_t>(id, table + 0x500 * 4, oldPa | 0xC02 | BIT(17));
            core.memory.write<uint32_t>(id, oldPa, 0x11111111);
            cp.writeReg(id, 8, 7, 0, 0);
            cp.writeReg(id, 13, 0, 1, 4);
            check(cp.read<uint32_t>(id, va) == 0x11111111, "Mapping before repeated TLBIASID incorrect");
            core.memory.write<uint32_t>(id, table + 0x500 * 4, newPa | 0xC02 | BIT(17));
            for (unsigned count = 0; count < 1U << 24; ++count) cp.writeReg(id, 8, 7, 2, 4);
            check(cp.read<uint32_t>(id, va) == 0x33333333, "Repeated TLBIASID revived a stale entry");
        }
        cp.writeReg(id, 1, 0, 0, 0);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testMmuPermissions(ScriptSession& session) {
    int system = Settings::systemType;
    Settings::systemType = 2;
    session.start(true);
    auto& core = *session.core;
    const uint32_t table = 0x20000000, second = 0x20004000;
    const uint32_t code = 0x40030000, physicalCode = 0x20030000, data = 0x50000000;
    const uint32_t physicalData = 0x20100000;
    // DDI 0360F Table 5-1: privileged R/W, user R/W, in bits 0..3.
    const unsigned rights[] = {0, 3, 7, 15, 0, 1, 5, 5};
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.memory.write<uint32_t>(ARM11A, table, 0x20000C02);
    core.memory.write<uint32_t>(ARM11A, table + 0x400 * 4, 0x20000C02);
    for (int i = 0; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        auto& cp = core.cp15;
        auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 1, 0, 0, 0x800001);
        auto descriptor = [&](unsigned format, unsigned ap, bool xn) {
            if (!format) core.memory.write<uint32_t>(id, table + 0x500 * 4,
                physicalData | (3 << 5) | ((ap & 3) << 10) | ((ap & 4) << 13) | (xn ? 16 : 0) | 2);
            else {
                core.memory.write<uint32_t>(id, table + 0x500 * 4, second | (3 << 5) | 1);
                core.memory.write<uint32_t>(id, second, physicalData | ((ap & 3) << 4) | ((ap & 4) << 7) |
                    (format == 1 ? 2 | (xn ? 1 : 0) : 1 | (xn ? 0x8000 : 0)));
            }
            cp.mmuInvalidate(id);
        };
        for (unsigned format = 0; format < 3; ++format) for (unsigned ap = 0; ap < 8; ++ap)
        for (unsigned domain = 0; domain < 4; ++domain) for (bool user : {false, true})
        for (bool write : {false, true}) {
            descriptor(format, ap, false);
            cp.writeReg(id, 3, 0, 0, 3 | (domain << 6)); // vectors/code domain is manager
            uint32_t status = 0xA00000C0 | (user ? 0x10 : 0x13);
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", data);
            core.memory.write<uint32_t>(id, physicalData, 0x11223344);
            core.memory.write<uint32_t>(id, physicalCode, write ? 0xE5810000 : 0xE5910000);
            cpu.debugWriteRegister("pc", code);
            bool allowed = domain == 3 || (domain == 1 && (rights[ap] & (1U << (unsigned(user) * 2 + unsigned(write)))));
            uint32_t fs = 0x30 | ((domain == 0 || domain == 2) ? (format ? 11 : 9) : (format ? 15 : 13));
            cp.writeReg(id, 5, 0, 0, 0);
            cp.writeReg(id, 6, 0, 0, 0);
            check(session.advance(id) == "step", "MMU permission access did not step");
            if (allowed) {
                check(cpu.debugPc() == code + 4 && cpu.cpsr == status && cp.readReg(id, 5, 0, 0) == 0,
                      "MMU rejected permitted access");
                check(write ? core.memory.read<uint32_t>(id, physicalData) == 0xAABBCCDD :
                              cpu.debugReadRegister("r0") == 0x11223344, "Permitted MMU access used wrong mapping");
            } else {
                check(cpu.debugPc() == 0x10 && cp.readReg(id, 5, 0, 0) == (fs | (write ? 0x800 : 0)) &&
                      cp.readReg(id, 6, 0, 0) == data, "MMU fault had wrong classification/address");
                check(cpu.debugReadRegister("r0") == 0xAABBCCDD && core.memory.read<uint32_t>(id, physicalData) == 0x11223344,
                      "Denied access committed a register or memory write");
            }
            // Translation query checks requested privilege, independently of CPSR.
            cp.writeReg(id, 7, 8, (user ? 2 : 0) | (write ? 1 : 0), data);
            check(cp.readReg(id, 7, 4, 0) == (allowed ? physicalData | 0x100 : 1 | ((fs & 15) << 1)),
                  "PAR access permission differs from guest access");
        }
        for (unsigned format = 0; format < 3; ++format) for (unsigned domain : {1U, 3U}) {
            descriptor(format, 3, true);
            cp.writeReg(id, 3, 0, 0, 3 | (domain << 6));
            cpu.debugWriteRegister("cpsr", 0xD3);
            core.memory.write<uint32_t>(id, physicalData, 0xE3A0002A);
            // Data reads of XN memory are allowed.
            check(cp.read<uint32_t>(id, data) == 0xE3A0002A, "XN incorrectly prohibited a data read");
            cp.writeReg(id, 5, 0, 1, 0);
            cpu.debugWriteRegister("pc", data);
            check(session.advance(id) == "step", "XN fetch did not step");
            check(domain == 3 ? cpu.debugPc() == data + 4 && cpu.debugReadRegister("r0") == 42 :
                  cpu.debugPc() == 0x0C && cp.readReg(id, 5, 0, 1) == (format ? 15U : 13U),
                  "XN/domain-manager fetch policy mismatch");
        }
        // ForceAP applies only with XP=1. A failed walk must not be cached:
        // the handler can set AP[0] and retry without a TLB invalidation.
        for (unsigned format = 0; format < 3; ++format) for (unsigned domain : {0U, 1U, 3U})
        for (bool write : {false, true}) {
            cp.writeReg(id, 1, 0, 0, 0x20800001);
            cp.writeReg(id, 3, 0, 0, 3 | (domain << 6));
            descriptor(format, 2, false); // AP[0] clear
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", data);
            core.memory.write<uint32_t>(id, physicalData, 0x11223344);
            core.memory.write<uint32_t>(id, physicalCode, write ? 0xE5810000 : 0xE5910000);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10,
                  "ForceAP failed to raise data abort");
            unsigned fs = format ? 0x36 : 3;
            check(cp.readReg(id, 5, 0, 0) == (fs | (write ? 0x800 : 0)) &&
                  cp.readReg(id, 6, 0, 0) == data && cpu.debugReadRegister("r0") == 0xAABBCCDD &&
                  core.memory.read<uint32_t>(id, physicalData) == 0x11223344,
                  "Wrong access-bit data abort priority/state");
            cp.writeReg(id, 7, 8, write ? 1 : 0, data);
            check(cp.readReg(id, 7, 4, 0) == (format ? 13U : 7U), "Wrong access-bit PAR fault");
            cp.writeReg(id, 5, 0, 1, 0);
            cpu.debugWriteRegister("pc", data);
            check(cp.readReg(id, 5, 0, 1) == 0 && session.advance(id) == "step" &&
                  cpu.debugPc() == 0x0C && cp.readReg(id, 5, 0, 1) == (format ? 6U : 3U),
                  "Wrong access-bit prefetch abort");
            uint32_t descriptorAddress = format ? second : table + 0x500 * 4;
            uint32_t entry = core.memory.read<uint32_t>(id, descriptorAddress);
            core.memory.write<uint32_t>(id, descriptorAddress, entry | (format ? 1 << 4 : 1 << 10));
            cp.writeReg(id, 3, 0, 0, 3 | (1 << 6));
            // No TLB invalidation here, intentionally.
            check(cp.read<uint32_t>(id, data) == 0x11223344, "Access-bit repair required a TLB flush");
            cp.writeReg(id, 7, 8, 0, data);
            check(cp.readReg(id, 7, 4, 0) == (physicalData | 0x100), "Repaired access-bit PAR remained faulted");
        }
        // XP=0 ignores ForceAP even with AP[0] clear; XP=1 ignores it when disabled.
        for (uint32_t control : {0x20000001U, 0x00800001U}) {
            cp.writeReg(id, 1, 0, 0, control);
            descriptor(0, 2, false);
            cpu.debugWriteRegister("cpsr", 0xD0);
            check(cp.read<uint32_t>(id, data) == 0x11223344, "ForceAP active with XP or ForceAP disabled");
        }
        cp.writeReg(id, 1, 0, 0, 0x800001);
        // ARM ARM A4 LDRT/LDRBT/STRT/STRBT: P=0,W=1 forces User access,
        // but leaves the executing mode and its banked registers unchanged.
        for (unsigned ap : {1U, 2U, 3U}) for (bool user : {false, true})
        for (bool translated : {false, true}) for (bool write : {false, true})
        for (bool byte : {false, true}) for (bool regOffset : {false, true})
        for (bool add : {false, true}) for (bool execute : {false, true}) {
            descriptor(0, ap, false);
            cp.writeReg(id, 3, 0, 0, 3 | (1 << 6));
            uint32_t status = user ? 0xD0 : 0xD3; // Z clear, EQ must not execute
            cpu.debugWriteRegister("cpsr", status);
            cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", data);
            cpu.debugWriteRegister("r2", 2);
            uint32_t opcode = (execute ? 0xE4000000 : 0x04000000) | (1 << 16) |
                (write ? 0 : 1 << 20) | (translated ? 1 << 21 : 0) |
                (byte ? 1 << 22 : 0) | (add ? 1 << 23 : 0) |
                (regOffset ? (1 << 25) | (1 << 7) | 2 : 4);
            core.memory.write<uint32_t>(id, physicalData, 0x11223344);
            core.memory.write<uint32_t>(id, physicalCode, opcode);
            cp.writeReg(id, 5, 0, 0, 0);
            cpu.debugWriteRegister("pc", code);
            bool allowed = !(user || translated) || ap == 3 || (ap == 2 && !write);
            bool abort = execute && !allowed;
            check(session.advance(id) == "step", "T-variant did not step");
            check(cpu.debugPc() == (abort ? 0x10 : code + 4) &&
                  cpu.debugReadRegister("r1") == (execute && allowed ? data + (add ? 4 : -4) : data),
                  "T-variant abort or post-index writeback mismatch");
            uint32_t expectedValue = execute && allowed && !write ? (byte ? 0x44 : 0x11223344) : 0xAABBCCDD;
            uint32_t expectedMemory = execute && allowed && write ? (byte ? 0x112233DD : 0xAABBCCDD) : 0x11223344;
            check(cpu.debugReadRegister("r0") == expectedValue &&
                  core.memory.read<uint32_t>(id, physicalData) == expectedMemory,
                  "T-variant data or denied-access isolation mismatch");
            if (abort) {
                check(cp.readReg(id, 5, 0, 0) == (write ? 0x83D : 0x3D) &&
                      cp.readReg(id, 6, 0, 0) == data && cpu.debugReadRegister("spsr") == status &&
                      cpu.debugReadRegister("lr") == code + 8, "T-variant saved wrong abort state");
                // A later privileged host read must not inherit forced User access.
                check(cp.read<uint32_t>(id, data) == expectedMemory, "T-variant privilege leaked after abort");
            } else check(cpu.cpsr == status && cp.readReg(id, 5, 0, 0) == 0,
                         "T-variant changed CPU mode or faulted on a failed condition");
        }
        // S/R are translation attributes: changing SCTLR alone must not alter
        // an existing entry. DACR and current privilege, in contrast, are live.
        for (bool extended : {false, true}) for (unsigned sr = 0; sr < 4; ++sr) {
            cp.writeReg(id, 1, 0, 0, 1 | (extended ? 0x800000 : 0) | (sr << 8));
            descriptor(0, 0, false);
            cp.writeReg(id, 3, 0, 0, 3 | (1 << 6));
            for (bool user : {false, true}) for (bool write : {false, true}) {
                cpu.debugWriteRegister("cpsr", user ? 0xD0 : 0xD3);
                bool allowed = !write && (sr == 2 || (sr == 1 && !user));
                bool failed = false;
                try {
                    if (write) cp.write<uint32_t>(id, data, 0x11223344);
                    else cp.read<uint32_t>(id, data);
                } catch (const ArmMemoryFault& fault) {
                    check(fault.status == 0x3D && fault.write == write, "Wrong S/R fault classification");
                    failed = true;
                }
                check(failed == !allowed, "Wrong legacy S/R permissions");
            }
            // Force a manager access, then revoke it without a TLB invalidation.
            cp.writeReg(id, 3, 0, 0, 3 | (3 << 6));
            cp.write<uint32_t>(id, data, 0x55667788);
            cp.writeReg(id, 3, 0, 0, 3);
            bool failed = false;
            try { cp.read<uint32_t>(id, data); }
            catch (const ArmMemoryFault& fault) { failed = fault.status == 0x39; }
            check(failed, "Cached translation bypassed changed DACR");
        }
        cpu.debugWriteRegister("cpsr", 0xD0);
        cp.writeReg(id, 1, 0, 0, 0x201); // R=1, S=0 permits user reads with AP=0
        cp.writeReg(id, 3, 0, 0, 3 | (1 << 6));
        descriptor(0, 0, false);
        check(cp.read<uint32_t>(id, data) == 0x55667788, "S/R mapping setup failed");
        cp.writeReg(id, 1, 0, 0, 1);
        check(cp.read<uint32_t>(id, data) == 0x55667788, "S/R changed a cached TLB entry");
        cp.mmuInvalidate(id);
        bool srFault = false;
        try { cp.read<uint32_t>(id, data); }
        catch (const ArmMemoryFault& fault) { srFault = fault.status == 0x3D; }
        check(srFault, "TLB refill did not apply new S/R permissions");
        // XP=0 small-page subregions: AP 3,1,2,0 in successive 1 KiB quarters.
        cp.writeReg(id, 1, 0, 0, 1);
        cp.writeReg(id, 3, 0, 0, 3 | (1 << 6));
        core.memory.write<uint32_t>(id, table + 0x500 * 4, second | (3 << 5) | 1);
        core.memory.write<uint32_t>(id, second, physicalData | (3 << 4) | (1 << 6) | (2 << 8) | 2);
        cp.mmuInvalidate(id);
        cpu.debugWriteRegister("cpsr", 0xD0);
        for (unsigned quarter = 0; quarter < 4; ++quarter) {
            bool failed = false;
            try { cp.read<uint32_t>(id, data + quarter * 1024); }
            catch (const ArmMemoryFault& fault) { failed = fault.status == 0x3F; }
            check(failed == (quarter == 1 || quarter == 3), "Cached legacy subpage permission was reused incorrectly");
        }
        core.memory.write<uint32_t>(id, physicalData + 1020, 0xE3A0002A);
        cp.writeReg(id, 5, 0, 1, 0);
        cpu.debugWriteRegister("pc", data + 1020);
        check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 42 && cp.readReg(id, 5, 0, 1) == 0,
              "Subpage speculative permission fault committed early");
        check(session.advance(id) == "step" && cpu.debugPc() == 0x0C && cp.readReg(id, 5, 0, 1) == 15,
              "Fast fetch bypassed legacy subpage permissions");
        cpu.halt(0xFF);
    }
    Settings::systemType = system;
    session.start(true);
}

static void testMpu9(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core;
    auto& cp = core.cp15;
    auto& cpu = core.arms[ARM9];
    for (int i = 0; i < ARM9; ++i) core.arms[i].halt(0xFF);
    const uint32_t code = 0x20030000, data = 0x20100000;
    cp.writeReg(ARM9, 1, 0, 0, 0);
    for (unsigned r = 0; r < 8; ++r) {
        check((cp.readReg(ARM9, 6, r, 0) & 1) == 0, "MPU region enabled at reset");
        cp.writeReg(ARM9, 6, r, 0, (r << 16) | 23);
        check(cp.readReg(ARM9, 6, r, 1) == ((r << 16) | 23), "MPU region read alias mismatch");
        cp.writeReg(ARM9, 6, r, 0, 0);
    }
    for (unsigned kind = 0; kind < 2; ++kind) {
        cp.writeReg(ARM9, 2, 0, kind, 0x123456A5);
        check(cp.readReg(ARM9, 2, 0, kind) == 0xA5, "MPU cache attribute readback mismatch");
        cp.writeReg(ARM9, 5, 0, kind + 2, 0x66666666);
        cp.writeReg(ARM9, 5, 0, kind, 0xE4E4);
        check(cp.readReg(ARM9, 5, 0, kind + 2) == 0x32103210 &&
              cp.readReg(ARM9, 5, 0, kind) == 0xE4E4, "MPU standard/extended permission alias mismatch");
    }
    cp.writeReg(ARM9, 3, 0, 0, 0x1234565A);
    check(cp.readReg(ARM9, 3, 0, 0) == 0x5A, "MPU buffer attribute readback mismatch");
    // Broad region 0 grants access; region 7 overrides it for the test data.
    cp.writeReg(ARM9, 6, 0, 0, 63); // 4 GiB, including the top of the address space
    cp.writeReg(ARM9, 6, 7, 0, data | 23); // 4 KiB
    cp.writeReg(ARM9, 5, 0, 3, 0x30000003);
    cp.writeReg(ARM9, 1, 0, 0, 1);
    const unsigned rights[] = {0, 3, 7, 15, 0, 1, 5};
    for (unsigned ap : {0U, 1U, 2U, 3U, 5U, 6U}) for (bool user : {false, true})
    for (bool write : {false, true}) for (bool thumb : {false, true}) {
        cp.writeReg(ARM9, 5, 0, 2, (ap << 28) | 3);
        uint32_t status = (user ? 0xD0 : 0xD3) | (thumb ? 0x20 : 0);
        cpu.debugWriteRegister("cpsr", status);
        cpu.debugWriteRegister("r0", 0xAABBCCDD);
        cpu.debugWriteRegister("r1", data);
        core.memory.write<uint32_t>(ARM9, data, 0x11223344);
        core.memory.write<uint32_t>(ARM9, code, thumb ? (write ? 0x6008 : 0x6808) : (write ? 0xE5810000 : 0xE5910000));
        cpu.debugWriteRegister("pc", code);
        bool allowed = rights[ap] & (1U << (unsigned(user) * 2 + unsigned(write)));
        check(session.advance(ARM9) == "step", "MPU access did not step");
        check(cpu.debugPc() == (allowed ? code + (thumb ? 2 : 4) : 0x10), "MPU permission/priority mismatch");
        check(cpu.debugReadRegister("r0") == (allowed && !write ? 0x11223344 : 0xAABBCCDD) &&
              core.memory.read<uint32_t>(ARM9, data) == (allowed && write ? 0xAABBCCDD : 0x11223344),
              "MPU denied access changed data");
        if (!allowed) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8,
                            "MPU abort saved wrong state");
    }
    cpu.debugWriteRegister("cpsr", 0xD3);
    cp.writeReg(ARM9, 5, 0, 2, 3); // data denied in region 7
    cp.writeReg(ARM9, 5, 0, 3, 0x30000003); // instructions permitted
    core.memory.write<uint32_t>(ARM9, data, 0xE3A0002A);
    cpu.debugWriteRegister("pc", data);
    check(session.advance(ARM9) == "step" && cpu.debugReadRegister("r0") == 42, "MPU executable-only fetch checked data AP");
    cp.writeReg(ARM9, 5, 0, 3, 3); // revoke execution, force new fetch
    cpu.debugWriteRegister("pc", data);
    check(session.advance(ARM9) == "step" && cpu.debugPc() == 0x0C && cpu.debugReadRegister("lr") == data + 4,
          "MPU execution revocation did not prefetch-abort");
    // T transfers from Supervisor still request User permissions on ARM9.
    cp.writeReg(ARM9, 5, 0, 2, 0x10000003);
    for (bool byte : {false, true}) for (bool write : {false, true}) {
        cpu.debugWriteRegister("cpsr", 0xD3);
        cpu.debugWriteRegister("r1", data);
        core.memory.write<uint32_t>(ARM9, code, (write ? 0xE4A10004 : 0xE4B10004) | (byte ? 1 << 22 : 0));
        cpu.debugWriteRegister("pc", code);
        check(session.advance(ARM9) == "step" && cpu.debugPc() == 0x10 && cpu.debugReadRegister("r1") == data,
              "ARM9 T transfer bypassed User MPU permissions or committed writeback");
    }
    // Region 0 alone: distinguish MPU acceptance from the external-bus decode.
    // A permitted unmapped address still raises an external abort, not an MPU
    // permission fault. This probe never reads an unknown peripheral register.
    cp.writeReg(ARM9, 6, 7, 0, 0);
    cp.writeReg(ARM9, 5, 0, 3, 3);
    for (unsigned size = 11; size <= 31; ++size) {
        uint32_t base = size == 31 ? 0 : 0x80000000;
        uint64_t length = uint64_t(1) << (size + 1);
        cp.writeReg(ARM9, 6, 0, 0, base | (size << 1) | 1);
        for (uint32_t inside : {base,uint32_t(base+length-1)}) {
            try { cp.getReadPtr(ARM9,inside); }
            catch (const ArmMemoryFault& fault) {
                check(fault.status==8,"MPU region rejected a covered address before external-bus decode");
            }
        }
        if (size == 31) continue;
        for (uint32_t outside : {base - 1, uint32_t(base + length)}) {
            bool denied = false;
            try { cp.getReadPtr(ARM9, outside); } catch (const ArmMemoryFault& fault) { denied = fault.status==13; }
            check(denied, "MPU region size leaked beyond its boundary");
        }
    }
    // TCM must pass the same MPU checks as external memory.
    cp.writeReg(ARM9, 1, 0, 0, 1 << 18); // ITCM on, MPU off
    cp.writeReg(ARM9, 9, 1, 1, 0xC); // 32 KiB ITCM
    cp.write<uint32_t>(ARM9, 0x800, 0xE3A0002A);
    cp.writeReg(ARM9, 6, 0, 0, 63);
    cp.writeReg(ARM9, 6, 7, 0, 23); // deny first 4 KiB including ITCM
    cp.writeReg(ARM9, 5, 0, 2, 3);
    cp.writeReg(ARM9, 5, 0, 3, 3);
    cp.writeReg(ARM9, 1, 0, 0, (1 << 18) | 1);
    for (unsigned kind = 0; kind < 3; ++kind) {
        bool denied = false;
        try {
            if (kind == 0) cp.read<uint32_t>(ARM9, 0x800);
            else if (kind == 1) cp.write<uint32_t>(ARM9, 0x800, 0);
            else cp.getReadPtr(ARM9, 0x800);
        } catch (const ArmMemoryFault&) { denied = true; }
        check(denied, "TCM bypassed MPU protection");
    }
    cp.writeReg(ARM9, 6, 7, 0, 0); // disabled overlay must expose region 0
    check(cp.read<uint32_t>(ARM9, 0x800) == 0xE3A0002A, "Denied TCM store modified memory");
    // Removing a covering region must fault; disabling MPU must bypass that check.
    cp.writeReg(ARM9, 6, 7, 0, 0);
    cp.writeReg(ARM9, 6, 0, 0, 0);
    bool failed = false;
    try { cp.read<uint32_t>(ARM9, data); } catch (const ArmMemoryFault&) { failed = true; }
    check(failed, "MPU uncovered address did not fault");
    cp.writeReg(ARM9, 1, 0, 0, 0);
    check(cp.read<uint32_t>(ARM9, data) == 0xE3A0002A, "Disabled MPU still denied access");
    session.start(true);
}

static void testModelOverrides(ScriptSession& session) {
    int savedSystem = Settings::systemType, savedUnit = Settings::unitType;
    Settings::systemType = 2;
    Settings::unitType = 3;
    session.systemType = 1;
    session.unitType = 0;
    session.start(true);
    check(!session.core->n3dsMode && session.core->memory.read<uint8_t>(ARM9, 0x10010010) == 0,
          "Session model overrides not applied");
    check(Settings::systemType == 2 && Settings::unitType == 3, "Session model changed saved settings");
    // A running core owns a snapshot, even if saved GUI settings change.
    Settings::systemType = 1;
    Settings::unitType = 2;
    check(session.core->memory.read<uint8_t>(ARM9, 0x10010010) == 0 && session.core->bootConfig.systemType == 1,
          "Running core changed model with global settings");
    session.systemType = session.unitType = -1;
    session.start(true);
    check(!session.core->n3dsMode && session.core->memory.read<uint8_t>(ARM9, 0x10010010) == 2,
          "Cleared model override did not inherit saved settings");
    Settings::systemType = savedSystem;
    Settings::unitType = savedUnit;
    session.start(true);
}

static void testCp15Defaults(ScriptSession& session) {
    session.start(true);
    auto& cp15 = session.core->cp15;
    for (int i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i);
        check(cp15.readReg(id, 1, 0, 0) == (id == ARM9 ? 0x78U : 0x54078U),
              "CP15 reset value belongs to the wrong CPU");
        cp15.writeReg(id, 1, 0, 0, 0);
        check((cp15.readReg(id, 1, 0, 0) & 0x78) == 0x78, "CP15 lost read-as-one bits");
    }
    cp15.writeReg(ARM9, 1, 0, 0, 0x52078);
    // Read the loader's value through an actual MRC, not just the host accessor.
    auto& cpu = session.core->arms[ARM9];
    session.core->memory.write<uint32_t>(ARM9, 0x20030000, 0xEE115F10); // mrc p15,0,r5,c1,c0,0
    cpu.debugWriteRegister("pc", 0x20030000);
    check(session.advance(ARM9) == "step" && cpu.debugReadRegister("r5") == 0x52078,
          "Guest CP15 control readback differs from the FIRM handoff");
}
static void testUdf(ScriptSession& session) {
    for (CpuId id : {ARM9, ARM11A}) for (bool thumb : {false, true})
    for (bool high : {false, true}) for (bool immediate : {false, true}) {
        session.start(true);
        auto& core = *session.core;
        auto& cpu = core.arms[id];
        const uint32_t code = 0x20030000, handler = code + 0x100;
        const uint32_t status = 0xA0000053 | (thumb ? 0x20 : 0); // SVC, FIQ masked, IRQ enabled
        const uint32_t next = code + (thumb ? 2 : 4);
        core.cp15.writeReg(id, 1, 0, 0, high ? BIT(13) : 0);
        if (thumb) {
            core.memory.write<uint16_t>(id, code, immediate ? 0xDEFF : 0xDE00);
            core.memory.write<uint16_t>(id, next, 0x202A); // movs r0,#42
        } else {
            core.memory.write<uint32_t>(id, code, immediate ? 0xE7F123F4 : 0xE7F000F0);
            core.memory.write<uint32_t>(id, next, 0xE3A0002A); // mov r0,#42
        }
        core.memory.write<uint32_t>(id, handler, 0xE1B0F00E); // movs pc,lr
        cpu.debugWriteRegister("cpsr", status);
        cpu.debugWriteRegister("sp", 0x20038000);
        cpu.debugWriteRegister("lr", 0x20039000);
        for (int r = 0; r < 13; ++r) cpu.debugWriteRegister("r" + std::to_string(r), 0x12340000 + r);
        cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step", "UDF did not execute");
        check(cpu.debugPc() == (high ? 0xFFFF0004U : 4U), "UDF selected the wrong exception vector");
        check(cpu.debugReadRegister("cpsr") == ((status & ~0x3FU) | 0x9B), "UDF did not enter ARM UND mode with IRQ masked");
        check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == next,
              "UDF saved the wrong CPSR or return address");
        for (int r = 0; r < 13; ++r)
            check(cpu.debugReadRegister("r" + std::to_string(r)) == 0x12340000U + r, "UDF corrupted a general register");
        // The synthetic boot ROM only parks. Execute a return handler in shared
        // RAM to verify banking, Thumb restoration, and the refilled pipeline.
        cpu.debugWriteRegister("pc", handler);
        check(session.advance(id) == "step" && cpu.debugPc() == next && cpu.cpsr == status,
              "Returning from UDF did not restore execution state");
        check(cpu.debugReadRegister("sp") == 0x20038000 && cpu.debugReadRegister("lr") == 0x20039000,
              "UDF corrupted the caller's banked registers");
        check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 42,
              "UDF return skipped the next instruction");
    }
    for (CpuId id : {ARM9, ARM11A}) {
        session.start(true);
        auto& cpu = session.core->arms[id];
        session.core->memory.write<uint32_t>(id, 0x20030000, 0x07F000F0); // UDFEQ with Z clear
        cpu.debugWriteRegister("cpsr", 0xD3);
        cpu.debugWriteRegister("pc", 0x20030000);
        check(session.advance(id) == "step" && cpu.debugPc() == 0x20030004 && cpu.cpsr == 0xD3,
              "A failed ARM condition still raised UDF");
    }
}
static void testPrimaryUndefined(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled, cases = 0;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000;
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            auto run = [&](uint32_t opcode, bool thumb, bool user, bool fault) {
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F) | (thumb ? BIT(5) : 0);
                uint32_t next = code + (thumb ? 2 : 4), vector = (i & 1) ? 0xFFFF0004 : 4;
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("r0", 0x13572468); cpu.debugWriteRegister("r1", 0x20060000);
                cpu.debugWriteRegister("r2", 0x89ABCDEF); cpu.debugWriteRegister("r3", 0xFEDCBA98);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                if (session.advance(id) != "step" || cpu.debugPc() != (fault ? vector : next))
                    throw std::runtime_error("Primary Undefined: CPU " + std::to_string(i) + " mask " +
                        std::to_string(selection) + " opcode " + std::to_string(opcode));
                check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status), "Primary Undefined changed CPSR");
                check(cpu.debugReadRegister("r0") == 0x13572468 && cpu.debugReadRegister("r1") == 0x20060000 &&
                      cpu.debugReadRegister("r2") == 0x89ABCDEF && cpu.debugReadRegister("r3") == 0xFEDCBA98,
                      "Primary Undefined changed operands");
                if (fault) check(cpu.debugReadRegister("lr") == next && cpu.debugReadRegister("spsr") == status,
                                 "Primary Undefined saved wrong return context");
                ++cases;
            };
            for (bool user : {false,true}) {
                for (uint32_t opcode : reservedArmCensus) {
                    run(opcode, false, user, true);
                    run(opcode & 0x0FFFFFFF, false, user, false); // Failed EQ.
                }
                for (const auto& range : primaryThumbRanges) for (uint32_t opcode = range[0]; opcode <= range[1]; ++opcode) {
                    if (id != ARM9 && (opcode == 0xBF20 || opcode == 0xBF30 || opcode == 0xBF40)) continue;
                    run(opcode, true, user, true);
                }
                for (uint32_t opcode : {0xF1400010U,0xF3001234U,0xF7F000F0U}) run(opcode, false, user, true);
            }
            cpu.halt(0xFF);
        }
    }
    printf("PRIMARY-UNDEFINED-PASS %u cases\n", cases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testHintDecodes(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled, cases = 0;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000;
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            auto arm = [&](uint32_t opcode) {
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", 0xDF);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "Hint event setup/probe failed");
            };
            for (bool thumb : {false,true}) for (unsigned imm = 0; imm < 256; ++imm)
            for (bool user : {false,true}) for (bool pendingEvent : {false,true})
            for (bool execute : {false,true}) {
                if (thumb && !execute) continue; // Thumb hints are unconditional.
                if (id != ARM9) {
                    arm(0xE320F004); arm(0xE320F002); // Establish an empty local event register.
                    check(!cpu.halted, "WFE failed to consume setup event");
                    if (pendingEvent) arm(0xE320F004);
                }
                uint32_t opcode = thumb ? 0xBF00 | imm : (execute ? 0xE320F000 : 0x0320F000) | imm;
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F) | (thumb ? BIT(5) : 0);
                bool supportedThumb = imm == 0x20 || imm == 0x30 || imm == 0x40;
                bool fault = thumb && (id == ARM9 || !supportedThumb);
                unsigned hint = id == ARM9 || !execute || fault ? 0 : thumb ? imm >> 4 : imm;
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("r0", 0x12345678);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                uint32_t expectedPc = fault ? ((i & 1) ? 0xFFFF0004 : 4) : code + (thumb ? 2 : 4);
                if (session.advance(id) != "step" || cpu.debugPc() != expectedPc)
                    throw std::runtime_error("Hint decode: CPU " + std::to_string(i) + " mask " +
                        std::to_string(selection) + " opcode " + std::to_string(opcode));
                check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status) &&
                      cpu.debugReadRegister("r0") == 0x12345678, "Hint changed flags or operands");
                unsigned halted = hint == 3 ? BIT(0) : hint == 2 && !pendingEvent ? BIT(1) : 0;
                check(cpu.halted == halted, "Hint wait state does not match WFE/WFI semantics");
                if (fault) check(cpu.debugReadRegister("lr") == code + 2 && cpu.debugReadRegister("spsr") == status,
                                 "Undefined Thumb hint saved wrong context");
                if (id != ARM9) {
                    bool event = hint == 4 || (pendingEvent && hint != 2);
                    arm(0xE320F002);
                    check(bool(cpu.halted & BIT(1)) == !event, "Hint lost, fabricated or failed to consume an event");
                    arm(0xE320F002);
                    check(cpu.halted & BIT(1), "Hint event was consumed more than once");
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    printf("HINT-DECODE-PASS %u cases\n", cases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testThumbHintWake(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts;
    constexpr uint32_t code = 0x20030000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (int i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (id == ARM11C || id == ARM11D) irq.writeCfg11MpBootcnt(i, 1);
        core.cp15.writeReg(id, 1, 0, 0, 0);
        irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1); irq.writeMpIeSet(0, UINT32_MAX, BIT(29));
        for (unsigned wait = 0; wait < 2; ++wait) for (bool masked : {false,true}) for (bool user : {false,true}) {
            cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", 0xDF);
            for (uint32_t op : {0xE320F004U,0xE320F002U}) {
                core.memory.write<uint32_t>(id, code, op); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "Thumb wait event setup failed");
            }
            uint32_t status = 0xA80F0060 | (user ? 0x10 : 0x1F) | (masked ? BIT(7) : 0);
            cpu.debugWriteRegister("cpsr", status);
            core.memory.write<uint16_t>(id, code, wait ? 0xBF20 : 0xBF30); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == code + 2 && cpu.halted == BIT(wait),
                  "Thumb wait did not enter the correct sleep state");
            irq.sendInterrupt(id, 29); irq.interrupt(id);
            check(bool(cpu.halted & BIT(wait)) == (wait == 1 && masked), "Thumb wait IRQ wake/mask mismatch");
            check(cpu.debugPc() == (masked ? code + 2 : 0x18U), "Thumb wait IRQ used wrong return/vector address");
            if (!masked) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 6,
                               "Thumb wait IRQ saved wrong Thumb return state");
            if (id == ARM11C || id == ARM11D)
                check(bool(irq.readCfg11MpBootcnt(i) & BIT(5)) == !(wait == 1 && masked), "Thumb wait changed secondary running bit incorrectly");
            irq.writeMpIpClear(0, UINT32_MAX, BIT(29)); cpu.halt(0xFF);
        }
        irq.writeMpIle(id, 1, 0);
    }
    puts("THUMB-HINT-WAKE-PASS 32 cases");
    session.systemType = originalSystem; session.start(true);
}

static void testDecoderFieldAliases(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled, cpsCases = 0, pldCases = 0, bxjCases = 0, clrexCases = 0, packedCases = 0;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000, data = 0x20060000, target = code + 0x100;
    for (unsigned selection : {0U,3U}) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            core.cp15.writeReg(id, 1, 0, 0, 0);
            auto run = [&](uint32_t opcode, uint32_t status) {
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", status);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "Decoder alias did not step");
            };
            for (bool user : {false,true}) for (bool big : {false,true})
            for (unsigned field = 0; field < 16; ++field) for (unsigned flags = 0; flags < 16; ++flags)
            for (bool bit5 : {false,true}) for (unsigned mode : {0U,31U}) {
                if ((field & 2) && !mode) continue; // Excluded in the hardware field census.
                uint32_t opcode = 0xF1000000 | (field << 16) | (flags << 6) | (bit5 ? BIT(5) : 0) | mode;
                uint32_t status = 0xA80F01C0 | (user ? 0x10 : 0x1F) | (big ? BIT(9) : 0);
                cpu.debugWriteRegister("r0", 0x12345678); run(opcode, status);
                bool fault = id == ARM9 || bit5;
                uint32_t expected = status;
                if (!fault && !(field & 14)) expected = (status & ~BIT(9)) | (opcode & BIT(9));
                else if (!fault && !user && (field & 8))
                    expected = field & 4 ? status | (opcode & 0x1C0) : status & ~(opcode & 0x1C0);
                uint32_t exceptionState = (status & ~(0x3FU | (id == ARM9 ? 0 : BIT(9)))) | 0x9B;
                check(cpu.debugPc() == (fault ? 4U : code + 4) &&
                      cpu.cpsr == (fault ? exceptionState : expected), "CPS/SETEND field decode mismatch");
                check(cpu.debugReadRegister("r0") == 0x12345678, "CPS/SETEND changed operands");
                if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                 "CPS/SETEND Undefined saved wrong context");
                ++cpsCases;
            }
            for (bool user : {false,true}) for (unsigned row = 0; row < 64; ++row)
            for (unsigned low = 0; low < 16; ++low) {
                uint32_t opcode = 0xF0000000 | ((0x40 + row) << 20) | (1 << 16) | (15 << 12) | (3 << 8) | (low << 4) | 4;
                bool completes = ((id == ARM9 ? pldCompletionRows9 : pldCompletionRows11)[row] >> low) & 1;
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F);
                cpu.debugWriteRegister("r0", 0x12345678); cpu.debugWriteRegister("r1", 0xF0000000);
                cpu.debugWriteRegister("r4", 0xFFFFFFFF); run(opcode, status);
                if (cpu.debugPc() != (completes ? code + 4 : 4U))
                    throw std::runtime_error("PLD field decode: CPU " + std::to_string(i) + " opcode " + std::to_string(opcode));
                check(cpu.cpsr == (completes ? status : (status & ~0x3FU) | 0x9B) &&
                      cpu.debugReadRegister("r0") == 0x12345678 && cpu.debugReadRegister("r1") == 0xF0000000,
                      "PLD/reserved form changed flags or operands");
                if (!completes) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                      "Reserved PLD shape saved wrong context");
                ++pldCases;
            }
            for (bool user : {false,true}) for (unsigned fields : {0U,0x123U,0x555U,0xAAAU,0xFFFU}) {
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F);
                for (bool thumb : {false,true}) for (bool execute : {false,true}) {
                    uint32_t opcode = (execute ? 0xE1200021 : 0x01200021) | (fields << 8);
                    cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("lr", 0xDEADBEEF);
                    cpu.debugWriteRegister("r1", target | (thumb ? 1 : 0)); run(opcode, status);
                    bool fault = execute && id == ARM9;
                    check(cpu.debugPc() == (fault ? 4U : execute ? target : code + 4), "BXJ SBO fields changed branch decode");
                    check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status | (execute && thumb ? BIT(5) : 0)),
                          "BXJ SBO variant changed CPSR");
                    check(cpu.debugReadRegister("lr") == (fault ? code + 4 : 0xDEADBEEF), "BXJ SBO variant changed LR");
                    ++bxjCases;
                }
                for (unsigned rm = 0; rm < 16; ++rm) {
                    cpu.debugWriteRegister("r2", data); core.memory.write<uint32_t>(id, data, 0x87654321);
                    if (id != ARM9) run(0xE1920F9F, status); // LDREX r0,[r2].
                    run(0xF5700010 | (fields << 8) | rm, status);
                    check(cpu.debugPc() == (id == ARM9 ? 4U : code + 4) &&
                          cpu.cpsr == (id == ARM9 ? (status & ~0x3FU) | 0x9B : status), "CLREX SBO variant decoded incorrectly");
                    if (id != ARM9) {
                        cpu.debugWriteRegister("r3", 0x12345678); run(0xE1821F93, status); // STREX r1,r3,[r2].
                        check(cpu.debugReadRegister("r1") == 1 && core.memory.read<uint32_t>(id, data) == 0x87654321,
                              "CLREX SBO variant failed to clear the monitor");
                    }
                    ++clrexCases;
                }
            }
            // Thumb CPS bit 3 is ignored. Include zero AIF masks and both modes.
            for (bool user : {false,true}) for (unsigned low = 0; low < 32; ++low) {
                uint32_t status = 0xA80F01E0 | (user ? 0x10 : 0x1F);
                run(0xB660 | low, status);
                uint32_t expected = user ? status : low & 16 ? status | ((low & 7) << 6) : status & ~((low & 7) << 6);
                check(cpu.debugPc() == (id == ARM9 ? 4U : code + 2) &&
                      cpu.cpsr == (id == ARM9 ? (status & ~0x3FU) | 0x9B : expected), "Thumb CPS bit 3 was not ignored");
                ++cpsCases;
            }
            // Canonical-vs-SBO metamorphic check; arithmetic semantics have
            // independent golden tests. These fields must not alter them.
            const uint32_t inputs[][2] = {{0x7FFF8000,0x80017FFF},{0xFFFFFFFF,1},{0x80FF007F,0xFF010180}};
            for (unsigned kind : {1U,2U,3U,5U,6U,7U}) for (unsigned op : {0U,1U,2U,3U,4U,7U})
            for (unsigned field = 0; field < 16; ++field) for (const auto& input : inputs) {
                uint32_t opcode = 0xE6000012 | (kind << 20) | (1 << 16) | (op << 5);
                uint32_t status = 0xA80F00DF;
                cpu.debugWriteRegister("r1", input[0]); cpu.debugWriteRegister("r2", input[1]);
                cpu.debugWriteRegister("r0", 0xDEADBEEF); run(opcode | 0xF00, status);
                uint32_t value = cpu.debugReadRegister("r0"), flags = cpu.cpsr;
                cpu.debugWriteRegister("r0", 0xDEADBEEF); run(opcode | (field << 8), status);
                check(cpu.debugReadRegister("r0") == value && cpu.cpsr == flags && cpu.debugPc() == (id == ARM9 ? 4U : code + 4),
                      "Packed arithmetic SBO field changed behavior");
                ++packedCases;
            }
            // The hardware's non-AL BKPT shape differs between the cores.
            run(0xF1212374, 0xA80F00DF);
            check(cpu.debugPc() == (id == ARM9 ? 12U : 4U) && cpu.debugReadRegister("spsr") == 0xA80F00DF &&
                  cpu.debugReadRegister("lr") == code + 4, "Unconditional BKPT processor decode mismatch");
            cpu.halt(0xFF);
        }
    }
    printf("DECODER-FIELD-ALIASES-PASS CPS %u PLD %u BXJ %u CLREX %u packed %u BKPT 10\n",
           cpsCases,pldCases,bxjCases,clrexCases,packedCases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testCp14HardwareCaptures(ScriptSession& session) {
    int savedSystem = session.systemType;
    unsigned savedPolicy = session.trapUnhandled, cases = 0;
    constexpr uint32_t code = 0x20030000, table = 0x20000000, pages = 0x20004000;
    constexpr uint32_t arena = 0x20060000, edge = 0x20061FFC;
    for (int model : {1,2}) for (unsigned policy = 0; policy < 4; ++policy) {
        session.systemType = model; session.trapUnhandled = policy; session.start(true);
        auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory;
        for (auto &cpu : core.arms) cpu.halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            if (model == 1 && (i == ARM11C || i == ARM11D)) continue;
            CpuId id = CpuId(i); auto &cpu = core.arms[id];
            if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", 0xDF);
            if (id != ARM9) {
                // Reproduce the captured virtual arenas with independent RAM
                // backing. 5000E000 is absent; 50004000 is APX=1, AP=00.
                for (unsigned n = 0; n < 4096; ++n) mem.write<uint32_t>(id, table + 4*n, 0);
                for (unsigned n = 0; n < 256; ++n) mem.write<uint32_t>(id, pages + 4*n, 0);
                mem.write<uint32_t>(id, table + 0x200*4, 0x20000C0E);
                mem.write<uint32_t>(id, table + 0x500*4, pages | 1);
                mem.write<uint32_t>(id, pages + 0x4C*4, arena | 0x7E);
                mem.write<uint32_t>(id, pages + 3*4, 0x2006107E);
                mem.write<uint32_t>(id, pages + 4*4, 0x2006224E);
                cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 2, 0, 2, 0);
                cp.writeReg(id, 3, 0, 0, 1); cp.mmuInvalidate(id);
                cp.writeReg(id, 1, 0, 0, BIT(0) | BIT(1) | BIT(22) | BIT(23));
            } else cp.writeReg(id, 1, 0, 0, 0);
            auto control = [&](uint32_t word, uint32_t value) {
                cpu.debugWriteRegister("cpsr", 0xDF); cpu.debugWriteRegister("r0", value);
                mem.write<uint32_t>(id, code, word); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "CP14 capture setup failed");
            };
            for (const auto &row : cp14Captures) {
                if (row.arm9 != (id == ARM9)) continue;
                if (id != ARM9) {
                    control(0xEE000E11, 0); control(0xEEE10E10, 0); control(0xEEE20E10, 0);
                    cp.writeReg(id, 5, 0, 0, 0); cp.writeReg(id, 5, 0, 1, 0);
                    cp.writeReg(id, 6, 0, 0, 0);
                }
                uint32_t physical = id == ARM9 ? 0x0805D340 : arena;
                for (unsigned n = 0; n < 32; ++n)
                    mem.write<uint32_t>(id, physical + 4*n, 0xA5C30000 | (n << 8) | (n ^ 0x5A));
                mem.write<uint32_t>(id, edge, 0x13579BDF);
                mem.write<uint32_t>(id, edge + 4, 0x2468ACE0);
                cpu.debugWriteRegister("cpsr", row.status);
                for (unsigned r = 0; r < 9; ++r)
                    cpu.debugWriteRegister("r" + std::to_string(r), 0xA0000000 | (r << 16) | r);
                cpu.debugWriteRegister("r0", row.r0); cpu.debugWriteRegister("r1", row.base);
                mem.write<uint32_t>(id, code, row.opcode); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "CP14 captured instruction did not step");
                uint32_t expectedPc = row.kind ? row.kind : code + 4;
                if (cpu.debugPc() != expectedPc || cpu.debugReadRegister("r0") != row.out0 ||
                    cpu.debugReadRegister("r1") != row.outBase)
                    throw std::runtime_error("CP14 hardware replay: model " + std::to_string(model) +
                        " CPU " + std::to_string(i) + " policy " + std::to_string(policy) +
                        " opcode " + std::to_string(row.opcode) + " expected PC " + std::to_string(expectedPc) +
                        " actual " + std::to_string(cpu.debugPc()));
                if (row.kind) {
                    check(cpu.debugReadRegister("spsr") == row.status &&
                          cpu.debugReadRegister("lr") == code + (row.kind == 4 ? 4 : 8),
                          "CP14 captured exception context mismatch");
                } else check(cpu.cpsr == row.status, "CP14 capture changed CPSR");
                for (unsigned r = 2; r < 9; ++r)
                    check(cpu.debugReadRegister("r" + std::to_string(r)) == (0xA0000000U | (r << 16) | r),
                          "CP14 capture changed an unrelated register");
                if (id != ARM9) check(cp.readReg(id, 5, 0, 0) == row.dfsr && cp.readReg(id, 5, 0, 1) == 0 &&
                                       cp.readReg(id, 6, 0, 0) == row.far, "CP14 captured fault registers mismatch");
                for (unsigned n = 0; n < 32; ++n) {
                    uint32_t expected = row.storedOffset != 127 && int(n*4)-0x40 == row.storedOffset ? 0 :
                        0xA5C30000 | (n << 8) | (n ^ 0x5A);
                    check(mem.read<uint32_t>(id, physical + n*4) == expected,
                          "CP14 capture transferred wrong words or changed memory on Undefined");
                }
                bool edgeStore = id != ARM9 && row.base == 0x50003FFC && !row.kind && !(row.opcode & BIT(20));
                check(mem.read<uint32_t>(id, edge) == (edgeStore ? 0U : 0x13579BDF) &&
                      mem.read<uint32_t>(id, edge + 4) == 0x2468ACE0,
                      "CP14 transfer crossed the page boundary or changed memory on abort");
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    printf("CP14-HARDWARE-CAPTURES-PASS %u cases\n", cases);
    session.systemType = savedSystem; session.trapUnhandled = savedPolicy; session.start(true);
}

static void testCp14PermissionsAndLines(ScriptSession& session) {
    int savedSystem = session.systemType;
    unsigned savedPolicy = session.trapUnhandled, cases = 0;
    constexpr uint32_t code = 0x20030000, data = 0x20060000;
    for (int model : {1,2}) for (unsigned policy : {0U,3U}) for (bool firstLoad : {false,true}) {
        session.systemType = model; session.trapUnhandled = policy; session.start(true);
        auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory; auto &irq = core.interrupts;
        uint32_t expectedLines = model == 1 ? 0xA : 0xAA;
        for (auto &cpu : core.arms) cpu.halt(0xFF);
        for (int i = 0; i < (model == 1 ? 2 : 4); ++i) {
            CpuId id = CpuId(i); auto &cpu = core.arms[id];
            if (i >= 2) irq.writeCfg11MpBootcnt(i, 1);
            cpu.unhalt(0xFF); cp.writeReg(id, 1, 0, 0, BIT(1) | BIT(22));
            // GCC rejects local variables as default arguments, so repeat the value of data.
            auto step = [&](uint32_t word, bool user, uint32_t value = 0, uint32_t base = 0x20060000) {
                cpu.debugWriteRegister("cpsr", user ? 0xD0 : 0xDF);
                cpu.debugWriteRegister("r0", value); cpu.debugWriteRegister("r1", base);
                cpu.debugWriteRegister("r2", 0xDEADBEEF);
                mem.write<uint32_t>(id, code, word); cpu.debugWriteRegister("pc", code);
                check(session.advance(id) == "step", "CP14 state instruction did not step");
                ++cases;
                return cpu.debugPc();
            };
            auto write = [&](uint32_t word, uint32_t value) {
                check(step(word, false, value) == code + 4, "Privileged CP14 state write faulted");
            };
            auto read = [&](uint32_t word) {
                check(step(word, false) == code + 4, "Privileged CP14 state read faulted");
                return cpu.debugReadRegister("r2");
            };
            unsigned type = 33 + 2*i; uint32_t bit = BIT(type - 32);
            check(irq.readMpLine(1) == expectedLines && mem.read<uint32_t>(id, 0x17E01D04) == expectedLines,
                  "COMMTX is not per-core or physical line readback is incorrect");
            irq.writeMpTarget(type, BIT(i)); irq.writeMpIeSet(1, UINT32_MAX, bit);
            irq.writeMpIge(UINT32_MAX, 1); irq.writeMpIle(id, UINT32_MAX, 1);
            check(irq.readMpAck(id) == type, "Empty wDTR did not assert its configured level IRQ");
            irq.writeMpEoi(id, UINT32_MAX, type);
            check(irq.readMpPending(id) == type, "Empty-wDTR level did not repend after EOI");
            write(0xEE000E11, UINT32_MAX);
            check(read(0xEE102E11) == 0x903E && irq.readMpLine(1) == expectedLines,
                  "DSCR writable mask incorrectly changed wDTRfull or COMMTX");
            // DDI0360F Tables 12-6/8/9/11/12: Monitor-mode register state,
            // including the breakpoint/watchpoint reset used by test FIRM.
            for (unsigned op : {0U,4U,5U,6U,7U}) {
                unsigned registers = op == 0 ? 1 : op < 6 ? 6 : 2;
                for (unsigned n = 0; n < registers; ++n) {
                    unsigned cm = op ? n : 7;
                    uint32_t wr = 0xEE000E10 | (op << 5) | cm;
                    uint32_t rd = wr | BIT(20) | (2 << 12);
                    uint32_t mask = !op ? 0xDF : op == 4 ? (n < 4 ? ~3U : ~0U) :
                        op == 5 ? (n < 4 ? 0x001F01E7U : 0x003F01E7U) : op == 6 ? ~3U : 0x001F01FF;
                    write(wr, UINT32_MAX);
                    check(read(rd) == mask, "Monitor debug register writable mask incorrect");
                    write(wr, 0); check(read(rd) == 0, "Monitor debug register reset failed");
                    check(step(wr, true, UINT32_MAX) == 4 && read(rd) == 0,
                          "User changed a Monitor debug register");
                    check(step(rd, true) == 4, "User read a Monitor debug register");
                }
            }
            for (uint32_t word : {0xEE000E16U,0xEE102E16U})
                check(step(word, false) == 4, "MPCore exposed a CP14 WFAR instruction absent from Table 12-13");
            write(0xEE000E11, BIT(12));
            for (uint32_t word : {0xEE102E10U,0xEE102E11U,0xEE102E15U,0xEE000E15U,
                                  0xED915E00U,0xED815E00U,0xEDD15E00U,0xEDC15E00U}) {
                cp.writeReg(id, 5, 0, 0, 0x8D); cp.writeReg(id, 6, 0, 0, 0xCAFEBABE);
                check(step(word, true, 0x12345678, 0xF0000000) == 4 &&
                      cpu.debugReadRegister("spsr") == 0xD0 && cpu.debugReadRegister("lr") == code + 4 &&
                      cp.readReg(id, 5, 0, 0) == 0x8D && cp.readReg(id, 6, 0, 0) == 0xCAFEBABE &&
                      irq.readMpLine(1) == expectedLines, "User DCC gate touched memory/channel before Undefined");
            }
            check(step(0x0E000E15, true, 0x87654321) == code + 4 && irq.readMpLine(1) == expectedLines,
                  "Failed MCR condition changed full state");
            check(step(0x0D915E00, true, 0, 0xF0000000) == code + 4,
                  "Failed LDC condition checked permissions or memory");
            write(0xEE000E11, 0);
            check(step(0xEDB15E02, false, 0, data + 1) == 0x10 &&
                  cpu.debugReadRegister("r1") == data + 1 && cp.readReg(id, 6, 0, 0) == data + 9 &&
                  !(read(0xEE102E11) & BIT(29)) && irq.readMpLine(1) == expectedLines,
                  "Faulting LDC wrote back, filled wDTR or changed COMMTX");
            mem.write<uint32_t>(id, data, 0x789ABCDE);
            check(step(firstLoad ? 0xEDD15E00 : 0xEE000E15, true, 0x12345678) == code + 4,
                  "First User DCC write/long load failed");
            expectedLines &= ~bit;
            check((read(0xEE102E11) & BIT(29)) && irq.readMpLine(1) == expectedLines &&
                  irq.readMpPending(id) == 0x3FF, "wDTR fill did not lower its level and pending IRQ");
            check(step(0xEE102E15, true) == code + 4 && cpu.debugReadRegister("r2") == 0,
                  "rDTR incorrectly echoes wDTR");
            write(0xEE000E11, 0); write(0xEE000E15, 0xABCDEF01);
            check((read(0xEE102E11) & BIT(29)) && irq.readMpLine(1) == expectedLines,
                  "DSCR write or second wDTR write consumed the full channel");
            check(step(0xEE000E11, true, UINT32_MAX) == 4, "User DSCR write was accepted");
            cpu.init(code, 0xDF);
            check((read(0xEE102E11) & BIT(29)) && irq.readMpLine(1) == expectedLines,
                  "Pipeline/entry-point initialization reset the debug channel");
            check(step(0xEE10FE11, false) == code + 4 && (cpu.cpsr & 0xF0000000) == BIT(29),
                  "MRC DSCR to PC did not copy channel status to flags");
            for (unsigned cd : {0U,1U}) {
                write(0xEEE10E10, cd);
                check(read(0xEEF12E10) == cd && read(0xEEF02E10) == 0x74100064,
                      "Jazelle OS control/ID privileged readback incorrect");
                check(step(0xEEF02E10, true) == (cd ? 4 : code + 4), "Jazelle CD did not gate User ID reads");
                check(step(0xEEE20E10, true, 0) == (cd ? 4 : code + 4), "Jazelle CD did not gate configuration writes");
                check(step(0xEEE10E10, true, 0) == 4, "User Jazelle OS Control write was accepted");
            }
            write(0xEEE10E10, 0);
            check(step(0xEEE00E10, true, UINT32_MAX) == code + 4 && read(0xEEF02E10) == 0x74100064,
                  "User JIDR silicon write-ignore deviation was lost");
            for (uint32_t value : {0U,0x0038CB8BU}) {
                check(step(0xEEE30E10, true, value) == code + 4 && read(0xEEF32E10) == value,
                      "User c3 write was not readable from privileged mode");
            }
            write(0xEEE10E10, 1);
            check(step(0xEEE30E10, true, 0) == 4 && read(0xEEF32E10) == 0x0038CB8B,
                  "Jazelle CD rejected configuration write after changing its target");
            write(0xEEE10E10, 0); write(0xEEE20E10, 1);
            check(step(0xE12FFF21, false, 0, code + 0x100) == (policy ? 4 : code + 4),
                  "Enabled Jazelle silently executed the BX fallback");
            write(0xEEE20E10, 0);
            check(step(0xE12FFF21, false, 0, code + 0x100) == code + 0x100,
                  "Disabled Jazelle did not execute BX fallback");
            cpu.halt(0xFF);
        }
    }
    session.systemType = savedSystem; session.trapUnhandled = savedPolicy; session.start(true);
    check(session.core->interrupts.readMpLine(1) == (session.core->n3dsMode ? 0xAAU : 0xAU),
          "System reset did not empty the per-core wDTRs");
    printf("CP14-PERMISSIONS-LINES-PASS %u instructions\n", cases);
}

static void testCp14ReadDecode(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled, cases = 0;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000;
    bool readable[2][16384] = {};
    for (unsigned index : cp14ReadableSystem) readable[0][index] = true;
    for (unsigned index : cp14ReadableUser) readable[1][index] = true;
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            uint32_t faults[4] = {};
            if (id != ARM9) {
                cpu.debugWriteRegister("cpsr", 0xDF);
                core.vfp11s[id].writeSingleS(7, 0xD000058D, 8, 0, 0);
                for (unsigned n = 0; n < 4; ++n) {
                    core.cp15.writeReg(id, n < 2 ? 5 : 6, 0, n & 1, 0x12345000 + n);
                    faults[n] = core.cp15.readReg(id, n < 2 ? 5 : 6, 0, n & 1);
                }
            }
            for (bool user : {false,true}) for (unsigned index = 0; index < 16384; ++index)
            for (bool execute : {false,true}) {
                unsigned op = index >> 11, cn = (index >> 7) & 15, cm = (index >> 3) & 15, cp = index & 7;
                uint32_t opcode = (execute ? 0xEE102E10 : 0x0E102E10) | (op << 21) | (cn << 16) | cm | (cp << 5);
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F);
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("r0", 0x01234567); cpu.debugWriteRegister("r1", 0x89ABCDEF);
                cpu.debugWriteRegister("r2", 0x13572468); cpu.debugWriteRegister("r3", 0xFEDCBA98);
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                bool decoded = id != ARM9 && readable[user][index];
                bool fault = execute && !decoded;
                uint32_t expected = fault ? ((i & 1) ? 0xFFFF0004 : 4) : code + 4;
                if (session.advance(id) != "step" || cpu.debugPc() != expected)
                    throw std::runtime_error("CP14 MRC decode: CPU " + std::to_string(i) + " mask " +
                        std::to_string(selection) + " user " + std::to_string(user) + " opcode " + std::to_string(opcode));
                check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status), "CP14 MRC changed CPSR incorrectly");
                uint32_t values[] = {0x15110005,2,0,0x74100064,0,0x18000000,0x0038CB8B};
                const unsigned indices[] = {0,8,40,0x3800,0x3880,0x3900,0x3980};
                uint32_t readValue = 0;
                for (unsigned n = 0; n < 7; ++n) if (index == indices[n]) readValue = values[n];
                check(cpu.debugReadRegister("r0") == 0x01234567 && cpu.debugReadRegister("r1") == 0x89ABCDEF &&
                      cpu.debugReadRegister("r2") == (execute && decoded ? readValue : 0x13572468) && cpu.debugReadRegister("r3") == 0xFEDCBA98,
                      "CP14 MRC changed operands or a skipped destination");
                if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                 "CP14 MRC saved wrong exception context");
                if (id != ARM9) {
                    for (unsigned n = 0; n < 4; ++n)
                        check(core.cp15.readReg(id, n < 2 ? 5 : 6, 0, n & 1) == faults[n], "CP14 MRC changed fault registers");
                    cpu.debugWriteRegister("cpsr", 0xDF);
                    uint32_t value; core.vfp11s[id].readSingleS(7, &value, 8, 0, 0);
                    check(value == 0xD000058D, "CP14 MRC changed VFP exception state");
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    printf("CP14-READ-DECODE-PASS %u cases\n", cases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testCp14OtherDecode(ScriptSession& session) {
    int originalSystem = session.systemType;
    unsigned originalPolicy = session.trapUnhandled, cases = 0;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000;
    struct Decode {
        uint32_t opcode; unsigned diagnostic, implemented;
        Decode(uint32_t opcode, unsigned diagnostic, unsigned implemented = 0):
            opcode(opcode), diagnostic(diagnostic), implemented(implemented) {}
    };
    // Bits 0/1: ARM9 System/User, bits 2/3: ARM11 System/User. Diagnostic
    // means retained unimplemented handling, not a measured completion class.
    std::vector<Decode> encodings;
    for (unsigned shape = 0; shape < 32; ++shape) for (unsigned crd = 0; crd < 16; ++crd)
    for (unsigned rn : {4U,15U}) for (unsigned offset : {0U,255U}) {
        uint32_t op = 0xEC000E00 | (shape << 20) | (rn << 16) | (crd << 12) | offset;
        // Successful DTR accesses are replayed from the independent D108 raw
        // fixture below. Here reserved transfers must fault before bus access.
        bool dtr = crd == 5 && (shape & (16 | 8 | 2)) && (op & 0x0FE00000) != 0x0C400000;
        if (!dtr) encodings.push_back({op, 0});
        encodings.push_back({op | 0x10000000, 0});
    }
    for (unsigned op1 = 0; op1 < 16; ++op1) for (unsigned op2 = 0; op2 < 8; ++op2)
    for (unsigned cn : {0U,15U}) for (unsigned cd : {0U,15U}) for (unsigned cm : {0U,15U}) {
        uint32_t op = 0xEE000E00 | (op1 << 20) | (cn << 16) | (cd << 12) | (op2 << 5) | cm;
        encodings.push_back({op, 0}); encodings.push_back({op | 0x10000000, 0});
    }
    for (unsigned cn = 0; cn < 16; ++cn) for (unsigned cm = 0; cm < 16; ++cm)
    for (unsigned cp = 0; cp < 8; ++cp) {
        // D108 establishes the DCC writes on both CPUs, independently of reads.
        unsigned implemented = !cn && !cp ? (cm == 5 ? 12 : cm == 1 ? 4 : 0) : 0;
        encodings.push_back({0xEE002E10 | (cn << 16) | (cp << 5) | cm, 0, implemented});
    }
    // Captured silicon accepts ignored User JIDR writes; OS control remains
    // privileged and configuration writes proceed in either mode with CD=0.
    for (unsigned cn = 0; cn < 4; ++cn)
        encodings.push_back({0xEEE02E10 | (cn << 16), 0, cn == 1 ? 4U : 12U});
    for (uint32_t op : {0xEE202E10U,0xEE2F2EFFU})
        encodings.push_back({op, 12}); // Unexecuted trace writes remain diagnostic.
    for (uint32_t op : {0xEE012E10U,0xEE022E10U}) encodings.push_back({op, 0});
    // Full MRC2/MCR2 field space, independently of all conditional read/write
    // permissions above. DDI0379A explicitly makes both forms Undefined.
    for (unsigned index = 0; index < 16384; ++index) for (bool read : {false,true}) {
        unsigned op = index >> 11, cn = (index >> 7) & 15, cm = (index >> 3) & 15, cp = index & 7;
        encodings.push_back({0xFE002E10 | (read ? BIT(20) : 0) | (op << 21) |
            (cn << 16) | (cp << 5) | cm, 0});
    }
    encodings.push_back({0xFE10FE10, 0}); // MRC2 to PC cannot modify flags instead of trapping.
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection; session.start(true); auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            cpu.debugWriteRegister("cpsr", 0xDF);
            core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            uint32_t faults[4] = {};
            if (id != ARM9) {
                core.vfp11s[id].writeSingleS(7, 0xD000058D, 8, 0, 0);
                for (unsigned n = 0; n < 4; ++n) {
                    core.cp15.writeReg(id, n < 2 ? 5 : 6, 0, n & 1, 0x12345000 + n);
                    faults[n] = core.cp15.readReg(id, n < 2 ? 5 : 6, 0, n & 1);
                }
            }
            for (bool user : {false,true}) for (const auto& entry : encodings)
            for (unsigned condition = 0; condition < ((entry.opcode >> 28) == 15 ? 1U : 2U); ++condition) {
                bool execute = !condition;
                uint32_t opcode = condition ? entry.opcode & 0x0FFFFFFF : entry.opcode;
                uint32_t status = 0xA80F00C0 | (user ? 0x10 : 0x1F);
                cpu.unhalt(0xFF); cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("r0", 0x01234567); cpu.debugWriteRegister("r1", 0x89ABCDEF);
                cpu.debugWriteRegister("r2", 0x13572468); cpu.debugWriteRegister("r3", 0xFEDCBA98);
                cpu.debugWriteRegister("r4", 0xF0000000); // A reserved transfer must not cause a data abort.
                core.memory.write<uint32_t>(id, code, opcode); cpu.debugWriteRegister("pc", code);
                unsigned permission = (id == ARM9 ? 0 : 2) + user;
                bool diagnostic = entry.diagnostic & BIT(permission);
                bool selected = selection & (id == ARM9 ? TrapArm9 : TrapArm11);
                bool implemented = entry.implemented & BIT(permission);
                bool fault = execute && !implemented && (!diagnostic || selected);
                uint32_t expected = fault ? ((i & 1) ? 0xFFFF0004 : 4) : code + 4;
                if (session.advance(id) != "step" || cpu.debugPc() != expected)
                    throw std::runtime_error("CP14 other decode: CPU " + std::to_string(i) + " mask " +
                        std::to_string(selection) + " user " + std::to_string(user) + " opcode " + std::to_string(opcode));
                check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status), "CP14 other decode changed CPSR incorrectly");
                check(cpu.debugReadRegister("r0") == 0x01234567 && cpu.debugReadRegister("r1") == 0x89ABCDEF &&
                      cpu.debugReadRegister("r2") == 0x13572468 && cpu.debugReadRegister("r3") == 0xFEDCBA98 &&
                      cpu.debugReadRegister("r4") == 0xF0000000, "CP14 other decode changed ARM operands or base");
                if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                 "CP14 other decode saved wrong exception context");
                if (id != ARM9) {
                    for (unsigned n = 0; n < 4; ++n)
                        check(core.cp15.readReg(id, n < 2 ? 5 : 6, 0, n & 1) == faults[n], "CP14 other decode changed fault registers");
                    cpu.debugWriteRegister("cpsr", 0xDF);
                    uint32_t value; core.vfp11s[id].readSingleS(7, &value, 8, 0, 0);
                    check(value == 0xD000058D, "CP14 other decode changed VFP exception state");
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    printf("CP14-OTHER-DECODE-PASS %u cases\n", cases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testUnhandledTraps(ScriptSession& session) {
    unsigned originalPolicy = session.trapUnhandled;
    int system = Settings::systemType;
    Settings::systemType = 2; // Include ARM11 cores C/D, initially powered off.
    const uint32_t code = 0x20030000, handler = code + 0x100;
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection;
        session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.memory.write<uint32_t>(ARM9, handler, 0xE1B0F00E); // movs pc,lr
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i);
            auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            cpu.unhalt(0xFF);
            bool selected = selection & (id == ARM9 ? TrapArm9 : TrapArm11);
            core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            if (id != ARM9) core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
            uint32_t vector = (i & 1) ? 0xFFFF0004 : 4;
            // Generic ARM/Thumb, reserved-condition ARM, all coprocessor dispatch
            // families, VFP decoding, unconditional UDF, and failed ARM condition.
            const uint32_t opcodes[] = {
                0xE1400010, 0xB100, 0xF1400010,
                0xEE100010, 0xEE000010, 0xEC500000, 0xEC400000,
                0xED900000, 0xED800000, 0xEE000000,
                0xEE300A10, 0xEE200A10, 0xEE500B10, 0xEE400B10,
                0xEC100A00, 0xEC000A00, 0xEC100B00, 0xEC000B00,
                0xEE900A00, 0xEE900B00, 0xEEF20A10, 0xEEE20A10,
                0xE7F000F0, 0xDE00, 0x01400010,
                0xED900F00, 0xED800F00, 0xEE000F00, // CP15 LDC/STC/CDP (undefined on ARM9)
                0xFE000A00, 0xFD900A00, 0xFE100A10, // Unconditional absent coprocessor forms
                0x0E000A00, // Failed condition must not trap an absent coprocessor
                0xEE200E10, // Unexecuted CP14 trace write retains diagnostic handling.
                0xEE070F35 // Known CP15 cache-invalidation stub
            };
            for (uint32_t opcode : opcodes) {
                bool thumb = opcode <= 0xFFFF;
                bool failedCondition = !thumb && (opcode >> 28) == 0;
                bool diagnostic = opcode == 0xEE200E10 && id != ARM9;
                bool trap = !failedCondition && opcode != 0xEE070F35 && (!diagnostic || selected);
                uint32_t status = 0xA00000D3 | (thumb ? 0x20 : 0);
                uint32_t next = code + (thumb ? 2 : 4);
                core.memory.write<uint32_t>(id, code, opcode);
                if (thumb) core.memory.write<uint16_t>(id, next, 0x202A);
                else core.memory.write<uint32_t>(id, next, 0xE3A0002A);
                cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("sp", code + 0x800);
                cpu.debugWriteRegister("lr", code + 0x900);
                cpu.debugWriteRegister("r0", 0x1234);
                cpu.debugWriteRegister("pc", code);
                std::string reason = session.advance(id);
                if (reason != "step") throw std::runtime_error("Unhandled instruction did not execute: CPU " +
                    std::to_string(i) + " opcode " + std::to_string(opcode) + " reason " + reason);
                if (cpu.debugPc() != (trap ? vector : next))
                    throw std::runtime_error("Wrong unhandled trap selection: CPU " + std::to_string(i) +
                        " mask " + std::to_string(selection) + " opcode " + std::to_string(opcode));
                check(cpu.debugReadRegister("r0") == 0x1234, "Unhandled instruction changed its destination");
                if (trap) {
                    check(cpu.cpsr == ((status & ~0x3FU) | 0x9B), "Wrong unhandled exception state");
                    check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == next,
                          "Unhandled exception corrupted SPSR/LR");
                    cpu.debugWriteRegister("pc", handler);
                    check(session.advance(id) == "step" && cpu.cpsr == status && cpu.debugPc() == next,
                          "Unhandled exception return failed");
                    check(cpu.debugReadRegister("sp") == code + 0x800 && cpu.debugReadRegister("lr") == code + 0x900,
                          "Unhandled exception corrupted banked registers");
                } else check(cpu.cpsr == status, "Skipped instruction changed CPSR");
                check(session.advance(id) == "step" && cpu.debugReadRegister("r0") == 42,
                      "Instruction following unhandled opcode did not execute");
            }
            cpu.halt(0xFF);
        }
        session.resetScripts();
        check(session.trapUnhandled == selection, "Script reset cleared trap policy");
        session.stop();
        session.start();
        check(session.core->bootConfig.trapUnhandled == selection, "Stop/start cleared trap policy");
    }
    session.trapUnhandled = originalPolicy;
    Settings::systemType = system;
    session.start(true);
}
static void testCoprocessorUndefinedPolicies(ScriptSession& session) {
    unsigned originalPolicy = session.trapUnhandled;
    int originalSystem = session.systemType;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000, data = 0x20060000;
    unsigned cases = 0;
    // Same seven families and field coverage as the hardware's 448-entry
    // COPROC_CENSUS per CP number. Write forms on CP14 remain excluded.
    std::vector<uint32_t> census;
    for (unsigned op = 0; op < 8; ++op) for (unsigned cn = 0; cn < 16; ++cn)
        for (uint32_t base : {0x0E102010U,0x0E002010U})
            census.push_back(base | (op << 21) | (cn << 16));
    for (unsigned op = 0; op < 16; ++op) {
        for (uint32_t base : {0x0C532000U,0x0C432000U}) census.push_back(base | (op << 4));
        for (uint32_t base : {0x0C112004U,0x0C012004U}) census.push_back(base | (op << 21));
        for (unsigned cp = 0; cp < 8; ++cp) census.push_back(0x0E012003 | (op << 20) | (cp << 5));
    }
    check(census.size() == 448, "Wrong coprocessor census fixture size");
    for (unsigned selection = 0; selection < 4; ++selection) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            if (id != ARM9) core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
            for (unsigned pn = 0; pn < 16; ++pn) {
                if (id != ARM9 && (pn == 10 || pn == 11)) continue; // Present VFP.
                for (uint32_t bits : census) {
                    bool memory = (bits & 0x0E000000) == 0x0C000000;
                    bool mrrc = (bits & 0x0FF00000) == 0x0C500000;
                    bool cdp = (bits & 0x0F000010) == 0x0E000000;
                    if (pn == 14 && !mrrc) continue;
                    for (bool user : {false,true}) for (uint32_t condition : {0U,0xE0000000U,0xF0000000U}) {
                        if (pn == 15 && !memory && !cdp && condition != 0xF0000000U) continue;
                        uint32_t opcode = bits | (pn << 8) | condition;
                        uint32_t status = 0xA00000C0 | (user ? 0x10 : 0x1F);
                        core.memory.write<uint32_t>(id, code, opcode);
                        core.memory.write<uint32_t>(id, data, 0x76543210);
                        cpu.debugWriteRegister("cpsr", status);
                        cpu.debugWriteRegister("r0", 0x12345678); cpu.debugWriteRegister("r1", data);
                        cpu.debugWriteRegister("r2", 0x89ABCDEF); cpu.debugWriteRegister("r3", 0xFEDCBA98);
                        cpu.debugWriteRegister("pc", code);
                        bool fault = condition != 0;
                        uint32_t expected = fault ? ((i & 1) ? 0xFFFF0004 : 4) : code + 4;
                        if (session.advance(id) != "step" || cpu.debugPc() != expected)
                            throw std::runtime_error("Coprocessor Undefined policy: CPU " + std::to_string(i) +
                                " mask " + std::to_string(selection) + " opcode " + std::to_string(opcode));
                        check(cpu.debugReadRegister("r0") == 0x12345678 && cpu.debugReadRegister("r1") == data &&
                              cpu.debugReadRegister("r2") == 0x89ABCDEF && cpu.debugReadRegister("r3") == 0xFEDCBA98,
                              "Undefined coprocessor changed ARM operands or base");
                        check(core.memory.read<uint32_t>(id, data) == 0x76543210,
                              "Undefined coprocessor changed memory");
                        check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status),
                              "Undefined coprocessor changed exception CPSR");
                        if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                         "Undefined coprocessor saved wrong exception context");
                        ++cases;
                    }
                }
            }
            cpu.halt(0xFF);
        }
    }
    printf("COPROCESSOR-UNDEFINED-POLICIES-PASS %u cases\n", cases);
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}

static void testVfpUndefinedDecodes(ScriptSession& session) {
    unsigned originalPolicy = session.trapUnhandled;
    int originalSystem = session.systemType;
    session.systemType = 2;
    constexpr uint32_t code = 0x20030000, data = 0x20060000;
    std::vector<uint32_t> opcodes;
    // Reserved single-transfer opcode1 values, distinct from the already
    // tested reserved operand fields of FMRS/FMSR/FMRDL/FMRDH.
    for (bool wide : {false,true}) for (unsigned op = 2; op < (wide ? 8U : 7U); ++op)
    for (unsigned cn : {0U,15U}) for (uint32_t base : {0x0E100010U,0x0E000010U})
        opcodes.push_back(base | ((wide ? 11 : 10) << 8) | (op << 21) | (cn << 16));
    for (unsigned sys : {2U,3U,4U,5U,11U,12U,13U,14U,15U})
        for (uint32_t base : {0x0EF00A10U,0x0EE00A10U}) opcodes.push_back(base | (sys << 16));
    for (unsigned sys : {6U,7U}) opcodes.push_back(0x0EE00A10 | (sys << 16)); // Read-only MVFR.
    for (bool wide : {false,true}) for (bool write : {false,true})
    for (unsigned puw : {0U,1U,7U}) for (unsigned n = 0; n < 2; ++n)
        opcodes.push_back(0x0C010004 | (write ? 0 : BIT(20)) | ((wide ? 11 : 10) << 8) |
            ((puw & 4) << 22) | ((puw & 2) << 22) | ((puw & 1) << 21) | (n << 22));
    // DDI0100I VFPv2 reserved arithmetic and extension slots. Operand bits
    // are sampled separately; reserved slots must not become IXE exceptions.
    for (bool wide : {false,true}) {
        uint32_t base = wide ? 0x0E000B00 : 0x0E000A00;
        for (unsigned operation = 9; operation < 15; ++operation)
        for (unsigned cn : {0U,15U})
            opcodes.push_back(base | ((operation & 8) << 20) | (((operation >> 1) & 3) << 20) |
                ((operation & 1) << 6) | (cn << 16));
        for (unsigned extension : {4U,5U,6U,7U,12U,13U,14U,18U,19U,20U,21U,22U,23U,28U,29U,30U,31U})
            opcodes.push_back(base | 0x00B00040 | ((extension >> 1) << 16) | ((extension & 1) << 7));
    }
    unsigned cases = 0;
    for (unsigned selection : {0U,3U}) {
        session.trapUnhandled = selection; session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (int i = ARM11A; i < ARM9; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id]; auto& vfp = core.vfp11s[id];
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
            cpu.unhalt(0xFF); core.cp15.writeReg(id, 1, 0, 0, (i & 1) ? BIT(13) : 0);
            core.cp15.writeReg(id, 1, 0, 2, 0x00F00000);
            for (bool user : {false,true}) for (bool enabled : {false,true})
            for (bool pending : {false,true}) for (bool ixe : {false,true})
            for (uint32_t condition : {0U,0xE0000000U,0xF0000000U}) for (uint32_t bits : opcodes) {
                cpu.debugWriteRegister("cpsr", 0xDF);
                vfp.writeSingleS(7, BIT(30), 8, 0, 0);
                for (unsigned n = 0; n < 16; ++n) vfp.writeDoubleD(1, 0x11110000 + 2*n, 0x11110001 + 2*n, n);
                uint32_t fpscr = 0xA337009F | (ixe ? BIT(12) : 0);
                uint32_t fpexc = 0x1000058D | (enabled ? BIT(30) : 0) | (pending ? BIT(31) : 0);
                vfp.writeSingleS(7, fpscr, 1, 0, 0);
                vfp.writeSingleS(7, 0xEE123A45, 9, 0, 0); vfp.writeSingleS(7, 0x2E654B32, 10, 0, 0);
                vfp.writeSingleS(7, fpexc, 8, 0, 0);
                core.memory.write<uint32_t>(id, data, 0x76543210);
                core.memory.write<uint32_t>(id, code, bits | condition);
                uint32_t status = 0xA00000C0 | (user ? 0x10 : 0x1F);
                cpu.debugWriteRegister("cpsr", status);
                cpu.debugWriteRegister("r0", 0x12345678); cpu.debugWriteRegister("r1", data);
                cpu.debugWriteRegister("pc", code);
                bool fault = condition != 0;
                uint32_t expected = fault ? ((i & 1) ? 0xFFFF0004 : 4) : code + 4;
                if (session.advance(id) != "step" || cpu.debugPc() != expected)
                    throw std::runtime_error("Reserved VFP decode: CPU " + std::to_string(i) + " mask " +
                        std::to_string(selection) + " opcode " + std::to_string(bits | condition));
                check(cpu.debugReadRegister("r0") == 0x12345678 && cpu.debugReadRegister("r1") == data &&
                      core.memory.read<uint32_t>(id, data) == 0x76543210, "Reserved VFP changed ARM/memory operands");
                check(cpu.cpsr == (fault ? (status & ~0x3FU) | 0x9B : status), "Reserved VFP changed exception CPSR");
                if (fault) check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 4,
                                 "Reserved VFP saved wrong exception context");
                cpu.debugWriteRegister("cpsr", 0xDF);
                uint32_t value;
                for (unsigned sys : {8U,9U,10U}) {
                    vfp.readSingleS(7, &value, sys, 0, 0);
                    check(value == (sys == 8 ? fpexc : sys == 9 ? 0xEE123A45 : 0x2E654B32),
                          "Reserved VFP instruction changed FPEXC/FPINST context");
                }
                vfp.writeSingleS(7, BIT(30), 8, 0, 0);
                vfp.readSingleS(7, &value, 1, 0, 0);
                check(value == fpscr, "Reserved VFP instruction changed FPSCR");
                for (unsigned n = 0; n < 16; ++n) {
                    uint32_t low, high; vfp.readDoubleD(1, &low, &high, n);
                    check(low == 0x11110000 + 2*n && high == 0x11110001 + 2*n,
                          "Reserved VFP instruction changed payload");
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    printf("VFP-UNDEFINED-DECODES-PASS %u cases, %zu encodings\n", cases, opcodes.size());
    session.systemType = originalSystem; session.trapUnhandled = originalPolicy; session.start(true);
}
static void testArm9Coprocessors(ScriptSession& session) {
    unsigned originalPolicy = session.trapUnhandled;
    session.trapUnhandled = 0;
    session.start(true);
    auto& core = *session.core;
    auto& cpu = core.arms[ARM9];
    for (int i = 0; i < ARM9; ++i) core.arms[i].halt(0xFF);
    core.cp15.writeReg(ARM9, 1, 0, 0, 0);
    const uint32_t code = 0x20030000;
    for (unsigned pn = 0; pn < 14; ++pn)
    for (uint32_t base : {0xEE100010U, 0xEE000010U, 0xEC500000U, 0xEC400000U,
                          0xED900000U, 0xED800000U, 0xEE000000U})
    for (uint32_t condition : {0U, 0xE0000000U, 0xF0000000U}) {
        uint32_t opcode = (base & 0x0FFFFFFF) | condition | (pn << 8);
        core.memory.write<uint32_t>(ARM9, code, opcode);
        cpu.debugWriteRegister("cpsr", 0xD3); // Z=0
        cpu.debugWriteRegister("r0", 0x13572468);
        cpu.debugWriteRegister("pc", code);
        check(session.advance(ARM9) == "step" && cpu.debugPc() == (condition ? 4 : code + 4),
              "Absent ARM9 coprocessor incorrectly dispatched");
        check(cpu.debugReadRegister("r0") == 0x13572468, "Absent coprocessor changed destination");
        if (condition) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == 0xD3,
                             "Absent coprocessor saved wrong undefined state");
    }
    // Hardware CP14 MRC census and CP15 MCRR: always undefined, independent
    // of the diagnostic policy. Sample all operand fields independently.
    for (uint32_t base : {0xEE100E10U, 0xEC400F00U})
    for (unsigned field = 0; field < 4; ++field) for (unsigned value = 0; value < 16; ++value)
    for (bool user : {false,true}) for (bool execute : {false,true}) {
        unsigned shift = field == 0 ? 21 : field == 1 ? 16 : field == 2 ? 5 : 0;
        unsigned mask = field == 0 || field == 2 ? 7 : 15;
        uint32_t opcode = base | ((value & mask) << shift);
        // MCRR opcode occupies bits 7:4; keep the primary opcode unchanged.
        if (base == 0xEC400F00U) opcode = base | ((value & 15) << (field == 0 ? 4 : field == 1 ? 16 : field == 2 ? 12 : 0));
        if (!execute) opcode &= 0x0FFFFFFF;
        core.memory.write<uint32_t>(ARM9, code, opcode);
        uint32_t status = user ? 0xD0 : 0xDF;
        cpu.debugWriteRegister("cpsr", status);
        for (unsigned r = 0; r < 15; ++r) cpu.debugWriteRegister("r" + std::to_string(r), 0x12345678);
        cpu.debugWriteRegister("pc", code);
        check(session.advance(ARM9) == "step" && cpu.debugPc() == (execute ? 4U : code + 4),
              "ARM9 CP14 read/CP15 MCRR incorrectly skipped");
        check(cpu.debugReadRegister("r0") == 0x12345678 && core.cp15.readReg(ARM9, 1, 0, 0) == 0x78,
              "Undefined ARM9 coprocessor access changed state");
        if (execute) check(cpu.debugReadRegister("lr") == code + 4 && cpu.debugReadRegister("spsr") == status,
                           "ARM9 coprocessor fault saved wrong state");
    }
    for (bool write : {false, true}) for (bool execute : {false, true}) {
        uint32_t opcode = (write ? 0xEE010F10 : 0xEE110F10); // SCTLR MCR/MRC
        if (!execute) opcode &= 0x0FFFFFFF;
        core.memory.write<uint32_t>(ARM9, code, opcode);
        cpu.debugWriteRegister("cpsr", 0xD0);
        cpu.debugWriteRegister("r0", 0xFFFFFFFF);
        cpu.debugWriteRegister("pc", code);
        check(session.advance(ARM9) == "step" && cpu.debugPc() == (execute ? 4 : code + 4),
              "User ARM9 CP15 access did not honor privilege/condition");
        check(core.cp15.readReg(ARM9, 1, 0, 0) == 0x78 && cpu.debugReadRegister("r0") == 0xFFFFFFFF,
              "User CP15 access changed control register or destination");
    }
    session.trapUnhandled = originalPolicy;
    session.start(true);
}

static void i2cSend(Core& core, uint8_t data, uint8_t control) {
    core.memory.write<uint8_t>(ARM9, 0x10144000, data);
    core.memory.write<uint8_t>(ARM9, 0x10144001, control);
    check(core.memory.read<uint8_t>(ARM9, 0x10144001) & 0x10, "I2C write was not acknowledged");
}
static void i2cWrite(Core& core, uint8_t device, uint8_t reg, uint8_t value) {
    i2cSend(core, device, 0x82);
    i2cSend(core, reg, 0x80);
    i2cSend(core, value, 0x81);
}
static void testDataCacheBootOnly(ScriptSession& session) {
    // The data cache model can be limited to the ARM11's time in its boot ROM,
    // which is for as long as boot9strap depends on it.
    int originalModel = session.dataCacheModel;
    constexpr uint32_t code = 0x20030000, data = 0x20060020, table = 0x20080000, cached = 0x30060020;
    for (int model : {0, 1}) {
        session.dataCacheModel = model; session.start(true);
        auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory;
        auto &cpu = core.arms[ARM11A];
        for (auto &other : core.arms) other.halt(0xFF);
        for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
        mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02); // Uncached code/table.
        mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C0E); // Non-Shared WB.
        cp.writeReg(ARM11A, 2, 0, 0, table); cp.writeReg(ARM11A, 3, 0, 0, 3);
        cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | BIT(22) | BIT(2) | 1);
        auto store = [&](uint32_t value) {
            cpu.unhalt(0xFF);
            mem.write<uint32_t>(ARM11A, code, 0xE5801000); mem.write<uint32_t>(ARM11A, code + 4, 0xEAFFFFFE);
            cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", cached);
            cpu.debugWriteRegister("r1", value); cpu.debugWriteRegister("pc", code);
            check(session.advance(ARM11A) == "step" && cpu.debugPc() == code + 4, "Data-cache guest step failed");
            cpu.halt(0xFF);
        };
        auto ram = [&]() { return mem.read<uint32_t>(ARM9, data); };
        mem.write<uint32_t>(ARM9, data, 11);
        // A frame that ends with the ARM11 in its boot ROM leaves the model running.
        check(cpu.debugPc() < 0x20000 || cpu.debugPc() >= 0xFFFF0000, "ARM11 did not start in its boot ROM");
        check(session.advance() == "frame", "Frame in the boot ROM did not complete");
        store(22);
        check(ram() == 11, "Data cache was not modelled in the boot ROM");
        // The model ends with the first frame after that, keeping what was cached.
        check(session.advance() == "frame", "Frame outside the boot ROM did not complete");
        check(ram() == (model ? 22U : 11U), model ? "Cached data was lost when the model ended" :
              "Data cache model ended without being limited to the boot ROM");
        store(33);
        check(ram() == (model ? 33U : 11U), model ? "Store was cached after the model ended" :
              "Store was not cached");
        check(cp.dataCacheStopped() == bool(model), "Data cache model state incorrect");
    }
    session.dataCacheModel = originalModel; session.start(true);
}
static void testArm11DataCache(ScriptSession& session) {
    session.start(true);
    auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory;
    constexpr uint32_t code = 0x20030000, data = 0x20060020, table = 0x20080000;
    constexpr uint32_t cached = 0x30060020;
    for (auto &cpu : core.arms) cpu.halt(0xFF);
    for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
    mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02); // Uncached code/table.
    mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C0E); // Non-Shared WB.
    for (CpuId id : {ARM11A, ARM11B}) {
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, 3);
        cp.writeReg(id, 1, 0, 0, BIT(23) | BIT(22) | BIT(2) | 1);
    }
    auto step = [&](CpuId id, uint32_t opcode, uint32_t address, uint32_t value = 0) {
        for (auto &cpu : core.arms) cpu.halt(0xFF);
        auto &cpu = core.arms[id]; cpu.unhalt(0xFF);
        mem.write<uint32_t>(id, code, opcode); mem.write<uint32_t>(id, code + 4, 0xEAFFFFFE);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", address);
        cpu.debugWriteRegister("r1", value); cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Data-cache guest step failed");
        return cpu.debugReadRegister("r1");
    };
    auto store = [&](CpuId id, uint32_t address, uint32_t value) { step(id, 0xE5801000, address, value); };
    auto load = [&](CpuId id, uint32_t address) { return step(id, 0xE5901000, address); };
    auto maintain = [&](unsigned cm, unsigned op, uint32_t value) {
        step(ARM11A, 0xEE070F10 | cm | (op << 5), value);
    };
    auto ram = [&]() { return mem.read<uint32_t>(ARM9, data); };
    mem.write<uint32_t>(ARM9, data, 11);
    store(ARM11A, cached, 22);
    check(ram() == 11 && load(ARM11A, cached) == 22, "WB store leaked into physical RAM");
    check(core.dmaRead<uint32_t>("ndma", 0, ARM9, data) == 11, "DMA snooped a private dirty line");
    maintain(10, 1, cached + 7);
    check(ram() == 22, "MVA clean did not publish dirty bytes");
    mem.write<uint32_t>(ARM9, data, 33);
    check(load(ARM11A, cached) == 22, "External write changed a cached copy");
    maintain(10, 4, 0); maintain(10, 5, 0);
    check(load(ARM11A, cached) == 22, "Barrier invalidated data cache");
    maintain(6, 1, cached);
    check(load(ARM11A, cached) == 33, "MVA invalidate did not refill from RAM");
    store(ARM11A, cached, 44); maintain(6, 0, 0);
    check(ram() == 33 && load(ARM11A, cached) == 33, "Invalidate wrote back dirty data");

    // The boot9strap race depends on a full dirty line replacing a later ARM9
    // write when four other lines contend for its 16 KiB/four-way cache set.
    maintain(6, 0, 0);
    store(ARM11A, cached, 0);
    mem.write<uint32_t>(ARM9, data, 0x12345678);
    for (unsigned i = 1; i <= 3; ++i) load(ARM11A, cached + i * 0x1000);
    check(ram() == 0x12345678, "Cache evicted before its four ways filled");
    load(ARM11A, cached + 4 * 0x1000);
    check(ram() == 0, "Round-robin dirty eviction did not overwrite the external store");

    // Format C lockdown selects the only allocatable way. Set/way operations
    // identify that way and physical set without translating their operand.
    maintain(6, 0, 0); cp.writeReg(ARM11A, 9, 0, 0, 0xB); // Only way 2 unlocked.
    store(ARM11A, cached, 55);
    maintain(10, 2, data & 0xFE0);
    check(ram() == 0, "Set/way clean affected another way");
    maintain(10, 2, (2U << 30) | (data & 0xFE0));
    check(ram() == 55, "Set/way clean did not publish its selected line");
    mem.write<uint32_t>(ARM9, data, 66);
    maintain(6, 2, (2U << 30) | (data & 0xFE0));
    check(load(ARM11A, cached) == 66, "Set/way invalidate retained its line");
    cp.writeReg(ARM11A, 9, 0, 0, 0);
    store(ARM11A, cached, 77); maintain(14, 0, 0);
    check(ram() == 77, "Whole-cache clean/invalidate lost dirty bytes");

    // Unaligned Normal accesses crossing a line retain byte order and clean
    // both lines.
    uint32_t crossing = cached + 31;
    store(ARM11A, crossing, 0x11223344); maintain(10, 0, 0);
    check(mem.read<uint32_t>(ARM9, data + 31) == 0x11223344, "Cache-line-spanning store was corrupted");
    check(load(ARM11A, crossing) == 0x11223344, "Cache-line-spanning load was corrupted");

    for (CpuId id : {ARM11A, ARM11B}) cp.writeReg(id, 7, 14, 0, 0);
    mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20010C0E); // Shared WB.
    for (CpuId id : {ARM11A, ARM11B}) {
        cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 1, BIT(5));
    }
    core.interrupts.writeMpScuControl(ARM11A, 1, 1);
    store(ARM11A, cached, 88);
    check(load(ARM11B, cached) == 88, "Coherent peer missed dirty data");
    store(ARM11B, cached, 99);
    check(load(ARM11A, cached) == 99, "Coherent peer store did not invalidate the old copy");
    session.start(true);
}

static void testCacheDiagnostics(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    constexpr uint32_t code = 0x20030000, data = 0x20060000, table = 0x20080000;
    constexpr uint32_t cached = 0x30060000, uncached = 0x31060000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.interrupts.writeCfg11MpBootcnt(2, 1); core.interrupts.writeCfg11MpBootcnt(3, 1);
    for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
    for (unsigned index : {0x200U, 0x300U, 0x310U})
        mem.write<uint32_t>(ARM11A, table + index * 4, 0x20000C02 | (index == 0x300 ? 12 : 0));
    for (int i = 0; i < 4; ++i) {
        CpuId id = CpuId(i);
        cp.writeReg(id, 1, 0, 0, 0); cp.writeReg(id, 2, 0, 0, table);
        cp.writeReg(id, 3, 0, 0, 3); cp.writeReg(id, 1, 0, 0, BIT(23) | 5);
    }
    cp.writeReg(ARM9, 1, 0, 0, 0);
    cp.writeReg(ARM9, 6, 0, 0, 63); // 4 GiB region, WB data.
    cp.writeReg(ARM9, 5, 0, 2, 3); cp.writeReg(ARM9, 5, 0, 3, 3);
    cp.writeReg(ARM9, 2, 0, 0, 1); cp.writeReg(ARM9, 3, 0, 0, 1);
    cp.writeReg(ARM9, 1, 0, 0, 5);
    auto step = [&](CpuId id, uint32_t opcode, uint32_t address) {
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        auto& cpu = core.arms[id]; cpu.unhalt(0xFF);
        mem.write<uint32_t>(id, code, opcode); mem.write<uint32_t>(id, code + 4, 0xEAFFFFFE);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", address);
        cpu.debugWriteRegister("r1", address); cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "Cache diagnostic guest step failed");
    };
    auto store = [&](CpuId id, uint32_t address) { step(id, 0xE5810000, address); };
    auto load = [&](CpuId id, uint32_t address) { step(id, 0xE5910000, address); };
    auto fresh = [&]() { check(session.runString("emu:setCacheDiagnostics(true)"), "Could not enable cache diagnostics"); };
    auto empty = [&]() { check(cp.takeCacheIssues().empty(), "Unexpected cache diagnostic"); };
    auto issue = [&](const char *kind, CpuId owner) {
        auto issues = cp.takeCacheIssues();
        bool found = false;
        for (const auto &e : issues) if (std::string(e.kind) == kind && e.owner == owner) found = true;
        check(found, "Expected cache hazard was not reported");
    };
    // Negative control: the default flat-memory execution emits no diagnostics.
    store(ARM11A, cached); core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    for (int owner = 0; owner < MAX_CPUS; ++owner) {
        CpuId id = CpuId(owner); uint32_t va = id == ARM9 ? data : cached;
        fresh(); store(id, va);
        core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", id);
        step(id, 0xEE070F3A, va + 3); // MCR p15,0,r0,c7,c10,1; clean same line.
        core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
        cp.writeReg(id, 7, 6, 1, va); empty(); // Clean invalidate is safe.
        load(id, va); core.dmaWrite<uint32_t>("cdma", 1, ARM11A, data, 99);
        empty(); load(id, va); issue("stale-read", id);
        cp.writeReg(id, 7, 10, 1, va); // Clean alone does not invalidate a stale copy.
        load(id, va); issue("stale-read", id);
        cp.writeReg(id, 7, 6, 1, va); load(id, va); empty();
        fresh(); store(id, va); cp.writeReg(id, 7, 6, 1, va); issue("dirty-invalidate", id);
        core.dmaRead<uint32_t>("xdma", 0, ARM11A, data); empty();
        // All-cache clean/invalidate and per-core ownership isolation.
        fresh(); store(id, va); cp.writeReg(id, 7, 14, 0, 0);
        core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    }
    fresh(); store(ARM11A, cached);
    load(ARM11A, uncached); issue("dirty-read", ARM11A);
    load(ARM9, data); issue("dirty-read", ARM11A);
    cp.writeReg(ARM9, 7, 10, 0, 0); // Cleaning another CPU never cleans this owner.
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", ARM11A);
    cp.writeReg(ARM11A, 7, 10, 1, cached);
    load(ARM9, data); issue("stale-read", ARM9); // Filled before the owner's clean.
    fresh(); load(ARM11A, cached); store(ARM11A, uncached);
    load(ARM11A, cached); issue("stale-read", ARM11A);
    // A barrier and instruction/TLB maintenance cannot replace a data clean.
    fresh(); store(ARM11A, cached);
    for (unsigned cm : {5U, 8U, 11U, 15U}) cp.writeReg(ARM11A, 7, cm, 1, cached);
    cp.writeReg(ARM11A, 7, 10, 4, 0); cp.writeReg(ARM11A, 7, 10, 5, 0);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", ARM11A);
    // Neighboring lines, line-spanning access, uncached MMIO, and inspection.
    fresh(); store(ARM11A, cached); cp.writeReg(ARM11A, 7, 10, 1, cached + 32);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", ARM11A);
    fresh(); store(ARM11A, cached + 32);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data + 30); issue("dirty-read", ARM11A);
    fresh(); cp.write<uint32_t>(ARM11A, cached, 1); // Lua/inspection path, outside guest execution.
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    load(ARM11A, uncached); core.dmaWrite<uint32_t>("ndma", 0, ARM9, data, 1); load(ARM11A, uncached); empty();
    fresh(); store(ARM11A, cached); core.dmaRead<uint32_t>("ndma", 0, ARM9, data);
    check(session.runString("local e=emu:getCacheIssues(); assert(#e==1 and e[1].kind=='dirty-read' and e[1].owner=='ARM11A' and e[1].engine=='ndma' and e[1].cpu=='ARM9' and e[1].address==0x20060000 and e[1].lineAddress==0x20060000 and e[1].width==4); assert(#emu:getCacheIssues()==0)"),
          "Lua cache diagnostic event fields or draining incorrect");
    check(session.runString("assert(not pcall(function() emu:setCacheDiagnostics(1) end))"), "Cache diagnostics accepted a nonboolean");
    // Real NDMA traffic passes through the same diagnostics as CPU peers.
    fresh(); store(ARM11A, cached); load(ARM11A, cached + 0x1000);
    core.ndma.writeSad(0, UINT32_MAX, data);
    core.ndma.writeDad(0, UINT32_MAX, data + 0x1000);
    core.ndma.writeWcnt(0, UINT32_MAX, 1);
    core.ndma.writeCnt(0, UINT32_MAX, BIT(31) | BIT(28)); core.ndma.update();
    issue("dirty-read", ARM11A);
    load(ARM11A, cached + 0x1000); issue("stale-read", ARM11A);
    // Line identity must follow guest alignment, regardless of host array layout.
    fresh(); store(ARM11A, cached);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data + 28); issue("dirty-read", ARM11A);
    fresh(); store(ARM11A, cached + 28);
    cp.writeReg(ARM11A, 7, 10, 1, cached);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data + 28); empty();
    // Validate descriptor/cache-enable policy; WT on ARM11 is noncacheable.
    for (unsigned attributes : {0U, 4U, 8U, 12U, 0x1000U, 0x100CU, 0x4004U, 0x400CU, 0x5000U, 0x7000U}) {
        fresh(); mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C02 | attributes);
        cp.mmuInvalidate(ARM11A); store(ARM11A, cached);
        core.dmaRead<uint32_t>("ndma", 0, ARM9, data);
        bool wb = attributes == 12 || attributes == 0x100C || attributes == 0x4004 || attributes == 0x400C;
        if (wb) issue("dirty-read", ARM11A); else empty();
    }
    mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C0E); cp.mmuInvalidate(ARM11A);
    fresh(); cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | 1); store(ARM11A, cached);
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | 5);
    fresh(); cp.writeReg(ARM9, 3, 0, 0, 0); store(ARM9, data); // ARM9 WT is never dirty.
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    cp.writeReg(ARM9, 3, 0, 0, 1);
    // A failed condition must not create a false clean event.
    fresh(); store(ARM11A, cached);
    step(ARM11A, 0x0E070F3A, cached); // EQ fails with Z=0.
    core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", ARM11A);
    // CPU events must identify the instruction, not the advanced pipeline PC.
    load(ARM11A, uncached);
    check(session.runString("local e=emu:getCacheIssues(); assert(#e==1 and e[1].pc==0x20030000 and e[1].cpu=='ARM11A' and e[1].engine=='cpu')"),
          "Cache diagnostic CPU PC was not the faulting access instruction");
    // Bounded reporting fails explicitly, instead of silently dropping hazards.
    for (unsigned i = 0; i <= 65536; ++i) core.dmaRead<uint32_t>("ndma", 0, ARM9, data);
    bool overflow = false;
    try { cp.takeCacheIssues(); } catch (const std::runtime_error&) { overflow = true; }
    check(overflow, "Cache diagnostic overflow was silently truncated");
    fresh(); empty();
    check(session.runString("emu:setCacheDiagnostics(false)"), "Could not disable diagnostics");
    store(ARM11A, cached); core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
    session.systemType = originalSystem; session.start(true);
}

static void testSharedCacheDiagnostics(ScriptSession& session) {
    // DDI0360F 5.7.1, 7.1 and 9.1.2/9.1.3. Corrected D94 hardware
    // captures 261016-000022/-004907 distinguish ARM11 coherency from ARM9.
    int originalSystem = session.systemType;
    unsigned policyCases = 0, peerCases = 0, busCases = 0;
    for (int system : {0, 2}) {
        session.systemType = system; session.start(true);
        auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
        auto& scu = core.interrupts;
        unsigned count = system == 2 ? 4 : 2;
        constexpr uint32_t ctrl = 0x17E00000, code = 0x20030000, table = 0x20080000;
        constexpr uint32_t data = 0x20160000, va = 0x30060000, faultVa = 0x40000004;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        if (count == 4) { scu.writeCfg11MpBootcnt(2, 1); scu.writeCfg11MpBootcnt(3, 1); }
        check(mem.read<uint32_t>(ARM11A, ctrl) == 0x1FFE, "SCU control reset incorrect");
        check(mem.read<uint32_t>(ARM11A, ctrl + 4) == (system == 2 ? 0x5003U : 1U),
              "SCU reset config did not reflect AMP mode");
        for (unsigned i = 0; i < 4; ++i) cp.writeReg(CpuId(i), 1, 0, 1, 0x2F);
        check(mem.read<uint32_t>(ARM11A, ctrl + 4) == (system == 2 ? 0x50F3U : 0x31U),
              "SCU config included absent cores or missed SMP cores");
        for (unsigned i = 0; i < count; ++i) {
            cp.writeReg(CpuId(i), 1, 0, 1, 0xF);
            uint32_t expected = (system == 2 ? 0x50F3U : 0x31U) & ~BIT(i + 4);
            check(mem.read<uint32_t>(ARM11B, ctrl + 4) == expected, "SCU config SMP bit did not follow ACTLR");
            cp.writeReg(CpuId(i), 1, 0, 1, 0x2F);
        }
        mem.write<uint32_t>(ARM11A, ctrl + 4, UINT32_MAX);
        check(mem.read<uint32_t>(ARM11A, ctrl + 4) == (system == 2 ? 0x50F3U : 0x31U), "SCU config was writable");
        mem.write<uint8_t>(ARM11B, ctrl, 0xFF);
        check(mem.read<uint32_t>(ARM11A, ctrl) == 0x1FFF, "SCU low byte write damaged other lanes");
        mem.write<uint8_t>(ARM11A, ctrl + 1, 0xFF);
        check(mem.read<uint32_t>(ARM11B, ctrl) == 0x3FFF && mem.read<uint8_t>(ARM11B, ctrl + 1) == 0x3F,
              "SCU reserved bits/byte readback incorrect");
        mem.write<uint16_t>(ARM11A, ctrl + 2, 0xFFFF);
        check(mem.read<uint32_t>(ARM11B, ctrl) == 0x3FFF, "SCU upper reserved lanes were writable");
        mem.write<uint32_t>(ARM11A, ctrl, 0x1FFD); // Remove CPU0 write permission.
        mem.write<uint32_t>(ARM11A, ctrl, 0x1FFE);
        check(mem.read<uint32_t>(ARM11A, ctrl) == 0x1FFD, "SCU denied writer changed control");
        mem.write<uint32_t>(ARM11B, ctrl, 0x1FFF);
        mem.write<uint32_t>(ARM11A, ctrl, 1); // No all-zero permission lockout.
        check(mem.read<uint32_t>(ARM11A, ctrl) == 0x1F, "SCU all-zero permissions lost every writer");
        mem.write<uint32_t>(ARM11A, ctrl, 0x1FFF);
        mem.write<uint32_t>(ARM11B, ctrl + 12, 0xFFFF);
        check(mem.read<uint32_t>(ARM11A, ctrl + 12) == 0, "SCU tag invalidate did not read zero");

        for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
        // Code and tables occupy a different physical section from data: no
        // mixed Shared/Non-Shared aliases of the tested buffer are accessed.
        mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02);
        for (unsigned i = 0; i < count; ++i) {
            cp.writeReg(CpuId(i), 2, 0, 0, table); cp.writeReg(CpuId(i), 3, 0, 0, 3);
        }
        auto configure = [&](uint32_t attributes, bool shared, bool smp, bool enabled, bool cache = true) {
            mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20100C02 | attributes | (shared ? BIT(16) : 0));
            mem.write<uint32_t>(ARM11A, table + 0x400 * 4, 0xC02 | attributes | (shared ? BIT(16) : 0));
            mem.write<uint32_t>(ARM11A, ctrl, enabled ? 0x1FFF : 0x1FFE);
            for (unsigned i = 0; i < count; ++i) {
                CpuId id = CpuId(i);
                cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 1, smp ? 0x2F : 0xF);
                cp.writeReg(id, 1, 0, 0, BIT(23) | 1 | (cache ? BIT(2) : 0));
            }
            check(session.runString("emu:setCacheDiagnostics(true)"), "Could not reset shared cache diagnostics");
        };
        auto step = [&](CpuId id, uint32_t opcode, uint32_t address, bool retire = true) {
            for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
            auto& cpu = core.arms[id]; cpu.unhalt(0xFF);
            mem.write<uint32_t>(id, code, opcode); mem.write<uint32_t>(id, code + 4, 0xEE070F9A); // DSB
            mem.write<uint32_t>(id, code + 8, 0xEAFFFFFE);
            cpu.debugWriteRegister("r0", 0x12345678); cpu.debugWriteRegister("r1", address);
            cpu.init(code, 0xD3);
            check(session.advance(id) == "step" && cpu.debugPc() == (retire ? code + 4 : 0x10),
                  "Shared cache guest step failed");
        };
        auto store = [&](CpuId id) { step(id, 0xE5810000, va); };
        auto load = [&](CpuId id) { step(id, 0xE5910000, va); };
        auto empty = [&]() { check(cp.takeCacheIssues().empty(), "Unexpected shared cache diagnostic"); };
        auto issue = [&](const char* kind, CpuId owner) {
            auto issues = cp.takeCacheIssues();
            check(issues.size() == 1 && std::string(issues[0].kind) == kind && issues[0].owner == owner,
                  "Shared cache hazard kind/owner/count incorrect");
        };
        struct Policy { uint32_t attributes; bool nonshared, shared; };
        // Literal Table 5-3/5-4 expectations. For TEX>=4, C/B select
        // inner policy; TEX[1:0] select outer. Both inner WB encodings allocate.
        const Policy policies[] = {{0,false,false},{4,false,false},{8,false,false},{12,true,true},
            {0x1000,false,false},{0x100C,true,true},{0x2000,false,false},
            {0x4000,false,false},{0x4004,true,true},{0x4008,false,false},{0x400C,true,true},
            {0x5000,false,false},{0x5004,true,true},{0x5008,false,false},{0x500C,true,true},
            {0x6000,false,false},{0x6004,true,true},{0x6008,false,false},{0x600C,true,true},
            {0x7000,false,false},{0x7004,true,true},{0x7008,false,false},{0x700C,true,true}};
        for (const auto& policy : policies) for (bool shared : {false,true})
        for (bool smp : {false,true}) for (bool enabled : {false,true}) for (bool cache : {false,true}) {
            configure(policy.attributes, shared, smp, enabled, cache); store(ARM11A);
            core.dmaRead<uint32_t>("ndma", 0, ARM9, data);
            bool dirty = cache && (shared ? policy.shared && smp && enabled : policy.nonshared);
            if (dirty) issue("dirty-read", ARM11A); else empty();
            ++policyCases;
        }
        // Remap inner/outer independently: the hardware's 0x98 means inner
        // WBWA, outer WT; its inverse 0xA4 must not allocate an L1 line.
        for (bool innerWb : {false,true}) {
            configure(0x1000, true, true, true);
            cp.writeReg(ARM11A, 10, 2, 0, (2 << 8) | BIT(19));
            cp.writeReg(ARM11A, 10, 2, 1, innerWb ? (1 << 8) | (2 << 24) : (2 << 8) | (1 << 24));
            cp.writeReg(ARM11A, 1, 0, 0, BIT(28) | BIT(23) | 5);
            store(ARM11A); core.dmaRead<uint32_t>("ndma", 0, ARM9, data);
            if (innerWb) issue("dirty-read", ARM11A); else empty();
        }
        // MMU-off accesses are not cacheable even with C/SMP/SCU enabled
        // and default-region remapping requesting Normal WBWA.
        for (bool remap : {false,true}) {
            configure(0x100C, true, true, true);
            cp.writeReg(ARM11A, 10, 2, 0, 2 | BIT(19));
            cp.writeReg(ARM11A, 10, 2, 1, 0x10001);
            cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | BIT(2) | (remap ? BIT(28) : 0));
            step(ARM11A, 0xE5810000, data); core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
        }
        for (unsigned writer = 0; writer < count; ++writer) for (unsigned reader = 0; reader < count; ++reader) {
            if (writer == reader) continue;
            CpuId a = CpuId(writer), b = CpuId(reader);
            configure(0x100C, true, true, true);
            load(b); store(a); load(b); empty(); // Peer write invalidates an old coherent copy.
            store(b); load(a); empty(); // Dirty ownership can move in either direction.
            core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", b);
            cp.writeReg(a, 7, 10, 1, va); // An old owner cannot clean the new writer's obligation.
            core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", b);
            cp.writeReg(b, 7, 10, 1, va); core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();
            core.dmaWrite<uint32_t>("ndma", 0, ARM9, data, 99); empty();
            load(a); issue("stale-read", a); load(b); issue("stale-read", b);
            cp.writeReg(a, 7, 6, 1, va); load(a); issue("stale-read", a);
            // Even a clean, externally stale peer can supply a refill by DDI.
            // Invalidate every coherent copy before accessing the DMA result.
            cp.writeReg(a, 7, 6, 1, va); cp.writeReg(b, 7, 6, 1, va);
            load(a); load(b); empty();
            // Dirty data from an externally stale owner remains suspect on
            // a peer fill. A later coherent store must preserve that warning.
            configure(0x100C, true, true, true); store(a);
            core.dmaWrite<uint32_t>("ndma", 0, ARM9, data, 99); issue("dirty-overwrite", a);
            load(b); issue("stale-read", b); store(b); issue("stale-write", b);
            load(b); issue("stale-read", b);
            // Non-Shared mappings retain the original peer hazard reports.
            configure(0x100C, false, true, true); store(a); load(b); issue("dirty-read", a);
            cp.writeReg(a, 7, 10, 1, va); load(b); issue("stale-read", b);
            // An AMP peer is noncacheable and does not snoop the SMP owner.
            configure(0x100C, true, true, true); cp.writeReg(b, 1, 0, 1, 0xF);
            store(a); load(b); issue("dirty-read", a);
            ++peerCases;
        }
        configure(0x100C, true, true, true); store(ARM11A);
        step(ARM9, 0xE5910000, data); issue("dirty-read", ARM11A);
        mem.write<uint32_t>(ARM11A, ctrl + 12, 0xFFFF);
        core.dmaRead<uint32_t>("ndma", 0, ARM9, data); issue("dirty-read", ARM11A);
        // SCU duplicate-tag invalidation must not masquerade as a CPU clean.
        cp.writeReg(ARM11A, 7, 14, 1, va); core.dmaRead<uint32_t>("ndma", 0, ARM9, data); empty();

        // Effective Shared policy also governs PLD linefills and the WnR of
        // a failed WB store (linefill read). Keep PAR's descriptor reporting.
        struct BusPolicy { uint32_t attributes, par; bool wb; };
        const BusPolicy busPolicies[] = {{12,0x1BC,true},{0x100C,0x194,true},
            {0x4004,0x190,true},{0x400C,0x1B0,true},{0x5000,0x184,false},
            {0x5004,0x194,true},{0x5008,0x1A4,false},{0x7000,0x18C,false}};
        for (const auto& policy : busPolicies) for (bool smp : {false,true})
        for (bool enabled : {false,true}) for (bool cache : {false,true}) {
            configure(policy.attributes, true, smp, enabled, cache);
            bool wb = policy.wb && smp && enabled && cache;
            mem.write<uint32_t>(ARM11A, 0x10140100, 1);
            step(ARM11A, 0xF5D1F000, faultVa);
            check(mem.read<uint32_t>(ARM11A, 0x10140100) == (wb ? 0x10001U : 1U),
                  "PLD ignored Shared/SMP/SCU cacheability");
            cp.writeReg(ARM11A, 7, 8, 0, faultVa);
            check((cp.readReg(ARM11A, 7, 4, 0) & 0x1FF) == policy.par,
                  "Effective cache policy changed PAR descriptor attributes");
            step(ARM11A, 0xE5810000, faultVa);
            check(session.advance(ARM11A) == "step" && session.advance(ARM11A) == "step" &&
                  core.arms[ARM11A].debugPc() == 0x10 &&
                  cp.readReg(ARM11A, 5, 0, 0) == (wb ? 0x1406U : 0x1C06U),
                  "Shared store external abort WnR ignored effective cacheability");
            step(ARM11A, 0xE1012093, faultVa, wb); // SWP: uncached faults are precise.
            if (wb)
                check(session.advance(ARM11A) == "step" && session.advance(ARM11A) == "step" &&
                      core.arms[ARM11A].debugPc() == 0x10, "Shared WB SWP did not deliver deferred abort");
            check(cp.readReg(ARM11A, 5, 0, 0) == (wb ? 0x1406U : 0x1808U),
                  "Shared SWP abort precision/WnR ignored effective cacheability");
            ++busCases;
        }
        configure(0x100C, true, true, true);
        cp.writeReg(ARM11A, 10, 2, 0, 2 | BIT(19));
        cp.writeReg(ARM11A, 10, 2, 1, 0x10001); // Default region: Normal Shared WBWA.
        cp.writeReg(ARM11A, 1, 0, 0, BIT(28) | BIT(23) | BIT(2)); // MMU off, C on.
        mem.write<uint32_t>(ARM11A, 0x10140100, 1);
        step(ARM11A, 0xF5D1F000, 4);
        check(mem.read<uint32_t>(ARM11A, 0x10140100) == 1, "MMU-off PLD initiated a cache fill");
        step(ARM11A, 0xE1012093, 4, false);
        check(cp.readReg(ARM11A, 5, 0, 0) == 0x1808, "MMU-off remapped SWP incorrectly used WB linefill");
        step(ARM11A, 0xE5810000, 4);
        check(session.advance(ARM11A) == "step" && session.advance(ARM11A) == "step" &&
              core.arms[ARM11A].debugPc() == 0x10 && cp.readReg(ARM11A, 5, 0, 0) == 0x1C06,
              "MMU-off remapped store reported a cache linefill read");
        ++busCases;
    }
    check(session.runString("emu:setCacheDiagnostics(false)"), "Could not disable shared cache diagnostics");
    session.systemType = originalSystem; session.start(true);
    printf("SHARED-CACHE-PASS policies %u peers %u bus %u\n", policyCases, peerCases, busCases);
}

static void testGpuCacheDiagnostics(ScriptSession& session) {
    bool savedHeadless = session.headless;
    int savedThreads = Settings::threadedGpu;
    for (int mode = 0; mode < 3; ++mode) {
        // Exercise the actual worker with a software renderer and no GUI context.
        session.headless = mode == 0; Settings::threadedGpu = mode == 2;
        session.start(true);
        auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
        constexpr uint32_t code = 0x20030000, data = 0x20060000, table = 0x20080000;
        constexpr uint32_t cached = 0x30060000, commands = data + 0x100, dest = data + 0x1000;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        auto& cpu = core.arms[ARM11A]; cpu.unhalt(0xFF);
        cp.writeReg(ARM11A, 1, 0, 0, 0);
        for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
        mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02);
        mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C0E);
        cp.writeReg(ARM11A, 2, 0, 0, table); cp.writeReg(ARM11A, 3, 0, 0, 3);
        cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | 5);
        auto step = [&](uint32_t opcode, uint32_t address, uint32_t value) {
            mem.write<uint32_t>(ARM11A, code, opcode); mem.write<uint32_t>(ARM11A, code + 4, 0xEAFFFFFE);
            cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", value);
            cpu.debugWriteRegister("r1", address); cpu.debugWriteRegister("pc", code);
            check(session.advance(ARM11A) == "step" && cpu.debugPc() == code + 4, "GPU cache test guest step failed");
        };
        auto load = [&](uint32_t va) { step(0xE5910000, va, 0); };
        auto store = [&](uint32_t va, uint32_t value) { step(0xE5810000, va, value); };
        auto fresh = [&]() { check(session.runString("emu:setCacheDiagnostics(true)"), "Could not enable GPU diagnostics"); };
        auto empty = [&]() { check(cp.takeCacheIssues().empty(), "Unexpected GPU cache issue"); };
        auto issue = [&](const char* kind, const char* engine, uint32_t address) {
            auto issues = cp.takeCacheIssues(); bool found = false;
            for (const auto &e : issues)
                if (std::string(e.kind) == kind && std::string(e.engine ? e.engine : "cpu") == engine &&
                    e.address >= address && e.address < address + 32 && e.owner == ARM11A) found = true;
            if (!found) {
                std::ostringstream message;
                message << "GPU mode " << mode << " missing " << kind << " from " << engine
                        << " at " << std::hex << address;
                for (const auto &e : issues) message << "; got " << e.kind << " from " << (e.engine ? e.engine : "cpu") << " at " << e.address;
                throw std::runtime_error(message.str());
            }
        };
        auto submit = [&]() {
            mem.write<uint32_t>(ARM11A, 0x104018E0, 2);
            mem.write<uint32_t>(ARM11A, 0x104018E8, commands >> 3);
            mem.write<uint32_t>(ARM11A, 0x104018F0, 1);
        };
        auto fill = [&](int engine, uint32_t address) {
            uint32_t regs = 0x10400010 + engine * 16;
            mem.write<uint32_t>(ARM11A, regs, address >> 3);
            mem.write<uint32_t>(ARM11A, regs + 4, (address + 16) >> 3);
            mem.write<uint32_t>(ARM11A, regs + 8, 0x11223344);
            mem.write<uint32_t>(ARM11A, regs + 12, 0x201);
        };
        auto copy = [&](bool texture) {
            mem.write<uint32_t>(ARM11A, 0x10400C00, data >> 3);
            mem.write<uint32_t>(ARM11A, 0x10400C04, dest >> 3);
            mem.write<uint32_t>(ARM11A, 0x10400C08, (8 << 16) | 8);
            mem.write<uint32_t>(ARM11A, 0x10400C10, texture ? BIT(3) : BIT(5));
            mem.write<uint32_t>(ARM11A, 0x10400C20, 16);
            mem.write<uint32_t>(ARM11A, 0x10400C24, 0);
            mem.write<uint32_t>(ARM11A, 0x10400C28, 0);
            mem.write<uint32_t>(ARM11A, 0x10400C18, 1);
        };
        mem.write<uint32_t>(ARM11A, 0x10141200, 0x1007F);
        mem.write<uint32_t>(ARM11A, commands, 1);
        mem.write<uint32_t>(ARM11A, commands + 4, 0x00010010);
        mem.write<uint32_t>(ARM11A, commands + 8, 0);
        mem.write<uint32_t>(ARM11A, commands + 12, 0x00000010);
        mem.write<uint32_t>(ARM11A, 0x104010C0, 0xFFFFFFFE);
        mem.write<uint32_t>(ARM11A, 0x104010C4, UINT32_MAX);
        mem.write<uint8_t>(ARM11A, 0x10401080, 1);
        submit(); // Start the real GPU worker in desktop/threaded mode.
        fill(0, data);
        fresh(); // Must drain all earlier worker tasks before clearing history.
        check(mem.read<uint32_t>(ARM11A, data) == 0x11223344,
              "Enabling diagnostics did not drain queued GPU work");
        check(core.threadedRenderer() == 0 && Settings::threadedGpu == (mode == 2),
              "Diagnostics changed the saved GPU threading setting");
        empty();
        store(cached + 0x100, 1); submit(); issue("dirty-read", "GPU-CMD", commands);
        cp.writeReg(ARM11A, 7, 10, 1, cached + 0x100); submit(); empty();
        // Both fill engines invalidate a previously cached CPU view.
        for (int engine = 0; engine < 2; ++engine) {
            fresh(); load(cached); fill(engine, data); empty();
            load(cached); issue("stale-read", "cpu", data);
            cp.writeReg(ARM11A, 7, 6, 1, cached); load(cached); empty();
            fresh(); store(cached, 0); fill(engine, data); issue("dirty-overwrite", "GPU-PSC", data);
        }
        // Texture and linear display-copy paths must observe the source clean
        // and invalidate the destination's cached view without DMA listeners.
        for (bool texture : {false, true}) {
            fresh(); store(cached, 0xAABBCCDD); load(cached + 0x1000);
            copy(texture); issue("dirty-read", "GPU-PPF", data);
            load(cached + 0x1000); issue("stale-read", "cpu", dest);
            cp.writeReg(ARM11A, 7, 10, 1, cached);
            cp.writeReg(ARM11A, 7, 6, 1, cached + 0x1000);
            copy(texture); empty(); load(cached + 0x1000); empty();
            check(mem.read<uint32_t>(ARM11A, dest) == 0xAABBCCDD, "GPU diagnostic copy changed data");
        }
        // A software-rasterized triangle reads a dirty texel and updates a
        // previously cached framebuffer line. No synthetic bus helper calls.
        {
            GpuRenderSoft render(core);
            render.setViewScaleH(4); render.setViewScaleV(4);
            render.setViewStepH(0.25f); render.setViewStepV(0.25f);
            render.setBufferDims(8, 8, false); render.setColbufAddr(dest);
            render.setColbufFmt(COL_RGBA8); render.setColbufMask(15);
            render.setTexAddr(0, data); render.setTexDims(0, 8, 8); render.setTexFmt(0, TEX_RGBA8);
            render.setTexWrap(0, WRAP_CLAMP, WRAP_CLAMP);
            CombSrc srcs[6] = {COMB_TEX0, COMB_TEX0, COMB_TEX0, COMB_TEX0, COMB_TEX0, COMB_TEX0};
            CombOper ops[6] = {OPER_SRC, OPER_SRC, OPER_SRC, OPER_SRCA, OPER_SRCA, OPER_SRCA};
            CalcMode modes[2] = {MODE_REPLACE, MODE_REPLACE};
            for (int i = 0; i < 6; ++i) {
                render.setCombSrcs(i, srcs); render.setCombOpers(i, ops); render.setCombModes(i, modes);
                render.setCombScale(i, 1, 1); // As the GPU registers set it on reset.
            }
            BlendOper blend[4] = {BLND_ONE, BLND_ZERO, BLND_ONE, BLND_ZERO};
            CalcMode add[2] = {MODE_ADD, MODE_ADD};
            render.setBlendOpers(blend); render.setBlendModes(add);
            SoftVertex vertices[3] = {};
            vertices[0].x = -1; vertices[0].y = -1;
            vertices[1].x = 1; vertices[1].y = -1;
            vertices[2].x = -1; vertices[2].y = 1;
            for (auto &v : vertices) v.w = v.a = v.t0 = 1; // Top texel after texture Y flip.
            fresh(); store(cached, 0xFF0000FF); load(cached + 0x1000);
            for (auto &v : vertices) render.submitVertex(v);
            issue("dirty-read", "GPU-P3D", data);
            check(mem.read<uint32_t>(ARM11A, dest) == 0xAABBCCDD, "GPU saw a texel still dirty in the CPU cache");
            load(cached + 0x1000); issue("stale-read", "cpu", dest);
            cp.writeReg(ARM11A, 7, 10, 1, cached);
            cp.writeReg(ARM11A, 7, 6, 1, cached + 0x1000);
            render.setTexFmt(0, TEX_RGBA8); // Invalidate the renderer's texel cache too.
            for (auto &v : vertices) render.submitVertex(v);
            empty();
            check(mem.read<uint32_t>(ARM11A, dest) == 0xFF0000FF,
                  "GPU rasterization did not consume the cleaned CPU texel");
        }
        // Display scanout is also a consumer of CPU-produced RAM.
        core.i2c.initFirmLcd();
        core.pdc.writeLcdSignal(UINT32_MAX, 0); core.pdc.writeLcdReset(UINT32_MAX, 1);
        core.pdc.writeLcdPwm(0, UINT32_MAX, BIT(16) | 64);
        core.pdc.writeLcdBrightness(0, UINT32_MAX, 64);
        core.pdc.writeLcdFill(0, UINT32_MAX, 0);
        core.pdc.writeFramebufFormat(0, UINT32_MAX, 0);
        core.pdc.writeFramebufLt0(0, UINT32_MAX, data + 0x4000);
        core.pdc.writeFramebufStep(0, UINT32_MAX, 960);
        core.pdc.writeFramebufSelAck(0, UINT32_MAX, 0);
        core.pdc.writeInterruptType(0, UINT32_MAX, 1);
        fresh(); store(cached + 0x4000, 0xFF0000FF);
        core.pdc.drawFrame(); issue("dirty-read", "GPU-PDC", data + 0x4000);
        cp.writeReg(ARM11A, 7, 10, 1, cached + 0x4000);
        core.pdc.drawFrame(); empty();
        core.pdc.writeInterruptType(0, UINT32_MAX, 0);
        // Reports identify the device and bus and never execute Lua mid-render.
        fresh(); store(cached + 0x100, 1); submit();
        check(session.runString("local e=emu:getCacheIssues(); assert(#e>0); for _,v in ipairs(e) do assert(v.kind=='dirty-read' and v.engine=='GPU-CMD' and v.cpu=='ARM11A' and v.owner=='ARM11A' and v.pc==0) end"),
              "GPU diagnostic Lua fields incorrect");
        check(session.runString("emu:setCacheDiagnostics(false)"), "Could not disable GPU diagnostics");
        check(core.threadedRenderer() == (mode == 2), "Disabling diagnostics did not restore effective threading");
        submit(); fill(1, dest); core.gpu.syncRender(); empty();
        check(mem.read<uint32_t>(ARM11A, dest) == 0x11223344, "GPU work failed after restoring worker mode");
        fresh(); load(cached); fill(0, data);
        session.resetScripts(); // Must disable diagnostics and restore threading too.
        check(!cp.cacheDiagnostics && core.threadedRenderer() == (mode == 2),
              "Script reset retained diagnostic GPU mode");
    }
    Settings::threadedGpu = savedThreads; session.headless = savedHeadless; session.start(true);
}

static void testGpuTransferFormats(ScriptSession& session) {
    bool savedHeadless = session.headless;
    int savedThreads = Settings::threadedGpu;
    for (bool threaded : {false, true}) for (unsigned source = 0; source < 8; ++source)
    for (unsigned dest = 0; dest < 8; ++dest) {
        session.headless = !threaded; Settings::threadedGpu = threaded;
        session.start(true);
        auto& core = *session.core; auto& mem = core.memory;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        constexpr uint32_t src = 0x20040000, dst = 0x20041000, command = 0x20042000;
        mem.write<uint32_t>(ARM11A, 0x10141200, 0x1007F);
        if (threaded) {
            mem.write<uint32_t>(ARM11A, command, 0); mem.write<uint32_t>(ARM11A, command + 4, 0x10);
            mem.write<uint32_t>(ARM11A, command + 8, 0); mem.write<uint32_t>(ARM11A, command + 12, 0x10);
            mem.write<uint32_t>(ARM11A, 0x104018E0, 2); mem.write<uint32_t>(ARM11A, 0x104018E8, command >> 3);
            mem.write<uint32_t>(ARM11A, 0x104018F0, 1); // Establish the real worker.
        }
        unsigned inBytes = source == 0 ? 4 : source == 1 ? 3 : 2;
        unsigned outBytes = dest == 0 ? 4 : dest == 1 ? 3 : 2;
        for (unsigned p = 0; p < 64; ++p) {
            uint32_t address = src + p * inBytes;
            if (source == 0) mem.write<uint32_t>(ARM11A, address, 0xFF0000FF);
            else if (source == 1) {
                mem.write<uint8_t>(ARM11A, address, 0); mem.write<uint8_t>(ARM11A, address + 1, 0);
                mem.write<uint8_t>(ARM11A, address + 2, 0xFF);
            } else mem.write<uint16_t>(ARM11A, address, source == 2 ? 0xF800 : source == 3 ? 0xF801 : 0xF00F);
        }
        for (unsigned p = 0; p < 256; ++p) mem.write<uint8_t>(ARM11A, dst + p, 0x5A);
        auto start = [&](unsigned flags) {
            mem.write<uint32_t>(ARM11A, 0x10400C00, src >> 3); mem.write<uint32_t>(ARM11A, 0x10400C04, dst >> 3);
            mem.write<uint32_t>(ARM11A, 0x10400C08, 0x00080008); mem.write<uint32_t>(ARM11A, 0x10400C0C, 0x00080008);
            mem.write<uint32_t>(ARM11A, 0x10400C10, flags); mem.write<uint32_t>(ARM11A, 0x10400C18, 1);
        };
        start(BIT(5) | (source << 8) | (dest << 12));
        core.gpu.syncRender();
        check(mem.read<uint32_t>(ARM11A, 0x10400C18) == 1, "Display transfer did not report busy before completion");
        check(session.advance() == "frame", "Display format test did not advance");
        // GBATEK's documented format classes: 32-bit input -> any;
        // 24-bit -> 24-bit only; 16-bit -> 16-bit only (4..7 alias RGBA4).
        bool valid = source == 0 || (source == 1 ? dest == 1 : dest >= 2);
        check(mem.read<uint32_t>(ARM11A, 0x10400C18) == (valid ? BIT(8) : BIT(0)),
              "Display transfer completed an incompatible format pair or stayed busy on a valid pair");
        check(bool(mem.read<uint32_t>(ARM11A, 0x10400034) & BIT(30)) == valid,
              "Display transfer IRQ summary reported the wrong format result");
        check(bool(core.interrupts.readMpLine(1) & BIT(12)) == valid, "Display format result did not drive the correct IRQ line");
        for (unsigned p = 0; p < 256; ++p) {
            unsigned expected = 0x5A;
            if (valid && p < 64 * outBytes) {
                unsigned byte = p % outBytes;
                expected = dest == 0 ? ((0xFF0000FFU >> (byte * 8)) & 0xFF) :
                    dest == 1 ? (byte == 2 ? 0xFF : 0) :
                    (((dest == 2 ? 0xF800U : dest == 3 ? 0xF801U : 0xF00FU) >> (byte * 8)) & 0xFF);
            }
            check(mem.read<uint8_t>(ARM11A, dst + p) == expected, "Display transfer wrote incorrect data or changed RAM for an invalid pair");
        }
        if (!valid) {
            // Raw texture copies ignore the pixel formats. Exercise this on
            // the same input/output settings that hung a display conversion.
            mem.write<uint32_t>(ARM11A, 0x10400C20, 16);
            mem.write<uint32_t>(ARM11A, 0x10400C24, 0); mem.write<uint32_t>(ARM11A, 0x10400C28, 0);
            start(BIT(3) | (source << 8) | (dest << 12));
            core.gpu.syncRender(); check(session.advance() == "frame", "Texture format bypass did not advance");
            check(mem.read<uint32_t>(ARM11A, 0x10400C18) == BIT(8), "Texture copy applied display-format restrictions");
            for (unsigned p = 0; p < 16; ++p)
                check(mem.read<uint8_t>(ARM11A, dst + p) == mem.read<uint8_t>(ARM11A, src + p), "Raw texture format bypass changed bytes");
        }
    }
    // A stale completion from an earlier submission cannot falsely finish a
    // later unsupported conversion. Reset also clears a stuck busy flag.
    session.headless = true; session.start(true);
    auto& core = *session.core; auto& mem = core.memory;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    mem.write<uint32_t>(ARM11A, 0x10141200, 0x1007F);
    mem.write<uint32_t>(ARM11A, 0x10400C00, 0x20040000 >> 3);
    mem.write<uint32_t>(ARM11A, 0x10400C04, 0x20041000 >> 3);
    mem.write<uint32_t>(ARM11A, 0x10400C08, 0x00080008);
    mem.write<uint32_t>(ARM11A, 0x10400C10, BIT(5)); mem.write<uint32_t>(ARM11A, 0x10400C18, 1);
    mem.write<uint32_t>(ARM11A, 0x10400C10, (1 << 8) | (2 << 12)); mem.write<uint32_t>(ARM11A, 0x10400C18, 1);
    check(session.advance() == "frame" && core.gpu.readCopyCnt() == 1 && !(core.gpu.readPscIrqStat() & BIT(30)),
          "An older GPU completion falsely completed an unsupported transfer");
    Settings::threadedGpu = savedThreads; session.headless = savedHeadless; session.start(true);
    check(session.core->gpu.readCopyCnt() == 0, "Core reset retained transfer busy state");
}

static void testGpuTransferSnapshot(ScriptSession& session) {
    struct Gate {
        std::atomic<bool> entered{false}, release{false};
        ~Gate() { release = true; }
    } gate;
    struct RenderGate: GpuRenderSoft {
        Gate& gate;
        RenderGate(Core& core, Gate& gate): GpuRenderSoft(core), gate(gate) {}
        void flushBuffers(uint32_t address = 0) override {
            if (address == 0x20041000 && !gate.entered.exchange(true))
                while (!gate.release.load()) std::this_thread::yield();
        }
    };
    bool savedHeadless = session.headless; int savedThreads = Settings::threadedGpu;
    session.headless = false; Settings::threadedGpu = 1; session.start(true);
    {
        auto& core = *session.core; auto& mem = core.memory;
        struct Unblock {
            Gate& gate; Gpu& gpu;
            ~Unblock() { gate.release = true; gpu.syncRender(); }
        } unblock{gate, core.gpu}; // Also release/join safely if an assertion throws.
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        delete core.gpu.gpuShader; core.gpu.gpuShader = nullptr;
        delete core.gpu.gpuRender; core.gpu.gpuRender = new RenderGate(core, gate);
        constexpr uint32_t src = 0x20040000, tiled = 0x20041000, dst = 0x20042000, command = 0x20043000;
        mem.write<uint32_t>(ARM11A, command, 0); mem.write<uint32_t>(ARM11A, command + 4, 0x10);
        mem.write<uint32_t>(ARM11A, command + 8, 0); mem.write<uint32_t>(ARM11A, command + 12, 0x10);
        mem.write<uint32_t>(ARM11A, 0x104018E0, 2); mem.write<uint32_t>(ARM11A, 0x104018E8, command >> 3);
        mem.write<uint32_t>(ARM11A, 0x104018F0, 1);
        mem.write<uint32_t>(ARM11A, 0x10141200, 0x1007F);
        for (unsigned p = 0; p < 64; ++p) mem.write<uint32_t>(ARM11A, src + p * 4, 0x01020300 + p);
        mem.write<uint32_t>(ARM11A, 0x10400C08, 0x00080008); mem.write<uint32_t>(ARM11A, 0x10400C0C, 0x00080008);
        auto copy = [&](uint32_t input, uint32_t output, unsigned flags) {
            mem.write<uint32_t>(ARM11A, 0x10400C00, input >> 3); mem.write<uint32_t>(ARM11A, 0x10400C04, output >> 3);
            mem.write<uint32_t>(ARM11A, 0x10400C10, flags); mem.write<uint32_t>(ARM11A, 0x10400C18, 1);
        };
        copy(src, tiled, BIT(1));
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!gate.entered && std::chrono::steady_clock::now() < deadline) std::this_thread::yield();
        if (!gate.entered) { gate.release = true; throw std::runtime_error("GPU snapshot worker did not reach the gate"); }
        copy(tiled, dst, 0); // Overwrite live flags while the first copy is queued.
        std::atomic<bool> returned{false};
        bool returnedBeforeWrites = false;
        std::thread release([&]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            returnedBeforeWrites = returned.load();
            gate.release = true;
        });
        core.gpu.endCopy(); // Even an expired size estimate must wait for the worker.
        returned = true; release.join(); core.gpu.syncRender();
        check(!returnedBeforeWrites && core.gpu.readCopyCnt() == BIT(8),
              "GPU transfer signalled completion before its worker wrote RAM");
        for (unsigned y = 0; y < 8; ++y) for (unsigned x = 0; x < 8; ++x) {
            unsigned morton = 0;
            for (unsigned bit = 0; bit < 3; ++bit) morton |= ((x >> bit) & 1) << (bit * 2) | ((y >> bit) & 1) << (bit * 2 + 1);
            check(mem.read<uint32_t>(ARM11A, tiled + morton * 4) == 0x01020300 + y * 8 + x,
                  "Queued display transfer used later tiling flags");
            check(mem.read<uint32_t>(ARM11A, dst + (y * 8 + x) * 4) == 0x01020300 + y * 8 + x,
                  "Queued display round-trip changed pixels");
        }
    }
    Settings::threadedGpu = savedThreads; session.headless = savedHeadless; session.start(true);
}

static void testGpuShutdown(ScriptSession& session) {
    bool savedHeadless = session.headless;
    int savedThreads = Settings::threadedGpu, savedSystem = session.systemType;
    struct Lifetime {
        std::atomic<bool> dspDestroyed{false};
        std::atomic<unsigned> fills{0};
        bool rendererDependenciesAlive = false;
        unsigned rendererDestructions = 0;
        uint32_t finalValue = 0;
    };
    struct DspLifetime: DspLle {
        Lifetime& life;
        DspLifetime(Core& core, Lifetime& life): DspLle(core), life(life) {}
        ~DspLifetime() { life.dspDestroyed = true; }
    };
    struct RenderLifetime: GpuRenderSoft {
        Core& core;
        Lifetime& life;
        RenderLifetime(Core& core, Lifetime& life): GpuRenderSoft(core), core(core), life(life) {}
        void flushBuffers(uint32_t = 0) override { ++life.fills; }
        ~RenderLifetime() {
            ++life.rendererDestructions;
            life.rendererDependenciesAlive = !life.dspDestroyed.load();
            // Read dynamically allocated New 3DS RAM during final renderer
            // cleanup, as OpenGL framebuffer readback can do.
            if (life.rendererDependenciesAlive)
                life.finalValue = core.memory.read<uint32_t>(ARM11A, 0x28001000);
        }
    };
    session.resetScripts();
    for (bool threaded : {false, true}) for (int finish = 0; finish < 3; ++finish) {
        Lifetime life;
        session.headless = false; session.systemType = 2; Settings::threadedGpu = threaded;
        session.start(true);
        auto& core = *session.core; auto& mem = core.memory;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 1);
        check(mem.memMap11[0x28001].write != nullptr, "Shutdown test did not map extended RAM");
        delete core.gpu.gpuShader; core.gpu.gpuShader = nullptr;
        delete core.gpu.gpuRender; core.gpu.gpuRender = new RenderLifetime(core, life);
        delete core.dsp; core.dsp = new DspLifetime(core, life);
        constexpr uint32_t command = 0x20030000;
        mem.write<uint32_t>(ARM11A, command, 0);
        mem.write<uint32_t>(ARM11A, command + 4, 0x10); // IRQ request with no byte enables.
        mem.write<uint32_t>(ARM11A, command + 8, 0);
        mem.write<uint32_t>(ARM11A, command + 12, 0x10);
        mem.write<uint32_t>(ARM11A, 0x104018E0, 2);
        mem.write<uint32_t>(ARM11A, 0x104018E8, command >> 3);
        mem.write<uint32_t>(ARM11A, 0x104018F0, 1); // Establish worker when selected.
        mem.write<uint32_t>(ARM11A, 0x10141200, 0x1007F);
        for (int fill = 0; fill < 2; ++fill) {
            uint32_t base = 0x10400010 + fill * 16;
            mem.write<uint32_t>(ARM11A, base, 0x28001000 >> 3);
            mem.write<uint32_t>(ARM11A, base + 4, 0x28001010 >> 3);
            mem.write<uint32_t>(ARM11A, base + 8, fill ? 0xAABBCCDD : 0x11223344);
            mem.write<uint32_t>(ARM11A, base + 12, 0x201);
        }
        if (finish == 0) {
            core.gpu.syncRender(true);
            core.gpu.syncRender(true); // Idempotent explicit shutdown, then Core/~Gpu.
            check(!core.gpu.gpuRender && !core.gpu.gpuShader && !life.dspDestroyed,
                  "Explicit GPU shutdown destroyed other components or retained renderer pointers");
            session.stop();
        } else if (finish == 1) session.start(true);
        else session.stop();
        check(life.rendererDestructions == 1 && life.rendererDependenciesAlive &&
              life.dspDestroyed && life.fills == 2 && life.finalValue == 0xAABBCCDD,
              "GPU work/cleanup outlived a Core dependency or shutdown ran twice");
    }
    Settings::threadedGpu = savedThreads; session.headless = savedHeadless;
    session.systemType = savedSystem; session.start(true);
}

static void testY2rFormats(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    auto pump = [&]() {
        uint64_t until = core.globalCycles + 2;
        while (core.events.front().cycles <= until) {
            core.globalCycles = core.events.front().cycles;
            auto task = core.events.front().task; core.events.erase(core.events.begin()); (*task)();
        }
        core.globalCycles = until;
    };
    const uint8_t luma[] = {0, 1, 63, 64, 127, 128, 254, 255};
    const unsigned tails[][2] = {{8,1}, {8,2}, {16,7}, {16,9}, {24,12}, {8,17}, {8,1023}, {1016,8}, {1024,8}};
    // Generated independently with Fraction/matrix operations by the saved
    // fixtures/y2r_reference.py oracle, not the core's conversion helpers.
    const uint64_t golden[] = {UINT64_C(0xC8EC03C8598C2DEA), UINT64_C(0xA53C64ACB977004E)};
    for (unsigned unit = 0; unit < 2; ++unit) for (unsigned input = 0; input < 5; ++input) {
        uint32_t regs = unit ? 0x10132000 : 0x10102000, fifo = unit ? 0x10332000 : 0x10302000;
        bool sub = input == 1 || input == 3, padded = input == 2 || input == 3;
        uint64_t digest = UINT64_C(0xCBF29CE484222325);
        auto convert = [&](unsigned width, unsigned height, unsigned format, unsigned rotation, bool tiled) {
            mem.write<uint32_t>(ARM11A, regs, 0x1F000000); pump();
            mem.write<uint16_t>(ARM9, regs + 4, width);
            mem.write<uint16_t>(ARM9, regs + 6, height);
            const uint16_t coeffs[] = {256, 358, 183, 88, 454, uint16_t(-5743), 4334, uint16_t(-7259)};
            for (unsigned i = 0; i < 8; ++i) mem.write<uint16_t>(ARM9, regs + 0x10 + i * 2, coeffs[i]);
            mem.write<uint16_t>(ARM9, regs + 0x20, 0xA6);
            check(mem.read<uint32_t>(ARM11A, regs + 4) == (height << 16 | (width & 0x3F8)), "Y2R geometry readback changed");
            std::vector<uint8_t> planes[4];
            for (unsigned row = 0; row < height; ++row) for (unsigned x = 0; x < width; ++x) {
                uint8_t y = luma[(x + 3 * row) % 8];
                if (input == 4) {
                    planes[3].push_back(y);
                    planes[3].push_back(x & 1 ? ((x / 2 * 53 + row * 19 + 197) & 255) :
                                                              ((x / 2 * 37 + row * 43 + 31) & 255));
                } else {
                    planes[0].push_back(y);
                    if (padded) planes[0].push_back(0xD0 + (x + row) % 31);
                }
            }
            if (input != 4) for (unsigned row = 0; row < (sub ? (height + 1) / 2 : height); ++row)
            for (unsigned x = 0; x < width / 2; ++x) {
                planes[1].push_back((x * 37 + row * 43 + 31) & 255);
                planes[2].push_back((x * 53 + row * 19 + 197) & 255);
                if (padded) { planes[1].push_back(0xFE); planes[2].push_back(0x89); }
            }
            for (unsigned plane = 0; plane < 4; ++plane) for (unsigned i = 0; i < planes[plane].size(); i += 4) {
                uint32_t value = 0;
                for (unsigned b = 0; b < 4; ++b) value |= uint32_t(planes[plane][i + b]) << (b * 8);
                mem.write<uint32_t>(ARM11A, fifo + plane * 0x80 + (i & 0x7C), value);
            }
            mem.write<uint32_t>(ARM11A, regs, BIT(31) | input | (format << 8) | (rotation << 10) | (tiled ? BIT(12) : 0));
            pump();
            check(!(mem.read<uint32_t>(ARM11A, regs) & BIT(31)), "Y2R format conversion did not finish");
            unsigned bytes = width * height * (format == 0 ? 4 : format == 1 ? 3 : 2);
            for (unsigned n = 0; n < bytes; n += 4) {
                uint32_t value = mem.read<uint32_t>(ARM11A, fifo + 0x200 + (n & 0x7C));
                for (unsigned b = 0; b < 4; ++b) {
                    digest ^= uint8_t(value >> (b * 8)); digest *= UINT64_C(0x100000001B3);
                }
            }
            check(mem.read<uint32_t>(ARM11A, fifo + 0x200) == 0, "Y2R emitted extra tail pixels");
            pump();
        };
        for (unsigned out = 0; out < 4; ++out) for (unsigned rot = 0; rot < 4; ++rot)
        for (bool tiled : {false, true}) convert(16, 16, out, rot, tiled);
        for (const auto& tail : tails) for (unsigned out = 0; out < 4; ++out)
            convert(tail[0], tail[1], out, 0, false);
        for (unsigned height : {2, 12}) for (unsigned out = 0; out < 4; ++out)
        for (unsigned rot : {1, 2, 3}) convert(16, height, out, rot, false);
        if (digest != golden[sub]) {
            fprintf(stderr, "Y2R digest unit %u format %u: %016llx\n", unit, input, (unsigned long long)digest);
            throw std::runtime_error("Y2R output disagrees with rational conversion/layout oracle");
        }
    }
    // Exact 0.75-bias threshold and alpha-bit coverage, on both units together.
    for (unsigned unit = 0; unit < 2; ++unit) {
        auto& y = core.y2rs[unit];
        y.writeCnt(UINT32_MAX, 0x1F000000); y.writeWidth(0xFFFF, 8); y.writeHeight(0xFFFF, 1);
        y.writeMultiplyY(0xFFFF, 1); y.writeMultiplyVr(0xFFFF, 0); y.writeMultiplyUb(0xFFFF, 0);
        y.writeMultiplyVg(0xFFFF, 0); y.writeMultiplyUg(0xFFFF, 0);
        y.writeOffsetR(0xFFFF, 0); y.writeOffsetG(0xFFFF, 0); y.writeOffsetB(0xFFFF, 0);
        y.writeAlpha(0xFFFF, unit ? 0xA6 : 0x35);
        for (unsigned i = 0; i < 8; ++i) y.writeInputY(255, luma[i]);
        y.writeInputU(UINT32_MAX, 0); y.writeInputV(UINT32_MAX, 0);
        y.writeCnt(UINT32_MAX, BIT(31));
    }
    pump();
    for (int unit : {1, 0}) for (unsigned i = 0; i < 8; ++i) {
        uint32_t rgb = i < 3 ? 0 : 0x01010100;
        check(core.y2rs[unit].readOutputRgba() == (rgb | (unit ? 0xA6 : 0x35)),
              "Y2R rounding threshold/independent unit alpha changed");
    }
    pump();
    for (unsigned unit = 0; unit < 2; ++unit) {
        auto& y = core.y2rs[unit]; y.writeCnt(UINT32_MAX, 0x1F000000);
        y.writeMultiplyY(0xFFFF, 256);
        y.writeInputY(UINT32_MAX, UINT32_MAX); y.writeInputY(UINT32_MAX, UINT32_MAX);
        y.writeInputU(UINT32_MAX, 0); y.writeInputV(UINT32_MAX, 0);
        y.writeCnt(UINT32_MAX, BIT(31) | (2 << 8));
    }
    pump();
    for (unsigned unit = 0; unit < 2; ++unit) for (unsigned n = 0; n < 4; ++n)
        check(core.y2rs[unit].readOutputRgba() == (unit ? UINT32_MAX : 0xFFFEFFFE),
              "Y2R RGB5A1 did not select alpha bit 7");
    pump();
    // Packed camera transfer: eight lines are withheld until the ninth
    // arrives, then the retained line plus three more finishes a 12-line image.
    auto& camera = core.y2rs[0];
    camera.writeCnt(UINT32_MAX, 0x1F000000); camera.writeWidth(0xFFFF, 8); camera.writeHeight(0xFFFF, 12);
    camera.writeMultiplyY(0xFFFF, 256); camera.writeAlpha(0xFFFF, 0x80);
    camera.writeCnt(UINT32_MAX, BIT(31) | 4);
    for (unsigned n = 0; n < 128; ++n)
        mem.write<uint8_t>(ARM11A, 0x10302180 + n, n % 2 ? 99 : 10);
    pump();
    check((camera.readCnt() & BIT(31)) && camera.readOutputRgba() == 0,
          "YUYV emitted a non-final strip without the documented scanline lookahead");
    for (unsigned n = 0; n < 4; ++n) mem.write<uint32_t>(ARM11A, 0x103021FC, 0x630A630A);
    pump();
    for (unsigned n = 0; n < 64; ++n)
        check(camera.readOutputRgba() == 0x0A0A0A80, "YUYV first-strip data changed");
    check((camera.readCnt() & BIT(31)) && camera.readOutputRgba() == 0, "YUYV consumed its retained scanline early");
    for (unsigned n = 0; n < 12; ++n) mem.write<uint32_t>(ARM11A, 0x10302180, 0x630A630A);
    pump();
    check(!(camera.readCnt() & BIT(31)), "YUYV partial final strip did not finish");
    for (unsigned n = 0; n < 32; ++n)
        check(camera.readOutputRgba() == 0x0A0A0A80, "YUYV final-strip data changed");
    check(camera.readOutputRgba() == 0, "YUYV final strip contained padding pixels"); pump();
    // A 16-bit planar sample is not complete until its ignored high byte
    // arrives. Nonzero padding, high-byte strobes and short tails all matter.
    for (unsigned format : {2, 3}) {
        camera.writeCnt(UINT32_MAX, 0x1F000000); camera.writeHeight(0xFFFF, 1);
        for (unsigned n = 0; n < 15; ++n)
            mem.write<uint8_t>(ARM11A, 0x10302000 + n, n % 2 ? 0xE7 : (n / 2) * 20);
        for (unsigned n = 0; n < 8; ++n) {
            mem.write<uint8_t>(ARM11A, 0x10302080 + n, 0xAA);
            mem.write<uint8_t>(ARM11A, 0x10302100 + n, 0xBB);
        }
        camera.writeCnt(UINT32_MAX, BIT(31) | format); pump();
        check((camera.readCnt() & BIT(31)) && camera.readOutputRgba() == 0,
              "Y2R accepted an incomplete padded sample");
        mem.write<uint8_t>(ARM11A, 0x1030200F, 0xFF); pump();
        check(!(camera.readCnt() & BIT(31)), "Y2R did not resume after the final padding byte");
        for (unsigned n = 0; n < 8; ++n)
            check(camera.readOutputRgba() == ((n * 20 * 0x01010100U) | 0x80), "Y2R padded tail data changed");
        check(camera.readOutputRgba() == 0, "Y2R padded transfer overran its tail"); pump();
    }
    // Malformed/reserved settings cannot spin or write out of the strip buffer.
    for (unsigned invalid : {5, 6, 7}) {
        auto& y = core.y2rs[0]; y.writeCnt(UINT32_MAX, BIT(31) | invalid); pump();
        check(!(y.readCnt() & BIT(31)) && y.readOutputRgba() == 0, "Reserved Y2R format did not stop safely");
    }
    camera.writeCnt(UINT32_MAX, BIT(31) | BIT(12)); pump();
    check(!(camera.readCnt() & BIT(31)), "Unsupported partial-tile Y2R geometry did not stop safely");
    auto& y = core.y2rs[0]; y.writeCnt(UINT32_MAX, 0); y.writeHeight(0xFFFF, 0);
    y.writeCnt(UINT32_MAX, BIT(31)); pump();
    check(!(y.readCnt() & BIT(31)), "Unspecified zero Y2R height hung conversion");
    session.systemType = 1; session.start(true);
    session.core->y2rs[1].writeCnt(UINT32_MAX, BIT(31));
    check(session.core->y2rs[1].readCnt() == 0, "Old3DS enabled the New3DS-only Y2R unit");
    session.systemType = originalSystem; session.start(true);
}

static void testY2rDma(ScriptSession& session) {
    int originalSystem = session.systemType; session.systemType = 2;
    for (unsigned unit = 0; unit < 2; ++unit) for (CdmaId engine : {CDMA0, CDMA1}) {
        if (unit && engine == CDMA0) continue; // Y2R1 is wired to the New3DS CDMA.
        session.start(true); auto& core = *session.core; auto& mem = core.memory;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3); // Enable the New3DS DMA controller.
        check(core.interrupts.readCfg11MpClkcnt() & 0x70000, "Y2R DMA test did not enable the New3DS clock mode");
        auto& dma = core.cdmas[engine]; auto& y = core.y2rs[unit];
        mem.write<uint32_t>(ARM11A, 0x10140410, engine == CDMA1 ? 0x3FFFF : 0);
        auto pump = [&](unsigned cycles) {
            uint64_t until = core.globalCycles + cycles;
            unsigned events = 0;
            while (core.events.front().cycles <= until) {
                check(++events < 1000, "Y2R DMA scheduler did not quiesce");
                core.globalCycles = core.events.front().cycles;
                auto task = core.events.front().task; core.events.erase(core.events.begin()); (*task)();
            }
            core.globalCycles = until;
        };
        const uint32_t source = 0x20060000, dest = 0x20061000, program = 0x20050000;
        uint32_t fifo = unit ? 0x10332000 : 0x10302000;
        unsigned inputRequest = unit ? 0x15 : 9, outputRequest = unit ? 0x16 : 10, irq = unit ? 0x4E : 0x4B;
        core.interrupts.writeMpIge(UINT32_MAX, 1);
        core.interrupts.writeMpIle(ARM11A, UINT32_MAX, 1);
        core.interrupts.writeMpTarget(irq, 1);
        core.interrupts.writeMpIeSet(irq >> 5, UINT32_MAX, BIT(irq & 31));
        auto pending = [&]() { return core.interrupts.readMpIp(ARM11A, irq >> 5) & BIT(irq & 31); };
        y.writeWidth(0xFFFF, 8); y.writeHeight(0xFFFF, 1); y.writeMultiplyY(0xFFFF, 256); y.writeAlpha(0xFFFF, 0x7F);
        for (unsigned n = 0; n < 4; ++n) {
            unsigned first = 10 + n * 40, second = first + 20;
            mem.write<uint32_t>(ARM11A, source + n * 4, first | (99U << 8) | (second << 16) | (199U << 24));
        }
        for (unsigned n = 0; n < 40; n += 4) mem.write<uint32_t>(ARM11A, dest - 4 + n, 0xDEADBEEF);
        auto launch = [&](unsigned channel, unsigned peripheral, uint32_t sar, uint32_t dar, uint32_t ccr, bool copy) {
            uint32_t pc = program + channel * 0x100, cursor = pc;
            auto byte = [&](uint8_t value) { mem.write<uint8_t>(ARM11A, cursor++, value); };
            auto mov = [&](uint8_t reg, uint32_t value) {
                byte(0xBC); byte(reg); for (unsigned n = 0; n < 32; n += 8) byte(value >> n);
            };
            mov(0, sar); mov(1, ccr | BIT(9) | BIT(23)); mov(2, dar);
            byte(0x32); byte(peripheral << 3); // DMAWFP burst
            if (copy) { byte(0x04); byte(0x08); } // DMALD / DMAST
            byte(0); // DMAEND
            dma.writeDbginst0(UINT32_MAX, (0xA2U << 16) | (channel << 24));
            dma.writeDbginst1(UINT32_MAX, pc); dma.writeDbgcmd(UINT32_MAX, 0); pump(2);
        };
        auto waiting = [&](unsigned channel) {
            if ((dma.readCsr(channel) & 15) != 7)
                fprintf(stderr, "Y2R wait unit=%u engine=%u channel=%u csr=%x fsrc=%x ftr=%x pc=%x\n",
                        unit, unsigned(engine), channel, dma.readCsr(channel), dma.readFsrc(), dma.readFtr(channel), dma.readCpc(channel));
            check((dma.readCsr(channel) & 15) == 7, "Y2R DMA did not wait for its own request");
        };
        // Assert then disable input DMA before launching the channel. A sticky
        // status flag must not keep the external DMA request asserted.
        y.writeCnt(UINT32_MAX, BIT(31) | BIT(30) | BIT(22) | 4); pump(2);
        check((y.readCnt() & 0x0F000000) == BIT(27), "YUYV requested the planar input ports");
        y.writeCnt(BIT(22), 0); pump(2);
        uint32_t inputCcr = 1 | (2 << 1) | (3 << 4) | (2 << 15) | (3 << 18);
        launch(0, inputRequest, source, fifo + 0x1FC, inputCcr, true); waiting(0);
        y.writeCnt(BIT(22), BIT(22)); pump(8);
        check(!(y.readCnt() & BIT(31)) && (dma.readCsr(0) & 15) == 0,
              "YUYV input DMA failed to resume and finish");
        check(mem.read<uint32_t>(ARM11A, dest) == 0xDEADBEEF && !pending(),
              "Y2R copied output or signalled completion before FIFO drain");
        y.writeCnt(BIT(23), BIT(23)); pump(2);
        y.writeCnt(BIT(23), 0); pump(2);
        uint32_t outputCcr = (2 << 1) | (7 << 4) | BIT(14) | (2 << 15) | (7 << 18);
        launch(1, outputRequest, fifo + 0x27C, dest, outputCcr, true); waiting(1);
        y.writeCnt(BIT(23), BIT(23)); pump(8);
        check((dma.readCsr(1) & 15) == 0 && pending(), "Y2R output DMA failed to complete with its interrupt");
        for (unsigned n = 0; n < 8; ++n)
            check(mem.read<uint32_t>(ARM11A, dest + n * 4) == (((10 + n * 20) * 0x01010100U) | 0x7F),
                  "Y2R DMA output data changed");
        check(mem.read<uint32_t>(ARM11A, dest - 4) == 0xDEADBEEF &&
              mem.read<uint32_t>(ARM11A, dest + 32) == 0xDEADBEEF, "Y2R DMA overran destination guards");
        core.interrupts.writeMpIpClear(irq >> 5, UINT32_MAX, BIT(irq & 31));
        launch(1, outputRequest, fifo + 0x200, dest, outputCcr, true); waiting(1); pump(4);
        check(!pending(), "Empty Y2R output signalled another completion");
        // Stopping a conversion lowers its input request even with DMA enabled.
        y.writeCnt(UINT32_MAX, BIT(31) | BIT(22) | 4); pump(2);
        y.writeCnt(BIT(31), 0); pump(2);
        launch(2, inputRequest, source, dest, 0, false); waiting(2);
        check(!dma.readFsrc(), "Valid Y2R DMA peripheral generated a controller fault");
    }
    session.systemType = originalSystem; session.start(true);
}

static void testDspFifoUnderflow(ScriptSession& session) {
    // The original item-23 macOS crash reports end in DspLle::readPdata:
    // empty queue front/pop eventually dereferences a null deque block.
    // 3dbrew DSP_Registers and GBATEK require PSTS.NotEmpty before PDATA.
    // Zero on an invalid read is our deterministic fallback, not a silicon
    // observation. Invalid reads must leave status/address/queue intact.
    int savedBackend = Settings::dspBackend;
    const uint32_t port = 0x10203000, code = 0x20030000, data = 0x1FF40000;
    for (int backend : {0, 1}) {
        Settings::dspBackend = backend; session.start(true);
        auto& core = *session.core; auto& mem = core.memory;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        mem.write<uint8_t>(ARM11A, 0x10140008, 0x80);
        mem.write<uint16_t>(ARM11A, port + 8, 1); // Keep DSP execution in reset.
        uint16_t emptyStatus = mem.read<uint16_t>(ARM11A, port + 12);
        check(!(emptyStatus & 0x60), "DSP FIFO should start empty");

        // Exercise the actual guest MMIO path in ARM and Thumb state, for
        // byte/halfword/word loads. Thousands of underflows cross multiple
        // host deque blocks; a single invalid read may appear harmless.
        auto& cpu = core.arms[ARM11A]; cpu.unhalt(0xFF);
        core.cp15.writeReg(ARM11A, 1, 0, 0, 0);
        const uint32_t armLoads[] = {0xE5D10000, 0xE1D100B0, 0xE5910000};
        const uint16_t thumbLoads[] = {0x7808, 0x8808, 0x6808};
        for (bool thumb : {false, true}) for (unsigned width = 0; width < 3; ++width) {
            if (thumb) {
                mem.write<uint16_t>(ARM11A, code, thumbLoads[width]);
                mem.write<uint16_t>(ARM11A, code + 2, 0x3A01); // subs r2,#1
                mem.write<uint16_t>(ARM11A, code + 4, 0xD1FC); // bne code
                mem.write<uint16_t>(ARM11A, code + 6, 0xE7FE);
            } else {
                mem.write<uint32_t>(ARM11A, code, armLoads[width]);
                mem.write<uint32_t>(ARM11A, code + 4, 0xE2522001); // subs r2,r2,#1
                mem.write<uint32_t>(ARM11A, code + 8, 0x1AFFFFFC); // bne code
                mem.write<uint32_t>(ARM11A, code + 12, 0xEAFFFFFE);
            }
            cpu.debugWriteRegister("cpsr", thumb ? 0xF3 : 0xD3);
            cpu.debugWriteRegister("r0", UINT32_MAX); cpu.debugWriteRegister("r1", port);
            cpu.debugWriteRegister("r2", 1024); cpu.debugWriteRegister("pc", code);
            for (unsigned n = 0; n < 3072; ++n)
                check(session.advance(ARM11A) == "step", "DSP underflow guest failed to advance");
            check(cpu.debugPc() == code + (thumb ? 6 : 12) &&
                  cpu.debugReadRegister("r0") == 0 && cpu.debugReadRegister("r2") == 0,
                  "DSP empty reads failed to return through the guest loop");
            check(mem.read<uint16_t>(ARM11A, port + 12) == emptyStatus &&
                  mem.read<uint16_t>(ARM11A, port + 8) == 1,
                  "DSP empty reads changed status or configuration");
        }
        cpu.halt(0xFF);

        // Restart and drain real transfers after underflow, then overread and
        // write at the next auto-incremented address. This catches queue and
        // address corruption even on hosts where an empty pop does not crash.
        for (unsigned length = 0; length < 3; ++length) for (unsigned round = 0; round < 2; ++round) {
            unsigned count = length ? 4U << length : 1;
            for (unsigned word = 0; word < 32; ++word)
                mem.write<uint16_t>(ARM11A, data + word * 2, 0xCA00 + word);
            mem.write<uint16_t>(ARM11A, port + 8, 1);
            mem.write<uint16_t>(ARM11A, port + 4, 3);
            mem.write<uint16_t>(ARM11A, port + 8, 1 | BIT(1) | BIT(4) | (length << 2));
            for (unsigned word = 0; word < count; ++word) {
                uint16_t status = mem.read<uint16_t>(ARM11A, port + 12);
                check((status & BIT(6)) && bool(status & BIT(5)) == (count - word == 16),
                      "DSP FIFO full/not-empty status changed");
                check(mem.read<uint16_t>(ARM11A, port) == 0xCA03 + word,
                      "DSP FIFO underflow corrupted subsequent transfer data");
            }
            uint16_t status = mem.read<uint16_t>(ARM11A, port + 12);
            check(!(status & 0x60), "DSP FIFO failed to drain");
            for (unsigned n = 0; n < 1024; ++n)
                check(mem.read<uint32_t>(ARM11A, port) == 0, "Drained DSP FIFO read was not zero");
            check(mem.read<uint16_t>(ARM11A, port + 12) == status,
                  "Drained DSP FIFO reads changed status");
            mem.write<uint16_t>(ARM11A, port, 0xBEEF);
            check(mem.read<uint16_t>(ARM11A, data + (3 + count) * 2) == 0xBEEF &&
                  mem.read<uint16_t>(ARM11A, data + (4 + count) * 2) == 0xCA04 + count,
                  "DSP FIFO underflow changed the auto-incremented write address");
        }
    }
    Settings::dspBackend = savedBackend; session.start(true);
}

static void testDspCacheDiagnostics(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    constexpr uint32_t code = 0x20030000, data = 0x20060000, table = 0x20080000;
    constexpr uint32_t cached = 0x30060000, dspCode = 0x32000000, dspData = 0x32040000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    auto& cpu = core.arms[ARM11A]; cpu.unhalt(0xFF);
    cp.writeReg(ARM11A, 1, 0, 0, 0);
    mem.write<uint8_t>(ARM11A, 0x10140000, 0x80);
    mem.write<uint8_t>(ARM11A, 0x10140008, 0x80);
    check(mem.memMap11[0x1FF00].write && mem.memMap11[0x1FF40].write, "DSP test WRAM mapping failed");
    for (uint32_t i = 0; i < 0x4000; i += 4) mem.write<uint32_t>(ARM11A, table + i, 0);
    mem.write<uint32_t>(ARM11A, table + 0x200 * 4, 0x20000C02);
    mem.write<uint32_t>(ARM11A, table + 0x300 * 4, 0x20000C0E);
    mem.write<uint32_t>(ARM11A, table + 0x320 * 4, 0x1FF00C0E);
    cp.writeReg(ARM11A, 2, 0, 0, table); cp.writeReg(ARM11A, 3, 0, 0, 3);
    cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | 5);
    auto step = [&](bool write, uint32_t va, uint32_t value) {
        mem.write<uint32_t>(ARM11A, code, write ? 0xE5810000 : 0xE5910000);
        mem.write<uint32_t>(ARM11A, code + 4, 0xEAFFFFFE);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", value);
        cpu.debugWriteRegister("r1", va); cpu.debugWriteRegister("pc", code);
        check(session.advance(ARM11A) == "step" && cpu.debugPc() == code + 4, "DSP cache test CPU step failed");
    };
    auto fresh = [&]() { check(session.runString("emu:setCacheDiagnostics(true)"), "Could not enable DSP diagnostics"); };
    auto empty = [&]() { check(cp.takeCacheIssues().empty(), "Unexpected DSP cache report"); };
    auto issue = [&](const char* kind, const char* engine, uint32_t address) {
        auto issues = cp.takeCacheIssues(); bool found = false;
        for (const auto &e : issues)
            if (std::string(e.kind) == kind && std::string(e.engine ? e.engine : "cpu") == engine &&
                e.owner == ARM11A && (e.address & ~31U) == (address & ~31U)) found = true;
        if (!found) throw std::runtime_error(std::string("Missing DSP cache issue: ") + kind + " / " + engine);
    };
    DspLle lle(core);
    mem.write<uint16_t>(ARM11A, 0x1FF40000, 0x5AA5);
    fresh(); step(true, dspData, 0x11223344);
    check(lle.readData(0) == 0x5AA5, "DSP saw data still dirty in the CPU cache");
    issue("dirty-read", "DSP-DATA", 0x1FF40000);
    cp.writeReg(ARM11A, 7, 10, 1, dspData);
    check(lle.readData(0) == 0x3344, "DSP did not see cleaned CPU data"); empty();
    lle.writeData(0, 0xABCD); step(false, dspData, 0); issue("stale-read", "cpu", 0x1FF40000);
    cp.writeReg(ARM11A, 7, 6, 1, dspData); step(false, dspData, 0); empty();
    check(lle.readData(0x801A) == 0xC902, "DSP I/O reads changed"); empty();
    // DSP program fetch is a device read of CPU-produced instruction memory.
    fresh(); step(true, dspCode, 0); lle.teak.regPc = 0;
    check(lle.teak.runOpcode() == 1, "DSP diagnostic NOP execution failed");
    issue("dirty-read", "DSP-CODE", 0x1FF00000);
    cp.writeReg(ARM11A, 7, 10, 1, dspCode); lle.teak.regPc = 0; lle.teak.runOpcode(); empty();
    // Real DSP DMA channel 1, AHB -> DSP data RAM. Verify data and both directions.
    auto dma = [&](bool toAhb) {
        auto reg = [&](uint16_t offset, uint16_t value) { lle.writeData(0x8000 + offset, value); };
        reg(0x1BE, 1);
        uint32_t source = toAhb ? 0 : data, dest = toAhb ? data : 0;
        reg(0x1C0, source); reg(0x1C2, source >> 16);
        reg(0x1C4, dest); reg(0x1C6, dest >> 16);
        reg(0x1C8, 1); reg(0x1CA, 1); reg(0x1CC, 1);
        reg(0x1DA, toAhb ? 0x70 : 7); reg(0x1DE, BIT(14));
    };
    mem.write<uint16_t>(ARM11A, data, 0x9ABC);
    fresh(); step(true, cached, 0x12345678); step(false, dspData, 0);
    dma(false); issue("dirty-read", "DSP-DMA", data);
    check(mem.read<uint16_t>(ARM11A, 0x1FF40000) == 0x9ABC, "DSP DMA saw a dirty CPU store");
    step(false, dspData, 0); issue("stale-read", "cpu", 0x1FF40000);
    cp.writeReg(ARM11A, 7, 10, 1, cached); cp.writeReg(ARM11A, 7, 6, 1, dspData);
    dma(false); empty();
    check(mem.read<uint16_t>(ARM11A, 0x1FF40000) == 0x5678, "DSP DMA did not see the cleaned CPU store");
    fresh(); step(false, cached, 0); dma(true); empty();
    step(false, cached, 0); issue("stale-read", "cpu", data);
    // HPI FIFO access on both emulation backends observes the same WRAM owner.
    DspHle hle(core);
    for (Dsp* dsp : {static_cast<Dsp*>(&lle), static_cast<Dsp*>(&hle)}) {
        const char* engine = dsp == &lle ? "DSP-DMA" : "DSP-HLE";
        uint16_t old = mem.read<uint16_t>(ARM11A, 0x1FF40000);
        fresh(); step(true, dspData, 0xAABBCCDD);
        dsp->writePcfg(0xFFFF, 0); dsp->writePadr(0xFFFF, 0);
        dsp->writePcfg(0xFFFF, BIT(4));
        check(dsp->readPdata() == old, "DSP FIFO saw a dirty CPU store");
        issue("dirty-read", engine, 0x1FF40000);
        cp.writeReg(ARM11A, 7, 14, 1, dspData); step(false, dspData, 0);
        dsp->writePcfg(0xFFFF, 0); dsp->writePadr(0xFFFF, 0); dsp->writePcfg(0xFFFF, BIT(4));
        check(dsp->readPdata() == 0xCCDD, "DSP FIFO did not see the cleaned CPU store"); empty();
        dsp->writePcfg(0xFFFF, 0); dsp->writePadr(0xFFFF, 0); dsp->writePdata(0xFFFF, 0x55AA);
        empty(); step(false, dspData, 0); issue("stale-read", "cpu", 0x1FF40000);
    }
    // Audio sample reads are device traffic too: PCM8, PCM16, ADPCM.
    for (unsigned format = 0; format < 3; ++format) {
        auto start = [&]() {
            core.csnd.writeChanCnt(0, 0xFFFF, 0);
            core.csnd.writeMainCnt(0xFFFF, 0);
            core.csnd.writeChanStart(0, UINT32_MAX, data);
            core.csnd.writeChanSize(0, UINT32_MAX, 0x100);
            core.csnd.writeChanRate(0, 0xFFFF, 0xFE00);
            core.csnd.writeChanCnt(0, 0xFFFF, BIT(15) | (format << 12) | (2 << 10));
        };
        fresh(); step(true, cached, 0); start(); core.csnd.runSample();
        issue("dirty-read", "CSND", data);
        cp.writeReg(ARM11A, 7, 10, 1, cached); start(); core.csnd.runSample(); empty();
        core.csnd.writeChanCnt(0, 0xFFFF, 0);
    }
    fresh(); step(true, dspData, 0xFACE1234); lle.readData(0);
    check(session.runString("local e=emu:getCacheIssues(); assert(#e==1 and e[1].engine=='DSP-DATA' and e[1].kind=='dirty-read' and e[1].pc==0 and e[1].cpu=='ARM11A' and e[1].owner=='ARM11A')"),
          "DSP diagnostic Lua fields incorrect");
    check(session.runString("emu:setCacheDiagnostics(false)"), "Could not disable DSP diagnostics");
    step(true, dspData, 0); lle.readData(0); empty();
    session.start(true);
}

static void testDmaCallbacks(ScriptSession& session) {
    session.resetScripts();
    session.start(true);
    auto& core = *session.core;
    const uint32_t code = 0x20030000, source = 0x20060000, dest = 0x20061000;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.arms[ARM11A].unhalt(0xFF);
    core.cp15.writeReg(ARM11A, 1, 0, 0, 0);
    core.memory.write<uint32_t>(ARM11A, code, 0xEAFFFFFE);
    core.arms[ARM11A].debugWriteRegister("cpsr", 0xD3);
    core.arms[ARM11A].debugWriteRegister("pc", code);
    check(!core.dmaAccess, "DMA trace was enabled without listeners");
    check(session.runString("dmaEvents = {}; dmaId = callbacks:add('dma', function(e) table.insert(dmaEvents, e) end)"),
          "Could not register DMA callback");
    check(bool(core.dmaAccess), "DMA registration did not enable hook");
    auto transfer = [&](unsigned channel, bool fill) {
        auto& dma = core.ndma;
        dma.writeSad(channel, UINT32_MAX, source);
        dma.writeDad(channel, UINT32_MAX, dest);
        dma.writeWcnt(channel, UINT32_MAX, 2);
        dma.writeFdata(channel, UINT32_MAX, 0x12345678);
        dma.writeCnt(channel, UINT32_MAX, BIT(31) | BIT(28) | (fill ? 3 << 13 : 0));
        dma.update();
    };
    for (unsigned channel = 0; channel < 8; ++channel) for (bool fill : {false, true}) {
        core.memory.write<uint32_t>(ARM9, source, 0x11223344);
        core.memory.write<uint32_t>(ARM9, source + 4, 0x55667788);
        check(session.runString("dmaEvents = {}"), "Could not clear DMA event fixture");
        transfer(channel, fill);
        check(session.runString("assert(#dmaEvents == 0)"), "DMA callback ran inside transfer");
        check(session.advance(ARM11A) == "step", "DMA callback drain failed");
        std::string assertions = "assert(#dmaEvents == " + std::to_string(fill ? 2 : 4) + "); "
            "for i,e in ipairs(dmaEvents) do assert(e.engine == 'NDMA' and e.bus == 'ARM9' and e.channel == " +
            std::to_string(channel) + " and e.width == 4 and type(e.cycle) == 'number' "
            "and e.axiProt == nil and e.axiCache == nil); end; ";
        assertions += fill ?
            "assert(dmaEvents[1].accessType == 1 and dmaEvents[1].address == 0x20061000 and dmaEvents[1].value == 0x12345678); "
            "assert(dmaEvents[2].address == 0x20061004)" :
            "for i=1,4 do local e=dmaEvents[i]; assert(e.accessType == (i%2 == 1 and 2 or 1)); "
            "assert(e.address == (i%2 == 1 and 0x20060000 or 0x20061000) + (i>2 and 4 or 0)); "
            "assert(e.value == (i>2 and 0x55667788 or 0x11223344)); end";
        check(session.runString(assertions), "DMA Lua event fields/order incorrect");
    }
    check(session.runString("callbacks:remove(dmaId); count=0; dmaId=callbacks:add('dma', function(e) count=count+1; callbacks:remove(dmaId) end)"),
          "Could not register removing DMA callback");
    transfer(0, false);
    session.advance(ARM11A);
    check(session.runString("assert(count == 1)"), "Removed DMA callback was called again");
    check(!core.dmaAccess, "Last DMA listener removal left hook enabled");
    check(session.runString("dmaId=callbacks:add('dma', function(e) error('dma callback fixture') end)"), "Could not register failing DMA callback");
    transfer(0, false);
    try { session.advance(ARM11A); } catch (const std::exception&) {}
    check(!core.dmaAccess, "Failed DMA callback remained registered");
    session.resetScripts();
    check(session.runString("dmaId=callbacks:add('dma', function(e) end)"), "Could not register overflow callback");
    for (unsigned n = 0; n <= 65536; ++n) core.dmaAccess({"NDMA", 0, ARM9, source, n, 4, false, core.currentCycle()});
    bool overflow = false;
    try { session.advance(ARM11A); } catch (const std::exception& e) { overflow = std::string(e.what()).find("DMA trace exceeded") != std::string::npos; }
    check(overflow, "DMA trace overflow was silently truncated");
    session.resetScripts();
    check(!core.dmaAccess, "Script reset did not disable DMA tracing");
    session.start(true);
}

static void testNdmaControl(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core;
    auto& dma = core.ndma;
    auto& mem = core.memory;
    const uint32_t source = 0x20060000, dest = 0x20061000;
    auto setup = [&](int ch, uint32_t src, uint32_t dst, uint32_t words, uint32_t total) {
        dma.writeCnt(ch, UINT32_MAX, 0);
        dma.writeSad(ch, UINT32_MAX, src);
        dma.writeDad(ch, UINT32_MAX, dst);
        dma.writeWcnt(ch, UINT32_MAX, words);
        dma.writeTcnt(ch, UINT32_MAX, total);
    };
    check(mem.read<uint32_t>(ARM9, 0x10002000) == 0, "NDMA global reset value incorrect");
    mem.write<uint32_t>(ARM9, 0x10002000, UINT32_MAX);
    check(mem.read<uint32_t>(ARM9, 0x10002000) == 0x800F0001, "NDMA global writable mask incorrect");
    mem.write<uint8_t>(ARM9, 0x10002000, 0);
    check(mem.read<uint32_t>(ARM9, 0x10002000) == 0x800F0000, "NDMA byte write changed unrelated control bits");
    mem.write<uint32_t>(ARM9, 0x10002000, 0);
    const uint32_t immediate = BIT(31) | BIT(30) | BIT(28);
    for (int ch = 0; ch < 8; ++ch) {
        for (unsigned srcMode = 0; srcMode < 4; ++srcMode)
        for (unsigned dstMode = 0; dstMode < 3; ++dstMode) {
            for (unsigned n = 0; n < 16; ++n) {
                mem.write<uint32_t>(ARM9, source + 4*n, 0x12340000 + n);
                mem.write<uint32_t>(ARM9, dest + 4*n, 0xCCCCCCCC);
            }
            setup(ch, source + 16, dest + 16, 3, 7);
            dma.writeFdata(ch, UINT32_MAX, 0xA1B2C3D4);
            core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
            dma.writeCnt(ch, UINT32_MAX, immediate | (srcMode << 13) | (dstMode << 10));
            dma.update();
            int srcStep = srcMode == 0 ? 1 : srcMode == 1 ? -1 : 0;
            int dstStep = dstMode == 0 ? 1 : dstMode == 1 ? -1 : 0;
            for (int n = 0; n < 3; ++n) {
                int word = dstMode == 2 ? 2 : n;
                uint32_t expected = srcMode == 3 ? 0xA1B2C3D4 : 0x12340004 + word * srcStep;
                check(mem.read<uint32_t>(ARM9, dest + 16 + n * dstStep * 4) == expected,
                      "NDMA address/fill mode payload mismatch");
            }
            check(!(dma.readCnt(ch) & BIT(31)) && dma.readTcnt(ch) == 7 &&
                  (core.interrupts.readIrqIf() & BIT(ch)), "NDMA immediate completion/IRQ mismatch");
            mem.write<uint8_t>(ARM9, 0x10002000, 1);
            uint32_t regs = 0x10002004 + ch * 0x1C;
            check(mem.read<uint32_t>(ARM9, regs) == source + 16 + 12 * srcStep &&
                  mem.read<uint32_t>(ARM9, regs + 4) == dest + 16 + 12 * dstStep &&
                  mem.read<uint32_t>(ARM9, regs + 8) == 7 &&
                  mem.read<uint32_t>(ARM9, regs + 12) == 0, "NDMA current immediate state incorrect");
            mem.write<uint8_t>(ARM9, 0x10002000, 0);
            check(dma.readSad(ch) == source + 16 && dma.readDad(ch) == dest + 16 &&
                  dma.readWcnt(ch) == 3 && dma.readTcnt(ch) == 7, "NDMA transfer overwrote programmed registers");

        }
        setup(ch, source, dest, 1, 1);
        mem.write<uint32_t>(ARM9, dest, 0xCCCCCCCC);
        core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
        dma.writeCnt(ch, UINT32_MAX, immediate);
        dma.writeCnt(ch, BIT(31), 0); // Cancel after scheduling, before execution.
        dma.update();
        check(mem.read<uint32_t>(ARM9, dest) == 0xCCCCCCCC &&
              !(core.interrupts.readIrqIf() & BIT(ch)), "Disabled NDMA channel still transferred or interrupted");
    }
    for (int ch = 0; ch < 8; ++ch) {
        for (uint32_t reload : {0U, BIT(12), BIT(15), BIT(12) | BIT(15)}) {
            setup(ch, source, dest, 3, 5);
            uint32_t control = BIT(31) | BIT(30) | (6 << 24) | reload;
            dma.writeCnt(ch, UINT32_MAX, control);
            mem.write<uint8_t>(ARM9, 0x10002000, 1);
            check(dma.readTcnt(ch) == 5 && dma.readWcnt(ch) == 3,
                  "NDMA enable did not load internal counts");
            core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
            dma.setDrq(6); dma.update(); dma.clearDrq(6);
            check(dma.readTcnt(ch) == 2 && dma.readWcnt(ch) == 0 &&
                  (dma.readCnt(ch) & BIT(31)) && !(core.interrupts.readIrqIf() & BIT(ch)),
                  "NDMA finite block count/completion incorrect");
            check(dma.readSad(ch) == source + ((reload & BIT(15)) ? 0 : 12) &&
                  dma.readDad(ch) == dest + ((reload & BIT(12)) ? 0 : 12),
                  "NDMA block address reload incorrect");
            dma.setDrq(6); dma.update(); dma.clearDrq(6);
            check(dma.readTcnt(ch) == 0 && dma.readWcnt(ch) == 1 &&
                  !(dma.readCnt(ch) & BIT(31)) && (core.interrupts.readIrqIf() & BIT(ch)),
                  "NDMA short final block count/completion incorrect");
            mem.write<uint8_t>(ARM9, 0x10002000, 0);
            check(dma.readTcnt(ch) == 5 && dma.readWcnt(ch) == 3,
                  "NDMA finite transfer lost programmed counts");
            // Re-enabling without rewriting counts starts the original transfer.
            dma.writeCnt(ch, UINT32_MAX, control);
            mem.write<uint8_t>(ARM9, 0x10002000, 1);
            check(dma.readTcnt(ch) == 5 && dma.readWcnt(ch) == 3 && dma.readSad(ch) == source,
                  "NDMA restart reused exhausted internal state");
            dma.writeCnt(ch, BIT(31), 0);
            mem.write<uint8_t>(ARM9, 0x10002000, 0);
        }
        setup(ch, source, dest, 1, 0);
        dma.writeCnt(ch, UINT32_MAX, BIT(31) | (6 << 24));
        dma.setDrq(6); dma.update(); dma.clearDrq(6);
        mem.write<uint8_t>(ARM9, 0x10002000, 1);
        check(dma.readTcnt(ch) == 0x0FFFFFFF && (dma.readCnt(ch) & BIT(31)),
              "NDMA zero total did not encode the maximum transfer size");
        dma.writeCnt(ch, BIT(31), 0);
        mem.write<uint8_t>(ARM9, 0x10002000, 0);
    }
    // A DMA write to another channel's CNT schedules work during update().
    // It must survive the end of the current batch and execute exactly once.
    setup(0, source + 4, dest + 4, 1, 1);
    setup(1, source, 0x1000201C, 1, 1); // Channel 0 CNT (already visited).
    mem.write<uint32_t>(ARM9, source, immediate);
    mem.write<uint32_t>(ARM9, source + 4, 0xDEADBEEF);
    mem.write<uint32_t>(ARM9, dest + 4, 0xCCCCCCCC);
    dma.writeCnt(1, UINT32_MAX, immediate);
    dma.update();
    check(dma.readCnt(0) & BIT(31), "NDMA chained channel was not enabled");
    dma.update();
    check(mem.read<uint32_t>(ARM9, dest + 4) == 0xDEADBEEF && !(dma.readCnt(0) & BIT(31)),
          "NDMA discarded a request raised during a transfer");
    mem.write<uint32_t>(ARM9, dest + 4, 0xCCCCCCCC);
    dma.update();
    check(mem.read<uint32_t>(ARM9, dest + 4) == 0xCCCCCCCC, "NDMA repeated a completed chained request");
    session.start(true); // Discard scheduler events from direct update calls.
}
static void testNdmaRequests(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core;
    auto& dma = core.ndma;
    auto& mem = core.memory;
    const uint32_t source = 0x20060000, dest = 0x20061000;
    // Producer/consumer IDs from 3dbrew's device-to-device startup table.
    const unsigned pairs[][2] = {
        {4,8}, {5,8}, {9,4}, {9,5}, {4,10}, {5,10}, {11,4}, {11,5},
        {6,8}, {7,8}, {9,6}, {9,7}, {6,10}, {7,10}, {11,6}, {11,7}, {9,10}, {11,8}
    };
    auto clearRequests = [&]() {
        for (unsigned type = 0; type < 16; ++type) dma.clearDrq(type);
    };
    auto prepare = [&](int ch) {
        uint32_t regs = 0x10002004 + ch * 0x1C;
        mem.write<uint32_t>(ARM9, regs + 24, 0);
        mem.write<uint32_t>(ARM9, regs, source);
        mem.write<uint32_t>(ARM9, regs + 4, dest);
        mem.write<uint32_t>(ARM9, regs + 8, 1);
        mem.write<uint32_t>(ARM9, regs + 12, 1);
        mem.write<uint32_t>(ARM9, source, 0xDEADBEEF);
        mem.write<uint32_t>(ARM9, dest, 0xCCCCCCCC);
        core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
    };
    auto enable = [&](int ch, unsigned sub) {
        mem.write<uint32_t>(ARM9, 0x1000201C + ch * 0x1C, BIT(31) | BIT(30) | (15 << 24) | sub);
    };
    auto waiting = [&](int ch) {
        check(mem.read<uint32_t>(ARM9, dest) == 0xCCCCCCCC && (dma.readCnt(ch) & BIT(31)) &&
              !(core.interrupts.readIrqIf() & BIT(ch)), "NDMA transferred without both peripheral requests");
    };
    auto completed = [&](int ch) {
        check(mem.read<uint32_t>(ARM9, dest) == 0xDEADBEEF && !(dma.readCnt(ch) & BIT(31)) &&
              (core.interrupts.readIrqIf() & BIT(ch)), "NDMA paired requests did not complete transfer");
    };
    for (unsigned sub = 0; sub < 18; ++sub)
    for (int ch = 0; ch < 8; ++ch)
    for (unsigned order = 0; order < 2; ++order) {
        unsigned first = pairs[sub][order], second = pairs[sub][order ^ 1];
        clearRequests(); prepare(ch); enable(ch, sub);
        for (unsigned type = 4; type <= 12; ++type)
            if (type != first && type != second) dma.setDrq(type);
        dma.update(); waiting(ch); // Unrelated requests do not satisfy the pair.
        dma.setDrq(first); dma.update(); waiting(ch);
        dma.clearDrq(first);
        dma.setDrq(second); dma.update(); waiting(ch);
        dma.setDrq(first);
        dma.clearDrq(second); // Withdraw readiness after queuing, before execution.
        dma.update(); waiting(ch);
        dma.setDrq(second); dma.update(); completed(ch);
        // Requests that predate enabling don't start the channel; the next event does.
        prepare(ch); enable(ch, sub); dma.update(); waiting(ch);
        dma.setDrq(first); dma.update(); completed(ch);
    }
    // Undocumented sub-modes cannot bypass pair gating through startup ID15.
    for (unsigned sub = 18; sub < 32; ++sub) {
        clearRequests(); prepare(0); enable(0, sub);
        for (unsigned type = 4; type <= 15; ++type) dma.setDrq(type);
        dma.update(); waiting(0);
        dma.writeCnt(0, BIT(31), 0);
    }
    // Ordinary FIFO modes use the same readiness checks, without pairing.
    for (unsigned type = 4; type <= 12; ++type) {
        clearRequests(); prepare(0);
        dma.setDrq(type);
        dma.writeCnt(0, UINT32_MAX, BIT(31) | BIT(30) | (type << 24));
        dma.update(); waiting(0); // Process9 enables channels while requests are active.
        dma.setDrq(type); dma.clearDrq(type); dma.update(); waiting(0);
        dma.setDrq(type); dma.update(); completed(0);
    }
    session.start(true);
}
static void testNdmaTimers(ScriptSession& session) {
    auto prepareCpu = [&]() {
        auto& core = *session.core;
        for (int id = 0; id < MAX_CPUS; ++id) core.arms[id].halt(0xFF);
        core.arms[ARM11A].unhalt(0xFF);
        core.memory.write<uint32_t>(ARM11A, 0x20030000, 0xEAFFFFFE); // b .
        core.arms[ARM11A].debugWriteRegister("cpsr", 0xD3);
        core.arms[ARM11A].debugWriteRegister("pc", 0x20030000);
    };
    auto pump = [&](unsigned cycles) {
        uint64_t end = session.core->currentCycle() + cycles;
        for (unsigned steps = 0; session.core->currentCycle() < end; ++steps) {
            check(steps < cycles + 32, "Timer test failed to advance master cycles");
            check(session.advance(ARM11A) == "step", "Timer test CPU did not step");
        }
    };
    auto prepareDma = [&](unsigned timer, unsigned words) {
        auto& core = *session.core;
        auto& dma = core.ndma;
        dma.writeCnt(timer, UINT32_MAX, 0);
        dma.writeSad(timer, UINT32_MAX, 0x20060000);
        dma.writeDad(timer, UINT32_MAX, 0x20061000 + timer * 0x100);
        dma.writeTcnt(timer, UINT32_MAX, words);
        dma.writeWcnt(timer, UINT32_MAX, 1);
        for (unsigned n = 0; n < 4; ++n) {
            core.memory.write<uint32_t>(ARM9, 0x20060000 + n*4, 0xABCD0000 + n);
            core.memory.write<uint32_t>(ARM9, 0x20061000 + timer*0x100 + n*4, 0xCCCCCCCC);
        }
        dma.writeCnt(timer, UINT32_MAX, BIT(31) | BIT(30) | (timer << 24));
    };
    for (unsigned timer = 0; timer < 4; ++timer)
    for (bool irq : {false, true}) {
        session.start(true); prepareCpu();
        auto& core = *session.core;
        for (unsigned i = 0; i < 4; ++i) prepareDma(i, 3);
        core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
        core.timers.writeTmCntL(timer, 0xFFFF, 0xFFFC);
        core.timers.writeTmCntH(timer, 0xFFFF, 0x80 | (irq ? 0x40 : 0));
        pump(80);
        for (unsigned i = 0; i < 4; ++i) {
            check(bool(core.ndma.readCnt(i) & BIT(31)) == (i != timer), "Timer overflow started the wrong NDMA channel");
            for (unsigned n = 0; n < 4; ++n)
                check(core.memory.read<uint32_t>(ARM9, 0x20061000 + i*0x100 + n*4) ==
                      (i == timer && n < 3 ? 0xABCD0000 + n : 0xCCCCCCCC), "Timer-paced NDMA payload/count incorrect");
        }
        check(bool(core.interrupts.readIrqIf() & BIT(timer + 8)) == irq &&
              (core.interrupts.readIrqIf() & BIT(timer)), "Timer and DMA IRQ enables were conflated");
        core.timers.writeTmCntH(timer, 0xFFFF, 0);
        prepareDma(timer, 3);
        pump(80);
        check(core.ndma.readCnt(timer) & BIT(31), "A stale timer event completed a restarted DMA");
        check(core.memory.read<uint32_t>(ARM9, 0x20061000 + timer*0x100) == 0xCCCCCCCC,
              "Stopped timer still requested DMA");
        core.timers.writeTmCntH(timer, 0xFFFF, 0x80);
        pump(80);
        check(!(core.ndma.readCnt(timer) & BIT(31)), "Restarted timer did not resume NDMA requests");
    }
    session.start(true); prepareCpu();
    auto& core = *session.core;
    for (unsigned i = 0; i < 4; ++i) {
        prepareDma(i, 2);
        core.timers.writeTmCntL(i, 0xFFFF, 0xFFFE);
        core.timers.writeTmCntH(i, 0xFFFF, i ? 0x84 : 0x80);
    }
    pump(160);
    for (unsigned i = 0; i < 4; ++i) {
        check(!(core.ndma.readCnt(i) & BIT(31)), "Cascaded timer did not request NDMA");
        core.timers.writeTmCntH(i, 0xFFFF, 0);
    }
    prepareDma(1, 1);
    core.timers.writeTmCntL(1, 0xFFFF, 0xFFF0);
    core.timers.writeTmCntH(1, 0xFFFF, 0x80);
    core.timers.writeTmCntH(1, 0xFFFF, 0x84); // Switch away from scheduled clock.
    pump(100);
    check(core.ndma.readCnt(1) & BIT(31), "Old scheduled overflow survived count-up switch");
    core.timers.writeTmCntH(1, 0xFFFF, 0x80); // Switch back without toggling enable.
    pump(100);
    check(!(core.ndma.readCnt(1) & BIT(31)), "Leaving count-up mode did not reschedule timer");
    core.timers.writeTmCntH(1, 0xFFFF, 0);
    core.timers.writeTmCntL(1, 0xFFFF, 0xFFFF);
    core.timers.writeTmCntH(1, 0xFFFF, 0x84);
    core.timers.writeTmCntH(1, 0xFFFF, 0x04); // Disabled but count-up selected.
    prepareDma(1, 1);
    core.timers.writeTmCntH(0, 0xFFFF, 0x80);
    pump(40);
    check(core.timers.readTmCntL(1) == 0xFFFF && (core.ndma.readCnt(1) & BIT(31)),
          "Disabled cascaded timer counted or requested DMA");
    session.start(true);
}
static void testCdmaRequestRouting(ScriptSession& session) {
    int originalSystem = session.systemType;
    bool originalTrap = session.trapUnknownRegisters;
    session.trapUnknownRegisters = true;
    for (int model : {1, 2}) {
        session.systemType = model; session.start(true);
        auto& mem = session.core->memory;
        check(mem.read<uint32_t>(ARM11A, 0x10140410) == 0, "DMA request selector did not reset");
        mem.write<uint32_t>(ARM11B, 0x10140410, UINT32_MAX);
        check(mem.read<uint32_t>(ARM11A, 0x10140410) == (model == 2 ? 0x3FFFFU : 0),
              "DMA request selector model/reserved-bit mask incorrect");
        if (model == 1) continue;
        mem.write<uint8_t>(ARM11A, 0x10140411, 0x5A);
        mem.write<uint8_t>(ARM11B, 0x10140412, 0xA5);
        mem.write<uint8_t>(ARM11A, 0x10140413, 0xFF);
        check(mem.read<uint32_t>(ARM11B, 0x10140410) == 0x15AFF, "DMA selector byte lanes incorrect");
        mem.write<uint16_t>(ARM11A, 0x10140410, 0x1234);
        mem.write<uint16_t>(ARM11B, 0x10140412, 0xFFFF);
        for (unsigned cpu = 0; cpu < 4; ++cpu)
            check(mem.read<uint32_t>(CpuId(cpu), 0x10140410) == 0x31234 &&
                  mem.read<uint8_t>(CpuId(cpu), 0x10140412) == 3 &&
                  mem.read<uint16_t>(CpuId(cpu), 0x10140412) == 3,
                  "DMA selector was not shared or partial read masks incorrect");
    }
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory;
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
    core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
    const uint32_t source = 0x20060000, dest = 0x20061000;
    auto debug = [&](unsigned engine, unsigned op, unsigned arg, uint32_t imm, int channel = -1) {
        auto& dma = core.cdmas[engine];
        dma.writeDbginst0(UINT32_MAX, (op << 16) | (arg << 24) |
            (channel < 0 ? 0 : (unsigned(channel) << 8) | 1));
        dma.writeDbginst1(UINT32_MAX, imm); dma.writeDbgcmd(UINT32_MAX, 0); dma.update(); dma.update();
    };
    auto launch = [&](unsigned engine, unsigned peripheral) {
        uint32_t pc = 0x20050000 + engine * 0x1000, cursor = pc;
        auto byte = [&](uint8_t b) { mem.write<uint8_t>(ARM11A, cursor++, b); };
        auto mov = [&](unsigned reg, uint32_t v) { byte(0xBC); byte(reg); for (unsigned n = 0; n < 32; n += 8) byte(v >> n); };
        mov(0, source + engine * 0x100);
        mov(1, BIT(9) | BIT(23) | 1 | (2 << 1) | (2 << 4) | BIT(14) | (2 << 15) | (2 << 18));
        mov(2, dest + engine * 0x100);
        byte(0x31); byte(peripheral << 3); // Peripheral-controlled type and last.
        byte(5); byte(9); byte(7); byte(0xB); // Conditional single/burst copies.
        byte(0x28); byte(6); byte(0); // LPFE: only the last request ends the loop.
        debug(engine, 0xA2, 0, pc);
    };
    auto inputs = [&](unsigned peripheral, bool high, bool burst) {
        for (unsigned engine = 0; engine < 2; ++engine)
            if (high) core.cdmas[engine].setDrq(peripheral, burst, true);
            else core.cdmas[engine].clearDrq(peripheral);
    };
    auto initialize = [&](unsigned peripheral) {
        inputs(peripheral, false, false);
        for (unsigned engine = 0; engine < 2; ++engine) {
            debug(engine, 1, 0, 0, 0);
            for (unsigned n = 0; n < 16; n += 4) {
                mem.write<uint32_t>(ARM11A, source + engine * 0x100 + n, 0x11220000 | (engine << 12) | n);
                mem.write<uint32_t>(ARM11A, dest + engine * 0x100 + n, 0xDEADBEEF);
            }
        }
    };
    auto verify = [&](unsigned engine, bool completed, bool burst) {
        auto& dma = core.cdmas[engine]; unsigned bytes = burst ? 12 : 4;
        check((dma.readCsr(0) & 15) == (completed ? 0U : 7U) && !dma.readFsrc(),
              "DMA request reached the wrong engine or lost its last flag");
        for (unsigned n = 0; n < 16; n += 4)
            check(mem.read<uint32_t>(ARM11A, dest + engine * 0x100 + n) ==
                  (completed && n < bytes ? 0x11220000U | (engine << 12) | n : 0xDEADBEEF),
                  "DMA request routing/type changed the payload or overran its destination");
    };
    for (unsigned peripheral = 0; peripheral < 18; ++peripheral)
    for (unsigned target = 0; target < 2; ++target) for (bool burst : {false, true}) {
        initialize(peripheral);
        mem.write<uint32_t>(ARM11A, 0x10140410, target ? BIT(peripheral) : 0);
        launch(0, peripheral); launch(1, peripheral);
        inputs(peripheral, true, burst);
        core.cdmas[0].update(); core.cdmas[1].update();
        verify(target, true, burst); verify(target ^ 1, false, burst);
        // The producer stays high. Changing just its byte lane must make the
        // other engine ready, without restarting or repeating the first copy.
        mem.write<uint8_t>(ARM11B, 0x10140410 + peripheral / 8, target ? 0 : BIT(peripheral & 7));
        core.cdmas[0].update(); core.cdmas[1].update();
        verify(0, true, burst); verify(1, true, burst);
        initialize(peripheral);
        mem.write<uint32_t>(ARM11A, 0x10140410, target ? BIT(peripheral) : 0);
        launch(0, peripheral); launch(1, peripheral);
        inputs(peripheral, true, burst); // Schedules the initially selected engine.
        mem.write<uint32_t>(ARM11B, 0x10140410, target ? 0 : BIT(peripheral));
        core.cdmas[target].update(); core.cdmas[target ^ 1].update();
        verify(target, false, burst); verify(target ^ 1, true, burst);
        inputs(peripheral, false, burst);
        mem.write<uint32_t>(ARM11A, 0x10140410, target ? BIT(peripheral) : 0);
        core.cdmas[target].update();
        verify(target, false, burst); // Rerouting alone cannot invent readiness.
        inputs(peripheral, true, burst); core.cdmas[target].update();
        verify(target, true, burst);
        inputs(peripheral, false, burst);
    }
    for (unsigned peripheral = 18; peripheral < 32; ++peripheral) for (uint32_t selection : {0U, UINT32_MAX}) {
        initialize(peripheral);
        mem.write<uint32_t>(ARM11A, 0x10140410, selection);
        launch(1, peripheral); inputs(peripheral, true, true); core.cdmas[1].update();
        verify(1, true, true); inputs(peripheral, false, true);
    }
    for (unsigned target = 0; target < 2; ++target) {
        initialize(6); mem.write<uint32_t>(ARM11A, 0x10140410, target ? BIT(6) : 0);
        launch(0, 6); launch(1, 6); inputs(6, true, true);
        bool changed = false;
        core.dmaAccess = [&](const DmaAccess&) {
            if (changed) return;
            changed = true;
            mem.write<uint32_t>(ARM11B, 0x10140410, target ? 0 : BIT(6)); inputs(6, false, true);
        };
        core.cdmas[target].update(); core.cdmas[target ^ 1].update(); core.dmaAccess = {};
        check(changed, "DMA route-change fixture did not transfer");
        verify(target, true, true); verify(target ^ 1, false, true);
    }
    session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem; session.start(true);
}

static void testY2rDmaRouting(ScriptSession& session) {
    // Assembled from fixtures/dma_route.s. The ARM guest writes the request
    // selector, waits for its pixel, then records the other engine and buffer.
    const uint32_t guest[] = {
        0xE5854000,0xE5980000,0xE1500003,0x1AFFFFFC,0xE5870000,0xE5961000,
        0xE5871004,0xE59A1000,0xE5871008,0xE587B00C,0xEAFFFFFE
    };
    int originalSystem = session.systemType;
    bool originalTrap = session.trapUnknownRegisters;
    session.systemType = 2; session.trapUnknownRegisters = true;
    for (unsigned target = 0; target < 2; ++target) {
        session.start(true); auto& core = *session.core; auto& mem = core.memory;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
        core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
        const uint32_t code = 0x20070000, record = 0x20072000;
        auto& cpu = core.arms[ARM11A]; core.cp15.writeReg(ARM11A, 1, 0, 0, 0);
        for (unsigned n = 0; n < sizeof(guest) / 4; ++n) mem.write<uint32_t>(ARM11A, code + n * 4, guest[n]);
        for (unsigned n = 0; n < 16; n += 4) mem.write<uint32_t>(ARM11A, record + n, 0);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("pc", code);
        cpu.debugWriteRegister("r3", 0x0A0A0A7F); cpu.debugWriteRegister("r4", target ? BIT(10) : 0);
        cpu.debugWriteRegister("r5", 0x10140410); cpu.debugWriteRegister("r6", target ? 0x10200100 : 0x10206100);
        cpu.debugWriteRegister("r7", record); cpu.debugWriteRegister("r8", 0x20061000 + target * 0x100);
        cpu.debugWriteRegister("r10", 0x20061000 + (target ^ 1) * 0x100); cpu.debugWriteRegister("r11", 0x524F5554);
        cpu.unhalt(0xFF);
        check(session.advance(ARM11A) == "step" && mem.read<uint32_t>(ARM11A, 0x10140410) == (target ? BIT(10) : 0),
              "Guest ARM store did not program the DMA request selector");
        for (unsigned engine = 0; engine < 2; ++engine) {
            uint32_t pc = 0x20050000 + engine * 0x100, cursor = pc;
            auto byte = [&](uint8_t b) { mem.write<uint8_t>(ARM11A, cursor++, b); };
            auto mov = [&](unsigned reg, uint32_t v) { byte(0xBC); byte(reg); for (unsigned n = 0; n < 32; n += 8) byte(v >> n); };
            mov(0, 0x10302200); mov(1, BIT(9) | BIT(23) | (2 << 1) | BIT(14) | (2 << 15));
            mov(2, 0x20061000 + engine * 0x100);
            byte(0x32); byte(10 << 3); byte(4); byte(8); byte(0);
            mem.write<uint32_t>(ARM11A, 0x20061000 + engine * 0x100, 0xDEADBEEF);
            auto& dma = core.cdmas[engine];
            dma.writeDbginst0(UINT32_MAX, 0xA2 << 16); dma.writeDbginst1(UINT32_MAX, pc);
            dma.writeDbgcmd(UINT32_MAX, 0); dma.update(); dma.update();
            check((dma.readCsr(0) & 15) == 7, "Y2R route fixture did not wait");
        }
        std::vector<DmaAccess> trace;
        core.dmaAccess = [&](const DmaAccess& a) { trace.push_back(a); };
        auto& y = core.y2rs[0];
        y.writeWidth(0xFFFF, 8); y.writeHeight(0xFFFF, 1); y.writeMultiplyY(0xFFFF, 256); y.writeAlpha(0xFFFF, 0x7F);
        y.writeCnt(UINT32_MAX, BIT(31) | BIT(23) | 4);
        for (unsigned n = 0; n < 4; ++n)
            y.writeInputYuyv(UINT32_MAX, (10 + n * 40) | (99U << 8) | ((30 + n * 40) << 16) | (199U << 24));
        y.update(); core.cdmas[0].update(); core.cdmas[1].update();
        check(trace.size() == 2 && trace[0].engine == std::string(target ? "CDMA1" : "CDMA0") &&
              trace[0].address == 0x10302200 && trace[0].value == 0x0A0A0A7F && !trace[0].write &&
              trace[1].address == 0x20061000 + target * 0x100 && trace[1].write &&
              (core.cdmas[target ^ 1].readCsr(0) & 15) == 7 &&
              mem.read<uint32_t>(ARM11A, 0x20061000 + (target ^ 1) * 0x100) == 0xDEADBEEF,
              "Y2R physical request was duplicated across DMA engines");
        for (unsigned step = 0; step < 1000 && mem.read<uint32_t>(ARM11A, record + 12) != 0x524F5554; ++step)
            check(session.advance(ARM11A) == "step", "DMA routing guest did not advance");
        const uint32_t expected[] = {0x0A0A0A7F, 0x002040A7, 0xDEADBEEF, 0x524F5554};
        for (unsigned n = 0; n < 4; ++n)
            check(mem.read<uint32_t>(ARM11A, record + n * 4) == expected[n], "DMA routing guest record incorrect");
        core.dmaAccess = [&](const DmaAccess& a) { trace.push_back(a); };
        // The remaining Y2R pixels keep the producer ready. No extra Y2R
        // update is required to deliver its high request to the new target.
        mem.write<uint16_t>(ARM11B, 0x10140410, target ? 0 : BIT(10));
        core.cdmas[0].update(); core.cdmas[1].update();
        check(trace.size() == 4 && trace[2].engine == std::string(target ? "CDMA0" : "CDMA1") &&
              trace[2].address == 0x10302200 && trace[2].value == 0x1E1E1E7F && !trace[2].write &&
              trace[3].address == 0x20061000 + (target ^ 1) * 0x100 && trace[3].write &&
              mem.read<uint32_t>(ARM11A, 0x20061000 + target * 0x100) == 0x0A0A0A7F &&
              mem.read<uint32_t>(ARM11A, 0x20061000 + (target ^ 1) * 0x100) == 0x1E1E1E7F,
              "Y2R request rerouting lost/duplicated FIFO data or did not wake the waiting engine");
        core.dmaAccess = {};
    }
    session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem; session.start(true);
}

static void testCdmaConfiguration(ScriptSession& session) {
    int originalSystem = session.systemType;
    bool originalTrap = session.trapUnknownRegisters;
    session.systemType = 2; session.trapUnknownRegisters = true; session.start(true);
    auto& core = *session.core;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
    core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
    auto& mem = core.memory;
    const uint32_t bases[] = {0x10200000,0x10206000,0x1000C000};
    // GBATEK's console-observed CR0 words, independent of readCr0().
    const uint32_t expected[] = {0x001F1075,0x003FF075,0x00167035};
    for (CdmaId engine : {CDMA0,CDMA1,XDMA}) {
        auto& dma = core.cdmas[engine];
        CpuId cpu = engine == XDMA ? ARM9 : ARM11A;
        uint32_t base = bases[engine];
        check(mem.read<uint32_t>(cpu, base+0xE00) == expected[engine], "DMA CR0 differs from platform configuration");
        for (unsigned b=0; b<4; ++b)
            check(mem.read<uint8_t>(cpu, base+0xE00+b) == uint8_t(expected[engine] >> (b*8)),
                  "DMA CR0 byte lanes incorrect");
        for (unsigned h=0; h<2; ++h)
            check(mem.read<uint16_t>(cpu, base+0xE00+h*2) == uint16_t(expected[engine] >> (h*16)),
                  "DMA CR0 halfword lanes incorrect");
        check(mem.read<uint32_t>(cpu, base) == BIT(9), "DMA manager reset security differs from boot tie-off");
        unsigned channels = ((expected[engine] >> 4) & 7) + 1;
        auto debug = [&](unsigned op, unsigned arg, uint32_t imm, int channel = -1) {
            dma.writeDbginst0(UINT32_MAX, (op<<16) | (arg<<24) |
                (channel < 0 ? 0 : (unsigned(channel)<<8) | 1));
            dma.writeDbginst1(UINT32_MAX, imm); dma.writeDbgcmd(UINT32_MAX, 0);
            dma.update(); dma.update();
        };
        for (unsigned channel=0; channel<channels; ++channel) {
            uint32_t pc = 0x20050000 + channel*0x100;
            unsigned peripheral = (engine == XDMA ? 4 : 6) + channel;
            mem.write<uint8_t>(cpu,pc,0x30); mem.write<uint8_t>(cpu,pc+1,peripheral<<3);
            mem.write<uint8_t>(cpu,pc+2,0);
            debug(0xA2,channel,pc);
            check(dma.readFtr(8) == 0 && !dma.readFsrd(), "Legal non-secure DMAGO faulted");
        }
        for (unsigned channel=0; channel<channels; ++channel) {
            unsigned peripheral = (engine == XDMA ? 4 : 6) + channel;
            check(mem.read<uint32_t>(cpu,base+0x100+channel*8) == (BIT(21) | (peripheral<<4) | 7),
                  "DMA CSR register aliases another channel or lost non-secure state");
            check(mem.read<uint32_t>(cpu,base+0x104+channel*8) == 0x20050002+channel*0x100,
                  "DMA CPC register aliases another channel");
        }
        for (unsigned channel=0; channel<channels; ++channel) debug(1,0,0,channel);
        debug(1,0,0);
        check(mem.read<uint32_t>(cpu,base) == BIT(9), "DMA manager kill altered boot security");
    }
    session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem; session.start(true);
}

static void testCdmaInterruptLines(ScriptSession& session) {
    int originalSystem = session.systemType;
    bool originalTrap = session.trapUnknownRegisters;
    session.systemType = 2; session.trapUnknownRegisters = true;
    for (CdmaId engine : {CDMA0, CDMA1}) {
        session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& dma = core.cdmas[engine];
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
        core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
        const uint32_t base = engine == CDMA0 ? 0x10200000 : 0x10206000;
        const unsigned events = engine == CDMA0 ? 16 : 32, fault = engine == CDMA0 ? 0x39 : 0x3B;
        const uint32_t eventMask = engine == CDMA0 ? 0xFFFF : UINT32_MAX;
        const uint32_t lineMask = engine == CDMA0 ? 0x03FF0000 : 0x0C000000;
        auto debug = [&](unsigned op, unsigned operand, int channel = -1) {
            mem.write<uint32_t>(ARM11A, base + 0xD08, (op << 16) | (operand << 24) |
                (channel < 0 ? 0 : (unsigned(channel) << 8) | 1));
            mem.write<uint32_t>(ARM11A, base + 0xD04, 0);
            dma.update();
        };
        auto clear = [&](uint32_t bits) { mem.write<uint32_t>(ARM11A, base + 0x2C, bits); };
        auto configure = [&](CpuId owner, unsigned type, bool edge) {
            mem.write<uint8_t>(owner, 0x17E01800 + type, BIT(owner));
            unsigned shift = (type & 15) * 2;
            uint32_t address = 0x17E01C00 + (type / 16) * 4;
            uint32_t value = mem.read<uint32_t>(owner, address);
            mem.write<uint32_t>(owner, address, (value & ~(3U << shift)) | ((edge ? 3U : 1U) << shift));
        };
        auto line = [&](CpuId owner) { return mem.read<uint32_t>(owner, 0x17E01D04) & lineMask; };
        auto ack = [&](CpuId owner) { return mem.read<uint32_t>(owner, 0x17E0010C); };
        auto eoi = [&](CpuId owner, unsigned type) { mem.write<uint32_t>(owner, 0x17E00110, type); };
        mem.write<uint32_t>(ARM11A, base + 0x20, eventMask);
        mem.write<uint32_t>(ARM11A, 0x17E01000, 1);
        for (unsigned owner = 0; owner < 4; ++owner) {
            CpuId cpu = CpuId(owner);
            mem.write<uint32_t>(cpu, 0x17E00100, 1);
            for (unsigned event = 0; event < events; ++event) {
                bool connected = engine == CDMA1 || event < 9;
                unsigned type = engine == CDMA0 ? 0x30 + event : 0x3A;
                uint32_t bit = BIT(type & 31), output = connected ? bit : 0;
                configure(cpu, type, false);
                mem.write<uint32_t>(cpu, 0x17E01184, UINT32_MAX);
                debug(0x34, event << 3);
                check(dma.readIntmis() == BIT(event) && dma.readIntEventRis() == BIT(event),
                      "DMA event interrupt status incorrect");
                for (unsigned peer = 0; peer < 4; ++peer)
                    check(line(CpuId(peer)) == output, "DMA event line routing/readback incorrect");
                check(mem.read<uint32_t>(cpu, 0x17E01204) == 0 && ack(cpu) == 0x3FF,
                      "Disabled GIC latched a level DMA request");
                mem.write<uint32_t>(cpu, 0x17E01104, bit);
                if (!connected) {
                    check(ack(cpu) == 0x3FF, "Unwired CDMA0 event reached the GIC");
                    clear(BIT(event)); continue;
                }
                for (unsigned peer = 0; peer < 4; ++peer)
                    if (peer != owner) check(ack(CpuId(peer)) == 0x3FF, "DMA IRQ reached an untargeted core");
                check(ack(cpu) == type && line(cpu) == bit, "DMA IRQ failed to acknowledge or line fell at IAR");
                debug(0x34, event << 3); // A second SEV while high is not another edge.
                check(!(mem.read<uint32_t>(cpu, 0x17E01204) & bit), "High DMA line generated Pending+Active");
                eoi(cpu, type);
                check(ack(cpu) == type, "EOI lost a DMA source that was still asserted");
                eoi(cpu, type);
                mem.write<uint32_t>(cpu, 0x17E01284, bit);
                check(ack(cpu) == type, "GIC pending-clear suppressed an asserted DMA source");
                clear(BIT(event));
                check(!line(cpu) && (mem.read<uint32_t>(cpu, 0x17E01304) & bit),
                      "DMA INTCLR failed to lower the line or changed GIC Active");
                eoi(cpu, type);
                check(ack(cpu) == 0x3FF && !dma.readIntmis() && !dma.readIntEventRis(),
                      "Cleared DMA interrupt reappeared after EOI");
                // Clearing the source before IAR removes only level pending;
                // a software-pended GIC request must remain independently.
                debug(0x34, event << 3);
                mem.write<uint32_t>(cpu, 0x17E01204, bit);
                clear(BIT(event));
                check(!line(cpu) && ack(cpu) == type, "DMA clear erased independent software pending");
                eoi(cpu, type);
                check(ack(cpu) == 0x3FF, "Software-pended DMA fixture leaked an IRQ");
                configure(cpu, type, true);
                debug(0x34, event << 3);
                check(ack(cpu) == type, "Edge-configured DMA input missed its rising edge");
                debug(0x34, event << 3);
                eoi(cpu, type);
                check(line(cpu) == bit && ack(cpu) == 0x3FF, "Repeated DMASEV fabricated another rising edge");
                clear(BIT(event)); debug(0x34, event << 3); clear(BIT(event));
                check(!line(cpu) && ack(cpu) == type, "Falling DMA input erased an edge-latched GIC request");
                eoi(cpu, type);
                check(ack(cpu) == 0x3FF, "DMA edge fixture leaked an IRQ");
            }
            // irq_abort is the OR of all faulting threads, independent of
            // event enables/INTCLR and of which thread DMAKILL stops first.
            mem.write<uint32_t>(cpu, 0x17E01184, UINT32_MAX);
            configure(cpu, fault, false);
            debug(0xFF, 0);
            uint32_t bit = BIT(fault & 31);
            check(line(cpu) == bit && ack(cpu) == 0x3FF, "DMA manager fault line missing while GIC disabled");
            mem.write<uint32_t>(cpu, 0x17E01104, bit);
            check(ack(cpu) == fault, "DMA abort was lost before GIC enable");
            for (int channel = 0; channel < 8; ++channel) debug(0xFF, 0, channel);
            check(dma.readFsrd() == 1 && dma.readFsrc() == 0xFF && line(cpu) == bit,
                  "DMA multi-thread fault aggregation incorrect");
            eoi(cpu, fault);
            check(ack(cpu) == fault, "EOI lost a held DMA abort");
            clear(eventMask);
            debug(1, 0);
            check(!dma.readFsrd() && line(cpu) == bit, "Manager DMAKILL cleared another channel's abort");
            for (int channel = 0; channel < 8; ++channel) {
                debug(1, 0, channel);
                check(line(cpu) == (channel < 7 ? bit : 0), "DMA abort line fell before the last fault was killed");
            }
            eoi(cpu, fault);
            check(ack(cpu) == 0x3FF && !dma.readFsrc(), "DMA abort survived all DMAKILLs");
            mem.write<uint32_t>(cpu, 0x17E00100, 0);
        }
        // All physical event outputs may be asserted at once. In particular,
        // clearing one CDMA1 event must not drop its shared line.
        mem.write<uint32_t>(ARM11A, 0x17E01184, UINT32_MAX);
        for (unsigned event = 0; event < events; ++event) debug(0x34, event << 3);
        check(line(ARM11A) == (engine == CDMA0 ? 0x01FF0000U : BIT(26)), "DMA simultaneous event outputs incorrect");
        for (unsigned event = 0; event < events; ++event) {
            mem.write<uint8_t>(ARM11B, base + 0x2C + event / 8, BIT(event & 7));
            uint32_t remaining = eventMask & ~uint32_t((uint64_t(1) << (event + 1)) - 1);
            check(dma.readIntmis() == remaining && dma.readIntEventRis() == remaining,
                  "DMA INTCLR byte lane cleared the wrong event");
            check(line(ARM11A) == (engine == CDMA0 ? (remaining & 0x1FF) << 16 : remaining ? BIT(26) : 0),
                  "DMA event output aggregation/partial acknowledgement incorrect");
        }
    }
    session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem; session.start(true);
    check(!(session.core->interrupts.readMpLine(1) & 0x0FFF0000), "DMA input levels survived core reset");
}

static void testCdmaGuestIrq(ScriptSession& session) {
    // Assembled from fixtures/dma_irq.s. The first handler EOIs without
    // clearing the source; the second clears INTCLR (or DMAKILLs the manager)
    // before EOI. Both return through SUBS PC,LR,#4 to the interrupted loop.
    const uint32_t entry[] = {0xE3A00000, 0xE321F053, 0xE5848D08, 0xE5840D04, 0xEAFFFFFE};
    const uint32_t handler[] = {
        0xE595000C, 0xE5860004, 0xE5961000, 0xE2811001, 0xE5861000,
        0xE3510001, 0x0A00000F, 0xE3570000, 0x0A000007, 0xE3A02801,
        0xE5842D08, 0xE3A02000, 0xE5842D04, 0xE5942D00, 0xE3120001,
        0x1AFFFFFC, 0xEA000000, 0xE584902C, 0xE59A2000, 0xE5862010,
        0xE5850010, 0xE586B014, 0xE25EF004, 0xE59A2000, 0xE5862008,
        0xE5850010, 0xE59A2000, 0xE586200C, 0xE25EF004
    };
    int originalSystem = session.systemType;
    bool originalTrap = session.trapUnknownRegisters;
    session.systemType = 2; session.trapUnknownRegisters = true;
    for (CdmaId engine : {CDMA0, CDMA1}) for (bool fault : {false, true})
    for (unsigned owner = 0; owner < 4; ++owner) {
        session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& irq = core.interrupts;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        irq.writeCfg11MpClkcnt(UINT32_MAX, 3); irq.halt(ARM11A); irq.halt(ARM11B);
        CpuId id = CpuId(owner); auto& cpu = core.arms[id];
        if (owner >= 2) irq.writeCfg11MpBootcnt(owner, 1);
        const uint32_t code = 0x20070000, result = 0x20072000;
        uint32_t base = engine == CDMA0 ? 0x10200000 : 0x10206000;
        unsigned event = engine == CDMA0 ? 8 : 31;
        unsigned type = engine == CDMA0 ? (fault ? 0x39 : 0x38) : (fault ? 0x3B : 0x3A);
        uint32_t bit = BIT(type & 31);
        for (unsigned n = 0; n < sizeof(entry) / 4; ++n) mem.write<uint32_t>(id, code + n * 4, entry[n]);
        for (unsigned n = 0; n < sizeof(handler) / 4; ++n) mem.write<uint32_t>(id, code + 0x100 + n * 4, handler[n]);
        for (unsigned n = 0; n < 24; n += 4) mem.write<uint32_t>(id, result + n, 0);
        // A minimal section table maps the low IRQ vector, the RAM containing
        // this guest and its table, the DMA engine and the MPCore registers.
        for (uint32_t address : {0U, 0x20000000U, 0x10200000U, 0x17E00000U})
            mem.write<uint32_t>(id, 0x20000000 + (address >> 18), (address ? address : 0x20000000) | 0xC02);
        mem.write<uint32_t>(id, 0x20000018, 0xE51FF004); // LDR PC,[PC,#-4]
        mem.write<uint32_t>(id, 0x2000001C, code + 0x100);
        mem.write<uint32_t>(id, base + 0x20, BIT(event));
        irq.writeMpTarget(type, BIT(owner));
        irq.writeMpConfig(id, type / 16, 3U << ((type & 15) * 2), 1U << ((type & 15) * 2));
        irq.writeMpIeSet(1, UINT32_MAX, bit); irq.writeMpIge(1, 1); irq.writeMpIle(id, 1, 1);
        core.cp15.writeReg(id, 2, 0, 0, 0x20000000); core.cp15.writeReg(id, 3, 0, 0, 3);
        core.cp15.writeReg(id, 1, 0, 0, BIT(23) | 1);
        cpu.debugWriteRegister("cpsr", 0xD3);
        cpu.debugWriteRegister("r4", base); cpu.debugWriteRegister("r5", 0x17E00100);
        cpu.debugWriteRegister("r6", result); cpu.debugWriteRegister("r7", fault);
        cpu.debugWriteRegister("r8", fault ? 0x00FF0000 : (0x34 << 16) | (event << 27));
        cpu.debugWriteRegister("r9", BIT(event)); cpu.debugWriteRegister("r10", 0x17E01D04);
        cpu.debugWriteRegister("r11", 0x444D4149); cpu.debugWriteRegister("pc", code); cpu.unhalt(0xFF);
        for (unsigned step = 0; step < 2000 && mem.read<uint32_t>(id, result + 20) != 0x444D4149; ++step)
            check(session.advance(id) == "step", "DMA IRQ guest failed to advance");
        check(mem.read<uint32_t>(id, result + 20) == 0x444D4149, "DMA IRQ guest did not reach its second handler");
        for (unsigned step = 0; step < 32; ++step)
            check(session.advance(id) == "step", "DMA IRQ guest failed after source acknowledgement");
        // The guest records the entire physical line word, including the
        // four empty-wDTR COMMTX sources unrelated to this DMA transaction.
        const uint32_t expected[] = {2, type, bit | 0xAA, bit | 0xAA, 0xAA, 0x444D4149};
        for (unsigned n = 0; n < sizeof(expected) / 4; ++n)
            check(mem.read<uint32_t>(id, result + n * 4) == expected[n], "DMA guest IRQ handler record incorrect");
        check(cpu.debugPc() == code + 16 && (cpu.cpsr & 0xFF) == 0x53 && irq.readMpLine(1) == 0xAA &&
              irq.readMpAck(id) == 0x3FF && !core.cdmas[engine].readFsrd() && !core.cdmas[engine].readIntmis(),
              "DMA guest did not return to an interrupt-free main loop");
    }
    session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem; session.start(true);
}

static void testCdmaPeripheralHandshake(ScriptSession& session) {
    int system = session.systemType; session.systemType = 2;
    for (CdmaId engine : {CDMA0,CDMA1,XDMA}) {
        session.start(true); auto& core=*session.core; auto& mem=core.memory; auto& dma=core.cdmas[engine];
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX,3);
        core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
        mem.write<uint32_t>(ARM11A,0x10140410,engine == CDMA1 ? 0x3FFFF : 0);
        CpuId bus=engine == XDMA ? ARM9 : ARM11A;
        const uint32_t source=0x20060000,dest=0x20061000;
        const unsigned peripheral=4;
        auto debug=[&](unsigned op,unsigned arg,uint32_t imm,int channel=-1) {
            dma.writeDbginst0(UINT32_MAX,(op<<16)|(arg<<24)|(channel<0 ? 0 : (unsigned(channel)<<8)|1));
            dma.writeDbginst1(UINT32_MAX,imm); dma.writeDbgcmd(UINT32_MAX,0); dma.update();
        };
        auto launch=[&](unsigned channel,const std::vector<uint8_t>& tail) {
            uint32_t pc=0x20050000+channel*0x100,cursor=pc;
            auto byte=[&](uint8_t v){mem.write<uint8_t>(bus,cursor++,v);};
            auto mov=[&](unsigned reg,uint32_t v){byte(0xBC);byte(reg);for(unsigned n=0;n<32;n+=8)byte(v>>n);};
            mov(0,source); mov(1,1|(2<<1)|(2<<4)|BIT(9)|BIT(14)|(2<<15)|(2<<18)|BIT(23)); mov(2,dest);
            for(uint8_t v:tail)byte(v);
            debug(0xA2,channel,pc); dma.update();
        };
        auto clear=[&](){
            dma.writeIntclr(UINT32_MAX,UINT32_MAX); dma.clearDrq(peripheral);
            for(unsigned n=0;n<32;++n){mem.write<uint8_t>(bus,source+n,n+1);mem.write<uint8_t>(bus,dest+n,0xCC);}
        };
        dma.writeInten(UINT32_MAX,7);
        std::vector<uint8_t> accepted; std::vector<char> order;
        bool ready=true;
        dma.setPeripheralHandler(peripheral,[&](uint8_t type){
            if(!ready)return false;
            accepted.push_back(type);order.push_back(char('A'+type));return true;
        });
        core.dmaAccess=[&](const DmaAccess& a){order.push_back(a.write?'W':'R');};
        // Acknowledge exactly the matching load/store, after its final bus beat.
        for(unsigned channel=0;channel<(engine == XDMA ? 4U : 8U);++channel)
        for(unsigned op:{0x25U,0x27U,0x29U,0x2BU}) for(bool burst:{false,true}) {
            clear();accepted.clear();order.clear();
            bool store=op&8,match=burst==bool(op&2); unsigned beats=burst?3:1;
            std::vector<uint8_t> tail={0x31,peripheral<<3};
            if(store)tail.push_back(4);
            tail.push_back(op);tail.push_back(peripheral<<3);tail.push_back(0);
            launch(channel,tail);dma.setDrq(peripheral,burst);dma.update();dma.clearDrq(peripheral);
            check(!dma.readFtr(channel) && !(dma.readCsr(channel)&15),"DMA peripheral notification case did not complete");
            check(accepted.size()==unsigned(match) && (!match || accepted[0]==unsigned(burst)),
                "DMA load/store failed to notify peripheral exactly once with its transfer type");
            unsigned reads=store?3:match?beats:0,writes=store&&match?beats:0;
            check(dma.readSar(channel)==source+reads*4 && dma.readDar(channel)==dest+writes*4,
                "DMA peripheral notification changed transfer length");
            std::vector<char> expected(reads,'R');expected.insert(expected.end(),writes,'W');
            if(match)expected.push_back(char('A'+burst));
            check(order==expected,"DMA peripheral completion preceded its final AXI data beat");
        }
        // Backpressure holds a stable completion and stalls at the next full
        // control slot, without repeating either already-completed transfer.
        for(bool store:{false,true}) {
            clear();accepted.clear();order.clear();ready=false;
            std::vector<uint8_t> tail={0x31,peripheral<<3};if(store)tail.push_back(4);
            for(unsigned n=0;n<2;++n){tail.push_back(store?0x29:0x25);tail.push_back(peripheral<<3);}
            tail.insert(tail.end(),{0x34,0,0});launch(0,tail);dma.setDrq(peripheral,false);dma.update();
            check((dma.readCsr(0)&15)==6 && !(dma.readIntmis()&1) && accepted.empty(),
                "DMA completion backpressure did not retain message or stall full queue");
            uint32_t sar=dma.readSar(0),dar=dma.readDar(0),pc=dma.readCpc(0);
            for(unsigned n=0;n<3;++n){dma.peripheralReady(peripheral);dma.update();}
            check(dma.readSar(0)==sar && dma.readDar(0)==dar && dma.readCpc(0)==pc && accepted.empty(),
                "Blocked peripheral repeated a data transfer or advanced its channel");
            ready=true;dma.peripheralReady(peripheral);dma.update();
            check(!(dma.readCsr(0)&15) && (dma.readIntmis()&1) && accepted==std::vector<uint8_t>({0,0}) &&
                dma.readSar(0)==sar && dma.readDar(0)==dar,"DMA did not drain retained completion messages exactly once");
        }
        clear();accepted.clear();ready=false;
        launch(0,{0x35,peripheral<<3,0x31,peripheral<<3,0x05,0x09,0x07,0x0B,0x34,0,0});
        dma.setDrq(peripheral,true,true);dma.update();
        check((dma.readCsr(0)&15)==5 && accepted.empty() && !dma.peripheralRequest(peripheral,2) &&
            !(dma.readIntmis()&1),"DMA flush retired before its request was accepted");
        ready=true;dma.peripheralReady(peripheral);dma.update();
        check(accepted==std::vector<uint8_t>({2}) && (dma.readCsr(0)&15)==5 && !(dma.readIntmis()&1),
            "DMA flush did not wait for the peripheral's acknowledgement");
        dma.peripheralRequest(peripheral,1,true); // Stale status arriving before the acknowledgement.
        check(dma.peripheralRequest(peripheral,2),"DMA rejected an outstanding flush acknowledgement");dma.update();
        check((dma.readCsr(0)&15)==7 && !(dma.readIntmis()&1),"DMA flush retained stale readiness or last-request state");
        dma.peripheralRequest(peripheral,0);dma.update();
        check(!(dma.readCsr(0)&15) && (dma.readIntmis()&1) && dma.readSar(0)==source+4 && dma.readDar(0)==dest+4,
            "DMA did not use the fresh post-flush single request");
        check(!dma.peripheralRequest(peripheral,2) && !dma.peripheralRequest(peripheral,3),
            "DMA accepted an unsolicited flush acknowledgement or reserved request type");
        // Concurrent flushes serialize on that interface, not across the engine.
        clear();accepted.clear();launch(0,{0x35,peripheral<<3,0x34,0,0});
        launch(1,{0x35,peripheral<<3,0x34,8,0});
        check((dma.readCsr(0)&15)==5 && (dma.readCsr(1)&15)==6 && accepted==std::vector<uint8_t>({2}),
            "Concurrent DMA flushes were not serialized per peripheral");
        launch(2,{0x34,16,0});check(dma.readIntmis()&4,"Blocked peripheral stalled an unrelated DMA channel");
        dma.peripheralRequest(peripheral,2);dma.update();
        check(!(dma.readCsr(0)&15) && (dma.readIntmis()&1) && (dma.readCsr(1)&15)==5 &&
            accepted==std::vector<uint8_t>({2,2}),"Second DMA flush bypassed the first acknowledgement");
        dma.peripheralRequest(peripheral,2);dma.update();check(!(dma.readCsr(1)&15) && (dma.readIntmis()&2),
            "Serialized DMA flush did not complete");
        // A killed/reused channel cannot be resumed by a late flush response.
        for(bool initiallyReady:{false,true}) {
            clear();accepted.clear();ready=initiallyReady;launch(0,{0x35,peripheral<<3,0x34,0,0});
            debug(1,0,0,0);launch(0,{0x36,24,0x34,0,0}); // Event 3 is not configured as an IRQ.
            ready=true;dma.peripheralReady(peripheral);
            check(dma.peripheralRequest(peripheral,2),"Killed DMA flush lost its outstanding control handshake");dma.update();
            check((dma.readCsr(0)&15)==4 && !(dma.readIntmis()&1),"Late flush acknowledgement resumed a reused DMA channel");
            debug(0x34,24,0);dma.update();check(!(dma.readCsr(0)&15) && (dma.readIntmis()&1),"Reused DMA channel could not resume its own event");
        }
        // Flush also drains a preceding completion slot. Cancelling before it
        // is issued must not invent a flush transaction or wait for its reply.
        for(bool kill:{false,true}) {
            clear();accepted.clear();ready=false;
            launch(0,{0x31,peripheral<<3,0x25,peripheral<<3,0x35,peripheral<<3,0x34,0,0});
            dma.setDrq(peripheral,false);dma.update();
            check((dma.readCsr(0)&15)==6 && accepted.empty(),"DMA flush bypassed an earlier completion message");
            if(kill){debug(1,0,0,0);launch(0,{0x36,24,0x34,0,0});}
            ready=true;dma.peripheralReady(peripheral);dma.update();
            if(kill) {
                check(accepted==std::vector<uint8_t>({0}) && !dma.peripheralRequest(peripheral,2) &&
                    (dma.readCsr(0)&15)==4,"Killed unsent flush emitted a request or retained the interface");
                debug(0x34,24,0);dma.update();
            } else {
                check(accepted==std::vector<uint8_t>({0,2}) && (dma.readCsr(0)&15)==5,
                    "DMA flush did not follow its preceding completion");
                check(dma.peripheralRequest(peripheral,2),"Queued DMA flush rejected its acknowledgement");dma.update();
            }
            check(!(dma.readCsr(0)&15) && (dma.readIntmis()&1),"DMA flush queue did not recover");
        }
        // No successful transfer means no completion message.
        clear();accepted.clear();launch(0,{0x31,peripheral<<3,0x29,peripheral<<3,0});
        dma.setDrq(peripheral,false);dma.update();
        check(dma.readFtr(0)==BIT(13) && accepted.empty(),"Faulting DMA store acknowledged a transfer it did not complete");
        debug(1,0,0,0);dma.clearDrq(peripheral);core.dmaAccess={};dma.setPeripheralHandler(peripheral,{});
    }
    session.systemType=system;session.start(true);
}

static void testCdmaControl(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    for (CdmaId engine : {CDMA0, CDMA1, XDMA}) {
        session.start(true);
        auto& core = *session.core;
        core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
        core.interrupts.halt(ARM11A);
        core.interrupts.halt(ARM11B);
        auto& dma = core.cdmas[engine];
        unsigned faultIrq = engine == XDMA ? 29 : engine == CDMA0 ? 0x39 : 0x3B;
        core.memory.write<uint32_t>(ARM11A, 0x10140410, engine == CDMA1 ? 0x3FFFF : 0);
        core.interrupts.writeMpIge(UINT32_MAX, 1);
        core.interrupts.writeMpIle(ARM11A, UINT32_MAX, 1);
        core.interrupts.writeMpTarget(faultIrq, 1);
        if (engine != XDMA)
            core.interrupts.writeMpIeSet(faultIrq >> 5, UINT32_MAX, BIT(faultIrq & 31));
        auto clearFaultIrq = [&]() {
            core.interrupts.writeIrqIf(UINT32_MAX, UINT32_MAX);
            core.interrupts.writeMpIpClear(faultIrq >> 5, UINT32_MAX, UINT32_MAX);
        };
        auto faultPending = [&]() {
            return engine == XDMA ? bool(core.interrupts.readIrqIf() & BIT(faultIrq)) :
                bool(core.interrupts.readMpIp(ARM11A, faultIrq >> 5) & BIT(faultIrq & 31));
        };
        auto& mem = core.memory;
        CpuId cpu = engine == XDMA ? ARM9 : ARM11A;
        const uint32_t source = 0x20060000, dest = 0x20061000;
        auto debug = [&](unsigned op, unsigned arg, uint32_t imm, int channel = -1) {
            dma.writeDbginst0(UINT32_MAX, (op << 16) | (arg << 24) |
                (channel < 0 ? 0 : (unsigned(channel) << 8) | 1));
            dma.writeDbginst1(UINT32_MAX, imm);
            dma.writeDbgcmd(UINT32_MAX, 0);
            dma.update();
        };
        constexpr uint32_t nonSecureAccess = BIT(9) | BIT(23);
        // Normal programs use the platform's non-secure bus attributes. Only
        // the explicit CCR rejection matrix below requests raw access bits.
        auto launch = [&](unsigned channel, uint32_t ccr, std::initializer_list<uint8_t> tail,
                          bool ns = true, bool rawAccess = false) {
            uint32_t pc = 0x20050000 + channel * 0x100, cursor = pc;
            auto byte = [&](uint8_t value) { mem.write<uint8_t>(cpu, cursor++, value); };
            auto mov = [&](uint8_t reg, uint32_t value) {
                byte(0xBC); byte(reg);
                for (unsigned n = 0; n < 32; n += 8) byte(value >> n);
            };
            mov(0, source + channel * 0x100); mov(1, ccr | (rawAccess ? 0 : nonSecureAccess)); mov(2, dest + channel * 0x100);
            for (uint8_t value : tail) byte(value);
            debug(ns ? 0xA2 : 0xA0, channel, pc);
            dma.update();
        };
        auto clear = [&]() {
            for (unsigned n = 0; n < 0x200; ++n) {
                mem.write<uint8_t>(cpu, source + n, uint8_t(n + 1));
                mem.write<uint8_t>(cpu, dest + n, 0xCC);
            }
        };
        std::vector<DmaAccess> trace;
        core.dmaAccess = [&](const DmaAccess& access) { trace.push_back(access); };
        for (unsigned size = 0; size <= 4; ++size)
        for (bool ns : {false, true}) {
            trace.clear();
            clear();
            uint32_t ccr = 1 | (size << 1) | (2 << 4) | BIT(14) | (size << 15) | (2 << 18);
            uint32_t oldPc = dma.readCpc(0), oldState = dma.readCsr(0), oldSar = dma.readSar(0);
            uint32_t oldDar = dma.readDar(0), oldCcr = dma.readCcr(0);
            clearFaultIrq();
            launch(0, ccr | (ns ? BIT(9) | BIT(23) : 0), {0x04, 0x12, 0x08, 0x13, 0x00}, ns);
            if (!ns) {
                check(dma.readFtr(8) == (BIT(30) | BIT(4)) && dma.readFsrd() == 1 &&
                      (dma.readCsr(8) & (BIT(9) | 15)) == (BIT(9) | 15) && faultPending(),
                      "Non-secure manager accepted a secure DMAGO or lost fault/security state");
                check(dma.readCpc(0) == oldPc && dma.readCsr(0) == oldState && dma.readSar(0) == oldSar &&
                      dma.readDar(0) == oldDar && dma.readCcr(0) == oldCcr && trace.empty() &&
                      mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC,
                      "Rejected secure DMAGO changed the target channel or transferred data");
                debug(1, 0, 0);
                check(dma.readFsrd() == 0 && dma.readFtr(8) == 0 && dma.readCsr(8) == BIT(9),
                      "Manager DMAKILL changed the reset security tie-off");
                continue;
            }
            unsigned bytes = 3U << size;
            unsigned width = std::min(1U << size, 4U), count = bytes / width;
            check(trace.size() == count * 2, "DMA trace counted instruction fetches or missed data beats");
            for (unsigned n = 0; n < count * 2; ++n) {
                const auto& a = trace[n];
                unsigned offset = (n % count) * width;
                uint32_t expected = 0;
                for (unsigned b = 0; b < width; ++b) expected |= (offset + b + 1) << (8 * b);
                check(std::string(a.engine) == (engine == XDMA ? "XDMA" : engine == CDMA0 ? "CDMA0" : "CDMA1") &&
                      a.channel == 0 && a.cpu == cpu && a.width == width && a.write == (n >= count) &&
                      a.address == (n < count ? source : dest) + offset && a.value == expected &&
                      a.axi && a.prot == 2 && a.cache == 0,
                      "DMA trace engine/direction/address/width/value incorrect");
            }

            check(dma.readSar(0) == source + bytes && dma.readDar(0) == dest + bytes,
                  "Unconditional DMA did not use CCR burst length");
            for (unsigned n = 0; n < bytes; ++n)
                check(mem.read<uint8_t>(cpu, dest + n) == uint8_t(n + 1), "DMA burst payload mismatch");
            check(mem.read<uint8_t>(cpu, dest + bytes) == 0xCC, "DMA burst overran destination");
            check((dma.readCsr(0) & (BIT(21) | 15)) == (ns ? BIT(21) : 0),
                  "DMAGO security-state readback or DMAEND state incorrect");
        }
        for (unsigned channel = 0; channel < (engine == XDMA ? 4U : 8U); ++channel)
        for (unsigned size = 0; size <= 4; ++size)
        for (unsigned beats : {1U, 3U, 16U})
        for (bool increment : {false, true})
        for (bool held : {false, true}) {
            unsigned bytes = beats << size, width = std::min(1U << size, 4U);
            uint32_t src = source + channel * 0x100, dst = dest + channel * 0x100;
            for (unsigned n = 0; n < bytes; ++n) mem.write<uint8_t>(cpu, src + n, n + 1);
            for (unsigned n = 0; n < bytes * 2 + 4; ++n) mem.write<uint8_t>(cpu, dst + n, 0xCC);
            trace.clear();
            uint32_t ccr = 1 | (size << 1) | ((beats - 1) << 4) | (increment ? BIT(14) : 0) |
                (size << 15) | ((beats - 1) << 18);
            if (held) launch(channel, ccr, {0x04, 0x0C, 0x08, 0x00});
            else launch(channel, ccr, {0x0C, 0x00});
            check((dma.readCsr(channel) & 15) == 0 && dma.readFtr(channel) == 0,
                  "DMASTZ faulted with valid transfer/FIFO state");
            if (dma.readSar(channel) != src + (held ? bytes : 0) ||
                dma.readDar(channel) != dst + (increment ? bytes * (held ? 2 : 1) : 0))
                throw std::runtime_error("DMASTZ address mismatch engine=" + std::to_string(engine) +
                    " channel=" + std::to_string(channel) + " size=" + std::to_string(size) +
                    " beats=" + std::to_string(beats) + " inc=" + std::to_string(increment) +
                    " held=" + std::to_string(held) + " SAR=" + std::to_string(dma.readSar(channel)) +
                    " DAR=" + std::to_string(dma.readDar(channel)));
            unsigned pieces = bytes / width;
            check(trace.size() == pieces * (held ? 3 : 1), "DMASTZ accessed source/FIFO or missed writes");
            for (unsigned n = 0; n < pieces; ++n) {
                const auto& a = trace[(held ? pieces : 0) + n];
                uint32_t offset = increment ? n * width : (n * width) % (1U << size);
                check(a.write && a.channel == channel && a.address == dst + offset && a.width == width && a.value == 0,
                      "DMASTZ zero trace incorrect");
            }
            for (unsigned n = 0; n < bytes * 2 + 4; ++n) {
                uint8_t expected = 0xCC;
                if (increment) {
                    if (n < bytes) expected = 0;
                    else if (held && n < 2 * bytes) expected = n - bytes + 1;
                } else if (n < (1U << size)) expected = held ? bytes - (1U << size) + n + 1 : 0;
                check(mem.read<uint8_t>(cpu, dst + n) == expected, "DMASTZ consumed FIFO data or changed guard bytes");
            }
        }
        clear();
        trace.clear();
        launch(0, 1 | BIT(14) | (2U << 28), {0x04, 0x0C, 0x04, 0x04, 0x04, 0x08, 0x08, 0x08, 0x08, 0x00});
        check(dma.readFtr(0) == 0 && dma.readDar(0) == dest + 5 && mem.read<uint8_t>(cpu, dest) == 0,
              "DMASTZ disturbed a pending endian group");
        for (unsigned n = 0; n < 4; ++n)
            check(mem.read<uint8_t>(cpu, dest + 1 + n) == 4 - n, "DMASTZ consumed a partial endian group");
        // Exercise every non-secure protection combination and legal AXI
        // cache encoding. Allocation without cacheability is a programming
        // error in AXI, so cache modes 4/5 are not used as valid transfers.
        for (unsigned sourceProt : {2U,3U,6U,7U}) for (unsigned destProt : {2U,3U,6U,7U})
        for (unsigned sourceCache : {0U,1U,2U,3U,6U,7U}) for (unsigned destCache : {0U,1U,2U,3U,6U,7U}) {
            clear(); trace.clear();
            uint32_t control = 1 | (2<<1) | BIT(14) | (2<<15) | (sourceProt<<8) |
                (sourceCache<<11) | (destProt<<22) | (destCache<<25);
            launch(0, control, {0x04,0x08,0x00});
            check(trace.size() == 2 && !trace[0].write && trace[1].write &&
                  trace[0].axi && trace[1].axi && trace[0].prot == sourceProt && trace[1].prot == destProt &&
                  trace[0].cache == sourceCache && trace[1].cache == ((destCache & 3) | ((destCache & 4)<<1)),
                  "DMA trace lost or incorrectly mapped AXI protection/cache bits");
            check(trace[0].value == 0x04030201 && trace[1].value == 0x04030201 &&
                  dma.readCcr(0) == control && mem.read<uint32_t>(cpu, dest) == 0x04030201,
                  "DMA attribute tracing changed CCR or copied bytes");
        }
        core.dmaAccess = nullptr;
        for (unsigned channel = 0; channel < (engine == XDMA ? 4U : 8U); ++channel)
        for (unsigned counter = 0; counter < 2; ++counter)
        for (unsigned condition : {0U, 1U, 3U})
        for (bool burst : {false, true})
        for (unsigned count : {0U, 1U, 15U, 255U}) {
            uint8_t lp = counter ? 0x22 : 0x20;
            uint8_t end = (counter ? 0x3C : 0x38) | condition;
            launch(channel, 1, {uint8_t(burst ? 0x32 : 0x30), 0x20,
                uint8_t(counter ? 0x20 : 0x22), 0x55, lp, uint8_t(count), 0x54, 1, 0, end, 3, 0});
            dma.setDrq(4); dma.update(); dma.clearDrq(4);
            bool matches = !condition || burst == (condition == 3);
            check((dma.readCsr(channel) & 15) == 0 && !dma.readFtr(channel), "Conditional DMA loop did not finish");
            check(dma.readSar(channel) == source + channel * 0x100 + (matches ? count + 1 : 1),
                  "Conditional DMA loop executed wrong number of iterations");
            check((counter ? dma.readLc1(channel) : dma.readLc0(channel)) == (matches ? 0 : count) &&
                  (counter ? dma.readLc0(channel) : dma.readLc1(channel)) == 0x55,
                  "DMA loop decremented zero/nonmatching/wrong counter");
        }
        // Long nested counted loops cross execution quanta without losing state.
        launch(0, 1, {0x20, 255, 0x22, 255, 0x54, 1, 0, 0x3C, 3, 0x38, 7, 0});
        unsigned updates = 0;
        while ((dma.readCsr(0) & 15) == 1 && updates++ < 200) dma.update();
        check(updates > 0 && updates < 200 && dma.readSar(0) == source + 65536 &&
              dma.readLc0(0) == 0 && dma.readLc1(0) == 0 && !dma.readFtr(0),
              "Nested DMA loops failed across scheduler quanta");
        for (unsigned end : {0x28U, 0x2CU, 0x2DU, 0x2FU}) for (bool burst : {false, true}) {
            launch(0, 1, {uint8_t(burst ? 0x32 : 0x30), 0x20, 0x20, 7, 0x22, 9,
                0x54, 1, 0, uint8_t(end), 3, 0});
            dma.setDrq(4); dma.update(); dma.clearDrq(4);
            bool matches = !(end & 1) || burst == bool(end & 2);
            check(dma.readLc0(0) == 7 && dma.readLc1(0) == 9 && !dma.readFtr(0),
                  "Forever DMA loop changed counters or faulted");
            if (matches) {
                uint32_t before = dma.readSar(0);
                check((dma.readCsr(0) & 15) == 1 && before > source, "Forever DMA loop did not yield while executing");
                dma.update();
                check(dma.readSar(0) > before, "Forever DMA loop did not resume after yielding");
                debug(1, 0, 0, 0);
                before = dma.readSar(0); dma.update();
                check((dma.readCsr(0) & 15) == 0 && dma.readSar(0) == before, "Killed forever loop resumed");
            } else check((dma.readCsr(0) & 15) == 0 && dma.readSar(0) == source + 1,
                         "Nonmatching forever loop failed to fall through");
        }
        const uint8_t swapped[5][16] = {
            {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16},
            {2,1,4,3,6,5,8,7,10,9,12,11,14,13,16,15},
            {4,3,2,1,8,7,6,5,12,11,10,9,16,15,14,13},
            {8,7,6,5,4,3,2,1,16,15,14,13,12,11,10,9},
            {16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1}
        };
        for (unsigned swap = 0; swap <= 4; ++swap)
        for (unsigned srcSize = 0; srcSize <= 4; ++srcSize)
        for (unsigned dstSize = 0; dstSize <= 4; ++dstSize) {
            clear();
            uint32_t transfer = 1 | (srcSize << 1) | (((16U >> srcSize) - 1) << 4) |
                BIT(14) | (dstSize << 15) | (((16U >> dstSize) - 1) << 18) | (swap << 28);
            launch(0, transfer, {0x04, 0x08, 0x00});
            check(!dma.readFtr(0) && dma.readDar(0) == dest + 16, "DMA endian transfer failed");
            for (unsigned n = 0; n < 16; ++n)
                check(mem.read<uint8_t>(cpu, dest + n) == swapped[swap][n], "DMA endian/beat-size matrix mismatch");
        }
        for (unsigned swap = 0; swap <= 4; ++swap) {
            unsigned width = 1U << swap;
            for (bool fixedSource : {false, true}) {
                clear();
                uint32_t transfer = (fixedSource ? BIT(14) : BIT(0)) | (swap << 1) | (1 << 4) |
                    (swap << 15) | (1 << 18) | (swap << 28);
                launch(0, transfer, {0x04, 0x08, 0x00});
                for (unsigned n = 0; n < (fixedSource ? 2 * width : width); ++n)
                    check(mem.read<uint8_t>(cpu, dest + n) == (fixedSource ? width - n % width : 2 * width - n),
                          "DMA endian fixed-address transfer mismatch");
            }
        }
        uint32_t splitCcr = 1 | (2 << 1) | BIT(14) | (2 << 15) | (4U << 28);
        clear();
        for (unsigned n = 0; n < 16; ++n) mem.write<uint8_t>(cpu, source + 0x100 + n, 0xA0 + n);
        launch(0, splitCcr, {0x04,0x36,24,0x04,0x04,0x04,0x08,0x08,0x08,0x08,0x00});
        launch(1, splitCcr, {0x04,0x04,0x36,24,0x04,0x04,0x08,0x08,0x08,0x08,0x00});
        debug(0x34, 24, 0); dma.update();
        for (unsigned n = 0; n < 16; ++n) {
            check(mem.read<uint8_t>(cpu, dest + n) == 16 - n, "DMA swap group did not span load/store instructions");
            check(mem.read<uint8_t>(cpu, dest + 0x100 + n) == 0xAF - n, "DMA channels shared partial swap data");
        }
        clear();
        launch(0, splitCcr, {0x04,0x30,0x20}); // Four bytes of a partial 16-byte group.
        debug(1, 0, 0, 0);
        // Retain SAR/DAR/CCR so a new MOV cannot hide a broken kill cleanup.
        for (unsigned n = 0; n < 4; ++n) debug(0x04, 0, 0, 0);
        for (unsigned n = 0; n < 4; ++n) debug(0x08, 0, 0, 0);
        for (unsigned n = 0; n < 16; ++n)
            check(mem.read<uint8_t>(cpu, dest + n) == 20 - n, "DMAKILL retained a partial endian group");
        debug(1, 0, 0, 0);
        for (unsigned reserved : {5U, 6U, 7U, 13U, 14U, 15U}) {
            uint32_t old = dma.readCcr(0);
            launch(0, reserved << 28, {0x00});
            check(dma.readFtr(0) == 2 && dma.readCcr(0) == old, "Reserved DMA endian mode was committed");
            debug(1, 0, 0, 0);
        }
        uint32_t ccr = nonSecureAccess | 1 | (2 << 1) | (2 << 4) | BIT(14) | (2 << 15) | (2 << 18);
        clear();
        launch(0, ccr, {0x04, 0x30, 0x20}); // Load FIFO, then park.
        debug(0xBC, 1, ccr | (1U << 28), 0); // Changing swap mapping retires data.
        debug(0x08, 0, 0, 0);
        check(dma.readFtr(0) == (BIT(30) | BIT(13)) && mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC,
              "Changing DMA endian mapping retained old FIFO data");
        debug(1, 0, 0, 0);
        launch(0, ccr, {0x04, 0x30, 0x20});
        debug(0xBC, 2, dest + 0x40, 0); // A new destination retires the old entry too.
        debug(0x08, 0, 0, 0);
        check(dma.readFtr(0) == (BIT(30) | BIT(13)) && mem.read<uint32_t>(cpu, dest + 0x40) == 0xCCCCCCCC,
              "Changing DMA destination retained old FIFO data");
        debug(1, 0, 0, 0);
        for (uint32_t access : {0U, BIT(9), BIT(23), BIT(9) | BIT(23)}) {
            debug(1, 0, 0, 0);
            clear();
            clearFaultIrq();
            uint32_t previousCcr = dma.readCcr(0), previousDar = dma.readDar(0);
            launch(0, (ccr & ~nonSecureAccess) | access, {0x04, 0x08, 0x00}, true, true);
            if (access != nonSecureAccess) {
                check((dma.readCsr(0) & 15) == 15 && dma.readFtr(0) == BIT(7) && faultPending(),
                      "Non-secure DMA secure-access request did not fault and signal IRQ");
                check(dma.readCpc(0) == 0x20050006 && dma.readCcr(0) == previousCcr &&
                      dma.readSar(0) == source && dma.readDar(0) == previousDar &&
                      mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC,
                      "Faulting DMA CCR write changed registers/memory or lost precise PC");
            } else {
                check((dma.readCsr(0) & 15) == 0 && dma.readFtr(0) == 0 && dma.readDar(0) == dest + 12 &&
                      dma.readCcr(0) == ((ccr & ~nonSecureAccess) | access) && mem.read<uint32_t>(cpu, dest) == 0x04030201,
                      "Valid DMA access-security combination failed");
            }
        }
        clear();
        // Channel 0 waits for a burst, then channel 1 waits for a single. Their
        // conditional instructions must retain independent request flags.
        launch(0, ccr, {0x32, 0x20, 0x05, 0x07, 0x09, 0x0B, 0x00});
        launch(1, ccr, {0x30, 0x28, 0x07, 0x05, 0x0B, 0x09, 0x00});
        check((dma.readCsr(0) & 15) == 7 && (dma.readCsr(1) & 15) == 7, "DMAWFP did not wait");
        uint32_t waitingPc = dma.readCpc(0), waitingState = dma.readCsr(0);
        clearFaultIrq();
        debug(0xA2, 0, 0x20050F0); // Attempt to replace a waiting channel.
        check(dma.readFtr(8) == (BIT(30) | BIT(1)) && dma.readFsrd() == 1 && faultPending(),
              "DMAGO to active channel did not report manager/debug fault and IRQ");
        check(dma.readCpc(0) == waitingPc && dma.readCsr(0) == waitingState &&
              dma.readSar(0) == source && dma.readDar(0) == dest && dma.readCcr(0) == ccr,
              "Rejected DMAGO modified active channel state");
        debug(1, 0, 0); // Recover the manager; channels must still resume normally.
        check(dma.readFsrd() == 0 && dma.readFtr(8) == 0, "Manager kill did not clear debug fault");
        dma.setDrq(4); dma.setDrq(5); dma.update();
        check(dma.readSar(0) == source + 12 && dma.readDar(0) == dest + 12,
              "Other channel overwrote burst request flag");
        check(dma.readSar(1) == source + 0x104 && dma.readDar(1) == dest + 0x104,
              "Single conditional transfer used burst length");
        dma.clearDrq(4); dma.clearDrq(5);
        clear();
        launch(0, ccr, {0x05, 0x08, 0x00}); // Single load cannot satisfy burst store.
        check((dma.readCsr(0) & 15) == 15 && dma.readFtr(0) == BIT(13) && (dma.readFsrc() & 1),
              "DMA FIFO underflow did not fault");
        check(dma.readDar(0) == dest && mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC,
              "Faulting DMA store modified destination");
        uint32_t faultPc = dma.readCpc(0);
        debug(0xA2, 0, 0x20050F0); // Faulting also is not Stopped.
        check(dma.readFtr(8) == (BIT(30) | BIT(1)) && dma.readCpc(0) == faultPc &&
              dma.readFtr(0) == BIT(13) && (dma.readCsr(0) & 15) == 15,
              "DMAGO erased a faulting channel's diagnostic state");
        debug(1, 0, 0);
        debug(1, 0, 0, 0); // Debug DMAKILL clears fault and queued data.
        check((dma.readCsr(0) & 15) == 0 && dma.readFtr(0) == 0 && !(dma.readFsrc() & 1),
              "DMAKILL did not clear channel fault");
        launch(0, ccr, {0x08, 0x00});
        check(dma.readFtr(0) == BIT(13), "DMAKILL retained FIFO contents");
        debug(1, 0, 0, 0);
        launch(0, ccr, {0x04, 0x30, 0x20, 0x08, 0x00});
        debug(1, 0, 0, 0);
        dma.setDrq(4); dma.update(); dma.clearDrq(4);
        check(mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC, "Killed waiting channel resumed");
        launch(0, ccr, {0xFF});
        check(dma.readFtr(0) == 1 && dma.readCpc(0) == 0x20050012,
              "Undefined DMA opcode did not report a precise fault");
        debug(1, 0, 0, 0);
        for (unsigned op : {0x0C, 0x12, 0x13, 0x35, 0x28, 0x2C, 0x2D, 0x2F, 0x38, 0x39, 0x3B, 0x3C, 0x3D, 0x3F}) {
            debug(op, 0, 0); // Channel-only op injected into manager.
            check(dma.readFtr(8) == (BIT(30) | 1) && dma.readFsrd() == 1, "DMA manager accepted channel-only instruction");
            debug(1, 0, 0);
        }
        // Validate the complete peripheral operand before checking the request
        // condition, transferring data, or entering a new wait state.
        for (unsigned op : {0x25U, 0x27U, 0x29U, 0x2BU, 0x30U, 0x31U, 0x32U, 0x35U})
        for (bool burst : {false, true}) for (unsigned operand = 0; operand < 256; ++operand) {
            clear();
            const uint32_t transfer = 1 | (2 << 1) | (1 << 4) | BIT(14) | (2 << 15) | (1 << 18);
            launch(0, transfer, {uint8_t(burst ? 0x32 : 0x30), 0x20, 0x04, uint8_t(op), uint8_t(operand), 0});
            dma.setDrq(4); dma.update(); dma.clearDrq(4);
            unsigned periph = operand >> 3;
            bool invalid = (operand & 7) || periph >= (engine == XDMA ? 8U : engine == CDMA0 ? 18U : 32U);
            bool load = op == 0x25 || op == 0x27, store = op == 0x29 || op == 0x2B;
            bool matches = burst == bool(op & 2);
            unsigned bytes = (burst ? 8 : 4);
            if (invalid) {
                check(dma.readFtr(0) == BIT(1) && (dma.readCsr(0) & 15) == 15 && dma.readCpc(0) == 0x20050015,
                      "DMA peripheral operand did not produce precise invalid-operand fault");
            } else {
                check(!dma.readFtr(0), "DMA rejected valid peripheral operand");
                if (op >= 0x30 && op <= 0x32)
                    check((dma.readCsr(0) & 0x1FF) == (periph << 4 | 7), "DMAWFP waited on wrong peripheral");
                else check((dma.readCsr(0) & 15) == 0, "DMA peripheral transfer did not finish");
            }
            check(dma.readSar(0) == source + 8 + (!invalid && load && matches ? bytes : 0) &&
                  dma.readDar(0) == dest + (!invalid && store && matches ? bytes : 0),
                  "DMA peripheral validation changed transfer addresses incorrectly");
            for (unsigned n = 0; n < 12; ++n)
                check(mem.read<uint8_t>(cpu, dest + n) == (!invalid && store && matches && n < bytes ? n + 1 : 0xCC),
                      "DMA peripheral validation modified destination incorrectly");
            debug(1, 0, 0, 0);
        }
        for (unsigned invalid : {unsigned(engine == XDMA ? 4 : 8), 0x80U}) {
            debug(0xA2, invalid, 0x20050F0);
            check(dma.readFtr(8) == (BIT(30) | BIT(1)), "DMAGO invalid channel did not fault");
            debug(1, 0, 0);
        }
        debug(0xFF, 0, 0, 0);
        check(dma.readFtr(0) == (BIT(30) | 1), "Channel debug fault lost instruction origin");
        debug(1, 0, 0, 0);
        launch(0, ccr, {0x35, 0x01, 0x00});
        check(dma.readFtr(0) == 2 && dma.readCpc(0) == 0x20050012,
              "Invalid DMA operand did not report a precise fault");
        debug(1, 0, 0, 0);
        clear();
        dma.writeInten(UINT32_MAX, 0);
        launch(0, ccr, {0x36, 0, 0x04, 0x08, 0x00});
        launch(1, ccr, {0x36, 2, 0x04, 0x08, 0x00}); // optional invalidate
        check((dma.readCsr(0) & 0x1FF) == 4 && (dma.readCsr(1) & 0x1FF) == 4,
              "DMAWFE did not expose waiting-event state");
        check(mem.read<uint32_t>(cpu, dest) == 0xCCCCCCCC, "DMAWFE did not stop memory writes");
        debug(0x34, 0, 0); // event 0, broadcast to both waiters
        dma.update();
        check(dma.readDar(0) == dest + 12 && dma.readDar(1) == dest + 0x10C &&
              !(dma.readIntEventRis() & 1), "DMA event did not wake all waiters and clear");
        launch(0, ccr, {0x36, 0, 0x00});
        check((dma.readCsr(0) & 15) == 4, "Late DMA waiter consumed an old broadcast");
        debug(0x34, 0, 0); dma.update();
        check((dma.readCsr(0) & 15) == 0, "Second DMA event did not resume late waiter");
        debug(0x34, 8, 0); // event 1 has no waiter: keep it pending
        check(dma.readIntEventRis() & 2, "Unconsumed DMA event was lost");
        dma.writeIntclr(UINT32_MAX, 2);
        check(dma.readIntEventRis() & 2, "INTCLR cleared an event-mode notification");
        launch(0, ccr, {0x36, 8, 0x00});
        check((dma.readCsr(0) & 15) == 0 && !(dma.readIntEventRis() & 2),
              "DMAWFE did not consume a latched event");
        unsigned eventIrq = engine == XDMA ? 28 : engine == CDMA0 ? 0x30 : 0x3A;
        core.interrupts.writeMpTarget(eventIrq, 1);
        if (engine != XDMA)
            core.interrupts.writeMpIeSet(eventIrq >> 5, UINT32_MAX, BIT(eventIrq & 31));
        clearFaultIrq();
        dma.writeInten(UINT32_MAX, 1);
        launch(0, ccr, {0x36, 0, 0x00});
        debug(0x34, 0, 0); dma.update();
        check((dma.readCsr(0) & 15) == 4 && (dma.readIntEventRis() & 1) && (dma.readIntmis() & 1),
              "DMAWFE consumed or cleared an interrupt-mode event");
        check(engine == XDMA ? bool(core.interrupts.readIrqIf() & BIT(eventIrq)) :
              bool(core.interrupts.readMpIp(ARM11A, eventIrq >> 5) & BIT(eventIrq & 31)),
              "DMA interrupt-mode event failed to signal CPU");
        dma.writeIntclr(UINT32_MAX, 1);
        check(!(dma.readIntEventRis() & 1) && !(dma.readIntmis() & 1) && (dma.readCsr(0) & 15) == 4,
              "INTCLR incorrectly resumed a DMA event waiter");
        dma.writeInten(UINT32_MAX, 0);
        debug(0x34, 0, 0); dma.update();
        check((dma.readCsr(0) & 15) == 0, "Event-mode delivery failed after interrupt acknowledgement");
        // The manager may wait too. A channel signals it after a peripheral request.
        launch(0, ccr, {0x30, 0x20, 0x34, 0x10, 0x00});
        debug(0x36, 0x10, 0);
        check((dma.readCsr(8) & 0x1FF) == 0x24, "Manager DMAWFE did not wait");
        dma.setDrq(4); dma.update(); dma.clearDrq(4);
        check((dma.readCsr(8) & 15) == 0 && !(dma.readIntEventRis() & 4) && !dma.readFsrd(),
              "Channel event did not resume manager");
        // Peripheral-managed type and last flags are captured at WFP wakeup,
        // independently per channel. Forced single/burst do not inherit last.
        debug(1, 0, 0, 0);
        dma.writeInten(UINT32_MAX, 1);
        for (unsigned wait : {0x30, 0x31, 0x32}) for (bool burst : {false, true}) {
            clear(); dma.clearDrq(4);
            launch(0, ccr, {uint8_t(wait), 0x20, 0x05, 0x09, 0x07, 0x0B, 0x00});
            check((dma.readCsr(0) & 15) == 7, "DMAWFP did not wait for typed request");
            dma.setDrq(4, burst, true); dma.update();
            if (wait == 0x32 && !burst) {
                check((dma.readCsr(0) & 15) == 7 && dma.readDar(0) == dest,
                      "DMAWFP burst accepted a single request");
                dma.setDrq(4, true, false); dma.update();
            }
            unsigned bytes = wait == 0x30 || (wait == 0x31 && !burst) ? 4 : 12;
            check((dma.readCsr(0) & 15) == 0 && dma.readDar(0) == dest + bytes,
                  "DMA peripheral type did not select conditional single/burst transfers");
            dma.clearDrq(4);
        }
        for (unsigned wait : {0x30, 0x31, 0x32}) {
            clear(); dma.clearDrq(4);
            dma.writeIntclr(UINT32_MAX, 1);
            launch(0, ccr, {uint8_t(wait), 0x20, 0x04, 0x08, 0x28, 0x04, 0x34, 0, 0});
            bool withdrawn = false;
            core.dmaAccess = [&](const DmaAccess& a) {
                if (a.write && !withdrawn) { withdrawn = true; dma.clearDrq(4); }
            };
            dma.setDrq(4, true, false); dma.update();
            check((dma.readCsr(0) & 15) == 7 && !(dma.readIntmis() & 1),
                  "DMA LPFE exited before last request");
            withdrawn = false;
            dma.setDrq(4, true, true); dma.update();
            check(bool(dma.readIntmis() & 1) == (wait == 0x31) &&
                  (dma.readCsr(0) & 15) == (wait == 0x31 ? 0U : 7U),
                  "DMA last request was not limited to WFP periph");
            core.dmaAccess = {};
            debug(1, 0, 0, 0);
        }
        for (unsigned op : {0x34, 0x36}) {
            debug(op, 1, 0);
            check(dma.readFtr(8) == (BIT(30) | 2), "DMA event accepted reserved operand bits");
            debug(1, 0, 0);
            if (engine != CDMA1) {
                debug(op, (engine == XDMA ? 12 : 16) << 3, 0);
                check(dma.readFtr(8) == (BIT(30) | 2), "DMA accepted unavailable event number");
                debug(1, 0, 0);
            }
        }

    }
    session.systemType = originalSystem;
    session.start(true);
}

// Reduced from the instruction dependency pattern in the saved D116 Slint
// renderer. Metrics and expected sums are independent constants, not measured
// from this interpreter. The corresponding hand-written ARM source is in
// fixtures/slint_width.s; the regular suite needs no ARM cross-assembler.
static void testSlintWidthAccumulation(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory;
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    const uint32_t code = 0x20030000, line = 0x20031000, fragment = 0x20032000, stack = 0x20034000;
    const uint32_t words[] = {
        0xE92D4010, 0xE5914004, 0xE1D0C0F2, 0xE1D120F2, 0xE3540000,
        0xE62C3F12, 0x11A03002, 0xE1C030B2, 0xE1D020F0, 0xE6223F1C,
        0x01A03002, 0xE1D110F0, 0xE6231F11, 0xE1C010B0, 0xE8BD8010
    };
    for (unsigned n = 0; n < sizeof(words)/4; ++n) mem.write<uint32_t>(ARM11A, code + n*4, words[n]);
    mem.write<uint32_t>(ARM11A, code + 0x100, 0xEAFFFFFE);
    struct Metrics {
        int16_t width, trailing, fragmentWidth, fragmentTrailing;
        bool text;
        int16_t expectedWidth, expectedTrailing;
    };
    const Metrics cases[] = {
        {0,0,8,3,true,8,3},             // First word and following space.
        {8,3,7,0,true,18,0},            // Next word includes the intervening space.
        {18,3,0,5,false,18,8},          // Whitespace-only fragment does not consume the pending space.
        {18,3,-4,1,true,17,1},          // Signed glyph advance.
        {0,5,0,7,false,0,12},
        {32760,10,-20,5,true,32747,5},  // Saturate each addition, before adding the glyph.
        {-32760,-10,20,-5,true,-32748,-5},
        {32760,2,10,0,true,32767,0},
        {-32760,-2,-10,0,true,-32768,0},
        {18,32760,0,10,false,18,32767},
        {18,-32760,0,-10,false,18,-32768},
        {8,32760,3,5,true,32767,5},
        {18,0,7,0,true,25,0}
    };
    for (unsigned i = 0; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[i];
        if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (uint32_t flags : {0U,0xF80F0000U,0x08050000U}) for (const auto& c : cases) {
            mem.write<uint16_t>(id, line, uint16_t(c.width));
            mem.write<uint16_t>(id, line+2, uint16_t(c.trailing));
            mem.write<uint32_t>(id, line-4, 0xC0DEF00D); mem.write<uint32_t>(id, line+4, 0xBADCAFE0);
            mem.write<uint16_t>(id, fragment, uint16_t(c.fragmentWidth));
            mem.write<uint16_t>(id, fragment+2, uint16_t(c.fragmentTrailing));
            mem.write<uint32_t>(id, fragment+4, c.text);
            uint32_t source = mem.read<uint32_t>(id, fragment);
            cpu.debugWriteRegister("cpsr", flags | 0xD3);
            cpu.debugWriteRegister("r0", line); cpu.debugWriteRegister("r1", fragment);
            cpu.debugWriteRegister("r3", 0xA5A55A5A); cpu.debugWriteRegister("r4", 0x48484848);
            cpu.debugWriteRegister("sp", stack); cpu.debugWriteRegister("lr", code + 0x100);
            cpu.debugWriteRegister("pc", code);
            unsigned steps = 0;
            while (cpu.debugPc() != code + 0x100 && steps++ < 32)
                check(session.advance(id) == "step", "Text-width probe failed to step");
            check(steps == sizeof(words)/4, "Text-width probe did not return through its complete instruction sequence");
            check(mem.read<uint16_t>(id, line) == uint16_t(c.expectedWidth) &&
                  mem.read<uint16_t>(id, line+2) == uint16_t(c.expectedTrailing),
                  "Slint-style width/whitespace accumulation is incorrect");
            check(cpu.cpsr == ((flags & 0x080F0000) | (c.text ? 0x20000000 : 0x60000000) | 0xD3),
                  "QADD16 changed comparison flags, Q or GE in text-width caller");
            check(cpu.debugReadRegister("r4") == 0x48484848 && cpu.debugReadRegister("sp") == stack &&
                  mem.read<uint32_t>(id, line-4) == 0xC0DEF00D && mem.read<uint32_t>(id, line+4) == 0xBADCAFE0 &&
                  mem.read<uint32_t>(id, fragment) == source && mem.read<uint32_t>(id, fragment+4) == c.text,
                  "Text-width caller corrupted its inputs, guard words or saved registers");
        }
        cpu.halt(0xFF);
    }
    session.systemType = originalSystem; session.start(true);
}

static void testArm9ExtensionUndefined(ScriptSession& session) {
    // ARMv6 instruction pages and DDI0100I A3.16.7/A6: these extensions are
    // undefined on ARM946E-S, regardless of the opt-in implementation diagnostic.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = TrapArm11 | (diagnostic ? TrapArm9 : 0); session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
        struct Vector { const char* name; uint32_t opcode; bool thumb, unconditional; };
        const Vector vectors[] = {
#include "fixtures/arm9_extensions.inc"
        };
        const uint32_t code = 0x20030000, data = 0x20060000;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        auto passes = [](unsigned condition,unsigned flags) {
            bool n=flags&8,z=flags&4,c=flags&2,v=flags&1;
            const bool values[] = {z,!z,c,!c,n,!n,v,!v,c&&!z,!c||z,n==v,n!=v,!z&&(n==v),z||(n!=v),true};
            return values[condition];
        };
        auto& cpu = core.arms[ARM9]; cpu.unhalt(0xFF);
        for (const auto& v : vectors) for (bool high : {false,true}) for (bool user : {false,true})
        for (unsigned flags = 0; flags < 16; ++flags)
        for (unsigned condition = 0; condition < (v.thumb || v.unconditional ? 1U : 15U); ++condition) {
            cp.writeReg(ARM9,1,0,0,high ? BIT(13) : 0);
            uint32_t opcode = v.thumb || v.unconditional ? v.opcode : (v.opcode & 0x0FFFFFFF)|(condition<<28);
            mem.write<uint32_t>(ARM9,code,opcode);
            mem.write<uint32_t>(ARM9,data,0x11223344); mem.write<uint32_t>(ARM9,data+4,0x55667788);
            uint32_t status = (flags<<28)|BIT(27)|0xC0|(user ? 0x10 : 0x1F)|(v.thumb ? BIT(5) : 0);
            cpu.init(code,status);
            uint32_t registers[13];
            for (unsigned n = 0; n < 13; ++n) {
                registers[n] = n == 1 || n == 4 ? data : 0x12340000+n;
                cpu.debugWriteRegister("r"+std::to_string(n),registers[n]);
            }
            uint32_t tag = mem.memMap9[data>>12].tag;
            bool fault = v.thumb || v.unconditional || passes(condition,flags);
            check(session.advance(ARM9) == "step","ARM9 extension did not step");
            if (cpu.debugPc() != (fault ? (high ? 0xFFFF0004U : 4U) : code+4))
                fprintf(stderr,"ARM9 extension %s op=%08X flags=%X V=%d user=%d diag=%d pc=%08X\n",
                    v.name,opcode,flags,high,user,diagnostic,cpu.debugPc());
            check(cpu.debugPc() == (fault ? (high ? 0xFFFF0004U : 4U) : code+4),
                "ARM9 skipped an architecturally undefined extension or trapped a failed condition");
            check(cpu.cpsr == (fault ? (status & ~0x3FU)|0x9B : status),"ARM9 extension changed flags or exception state");
            if (fault) check(cpu.debugReadRegister("lr") == code+(v.thumb ? 2 : 4) &&
                cpu.debugReadRegister("spsr") == status,"ARM9 undefined extension lost return context");
            for (unsigned n = 0; n < 13; ++n)
                check(cpu.debugReadRegister("r"+std::to_string(n)) == registers[n],"Undefined ARM9 extension changed a destination");
            check(mem.read<uint32_t>(ARM9,data) == 0x11223344 && mem.read<uint32_t>(ARM9,data+4) == 0x55667788 &&
                mem.memMap9[data>>12].tag == tag,"Undefined ARM9 extension touched memory");
        }
        cpu.halt(0xFF);
        // The same conditional/Thumb instruction words remain executable on each
        // ARM11. Existing semantic suites cover their arithmetic/monitor behavior.
        for (unsigned i = ARM11A; i < ARM9; ++i) {
            CpuId id=CpuId(i); auto& arm=core.arms[id];
            if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
            arm.unhalt(0xFF); cp.writeReg(id,1,0,0,0);
            for (const auto& v : vectors) {
                if (v.unconditional) continue;
                mem.write<uint32_t>(id,code,v.opcode);
                mem.write<uint32_t>(id,data,0x11223344); mem.write<uint32_t>(id,data+4,0x55667788);
                arm.init(code,0xDF|(v.thumb ? BIT(5) : 0));
                arm.debugWriteRegister("r1",data); arm.debugWriteRegister("r4",data);
                arm.debugWriteRegister("r2",0x12345678); arm.debugWriteRegister("r3",0x87654321);
                check(session.advance(id) == "step" && arm.debugPc() == code+(v.thumb ? 2 : 4),
                    "ARM9 extension rejection affected a supported ARM11 instruction");
            }
            arm.halt(0xFF);
        }
    }
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testExtraTransferEncodings(ScriptSession& session) {
    // DDI0100I A4.1.26/102, DDI0100E LDRD/STRD and the corrected
    // ARM_FIELD_CENSUS / SBZ_TWINS console results. P=0,W=1 is a CPU-specific
    // reserved addressing form, not an unprivileged halfword transfer on ARM11.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    const uint32_t code = 0x20030000, data = 0x20060000;
    const uint32_t kinds[] = {0xB0,0x1000B0,0x1000D0,0x1000F0,0xD0,0xF0};
    unsigned rejected = 0, controls = 0, priority = 0;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = diagnostic ? TrapArm9 | TrapArm11 : 0; session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (unsigned i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
            cpu.unhalt(0xFF);
            auto unchangedFaults = [&]() {
                if (id == ARM9) return;
                check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,5,0,1) == 0x100F &&
                      cp.readReg(id,6,0,0) == 0xCAFEBABE && cp.readReg(id,6,0,1) == 0xFA5EFA5E,
                      "Undefined/allowed extra transfer changed fault registers");
            };
            auto reject = [&](uint32_t opcode, uint32_t status, bool high, bool execute, bool badAddress) {
                cp.writeReg(id,1,0,0,(high ? BIT(13) : 0) |
                    (badAddress && id != ARM9 ? BIT(1) | BIT(22) : 0));
                if (id != ARM9) {
                    cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                    cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                }
                mem.write<uint32_t>(id,code,opcode);
                mem.write<uint32_t>(id,data,0x86758493); mem.write<uint32_t>(id,data+4,0xCAFEA1B2);
                cpu.init(code,status);
                uint32_t regs[15];
                for (unsigned n = 0; n < 15; ++n) {
                    regs[n] = n == 4 ? (badAddress ? 0xF0000001 : data) : n == 5 ? 8 : 0x12340000+n;
                    cpu.debugWriteRegister("r"+std::to_string(n),regs[n]);
                }
                uint32_t tag = (id == ARM9 ? mem.memMap9 : mem.memMap11)[data>>12].tag;
                check(session.advance(id) == "step","Rejected extra transfer did not step");
                if (cpu.debugPc() != (execute ? (high ? 0xFFFF0004U : 4U) : code+4))
                    fprintf(stderr,"Extra transfer op=%08X cpu=%u status=%08X pc=%08X\n",opcode,i,status,cpu.debugPc());
                check(cpu.debugPc() == (execute ? (high ? 0xFFFF0004U : 4U) : code+4),
                      "Invalid extra transfer executed or a failed condition trapped");
                check(cpu.cpsr == (execute ? (status & ~0x3FU)|0x9B : status),
                      "Invalid extra transfer changed exception state");
                if (execute) check(cpu.debugReadRegister("lr") == code+4 && cpu.debugReadRegister("spsr") == status,
                      "Invalid extra transfer lost Undefined return context");
                unchangedFaults();
                // Inspect the original bank, including FIQ r8-r14 and User SP/LR.
                cpu.debugWriteRegister("cpsr",status);
                for (unsigned n = 0; n < 15; ++n)
                    check(cpu.debugReadRegister("r"+std::to_string(n)) == regs[n],
                          "Invalid extra transfer changed a source/destination bank");
                check(mem.read<uint32_t>(id,data) == 0x86758493 && mem.read<uint32_t>(id,data+4) == 0xCAFEA1B2 &&
                      (id == ARM9 ? mem.memMap9 : mem.memMap11)[data>>12].tag == tag,
                      "Invalid extra transfer touched data memory");
            };
            for (bool high : {false,true}) for (uint32_t mode : {0x10U,0x11U,0x1FU})
            for (unsigned cond = 0; cond < 3; ++cond) {
                // AL, EQ true, EQ false: the invalid encoding must be checked
                // after the condition and before address generation/alignment.
                uint32_t status = 0xA80F00C0 | mode | (cond == 1 ? BIT(30) : 0);
                uint32_t condition = cond ? 0 : 0xE0000000;
                for (unsigned fields = 0; fields < 16; ++fields) {
                    uint32_t addressing = ((fields & 8) ? BIT(24) : 0) | ((fields & 4) ? BIT(23) : 0) |
                        ((fields & 2) ? BIT(22) : 0) | ((fields & 1) ? BIT(21) : 0);
                    uint32_t offset = fields & 2 ? 8 : 5;
                    for (unsigned rd = 1; rd < 16; rd += 2) for (uint32_t kind : {0xD0U,0xF0U}) {
                        reject(condition | addressing | (4<<16) | (rd<<12) | kind | offset,status,high,cond != 2,false);
                        ++rejected;
                    }
                }
                if (id == ARM9) for (uint32_t kind : kinds) for (bool immediate : {false,true})
                for (bool add : {false,true}) for (unsigned rd = 0; rd < 16; ++rd) {
                    reject(condition | BIT(21) | (immediate ? BIT(22) : 0) | (add ? BIT(23) : 0) |
                        (4<<16) | (rd<<12) | kind | (immediate ? 8 : 5),status,high,cond != 2,false);
                    ++rejected;
                }
                for (uint32_t kind : {0xD0U,0xF0U}) {
                    reject(condition | 0x01C41000 | kind,status,high,cond != 2,true); ++priority;
                }
                if (id == ARM9) for (uint32_t kind : kinds) {
                    reject(condition | 0x00E40000 | kind,status,high,cond != 2,true); ++priority;
                }
            }
            // Every addressing-bit combination has an even-Rd or scalar
            // control. ARM11's W=1 post-indexed aliases retain normal access.
            for (uint32_t mode : {0x10U,0x1FU}) for (bool execute : {false,true})
            for (unsigned fields = 0; fields < 16; ++fields) for (uint32_t kind : kinds) {
                bool pre = fields & 8, add = fields & 4, immediate = fields & 2, wb = fields & 1;
                if (id == ARM9 && !pre && wb) continue;
                cp.writeReg(id,1,0,0,0);
                if (id != ARM9) {
                    cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                    cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                }
                uint32_t opcode = (execute ? 0xE0000000 : 0) | (pre ? BIT(24) : 0) | (add ? BIT(23) : 0) |
                    (immediate ? BIT(22) : 0) | (wb ? BIT(21) : 0) | (4<<16) | kind | (immediate ? 8 : 5);
                mem.write<uint32_t>(id,code,opcode);
                for (unsigned n = 0; n < 64; ++n) mem.write<uint8_t>(id,data+n,0x80+n);
                uint32_t status = 0xA80F00C0 | mode;
                cpu.init(code,status); cpu.debugWriteRegister("r0",0xAABBCCDD); cpu.debugWriteRegister("r1",0x11223344);
                cpu.debugWriteRegister("r4",data+32); cpu.debugWriteRegister("r5",8);
                uint32_t address = data+32+(pre ? (add ? 8 : -8) : 0);
                bool load = kind != 0xB0 && kind != 0xF0;
                unsigned width = kind == 0xD0 || kind == 0xF0 ? 8 : kind == 0x1000D0 ? 1 : 2;
                auto expectedLoad = [&](unsigned offset, unsigned count) {
                    uint32_t value = 0;
                    for (unsigned n = 0; n < count; ++n) value |= (0x80+address-data+offset+n) << (8*n);
                    return value;
                };
                uint32_t expected = expectedLoad(0,std::min(width,4U));
                if (kind == 0x1000D0) expected |= 0xFFFFFF00;
                if (kind == 0x1000F0) expected |= 0xFFFF0000;
                check(session.advance(id) == "step" && cpu.debugPc() == code+4 && cpu.cpsr == status,
                      "Valid extra-transfer control trapped or changed state");
                check(cpu.debugReadRegister("r4") == data+32+(execute && (!pre || wb) ? (add ? 8 : -8) : 0) &&
                      cpu.debugReadRegister("r5") == 8,"Valid extra transfer used wrong offset/writeback");
                check(cpu.debugReadRegister("r0") == (execute && load ? expected : 0xAABBCCDD) &&
                      cpu.debugReadRegister("r1") == (execute && load && width == 8 ? expectedLoad(4,4) : 0x11223344),
                      "Valid extra transfer returned wrong value");
                for (unsigned n = 0; n < 64; ++n) {
                    uint8_t value = 0x80+n;
                    if (execute && !load && data+n >= address && data+n < address+width) {
                        unsigned byte = data+n-address;
                        value = (byte < 4 ? 0xAABBCCDD : 0x11223344) >> (8*(byte&3));
                    }
                    check(mem.read<uint8_t>(id,data+n) == value,"Valid extra transfer changed wrong memory bytes");
                }
                unchangedFaults(); ++controls;
            }
            cpu.halt(0xFF);
        }
    }
    check(rejected == 59904 && controls == 3648 && priority == 576,"Extra-transfer matrix lost coverage");
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testThumbBlxSuffixEncodings(ScriptSession& session) {
    // DDI0100I A7.1.17: BLX's second Thumb halfword must have bit 0 clear.
    // The suffix is decoded separately on these cores, even without a prefix.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    const uint32_t code = 0x20030000, target = 0x20080000;
    unsigned cases = 0;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = diagnostic ? TrapArm9 | TrapArm11 : 0; session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (unsigned i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
            cpu.unhalt(0xFF);
            for (bool high : {false,true}) for (uint32_t mode : {0x10U,0x1FU})
            for (unsigned suffix = 0; suffix < 2048; ++suffix) {
                cp.writeReg(id,1,0,0,high ? BIT(13) : 0);
                mem.write<uint16_t>(id,code,0xE800|suffix);
                if (id != ARM9) {
                    cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                    cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                }
                uint32_t status = 0xA80F00E0|mode;
                cpu.init(code,status); cpu.debugWriteRegister("lr",target);
                cpu.debugWriteRegister("r0",0x12345678);
                bool fault = suffix & 1;
                check(session.advance(id) == "step","Thumb BLX suffix did not step");
                check(cpu.debugPc() == (fault ? (high ? 0xFFFF0004U : 4U) : target+(suffix<<1)),
                      "Thumb BLX accepted an odd suffix or rejected a valid one");
                check(cpu.cpsr == (fault ? (status & ~0x3FU)|0x9B : status & ~BIT(5)) &&
                      cpu.debugReadRegister("lr") == code+(fault ? 2 : 3),"Thumb BLX suffix lost branch/exception context");
                if (fault) {
                    check(cpu.debugReadRegister("spsr") == status,"Thumb BLX suffix lost saved Thumb state");
                    cpu.debugWriteRegister("cpsr",status);
                    check(cpu.debugReadRegister("lr") == target,"Invalid Thumb BLX suffix overwrote caller LR");
                }
                check(cpu.debugReadRegister("r0") == 0x12345678,"Thumb BLX suffix changed a data register");
                if (id != ARM9) check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,5,0,1) == 0x100F &&
                    cp.readReg(id,6,0,0) == 0xCAFEBABE && cp.readReg(id,6,0,1) == 0xFA5EFA5E,
                    "Thumb BLX decode changed fault-register state");
                ++cases;
            }
            // Real two-halfword pairs, with the suffix at PC mod 4 = 2.
            // An invalid suffix preserves the intermediate LR from the prefix.
            const uint32_t pairCode = 0x20830000;
            for (bool high : {false,true}) for (uint32_t mode : {0x10U,0x1FU})
            for (uint16_t prefix : {0xF000,0xF3FF,0xF400,0xF7FF})
            for (uint16_t suffix : {0xE800,0xE801,0xEFFE,0xEFFF}) {
                cp.writeReg(id,1,0,0,high ? BIT(13) : 0);
                mem.write<uint16_t>(id,pairCode,prefix); mem.write<uint16_t>(id,pairCode+2,suffix);
                uint32_t status = 0xA80F00E0|mode;
                cpu.init(pairCode,status); cpu.debugWriteRegister("lr",0xC0DEF00D);
                int32_t upper = prefix & 0x7FF;
                if (upper & 0x400) upper -= 0x800;
                uint32_t intermediate = pairCode+4+upper*4096;
                check(session.advance(id) == "step" && cpu.debugPc() == pairCode+2 &&
                    cpu.debugReadRegister("lr") == intermediate && cpu.cpsr == status,
                    "Thumb BLX prefix produced wrong intermediate state");
                bool fault = suffix & 1;
                check(session.advance(id) == "step" &&
                    cpu.debugPc() == (fault ? (high ? 0xFFFF0004U : 4U) : intermediate+((suffix&0x7FF)<<1)) &&
                    cpu.cpsr == (fault ? (status & ~0x3FU)|0x9B : status & ~BIT(5)) &&
                    cpu.debugReadRegister("lr") == pairCode+(fault ? 4 : 5),
                    "Thumb BLX pair did not trap/branch at its suffix");
                if (fault) {
                    check(cpu.debugReadRegister("spsr") == status,"Invalid BLX pair lost saved state");
                    cpu.debugWriteRegister("cpsr",status);
                    check(cpu.debugReadRegister("lr") == intermediate,"Invalid BLX pair overwrote prefix LR");
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    check(cases == 82560,"Thumb BLX suffix matrix lost coverage");
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testReturnStateBanks(ScriptSession& session) {
    // DDI0100I A4.1.59/90; corrected SRS_RFE and PSR_EDGE captures.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    const uint32_t modes[] = {0x10,0x11,0x12,0x13,0x17,0x1B,0x1F};
    const int offsets[] = {-4,0,-8,4};
    const uint32_t code = 0x20030000, data = 0x20060000, target = code+0x100;
    unsigned cases = 0;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = diagnostic ? TrapArm9 | TrapArm11 : 0; session.start(true);
        auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (unsigned i = ARM11A; i < ARM9; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
            cpu.unhalt(0xFF);
            for (uint32_t source : modes) for (bool high : {false,true}) for (bool endian : {false,true})
            for (unsigned shape = 0; shape < 4; ++shape) for (bool wb : {false,true})
            for (bool store : {false,true}) for (unsigned selected = 0; selected < 7; ++selected)
            for (unsigned rn : {2U,13U}) {
                if (store && rn != 13) continue;
                bool fault = source == 0x10 || (store && source == 0x1F);
                cp.writeReg(id,1,0,0,BIT(1)|BIT(22)|(high ? BIT(13) : 0));
                for (unsigned n = 0; n < 512; ++n) mem.write<uint8_t>(id,data+n,0xCC);
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    cpu.debugWriteRegister("sp",data+64+bank*64);
                    cpu.debugWriteRegister("lr",0x12340000+modes[bank]);
                }
                uint32_t status = 0xA80F00C0|source|(endian ? BIT(9) : 0);
                cpu.init(code,status); cpu.debugWriteRegister("r2",data+32);
                if (source != 0x10 && source != 0x1F) cpu.debugWriteRegister("spsr",0x680503FF);
                unsigned targetBank = selected == 6 ? 0 : selected;
                uint32_t base = store ? data+64+targetBank*64 : cpu.debugReadRegister("r"+std::to_string(rn));
                uint32_t address = base+offsets[shape];
                uint32_t saved = 0x680500C0|modes[selected]|((selected&1) ? BIT(5) : 0)|((selected&2) ? BIT(9) : 0);
                if (high) saved &= ~BIT(4); // Read-as-one mode bit on the return route.
                uint32_t restored = saved|BIT(4), landing = target+((selected&1) ? 1 : 2);
                if (!store) for (unsigned n = 0; n < 8; ++n) {
                    unsigned byte = n&3;
                    uint32_t word = n < 4 ? landing : saved;
                    mem.write<uint8_t>(id,address+n,word >> (8*(endian ? 3-byte : byte)));
                }
                uint8_t before[512];
                for (unsigned n = 0; n < 512; ++n) before[n] = mem.read<uint8_t>(id,data+n);
                uint32_t link = cpu.debugReadRegister("lr");
                uint32_t opcode = (store ? 0xF84D0500|modes[selected] : 0xF8100A00|(rn<<16)) |
                    (shape<<23)|(wb ? BIT(21) : 0);
                mem.write<uint32_t>(id,code,opcode);
                cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                uint32_t tag = mem.memMap11[data>>12].tag;
                cpu.debugWriteRegister("pc",code);
                check(session.advance(id) == "step","Return-state bank instruction did not step");
                uint32_t expectedPc = fault ? (high ? 0xFFFF0004U : 4U) : store ? code+4 :
                    (restored & BIT(5)) ? landing&~1U : landing&~3U;
                if (cpu.debugPc() != expectedPc)
                    fprintf(stderr,"Return-state op=%08X src=%02X bank=%u E=%d pc=%08X expected=%08X\n",
                        opcode,source,selected,endian,cpu.debugPc(),expectedPc);
                check(cpu.debugPc() == expectedPc,"SRS/RFE rejected a valid mode or accepted an invalid source mode");
                check(cpu.cpsr == (fault ? (status & ~0x23FU)|0x9B : store ? status : restored),
                      "SRS/RFE restored wrong CPSR, mode or instruction state");
                if (fault) check(cpu.debugReadRegister("lr") == code+4 && cpu.debugReadRegister("spsr") == status,
                      "Rejected return-state instruction lost Undefined context");
                check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,5,0,1) == 0x100F &&
                      cp.readReg(id,6,0,0) == 0xCAFEBABE && cp.readReg(id,6,0,1) == 0xFA5EFA5E,
                      "SRS/RFE completion/Undefined changed fault registers");
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    bool changed = !fault && wb && (store ? bank == targetBank : rn == 13 &&
                        (modes[bank] == source || (bank == 0 && source == 0x1F)));
                    uint32_t expected = data+64+bank*64+(changed ? ((shape&1) ? 8 : -8) : 0);
                    check(cpu.debugReadRegister("sp") == expected,"Return-state writeback changed the wrong bank");
                }
                check(cpu.debugReadRegister("r2") == (rn == 2 && !fault && wb ?
                    base+((shape&1) ? 8 : -8) : data+32),"RFE used wrong general-register writeback");
                cpu.debugWriteRegister("cpsr",status);
                if (source != 0x1B || !fault) check(cpu.debugReadRegister("lr") == link,
                    "Return-state instruction changed source LR");
                for (unsigned n = 0; n < 512; ++n) {
                    uint8_t expected = before[n];
                    if (store && !fault && data+n >= address && data+n < address+8) {
                        unsigned byte = data+n-address;
                        expected = (byte < 4 ? link : 0x680503FF) >> (8*(endian ? 3-(byte&3) : byte&3));
                    }
                    check(mem.read<uint8_t>(id,data+n) == expected,"SRS/RFE changed wrong frame bytes");
                }
                check(mem.memMap11[data>>12].tag == tag+(store && !fault ? 2 : 0),
                      "Rejected/read-only return-state instruction wrote memory");
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    check(cases == 37632,"Return-state bank matrix lost coverage");
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testDoubleRegisterBanks(ScriptSession& session) {
    // Paired registers are architectural register numbers, including across
    // banked LR/PC. Restricted-form choices follow the latest LS_HALF_DUAL logs.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    const uint32_t modes[] = {0x10,0x11,0x12,0x13,0x17,0x1B,0x1F};
    const uint32_t code = 0x20030000, data = 0x20060000;
    unsigned cases = 0;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = diagnostic ? TrapArm9|TrapArm11 : 0; session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (unsigned i = 0; i < MAX_CPUS; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
            cpu.unhalt(0xFF); cp.writeReg(id,1,0,0,id == ARM9 ? 0 : BIT(1)|BIT(22));
            for (uint32_t mode : modes) for (bool endian : {false,true})
            for (unsigned rd : {0U,8U,12U,14U}) for (unsigned fields = 0; fields < 16; ++fields)
            for (unsigned overlap = 0; overlap < 3; ++overlap) for (bool store : {false,true})
            for (bool execute : {false,true}) {
                if (id == ARM9 && endian) continue;
                bool pre = fields&8, add = fields&4, immediate = fields&2, writeback = !pre || (fields&1);
                if (id == ARM9 && !pre && (fields&1)) continue;
                if (rd == 14 && overlap == 2) continue; // R15 base is outside this bank test.
                unsigned rn = overlap == 1 ? rd : overlap == 2 ? rd+1 : rd < 8 ? 10 : 2;
                unsigned rm = rd < 8 ? 12 : 6;
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    for (unsigned r = 8; r < 15; ++r)
                        cpu.debugWriteRegister("r"+std::to_string(r),0xC0000000+(bank<<16)+r);
                }
                uint32_t status = 0xA80F00C0|mode|(endian ? BIT(9) : 0);
                cpu.init(code,status);
                for (unsigned r = 0; r < 8; ++r) cpu.debugWriteRegister("r"+std::to_string(r),0xA0000000+r);
                cpu.debugWriteRegister("r"+std::to_string(rn),data+32);
                cpu.debugWriteRegister("r"+std::to_string(rm),8);
                uint32_t regs[15], expected[15], banks[6][7];
                for (unsigned r = 0; r < 15; ++r) regs[r] = expected[r] = cpu.debugReadRegister("r"+std::to_string(r));
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    for (unsigned r = 8; r < 15; ++r) banks[bank][r-8] = cpu.debugReadRegister("r"+std::to_string(r));
                }
                cpu.debugWriteRegister("cpsr",status);
                uint32_t base = regs[rn], address = base+(pre ? (add ? 8 : -8) : 0), newBase = base+(add ? 8 : -8);
                uint32_t landing = code+0x100+(add ? 1 : 2);
                uint32_t low = 0x11223344, high = rd == 14 ? landing : 0x55667788;
                for (unsigned n = 0; n < 64; ++n) mem.write<uint8_t>(id,data+n,0xCC);
                if (!store) for (unsigned n = 0; n < 8; ++n)
                    mem.write<uint8_t>(id,address+n,(n < 4 ? low : high) >> (8*(endian ? 3-(n&3) : n&3)));
                uint8_t before[64];
                for (unsigned n = 0; n < 64; ++n) before[n] = mem.read<uint8_t>(id,data+n);
                uint32_t opcode = (execute ? 0xE0000000 : 0)|(pre ? BIT(24) : 0)|(add ? BIT(23) : 0)|
                    (immediate ? BIT(22) : 0)|((fields&1) ? BIT(21) : 0)|(rn<<16)|(rd<<12)|
                    (store ? 0xF0 : 0xD0)|(immediate ? 8 : rm);
                mem.write<uint32_t>(id,code,opcode);
                uint32_t tag = (id == ARM9 ? mem.memMap9 : mem.memMap11)[data>>12].tag;
                cpu.debugWriteRegister("pc",code);
                check(session.advance(id) == "step","Doubleword bank instruction did not step");
                bool branch = execute && !store && rd == 14 && id == ARM9;
                uint32_t expectedPc = branch ? landing & (landing&1 ? ~1U : ~3U) : code+4;
                if (cpu.debugPc() != expectedPc)
                    fprintf(stderr,"Doubleword op=%08X cpu=%u mode=%02X pc=%08X expected=%08X\n",
                        opcode,i,mode,cpu.debugPc(),expectedPc);
                check(cpu.debugPc() == expectedPc && cpu.cpsr == (status|(branch && (landing&1) ? BIT(5) : 0)),
                      "Doubleword transfer branched/faulted incorrectly");
                if (execute) {
                    if (writeback) expected[rn] = newBase;
                    if (!store) {
                        expected[rd] = low;
                        if (id == ARM9 && writeback && rn == rd) expected[rd] = newBase;
                        if (rd != 14) expected[rd+1] = high;
                    }
                }
                for (unsigned r = 0; r < 8; ++r)
                    check(cpu.debugReadRegister("r"+std::to_string(r)) == expected[r],"Doubleword transfer changed wrong low register");
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    for (unsigned r = 8; r < 15; ++r) {
                        bool same = r < 13 ? (modes[bank] == 0x11) == (mode == 0x11) :
                            modes[bank] == mode || (bank == 0 && mode == 0x1F);
                        check(cpu.debugReadRegister("r"+std::to_string(r)) == (same ? expected[r] : banks[bank][r-8]),
                              "Doubleword transfer corrupted a banked register");
                    }
                }
                for (unsigned n = 0; n < 64; ++n) {
                    uint8_t value = before[n];
                    if (execute && store && data+n >= address && data+n < address+8) {
                        unsigned byte = data+n-address;
                        uint32_t word = byte < 4 ? regs[rd] : rd == 14 ? code+(id == ARM9 ? 12 : 8) : regs[rd+1];
                        value = word >> (8*(endian ? 3-(byte&3) : byte&3));
                    }
                    check(mem.read<uint8_t>(id,data+n) == value,"Doubleword store used a loaded/written-back operand or wrong PC");
                }
                check((id == ARM9 ? mem.memMap9 : mem.memMap11)[data>>12].tag == tag+(execute && store ? 2 : 0),
                      "Doubleword load/skipped instruction wrote memory");
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    check(cases == 86240,"Doubleword bank matrix lost coverage");
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testExclusiveRegisterBanks(ScriptSession& session) {
    // LS_UNPRED records odd pairs as Undefined and an r14 pair whose PC load
    // is ignored; its store uses the real PC-read value, not host adjacency.
    int system = session.systemType; unsigned trap = session.trapUnhandled;
    session.systemType = 2;
    const uint32_t modes[] = {0x10,0x11,0x12,0x13,0x17,0x1B,0x1F};
    const uint32_t code = 0x20030000, data = 0x20060000;
    unsigned cases = 0, reservations = 0;
    for (bool diagnostic : {false,true}) {
        session.trapUnhandled = diagnostic ? TrapArm9|TrapArm11 : 0; session.start(true);
        auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
        for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (unsigned i = ARM11A; i < ARM9; ++i) {
            CpuId id = CpuId(i); auto& cpu = core.arms[id];
            if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
            cpu.unhalt(0xFF);
            for (uint32_t mode : modes) for (bool endian : {false,true}) for (bool high : {false,true})
            for (unsigned pair : {0U,1U,3U,5U,7U,8U,9U,11U,12U,13U,14U,15U})
            for (bool store : {false,true}) for (bool reserved : {false,true}) for (bool execute : {false,true}) {
                if (!store && reserved) continue;
                cp.writeReg(id,1,0,0,BIT(1)|BIT(22)|(high ? BIT(13) : 0));
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    cpu.debugWriteRegister("sp",0xD0000000+bank);
                    cpu.debugWriteRegister("lr",0xC0000000+bank);
                }
                uint32_t status = 0xA80F00C0|mode|(endian ? BIT(9) : 0);
                cpu.init(code-4,status);
                for (unsigned r = 0; r < 13; ++r) cpu.debugWriteRegister("r"+std::to_string(r),0xA0000000+r);
                cpu.debugWriteRegister("r4",data);
                for (unsigned n = 0; n < 8; ++n)
                    mem.write<uint8_t>(id,data+n,(n < 4 ? 0x11223344 : 0x55667788) >> (8*(endian ? 3-(n&3) : n&3)));
                if (reserved) {
                    mem.write<uint32_t>(id,code-4,0xE1B46F9F); // LDREXD r6,r7,[r4].
                    cpu.debugWriteRegister("pc",code-4);
                    check(session.advance(id) == "step" && cpu.debugPc() == code,"Exclusive bank reservation setup failed");
                }
                // Odd pairs must be refused before even alignment/address checks.
                if ((pair&1) && endian) cpu.debugWriteRegister("r4",0xF0000001);
                uint32_t regs[15], expected[15];
                for (unsigned r = 0; r < 15; ++r) regs[r] = expected[r] = cpu.debugReadRegister("r"+std::to_string(r));
                uint32_t opcode = (execute ? 0xE0000000 : 0)|(store ? 0x01A43F90|pair : 0x01B40F9F|(pair<<12));
                mem.write<uint32_t>(id,code,opcode);
                cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                uint32_t tag = mem.memMap11[data>>12].tag;
                cpu.debugWriteRegister("pc",code);
                bool fault = execute && (pair&1), wrote = execute && store && reserved && !fault;
                check(session.advance(id) == "step","Exclusive bank instruction did not step");
                check(cpu.debugPc() == (fault ? (high ? 0xFFFF0004U : 4U) : code+4) &&
                    cpu.cpsr == (fault ? (status & ~0x23FU)|0x9B : status),
                    "Exclusive pair did not trap/complete at its instruction");
                if (fault) check(cpu.debugReadRegister("lr") == code+4 && cpu.debugReadRegister("spsr") == status,
                    "Exclusive pair lost Undefined context");
                check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,5,0,1) == 0x100F &&
                    cp.readReg(id,6,0,0) == 0xCAFEBABE && cp.readReg(id,6,0,1) == 0xFA5EFA5E,
                    "Exclusive pair decode changed fault registers");
                if (execute && !fault) {
                    if (store) expected[3] = reserved ? 0 : 1;
                    else { expected[pair] = 0x11223344; if (pair != 14) expected[pair+1] = 0x55667788; }
                }
                if (fault && mode == 0x1B) expected[14] = code+4;
                cpu.debugWriteRegister("cpsr",status);
                for (unsigned r = 0; r < 15; ++r)
                    check(cpu.debugReadRegister("r"+std::to_string(r)) == expected[r],"Exclusive pair corrupted destination/status/source bank");
                for (unsigned bank = 0; bank < 6; ++bank) {
                    cpu.debugWriteRegister("cpsr",0xC0|modes[bank]);
                    check(cpu.debugReadRegister("sp") == (modes[bank] == mode || (bank == 0 && mode == 0x1F) ? expected[13] : 0xD0000000+bank),
                        "Exclusive pair corrupted another bank's SP");
                    if (fault && modes[bank] == 0x1B) continue;
                    check(cpu.debugReadRegister("lr") == (modes[bank] == mode || (bank == 0 && mode == 0x1F) ? expected[14] : 0xC0000000+bank),
                        "Exclusive pair corrupted another bank's LR");
                }
                for (unsigned n = 0; n < 8; ++n) {
                    uint32_t word = n < 4 ? 0x11223344 : 0x55667788;
                    if (wrote) word = n < 4 ? regs[pair] : pair == 14 ? code+8 : regs[pair+1];
                    check(mem.read<uint8_t>(id,data+n) == uint8_t(word >> (8*(endian ? 3-(n&3) : n&3))),
                        "Exclusive pair used wrong source word/PC or wrote without a reservation");
                }
                check(mem.memMap11[data>>12].tag == tag+(wrote ? 2 : 0),"Failed/invalid exclusive pair wrote memory");
                if (execute && !fault && !store) {
                    cpu.debugWriteRegister("cpsr",status);
                    mem.write<uint32_t>(id,code+4,0xE1A43F96); // STREXD r3,r6,r7,[r4].
                    cpu.debugWriteRegister("pc",code+4);
                    check(session.advance(id) == "step" && cpu.debugReadRegister("r3") == 0,
                        "Completed LDREXD, including r14, failed to establish a reservation");
                    ++reservations;
                }
                ++cases;
            }
            cpu.halt(0xFF);
        }
    }
    check(cases == 16128 && reservations == 896,"Exclusive bank matrix lost coverage");
    session.systemType = system; session.trapUnhandled = trap; session.start(true);
}

static void testBankedPairAborts(ScriptSession& session) {
    // First/second-word faults must preserve the original base bank, including
    // when a partial LDRD loaded that base. Protected memory stays unchanged.
    int system = session.systemType; session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    const uint32_t code = 0x20030000, table = 0x20080000, coarse = 0x20090000, physical = 0x20060FFC;
    struct Case { uint32_t opcode; unsigned rd,rn; bool store,srs,rfe,wb; int offset; unsigned bank; };
    std::vector<Case> vectors;
    for (unsigned rd : {0U,8U,12U,14U}) for (unsigned overlap = 0; overlap < 3; ++overlap)
    for (unsigned shape = 0; shape < 3; ++shape) for (bool store : {false,true}) {
        if (rd == 14 && overlap == 2) continue;
        unsigned rn = overlap == 0 ? 2 : overlap == 1 ? rd : rd+1;
        vectors.push_back({(shape == 2 ? 0xE0C00008U : shape == 1 ? 0xE1E00008U : 0xE1C00008U)|
            (rn<<16)|(rd<<12)|(store ? 0xF0U : 0xD0U),rd,rn,store,false,false,shape != 0,shape == 2 ? 0 : 8,0});
    }
    const int offsets[] = {-4,0,-8,4};
    for (unsigned shape = 0; shape < 4; ++shape) for (bool wb : {false,true}) {
        for (unsigned bank : {0x1FU,0x11U,0x17U})
            vectors.push_back({0xF84D0500U|(shape<<23)|(wb ? BIT(21) : 0)|bank,0,13,true,true,false,wb,offsets[shape],bank});
        for (unsigned rn : {2U,13U})
            vectors.push_back({0xF8100A00U|(shape<<23)|(wb ? BIT(21) : 0)|(rn<<16),0,rn,false,false,true,wb,offsets[shape],0});
    }
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    unsigned cases = 0;
    for (unsigned i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF); cp.writeReg(id,1,0,0,0);
        if (id == ARM9) {
            for (unsigned region = 0; region < 8; ++region) cp.writeReg(id,6,region,0,0);
            cp.writeReg(id,6,0,0,code|23); cp.writeReg(id,5,0,3,3);
            cp.writeReg(id,1,0,0,1);
        } else {
            mem.write<uint32_t>(id,table+0x800,0x20000C02); mem.write<uint32_t>(id,table+0x1000,coarse|1);
            cp.writeReg(id,2,0,0,table); cp.writeReg(id,2,0,2,0); cp.writeReg(id,3,0,0,1);
            cp.writeReg(id,1,0,0,BIT(0)|BIT(1)|BIT(22)|BIT(23));
        }
        for (const auto& v : vectors) for (uint32_t mode : {0x13U,0x11U,0x1FU})
        for (unsigned faultWord = 0; faultWord < 2; ++faultWord) for (bool permission : {false,true})
        for (bool endian : {false,true}) {
            if (id == ARM9 && (endian || v.srs || v.rfe)) continue;
            if (v.srs && mode == 0x1F) continue;
            uint32_t first = id == ARM9 ? physical : 0x40000FFC, base = first-v.offset;
            for (unsigned page = 0; page < 2; ++page) {
                if (id == ARM9) cp.writeReg(id,6,page+1,0,page == faultWord && !permission ? 0 : (0x20060000+page*0x1000)|23);
                else mem.write<uint32_t>(id,coarse+page*4,(0x20060000+page*0x1000)|
                    (page == faultWord ? (permission ? 2U : 0U) : 0x32U));
            }
            if (id == ARM9) cp.writeReg(id,5,0,2,0x333 & ~(15U<<((faultWord+1)*4)));
            else cp.mmuInvalidate(id);
            uint32_t status = 0xA80F00C0|mode|(endian ? BIT(9) : 0);
            cpu.init(code,status);
            for (unsigned r = 0; r < 15; ++r) cpu.debugWriteRegister("r"+std::to_string(r),0xABCD0000+r);
            if (mode != 0x1F) cpu.debugWriteRegister("spsr",0x680503FF);
            if (v.srs) {
                cpu.debugWriteRegister("cpsr",0xC0|v.bank); cpu.debugWriteRegister("sp",base);
                cpu.debugWriteRegister("cpsr",status);
            } else cpu.debugWriteRegister("r"+std::to_string(v.rn),base);
            uint32_t regs[15];
            for (unsigned r = 0; r < 15; ++r) regs[r] = cpu.debugReadRegister("r"+std::to_string(r));
            for (unsigned n = 0; n < 8; ++n)
                mem.write<uint8_t>(id,physical+n,(n < 4 ? 0x11223344 : 0x55667788) >> (8*(endian ? 3-(n&3) : n&3)));
            mem.write<uint32_t>(id,code,v.opcode); cpu.debugWriteRegister("pc",code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10,"Banked pair did not take its data abort");
            check(cpu.debugReadRegister("lr") == code+8 && cpu.debugReadRegister("spsr") == status,
                "Banked pair abort saved wrong instruction/context");
            if (id != ARM9) check(cp.readReg(id,5,0,0) == ((permission ? 15U : 7U)|(v.store ? BIT(11) : 0)) &&
                cp.readReg(id,6,0,0) == first+faultWord*4 && cp.readReg(id,6,0,1) == code+8,
                "Banked pair abort reported wrong access/address/WFAR");
            cpu.debugWriteRegister("cpsr",status);
            for (unsigned r = 0; r < 15; ++r) {
                uint32_t expected = regs[r];
                if (!v.store && !v.rfe && faultWord == 1 && r == v.rd) expected = 0x11223344;
                if (!v.srs && r == v.rn) expected = base;
                check(cpu.debugReadRegister("r"+std::to_string(r)) == expected,
                    "Banked pair abort corrupted a destination or failed to restore the base");
            }
            if (v.srs) {
                cpu.debugWriteRegister("cpsr",0xC0|v.bank);
                check(cpu.debugReadRegister("sp") == base,"SRS abort changed its target bank's SP");
            }
            for (unsigned n = 0; n < 8; ++n) {
                uint32_t word = n < 4 ? 0x11223344 : 0x55667788;
                if (v.store && faultWord == 1 && n < 4) word = v.srs ? regs[14] : regs[v.rd];
                check(mem.read<uint8_t>(id,physical+n) == uint8_t(word >> (8*(endian ? 3-(n&3) : n&3))),
                    "Banked pair abort changed protected memory or stored a modified base");
            }
            ++cases;
        }
        cpu.halt(0xFF);
    }
    check(cases == 10200,"Banked pair abort matrix lost coverage");
    session.systemType = system; session.start(true);
}

static void testMemoryTypeAlignment(ScriptSession& session) {
    // DDI0360F 4.2.6 and corrected MEM_ATTR captures: U=1,A=0 admits
    // unaligned scalar accesses only to Normal memory, after TEX remapping.
    int system = session.systemType; session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& cp = core.cp15; auto& mem = core.memory;
    const uint32_t code = 0x20030000, table = 0x20000000, coarse = 0x20004000;
    const uint32_t physical = 0x20200000, virtualData = 0x50000000;
    struct Type { unsigned tex,cb; bool normal; };
    const Type types[] = {{0,0,false},{0,1,false},{2,0,false},{0,2,true},{0,3,true},{1,0,true},{1,3,true}};
    unsigned mapped = 0, flat = 0;
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (unsigned i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF);
        cp.writeReg(id,2,0,0,table); cp.writeReg(id,2,0,2,0);
        cp.writeReg(id,3,0,0,3|(1<<10)); // Code domain manager; data domain 5 client.
        mem.write<uint32_t>(id,table,0x00000C0E);
        mem.write<uint32_t>(id,table+0x200*4,0x20000C0E);
        for (bool mmu : {true,false}) for (bool page : {false,true})
        for (unsigned type = 0; type < 7; ++type) for (bool cache : {false,true}) {
            if ((!mmu && (page || type)) || (mmu && cache)) continue;
            const auto& t = types[type];
            if (page) {
                mem.write<uint32_t>(id,table+0x500*4,coarse|(5<<5)|1);
                for (unsigned n = 0; n < 2; ++n)
                    mem.write<uint32_t>(id,coarse+n*4,(physical+n*0x1000)|0x32|(t.tex<<6)|(t.cb<<2));
            } else mem.write<uint32_t>(id,table+0x500*4,physical|0xC02|(5<<5)|(t.tex<<12)|(t.cb<<2));
            cp.mmuInvalidate(id);
            for (unsigned remap = 0; remap < 3; ++remap) {
                unsigned index = ((t.tex&1)<<2)|t.cb;
                uint32_t prrr = (0x98AA4 & ~(3U<<(index*2)))|((remap == 2 ? 2U : 1U)<<(index*2));
                cp.writeReg(id,10,2,0,prrr); cp.writeReg(id,10,2,1,0x44E048E0);
                bool normal = remap ? remap == 2 : mmu && t.normal;
                for (bool strict : {false,true}) for (bool thumb : {false,true})
                for (bool big : {false,true}) for (bool user : {false,true}) for (bool write : {false,true})
                for (unsigned size : {1U,2U,4U}) for (unsigned off : {0U,1U,2U,3U,0x3FFU,0xFFFU}) {
                    uint32_t control = BIT(22)|BIT(23)|(mmu ? BIT(0) : 0)|(cache ? BIT(2) : 0)|
                        (strict ? BIT(1) : 0)|(remap ? BIT(28) : 0);
                    cp.writeReg(id,1,0,0,control);
                    uint32_t address = (mmu ? virtualData : physical)+off, backing = physical+off;
                    uint32_t opcode = thumb ? (size == 1 ? (write ? 0x7010 : 0x7810) :
                        size == 2 ? (write ? 0x8010 : 0x8810) : (write ? 0x6010 : 0x6810)) :
                        size == 1 ? (write ? 0xE5C20000 : 0xE5D20000) :
                        size == 2 ? (write ? 0xE1C200B0 : 0xE1D200B0) : (write ? 0xE5820000 : 0xE5920000);
                    mem.write<uint32_t>(id,code,opcode);
                    for (unsigned n = 0; n < 32; ++n) mem.write<uint8_t>(id,backing-8+n,0x20+n);
                    uint32_t status = 0xA80F00C0|(user ? 0x10 : 0x1F)|(thumb ? BIT(5) : 0)|(big ? BIT(9) : 0);
                    cpu.init(code,status); cpu.debugWriteRegister("r0",0xAABBCCDD); cpu.debugWriteRegister("r2",address);
                    cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x140F);
                    cp.writeReg(id,6,0,0,0xCAFEBABE); cp.writeReg(id,6,0,1,0xFA5EFA5E);
                    uint32_t tags[] = {mem.memMap11[physical>>12].tag,mem.memMap11[(physical>>12)+1].tag};
                    bool fault = (address&(size-1)) && (strict || !normal);
                    check(session.advance(id) == "step","Memory-type alignment instruction did not step");
                    if (cpu.debugPc() != (fault ? 0x10U : code+(thumb ? 2 : 4)))
                        fprintf(stderr,"Type alignment cpu=%u M=%d page=%d type=%u TRE=%u A=%d op=%08X addr=%08X pc=%08X\n",
                            i,mmu,page,type,remap,strict,opcode,address,cpu.debugPc());
                    check(cpu.debugPc() == (fault ? 0x10U : code+(thumb ? 2 : 4)),
                        "Device/SO unaligned access completed or a Normal/aligned control faulted");
                    check(cpu.cpsr == (fault ? (status & ~0x23FU)|0x197 : status),
                        "Memory-type alignment corrupted CPU state");
                    if (fault) {
                        check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code+8 &&
                            cp.readReg(id,5,0,0) == (1U|(write ? BIT(11) : 0)) && cp.readReg(id,6,0,0) == address &&
                            cp.readReg(id,6,0,1) == code+(thumb ? 4 : 8),"Memory-type alignment lost fault/return context");
                        check(mem.memMap11[physical>>12].tag == tags[0] && mem.memMap11[(physical>>12)+1].tag == tags[1],
                            "Rejected boundary-crossing access modified memory tags");
                    } else check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,6,0,0) == 0xCAFEBABE &&
                        cp.readReg(id,6,0,1) == 0xFA5EFA5E,"Allowed scalar access changed fault state");
                    check(cp.readReg(id,5,0,1) == 0x100F && cpu.debugReadRegister("r2") == address,
                        "Memory-type alignment modified base or instruction fault state");
                    uint32_t loaded = 0;
                    for (unsigned n = 0; n < size; ++n) loaded |= (0x28+n)<<(8*(big ? size-1-n : n));
                    check(cpu.debugReadRegister("r0") == (!fault && !write ? loaded : 0xAABBCCDD),
                        "Memory-type alignment fault changed a destination or load byte order");
                    for (unsigned n = 0; n < 32; ++n) {
                        uint8_t expected = 0x20+n;
                        if (!fault && write && n >= 8 && n < 8+size)
                            expected = 0xAABBCCDD >> (8*(big ? size-1-(n-8) : n-8));
                        check(mem.read<uint8_t>(id,backing-8+n) == expected,"Memory-type access changed wrong bytes");
                    }
                    if (mmu) ++mapped; else ++flat;
                }
            }
        }
        cp.writeReg(id,1,0,0,0); cpu.halt(0xFF);
    }
    check(mapped == 96768 && flat == 13824,"Memory-type alignment matrix lost coverage");
    session.systemType = system; session.start(true);
}

static void testFaultRegisterHandler(ScriptSession& session) {
    // DDI0360F Table 5-12 and the newest paired EXC_ENTRY-SYS captures,
    // cases 66-68: preset markers discriminate real WFAR writes from stale data.
    int system = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, second = 0x20004000, code = 0x20030000;
    const uint32_t record = 0x20060000, marker = 0xFA5EFA5E, backing = 0x20201000;
    const uint32_t handler[] = {0xEE158F10,0xE5868000,0xEE158F30,0xE5868004,
        0xEE168F10,0xE5868008,0xEE168F30,0xE586800C,0xE10F8000,0xE5868010,
        0xE14F8000,0xE5868014,0xE586E018,0xE25EF008}; // fault_register_handler.s.
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    mem.write<uint32_t>(ARM11A,table,0x20100C02); // Low vectors.
    mem.write<uint32_t>(ARM11A,table+0x800,0x20000C02); // Identity code/record.
    mem.write<uint32_t>(ARM11A,table+0x3FFC,0x20100C02); // High vectors.
    for (unsigned i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF);
        for (unsigned fs : {1U,3U,5U,6U,7U,8U,9U,11U,12U,13U,14U,15U})
        for (bool thumb : {false,true}) for (bool write : {false,true})
        for (bool high : {false,true}) for (bool user : {false,true}) for (bool fcse : {false,true}) {
            cp.writeReg(id,1,0,0,0); cp.writeReg(id,13,0,0,fcse ? 0x40000000 : 0);
            uint32_t address = (fcse ? 0x00401000 : 0x40001000) + (fs == 1 ? 2 : 0);
            uint32_t modified = fcse ? address | 0x40000000 : address;
            if (fcse) mem.write<uint32_t>(id,table+0x1000,0x20100C02); // Relocated low vectors.
            uint32_t first = table + (modified >> 18);
            bool page = fs == 6 || fs == 7 || fs == 11 || fs == 14 || fs == 15;
            uint32_t section = 0x20201CE2, small = backing | 0x72; // Normal NC, AP=3, domain 7.
            if (fs == 3) section &= ~BIT(10); // AFE: AP[0] clear.
            if (fs == 6) small &= ~BIT(4);
            if (fs == 13) section &= ~0xC00U; // AP=0, S=R=0: no access.
            if (fs == 15) small &= ~0x30U;
            if (fs == 8) section = 0x1FF00CE2; // Unmapped DSP WRAM, Strongly-ordered.
            mem.write<uint32_t>(id,first,fs == 5 ? 0 : page ?
                (fs == 14 ? 0x1FF00000 : second) | 0xE1 : section);
            mem.write<uint32_t>(id,second+4,fs == 7 ? 0 : small);
            mem.write<uint32_t>(id,code,thumb ? (write ? 0x600A : 0x680A) : (write ? 0xE5812000 : 0xE5912000));
            uint32_t vector = high ? 0xFFFF0010 : 0x10;
            uint32_t vectorPhysical = high ? 0x201F0010 : 0x20100010;
            for (unsigned n = 0; n < sizeof(handler)/sizeof(*handler); ++n)
                mem.write<uint32_t>(id,vectorPhysical+n*4,handler[n]);
            for (unsigned n = 0; n < 7; ++n) mem.write<uint32_t>(id,record+n*4,0xBAD00000+n);
            cp.writeReg(id,2,0,0,table);
            cp.writeReg(id,3,0,0,1 | ((fs == 9 || fs == 11) ? 0 : BIT(14)));
            uint32_t control = BIT(23)|BIT(22)|1|(high ? BIT(13) : 0)|
                (fs == 1 ? BIT(1) : 0)|((fs == 3 || fs == 6) ? BIT(29) : 0);
            cp.mmuInvalidate(id); cp.writeReg(id,1,0,0,control);
            uint32_t status = 0xA80000C0 | (user ? 0x10 : 0x1F) | (thumb ? BIT(5) : 0);
            cpu.init(code,status); cpu.debugWriteRegister("r1",address);
            cpu.debugWriteRegister("r2",0xD00DFEED); cpu.debugWriteRegister("r6",record);
            // A first-level external walk failure requires code, vectors and
            // the save area to remain usable from their cached translations.
            cp.getReadPtr(id,vector); cp.getReadPtr(id,record,false);
            if (fs == 12) cp.writeReg(id,2,0,0,0x1FF00000);
            cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x1002);
            cp.writeReg(id,6,0,0,marker); cp.writeReg(id,6,0,1,marker);
            // Debugger faults never commit the guest's architectural registers.
            try { if (write) cp.write<uint32_t>(id,address,0); else cp.read<uint32_t>(id,address);
                check(false,"Fault-register debugger preflight unexpectedly succeeded"); }
            catch (const ArmMemoryFault&) {}
            check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,5,0,1) == 0x1002 &&
                cp.readReg(id,6,0,0) == marker && cp.readReg(id,6,0,1) == marker,
                "Debugger inspection changed fault registers before guest abort");
            check(session.advance(id) == "step" && cpu.debugPc() == vector,"Fault-register probe did not enter handler");
            uint32_t domain = fs == 1 || fs == 3 || fs == 5 || fs == 12 ? 0 : 0x70;
            uint32_t expected = fs | domain | (write ? BIT(11) : 0);
            for (unsigned n = 0; n < 13; ++n)
                check(session.advance(id) == "step" && cpu.debugPc() == vector+(n+1)*4,
                    "Fault-register guest handler could not save its record");
            check(mem.read<uint32_t>(id,record) == expected && mem.read<uint32_t>(id,record+4) == 0x1002 &&
                mem.read<uint32_t>(id,record+8) == modified,"Guest handler saved incorrect DFSR/IFSR/FAR");
            check(mem.read<uint32_t>(id,record+12) == code+(thumb ? 4 : 8),
                "Guest handler saved stale WFAR after a precise data fault");
            check(mem.read<uint32_t>(id,record+16) == ((status & ~0x3FU)|0x197) &&
                mem.read<uint32_t>(id,record+20) == status && mem.read<uint32_t>(id,record+24) == code+8 &&
                cpu.debugReadRegister("r2") == 0xD00DFEED && cpu.debugReadRegister("r1") == address,
                "Guest handler lost abort context or committed the failed transfer");
            // Repair the cause and execute the guest's real return/retry. A
            // successful retry must leave its just-recorded fault state intact.
            cp.writeReg(id,2,0,0,table); cp.writeReg(id,3,0,0,1|BIT(14));
            mem.write<uint32_t>(id,first,0x20201CE2); cp.mmuInvalidate(id);
            cp.writeReg(id,1,0,0,control & ~(BIT(1)|BIT(29)));
            cpu.debugWriteRegister("r1",address & ~3U);
            mem.write<uint32_t>(id,backing,0x12345678);
            check(session.advance(id) == "step" && cpu.debugPc() == code && cpu.cpsr == status &&
                session.advance(id) == "step" && cpu.debugPc() == code+(thumb ? 2 : 4),
                "Fault-register handler failed to return/retry after repair");
            check(write ? mem.read<uint32_t>(id,backing) == 0xD00DFEED : cpu.debugReadRegister("r2") == 0x12345678,
                "Fault-register retry used incorrect backing data");
            check(cp.readReg(id,5,0,0) == expected && cp.readReg(id,5,0,1) == 0x1002 &&
                cp.readReg(id,6,0,0) == modified && cp.readReg(id,6,0,1) == code+(thumb ? 4 : 8),
                "Successful retry changed the saved fault-register state");
        }
        // Instruction-side exceptions, UND/SVC and a condition-failed access
        // retain the preset data fault registers rather than writing a PC.
        for (unsigned kind = 0; kind < 5; ++kind) for (bool thumb : {false,true})
        for (bool high : {false,true}) for (bool user : {false,true}) {
            if (thumb && kind == 4) continue;
            cp.writeReg(id,1,0,0,0); cp.writeReg(id,13,0,0,0);
            cp.writeReg(id,2,0,0,table); cp.writeReg(id,3,0,0,1);
            mem.write<uint32_t>(id,table+0x1C00,0); // Unmapped prefetch target.
            const uint32_t arm[] = {0xE7F000F0,0xEF000000,0xE1200070,0,0x05912000};
            const uint16_t small[] = {0xDE00,0xDF00,0xBE00,0};
            mem.write<uint32_t>(id,code,thumb ? small[kind] : arm[kind]);
            cp.mmuInvalidate(id); cp.writeReg(id,1,0,0,BIT(23)|1|(high ? BIT(13) : 0));
            cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x100F);
            cp.writeReg(id,6,0,0,marker); cp.writeReg(id,6,0,1,marker);
            uint32_t status = 0xA80000C0|(user ? 0x10 : 0x1F)|(thumb ? BIT(5) : 0);
            cpu.init(kind == 3 ? 0x70000000 : code,status);
            cpu.debugWriteRegister("r1",0x70000000); cpu.debugWriteRegister("r2",0xD00DFEED);
            uint32_t vector = kind == 0 ? 4 : kind == 1 ? 8 : 12;
            check(session.advance(id) == "step" && cpu.debugPc() ==
                (kind == 4 ? code+4 : (high ? 0xFFFF0000 : 0)+vector),
                "Fault-register preservation control selected incorrect exception");
            if (cp.readReg(id,5,0,0) != 0x877 || cp.readReg(id,6,0,0) != marker ||
                cp.readReg(id,6,0,1) != marker || cp.readReg(id,5,0,1) !=
                (kind == 2 ? 2U : kind == 3 ? 5U : 0x100FU) || cpu.debugReadRegister("r2") != 0xD00DFEED)
                fprintf(stderr,"Fault preservation cpu=%u kind=%u T=%d V=%d user=%d DFSR=%08X IFSR=%08X FAR=%08X WFAR=%08X r2=%08X\n",
                    i,kind,thumb,high,user,cp.readReg(id,5,0,0),cp.readReg(id,5,0,1),cp.readReg(id,6,0,0),
                    cp.readReg(id,6,0,1),cpu.debugReadRegister("r2"));
            check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,6,0,0) == marker &&
                cp.readReg(id,6,0,1) == marker && cp.readReg(id,5,0,1) ==
                (kind == 2 ? 2U : kind == 3 ? 5U : 0x100FU) && cpu.debugReadRegister("r2") == 0xD00DFEED,
                "Instruction exception or skipped access changed data fault state");
            if (kind < 4) {
                uint32_t entry = (status & ~0x3FU)|BIT(7)|(kind == 0 ? 0x1B : kind == 1 ? 0x13 : 0x117);
                uint32_t expectedLr = kind == 3 ? 0x70000004 : code + (kind == 2 || !thumb ? 4 : 2);
                check(cpu.debugReadRegister("lr") == expectedLr && cpu.debugReadRegister("spsr") == status && cpu.cpsr == entry,
                    "Instruction exception saved incorrect LR/SPSR or entry state");
            } else check(cpu.cpsr == status,"Condition-failed data access changed CPSR");
        }
        cp.writeReg(id,1,0,0,0); cp.writeReg(id,13,0,0,0); cpu.halt(0xFF);
    }
    // ARM9 has no IFSR, but shares the BKPT decoder and also returns +4 from
    // a Thumb breakpoint. Reserved CPSR bit 8 is preserved instead of adding
    // the ARM11 A mask on this entry.
    auto& cpu9 = core.arms[ARM9]; cpu9.unhalt(0xFF);
    for (bool thumb : {false,true}) for (bool high : {false,true}) for (bool user : {false,true})
    for (bool masked : {false,true}) {
        cp.writeReg(ARM9,1,0,0,high ? BIT(13) : 0);
        mem.write<uint32_t>(ARM9,code,thumb ? 0xBE00 : 0xE1200070);
        uint32_t status = 0xA80000C0|(user ? 0x10 : 0x1F)|(thumb ? BIT(5) : 0)|(masked ? BIT(8) : 0);
        cpu9.init(code,status);
        check(session.advance(ARM9) == "step" && cpu9.debugPc() == (high ? 0xFFFF000CU : 0xCU) &&
            cpu9.debugReadRegister("lr") == code+4 && cpu9.debugReadRegister("spsr") == status &&
            cpu9.cpsr == ((status & ~0x3FU)|0x97),"ARM9 BKPT return or reserved-bit state incorrect");
    }
    session.systemType = system; session.start(true);
}

static void testExternalAbortTiming(ScriptSession& session) {
    // Latest paired EXT_ABORT-SYS captures: 261020-214209/-214800,
    // build 7e4d611e75e1. The instructions match external_abort_ops.s.
    int system = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, code = 0x20030000, target = 0x40000004, marker = 0xFA5EFA5E;
    struct Operation { uint32_t opcode; bool write, swap, prefetch; };
    const Operation operations[] = {{0xE5912000,false,false,false},{0xE5D12000,false,false,false},
        {0xE1D120B0,false,false,false},{0xE1C120D0,false,false,false},{0xE891000C,false,false,false},
        {0xE1912F9F,false,false,false},{0xF5D1F000,false,false,true},{0xE5812000,true,false,false},
        {0xE5C12000,true,false,false},{0xE1012093,true,true,false}};
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    mem.write<uint32_t>(ARM11A,table,0x20000C02);
    mem.write<uint32_t>(ARM11A,table+0x800,0x20000C02);
    mem.write<uint32_t>(ARM11A,table+0x10,0xEAFFFFFE);
    auto prepare = [&](CpuId id,unsigned type,bool cache,uint32_t opcode,uint32_t status) {
        auto& cpu = core.arms[id];
        cp.writeReg(id,1,0,0,0);
        const uint32_t attributes[] = {0,4,0x1000,12}; // SO, shared Device, Normal NC, Normal WB.
        mem.write<uint32_t>(id,table+0x1000,0xC02 | attributes[type]);
        mem.write<uint32_t>(id,code,opcode);
        mem.write<uint32_t>(id,code+4,0xEE070F9A); // DSB.
        mem.write<uint32_t>(id,code+8,0xE3A04001); // MOV r4,#1; must not execute before an unmasked abort.
        mem.write<uint32_t>(id,code+12,0xF1080100); // CPSIE A.
        mem.write<uint32_t>(id,code+16,0xE3A05002);
        cp.writeReg(id,2,0,0,table); cp.writeReg(id,3,0,0,3);
        cp.mmuInvalidate(id); cp.writeReg(id,1,0,0,BIT(23)|1|(cache ? BIT(2) : 0));
        cp.writeReg(id,5,0,0,0x877); cp.writeReg(id,5,0,1,0x1005);
        cp.writeReg(id,6,0,0,marker); cp.writeReg(id,6,0,1,marker);
        mem.write<uint32_t>(id,0x10140100,1);
        cpu.debugWriteRegister("r0",0); cpu.debugWriteRegister("r1",target);
        cpu.debugWriteRegister("r2",0xAABBCCDD); cpu.debugWriteRegister("r3",0x12345678);
        cpu.debugWriteRegister("r4",0); cpu.debugWriteRegister("r5",0);
        cpu.init(code,status);
    };
    for (unsigned i = ARM11A; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[id];
        if (i >= ARM11C) core.interrupts.writeCfg11MpBootcnt(i,1);
        cpu.unhalt(0xFF);
        for (unsigned type : {1U,0U,2U,3U}) for (bool cache : {false,true})
        for (const auto& op : operations) for (bool masked : {false,true}) {
            uint32_t status = 0xA00000DF | (masked ? BIT(8) : 0);
            prepare(id,type,cache,op.opcode,status);
            bool wb = type == 3 && cache;
            bool precise = type == 0 || (op.swap && !wb);
            uint32_t tag = mem.memMap11[0].tag;
            check(session.advance(id) == "step","External abort access failed to step");
            if (op.prefetch) {
                check(cpu.debugPc() == code+4 && session.advance(id) == "step" && cpu.debugPc() == code+8 &&
                    session.advance(id) == "step" && cpu.debugPc() == code+12,
                    "PLD generated an external abort");
                check(mem.read<uint32_t>(id,0x10140100) == (wb ? 0x10001U : 1U),"PLD null-page bus visibility incorrect");
                check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,6,0,0) == marker && cp.readReg(id,6,0,1) == marker,
                    "PLD changed data-fault registers");
                continue;
            }
            if (!precise) {
                check(cpu.debugPc() == code+4 && (cpu.cpsr&31) == 0x1F,"External abort ignored memory type and aborted synchronously");
                check(cp.readReg(id,5,0,0) == 0x877,"Deferred external abort recorded DFSR before delivery");
                if (masked || op.write || wb) {
                    check(session.advance(id) == "step" && cpu.debugPc() == code+8,"Buffered/masked abort prevented DSB from retiring");
                }
                if (masked) {
                    check(session.advance(id) == "step" && cpu.debugPc() == code+12 && cpu.debugReadRegister("r4") == 1,
                        "CPSR.A failed to hold the pending external abort");
                    // Debugger reads must still fail synchronously and must not
                    // replace the guest's already pending read/write cause.
                    try { cp.read<uint32_t>(id,target); check(false,"Debugger access swallowed external abort"); }
                    catch (const ArmMemoryFault& fault) { check(fault.status == 0x1008,"Debugger external status incorrect"); }
                    check(session.advance(id) == "step" && cpu.debugPc() == code+16 && !(cpu.cpsr&BIT(8)),
                        "CPSIE A failed to expose the pending external abort");
                }
                check(session.advance(id) == "step" && cpu.debugPc() == 0x10,"Pending external abort was not delivered");
            }
            uint32_t interrupted = precise ? code : masked ? code+16 : op.write || wb ? code+8 : code+4;
            uint32_t expected = precise ? 0x1008 | (op.write ? BIT(11) : 0) : 0x1406 | (op.write && !wb ? BIT(11) : 0);
            if (cpu.debugPc() != 0x10 || cp.readReg(id,5,0,0) != expected) fprintf(stderr,
                "External abort cpu=%u type=%u C=%d opcode=%08X masked=%d pc=%08X DFSR=%08X expected=%08X\n",
                i,type,cache,op.opcode,masked,cpu.debugPc(),cp.readReg(id,5,0,0),expected);
            check(cpu.debugPc() == 0x10 && cp.readReg(id,5,0,0) == expected,"External abort precision/WnR/ExT mismatch");
            check(cp.readReg(id,6,0,0) == (precise ? target : marker) &&
                  cp.readReg(id,6,0,1) == (precise ? code+8 : marker),"External abort FAR/WFAR update mismatch");
            check(cpu.debugReadRegister("lr") == interrupted+8 &&
                  cpu.debugReadRegister("spsr") == (masked && !precise ? status & ~BIT(8) : status) && (cpu.cpsr&BIT(8)),
                  "External abort return state or A mask incorrect");
            check(cpu.debugReadRegister("r5") == 0 && cp.readReg(id,5,0,1) == 0x1005 && mem.memMap11[0].tag == tag,
                  "External abort committed a write or changed unrelated fault state");
            if (precise) check(cpu.debugReadRegister("r2") == 0xAABBCCDD,"Precise external abort changed destination");
            check(mem.read<uint32_t>(id,0x10140100) == 0x10001,"External abort did not latch null access");
        }
        // Thumb instruction boundaries preserve T in SPSR and return past the
        // completed load, without imposing an instruction-word-size delay.
        for (unsigned type : {1U,2U}) {
            prepare(id,type,false,0x46C0680A,0xA00000FF); // LDR r2,[r1]; NOP.
            check(session.advance(id) == "step" && cpu.debugPc() == code+2 &&
                  session.advance(id) == "step" && cpu.debugPc() == 0x10 &&
                  cpu.debugReadRegister("lr") == code+10 && cpu.debugReadRegister("spsr") == 0xA00000FF &&
                  cp.readReg(id,5,0,0) == 0x1406 && cp.readReg(id,6,0,0) == marker && cp.readReg(id,6,0,1) == marker,
                  "Thumb imprecise external abort boundary/context incorrect");
        }
        // TRE uses the remapped type/policy rather than the descriptor's C/B
        // bits. In particular, remapping an SO descriptor can defer a load.
        for (unsigned type : {0U,1U,2U}) {
            prepare(id,0,true,0xE5912000,0xA00000DF);
            cp.writeReg(id,10,2,0,type); cp.writeReg(id,10,2,1,BIT(0));
            cp.writeReg(id,1,0,0,BIT(28)|BIT(23)|BIT(2)|1);
            check(session.advance(id) == "step","Remapped external abort failed to step");
            if (type) {
                check(cpu.debugPc() == code+4,"External abort ignored remapped memory type");
                if (type == 2) check(session.advance(id) == "step" && cpu.debugPc() == code+8,
                    "External abort ignored remapped inner WB policy");
                check(session.advance(id) == "step","Remapped pending abort failed to step");
            }
            check(cpu.debugPc() == 0x10 && cp.readReg(id,5,0,0) == (type ? 0x1406U : 0x1008U),
                "Remapped external abort status incorrect");
        }
        cp.writeReg(id,10,2,0,0x98AA4); cp.writeReg(id,10,2,1,0x44E048E0);
        // A buffered failure matures while the following instruction retires.
        // Neither WFI spelling nor WFE may strand that now-ready abort.
        for (uint32_t wait : {0xEE070F90U,0xE320F003U,0xE320F002U}) {
            prepare(id,1,false,0xE5812000,0xA00000DF);
            mem.write<uint32_t>(id,code+4,wait); cpu.debugRefreshPipeline();
            check(session.advance(id) == "step" && cpu.debugPc() == code+4 &&
                  session.advance(id) == "step" && cpu.debugPc() == code+8 && !cpu.halted &&
                  session.advance(id) == "step" && cpu.debugPc() == 0x10 && cp.readReg(id,5,0,0) == 0x1C06,
                  "Pending external abort was stranded by WFI/WFE");
        }
        // Data callbacks run after instruction execution. Logical inspection
        // from that callback must raise a host error, retain the pending guest
        // write cause, and never generate another watchpoint notification.
        prepare(id,1,false,0xE5812000,0xA00001DF);
        mem.write<uint32_t>(id,code+4,0xE5976000); // LDR r6,[r7], a successful watched load.
        mem.write<uint32_t>(id,code+8,0xF1080100); // CPSIE A.
        cpu.debugWriteRegister("r7",code+0x100); cpu.debugRefreshPipeline();
        const char* names[] = {"ARM11A","ARM11B","ARM11C","ARM11D"};
        std::string callback = std::string("abortCallbackCount=0; local cpu=emu:getCPU('")+names[i]+"'); "
            "abortBadWatch=cpu:setWatchpoint(function() error('failed bus access triggered callback') end, "
            "0x40000004,C.WATCHPOINT_TYPE.RW); "
            "abortGoodWatch=cpu:setWatchpoint(function() abortCallbackCount=abortCallbackCount+1; "
            "assert(not pcall(function() cpu:read32(0x40000004) end)); "
            "assert(not pcall(function() cpu:write32(0x40000004,0) end)) end, "
            "0x20030100,C.WATCHPOINT_TYPE.READ)";
        check(session.runString(callback),"External abort inspection callback setup failed");
        check(session.advance(id) == "step" && cpu.debugPc() == code+4 &&
              session.advance(id) == "step" && cpu.debugPc() == code+8 &&
              session.runString("assert(abortCallbackCount==1)"),"External abort callback inspection failed");
        check(cp.readReg(id,5,0,0) == 0x877 && cp.readReg(id,6,0,0) == marker && cp.readReg(id,6,0,1) == marker &&
              session.advance(id) == "step" && cpu.debugPc() == code+12 &&
              session.advance(id) == "step" && cpu.debugPc() == 0x10 && cp.readReg(id,5,0,0) == 0x1C06,
              "Callback inspection corrupted pending guest abort state");
        check(session.runString(std::string("local cpu=emu:getCPU('")+names[i]+"'); "
            "cpu:clearBreakpoint(abortGoodWatch); cpu:clearBreakpoint(abortBadWatch)"),"Abort watchpoint cleanup failed");
        // CPU initialization drops pending errors; a masked error on one core
        // cannot interrupt a different ARM11 or a newly initialized context.
        prepare(id,1,false,0xE5912000,0xA00001DF);
        check(session.advance(id) == "step" && cpu.debugPc() == code+4,"Masked load did not retire");
        CpuId other = CpuId((i+1)%4); auto& peer = core.arms[other];
        if (other >= ARM11C) core.interrupts.writeCfg11MpBootcnt(other,1);
        cp.writeReg(other,1,0,0,0); peer.unhalt(0xFF); peer.init(code+8,0xA00000DF);
        check(session.advance(other) == "step" && peer.debugPc() == code+12,"Pending abort leaked to a peer core");
        peer.halt(0xFF);
        cpu.init(code+8,0xA00000DF);
        check(session.advance(id) == "step" && cpu.debugPc() == code+12,"CPU init retained an imprecise external abort");
        cp.writeReg(id,1,0,0,0); cpu.halt(0xFF);
    }
    mem.write<uint32_t>(ARM11A,0x10140100,0);
    session.systemType = system; session.start(true);
}

static void testPhysicalDecode(ScriptSession& session) {
    int system=session.systemType;session.systemType=2;session.start(true);
    auto& core=*session.core;auto& mem=core.memory;auto& cp=core.cp15;
    const uint32_t code=0x20030000,table=0x20000000,marker=0xFA5EFA5E;
    const uint32_t holes[]={0xF0000000,0xE0000000,0x80000000,0x40000000,0x30000000,
        0xFFF00000,0x0FFFF000,0x08600000,0x18600000,0x1F400000,0x1FEFF000,0x00020000};
    for(unsigned n=0;n<MAX_CPUS;++n)core.arms[n].halt(0xFF);
    mem.write<uint32_t>(ARM11A,table,0x20000C02);
    mem.write<uint32_t>(ARM11A,table+0x800,0x20000C02);
    mem.write<uint32_t>(ARM11A,table+0x3FFC,0x20000C02);
    for(unsigned n=0;n<MAX_CPUS;++n) {
        CpuId id=CpuId(n);auto& cpu=core.arms[id];
        if(n==ARM11C||n==ARM11D)core.interrupts.writeCfg11MpBootcnt(n,1);
        cpu.unhalt(0xFF);
        std::vector<uint32_t> addresses(holes,holes+sizeof(holes)/sizeof(*holes));
        if(id==ARM9) addresses.insert(addresses.end(),{0,0x07FF8000,0x10200000,0x10400000,0x17E00000});
        else addresses.insert(addresses.end(),{0x08000000,0x10000000,0x10009000,0x100FF000});
        for(uint32_t physical:addresses) for(bool alias:{false,true}) {
            if(id==ARM9&&alias)continue;
            uint32_t address=alias?(0x50000000|(physical&0xFFFFF)):physical,domain=alias?5:0;
            for(bool high:{false,true}) for(bool thumb:{false,true}) for(bool user:{false,true})
            for(unsigned width:{1U,2U,4U}) for(bool write:{false,true}) {
                cp.writeReg(id,1,0,0,0);
                if(id!=ARM9) {
                    mem.write<uint32_t>(id,table+0x1400,(physical&0xFFF00000)|0xC02|(domain<<5));
                    cp.writeReg(id,2,0,0,table);cp.writeReg(id,3,0,0,UINT32_MAX);cp.mmuInvalidate(id);
                    cp.writeReg(id,5,0,0,0x877);cp.writeReg(id,5,0,1,0x1005);
                    cp.writeReg(id,6,0,0,marker);cp.writeReg(id,6,0,1,marker);
                }
                cp.writeReg(id,1,0,0,(high?BIT(13):0)|(alias?(BIT(23)|1):0));
                uint32_t opcode=width==1?(write?0xE5C10000:0xE5D10000):
                    width==2?(write?0xE1C100B0:0xE1D100B0):(write?0xE5A10004:0xE5B10004);
                uint16_t small=width==1?(write?0x7008:0x7808):width==2?(write?0x8008:0x8808):(write?0x6008:0x6808);
                mem.write<uint32_t>(id,code,thumb?small:opcode);
                uint32_t status=0xA80000C0|(user?0x10:0x1F)|(thumb?BIT(5):0);
                uint32_t base=address-(!thumb&&width==4?4:0),tag=(id==ARM9?mem.memMap9:mem.memMap11)[physical>>12].tag;
                cpu.init(code,status);cpu.debugWriteRegister("r0",0xAABBCCDD);cpu.debugWriteRegister("r1",base);
                check(session.advance(id)=="step" && cpu.debugPc()==(high?0xFFFF0010U:0x10U),
                    "Unmapped physical address failed to raise a guest data abort");
                check(cpu.debugReadRegister("lr")==code+8 && cpu.debugReadRegister("spsr")==status &&
                    cpu.debugReadRegister("r0")==0xAABBCCDD && cpu.debugReadRegister("r1")==base,
                    "Physical decode failure committed a result or lost abort context");
                check((id==ARM9?mem.memMap9:mem.memMap11)[physical>>12].tag==tag,"Unmapped physical store changed its write tag");
                if(id!=ARM9) check(cp.readReg(id,5,0,0)==(8|(domain<<4)|(write?BIT(11):0)) &&
                    cp.readReg(id,6,0,0)==address && cp.readReg(id,6,0,1)==code+(thumb?4:8) &&
                    cp.readReg(id,5,0,1)==0x1005,"Physical decode abort reported incorrect DFSR/FAR/WFAR");
            }
            for(bool thumb:{false,true}) {
                cp.writeReg(id,1,0,0,alias?(BIT(23)|1):0);
                if(id!=ARM9){cp.writeReg(id,5,0,0,0x877);cp.writeReg(id,5,0,1,0);cp.writeReg(id,6,0,0,marker);cp.writeReg(id,6,0,1,marker);}
                uint32_t status=0xA80000DF|(thumb?BIT(5):0);cpu.init(address,status);
                check(session.advance(id)=="step" && cpu.debugPc()==0xC && cpu.debugReadRegister("lr")==address+4 &&
                    cpu.debugReadRegister("spsr")==status,"Unmapped physical instruction fetch failed to raise a prefetch abort");
                if(id!=ARM9)check(cp.readReg(id,5,0,1)==8 && cp.readReg(id,5,0,0)==0x877 &&
                    cp.readReg(id,6,0,0)==marker && cp.readReg(id,6,0,1)==marker,"Physical prefetch failure changed data fault registers");
            }
            // Debug inspection reports the same logical fault without recording
            // a guest exception. Raw Memory inspection remains a separate path.
            cpu.init(code,0xDF);
            if(id!=ARM9){cp.writeReg(id,5,0,0,0x877);cp.writeReg(id,6,0,0,marker);cp.writeReg(id,6,0,1,marker);}
            try{cp.read<uint32_t>(id,address);check(false,"Logical debugger access swallowed an unmapped physical failure");}
            catch(const ArmMemoryFault& fault){check(fault.address==address && fault.status==(8|(domain<<4)),"Debugger physical fault lost address/domain");}
            check(cpu.debugPc()==code && cpu.cpsr==0xDF,"Debugger physical fault entered a guest exception");
            if(id!=ARM9)check(cp.readReg(id,5,0,0)==0x877 && cp.readReg(id,6,0,0)==marker && cp.readReg(id,6,0,1)==marker,
                "Debugger physical fault recorded guest fault state");
        }
        cp.writeReg(id,1,0,0,0);cpu.halt(0xFF);
    }
    // A peripheral aperture can exist before all of its registers are modeled.
    // These are bus decodes; unknown-register diagnostics retain their meaning.
    for(CpuId id:{ARM11A,ARM9})for(uint32_t address:{0x10145000U,0x10165000U})
        check(mem.cpuBusFault(id,address,4,false,false)==0,"Physical decoder rejected an I/O aperture solely because its register is unimplemented");
    for(uint32_t address:{0x10204000U,0x10205000U})
        check(mem.cpuBusFault(ARM11A,address,4,false,false)==0,"Physical decoder rejected a documented unimplemented ARM11 I/O aperture");
    session.systemType=system;session.start(true);
}

static void testPhysicalBusFaults(ScriptSession& session) {
    int system = session.systemType;
    session.systemType = 2; session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& cp = core.cp15;
    const uint32_t table = 0x20000000, code = 0x20030000;
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    mem.write<uint32_t>(ARM11A, table, 0x20000C02); // Low vectors in RAM.
    mem.write<uint32_t>(ARM11A, table + 0x800, 0x20000C02); // Identity code mapping.
    mem.write<uint32_t>(ARM11A, table + 0x10, 0xE25EF008); // Data-abort retry.
    mem.write<uint32_t>(ARM11A, table + 0xC, 0xEAFFFFFE);
    struct Region { uint32_t address; bool readOnly, arm9; };
    const Region regions[] = {
        {0x17E00B00,false,false}, {0x17E00FFC,false,false},
        {0x10400800,false,false}, {0x10400BFC,false,false},
        {0x10402000,false,false}, {0x10403FFC,false,false},
        {0x10404000,true,false}, {0x1041FFFC,true,false},
        {0x1FF00000,false,true}, {0x1FF3FFFC,false,true},
        {0x1FF40000,false,true}, {0x1FF7FFFC,false,true},
        {0x1F000000,false,false}, {0x1F3FFFFC,false,false},
        {0x28000000,false,true}, {0x2FFFFFFC,false,true},
        {0x08100000,false,true}, {0x0817FFFC,false,true},
        {0x17E10000,false,false}, {0x17E10FFC,false,false}
    };
    for (unsigned i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[i];
        if (i == ARM11C || i == ARM11D) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        for (const auto& region : regions) {
            // Extended internal RAM is an ARM9 decode; MPCore/GPU/QTM are ARM11.
            if (id == ARM9 ? !region.arm9 : (region.address >= 0x08100000 && region.address < 0x08180000)) continue;
            for (bool alias : {false,true}) {
                if (id == ARM9 && alias) continue;
                uint32_t address = alias ? 0x40000000 | (region.address & 0xFFFFF) : region.address;
                unsigned domain = alias ? 7 : 0;
                if (id != ARM9) {
                    cp.writeReg(id, 2, 0, 0, table);
                    cp.writeReg(id, 3, 0, 0, UINT32_MAX);
                    mem.write<uint32_t>(id, table + 0x1000, (region.address & 0xFFF00000) | 0xC02 | (domain << 5));
                    cp.mmuInvalidate(id);
                }
                cp.writeReg(id, 1, 0, 0, alias ? BIT(23) | 1 : 0);
                for (bool thumb : {false,true}) for (unsigned width : {1U,2U,4U})
                for (bool write : {false,true}) {
                    if (region.readOnly && write) continue;
                    uint32_t opcode = width == 1 ? (write ? 0xE5C10000 : 0xE5D10000) :
                        width == 2 ? (write ? 0xE1C100B0 : 0xE1D100B0) : (write ? 0xE5A10004 : 0xE5B10004);
                    uint16_t small = width == 1 ? (write ? 0x7008 : 0x7808) :
                        width == 2 ? (write ? 0x8008 : 0x8808) : (write ? 0x6008 : 0x6808);
                    mem.write<uint32_t>(id, code, thumb ? small : opcode);
                    uint32_t status = 0xA00000D3 | (thumb ? 0x20 : 0);
                    uint32_t base = address - (!thumb && width == 4 ? 4 : 0);
                    cpu.debugWriteRegister("cpsr", status);
                    cpu.debugWriteRegister("r0", 0xAABBCCDD); cpu.debugWriteRegister("r1", base);
                    if (id != ARM9) {
                        cp.writeReg(id, 5, 0, 0, 0x877); cp.writeReg(id, 6, 0, 0, 0xDEAD0000);
                        cp.writeReg(id, 5, 0, 1, 0x1005);
                    }
                    uint32_t tag = (id == ARM9 ? mem.memMap9 : mem.memMap11)[region.address >> 12].tag;
                    cpu.debugWriteRegister("pc", code);
                    check(session.advance(id) == "step" && cpu.debugPc() == 0x10 &&
                          (cpu.cpsr & 31) == 0x17, "Documented physical bus failure did not take data abort");
                    check(cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == code + 8 &&
                          cpu.debugReadRegister("r0") == 0xAABBCCDD && cpu.debugReadRegister("r1") == base,
                          "Physical bus abort committed results or lost restart state");
                    check((id == ARM9 ? mem.memMap9 : mem.memMap11)[region.address >> 12].tag == tag,
                          "Faulting physical write changed the memory tag");
                    if (id != ARM9)
                        check(cp.readReg(id, 5, 0, 0) == (8 | (domain << 4) | (write ? BIT(11) : 0)) &&
                              cp.readReg(id, 6, 0, 0) == address && cp.readReg(id, 5, 0, 1) == 0x1005,
                              "Physical abort lost virtual FAR/domain/WnR or modified IFSR");
                }
            }
        }
        cp.writeReg(id, 1, 0, 0, 0);
        cpu.halt(0xFF);
    }
    // Unmapped DSP instruction fetches fault; both architectures retain the
    // prefetch return address. A taken branch discards a speculative bus fault.
    for (unsigned i = 0; i < MAX_CPUS; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[i]; cpu.unhalt(0xFF);
        for (bool thumb : {false,true}) {
            uint32_t status = 0xD3 | (thumb ? 0x20 : 0);
            cpu.debugWriteRegister("cpsr", status);
            if (id != ARM9) { cp.writeReg(id, 5, 0, 0, 0x877); cp.writeReg(id, 6, 0, 0, 0xDEAD0000); }
            cpu.debugWriteRegister("pc", 0x1FF00000);
            check(session.advance(id) == "step" && cpu.debugPc() == 0xC &&
                  cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == 0x1FF00004,
                  "Physical instruction failure did not take precise prefetch abort");
            if (id != ARM9)
                check(cp.readReg(id, 5, 0, 1) == 8 && cp.readReg(id, 5, 0, 0) == 0x877 &&
                      cp.readReg(id, 6, 0, 0) == 0xDEAD0000, "Physical prefetch abort corrupted data-fault state");
        }
        mem.write<uint8_t>(id, 0x10140000, 0x80);
        const uint32_t edge = 0x1FF07FFC;
        mem.write<uint32_t>(id, edge, 0xEA000000 | (((code - edge - 8) >> 2) & 0xFFFFFF));
        mem.write<uint32_t>(id, code, 0xE1A00000);
        if (id != ARM9) cp.writeReg(id, 5, 0, 1, 0);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("pc", edge);
        check(session.advance(id) == "step" && cpu.debugPc() == code &&
              session.advance(id) == "step" && cpu.debugPc() == code + 4,
              "Branch failed to discard speculative physical prefetch fault");
        if (id != ARM9) check(cp.readReg(id, 5, 0, 1) == 0, "Discarded bus fault updated IFSR");
        cpu.halt(0xFF);
        mem.write<uint8_t>(id, 0x10140000, 0);
    }
    // External aborts while walking descriptors differ from invalid descriptors.
    for (unsigned i = 0; i < ARM9; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[i]; cpu.unhalt(0xFF);
        for (bool second : {false,true}) for (bool write : {false,true}) {
            cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, UINT32_MAX);
            mem.write<uint32_t>(id, table + 0x1400, 0x1FF40000 | (7 << 5) | 1);
            cp.mmuInvalidate(id); cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
            mem.write<uint32_t>(id, code, write ? 0xE5810000 : 0xE5910000);
            cp.readCode<uint32_t>(id, code); cp.readCode<uint32_t>(id, 0x10);
            if (!second) cp.writeReg(id, 2, 0, 0, 0x1FF00000); // Cached code/vectors survive TTBR change.
            cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", 0xAABBCCDD);
            cpu.debugWriteRegister("r1", 0x50001000); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && cpu.debugPc() == 0x10 &&
                  cp.readReg(id, 5, 0, 0) == ((second ? 0x7E : 12) | (write ? BIT(11) : 0)) &&
                  cp.readReg(id, 6, 0, 0) == 0x50001000, "External descriptor-read abort status/FAR incorrect");
            // PAR reports the walk failure without an architectural exception.
            cp.writeReg(id, 5, 0, 0, 0x877); cp.writeReg(id, 6, 0, 0, 0xDEAD0000);
            cp.writeReg(id, 7, 8, 0, 0x50001000);
            check(cp.readReg(id, 7, 4, 0) == ((second ? 14U : 12U) << 1 | 1) &&
                  cp.readReg(id, 5, 0, 0) == 0x877 && cp.readReg(id, 6, 0, 0) == 0xDEAD0000,
                  "Translation query failed to report external walk fault without guest side effects");
            for (bool thumb : {false,true}) {
                uint32_t status = 0xD3 | (thumb ? 0x20 : 0);
                cpu.debugWriteRegister("cpsr", status); cpu.debugWriteRegister("pc", 0x50001000);
                check(session.advance(id) == "step" && cpu.debugPc() == 0xC &&
                      cpu.debugReadRegister("spsr") == status && cpu.debugReadRegister("lr") == 0x50001004 &&
                      cp.readReg(id, 5, 0, 1) == (second ? 14U : 12U) &&
                      cp.readReg(id, 5, 0, 0) == 0x877 && cp.readReg(id, 6, 0, 0) == 0xDEAD0000,
                      "External instruction walk fault updated wrong exception/fault context");
            }
        }
        cp.writeReg(id, 1, 0, 0, 0); cpu.halt(0xFF);
    }
    // Null-page trap: physical selection, W0C flag, instruction/vector and mirror
    // exemptions, access width, shared state, and inspection fault isolation.
    check(mem.read<uint32_t>(ARM11A, 0x10140100) == 0x10000, "Null-page reset state incorrect");
    mem.write<uint32_t>(ARM11A, 0x10140100, 0);
    cp.readCode<uint32_t>(ARM11A, 0);
    check(mem.read<uint32_t>(ARM11A, 0x10140100) == 0, "Instruction fetch set null-page data flag");
    cp.read<uint8_t>(ARM11A, 4);
    check(mem.read<uint32_t>(ARM11B, 0x10140100) == 0x10000, "Null-page data access flag not shared");
    mem.write<uint8_t>(ARM11B, 0x10140102, 1);
    check(mem.read<uint32_t>(ARM11A, 0x10140100) == 0x10000, "W1 cleared null-page W0C flag");
    mem.write<uint8_t>(ARM11B, 0x10140102, 0);
    mem.write<uint8_t>(ARM11A, 0x10140100, 1);
    for (unsigned i = 0; i < ARM9; ++i) {
        CpuId id = CpuId(i);
        cp.writeReg(id, 5, 0, 0, 0x877); cp.writeReg(id, 6, 0, 0, 0xDEAD0000);
        for (unsigned width : {1U,2U,4U}) for (bool write : {false,true}) {
            try {
                if (write) {
                    if (width == 1) cp.write<uint8_t>(id, 4, 0);
                    else if (width == 2) cp.write<uint16_t>(id, 4, 0);
                    else cp.write<uint32_t>(id, 4, 0);
                } else {
                    if (width == 1) cp.read<uint8_t>(id, 4);
                    else if (width == 2) cp.read<uint16_t>(id, 4);
                    else cp.read<uint32_t>(id, 4);
                }
                check(false, "Null-page CPU access did not fault");
            } catch (const ArmMemoryFault& fault) {
                check(fault.address == 4 && fault.status == 0x1008 && fault.write == write, "Null-page fault context incorrect");
            }
        }
        cp.readCode<uint32_t>(id, 0x10); cp.read<uint32_t>(id, 0x10004); cp.read<uint32_t>(id, 0xFFFF0004);
        check(cp.readReg(id, 5, 0, 0) == 0x877 && cp.readReg(id, 6, 0, 0) == 0xDEAD0000,
              "Host null-page inspection recorded a guest fault");
        mem.write<uint32_t>(id, table + 0x1000, 0xC02); // High VA to physical null page.
        cp.writeReg(id, 2, 0, 0, table); cp.writeReg(id, 3, 0, 0, UINT32_MAX);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1); cp.mmuInvalidate(id);
        try { cp.read<uint32_t>(id, 0x40000004); check(false, "Null-page trap ignored translated physical address"); }
        catch (const ArmMemoryFault& fault) {
            check(fault.address == 0x40000004 && fault.status == 0x1008, "Translated null trap lost virtual address");
        }
        mem.write<uint8_t>(id, 0x10140102, 0);
        cp.read<uint32_t>(id, 0x40); // Low VA -> physical RAM, so no null trap.
        cp.readCode<uint32_t>(id, 0x40000000); // Physical null-page instruction fetch is exempt.
        check(mem.read<uint32_t>(id, 0x10140100) == 1, "Null trap used VA or trapped instruction fetch");
        // Permission checks precede the bus and therefore cannot latch its flag.
        mem.write<uint32_t>(id, table + 0x1000, 0x402 | (7 << 5));
        cp.writeReg(id, 3, 0, 0, 3 | (1 << 14)); cp.mmuInvalidate(id);
        try { cp.read<uint32_t>(id, 0x40000004, true); check(false, "User null-page permission was bypassed"); }
        catch (const ArmMemoryFault& fault) { check(fault.status == 0x7D, "Bus fault incorrectly preceded permission fault"); }
        check(mem.read<uint32_t>(id, 0x10140100) == 1, "Denied access reached null-page hardware");
        cp.writeReg(id, 1, 0, 0, 0);
    }
    mem.write<uint8_t>(ARM11A, 0x10140102, 0);
    mem.read<uint32_t>(ARM11A, 0); // Raw physical debugger view bypasses CPU bus checking.
    check(mem.read<uint32_t>(ARM11A, 0x10140100) == 1, "Raw inspection set null-page hardware flag");
    mem.write<uint32_t>(ARM11A, 0x10140100, 0);

    // Enabled DSP mapping repairs a real guest abort; the handler can retry.
    auto& cpu = core.arms[ARM11A]; cpu.unhalt(0xFF);
    mem.write<uint32_t>(ARM11A, table + 0x1000, 0x1FF00C02);
    cp.writeReg(ARM11A, 2, 0, 0, table); cp.mmuInvalidate(ARM11A);
    cp.writeReg(ARM11A, 1, 0, 0, BIT(23) | 1);
    mem.write<uint32_t>(ARM11A, code, 0xE5910000);
    cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r1", 0x40000000);
    cpu.debugWriteRegister("pc", code);
    check(session.advance(ARM11A) == "step" && cpu.debugPc() == 0x10, "DSP bank gap did not abort before repair");
    mem.write<uint8_t>(ARM11A, 0x10140000, 0x80);
    mem.write<uint32_t>(ARM11A, 0x1FF00000, 0x12345678);
    check(session.advance(ARM11A) == "step" && cpu.debugPc() == code && session.advance(ARM11A) == "step" &&
          cpu.debugReadRegister("r0") == 0x12345678, "Mapped DSP bank did not repair/retry guest load");
    cp.writeReg(ARM11A, 1, 0, 0, 0); cpu.halt(0xFF);

    // GPU aliases accept writes and preserve byte lanes; reads of write-only
    // aliases still fault through the CPU path.
    for (unsigned mirror = 0; mirror < 8; ++mirror) {
        uint32_t base = 0x10400000 + mirror * 0x4000;
        mem.write<uint32_t>(ARM11A, base + 0x118, 0x12345678); // PSC0 fill data alias
        check(mem.read<uint32_t>(ARM11A, 0x10400018) == 0x12345678, "GPU fill mirror did not reach canonical register");
        mem.write<uint8_t>(ARM11A, base + 0x21B, 0xAB);
        check(mem.read<uint32_t>(ARM11A, 0x10400318) == 0xAB345678, "GPU mirror byte lanes/read alias incorrect");
        mem.write<uint32_t>(ARM11A, base + 0xD04, 0x02460000); // Copy destination alias
        check(mem.read<uint32_t>(ARM11A, 0x10400F04) == 0x02460000, "GPU copy register alias incorrect");
    }
    // Region gates can be repaired without recreating the core. Legal enabled
    // memory and an ARM9 TCM hit must not be mistaken for a missing bus decode.
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
    for (unsigned i = 0; i < ARM9; ++i) core.interrupts.halt(CpuId(i));
    check(core.interrupts.readCfg11MpClkcnt() & 0x70000, "Bus test failed to enter New-3DS clock mode");
    for (CpuId id : {ARM11A, ARM9}) for (uint32_t address : {0x28000000U,0x2FFFFFFCU}) {
        cp.write<uint32_t>(id, address, 0xABCD1234);
        check(cp.read<uint32_t>(id, address) == 0xABCD1234, "Enabled extended FCRAM still aborted");
    }
    mem.write<uint32_t>(ARM11A, 0x10141304, 1);
    for (uint32_t address : {0x1F000000U,0x1F3FFFFCU}) {
        cp.write<uint32_t>(ARM11A, address, 0x10203040);
        check(cp.read<uint32_t>(ARM11A, address) == 0x10203040, "Enabled QTM memory still aborted");
    }
    cp.read<uint32_t>(ARM11A, 0x17E10000); // Legal width; L2C state is still unimplemented.
    try { cp.read<uint16_t>(ARM11A, 0x17E10000); check(false, "L2C accepted a halfword load"); }
    catch (const ArmMemoryFault& fault) { check(fault.status == 8, "L2C width fault status incorrect"); }
    mem.write<uint32_t>(ARM9, 0x10000200, 1);
    cp.write<uint32_t>(ARM9, 0x08100000, 0xBEEF1234);
    cp.write<uint32_t>(ARM9, 0x0817FFFC, 0x56789ABC);
    check(cp.read<uint32_t>(ARM9, 0x08100000) == 0xBEEF1234 &&
          cp.read<uint32_t>(ARM9, 0x0817FFFC) == 0x56789ABC, "Enabled extended ARM9 RAM still aborted");
    mem.write<uint32_t>(ARM9, 0x10000200, 0);
    mem.write<uint32_t>(ARM9, 0x080FFFFC, 0xABCDEF12);
    check(cp.read<uint32_t>(ARM9, 0x080FFFFF) == 0xABCDEF12, "ARM9 aligned bus beat crossed disabled RAM boundary");
    cp.writeReg(ARM9, 9, 1, 0, 0x0810000A);
    cp.writeReg(ARM9, 1, 0, 0, BIT(16));
    cp.write<uint32_t>(ARM9, 0x08100000, 0xD7C01234);
    check(cp.read<uint32_t>(ARM9, 0x08100000) == 0xD7C01234, "TCM hit incorrectly reached failing external bus");
    cp.writeReg(ARM9, 1, 0, 0, 0);
    try { cp.read<uint32_t>(ARM9, 0x08100000); check(false, "Disabled extended RAM stopped faulting after TCM removal"); }
    catch (const ArmMemoryFault& fault) { check(fault.status == 8, "Extended RAM bus fault status incorrect"); }
    mem.write<uint32_t>(ARM9, 0x10000200, 1);
    check(cp.read<uint32_t>(ARM9, 0x08100000) == 0xBEEF1234, "TCM write leaked onto external RAM");
    session.systemType = system; session.start(true);
}

static void testLegacyCapture(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    session.start(true);
    auto& core = *session.core;
    auto& mem = core.memory;
    const uint32_t pc = 0x20050000, dest = 0x20080000;
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
    core.interrupts.halt(ARM11A); core.interrupts.halt(ARM11B);
    auto debug = [&](Cdma& dma, unsigned op, unsigned arg, uint32_t imm, int channel = -1) {
        dma.writeDbginst0(UINT32_MAX, (op << 16) | (arg << 24) |
            (channel < 0 ? 0 : (unsigned(channel) << 8) | 1));
        dma.writeDbginst1(UINT32_MAX, imm); dma.writeDbgcmd(UINT32_MAX, 0); dma.update(); dma.update();
    };
    // Config state, bus visibility, masks and partial stores.
    mem.write<uint32_t>(ARM11A, 0x10141100, UINT32_MAX);
    check(mem.read<uint32_t>(ARM11A, 0x10141100) == 0, "Legacy enabled without a mode");
    mem.write<uint8_t>(ARM9, 0x10018000, 3);
    check(mem.read<uint8_t>(ARM9, 0x10018000) == 0, "Reserved legacy mode did not become zero");
    mem.write<uint8_t>(ARM9, 0x10018000, 2);
    mem.write<uint16_t>(ARM11A, 0x10141100, 0x8001);
    check(mem.read<uint16_t>(ARM11B, 0x10141100) == 0x8002, "ARM7 mode mirror was writable or not shared");
    for (unsigned n = 0; n < 8; ++n) mem.write<uint32_t>(ARM9, 0x10018080 + n*4, 0xEA000000 + n);
    for (unsigned n = 0; n < 8; ++n)
        check(mem.read<uint32_t>(ARM9, 0x10018080 + n*4) == 0xEA000000 + n, "ARM7 vector state lost");
    mem.write<uint32_t>(ARM9, 0x10018100, UINT32_MAX);
    mem.write<uint32_t>(ARM9, 0x10018104, UINT32_MAX);
    check(mem.read<uint32_t>(ARM9, 0x10018100) == 15 && mem.read<uint32_t>(ARM9, 0x10018104) == 1,
          "Legacy save masks incorrect");
    const uint32_t resetTiming[] = {0x7FD000, 0x7FD000, 0xE0, 0x51000};
    for (unsigned n = 0; n < 4; ++n) {
        check(mem.read<uint32_t>(ARM9, 0x10018120 + n*4) == resetTiming[n], "Legacy timing reset incorrect");
        mem.write<uint32_t>(ARM9, 0x10018120 + n*4, UINT32_MAX);
        check(mem.read<uint32_t>(ARM9, 0x10018120 + n*4) == (n < 2 ? 0xFFFFFFU : 0xFFFFFU),
              "Legacy timing mask incorrect");
    }
    mem.write<uint32_t>(ARM11A, 0x10141110, UINT32_MAX);
    mem.write<uint16_t>(ARM11B, 0x10141112, 0x1234);
    check(mem.read<uint32_t>(ARM11A, 0x10141110) == 0x02340FFF, "Legacy HID halfword state incorrect");

    // The producer is explicit: empty/disabled hardware does not invent pixels.
    for (unsigned screen = 0; screen < 2; ++screen) {
        uint32_t base = 0x10110000 + screen * 0x1000;
        check(mem.read<uint32_t>(ARM9, base + 0xF0) == 15, "Capture PREFETCH reset incorrect");
        mem.write<uint16_t>(ARM9, base + 4, 0x123);
        check(mem.read<uint32_t>(ARM11A, base + 4) == 0x01230123, "Capture SIZE STRH did not replicate");
        mem.write<uint16_t>(ARM11A, base + 6, 0x45);
        check(mem.read<uint32_t>(ARM9, base + 4) == 0x00450045, "Capture SIZE high STRH did not replicate");
        for (unsigned offset : {0x100,0x108,0x110,0x118,0x200,0x204,0x240,0x2FC,0x300,0x304,0x340,0x3FC}) {
            mem.write<uint32_t>(ARM11A, base + offset, UINT32_MAX);
            unsigned expected = offset < 0x200 ? 0xCCCC : !(offset & 0xFF) ? 7 :
                (offset & 0xFF) == 4 ? 0xFF : 0xFFF0;
            check(mem.read<uint32_t>(ARM9, base + offset) == expected, "Capture register mask/state incorrect");
        }
    }
    unsigned accesses = 0;
    core.dmaAccess = [&](const DmaAccess& a) {
        if (!a.write && Legacy::fifoAddress(a.address)) {
            check(a.width == 4 && a.channel == 0, "Capture DMA observation fields incorrect"); ++accesses;
        }
    };
    // Exercise every output format, both blocks and both CDMA engines. The
    // byte stream is deliberately independent of the emulator's pixel helpers.
    for (unsigned screen = 0; screen < 2; ++screen)
    for (unsigned engine = CDMA0; engine <= CDMA1; ++engine)
    for (unsigned format = 0; format < 4; ++format) {
        auto& dma = core.cdmas[engine];
        uint32_t base = 0x10110000 + screen * 0x1000, fifo = base + 0x200000;
        mem.write<uint32_t>(ARM11A, 0x10140410, engine == CDMA1 ? 0x3FFFF : 0);
        unsigned bpp = format == 0 ? 4 : format == 1 ? 3 : 2;
        unsigned blockBytes = 16 * 8 * bpp, bytes = blockBytes * 3;
        mem.write<uint32_t>(ARM11A, base, 0);
        mem.write<uint32_t>(ARM11A, base + 8, 7);
        mem.write<uint32_t>(ARM11A, base + 4, (23 << 16) | 15);
        mem.write<uint32_t>(ARM11A, base + 0xC, 7);
        mem.write<uint32_t>(ARM11A, base, BIT(15) | (format << 8) | 1);
        std::vector<uint8_t> frame(bytes);
        for (unsigned n = 0; n < bytes; ++n) {
            frame[n] = uint8_t((n * 37) ^ (n >> 7) ^ (screen * 0xA5));
            mem.write<uint8_t>(ARM11A, dest + n, 0xCC);
        }
        mem.write<uint32_t>(ARM11A, dest + bytes, 0xBAADF00D);
        // WFP(periph), block transfer, LDP acknowledgement, LPFE, event, end.
        std::vector<uint8_t> code;
        auto byte = [&](uint8_t b) { code.push_back(b); };
        auto mov = [&](uint8_t reg, uint32_t v) {
            byte(0xBC); byte(reg); for (unsigned n = 0; n < 32; n += 8) byte(v >> n);
        };
        mov(0, fifo); mov(1, BIT(9) | BIT(23) | 4 | BIT(14) | (2 << 15)); mov(2, dest); // fixed source, word beats
        unsigned loop = code.size();
        byte(0x31); byte((13 + screen) << 3);
        byte(0x22); byte(blockBytes / 4 - 2);
        byte(0x04); byte(0x08); byte(0x3C); byte(2);
        byte(0x27); byte((13 + screen) << 3); byte(0x08);
        unsigned end = code.size(); byte(0x28); byte(end - loop);
        byte(0x34); byte(0); byte(0);
        for (unsigned n = 0; n < code.size(); ++n) mem.write<uint8_t>(ARM11A, pc + n, code[n]);
        dma.writeInten(UINT32_MAX, 1); dma.writeIntclr(UINT32_MAX, 1);
        debug(dma, 0xA2, 0, pc);
        check((dma.readCsr(0) & 15) == 7 && dma.readDar(0) == dest && !(dma.readIntmis() & 1),
              "Capture DMA did not wait for source data");
        core.legacy.queueFrame(screen, frame.data(), frame.size());
        check((mem.read<uint32_t>(ARM11A, base + 8) & 0x1FF0007) == 1, "Capture first block status incorrect");
        unsigned irq = 0x4C + screen;
        check(core.interrupts.readMpLine(irq / 32) & BIT(irq % 32), "Capture ready IRQ line missing");
        unsigned before = accesses;
        for (unsigned block = 0; block < 3; ++block) {
            dma.update();
            check(!dma.readFsrc() && dma.readDar(0) == dest + (block + 1) * blockBytes,
                  "Capture block byte count or DMA state incorrect");
            check(bool(dma.readIntmis() & 1) == (block == 2), "Capture frame event before/after last request incorrect");
            if (block < 2) {
                check((dma.readCsr(0) & 15) == 7, "Capture DMA did not wait for next block");
                core.legacy.update(screen); // deterministic scheduler-task boundary
                check((mem.read<uint32_t>(ARM11A, base + 8) & 0x1FF0002) == (((block + 1)*8 << 16) | 2),
                      "Capture block line/status incorrect");
            }
        }
        check((dma.readCsr(0) & 15) == 0 && (mem.read<uint32_t>(ARM11A, base + 8) & 4),
              "Capture final request failed to end loop/frame");
        check(accesses - before == bytes / 4, "Capture DMA read observations missing");
        for (unsigned n = 0; n < bytes; ++n)
            check(mem.read<uint8_t>(ARM11A, dest + n) == frame[n], "Capture DMA byte stream mismatch");
        check(mem.read<uint32_t>(ARM11A, dest + bytes) == 0xBAADF00D, "Capture DMA overran destination");
        mem.write<uint32_t>(ARM11A, base + 8, 7);
        check((mem.read<uint32_t>(ARM11A, base + 8) & 7) == 0, "Capture W1C acknowledgement incorrect");
        check(!(core.interrupts.readMpLine(irq / 32) & BIT(irq % 32)), "Capture W1C did not release IRQ line");
        mem.write<uint32_t>(ARM11A, base, 0);
    }
    core.dmaAccess = {};
    // CPU accesses fault even with queued bytes and must not consume them.
    uint32_t base = 0x10111000;
    mem.write<uint32_t>(ARM11A, base + 4, (7 << 16) | 15);
    mem.write<uint32_t>(ARM11A, base, BIT(15) | (3 << 8) | 1);
    check(session.runString("emu:queueCaptureFrame(1,string.rep(string.char(0x34,0x12),16*8))"),
          "Lua capture injection failed");
    check(session.runString("assert(not pcall(function() emu:queueCaptureFrame(2,'') end)); "
                            "assert(not pcall(function() emu:queueCaptureFrame(1,{}) end)); "
                            "assert(not pcall(function() emu:queueCaptureFrame(1,'short') end)); "
                            "assert(not pcall(function() emu:queueCaptureFrame(1,string.rep('x',256)) end))"),
          "Invalid/pending Lua capture input was not rejected");
    for (unsigned i = 0; i < 4; ++i) {
        CpuId id = CpuId(i);
        try { core.cp15.read<uint32_t>(id, 0x10311000); check(false, "CPU consumed capture FIFO"); }
        catch (const ArmMemoryFault& fault) { check(fault.address == 0x10311000 && fault.status == 8,
              "CPU FIFO fault has wrong address/status"); }
    }
    // Run real guest instructions through an MMU alias, verifying that an
    // external bus abort reports the virtual address and precise guest state.
    for (unsigned i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    mem.write<uint32_t>(ARM11A, 0x20000800, 0x20000C02); // VA20000000 -> RAM
    mem.write<uint32_t>(ARM11A, 0x20000C00, 0x10300C02); // VA30000000 -> capture FIFOs
    mem.write<uint32_t>(ARM11A, 0x20000000, 0x20000C02); // low vectors -> RAM
    mem.write<uint32_t>(ARM11A, 0x20000010, 0xEAFFFFFE);
    mem.write<uint32_t>(ARM11A, pc, 0xE5910000); // ldr r0,[r1]
    for (unsigned i = 0; i < 4; ++i) {
        CpuId id = CpuId(i); auto& cpu = core.arms[i]; auto& cp = core.cp15;
        if (i >= 2) core.interrupts.writeCfg11MpBootcnt(i, 1);
        cpu.unhalt(0xFF);
        cp.writeReg(id, 2, 0, 0, 0x20000000);
        cp.writeReg(id, 3, 0, 0, 3);
        cp.writeReg(id, 1, 0, 0, BIT(23) | 1);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", 0xDEADBEEF);
        cpu.debugWriteRegister("r1", 0x30011000); cpu.debugWriteRegister("pc", pc);
        check(session.advance(id) == "step" && cpu.debugPc() == 0x10 &&
              cp.readReg(id, 5, 0, 0) == 8 && cp.readReg(id, 6, 0, 0) == 0x30011000,
              "Guest capture FIFO load did not produce external abort with virtual FAR");
        check(cpu.debugReadRegister("spsr") == 0xD3 && cpu.debugReadRegister("lr") == pc + 8 &&
              cpu.debugReadRegister("r0") == 0xDEADBEEF, "Capture abort corrupted guest state");
        cp.writeReg(id, 1, 0, 0, 0); cpu.halt(0xFF);
    }
    check(core.dmaRead<uint32_t>("CDMA0", 0, ARM11A, 0x10311000) == 0x12341234,
          "CPU FIFO faults consumed or corrupted capture bytes");
    session.resetScripts();
    check(core.dmaRead<uint32_t>("CDMA0", 0, ARM11A, 0x10311000) == 0, "Script reset retained synthetic capture bytes");
    session.start(true);
    check(session.core->memory.read<uint32_t>(ARM11A, base) == 0 &&
          session.core->memory.read<uint16_t>(ARM11A, 0x10141100) == 0, "Core reset retained legacy state");
    // A native 240x160 frame with the reporting project's libn3ds-style
    // 128-byte-burst microprogram. Only width/count and stride are adapted.
    auto& c = *session.core; auto& m = c.memory; auto& dma = c.cdmas[CDMA0];
    for (unsigned i = 0; i < MAX_CPUS; ++i) c.arms[i].halt(0xFF);
    const uint8_t native[] = {
        0xBC,0x01,0xF6,0xC2,0xBD,0x00,0xBC,0x00,0x00,0x10,0x31,0x10,0x35,0x70,
        0x20,0x01,0xBC,0x02,0x00,0x00,0x08,0x20,0x31,0x70,0x22,0x1C,0x04,0x08,
        0x3C,0x02,0x27,0x70,0x08,0x56,0x00,0x00,0x28,0x0E,0x13,0x34,0x08,0x38,0x1B,0x00
    };
    for (unsigned i = 0; i < sizeof(native); ++i) m.write<uint8_t>(ARM11A, pc+i, native[i]);
    m.write<uint8_t>(ARM9, 0x10018000, 2);
    m.write<uint16_t>(ARM11A, 0x10141100, 0x8000);
    m.write<uint32_t>(ARM11A, base + 4, (159 << 16) | 239);
    m.write<uint32_t>(ARM11A, base, BIT(15) | (3 << 8) | 1);
    dma.writeInten(UINT32_MAX, 2); debug(dma, 0xA2, 0, pc);
    std::vector<uint8_t> image(240*160*2);
    for (unsigned frame = 0; frame < 2; ++frame) {
        for (unsigned n = 0; n < image.size(); ++n) image[n] = uint8_t((n * 37) ^ (n >> 8) ^ frame);
        c.legacy.queueFrame(1, image.data(), image.size());
        check(session.advance() == "frame", "Native capture did not advance through scheduler");
        check((dma.readCsr(0) & 15) == 7 && !dma.readFsrc() && (dma.readIntmis() & 2),
              "Native capture program did not signal frame and rearm");
        for (unsigned n = 0; n < image.size(); ++n)
            check(m.read<uint8_t>(ARM11A, dest+n) == image[n], "Native capture frame byte mismatch");
        dma.writeIntclr(UINT32_MAX, 2);
    }
    session.systemType = originalSystem;
    session.start(true);
}

// Regressions from the complete d31741e1b921 FIRM run and DDI0100I MSR/
// AddWithCarry rules. The arithmetic oracle uses widened unsigned/signed sums.
static void testFirmFailureRegressions(ScriptSession& session) {
    session.start(true);
    auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory;
    constexpr uint32_t code = 0x20030000, data = 0x20031000;
    for (auto &cpu : core.arms) cpu.halt(0xFF);
    for (CpuId id : {ARM11A, ARM9}) {
        cp.writeReg(id, 1, 0, 0, 0);
        auto &cpu = core.arms[id]; cpu.unhalt(0xFF);
        auto step = [&](uint32_t opcode, uint32_t psr = 0xDF) {
            mem.write<uint32_t>(id, code, opcode); mem.write<uint32_t>(id, code + 4, 0xEAFFFFFE);
            cpu.debugWriteRegister("cpsr", psr); cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step", "FIRM regression instruction failed to step");
        };
        constexpr uint32_t words[] = {0,1,0x7FFFFFFF,0x80000000,0xFFFFFFFF,0x12345678};
        for (auto a : words) for (auto b : words) for (unsigned flags = 0; flags < 16; ++flags) {
            unsigned carry = (flags >> 1) & 1;
            uint64_t sum = uint64_t(b) + uint32_t(~a) + carry;
            int64_t signedSum = int64_t(int32_t(b)) - int64_t(int32_t(a)) - 1 + carry;
            uint32_t result = uint32_t(sum);
            uint32_t nzcv = (result & 0x80000000) | (result == 0 ? BIT(30) : 0) |
                (sum >> 32 ? BIT(29) : 0) |
                (signedSum < INT32_MIN || signedSum > INT32_MAX ? BIT(28) : 0);
            cpu.debugWriteRegister("r1", a); cpu.debugWriteRegister("r2", b);
            step(0xE0F10002, 0xDF | (flags << 28)); // RSCS r0,r1,r2
            check(cpu.debugReadRegister("r0") == result &&
                (cpu.debugReadRegister("cpsr") & 0xF0000000) == nzcv, "RSCS retained old C/V flags");
        }
        for (auto a : words) for (unsigned flags = 0; flags < 16; ++flags) {
            cpu.debugWriteRegister("r1", a); step(0x4248, 0xFF | (flags << 28)); // NEGS r0,r1
            uint32_t result = 0u - a;
            uint32_t nzcv = (result & BIT(31)) | (result == 0 ? BIT(30) | BIT(29) : 0) |
                (a == 0x80000000 ? BIT(28) : 0);
            check(cpu.debugReadRegister("r0") == result &&
                (cpu.debugReadRegister("cpsr") & 0xF0000000) == nzcv, "Thumb NEG overflow/borrow flags wrong");
        }
        for (unsigned fields = 1; fields < 16; ++fields) {
            uint32_t bytes = 0;
            for (unsigned n = 0; n < 4; ++n) if (fields & BIT(n)) bytes |= 0xFFu << (8 * n);
            uint32_t allowed = bytes & (id == ARM9 ? 0xF8000000 : 0xF80F0200);
            cpu.debugWriteRegister("r0", 0x980F03BF);
            step(0xE120F000 | (fields << 16), 0x600000D0); // MSR CPSR_<fields>,r0
            check(cpu.debugReadRegister("cpsr") == ((0x600000D0 & ~allowed) | (0x980F03BF & allowed)),
                "User MSR register wrote a privileged/state bit");
            step(0xE320F000 | (fields << 16) | 0x30, 0x600000D0); // immediate T/mode write
            check(cpu.debugReadRegister("cpsr") == (0x600000D0 & ~allowed),
                "User MSR immediate wrote a privileged/state bit");
        }
        cpu.debugWriteRegister("r1", data);
        step(0xE581F000); // STR pc,[r1]
        check(mem.read<uint32_t>(id, data) == code + (id == ARM9 ? 12 : 8), "STR stored wrong PC offset");
        step(0xE8818000); // STMIA r1,{pc}
        check(mem.read<uint32_t>(id, data) == code + (id == ARM9 ? 12 : 8), "STM stored wrong PC offset");
        for (uint32_t l4 : {0u, BIT(15)}) {
            cp.writeReg(id, 1, 0, 0, l4);
            mem.write<uint32_t>(id, data, (code + 0x40) | 1);
            for (uint32_t opcode : {0xE591F000u, 0xE8918000u}) { // LDR/LDM pc,[r1]
                step(opcode);
                check(bool(cpu.debugReadRegister("cpsr") & BIT(5)) == (l4 == 0), "Load-PC ignored SCTLR.L4");
            }
        }
        cp.writeReg(id, 1, 0, 0, 0);
        if (id == ARM9) {
            cp.writeReg(id, 9, 1, 1, 0x20); // ITCM 128 MiB mirror.
            cp.writeReg(id, 9, 1, 0, 0x2000000A); // DTCM initially outside ITCM.
            cp.writeReg(id, 1, 0, 0, BIT(16) | BIT(18));
            cp.write<uint32_t>(id, 0x01FFFC00, 0x17C3017C);
            cp.write<uint32_t>(id, 0x20003C00, 0xD7C301D7);
            cp.writeReg(id, 9, 1, 0, 0x01FFC00A);
            check(cp.read<uint32_t>(id, 0x01FFFC00) == 0x17C3017C, "ITCM lost overlap priority");
            cp.writeReg(id, 1, 0, 0, BIT(16) | BIT(18) | BIT(19));
            check(cp.read<uint32_t>(id, 0x01FFFC00) == 0xD7C301D7, "ITCM load mode hid overlapped DTCM");
            cp.write<uint32_t>(id, 0x01FFFC00, 0x77778888);
            cp.writeReg(id, 1, 0, 0, BIT(16) | BIT(18));
            check(cp.read<uint32_t>(id, 0x01FFFC00) == 0x77778888, "ITCM load-mode write missed ITCM");
            cp.writeReg(id, 1, 0, 0, 0);
            for (unsigned nibble = 0; nibble < 16; ++nibble) {
                cp.writeReg(id, 13, 0, 1, (nibble << 28) | 0xA5A5A50);
                check(cp.readReg(id, 13, 1, 1) == ((nibble << 28) | 0xA5A5A50), "ARM9 PID alias not stored");
                step(0xEE1DFF31); // MRC p15,0,pc,c13,c1,1
                check((cpu.debugReadRegister("cpsr") >> 28) == nibble, "MRC pc failed to set NZCV from PID");
            }
            step(0xEE0F0F58); // MCR p15,0,r0,c15,c8,2, alternate ARM946 WFI.
            check(cpu.halted & BIT(0), "ARM9 alternate WFI returned without entering standby");

        } else {
            for (unsigned alias = 0; alias < 16; ++alias) {
                step(0xB650 | alias, 0xFF);
                check((cpu.debugReadRegister("cpsr") & BIT(9)) == ((alias & 8) << 6),
                    "Hardware SETEND Thumb alias not decoded");
            }
            // d31741 ALIGN_UA cases 22 and 76: U=0 aligns, only LDR/SWP rotate.
            mem.write<uint32_t>(id, data, 0xB3A29180); mem.write<uint32_t>(id, data + 4, 0xF7E6D5C4);
            cpu.debugWriteRegister("r1", data + 1);
            step(0xE5910000);
            check(cpu.debugReadRegister("r0") == 0x80B3A291, "ARM11 legacy LDR alignment wrong");
            step(0xE8910005);
            check(cpu.debugReadRegister("r0") == 0xB3A29180 && cpu.debugReadRegister("r2") == 0xF7E6D5C4,
                "Legacy LDM rotated/spanned its words");
            cp.writeReg(id, 1, 0, 2, 0xF00000);
            auto &vfp = core.vfp11s[id]; vfp.writeSingleS(7, BIT(30), 8, 0, 0);
            for (unsigned i = 0; i < 32; ++i) vfp.writeSingleS(0, 0x55000000 + i, i >> 1, 0, (i & 1) << 2);
            for (unsigned i = 0; i < 7; ++i) mem.write<uint32_t>(id, data + i * 4, 0xAB000000 + i);
            cpu.debugWriteRegister("r1", data); step(0xECB12B07); // FLDMIAX r1!,{d2-d4}
            uint32_t value;
            vfp.readSingleS(0, &value, 5, 0, 0);
            check(value == 0x5500000A && cpu.debugReadRegister("r1") == data + 28, "FLDMX loaded its unused trailing word");
            mem.write<uint32_t>(id, data + 24, 0xD00DFEED);
            cpu.debugWriteRegister("r1", data); step(0xECA12B07); // FSTMIAX r1!,{d2-d4}
            check(mem.read<uint32_t>(id, data + 24) == 0xD00DFEED && cpu.debugReadRegister("r1") == data + 28,
                "FSTMX accessed its unused trailing word");
            check(!vfp.loadMemoryD(6, 0, &value, 2) && !vfp.storeMemoryD(6, 0, &value, 2),
                "VFPv2 D=1 memory encoding accepted");
        }
        cpu.halt(0xFF);
    }
    auto &timers = core.timers;
    timers.writeMpTmcnt(ARM11A, 0, ~0u, 0);
    timers.writeMpReload(ARM11A, 0, ~0u, 1);
    timers.writeMpTmcnt(ARM11A, 0, ~0u, 1); // Single-shot, IRQ disabled.
    core.runFrame();
    check(timers.readMpTmirq(ARM11A, 0) == 1 && timers.readMpCounter(ARM11A, 0) == 0,
        "Private timer event flag incorrectly gated by interrupt enable");
    timers.writeMpTmirq(ARM11A, 0, ~0u, 0);
    check(timers.readMpTmirq(ARM11A, 0) == 1, "Timer event flag cleared by writing zero");
    timers.writeMpTmirq(ARM11A, 0, ~0u, 1);
    check(!timers.readMpTmirq(ARM11A, 0), "Timer event flag W1C failed");
}

static void testArm11CycleCounter(ScriptSession& session) {
    session.start(true);
    auto &core = *session.core; auto &cp = core.cp15; auto &mem = core.memory;
    constexpr uint32_t code = 0x20030000;
    for (auto &cpu : core.arms) cpu.halt(0xFF);
    for (CpuId id : {ARM11A, ARM11B}) cp.writeReg(id, 1, 0, 0, 0);
    auto step = [&](CpuId id, uint32_t opcode, uint32_t value = 0) {
        for (auto &cpu : core.arms) cpu.halt(0xFF);
        auto &cpu = core.arms[id]; cpu.unhalt(0xFF);
        mem.write<uint32_t>(id, code, opcode); mem.write<uint32_t>(id, code + 4, 0xEAFFFFFE);
        cpu.debugWriteRegister("cpsr", 0xD3); cpu.debugWriteRegister("r0", value);
        cpu.debugWriteRegister("pc", code);
        check(session.advance(id) == "step" && cpu.debugPc() == code + 4, "PMU instruction failed to step");
        return cpu.debugReadRegister("r1");
    };
    auto nops = [&](CpuId id, unsigned count) { while (count--) step(id, 0xE1A00000); };
    auto read = [&](CpuId id, unsigned reg) { return cp.readReg(id, 15, 12, reg); };
    auto write = [&](CpuId id, unsigned reg, uint32_t value) { cp.writeReg(id, 15, 12, reg, value); };
    step(ARM11A, 0xEE0F0F3C, 123); // MCR CCNT while disabled.
    nops(ARM11A, 8);
    check(read(ARM11A, 1) == 123, "Disabled CCNT advanced");
    write(ARM11A, 0, 5); // Enable/reset; documented three-clock enable delay.
    nops(ARM11A, 3); check(read(ARM11A, 1) == 0, "PMU enable delay missing");
    nops(ARM11A, 4); check(read(ARM11A, 1) == 4, "CCNT does not count CPU clocks");
    check(step(ARM11A, 0xEE1F1F3C) == 4 && read(ARM11A, 1) == 5,
          "Guest MRC did not observe the advancing CCNT");
    check(step(ARM11A, 0xEE3F1F3C) == 0, "Opcode1 bank aliased the PMU");
    write(ARM11B, 0, 5); nops(ARM11A, 4);
    check(read(ARM11B, 1) == 0, "Another CPU advanced a halted core's CCNT");
    nops(ARM11B, 4); check(read(ARM11B, 1) == 1, "Per-core CCNT did not advance independently");

    write(ARM11A, 0, 0); write(ARM11A, 0, 0x0FF0000F); // Cycles in PMN0; CCNT /64.
    nops(ARM11A, 3); nops(ARM11A, 63);
    check(read(ARM11A, 1) == 0 && read(ARM11A, 2) == 63, "CCNT divider affected event counting");
    nops(ARM11A, 1);
    check(read(ARM11A, 1) == 1 && read(ARM11A, 2) == 64, "CCNT /64 lost its phase");
    write(ARM11A, 0, 0x0FF00001);
    write(ARM11A, 1, 0xFFFFFFFE); write(ARM11A, 2, 0xFFFFFFFF); nops(ARM11A, 3);
    check(read(ARM11A, 1) == 1 && read(ARM11A, 2) == 2 && (read(ARM11A, 0) & 0x700) == 0x500,
          "PMU wraparound/overflow flags incorrect");
    write(ARM11A, 0, 0x0FF00401);
    check((read(ARM11A, 0) & 0x700) == 0x100, "PMNC W1C cleared another overflow flag");
    write(ARM11A, 0, 0x0FF00101);
    check(!(read(ARM11A, 0) & 0x700), "PMNC W1C did not clear overflow");
    write(ARM11A, 3, 0x12345678); write(ARM11A, 0, 2);
    check(read(ARM11A, 1) == 1 && !read(ARM11A, 2) && !read(ARM11A, 3), "PMNC.P reset CCNT or retained PMNs");
    write(ARM11A, 2, 99); write(ARM11A, 0, 4);
    check(!read(ARM11A, 1) && read(ARM11A, 2) == 99 && !(read(ARM11A, 0) & 6), "PMNC.C/P reset/readback incorrect");
    write(ARM11A, 0, UINT32_MAX);
    check(read(ARM11A, 0) == 0x0FFFF079, "PMNC reserved bits or W1C mask incorrect");

    write(ARM11A, 0, 0); write(ARM11A, 0, 5); nops(ARM11A, 4);
    step(ARM11A, 0xE320F003); // WFI standby excludes elapsed master clocks.
    uint32_t before = read(ARM11A, 1); core.runFrame();
    check(read(ARM11A, 1) == before, "CCNT counted WFI standby clocks");

    // A real guest polling delay, like svcSleepThread, must terminate without
    // a host clock, forced register value or watchdog interruption.
    const uint32_t program[] = {0xEE1F1F3C,0xEE1F2F3C,0xE0422001,0xE3520C02,
                                0x3AFFFFFB,0xE3A03001,0xE320F003,0xEAFFFFFE};
    for (unsigned i = 0; i < 8; ++i) mem.write<uint32_t>(ARM11A, code + i * 4, program[i]);
    auto &cpu = core.arms[ARM11A]; cpu.unhalt(0xFF);
    cpu.debugWriteRegister("r3", 0); cpu.debugWriteRegister("pc", code);
    core.runFrame();
    check(cpu.debugReadRegister("r3") == 1 && (cpu.halted & 1), "Guest CCNT sleep loop did not finish");
    session.start(true);
    puts("ARM11-CCNT-PASS");
}

static void testClockSwitching(ScriptSession& session) {
    int originalSystem = session.systemType;
    session.systemType = 2;
    for (unsigned mode : {0, 1, 2, 3, 5}) {
        unsigned scale = mode == 5 ? 3 : mode == 3 ? 2 : 1;
        for (int target = 0; target < MAX_CPUS; ++target) {
            session.start(true);
            auto& core = *session.core;
            // Powered-off C/D must not block the WFI handshake.
            core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, mode);
            check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 0, "Clock changed before WFI");
            core.interrupts.halt(ARM11A);
            core.interrupts.halt(ARM11B, 1); // WFE is not sufficient.
            check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 0, "WFE incorrectly completed clock switch");
            core.interrupts.halt(ARM11B);
            check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == mode, "WFI did not apply SoC mode");
            if (mode) check(core.interrupts.readCfg11MpClkcnt() & BIT(15), "Clock switch status not set");
            core.interrupts.writeCfg11MpClkcnt(BIT(15), BIT(15));
            check(!(core.interrupts.readCfg11MpClkcnt() & BIT(15)), "Clock switch acknowledgement failed");
            for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
            CpuId id = CpuId(target);
            if (id == ARM11C || id == ARM11D) core.interrupts.writeCfg11MpBootcnt(id, 1);
            auto& cpu = core.arms[id];
            cpu.unhalt(0xFF);
            uint32_t code = 0x20030000;
            core.memory.write<uint32_t>(id, code, 0xE2800001); // add r0,r0,#1 (1 tick)
            core.memory.write<uint32_t>(id, code + 4, 0xEAFFFFFD); // b code (3 ticks)
            cpu.debugWriteRegister("cpsr", 0xD3);
            cpu.debugWriteRegister("r0", 0);
            cpu.debugWriteRegister("pc", code);
            check(session.advance(id) == "step" && session.advance(id) == "step", "Clock test warm-up failed");
            core.timers.writeMpCounter(ARM11A, 0, UINT32_MAX, 1000000);
            core.timers.writeMpTmcnt(ARM11A, 0, UINT32_MAX, 1);
            core.timers.writeTmCntL(0, 0xFFFF, 0);
            core.timers.writeTmCntH(0, 0xFFFF, 0x80);
            uint32_t mpBefore = core.timers.readMpCounter(ARM11A, 0);
            check(mpBefore == 1000000, "ARM11 timer readback exceeds its loaded value");
            uint64_t before = core.currentCycle();
            uint32_t count = cpu.debugReadRegister("r0");
            for (unsigned step = 0; step < 600; ++step)
                check(session.advance(id) == "step", "Clock-scaled instruction did not step");
            uint64_t delta = core.currentCycle() - before;
            check(delta == (id == ARM9 ? 2400U : 1200U / scale), "CPU clock/master-cycle ratio incorrect");
            check(cpu.debugReadRegister("r0") == count + 300, "Clock scaling lost instructions");
            uint32_t mpDelta = mpBefore - core.timers.readMpCounter(ARM11A, 0);
            uint32_t expected = delta * scale / 2;
            check(mpDelta >= expected - 1 && mpDelta <= expected + 1, "ARM11 timer did not follow CPU clock");
            check(core.timers.readTmCntL(0) == delta / 4, "ARM9 timer changed frequency with ARM11");
        }
    }
    session.start(true);
    auto& core = *session.core;
    core.interrupts.halt(ARM11A);
    core.interrupts.halt(ARM11B);
    // A request while already in WFI must apply without another instruction.
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 5);
    check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 5, "Idle clock request was not applied");
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 7);
    check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 5, "Undocumented mode changed the clock");
    core.interrupts.writeCfg11MpBootcnt(ARM11C, 1);
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 3);
    core.interrupts.halt(ARM11C, 1);
    check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 5, "Powered-on secondary core did not gate clock switching");
    core.interrupts.halt(ARM11C);
    check((core.interrupts.readCfg11MpClkcnt() >> 16 & 7) == 3, "Secondary WFI did not release clock switching");
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 5);
    core.timers.writeMpCounter(ARM11A, 0, UINT32_MAX, 12345);
    core.timers.writeMpTmcnt(ARM11A, 0, UINT32_MAX, 1);
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 1);
    check(core.timers.readMpCounter(ARM11A, 0) == 12345, "Clock change altered active timer count");
    core.interrupts.writeCfg11MpClkcnt(UINT32_MAX, 5);
    core.timers.writeMpReload(ARM11A, 0, UINT32_MAX, 0);
    core.timers.writeMpCounter(ARM11A, 0, UINT32_MAX, 0);
    core.timers.writeMpTmcnt(ARM11A, 0, UINT32_MAX, 7);
    // A zero reload at 3x must not trap the scheduler in same-timestamp events.
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    check(session.advance() == "frame", "Fast zero-reload timer prevented frame progress");
    check(core.timers.readMpTmirq(ARM11A, 0) == 1 && core.timers.readMpCounter(ARM11A, 0) == 0,
          "Zero-reload timer status/count incorrect");

    session.systemType = 1;
    session.start(true);
    session.core->interrupts.writeCfg11MpClkcnt(UINT32_MAX, 5);
    session.core->interrupts.halt(ARM11A);
    session.core->interrupts.halt(ARM11B);
    check(session.core->interrupts.readCfg11MpClkcnt() == 0, "Old 3DS accepted a New 3DS clock mode");
    session.systemType = originalSystem;
    session.start(true);
}

static void testGpuIrqSummary(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& mem = core.memory;
    auto status = [&]() { return mem.read<uint32_t>(ARM11A, 0x10400034); };
    check(status() == 0, "GPU IRQ summary was not reset");
    // Peripheral completion is visible without enabling or targeting the GIC.
    core.gpu.endFill(0); core.gpu.endFill(1); core.gpu.endCopy();
    check(status() == (BIT(26) | BIT(27) | BIT(30)), "GPU completion summary bits incorrect");
    mem.write<uint32_t>(ARM11A, 0x10400034, UINT32_MAX);
    check(status() == (BIT(26) | BIT(27) | BIT(30)), "Read-only GPU summary was writable");
    mem.write<uint8_t>(ARM11A, 0x1040001D, 0); // Other byte must not acknowledge fill 0.
    check(status() & BIT(26), "Unrelated fill write cleared IRQ summary");
    mem.write<uint8_t>(ARM11A, 0x1040001C, 0);
    check(status() == (BIT(27) | BIT(30)), "Fill 0 acknowledgement cleared wrong summary bits");
    mem.write<uint8_t>(ARM11A, 0x1040002C, 0);
    mem.write<uint8_t>(ARM11A, 0x10400C19, 0);
    check(status() == 0, "Fill/transfer acknowledgement left summary asserted");

    for (int screen = 0; screen < 2; ++screen) {
        uint32_t base = 0x10400400 + screen * 0x100;
        mem.write<uint32_t>(ARM11A, base + 0x74, 1 | BIT(9));
        core.pdc.drawFrame();
        check(!(status() & BIT(28 + screen)), "Masked VBlank asserted summary");
        mem.write<uint32_t>(ARM11A, base + 0x74, 1);
        check(status() == BIT(28 + screen), "Unmasked pending VBlank missing from summary");
        mem.write<uint8_t>(ARM11A, base + 0x7A, 2);
        check(status() == 0, "PDC acknowledgement left summary asserted");
        mem.write<uint32_t>(ARM11A, base + 0x74, 0);
    }

    // Only request byte 0 enabled, compare = 1. Repeat the firmware's
    // acknowledge -> command list -> poll sequence to catch stale status.
    mem.write<uint32_t>(ARM11A, 0x104010C0, 0xFFFFFFFE);
    mem.write<uint32_t>(ARM11A, 0x104010C4, UINT32_MAX);
    mem.write<uint8_t>(ARM11A, 0x10401080, 1);
    constexpr uint32_t commands = 0x20060000;
    mem.write<uint32_t>(ARM11A, commands, 1);
    mem.write<uint32_t>(ARM11A, commands + 4, 0x00010010); // IRQ_REQ0, byte 0.
    mem.write<uint32_t>(ARM11A, commands + 8, 0);
    mem.write<uint32_t>(ARM11A, commands + 12, 0x00000010); // No byte lanes; pad to 16 bytes.
    for (int repeat = 0; repeat < 2; ++repeat) {
        mem.write<uint32_t>(ARM11A, 0x10401000, 0);
        check(status() == 0, "P3D acknowledgement failed before list submission");
        mem.write<uint32_t>(ARM11A, 0x104018E0, 2);
        mem.write<uint32_t>(ARM11A, 0x104018E8, commands >> 3);
        mem.write<uint32_t>(ARM11A, 0x104018F0, 1);
        check(status() == BIT(31), "Command-list IRQ missing from GPU summary");
        check(mem.read<uint8_t>(ARM11B, 0x10400037) == 0x80 &&
              mem.read<uint16_t>(ARM11B, 0x10400036) == 0x8000,
              "GPU summary byte lanes or cross-core visibility incorrect");
        core.interrupts.writeMpIpClear(1, UINT32_MAX, BIT(13));
        check(status() == BIT(31), "GIC acknowledgement cleared peripheral status");
    }
    // Multiple P3D request banks contribute to the single summary bit.
    mem.write<uint32_t>(ARM11A, 0x104010C4, 0xFFFFFFFE);
    mem.write<uint8_t>(ARM11A, 0x104010A0, 1);
    mem.write<uint8_t>(ARM11A, 0x10401060, 1);
    mem.write<uint8_t>(ARM11A, 0x10401000, 0);
    check(status() == BIT(31), "Acknowledging one P3D bank cleared another bank's summary");
    mem.write<uint8_t>(ARM11A, 0x10401020, 0);
    check(status() == 0, "Final P3D acknowledgement left summary asserted");
    session.start(true);
    check(session.core->memory.read<uint32_t>(ARM11A, 0x10400034) == 0,
          "GPU summary survived session reset");
}

static void testGpuInterruptLines(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& irq = core.interrupts; auto& gpu = core.gpu;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    irq.writeMpIge(1, 1); irq.writeMpIle(ARM11A, 1, 1);
    gpu.writeIrqMaskL(UINT32_MAX, 0xFFFFFFFE); gpu.writeIrqMaskH(UINT32_MAX, UINT32_MAX);
    gpu.writeIrqCmp(0, 0xFF, 1);
    auto config = [&](unsigned type, bool edge) {
        irq.writeMpConfig(ARM11A, type / 16, 3U << ((type & 15) * 2), (edge ? 2U : 0U) << ((type & 15) * 2));
    };
    for (unsigned type = 40; type <= 45; ++type) {
        unsigned bit = BIT(type & 31), summary = BIT(type - 40 + 26);
        auto raise = [&]() {
            if (type < 42) gpu.endFill(type - 40);
            else if (type < 44) {
                core.pdc.writeInterruptType(type - 42, UINT32_MAX, 1);
                core.pdc.drawFrame();
            } else if (type == 44) gpu.endCopy();
            else gpu.writeIrqReq<0>(0xFF, 1);
        };
        auto clear = [&]() {
            if (type < 42) gpu.writeFillCnt(type - 40, BIT(1), 0);
            else if (type < 44) core.pdc.writeFramebufSelAck(type - 42, BIT(17), BIT(17));
            else if (type == 44) gpu.writeCopyCnt(BIT(8), 0);
            else gpu.writeIrqAck(0, 0xFF, 0);
        };
        irq.writeMpTarget(type, 1); config(type, false); clear();
        irq.writeMpIeClear(1, UINT32_MAX, bit); raise();
        check((gpu.readPscIrqStat() & summary) && (irq.readMpLine(1) & bit) && !(irq.readMpIp(ARM11A, 1) & bit),
              "GPU source status/line was gated by the GIC, or disabled level became pending");
        irq.writeMpIeSet(1, UINT32_MAX, bit);
        check(irq.readMpAck(ARM11A) == type && !(irq.readMpIp(ARM11A, 1) & bit), "GPU level acknowledgement failed");
        irq.writeMpEoi(ARM11A, UINT32_MAX, type);
        check(irq.readMpAck(ARM11A) == type, "Held GPU interrupt failed to repend after EOI");
        clear();
        check(!(gpu.readPscIrqStat() & summary) && !(irq.readMpLine(1) & bit) && (irq.readMpIa(ARM11A, 1) & bit),
              "Peripheral acknowledgement did not lower its line or cleared GIC active state");
        irq.writeMpEoi(ARM11A, UINT32_MAX, type);
        check(irq.readMpAck(ARM11A) == 0x3FF, "GPU source remained pending after peripheral ack and EOI");
        config(type, true); raise(); check(irq.readMpAck(ARM11A) == type, "GPU rising edge did not latch");
        irq.writeMpEoi(ARM11A, UINT32_MAX, type);
        check(irq.readMpAck(ARM11A) == 0x3FF, "Held GPU edge source repended at EOI");
        raise();
        if (type == 42 || type == 43) {
            check(irq.readMpAck(ARM11A) == type, "Next PDC frame failed to produce another edge without peripheral ack");
            irq.writeMpEoi(ARM11A, UINT32_MAX, type);
        } else check(irq.readMpAck(ARM11A) == 0x3FF, "Already asserted GPU source generated another edge");
        clear(); raise(); check(irq.readMpAck(ARM11A) == type, "GPU deassert/reassert did not generate a new edge");
        clear(); irq.writeMpEoi(ARM11A, UINT32_MAX, type);
        irq.writeMpIeClear(1, UINT32_MAX, bit);
        if (type == 42 || type == 43) core.pdc.writeInterruptType(type - 42, UINT32_MAX, 0);
    }
    // PDC masking changes its physical line without discarding source status.
    config(42, false); irq.writeMpIeSet(1, UINT32_MAX, BIT(10));
    core.pdc.writeInterruptType(0, UINT32_MAX, 1 | BIT(9)); core.pdc.drawFrame();
    check((core.pdc.readFramebufSelAck(0) & BIT(17)) && !(irq.readMpLine(1) & BIT(10)),
          "Masked PDC source asserted its input line");
    core.pdc.writeInterruptType(0, UINT32_MAX, 1);
    check(irq.readMpAck(ARM11A) == 42, "Unmasking pending PDC status did not raise its line");
    core.pdc.writeInterruptType(0, UINT32_MAX, 1 | BIT(9)); irq.writeMpEoi(ARM11A, UINT32_MAX, 42);
    check(irq.readMpAck(ARM11A) == 0x3FF, "Masked PDC source repended after EOI");
    core.pdc.writeFramebufSelAck(0, BIT(17), BIT(17));
    core.pdc.writeInterruptType(0, UINT32_MAX, 0); irq.writeMpIeClear(1, UINT32_MAX, BIT(10));
    // P3D's line is the OR of all latched interrupt banks.
    config(45, false); irq.writeMpIeSet(1, UINT32_MAX, BIT(13));
    gpu.writeIrqMaskH(UINT32_MAX, 0xFFFFFFFE); gpu.writeIrqCmp(8, 0xFF, 1);
    gpu.writeIrqReq<0>(0xFF, 1); gpu.writeIrqReq<8>(0xFF, 1);
    check(irq.readMpAck(ARM11A) == 45, "P3D multi-bank fixture failed to acknowledge");
    gpu.writeIrqAck(0, 0xFF, 0); irq.writeMpEoi(ARM11A, UINT32_MAX, 45);
    check((irq.readMpLine(1) & BIT(13)) && irq.readMpPending(ARM11A) == 45,
          "One P3D bank's ack lowered another bank's IRQ");
    gpu.writeIrqAck(8, 0xFF, 0);
    check(!(irq.readMpLine(1) & BIT(13)) && irq.readMpAck(ARM11A) == 0x3FF,
          "Last P3D bank ack left its level asserted");
    session.start(true);
}

static void testPdcPeriodicIrq(ScriptSession& session) {
    for (bool edge : {false, true}) {
        session.start(true);
        auto& core = *session.core; auto& irq = core.interrupts; auto& mem = core.memory;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        irq.writeMpIge(1, 1); irq.writeMpIle(ARM11A, 1, 1);
        for (unsigned screen = 0; screen < 2; ++screen) {
            unsigned type = 42 + screen;
            irq.writeMpTarget(type, 1);
            irq.writeMpIeSet(1, UINT32_MAX, BIT(type & 31));
            irq.writeMpConfig(ARM11A, 2, 3U << ((type - 32) * 2), (edge ? 3U : 1U) << ((type - 32) * 2));
            unsigned base = 0x10400400 + screen * 0x100;
            mem.write<uint32_t>(ARM11A, base + 0x24, 413);
            mem.write<uint32_t>(ARM11A, base + 0x40, (406U << 16) | 402U);
            mem.write<uint32_t>(ARM11A, base + 0x74, 0x10501);
        }
        for (unsigned frame = 0; frame < 5; ++frame) {
            check(session.advance() == "frame", "PDC periodic IRQ fixture failed to advance");
            check((irq.readMpLine(1) & (BIT(10) | BIT(11))) == (BIT(10) | BIT(11)), "PDC IRQ area missing at frame boundary");
            for (unsigned screen = 0; screen < 2; ++screen) {
                unsigned type = 42 + screen;
                check(irq.readMpAck(ARM11A) == type, "PDC stopped generating VBlank interrupts without peripheral ack");
                // End the window before EOI in level mode; otherwise a held
                // level correctly repends and obscures the other source.
                if (!edge) core.pdc.endVblank(screen);
                irq.writeMpEoi(ARM11A, UINT32_MAX, type);
            }
            check(irq.readMpAck(ARM11A) == 0x3FF, "PDC edge repeated before its next frame");
        }
        // In edge mode, explicitly run to the scheduled expiry, proving that
        // the live source/summary drops without any guest PDC acknowledgement.
        if (edge) {
            uint64_t deadline = core.currentCycle() + (268111856ULL / 60) * 4 / 413 + 2;
            for (;;) {
                auto event = core.events.front();
                if (event.cycles > deadline) break;
                core.globalCycles = event.cycles;
                (*event.task)();
                core.events.erase(core.events.begin());
            }
            core.globalCycles = deadline;
            check(!(irq.readMpLine(1) & (BIT(10) | BIT(11))) && !(core.gpu.readPscIrqStat() & (BIT(28) | BIT(29))),
                  "PDC IRQ area stayed latched beyond its timed expiry");
        }
    }
    session.start(true);
}

static void testPdcRegisters(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core;
    auto& mem = core.memory;
    for (int screen = 0; screen < 2; ++screen) {
        uint32_t base = 0x10400400 + screen * 0x100;
        for (unsigned off = 0; off <= 0x64; off += 4) {
            if (off >= 0x50 && off < 0x5C) continue;
            uint32_t allowed = off == 0x48 ? 0x101 : off == 0x4C ? 0xFFFFFF : UINT32_MAX;
            uint32_t value = 0x12345678 ^ (off * 0x01010101) ^ screen;
            mem.write<uint32_t>(ARM11A, base + off, value);
            check(mem.read<uint32_t>(ARM11A, base + off) == (value & allowed), "PDC timing readback failed");
            mem.write<uint8_t>(ARM11A, base + off + 1, 0xAB);
            value = (value & ~0xFF00U) | 0xAB00;
            check(mem.read<uint32_t>(ARM11A, base + off) == (value & allowed), "PDC byte write damaged timing");
            mem.write<uint16_t>(ARM11A, base + off + 2, 0xCDEF);
            value = (value & 0xFFFF) | 0xCDEF0000;
            check(mem.read<uint32_t>(ARM11A, base + off) == (value & allowed), "PDC halfword write damaged timing");
        }
        for (unsigned off : {0x50, 0x54}) {
            mem.write<uint32_t>(ARM11A, base + off, UINT32_MAX);
            check(mem.read<uint32_t>(ARM11A, base + off) == 0, "Untimed PDC beam counter became writable");
        }
        mem.write<uint32_t>(ARM11A, base + 0x80, 0);
        for (unsigned i = 0; i < 256; ++i)
            mem.write<uint32_t>(ARM11A, base + 0x84, 0xFF000000 | ((i ^ screen) * 0x010101));
        mem.write<uint32_t>(ARM11A, base + 0x80, 0);
        for (unsigned i = 0; i < 256; ++i)
            check(mem.read<uint32_t>(ARM11A, base + 0x84) == ((i ^ screen) * 0x010101),
                  "PDC LUT storage/index increment failed");
        check(mem.read<uint32_t>(ARM11A, base + 0x84) == unsigned(screen * 0x010101),
              "PDC LUT read index did not wrap");
        mem.write<uint32_t>(ARM11A, base + 0x80, 255);
        mem.write<uint32_t>(ARM11A, base + 0x84, 0x00112233);
        mem.write<uint32_t>(ARM11A, base + 0x84, 0x00445566);
        mem.write<uint32_t>(ARM11A, base + 0x80, 255);
        check(mem.read<uint32_t>(ARM11A, base + 0x84) == 0x112233 &&
              mem.read<uint32_t>(ARM11A, base + 0x84) == 0x445566, "PDC LUT write index did not wrap");
        mem.write<uint32_t>(ARM11A, base + 0x80, 255);
        mem.write<uint8_t>(ARM11A, base + 0x85, 0xAA);
        mem.write<uint32_t>(ARM11A, base + 0x80, 255);
        check(mem.read<uint32_t>(ARM11A, base + 0x84) == 0x11AA33, "PDC LUT byte lanes failed");
        for (unsigned off : {0x94, 0x98}) {
            mem.write<uint32_t>(ARM11A, base + off, 0x1831234F + screen * 0x100000);
            check(mem.read<uint32_t>(ARM11A, base + off) == 0x18312340U + screen * 0x100000,
                  "PDC framebuffer B readback failed");
        }
    }
    core.interrupts.writeMpIge(UINT32_MAX, 1);
    core.interrupts.writeMpIle(ARM11A, UINT32_MAX, 1);
    core.interrupts.writeMpTarget(0x2A, 1);
    core.interrupts.writeMpTarget(0x2B, 1);
    core.interrupts.writeMpIeSet(1, UINT32_MAX, BIT(10) | BIT(11));
    for (int screen = 0; screen < 2; ++screen) {
        uint32_t base = 0x10400400 + screen * 0x100;
        for (unsigned enabled = 0; enabled < 2; ++enabled)
        for (unsigned masks = 0; masks < 8; ++masks) {
            core.pdc.writeInterruptType(1 - screen, UINT32_MAX, 0);
            mem.write<uint32_t>(ARM11A, base + 0x74, enabled | (masks << 8));
            mem.write<uint32_t>(ARM11A, base + 0x78, 0x70001); // Ack all; select buffer 1.
            core.interrupts.writeMpIpClear(1, UINT32_MAX, UINT32_MAX);
            core.pdc.drawFrame();
            uint32_t expected = enabled && !(masks & 2) ? BIT(10 + screen) : 0;
            check((core.interrupts.readMpIp(ARM11A, 1) & (BIT(10) | BIT(11))) == expected,
                  "PDC VBlank ignored enable or its own mask");
            uint32_t status = mem.read<uint32_t>(ARM11A, base + 0x78);
            check(bool(status & BIT(17)) == bool(enabled), "PDC VBlank status did not track the enabled controller");
            if (enabled) check(status & BIT(4), "PDC current buffer did not latch at VBlank");
            mem.write<uint8_t>(ARM11A, base + 0x7A, 2); // W1C VBlank only.
            check(mem.read<uint32_t>(ARM11A, base + 0x78) == (status & ~BIT(17)),
                  "PDC IRQ acknowledgement damaged buffer selection");
        }
    }
    session.start(true);
    check(session.core->pdc.readTiming(0, 0) == 0 && session.core->pdc.readLutData(1) == 0,
          "PDC reset retained timing or LUT state");
}

static uint8_t i2cReadMcu(Core& core, uint8_t reg) {
    i2cSend(core, 0x4A, 0x82); i2cSend(core, reg, 0x80); i2cSend(core, 0x4B, 0x82);
    core.memory.write<uint8_t>(ARM9, 0x10144001, 0xA1);
    return core.memory.read<uint8_t>(ARM9, 0x10144000);
}
static void testMcuPower(ScriptSession& session) {
    for (CpuId id : {ARM9, ARM11A})
    for (bool stepping : {false, true})
    for (uint8_t request : {1, 2, 4, 7}) {
        session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        auto& cpu = core.arms[id];
        cpu.unhalt(0xFF);
        const uint32_t code = 0x20030000, marker = code + 0x100;
        core.memory.write<uint32_t>(id, code, 0xE5C10000); // strb r0,[r1]: final I2C bus control write
        core.memory.write<uint32_t>(id, code + 4, 0xE5832000); // str r2,[r3]: must not execute
        core.memory.write<uint32_t>(id, marker, 0);
        cpu.debugWriteRegister("cpsr", 0xD3);
        cpu.debugWriteRegister("r0", 0x81);
        cpu.debugWriteRegister("r1", 0x10144001);
        cpu.debugWriteRegister("r2", 0x12345678);
        cpu.debugWriteRegister("r3", marker);
        cpu.debugWriteRegister("pc", code);
        i2cWrite(core, 0x4A, 0x20, 0); // no request
        check(!core.i2c.powerRequest(), "Zero power command stopped the guest");
        i2cSend(core, 0x4A, 0x82);
        i2cSend(core, 0x20, 0x80);
        core.i2c.writeBusData(1, request);
        const std::string reason = (request & 1) ? "poweroff" : "reboot";
        check(session.advance(stepping ? int(id) : -1) == reason, "MCU power stop reason missing");
        check(core.i2c.powerRequest() == request && cpu.debugPc() == code + 4,
              "Power request did not stop at the requesting instruction");
        check(core.memory.read<uint32_t>(id, marker) == 0, "Guest executed past power request");
        uint64_t cycle = core.currentCycle();
        core.runFrame(); // Core callers must not bypass the terminal state.
        check(core.currentCycle() == cycle && cpu.debugPc() == code + 4,
              "Direct core execution bypassed power request");
        i2cWrite(core, 0x4A, 0x20, request == 1 ? 4 : 1);
        check(core.i2c.powerRequest() == request, "A later request overwrote the first");
        if (!(request & 1)) continue; // Reboots carry on; see testGuestReboot.
        check(!session.autoRun && session.advance() == reason && session.advance(id) == reason,
              "Power reason was not retained");
        bool rejected = false;
        try { session.resume(); } catch (const std::runtime_error&) { rejected = true; }
        check(rejected, "Resume bypassed a terminal power request");
    }
    session.start(true);
    check(!session.core->i2c.powerRequest(), "Reset retained the power request");
}

static void testGuestReboot(ScriptSession& session) {
    const int system = session.systemType;
    struct Case { uint8_t request; bool ds, twl, keepFcram, keepBootenv; };
    const Case cases[] = {
        {4, false, false, true, true},   // Native mode, whatever the TWL flag says
        {4, true, true, true, true},     // DSi mode
        {4, true, false, false, true},   // DS mode also resets FCRAM
        {12, false, false, false, true}, // Explicit FCRAM reset alongside
        {2, false, false, false, false}, // Full reboot
        {6, false, false, false, false},
    };
    for (int model : {1, 2}) for (const Case& test : cases) {
        session.systemType = model; session.start(true);
        auto& old = *session.core;
        old.memory.write<uint32_t>(ARM9, 0x10010000, 0xB007);
        const std::pair<CpuId, uint32_t> ram[] = {{ARM9, 0x08000100}, {ARM11A, 0x18000100},
            {ARM11A, 0x1FF80100}, {ARM11A, 0x20000100}, {ARM11A, 0x27FFFFFC}};
        for (auto& word : ram) old.memory.write<uint32_t>(word.first, word.second, word.second ^ 0x5A5A5A5A);
        if (test.ds) {
            old.memory.write<uint32_t>(ARM9, 0x10018000, 1);
            old.memory.write<uint32_t>(ARM11A, 0x10141100, 0x8000);
        }
        i2cWrite(old, 0x4A, 0x02, test.twl ? 0x43 : 3);
        i2cWrite(old, 0x4A, 0x60, 5); i2cWrite(old, 0x4A, 0x61, 0xA0 + test.request);
        // State that must not leak into the next boot.
        old.cp15.writeReg(ARM11A, 13, 0, 1, 0x1234);
        old.interrupts.writeCfg11MpBootcnt(3, 1);
        old.input.pressKey(3); old.input.setScriptKeys(1);
        const uint64_t cycle = old.currentCycle(), frame = old.frameCounter;

        i2cWrite(old, 0x4A, 0x20, test.request);
        session.resume(); // A pending reboot does not prevent resuming.
        check(session.advance() == "reboot" && session.autoRun && session.core.get() == &old,
              "Reboot was not reported from the old core");
        check(session.advance(ARM9) == "step", "Guest did not run after rebooting");

        auto& core = *session.core;
        check(!core.i2c.powerRequest() && core.n3dsMode == (model == 2), "Rebooted core has the wrong state");
        check(core.arms[ARM9].debugPc() >= 0xFFFF0000 && core.arms[ARM11A].debugPc() < 0x20000,
              "Reboot did not re-enter the boot ROMs");
        check(core.memory.read<uint32_t>(ARM9, 0x10010000) == (test.keepBootenv ? 0xB007U : 0U),
              "CFG9_BOOTENV retention mismatch");
        for (auto& word : ram)
            check(core.memory.read<uint32_t>(word.first, word.second) ==
                (word.second < 0x20000000 || test.keepFcram ? word.second ^ 0x5A5A5A5A : 0U),
                "RAM retention mismatch across reboot");
        check(core.cp15.readReg(ARM11A, 13, 0, 1) == 0 && !core.interrupts.cfg11MpBootcnt[1],
              "CPU state leaked across reboot");
        check(core.input.readHidPad() == (0xFFF & ~(BIT(3) | BIT(0))), "Held keys were lost across reboot");
        check(core.frameCounter == frame && core.currentCycle() >= cycle + 268111856 / 200,
              "Reboot rewound time or skipped the reset delay");
        i2cWrite(core, 0x4A, 0x60, 5);
        check(i2cReadMcu(core, 0x61) == 0xA0 + test.request, "MCU RAM was lost across reboot");
        check(i2cReadMcu(core, 0x02) == 0, "TWL MCU registers survived reboot");
        check(session.advance() == "frame", "Rebooted guest did not complete a frame");
    }

    // FCRAM reset and the sleep signal alone leave the guest running.
    session.systemType = 2; session.start(true);
    auto& core = *session.core;
    core.memory.write<uint32_t>(ARM11A, 0x20000100, 0x12345678);
    core.memory.write<uint32_t>(ARM11A, 0x18000100, 0x12345678);
    i2cWrite(core, 0x4A, 0x20, 0x10);
    check(!core.i2c.powerRequest() && core.memory.read<uint32_t>(ARM11A, 0x20000100) == 0x12345678,
          "Sleep signal had a visible effect");
    uint32_t tag = core.memory.memMap11[0x20000].tag;
    i2cWrite(core, 0x4A, 0x20, 0x08);
    check(!core.i2c.powerRequest() && !core.memory.read<uint32_t>(ARM11A, 0x20000100) &&
        core.memory.read<uint32_t>(ARM11A, 0x18000100) == 0x12345678 &&
        core.memory.memMap11[0x20000].tag != tag, "FCRAM-only reset failed");
    session.systemType = system; session.start(true);
}

static void i2cReadStart(Core& core, uint8_t device, uint8_t reg) {
    i2cSend(core, device, 0x82);
    i2cSend(core, reg, 0x80);
    i2cSend(core, device | 1, 0x82);
}
static uint8_t i2cReadByte(Core& core, bool last = true) {
    core.memory.write<uint8_t>(ARM9, 0x10144001, last ? 0xA1 : 0xB0);
    return core.memory.read<uint8_t>(ARM9, 0x10144000);
}
static uint8_t i2cRead(Core& core, uint8_t device, uint8_t reg) {
    i2cReadStart(core, device, reg);
    return i2cReadByte(core);
}
static uint8_t lcdRead(Core& core, uint8_t device, uint8_t reg) {
    i2cWrite(core, device, 0x40, reg);
    i2cReadStart(core, device, 0x40);
    check(i2cReadByte(core, false) == reg, "LCD read did not return its address first");
    return i2cReadByte(core);
}
static void initLcd(Core& core) {
    auto& mem = core.memory;
    mem.write<uint32_t>(ARM11A, 0x10202014, 1);
    mem.write<uint32_t>(ARM11A, 0x1020200C, 0);
    for (int i = 0; i < 2; ++i) {
        mem.write<uint32_t>(ARM11A, 0x10202240 + i * 0x800, 0x5F);
        mem.write<uint32_t>(ARM11A, 0x10202244 + i * 0x800, 0x1023E);
        i2cWrite(core, 0x2C + i * 2, 0xFE, 0xAA);
        i2cWrite(core, 0x2C + i * 2, 0x60, 0);
        i2cWrite(core, 0x2C + i * 2, 0x01, 0x10);
    }
    i2cWrite(core, 0x4A, 0x22, 2);
    i2cWrite(core, 0x4A, 0x22, 0x28);
}
// Exercise the codec through its public SPI FIFO, including commands split
// across transfers with chip select held, as libn3ds does.
static void codecSend(Core& core, const std::vector<uint8_t>& bytes, bool deselect = true) {
    auto& mem = core.memory;
    mem.write<uint32_t>(ARM11A, 0x10142808, bytes.size());
    mem.write<uint32_t>(ARM11A, 0x10142800, 0xA000);
    for (size_t offset = 0; offset < bytes.size(); offset += 4) {
        uint32_t word = 0;
        for (size_t i = 0; i < 4 && offset + i < bytes.size(); ++i) word |= uint32_t(bytes[offset + i]) << (i * 8);
        mem.write<uint32_t>(ARM11A, 0x1014280C, word);
    }
    check(!(mem.read<uint32_t>(ARM11A, 0x10142800) & BIT(15)), "Codec SPI write did not complete");
    if (deselect) mem.write<uint32_t>(ARM11A, 0x10142804, 0);
}
static void codecWrite(Core& core, uint8_t page, uint8_t reg, uint8_t value) {
    codecSend(core, {0, page});
    codecSend(core, {uint8_t(reg << 1)}, false);
    codecSend(core, {value});
}
static std::vector<uint8_t> codecRead(Core& core, uint8_t page, uint8_t reg, unsigned size, unsigned split = 0) {
    codecSend(core, {0, page});
    codecSend(core, {uint8_t((reg << 1) | 1)}, false);
    auto& mem = core.memory;
    std::vector<uint8_t> bytes;
    for (unsigned offset = 0; offset < size;) {
        unsigned count = split && offset == 0 ? std::min(split, size) : size - offset;
        mem.write<uint32_t>(ARM11A, 0x10142808, count);
        mem.write<uint32_t>(ARM11A, 0x10142800, 0x8000);
        for (unsigned i = 0; i < count; i += 4) {
            uint32_t word = mem.read<uint32_t>(ARM11A, 0x1014280C);
            for (unsigned n = 0; n < 4 && i + n < count; ++n) bytes.push_back(word >> (n * 8));
        }
        check(!(mem.read<uint32_t>(ARM11A, 0x10142800) & BIT(15)), "Codec SPI read did not complete");
        offset += count;
    }
    mem.write<uint32_t>(ARM11A, 0x10142804, 0);
    return bytes;
}
static void testTouchCodec(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core;
    auto& input = core.input;
    auto control = [&]() { return codecRead(core, 103, 38, 1)[0]; };
    check(control() == 0, "Codec touchscreen control did not reset");
    codecWrite(core, 103, 38, 0x82);
    check(control() == 0x80, "Codec enable readback or ready flag incorrect");
    auto samples = [&](bool down, unsigned x, unsigned y) {
        auto bytes = codecRead(core, 251, 1, 52);
        check(codecRead(core, 251, 1, 52, 3) == bytes, "Split codec FIFO read damaged sample byte order");
        for (unsigned i = 0; i < 10; ++i) {
            unsigned value = (unsigned(bytes[i * 2]) << 8) | bytes[i * 2 + 1];
            unsigned coordinate = i < 5 ? x : y;
            check(bool(value & BIT(12)) == !down && !(value & 0xE000), "Codec touch pen-up flag incorrect");
            check((value & 0xFFF) >= coordinate && (value & 0xFFF) <= std::min(0xFFFU, coordinate + 1),
                  "Codec touch sample value or byte order incorrect");
        }
        // Circle Pad values have no pen-up flag, including when touch is up.
        for (unsigned i = 10; i < 26; ++i) {
            unsigned value = (unsigned(bytes[i * 2]) << 8) | bytes[i * 2 + 1];
            check(value == (i < 18 ? 1847U : 2147U), "Touch status corrupted Circle Pad samples");
        }
        check(control() == 0x80, "Codec enable changed with pen state");
        // The actual libn3ds HID predicate uses bit 12 in the first X sample.
        return !(((unsigned(bytes[0]) << 8) | bytes[1]) & BIT(12));
    };
    input.setLStick(100, -200);
    bool previous = samples(false, 0xFFF, 0xFFF);
    check(!previous, "Idle codec sample appeared pressed to libn3ds");
    for (const auto& point : {std::pair<int, int>{0, 0}, {300, 23}, {319, 239}}) {
        std::string press = "emu:pressScreen(" + std::to_string(point.first) + "," + std::to_string(point.second) + ")";
        check(session.runString(press), "Script touch press failed");
        bool down = samples(true, point.first * 0xFFF / 320, point.second * 0xFFF / 240);
        check(down && !previous, "Script touch did not produce a new press edge for libn3ds");
        check(session.runString("emu:releaseScreen()"), "Script touch release failed");
        previous = samples(false, 0xFFF, 0xFFF);
    }
    input.pressScreen(320, 240); // Host coordinates may reach the saturated endpoint.
    samples(true, 0xFFF, 0xFFF);
    check(session.runString("emu:pressScreen(10, 20); emu:releaseScreen()"), "Touch ownership setup failed");
    samples(true, 0xFFF, 0xFFF); // Releasing scripted touch restores the held host pen.
    input.releaseScreen(); samples(false, 0xFFF, 0xFFF);
    codecWrite(core, 103, 38, 0);
    check(control() == 0, "Codec touchscreen enable could not be cleared");
    input.pressScreen(10, 20);
    check(control() == 0, "Codec touchscreen control returned physical pen state");
    input.releaseScreen();
    session.start(true);
    check(codecRead(*session.core, 103, 38, 1)[0] == 0, "Core reset retained codec touchscreen enable");
}

static void testPowerButton(ScriptSession& session) {
    auto prepare = [&]() {
        session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.memory.write<uint16_t>(ARM11A, 0x10147026, BIT(9));
        core.interrupts.writeMpTarget(113, 1);
        core.interrupts.writeMpIeSet(3, UINT32_MAX, BIT(17));
        core.interrupts.writeMpIge(1, 1); core.interrupts.writeMpIle(ARM11A, 1, 1);
        core.interrupts.writeMpConfig(ARM11A, 7, 3 << 2, 3 << 2);
    };
    auto frames = [&](unsigned count) {
        for (unsigned n = 0; n < count; ++n) check(session.advance() == "frame", "Power input stopped execution directly");
    };
    auto status = [&]() { return i2cRead(*session.core, 0x4A, 0x10); };
    auto pending = [&]() { return bool(session.core->interrupts.readMpIp(ARM11A, 3) & BIT(17)); };
    auto acknowledge = [&]() {
        auto& irq = session.core->interrupts;
        check(irq.readMpAck(ARM11A) == 113, "POWER event did not reach GPIO IRQ113");
        irq.writeMpEoi(ARM11A, UINT32_MAX, 113);
    };
    prepare();
    check(session.runString("emu:pressPower(); emu:pressPower()"), "Lua POWER methods missing");
    frames(6);
    check(session.runString("emu:pressPower()"), "Repeated POWER press failed");
    frames(6);
    check(status() == 0 && !pending(), "POWER press event fired before the debounce interval");
    frames(1);
    check(status() == 1 && pending(), "POWER press was lost or repeat press restarted its timer");
    acknowledge();
    check(!pending() && !session.core->i2c.powerRequest(), "POWER input itself requested shutdown");
    frames(167); // 180 frames are just less than 3 seconds with the frame divider.
    check(status() == 0 && !pending(), "POWER held event fired before three emulated seconds");
    frames(1);
    check(status() == 2 && pending(), "POWER held event was not generated");
    acknowledge(); frames(30);
    check(status() == 0 && !pending(), "POWER events repeated while continuously held");
    check(session.runString("emu:releasePower(); emu:releasePower()"), "POWER release was not idempotent");
    frames(1); check(status() == 0, "POWER release synthesized an MCU event");

    prepare();
    check(session.runString("emu:pressPower()"), "POWER tap setup failed");
    frames(12); check(session.runString("emu:releasePower()"), "POWER tap release failed");
    frames(181);
    check(status() == 0 && !pending(), "Short POWER tap left a delayed press or held event");
    check(session.runString("emu:pressPower()"), "Second POWER press failed");
    frames(13); check(status() == 1, "Second POWER press was not armed"); acknowledge();
    check(session.runString("emu:releasePower()"), "Second POWER release failed");
    frames(181); check(status() == 0 && !pending(), "Releasing POWER failed to cancel the held event");

    prepare();
    check(session.runString("emu:pressPower()"), "POWER reset setup failed");
    frames(6); session.resetScripts(); frames(181);
    check(status() == 0 && !pending(), "Script reset retained delayed POWER events");
    check(session.runString("emu:pressPower()"), "POWER press after script reset failed");
    frames(13); session.resetScripts();
    check(status() == 1 && pending(), "Script reset erased an already-latched MCU event");
    acknowledge(); frames(181); check(status() == 0 && !pending(), "Script reset retained POWER held state");

    prepare();
    check(session.runString("emu:pressPower()"), "POWER coalescing setup failed");
    frames(181);
    check(status() == 3 && pending(), "Unread POWER press and held events did not coalesce"); acknowledge();
    check(session.runString("emu:releasePower(); emu:pressPower()"), "POWER re-arm failed");
    session.start(true);
    for (int i = 0; i < MAX_CPUS; ++i) session.core->arms[i].halt(0xFF);
    frames(181);
    check(status() == 0 && !session.core->i2c.powerRequest(), "Core reset retained POWER events or held state");
    session.start(true);
}

static void testGpioRegisters(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& input = core.input;
    check(mem.read<uint16_t>(ARM11A, 0x10147000) == 3, "GPIO0 idle inputs incorrect");
    input.pressScreen(10, 20);
    check(mem.read<uint16_t>(ARM9, 0x10147000) == 1, "GPIO0 did not reflect touch input");
    mem.write<uint16_t>(ARM9, 0x10147000, 0xFFFF);
    check(mem.read<uint16_t>(ARM11A, 0x10147000) == 1, "Read-only GPIO0 was writable");
    input.releaseScreen();
    for (unsigned address : {0x10147014U, 0x10147028U}) {
        check(mem.read<uint16_t>(ARM11A, address) == 0, "Fixed GPIO output did not reset");
        mem.write<uint16_t>(ARM9, address, 0xFFFF);
        check(mem.read<uint16_t>(ARM11B, address) == 1, "Fixed GPIO output retained reserved bits");
        mem.write<uint8_t>(ARM11A, address + 1, 0);
        check(mem.read<uint16_t>(ARM9, address) == 1, "Fixed GPIO high byte changed bit zero");
        mem.write<uint8_t>(ARM11A, address, 0);
    }
    mem.write<uint32_t>(ARM11A, 0x10147010, UINT32_MAX);
    check(mem.read<uint32_t>(ARM9, 0x10147010) == 0x03030303, "GPIO2 word masks/readback incorrect");
    mem.write<uint32_t>(ARM9, 0x10147020, 0xFFFF1234);
    check(mem.read<uint32_t>(ARM11A, 0x10147020) == 0x0FFF0234, "GPIO3 data/direction fields incorrect");
    mem.write<uint32_t>(ARM11A, 0x10147024, 0xF123FABC);
    check(mem.read<uint32_t>(ARM9, 0x10147024) == 0x01230ABC, "GPIO3 edge/enable fields incorrect");
    mem.write<uint8_t>(ARM9, 0x10147027, 0xFF);
    check(mem.read<uint16_t>(ARM11A, 0x10147026) == 0xF23, "GPIO3 IRQ byte lane damaged other pins");
    for (Input::GpioBank bank : {Input::GPIO2, Input::GPIO3}) {
        unsigned count = bank == Input::GPIO2 ? 2 : 12;
        for (unsigned pin = 0; pin < count; ++pin)
        for (bool output : {false, true}) for (bool rising : {false, true}) for (bool enable : {false, true}) {
            unsigned bit = BIT(pin), type = bank == Input::GPIO2 ? 100 + pin * 2 : 104 + pin;
            unsigned irqBit = BIT(type & 31);
            core.interrupts.writeMpTarget(type, 1);
            input.writeGpioEnable(bank, 0xFFFF, 0);
            input.writeGpioData(bank, 0xFFFF, bit); // Output readback stays high.
            input.writeGpioDirection(bank, 0xFFFF, output ? bit : 0);
            input.writeGpioEdge(bank, 0xFFFF, rising ? bit : 0);
            input.setGpioInput(bank, bit, bit);
            input.writeGpioEnable(bank, 0xFFFF, enable ? bit : 0);
            core.interrupts.writeMpIpClear(3, UINT32_MAX, UINT32_MAX);
            input.setGpioInput(bank, bit, 0);
            check(bool(core.interrupts.readMpIp(ARM11A, 3) & irqBit) == (enable && !output && !rising),
                  "GPIO falling-edge routing ignored direction/enable/edge");
            check(bool(input.readGpioData(bank) & bit) == output,
                  "GPIO input data write overrode external input or output latch readback failed");
            core.interrupts.writeMpIpClear(3, UINT32_MAX, UINT32_MAX);
            input.setGpioInput(bank, bit, 0);
            check(core.interrupts.readMpIp(ARM11A, 3) == 0, "Unchanged GPIO level generated an edge");
            input.setGpioInput(bank, bit, bit);
            check(bool(core.interrupts.readMpIp(ARM11A, 3) & irqBit) == (enable && !output && rising),
                  "GPIO rising-edge routing ignored direction/enable/edge");
        }
    }
    session.start(true);
}

static void testMcuGpio(ScriptSession& session) {
    session.start(true);
    auto& core = *session.core; auto& mem = core.memory; auto& irq = core.interrupts;
    constexpr uint32_t pin = BIT(9), irqBit = BIT(17);
    irq.writeMpIge(1, 1); irq.writeMpIle(ARM11A, 1, 1);
    irq.writeMpTarget(113, 1); irq.writeMpIeSet(3, UINT32_MAX, irqBit);
    irq.writeMpConfig(ARM11A, 7, 3 << 2, 3 << 2); // GPIO pulse -> GIC edge 1-N.
    auto pending = [&]() { return bool(irq.readMpIp(ARM11A, 3) & irqBit); };
    auto high = [&]() { return bool(mem.read<uint16_t>(ARM11A, 0x10147020) & pin); };
    auto clear = [&]() { irq.writeMpIpClear(3, UINT32_MAX, irqBit); };
    auto drain = [&]() {
        uint32_t flags = 0;
        for (int i = 0; i < 4; ++i) flags |= uint32_t(i2cRead(core, 0x4A, 0x10 + i)) << (i * 8);
        return flags;
    };
    check(high() && mem.read<uint32_t>(ARM11A, 0x10147024) == 0, "MCU pin did not start idle with GPIO IRQs disabled");
    for (bool output : {false, true}) for (bool rising : {false, true}) for (bool enable : {false, true}) {
        mem.write<uint16_t>(ARM11A, 0x10147026, 0); drain(); clear();
        mem.write<uint16_t>(ARM11A, 0x10147020, pin);
        mem.write<uint16_t>(ARM11A, 0x10147022, output ? pin : 0);
        mem.write<uint16_t>(ARM11A, 0x10147024, rising ? pin : 0);
        mem.write<uint16_t>(ARM11A, 0x10147026, enable ? pin : 0);
        core.i2c.mcuInterrupt(BIT(25) | BIT(2));
        check(pending() == (enable && !output && !rising), "MCU assertion bypassed GPIO configuration");
        check(high() == output, "MCU active-low input or GPIO output readback incorrect");
        clear(); core.i2c.mcuInterrupt(BIT(26));
        check(!pending(), "Another event on an already-low MCU pin generated a second edge");
        check(i2cRead(core, 0x4A, 0x10) == BIT(2) && !pending(), "Partial MCU status read raised the pin early");
        check(i2cRead(core, 0x4A, 0x13) == 6, "MCU status acknowledgement lost coalesced events");
        check(high() && pending() == (enable && !output && rising), "MCU acknowledgement did not drive the configured rising edge");
        clear(); drain(); check(!pending(), "Reading cleared MCU status generated another edge");
    }
    mem.write<uint16_t>(ARM11A, 0x10147026, 0); drain(); clear();
    mem.write<uint16_t>(ARM11A, 0x10147022, 0); mem.write<uint16_t>(ARM11A, 0x10147024, 0);
    mem.write<uint16_t>(ARM11A, 0x10147026, pin);
    // MCU masking affects the external pin; GIC masks affect presentation only.
    for (int i = 0; i < 4; ++i) i2cWrite(core, 0x4A, 0x18 + i, 0xFF);
    core.i2c.mcuInterrupt(BIT(25)); check(high() && !pending(), "Masked MCU event pulled its GPIO pin low");
    i2cWrite(core, 0x4A, 0x1B, 0xFD);
    check(!high() && irq.readMpAck(ARM11A) == 113, "Unmasking a pending MCU event did not produce a falling edge");
    irq.writeMpEoi(ARM11A, UINT32_MAX, 113);
    check(irq.readMpAck(ARM11A) == 0x3FF && !high(), "Held MCU pin produced repeated GPIO edge requests");
    i2cWrite(core, 0x4A, 0x1B, 0xF9); core.i2c.mcuInterrupt(BIT(26));
    check(!pending(), "MCU coalescing failed after mask change");
    check(drain() == (BIT(25) | BIT(26)) && high(), "MCU pin did not return high after all enabled events were acknowledged");
    core.i2c.mcuInterrupt(BIT(25)); i2cWrite(core, 0x4A, 0x1B, 0xFF);
    check(high() && pending(), "Masking MCU events erased a latched GIC request");
    check(irq.readMpAck(ARM11A) == 113, "Masked-source GPIO request was lost");
    irq.writeMpEoi(ARM11A, UINT32_MAX, 113);
    i2cWrite(core, 0x4A, 0x1B, 0xFD);
    check(!high() && pending(), "Re-unmasking a retained MCU event did not produce a new edge");
    drain(); clear();
    // Enabling a GPIO IRQ while the pin is already low does not invent an edge.
    mem.write<uint16_t>(ARM11A, 0x10147026, 0); core.i2c.mcuInterrupt(BIT(25));
    mem.write<uint16_t>(ARM11A, 0x10147026, pin);
    check(!high() && !pending(), "GPIO enable invented a falling edge on an already-low pin");
    mem.write<uint16_t>(ARM11A, 0x10147020, pin);
    check(!high(), "Writing DATA_OUT overrode an input-only MCU signal");
    drain(); core.i2c.mcuInterrupt(BIT(25));
    check(pending(), "MCU did not generate a new edge after acknowledgement");
    drain(); clear();
    // The LCD completion event follows the same real I2C -> MCU -> GPIO path.
    i2cWrite(core, 0x4A, 0x22, 2);
    check(!high() && irq.readMpAck(ARM11A) == 113, "LCD completion failed to route through GPIO3.9");
    check(i2cRead(core, 0x4A, 0x13) == 2 && high(), "LCD completion acknowledgement did not release MCU pin");
    irq.writeMpEoi(ARM11A, UINT32_MAX, 113); check(!pending(), "LCD GPIO event survived acknowledgement/EOI");
    session.start(true);
    check(session.core->memory.read<uint16_t>(ARM11A, 0x10147020) & pin, "MCU pin remained low after reset");
    check(session.core->memory.read<uint32_t>(ARM11A, 0x10147024) == 0, "GPIO configuration survived reset");
    session.core->interrupts.writeMpTarget(113, 1);
    session.core->i2c.mcuInterrupt(BIT(25));
    check(!(session.core->interrupts.readMpIp(ARM11A, 3) & irqBit), "Reset retained MCU GPIO IRQ enable");
    session.start(true);
}

static void testLcd(Core& core) {
    auto& mem = core.memory;
    check(i2cRead(core, 0x4A, 0x0F) == 2, "Cold MCU reports powered LCDs");
    check(mem.read<uint32_t>(ARM11A, 0x10202014) == 0, "LCD reset was not asserted");
    check(lcdRead(core, 0x2C, 0xFE) == 0 && lcdRead(core, 0x2E, 0x60) == 1,
          "Cold LCD controller state is incorrect");
    initLcd(core);
    check(i2cRead(core, 0x4A, 0x0F) == 0xE2 && i2cRead(core, 0x4A, 0x22) == 0,
          "MCU did not complete LCD power requests");
    check(i2cRead(core, 0x4A, 0x13) == 0x2A && i2cRead(core, 0x4A, 0x13) == 0,
          "LCD completion events were incorrect or not cleared on read");
    for (int i = 0; i < 2; ++i) {
        uint8_t dev = 0x2C + i * 2;
        check(lcdRead(core, dev, 0x01) == 0x10 && lcdRead(core, dev, 0x62) == 1,
              "LCD controller never became ready");
        i2cWrite(core, dev, 0x40, 0xFE);
        i2cReadStart(core, dev, 0x40);
        check(i2cReadByte(core, false) == 0xFE && i2cReadByte(core, false) == 0xAA &&
              i2cReadByte(core, false) == 0xFF && i2cReadByte(core) == 1,
              "LCD address/data pairs did not auto-increment");
        core.pdc.writeInterruptType(i, UINT32_MAX, 1);
    }
    auto pixels = [&](uint32_t top, uint32_t bottom) {
        core.pdc.drawFrame();
        auto frame = core.pdc.latestFrame();
        check(frame[0] == top && frame[239 * 400 + 399] == top &&
              frame[240 * 400 + 40] == bottom && frame[479 * 400 + 359] == bottom,
              "LCD output did not follow power/blanking state");
    };
    mem.write<uint32_t>(ARM11A, 0x10202204, 0x010000FF); // red
    mem.write<uint32_t>(ARM11A, 0x10202A04, 0x01FF0000); // blue
    pixels(0xFF0000FF, 0xFFFF0000);
    // Subword accesses preserve the other byte lanes and do not reset a panel.
    mem.write<uint8_t>(ARM11A, 0x10202205, 0x12);
    check(mem.read<uint32_t>(ARM11A, 0x10202204) == 0x010012FF, "LCD byte write lost adjacent lanes");
    mem.write<uint8_t>(ARM11A, 0x10202205, 0);
    mem.write<uint8_t>(ARM11A, 0x10202015, 0);
    check(lcdRead(core, 0x2C, 1) == 0x10, "Unused reset byte reset the panel");
    i2cWrite(core, 0x4A, 0x22, 0x10);
    check(i2cRead(core, 0x4A, 0x0F) == 0xA2 && i2cRead(core, 0x4A, 0x13) == 0x10,
          "Top backlight power affected another rail or IRQ");
    pixels(0xFF000000, 0xFFFF0000);
    check(lcdRead(core, 0x2C, 0x62) == 1, "LCD readiness incorrectly depends on backlight power");
    i2cWrite(core, 0x4A, 0x22, 0x20);
    i2cRead(core, 0x4A, 0x13);
    mem.write<uint16_t>(ARM11A, 0x1020200E, 1);
    pixels(0xFF0000FF, 0xFF000000);
    mem.write<uint16_t>(ARM11A, 0x1020200E, 0);
    mem.write<uint32_t>(ARM11A, 0x10202244, 0);
    pixels(0xFF000000, 0xFFFF0000);
    mem.write<uint32_t>(ARM11A, 0x10202244, 0x1023E);
    mem.write<uint32_t>(ARM11A, 0x10202240, 0);
    pixels(0xFF000000, 0xFFFF0000);
    mem.write<uint32_t>(ARM11A, 0x10202240, 0x5F);
    i2cWrite(core, 0x2E, 1, 0x11);
    pixels(0xFF0000FF, 0xFF000000);
    i2cWrite(core, 0x2E, 1, 0x10);
    // Panel power-off shuts down all rails, with only the requested completion.
    i2cWrite(core, 0x4A, 0x22, 1);
    check(i2cRead(core, 0x4A, 0x0F) == 2 && i2cRead(core, 0x4A, 0x13) == 1,
          "Panel power-off emitted extra backlight events");
    pixels(0xFF000000, 0xFF000000);
    initLcd(core);
    mem.write<uint32_t>(ARM11A, 0x10202014, 0);
    check(lcdRead(core, 0x2C, 0xFE) == 0 && lcdRead(core, 0x2E, 1) == 0 &&
          i2cRead(core, 0x4A, 0x0F) == 0xE2, "LCD controller reset corrupted MCU rails");
    pixels(0xFF000000, 0xFF000000);
}
static void testSchedulerCallbackCancellation(ScriptSession& session) {
    for (bool debug : {false,true}) {
        session.start(true);
        auto& core = *session.core;
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        core.setDebugging(debug);
        std::vector<unsigned> order;
        std::function<void()> first, second, third;
        auto enqueue = [&](std::function<void()>& task, uint64_t delay) {
            Event event(&task, core.globalCycles + delay);
            core.events.insert(std::upper_bound(core.events.begin(), core.events.end(), event), event);
        };
        unsigned runs = 0;
        first = [&] {
            order.push_back(1);
            // Equivalent to Core::cancel for this test's stack-owned task.
            core.events.erase(std::remove_if(core.events.begin(), core.events.end(), [&](const Event& e) {
                return e.task == &first;
            }), core.events.end());
            if (++runs == 1) enqueue(first, 0);
        };
        second = [&] { order.push_back(2); };
        third = [&] { order.push_back(3); };
        enqueue(first, 1); enqueue(second, 1); enqueue(third, 1);
        for (unsigned frame = 0; frame < 4 && order.size() < 4; ++frame) core.runFrame();
        check(order == std::vector<unsigned>({1,2,3,1}),
              "Callback cancellation/requeue lost or repeated a neighboring scheduler event");
    }
    session.start(true);
}

static void testSdCardState(ScriptSession& session) {
    int originalSystem = session.systemType;
    bool originalCow = session.copyOnWrite, originalTrap = session.trapUnknownRegisters;
    session.copyOnWrite = true; session.trapUnknownRegisters = true;
    unsigned signalCases = 0, transferCases = 0;
    constexpr uint32_t irqMask = BIT(16) | BIT(18), frameCycles = 268111856 / 60;
    auto setup = [&]() {
        session.start(true);
        auto& core = *session.core;
        core.shouldYield = nullptr; // Direct runFrame calls must reach the emulated frame boundary.
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        for (auto& sd : core.sdMmcs) { sd.writeIrqMask(UINT32_MAX, UINT32_MAX); sd.writeIrqStatus(UINT32_MAX, 0); }
        core.interrupts.writeIrqIf(UINT32_MAX, irqMask);
    };
    // GBATEK's HCLK detect counter, including its non-power-of-two code 15.
    for (int model : {0,2}) for (unsigned count = 0; count < 16; ++count)
    for (bool locked : {false,true}) {
        session.systemType = model; setup();
        auto& core = *session.core; auto& mem = core.memory;
        check(core.sdMmcs[0].isCardInserted(), "Configured SD image did not start inserted");
        for (int i = 0; i < 2; ++i) {
            uint32_t base = 0x10006000 + i * 0x1000;
            check(mem.read<uint32_t>(ARM9, base + 0x1C) == 0xA0, "Initial SD switch levels changed");
            mem.write<uint16_t>(ARM9, base + 0x28, 0x40E0 | count);
        }
        core.sdMmcs[0].setCardState(false, locked);
        for (auto& sd : core.sdMmcs) {
            check(sd.readIrqStatus() == BIT(3), "Removal did not latch separately from SD switch levels");
            sd.writeIrqStatus(UINT32_MAX, 0);
        }
        core.sdMmcs[1].setCardState(true, locked); // Either controller controls the same physical slot.
        uint64_t delay = uint64_t(count == 15 ? 256 : 1024U << count) * 4;
        check(std::count_if(core.events.begin(), core.events.end(), [&](const Event& e) {
            return e.cycles == core.globalCycles + delay;
        }) == 2, "SD detect delay did not use HCLK and the configured counter");
        for (auto& sd : core.sdMmcs)
            check(sd.readIrqStatus() == (locked ? 0U : BIT(7)), "SD presence qualified before the detect counter");
        unsigned before = unsigned((delay - 1) / frameCycles);
        for (unsigned f = 0; f < before; ++f) core.runFrame();
        for (auto& sd : core.sdMmcs) check(!(sd.readIrqStatus() & BIT(5)), "SD detect counter expired early");
        core.runFrame();
        for (int i = 0; i < 2; ++i) {
            auto& sd = core.sdMmcs[i]; uint32_t base = 0x10006000 + i * 0x1000;
            check(sd.readIrqStatus() == (BIT(4) | BIT(5) | (locked ? 0 : BIT(7))), "SD qualified insertion/status mismatch");
            check(!(core.interrupts.readIrqIf() & irqMask), "Masked card insertion raised an ARM9 IRQ");
            // Status levels cannot be acknowledged, including through byte lanes.
            mem.write<uint8_t>(ARM9, base + 0x1C, 0);
            check(sd.readIrqStatus() == (BIT(5) | (locked ? 0 : BIT(7))), "W0C changed a physical SD input");
            mem.write<uint32_t>(ARM9, base + 0x1C, UINT32_MAX);
            check(!(sd.readIrqStatus() & 0x1D), "W0C write fabricated card/command events");
            sd.writePortSelect(UINT16_MAX, 1); // The external switches do not become NAND switches.
            check(sd.readIrqStatus() == (BIT(5) | (locked ? 0 : BIT(7))), "NAND selection changed SD switch inputs");
            check(mem.read<uint16_t>(ARM9, base + 0xF6) == 0 && mem.read<uint32_t>(ARM9, base + 0xF8) == 4,
                  "Fixed eMMC presence/write-protect inputs incorrect");
            mem.write<uint32_t>(ARM9, base + 0xF8, 0); mem.write<uint16_t>(ARM9, base + 0xF6, UINT16_MAX);
            check(mem.read<uint8_t>(ARM9, base + 0xF8) == 4, "eMMC detect level was writable");
            mem.write<uint32_t>(ARM9, base + 0xFC, UINT32_MAX);
            check(mem.read<uint32_t>(ARM9, base + 0xFC) == 0x00FF00FF, "Extended IRQ mask fixed bits incorrect");
            mem.write<uint8_t>(ARM9, base + 0xFC, 0);
            check(mem.read<uint32_t>(ARM9, base + 0xFC) == 0x00FF0024, "Extended IRQ mask byte lanes incorrect");
            sd.writeSoftReset(UINT16_MAX, 0);
            check(sd.readIrqStatus() == (BIT(5) | (locked ? 0 : BIT(7))), "Host reset changed physical SD inputs");
            sd.writeSoftReset(UINT16_MAX, 1); sd.writePortSelect(UINT16_MAX, 0);
        }
        core.sdMmcs[0].setCardState(true, !locked);
        for (auto& sd : core.sdMmcs)
            check(sd.readIrqStatus() == (BIT(5) | (!locked ? 0 : BIT(7))), "Lock-tab change generated an insertion or changed presence");
        ++signalCases;
    }
    // Reset holds off qualification. Removal and reconfiguration cancel old
    // callbacks; changing the detect setting restarts the pending counter.
    for (int held = 0; held < 2; ++held) {
        setup(); auto& core = *session.core;
        core.sdMmcs[0].setCardState(false, false);
        for (auto& sd : core.sdMmcs) { sd.writeIrqStatus(UINT32_MAX, 0); sd.writeOption(UINT16_MAX, 0x40EF); }
        core.sdMmcs[held].writeSoftReset(UINT16_MAX, 0);
        core.sdMmcs[0].setCardState(true, false); core.runFrame();
        check(!(core.sdMmcs[held].readIrqStatus() & 0x30) &&
              (core.sdMmcs[!held].readIrqStatus() & 0x30) == 0x30, "Reset did not isolate SD detect counters");
        core.sdMmcs[held].writeSoftReset(UINT16_MAX, 1);
        core.sdMmcs[held].writeOption(UINT16_MAX, 0x40EF); // Restart from the reset default delay.
        core.runFrame();
        check((core.sdMmcs[held].readIrqStatus() & 0x30) == 0x30, "SD qualification did not restart after reset");
        core.sdMmcs[0].setCardState(false, false);
        for (auto& sd : core.sdMmcs) { sd.writeIrqStatus(UINT32_MAX, 0); sd.writeOption(UINT16_MAX, 0x40EE); }
        core.sdMmcs[0].setCardState(true, false); core.sdMmcs[0].setCardState(false, false);
        for (unsigned f = 0; f < 17; ++f) core.runFrame();
        for (auto& sd : core.sdMmcs) check(sd.readIrqStatus() == 0, "Cancelled SD qualification published a late card edge");
        ++signalCases;
    }
    for (int controller = 0; controller < 2; ++controller) {
        setup(); auto& core = *session.core; auto& sd = core.sdMmcs[controller];
        uint32_t irq = BIT(16 + controller * 2);
        sd.writeCmdParam(UINT32_MAX, 0x1AA); sd.writeCmd(UINT16_MAX, 8);
        check(sd.readIrqStatus() & 1, "SD response did not latch");
        sd.writeIrqMask(UINT32_MAX, ~1U);
        check(core.interrupts.readIrqIf() & irq, "Unmasking a pending SD status did not raise an IRQ");
        core.interrupts.writeIrqIf(UINT32_MAX, irq);
        // A second event cannot raise another edge while the status line is high.
        sd.writeIrqMask(UINT32_MAX, ~(1U | BIT(3)));
        core.sdMmcs[0].setCardState(false, false);
        check((sd.readIrqStatus() & BIT(3)) && !(core.interrupts.readIrqIf() & irq), "SD status line retriggered while held high");
        sd.writeIrqStatus(UINT32_MAX, 0); sd.writeIrqMask(UINT32_MAX, ~BIT(22));
        sd.injectFault(SdMmc::Fault::Crc);
        uint32_t response = sd.readResponse(0);
        for (uint16_t cmd : {8U,17U,18U,24U,25U,55U,0x69U}) {
            sd.writeIrqStatus(UINT32_MAX, 0); sd.writeCmd(UINT16_MAX, cmd);
            check((sd.readIrqStatus() & (BIT(22) | 1)) == BIT(22) &&
                  sd.readErrDetail() == (BIT(13) | BIT(16)) && sd.readResponse(0) == response,
                  "Absent SD card published a response or a data transfer");
        }
        sd.writeIrqStatus(UINT32_MAX, 0); sd.writeCmd(UINT16_MAX, 0);
        check((sd.readIrqStatus() & (BIT(22) | 1)) == 1, "Absent-card no-response command did not complete");
        core.sdMmcs[0].setCardState(true, false); // Physical connection precedes qualified switch status.
        sd.writeIrqStatus(UINT32_MAX, 0); sd.writeCmd(UINT16_MAX, 8);
        check((sd.readIrqStatus() & (BIT(17) | 1)) == BIT(17), "Absence consumed the next-response fault injection");
        sd.writeIrqStatus(UINT32_MAX, 0); sd.writeCmd(UINT16_MAX, 8);
        check((sd.readIrqStatus() & 1) && sd.readResponse(0) == 0x1AA, "Reinserted SD card did not respond");
        ++signalCases;
    }
    auto bytes = [&](Core& core, bool nand, uint64_t offset, bool overlay) {
        const auto& path = nand ? core.bootConfig.nand : core.bootConfig.sd;
        FILE* file = fopen(path.c_str(), "rb"); check(file, "Could not inspect storage fixture");
        std::vector<uint8_t> data(1024);
        if (overlay) core.bootConfig.storage->read(path, file, offset, data.data(), data.size());
        else StorageOverlay::readBase(file, offset, data.data(), data.size());
        fclose(file); return data;
    };
    // Pending writes/reads must be cancelled on either host interface, with
    // old prefetched FIFO data retained and eMMC traffic left independent.
    for (int controller = 0; controller < 2; ++controller) for (bool wide : {false,true})
    for (bool nand : {false,true}) for (bool write : {false,true}) {
        setup(); auto& core = *session.core; auto& mem = core.memory; auto& sd = core.sdMmcs[controller];
        uint32_t base = 0x10006000 + controller * 0x1000, fifo = base + (wide ? 0x10C : 0x30);
        uint64_t offset = nand ? 0x1000 : 0x200;
        auto original = bytes(core, nand, offset, true), backing = bytes(core, nand, offset, false);
        sd.writeDataCtl(UINT16_MAX, wide ? 2 : 0);
        sd.writeData16Blklen(UINT16_MAX, 512); sd.writeData32Blklen(UINT16_MAX, 512);
        sd.writeData16Blkcnt(UINT16_MAX, 1); sd.writePortSelect(UINT16_MAX, nand ? 1 : 0);
        sd.writeCmdParam(UINT32_MAX, offset);
        uint32_t tag = 0xA5500000 | (transferCases + 1) * 0x101;
        if (write) for (unsigned n = 0; n < (wide ? 128U : 256U); ++n) {
            if (wide) mem.write<uint32_t>(ARM9, fifo, tag);
            else mem.write<uint16_t>(ARM9, fifo, tag);
        }
        sd.writeIrqStatus(UINT32_MAX, 0);
        sd.writeCmd(UINT16_MAX, write ? 24 : 17);
        // Selecting the opposite port after dispatch must not redirect the active transaction.
        sd.writePortSelect(UINT16_MAX, nand ? 0 : 1);
        core.sdMmcs[!controller].setCardState(false, true);
        core.runFrame();
        if (nand) {
            check(write ? bool(sd.readIrqStatus() & BIT(2)) : wide ? (sd.readData32Irq() & 0x300) == 0x300 : bool(sd.readIrqStatus() & BIT(24)),
                  "SD removal cancelled independent eMMC traffic");
            if (write) check(bytes(core, true, offset, true) != original, "eMMC write did not commit independently of SD removal");
        } else {
            check(!(sd.readIrqStatus() & (BIT(2) | BIT(24))), "Removed SD transaction completed after cancellation");
            check(bytes(core, false, offset, true) == original, "Queued removed-card write changed storage");
        }
        check(bytes(core, nand, offset, false) == backing, "Card-state test escaped copy-on-write storage");
        ++transferCases;
    }
    for (int controller = 0; controller < 2; ++controller) for (bool wide : {false,true})
    for (bool write : {false,true}) {
        setup(); auto& core = *session.core; auto& mem = core.memory; auto& sd = core.sdMmcs[controller];
        uint32_t base = 0x10006000 + controller * 0x1000, fifo = base + (wide ? 0x10C : 0x30);
        auto original = bytes(core, false, 0x200, true), backing = bytes(core, false, 0x200, false);
        sd.writeDataCtl(UINT16_MAX, wide ? 2 : 0);
        sd.writeData16Blklen(UINT16_MAX, 512); sd.writeData32Blklen(UINT16_MAX, 512);
        sd.writeData16Blkcnt(UINT16_MAX, 2); sd.writeCmdParam(UINT32_MAX, 0x200);
        uint32_t tag = 0x87650000 | (transferCases + 1) * 0x101;
        auto fill = [&] { for (unsigned n = 0; n < (wide ? 128U : 256U); ++n) {
            if (wide) mem.write<uint32_t>(ARM9, fifo, tag);
            else mem.write<uint16_t>(ARM9, fifo, tag);
        } };
        if (write) fill();
        sd.writeCmd(UINT16_MAX, write ? 25 : 18);
        // Execute exactly the first block, without advancing to a second callback.
        core.cancel(Task((write ? SDMMC0_WRITE_BLOCK : SDMMC0_READ_BLOCK) + controller));
        if (write) sd.writeBlock(); else sd.readBlock();
        if (write) fill(); // Second block is queued but not committed.
        auto committed = bytes(core, false, 0x200, true);
        core.sdMmcs[0].setCardState(false, false);
        core.runFrame();
        check(bytes(core, false, 0x200, true) == committed, "Removal committed a later multi-block write");
        check(std::equal(committed.begin() + 512, committed.end(), original.begin() + 512), "Second block changed before commit");
        if (write) check(!std::equal(committed.begin(), committed.begin() + 512, original.begin()), "Prior completed block was rolled back on removal");
        else {
            for (unsigned n = 0; n < (wide ? 128U : 256U); ++n) {
                uint32_t expected = 0; unsigned width = wide ? 4 : 2;
                for (unsigned b = 0; b < width; ++b) expected |= uint32_t(original[n * width + b]) << (8 * b);
                uint32_t value = wide ? mem.read<uint32_t>(ARM9, fifo) : mem.read<uint16_t>(ARM9, fifo);
                check(value == expected, "Removal corrupted already-prefetched host FIFO data");
            }
            check(!(sd.readIrqStatus() & BIT(2)), "Draining an aborted read produced DATAEND");
        }
        check(bytes(core, false, 0x200, false) == backing, "Removal regression modified backing storage");
        ++transferCases;
    }
    // Withdrawal also gates an NDMA batch that was queued before removal.
    for (int controller = 0; controller < 2; ++controller) for (bool write : {false,true}) {
        setup(); auto& core = *session.core; auto& mem = core.memory;
        auto& sd = core.sdMmcs[controller]; auto& dma = core.ndma;
        uint32_t fifo = 0x1000610C + controller * 0x1000, ram = 0x20062000;
        sd.writeDataCtl(UINT16_MAX, 2); sd.writeData32Blklen(UINT16_MAX, 512);
        sd.writeData16Blkcnt(UINT16_MAX, 1); sd.writeCmdParam(UINT32_MAX, 0x200);
        sd.writeCmd(UINT16_MAX, write ? 24 : 17);
        if (!write) { core.cancel(Task(SDMMC0_READ_BLOCK + controller)); sd.readBlock(); }
        mem.write<uint32_t>(ARM9, ram, 0xCCCCCCCC);
        dma.writeSad(0, UINT32_MAX, write ? ram : fifo);
        dma.writeDad(0, UINT32_MAX, write ? fifo : ram);
        dma.writeTcnt(0, UINT32_MAX, 1); dma.writeWcnt(0, UINT32_MAX, 1);
        size_t events = core.events.size();
        dma.writeCnt(0, UINT32_MAX, BIT(31) | BIT(30) | ((6 + controller) << 24));
        dma.setDrq(6 + controller); // Startup event for the now-enabled channel.
        check(core.events.size() == events + 1, "SD FIFO request did not queue NDMA before removal");
        core.sdMmcs[0].setCardState(false, false); core.runFrame();
        check((dma.readCnt(0) & BIT(31)) && !(core.interrupts.readIrqIf() & 1) &&
              mem.read<uint32_t>(ARM9, ram) == 0xCCCCCCCC,
              "Removed SD card left a queued DMA request active");
        dma.writeCnt(0, BIT(31), 0);
        ++transferCases;
    }
    printf("SD-CARD-STATE-PASS signals %u transfers %u\n", signalCases, transferCases);
    session.copyOnWrite = originalCow; session.trapUnknownRegisters = originalTrap; session.systemType = originalSystem;
    session.start(true);
}

static void testSdRegisterReadEnd(ScriptSession& session) {
    // Card register data ends on the bus even if the host never reads it, as
    // GodMode9 does with CMD6. Draining the FIFO must not signal it again.
    struct Read { uint16_t command; bool app; unsigned words; };
    for (int controller = 0; controller < 2; ++controller)
    for (const Read& read : {Read{6, false, 16}, Read{0x40 | 13, true, 16}, Read{0x40 | 51, true, 2}})
    for (bool drain : {false, true}) {
        session.start(true);
        auto& core = *session.core;
        auto& sd = core.sdMmcs[controller];
        for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
        auto send = [&](uint16_t command, uint32_t argument) {
            sd.writeCmdParam(UINT32_MAX, argument); sd.writeCmd(UINT16_MAX, command);
        };
        sd.writeDataCtl(UINT16_MAX, 2);
        sd.writeData32Blklen(UINT16_MAX, read.words * 4);
        send(7, 0x10000); // Transfer state
        if (read.app) send(55, 0x10000);
        sd.writeIrqStatus(UINT32_MAX, 0);
        send(read.command, 0x80FFFFF1);
        check((sd.readData32Irq() & BIT(8)) && !(sd.readIrqStatus() & BIT(2)),
              "SD register read did not fill the FIFO before ending");
        if (drain) {
            for (unsigned i = 0; i < read.words; ++i) sd.readData32Fifo();
            check(sd.readIrqStatus() & BIT(2), "Draining an SD register read did not end it");
            sd.writeIrqStatus(UINT32_MAX, 0);
        }
        core.runFrame();
        check(bool(sd.readIrqStatus() & BIT(2)) != drain,
              drain ? "Drained SD register read ended twice" : "Unread SD register data never ended");
        if (drain) continue;
        sd.writeIrqStatus(UINT32_MAX, 0);
        for (unsigned i = 0; i < read.words; ++i) sd.readData32Fifo();
        check(!(sd.readIrqStatus() & BIT(2)), "Late SD register drain ended the read twice");
    }
}
static void testDspAddressStepping(ScriptSession& session) {
    // Address registers are stepped inline for the common modes, which has to
    // agree with the full logic for every step and modulo configuration.
    const int backend = Settings::dspBackend;
    Settings::dspBackend = 0;
    session.start(true);
    check(static_cast<DspLle*>(session.core->dsp)->teak.debugCheckStepReg(),
          "Inlined DSP address register stepping differs from the full version");
    Settings::dspBackend = backend;
    session.start(true);
}
static void testDspResetHold(ScriptSession& session) {
    // PCFG.0 holds the DSP in reset while its code is loaded; it starts from zero
    // when released. Running early executes whatever was there before.
    const int backend = Settings::dspBackend;
    Settings::dspBackend = 0;
    session.start(true);
    auto& core = *session.core;
    core.shouldYield = nullptr;
    for (int i = 0; i < MAX_CPUS; ++i) core.arms[i].halt(0xFF);
    for (unsigned i = 0; i < 16; ++i)
        core.memory.write<uint8_t>(ARM11A, 0x10140000 + i, 0x81 | ((i & 7) << 2));
    auto pcfg = [&](uint16_t value) { core.memory.write<uint16_t>(ARM11A, 0x10203008, value); };
    for (int pass = 0; pass < 2; ++pass) { // The second pass resets a running DSP.
        pcfg(1);
        for (uint32_t i = 0; i < 0x20000; i += 4) core.memory.write<uint32_t>(ARM11A, 0x1FF00000 + i, 0); // NOP
        core.runFrame(); core.runFrame();
        auto& teak = static_cast<DspLle*>(core.dsp)->teak;
        check(teak.cycles == uint64_t(-1) && teak.regPc == 0, "DSP executed while held in reset");
        teak.interrupt(0);
        check(teak.cycles == uint64_t(-1) && teak.regPc == 0, "Interrupt started a DSP held in reset");
        pcfg(0);
        core.runFrame(); core.runFrame();
        check(teak.cycles != uint64_t(-1) && teak.regPc != 0, "DSP did not start when released from reset");
    }
    Settings::dspBackend = backend;
    session.start(true);
}
static void testColdSdRead(ScriptSession& session) {
    // open_agb_firm reads through controller 1 without issuing CMD16 first.
    // Exercise both controllers on fresh cores, including FIFO/IRQ completion.
    for (int controller = 0; controller < 2; ++controller) {
        session.start(true);
        auto& mem = session.core->memory;
        uint32_t base = 0x10006000 + controller * 0x1000;
        uint32_t irq = BIT(16 + controller * 2);
        mem.write<uint32_t>(ARM9, 0x10001000, irq);
        mem.write<uint16_t>(ARM9, base + 0xD8, 2); // 32-bit FIFO mode
        mem.write<uint16_t>(ARM9, base + 0x104, 512);
        mem.write<uint16_t>(ARM9, base + 0x100, BIT(1) | BIT(11));
        mem.write<uint32_t>(ARM9, base + 0x20, UINT32_MAX); // FIFO IRQ only
        mem.write<uint32_t>(ARM9, base + 4, 0);
        mem.write<uint16_t>(ARM9, base, 0x1C11); // CMD17, no preceding CMD16
        session.advance();
        check((mem.read<uint16_t>(ARM9, base + 0x100) & 0x300) == 0x300,
              "Cold SD read did not fill a 512-byte FIFO");
        check(mem.read<uint32_t>(ARM9, 0x10001004) & irq, "Cold SD read did not signal FIFO IRQ");
        for (int word = 0; word < 128; ++word) {
            check(!(mem.read<uint32_t>(ARM9, base + 0x1C) & BIT(2)), "SD read completed early");
            check(mem.read<uint32_t>(ARM9, base + 0x10C) == (word ? 0U : 0x1111U),
                  "Cold SD read returned incorrect data");
        }
        check(mem.read<uint32_t>(ARM9, base + 0x1C) & BIT(2), "Cold SD read never completed");
        check(!(mem.read<uint16_t>(ARM9, base + 0x100) & 0x300), "SD FIFO did not drain");
    }
}
static void testCpuInterfaceAliases(Core& core) {
    auto& mem = core.memory;
    for (int i = 0; i < 4; ++i) {
        CpuId target = CpuId(i), caller = CpuId((i + 1) % 4);
        uint32_t alias = 0x17E00200 + i * 0x100;
        check(mem.read<uint32_t>(target, 0x17E00100) == 0, "CPU interface should reset disabled");
        mem.write<uint8_t>(caller, alias, 1);
        check(mem.read<uint32_t>(target, 0x17E00100) == 1, "Aliased enable missed the target core");
        mem.write<uint16_t>(caller, alias + 4, 0xA0 + i * 0x10);
        check(mem.read<uint32_t>(target, 0x17E00104) == 0xA0 + i * 0x10,
              "Aliased priority mask missed the target core");
        mem.write<uint32_t>(target, 0x17E00104, 0xF0);
        check(mem.read<uint8_t>(caller, alias + 4) == 0xF0, "Alias did not read the target core's bank");
        check(mem.read<uint8_t>(caller, alias + 5) == 0, "Alias subword offset changed");
    }
    // Reproduce the GodMode9 LCD wait: initialization uses the fixed core-0
    // interface, then the MCU raises IRQ 0x71. No inherited boot-ROM state.
    core.interrupts.writeMpIge(UINT32_MAX, 1);
    core.interrupts.writeMpTarget(0x71, BIT(ARM11A));
    core.interrupts.writeMpIeSet(3, UINT32_MAX, BIT(0x11));
    mem.write<uint16_t>(ARM11A, 0x10147026, BIT(9)); // GodMode9 mcuReset: GPIO3.9 falling-edge IRQ.
    core.i2c.mcuInterrupt(BIT(25));
    check(mem.read<uint32_t>(ARM11B, 0x17E00218) == 0x71, "MCU IRQ missing through core-0 alias");
    check(mem.read<uint32_t>(ARM11B, 0x17E00118) == 0x3FF, "MCU IRQ leaked to the caller's bank");
    check(mem.read<uint32_t>(ARM11B, 0x17E0020C) == 0x71, "Aliased IRQ acknowledgement failed");
    check(core.interrupts.readMpIa(ARM11A, 3) == BIT(0x11) &&
          core.interrupts.readMpIa(ARM11B, 3) == BIT(0x11) &&
          core.interrupts.readMpRunning(ARM11A) == 0 && core.interrupts.readMpRunning(ARM11B) == 0xF0,
          "Aliased acknowledgement used wrong core or shared active readback");
    check(mem.read<uint32_t>(ARM11A, 0x17E00118) == 0x3FF, "Acknowledgement did not clear pending IRQ");
    mem.write<uint32_t>(ARM11B, 0x17E00210, 0x71);
    check(core.interrupts.readMpIa(ARM11A, 3) == 0, "Aliased EOI did not clear active IRQ");
}
// Hardware tests are independent, so test_scripting.py runs each in its own process.
static const struct {
    const char* name;
    void (*run)(ScriptSession& session);
} hardwareTests[] = {
    {"testPackedArithmetic", testPackedArithmetic},
    {"testMediaMultiply", testMediaMultiply},
    {"testControlAndVfpTransfers", testControlAndVfpTransfers},
    {"testAlignmentFaults", testAlignmentFaults},
    {"testMemoryTypeAlignment", testMemoryTypeAlignment},
    {"testExclusiveAlignment", testExclusiveAlignment},
    {"testRangeReadPermissions", testRangeReadPermissions},
    {"testExclusiveMonitors", testExclusiveMonitors},
    {"testExclusiveCoherency", testExclusiveCoherency},
    {"testPxiHardwareFifo", testPxiHardwareFifo},
    {"testWaitWithPendingInterrupt", testWaitWithPendingInterrupt},
    {"testPendingPriorityMask", testPendingPriorityMask},
    {"testInterruptLines", testInterruptLines},
    {"testPendingActiveReadback", testPendingActiveReadback},
    {"testSharedInterruptReadback", testSharedInterruptReadback},
    {"testInterruptSoftwareModels", testInterruptSoftwareModels},
    {"testHardwareEoiSources", testHardwareEoiSources},
    {"testInterruptPreemption", testInterruptPreemption},
    {"testCancelledInterruptDelivery", testCancelledInterruptDelivery},
    {"testInterruptDeliveryGates", testInterruptDeliveryGates},
    {"testInterruptWaitWake", testInterruptWaitWake},
    {"testReturnEvents", testReturnEvents},
    {"testBlockAbortRestart", testBlockAbortRestart},
    {"testBlockAlignment", testBlockAlignment},
    {"testReturnStateAlignment", testReturnStateAlignment},
    {"testReturnStateBanks", testReturnStateBanks},
    {"testDoubleRegisterBanks", testDoubleRegisterBanks},
    {"testExclusiveRegisterBanks", testExclusiveRegisterBanks},
    {"testBankedPairAborts", testBankedPairAborts},
    {"testVfpAbortRestart", testVfpAbortRestart},
    {"testVfpAlignment", testVfpAlignment},
    {"testSwapAlignment", testSwapAlignment},
    {"testDataEndianness", testDataEndianness},
    {"testVfpComparisonFlags", testVfpComparisonFlags},
    {"testVfpExceptionContext", testVfpExceptionContext},
    {"testVfpComparisonExceptions", testVfpComparisonExceptions},
    {"testVfpIntegerToFloat", testVfpIntegerToFloat},
    {"testVfpPreciseIxe", testVfpPreciseIxe},
    {"testVfpSingleTransferDecode", testVfpSingleTransferDecode},
    {"testVfpPairTransferDecode", testVfpPairTransferDecode},
    {"testFpscrWritableFields", testFpscrWritableFields},
    {"testVfpFloatToInteger", testVfpFloatToInteger},
    {"testVfpNarrow", testVfpNarrow},
    {"testVfpWiden", testVfpWiden},
    {"testVfpVectorControls", testVfpVectorControls},
    {"testVfpBitwiseSign", testVfpBitwiseSign},
    {"testVfpAddSubtract", testVfpAddSubtract},
    {"testVfpHardwareArithmetic", testVfpHardwareArithmetic},
    {"testVfpAccumulate", testVfpAccumulate},
    {"testVfpAccumulateVectors", testVfpAccumulateVectors},
    {"testVfpSqrt", testVfpSqrt},
    {"testVfpSqrtVectors", testVfpSqrtVectors},
    {"testVfpDivide", testVfpDivide},
    {"testVfpMultiply", testVfpMultiply},
    {"testVfpArithmeticVectors", testVfpArithmeticVectors},
    {"testVfpDoubleMixedOperands", testVfpDoubleMixedOperands},
    {"testVfpHardwareConversions", testVfpHardwareConversions},
    {"testCpacr", testCpacr},
    {"testParTlbConsistency", testParTlbConsistency},
    {"testLockdownMappingFormats", testLockdownMappingFormats},
    {"testTlbLockdown", testTlbLockdown},
    {"testCp15HardwareWriteMasks", testCp15HardwareWriteMasks},
    {"testTexRemap", testTexRemap},
    {"testParAttributes", testParAttributes},
    {"testSwapPermissionFaults", testSwapPermissionFaults},
    {"testExclusiveLoadFaults", testExclusiveLoadFaults},
    {"testExclusiveWriteFaults", testExclusiveWriteFaults},
    {"testDataCacheLockdown", testDataCacheLockdown},
    {"testAuxiliaryControl", testAuxiliaryControl},
    {"testCp15UserAccess", testCp15UserAccess},
    {"testCp15ReservedOpcodes", testCp15ReservedOpcodes},
    {"testCp15MrcFlags", testCp15MrcFlags},
    {"testTranslationFaults", testTranslationFaults},
    {"testOperandRotations", testOperandRotations},
    {"testThumbBranchOffsets", testThumbBranchOffsets},
    {"testStackGuardAbort", testStackGuardAbort},
    {"testMmuPermissions", testMmuPermissions},
    {"testMmuAsids", testMmuAsids},
    {"testMmuMvaInvalidation", testMmuMvaInvalidation},
    {"testFcse", testFcse},
    {"testFastAccessInvalidation", testFastAccessInvalidation},
    {"testTtbrPreservesTlb", testTtbrPreservesTlb},
    {"testMpu9", testMpu9},
    {"testModelOverrides", testModelOverrides},
    {"testCp15Defaults", testCp15Defaults},
    {"testUdf", testUdf},
    {"testExtraTransferEncodings", testExtraTransferEncodings},
    {"testThumbBlxSuffixEncodings", testThumbBlxSuffixEncodings},
    {"testArm9Coprocessors", testArm9Coprocessors},
    {"testPrimaryUndefined", testPrimaryUndefined},
    {"testHintDecodes", testHintDecodes},
    {"testThumbHintWake", testThumbHintWake},
    {"testDecoderFieldAliases", testDecoderFieldAliases},
    {"testUnhandledTraps", testUnhandledTraps},
    {"testCp14ReadDecode", testCp14ReadDecode},
    {"testCp14OtherDecode", testCp14OtherDecode},
    {"testCp14HardwareCaptures", testCp14HardwareCaptures},
    {"testCp14PermissionsAndLines", testCp14PermissionsAndLines},
    {"testCoprocessorUndefinedPolicies", testCoprocessorUndefinedPolicies},
    {"testVfpUndefinedDecodes", testVfpUndefinedDecodes},
    {"testLcd", [](ScriptSession& session) { session.start(); testLcd(*session.core); }},
    {"testCpuInterfaceAliases", [](ScriptSession& session) { session.start(true); testCpuInterfaceAliases(*session.core); }},
    {"testSdCardState", testSdCardState},
    {"testColdSdRead", testColdSdRead},
    {"testSdRegisterReadEnd", testSdRegisterReadEnd},
    {"testDspResetHold", testDspResetHold},
    {"testDspAddressStepping", testDspAddressStepping},
    {"testSchedulerCallbackCancellation", testSchedulerCallbackCancellation},
    {"testGpioRegisters", testGpioRegisters},
    {"testMcuGpio", testMcuGpio},
    {"testTouchCodec", testTouchCodec},
    {"testPowerButton", testPowerButton},
    {"testMcuPower", testMcuPower},
    {"testGuestReboot", testGuestReboot},
    {"testGpuIrqSummary", testGpuIrqSummary},
    {"testGpuInterruptLines", testGpuInterruptLines},
    {"testPdcPeriodicIrq", testPdcPeriodicIrq},
    {"testPdcRegisters", testPdcRegisters},
    {"testFirmFailureRegressions", testFirmFailureRegressions},
    {"testArm11CycleCounter", testArm11CycleCounter},
    {"testClockSwitching", testClockSwitching},
    {"testArm11DataCache", testArm11DataCache},
    {"testDataCacheBootOnly", testDataCacheBootOnly},
    {"testCacheDiagnostics", testCacheDiagnostics},
    {"testSharedCacheDiagnostics", testSharedCacheDiagnostics},
    {"testGpuCacheDiagnostics", testGpuCacheDiagnostics},
    {"testGpuTransferFormats", testGpuTransferFormats},
    {"testGpuTransferSnapshot", testGpuTransferSnapshot},
    {"testGpuShutdown", testGpuShutdown},
    {"testDspCacheDiagnostics", testDspCacheDiagnostics},
    {"testDspFifoUnderflow", testDspFifoUnderflow},
    {"testY2rFormats", testY2rFormats},
    {"testY2rDma", testY2rDma},
    {"testDmaCallbacks", testDmaCallbacks},
    {"testNdmaControl", testNdmaControl},
    {"testNdmaRequests", testNdmaRequests},
    {"testNdmaTimers", testNdmaTimers},
    {"testCdmaPeripheralHandshake", testCdmaPeripheralHandshake},
    {"testCdmaControl", testCdmaControl},
    {"testCdmaConfiguration", testCdmaConfiguration},
    {"testCdmaRequestRouting", testCdmaRequestRouting},
    {"testY2rDmaRouting", testY2rDmaRouting},
    {"testCdmaInterruptLines", testCdmaInterruptLines},
    {"testCdmaGuestIrq", testCdmaGuestIrq},
    {"testLegacyCapture", testLegacyCapture},
    {"testArm9ExtensionUndefined", testArm9ExtensionUndefined},
    {"testFaultRegisterHandler", testFaultRegisterHandler},
    {"testExternalAbortTiming", testExternalAbortTiming},
    {"testPhysicalDecode", testPhysicalDecode},
    {"testPhysicalBusFaults", testPhysicalBusFaults},
    {"testSlintWidthAccumulation", testSlintWidthAccumulation},
};

int main(int argc, char** argv) {
    try {
        check(argc == 2 || argc == 3, "Expected temporary fixture directory and optional test name");
        if (!strcmp(argv[1], "--list")) {
            for (const auto& test : hardwareTests) puts(test.name);
            return 0;
        }
        std::string dir = argv[1];
        auto digest = [](const std::string& input) {
            auto hash = Sha::digest256(reinterpret_cast<const uint8_t*>(input.data()), input.size());
            std::string result;
            for (uint8_t byte : hash) {
                result += "0123456789abcdef"[byte >> 4];
                result += "0123456789abcdef"[byte & 15];
            }
            return result;
        };
        check(digest("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
              "Empty SHA-256 failed");
        check(digest("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
              "Short SHA-256 failed");
        check(digest("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
                  "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
              "Two-block SHA-256 padding failed");
        Settings::load(dir, false);
        ScriptSession session(true);
        session.requestCancel();
        session.clearCancel(); // Safe before the lazy Lua runtime exists.
        check(!session.cancelled, "Fresh session did not clear cancellation");
        std::string errors;
        session.output = [&](const std::string& text) { errors += text + "\n"; };
        session.setPath("sd", dir + "/override.img");
        session.setPath("nand", dir + "/nand.bin");
        session.setPath("boot9", dir + "/boot9.bin");
        session.setPath("boot11", dir + "/boot11.bin");
        const std::string only = argc > 2 ? argv[2] : "";
        bool found = only.empty() || only == "host";
        for (const auto& test : hardwareTests) {
            if (!only.empty() && only != test.name) continue;
            found = true;
            test.run(session);
        }
        check(found, "Unknown test name");
        if (!only.empty() && only != "host") return 0;

        // The remaining host and scripting checks share one session.
        session.start(true);
        auto readSdMarker = [&]() {
            SdMmc& sd = session.core->sdMmcs[0];
            sd.writeData16Blklen(0xFFFF, 512);
            sd.writeCmdParam(UINT32_MAX, 512);
            sd.writeCmd(0xFFFF, 16);
            sd.writeCmdParam(UINT32_MAX, 0);
            sd.writeCmd(0xFFFF, 17);
            session.advance();
            return sd.readData16Fifo();
        };
        check(readSdMarker() == 0x1111, "Controller did not read the overridden SD image");
        session.setPath("sd", dir + "/moved.img");
        session.start(true);
        check(readSdMarker() == 0x2222, "Reset did not mount the replacement SD image");
        session.clearPath("sd");
        session.start(true);
        check(readSdMarker() == 0x3333, "Clearing override did not mount the saved SD image");
        session.setPath("sd", dir + "/override.img");
        session.start(true);
        // Saving unrelated settings serializes only the user's saved paths.
        Settings::fpsLimiter = 0;
        check(Settings::save(), "Could not save test settings");
        auto saved = contents(dir + "/3beans.ini");
        check(saved.find("sdPath=saved.img\n") != std::string::npos, "SD override leaked into settings");
        check(saved.find("override.img") == std::string::npos && saved.find("boot9Path=missing9") != std::string::npos,
              "Boot override leaked into settings");
        check(session.runString("survivor = 42; calls = 0; callbacks:add('frame', function() calls = calls + 1 end)"),
              "Could not register callback");
        session.start(true);
        check(session.runString("assert(survivor == 42); emu:runFrame(); assert(calls == 1)"), "Reset lost Lua state");
        session.resetScripts();
        check(session.runString("assert(survivor == nil); emu:runFrame(); assert(calls == nil)"),
              "Scripting reset retained callbacks");
        check(session.paths("effective").at("sd") == ScriptSession::absolutePath(dir + "/override.img"),
              "Scripting reset lost path override");
        // Held physical controls survive script ownership changes.
        session.core->input.pressKey(0);
        session.core->input.pressHome();
        session.core->input.pressScreen(12, 34);
        session.core->input.setLStick(100, -100);
        check(session.runString(
                  "emu:addKey(C.KEY.A); emu:clearKey(C.KEY.A); assert(emu:getKey(C.KEY.A)); emu:addKey(C.KEY.B)"),
              "Input ownership failed");
        session.resetScripts();
        check(session.runString("assert(emu:getKeys() == 1)"), "Reset released host key or retained script key");
        session.core->input.releaseKey(0);
        // Virtual access honors the ARM11 MMU, whereas physical access does not.
        Core& core = *session.core;
        core.memory.write<uint32_t>(ARM11A, 0x20004000 + (0x400 * 4), 0x20000002);
        core.cp15.writeReg(ARM11A, 3, 0, 0, 0xFFFFFFFF);
        core.cp15.writeReg(ARM11A, 2, 0, 0, 0x20004000);
        core.cp15.writeReg(ARM11A, 1, 0, 0, 1);
        check(session.runString(
                  "emu:write32(0x40008000, 0x87654321); assert(emu.physical:read32(0x20008000) == 0x87654321)"),
              "MMU mapping failed");
        core.cp15.writeReg(ARM11A, 1, 0, 0, 0);
        core.arms[ARM11A].debugRefreshPipeline();
        // ARM9 DTCM is independently addressable from its physical backing bus.
        core.cp15.writeReg(ARM9, 9, 1, 0, 0x0800000A);
        core.cp15.writeReg(ARM9, 1, 0, 0, BIT(16));
        check(session.runString("local n = emu:getCPU('ARM9'); n.physical:write32(0x08000000, 11); "
                                "n:write32(0x08000000, 22); assert(n:read32(0x08000000) == 22 and "
                                "n.physical:read32(0x08000000) == 11); assert(emu.memory.dtcm:read32(0) == 22)"),
              "TCM mapping failed");
        session.start(true);
        check(session.runString("emu:getCPU('ARM11A'):setWatchpoint(function() error('not CPU data') end, 0x20000000, "
                                "C.WATCHPOINT_TYPE.RW)"),
              "Watchpoint registration failed");
        session.core->memory.write<uint32_t>(ARM11A, 0x20000000, 4);
        check(session.core->memory.read<uint32_t>(ARM11A, 0x20000000) == 4, "Physical/DMA-style access failed");
        check(session.runString("emu:runFrame()"), "Non-CPU memory access triggered watchpoint");
        session.resetScripts();
        // A failed callback is disabled and cannot repeatedly fail future frames.
        check(!session.runString(
                  "count = 0; callbacks:add('frame', function() count = count + 1; error('once') end); emu:runFrame()"),
              "Callback failure did not fail headless run");
        check(session.runString("emu:runFrame(); assert(count == 1)"), "Failed callback was not disabled");
        session.resetScripts();
        check(!session.runString(
                  "local id; id = callbacks:add('frame', function() callbacks:remove(id); callbacks:add('frame', "
                  "function() replacement = true end); error('removed callback') end); emu:runFrame()"),
              "Self-removing callback error was lost");
        check(session.runString("emu:runFrame(); assert(replacement)"), "Failed callback disabled its replacement");
        session.resetScripts();
        session.clearCancel(); // Also safe after the runtime has been reset.
        session.headless = false;
        for (const char* code : {"while true do pcall(function() while true do end end) end",
                                 "cancelledCo=coroutine.create(function() while true do end end); "
                                 "coroutine.resume(cancelledCo); continuedAfterCancel=true"}) {
            check(
                session.runString(
                    "local id; id=callbacks:add('frame', function() "
                    "local _,_,count=debug.gethook(); assert(count==10000); "
                    "if cancelledCo then local _,_,n=debug.gethook(cancelledCo); assert(n==10000) end; "
                    "assert(continuedAfterCancel==nil); "
                    "local child=coroutine.create(function() local _,_,n=debug.gethook(); assert(n==10000) end); "
                    "assert(coroutine.resume(child)); callbacks:remove(id); console:log('Resume hooks restored') end)"),
                "Could not register cancellation recovery callback");
            std::thread cancel([&] {
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
                session.requestCancel();
            });
            bool success = session.runString(code);
            cancel.join();
            check(!success, "Cancellation did not interrupt Lua and its caller");
            check(session.failureCode() == 5, "Cancellation did not retain its failure code");
            auto generation = session.cancelGeneration.load();
            errors.clear();
            // Match desktop Resume, with no intervening runString/runFile to restore hooks.
            session.clearCancel();
            session.start(false);
            session.resume();
            check(session.advance() == "frame", "Surviving callback failed after desktop Resume");
            check(errors == "Resume hooks restored\n", "Desktop Resume did not restore Lua hooks");
            check(session.cancelGeneration == generation, "Recovery reset the cancellation generation");
            session.pause();
            check(session.runString("assert(1 + 1 == 2)"), "Runtime did not recover after cancellation");
            check(session.failureCode() == 0, "Successful run retained stale failure code");
        }
        session.headless = true;
        // A halted selected processor returns a bounded timeout instead of hanging.
        session.core->arms[ARM9].halt(BIT(0));
        check(session.advance(ARM9, 5) == "timeout", "Halted CPU step did not time out");
        session.stop();
        for (int i = 0; i < 30; ++i) {
            session.start(true);
            check(session.core->events.size() >= 3, "Reset corrupted scheduler initialization");
            session.advance();
        }
        session.stop();
        // Desktop consumers remain live while Lua holds the execution mutex.
        session.headless = false;
        Settings::gpuRenderer = 1;
        Settings::threadedGpu = 0;
        Settings::fpsLimiter = 0;
        session.context = nullptr; // Exercise the software desktop fallback too.
        session.start();
        check(session.core->bootConfig.audioPacing, "Desktop audio pacing was disabled");
        std::atomic<bool> consume{true};
        std::atomic<unsigned> reads{0}, framesRead{0};
        std::thread consumer([&] {
            while (consume.load()) {
                {
                    std::lock_guard<std::mutex> lock(session.consumerMutex);
                    if (session.core) {
                        session.core->csnd.getSamples(48000, 800);
                        uint32_t* frame = session.core->pdc.getFrame();
                        if (frame) {
                            ++framesRead;
                            delete[] frame;
                        }
                        ++reads;
                    }
                }
                // A 1 ms sleep can take a full Windows timer tick. This probe
                // checks lock independence, so yield without throttling reads.
                std::this_thread::yield();
            }
        });
        bool responsive =
            session.runString("local id; id = callbacks:add('frame', function() local t=os.clock(); while os.clock()-t "
                              "< 0.15 do end; callbacks:remove(id) end); emu:runFrame()");
        unsigned bootReads = 0, bootReadStart = 0;
        auto previousOutput = session.output;
        session.output = [&](const std::string& message) {
            if (message == "boot begin")
                bootReadStart = reads.load();
            else if (message == "boot end")
                bootReads += reads.load() - bootReadStart;
            else
                previousOutput(message);
        };
        responsive &=
            session.runString("local function boot() console:log('boot begin'); local t=os.clock(); "
                              "while os.clock()-t < 0.15 do end; console:log('boot end') end; "
                              "local a=callbacks:add('start',boot); local b=callbacks:add('reset',boot); "
                              "emu:reset(); emu:stop(); emu:start(); callbacks:remove(a); callbacks:remove(b)");
        session.output = previousOutput;
        for (int i = 0; i < 3; ++i) {
            session.start(true);
            session.advance();
        }
        consume = false;
        consumer.join();
        check(responsive && reads > 20 && framesRead > 0 && bootReads > 20,
              "Audio/display consumers stalled behind Lua");
        session.stop();
        // Screenshots follow the current frame even with an undrained desktop queue.
        session.start();
        initLcd(*session.core);
        check(session.runString("local fb=0x20040000; emu.physical:write32(0x10400468,fb); "
                                "emu.physical:write32(0x10400470,0); emu.physical:write32(0x10400474,1); "
                                "emu.physical:write32(0x10400490,960); emu:runFrame(); emu:runFrame(); "
                                "emu:write32(fb+239*4,0xFF0000FF); "
                                "local id=callbacks:add('frame',function() emu:screenshot('desktop-latest.png') end); "
                                "emu:runFrame(); callbacks:remove(id)"),
              "Desktop screenshot failed");
        auto latest = session.core->pdc.latestFrame();
        check(!latest.empty() && latest[0] == 0xFF0000FF, "Full queue left the latest capture stale");
        session.stop();
        // An 8192-sample host buffer takes 171 ms at 48 kHz, beyond the old 50 ms cap.
        session.start();
        Settings::fpsLimiter = 1;
        session.core->csnd.getSamples(48000, 8192);
        std::atomic<bool> producerDone{false};
        std::thread producer([&] {
            for (unsigned i = 0; i < 2 * (8192 * 130914 / 48000); ++i)
                session.core->csnd.runSample();
            producerDone = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        bool waitedForConsumer = !producerDone.load();
        session.core->csnd.getSamples(48000, 8192);
        producer.join();
        check(waitedForConsumer, "Large audio buffer was overwritten before consumption");
        session.stop();
        // Lua conversion errors unwind C++ locks, including on coroutine stacks.
        check(session.runString("local co=coroutine.create(function() local b=console:createBuffer('unwind'); "
                                "b:print(setmetatable({}, {__tostring=function() error('convert') end})) end); "
                                "assert(not coroutine.resume(co)); assert(1+1==2)"),
              "Lua exception did not unwind coroutine binding");
        bool unlocked = false;
        std::thread probe([&] {
            unlocked = session.mutex.try_lock();
            if (unlocked)
                session.mutex.unlock();
        });
        probe.join();
        check(unlocked, "Lua exception leaked the session mutex");
        // Deferred wrapping retains the final row until another character arrives.
        std::string snapshot;
        session.bufferOutput = [&](const std::string&, const std::string& text) { snapshot = text; };
        check(session.runString("buf = console:createBuffer('exact'); buf:setSize(4, 2); buf:print('12345678')"),
              "Buffer setup failed");
        check(session.runString("assert(buf:getX()==0 and buf:getY()==buf:rows())"), "Deferred cursor changed");
        check(snapshot == "1234\n5678\n", "Exact buffer fill scrolled too early");
        check(session.runString("buf:print(9)"), "Buffer numeric print failed");
        check(snapshot == "5678\n9   \n", "Buffer did not scroll on the next character");
        check(session.runString(
                  "buf:advance(8); buf:print('Z'); buf:setSize(2,1); assert(buf:getX()<2 and buf:getY()<1)"),
              "Buffer advance/resize failed");
        // FIRM selection survives script/core lifetimes and never gets saved.
        session.resetScripts();
        session.setPath("firm", dir + "/homebrew.firm");
        session.start();
        session.resume();
        session.setPath("firm", dir + "/hash.firm");
        Core* original = session.core.get();
        try { session.start(true); check(false, "Invalid FIRM boot succeeded"); }
        catch (const std::runtime_error&) {}
        check(session.core.get() == original && session.autoRun, "Invalid FIRM disrupted execution");
        session.setPath("firm", dir + "/homebrew.firm");
        session.start(true);
        check(!session.autoRun, "Reset did not pause continuous execution");
        session.resume();
        check(session.runString("emu:loadFirm(emu:getPaths().effective.firm)"), "FIRM reload failed");
        check(!session.autoRun, "loadFirm did not pause continuous execution");
        session.resetScripts();
        session.stop();
        session.start();
        check(session.core->arms[ARM9].debugPc() == 0x08000000, "FIRM selection was lost");
        auto& handoff = session.core->cp15;
        check(handoff.readReg(ARM9, 1, 0, 0) == 0x52078 &&
              handoff.readReg(ARM9, 9, 1, 0) == 0xFFF0000A && handoff.readReg(ARM9, 9, 1, 1) == 0x24,
              "Direct FIRM ARM9 CP15 handoff changed");
        for (int id = 0; id < ARM9; ++id) {
            check(handoff.readReg(CpuId(id), 1, 0, 0) == 0x54078 &&
                  handoff.readReg(CpuId(id), 2, 0, 0) == 0 && handoff.readReg(CpuId(id), 3, 0, 0) == 0,
                  "Direct FIRM ARM11 CP15 handoff changed");
        }
        check(Settings::save(), "Saving settings with a FIRM override failed");
        check(contents(dir + "/3beans.ini").find("homebrew.firm") == std::string::npos,
              "FIRM override leaked into settings");
        session.clearPath("firm");
        session.stop();
        puts("Session tests passed");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "Session test failed: %s\n", e.what());
        return 1;
    }
}
