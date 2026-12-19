#include "rv/bus.h"
#include "rv/loader.h"

#include <elf.h>
#include <stdio.h>
#include <string.h>

static bool load_segment(FILE *f, const Elf64_Phdr *ph)
{
    u64 pa = ph->p_paddr ? ph->p_paddr : ph->p_vaddr;
    if (ph->p_filesz > ph->p_memsz) return false;

    u8 *dst = bus_map(pa, ph->p_memsz);
    if (!dst) return false;

    if (fseek(f, (long)ph->p_offset, SEEK_SET) != 0) return false;
    if (ph->p_filesz > 0 && fread(dst, 1, ph->p_filesz, f) != ph->p_filesz) return false;
    if (ph->p_memsz > ph->p_filesz) memset(dst + ph->p_filesz, 0, ph->p_memsz - ph->p_filesz);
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
