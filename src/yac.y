%{
/* yac.y - Bisdak PL parser (syntax analysis phase). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mips.h"
#include <stdio.h>
extern int had_error;
void print_output(const char *s);

int  yylex(void);
void yyerror(const char *s);
extern int   yylineno;
extern char *yytext;
%}

%union {
    long long num;
    char     *str;
    VType     vtype;
    Value     val;
}

%token SUGOD
%token HUMAN
%token NUMERO
%token KARAKTER
%token IPAKITA
%token <str> ID
%token <num> NUM
%token <str> STR

%type <vtype> var_type
%type <val>   expression term factor

%start program

%%

program
    : main_method
    ;

main_method
    : SUGOD '{' var_list statement_list '}' HUMAN
    ;

/* ---------- declarations ---------- */

var_list
    : /* empty */
    | var_list var_initial
    ;

var_initial
    : var_type ID ';'
        {
            interp_declare($1, $2, NULL, yylineno);
            interp_end_statement();
        }
    | var_type ID '=' expression ';'
        {
            interp_declare($1, $2, &$4, yylineno);
            interp_end_statement();
        }
    | var_type error ';'
        {
            interp_end_statement();
            yyerrok;
        }
    ;

var_type
    : NUMERO    { $$ = T_NUMERO; }
    | KARAKTER  { $$ = T_KARAKTER; }
    ;

/* ---------- statements ---------- */

statement_list
    : /* empty */
    | statement_list statement
    ;

statement
    : output_statement
    | assignment_statement
    | error ';'
        {
            interp_end_statement();
            yyerrok;
        }
    ;

output_statement
    : IPAKITA '(' { mips_pause(); } expression ')' ';'
        {
            interp_print($4);
            mips_resume();            /* ipakita produces no MIPS64 code */
            interp_end_statement();
        }
    ;

assignment_statement
    : ID '=' expression ';'
        {
            interp_assign($1, $3, yylineno);
            interp_end_statement();
        }
    ;

/* ---------- arithmetic expressions ---------- */

expression
    : expression '+' term   { $$ = interp_binop('+', $1, $3, yylineno); }
    | expression '-' term   { $$ = interp_binop('-', $1, $3, yylineno); }
    | term                  { $$ = $1; }
    ;

term
    : term '*' factor       { $$ = interp_binop('*', $1, $3, yylineno); }
    | term '/' factor       { $$ = interp_binop('/', $1, $3, yylineno); }
    | factor                { $$ = $1; }
    ;

factor
    : '(' expression ')'    { $$ = $2; }
    | ID                    { $$ = interp_var($1, yylineno); }
    | NUM                   { $$ = interp_num($1, yylineno); }
    | STR                   { $$ = interp_str($1, yylineno); }
    ;

%%

void yyerror(const char *s)
{
    (void)s;
    had_error = 1;
}
