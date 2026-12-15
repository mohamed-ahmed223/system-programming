/*
 * System Programming Project - Compiler Phase 2: Syntax Analysis (Parser)
 *
 * Input : source text -> token stream (small built-in lexer, Phase 1 stand-in)
 * Output: ACCEPTED / REJECTED + the Left-Most Derivation (LMD) of the input.
 *
 * Method: recursive descent. Every function handles ONE non-terminal and,
 * before doing anything else, records the production it chooses. Because the
 * parser always works on the left-most non-terminal first, the recorded
 * sequence of productions IS the Left-Most Derivation.
 *
 * Grammar (see README.md for the documented version):
 *
 *   Program    -> StmtList
 *   StmtList   -> Stmt StmtList | eps
 *   Stmt       -> Decl | Assign | ForStmt
 *   Decl       -> Type id InitOpt ;
 *   Type       -> int | float
 *   InitOpt    -> = Expr | eps
 *   Assign     -> id = Expr ;
 *   ForStmt    -> for ( ForInit ; Cond ; ForUpdate ) { StmtList }
 *   ForInit    -> id = Expr
 *   Cond       -> Expr RelOp Expr
 *   ForUpdate  -> id = Expr
 *   RelOp      -> < | > | <= | >= | == | !=
 *   Expr       -> Term ExprP
 *   ExprP      -> + Term ExprP | - Term ExprP | eps
 *   Term       -> Factor TermP
 *   TermP      -> * Factor TermP | / Factor TermP | eps
 *   Factor     -> ( Expr ) | id | num
 *
 * Build: gcc -Wall -o parser parser.c
 * Run  : ./parser input.txt        (or ./parser  to use the built-in sample)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_TOKENS 1024
#define MAX_FORM   512
#define SYM_LEN    16

/* ------------------------------------------------------------------ */
/* Tokens                                                              */
/* ------------------------------------------------------------------ */
typedef enum {
    T_INT, T_FLOAT, T_FOR, T_ID, T_NUM,
    T_ASSIGN, T_PLUS, T_MINUS, T_MUL, T_DIV,
    T_LT, T_GT, T_LE, T_GE, T_EQ, T_NE,
    T_LP, T_RP, T_LB, T_RB, T_SEMI,
    T_EOF, T_ERR
} TokType;

/* Same order as TokType. These are also the terminal symbols of the CFG. */
static const char *TOK_NAME[] = {
    "int", "float", "for", "id", "num",
    "=", "+", "-", "*", "/",
    "<", ">", "<=", ">=", "==", "!=",
    "(", ")", "{", "}", ";",
    "$", "?"
};

typedef struct {
    TokType type;
    char    lexeme[64];
    int     line, col;
} Token;

static Token toks[MAX_TOKENS];
static int   ntoks = 0;
static int   cur   = 0;          /* index of the look-ahead token */

/* ------------------------------------------------------------------ */
/* Lexer (just enough to feed the parser)                              */
/* ------------------------------------------------------------------ */
static void add_token(TokType t, const char *lex, int line, int col)
{
    if (ntoks >= MAX_TOKENS) { fprintf(stderr, "Too many tokens\n"); exit(2); }
    toks[ntoks].type = t;
    strncpy(toks[ntoks].lexeme, lex, sizeof toks[ntoks].lexeme - 1);
    toks[ntoks].lexeme[sizeof toks[ntoks].lexeme - 1] = '\0';
    toks[ntoks].line = line;
    toks[ntoks].col  = col;
    ntoks++;
}

static void lex(const char *s)
{
    int line = 1, col = 1;
    while (*s) {
        if (*s == '\n') { line++; col = 1; s++; continue; }
        if (isspace((unsigned char)*s)) { col++; s++; continue; }

        int  startcol = col;
        char buf[64]; int n = 0;

        if (isalpha((unsigned char)*s) || *s == '_') {
            while ((isalnum((unsigned char)*s) || *s == '_') && n < 63) { buf[n++] = *s++; col++; }
            buf[n] = '\0';
            TokType t = T_ID;
            if      (!strcmp(buf, "int"))   t = T_INT;
            else if (!strcmp(buf, "float")) t = T_FLOAT;
            else if (!strcmp(buf, "for"))   t = T_FOR;
            add_token(t, buf, line, startcol);
        } else if (isdigit((unsigned char)*s)) {
            while (isdigit((unsigned char)*s) && n < 63) { buf[n++] = *s++; col++; }
            if (*s == '.' && isdigit((unsigned char)s[1])) {
                buf[n++] = *s++; col++;
                while (isdigit((unsigned char)*s) && n < 63) { buf[n++] = *s++; col++; }
            }
            buf[n] = '\0';
            add_token(T_NUM, buf, line, startcol);
        } else {
            char c = *s, d = s[1];
            TokType t = T_ERR; int len = 1;
            switch (c) {
                case '+': t = T_PLUS;  break;
                case '-': t = T_MINUS; break;
                case '*': t = T_MUL;   break;
                case '/': t = T_DIV;   break;
                case '(': t = T_LP;    break;
                case ')': t = T_RP;    break;
                case '{': t = T_LB;    break;
                case '}': t = T_RB;    break;
                case ';': t = T_SEMI;  break;
                case '=': if (d == '=') { t = T_EQ; len = 2; } else t = T_ASSIGN; break;
                case '<': if (d == '=') { t = T_LE; len = 2; } else t = T_LT;     break;
                case '>': if (d == '=') { t = T_GE; len = 2; } else t = T_GT;     break;
                case '!': if (d == '=') { t = T_NE; len = 2; }                    break;
            }
            strncpy(buf, s, len); buf[len] = '\0';
            add_token(t, buf, line, startcol);
            s += len; col += len;
        }
    }
    add_token(T_EOF, "$", line, col);
}

/* ------------------------------------------------------------------ */
/* Sentential form + Left-Most Derivation recording                    */
/* ------------------------------------------------------------------ */
/*
 * form[0..form_len-1] is the current sentential form.
 * form[0..matched-1]  are terminals already matched with the input,
 * so form[matched] is always the LEFT-MOST non-terminal -> LMD.
 */
static char form[MAX_FORM][SYM_LEN];
static int  form_len = 0;
static int  matched  = 0;
static int  step     = 0;

static void print_form(void)
{
    if (form_len == 0) { printf("(empty)\n"); return; }
    for (int i = 0; i < form_len; i++) printf("%s ", form[i]);
    printf("\n");
}

/* Apply production  lhs -> rhs  to the left-most non-terminal and print it. */
static void prod(const char *lhs, const char *rhs)
{
    char  buf[128];
    char *sym[16];
    int   n = 0;

    if (strcmp(form[matched], lhs) != 0) {
        fprintf(stderr, "internal error: expected %s at left-most position\n", lhs);
        exit(2);
    }
    strcpy(buf, rhs);
    if (strcmp(rhs, "eps") != 0)
        for (char *p = strtok(buf, " "); p; p = strtok(NULL, " ")) sym[n++] = p;

    if (form_len - 1 + n > MAX_FORM) { fprintf(stderr, "Sentential form too long\n"); exit(2); }

    int tail = form_len - (matched + 1);
    memmove(form[matched + n], form[matched + 1], (size_t)tail * SYM_LEN);
    for (int i = 0; i < n; i++) strcpy(form[matched + i], sym[i]);
    form_len += n - 1;

    printf("%3d. %s -> %s\n       => ", ++step, lhs, rhs);
    print_form();
}

/* ------------------------------------------------------------------ */
/* Error reporting                                                     */
/* ------------------------------------------------------------------ */
static void syntax_error(const char *expected)
{
    Token *t = &toks[cur];
    printf("\nSYNTAX ERROR at line %d, column %d: ", t->line, t->col);
    if      (t->type == T_EOF) printf("unexpected end of input");
    else if (t->type == T_ERR) printf("invalid character '%s'", t->lexeme);
    else                       printf("unexpected token '%s'", t->lexeme);
    printf(", expected %s\n", expected);
    printf("Derivation stopped at: ");
    print_form();
    printf("\nRESULT: REJECTED - the token stream is NOT syntactically legal.\n");
    exit(1);
}

static TokType look(void) { return toks[cur].type; }

/* Match a terminal: consume the token and move the "matched" marker. */
static void expect(TokType t)
{
    if (look() != t) {
        char msg[32];
        snprintf(msg, sizeof msg, "'%s'", TOK_NAME[t]);
        syntax_error(msg);
    }
    cur++;
    matched++;
}

/* ------------------------------------------------------------------ */
/* One function per non-terminal                                       */
/* ------------------------------------------------------------------ */
static void Stmt(void);
static void StmtList(void);
static void Expr(void);

static void Type(void)
{
    if (look() == T_INT)        { prod("Type", "int");   expect(T_INT); }
    else if (look() == T_FLOAT) { prod("Type", "float"); expect(T_FLOAT); }
    else syntax_error("'int' or 'float'");
}

static void InitOpt(void)
{
    if (look() == T_ASSIGN) { prod("InitOpt", "= Expr"); expect(T_ASSIGN); Expr(); }
    else                      prod("InitOpt", "eps");
}

static void Decl(void)
{
    prod("Decl", "Type id InitOpt ;");
    Type(); expect(T_ID); InitOpt(); expect(T_SEMI);
}

static void Assign(void)
{
    prod("Assign", "id = Expr ;");
    expect(T_ID); expect(T_ASSIGN); Expr(); expect(T_SEMI);
}

static void ForInit(void)
{
    prod("ForInit", "id = Expr");
    expect(T_ID); expect(T_ASSIGN); Expr();
}

static void ForUpdate(void)
{
    prod("ForUpdate", "id = Expr");
    expect(T_ID); expect(T_ASSIGN); Expr();
}

static void RelOp(void)
{
    switch (look()) {
        case T_LT: prod("RelOp", "<");  break;
        case T_GT: prod("RelOp", ">");  break;
        case T_LE: prod("RelOp", "<="); break;
        case T_GE: prod("RelOp", ">="); break;
        case T_EQ: prod("RelOp", "=="); break;
        case T_NE: prod("RelOp", "!="); break;
        default: syntax_error("a relational operator (< > <= >= == !=)");
    }
    expect(look());
}

static void Cond(void)
{
    prod("Cond", "Expr RelOp Expr");
    Expr(); RelOp(); Expr();
}

static void ForStmt(void)
{
    prod("ForStmt", "for ( ForInit ; Cond ; ForUpdate ) { StmtList }");
    expect(T_FOR); expect(T_LP);
    ForInit();   expect(T_SEMI);
    Cond();      expect(T_SEMI);
    ForUpdate(); expect(T_RP);
    expect(T_LB); StmtList(); expect(T_RB);
}

static void Factor(void)
{
    if (look() == T_LP)       { prod("Factor", "( Expr )"); expect(T_LP); Expr(); expect(T_RP); }
    else if (look() == T_ID)  { prod("Factor", "id");  expect(T_ID); }
    else if (look() == T_NUM) { prod("Factor", "num"); expect(T_NUM); }
    else syntax_error("an identifier, a number or '('");
}

static void TermP(void)
{
    if (look() == T_MUL)      { prod("TermP", "* Factor TermP"); expect(T_MUL); Factor(); TermP(); }
    else if (look() == T_DIV) { prod("TermP", "/ Factor TermP"); expect(T_DIV); Factor(); TermP(); }
    else                        prod("TermP", "eps");
}

static void Term(void)
{
    prod("Term", "Factor TermP");
    Factor(); TermP();
}

static void ExprP(void)
{
    if (look() == T_PLUS)       { prod("ExprP", "+ Term ExprP"); expect(T_PLUS);  Term(); ExprP(); }
    else if (look() == T_MINUS) { prod("ExprP", "- Term ExprP"); expect(T_MINUS); Term(); ExprP(); }
    else                          prod("ExprP", "eps");
}

static void Expr(void)
{
    prod("Expr", "Term ExprP");
    Term(); ExprP();
}

static void Stmt(void)
{
    switch (look()) {
        case T_INT: case T_FLOAT: prod("Stmt", "Decl");    Decl();    break;
        case T_ID:                prod("Stmt", "Assign");  Assign();  break;
        case T_FOR:               prod("Stmt", "ForStmt"); ForStmt(); break;
        default: syntax_error("a statement (declaration, assignment or 'for')");
    }
}

static void StmtList(void)
{
    TokType t = look();
    if (t == T_INT || t == T_FLOAT || t == T_ID || t == T_FOR) {
        prod("StmtList", "Stmt StmtList");
        Stmt();
        StmtList();
    } else {
        prod("StmtList", "eps");
    }
}

static void Program(void)
{
    prod("Program", "StmtList");
    StmtList();
    if (look() != T_EOF) syntax_error("a statement or end of input");
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */
static const char *SAMPLE =
    "int x = 5;\n"
    "float y;\n"
    "y = x * 2 + (3 - 1);\n"
    "for (i = 0; i < 10; i = i + 1) {\n"
    "    x = x + i;\n"
    "}\n";

int main(int argc, char **argv)
{
    static char src[8192];

    if (argc > 1) {
        FILE *f = fopen(argv[1], "r");
        if (!f) { perror(argv[1]); return 2; }
        size_t n = fread(src, 1, sizeof src - 1, f);
        src[n] = '\0';
        fclose(f);
    } else {
        strcpy(src, SAMPLE);
    }

    printf("=== SOURCE ===\n%s\n", src);

    lex(src);

    printf("=== TOKEN STREAM ===\n");
    for (int i = 0; i < ntoks; i++)
        printf("<%s, \"%s\"> (%d:%d)\n", TOK_NAME[toks[i].type], toks[i].lexeme,
               toks[i].line, toks[i].col);

    printf("\n=== LEFT-MOST DERIVATION ===\n");
    strcpy(form[0], "Program");
    form_len = 1;
    printf("  0. start\n       => "); print_form();

    Program();

    printf("\nRESULT: ACCEPTED - the token stream is syntactically legal (%d derivation steps).\n", step);
    return 0;
}
