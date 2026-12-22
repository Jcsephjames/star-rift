#pragma once
#include "shipHull.hpp"

namespace arcadeLivery {
inline constexpr Color hazard{255, 213, 80, 255};
inline constexpr Color gold{255, 215, 80, 255};
inline constexpr Color crimson{255, 90, 90, 255};

// Clip the industrial bands to opaque hull blocks and blend the original
// pixels back across the paint so rivets and panel shading still show.
inline void drawHazardPaint(Texture2D art, const flight::hull::Pose& pose, float angle, float opacity = 1) {
    const auto& sprite = pose.model.sprite;
    if (!art.id || !sprite.count || sprite.width != art.width || sprite.height != art.height) return;

    constexpr struct { float top, bottom; Color color; } bands[] = {
        {.38f, .45f, {37, 35, 32, 255}},
        {.45f, .67f, hazard},
        {.67f, .74f, {37, 35, 32, 255}},
        {.74f, .85f, hazard}
    };
    for (const auto& band : bands) {
        for (int i = 0; i < sprite.count; ++i) {
            const auto& block = sprite.blocks[i];
            const float top = std::max(float(block.y), sprite.height * band.top);
            const float bottom = std::min(float(block.y + block.h), sprite.height * band.bottom);
            if (bottom <= top) continue;

            const float width = block.w, height = bottom - top;
            const auto position = pose.world(block.x + width * .5f, (top + bottom) * .5f);
            const Rectangle source{float(block.x), top, pose.across < 0 ? -width : width, height};
            const Rectangle dest{position.x, position.y, width * std::abs(pose.across), height * pose.along};
            const Vector2 origin{dest.width * .5f, dest.height * .5f};
            DrawRectanglePro(dest, origin, angle, Fade(band.color, .93f * opacity));
            DrawTexturePro(art, source, dest, origin, angle, Fade(WHITE, .25f * opacity));
        }
    }
}

inline constexpr float launchDuration = .68f;
inline constexpr float victoryDuration = 1.65f;

inline void drawLaunchFlare(Vector2 tail, Vector2 forward, float age, float extent, Color colour) {
    if (age < 0 || age >= launchDuration) return;
    const float t = age / launchDuration;
    const float alpha = (1 - t) * (1 - t);
    const Vector2 right{-forward.y, forward.x};
    for (int i = -1; i <= 1; ++i) {
        const Vector2 root{tail.x + right.x * i * extent * .13f, tail.y + right.y * i * extent * .13f};
        const float length = extent * (i ? .62f : 1.f) * (1 + .45f * t);
        const Vector2 tip{root.x - forward.x * length, root.y - forward.y * length};
        DrawLineEx(root, tip, (i ? 5.f : 9.f) * (1 - t), Fade(colour, alpha * .75f));
        DrawLineEx(root, {root.x - forward.x * length * .6f, root.y - forward.y * length * .6f},
                   (i ? 2.f : 4.f) * (1 - t), Fade({255, 245, 211, 255}, alpha));
    }
}

inline void drawVictorySparks(Vector2 origin, float age, float extent) {
    if (age < 0 || age >= victoryDuration) return;
    const float t = age / victoryDuration;
    const float fade = (1 - t) * (1 - t);
    for (int i = 0; i < 44; ++i) {
        const float angle = (2 * PI / 44) * i + sinf(i * 4.1f) * .12f;
        const float speed = .55f + .45f * ((i * 13 % 23) / 22.f);
        const Vector2 dir{cosf(angle), sinf(angle)};
        const float distance = extent * (.18f + speed * t);
        const float length = extent * (.05f + .035f * (i % 3)) * (1 - t);
        const Vector2 tip{origin.x + dir.x * distance, origin.y + dir.y * distance};
        const Vector2 tail{tip.x - dir.x * length, tip.y - dir.y * length};
        DrawLineEx(tail, tip, i % 3 == 0 ? 3.f : 2.f, Fade(i % 3 == 0 ? RAYWHITE : hazard, fade));
        DrawCircleV(tip, 1 + 1.6f * fade, Fade({255, 242, 179, 255}, fade));
    }
}
}
