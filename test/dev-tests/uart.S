.section .text
.global _start

.equ UART_BASE, 0x10000000
.equ UART_THR,  0x0
.equ UART_IER,  0x1
.equ UART_IIR,  0x2
.equ UART_LCR,  0x3
.equ UART_LSR,  0x5
.equ UART_SCR,  0x7

_start:
    li s0, UART_BASE

    # Test 1: LSR reports TX ready (0x60)
    li t6, 1
    lbu t0, UART_LSR(s0)
    li t1, 0x60
    bne t0, t1, fail

    # Test 2: IIR reports no pending interrupt (0x01)
    li t6, 2
    lbu t0, UART_IIR(s0)
    li t1, 0x01
    bne t0, t1, fail

    # Test 3: SCR read/write round-trip
    li t6, 3
    li t0, 0xA5
    sb t0, UART_SCR(s0)
    lbu t1, UART_SCR(s0)
    bne t0, t1, fail

    # Test 4: IER read/write when DLAB=0, masked when DLAB=1
    li t6, 4
    li t0, 0x05
    sb t0, UART_IER(s0)
    lbu t1, UART_IER(s0)
    bne t0, t1, fail

    li t0, 0x80
    sb t0, UART_LCR(s0)       # DLAB = 1
    li t1, 0xFF
    sb t1, UART_THR(s0)       # divisor latch low (must not print)
    sb t1, UART_IER(s0)       # divisor latch high (must not clobber IER)
    lbu t2, UART_IER(s0)
    bnez t2, fail             # IER reads 0 while DLAB=1

    sb zero, UART_LCR(s0)     # DLAB = 0
    lbu t2, UART_IER(s0)
    li t0, 0x05
    bne t2, t0, fail          # IER preserved

    # Test 5: Print message via THR
    la t1, msg
1:
    lbu t2, 0(t1)
    beqz t2, pass
    sb t2, UART_THR(s0)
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
    .asciz "UART OK\n"
