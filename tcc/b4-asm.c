/* b4-asm.c -- assembler of the b4 machine

   Assembly language is b4 itself, as in ../b4.c:

     12 name . + - * $ = ? ! , : @ [ ] < > %  'text'  ; comment

   A name stands for a number: the id of a predefined function (ldw, sys...)
   or the address of a C symbol.  `.' calls either; `name.' and `.name' are
   the same.  To this it adds labels and directives, on byte boundaries:

     name::                  define a global symbol here
     #text #data #bss        select the section
     #byte n,... #word n,... numbers; #word also takes names
     #space n  #align n  #ascii "string"

   asm("...") inserts such code into a C function or between functions. */

#ifndef TARGET_DEFS_ONLY

#define USING_GLOBALS
#include "tcc.h"
#include "b4isa.h"

static const char *asm_p;

static int asm_fnid(const char *s)
{
#define X(id, name) if (!strcmp(s, #name)) return id;
    B4_FUNCS(X)
#undef X
#define X(id, name, body) if (!strcmp(s, #name)) return id;
    B4_DEFS(X)
#undef X
    return -1;
}

static void asm_flush(void)
{
    b4_flush();
    if (cur_text_section->sh_type != SHT_NOBITS)
        cur_text_section->data_offset = ind;
}

static void asm_section(TCCState *s1, Section *s)
{
    asm_flush();
    cur_text_section->data_offset = ind;
    cur_text_section = s;
    ind = s->data_offset;
}

static void asm_ref(const char *name, int type, int offset)
{
    Sym *s = sym_find(tok_alloc_const(name));
    if (s && (s->r & VT_SYM))
        greloc(cur_text_section, s, offset, type);
    else
        put_elf_reloc(symtab_section, cur_text_section, offset, type,
            put_elf_sym(symtab_section, 0, 0, ELFW(ST_INFO)(STB_GLOBAL, STT_NOTYPE),
                0, SHN_UNDEF, name));
}

static void asm_name(const char *name)
{
    int id = asm_fnid(name);
    if (id >= 0)
        num(id);
    else {
        asm_ref(name, nn & 1 ? R_B4_N7O : R_B4_N7, ind + nn / 2);
        fix(0, 7);
    }
}

static int asm_getname(char *buf)
{
    int n = 0;
    while (isid(*asm_p) || isnum(*asm_p) || (n == 0 && *asm_p == '.')) {
        if (n < 255)
            buf[n++] = *asm_p;
        asm_p++;
    }
    buf[n] = 0;
    return n;
}

static void asm_blank(void)
{
    while (*asm_p == ' ' || *asm_p == '\t' || *asm_p == ',')
        asm_p++;
}

static int asm_char(void)
{
    int c = *asm_p++;
    if (c == '\\') {
        c = *asm_p++;
        if (c == 'n') c = '\n';
        else if (c == 't') c = '\t';
        else if (c == '0') c = 0;
    }
    return c;
}

static void asm_data(int c, int size)
{
    if (cur_text_section->sh_type == SHT_NOBITS)
        ind += size;
    else while (size--)
        g(c), c >>= 8;
}

static void asm_directive(TCCState *s1)
{
    char name[256];
    int n;
    asm_getname(name);
    asm_blank();
    asm_flush();
    if (!strcmp(name, "text"))
        asm_section(s1, text_section);
    else if (!strcmp(name, "data"))
        asm_section(s1, data_section);
    else if (!strcmp(name, "bss"))
        asm_section(s1, bss_section);
    else if (!strcmp(name, "byte") || !strcmp(name, "word")) {
        n = name[0] == 'b' ? 1 : 4;
        for (;;) {
            asm_blank();
            if (isnum(*asm_p) || *asm_p == '-')
                asm_data(strtoul(asm_p, (char **)&asm_p, 0), n);
            else if (n == 4 && isid(*asm_p)) {
                asm_getname(name);
                asm_data(0, 4);
                asm_ref(name, R_B4_32, ind - 4);
            } else
                break;
        }
    } else if (!strcmp(name, "space"))
        for (n = strtoul(asm_p, (char **)&asm_p, 0); n > 0; n--)
            asm_data(0, 1);
    else if (!strcmp(name, "align")) {
        n = strtoul(asm_p, (char **)&asm_p, 0);
        if (n > cur_text_section->sh_addralign)
            cur_text_section->sh_addralign = n;
        while (n > 0 && ind % n)
            asm_data(0, 1);
    } else if (!strcmp(name, "ascii") && *asm_p == '"') {
        for (asm_p++; *asm_p && *asm_p != '"'; )
            asm_data(asm_char(), 1);
        if (*asm_p)
            asm_p++;
    } else
        tcc_error("unknown directive '#%s'", name);
}

static void asm_code(TCCState *s1, const char *p)
{
    static const char ops[] = "0+-*$=?!,:.@[]<>";
    const char *q;
    char name[256];
    int c, dot = 0;

    b4_flush();
    asm_p = p;
    while ((c = *asm_p)) {
        if (nn > sizeof nb - 200)
            b4_flush();
        if (isid(c)) {
            asm_getname(name);
            if (asm_p[0] == ':' && asm_p[1] == ':') {
                asm_p += 2;
                b4_flush();
                put_elf_sym(symtab_section, ind, 0,
                    ELFW(ST_INFO)(STB_GLOBAL, cur_text_section == text_section
                        ? STT_FUNC : STT_OBJECT),
                    0, cur_text_section->sh_num, name);
                continue;
            }
            asm_name(name);
            if (dot)
                n1(C_RUN), dot = 0;
        } else if (isnum(c)) {
            num(strtoul(asm_p, (char **)&asm_p, 10));
        } else {
            asm_p++;
            if (c == ';') {
                while (*asm_p && *asm_p != '\n')
                    asm_p++;
            } else if (c == '#')
                asm_directive(s1);
            else if (c == '%')
                num(0), n1(C_RWS);
            else if (c == '\'') {
                num(0);
                while (*asm_p && *asm_p != '\'') {
                    num(asm_char());
                    if (nn > sizeof nb - 200)
                        b4_flush();
                }
                if (*asm_p)
                    asm_p++;
            } else if (c == '.' && isid(*asm_p))
                dot = 1;
            else if (c != '0' && (q = strchr(ops, c)))
                n1(q - ops);
            else if (c > ' ')
                tcc_error("bad character '%c' in assembly", c);
        }
    }
    b4_flush();
}

ST_FUNC void asm_instr(void)
{
    CString s;
    while (tok == TOK_VOLATILE1 || tok == TOK_VOLATILE2 || tok == TOK_VOLATILE3)
        next();
    cstr_new(&s);
    cstr_cat(&s, parse_asm_str()->data, 0);
    if (tok != ')')
        tcc_error("asm operands are not supported on b4");
    /* what follows must see the values in memory, not in registers */
    save_regs(0);
    if (!nocode_wanted) {
        Section *sec = cur_text_section;
        asm_code(tcc_state, s.data);
        if (sec != cur_text_section)
            asm_section(tcc_state, sec);
    }
    cstr_free(&s);
    skip(')');
    skip(';');
}

ST_FUNC void asm_global_instr(void)
{
    CString s;
    int saved_nocode_wanted = nocode_wanted;
    next();
    cstr_new(&s);
    cstr_cat(&s, parse_asm_str()->data, 0);
    skip(')');
    if (tok != ';')
        expect("';'");
    nocode_wanted = 0;
    cur_text_section = text_section;
    ind = cur_text_section->data_offset;
    asm_code(tcc_state, s.data);
    asm_section(tcc_state, text_section);
    nocode_wanted = saved_nocode_wanted;
    cstr_free(&s);
    next();
}

/* assemble the current file */
ST_FUNC int tcc_assemble(TCCState *s1, int do_preprocess)
{
    CString s;
    int c;

    if (do_preprocess)
        tcc_error("use .s for b4 assembly, there is no preprocessor");
    cstr_new(&s);
    for (;;) {
        c = *file->buf_ptr++;
        if (c == CH_EOB && file->buf_ptr > file->buf_end) {
            c = handle_eob();
            if (c == CH_EOF)
                break;
            file->buf_ptr++;
        }
        cstr_ccat(&s, c);
    }
    cstr_ccat(&s, 0);
    nocode_wanted = 0;
    cur_text_section = text_section;
    ind = cur_text_section->data_offset;
    asm_code(s1, s.data);
    asm_section(s1, text_section);
    cstr_free(&s);
    return 0;
}

#endif
