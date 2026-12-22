"""Render one complete performance per call. See Pip's character note for setup."""
from pathlib import Path
import sys
import numpy as np
from scipy.io.wavfile import write
from scipy.signal import butter, sosfilt
from kokoro_onnx import Kokoro

root = Path(__file__).resolve().parent
models = Path(sys.argv[1]).expanduser()
name = sys.argv[2] if len(sys.argv)>2 else 'Pip'
sr = 24000
if name == 'Pip':
    weights = {'af_heart': .72, 'af_bella': .28}
    language = 'en-us'
    calls = {
        'rift-open': ("Okay, the rift's open. Easy on the way in.", 1.08),
        'hull-critical': ("Hey, hull's critical! Get out of there!", 1.08),
    }
elif name == 'Voss':
    weights = {'bm_daniel': .48, 'bm_george': .23, 'bm_lewis': .16, 'am_onyx': .13}
    language = 'en-gb'
    calls = {
        'rift-open': ("The rift's open. Take her in slowly.", 1.045),
        'hull-critical': ("Hull critical. Get clear, pilot. Now.", 1.075),
    }
else:
    raise ValueError(name)

def speak():
    bank = models / 'voices-v1.0.bin'
    k = Kokoro(str(models/'kokoro-v1.0.onnx'), str(bank))
    voices = np.load(bank)
    style = sum(voices[key]*weight for key,weight in weights.items())
    for key,(line,speed) in calls.items():
        x,rate = k.create(line,voice=style,speed=speed,lang=language)
        assert rate == sr
        active = np.flatnonzero(abs(x)>.004)
        x = x[max(0,active[0]-720):active[-1]+1440]
        transmit(key,x)
        print(line,len(x)/sr,flush=True)



def band(x,low,high):
    return sosfilt(butter(3,[low,high],fs=sr,btype="bandpass",output="sos"),x)

def norm(x):
    return x/(np.std(x)+1e-9)

def save(file,x):
    file.parent.mkdir(exist_ok=True,parents=True)
    write(file,sr,np.int16(x*.86/np.max(abs(x))*32767))

def transmit(key,dry):
    pip = name == "Pip"
    rng = np.random.default_rng(1984 if pip else 419)
    stem = f"{name}-{key}.wav"
    save(root/"clean"/stem,dry)
    # Place the strongest interference in a natural pause near the middle.
    energy = np.mean(dry[:len(dry)//240*240].reshape(-1,240)**2,axis=1)
    quiet = np.convolve(energy,np.ones(7)/7,mode="same")
    lo,hi = int(len(quiet)*.32),int(len(quiet)*.72)
    mid = .12+.01*(lo+np.argmin(quiet[lo:hi]))
    x = np.r_[np.zeros(2880),dry,np.zeros(4080)]
    t = np.arange(len(x))/sr
    end = t[-1]-.17
    def pulse(p,w):
        return np.exp(-((t-p)/w)**2)
    speech = norm(band(x,220 if pip else 160,4450))
    y = norm(np.tanh(.36*speech)+.035*np.tanh(np.roll(speech,370)*.5))
    hiss = norm(band(rng.normal(size=len(x)),750,5600))
    burst = norm(band(rng.normal(size=len(x)),420,2450))
    gate = pulse(.04,.033)+pulse(end+.06,.045)
    fault = pulse(mid,.03)+.6*pulse(mid+.045,.01)
    y *= 1-.72*fault+.016*np.sin(37*t)
    y += hiss*((.032 if pip else .019)+.14*gate+.14*fault)
    y += burst*(.3*gate+.09*fault)
    for p in [.014,.088,mid-.021,end+.014,end+.102]:
        y += pulse(p,.0017)*(.65*burst+.64*np.sin(2*np.pi*670*t))
    for p,f in ([(.074,1360)] if pip else [(.036,1020),(.081,1490)]):
        y += .28*pulse(p,.013)*np.sin(2*np.pi*f*t)
    y = np.tanh(y*.36)*np.clip(t/.006,0,1)*np.clip((t[-1]-t)/.036,0,1)
    save(root/stem,y)
    print(stem,len(y)/sr,'seconds')

speak()
