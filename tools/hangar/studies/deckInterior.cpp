// This visual study uses the native Open Deck, its regular stations and the
// Arcade pilot's records. It has no save routine and creates no progression.
#include "../../fusion/studio.hpp"
#include "deckInteriorArt.hpp"
#include "../../cosmox/renderer.hpp"
#include "arcadeCosmox.hpp"
#include "../sound.hpp"
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "saveData.hpp"
#include <cstring>

// The standalone preview can draw a loose fitting on a table with the same
// private module renderer used for combat. This is its only translation unit.
#include "../../../src/gameplay/arcadeFittings.cpp"

void PlaySfx(SfxId) {}

namespace deckInterior {
void component(const Find& part,float x,float y,float scale,float time,bool inspect) {
    rlPushMatrix();
    rlTranslatef(x,y+.27f*scale,.083f);
    rlRotatef(166.f,0,1,0);
    rlScalef(scale,scale,scale);
    const Vector3 sun{.2f,.88f,-.4f};
    arcade3d::Fittings fitting{{sun,WHITE},0,fusion::mountsFor(0),time,0,0,nullptr,WHITE,nullptr};
    riftGear::Slot sample{part.kind,1};
    if(inspect) {sample.span=2;sample.left=1;}
    rlBegin(RL_TRIANGLES);
    fitting.module({},sample);
    rlEnd();
    rlPopMatrix();
}

void handTools(float x,float y,float z) {
    rlPushMatrix();
    rlTranslatef(x,y,z);rlRotatef(-24,0,1,0);
    box(0,.029f,0,.038f,.038f,.4f,trim);
    box(0,.032f,.128f,.072f,.059f,.208f,hot);
    for(float side:{-1.f,1.f})box(.037f*side,.033f,-.206f,.032f,.042f,.093f,trim);
    for(int i=0;i<3;i++) {
        float px=.137f+.044f*(i%2),pz=-.1f+.108f*i;
        DrawCylinder({px,0,pz},.041f,.041f,.035f,6,slate);
        DrawCylinder({px,.035f,pz},.02f,.02f,.011f,6,black);
    }
    rlPopMatrix();
}
void wire(Vector3 a,Vector3 b,float sag,Color c) {
    Vector3 p=a;
    for(int j=1;j<=12;++j) {
        float u=j/12.f;
        auto q=Vector3Lerp(a,b,u);
        q.y-=sag*4*u*(1-u);
        DrawCylinderEx(p,q,.017f,.017f,6,c);
        p=q;
    }
}
void sampleRack(const Graphics& g,Bay b,int first,int n,float time,int hotPart) {
    const float y=b.top,spacing=std::min(1.01f,(b.width-.29f)/std::max(n,1));
    for(int j=0;j<n;++j) {
        int id=first+j;
        const bool hover=hotPart==id;
        float x=(j-(n-1)*.5f)*spacing;
        float span=std::min(.69f,spacing-.075f);
        auto colour=hover?gold:slate;
        // A small illuminated parts label is attached above each matching unit.
        box(x,y+.772f,-.339f,span+.064f,span+.071f,.115f,black);
        box(x,y+.772f,-.273f,span+.045f,span+.044f,.03f,colour);
        face(g.badges[id].texture,x,y+.772f,-.250f,span,span);
        box(x,y+.411f,-.34f,.088f,.37f,.08f,black);
        box(x,y+.05f,.073f,span+.025f,.048f,.625f,slate);
        box(x,y+.081f,.074f,span-.032f,.025f,.588f,black);
        component(g.parts[id],x,y+.093f,span*.685f,time,hover);
        box(x,y+.079f,.394f,.19f,.026f,.024f,hover?gold:mint);
        for(float s:{-1.f,1.f}) {
            const float dx=x+s*span*.38f;
            pin(dx,y+.061f,.389f,.018f,trim);
            wire({x+s*.13f,y+.31f,-.34f},{dx,y+.105f,.041f},.049f,s<0?black:rust);
        }
    }
    if(n<=2)handTools(-b.width*.5f+.26f,y+.037f,.11f);
    if(n==0) {
        for(int i=0;i<3;i++) {
            box(.2f*i,y+.092f,.08f,.152f,.103f,.22f,slate);
            box(.2f*i,y+.149f,.085f,.076f,.018f,.08f,brass);
        }
    }
    if(n<=3 && spacing*n<b.width-.52f) {
        for(int i=0;i<2;i++) {
            float x=b.width*.5f-.269f,z=-.086f+.24f*i;
            DrawCylinder({x,y+.036f,z},.086f,.089f,.21f,10,i?brass:trim);
            DrawCylinder({x,y+.247f,z},.066f,.071f,.044f,10,black);
            DrawCylinder({x,y+.296f,z},.035f,.034f,.041f,8,trim);
        }
    }
}
void sideRoom(const Graphics& g,int side,bool deep,float time,int hotPart,Color accent) {
    const auto b=bayAt(side,deep);
    // Brace the outboard upright against the same service gallery as the
    // existing wall lights. The rear aisle remains open for the tow cart.
    const float edge=side*(b.width*.5f-.035f);
    for(float y:{.28f,2.81f}) {
        auto foot=b.at(edge,y,-.47f);
        auto wall=Vector3{side*8.65f,y,foot.z};
        fusion::rig::beam(foot,wall,.17f,.18f,iron);
        fusion::rig::beam(foot+Vector3{0,.045f,.105f},wall+Vector3{0,.045f,.105f},.033f,.041f,trim);
        if(y>2)fusion::rig::beam(foot-Vector3{0,.66f,0},Vector3Lerp(foot,wall,.58f),.124f,.12f,slate);
    }
    b.enter();
    box(0,.008f,0,b.width+.35f,.018f,1.35f,bay::shadow);
    bench(b,accent,deep);
    if(side==1)recordScreen(g,b.width,b.top+1.895f);
    else if(!deep)wallMount(g,b.width,b.top+1.87f,false);
    else {
        // In the second layout this whole bay belongs to the mechanics.
        // A slotted rack of conduit, reels and test leads sits over the modules.
        box(0,2.98f,-.45f,b.width-.08f,1.08f,.18f,black);
        for(int i=0;i<4;i++) {
            float y=2.67f+.186f*i;
            DrawCylinderEx({-1.49f,y,-.265f},{1.49f,y,-.265f},.058f,.058f,10,i==1?rust:slate);
        }
        for(float x:{-1.20f,.0f,1.20f})box(x,2.99f,-.199f,.085f,.96f,.073f,trim);
        for(float x:{-.65f,.65f}) {
            pin(x,3.01f,-.216f,.376f,iron);
            pin(x,3.01f,-.182f,.276f,x>0?rust:slate);
            pin(x,3.01f,-.151f,.10f,trim);
            wire({x-.18f,2.94f,-.1f},{x+.59f,3.19f,-.093f},.436f,x>0?hot:light);
        }
    }
    int count=int(g.parts.size()),left=deep?count:(count+1)/2;
    if(deep && side>0) {
        wallMount(g,b.width,b.top+.655f,true);
        handTools(-.97f,b.top+.04f,.12f);
        for(int i=0;i<3;i++) {
            float x=.72f+i*.216f;
            box(x,b.top+.081f,.12f,.159f,.081f,.27f,iron);
            box(x,b.top+.133f,.15f,.108f,.027f,.20f,brass);
        }
    } else sampleRack(g,b,side<0?0:left,side<0?left:count-left,time,hotPart);
    if(deep) {
        box(0,3.61f,-.28f,b.width+.17f,.15f,.75f,slate);
        box(0,3.592f,.106f,b.width-.23f,.032f,.04f,accent);
        for(float end:{-1.f,1.f}) {
            for(int j=0;j<3;j++)box(end*(b.width*.5f-.06f),3.69f+.161f*j,-.54f,.093f,.21f,.16f,iron);
            box(end*(b.width*.5f-.028f),2.012f,-.29f,.172f,3.04f,.38f,iron);
            box(end*(b.width*.5f-.028f),2.68f,-.089f,.055f,1.35f,.043f,trim);
        }
    }
    rlPopMatrix();
}

struct Preview {
    fusion::Fleet fleet;
    DeckScene deck;
    Graphics g;
    cosmox::CoatedHull coating;
    Soundtrack sound;
    bool deep=false, original=false, hidden=false, exit=false, victory=true, silent=false;
    int inspect=0,hover=0,hotPart=-1,pressed=0;
    float sideView=0,ambient=17.65f;
    Vector2 down{};
    bool dragging=false,overTrophy=false;
    void refit(int hull) {
        deck.prepare(hull,fleet.models);
        const auto& alias=arcadeCosmox::nickname(hull);
        deck.instruments.printName(alias.empty()?fusion::mountsFor(hull).name:alias.c_str());
        const auto* look=arcadeCosmox::equipped(hull);
        auto standard=cosmox::factoryPaint(hull);
        auto& paint=look?*look:standard;
        if(look)coating.prepare(hull,fleet.models[hull]);
        deck.livery.engine(paint.colors[4],look && look->victory==1,paint.victoryColor);
        g.sew(deck.faction);
    }
    bool load(bool capture) {
        silent=capture;
        if(!fleet.load())return false;
        g.load();
        deck.docks.enabled=true;
        deck.time=ambient;
        deck.flightMode=riftGear::cardsEnabled?0:1;
        SetTextureFilter(deck.instruments.display.texture,TEXTURE_FILTER_BILINEAR);
        refit(starshipType>=0 && starshipType<MAX_SHIPS && IsShipUnlocked(starshipType)?starshipType:0);
        if(!silent)sound.load();
        return true;
    }
    void unload() {
        if(!silent)sound.unload();
        coating.unloadShader();g.unload();deck.unload();fleet.unload();
    }
    Camera3D camera() const {
        auto cam=deck.camera();
        int side=sideView<0?-1:1;
        float t=ramp(0,1,fabsf(sideView));
        if(!original) {
            // A little more of the side walls, keeping the pad on its normal axis.
            cam.position+=Vector3Normalize(cam.position-cam.target)*(deep?1.45f:.76f);
        }
        if(t>0) {
            auto b=bayAt(side,deep);
            auto start=cam.position;
            cam.position=Vector3Lerp(start,b.at(0,2.27f,3.57f),t);
            cam.position.y+=sinf(t*PI)*1.98f;
            cam.target=Vector3Lerp(cam.target,b.at(0,1.94f,-.16f),t);
            cam.fovy=Lerp(cam.fovy,54.f*std::max(1.f,1.44f*GetScreenHeight()/GetScreenWidth()),t);
        }
        return cam;
    }
    void inspectSide(int side) {
        inspect=side;
        if(side) {original=false;deck.resetView();}
        dragging=false;pressed=hover=0;hotPart=-1;
    }
    void pick() {
        hover=0;hotPart=-1;overTrophy=false;
        if(original || dragging)return;
        auto ray=GetScreenToWorldRay(GetMousePosition(),camera());
        for(int side:{-1,1}) {
            Bay b=bayAt(side,deep);
            auto inverse=[&](Vector3 v){return Vector3RotateByAxisAngle(v,{0,1,0},-b.yaw*DEG2RAD);};
            Ray local{inverse(ray.position-Vector3{b.x,0,b.z}),inverse(ray.direction)};
            auto test=[&](Vector3 a,Vector3 c){return GetRayCollisionBox(local,{a,c}).hit;};
            if(!test({-b.width*.5f,0,-.53f},{b.width*.5f,3.62f,.51f}))continue;
            hover=side;
            if(g.kills && side==(deep?1:-1)) {
                float y=b.top+(deep?.655f:1.87f);
                overTrophy=test({-.95f,y-.49f,-.43f},{.97f,y+.49f,.04f});
            }
            int count=int(g.parts.size()),left=deep?count:(count+1)/2;
            int n=side<0?left:count-left;
            float spacing=std::min(1.01f,(b.width-.29f)/std::max(n,1));
            for(int i=0;i<n;i++) {
                float x=spacing*(i-(n-1)*.5f),w=std::min(.38f,.48f*spacing);
                if(test({x-w,b.top,-.4f},{x+w,b.top+1.14f,.39f}))hotPart=(side<0?0:left)+i;
            }
        }
    }
    void update(float dt) {
        UpdateMenuStick();
        ambient+=dt;deck.time+=dt;
        sound.update(false);
        if(BackPressed()) {
            if(inspect)inspectSide(0);
            else if(hidden)hidden=false;
            else exit=true;
            return;
        }
        if(IsKeyPressed(KEY_H)||PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB))hidden=!hidden;
        if(IsKeyPressed(KEY_TAB)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {deep=!deep;original=false;}
        if(IsKeyPressed(KEY_O)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) {
            original=!original;
            inspectSide(0);sideView=0;deck.resetView();
        }
        if(IsKeyPressed(KEY_A)||PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1))inspectSide(inspect==-1?0:-1);
        if(IsKeyPressed(KEY_D)||PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1))inspectSide(inspect==1?0:1);
        if(IsKeyPressed(KEY_R)) {inspectSide(0);deck.resetView();}
        int step=int(IsKeyPressed(KEY_RIGHT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))-
                 int(IsKeyPressed(KEY_LEFT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
        if(step) {
            for(int j=1;j<MAX_SHIPS;j++) {
                const int id=(deck.hull+MAX_SHIPS+j*step)%MAX_SHIPS;
                if(IsShipUnlocked(id)) {refit(id);break;}
            }
        }
        if(IsKeyPressed(KEY_SPACE)||ConfirmPressed()||IsKeyPressed(KEY_F)) {
            inspectSide(0);deck.resetView();deck.time=0;
            victory=!IsKeyPressed(KEY_F);sound.update(true);
        }
        sideView=std::clamp(float(inspect),sideView-dt*1.63f,sideView+dt*1.63f);
        pick();
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            down=GetMousePosition();pressed=hover;
        }
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&Vector2Distance(down,GetMousePosition())>5)dragging=true;
        if(IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if(!dragging && pressed==hover)inspectSide(hover==inspect?0:hover);
            pressed=0;dragging=false;
        }
        if(!inspect) {
            auto motion=dragging?GetMouseDelta():Vector2{};
            auto axis=[](float a){return fabsf(a)>.18f?a:0;};
            deck.orbit=Clamp(deck.orbit-motion.x*.0032f+dt*.61f*axis(PadAxis(GAMEPAD_AXIS_RIGHT_X)),-.43f,.43f);
            deck.tilt=Clamp(deck.tilt+motion.y*.008f+dt*1.5f*axis(PadAxis(GAMEPAD_AXIS_RIGHT_Y)),-1.4f,1.94f);
            deck.zoom=Clamp(deck.zoom+.34f*GetMouseWheelMove(),-1.3f,2.8f);
        }
    }
    void hud() const {
        float scale=std::min(GetScreenWidth()/1440.f,GetScreenHeight()/810.f);
        const int w=int(GetScreenWidth()/scale),h=int(GetScreenHeight()/scale);
        BeginMode2D({{},{},0,scale});
        DrawRectangleGradientV(0,0,w,86,Fade(ink,.90f),Fade(ink,0));
        for(int i=0;i<3;i++)DrawLineEx({28.f+10*i,45},{37.f+10*i,24},5,deck.accent());
        DrawArcadeText("OPEN DECK",74,22,21,frost);
        DrawArcadeText(original?"/   CURRENT":deep?"/   02    WORKSHOP":"/   01    SIDE BENCHES",234,23,20,muted);
        const char* hint=inspect?"Esc    Return to pad":"Tab    Change layout      O    Compare original";
        DrawArcadeText(hint,w-32-ArcadeWidth(hint,18),24,18,frost);
        DrawRectangleGradientV(0,h-80,w,80,Fade(ink,0),Fade(ink,.93f));
        const char* controls=inspect?"A / D    Inspect other side        Tab    Change layout        H    Hide controls":
            "A / D    Inspect benches       ← →    Ship       Drag / scroll    Camera       Space    Arrival       F    Repairs       H    Hide controls       Esc    Exit";
        textAt(controls,w/2,h-39,17,paper);
        if(hover && !dragging) {
            std::string title;
            if(hotPart>=0) {
                const auto& part=g.parts[hotPart];
                title=std::string(riftGear::name(part.kind))+"    /    "+part.pilot+"    ·    Wave "+std::to_string(part.wave);
            } else if(overTrophy)title=TextFormat("Furnace vent    /    %d confirmed %s",g.kills,g.kills==1?"kill":"kills");
            else if(hover==1)title="Personal best";
            else title=g.parts.empty()?"Workbench":"Captured technology";
            int width=ArcadeWidth(title.c_str(),18)+36;
            int x=std::clamp(int(GetMouseX()/scale),20+width/2,w-20-width/2);
            int y=std::clamp(int(GetMouseY()/scale)-60,62,h-97);
            DrawRectangleRounded({float(x-width/2),float(y),float(width),38},.26f,6,ink);
            textAt(title.c_str(),x,y+8,18,hotPart>=0?gold:mint);
        }
        EndMode2D();
    }
    void draw() const {
        const auto view=camera();
        auto paint=[&](Matrix placement,Vector3 eye,Vector3) {
            if(!original)for(int side:{-1,1}) {
                banner(g,side,ambient,deep);
                sideRoom(g,side,deep,ambient,hotPart,deck.accent());
            }
            auto look=arcadeCosmox::equipped(deck.hull);
            if(!look)return false;
            coating.draw(fleet.models[deck.hull],*look,ambient,eye,MatrixMultiply(MatrixInvert(coating.fitting),placement));
            return true;
        };
        deck.render(victory,paint,{},&view);
        if(!hidden)hud();
    }
};
} // namespace deckInterior

int main(int argc,char** argv) {
    const char* folder=nullptr;
    if(argc==3 && !strcmp(argv[1],"--capture"))folder=argv[2];
    else if(argc==2 && !strcmp(argv[1],"--build-only"))return 0;
    else if(argc!=1)return 2;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | (folder?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    InitWindow(1440,810,"Star Rift  /  Open Deck interior");
    if(!IsWindowReady())return 1;
    SetWindowMinSize(880,495);SetExitKey(KEY_NULL);SetTargetFPS(60);
    LoadArcadeFont();LoadGameData();
    deckInterior::Preview preview;
    bool ok=preview.load(folder!=nullptr);
    if(ok && folder) {
        std::printf("Furnace %d / PB %d / captures %zu\n",preview.g.kills,GetBestRiftScore(),preview.g.parts.size());
        for(auto& part:preview.g.parts)std::printf("%s / %s\n",riftGear::name(part.kind),part.pilot.c_str());
        auto photo=[&](const char* file,int side) {
            preview.sideView=preview.inspect=side;
            BeginDrawing();preview.draw();rlDrawRenderBatchActive();
            auto frame=LoadImageFromScreen();
            ok=ExportImage(frame,TextFormat("%s/%s.png",folder,file))&&ok;
            UnloadImage(frame);EndDrawing();
        };
        photo("controls",0);
        preview.hidden=true;photo("side-benches",0);
        photo("port",-1);photo("starboard",1);
        preview.deep=true;
        photo("workshop",0);photo("parts",-1);photo("records",1);
        preview.original=true;photo("original",0);
    } else if(ok) {
        while(!WindowShouldClose()&&!preview.exit) {
            preview.update(std::min(GetFrameTime(),.05f));
            BeginDrawing();preview.draw();EndDrawing();
        }
    }
    preview.unload();UnloadArcadeFont();CloseWindow();
    return ok?0:1;
}
