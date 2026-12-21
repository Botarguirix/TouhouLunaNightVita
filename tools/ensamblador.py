"""Vuelca una funcion del juego en ensamblador compacto con nombres y constantes. Uso: ensamblador.py <direccion hex>"""
import re,sys,struct,os
sys.path.insert(0,'tools'); a=sys.argv[1]; exe=r"C:/Program Files (x86)/Steam/steamapps/common/Touhou Luna Nights/touhou_luna_nights.exe"
D=open(exe,'rb').read(); pe=struct.unpack_from('<I',D,60)[0]; n=struct.unpack_from('<H',D,pe+6)[0]; o=pe+24+struct.unpack_from('<H',D,pe+20)[0]; base=struct.unpack_from('<I',D,pe+52)[0]
S=[struct.unpack_from('<IIII',D,o+40*k+8) for k in range(n)]
def rd(v,l):
    for vs,va,rs,rp in S:
        if base+va<=v<base+va+rs: return D[rp+v-base-va:rp+v-base-va+l]
    return None
nom={}
for m in re.finditer(r'X\(E(\w{6}), "(\w+)"',open('motor/src/yyc.cpp',encoding='utf8',errors='ignore').read()): nom[m[1]]=m[2]
nom.update({'4048e0':'rfree','d377b0':'REAL','d37310':'INT','d35fa0':'BOOL','d46ca0':'CMP','d1a3a0':'getv(self,id,idx,out)','d1af30':'setv','d1afb0':'getT_var','d1b1b0':'setT_var','d34fb0':'getT_bi','d1acc0':'setT_bi','d35c50':'arrLval','404790':'asigna','4058d0':'copia','404a40':'arrGet','404e90':'rv+int','404f00':'rv-int','404ba0':'rv*int','404cb0':'rv*dbl','404b00':'rv/dbl','404c40':'rv-rv','404df0':'int-rv','404d50':'int+rv','4053d0':'+=','404fa0':'-=','405520':'*=','4056d0':'/=','405310':'+=int','d34d50':'LLAMA(self,other,out,n,id,args)','40b930':'cos360?','424ec0':'f424ec0'})
L=open('work/mixta/gml.txt',errors='ignore').read(); i=L.find('\n  '+a+':\t'); prev=''
for l in L[i+1:i+900000].split('\n'):
    l=re.sub(r'\s+',' ',l.split('#')[0]).strip()
    if not l: continue
    if 'int3' in l and prev: break
    if re.match(r'^[0-9a-f]+ <|^\w+:$',l) and prev: break
    prev=l; x=l
    m=re.search(r'call 0x(\w{6})',l)
    if m: x=l+'   ; '+nom.get(m[1],'?')
    for m in re.finditer(r'(QWORD|DWORD) PTR ds:0x(\w+)',l):
        b=rd(int(m[2],16),8)
        if b and 'xmm' in l and len(b)==8: x+='   ; =%r'%(struct.unpack('<d',b)[0] if m[1]=='QWORD' else struct.unpack('<f',b[:4])[0])
    print(x.replace('DWORD PTR ','').replace('QWORD PTR ','q'))
