from pathlib import Path
import sys
import numpy as np
from scipy.io.wavfile import write
from scipy.signal import butter, sosfilt
from kokoro_onnx import Kokoro

root = Path(__file__).resolve().parent
models = Path(sys.argv[1]).expanduser()
sr = 24000
# Voice blend, pace per call, and gentle register adjustment.
profiles = {
    'A': ({'bm_daniel':.76, 'am_onyx':.24}, (.94,.99), .965),
    'B': ({'bm_lewis':.63, 'bm_daniel':.22, 'am_onyx':.15}, (1.01,1.07), .945),
    'C': ({'bm_george':.45, 'bm_fable':.30, 'bm_daniel':.25}, (.98,1.035), .93),
}
lines = {'rift-open':'The rift is open. Proceed with caution.',
         'hull-critical':'Hull critical. Withdraw immediately.'}

def speak():
    from scipy.signal import resample_poly
    bank = models / 'voices-v1.0.bin'
    k = Kokoro(str(models/'kokoro-v1.0.onnx'), str(bank))
    voices = np.load(bank)
    for label,(weights,speeds,register) in profiles.items():
        style = sum(voices[key]*weight for key,weight in weights.items())
        for (key,line),speed in zip(lines.items(),speeds):
            x,rate = k.create(line,voice=style,speed=speed,lang='en-gb')
            assert rate == sr
            active = np.flatnonzero(abs(x)>.004)
            x = x[max(0,active[0]-720):active[-1]+1440]
            x = resample_poly(x,1000,round(1000*register))
            transmit(label+'-'+key,x)

def band(x,low,high):
    return sosfilt(butter(3,[low,high],fs=sr,btype="bandpass",output="sos"),x)

def norm(x):
    return x/(np.std(x)+1e-9)

def save(file,x):
    file.parent.mkdir(exist_ok=True,parents=True)
    write(file,sr,np.int16(x*.86/np.max(abs(x))*32767))

def transmit(key,dry):
    rng = np.random.default_rng(419)
    stem = f"Voss-{key}.wav"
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
    speech = norm(band(x,145,5200))
    y = norm(np.tanh(.245*speech)+.035*np.tanh(np.roll(speech,370)*.5))
    hiss = norm(band(rng.normal(size=len(x)),750,5600))
    burst = norm(band(rng.normal(size=len(x)),420,2450))
    gate = pulse(.04,.033)+pulse(end+.06,.045)
    fault = pulse(mid,.03)+.6*pulse(mid+.045,.01)
    y *= 1-.46*fault+.016*np.sin(37*t)
    y += hiss*(.019+.14*gate+.14*fault)
    y += burst*(.3*gate+.09*fault)
    for p in [.014,.088,mid-.021,end+.014,end+.102]:
        y += pulse(p,.0017)*(.65*burst+.64*np.sin(2*np.pi*670*t))
    for p,f in [(.036,1020),(.081,1490)]:
        y += .28*pulse(p,.013)*np.sin(2*np.pi*f*t)
    y = np.tanh(y*.36)*np.clip(t/.006,0,1)*np.clip((t[-1]-t)/.036,0,1)
    save(root/stem,y)
    print(stem,len(y)/sr,'seconds')

speak()
