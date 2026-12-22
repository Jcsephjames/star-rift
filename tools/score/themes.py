"""Starfighter. Times and gates are in sixteenths, pitches are MIDI notes."""

def drums(s,i):
    t=16*i; arc=s.ix; k=min(i//4,4); boss=k==4
    kick=[.37,.46,.50,.54,.58][k]; snap=[.28,.38,.43,.47,.52][k]
    def hit(n,j,g,pan=0):
        if i==15 and j>=14 and s.warning: return
        if i in (3,7,11,19) and j>=15 and n=='kick': return
        s.d(n,t+j,g,pan)
    if arc==0:
        if k==0:
            if i>0: hit('kick',0,.33)
            if i==3: hit('ghost',10,.16);hit('metal',13,.13,-.32)
            return
        kicks=([0,8] if k==1 else [[0,6,10],[0,3,8,10],[0,6,8,14],[0,3,8,11]][i%4] if k==2
               else [0,4,8,12]+([14] if i%2 else []))
        snares=[8] if k==1 else [4,12]
    elif arc==1:
        kicks=([0,6] if k==0 else [[0,6,10],[0,3,6,10],[0,6,11],[0,3,6,10,14]][i%4])
        if k>=3:kicks=kicks+[8]
        snares=[8] if k<3 or i in [18,22] else [4,12]
        for j in ([3,11] if k==0 else [3,7,11,14]):
            hit('metal',j,.095 if j==7 else .139, .42 if j>8 else -.36)
    elif arc==2:
        kicks=([0,10] if k<2 else [[0,10],[0,7,10],[0,10,13],[0,3,10]][i%4])
        snares=[8] if k<2 else [4,12]
        if k>=2:
            for j in ([7,9,15] if i%2==0 else [2,6,9,14]):
                hit('ghost',j+.065,.118 if j!=7 else .158,.22 if j%2 else -.2)
        if k>=3:
            for j in [1,5,11,13]:hit('closed',j+.075,.077,-.21)
    else:
        kicks=([0,3,10] if k<2 else [0,6,8,10] if k==2 else [0,4,8,12])
        if boss and i%2:kicks=kicks+[3,10]
        snares=[8] if k<2 else [4,12]
        if k>0 and i%2==0:hit('lowtom',14,.24,-.25)
        if k>=2:hit('metal',6,.125,.38);hit('metal',11,.12,-.35)
    for j in sorted(kicks):
        if i==15 and j>=10 and s.warning:continue
        hit('kick',j,kick*(1 if j%4==0 else .85))
    for j in snares:
        if i==15 and j==12 and s.warning:continue
        hit('snare',j+.018,snap)
        if boss:hit('metal',j+.096,.143,-.08)
    if (k>0 or arc==2):
        for j in range(0,16,2):
            if k==1 and (j%4==0): continue
            if j%4==2 and ((k>=3 and (j==6 or j==14)) or (k>=2 and arc in (0,3))):
                hit('open',j+.013,.105+.012*k,.16)
            else:
                hit('closed',j+(.04 if j%4 else 0),(.14 if j%4==2 else .082)*s.rng.uniform(.85,1.15),-.26)
        if arc!=2 and k>=2 and i%2:
            hit('ghost',3.12,.09,.18);hit('ghost',10.96,.11,-.27)
    if k==4 and (i>=20 or arc==2):
        for j in [0,4,8,12]: hit('ride',j,.073 if j!=0 else .086,.30)
    if i in (4,8,12,16,20):
        hit('crash',0,[.065,.094,.116,.18,.145][(i-4)//4],.08)
    if i==16:
        hit('boom',0,.435);hit('lowtom',0,.23,.16)
    if i in (3,7,11,19,23):
        fill=[(12.02,'ghost',.19),(13,'midtom',.216),(14,'lowtom',.245),(15.45,'ghost',.14)]
        if i==3:fill=fill[1:3]
        if i==19:fill=[(13,'ghost',.17),(13.5,'ghost',.11),(14,'snare',.25),(15,'snare',.31)]
        if i==23:fill=[(12,'midtom',.26),(12.75,'midtom',.19),(13.5,'lowtom',.27),(14,'lowtom',.25)]
        for j,n,g in fill: hit(n,j,g,(j-13.5)*.32)
    if i==15 and s.warning:
        for j in (6,8,9,10,11,11.5,12,12.5,13,13.5):
            hit('ghost' if j%1 else 'snare',j,.12+.019*(j-6),.24 if j%1 else -.18)
        hit('lowtom',12,.28)
        s.rise(t-8,21.9,.093)
    if i in (7,11):s.rise(t+7,9,.038)

# A long lead tone is allowed to bend into the next chord. Avoid constant doubling.
def sky(s):
    # Slipstream: half-time launch against the D pedal, then the flight line opens up.
    root=38;key=62
    harmony=[(0,[50,57,64,65]),(0,[50,55,60,64]),(-4,[46,53,57,62]),(-5,[45,52,55,62]),
             (0,[50,57,62,65]),(-4,[46,53,60,65]),(-2,[48,55,62,64]),(-7,[43,50,57,58]),
             (0,[50,57,64,65]),(3,[53,60,65,69]),(-4,[46,53,57,62]),(-2,[48,55,62,64]),
             (0,[50,57,64,65]),(1,[51,58,62,67]),(-4,[46,53,57,65]),(-5,[45,52,58,61])]
    s.jet(0,17,.063)
    s.jet(154,18,.045,True)
    hook=[(0,8.25,7,-1.4),(10,1.7,5),(12,2.7,3),(15,6,2,-.8),(23,2.3,-2),(26,5.5,0,-2)]
    answer=[(0,5,3,.42),(6,5.3,7,-1.4),(12,2,10),(15,8.2,12,-1.9),(26,5,7,1.2,-.3)]
    for i in range(24):
        k=min(i//4,4); boss=k==4; t=i*16
        r,voicing=harmony[i if not boss else [0,2,6,3,8,9,10,11][i-16]]
        drums(s,i)
        b=root+r
        s.pad(t,15.85 if i!=15 or not s.warning else 11.6,voicing,.031+.003*k,.60+.12*k)
        if k>=2 and i!=15:
            s.pad(t+.07,15.4,[voicing[1]+12,voicing[2]+12],.017 if not boss else .025,.79,'strings')
        if k==0:
            s.n('bass',t,11.5,b,.094,bright=.43)
            if i>=1:s.n('bass',t+12,2.75,b,.061,bright=.50)
        else:
            rhythm=[[0,6,10],[0,6,8,12,14],[0,2,4,6,8,10,12,14],[0,2,3,6,8,10,11,14]][k-1]
            for j in rhythm:
                if i==15 and j>=12 and s.warning:continue
                up=j in [10,14] and k>=2
                s.n('bass',t+j,(3.15 if k==1 else 1.47 if j not in (2,10) or not boss else .76),b+12*up,
                    (.117+.008*k)*(.72 if up else 1),bright=.45+.16*k)
        if k>=1:
            pattern=[0,1,0,2,1,0,3,2] if i%2==0 else [0,1,3,2,0,2,1,3]
            for j in range(0,16,1 if k>=3 else 2):
                if i==15 and j>=12 and s.warning:continue
                if k==1 and j in [0,6,8,14]:continue
                deg=pattern[j%8 if k>=3 else j//2]
                note=voicing[deg]-(12 if deg>=2 else 0)
                s.n('pulse',t+j,.85 if k>=3 else 1.42,note,.043*(1.25 if j%4==0 else .85),.34 if j%3 else -.38,.52+.10*k,delay=.17)
        if boss:
            for j in (0,6,10):
                s.n('guitar',t+j,2.95 if j==0 else 1.46,b+12,.061,-.17,.69)
        if i==0:s.phrase(i,[(3,10.5,7,-2),(15,4.7,5),(21,2.35,3),(24,6,2)],key-12,.077,'brass',.58,.44)
        if i==2:s.phrase(i,[(0,8.7,0,-1),(11,3,3),(15,11,2,-1.3,-.16)],key,.061,'brass',.51,.37)
        if i in [4,8,16,20]:s.phrase(i,hook,key,.083 if k<2 else .094 if not boss else .111,'brass' if i==4 else 'lead',.70+.08*k)
        if i in [6,10,18,22]:s.phrase(i,answer,key,.078 if k==1 else .093 if not boss else .114,'lead',.66+.084*k)
        if i==12:s.phrase(i,[(0,9,12,-2),(10,3,7),(14,5,8,1),(22,8,5,-.4)],key,.10,'lead',.91)
        if i==14:s.phrase(i,[(0,6,3),(7,4,0),(12,3.75,3),(16,10,2,-.5,.5)],key,.09,'brass')
        if i==20:s.phrase(i,[(0,10,3),(15,9,-2),(26,5,-5)],key,.048,'brass',.8,.24,-.29)
    s.n('drive',384,3,root,.082,bright=.45);s.d('boom',384,.22)

def iron(s):
    # Rivet Line: a dry, displaced low E riff, answered by a two-note brass section.
    s.jet(45,21,.056,True)
    bases=[0,0,1,0, 0,0,3,1, 0,3,1,0, 0,1,3,-1, 0,0,1,3, 0,3,1,0]
    calls=[(0,5,7,-2),(6,2,12),(9,4,13,-1),(15,7.8,12,1.3),(25,4.6,7,0,-.6)]
    for i,r in enumerate(bases):
        t=i*16;k=min(i//4,4);boss=k==4
        drums(s,i)
        bass=28+r
        pad={0:[52,59,66,67],1:[53,60,64,69],3:[55,62,67,71],-1:[51,59,63,66]}[r]
        s.pad(t,14 if i!=15 or not s.warning else 10,pad[0:3],.022+.003*k,.56+.11*k)
        if i%4==0 or i==3:
            s.n('drive',t,5.4,bass,.103,bright=.50+.08*k,slide=-.4)
        if k==0:
            hits=[(0,4.9,0),(6,1.25,0),(11,1.5,0)] if i%2==0 else [(0,2.9,0),(3,1.4,0),(6,1.4,0),(14,1.25,1)]
        elif i%4==3:
            hits=[(0,2.7,0),(3,1.25,0),(6,1.4,0),(8,1.3,0),(10,1.3,3),(12,1.4,1),(14,1.35,0)]
        else:
            hits=[(0,2.45,0),(3,1.25,0),(6,1.27,0),(10,1.35,0),(11.5,1.14,0),(14,1.3,1 if r==0 else 0)]
            if k>=3:hits.extend([(2,.73,0),(7.5,1.45,0)])
        for j,d,n in hits:
            if i==15 and j>=10 and s.warning:continue
            if j!=0 or (i%4!=0 and i!=3):
                s.n('bass',t+j,d,bass+n,.122+.008*k,bright=.68+.12*k)
            s.n('guitar',t+j,d*.84,bass+12+n,.072+.011*k,.07,.55+.115*k)
            if j in (0,6) and k>0:s.n('stab',t+j,d*.95,bass+24+n,.056,-.21,.8)
        if i in (0,2):
            s.phrase(i,[(6,8,0,-1.7),(16,4,1),(22,7,0,.9,-1.3)],52,.059,'brass',.61,.29,.11)
        if i in (4,8,16,20):s.phrase(i,calls,52,.086 if not boss else .111,'brass' if i in (4,16) else 'lead',.89)
        if i in (6,10,18,22):
            response=[(0,6.8,15,-2),(8,3,14),(12,2.6,12),(16,10,7,.8,-.16),(27,3,8)]
            s.phrase(i,response,52,.09 if not boss else .108,'lead',.84+.06*k,.35)
        if i in (12,14):s.phrase(i,[(0,3.5,12),(6,5.9,7),(13,1.8,12),(16,9.3,13 if i==12 else 11,-1.2)],52,.092,'lead',.85)
        if k>=2:
            for j in ([2,5,8,11,14] if not boss else [1,2,4,5,7,8,9,12,13,15]):
                if i==15 and j>8 and s.warning:continue
                s.n('pulse',t+j,.74,pad[(j%3)]-12,.035,.46 if j%2 else -.4,.94,delay=.18)
        if boss:
            s.pad(t,11,[pad[1]+12,pad[2]+12],.022,.82,'strings')
            for j in [0,6,10]:s.n('stab',t+j,2.6,52+r,.064,pan=-.1,bright=1)
    s.d('boom',384,.286)
    s.n('guitar',384,4,40,.087,bright=.65,bend=-2.4)

def burn(s):
    # Afterburn: a high-speed break under long, slowly turning string chords.
    s.jet(-1,15,.068,True); s.jet(173,26,.056)
    changes=[0,-2,8,5, 0,3,8,-2, 0,8,3,-2, 5,8,-2,7, 0,-2,8,5, 0,8,3,-2]
    colors={0:[54,61,68,69], -2:[52,59,66,68],8:[50,57,61,66], 5:[47,54,61,62],3:[45,52,59,61],7:[49,56,61,65]}
    a=[(0,10,12,-2.2),(11,2.1,10),(14,6.4,7,.78),(23,3.6,5),(28,3.75,7)]
    b=[(0,9.5,3,-.6),(12,2.75,7),(16,7.6,5,1.6),(25,5.7,0,-1.25)]
    for i,r in enumerate(changes):
        t=16*i; k=min(i//4,4); boss=k==4
        drums(s,i)
        pad=colors[r]; bass=30+r
        s.pad(t,16 if i!=15 or not s.warning else 11.5,pad,.028+.003*k,.76)
        if i%2==0: s.pad(t+2,12,[pad[1]+12,pad[3]+12],.018+.002*k,.75,'strings')
        if k<2:
            s.n('reese',t,8.9 if k==0 else 6.1,bass,.103,bright=.37+.14*k,slide=-1.1)
            s.n('bass',t+10,4.7,bass,.112,bright=.49)
            if k==1:s.n('bass',t+7,2,bass+12,.084,bright=.54)
        else:
            for j,d,n in [(0,5.85,0),(7,2.1,12 if i%2 else 0),(10,2.4,0),(13,2.3,0 if i%2 else 7)]:
                if i==15 and j>=10 and s.warning: continue
                s.n('reese' if j==0 or j==10 else 'bass',t+j,d,bass+n,.142 if j!=7 else .112,bright=.67+.074*k,slide=-.7 if j==10 else 0)
        if i in (0,2):s.phrase(i,a if i==0 else b,54,.063,'brass',.72,.46)
        if i in (4,8,16):s.phrase(i,a,54,.097 if not boss else .119,'lead',.81+.055*k,.38)
        if i in (6,10,18):s.phrase(i,b,54,.091 if not boss else .115,'lead',.78+.05*k,.37)
        if i in (12,20):s.phrase(i,[(0,7.2,7,-1.6),(10,2,10),(13,10,12,-.6),(26,4.5,15,1.3)],54,.106,'lead',1.02,.31)
        if i in (14,22):s.phrase(i,[(0,10,14,1.3),(11,3.75,12),(16,8.5,11 if i==14 else 7),(26,4.1,7)],54,.101,'brass',1.05,.34)
        if k>0:
            pattern=[0,1,2,1,3,1,2,0]
            for j in range(0,16,1 if k>=3 else 2):
                if (k==1 and j%4==0) or (i==15 and j>=12 and s.warning):continue
                off=pattern[(j+(i%2)*2)%8]
                s.n('pulse',t+j,.83 if k>2 else 1.43,pad[off],.040+.003*k,pan=.43 if off%2 else -.40,bright=.71+.055*k,delay=.225)
        if boss:
            for j in (0,3,7,10,14):
                s.n('stab',t+j,1.68,bass+12,.069,.08,.85)
                s.n('stab',t+j,1.43,bass+19,.044,-.14,.84)
    s.d('boom',384,.26)
    s.pad(384,6.3,colors[0],.040,.64)

def black(s):
    # Black Sun: low brass, a short-short-long string ostinato and a full final reprise.
    s.jet(12,17,.046);s.jet(167,17,.067,True)
    changes=[0,0,1,0, 0,-4,-2,-5, 0,1,0,-5, -4,-2,1,-5, 0,1,0,-5, -4,-2,1,0]
    colors={0:[49,56,61,64],1:[50,57,61,66],-4:[45,52,56,61],-2:[47,54,61,63],-5:[44,51,56,60]}
    def brass(t,b,g):
        for shift,lv in [(12,1),(19,.78),(24,.62)]:
            s.n('brass',t,4.1,b+shift,g*lv,(shift-18)*.038,.75,slide=-.62,delay=.21)
    a=[(0,7,0,-1.1),(9,1.7,0),(12,2.5,7),(16,9.5,8,.84),(27,4.5,7)]
    b=[(0,7,3,-.7),(10,3,2),(14,8.4,-1,.86),(25,4.9,-5)]
    for i,r in enumerate(changes):
        k=min(i//4,4); t=i*16; boss=k==4
        drums(s,i)
        pad=colors[r];bass=37+r
        s.pad(t,15.6 if i!=15 or not s.warning else 11.4,pad,.030+.003*k,.59+.09*k)
        if k==0:
            s.n('drive',t,8.25,bass,.12,bright=.35,slide=-.64,bend=-.18)
            s.n('bass',t+10,3.85,bass,.115,bright=.54)
            if i in (0,2):brass(t,bass,.060)
        else:
            for j in ([0,3,6,10,14] if k==1 else [0,2,4,6,8,10,12,14]):
                if i==15 and j>=12 and s.warning: continue
                s.n('bass',t+j,1.61 if k>1 else 2.32,bass+(12 if j==14 else 0),.126+.006*k,bright=.63+.12*k)
        notes=[0,0,1,0,3,0,1,2] if i%2==0 else [0,0,1,0,2,1,0,1]
        for j in range(0,16,2 if k<=1 else 1):
            if i==15 and j>=12 and s.warning:continue
            if k==0 and j in [0,2,8,10]:continue
            off=notes[(j if k>1 else j//2)%8]
            lvl=(.043 if k<=1 else .055)*(1 if j%2==0 else .72)
            s.n('stab' if j%2==0 else 'pulse',t+j,1.28 if k<=1 else .75,pad[off],lvl,.31 if j%3 else -.28,.65+.103*k,delay=.15)
        if k>=1:
            for j in ([0,6] if k<=2 else [0,3,6,10,14]):
                if i==15 and j>=10 and s.warning:continue
                s.n('guitar',t+j,1.84 if j else 2.59,bass+12,.074+.009*k,-.115,.68+.065*k)
        if k>=2:
            s.pad(t,12 if i==15 else 15,[pad[1]+12,pad[2]+12],.020+.002*k,.85,'strings')
        if i==1:s.phrase(i,[(0,10,7,1.12),(16,6,8),(24,12,7,-1)],49,.077,'brass',.73,.36)
        if i in (4,8,16):s.phrase(i,a,61,.095+.006*k,'brass' if i==4 else 'lead',.85+.059*k,.29)
        if i in (6,10,18):s.phrase(i,b,61,.094+.006*k,'brass' if i!=10 else 'lead',.92,.29)
        if i in (12,20):
            s.phrase(i,[(0,8.65,7,-1.3),(10,4,10),(15,9.7,12,-2),(26,4.65,14)],61,.106+.004*k,'lead',.96,.30)
        if i==14:s.phrase(i,[(0,8,13,.6),(10,3.5,8),(15,10,7,-.46)],61,.11,'lead',.90,.38)
        if i==22:s.phrase(i,[(0,6.9,13),(8,3.2,8),(12,3.8,7),(16,12.75,12,-1.5,.21)],61,.129,'lead',.92,.24)
        if boss and i%2==0:brass(t,bass,.058)
    s.d('boom',384,.43);s.d('crash',384,.104)
    s.pad(384,8.45,colors[0],.049,.8);s.n('drive',384,6.1,37,.105,bright=.59,bend=-.33)
    s.n('guitar',384,5,49,.109,bright=.83);brass(384,37,.078)
