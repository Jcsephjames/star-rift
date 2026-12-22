#pragma once
#include "../fleetBay.hpp"

namespace hangarPreview::studies::port {
// The city is built entirely in world space. The near roofs pass the distant
// towers as the camera tracks to the next pad.
inline void rectangle(float x,float y,float z,float w,float h,Color bottom,Color top) {
    bay::vertex(x,y,z,bottom);
    bay::vertex(x+w,y,z,bottom);
    bay::vertex(x+w,y+h,z,top);
    bay::vertex(x,y+h,z,top);
}
inline void wash(float x,float y,float z,float w,float h,Color tint) {
    crew::glow({x,y,z},{w,0,0},{0,h,0},tint);
}
inline void sunset(float time) {
    struct Stop {float y; Color c;};
    constexpr Stop sky[]={{-48,{121,51,93,255}},{-12,{255,155,88,255}},
        {-5,{255,182,102,255}},{.1f,{249,110,92,255}},
        {6.8f,{150,62,108,255}},{14,{49,38,81,255}},{36,{20,24,57,255}}};
    rlBegin(RL_QUADS);
    for(int j=1;j<int(std::size(sky));j++)
        rectangle(-140,sky[j-1].y,-72,280,sky[j].y-sky[j-1].y,sky[j-1].c,sky[j].c);
    rlEnd();
    constexpr float sunX=12.5f,sunY=-.80f;
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    wash(sunX,sunY,-70,19,19,{255,119,43,105});
    wash(sunX,sunY,-70,9,9,{255,153,70,140});
    EndBlendMode();
    rlEnableDepthMask();
    rlBegin(RL_QUADS);
    for(int j=0;j<100;++j) {
        const float a=-1+j*.02f,b=a+.02f;
        const float left=sqrtf(fmaxf(0,1-a*a))*4.82f,right=sqrtf(fmaxf(0,1-b*b))*4.82f;
        auto tint=[](float f){return ColorLerp({255,184,87,255},{255,252,198,255},.5f+.5f*f);};
        bay::vertex(sunX-left,sunY+a*4.82f,-69,tint(a));
        bay::vertex(sunX+left,sunY+a*4.82f,-69,tint(a));
        bay::vertex(sunX+right,sunY+b*4.82f,-69,tint(b));
        bay::vertex(sunX-right,sunY+b*4.82f,-69,tint(b));
    }
    uint32_t seed=4891;
    auto rnd=[&]() { seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.f; };
    for(int i=0;i<36;i++){
        const float y=rnd()*18-9;
        const float x=fmodf(rnd()*150+time*.26f,150)-75;
        const auto c=Color{255,220,143,(unsigned char)(14+47*rnd())};
        rectangle(x,y,-66,.8f+8*rnd(),.017f+.09f*rnd(),c,c);
    }
    // Four depths of architecture, fading into the dusty atmosphere.
    constexpr Color dark[]={{181,80,98,255},{132,57,86,255},{69,43,74,255},{28,32,55,255}};
    constexpr float depth[]={-63,-50,-36,-24};
    for(int layer=0;layer<4;layer++) {
        const float z=depth[layer];
        const float span=(10-z)*1.30f;
        for(float x=-span;x<span;) {
            const float width=.7f+2.0f*rnd(),distance=fabsf(x)/(10-z);
            float roof=-7.95f+1.32f*layer+rnd()*4.6f+distance*5.4f;
            if(rnd()<.14f)roof+=3.5f*rnd();
            if(layer==3)roof-=2.5f;
            if(layer>0 && x>0 && x/(10-z)<.26f)roof-=1.1f;
            const Color c=ColorLerp(dark[layer],{241,137,106,255},.072f*rnd());
            const Color cap=ColorLerp(c,{255,148,86,255},.38f);
            const Color shadow=ColorLerp(c,{19,22,43,255},.15f);
            rectangle(x,-26,z,width,26+roof,shadow,c);
            rectangle(x+.04f,roof-.06f,z+.03f,width-.08f,.055f,cap,cap);
            if(rnd()<.63f) {
                const float h=.14f+.36f*rnd();
                rectangle(x+width*.20f,roof,z,width*.6f,h,c,c);
                if(rnd()<.31f) {
                    const float mast=.28f+1.25f*rnd();
                    rectangle(x+width*.45f,roof+h,z,.048f,mast,c,c);
                    if(sinf(3*time+x)>-.2f)rectangle(x+width*.45f-.012f,roof+h+mast,z,.076f,.08f,gold,gold);
                }
            }
            if(layer>=2) {
                const float dx=width/6;
                for(int a=0;a<5;a++) for(int b=1;b<10;b++) {
                    if(rnd()>.31f)continue;
                    const Color light=ColorLerp(c,b%5?Color{255,175,98,255}:fleetBay::ice,.32f+.57f*rnd());
                    rectangle(x+.12f+dx*a,roof-b*.25f,z+.05f,dx*.49f,.070f,light,light);
                }
            }
            x+=width+.045f+rnd()*.16f;
        }
    }
    rlEnd();
}
inline void tower(float x,float y,float z,float w,float time) {
    constexpr Color dusk{38,37,62,255},edge{57,49,71,255},light{253,156,81,255};
    DrawCube({x,y-8,z},w,16,w*.65f,dusk);
    for(float side:{-1.f,1.f}) {
        DrawCube({x+side*w*.4f,y-4,z+.22f*w},w*.22f,9,w*.31f,edge);
        DrawCube({x+side*w*.40f,y-1.2f,z+.39f*w},w*.036f,2.95f,.05f,light);
    }
    for(int i=0;i<12;i++){
        DrawCube({x,y-.24f-i*.48f,z+w*.34f},w*.55f,.17f,.08f,edge);
        if(i%3==0)DrawCube({x,y-.24f-i*.48f,z+w*.37f},w*.47f,.055f,.06f,light);
    }
    DrawCube({x,y+.3f,z},w*.67f,.64f,w*.51f,dusk);
    DrawCube({x,y+.66f,z},.76f*w,.07f,w*.55f,light);
    DrawCylinder({x,y+.7f,z},.02f,.066f,1.62f,6,dusk);
    if(sinf(3*time+x)>.0f)DrawSphereEx({x,y+2.36f,z},.062f,4,6,light);
}
inline void draw(float time,float growth,Texture floor) {
    sunset(time);
    tower(-8.55f,2.07f,-19.3f,1.91f,time);
    tower(-10.73f,.30f,-20.4f,1.6f,time);
    tower(11.02f,1.33f,-18.9f,2.32f,time);
    // A backlit freight rail beyond the apron, with its cars below the flight path.
    constexpr Color frame{28,33,53,255}, trim{67,65,79,255}, light{255,164,84,255};
    DrawCube({0,-.56f,-12},43,.26f,.41f,frame);
    for(int x=-16;x<=16;x+=4)DrawCube({float(x),-4.2f,-12},.39f,7.36f,.34f,frame);
    if(growth>.25f) {
        const float x=fmodf(time*2.17f+11,43)-21;
        for(int i=0;i<4;i++){
            const float p=x+i*1.92f;
            DrawCube({p,-.16f,-12},1.85f,.43f,.44f,trim);
            DrawCube({p,.06f,-12},1.82f,.065f,.43f,frame);
            for(int j=0;j<5;++j) DrawCube({p-.68f+.34f*j,-.116f,-11.765f},.26f,.116f,.02f,light);
        }
    }
    bay::floor(time,light,floor);
    for(float side:{-1.f,1.f}){
        const float x=side*6.19f;
        DrawCube({x,2.88f,-6.35f},.50f,6,.88f,frame);
        DrawCube({x,2.63f,-5.89f},.24f,5.1f,.08f,trim);
        DrawCube({x-side*.19f,2.53f,-5.84f},.046f,4.6f,.055f,light);
        DrawCube({side*10.1f,1.05f,-6.52f},7.4f,2.1f,.57f,frame);
        for(int i=0;i<7;i++){
            DrawCube({x+side*(i+.62f),2.08f,-6.18f},.77f,.042f,.05f,light);
            DrawCube({x+side*(i+.65f),1.56f,-6.18f},.83f,.65f,.06f,trim);
        }
        fusion::rig::beam({x,2.56f,-6.35f},{x-side*2.2f,4.95f,-6.35f},.35f,.6f,frame);
        fusion::rig::beam({x,2.73f,-6.02f},{x-side*2.f,4.94f,-6.02f},.052f,.06f,light);
        for(int j=0;j<4;++j){
            float z=-5.2f+j*2.51f;
            DrawCube({side*8.15f,2.1f,z},.31f,4.18f,.36f,frame);
            DrawCube({side*7.98f,2.33f,z},.038f,2.26f,.10f,light);
        }
        DrawCube({side*8.26f,3.2f,-1.6f},1.46f,.31f,10,frame);
        for(int j=0;j<9;j++){
            const float z=-7.2f+.85f*j;
            DrawCube({side*5.68f,.05f,z},.092f,.06f,.35f,light);
        }
    }
    DrawCube({0,5.25f,-6.55f},22,1.43f,1.09f,frame);
    for(int i=-4;i<=4;i++) {
        DrawCube({i*1.25f,4.66f,-5.99f},.85f,.072f,.11f,light);
        fleetBay::lamp({i*1.25f,4.65f,-5.89f},light,1,.43f);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    for (float side:{-1.f,1.f}) {
        crew::glow({side*3.5f,.075f,-4.7f},{2.9f,0,0},{0,0,-3.f},{255,95,36,76});
        crew::glow({side*4.38f,.069f,.4f},{.72f,0,0},{0,0,-4.8f},{252,113,55,42});
    }
    EndBlendMode();
    rlEnableDepthMask();
}
} // namespace hangarPreview::studies::port
