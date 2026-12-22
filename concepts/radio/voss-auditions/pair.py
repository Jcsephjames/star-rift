from pathlib import Path
from scipy.io.wavfile import read,write
import numpy as np
root=Path(__file__).resolve().parent
for take in 'ABC':
    clips=[]
    for cue in ('rift-open','hull-critical'):
        sr,x=read(root/f'Voss-{take}-{cue}.wav')
        assert sr==24000 and x.ndim==1 and len(x)<=sr*3.5
        rms=np.std(x.astype(float))
        print(take,cue,round(len(x)/sr,3),round(20*np.log10(rms/32768),1))
        clips.append(x)
    write(root/f'Voss-{take}.wav',sr,np.concatenate([clips[0],np.zeros(14400,dtype=np.int16),clips[1]]))
