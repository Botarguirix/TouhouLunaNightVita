# Touhou Luna Nights en PS Vita

Port personal en desarrollo. Usa los archivos de tu propia copia legal de Steam (app 851100, build 6049421); esta carpeta no debe publicarse con datos del juego ni código traducido.

- **Estado y próximos pasos: [docs/ROADMAP.md](docs/ROADMAP.md)**
- [Compilar desde cero y preparar los datos](docs/COMPILAR.md)
- [Viabilidad y medidas](VIABILIDAD_LUNA_NIGHTS.md)
- [Cómo funciona el puente](PUENTE_YYC.md)

## Forma rápida (Windows)

1. Instala [MSYS2](https://www.msys2.org) y [VitaSDK](https://vitasdk.org), y ten tu copia de Steam (build 6049421).
2. Haz doble clic en `CONVERTIR.bat`. Tarda una hora o más.
3. Sigue `work/para_la_vita/LEEME.txt`. La primera vez que abras el juego, la propia Vita prepara los datos (alrededor de un minuto y medio).

El VPK y los datos que salen son solo para uso personal: no los compartas.

## Estado (21-12-2026, medido en la Vita PCH-1101)

- Menús, partida nueva, introducción, diálogos y las siete zonas (stage00 a stage06) funcionan en el recorrido de prueba.
- stage00 a stage05: **60 pasos/s en los 139 puntos medidos**, sin perfilador, tal como se juega.
- stage06: 60 pasos/s en sus 17 puntos, con el fondo animado recortado a la mitad de líneas (`VS_RECORTE=0` o `save/sinrapidas` lo dejan completo).
- Sin probar aún: jefes, parada del tiempo y una partida jugada de verdad.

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
