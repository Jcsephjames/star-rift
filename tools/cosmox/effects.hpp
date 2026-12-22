#pragma once

#include "renderer.hpp"
#include "../../header/ui/flybyScene.hpp"

namespace cosmox {
namespace fx {
inline float fract(float f) { return f-std::floor(f); }
inline float hash(unsigned seed) {
    seed=(seed^(seed>>16))*0x7feb352du;
    seed=(seed^(seed>>15))*0x846ca68bu;
    return float((seed^(seed>>16))>>8)/16777216.f;
}
inline Vector2 polar(float angle,float length) {
    return {std::cos(angle)*length,std::sin(angle)*length};
}

// Camera-facing ribbons in model space. The hull writes depth first, so jets
// disappear naturally behind the wings and fuselage while the camera orbits.
struct Wake {
    Vector3 right,up,eye;
    float t;

    static void vertex(Vector3 p,Color c,float alpha) {
        rlColor4ub(c.r,c.g,c.b,(unsigned char)(255*Clamp(alpha,0,1)));
        rlVertex3f(p.x,p.y,p.z);
    }
    static void strip(Vector3 a,Vector3 b,Vector3 start,Vector3 end,Color c,float light,float fade) {
        for (float s:{-1.f,1.f}) {
            vertex(a,c,light);
            vertex(a+start*s,c,0);
            vertex(b+end*s,c,0);
            vertex(b,c,fade);
        }
    }
    void beam(Vector3 a,Vector3 b,float start,float end,Color c,float light,float fade) const {
        const auto side=Vector3Normalize(Vector3CrossProduct(eye,b-a));
        strip(a,b,side*start,side*end,c,light,fade);
    }
    void flare(Vector3 p,float radius,Color c,float light) const {
        Vector3 prev=right*radius;
        for (int i=1;i<=12;i++) {
            const auto xy=polar(i*PI/6,radius);
            const auto next=right*xy.x+up*xy.y;
            vertex(p,c,light);
            vertex(p+prev,c,0);
            vertex(p+next,c,0);
            vertex(p,c,light);
            prev=next;
        }
    }

    void jet(Vector3 p,float size,int style,Color c,float phase) const {
        float length=(style==1?2.32f:style==2?1.65f:style==3?1.43f:1.05f);
        length*=.97f+.03f*std::sin(32*t+phase)+.02f*std::sin(47*t);
        const float radius=size*(style==1?1.8f:1.2f);
        const auto white=ColorLerp(c,WHITE,.8f);
        p.z+=.06f;
        flare(p,2.9f*radius,c,.53f);
        const int count=style==3?2:1;
        for (int j=0;j<count;++j) {
            const float split=style==3?(j?1.f:-1.f):0.f;
            // Angled canted jets separate even on a single-engine hull.
            const auto base=p+Vector3{0,split*size*.55f,0};
            const auto tip=p+Vector3{0,split*size*1.55f,length};
            const float r=radius/count;
            beam(base,tip,r*2.1f,r*.3f,c,.47f,0);
            beam(base,tip,r*1.07f,0,c,1,.25f);
            beam(base,Vector3Lerp(base,tip,.58f),r*.65f,0,white,.96f,.4f);
            if (style==1) {
                for (int i=0;i<4;i++) {
                    const float f=.07f+.202f*i;
                    const auto mid=Vector3Lerp(base,tip,f+.087f);
                    beam(Vector3Lerp(base,tip,f),mid,0,r*.46f,white,.2f,.66f-.09f*i);
                    beam(mid,Vector3Lerp(base,tip,f+.19f),r*.46f,0,white,.66f-.09f*i,.2f);
                }
            }
        }
        if (style==2) for (int n=0;n<5;n++) {
            const float f=fract(t*1.29f+n*.2f);
            const auto centre=p+Vector3{0,0,.07f+1.71f*f};
            const float r=size*(.79f+1.48f*f);
            Vector3 last=centre+Vector3{r,0,0};
            for (int i=1;i<=24;i++) {
                const auto v=polar(i*PI/12,r);
                const auto next=centre+Vector3{v.x,v.y,0};
                const float power=.92f*(1-f*f);
                beam(last,next,.06f,.06f,c,power,power);
                beam(last,next,.016f,.016f,white,power,power);
                last=next;
            }
        }
    }

    void trail(Vector3 p,int style,Color c,int engine) const {
        if (!style) return;
        const float phase=engine*1.69f;
        const auto hot=ColorLerp(c,WHITE,.52f);
        const auto flow=[&](float f) {
            const float z=.2f+5.8f*f;
            return p+Vector3{.22f*f*std::sin(z*1.8f-t*3),.43f*f*std::sin(z*1.4f-t*4),z};
        };
        if (style==1 || style==4) {
            const bool vortex=style==4;
            const int strands=vortex?5:2;
            for (int strand=0;strand<strands;strand++) {
                Vector3 prev=p,normal=right;
                float previousLight=0;
                for (int j=0;j<=56;j++) {
                    const float f=j/56.f;
                    const float a=phase+strand*(2*PI/strands)+f*(vortex?21:7)-t*(vortex?7:4);
                    const float r=vortex?.07f+.45f*f:(.035f+.21f*f);
                    const auto q=flow(f)+Vector3{std::cos(a)*r,std::sin(a)*r,0};
                    const float light=(1-f*f)*(.74f+.25f*std::sin(a*2));
                    if (j) {
                        // Share edge vertices with the previous segment so each ribbon
                        // stays continuous through bends, even at maximum zoom.
                        const auto next=Vector3Normalize(Vector3CrossProduct(eye,q-prev));
                        if (j==1) normal=next;
                        strip(prev,q,normal*.19f,next*.19f,c,.28f*previousLight,.28f*light);
                        strip(prev,q,normal*.047f,next*.047f,c,previousLight,light);
                        strip(prev,q,normal*.013f,next*.013f,hot,.68f*previousLight,.68f*light);
                        normal=next;
                    }
                    previousLight=light;
                    prev=q;
                }
            }
        }
        if (style==1) return;
        for (int i=0;i<96;i++) {
            const unsigned seed=i+engine*101;
            const float age=fract(hash(seed+177)+t*(.85f+.72f*hash(seed+771)));
            const float speed=.68f+.32f*hash(seed+192);
            const float angle=hash(seed+345)*2*PI;
            const float radius=(.06f+age*(style==3?.84f:.53f))*std::sqrt(hash(seed+867));
            const float f=age*speed;
            auto q=flow(f)+Vector3{std::cos(angle)*radius,std::sin(angle)*radius,0};
            const float fade=std::min(age*8,1.f)*(1-age*age);
            const float size=.017f+.027f*hash(seed+8);
            if (style==2) {
                const auto tip=q+Vector3{0,0,size*5};
                beam(q,tip,size,0,c,fade,.3f*fade);
                beam(q,tip,size*.36f,0,hot,fade,0);
            } else {
                const float pulse=.72f+.28f*std::sin(t*14+phase+angle);
                flare(q,size*1.7f,c,fade*pulse);
                if (style==3 && i%5==0) {
                    // Arm lengths breathe out of phase, creating a field of glints.
                    const auto tail=up*(size*3.4f*pulse), wing=right*(size*2.5f*pulse);
                    for (auto v:{tail,wing}) {
                        beam(q-v,q,.003f,.015f,hot,0,fade);
                        beam(q,q+v,.015f,.003f,hot,fade,0);
                    }
                }
            }
            if (i%3==0) flare(q,size*5,c,.17f*fade);
        }
    }
};

// Render long-lived celebrations analytically so switching styles, opening
// menus or pausing never leaves particles from the previous selection.
inline void glint(Vector2 p,float r,Color c,float alpha) {
    DrawCircleGradient(int(p.x),int(p.y),r*2.5f,Fade(c,alpha*.55f),Fade(c,0));
    for (auto extent:{Vector2{r,0},Vector2{0,r*1.42f}})
        DrawLineEx(p-extent,p+extent,1.8f,Fade(c,alpha));
    DrawCircleV(p,2,Fade(WHITE,alpha));
}

inline void salute(float t,Color c) {
    for (float side:{-1.f,1.f}) {
        for (int i=0;i<3;i++) {
            const float f=fract(t*.47f+i*.3333f);
            const float x=495+side*(218+f*231), y=253-f*118;
            const float power=std::sin(f*PI);
            for (int j=0;j<3;j++) {
                Vector2 start{x-side*16*j,y+45.f*j};
                DrawLineEx(start,start+Vector2{side*(107-12*j),-29},15-3*j,Fade(c,power*(.83f-.14f*j)));
            }
        }
        for (int i=0;i<32;i++) {
            const float f=fract(t*(.37f+.37f*hash(42+i))+hash(53+i));
            const float x=495+side*(80+hash(66+i)*306+f*132);
            const float a=std::sin(PI*f);
            Vector2 p{x,725-690*f};
            DrawLineEx(p,p+Vector2{-side*9,24},1+hash(i)*2,Fade(c,.66f*a));
            if (i%6==0) glint(p,7,c,a);
        }
    }
}

inline void fireworks(float t,Color c) {
    constexpr Vector2 centres[]={{176,287},{785,154},{816,430},{419,193},{129,478}};
    for (int i=0;i<5;i++) {
        const float f=fract(.35f*t+.21f*i+.08f);
        const auto centre=centres[i];
        if (f>.77f) {
            float rise=(f-.77f)/.23f;
            Vector2 p=centre+Vector2{0,550*(1-rise)};
            DrawLineEx(p,p+Vector2{0,74},2,Fade(c,.8f));
            glint(p,7,c,rise);
            continue;
        }
        const float extent=1-std::exp(-6*f);
        const float light=1-f/.77f;
        DrawCircleGradient(int(centre.x),int(centre.y),157,Fade(c,.55f*std::exp(-10*f)),Fade(c,0));
        for (int j=0;j<54;j++) {
            const float a=j*2.4f+i;
            const float r=(92+hash(j+68*i)*109)*(i==3?.8f:1.f);
            const float gravity=220*f*f;
            const auto p=centre+polar(a,r*extent)+Vector2{0,gravity};
            const auto tail=centre+polar(a,r*(extent-.19f*light))+Vector2{0,gravity-16*f};
            DrawLineEx(tail,p,2.7f,Fade(c,light));
            DrawCircleV(p,1.64f,Fade(j%5?c:WHITE,light));
            if (j%7==0) glint(p,5,c,light);
        }
    }
}

inline void crown(float t,Color c) {
    const Vector2 centre{495,382};
    DrawCircleGradient(495,382,468,Fade(c,.4f),Fade(c,0));
    for (int i=0;i<120;i++) {
        const float a=i*PI/60+.065f*t;
        const float power=.70f+.30f*std::sin(7*a+1.3f*t);
        const float r=248+5*std::sin(8*a+t);
        const float length=i%10==0?93:(i%5?18:36);
        DrawLineEx(centre+polar(a,r),centre+polar(a,r+length*power),i%5?1.6f:4,Fade(c,.7f*power));
        if (i%10==0) glint(centre+polar(a,r+length*power+9),9,c,power);
    }
    for (int i=0;i<12;i++) {
        float angle=i*30.f+t*3.72f;
        DrawRing(centre,235,239,angle,angle+26,16,Fade(c,.77f));
        DrawRing(centre,226,227,angle,angle+30,18,Fade(c,.55f));
    }
}

inline void rift(float t,Color c) {
    const Vector2 centre{495,369};
    DrawCircleGradient(495,369,482,Fade(c,.26f),Fade(c,0));
    for (int n=0;n<3;n++) {
        const float f=fract(.58f*t+n/3.f);
        const float r=85+352*f;
        Vector2 last{};
        for (int i=0;i<=112;++i) {
            const float a=i*PI/56;
            const float pulse=std::sin(6*a-3*t+n)+.6f*std::sin(13*a+2*t-n);
            const auto p=centre+polar(a,r+pulse*17+hash(i%112)*14);
            if (i) {
                DrawLineEx(last,p,14,Fade(c,.14f*(1-f)));
                DrawLineEx(last,p,4,Fade(c,.85f*(1-f)));
                DrawLineEx(last,p,1.6f,Fade(WHITE,.58f*(1-f)));
            }
            if (i%11==2) glint(p,9,c,1-f);
            last=p;
        }
    }
    for (int i=0;i<160;i++) {
        const float f=fract(.84f*t+hash(i));
        const float a=2*PI*hash(i+321);
        const float r=160+360*f;
        DrawLineEx(centre+polar(a,r),centre+polar(a,r+42*f),i%3+1,Fade(c,.7f*std::sin(f*PI)));
    }
}

inline void victoryTitle(Font font,const char* name,Color tone) {
    DrawRectangleGradientV(0,539,990,231,Fade(flyby::ink,0),Fade(flyby::ink,.86f));
    DrawRectangleGradientV(0,770,990,130,Fade(flyby::ink,.86f),Fade(flyby::ink,0));
    auto centre=[&](const char* value,float y,float size,float spacing,Color tint) {
        size*=std::min(1.f,808.f/std::max(1.f,MeasureTextEx(font,value,size,spacing).x));
        const float width=MeasureTextEx(font,value,size,spacing).x;
        DrawTextEx(font,value,{std::round(495-width*.5f),y},size,spacing,tint);
    };
    const auto accent=ColorLerp(tone,WHITE,.18f);
    for (int i=0;i<3;i++) for (float s:{-1.f,1.f}) {
        Vector2 p{495+s*221,646.f+i*11};
        DrawLineEx(p,p+Vector2{s*(108-i*24),-8},6-i,Fade(accent,1-.22f*i));
    }
    centre("VICTORY",620,69,8,ColorLerp(tone,WHITE,.80f));
    centre(name,710,27,1.75f,accent);
}
inline void celebration(const Paint& paint,float t) {
    if (paint.victory==victoryCount-1) return;
    const auto tone=ColorLerp(paint.victoryColor,WHITE,.08f);
    BeginBlendMode(BLEND_ADDITIVE);
    switch (paint.victory) {
        case 0: salute(t,tone); break;
        case 1: fireworks(t,tone); break;
        case 2: crown(t,tone); break;
        case 3: rift(t,tone); break;
    }
    EndBlendMode();
}

// Both the workshop and launch pass a rigid transform. Rotate the camera
// directions back into hull space so the glow follows the bank of the ship.
inline void drawWake(const flyby::Hull& hull,const Paint& paint,float t,
                     const Camera3D& camera,Matrix placement,bool victory) {
    const auto eye=Vector3Normalize(camera.position-camera.target);
    const auto right=Vector3Normalize(Vector3CrossProduct(camera.up,eye));
    const auto up=Vector3CrossProduct(eye,right);
    const auto undo=MatrixTranspose(placement);
    const Wake wake{Vector3Transform(right,undo),Vector3Transform(up,undo),Vector3Transform(eye,undo),t};
    rlDrawRenderBatchActive();
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(placement));
    rlBegin(RL_QUADS);
    for (int i=0;i<hull.engineCount;i++) {
        const auto p=hull.engine(i);
        const float size=flyby::sockets[hull.shipId].radius*hull.fitting.m0;
        if (!victory) wake.trail(p,paint.trail,paint.trailColor,i);
        wake.jet(p,size,victory?0:paint.exhaust,engineColor(paint),i*1.78f);
    }
    rlEnd();
    rlPopMatrix();
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthMask();
    EndBlendMode();
}

} // namespace fx

inline void drawEffects(Renderer& hull,const Paint& paint,Font font,const std::string& nickname,
                        bool victory,float elapsed,Camera3D inspection) {
    const float t=elapsed;
    flyby::sky(victory,t);
    if (victory) fx::celebration(paint,t);
    const float bank=.043f*std::sin(t*1.66f);
    const auto eye=Vector3Normalize(inspection.position);
    const auto right=Vector3Normalize(Vector3CrossProduct(inspection.up,eye));
    const auto up=Vector3CrossProduct(eye,right);
    inspection.fovy*=900.f/(victory?602:611);
    // Bias the ship away from its own plume, leaving room for the wake at any angle.
    const float x=495-(victory?0:153)*right.z;
    const float y=(victory?364:430)+9*std::sin(t*1.17f)+(victory?0:146)*up.z;
    const auto shift=(right*(x-720)+up*(450-y))*(inspection.fovy/900);
    const auto placement=MatrixMultiply(MatrixRotateZ(bank),MatrixTranslate(shift.x,shift.y,shift.z));
    BeginMode3D(inspection);
    hull.draw(paint,t,inspection.position,placement);
    fx::drawWake(hull,paint,t,inspection,placement,victory);
    EndMode3D();
    if (victory) fx::victoryTitle(font,nickname.empty()?ships[hull.shipId].name:nickname.c_str(),
                                  ColorLerp(paint.victoryColor,WHITE,.08f));
}
inline void unloadEffects() { lowOrbit::unload(); }
} // namespace cosmox
