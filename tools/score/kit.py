import numpy as np
sr = 44100
pi, sin, exp = np.pi, np.sin, np.exp

def clock(sec):
    return np.arange(round(sr*sec))/sr

def transient(t, f, sweep, tau, strike=0):
    """Integrated downward pitch envelope and a separate beater transient."""
    return 2*pi*(f*t+sweep*tau*(1-exp(-t/tau))+.0023*strike*(1-exp(-t/.0023)))

def band(t, lo, hi, rng, slope=3):
    f = np.fft.rfftfreq(len(t),1/sr)
    h = 1/(1+(f/hi)**slope)/(1+(lo/np.maximum(1,f))**slope)
    x = np.fft.irfft(np.fft.rfft(rng.normal(size=len(t)))*h,n=len(t))
    return x/x.std()

def stereo(dry, sides):
    return np.column_stack((dry+sides, dry-sides))

def finish(x, start=.00027, release=.016):
    edge = np.minimum(1,np.arange(len(x))/(start*sr))
    tail = np.minimum(1,np.arange(len(x))[::-1]/(release*sr))
    amp = (.5-.5*np.cos(pi*edge))*(.5-.5*np.cos(pi*tail))
    if x.ndim == 2: amp = amp[:,None]
    x = x*amp
    return (x/np.max(abs(x))).astype(np.float32)

def kick(rng):
    t = clock(.414)
    p = transient(t,50.5,110,.025,235)
    # The first few cycles are saturated. The bottom stays clean and centred.
    a = .93*exp(-6.8*t) + .32*exp(-33*t)
    sub = 1.35*sin(p) + .15*sin(2*p+.8)*exp(-14*t)
    drive = np.tanh(sub*(1.55+1.4*exp(-24*t)))
    body = a*(.64*drive+.36*sub)
    impact = .42*sin(transient(t,132,206,.012,180))*exp(-49*t)
    snap = .35*band(t,2300,6900,rng)*exp(-300*t) + .16*band(t,450,1500,rng)*exp(-85*t)
    return finish(np.tanh(1.19*(body+impact+snap)),.00023)

def snare(rng,ghost=False):
    t = clock(.24 if ghost else .485)
    if ghost:
        t = 1.35*t
    p = transient(t,174,54,.038,137)
    head = (.91*sin(p)+.45*sin(1.64*p+.7)*exp(-14*t)+.22*sin(2.34*p-.9)*exp(-26*t))*exp(-14*t)
    wood = .42*band(t,720,2400,rng)*exp(-83*t)+.35*sin(transient(t,270,64,.019,520))*exp(-61*t)
    rattle = .35*band(t,2100,8700,rng)+.17*band(t,5200,11200,rng)+.16*band(t,700,3500,rng)
    # Double strike on the wires. A soft gated, diffuse return sits behind the head.
    env = (1-exp(-600*t))*((.87*exp(-20*t)+.30*exp(-8*t))+
              .44*exp(-abs(t-.0095)*340)+.36*exp(-abs(t-.023)*216))
    dry = np.tanh(1.38*((.66 if ghost else 1.)*head+wood+env*rattle))
    ret = (1-exp(-62*t))*exp(-6.7*t)/(1+exp(70*(t-.235)))
    tail = (.17*band(t,480,3900,rng)+.11*band(t,1400,7700,rng))*ret
    smear = .21*band(t,770,7100,rng)*ret
    mid = dry+tail
    return finish(stereo(mid,smear),.00042)

def cymbal(kind,rng):
    duration,floor,decay,spread = {
        'closed':(.124,5650,52,.18),'open':(.442,4950,12,.37),
        'ride':(.795,3400,6.6,.45),'crash':(2.88,2800,2.14,.65)}[kind]
    t = clock(duration)
    def alloy():
        # Six groups of narrow, diffuse partials plus a broad underlying hiss.
        s = .68*band(t,floor,12700,rng,6) + .29*band(t,floor*.70,7900,rng,5)
        for x in (1,1.16,1.39,1.53,1.79,2.06):
            f = floor*x*rng.uniform(.988,1.012)
            s += .24*band(t,.958*f,1.042*f,rng,26)
        return s
    body = alloy()
    width = alloy()
    attack = (.39*band(t,3200,7400,rng)+.4*band(t,8100,15000,rng))*exp(-132*t)
    sizzle = (exp(-t*decay)*.81+.19*exp(-t*decay*.55))
    if kind=='crash':
        sizzle *= (.38+.70*(1-exp(-50*t)))*(.97+.03*sin(20*t))
        body += .58*band(t,1250,4300,rng)*exp(-3*t)
        attack += .36*band(t,900,2200,rng)*exp(-54*t)
    elif kind=='ride':
        attack += .53*band(t,1360,2800,rng)*exp(-46*t)
        body += .29*band(t,2460,2660,rng,28)*exp(-4*t)
    x = stereo(attack+sizzle*body,spread*width*sizzle)
    return finish(np.tanh(.53*x),.001 if kind=='crash' else .00046,.025 if kind=='closed' else .072)

def tom(rng,low):
    t=clock(.69 if low else .525)
    f=83 if low else 119
    p=transient(t,f,36,.036,87)
    tone=sin(p)+.47*sin(1.56*p+.3)*exp(-7*t)+.22*sin(2.21*p+.8)*exp(-13*t)
    skin=.16*band(t,550,2700,rng)*exp(-80*t)+.27*band(t,140,640,rng)*exp(-26*t)
    return finish(np.tanh(1.25*(tone*exp(-t*(7 if low else 9.1))+skin)),.00051)

def metal(rng):
    t=clock(.36)
    # Rim clang with inharmonic, short-lived plate modes rather than a pitched bell.
    strike=.43*band(t,1850,9200,rng)*exp(-87*t)+.52*band(t,510,2150,rng)*exp(-32*t)
    for f in (388,546,752,1019,1437,1770,2051,3631,4460):
        strike+=.29*sin(2*pi*(f*t+.18*(1-exp(-173*t)))+rng.uniform(-pi,pi))*exp(-t*(15+f*.007))
    return finish(np.tanh(1.45*strike),.00034)

def boom(rng):
    t=clock(2.9)
    p=transient(t,39.2,48,.155,143)
    body=.90*sin(p)*exp(-2.6*t)+.34*sin(p*1.995)*exp(-3.3*t)
    punch=.81*sin(transient(t,77,106,.050,130))*exp(-11*t)
    rumble=.40*band(t,50,168,rng)*exp(-2.9*t)
    def grit():
        return (.42*band(t,185,950,rng)*exp(-3.4*t)+.27*band(t,730,4480,rng)*exp(-5.1*t)+
                .22*band(t,4100,9900,rng)*exp(-16*t))
    mid=np.tanh(1.05*(body+punch+.70*grit()+rumble))
    sides=grit()*(1-exp(-24*t))*.71
    return finish(stereo(mid,sides),.0016,.12)

def kit():
    rng=np.random.default_rng(122121)
    return dict(kick=kick(rng),snare=snare(rng),ghost=snare(rng,True),
                **{kind:cymbal(kind,rng) for kind in ('closed','open','ride','crash')},
                lowtom=tom(rng,True),midtom=tom(rng,False),metal=metal(rng),boom=boom(rng))
