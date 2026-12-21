"""Traduce a C la logica YYC (x86) del ejecutable de Windows, con el traductor de Momodora (xlat.py, copia en tools/).
Uso: xlpe.py JUEGO.exe gmltabla.json DESENSAMBLADO.txt PUENTE.cpp SALIDA [INSTRUCCIONES_POR_ARCHIVO]
  gmltabla.json: nombre gml_* -> direccion (tools/petable.py). DESENSAMBLADO: objdump -d -M intel --no-show-raw-insn del tramo gml.
Lo generado deriva del juego: solo en work/."""
import bisect, json, os, re, struct, sys

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(AQUI, ".."))
import xlat  # noqa: E402

exe, tabla, dis, capa, out = sys.argv[1:6]
per_file = int(sys.argv[6]) if len(sys.argv) > 6 else 12000
os.makedirs(out, exist_ok=True)

# imagen en memoria (para las tablas de switch)
e = open(exe, "rb").read()
pe = struct.unpack_from("<I", e, 60)[0]
ns = struct.unpack_from("<H", e, pe + 6)[0]
so = pe + 24 + struct.unpack_from("<H", e, pe + 20)[0]
BASE = struct.unpack_from("<I", e, pe + 52)[0]
img = bytearray(0x1600000)
for k in range(ns):
    vs, va, rs, ro = struct.unpack_from("<4I", e, so + 40 * k + 8)
    img[BASE + va:BASE + va + min(rs, vs)] = e[ro:ro + min(rs, vs)]
xlat.IMAGE, xlat.WBASE, xlat.WEND = bytes(img), 0, len(img)

gml = json.load(open(tabla))
names = {v: k for k, v in gml.items()}
# tramos fuera de lo traducido: los hace el puente aunque esten en el tramo del juego
NATIVAS = {0x4048E0, 0x405990}

raw = []
for l in open(dis, encoding="utf-8", errors="replace"):
    m = re.match(r"^ +([0-9a-f]+):\t(.*)$", l.rstrip())
    if not m:
        continue
    t = re.sub(r"^(?:(?:data16|bnd|cs|addr16|notrack) )+", "", m[2].split("<")[0].split("#")[0].strip())
    op, _, x = t.partition(" ")
    x = x.strip()
    if op in ("rep", "repz", "repnz"):
        o2, _, x = x.partition(" ")
        op, x = op + " " + o2, x.strip()
    if op in ("call",) or (op.startswith("j")):
        x = re.sub(r"^0x([0-9a-f]+)$", lambda q: q[1].zfill(8), x)
    if op == "nop" or op.startswith("data16"):
        op, x = "nop", ""
    x = x.replace("es:[", "[").replace("ds:[", "[")
    raw.append((int(m[1], 16), op, x))
raw = [(a, (raw[i + 1][0] if i + 1 < len(raw) else a + 1) - a, op, x) for i, (a, op, x) in enumerate(raw)]
addrs = [r[0] for r in raw]
lo, hi = addrs[0], addrs[-1]
aset = set(addrs)

# entradas: funciones con nombre y destinos de call directos dentro del tramo
ent = {a for a in names if a in aset}
for a, n, op, x in raw:
    if op == "call" and xlat.is_addr(x):
        t = int(x, 16)
        if t in aset:
            ent.add(t)
ent -= NATIVAS
srt = sorted(ent | NATIVAS)
funcs = {}
for i, s in enumerate(srt):
    if s in NATIVAS:
        continue
    f = srt[i + 1] if i + 1 < len(srt) else hi + 1
    funcs[s] = raw[bisect.bisect_left(addrs, s):bisect.bisect_left(addrs, f)]

ext = set(NATIVAS)
for a, n, op, x in raw:
    if op in ("call", "jmp") and xlat.is_addr(x):
        t = int(x, 16)
        if t not in aset or t in NATIVAS:
            ext.add(t)
plt = {a: f"E{a:x}" for a in ext}
xlat.TRAP_IMPORTS = set()
xlat.NATIVE_IMPORTS = set(plt.values())

F, bad, need, ninstr = {}, {}, set(), 0
for s in sorted(funcs):
    ins = funcs[s]
    # jmp en cola al motor: call + ret
    ins = [(a, n, op, x) for a, n, op, x in ins]
    f = xlat.Func(s, ins, funcs, plt)
    if f.err:
        bad[s] = f.err
        continue
    F[s] = f
    ninstr += len(f.reach)
    need |= f.imports
allfn = sorted(set(F) | set(bad))
for s in allfn:
    names.setdefault(s, f"sub_{s:x}")
src = open(capa, encoding="utf-8", errors="replace").read() if os.path.exists(capa) else ""
have = set(re.findall(r"\b(?:IMPL|X)\((E[0-9a-f]+)\b", src))
decl = ["/* generado por xlpe.py: deriva del juego, solo local */", "#pragma once", '#include "xlrt_pe.h"', "void falta(const char *n);"]
decl += [f"void IMP_{n}(CPU *c);" for n in sorted(need)] + [f"void F_{s:x}(CPU *c);" for s in allfn]
open(os.path.join(out, "xl_decl.h"), "w").write("\n".join(decl) + "\n")
for v in os.listdir(out):
    if re.match(r"xl_\d+\.c$", v):
        os.remove(os.path.join(out, v))
nfile, cur, size = 0, [], 0


def flush():
    global nfile, cur, size
    if cur:
        body = ['#include "xl_decl.h"'] + [F[s].emit().replace(f"static void F_{s:x}", f"void F_{s:x}", 1) for s in cur]
        open(os.path.join(out, f"xl_{nfile:03d}.c"), "w").write("\n".join(body) + "\n")
        nfile, cur, size = nfile + 1, [], 0


for s in sorted(F):
    cur.append(s)
    size += len(F[s].reach)
    if size >= per_file:
        flush()
flush()
fal = ['#include "xl_decl.h"'] + [f'void F_{s:x}(CPU *c) {{ (void)c; falta("{names[s]} (no traducible)"); }}' for s in bad]
fal += [f'void IMP_{n}(CPU *c) {{ (void)c; falta("{n}"); }}' for n in sorted(need - have)]
open(os.path.join(out, "xl_faltan.c"), "w").write("\n".join(fal) + "\n")
tab = ['#include "xl_decl.h"', f"const int XL_N = {len(allfn)};",
       "const uint32_t XL_ADDR[] = {" + ",".join(f"0x{s:x}u" for s in allfn) + "};",
       "void (*const XL_FN[])(CPU *) = {" + ",".join(f"F_{s:x}" for s in allfn) + "};",
       "const char *const XL_NAME[] = {" + ",".join(f'"{names[s]}"' for s in allfn) + "};"]
open(os.path.join(out, "xl_tabla.c"), "w").write("\n".join(tab) + "\n")
print(f"funciones {len(allfn)} (no traducibles {len(bad)}); instrucciones {ninstr}; archivos {nfile}; motor {len(need)} (sin implementar {len(need - have)})")
import collections
for k, v in collections.Counter(bad.values()).most_common(20):
    print("  ", v, k, [names[s] for s in bad if bad[s] == k][:3])
print("sin implementar:", *sorted(need - have))
