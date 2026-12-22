// A self-contained service dock with a fixed offer on the receiver.
// Only the preview camera responds to input. Nothing reads or writes a profile.
#include "flightCrew.hpp"
#include "../deckScene.hpp"
#include <cstring>

namespace {
using namespace hangarPreview;
using fusion::rig::X;
using fusion::rig::Y;
using fusion::rig::Z;
using fusion::rig::beam;
using fusion::rig::box;
using fusion::rig::drum;
constexpr Color deep{9,17,27,255}, iron{26,42,56,255}, plate{51,73,89,255}, rim{89,112,122,255};
constexpr Color ochre{226,136,37,255}, brass{251,177,64,255}, tube{139,248,248,255};
constexpr Color hot{255,207,128,255}, ivory{215,205,188,255};

// Derive a flat normal per face so the immediate-mode fittings and the
// textured steel deck can share the light from the trench and the lounge.
constexpr auto metalVertex=R"(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
out vec3 point;
out vec2 uv;
out vec4 tint;
void main() {
    point=vertexPosition;
    uv=vertexTexCoord;
    tint=vertexColor;
    gl_Position=mvp*vec4(point,1.);
})";
constexpr auto metalFragment=R"(#version 330
in vec3 point;
in vec2 uv;
in vec4 tint;
uniform sampler2D texture0;
out vec4 finalColor;
float pool(vec3 p,float radius) { return exp(-dot(p,p)/radius); }
void main(){
    vec4 color=texture(texture0,uv)*tint;
    vec3 n=normalize(cross(dFdx(point),dFdy(point)));
    vec3 light=vec3(.45,.50,.60)+vec3(.66,.65,.58)*max(dot(n,vec3(-.44,.75,.49)),0.);
    light+=vec3(.53,.77,.89)*max(dot(n,vec3(.44,.49,-.75)),0.);
    float gap=abs(point.x)-2.5;
    float basin=smoothstep(-.16,2.3,-point.y);
    light*=1.-.24*basin;
    light+=vec3(.08,.49,.56)*basin*exp(-gap*gap*2.);
    float bar=pool(point-vec3(4.8,1.72,-3.5),3.);
    float torch=pool(point-vec3(.03,-1.62,-.85),2.);
    light+=vec3(1.,.47,.11)*(.86*bar+2.*torch);
    float glow=smoothstep(.65,.83,max(color.r,max(color.g,color.b)));
    float brushed=fract(sin(dot(floor(point*127.),vec3(2.854,14.931,3.853)))*2134.);
    color.rgb*=mix(light,vec3(1.),glow);
    color.rgb+=vec3(.043,.019,.004)*(bar+torch)+.016*(brushed-.5);
    finalColor=color;
})";

void halo(Vector3 at,Vector3 u,Vector3 v,Color c,float strength) {
    BeginBlendMode(BLEND_ADDITIVE); rlDisableDepthMask();
    crew::glow(at,u,v,Fade(c,strength));
    EndBlendMode(); rlEnableDepthMask();
}
void deck(Texture t,float left,float right,float back,float front,float level,Color tint) {
    DrawCube({(left+right)*.5f,level-.095f,(back+front)*.5f},right-left,.18f,front-back,iron);
    for(float x=left;x<right;x+=3.f)for(float z=back;z<front;z+=3.f) {
        const float end=std::min(right,x+3),near=std::min(front,z+3);
        bay::panel(t,{x,level,z},{x,level,near},{end,level,near},{end,level,z},tint);
    }
}
void rail(Vector3 a,Vector3 b,int count,Color paint=ochre,float height=.36f) {
    const Vector3 top=Y*height;
    beam(a+top,b+top,.03f,.032f,paint);
    for(int i=0;i<=count;++i) {
        auto p=Vector3Lerp(a,b,float(i)/count);
        beam(p,p+top,.026f,.03f,paint);
        box(p+Y*.026f,.062f,.052f,.063f,deep);
    }
}
void shadow(Vector3 at,float w,float d) {
    for(int i=0;i<3;i++) {
        float size=1.f+.18f*i;
        DrawCube(at+Y*(.004f+.002f*i),w*size,.002f,d*size,Fade(BLACK,.21f));
    }
}
void joint(Vector3 p,float r) {
    DrawCylinderEx(p-Z*.16f,p+Z*.16f,r,r,12,ochre);
    DrawCylinderEx(p+Z*.161f,p+Z*.178f,.79f*r,.79f*r,12,deep);
    DrawCylinderEx(p+Z*.178f,p+Z*.19f,.53f*r,.53f*r,12,rim);
}
void cradle(float side) {
    Vector3 base{side*1.65f,-1.45f,.57f},elbow{side*1.4f,-.76f,.67f};
    Vector3 jaw{side*.59f,-.14f,.34f};
    box(base,.71f,.22f,.74f,plate);
    box(base+Y*.15f,.53f,.15f,.58f,ochre);
    box(base+Y*.24f,.41f,.08f,.48f,deep);
    beam(base+Y*.2f,elbow,.31f,.42f,ochre,.76f);
    beam(elbow,jaw,.35f,.3f,brass,.75f);
    beam(elbow+Y*.11f,jaw+Y*.084f,.32f,.052f,ivory);
    const Vector3 offset=Y*.18f;
    DrawCylinderEx(elbow-offset,jaw-offset,.069f,.051f,10,deep);
    DrawCylinderEx(elbow-offset,Vector3Lerp(elbow,jaw,.46f)-offset,.092f,.092f,10,rim);
    for(int i=0;i<6;i++) {
        auto wire=[&](int j) {
            const float u=j/6.f;
            return Vector3Lerp(elbow,jaw,u)-Y*(.07f+.30f*sinf(u*PI));
        };
        DrawCylinderEx(wire(i),wire(i+1),.021f,.021f,5,deep);
    }
    joint(elbow,.165f);joint(jaw,.145f);
    box(jaw+Y*.12f,.46f,.21f,.64f,ochre);
    box(jaw+Y*.26f,.53f,.12f,.78f,deep);
    for(int i=0;i<4;++i)DrawCube(base+Vector3{-.24f+i*.16f,.02f,.373f},.105f,.044f,.02f,i==3?tube:brass);
    beam(base-Y*.1f,base-Y*3,.45f,.56f,iron);
}
void pit(float t,Camera3D camera) {
    DrawCube({0,-2.18f,-5.19f},5.4f,4.3f,.32f,deep);
    DrawCube({0,-3.92f,0},5.5f,.24f,10,deep);
    for(int i=-2;i<=2;i++){
        DrawCube({i*.99f,-2.12f,-4.965f},.94f,3.9f,.14f,i%2?iron:plate);
        for(int j=0;j<4;j++)
            DrawCube({i*.99f,-.64f-j*.88f,-4.88f},.80f,.71f,.05f,i%2?deep:iron);
        const float y=i%2?-1.45f:-2.66f;
        DrawCube({i*.99f,y,-4.83f},.53f,.067f,.08f,i%2?tube:hot);
        halo({i*.99f,y,-4.75f},X*.79f,Y*.43f,i%2?tube:brass,.39f);
    }
    for(float side:{-1.f,1.f}) {
        const float x=side*2.54f;
        DrawCube({x+side*.16f,-2.0f,-.44f},.33f,4.05f,9.f,iron);
        for(int i=0;i<7;i++) {
            const float z=-4.43f+1.18f*i;
            DrawCube({x,-2.f,z},.16f,4.f,1.07f,deep);
            DrawCube({x-side*.07f,-1.14f,z},.07f,1.85f,.88f,iron);
            DrawCube({x-side*.12f,-1.98f,z+.5f},.12f,3.81f,.12f,plate);
            for(int j=0;j<2;j++){
                const Vector3 shaft{x-side*.156f,-1.05f-j*1.87f,z+.24f};
                DrawCube(shaft,.06f,.78f,.075f,tube);
                halo(shaft-X*side*.05f,Z*side*.49f,Y*1.04f,tube,.29f);
            }
            if(i%2==0) {
                DrawCube({x-side*.12f,-.27f,z},.06f,.064f,.57f,hot);
                halo({x-side*.19f,-.28f,z},Z*side*.89f,Y*.42f,brass,.46f);
            }
        }
        for(float y:{-1.78f,-2.f})DrawCylinderEx({x-side*.29f,y,-4.98f},{x-side*.29f,y,3.8f},.087f,.087f,9,plate);
        DrawCube({side*2.f,-1.57f,-.6f},.95f,.13f,8.8f,plate);
        for(int j=0;j<23;++j)DrawCube({side*2.f,-1.49f,-4.73f+j*.38f},.89f,.023f,.35f,iron);
        rail({side*1.57f,-1.47f,-4.95f},{side*1.57f,-1.47f,3.2f},10,ochre,.26f);
        cradle(side);
    }
    crew::engineer({2.04f,-1.46f,-.26f},-.84f,0,0,brass,0,{},false);
    crew::engineer({-2.05f,-1.46f,-2.7f},2.04f,0,0,brass,0,{},false);
    // The service crew work under the fighter, with sparks falling inside the trench.
    rlPushMatrix();rlTranslatef(.23f,0,0);
    const Vector3 weld{-.19f,-1.62f,-.85f};
    box({-.17f,-2.2f,-1.02f},2.73f,.14f,1.26f,plate);
    for(int i=-3;i<=3;i++)DrawCube({i*.36f,-2.121f,-1.02f},.34f,.012f,1.16f,iron);
    for(float side:{-1.f,1.f})DrawCube({side*.99f,-2.113f,-1.02f},.024f,.012f,1.14f,brass);
    box(weld-Y*.28f,.6f,.51f,.41f,iron);
    crew::engineer({-.74f,-2.13f,-.91f},1.4f,0,0,crew::orange,1,weld,true);
    crew::engineer({.49f,-2.13f,-1.08f},-.86f,0,0,mint,0,{},false);
    const float spark=.81f+.19f*sinf(39*t);
    halo(weld+Z*.14f,X*.7f,Y*.71f,crew::orange,spark*.6f);
    for(int i=0;i<17;i++) {
        const float u=crew::cycle(1.6f*t+i*.32f);
        const Vector3 v{cosf(i*2.38f)*.59f,.89f+.2f*sinf(i),sinf(i*2.38f)*.57f};
        const Vector3 tip=weld+v*u-Y*(1.51f*u*u);
        DrawCylinderEx(tip,tip-(v-Y*3.02f*u)*.061f,.012f,.004f,4,u<.45f?hot:crew::orange);
    }
    DrawSphereEx(weld,.057f*spark,5,8,WHITE);
    const auto eye=Vector3Normalize(camera.position-weld);
    halo(weld+eye*.11f,X*.41f,Y*.052f,hot,.9f);
    halo(weld+eye*.1f,X*.084f,Y*.20f,hot,.87f);
    halo({-.24f,-2.11f,-.87f},X*.93f,Z*(-.60f),crew::orange,.58f);
    rlPopMatrix();
}
void port(float t) {
    rlPushMatrix();rlTranslatef(-2.5f,-3.f,0);bay::orbit(t);rlPopMatrix();
    rlPushMatrix();rlScalef(1,.912f,1);
    DrawCube({0,5.72f,-6.9f},19,5,.54f,deep);
    for(int i=-3;i<=3;i++) {
        DrawCube({i*1.26f,3.59f,-6.48f},1.2f,.85f,.54f,iron);
        DrawCube({i*1.26f,3.43f,-6.15f},1.12f,.24f,.22f,plate);
        DrawCube({i*1.26f,3.215f,-6.01f},.59f,.063f,.13f,tube);
        halo({i*1.26f,3.195f,-5.92f},X*.96f,Y*.31f,tube,.33f);
    }
    for(float side:{-1.f,1.f}){
        Vector3 corner{3.84f*side,1.78f,-6.34f};
        DrawCube({side*6.55f,2.7f,-6.85f},5.4f,5.4f,.62f,iron);
        for(float end:{-1.f,1.f}) {
            const Vector3 point{side*2.94f,1.78f+end*1.75f,-6.34f};
            beam(corner,point,.55f,.38f,plate);
            beam(corner+Z*.32f,point+Z*.32f,.12f,.15f,iron);
            if(end>0)beam(Vector3Lerp(corner,point,.12f)+Z*.39f,Vector3Lerp(corner,point,.72f)+Z*.39f,.04f,.045f,tube);
        }
        for(int j=0;j<6;j++){
            float x=side*(4.03f+j*1.01f);
            DrawCube({x,2.32f,-6.39f},.36f,4.68f,.48f,plate);
            DrawCube({x,2.32f,-6.11f},.19f,4.7f,.1f,deep);
            for(float y:{.33f,1.57f,3.15f})DrawCube({x,y,-6.f},.16f,.051f,.08f,hot);
        }
        for(int i=0;i<12;i++){
            float z=-5.5f+i*.7f;
            DrawCube({side*5.54f,.012f,z},.064f,.012f,.42f,ochre);
        }
        DrawCube({side*6.26f,2.51f,-1.78f},.44f,5.2f,9.78f,deep);
        for(int j=0;j<7;j++) {
            DrawCube({side*5.91f,2.2f,-5.7f+j*1.45f},.28f,4.4f,.36f,plate);
            DrawCube({side*5.89f,1.25f,-5.7f+j*1.45f},.36f,2.5f,.18f,iron);
        }
    }
    rlPopMatrix();
    rail({-3.45f,0,-6.27f},{3.45f,0,-6.27f},10,rim,.22f);
}
void lounge(float time) {
    rlPushMatrix();rlTranslatef(4.99f,0,-3.97f);rlRotatef(-44,0,1,0);
    DrawCube({0,1.89f,-.89f},4.5f,3.78f,.28f,iron);
    DrawCube({0,1.5f,-.73f},4.14f,1.45f,.15f,{61,42,39,255});
    DrawCube({0,.359f,0},4.6f,.74f,2.09f,plate);
    DrawCube({0,.72f,0},4.4f,.12f,2.23f,iron);
    DrawCube({0,2.4f,0},4.6f,.28f,2.03f,plate);
    for(int j=-3;j<=3;j++) {
        float x=j*.7f;
        DrawCube({x,1.54f,-.59f},.04f,1.46f,.12f,iron);
        if(j%2==0) {
            DrawCube({x,2.16f,.4f},.52f,.033f,.15f,hot);
            halo({x,1.75f,-.57f},X*1.08f,Y*1.23f,crew::orange,.46f);
            halo({x,2.14f,.52f},X*.51f,Y*.16f,hot,.54f);
        }
    }
    for(float x:{-2.08f,-1.29f,-.34f,.72f,2.08f})
        beam({x,.68f,.88f},{x+.17f,2.33f,.88f},.065f,.064f,iron);
    for(int i=0;i<4;i++){
        float x=-1.45f+.53f*i;
        drum({x,.98f,.41f},.033f,.36f,deep);
        drum({x,.80f,.41f},.123f,.06f,deep);
        drum({x,1.17f,.41f},.15f,.055f,ochre);
    }
    DrawCube({-.63f,1.04f,-.14f},2.69f,.54f,.56f,{88,48,30,255});
    DrawCube({-.63f,1.32f,-.14f},2.76f,.06f,.65f,brass);
    for(int i=0;i<3;i++)drum({-1.6f+i*.88f,1.43f,-.086f},.049f,.139f,ivory);
    for(int i=0;i<3;i++)DrawCube({.62f,.21f+i*.144f,1.06f},3.08f,.05f,.074f,iron);
    for(float x:{-1.81f,.59f}){
        drum({x,1.47f,-.135f},.088f,.22f,iron);
        for(int j=-2;j<=2;j++) {
            const auto start=Vector3{x,1.53f,-.13f};
            beam(start,start+Vector3{j*.089f,.34f-.04f*abs(j),.079f*cosf(j*4.f)},
                 .05f,.08f,j%2==0?Color{52,89,49,255}:Color{93,101,51,255},.15f);
        }
    }
    const Vector3 juke{1.35f,1.39f,.2f};
    box(juke-Y*.28f,.762f,.72f,.49f,deep);
    DrawCylinderEx(juke-Z*.21f,juke+Z*.21f,.38f,.38f,26,deep);
    for(float d:{.31f,.248f}) {
        fusion::rig::arc(juke+Z*.262f,d,.034f,.025f,d>.29f?hot:crew::orange,0,PI,X,Y);
        for(float sign:{-1.f,1.f})DrawCube(juke+Vector3{d*sign,-.255f,.268f},.035f,.52f,.033f,hot);
    }
    for(int i=-3;i<=3;i++)DrawCube(juke+Vector3{i*.049f,-.30f,.27f},.018f,.32f,.021f,ochre);
    DrawCube(juke+Z*.29f,.49f,.075f,.024f,brass);
    halo(juke+Z*.39f,X*.71f,Y*.86f,crew::orange,.30f+.046f*sinf(time*4));
    rail({-1.62f,.78f,1.03f},{2.15f,.78f,1.03f},5);
    for(int i=0;i<7;i++)DrawCube({-1.92f,.68f-.102f*i,1.12f+.131f*i},.58f,.112f,.14f,rim);
    rlPopMatrix();
}
void crane(float t) {
    const float x=2.18f+.17f*sinf(t*.67f),y=2.86f;
    box({4.22f,y,-2.4f},5.09f,.34f,.47f,ivory);
    box({4.22f,y-.21f,-2.4f},5.07f,.072f,.37f,deep);
    for(int j=0;j<9;j++) {
        const float u=1.91f+j*.53f;
        DrawCube({u,y,-2.154f},.24f,.126f,.03f,iron);
        if(j%2==1)DrawCube({u,y-.112f,-2.11f},.21f,.038f,.03f,brass);
    }
    for(int i=0;i<10;i++){
        auto cable=[&](int j) {
            float u=j*.1f;
            return Vector3{2.53f+u*1.13f,y-.19f-.23f*sinf(PI*u),-2.13f};
        };
        DrawCylinderEx(cable(i),cable(i+1),.023f,.023f,6,deep);
    }
    for(float side:{-1.f,1.f}){
        const Color fabric{165,59,39,255};
        Vector3 a{2.83f,y-.21f,-2.11f},b=a+X*(.123f*side);
        DrawTriangle3D(a,b,b-Y*.48f,fabric);DrawTriangle3D(b,a,b-Y*.48f,fabric);
        DrawTriangle3D(a,a-Y*.35f,b-Y*.48f,fabric);DrawTriangle3D(a,b-Y*.48f,a-Y*.35f,fabric);
    }
    rlPushMatrix();rlTranslatef(x,y-.21f,-2.4f);
    box({},.52f,.18f,.6f,plate);
    float h=.72f+.085f*cosf(t*1.06f);
    for(float side:{-1.f,1.f}) {
        DrawCube({.102f*side,-h*.5f,0},.037f,h,.04f,rim);
        beam({0,-h-.05f,0},{side*.205f,-h-.266f,0},.132f,.145f,ivory);
        beam({side*.205f,-h-.266f,0},{side*.126f,-h-.43f,0},.13f,.111f,ivory,.58f);
    }
    box({0,-h,0},.36f,.23f,.29f,ochre);
    for(int i=-1;i<=1;i++)beam({i*.098f-.035f,-h-.082f,.151f},{i*.098f+.035f,-h+.082f,.151f},.014f,.047f,iron);
    rlPopMatrix();
}
struct Study : DeckScene {
    Shader metal=LoadShaderFromMemory(metalVertex,metalFragment);
    Model ship=LoadModel("assets/flight-deck/cinder-kestrel.glb");
    Matrix model{};
    float angle=0,lift=0,approach=0,aim=0,height=0,dolly=0;
    bool init(){
        flightCrew::load();
        if(!wingHarkerPortrait.id || !IsModelValid(ship) || !floor.id)return false;
        auto b=GetModelBoundingBox(ship);
        pivot=(b.min+b.max)*.5f;half=(b.max-b.min)*.5f;
        scale=2.82f/std::max(half.x,half.z);
        model=MatrixMultiply(MatrixTranslate(-pivot.x,-pivot.y,-pivot.z),MatrixScale(scale,scale,scale));
        model=MatrixMultiply(model,MatrixRotateY(125.f*DEG2RAD));
        model=MatrixMultiply(model,MatrixTranslate(0,half.y*scale+.029f,0));
        livery.setup(ship);
        instruments.printName("Cinder Kestrel");
        SetTextureFilter(instruments.display.texture,TEXTURE_FILTER_BILINEAR);
        signal={"HARKER",wingHarkerPortrait};time=18;
        return true;
    }
    void close(){
        unload();flightCrew::unload();UnloadShader(metal);
        if(ship.meshCount) {
            auto tex=ship.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            if(tex.id && tex.id!=rlGetTextureIdDefault())UnloadTexture(tex);
            UnloadModel(ship);
        }
    }
    Camera3D view() const {
        float axis=angle-.254f+.006f*sinf(time*.27f),radius=8.72f-approach;
        float aspect=float(GetScreenWidth())/GetScreenHeight();
        const float fov=2*atanf(tanf(19.15f*DEG2RAD)*std::max(1.f,1.778f/aspect))*RAD2DEG;
        return {{radius*sinf(axis),3.49f+lift,radius*cosf(axis)},{.21f,.43f,0},Y,fov,CAMERA_PERSPECTIVE};
    }
    bool update() {
        float dt=std::min(.05f,GetFrameTime());time+=dt;
        Vector2 drag=IsMouseButtonDown(MOUSE_BUTTON_LEFT)?GetMouseDelta():Vector2{};
        auto axis=[](int a){float f=IsGamepadAvailable(0)?GetGamepadAxisMovement(0,a):0;return fabsf(f)<.16f?0.f:f;};
        aim=Clamp(aim-.0027f*drag.x+.6f*dt*(axis(GAMEPAD_AXIS_LEFT_X)+IsKeyDown(KEY_RIGHT)-IsKeyDown(KEY_LEFT)),-.37f,.44f);
        height=Clamp(height+.009f*drag.y+2*dt*(IsKeyDown(KEY_UP)-IsKeyDown(KEY_DOWN)-axis(GAMEPAD_AXIS_LEFT_Y)),-1.12f,1.89f);
        dolly=Clamp(dolly+GetMouseWheelMove()*.23f+dt*(axis(GAMEPAD_AXIS_RIGHT_Y)*2),-.48f,1.49f);
        if(IsKeyPressed(KEY_R)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)||IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_DOWN))
            aim=height=dolly=0;
        float weight=1-expf(-12*dt);
        angle=Lerp(angle,aim,weight);lift=Lerp(lift,height,weight);approach=Lerp(approach,dolly,weight);
        if(IsKeyPressed(KEY_F))ToggleBorderlessWindowed();
        return !IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    }
    void draw(){
        fleetBay::radar(instruments.display,time,0,signal);
        auto cam=view();ClearBackground(deep);BeginMode3D(cam);
        port(time);
        BeginShaderMode(metal);
        constexpr Color tile{193,215,249,255};
        deck(floor,-6.04f,6.04f,-6.91f,-5.02f,0,tile);
        deck(floor,-6.04f,6.04f,3.4f,6.5f,0,tile);
        for(float side:{-1.f,1.f}){
            deck(floor,side<0?-6.04f:2.53f,side<0?-2.53f:6.04f,-5.02f,3.4f,0,tile);
            rail({side*2.58f,0,-4.98f},{side*2.58f,0,3.4f},10);
            DrawCube({side*2.55f,-.069f,-.795f},.16f,.165f,8.39f,plate);
            for(int i=0;i<6;++i){
                float z=-4.5f+1.45f*i;
                DrawCube({side*2.84f,.01f,z},.135f,.031f,.58f,deep);
                DrawCube({side*2.84f,.027f,z},.057f,.012f,.45f,tube);
                halo({side*2.84f,.039f,z},X*.29f,Z*(-.59f),tube,.25f);
            }
        }
        // A low tow cart parked beyond the working area.
        rlPushMatrix();rlTranslatef(-3.24f,.145f,-3.84f);rlRotatef(-16,0,1,0);
        box({},.79f,.15f,.44f,ochre);
        for(float side:{-1.f,1.f}){
            DrawCylinderEx({side*.26f,-.033f,-.26f},{side*.26f,-.033f,.26f},.109f,.109f,9,deep);
            box({side*.179f,.19f,0},.31f,.24f,.30f,plate);
            box({side*.179f,.23f,.152f},.109f,.035f,.012f,ivory);
        }
        box({.41f,.24f,0},.029f,.48f,.03f,rim);box({.41f,.49f,0},.064f,.063f,.061f,brass);
        rlPopMatrix();
        shadow({-3.24f,0,-3.84f},.72f,.43f);
        pit(time,cam);
        lounge(time);crane(time);
        DrawCube({0,.01f,3.68f},5.12f,.086f,.65f,plate);
        rlPushMatrix();rlTranslatef(0,.058f,3.68f);rlRotatef(-90,1,0,0);
        screen(instruments.stencil.texture,2.82f,.49f);rlPopMatrix();
        for(float side:{-1.f,1.f})for(int i=0;i<3;i++){
            float x=side*(1.59f+i*.14f);
            beam({x,.064f,3.85f},{x+.13f,.064f,3.5f},.083f,.009f,brass);
        }
        for(int i=-31;i<=31;i++)for(int j=0;j<3;j++)
            DrawCube({i*.107f,.016f,4.14f+.15f*j},.064f,.03f,.109f,deep);
        for(float side:{-1.f,1.f}) {
            DrawCube({side*.91f,.044f,4.25f},.14f,.058f,.42f,iron);
            DrawCube({side*.91f,.078f,4.25f},.071f,.022f,.31f,tube);
            halo({side*.91f,.114f,4.25f},X*.34f,Z*(-.52f),tube,.42f);
            rail({side*1.92f,0,4.38f},{side*4.48f,0,3.16f},5,rim,.55f);
        }
        rlPushMatrix();rlTranslatef(-1.16f,-.05f,-1.09f);rlScalef(.69f,.69f,.69f);
        fleetBay::workshop(mint,0);rlPopMatrix();
        shadow({-3.65f,0,-.4f},1.18f,.56f);
        rlPushMatrix();rlTranslatef(1.08f,-.059f,.52f);rlScalef(.744f,.744f,.744f);
        drawTerminal();rlPopMatrix();
        shadow({3.49f,0,1.43f},1.21f,.71f);
        crew::engineer({-3.62f,.019f,.72f},2.52f,0,0,crew::orange,0,{},false);
        crew::engineer({3.12f,.021f,2.73f},2.42f,0,0,mint,0,{},false);
        crew::engineer({3.11f,.014f,-2.46f+.34f*sinf(time*.6f)},cosf(time*.6f)>0?0:PI,time*4,.48f,crew::orange,0,{},false);
        crew::drone({2.73f+.19f*sinf(time*.8f),.92f+.096f*sinf(time*2.3f),-.33f},{1,0,0},time,tube,false,cam);
        EndShaderMode();
        livery.draw(model,{.25f,.3f,.32f});
        EndMode3D();
    }
};
}
int main(int argc,char** argv) {
    bool capture=argc==3 && !std::strcmp(argv[1],"--capture");
    SetConfigFlags(FLAG_MSAA_4X_HINT|(capture?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1440,810,"Rift Wars  /  Keel Dock");
    if(!IsWindowReady())return 1;
    SetTargetFPS(capture?0:60); SetWindowMinSize(800,450);
    LoadArcadeFont();
    Study s;
    bool ok=s.init();
    if(ok && capture){
        BeginDrawing();s.draw();rlDrawRenderBatchActive();
        auto frame=LoadImageFromScreen();
        ok=ExportImage(frame,argv[2]);UnloadImage(frame);EndDrawing();
    } else if(ok)while(!WindowShouldClose()&&s.update()) {
        BeginDrawing();s.draw();EndDrawing();
    }
    s.close();UnloadArcadeFont();CloseWindow();
    return ok?0:1;
}
