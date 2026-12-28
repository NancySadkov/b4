/* b4-link.c -- relocations and executables of the b4 machine */

#ifdef TARGET_DEFS_ONLY

#define EM_TCC_TARGET 0xb4b4

#define R_B4_NONE   0
#define R_B4_32     1
#define R_B4_N7     2  /* 7 digits, the number starts at the low nibble */
#define R_B4_N7O    3  /* same, starts at the high nibble */
#define R_B4_NUM    4

#define R_DATA_32   R_B4_32
#define R_DATA_PTR  R_B4_32
#define R_NUM       R_B4_NUM

#define ELF_START_ADDR 0x100000
#define ELF_PAGE_SIZE  16

#else /* !TARGET_DEFS_ONLY */

#include "tcc.h"
#include "b4isa.h"

ST_FUNC void relocate(TCCState *s1, ElfW_Rel *rel, int type, unsigned char *ptr, addr_t addr, addr_t val)
{
    int i, k, o = 0;
    unsigned v = 0;

    switch (type) {
    case R_B4_NONE:
        break;
    case R_B4_32:
        add32le(ptr, val);
        break;
    case R_B4_N7O:
        o = 1;
    case R_B4_N7:
        for (i = 1; i <= 7; i++) {
            k = i + o;
            v = v * 10 + (k & 1 ? ptr[k/2] >> 4 : ptr[k/2] & 15);
        }
        v = (v + val % 10000000) % 10000000;
        for (i = 7; i; i--, v /= 10) {
            k = i + o;
            if (k & 1)
                ptr[k/2] = (ptr[k/2] & 15) | v % 10 << 4;
            else
                ptr[k/2] = (ptr[k/2] & 0xf0) | v % 10;
        }
        break;
    default:
        tcc_error_noabort("unknown relocation type %d", type);
    }
}

static int b4_segment(Section *s)
{
    if (!(s->sh_flags & SHF_ALLOC))
        return -1;
    if (s->sh_flags & SHF_EXECINSTR)
        return 0;
    return s->sh_type == SHT_NOBITS ? 2 : 1;
}

ST_FUNC int b4_output_file(TCCState *s1, const char *filename)
{
    struct b4_exec h;
    struct b4_nlist nl;
    unsigned base, addr, size[3], sh;
    int i, k, seg, fd;
    Section *s;
    ElfW(Sym) *sym;
    const char *name;
    FILE *f;

    if (!s1->nostdlib)
        tcc_add_dll(s1, "crt0.o", AFF_PRINT_ERROR);
    tcc_add_runtime(s1);
    resolve_common_syms(s1);
    if (s1->nb_errors)
        return -1;

    base = s1->has_text_addr ? s1->text_addr : ELF_START_ADDR;
    addr = base;
    for (seg = 0; seg < 3; seg++) {
        unsigned start = addr;
        for (i = 1; i < s1->nb_sections; i++) {
            s = s1->sections[i];
            if (b4_segment(s) != seg)
                continue;
            k = s->sh_addralign < 4 ? 4 : s->sh_addralign;
            addr = (addr + k - 1) & -k;
            s->sh_addr = addr;
            s->sh_size = s->data_offset;
            addr += s->sh_size;
        }
        addr = (addr + 15) & -16;     /* code and data do not share a line */
        size[seg] = addr - start;
    }
    if (addr >= 10000000)
        return tcc_error_noabort("program too big: ends at %u, limit is 9999999", addr);
    relocate_syms(s1, s1->symtab, 0);
    if (s1->nb_errors)
        return -1;
    relocate_sections(s1);

    memset(&h, 0, sizeof h);
    h.magic = B4_MAGIC;
    h.text = size[0], h.data = size[1], h.bss = size[2];
    h.base = base;
    h.entry = get_sym_addr(s1, s1->elf_entryname ? s1->elf_entryname : "_start", 1, 0);
    if (s1->nb_errors)
        return -1;

    unlink(filename);
    fd = open(filename, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0777);
    if (fd < 0 || (f = fdopen(fd, "wb")) == NULL)
        return tcc_error_noabort("could not write '%s'", filename);
    fwrite(&h, 1, sizeof h, f);
    addr = base;
    for (seg = 0; seg < 2; seg++) {
        unsigned end = addr + size[seg];
        for (i = 1; i < s1->nb_sections; i++) {
            s = s1->sections[i];
            if (b4_segment(s) != seg)
                continue;
            while (addr < s->sh_addr)
                fputc(0, f), addr++;
            fwrite(s->data, 1, s->sh_size, f);
            addr += s->sh_size;
        }
        while (addr < end)
            fputc(0, f), addr++;
    }
    if (!s1->strip) {
        for_each_elem(symtab_section, 1, sym, ElfW(Sym)) {
            sh = sym->st_shndx;
            k = ELFW(ST_TYPE)(sym->st_info);
            if (!sym->st_name || sh == SHN_UNDEF || k == STT_SECTION || k == STT_FILE)
                continue;
            name = (char *)symtab_section->link->data + sym->st_name;
            if (name[0] == 'L' && name[1] == '.')
                continue;
            memset(&nl, 0, sizeof nl);
            strncpy(nl.name, name, sizeof nl.name);
            nl.value = sym->st_value;
            nl.type = 1;
            if (sh < SHN_LORESERVE) {
                seg = b4_segment(s1->sections[sh]);
                if (seg < 0)
                    continue;
                nl.type = 2 + seg;
            } else if (strncmp(name, "__", 2) == 0)
                continue;
            if (ELFW(ST_BIND)(sym->st_info) != STB_LOCAL)
                nl.type |= 040;
            fwrite(&nl, 1, sizeof nl, f);
            h.syms += sizeof nl;
        }
        fseek(f, 0, SEEK_SET);
        fwrite(&h, 1, sizeof h, f);
    }
    k = ferror(f);
    if (fclose(f) || k)
        return tcc_error_noabort("error writing '%s'", filename);
    if (s1->verbose)
        printf("<- %s: text %u data %u bss %u\n", filename, h.text, h.data, h.bss);
    return 0;
}

#endif /* !TARGET_DEFS_ONLY */
