#include "als.h"

Quad *g_ir_head = NULL;
static Quad *g_ir_tail = NULL;

static int g_tmp = 0, g_lbl = 0;
static char *g_breakLbl = NULL, *g_contLbl = NULL;

static char *newTemp(void) {
    char b[32]; sprintf(b, "t%d", g_tmp++);
    return xstrdup(b);
}
static char *newLabel(void) {
    char b[32]; sprintf(b, "L%d", g_lbl++);
    return xstrdup(b);
}

static Quad *emit(IROp op, char *res, char *a1, char *a2) {
    Quad *q = (Quad *)xmalloc(sizeof(Quad));
    memset(q, 0, sizeof *q);
    q->op = op; q->res = res; q->a1 = a1; q->a2 = a2;
    if (g_ir_tail) g_ir_tail->next = q; else g_ir_head = q;
    g_ir_tail = q;
    return q;
}

const char *irName(IROp op) {
    switch (op) {
    case IR_ADD: return "+";   case IR_SUB: return "-";
    case IR_MUL: return "*";   case IR_DIV: return "/";
    case IR_MOD: return "%";   case IR_LT:  return "<";
    case IR_GT:  return ">";   case IR_LE:  return "<=";
    case IR_GE:  return ">=";  case IR_EQ:  return "==";
    case IR_NE:  return "!=";  case IR_AND: return "&&";
    case IR_OR:  return "||";  case IR_NOT: return "!";
    case IR_NEG: return "neg"; case IR_COPY:return "=";
    default: return "?";
    }
}

static IROp binOp(TokenType t) {
    switch (t) {
    case T_PLUS:  return IR_ADD;  case T_MINUS: return IR_SUB;
    case T_STAR:  return IR_MUL;  case T_SLASH: return IR_DIV;
    case T_PERCENT:return IR_MOD; case T_LT:    return IR_LT;
    case T_GT:    return IR_GT;   case T_LE:    return IR_LE;
    case T_GE:    return IR_GE;   case T_EQ:    return IR_EQ;
    case T_NE:    return IR_NE;   case T_AND:   return IR_AND;
    case T_OR:    return IR_OR;   default:      return IR_ADD;
    }
}

/* ---------- expression code generation ---------- */
static char *genExpr(Node *n) {
    switch (n->kind) {
    case N_INT_LIT:   { char b[32]; sprintf(b, "%d", n->intVal);        return xstrdup(b); }
    case N_FLOAT_LIT: { char b[64]; sprintf(b, "%g", n->floatVal);
                        if (!strpbrk(b, ".eEni")) strcat(b, ".0");   /* keep it a float */
                        return xstrdup(b); }
    case N_CHAR_LIT:  { char b[32]; sprintf(b, "%d", (int)n->charVal);  return xstrdup(b); }
    case N_BOOL_LIT:  return xstrdup(n->boolVal ? "1" : "0");
    case N_STRING_LIT: {
        char *b = (char *)xmalloc(strlen(n->strVal) * 2 + 3), *w = b;
        *w++ = '"';
        for (const char *r = n->strVal; *r; r++) {          /* re-escape for printing */
            if (*r == '\n')      { *w++ = '\\'; *w++ = 'n'; }
            else if (*r == '\t') { *w++ = '\\'; *w++ = 't'; }
            else if (*r == '\\'){ *w++ = '\\'; *w++ = '\\'; }
            else if (*r == '"')  { *w++ = '\\'; *w++ = '"'; }
            else *w++ = *r;
        }
        *w++ = '"'; *w = 0;
        return b;
    }
    case N_IDENT:
        return xstrdup(n->sym ? n->sym->mangled : n->name);

    case N_INDEX: {
        char *idx = genExpr(n->index);
        char *t   = newTemp();
        emit(IR_ARRAY_LOAD, xstrdup(t), xstrdup(n->sym->mangled), idx);
        return t;
    }
    case N_CALL: {
        int argc = 0;
        for (Node *a = n->args; a; a = a->next) {
            char *v = genExpr(a);
            emit(IR_PARAM, NULL, v, NULL);
            argc++;
        }
        char *t = newTemp();
        Quad *q = emit(IR_CALL, xstrdup(t), xstrdup(n->name), NULL);
        q->aux = argc;
        return t;
    }
    case N_UNOP: {
        char *a = genExpr(n->left);
        char *t = newTemp();
        emit(n->op == T_NOT ? IR_NOT : IR_NEG, xstrdup(t), a, NULL);
        return t;
    }
    case N_BINOP: {
        char *l = genExpr(n->left);
        char *r = genExpr(n->right);
        char *t = newTemp();
        emit(binOp(n->op), xstrdup(t), l, r);
        return t;
    }
    case N_ASSIGN: {
        char *v = genExpr(n->right);
        if (n->left->kind == N_IDENT) {
            char *dst = xstrdup(n->left->sym->mangled);
            emit(IR_COPY, dst, v, NULL);
            return xstrdup(dst);
        } else {
            char *idx = genExpr(n->left->index);
            emit(IR_ARRAY_STORE, xstrdup(n->left->sym->mangled), idx, v);
            return xstrdup(v);
        }
    }
    default:
        return xstrdup("0");
    }
}

/* ---------- statement code generation ---------- */
static void genStmt(Node *n) {
    if (!n) return;
    switch (n->kind) {
    case N_VAR_DECL:
        if (n->isArray) {
            Quad *q = emit(IR_ARRAY_DECL, xstrdup(n->sym->mangled), NULL, NULL);
            q->aux = n->arrSize;
            int i = 0;
            for (Node *e = n->args; e; e = e->next, i++) {
                char *v = genExpr(e);
                char ib[32]; sprintf(ib, "%d", i);
                emit(IR_ARRAY_STORE, xstrdup(n->sym->mangled), xstrdup(ib), v);
            }
        } else if (n->init) {
            char *v = genExpr(n->init);
            emit(IR_COPY, xstrdup(n->sym->mangled), v, NULL);
        }
        break;

    case N_BLOCK:
        for (Node *s = n->body; s; s = s->next) genStmt(s);
        break;

    case N_FUNC_DECL: {
        int pc = 0;
        for (Node *p = n->args; p; p = p->next) pc++;
        Quad *q = emit(IR_FUNC_BEGIN, xstrdup(n->name), NULL, NULL);
        q->aux = pc;
        {   /* args are pushed left-to-right, so the callee pops right-to-left */
            char **pn = (char **)xmalloc(sizeof(char *) * (pc ? pc : 1));
            int k = 0;
            for (Node *p = n->args; p; p = p->next) pn[k++] = p->sym->mangled;
            for (k = pc - 1; k >= 0; k--) emit(IR_RECV, xstrdup(pn[k]), NULL, NULL);
            free(pn);
        }
        genStmt(n->body);
        emit(IR_FUNC_END, xstrdup(n->name), NULL, NULL);
        break;
    }
    case N_IF: {
        char *c = genExpr(n->cond);
        char *lelse = newLabel(), *lend = newLabel();
        emit(IR_IF_FALSE, xstrdup(lelse), c, NULL);
        genStmt(n->then);
        if (n->els) emit(IR_GOTO, xstrdup(lend), NULL, NULL);
        emit(IR_LABEL, xstrdup(lelse), NULL, NULL);
        if (n->els) {
            genStmt(n->els);
            emit(IR_LABEL, xstrdup(lend), NULL, NULL);
        }
        break;
    }
    case N_WHILE: {
        char *lstart = newLabel(), *lend = newLabel();
        emit(IR_LABEL, xstrdup(lstart), NULL, NULL);
        char *c = genExpr(n->cond);
        emit(IR_IF_FALSE, xstrdup(lend), c, NULL);

        char *sBreak = g_breakLbl, *sCont = g_contLbl;
        g_breakLbl = lend; g_contLbl = lstart;
        genStmt(n->body);
        g_breakLbl = sBreak; g_contLbl = sCont;

        emit(IR_GOTO, xstrdup(lstart), NULL, NULL);
        emit(IR_LABEL, xstrdup(lend), NULL, NULL);
        break;
    }
    case N_DO_WHILE: {
        char *lstart = newLabel(), *lend = newLabel(), *lcont = newLabel();
        emit(IR_LABEL, xstrdup(lstart), NULL, NULL);

        char *sBreak = g_breakLbl, *sCont = g_contLbl;
        g_breakLbl = lend; g_contLbl = lcont;
        genStmt(n->body);
        g_breakLbl = sBreak; g_contLbl = sCont;

        emit(IR_LABEL, xstrdup(lcont), NULL, NULL);
        char *c = genExpr(n->cond);
        emit(IR_IF_FALSE, xstrdup(lend), c, NULL);
        emit(IR_GOTO, xstrdup(lstart), NULL, NULL);
        emit(IR_LABEL, xstrdup(lend), NULL, NULL);
        break;
    }
    case N_FOR: {
        if (n->initStmt) genStmt(n->initStmt);
        char *lstart = newLabel(), *lend = newLabel(), *lcont = newLabel();
        emit(IR_LABEL, xstrdup(lstart), NULL, NULL);
        if (n->cond) {
            char *c = genExpr(n->cond);
            emit(IR_IF_FALSE, xstrdup(lend), c, NULL);
        }
        char *sBreak = g_breakLbl, *sCont = g_contLbl;
        g_breakLbl = lend; g_contLbl = lcont;
        genStmt(n->body);
        g_breakLbl = sBreak; g_contLbl = sCont;

        emit(IR_LABEL, xstrdup(lcont), NULL, NULL);
        if (n->update) { char *u = genExpr(n->update); (void)u; }
        emit(IR_GOTO, xstrdup(lstart), NULL, NULL);
        emit(IR_LABEL, xstrdup(lend), NULL, NULL);
        break;
    }
    case N_SWITCH: {
        char *t = genExpr(n->cond);
        char *lend = newLabel(), *ldef = NULL;

        for (Node *c = n->cases; c; c = c->next) {
            c->label = newLabel();
            if (!c->caseExpr) { ldef = c->label; continue; }
            char *cv = genExpr(c->caseExpr);
            char *tt = newTemp();
            emit(IR_EQ, xstrdup(tt), xstrdup(t), cv);
            emit(IR_IF_TRUE, xstrdup(c->label), tt, NULL);
        }
        emit(IR_GOTO, xstrdup(ldef ? ldef : lend), NULL, NULL);

        char *sBreak = g_breakLbl;
        g_breakLbl = lend;
        for (Node *c = n->cases; c; c = c->next) {
            emit(IR_LABEL, xstrdup(c->label), NULL, NULL);
            for (Node *s = c->body; s; s = s->next) genStmt(s);
        }
        g_breakLbl = sBreak;

        emit(IR_LABEL, xstrdup(lend), NULL, NULL);
        break;
    }
    case N_RETURN:
        emit(IR_RETURN, NULL, n->init ? genExpr(n->init) : NULL, NULL);
        break;

    case N_PRINT:
        for (Node *a = n->args; a; a = a->next) {
            char *v = genExpr(a);
            emit(IR_PRINT, NULL, v, NULL);
        }
        break;

    case N_INPUT:
        for (Node *a = n->args; a; a = a->next) {
            if (a->kind == N_IDENT) {
                emit(IR_INPUT, xstrdup(a->sym->mangled), NULL, NULL);
            } else if (a->kind == N_INDEX) {
                char *tmp = newTemp();
                emit(IR_INPUT, xstrdup(tmp), NULL, NULL);
                char *idx = genExpr(a->index);
                emit(IR_ARRAY_STORE, xstrdup(a->sym->mangled), idx, xstrdup(tmp));
            }
        }
        break;

    case N_BREAK:
        if (g_breakLbl) emit(IR_GOTO, xstrdup(g_breakLbl), NULL, NULL);
        break;
    case N_CONTINUE:
        if (g_contLbl) emit(IR_GOTO, xstrdup(g_contLbl), NULL, NULL);
        break;

    case N_EMPTY:
        break;

    default:
        (void)genExpr(n);        /* expression statement */
        break;
    }
}

void genProgram(Node *prog) {
    for (Node *s = prog->body; s; s = s->next) genStmt(s);
}

/* ---------- pretty printer ---------- */
void printIR(const char *title) {
    printf("\n===== %s =====\n", title);
    for (Quad *q = g_ir_head; q; q = q->next) {
        if (q->dead) continue;
        switch (q->op) {
        case IR_LABEL:      printf("%s:\n", q->res); break;
        case IR_GOTO:       printf("    goto %s\n", q->res); break;
        case IR_IF_FALSE:   printf("    ifFalse %s goto %s\n", q->a1, q->res); break;
        case IR_IF_TRUE:    printf("    ifTrue  %s goto %s\n", q->a1, q->res); break;
        case IR_COPY:       printf("    %s = %s\n", q->res, q->a1); break;
        case IR_FUNC_BEGIN: printf("\nfunc %s/%d:\n", q->res, q->aux); break;
        case IR_FUNC_END:   printf("endfunc %s\n", q->res); break;
        case IR_PARAM:      printf("    param %s\n", q->a1); break;
        case IR_RECV:       printf("    recv %s\n", q->res); break;
        case IR_CALL:       printf("    %s = call %s, %d\n", q->res, q->a1, q->aux); break;
        case IR_RETURN:
            if (q->a1) printf("    return %s\n", q->a1);
            else       printf("    return\n");
            break;
        case IR_ARRAY_DECL: printf("    array %s[%d]\n", q->res, q->aux); break;
        case IR_ARRAY_LOAD: printf("    %s = %s[%s]\n", q->res, q->a1, q->a2); break;
        case IR_ARRAY_STORE:printf("    %s[%s] = %s\n", q->res, q->a1, q->a2); break;
        case IR_PRINT:      printf("    print %s\n", q->a1); break;
        case IR_INPUT:      printf("    input %s\n", q->res); break;
        case IR_NOT:        printf("    %s = !%s\n", q->res, q->a1); break;
        case IR_NEG:        printf("    %s = -%s\n", q->res, q->a1); break;
        default:
            printf("    %s = %s %s %s\n", q->res, q->a1,
                   irName(q->op), q->a2 ? q->a2 : "");
            break;
        }
    }
}
