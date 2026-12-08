/* MP5: MIPS64 Release 6 assembly and machine-code generation.
   MP0: convert each 32-bit instruction to binary and hexadecimal.
   Educational memory layout: data starts at address 0; offsets are bytes.
   Every variable occupies eight bytes; strings include a terminating zero.
   Data must fit in the positive signed 16-bit offset range. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "mips.h"

#define MAX_LINES 4096
#define WIDTH 1024
#define MAX_VARS 256

static char reg[26][8];
static char data[MAX_LINES][WIDTH], code[MAX_LINES][WIDTH];
static uint32_t machine[MAX_LINES];
static int dataCount, codeCount, top, stringCount, enabled;
static int nextAddress, varCount;
static struct { char name[WIDTH]; int address; } vars[MAX_VARS];

/* Store a data directive or assembly instruction. */
static void addLine(char lines[][WIDTH], int *count, const char *line)
{
    if (*count >= MAX_LINES || strlen(line) >= WIDTH) {
        had_error = 1;
        return;
    }
    strcpy(lines[(*count)++], line);
}

/* Codebook: opcode(6), rs(5), rt(5), immediate(16). */
static uint32_t iType(unsigned op, unsigned rs, unsigned rt, int imm)
{
    return ((uint32_t)op << 26) | ((uint32_t)rs << 21) |
           ((uint32_t)rt << 16) | ((uint32_t)imm & 0xffffu);
}

/* Codebook: opcode=0, rs(5), rt(5), rd(5), sa(5), funct(6). */
static uint32_t rType(unsigned rs, unsigned rt, unsigned rd,
                      unsigned sa, unsigned funct)
{
    return ((uint32_t)rs << 21) | ((uint32_t)rt << 16) |
           ((uint32_t)rd << 11) | ((uint32_t)sa << 6) | funct;
}

/* Keep the assembly and its encoded word at the same array index. */
static void emit(const char *line, uint32_t word)
{
    if (codeCount >= MAX_LINES) { had_error = 1; return; }
    machine[codeCount] = word;
    addLine(code, &codeCount, line);
}

void mips_reset(void)
{
    for (int i = 0; i < 26; i++) sprintf(reg[i], "r%d", i);
    dataCount = codeCount = top = stringCount = 0;
    nextAddress = varCount = 0;
    enabled = 1;
}

int mips_enabled(void) { return enabled; }
void mips_pause(void) { enabled = 0; }
void mips_resume(void) { enabled = 1; }
int mips_alloc(void) { return enabled && top < 25 ? ++top : 0; }
void mips_free(int r) { if (r && r == top) top--; }
void mips_free_all(void) { top = 0; }

/* Align each doubleword to an eight-byte boundary. */
void mips_declare(const char *name)
{
    char line[WIDTH];
    int padding = (8 - nextAddress % 8) % 8;
    if (varCount >= MAX_VARS || strlen(name) > WIDTH - 40 ||
        nextAddress + padding + 8 > 32768) {
        had_error = 1; return;
    }
    for (int i = 0; i < padding; i++) addLine(data, &dataCount, ".byte 0");
    nextAddress += padding;
    strcpy(vars[varCount].name, name);
    vars[varCount++].address = nextAddress;
    sprintf(line, "v_%s: .dword 0", name);
    addLine(data, &dataCount, line);
    nextAddress += 8;
}

static int addressOf(const char *name)
{
    for (int i = 0; i < varCount; i++)
        if (my_strcmp(vars[i].name, name) == 0) return vars[i].address;
    had_error = 1;
    return 0;
}

void mips_load_imm(int r, long long value)
{
    char line[WIDTH];
    if (!r || !enabled) return;
    if (value >= -32768 && value <= 32767) {
        sprintf(line, "daddiu %s,r0,%lld", reg[r], value);
        emit(line, iType(0x19, 0, r, (int)value));
    } else {
        /* Build a 64-bit integer from four 16-bit pieces. */
        uint64_t bits = (uint64_t)value;
        unsigned part = (unsigned)(bits >> 48);
        sprintf(line, "ori %s,r0,%u", reg[r], part);
        emit(line, iType(0x0d, 0, r, part));
        for (int i = 32; i >= 0; i -= 16) {
            sprintf(line, "dsll %s,%s,16", reg[r], reg[r]);
            emit(line, rType(0, r, r, 16, 0x38));
            part = (unsigned)((bits >> i) & 65535u);
            sprintf(line, "ori %s,%s,%u", reg[r], reg[r], part);
            emit(line, iType(0x0d, r, r, part));
        }
    }
}

/* Store strings as bytes, including the terminating zero. This avoids
   ambiguity from assembler-specific string escape rules. */
void mips_load_str(int r, const char *s)
{
    char line[WIDTH];
    int address = nextAddress;
    size_t len = strlen(s);
    if (!r || !enabled) return;
    if (len >= (size_t)(32768 - nextAddress)) { had_error = 1; return; }
    stringCount++;
    for (size_t i = 0; i <= len; i++) {
        if (i == 0) sprintf(line, "_str%d: .byte %u", stringCount, (unsigned)(unsigned char)s[i]);
        else sprintf(line, ".byte %u", (unsigned)(unsigned char)s[i]);
        addLine(data, &dataCount, line);
    }
    nextAddress += (int)len + 1;
    mips_load_imm(r, address);
}

void mips_load_var(int r, const char *name)
{
    char line[WIDTH];
    if (!r || !enabled) return;
    int address = addressOf(name);
    sprintf(line, "ld %s,%d(r0)", reg[r], address);
    emit(line, iType(0x37, 0, r, address));
}

void mips_store_var(int r, const char *name)
{
    char line[WIDTH];
    if (!r || !enabled) return;
    int address = addressOf(name);
    sprintf(line, "sd %s,%d(r0)", reg[r], address);
    emit(line, iType(0x3f, 0, r, address));
}

/* MP5 arithmetic instructions. DMUL and DDIV use sa=2 in Release 6. */
void mips_binop(char op, int a, int b)
{
    char line[WIDTH];
    unsigned sa = 0, funct;
    const char *name;
    if (!enabled || !a || !b) return;
    switch (op) {
        case '+': name = "daddu"; funct = 0x2d; break;
        case '-': name = "dsubu"; funct = 0x2f; break;
        case '*': name = "dmul";  funct = 0x1c; sa = 2; break;
        case '/': name = "ddiv";  funct = 0x1e; sa = 2; break;
        default: had_error = 1; return;
    }
    sprintf(line, "%s %s,%s,%s", name, reg[a], reg[a], reg[b]);
    emit(line, rType(a, b, a, sa, funct));
}

/* MP0: print all 32 bits, including leading zeroes. */
static void printBinary(uint32_t word)
{
    for (int bit = 31; bit >= 0; bit--)
        printf("%u", (unsigned)((word >> bit) & 1u));
}

/* MP0: display the same unsigned 32-bit instruction in three bases.
   Decimal is the machine word, not the evaluated Bisdak value. */
void mips_machine_listing(void)
{
    printf("\n=== MACHINE CODE TRANSLATION ===\n\n");
    printf("%-34s%-13s%s\n", "Binary", "Hexadecimal", "Decimal");
    for (int i = 0; i < codeCount; i++) {
        printBinary(machine[i]);
        /* Eight hex digits; unsigned decimal preserves all 32 bits. */
        printf("  %08lX     %lu\n", (unsigned long)machine[i],
               (unsigned long)machine[i]);
    }
    printf("\n=== END OF TRANSLATION ===\n");
}

void mips_listing(void)
{
    printf(".data\n");
    for (int i = 0; i < dataCount; i++) printf("%s\n", data[i]);
    printf("\n.code\n");
    for (int i = 0; i < codeCount; i++) printf("%s\n", code[i]);
}
