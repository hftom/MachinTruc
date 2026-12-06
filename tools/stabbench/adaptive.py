import numpy as np, sys
from l1 import gauss_path
def adaptive_path(Y,fps,smin,smax,v0):
    """Gaussian smoothing whose width follows the intended speed: short during a pan, long when the camera only floats."""
    ref=gauss_path(Y,0.5*fps)                      # a first idea of the intended path
    v=np.abs(np.gradient(ref))*fps                 # its speed, px/s
    sig=smin+(smax-smin)*np.exp(-v/v0)             # frames
    n=len(Y); out=np.zeros(n)
    for i in range(n):
        s=sig[i]*fps; k=int(3*s)+1; lo=max(0,i-k); hi=min(n,i+k+1)
        w=np.exp(-0.5*((np.arange(lo,hi)-i)/s)**2); out[i]=(Y[lo:hi]*w).sum()/w.sum()
    return out
def run(c,fps=50.0):
    d='work/%s/'%c
    cl=np.loadtxt(d+'clean.txt'); sh=np.loadtxt(d+'shaken.txt'); tr=np.loadtxt(d+'shaken.truth')
    Yo=np.cumsum(np.stack([-cl[:,0],-cl[:,1]],1),0); Ye=np.cumsum(np.stack([-sh[:,0],-sh[:,1]],1),0)
    out=[]
    def add(name,fn):
        Pe=np.stack([fn(Ye[:,0]),fn(Ye[:,1])],1); Po=np.stack([fn(Yo[:,0]),fn(Yo[:,1])],1)
        leak=Pe-Po; leak-=leak.mean(0); dist=Po-Yo; dist-=dist.mean(0)
        crop=100*2*max(np.abs(Pe[:,0]-Ye[:,0]).max()/1280,np.abs(Pe[:,1]-Ye[:,1]).max()/720)
        out.append((name,np.sqrt((leak**2).sum(1).mean()),np.sqrt((dist**2).sum(1).mean()),crop))
    for s in (0.15,0.25,0.4,0.6,1.0): add('fixed sigma %.2f s'%s,lambda y,s=s:gauss_path(y,s*fps))
    for smin in (0.15,0.25):
        for smax in (0.6,1.0):
            for v0 in (25,80):
                add('adaptive %.2f..%.1f s v0=%d'%(smin,smax,v0),lambda y,a=smin,b=smax,v=v0:adaptive_path(y,fps,a,b,v))
    print(c); print('  %-28s %10s %11s %8s'%('smoother','shake left','distortion','crop'))
    for r in out: print('  %-28s %7.2f px %8.2f px %7.1f%%'%r)
if __name__=="__main__": run(sys.argv[1])
