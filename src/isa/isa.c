#include "rv/isa.h"

#include "internal.h"

u64 isa_exec(cpu_t *cpu, u32 inst)
{
    inst_t in = ((inst & 3) != 3) ? decode_16((u16)inst) : decode_32(inst);
    return exec_inst(cpu, &in);
}
