"""abi.txt para banco.c: cuantos bytes quita cada funcion al volver (ret N). Uso: abi.py funciones.tsv DESENSAMBLADO.txt abi.txt"""
import bisect, re, sys
F = sorted(int(l.split()[0], 16) for l in open(sys.argv[1])); pop = {}
for l in open(sys.argv[2], encoding="utf-8", errors="replace"):
    m = re.match(r"^ +([0-9a-f]+):\tret(?:\s+0x([0-9a-f]+))?\s*$", l.rstrip())
    if m:
        i = bisect.bisect_right(F, int(m[1], 16)) - 1
        if i >= 0: pop.setdefault(F[i], int(m[2] or "0", 16))
open(sys.argv[3], "w").write("".join(f"{a:x} {pop.get(a, '-')}\n" for a in F))
