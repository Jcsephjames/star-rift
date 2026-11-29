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
inline bool BoostHeld() { return IsKeyDown(KEY_LEFT_SHIFT) || PadDown(GAMEPAD_BUTTON_RIGHT_TRIGGER_1); }
inline bool BrakeHeld() { return IsKeyDown(KEY_S) || PadDown(GAMEPAD_BUTTON_LEFT_TRIGGER_1); }
inline float PadTurn() {
    const int pad = ArcadePad();
    if (pad < 0) return 0.0f;
    const float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    constexpr float deadZone = 0.18f;
    if (x > deadZone) return (x - deadZone) / (1.0f - deadZone);
    if (x < -deadZone) return (x + deadZone) / (1.0f - deadZone);
    return (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ? 0.45f : 0.0f)
         - (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT) ? 0.45f : 0.0f);
}
