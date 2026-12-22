#include "equipment.hpp"
#include "shipCollision.hpp"
#include <cassert>
#include <cmath>

using namespace campaign;
using namespace flight::hull;
namespace art=flight::art;

namespace {
constexpr Vector2 north{0,-1}, east{1,0};

void mounts() {
    flight::Roll inverted, edge;
    inverted.remaining=flight::Roll::duration*.5f;
    edge.remaining=flight::Roll::duration*.75f;
    const Vector2 centre{100,200};
    // In save-slot order. A missing layout would otherwise silently use the Kestrel.
    const art::Hull* sprites[]{&art::kestrel,&art::quickDraft,&art::boilerLance,
        &art::blackDraft,&art::sootMoth,&art::cinderHauler,
        &art::magpie,&art::shrike,&art::jackdaw,&art::rook};
    constexpr int power[]{5,4,6,6,4,6,5,4,4,6};
    std::size_t index=0;
    for (const auto& fleet : rosters) for (const auto* craft : fleet.craft) {
        if (!craft) continue;
        assert(index<std::size(sprites) && &layout(craft->id).sprite==sprites[index]);
        assert(craft->baseReactor()==power[index]);
        for (auto m:shopItems)
            assert(validateFit(*craft,{},{},m)==FitResult::Ok);
        ++index;
        {
            const Pose level(craft->id,centre,north);
            const Pose banked(craft->id,centre,north,inverted);
            const Pose narrow(craft->id,centre,north,edge);
            const Pose turned(craft->id,centre,{.6f,-.8f});
            assert(level.guns()==(craft->id==blackDraft.id ? 3 : 2));
            assert(level.radius() <= fighterSize*.5f+.001f);
            for (int gun=0; gun<level.guns(); ++gun) {
                for (const auto* ship : {&level,&banked,&narrow,&turned})
                    assert(intersects(*ship,ship->muzzle(gun),0));
                const auto p=level.muzzle(gun);
                const auto q=banked.muzzle(gun);
                assert(std::abs(p.x+q.x-2*centre.x)<.001f && p.y==q.y);
                assert(std::abs(std::abs(narrow.muzzle(gun).x-centre.x)-.12f*std::abs(p.x-centre.x))<.001f);
            }
        }
    }
    assert(index==std::size(sprites));
    // Independent positions for the Kestrel's port barrel and the Draft's nose gun.
    const Pose up(kestrel.id,centre,north), right(kestrel.id,centre,east);
    assert(Vector2Distance(up.muzzle(0),{89.6875f,189.6875f})<.001f);
    assert(Vector2Distance(right.muzzle(0),{110.3125f,189.6875f})<.001f);
    assert(Vector2Distance(Pose(blackDraft.id,centre,east).muzzle(2),{126.6667f,200})<.001f);
    // An asymmetric pixel on the left wing changes sides halfway through a roll.
    const Pose flipped(kestrel.id,centre,north,inverted);
    assert(intersects(up,{72.8125f,204.6875f},0) && !intersects(flipped,{72.8125f,204.6875f},0));
    assert(!intersects(up,{127.1875f,204.6875f},0) && intersects(flipped,{127.1875f,204.6875f},0));
    assert(!intersects(Pose(kestrel.id,centre,north,edge),up.muzzle(0),0));
}

void fleetMounts() {
    // Arcade registry order, including the Sickle's reflection point and both stations.
    constexpr int guns[]{2,2,2,2,1,2,3,1,1,2,2,2,2,2,3,2};
    static_assert(std::size(guns)==std::size(art::variants));
    const Vector2 centre{123,456}, forward{.6f,-.8f}, right{.8f,.6f};
    for (int id=0; id<int(std::size(guns)); ++id) for (bool exposed : {false,true}) {
        if (exposed && id!=art::furnaceId) continue;
        const bool station=id==art::furnaceId || id==art::lastLightId;
        for (ShipStyle style : {ShipStyle::Modern,ShipStyle::Steampunk,ShipStyle::Retro,ShipStyle::Classic}) {
            const auto& sprite=art::hull(id,style,exposed);
            const auto& model=layout(id,style,exposed);
            assert(&model.sprite==&sprite && model.guns()==guns[id]);
            for (float phase : {0.f,.25f,.5f,1.f}) {
                flight::Roll roll{};
                roll.remaining=phase*flight::Roll::duration;
                if (phase==1) {
                    roll.kind=flight::Roll::Kind::Reverse;
                    roll.remaining-=flight::Roll::apex;
                }
                const Pose ship=station ? Pose(model,COMBAT_SIZE_SCALE,centre,forward,roll,false)
                                        : Pose(id,centre,forward,roll,style);
                assert(&ship.model==&model);
                if (!station && phase == 0) {
                    const bool foundry = id == sootMoth.id || id == cinderHauler.id || id == blackDraft.id || id == 7;
                    if (foundry) {
                        assert(2.f * ship.radius() <= fighterSize + .001f);
                        assert(solidPixels(sprite)*ship.scale*ship.scale <= foundryAreaLimit + .001f);
                    } else {
                        const float size = id == 8 ? caravanSize : fighterSize;
                        assert(std::abs(2.f * ship.radius() - size) < .001f);
                    }
                }
                assert(intersects(ship,laserMuzzle(ship),0));
                // Undo the renderer's scale and reflection to recover each source pixel.
                Rectangle src{0,0,float(sprite.width),float(sprite.height)};
                Rectangle dest{0,0,src.width*ship.scale,src.height*ship.along};
                if (roll.reversing()) {
                    assert(std::abs(ship.along/ship.scale-.18f)<.001f && ship.across==ship.scale);
                    assert(std::abs(bounds(ship).halfLength-dest.height*.5f)<.001f);
                }
                const float bank = roll.widthFactor();
                dest.width *= std::abs(bank);
                if (bank<0) src.width = -src.width;
                for (int i=0; i<guns[id]; ++i) {
                    const auto muzzle=ship.muzzle(i);
                    assert(intersects(ship,muzzle,0));
                    const auto delta=Vector2Subtract(muzzle,centre);
                    const Vector2 pixel{sprite.width*.5f+Vector2DotProduct(delta,right)*src.width/dest.width,
                                        sprite.height*.5f-Vector2DotProduct(delta,forward)*src.height/dest.height};
                    assert(Vector2Distance(pixel,model.mounts[i])<.001f);
                    if (station || guns[id]==1) assert(Vector2Distance(ship.shot(i,forward),forward)<.001f);
                }
            }
        }
    }
}

void lasers() {
    const Pose ship(kestrel.id,{},north);
    const auto at = [&](Vector2 pixel) { return ship.world(pixel.x, pixel.y); };
    // A bolt can clip the nose or outer wing while its centre is well off the body.
    assert(strike(ship,{at({16,3}),north,3,1},{}));
    assert(!strike(ship,{at({16,3}),east,3,1},{}));
    assert(strike(ship,{at({-.25f,22.5f}),east,2,1},{}));
    assert(!strike(ship,{at({-.25f,9.5f}),east,2,1},{}));
    // Only one of these two diagonal tips reaches the narrow nose.
    assert(strike(ship,{at({14.75f,2.67f}),{.6f,.8f},4,.4f},{}));
    assert(!strike(ship,{at({14.75f,2.67f}),{-.6f,.8f},4,.4f},{}));

    // A Magpie's two arms leave a long open channel. Sweep a bolt from
    // outside the sprite through the gap and out beyond its stern in one tick.
    for (Vector2 forward : {north,east,Vector2{.6f,-.8f}}) {
        const Pose tug(magpie.id,{},forward);
        const Box bolt{Vector2Scale(forward,40),Vector2Negate(forward),3,.8f};
        assert(!strike(tug,bolt,Vector2Scale(forward,-25)));
        const auto hit=strike(tug,bolt,Vector2Scale(forward,-80));
        // The first solid row on the centreline is 8 pixels ahead of centre.
        assert(hit && std::abs(*hit-(40-3-8*tug.scale)/80)<.0001f);
    }
}

void contacts() {
    Pose a(quickDraft.id,{},north), b(quickDraft.id,{30,0},north);
    assert(entry(bounds(a),bounds(b)) && !overlaps(a,b));
    b.centre.x=25;
    bool touching=false;
    const auto hit=contact(a,b,{120,0},{-120,0},touching);
    assert(hit && hit->fresh && touching && hit->closing==240);
    const auto sustained=contact(a,b,{120,0},{-120,0},touching);
    assert(sustained && !sustained->fresh);
    Vector2 va{}, vb{};
    hit->separate(a.centre,b.centre,va,vb);
    assert(!overlaps(a,b) && va.x<0 && vb.x>0);
    b.centre.x=120;
    assert(!contact(a,b,va,vb,touching) && !touching);

    const Pose ship(kestrel.id,{},north);
    const auto justPastNose = ship.world(16, 2.8f);
    assert(!intersects(ship,justPastNose,2) && intersects(ship,justPastNose,3));
    assert(coverage(ship,{},100)==1 && coverage(ship,{150,0},50)==0);
    const float partial=coverage(ship,{50,0},50);
    assert(partial>0 && partial<1);
}
}

int main() {
    mounts();
    fleetMounts();
    lasers();
    contacts();
}
