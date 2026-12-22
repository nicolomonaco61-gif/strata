# samples.py <render exe> <out dir>: processed only, loudness matched to the original
import numpy as np, subprocess, sys
from scipy.io import wavfile
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy.signal import stft
fig,ax=plt.subplots(3,3,figsize=(18,11))
for r,(src,pre,bpm,name) in enumerate([('808','808',102,'808'),('reese','reese',102,'reese_bass'),('drum','loop',117,'drumloop')]):
    x=np.fromfile(f'/tmp/u/{src}.f32','f4').reshape(-1,2)
    for c,(v,lab) in enumerate([(None,'originale'),('warm','caldo'),('broken','sbriciolato')]):
        y=x
        if v:
            subprocess.run([sys.argv[1],f'{pre}-{v}',str(bpm),f'/tmp/u/{src}.f32','/tmp/o.f32'],check=True); y=np.fromfile('/tmp/o.f32','f4').reshape(-1,2)
            g=min(x.std()/y.std(),.97/abs(y).max()); y=y*g; wavfile.write(f'{sys.argv[2]}/{name}_{lab}.wav',48000,(y*32767).astype('i2'))
        m=y.mean(1); F=np.abs(np.fft.rfft(m))**2; q=np.fft.rfftfreq(len(m),1/48000)
        print(f'{name:11}{lab:12} rms %.1f peak %.2f '%(20*np.log10(y.std()),abs(y).max()),[float(round(10*np.log10(F[(q>=a)&(q<b)].sum()/F.sum()+1e-12),1)) for a,b in [(20,60),(60,100),(100,250),(250,800),(800,2500),(2500,7000),(7000,18000)]])
        f,t,Z=stft(m,48000,nperseg=2048,noverlap=1536); ax[r,c].pcolormesh(t[::2],f[1:],20*np.log10(abs(Z)+1e-6)[1:,::2],vmin=-90,vmax=-20,cmap='inferno'); ax[r,c].set_yscale('log'); ax[r,c].set_ylim(30,18000); ax[r,c].set_title(name+' '+lab)
plt.tight_layout(); plt.savefig('/tmp/s.png',dpi=65)
