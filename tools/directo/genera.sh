#!/usr/bin/env bash
# Rehace listas/ (solo direcciones) desde tu copia de Steam; hace falta work/mixta/gen (paso 4 de CONVERTIR.bat).
# Para compilar la VPK con el traductor directo no hace falta: listas/ va en el repositorio (cmake -DVS_DIRECTO=ON).
cd "$(dirname "$0")/../.." || exit 1
python tools/directo/lista.py work/mixta/gmltabla.json work/mixta/gml.txt tools/directo/listas/funciones.tsv tools/directo/listas/nat.txt
