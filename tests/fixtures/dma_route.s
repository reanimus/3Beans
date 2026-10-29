.syntax unified
.arch armv6k
.arm
.text
.global dma_route
// r3 expected pixel, r4 selector, r5 selector address, r6 other CSR,
// r7 records, r8 selected destination, r10 other destination, r11 marker.
dma_route:
    str r4, [r5]
1:  ldr r0, [r8]
    cmp r0, r3
    bne 1b
    str r0, [r7]
    ldr r1, [r6]
    str r1, [r7, #4]
    ldr r1, [r10]
    str r1, [r7, #8]
    str r11, [r7, #12]
2:  b 2b
