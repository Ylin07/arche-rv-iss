.section .text
.global _start

.equ CLINT_BASE,     0x02000000
.equ CLINT_MSIP,     0x0000
.equ CLINT_MTIMECMP, 0x4000
.equ CLINT_MTIME,    0xBFF8
.equ UART_BASE,      0x10000000

_start:
    li s0, CLINT_BASE
    la t0, trap_handler
    csrw mtvec, t0

    # Test 1: mtime is monotonically advancing
    li t6, 1
    li t1, CLINT_MTIME
    add s1, s0, t1            # s1 = &mtime
    ld t0, 0(s1)
    nop
    nop
    ld t2, 0(s1)
    bgeu t0, t2, fail

    # Test 2: 32-bit partial write + 64-bit read on mtimecmp
    li t6, 2
    li t1, CLINT_MTIMECMP
    add s2, s0, t1            # s2 = &mtimecmp
    li t0, 0x12345678
    li t1, 0x0000FFFF
    sw t0, 0(s2)
    sw t1, 4(s2)
    ld t2, 0(s2)
    li t3, 0x0000FFFF12345678
    bne t2, t3, fail

    # Disarm timer before enabling interrupts
    li t0, -1
    sd t0, 0(s2)

    # Test 3: Software interrupt (MSIP)
    li t6, 3
    li s3, 0                  # msip_count
    li s4, 0                  # mtip_count
    li t0, (1 << 3) | (1 << 7)
    csrs mie, t0              # enable MSIE + MTIE
    li t0, (1 << 3)
    csrs mstatus, t0          # enable mstatus.MIE

    li t0, 1
    sw t0, CLINT_MSIP(s0)     # trigger MSIP
1:
    beqz s3, 1b

    # Test 4: Timer interrupt (MTIP) fires 3 times
    li t6, 4
    ld t0, 0(s1)
    addi t0, t0, 20
    sd t0, 0(s2)
2:
    li t0, 3
    blt s4, t0, 2b

    # Print confirmation via UART
    li t0, UART_BASE
    la t1, msg
3:
    lbu t2, 0(t1)
    beqz t2, pass
    sb t2, 0(t0)
    addi t1, t1, 1
    j 3b

.align 2
trap_handler:
    csrr t0, mcause
    li t1, (1 << 63) | 3      # M-mode software interrupt
    beq t0, t1, handle_msip
    li t1, (1 << 63) | 7      # M-mode timer interrupt
    beq t0, t1, handle_mtip
    j fail

handle_msip:
    sw zero, CLINT_MSIP(s0)   # clear MSIP
    addi s3, s3, 1
    mret

handle_mtip:
    addi s4, s4, 1
    li t0, 3
    bge s4, t0, disarm_timer
    ld t0, 0(s1)
    addi t0, t0, 20
    sd t0, 0(s2)
    mret

disarm_timer:
    li t0, -1
    sd t0, 0(s2)
    mret

pass:
    li t0, 1
    j exit

fail:
    slli t0, t6, 1
    ori t0, t0, 1

exit:
    la t1, tohost
    sw t0, 0(t1)
4:
    j 4b

.section .rodata
msg:
    .asciz "CLINT OK\n"
