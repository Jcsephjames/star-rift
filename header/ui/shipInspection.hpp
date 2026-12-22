#pragma once
#include <raylib.h>

// The pose belongs to the current berth, never to the shared GLB.
struct ShipInspection {
    float yaw = 0, pitch = 0;
    Vector2 press{}, previous{};
    bool captured = false, dragging = false;

#ifdef STAR_RIFT_VITA
    static constexpr const char* padHint = "Right stick   Rotate    /    L   Reset";
#endif
    void rotateWithPad(float dt);
    void begin(Vector2 mouse) {
        press = previous = mouse;
        captured = true;
        dragging = false;
    }
    void cancel() { captured = dragging = false; }
    // A release within the drag threshold is a normal click at the press point.
    bool move(Vector2 mouse, bool held);
};
