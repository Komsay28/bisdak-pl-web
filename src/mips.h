/* mips.h - MIPS64 Release 6 code generation.
   Instructions are emitted as the parser reduces each rule, so no syntax
   tree is needed. Registers are handed out like a stack (r1, r2, ...). */
#ifndef MIPS_H
#define MIPS_H

/* Shared interpreter types and declarations. */
#include <stddef.h>

typedef enum {
    T_NUMERO,     /* 64-bit integer */
    T_KARAKTER,   /* character / string */
    T_ERROR       /* result of an expression that already reported an error */
} VType;

/* Result of evaluating an expression. 'reg' is the MIPS64 register
   that holds the value in the generated code (0 = none). */
typedef struct {
    VType       type;
    long long   num;
    const char *str;
    int         reg;
} Value;

char *my_strcat(char *dest, const char *src);
int my_strcmp(const char *a, const char *b);
void interp_reset(void);
char *pool_strdup(const char *s);
char *pool_strndup(const char *s, size_t n);
void pool_reset(void);


/* expression values */
Value interp_num(long long n, int line);
Value interp_str(const char *s, int line);
Value interp_var(const char *name, int line);
Value interp_binop(char op, Value a, Value b, int line);

/* statements */
void  interp_declare(VType type, const char *name, const Value *init, int line);
void  interp_assign(const char *name, Value v, int line);
void  interp_print(Value v);
void  interp_end_statement(void);


extern int had_error;
void print_output(const char *s);

void        mips_reset(void);

int         mips_alloc(void);               /* next free register, 0 if none */
void        mips_free(int reg);             /* release the top register      */
void        mips_free_all(void);            /* end of statement              */

void        mips_declare(const char *name);                 /* .data entry   */
void        mips_load_imm(int reg, long long v);            /* constant      */
void        mips_load_str(int reg, const char *s);          /* string label  */
void        mips_load_var(int reg, const char *name);       /* ld            */
void        mips_store_var(int reg, const char *name);      /* sd            */
void        mips_binop(char op, int ra, int rb);            /* ra = ra op rb */

/* Used by ipakita: translation is paused while evaluating its operand. */
void        mips_pause(void);
void        mips_resume(void);

int mips_enabled(void);
void mips_listing(void);             /* complete .data / .code text   */

void mips_machine_listing(void);

#endif
