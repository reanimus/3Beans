.syntax unified
.arch armv6k
.arm
.text
.global external_abort_ops
external_abort_ops:
    ldr r2, [r1]
    ldrb r2, [r1]
    ldrh r2, [r1]
    ldrd r2, r3, [r1]
    ldmia r1, {r2, r3}
    ldrex r2, [r1]
    pld [r1]
    str r2, [r1]
    strb r2, [r1]
    swp r2, r3, [r1]
    mcr p15, 0, r0, c7, c10, 4
    cpsie a
    mcr p15, 0, r0, c7, c0, 4
    wfi
    wfe
    ldr r6, [r7]
