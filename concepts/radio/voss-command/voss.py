"""Run with Python, numpy 2.5.5, scipy 1.18.1 and kokoro-onnx 0.6.1. Pass the Kokoro v1.0 model directory as argument."""
from pathlib import Path
import sys
import numpy as np
from scipy.io.wavfile import write
from scipy.signal import butter, sosfilt
from kokoro_onnx import Kokoro

out = Path(__file__).resolve().parent
models = Path(sys.argv[1]).resolve()
sr = 24000
calls = {
    "rift-open": ("The rift is open.", "Proceed with caution.", .235),
    "hull-critical": ("Hull critical.", "Withdraw immediately.", .135),
}
# Measured British diction, restrained chest resonance. No actor recordings.
weights = {"bm_daniel": .56, "bm_lewis": .19, "am_onyx": .25}

def speak():
    bank = models / 'voices-v1.0.bin'
    k = Kokoro(str(models/'kokoro-v1.0.onnx'), str(bank))
    voices = np.load(bank)
    style = sum(voices[key]*weight for key,weight in weights.items())
    for name,(first,second,gap) in calls.items():
        for i,line in enumerate((first,second)):
            x,rate = k.create(line,voice=style,speed=1.04,lang="en-gb")
            assert rate == sr
            active = np.flatnonzero(abs(x)>.004)
            x = x[max(0,active[0]-720):active[-1]+1440]
            np.save(out/f'{name}{i}.npy',x)
            print(line,len(x)/sr,flush=True)
if '--render-only' not in sys.argv:
    speak()

def samples(seconds):
    return round(sr*seconds)

def band(x,low,high):
    return sosfilt(butter(3,[low,high],fs=sr,btype="bandpass",output="sos"),x)

def norm(x):
    return x/(np.std(x)+1e-9)

def save(file,x):
    file.parent.mkdir(exist_ok=True,parents=True)
    write(file,sr,np.int16(x*.86/np.max(abs(x))*32767))

def transmit(name,gap):
    rng=np.random.default_rng(419)
    a,b=[np.load(out/f'{name}{i}.npy') for i in range(2)]
    dry=np.r_[a,np.zeros(samples(gap)),b]
    save(out/'clean'/f'{name}.wav',dry)
    x=np.r_[np.zeros(samples(.12)),dry,np.zeros(samples(.17))]
    t=np.arange(len(x))/sr
    mid=.12+len(a)/sr+gap/2
    end=t[-1]-.17
    def pulse(p,w):
        return np.exp(-((t-p)/w)**2)
    # Retain the low register. Let the receiver break up between clauses.
    speech=norm(band(x,168,3720))
    y=np.tanh(.47*speech)+.048*np.tanh(np.roll(speech,350)*.5)
    y=norm(band(y,178,3650))
    hiss=norm(band(rng.normal(size=len(x)),750,5600))
    burst=norm(band(rng.normal(size=len(x)),420,2450))
    gate=pulse(.04,.033)+pulse(end+.06,.045)
    fault=pulse(mid,.036)+.67*pulse(mid+.045,.01)
    flutter=pulse(.12+.69*len(a)/sr,.009)+pulse(mid+.58*len(b)/sr,.012)
    y*=1-.83*fault-.43*flutter+.024*np.sin(37*t)
    y+=hiss*(.021+.12*gate+.17*fault+.08*flutter)
    y+=burst*(.29*gate+.11*fault)
    for p in [.014,.088,mid-.021,end+.014,end+.102]:
        y+=pulse(p,.0017)*(.65*burst+.64*np.sin(2*np.pi*670*t))
    for p,f in [(.036,1020),(.081,1490)]:
        y+=.28*pulse(p,.013)*np.sin(2*np.pi*f*t)
    y=np.tanh(y*.41)*np.clip(t/.006,0,1)*np.clip((t[-1]-t)/.036,0,1)
    save(out/f'{name}.wav',y)
    print(name,len(y)/sr,'seconds')

for name,(_,_,gap) in calls.items():
    transmit(name,gap)
