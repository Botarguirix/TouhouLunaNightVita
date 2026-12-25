"""Engancha los atajos de motor/src/xl_rapidas.h en work/mixta/gen (repetible; ejecutar tras regenerar con xlpe.py)."""
import re, glob
# 491ab0 (doble + RValue) no se engancha: esta en xl_008.c (4,5 MB, casi 8 minutos de compilacion; compila bien) y se usa poco
F = '4058d0 404790 404a40 4053d0 404fa0 405520 4056d0 405310 404e90 404f00 404ba0 404cb0 404b00 404c40 404df0 404d50 40b930 424ec0 40b9a0 413ed0 40d660 788b40 482610 412b60 412d10 41a8e0'.split()
SIN_FL = ('404df0', '404d50', '41a8e0', '788b40', '482610', '491ab0')   # el original deja sin iniciar el campo +8 del resultado
hechas = set()
for p in sorted(glob.glob('work/mixta/gen/xl_*.c')):
    s = o = open(p, encoding='utf8', newline='').read()
    for f in F:
        a = f'void F_{f}(CPU *c) {{'
        if a not in s: continue
        hechas.add(f)
        if a + ' XL_RAPIDA' not in s: s = s.replace(a, f"{a} XL_RAPIDA({f}, {int(f in SIN_FL)});")
    if 'void F_401000(CPU *c) {' in s and 'xl_colsalta' not in s:   # TestCollision: principio de cada vuelta del bucle de tipos
        assert s.count('L4014cc:;') == 1; s = s.replace('L4014cc:;', 'L4014cc:; xl_colsalta(esp + 0x458u, esp + 0x468u, esp + 0x488u, esp + 0x478u, LD32(ebp + 8u));')
    # el script entero en C++ (declaracion aqui y no en xl_rapidas.h para no recompilar toda la logica)
    if 'void F_401000(CPU *c) {' in s and 'xl_suelo' not in s: s = s.replace('void F_401000(CPU *c) {', 'void F_401000(CPU *c) { extern int xl_suelo(CPU *c); if (xl_suelo(c)) return;')
    # guiones pequenos que usa casi todo (pause_code, theworld, slow_motion, frameout, dir360, homing360, mp_sweeper): xl_guion en yyc.cpp
    for k, f in enumerate(('40ba10', '413f70', '41d680', '418e40', '414510', '412f80', '41aea0'), 2):   # sin360 y cos360 (0 y 1) ya tienen XL_RAPIDA
        a = f'void F_{f}(CPU *c) {{'
        if a in s and a + ' extern int xl_guion' not in s: s = s.replace(a, a + f' extern int xl_guion(CPU *c, int k); if (xl_guion(c, {k})) return;')
    for f, n in (('4059e0', 'xl_colc'), ('406360', 'xl_coll'), ('406d60', 'xl_colr'), ('407760', 'xl_colp')):   # scripts collision_c/l/r/p: atajos nativos en yyc.cpp
        if f'void F_{f}(CPU *c) {{' in s and n + '(c)' not in s: s = s.replace(f'void F_{f}(CPU *c) {{', f'void F_{f}(CPU *c) {{ if ({n}(c)) return;')
    # elemento de array para escribir: camino rapido en linea XI_Ed35c50 (xlrt_pe.h); xlat.py ya lo genera asi
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_Ed35c50\(c\); LOADK\(\1\);', r'XI_Ed35c50(\1);', s)
    # real a entero (las explosiones lo llaman ~900 veces por fotograma): XI_Ed37310 en linea
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_Ed37310\(c\); LOADK\(\1\);', r'XI_Ed37310(\1);', s)
    # lectura de variable con tabla directa (~1600 por fotograma): XI_Ed1a3a0 en linea
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_Ed1a3a0\(c\); LOADK\(\1\);', r'XI_Ed1a3a0(\1);', s)
    # lectura de global por objetivo (-5): XI_Ed1afb0 en linea
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_Ed1afb0\(c\); LOADK\(\1\);', r'XI_Ed1afb0(\1);', s)
    # escritura de variable con tabla directa: XI_Ed1af30 en linea
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_Ed1af30\(c\); LOADK\(\1\);', r'XI_Ed1af30(\1);', s)
    # liberar valor sin texto ni array: XI_E4048e0 en linea
    s = re.sub(r'esp -= 4; ST32\(esp, (0x[0-9a-f]+u)\); SAVE\(\); IMP_E4048e0\(c\); LOADK\(\1\);', r'XI_E4048e0(\1);', s)
    if s != o and 'xl_rapidas.h' not in s: s = re.sub(r'(#include "[^"]+"\r?\n)', r'\1#include "xl_rapidas.h"\n', s, count=1)
    if s != o: open(p, 'w', encoding='utf8', newline='').write(s); print('enganchado', p)
assert hechas == set(F), set(F) - hechas
