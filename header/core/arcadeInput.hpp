#pragma once
#include <raylib.h>

inline int ArcadePad() {
    for (int pad = 0; pad < 4; ++pad) if (IsGamepadAvailable(pad)) return pad;
    return -1;
}
inline bool PadPressed(int button) {
    const int pad = ArcadePad();
    return pad >= 0 && IsGamepadButtonPressed(pad, button);
}
inline bool PadDown(int button) {
    const int pad = ArcadePad();
    return pad >= 0 && IsGamepadButtonDown(pad, button);
}
inline bool ConfirmPressed() { return IsKeyPressed(KEY_ENTER) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN); }
inline bool BackPressed() { return IsKeyPressed(KEY_BACKSPACE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT); }
inline bool PausePressed() { return IsKeyPressed(KEY_P) || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT); }
inline float PadAxis(int axis) {
    const int pad = ArcadePad();
    return pad < 0 ? 0.0f : GetGamepadAxisMovement(pad, axis);
}
inline bool BoostHeld() { return IsKeyDown(KEY_LEFT_SHIFT) || PadAxis(GAMEPAD_AXIS_RIGHT_Y) < -0.35f; }
inline bool BrakeHeld() { return IsKeyDown(KEY_S) || PadAxis(GAMEPAD_AXIS_RIGHT_Y) > 0.35f; }
inline float PadTurnRate(float standardRate, float precisionRate) {
    const int pad = ArcadePad();
    if (pad < 0) return 0.0f;
    const float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    constexpr float deadZone = 0.18f;
    const float rate = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_TRIGGER) > 0.25f
        ? precisionRate : standardRate;
    if (x > deadZone) return rate * (x - deadZone) / (1.0f - deadZone);
    if (x < -deadZone) return rate * (x + deadZone) / (1.0f - deadZone);
    return (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ? precisionRate : 0.0f)
         - (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT) ? precisionRate : 0.0f);
}
