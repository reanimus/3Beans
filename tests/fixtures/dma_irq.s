.syntax unified
.arm
.arch armv6k
.text
.global dma_irq_entry, dma_irq_handler
// r4 DMA base, r5 GIC CPU interface, r6 result words, r7 fault mode,
// r8 triggering DBGINST0, r9 INTCLR mask, r10 GIC line register, r11 marker.
dma_irq_entry:
    mov r0, #0
    msr cpsr_c, #0x53
    str r8, [r4, #0xD08]
    str r0, [r4, #0xD04]
1:  b 1b

.org 0x100
dma_irq_handler:
    ldr r0, [r5, #0x0C]
    str r0, [r6, #4]
    ldr r1, [r6]
    add r1, r1, #1
    str r1, [r6]
    cmp r1, #1
    beq first_irq
    cmp r7, #0
    beq clear_event
    mov r2, #0x10000
    str r2, [r4, #0xD08]
    mov r2, #0
    str r2, [r4, #0xD04]
2:  ldr r2, [r4, #0xD00]
    tst r2, #1
    bne 2b
    b source_cleared
clear_event:
    str r9, [r4, #0x2C]
source_cleared:
    ldr r2, [r10]
    str r2, [r6, #16]
    str r0, [r5, #0x10]
    str r11, [r6, #20]
    subs pc, lr, #4
first_irq:
    ldr r2, [r10]
    str r2, [r6, #8]
    str r0, [r5, #0x10]
    ldr r2, [r10]
    str r2, [r6, #12]
    subs pc, lr, #4
