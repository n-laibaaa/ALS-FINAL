#!/usr/bin/env python3
"""
Tiny simulator for the ALS Virtual Machine (AVM) - a TEST HARNESS, not part of the compiler.
Usage:  ./als prog.als --asm | python3 tools/avm_sim.py [input values...]
It reads the AVM listing printed by `als --asm`, executes it, and prints what the
program prints (one PRINT instruction per output line).
"""
import sys, re

def split_args(s):
    out, cur, q, esc = [], "", False, False
    for ch in s:
        if q:
            cur += ch
            if esc: esc = False
            elif ch == "\\": esc = True
            elif ch == '"': q = False
        elif ch == '"': q = True; cur += ch
        elif ch == ",": out.append(cur.strip()); cur = ""
        else: cur += ch
    if cur.strip(): out.append(cur.strip())
    return out

def unescape(t):
    return (t[1:-1].replace("\\n", "\n").replace("\\t", "\t")
            .replace('\\"', '"').replace("\\\\", "\\"))

def load(listing):
    code, labels = [], {}
    on = False
    for raw in listing.splitlines():
        line = raw.strip()
        if line.startswith("===== Target Code"): on = True; continue
        if not on or not line: continue
        if line.startswith(".FUNC") or line.startswith(".ENDFUNC"): continue
        m = re.match(r'^([A-Za-z_][\w$.@]*):$', line)
        if m: labels[m.group(1)] = len(code); continue
        parts = line.split(None, 1)
        code.append((parts[0], split_args(parts[1]) if len(parts) > 1 else []))
    return code, labels

LOCAL = re.compile(r'^t\d+$|\$')

def run(code, labels, inputs, maxsteps=2_000_000):
    mem, arrays, reg, stack, calls, out = {}, {}, {}, [], [], []
    flags = (0, 0)
    num = re.compile(r'^-?(\d+\.?\d*|\.\d+)([eE][-+]?\d+)?$')
    def val(x):
        if x.startswith('"'): return unescape(x)
        if num.match(x):
            return float(x) if re.search(r'[.eE]', x) else int(x)
        if x in reg: return reg[x]
        if x not in mem: raise RuntimeError(f"read of uninitialised variable {x}")
        return mem[x]
    def div(a, b):
        if isinstance(a, int) and isinstance(b, int):
            q = abs(a) // abs(b); return q if (a >= 0) == (b >= 0) else -q
        return a / b
    pc, steps = 0, 0
    while pc < len(code):
        steps += 1
        if steps > maxsteps: raise RuntimeError("step limit exceeded")
        op, a = code[pc]; pc += 1
        if op == ".HALT": break
        elif op == "LOAD": reg[a[0]] = val(a[1])
        elif op == "STORE": mem[a[0]] = reg[a[1]]
        elif op in ("ADD", "SUB", "MUL", "DIV", "MOD", "AND", "OR"):
            x, y = reg[a[0]], val(a[1])
            reg[a[0]] = {"ADD": lambda: x + y, "SUB": lambda: x - y, "MUL": lambda: x * y,
                         "DIV": lambda: div(x, y),
                         "MOD": lambda: int(x - y * int(div(x, y))),
                         "AND": lambda: int(bool(x) and bool(y)),
                         "OR":  lambda: int(bool(x) or bool(y))}[op]()
        elif op == "CMP": flags = (reg[a[0]], val(a[1]))
        elif op.startswith("SET"):
            x, y = flags
            reg[a[0]] = int({"LT": x < y, "GT": x > y, "LE": x <= y, "GE": x >= y,
                             "EQ": x == y, "NE": x != y}[op[3:]])
        elif op == "NOT": reg[a[0]] = int(not reg[a[0]])
        elif op == "NEG": reg[a[0]] = -reg[a[0]]
        elif op == "JMP": pc = labels[a[0]]
        elif op == "JZ":
            if reg[a[0]] == 0: pc = labels[a[1]]
        elif op == "JNZ":
            if reg[a[0]] != 0: pc = labels[a[1]]
        elif op == "PUSH": stack.append(val(a[0]))
        elif op == "POP": mem[a[0]] = stack.pop()
        elif op == "CALL":
            calls.append((pc, {k: v for k, v in mem.items() if LOCAL.search(k)}))
            pc = labels[a[0]]
        elif op == "RET":
            if a: reg["R0"] = val(a[0])
            if not calls: break
            pc, saved = calls.pop()
            for k in [k for k in mem if LOCAL.search(k)]: del mem[k]
            mem.update(saved)
        elif op == "READ": reg[a[0]] = inputs.pop(0)
        elif op == "PRINT":
            v = reg[a[0]]
            out.append(("%g" % v) if isinstance(v, float) else str(v))
        elif op == ".ARRAY": arrays[a[0]] = [0] * int(a[1])
        elif op == "LOADIDX":
            i = reg[a[2]]
            if not 0 <= i < len(arrays[a[1]]): raise RuntimeError(f"index {i} out of range for {a[1]}")
            reg[a[0]] = arrays[a[1]][i]
        elif op == "STOREIDX":
            i = reg[a[1]]
            if not 0 <= i < len(arrays[a[0]]): raise RuntimeError(f"index {i} out of range for {a[0]}")
            arrays[a[0]][i] = reg[a[2]]
        else: raise RuntimeError(f"unknown instruction {op}")
    return out

if __name__ == "__main__":
    ins = [int(x) if re.fullmatch(r'-?\d+', x) else float(x) for x in sys.argv[1:]]
    code, labels = load(sys.stdin.read())
    print("\n".join(run(code, labels, ins)))
