#include "starRift.hpp"
#include "campaignDraw.hpp"
#include "campaignFlight.hpp"
#include "globals.hpp"
#include "playfield.hpp"
#include "sectorMap.hpp"
#include <cmath>

namespace campaign {
namespace {
constexpr int width=128, height=224, columns=8, frames=32;
constexpr Color ultraviolet{139,47,255,255}, lilac{222,162,255,255}, spark{255,237,255,255};
constexpr Color plasma[]={
    {63,12,135,0}, {75,16,163,65}, {94,18,198,130}, {116,21,227,195},
    {148,40,251,239}, {180,69,255,255}, {204,112,255,255}, {230,166,255,255},
    {248,204,255,255}, spark
};

float smooth(float x) {
    x=std::clamp(x,0.f,1.f);
    return x*x*(3-2*x);
}

// Stagger the particles without consuming the encounter's random stream.
float particlePhase(int index) {
    const int i=index%997;
    return ((i*47+571)*i%997)/997.f;
}

Vector2 ray(Vector2 p,float a,float r) {
    return {p.x+r*std::cos(a), p.y+r*std::sin(a)};
}

// The lip has a hot, thin edge and a broken secondary filament on the outside.
// Sweep the energy along the cut instead of stretching the cut itself.
Color seamPixel(float d,float y,float phase,float grain) {
    const float flash=.5f+.5f*std::cos(y*.055f-phase*2);
    const float wave=std::sin(y*.15f-phase)+.55f*std::sin(y*.39f+phase*2);
    const float offset=d+wave*1.25f+grain*1.7f;
    const float rim=1.13f/(1+.115f*offset*offset);
    const float filament=std::max(0.f,1-std::abs(offset-9-4*wave-5*flash)*.33f);
    const float glow=(.22f+.19f*flash+.14f*grain)/(1+.002f*d*d);
    const float energy=rim+glow+filament*(.21f+.37f*flash);
    if (d<0 && energy<.43f) {
        const float cloud=.5f+.5f*std::sin(y*.085f+d*.4f-phase+wave);
        return ColorLerp({8,2,26,255},{100,26,164,255},energy*(.75f+cloud));
    }
    return plasma[std::clamp(int(energy*8),0,9)];
}

// A few branching cracks jump from the torn edges, well clear of the playable slit.
void forks(Vector2 p,float time,float scale) {
    for (int i=0;i<11;++i) {
        const float life=std::fmod(time*(.85f+.1f*(i%3))+particlePhase(i),1.f);
        const float intensity=smooth(life*8)*smooth((.83f-life)*2);
        if (intensity<=0) continue;
        const float side=i%2 ? 1.f : -1.f, y=-147.f+i*29;
        const auto cut=riftShape::section(y);
        const Vector2 base{p.x+scale*(cut.centre+side*cut.halfWidth),p.y+scale*y};
        auto point=[&](float x,float dy) {
            return Vector2{base.x+side*x*scale,base.y+dy*scale};
        };
        const float tilt=i%3 ? -1.f : 1.f;
        const float reach=30+particlePhase(i+28)*46;
        const float jitter=4*std::sin(27*life+i);
        const Vector2 crack[]={base,point(reach*.34f,tilt*15+jitter),point(reach*.38f,tilt*9),
            point(reach*.74f,tilt*28-jitter),point(reach*.7f,tilt*19),point(reach,tilt*42+jitter)};
        for (int j=1;j<6;++j) {
            const float power=intensity*(1-j*.1f);
            DrawLineEx(crack[j-1],crack[j],scale*5,Fade(ultraviolet,power*.42f));
            DrawLineEx(crack[j-1],crack[j],scale*1.8f,Fade(lilac,power));
        }
        DrawLineEx(crack[2],point(reach*.71f,jitter-tilt*6),scale*1.3f,Fade(violet,intensity*.66f));
    }
}
}

void StarRift::load() {
    if (atlas.id) return;
    constexpr int pitch=width*columns;
    Image sheet=GenImageColor(pitch,height*(frames/columns),BLANK);
    if (!sheet.data) return;
    Color* pixels=static_cast<Color*>(sheet.data);
    for (int y=0;y<height;++y) {
        const float dy=2*y+1-height;
        if (std::abs(dy)>riftShape::halfHeight) continue;
        const auto cut=riftShape::section(dy);
        const float taper=smooth((riftShape::halfHeight-std::abs(dy))/15);
        for (int x=0;x<width;++x) {
            const float dx=2*x+1-width-cut.centre;
            const float d=std::abs(dx)-cut.halfWidth;
            if (d>46) continue;
            const float grain=particlePhase(x+width*y)-.5f;
            for (int i=0;i<frames;++i) {
                const float phase=2*PI*i/frames+(dx>0 ? PI : 0);
                Color c=seamPixel(d,dy,phase,grain);
                if (d>0) c.a=static_cast<unsigned char>(c.a*taper);
                pixels[(y+i/columns*height)*pitch+x+i%columns*width]=c;
            }
        }
    }
    atlas=LoadTextureFromImage(sheet);
    UnloadImage(sheet);
    if (atlas.id) SetTextureFilter(atlas,TEXTURE_FILTER_POINT);
}

void StarRift::unload() {
    if (atlas.id) UnloadTexture(atlas);
    atlas={};
}

void StarRift::drawTear(Vector2 p,float t,float scale) const {
    for (int i=-1;i<=1;++i) {
        DrawCircleGradient(int(p.x-i*31*scale),int(p.y+i*96*scale),126*scale,
                           Fade(ultraviolet,.39f+.065f*std::sin(t*4+i)),{65,12,147,0});
    }
    forks(p,t,scale);
    if (atlas.id) {
        const int frame=int(t*16)%frames;
        Rectangle src{float(frame%columns*width),float(frame/columns*height),width,height};
        DrawTexturePro(atlas,src,{p.x,p.y,2*width*scale,2*height*scale},{width*scale,height*scale},0,WHITE);
    } else {
        for (float y=-riftShape::halfHeight;y<=riftShape::halfHeight;y+=2) {
            const auto cut=riftShape::section(y);
            DrawRectangleV({p.x+scale*(cut.centre-cut.halfWidth),p.y+scale*y},
                           {scale*(2*cut.halfWidth+2),2*scale},violet);
        }
    }
    // Dust drifts down the dark interior while bright splinters peel off either edge.
    for (int i=0;i<144;++i) {
        const bool inside=i<76;
        const float life=std::fmod(particlePhase(i)+t*(inside?.12f:.55f),1.f);
        const float y=inside ? (life-.5f)*290 : (particlePhase(i+40)-.5f)*325;
        const auto cut=riftShape::section(y);
        const float x=inside ? (particlePhase(i+17)-.5f)*1.5f*cut.halfWidth :
                      (i%2?1:-1)*(cut.halfWidth+5+life*life*(33+i%54));
        const Vector2 q{p.x+scale*(cut.centre+x),p.y+scale*(y+(inside?0:life*17))};
        const float size=(inside?1.55f:2.8f)*scale;
        const float alpha=std::sin(PI*life);
        DrawRectangleV(q,{size,size},Fade(i%4?lilac:spark,alpha));
        if (!inside && i%7==0) DrawLineEx(q,{q.x+(i%2?-1:1)*life*12*scale,q.y-5*scale},
                                          1.7f*scale,Fade(ultraviolet,alpha));
    }
}

void StarRift::draw(Vector2 p,const Flight& f) const {
    if (p.x < -190 || p.x>flightView::width+190 || p.y < -245 || p.y>flightView::height+245) return;
    drawTear(p,f.elapsed+f.transit*crossingSeconds,1+.38f*f.transit);
    const Vector2 hud=flightView::hudPoint(p);
    if (f.crossing() || hud.x<105 || hud.x>uiWidth-105 || hud.y<0 || hud.y>uiHeight) return;
    const Vector2 delta{f.rift.x-f.player.pos.x,f.rift.y-f.player.pos.y};
    const bool turningBack=f.canReturn() && !f.complete() &&
        delta.x*f.player.dir.x+delta.y*f.player.dir.y>0 && std::hypot(delta.x,delta.y)<470;
    const char* destination=f.approaching() ? TextToUpper(signalName(f.operation.region,f.operation.area)) :
                            turningBack ? "EXIT EARLY" : "HEADQUARTERS";
    const bool below=hud.y<320 || (hud.x>1150 && hud.y<490);
    const int x=int(p.x), y=int(p.y)+(below?205:turningBack?-255:-228);
    constexpr int size=int(16/flightView::worldToHud+.5f);
    centre(destination,x+1,y+2,size,BLACK);
    centre(destination,x,y,size,turningBack?amber:lilac);
    if (turningBack) {
        const int warningY=y+size+6;
        centre("Mission will fail",x+1,warningY+2,size,BLACK);
        centre("Mission will fail",x,warningY,size,amber);
    }
}

void StarRift::drawTransit(Vector2 p,const Flight& f) const {
    if (!f.crossing() && (f.approaching() || f.elapsed>=.32f)) return;
    // The same streaks continue on the far side of the tear.
    const float t=f.crossing() ? f.transit*crossingSeconds : crossingSeconds+f.elapsed;
    const float light=f.crossing() ? smooth(f.transit) : 1-smooth(f.elapsed/.32f);
    const float focus=smooth(t/.58f);
    p.x+=(720-p.x)*focus;
    p.y+=(405-p.y)*focus;
    DrawRectangle(0,0,1440,810,Fade({16,3,38,255},light));
    DrawCircleGradient(int(p.x),int(p.y),160+520*light,Fade(ultraviolet,light*.6f),{68,12,133,0});
    for (int i=0;i<220;++i) {
        const float a=i*2.4f;
        const float depth=std::fmod(particlePhase(i)+t*(1.15f+.08f*(i%6)),1.f);
        const float r=depth*depth*920;
        const float trail=r*(.055f+.3f*light);
        const float alpha=light*std::sin(depth*PI);
        const Vector2 head=ray(p,a,r+trail);
        DrawLineEx(ray(p,a,r),head,1+depth,Fade(i%3?ultraviolet:lilac,alpha*.7f));
        DrawLineEx(ray(p,a,r+trail*.72f),head,1+2*depth,Fade(i%4?lilac:WHITE,alpha));
    }
    DrawCircleGradient(int(p.x),int(p.y),118*light,Fade(lilac,light*.95f),{97,29,218,0});
}
}
