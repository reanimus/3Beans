// ARM MMIO driver: r4=DMA register base, r6=channel program, r7=result record.
// The channel program copies one word from 0x20074000 to 0x20075000.
.syntax unified
.arm
.text
.global dma_security
dma_security:
    ldr r0, =0x01a00000       // DMAGO channel 1, secure (must be rejected)
    str r0, [r4, #0xd08]
    str r6, [r4, #0xd0c]
    mov r0, #0
    str r0, [r4, #0xd04]
1:  ldr r1, [r4, #0xd00]
    tst r1, #1
    bne 1b
    ldr r1, [r4, #0x30]
    str r1, [r7, #0]
    ldr r1, [r4, #0x38]
    str r1, [r7, #4]
    ldr r1, [r4]
    str r1, [r7, #8]
    ldr r1, [r4, #0x108]
    str r1, [r7, #12]
    ldr r1, [r4, #0x10c]
    str r1, [r7, #16]
    mov r0, #0x10000          // DMAKILL manager
    str r0, [r4, #0xd08]
    mov r0, #0
    str r0, [r4, #0xd04]
2:  ldr r1, [r4, #0xd00]
    tst r1, #1
    bne 2b
    ldr r1, [r4, #0x30]
    str r1, [r7, #20]
    ldr r1, [r4]
    str r1, [r7, #24]
    ldr r0, =0x01a20000       // DMAGO channel 1, non-secure
    str r0, [r4, #0xd08]
    str r6, [r4, #0xd0c]
    mov r0, #0
    str r0, [r4, #0xd04]
3:  ldr r1, [r4, #0xd00]
    tst r1, #1
    bne 3b
4:  ldr r1, [r4, #0x108]
    ands r1, r1, #15
    bne 4b
    ldr r1, [r4, #0x30]
    str r1, [r7, #28]
    ldr r1, [r4, #0x38]
    str r1, [r7, #32]
    ldr r1, [r4]
    str r1, [r7, #36]
    ldr r1, [r4, #0x108]
    str r1, [r7, #40]
    ldr r1, [r4, #0x420]
    str r1, [r7, #44]
    ldr r1, [r4, #0x424]
    str r1, [r7, #48]
    ldr r1, [r4, #0x428]
    str r1, [r7, #52]
    ldr r0, =0x20075000
    ldr r1, [r0]
    str r1, [r7, #56]
    ldr r0, =0x444d4153
    str r0, [r7, #60]
5:  b 5b
.ltorg
