"""Outcast flight-deck meshes. Rebuild with python3 tools/build_flight_deck_models.py --outcasts."""
import math

# One self-contained texture per GLB. Dark gaskets separate the mismatched enamel plates.
PALETTE = {
    "coral": (244, 75, 89), "cream": (250, 222, 182), "rust": (162, 47, 54),
    "iron": (63, 70, 87), "bronze": (185, 102, 62), "brass": (234, 169, 97),
    "dark": (27, 30, 41), "glass": (32, 226, 241), "ember": (255, 153, 38),
    "mint": (213, 255, 251), "grille": (72, 77, 88), "hazard": (245, 176, 55)
}
SIDES = (-1, 1)


def beam(h, a, b, width, height, paint, end_width=None):
    """An arm or panel with chamfered corners. Width and height are half sizes."""
    dx, dz = b[0]-a[0], b[2]-a[2]
    length = math.hypot(dx, dz)
    corners = [(-1,.60),(-.76,1),(.76,1),(1,.60),(1,-.60),(.76,-1),(-.76,-1),(-1,-.60)]
    def ring(p, r):
        x,y,z = p
        return [(x+r*u*dz/length, y+height*v, z-r*u*dx/length) for u,v in corners]
    h.skin([ring(a,width),ring(b,end_width or width)], [paint])


def axle(h, x, y, z, radius, height, paint, lateral=False):
    """Short vertical pivots, or a horizontal spool if lateral is set."""
    rings=[]
    for d in (-height*.5,height*.5):
        ring=[]
        for i in range(12):
            t=(i+.5)*math.tau/12
            u,v=radius*math.cos(t),radius*math.sin(t)
            ring.append((x+d,y+u,z+v) if lateral else (x+u,y+d,z+v))
        rings.append(ring)
    h.skin(rings,[paint])


def bearing(h, x, y, z, r):
    axle(h,x,y,z,r,.58,"dark")
    axle(h,x,y+.30,z,r*.83,.14,"iron")
    axle(h,x,y+.38,z,r*.50,.10,"bronze")
    axle(h,x,y+.46,z,r*.26,.08,"cream")


def motor(h, x, y, z, r):
    # Layered bell, recessed orange core, exposed brass retaining band.
    sections=[(-3.5,.64),(-3.15,.96),(-2.76,1),(-2.53,1.04),(-2.35,.89),
              (-1.46,.88),(-1.28,1),(-.96,1),(-.67,.78),(-.17,.8),(0,.69)]
    h.pod(x,y,[(z+d*r,r*w,r*w) for d,w in sections],
          ["iron","dark","brass","bronze","grille","iron","cream","iron","dark","bronze"],12,"dark")
    h.pod(x,y,[(z-.03,r*.5,r*.5),(z+.03,r*.51,r*.51)],["bronze"],12,"ember")
    h.pod(x,y,[(z+.02,r*.25,r*.25),(z+.045,r*.24,r*.24)],["ember"],10,"cream")


def cockpit(h, y, z, w, length, height):
    # Recess the faceted canopy into a graphite collar with a narrow polished rim.
    shape=[(-.54,.16,.07),(-.36,.64,.65),(-.10,.96,1),(.23,1,.90),(.44,.72,.45),(.49,.59,.17)]
    for collar in (True, False):
        sections=[(z+length*t*(1.10 if collar else 1), w*a+(.08 if collar else 0),
                   height*b*(.79 if collar else 1)) for t,a,b in shape]
        h.pod(0,y-(.05 if collar else 0),sections,["dark"] if collar else ["iron","glass","glass","glass","iron"],8)
    beam(h,(-w*.25,y+height*.94,z-.095*length),(-w*.24,y+height*.87,z+.18*length),.019,.012,"mint")


def tally(h,x,y,z,scale=1):
    for i in (-1,0,1):
        dx=x+.21*i*scale
        beam(h,(dx-.105*scale,y,z+.18*scale),(dx+.105*scale,y,z-.18*scale),
             .054*scale,.012,"cream",.032*scale)


def shrike(h):
    # The wing tips reach behind the engine bells, leaving two open triangles.
    h.pod(0,.62,[(-3.04,.035,.045),(-2.42,.23,.18),(-2.28,.27,.23),(-1.24,.53,.38),
                 (-.36,.67,.5),(.37,.59,.44),(1.38,.27,.28),(2.04,.046,.12)],
          ["cream","rust","coral","coral","rust","coral","coral"])
    cockpit(h,.93,-.87,.36,1.95,.53)
    for s in SIDES:
        panel="cream" if s<0 else "coral"
        h.wing([(s*.36,-1.19,.93,.59,.24),(s*.78,-.69,.80,.59,.22),
                (s*1.19,-.21,1.22,.56,.19),(s*1.95,.65,1.72,.56,.18),
                (s*2.39,1.40,2.01,.56,.15),(s*3.08,2.91,3,.53,.055)],
               ["iron",panel,panel,panel,"coral"])
        beam(h,(s*.71,.69,-.78),(s*1.89,.60,.61),.12,.105,"iron",.074)
        beam(h,(s*1.37,.68,-.11),(s*1.69,.65,.31),.05,.075,"cream",.03)
        beam(h,(s*.36,.34,.79),(s*1.96,.39,1.67),.11,.074,"rust",.048)
        beam(h,(s*.52,.59,.15),(s*.52,.59,1.62),.153,.155,"bronze")
        beam(h,(s*.52,.765,.29),(s*.52,.765,1.51),.052,.042,"brass")
        for z in (.34,.97):
            h.pod(s*.52,.61,[(z,.20,.23),(z+.09,.20,.23)],["iron"])
        motor(h,s*.52,.54,2.26,.35)
        h.wing([(s*.61,1.52,2.03,.58,.11),(s*1.36,1.94,2.21,.60,.06)],["coral"])
    # Paint the stripes flush on the sloping starboard wing.
    for x in (1.41,1.59,1.77):
        z=.49+(x-1.19)*.86
        beam(h,(x-.10,.711,z+.24),(x+.10,.748,z-.10),.053,.014,"cream",.028)


def magpie(h):
    beam(h,(0,.69,-.31),(0,.69,2.18),1.03,.58,"iron",1.18)
    beam(h,(0,.61,-.38),(0,.61,.10),.98,.30,"cream")
    beam(h,(0,1.10,-.21),(0,1.10,.73),.78,.37,"dark")
    h.pod(0,1.31,[(-.34,.56,.14),(-.02,.68,.33),(.38,.62,.38),(.61,.55,.24)],
          ["glass","glass","iron"],8,"glass")
    beam(h,(0,1.52,.38),(0,1.52,.56),.64,.11,"cream")
    for s in SIDES:
        # Boxy rear nacelles and two mismatched inspection hatches.
        x=1.36*s
        beam(h,(x,.72,.18),(x,.72,2.23),.67,.63,"iron",.72)
        beam(h,(x,1.16,.29),(x,1.16,1.65),.62,.30,"coral")
        beam(h,(x,1.18,1.65),(x,1.18,2.09),.59,.23,"cream" if s<0 else "rust")
        beam(h,(x,.82,.10),(x,.82,.37),.61,.42,"coral")
        beam(h,(x,.76,1.99),(x,.76,2.29),.67,.55,"hazard")
        motor(h,x,.65,2.99,.60)
        # Hinged recovery booms, hazard collars, opposing jaws and inner thumbs.
        joints=[(1.52,.68,.65),(2.54,.73,-.68),(1.77,.86,-2.17)]
        for a,b in zip(joints,joints[1:]):
            def point(t):
                return (s*(a[0]+t*(b[0]-a[0])),a[1]+t*(b[1]-a[1]),a[2]+t*(b[2]-a[2]))
            beam(h,point(0),point(1),.43,.23,"iron")
            beam(h,point(.08),point(.93),.335,.30,"coral")
            beam(h,point(.38),point(.67),.35,.317,"hazard")
        for i,(cx,y,z) in enumerate(joints):
            bearing(h,cx*s,y+.08,z,.48-i*.048)
        for path in [[(1.79,-2.19,.27),(1.25,-2.78,.235),(.76,-2.90,.18),(.41,-2.67,.028)],
                     [(1.72,-2.16,.16),(1.26,-1.84,.13),(.85,-1.85,.085),(.64,-2.09,.02)]]:
            for (a,b,r),(c,d,t) in zip(path,path[1:]):
                beam(h,(a*s,.87,b),(c*s,.87,d),r,.17,"cream",t)
            for a,b,r in path[1:-1]:
                axle(h,s*a,.87,b,r,.35,"cream")
    # A real transverse cable drum between the cargoholds.
    axle(h,0,1.26,1.27,.355,1.45,"dark",True)
    for i in range(-4,5):
        axle(h,i*.105,1.26,1.27,.37,.091,"bronze" if i%3 else "brass",True)
    for s in SIDES:
        axle(h,.55*s,1.26,1.27,.442,.13,"iron",True)
        beam(h,(s*.68,1.31,.77),(s*.68,1.31,1.86),.08,.29,"coral")
    tally(h,1.36,1.478,.97,1.15)


def jackdaw(h):
    # The crescent bends back in on itself. Separate spar and blade sections
    # leave two large openings beside the round cockpit.
    h.pod(0,.63,[(-1.55,.10,.10),(-1.38,.20,.20),(-.62,.40,.34),(-.11,.70,.54),
                 (.53,.59,.53),(1.03,.31,.39),(1.94,.23,.20),(2.03,.16,.14)],
          ["cream","coral","coral","iron","coral","coral","cream"])
    cockpit(h,1.01,-.02,.51,1.24,.53)
    for s in SIDES:
        h.wing([(s*.40,.09,1.21,.56,.22),(s*1.11,.22,1.61,.56,.23),
                (s*1.58,.19,1.55,.56,.23),(s*2.13,-.13,1.32,.56,.23),
                (s*2.72,-.42,.95,.56,.23),(s*3.09,-.13,.61,.56,.18),
                (s*3.30,.36,.82,.56,.049)], ["iron","iron","coral","coral","coral","cream"])
        beam(h,(s*.48,.65,.27),(s*1.53,.65,.26),.115,.17,"iron")
        beam(h,(s*.52,.81,.66),(s*1.31,.81,.66),.07,.055,"bronze")
        beam(h,(s*1.31,.81,.66),(s*1.64,.81,.26),.07,.055,"bronze")
        axle(h,s*1.51,.83,.31,.121,.075,"cream")
        # Chisel tips and a continuous cream leading edge.
        beam(h,(s*1.58,.67,.21),(s*2.19,.67,-.27),.12,.13,"iron")
        beam(h,(s*2.37,.65,.08),(s*2.10,.74,-1.06),.44,.154,"coral",.28)
        beam(h,(s*2.93,.70,-.21),(s*2.19,.79,-1.12),.074,.135,"cream",.10)
        beam(h,(s*2.09,.74,-1.02),(s*1.61,.82,-1.65),.31,.154,"cream",.18)
        beam(h,(s*1.61,.82,-1.65),(s*1.12,.92,-2.04),.18,.11,"cream",.019)
        axle(h,2.34*s,.827,-.18,.086,.062,"brass")
        beam(h,(s*.37,.84,-.45),(s*.24,.84,-.92),.074,.088,"cream")
        beam(h,(s*.38,.79,.54),(s*.38,.79,1.20),.069,.086,"bronze")
        motor(h,s*.72,.56,2.06,.411)
        beam(h,(s*1.32,.56,1.42),(s*2.48,.56,.93),.119,.131,"iron")
    for x in (2.22,2.45,2.68):
        z=.57-(x-2.22)*.62
        beam(h,(x-.13,.753,z+.28),(x+.13,.808,z-.27),.058,.018,"cream",.038)


def rook(h):
    # Tall pale keel, recessed cab, paired armoured load pods and four bells.
    beam(h,(0,.79,-3.10),(0,.79,-1.80),.12,.43,"cream",.53)
    beam(h,(0,.79,-1.8),(0,.79,1.84),.53,.51,"cream",.36)
    beam(h,(0,.79,1.84),(0,.79,2.56),.38,.51,"iron",.26)
    beam(h,(0,1.27,.19),(0,1.27,2.66),.36,.145,"cream",.233)
    beam(h,(0,.79,-2.03),(0,.79,-1.83),.498,.47,"iron",.55)
    beam(h,(0,1.27,-1.94),(0,1.27,-.89),.36,.18,"cream",.43)
    beam(h,(0,1.12,-1.18),(0,1.12,.43),.60,.302,"dark")
    h.pod(0,1.32,[(-1.04,.49,.18),(-.74,.56,.39),(-.38,.55,.42),(-.27,.48,.23)],
          ["glass","iron","coral"],8,"glass")
    beam(h,(0,1.662,-.75),(0,1.64,-.27),.427,.077,"cream")
    beam(h,(0,1.28,1.46),(0,1.28,1.62),.36,.151,"bronze")
    for s in SIDES:
        x=1.83*s
        beam(h,(s*.52,.66,-1.45),(s*1.03,.66,-1.45),.16,.23,"bronze")
        beam(h,(s*.46,.66,1.37),(s*2.30,.66,1.37),.45,.28,"iron")
        # The armour steps down at each end. The dark reveal runs all around the pod.
        beam(h,(x,.76,-1.54),(x,.76,2.00),.96,.69,"iron")
        beam(h,(x,.76,-1.66),(x,.76,-.96),.72,.59,"coral",.98)
        beam(h,(x,.76,-1.72),(x,.76,-1.62),.64,.39,"dark")
        beam(h,(x,.79,-1.74),(x,.79,-1.69),.49,.18,"grille")
        beam(h,(x,.76,-.96),(x,.76,-.59),1,.74,"iron")
        beam(h,(x,.76,-.56),(x,.76,.79),1.02,.765,"coral")
        beam(h,(x,.76,.79),(x,.76,1.21),1.02,.763,"hazard")
        beam(h,(x,.76,1.21),(x,.76,1.85),1.02,.765,"coral")
        beam(h,(x,.76,1.85),(x,.76,2.01),1,.74,"cream",.94)
        beam(h,(x,1.40,-1.12),(x,1.40,-.68),.49,.092,"grille")
        beam(h,(s*.68,.84,-1.57),(s*.68,.84,2.08),.28,.32,"iron")
        for offset in (.58,.774):
            beam(h,(s*offset,1.179,-1.37),(s*offset,1.179,1.32),.069,.079,"bronze")
        for z in (.00,.75):
            beam(h,(s*.45,1.21,z),(s*.93,1.21,z),.078,.102,"bronze")
        for z in (-.47,.59,1.51):
            axle(h,x+.67*s,1.52,z,.07,.07,"cream")
        for offset in (-.46,.46):
            motor(h,x+offset,.68,2.76,.45)
        if s>0:
            tally(h,x,1.55,.07,1.57)


HULLS = {"shrike":shrike, "magpie":magpie, "jackdaw":jackdaw, "rook":rook}
