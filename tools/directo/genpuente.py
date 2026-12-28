"""Genera puente.c (union del codigo directo con la capa) desde listas/ (solo direcciones) y motor/src/yyc.cpp.
No necesita el juego. Uso: genpuente.py salida.c"""
import hashlib, os, re, sys
T = os.path.dirname(os.path.abspath(__file__)); R = os.path.join(T, "..", "..")
lee = lambda *p: open(os.path.join(*p), encoding="utf-8").read()
tsv, natf = lee(T, "listas", "funciones.tsv"), lee(T, "listas", "nat.txt")
F = [(int(l.split()[0], 16), int(l.split()[1], 16)) for l in tsv.splitlines()]
fn = [a for a, _ in F]; idx = {a: k for k, a in enumerate(fn)}
ext = [int(l.split()[0], 16) for l in natf.splitlines()]
assert fn == sorted(fn) and not set(ext) & set(fn)
hay = {int(x, 16) for x in re.findall(r"\bE([0-9a-f]{6})\b", lee(R, "motor", "src", "yyc.cpp"))}
rap = [int(x, 16) for x in re.search(r"^F = '([0-9a-f ]+)'", lee(R, "tools", "mixta", "rapidas.py"), re.M)[1].split()]
esp_ = {int(g, 16): f"xl_guion(&c, {k})" for k, g in enumerate("40ba10 413f70 41d680 418e40 414510 412f80 41aea0".split(), 2)}
esp_.update({0x401000: "xl_suelo(&c)", 0x4059e0: "xl_colc(&c)", 0x406360: "xl_coll(&c)", 0x406d60: "xl_colr(&c)", 0x407760: "xl_colp(&c)"})
atajo = {a: f"(xl_rapidas && R_{a:x}(&c))" for a in rap if a in idx}
atajo.update(esp_)
nat = ext + sorted(atajo)          # el orden de g_dtab y el que usa el traductor
XI = "Ef81ba3 Ed46ca0 Ed34d50 Ed37310 Ed1a3a0 Ed1afb0 Ed1af30 E4048e0 Ed35c50 Ed35fa0".split()
o = ['/* generado por tools/directo/genpuente.py */', '#include "xlrt_pe.h"', '#include "xl_rapidas.h"', '#include "puente.h"',
     'int xl_suelo(CPU *c); int xl_guion(CPU *c, int k); void falta(const char *n);',
     '#define CPU_(e, x, y) CPU c; c.r[0] = 0; c.r[1] = (x); c.r[2] = (y); c.r[4] = (e); c.fcw = 0x27f; c.budget = 20000000; c.top = 0; for (int i = 0; i < 8; i++) c.st[i].used = 0',
     'extern uint32_t g_esp, g_ftop; extern double g_fpr[8];',
     '#define FPUSH(v) do { double v_ = (v); g_ftop = (g_ftop - 1u) & 7u; g_fpr[g_ftop] = v_; } while (0)',
     'static inline uint64_t sal(CPU *c) { g_esp = c->r[4]; if (__builtin_expect(c->st[c->top].used, 0)) FPUSH(st_d(c->st[c->top])); return c->r[0] | (uint64_t)c->r[2] << 32; }',
     'static uint64_t __attribute__((noinline)) motor(void (*f)(CPU *), uint32_t esp, uint32_t ecx, uint32_t edx) { xl_marca(esp); CPU_(esp, ecx, edx); f(&c); return sal(&c); }',
     '#undef XI_SLOW', '#define XI_SLOW(n, s) goto lento', f"dxfn DX_TRAD[{len(fn)}];"]
for a in ext:
    n = f"E{a:x}"
    if a not in hay:
        o.append(f'static uint64_t f_{a:x}(uint32_t e, uint32_t x, uint32_t y) {{ (void)x; (void)y; falta("{n}"); g_esp = e + 4; return 0; }}')
        continue
    o.append(f"void IMP_{n}(CPU *c);")
    o.append(f"static uint64_t f_{a:x}(uint32_t e, uint32_t x, uint32_t y) {{")
    if n in XI:
        o.append(f"    {{ uint32_t esp = e + 4, eax = 0, edx = y; XI_{n}(0); g_esp = esp; return eax | (uint64_t)edx << 32; }}\nlento:")
    o.append(f"    return motor(IMP_{n}, e, x, y); }}")
for a in sorted(atajo):
    o.append(f"static uint64_t f_{a:x}(uint32_t e, uint32_t x, uint32_t y) {{ xl_marca(e); CPU_(e, x, y); if ({atajo[a]}) return sal(&c); return DX_TRAD[{idx[a]}](e, x, y); }}")
todos = sorted(set(fn) | set(ext)); pos = {a: j for j, a in enumerate(todos)}
o.append(f"const uint32_t DX_N = {len(todos)};")
o.append("const uint32_t DX_ADDR[] = {" + ",".join(f"0x{a:x}u" for a in todos) + "};")
o.append("dxfn DX_FN[] = {" + ",".join(f"f_{a:x}" if a in atajo or a not in idx else "0" for a in todos) + "};")
for n in ("h_entry", "h_nat", "h_rtn0", "h_rtn4", "h_slow", "h_icall", "h_cvtt", "h_trap", "h_fld64", "h_fld32", "h_fstp64", "h_fstp32"):
    o.append(f"void {n}(void);")
o.append("const void *g_dtab[] = {h_entry,h_nat,h_rtn0,h_rtn4,h_slow,h_icall,h_cvtt,h_trap,h_fld64,h_fld32,h_fstp64,h_fstp32," + ",".join(f"f_{a:x}" for a in nat) + "};")
o.append(f"const uint32_t DX_NFN = {len(fn)}, DX_NNAT = {len(nat)};")
o.append("const uint32_t DX_LO[] = {" + ",".join(f"0x{a:x}u" for a, _ in F) + "};")
o.append("const uint32_t DX_HI[] = {" + ",".join(f"0x{b:x}u" for _, b in F) + "};")
o.append("const uint32_t DX_NAT[] = {" + ",".join(f"0x{a:x}u" for a in nat) + "};")
clave = hashlib.sha1("".join([tsv, natf, " ".join(f"{a:x}" for a in nat)] + [lee(T, n).replace("\r", "") for n in ("emit.c", "x86dec.c", "traduce.c")]).encode()).hexdigest()[:16]
o.append(f'const char DX_CLAVE[17] = "{clave}";')
# entradas desde el motor (las mismas que da xlpe.py)
o.append("void dx_enlaza(uint8_t *base, const uint32_t *off) { for (uint32_t k = 0; k < DX_NFN; k++) { DX_TRAD[k] = (dxfn)(uintptr_t)(base + off[k] - 8 + 1); }")
o.append("    for (uint32_t j = 0, k = 0; j < DX_N; j++) { while (k < DX_NFN && DX_LO[k] < DX_ADDR[j]) k++; if (!DX_FN[j]) DX_FN[j] = DX_TRAD[k]; } }")
o.append("static void entra(dxfn f, CPU *c) { uint64_t v = f(c->r[4], c->r[1], c->r[2]); c->r[0] = (uint32_t)v; c->r[2] = (uint32_t)(v >> 32); c->r[4] = g_esp; }")
# algunas las llama por su nombre el motor (atajos de yyc.cpp): esas no son static
usa = {int(x, 16) for x in re.findall(r"\bF_([0-9a-f]{6})\b", lee(R, "motor", "src", "yyc.cpp"))}
o += [("" if a in usa else "static ") + f"void F_{a:x}(CPU *c) {{ entra(DX_FN[{pos[a]}], c); }}" for a in fn]
o.append(f"const int XL_N = {len(fn)};")
o.append("const uint32_t XL_ADDR[] = {" + ",".join(f"0x{a:x}u" for a in fn) + "};")
o.append("void (*const XL_FN[])(CPU *) = {" + ",".join(f"F_{a:x}" for a in fn) + "};")
o.append(f"const char *XL_NAME[{len(fn)}];")
open(sys.argv[1], "w").write("\n".join(o) + "\n")
print(f"motor {len(ext)} (sin puente {len([a for a in ext if a not in hay])}); atajos {len(atajo)}; clave {clave}")
