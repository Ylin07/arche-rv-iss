.section .text
.global _start

.equ PLIC_BASE,    0x0C000000
.equ PLIC_PENDING, 0x001000
.equ PLIC_MENABLE, 0x002000
.equ PLIC_SENABLE, 0x002080
.equ PLIC_MTHRESH, 0x200000
.equ PLIC_MCLAIM,  0x200004
.equ PLIC_STHRESH, 0x201000
.equ PLIC_SCLAIM,  0x201004
.equ UART_BASE,    0x10000000

_start:
    li s0, PLIC_BASE

    # Test 1: IRQ 0 priority is hardwired to 0; IRQ 10 priority is writable (3-bit)
    li t6, 1
    li t0, 5
    sw t0, 0(s0)
    lw t1, 0(s0)
    bnez t1, fail

    sw t0, 40(s0)             # IRQ 10 priority = 5
    lw t1, 40(s0)
    bne t0, t1, fail

    # Test 2: M-mode and S-mode enable masks (bit 0 hardwired to 0)
    li t6, 2
    li t1, PLIC_MENABLE
    add t2, s0, t1
    li t0, (1 << 10) | 1
    sw t0, 0(t2)
    lw t3, 0(t2)
    li t4, (1 << 10)
    bne t3, t4, fail

    li t1, PLIC_SENABLE
    add t2, s0, t1
    li t0, (1 << 10) | (1 << 1)
    sw t0, 0(t2)
    lw t3, 0(t2)
    bne t3, t0, fail

    # Test 3: M-mode and S-mode thresholds
    li t6, 3
    li t1, PLIC_MTHRESH
    add t2, s0, t1
    li t0, 2
    sw t0, 0(t2)
    lw t3, 0(t2)
    bne t3, t0, fail

    li t1, PLIC_STHRESH
    add t2, s0, t1
    li t0, 3
    sw t0, 0(t2)
    lw t3, 0(t2)
    bne t3, t0, fail

    # Test 4: Pending and claim return 0 when no external IRQ is active
    li t6, 4
    li t1, PLIC_PENDING
    add t2, s0, t1
    lw t3, 0(t2)
    bnez t3, fail

    li t1, PLIC_SCLAIM
    add t2, s0, t1
    lw t3, 0(t2)
    bnez t3, fail

    # Print confirmation via UART
    li t0, UART_BASE
    la t1, msg
1:
    lbu t2, 0(t1)
    beqz t2, pass
    sb t2, 0(t0)
    addi t1, t1, 1
    j 1b

pass:
    li t0, 1
    j exit

fail:
    slli t0, t6, 1
    ori t0, t0, 1

exit:
    la t1, tohost
    sw t0, 0(t1)
2:
    j 2b

.section .rodata
msg:
    .asciz "PLIC OK\n"
