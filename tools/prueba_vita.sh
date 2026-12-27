#!/bin/bash
# Instala build/vita/vspruebas.vpk, pone las pruebas de work/save_vita, pasa la introduccion y espera al final del recorrido.
# TOUR=work/save_vita_corta: solo los puntos lentos. PERFIL=no: sin perfilador (como se juega). Uso: prueba_vita.sh <numero> [minutos] [--sin-instalar]. Registro en work/vita<numero>.log. Reservar la consola antes.
T=${TOUR:-work/save_vita}; N=$1; MIN=${2:-8}; V=/mnt/d/Proyectos/TouhouLunaNightsVita; D=ux0:data/lunanights; S=$D/save; va() { timeout 100 bash tools/va.sh "$@"; }
if [ "$3" != --sin-instalar ]; then
  va fs upload --yes $V/build/vita/vspruebas.vpk $D/luna_$N.vpk | grep -o '"verified":[a-z]*'
  va app install --yes $D/luna_$N.vpk --timeout 90 | grep -o '"state":"[a-z]*"'
  va fs list ux0:app/LUNA00002 | grep -o '"eboot.bin","kind":"file","bytes":"[0-9]*"'; ls -l build/vita/eboot.bin | awk '{print "esperado", $5}'
fi
# Nombres nuevos en cada prueba (tour_N.txt...): el agente da por subido un nombre que antes se movio aunque no llegue a la carpeta
va fs upload --yes $V/$T/tour.txt $S/tour_$N.txt > /dev/null; [ "$PERFIL" = no ] || va fs upload --yes $V/$T/yycperfil $S/yycperfil_$N > /dev/null
for x in monkey godmode det $EXTRA; do va fs upload --yes $V/work/save/$x $S/${x}_$N > /dev/null; done
B=""; [ -f $T/bossrush.txt ] && { va fs upload --yes $V/$T/bossrush.txt $S/bossrush_$N.txt > /dev/null; B=bossrush_$N.txt; }   # jefes de uno en uno (opcional)
L=$(va fs list $S); Y=yycperfil_$N; [ "$PERFIL" = no ] && Y=""; for x in tour_$N.txt $Y $B monkey_$N godmode_$N det_$N $(for e in $EXTRA; do echo ${e}_$N; done); do echo "$L" | grep -q "\"$x\"" || { echo "FALTA $x en la consola: no se abre el juego"; exit 1; }; done; echo "archivos de prueba en su sitio"
va app launch LUNA00002 | grep -o '"observed_title_id":"[A-Z0-9]*"'; sleep 95   # el recorrido pasa solo la introduccion
va screen capture --output $V/build/capturas/p${N}_a.jpg > /dev/null; touch work/listo$N
for i in $(seq 1 $MIN); do sleep 55; va system snapshot | grep -q LUNA00002 || { echo "CERRADO en el minuto $i"; break; }; done
va screen capture --output $V/build/capturas/p${N}_b.jpg > /dev/null; va app close LUNA00002 > /dev/null; sleep 4
va fs move --yes $S/vsrunner.log $S/log_$N.log > /dev/null; va fs download $S/log_$N.log $V/work/vita$N.log | grep -o '"bytes":"[0-9]*"'
va fs mkdir --yes $S/pruebas_$N > /dev/null; for x in monkey_$N godmode_$N det_$N $(for e in $EXTRA; do echo ${e}_$N; done) tour_$N.txt $Y $B; do va fs move --yes $S/$x $S/pruebas_$N/$x > /dev/null; done
grep -c '^\[recorrido\] \[' work/vita$N.log; grep -c '^\[jefe\] \[' work/vita$N.log; grep 'terminado' work/vita$N.log; tail -1 work/vita$N.log | cut -c1-200
