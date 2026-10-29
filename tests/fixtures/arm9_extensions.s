.syntax unified
.arch armv6k
.section .text.arm,"ax"
.arm
    sxtab16 r0, r1, r2
    sxtab r0, r1, r2
    sxtah r0, r1, r2
    uxtab16 r0, r1, r2
    uxtab r0, r1, r2
    uxtah r0, r1, r2
    sxtb16 r0, r2
    sxtb r0, r2
    sxth r0, r2
    uxtb16 r0, r2
    uxtb r0, r2
    uxth r0, r2
    rev16 r0, r2
    revsh r0, r2
    rev r0, r2
    pkhbt r0, r1, r2, lsl #16
    pkhtb r0, r1, r2, asr #16
    sadd8 r0, r1, r2
    uadd8 r0, r1, r2
    uqadd8 r0, r1, r2
    uhadd8 r0, r1, r2
    sadd16 r0, r1, r2
    uadd16 r0, r1, r2
    uqadd16 r0, r1, r2
    uhadd16 r0, r1, r2
    ssub8 r0, r1, r2
    qsub8 r0, r1, r2
    usub8 r0, r1, r2
    uqsub8 r0, r1, r2
    ssub16 r0, r1, r2
    qsub16 r0, r1, r2
    usub16 r0, r1, r2
    uqsub16 r0, r1, r2
    sel r0, r1, r2
    ssat r0, #8, r2
    usat r0, #8, r2
    ssat16 r0, #8, r2
    usat16 r0, #8, r2
    ldrexb r0, [r1]
    strexb r0, r2, [r1]
    ldrexh r0, [r1]
    strexh r0, r2, [r1]
    ldrex r0, [r1]
    strex r0, r2, [r1]
    ldrexd r0, r1, [r4]
    strexd r0, r2, r3, [r4]
.section .text.thumb,"ax"
.thumb
    sxtb r0, r2
    sxth r0, r2
    uxtb r0, r2
    uxth r0, r2
    rev16 r0, r2
    revsh r0, r2
    rev r0, r2
.section .text.unconditional,"ax"
.arm
    cpsie aif
    cpsid aif
    cps #0x13
    rfeia r4
    rfedb r4!
    srsia sp, #0x13
    srsdb sp!, #0x13
    clrex
    setend le
    setend be
