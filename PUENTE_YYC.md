# Luna Nights: cómo se ejecuta la lógica del juego

Referencia técnica del puente ([motor/src/yyc.cpp](motor/src/yyc.cpp)). Vale para el ejecutable de Steam build 6049421; el puente rechaza otras versiones.

## Camino

1. `tools/mixta/xlpe.py` traduce las 2298 funciones `gml_*` (y 30 auxiliares) de x86 a C en `work/mixta/gen`. Ninguna quedó sin traducir.
2. Ese C trabaja sobre una memoria propia con `.rdata` y `.data` del ejecutable, más un montón y una pila (`motor/src/xlrt_pe.h`).
3. Las llamadas al motor original (`IMPL(E<dirección>)`) las atiende `yyc.cpp` con las funciones del motor propio.

Si se cambia qué `IMPL` existen, hay que ejecutar otra vez `xlpe.py`; reescribe todo el C y obliga a recompilarlo (unos 20 minutos).

## Formatos en memoria

| Cosa | Formato |
|---|---|
| RValue | 16 bytes: valor (8), flags, tipo. 0 real, 1 texto, 2 array, 5 sin definir, 7 int32, 10 int64, 13 bool |
| Texto | `{char*, refs, longitud}` |
| Array | `{refs, filas*, dueño, -, nfilas}`; fila `{longitud, datos*}`; índice = fila * 32000 + columna |
| Instancia | `{vtable, casillas*}`. Con casillas = 0 se llama a `vtable[1]` (thiscall, 1 argumento, lo retira quien recibe) |
| Variables del juego | Casilla fija puesta por el compilador; nombres en `0x10e6668`–`0x10ea490`. Por identificador: casilla + 100000 |
| Variables integradas | Las de esa tabla con número `0xffffffff`; las rellena el puente |
| Funciones integradas | Tabla `0x10ec3a8`–`0x10ec8a8` (160); el puente pone el número |
| Global | Puntero en `0x117d930` |

## Particularidades

- Cada objeto tiene un evento **PreCreate** (tipo 14) con sus variables iniciales: se lanza antes de Create.
- El código de instancia de sala es `gml_RoomCC_<sala>_<n>_Create`, con n contado desde el primero de la sala.
- **El suelo es un mapa de tiles** (`collision_map`, capa invisible): `TestCollision` usa `tilemap_get_at_pixel`. Capas y mapas van en `vsdata/capas.bin` ([motor/src/fn_luna.cpp](motor/src/fn_luna.cpp)).
- Los diálogos se leen de `data/dial*.txt` en las salas previas: saltar directo a `stage00` da errores de array que no son del puente.

## Funciones del motor original ya identificadas

`d1a3a0/d1af30` leer/escribir variable · `d34fb0/d1acc0` por objeto · `d1afb0/d1b1b0` por objeto, casilla directa · `d46ca0` comparar · `d377b0` a real · `d35fa0` a bool · `d37310` a int32 · `d37410` a int64 · `d34d50` función integrada · `d35480/d349f0` poner texto · `d35c50` casilla de array · `d34cb0` unir textos · `d388f0` número por texto · `d38130` valor a texto · `d35050/d35390/d34f80` with · `f81cc0` fmod · `f81ba3` div · `d11280` división de 64 bits · `d11330` reserva de pila · `d562b0` max · `d565f0` min · `d56250` cos · `d664f0` show_debug_message. El resto, en la tabla `YYGS` de `yyc.cpp`.

## Pendiente conocido

`gpu_set_fog` (siluetas de color), `draw_surface_general`, `ini_section_exists` y `file_text_open_append` están vacías. Los 3 shaders no se han convertido.
