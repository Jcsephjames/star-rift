#pragma once

#include "flybyHull.hpp"
#include "../gameplay/lowOrbit.hpp"

namespace flyby {
constexpr Color ink{5, 10, 20, 255}, paper{244, 249, 253, 255};
constexpr Color mint{116, 240, 218, 255}, gold{255, 196, 103, 255};

// Fixed star positions keep the background steady when switching previews.
inline void sky(bool victory, float t, float scale = 1) {
    BeginMode2D({{}, {}, 0, scale});
    const Color accent = victory ? gold : mint;
    DrawRectangleGradientV(0, 0, 1440, 900, ink, {16, 28, 49, 255});
    DrawCircleGradient(960, 370, 620, Fade(accent, .12f), Fade(accent, 0));
    const float burst = std::exp(-t*1.8f);
    const float travel = victory ? 5*t : 76*t + 380*(1-burst);
    for (int i = 0; i < 580; ++i) {
        const unsigned seed = 2654435761u * unsigned(i + 1);
        const float depth = .12f + ((seed >> 12) & 255)/280.f;
        const float dx = travel * depth;
        const float x = 1460 - std::fmod((seed & 4095)*.36f + dx, 1480.f);
        const float y = std::fmod((seed >> 20)*.22f + dx*.37f, 900.f);
        const float len = victory ? .4f : depth * (2 + 20*burst);
        const Color star = i%7 ? Color{179, 215, 244, 255} : Color{255, 221, 179, 255};
        DrawLineEx({x,y},{x-len,y+len*.37f}, .55f + depth,
                   Fade(star, .18f + .45f*depth + .1f*std::sin(i + 2*t)));
    }

    EndMode2D();

    // Use Rift Fight's rotating planets, including the giant's shadowed rings.
    lowOrbit::load();
    waveSky::Sequence orbit;
    orbit.orbit.worlds[0] = victory ? waveSky::World::Giant : waveSky::World::Earth;
    orbit.orbitSeconds = 42.f + t;
    const auto center = lowOrbit::detail::center(orbit.orbit.course(), orbit.orbit.world(), orbit.orbitSeconds, 0);
    const Vector2 at = victory ? Vector2{284, 206} : Vector2{1240, 1330};
    BeginMode2D({Vector2Scale(at,scale), center, 0.f, scale*(victory ? .7f : 2.12f)});
    lowOrbit::draw(orbit);
    EndMode2D();
    if (!victory) return;
    BeginMode2D({{}, {}, 0, scale});
    // Flecks of glowing debris drift past the departing ship after the battle.
    for (int i = 0; i < 86; ++i) {
        const float age = std::fmod(i*.619f + t*(.09f+.011f*(i%6)), 1.f);
        const float x = std::fmod(157.f*i + age*204.f, 1440.f);
        const float y = 920 - age*960;
        const float alpha = std::sin(PI*age);
        DrawLineEx({x,y}, {x-2, y+3+float(i%5)}, 1 + i%3, Fade(gold, alpha*.7f));
        DrawCircleGradient(int(x), int(y), 10, Fade(gold, alpha*.24f), Fade(gold, 0));
    }
    EndMode2D();
}

struct View {
    Camera3D camera;
    Matrix placement;
    Vector3 right, up;

    float viewport, effectScale;

    View(Vector3 halfSize, bool victory, float t, Vector2 centre = {925,324},
         float height = 570, float viewportHeight = 900)
        : viewport(viewportHeight), effectScale(height/570) {
        const float angle = (victory ? 2.48f : .94f) + .22f*std::sin(t*.46f);
        camera = {{9*std::sin(angle), 6.3f + std::sin(t*.7f), 9*std::cos(angle)},
                  {}, {0,1,0}, 6.3f, CAMERA_ORTHOGRAPHIC};
        const Vector3 back = Vector3Normalize(camera.position);
        right = Vector3Normalize(Vector3CrossProduct(camera.up, back));
        up = Vector3CrossProduct(back, right);
        const float arrival = victory ? 0 : std::exp(-t*3.6f);
        const float bank = .10f*std::sin(t*1.45f) - .44f*arrival;
        // Keep wide ships and deep haulers clear of the callsign during the bank.
        auto extent = [&](Vector3 axis) {
            const auto local = Vector3Transform(axis, MatrixRotateZ(-bank));
            return std::abs(local.x)*halfSize.x + std::abs(local.y)*halfSize.y +
                   std::abs(local.z)*halfSize.z;
        };
        const float unit = std::max({6.1f/900, extent(right)/465, extent(up)/285}) / effectScale;
        camera.fovy = unit*viewport;
        const Vector3 offset = Vector3Add(Vector3Scale(right, (centre.x - 720 - 860*arrival)*unit),
            Vector3Scale(up, (viewport*.5f - centre.y + effectScale*(9*std::sin(t*1.7f) - 357*arrival))*unit));
        placement = MatrixMultiply(MatrixRotateZ(bank), MatrixTranslate(offset.x, offset.y, offset.z));
    }

    // Project onto the active render target even when the desktop is letterboxed.
    Vector2 project(Vector3 point) const {
        const auto world = Vector3Transform(point, placement);
        const float scale = viewport / camera.fovy;
        return {720 + scale*Vector3DotProduct(world, right), viewport*.5f - scale*Vector3DotProduct(world, up)};
    }
};

inline void trail(Vector2 origin, Vector2 direction, float length, float radius, Color color) {
    const Vector2 side{-direction.y*radius, direction.x*radius};
    const auto tip = Vector2Add(origin, Vector2Scale(direction, length));
    DrawTriangle(Vector2Add(origin, side), tip, Vector2Subtract(origin, side), color);
}

inline void propulsion(const View& view, const Hull& model, Color engine, Color beam, bool victory, float t,
                       bool drawExhaust = true) {
    const float scale = view.effectScale;
    const Vector2 aft = Vector2Normalize(Vector2Subtract(view.project({0,0,1}), view.project({})));
    for (int i = 0; drawExhaust && i < model.engineCount; ++i) {
        const auto p = view.project(model.engine(i));
        const float length = scale * (victory ? 96 : 228) * (1+.05f*std::sin(38*t+i));
        DrawCircleGradient(int(p.x), int(p.y), 86*scale, Fade(engine, .7f), Fade(engine, 0));
        trail(p, aft, length*1.4f, 24*scale, Fade(engine, .18f));
        trail(p, aft, length, 14*scale, Fade(engine, .85f));
        trail(p, aft, length*.65f, 8*scale, ColorLerp(engine, WHITE, .58f));
        trail(p, aft, length*.34f, 4*scale, WHITE);
    }
    if (victory || t < .72f) return;
    const float cycle = std::fmod(t-.72f, 1.64f);
    for (int shot = 0; shot < 3; ++shot) {
        const float age = cycle - .16f*shot;
        if (age < 0 || age > .9f) continue;
        for (int i = 0; i < model.muzzleCount; ++i) {
            const auto p = view.project(model.muzzle(i));
            const auto tail = Vector2Subtract(p, Vector2Scale(aft, age*1080));
            const auto head = Vector2Subtract(tail, Vector2Scale(aft, 82));
            DrawLineEx(tail, head, 15, Fade(beam, .18f));
            DrawLineEx(tail, head, 7, beam);
            DrawLineEx(tail, head, 2, ColorLerp(beam, WHITE, .8f));
            DrawCircleGradient(int(p.x), int(p.y), 44, Fade(beam, std::max(0.f, 1-7*age)), Fade(beam,0));
        }
    }
}

inline void caption(Font font, const char* title, const char* hull, const char* record, bool victory, float opacity = 1) {
    // Long, bright wakes can cross the callsign as the ship banks.
    DrawRectangleGradientV(0, 464, 1440, 166, Fade(ink, 0), Fade(ink, .74f));
    DrawRectangleGradientV(0, 630, 1440, 190, Fade(ink, .74f), Fade(ink, .98f));
    DrawRectangle(0, 820, 1440, 80, Fade(ink, .98f));
    const Color accent = victory ? gold : mint;
    auto label = [&](const char* text, float x, float y, float size, Color color) {
        DrawTextEx(font, text, {x, y}, size, 0, Fade(color,opacity));
    };
    DrawRectangle(76, 595, 45, 4, Fade(accent,opacity));
    label(victory ? "VICTORY" : "LAUNCH", 135, 584, 22, accent);
    const float width = MeasureTextEx(font, title, 66, 0).x;
    label(title, 72, 619, 66*std::min(1.f, 1280/std::max(width, 1.f)), paper);
    label(hull, 76, 706, 23, {166, 189, 212, 255});
    label(record, 76, 751, 20, paper);
}
} // namespace flyby
