#include "studio.hpp"
#include "arcadeInput.hpp"
#include <cstring>

namespace {
using namespace fusion;
constexpr int width=1440, height=900;
constexpr Color ink{7,15,24,255}, card{19,34,47,255}, paper{245,244,231,255},
    muted{158,182,196,255}, rule{48,72,87,255}, teal{114,236,208,255},
    blue{103,184,255,255}, amber{255,191,87,255};
constexpr Rectangle prevHull{905,30,54,50}, nextHull{1337,30,54,50}, stage{438,106,970,508},
    combine{477,765,312,62}, test{803,765,280,62}, playAll{1097,765,285,62};
constexpr Rectangle row(int i) { return {46,177+61.f*i,350,54}; }
constexpr Rectangle mode(int i) { return {481+i*144.f,125,136,40}; }
constexpr const char* modes[]{"Stock hull","Separate","Combined"};
Font font{};

void label(const char* text, float x, float y, float size, Color colour, float align=0, float spacing=1) {
    auto dim=MeasureTextEx(font,text,size,spacing);
    DrawTextEx(font,text,{x-dim.x*align,y-dim.y*.5f},size,spacing,colour);
}
void line(float x,float y,float x2,float y2,Color c,float w=1) {
    DrawLineEx({x,y},{x2,y2},w,c);
}
void box(Rectangle r,Color c) { DrawRectangleRounded(r,.18f,5,c); }
void border(Rectangle r,Color c,float w=1) { DrawRectangleRoundedLinesEx(r,.18f,5,w,c); }
bool over(Rectangle r,Vector2 p) { return CheckCollisionPointRec(p,r); }

struct Canvas {
    float scale=std::min(float(GetScreenWidth())/width,float(GetScreenHeight())/height);
    Vector2 inset{(GetScreenWidth()-scale*width)*.5f,(GetScreenHeight()-scale*height)*.5f};
    Camera2D camera{inset,{},0,scale};
    Vector2 mouse=(GetMousePosition()-inset)/scale;
};

void input(Preview& s,const Canvas& canvas) {
    UpdateMenuStick();
    auto mouse=canvas.mouse;
    const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    auto clicked=[&](Rectangle r) { return click && over(r,mouse); };
    if (clicked(prevHull)||IsKeyPressed(KEY_LEFT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)
        ||PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)) s.switchHull(-1);
    if (clicked(nextHull)||IsKeyPressed(KEY_RIGHT)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)
        ||PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) s.switchHull(1);
    for (int i=0;i<int(recipes.size());++i)
        if (clicked(row(i))||IsKeyPressed(KEY_ONE+i)) s.select(i);
    const int step=MenuVerticalStep();
    if (step) s.select(s.recipe+step);
    for (int i=0;i<3;++i) if (clicked(mode(i))) s.inspect(View(i));
    if (PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) s.inspect(View::Pair);
    if (PadPressed(GAMEPAD_BUTTON_LEFT_THUMB)) s.inspect(s.view==View::Stock?View::Pair:View::Stock);
    if (clicked(combine)||IsKeyPressed(KEY_SPACE)||ConfirmPressed()) s.play();
    if (clicked(test)||IsKeyPressed(KEY_F)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) s.play(false,true);
    if (clicked(playAll)||IsKeyPressed(KEY_A)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
        if (s.tour) s.inspect(View::Fused);
        else s.play(true);
    }

    bool inside=over(stage,mouse) && mouse.y>171;
    if (click) s.dragging=inside;
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) s.dragging=false;
    if (s.dragging) {
        const auto delta=GetMouseDelta()/canvas.scale;
        s.turn+=delta.x*.37f;
        s.tilt=Clamp(s.tilt+delta.y*.33f,-78.f-recipes[s.recipe].pitch,84.f-recipes[s.recipe].pitch);
    }
    if (inside) s.zoom=Clamp(s.zoom*powf(1.105f,GetMouseWheelMove()),.52f,1.85f);
    if (ArcadePad()>=0) {
        const float dt=std::min(GetFrameTime(),.1f);
        auto stick=[](int axis) {
            float value=PadAxis(axis);
            return std::copysign(std::max(0.f,std::fabs(value)-.18f)/.82f,value);
        };
        s.turn+=stick(GAMEPAD_AXIS_RIGHT_X)*155*dt;
        const float pitch=recipes[s.recipe].pitch;
        s.tilt=Clamp(s.tilt+stick(GAMEPAD_AXIS_RIGHT_Y)*105*dt,-78-pitch,84-pitch);
        const float zoom=std::max(0.f,PadAxis(GAMEPAD_AXIS_RIGHT_TRIGGER))
                        -std::max(0.f,PadAxis(GAMEPAD_AXIS_LEFT_TRIGGER));
        s.zoom=Clamp(s.zoom*std::exp(dt*zoom),.52f,1.85f);
    }
    if (IsKeyPressed(KEY_R)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)
        ||PadPressed(GAMEPAD_BUTTON_RIGHT_THUMB)) s.resetCamera();
    bool button=over(prevHull,mouse)||over(nextHull,mouse)||over(combine,mouse)||over(test,mouse)||over(playAll,mouse);
    for(int i=0;i<3;++i) button|=over(mode(i),mouse);
    for(int i=0;i<int(recipes.size());++i) button|=over(row(i),mouse);
    SetMouseCursor(s.dragging?MOUSE_CURSOR_RESIZE_ALL:button?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
}

void controls(const Preview& s,Vector2 mouse) {
    const int pad=ArcadePad();
    const bool controller=pad>=0;
    const char* name=controller?GetGamepadName(pad):nullptr;
    const bool sony=name && (std::strstr(name,"DualSense") || std::strstr(name,"DualShock") ||
        std::strstr(name,"PS4") || std::strstr(name,"PS5") || std::strstr(name,"PlayStation") ||
        std::strstr(name,"Wireless Controller") == name);
    const auto& r=recipes[s.recipe];
    auto colour=r.colour;
    DrawRectangle(0,0,width,104,ink);
    DrawRectangle(0,104,431,height-104,ink);
    DrawRectangle(431,625,width-431,height-625,ink);
    for (int i=0;i<3;++i) line(48+i*13,69,59+i*13,41,teal,6);
    label("EQUIPMENT FUSION",110,55,28,paper,0,2.4f);
    label(TextFormat("HULL   %02d / %02d",s.hull+1,int(mounts.size())),867,55,16,muted,1,1.7f);
    for (int j : {-1,1}) {
        auto b=j<0?prevHull:nextHull;
        box(b,over(b,mouse)?rule:card);
        float x=b.x+b.width*.5f;
        for (int sign:{-1,1}) line(x-4*j,55+9*sign,x+5*j,55,paper,3);
    }
    label(mountsFor(s.hull).name,1148,55,25,paper,.5f);
    line(48,103,1392,103,rule);
    line(48,103,138,103,teal,3);
    line(431,126,431,851,rule);
    label("RECIPES",48,143,17,muted,0,2.1f);
    label(controller?"D-PAD UP / DOWN":"1 - 7",393,143,15,muted,1,1.6f);
    for (int i=0;i<int(recipes.size());++i) {
        auto b=row(i);
        bool focus=i==s.recipe;
        auto accent=recipes[i].colour;
        if (focus||over(b,mouse)) box(b,focus?ColorLerp(ink,accent,.124f):card);
        if (focus) border(b,Fade(accent,.68f),1.6f);
        label(TextFormat("%02d",i+1),63,b.y+27,17,accent,0,1.4f);
        label(recipes[i].name,114,b.y+27,22,focus?paper:muted,0,.4f);
        if (focus) DrawCircleV({373,b.y+27},4.4f,accent);
    }
    line(48,625,393,625,rule);
    label("EQUIPMENT PAIR",48,663,16,muted,0,1.8f);
    for (int i=0;i<2;++i) {
        float y=715+79*i;
        Rectangle b{47,y-27,348,54};
        box(b,card); border(b,Fade(blue,.39f));
        label(i?r.second:r.first,63,y,18.4f,paper,0,.15f);
        label("RARE",380,y,14,blue,1,1.35f);
    }
    label("+",220,754,20,teal,.5f);
    for(int i=0;i<3;++i) {
        auto b=mode(i);
        bool active=i==int(s.view) && (!s.animating||s.assembly()>=.79f);
        box(b,active?ColorLerp(ink,colour,.17f):over(b,mouse)?rule:card);
        if (active) border(b,Fade(colour,.6f));
        label(modes[i],b.x+b.width*.5f,145,16,active?colour:muted,.5f,.38f);
    }
    int slots=s.usedSlots();
    label(slots==1?"1 SLOT":TextFormat("%d SLOTS",slots),1215,145,16,slots==1?teal:muted,1,1.7f);
    for (int i=0;i<4;++i) {
        Rectangle b{1236+i*39.f,137,32,16};
        box(b,i<slots?colour:card);
        if (i==1&&slots==1) border(b,teal,1.2f);
    }
    bool assembling=s.animating&&s.assembly()<1;
    if (assembling) {
        line(477,621,1382,621,rule,2);
        line(477,621,477+905*s.assembly(),621,colour,3);
    } else line(477,625,1382,625,rule);
    label(r.name,476,674,44,paper,0,.2f);
    label(r.effect,478,719,21,muted,0,.48f);
    const char* phase=assembling?"COMBINING":s.effectAge()>=0?"TESTING EFFECT":slots==1?"1 SLOT FREED":slots?"TWO ITEMS":"STOCK HULL";
    label(phase,1382,673,16,colour,1,1.9f);
    auto button=[&](Rectangle b,const char* text,const char* shortcut,bool primary) {
        box(b,primary?(over(b,mouse)?ColorLerp(amber,WHITE,.26f):amber):over(b,mouse)?rule:card);
        label(text,b.x+20,b.y+31,21,primary?ink:paper,0,.18f);
        label(shortcut,b.x+b.width-19,b.y+31,15,primary?ink:muted,1,.85f);
    };
    button(combine,s.view==View::Fused?"Replay fusion":"Combine",controller?(sony?"CROSS":"A"):"SPACE",true);
    button(test,"Test effect",controller?(sony?"SQUARE":"X"):"F",false);
    button(playAll,s.tour?"Stop tour":"Play all",controller?(sony?"TRIANGLE":"Y"):"A",false);
    if (controller) {
        label(sony?"L3   Stock      /      Circle   Separate":"LS   Stock      /      B   Separate",47,863,15,muted,0,.25f);
        label(sony?"Right stick   Rotate     /     L2 R2   Zoom     /     R3   Reset":
                   "Right stick   Rotate     /     LT RT   Zoom     /     RS   Reset",477,863,15,muted,0,.25f);
        label(sony?"L1 / R1    Change hull":"LB / RB    Change hull",1382,863,15,muted,1,.45f);
    } else {
        label("Drag to rotate     /     Scroll to zoom     /     R to reset",477,863,15,muted,0,.45f);
        label("Left / Right    Change hull",1382,863,15,muted,1,.45f);
    }
}

void render(const Preview& state,const Fleet& fleet,Canvas canvas) {
    ClearBackground(ink);
    const auto& r=recipes[state.recipe];
    BeginMode2D(canvas.camera);
    backdrop({938,422},r.colour,state.clock*.55f,353,145);
    EndMode2D();
    auto cam=cameraFor(state,fleet.models[state.hull],{218,-58},GetScreenHeight()/canvas.scale);
    BeginScissorMode(int(canvas.inset.x+432*canvas.scale),int(canvas.inset.y+104*canvas.scale),
                     int(1008*canvas.scale),int(521*canvas.scale));
    drawScene(state,fleet,cam);
    EndScissorMode();
    BeginMode2D(canvas.camera);
    controls(state,canvas.mouse);
    EndMode2D();
}
} // namespace

int main(int argc,char** argv) {
    const bool check=argc==2 && !std::strcmp(argv[1],"--check");
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | (check?FLAG_WINDOW_HIDDEN:FLAG_WINDOW_RESIZABLE));
    InitWindow(check?960:1248,check?600:780,"Rift Fight  /  Equipment Fusion");
    if (!IsWindowReady()) return 1;
#ifdef __APPLE__
    // The 8BitDo Ultimate 2C can enumerate without a GLFW button mapping.
    // Install the same mappings as Rift Fight before the first input poll.
    if (char* mappings=LoadFileText("assets/input/macos-gamepad-mappings.txt")) {
        if (!SetGamepadMappings(mappings)) TraceLog(LOG_WARNING,"Invalid macOS controller mappings");
        else std::puts("Loaded Rift Fight macOS controller mappings.");
        UnloadFileText(mappings);
    } else TraceLog(LOG_WARNING,"Missing macOS controller mappings");
#endif
    SetWindowMinSize(864,540);
    font=LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf",64,nullptr,0);
    SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
    Fleet fleet;
    bool ok=fleet.load();
    Preview preview;
    if (ok && check) {
        for (int hull=0;hull<int(mounts.size());++hull) {
            for (int recipe=0;recipe<int(recipes.size());++recipe) {
                preview.select(recipe);
                preview.play();
                for (float at : {0.f,.85f,2.65f}) {
                    preview.elapsed=at;
                    BeginDrawing();
                    render(preview,fleet,Canvas{});
                    EndDrawing();
                }
            }
            preview.switchHull(1);
        }
        std::printf("Rendered %zu hulls x %zu recipes.\n",mounts.size(),recipes.size());
    } else if (ok) {
        SetTargetFPS(60);
        int currentPad=-2;
        bool buttonSeen=false;
        while (!WindowShouldClose()) {
            if (GetScreenHeight()<=0 || GetScreenWidth()<=0) { WaitTime(.05); PollInputEvents(); continue; }
            const int pad=ArcadePad();
            if (pad!=currentPad) {
                currentPad=pad;
                buttonSeen=false;
                const char* name=pad>=0?GetGamepadName(pad):nullptr;
                std::printf("Fusion viewer ready. Controller: %s\n",pad<0?"waiting for connection":name?name:"connected");
                std::fflush(stdout);
            }
            Canvas canvas;
            input(preview,canvas);
            if (pad>=0 && !buttonSeen) {
                for (int b=GAMEPAD_BUTTON_LEFT_FACE_UP;b<=GAMEPAD_BUTTON_RIGHT_THUMB;++b) {
                    if (!IsGamepadButtonPressed(pad,b)) continue;
                    std::printf("First controller button %d received. Hull %s, recipe %s, playing %s.\n",
                                b,mountsFor(preview.hull).name,recipes[preview.recipe].name,preview.animating?"yes":"no");
                    std::fflush(stdout);
                    buttonSeen=true;
                    break;
                }
            }
            preview.tick(std::min(GetFrameTime(),.1f));
            BeginDrawing();
            render(preview,fleet,canvas);
            EndDrawing();
        }
    }
    fleet.unload();
    UnloadFont(font);
    CloseWindow();
    return ok?0:1;
}
