#pragma once
#include <raylib.h>
#include <algorithm>

inline constexpr int gameWidth = 1920;
inline constexpr int gameHeight = 1080;
inline constexpr bool yWrapping = true;

inline constexpr int screenWidth = gameWidth;
inline constexpr int screenHeight = gameHeight;
inline constexpr int uiWidth = 1440;
inline constexpr int uiHeight = 810;
inline constexpr float uiScale = float(screenWidth) / uiWidth;
static_assert(screenWidth * uiHeight == screenHeight * uiWidth);

namespace flight {
// Arcade applies shake to the drawing matrix. Leave room for it when
// rejecting geometry in world coordinates, including at a wrapping seam.
inline constexpr float maxHitShake = 11.f;

struct View {
    Vector2 origin{};
    float zoom = 1.f;

    // Multiplying by the reciprocal gives exactly 1600 x 900 at 1.2x.
    constexpr float width() const { return screenWidth * (1.f / zoom); }
    constexpr float height() const { return screenHeight * (1.f / zoom); }

    constexpr Camera2D camera() const {
        return {{}, origin, 0.f, zoom};
    }

    constexpr bool visible(Vector2 p, float margin) const {
        return p.x >= origin.x-margin && p.x <= origin.x+width()+margin &&
               p.y >= origin.y-margin && p.y <= origin.y+height()+margin;
    }
};

// The full arena determines shot lifetime regardless of the player's view.
inline constexpr View arena{};
static_assert(screenWidth == gameWidth && screenHeight == gameHeight);

#ifdef STAR_RIFT_VITA
inline constexpr float arcadeZoom = 1.2f;
#else
inline constexpr float arcadeZoom = 1.f;
#endif

inline constexpr View arcadeView(Vector2 pilot, Vector2 shake = {}) {
    if constexpr (arcadeZoom == 1.f) return {shake, 1.f};
    // Stop each axis independently. Once pinned, even a hit can't pull the
    // camera away from the border or expose the far side of the wrap.
    auto follow = [](float position, float span, float extent, float kick) {
        const float start = position - span * .5f;
        const float limit = extent - span;
        if (start <= 0.f) return 0.f;
        if (start >= limit) return limit;
        return std::clamp(start + kick / arcadeZoom, 0.f, limit);
    };
    View view{{}, arcadeZoom};
    view.origin = {follow(pilot.x, view.width(), gameWidth, shake.x),
                   follow(pilot.y, view.height(), gameHeight, shake.y)};
    return view;
}
}

namespace campaign::flightView {
#ifdef STAR_RIFT_VITA
inline constexpr float zoom = 1.2f;
#else
inline constexpr float zoom = 1.f;
#endif
inline constexpr float width = screenWidth / zoom, height = screenHeight / zoom;
inline constexpr float worldToHud = zoom / uiScale;

inline constexpr Vector2 hudPoint(Vector2 relative) {
    return {relative.x * worldToHud, relative.y * worldToHud};
}

inline constexpr bool visible(Vector2 p, float margin, Vector2 origin = {}) {
    return flight::View{origin, zoom}.visible(p, margin);
}

// In a bounded sector, leave room for the instruments at the perimeter.
inline constexpr Vector2 sectorOrigin(Vector2 pilot, float sectorWidth, float sectorHeight) {
    return {std::clamp(pilot.x - width / 2, -75 / worldToHud, sectorWidth - width + 75 / worldToHud),
            std::clamp(pilot.y - height / 2, -185 / worldToHud, sectorHeight - height + 125 / worldToHud)};
}
}
