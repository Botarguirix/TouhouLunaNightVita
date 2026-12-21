"""Exe de GameMaker YYC (Windows x86): tabla nombre -> funcion del juego y tamano aproximado de su codigo. Uso: yyc.py juego.exe. Solo lee."""
import struct, sys, re
e = open(sys.argv[1], 'rb').read(); pe = struct.unpack_from('<I', e, 60)[0]; ns = struct.unpack_from('<H', e, pe + 6)[0]; base = struct.unpack_from('<I', e, pe + 52)[0]; so = pe + 24 + struct.unpack_from('<H', e, pe + 20)[0]
S = {e[so+40*k:so+40*k+8].rstrip(b'\0').decode('latin1'): struct.unpack_from('<4I', e, so + 40 * k + 8) for k in range(ns)}
va = lambda o: next((base + a + o - r for vs, a, rs, r in S.values() if r <= o < r + rs), 0)
N = {va(m.start()): m[0][:-1].decode() for m in re.finditer(rb'gml_\w+\0', e) if e[m.start() - 1] == 0}
t = S['.text']; lo, hi = base + t[1], base + t[1] + t[0]; F = {}
for nm in ('.rdata', '.data'):
    vs, a, rs, r = S[nm]; w = struct.unpack_from('<%dI' % (rs // 4), e, r)
    for k in range(len(w) - 1):
        if w[k] in N and lo <= w[k + 1] < hi: F[w[k + 1]] = N[w[k]]
f = sorted(F); print('nombres', len(N), 'funciones con direccion', len(f))
if f: tam = [min(b - a, 200000) for a, b in zip(f, f[1:])]; print('codigo del juego aprox KiB', sum(tam) // 1024, 'tramo', (f[-1] - f[0]) // 1024, 'mayor', sorted(((s, F[a]) for s, a in zip(tam, f)), reverse=True)[:3])
