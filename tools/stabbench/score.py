import numpy as np, sys
from ana import load_truth, rel_truth
t=load_truth(sys.argv[1]); v=np.loadtxt(sys.argv[2])
r=rel_truth(t)[1:]; x=-v[1:,0]; y=-v[1:,1]; a=v[1:,2]
ex=x-r[:,0]; ey=y-r[:,1]; ea=a-r[:,2]
err=np.hypot(ex,ey)
print('  translation error: rms %.3f px, 95%% %.3f, max %.2f | rotation error rms %.2f mrad (truth rms %.1f) | bad frames(>1px): %d/%d'%(
    np.sqrt((err**2).mean()),np.percentile(err,95),err.max(),1000*np.sqrt((ea**2).mean()),1000*r[:,2].std(),(err>1).sum(),len(err)))
