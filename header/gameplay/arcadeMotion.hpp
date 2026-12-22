#pragma once
#include "arcadeTrail.hpp"
#include "shipHull.hpp"
#include <raymath.h>

namespace arcade3d {
// Visual state is stepped once per pilot, never once per draw or wrap copy.
// The simulation still uses Roll's original width and length factors.
struct Attitude {
    float bank = 0, pitch = 0, thrust = .55f, recoil = 0;
    int rollSide = 0;
    EngineTrail trail;

    void update(float dt, float turnRate, float power, bool fired,
                const flight::Roll& roll = {}, float heading = 0) {
        if (dt <= 0) return;
        const float ease = 1.f - std::exp(-12.f*dt);
        const float lean = std::clamp(turnRate / flight::normalTurnRate,-1.55f,1.55f);
        bank += (-lean*16.f*DEG2RAD-bank)*ease;
        power = std::clamp(power,0.f,1.f);
        thrust += (power-thrust)*ease;
        pitch += ((.55f-power)*.37f-pitch)*ease;
        recoil = fired ? 1.f : std::max(0.f,recoil-dt/.115f);
        if (roll.remaining <= 0 || roll.sliding() || roll.reversing()) rollSide = 0;
        else if (!rollSide) {
            const auto forward = flight::forward(heading);
            rollSide = (roll.velocity.y*forward.x - roll.velocity.x*forward.y) < 0 ? -1 : 1;
        }
    }

    float rollAngle(const flight::Roll& roll) const {
        if (!rollSide || roll.remaining <= 0) return bank;
        const float t = 1 - roll.remaining / flight::Roll::duration;
        // Ease out the normal turn lean as the wings go edge-on.
        return bank * std::pow(std::cos(PI*t), 8.f) - rollSide * (2*PI*t);
    }
};

// Align model X/Z to the opaque sprite envelope, including asymmetric padding.
// Both the gun fit and the hull placement use this same pair of inverse maps.
struct Fit {
    Vector3 pivot{}, units{};
    Rectangle face{};
    Fit() = default;
    Fit(BoundingBox box, const flight::art::Hull& art) {
        if (!art.count) return;
        float left=art.width, top=art.height, right=0, bottom=0;
        for (int i=0; i<art.count; ++i) {
            const auto& b=art.blocks[i];
            left=std::min(left,float(b.x)); top=std::min(top,float(b.y));
            right=std::max(right,float(b.x+b.w)); bottom=std::max(bottom,float(b.y+b.h));
        }
        const auto size=Vector3Subtract(box.max,box.min);
        if (size.x<=0 || size.z<=0) return;
        face={left,top,right-left,bottom-top};
        units.x=face.width/size.x;
        units.z=face.height/size.z;
        units.y=std::min(units.x,units.z);
        pivot={box.min.x+(art.width*.5f-left)/units.x,(box.min.y+box.max.y)*.5f,
               box.min.z+(art.height*.5f-top)/units.z};
    }

    Matrix placement(const flight::hull::Pose& pose, float bank, float pitch) const {
        auto m=MatrixTranslate(-pivot.x,-pivot.y,-pivot.z);
        m=MatrixMultiply(m,MatrixScale(units.x*pose.scale,units.y*pose.scale,units.z*pose.scale));
        m=MatrixMultiply(m,MatrixRotateZ(bank));
        m=MatrixMultiply(m,MatrixRotateX(pitch));
        // A north-facing craft's nose is -Z. Clockwise headings turn it toward +X.
        const Matrix world{pose.right.x,0,-pose.forward.x,pose.centre.x,
                           0,1,0,0,
                           pose.right.y,0,-pose.forward.y,pose.centre.y,
                           0,0,0,1};
        return MatrixMultiply(m,world);
    }

    Matrix placement(const flight::hull::Pose& pose, const Attitude& attitude,
                     const flight::Roll& roll) const {
        if (!roll.reversing()) return placement(pose,attitude.rollAngle(roll),attitude.pitch);

        // The nose points straight up at the instant horizontal speed is zero.
        // Weight the two unequal legs so the pitch is smooth through the apex.
        const float elapsed=roll.duration-roll.remaining;
        const float in=elapsed*(roll.duration-roll.apex);
        const float t=in/(in+roll.remaining*roll.apex);
        const float loop=PI*t*t*(3-2*t);

        // pullUp already turns the gameplay heading by 135–180 degrees.
        // Replace the half-turn with a pitch and a matching axial roll, keeping
        // any oblique exit angle and this particular arena copy's centre.
        const float arc=std::remainder(roll.exitHeading-roll.entry,360.f);
        const float swept=std::abs(Vector2Angle(flight::forward(roll.entry),pose.forward));
        const float twist=swept*(180.f/arc);
        auto visual=pose;
        visual.forward=Vector2Rotate(pose.forward,-twist);
        visual.right={-visual.forward.y,visual.forward.x};
        return placement(visual,attitude.bank+twist,loop+attitude.pitch*std::cos(loop));
    }
};
}
