import numpy as np, subprocess, sys, os
from scipy.io import wavfile
from scipy.signal import butter, sosfilt
SR,BPM=48000,140; beat=60/BPM; bars=4; N=int(bars*4*beat*SR); rng=np.random.default_rng(3); out=sys.argv[1]; exe=sys.argv[2]; os.makedirs(out,exist_ok=True)
def filt(x,f,k): return sosfilt(butter(2,f,k,fs=SR,output='sos'),x)
def add(b,s,x):
    i=int(s*beat*SR); n=min(len(x),N-i); b[i:i+n]+=x[:n]
def saw(f,n,p=0):
    t=np.arange(n)/SR; return sum(np.sin(2*np.pi*f*k*t+p*k)/k for k in range(1,min(60,int(18000/f))))*.6
def env(n,a,r):
    e=np.ones(n); A,R=int(a*SR),min(n,int(r*SR)); e[:A]=np.linspace(0,1,A); e[-R:]*=np.linspace(1,0,R); return e
bass=np.zeros(N)
for b in range(bars):
    f0=[43.65,43.65,51.91,38.89][b]
    for s,l in [(0,1.4),(1.5,.9),(2.5,.9),(3.5,.45)]:
        n=int(l*beat*SR); x=saw(f0*2,n)+saw(f0*2*1.006,n,1); x=filt(x,1800,'low')*.25+.55*np.sin(2*np.pi*f0*np.arange(n)/SR); add(bass,b*4+s,x*env(n,.004,.03))
dr=np.zeros(N); t=np.arange(int(.35*SR))/SR
kick=np.sin(2*np.pi*(48*t+ 9*(1-np.exp(-t*28))))*np.exp(-t*9); w=rng.standard_normal(len(t))
sn=.5*np.sin(2*np.pi*190*t)*np.exp(-t*22)+.45*filt(w,1200,'high')*np.exp(-t*16); hh=.3*filt(w,7000,'high')*np.exp(-t*60)
for b in range(bars):
    for s in (0,.75,2.5): add(dr,b*4+s,kick*.9)
    for s in (1,3): add(dr,b*4+s,sn)
    for k in range(8): add(dr,b*4+k/2,hh*(1 if k%2 else .6))
mel=np.zeros(N); notes=[349.2,415.3,523.3,622.3,523.3,415.3,466.2,392]
for k in range(bars*8):
    n=int(1.2*beat*SR); q=np.arange(n)/SR; x=filt(saw(notes[(k*3+k//8)%8],n),3500,'low'); add(mel,k/2,x*np.exp(-q*5)*env(n,.003,.02)*.35)
for name,src,ps in [('Basso',bass,['bass-warm','bass-broken']),('Batteria',dr,['drums-warm','drums-broken']),('Melodia',mel,['melody-warm','melody-broken'])]:
    src=src/abs(src).max()*.6; st=np.stack([src,src],1).astype('f4'); st.tofile('/tmp/in.f32'); parts=[st]
    for p in ps:
        subprocess.run([exe,p,str(BPM),'/tmp/in.f32','/tmp/out.f32'],check=True); y=np.fromfile('/tmp/out.f32','f4').reshape(-1,2)
        print('  rms dB clean %.1f wet %.1f  peak %.2f'%(20*np.log10(st.std()),20*np.log10(y.std()),abs(y).max())); parts.append(y)
    wavfile.write(f'{out}/{name}_v2.wav',SR,(np.concatenate(parts)*32000).astype('i2'))
