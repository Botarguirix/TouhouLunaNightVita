"""Resumen por punto y por escenario de un registro con recorrido. Uso: resumen_recorrido.py <registro> [max pasos/s para listar]"""
import re,sys,collections
L=open(sys.argv[1],errors='ignore').read().split('\n'); tope=float(sys.argv[2]) if len(sys.argv)>2 else 58
P=collections.defaultdict(list); ult=''
for l in L:
    if l.startswith('[yycperf] f-1') and ult: P[ult][-1][5]=l.split('fotograma | ',1)[-1]   # el perfil sale justo despues de su punto
    m=re.match(r'\[recorrido\] \[.*?\] \d+/\d+ (\S+) (\S+) \| (\d+) pasos/s.*?(\d+) perdidos.*?logica ([\d.]+)/.*?dibujo ([\d.]+)/',l)
    if m: P[m[1]].append([int(m[3]),int(m[4]),float(m[5]),float(m[6]),m[2],'']); ult=m[1]
for e,v in P.items():
    n=len(v); print(f"{e}: {n} puntos, >=58: {sum(x[0]>=58 for x in v)}, sin perdidos: {sum(x[1]==0 for x in v)}, peor {min(v)[0]} en {min(v)[4]}, logica {sum(x[2] for x in v)/n:.1f} + dibujo {sum(x[3] for x in v)/n:.1f}")
for e,v in P.items():
    for x in sorted(v):
        if x[0]<tope or x[1]>60: print(e,x[4],x[0],'pasos/s perdidos',x[1],'logica',x[2],'dibujo',x[3],'|',re.sub(r'Object_','',x[5])[:420])
