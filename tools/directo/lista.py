"""Lista de funciones y de llamadas al motor para directo.c, desde lo mismo que usa xlpe.py.
Uso: lista.py gmltabla.json DESENSAMBLADO.txt funciones.tsv nat.txt      (la salida deriva del juego: a work/)"""
import json, re, sys
tabla, dis, out, nat = sys.argv[1:5]
NATIVAS = {0x4048E0, 0x405990}
gml = {v for v in json.load(open(tabla)).values()}
addrs, calls, jumps = [], set(), set()
for l in open(dis, encoding="utf-8", errors="replace"):
    m = re.match(r"^ +([0-9a-f]+):\t(\S+)\s*(?:0x)?([0-9a-f]+)?\s*$", l.rstrip())
    a = re.match(r"^ +([0-9a-f]+):", l)
    if not a:
        continue
    addrs.append(int(a[1], 16))
    if m and m[3] and m[2] in ("call", "jmp"):
        (calls if m[2] == "call" else jumps).add(int(m[3], 16))
aset, hi = set(addrs), addrs[-1] + 1
ent = ((gml | calls) & aset) - NATIVAS
srt = sorted(ent | NATIVAS)
with open(out, "w") as f:
    for i, s in enumerate(srt):
        if s not in NATIVAS:
            f.write(f"{s:x}\t{(srt[i + 1] if i + 1 < len(srt) else hi):x}\t0\tgml\n")
ext = NATIVAS | {t for t in calls | jumps if t not in aset}
open(nat, "w").write("".join(f"{a:x} fn 0 t\n" for a in sorted(ext)))
print(f"funciones {len(ent)}; llamadas al motor {len(ext)}")
