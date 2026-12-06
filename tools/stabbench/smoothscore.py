import numpy as np, sys
# out path of the content, from the true poses and the correction of the stabilizer
def lp(x,cut,fps):  # ideal low-pass, with a mirrored extension so that the ends do not ring
    n=len(x); y=np.concatenate([x[::-1],x,x[::-1]]); X=np.fft.rfft(y); f=np.fft.rfftfreq(len(y),1/fps); X[f>cut]=0
    return np.fft.irfft(X,len(y))[n:2*n]
def report(name,t,corr,fps=25.0,zoomPct=None):
    # t: truth (tx ty th s | wanted...), corr: (n,2) correction in px, sign unknown -> chosen
    n=len(t); T=t[:,:2]; W=t[:,4:6]
    best=None
    for sx in (1,-1):
        for sy in (1,-1):
            out=-T+np.stack([sx*corr[:,0],sy*corr[:,1]],1)
            e=out-(-W); e-=e.mean(0)
            r=np.sqrt((e**2).sum(1).mean())
            if best is None or r<best[0]: best=(r,out,sx,sy)
    r,out,sx,sy=best
    ideal=-W
    e=(out-ideal); e-=e.mean(0)
    hp=out-np.stack([lp(out[:,0],1.0,fps),lp(out[:,1],1.0,fps)],1)       # what still shakes above 1 Hz
    lo=np.stack([lp(out[:,0],0.5,fps),lp(out[:,1],0.5,fps)],1)-np.stack([lp(ideal[:,0],0.5,fps),lp(ideal[:,1],0.5,fps)],1)  # the intended motion kept?
    lo-=lo.mean(0)
    jerk=np.diff(out,2,axis=0); 
    print('%-22s total error %.2f px | shake left (>1Hz) %.2f | intent error (<0.5Hz) %.2f | accel rms %.3f | max correction %.1f px %s'%(
        name,r,np.sqrt((hp**2).sum(1).mean()),np.sqrt((lo**2).sum(1).mean()),np.sqrt((jerk**2).sum(1).mean()),np.abs(corr).max(),
        ('zoom %.1f%%'%zoomPct) if zoomPct is not None else ''))
    return out
if __name__=='__main__':
    t=np.loadtxt(sys.argv[1]); v=np.loadtxt(sys.argv[2])
    T=t[:,:2]
    # no stabilization, and vidstab
    report('none',t,np.zeros((len(t),2)))
    report('vidstab',t,v[:,4:6],zoomPct=v[:,7].max())
