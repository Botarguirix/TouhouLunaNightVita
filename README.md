# Touhou Luna Nights en PS Vita

Port personal en desarrollo. Usa los archivos de tu propia copia legal de Steam (app 851100, build 6049421); esta carpeta no debe publicarse con datos del juego ni código traducido.

- **Estado y próximos pasos: [docs/ROADMAP.md](docs/ROADMAP.md)**
- [Compilar desde cero y preparar los datos](docs/COMPILAR.md)
- [Viabilidad y medidas](VIABILIDAD_LUNA_NIGHTS.md)
- [Cómo funciona el puente](PUENTE_YYC.md)

## Cómo conseguir el juego en la Vita (Windows)

**No hay VPK para descargar.** El VPK lleva la lógica del juego traducida, así que cada persona genera el suyo desde su copia. La [release](https://github.com/Botarguirix/TouhouLunaNightVita/releases) trae la herramienta.

Hace falta: tu copia de Steam (app 851100, build 6049421), [MSYS2](https://www.msys2.org), [VitaSDK](https://vitasdk.org) y Python. En la Vita, las librerías habituales de homebrew; ver [Compilar desde cero](docs/COMPILAR.md).

1. Descomprime `TouhouLunaNights-herramienta-v1.2.0.zip` en una ruta sin espacios.
2. Ejecuta `python tools/vpk_personal.py "<carpeta del juego>"`. Comprueba la versión, traduce y compila; tarda una hora o más.
3. Copia `work/para_la_vita/data` a la raíz de `ux0:` e instala `build/personal/lunanights_personal.vpk`. La primera vez la Vita prepara los datos (alrededor de un minuto y medio).

`CONVERTIR.bat` (doble clic) hace la misma conversión y deja el resultado en `work/para_la_vita`.

Versión admitida (SHA-256):

- `touhou_luna_nights.exe`: `866d17df7f00819d99fe1954fcf6e47c223483c50aa116a17683bc49e2a291f0`
- `data.win`: `73d2e0b439f445a74f33411b09a13a01f7de50a58765f3e06a3f867560356d2e`

El VPK personal lleva el motor, la lógica de tu copia traducida y los atajos de velocidad del repositorio. No lleva los datos del juego. Para imágenes propias de LiveArea y carga, ponlas en `motor/vita/sce_sys_personal/`. **No compartas el VPK ni los datos.**

El icono, el LiveArea y la imagen de carga de `motor/vita/arte/` son arte de Touhou Luna Nights, propiedad de sus autores; la licencia MIT del repositorio no los cubre.

## Estado: versión 1.2.0 (28-12-2026)

- Menús, partida nueva, guardar y cargar, diálogos y las siete zonas (stage00 a stage06) funcionan en la Vita.
- Recorrido de 156 puntos, a 444 MHz (medido el 25-12): **153 a 60 pasos/s y los otros tres a 59**. stage06 pierde fotogramas de dibujo sueltos.
- Jefes: los nueve a 60 pasos/s en pruebas de 20 s (versión 97).
- Combate más cargado que se ha probado (stage00, 28-12, 444 MHz, una pasada): el juego sigue a 60 pasos/s; el dibujo baja a 45 fps durante un segundo y a 56 en otro.
- **Sin comprobar:** una partida completa de principio a fin, 60 minutos seguidos y el VPK de `vpk_personal.py` instalado tal cual (se probó su versión de pruebas). Una vez se quedó parado al arrancar (roadmap, 1.23): si pasa, ciérralo y vuelve a abrirlo.

## Cómo está hecho

- `motor/src`: motor propio en C++ (dibujo con vitaGL, sonido, salas, colisiones).
- El código del juego (GameMaker YYC, x86) se traduce a C en `work/mixta/gen` (no se publica) y llama al motor a través de un puente (`motor/src/yyc.cpp`).
- Las texturas se leen, descomprimen y copian a la GPU en un hilo aparte; el hilo principal solo reserva la textura.

## Compilar

```
# PC (pruebas): MSYS2 UCRT64
ninja -C build/pc vsrunner
# Vita: VitaSDK
ninja -C build/vita        # -> build/vita/vsvita.vpk
```

Si se regenera `work/mixta/gen` con `xlpe.py`, ejecutar después `python tools/mixta/rapidas.py`.

## Probar

- PC, misma partida con y sin cambios (estado e imágenes): `bash work/comparar_surf.sh <nombre>`.
- Vita (reservar antes la consola, ver `_VitaComun`): `PERFIL=no bash tools/prueba_vita.sh <n> [minutos]`. `TOUR=work/save_vita_a` o `_b` eligen otras zonas.
- Comparar dos recorridos de la Vita: `python tools/comparar_recorridos.py work/vitaA.log work/vitaB.log`.

## Interruptores

Todos los atajos de velocidad se apagan a la vez con un archivo `save/sinrapidas` (en la Vita, `ux0:data/lunanights/save`). En PC, por separado: `VS_PUENTE`, `VS_PUNTOS`, `VS_SALTO`, `VS_RECORTE` (`=0` apaga, `=2` comprueba contra el camino de siempre) y `VS_SONIDOVIEJO=1`.
