import numpy as np, sys
from l1 import l1_path, gauss_path
def run(c,fps=50.0,verbose=True):
    d='work/%s/'%c
    cl=np.loadtxt(d+'clean.txt'); sh=np.loadtxt(d+'shaken.txt'); tr=np.loadtxt(d+'shaken.truth')
    Yo=np.cumsum(np.stack([-cl[:,0],-cl[:,1]],1),0); Ye=np.cumsum(np.stack([-sh[:,0],-sh[:,1]],1),0); T=tr[:,:2]
    shk=np.sqrt(((T-T.mean(0))**2).sum(1).mean())
    rows=[]
    def add(name,Pfn):
        Pe=np.stack([Pfn(Ye[:,0],0),Pfn(Ye[:,1],1)],1)       # smoothed path of the shaken clip
        Po=np.stack([Pfn(Yo[:,0],0),Pfn(Yo[:,1],1)],1)       # of the clean clip
        leak=Pe-Po; leak-=leak.mean(0)
        dist=Po-Yo; dist-=dist.mean(0)
        crop=100*2*max(np.abs(Pe[:,0]-Ye[:,0]).max()/1280,np.abs(Pe[:,1]-Ye[:,1]).max()/720)
        rows.append((name,np.sqrt((leak**2).sum(1).mean()),np.sqrt((dist**2).sum(1).mean()),crop,np.diff(Pe,2,axis=0).std()))
    for s in (0.15,0.25,0.4,0.6,1.0): add('gaussian sigma %.2f s'%s,lambda y,k,s=s:gauss_path(y,s*fps))
    for m in (50,75,100):
        for fid in (0.0,0.1,0.3):
            add('L1 margin %d fid %.1f'%(m,fid),lambda y,k,m=m,fid=fid:l1_path(y,m*(1 if k==0 else 0.5625),(1,1,10),fid))
    if verbose:
        print('%s: injected shake %.1f px rms'%(c,shk))
        print('  %-26s %12s %12s %10s %8s'%('smoother','shake left','distortion','crop','accel'))
        for r in rows: print('  %-26s %9.2f px %9.2f px %8.1f%% %8.3f'%r)
    return rows
if __name__=='__main__': run(sys.argv[1])
