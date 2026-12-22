#include "fusions/juggernaut.hpp"

namespace riftGear::juggernaut {
bool impact(Owner owner, bool fresh) {
    if (!fresh || !owner.has(Fusion::Juggernaut) || !owner.active(Kind::Shield)) return false;
    auto* blades=owner.part(Kind::Blades);
    if (!blades) return false;
    // Refresh the lifetime without rewinding the orbit or shortening a kill extension.
    const float phase=blades->left>0 ? blades->span-blades->left : 0;
    blades->left=std::max(blades->left,duration(Kind::Blades,blades->rank,owner.gear.mods));
    blades->span=phase+blades->left;
    blades->extension=0;
    return true;
}

float fieldRadius(const flight::hull::Pose& body) {
    const auto& art=body.model.sprite;
    return .5f*body.scale*std::hypot(art.width,art.height)+4.f;
}

float bladeRadius(Owner owner, const flight::hull::Pose& body) {
    return fieldRadius(body)+27.f+owner.gear.mods.orbit;
}

Orbit::Orbit(Owner owner, const flight::hull::Pose& body) {
    if (!owner.active(Kind::Blades)) return;
    radius=bladeRadius(owner,body);
    const auto& mods=owner.gear.mods;
    damage=bladeDamage(owner.rank(Kind::Blades),mods);
    count=std::min(bladeCount(mods)+(owner.has(Fusion::Juggernaut)?2:0),int(cutters.size()));
    const float phase=owner.elapsed(Kind::Blades)*turnsPerSecond*2*PI;
    for (int i=0;i<count;++i) {
        const float a=phase+i*(2*PI/count);
        const Vector2 radial{std::cos(a),std::sin(a)};
        cutters[i]={Vector2Scale(radial,radius),{-radial.y,radial.x},22.f,6.f};
    }
}
} // namespace riftGear::juggernaut
