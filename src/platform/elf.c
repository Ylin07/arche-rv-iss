#include "rv/loader.h"
#include "rv/mem.h"

#include <elf.h>
#include <stdio.h>
#include <string.h>

static bool load_segment(FILE *f, const Elf64_Phdr *ph)
{
    u64 pa = ph->p_paddr ? ph->p_paddr : ph->p_vaddr;

    if (ph->p_filesz > ph->p_memsz) return false;
    if (pa < DRAM_BASE || pa >= DRAM_BASE + DRAM_SIZE) return false;
    if (ph->p_memsz > DRAM_SIZE - (pa - DRAM_BASE)) return false;

    if (fseek(f, (long)ph->p_offset, SEEK_SET) != 0) return false;

    u8  buf[4096];
    u64 off = 0;

    while (off < ph->p_filesz) {
        u64 chunk = ph->p_filesz - off;
        if (chunk > sizeof(buf)) chunk = sizeof(buf);
        if (fread(buf, 1, chunk, f) != chunk) return false;
        mem_load(pa + off, buf, chunk);
        off += chunk;
    }

    if (off < ph->p_memsz) {
        memset(buf, 0, sizeof(buf));
        while (off < ph->p_memsz) {
            u64 chunk = ph->p_memsz - off;
            if (chunk > sizeof(buf)) chunk = sizeof(buf);
            mem_load(pa + off, buf, chunk);
            off += chunk;
        }
    }

    return true;
}

bool elf_load(const char *path, u64 *entry)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;

    bool       ok = false;
    Elf64_Ehdr ehdr;

    if (fread(&ehdr, sizeof(ehdr), 1, f) != 1) goto done;
    if (memcmp(ehdr.e_ident, ELFMAG, SELFMAG) != 0) goto done;
    if (ehdr.e_ident[EI_CLASS] != ELFCLASS64 || ehdr.e_ident[EI_DATA] != ELFDATA2LSB) goto done;
    if (ehdr.e_machine != EM_RISCV || ehdr.e_phentsize != sizeof(Elf64_Phdr)) goto done;

    for (u16 i = 0; i < ehdr.e_phnum; i++) {
        Elf64_Phdr ph;
        if (fseek(f, (long)(ehdr.e_phoff + (u64)i * sizeof(ph)), SEEK_SET) != 0) goto done;
        if (fread(&ph, sizeof(ph), 1, f) != 1) goto done;
        if (ph.p_type != PT_LOAD || ph.p_memsz == 0) continue;
        if (!load_segment(f, &ph)) goto done;
    }

    if (entry) *entry = ehdr.e_entry;
    ok = true;

done:
    fclose(f);
    return ok;
}
