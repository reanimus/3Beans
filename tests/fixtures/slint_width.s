/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hand-written reduction of the QADD16 dependency pattern observed in D116
 * Slint text layout. This is an instruction probe, not copied Slint code.
 * r0: { i16 width, i16 trailing }; r1: { i16 width, i16 trailing, u32 has_text }.
 * Fragment metrics are supplied by the test; no font or Slint ABI is required.
 * Assemble for ARM11 with: clang -target arm-none-eabi -mcpu=mpcore -c ...
 */
.syntax unified
.arm
.text
.global slint_width_probe
slint_width_probe:
    push {r4, lr}
    ldr r4, [r1, #4]
    ldrsh r12, [r0, #2]
    ldrsh r2, [r1, #2]
    cmp r4, #0
    qadd16 r3, r12, r2
    movne r3, r2
    strh r3, [r0, #2]
    ldrsh r2, [r0]
    qadd16 r3, r2, r12
    moveq r3, r2
    ldrsh r1, [r1]
    qadd16 r1, r3, r1
    strh r1, [r0]
    pop {r4, pc}
