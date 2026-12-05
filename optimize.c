#include "als.h"

/* compiler temporaries are named t0, t1, ... */
static int isTemp(const char *s) {
    if (!s || s[0] != 't' || !s[1]) return 0;
    for (int i = 1; s[i]; i++) if (s[i] < '0' || s[i] > '9') return 0;
    return 1;
}
/* a numeric literal starts with a digit, '.', or '-' followed by one of those.
 * (strtod alone would also accept identifiers such as "inf" and "nan") */
static int isNumLit(const char *s) {
    if (!s || !*s) return 0;
    const char *p = s;
    if (*p == '-') p++;
    if (!(*p >= '0' && *p <= '9') && *p != '.') return 0;
    char *end; strtod(s, &end);
    return *end == 0 && end != s;
}
/* storage that a called function can never modify (temps, locals, constants) */
static int callSafe(const char *s) {
    return isTemp(s) || isNumLit(s) || strchr(s, '$') != NULL || s[0] == '"';
}
static int defines(const Quad *q, const char *name) {
    if (!q->res || !name) return 0;
    switch (q->op) {
    case IR_LABEL: case IR_GOTO: case IR_IF_FALSE: case IR_IF_TRUE:
    case IR_PRINT: case IR_PARAM: case IR_RETURN:
    case IR_FUNC_BEGIN: case IR_FUNC_END: case IR_ARRAY_STORE:
        return 0;
    default:
        return strcmp(q->res, name) == 0;
    }
}

/* ---------- 1. constant folding ---------- */
static int constFolding(void) {
    int changes = 0;
    for (Quad *q = g_ir_head; q; q = q->next) {
        if (q->dead) continue;
        if (q->op < IR_ADD || q->op > IR_NE) continue;
        if (!isNumLit(q->a1) || !isNumLit(q->a2)) continue;

        double x = atof(q->a1), y = atof(q->a2), r = 0;
        int isInt = !strpbrk(q->a1, ".eE") && !strpbrk(q->a2, ".eE");
        switch (q->op) {
        case IR_ADD: r = x + y; break;
        case IR_SUB: r = x - y; break;
        case IR_MUL: r = x * y; break;
        case IR_DIV: if (y == 0) continue; r = isInt ? (double)((long)x / (long)y) : x / y; break;
        case IR_MOD: if ((long)y == 0) continue; r = (double)((long)x % (long)y); break;
        case IR_LT:  r = (x <  y); break;
        case IR_GT:  r = (x >  y); break;
        case IR_LE:  r = (x <= y); break;
        case IR_GE:  r = (x >= y); break;
        case IR_EQ:  r = (x == y); break;
        case IR_NE:  r = (x != y); break;
        default: continue;
        }
        char buf[64];
        if (q->op >= IR_LT)  sprintf(buf, "%d", (int)r);
        else if (isInt)      sprintf(buf, "%ld", (long)r);
        else {
            sprintf(buf, "%g", r);
            if (!strpbrk(buf, ".eEni")) strcat(buf, ".0");     /* stays a float */
        }

        q->op = IR_COPY;
        free(q->a2); q->a2 = NULL;
        free(q->a1); q->a1 = xstrdup(buf);
        changes++;
    }
    return changes;
}

/* ---------- 2. constant propagation / 3. copy propagation ----------
 * Both walk forward inside one straight-line region and stop at labels,
 * jumps and function boundaries.  A call may change global variables, so
 * a propagation involving a global also stops at a call.                     */
static int propagate(int wantConst) {
    int changes = 0;
    for (Quad *q = g_ir_head; q; q = q->next) {
        if (q->dead || q->op != IR_COPY || !q->a1) continue;
        int isC = isNumLit(q->a1);
        if (isC != wantConst) continue;
        int global = !callSafe(q->res) || !callSafe(q->a1);

        for (Quad *p = q->next; p; p = p->next) {
            if (p->dead) continue;
            if (p->op == IR_LABEL || p->op == IR_GOTO ||
                p->op == IR_FUNC_BEGIN || p->op == IR_FUNC_END) break;
            if (p->op == IR_CALL && global) break;
            if (p->op != IR_CALL) {                       /* a1 of a call is the function name */
                if (p->a1 && !strcmp(p->a1, q->res)) { free(p->a1); p->a1 = xstrdup(q->a1); changes++; }
            }
            if (p->a2 && !strcmp(p->a2, q->res)) { free(p->a2); p->a2 = xstrdup(q->a1); changes++; }
            if (defines(p, q->res) || (!isC && defines(p, q->a1))) break;
        }
    }
    return changes;
}

/* ---------- 4. common subexpression elimination (per basic block) ---------- */
static int cse(void) {
    int changes = 0;
    Quad *start = g_ir_head;
    for (Quad *q = g_ir_head; q; q = q->next) {
        if (q->op == IR_LABEL || q->op == IR_GOTO || q->op == IR_IF_FALSE ||
            q->op == IR_IF_TRUE || q->op == IR_CALL || q->op == IR_FUNC_BEGIN ||
            q->op == IR_FUNC_END) { start = q->next; continue; }

        if (q->dead || q->op < IR_ADD || q->op > IR_NE) continue;
        if (!q->a1 || !q->a2) continue;

        for (Quad *p = start; p && p != q; p = p->next) {
            if (p->dead || p->op != q->op || !p->a1 || !p->a2) continue;
            if (strcmp(p->a1, q->a1) || strcmp(p->a2, q->a2)) continue;

            /* the earlier result and both of its operands must be untouched in between */
            int ok = 1;
            for (Quad *k = p->next; k && k != q; k = k->next) {
                if (k->dead) continue;
                if (defines(k, p->res) || defines(k, p->a1) || defines(k, p->a2)) { ok = 0; break; }
            }
            if (!ok) continue;

            q->op = IR_COPY;
            free(q->a2); q->a2 = NULL;
            free(q->a1); q->a1 = xstrdup(p->res);
            changes++;
            break;
        }
    }
    return changes;
}

/* ---------- 5. dead code elimination ---------- */
static int deadCode(void) {
    int changes = 0, again = 1;
    while (again) {
        again = 0;
        for (Quad *q = g_ir_head; q; q = q->next) {
            if (q->dead) continue;
            if (!q->res || !isTemp(q->res)) continue;
            if (q->op == IR_CALL || q->op == IR_ARRAY_LOAD || q->op == IR_INPUT)
                continue;                        /* potential side effects */

            int used = 0;
            for (Quad *p = g_ir_head; p; p = p->next) {
                if (p == q || p->dead) continue;
                if ((p->a1 && !strcmp(p->a1, q->res)) ||
                    (p->a2 && !strcmp(p->a2, q->res))) { used = 1; break; }
            }
            if (!used) { q->dead = 1; again = 1; changes++; }
        }
    }
    return changes;
}

/* run every pass until nothing changes (a fixed point) */
void optimizeAll(void) {
    for (int round = 0; round < 50; round++) {
        int c = 0;
        c += constFolding();     /* fold literal arithmetic                   */
        c += propagate(1);       /* constant propagation                      */
        c += propagate(0);       /* copy propagation                          */
        c += cse();              /* reuse equal expressions in a block        */
        c += deadCode();         /* drop unused temporaries                   */
        if (!c) break;
    }
}

/* ---------- basic block / CFG report ---------- */
void printBasicBlocks(void) {
    printf("\n===== Basic Blocks =====\n");
    int n = 0, blockNo = 1, total = 0;
    Quad *q;
    for (q = g_ir_head; q; q = q->next) total++;
    int *leader = (int *)calloc((size_t)total + 2, sizeof(int));
    if (!leader) { fprintf(stderr, "out of memory\n"); exit(1); }

    if (g_ir_head) leader[0] = 1;
    for (n = 0, q = g_ir_head; q; q = q->next, n++) {
        if (q->op == IR_FUNC_BEGIN) leader[n] = 1;
        if (q->op == IR_GOTO || q->op == IR_IF_FALSE || q->op == IR_IF_TRUE ||
            q->op == IR_RETURN || q->op == IR_FUNC_END) {
            const char *lbl = NULL;
            if (q->op == IR_GOTO || q->op == IR_IF_FALSE || q->op == IR_IF_TRUE) lbl = q->res;
            int m = 0;
            for (Quad *p = g_ir_head; p && lbl; p = p->next, m++) {
                if (p->op == IR_LABEL && !strcmp(p->res, lbl)) { leader[m] = 1; break; }
            }
            if (q->next) leader[n + 1] = 1;
        }
    }
    n = 0;
    for (q = g_ir_head; q; q = q->next, n++) {
        if (q->dead) continue;
        if (leader[n]) {
            if (n) printf("\n");
            printf("B%d (leader: ", blockNo++);
            if (q->op == IR_LABEL) printf("%s)\n", q->res);
            else printf("quad #%d)\n", n);
        }
        switch (q->op) {
        case IR_LABEL:      printf("  %s:\n", q->res); break;
        case IR_GOTO:       printf("  goto %s\n", q->res); break;
        case IR_IF_FALSE:   printf("  ifFalse %s goto %s\n", q->a1, q->res); break;
        case IR_IF_TRUE:    printf("  ifTrue %s goto %s\n", q->a1, q->res); break;
        case IR_FUNC_BEGIN: printf("  func %s/%d:\n", q->res, q->aux); break;
        case IR_FUNC_END:   printf("  endfunc %s\n", q->res); break;
        case IR_PARAM:      printf("  param %s\n", q->a1); break;
        case IR_RECV:       printf("  recv %s\n", q->res); break;
        case IR_CALL:       printf("  %s = call %s, %d\n", q->res, q->a1, q->aux); break;
        case IR_RETURN:
            if (q->a1) printf("  return %s\n", q->a1);
            else       printf("  return\n");
            break;
        case IR_ARRAY_DECL: printf("  array %s[%d]\n", q->res, q->aux); break;
        case IR_ARRAY_LOAD: printf("  %s = %s[%s]\n", q->res, q->a1, q->a2); break;
        case IR_ARRAY_STORE:printf("  %s[%s] = %s\n", q->res, q->a1, q->a2); break;
        case IR_PRINT:      printf("  print %s\n", q->a1); break;
        case IR_INPUT:      printf("  input %s\n", q->res); break;
        case IR_COPY:       printf("  %s = %s\n", q->res, q->a1); break;
        case IR_NOT:        printf("  %s = !%s\n", q->res, q->a1); break;
        case IR_NEG:        printf("  %s = -%s\n", q->res, q->a1); break;
        default:
            printf("  %s = %s %s %s\n", q->res, q->a1,
                   irName(q->op), q->a2 ? q->a2 : "");
            break;
        }
    }
    free(leader);
}
