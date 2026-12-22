#include "playtestLog.hpp"
#include "asteroids.hpp"
#include "asteroidSurface.hpp"
#include "contact.hpp"
#include "arenaHull.hpp"
#include "riftMelee.hpp"
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <iterator>
#include <vector>
#include "globals.hpp"
#include "bombs.hpp"
#include "ship.hpp"
#include "laser.hpp"
#include "effects.hpp"
#include "enemies.hpp"
#include "raiderHunt.hpp"
#include "raiderWings.hpp"
#include "scrap.hpp"
#include "runModifiers.hpp"
#include "runHistory.hpp"
#include "saveData.hpp"
#include "difficulty.hpp"
#include "game.hpp"
#include "textures.hpp"
#include "carrierWreck.hpp"
#include "waveBackground.hpp"

Asteroid asteroids[MAX_ASTEROIDS] = { 0 };
static int asteroidsCleared = 0;
static int asteroids100TimeMs = 0;

namespace {
constexpr float huntRockGrace = 10.f;
constexpr float huntRockInterval = 22.f;
constexpr float huntRockLifetime = 18.f;
constexpr float coreRadius = 14.f, coreBlastRadius = 96.f;
float nextCore = 0;
Vector2 fieldDirection{};

bool DirectionalField() { return fieldDirection.x!=0 || fieldDirection.y!=0; }
bool HorizontalField() { return std::abs(fieldDirection.x)>std::abs(fieldDirection.y); }

using rockSurface::smallOutline;
using rockSurface::mediumOutline;
using rockSurface::largeOutline;

struct AsteroidArt {
    AsteroidSize size;
    const char* path;
    const Vector2* outline;
    int pointCount;
    float spriteRadius;
    Texture2D texture{};
    Rectangle crop{};
};

AsteroidArt fracturedArt[] = {
    {SMALL, "texture/steampunk/asteroid-small.png", smallOutline, std::size(smallOutline), 19.25f},
    {MEDIUM, "texture/steampunk/asteroid-medium.png", mediumOutline, std::size(mediumOutline), 36.1f},
    {LARGE, "texture/steampunk/asteroid-large.png", largeOutline, std::size(largeOutline), 75.3f}
};

// Borrow the same fractured plates used when a distant carrier breaks up.
// Wrecks in the flight layer are drawn at full brightness and take hits.
std::array<AsteroidArt,3*carrierWreck::count> wreckArt{};
void PrepareWreckArt() {
    int i=0;
    for (auto side:{ShipAllegiance::REBELLION,ShipAllegiance::EMPIRE,ShipAllegiance::OUTCASTS}) {
        const auto& atlas=waveSky::wreckAtlas(side);
        for (const auto& part:atlas.pieces)
            wreckArt[i++]={MEDIUM,nullptr,part.outline.data(),part.vertices,part.radius,atlas.texture,part.source};
    }
}

using WorldOutline = std::array<Vector2, std::max({
    std::size(smallOutline), std::size(mediumOutline), std::size(largeOutline)
})>;

const AsteroidArt* GetAsteroidArt(const Asteroid& rock) {
    if (rock.kind==AsteroidKind::Core) return nullptr;
    if (rock.kind==AsteroidKind::Wreck) {
        const auto& art=wreckArt[rock.wreckPiece];
        return art.texture.id && art.pointCount>=3 ? &art : nullptr;
    }
    if (!UsesFleetEffects()) return nullptr;
    for (const AsteroidArt& art : fracturedArt) {
        if (art.size == rock.size && art.texture.id) return &art;
    }
    return nullptr;
}

float ArtScale(const Asteroid& asteroid, const AsteroidArt& art) {
    return asteroid.radius / art.spriteRadius;
}

WorldOutline GetWorldOutline(const Asteroid& asteroid, const AsteroidArt& art) {
    WorldOutline points{};
    const float rotation = asteroid.rotation * DEG2RAD;
    const float scale = ArtScale(asteroid, art);
    const float sine = std::sin(rotation), cosine = std::cos(rotation);
    for (int i = 0; i < art.pointCount; ++i) {
        const Vector2 p = art.outline[i];
        const Vector2 offset{p.x*cosine-p.y*sine,p.x*sine+p.y*cosine};
        points[i] = Vector2Add(asteroid.position, Vector2Scale(offset, scale));
    }
    return points;
}

int RimLayers(const Asteroid& rock) {
    const bool slow = Vector2LengthSqr(rock.velocity) < 120.f * 120.f;
    return int(std::ceil(1.f + (rock.size + 1) * 1.5f * (slow ? 1.5f : 1.f)));
}

float RockExtent(const Asteroid& rock) {
    return rock.kind==AsteroidKind::Core || GetAsteroidArt(rock) ? rock.radius : rock.radius + RimLayers(rock) - 1;
}

// A concave rock cannot be treated as a single convex hitbox. Test its edges
// as zero-width boxes, plus containment for a shot or hull entirely inside.
struct RockShape {
    WorldOutline points;
    std::array<flight::hull::Box, std::tuple_size_v<WorldOutline>> edges;
    int count;

    explicit RockShape(const Asteroid& rock) {
        if (const auto* art = GetAsteroidArt(rock)) {
            points = GetWorldOutline(rock, *art);
            count = art->pointCount;
        } else {
            count = 6;
            const float radius = RockExtent(rock);
            for (int i = 0; i < count; ++i) {
                const float angle = (rock.rotation + i * 60.f) * DEG2RAD;
                points[i] = Vector2Add(rock.position, {radius * std::cos(angle), radius * std::sin(angle)});
            }
        }
        for (int i = 0; i < count; ++i) {
            const Vector2 a = points[i], b = points[(i + 1) % count];
            const Vector2 side = Vector2Subtract(b, a);
            const float length = Vector2Length(side);
            edges[i] = {Vector2Scale(Vector2Add(a, b), .5f), Vector2Scale(side, 1.f / length), .5f * length, 0};
        }
    }

    std::optional<float> strike(const flight::hull::Box& box, Vector2 travel = {}) const {
        if (CheckCollisionPointPoly(box.centre, points.data(), count)) return 0.f;
        std::optional<float> first;
        for (int i = 0; i < count; ++i) {
            const auto t = flight::hull::entry(box, edges[i], travel);
            if (t && *t == 0) return t;
            if (t && (!first || *t < *first)) first = t;
        }
        return first;
    }

    bool overlaps(const flight::hull::Pose& hull, float margin = 0) const {
        const auto test = [&](flight::hull::Box box) {
            box.halfLength += margin;
            box.halfWidth += margin;
            return strike(box).has_value();
        };
        if (!test(bounds(hull))) return false;
        const auto& sprite = hull.model.sprite;
        for (int i = 0; i < sprite.count; ++i)
            if (test(patch(hull, sprite.blocks[i]))) return true;
        return false;
    }
};

bool AsteroidsOverlap(const Asteroid& first, const Asteroid& second) {
    if (!CheckCollisionCircles(first.position, first.radius, second.position, second.radius)) return false;
    const AsteroidArt* firstArt = GetAsteroidArt(first);
    const AsteroidArt* secondArt = GetAsteroidArt(second);
    if (!firstArt) return AsteroidOverlapsCircle(second, first.position, first.radius);
    if (!secondArt) return AsteroidOverlapsCircle(first, second.position, second.radius);

    const WorldOutline a = GetWorldOutline(first, *firstArt);
    const WorldOutline b = GetWorldOutline(second, *secondArt);
    if (CheckCollisionPointPoly(a[0], b.data(), secondArt->pointCount) ||
        CheckCollisionPointPoly(b[0], a.data(), firstArt->pointCount)) return true;

    Vector2 intersection;
    for (int i = 0; i < firstArt->pointCount; ++i) {
        const Vector2 nextA = a[(i + 1) % firstArt->pointCount];
        for (int j = 0; j < secondArt->pointCount; ++j) {
            const Vector2 nextB = b[(j + 1) % secondArt->pointCount];
            if (CheckCollisionLines(a[i], nextA, b[j], nextB, &intersection)) return true;
        }
    }
    return false;
}
} // namespace

void LoadAsteroidTextures() {
    for (AsteroidArt& art : fracturedArt) {
        art.texture = LoadTexture(art.path);
        if (art.texture.id) SetTextureFilter(art.texture, TEXTURE_FILTER_POINT);
    }
}

void UnloadAsteroidTextures() {
    for (AsteroidArt& art : fracturedArt) {
        if (art.texture.id) UnloadTexture(art.texture);
        art.texture = {};
    }
}

bool AsteroidOverlapsCircle(const Asteroid& asteroid, Vector2 center, float radius) {
    if (!asteroid.wraps() && !asteroid.inPlay()) return false;
    if (campaign::raiderHuntActive())
        center = arena::nearest(center, asteroid.position);
    if (!CheckCollisionCircles(asteroid.position, asteroid.radius, center, radius)) return false;
    const AsteroidArt* art = GetAsteroidArt(asteroid);
    if (!art) return true;

    const float scale = ArtScale(asteroid, *art);
    const Vector2 offset = Vector2Rotate(Vector2Subtract(center, asteroid.position), -asteroid.rotation * DEG2RAD);
    const Vector2 local = Vector2Scale(offset, 1.0f / scale);
    if (CheckCollisionPointPoly(local, art->outline, art->pointCount)) return true;

    const float localRadiusSquared = (radius * radius) / (scale * scale);
    for (int i = 0; i < art->pointCount; ++i) {
        const Vector2 start = art->outline[i];
        const Vector2 edge = Vector2Subtract(art->outline[(i + 1) % art->pointCount], start);
        const float t = std::clamp(Vector2DotProduct(Vector2Subtract(local, start), edge) /
            Vector2LengthSqr(edge), 0.0f, 1.0f);
        const Vector2 nearest = Vector2Add(start, Vector2Scale(edge, t));
        if (Vector2DistanceSqr(local, nearest) <= localRadiusSquared) return true;
    }
    return false;
}

extern Player player;

void AddAsteroid(Vector2 position, Vector2 velocity, AsteroidSize size);

int CountActiveAsteroids() {
    int count = 0;
    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        if (asteroids[i].active) count++;
    }
    return count;
}

int GetAsteroidsCleared() {
    return asteroidsCleared;
}

int GetAsteroids100TimeMs() {
    return asteroids100TimeMs;
}

int GetAsteroidPressureTier() {
    return 1 + int(currentRun.time / 25.f);
}

static void RecordAsteroidsSprint() {
    asteroids100TimeMs = std::max(1, int(std::lround(currentRun.time * 1000.f)));
    const bool record = RecordAsteroids100Best(runDifficulty, asteroids100TimeMs);
    if (record) SaveGameData();
    SpawnFloatingText({gameWidth / 2.f, gameHeight * 0.32f},
                      record ? "100 CLEARS · NEW BEST!" : "100 CLEARS!",
                      {120, 255, 160, 255});
    LogPlaytestEvent("milestone", "asteroids_100", "", asteroids100TimeMs);
}

static int GetRiftAsteroidLoad() {
    int load = 0;
    for (const auto& rock:asteroids)
        if (rock.active && !rock.leaving) load += static_cast<int>(rock.size);
    return load;
}

static int GetRiftAsteroidCap() {
    if (DirectionalField()) return GetWaveEvent()==WaveEvent::Graveyard ? 48 : 32;
    if (IsAsteroidFieldWave()) return RIFT_ASTEROID_FIELD_MAX;
    return RIFT_ASTEROID_MAX;
}

static bool CanSpawnRiftAsteroid(AsteroidSize size) {
    if (asteroidsMode || !asteroidsOn) return true;
    if (GetRiftAsteroidLoad()+size > GetRiftAsteroidCap()) return false;
    // Departing bodies don't consume the new wave's allowance, but still
    // need slots for their fragments. Keep one spare while a parent splits.
    int slots=size;
    for (const auto& rock:asteroids)
        if (rock.active) slots += rock.kind==AsteroidKind::Wreck ? 1 : int(rock.size);
    return slots < MAX_ASTEROIDS;
}

void InitAsteroids() {
    // On restart the previous wave may still be selected until InitEnemies.
    fieldDirection={};
    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        asteroids[i] = { 0 };
    }
    asteroidSpawnTimer = 0.0f;
    asteroidsCleared = 0;
    asteroids100TimeMs = 0;

    if (campaign::raiderHuntActive()) asteroidSpawnInterval = huntRockGrace;
    else SpawnAsteroidFromEdge();
}

static bool HuntEdgeClear(Vector2 position) {
    const auto close = [position](Vector2 p) {
        return Vector2LengthSqr(ContactOffset(position, p)) < 270.f * 270.f;
    };
    if (close(player.position)) return false;
    for (const auto& wing : campaign::raiderFlight().wings)
        if (wing.ship.hp > 0 && close(wing.ship.pos)) return false;
    for (const auto& enemy : enemies)
        if (enemy.active && close(enemy.position)) return false;
    return true;
}

static int PlaceRock(Vector2 position, Vector2 velocity, AsteroidSize size, float spin,
                     AsteroidKind kind, const Asteroid* parent=nullptr);

// All arrivals in a wave use the same upstream edge. Leave enough room
// for the entire sprite (including the glow of a moving charge) offscreen.
static int SpawnFieldBody(AsteroidKind kind, AsteroidSize size) {
    if (!CanSpawnRiftAsteroid(size)) return -1;
    const bool meteor=kind==AsteroidKind::Meteor, core=kind==AsteroidKind::Core;
    const bool horizontal=HorizontalField();
    const float along=horizontal ? gameWidth : gameHeight;
    const int across=horizontal ? gameHeight : gameWidth;
    const float side=horizontal ? fieldDirection.x : fieldDirection.y;
    const float radius=core ? coreRadius : size==LARGE ? 100.f : size==MEDIUM ? 60.f : 27.f;
    const float outside=(core ? 34.f : radius)+flight::maxHitShake+1.f;
    const float start=side>0 ? -outside : along+outside;
    const float speed=meteor ? GetRandomValue(290,405) :
                      core ? GetRandomValue(275,345) : GetRandomValue(44,65);
    for (int attempt=0;attempt<32;++attempt) {
        const float lane=GetRandomValue(110,across-110);
        const Vector2 p=horizontal ? Vector2{start,lane} : Vector2{lane,start};
        const Vector2 v=Vector2Scale(Vector2Rotate(fieldDirection,DEG2RAD*GetRandomValue(-7,7)),speed);
        // Avoid a glancing pass through a corner and give the player time to react.
        const float crossing=along/std::abs(horizontal ? v.x : v.y);
        const float end=lane+(horizontal ? v.y : v.x)*crossing*(core ? 1.f : .7f);
        if (end<radius || end>across-radius) continue;
        const float safe=radius+(meteor || core ? 370.f : 210.f);
        if (Vector2DistanceSqr(p,player.position)<safe*safe) continue;
        bool crowded=false;
        for (const auto& ship:enemies)
            if (ship.active && Vector2Distance(p,ship.position)<radius+80) { crowded=true; break; }
        if (crowded) continue;
        for (const auto& other:asteroids) {
            if (!other.active) continue;
            // Do not launch a fast bomb straight into the back of an entering wreck.
            const Vector2 gap=Vector2Subtract(other.position,p);
            const Vector2 relative=Vector2Subtract(v,other.velocity);
            const float look=core ? std::clamp(Vector2DotProduct(gap,relative)/
                std::max(1.f,Vector2LengthSqr(relative)),0.f,1.7f) : 0.f;
            if (Vector2Distance(gap,Vector2Scale(relative,look))<radius+other.radius+24.f) {
                crowded=true;
                break;
            }
        }
        if (crowded) continue;
        const float spin=meteor ? GetRandomValue(-90,90) : core ? 135 : GetRandomValue(-9,9);
        const int slot=PlaceRock(p,v,size,spin,kind);
        if (slot<0) return -1;
        auto& rock=asteroids[slot];
        if (core) {
            rock.radius=coreRadius;
            rock.health=1;
        } else if (!meteor) {
            rock.radius=radius*GetRandomValue(78,100)*.01f;
            rock.wreckPiece=GetRandomValue(0,int(wreckArt.size())-1);
        }
        return slot;
    }
    return -1;
}

void BeginAsteroidEvent(WaveEvent event, WaveEvent previous) {
    const bool storm=event==WaveEvent::MeteorStorm;
    const bool field=(storm || event==WaveEvent::Graveyard) && asteroidsOn && !asteroidsMode &&
                     enemiesOn && !wingLeaderChallenge && !campaign::raiderHuntActive();
    // Stop the previous stream without removing anything in flight. Ordinary
    // rocks caught in a field also get a final pass instead of wrapping back.
    if (field || waveEvents::hazardousField(previous))
        for (auto& rock:asteroids) if (rock.active) rock.leaving=true;
    fieldDirection={};
    if (!field) return;
    asteroidSpawnTimer=0;
    nextCore=1.f;
    const int heading=90*GetRandomValue(0,3)+GetRandomValue(-14,14);
    fieldDirection=Vector2Rotate({1,0},heading*DEG2RAD);
    if (!storm) PrepareWreckArt();
    // A small first group coasts in from beyond the edge. The rest follow
    // on the wave clock, with independent gaps for wrecks and impact bombs.
    const auto kind=storm ? AsteroidKind::Meteor : AsteroidKind::Wreck;
    SpawnFieldBody(kind,LARGE);
    SpawnFieldBody(kind,MEDIUM);
    SpawnFieldBody(kind,storm ? SMALL : MEDIUM);
}

void SpawnAsteroidFromEdge() {
    if (DirectionalField()) {
        if (GetWaveEvent()==WaveEvent::MeteorStorm) {
            const int roll=GetRandomValue(0,9);
            SpawnFieldBody(AsteroidKind::Meteor,roll<2 ? LARGE : roll<6 ? MEDIUM : SMALL);
        } else {
            SpawnFieldBody(AsteroidKind::Wreck,GetRandomValue(0,3)==0 ? LARGE : MEDIUM);
        }
        return;
    }
    const bool spawnLeft = player.position.x >= gameWidth * 0.5f;
    float spawnY = float(GetRandomValue(0, gameHeight));
    // The horizontal edges are adjacent across the wrap seam. Near that seam,
    // keep the new rock well away vertically too, even if the player wraps.
    constexpr float seamSafetyDistance = 220.0f * COMBAT_SIZE_SCALE;
    if (player.position.x < seamSafetyDistance || player.position.x > gameWidth - seamSafetyDistance) {
        if (yWrapping) {
            spawnY = fmodf(player.position.y + gameHeight + GetRandomValue(gameHeight / 4, 3 * gameHeight / 4), gameHeight);
        } else {
            spawnY = player.position.y < gameHeight * 0.5f
                ? float(GetRandomValue(3 * gameHeight / 4, gameHeight))
                : float(GetRandomValue(0, gameHeight / 4));
        }
    }
    Vector2 position = {spawnLeft ? 0.0f : float(gameWidth), spawnY};
    const bool hunt = campaign::raiderHuntActive();
    if (hunt && !HuntEdgeClear(position)) return;

    const int pressureSteps = asteroidsMode ? GetAsteroidPressureTier() - 1 : 0;
    const int entrySpread = std::min(65, 30 + 5 * pressureSteps);
    float angleBase = spawnLeft ? 0.0f : 180.0f;
    float angleOffset = (float)GetRandomValue(-entrySpread, entrySpread);
    float angle = angleBase + angleOffset;

    Vector2 velocity = Vector2Rotate({ (float)GetRandomValue(100, 150), 0.0f }, DEG2RAD * angle);
    // Unless deflected, a Hunt rock finishes its pass at the opposite edge.
    if (hunt) velocity.x = (spawnLeft ? gameWidth : -gameWidth) / (huntRockLifetime * WORLD_TRAVEL_SPEED_SCALE);

    AsteroidSize validSizes[] = { SMALL, MEDIUM, LARGE };
    AsteroidSize randomSize;
    if (asteroidsMode) {
        velocity = Vector2Scale(velocity, std::min(3.f, 1.f + 0.20f * pressureSteps));
        const int largeChance = std::min(78, 33 + 5 * pressureSteps);
        const int sizeRoll = GetRandomValue(1, 100);
        randomSize = sizeRoll <= largeChance ? LARGE : sizeRoll <= (100 + largeChance) / 2 ? MEDIUM : SMALL;
    } else randomSize = validSizes[GetRandomValue(0, hunt ? 1 : 2)];

    AddAsteroid(position, velocity, randomSize);
}

static void CheckAsteroidYBounds(int index) {
    if (yWrapping) return;

    Asteroid* asteroid = &asteroids[index];
    if (!asteroid->active) return;

    float radius = asteroid->radius;
    float margin = radius + 12.0f;
    if (asteroid->position.y >= -margin && asteroid->position.y <= gameHeight + margin) return;

    asteroid->active = false;
    if (!campaign::raiderHuntActive() && CanSpawnRiftAsteroid(SMALL)) {
        SpawnAsteroidFromEdge();
    }
}

float GetAsteroidHealth(AsteroidSize size) {
    switch (size) {
        case SMALL: return 10;
        case MEDIUM: return 20;
        case LARGE: return 40;
    }
    return 0;
}

static float RollAsteroidRadius(AsteroidSize size) {
    switch (size) {
        case SMALL: return GetRandomValue(11, 19) * COMBAT_SIZE_SCALE;
        case MEDIUM: return GetRandomValue(24, 36) * COMBAT_SIZE_SCALE;
        case LARGE: return GetRandomValue(50, 70) * COMBAT_SIZE_SCALE;
    }
    return 15.0f * COMBAT_SIZE_SCALE;
}

Asteroid CreateAsteroid(Vector2 position, Vector2 velocity, float rotation, float rotationSpeed, AsteroidSize size, float age, float health) {
    return (Asteroid){
        .active = true,
        .age = age,
        .health = health,
        .hitFlashTimer = 0.0f,
        .collisionDamageCooldown = 0.0f,
        .position = position,
        .velocity = velocity,
        .size = size,
        .radius = RollAsteroidRadius(size),
        .rotation = rotation,
        .rotationSpeed = rotationSpeed
    };
}

static void SpawnAsteroidExplosion(Vector2 position, AsteroidSize size) {
    SpawnExplosion(position, size);
    SpawnFloatingText(position, "BOOM!", {255, 155, 100, 255});
}

static void SplitAsteroid(const Asteroid& asteroid, float speedMultiplier);

static const char* RockName(const Asteroid& rock) {
    if (rock.kind==AsteroidKind::Wreck) return "Drifting wreck";
    if (rock.kind==AsteroidKind::Core) return "Impact bomb";
    if (rock.kind==AsteroidKind::Meteor)
        return rock.size==LARGE ? "Large meteor" : rock.size==MEDIUM ? "Medium meteor" : "Small meteor";
    return rock.size==LARGE ? "Large asteroid" : rock.size==MEDIUM ? "Medium asteroid" : "Small asteroid";
}

void DetonateGraveyardCore(Asteroid& core,bool pilot) {
    if (!core.active || core.kind!=AsteroidKind::Core) return;
    // Consume the charge before propagating a blast to its neighbours.
    core.active=false;
    const auto p=core.position;
    SpawnBombDetonation(p,coreBlastRadius,true);
    LogPlaytestEvent("bomb_detonated","graveyard",RockName(core),coreBlastRadius);
    if (player.life>0 && !riftGear::active(riftGear::Kind::Phase) && !riftGear::active(riftGear::Kind::Shield)) {
        const float coverage=flight::hull::coverage(player.pose(),p,coreBlastRadius);
        const float damage=GetEffectiveBlastDamageTaken(bomb::selfDamage*coverage);
        if (damage>0) {
            ApplyLoggedDamage("graveyard",RockName(core),bomb::selfDamage,damage,coverage);
            TriggerPlayerHitShake(damage);
        }
    }
    bomb::BlastKills kills;
    for (auto& ship:enemies) {
        if (!ship.active) continue;
        const float damage=bomb::targetDamage*flight::hull::coverage(ship.pose(),p,coreBlastRadius);
        if (damage<=0) continue;
        DamageEnemyWithBomb(ship,damage,!pilot);
        if (!ship.active && pilot) kills.record();
    }
    for (int i=0;i<MAX_ASTEROIDS;++i) {
        auto& other=asteroids[i];
        if (!other.inPlay() || !AsteroidOverlapsCircle(other,p,coreBlastRadius)) continue;
        if (other.kind==AsteroidKind::Core) DetonateGraveyardCore(other,pilot);
        else if (other.kind==AsteroidKind::Wreck) DamageAsteroidFromShip(i,bomb::targetDamage,"graveyard");
    }
}

static void DestroyAsteroidAt(int index, const char* cause) {
    Asteroid& asteroid = asteroids[index];
    if (!asteroid.active) return;

    LogPlaytestEvent("kill", cause, RockName(asteroid));
    Vector2 scrapDrift = Vector2Scale(asteroid.velocity, 0.35f);
    int scrapAmount = GetAsteroidScrapDrop(asteroid.size);

    if (asteroid.kind==AsteroidKind::Wreck) {
        SpawnShipExplosion(asteroid.position);
    } else if (asteroid.size != SMALL && !campaign::raiderHuntActive()) {
        SplitAsteroid(asteroid, 1.0f);
    } else {
        SpawnAsteroidExplosion(asteroid.position, asteroid.size);
    }
    SpawnScrapPickup(asteroid.position, scrapAmount, scrapDrift, "asteroid", RockName(asteroid));
    asteroid.active = false;

    if (asteroidsMode && player.life > 0 && !game.gameOver) {
        asteroidsCleared++;
        const int points = asteroid.size == SMALL ? 10 : asteroid.size == MEDIUM ? 20 : 30;
        currentRun.score += points;
        SpawnFloatingText(asteroid.position, TextFormat("+%d", points), {130, 225, 255, 255});
        if (asteroidsCleared == ASTEROIDS_SPRINT_CLEARS) RecordAsteroidsSprint();
    }
}

void DamageAsteroidFromShip(int index, float damage, const char* cause) {
    Asteroid& asteroid = asteroids[index];
    if (!asteroid.active || damage <= 0.0f) return;

    LogPlaytestEvent("target_hit", cause, RockName(asteroid), damage);
    if (asteroid.kind==AsteroidKind::Core) return DetonateGraveyardCore(asteroid,true);
    asteroid.health -= damage;
    asteroid.hitFlashTimer = 0.15f;
    SpawnLaserImpact(asteroid.position, {}, ImpactMaterial::Rock);

    if (asteroid.health <= 0.0f) {
        DestroyAsteroidAt(index, cause);
    }
}

void DamageAsteroidWithBomb(int index, float damage) {
    const Vector2 position = asteroids[index].position;
    DamageAsteroidFromShip(index, damage, "bomb");
    if (!asteroids[index].active) {
        SpawnFloatingText(position, "DESTROYED!", BOMB_GOLD);
    }
}

static void SplitAsteroid(const Asteroid& asteroid, float speedMultiplier) {
    if (asteroid.size == SMALL) {
        SpawnAsteroidExplosion(asteroid.position, asteroid.size);
        return;
    }

    AsteroidSize smaller = (AsteroidSize)(asteroid.size / 2);
    if (asteroid.kind==AsteroidKind::Meteor) {
        // The two children replace the parent's exact load. At the cap the
        // parent is still occupying its slot until its scrap has been dropped.
        const auto side=Vector2Normalize(Vector2{-asteroid.velocity.y,asteroid.velocity.x});
        for (float sign:{-1.f,1.f}) {
            const auto velocity=Vector2Add(asteroid.velocity,Vector2Scale(side,sign*GetRandomValue(55,86)));
            const auto p=Vector2Add(asteroid.position,Vector2Scale(side,sign*asteroid.radius*.55f));
            PlaceRock(p,velocity,smaller,sign*GetRandomValue(70,160),AsteroidKind::Meteor,&asteroid);
        }
        SpawnAsteroidExplosion(asteroid.position,asteroid.size);
        return;
    }
    float parentSpeed = Vector2Length(asteroid.velocity);
    float baseSpeed = (80.0f + parentSpeed * 0.4f) * speedMultiplier;
    float baseAngle = atan2f(asteroid.velocity.y, asteroid.velocity.x);
    float spread = DEG2RAD * GetRandomValue(70, 130);

    for (int s = 0; s < 2; s++) {
        float directionSign = (s == 0) ? -1.0f : 1.0f;
        float angle = baseAngle + directionSign * (spread * 0.5f + DEG2RAD * GetRandomValue(-15, 15));
        float speed = baseSpeed + GetRandomValue(-25, 45);
        Vector2 velocity = { cosf(angle) * speed, sinf(angle) * speed };
        float rotationSpeed = static_cast<float>(GetRandomValue(-ASTEROID_ROTATION_MAX, ASTEROID_ROTATION_MAX));

        const int child = asteroid.leaving
            ? PlaceRock(asteroid.position,velocity,smaller,rotationSpeed,AsteroidKind::Rock,&asteroid)
            : AddAsteroidAt(asteroid.position,velocity,smaller,rotationSpeed);
        if (child >= 0) {
            const Vector2 offset = Vector2Scale(Vector2Normalize(velocity), asteroids[child].radius * 0.6f);
            asteroids[child].position = Vector2Add(asteroid.position, offset);
        }
    }

    SpawnAsteroidExplosion(asteroid.position, asteroid.size);
}

// A glancing blow can deflect a hazard without turning a hulk into a fast
// projectile or reversing a meteor against the rest of the shower.
static void ConstrainFieldDrift(Asteroid& rock) {
    const auto direction=rock.driftDirection;
    if (Vector2LengthSqr(direction)==0) return;
    const bool meteor=rock.kind==AsteroidKind::Meteor;
    const Vector2 side{-direction.y,direction.x};
    const float speed=std::clamp(Vector2DotProduct(rock.velocity,direction),
                                 meteor ? 200.f : 32.f,meteor ? 440.f : 68.f);
    const float across=std::clamp(Vector2DotProduct(rock.velocity,side),-.55f*speed,.55f*speed);
    rock.velocity=Vector2Add(Vector2Scale(direction,speed),Vector2Scale(side,across));
}

// Sweep a small charge through this step. It explodes at the first solid
// surface, even if a long frame would have carried it right through a ship.
static bool ImpactInFlight(Asteroid& core,Vector2 travel) {
    const auto forward=Vector2Normalize(core.velocity);
    const flight::hull::Box shell{core.position,forward,core.radius*.88f,core.radius*.8f};
    float first=2;
    bool pilot=false;
    auto consider=[&](std::optional<float> hit,bool fromPlayer) {
        if (hit && *hit<first) { first=*hit; pilot=fromPlayer; }
    };
    if (player.life>0 && !riftGear::active(riftGear::Kind::Phase))
        consider(flight::hull::strike(player.pose(),shell,travel),true);
    for (const auto& ship:enemies)
        if (ship.active && !ship.cargo && !ship.enteringScreen)
            consider(flight::hull::strike(ship.pose(),shell,travel),false);
    const float reach=Vector2Length(travel)+core.radius*1.25f;
    for (const auto& other:asteroids) {
        if (&other==&core || !other.inPlay() || other.kind!=AsteroidKind::Wreck) continue;
        if (Vector2Distance(other.position,core.position)>other.radius+reach) continue;
        consider(RockShape(other).strike(shell,travel),false);
    }
    if (first>1) return false;
    core.position=Vector2Add(core.position,Vector2Scale(travel,first));
    DetonateGraveyardCore(core,pilot);
    return true;
}

static float MeteorTrailLength(const Asteroid& rock) {
    return 2.4f*rock.radius+.14f*Vector2Length(rock.velocity);
}

void AsteroidUpdate(Asteroid* asteroid, float deltaTime){
    if (!asteroid->active) return;
    if (asteroid->hitFlashTimer > 0.0f) {
        asteroid->hitFlashTimer -= deltaTime;
        if (asteroid->hitFlashTimer < 0.0f) asteroid->hitFlashTimer = 0.0f;
    }
    const auto travel=Vector2Scale(asteroid->velocity,deltaTime*WORLD_TRAVEL_SPEED_SCALE);
    if (asteroid->wraps()) {
        asteroid->position=WrapPosition(asteroid->position,gameWidth,gameHeight);
    } else if (asteroid->kind==AsteroidKind::Core && ImpactInFlight(*asteroid,travel)) return;
    asteroid->position=Vector2Add(asteroid->position,travel);
    if (!asteroid->wraps()) {
        // Keep the wake until its last ember clears the exit edge.
        const float margin=asteroid->kind==AsteroidKind::Meteor ?
            MeteorTrailLength(*asteroid)+asteroid->radius+16.f :
            asteroid->kind==AsteroidKind::Core ? 74.f : asteroid->radius+4.f;
        const auto p=asteroid->position, v=asteroid->velocity;
        if ((p.x < -margin && v.x<0) || (p.x>gameWidth+margin && v.x>0) ||
            (p.y < -margin && v.y<0) || (p.y>gameHeight+margin && v.y>0)) asteroid->active=false;
    }
    asteroid->rotation += asteroid->rotationSpeed * deltaTime;
}

// Derive every ember from the body's age. Rendering must never advance
// the combat RNG or emit duplicate particles on wrapped copies.
static void DrawMeteorTrail(const Asteroid& rock) {
    const auto back=Vector2Negate(Vector2Normalize(rock.velocity));
    const Vector2 side{-back.y,back.x};
    const float r=rock.radius, length=MeteorTrailLength(rock);
    auto point=[&](float x,float y) {
        return Vector2Add(rock.position,Vector2Add(Vector2Scale(back,x),Vector2Scale(side,y)));
    };
    for (int i=-5;i<=5;++i) {
        const float y=r*.15f*i;
        const float end=length*(.84f-.075f*std::abs(i)+.07f*std::sin(rock.age*8+i*2));
        DrawLineEx(point(0,y),point(end,.7f*y),r*.42f,{255,97,32,36});
    }
    for (int i=0;i<26;++i) {
        const float age=std::fmod(rock.age*(1.2f+.13f*(i%7))+.618f*i,1.f);
        const float y=r*(.77f+.35f*age)*std::sin(i*7.2f+r);
        const float d=r*.58f+age*length;
        DrawLineEx(point(d,y),point(d+3+i%12,y),1.5f+i%3,
                   Fade(i%3 ? Color{255,127,47,255} : Color{255,217,118,255},1-age));
    }
}

static void DrawExplosiveCore(const Asteroid& rock, bool models) {
    const auto p=rock.position;
    const auto back=Vector2Negate(Vector2Normalize(rock.velocity));
    const float pulse=.5f+.5f*std::sin(rock.age*12+rock.rotation*.04f);
    const Color red=HOSTILE_BOMB_RED;
    DrawLineEx(p,Vector2Add(p,Vector2Scale(back,64.f)),7,Fade(red,.26f));
    DrawLineEx(p,Vector2Add(p,Vector2Scale(back,37.f+6.f*pulse)),3,Fade(red,.85f));
    DrawCircleGradient(int(p.x),int(p.y),34,Fade(red,.46f+.24f*pulse),Fade(red,0));
    if (models) {
        DrawCircleV(p,rock.radius,{40,26,35,255});
        for (int i=0;i<8;++i) {
            const float start=rock.rotation+i*45;
            const float sun=.5f+.5f*std::cos((start+22.5f-225.f)*DEG2RAD);
            DrawRing(p,6,rock.radius-1,start+4,start+41,3,
                     ColorLerp({70,46,54,255},{237,190,150,255},sun));
        }
    } else {
        const auto shell=StyledBombTexture(ShipStyle::Modern,true);
        if (shell.id) DrawCenteredSprite(shell,p,2*rock.radius,rock.rotation,WHITE);
        else DrawPoly(p,6,rock.radius,rock.rotation,{120,53,48,255});
    }
    DrawRing(p,rock.radius-2,rock.radius,0,360,20,Fade(red,.72f+.27f*pulse));
    DrawCircleV(p,5,red);
    DrawCircleV(p,2+pulse,{255,227,165,255});
}

void AsteroidDraw(Asteroid asteroid) {
    if (!asteroid.active) return;
    const bool models=ArcadeModelsEnabled() && !campaign::raiderHuntActive();
    if (asteroid.kind==AsteroidKind::Core) return DrawExplosiveCore(asteroid,models);
    if (asteroid.kind==AsteroidKind::Meteor) DrawMeteorTrail(asteroid);
    const AsteroidArt* art = GetAsteroidArt(asteroid);
    if (art && models && asteroid.kind!=AsteroidKind::Wreck) {
        rlSetTexture(rlGetTextureIdDefault());
        rlBegin(RL_TRIANGLES);
        rockSurface::triangles(asteroid,ArtScale(asteroid,*art),[](Vector3 a,Vector3 b,Vector3 c,Color tint) {
            rlColor4ub(tint.r,tint.g,tint.b,tint.a);
            // Screen-space Y runs downwards, so reverse the face winding.
            rlVertex2f(a.x,a.y);
            rlVertex2f(c.x,c.y);
            rlVertex2f(b.x,b.y);
        });
        rlEnd();
        rlSetTexture(0);
    } else if (art) {
        const float scale = ArtScale(asteroid, *art);
        const auto src=art->crop.width>0 ? art->crop :
            Rectangle{0.0f,0.0f,float(art->texture.width),float(art->texture.height)};
        Rectangle dst = {asteroid.position.x, asteroid.position.y, src.width * scale, src.height * scale};
        Vector2 origin = {dst.width * 0.5f, dst.height * 0.5f};
        if (models) {
            // Extrude each torn plate from its actual atlas mask. The lower
            // face stays on the hit outline and the lit deck rocks above it.
            const float tilt=std::sin(asteroid.age*.84f+asteroid.wreckPiece);
            const float rise=asteroid.radius*(.039f+.013f*tilt);
            for (int layer=0;layer<4;++layer) {
                DrawTexturePro(art->texture,src,dst,origin,asteroid.rotation,
                               layer==3 ? Color{158,151,164,255} : Color{67,71,90,255});
                dst.x-=rise*.15f;
                dst.y-=rise*.2f;
                dst.width*=.986f;
                dst.height*=.986f;
                origin={dst.width*.5f,dst.height*.5f};
            }
        }
        DrawTexturePro(art->texture, src, dst, origin, asteroid.rotation, WHITE);
        if (asteroid.kind==AsteroidKind::Wreck) {
            const auto lip=Vector2Rotate(Vector2Scale(art->outline[asteroid.wreckPiece%art->pointCount],scale),
                                         asteroid.rotation*DEG2RAD);
            const auto p=Vector2Add(asteroid.position,lip);
            DrawCircleGradient(int(p.x),int(p.y),26,{255,94,32,138},{255,94,32,0});
            for (int i=0;i<10;++i) {
                const float age=std::fmod(asteroid.age*(.75f+.03f*i)+i*.618f,1.f);
                const auto q=Vector2Add(p,{age*18*std::sin(float(i)*7),-age*(27+i)});
                DrawCircleV(q,2.6f*(1-age),Fade(i%3 ? ORANGE : GOLD,1-age));
            }
        }
        if (asteroid.hitFlashTimer > 0.0f) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawTexturePro(art->texture, src, dst, origin, asteroid.rotation, Fade(WHITE, asteroid.hitFlashTimer / 0.15f));
            EndBlendMode();
        }
    } else {
        const int thickness = RimLayers(asteroid);
        Color color = asteroid.size == SMALL ? GRAY : (asteroid.size == MEDIUM ? DARKGRAY : LIGHTGRAY);
        if (asteroid.hitFlashTimer > 0.0f) {
            color = Fade(WHITE, 0.35f + (asteroid.hitFlashTimer / 0.15f) * 0.65f);
        }
        DrawPoly(asteroid.position, 6, asteroid.radius, asteroid.rotation, Fade(color, 0.3f));
        for (int i = 0; i < thickness; ++i) {
            DrawPolyLines(asteroid.position, 6, asteroid.radius + i, asteroid.rotation, color);
        }
    }

    if (debugging) {
        if (art) {
            const WorldOutline points = GetWorldOutline(asteroid, *art);
            for (int i = 0; i < art->pointCount; ++i) {
                DrawLineV(points[i], points[(i + 1) % art->pointCount], LIME);
            }
        } else {
            DrawPolyLines(asteroid.position, 6, RockExtent(asteroid), asteroid.rotation, LIME);
        }
        DrawText(TextFormat("Rotation: %.2f", asteroid.rotation), asteroid.position.x - 20, asteroid.position.y - 20, 10, WHITE);
    }
}

void AddAsteroid(Vector2 position, Vector2 velocity, AsteroidSize size) {
    AddAsteroidAt(
        position,
        velocity,
        size,
        static_cast<float>(GetRandomValue(ASTEROID_ROTATION_MIN, ASTEROID_ROTATION_MAX)) *
            (GetRandomValue(0, 1) ? 1 : -1)
    );
}

int AddAsteroidAt(Vector2 position, Vector2 velocity, AsteroidSize size, float rotationSpeed) {
    if (!CanSpawnRiftAsteroid(size)) return -1;
    return PlaceRock(position,velocity,size,rotationSpeed,AsteroidKind::Rock);
}

static int PlaceRock(Vector2 position, Vector2 velocity, AsteroidSize size, float rotationSpeed,
                     AsteroidKind kind, const Asteroid* parent) {
    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        if (!asteroids[i].active) {
            float health = GetAsteroidHealth(size);
            if (asteroidsMode) health *= 1.f + 0.26f * (GetAsteroidPressureTier() - 1);
            asteroids[i] = CreateAsteroid(
                position,
                velocity,
                static_cast<float>(rand() % 360),
                rotationSpeed,
                size,
                0.0f,
                health
            );
            asteroids[i].kind=kind;
            if (parent) {
                asteroids[i].leaving=parent->leaving;
                asteroids[i].driftDirection=parent->driftDirection;
            } else if (kind==AsteroidKind::Meteor || kind==AsteroidKind::Wreck) {
                asteroids[i].driftDirection=fieldDirection;
            }
            const PlaytestContact spawn{position.x, position.y, velocity.x, velocity.y, i};
            LogPlaytestEvent("asteroid_spawn", "", RockName(asteroids[i]), 0, 0, 0, 0, &spawn);
            return i;
        }
    }
    return -1;
}

void AsteroidSpawnTimer(float deltaTime) {
    asteroidSpawnTimer += deltaTime;
    if (campaign::raiderHuntActive()) {
        // Single flybys, independent of Arcade's difficulty and field waves.
        const bool finale = GetEnemyWave() > RAIDER_HUNT_WAVES || IsBossEncounter();
        for (auto& rock : asteroids)
            if (rock.active && (finale || rock.age >= huntRockLifetime)) rock.active = false;
        if (finale || asteroidSpawnTimer < asteroidSpawnInterval || CountActiveAsteroids()) return;
        SpawnAsteroidFromEdge();
        asteroidSpawnTimer = 0.f;
        // If the seam was crowded, give it a moment before trying again.
        asteroidSpawnInterval = CountActiveAsteroids() ? huntRockInterval : .5f;
        return;
    }
    if (asteroidsMode) {
        const float pressure = 1.f + 0.42f * (GetAsteroidPressureTier() - 1);
        const float interval = std::max(0.27f, asteroidSpawnInterval / (SPAWN_RATE_BOOST * pressure));
        if (asteroidSpawnTimer < interval) return;
        asteroidSpawnTimer = 0.f;
        // Reserve room for fragments even when the arena is packed.
        if (CountActiveAsteroids() < MAX_ASTEROIDS - 6) SpawnAsteroidFromEdge();
        return;
    }
    if (DirectionalField()) {
        const bool storm=GetWaveEvent()==WaveEvent::MeteorStorm;
        const float rate=GetDifficultySpawnMultiplier();
        if (!storm) {
            nextCore-=deltaTime*rate;
            if (nextCore<=0)
                nextCore=SpawnFieldBody(AsteroidKind::Core,SMALL)>=0 ? GetRandomValue(110,165)*.01f : .25f;
        }
        // A north/south pass is shorter, so shorten its spacing as well.
        const float interval=(storm ? (HorizontalField() ? .36f : .23f) : 1.35f)/rate;
        if (asteroidSpawnTimer>=interval) {
            asteroidSpawnTimer=0;
            if (storm || GetRiftAsteroidLoad()<GetRiftAsteroidCap()-7) SpawnAsteroidFromEdge();
        }
        return;
    }
    if (asteroidSpawnTimer < asteroidSpawnInterval / SPAWN_RATE_BOOST) return;

    asteroidSpawnTimer = 0.0f;

    const bool fieldWave = IsAsteroidFieldWave();
    const int baseChance = fieldWave ? 65 : 42;
    const float spawnMult = SPAWN_RATE_BOOST * GetDifficultySpawnMultiplier();
    int spawnChance = std::min(99, int(baseChance * spawnMult));
    if (!fieldWave && !IsBossEncounter()) spawnChance = int((spawnChance + 1) * 0.65f + 0.5f) - 1;
    if (GetRandomValue(0, 100) > spawnChance) return;
    const float baseInterval = fieldWave ? float(GetRandomValue(2, 4)) : float(GetRandomValue(5, 9));
    asteroidSpawnInterval = baseInterval / GetDifficultySpawnMultiplier();

    if (!CanSpawnRiftAsteroid(SMALL)) return;

    SpawnAsteroidFromEdge();
}

// Raider Hunt draws a second copy where a rock crosses the arena seam.
template<class Emit>
static void RockCopies(Asteroid rock,float radius,Emit emit) {
    emit(rock);
    const float dx=rock.position.x<radius ? gameWidth : rock.position.x>gameWidth-radius ? -gameWidth : 0;
    const float dy=!yWrapping ? 0 : rock.position.y<radius ? gameHeight : rock.position.y>gameHeight-radius ? -gameHeight : 0;
    if (dx) {
        rock.position.x+=dx;
        emit(rock);
    }
    if (dy) {
        rock.position.y+=dy;
        if (dx) emit(rock);
        rock.position.x-=dx;
        emit(rock);
    }
}

int NearestRock(const Laser& laser, float& first) {
    int index = -1;
    for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        if (!asteroids[i].inPlay()) continue;
        auto rock = asteroids[i];
        if (campaign::raiderHuntActive()) rock.position = arena::nearest(rock.position, laser.previousPosition);
        if (!laser.mayReach(rock.position, RockExtent(rock))) continue;
        const auto t = RockShape(rock).strike(laser.beam(), laser.travel());
        if (t && *t < first) {
            first = *t;
            index = i;
        }
    }
    return index;
}

void HitRock(int index, const Laser& laser, float t, float damageScale) {
    Asteroid& asteroid = asteroids[index];
    const char* cause = laser.fromEnemy ? "enemy_laser" : "laser";
    const float damage = laser.damage * damageScale;
    LogPlaytestEvent("target_hit", cause, RockName(asteroid), damage);
    if (asteroid.kind==AsteroidKind::Core) return DetonateGraveyardCore(asteroid,!laser.fromEnemy);
    asteroid.health -= damage;
    asteroid.hitFlashTimer = 0.15f;
    SpawnLaserImpact(laser.at(t), laser.direction, ImpactMaterial::Rock);
    if (debugging)
        TraceLog(LOG_INFO, "Asteroid hit! Size: %d | Health: %.2f | Damage: %.2f", asteroid.size, asteroid.health, damage);
    if (asteroid.health <= 0) DestroyAsteroidAt(index, cause);
}

void CheckAsteroidAsteroidCollisions() {
    const float breakThreshold = 150.0f;

    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        Asteroid& a1 = asteroids[i];
        if (!a1.inPlay() || a1.kind==AsteroidKind::Core) continue;

        for (int j = i + 1; j < MAX_ASTEROIDS; j++) {
            Asteroid& a2 = asteroids[j];
            if (!a2.inPlay() || a2.kind==AsteroidKind::Core) continue;
            if (a1.age < 0.5f || a2.age < 0.5f) continue;

            if (AsteroidsOverlap(a1, a2)) {
                // Calculate relative velocity magnitude
                Vector2 relVel = Vector2Subtract(a1.velocity, a2.velocity);
                if (asteroidsMode || a1.kind!=AsteroidKind::Rock || a2.kind!=AsteroidKind::Rock) {
                    // Fast rocks stay in play until the player breaks them.
                    const auto gap = ContactOffset(a1.position, a2.position, a1.wraps() && a2.wraps());
                    if (Vector2DotProduct(relVel,gap)<=0.f) continue;
                    if (a1.kind==a2.kind && Vector2Equals(a1.driftDirection,a2.driftDirection)) {
                        std::swap(a1.velocity,a2.velocity);
                    } else {
                        // Different streams can overlap across a wave change.
                        // A glancing impact must not give a wreck meteor speed.
                        const auto normal=Vector2Normalize(gap);
                        const auto impulse=Vector2Scale(normal,std::min(25.f,.5f*Vector2DotProduct(relVel,normal)));
                        a1.velocity=Vector2Subtract(a1.velocity,impulse);
                        a2.velocity=Vector2Add(a2.velocity,impulse);
                        ConstrainFieldDrift(a1);
                        ConstrainFieldDrift(a2);
                    }
                    continue;
                }
                float impactEnergy = Vector2Length(relVel);

                // Rule 1: Large vs Small → ignore (just bounce)
                if ((a1.size == LARGE && a2.size == SMALL) || (a1.size == SMALL && a2.size == LARGE)) {
                    // Optional: Still bounce
                    Vector2 tempVel = a1.velocity;
                    a1.velocity = a2.velocity;
                    a2.velocity = tempVel;
                    continue;
                }

                // Rule 2: Small vs Small → only break if impactEnergy > threshold
                if (a1.size == SMALL && a2.size == SMALL) {
                    if (impactEnergy > breakThreshold) {
                        SpawnAsteroidExplosion(a1.position, SMALL);
                        SpawnAsteroidExplosion(a2.position, SMALL);
                        a1.active = false;
                        a2.active = false;
                    } else {
                        // Just bounce off
                        Vector2 tempVel = a1.velocity;
                        a1.velocity = a2.velocity;
                        a2.velocity = tempVel;
                    }
                    continue;
                }

                // Rule 3: Larger asteroids — only break if impactEnergy > threshold
                for (Asteroid* a : { &a1, &a2 }) {
                    if (!a->active) continue;

                    if (a->size != SMALL && impactEnergy > breakThreshold) {
                        SplitAsteroid(*a, 0.8f + impactEnergy / 400.0f);
                        a->active = false;
                    }
                }

            // Bounce by default (even if no destruction)
            Vector2 avgVel = Vector2Scale(Vector2Add(a1.velocity, a2.velocity), 0.5f);
            a1.velocity = Vector2Add(Vector2Scale(Vector2Subtract(a1.velocity, avgVel), -0.5f), avgVel);
            a2.velocity = Vector2Add(Vector2Scale(Vector2Subtract(a2.velocity, avgVel), -0.5f), avgVel);
            }
        }
    }
}
// Use the wrapped sprite for the overlap test and the actual ship for recoil.
static std::optional<HullContact> RockContact(const Asteroid& rock, flight::hull::Pose hull,
                                              Vector2 offset, Vector2 velocity, bool& touching) {
    const float totalRadius = RockExtent(rock) + 1.415f * hull.radius();
    if (Vector2LengthSqr(offset) > (totalRadius+3.f)*(totalRadius+3.f)) {
        touching = false;
        return {};
    }
    const Vector2 center = Vector2Add(rock.position, offset);
    hull.centre = center;
    const RockShape shape(rock);
    if (!shape.overlaps(hull)) {
        if (touching && !shape.overlaps(hull, 3.f)) touching = false;
        return {};
    }
    const float distance = Vector2Length(offset);
    const Vector2 normal = distance > 0.001f ? Vector2Scale(offset, 1.0f / distance) : Vector2{1, 0};
    const float closing = ContactClosingSpeed(velocity, rock.velocity, normal);
    const bool fresh = !touching;
    touching = true;
    // Find the visible edge in the same separation direction used by contact recoil.
    float depth = fmaxf(0.0f, totalRadius - distance);
    float lower = 0.0f;
    for (int step = 0; step < 8; ++step) {
        const float probe = (lower + depth) * 0.5f;
        hull.centre = Vector2Add(center, Vector2Scale(normal, probe));
        if (shape.overlaps(hull)) lower = probe;
        else depth = probe;
    }
    return HullContact{normal, closing, depth + .5f, fresh};
}

std::optional<HullContact> FindPlayerAsteroidOverlap() {
    const auto hull = player.pose();
    for (const auto& rock : asteroids) {
        if (!rock.inPlay()) continue;
        bool touching = false;
        const auto offset = ContactOffset(rock.position, player.position,rock.wraps());
        if (auto hit = RockContact(rock, hull, offset, {}, touching)) return hit;
    }
    return {};
}

static float RockDamage(const Asteroid& rock, float closing, bool riftFight = false) {
    const float speedFactor = ContactSpeedFactor(closing);
    switch (rock.size) {
        case SMALL: return 60.f * speedFactor;
        case MEDIUM: return 90.f * speedFactor;
        case LARGE: return (riftFight ? 110.f : 150.f) * speedFactor;
    }
    return 0.f;
}

static void CheckAsteroidWingCollisions(int index) {
    auto& rock = asteroids[index];
    auto& fleet = campaign::raiderFlight();
    for (std::size_t slot = 0; slot < fleet.wings.size() && rock.active; ++slot) {
        auto& wing = fleet.wings[slot];
        auto& ship = wing.ship;
        if (ship.hp <= 0) continue;
        const auto bit = FleetContacts::bit(slot);
        bool touching = rock.touchingWings & bit;
        const auto offset = ContactOffset(rock.position, ship.pos);
        const auto hit = RockContact(rock, campaign::raiderWingPose(wing), offset,
                                     Vector2Add(ship.velocity, ship.recoil), touching);
        if (touching) rock.touchingWings |= bit;
        else rock.touchingWings &= ~bit;
        if (!hit) continue;
        if (hit->fresh) {
            const auto* hull = GetShipForType(campaign::craftFor(fleet.factionId(), wing.craft).id);
            const float heading = std::atan2(ship.dir.y, ship.dir.x) * RAD2DEG + 90.f;
            const float arc = hull->GetPlayerCollisionDamageMultiplier(
                heading, ship.pos, Vector2Subtract(ship.pos, offset));
            const int incoming = int(std::round(RockDamage(rock, hit->closing) * arc));
            if (campaign::damageRaiderWingContact(wing, incoming))
                DamageAsteroidFromShip(index, hull->ComputeMeleeDamage(hit->closing));
        }
        if (rock.active && ship.hp > 0)
            hit->separate(ship.pos, rock.position, ship.recoil, rock.velocity);
    }
}

void CheckAsteroidPlayerCollisions(float deltaTime) {
    const auto hull = player.pose();
    const riftGear::BladeOrbit orbit(hull);
    const bool hunt = campaign::raiderHuntActive();
    const bool riftFight = !asteroidsMode && !hunt && !wingLeaderChallenge;
    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        Asteroid& asteroid = asteroids[i];
        if (!asteroid.inPlay()) continue;

        const Vector2 offset = ContactOffset(asteroid.position, player.position,asteroid.wraps());
        if (orbit.hit(asteroid, offset, RockExtent(asteroid), currentRun.time,
                      [&](const auto& box) { return RockShape(asteroid).strike(box); })) {
            const float damage = GetEffectiveBladeDamage(orbit.damage);
            DamageAsteroidFromShip(i, damage, "blades");
            if (!asteroid.active) continue;
        }
        if (riftGear::active(riftGear::Kind::Phase)) {
            asteroid.touchingPlayer = false;
            asteroid.closePass = {};
            continue;
        }
        const Vector2 velocity = Vector2Add(player.travelVelocity, player.velocity);
        const auto hit = RockContact(asteroid, hull, offset, velocity, asteroid.touchingPlayer);
        if (currentRun.combat.enabled && player.life > 0 && asteroid.closePass.update(
                offset, Vector2Subtract(velocity, asteroid.velocity), RockExtent(asteroid) + 1.415f * hull.radius(),
                asteroid.touchingPlayer, [&](float margin) {
                    auto wrapped = hull;
                    wrapped.centre = Vector2Add(asteroid.position, offset);
                    return RockShape(asteroid).overlaps(wrapped, margin);
                }))
            currentRun.combat.closeCall(currentRun.score);
        if (!hit) continue;
        if (asteroid.kind==AsteroidKind::Core) {
            DetonateGraveyardCore(asteroid,true);
            continue;
        }
        const auto normal = hit->normal;
        const float closing = hit->closing;
        const bool fresh = hit->fresh;
        const float protection = hunt ? 0.f : std::max(player.damageCooldown, riftGear::remaining(riftGear::Kind::Shield));
        float base = RockDamage(asteroid, closing, riftFight);
        if (asteroidsMode) base *= 1.f + 0.10f * (GetAsteroidPressureTier() - 1);
        float arc = player.ship.GetPlayerCollisionDamageMultiplier(
            player.direction, player.position, Vector2Subtract(player.position, offset));
        PlaytestContact contact{asteroid.position.x, asteroid.position.y, asteroid.velocity.x, asteroid.velocity.y, i, closing, closing};
        contact.speedFactor = ContactSpeedFactor(closing); contact.incomingBase = base; contact.playerArc = arc;
        float incoming = 0, outgoing = 0;
        if (fresh && protection <= 0.0f) {
            incoming = GetEffectiveMeleeDamageTaken(base * arc);
            // Cap the resolved impact so even hull-vulnerability upgrades leave a full ship alive.
            if (riftFight) incoming = std::min(incoming, .95f * player.maxHealth);
            if (hunt) {
                if (campaign::damageRaiderLeadContact(base, incoming, "asteroid_collision", RockName(asteroid), closing))
                    TriggerPlayerHitShake(incoming);
                else incoming = 0;
            } else if (incoming > 0) {
                ApplyLoggedDamage("asteroid_collision", RockName(asteroid), base, incoming, closing, normal);
                player.damageCooldown = impactGraceSeconds;
                TriggerPlayerHitShake(incoming);
            }
        }
        if (!hunt) riftGear::juggernaut::impact({riftGear::rack},fresh);
        if (fresh && (hunt ? incoming > 0 : asteroid.collisionDamageCooldown <= 0.0f)) {
            outgoing = GetEffectiveOutgoingMeleeDamage(player.ship.ComputeMeleeDamage(closing))
                     * riftGear::shieldRamMultiplier();
            if (outgoing > 0) {
                RecordPlayerRam();
                DamageAsteroidFromShip(i, outgoing);
                asteroid.collisionDamageCooldown = impactGraceSeconds;
            }
        }
        contact.incomingFinal = incoming; contact.outgoingRam = outgoing;
        if (fresh) LogPlaytestEvent("contact", protection > 0 ? "rock_protected" : "rock_open", RockName(asteroid), asteroid.age, 0, 0, 0, &contact);
        if (fresh && debugging) TraceLog(LOG_INFO,
            "CONTACT time=%.3f asteroid=%d size=%d pv=(%.2f,%.2f) av=(%.2f,%.2f) normal=(%.3f,%.3f) closing=%.2f factor=%.3f protection=%.2f base_in=%.2f arc=%.2f taken_mult=%.2f dr=%.2f in=%.2f out=%.2f hull=%.2f",
            GetTime(), i, asteroid.size, player.travelVelocity.x + player.velocity.x, player.travelVelocity.y + player.velocity.y, asteroid.velocity.x, asteroid.velocity.y,
            normal.x, normal.y, closing, ContactSpeedFactor(closing), protection, base, arc,
            runMods.meleeDamageTakenMult, runMods.meleeDamageReduction, incoming, outgoing, player.life);
        if (!asteroid.active || player.life <= 0) continue;
        hit->separate(player.position, asteroid.position, player.velocity, asteroid.velocity);
        ConstrainFieldDrift(asteroid);
    }
    if (hunt) for (int i = 0; i < MAX_ASTEROIDS; ++i)
        if (asteroids[i].active) CheckAsteroidWingCollisions(i);
}

void CheckAsteroidEnemyCollisions(float deltaTime) {
    if (!enemiesOn || asteroidsMode) return;

    for (int i = 0; i < MAX_ASTEROIDS; ++i) {
        auto& rock = asteroids[i];
        if (!rock.inPlay()) continue;
        const float extent = RockExtent(rock);

        for (int j = 0; j < MAX_ENEMIES && rock.active; ++j) {
            auto& enemy = enemies[j];
            if (!enemy.active || enemy.cargo) continue;
            const auto bit = FleetContacts::bit(j);
            bool touching = rock.touchingEnemies & bit;
            const auto offset = ContactOffset(rock.position, enemy.position, rock.wraps() && enemy.wraps());
            const float reach = extent + 1.415f * enemy.radius + 3.f;
            if (enemy.radius > 0 && Vector2LengthSqr(offset) > reach * reach) {
                rock.touchingEnemies &= ~bit;
                continue;
            }
            const auto hit = RockContact(rock, enemy.pose(), offset, enemy.velocity, touching);
            if (touching) rock.touchingEnemies |= bit;
            else rock.touchingEnemies &= ~bit;
            if (!hit) continue;

            if (rock.kind==AsteroidKind::Core) {
                DetonateGraveyardCore(rock,false);
                continue;
            }
            if (hit->fresh && hit->closing > 20.f) {
                if (enemy.collisionDamageCooldown <= 0) {
                    const float arc = enemy.ship.GetEnemyCollisionDamageMultiplier(
                        enemy.direction, enemy.position, Vector2Subtract(enemy.position, offset));
                    const float damage = RockDamage(rock, hit->closing) * arc;
                    PlaytestContact target{rock.position.x, rock.position.y, rock.velocity.x,
                                           rock.velocity.y, i, hit->closing};
                    target.enemyId = enemy.spawnId;
                    LogPlaytestEvent("target_hit", "asteroid_collision", enemy.ship.name.c_str(),
                                     damage, 0, 0, 0, &target);
                    enemy.health -= damage;
                    enemy.hitFlashTimer = .15f;
                    enemy.collisionDamageCooldown = impactGraceSeconds;
                    SpawnLaserImpact(enemy.position);
                    if (enemy.health <= 0) DestroyEnemyFromAsteroid(enemy);
                }
                DamageAsteroidFromShip(i, enemy.ship.ComputeMeleeDamage(hit->closing));
            }
            if (enemy.active && rock.active) {
                hit->separate(enemy.position, rock.position, enemy.contactRecoil, rock.velocity,
                              enemy.tier == EnemyTier::DEATH_STAR ? 0.f : .5f);
                ConstrainFieldDrift(rock);
            }
        }
    }
}

void AsteroidUpdateLoop() {
    if (debugging) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 randomVelocity = Vector2Rotate({ (float)GetRandomValue(100, 200), 0.0f }, DEG2RAD * (float)GetRandomValue(0, 360));

            AsteroidSize validSizes[] = { SMALL, MEDIUM, LARGE };
            int randomIndex = GetRandomValue(0, 2);
            AsteroidSize randomSize = validSizes[randomIndex];

            const auto camera = flight::arcadeView(player.position).camera();
            AddAsteroid(GetScreenToWorld2D(GetMousePosition(), camera), randomVelocity, randomSize);
        }
    }

    const float dt=GetFrameTime();
    const bool streaming=DirectionalField();
    if (!streaming) AsteroidSpawnTimer(dt);
    CheckAsteroidAsteroidCollisions();
    CheckAsteroidPlayerCollisions(dt);
    CheckAsteroidEnemyCollisions(dt);

    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        Asteroid* asteroid = &asteroids[i];
        if (asteroid->active) {
            asteroid->age += dt;
            if (asteroid->collisionDamageCooldown > 0.0f) {
                asteroid->collisionDamageCooldown -= dt;
                if (asteroid->collisionDamageCooldown < 0.0f) {
                    asteroid->collisionDamageCooldown = 0.0f;
                }
            }
            AsteroidUpdate(asteroid, dt);
            CheckAsteroidYBounds(i);
        }
    }
    // A late frame must not move a new arrival by a whole frame's travel
    // before it has even been drawn at the edge.
    if (streaming) AsteroidSpawnTimer(dt);
}

void AsteroidDrawAll() {
    if (debugging) {
        DrawText("Asteroid Loop Running", gameWidth - MeasureText("Asteroid Loop Running", 20), 10, 20, GREEN);
    }

    for (int i = 0; i < MAX_ASTEROIDS; i++) {
        if (!asteroids[i].active) continue;
        const auto& rock=asteroids[i];
        if (campaign::raiderHuntActive()) RockCopies(rock,RockExtent(rock),AsteroidDraw);
        else AsteroidDraw(rock);
    }
}
