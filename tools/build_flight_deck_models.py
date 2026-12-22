"""Build Star Rift's low-poly display models with Python 3, Pillow and NumPy.

Pass --outcasts to rebuild only the four Outcast campaign ships.
"""
import argparse
import io
import json
import math
import random
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[1] / "assets" / "flight-deck"
PAINT = {
    "teal": (51, 108, 116), "cream": (222, 209, 170), "orange": (221, 103, 45),
    "iron": (70, 71, 74), "bronze": (158, 106, 66), "brass": (197, 152, 93),
    "dark": (41, 47, 47), "glass": (57, 96, 111), "ember": (255, 143, 48),
    "mint": (112, 238, 172), "grille": (54, 60, 59), "bridge": (164, 179, 162)
}
TILE = 64


def tint(rgb, value):
    return tuple(min(255, max(0, round(c * value))) for c in rgb)


def panel_atlas(palette=PAINT):
    """Every facet gets a full UV island, including the underside and the cut ends."""
    result = Image.new("RGB", (TILE * 4, TILE * 3))
    for index, (name, color) in enumerate(palette.items()):
        rng = random.Random(index)
        tile = Image.new("RGB", (TILE, TILE), color)
        draw = ImageDraw.Draw(tile)
        for y in range(TILE):
            for x in range(TILE):
                shade = 1 + rng.uniform(-.035, .035)
                if name == "glass":
                    shade = .76 + .38*(1-y/TILE) + (.18 if 36 < x+y < 47 else 0)
                if name == "grille":
                    shade *= .42 if y % 9 < 4 else 1.30
                if name == "bridge":
                    shade *= .34 if x % 13 > 8 or y % 15 > 8 else 1.15
                if name == "ember":
                    shade *= .78 + .22 * math.cos((x-32)/30)
                if name == "hazard" and (x + y//2) % 30 < 15:
                    shade *= .12
                draw.point((x, y), tint(color, shade))
        if name not in ("glass", "ember", "mint", "bridge"):
            draw.line([(1,60),(52,60),(60,52),(60,2)], fill=tint(color,.72))
            draw.line([(2,58),(51,58),(58,51)], fill=tint(color,1.14))
            for x,y in ((4,5),(57,6),(5,56),(54,53)):
                draw.rectangle((x,y,x+1,y+1),fill=tint(color,.55))
                draw.point((x,y),fill=tint(color,1.35))
            if name in ("teal", "cream", "iron", "bronze", "coral"):
                # Recessed access doors and cooling slots are painted for the side elevation.
                line=tint(color,.69);hi=tint(color,1.21)
                draw.line([(0,33),(15,33),(19,29),(43,29),(47,33),(63,33)],fill=line)
                draw.line([(0,34),(15,34),(19,30),(43,30)],fill=hi)
                for x in (10,14,18,22):
                    draw.rectangle((x,42,x+2,47),fill=tint(color,.48))
                draw.rectangle((42,8,53,12),fill=tint(color,.57))
                draw.line((44,10,51,10),fill=hi)
            for _ in range(17):
                x,y=rng.randrange(3,60),rng.randrange(3,60)
                draw.line((x,y,x+rng.randrange(1,4),y),fill=tint(color,rng.uniform(.8,1.2)))
            if name == "coral":
                for _ in range(20):
                    x,y = rng.choice((2,3,57,59)),rng.randrange(2,60)
                    draw.line((x,y,x+rng.randrange(1,5),y-1),fill=(251,197,159),width=2)
        result.paste(tile, ((index%4)*TILE,(index//4)*TILE))
    stream = io.BytesIO()
    result.save(stream, format="PNG")
    return stream.getvalue()


def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def mean(points): return tuple(sum(p[i] for p in points)/len(points) for i in range(3))


class Hull:
    def __init__(self, palette=PAINT):
        self.swatches = list(palette)
        self.positions, self.normals, self.uv, self.colors, self.indices = [], [], [], [], []
        self.roof = []

    def face(self, points, paint, inside):
        v = list(points)
        n = cross(sub(v[1],v[0]), sub(v[2],v[0]))
        if dot(n,sub(mean(v),inside)) < 0:
            v.reverse()
            n = tuple(-i for i in n)
        length = math.sqrt(dot(n,n))
        if length < 1e-8:
            return
        n = tuple(c/length for c in n)
        light = 1 if paint in ("ember","mint") else max(.48,min(1,.77+.26*dot(n,(.42,.79,-.45))))
        shade = round(255 * light)
        # Keep rivets and seams readable around the cross-section using local face coordinates.
        if len(v)==4:
            coords=[(0,0),(1,0),(1,1),(0,1)]
        else:
            coords=[(.5+.48*math.cos(i*math.tau/len(v)),.5+.48*math.sin(i*math.tau/len(v))) for i in range(len(v))]
        cell=self.swatches.index(paint)
        first=len(self.positions)
        for p,(u,w) in zip(v,coords):
            self.positions.append(p)
            self.normals.append(n)
            self.colors.append((shade,shade,shade,255))
            self.uv.append(((cell%4+(1+62*u)/64)/4,(cell//4+(1+62*w)/64)/3))
        if n[1] > .28 and len(v)==4 and paint not in ("mint","ember","bridge","glass","grille"):
            self.roof.append((first, v, n[1], paint))
        for i in range(1,len(v)-1):
            self.indices.extend((first,first+i,first+i+1))

    def skin(self, rings, finishes, cap=None):
        for i,(a,b) in enumerate(zip(rings,rings[1:])):
            center=mean(a+b)
            paint=finishes[min(i,len(finishes)-1)]
            for j in range(len(a)):
                k=(j+1)%len(a)
                self.face([a[j],a[k],b[k],b[j]],paint,center)
        self.face(rings[0],cap or finishes[0],mean(rings[1]))
        self.face(rings[-1],cap or finishes[-1],mean(rings[-2]))

    def pod(self,x,y,sections,paints,n=8,cap=None):
        """Sections are (fore/aft position, half beam, half height)."""
        rings=[[(x+w*math.cos((j+.5)*math.tau/n), y+h*math.sin((j+.5)*math.tau/n),z)
                for j in range(n)] for z,w,h in sections]
        self.skin(rings,paints,cap)

    def wing(self,stations,paints):
        """Airfoil sections run spanwise, with a bevelled leading and trailing edge."""
        rings=[]
        for x,nose,tail,y,height in stations:
            chord=tail-nose
            rings.append([(x,y-.4*height,nose+.06*chord),(x,y,nose),
                          (x,y+height,nose+.24*chord),(x,y+.54*height,tail-.09*chord),
                          (x,y,tail),(x,y-.65*height,tail-.13*chord)])
        self.skin(rings,paints)

    def engine(self,x,y,z,r,length,imperial=False):
        shell,trim=("iron","bronze") if imperial else ("teal","cream")
        def ring(t,a): return (z+length*t,r*a,r*a)
        self.pod(x,y,[ring(t,a) for t,a in [(0,.77),(.05,.95),(.13,1),(.19,1),(.23,.95),(.72,.89),(.76,.96),(.83,.96),(.86,.83),(1,.69)]],
                 [trim,shell,shell,trim,shell,shell,trim,"dark","iron"],12,"grille")
        self.pod(x,y,[ring(-.013,.58),ring(.002,.64)],["dark"],12,"grille")
        self.pod(x,y,[ring(1,.48),ring(1.012,.44)],["dark"],12,"ember")

    def canopy(self,x,y,z,w,h,length):
        shape=[(-.51,.37,.19),(-.36,.72,.65),(-.14,1,1),(.15,1,.95),(.35,.82,.64),(.50,.43,.28)]
        self.pod(x,y,[(z+length*t,w*a,h*b) for t,a,b in shape],["cream","glass","glass","glass","teal"],8)
        for t,a,b in [(-.14,1,1),(.15,1,.95)]:
            self.pod(x,y,[(z+t*length+d,w*a+.014,h*b+.014) for d in [-.023,.023]],["dark"])

    def bake_paint(self, name, atlas):
        # Project the approved overhead paint only onto upward plates. Every low-angle
        # surface uses a separate panel island to avoid dragging livery over the rim.
        order = {
            "rebellion": ["cinder-kestrel","boiler-lance","star-fighter","quick-draft","iron-caravan","last-light"],
            "empire": ["soot-moth","cinder-hauler","black-draft","rivet-sickle","furnace"]
        }
        faction = next(f for f,names in order.items() if name in names)
        sheet = Image.open(OUT.parents[1]/"concepts"/"flight-deck"/(faction+"-fleet.png")).convert("RGBA")
        w,h=sheet.width//3,sheet.height//2
        i=order[faction].index(name); x,y=i%3*w,i//3*h
        art=sheet.crop((x,y,x+w,y+h))
        art=art.crop(art.getchannel("A").point(lambda a:255 if a>=80 else 0).getbbox())
        paint_pixels=np.array(art,dtype=float)
        vertices=np.array(self.positions)
        x0,z0=vertices[:,[0,2]].min(axis=0);x1,z1=vertices[:,[0,2]].max(axis=0)
        swatches=Image.open(io.BytesIO(atlas))
        # Pack upper plates beside the single set of shared side materials.
        patch=48; columns=20; width=1024
        rows=(len(self.roof)+columns-1)//columns
        height=1<<(192+rows*patch-1).bit_length()
        canvas=Image.new("RGB",(width,height));canvas.paste(swatches)
        self.uv=[(u*swatches.width/width,v*swatches.height/height) for u,v in self.uv]
        v,u=np.mgrid[0:patch,0:patch]/(patch-1)
        for i,(first,points,up,material) in enumerate(self.roof):
            a,b,c,d=np.array(points)
            def project(axis):
                return (1-u)*(1-v)*a[axis]+u*(1-v)*b[axis]+u*v*c[axis]+(1-u)*v*d[axis]
            px=np.clip(((project(0)-x0)/(x1-x0)*(art.width-1)).astype(int),0,art.width-1)
            py=np.clip(((project(2)-z0)/(z1-z0)*(art.height-1)).astype(int),0,art.height-1)
            image=paint_pixels[py,px]
            blend=np.clip((up-.28)*1.18,0,.90)*image[:,:,3]/255
            # Metallic graining follows the longitudinal hull plates even at grazing angles.
            k=list(PAINT).index(material);sx=k%4*TILE;sy=k//4*TILE
            base=np.array(swatches.crop((sx,sy,sx+TILE,sy+TILE)).resize((patch,patch)),dtype=float)
            rgb=base*(1-blend[:,:,None])+image[:,:,:3]*blend[:,:,None]
            cx=i%columns*patch;cy=192+i//columns*patch
            canvas.paste(Image.fromarray(np.uint8(rgb)),(cx,cy))
            self.uv[first:first+4]=[((cx+.5+(patch-1)*du)/width,(cy+.5+(patch-1)*dv)/height)
                                     for du,dv in ((0,0),(1,0),(1,1),(0,1))]
        data=io.BytesIO();canvas.save(data,format="PNG");return data.getvalue()

    def export(self,name,atlas,project=True):
        if project:
            atlas=self.bake_paint(name,atlas)
        chunks,views,accessors=bytearray(),[],[]
        def view(data):
            chunks.extend(b'\0'*(-len(chunks)%4))
            views.append(dict(buffer=0,byteOffset=len(chunks),byteLength=len(data)))
            chunks.extend(data)
            return len(views)-1
        def accessor(rows,fmt,typ,component,**opts):
            data=b''.join(struct.pack('<'+fmt,*row) for row in rows)
            accessors.append(dict(bufferView=view(data),count=len(rows),type=typ,componentType=component,**opts))
            return len(accessors)-1
        attrs=dict(POSITION=accessor(self.positions,"3f","VEC3",5126,
                   min=list(map(min,zip(*self.positions))),max=list(map(max,zip(*self.positions)))),
                   NORMAL=accessor(self.normals,"3f","VEC3",5126),
                   TEXCOORD_0=accessor(self.uv,"2f","VEC2",5126),
                   COLOR_0=accessor(self.colors,"4B","VEC4",5121,normalized=True))
        indices=accessor([(i,) for i in self.indices],"H","SCALAR",5123)
        image=view(atlas)
        doc=dict(asset={"version":"2.0"},scene=0,scenes=[dict(nodes=[0])],nodes=[dict(mesh=0,name=name)],
                 meshes=[dict(primitives=[dict(attributes=attrs,indices=indices,material=0)])],
                 materials=[dict(pbrMetallicRoughness=dict(baseColorTexture=dict(index=0),metallicFactor=0,roughnessFactor=1))],
                 textures=[dict(source=0)],images=[dict(mimeType="image/png",bufferView=image)],accessors=accessors,
                 bufferViews=views,buffers=[dict(byteLength=len(chunks))])
        j=json.dumps(doc,separators=(',',':')).encode();j+=b' '*(-len(j)%4)
        chunks.extend(b'\0'*(-len(chunks)%4))
        (OUT/(name+'.glb')).write_bytes(struct.pack('<4sII',b'glTF',2,28+len(j)+len(chunks))+struct.pack('<I4s',len(j),b'JSON')+j+struct.pack('<I4s',len(chunks),b'BIN\0')+chunks)


def rescue_fighter(h, name):
    # Span, root chord, tip chord, sweep, fuselage length and wing tip height.
    span,root,tip,sweep,length,rise={
        "cinder-kestrel":(3.45,1.86,.65,.86,5.25,.28),
        "star-fighter":(2.85,3.35,.48,1.83,6.45,.12),
        "quick-draft":(1.62,1.43,.40,1.26,7.0,.42)
    }[name]
    width=.63 if name!="quick-draft" else .44
    h.pod(0,.58,[(a*length,b*width,c) for a,b,c in [(-.5,.28,.16),(-.38,.71,.31),(-.17,1,.49),(.17,1.04,.52),(.35,.85,.45),(.48,.53,.32)]],
          ["cream","teal","teal","teal","dark"])
    for side in (-1,1):
        rings=[]
        for u,chord,y in [(0,root,0),(.32,root*.87,-.08),(.59,root*.7,.04),(.69,root*.64,.12),(1,tip,rise)]:
            front=-.72+sweep*u
            rings.append((side*(.32+(span-.32)*u),front,front+chord,.63+y,.22*(1-.68*u)))
        h.wing(rings,["teal","cream","orange" if side<0 else "cream","cream"])
    h.canopy(0,.94,-.19*length,width*.86,.46,length*.41)
    if name=="cinder-kestrel":
        for side in (-1,1):
            h.engine(side*1.2,.40,-1.05,.45,2.65)
            h.wing([(side*.45,1.2,2.3,1,.12),(side*.64,1.58,2.39,1.61,.065)],["teal"])
    elif name=="star-fighter":
        h.engine(0,.36,-3.25,.25,3.2)
        for side in (-1,1): h.engine(side*.74,.58,.72,.39,2.04)
    else:
        for side in (-1,1):
            h.engine(side*.52,.50,.91,.29,1.78)
            h.wing([(side*.50,1.65,2.48,.44,.12),(side*.76,2.45,3.42,.88,.08)],["cream"])


def boiler_lance(h):
    h.pod(0,.62,[(-3.5,.18,.18),(-3.16,.45,.38),(-2.89,.5,.41),(-2.67,.51,.4),(-.35,.54,.43),(1.65,.62,.51),(2.77,.46,.38)],
          ["cream","cream","orange","teal","teal","cream"])
    h.canopy(0,1.02,1.3,.50,.38,1.42)
    for s in (-1,1):
        h.wing([(0,1.05,2.25,.62,.2),(s*1.48,1.55,2.25,.55,.17)],["teal"])
        h.pod(s*1.35,.54,[(-1.8,.16,.2),(-1.62,.32,.35),(-1.04,.3,.32),(.98,.23,.24),(1.78,.35,.34),(2.24,.34,.33),(2.44,.3,.31),(2.85,.27,.29)],
              ["cream","cream","teal","teal","cream","orange","teal"],8,"grille")


def lifeline(h):
    # A narrow crew capsule sits inside an open frame with two lateral nozzles.
    h.pod(0,.65,[(-2.25,.19,.22),(-1.91,.50,.43),(-1.31,.64,.51),(.66,.54,.45),
                 (1.28,.44,.37),(1.78,.57,.32),(2.12,.46,.29)],
          ["cream","cream","teal","cream","orange","iron"])
    h.canopy(0,1.03,-1.58,.34,.29,1.25)
    h.engine(0,.61,1.43,.38,.85)
    for side in (-1,1):
        h.wing([(side*.45,-1.29,-.83,.74,.14),(side*2.22,-1.2,-.67,.68,.15)],["cream"])
        h.wing([(side*.47,1.18,1.57,.64,.14),(side*2.19,.66,1.13,.67,.14)],["teal"])
        h.pod(side*2.16,.67,[(-.91,.25,.22),(-.64,.52,.36),(.50,.58,.37),(.98,.36,.27)],
              ["cream","teal","cream"])
        # Crosswise nozzle and its annular guard.
        h.wing([(side*2.18,-.44,.42,.68,.33),(side*2.69,-.37,.37,.68,.26),
                (side*2.83,-.27,.27,.68,.20)],["iron","orange"])
        h.wing([(side*2.83,-.23,.23,.68,.17),(side*2.89,-.18,.18,.68,.12)],["ember"])


def caravan(h):
    h.pod(-.55,.74,[(-2.66,.76,.48),(-2.22,1.18,.70),(-1.65,1.2,.75),(1.8,1.27,.74),(2.54,.98,.61)],["cream","teal","teal","cream"])
    h.canopy(-1.02,1.33,-1.7,.62,.37,1.45)
    for z in (-1.70,-.03,1.66):
        h.pod(1.06,.77,[(z-.65,.96,.49),(z-.52,1.11,.62),(z-.25,1.11,.62),(z-.09,1.12,.63),(z+.46,1.11,.62),(z+.6,.97,.5)],["teal","cream","orange","cream","cream"],8)
    for x in (-1.05,.75): h.engine(x,.55,1.36,.43,1.55)


def last_light(h):
    # Symmetric ward hulls, a sheltered docking gap and a raised navigation bridge.
    for s in (-1,1):
        cx=s*2.16
        h.pod(cx,.81,[(-3.22,.23,.23),(-2.81,.47,.46),(-2.08,.67,.66),(-1.73,.73,.71),(-.94,.78,.74),(.75,.80,.74),(1.62,.74,.69),(1.88,.72,.65),(2.60,.57,.55),(2.82,.49,.45)],
              ["cream","cream","teal","cream","cream","teal","orange","cream","teal"])
        h.pod(cx,1.4,[(-1.62,.44,.14),(-1.4,.55,.25),(-.64,.52,.25),(-.35,.39,.17)],["cream","bridge","cream"])
        h.engine(cx,.49,1.83,.48,1.22)
        for z in (-1.25,-.56,.12,.8):
            for side in (-1,1):
                h.pod(cx+side*.72,.84,[(z-.16,.065,.10),(z+.16,.065,.10)],["bridge"],6)
    h.wing([(-2.14,1.25,2.69,.79,.44),(0,1.44,2.97,.79,.54),(2.14,1.25,2.69,.79,.44)],["teal","teal"])
    h.pod(0,1.14,[(1.0,.38,.23),(1.26,.55,.42),(2.43,.51,.39),(2.7,.34,.25)],["cream","bridge","cream"])
    h.pod(0,1.66,[(1.44,.19,.18),(1.6,.29,.31),(1.9,.27,.30),(2.06,.16,.19)],["mint","mint","teal"])


def moth(h):
    h.pod(0,.95,[(-1.54,.35,.4),(-1.35,.68,.64),(-.83,.92,.86),(-.68,.96,.88),(.44,.99,.89),(.59,.97,.86),(1.05,.81,.76),(1.45,.49,.49)],["bronze","iron","brass","iron","bronze","iron","bronze"],12,"dark")
    h.pod(0,.95,[(-1.555,.29,.075),(-1.54,.31,.09)],["bronze"],8,"ember")
    for s in (-1,1):
        h.wing([(0,-.38,.47,.94,.21),(s*1.93,-.26,.32,1.01,.17)],["bronze"])
        cx=s*2.03
        h.pod(cx,1.11,[(-2.27,.24,.67),(-2.01,.37,1.03),(-1.76,.37,1.14),(1.65,.37,1.14),(1.93,.36,1.04),(2.21,.20,.64)],["bronze","iron","iron","bronze","iron"],8)
        for z in (-1.35,-.67,.0,.67,1.33):
            h.pod(cx,1.11,[(z-.05,.395,1.16),(z+.05,.395,1.16)],["bronze"],8)
        h.pod(cx,1.12,[(-2.28,.11,.32),(-2.27,.12,.33)],["ember"],8,"ember")


def hauler(h):
    h.pod(0,.78,[(-3.18,.19,.23),(-2.38,.43,.48),(-1.26,.42,.47),(1.68,.66,.58),(2.53,.55,.49)],["bronze","iron","iron","bronze"])
    for s in (-1,1):
        h.pod(s*1.28,.98,[(-1.87,.40,.39),(-1.56,.75,.75),(-.91,1.03,.95),(-.70,1.06,.98),(.04,1.17,1.02),(.29,1.16,1.02),(.99,.99,.94),(1.19,.94,.88),(1.66,.72,.68),(1.94,.39,.43)],
              ["bronze","iron","brass","iron","bronze","iron","brass","iron","bronze"],12)
        h.engine(s*1.28,.83,1.43,.41,.87,True)


def black_draft(h):
    h.pod(0,.62,[(-3.54,.06,.12),(-2.60,.20,.28),(-1.00,.38,.42),(.56,.58,.55),(1.71,.65,.59),(2.69,.40,.35)],["brass","iron","iron","bronze","iron"])
    for s in (-1,1):
        h.wing([(s*.33,-1.12,2.29,.58,.23),(s*.89,.66,2.44,.46,.16),(s*1.57,2.01,3.03,.35,.08)],["iron","bronze"])
        h.wing([(s*.43,1.06,2.42,.83,.18),(s*.67,2.22,2.89,1.50,.055)],["iron"])
    h.pod(0,1.04,[(-1.52,.10,.08),(-.84,.24,.20),(.14,.28,.21),(.52,.17,.11)],["bronze","dark","ember"])
    h.engine(0,.61,1.7,.43,1.28,True)


def slasher(h):
    h.pod(.69,.65,[(-3.05,.15,.14),(-2.75,.35,.37),(-1.95,.40,.42),(-1.68,.39,.42),(-.43,.47,.44),(.45,.64,.56),(1.78,.60,.54),(2.00,.62,.54),(2.69,.36,.34)],["bronze","iron","brass","iron","iron","bronze","brass","iron"],10,"ember")
    h.engine(.73,.54,1.98,.37,.94,True)
    # A forged crescent blade with a real cutting bevel on each edge.
    path=[(-.61,-2.74,.026),(-1.47,-2.08,.30),(-2.21,-1.12,.48),(-2.55,-.16,.56),(-2.43,.83,.55),(-1.89,1.73,.47),(-1.14,2.37,.31),(-.44,2.80,.035)]
    rings=[]
    for i,(x,z,w) in enumerate(path):
        prev=path[max(0,i-1)];nxt=path[min(len(path)-1,i+1)]
        dx,dz=nxt[0]-prev[0],nxt[1]-prev[1];length=math.hypot(dx,dz);nx,nz=dz/length,-dx/length
        rings.append([(x+nx*w*v,.69+w*up,z+nz*w*v) for v,up in [(1,0),(.56,.55),(-.37,.75),(-1,.12),(-.45,-.49),(.4,-.35)]])
    for a,b in zip(rings,rings[1:]):
        for j,paint in enumerate(["brass","bronze","iron","dark","bronze","brass"]):
            k=(j+1)%6;h.face([a[j],a[k],b[k],b[j]],paint,mean(a+b))
    h.face(rings[0],"brass",mean(rings[1]))
    h.face(rings[-1],"brass",mean(rings[-2]))
    for z in (-.2,.98):
        h.wing([(-2.42,z-.21,z+.23,.64,.17),(-1.45,z-.12,z+.19,.51,.15),(.75,z-.36,z+.27,.71,.25)],["bronze","iron"])
    h.wing([(.88,-.25,1.59,.52,.21),(1.76,.48,1.41,.52,.19),(2.06,1.14,1.69,.52,.08)],["iron","bronze"])


def furnace(h):
    radius=2.48;cy=2.05
    def globe(lat,lon,r):
        a,b=math.radians(lat),math.radians(lon)
        return (r*math.cos(a)*math.cos(b),cy+r*math.sin(a),r*math.cos(a)*math.sin(b))
    # Cast armour plates step out around the belt. The open joints expose the iron vessel.
    for j in range(8):
        a=-89+j*178/8;b=a+178/8
        for k in range(20):
            lo=k*18;hi=lo+18;inside=(0,cy,0)
            h.face([globe(a,lo,radius-.04),globe(b,lo,radius-.04),globe(b,hi,radius-.04),globe(a,hi,radius-.04)],"dark",inside)
            r=radius+(.07 if j in (3,4) else 0)
            h.face([globe(a+.54,lo+.52,r),globe(b-.54,lo+.52,r),globe(b-.54,hi-.52,r),globe(a+.54,hi-.52,r)], "brass" if k%5==0 else ("bronze" if (j+k)%4 else "iron"),inside)
    for latitude in (-89,89):
        h.face([globe(latitude,k*18,radius-.04) for k in range(20)],"bronze",(0,cy,0))
    for lat in (-2.4, 1.3):
        for k in range(20):
            lo,hi=k*18,(k+1)*18
            h.face([globe(lat,lo,radius+.09),globe(lat+1.1,lo,radius+.09),
                    globe(lat+1.1,hi,radius+.09),globe(lat,hi,radius+.09)],"brass",(0,cy,0))
    h.pod(0,cy+.20,[(-2.70,.53,.53),(-2.64,.67,.67),(-2.53,.73,.73),(-2.35,.80,.80),(-2.13,.76,.76)],["brass","iron","bronze","dark"],16,"dark")
    h.pod(0,cy+.20,[(-2.715,.46,.46),(-2.70,.46,.46)],["ember"],16,"ember")
    for i in range(-2,3):
        y=cy+.20+i*.142;w=math.sqrt(.47**2-(i*.142)**2)
        h.pod(0,y,[(-2.735,w,.035),(-2.712,w,.035)],["dark"],8,"iron")
    for s in (-1,1):
        h.pod(s*1.91,cy-.12,[(-1.66,.23,.20),(-1.40,.33,.36),(-.77,.44,.41),(.61,.36,.40),(.98,.26,.25)],["brass","bronze","iron","bronze"],8,"ember")


def main():
    if __package__:
        from .outcast_hulls import PALETTE, HULLS
    else:
        from outcast_hulls import PALETTE, HULLS
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--outcasts", action="store_true", help="Build just the Outcast fleet")
    parser.add_argument("--lifeline", action="store_true", help="Build only the Lifeline rescue cutter")
    args = parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    if args.lifeline:
        hull = Hull()
        lifeline(hull)
        hull.export("lifeline", panel_atlas(), project=False)
        return
    # These ships carry their livery on the geometry, including the underside.
    atlas=panel_atlas(PALETTE)
    for name,build in HULLS.items():
        h=Hull(PALETTE)
        build(h)
        h.export(name,atlas,project=False)
    if args.outcasts:
        return
    atlas=panel_atlas()
    for name,build in [("cinder-kestrel",rescue_fighter),("star-fighter",rescue_fighter),("quick-draft",rescue_fighter),
                       ("lifeline",lifeline),("boiler-lance",boiler_lance),("iron-caravan",caravan),("last-light",last_light),
                       ("soot-moth",moth),("cinder-hauler",hauler),("black-draft",black_draft),("rivet-sickle",slasher),("furnace",furnace)]:
        h=Hull()
        if build is rescue_fighter: build(h,name)
        else: build(h)
        h.export(name,atlas,project=name!="lifeline")


if __name__=="__main__":
    main()
