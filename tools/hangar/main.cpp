#include "../fusion/studio.hpp"
#define HANGAR_DESIGN_PREVIEW
#include "deckScene.hpp"
#include "sound.hpp"
#include "arcadeInput.hpp"
#include "globals.hpp"
#include "saveData.hpp"
#include "gameCanvas.hpp"
#include "flightDeck.hpp"
#include "audio.hpp"
#include <cstring>
#include <vector>

// This standalone preview runs its own soundtrack, outside the game's audio mixer.
void PlaySfx(SfxId) {}

namespace hangarPreview {
struct Return {
    RiftRunEntry flight;
    bool sample=false;
};

// Read the game's actual records. Supply a marked example only for a missing outcome.
std::vector<Return> returns() {
    std::vector<Return> list;
    bool won=false, lost=false;
    for (int i=0;i<GetRunHistoryCount(RunHistoryMode::RIFT);++i) {
        const auto* entry=GetRiftRunHistoryEntry(i);
        if (!entry || entry->wingLeaderChallenge || entry->wave<1 ||
            entry->shipType<0 || entry->shipType>=int(fusion::mounts.size())) continue;
        list.push_back({*entry});
        if (entry->victory) won=true;
        else lost=true;
    }
    if (!won) list.push_back({{starshipType,59,787,652500,5,23887,1581.7f,2502,true,false,0,{}},true});
    if (!lost) list.push_back({{starshipType,14,128,77600,5,4103,312.8f,765,false,false,0,{}},true});
    return list;
}

struct Scene : DeckScene {
    fusion::Fleet fleet;
    std::vector<Return> records=returns();
    int selected=0;
    bool hidden=false, log=false, padHints=ArcadePad()>=0;
    const RiftRunEntry& flight() const { return records[selected].flight; }
    void select(int index, int previewHull=-1) {
        selected=(index+int(records.size()))%int(records.size());
        prepare(previewHull<0 ? flight().shipType : previewHull,fleet.models);
        instruments.print(flight(),fusion::mountsFor(hull).name,
                          records[selected].sample || hull!=flight().shipType);
        time=0;
        log=false;
    }

    void bringToPad(int id) {
        if(!IsShipUnlocked(id)) return;
        docks.enabled=true;
        docks.setPersonalBest(GetBestRiftScore());
        select(selected,id);
        time=touchdown+12.35f;
    }

    void changeHull(int step) {
        const int count=int(fusion::mounts.size());
        select(selected,(hull+step+count)%count);
    }

    void switchOutcome() {
        for (int i=1;i<=int(records.size());++i) {
            const int next=(selected+i)%int(records.size());
            if (records[next].flight.victory!=flight().victory) {
                select(next,hull==flight().shipType ? -1 : hull);
                return;
            }
        }
    }

    void draw() const {
        render(flight().victory,[](Matrix,Vector3,Vector3){return false;});
    }
    void unload() {
        DeckScene::unload();
        fleet.unload();
    }
};

struct FleetControls : ShipSlide {
    FlightDeck yard;
    RenderTexture2D canvas{};
    bool open=false;
    int pressed=-1;
    Vector2 start{};
    float scale=1;
    Rectangle destination{};

    struct Toolbar {
        const float w=float(GetScreenWidth()),h=float(GetScreenHeight());
        Rectangle design(int i) const {return {18+float(i)*45,15,40,38};}
        Rectangle growth() const {return {w-217,15,199,38};}
        Rectangle ship(int side) const {return {w*.5f-25+side*148,h-61,50,42};}
        Rectangle yard() const {return {w-199,h-61,181,42};}
        Rectangle arrival() const {return {19,h-61,164,42};}
        bool over(Rectangle r) const {return CheckCollisionPointRec(GetMousePosition(),r);}
    };

    void enter(int id) {
        if (!canvas.id) {
            canvas=LoadRenderTexture(gameCanvas::width,gameCanvas::height);
            SetTextureFilter(canvas.texture,TEXTURE_FILTER_BILINEAR);
        }
        yard.OpenPicker(id);
        open=true;
        pressed=-1;
    }
    void unload() {
        yard.Unload();
        if(canvas.id) UnloadRenderTexture(canvas);
    }
    void updateFrame() {
        scale=std::min(float(GetScreenWidth())/screenWidth,float(GetScreenHeight())/screenHeight);
        destination={(GetScreenWidth()-screenWidth*scale)*.5f,(GetScreenHeight()-screenHeight*scale)*.5f,
                     screenWidth*scale,screenHeight*scale};
        SetMouseOffset(-int(destination.x),-int(destination.y));
        SetMouseScale(1/scale,1/scale);
    }
    void updateYard(Scene& s) {
        updateFrame();
        if(yard.Update()) {
            SetMouseOffset(0,0);
            SetMouseScale(1,1);
            if(yard.PickedShip()>=0)s.bringToPad(yard.PickedShip());
            open=false;
        } else yard.RenderPreviews();
    }
    bool update(Scene& s) {
        if(open) { updateYard(s); return true; }
        if(BackPressed()) return false;
        if(ArcadePad()<0 || GetKeyPressed()!=0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
           Vector2LengthSqr(GetMouseDelta())>1 || GetMouseWheelMove()!=0) s.padHints=false;
        if(GetGamepadButtonPressed()>0 || menuStickPress!=GAMEPAD_BUTTON_UNKNOWN ||
           fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_X))>.16f || fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_Y))>.16f)
            s.padHints=true;
        if(IsKeyPressed(KEY_H)||PadPressed(GAMEPAD_BUTTON_MIDDLE_LEFT)) s.hidden=!s.hidden;
        const Toolbar bar;
        const auto mouse=GetMousePosition();
        auto click=[&](Rectangle r){return !s.hidden && bar.over(r)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);};
        auto& d=s.docks;
        for(int i=0;i<4;++i) if(click(bar.design(i))||IsKeyPressed(KEY_ONE+i))d.design=i;
        if(IsKeyPressed(KEY_TAB)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP))d.design=(d.design+1)%4;
        if(IsKeyPressed(KEY_G)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)||click(bar.growth()))
            d.activity=(d.activity+1)%4;
        if(IsKeyPressed(KEY_LEFT)||PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)||click(bar.ship(-1)))startMove(s,-1);
        if(IsKeyPressed(KEY_RIGHT)||PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)||click(bar.ship(1)))startMove(s,1);
        if(incoming>=0) { pressed=-1;move(s,std::min(.1f,GetFrameTime()),[&](int id){s.bringToPad(id);});return true; }
        if(IsKeyPressed(KEY_R)||PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB))s.resetView();
        if(IsKeyPressed(KEY_SPACE)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)||click(bar.arrival())) {s.time=0;s.resetView();}
        const auto ray=GetScreenToWorldRay(mouse,s.camera());
        const bool pad=s.time>touchdown && GetRayCollisionBox(ray,{{-1.94f,.14f,-1.72f},{1.94f,1.93f,1.75f}}).hit;
        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            start=mouse;
            pressed=(s.hidden||(mouse.y>58&&mouse.y<bar.h-68))?(pad?1:0):-1;
        }
        const bool drag=Vector2Distance(start,mouse)>4;
        if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)&&pressed>=0&&drag) {
            pressed=0;
            const auto delta=GetMouseDelta();
            s.orbit=Clamp(s.orbit-delta.x*.005f,-.35f,.35f);
            s.tilt=Clamp(s.tilt+delta.y*.009f,-1.f,1.48f);
        }
        const float dx=PadAxis(GAMEPAD_AXIS_RIGHT_X),dy=PadAxis(GAMEPAD_AXIS_RIGHT_Y);
        if(fabsf(dx)>.16f)s.orbit=Clamp(s.orbit-dx*GetFrameTime(),-.35f,.35f);
        if(fabsf(dy)>.16f)s.tilt=Clamp(s.tilt+dy*GetFrameTime()*3,-1.f,1.48f);
        s.zoom=Clamp(s.zoom+.22f*GetMouseWheelMove(),-1.45f,2.1f);
        if(ConfirmPressed()||click(bar.yard())||(IsMouseButtonReleased(MOUSE_BUTTON_LEFT)&&!drag&&pressed==1&&pad)) {
            enter(s.hull);
            updateFrame();
        }
        return true;
    }

    void draw(const Scene& s) const {
        if(open) {
            gameCanvas::begin(canvas);
            yard.Draw();
            EndTextureMode();
            ClearBackground(ink);
            DrawTexturePro(canvas.texture,{0,0,float(canvas.texture.width),-float(canvas.texture.height)},
                           destination,{},0,WHITE);
            return;
        }
        s.draw();
        if(s.hidden)return;
        const Toolbar b;
        const Color accent=s.accent();
        const bool pad=s.padHints;
        const auto& d=s.docks;
        DrawRectangleGradientV(0,0,int(b.w),94,Fade(ink,.92f),Fade(ink,0));
        DrawRectangleGradientV(0,int(b.h)-98,int(b.w),98,Fade(ink,0),Fade(ink,.95f));
        auto button=[&](Rectangle r,const char* label,bool on=false) {
            const bool hot=b.over(r);
            DrawRectangleRounded(r,.27f,5,on?accent:hot?Color{42,64,79,255}:Fade(ink,.9f));
            DrawRectangleRoundedLines(r,.27f,5,on||hot?accent:Color{80,103,116,255});
            DrawArcadeText(label,int(r.x+(r.width-ArcadeWidth(label,17))*.5f),int(r.y+r.height*.5f)-9,17,on?ink:frost);
        };
        for(int i=0;i<4;++i)button(b.design(i),TextFormat("%d",i+1),d.design==i);
        DrawArcadeText(studies::names[d.design],213,23,20,frost);
        const int hintX=224+ArcadeWidth(studies::names[d.design],20);
        DrawArcadeText(pad?"[Y]":"[Tab]",hintX,26,15,muted);
        button(b.growth(),TextFormat("%s    %s",pad?"X":"G",studies::levels[d.activity]));
        button(b.ship(-1),pad?"LB":"←");
        button(b.ship(1),pad?"RB":"→");
        const char* hull=fusion::mountsFor(s.hull).name;
        const int size=std::min(19,19*230/std::max(1,ArcadeWidth(hull,19)));
        DrawArcadeText(hull,int((b.w-ArcadeWidth(hull,size))/2),int(b.h)-41-size/2,size,frost);
        button(b.yard(),pad?"A   Shipyard":"Enter   Shipyard");
        button(b.arrival(),pad?"↓   Land":"Space   Land");
    }
};

// The lower strip doubles as a mouse toolbar. Keep hit areas in the same
// logical coordinates as the labels, including on a resized Retina window.
struct Controls {
    float scale=std::min(GetScreenWidth()/1440.f,GetScreenHeight()/810.f);
    float width=GetScreenWidth()/scale, height=GetScreenHeight()/scale;
    Vector2 mouse=GetMousePosition()/scale;
    static constexpr int positions[]={32,226,455,680,883,1086,1275};
    Rectangle button(int index) const {
        const int end=index==6 ? 1416 : positions[index+1]-12;
        return {width*.5f-720+positions[index],height-60,float(end-positions[index]),48};
    }
    bool hover(int index) const { return CheckCollisionPointRec(mouse,button(index)); }
    bool click(int index) const { return hover(index) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
    Rectangle hullSelector() const { return {width*.5f-168,14,336,46}; }

    bool update(Scene& scene) const {
        if (ArcadePad()<0 || GetKeyPressed()!=0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
            Vector2LengthSqr(GetMouseDelta())>1 || GetMouseWheelMove()!=0) scene.padHints=false;
        if (GetGamepadButtonPressed()>0 || menuStickPress!=GAMEPAD_BUTTON_UNKNOWN ||
            fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_X))>.2f || fabsf(PadAxis(GAMEPAD_AXIS_RIGHT_Y))>.2f)
            scene.padHints=true;
        if (IsKeyPressed(KEY_H) || PadPressed(GAMEPAD_BUTTON_MIDDLE_LEFT) || (!scene.hidden && click(5))) {
            scene.hidden=!scene.hidden;
            scene.log=false;
        }
        if (BackPressed() || (!scene.hidden && click(6))) {
            if (!scene.log) return false;
            scene.log=false;
            return true;
        }
        const auto ray=GetScreenToWorldRay(GetMousePosition(),scene.camera());
        const auto base=consoleCentre;
        scene.hot=!scene.log && !scene.hidden && GetRayCollisionBox(ray,{base-Vector3{.94f,.65f,.29f},base+Vector3{.94f,.65f,.29f}}).hit;
        const bool point=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const bool overSelector=!scene.hidden && !scene.log && CheckCollisionPointRec(mouse,hullSelector());
        const int step=MenuVerticalStep();
        if (point && overSelector) scene.changeHull(mouse.x<width*.5f ? -1 : 1);
        else if (step) scene.changeHull(step);
        else if (IsKeyPressed(KEY_T) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
            (point && mouse.y<height-66 && (scene.hot || scene.log)) ||
            (!scene.hidden && click(3))) scene.log=!scene.log;
        if (IsKeyPressed(KEY_SPACE) || ConfirmPressed() || (!scene.hidden && click(0))) {
            scene.time=0;
            scene.resetView();
            scene.log=false;
        }
        if (IsKeyPressed(KEY_V) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP) || (!scene.hidden && click(1)))
            scene.switchOutcome();
        if (IsKeyPressed(KEY_RIGHT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ||
            (!scene.hidden && click(2) && mouse.x>button(2).x+button(2).width/2)) scene.select(scene.selected+1);
        if (IsKeyPressed(KEY_LEFT) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT) ||
            (!scene.hidden && click(2) && mouse.x<=button(2).x+button(2).width/2)) scene.select(scene.selected-1);
        if (IsKeyPressed(KEY_R) || PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB) || (!scene.hidden && click(4)))
            scene.resetView();
        if (!scene.log) {
            const bool drag=IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !overSelector && (scene.hidden || mouse.y<height-65);
            Vector2 move=drag ? GetMouseDelta()*.006f : Vector2{};
            const float dx=PadAxis(GAMEPAD_AXIS_RIGHT_X), dy=PadAxis(GAMEPAD_AXIS_RIGHT_Y);
            if (fabsf(dx)>.16f) move.x+=dx*GetFrameTime();
            if (fabsf(dy)>.16f) move.y+=dy*GetFrameTime()*3;
            scene.orbit=Clamp(scene.orbit-move.x,-.38f,.38f);
            scene.tilt=Clamp(scene.tilt+move.y*2,-1.05f,1.65f);
            const float zoom=int(PadDown(GAMEPAD_BUTTON_RIGHT_TRIGGER_1))-int(PadDown(GAMEPAD_BUTTON_LEFT_TRIGGER_1));
            scene.zoom=Clamp(scene.zoom+GetMouseWheelMove()*.24f+zoom*GetFrameTime()*2,-.95f,2.25f);
        }
        return true;
    }

    void draw(const Scene& scene) const {
        if (scene.hidden) return;
        const bool pad=scene.padHints;
        BeginMode2D({{}, {},0,scale});
        const Color accent=scene.accent();
        const Color light=scene.flight().victory ? mint : gold;
        DrawRectangleGradientV(0,0,int(width),117,Fade(ink,.95f),Fade(ink,0));
        for (int i=0;i<3;i++) DrawLineEx({37.f+i*10,50},{47.f+i*10,25},6,accent);
        const char* deck[]={"RELAY","FOUNDRY","OUTCASTS"};
        DrawArcadeText(TextFormat("%s   /   RECOVERY BAY",deck[scene.faction]),88,26,21,frost);
        const char* name=fusion::mountsFor(scene.hull).name;
        if (!scene.log) {
            const auto rect=hullSelector();
            if (CheckCollisionPointRec(mouse,rect)) DrawRectangleRounded(rect,.2f,4,Fade(accent,.14f));
            DrawArcadeText("↑",int(rect.x)+10,26,20,accent);
            DrawArcadeText(name,int(width-ArcadeWidth(name,20))/2,26,20,frost);
            DrawArcadeText("↓",int(rect.x+rect.width)-28,26,20,accent);
        }
        const float service=scene.time-touchdown;
        const char* status=service<0 ? "INBOUND" : service<2.f ? "TOUCHDOWN" :
                           !scene.flight().victory && service<12.f ? "REPAIRING HULL" : "DECK SERVICE";
        DrawArcadeText(status,int(width)-68-ArcadeWidth(status,18),29,18,frost);
        DrawCircle(int(width)-44,38,6,service<0?gold:accent);
        if (scene.log) {
            DrawRectangle(0,0,int(width),int(height)-66,Fade(ink,.72f));
            auto target=scene.instruments.display.texture;
            DrawTexturePro(target,{0,0,768,-492},{width*.5f-384,height*.5f-266,768,492},{},0,WHITE);
            DrawArcadeText(name,int(width/2)-384,int(height/2)-321,32,frost);
            const char* close=pad ? "B   Close" : "Esc   Close";
            DrawArcadeText(close,int(width/2)+384-ArcadeWidth(close,18),int(height/2)-314,18,light);
        }
        DrawRectangle(0,int(height)-66,int(width),68,Fade(ink,.96f));
        DrawRectangle(0,int(height)-66,int(width),1,{61,87,102,255});
        const char* buttons[] = {pad?"A":"Space", pad?"Y":"V", "←", pad?"X":"T",
                                 pad?"RS":"R",pad?"View":"H",pad?"B":"Esc"};
        const char* labels[] = {"Replay",scene.flight().victory?"Try loss":"Try win",
            TextFormat("Run %02d / %02d   →",scene.selected+1,int(scene.records.size())),
            scene.log?"Close log":"Flight log","Reset view","Hide UI",scene.log?"Close":"Exit"};
        for (int i=0;i<7;i++) {
            auto rect=button(i);
            if (hover(i)) DrawRectangleRounded(rect,.18f,4,Fade(accent,.16f));
            const int x=int(rect.x)+7, y=int(rect.y)+15;
            DrawArcadeText(buttons[i],x,y,17,i==0?gold:accent);
            DrawArcadeText(labels[i],x+ArcadeWidth(buttons[i],17)+12,y,17,frost);
        }
        if (scene.time<4.5f && !scene.log) {
            const char* hint=pad?"Right stick   Orbit      LB / RB   Zoom":"Drag to orbit     ·     Scroll to zoom";
            const float opacity=1-ramp(3,4.5f,scene.time);
            DrawRectangleRounded({width*.5f-180,height-125,360,39},.35f,5,Fade(ink,.84f*opacity));
            DrawArcadeText(hint,int((width-ArcadeWidth(hint,16))/2),int(height)-114,16,Fade(frost,opacity));
        }
        EndMode2D();
    }
};
} // namespace hangarPreview

int main(int argc,char** argv) {
    using namespace hangarPreview;
    const bool fleetMode=argc>=2 && std::strcmp(argv[1],"--fleet")==0;
    if(fleetMode){++argv;--argc;}
    const bool check=argc>=2 && std::strcmp(argv[1],"--check")==0;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | (check?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    InitWindow(1280,720,fleetMode?"Rift Wars  /  Fleet Hangar":"Rift Wars  /  Arcade Hangar");
    if (!IsWindowReady()) return 1;
    SetWindowMinSize(880,540);
    if (char* map=LoadFileText("assets/input/macos-gamepad-mappings.txt")) {
        SetGamepadMappings(map);
        UnloadFileText(map);
    }
    LoadArcadeFont();
    LoadGameData();
    Scene scene;
    bool ok=scene.fleet.load() && scene.floor.id && scene.instruments.display.id && scene.instruments.stencil.id;
    FleetControls fleetControls;
    if (ok && fleetMode) {
        InitShips();
        scene.bringToPad(IsShipUnlocked(starshipType)?starshipType:0);
    } else if(ok) scene.select(0);
    if (ok && check && fleetMode) {
        scene.bringToPad(0);
        auto render=[&](const char* name,int id) {
            BeginDrawing();
            fleetControls.draw(scene);
            if(argc==3) {
                rlDrawRenderBatchActive();
                Image frame=LoadImageFromScreen();
                ok=ExportImage(frame,TextFormat("%s/%s-%d.png",argv[2],name,id))&&ok;
                UnloadImage(frame);
            }
            EndDrawing();
        };
        for(int i=0;i<4;i++) {
            scene.docks.design=i;
            scene.hidden=true;
            for(int level:{1,2,3}) {
                scene.docks.activity=level;
                render(studies::levels[level],i+1);
            }
            scene.hidden=false;
            scene.docks.activity=0;
            render("Live",i+1);
        }
        std::puts("Rendered all four single-ship hangars at four activity settings.");
    } else if (ok && check) {
        for (int i=0;i<int(fusion::mounts.size());++i) {
            scene.select(0,i);
            scene.time=touchdown+4;
            BeginDrawing();
            scene.draw();
            EndDrawing();
        }
        scene.select(0);
        for (int i=0;i<5;i++) {
            if (i==3) scene.switchOutcome();
            scene.time=i==0 ? 2.45f : i==1 ? touchdown+.12f : touchdown+4;
            scene.log=i==4;
            BeginDrawing();
            scene.draw();
            Controls{}.draw(scene);
            if (argc==3) {
                rlDrawRenderBatchActive();
                Image frame=LoadImageFromScreen();
                ok=ExportImage(frame,TextFormat("%s/return-%d.png",argv[2],i)) && ok;
                UnloadImage(frame);
            }
            EndDrawing();
        }
        std::printf("Rendered %zu hulls and both return sequences.\n",fusion::mounts.size());
    } else if (ok) {
        Soundtrack sound;
        sound.load();
        SetTargetFPS(60);
        SetExitKey(KEY_NULL);
        while (!WindowShouldClose()) {
            if (GetScreenWidth()<1 || GetScreenHeight()<1) {
                WaitTime(.05);
                PollInputEvents();
                continue;
            }
            if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
            UpdateMenuStick();
            Controls controls;
            if (!(fleetMode?fleetControls.update(scene):controls.update(scene))) break;
            sound.update(scene.time==0);
            if(fleetMode && IsMusicValid(sound.music)) {
                scene.docks.setMusic({MusicTitle(MusicId::MENU),
                    musicVolume>0 ? MusicPlayback::Playing : MusicPlayback::Muted,
                    GetMusicTimePlayed(sound.music),GetMusicTimeLength(sound.music)});
            }
            scene.time+=std::min(.1f,GetFrameTime());
            BeginDrawing();
            if(fleetMode)fleetControls.draw(scene);
            else {scene.draw();controls.draw(scene);}
            EndDrawing();
        }
        sound.unload();
    }
    fleetControls.unload();
    scene.unload();
    UnloadArcadeFont();
    CloseWindow();
    return ok?0:1;
}
