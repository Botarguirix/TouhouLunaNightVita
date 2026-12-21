# Touhou Luna Nights en PS Vita: viabilidad

Fecha: 2026-12-08. Steam: app 851100, build 6049421. Cómo funciona por dentro: [PUENTE_YYC.md](PUENTE_YYC.md).

## Veredicto: viable, seguir

La prueba decisiva (mover a Sakuya en el primer escenario) pasó en PC y el mismo programa arranca en una Vita real (PCH-1010).

| Comprobado | PC | Vita |
|---|---|---|
| Menús, partida nueva, introducción y diálogos | sí | sí |
| Caminar y bajar la cuesta | sí | sí |
| Saltar y atacar | sí | sin ver |
| Música, parada del tiempo, jefes, otros niveles | sin probar | sin probar |

## Rendimiento en Vita (444 MHz, con música)

Medido el 2026-12-09, instalación 9.

| Momento | fps | Lógica + dibujo | Inicio del día → ahora |
|---|---|---|---|
| Menús | 60 | – | – |
| Nivel 1, sin diálogo | 55–58 | 10–11 ms + 5 ms | lógica 13 → 10–11 ms |
| Nivel 1, con diálogo | 43–51 (al principio 7–25) | ~11 ms + ~11 ms | eventos 27 → 19,6 ms |
| Introducción, con diálogo | 52–58 | 7–12 ms | – |

Mejoras de la traducción (todo el código, `tools/xlat.py` y `motor/src/xlrt_pe.h`):
- Base de memoria desplazada (`gmemb = gmem - WBASE`): cada acceso usa la dirección del invitado tal cual, sin cargar una constante de 32 bits. El código ARM baja de 43 a 33 MB; lógica −20 a −25 %.
- Sin presupuesto antibloqueo en la Vita (lo sigue vigilando el PC).
- Tras cada llamada solo se recargan eax, ecx, edx y esp (ebx, ebp, esi y edi vuelven intactos por convenio). El PC lo comprueba en cada llamada: 0 fallos en 174 000 sitios del recorrido. −1 a −3 %.
- División entera, comparación de dos reales y real a booleano resueltos en línea, sin pasar por el puente. −5 %.
- Antes: atajos para `string_length`, `string_char_at`, `collision_point` contra objetos ausentes y la cámara; lógica con -O2.

Medidor: `save/yycperfil` con un 1 apunta cada 5 segundos los eventos más caros (con un 2 también las funciones integradas, pero triplica el tiempo). En PC, `YYC_CUENTA=<fotograma>` cuenta las llamadas internas de ese fotograma.
Memoria: pico de 90 MiB de los 130 reservados.

## Datos

| Dato | Valor |
|---|---|
| Motor | GameMaker Studio 2, YYC x86 de 32 bits, sin bytecode |
| Código del juego | 2298 funciones, todas traducidas a C; 43 MiB de programa en Vita |
| Función mayor | Step del jugador, 295 KiB |
| Resolución | 640x360 |
| Datos convertidos | 40 MiB, más 234 MiB de música |

## Siguiente

Ver [docs/ROADMAP.md](docs/ROADMAP.md): el siguiente objetivo alcanzable es la fase 1 (primer escenario completo en la Vita a 60 pasos/s).
