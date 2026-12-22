#pragma once

namespace cosmox::coating {

inline constexpr char vertex[] = R"glsl(#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform vec3 eye;
out vec3 position;
out vec3 normal;
out vec3 view;
out vec2 uv;
out vec3 shade;

void main() {
    position = vertexPosition;
    normal = mat3(matModel) * vertexNormal;
    view = eye - (matModel * vec4(vertexPosition, 1.0)).xyz;
    uv = vertexTexCoord;
    shade = vertexColor.rgb;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)glsl";

// Both the workshop and the combat renderer shade the same GLB coordinates.
// The combat pass adds damage, phase tint and cloak opacity after the coating.
inline constexpr char surface[] = R"glsl(#version 330
in vec3 position;
in vec3 normal;
in vec3 view;
in vec2 uv;
out vec4 outputColor;
uniform sampler2D texture0;
uniform vec3 paint[6];
uniform vec3 finish; // metal, weathering, time
uniform int collection;
uniform int award;
uniform int stockMask;
uniform int ship;
uniform vec2 badge;

float hash(vec2 p) {
    vec3 v = fract(p.xyx * vec3(.1031,.1030,.0973));
    v += dot(v, v.yzx + 33.33);
    return fract((v.x + v.y) * v.z);
}

float noise(vec2 p) {
    vec2 base = floor(p);
    vec2 f = smoothstep(vec2(0),vec2(1),fract(p));
    return mix(mix(hash(base),hash(base+vec2(1,0)),f.x),
               mix(hash(base+vec2(0,1)),hash(base+vec2(1,1)),f.x),f.y);
}

float stars(vec2 p) {
    vec2 tile = floor(p);
    float seed = hash(tile);
    vec2 offset = fract(p) - vec2(.20+.60*seed,.20+.60*hash(tile+8.0));
    float radius = .025 + .055 * seed;
    float light = 1.0-smoothstep(radius, radius+.05, length(offset));
    return light * (.7+.3*sin(finish.z*2.8 + 60.0*seed)) * step(.4,seed);
}

// The deck GLBs share a 4x3 atlas. Some have extra 48 px roof islands
// painted from the overhead sprite. Recover their enamel from the source hue.
int region(vec2 texel, vec3 rgb, bool foundry) {
    if (texel.y >= 192.0) {
        if (foundry) {
            if (rgb.r > .82 && rgb.g > .31 && rgb.b < .26) return 4;
            if (rgb.r > .65 && rgb.g > .46 && rgb.b < .42) return 2;
            return rgb.r > rgb.b + .10 ? 1 : 0;
        }
        if (rgb.r > rgb.b + .28 && rgb.r > rgb.g + .19) return 2;
        return rgb.r > .42 && rgb.r > rgb.b ? 1 : 0;
    }
    int cell = int(texel.x / 64.0) + 4 * int(texel.y / 64.0);
    if (cell == 7) return 3;
    if (cell == 8) return foundry && position.z < -.5 && abs(position.x)<1.0 ? 3 : 4;
    if (cell == 9) return 5;
    if (cell == 6 || cell == 10) return 6;
    if (foundry) return cell == 3 ? 0 : (cell == 4 ? 1 : 2);
    if (cell == 1) return 1;
    if (cell == 3) return 6;
    return cell == 0 ? 0 : 2;
}

vec3 pattern(vec3 base, int part, vec2 p, vec2 tile, out vec3 glow) {
    glow = vec3(0);
    float time = finish.z;
    if (part >= 3) return base;
    if (collection == 1 && part == 0) {
        float line = abs(abs(position.x) - .31);
        if (line < .026) base = paint[2];
    }
    if (collection == 3 && part == 1) {
        if (fract(dot(p,vec2(2.4,-1.3))) < .46) base *= .14;
    }
    if (collection == 4) {
        float patch = noise(floor(p*9.0)*.37);
        base *= patch < .3 ? vec3(.57,.68,.78) : (patch < .57 ? vec3(.83,.9,.94) : vec3(1));
    }
    if (collection == 5) {
        float panel = hash(floor(tile));
        base = mix(base,paint[1],step(.74,panel)*.8);
        base = mix(base,vec3(.53,.22,.09),smoothstep(.53,.81,noise(p*5.0))*.76);
    }
    if (collection == 6) {
        float weave = mod(floor(p.x*87.0)+floor(p.y*49.0),2.0);
        base *= .82 + .18*weave;
        vec2 wire = abs(fract(tile)-.5);
        float trace = abs(max(wire.x,wire.y)-.395);
        glow += paint[2]*(1.0-smoothstep(.004,.014,trace));
    }
    if (collection == 7 || award == 4) {
        float flow = sin(8.0*p.x + 3.0*noise(p*2.0-time*.2) - time*1.7 + 2.0*p.y);
        vec3 tint = award == 4 ? vec3(.67,.16,1.0) : paint[2];
        glow += tint*(.09+.64*pow(abs(flow),28.0));
    }
    if (collection == 9 || award == 5) {
        if (award == 5) {
            p = vec2(p.x+.2*p.y,p.y-.2*p.x);
            p += vec2(-p.y,p.x)*(.7/(.35+length(p)));
            base = mix(vec3(.022,.031,.082),base,.12);
        }
        glow += vec3(.67,.84,1.0)*(stars(p*8.2)+.45*stars(p*13.0));
        glow += vec3(.13,.14,.58)*pow(noise(p*1.8),3.0);
    }
    return base;
}

// A local projection keeps the painted insignia registered as the ship turns.
vec3 decal(vec3 color) {
    vec2 d = position.xz - badge;
    if (award == 1 || collection == 8) {
        d.x += d.y*.34;
        if (abs(d.x)<.19 && abs(d.y)<.115 && fract(d.x*10.0+.5)<.42)
            color = vec3(.98,.88,.61);
    }
    if (award == 6) {
        d.x = abs(d.x);
        float chevron = abs(d.y+.44*d.x-.075);
        if ((d.x<.24 && (chevron<.028 || abs(chevron-.095)<.025)) ||
            (d.x+abs(d.y-.135)<.064)) color = vec3(1,.77,.25);
    }
    return color;
}

vec3 paintedSurface() {
    vec3 rgb = texture(texture0,uv).rgb;
    vec2 texel = uv * vec2(textureSize(texture0,0));
    bool foundry = ship==2 || ship==3 || ship==6 || ship==7;
    int part = region(texel,rgb,foundry);
    // Foundry hulls use armoured observation ports instead of glazed canopies.
    if (ship==6 && position.y>1.01 && position.z<.14 && position.z>-.85) part=3;
    if (ship==3 && abs(position.x)<.36 && position.y>.83 && position.z<-.6) part=3;
    if (ship==7 && position.x>.44 && position.x<.94 && position.y>.91 && position.z<-.51) part=3;
    vec2 p = position.xz + position.y*vec2(.15,.45);
    vec2 tile = texel.y < 192.0 ? texel/64.0 : (texel-vec2(0,192))/48.0;
    vec3 N = normalize(normal), V = normalize(view);
    float metal = finish.x;
    float wear = finish.y;
    vec3 base = rgb;
    float lum = dot(rgb,vec3(.25,.6,.15));
    bool original = (stockMask & (1 << part)) != 0;
    if (!original && part<6) {
        float reference = part==0 ? (foundry ? .28 : .39) : (part==1 ? (foundry ? .45 : .80) : .58);
        float detail = clamp(lum/reference,.28,1.26);
        base = paint[part]*mix(1.0,detail,.80);
    }
    if (award==0 && part<3) {
        base = mix(vec3(.76,.39,.075),vec3(1,.81,.33),lum);
        metal = .96;
    }
    vec3 glow;
    base = pattern(base,part,p,tile,glow);
    if (part<3) {
        float grain = noise(p*28.0);
        vec2 edge = abs(fract(tile)-.5);
        float chips = .65*grain + .35*noise(p*8.0) + .23*smoothstep(.36,.48,max(edge.x,edge.y));
        base = mix(base,vec3(.19,.17,.15),wear*smoothstep(.76,.89,chips));
        base *= 1.0 - wear*(.18+.48*pow(noise(p*3.0),2.0));
        base = decal(base);
    }
    float fresnel = pow(1.0-abs(dot(N,V)),3.0);
    vec3 reflection = reflect(-V,N);
    vec3 key = normalize(vec3(-.46,.88,-.45));
    float sun = max(dot(N,key),0.0);
    float fill = max(dot(N,normalize(vec3(.77,.42,.58))),0.0);
    vec3 diffuse = base * (vec3(.43,.48,.55) + sun*vec3(.54,.50,.45) + fill*vec3(.18,.23,.30));
    vec3 rim = vec3(.28,.45,.58)*fresnel;
    float gloss = pow(max(dot(reflection,key),0.0),mix(12.0,65.0,metal));
    float strip = 1.0-smoothstep(.025,.15,abs(reflection.y-.59));
    vec3 specular = (.14+metal*.67)*(gloss+.50*strip)*mix(vec3(1),base,metal*.42);
    vec3 result = diffuse + rim*(.35+.45*metal) + specular + glow;
    if (part==3) {
        vec3 glass = original ? rgb : paint[3];
        float glint = 1.0-smoothstep(.008,.029,abs(fract(tile.x+tile.y*.34)-.72));
        result = glass*(.38+.43*sun+.26*reflection.y) + vec3(.76,.94,1)*(.45*strip+.46*fresnel+.38*gloss+.15*glint);
    }
    if (part==4 || part==5) result = (original ? rgb : paint[part])*1.25;
    return result;
}
)glsl";

inline constexpr char preview[] = R"glsl(
uniform vec3 padLight;
uniform float deckLight;
in vec3 shade;
void main() {
    vec3 n=normalize(normal);
    vec3 lit=paintedSurface();
    // Match the stock hull's Open Deck material as it passes under the
    // workshop lights. Equipped hulls already use the coated material.
    if (deckLight>0.0) {
        float edge=max(0.0,dot(n,vec3(-0.76,0.51,-0.40)));
        float key=max(0.0,dot(n,vec3(0.58,0.70,0.41)));
        vec3 stock=texture(texture0,uv).rgb*shade*(0.95+0.18*key);
        stock+=vec3(0.13,0.30,0.37)*pow(edge,4.0);
        stock+=vec3(0.18,0.15,0.10)*pow(key,14.0);
        lit=mix(lit,stock,deckLight);
    }
    outputColor = vec4(lit+padLight*(0.046+0.14*(1.0-max(n.y,0.0))),1);
}
)glsl";
}
