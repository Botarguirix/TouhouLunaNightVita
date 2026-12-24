# Compilar desde cero

Necesitas tu copia de Steam de Touhou Luna Nights (app 851100, build 6049421), MSYS2 UCRT64 (gcc, cmake, ninja, SDL2, zlib, libvorbis, objdump), Python 3 con Pillow y VitaSDK. Nada de lo que sale de tu copia se puede publicar: todo queda en `work/`, que git ignora.

`$G` es la carpeta del juego (`.../steamapps/common/Touhou Luna Nights`). Las órdenes son de la terminal de MSYS2, desde la raíz del repositorio.

## 1. Traducir la lógica del juego
```bash
mkdir -p work/mixta
python tools/petable.py "$G/touhou_luna_nights.exe" work/mixta/gmltabla.json
objdump -d -M intel --no-show-raw-insn -j .text --stop-address=0xd11280 "$G/touhou_luna_nights.exe" > work/mixta/gml.txt
python tools/mixta/xlpe.py "$G/touhou_luna_nights.exe" work/mixta/gmltabla.json work/mixta/gml.txt motor/src/yyc.cpp work/mixta/gen
python tools/mixta/rapidas.py
```

## 2. Herramientas de PC y datos
```bash
cmake -S motor -B build/pc -G Ninja
ninja -C build/pc vsconv vsrunner
build/pc/vsconv.exe vsd "$G/data.win" work/out/vsdata
mkdir -p work/out/vsdata/fuentes && cp fuentes/*.ttf work/out/vsdata/fuentes/
```
Iconos de los logros (se bajan de Steam en tu máquina):
```bash
python -I tools/logros_iconos.py "/c/Program Files (x86)/Steam/appcache/stats/UserGameStatsSchema_851100.bin" work/out/vsdata/logros
```

## 3. VPK
```bash
cmake -S motor -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
ninja -C build/vita vsvita.vpk
```
La compilación de la lógica traducida tarda (unos 50 minutos).

## 4. Datos en la Vita
En `ux0:data/lunanights/`:

| Carpeta | Contenido |
|---|---|
| `vsdata/` | lo de `work/out/vsdata` |
| `game/` | `touhou_luna_nights.exe` (solo se leen sus datos) y la carpeta `data/` de tu copia |

Otra opción, solo para tu consola: `python tools/vpk_personal.py "$G" --musica` mete los datos dentro del VPK. **No compartir ese archivo.**

## Controles del port
- **START**: pausa del juego; ahí **triángulo** abre los logros.
- **SELECT + L + R**: menú MODS (explosiones, fuente, panel trasero, logros, trucos).

## Probar sin mandar botones desde fuera
`ux0:data/lunanights/save/botones.txt`: líneas `VUELTA MASCARA DURACION` (bits de `SceCtrl` en hexadecimal) para pulsar botones, y `cap VUELTA` para guardar la pantalla en `save/cap_VUELTA.bmp`. Sin ese archivo no hace nada.
