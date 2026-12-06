import numpy as np
w,h=1536,864
img=np.fromfile('frame.raw',dtype=np.uint8).reshape(h,w).astype(np.float64)
# a sub-pixel shift and a 3% zoom, as a stabilizing warp does: output (x,y) samples the source at the mapped position
def coords(shift,zoom,cx=w/2,cy=h/2,ox=128,oy=72,vw=1280,vh=720):
    yy,xx=np.mgrid[0:vh,0:vw].astype(np.float64)
    sx=cx+(xx-vw/2+0.5)/zoom+shift[0]-0.5; sy=cy+(yy-vh/2+0.5)/zoom+shift[1]-0.5
    return sx,sy
def bilinear(sx,sy):
    x0=np.floor(sx).astype(int); y0=np.floor(sy).astype(int); fx=sx-x0; fy=sy-y0
    g=lambda yy,xx: img[np.clip(yy,0,h-1),np.clip(xx,0,w-1)]
    return (g(y0,x0)*(1-fx)+g(y0,x0+1)*fx)*(1-fy)+(g(y0+1,x0)*(1-fx)+g(y0+1,x0+1)*fx)*fy
def kernel_sep(sx,sy,k,taps):
    x0=np.floor(sx).astype(int); y0=np.floor(sy).astype(int); fx=sx-x0; fy=sy-y0
    out=np.zeros_like(sx); half=taps//2
    for j in range(1-half,half+1):
        wy=k(fy-j)
        row=np.zeros_like(sx)
        for i in range(1-half,half+1):
            row+=k(fx-i)*img[np.clip(y0+j,0,h-1),np.clip(x0+i,0,w-1)]
        out+=wy*row
    return out
def catmull(t,a=-0.5):
    t=np.abs(t); r=np.zeros_like(t)
    m1=t<=1; m2=(t>1)&(t<2)
    r[m1]=(a+2)*t[m1]**3-(a+3)*t[m1]**2+1
    r[m2]=a*t[m2]**3-5*a*t[m2]**2+8*a*t[m2]-4*a
    return r
def mitchell(t,B=1/3,C=1/3):
    t=np.abs(t); r=np.zeros_like(t); m1=t<1; m2=(t>=1)&(t<2)
    r[m1]=((12-9*B-6*C)*t[m1]**3+(-18+12*B+6*C)*t[m1]**2+(6-2*B))/6
    r[m2]=((-B-6*C)*t[m2]**3+(6*B+30*C)*t[m2]**2+(-12*B-48*C)*t[m2]+(8*B+24*C))/6
    return r
def lanczos(t,a=3):
    return np.where(np.abs(t)<a,np.sinc(t)*np.sinc(t/a),0.0)
def sharp(a):  # high frequency energy: variance of the Laplacian
    l=-4*a[1:-1,1:-1]+a[:-2,1:-1]+a[2:,1:-1]+a[1:-1,:-2]+a[1:-1,2:]
    return l.var()
rng=np.random.default_rng(3)
res={'bilinear':[],'catmull-rom':[],'mitchell':[]}; shp={'ref (lanczos3)':[], 'bilinear':[],'catmull-rom':[],'mitchell':[]}
for trial in range(4):
    shift=(rng.uniform(-30,30),rng.uniform(-18,18)); zoom=1.0+rng.uniform(0.01,0.06)
    sx,sy=coords(shift,zoom)
    ref=kernel_sep(sx,sy,lanczos,6)
    outs={'bilinear':bilinear(sx,sy),'catmull-rom':kernel_sep(sx,sy,catmull,4),'mitchell':kernel_sep(sx,sy,mitchell,4)}
    shp['ref (lanczos3)'].append(sharp(ref))
    for k,o in outs.items():
        res[k].append(np.sqrt(((o-ref)**2).mean())); shp[k].append(sharp(o))
print('error against a lanczos3 reference (rms grey levels), 4 random sub-pixel shifts with 1-6%% zoom:')
for k,v in res.items(): print('  %-12s %.2f'%(k,np.mean(v)))
print('sharpness kept (variance of the Laplacian, relative to the reference):')
for k,v in shp.items(): print('  %-16s %.3f'%(k,np.mean(v)/np.mean(shp['ref (lanczos3)'])))
