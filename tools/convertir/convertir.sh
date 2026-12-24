#!/usr/bin/env bash
# Convertidor: genera en TU PC, desde TU copia de Steam, el VPK y los datos para la PS Vita. No descarga el juego ni lo reparte.
# Uso (MSYS2 UCRT64): bash tools/convertir/convertir.sh ["carpeta del juego"]      o doble clic en CONVERTIR.bat
# Lo que genera deriva del juego: solo para uso personal.
set -u -o pipefail
RAIZ="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$RAIZ"
SHA_EXE=866d17df7f00819d99fe1954fcf6e47c223483c50aa116a17683bc49e2a291f0
SHA_WIN=73d2e0b439f445a74f33411b09a13a01f7de50a58765f3e06a3f867560356d2e
SALIDA="$RAIZ/work/para_la_vita"; REG="$RAIZ/work/convertir.log"; mkdir -p "$RAIZ/work"; : > "$REG"
paso() { printf '\n== %s\n' "$1" | tee -a "$REG"; }
falla() { printf '\nNO SE PUDO CONTINUAR: %s\n' "$1" | tee -a "$REG"; printf 'Registro completo: %s\n' "$REG"; exit 1; }
corre() { "$@" >> "$REG" 2>&1 || { tail -25 "$REG"; falla "ha fallado: $1 $2"; }; }
pregunta() { [ -t 0 ] || return 1; local r; read -r -p "$1 " r; printf '%s' "$r"; }
compila() {   # compila <carpeta> [objetivo]: muestra el avance y para si falla
    cmake --build "$1" ${2:+--target "$2"} 2>&1 | tee -a "$REG" | grep --line-buffered -oE '^\[[0-9]+/[0-9]+\]' | tr '\n' '\r'
    local r=${PIPESTATUS[0]}; echo
    [ "$r" = 0 ] || { grep -m5 -i 'error' "$REG"; falla "la compilación falló"; }
}

paso "1/6 Herramientas del PC"
export PATH="/ucrt64/bin:$PATH"
FALTAN=()
# vale el Python de MSYS2 o uno de Windows ya instalado
PY=""
for c in /ucrt64/bin/python.exe "$(cygpath -u "${LOCALAPPDATA:-C:/}")"/Programs/Python/Python3*/python.exe /c/Python3*/python.exe "/c/Program Files"/Python3*/python.exe; do
    [ -x "$c" ] && "$c" -c 'import sys; sys.exit(sys.version_info < (3, 8))' 2>/dev/null && PY="$c" && break
done
[ -n "$PY" ] || FALTAN+=(mingw-w64-ucrt-x86_64-python)
for par in gcc:gcc objdump:binutils cmake:cmake ninja:ninja; do
    [ -x "/ucrt64/bin/${par%%:*}.exe" ] || FALTAN+=("mingw-w64-ucrt-x86_64-${par##*:}")
done
[ -f /ucrt64/include/zlib.h ] || FALTAN+=(mingw-w64-ucrt-x86_64-zlib)
if [ ${#FALTAN[@]} -gt 0 ]; then
    echo "Faltan paquetes de MSYS2: ${FALTAN[*]}"
    case "$(pregunta '¿Los instalo ahora con pacman (descarga de internet)? [s/N]')" in
        s|S) pacman -S --needed --noconfirm "${FALTAN[@]}" || falla "pacman no pudo instalar los paquetes" ;;
        *) falla "instálalos con:  pacman -S --needed ${FALTAN[*]}" ;;
    esac
fi
[ -n "$PY" ] || PY=/ucrt64/bin/python.exe
echo "correcto (Python: $PY)"

paso "2/6 VitaSDK"
[ -n "${VITASDK:-}" ] || VITASDK=/c/vitasdk
VITASDK="$(cygpath -u "$VITASDK")"
[ -x "$VITASDK/bin/arm-vita-eabi-gcc.exe" ] || falla "no está VitaSDK en $VITASDK. Instálalo desde https://vitasdk.org (o define VITASDK)"
LIBS=()
for l in vitaGL vitashark SceShaccCgExt mathneon taihen_stub vorbisfile vorbis ogg z; do [ -f "$VITASDK/arm-vita-eabi/lib/lib$l.a" ] || LIBS+=("$l"); done
[ ${#LIBS[@]} -eq 0 ] || falla "a VitaSDK le faltan librerías: ${LIBS[*]}. Instálalas con vdpm (./install-all.sh)"
export VITASDK="$(cygpath -m "$VITASDK")" PATH="$(cygpath -u "$VITASDK")/bin:$PATH"
echo "correcto: $VITASDK"

paso "3/6 Tu copia del juego (Steam, Windows)"
JUEGO=""
busca() { local d; d="$(cygpath -u "${1//\"/}" 2>/dev/null)" || return 1; [ -f "$d/touhou_luna_nights.exe" ] && [ -f "$d/data.win" ] && { JUEGO="$d"; return 0; }; return 1; }
if [ $# -ge 1 ]; then busca "$1" || falla "en '$1' no están touhou_luna_nights.exe y data.win"
else
    for s in "/c/Program Files (x86)/Steam" "/c/Program Files/Steam" /c/SteamLibrary /d/Steam /d/SteamLibrary /e/Steam /e/SteamLibrary /f/SteamLibrary; do
        busca "$s/steamapps/common/Touhou Luna Nights" && break
    done
    if [ -z "$JUEGO" ]; then
        r="$(pregunta 'No lo encuentro. Arrastra aquí la carpeta del juego y pulsa Intro:')"
        [ -n "$r" ] && busca "$r" || falla "sin tu copia del juego no se puede generar nada"
    fi
fi
echo "encontrada: $JUEGO"
EXE="$JUEGO/touhou_luna_nights.exe"
[ "$(sha256sum "$EXE" | cut -d' ' -f1)" = "$SHA_EXE" ] && [ "$(sha256sum "$JUEGO/data.win" | cut -d' ' -f1)" = "$SHA_WIN" ] || falla "no es la versión admitida (Steam, app 851100, build 6049421)"
echo "versión correcta"

paso "4/6 Traducir la lógica del juego (varios minutos)"
GEN="$RAIZ/work/mixta/gen"
if [ -f "$GEN/.listo" ]; then echo "ya estaba traducida"
else
    rm -rf "$GEN"; mkdir -p "$GEN"
    corre "$PY" tools/petable.py "$(cygpath -m "$EXE")" work/mixta/gmltabla.json
    objdump -d -M intel --no-show-raw-insn -j .text --stop-address=0xd11280 "$EXE" > work/mixta/gml.txt 2>> "$REG" || falla "objdump no pudo leer el ejecutable"
    corre "$PY" tools/mixta/xlpe.py "$(cygpath -m "$EXE")" work/mixta/gmltabla.json work/mixta/gml.txt motor/src/yyc.cpp work/mixta/gen
    corre "$PY" tools/mixta/rapidas.py
    : > "$GEN/.listo"
fi
echo "correcto"

paso "5/6 Compilar el VPK (la primera vez, una hora o más)"
corre cmake -S motor -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
compila build/vita vsvita.vpk
[ -f build/vita/vsvita.vpk ] || falla "no se generó el VPK"
echo "correcto"

paso "6/6 Convertir los datos del juego"
corre cmake -S motor -B build/herramientas -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DVS_TOOLS_ONLY=ON
compila build/herramientas vsconv
D="$SALIDA/data/lunanights"; mkdir -p "$D/vsdata/fuentes" "$D/game"
corre ./build/herramientas/vsconv.exe all "$(cygpath -m "$JUEGO/data.win")" "$(cygpath -m "$JUEGO")" "$(cygpath -m "$D")"
cp fuentes/*.ttf "$D/vsdata/fuentes/" && cp "$EXE" "$D/game/" && cp -r "$JUEGO/data" "$D/game/" || falla "no se pudieron copiar los archivos del juego"
ESQ=""
for s in "/c/Program Files (x86)/Steam" "/c/Program Files/Steam" "$(dirname "$(dirname "$(dirname "$JUEGO")")")"; do
    [ -f "$s/appcache/stats/UserGameStatsSchema_851100.bin" ] && { ESQ="$s/appcache/stats/UserGameStatsSchema_851100.bin"; break; }
done
if [ -n "$ESQ" ] && "$PY" -c 'import PIL' 2>/dev/null; then
    "$PY" tools/logros_iconos.py "$(cygpath -m "$ESQ")" "$(cygpath -m "$D/vsdata/logros")" >> "$REG" 2>&1 || echo "aviso: no se pudieron bajar los iconos de los logros (se verán sin imagen)"
else
    echo "aviso: sin iconos de logros (hace falta Python con Pillow y haber abierto el juego en Steam)"
fi
cp build/vita/vsvita.vpk "$SALIDA/lunanights.vpk" || falla "no se pudo copiar el VPK"
printf '%s\r\n' "Para tu PS Vita (con VitaShell, por USB o FTP):" "1. Copia la carpeta data a la raíz de ux0: (combinar carpetas)." "2. Copia lunanights.vpk a la Vita e instálalo." "" "Hace falta ur0:data/libshacccg.suprx y Unsafe homebrew activado." "Pausa del juego (START): triángulo abre los logros. SELECT + L + R: menú MODS." "Solo para uso personal: no compartas el VPK ni los datos." > "$SALIDA/LEEME.txt"

paso "LISTO"
echo "Todo está en: $(cygpath -w "$SALIDA")"
