# Iconos de logros desde el esquema local de Steam a <vsdata>/logros. Uso: python -I tools/logros_iconos.py <UserGameStatsSchema_851100.bin> work/out/vsdata/logros
import sys,struct,urllib.request,io,os
from PIL import Image
d=open(sys.argv[1],'rb').read()
def rd(i):
    out={}
    while True:
        t=d[i]; i+=1
        if t==8: return out,i
        e=d.index(b'\0',i); k=d[i:e].decode('utf8','replace'); i=e+1
        if t==0: v,i=rd(i)
        elif t==1: e=d.index(b'\0',i); v=d[i:e].decode('utf8','replace'); i=e+1
        elif t in (2,3,4,6): v=struct.unpack_from('<i',d,i)[0]; i+=4
        elif t==7: v=0; i+=8
        out[k]=v
kv,_=rd(0); res={}
def walk(n):
    if isinstance(n,dict):
        if 'name' in n and isinstance(n.get('display'),dict): res[n['name']]=(n['display'].get('icon'),n['display'].get('icon_gray'))
        for v in n.values(): walk(v)
walk(kv)
out=sys.argv[2]; os.makedirs(out,exist_ok=True); tot=0
for k,(a,b) in sorted(res.items()):
    for h,suf in ((a,''),(b,'_gris')):
        if not h or not k.startswith('touhou_'): continue
        u='https://cdn.cloudflare.steamstatic.com/steamcommunity/public/images/apps/851100/'+h
        raw=urllib.request.urlopen(urllib.request.Request(u,headers={'User-Agent':'icon-fetch'}),timeout=30).read(); tot+=len(raw)
        Image.open(io.BytesIO(raw)).convert('RGBA').resize((64,64)).save(f'{out}/{k}{suf}.png')
print(len(os.listdir(out)),'archivos',tot//1024,'KB bajados')
