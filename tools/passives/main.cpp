#include "interface.hpp"
#include <cstdio>
#include <cstring>

namespace passives {
constexpr float duration=passiveDemo::Demo::duration, segment=duration/3;
struct Window {
    float scale=std::min(float(GetScreenWidth())/width,float(GetScreenHeight())/height);
    Rectangle rect{(GetScreenWidth()-width*scale)*.5f,(GetScreenHeight()-height*scale)*.5f,
        width*scale,height*scale};
    Vector2 mouse{(GetMouseX()-rect.x)/scale,(GetMouseY()-rect.y)/scale};
};

bool update(State& s,const Window& w,float dt) {
    UpdateMenuStick();
    s.clock+=dt;
    if (s.view==View::Flight && !s.paused) s.elapsed=fmodf(s.elapsed+dt,duration);
    bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT),hot=false;
    auto clicked=[&](Rectangle r) { bool hit=over(r,w.mouse); hot|=hit; return hit&&click; };
    if (BackPressed() || (s.view!=View::Select && clicked(back))) {
        if (s.view==View::Select) return false;
        s.back();
        return true;
    }
    int step=int(IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
            -int(IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    if (IsKeyPressed(KEY_TAB)) s.choose(s.faction+(IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT)?-1:1));
    if (PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) s.choose(s.faction-1);
    if (PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) s.choose(s.faction+1);
    int vertical=MenuVerticalStep();
    if (vertical) s.choose(s.faction+vertical);
    if (s.view!=View::Select) for(int i=0;i<3;++i) if (clicked(tab(i))) s.choose(i);
    const bool space=IsKeyPressed(KEY_SPACE),west=PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
    switch (s.view) {
    case View::Select: {
        bool open=ConfirmPressed()||clicked(secondary);
        for(int i=0;i<3;++i) if (clicked(picker(i))) {
            s.choose(i);
            if (over(detail(i),w.mouse)) open=true;
            else for (int d:{-1,1}) if (over(arrow(i,d),w.mouse)) step=d;
        }
        if (step) s.browse(step);
        if (space||west||clicked(primary)) s.go(View::Flight);
        else if (open) s.go(View::Deck);
        break;
    }
    case View::Deck: {
        if (clicked(deckPrev)) step=-1;
        if (clicked(deckNext)) step=1;
        if (step) s.browse(step);
        if(click) s.dragging=over(hangarView,w.mouse);
        if(!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) s.dragging=false;
        if(s.dragging) {
            s.yaw+=GetMouseDelta().x*.4f/w.scale;
            s.tilt+=GetMouseDelta().y*.32f/w.scale;
        }
        auto axis=[](int n){float x=PadAxis(n);return std::abs(x)>.18f?x:0.f;};
        s.yaw+=axis(GAMEPAD_AXIS_RIGHT_X)*140*dt;
        s.tilt=Clamp(s.tilt+axis(GAMEPAD_AXIS_RIGHT_Y)*90*dt,-70,70);
        if (IsKeyPressed(KEY_R)||PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB)) s.reset();
        if (clicked(secondary)) s.back();
        else if (ConfirmPressed()||west||space||clicked(primary)) s.go(View::Flight);
        break;
    }
    case View::Flight: {
        int target=-1;
        if (step) target=(int(s.elapsed/segment)+step+3)%3;
        for (int i=0;i<3;++i) if (clicked(chapter(i))||IsKeyPressed(KEY_ONE+i)) target=i;
        if (target>=0) { s.elapsed=target*segment; s.paused=false; }
        if (clicked(restart)||IsKeyPressed(KEY_R)||west) s.reset();
        if (clicked(pause)||space||ConfirmPressed()) s.paused=!s.paused;
        break;
    }
    }
    SetMouseCursor(s.dragging?MOUSE_CURSOR_RESIZE_ALL:hot?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
    return true;
}

struct Viewer {
    RenderTexture2D output{};
    Scene scene;
    passiveDemo::Demo demo;
    bool load() {
        LoadArcadeFont();
        output=LoadRenderTexture(width,height);
        if (!output.id || !arcadeFont.texture.id) return false;
        SetTextureFilter(output.texture,TEXTURE_FILTER_BILINEAR);
        return scene.load() && demo.load();
    }
    void unload() {
        demo.unload();
        scene.unload();
        if (output.id) UnloadRenderTexture(output);
        UnloadArcadeFont();
    }
    void render(const State& s,Vector2 mouse={-1,-1},bool pad=false) const {
        scene.prepare(s);
        BeginTextureMode(output);
        ClearBackground(ink);
        if (s.view==View::Select) selection(s,scene,mouse,pad);
        else if (s.view==View::Deck) deck(s,scene,mouse,pad);
        else flight(s,demo,mouse,pad);
        EndTextureMode();
    }
    bool exportFrame(const State& s,const char* name) const {
        render(s);
        Image image=LoadImageFromTexture(output.texture);
        if (!image.data) return false;
        ImageFlipVertical(&image);
        bool success=name?ExportImage(image,TextFormat("concepts/faction-passives/%s.png",name)):
            std::fwrite(image.data,4,width*height,stdout)==width*height;
        UnloadImage(image);
        return success;
    }
    bool stills() const {
        State s;
        if (!exportFrame(s,"01-ship-selection")) return false;
        const char* names[]{"02-relay","03-foundry","04-outcasts"};
        const char* demos[]{"05-tailshot","06-ram","07-captured-tech"};
        constexpr float times[]{1.78f,1.95f,9.75f};
        for (int i=0;i<3;++i) {
            s.choose(i);
            s.go(View::Deck);
            if (!exportFrame(s,names[i])) return false;
            s.go(View::Flight);
            s.elapsed=times[i];
            if (!exportFrame(s,demos[i])) return false;
        }
        return true;
    }
    // Pipe to ffmpeg as raw RGBA, 1440x810 at 30 fps. Nothing writes to game state.
    bool tour() const {
        State s;
        for (int frame=0;frame<30*4;++frame) {
            s.clock=frame/30.f;
            if(!exportFrame(s,nullptr)) return false;
        }
        for (int f=0;f<3;++f) {
            s.choose(f);
            s.go(View::Deck);
            for (int frame=0;frame<30*5;++frame) {
                s.clock+=1/30.f;
                s.yaw=std::sin(frame*.026f)*17;
                if (!exportFrame(s,nullptr)) return false;
            }
            s.go(View::Flight);
            for (int frame=0;frame<duration*30;++frame) {
                s.elapsed=frame/30.f;
                if (!exportFrame(s,nullptr)) return false;
            }
        }
        return true;
    }
    bool check() const {
        State s;
        for(int f=0;f<3;++f) {
            s.choose(f);
            for(int j=0;j<factions[f].size;++j) {
                int id=s.ship();
                if(id!=factions[f].hulls[j]) return false;
                render(s);
                s.go(View::Deck); render(s);
                s.go(View::Flight);
                for (float t:{0.f,1.8f,4.f,6.f,8.f,10.f,11.99f}) {
                    s.elapsed=t;
                    render(s);
                }
                s.back(); if(s.view!=View::Deck || s.ship()!=id) return false;
                s.back(); if(s.view!=View::Select) return false;
                s.browse(1);
            }
            if(s.berth[f]!=0) return false;
            s.go(View::Flight); s.back(); if(s.view!=View::Select) return false;
        }
        std::fprintf(stderr,"Checked all 14 hulls, 3 faction panels, 9 examples and return navigation.\n");
        return true;
    }
};
} // namespace passives

int main(int argc,char** argv) {
    using namespace passives;
    const bool headless=argc>1;
    SetTraceLogLevel(headless?LOG_NONE:LOG_WARNING);
    SetConfigFlags(headless?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE);
    InitWindow(headless?640:1280,headless?360:720,"STAR RIFT   /   Faction passives");
    if (!IsWindowReady()) return 1;
    SetExitKey(KEY_NULL);
#ifdef __APPLE__
    if (!headless) if (auto mappings=LoadFileText("assets/input/macos-gamepad-mappings.txt")) {
        SetGamepadMappings(mappings);
        UnloadFileText(mappings);
    }
#endif
    Viewer viewer;
    bool ok=viewer.load();
    if (!ok) std::fprintf(stderr,"Could not load preview assets. Start from the STAR RIFT folder.\n");
    else if (headless) {
        if (!std::strcmp(argv[1],"--stills")) ok=viewer.stills();
        else if (!std::strcmp(argv[1],"--tour")) ok=viewer.tour();
        else if (!std::strcmp(argv[1],"--check")) ok=viewer.check();
        else { std::fprintf(stderr,"Use --check, --stills or --tour.\n"); ok=false; }
    } else {
        SetWindowMinSize(864,486);
        SetTargetFPS(60);
        State s;
        while(!WindowShouldClose()) {
            if(GetScreenWidth()<=0||GetScreenHeight()<=0) { WaitTime(.05); PollInputEvents(); continue; }
            Window w;
            if (!update(s,w,std::min(.1f,GetFrameTime()))) break;
            viewer.render(s,w.mouse,ArcadePad()>=0);
            BeginDrawing();
            ClearBackground(BLACK);
            Scene::show(viewer.output,w.rect);
            EndDrawing();
        }
    }
    viewer.unload();
    CloseWindow();
    return ok?0:1;
}
