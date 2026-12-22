#include "flagshipCinematic.hpp"
#include "arcadeModels.hpp"
#include "campaignFaction.hpp"
#include "playfield.hpp"
#include "ship.hpp"
#include "textures.hpp"
#include "waveBackground.hpp"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace flagshipCinematic {
namespace {
using Side = ShipAllegiance;
constexpr Color flame{255, 100, 31, 255}, hot{255, 225, 153, 255};
constexpr Vector2 centre{screenWidth * .5f, screenHeight * .47f};

float unit(float x) { return std::clamp(x, 0.f, 1.f); }

// Reactor and secondary blast sites in each flagship's own sprite.
struct Hull {
    Texture2D sprite;
    Color light;
    Vector2 core, charges[4];
};

Hull hull(Side side, float t) {
    if (side == Side::REBELLION)
        return {lastLightTexture, {72, 242, 204, 255}, {.50f,.66f},
                {{.19f,.40f}, {.78f,.68f}, {.82f,.29f}, {.23f,.82f}}};
    if (side == Side::OUTCASTS)
        return {outcastRook, {255, 79, 98, 255}, {.50f,.52f},
                {{.20f,.68f}, {.76f,.43f}, {.48f,.26f}, {.80f,.78f}}};
    const bool exposed = t > .46f && UsesFleetEffects() && furnaceExposed.id;
    return {exposed ? furnaceExposed : StyledShipTexture(deathStar), {255, 137, 48, 255}, {.5f,.5f},
            {{.22f,.42f}, {.72f,.65f}, {.56f,.18f}, {.48f,.82f}}};
}

// Each plate is four textured quads. Shared, uneven edges let the undamaged
// sprite split apart without pre-cutting extra textures for every livery.
Vector2 joint(int x, int y) {
    const float u = x > 0 && x < 8 ? .009f * ((x*7 + y*13) % 11 - 5) : 0.f;
    const float v = y > 0 && y < 8 ? .009f * ((x*11 + y*3) % 9 - 4) : 0.f;
    return {x * .125f + u, y * .125f + v};
}

struct Shot {
    float size, angle;
    Vector2 at(Vector2 uv) const {
        const auto offset = Vector2Scale(Vector2Subtract(uv, {.5f,.5f}), size);
        return Vector2Add(centre, Vector2Rotate(offset, angle));
    }
};

void breakup(const Hull& ship, Shot shot, float age, float fade) {
    if (!ship.sprite.id) return;
    const Vector2 origin = shot.at(ship.core);
    // The pressure front gives way to a slower, coasting drift.
    const float travel = .40f * (1 - std::exp(-5 * age)) + .58f * age;
    const float heat = std::exp(-1.4f * age);
    const Color tint = ColorLerp({109,115,135,255}, {255,209,168,255}, heat);
    rlSetTexture(ship.sprite.id);
    rlBegin(RL_QUADS);
    rlNormal3f(0, 0, 1);
    rlColor4ub(tint.r, tint.g, tint.b, static_cast<unsigned char>(255 * fade));
    for (int i = 0; i < 16; ++i) {
        const int x = 2 * (i % 4), y = 2 * (i / 4);
        const Vector2 pivot = shot.at(joint(x+1, y+1));
        const Vector2 axis = Vector2Normalize(Vector2Subtract(pivot, origin));
        const float speed = 195 + (149*i) % 266;
        const auto pos = Vector2Add(pivot, Vector2Scale(axis, speed * travel));
        const float spin = (i%3 ? -1 : 1) * age * (.47f + (i*7)%13 * .13f);
        const float fold = .6f + .4f * std::cos(spin * 2);
        auto vertex = [&](int u, int v) {
            const Vector2 uv = joint(x+u, y+v);
            auto local = Vector2Subtract(shot.at(uv), pivot);
            local.x *= fold;
            const auto p = Vector2Add(pos, Vector2Rotate(local, spin));
            rlTexCoord2f(uv.x, uv.y);
            rlVertex2f(p.x, p.y);
        };
        for (int u : {0, 1}) for (int v : {0, 1}) {
            vertex(u,v); vertex(u,v+1); vertex(u+1,v+1); vertex(u+1,v);
        }
    }
    rlEnd();
    rlSetTexture(0);
}

void wave(Vector2 core, Color light, float age, float fade) {
    const float radius = 1190 * (1 - std::exp(-2.45f * age));
    const float edge = unit(1 - age / 1.2f);
    if (edge > 0 && radius > 1) {
        DrawRing(core, radius * .93f, radius, 0, 360, 108, Fade(light, .18f * edge));
        DrawRing(core, std::max(0.f, radius - 6), radius, 0, 360, 108, Fade(hot, .93f * edge));
        DrawRing(core, radius * .84f, radius * .843f, 0, 360, 108, Fade(light, .68f * edge));
    }
    for (int i = 0; i < 170; ++i) {
        const float a = 2.4f * i;
        const float life = .86f + .017f * ((i * 93) % 112);
        if (age >= life) continue;
        const float speed = 65 + (i * i * 73 + i * 431) % 1010;
        const Vector2 ray{std::cos(a),std::sin(a)};
        const float travel = speed * (.35f * age + .21f * (1 - std::exp(-6*age)));
        const float streak = 4 + speed * .092f * std::exp(-4*age);
        const Vector2 p = Vector2Add(core, Vector2Scale(ray, travel));
        const Color tint = i%4 == 0 ? light : i%3 ? hot : flame;
        DrawLineEx(p, Vector2Add(p, Vector2Scale(ray, streak)), 2.f + i%5,
                   Fade(tint, fade * unit((life-age)*2)));
    }
}
} // namespace

void draw(ShipAllegiance defeated, float seconds) {
    if (seconds < 0 || seconds >= duration) return;
    const Hull ship = hull(defeated, seconds);
    const float age = seconds - burstAt;
    const float fade = unit((duration - seconds) / .5f);
    const float approach = 1 - std::exp(-3.2f * std::min(seconds, burstAt));
    const Shot shot{345 + 249 * approach, (-13.f + 9.f * approach) * DEG2RAD};
    const Vector2 core = shot.at(ship.core);
    DrawRectangle(0, 0, screenWidth, screenHeight, Fade({5, 10, 24, 255}, .45f * fade));
    waveSky::halo(centre, 1340, 1090, Fade(ship.light, .20f * fade));
    const int id = defeated==Side::REBELLION ? flight::art::lastLightId :
                   defeated==Side::OUTCASTS ? campaign::rook.id : flight::art::furnaceId;
    const auto model = [&] {
        return arcade3d::drawFinale(id,centre,shot.size,shot.angle*RAD2DEG,age,fade,
            id==flight::art::furnaceId && seconds>.46f && furnaceExposed.id);
    };
    if (age < 0) {
        if (!model()) DrawCenteredSprite(ship.sprite, centre, shot.size, shot.angle * RAD2DEG, WHITE);
    } else {
        // Stagger the venting gas so the fireball keeps rolling out
        // between the plates after the first white-hot pulse subsides.
        for (int i = 0; i < 6; ++i) {
            const float a = 2.4f * i;
            const float distance = (115 + i * 24) * (1 - std::exp(-2.8f * age));
            auto p = Vector2Add(core, Vector2Scale({std::cos(a), std::sin(a)}, distance));
            waveSky::detonation(p, age - .066f*i, 86 + 6*i, a);
        }
        if (!model()) breakup(ship, shot, age, fade);
        wave(core, ship.light, age, fade);
    }
    for (int i = 0; i < 4; ++i)
        waveSky::detonation(shot.at(ship.charges[i]), seconds - .09f - .236f*i, 64 + i*9, 3.7f*i);

    const float power = age < 0 ? std::pow(unit(1 + age), 3.f) : std::exp(-3.6f * age);
    BeginBlendMode(BLEND_ADDITIVE);
    waveSky::halo(core, 970, 720, Fade(ship.light, power));
    waveSky::halo(core, 480, 470, Fade(hot, power));
    waveSky::halo(core, 2200, 58, Fade(hot, power));
    waveSky::halo(core, 1700, 10, Fade(WHITE, power));
    EndBlendMode();

    const int bar = int(134 * unit(seconds * 5) * fade);
    DrawRectangle(0, 0, screenWidth, bar, {3, 5, 12, 255});
    DrawRectangle(0, screenHeight - bar, screenWidth, bar, {3, 5, 12, 255});
}
} // namespace flagshipCinematic
