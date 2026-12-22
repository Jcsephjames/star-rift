// Run the game's menu stick and pad helpers on a non-zero gamepad slot.
#include "fusion/deckState.hpp"
#include <cassert>
#include <cstdio>

namespace {
using Action=fusion::DeckAction;
constexpr int west=GAMEPAD_BUTTON_RIGHT_FACE_LEFT, east=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
constexpr int south=GAMEPAD_BUTTON_RIGHT_FACE_DOWN, north=GAMEPAD_BUTTON_RIGHT_FACE_UP;
int pressed=-1, held=-1, keyboard=-1, keyHeld=-1;
bool connected=true, click=false, holdClick=false;
Vector2 stick{}, mouse{-1,-1};
}

bool IsGamepadAvailable(int id) { return connected && id==2; }
bool IsGamepadButtonPressed(int id,int button) { assert(id==2); return button==pressed; }
bool IsGamepadButtonDown(int id,int button) { assert(id==2); return button==held; }
float GetGamepadAxisMovement(int id,int axis) {
    assert(id==2);
    return axis==GAMEPAD_AXIS_LEFT_X ? stick.x : axis==GAMEPAD_AXIS_LEFT_Y ? stick.y : 0;
}
bool IsKeyPressed(int key) { return key==keyboard; }
bool IsKeyDown(int key) { return key==keyHeld; }
bool IsMouseButtonPressed(int button) { return click && button==MOUSE_BUTTON_LEFT; }
bool IsMouseButtonDown(int button) { return holdClick && button==MOUSE_BUTTON_LEFT; }

namespace {
fusion::DeckState deck;
unsigned mask=0;
Action frame(float dt=1.f/60,bool allow=true,bool back=false) {
    UpdateMenuStick();
    auto action=deck.update(dt,allow,mask,mouse,back);
    click=false;
    pressed=keyboard=-1;
    return action;
}
Action button(int code) { pressed=code; return frame(); }
Action tap(float x,float y) { click=true; mouse={x,y}; return frame(); }

void checkDiscoveries() {
    for (mask=0;mask<128;++mask) {
        deck={};
        assert(button(west)==Action::Open && deck.open);
        assert(deck.item==0);
        unsigned seen=0;
        int count=0;
        for (int i=0;i<7;++i) {
            const unsigned bit=1u<<deck.recipe();
            assert(!(seen & bit));
            seen|=bit;
            assert(deck.item==i && deck.known()==bool(mask&bit));
            if (deck.known()) ++count;
            frame(3);
            assert(deck.fit==float(deck.known()) && deck.assembly==float(deck.known()));
            held=north;
            frame();
            assert(deck.compare==deck.known());
            held=-1;
            assert(button(south)==(deck.known()?Action::Replay:Action::None));
            assert(!deck.compare && deck.assembly==0);
            assert(button(GAMEPAD_BUTTON_LEFT_FACE_DOWN)==Action::Select);
        }
        assert(deck.found==count && seen==127 && deck.item==0);
        assert(button(GAMEPAD_BUTTON_LEFT_FACE_UP)==Action::Select && deck.item==6);
        assert(button(east)==Action::Close && !deck.open && deck.busy());
        assert(button(west)==Action::None); // Closing consumes input.
        frame(1.2f);
        assert(!deck.busy() && deck.inside==0 && deck.fit==0);
    }
}

void checkNavigation() {
    mask=(1u<<3)|(1u<<6)|(1u<<1);
    pressed=west;
    assert(frame(.1f,false)==Action::None && !deck.busy()); // Flagship
    frame();
    stick={0,1};
    held=north;
    assert(button(west)==Action::Open && deck.activate==1);
    frame(3);
    assert(deck.item==0 && !deck.compare); // Ignore the input held before opening.
    assert(deck.inside==1 && deck.assembly==1 && deck.recipe()==3);
    assert(deck.drawerX()==0 && deck.infoY()==0);
    held=-1; stick={};
    frame();
    stick={.1f,.85f};
    assert(frame()==Action::Select && deck.recipe()==6);
    assert(frame(.35f)==Action::None && frame(.12f)==Action::Select && deck.recipe()==1);
    stick={}; frame();
    stick={-.85f,.24f};
    assert(frame()==Action::PreviousShip && deck.slide<0 && deck.recipe()==1);
    stick={}; frame();
    held=GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    assert(button(held)==Action::NextShip && deck.slide>0);
    assert(frame(.48f)==Action::NextShip && deck.recipe()==1);
    held=-1; frame(2);
    assert(button(south)==Action::Replay && deck.assembly==0);
    frame(1);
    assert(deck.assembly>0 && deck.assembly<1);
    held=north;
    frame();
    assert(deck.compare && button(south)==Action::None);
    connected=false;
    frame();
    assert(!deck.compare);
    held=-1;
    connected=true;
    assert(button(east)==Action::Close);
    frame(2);
}

void checkPointerAndKeys() {
    connected=false;
    assert(tap(710,600)==Action::Open);
    frame(2);
    assert(tap(200,260)==Action::Select && deck.recipe()==6);
    assert(tap(1184,664)==Action::NextShip && tap(620,664)==Action::PreviousShip);
    assert(tap(860,760)==Action::Replay);
    holdClick=true;
    tap(1080,762);
    assert(deck.compare);
    holdClick=false;
    frame();
    assert(!deck.compare);
    assert(tap(200,380)==Action::Select && !deck.known());
    assert(tap(855,760)==Action::None && deck.open);
    assert(tap(302,612)==Action::Close);
    frame(2);
    keyboard=KEY_F;
    assert(frame()==Action::Open);
    keyboard=KEY_DOWN;
    assert(frame()==Action::Select);
    keyboard=KEY_RIGHT;
    assert(frame()==Action::NextShip);
    frame(2);
    keyboard=KEY_ENTER;
    assert(frame()==Action::Replay);
    keyHeld=KEY_Y;
    frame();
    assert(deck.compare);
    keyHeld=-1;
    keyboard=KEY_ESCAPE;
    assert(frame()==Action::Close && !deck.compare);
    frame(2);
    keyboard=KEY_X;
    assert(frame()==Action::Open);
    assert(frame(.02f,true,true)==Action::Close); // Top-left arrow during opening.
    frame(.02f);
    assert(!deck.busy() && deck.activate==0);
}
}

int main() {
    checkDiscoveries();
    checkNavigation();
    checkPointerAndKeys();
    std::puts("Fusion viewer controller, stick, keyboard, pointer and all 128 discovery states passed");
}
