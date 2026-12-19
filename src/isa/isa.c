#include "rv/isa.h"

#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"

#include <string.h>

#define BB_SIZE   2048
#define BB_MASK   (BB_SIZE - 1)
#define BB_MAX    16
#define PAGE_MASK 0xFFFULL

typedef struct {
    u64    pc;
    u64    satp;
    inst_t insts[BB_MAX];
    u8     count;
    u8     priv;
    bool   valid;
} block_t;

static block_t blocks[BB_SIZE];

void isa_block_flush(void)
{
    memset(blocks, 0, sizeof(blocks));
}

static bool is_block_end(u8 op)
{
    switch (op) {
    case OP_ILLEGAL:
    case OP_FENCE_I:
    case OP_EBREAK:
    case OP_SYS:
    case OP_CSR:
    case OP_JAL:
    case OP_JALR:
    case OP_BEQ:
    case OP_BNE:
    case OP_BLT:
    case OP_BGE:
    case OP_BLTU:
    case OP_BGEU:    return true;
    default:         return false;
    }
}

static bool block_fill(cpu_t *cpu, block_t *b, u64 start_pc, u64 satp)
{
    u64 pc   = start_pc;
    u64 page = start_pc >> 12;
    u8  n    = 0;

    while (n < BB_MAX) {
        if (n > 0 && ((pc >> 12) != page || (pc & PAGE_MASK) > PAGE_MASK - 3)) break;

        u32 raw = mmu_fetch(cpu, pc);
        if (cpu->trapped) break;

        inst_t in   = ((raw & 3) != 3) ? decode_16((u16)raw) : decode_32(raw);
        b->insts[n] = in;
        n++;
        pc += in.len;

        if (is_block_end(in.op)) break;
    }

    if (n == 0) return false;

    b->pc    = start_pc;
    b->satp  = satp;
    b->count = n;
    b->priv  = (u8)cpu->priv;
    b->valid = true;
    return true;
}

u64 isa_run(cpu_t *cpu, u64 budget)
{
    u64      pc   = cpu->pc;
    u64      satp = CSR_R(cpu, C_SATP);
    block_t *b    = &blocks[(pc >> 1) & BB_MASK];

    if (!b->valid || b->pc != pc || b->satp != satp || b->priv != (u8)cpu->priv) {
        cpu->trapped = false;
        if (!block_fill(cpu, b, pc, satp)) {
            cpu->cycle++;
            return 1;
        }
    }

    u64 n = (b->count < budget) ? b->count : budget;
    for (u64 i = 0; i < n; i++) {
        cpu->trapped = false;
        cpu->cycle++;
        u64 next_pc = exec_inst(cpu, &b->insts[i]);
        if (cpu->trapped) return i + 1;
        cpu->instret++;
        cpu->pc = next_pc;
    }
    return n;
}
