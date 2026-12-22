#pragma once
#include "arcadeInput.hpp"
#include <algorithm>
#include <array>

namespace fusion {
enum class DeckAction { None, Open, Close, PreviousShip, NextShip, Select, Replay };

// The Flight Deck owns the actual berth and camera. Browsing cannot buy a
// ship, alter a loadout, or grant a discovery.
struct DeckState {
    static constexpr Rectangle entry{622,583,196,38};
    static constexpr Rectangle backButton{248,594,112,36};
    static constexpr Rectangle replay{788,746,186,32};
    static constexpr Rectangle compareButton{987,746,209,32};
    static constexpr Rectangle row(int i) { return {35,172.f+60*i,328,54}; }
    static constexpr Rectangle arrow(int sign) { return {875.f+282*sign,639,54,50}; }

    bool open=false, compare=false;
    int item=0, found=0;
    float inside=0, clock=0, fit=0, assembly=0, slide=0, back=0, activate=0;

    bool busy() const { return open || travel>0; }
    int recipe(int i) const { return order[i]; }
    int recipe() const { return recipe(item); }
    bool known(int i) const { return i>=0 && i<found; }
    bool known() const { return known(item); }
    float drawerX() const { return -395*(1-ease(.20f,1,inside)); }
    float infoY() const { return 235*(1-ease(.46f,1,inside)); }

    // Call once per frame after UpdateMenuStick. Pointer coordinates are in the
    // same 1440 x 810 UI space as the deck, prior to the drawer slide.
    DeckAction update(float dt, bool allowEntry, unsigned discoveredMask, Vector2 pointer,
                      bool backClicked=false, Rectangle entryButton=entry) {
        dt=std::max(0.f,dt);
        const bool cancel=backClicked || BackPressed();
        const bool click=IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        const bool held=IsKeyDown(KEY_Y) || PadDown(GAMEPAD_BUTTON_RIGHT_FACE_UP);
        if (!busy()) {
            if (!allowEntry || cancel) return DeckAction::None;
            if (!PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT) && !IsKeyPressed(KEY_X) &&
                !IsKeyPressed(KEY_F) && !(click && CheckCollisionPointRec(pointer,entryButton)))
                return DeckAction::None;
            *this={};
            open=true;
            activate=1;
            waitForRelease=held;
            // Present known recipes first, keeping the preview's order within
            // both groups. Hidden rows use their real silhouette but no labels.
            int n=0;
            for (bool visible : {true,false}) {
                for (int index : preferred)
                    if (bool(discoveredMask & (1u<<index))==visible) order[n++]=index;
                if (visible) found=n;
            }
            animate=-.92f; // Allow the inspection camera to approach the pad.
            return DeckAction::Open;
        }

        clock+=dt;
        travel=std::clamp(travel+dt*(open ? 1/1.18f : -1/1.10f),0.f,1.f);
        inside=ease(0,1,travel);
        activate=1-ease(.06f,.24f,clock);
        slide=std::copysign(std::max(0.f,std::abs(slide)-dt*3),slide);
        if (!open) {
            fit=std::max(0.f,fit-dt/.38f);
            back=std::max(0.f,back-dt/.28f);
            if (travel==0) *this={}; // A quick cancel must not leave X highlighted.
            return DeckAction::None;
        }

        const Vector2 menu{pointer.x-drawerX(),pointer.y};
        const Vector2 info{pointer.x,pointer.y-infoY()};
        if (cancel || (click && CheckCollisionPointRec(menu,backButton))) {
            open=false;
            back=1;
            if (compare) fit=0;
            compare=false;
            return DeckAction::Close;
        }
        if (!held) waitForRelease=false;
        if (click) mouseCompare=CheckCollisionPointRec(info,compareButton);
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) mouseCompare=false;
        const bool comparing=mouseCompare || (held && !waitForRelease);
        compare=known() && comparing;
        animate+=dt;
        fit=known() ? ease(-.19f,.16f,animate) : 0;
        assembly=known() ? std::clamp((animate-.22f)/1.34f,0.f,1.f) : 0;

        auto move=navigation(dt);
        if (click) {
            if (CheckCollisionPointRec(info,arrow(-1))) move.x=-1;
            if (CheckCollisionPointRec(info,arrow(1))) move.x=1;
            for (int i=0;i<int(order.size());++i)
                if (CheckCollisionPointRec(menu,row(i))) move.y=i-item;
        }
        if (move.y) {
            item=(item+int(move.y)+int(order.size()))%int(order.size());
            compare=known() && comparing;
            play();
            return DeckAction::Select;
        }
        if (move.x) {
            slide=move.x;
            return move.x<0 ? DeckAction::PreviousShip : DeckAction::NextShip;
        }
        if (known() && !compare && (ConfirmPressed() || IsKeyPressed(KEY_SPACE) ||
                                    (click && CheckCollisionPointRec(info,replay)))) {
            play();
            return DeckAction::Replay;
        }
        return DeckAction::None;
    }

private:
    // Recipe IDs in the order shown in the hangar preview, starting with
    // Rail Cannon, Carrier Group, and Solar Engine.
    static constexpr std::array<int,7> preferred{3,6,1,0,2,4,5};
    std::array<int,7> order=preferred;
    float travel=0, animate=0, repeatTime=0;
    bool mouseCompare=false, waitForRelease=false;
    Vector2 repeat{};

    static float ease(float a,float b,float t) {
        const float p=std::clamp((t-a)/(b-a),0.f,1.f);
        return p*p*(3-2*p);
    }
    void play() {
        animate=std::min(-.08f,clock-.92f);
        fit=assembly=0;
    }
    // Only repeat a direction whose initial press happened in the viewer.
    // In particular, a stick held on entry must first return to neutral.
    Vector2 navigation(float dt) {
        const bool left=IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT);
        const bool right=IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        int vertical=MenuVerticalStep();
        if (vertical || left!=right) {
            repeat=vertical ? Vector2{0,float(vertical)} : Vector2{right?1.f:-1.f,0};
            repeatTime=.46f;
            return repeat;
        }
        if (!repeat.x && !repeat.y) return {};
        const bool down=repeat.x<0 ? IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A) || PadDown(GAMEPAD_BUTTON_LEFT_FACE_LEFT) :
            repeat.x>0 ? IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D) || PadDown(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) :
            repeat.y<0 ? IsKeyDown(KEY_UP) || IsKeyDown(KEY_W) || PadDown(GAMEPAD_BUTTON_LEFT_FACE_UP) :
                         IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S) || PadDown(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
        const float x=PadAxis(GAMEPAD_AXIS_LEFT_X),y=PadAxis(GAMEPAD_AXIS_LEFT_Y);
        const float along=repeat.x*x+repeat.y*y, across=repeat.x*y-repeat.y*x;
        if (!down && (along<.55f || along<std::abs(across))) {
            repeat={};
            return {};
        }
        if ((repeatTime-=dt)>0) return {};
        repeatTime=repeat.x ? .36f : .18f;
        return repeat;
    }
};
} // namespace fusion
