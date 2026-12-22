#pragma once
#include "flightModel.hpp"
#include <raylib.h>
#include <cmath>

// String literals so a prompt can include several buttons without a formatting buffer.
#ifdef STAR_RIFT_VITA
#define PAD_SOUTH_TEXT "✕"
#define PAD_EAST_TEXT "○"
#define PAD_WEST_TEXT "□"
#define PAD_NORTH_TEXT "△"
#define PAD_ROLL_TEXT "L / R"
#define PAD_L_TEXT "L"
#define PAD_R_TEXT "R"
#define PAD_TIGHT_TEXT PAD_WEST_TEXT
#else
#define PAD_SOUTH_TEXT "A"
#define PAD_EAST_TEXT "B"
#define PAD_WEST_TEXT "X"
#define PAD_NORTH_TEXT "Y"
#define PAD_ROLL_TEXT "LB / RB"
#define PAD_L_TEXT "LB"
#define PAD_R_TEXT "RB"
#define PAD_TIGHT_TEXT "LT"
#endif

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
// Each launch scene needs a fresh press. Holding the launch button plays both.
inline bool SkipLaunchPressed(float elapsed) {
    return elapsed > .28f && (ConfirmPressed() || IsKeyPressed(KEY_SPACE) ||
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_LEFT));
}
inline bool BackPressed(bool allowPadBack=true) {
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE)
        || (allowPadBack && PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
}
inline bool PausePressed() { return IsKeyPressed(KEY_P) || PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT); }
inline float PadAxis(int axis) {
    const int pad = ArcadePad();
    return pad < 0 ? 0.0f : GetGamepadAxisMovement(pad, axis);
}
struct DodgeStick {
    bool armed = false;
    Vector2 read(Vector2 stick) {
        const float length = std::hypot(stick.x,stick.y);
        if (length < .30f) armed = true;
        if (!armed || length < .70f) return {};
        armed = false;
        return {stick.x/length,stick.y/length};
    }
};

// Sample both sticks once per frame, including menus and pauses. A held stick
// must return to neutral before it can move a selection or start a dodge.
inline int menuStickPress = GAMEPAD_BUTTON_UNKNOWN;
inline Vector2 dodgeFlick{};
inline void UpdateMenuStick() {
    static bool armed = false;
    static DodgeStick dodge;
    static int previousPad = -1;
    menuStickPress = GAMEPAD_BUTTON_UNKNOWN;
    dodgeFlick = {};
    const int pad = ArcadePad();
    if (pad != previousPad) {
        armed = false;
        dodge = {};
        previousPad = pad;
    }
    if (pad < 0) return;

    dodgeFlick = dodge.read({GetGamepadAxisMovement(pad,GAMEPAD_AXIS_RIGHT_X),
                             GetGamepadAxisMovement(pad,GAMEPAD_AXIS_RIGHT_Y)});
    const float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    const float y = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y);
    const float ax = std::fabs(x);
    const float ay = std::fabs(y);
    if (ax < 0.30f && ay < 0.30f) armed = true;
    if (!armed || (ax < 0.60f && ay < 0.60f)) return;

    armed = false;
    if (ax >= ay) menuStickPress = x < 0 ? GAMEPAD_BUTTON_LEFT_FACE_LEFT : GAMEPAD_BUTTON_LEFT_FACE_RIGHT;
    else menuStickPress = y < 0 ? GAMEPAD_BUTTON_LEFT_FACE_UP : GAMEPAD_BUTTON_LEFT_FACE_DOWN;
}
inline bool PadNavPressed(int direction) {
    return PadPressed(direction) || menuStickPress == direction;
}
inline int MenuVerticalStep() {
    const bool next = IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    const bool prev = IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || PadNavPressed(GAMEPAD_BUTTON_LEFT_FACE_UP);
    return int(next) - int(prev);
}
inline bool BombPressed() { return IsKeyPressed(KEY_SPACE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN); }
inline bool BoostHeld() { return IsKeyDown(KEY_LEFT_SHIFT) || PadDown(GAMEPAD_BUTTON_LEFT_TRIGGER_1); }
inline bool BrakeHeld() { return IsKeyDown(KEY_S) || PadDown(GAMEPAD_BUTTON_RIGHT_TRIGGER_1); }
// A direction used to issue an order must be released before it steers or brakes.
// Other controls, including the analogue stick, remain live.
struct ConsumedDirection {
    int key = KEY_NULL, button = GAMEPAD_BUTTON_UNKNOWN;
    void update() {
        if (key && !IsKeyDown(key)) key=KEY_NULL;
        if (button && !PadDown(button)) button=GAMEPAD_BUTTON_UNKNOWN;
    }
};
enum class FlightLayout { Campaign, Arcade, Equipment };
inline float PadTurnRate(float standardRate, float fastRate, int consumed, bool reserveDpad,
                         [[maybe_unused]] FlightLayout layout) {
    const int pad = ArcadePad();
    if (pad < 0) return 0.0f;
    const float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    constexpr float deadZone = 0.18f;
#ifdef STAR_RIFT_VITA
    // Square is reserved for equipment. Full stick travel gives tight turns
    // in those runs, leaving the D-pad at the standard rate.
    const bool fast = layout == FlightLayout::Equipment ? std::fabs(x) > deadZone
        : IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
#else
    const bool fast = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_TRIGGER) > 0.25f ||
                      IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2);
#endif
    const float rate = fast ? fastRate : standardRate;
    if (x > deadZone) return rate * (x - deadZone) / (1.0f - deadZone);
    if (x < -deadZone) return rate * (x + deadZone) / (1.0f - deadZone);
    if (reserveDpad) return 0.f;
    auto down = [&](int button) { return consumed!=button && IsGamepadButtonDown(pad,button); };
    return (down(GAMEPAD_BUTTON_LEFT_FACE_RIGHT) - down(GAMEPAD_BUTTON_LEFT_FACE_LEFT))*rate;
}

inline flight::Controls ReadFlightControls(ConsumedDirection consumed={}, bool reserveDpad=false,
                                            FlightLayout layout=FlightLayout::Campaign) {
    constexpr float normalRate = 120.f, fastRate = 175.f;
    auto held = [&](int key, int alternate) { return IsKeyDown(key) || (consumed.key!=alternate && IsKeyDown(alternate)); };
    const int normal = held(KEY_D, KEY_RIGHT) - held(KEY_A, KEY_LEFT);
    const int fast = IsKeyDown(KEY_E) - IsKeyDown(KEY_Q);
    // Select one steering input so holding D and E together cannot stack turn rates.
    const float turn = fast ? fast*fastRate : normal ? normal*normalRate
                           : PadTurnRate(normalRate,fastRate,consumed.button,reserveDpad,layout);
    const bool left = IsKeyPressed(KEY_Z), right = IsKeyPressed(KEY_X);
    const bool brake = BrakeHeld() || (consumed.key!=KEY_DOWN && IsKeyDown(KEY_DOWN))
                    || (!reserveDpad && consumed.button!=GAMEPAD_BUTTON_LEFT_FACE_DOWN && PadDown(GAMEPAD_BUTTON_LEFT_FACE_DOWN));
    const int flipButton = layout == FlightLayout::Equipment ? GAMEPAD_BUTTON_LEFT_FACE_UP : GAMEPAD_BUTTON_RIGHT_FACE_UP;
    const bool flip = IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_RIGHT_CONTROL)
                   || (consumed.button!=flipButton && PadPressed(flipButton));
    // Arcade's UpdateBombs owns both the button press and the ammo check.
    const bool bomb = layout == FlightLayout::Campaign && BombPressed();
    return {turn, !brake && BoostHeld(), brake, int(right)-int(left), bomb, flip,
            flight::RollSpace::Screen, dodgeFlick};
}
