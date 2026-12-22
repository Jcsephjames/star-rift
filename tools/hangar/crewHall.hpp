#pragma once
#include "arcadeInput.hpp"
#include "audio.hpp"
#include "deckScene.hpp"
#include "studies/hall/interior.hpp"
#include "studies/hall/blackBoxCareer.hpp"
#include "studies/hall/jukebox.hpp"
#include "studies/hall/museum.hpp"

namespace passage {
constexpr int Deck=-2, Hall=-1;
// The hall and the stock hangar each have their own modelling origin.
// The sill starts one metre behind the deck camera.
constexpr float deckOffset=hangarPreview::fleetBay::stairs::hallOffset;
struct View {
    Vector3 eye;
    float yaw,pitch,fov;
    Camera3D camera() const {
        float y=yaw*DEG2RAD,p=pitch*DEG2RAD;
        const float ratio=std::max(1.f,16.f*GetScreenHeight()/(9*GetScreenWidth()));
        return {eye,eye-Vector3{sinf(y)*cosf(p),sinf(p),cosf(y)*cosf(p)},Y,
                2*atanf(tanf(fov*.5f*DEG2RAD)*ratio)*RAD2DEG,CAMERA_PERSPECTIVE};
    }
};
struct Buttons {
    float scale=std::min(GetScreenWidth()/1280.f,GetScreenHeight()/720.f);
    float w=GetScreenWidth()/scale,h=GetScreenHeight()/scale;
    Vector2 pointer=GetMousePosition()/scale;
    Rectangle back{23,18,47,43},fly{w-237,18,213,44};
    Rectangle key(int n) const {return {w*.5f-103+n*218.f,h*.5f+282,206,47};}
    bool over(Rectangle r) const {return CheckCollisionPointRec(pointer,r);}
    bool hit(Rectangle r) const {return over(r)&&IsMouseButtonPressed(MOUSE_BUTTON_LEFT);}
    void button(Rectangle r,const char* label,Color tint) const {
        bool hot=over(r);
        DrawRectangleRec(r,hot?tint:Color{9,25,36,247});
        DrawRectangleLinesEx(r,1.8f,hot?frost:tint);
        DrawArcadeText(label,r.x+r.width*.5f-ArcadeWidth(label,19)*.5f,r.y+13,19,hot?ink:frost);
    }
};

// The hall borrows the live berth. Its camera can visit the stations without
// changing the pilot's view, deck clock, cosmetics or launch assignment.
struct CrewHall {
    const DeckScene& deck;
    Interior hall;
    Jukebox& juke;
    BlackBox box;
    CareerScreen career;
    Museum museum;
    int place=Deck,focus=Hall;
    float time=0,transition=1,travel=0,walk=0,walkingTo=0;
    bool returning=false, alignView=false, showInterior=true, hand=false;
    View origin{},current{};
    CrewHall(const DeckScene& scene,Jukebox& player):deck(scene),juke(player) {}
    bool moving() const {return transition<1;}
    bool active() const {return place!=Deck || moving();}
    bool load() {
        if(!hall.load())return false;
        museum.load();
        box.load();
        return true;
    }
    ~CrewHall() {
        if(!IsWindowReady())return;
        museum.unload();
        hall.unload();
    }
    void enter() {
        current=target();
        go(Hall);
        showInterior=!alignView;
    }
    View target() const {
        if(place==Deck) {
            Camera3D view=deck.camera();
            auto v=view.position-view.target;
            return {view.position-Z*deckOffset,atan2f(v.x,v.z)*RAD2DEG,asinf(v.y/Vector3Length(v))*RAD2DEG,38};
        }
        if(place==Hall)return {{0,level+1.72f,17.75f-walk},0,4.2f,48};
        const auto& b=rooms[place];
        return {b.centre()+b.normal()*(b.display*.993f),b.angle,0,41};
    }
    void go(int where) {
        if (place==Recorder) career.active=career.reviewing=false;
        if(place==Lounge)juke.leaveStation();
        if(where==Lounge)juke.prepare();
        PlaySfx(SfxId::MENU_CONFIRM);
        origin=current;
        travel=(place==Deck || where==Deck)?1.38f:.84f;
        transition=0;
        alignView=travel>1 && (fabsf(deck.orbit)>.08f || fabsf(deck.tilt)>.28f ||
                              fabsf(deck.zoom)>.3f || deck.time<touchdown);
        if(alignView)travel+=.32f;
        if(where==Deck || place==Deck)walk=walkingTo=0;
        place=where;
        focus=Hall;
    }
    void returnToDeck() {
        // Leave an alcove via the aisle, never through its wall.
        if(place==Deck || returning)return;
        if(place==Hall && moving() && travel>1) {
            // Reverse a partial trip from the current point on the glide.
            PlaySfx(SfxId::MENU_CONFIRM);
            origin=target();
            place=Deck;
            transition=1-transition;
            return;
        }
        returning=place!=Hall;
        go(returning?Hall:Deck);
    }
    int hover() const {
        const auto ray=GetScreenToWorldRay(GetMousePosition(),current.camera());
        // Pick the whole recessed doorway, including its lit header.
        for(int i=0;i<Stops;i++) {
            const auto& r=rooms[i];
            auto n=r.normal();
            const float side=Vector3DotProduct(ray.direction,n);
            if(side>-.001f)continue;
            auto delta=r.world(0,0,.15f)-ray.position;
            float distance=Vector3DotProduct(delta,n)/side;
            auto p=ray.direction*distance-delta;
            if(distance>0 && p.y>0 && p.y<3.05f && fabsf(p.x*n.z-p.z*n.x)<r.width*.5f)return i;
        }
        // Follow the view back to the real pad through the observation window.
        if(ray.direction.z<0) {
            auto p=ray.position+ray.direction*((6.99f-ray.position.z)/ray.direction.z);
            if(fabsf(p.x)<1.57f && p.y>level+.22f && p.y<level+3.f)return Deck;
        }
        return Hall;
    }
    // Project onto the physical glass, using the same transform as the camera.
    // This keeps the music controls and portrait strip clickable on narrow windows.
    Vector2 screenPoint() const {
        const auto& r=rooms[place];
        auto extent=GetWorldToScreen(r.centre()+Y*(r.display*9/32),current.camera()).y;
        float h=GetScreenHeight()-2*extent;
        return (GetMousePosition()-Vector2{GetScreenWidth()*.5f,extent})*(540.f/h)+Vector2{480,0};
    }
    void advance(float dt,int step=0,bool toggle=false) {
        time+=dt;
        walk=Lerp(walk,walkingTo,1-expf(-8*dt));
        transition=travel>0?std::min(1.f,transition+dt/travel):1;
        float progress=transition;
        View from=origin,to=target();
        showInterior=true;
        if(alignView) {
            // First centre a rotated or zoomed camera in front of the doorway.
            // Reverse that move on arrival to restore the exact deck framing.
            const View centred={{0,4.01f,9.62f-deckOffset},0,14.4f,38};
            float end=1.f-.32f/travel;
            if(place==Deck) {
                if(transition<end) {to=centred;progress=transition/end;}
                else {from=centred;progress=(transition-end)/(1-end);showInterior=false;}
            } else {
                if(transition<1-end) {to=centred;progress=transition/(1-end);showInterior=false;}
                else {from=centred;progress=(transition-1+end)/end;}
            }
        }
        float s=ramp(0,1,progress);
        current={Vector3Lerp(from.eye,to.eye,s),Lerp(from.yaw,to.yaw,s),
                 Lerp(from.pitch,to.pitch,s),Lerp(from.fov,to.fov,s)};
        // Glide straight back with the ship in view. Lower the camera early
        // enough to pass beneath the arch, then reverse the same path on exit.
        if(moving() && travel>1 && showInterior) {
            const float duck=place==Deck ? ramp(.52f,1,progress) : ramp(0,.48f,progress);
            current.eye.y=Lerp(from.eye.y,to.eye.y,duck);
            current.pitch=Lerp(from.pitch,to.pitch,Lerp(duck,s,.38f));
        }
        for(int i=0;i<Stops;++i)
            hall.light[i]=Lerp(hall.light[i],focus==i || place==i?1.f:0.f,1-expf(-15*dt));
        juke.update(dt);
        museum.update(dt,place==Bosses,step,toggle);
        if (place!=Recorder || moving()) box.advance(dt);
        if(!moving() && returning) {
            returning=false;
            go(Deck);
        }
    }
    void update(float dt) {
        if (place==Recorder && !moving()) {
            const BlackBox::Layout layout;
            const auto action=career.active?career.controls(dt,layout,box):box.controls(dt,layout);
            if (action==BlackBox::Action::Deck) returnToDeck();
            else if (action==BlackBox::Action::Career) career.open();
            else if (action==BlackBox::Action::Back) {
                if (career.active) {
                    career.active=false;
                    box.focusCareer();
                } else if (career.reviewing) career.open();
                else go(Hall);
            }
            if (hand) { hand=false; SetMouseCursor(MOUSE_CURSOR_DEFAULT); }
            advance(dt);
            return;
        }
        const Buttons ui;
        const bool naming=place==Lounge && juke.page==Jukebox::Naming;
        const bool navigation=place!=Lounge;
        bool back=!naming && (BackPressed() || (navigation && ui.hit(ui.back)));
        bool home=!naming && (PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1)||IsKeyPressed(KEY_H)||
                              (navigation && ui.hit(ui.fly)));
        bool confirm=ConfirmPressed()||IsKeyPressed(KEY_SPACE);
        bool left=IsKeyPressed(KEY_LEFT)||IsKeyPressed(KEY_A)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        bool right=IsKeyPressed(KEY_RIGHT)||IsKeyPressed(KEY_D)||PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        bool up=IsKeyPressed(KEY_UP)||PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
        bool down=IsKeyPressed(KEY_DOWN)||PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
        bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        int step=0;bool action=false;
        bool pointer=navigation && (ui.over(ui.back)||ui.over(ui.fly));
        if(home || (back && place==Hall))returnToDeck();
        else if(back && place>=0) {
            if(place!=Lounge || !juke.back())go(Hall);
        }
        else if(!moving()) {
            if(place==Hall) {
                float axis=PadAxis(GAMEPAD_AXIS_LEFT_Y);
                if(fabsf(axis)<.18f)axis=0;
                walkingTo=Clamp(walkingTo+(IsKeyDown(KEY_W)-IsKeyDown(KEY_S)-axis)*dt*3.1f+GetMouseWheelMove()*.52f,0,3.8f);
                int at=hover();
                const int previous=focus;
                if(Vector2LengthSqr(GetMouseDelta())>0 || click)focus=at;
                if(left)focus=Lounge;
                if(right)focus=Bosses;
                if(up)focus=Recorder;
                if(down)focus=Hall;
                if(previous!=focus && focus>=0 && !click)PlaySfx(SfxId::MENU_NAVIGATE);
                if(left||right)walkingTo=0;
                pointer|=ui.over(ui.fly)||at!=Hall;
                if((confirm||click)&&focus!=Hall)go(focus);
            } else if(place==Lounge) {
                pointer|=juke.input(screenPoint(),dt);
            } else {
                for(int i=-1;i<=1;i++)pointer|=ui.over(ui.key(i));
                step=int(right||ui.hit(ui.key(1)))-int(left||ui.hit(ui.key(-1)));
                action=confirm||ui.hit(ui.key(0));
                auto p=screenPoint();
                auto over=[&](Rectangle r){return CheckCollisionPointRec(p,r);};
                if(place==Bosses && over({16,28,462,487})) {
                    pointer=true;
                    if(click)action=true;
                }
                if(place==Bosses && over({508,410,414,90})) {
                    pointer=true;
                    if(click)step=int((p.x-508)/69)-museum.index;
                }
            }
        }
        if(step)PlaySfx(SfxId::MENU_NAVIGATE);
        advance(dt,step,action);
        pointer=pointer && !moving() && active();
        if(pointer!=hand) {
            hand=pointer;
            SetMouseCursor(hand?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);
        }
    }

    void header() const {
        const Buttons ui;
        const bool pad=ArcadePad()>=0;
        BeginMode2D({{},{},0,ui.scale});
        DrawRectangleGradientV(0,0,int(ui.w),101,Fade(ink,.94f),Fade(ink,0));
        if(place==Lounge) {
            DrawArcadeText("Arcade Jukebox",27,25,25,frost);
            EndMode2D();
            return;
        }
        ui.button(ui.back,"←",mint);
        for(int i=0;i<3;++i)DrawLineEx({91.f+10*i,49},{100.f+10*i,28},5,mint);
        DrawArcadeText("ARCADE",135,29,19,frost);
        const char* title=place==Hall?"CREW HALL":rooms[place].name;
        DrawArcadeText(TextFormat("/   %s",title),234,29,19,muted);
        ui.button(ui.fly,pad?"←   " PAD_L_TEXT "    Open Deck":"←   H    Open Deck",mint);
        if(place==Bosses && !moving()) {
            const char* action=museum.inspecting?"View pilot":"Inspect ship";
            const float base=ui.h*.5f+271;
            DrawRectangleGradientV(0,int(base),int(ui.w),int(ui.h-base)+1,Fade(ink,0),ink);
            Color c=rooms[place].light;
            DrawRectangleRec({ui.w*.5f-487,base,974,70},deep);
            DrawRectangleRec({ui.w*.5f-487,base,974,2},c);
            for(float side:{-1.f,1.f})for(int n=0;n<7;n++) {
                DrawRectangle(ui.w*.5f+side*(352+n*17)-4,base+23,9,23,n<2?c:panel);
            }
            ui.button(ui.key(-1),"←   Prev exhibit",c);
            ui.button(ui.key(0),TextFormat("%s    %s",pad?PAD_SOUTH_TEXT:"Enter",action),c);
            ui.button(ui.key(1),"Next exhibit   →",c);
        }
        EndMode2D();
    }

    template<class Paint>
    void draw(bool won,Paint paint) const {
        if (place==Recorder && !moving()) {
            if (career.active) career.draw(BlackBox::Layout{});
            else box.drawScreen(BlackBox::Layout{});
            return;
        }
        if(showInterior)for(int id=0;id<Stops;id++){
            BeginTextureMode(hall.screens[id]);
            if(id==Lounge)juke.draw();
            else if(id==Bosses)museum.draw();
            else box.draw();
            EndTextureMode();
        }
        const auto camera=current.camera();
        auto deckCamera=camera;
        deckCamera.target+=Z*deckOffset;
        deckCamera.position+=Z*deckOffset;
        deck.render(won,paint,{},&deckCamera);
        if(showInterior) {
            constexpr int exhibits[]={11,8,7,12,1,3};
            static_assert(std::size(exhibits)==Museum::count);
            BeginMode3D(camera);
            hall.draw(deck.floor,deck.models[exhibits[museum.index]],time,juke.audio.playing());
            EndMode3D();
        }
        if(place!=Deck)header();
    }
};
} // namespace passage
