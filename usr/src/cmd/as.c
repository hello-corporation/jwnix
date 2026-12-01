#include "code.h"
#include <commands.h>
#include <string.h>

struct label {
    struct word name;
    int address;
};

struct assembler {
    struct image *out;
    struct label labels[32];
    int count, pass;
};

static void spaces(const char **s)
{
    while (**s == ' ' || **s == '\t' || **s == '\r')
        (*s)++;
}

static bool take(const char **s, int c)
{
    spaces(s);
    if (**s != c)
        return false;
    (*s)++;
    return true;
}

static int address(struct assembler *as, struct word name)
{
    if (name.len)
        for (int i = 0; i < as->count; i++) {
            struct word key = as->labels[i].name;
            if (key.len == name.len && !memcmp(key.start, name.start, name.len))
                return as->labels[i].address;
        }
    return -1;
}

static int target(struct assembler *as, const char **s)
{
    spaces(s);
    struct word name = identifier(s);
    if (!name.len)
        return -1;
    return as->pass ? address(as, name) : 0;
}

/* A register is its 3-bit code, plus 8 for the 64-bit spelling. */
static int reg(const char **s)
{
    static const char names[] = "axcxdxbxspbpsidi";
    const char *p = *s;
    spaces(&p);
    struct word name = identifier(&p);
    if (name.len != 3 || (name.start[0] != 'r' && name.start[0] != 'e'))
        return -1;
    for (int i = 0; i < 8; i++) {
        if (!memcmp(name.start + 1, names + 2 * i, 2)) {
            *s = p;
            return i + (name.start[0] == 'r' ? 8 : 0);
        }
    }
    return -1;
}

static bool immediate(const char **s, u64 *val)
{
    bool negative = take(s, '-');
    if (!number(s, val))
        return false;
    if (negative)
        *val = -*val;
    return true;
}

static bool data(struct image *out, const char **s)
{
    do {
        if (take(s, '"')) {
            while (**s != '"') {
                int c = character(s);
                if (c < 0)
                    return false;
                byte(out, c);
            }
            (*s)++;
        } else {
            u64 val;
            if (!immediate(s, &val) || val > 255)
                return false;
            byte(out, val);
        }
    } while (take(s, ','));
    return true;
}

static bool instruction(struct assembler *as, struct word op, const char **s)
{
    static const struct {
        char name[5];
        u8 opcode, group;
    } alu[] = {
        { "mov", 0x89, 0 }, { "add", 0x01, 0 }, { "sub", 0x29, 5 },
        { "xor", 0x31, 6 }, { "cmp", 0x39, 7 }
    };
    struct image *out = as->out;

    if (same(op, "db"))
        return data(out, s);
    if (same(op, "ret") || same(op, "nop")) {
        byte(out, same(op, "ret") ? 0xc3 : 0x90);
        return true;
    }
    if (same(op, "int")) {
        u64 val;
        if (!immediate(s, &val) || val > 255)
            return false;
        byte(out, 0xcd);
        byte(out, val);
        return true;
    }
    if (same(op, "jmp") || same(op, "call") || same(op, "jz") || same(op, "jnz")) {
        int dst = target(as, s);
        if (dst < 0)
            return false;
        if (same(op, "jz") || same(op, "jnz")) {
            byte(out, 0x0f);
            byte(out, same(op, "jz") ? 0x84 : 0x85);
        } else {
            byte(out, same(op, "jmp") ? 0xe9 : 0xe8);
        }
        imm32(out, dst - out->len - 4);
        return true;
    }

    int dst = reg(s);
    if (dst < 0)
        return false;
    bool wide = dst >= 8;
    dst &= 7;
    if (same(op, "push") || same(op, "pop")) {
        if (!wide)
            return false;
        byte(out, (same(op, "push") ? 0x50 : 0x58) + dst);
        return true;
    }
    if (!take(s, ','))
        return false;
    if (same(op, "lea")) {
        int label = target(as, s);
        if (!wide || label < 0)
            return false;
        byte(out, 0x48);
        byte(out, 0x8d);
        byte(out, 5 | (dst << 3));
        imm32(out, label - out->len - 4);
        return true;
    }
    for (size_t i = 0; i < sizeof alu / sizeof alu[0]; i++) {
        if (!same(op, alu[i].name))
            continue;
        if (wide)
            byte(out, 0x48);
        int src = reg(s);
        if (src >= 0) {
            if ((src >= 8) != wide)
                return false;
            byte(out, alu[i].opcode);
            byte(out, 0xc0 | ((src & 7) << 3) | dst);
            return true;
        }
        u64 val;
        if (!immediate(s, &val))
            return false;
        if (i == 0) {
            byte(out, 0xb8 + dst);
        } else {
            if (wide && (u64)(int)val != val)
                return false;
            byte(out, 0x81);
            byte(out, 0xc0 | (alu[i].group << 3) | dst);
        }
        if (!wide && val != (u32)val && val != (u64)(int)val)
            return false;
        imm32(out, val);
        if (wide && i == 0)
            imm32(out, val >> 32);
        return true;
    }
    return false;
}

static const char *generate(const char *source, struct image *out)
{
    struct assembler as = { .out = out };
    for (as.pass = 0; as.pass < 2; as.pass++) {
        const char *p = source;
        out->len = AOUT_HEADER;
        while (*p) {
            spaces(&p);
            struct word op = identifier(&p);
            if (op.len && take(&p, ':')) {
                if (!as.pass) {
                    if (as.count == (int)(sizeof as.labels / sizeof as.labels[0]) ||
                        address(&as, op) >= 0)
                        return "too many labels or duplicate label";
                    as.labels[as.count++] = (struct label){ op, out->len };
                }
                spaces(&p);
                op = identifier(&p);
            }
            if (op.len && !instruction(&as, op, &p))
                return "bad instruction or unknown label";
            spaces(&p);
            if (*p == ';')
                while (*p && *p != '\n')
                    p++;
            if (*p && *p++ != '\n')
                return "expected end of line";
        }
    }
    return out->len == AOUT_HEADER ? "empty program" : 0;
}

int assemble(int argc, char **argv)
{
    return translate(argc, argv, generate);
}
