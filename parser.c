/*
 * System Programming Project - Compiler Phase 2: Syntax Analysis
 * Supports:
 *   LMD - Left-Most Derivation
 *   RMD - Right-Most Derivation\n *   LL  - LL(1) predictive parsing\n *   LR  - SLR(1) bottom-up parsing
 *
 * Both derivations use the same recursive-descent syntax recognizer.
 * The parser records a parse tree during recognition. LMD is recorded
 * directly while parsing; RMD is generated from that tree by repeatedly
 * expanding the rightmost non-terminal.
 *
 * Build: gcc -Wall -Wextra -o parser.exe parser.c
 * Run:
 *   parser.exe
 *   parser.exe input.c
 *   parser.exe input.c --method lmd
 *   parser.exe input.c --method rmd
 *   parser.exe input.c --method both\n *   parser.exe input.c --method ll\n *   parser.exe input.c --method lr
 */


//  1.  Program  → StmtList 
// 2.  StmtList → Stmt StmtList
// 3.  StmtList → ε

// 4.  Stmt → Decl
// 5.  Stmt → Assign
// 6.  Stmt → ForStmt

// 7.  Decl → Type id InitOpt ;

// 8.  Type → int
// 9.  Type → float

// 10. InitOpt → = Expr
// 11. InitOpt → ε

// 12. Assign → id = Expr ;

// 13. ForStmt → for ( ForInit ; Cond ; ForUpdate ) { StmtList }

// 14. ForInit → id = Expr

// 15. ForUpdate → id = Expr

// 16. Cond → Expr RelOp Expr

// 17. RelOp → <
// 18. RelOp → >
// 19. RelOp → <=
// 20. RelOp → >=
// 21. RelOp → ==
// 22. RelOp → !=

// 23. Expr → Term ExprP

// 24. ExprP → + Term ExprP
// 25. ExprP → - Term ExprP
// 26. ExprP → ε

// 27. Term → Factor TermP

// 28. TermP → * Factor TermP
// 29. TermP → / Factor TermP
// 30. TermP → ε

// 31. Factor → ( Expr )
// 32. Factor → id
// 33. Factor → num
// ==============================================

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_TOKENS 1024
#define MAX_FORM 512
#define SYM_LEN 16
#define MAX_TREE_NODES 8192
#define MAX_CHILDREN 16

/* ------------------------------ TOKENS ------------------------------ */

typedef enum {
    T_INT, T_FLOAT, T_FOR, T_ID, T_NUM,
    T_ASSIGN, T_PLUS, T_MINUS, T_MUL, T_DIV,
    T_LT, T_GT, T_LE, T_GE, T_EQ, T_NE,
    T_LP, T_RP, T_LB, T_RB, T_SEMI,
    T_EOF, T_ERR
} TokType;

static const char *TOK_NAME[] = {
    "int", "float", "for", "id", "num",
    "=", "+", "-", "*", "/",
    "<", ">", "<=", ">=", "==", "!=",
    "(", ")", "{", "}", ";", "$", "?"
};

typedef struct {
    TokType type;
    char lexeme[64];
    int line, col;
} Token;

static Token toks[MAX_TOKENS];
static int ntoks = 0;
static int cur = 0;

/* ------------------------------- LEXER ------------------------------ */

static void add_token(TokType type, const char *lexeme, int line, int col)
{
    if (ntoks >= MAX_TOKENS) {
        fprintf(stderr, "Too many tokens.\n");
        exit(2);
    }

    toks[ntoks].type = type;
    snprintf(toks[ntoks].lexeme, sizeof toks[ntoks].lexeme, "%s", lexeme);
    toks[ntoks].line = line;
    toks[ntoks].col = col;
    ntoks++;
}

static void lex(const char *source)
{
    int line = 1, col = 1;

    while (*source) {
        if (*source == '\n') {
            line++;
            col = 1;
            source++;
            continue;
        }

        if (isspace((unsigned char)*source)) {
            col++;
            source++;
            continue;
        }

        int startcol = col;
        char buf[64];
        int n = 0;

        if (isalpha((unsigned char)*source) || *source == '_') {
            while ((isalnum((unsigned char)*source) || *source == '_') && n < 63) {
                buf[n++] = *source++;
                col++;
            }

            buf[n] = '\0';

            TokType type = T_ID;
            if (strcmp(buf, "int") == 0) type = T_INT;
            else if (strcmp(buf, "float") == 0) type = T_FLOAT;
            else if (strcmp(buf, "for") == 0) type = T_FOR;

            add_token(type, buf, line, startcol);
        }
        else if (isdigit((unsigned char)*source)) {
            while (isdigit((unsigned char)*source) && n < 63) {
                buf[n++] = *source++;
                col++;
            }

            if (*source == '.' && isdigit((unsigned char)source[1]) && n < 62) {
                buf[n++] = *source++;
                col++;

                while (isdigit((unsigned char)*source) && n < 63) {
                    buf[n++] = *source++;
                    col++;
                }
            }

            buf[n] = '\0';
            add_token(T_NUM, buf, line, startcol);
        }
        else {
            char c = *source;
            char d = source[1];
            TokType type = T_ERR;
            int len = 1;

            switch (c) {
                case '+': type = T_PLUS; break;
                case '-': type = T_MINUS; break;
                case '*': type = T_MUL; break;
                case '/': type = T_DIV; break;
                case '(': type = T_LP; break;
                case ')': type = T_RP; break;
                case '{': type = T_LB; break;
                case '}': type = T_RB; break;
                case ';': type = T_SEMI; break;
                case '=':
                    if (d == '=') { type = T_EQ; len = 2; }
                    else type = T_ASSIGN;
                    break;
                case '<':
                    if (d == '=') { type = T_LE; len = 2; }
                    else type = T_LT;
                    break;
                case '>':
                    if (d == '=') { type = T_GE; len = 2; }
                    else type = T_GT;
                    break;
                case '!':
                    if (d == '=') { type = T_NE; len = 2; }
                    break;
                default:
                    type = T_ERR;
                    break;
            }

            memcpy(buf, source, (size_t)len);
            buf[len] = '\0';
            add_token(type, buf, line, startcol);
            source += len;
            col += len;
        }
    }

    add_token(T_EOF, "$", line, col);
}

/* ----------------------- SENTENTIAL FORM: LMD ---------------------- */

static char form[MAX_FORM][SYM_LEN];
static int form_len = 0;
static int matched = 0;
static int lmd_steps = 0;
static const char *selected_method = "both";

static void print_lmd_form(void)
{
    if (form_len == 0) {
        printf("(empty)\n");
        return;
    }

    for (int i = 0; i < form_len; i++)
        printf("%s ", form[i]);

    printf("\n");
}

/* --------------------------- PARSE TREE ----------------------------- */

typedef struct {
    char symbol[SYM_LEN];
    char production[128];
    int children[MAX_CHILDREN];
    int child_count;
    int expanded;
} TreeNode;

static TreeNode tree[MAX_TREE_NODES];
static int tree_count = 0;
static int tree_root = -1;

/*
 * The parser is recursive descent, so it requests productions in
 * left-to-right order. This stack tracks which parse-tree non-terminal
 * is expected next and attaches each chosen production to that node.
 */
static int pending[MAX_TREE_NODES];
static int pending_top = -1;

static int is_nonterminal(const char *symbol)
{
    static const char *names[] = {
        "Program", "StmtList", "Stmt", "Decl", "Type", "InitOpt",
        "Assign", "ForStmt", "ForInit", "Cond", "ForUpdate",
        "RelOp", "Expr", "ExprP", "Term", "TermP", "Factor"
    };

    size_t count = sizeof names / sizeof names[0];

    for (size_t i = 0; i < count; i++) {
        if (strcmp(symbol, names[i]) == 0)
            return 1;
    }

    return 0;
}

static int create_node(const char *symbol)
{
    if (tree_count >= MAX_TREE_NODES) {
        fprintf(stderr, "Parse tree is too large.\n");
        exit(2);
    }

    int index = tree_count++;
    memset(&tree[index], 0, sizeof tree[index]);
    snprintf(tree[index].symbol, sizeof tree[index].symbol, "%s", symbol);
    return index;
}

static void initialize_parse_tree(void)
{
    tree_count = 0;
    pending_top = -1;

    tree_root = create_node("Program");
    pending[++pending_top] = tree_root;
}

/* Record one production in the parse tree. */
static void record_tree_production(const char *lhs, const char *rhs)
{
    if (pending_top < 0) {
        fprintf(stderr, "Internal parse-tree error: no pending non-terminal.\n");
        exit(2);
    }

    int parent = pending[pending_top--];

    if (strcmp(tree[parent].symbol, lhs) != 0) {
        fprintf(stderr, "Internal parse-tree error: expected %s, got %s.\n",
                tree[parent].symbol, lhs);
        exit(2);
    }

    tree[parent].expanded = 1;
    snprintf(tree[parent].production, sizeof tree[parent].production, "%s", rhs);

    if (strcmp(rhs, "eps") == 0)
        return;

    char buffer[128];
    char *symbols[MAX_CHILDREN];
    int count = 0;

    snprintf(buffer, sizeof buffer, "%s", rhs);

    char *token = strtok(buffer, " ");
    while (token != NULL) {
        if (count >= MAX_CHILDREN) {
            fprintf(stderr, "Production has too many symbols.\n");
            exit(2);
        }

        symbols[count++] = token;
        token = strtok(NULL, " ");
    }

    for (int i = 0; i < count; i++) {
        int child = create_node(symbols[i]);
        tree[parent].children[tree[parent].child_count++] = child;
    }

    /*
     * Push in reverse order, so the leftmost non-terminal is popped
     * first when the recursive-descent parser reaches it.
     */
    for (int i = count - 1; i >= 0; i--) {
        int child = tree[parent].children[i];

        if (is_nonterminal(tree[child].symbol))
            pending[++pending_top] = child;
    }
}

/* ------------------------ PRODUCTION RECORDER ----------------------- */

/*
 * Every production selected by recursive descent is:
 * 1. Added to the parse tree for later RMD generation.
 * 2. Applied immediately to the LMD sentential form.
 */
static void prod(const char *lhs, const char *rhs)
{
    record_tree_production(lhs, rhs);

    char buffer[128];
    char *symbols[16];
    int count = 0;

    if (matched >= form_len || strcmp(form[matched], lhs) != 0) {
        fprintf(stderr,
                "Internal LMD error: expected %s at leftmost position.\n",
                lhs);
        exit(2);
    }

    snprintf(buffer, sizeof buffer, "%s", rhs);

    if (strcmp(rhs, "eps") != 0) {
        char *token = strtok(buffer, " ");

        while (token != NULL) {
            if (count >= 16) {
                fprintf(stderr, "Production has too many symbols.\n");
                exit(2);
            }

            symbols[count++] = token;
            token = strtok(NULL, " ");
        }
    }

    if (form_len - 1 + count > MAX_FORM) {
        fprintf(stderr, "Sentential form is too long.\n");
        exit(2);
    }

    int tail = form_len - matched - 1;

    memmove(&form[matched + count],
            &form[matched + 1],
            (size_t)tail * sizeof form[0]);

    for (int i = 0; i < count; i++)
        snprintf(form[matched + i], SYM_LEN, "%s", symbols[i]);

    form_len += count - 1;

    lmd_steps++;

    if (strcmp(selected_method, "lmd") == 0 ||
        strcmp(selected_method, "both") == 0) {
        printf("%3d. %s -> %s\n       => ",
               lmd_steps, lhs, rhs);
        print_lmd_form();
    }
}

/* -------------------------- ERROR HANDLING -------------------------- */

static TokType look(void)
{
    return toks[cur].type;
}

static void syntax_error(const char *expected)
{
    Token *t = &toks[cur];

    printf("\nSYNTAX ERROR at line %d, column %d: ", t->line, t->col);

    if (t->type == T_EOF)
        printf("unexpected end of input");
    else if (t->type == T_ERR)
        printf("invalid character '%s'", t->lexeme);
    else
        printf("unexpected token '%s'", t->lexeme);

    printf(", expected %s\n", expected);
    printf("LMD stopped at: ");
    print_lmd_form();
    printf("\nRESULT: REJECTED - the token stream is NOT syntactically legal.\n");
    exit(1);
}

static void expect(TokType type)
{
    if (look() != type) {
        char message[64];
        snprintf(message, sizeof message, "'%s'", TOK_NAME[type]);
        syntax_error(message);
    }

    cur++;
    matched++;
}

/* -------------------------- CFG / PARSER ---------------------------- */

static void Stmt(void);
static void StmtList(void);
static void Expr(void);

static void Type(void)
{
    if (look() == T_INT) {
        prod("Type", "int");
        expect(T_INT);
    }
    else if (look() == T_FLOAT) {
        prod("Type", "float");
        expect(T_FLOAT);
    }
    else {
        syntax_error("'int' or 'float'");
    }
}

static void InitOpt(void)
{
    if (look() == T_ASSIGN) {
        prod("InitOpt", "= Expr");
        expect(T_ASSIGN);
        Expr();
    }
    else {
        prod("InitOpt", "eps");
    }
}

static void Decl(void)
{
    prod("Decl", "Type id InitOpt ;");
    Type();
    expect(T_ID);
    InitOpt();
    expect(T_SEMI);
}

static void Assign(void)
{
    prod("Assign", "id = Expr ;");
    expect(T_ID);
    expect(T_ASSIGN);
    Expr();
    expect(T_SEMI);
}

static void ForInit(void)
{
    prod("ForInit", "id = Expr");
    expect(T_ID);
    expect(T_ASSIGN);
    Expr();
}

static void ForUpdate(void)
{
    prod("ForUpdate", "id = Expr");
    expect(T_ID);
    expect(T_ASSIGN);
    Expr();
}

static void RelOp(void)
{
    switch (look()) {
        case T_LT: prod("RelOp", "<"); break;
        case T_GT: prod("RelOp", ">"); break;
        case T_LE: prod("RelOp", "<="); break;
        case T_GE: prod("RelOp", ">="); break;
        case T_EQ: prod("RelOp", "=="); break;
        case T_NE: prod("RelOp", "!="); break;
        default:
            syntax_error("a relational operator (< > <= >= == !=)");
    }

    expect(look());
}

static void Cond(void)
{
    prod("Cond", "Expr RelOp Expr");
    Expr();
    RelOp();
    Expr();
}

static void ForStmt(void)
{
    prod("ForStmt",
         "for ( ForInit ; Cond ; ForUpdate ) { StmtList }");

    expect(T_FOR);
    expect(T_LP);
    ForInit();
    expect(T_SEMI);
    Cond();
    expect(T_SEMI);
    ForUpdate();
    expect(T_RP);
    expect(T_LB);
    StmtList();
    expect(T_RB);
}

static void Factor(void)
{
    if (look() == T_LP) {
        prod("Factor", "( Expr )");
        expect(T_LP);
        Expr();
        expect(T_RP);
    }
    else if (look() == T_ID) {
        prod("Factor", "id");
        expect(T_ID);
    }
    else if (look() == T_NUM) {
        prod("Factor", "num");
        expect(T_NUM);
    }
    else {
        syntax_error("an identifier, a number or '('");
    }
}

static void TermP(void)
{
    if (look() == T_MUL) {
        prod("TermP", "* Factor TermP");
        expect(T_MUL);
        Factor();
        TermP();
    }
    else if (look() == T_DIV) {
        prod("TermP", "/ Factor TermP");
        expect(T_DIV);
        Factor();
        TermP();
    }
    else {
        prod("TermP", "eps");
    }
}

static void Term(void)
{
    prod("Term", "Factor TermP");
    Factor();
    TermP();
}

static void ExprP(void)
{
    if (look() == T_PLUS) {
        prod("ExprP", "+ Term ExprP");
        expect(T_PLUS);
        Term();
        ExprP();
    }
    else if (look() == T_MINUS) {
        prod("ExprP", "- Term ExprP");
        expect(T_MINUS);
        Term();
        ExprP();
    }
    else {
        prod("ExprP", "eps");
    }
}

static void Expr(void)
{
    prod("Expr", "Term ExprP");
    Term();
    ExprP();
}

static void Stmt(void)
{
    switch (look()) {
        case T_INT:
        case T_FLOAT:
            prod("Stmt", "Decl");
            Decl();
            break;

        case T_ID:
            prod("Stmt", "Assign");
            Assign();
            break;

        case T_FOR:
            prod("Stmt", "ForStmt");
            ForStmt();
            break;

        default:
            syntax_error("a statement (declaration, assignment or 'for')");
    }
}

static void StmtList(void)
{
    TokType type = look();

    if (type == T_INT || type == T_FLOAT ||
        type == T_ID || type == T_FOR) {
        prod("StmtList", "Stmt StmtList");
        Stmt();
        StmtList();
    }
    else {
        prod("StmtList", "eps");
    }
}

static void Program(void)
{
    prod("Program", "StmtList");
    StmtList();

    if (look() != T_EOF)
        syntax_error("a statement or end of input");
}

/* ----------------------- RIGHT-MOST DERIVATION ---------------------- */

static void print_rmd_form(const int frontier[], int length)
{
    if (length == 0) {
        printf("(empty)\n");
        return;
    }

    for (int i = 0; i < length; i++)
        printf("%s ", tree[frontier[i]].symbol);

    printf("\n");
}

/*
 * Start with Program. Repeatedly find the rightmost non-terminal
 * in the current sentential form and replace it with its children.
 * This produces a genuine right-most derivation from the parse tree.
 */
static void RightMostDerivation(void)
{
    int frontier[MAX_TREE_NODES];
    int length = 1;
    int step = 0;

    frontier[0] = tree_root;

    printf("\n========================================\n");
    printf("          RIGHT-MOST DERIVATION\n");
    printf("========================================\n");
    printf("  0. start\n       => ");
    print_rmd_form(frontier, length);

    while (1) {
        int position = -1;

        for (int i = length - 1; i >= 0; i--) {
            if (is_nonterminal(tree[frontier[i]].symbol)) {
                position = i;
                break;
            }
        }

        if (position == -1)
            break;

        int node_index = frontier[position];
        TreeNode *node = &tree[node_index];

        if (!node->expanded) {
            fprintf(stderr,
                    "RMD error: non-terminal '%s' has no production.\n",
                    node->symbol);
            exit(2);
        }

        int child_count = node->child_count;

        if (length - 1 + child_count > MAX_TREE_NODES) {
            fprintf(stderr, "RMD sentential form is too long.\n");
            exit(2);
        }

        printf("%3d. %s -> %s\n",
               ++step, node->symbol, node->production);

        /*
         * Remove the selected non-terminal and make room for
         * its children. memmove safely handles epsilon (0 children).
         */
        memmove(&frontier[position + child_count],
                &frontier[position + 1],
                (size_t)(length - position - 1) * sizeof frontier[0]);

        for (int i = 0; i < child_count; i++)
            frontier[position + i] = node->children[i];

        length += child_count - 1;

        printf("       => ");
        print_rmd_form(frontier, length);
    }

    printf("\nRMD derivation steps: %d\n", step);
    printf("========================================\n");
}


/* ---------------- TABLE-DRIVEN LL(1) AND SLR(1) PARSERS ------------- */
/*
 * The LL(1) and SLR(1) tables below are generated for the same CFG
 * used by the LMD/RMD recursive-descent implementation.
 * SLR(1) is an LR-family bottom-up parser (LR(0) items + FOLLOW reductions).
 */
#define NT_COUNT 17
#define TERM_COUNT 22
#define PROD_COUNT 33
#define LR_STATES 67
#define MAX_STACK 4096
#define NT_BASE 100
static const int LL_TABLE[17][22] = {
    {0, 0, 0, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0},
    {1, 1, 1, 1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 2, -1, 2},
    {3, 3, 5, 4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {6, 6, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {7, 8, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, 9, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 10, -1},
    {-1, -1, -1, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, 12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, 13, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, 15, 15, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 15, -1, -1, -1, -1, -1},
    {-1, -1, -1, 14, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 16, 17, 18, 19, 20, 21, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, 22, 22, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 22, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, 23, 24, -1, -1, 25, 25, 25, 25, 25, 25, -1, 25, -1, -1, 25, -1},
    {-1, -1, -1, 26, 26, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 26, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, 29, 29, 27, 28, 29, 29, 29, 29, 29, 29, -1, 29, -1, -1, 29, -1},
    {-1, -1, -1, 31, 32, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 30, -1, -1, -1, -1, -1}
};
static const int SLR_ACTION[67][22] = {
    {2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -3, 0, -3},
    {0, 0, 0, -8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, -9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 999},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1},
    {2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -3, 0, -3},
    {-4, -4, -4, -4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -4, 0, -4},
    {0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {-5, -5, -5, -5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -5, 0, -5},
    {-6, -6, -6, -6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -6, 0, -6},
    {0, 0, 0, 17, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -2, 0, -2},
    {0, 0, 0, 0, 0, 26, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -11, 0},
    {0, 0, 0, 0, 0, 27, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 28, 0},
    {0, 0, 0, 0, 0, 0, -32, -32, -32, -32, -32, -32, -32, -32, -32, -32, 0, -32, 0, 0, -32, 0},
    {0, 0, 0, 0, 0, 0, -33, -33, -33, -33, -33, -33, -33, -33, -33, -33, 0, -33, 0, 0, -33, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 30, 0},
    {0, 0, 0, 0, 0, 0, 32, 33, 0, 0, -26, -26, -26, -26, -26, -26, 0, -26, 0, 0, -26, 0},
    {0, 0, 0, 0, 0, 0, -30, -30, 34, 35, -30, -30, -30, -30, -30, -30, 0, -30, 0, 0, -30, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 37, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 42, 0, 0, 0, 0},
    {-12, -12, -12, -12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -12, 0, -12},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -23, -23, -23, -23, -23, -23, 0, -23, 0, 0, -23, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, -27, -27, 0, 0, -27, -27, -27, -27, -27, -27, 0, -27, 0, 0, -27, 0},
    {-7, -7, -7, -7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -7, 0, -7},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -10, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -14, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 47, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 48, 49, 50, 51, 52, 53, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, -31, -31, -31, -31, -31, -31, -31, -31, -31, -31, 0, -31, 0, 0, -31, 0},
    {0, 0, 0, 0, 0, 0, 32, 33, 0, 0, -26, -26, -26, -26, -26, -26, 0, -26, 0, 0, -26, 0},
    {0, 0, 0, 0, 0, 0, 32, 33, 0, 0, -26, -26, -26, -26, -26, -26, 0, -26, 0, 0, -26, 0},
    {0, 0, 0, 0, 0, 0, -30, -30, 34, 35, -30, -30, -30, -30, -30, -30, 0, -30, 0, 0, -30, 0},
    {0, 0, 0, 0, 0, 0, -30, -30, 34, 35, -30, -30, -30, -30, -30, -30, 0, -30, 0, 0, -30, 0},
    {0, 0, 0, 59, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, -17, -17, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -17, 0, 0, 0, 0, 0},
    {0, 0, 0, -18, -18, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -18, 0, 0, 0, 0, 0},
    {0, 0, 0, -19, -19, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -19, 0, 0, 0, 0, 0},
    {0, 0, 0, -20, -20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -20, 0, 0, 0, 0, 0},
    {0, 0, 0, -21, -21, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -21, 0, 0, 0, 0, 0},
    {0, 0, 0, -22, -22, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -22, 0, 0, 0, 0, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -24, -24, -24, -24, -24, -24, 0, -24, 0, 0, -24, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -25, -25, -25, -25, -25, -25, 0, -25, 0, 0, -25, 0},
    {0, 0, 0, 0, 0, 0, -28, -28, 0, 0, -28, -28, -28, -28, -28, -28, 0, -28, 0, 0, -28, 0},
    {0, 0, 0, 0, 0, 0, -29, -29, 0, 0, -29, -29, -29, -29, -29, -29, 0, -29, 0, 0, -29, 0},
    {0, 0, 0, 0, 0, 62, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 63, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -16, 0},
    {0, 0, 0, 19, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 21, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 65, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -15, 0, 0, 0, 0},
    {2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -3, 0, -3},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 67, 0, 0},
    {-13, -13, -13, -13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -13, 0, -13}
};
static const int SLR_GOTO[67][17] = {
    {5, 6, 7, 8, 9, -1, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, 14, 7, 8, 9, -1, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, 17, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 21, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, 24, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 28, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 30, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 35, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 37, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 38, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, 39, -1, -1, 40, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 42, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 43, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 44},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 45},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 53, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 54, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 55, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 56, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 57, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 59, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 60, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 63, -1, 22, -1, 23},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, 65, 7, 8, 9, -1, 10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}
};
static const int PROD_RHS[33][11] = {
    {101, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {102, 101, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {103, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {106, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {107, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {104, 3, 105, 20, -1, -1, -1, -1, -1, -1, -1},
    {0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {5, 112, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {3, 5, 112, 20, -1, -1, -1, -1, -1, -1, -1},
    {2, 16, 108, 20, 109, 20, 110, 17, 18, 101, 19},
    {3, 5, 112, -1, -1, -1, -1, -1, -1, -1, -1},
    {3, 5, 112, -1, -1, -1, -1, -1, -1, -1, -1},
    {112, 111, 112, -1, -1, -1, -1, -1, -1, -1, -1},
    {10, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {11, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {12, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {13, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {14, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {15, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {114, 113, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {6, 114, 113, -1, -1, -1, -1, -1, -1, -1, -1},
    {7, 114, 113, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {116, 115, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {8, 116, 115, -1, -1, -1, -1, -1, -1, -1, -1},
    {9, 116, 115, -1, -1, -1, -1, -1, -1, -1, -1},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {16, 112, 17, -1, -1, -1, -1, -1, -1, -1, -1},
    {3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    {4, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}
};

static const int PROD_LHS[PROD_COUNT] = {0, 1, 1, 2, 2, 2, 3, 4, 4, 5, 5, 6, 7, 8, 10, 9, 11, 11, 11, 11, 11, 11, 12, 13, 13, 13, 14, 15, 15, 15, 16, 16, 16};
static const int PROD_LEN[PROD_COUNT] = {1, 2, 0, 1, 1, 1, 4, 1, 1, 2, 0, 4, 11, 3, 3, 3, 1, 1, 1, 1, 1, 1, 2, 3, 3, 0, 2, 3, 3, 0, 3, 1, 1};
static const char *PROD_TEXT[PROD_COUNT] = {
    "Program -> StmtList",
    "StmtList -> Stmt StmtList",
    "StmtList -> eps",
    "Stmt -> Decl",
    "Stmt -> Assign",
    "Stmt -> ForStmt",
    "Decl -> Type id InitOpt ;",
    "Type -> int",
    "Type -> float",
    "InitOpt -> = Expr",
    "InitOpt -> eps",
    "Assign -> id = Expr ;",
    "ForStmt -> for ( ForInit ; Cond ; ForUpdate ) { StmtList }",
    "ForInit -> id = Expr",
    "ForUpdate -> id = Expr",
    "Cond -> Expr RelOp Expr",
    "RelOp -> <",
    "RelOp -> >",
    "RelOp -> <=",
    "RelOp -> >=",
    "RelOp -> ==",
    "RelOp -> !=",
    "Expr -> Term ExprP",
    "ExprP -> + Term ExprP",
    "ExprP -> - Term ExprP",
    "ExprP -> eps",
    "Term -> Factor TermP",
    "TermP -> * Factor TermP",
    "TermP -> / Factor TermP",
    "TermP -> eps",
    "Factor -> ( Expr )",
    "Factor -> id",
    "Factor -> num"
};
static const char *NT_NAMES[NT_COUNT] = {
    "Program","StmtList","Stmt","Decl","Type","InitOpt","Assign",
    "ForStmt","ForInit","Cond","ForUpdate","RelOp","Expr","ExprP",
    "Term","TermP","Factor"
};

static int run_ll_parser(void)
{
    int stack[MAX_STACK], top = 0, pos = 0;
    stack[top++] = 21;             /* end marker */
    stack[top++] = NT_BASE + 0;    /* Program */
    printf("\n========== LL(1) PREDICTIVE PARSER ==========\n");
    while (top > 0) {
        int x = stack[--top];
        int lookahead = (int)toks[pos].type;
        if (x < NT_BASE) {
            if (x == lookahead) {
                if (x == 21) {
                    printf("LL(1): ACCEPTED\n");
                    return 1;
                }
                printf("Match %-5s  (%s)\n", TOK_NAME[x], toks[pos].lexeme);
                pos++;
            } else {
                printf("LL(1): REJECTED at line %d, column %d: expected %s, found %s\n",
                       toks[pos].line, toks[pos].col, TOK_NAME[x], TOK_NAME[lookahead]);
                return 0;
            }
        } else {
            int nt = x - NT_BASE;
            int p = (nt >= 0 && nt < NT_COUNT && lookahead < TERM_COUNT)
                    ? LL_TABLE[nt][lookahead] : -1;
            if (p < 0) {
                printf("LL(1): REJECTED at line %d, column %d: no table entry for %s with lookahead %s\n",
                       toks[pos].line, toks[pos].col, NT_NAMES[nt], TOK_NAME[lookahead]);
                return 0;
            }
            printf("Use %s\n", PROD_TEXT[p]);
            for (int j = PROD_LEN[p] - 1; j >= 0; --j) {
                if (top >= MAX_STACK) {
                    printf("LL(1): stack overflow\n");
                    return 0;
                }
                stack[top++] = PROD_RHS[p][j];
            }
        }
    }
    return 0;
}

static int run_slr_parser(void)
{
    int states[MAX_STACK], top = 0, pos = 0;
    states[0] = 0;
    printf("\n========== SLR(1) BOTTOM-UP PARSER ==========\n");
    for (;;) {
        int state = states[top];
        int term = (int)toks[pos].type;
        int action = (state >= 0 && state < LR_STATES && term < TERM_COUNT)
                     ? SLR_ACTION[state][term] : 0;
        if (action == 999) {
            printf("SLR(1): ACCEPTED\n");
            return 1;
        }
        if (action > 0) {
            int next_state = action - 1;
            printf("Shift %s (%s), go to state %d\n",
                   TOK_NAME[term], toks[pos].lexeme, next_state);
            if (top + 1 >= MAX_STACK) {
                printf("SLR(1): stack overflow\n");
                return 0;
            }
            states[++top] = next_state;
            pos++;
        } else if (action < 0) {
            int p = -action; /* production index + 1 */
            int count = PROD_LEN[p - 1];
            printf("Reduce by %s\n", PROD_TEXT[p - 1]);
            if (count > top) {
                printf("SLR(1): invalid reduction stack\n");
                return 0;
            }
            top -= count;
            int lhs = PROD_LHS[p - 1];
            int next = SLR_GOTO[states[top]][lhs];
            if (next < 0) {
                printf("SLR(1): missing GOTO for %s\n", NT_NAMES[lhs]);
                return 0;
            }
            states[++top] = next;
        } else {
            printf("SLR(1): REJECTED at line %d, column %d: unexpected %s\n",
                   toks[pos].line, toks[pos].col, TOK_NAME[term]);
            return 0;
        }
    }
}

/* ------------------------------- MAIN ------------------------------- */

static const char *SAMPLE =
    "int x = 5;\n"
    "float y;\n"
    "y = x * 2 + (3 - 1);\n"
    "for (i = 0; i < 10; i = i + 1) {\n"
    "    x = x + i;\n"
    "}\n";

int main(int argc, char **argv)
{
    static char source[8192];
    const char *filename = NULL;
    const char *method = "both";

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--method") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Missing method after --method.\n");
                return 2;
            }
            method = argv[++i];
        }
        else if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 2;
        }
        else {
            filename = argv[i];
        }
    }

    if (strcmp(method, "lmd") != 0 &&
        strcmp(method, "rmd") != 0 &&
        strcmp(method, "both") != 0 &&
        strcmp(method, "ll") != 0 &&
        strcmp(method, "lr") != 0) {
        fprintf(stderr, "Method must be lmd, rmd, both, ll, or lr.\n");
        return 2;
    }

    if (filename != NULL) {
        FILE *file = fopen(filename, "r");

        if (!file) {
            perror(filename);
            return 2;
        }

        size_t n = fread(source, 1, sizeof source - 1, file);
        source[n] = '\0';

        if (ferror(file)) {
            fprintf(stderr, "Error reading input file.\n");
            fclose(file);
            return 2;
        }

        fclose(file);
    }
    else {
        snprintf(source, sizeof source, "%s", SAMPLE);
    }

    printf("=== SOURCE ===\n%s\n", source);

    lex(source);

    printf("=== TOKEN STREAM ===\n");
    for (int i = 0; i < ntoks; i++) {
        printf("<%s, \"%s\"> (%d:%d)\n",
               TOK_NAME[toks[i].type],
               toks[i].lexeme,
               toks[i].line,
               toks[i].col);
    }

    if (strcmp(method, "ll") == 0) {
        return run_ll_parser() ? 0 : 1;
    }
    if (strcmp(method, "lr") == 0) {
        return run_slr_parser() ? 0 : 1;
    }

    /*
     * Initialize the tree before parsing. Every call to prod()
     * records the selected production in this tree.
     */
    selected_method = method;
    initialize_parse_tree();

    strcpy(form[0], "Program");
    form_len = 1;
    matched = 0;
    lmd_steps = 0;

    if (strcmp(method, "lmd") == 0 || strcmp(method, "both") == 0) {
        printf("\n========================================\n");
        printf("           LEFT-MOST DERIVATION\n");
        printf("========================================\n");
        printf("  0. start\n       => Program\n");
    }

    Program();

    if (look() != T_EOF) {
        syntax_error("end of input");
    }

    printf("\nRESULT: ACCEPTED - the token stream is syntactically legal.\n");

    if (strcmp(method, "lmd") == 0 || strcmp(method, "both") == 0) {
        printf("LMD derivation steps: %d\n", lmd_steps);
        printf("========================================\n");
    }

    if (strcmp(method, "rmd") == 0 || strcmp(method, "both") == 0) {
        RightMostDerivation();
    }

    return 0;
}
