.syntax unified
.arch armv6k
.arm
.text
.global fault_register_handler
fault_register_handler:
    mrc p15, 0, r8, c5, c0, 0
    str r8, [r6, #0]
    mrc p15, 0, r8, c5, c0, 1
    str r8, [r6, #4]
    mrc p15, 0, r8, c6, c0, 0
    str r8, [r6, #8]
    mrc p15, 0, r8, c6, c0, 1
    str r8, [r6, #12]
    mrs r8, cpsr
    str r8, [r6, #16]
    mrs r8, spsr
    str r8, [r6, #20]
    str lr, [r6, #24]
    subs pc, lr, #8
