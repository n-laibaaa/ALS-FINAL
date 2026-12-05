# ALS compiler - bug-fix notes

Every fix below was found by reading the code, running it under AddressSanitizer / UBSan,
and checking compiled programs on a small AVM simulator (tools/avm_sim.py).
Run `make test` to repeat the checks.

## Bugs fixed
| # | File | Problem | Fix |
|---|------|---------|-----|
| 1 | tac.c / optimize.c | **Use-after-free**: a temp's name string was shared by the quad that defines it and the quad that uses it; the optimizer `free()`d it, corrupting output (`12 = 12`) | every quad now owns its own copy of each name |
| 2 | optimize.c | CSE reused `c*2` even after `c` was reassigned (only the result was checked, not the operands) | operands are checked for redefinition too |
| 3 | optimize.c | Propagation crossed function calls, but a call can modify globals | propagation of globals stops at a call |
| 4 | optimize.c | Optimizer ran once, so `2 + (3*4)` was only half folded | passes repeat until nothing changes (fixed point) |
| 5 | optimize.c | `isNumLit` used strtod, so a variable named `inf` / `nan` counted as a number | literal must start with a digit, `.` or `-digit` |
| 6 | tac.c / optimize.c | Float literals printed with `%g` (`2.0` -> `2`) so folding used integer division (`2.0/4` = 0) | floats always keep a `.`/exponent |
| 7 | tac.c | String literals containing `\n` put a raw newline in TAC/asm | strings are re-escaped |
| 8 | semantic.c | Shadowed / re-declared variables in nested scopes shared one storage name (`{int x=2;}` overwrote outer `x`) | unique mangled names (`x`, `x.1`, ...) |
| 9 | semantic.c | User variable named `t5` collided with compiler temp `t5` | such names are mangled to `t5@` |
| 10 | codegen.c / tac.c | Callee never received its arguments (no code popped the stack) | new `recv` TAC op -> `POP` in the callee |
| 11 | codegen.c | Function bodies sat inline, so execution fell into them | bodies are jumped over (`JMP __skip_f`) |
| 12 | codegen.c | Recursion impossible (all locals/temps were global storage) | AVM spec: CALL saves / RET restores the caller frame |
| 13 | parser.c | No way to write a function without a return value although `TY_VOID` existed | `void` keyword |
| 14 | semantic.c | Array name used as a scalar (`int q = arr;`) was accepted | error "array used without an index" |
| 15 | semantic.c | Constant array index out of range not detected | compile-time error |
| 16 | semantic.c | `bool == bool` rejected; cascading errors ("condition must be bool" after an undeclared variable) | `==`/`!=` on bool allowed; error types no longer cascade |
| 17 | optimize.c | `printBasicBlocks` used a fixed `int leader[4096]` (overflow on big programs) | dynamically sized; function starts are leaders |
| 18 | tac.c | `a[i] = v` used as an expression value yielded 0 | yields `v` |
| 19 | lexer.c / parser.c | `--tokens` printed the word TOKEN; `--ast` hid operators/types and printed FOR/CASE children in confusing order | real token classes, operators and types shown, sensible order |

## Additions (testing aids only)
* `--noopt` flag, to compare unoptimised and optimised code.
* `tools/avm_sim.py` - simulator for the AVM output.  `tests/` - 8 regression programs.

## NOT done (the remaining project work listed in the manual)
Phase 1 documents (BNF, Chomsky class), LL(1)/LR/SLR/CLR/LALR construction, DAGs, SDD/SDT,
CFG edges, loop / global / peephole optimisation, register allocation, instruction cost.
