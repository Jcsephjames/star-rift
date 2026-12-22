#include "riftTraps.hpp"
#include "factionPassives.hpp"
#include "fusions/singularityMine.hpp"
#include "arenaHull.hpp"
#include "audio.hpp"
#include "bombs.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include <cmath>

namespace riftGear {
namespace {
constexpr float armTime = .35f, mineLife = 10.f, triggerRadius = 48.f;
float minePulse(float age) {
    return .5f+.5f*std::sin(age*(age>8 ? 24 : 7));
}
Vector2 wrapped(Vector2 p) {
    return {std::fmod(p.x+gameWidth,float(gameWidth)),std::fmod(p.y+gameHeight,float(gameHeight))};
}
bool inRange(const Enemy& e, Vector2 p, float radius) {
    return e.active && !e.enteringScreen &&
        flight::hull::intersects(e.pose(),arena::nearest(p,e.position,e.wraps()),radius);
}
}

void deployTraps(bool gravity) {
    const auto body = player.pose();
    const auto centre = Vector2Subtract(body.centre,Vector2Scale(body.forward,body.radius()+64.f));
    if (gravity) {
        rack.well = wrapped(centre);
        PlaySfx(SfxId::EMP_PULSE);
    } else {
        const Vector2 side{-body.forward.y,body.forward.x};
        for (int i : {0,-1,1})
            rack.mines.push_back({wrapped(Vector2Add(centre,Vector2Scale(side,i*110.f)))});
        PlaySfx(SfxId::UPGRADE_SELECT);
    }
}

void pullIntoWell(Enemy& e, float dt) {
    if (!e.active || !e.wraps() || !active(Kind::Gravity)) return;
    const auto pull = singularityMine::pull(Owner{rack},ContactOffset(e.position,rack.well),
                                           e.tier >= EnemyTier::WING_LEADER,dt);
    if (pull.x || pull.y) e.position = wrapped(Vector2Add(e.position,pull));
}

void implodeSingularity() {
    const auto impact = singularityMine::implode(Owner{rack},factionPassives::explosiveMultiplier());
    if (!impact) return;
    SpawnBombDetonation(impact->centre,impact->radius,false);
    bomb::BlastKills blast;
    for (auto& e : enemies) {
        if (!inRange(e,impact->centre,impact->radius)) continue;
        DamageEnemyWithEquipment(e,impact->damage,name(Fusion::SingularityMine));
        if (!e.active) blast.record();
    }
}

void updateMines(float dt) {
    if (rack.mines.empty() || dt <= 0) return;
    if (!level(Kind::Mines)) { rack.mines.clear(); return; }
    for (auto& mine : rack.mines) {
        mine.age += dt;
        if (mine.age < armTime || mine.age >= mineLife) continue;
        if (!std::any_of(std::begin(enemies),std::end(enemies),[&](const Enemy& e) {
            return inRange(e,mine.position,triggerRadius);
        })) continue;
        mine.age = mineLife;
        SpawnBombDetonation(mine.position,mineBlast(),false);
        bomb::BlastKills blast;
        for (auto& e : enemies) {
            if (!inRange(e,mine.position,mineBlast())) continue;
            DamageEnemyWithEquipment(e,mineDamage(level(Kind::Mines)) * factionPassives::explosiveMultiplier(),
                                     name(Kind::Mines));
            if (!e.active) blast.record();
        }
    }
    rack.mines.erase(std::remove_if(rack.mines.begin(),rack.mines.end(),
        [](const Mine& m){ return m.age >= mineLife; }),rack.mines.end());
}

void drawTraps(flight::View view) {
    auto copies = [&](Vector2 centre, float radius, auto draw) {
        for (int y=-1; y<=1; ++y) for (int x=-1; x<=1; ++x) {
            Vector2 p{centre.x+x*gameWidth,centre.y+y*gameHeight};
            if (view.visible(p,radius)) draw(p);
        }
    };
    if (active(Kind::Gravity)) {
        const float radius = gravityRange(), t = elapsed(Kind::Gravity);
        constexpr Color violet{165,103,255,255};
        copies(rack.well,radius,[&](Vector2 p) {
            DrawRing(p,radius-1.5f,radius,0,360,80,Fade(violet,.3f));
            singularityMine::drawField(Owner{rack},p);
            // Three curved streams converge on the emitter. Stagger the sparks
            // so the outer edge of the field never flashes all at once.
            for (int i=0; i<48; ++i) {
                const float f = std::fmod(t*.65f+(i/3+i%3*.33f)/16.f,1.f);
                const float angle = i%3*(2*PI/3) + t*.7f + f*f*3.8f;
                const float r = 20+(radius-20)*(1-f);
                const Vector2 head{p.x+r*std::cos(angle),p.y+r*std::sin(angle)};
                const float back = std::max(0.f,f-.035f);
                const float a = angle-3.8f*(f*f-back*back);
                const float d = 20+(radius-20)*(1-back);
                const Vector2 tail{p.x+d*std::cos(a),p.y+d*std::sin(a)};
                DrawLineEx(tail,head,1.5f+f,Fade(violet,.18f+.62f*f));
                DrawCircleV(head,1+f,Fade({220,200,255,255},.35f+.65f*f));
            }
        });
    }
    for (const auto& mine : rack.mines) copies(mine.position,triggerRadius,[&](Vector2 p) {
        const bool armed = mine.age >= armTime;
        const float pulse = minePulse(mine.age);
        if (armed) for (int i=0; i<4; ++i) {
            const float angle=90*i+18.f;
            DrawRing(p,triggerRadius-2,triggerRadius,angle,angle+54,12,Fade(ORANGE,.28f+.38f*pulse));
        }
    });
    if (active(Kind::Gravity)) copies(rack.well,40,[&](Vector2 p) {
        if (fused(Fusion::SingularityMine)) drawMineBody(p,48,minePulse(elapsed(Kind::Gravity)*3));
        else drawProjector(p,72,elapsed(Kind::Gravity));
    });
    for (const auto& mine : rack.mines) copies(mine.position,20,[&](Vector2 p) {
        drawMineBody(p,38,mine.age >= armTime ? .35f+.65f*minePulse(mine.age) : 0.f);
    });
}
}
