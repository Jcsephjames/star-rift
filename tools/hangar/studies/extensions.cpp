// Standalone panoramic hangar study. No game state or pilot data is loaded.
#include "flightCrew.hpp"
#include "../deckScene.hpp"
#include <cstring>

namespace {
using namespace hangarPreview;
using fusion::rig::beam;
using fusion::rig::box;
using fusion::rig::arc;
using fusion::rig::X;
using fusion::rig::Y;
using fusion::rig::Z;

constexpr Color iron{38,55,70,255}, panel{56,78,92,255}, rail{96,124,138,255}, night{10,18,29,255};
constexpr Color honey{255,190,88,255}, rose{255,101,128,255}, sky{97,228,255,255};
// Three bays occupy the same floor plan. The raised gallery bridges the
// launch aperture while the two side bays face the active pad.
struct Room {
    Vector3 position;
    float yaw,scale;
    Vector2 aim;
};
constexpr Room rooms[]={
    {{-4.87f,0,-1.59f},52.f,.79f,{-1,0}},
    {{0,2.83f,-5.33f},0,.79f,{0,1}},
    {{4.87f,0,-1.59f},-52.f,.79f,{1,0}}
};
constexpr const char* names[]={"Crew lounge","Honours gallery","Test bay"};
constexpr const char* slugs[]={"crew-lounge","honours-gallery","test-bay"};
constexpr const char* plaques[][2]={{"JUKEBOX","FLIGHT RECORDER"},{"TROPHIES","CAPTAIN ARCHIVE"},{"ENGINEERING","SIMULATOR"}};
constexpr Color accents[]={rose,honey,sky};

void halo(Vector3 p,Vector3 u,Vector3 v,Color c,float amount) {
    BeginBlendMode(BLEND_ADDITIVE);
    rlDisableDepthMask();
    crew::glow(p,u,v,Fade(c,amount));
    EndBlendMode();
    rlEnableDepthMask();
}
void disc(Vector3 p,float r,float depth,Color c) {
    DrawCylinderEx(p-Z*depth,p,r,r,32,c);
}
void band(Vector3 p,float r,float width,Color c,float start=0,float length=2*PI) {
    arc(p,r,width,.025f,c,start,length,X,Y);
}
void display(Texture t,Vector3 p,float w,float h) {
    rlPushMatrix();rlTranslatef(p.x,p.y,p.z);
    screen(t,w,h);rlPopMatrix();
}
void centre(const char* text,int x,int y,int size,Color c) {
    DrawArcadeText(text,x-ArcadeWidth(text,size)/2,y,size,c);
}

struct Graphics : DeckScene {
    RenderTexture signs[3][2]{};
    RenderTexture replay=LoadRenderTexture(642,358), reactor=LoadRenderTexture(642,358);
    RenderTexture portraits=LoadRenderTexture(920,472);
    Model ship=LoadModel("assets/flight-deck/cinder-kestrel.glb");
    Vector3 centreShip{};
    Matrix transform{};

    bool init() {
        if(!IsModelValid(ship)||!floor.id||!walls[0].id||!replay.id||!reactor.id||!portraits.id) return false;
        flightCrew::load();
        const Texture captains[]={captainWardPortrait,captainRuskPortrait,captainVexPortrait};
        for(auto face:captains) if(!face.id) return false;
        livery.setup(ship);
        const auto extents=GetModelBoundingBox(ship);
        const auto pivot=(extents.min+extents.max)*.5f;
        half=(extents.max-extents.min)*.5f;
        const float scale=2.19f/std::max(half.x,half.z);
        half=half*scale;
        centreShip={0,.48f+half.y,0};
        transform=MatrixMultiply(MatrixTranslate(-pivot.x,-pivot.y,-pivot.z),MatrixScale(scale,scale,scale));
        transform=MatrixMultiply(transform,MatrixRotateY(215.f*DEG2RAD));
        transform=MatrixMultiply(transform,MatrixTranslate(0,centreShip.y,0));
        instruments.printName("Cinder Kestrel");
        for(auto target:{replay,reactor,portraits}) SetTextureFilter(target.texture,TEXTURE_FILTER_BILINEAR);
        for(int i=0;i<3;i++) {
            for(auto& panel:signs[i]) {
                panel=LoadRenderTexture(576,80);
                if(!panel.id)return false;
                SetTextureFilter(panel.texture,TEXTURE_FILTER_BILINEAR);
            }
            titles(i);
        }
        BeginTextureMode(portraits);
        ClearBackground(night);
        constexpr const char* tags[]={"WARD","RUSK","VEX"};
        constexpr Color colours[]={mint,honey,rose};
        for(int i=0;i<3;++i) {
            int x=12+303*i;
            DrawRectangle(x,9,288,454,iron);
            DrawRectangle(x,9,288,9,colours[i]);
            auto face=captains[i];
            DrawTexturePro(face,{0,0,float(face.width),float(face.height)},
                {float(x),38,288,288},{},0,WHITE);
            centre(tags[i],x+144,340,43,frost);
            for(int j=0;j<3;j++) DrawRectangle(x+98+34*j,418,25,9,colours[i]);
        }
        EndTextureMode();
        return true;
    }
    void unload() {
        DeckScene::unload();
        if(ship.meshCount) {
            Texture tex=ship.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;
            if(tex.id!=rlGetTextureIdDefault())UnloadTexture(tex);
            UnloadModel(ship);
        }
        flightCrew::unload();
        for(auto target:{replay,reactor,portraits})UnloadRenderTexture(target);
        for(auto& room:signs) for(auto sign:room) UnloadRenderTexture(sign);
    }
    void titles(int view) const {
        for(int i=0;i<2;i++) {
            BeginTextureMode(signs[view][i]);
            ClearBackground(night);
            centre(plaques[view][i],288,11,55,frost);
            EndTextureMode();
        }
    }
    void flightPath(float t) const {
        BeginTextureMode(replay);
        ClearBackground({6,27,44,255});
        for(int i=0;i<642;i+=40)DrawLine(i,0,i,358,iron);
        for(int i=0;i<358;i+=40)DrawLine(0,i,642,i,iron);
        auto point=[](float a){return Vector2{320+201*cosf(a)+53*cosf(3*a),152+99*sinf(a*2)};};
        const float tick=t*.44f;
        for(int i=0;i<128;i++)DrawLineEx(point(tick-i*PI/64),point(tick-(i+1)*PI/64),
                                           5,i<78?mint:panel);
        DrawCircleV(point(tick),11,WHITE);
        for(float turn:{.8f,3.8f,5.f})DrawRing(point(turn),9,15,0,360,18,honey);
        DrawRectangle(32,309,578,8,rail);
        const int progress=int(fmodf(t*.12f,1.f)*578);
        DrawRectangle(32,309,progress,8,mint);
        DrawCircle(32+progress,313,12,WHITE);
        EndTextureMode();
    }
    void diagnostics(float t) const {
        BeginTextureMode(reactor);
        ClearBackground({8,27,39,255});
        DrawArcadeText("REACTOR",34,18,41,sky);
        for(int i=0;i<4;i++) {
            const float value=.63f+.25f*sinf(t*.9f+2*i);
            for(int j=0;j<14;j++)
                DrawRectangle(35+21*j,111+i*53,16,29,j<14*value?(i==1?honey:mint):iron);
        }
        for(int i=1;i<4;i++)DrawRing({484,177},i*39-4,i*39,0,360,56,panel);
        for(int i=0;i<3;i++)DrawRing({484,177},89,117,t*54+i*120,t*54+i*120+91,28,sky);
        DrawCircle(484,177,38,frost);
        EndTextureMode();
    }
};

// Both counters share a continuous sill, a pressure door frame and ceiling
// rails that project over the deck. The setback is deep enough for a crew walk.
void shell(const Graphics& g,int view,float hot) {
    const Color accent=accents[view];
    const Color trim=ColorLerp(accent,WHITE,hot*.45f);
    const Color inner[]={Color{48,30,46,255},Color{35,42,59,255},Color{26,52,61,255}};
    DrawCube({0,2.74f,-.64f},6.56f,5.50f,1.1f,night);
    // Continue the outboard wall past both side rooms.
    for(float d:{-1.f,1.f}){
        if(view==1 || (view==0 ? d>0 : d<0)) continue;
        DrawCube({d*4.6f,2.6f,-.64f},2.94f,5.22f,.44f,iron);
        for(int i=0;i<7;++i) {
            float y=.42f+.61f*i;
            DrawCube({d*4.19f,y,-.39f},1.98f,.55f,.12f,night);
            DrawCube({d*4.19f,y,-.319f},1.83f,.45f,.05f,bay::steel);
            DrawCube({d*4.19f,y+.15f,-.281f},1.71f,.04f,.05f,panel);
        }
        DrawCylinderEx({d*3.49f,0,-.13f},{d*3.49f,4.9f,-.13f},.123f,.123f,12,rail);
        for(int i=0;i<7;++i)
            DrawCylinder({d*3.49f,.19f+.70f*i,-.13f},.157f,.157f,.13f,12,bay::steel);
        DrawCube({d*4.81f,2.13f,-.20f},.16f,4.28f,.32f,panel);
        DrawCube({d*4.81f,2.37f,-.01f},.033f,2.21f,.09f,bay::lamp);
    }
    DrawCube({0,1.56f,-.052f},5.91f,3.1f,.085f,inner[view]);
    // Step down onto the patterned deck plates.
    DrawCube({0,.021f,.34f},6.4f,.04f,2.51f,night);
    for(int i=0;i<3;i++){
        const float z=1.2f-i*.23f;
        DrawCube({0,.05f+i*.082f,z},6.f,.105f,.30f,iron);
        DrawCube({0,.096f+i*.082f,z+.15f},5.92f,.017f,.022f,i==2 ? trim:rail);
        for(int j=-3;j<=3;j++)
            DrawCube({j*.82f,.104f+i*.082f,z},.76f,.006f,.20f,panel);
    }
    DrawCube({0,.125f,.34f},6.0f,.26f,.76f,iron);
    for(int i=0;i<14;i++) DrawCube({-2.73f+.42f*i,.262f,.39f},.398f,.008f,.77f,panel);
    for(float dir:{-1.f,1.f}) {
        const float x=dir*3;
        DrawCube({x,2.47f,.17f},.42f,5.08f,1.02f,iron);
        DrawCube({x,1.68f,.70f},.31f,3.35f,.12f,panel);
        DrawCube({x,.34f,.70f},.54f,.62f,.32f,bay::steel);
        DrawCube({x,1.85f,.78f},.075f,1.86f,.043f,trim);
        for(int j=0;j<4;j++)DrawCube({x,.72f+.133f*j,.79f},.24f,.043f,.032f,night);
        beam({x,2.68f,.57f},{dir*2.22f,3.49f,.57f},.31f,.42f,iron);
        DrawCube({x,4.04f,.74f},.37f,.35f,.25f,rail);
        DrawCube({x,4.06f,.89f},.19f,.045f,.04f,trim);
        halo({x,1.89f,.82f},X*.26f,Y*1.57f,accent,.22f+hot*.12f);
    }
    DrawCube({0,3.34f,.32f},6.03f,.43f,.86f,iron);
    DrawCube({0,3.15f,.78f},5.63f,.065f,.04f,trim);
    for(int i=0;i<7;i++){
        float x=-2.49f+i*.83f;
        DrawCube({x,3.37f,.75f},.74f,.24f,.032f,night);
        for(int j=-2;j<=2;++j)DrawCube({x+.135f*j,3.37f,.785f},.05f,.19f,.04f,panel);
    }
    for(float y:{3.65f,3.84f,4.03f})DrawCylinderEx({-3,y,.09f},{3,y,.09f},.079f,.079f,9,y>4?rail:panel);
    DrawCube({0,4.40f,.34f},6.25f,.22f,1.24f,bay::steel);
    for(int i=-3;i<=3;i++)DrawCube({i*.84f,4.25f,.86f},.57f,.06f,.08f,bay::lamp);
    for(int i=0;i<2;i++) {
        float x=i?1.38f:-1.38f;
        DrawCube({x,2.79f,.12f},2.59f,.52f,.35f,panel);
        DrawCube({x,2.79f,.31f},2.51f,.42f,.05f,night);
        display(g.signs[view][i].texture,{x,2.79f,.34f},2.39f,.336f);
        DrawCube({x,2.54f,.18f},2.22f,.04f,.33f,trim);
        halo({x,2.53f,.38f},X*1.52f,Y*.24f,accent,.23f+hot*.15f);
        halo({x,.05f,1.42f},X*1.88f,Z*(-1.12f),accent,.32f+hot*.22f);
    }
}

// A music cabinet and replay head are built into a single banquette.
void lounge(const Graphics& g,float t) {
    constexpr Color velvet{126,50,66,255},brass{217,131,74,255};
    const float beat=.5f+.5f*sinf(t*5.6f);
    const Vector3 p{-1.36f,1.59f,.25f};
    DrawCube(p-Z*.16f,2.51f,1.62f,.18f,night);
    for(float s:{-1.f,1.f}) {
        const auto c=p+X*s*.94f;
        DrawCube(c,.51f,1.56f,.29f,iron);
        for(float y:{.35f,-.27f}){
            const auto a=c+Y*y+Z*.19f;
            disc(a,.224f,.048f,night);band(a+Z*.001f,.202f,.019f,brass);
            disc(a+Z*(.012f+.036f*beat),.091f,.05f,rose);
        }
        for(int i=0;i<3;i++)DrawCube(c- Y*(.59f+i*.065f)+Z*.15f,.36f,.024f,.02f,rail);
    }
    const auto discCentre=p+Y*.155f;
    disc(discCentre,.566f,.072f,night);
    for(int i=0;i<7;i++)band(discCentre+Z*.02f,.51f-i*.044f,.011f,iron);
    band(discCentre+Z*.03f,.558f,.04f,rose);
    band(discCentre+Z*.045f,.475f,.018f,honey,t*2,1.18f);
    disc(discCentre+Z*.05f,.182f,.036f,honey);
    disc(discCentre+Z*.075f,.052f,.034f,night);
    for(int i=0;i<21;i++) {
        float h=.07f+.16f*std::abs(sinf(i*.62f+t*3))*(.53f+.47f*beat);
        DrawCube(p+Vector3{(i-10)*.059f,-.65f+h*.5f,.04f},.043f,h,.026f,i%3?honey:rose);
    }
    halo(discCentre+Z*.11f,X*.83f,Y*.87f,rose,.17f+.14f*beat);
    DrawCube({1.38f,1.60f,.12f},2.53f,1.73f,.24f,panel);
    display(g.replay.texture,{1.38f,1.67f,.245f},2.33f,1.30f);
    for(int i=0;i<3;i++)DrawCube({1.36f+.18f*i,.916f,.249f},.136f,.034f,.015f,i?rail:mint);
    for(int i=0;i<6;i++){
        const float x=-2.26f+.90f*i;
        DrawCube({x,.55f,.51f},.88f,.54f,.46f,night);
        box({x,.806f,.52f},.86f,.154f,.50f,velvet);
        DrawCube({x,.73f,.791f},.81f,.031f,.016f,brass);
    }
    crew::engineer({.16f,.19f,1.02f},-1.87f,0,0,honey,0,{},false);
}

// The central medal is a solid relief. Small vaulted display cases to either
// side house earned insignia, with the pilot dossiers behind the right rail.
void gallery(const Graphics& g,float t) {
    constexpr Color brass{191,133,77,255},bone{255,237,181,255};
    for(int i=0;i<3;i++) {
        const float x=-1.40f+.79f*(i-1);
        const float y=i==1?1.72f:1.52f;
        Vector3 c{x,y,.36f};
        DrawCube({x,1.42f,.10f},.744f,2.01f,.20f,i==1?Color{95,50,47,255}:iron);
        for(float s:{-1.f,1.f}) {
            DrawCube({x+s*.316f,1.42f,.204f},.022f,2,.012f,brass);
            beam({x+s*.18f,y-.11f,.268f},{x+s*.089f,y-.64f,.267f},.032f,.125f,brass);
        }
        DrawCube({x,2.28f,.24f},.56f,.041f,.21f,bone);
        const float r=i==1?.355f:.283f;
        disc(c,r,.12f,brass);disc(c+Z*.02f,r*.87f,.04f,night);
        band(c+Z*.038f,r*.95f,.024f,honey);
        int points=4+i;
        for(int j=0;j<points;j++) {
            float a=j*2*PI/points;
            auto spoke=Vector3{sinf(a),cosf(a),0};
            beam(c+Z*.051f,c+Z*.06f+spoke*(r*.8f),.056f,.18f,honey,.05f);
        }
        disc(c+Z*.087f,r*.27f,.05f,bone);
        halo(c+Z*.131f,X*.57f,Y*.63f,honey,.22f);
        DrawCube({x,.77f,.26f},.60f,.15f,.12f,brass);
        for(int j=0;j<=i;j++) DrawCube({x+.10f*(j-i*.5f),.77f,.33f},.075f,.052f,.01f,bone);
    }
    DrawCube({1.31f,1.63f,.07f},2.91f,1.67f,.20f,panel);
    display(g.portraits.texture,{1.31f,1.63f,.177f},2.79f,1.43f);
    const float line=1.64f+.61f*sinf(.76f*t);
    halo({1.31f,line,.187f},X*1.5f,Y*.049f,sky,.18f);
    DrawCube({0,.36f,.85f},5.89f,.24f,1.8f,iron);
    DrawCube({0,.495f,.84f},5.89f,.046f,1.8f,rail);
    for(int i=0;i<2;i++){
        const float x=i?1.55f:-1.55f;
        for(int j=-1;j<=1;j++)DrawCube({x+1.20f*j,.724f,1.68f},.04f,.46f,.04f,brass);
        for(float y:{.66f,.93f})DrawCube({x,y,1.68f},2.45f,.035f,.06f,honey);
    }
    for(float y:{.66f,.93f})DrawCube({0,y,1.68f},.71f,.035f,.06f,honey);
    crew::engineer({-.02f,.52f,1.13f},2.3f,0,0,sky,0,{},false);
}

void lab(const Graphics& g,float t) {
    DrawCube({-1.40f,1.71f,.108f},2.41f,1.44f,.21f,panel);
    display(g.reactor.texture,{-1.40f,1.73f,.218f},2.21f,1.23f);
    // Overhead inspection crane, linear rail and service bench.
    for(float z:{.45f,1.15f})DrawCube({-1.46f,2.49f,z},2.58f,.076f,.115f,rail);
    for(float x:{-2.68f,-.24f}) {
        beam({x,2.44f,1.19f},{x,2.44f,.09f},.08f,.12f,honey);
        beam({x,2.42f,1.13f},{x,2.96f,.22f},.08f,.09f,iron);
    }
    for(int i=0;i<3;i++) {
        float x=-2.24f+.84f*i;
        box({x,.645f,.48f},.81f,.75f,.76f,iron);
        DrawCube({x,.73f,.868f},.64f,.26f,.029f,panel);
        DrawCube({x,.80f,.887f},.44f,.038f,.02f,bay::lamp);
    }
    DrawCube({-1.41f,1.026f,.58f},2.62f,.095f,1.07f,rail);
    for(int i=0;i<16;i++)DrawCube({-2.57f+.156f*i,.997f,1.126f},.077f,.071f,.018f,night);
    for(int i=0;i<3;i++) {
        DrawCube({-1.45f,1.091f,.73f+.099f*i},1.88f,.033f,.067f,iron);
    }
    const float x=-1.49f+.68f*sinf(t*.74f);
    const Vector3 carriage{x,2.39f,.83f};
    box(carriage,.31f,.21f,.94f,honey);
    const float height=1.45f+.24f*sinf(t*1.7f);
    DrawCylinder({x,height,.83f},.064f,.061f,2.31f-height,10,rail);
    DrawCylinder({x,height-.07f,.83f},.045f,.11f,.17f,10,honey);
    DrawCylinder({x,1.09f,.83f},.009f,.01f,height-1.15f,7,sky);
    halo({x,1.107f,.83f},X*.49f,Y*.33f,sky,.71f);
    // The simulator gimbals rotate around a bolted-in flight seat.
    Vector3 c{1.43f,1.44f,.74f};
    DrawCylinder({c.x,.28f,c.z},.81f,.97f,.19f,32,iron);
    DrawCylinder({c.x,.47f,c.z},.72f,.79f,.063f,32,sky);
    DrawCylinder({c.x,.53f,c.z},.70f,.72f,.033f,32,night);
    for(float s:{-1.f,1.f}) {
        DrawCube({c.x+s*1.025f,.84f,c.z},.18f,1.22f,.45f,panel);
        disc(c+X*s*1.025f+Z*.25f,.143f,.53f,iron);
        disc(c+X*s*1.025f+Z*.27f,.07f,.029f,honey);
    }
    for(int j=0;j<2;j++){
        float angle=(j?1:-1)*(.39f+.28f*sinf(t*.74f));
        const auto u=Vector3{cosf(angle),0,sinf(angle)};
        float radius=1.03f-.13f*j;
        arc(c,radius,.098f,.121f,panel,0,2*PI,u,Y);
        arc(c+Vector3{-sinf(angle),0,cosf(angle)}*.067f,radius-.019f,.031f,.02f,sky,.14f+t*.35f,4.21f,u,Y);
    }
    box(c+Vector3{0,-.23f,-.08f},.50f,.81f,.19f,night);
    box(c+Vector3{0,.18f,-.08f},.39f,.24f,.18f,honey);
    for(int j=0;j<4;++j)DrawCube(c+Vector3{0,-.07f-.103f*j,.021f},.32f,.078f,.04f,iron);
    box(c+Vector3{0,-.54f,.12f},.57f,.15f,.50f,panel);
    for(float s:{-1.f,1.f}){
        box(c+Vector3{.29f*s,-.36f,.20f},.105f,.10f,.38f,rail);
        DrawCube(c+Vector3{.29f*s,-.21f,.33f},.051f,.28f,.05f,night);
        DrawCube(c+Vector3{.29f*s,-.087f,.33f},.08f,.07f,.08f,rose);
    }
    halo(c+Z*.55f,X*1.28f,Y*1.26f,sky,.15f);
    crew::engineer({-.51f,.10f,1.27f},-2.21f,0,0,honey,0,{},false);
}


// The gallery sits on a pair of launch pylons. A continuous access walk
// meets the upper service rails of the side bays, leaving the lane open.
void structure() {
    DrawCube({0,2.82f,-5.24f},6.72f,.24f,2.68f,iron);
    DrawCube({0,2.76f,-3.89f},6.70f,.08f,.075f,panel);
    for(int i=-3;i<=3;i++)DrawCube({.73f*i,2.697f,-3.83f},.52f,.043f,.075f,bay::lamp);
    for(float side:{-1.f,1.f}) {
        const float x=side*2.87f;
        DrawCube({x,1.4f,-4.93f},.74f,2.80f,1.92f,iron);
        DrawCube({x,1.44f,-3.94f},.52f,2.77f,.20f,panel);
        DrawCube({x-side*.21f,1.32f,-3.83f},.042f,2.48f,.043f,mint);
        beam({x,2.04f,-4.18f},{x-side*.72f,2.81f,-4.18f},.34f,.46f,iron);
        beam({x,2.04f,-3.94f},{x-side*.72f,2.81f,-3.94f},.046f,.036f,bay::lamp);
        for(int j=0;j<6;j++)DrawCube({x,.32f+j*.28f,-3.815f},.21f,.094f,.062f,bay::steel);
        // Vertical circulation behind the door frame, with lit lift rails.
        DrawCube({side*3.98f,2.93f,-5.16f},1.64f,5.9f,1.56f,night);
        DrawCube({side*3.96f,3.05f,-4.23f},2.35f,.18f,1.55f,iron);
        for(float y:{3.32f,3.52f})DrawCube({side*3.82f,y,-3.54f},1.65f,.04f,.04f,rail);
        for(int k=0;k<4;k++)DrawCube({side*(3.1f+.5f*k),3.32f,-3.54f},.052f,.46f,.052f,panel);
        for(float dx:{.16f,.47f,.78f}) {
            DrawCylinder({side*(3.14f+dx),0,-4.34f},.112f,.112f,5.65f,9,panel);
            for(int k=0;k<5;k++)DrawCylinder({side*(3.14f+dx),.5f+k,-4.34f},.128f,.128f,.086f,9,rail);
        }
        // Lead the eye to the horizon down the unobstructed central taxiway.
        for(int i=0;i<9;i++) {
            float z=-3.28f-.49f*i;
            DrawCube({side*1.76f,.037f,z},.065f,.024f,.29f,i%2?bay::lamp:rail);
        }
    }
}

struct Study {
    float time=18,hot[3]{};
    Vector2 aim{},destination{},velocity{},press{},grip{};
    int hover=-1;
    bool hidden=false,held=false,dragged=false,pointer=false;

    Camera3D camera() const {
        // A continuous pan and dolly across the apron. Framing the ship and
        // each occupied room together keeps the pad in sight throughout.
        const float side=std::sqrt(aim.x*aim.x+.010f)*1.105f-.1105f,up=aim.y;
        const float aspect=float(GetScreenWidth())/GetScreenHeight();
        const float halfFov=20.35f-2.50f*side-.6f*up;
        const float vertical=2*atanf(tanf(halfFov*DEG2RAD)*std::max(1.f,1.77778f/aspect))*RAD2DEG;
        return {{-2.70f*aim.x,3.61f-.60f*side-1.36f*up,10.55f-3.27f*side-3.33f*up},
                {1.79f*aim.x,1.68f-.28f*side+.12f*up,-.10f-.50f*side-.72f*up},
                Y,vertical,CAMERA_PERSPECTIVE};
    }
    int pointing(Vector2 position) const {
        const auto ray=GetScreenToWorldRay(position,camera());
        float distance=100;
        int index=-1;
        for(int i=0;i<3;++i){
            const auto& room=rooms[i];
            const auto inv=MatrixRotateY(-room.yaw*DEG2RAD);
            const Ray local{Vector3Transform(ray.position-room.position,inv),Vector3Transform(ray.direction,inv)};
            const auto hit=GetRayCollisionBox(local,{Vector3{-3.2f,0,-.3f}*room.scale,Vector3{3.2f,3.5f,1.3f}*room.scale});
            if(hit.hit && hit.distance<distance) {distance=hit.distance;index=i;}
        }
        return index;
    }
    void pan(Vector2 offset) {
        destination.x=Clamp(destination.x+offset.x,-1.f,1.f);
        destination.y=Clamp(destination.y+offset.y,0.f,1.f);
        const float magnitude=std::abs(destination.x)+destination.y;
        if(magnitude>1)destination=destination/magnitude;
    }
    void motion(float dt) {
        time+=dt;
        // Critically damped motion starts from the current position and
        // velocity, including when the pilot changes course mid-pan.
        const float decay=expf(-9*dt);
        const auto distance=aim-destination,shift=(velocity+distance*9.f)*dt;
        aim=destination+(distance+shift)*decay;
        velocity=(velocity-shift*9.f)*decay;
        for(int i=0;i<3;i++){
            const float lit=hover==i?1.f:std::max(0.f,Vector2DotProduct(aim,rooms[i].aim));
            hot[i]=Lerp(hot[i],lit,1-expf(-dt*11.f));
        }
    }
    bool advance() {
        const float dt=std::min(.066f,GetFrameTime());
        const bool gamepad=IsGamepadAvailable(0);
        auto pad=[&](int button){return gamepad&&IsGamepadButtonPressed(0,button);};
        const Vector2 cursor=GetMousePosition();
        const float wheel=GetMouseWheelMove();
        if(Vector2LengthSqr(GetMouseDelta())>0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || wheel!=0)pointer=true;
        hover=pointer?pointing(cursor):-1;
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            held=true;dragged=false;press=cursor;grip=destination;
        }
        if(held && IsMouseButtonDown(MOUSE_BUTTON_LEFT)){
            if(Vector2Distance(cursor,press)>5)dragged=true;
            if(dragged){
                destination=grip;
                pan({(press.x-cursor.x)*2.4f/GetScreenWidth(),(cursor.y-press.y)*2.6f/GetScreenHeight()});
                hover=-1;
            }
        }
        if(held && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)){
            if(!dragged) destination=hover>=0?rooms[hover].aim:Vector2{};
            held=false;
        }
        if(wheel>0 && hover>=0)destination=Vector2Lerp(destination,rooms[hover].aim,Clamp(wheel*.38f,0,1));
        if(wheel<0)destination=destination*std::max(0.f,1+wheel*.32f);
        const auto before=destination;
        if(IsKeyPressed(KEY_ESCAPE)||pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)){
            if(Vector2LengthSqr(destination)<.001f && Vector2LengthSqr(aim)<.001f)return false;
            destination={};
        }
        if(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||pad(GAMEPAD_BUTTON_LEFT_FACE_LEFT))destination=rooms[0].aim;
        if(IsKeyPressed(KEY_UP)||IsKeyPressed(KEY_W)||pad(GAMEPAD_BUTTON_LEFT_FACE_UP))destination=rooms[1].aim;
        if(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))destination=rooms[2].aim;
        if(IsKeyPressed(KEY_DOWN)||IsKeyPressed(KEY_S)||IsKeyPressed(KEY_SPACE)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)
           ||pad(GAMEPAD_BUTTON_LEFT_FACE_DOWN))destination={};
        if(gamepad) {
            auto axis=[](int a){float x=GetGamepadAxisMovement(0,a);return std::abs(x)>.18f?x:0.f;};
            pan({axis(GAMEPAD_AXIS_LEFT_X)*dt*1.9f,-axis(GAMEPAD_AXIS_LEFT_Y)*dt*1.9f});
        }
        if(IsKeyPressed(KEY_H))hidden=!hidden;
        if(IsKeyPressed(KEY_F))ToggleBorderlessWindowed();
        if(Vector2DistanceSqr(destination,before)>0){hover=-1;pointer=false;}
        motion(dt);
        return true;
    }
    void paint(const Graphics& g) const {
        g.flightPath(time);g.diagnostics(time);fleetBay::radar(g.instruments.display,time);
        const auto cam=camera();
        ClearBackground(ink);
        BeginMode3D(cam);
        rlPushMatrix();rlTranslatef(0,-3.1f,0);bay::orbit(time);rlPopMatrix();
        bay::floor(time,mint,g.floor);bay::airlock(time,mint,g.walls[0]);
        structure();
        for(int i=0;i<3;i++){
            const auto& room=rooms[i];
            rlPushMatrix();
            rlTranslatef(room.position.x,room.position.y,room.position.z);
            rlRotatef(room.yaw,0,1,0);rlScalef(room.scale,room.scale,room.scale);
            shell(g,i,hot[i]);
            if(i==0)lounge(g,time);
            if(i==1)gallery(g,time);
            if(i==2)lab(g,time);
            rlPopMatrix();
        }
        // Retain the original paint arm and radar in the foreground rather
        // than adding two more rooms into the second tier.
        rlPushMatrix();
        rlTranslatef(0,0,1.76f);rlScalef(1,.85f,.81f);
        fleetBay::serviceRails(mint);
        rlPushMatrix();
        rlTranslatef(-.82f,0,.18f);rlScalef(.77f,.77f,.77f);
        fleetBay::workshop(mint,0);
        rlPopMatrix();
        rlTranslatef(.79f,0,.18f);rlScalef(.77f,.77f,.77f);
        g.drawTerminal();
        rlPopMatrix();
        drawPlatform(time,.22f,mint,g.instruments.stencil.texture);
        drawShadow(g.centreShip,g.half,.48f);
        g.livery.draw(g.transform,{});
        g.livery.drawEffects(g.transform,time,time-touchdown,false);
        drawCrew(time,time-touchdown,g.centreShip,g.half,mint,false,0,g.transform,cam);
        EndMode3D();
        const float alpha=1-ramp(.52f,.94f,Vector2Length(aim));
        if(hidden || alpha<=0)return;
        int label=hover;
        if(label<0)for(int i=0;i<3;++i)if(Vector2DotProduct(aim,rooms[i].aim)>.63f)label=i;
        const auto accent=label>=0?accents[label]:mint;
        BeginMode2D({{}, {},0,GetScreenWidth()/1440.f});
        DrawRectangleGradientV(0,0,1440,87,Fade(ink,.86f*alpha),Fade(ink,0));
        for(int i=0;i<3;i++)DrawLineEx({30.f+i*11,51},{40.f+i*11,27},5,Fade(accent,alpha));
        DrawArcadeText("OPEN DECK",83,29,20,Fade(muted,alpha));
        if(label>=0) {
            DrawArcadeText("/",233,29,20,Fade(rail,alpha));
            DrawArcadeText(names[label],262,27,23,Fade(frost,alpha));
        }
        EndMode2D();
    }
};
} // namespace

int main(int argc,char** argv) {
    const bool capture=argc==3&&std::strcmp(argv[1],"--capture")==0;
    SetConfigFlags(FLAG_MSAA_4X_HINT|(capture?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1440,810,"Rift Wars  /  Open Deck");
    if(!IsWindowReady())return 1;
    SetWindowMinSize(850,480);
    SetExitKey(KEY_NULL);
    if(!capture) {
        if(char* mappings=LoadFileText("assets/input/macos-gamepad-mappings.txt")){
            SetGamepadMappings(mappings);
            UnloadFileText(mappings);
        }
    }
    SetTargetFPS(capture?0:60);
    LoadArcadeFont();
    Graphics g;
    bool ok=g.init();
    Study s;
    if(ok && capture) {
        auto shot=[&](const char* name) {
            BeginDrawing();
            s.paint(g);
            rlDrawRenderBatchActive();
            auto frame=LoadImageFromScreen();
            ok=ExportImage(frame,TextFormat("%s/%s.png",argv[2],name))&&ok;
            UnloadImage(frame);
            EndDrawing();
        };
        shot("hangar");
        for(int i=0;i<3;i++) {
            auto centre=rooms[i].position+Y*(1.55f*rooms[i].scale);
            if(s.pointing(GetWorldToScreen(centre,s.camera()))!=i)ok=false;
        }
        for(int i=0;i<3;i++) {
            s.aim=rooms[i].aim*.55f;s.hover=i;
            shot(slugs[i]);
            s.aim=rooms[i].aim;s.hot[i]=1;
            const std::string detail=std::string(slugs[i])+"-detail";
            shot(detail.c_str());s.hot[i]=0;
        }
    } else if(ok) {
        while(!WindowShouldClose()&&s.advance()){
            BeginDrawing();s.paint(g);EndDrawing();
        }
    }
    g.unload();UnloadArcadeFont();CloseWindow();
    return ok?0:1;
}
