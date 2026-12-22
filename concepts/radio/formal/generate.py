"""Render one complete performance per call. See Pip's character note for setup."""
from pathlib import Path
import sys
import numpy as np
from scipy.io.wavfile import write
from scipy.signal import butter, sosfilt
from kokoro_onnx import Kokoro

root = Path(__file__).resolve().parent
sr = 24000

def speak():
    models = Path(sys.argv[1]).expanduser()
    name = sys.argv[2] if len(sys.argv)>2 else 'Pip'
    if name == 'Pip':
        weights = {'af_heart': .72, 'af_bella': .28}
        language = 'en-us'
        calls = {
            'rift-open': ("The rift is open. Proceed with caution.", 1.08),
            'hull-critical': ("Hull critical. Withdraw immediately.", 1.08),
        }
    elif name == 'Voss':
        weights = {'bm_daniel': .62, 'bm_fable': .17, 'am_onyx': .21}
        language = 'en-gb'
        calls = {
            'rift-open': ("The rift is open. Proceed with caution.", 1.015),
            'hull-critical': ("Hull critical. Withdraw immediately.", 1.05),
        }
    else:
        raise ValueError(name)
    bank = models / 'voices-v1.0.bin'
    k = Kokoro(str(models/'kokoro-v1.0.onnx'), str(bank))
    voices = np.load(bank)
    style = sum(voices[key]*weight for key,weight in weights.items())
    for key,(line,speed) in calls.items():
        x,rate = k.create(line,voice=style,speed=speed,lang=language)
        assert rate == sr
        active = np.flatnonzero(abs(x)>.004)
        x = x[max(0,active[0]-720):active[-1]+1440]
        transmit(key,x,name,root,root/"clean")
        print(line,len(x)/sr,flush=True)



def band(x,low,high):
    return sosfilt(butter(3,[low,high],fs=sr,btype="bandpass",output="sos"),x)

def norm(x):
    return x/(np.std(x)+1e-9)

def save(file,x,peak=.86):
    file.parent.mkdir(exist_ok=True,parents=True)
    write(file,sr,np.int16(x*peak/np.max(abs(x))*32767))

def transmit(key,dry,name,output,clean):
    pip = name == "Pip"
    vex = name == "Vex"
    rng = np.random.default_rng(1984 if pip else 923 if vex else 419)
    stem = f"{name}-{key}.wav"
    if clean is not None:
        save(clean/stem,dry)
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
    speech = norm(band(x,220 if pip else 145,4450 if pip else 5200))
    if vex:
        # Vex's patched transmitter clips loud syllables and keys on with
        # a low, descending chirp that distinguishes him from fleet command.
        speech = norm(np.tanh(.56*speech) + .08*np.roll(speech, 182))
    y = norm(np.tanh((.36 if pip else .245)*speech)+.035*np.tanh(np.roll(speech,370)*.5))
    hiss = norm(band(rng.normal(size=len(x)),750,5600))
    burst = norm(band(rng.normal(size=len(x)),420,2450))
    gate = pulse(.04,.033)+pulse(end+.06,.045)
    fault = pulse(mid,.03)+.6*pulse(mid+.045,.01)
    y *= 1-(.72 if pip else .46)*fault+.016*np.sin(37*t)
    y += hiss*((.032 if pip else .019)+.14*gate+.14*fault)
    y += burst*(.3*gate+.09*fault)
    for p in [.014,.088,mid-.021,end+.014,end+.102]:
        y += pulse(p,.0017)*(.65*burst+.64*np.sin(2*np.pi*670*t))
    tones = [(.074,1360)] if pip else [(.036,1020),(.081,1490)]
    if vex:
        tones = [(.032,890),(.077,580)]
    for p,f in tones:
        y += .28*pulse(p,.013)*np.sin(2*np.pi*f*t)
    y = np.tanh(y*.36)*np.clip(t/.006,0,1)*np.clip((t[-1]-t)/.036,0,1)
    # Leave extra headroom for the inter-sample peaks of Vex's overdriven radio.
    save(output/stem,y,.71 if vex else .86)
    print(stem,len(y)/sr,'seconds')

if __name__ == "__main__":
    speak()
