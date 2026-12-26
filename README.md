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

## Estado: versión 1.0 (25-12-2026)

- Menús, partida nueva, guardar y cargar, diálogos y las siete zonas (stage00 a stage06) funcionan en la Vita.
- Escenarios, a 444 MHz, la velocidad normal de la consola: **153 de 156 puntos a 60 pasos/s y los otros tres a 59**. stage06 pierde fotogramas de dibujo sueltos.
- Jefes: los nueve a 60 pasos/s en pruebas de 20 s (versión 97).
- La Vita prepara los datos del juego en el primer arranque.
- **Sin comprobar:** una partida completa de principio a fin y 60 minutos seguidos. Una vez se quedó parado al arrancar (roadmap, 1.23): si pasa, ciérralo y vuelve a abrirlo.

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
