"""Puntos de suelo de cada escenario para el recorrido (save/tour.txt), a partir de la capa collision_map de vsdata/capas.bin.
Uso: puntos_luna.py vsdata/capas.bin [PASO_PX] > tour.txt   (no escribe nada del juego en el repositorio: la salida va a work/)"""
import struct, sys
d = open(sys.argv[1], 'rb').read(); paso = int(sys.argv[2]) if len(sys.argv) > 2 else 640
p = 4; nbg, = struct.unpack_from('<I', d, p); p += 4
ts = [struct.unpack_from('<5I', d, p + 20 * k) for k in range(nbg)]; p += 20 * nbg
nr, = struct.unpack_from('<I', d, p); p += 4; offs = struct.unpack_from('<%dI' % nr, d, p)
NOMBRES = ['on', 'opening', 'title', 'load', 'gameover', 'stage00', 'stage01', 'stage02', 'stage03', 'stage04', 'stage05', 'stage06', 'tobecontinued', 'ending']
def capas(o):
    n, = struct.unpack_from('<I', d, o); o += 4
    for _ in range(n):
        ln, = struct.unpack_from('<I', d, o); o += 4; nm = d[o:o + ln].decode('utf-8', 'replace'); o += ln
        lid, ty, dep, x, y, vis, tset, w, h, bg = struct.unpack_from('<IIiffIiIIi', d, o); o += 40
        cel = struct.unpack_from('<%dI' % (w * h), d, o); o += 4 * w * h
        yield nm, x, y, tset, w, h, cel
salida = []
for r, o in enumerate(offs):
    if r >= len(NOMBRES) or not NOMBRES[r].startswith('stage') or not o: continue
    for nm, lx, ly, tset, w, h, cel in capas(o):
        if nm != 'collision_map': continue
        tw, th = ts[tset][0], ts[tset][1]
        sol = lambda cx, cy: 0 <= cx < w and 0 <= cy < h and (cel[cy * w + cx] & 0x7FFFF) != 0
        pts = []
        for cx in range(2, w - 2, max(1, paso // tw)):
            for cy in range(4, h - 1):
                # suelo bajo los pies y tres celdas libres encima (hueco para Sakuya), tambien a los lados
                if sol(cx, cy + 1) and sol(cx - 1, cy + 1) and sol(cx + 1, cy + 1) and not any(sol(cx + dx, cy - k) for k in range(0, 4) for dx in (-1, 0, 1)):
                    pts.append((int(lx + cx * tw + tw // 2), int(ly + (cy + 1) * th - 1)))
        print('# %s: %d puntos (celda %dx%d, capa %dx%d)' % (NOMBRES[r], len(pts), tw, th, w, h), file=sys.stderr)
        salida += ['%s %d %d' % (NOMBRES[r], x, y) for x, y in pts]
print('\n'.join(salida))
