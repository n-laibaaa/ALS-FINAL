#ifndef ALS_H
#define ALS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

/* ================= diagnostics & utils ================= */
extern int g_errors;
void errAt(int line, const char *fmt, ...);
void *xmalloc(size_t n);
char *xstrdup(const char *s);

/* ================= types ================= */
typedef enum {
    TY_NONE, TY_INT, TY_FLOAT, TY_CHAR, TY_STRING, TY_BOOL, TY_VOID, TY_ERROR
} DataType;

const char *typeName(DataType t);
int  isNumeric(DataType t);
int  canAssign(DataType dst, DataType src);

/* ================= tokens (Phase 2) ================= */
typedef enum {
    T_EOF = 0,
    T_INT_LIT, T_FLOAT_LIT, T_CHAR_LIT, T_STRING_LIT, T_IDENT,
    KW_INT, KW_FLOAT, KW_CHAR, KW_STRING, KW_BOOL,
    KW_IF, KW_ELSE, KW_SWITCH, KW_CASE, KW_DEFAULT,
    KW_FOR, KW_WHILE, KW_DO, KW_FUNC, KW_RETURN,
    KW_PRINT, KW_INPUT, KW_TRUE, KW_FALSE, KW_BREAK, KW_CONTINUE, KW_VOID,
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT,
    T_GT, T_LT, T_GE, T_LE, T_EQ, T_NE,
    T_AND, T_OR, T_NOT, T_ASSIGN,
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE,
    T_LBRACKET, T_RBRACKET, T_SEMI, T_COMMA, T_COLON,
    T_ERROR
} TokenType;

typedef struct {
    TokenType type;
    char lexeme[128];
    int  line;
    int  intVal;
    double floatVal;
    char charVal;
    char strVal[256];
} Token;

extern Token *g_tokens;
extern int g_ntokens, g_tpos;

int   tokenize(const char *src);
Token *curTok(void);
Token *peekTok(int off);
Token *advanceTok(void);
const char *tokName(TokenType t);

/* ================= AST (Phase 3/4) ================= */
typedef struct Symbol Symbol;

typedef enum {
    N_PROGRAM, N_VAR_DECL, N_FUNC_DECL, N_PARAM, N_BLOCK, N_EMPTY,
    N_IF, N_WHILE, N_DO_WHILE, N_FOR, N_SWITCH, N_CASE,
    N_RETURN, N_PRINT, N_INPUT, N_BREAK, N_CONTINUE,
    N_ASSIGN, N_BINOP, N_UNOP, N_CALL, N_INDEX,
    N_IDENT, N_INT_LIT, N_FLOAT_LIT, N_CHAR_LIT, N_STRING_LIT, N_BOOL_LIT
} NodeKind;

typedef struct Node {
    NodeKind kind;
    DataType type;            /* filled by semantic analysis   */
    int op;                   /* operator token type           */
    int line;
    struct Node *next;        /* sibling in a list             */

    char *name;               /* identifier / function name    */
    DataType declType;
    int isArray, arrSize;

    int intVal; double floatVal; char charVal; char *strVal; int boolVal;

    struct Node *left, *right;          /* binary / assign         */
    struct Node *cond, *then, *els;     /* if / loops / switch     */
    struct Node *init, *update;         /* for / var initializer   */
    struct Node *initStmt;              /* for-init statement      */
    struct Node *index;                 /* array subscript         */
    struct Node *args;                  /* call args / params / array init */
    struct Node *body;                  /* block / func body       */
    struct Node *cases, *caseExpr;      /* switch                  */
    char *label;                        /* switch-case label       */

    Symbol *sym;                        /* resolved symbol         */
} Node;

Node *newNode(NodeKind k);
Node *parseProgram(void);
void  printAST(Node *n, int depth);
extern Node *g_ast;

/* ================= symbol table (Phase 4) ================= */
struct Symbol {
    char *name;
    char *mangled;         /* "func$var" for locals, plain for globals */
    DataType type;
    int isArray, arrSize;
    int isFunc, paramCount;
    DataType retType;
    DataType *paramTypes;
    struct Symbol *next;
};

void semAnalyze(Node *prog);

/* ================= IR / TAC (Phase 5) ================= */
typedef enum {
    IR_ADD, IR_SUB, IR_MUL, IR_DIV, IR_MOD,     /* 0..4  arithmetic  */
    IR_LT, IR_GT, IR_LE, IR_GE, IR_EQ, IR_NE,   /* 5..10 relational  */
    IR_AND, IR_OR, IR_NOT, IR_NEG,
    IR_COPY,
    IR_LABEL, IR_GOTO, IR_IF_FALSE, IR_IF_TRUE,
    IR_PARAM, IR_CALL, IR_RETURN,
    IR_ARRAY_DECL, IR_ARRAY_LOAD, IR_ARRAY_STORE,
    IR_PRINT, IR_INPUT,
    IR_FUNC_BEGIN, IR_FUNC_END,
    IR_RECV                                      /* callee pops a parameter */
} IROp;

typedef struct Quad {
    IROp op;
    char *res, *a1, *a2;
    int aux;
    int dead;
    struct Quad *next;
} Quad;

extern Quad *g_ir_head;
void genProgram(Node *prog);
void printIR(const char *title);
const char *irName(IROp op);

/* ================= optimiser (Phase 6) ================= */
void optimizeAll(void);
void printBasicBlocks(void);

/* ================= codegen (Phase 7) ================= */
void generateTargetCode(void);

#endif
