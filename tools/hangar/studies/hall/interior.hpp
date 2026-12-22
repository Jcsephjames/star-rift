#pragma once
#include "../../deckScene.hpp"

namespace passage {
using namespace hangarPreview;
using fusion::rig::beam;
using fusion::rig::box;
using fusion::rig::drum;
using fusion::rig::arc;
using fusion::rig::X;
using fusion::rig::Y;
using fusion::rig::Z;

constexpr Color deep{12,24,35,255}, hull{37,55,67,255}, panel{56,76,88,255}, trim{92,115,128,255};
constexpr Color orange{249,136,65,255}, ice{149,231,246,255}, cream{249,224,178,255};
constexpr Color red{160,54,47,255}, brass{191,125,61,255}, burgundy{95,46,52,255};
constexpr float level=fleetBay::stairs::level;
enum Stop { Lounge, Bosses, Recorder, Stops };
struct Bay {
    const char* name;
    Color light;
    float x,z,angle,width,height,display,depth;
    Vector3 normal() const {return {sinf(angle*DEG2RAD),0,cosf(angle*DEG2RAD)};}
    Vector3 world(float across,float up,float forward) const {
        auto n=normal();
        return Vector3{x,level+up,z}+n*forward+Vector3{n.z,0,-n.x}*across;
    }
    Vector3 centre() const {return world(0,height,depth);}
    void enter() const {rlPushMatrix();rlTranslatef(x,level,z);rlRotatef(angle,0,1,0);}
};
// Both walls flare out towards the ladder well. Each booth faces a person
// approaching from the centre aisle, rather than a fixed camera.
constexpr Bay rooms[]={
    {"JUKEBOX",{255,152,88,255},-3.22f,11.43f,56,2.98f,1.24f,1.01f,.09f},
    {"BOSS MUSEUM",gold,3.22f,11.43f,-56,2.98f,1.68f,1.68f,-.42f},
    {"BLACK BOX",ice,-2.15f,8.12f,63,2.17f,1.40f,1.60f,.01f}
};

// The deck uses baked colours. Light the immediate-mode hall fittings locally
// with the same palette and let the warm booth lamps spill across the floor.
constexpr auto hallVS=R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 p;
out vec2 uv;
out vec4 tint;
void main(){
    p=vertexPosition;
    uv=vertexTexCoord;
    tint=vertexColor;
    gl_Position=mvp*vec4(p,1.);
})";
constexpr auto hallFS=R"(#version 330
in vec3 p;
in vec2 uv;
in vec4 tint;
uniform sampler2D texture0;
out vec4 finalColor;
float pool(vec3 d,vec3 scale){ d*=scale; return exp(-dot(d,d)); }
void main(){
    vec4 c=texture(texture0,uv)*tint;
    vec3 n=normalize(cross(dFdx(p),dFdy(p)));
    float lamp=smoothstep(.63,.91,max(max(c.r,c.g),c.b));
    vec3 light=vec3(.39,.48,.58)+max(dot(n,vec3(-.33,.76,.5)),0.)*vec3(.65,.62,.56);
    light+=vec3(.25,.46,.53)*max(dot(n,vec3(.42,.4,-.8)),0.);
    float warm=pool(p-vec3(-3.,1.9,11.42),vec3(.6,.54,.52));
    float gold=pool(p-vec3(3.1,2.7,11.42),vec3(.67,.62,.6));
    float cool=pool(p-vec3(-2.2,2.1,8.15),vec3(.68,.63,.61));
    float aisle=pool(p-vec3(0.,.8,7.65),vec3(.72,.78,.47));
    light+=vec3(1.65,.53,.13)*warm+vec3(.89,.42,.09)*gold;
    light+=vec3(.04,.60,.82)*(cool+aisle);
    float led=exp(-24.*pow(abs(p.x)-1.18,2.))*exp(-6.*abs(p.y-.76));
    vec3 bounce=vec3(.11,.032,.008)*warm+vec3(.015,.065,.10)*cool+vec3(.02,.15,.14)*led;
    c.rgb=mix(c.rgb*light+bounce,c.rgb,lamp);
    finalColor=c;
})";

inline void halo(Vector3 p,Vector3 u,Vector3 v,Color c,float a) {
    BeginBlendMode(BLEND_ADDITIVE); rlDisableDepthMask();
    crew::glow(p,u,v,Fade(c,a));
    EndBlendMode(); rlEnableDepthMask();
}
inline void picture(Texture t,Vector3 pos,float w,float h) {
    rlPushMatrix();rlTranslatef(pos.x,pos.y,pos.z);screen(t,w,h);rlPopMatrix();
}
inline void band(Vector3 p,float r,float w,Color c,float sweep=PI*2) {
    arc(p,r,w,.024f,c,0,sweep,X,Y);
}
inline void disc(Vector3 p,float r,float depth,Color c) {
    DrawCylinderEx(p-Z*depth,p,r,r,36,c);
}
inline void shade(Vector3 at,float w,float d) {
    for(int i=0;i<3;i++)DrawCube(at+Y*(.006f+i*.002f),w*(1+.12f*i),.003f,d*(1+.12f*i),Fade(BLACK,.20f));
}
inline void arch(float z,float radius,float top,float size,float glow) {
    const float bevel=radius*.23f;
    for(float s:{-1.f,1.f}) {
        Vector3 foot{s*radius,0,z},corner{s*radius,top-bevel,z},cap{s*(radius-bevel),top,z};
        for(auto pair:{std::pair{foot,corner},std::pair{corner,cap}}) {
            const auto a=pair.first,b=pair.second;
            beam(a,b,size,size,deep);
            beam(a+Z*(size*.42f),b+Z*(size*.42f),size*.81f,size*.42f,panel);
            auto lift=Z*(size*.655f);
            beam(Vector3Lerp(a,b,.12f)+lift,Vector3Lerp(a,b,.88f)+lift,.026f,.026f,
                 ColorLerp(trim,ice,glow));
        }
        box(foot+Y*.21f,size*1.47f,.47f,size*1.55f,hull);
        DrawCube(foot+Vector3{0,.38f,size*.79f},size,.045f,.028f,orange);
    }
    box({0,top,z},(radius-bevel)*2+.14f,size,size,deep);
    box({0,top,z+size*.43f},(radius-bevel)*2,size*.65f,size*.38f,panel);
    for(int i=-2;i<=2;i++) {
        Vector3 p{i*(radius-bevel)*.39f,top-.024f,z+size*.64f};
        DrawCube(p,radius*.236f,.028f,.025f,ice);
        halo(p+Z*.02f,X*(radius*.27f),Y*.15f,ice,.18f);
    }
}

inline void corridor(Texture floor,float t) {
    // Wide observation window. The hangar, its crew and the pilot's ship
    // continue to move on the far side throughout the camera move.
    DrawCube({0,-.18f,13.35f},13,.345f,13.3f,deep);
    for(int x=-3;x<=2;x++)for(int j=0;j<7;j++) {
        const float l=x*2.36f,z=6.72f+j*2.f;
        bay::panel(floor,{l,0,z},{l,0,z+2},{l+2.36f,0,z+2},{l+2.36f,0,z},{185,201,212,255});
    }
    for(int j=0;j<10;j++) {
        float z=7.38f+j*1.27f;
        DrawCube({0,.006f,z},2.12f,.009f,1.245f,j%2?hull:Color{40,59,71,255});
        for(float s:{-1.f,1.f}) {
            DrawCube({s*.964f,.012f,z},.015f,.007f,1.21f,trim);
            for(float d:{-.48f,.48f})DrawCylinder({s*.88f,.016f,z+d},.022f,.022f,.009f,8,deep);
            DrawCube({s*1.18f,.018f,z},.196f,.025f,1.28f,deep);
            DrawCube({s*1.18f,.031f,z},.044f,.011f,1.05f,j%3==1?ice:trim);
            for(int k=0;k<10;k++)DrawCube({s*1.41f,.013f,z-.56f+k*.125f},.20f,.015f,.081f,deep);
            DrawCube({s*1.59f,.011f,z},.031f,.014f,1.24f,brass);
            if(j==1||j==5)for(int k=0;k<3;k++) {
                rlPushMatrix();rlTranslatef(s*.135f,.018f,z+k*.23f-.22f);rlRotatef(-s*29,0,1,0);
                DrawCube({},.32f,.008f,.06f,k==0?mint:trim);rlPopMatrix();
            }
        }
    }

    DrawCube({0,3.68f,13.35f},14,.17f,13.4f,hull);
    for(int j=0;j<9;j++) {
        const float z=7.32f+j*1.56f;
        DrawCube({0,3.56f,z},2.81f,.06f,1.52f,panel);
        DrawCube({0,3.51f,z},1.55f,.06f,.76f,deep);
        for(int i=0;i<8;i++)
            DrawCube({0,3.47f,z-.32f+i*.091f},1.28f,.03f,.045f,i%4==1?trim:hull);
        for(float s:{-1.f,1.f}) {
            DrawCube({s*1.15f,3.48f,z},.28f,.16f,1.55f,deep);
            DrawCube({s*1.15f,3.39f,z},.088f,.03f,1.23f,ice);
            for(int i=0;i<3;i++) {
                Vector3 p{s*(1.55f+i*.178f),3.42f,z};
                DrawCylinderEx(p-Z*.78f,p+Z*.78f,.066f,.066f,9,i==1?brass:trim);
                DrawCylinderEx(p-Z*.08f,p+Z*.08f,.083f,.083f,9,deep);
            }
        }
    }
    for(float s:{-1.f,1.f}) {
        DrawCube({s*4.36f,1.75f,6.68f},5.45f,4,.15f,hull);
        DrawCube({s*5.02f,1.75f,13.28f},.36f,4,13.22f,deep);
        DrawCube({s*3.85f,1.6f,9.52f},2.83f,3.75f,.27f,hull);
        for(float z:{9.22f,9.48f,9.74f,10.f}) {
            DrawCylinderEx({s*2.78f,.01f,z},{s*2.78f,3.64f,z},.10f,.10f,8,z<9.3?brass:trim);
        }
        for(float y:{.38f,2.39f,2.62f})DrawCube({s*2.78f,y,9.60f},.35f,.084f,1.26f,hull);
    }
    DrawCube({0,3.45f,6.69f},4,.59f,.16f,deep);
    // A flush crossing on the starboard side carries the landing into the aisle.
    constexpr float gate=fleetBay::stairs::gateX, gap=fleetBay::stairs::gateWidth;
    for(float side:{-1.f,1.f}) {
        const float edge=gate+side*gap*.5f;
        DrawCube({(side*1.835f+edge)*.5f,.099f,6.79f},1.835f-side*edge,.24f,.18f,hull);
        DrawCube({(side*1.70f+edge)*.5f,.227f,6.83f},1.70f-side*edge,.026f,.067f,ice);
    }
    DrawCube({gate,0,6.79f},gap,.026f,.18f,panel);
    DrawCube({gate,.015f,6.83f},gap,.006f,.045f,ice);
    arch(6.99f,1.68f,3.12f,.22f,.97f);
    arch(9.92f,2.36f,3.195f,.26f,.48f);
    arch(13.26f,4.24f,3.28f,.29f,.78f);

    // The fourth bay is a service lock, not an unimplemented menu entry.
    rlPushMatrix();rlTranslatef(2.15f,0,8.12f);rlRotatef(-63,0,1,0);
    DrawCube({0,1.70f,-.28f},2.38f,3.55f,.31f,hull);
    DrawCube({0,1.31f,-.077f},1.95f,2.6f,.1f,deep);
    for(float s:{-1.f,1.f}) {
        DrawCube({s*.43f,1.22f,-.01f},.83f,2.33f,.088f,panel);
        DrawCube({s*.62f,1.13f,.04f},.12f,2.08f,.085f,hull);
        for(int j=0;j<4;j++)DrawCube({s*.38f,.29f+.094f*j,.047f},.35f,.036f,.038f,deep);
        DrawCube({s*.96f,1.54f,.022f},.19f,3.13f,.26f,trim);
    }
    disc({0,1.50f,.12f},.527f,.08f,deep);
    disc({0,1.50f,.13f},.424f,.01f,{15,49,69,255});
    band({0,1.5f,.14f},.48f,.041f,trim);
    for(int j=0;j<8;j++) {
        const float a=PI*.25f*j;
        band({.48f*cosf(a),1.5f+.48f*sinf(a),.166f},.019f,.029f,deep);
    }
    for(float y:{1.38f,1.47f,1.56f})DrawCube({0,y,.157f},.76f,.018f,.015f,Color{51,105,125,255});
    DrawCube({0,2.59f,.05f},.57f,.052f,.09f,orange);
    DrawCube({.71f,1.28f,.134f},.26f,.45f,.10f,deep);
    DrawCube({.71f,1.32f,.196f},.18f,.17f,.042f,mint);
    rlPopMatrix();
    rlPushMatrix();rlTranslatef(1.70f,.012f,8.86f);rlScalef(1.38f,1.38f,1.38f);
    crew::engineer({},1.34f,0,0,crew::orange,.0f,{},false);rlPopMatrix();
    crew::drone({.99f+.18f*cosf(t*.5f),1.99f+.066f*cosf(t*2.5f),8.62f+.99f*sinf(t*.55f)},
                {1.83f,1,8},t,mint,false,{});
}

inline void makeSign(RenderTexture sign,int id) {
    const auto& r=rooms[id];
    const auto c=r.light;
    BeginTextureMode(sign);
    ClearBackground({10,23,32,255});
    int size=id==Bosses?75:84;
    const int left=428-ArcadeWidth(r.name,size)/2;
    DrawArcadeText(r.name,left,65-size/2,size,id==Lounge?cream:frost);
    const int x=left-80;
    if(id==Lounge) {
        DrawCircle(x-19,84,13,c);DrawCircle(x+17,76,13,c);
        DrawRectangle(x-11,38,8,47,c);DrawRectangle(x+25,29,8,48,c);
        DrawLineEx({float(x-11),41},{float(x+33),31},12,c);
    } else if(id==Bosses) {
        for(float s:{-1.f,1.f})for(int j=0;j<3;j++)
            DrawLineEx({x+s*30,57.f-j*12},{float(x),79.f-j*12},7,c);
        DrawPoly({float(x),91},4,11,0,c);
    } else {
        DrawRectangleLinesEx({x-38.f,34,76,60},7,c);
        DrawTriangle({x-11.f,47},{x-11.f,81},{x+18.f,64},c);
    }
    EndTextureMode();
    GenTextureMipmaps(&sign.texture);
    SetTextureFilter(sign.texture,TEXTURE_FILTER_TRILINEAR);
}

inline void entrance(int id,float hot) {
    const auto& r=rooms[id];
    float half=r.width*.5f;
    const Color edge=ColorLerp(r.light,WHITE,.66f*hot);
    DrawCube({0,1.69f,-1.16f},r.width+.31f,3.69f,.23f,deep);
    DrawCube({0,3.17f,-.51f},r.width+.15f,.94f,1.44f,hull);
    for(float side:{-1.f,1.f}) {
        float x=side*(half-.068f);
        DrawCube({x,1.76f,-.48f},.21f,3.59f,1.25f,deep);
        box({x,1.50f,.075f},.205f,3.01f,.24f,panel);
        DrawCube({x,1.36f,.201f},.088f,1.74f,.034f,deep);
        DrawCube({x,1.36f,.222f},.030f+.032f*hot,1.59f,.019f,edge);
        box({x,.224f,.13f},.228f,.44f,.29f,hull);
        box({x,2.49f,.134f},.26f,.25f,.29f,trim);
        for(int i=0;i<3;++i) DrawCube({x,2.32f+i*.068f,.287f},.13f,.031f,.022f,i==1?edge:deep);
        beam({x,2.23f,.154f},{x-side*.37f,2.63f,.154f},.17f,.19f,panel);
        if(hot>.01f)halo({x,1.40f,.236f},X*.24f,Y*1.31f,edge,.33f*hot);
    }
    box({0,2.72f,.082f},r.width,.52f,.30f,deep);
    box({0,2.725f,.22f},r.width-.30f,.452f,.12f,ColorLerp(trim,r.light,hot));
    DrawCube({0,2.458f,.203f},r.width-.52f,.044f,.05f,edge);
    DrawCube({0,.048f,.07f},r.width,.08f,.48f,panel);
    DrawCube({0,.077f,.32f},r.width-.36f,.035f,.04f,edge);
    for(int i=-5;i<=5;i++)DrawCube({i*.16f,3.09f,.25f},.106f,.16f,.045f,deep);
    halo({0,2.428f,.262f},X*half,Y*.22f,edge,.27f+hot*.28f);
    halo({0,.036f,.37f},X*half,Z*-.81f,r.light,.19f+hot*.22f);
}

inline void lounge(float t,bool playing) {
    for(int i=-6;i<=6;i++)DrawCube({i*.201f,1.26f,-.966f},.187f,2.48f,.12f,i%2?burgundy:Color{112,50,44,255});
    // Chrome and amber tubes run all the way round the record cabinet.
    disc({0,1.45f,.005f},.773f,.57f,{92,39,32,255});
    DrawCube({0,.761f,-.282f},1.546f,1.38f,.57f,red);
    for(float s:{-1.f,1.f}) {
        float x=s*.994f;
        box({x,.54f,-.827f},.54f,.83f,.223f,red);
        box({x,.296f,-.592f},.54f,.18f,.42f,burgundy);
        box({x,.173f,-.621f},.48f,.15f,.31f,deep);
        for(int i=0;i<3;i++)DrawCube({x,.54f+i*.132f,-.702f},.49f,.025f,.018f,burgundy);
        DrawCylinderEx({x,2.44f,-.39f},{x,1.81f,-.39f},.013f,.013f,8,brass);
        DrawCylinder({x,1.78f,-.39f},.076f,.152f,.154f,12,orange);
        drum({x,1.69f,-.39f},.123f,.034f,cream);
        halo({x,1.66f,-.35f},X*.30f,Y*.34f,gold,.35f);
    }
    for(int j=0;j<5;j++) {
        const Color cols[]={brass,cream,orange,red,gold};
        float radius=.777f-.045f*j;
        band({0,1.45f,.05f},radius,.046f,cols[j],PI);
        for(float s:{-1.f,1.f})DrawCube({s*(radius-.023f),.80f,.05f},.046f,1.31f,.034f,cols[j]);
    }
    disc({0,1.45f,.054f},.553f,.04f,deep);
    DrawCube({0,.864f,.037f},1.11f,1.23f,.058f,deep);
    for(int i=-7;i<=7;i++) {
        const float height=(.12f+.11f*cosf(i*.64f))*(playing?.72f+.28f*sinf(t*8+i):.63f);
        DrawCube({i*.052f,1.586f+height*.5f,.079f},.028f,height,.02f,i%3?gold:orange);
    }
    for(int i=-7;i<=7;i++)DrawCube({i*.064f,.575f,.086f},.026f,.46f,.04f,brass);
    for(int i=0;i<4;i++)DrawCube({0,.38f+.13f*i,.10f},.97f,.022f,.021f,cream);
    box({0,.88f,.131f},1.18f,.10f,.18f,red);
    for(int i=-5;i<=5;i++)DrawCube({i*.086f,.94f,.181f},.062f,.033f,.055f,i%2?cream:gold);
    box({0,.186f,.012f},1.62f,.202f,.47f,burgundy);
    box({0,.20f,.21f},1.49f,.032f,.1f,orange);
    halo({0,.105f,.33f},X*1.23f,Z*-.89f,orange,.32f);
    // A crew member can listen from beside the machine without covering it.
    rlPushMatrix();rlTranslatef(.99f,.09f,.165f);rlRotatef(-103,0,1,0);rlScalef(1.32f,1.32f,1.32f);
    crew::engineer({},.08f*sinf(t),0,0,mint,0,{},false);rlPopMatrix();
}

inline void gallery(float t) {
    DrawCube({0,1.63f,-.66f},2.55f,2.39f,.33f,hull);
    DrawCube({0,1.68f,-.496f},1.795f,1.06f,.14f,brass);
    for(float s:{-1.f,1.f}) {
        const float x=s*1.094f;
        DrawCube({x,1.645f,-.38f},.355f,1.61f,.075f,burgundy);
        for(float d:{-1.f,1.f}) {
            DrawCube({x+d*.152f,1.64f,-.337f},.012f,1.6f,.011f,gold);
            for(int k=0;k<3;k++)beam({x,1.53f+k*.12f,-.31f},{x+d*.112f,1.62f+k*.12f,-.31f},.024f,.024f,gold);
        }
        box({x,.47f,-.37f},.35f,.68f,.62f,panel);
        box({x,.83f,-.37f},.39f,.077f,.67f,brass);
        drum({x,.866f,-.28f},.145f,.052f,deep);
        drum({x,.899f,-.28f},.11f,.031f,gold);
        drum({x,1.01f,-.28f},.027f,.22f,brass);
        DrawCylinder({x,1.175f,-.28f},.114f,.052f,.20f,8,gold);
        for(float d:{-1.f,1.f})band({x+d*.09f,1.18f,-.28f},.073f,.014f,gold);
        halo({x,1.175f,-.17f},X*.24f,Y*.28f,gold,.21f);
    }
    for(int i=0;i<3;i++) {
        const float rad=.75f-.052f*i;
        drum({0,.150f+i*.134f,.051f},rad,.14f,i==2?panel:deep);
        drum({0,.22f+i*.134f,.051f},rad,.012f,i==1?gold:trim);
    }
    drum({0,.501f,.051f},.58f,.018f,deep);
    arc({0,.518f,.051f},.47f,.031f,.022f,ice);
    for(int i=0;i<16;i++)arc({0,.523f,.051f},.55f,.025f,.01f,gold,i*PI/8+t*.12f,.09f);
    halo({0,.55f,.051f},X*.72f,Z*-.70f,ice,.38f);
    halo({0,.63f,.051f},X*.60f,Y*.29f,ice,.18f);
}

inline void recorder(float t) {
    DrawCube({0,1.27f,-.34f},1.89f,2.38f,.52f,hull);
    for(int i=0;i<3;i++) {
        float y=2.01f+.113f*i;
        DrawCube({0,y,-.042f},1.51f,.073f,.09f,deep);
        for(int j=-6;j<=6;j++)DrawCube({j*.107f,y,.007f},.074f,.029f,.01f,j==int(5*sinf(t*3-i))?gold:trim);
    }
    DrawCube({0,1.4f,-.055f},1.73f,1.04f,.12f,trim);
    box({0,.785f,.063f},1.75f,.144f,.51f,panel);
    for(int i=-7;i<=7;i++)DrawCube({i*.098f,.865f,.18f},.069f,.022f,.11f,i%3?deep:ice);
    box({0,.43f,-.016f},1.68f,.58f,.38f,deep);
    for(int i=-5;i<=5;i++) {
        box({i*.132f,.444f,.194f},.113f,.44f,.127f,trim);
        DrawCube({i*.132f,.55f,.26f},.06f,.04f,.02f,i%4?mint:gold);
    }
}

inline void miniature(Model model,float t) {
    const auto bounds=GetModelBoundingBox(model);
    const auto size=bounds.max-bounds.min;
    const auto pivot=(bounds.max+bounds.min)*.5f;
    const float scale=1.05f/std::max(size.x,size.z);
    Matrix m=MatrixMultiply(MatrixTranslate(-pivot.x,-pivot.y,-pivot.z),MatrixScale(scale,scale,scale));
    m=MatrixMultiply(m,MatrixRotateZ(.14f));
    model.transform=MatrixMultiply(m,MatrixRotateY(t*.49f));
    DrawModel(model,rooms[Bosses].world(0,.842f+.027f*sinf(t*1.6f),.066f),1,{213,244,255,255});
}

struct Interior {
    Shader metal{};
    RenderTexture screens[Stops]{},signs[Stops]{};
    float light[Stops]{};
    bool load(){
#if !defined(STAR_RIFT_VITA) && !defined(__vita__) && !defined(STAR_RIFT_KODI_BUILD)
        metal=LoadShaderFromMemory(hallVS,hallFS);
#endif
        for(int id=0;id<Stops;id++){
            screens[id]=LoadRenderTexture(960,540);
            signs[id]=LoadRenderTexture(800,132);
            if(!screens[id].id||!signs[id].id)return false;
            SetTextureFilter(screens[id].texture,TEXTURE_FILTER_BILINEAR);
            makeSign(signs[id],id);
        }
        return true;
    }
    void draw(Texture floor,Model exhibit,float t,bool playing) const {
        if(metal.id)BeginShaderMode(metal);
        rlPushMatrix();rlTranslatef(0,level,0);
        corridor(floor,t);
        rlPopMatrix();
        for(int id=0;id<Stops;++id){
            rooms[id].enter();
            entrance(id,light[id]);
            if(id==Lounge)lounge(t,playing);
            if(id==Bosses)gallery(t);
            if(id==Recorder)recorder(t);
            rlPopMatrix();
        }
        if(metal.id)EndShaderMode();
        miniature(exhibit,t);
        for(int id=0;id<Stops;++id){
            const Bay& r=rooms[id];
            r.enter();
            picture(signs[id].texture,{0,2.723f,.287f},std::min(r.width-.38f,2.32f),.387f);
            picture(screens[id].texture,{0,r.height,r.depth},r.display,r.display*9/16);
            rlPopMatrix();
        }
    }
    void unload(){
        for(auto s:screens) UnloadRenderTexture(s);
        for(auto s:signs) UnloadRenderTexture(s);
        if(metal.id)UnloadShader(metal);
    }
};
} // namespace passage
