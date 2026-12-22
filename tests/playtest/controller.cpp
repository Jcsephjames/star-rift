#include "arcadeInput.hpp"
#include <raymath.h>
#include <cstdio>
#include <cstring>
#include <cassert>
#include <algorithm>
#include <cmath>
#include <deque>
using namespace flight;
const Vector2 center{520,329};
constexpr float speed=Roll::distance/Roll::duration;
Vector2 choose(Vector2 screen,float heading,bool wings) {
    if(!wings) return screen;
    Vector2 right{std::cos(heading*DEG2RAD),std::sin(heading*DEG2RAD)};
    float dot=Vector2DotProduct(screen,right);
    if(std::abs(dot)<.5f) return {};
    return Vector2Scale(right,dot>0?1.f:-1.f);
}
constexpr float cruise=blackDraft.speed*WORLD_TRAVEL_SPEED_SCALE;

float bearing(Vector2 v) { return turn(0,std::atan2(v.x,-v.y)*RAD2DEG); }

struct Steering {
    bool pointer=false;
    Vector2 held{};
    void lock(Vector2 stick) {
        held=pointer && Vector2Length(stick)>.18f ? Vector2Normalize(stick) : Vector2{};
    }
    float rate(Vector2 stick,float heading,float dt,float limit) {
        if(Vector2Length(stick)<=.18f){ held={};return 0; }
        // A sustained pre-roll input must not undo the reversal. Re-engage
        // when the player moves the stick to a new direction or recentres it.
        if(Vector2DotProduct(held,Vector2Normalize(stick))>.94f)return 0;
        held={};
        float delta=std::remainder(bearing(stick)-heading,360.f);
        if(std::abs(delta)>179.999f)delta=180.f;
        return std::clamp(delta/std::max(dt,.00001f),-limit,limit);
    }
};

struct Trial {
    float heading=135,reserve=blackDraft.capacity,stallTime=0,airspeed=cruise;
    bool stalled=false;
    Vector2 pos=center,start=center,intent{},target{};
    Roll bank{};
    float marker=0,noteAge=0;
    const char* note="";

    bool begin(Vector2 flick,bool wings,bool drift) {
        if (Vector2LengthSqr(flick)<.25f) return false;
        flick=Vector2Normalize(flick);
        const bool rear=Roll::behind(flick,heading);
        const auto d=rear?flick:choose(flick,heading,wings);
        noteAge=.85f;
        if(Vector2Length(d)<.5f){ note="Aim across the wings";return false; }
        // The optional drift experiment layers a vector onto normal flight.
        // Standard dodges and reversals use the live game's motion model.
        const bool carry=drift && !rear;
        const bool started=carry ? bank.begin(1,heading,reserve,stalled)
                                 : bank.beginDodge(d,heading,airspeed,reserve,stalled);
        if(!started){
            note=bank.cooldown>0?"Roll cooling down":"Recharge boost";return false;
        }
        reserve-=Roll::cost;
        if(carry)bank.velocity=Vector2Scale(d,speed);
        intent=flick;start=pos;
        target=Vector2Add(start,rear?bank.reverseOffset(Roll::duration):Vector2Scale(d,Roll::distance));
        marker=1.15f;noteAge=0;
        return true;
    }
    void advance(float dt,float steer,bool boost,bool brake) {
        marker=std::max(0.f,marker-dt);noteAge=std::max(0.f,noteAge-dt);
        const auto motion=fly(pos,{heading,bank,reserve,stalled,stallTime},
            {blackDraft.speed,blackDraft.boost,blackDraft.capacity},{steer,boost&&!brake,brake},dt);
        airspeed=Vector2Length(motion.travel);
        if(bank.reversing()){
            const float t=Roll::duration-bank.remaining;
            const float fraction=t<Roll::apex ? 1-t/Roll::apex : bank.remaining/(Roll::duration-Roll::apex);
            airspeed=bank.entrySpeed*(t<Roll::apex?fraction*fraction:1-fraction*fraction);
        }
    }
};
int check() {
    DodgeStick stick;
    assert(!stick.read({1,0}).x);
    stick.read({});
    assert(!stick.read({.5f,0}).x);
    assert(stick.read({.8f,0}).x==1);
    for(int i=0;i<120;++i)assert(!stick.read({0,1}).y);
    stick.read({0,.29f});assert(stick.read({0,-1}).y==-1);
    Steering steering;
    steering.pointer=true;
    assert(steering.rate({.05f,.05f},17,.01f,120)==0);
    for(int h=0;h<360;h+=5) {
        Trial f; f.heading=turn(h,179);
        for(int i=0;i<120;++i)f.advance(1.f/60,steering.rate(forward(h),f.heading,1.f/60,120),false,false);
        assert(std::abs(std::remainder(f.heading-h,360.f))<.001f);
        assert(steering.rate({},f.heading,1.f/60,120)==0);
        steering.lock(forward(h));
        assert(steering.rate(forward(h),h+175,.016f,120)==0);
        assert(steering.rate(forward(h+35),h+175,.016f,120)<0);
    }
    int rear=0,ordinary=0;
    for(int h=0;h<360;++h) {
        for(float edge:{134.99f,135.f,135.01f,224.99f,225.f,225.01f})
            assert(Roll::behind(forward(h+edge),h)==(edge>=135 && edge<=225));
        for(int a=0;a<360;++a){
            const Vector2 d=forward(a);
            Trial f; f.heading=h;
            const int delta=(a-h+360)%360;
            const bool pull=delta>=135&&delta<=225;
            assert(f.begin(d,false,false) && f.bank.reversing()==pull && f.reserve==400);
            for(int i=0;i<30;++i) f.advance(1.f/60,175,true,false);
            assert(!f.bank.remaining && f.bank.cooldown>.49f && !f.begin(d,false,false));
            if(pull) {
                ++rear;
                assert(Vector2DotProduct(forward(f.heading),d)>.99999f);
                assert(Vector2DotProduct(Vector2Subtract(f.pos,center),forward(h))<0);
                assert(Vector2Distance(f.pos,f.target)<.005f);
            } else {
                ++ordinary;
                assert(Vector2Distance(f.pos,Vector2Add(center,Vector2Scale(d,90.f)))<.005f);
            }
        }
    }
    for(int fps:{30,60,90,120,144})for(bool drift:{false,true})for(bool wings:{false,true})
    for(int a:{270,315,0})for(float multiplier:{.5f,1.f,blackDraft.boost}){
        Trial f; f.airspeed=cruise*multiplier;
        assert(f.begin(forward(a),wings,drift) && f.bank.reversing());
        for(int k=0;k<fps/2;++k)f.advance(1.f/fps,-175,false,false);
        assert(!f.bank.reversing() && Vector2Distance(f.pos,f.target)<.005f);
        assert(Vector2DotProduct(forward(f.heading),forward(a))>.99999f);
        const auto before=f.pos;
        f.advance(.05f,0,false,false);
        assert(Vector2DotProduct(Vector2Subtract(f.pos,before),forward(a))>11.f);
    }
    Trial pull;
    assert(pull.begin(forward(315),false,true));
    pull.advance(.10f,175,false,false);assert(pull.airspeed<cruise*.2f);
    pull.advance(.07f,175,false,false);assert(pull.airspeed<.001f);
    pull.advance(.20f,175,false,false);assert(pull.airspeed>cruise*.75f);
    pull.advance(.20f,0,false,false);
    assert(Vector2Distance(pull.pos,Vector2Add(pull.target,Vector2Scale(forward(315),.07f*cruise)))<.002f);
    printf("%d rear reversals and %d ordinary rolls passed. Steering, cooldown, speed, cone edges and exit motion passed.\n",rear,ordinary);
    return 0;
}
constexpr Color bg{8,17,29,255},panel{12,26,40,255},ink{232,240,245,255},muted{151,178,196,255};
constexpr Color mint{96,231,198,255},gold{251,194,97,255},line{35,55,73,255};
Font font;
void label(const char* s, float x, float y,int size,Color c,bool middle=false) {
    if(middle)x-=MeasureTextEx(font,s,size,.4f).x/2;
    DrawTextEx(font,s,{x,y},size,.4f,c);
}
void arrow(Vector2 p,Vector2 d,float length,Color c) {
    auto end=Vector2Add(p,Vector2Scale(d,length)), v=Vector2Scale(d,7);
    DrawLineEx(p,end,2,c);
    for(int sign:{-1,1}) DrawLineEx(end,Vector2Add(Vector2Subtract(end,v),Vector2{-v.y*.63f*sign,v.x*.63f*sign}),2,c);
}
int main(int argc,char** argv){
    if(argc>1&&!strcmp(argv[1],"--check"))return check();
    const bool snapshot=argc>=3&&!strcmp(argv[1],"--preview");
    SetTraceLogLevel(LOG_WARNING);
    if(snapshot)SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(1040,696,"Rift Wars  /  Controller test");
    SetTargetFPS(60);
    if(auto* data=LoadFileText("assets/input/macos-gamepad-mappings.txt")){SetGamepadMappings(data);UnloadFileText(data);}
    Texture2D art=LoadTexture("texture/factions/black-draft.png");
    font=LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf",48,nullptr,0);
    if(!art.id || !font.texture.id){CloseWindow();return 2;}
    SetTextureFilter(font.texture,TEXTURE_FILTER_BILINEAR);
    RenderTexture2D capture{};
    if(snapshot)capture=LoadRenderTexture(1040,696);
    Trial f; DodgeStick stick; Steering left;
    float hintTime=4.f;
    bool wings=false, swap=false, drift=false;
    int pad=-1;
    std::deque<Vector2> tail;
    auto reset=[&](float h){f={};f.heading=h;tail.clear();stick.armed=false;left.held={};hintTime=3.f;};
    while(!WindowShouldClose()) {
        const float dt=std::min(.05f,GetFrameTime());
        if(ArcadePad()!=pad || (!IsWindowFocused()&&!snapshot)){pad=ArcadePad();stick.armed=false;}
        const bool focus=IsWindowFocused()||snapshot;
        if(focus && (IsKeyPressed(KEY_TAB)||PadPressed(GAMEPAD_BUTTON_LEFT_THUMB))){
            left.pointer=!left.pointer; left.held={};
        }
        if(focus && (IsKeyPressed(KEY_SPACE)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN))){wings=!wings;}
        if(focus && (IsKeyPressed(KEY_B)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))){drift=!drift;}
        if(focus && (IsKeyPressed(KEY_Y)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_UP)))swap=!swap;
        if(focus && (IsKeyPressed(KEY_R)||PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)))reset(135);
        if(focus && (IsKeyPressed(KEY_ONE)||PadPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)))reset(89);
        if(focus && (IsKeyPressed(KEY_TWO)||PadPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)))reset(91);
        Vector2 rs{PadAxis(GAMEPAD_AXIS_RIGHT_X),PadAxis(GAMEPAD_AXIS_RIGHT_Y)};
        bool lb=PadDown(GAMEPAD_BUTTON_LEFT_TRIGGER_1),rb=PadDown(GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
        const bool brake=(swap?lb:rb)||IsKeyDown(KEY_S), boost=!brake&&((swap?rb:lb)||IsKeyDown(KEY_LEFT_SHIFT));
        if(focus) {
            Vector2 flick=stick.read(rs);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT))flick=Vector2Normalize(Vector2Subtract(GetMousePosition(),f.pos));
            Vector2 ls{PadAxis(GAMEPAD_AXIS_LEFT_X),PadAxis(GAMEPAD_AXIS_LEFT_Y)};
            if(Vector2Length(flick)>.5f && f.begin(flick,wings,drift)){
                hintTime=0;
                if(f.bank.reversing()) left.lock(ls);
            }
            float steer=0;
            if(!f.bank.reversing()){
                // Use Arcade's steering rates, with the option to use its exact X-axis controls.
                steer=ReadFlightControls({},true).turnRate;
                if(left.pointer && Vector2Length(ls)>.18f){
                    const bool tight=PadAxis(GAMEPAD_AXIS_LEFT_TRIGGER)>.25f || PadDown(GAMEPAD_BUTTON_LEFT_TRIGGER_2);
                    steer=left.rate(ls,f.heading,dt,tight?175.f:120.f);
                } else if(Vector2Length(ls)<=.18f)left.held={};
            } else if(Vector2Length(ls)<=.18f)left.held={};
            if(!snapshot){
                f.advance(dt,steer,boost,brake);
                hintTime=std::max(0.f,hintTime-dt);
            } else if(argc>3){
                f.begin(forward(325),wings,drift);
                f.advance(.2f,0,false,false);hintTime=0;
            }
            if(f.pos.x<0||f.pos.x>=1040||f.pos.y<86||f.pos.y>=584){
                f.pos.x=std::fmod(f.pos.x+1040,1040.f);
                f.pos.y=86+std::fmod(f.pos.y-86+498,498.f);f.marker=0;tail.clear();
            }
            tail.push_back(f.pos);if(tail.size()>22)tail.pop_front();
        }
        BeginDrawing();
        if(snapshot)BeginTextureMode(capture);
        ClearBackground(bg);
        for(int x=20;x<1040;x+=50)DrawLine(x,86,x,584,Fade(line,.24f));
        for(int y=86;y<584;y+=50)DrawLine(0,y,1040,y,Fade(line,.24f));
        for(int i=0;i<400;i++)DrawCircle((i*131+i*i*23)%1039,86+(i*817+i*i*51)%497,i%7?.7f:1.3f,Fade(muted,.19f+(i%6)*.075f));
        if(f.marker>0){
            DrawCircleLinesV(f.start,10,muted);arrow(f.start,f.intent,90,gold);
            DrawCircleLinesV(f.target,13,mint);
        }
        for(int i=1;i<(int)tail.size();i++)DrawLineEx(tail[i-1],tail[i],1.f+.25f*i,Fade(mint,i*.025f));
        // Show exactly which stick angles trigger a pull-up. Repeat at seams.
        for(float dx:{-1040.f,0.f,1040.f}) for(float dy:{-498.f,0.f,498.f}){
            const Vector2 p{f.pos.x+dx,f.pos.y+dy};
            if(p.x < -110 || p.x>1150 || p.y< -24 || p.y>694)continue;
            if(!f.bank.remaining) {
                float tailAngle=f.heading+90;
                DrawRing(p,39,99,tailAngle-45,tailAngle+45,32,Fade(gold,.085f));
                DrawRing(p,98,100,tailAngle-45,tailAngle+45,32,Fade(gold,.88f));
                for(int sign:{-1,1}){
                    auto edge=forward(f.heading+180+sign*45);
                    DrawLineEx(Vector2Add(p,Vector2Scale(edge,39)),Vector2Add(p,Vector2Scale(edge,100)),1.5f,Fade(gold,.8f));
                }
            }
            auto nose=forward(f.heading);
            const float face=f.bank.widthFactor();
            const float width=68*std::abs(face),height=68*f.bank.lengthFactor();
            if(f.bank.reversing()) DrawCircleV(p,44,Fade(gold,.12f));
            arrow(Vector2Add(p,Vector2Scale(nose,height/2+5)),nose,21,f.bank.reversing()?gold:ink);
            DrawTexturePro(art,{0,0,face<0?-27.f:27.f,27},{p.x,p.y,width,height},{width/2,height/2},f.heading,WHITE);
        }
        DrawRectangle(0,0,1040,86,panel);DrawLine(0,85,1040,85,line);
        label("RIFT WARS    /    BLACK DRAFT",24,14,14,mint);
        label(left.pointer?"Hold to aim":"Arcade steering",24,36,27,ink);
        label(TextFormat("%s     /     %s",wings?"WING ROLL":"DIRECTIONAL ROLL",drift?"DRIFT ON":"DRIFT OFF"),330,15,15,muted);
        const char* action=f.bank.reversing()?"Pull-up":f.bank.remaining>0?"Rolling":brake?"Braking":boost&&!f.stalled?"Boosting":"Cruising";
        label(TextFormat("%03i deg     /     %.0f m/s     /     %s",int(f.heading+.5f)%360,f.airspeed,action),330,41,20,f.bank.reversing()?gold:ink);
        label(f.stalled?"STALLED":f.bank.cooldown>0?TextFormat("ROLL IN %.1f s",f.bank.cooldown):f.reserve<Roll::cost?"CHARGING":"ROLL READY",836,16,15,f.stalled||f.bank.cooldown>0||f.reserve<Roll::cost?gold:mint);
        DrawRectangle(837,48,176,8,line);DrawRectangle(837,48,int(176*f.reserve/blackDraft.capacity),8,mint);
        if(!focus)label("Paused",520,150,22,gold,true);
        else if(f.noteAge>0)label(f.note,520,107,19,gold,true);
        else if(hintTime>0)label("Flick into the gold arc to brake and turn back",520,109,18,gold,true);
        DrawRectangle(0,584,1040,112,panel);DrawLine(0,584,1040,584,line);
        if(pad<0){
            label("A / D   Turn       Click   Roll towards pointer       Shift   Boost       S   Brake       R   Reset",23,599,17,ink);
            label("Tab   Stick mode       Space   Roll mode       B   Drift       Y   Swap bumpers       1 / 2   Test 89 / 91 deg",23,633,15,muted);
        }else{
            label(left.pointer?"LS   Hold direction":"LS   Hold to turn",23,599,17,ink);
            label(swap?"RS   Flick to roll      LB   Brake      RB   Boost      LT   Tight turn":"RS   Flick to roll      LB   Boost      RB   Brake      LT   Tight turn",258,599,17,ink);
            label("L3   Stick mode       A   Roll mode       B   Drift       Y   Swap bumpers       X   Reset       D-pad   89 / 91 deg",23,633,15,muted);
        }
        label("Rear arc    /    45 deg either side of the tail",23,664,14,gold);
        label("ESC   Exit",926,664,14,muted);
        if(snapshot){
            EndTextureMode();
            Image frame=LoadImageFromTexture(capture.texture);
            ImageFlipVertical(&frame);
            ExportImage(frame,argv[2]);
            UnloadImage(frame);
            UnloadRenderTexture(capture);
        }
        EndDrawing();
        if(snapshot) break;
    }
    UnloadFont(font);UnloadTexture(art);CloseWindow();return 0;
}
