"""Render the Starfighter game loops. Requires a C++17 compiler, NumPy, SoundFile and FFmpeg."""
import ctypes as ct
from functools import lru_cache
from pathlib import Path
import re
import subprocess
import tempfile

import numpy as np
import soundfile as sf

from kit import kit
from themes import sky, iron, burn, black

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / 'assets/audio/starfighter'
RATE = 44100
FACTIONS = ('relay', 'foundry', 'outcasts')
# Order is shared with the oscillator bank in flight.cpp.
PATCHES = ('cloud','bass','brass','guitar','pulse','strings','reese','stab','lead','drive')
ATTACK = (.245,.002,.038,.002,.004,.086,.006,.011,.022,.009)
RELEASE = (.68,.046,.15,.057,.076,.54,.075,.142,.138,.25)
SPACE = (.50,.0,.36,.12,.20,.44,.02,.24,.36,.10)
# Match the menu and flight beds over a run. The orchestration still gains
# about a decibel per wave even at the loud end of the crescendo.
LUFS = (-19.4, -17.8, -16.5, -15.5, -14.4)


def build_synth(folder):
    lib = Path(folder) / 'flight.so'
    subprocess.run(['c++', '-std=c++17', '-shared', '-fPIC', '-O3', '-ffast-math',
                    HERE/'flight.cpp', '-o', lib], check=True)
    synth = ct.CDLL(str(lib)).synth
    synth.argtypes = [ct.c_void_p,ct.c_int,ct.c_int]+[ct.c_float]*7+[ct.c_int]
    synth.restype = None
    return synth


def frequency(midi):
    return 440 * 2 ** ((midi - 69) / 12)


def noise(n, low, high, rng):
    hz = np.fft.rfftfreq(n, 1/RATE)
    band = 1/(1+(low/np.maximum(1,hz))**6)/(1+(hz/high)**6)
    signal = np.fft.irfft(np.fft.rfft(rng.normal(size=n))*band, n=n)
    return signal/signal.std()


def room(x, rng):
    # Diffuse stereo returns with a short pre-delay and early reflections.
    t = np.arange(round(1.92*RATE))/RATE
    size = 1 << (len(x)+len(t)-1).bit_length()
    for ch in range(2):
        ir = noise(len(t), 260, 4800, rng)*np.exp(-6.4*t/1.92)*(1-np.exp(-26*t))
        ir[t < .027] = 0
        ir *= .83 / np.linalg.norm(ir)
        for delay, gain in zip([.034,.053,.078,.12,.166], [.45,.36,.32,.26,.115]):
            ir[int((delay+rng.uniform(-.005,.005))*RATE)] += gain
        mix = x[:,ch]*.67 + x[:,1-ch]*.33
        yield np.fft.irfft(np.fft.rfft(mix,size)*np.fft.rfft(ir,size))[:len(x)]


class Score:
    """The original preview phrases, laid out as events so tails can wrap in the game."""
    def __init__(self, ix, bpm, root, synth, drums):
        self.ix, self.root, self.tick = ix, root, 15/bpm
        self.synth, self.drums = synth, drums
        self.events = []
        self.rng = np.random.default_rng(255 + ix)
        self.warning = False

    def frame(self, tick):
        return round(tick * self.tick * RATE)

    @lru_cache(maxsize=512)
    def voice(self, name, dur, midi, bright, slide, bend, var):
        key = PATCHES.index(name)
        seconds = dur*self.tick
        n = round((seconds+RELEASE[key])*RATE)
        y = np.empty((n,2), np.float32)
        self.synth(y.ctypes.data, n, key, frequency(midi), seconds, bright, slide, bend,
                   min(ATTACK[key], seconds*.67), RELEASE[key], 719198*var+1543*key+int(100*midi))
        body = y[:int(seconds*RATE)]
        return y / max(np.mean(body**2)**.5, np.max(abs(y))/5)

    def n(self, name, t, dur, midi, vol, pan=0, bright=1, slide=0, bend=0, delay=0, wet=None):
        var = 0 if name in ('bass','reese','drive') else int(self.rng.integers(0,3))
        signal = self.voice(name, dur, midi, bright, slide, bend, var)
        wet = SPACE[PATCHES.index(name)] if wet is None else wet
        self.events.append((t,name,signal,vol,pan,wet,delay))

    def d(self, kind, t, vol, pan=0):
        wet = {'snare':.24, 'metal':.27, 'ghost':.18, 'midtom':.17, 'lowtom':.17,
               'crash':.18, 'boom':.14}.get(kind, .045)
        self.events.append((t,kind,self.drums[kind],vol,pan,wet,0))

    def pad(self, t, dur, notes, level, color=1, name='cloud'):
        for j, note in enumerate(notes):
            self.n(name, t+j*.026, dur-j*.026, note, level*(.97-.035*j),
                   [-.26,.28,-.08,.22][j%4], color)

    def phrase(self, bar, notes, base, vol, kind='lead', color=1, echo=.30, pan=0):
        # In a duel a second ship answers every two bars. Relay retains
        # the original detuned lead, Foundry plays in low brass octaves,
        # and Outcasts double the bends with a clipped overdriven fifth.
        answering = bar >= 16 and bar % 4 >= 2
        faction = self.rival if answering else self.pilot
        pan += .14 if answering else -.06
        for pos, length, pitch, *expression in notes:
            slide = expression[0] if expression else (-.27 if length > 3 else 0)
            bend = expression[1] if len(expression)>1 else 0
            t = bar*16 + pos
            level = vol * (1 if length>=3 else .88)
            note = base + pitch
            if faction == 'foundry':
                self.n('brass',t,length,note,level*.83,pan,color*.82,slide,bend,echo*.7)
                self.n('stab',t,min(3.2,length),note-12,level*.69,-.2,.91,slide)
            elif faction == 'outcasts':
                self.n('lead',t,length,note,level*.78,pan,color,slide*1.7,bend,echo*1.18)
                self.n('guitar',t,min(4.2,length),note-12,level*.66,.22,.95,slide)
            else:
                self.n(kind,t,length,note,level,pan,color,slide,bend,echo)

    def jet(self, t, duration, level, reverse=False):
        n = self.frame(duration)
        u = np.arange(n)/n
        fly = np.tanh((u-.53)*9) * (-1 if reverse else 1)
        ph = 2*np.pi*np.cumsum(146-34*fly+16*np.sin(np.pi*u))/RATE
        roar = noise(n,86,490,self.rng)+.24*noise(n,610,3700,self.rng)
        howl = np.sin(ph)+.50*np.sin(2.002*ph)+.22*np.sin(5.001*ph)+.21*np.sin(5.12*ph)
        x = (roar+.48*howl)*np.sin(np.pi*u)**2*np.exp(-np.abs(u-.53)*3)
        y = np.stack([x*np.sqrt(1-.90*fly),x*np.sqrt(1+.90*fly)],axis=1)
        self.events.append((t,'jet',y,level,0,.36,0))

    def rise(self, t, duration, level):
        n = self.frame(duration)
        u = np.arange(n)/n
        ph = 2*np.pi*np.cumsum(frequency(self.root+12)*2**(2*u**1.48))/RATE
        wind = []
        for side in (-1,1):
            air = noise(n,210,1200,self.rng)+u**2*.81*noise(n,2500,11300,self.rng)
            tone = np.sin(ph*(1+.0018*side))+.42*np.sin(ph*2.005)
            wind.append((air+.55*tone)*u**1.8*np.minimum(1,(1-u)*29))
        self.events.append((t,'rise',np.stack(wind,axis=1),level,0,.25,0))

    def arrange(self, theme, pilot, rival, warning=False):
        self.events = []
        self.rng = np.random.default_rng(255+self.ix)
        self.pilot, self.rival, self.warning = pilot, rival, warning
        theme(self)

    def render(self, begin, end, repeat=False, loop=True):
        # Render into extra space, then wrap echo, reverb and release tails
        # over the first beat. The last patrol stays in motion until the warning.
        length = self.frame((end-begin)*(2 if repeat else 1))
        n = length + RATE*4
        mix, space, echo = [np.zeros((n,2),np.float32) for _ in range(3)]
        duck = np.zeros(n,np.float32)
        events = [event for event in self.events if begin <= event[0] < end]
        for alt in range(2 if repeat else 1):
            for t,name,y,vol,pan,wet,delay in events:
                start = self.frame(t-begin+alt*(end-begin))
                if name == 'kick':
                    clock = np.arange(round(.25*RATE))/RATE
                    tail = np.minimum(1,clock/.002)*np.exp(-np.maximum(0,clock-.025)/.071)
                    old = duck[start:start+len(tail)]
                    old[:] = np.maximum(old,tail*min(1,vol*2.1))
        for alt in range(2 if repeat else 1):
            for t,name,y,vol,pan,wet,delay in events:
                if alt:
                    if name in ('jet','crash'): continue
                    if name in ('lead','brass'):
                        # Leave room for the instrumental answer on the second pass.
                        vol *= .46 if (t-begin)<32 else .95
                        delay *= 1.4
                    if name in ('pulse','strings','stab'):
                        pan, vol = -pan, vol*1.14
                a = self.frame(t-begin+alt*(end-begin))
                b = a+len(y)
                scale = np.sqrt(np.array([1-pan,1+pan],np.float32))*vol
                x = (y[:,None] if y.ndim==1 else y)*scale
                if name in self.drums: amount = 0
                elif name in ('bass','drive','reese'): amount = .56
                elif name in ('pulse','guitar','stab'): amount = .32
                elif name in ('cloud','strings'): amount = .18
                else: amount = .10
                mix[a:b] += (1-amount*duck[a:b,None])*x
                space[a:b] += wet*x
                echo[a:b] += delay*x
        for p,vol in enumerate([.82,.46,.27,.14]):
            offset = self.frame(3*(p+1))
            tap = echo[:-offset,::-1] if not p%2 else echo[:-offset]
            mix[offset:] += tap*vol*(1-.20*duck[offset:,None])
            space[offset:] += tap*vol*.58
        for ch,tail in enumerate(room(space,self.rng)):
            mix[:,ch] += tail*(1-.20*duck)
        if not loop:
            return mix[:length]
        for offset in range(length,n,length):
            tail = mix[offset:offset+length]
            mix[:len(tail)] += tail
        return mix[:length]


def master(signal, target, path):
    # Keep sub-bass centred. Trim low-mid buildup around 340 Hz and the
    # 2–3 kHz region occupied by comms and the attack of the weapons.
    hz = np.fft.rfftfreq(len(signal),1/RATE)
    eq = np.interp(np.log2(hz+1),
                   np.log2([1,25,33,50,80,120,200,340,500,850,1700,2600,6800,11000,16500,20000,22051]),
                   [-48,-13,-4,-1.65,-.85,-.9,-2.5,-3.45,-2.45,-.10,.70,.25,.15,.42,0,-4,-40])
    gain = 10**(eq/20)
    mono = np.fft.irfft(np.fft.rfft(signal.mean(axis=1))*gain,n=len(signal))
    width = .922/(1+(106/np.maximum(1,hz))**5)
    sides = np.fft.irfft(np.fft.rfft(.5*(signal[:,0]-signal[:,1]))*gain*width,n=len(signal))
    x = np.column_stack([mono+sides,mono-sides]).astype('<f4')
    meter = subprocess.run(['ffmpeg','-hide_banner','-nostdin','-f','f32le','-ar',str(RATE),'-ac','2',
                            '-i','-','-af','ebur128=framelog=verbose','-f','null','-'],
                           input=x.tobytes(),stderr=subprocess.PIPE,check=True)
    measured = float(re.findall(rb'I:\s*(-?[0-9.]+) LUFS',meter.stderr)[-1])
    x *= 10**((target-measured)/20)
    x = np.where(abs(x)<.55,x,np.sign(x)*(.55+.13*np.tanh((abs(x)-.55)/.13)))
    # Suppress codec edge ticks without shortening the loop or offsetting the beat.
    x[:96] *= np.linspace(0,1,96)[:,None]
    x[-96:] *= np.linspace(1,0,96)[:,None]
    sf.write(path,x,RATE,format='OGG',subtype='VORBIS',compression_level=.53)


def render_theme(ix, theme, synth, drums):
    # 134.4 BPM lands the second suite's 25-second boundary on beat 56.
    score = Score(ix, [120,134.4,168,150][ix], [38,28,30,37][ix], synth, drums)
    folder = OUT / str(1+5*ix)
    folder.mkdir(parents=True,exist_ok=True)
    for pilot in FACTIONS:
        for rival in FACTIONS:
            score.arrange(theme,pilot,rival)
            if rival == FACTIONS[0]:
                for stage in range(4):
                    clip = score.render(stage*64,(stage+1)*64,repeat=True)
                    master(clip,LUFS[stage],folder/f'{pilot}-{stage+1}.ogg')
            master(score.render(256,384),LUFS[4],folder/f'{pilot}-vs-{rival}.ogg')
    # Keep the original last-bar lift separate. It only plays when the
    # portal opens, even in an unusually long approach or the short challenge.
    score.arrange(theme,'relay','relay',warning=True)
    warning = score.render(192,256,loop=False)
    duration = 4.5 if ix==3 else 3
    warning = warning[-int(duration*RATE):]
    warning[:882] *= np.linspace(0,1,882)[:,None]
    master(np.pad(warning,((0,RATE//2),(0,0))),-15.1,folder/'warning.ogg')
    score.events = [e for e in score.events if e[0]>=384]
    score.pad(384,31.5,[score.root+12,score.root+19,score.root+27],.034,.54)
    score.pad(416,31.5,[score.root+12,score.root+19,score.root+26],.025,.45)
    master(score.render(384,448),-22.5,folder/'clear.ogg')
    score.voice.cache_clear()
    print('Rendered',folder,flush=True)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as folder:
        synth = build_synth(folder)
        drums = kit()
        for ix, theme in enumerate([sky,iron,burn,black]):
            render_theme(ix,theme,synth,drums)
