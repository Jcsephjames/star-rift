#pragma once
#include "arcadeText.hpp"
#include "globals.hpp"

namespace arcadeButtons {
// Input has already been mapped into the game's render target by main.cpp.
inline Vector2 pointer() {
    const Vector2 p = GetMousePosition();
    return {p.x / uiScale, p.y / uiScale};
}
inline bool hovered(Rectangle rect) { return CheckCollisionPointRec(pointer(), rect); }
inline bool clicked(Rectangle rect) { return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered(rect); }
inline bool pointing() {
    const auto delta = GetMouseDelta();
    return delta.x || delta.y || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
inline constexpr Rectangle back{16, 16, 54, 54};

inline void draw(Rectangle rect, const char* text, Color accent, int size = 18, bool enabled = true) {
    const bool hot = enabled && hovered(rect);
    const Color ink{12, 23, 27, 255};
    const Color border = enabled ? accent : Color{86, 99, 109, 255};
    DrawRectangleRec(rect, hot ? accent : ink);
    DrawRectangleLinesEx(rect, 2, border);
    DrawArcadeText(text, int(rect.x + (rect.width - ArcadeWidth(text, size)) / 2),
                   int(rect.y + (rect.height - size) / 2), size, hot ? ink : border);
}

inline void drawBack(Color accent) {
    if (hovered(back)) DrawRectangleRec(back, Fade(accent, .16f));
    const float x = back.x + back.width / 2, y = back.y + back.height / 2;
    DrawLineEx({x + 6, y - 12}, {x - 6, y}, 4, accent);
    DrawLineEx({x - 6, y}, {x + 6, y + 12}, 4, accent);
}
}
