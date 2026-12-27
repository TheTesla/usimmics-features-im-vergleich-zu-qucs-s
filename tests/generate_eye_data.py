# Creates a random NRZ bit sequence (400 ps per bit) with jitter, noise and
# non-equidistant time steps and writes it as Qucs dataset.
import random,math,sys
random.seed(3); T=0.4e-9; N=400; bits=[random.getrandbits(1) for _ in range(N)]
edges=[]; 
for i in range(1,N):
    if bits[i]!=bits[i-1]: edges.append((i*T+random.gauss(0,0.02*T)+0.13e-9,bits[i]-bits[i-1]))
t=0;ts=[];v=[]
import bisect
tr=0.12*T
while t<N*T:
    y=bits[0]
    for e,s in edges:
        if e<t-12*tr: y+=s
        elif e<t+12*tr: y+=s*0.5*(1+math.tanh((t-e)/tr))
        else: break
    ts.append(t); v.append(y*0.8-0.4+random.gauss(0,0.012)); t+=T/20*random.uniform(0.5,1.5)
n=len(ts)
with open(sys.argv[1],'w') as f:
    f.write('<Qucs Dataset 26.2.0>\n<indep time %d>\n'%n+''.join('  %.12e\n'%x for x in ts)+'</indep>\n')
    f.write('<dep tran.v(out) time>\n'+''.join('  %.6e\n'%x for x in v)+'</dep>\n')
print(n)
