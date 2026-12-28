"""VPK personal, desde TU copia de Steam del juego. Deriva del juego: NO COMPARTIR.
Uso: python tools/vpk_personal.py "<carpeta del juego>"

Comprueba la version por SHA-256, convierte y compila con tools/convertir/convertir.sh (MSYS2 UCRT64 + VitaSDK) y deja
build/personal/lunanights_personal.vpk. Los datos del juego no van dentro del VPK (la Vita los lee de ux0:data/lunanights):
quedan en work/para_la_vita/data. Imagenes propias de LiveArea y carga: motor/vita/sce_sys_personal/ (fuera de git)."""
import hashlib, os, shutil, subprocess, sys, zipfile

SHA = {'touhou_luna_nights.exe': '866d17df7f00819d99fe1954fcf6e47c223483c50aa116a17683bc49e2a291f0',
       'data.win': '73d2e0b439f445a74f33411b09a13a01f7de50a58765f3e06a3f867560356d2e'}
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def falla(m):
    sys.exit('NO SE PUDO CONTINUAR: ' + m)


if len(sys.argv) != 2:
    sys.exit(__doc__)
juego = os.path.abspath(sys.argv[1])
for nombre, sha in SHA.items():
    ruta = os.path.join(juego, nombre)
    if not os.path.isfile(ruta):
        falla('falta ' + ruta)
    h = hashlib.sha256()
    with open(ruta, 'rb') as f:
        for trozo in iter(lambda: f.read(1 << 20), b''):
            h.update(trozo)
    if h.hexdigest() != sha:
        falla(nombre + ' no es de la version admitida (Steam, app 851100, build 6049421)')

msys = os.environ.get('MSYS2', r'C:\msys64')
bash = os.path.join(msys, 'usr', 'bin', 'bash.exe')
if not os.path.isfile(bash):
    falla('no esta MSYS2 en %s (instalalo o define MSYS2)' % msys)
entorno = dict(os.environ, MSYSTEM='UCRT64', CHERE_INVOKING='1')
if subprocess.call([bash, '-l', 'tools/convertir/convertir.sh', juego.replace('\\', '/')], cwd=RAIZ, env=entorno):
    falla('el convertidor ha fallado (ver work/convertir.log)')

sal = os.path.join(RAIZ, 'build', 'personal', 'lunanights_personal.vpk')
os.makedirs(os.path.dirname(sal), exist_ok=True)
shutil.copyfile(os.path.join(RAIZ, 'work', 'para_la_vita', 'lunanights.vpk'), sal)

propio = os.path.isdir(os.path.join(RAIZ, 'motor', 'vita', 'sce_sys_personal'))
with zipfile.ZipFile(sal) as z:
    archivos = len(z.namelist())
print()
print('VPK: %s (%.1f MB, %d archivos)' % (sal, os.path.getsize(sal) / 1e6, archivos))
print('Lleva: el motor, la logica de TU copia traducida y los atajos nativos del repositorio.')
print('LiveArea y carga: ' + ('las tuyas (motor/vita/sce_sys_personal)' if propio else 'las del repositorio (motor/vita/arte)'))
print('NO lleva los datos del juego: copia %s a la raiz de ux0:' % os.path.join(RAIZ, 'work', 'para_la_vita', 'data'))
print('No compartas el VPK ni los datos.')
