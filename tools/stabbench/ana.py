import numpy as np, sys
def load_truth(fn):
    t=np.loadtxt(fn); return t  # tx ty theta scale | wanted tx ty theta scale
def rel_truth(t):
    n=len(t); out=np.zeros((n,4))
    for i in range(1,n):
        tx,ty,th,s=t[i,:4]; px,py,pth,ps=t[i-1,:4]
        dx,dy=(px-tx)/s,(py-ty)/s
        c,sn=np.cos(-th),np.sin(-th)
        out[i]=[c*dx-sn*dy, sn*dx+c*dy, pth-th, ps/s]
    return out   # image motion of the content, frame i-1 -> i: tx ty rot scale
if __name__=='__main__':
    t=load_truth(sys.argv[1]); v=np.loadtxt(sys.argv[2])
    r=rel_truth(t)[1:]; vs=v[1:,:3]
    for k,nm in enumerate(['x','y','alpha']):
        a=r[:,k]; b=vs[:,k]
        A=np.vstack([a,np.ones_like(a)]).T; sl,ic=np.linalg.lstsq(A,b,rcond=None)[0]
        print(nm,'slope %.3f intercept %.4f corr %.4f'%(sl,ic,np.corrcoef(a,b)[0,1]), ' rms truth %.4f'%a.std())
