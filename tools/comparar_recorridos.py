"""Compara dos registros con el mismo recorrido, punto a punto. Uso: comparar_recorridos.py <antes> <despues>"""
import re,sys
def l(f):
    d={}
    for x in open(f,errors='ignore'):
        m=re.match(r'\[recorrido\] \[.*?\] \d+/\d+ (\S+) (\S+) \| (\d+) pasos/s.*?logica ([\d.]+)/.*?dibujo ([\d.]+)/',x)
        if m: d[m[1],m[2]]=(int(m[3]),float(m[4]),float(m[5]))
    return d
a,b=l(sys.argv[1]),l(sys.argv[2]); c=[k for k in a if k in b]
for k in c:
    if min(a[k][0],b[k][0])<58: print(*k,a[k],'->',b[k])
for e in sorted({k[0] for k in c}):
    q=[k for k in c if k[0]==e]; n=len(q); print(e,n,'puntos; >=58:',sum(a[k][0]>=58 for k in q),'->',sum(b[k][0]>=58 for k in q),'; logica %.2f -> %.2f; dibujo %.2f -> %.2f'%tuple(sum(d[k][i] for k in q)/n for i in (1,2) for d in (a,b)))
