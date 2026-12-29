# Qué está haciendo cada hilo de un FL congelado, a partir de volcados de memoria.
# python herramientas/pilas.py COMPLETO.dmp [HILO | todos] CHICO.dmp...   (COMPLETO lleva toda la memoria; los chicos, sólo las pilas)
import bisect,collections,mmap,re,struct,sys
U=lambda f,b,o:struct.unpack_from('<'+f,b,o)
abierto=open(sys.argv[1],'rb'); B=mmap.mmap(abierto.fileno(),0,access=mmap.ACCESS_READ)
def partes(b):
    n,r=U('II',b,8)
    return {t:o for t,_,o in (U('III',b,r+12*i) for i in range(n))}
rg=[]; o=partes(B)[9]; n,base=U('QQ',B,o)
for j in range(n):
    a,s=U('QQ',B,o+16+16*j); rg.append((a,s,base)); base+=s
rg.sort(); st=[x[0] for x in rg]
def leer(a,l):
    out=bytearray()
    while l>0:
        i=bisect.bisect_right(st,a)-1
        if i<0 or a>=rg[i][0]+rg[i][1]: k=min(l,4096-(a&4095)); out+=bytes(k)
        else: k=min(l,rg[i][0]+rg[i][1]-a); q=rg[i][2]+a-rg[i][0]; out+=B[q:q+k]
        a+=k; l-=k
    return bytes(out)
class Mod:
    def __init__(s,ba,sz):
        b=s.b=leer(ba,sz); pe,=U('I',b,60); ex,_=U('II',b,pe+136); pd,ps=U('II',b,pe+160)
        s.pd=[U('III',b,pd+k) for k in range(0,ps-11,12)]; s.st=[x[0] for x in s.pd]; s.ex=[]
        if ex:
            nn,=U('I',b,ex+24); fa,na,oa=U('III',b,ex+28)
            for i in range(nn):
                q,=U('I',b,na+4*i); s.ex.append((U('I',b,fa+4*U('H',b,oa+2*i)[0])[0],b[q:b.index(b'\0',q)].decode('latin1')))
            s.ex.sort()
    def f(s,r):
        i=bisect.bisect_right(s.st,r)-1
        return s.pd[i] if i>=0 and r<s.pd[i][1] else None
    def nom(s,r):
        i=bisect.bisect_right(s.ex,(r,'~'))-1
        return f' {s.ex[i][1]}+{r-s.ex[i][0]:x}' if i>=0 and r-s.ex[i][0]<0x3000 else ''
mods=[]; o=partes(B)[4]
for k in range(U('I',B,o)[0]):
    ba,sz,_,_,nm=U('QIIII',B,o+4+108*k); L,=U('I',B,nm); mods.append((ba,sz,B[nm+4:nm+4+L].decode('utf-16le').split('\\')[-1]))
cache={}
mapa=[]
try:
    for l in open('build/gb1.map',encoding='latin1'):
        m=re.match(r' [0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16}) ',l)
        if m: mapa.append((int(m[2],16)-0x180000000,m[1]))
except OSError: pass
mapa.sort(); ms=[x[0] for x in mapa]
def hilos(b):
    o=partes(b)[3]
    return {x[0]:x for x in (U('IIIIQQIIII',b,o+4+48*k) for k in range(U('I',b,o)[0]))}
def pila(b,t):
    _,_,_,_,_,sa,sz,rva,_,co=t; reg=list(U('16Q',b,co+0x78)); rip,=U('Q',b,co+0xf8)
    def q(a):
        if rva and sa<=a<=sa+sz-8 and rva+a-sa+8<=len(b): return U('Q',b,rva+a-sa)[0]
        return U('Q',leer(a,8),0)[0]
    out=[]
    for _ in range(140):
        m=next((m for m in mods if m[0]<=rip<m[0]+m[1]),None)
        if not m: out.append(hex(rip)); break
        if m[0] not in cache: cache[m[0]]=Mod(m[0],m[1])
        M=cache[m[0]]; a=rip-m[0]
        out.append(m[2]+(' '+mapa[bisect.bisect_right(ms,a)-1][1][:120] if m[2]=='GB-1.vst3' and mapa else f'+{a:x}'+M.nom(a)))
        fn=M.f(a); primero=True; salto=False
        while fn:
            while fn[2]&1: fn=U('III',M.b,fn[2]&~1)
            o=fn[2]; vf,pro,cnt,fr=U('BBBB',M.b,o); off=a-fn[0]; i=0
            if fr&15 and (not primero or off>=pro): reg[4]=reg[fr&15]-(fr>>4)*16
            while i<cnt:
                donde,op=U('BB',M.b,o+4+2*i); k=op&15; inf=op>>4; w=lambda j:U('H',M.b,o+4+2*(i+j))[0]
                do=not primero or donde<=off; paso={1:2 if not inf else 3,4:2,5:3,8:2,9:3}.get(k,1)
                if do:
                    if k==0: reg[inf]=q(reg[4]); reg[4]+=8
                    elif k==1: reg[4]+=w(1)*8 if not inf else w(1)|w(2)<<16
                    elif k==2: reg[4]+=inf*8+8
                    elif k==4: reg[inf]=q(reg[4]+w(1)*8)
                    elif k==5: reg[inf]=q(reg[4]+(w(1)|w(2)<<16))
                    elif k==10: reg[4]+=8 if inf else 0; rip=q(reg[4]); reg[4]=q(reg[4]+24); salto=True
                i+=paso
            if vf>>3&4: fn=U('III',M.b,o+4+2*((cnt+1)&~1)); primero=False
            else: break
        if not salto: rip=q(reg[4]); reg[4]+=8
        if not rip: break
    return out
if __name__=='__main__':
    cual=sys.argv[2]; todas=collections.OrderedDict()
    for a in sys.argv[3:]:
        b=open(a,'rb').read() if a!=sys.argv[1] else B
        for i,t in hilos(b).items():
            if cual in('todos',str(i)): k=(i,tuple(pila(b,t))); todas[k]=todas.get(k,0)+1
    for (i,p),n in sorted(todas.items(),key=lambda x:(x[0][0],-x[1])): print(f'== hilo {i}, {n} veces'); print('\n'.join('  '+x for x in p))
