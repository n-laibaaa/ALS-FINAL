#include "als.h"
#include <stdarg.h>

int g_errors = 0;

void errAt(int line, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[als error] line %d: ", line);
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    g_errors++;
}

void *xmalloc(size_t n) {
    void *p = malloc(n ? n : 1);
    if (!p) { fprintf(stderr, "out of memory\n"); exit(1); }
    return p;
}
char *xstrdup(const char *s) {
    if (!s) s = "";
    char *p = (char *)xmalloc(strlen(s) + 1);
    strcpy(p, s);
    return p;
}

const char *typeName(DataType t) {
    switch (t) {
    case TY_INT:    return "int";
    case TY_FLOAT:  return "float";
    case TY_CHAR:   return "char";
    case TY_STRING: return "string";
    case TY_BOOL:   return "bool";
    case TY_VOID:   return "void";
    case TY_ERROR:  return "<error>";
    default:        return "<none>";
    }
}
int isNumeric(DataType t) { return t == TY_INT || t == TY_FLOAT || t == TY_CHAR; }

int canAssign(DataType dst, DataType src) {
    if (dst == src) return 1;
    if (dst == TY_ERROR || src == TY_ERROR) return 1;      /* suppress cascade */
    if (dst == TY_FLOAT && (src == TY_INT || src == TY_CHAR)) return 1;
    if (dst == TY_INT   &&  src == TY_CHAR) return 1;
    return 0;
}

static char *readFile(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open '%s'\n", path); exit(1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)xmalloc((size_t)n + 1);
    size_t got = fread(buf, 1, (size_t)n, f);
    buf[got] = 0;
    fclose(f);
    return buf;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr,
            "usage: als <file.als> [--tokens] [--ast] [--ir] [--opt] [--blocks] [--asm] [--noopt] [--all]\n");
        return 1;
    }
    const char *path = argv[1];
    int showTok = 0, showAst = 0, showIR = 0, showOpt = 0, showBlk = 0, showAsm = 0, noOpt = 0;

    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--tokens")) showTok = 1;
        else if (!strcmp(argv[i], "--ast")) showAst = 1;
        else if (!strcmp(argv[i], "--ir")) showIR = 1;
        else if (!strcmp(argv[i], "--opt")) showOpt = 1;
        else if (!strcmp(argv[i], "--blocks")) showBlk = 1;
        else if (!strcmp(argv[i], "--asm")) showAsm = 1;
        else if (!strcmp(argv[i], "--noopt")) noOpt = 1;
        else if (!strcmp(argv[i], "--all")) {
            showTok = showAst = showIR = showOpt = showBlk = showAsm = 1;
        }
    }

    char *src = readFile(path);

    /* ---- Phase 2 : lexical analysis ---- */
    if (tokenize(src) != 0 || g_errors) {
        fprintf(stderr, "%d lexical error(s).\n", g_errors);
        return 1;
    }
    if (showTok) {
        printf("===== Tokens =====\n");
        for (int i = 0; i < g_ntokens; i++)
            printf("[%3d] line %-3d  %-14s  '%s'\n", i,
                   g_tokens[i].line, tokName(g_tokens[i].type), g_tokens[i].lexeme);
    }

    /* ---- Phase 3 : syntax analysis ---- */
    g_ast = parseProgram();
    if (g_errors) { fprintf(stderr, "%d syntax error(s).\n", g_errors); return 1; }

    /* ---- Phase 4 : syntax-directed translation + semantics ---- */
    semAnalyze(g_ast);
    if (g_errors) { fprintf(stderr, "%d semantic error(s).\n", g_errors); return 1; }

    if (showAst) {
        printf("\n===== AST =====\n");
        printAST(g_ast, 0);
    }

    /* ---- Phase 5 : TAC ---- */
    genProgram(g_ast);
    if (showIR || showOpt || showBlk) printIR("Three-Address Code (before optimization)");

    /* ---- Phase 6 : optimization ---- */
    if (!noOpt) optimizeAll();
    if (showOpt) printIR("Three-Address Code (after optimization)");
    if (showBlk) printBasicBlocks();

    /* ---- Phase 7 : target code ---- */
    if (showAsm || (!showTok && !showAst && !showIR && !showOpt && !showBlk))
        generateTargetCode();

    return 0;
}
