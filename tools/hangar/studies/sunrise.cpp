// Standalone deck study, with no dependencies on the player's save or campaign.
#include "flightCrew.hpp"
#include "../deckScene.hpp"
#include <cstring>

namespace {
using namespace hangarPreview;
using fusion::rig::beam;

constexpr Color dark{12,23,37,255}, hull{32,47,63,255}, steel{49,71,87,255},
    rim{99,122,133,255}, paint{198,211,204,255}, amber{248,158,69,255}, ice{143,232,233,255};

// The sky is drawn before the deck. Its coordinates follow the camera, with
// less apparent motion than the near field of the runway and island.
const char* skyFragment=R"(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform vec4 view;
float hash(vec2 q) {
    vec3 p=fract(vec3(q.xyx)*vec3(.1031,.1030,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec2 uv){
    vec2 p=floor(uv), f=fract(uv); f=f*f*(3.-2.*f);
    return mix(mix(hash(p),hash(p+vec2(1,0)),f.x),mix(hash(p+vec2(0,1)),hash(p+1.),f.x),f.y);
}
float clouds(vec2 p) {
    return .55*noise(p)+.25*noise(p*2.2)+.12*noise(p*5.)+.08*noise(p*12.);
}
float limb(float x) {return .137+.285*(x+.06)*(x+.06);}
void main(){
    vec2 p=(fragTexCoord-.5)*vec2(view.x,1.)+vec2(view.y,.5+view.z);
    float y=p.y-limb(p.x);
    vec2 sun=p-vec2(.708,limb(.708)-.005);
    float d=length(sun);
    vec3 sky=mix(vec3(.019,.033,.08),vec3(.075,.153,.254),smoothstep(-.17,-.01,y));
    vec2 grid=p*54.;
    float stars=hash(floor(grid));
    vec2 star=fract(grid)-.5;
    if(stars>.88)sky+=vec3(.54,.79,1.)*exp(-dot(star,star)*460.)*(.76+.2*sin(stars*1342.+view.w*1.2));
    float b=clouds(vec2(p.x*13.+y*3.,sqrt(abs(y))*19.));
    vec3 sea=mix(vec3(.11,.38,.58),vec3(.021,.058,.127),smoothstep(.0,.21,y));
    sea+=vec3(.45,.65,.75)*smoothstep(.40,.78,b)*(.137+.42*exp(-y*18.));
    vec3 color=mix(sky,sea,smoothstep(0.,.002,y));
    float glow=exp(-abs(y)*48.);
    float warmth=exp(-abs(sun.x)*5.);
    color+=mix(vec3(.24,.73,.93),vec3(1.,.56,.23),warmth*1.5)*glow;
    color+=vec3(.77,.65,.36)*exp(-abs(y)*420.);
    color+=vec3(1.,.45,.16)*(.76*exp(-d*6.)+1.45*exp(-d*29.));
    color+=vec3(.84,.60,.11)*exp(-abs(sun.y)*300.-abs(sun.x)*8.);
    color=mix(color,vec3(1.,.97,.82),1.-smoothstep(.028,.029,d));
    finalColor=vec4(color,1.);
})";

void halo(Vector3 p,float width,float length,Color color,float alpha) {
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow(p,{width,0,0},{0,0,-length},Fade(color,alpha));
    EndBlendMode();
    rlEnableDepthMask();
}

void plate(float x,float z,float h,float cut,Color color) {
    Vector3 points[]={{-x+cut,h,-z},{x-cut,h,-z},{x,h,-z+cut},{x,h,z-cut},
                      {x-cut,h,z},{-x+cut,h,z},{-x,h,z-cut},{-x,h,-z+cut}};
    for(int i=0;i<8;i++)DrawTriangle3D({0,h,0},points[(i+1)%8],points[i],color);
}

void flightLine(Texture tile,Texture stencil,float time) {
    // The runway narrows to a projecting bow, leaving both edges open to space.
    rlPushMatrix();
    rlRotatef(-27,0,1,0);
    for(int i=-3;i<3;i++)for(int j=-10;j<=2;j++) {
        if(j<-2 && (i<-1||i>0))continue;
        float x=4.f*i,z=4.f*j;
        bay::panel(tile,{x,0,z},{x,0,z+4},{x+4,0,z+4},{x+4,0,z},{136,164,198,255});
    }
    for(float s:{-1.f,1.f}) {
        for(int j=0;j<23;j++) {
            const float z=-3.3f-1.6f*j;
            DrawCube({s*2.46f,.019f,z},.061f,.021f,1.46f,paint);
            DrawCube({s*2.73f,.02f,z},.39f,.027f,1.51f,steel);
            DrawCube({s*2.73f,.04f,z},.123f,.025f,.71f,j%4?ice:gold);
            DrawCube({s*3.57f,.05f,z},.43f,.09f,1.5f,hull);
            DrawCube({s*3.57f,.111f,z},.28f,.044f,1.03f,dark);
            DrawCube({s*3.57f,.14f,z},.18f,.053f,.73f,rim);
            if(j%2==0) {
                rlPushMatrix();rlTranslatef(s*.57f,.019f,z);rlRotatef(-s*27,0,1,0);
                DrawCube({},1.14f,.017f,.135f,rim);
                rlPopMatrix();
            }
        }
        DrawCube({s*1.61f,.008f,-16},.35f,.012f,48,dark);
        for(float edge:{-.15f,.15f})DrawCube({s*1.61f+edge,.017f,-16},.035f,.022f,48,rim);
        for(int j=0;j<60;j++) {
            const float z=7.32f-j*.79f;
            const float power=powf(.5f+.5f*sinf(4.f*time-j*.57f),4);
            DrawCube({s*1.61f,.019f,z},.11f,.025f,.45f,ColorLerp(steel,mint,power));
        }
        for(int j=0;j<13;j++) {
            const float z=-6.42f-j*2.8f;
            DrawCube({s*3.85f,.14f,z},.34f,.28f,1.12f,hull);
            DrawCube({s*3.85f,.304f,z},.39f,.063f,1.17f,rim);
            DrawCube({s*3.85f,.22f,z+.562f},.24f,.073f,.025f,amber);
            DrawCube({s*3.85f,.23f,z-1.38f},.085f,.09f,2.81f,steel);
        }
        for(int j=-5;j<=7;j++) {
            DrawCube({s*4.45f,.012f,j*.8f},.08f,.018f,.51f,amber);
            DrawCube({s*4.68f,.015f,j*.8f},.026f,.018f,.80f,rim);
        }
    }
    halo({1.94f,.091f,-21.3f},1.55f,20.4f,{255,155,74,255},.44f);
    halo({1.95f,.092f,-12.7f},.50f,12.6f,{255,175,105,255},.22f);
    rlPopMatrix();
    rlPushMatrix();
    rlRotatef(-9,0,1,0);
    plate(2.82f,2.44f,.048f,.49f,dark);
    plate(2.77f,2.39f,.061f,.48f,rim);
    plate(2.68f,2.30f,.073f,.47f,hull);
    plate(2.62f,2.24f,.085f,.47f,{47,65,78,255});
    for(float s:{-1.f,1.f}){
        for(int j=0;j<7;++j) {
            const float z=-1.49f+j*.489f;
            DrawCube({s*2.44f,.095f,z},.18f,.018f,.43f,dark);
            DrawCube({s*2.44f,.11f,z},.075f,.015f,.28f,(j==0||j==6)?gold:ice);
        }
        DrawCube({s*1.34f,.099f,0},.027f,.009f,3.47f,steel);
        DrawCube({s*1.84f,.105f,2.01f},.52f,.016f,.083f,paint);
        for(int j=0;j<4;j++) {
            rlPushMatrix();rlTranslatef(s*(1.57f+.15f*j),.106f,1.78f);rlRotatef(28,0,1,0);
            DrawCube({},.082f,.017f,.16f,amber);
            rlPopMatrix();
        }
        // Hydraulic shoes under the hull.
        DrawCube({s*.51f,.16f,0},.59f,.13f,1.48f,dark);
        for(float z:{-.48f,.48f})DrawCylinder({s*.51f,.33f,z},.11f,.14f,.26f,10,rim);
        DrawCube({s*.51f,.47f,0},.49f,.15f,1.39f,hull);
    }
    for(float side:{-1.f,1.f}) {
        rlPushMatrix();rlTranslatef(-1.25f+side*.157f,.103f,1.32f);
        rlRotatef(-side*31,0,1,0);
        DrawCube({},.374f,.009f,.068f,paint);rlPopMatrix();
        for(float z:{-1.25f,-.66f,-.07f,.52f,1.11f}) {
            DrawCube({side*1.72f,.092f,z},.58f,.012f,.54f,{50,68,81,255});
        }
    }
    halo({2.14f,.109f,.71f},.75f,1.92f,amber,.31f);
    rlPushMatrix();rlTranslatef(0,.116f,1.95f);rlRotatef(-90,1,0,0);
    screen(stencil,2.44f,.50f);rlPopMatrix();
    rlPopMatrix();
    halo({2.14f,.088f,-5.8f},2.11f,4.5f,amber,.18f);
}

void island(float time) {
    rlPushMatrix();
    rlTranslatef(-5.25f,0,-3.22f);rlRotatef(26,0,1,0);
    DrawCube({0,1.16f,-1.3f},5.78f,2.32f,2.57f,hull);
    DrawCube({0,1.21f,.06f},5.9f,.18f,2.4f,dark);
    DrawCube({0,1.35f,.08f},6.04f,.15f,2.46f,steel);
    DrawCube({0,1.28f,1.31f},5.97f,.045f,.024f,ice);
    for(int j=-3;j<=3;j++) {
        DrawCube({j*.77f,.52f,.057f},.71f,.94f,.09f,dark);
        for(int i=0;i<6;i++)DrawCube({j*.77f,.2f+i*.128f,.125f},.55f,.076f,.042f,steel);
    }
    // Recessed crew mess behind smoked glass, with a counter and jukebox.
    DrawCube({0,1.97f,.012f},5.57f,1.08f,.07f,{232,119,58,255});
    for(int j=-4;j<=4;j++) {
        const float x=j*.58f;
        DrawCube({x,1.96f,.073f},.54f,.97f,.047f,{213,125,62,255});
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        crew::glow({x,2.25f,.103f},{.48f,0,0},{0,.72f,0},Fade(amber,.6f));
        EndBlendMode();
        rlEnableDepthMask();
        DrawCube({x,2.33f,.12f},.45f,.031f,.04f,{255,235,166,255});
        DrawCube({x,1.67f,.21f},.52f,.32f,.27f,{111,65,54,255});
    }
    for(float x:{-1.78f,-.66f,.54f,1.39f}) {
        DrawCube({x,1.855f,.53f},.25f,.48f,.23f,{65,48,49,255});
        DrawCube({x,2.152f,.55f},.19f,.208f,.20f,{55,43,47,255});
        DrawCylinder({x+.32f,1.81f,.58f},.25f,.25f,.054f,16,dark);
        DrawCylinder({x+.32f,1.42f,.58f},.047f,.047f,.41f,12,hull);
        DrawCylinder({x+.35f,1.86f,.60f},.039f,.032f,.128f,10,paint);
    }
    DrawCube({2.22f,1.834f,.45f},.59f,.87f,.3f,dark);
    DrawCylinderEx({2.22f,2.01f,.59f},{2.22f,2.01f,.62f},.226f,.226f,32,amber);
    DrawCylinderEx({2.22f,2.01f,.63f},{2.22f,2.01f,.65f},.182f,.182f,32,hull);
    DrawCylinderEx({2.22f,2.01f,.66f},{2.22f,2.01f,.67f},.063f,.063f,16,gold);
    for(int j=-3;j<=3;j++){
        const float h=.064f+.095f*(.5f+.5f*sinf(time*5+j*2));
        DrawCube({2.22f+j*.066f,1.51f+h*.5f,.66f},.043f,h,.03f,j%2?gold:ice);
    }
    DrawCube({0,1.972f,.79f},5.63f,1.09f,.019f,{106,78,81,55});
    for(int j=-4;j<=4;j++)DrawCube({j*.701f,1.971f,.816f},.077f,1.09f,.104f,dark);
    DrawCube({0,2.59f,-.26f},6.18f,.24f,2.97f,dark);
    DrawCube({0,2.725f,-.26f},6.03f,.121f,2.82f,steel);
    DrawCube({0,2.508f,1.25f},5.95f,.038f,.038f,gold);
    for(int j=-5;j<=5;j++) {
        const float x=j*.55f;
        DrawCube({x,1.63f,1.23f},.032f,.45f,.031f,steel);
    }
    for(float h:{1.63f,1.86f})DrawCube({0,h,1.23f},5.53f,.036f,.036f,h==1.86f?amber:steel);
    // Communications mast and cantilevered upper bridge.
    DrawCube({-.70f,3.16f,-.77f},2.56f,.79f,1.65f,hull);
    for(int j=-1;j<=1;j++) {
        DrawCube({-.70f+j*.75f,3.23f,.08f},.66f,.37f,.09f,dark);
        DrawCube({-.70f+j*.75f,3.26f,.146f},.6f,.22f,.04f,{113,219,197,255});
    }
    DrawCube({-.70f,3.62f,-.74f},2.98f,.18f,1.98f,steel);
    for(int j=-3;j<=3;j++) {
        DrawCube({.70f*j,2.935f,.93f},.025f,.33f,.025f,rim);
        DrawCube({.70f*j,3.094f,.93f},.702f,.027f,.038f,rim);
    }
    const Vector3 base{.84f,2.756f,-.63f},dish{.84f,3.41f,-.63f};
    DrawCylinderEx(base,dish,.08f,.04f,10,rim);
    const Vector3 aim=Vector3Normalize(Vector3{.62f+.063f*sinf(.6f*time),.52f,.21f});
    DrawCylinderEx(dish,dish+aim*.143f,.1f,.38f,10,steel);
    DrawCylinderEx(dish+aim*.143f,dish+aim*.17f,.38f,.38f,10,rim);
    DrawCylinderEx(dish+aim*.16f,dish+aim*.46f,.029f,.024f,8,dark);
    DrawSphereEx(dish+aim*.46f,.044f,4,7,paint);
    for(float x:{-1.77f,-.88f,2.23f}) {
        const float h=x<0?3.68f:2.78f;
        DrawCylinder({x,h,-.41f},.027f,.066f,.93f,8,rim);
        DrawSphereEx({x,h+.935f,-.41f},.057f,3,6,sinf(time*4+x)>0?RED:amber);
    }
    // Stairs down to the apron.
    for(int j=0;j<11;j++) {
        const float x=2.68f-.189f*j,y=1.36f-.128f*j;
        DrawCube({x,y,1.65f},.23f,.10f,.69f,steel);
        DrawCube({x-.108f,y+.031f,1.65f},.03f,.044f,.69f,amber);
        if(j%2==0)DrawCube({x,y+.254f,1.97f},.044f,.51f,.044f,rim);
    }
    beam({2.72f,1.90f,1.97f},{.73f,.543f,1.97f},.043f,.043f,amber);
    beam({2.72f,1.27f,1.97f},{.73f,-.065f,1.97f},.12f,.12f,dark);
    rlPopMatrix();
}

void shadow(float x,float y,float z,float w,float h,float alpha) {
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    crew::glow({x,y,z},{w,0,0},{0,0,-h},Fade(BLACK,alpha));
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}
void ladder(){
    // Free-standing steps against the cockpit rail.
    const Vector3 base{.38f,.116f,1.51f},end{.69f,.99f,1.12f};
    for(float side:{-.145f,.145f}){
        const Vector3 delta{side,0,0};
        beam(base+delta,end+delta,.035f,.042f,amber);
        beam(end+delta,{end.x+side,.12f,.98f},.027f,.035f,steel);
        DrawCube(base+delta,.076f,.065f,.11f,dark);
    }
    for(int j=1;j<=6;j++) {
        const auto a=Vector3Lerp(base,end,j/6.f);
        DrawCube(a,.28f,.039f,.131f,rim);
        DrawCube(a+Vector3{0,.016f,.06f},.28f,.014f,.03f,paint);
    }
}

struct Deck : DeckScene {
    Model ship=LoadModel("assets/flight-deck/cinder-kestrel.glb");
    Shader sky=LoadShaderFromMemory(nullptr,skyFragment);
    int view=GetShaderLocation(sky,"view");
    Vector2 pan{},targetPan{};
    float range=0;
    Matrix placement{};
    Vector3 centre{};

    bool init() {
        flightCrew::load();
        if(!IsModelValid(ship)||!floor.id||!wingHarkerPortrait.id||view<0)return false;
        livery.setup(ship);
        const auto bounds=GetModelBoundingBox(ship);
        pivot=(bounds.min+bounds.max)*.5f;half=(bounds.max-bounds.min)*.5f;
        scale=2.44f/std::max(half.x,half.z);
        half=half*scale;
        centre={0,.41f+half.y,0};
        placement=MatrixMultiply(MatrixTranslate(-pivot.x,-pivot.y,-pivot.z),MatrixScale(scale,scale,scale));
        placement=MatrixMultiply(placement,MatrixRotateY(215.f*DEG2RAD));
        placement=MatrixMultiply(placement,MatrixTranslate(0,centre.y,0));
        instruments.printName("Cinder Kestrel");
        signal={"HARKER",wingHarkerPortrait};
        time=16.1f;
        return true;
    }
    void release() {
        DeckScene::unload();
        if(ship.meshCount) {
            auto t=ship.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            if(t.id!=rlGetTextureIdDefault())UnloadTexture(t);
            UnloadModel(ship);
        }
        flightCrew::unload();
        UnloadShader(sky);
    }
    void move() {
        const float dt=std::min(.05f,GetFrameTime());
        time+=dt;
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT))targetPan=targetPan+GetMouseDelta()*-.0035f;
        const bool pad=IsGamepadAvailable(0);
        auto stick=[pad](int axis) {
            const float v=pad?GetGamepadAxisMovement(0,axis):0;
            return fabsf(v)>.14f?v:0;
        };
        targetPan.x+=dt*.57f*(stick(GAMEPAD_AXIS_LEFT_X)+IsKeyDown(KEY_RIGHT)-IsKeyDown(KEY_LEFT));
        targetPan.y+=dt*.54f*(stick(GAMEPAD_AXIS_LEFT_Y)+IsKeyDown(KEY_DOWN)-IsKeyDown(KEY_UP));
        targetPan.x=Clamp(targetPan.x,-.35f,.34f);
        targetPan.y=Clamp(targetPan.y,-.25f,.20f);
        range=Clamp(range+GetMouseWheelMove()*.18f,-.9f,1.95f);
        if(IsKeyPressed(KEY_R)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)||
           (pad&&IsGamepadButtonPressed(0,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))){targetPan={};range=0;}
        pan=Vector2Lerp(pan,targetPan,1-expf(-9*dt));
        zoom=Lerp(zoom,range,1-expf(-9*dt));
        if(IsKeyPressed(KEY_F))ToggleBorderlessWindowed();
    }
    void draw() const {
        const float aspect=float(GetScreenWidth())/GetScreenHeight();
        const float fov=2*atanf(tanf(18.1f*DEG2RAD)*std::max(1.f,1.77778f/aspect))*RAD2DEG;
        float distance=9.28f-zoom;
        Camera3D cam={{distance*sinf(pan.x),3.64f-pan.y*3,distance*cosf(pan.x)},
                      {0,1.67f,0},{0,1,0},fov,CAMERA_PERSPECTIVE};
        fleetBay::radar(instruments.display,time,0,signal);
        ClearBackground(dark);
        const Vector4 offsets={std::max(aspect,1.77778f),-.96f*pan.x,-.27f*pan.y,time};
        BeginShaderMode(sky);
        SetShaderValue(sky,view,&offsets,SHADER_UNIFORM_VEC4);
        rlBegin(RL_QUADS);
        rlColor4ub(255,255,255,255);
        rlTexCoord2f(0,0);rlVertex2f(0,0);
        rlTexCoord2f(0,1);rlVertex2f(0,GetScreenHeight());
        rlTexCoord2f(1,1);rlVertex2f(GetScreenWidth(),GetScreenHeight());
        rlTexCoord2f(1,0);rlVertex2f(GetScreenWidth(),0);
        rlEnd();
        EndShaderMode();
        BeginMode3D(cam);
        flightLine(floor,instruments.stencil.texture,time);
        island(time);
        shadow(-3.76f,.035f,1.98f,1.68f,.92f,.88f);
        shadow(3.25f,.035f,1.67f,1.57f,.91f,.84f);
        shadow(-2.44f,.088f,2.56f,.75f,.32f,.80f);
        shadow(.31f,.116f,1.63f,.65f,.29f,.84f);
        shadow(-.56f,.119f,.41f,2.55f,1.29f,.75f);
        rlPushMatrix();rlTranslatef(-.30f,-.042f,.88f);rlScalef(.82f,.82f,.82f);
        fleetBay::workshop(mint,0);rlPopMatrix();
        rlPushMatrix();rlTranslatef(.51f,0,.49f);rlScalef(.82f,.82f,.82f);
        drawTerminal();rlPopMatrix();
        drawShadow(centre,half,.41f);
        livery.draw(placement,{.28f,.085f,.025f});
        livery.drawEffects(placement,time,time-touchdown,false);
        ladder();
        crew::engineer({-2.19f,.01f,2.43f},2.18f,0,0,crew::orange,1,{},false);
        crew::engineer({2.36f,.02f,-1.42f},-.3f,0,0,mint,0,{},false);
        const float pace=time*.55f;
        crew::engineer({-2.45f+.69f*sinf(pace),.01f,-3.2f},copysignf(1.57f,cosf(pace)),sinf(pace)*16,
                       fabsf(cosf(pace)),crew::orange,0,{},false);
        const auto& m=fusion::mountsFor(0);
        const auto socket=Vector3Transform(crew::pos(m.nose),placement);
        const float service=.5f+.5f*cosf(time*.96f);
        crew::drone({2.25f+.43f*service,1.74f+.15f*sinf(time*3),-.4f+service},
                    socket,time,mint,service>.78f,cam);
        EndMode3D();
    }
};
}

int main(int argc,char** argv) {
    const bool capture=argc==3 && !std::strcmp(argv[1],"--capture");
    SetConfigFlags(FLAG_MSAA_4X_HINT|(capture?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1440,810,"Rift Wars  /  Sunrise Deck");
    if(!IsWindowReady())return 1;
    LoadArcadeFont();
    SetTargetFPS(capture?0:60);
    Deck deck;
    bool ok=deck.init();
    if(ok&&capture) {
        BeginDrawing();deck.draw();rlDrawRenderBatchActive();
        auto frame=LoadImageFromScreen();
        ok=ExportImage(frame,argv[2]);UnloadImage(frame);EndDrawing();
    } else if(ok) {
        SetWindowMinSize(850,480);
        while(!WindowShouldClose()) {
            deck.move();
            BeginDrawing();deck.draw();EndDrawing();
        }
    }
    deck.release();
    UnloadArcadeFont();
    CloseWindow();
    return ok?0:1;
}
