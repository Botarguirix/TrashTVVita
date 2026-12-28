# Resume el perfil de PC (--perfil): que funciones se llevan el tiempo de la logica. Uso: perfil.py <perfil> <exe>
import bisect,collections,re,subprocess,sys
pila=sys.argv[1]=='--pila' and sys.argv.pop(1)
if pila:
    t=open(sys.argv[1],errors='replace').read();l=[0]+[int(x,16) for x in re.findall(r'CAIDA \w+ en (\w+)',t)+re.search(r'^pila(.*)',t,re.M).group(1).split()]
else:l=[int(x,16) for x in open(sys.argv[1])]
b=l[0]
s=[]
for x in subprocess.run(['C:/msys64/ucrt64/bin/nm','-C',sys.argv[2]],capture_output=True,text=True,errors='replace').stdout.splitlines():
    p=x.split(' ',2)
    if len(p)==3 and p[1] in 'tT' and p[0]: s.append((int(p[0],16),p[2]))
s.sort();k=[a for a,_ in s];img=0x140000000;c=collections.Counter()
for r in l[1:]:
    a=r-b+img;i=bisect.bisect_right(k,a)-1;c[s[i][1] if 0<=i and a<k[-1]+65536 and r>=b else '(sistema)']+=1
if pila:
    for r in l[1:16]:i=bisect.bisect_right(k,r+img)-1;print('%x'%r,s[i][1][:140])
    sys.exit()
t=sum(c.values());print(t,'muestras')
for n,v in c.most_common(int(sys.argv[3]) if len(sys.argv)>3 else 30):print('%5.1f %% %s'%(100*v/t,n[:150]))
