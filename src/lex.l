%{
/* lex.l - Bisdak PL scanner (lexical analysis phase) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <ctype.h>
#include "mips.h"
#include <stdio.h>
extern int had_error;
void print_output(const char *s);
#include "yac.tab.h"

/* Keep token strings alive until the next source file. */
/* Store token text until the next program is loaded. */
static char tokens[262144];
static size_t used = 0;
char *pool_strndup(const char *s, size_t n)
{
    char *p;
    if (n >= sizeof tokens - used) {
        had_error = 1;
        
        return "";
    }
    p = tokens + used;
    memcpy(p, s, n);
    p[n] = '\0';
    used += n + 1;
    return p;
}
char *pool_strdup(const char *s) { return pool_strndup(s, strlen(s)); }
void pool_reset(void) { used = 0; }

/* MP3: decimal conversion with a 64-bit range check. */
static long long my_atoi64(const char *str)
{
    long long result = 0;
    while (*str >= '0' && *str <= '9') {
        int digit = *str - '0';
        if (result > (LLONG_MAX - digit) / 10) {
            errno = ERANGE;
            return 0;
        }
        result = result * 10 + digit;
        str++;
    }
    return result;
}

static void bad_char(unsigned char c)
{
    if (isprint(c))
        { had_error = 1;    }
    else
        { had_error = 1;    }
}
%}

%option yylineno

%%

[ \t\r\n]+                      { /* whitespace is skipped; yylineno counts lines */ }

"sugod"                         { return SUGOD; }
"human"                         { return HUMAN; }
"numero"                        { return NUMERO; }
"karakter"                      { return KARAKTER; }
"ipakita"                       { return IPAKITA; }

[0-9]+[A-Za-z][A-Za-z0-9]*      {
        { had_error = 1;    }
    }

[0-9]+                          {
        errno = 0;
        yylval.num = my_atoi64(yytext);
        if (errno == ERANGE) {
            { had_error = 1;    }
        } else {
            return NUM;
        }
    }

[A-Za-z][A-Za-z0-9]*            { yylval.str = pool_strdup(yytext); return ID; }

\"[^"\n]*\"                     { yylval.str = pool_strndup(yytext + 1, (size_t)yyleng - 2); return STR; }
'[^'\n]*'                       { yylval.str = pool_strndup(yytext + 1, (size_t)yyleng - 2); return STR; }

\"[^"\n]*                       { { had_error = 1;    } }
'[^'\n]*                        { { had_error = 1;    } }

[-+*/(){};=]                    { return yytext[0]; }

[^ -~\t\r\n]+                   { { had_error = 1;    } }

.                               { bad_char((unsigned char)yytext[0]); }

%%

int yywrap(void) { return 1; }