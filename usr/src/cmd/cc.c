#include "code.h"
#include <commands.h>
#include <string.h>

#define LOCALS 16

struct compiler {
    const char *p;
    struct image *out;
    struct word locals[LOCALS];
    int count, depth;
};

static void spaces(struct compiler *cc)
{
    for (;;) {
        if (*cc->p == ' ' || *cc->p == '\t' || *cc->p == '\n' || *cc->p == '\r') {
            cc->p++;
        } else if (cc->p[0] == '/' && cc->p[1] == '/') {
            while (*cc->p && *cc->p != '\n')
                cc->p++;
        } else {
            return;
        }
    }
}

static bool take(struct compiler *cc, int c)
{
    spaces(cc);
    if (*cc->p != c)
        return false;
    cc->p++;
    return true;
}

static struct word word(struct compiler *cc)
{
    spaces(cc);
    return identifier(&cc->p);
}

static int local(struct compiler *cc, struct word name)
{
    if (name.len)
        for (int i = 0; i < cc->count; i++) {
            struct word key = cc->locals[i];
            if (key.len == name.len && !memcmp(key.start, name.start, name.len))
                return -4 * (i + 1);
        }
    return 0;
}

static void bytes(struct image *out, const char *s, int n)
{
    for (int i = 0; i < n; i++)
        byte(out, s[i]);
}

#define emit(out, s) bytes(out, s, sizeof(s) - 1)

static void move(struct image *out, u8 opcode, u32 value)
{
    byte(out, opcode);
    imm32(out, value);
}

static int string_argument(struct compiler *cc, u8 register_operand, int terminator)
{
    struct image *out = cc->out;
    if (!take(cc, '(') || !take(cc, '"'))
        return -1;
    byte(out, 0xe9);                     /* jump over the literal data */
    int jump = out->len;
    imm32(out, 0);
    int start = out->len;
    while (*cc->p != '"') {
        int c = character(&cc->p);
        if (c <= 0)
            return -1;
        byte(out, c);
    }
    cc->p++;
    if (!take(cc, ')'))
        return -1;
    byte(out, terminator);
    int size = out->len - start;
    int end = out->len;
    out->len = jump;
    imm32(out, size);
    out->len = end;
    emit(out, "\x48\x8d");             /* lea register, [rip + displacement] */
    byte(out, register_operand);
    imm32(out, start - out->len - 4);
    return size;
}

static bool expression(struct compiler *cc, int precedence);

static bool atom(struct compiler *cc)
{
    struct image *out = cc->out;
    bool negative = take(cc, '-');
    spaces(cc);
    if (take(cc, '(')) {
        if (!expression(cc, 1) || !take(cc, ')'))
            return false;
    } else if (take(cc, '\'')) {
        int c = character(&cc->p);
        if (c < 0 || *cc->p != '\'')
            return false;
        cc->p++;
        move(out, 0xb8, c);             /* mov eax, character */
    } else {
        u64 val;
        if (number(&cc->p, &val)) {
            if (val > 0xffffffffu)
                return false;
            move(out, 0xb8, val);
        } else {
            struct word name = word(cc);
            if (same(name, "run")) {
                if (string_argument(cc, 0x3d, 0) < 0) /* rdi */
                    return false;
                move(out, 0xb8, SYS_RUN);
                emit(out, "\xcd\x80");
            } else {
                int offset = local(cc, name);
                if (!offset)
                    return false;
                emit(out, "\x8b\x45");   /* mov eax, [rbp + offset] */
                byte(out, offset);
            }
        }
    }
    if (negative)
        emit(out, "\xf7\xd8");           /* neg eax */
    return true;
}

static bool expression(struct compiler *cc, int precedence)
{
    if (++cc->depth > 32 || !atom(cc))
        return false;
    struct image *out = cc->out;
    for (;;) {
        spaces(cc);
        int op = *cc->p;
        int prec = op == '*' ? 2 : op == '+' || op == '-' ? 1 : 0;
        if (prec < precedence)
            break;
        cc->p++;
        byte(out, 0x50);                 /* push rax */
        if (!expression(cc, prec + 1))
            return false;
        emit(out, "\x89\xc1\x58");       /* mov ecx, eax; pop rax */
        if (op == '*')
            emit(out, "\x0f\xaf\xc1");   /* imul eax, ecx */
        else if (op == '+')
            emit(out, "\x01\xc8");       /* add eax, ecx */
        else
            emit(out, "\x29\xc8");       /* sub eax, ecx */
    }
    cc->depth--;
    return true;
}

static void write_stdout(struct image *out, int size)
{
    move(out, 0xb8, 1);                 /* mov eax, SYS_write */
    move(out, 0xbf, 1);                 /* mov edi, 1 */
    move(out, 0xba, size);              /* mov edx, size */
    emit(out, "\xcd\x80");
}

static bool statement(struct compiler *cc)
{
    struct image *out = cc->out;
    struct word name = word(cc);
    if (same(name, "return")) {
        if (!expression(cc, 1))
            return false;
        emit(out, "\xc9\xc3");           /* leave; ret */
    } else if (same(name, "putchar")) {
        if (!take(cc, '(') || !expression(cc, 1) || !take(cc, ')'))
            return false;
        emit(out, "\x50\x48\x89\xe6");   /* push rax; mov rsi, rsp */
        write_stdout(out, 1);
        byte(out, 0x58);                 /* pop rax */
    } else if (same(name, "puts")) {
        int size = string_argument(cc, 0x35, '\n'); /* rsi */
        if (size < 0)
            return false;
        write_stdout(out, size);
    } else {
        int offset;
        if (same(name, "int")) {
            name = word(cc);
            if (!name.len || local(cc, name) || cc->count == LOCALS)
                return false;
            cc->locals[cc->count++] = name;
            offset = -4 * cc->count;
            if (take(cc, ';'))
                return true;
        } else {
            offset = local(cc, name);
        }
        if (!offset || !take(cc, '=') || !expression(cc, 1))
            return false;
        emit(out, "\x89\x45");           /* mov [rbp + offset], eax */
        byte(out, offset);
    }
    return take(cc, ';');
}

static const char *generate(const char *source, struct image *out)
{
    struct compiler cc = { .p = source, .out = out };
    if (!same(word(&cc), "int") || !same(word(&cc), "main") || !take(&cc, '('))
        return "expected int main()";
    if (!take(&cc, ')') && (!same(word(&cc), "void") || !take(&cc, ')')))
        return "expected int main()";
    if (!take(&cc, '{'))
        return "expected {";

    emit(out, "\x55\x48\x89\xe5\x48\x83\xec"); /* push rbp; mov rbp, rsp; sub rsp, ... */
    byte(out, LOCALS * 4);
    while (!take(&cc, '}'))
        if (!statement(&cc))
            return "C syntax or unsupported statement";
    spaces(&cc);
    if (*cc.p)
        return "expected end of source";
    emit(out, "\x31\xc0\xc9\xc3");       /* xor eax, eax; leave; ret */
    return 0;
}

int compile(int argc, char **argv)
{
    return translate(argc, argv, generate);
}

int compile_file(const char *input, const char *output)
{
    return translate_file(input, output, generate);
}
