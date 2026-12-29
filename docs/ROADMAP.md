# Touhou Luna Nights PS Vita · ROADMAP

Actualizado: 28-12-2026. Release: **v1.2.1** (28-12, sin VPK; herramienta del VPK personal adjunta). Última medida del recorrido de 156 puntos: 25-12, con la precarga de texturas (1.22), a 500 MHz en la .75 y a **444 MHz** en la .79. Jefes: 25-12, en la .79 (versión 97).
Cómo funciona: [PUENTE_YYC.md](../PUENTE_YYC.md) · Viabilidad: [VIABILIDAD_LUNA_NIGHTS.md](../VIABILIDAD_LUNA_NIGHTS.md) · Reglas y lecciones comunes: `D:\Proyectos\_VitaComun` (01 arranque, 05 rendimiento, 09 errores, 12 Momodora).

**Leyenda:** ✅ visto en la Vita · 🟡 hecho sin verificar en la Vita · 🔶 en curso · ⬜ sin empezar · ⏸️ aparcado · ⚠️ estimación o hipótesis.
Las medidas son a 444 MHz de CPU y 222 MHz de GPU, salvo el recorrido del 25-12 en la .75 (500 MHz, subidos en la consola). El registro lo dice: `[sistema] CPU`.

## Dónde estamos

- ✅ Menús, partida nueva, introducción, diálogos, caminar y cuestas.
- ✅ **Bloqueo principal resuelto:** la entrada a stage02 ya no se cae. El recorrido stage00 → stage02 terminó entero (77 puntos).
- 🟡 **Con Sakuya atacando en su sitio (instalaciones 47-49; el recorrido no la deja caminar, ver 1.21): 131 de 156 puntos limpios a 60.** 25 pierden fotogramas de dibujo y 6 bajan de 60 pasos/s: la biblioteca de stage02 (x 4880) a 52-59, stage04 1040,671 y stage05 4880,1727 a 59. 0 avisos, 0 cierres. Con Sakuya quieta eran 156 de 156 (instalaciones 38-44).
- ✅ **stage06 llega a 60** en sus 17 puntos con el fondo recortado (1.18).
- 🟡 En PC se recorren los 156 puntos sin caídas ni carteles que paren el juego.

### Hitos (24-12)

| Fase | Estado | Falta para cerrarla |
|---|---|---|
| 0 · Viabilidad | ✅ | – |
| 1 · Primer escenario en la Vita | 🔶 | Vencer al primer jefe en partida real, parada del tiempo en la consola, oír la música |
| 2 · Todo el juego en PC | 🔶 | Eventos raros y funciones que falten |
| 3 · Todo el juego en la Vita | 🔶 | Velocidad: ✅ 156 puntos y nueve jefes a 444 MHz. Parones por texturas resueltos (1.22). Faltan los tirones de lógica y los fotogramas perdidos de stage06 |
| 4 · Partida completa y estabilidad | ⬜ | Partida entera y 60 minutos seguidos |
| 5 · Publicación | 🟡 | Decidir atajos y trucos; hacer público el repositorio |

Abierto: lentitud en algunas batallas, 🔶 reproducida en stage00 (combate grabado, `work/juego/botones_5.txt`). El pico era de los cuchillos: de 38 a 46 pasos/s con el filtro del 24-12, a 51 con los destellos y chispas en C++, y a **58 o más con el suelo, la lluvia y las gemas** (versión 94, tres pasadas). En el pico aún se dibujan menos imágenes (42 a 55 por segundo durante un segundo). Jefes, con el combate real del juego: ver 1.12. Falta comprobarlo en otras salas. TRUCOS en PC (25-12): «Modo dios» se activa; «Ir a sala» ofrecía también las salas de arranque, título y carga (14); ahora solo stage00 a stage06, y el viaje a stage01 funciona, con Sakuya apareciendo en el borde izquierdo. 🟡 sin ver en la Vita. Sin probar: venta de gemas a Nitori.

## Qué falta

| Lo puede hacer la IA | Solo el usuario | Abierto |
|---|---|---|
| Medir otras salas y armas; abaratar cuchillos y jugador si hace falta (1.5) y, si no basta, recortes (1.6) | Avisar cuando la .75 esté libre | Por qué el modo invencible dejó morir a Sakuya una vez (instalación 21) |
| Enemigos caros de stage02 (1.14) | Oír la música | Qué shaders y siluetas se notan al faltar |
| Efectos que faltan, parada del tiempo y jefes, primero en PC | Jugar y avisar en lista numerada | Coste en otras salas con combate real |
| Repetir el recorrido en la Vita con consola reservada | Subir relojes, si quiere (más calor y desgaste) | |

## Medidas del recorrido (21-12, PCH-1101)

El jugador se coloca en cada punto durante 241 fotogramas. No es una partida jugada. Una sola pasada por medida, con teclas al azar.

| Escenario | Instalación | Puntos medidos | ≥ 58 pasos/s | Sin fotogramas perdidos | Peor punto | Lógica + dibujo (media) |
|---|---|---|---|---|---|---|
| stage00, sin atajos | 21 | 28 de 28 | 18 | 5 | 32 pasos/s | 11,1 + 6,3 ms |
| stage00, con atajos | 24 | 28 de 28 | **22** | 9 | **35 pasos/s** | 10,6 + 6,0 ms |
| stage00, atajos y puente rápido | 26 | 28 de 28 | **23** | 15 | **45 pasos/s** | 8,9 + 5,7 ms |
| stage00, además tablas de variables | 27 | 28 de 28 | **24** | 14 | **47 pasos/s** | 8,8 + 5,5 ms |
| stage00, **sin perfilador** (como se juega) | 29 | 28 de 28 | **27** | 23 | **54 pasos/s** | 6,1 + 3,8 ms |
| stage00, sin perfilador, consultas de choque directas | 31 | 28 de 28 | **27** | – | **55 pasos/s** | 5,7 + 3,9 ms |
| stage00, sin perfilador, salto de tipos vacíos | 34 | 28 de 28 | **28** | – | **60 pasos/s** | 5,4 + 3,8 ms |
| stage01, sin atajos | 20 | 23 de 23 | 23 | 15 | 60 pasos/s | 5,7 + 4,8 ms |
| stage02, primera mitad, sin atajos | 20 | 13 | 12 | 5 | 49 pasos/s | 7,5 + 4,7 ms |
| stage02, últimos 14, sin atajos | 21 | 14 | 8 | 7 | 36 pasos/s | 8,8 + 6,1 ms |
| stage02, últimos 14, con atajos | 24 | 14 | **9** | 7 | **37 pasos/s** | 8,2 + 6,0 ms |
| stage02, últimos 14, atajos y puente rápido | 26 | 14 | **12** | 7 | **43 pasos/s** | 7,5 + 4,8 ms |
| stage02, últimos 14, además tablas de variables | 27 | 14 | **13** | 7 | **43 pasos/s** | 6,7 + 4,6 ms |
| stage02, últimos 14, **sin perfilador** | 29 | 14 | **13** | 7 | **51 pasos/s** | 5,6 + 3,6 ms |
| stage02, últimos 14, sin perfilador, consultas de choque directas | 31 | 14 | **14** | – | **59 pasos/s** | 4,7 + 3,8 ms |
| stage01, sin perfilador | 39 | 23 de 23 | **23** | 23 | **60 pasos/s** | 3,3 + 3,4 ms |
| stage02, primeros 12, sin perfilador | 39 | 12 | **12** | 12 | **60 pasos/s** | 4,1 + 3,4 ms |
| stage03, sin perfilador | 39 | 22 de 22 | **22** | 19 | **60 pasos/s** | 4,3 + 3,9 ms |
| stage04, sin perfilador | 40 | 27 de 27 | **27** | 25 | **60 pasos/s** | 3,9 + 3,1 ms |
| stage05, sin perfilador | 40 | 13 de 13 | **13** | 12 | **60 pasos/s** | 3,6 + 3,2 ms |
| stage06, sin perfilador | 40 | 17 de 17 (todos equivalen al mismo: solo pesa el fondo) | **0** | 0 | **44 pasos/s** (el resto, 48 y 49) | 7,2 + 13,2 ms |

**Ojo al comparar:** hasta la instalación 28, las medidas de stage00 y de los últimos 14 puntos de stage02 llevan el perfilador encendido con un reloj de 7,2 µs por lectura, que añadía ~3 ms por fotograma en los puntos lentos. Son peores que la realidad. Desde la 29 el reloj cuesta 0,8 µs (`motor/src/reloj.h`) y la velocidad se mide sin perfilador (`PERFIL=no bash tools/prueba_vita.sh <n>`); el reparto de costes, con él (`TOUR=work/save_vita_corta`, línea `[fases]`).
Motor fuera de los eventos en los dos peores puntos (instalación 30): escenario 0,8 ms, objetos simples 0,5 a 0,6, retirar muertos 0,3, inicio y fin de paso 0,45.
El agua en stage00 4880,2207 pasó de 11,7 ms (original) a 9,3 (atajos), 5,7 (puente rápido) y 4,9 (tablas de variables).
Qué pesa en los puntos lentos (instalación 27): agua 4,7 a 4,9 ms en los dos peores de stage00; `player_Step_0` 1,8 a 2,9 ms; humo `tracing_smoke` 4 ms; lluvia 1 a 1,8 ms; chispas `warp_hinoko` 1,5 ms (3,5 en 2960,2047); en stage02, `NSenemy_0_41` 9,7 ms y `NSenemy_0_44` 3,9 ms.
Las tablas dieron en la Vita ~1 ms en los dos peores puntos, menos de lo que apuntaba PC (−20 % de lógica).

En la instalación 21, Sakuya murió cerca de stage02 4880,1375: ese punto no sirve como "antes". Las instalaciones 22 y 23 no midieron nada (los archivos de prueba no llegaron a la consola).

Memoria al final, en stage02: 92 MiB de heap y 4,3 MiB de VRAM libres (instalaciones 24 a 31).

## Fases

### Fase 0 · Viabilidad ✅ (08 y 09-12)

- ✅ Las 2298 funciones del juego traducidas; el mismo programa corre en PC y Vita.
- ✅ Traducción más barata: lógica −25 a −30 %.
- ✅ La música carga sin errores. Falta oírla.

### Fase 1 · Primer escenario completo en la Vita 🔶

**Hecha cuando:** de partida nueva a vencer al primer jefe en la Vita, a 60 pasos/s, sin errores en el registro, con la parada del tiempo funcionando y la música oída por el usuario.

| # | Tarea | Estado | Nota |
|---|---|---|---|
| 1.1 | Contar superficies vivas y framebuffers creados durante el recorrido | ✅ | En la Vita, 7 framebuffers de stage00 a stage02. En PC, antes 80 y ahora 7. Línea `[superficies]` en el registro |
| 1.2 | Arreglar la caída al entrar en stage02 | ✅ | Un framebuffer real por tamaño y liberar las superficies cuyo creador ya no existe. Antes caía al entrar en los recorridos 12, 15, 18 y 19 |
| 1.3 | Confirmar 1.2 en la Vita con el recorrido stage00 → stage02 | ✅ | 77 puntos, terminado sin caída ni avisos (`work/vita20.log`) |
| 1.4 | Perfil de los puntos lentos de stage00 y stage02 | ✅ | Perfil propio por punto en el registro (`work/vita21.log`, `work/vita25.log`); `tools/resumen_recorrido.py` lo resume. Resultado arriba |
| 1.5 | Abaratar los eventos más caros, con interruptor para comparar | 🔶 | Hecho ✅: salto de los tipos que no tocan en `TestCollision` (humo, jugador y enemigos; `xl_colsalta` en `yyc.cpp`, `VS_SALTO=0` o `save/sinrapidas` lo apagan; instalación 34: stage00 2000,1759 de 55 a 60, lógica de 10,5 a 8,1 ms; en PC 4.083.672 saltos comprobados, 0 distintos); atajos de 26 funciones auxiliares (`motor/src/xl_rapidas.h`) y puente juego-motor sin reservas de memoria (`gPuente` en `yyc.cpp`) y tablas de variables para leerlas sin llamar al motor (`gDirecta`; globales siempre, instancias desde los 30 fotogramas de vida, máximo 300). Se apagan con `save/sinrapidas`, o `VS_RAPIDAS=0`, `VS_PUENTE=0` y `VS_DIRECTA=0` en PC. Mismo estado e imágenes en los 156 puntos de PC. Falta: jugador, lluvia, chispas, humo y lo que queda del agua |
| 1.6 | Recortes en stage00 si 1.5 no basta | ⬜ | Solo partículas, efectos y fondos |
| 1.7 | Atajo del cuadro de texto | ⬜ | ~9 ms. Baja prioridad: los diálogos pueden ir por debajo de 60 |
| 1.8 | Pasos/s en el registro | ✅ | En `[perf]` y `[recorrido]` |
| 1.9 | Saltar, atacar y lanzar cuchillos en la Vita | 🟡 | Saltar y atacar, vistos en PC |
| 1.10 | Parada del tiempo | 🟡 | Visto por el usuario en PC (22-12): mantener el ataque (Z / cuadrado), soltar → `slow` («SNAIL»); cruza la puerta giratoria y el foso de stage00 igual que el original (física del salto idéntica, leída en memoria del original). `exitem_B` vale 0 también en el original: no era la causa. Falta verlo en la Vita (cuadrado = `p_button00`) |
| 1.11 | Siluetas y superficies vacías (`gpu_set_fog`, `draw_surface_general`) y los 3 shaders | 🔶 | **Siluetas ✅ (25-12):** la orden no hacía nada y Sakuya salía repetida a todo color (visto por el usuario); ahora `setSilueta` en gfx.cpp pinta el dibujo en un color liso con la transparencia de la textura (`save/sinsiluetas` o `VS_SILUETAS=0` lo apaga). Falta: `draw_surface_general` y los shaders. Por comparar con el juego original: la onda roja al parar el tiempo (sale igual con y sin este cambio) |
| 1.13 | Que el recorrido no se pare con diálogos ni carteles, y medir el final de stage02 | ✅ | El recorrido quita diálogos y objetos que recoger, y pasa solo la introducción |
| 1.14 | Enemigos caros de stage02: `NSenemy_0_41` (Step) y `NSenemy_0_44` (Draw) | 🔶 | Hecho ✅: `NSenemy_0_41` de 9,4 a 5,2 ms por fotograma con consultas de choque directas (`gPuntos` en `yyc.cpp`, `puntoEnObjeto` en `runtime.cpp`). Se apagan con `save/sinrapidas` o `VS_PUNTOS=0`; `VS_PUNTOS=2` comprueba (1.319.000 consultas, 0 distintas). Falta: `NSenemy_0_44` (dibujo, 3,9 ms). Sin cambiar daño ni choques |
| 1.15 | Quitar los tirones sueltos de 25 a 51 ms en la lógica (`[tiron]`) | ✅ | Instalación 33: de 9 a 0 en el recorrido. Era mirar en la tarjeta si existía cada sonido la primera vez que sonaba; ahora se lista la carpeta al arrancar (62 ms, `audio::existe`; se apaga con `save/sinrapidas` o `VS_SONIDOVIEJO=1`). `[tiron]` dice ya cuánto fue audio y, con el perfilador, el peor evento |
| 1.16 | Quitar los fotogramas largos sueltos en mitad del juego | ✅ | Instalación 38: ninguno de más de 20 ms en los 42 puntos (antes 78, 50 y 45). Texturas: el hilo cargador escribe los bloques en la GPU (`reservaDxt`/`gCopiaHilo` en `gfx.cpp`; 20 páginas releídas en la Vita, 0 bloques distintos; las 5 páginas no cuadradas siguen igual). stage02: el salto de dibujo solo actúa si el juego va atrasado (`gSaltaSiTarde` en `main_vita.cpp`; esperaba 17 a 36 ms de más). `save/sinrapidas` apaga ambos. `[largo]` desglosa cada fotograma de más de 30 ms |
| 1.17 | Parón de unos 470 ms, todo en el dibujo, sin cargar texturas ni compilar shaders | ⬜ | Visto dos veces en 5 recorridos (instalaciones 36 a 40): stage02 6800,991 (37) y stage06 2000,671 (40). Causa desconocida; falta descartar que lo provoquen las consultas del agente de pruebas cada 55 s |
| 1.18 | Fondo de stage06: `stage06_back_line2` y `stage06_back_line` (30 y 30 objetos) | ✅ | `draw_line` directo (49 → 52) y **recorte**: se dibuja uno de cada dos haces de `stage06_back_line2` (1080 → 540 líneas; `gRecorte` en `yyc.cpp`, `VS_RECORTE=0` o `save/sinrapidas` lo apagan). Instalación 44: 17 de 17 a 60, lógica 7,2 + dibujo 8,9 ms (margen justo: ~16 ms de 16,7). En PC solo cambian las 15 piezas del fondo no dibujadas; ningún otro objeto |
| 1.19 | Pasos de lógica sueltos de 29 a 52 ms (instalaciones 39 y 40) | ✅ | No son del juego: los cuatro caen en el fotograma siguiente al salto del recorrido a otro punto |
| 1.12 | Jefes: PC y luego Vita | 🔶 | **La medida del 21-12 (57-60) no valía:** creaba al jefe junto a Sakuya, lejos de su arena o en otro escenario, y apenas había combate. Desde el 24-12, `bossrush.txt` con `eventos` lleva a Sakuya a la entrada y el evento del juego empieza la pelea. Vita .79, 20 s por jefe con botones al azar, una pasada. A 60: Meiling, Marisa, Patchouli, Remilia, Cirno. Con la niebla en C++ (versión 96): Nitori 60 (peor segundo 57; antes 52) y Flandre 60 (peor 58; antes 55 y 39). Reimu 1: 60 de media, solo medida con perfilador. **Reimu 2: 59, peor segundo 49.** 0 avisos, 0 cierres. Coste en todas: marcador `gauge_Draw_0` ~1,3 ms. La prueba no arranca a Reimu 1 justo después de Flandre **25-12, versión 97, los nueve seguidos, una pasada: todos a 60, peor segundo 59 (Flandre, que baja a 49 imágenes dibujadas); Reimu 2 pasa de 59 (peor 49) a 60 (peor 60).** Falta: jugarlos a mano hasta el final. |
| 1.20 | Teclas al azar en las pruebas | ✅ | No marcaban `vk_anykey`, y `input_task` solo lee las teclas si hay alguna pulsada: Sakuya no hacía nada en ninguna medida. Corregido; con mando (la Vita) también pulsan los botones. El recorrido de 156 puntos aguanta en PC con Sakuya activa (0 avisos). Nueva referencia: huellas `e9894a6aab`, imágenes `6c9eae5288` |
| 1.21 | El recorrido deja a Sakuya sin caminar | 🟡 | Causa: `input_task.ignore_A` se queda en 1, porque el recorrido quita los diálogos y el juego solo lo libera cuando un diálogo termina por sí mismo. Arreglo solo de la prueba (22-12): el diálogo se cierra con su Destroy, y al acabar la pausa del punto, si no hay diálogo, `ignore_A` = 0. En stage00 el 1.er punto ya anda (x 1040 → 1926); en los puntos de la misma sala tras teletransportar sigue quieta y no se la ve (y fija, sin gravedad): falta ver si esos puntos son solo de cámara. Las medidas de 47-54 son con Sakuya quieta |
| 1.22 | Parones de 70 a 410 ms al dibujar por texturas que aún no estaban cargadas | ✅ | La carga anticipada pedía 48 MB gráficos libres y casi nunca los hay desde stage02: no pedía nada y el dibujo esperaba a la tarjeta. Ahora pide 24 MB y, si no caben, saca páginas que la sala no usa (`preload` y `saca` en gfx.cpp; `save/precargavieja` vuelve a lo de antes). Misma versión y misma partida: de 6 a 2 en la .75 y de 9 a 2 en la .79 a 444 MHz (quedan la carga de la partida, 0,6 s, y la entrada a stage02, 150 ms) |
| 1.23 | Atasco al arrancar, visto una vez en la .79 (25-12) | ⬜ | Primer arranque tras instalar: `boot.txt` se quedó en «leyendo game.vsd» y `vsrunner.log` en el cargador de texturas, 17 min sin avanzar y sin volcado. No se ha repetido en 15 arranques, uno de ellos recién instalado. Causa desconocida: bloqueo del juego o app suspendida. `work/recorrido79.sh` guarda captura y estado si vuelve a pasar |

### Fase 2 · Todo el juego en PC 🔶

- 🟡 Recorrido por puntos: 156 de 156, con 60 fotogramas en cada uno.
- ⬜ Todos los jefes, funciones que falten y eventos raros, con 0 avisos.
- ✅ Guardar y cargar: **visto en la consola** (22-12, instalaciones 56-57): la partida grabada (`tools/pruebas_guardado`) guarda en el teléfono verde; `game0.sav` idéntico byte a byte al del PC; la carga deja a Sakuya en el teléfono a 60 FPS. Controles: se reasignan y se guardan (PC). Falta ver en la consola los botones físicos (cruz/cuadrado).

### Fase 3 · Todo el juego en la Vita 🔶

- Los 156 puntos y los jefes, con clasificación: ✅ ≥ 58 pasos/s · 🟡 dibujo a 30 con la lógica a 60 · ❌ por debajo.
- En cada ❌: atajo del evento más pesado y después recortes.

### Fase 4 · Partida completa y estabilidad ⬜

- Partida completa del usuario; cada aviso recibe número y se cierra con evidencia.
- 60 minutos con botones al azar y memoria estable.
- ✅ Icono y LiveArea propios (arte personal, fuera de git).
- ✅ Menús: MODS (SELECT + L + R) con explosiones, fuente, panel trasero, logros y TRUCOS; logros en la pausa con triángulo.

### Fase 5 · Publicación ⬜

- Repositorio con motor y herramientas; cada usuario genera su versión desde su copia legal. Nada del juego ni código traducido (`guias/ESTRUCTURA_REPOS.md`).
- ✅ Convertidor (`CONVERTIR.bat`) y `docs/COMPILAR.md`. En una copia limpia: `eboot.bin` y datos idénticos byte a byte; ese VPK instalado y arrancado en la .75 (24-12). Repetido el 27-12 con los dos VPK, clonando desde GitHub: `eboot.bin` idéntico byte a byte al del árbol de trabajo. El arte (icono, LiveArea y carga) va desde el 27-12 en `motor/vita/arte/` (decisión del usuario; no es MIT): el VPK convertido tiene el mismo contenido que el local, salvo finales de línea de las licencias. Sin probar en un PC sin herramientas.
- ✅ **La Vita prepara los datos en el primer arranque** desde `game/data.win` (25-12, .75 a 500 MHz): comprueba la versión (SHA-256) y convierte, **unos 80 s en total** (125 antes de agrandar los tampones de lectura y escritura). Los 241 archivos son idénticos a los del PC, también tras cortar la conversión a los 51 s (ninguna textura hecha) y a los 100 s (22 de 35). Las 15 letras de MODS van en el VPK. Los iconos de logros siguen siendo opcionales. `save/convprueba` lo hace en `conv_prueba/`, sin tocar `vsdata/`.
- ✅ **Pantalla de carga con imagen y versión de Steam** (pedido del usuario, 25-12; estándar en `_VitaComun` 26): `motor/src/carga.cpp`; la imagen es `motor/vita/sce_sys_personal/carga.png` (fuera de git). La versión sale de la tabla `kVersiones` de `convert.cpp`. Vista en la .75, al convertir y en un arranque normal.
- ✅ **Pantalla inicial solo con volumen e idioma** (pedido del usuario, 25-12): resolución y vsync fijos. En PC: se guardan los dos, el juego sigue igual después y los diálogos se ven en inglés, coreano y alemán. En la .75, con botones simulados: volumen, fila e idioma. `save/sininicial` o `VS_INICIAL=0` vuelve a la original.
- ⬜ La lógica (YYC, 44 MB de código) sigue en el convertidor de PC: la Vita no tiene compilador. Por estudiar: llevarla en un módulo aparte para poder compartir el VPK. Regla común: `_VitaComun/conocimiento/24`.
- ✅ Releases solo de código. El repositorio es público (visto el 27-12).
- 🔶 **VPK que traduce el juego en la consola** (pedido del usuario, 27-12; como RivalsVita 0.6.0). Fase 1 en el PC 🖥️: `tools/directo/` traduce las 2.328 funciones de x86 a ARM sin instrucciones sin tratar, 7,2 MB de código. `bash tools/directo/banco.sh`: las 2.328 dan lo mismo que el x86 original con datos al azar (23 % de las instrucciones). Con `INTERIOR=40` (57 %), 182 difieren, siempre entrando a media función; la muestra revisada es del propio banco (pila sin alinear). Fase 2 (27-12, Vita3K 🖥️): puente hecho (`genera.sh`, `-DVS_DIRECTO=ON` en `build/vita_directo`): memoria en direcciones reales con las reubicaciones del .exe, 95 llamadas al motor, 38 atajos y `__chkstk`. `stage00` corre 6.000 pasos sin caídas, a 47-58 pasos/s en el emulador (la versión de gcc, 57-60): **no** es la velocidad de la Vita. **Medido en la .75 (28-12)** ✅: primero se cerraba con `0x10006` (la pila del juego debe estar dentro de la pila del hilo; `dx_pila`). Corregido, el combate grabado corre entero: 60 pasos/s en calma (lógica 5,7-6,0 ms, igual que gcc) y en combate lógica 12,2-19,3 ms frente a 10,3-12,5 de gcc (una sola pasada por versión, ventanas no alineadas). ⬜ Falta: repetir la medida, perfilar el combate, probar más salas. **Fase 3 (28-12, Vita3K 🖥️):** la VPK traduce el `.exe` en la consola (`traduce.c`) y carga el código en memoria ejecutable (dominio VM); lo guarda en `ux0:data/lunanights/codigo.bin`. Se compila sin ningún archivo del juego (`tools/directo/listas/`, solo direcciones) y la VPK de pruebas pasa de 20,6 a 3,6 MB. En el emulador: 7,2 MB de código, 4,3 s la primera vez y 0,2 s después; `stage00` a 60 pasos/s. **Visto en la .75 a 444 MHz (28-12)** ✅: la memoria ejecutable funciona en la consola, `codigo.bin` (7,5 MB) queda en la tarjeta, combate grabado en `stage00` dos veces sin caídas, partidas sin cambios, 60 pasos/s en calma (lógica 4,4-4,7 ms) y en combate lógica 7,8-16,5 ms. La fase de arranque donde se carga el código tardó 16,0 s la primera vez y 7,0 s la segunda, contra 0,9-1,0 s con la lógica ya compilada dentro. ⬜ Falta: reducir esa espera (registrar en `vsrunner.log` el tiempo de `[directo]`, que hoy sale por `sceClibPrintf`), más salas, y decidir el arte del LiveArea antes de publicar ese VPK.
- ✅ **Herramienta del VPK personal** (`tools/vpk_personal.py`, regla común `_VitaComun` 35 y 36, 28-12): comprueba la versión por SHA-256, traduce, compila y deja `build/personal/lunanights_personal.vpk` diciendo qué lleva. Ejecutada entera en el PC 🖥️; ese VPK no se ha probado en una Vita. La anterior metía los datos en el VPK y el programa no los leía de ahí. Lleva los atajos nativos del repositorio. **El usuario decide dejarlos publicados (28-12)**, aunque la regla 35 de `_VitaComun` dice que no se suben.
- ⬜ `docs/TESTING.md` y `docs/DATA.md`.
- ⬜ Antes de hacerlo público: atajos que reescriben código del juego y trucos (el repositorio ya es público).

## Decisiones pendientes

| Decisión | Quién | Por qué importa |
|---|---|---|
| Recortes que cambien lo que se ve en stage00 | Usuario | Solo si los atajos no bastan |
| Bajar más el límite de texturas (hoy 96 MB) | IA, midiendo | Quedaba poca VRAM libre en stage02; medir otra vez, porque ahora se recuperan superficies |

## Consola

Decidido por el usuario el 21-12: **la de Carrion Vita**. Datos según `LOCAL_VITAS.md`: IP .75, lanzador `~/wsl-agent-seasalt.sh`, se reserva como `62`. Ya apuntan a ella `tools/local.env` y `work/subir.sh`; conexión comprobada.

- Compartida con Carrion: reservar antes y soltar al terminar.
- Instalado el 21-12: `LUNA00001` y 279 archivos de datos. Los archivos de prueba están en `save/pruebas*`.
- Carrion comparte la consola: escribir solo en `ux0:data/lunanights`.

## Próximos pasos

1. Usuario: jugar de partida nueva al primer jefe y decir sala o enemigo donde vaya lento.
2. ✅ Vita: 156 puntos a 444 MHz en la .79 (25-12). Al repetirlo, mirar que no quede `conversaciones*` en save/: deja los diálogos abiertos y falsea la medida.
3. Probar la venta de gemas, «Modo dios» e «Ir a sala».
4. Probar el convertidor en un PC sin las herramientas instaladas.
5. El parón suelto de 470 ms (1.17).

## Reglas del proyecto

- Estabilidad y juego 1:1 antes que extras. "Funciona" solo si se vio en la Vita.
- 60 pasos/s. Dibujo a 30 solo en momentos exigentes y con la lógica a 60.
- Se pueden recortar sprites, partículas y efectos. **Nunca** controles, daño, choques ni velocidad del juego.
- Memoria en cada build: RAM < 381 MiB y VRAM < 112 MiB de pico.
- **Reservar la consola antes de usarla** con `herramientas/vita/vita_reserva.sh` y soltarla al terminar. No tocar configuraciones del agente de otros proyectos.
- No tocar `ur0:tai/config.txt` ni descargar nada sin permiso.
- Actualizar este archivo en cada build verificada.

## Aparcado ⏸️

- Rehacer el traductor para pasar registros como argumentos de C: cambio grande y ganancia sin medir ⚠️. Retomar si tras la fase 3 el coste sigue repartido en muchos eventos.
- Enviar el dibujo desde otro núcleo (Rivals: ~5 → ~0,5 ms). Puede interesar antes: en stage00 el dibujo son 8,1 ms de media.

## Registro

| Fecha | Cambio | Estado |
|---|---|---|
| 08-12 | Traducción completa y primer arranque | ✅ |
| 09-12 | Lógica −25 a −30 %; presupuesto de texturas de 156 a 96 MB; vigilante del bucle | ✅ |
| 09-12 | Recorrido en la Vita: stage00 y stage01 completos, caída al entrar en stage02 | ✅ medido |
| 09-12 | Build con diagnóstico de GPU | 🟡 |
| 13-12 | Intento de conexión con la .63: emparejamiento sin completar | – |
| 21-12 | Framebuffers por tamaño y superficies huérfanas liberadas; stage02 sin caída | ✅ |
| 21-12 | Consola asignada: la de Carrion (antes, la .63) | – |
| 21-12 | Teclas al azar arregladas (Sakuya estaba quieta en todas las medidas); jefes en PC sin avisos; parada del tiempo localizada (reloj de Nitori) | 🔶 PC |
| 21-12 | Recorte del fondo de stage06: 17 de 17 a 60 pasos/s | ✅ medido |
| 21-12 | draw_line directo: stage06 de 49 a 52 pasos/s | ✅ medido |
| 21-12 | Los 156 puntos medidos sin perfilador: 139 a 60 pasos/s; los 17 de stage06, de 44 a 49 | ✅ medido |
| 21-12 | Texturas copiadas en segundo plano y salto de dibujo solo si va atrasado: peor fotograma del recorrido de 78 a 20 ms | ✅ medido |
| 21-12 | Salto de tipos vacíos en los choques (humo): stage00 28/28 puntos a 58 o más, el peor de antes de 55 a 60 | ✅ medido |
| 21-12 | Lista de sonidos al arrancar: tirones de lógica de 25 ms o más, de 9 a 0 | ✅ medido |
| 21-12 | Consultas de choque directas: stage02, los 14 últimos puntos a 58 o más; el peor, de 51 a 59 | ✅ medido |
| 21-12 | Reloj de medir barato y medida sin perfilador: stage00 27 de 28, peor punto 54 | ✅ medido |
| 21-12 | Tablas de variables: stage00 24 de 28, peor punto de 45 a 47 | ✅ medido |
| 21-12 | Puente juego-motor sin reservas de memoria y 10 atajos más: stage00 23 de 28, peor punto de 35 a 45 | ✅ medido |
| 21-12 | Atajos de 16 funciones de valores: stage00 de 18 a 22 puntos buenos de 28 | ✅ medido |
| 21-12 | Recorrido sin diálogos ni carteles, perfil por punto; nombres nuevos en cada subida de prueba | ✅ |
| 21-12 | Roadmap rehecho con las reglas de `_VitaComun`. Corregido: decía que stage00 iba "casi todo a 60" | – |
| 21-12 | Recorrido de 156 puntos con Sakuya en movimiento (47-49): 131 limpios, 6 por debajo de 60. Jefes (45). Causa de la parada del tiempo (`exitem_B`). LiveArea con arte propio (46, fuera de git) | ✅ medido |
| 21-12 | Atajos de `collision_circle` (cuchillos), `draw_rectangle` (agua) y `draw_sprite_ext`: PC idéntico; Vita 50-51 sin mejora clara por el ruido. Azar del juego fijo en la Vita (`save/det`): dos pasadas (52-53) casi idénticas. Falta: la misma pasada con `sinrapidas` para medir lo que ganan | 🔶 |
| 22-12 | Guardar y cargar en PC: `file_text_open_append`, `file_text_writeln`, `ini_section_exists`; hora local en `date_current_datetime`. Parada del tiempo aclarada con la memoria del juego original (es el ataque cargado). Visto por el usuario jugando en nuestro motor | ✅ PC |
| 22-12 | Vita3K 4713 (copia propia en `work/vita3k/emu`, estado en `E:\Vita3k\luna_fs`): Luna arranca y corre; guardar y cargar con teclas grabadas, igual que en PC. El aviso «memoria de GPU agotada» en Vita3K es falso (vitaGL da cifras falsas ahí); allí limita la GPU emulada | ✅ Vita3K |
| 22-12 | Configuración de teclas (SETTING): se reasigna, se aplica, se guarda en `config.ini` y vale en el juego (probado: ataque a C). Faltaba `keyboard_lastchar` (el nombre de la tecla salía vacío) | ✅ PC |
| 22-12 | Consola (56-57): guardar y cargar como en PC. `godmode`: HP y MP al máximo de verdad (el MP no se rellenaba desde 0 y tomaba el 300 del título) | ✅ Vita |
| 22-12 | Botones de la Vita por defecto: cuadrado golpear, cruz saltar, círculo parar el tiempo, triángulo habilidad (58-59). LiveArea bien tras borrar la burbuja y reinstalar: la Vita no refresca el fondo al instalar encima | ✅ Vita |
| 23-12 | Atajo de los cuchillos: el script `collision_c` (cada cuchillo recorre con with(all) las ~180 instancias de la sala con `collision_circle`) va en C++ (`xl_colc` en yyc.cpp; apagar con `save/sincolc` o `VS_COLC=0`; `VS_COLC=2` compara en PC: 14896 llamadas iguales, misma imagen). Consola con azar fijo (64-67): lógica con cuchillos 11,2 → 8,2 ms/frame, sin las caídas a 52/43 FPS. Falta: lógica de Sakuya (`player` Step, 2-3 ms) y jugando de verdad con muchos efectos | ✅ Vita (parcial) |
| 23-12 | Los otros tres scripts iguales (`collision_l`, `collision_r`, `collision_p`: Sakuya y el graze) también en C++ con la misma función integrada por instancia (mismo interruptor; PC: 17441 llamadas iguales, misma imagen). Consola 69: cuchillos 7,4 ms (11,2 sin atajos). Capa GUI: sin `display_set_gui_size` mide lo que la superficie de la aplicación (640x360) y no la ventana: el fundido a negro de `warp` (642x362) tapaba dos tercios; posible causa del reloj desplazado (`VS_GUIVENTANA=1`: como antes). Falta verlo jugando | 🔶 |
| 23-12 | Agua: escribe ~730 elementos de array por fotograma (`water_ob`, `wall_water_ob`), cada uno con una llamada al motor (`arrLval`). Camino rápido en línea `XI_Ed35c50` (`xlrt_pe.h`; 1286 sitios en toda la lógica, xlat.py y rapidas.py) para el caso común; se apaga con los demás atajos (`save/sinrapidas`, `VS_RAPIDAS=0`). PC: agua y cuchillos con la misma imagen con y sin atajos. Falta medir en la consola | 🔶 PC |
| 23-12 | Más caminos rápidos en línea (`xlrt_pe.h`, se apagan con `save/sinrapidas`): número a entero (`XI_Ed37310`, explosiones: ~900 por fotograma), leer y escribir variables con tabla directa (`XI_Ed1a3a0`, `XI_Ed1af30`), leer globales (`XI_Ed1afb0`), liberar valores (`XI_E4048e0`, 70 766 sitios) y arrays 2D del agua (`XI_Ed35c50` ampliado). En el motor: `x`/`y` directos, `view_camera` sin comparar textos y lecturas `obj.var` copiando la tabla. PC: imagen idéntica en explosión, cuchillos y agua; lógica -35 %. |
| 23-12 | **Vita (.75, det + perfverbose), con todos los atajos frente a `sinrapidas`:** explosiones 60 fps fijos, lógica 8-8,5 ms (sin atajos 22-27 fps, 15-19 ms); cuchillos 60 fps, 7,6 ms en la parte de cuchillos (sin atajos 23-24 fps, 17 ms); agua 60 fps, 6,0 ms (no se midió sin atajos). Pendiente: que el usuario confirme en la consola el fundido a negro y el reloj/«100». |
| 23-12 | Reloj: las fuentes de sprite ignoraban el origen del sprite (`time_number_sprite` 6,9); el "100" y el contador de cuchillos ya caen donde en Steam (PC; `VS_SINORIGENFUENTE=1` lo apaga). Sin ver en la Vita. |
| 23-12 | Logros: tabla real de 22 (nombres del esquema de Steam, en español), aviso visible y fuente del sistema. MODS en la Vita con SELECT + R (SELECT es del juego), TRUCOS con SELECT + L + R; lista de logros desde MODS. Probado en PC con capturas; sin ver en la Vita. |
| 23-12 | Fundidos a negro de título y carga: cubren toda la pantalla (PC). Pendiente: caída al morir cierto enemigo (lógica 25-36 ms, `bomb` por fotograma, partida real); hace falta `save/yycperfil` en la consola. |
| 23-12 | Verificado en la .75: MODS con SELECT + L + R, logros en la pausa con imágenes de Steam (44 iconos), marco y fuente Jersey 15 (15 fuentes OFL elegibles). Explosiones con 4 enemigos: 60 fps normales y apagadas. Release v0.3.0 | ✅ Vita |
| 24-12 | Convertidor de doble clic y release v0.4.0; VPK convertido instalado y arrancado en la .75; reinstalado después el de icono propio | ✅ Vita |
| 24-12 | Cuchillos en combate: cada uno recorría la lista de todo lo que tocaba, incluidas sus ~80 chispas, solo para buscar enemigos por el nombre. Ahora la lista solo lleva enemigos (`gFiltroC` en yyc.cpp; se apaga con `save/sinfiltroc`, `save/sinrapidas` o `VS_FILTROC=0`). PC: 2500 fotogramas con huella idéntica y 11368 consultas, 0 distintas. Vita .79, mismo combate: en el pico, de 38 a 46 pasos/s y lógica de 20,7 a 15,9 ms (con perfilador, los cuchillos de 16,0 a 5,2 ms por fotograma). Falta: destellos del graze `mp_get_ob` (~4 ms), chispas `player_bullet_effect` (~2,7), gemas `juel` (2-3), jugador (~3). Solo está hecho para `player_bullet`: otras armas tienen un bucle parecido | ✅ Vita (parcial) |
| 24-12 | Destellos del roce (`mp_get_ob`) y chispas de los cuchillos (`player_bullet_effect`) en C++, sin recortar nada (`gNativos` en yyc.cpp; se apaga con `save/sinnativos`, `save/sinrapidas` o `VS_NATIVOS=0`). PC: tres partidas de 2500 fotogramas (una sin invencibilidad, dos con pausa y tiempo parado) con todas las variables e imágenes idénticas. Vita .79, mismo guion de combate, una pasada: en el pico, de 46 a 51 pasos/s y lógica de 15,9 a 14,3 ms. Con perfilador, cada destello cuesta unas 5 veces menos y cada chispa unas 4 (80 chispas: de 2,8 a 0,7 ms). Queda en el pico: cuchillos ~5 ms, jugador ~3, `NSenemy_0_02` ~2,7, gemas (`juel`) ~2, lluvia ~1,3. | ✅ Vita |
| 24-12 | Suelo (`gml_Script_TestCollision`, lo usan también jugador y enemigos), lluvia (`rain_ob`) y gemas (`juel`) en C++, sin recortar nada (`gSuelo` y `gNativos` en yyc.cpp; se apagan con `save/sinnativos`, `save/sinrapidas` o `VS_SUELO=0` y `VS_NATIVOS=0`). PC: idéntico (todas las variables e imágenes) en dos partidas de 2500 fotogramas, dos de 1600 y tres sitios con agua, estos con gotas y gemas forzadas; las 31 formas de suelo, comparadas 278.216 veces con el script original sin diferencias. Vita (versión 94, combate 5, seis pasadas alternadas, sin contar el segundo de la captura): peor segundo 58 pasos/s con los atajos y 40 a 46 con `sinnativos`, que apaga también destellos y chispas; lógica en el pico 8,7 a 10,5 ms frente a 15,2 a 17,9 | ✅ PC, ✅ Vita en ese combate |
| 24-12 | Prueba de jefes con el combate real (nueve, con Flandre) y niebla de la arena de Nitori y Flandre (`boss_cloud_point`, unos 230 trozos) en C++; los trozos fuera de la pantalla no se envían a dibujar (`gNativos`; se apaga con `save/sinnativos`, `save/sinrapidas` o `VS_NATIVOS=0`). PC: idéntico (todas las variables e imágenes) en cuatro partidas de 3600 fotogramas, dos con el tiempo parado. Vita .79, una pasada por versión (95 y 96): Flandre de 55 a 60 pasos/s de media, peor segundo de 39 a 58 y fotogramas sin dibujar del 31 al 11 %; Nitori, peor segundo de 52 a 57 y del 16 al 5 % | ✅ Vita |
| 25-12 | Guiones comunes de casi todo el juego (`pause_code`, `theworld`, `slow_motion`, `frameout`, `dir360`, `homing360`, `mp_sweeper`), humo del suelo (`tracing_smoke`) y bloques de la segunda fase de Reimu (`NSenemy_0_1b`) en C++, sin recortar nada (`xl_guion` en yyc.cpp, enganchado por `rapidas.py`; se apaga con `save/sinnativos`, `save/sinrapidas`, `VS_NATIVOS=0` o `VS_GUIONES=0`). PC: idéntico (todas las variables e imágenes) con los nueve jefes, con y sin tiempo parado, partidas de 3000 a 4200 fotogramas. Vita .79, versión 97, una pasada, 20 s por jefe: los nueve a 60, peor segundo 59, 0 avisos | ✅ Vita |
| 25-12 | Recorrido de los 156 puntos en la .75 con la versión 97, una pasada, **a 500 MHz** (no comparable con el 21-12, a 444): 153 a 60 pasos/s, 120 sin fotogramas perdidos. Por debajo: stage05 4880,1727 a 50, stage03 2960,991 a 57 y stage02 8720,735 a 59. Lógica 2,6 ms y dibujo 5,1 ms de media. 0 cierres. A mitad, el agente dio `unknown ca`; `session connect` lo recuperó sin emparejar | ✅ medido |
| 25-12 | Siluetas (`gpu_set_fog`): borde y estela de Sakuya, golpe de los enemigos en blanco, roce en azul. PC: lógica idéntica (3250 fotogramas en stage01, 04 y 05), solo cambian esos dibujos. Vita .75, versión 98, 15 puntos: se ven y no baja la velocidad (500 MHz; en stage05 4880,1727, 60 de media con 42 fotogramas perdidos, con otro azar que en la 97) | ✅ Vita |
| 25-12 | Medusa (`NSenemy_0_81`), agua (`water_ob`) y cascada (`wall_water_ob`) dibujadas en C++, sin recortar nada (`dibujaMedusa`, `dibujaAgua`, `dibujaCascada` en yyc.cpp; se apagan con `save/sinnativos` o `VS_NATIVOS=0`). PC: idéntico al original en los 156 puntos (lógica fotograma a fotograma y 360 imágenes; `work/tour_ab.sh`). Vita .75, a 500 MHz, recorrido completo con la versión 99 y con la 100: stage05 4880,1727 de 52 a 58 pasos/s (169 → 95 fotogramas perdidos), stage03 2960,991 de 5 perdidos a 0; en los 156 puntos, 154 a 60, ninguno por debajo de 58 y 137 sin perdidos (antes 132). stage02 8720,735 (59) es un diálogo abierto: pesa el cuadro de texto, no el combate | ✅ Vita |
| 25-12 | Los 156 puntos en la .75 sin diálogos (versión 100, a 500 MHz, una pasada): 155 a 60 pasos/s, el otro (stage02 5840,1471) a 58 por un solo parón, 136 sin fotogramas perdidos; stage05 4880,1727 y stage02 8720,735 a 60. Lógica 2,2 ms y dibujo 4,6 ms de media. Los recorridos anteriores de hoy tenían un archivo de prueba olvidado en la consola (`conversaciones_56`) que dejaba diálogos abiertos en 20 puntos: de ahí los 9 ms de lógica de stage05 (cuadro de texto, casi 6 ms, y dos pasos por imagen) | ✅ medido |
| 25-12 | Los 156 puntos en la .79 **a 444 MHz**, sin DMR ni cuarto núcleo, una pasada: 155 a 60 pasos/s y el otro (stage02 5840,1471) a 58; 116 sin fotogramas perdidos. stage06 llega a 60 en sus 17 puntos, pero pierde fotogramas sueltos en todos (hasta 52). Lógica 2,4 ms y dibujo 4,6 ms de media. 0 cierres; partidas restauradas | ✅ medido |
| 25-12 | Precarga de texturas (1.22), 156 puntos en la .75 a 500 MHz, una pasada con cada precarga y la misma partida: parones de dibujo de más de 30 ms, de 6 a 2; frames perdidos, 120 y 125 (sin cambio); 155 y 154 puntos a 60. PC: estado y 12 imágenes idénticos con 400, 60 y 40 MB para texturas. Quedan tirones de lógica de 40 a 67 ms; dos coinciden con el guardado de la partida (`game0.sav`) | ✅ medido |
| 25-12 | Lo mismo en la .79 a 444 MHz: parones de dibujo, de 9 a 2; frames perdidos, 529 y 536 (sin cambio, casi todos en stage06); 152 y 153 puntos a 60, el resto a 57 o más con la carga antigua y a 59 con la nueva; 0 fallos de memoria. Un atasco al arrancar, sin repetir (1.23) | ✅ medido |
| 25-12 | Dos VPK con el mismo `eboot.bin` (pedido del usuario): `vsvita.vpk`, para jugar, ignora los archivos de prueba de `save/` (`gPruebas` en debugtour.cpp; quedan los del menú TRUCOS); `vspruebas.vpk` lleva `pruebas.txt` y los activa. Title ID distintos (`LUNA00001` y `LUNA00002`), con los mismos datos y partidas: están los dos instalados en la .79. En la .79: el de pruebas hace 8 puntos a 60; el de jugar, con recorrido y botones en `save/`, se queda en la pantalla inicial con 0 líneas de prueba | ✅ medido |
| 27-12 | Prueba final: convertidor en copia limpia (`eboot.bin` idéntico) y ese mismo programa en la app de pruebas en la .75 a 444 MHz: combate grabado completo en stage00, de 53 a 60 pasos/s, sin fallos registrados; partidas sin cambios | ✅ Vita |
| 28-12 | `vpk_personal.py` en copia limpia desde GitHub (1 h 37 min con 3 tareas; `eboot.bin` idéntico al del árbol de trabajo, también en la VPK que traduce en la consola, compilada sin archivos del juego). Su versión de pruebas en la .75: combate grabado en stage00 entero, 60 pasos/s en calma, sin caídas, partidas sin cambios. El `vsvita.vpk` personal no se instaló | ✅ Vita |
| 28-12 | Combate grabado perfilado en la .75 (444 MHz). Sin perfilador, segundo a segundo: 60 pasos/s todo el combate, el dibujo baja a 45 fps un segundo y a 56 otro. Con perfilador, lo que más pesa en el pico: cuchillos 4,3 ms (18), Sakuya 2,8, enemigos 1,5, marcador 1,1. El usuario decide publicar sin atajo nuevo (release v1.2.0) | ✅ Vita |
