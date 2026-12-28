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

## 2. Herramientas de PC y datos (opcional)
La Vita puede preparar los datos sola (paso 4). Esto sirve para probar en el PC.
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
ninja -C build/vita vsvita.vpk       # para jugar: ignora los archivos de prueba de save/
ninja -C build/vita vspruebas.vpk    # el mismo programa con recorridos, botones automáticos y comparaciones
```
La compilación de la lógica traducida tarda (unos 50 minutos).

## 4. Datos en la Vita
Copia el contenido de tu carpeta de Steam a `ux0:data/lunanights/game/`: `data.win`, `touhou_luna_nights.exe` y la carpeta `data/`. Instala el VPK y abre el juego: **la primera vez la Vita comprueba tu copia y prepara los datos ella misma** (alrededor de un minuto y medio a 500 MHz, con barra de progreso; hacen falta 80 MB libres). Si se corta, sigue donde iba al volver a abrirlo.

| Carpeta en `ux0:data/lunanights/` | Contenido |
|---|---|
| `game/` | tu copia de Steam. Después de preparar los datos se puede borrar `data.win`; el `.exe` y `data/` se siguen usando |
| `vsdata/` | lo que prepara la Vita. También se puede hacer en el PC (paso 2) y copiarlo |
| `vsdata/logros/` | opcional: iconos de los logros |
| `vsdata/fuentes/` | opcional: letras `.ttf` tuyas. Las 15 del port ya van en el VPK |

## Todo de una vez (VPK personal)
`python tools/vpk_personal.py "<carpeta del juego>"` comprueba la versión, traduce, compila y deja `build/personal/lunanights_personal.vpk`; al final dice qué lleva. Los datos del juego no van dentro del VPK: quedan en `work/para_la_vita/data` para copiarlos a `ux0:`. **No compartir el VPK ni los datos.**

**Icono, LiveArea y pantalla de carga:** salen de `motor/vita/arte/`. Para usar los tuyos, pon la misma estructura en `motor/vita/sce_sys_personal/` (fuera de git; `carga.png` de 960×544, los demás PNG de 8 bits con paleta).

**Pantalla inicial:** solo volumen e idioma (cruceta), y cualquier botón empieza. `save/sininicial` vuelve a la del juego de PC.

## Controles del port
- **START**: pausa del juego; ahí **triángulo** abre los logros.
- **SELECT + L + R**: menú MODS (explosiones, fuente, panel trasero, logros, trucos).

## Probar sin mandar botones desde fuera
`ux0:data/lunanights/save/botones.txt`: líneas `VUELTA MASCARA DURACION` (bits de `SceCtrl` en hexadecimal) para pulsar botones, y `cap VUELTA` para guardar la pantalla en `save/cap_VUELTA.bmp`. Sin ese archivo no hace nada.
