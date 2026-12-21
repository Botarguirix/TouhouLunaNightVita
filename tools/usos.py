"""Que funciones integradas llama cada funcion gml. Uso: usos.py <exe> <patron de nombre de funcion gml>"""
import json,re,struct,bisect,collections,sys
e=open(sys.argv[1],'rb').read()
pe=struct.unpack_from('<I',e,60)[0];so=pe+24+struct.unpack_from('<H',e,pe+20)[0];S=[struct.unpack_from('<4I',e,so+40*k+8) for k in range(struct.unpack_from('<H',e,pe+6)[0])]
def o(a):
    for vs,va,rs,ro in S:
        if va<=a-0x400000<va+rs: return a-0x400000-va+ro
def s(a): p=o(a); return e[p:e.index(b'\0',p)].decode('latin1')
F={'%x'%(a+4):s(struct.unpack_from('<I',e,o(a))[0]) for a in range(0x10ec3a8,0x10ec8a8,8)}
T=json.load(open('work/mixta/gmltabla.json')); L=sorted((v,k) for k,v in T.items()); K=[x[0] for x in L]
R=collections.defaultdict(collections.Counter)
for l in open('work/mixta/gml.txt'):
    m=re.search(r'^ *([0-9a-f]+):.*(?:ds:0x(10ec[0-9a-f]{3})|call +0x([0-9a-f]+))',l)
    if not m: continue
    f=L[bisect.bisect(K,int(m[1],16))-1][1]
    if not re.search(sys.argv[2],f): continue
    if m[2] and m[2] in F: R[f][F[m[2]]]+=1
    elif m[3]: a=int(m[3],16); R[f]['gml:'+L[bisect.bisect(K,a)-1][1] if a<0xd11280 else 'E%x'%a]+=1
for f,c in R.items(): print(f, dict(c.most_common(40)))
