import numpy as np
def diffmat(n,k):
    D=np.eye(n)
    for _ in range(k): D=np.diff(D,axis=0)
    return D
def l1_path(Y,m,w=(1.0,1.0,10.0),fid=0.0,rho=1.0,iters=300):
    """P minimises w1|D1P|+w2|D2P|+w3|D3P| + fid*|P-Y|  s.t. |P-Y|<=m   (ADMM, L1 trend filtering + crop window)"""
    n=len(Y); Ds=[diffmat(n,k) for k in (1,2,3)]
    A=sum(D.T@D for D in Ds)+np.eye(n)
    L=np.linalg.cholesky(A); solve=lambda b: np.linalg.solve(L.T,np.linalg.solve(L,b))
    z=[np.zeros(n-k) for k in (1,2,3)]; lam=[np.zeros(n-k) for k in (1,2,3)]
    u=np.zeros(n); mu=np.zeros(n); P=Y.copy()
    for it in range(iters):
        rhs=sum(D.T@(zk-lk) for D,zk,lk in zip(Ds,z,lam))+(Y+u-mu)
        P=solve(rhs)
        for k in range(3):
            v=Ds[k]@P+lam[k]; z[k]=np.sign(v)*np.maximum(np.abs(v)-w[k]/rho,0); lam[k]=lam[k]+Ds[k]@P-z[k]
        v=P-Y+mu                                  # data term and window: prox of fid*|u| + box
        u=np.clip(np.sign(v)*np.maximum(np.abs(v)-fid/rho,0),-m,m); mu=mu+P-Y-u
    return np.clip(P,Y-m,Y+m)
def gauss_path(Y,sigma):
    n=len(Y); k=int(4*sigma)+1; ker=np.exp(-0.5*(np.arange(-k,k+1)/sigma)**2); out=np.zeros(n)
    for i in range(n):
        lo=max(0,i-k); hi=min(n,i+k+1); w=ker[lo-i+k:hi-i+k]; out[i]=(Y[lo:hi]*w).sum()/w.sum()
    return out
