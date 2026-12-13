.section .text
.global _start

.equ VIRTIO_BASE,  0x10001000
.equ PLIC_BASE,    0x0C000000
.equ PLIC_MENABLE, 0x002000
.equ PLIC_MTHRESH, 0x200000
.equ PLIC_MCLAIM,  0x200004
.equ UART_BASE,    0x10000000

_start:
    li s0, VIRTIO_BASE
    li s1, PLIC_BASE

    # Test 1: Check VirtIO magic, version=2, device_id=2
    li t6, 1
    lw t0, 0x000(s0)
    li t1, 0x74726976
    bne t0, t1, fail

    lw t0, 0x004(s0)
    li t1, 2
    bne t0, t1, fail

    lw t0, 0x008(s0)
    bne t0, t1, fail

    # Configure PLIC for IRQ 1 (VirtIO) -> M-mode external interrupt
    la t0, trap_handler
    csrw mtvec, t0
    li t0, 1
    sw t0, 4(s1)              # prio[1] = 1
    li t1, PLIC_MENABLE
    add t2, s1, t1
    li t0, (1 << 1)
    sw t0, 0(t2)              # enable IRQ 1
    li t1, PLIC_MTHRESH
    add t2, s1, t1
    sw zero, 0(t2)            # threshold = 0

    li t0, (1 << 11)
    csrs mie, t0              # enable MEIE
    li t0, (1 << 3)
    csrs mstatus, t0          # enable mstatus.MIE

    # Configure Virtqueue 0
    li t0, 8
    sw t0, 0x038(s0)          # QUEUE_NUM = 8

    la t0, vq_desc
    sw t0, 0x080(s0)
    srli t1, t0, 32
    sw t1, 0x084(s0)

    la t0, vq_avail
    sw t0, 0x090(s0)
    srli t1, t0, 32
    sw t1, 0x094(s0)

    la t0, vq_used
    sw t0, 0x0a0(s0)
    srli t1, t0, 32
    sw t1, 0x0a4(s0)

    li t0, 1
    sw t0, 0x044(s0)          # QUEUE_READY = 1

    # Test 2: Write sector 1 from tx_buf
    li t6, 2
    li s2, 0                  # irq counter
    la t0, blk_req
    li t1, 1                  # type = WRITE
    sw t1, 0(t0)
    li t1, 1                  # sector = 1
    sd t1, 8(t0)

    la t0, blk_status
    li t1, 0xFF
    sb t1, 0(t0)

    # Build 3-descriptor chain (0 -> 1 -> 2)
    la t0, vq_desc
    la t1, blk_req
    sd t1, 0(t0)              # desc[0].addr = blk_req
    li t1, 16
    sw t1, 8(t0)              # desc[0].len = 16
    li t1, 1
    sh t1, 14(t0)             # desc[0].next = 1

    la t1, tx_buf
    sd t1, 16(t0)             # desc[1].addr = tx_buf
    li t1, 512
    sw t1, 24(t0)             # desc[1].len = 512
    li t1, 2
    sh t1, 30(t0)             # desc[1].next = 2

    la t1, blk_status
    sd t1, 32(t0)             # desc[2].addr = blk_status
    li t1, 1
    sw t1, 40(t0)             # desc[2].len = 1

    # Submit head = 0 to avail ring
    la t0, vq_avail
    sh zero, 4(t0)            # avail.ring[0] = 0
    li t1, 1
    sh t1, 2(t0)              # avail.idx = 1

    sw zero, 0x050(s0)        # QUEUE_NOTIFY
1:
    beqz s2, 1b

    la t0, blk_status
    lbu t1, 0(t0)
    bnez t1, fail             # status must be 0 (OK)

    # Test 3: Read sector 1 back into rx_buf
    li t6, 3
    la t0, blk_req
    sw zero, 0(t0)            # type = READ
    li t1, 1
    sd t1, 8(t0)              # sector = 1

    la t0, blk_status
    li t1, 0xFF
    sb t1, 0(t0)

    la t0, vq_desc
    la t1, rx_buf
    sd t1, 16(t0)             # desc[1].addr = rx_buf

    la t0, vq_avail
    sh zero, 6(t0)            # avail.ring[1] = 0
    li t1, 2
    sh t1, 2(t0)              # avail.idx = 2

    sw zero, 0x050(s0)        # QUEUE_NOTIFY
2:
    li t0, 2
    blt s2, t0, 2b

    la t0, blk_status
    lbu t1, 0(t0)
    bnez t1, fail

    # Verify rx_buf matches tx_buf ("DISK OK\n") and print it to UART
    li t6, 4
    la t0, tx_buf
    la t1, rx_buf
    li t2, UART_BASE
3:
    lbu t3, 0(t0)
    lbu t4, 0(t1)
    bne t3, t4, fail
    beqz t3, pass
    sb t4, 0(t2)
    addi t0, t0, 1
    addi t1, t1, 1
    j 3b

.align 2
trap_handler:
    csrr t0, mcause
    li t1, (1 << 63) | 11     # MEIP
    bne t0, t1, fail

    li t1, PLIC_MCLAIM
    add t2, s1, t1
    lw t3, 0(t2)
    li t4, 1                  # VIRTIO_IRQ = 1
    bne t3, t4, fail

    lw t0, 0x060(s0)          # IRQ_STATUS
    sw t0, 0x064(s0)          # IRQ_ACK

    sw t3, 0(t2)              # PLIC complete
    addi s2, s2, 1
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

.section .data
.align 4
tx_buf:
    .asciz "DISK OK\n"
    .space 504

.section .bss
.align 4
vq_desc:    .space 128
vq_avail:   .space 32
vq_used:    .space 72
blk_req:    .space 16
blk_status: .space 4
rx_buf:     .space 512
