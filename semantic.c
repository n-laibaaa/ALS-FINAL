#include "als.h"

typedef struct Scope {
    Symbol *syms;
    struct Scope *parent;
} Scope;

static Scope *g_scope = NULL;
static char  *g_curFunc = NULL;
static int    g_loopDepth = 0;
static int    g_breakable = 0;

static void pushScope(void) {
    Scope *s = xmalloc(sizeof *s);
    s->syms = NULL; s->parent = g_scope;
    g_scope = s;
}
static void popScope(void) {
    if (g_scope) g_scope = g_scope->parent;
}
static Symbol *lookupSym(const char *name) {
    for (Scope *s = g_scope; s; s = s->parent)
        for (Symbol *y = s->syms; y; y = y->next)
            if (!strcmp(y->name, name)) return y;
    return NULL;
}
/* every mangled name handed out so far - guarantees unique storage names, so an
 * inner-scope variable that shadows an outer one never aliases it in the TAC */
static char **g_used = NULL;
static int g_nused = 0, g_capused = 0;
static int nameUsed(const char *s) {
    for (int i = 0; i < g_nused; i++) if (!strcmp(g_used[i], s)) return 1;
    return 0;
}
static void markUsed(const char *s) {
    if (g_nused >= g_capused) {
        g_capused = g_capused ? g_capused * 2 : 32;
        g_used = (char **)realloc(g_used, g_capused * sizeof(char *));
        if (!g_used) { fprintf(stderr, "out of memory\n"); exit(1); }
    }
    g_used[g_nused++] = xstrdup(s);
}
/* names that look like compiler temporaries (t0, t17, ...) */
static int tempLike(const char *s) {
    if (s[0] != 't' || !s[1]) return 0;
    for (int i = 1; s[i]; i++) if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}
static int condOk(DataType t) { return t == TY_BOOL || t == TY_ERROR; }

static Symbol *declareSym(const char *name, DataType t, int isArray, int arrSize,
                          int isFunc, int paramCount, DataType retType, int line) {
    for (Symbol *s = g_scope->syms; s; s = s->next)
        if (!strcmp(s->name, name)) {
            errAt(line, "'%s' is already declared in this scope", name);
            return s;
        }
    Symbol *s = xmalloc(sizeof *s);
    memset(s, 0, sizeof *s);
    s->name    = xstrdup(name);
    s->type    = t;
    s->isArray = isArray;
    s->arrSize = arrSize;
    s->isFunc  = isFunc;
    s->paramCount = paramCount;
    s->retType = retType;

    char *cand;
    if (g_scope->parent == NULL || !g_curFunc) {
        /* a user variable called t5 must not collide with compiler temp t5 */
        cand = xmalloc(strlen(name) + 2);
        sprintf(cand, "%s%s", name, (!isFunc && tempLike(name)) ? "@" : "");
    } else {
        cand = xmalloc(strlen(g_curFunc) + strlen(name) + 2);
        sprintf(cand, "%s$%s", g_curFunc, name);
    }
    if (!isFunc && nameUsed(cand)) {              /* shadowing / reuse: make unique */
        char *u = xmalloc(strlen(cand) + 16);
        for (int k = 1; ; k++) {
            sprintf(u, "%s.%d", cand, k);
            if (!nameUsed(u)) break;
        }
        cand = u;
    }
    if (!isFunc) markUsed(cand);
    s->mangled = cand;
    s->next = g_scope->syms;
    g_scope->syms = s;
    return s;
}

static DataType semExpr(Node *n);
static void     semStmt(Node *n);

/* ---------- expressions ---------- */
static DataType semExpr(Node *n) {
    if (!n) return TY_ERROR;
    switch (n->kind) {
    case N_INT_LIT:    n->type = TY_INT;    return TY_INT;
    case N_FLOAT_LIT:  n->type = TY_FLOAT;  return TY_FLOAT;
    case N_CHAR_LIT:   n->type = TY_CHAR;   return TY_CHAR;
    case N_STRING_LIT: n->type = TY_STRING; return TY_STRING;
    case N_BOOL_LIT:   n->type = TY_BOOL;   return TY_BOOL;

    case N_IDENT: {
        Symbol *s = lookupSym(n->name);
        if (!s) { errAt(n->line, "undeclared identifier '%s'", n->name);
                  n->type = TY_ERROR; return TY_ERROR; }
        if (s->isFunc) { errAt(n->line, "function '%s' used as a value", n->name);
                         return TY_ERROR; }
        if (s->isArray) { errAt(n->line, "array '%s' used without an index", n->name);
                          n->type = TY_ERROR; return TY_ERROR; }
        n->sym = s; n->type = s->type;
        return s->type;
    }
    case N_INDEX: {
        Symbol *s = lookupSym(n->name);
        if (!s) { errAt(n->line, "undeclared array '%s'", n->name); return TY_ERROR; }
        if (!s->isArray) { errAt(n->line, "'%s' is not an array", n->name); return TY_ERROR; }
        n->sym = s;
        DataType it = semExpr(n->index);
        if (it != TY_INT && it != TY_ERROR)
            errAt(n->line, "array index must be int (got %s)", typeName(it));
        if (n->index->kind == N_INT_LIT &&
            (n->index->intVal < 0 || n->index->intVal >= s->arrSize))
            errAt(n->line, "index %d is out of range for '%s[%d]'",
                  n->index->intVal, n->name, s->arrSize);
        n->type = s->type;
        return s->type;
    }
    case N_BINOP: {
        DataType l = semExpr(n->left), r = semExpr(n->right);
        if (l == TY_ERROR || r == TY_ERROR) { n->type = TY_ERROR; return TY_ERROR; }
        switch (n->op) {
        case T_PLUS: case T_MINUS: case T_STAR: case T_SLASH: case T_PERCENT:
            if (!isNumeric(l) || !isNumeric(r)) {
                errAt(n->line, "arithmetic on non-numeric types (%s, %s)",
                      typeName(l), typeName(r));
                return TY_ERROR;
            }
            if (n->op == T_PERCENT && (l != TY_INT || r != TY_INT))
                errAt(n->line, "'%%' requires int operands");
            n->type = (l == TY_FLOAT || r == TY_FLOAT) ? TY_FLOAT : TY_INT;
            return n->type;
        case T_LT: case T_GT: case T_LE: case T_GE: case T_EQ: case T_NE:
            if ((n->op == T_EQ || n->op == T_NE) && l == TY_BOOL && r == TY_BOOL) {
                n->type = TY_BOOL; return TY_BOOL;       /* bool == bool is legal */
            }
            if (!isNumeric(l) || !isNumeric(r))
                errAt(n->line, "relational operator on non-numeric types");
            n->type = TY_BOOL;
            return TY_BOOL;
        case T_AND: case T_OR:
            if (l != TY_BOOL || r != TY_BOOL)
                errAt(n->line, "logical operator requires bool operands");
            n->type = TY_BOOL;
            return TY_BOOL;
        }
        return TY_ERROR;
    }
    case N_UNOP:
        if (n->op == T_NOT) {
            DataType t = semExpr(n->left);
            if (t != TY_BOOL && t != TY_ERROR)
                errAt(n->line, "'!' requires a bool operand");
            n->type = TY_BOOL;
            return TY_BOOL;
        } else {
            DataType t = semExpr(n->left);
            if (t == TY_ERROR) { n->type = TY_ERROR; return TY_ERROR; }
            if (!isNumeric(t)) errAt(n->line, "unary '-' requires a numeric operand");
            n->type = t;
            return t;
        }
    case N_CALL: {
        Symbol *s = lookupSym(n->name);
        if (!s || !s->isFunc) {
            errAt(n->line, "'%s' is not a function", n->name);
            return TY_ERROR;
        }
        n->sym = s;
        int i = 0;
        for (Node *a = n->args; a; a = a->next, i++) {
            DataType at = semExpr(a);
            if (i < s->paramCount && !canAssign(s->paramTypes[i], at))
                errAt(a->line, "argument %d of '%s': expected %s, got %s",
                      i + 1, s->name, typeName(s->paramTypes[i]), typeName(at));
        }
        if (i != s->paramCount)
            errAt(n->line, "'%s' expects %d argument(s), got %d",
                  s->name, s->paramCount, i);
        n->type = s->retType;
        return s->retType;
    }
    case N_ASSIGN: {
        if (n->left->kind != N_IDENT && n->left->kind != N_INDEX) {
            errAt(n->line, "left side of assignment is not assignable");
            return TY_ERROR;
        }
        DataType lt = semExpr(n->left);
        DataType rt = semExpr(n->right);
        if (!canAssign(lt, rt))
            errAt(n->line, "cannot assign %s to %s", typeName(rt), typeName(lt));
        n->type = lt;
        return lt;
    }
    default:
        return TY_ERROR;
    }
}

/* ---------- statements ---------- */
static void semBlock(Node *b) {
    pushScope();
    for (Node *s = b->body; s; s = s->next) semStmt(s);
    popScope();
}

static void semStmt(Node *n) {
    if (!n) return;
    switch (n->kind) {
    case N_VAR_DECL: {
        if (n->isArray && n->arrSize <= 0)
            errAt(n->line, "array '%s' needs a positive size", n->name);
        n->sym = declareSym(n->name, n->declType, n->isArray, n->arrSize,
                            0, 0, TY_VOID, n->line);
        if (n->isArray) {
            int i = 0;
            for (Node *e = n->args; e; e = e->next, i++) {
                DataType et = semExpr(e);
                if (!canAssign(n->declType, et))
                    errAt(e->line, "array initializer %d: expected %s, got %s",
                          i, typeName(n->declType), typeName(et));
            }
            if (i > n->arrSize)
                errAt(n->line, "too many initializers for '%s'", n->name);
        } else if (n->init) {
            DataType it = semExpr(n->init);
            if (!canAssign(n->declType, it))
                errAt(n->line, "cannot initialize %s with %s",
                      typeName(n->declType), typeName(it));
        }
        break;
    }
    case N_BLOCK: semBlock(n); break;

    case N_FUNC_DECL: {
        if (g_curFunc) { errAt(n->line, "nested function definitions are not allowed"); break; }
        int pc = 0;
        for (Node *p = n->args; p; p = p->next) pc++;

        Symbol *fs = declareSym(n->name, TY_VOID, 0, 0, 1, pc, n->declType, n->line);
        fs->paramTypes = xmalloc(sizeof(DataType) * (pc ? pc : 1));
        int i = 0;
        for (Node *p = n->args; p; p = p->next) fs->paramTypes[i++] = p->declType;
        n->sym = fs;

        char *save = g_curFunc;
        g_curFunc = n->name;
        pushScope();
        for (Node *p = n->args; p; p = p->next) {
            p->sym = declareSym(p->name, p->declType, 0, 0, 0, 0, TY_VOID, p->line);
            p->type = p->declType;
        }
        semBlock(n->body);
        popScope();
        g_curFunc = save;
        break;
    }
    case N_IF:
        if (!condOk(semExpr(n->cond)))
            errAt(n->line, "if condition must be bool");
        semStmt(n->then);
        if (n->els) semStmt(n->els);
        break;

    case N_WHILE:
        if (!condOk(semExpr(n->cond))) errAt(n->line, "while condition must be bool");
        g_loopDepth++; g_breakable++;
        semStmt(n->body);
        g_loopDepth--; g_breakable--;
        break;

    case N_DO_WHILE:
        g_loopDepth++; g_breakable++;
        semStmt(n->body);
        g_loopDepth--; g_breakable--;
        if (!condOk(semExpr(n->cond))) errAt(n->line, "do-while condition must be bool");
        break;

    case N_FOR:
        pushScope();
        if (n->initStmt) semStmt(n->initStmt);
        if (n->cond && !condOk(semExpr(n->cond)))
            errAt(n->line, "for condition must be bool");
        if (n->update) semExpr(n->update);
        g_loopDepth++; g_breakable++;
        semStmt(n->body);
        g_loopDepth--; g_breakable--;
        popScope();
        break;

    case N_SWITCH: {
        DataType st = semExpr(n->cond);
        if (st != TY_INT && st != TY_CHAR && st != TY_ERROR)
            errAt(n->line, "switch expression must be int or char (got %s)", typeName(st));
        g_breakable++;
        for (Node *c = n->cases; c; c = c->next) {
            if (c->caseExpr) {
                DataType ct = semExpr(c->caseExpr);
                if (c->caseExpr->kind != N_INT_LIT && c->caseExpr->kind != N_CHAR_LIT)
                    errAt(c->line, "case label must be a constant integer or char");
                else if (!canAssign(st, ct) && !canAssign(ct, st))
                    errAt(c->line, "case label type mismatch");
            }
            for (Node *s = c->body; s; s = s->next) semStmt(s);
        }
        g_breakable--;
        break;
    }
    case N_RETURN: {
        if (!g_curFunc) { errAt(n->line, "'return' outside a function"); break; }
        Symbol *fs = lookupSym(g_curFunc);
        DataType rt = fs ? fs->retType : TY_VOID;
        if (n->init) {
            DataType t = semExpr(n->init);
            if (!canAssign(rt, t))
                errAt(n->line, "function '%s' returns %s but value is %s",
                      g_curFunc, typeName(rt), typeName(t));
        } else if (rt != TY_VOID) {
            errAt(n->line, "function '%s' must return a value", g_curFunc);
        }
        break;
    }
    case N_PRINT:
        for (Node *a = n->args; a; a = a->next) semExpr(a);
        break;

    case N_INPUT:
        for (Node *a = n->args; a; a = a->next) {
            if (a->kind != N_IDENT && a->kind != N_INDEX) {
                errAt(a->line, "input() requires a variable or array element");
                continue;
            }
            semExpr(a);
        }
        break;

    case N_BREAK:
        if (!g_breakable) errAt(n->line, "'break' outside loop/switch");
        break;
    case N_CONTINUE:
        if (!g_loopDepth) errAt(n->line, "'continue' outside loop");
        break;

    case N_EMPTY: break;

    default: semExpr(n); break;   /* expression statement */
    }
}

void semAnalyze(Node *prog) {
    pushScope();
    for (Node *s = prog->body; s; s = s->next) semStmt(s);
    popScope();
}
