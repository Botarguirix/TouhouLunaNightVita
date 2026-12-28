#!/usr/bin/env bash
# Banco del traductor directo sobre las funciones de Luna (MSYS2 MINGW32). Uso: bash tools/directo/banco.sh [semillas]; salida en work/directo/banco_N.txt
cd "$(dirname "$0")/../.." || exit 1
export PATH=/c/msys64/mingw32/bin:$PATH
EXE="${EXE:-/c/Program Files (x86)/Steam/steamapps/common/Touhou Luna Nights/touhou_luna_nights.exe}"
gcc -O2 -msse2 -Itools/directo -o work/directo/banco.exe tools/directo/{banco.c,banco_asm.S,armsim.c,dslow.c,emit.c,x86dec.c,imgload.c} || exit 1
cd work/directo || exit 1
for p in 0 1 2 3; do timeout ${T:-500} ./banco.exe "$EXE" funciones.tsv nat.txt abi.txt $p 4 ${1:-8} > banco_$p.txt 2>&1 & done; wait
grep -h ^RESUMEN banco_?.txt
cat banco_?.txt | grep -vE '^(TOT|RESUMEN)' | sed -E 's/^[0-9a-f]+ s[0-9]+:? //; s/[0-9a-f]{4,}/H/g; s/[0-9]+/N/g' | cut -c1-60 | sort | uniq -c | sort -rn | head -6
