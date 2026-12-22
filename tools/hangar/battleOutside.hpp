#pragma once
#include "debrisField.hpp"
#include "campaignFaction.hpp"

namespace hangarPreview::battle {
// Bake the dust lanes once. Parallax comes from the depth of the star field,
// capital ships, passing fighters and wreckage beyond the open airlock.
inline Texture2D dustLanes() {
    constexpr int width=1024,height=448;
    Image image=GenImagePerlinNoise(width,height,115,283,8.f);
    if(!image.data)return {};
    ImageFormat(&image,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    auto* pixels=static_cast<Color*>(image.data);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x) {
        auto& pixel=pixels[y*width+x];
        const float u=x/float(width)-.5f,v=y/float(height)-.5f;
        const float dust=pixel.r/255.f;
        const float curve=3.9f*(v+.57f*u+.075f*sinf(12*u)+.3f*(dust-.52f));
        const float band=expf(-curve*curve)*std::clamp(2.1f*dust-.44f,.06f,1.f);
        const float cold=expf(-19*(u+.16f)*(u+.16f));
        const float warm=expf(-68*(u-.15f)*(u-.15f));
        const Color tint=ColorLerp(ColorLerp({62,61,115,255},{50,132,173,255},cold),
                                   {182,87,63,255},warm);
        pixel=ColorLerp({5,10,26,255},tint,.034f+band*.54f);
    }
    auto texture=LoadTextureFromImage(image);
    UnloadImage(image);
    return texture;
}

inline void stars(float time) {
    unsigned seed=11283;
    auto random=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)/16777216.f;};
    rlSetTexture(rlGetTextureIdDefault());
    rlBegin(RL_QUADS);
    for(int i=0;i<1150;++i) {
        const float x=128*random()-64,y=46*random()-28;
        const float z=-93+8*random(),r=.022f+.047f*random();
        const Color c=ColorLerp({52,73,101,255},{217,240,255,255},
                                .17f+.51f*random()+.16f*sinf(1.8f*time+31*x));
        bay::vertex(x-r,y+r,z,c); bay::vertex(x-r,y-r,z,c);
        bay::vertex(x+r,y-r,z,c); bay::vertex(x+r,y+r,z,c);
    }
    rlEnd();
}

// Intercept the moving target at the end of the bolt's flight.
inline void shot(Vector3 start,Vector3 end,float age,float travel,Color tint,float size) {
    if(age<0 || age>travel+.52f)return;
    if(age<travel) {
        const float u=age/travel;
        const Vector3 tip=Vector3Lerp(start,end,u);
        const Vector3 tail=Vector3Lerp(start,end,std::max(0.f,u-.16f));
        const auto axis=(tip-tail)*.5f;
        const auto across=Vector3Normalize(Vector3{-axis.y,axis.x,0})*size;
        crew::glow(tip-axis,axis,across*.16f,Fade(tint,.6f));
        crew::glow(tip-axis,axis,across*.063f,ColorLerp(tint,WHITE,.52f));
        if(age<.10f)flare(start,.84f*size,tint,1-age*10);
    } else {
        const float f=(age-travel)/.52f;
        flare(end,size*(1.1f+f*1.8f),fire,(1-f)*(1-f));
        for(int i=0;i<10;++i) {
            const Vector3 v={cosf(i*2.4f),sinf(i*2.4f),.08f};
            const Vector3 p=end+v*(size*(1.4f+.5f*(i%3))*f);
            crew::glow(p,v*(.21f*size),Vector3{-v.y,v.x,0}*(.054f*size),Fade({255,173,88,255},1-f));
        }
    }
}

// A fighter that takes the last hit breaks up along its flight path.
inline void breakup(Vector3 impact,Vector3 velocity,float age) {
    if(age>1.6f)return;
    const float fade=1-age/1.6f;
    const auto centre=impact+velocity*age;
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    flare(impact+velocity*(age*.4f),2.6f+age,fire,expf(-5*age));
    for(int j=0;j<18;++j) {
        const float a=j*2.4f;
        const Vector3 v={cosf(a),sinf(a),.33f*cosf(3*a)};
        const Vector3 piece=centre+v*((1.9f+.83f*(j%6))*age);
        crew::glow(piece,v*.34f,Vector3{-v.y,v.x,0}*.084f,Fade({255,168,73,255},fade*fade));
    }
    EndBlendMode();
    rlEnableDepthMask();
}

struct Exterior {
    Texture2D dust{},relay{},foundry{};
    DebrisField debris;
    bool active=false;

    void load() {
        if(active)return;
        active=true;
        dust=dustLanes();
        relay=LoadTexture("texture/backgrounds/relay-carrier.png");
        foundry=LoadTexture("texture/backgrounds/foundry-carrier.png");
        for(auto texture:{dust,relay,foundry})if(texture.id)SetTextureFilter(texture,TEXTURE_FILTER_BILINEAR);
        debris.load();
    }
    void unload() {
        for(auto texture:{dust,relay,foundry})if(texture.id)UnloadTexture(texture);
        if(debris.shader.id)UnloadShader(debris.shader);
        *this={};
    }

    void broadside(float time) const {
        const Vector3 a={-6.9f+1.7f*sinf(time*.086f),-8.1f+.73f*sinf(time*.15f),-74};
        const Vector3 b={8.4f+1.4f*cosf(time*.092f),-1.3f+.86f*cosf(time*.17f),-77};
        const auto carrier=[](Texture2D texture,Vector3 p,float direction,Color tint) {
            Vector3 bow={3.96f*direction,.46f*direction,0},up={-.12f*direction,1.13f*direction,0};
            bay::panel(texture,p-bow+up,p-bow-up,p+bow-up,p+bow+up,tint);
        };
        // The far carriers use the same silhouettes as the battle behind a run.
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        carrier(relay,a,1,{200,222,255,255});
        carrier(foundry,b,-1,{188,171,186,255});
        BeginBlendMode(BLEND_ADDITIVE);
        for(float s:{-1.f,1.f}) {
            flare(a+Vector3{-3.79f,-.46f+s*.63f,.1f},.81f,ion,.68f);
            flare(b+Vector3{3.73f,.43f+s*.42f,.1f},.77f,fire,.73f);
        }
        for(int i=0;i<3;++i) {
            float age=fmodf(time+1.2f,4.83f)-i*.19f;
            shot(a+Vector3{2.6f,.46f,.1f},b+Vector3{-1.8f+i*.87f,.25f-i*.33f,.1f},age,.88f,ion,1.27f);
            age=fmodf(time+.36f,5.92f)-i*.25f;
            shot(b+Vector3{-2.2f,-.14f,.1f},a+Vector3{1.6f-i*1.3f,i*.26f-.21f,.1f},age,1.12f,fire,1.35f);
        }
        EndBlendMode();
        rlEnableDepthMask();
    }

    void pursuit(const Model* models,float time,int lane) const {
        const float sign=lane?-1.f:1.f;
        const float period=lane?10.3f:8.4f;
        const float elapsed=time+(lane?9.7f:3.2f);
        const float t=fmodf(elapsed,period)-period*.5f;
        const float speed=lane?13.4f:11.8f;
        const auto path=[&](float age,int chase) {
            const float u=age-.57f*chase;
            return Vector3{sign*speed*u,(lane?-.84f:-4.45f)+1.65f*sinf(u*1.49f)+u*.61f+.45f*chase,
                           (lane?-54.f:-41.f)+3.8f*sinf(.81f*u)+1.12f*chase};
        };
        constexpr float lastVolley=-.14f,interval=.17f,flight=.23f;
        constexpr float hit=lastVolley+2*interval+flight;
        const bool destroyed=int(elapsed/period)%2==0;
        const int hulls[]={campaign::kestrel.id,campaign::blackDraft.id};
        const Color lights[]={ion,fire};
        for(int i=0;i<2;++i) {
            if(!i && destroyed && t>=hit) {
                const auto p=path(hit,0);
                breakup(p,(path(hit+.01f,0)-p)*100.f,t-hit);
                continue;
            }
            const int side=(lane+i)%2;
            const Vector3 p=path(t,i),dir=Vector3Normalize(path(t+.02f,i)-p);
            const float bank=.36f+.61f*cosf(t*1.97f-i);
            Model fighter=models[hulls[side]];
            const auto face=QuaternionFromVector3ToVector3({0,0,-1},dir);
            fighter.transform=MatrixMultiply(MatrixRotateZ(bank),QuaternionToMatrix(face));
            DrawModel(fighter,p,.205f,{176,201,222,255});
            BeginBlendMode(BLEND_ADDITIVE);
            rlDisableDepthMask();
            const Vector3 engine=p-dir*.54f;
            flare(engine,.68f,lights[side],.95f);
            crew::glow(engine-dir*1.12f,dir*1.25f,{0,sign*.10f,0},Fade(lights[side],.68f));
            if(i)for(float volley:{-1.05f,lastVolley})for(int j=0;j<3;++j) {
                const float fireAt=volley+j*interval;
                shot(path(fireAt,1),path(fireAt+flight,0),t-fireAt,flight,lights[side],.79f);
            }
            EndBlendMode();
            rlEnableDepthMask();
        }
    }

    void draw(const Model* models,float time) const {
        bay::panel(dust,{-68,23,-96},{-68,-36,-96},{68,-36,-96},{68,23,-96},WHITE);
        stars(time);
        broadside(time);
        for(int lane=0;lane<2;++lane)pursuit(models,time,lane);
        for(int i=0;i<3;++i)debris.draw(i,time);
    }
};
} // namespace hangarPreview::battle
