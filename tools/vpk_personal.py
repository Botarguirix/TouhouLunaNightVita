"""VPK personal para la consola propia: el de build/vita mas los datos del juego. NO COMPARTIR.
Uso: vpk_personal.py <carpeta del juego> [--musica]   (desde la carpeta del proyecto)"""
import glob, os, shutil, sys, zipfile
J = sys.argv[1]; musica = '--musica' in sys.argv; sal = 'build/personal/luna_personal.vpk'
os.makedirs('build/personal', exist_ok=True); shutil.copyfile('build/vita/vsvita.vpk', sal)
with zipfile.ZipFile(sal, 'a', zipfile.ZIP_STORED) as z:
    for d, _, fs in os.walk('work/out/vsdata'):
        for f in fs: p = os.path.join(d, f); z.write(p, 'vsdata/' + os.path.relpath(p, 'work/out/vsdata').replace(os.sep, '/'))
    z.write(J + '/touhou_luna_nights.exe', 'game/touhou_luna_nights.exe')
    for f in glob.glob(glob.escape(J) + '/data/*'):
        if f.endswith('.txt') or musica: z.write(f, 'game/data/' + os.path.basename(f))
print(sal, os.path.getsize(sal) >> 20, 'MB')
