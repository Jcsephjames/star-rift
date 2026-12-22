#pragma once

#include "arcadeInput.hpp"
#include <algorithm>

namespace studio {
// One deliberate step for a tap, then repeat while the stick or D-pad is held.
// Keep the analogue values for direct manipulation of the two-dimensional picker.
struct Navigation {
    int dx=0, dy=0, shoulder=0;
    float horizontal=0, vertical=0, hue=0;
    bool accept=false, back=false;
    int heldX=0, heldY=0;
    float delay=0;

    void read(float dt) {
        accept=ConfirmPressed() || IsKeyPressed(KEY_KP_ENTER);
        back=IsKeyPressed(KEY_ESCAPE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        const int l=GAMEPAD_BUTTON_LEFT_TRIGGER_1,r=GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
        shoulder=int(PadPressed(r) || IsKeyPressed(KEY_E) || IsKeyPressed(KEY_TAB))
                -int(PadPressed(l) || IsKeyPressed(KEY_Q));
        hue=float(PadDown(r) || IsKeyDown(KEY_E))-float(PadDown(l) || IsKeyDown(KEY_Q));
        if (shoulder) hue=shoulder;

        auto axis=[](int axis,int minus,int plus,int keyMinus,int keyPlus) {
            auto held=[](int button,int key) {
                return PadDown(button) || PadPressed(button) || IsKeyDown(key) || IsKeyPressed(key);
            };
            const int digital=int(held(plus,keyPlus))-int(held(minus,keyMinus));
            if (digital) return float(digital);
            const float v=PadAxis(axis);
            return std::abs(v)<.22f ? 0.f : v;
        };
        horizontal=axis(GAMEPAD_AXIS_LEFT_X,GAMEPAD_BUTTON_LEFT_FACE_LEFT,GAMEPAD_BUTTON_LEFT_FACE_RIGHT,KEY_LEFT,KEY_RIGHT);
        vertical=axis(GAMEPAD_AXIS_LEFT_Y,GAMEPAD_BUTTON_LEFT_FACE_UP,GAMEPAD_BUTTON_LEFT_FACE_DOWN,KEY_UP,KEY_DOWN);
        int x=0,y=0;
        if (std::max(std::abs(horizontal),std::abs(vertical))>.5f) {
            if (std::abs(horizontal)>std::abs(vertical)) x=horizontal>0?1:-1;
            else y=vertical>0?1:-1;
        }
        dx=dy=0;
        delay-=dt;
        if (x!=heldX || y!=heldY || delay<=0) {
            dx=x; dy=y;
            delay=(x!=heldX || y!=heldY) ? .34f : .105f;
            heldX=x; heldY=y;
        }
    }
};
} // namespace studio
