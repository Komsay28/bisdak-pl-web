/* main.c - MP0 file loading, MP3 string functions, MP4 variable storage,
   interpreter evaluation, error handling and menu. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <io.h>
#define stdin_is_terminal() _isatty(_fileno(stdin))
#else
#include <unistd.h>
#define stdin_is_terminal() isatty(fileno(stdin))
#endif
#include "mips.h"


/* Provided by the generated scanner / parser */
struct yy_buffer_state;
extern struct yy_buffer_state *yy_scan_string(const char *str);
extern void yy_delete_buffer(struct yy_buffer_state *b);
extern int  yyparse(void);
extern int  yylineno;

int had_error = 0;
static char output[262144];
void print_output(const char *s) {
    if (strlen(s) >= sizeof output - strlen(output)) {
        had_error = 1;
        
        return;
    }
    my_strcat(output, s);
}

/* Interpreter: moved from interp.c. */
/* MP3: custom string functions. */
char *my_strcat(char *dest, const char *src)
{
    char *ptr = dest;
    while (*ptr != '\0') ptr++;
    while (*src != '\0') *ptr++ = *src++;
    *ptr = '\0';
    return dest;
}

int my_strcmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

/* Variable storage (formerly symtab.c). */
typedef struct {
    const char *name;
    VType       type;
    long long   num;     /* current value when type == T_NUMERO   */
    const char *str;     /* current value when type == T_KARAKTER */
} Symbol;

static Symbol table[256];
static int count = 0;
void interp_reset(void) { count = 0; }

static Symbol *findVariable(const char *name)
{
    int i;
    for (i = 0; i < count; i++)
        if (my_strcmp(table[i].name, name) == 0)
            return &table[i];
    return NULL;
}

static Symbol *addVariable(const char *name, VType type)
{
    Symbol *s;
    if (findVariable(name)) return NULL;
    if (count == 256) { had_error = 1;  return NULL; }
    s = &table[count++];
    s->name = name;
    s->type = type;
    s->num  = 0;
    s->str  = "";
    return s;
}

static int get_reg(int line)
{
    if (!mips_enabled()) return 0;
    int r = mips_alloc();
    if (r == 0)
        { had_error = 1;    }
    return r;
}

static Value make_value(VType t, long long n, const char *s, int reg)
{
    Value v;
    v.type = t;
    v.num  = n;
    v.str  = s;
    v.reg  = reg;
    return v;
}

Value interp_num(long long n, int line)
{
    int r = get_reg(line);
    mips_load_imm(r, n);
    return make_value(T_NUMERO, n, NULL, r);
}

Value interp_str(const char *s, int line)
{
    int r = get_reg(line);
    mips_load_str(r, s);
    return make_value(T_KARAKTER, 0, s, r);
}

Value interp_var(const char *name, int line)
{
    Symbol *sym = findVariable(name);
    int r = get_reg(line);

    if (!sym) {
        { had_error = 1;    }
        return make_value(T_ERROR, 0, NULL, r);
    }
    mips_load_var(r, name);
    return make_value(sym->type, sym->num, sym->str, r);
}

Value interp_binop(char op, Value a, Value b, int line)
{
    Value res = make_value(T_ERROR, 0, NULL, a.reg);

    if (a.type != T_ERROR && b.type != T_ERROR) {
        if (a.type == T_KARAKTER || b.type == T_KARAKTER) {
            { had_error = 1;    }
        } else {
            unsigned long long x = (unsigned long long)a.num;
            unsigned long long y = (unsigned long long)b.num;
            int ok = 1;
            long long r = 0;

            switch (op) {
                case '+': r = (long long)(x + y); break;
                case '-': r = (long long)(x - y); break;
                case '*': r = (long long)(x * y); break;
                case '/':
                    if (b.num == 0) {
                        { had_error = 1;    }
                        ok = 0;
                    } else if (b.num == -1) {
                        r = (long long)(0ULL - x);      /* avoids LLONG_MIN / -1 */
                    } else {
                        r = a.num / b.num;
                    }
                    break;
            }
            if (ok) {
                res.type = T_NUMERO;
                res.num  = r;
                mips_binop(op, a.reg, b.reg);
            }
        }
    }
    mips_free(b.reg);
    return res;
}

void interp_declare(VType type, const char *name, const Value *init, int line)
{
    Symbol *sym;

    if (findVariable(name)) {
        { had_error = 1;    }
        return;
    }
    sym = addVariable(name, type);
    if (!sym) return;
    mips_declare(name);

    if (!init) {
        int r = get_reg(line);
        if (type == T_NUMERO) mips_load_imm(r, 0);
        else mips_load_str(r, "");
        mips_store_var(r, name);
        mips_free(r);
    }
    if (init && init->type != T_ERROR) {
        if (init->type != type) {
            { had_error = 1;    }
        } else {
            sym->num = init->num;
            sym->str = init->str;
            mips_store_var(init->reg, name);
        }
    }
}

void interp_assign(const char *name, Value v, int line)
{
    Symbol *sym = findVariable(name);

    if (!sym) {
        { had_error = 1;    }
        return;
    }
    if (v.type == T_ERROR) return;

    if (v.type != sym->type) {
        { had_error = 1;    }
        return;
    }
    sym->num = v.num;
    sym->str = v.str;
    mips_store_var(v.reg, name);
}

void interp_print(Value v)
{
    char num[32];

    if (v.type == T_NUMERO) {
        snprintf(num, sizeof num, "%lld", v.num);
        print_output(num);
        print_output("\n");
    } else if (v.type == T_KARAKTER) {
        print_output(v.str ? v.str : "");
        print_output("\n");
    }
}

void interp_end_statement(void)
{
    mips_free_all();
    mips_resume();
}

static char  g_file[512] = "";
static char *g_src       = NULL;
static int   g_loaded    = 0;
static int   g_errors    = 0;

/* ------------------------------------------------------------ helpers */

static int read_line(char *buf, size_t size)
{
    size_t n;
    if (!fgets(buf, (int)size, stdin)) return 0;
    n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = '\0';
    return 1;
}

static void trim_path(char *s)
{
    size_t n = strlen(s);
    char *start = s;
    while (*start == ' ' || *start == '\t') start++;
    n = strlen(start);
    while (n > 0 && (start[n - 1] == ' ' || start[n - 1] == '\t')) start[--n] = '\0';
    if (n >= 2 && ((start[0] == '"' && start[n - 1] == '"') ||
                   (start[0] == '\'' && start[n - 1] == '\''))) {
        start[n - 1] = '\0';
        start++;
    }
    memmove(s, start, strlen(start) + 1);
}

/* MP0: read the file one character at a time. */
static char *read_file(const char *path)
{
    static char buffer[262144];
    FILE *file = fopen(path, "r");
    int ch, index = 0;
    if (file == NULL) return NULL;
    while ((ch = fgetc(file)) != EOF) {
        if (index == sizeof buffer - 1 || ch == 0) {
            fclose(file);
            printf("Invalid source or source limit exceeded.\n");
            return NULL;
        }
        buffer[index++] = (char)ch;
    }
    if (ferror(file)) { fclose(file); return NULL; }
    buffer[index] = '\0';
    fclose(file);
    return buffer;
}

static void wait_for_x(void)
{
    char line[256];
    for (;;) {
        char *p;
        printf("\nPress X to return to the main menu.\n> ");
        fflush(stdout);
        if (!read_line(line, sizeof line)) return;
        p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == 'x' || *p == 'X') return;
    }
}

static void banner(const char *title)
{
    printf("\n=== %s ===\n\n", title);
}

/* ------------------------------------------------------------ compile */

static int compile_source(const char *src)
{
    struct yy_buffer_state *buf;
    int rc;

    /* clear everything left over from the previous file */
    interp_reset();
    mips_reset();
    had_error = 0;
    output[0] = '\0';
    pool_reset();

    buf = yy_scan_string(src);
    yylineno = 1;
    rc = yyparse();
    yy_delete_buffer(buf);

    return had_error || rc != 0;
}

static void screen_compiled(void);
static void screen_mips(void);

static void load_file(const char *path)
{
    char *text = read_file(path);

    if (!text) {
        printf("\nCould not open '%s'. Check the file name and try again.\n", path);
        return;
    }
    g_src = text;
    strncpy(g_file, path, sizeof g_file - 1);
    g_file[sizeof g_file - 1] = '\0';
    g_loaded = 1;
    

    /* Parse once when loading; all screens use the same results. */
    g_errors = compile_source(g_src);
    printf("\nFile loaded: %s\n", g_file);
}

/* ------------------------------------------------------------ screens */

static void show_source(void)
{
    const char *p = g_src;
    int line = 1;

    printf("\n");
    while (*p) {
        const char *end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len > 0 && p[len - 1] == '\r') len--;
        printf("  %3d | %.*s\n", line++, (int)len, p);
        if (!end) break;
        p = end + 1;
    }
}

static void screen_compiled(void)
{
    if (!g_loaded) { printf("\nNo file loaded yet. Choose [L] first.\n"); return; }

    banner("BISDAK CODE");
    show_source();

    banner("COMPILED RESULT");
    printf("=== BOTTOM-UP PARSER ===\n");
    if (g_errors == 0) {
        printf("%s", output);
    } else {
        printf("Naay error bai!\n");
    }
    banner("END OF COMPILED RESULT");
}

static void screen_mips(void)
{
    if (!g_loaded) { printf("\nNo file loaded yet. Choose [L] first.\n"); return; }
    if (g_errors != 0) {
        printf("Naay error bai!\n");
        return;
    }
    banner("MIPS64 INSTRUCTIONS");
    mips_listing();
    banner("END OF MIPS64 INSTRUCTIONS");
}

/* Separate screens follow the CSC-112 example. */
static void screen_binary(void)
{
    if (!g_loaded) {
        printf("\nNo file loaded yet. Choose [L] first.\n");
        return;
    }
    if (g_errors) {
        printf("Naay error bai!\n");
        return;
    }
    mips_machine_listing();
}

static void screen_tutorial(void)
{
    banner("BISDAK TUTORIAL");
    printf("Write your program in a text file.\n");
    printf("Begin with sugod and end with human.\n");
    printf("Declare variables before statements.\n");
    printf("numero: integer; karakter: character or string.\n");
    printf("Arithmetic: + - * / and parentheses.\n");
    printf("ipakita(expression); displays a value.\n\n");
    printf("sugod {\n");
    printf("    numero a = 20;\n");
    printf("    numero b = 10;\n");
    printf("    karakter name = \"Leo\";\n");
    printf("    ipakita(name);\n");
    printf("    ipakita(a + b);\n");
    printf("} human\n");
    banner("END OF TUTORIAL");
}

static void print_menu(void)
{
    printf("\n========================================\n");
    printf("      BISDAK PROGRAMMING LANGUAGE\n");
    printf("========================================\n\n");
    printf("Parser: Bottom-Up Parsing (LALR)\n\n");
    printf("[T] Learn using a tutorial.\n");
    printf("[L] Load a file.\n");
    printf("[C] Show compiled result.\n");
    printf("[B] Show binary, hexadecimal and decimal translation.\n");
    printf("[M] Show MIPS64 instructions.\n");
    printf("[E] Exit program.\n\n");
    printf("Current file: %s\n", g_loaded ? g_file : "None");
    printf("Enter your choice: ");
    fflush(stdout);
}

/* ------------------------------------------------------------ main */

int main(int argc, char **argv)
{
    char line[600];

    /* CMD input redirection: bisdak.exe < samples\\valid.txt */
    if (argc == 1 && !stdin_is_terminal()) {
        static char source[262144];
        char chunk[1024];
        int errors;
        while (fgets(chunk, sizeof chunk, stdin)) {
            if (strlen(chunk) >= sizeof source - strlen(source)) {
                fprintf(stderr, "Naay error bai!\n"); return 1;
            }
            strcat(source, chunk);
        }
        errors = compile_source(source);
        if (errors) fprintf(stderr, "Naay error bai!\n");
        else { printf("=== COMPILED RESULT ===\n%s\n", output); mips_machine_listing(); printf("\n=== MIPS64 INSTRUCTIONS ===\n"); mips_listing(); }

        interp_reset();
        pool_reset();
        return errors ? 1 : 0;
    }

    if (argc > 1)
        load_file(argv[1]);

    for (;;) {
        char *p;
        print_menu();
        if (!read_line(line, sizeof line)) break;
        p = line;
        while (*p == ' ' || *p == '\t') p++;

        switch (toupper((unsigned char)*p)) {
            case 'T':
                screen_tutorial();
                wait_for_x();
                break;
            case 'C':
                screen_compiled();
                wait_for_x();
                break;
            case 'B':
                screen_binary();
                wait_for_x();
                break;
            case 'M':
                screen_mips();
                wait_for_x();
                break;
            case 'L':
                printf("\nEnter the file name (for example samples/sample1.txt): ");
                fflush(stdout);
                if (!read_line(line, sizeof line)) goto done;
                trim_path(line);
                if (line[0]) load_file(line);
                break;
            case 'E':
                goto done;
            default:
                printf("\nUnknown option. Please choose T, L, C, B, M or E.\n");
                break;
        }
    }
done:
    interp_reset();
    pool_reset();
    printf("\nGoodbye!\n");
    return 0;
}

/* Browser entry point: reuse the existing parser and translator. */
int bisdak_run(const char *source) {
    int errors = compile_source(source);
    if (errors) fprintf(stderr, "Naay error bai!\n");
    else {
        printf("=== COMPILED RESULT ===\n%s\n", output);
        mips_machine_listing();
        printf("\n=== MIPS64 INSTRUCTIONS ===\n");
        mips_listing();
    }
    fflush(stdout); fflush(stderr);
    return errors ? 1 : 0;
}
