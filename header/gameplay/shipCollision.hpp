#pragma once
#include "shipHull.hpp"
#include "contact.hpp"

namespace flight::hull {
// An opaque patch of a sprite, or a laser. Its longitudinal axis is a unit vector.
struct Box {
    Vector2 centre, forward;
    float halfLength, halfWidth;

    Vector2 right() const { return {-forward.y,forward.x}; }
    float reach(Vector2 axis) const {
        return halfLength*std::abs(Vector2DotProduct(forward,axis))+
               halfWidth*std::abs(Vector2DotProduct(right(),axis));
    }
};

inline Box patch(const Pose& ship,art::Block b) {
    return {ship.world(b.x+b.w*.5f,b.y+b.h*.5f),ship.forward,
            ship.along*b.h*.5f,std::abs(ship.across)*b.w*.5f};
}
inline Box bounds(const Pose& ship) {
    const auto& art=ship.model.sprite;
    return {ship.centre,ship.forward,ship.along*art.height*.5f,std::abs(ship.across)*art.width*.5f};
}

// Clip the time interval during which two moving boxes overlap on all four
// separating axes. A stationary pair is the same test with zero travel.
inline std::optional<float> entry(const Box& moving,const Box& other,Vector2 travel={}) {
    const auto delta=Vector2Subtract(other.centre,moving.centre);
    float first=0,last=1;
    for (Vector2 axis : {moving.forward,moving.right(),other.forward,other.right()}) {
        const float gap=Vector2DotProduct(delta,axis);
        const float extent=moving.reach(axis)+other.reach(axis);
        const float speed=Vector2DotProduct(travel,axis);
        if (std::abs(speed)<.00001f) {
            if (std::abs(gap)>extent) return {};
        } else {
            float near=(gap-extent)/speed, far=(gap+extent)/speed;
            if (near>far) std::swap(near,far);
            first=std::max(first,near);
            last=std::min(last,far);
            if (first>last) return {};
        }
    }
    return first;
}

inline std::optional<float> strike(const Pose& ship,const Box& bolt,Vector2 travel) {
    if (!entry(bolt,bounds(ship),travel)) return {};
    const auto& art=ship.model.sprite;
    std::optional<float> first;
    for (int i=0;i<art.count;++i) {
        const auto t=entry(bolt,patch(ship,art.blocks[i]),travel);
        if (t && *t==0) return t;
        if (t && (!first || *t<*first)) first=t;
    }
    return first;
}

// Stationary hull patches only need the four separation tests. No time
// interval is needed, and touching edges count as an overlap just as in entry.
inline bool overlaps(const Box& a,const Box& b) {
    const auto delta=Vector2Subtract(b.centre,a.centre);
    auto overlapsOn = [&](Vector2 axis) {
        return std::abs(Vector2DotProduct(delta,axis))<=a.reach(axis)+b.reach(axis);
    };
    return overlapsOn(a.forward) && overlapsOn(a.right()) &&
           overlapsOn(b.forward) && overlapsOn(b.right());
}

inline bool overlaps(const Pose& a,const Pose& b,float margin=0) {
    auto expanded = [margin](Box box) {
        box.halfLength += margin;
        box.halfWidth += margin;
        return box;
    };
    const auto outer=bounds(b);
    if (!overlaps(expanded(bounds(a)),outer)) return false;
    const auto& left=a.model.sprite;
    const auto& right=b.model.sprite;
    for (int i=0;i<left.count;++i) {
        const auto part=expanded(patch(a,left.blocks[i]));
        if (!overlaps(part,outer)) continue;
        for (int j=0;j<right.count;++j)
            if (overlaps(part,patch(b,right.blocks[j]))) return true;
    }
    return false;
}

// Extent of the painted hull along a world-space normal, excluding padding.
inline float reach(const Pose& ship,Vector2 axis) {
    float farthest=0;
    const auto& art=ship.model.sprite;
    for (int i=0;i<art.count;++i) {
        const auto part=patch(ship,art.blocks[i]);
        const float projected=Vector2DotProduct(Vector2Subtract(part.centre,ship.centre),axis);
        farthest=std::max(farthest,projected+part.reach(axis));
    }
    return farthest;
}

inline constexpr float releaseDistance=3.f;

// Reject distant pairs before building poses. A sprite fits inside its
// half-diagonal, and two combat ship radii sum to at most one fighter diameter.
inline bool mayContact(Vector2 offset,bool& touching,float radii=fighterSize) {
    const float span=1.415f*radii+releaseDistance;
    if (Vector2LengthSqr(offset)<=span*span) return true;
    touching=false;
    return false;
}

inline std::optional<HullContact> contact(const Pose& a,const Pose& b,Vector2 va,Vector2 vb,bool& touching) {
    const auto offset=Vector2Subtract(a.centre,b.centre);
    if (!mayContact(offset,touching,a.radius()+b.radius())) return {};
    const bool hit=overlaps(a,b);
    if (!hit && !touching) return {};
    const float d=Vector2Length(offset);
    const Vector2 normal=d>.001f ? Vector2Scale(offset,1.f/d) : Vector2{1,0};
    const float penetration=reach(a,Vector2Negate(normal))+reach(b,normal)-d;
    if (!hit) {
        if (penetration < -releaseDistance) touching=false;
        return {};
    }
    const bool fresh=!touching;
    touching=true;
    return HullContact{normal,ContactClosingSpeed(va,vb,normal),penetration+.5f,fresh};
}

inline bool intersects(const Pose& ship,Vector2 point,float radius) {
    const auto offset=Vector2Subtract(point,ship.centre);
    const float x=Vector2DotProduct(offset,ship.right);
    const float y=Vector2DotProduct(offset,ship.forward);
    const auto& art=ship.model.sprite;
    if (std::abs(x)>art.width*.5f*std::abs(ship.across)+radius ||
        std::abs(y)>art.height*.5f*ship.along+radius) return false;
    for (int i=0;i<art.count;++i) {
        const auto& b=art.blocks[i];
        const float cx=(b.x+(b.w-art.width)*.5f)*ship.across;
        const float cy=((art.height-b.h)*.5f-b.y)*ship.along;
        const float dx=std::max(0.f,std::abs(x-cx)-b.w*.5f*std::abs(ship.across));
        const float dy=std::max(0.f,std::abs(y-cy)-b.h*.5f*ship.along);
        if (dx*dx+dy*dy<=radius*radius) return true;
    }
    return false;
}

// Keep pickup magnets and upgrades while allowing a visible wing to touch a drop.
inline bool collects(const Pose& ship,Vector2 point,float pickupRadius,float spriteRadius) {
    return Vector2DistanceSqr(ship.centre,point)<=pickupRadius*pickupRadius ||
           intersects(ship,point,spriteRadius);
}

// Sample the covered fraction of the actual sprite only at the edge of a
// blast. Fully inside or outside is the usual case.
inline float coverage(const Pose& ship,Vector2 point,float radius) {
    const float distance=Vector2Distance(ship.centre,point);
    const float outer=1.415f*ship.radius();
    if (distance>radius+outer) return 0;
    if (distance<=radius-outer) return 1;
    const auto& art=ship.model.sprite;
    int total=0, covered=0;
    for (int i=0;i<art.count;++i) {
        const auto& b=art.blocks[i];
        total+=b.w*b.h;
        for (int y=b.y;y<b.y+b.h;++y)
            for (int x=b.x;x<b.x+b.w;++x)
                covered+=Vector2DistanceSqr(ship.world(x+.5f,y+.5f),point)<=radius*radius;
    }
    return float(covered)/total;
}
}
