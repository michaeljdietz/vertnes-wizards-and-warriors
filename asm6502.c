#include "asm6502.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SYMBOLS 512
#define NAME_LEN    32
#define BANK_SIZE   0x8000u

enum mode { IMP, IMM, ZP, ZPX, ZPY, ABS, ABSX, ABSY, IND, INDX, INDY, REL, MODES };
static const int MODE_LEN[MODES] = { 1, 2, 2, 2, 2, 3, 3, 3, 3, 2, 2, 2 };

/* One row per instruction: opcode for each mode above, or -1. */
static const struct { char name[4]; short op[MODES]; } OPS[] = {
    /*        IMP   IMM   ZP    ZPX   ZPY   ABS   ABSX  ABSY  IND   INDX  INDY  REL */
    { "ADC", { -1, 0x69, 0x65, 0x75,  -1, 0x6D, 0x7D, 0x79,  -1, 0x61, 0x71,  -1 } },
    { "AND", { -1, 0x29, 0x25, 0x35,  -1, 0x2D, 0x3D, 0x39,  -1, 0x21, 0x31,  -1 } },
    { "ASL", { 0x0A, -1, 0x06, 0x16,  -1, 0x0E, 0x1E,  -1,   -1,  -1,   -1,   -1 } },
    { "BCC", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0x90 } },
    { "BCS", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0xB0 } },
    { "BEQ", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0xF0 } },
    { "BIT", { -1,  -1,  0x24,  -1,   -1, 0x2C,  -1,   -1,   -1,  -1,   -1,   -1 } },
    { "BMI", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0x30 } },
    { "BNE", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0xD0 } },
    { "BPL", { -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,  0x10 } },
    { "CLC", { 0x18, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "CMP", { -1, 0xC9, 0xC5, 0xD5,  -1, 0xCD, 0xDD, 0xD9,  -1, 0xC1, 0xD1,  -1 } },
    { "CPX", { -1, 0xE0, 0xE4,  -1,   -1, 0xEC,  -1,   -1,   -1,  -1,   -1,   -1 } },
    { "CPY", { -1, 0xC0, 0xC4,  -1,   -1, 0xCC,  -1,   -1,   -1,  -1,   -1,   -1 } },
    { "DEC", { -1,  -1,  0xC6, 0xD6,  -1, 0xCE, 0xDE,  -1,   -1,  -1,   -1,   -1 } },
    { "DEX", { 0xCA, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "DEY", { 0x88, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "EOR", { -1, 0x49, 0x45, 0x55,  -1, 0x4D, 0x5D, 0x59,  -1, 0x41, 0x51,  -1 } },
    { "INC", { -1,  -1,  0xE6, 0xF6,  -1, 0xEE, 0xFE,  -1,   -1,  -1,   -1,   -1 } },
    { "INX", { 0xE8, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "INY", { 0xC8, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "JMP", { -1,  -1,   -1,   -1,   -1, 0x4C,  -1,   -1,  0x6C, -1,   -1,   -1 } },
    { "JSR", { -1,  -1,   -1,   -1,   -1, 0x20,  -1,   -1,   -1,  -1,   -1,   -1 } },
    { "LDA", { -1, 0xA9, 0xA5, 0xB5,  -1, 0xAD, 0xBD, 0xB9,  -1, 0xA1, 0xB1,  -1 } },
    { "LDX", { -1, 0xA2, 0xA6,  -1,  0xB6, 0xAE, -1,  0xBE,  -1,  -1,   -1,   -1 } },
    { "LDY", { -1, 0xA0, 0xA4, 0xB4,  -1, 0xAC, 0xBC,  -1,   -1,  -1,   -1,   -1 } },
    { "LSR", { 0x4A, -1, 0x46, 0x56,  -1, 0x4E, 0x5E,  -1,   -1,  -1,   -1,   -1 } },
    { "NOP", { 0xEA, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "ORA", { -1, 0x09, 0x05, 0x15,  -1, 0x0D, 0x1D, 0x19,  -1, 0x01, 0x11,  -1 } },
    { "PHA", { 0x48, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "PHP", { 0x08, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "PLA", { 0x68, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "PLP", { 0x28, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "ROL", { 0x2A, -1, 0x26, 0x36,  -1, 0x2E, 0x3E,  -1,   -1,  -1,   -1,   -1 } },
    { "ROR", { 0x6A, -1, 0x66, 0x76,  -1, 0x6E, 0x7E,  -1,   -1,  -1,   -1,   -1 } },
    { "RTI", { 0x40, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "RTS", { 0x60, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "SBC", { -1, 0xE9, 0xE5, 0xF5,  -1, 0xED, 0xFD, 0xF9,  -1, 0xE1, 0xF1,  -1 } },
    { "SEC", { 0x38, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "STA", { -1,  -1,  0x85, 0x95,  -1, 0x8D, 0x9D, 0x99,  -1, 0x81, 0x91,  -1 } },
    { "STX", { -1,  -1,  0x86,  -1,  0x96, 0x8E, -1,   -1,   -1,  -1,   -1,   -1 } },
    { "STY", { -1,  -1,  0x84, 0x94,  -1, 0x8C,  -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TAX", { 0xAA, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TAY", { 0xA8, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TSX", { 0xBA, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TXA", { 0x8A, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TXS", { 0x9A, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
    { "TYA", { 0x98, -1,  -1,   -1,   -1,  -1,   -1,   -1,   -1,  -1,   -1,   -1 } },
};
#define OP_COUNT (sizeof OPS / sizeof OPS[0])

typedef struct {
    struct { char name[NAME_LEN]; long value; } symbol[MAX_SYMBOLS];
    int      symbols;
    int      pass;          /* 1 finds the labels, 2 writes the bytes */
    int      line;
    const char *error;
    unsigned bank;
    unsigned pc;
    uint8_t *prg;
    size_t   prg_size;
} state_t;

static void fail(state_t *s, const char *why) { if (!s->error) s->error = why; }

static const char *skip_spaces(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }

static const char *read_name(const char *p, char *out) {
    int n = 0;
    while (isalnum((unsigned char)*p) || *p == '_') { if (n < NAME_LEN - 1) out[n++] = *p; p++; }
    out[n] = 0;
    return p;
}

static int find_symbol(const state_t *s, const char *name) {
    for (int i = 0; i < s->symbols; i++) if (!strcmp(s->symbol[i].name, name)) return i;
    return -1;
}

static void define(state_t *s, const char *name, long value) {
    int i = find_symbol(s, name);
    if (s->pass == 2) { if (i < 0 || s->symbol[i].value != value) fail(s, "label moved between passes"); return; }
    if (i >= 0) { fail(s, "name defined twice"); return; }
    if (s->symbols == MAX_SYMBOLS) { fail(s, "too many names"); return; }
    strcpy(s->symbol[s->symbols].name, name);
    s->symbol[s->symbols++].value = value;
}

/* term {(+|-) term}. *known is 0 while a name is still undefined in pass 1. */
static const char *read_value(state_t *s, const char *p, long *out, int *known) {
    char part = 0; long total = 0; int sign = 1;
    *known = 1;
    p = skip_spaces(p);
    if (*p == '<' || *p == '>') part = *p++;
    for (;;) {
        long v = 0; char *end;
        p = skip_spaces(p);
        if (*p == '$')                          { v = strtol(p + 1, &end, 16); p = end; }
        else if (isdigit((unsigned char)*p))    { v = strtol(p, &end, 10); p = end; }
        else if (isalpha((unsigned char)*p) || *p == '_') {
            char name[NAME_LEN]; p = read_name(p, name);
            int i = find_symbol(s, name);
            if (i >= 0) v = s->symbol[i].value;
            else { *known = 0; v = 0xFFFF; if (s->pass == 2) fail(s, "unknown name"); }
        } else { fail(s, "value expected"); break; }
        total += sign * v;
        p = skip_spaces(p);
        if (*p == '+') sign = 1; else if (*p == '-') sign = -1; else break;
        p++;
    }
    if (part == '<') total &= 0xFF;
    if (part == '>') total = (total >> 8) & 0xFF;
    *out = total;
    return p;
}

static void put(state_t *s, long value) {
    size_t at = (size_t)s->bank * BANK_SIZE + (s->pc - BANK_SIZE);
    if (s->pc < BANK_SIZE || s->pc > 0xFFFFu || at >= s->prg_size) { fail(s, "address outside the bank"); return; }
    if (value < -128 || value > 255) fail(s, "value does not fit in a byte");
    if (s->pass == 2) s->prg[at] = (uint8_t)value;
    s->pc++;
}

static int ends_with(const char *p, const char *what) {
    p = skip_spaces(p);
    size_t n = strlen(what);
    for (size_t i = 0; i < n; i++) if (toupper((unsigned char)p[i]) != what[i]) return 0;
    return *skip_spaces(p + n) == 0;
}

static void instruction(state_t *s, const char *name, const char *p) {
    size_t k = 0;
    while (k < OP_COUNT && strcmp(OPS[k].name, name)) k++;
    if (k == OP_COUNT) { fail(s, "unknown instruction"); return; }
    const short *op = OPS[k].op;
    enum mode m = IMP; long v = 0; int known = 1;

    p = skip_spaces(p);
    if (*p == '#') { m = IMM; p = read_value(s, p + 1, &v, &known); if (*skip_spaces(p)) fail(s, "text after the value"); }
    else if (*p == '(') {
        p = read_value(s, p + 1, &v, &known);
        if (ends_with(p, "),Y")) m = INDY; else if (ends_with(p, ",X)")) m = INDX; else if (ends_with(p, ")")) m = IND;
        else fail(s, "bad operand");
    } else if (*p) {
        p = read_value(s, p, &v, &known);
        int small = known && v >= 0 && v < 0x100;
        if (op[REL] >= 0) m = REL;
        else if (ends_with(p, ",X")) m = small && op[ZPX] >= 0 ? ZPX : ABSX;
        else if (ends_with(p, ",Y")) m = small && op[ZPY] >= 0 ? ZPY : ABSY;
        else if (*skip_spaces(p) == 0) m = small && op[ZP] >= 0 ? ZP : ABS;
        else fail(s, "bad operand");
    }
    if (op[m] < 0) { fail(s, "this instruction has no such form"); return; }

    long at = s->pc;
    put(s, op[m]);
    if (m == REL) {
        long d = v - (at + 2);
        if (s->pass == 1) d = 0;
        if (d < -128 || d > 127) { fail(s, "branch too far"); d = 0; }
        put(s, d & 0xFF);
    } else if (MODE_LEN[m] == 2) put(s, s->pass == 1 && !known ? 0 : v);
    else if (MODE_LEN[m] == 3) { put(s, v & 0xFF); put(s, (v >> 8) & 0xFF); }
}

static void directive(state_t *s, const char *p) {
    char name[NAME_LEN]; long v; int known;
    p = read_name(p, name);
    if (!strcmp(name, "byte")) {
        do { p = read_value(s, p, &v, &known); put(s, known ? v : 0); p = skip_spaces(p); } while (!s->error && *p++ == ',');
        return;
    }
    p = read_value(s, p, &v, &known);
    if (!known || *skip_spaces(p)) fail(s, "number expected");
    else if (!strcmp(name, "org")) s->pc = (unsigned)v;
    else if (!strcmp(name, "bank")) s->bank = (unsigned)v;
    else fail(s, "unknown directive");
}

static void statement(state_t *s, char *text) {
    char name[NAME_LEN];
    for (char *c = text; *c; c++) if (*c == ';') { *c = 0; break; }
    for (size_t n = strlen(text); n && isspace((unsigned char)text[n - 1]); ) text[--n] = 0;
    const char *p = skip_spaces(text);
    if (!*p) return;
    if (*p == '.') { directive(s, p + 1); return; }

    const char *q = skip_spaces(read_name(p, name));
    if (*q == ':') { define(s, name, s->pc); statement(s, (char *)(q + 1)); return; }
    if (*q == '=') {
        long v; int known; q = read_value(s, q + 1, &v, &known);
        if (!known || *skip_spaces(q)) fail(s, "constant must be known here"); else define(s, name, v);
        return;
    }
    for (char *c = name; *c; c++) *c = (char)toupper((unsigned char)*c);
    instruction(s, name, q);
}

int asm6502(const char *source, uint8_t *prg, size_t prg_size) {
    state_t *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->prg = prg; s->prg_size = prg_size;
    for (s->pass = 1; s->pass <= 2 && !s->error; s->pass++) {
        const char *p = source;
        s->line = 0; s->bank = 0; s->pc = BANK_SIZE;
        while (*p && !s->error) {
            char text[256]; size_t n = strcspn(p, "\n");
            s->line++;
            if (n >= sizeof text) { fail(s, "line too long"); break; }
            memcpy(text, p, n); text[n] = 0;
            statement(s, text);
            p += n + (p[n] == '\n');
        }
    }
    int ok = !s->error;
    if (!ok) fprintf(stderr, "INTERNAL: added code, line %d: %s\n", s->line, s->error);
    free(s);
    return ok;
}
