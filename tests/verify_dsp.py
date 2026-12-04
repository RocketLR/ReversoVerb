import math, numpy as np
sr=48000; hpi=math.pi/2
def pow2ge(n):
    p=1
    while p<n: p*=2
    return p
class Rev:
    def __init__(s,n):
        n=pow2ge(n); s.buf=np.zeros(n); s.mask=n-1; s.w=0; s.kmax=n//2-4
        s.on=[0,0]; s.k=[0,0]; s.kf=[1e12,1e12]; s.L=[1,1]; s.X=[1,1]; s.main=0
    def due(s):
        m=s.main; o=1-m
        return (not s.on[m] or s.k[m]>=s.L[m]) and not s.on[o]
    def free(s): return not s.on[1-s.main]
    def trig(s,L,X):
        m=s.main; o=1-m
        if s.on[m]: s.kf[m]=min(s.kf[m],s.k[m])
        s.k[o]=0; s.kf[o]=1e12; s.L[o]=L; s.X[o]=X; s.on[o]=1; s.main=o
    def proc(s,x,fb,sw):
        o=0.0; of=0.0
        for h in (0,1):
            if not s.on[h]: continue
            k=s.k[h]; X=s.X[h]
            g= math.sin(hpi*k/X) if k<X else 1.0
            if k>=s.kf[h]:
                t=(k-s.kf[h])/X
                if t>=1: s.on[h]=0; g=0
                else: g*=math.cos(hpi*t)
            v=(1-sw+sw*min(k/s.L[h],1)**2)*s.buf[(s.w-1-2*k)&s.mask]
            o+=g*v; of+=g*g*v
            s.k[h]+=1
            if s.k[h]>s.kmax: s.on[h]=0
        t=fb*of
        if abs(t)>0.8:
            g=(abs(t)-0.8)*5; t=math.copysign(0.8+0.2*g/(1+g),t)
        s.buf[s.w]=x+t; s.w=(s.w+1)&s.mask
        return o

def run_rev(x, Lms=400, xf=0.15, fb=0.0, sw=0.0):
    r=Rev(6.2*sr); L=int(Lms*sr/1000); X=max(16,int(L*xf)); y=np.zeros_like(x)
    for n,v in enumerate(x):
        if r.due(): r.trig(L,X)
        y[n]=r.proc(v,fb,sw)
    return y

# 1) reversal correctness: a rising ramp chunk should come out falling
x=np.zeros(sr); x[:sr]=np.sin(2*np.pi*3*np.arange(sr)/sr)*np.linspace(0,1,sr)
y=run_rev(x,Lms=250)
seg=y[int(.25*sr)+2000:int(.5*sr)-2000]
print("1) reversed chunk envelope falling (ramp input):", np.abs(seg[:2000]).max()>np.abs(seg[-2000:]).max())

# 2) steady sine: amplitude stability / clicks (max sample-to-sample jump vs sine slope)
f=220; x=0.5*np.sin(2*np.pi*f*np.arange(2*sr)/sr)
y=run_rev(x,Lms=300,xf=0.15)[sr//2:]
d=np.abs(np.diff(y)).max(); slope=0.5*2*np.pi*f/sr*1.42
print(f"2) max step {d:.4f} vs max legit slope (equal-power peak) {slope:.4f} ->", "no clicks" if d<=slope*1.01 else "CLICK")
print("   rms in %.3f out %.3f" % (np.sqrt(np.mean(x**2)), np.sqrt(np.mean(y**2))))

# 3) feedback stability with worst-case settings on noise and on low sine
for name,sig in (("noise",np.random.default_rng(1).standard_normal(3*sr)*0.3),("40Hz",0.8*np.sin(2*np.pi*40*np.arange(3*sr)/sr))):
    y=run_rev(np.concatenate([sig,np.zeros(4*sr)]),Lms=200,xf=0.5,fb=0.95,sw=0)
    print(f"3) fb 95% {name}: peak {np.abs(y).max():.2f}, last-second rms {np.sqrt(np.mean(y[-sr:]**2)):.3f}")

# 4) FDN: RT60 check
def fdn_ir(decay=2.0, size=55, damp=20000, n=3*sr):
    sz=0.25*10**(size/100); bd=np.array([.0313,.0379,.0431,.0477,.0539,.0613,.0677,.0731])*sr
    d=bd*sz; N=pow2ge(.25*sr); B=np.zeros((8,N)); w=0
    g=np.exp(-6.907755/(decay*sr)*d); da=0 if damp>=19990 else math.exp(-2*math.pi*min(damp,.45*sr)/sr); lp=np.zeros(8)
    H=np.array([[1]])
    for _ in range(3): H=np.block([[H,H],[H,-H]])
    H=H/math.sqrt(8); out=np.zeros(n); di=d.astype(int)
    for t in range(n):
        y=B[np.arange(8),(w-di)&(N-1)]
        lp=y+da*(lp-y); v=H@(g*lp)
        inj=0.35*(1.0 if t==0 else 0.0)
        v=v+inj*np.array([1,1,-1,-1,1,1,-1,-1])
        B[:,w]=v; w=(w+1)&(N-1)
        out[t]=(y[0]-y[2]+y[4]-y[6])*.5
    return out
ir=fdn_ir(2.0,damp=20000)
e=np.cumsum(ir[::-1]**2)[::-1]; edb=10*np.log10(e/e[0]+1e-30)
t5=np.argmax(edb<-5); t35=np.argmax(edb<-35)
print("4) FDN RT60 target 2.0 s, measured (T30 extrapolated): %.2f s" % ((t35-t5)/sr*2))
print("   IR peak %.3f, energy %.3f" % (np.abs(ir).max(), np.sum(ir**2)))
