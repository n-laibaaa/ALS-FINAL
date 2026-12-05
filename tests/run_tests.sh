#!/bin/sh
# For every tests/*.als: compile with and without optimisation, run both on the AVM
# simulator and require identical output (and, if a .expected file exists, a match).
cd "$(dirname "$0")/.." || exit 1
make -s || exit 1
fail=0
for f in tests/*.als; do
    exp="${f%.als}.expected"
    inp="${f%.als}.in"; args=""; [ -f "$inp" ] && args=$(cat "$inp")
    ./als "$f" --asm --noopt 2>&1 | python3 tools/avm_sim.py $args > /tmp/_o1.txt 2>&1
    ./als "$f" --asm         2>&1 | python3 tools/avm_sim.py $args > /tmp/_o2.txt 2>&1
    if ! cmp -s /tmp/_o1.txt /tmp/_o2.txt; then echo "FAIL (opt changes behaviour): $f"; fail=1; continue; fi
    if [ -f "$exp" ] && ! cmp -s /tmp/_o1.txt "$exp"; then echo "FAIL (wrong output): $f"; diff /tmp/_o1.txt "$exp" | head -5; fail=1; continue; fi
    echo "ok   $f"
done
exit $fail
