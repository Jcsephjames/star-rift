#include "engineExhaust.hpp"
#include "arenaHull.hpp"
#include "enemies.hpp"
#include "effects.hpp"
#include "playtestLog.hpp"
#include "fusions/solarEngine.hpp"
#include "runModifiers.hpp"
#include <cmath>

namespace {
riftGear::solarEngine::Wake wake;
}

void ResetFlameTrail() {
    wake.clear();
}

void UpdateFlameTrail(float dt) {
    using namespace riftGear;
    if (dt <= 0 || player.life <= 0 || game.gameOver) return;
    const Vector2 world{gameWidth,yWrapping ? gameHeight : 0.f};
    if (wake.update({rack},player.pose(),player.isBoosting,dt,world)) {
        const float raw = wake.damage;
        const float damage = GetEffectiveAllDamageTaken(raw);
        ApplyLoggedDamage("own_exhaust","Your own flamethrower exhaust",raw,damage);
        TriggerPlayerHitShake(damage);
        if (player.life <= 0) return;
    }
    if (!wake.lifetime) return;
    const char* source = wake.solar ? name(Fusion::SolarEngine) : name(Kind::Flame);
    const auto& trail = wake.patches;
    if (asteroidsOn) {
        for (int i=0; i<MAX_ASTEROIDS; ++i) {
            auto& rock = asteroids[i];
            if (!rock.inPlay()) continue;
            const bool contact = std::any_of(trail.begin(),trail.end(),[&](const auto& flame) {
                return AsteroidOverlapsCircle(rock,arena::nearest(flame.position,rock.position,rock.wraps()),flame.radius);
            });
            if (wake.burnTick(dt,contact,rock.flameCooldown,rock.stickyBurn))
                DamageAsteroidFromShip(i,GetEffectiveEquipmentDamage(wake.damage),source);
        }
    }
    for (auto& enemy : enemies) {
        if (!enemy.active) continue;
        bool contact = false;
        if (!trail.empty() && (wake.sticky || enemy.flameCooldown <= dt+.00001f)) {
            const auto hull = enemy.pose();
            for (const auto& flame : trail) {
                const auto point = arena::nearest(flame.position,enemy.position,enemy.wraps());
                if (flight::hull::intersects(hull,point,flame.radius)) {
                    contact = true;
                    break;
                }
            }
        }
        if (wake.burnTick(dt,contact,enemy.flameCooldown,enemy.stickyBurn))
            DamageEnemyWithEquipment(enemy,wake.damage,source);
    }
}

void DrawFlameTrail(flight::View view) {
    using namespace riftGear;
    if (!level(Kind::Flame)) return;
    for (const auto& flame : wake.patches) {
        const float heat = 1.f - flame.age/wake.lifetime;
        const float phase = flame.position.x*.31f + flame.position.y*.73f + flame.age*13.f;
        const float radius = flame.radius * (.83f + .14f*std::sin(phase));
        const float margin = std::max(40.f,1.25f*radius);
        const auto draw = [&](Vector2 p) {
            if (!view.visible(p,margin)) return;
            DrawCircleV(p,radius*1.25f,Fade({255,57,12,255},.21f*heat));
            DrawPoly(p,7,radius,phase*14,Fade({240,53,12,255},.85f*heat));
            if (wake.solar && flame.crest) {
                // Show the advancing damage front, including as the wake cools.
                const float r=flame.radius;
                const float spin=flame.age*125;
                for (int i=0; i<3; ++i) {
                    const float a=spin+120*i;
                    DrawRing(p,r-3,r,a,a+95,10,Fade(GOLD,heat));
                    DrawRing(p,r-1,r+1,a,a+54,6,Fade(WHITE,heat));
                }
            }
            p.x += 4*std::sin(phase);
            p.y += 4*std::cos(phase);
            DrawPoly(p,6,radius*.75f,phase*30,Fade({255,146,19,255},heat));
            DrawPoly(p,5,radius*.52f*heat,phase*40,Fade(wake.solar ? WHITE : Color{255,243,133,255},heat));
            DrawCircleV({p.x+radius*std::cos(phase),p.y+radius*std::sin(phase)},2,Fade(GOLD,heat));
        };
        const auto p = flame.position;
        draw(p);
        const float dx = p.x<margin ? gameWidth : p.x>gameWidth-margin ? -gameWidth : 0;
        const float dy = p.y<margin ? gameHeight : p.y>gameHeight-margin ? -gameHeight : 0;
        if (dx) draw({p.x+dx,p.y});
        if (dy) draw({p.x,p.y+dy});
        if (dx && dy) draw({p.x+dx,p.y+dy});
    }
}

void DrawBurningHulls(flight::View view) {
    using namespace riftGear;
    const auto drawBurn = [&](Vector2 centre, float radius, float remaining) {
        if (remaining <= 0 || !view.visible(centre,radius+12)) return;
        const float heat = std::min(1.f,remaining*4);
        for (int i=0; i<5; ++i) {
            const float angle = i*2*PI/5;
            const float flicker = std::sin(float(GetTime())*19+i*3.f);
            const auto p = Vector2Add(centre,Vector2Scale({std::cos(angle),std::sin(angle)},radius*.65f));
            DrawCircleV(p,7+2*flicker,Fade(ORANGE,.8f*heat));
            DrawCircleV(p,4+flicker,Fade(YELLOW,heat));
        }
    };
    if (wake.sticky && wake.selfBurn > 0 && !active(Kind::Phase) && !fused(Fusion::SolarEngine))
        drawBurn(player.position,player.pose().radius(),wake.selfBurn);
    if (wake.sticky && asteroidsOn) for (const auto& rock : asteroids)
        if (rock.active && rock.stickyBurn > 0) drawBurn(rock.position,rock.radius,rock.stickyBurn);
    // Both effects deal damage independently, but need only one set of flames.
    if (enemiesOn) for (const auto& enemy : enemies) {
        if (!enemy.active) continue;
        const float remaining = std::max(float(enemy.flashpoint.remaining),wake.sticky ? enemy.stickyBurn : 0.f);
        if (remaining > 0) drawBurn(enemy.position,enemy.pose().radius(),remaining);
    }
}
