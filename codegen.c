#include "als.h"

/*
 * ALS Virtual Machine (AVM) instruction set
 * -----------------------------------------
 *  LOAD  Rd, x       Rd <- memory[x]
 *  STORE x, Rs       memory[x] <- Rs
 *  ADD/SUB/MUL/DIV   Rd, Rs      Rd <- Rd op Rs
 *  CMP   Rd, Rs      sets flags
 *  SETLT/SETGT/SETLE/SETGE/SETEQ/SETNE  Rd   Rd <- 0/1 from flags
 *  JMP   L           unconditional jump
 *  JZ    Rs, L       jump if Rs == 0
 *  JNZ   Rs, L       jump if Rs != 0
 *  PUSH  x  / POP     argument stack
 *  CALL  f, n        call f with n args, result in R0
 *  RET   [x]         return
 *  READ  Rd          read from stdin
 *  PRINT Rs          write to stdout
 *  LOADIDX  Rd, arr, Ri     Rd <- arr[Ri]
 *  STOREIDX arr, Ri, Rs     arr[Ri] <- Rs
 *  .ARRAY name, n    reserve n cells
 *  AND/OR/MOD Rd, Rs  Rd <- Rd op Rs        NOT/NEG Rd   Rd <- !Rd / -Rd
 *  POP   x           pop the argument stack into variable x (callee side)
 *
 * Calling convention: the caller PUSHes the arguments left-to-right and
 * issues CALL; the callee POPs them right-to-left into its parameters.  The
 * result comes back in R0.  CALL saves the caller's frame (its temporaries
 * t<N> and its locals "func$var") and RET restores it, so recursion works.
 * Function bodies are jumped over, so execution starts at the first
 * top-level statement.
 *
 * Registers: R0..R7. The simple allocator below uses the
 * "load-compute-store" scheme (every temp lives in memory).
 * A local register allocator can be layered on top later.
 */

static void pr(const char *fmt, ...);

#include <stdarg.h>
static void pr(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static const char *r0 = "R0", *r1 = "R1";

void generateTargetCode(void) {
    pr("\n===== Target Code (AVM) =====\n");
    for (Quad *q = g_ir_head; q; q = q->next) {
        if (q->dead) continue;
        switch (q->op) {

        case IR_FUNC_BEGIN: pr("\n  JMP __skip_%s\n.FUNC %s/%d\n%s:\n", q->res, q->res, q->aux, q->res); break;
        case IR_FUNC_END:   pr("  RET\n.ENDFUNC %s\n__skip_%s:\n", q->res, q->res); break;
        case IR_RECV:       pr("  POP %s\n", q->res); break;

        case IR_LABEL:      pr("%s:\n", q->res); break;
        case IR_GOTO:       pr("  JMP %s\n", q->res); break;
        case IR_IF_FALSE:   pr("  LOAD R0, %s\n  JZ R0, %s\n", q->a1, q->res); break;
        case IR_IF_TRUE:    pr("  LOAD R0, %s\n  JNZ R0, %s\n", q->a1, q->res); break;

        case IR_COPY:
            pr("  LOAD R0, %s\n  STORE %s, R0\n", q->a1, q->res);
            break;

        case IR_ADD: case IR_SUB: case IR_MUL: case IR_DIV: case IR_MOD:
        case IR_AND: case IR_OR: {
            const char *mn = "ADD";
            if (q->op == IR_SUB) mn = "SUB";
            if (q->op == IR_MUL) mn = "MUL";
            if (q->op == IR_DIV) mn = "DIV";
            if (q->op == IR_MOD) mn = "MOD";
            if (q->op == IR_AND) mn = "AND";
            if (q->op == IR_OR)  mn = "OR";
            pr("  LOAD R0, %s\n  %s R0, %s\n  STORE %s, R0\n",
               q->a1, mn, q->a2, q->res);
            break;
        }
        case IR_LT: case IR_GT: case IR_LE: case IR_GE: case IR_EQ: case IR_NE: {
            const char *mn = "SETLT";
            if (q->op == IR_GT) mn = "SETGT";
            if (q->op == IR_LE) mn = "SETLE";
            if (q->op == IR_GE) mn = "SETGE";
            if (q->op == IR_EQ) mn = "SETEQ";
            if (q->op == IR_NE) mn = "SETNE";
            pr("  LOAD R0, %s\n  CMP R0, %s\n  %s R0\n  STORE %s, R0\n",
               q->a1, q->a2, mn, q->res);
            break;
        }
        case IR_NOT:
            pr("  LOAD R0, %s\n  NOT R0\n  STORE %s, R0\n", q->a1, q->res);
            break;
        case IR_NEG:
            pr("  LOAD R0, %s\n  NEG R0\n  STORE %s, R0\n", q->a1, q->res);
            break;

        case IR_PARAM: pr("  PUSH %s\n", q->a1); break;
        case IR_CALL:
            pr("  CALL %s, %d\n  STORE %s, R0\n", q->a1, q->aux, q->res);
            break;
        case IR_RETURN:
            if (q->a1) pr("  RET %s\n", q->a1);
            else       pr("  RET\n");
            break;

        case IR_ARRAY_DECL:
            pr("  .ARRAY %s, %d\n", q->res, q->aux);
            break;
        case IR_ARRAY_LOAD:
            pr("  LOAD R1, %s\n  LOADIDX R0, %s, R1\n  STORE %s, R0\n",
               q->a2, q->a1, q->res);
            break;
        case IR_ARRAY_STORE:
            pr("  LOAD R1, %s\n  LOAD R0, %s\n  STOREIDX %s, R1, R0\n",
               q->a1, q->a2, q->res);
            break;

        case IR_PRINT: pr("  LOAD R0, %s\n  PRINT R0\n", q->a1); break;
        case IR_INPUT: pr("  READ R0\n  STORE %s, R0\n", q->res); break;
        }
        (void)r0; (void)r1;
    }
    pr("\n.HALT\n");
}
