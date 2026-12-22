// Headless regression checks. Include the collision implementation to exercise contact state.
#include "arcadeText.hpp"
#include "../src/gameplay/enemies.cpp"
#include "../src/gameplay/asteroids.cpp"
#include "campaignProfile.hpp"
#include "shipCollision.hpp"
#include "particlePool.hpp"
#include "campaignFleet.hpp"
#include "campaignStyle.hpp"
#include "hangarSystems.hpp"
#include "equipmentCards.hpp"
#include "runSummary.hpp"
#include "runHistory.hpp"
#include <cassert>
#include <cstdio>
#include <set>

static bool Near(float a, float b) { return fabsf(a-b) < 0.001f; }

static void CheckSniperLaser() {
    using namespace riftGear;
    const bool savedAsteroids = asteroidsOn, savedEnemies = enemiesOn, savedMuted = audioMuted;
    enemiesOn = audioMuted = true;
    asteroidsOn = false;
    InitRunModifiers();
    reset(true);
    InitLasers();
    player.SetStarshipType(XWingShip.type);
    player.position = {100,500};
    player.direction = 90;
    player.life = 100;
    assert(!ApplyRunUpgrade(int(Perk::SniperCharge),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(sniperId,UpgradeRarity::COMMON));
    for (auto& enemy : enemies) enemy = {};
    auto place = [&](int index, float x, EnemyTier tier = EnemyTier::GRUNT) -> Enemy& {
        auto& enemy = enemies[index];
        enemy.active = true;
        enemy.ship = XWingShip;
        enemy.position = {x,500};
        enemy.direction = 270;
        enemy.radius = enemy.pose().radius();
        enemy.tier = tier;
        enemy.health = 500;
        return enemy;
    };
    auto& far = place(0,gameWidth-75.f);
    auto shoot = [&] {
        tick(8);
        assert(activate(slotFor(Kind::Sniper)));
        FireSniperLaser(player.pose());
    };
    const int base = sniperDamage(1);
    shoot();
    assert(Near(far.health,500-base));
    assert(Near(find(Kind::Sniper)->recharge,8.f) && activeLasers.empty());

    auto& front = place(2,400.f);
    const float farHealth = far.health;
    shoot();
    assert(Near(front.health,500-base) && Near(far.health,farHealth));
    assert(ApplyRunUpgrade(int(Perk::SniperCharge),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(int(Perk::SniperPierce),UpgradeRarity::EPIC));
    const int boosted = sniperDamage(1);
    assert(boosted == base*5/4);
    shoot();
    assert(Near(front.health,500-base-boosted) && Near(far.health,farHealth-boosted));
    front.tier = EnemyTier::WING_LEADER;
    shoot();
    assert(Near(front.health,500-base-2*boosted) && Near(far.health,farHealth-boosted));

    front.active = false;
    asteroidsOn = true;
    for (auto& rock : asteroids) rock = {};
    auto& rock = asteroids[0];
    rock.active = true;
    rock.size = SMALL;
    rock.position = {300,500};
    rock.radius = 15;
    rock.health = 500;
    shoot();
    assert(Near(rock.health,500-boosted) && Near(far.health,farHealth-boosted));
    asteroidsOn = false;
    rock.active = false;

    assert(ApplyRunUpgrade(int(Perk::SniperRefund),UpgradeRarity::LEGENDARY));
    place(2,400.f);
    front.health = far.health = 1;
    shoot();
    assert(!front.active && !far.active);
    assert(Near(find(Kind::Sniper)->recharge,6.f));
    const auto sniper = performance(rack.slots[slotFor(Kind::Sniper)]);
    assert(sniper.kills == 2 && sniper.uses == 6);

    reset(false);
    InitRunModifiers();
    InitLasers();
    InitEffects();
    InitScrapPickups();
    enemiesOn = savedEnemies;
    asteroidsOn = savedAsteroids;
    audioMuted = savedMuted;
}

static void CheckPlasmaLaser() {
    using namespace riftGear;
    const bool savedAsteroids = asteroidsOn, savedEnemies = enemiesOn;
    enemiesOn = true;
    asteroidsOn = false;
    InitRunModifiers();
    reset(true);
    player.SetStarshipType(XWingShip.type);
    player.position = {900,600};
    player.direction = 0;
    InitLasers();
    assert(ApplyRunUpgrade(plasmaId,UpgradeRarity::COMMON));
    assert(binding(Kind::Plasma) == -1 && !activate(0) && nextBinding() == 0);
    const auto body = player.pose();
    const auto nose = Vector2Add(body.centre,Vector2Scale(body.forward,flight::hull::reach(body,body.forward)));
    for (auto& enemy : enemies) enemy = {};
    auto place = [&](int index, float distance, EnemyTier tier = EnemyTier::GRUNT) -> Enemy& {
        auto& enemy = enemies[index];
        enemy.active = true;
        enemy.ship = XWingShip;
        enemy.position = Vector2Add(nose,Vector2Scale(body.forward,distance));
        enemy.direction = 180;
        enemy.radius = enemy.pose().radius();
        enemy.tier = tier;
        enemy.health = 500;
        return enemy;
    };
    const float range = GetEffectiveLaserRange() * plasmaRangeFraction;
    auto& front = place(2,range*.3f);
    auto& back = place(0,range*.8f);
    auto& far = place(1,range+45.f);
    auto fire = [&](float seconds) {
        UpdatePlasmaLaser(body,seconds,GetEffectiveDamage()*body.guns());
    };
    fire(.125f);
    assert(front.health < 500 && Near(front.health,back.health) && Near(far.health,500));
    const float base = 500-front.health;
    assert(activeLasers.empty());

    front.health = back.health = 500;
    auto& leader = place(3,range*.55f,EnemyTier::WING_LEADER);
    fire(.125f);
    assert(Near(front.health,500-base) && Near(leader.health,500-base) && Near(back.health,500));
    leader.active = false;

    asteroidsOn = true;
    for (auto& rock : asteroids) rock = {};
    auto& rock = asteroids[0];
    rock.active = true;
    rock.size = SMALL;
    rock.position = Vector2Add(nose,Vector2Scale(body.forward,range*.55f));
    rock.radius = 12;
    rock.health = 500;
    fire(.125f);
    assert(Near(rock.health,500-base) && Near(back.health,500));
    asteroidsOn = false;
    rock.active = false;

    front.health = 500;
    assert(ApplyRunUpgrade(1,UpgradeRarity::COMMON)); // Focused Optics
    fire(.125f);
    assert(front.health < 500-base);
    assert(Near(far.health,500));
    assert(ApplyRunUpgrade(UPGRADE_RANGE_HORIZON,UpgradeRarity::LEGENDARY));
    fire(.125f);
    assert(far.health < 500);

    InitLasers();
    const float beforeCycle = front.health;
    fire(.115f);
    assert(Near(front.health,beforeCycle));
    assert(ApplyRunUpgrade(15,UpgradeRarity::RARE)); // Rapid Cycle
    InitLasers();
    fire(.115f);
    assert(front.health < beforeCycle);

    assert(ApplyRunUpgrade(id(Kind::Phase),UpgradeRarity::COMMON));
    assert(activate(slotFor(Kind::Phase)));
    const float beforePhase = front.health;
    fire(.125f * phaseFireRateScale());
    assert(Near(front.health,beforePhase));

    for (auto& enemy : enemies) enemy = {};
    reset(false);
    InitRunModifiers();
    InitLasers();
    enemiesOn = savedEnemies;
    asteroidsOn = savedAsteroids;
}

static void CheckParticlePool() {
    // Exercise the same word boundaries and allocator policies as both effects systems.
    ParticlePool<int,64> pool;
    assert(pool.empty());
    int* slots[64];
    for (int i=0; i<64; ++i) {
        slots[i] = pool.acquire(true);
        assert(slots[i]);
        *slots[i] = i;
    }
    assert(!pool.acquire() && !pool.acquire(true));
    int visited = 0;
    pool.forEach([&](int& value) {
        assert(value == visited);
        ++visited;
        if (value==0 || value==31 || value==32 || value==63) pool.retire(value);
    });
    assert(visited==64);
    assert(pool.acquire(true)==slots[0]);
    pool.retire(*slots[0]);
    assert(pool.acquire(true)==slots[31]); // Continue the exhaust ring past the earlier hole.
    assert(pool.acquire()==slots[0]);      // Debris reuses the first available slot.
    assert(pool.acquire(true)==slots[32]);
    assert(pool.acquire(true)==slots[63]);
    assert(!pool.acquire(true));
    pool.forEach([&](int& value) { pool.retire(value); });
    assert(pool.empty());
    assert(pool.acquire(true)==slots[0]);
    pool.clear();
    assert(pool.empty() && pool.acquire(true)==slots[0]);
}

static void CheckAsteroidOutlineIntersection() {
    shipStyle = ShipStyle::Steampunk;
    AsteroidArt& art = fracturedArt[0];
    art.texture.id = 1;
    Asteroid first{};
    first.size = SMALL;
    first.radius = art.spriteRadius;
    first.position = {100.0f, 100.0f};
    Asteroid second = first;
    second.position.y += 20.0f;

    const WorldOutline a = GetWorldOutline(first, art);
    const WorldOutline b = GetWorldOutline(second, art);
    assert(!CheckCollisionPointPoly(a[0], b.data(), art.pointCount));
    assert(!CheckCollisionPointPoly(b[0], a.data(), art.pointCount));
    assert(AsteroidsOverlap(first, second));

    second.position.y += 30.0f;
    assert(!AsteroidsOverlap(first, second));
    art.texture = {};
}

static void CheckFracturedContactAtWrapSeam() {
    shipStyle = ShipStyle::Modern;
    // Give the medium outline a texture ID without creating a graphics context.
    fracturedArt[1].texture.id = 1;
    for (Asteroid& asteroid : asteroids) asteroid = {};
    Asteroid& rock = asteroids[0];
    rock.active = true;
    rock.size = MEDIUM;
    rock.radius = fracturedArt[1].spriteRadius;
    rock.health = 100.0f;
    rock.position = {float(gameWidth) - 10.0f, 100.0f};
    player.SetStarshipType(campaign::quickDraft.id);
    player.direction = 0;
    const float nose = flight::hull::reach(player.pose(), {0,-1});
    player.position = {18.0f, 108.0f + nose}; // Nose in the transparent notch.
    player.travelVelocity = {-100.0f, 0.0f};
    player.velocity = {};
    player.damageCooldown = 1.0f;
    player.ship.meleeDamageMultiplier = 0.0f;
    CheckAsteroidPlayerCollisions(0.016f);
    assert(!rock.touchingPlayer && Near(player.velocity.x, 0.0f));

    player.position.x = 1.0f; // Cross the seam and touch the left wall of the notch.
    const Vector2 before = ContactOffset(rock.position, player.position);
    CheckAsteroidPlayerCollisions(0.016f);
    assert(rock.touchingPlayer && player.velocity.x > 0.0f);
    const Vector2 after = ContactOffset(rock.position, player.position);
    assert(Vector2Length(after) > Vector2Length(before));
    auto wrapped = player.pose();
    wrapped.centre = Vector2Add(rock.position, after);
    assert(!RockShape(rock).overlaps(wrapped));
    assert(Vector2Length(after) < rock.radius + nose);
    fracturedArt[1].texture = {};
}

static void CheckAsteroidSpriteContacts() {
    shipStyle = ShipStyle::Modern;
    const bool wasOn = enemiesOn, rocksOn = asteroidsOn;
    enemiesOn = false;
    asteroidsOn = true;
    for (auto& asteroid : asteroids) asteroid = {};
    for (auto& enemy : enemies) enemy = {};
    InitLasers();
    // A horizontal bolt fits through the notch. A vertical bolt at the
    // same point clips the upper edge even with its centre in empty space.
    Asteroid& rock = asteroids[0];
    fracturedArt[1].texture.id = 1;
    rock.active = true;
    rock.size = MEDIUM;
    rock.radius = fracturedArt[1].spriteRadius;
    rock.position = {100,100};
    rock.health = 100;
    activeLasers.emplace_back(Vector2{121,111}, Vector2{1,0}, 200, Vector2{1,6}, 7, 300);
    activeLasers.emplace_back(Vector2{121,111}, Vector2{0,-1}, 200, Vector2{1,22}, 7, 300, true);
    CheckLaserCollisions();
    assert(rock.health == 93 && activeLasers.size() == 1 && !activeLasers.front().fromEnemy);
    activeLasers.clear();

    // Both ends of the sweep miss. The closer, rotated rock is stored last.
    auto& closer = asteroids[1];
    closer = rock;
    closer.position = {45,100};
    closer.rotation = 90;
    activeLasers.emplace_back(Vector2{0,100}, Vector2{1,0}, 800, Vector2{2,8}, 5, 300);
    activeLasers.front().Update(.2f);
    float earlier = .01f;
    assert(NearestRock(activeLasers.front(), earlier) == -1 && earlier == .01f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && closer.health == 88 && rock.health == 93);
    closer = {};
    fracturedArt[1].texture = {};

    // An enemy's narrow nose leaves the forward corners of its sprite clear.
    const bool wasAsteroids = asteroidsMode;
    enemiesOn = true;
    asteroidsMode = false;
    auto& enemy = enemies[0];
    enemy.active = true;
    enemy.ship = *GetShipForType(campaign::quickDraft.id);
    enemy.radius = enemy.pose().radius();
    enemy.position = {100,100};
    enemy.direction = 0;
    enemy.collisionDamageCooldown = rock.collisionDamageCooldown = 1;
    fracturedArt[0].texture.id = 1;
    rock.size = SMALL;
    rock.radius = 6;
    rock.velocity = {100,0};
    rock.position = {117,82};
    CheckAsteroidEnemyCollisions(.01f);
    assert(rock.velocity.x == 100 && rock.velocity.y == 0);
    rock.position = {100,70};
    rock.velocity = {0,100};
    const float hullBeforeContact = enemy.health;
    CheckAsteroidEnemyCollisions(.01f);
    assert(rock.velocity.y < 100 && enemy.contactRecoil.y > 0);
    assert(enemy.health == hullBeforeContact);
    const float recoil = enemy.contactRecoil.y;
    enemy.position = {100,100};
    rock.position = {100,70};
    rock.velocity = {0,100};
    rock.collisionDamageCooldown = enemy.collisionDamageCooldown = 0;
    CheckAsteroidEnemyCollisions(.01f);
    assert(enemy.health == hullBeforeContact && Near(enemy.contactRecoil.y,recoil));
    enemy = {};
    rock = {};
    fracturedArt[0].texture = {};
    enemiesOn = wasOn;
    asteroidsOn = rocksOn;
    asteroidsMode = wasAsteroids;
}

static void CheckRiftAsteroidImpactLimit() {
    const auto oldPlayer = player;
    const auto oldMods = runMods;
    const auto oldDeathCause = game.deathCause;
    const auto oldRock = asteroids[0];
    const bool oldAsteroidsMode = asteroidsMode;
    const bool oldChallenge = wingLeaderChallenge;
    asteroidsMode = wingLeaderChallenge = false;
    player.SetStarshipType(campaign::kestrel.id);
    player.ship.meleeDamageMultiplier = 0;
    player.ship.playerCollisionDamageReduction = 0;
    player.direction = 0;

    auto impact = [](float closing, float hull, float maxHull, float meleeMult, float armourMult) {
        auto& rock = asteroids[0];
        rock = {};
        rock.active = true;
        rock.size = LARGE;
        rock.radius = 60;
        rock.health = 200;
        rock.position = {300,400};
        rock.velocity = {closing,0};
        player.position = {340,400};
        player.velocity = player.travelVelocity = {};
        player.life = hull;
        player.maxHealth = maxHull;
        player.damageCooldown = 0;
        runMods = {};
        runMods.meleeDamageTakenMult = meleeMult;
        runMods.allDamageTakenMult = armourMult;
        CheckAsteroidPlayerCollisions(.01f);
        return player.life;
    };

    assert(Near(impact(350,100,100,1,1),5));
    assert(Near(impact(350,100,100,1.3f,1),5));
    assert(impact(350,80,100,1,1) <= 0);
    // Replay the reported impact with the new size damage and the logged armour.
    assert(Near(impact(273.421f,92.4279f,110,1,.93f*.93f),6.31997f));

    assert(static_cast<int>(LARGE) == 4 && Near(RockDamage(asteroids[0],300),150));
    asteroids[0] = oldRock;
    asteroidsMode = oldAsteroidsMode;
    wingLeaderChallenge = oldChallenge;
    player = oldPlayer;
    runMods = oldMods;
    game.deathCause = oldDeathCause;
}

static void CheckSharedCombat() {
    const bool muted=audioMuted, rocks=asteroidsOn, fleet=enemiesOn, mode=asteroidsMode;
    audioMuted=true;
    shipStyle=ShipStyle::Modern;
    InitShips();
    InitLasers();
    player.position={400,400};
    player.direction=37;
    // Exercise both Arcade launch paths against the same world-space mount
    // transform the campaign uses. Rivet Sickle only fires through upgrades.
    for (bool field : {false,true}) {
        asteroidsMode=field;
        // A shot outside the zoomed view stays live until it leaves the arena.
        activeLasers.emplace_back(Vector2{1580,1050},Vector2{1,0},1000,Vector2{2,10},5,800);
        UpdateLasers(.3f);
        assert(activeLasers.size()==1 && Near(activeLasers.front().position.x,1880));
        assert(flight::arena.visible(activeLasers.front().position,0));
        assert(!activeLasers.front().IsOffScreen());
        UpdateLasers(.06f);
        assert(activeLasers.front().IsOffScreen());
        UpdateLasers(.01f);
        assert(activeLasers.empty());

        for (int id=0; id<MAX_SHIPS; ++id) {
            player.SetStarshipType(id);
            const auto& ship=player.ship;
            const auto& model = flight::hull::layout(id);
            const flight::hull::Pose expected(model, model.combatScale,
                                              player.position, flight::forward(player.direction));
            assert(ship.type==id && Near(player.radius,expected.radius()));
            Enemy sameHull{};
            sameHull.ship = ship;
            sameHull.position = player.position;
            sameHull.direction = player.direction;
            for (auto tier : {EnemyTier::GRUNT, EnemyTier::WING_LEADER, EnemyTier::ADMIRAL}) {
                sameHull.tier = tier;
                assert(Near(sameHull.pose().scale, player.pose().scale));
                assert(Near(sameHull.pose().radius(), player.radius));
            }
            float timer=1;
            ship.TryAutoFire(timer,.1f,player.pose(),ship.shotSpeed,ship.damage,ship.laserRange);
            assert(int(activeLasers.size())==(id==7 ? 0 : expected.guns()));
            for (int i=0; i<int(activeLasers.size()); ++i) {
                const auto& bolt=activeLasers[i];
                assert(Vector2Distance(bolt.position,expected.muzzle(i))<.001f);
                assert(Vector2Equals(bolt.previousPosition,bolt.position));
                assert(Vector2Equals(bolt.direction,expected.shot(i,expected.forward)));
            }
            InitLasers();
        }
    }
    // The port barrel is on the diagonally opposite copy at this corner.
    player.direction=0;
    player.position={5,4};
    player.SetStarshipType(0);
    FireVolley(player.pose(),{1,0},500,{1,3},4,300);
    assert(Near(activeLasers[0].position.x,gameWidth-5.3125f));
    assert(Near(activeLasers[0].position.y,gameHeight-6.3125f));
    assert(Vector2Equals(activeLasers[0].previousPosition,activeLasers[0].position));
    InitLasers();

    enemiesOn=true;
    asteroidsMode=asteroidsOn=false;
    for (auto& e : enemies) e={};
    for (auto& rock : asteroids) rock={};
    player.position={300,300};
    player.life=100;
    player.damageCooldown=1;
    // A shot through transparent padding survives, a wing hit is consumed.
    for (float y : {9.5f,22.5f})
        activeLasers.emplace_back(player.pose().world(-.25f,y),Vector2{1,0},200,Vector2{1,4},1,200,true);
    CheckLaserCollisions();
    assert(activeLasers.size()==1 && activeLasers[0].position.y<300);
    InitLasers();

    // A turning fighter commits its aim before its final movement.
    auto& e=enemies[0];
    e.active=true;
    e.ship=XWingShip;
    e.radius=e.pose().radius();
    e.health=100;
    ArcadePilot(&e).fire(85,false);
    e.direction=12;
    e.position={180,400};
    ReleaseVolleys(e);
    assert(activeLasers.size()==2);
    for (int i=0; i<2; ++i) {
        assert(Vector2Distance(activeLasers[i].position,e.pose().muzzle(i))<.001f);
        assert(Vector2Equals(activeLasers[i].direction,flight::forward(85)));
    }
    InitLasers();
    // A single long step crosses both a rock and a fighter, in either order.
    asteroidsOn=true;
    auto& rock=asteroids[0];
    rock.active=true;
    rock.size=SMALL;
    rock.radius=14;
    rock.health=100;
    for (float x : {250.f,100.f}) {
        rock.position={x,400};
        activeLasers.emplace_back(Vector2{40,400},Vector2{1,0},1000,Vector2{1,4},5,400);
        UpdateLasers(.3f);
        CheckLaserCollisions();
        assert(activeLasers.empty() && Near(e.health,95) && Near(rock.health,x>180 ? 100 : 95));
    }
    rock={};
    e={};
    player.damageCooldown=0;
    asteroidsMode=mode;
    asteroidsOn=rocks;
    enemiesOn=fleet;
    audioMuted=muted;
}

static void CheckFurnaceGameplay() {
    for (Enemy& enemy : enemies) enemy = {};
    InitShips();
    enemyFleet = empire;
    // Ordinary fighters start beyond their announced border, even when
    // the player is close to that edge. The finale is the centre exception.
    for (bool left : {true,false}) {
        BeginPendingSpawn(false);
        pendingSpawn.spawnLeft = left;
        const float y = pendingSpawn.spawnY;
        CompletePendingSpawn();
        const auto& fighter = enemies[0];
        assert(fighter.active && fighter.enteringScreen && !fighter.wraps());
        assert(Near(fighter.position.y,y));
        const auto screen = GetWorldToScreen2D(fighter.position,flight::arena.camera());
        assert(left ? screen.x < 0 : screen.x > screenWidth);
        enemies[0] = {};
    }
    BeginDeathStarPendingSpawn();
    assert(pendingSpawn.spawnAtArenaCenter && Near(pendingSpawn.spawnY, gameHeight * 0.5f));
    CompletePendingSpawn();
    Enemy& boss = enemies[0];
    assert(boss.active && boss.tier == EnemyTier::DEATH_STAR && boss.ship.name == "Furnace");
    assert(Near(boss.position.x, gameWidth * 0.5f) && Near(boss.position.y, gameHeight * 0.5f));
    assert(Near(boss.health, 2200.0f) && boss.ship.damage == 24 && Near(boss.ship.shotCooldown, 2.8f));
    UpdateBossStationAI(&boss, 0.016f, 950.0f, 0.0f);
    assert(fabsf(boss.position.y - gameHeight * 0.5f) <= 6.0f);

    const auto previousStyle = shipStyle;
    const auto previousExposedTexture = furnaceExposed;
    const bool muted = audioMuted;
    shipStyle = ShipStyle::Modern;
    furnaceExposed.id = 1;
    audioMuted = true;
    InitLasers();
    boss.telegraphTimer = 0;
    boss.furnaceOpeningFires = false;
    boss.timeSinceLastShot = boss.ship.shotCooldown;

    constexpr float step = 1.f / 120.f;
    const float originalPeriod = STATION_TELEGRAPH_DURATION + boss.ship.shotCooldown;
    int openingCount = 0, volleyCount = 0;
    float previousOpening = 0;
    for (int frame = 0; frame * step < 3.75f * originalPeriod; ++frame) {
        const bool wasOpen = boss.telegraphTimer > 0;
        boss.volleyCount = 0;
        UpdateEnemyTelegraph(&boss, step);
        UpdateBossStationAI(&boss, step, 100, 0);
        ReleaseVolleys(boss);

        if (!wasOpen && boss.telegraphTimer > 0) {
            assert(Near(boss.telegraphTimer, 2.f));
            const float now = frame * step;
            if (openingCount) assert(fabsf(now - previousOpening - originalPeriod) < 1.5f * step);
            previousOpening = now;
            ++openingCount;
        }
        if (boss.telegraphTimer > 0) assert(boss.exposed());
        const bool shouldFire = wasOpen && boss.telegraphTimer == 0 && openingCount % 2 == 1;
        assert(activeLasers.size() == (shouldFire ? std::size(STATION_VOLLEY_OFFSETS) * 3 : 0));
        if (shouldFire) {
            ++volleyCount;
            DestroyEnemyLasers();
        }
    }
    assert(openingCount == 4 && volleyCount == 2);
    audioMuted = muted;
    furnaceExposed = previousExposedTexture;
    shipStyle = previousStyle;
}

// Exercise the real ship registry used by the hangar, map and in-flight sprites.
static void CheckCampaignRoster() {
    InitShips();
    assert(GetShipForType(7) == &ShlasherShip && GetShipForType(8) == &FalconShip);
    const char* outcasts[] = {"Magpie", "Shrike", "Jackdaw", "Rook"};
    static_assert(std::size(outcasts) == campaign::craftCountFor(campaign::Faction::Outcasts));
    for (int index = 0; index < int(std::size(outcasts)); ++index) {
        const auto& craft = campaign::craftFor(campaign::Faction::Outcasts,index);
        assert(craft.id >= 0 && craft.id < MAX_SHIPS && GetShipForType(craft.id));
        const auto& ship = campaign::shipFor(craft);
        assert(ship.name == outcasts[index]);
        assert(ship.allegiance == ShipAllegiance::OUTCASTS && ship.type == craft.id);
        assert(ship.damage == craft.stats.power && Near(ship.speed, craft.stats.speed));
    }
    for (int i=0; i<campaign::playableFactionCount; ++i) {
        campaign::Profile profile;
        profile.faction = static_cast<campaign::Faction>(i);
        const auto& style = campaign::styleFor(profile.faction);
        for (bool swapped : {false, true}) {
            profile.chooseStarter(swapped);
            const auto initial = campaign::squadron(profile.faction,swapped);
            campaign::Flight flight;
            assert(profile.launch(flight,profile.home,1,73));
            assert(&campaign::styleFor(flight.factionId()) == &style);
            assert(&profile.leadCraft()==&initial.lead && &flight.leadCraft()==&initial.lead);
            assert(flight.wings.size()==1 && flight.wings.front().pilotId==0);
            assert(&campaign::craftFor(profile.faction,flight.wings.front().craft)==&initial.wing);
        }
        for (int index = 0; index < campaign::craftCountFor(profile.faction); ++index) {
            const auto& craft = campaign::craftFor(profile.faction,index);
            assert(GetShipForType(craft.id));
            const auto& ship = campaign::shipFor(craft);
            assert(!ship.name.empty() && ship.damage == craft.stats.power);
            assert(Near(ship.speed,craft.stats.speed) && Near(ship.boost,craft.stats.boost));
            assert(ship.flipOnControl==(craft.id==campaign::quickDraft.id));
            assert(Near(ship.maxBoost, craft.stats.capacity));
            assert(Near(ship.shotSpeed, craft.stats.shotSpeed));
            assert(Near(ship.shotCooldown, craft.stats.cooldown));
            assert(Near(ship.laserRange, craft.stats.range));
        }
        // Trace a new hire from the roster to the active flight and back.
        profile.credits = 700;
        profile.scrap = campaign::craftFor(profile.faction,2).scrapPrice;
        assert(profile.buyShip(2,2) && profile.recruit(2));
        assert(profile.assign(2,2));
        campaign::Flight sortie;
        assert(profile.launch(sortie,profile.home,1,73));
        assert(sortie.wings.size()==2);
        const auto& recruit=sortie.wings.back();
        assert(recruit.berth==2 && recruit.pilotId==2 && recruit.craft==2);
        assert(recruit.ship.hp==campaign::craftFor(profile.faction,2).hull+20);
        sortie.extracted = true;
        profile.settle(sortie);
        assert(profile.pilots[2].wins==1 && profile.pilots[0].wins==1 && profile.pilots[1].wins==0);
    }
}

static void CheckFleetMenus() {
    using namespace campaign;
    using Result = FleetMenu::Result;
    const bool wasMuted=audioMuted;
    audioMuted=true; // No audio device in the headless test.
    Profile p;
    FleetMenu menu;
    auto move = [&](int delta) { return menu.update(p,delta,false,false,false,{},.016f); };
    auto enter = [&] { return menu.update(p,0,true,false,false,{},.016f); };
    auto back = [&] { return menu.update(p,0,false,true,false,{},.016f); };
    auto click = [&](float x,float y) { return menu.update(p,0,false,false,true,{x,y},.016f); };
    auto preview = [&] {
        Profile copy=p;
        menu.preview(copy);
        return copy;
    };
    menu.open(p,false);
    // The 3D berth signs and pads use the same virtual coordinates as the HUD.
    click(938,106); // Adjacent berth 02 sign from the lead ship.
    for (int i=0;i<60;++i) move(0);
    assert(Near(menu.bayFocus(),1) && !menu.shopping());
    click(1300,402); // Empty pad 03 to the right of berth 02.
    for (int i=0;i<60;++i) move(0);
    assert(Near(menu.bayFocus(),2) && !menu.shopping());
    click(720,512); // Inspect the selected empty pad.
    assert(menu.shopping() && preview().berths[2].craft==2);
    assert(back()==Result::None && p.berths[2].craft==vacant);
    menu.open(p,false);
    assert(enter()==Result::None && menu.upgrading());
    assert(back()==Result::None && !menu.upgrading());
    move(1);
    assert(enter()==Result::None && p.leadBerth()==0 && menu.choosingRole());
    move(-1); // Wrap from Wing to Miner, then cancel.
    assert(back()==Result::None && !menu.choosingRole() && p.berths[1].role==Role::Wing);
    move(-1);
    move(-1); // Wrap from the commander to the last berth.
    assert(enter()==Result::None && !menu.shopping());
    p.researchTiers[branchOf(Tech::Drills)]=2; // Unlock the expansion berth.
    assert(enter()==Result::None && menu.shopping());
    assert(preview().berths[3].craft==2 && p.berths[3].craft==vacant);
    move(1);
    assert(preview().berths[3].craft==0 && p.berths[3].craft==vacant);
    assert(back()==Result::None && !menu.shopping());
    // The small + opens the correct berth directly. Browsing never spends resources.
    const int price=craftFor(p.faction,2).scrapPrice;
    p.credits=400;
    p.scrap=price;
    assert(click(771,746)==Result::None && menu.shopping());
    assert(preview().berths[2].craft==2 && p.berths[2].craft==vacant);
    assert(back()==Result::None && !menu.shopping() && p.credits==400 && p.scrap==price);
    move(1);
    click(624+64*2,754);
    assert(!menu.shopping());
    click(720,695);
    assert(menu.shopping() && preview().berths[2].craft==2);
    p.scrap=price-1;
    assert(enter()==Result::None && menu.shopping() && p.credits==400 && p.scrap==price-1);
    p.scrap=price;
    assert(click(720,740)==Result::Changed && !menu.shopping());
    assert(!p.credits && !p.scrap && p.berths[2].craft==2 && p.berths[2].pilot==vacant);
    assert(enter()==Result::None && menu.choosingRole()); // Still focused on the purchase.
    move(-1); // Escort to Wing, returning the starter ship to Escort.
    assert(enter()==Result::Changed && !menu.choosingRole());
    assert(p.berths[2].role==Role::Wing && p.berths[1].role==Role::Escort);
    const auto roleButton = hangar::changeRole;
    assert(click(roleButton.x+roleButton.width/2,roleButton.y+roleButton.height/2)==Result::None && menu.choosingRole());
    click(824,635); // Preview Miner. It only takes effect after confirmation.
    assert(p.berths[2].role==Role::Wing && click(720,740)==Result::Changed);
    assert(p.berths[2].role==Role::Miner && !menu.choosingRole());
    assert(enter()==Result::None && enter()==Result::None && !menu.choosingRole());
    assert(back()==Result::BackToBridge);

    menu.open(p,true);
    assert(menu.inBarracks() && menu.portrait()==1);
    assert(enter()==Result::None && !p.pilots[1].hired); // Insufficient funds.
    p.credits=150;
    assert(enter()==Result::Changed && p.credits==0 && p.pilotBerth(1)==vacant);
    assert(p.berths[2].pilot==vacant && p.berths[1].pilot==0);
    enter(); // Choose ship should prefer an uncrewed hull.
    assert(enter()==Result::Changed && p.pilotBerth(1)==2 && p.pilotBerth(0)==1);
    enter();
    move(-1);
    assert(enter()==Result::Changed && p.pilotBerth(1)==1 && p.pilotBerth(0)==2);
    enter();
    move(-1);
    assert(enter()==Result::None && p.leadBerth()==0 && p.pilotBerth(1)==1);
    move(1);
    assert(enter()==Result::Changed && menu.inBarracks() && p.pilotBerth(1)==vacant);
    Flight flight;
    assert(p.launch(flight,p.home,0,73));
    assert(p.berths[1].role==Role::Escort && p.berths[1].pilot==vacant);
    assert(flight.liveWings()==1 && flight.wings[0].berth==2 && flight.wings[0].pilotId==0);
    assert(flight.wings[0].role==Role::Miner);
    audioMuted=wasMuted;
}

static void CheckArcadeBombs() {
    InitShips();
    for (auto& e : enemies) e = {};
    const bool muted = audioMuted, enabled = enemiesOn;
    audioMuted = enemiesOn = true;
    runMods = {};
    runMods.blastTakenMult = .5f;
    runMods.blastDamageMult = 2;
    runMods.pickupShield = 5;
    player.ship = XWingShip;
    player.position = {300,400};
    player.travelVelocity = {180,0};
    player.radius = 20;
    player.life = 100;
    player.damageCooldown = 0;
    InitBombs();
    const Vector2 drop{400,400};
    assert(!GetBombAmmo() && !GetBombCapacity());
    for (int i=0;i<MAX_SHIPS;++i) {
        const bool armed = i==campaign::boilerLance.id || i==campaign::cinderHauler.id || i==campaign::rook.id;
        const int test = SpawnEnemyAt(FighterChoice(GetShipForType(i),EnemyTier::RARE),
                                      EnemyPlaystyle::PURSUE,drop,90,1);
        assert(test>=0 && enemies[test].bombs.ammo==(armed ? 2 : 0));
        enemies[test].active=false;
    }
    const auto bomber = FighterChoice(&YWingShip,EnemyTier::RARE);
    const int slot = SpawnEnemyAt(bomber,EnemyPlaystyle::PURSUE,drop,90,1);
    assert(slot >= 0);
    auto& enemy = enemies[slot];
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 2); // Still entering the arena.
    enemy.enteringScreen = false;
    enemy.position.x = -5;
    player.position.x = -105;
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 2); // A contact pushed it outside the arena.
    enemy.position = drop;
    player.position.x = drop.x - 100;
    player.travelVelocity.x = -180;
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 2); // The player is flying away.
    player.travelVelocity.x = 180;
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 1 && !GetBombAmmo() && !GetBombCapacity());

    // The charge survives slot reuse. The new pilot takes same-side damage
    // without inheriting the player's blast upgrades or shield.
    enemy.active = false;
    const auto fighter = FighterChoice(&TieFighterShip,EnemyTier::ELITE);
    const int next = SpawnEnemyAt(fighter,EnemyPlaystyle::STALKER,drop,90,1);
    assert(next == slot && !enemy.bombs.ammo && Near(enemy.bombs.cooldown,0));
    enemy.enteringScreen = false;
    player.position = drop;
    UpdateBombs(.23f);
    assert(Near(player.life,100));
    player.damageCooldown = impactGraceSeconds;
    UpdateBombs(.02f);
    assert(Near(player.life,85) && Near(runMods.pickupShield,0));
    assert(Near(player.damageCooldown,impactGraceSeconds));
    assert(game.deathCause.empty());
    assert(enemy.active && Near(enemy.health,fighter.health-bomb::selfDamage) && enemy.hitFlashTimer>0);

    player.position.x -= 100;
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 0);
    // A second bomber can kill the unarmed fighter with friendly fire.
    const int second = SpawnEnemyAt(bomber,EnemyPlaystyle::PURSUE,drop,90,1);
    auto& attacker = enemies[second];
    attacker.enteringScreen=false;
    attacker.health=100;
    UpdateBombs(.01f);
    assert(attacker.bombs.ammo == 1);
    const auto score = currentRun.score, destroyed = totalShipsDestroyed;
    player.position = drop;
    UpdateBombs(.25f);
    assert(Near(player.life,65)); // Each blast can damage the hull.
    assert(!enemy.active && currentRun.score==score && totalShipsDestroyed==destroyed);
    // No third bomb, even with a clear shot after multiple cooldowns.
    player.position.x -= 100;
    UpdateBombs(bomb::fuse);
    assert(!attacker.bombs.ammo);
    player.position.x -= 400;
    UpdateBombs(bomb::fuse);
    const float hullAfterTwo = attacker.health;
    player.position.x = drop.x-100;
    UpdateBombs(bomb::fuse);
    assert(!attacker.bombs.ammo && attacker.health==hullAfterTwo);
    attacker.active=false;
    const int replacement = SpawnEnemyAt(bomber,EnemyPlaystyle::PURSUE,drop,90,1);
    assert(replacement == slot);
    enemy.enteringScreen = false;
    UpdateBombs(.01f);
    assert(enemy.bombs.ammo == 1);
    const float hullBeforeReset = player.life;
    InitBombs(); // A new run must not inherit that armed charge.
    player.damageCooldown = 0;
    player.position = drop;
    UpdateBombs(bomb::fuse);
    assert(Near(player.life,hullBeforeReset));

    // A bomb that finishes the run owns the debrief even if another hit lands this frame.
    enemy.bombs.cooldown = 0;
    player.position.x = drop.x - 100;
    UpdateBombs(.01f);
    assert(!enemy.bombs.ammo);
    player.life = 10;
    player.position = drop;
    UpdateBombs(.25f);
    assert(player.life <= 0 && game.deathCause == "Boiler Lance bomb");
    ApplyLoggedDamage("enemy_laser", "Black Draft", 10, 10);
    assert(game.deathCause == "Boiler Lance bomb");
    game.deathCause.clear();
    player.life = 85;
    runMods = {};
    audioMuted = muted;
    enemiesOn = enabled;
}

static void CheckBossAttribution() {
    InitRunHistory();
    audioMuted = enemiesOn = true;
    game.gameOver = game.victory = game.endlessMode = asteroidsMode = asteroidsOn = wingLeaderChallenge = false;
    auto start = [] {
        ResetRiftBossHistory();
        for (auto& enemy : enemies) enemy = {};
        InitLasers();
        InitRunModifiers();
        riftGear::reset(false);
        player.SetStarshipType(campaign::kestrel.id);
        player.InitPlayer();
        player.position = {300,400};
        player.life = 1;
        InitBombs();
        game.deathCause.clear();
    };
    auto finish = []() -> const RiftBossHistory& {
        RecordRiftRunHistory(0, 15, 1, 0, 55, 0, false);
        return GetRiftRunHistoryEntry(0)->bossHistory;
    };
    auto spawn = [](const Ship& hull, EnemyTier tier, const CommandShip* refit = nullptr) -> Enemy& {
        const int slot = SpawnEnemyAt({&hull, tier, 300, 0, refit}, EnemyPlaystyle::PURSUE,
                                      {400,400}, 90, 1);
        assert(slot >= 0);
        enemies[slot].enteringScreen = false;
        return enemies[slot];
    };
    for (bool bossFired : {false, true}) {
        start();
        auto& boss = spawn(ShipTwoShip, EnemyTier::WING_LEADER, &dispatch);
        auto& escort = spawn(ShipTwoShip, EnemyTier::ELITE);
        auto& shooter = bossFired ? boss : escort;
        activeLasers.emplace_back(Vector2{200,400}, Vector2{1,0}, 1000, Vector2{2,8},
                                  50, 300, true, shooter.ship.name.c_str());
        activeLasers.back().sourceSpawnId = shooter.spawnId;
        UpdateLasers(.15f);
        CheckLaserCollisions();
        assert(player.life <= 0);
        ApplyLoggedDamage("ship_collision", "Dispatch", 50, 50, 0, {}, boss.spawnId);
        const auto& loss = finish();
        assert(loss.causeOfDeath == "Dispatch laser fire" && loss.bossDuringDeath == "Dispatch");
        assert(loss.killerBoss == (bossFired ? "Dispatch" : ""));
        assert(loss.bosses.size() == 1 && loss.bosses[0].encountered == 1);
        assert(loss.bosses[0].pilot == "Ian Bell");
    }

    start();
    auto& bomber = spawn(*empire.admiral.hull, EnemyTier::ADMIRAL, &empire.admiral);
    player.travelVelocity = {180,0};
    UpdateBombs(.01f);
    assert(bomber.bombs.ammo == 2);
    DamageEnemyWithBomb(bomber, 500, false);
    auto& replacement = spawn(TieFighterShip, EnemyTier::GRUNT);
    assert(&replacement == &bomber);
    player.position = {400,400};
    UpdateBombs(.25f);
    const auto& late = finish();
    assert(late.bosses.size() == 1 && late.bosses[0].defeated == 1);
    assert(late.killerBoss == "Iron Edict" && late.bossDuringDeath.empty());
    assert(game.deathCause == "Iron Edict bomb" && late.causeOfDeath == game.deathCause);

    start();
    auto& captain = spawn(FalconShip, EnemyTier::FALCON);
    DestroyEnemyFromAsteroid(captain);
    spawn(DeathStarShip, EnemyTier::DEATH_STAR);
    ApplyLoggedDamage("asteroid_collision", "Large asteroid", 10, 10);
    const auto& rock = finish();
    assert(rock.bosses.size() == 2 && rock.bosses[0].destroyedByOther == 1 && !rock.bosses[0].defeated);
    assert(rock.killerBoss.empty() && rock.causeOfDeath == "Large asteroid" && rock.bossDuringDeath == "Furnace");

    start();
    auto& rammer = spawn(XWingShip, EnemyTier::WING_LEADER);
    rammer.position = {316,400};
    rammer.direction = 270;
    rammer.health = 1;
    player.direction = 90;
    player.travelVelocity = {300,0};
    player.damageCooldown = 0;
    CheckEnemyPlayerCollisions();
    const auto& ram = finish();
    assert(player.life <= 0 && !rammer.active && ram.bosses[0].defeated == 1);
    assert(ram.killerBoss == "Cinder Kestrel" && ram.causeOfDeath == "Collision with Cinder Kestrel");
}

static void CheckFormationEntry(ShipAllegiance rival, bool left, EnemyTier tier, int count, float hp, float entry) {
    const auto& boss = enemies[0];
    const float inward = left ? 1.f : -1.f;
    assert(CountActiveEnemies() == count && boss.tier == tier);
    assert(Near(boss.health,hp) && Near(boss.maxHealth,hp));
    assert(boss.bombs.ammo == (tier == EnemyTier::ADMIRAL ? 3 : 0));
    assert(Near(boss.direction, left ? 90.f : 270.f));
    float previousDepth = 0, previousSpan = 0;
    for (int i = 1; i < count; i += 2) {
        const auto a = enemies[i].position, b = enemies[i+1].position;
        const float depth = (boss.position.x-a.x)*inward;
        const float span = fabsf(a.y-b.y);
        assert(Near(a.x,b.x) && Near(a.y+b.y,2*boss.position.y));
        assert(depth > previousDepth && span > previousSpan);
        previousDepth = depth;
        previousSpan = span;
    }
    for (int i = 0; i < count; ++i) {
        const auto& enemy = enemies[i];
        assert(enemy.active && enemy.enteringScreen && Near(enemy.formationTime,entry));
        assert(left ? enemy.position.x < 0 : enemy.position.x > gameWidth);
        assert(enemy.ship.allegiance == rival && enemy.healthDrop > 0);
        if (i) assert(enemy.bombs.ammo == 0);
        if (i) assert(enemy.tier == EnemyTier::GRUNT &&
                      enemy.ship.type == enemyFleet.grunt->type);
    }

    // Even the rear pair clears the edge before the group breaks formation.
    for (float t = .125f; t < entry; t += .125f) EnemyUpdateLoop(.125f);
    for (int i = 0; i < count; ++i) {
        const auto& ship = enemies[i];
        assert(!ship.enteringScreen && Near(ship.formationTime,.125f));
        assert(ship.position.x > ship.radius && ship.position.x < gameWidth-ship.radius);
        assert(Near(ship.direction,boss.direction) && Near(ship.velocity.x,boss.velocity.x));
    }
    campaign::vex::update(.01f);
    assert(!campaign::vex::status().deployed);
    EnemyUpdateLoop(.125f);
    for (int i = 0; i < count; ++i) assert(enemies[i].formationTime <= 0);
}

static void CheckWingLeader(bool left) {
    auto& leader = enemies[0];
    const auto* captain = GetRiftEncounterStatus().captain;
    const auto faction = enemyFleet.grunt->allegiance;
    if (faction == ShipAllegiance::REBELLION) {
        assert(captain == &ianBell || captain == &nellSayer);
        const bool isNell = captain == &nellSayer;
        assert(leader.ship.name == (isNell ? "Lifeline" : "Dispatch"));
        assert(leader.ship.type == (isNell ? campaign::lifelineId : campaign::quickDraft.id));
        assert(leader.playstyle == (isNell ? EnemyPlaystyle::PURSUE : EnemyPlaystyle::FIRING_RUN));
    } else {
        const bool foundry = faction == ShipAllegiance::EMPIRE;
        const auto* first = foundry ? &captainKrail : &captainMox;
        const auto* second = foundry ? &captainHarker : &captainDace;
        assert(captain == first || captain == second);
        if (captain == first) {
            assert(leader.ship.name == (foundry ? "Black Warrant" : "Loose Change"));
            assert(leader.ship.type == (foundry ? campaign::blackDraft.id : campaign::magpie.id));
        } else {
            assert(leader.ship.name == (foundry ? "Furnace Door" : "Short Count"));
            assert(leader.ship.type == (foundry ? campaign::cinderHauler.id : campaign::shrike.id));
        }
    }
    assert(Near(leader.healthDrop,35) && Near(GetWaveTimeRemaining(),15));
    CheckFormationEntry(faction,left,EnemyTier::WING_LEADER,3,120.f,2.f);
    assert(!leader.openingShotReady);

    // Clear the escorts first. Even a long fight must not summon replacements.
    enemies[1].active = enemies[2].active = false;
    EnemySpawnTimer(20.f);
    assert(!pendingSpawn.active && CountActiveEnemies() == 1 && GetEnemyWave() == RIFT_WING_WAVE);
    assert(GetRiftEncounterStatus().captain == captain && Near(GetWaveTimeRemaining(),0));
    DamageEnemyWithBomb(leader,leader.health,true);
    assert(!game.victory && !IsBossEncounter() && !GetRiftEncounterStatus().captain);
    UpdateWaves(.01f);
    assert(GetEnemyWave() == RIFT_WING_WAVE+1);
}

static void CheckAdmiral(ShipAllegiance rival, bool left) {
    const auto& boss = enemies[0];
    const auto* admiral = GetRiftEncounterStatus().captain;
    const bool imperial = rival == ShipAllegiance::EMPIRE, rebels = rival == ShipAllegiance::REBELLION;
    const auto& hull = imperial ? campaign::cinderHauler : rebels ? campaign::boilerLance : campaign::rook;
    const char* name = imperial ? "Admiral Edda Holt" : rebels ? "Admiral Sol Keel" : "Admiral Juno Ash";
    assert(admiral && std::string(admiral->name) == name);
    assert(std::string(admiral->callsign) == (imperial ? "HOLT" : rebels ? "KEEL" : "ASH"));
    assert(boss.ship.name == (imperial ? "Iron Edict" : rebels ? "Daybreak" : "Gilt Talon"));
    assert(boss.ship.type == hull.id && boss.playstyle == EnemyPlaystyle::BOSS_GUNNER);
    assert(Near(boss.healthDrop,125.f) && GetEnemyScrapDrop(boss.tier) == 140);
    assert(Near(GetWaveTimeRemaining(),30.f));
    CheckFormationEntry(rival,left,EnemyTier::ADMIRAL,7,650.f,3.25f);
    assert(boss.wraps());

    // The admiral's refit must leave the ordinary bomber in the rival fleet intact.
    const auto& bomber = *GetShipForType(hull.id);
    assert(enemyFleet.rare == &bomber);
    assert(bomber.name == (imperial ? "Cinder Hauler" : rebels ? "Boiler Lance" : "Rook"));
    assert(Near(bomber.speed,hull.stats.speed) && Near(bomber.shotCooldown,hull.stats.cooldown));
    assert(bomber.damage == hull.stats.power);
}

static void CheckBossReinforcements(bool finale) {
    const bool admiral = currentWave == RIFT_ADMIRAL_WAVE;
    const float delay = finale ? 6.5f : admiral ? 7.5f : 8.5f;
    if (!finale) {
        // A full escort skips this cycle. Leave one original wingman alive.
        EnemySpawnTimer(delay-enemySpawnTimer);
        assert(!pendingSpawn.active);
        for (int i = 2; i < MAX_ENEMIES; ++i) enemies[i].active = false;
    }
    EnemySpawnTimer(delay-.25f);
    assert(!pendingSpawn.active);
    EnemySpawnTimer(.25f);
    assert(pendingSpawn.active && !pendingSpawn.isBossSpawn && Near(pendingSpawn.warningDuration,1.5f));
    UpdatePendingSpawn(1.5f);
    assert(CountActiveEnemies() == (finale || admiral ? 4 : 3));
    for (int i=1; i<CountActiveEnemies(); ++i) {
        assert(enemies[i].ship.allegiance == enemies[0].ship.allegiance);
        assert(!enemies[i].squadronWingman);
    }
    if (finale) {
        EnemySpawnTimer(delay);
        assert(pendingSpawn.active && pendingSpawn.formation.count == 3);
        UpdatePendingSpawn(1.5f);
        assert(CountActiveEnemies() == 7);
    }
    EnemySpawnTimer(delay);
    assert(!pendingSpawn.active);
}

#include "lateSquadrons.inl"
#include "waveEvents.inl"
#include "acePatrol.inl"
#include "salvageRush.inl"
#include "fieldEvents.inl"
#include "combatScore.inl"
#include "foundryPassive.inl"

static void CheckFactionBosses() {
    InitShips();
    assert(GetShipForType(7) == &ShlasherShip && ShlasherShip.allegiance == ShipAllegiance::EMPIRE);
    assert(LastLightShip.allegiance == ShipAllegiance::REBELLION);
    const bool muted = audioMuted, enabled = enemiesOn;
    audioMuted = enemiesOn = true;
    player.position = {gameWidth*.5f,gameHeight*.5f};
    std::set<bool> entrySides, wingSides, admiralSides;
    SetRandomSeed(812);
    for (int type = 0; type < MAX_SHIPS; ++type) {
        player.starshipType = type;
        const auto pilot = Ship::GetAllegianceForType(type);
        assert(pilot == GetShipForType(type)->allegiance && pilot != ShipAllegiance::NEUTRAL);
        std::set<ShipAllegiance> seen;
        for (int run = 0; run < 32; ++run) {
            const auto rival = InitEnemies();
            assert(rival != pilot && rival != ShipAllegiance::NEUTRAL);
            assert(GetRiftRival() == rival);
            assert(CountActiveEnemies() == 2);
            for (const auto& enemy : enemies) if (enemy.active) assert(enemy.ship.allegiance == rival);
            if (!seen.insert(rival).second) continue;
            for (int wave : {1, RIFT_WING_WAVE, 8, RIFT_BOSS_WAVE, RIFT_ADMIRAL_WAVE, RIFT_FINALE_WAVE, 21}) {
                for (Enemy& enemy : enemies) enemy = {};
                BeginWave(wave);
                for (int i = 0; i < 250; ++i) assert(PickOpposingShip().ship->allegiance == rival);
                const auto start = GetRiftEncounterStatus();
                assert(std::string(start.opponent) == enemyFleet.name &&
                       start.announcementTime > 0 && !start.boss);
                if (wave == RIFT_BOSS_WAVE) {
                    const bool imperial = rival == ShipAllegiance::EMPIRE;
                    const bool rebels = rival == ShipAllegiance::REBELLION;
                    const char* name = imperial ? "Captain Sable Rusk" : rebels ? "Captain Iona Ward" : "Captain Vex";
                    const char* hull = imperial ? "Rivet Sickle" : rebels ? "Iron Caravan" : "Jackdaw Ace";
                    assert(start.captain);
                    assert(std::string(start.captain->name) == name);
                    assert(std::string(start.captain->callsign) == (imperial ? "RUSK" : rebels ? "WARD" : "VEX"));
                    assert(std::string(GetRiftBossName(wave)) == hull);
                } else if (wave == RIFT_WING_WAVE || wave == RIFT_ADMIRAL_WAVE) assert(start.captain);
                else assert(!start.captain);
                if (!start.captain && wave != RIFT_FINALE_WAVE) {
                    assert(!start.bossIncoming);
                    continue;
                }
                assert(start.bossIncoming && Near(start.arrivalProgress, 0) && !IsAsteroidFieldWave());
                EnemySpawnTimer(0);
                assert(pendingSpawn.active && pendingSpawn.isBossSpawn);
                assert(Near(pendingSpawn.warningDuration, wave == RIFT_FINALE_WAVE ? 4.5f : 3.f));
                UpdatePendingSpawn(pendingSpawn.warningDuration * .5f);
                const auto warning = GetRiftEncounterStatus();
                assert(warning.bossIncoming && !warning.boss && Near(warning.arrivalProgress, .5f));
                assert(Near(warning.warningElapsed, pendingSpawn.warningDuration * .5f));
                assert(warning.captain == start.captain && !IncomingRaiderCount());
                const bool left = pendingSpawn.spawnLeft;
                UpdatePendingSpawn(pendingSpawn.warningDuration * .5f);
                auto& boss = enemies[0];
                const auto active = GetRiftEncounterStatus();
                assert(!active.bossIncoming && active.boss == &boss && active.captain == start.captain);
                assert(boss.active && boss.ship.allegiance == rival);
                assert(boss.ship.name == GetRiftBossName(wave));
                if (wave == RIFT_WING_WAVE) {
                    wingSides.insert(left);
                    CheckWingLeader(left);
                    continue;
                }
                if (wave == RIFT_BOSS_WAVE) {
                    entrySides.insert(left);
                    CheckFormationEntry(rival,left,EnemyTier::FALCON,5,300.f,2.75f);
                } else if (wave == RIFT_ADMIRAL_WAVE) {
                    admiralSides.insert(left);
                    CheckAdmiral(rival,left);
                } else assert(CountActiveEnemies() == 1);
                if (rival == ShipAllegiance::OUTCASTS && wave == RIFT_FINALE_WAVE) {
                    assert(boss.ship.name == "Rook Prime");
                    assert(!boss.bombs.ammo);
                    boss.telegraphTimer = STATION_TELEGRAPH_DURATION;
                    UpdateEnemyTelegraph(&boss, STATION_TELEGRAPH_DURATION);
                    ReleaseVolleys(boss);
                    assert(activeLasers.size() == 2 * std::size(STATION_VOLLEY_OFFSETS));
                    DestroyEnemyLasers();
                }
                CheckBossReinforcements(wave == RIFT_FINALE_WAVE);
                UpdateWaves(GetWaveTimeRemaining()+.01f);
                assert(GetEnemyWave() == wave && GetRiftEncounterStatus().captain == start.captain);
                if (wave == RIFT_FINALE_WAVE) {
                    boss.active = false;
                } else {
                    DamageEnemyWithBomb(boss,boss.health,true);
                    assert(!game.victory && !IsBossEncounter() && !GetRiftEncounterStatus().captain);
                    UpdateWaves(.01f);
                    assert(GetEnemyWave() == wave+1); // Surviving escorts do not hold the wave.
                }
            }
        }
        assert(seen.size() == 2);
    }
    assert(entrySides.size() == 2 && wingSides.size() == 2 && admiralSides.size() == 2);
    assert(GetShipForType(campaign::blackDraft.id)->name == "Black Draft");
    assert(GetShipForType(campaign::quickDraft.id)->name == "Dispatch");
    assert(GetShipForType(campaign::magpie.id)->name == "Magpie");
    assert(GetShipForType(campaign::jackdaw.id)->name == "Jackdaw");
    assert(GetShipForType(campaign::rook.id)->name == "Rook");

    // Restart and beat the leader first. The escorts can't hold up wave six.
    InitEnemies();
    BeginWave(RIFT_WING_WAVE-1);
    EnemySpawnTimer(15.f);
    assert(GetRiftEncounterStatus().bossIncoming);
    assert(CountActiveEnemies() == 2);
    UpdatePendingSpawn(3.f);
    assert(CountActiveEnemies() == 5 && enemies[2].tier == EnemyTier::WING_LEADER);
    assert(enemies[0].active && enemies[1].active);
    DamageEnemyWithBomb(enemies[2],enemies[2].health,true);
    EnemySpawnTimer(14.9f);
    assert(GetEnemyWave() == RIFT_WING_WAVE && !pendingSpawn.active && CountActiveEnemies() == 4);
    UpdateWaves(.11f);
    assert(GetEnemyWave() == RIFT_WING_WAVE+1 && !game.victory);

    // An early admiral kill still leaves the rest of the 30-second wave to fly.
    InitEnemies();
    BeginWave(RIFT_ADMIRAL_WAVE-1);
    EnemySpawnTimer(30.f);
    assert(GetEnemyWave() == RIFT_ADMIRAL_WAVE && GetRiftEncounterStatus().bossIncoming);
    UpdatePendingSpawn(3.f);
    assert(enemies[2].tier == EnemyTier::ADMIRAL && CountActiveEnemies() == 9);
    DamageEnemyWithBomb(enemies[2],enemies[2].health,true);
    UpdateWaves(29.9f);
    assert(GetEnemyWave() == RIFT_ADMIRAL_WAVE && !IsBossEncounter() && CountActiveEnemies() == 8);
    UpdateWaves(.11f);
    assert(GetEnemyWave() == 16 && !game.victory);
    audioMuted = muted;
    enemiesOn = enabled;
    player.starshipType = 2;
    enemyFleet = rebellion;
    for (Enemy& enemy : enemies) enemy = {};
    BeginDeathStarPendingSpawn();
    CompletePendingSpawn();
    Enemy& carrier = enemies[0];
    assert(carrier.active && carrier.ship.name == "Last Light");
    const Vector2 anchor = carrier.position;
    carrier.position.x += 90.0f;
    UpdateBossStationAI(&carrier, .016f, 2000, 45);
    assert(Near(carrier.position.x, anchor.x) && Near(carrier.position.y, anchor.y));
    carrier.timeSinceLastShot = carrier.ship.shotCooldown;
    UpdateBossStationAI(&carrier, .016f, 100, 0);
    assert(Near(carrier.telegraphTimer, STATION_TELEGRAPH_DURATION));
    UpdateBossStationAI(&carrier, .016f, 100, 90);
    assert(Near(carrier.position.x, anchor.x) && Near(carrier.position.y, anchor.y));
    assert(Near(carrier.direction, 0)); // Guns stay on the two marked lanes.
    UpdateEnemyTelegraph(&carrier, STATION_TELEGRAPH_DURATION);
    ReleaseVolleys(carrier);
    assert(activeLasers.size() == 2);
    assert(Near(activeLasers[0].direction.x, activeLasers[1].direction.x));
    for (int i=0; i<2; ++i)
        assert(Vector2Distance(activeLasers[i].position,carrier.pose().muzzle(i))<.001f);
    assert(Near(activeLasers[1].position.x-activeLasers[0].position.x,67*COMBAT_SIZE_SCALE));
    DestroyEnemyLasers();
}

static void CheckRiftSurvivalCycles() {
    const bool muted = audioMuted;
    audioMuted = true;
    enemiesOn = true;
    asteroidsMode = false;
    game.gameOver = game.victory = game.endlessMode = false;
    game.runCreditsFinalized = true; // Keep the headless test out of the live save.
    player.life = 100;
    player.starshipType = 2;
    InitFleet(empire);

    for (int cycle = 0; cycle < 4; ++cycle) {
        const int offset = cycle * RIFT_FINALE_WAVE;
        assert(Near(GetRiftEnemyDamageMultiplier(), float(1 << cycle)));
        for (int bossWave : {RIFT_WING_WAVE, RIFT_BOSS_WAVE, RIFT_ADMIRAL_WAVE, RIFT_FINALE_WAVE}) {
            for (Enemy& enemy : enemies) enemy.active = false;
            BeginWave(offset + bossWave);
            assert(GetEnemyWave() == offset + bossWave && BossIncoming());
            BeginBossPendingSpawn();
            UpdateWaves(currentWaveDuration);
            assert(GetEnemyWave() == offset + bossWave);
            CompletePendingSpawn();
            const auto* boss = ActiveBoss();
            assert(boss && boss->ship.name == GetRiftBossName(offset + bossWave));
            assert(boss->tier == (bossWave == RIFT_WING_WAVE ? EnemyTier::WING_LEADER
                                : bossWave == RIFT_BOSS_WAVE ? EnemyTier::FALCON
                                : bossWave == RIFT_ADMIRAL_WAVE ? EnemyTier::ADMIRAL
                                : EnemyTier::DEATH_STAR));
        }

        const auto playerFaction = Ship::GetAllegianceForType(player.starshipType);
        assert(ActiveBoss());
        if (!cycle) {
            player.life = 21;
            player.ship.boostTimer = 0;
            player.ship.boostStaller = true;
            asteroids[0]=CreateAsteroid({450,220},{50,0},0,0,MEDIUM,0,20);
            asteroids[0].kind=AsteroidKind::Wreck;
            asteroids[0].leaving=true;
        }
        if (cycle==1) {
            const int kills=currentRun.kills;
            DestroyEnemyFromAsteroid(enemies[0]);
            assert(currentRun.kills==kills);
        } else {
            DamageEnemyWithBomb(enemies[0], 3000.f, true);
        }
        assert(flagshipDefeated && game.victory && !game.gameOver);
        assert(GetEnemyWave() == offset + RIFT_FINALE_WAVE);
        if (!cycle) {
            assert(game.InVictorySequence() && !game.endlessMode);
            const float clock = currentRun.time;
            const int points = currentRun.score;
            const auto rival = GetRiftRival();
            // The wave timer has already expired. A same-frame hit or a
            // pause cannot kill the player or start the next encounter.
            ApplyLoggedDamage("enemy_laser","late shot",500,500);
            UpdateWaves(60);
            game.pauseMenuOpen = true;
            game.UpdateVictorySequence(20,true);
            game.pauseMenuOpen = false;
            game.UpdateVictorySequence(riftVictory::reportAt-.1f,false);
            assert(game.InVictorySequence() && GetEnemyWave()==20 && GetRiftRival()==rival);
            assert(Near(player.life,21) && Near(GetRiftEnemyDamageMultiplier(),1));
            game.UpdateVictorySequence(.2f,false);
            game.UpdateVictorySequence(60,false); // Leave the report open beyond the old timer.
            assert(game.InVictorySequence() && GetEnemyWave()==20 && Near(player.life,21));
            assert(!game.returnToMainMenu && !game.endlessMode);
            game.UpdateVictorySequence(.01f,true); // Choose Survival.
            assert(Near(player.life,player.maxHealth) && !player.ship.boostStaller);
            assert(Near(player.ship.boostTimer,GetEffectiveBoostCapacity()));
            game.UpdateVictorySequence(2.8f,true);
            assert(!game.endlessMode && GetEnemyWave()==20);
            game.UpdateVictorySequence(.2f,false);
            assert(!game.InVictorySequence() && GetEnemyWave()==21);
            assert(asteroids[0].inPlay() && asteroids[0].kind==AsteroidKind::Wreck);
            assert(Vector2Equals(asteroids[0].position,{450,220}));
            asteroids[0]={};
            assert(Near(currentRun.time,clock) && currentRun.score==points);
            assert(Near(GetWaveTimeRemaining(),15.f) && GetRiftCycleWave(GetEnemyWave())==1);
            game.UpdateVictorySequence(60,true);
        }
        assert(game.endlessMode && !game.InVictorySequence());
        UpdateWaves(0.f);
        assert(GetEnemyWave() == offset + RIFT_FINALE_WAVE + 1);
        assert(Near(GetRiftEnemyDamageMultiplier(), float(2 << cycle)));
        assert(enemyFleet.grunt->allegiance != playerFaction);
        assert(!flagshipDefeated && !BossIncoming() && CountActiveEnemies() == 0);
    }

    game.gameOver = game.victory = game.endlessMode = game.runCreditsFinalized = false;
    InitFleet(empire);
    assert(GetEnemyWave() == 1 && Near(GetRiftEnemyDamageMultiplier(), 1.f));
    audioMuted = muted;
}

static void CheckCommanderCaptures() {
    using namespace riftGear;
    const bool muted = audioMuted;
    audioMuted = enemiesOn = true;
    game.gameOver = game.endlessMode = asteroidsMode = false;
    currentRun.draftScrap = 0;
    for (const auto& fleet : {empire, rebellion, OutcastFleet("Jackdaw Ace")}) {
        reset(true);
        InitCardDraft();
        InitFleet(fleet);
        for (int wave : {RIFT_WING_WAVE, RIFT_BOSS_WAVE, RIFT_ADMIRAL_WAVE}) {
            for (Enemy& enemy : enemies) enemy = {};
            BeginWave(wave);
            EnemySpawnTimer(0);
            UpdatePendingSpawn(3.1f);
            const auto* leader = FormationLeader();
            auto& boss = enemies[0];
            assert(boss.active && enemies[1].active);
            DamageEnemyWithBomb(enemies[1], enemies[1].health, true);
            assert(!IsCardDraftOpen());
            DamageEnemyWithEquipment(boss, boss.health, "test");
            if (wave == RIFT_WING_WAVE) {
                assert(!captureOpen());
                continue;
            }
            const bool admiral = wave == RIFT_ADMIRAL_WAVE;
            const auto expected = fleet.captain == &captainRusk ? (admiral ? Kind::Drive : Kind::Siege)
                                : fleet.captain == &captainWard ? (admiral ? Kind::Relay : Kind::Cloak)
                                                               : (admiral ? Kind::Siphon : Kind::Swarm);
            assert(captureOpen() && capture.leader == leader && capture.item == expected);
            assert(capture.upgrades == (admiral ? 2 : 1));
            chooseCapture(0);
            assert(level(expected) == 4 && binding(expected) == int(admiral) && !game.cardDraftOpen);
        }
    }
    reset(false);
    audioMuted = muted;
}

static void CheckFlagshipRamWindow() {
    InitShips();
    const bool enabled = enemiesOn;
    enemiesOn = true;
    runMods = {};
    player.ship = ShlasherShip;
    player.radius = 10.0f;
    player.life = 100.0f;
    for (Enemy& enemy : enemies) enemy = {};

    const auto ram = [](const Ship& target, float chargeTime) {
        Enemy& boss = enemies[0];
        boss = {};
        boss.active = true;
        boss.ship = target;
        boss.tier = EnemyTier::DEATH_STAR;
        boss.playstyle = EnemyPlaystyle::BOSS_STATION;
        boss.position = {300, 300};
        boss.radius = 78;
        boss.health = boss.maxHealth = 2200;
        boss.telegraphTimer = chargeTime;
        player.position = {380, 300};
        player.travelVelocity = {-300, 0};
        player.velocity = {};
        player.damageCooldown = 1.0f;
        CheckEnemyPlayerCollisions();
        return boss.maxHealth - boss.health;
    };

    const float fullDamage = player.ship.ComputeMeleeDamage(300) * 1.20f;
    assert(Near(ram(LastLightShip, 0.0f), fullDamage * 0.15f));
    assert(Near(ram(LastLightShip, 0.4f), fullDamage));
    assert(Near(ram(DeathStarShip, 0.4f), fullDamage * 0.15f));
    enemiesOn = enabled;
}

static void CheckArcadeFleetContacts() {
    InitShips();
    shipStyle = ShipStyle::Modern;
    for (auto& enemy : enemies) enemy = {};
    auto& a = enemies[0];
    auto& b = enemies[2];
    a.active = b.active = true;
    a.ship = b.ship = XWingShip;
    a.radius = b.radius = a.pose().radius();
    a.health = b.health = 7;
    a.position = {float(gameWidth)-10,400};
    b.position = {10,400};
    a.velocity = {100,0};
    b.velocity = {-100,0};
    b.enteringScreen = true;
    CheckEnemyFleetCollisions();
    assert(Near(b.position.x,10) && Near(a.contactRecoil.x,0));
    b.enteringScreen = false;
    CheckEnemyFleetCollisions();
    assert(Vector2Length(ContactOffset(a.position,b.position))>40);
    assert(Near(a.contactRecoil.x,-115) && Near(b.contactRecoil.x,115));
    assert(a.health==7 && b.health==7);

    // Continued thrust into the same hull separates it without a second kick.
    a.position = {300,300};
    b.position = {330,300};
    CheckEnemyFleetCollisions();
    assert(b.position.x-a.position.x>40 && Near(b.contactRecoil.x,115));
    b.position.x += 10;
    CheckEnemyFleetCollisions();

    // The carrier stays anchored. Its escorts take the entire correction.
    a.tier = EnemyTier::DEATH_STAR;
    a.ship = LastLightShip;
    a.radius = a.pose().radius();
    a.position = {300,300};
    b.position = {330,300};
    a.contactRecoil = b.contactRecoil = {};
    CheckEnemyFleetCollisions();
    assert(Near(a.position.x,300) && Near(a.contactRecoil.x,0));
    assert(b.position.x>340 && b.contactRecoil.x>0);
    b = {}; // A reinforcement reuses the slot before the contact has cleared.
    b.active = true;
    b.ship = XWingShip;
    b.radius = b.pose().radius();
    b.position = {330,300};
    b.velocity = {-100,0};
    CheckEnemyFleetCollisions();
    assert(b.contactRecoil.x>0);
}

static void CheckCampaignFleetContacts() {
    campaign::Flight f;
    f.start(campaign::mineContract,73,{},campaign::Faction::Relay,0,{{{},1,1},{{},2,1},{{},3,1}});
    auto& a = f.wings[0].ship;
    auto& b = f.wings[1].ship;
    auto& c = f.wings[2].ship;
    a.pos = Vector2Add(f.player.pos,{40,0});
    b.pos = {1200,900};
    c.pos = {1240,900};
    a.dir = c.dir = {-1,0};
    f.update(.005f,{});
    auto wingHull=[](const campaign::Ship& ship) {
        return flight::hull::Pose(campaign::quickDraft.id,ship.pos,ship.dir);
    };
    assert(!overlaps({f.leadCraft().id,f.player.pos,f.player.dir},wingHull(a)));
    assert(!overlaps(wingHull(b),wingHull(c)));
    assert(f.player.recoil.x<0 && a.recoil.x>0 && b.recoil.x<0 && c.recoil.x>0);
    for (auto* ship : {&f.player,&a,&b,&c}) assert(ship->hp==ship->maxHp && !ship->hit);

    // If one ship is pinned, the other must make room within the sector.
    b.pos = {28,900};
    c.pos = {31,900};
    f.update(.005f,{});
    assert(b.pos.x>=28 && c.pos.x>=28 && !overlaps(wingHull(b),wingHull(c)));

    f.player.pos = f.rift;
    for (int i=0; i<90 && f.approaching(); ++i) f.update(1.f/60,{});
    assert(!f.approaching() && f.enemies.size()>=3);
    f.enemies.resize(3);
    f.enemies[0].hp = 0; // Remove the first fighter while the other two touch.
    f.enemies[2].pos = {1500,1000};
    f.enemies[1].pos = {1530,1000};
    f.enemies[2].pilot.direction = 90;
    f.enemies[1].pilot.direction = 270;
    f.update(.005f,{});
    assert(f.enemies.size()==2);
    auto& left = f.enemies[1];
    auto& right = f.enemies[0];
    auto rivalHull=[&](const campaign::Enemy& e) {
        return flight::hull::Pose(campaign::craftFor(f.opponent(),e.model).id,
                                    e.pos,flight::forward(e.pilot.direction));
    };
    assert(!overlaps(rivalHull(left),rivalHull(right)));
    assert(left.pilot.contactRecoil.x<0 && right.pilot.contactRecoil.x>0);
    assert(left.hp==7 && right.hp==14 && f.kills==0);

    // Compacting the enemy vector doesn't restart the same impact.
    left.pos = {1500,1000};
    right.pos = {1530,1000};
    left.pilot.contactRecoil = right.pilot.contactRecoil = {};
    f.update(.005f,{});
    assert(!overlaps(rivalHull(left),rivalHull(right)));
    assert(!left.pilot.contactRecoil.x && !right.pilot.contactRecoil.x);

    // A pod cannot push the commander away from the rescue point.
    a.hp = 0;
    a.pos = f.player.pos = {900,900};
    f.wings[0].pod = true;
    f.update(.005f,{});
    assert(a.pos.x==900 && f.player.pos.x<902 && f.wings[0].rescued);
}

static void CheckLaserDamageDuringImpactGrace() {
    const bool fighters = enemiesOn, rocks = asteroidsOn;
    enemiesOn = true;
    asteroidsOn = false;
    for (auto& enemy : enemies) enemy = {};
    player.SetStarshipType(campaign::kestrel.id);
    player.InitPlayer();
    runMods = {};
    player.life = 100;
    player.damageCooldown = impactGraceSeconds;
    runMods.pickupShield = 3;
    const auto from = Vector2Add(player.position, {-100,0});
    for (int damage : {7, 11})
        activeLasers.emplace_back(from,Vector2{1,0},1000,Vector2{2,8},damage,300,true,"Test fighter");
    UpdateLasers(.15f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && Near(player.life,85) && Near(runMods.pickupShield,0));
    assert(Near(player.damageCooldown,impactGraceSeconds));

    player.life = 100;
    player.isBoosting = true;
    for (int i = 0; i < 2; ++i)
        activeLasers.emplace_back(from,Vector2{1,0},1000,Vector2{2,8},8,300,true,"Soot Moth");
    UpdateLasers(.15f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && Near(player.life,92));
    assert(Near(player.damageCooldown,impactGraceSeconds));
    assert(Near(GetEffectiveLaserDamageTaken(24),12));
    assert(Near(GetEffectiveBlastDamageTaken(24),24) && Near(GetEffectiveMeleeDamageTaken(24),24));
    runMods.laserDamageReduction = .25f;
    runMods.allDamageTakenMult = .8f;
    assert(Near(GetEffectiveLaserDamageTaken(24),7.2f));
    runMods.laserDamageReduction = 0;
    runMods.allDamageTakenMult = 1;
    runMods.campaignHull = 100;
    assert(Near(GetEffectiveLaserDamageTaken(8),8));
    runMods.campaignHull = 0;
    const auto kestrel = player.ship;
    player.ship = ShipTwoShip;
    assert(Near(GetEffectiveLaserDamageTaken(8),8));
    player.ship = kestrel;
    player.isBoosting = false;
    assert(Near(GetEffectiveLaserDamageTaken(24),24)); // A normal boost has no grace period.
    player.damageCooldown = 0;
    enemiesOn = fighters;
    asteroidsOn = rocks;
}

static void CheckCampaignLaserDamageDuringImpactGrace() {
    campaign::Flight flight;
    flight.start(0,73,{},campaign::Faction::Relay,0,{});
    flight.player.pos = flight.rift;
    for (int i=0; i<90 && flight.approaching(); ++i) flight.update(1.f/60,{});
    assert(!flight.approaching());
    flight.enemies.clear();
    flight.bolts.clear();
    const int hp = flight.player.hp;
    flight.player.hit = flight.player.impactCooldown = impactGraceSeconds;
    const auto from = Vector2Add(flight.player.pos, {-28,0});
    for (int damage : {7, 11})
        flight.bolts.emplace_back(from,Vector2{1,0},8000,Vector2{2,8},damage,300,true,"Test fighter");
    flight.update(.01f,{});
    assert(flight.player.hp==hp-18 && flight.player.impactCooldown>0);
}

static void CheckEnemyRockAvoidanceAndAceOpening() {
    const bool rocks = asteroidsOn;
    asteroidsOn = true;
    for (auto& rock : asteroids) rock = {};
    Enemy ace{};
    ace.active = true;
    ace.ship = XWingShip;
    ace.tier = EnemyTier::WING_LEADER;
    ace.position = {500,400};
    ace.direction = ace.runHeading = 90;
    ace.radius = ace.pose().radius();
    ace.timeSinceLastShot = ace.ship.shotCooldown;

    auto& rock = asteroids[0];
    rock.active = true;
    rock.radius = 35;
    rock.position = {690,400};
    const float speed = ace.ship.speed;
    rock.velocity = {speed + 40,0};
    assert(RockAhead(ace,90,speed).index<0);
    rock.position = {620,325};
    rock.velocity = {0,120};
    assert(RockAhead(ace,90,speed).index==0);
    rock.position = {690,400};
    rock.velocity = {};
    assert(RockAhead(ace,90,speed).index==0);
    const float dt = 1.f/60;
    ArcadePilot(&ace).straight(dt);
    assert(std::abs(AngleDifference(90,ace.direction))>1 && ace.volleyCount==1);
    for (int i=0; i<90; ++i) {
        ace.asteroidDodgeTime = std::max(0.f,ace.asteroidDodgeTime-dt);
        ArcadePilot(&ace).move(90,dt);
        const float clearance = Vector2Distance(ace.position,rock.position);
        assert(clearance > rock.radius+ace.radius);
    }

    rock.active = false;
    ace.openingShotReady = true;
    ace.position = {500,400};
    ace.direction = 90;
    ace.asteroidDodgeTime = 0;
    ace.volleyCount = 0;
    const rift::Target target{{760,400},{},20};
    auto pilot = ArcadePilot(&ace);
    assert(UpdateWingLeaderOpening(ace,pilot,dt,target));
    assert(ace.openingShotCharging && ace.telegraphTimer>0 && ace.volleyCount==0);
    assert(UpdateWingLeaderOpening(ace,pilot,rift::telegraphDuration,target));
    assert(!ace.openingShotCharging && !ace.openingShotReady && ace.volleyCount==1);
    asteroidsOn = rocks;
}

static void CheckWingMissions() {
    wingLeaderChallenge = true;
    asteroidsMode = asteroidsOn = false;
    enemiesOn = true;
    assert(!wingMission::draw(-1));
    for (const int hull : {campaign::kestrel.id, campaign::sootMoth.id, campaign::shrike.id}) {
        player.SetStarshipType(hull);
        const wingMission::Posting* last = nullptr;
        for (int i = 0; i < 24; ++i) {
            const auto* next = wingMission::draw(hull, last);
            assert(next && next != last && next->rival != player.ship.allegiance);
            last = next;
        }
        int eligible = 0;
        for (const auto* posting : wingMission::roster) {
            wingMission::latch(posting);
            if (posting->rival == player.ship.allegiance) {
                assert(!wingMission::forHull(hull));
                continue;
            }
            ++eligible;
            // Launch and retry must both send the posted squadron and its named ace.
            for (int attempt = 0; attempt < 2; ++attempt) {
                assert(InitEnemies() == posting->rival);
                assert(GetEnemyWave() == WING_LEADER_CHALLENGE_SQUAD_WAVE);
                assert(std::string_view(GetRiftEncounterStatus().opponent) == posting->fleet);
                UpdateWaves(GetWaveTimeRemaining() + .01f);
                assert(GetEnemyWave() == RIFT_WING_WAVE);
                EnemySpawnTimer(0);
                UpdatePendingSpawn(pendingSpawn.timer + .01f);
                const auto status = GetRiftEncounterStatus();
                assert(status.captain == posting->pilot);
                assert(status.boss && status.boss->ship.allegiance == posting->rival);
                assert(status.boss->ship.name == posting->ship);
                assert(std::string_view(GetRiftBossName(RIFT_WING_WAVE)) == posting->ship);
            }
        }
        assert(eligible == 4);
        wingMission::latch(nullptr);
        assert(!wingMission::forHull(hull));
    }
    wingLeaderChallenge = false;
}

static void CheckRelayPrototypeMatchups() {
    wingLeaderChallenge = true;
    asteroidsMode = false;
    asteroidsOn = false;
    enemiesOn = true;
    for (const int playerHull : {campaign::quickDraft.id, campaign::lifelineId}) {
        player.SetStarshipType(playerHull);
        const bool facingLifeline = playerHull == campaign::quickDraft.id;
        InitFleet(rebellion);
        BeginWave(WING_LEADER_CHALLENGE_SQUAD_WAVE);
        assert(!IsBossEncounter());
        BeginWave(RIFT_WING_WAVE);
        if (facingLifeline) {
            waveFiveAce = {&nellSayer,GetShipForType(campaign::lifelineId),"Lifeline",
                           EnemyPlaystyle::PURSUE,205,.52f,7};
        } else {
            waveFiveAce = dispatch;
        }
        assert(CountActiveEnemies() == 0);
        EnemySpawnTimer(0);
        UpdatePendingSpawn(pendingSpawn.timer + .01f);
        assert(CountActiveEnemies() == 3);
        const auto status = GetRiftEncounterStatus();
        assert(status.captain == (facingLifeline ? &nellSayer : &ianBell));
        assert(status.boss && status.boss->ship.type ==
               (facingLifeline ? campaign::lifelineId : campaign::quickDraft.id));

        auto& boss = enemies[0];
        assert(Near(boss.maxHealth,360.f));
        boss.position = {500, 500};
        boss.direction = 0;
        auto ai = ArcadePilot(&boss);
        if (facingLifeline) {
            const rift::Target target{{500, 300}, {}, 10.f};
            boss.timeSinceLastShot = 0.f;
            boss.ship.boostTimer = flight::Roll::cost - 1.f;
            assert(UpdateRelayPrototype(boss,ai,.01f,target));
            assert(!boss.wingSlide.sliding());
            boss.position = {500,500};
            boss.direction = 0.f;
            boss.ship.boostTimer = boss.ship.maxBoost;
            assert(UpdateRelayPrototype(boss,ai,flight::Roll::duration,target));
            assert(Near(std::abs(boss.position.x-500), flight::Roll::slideDistance));
            assert(Near(boss.ship.boostTimer,boss.ship.maxBoost-flight::Roll::cost));
            assert(boss.wingSlide.cooldown > 3.f);
        } else {
            boss.enteringScreen = false;
            boss.formationTime = 0;
            player.position = {500, 260};
            player.travelVelocity = {};
            // Use the regular AI update through both passes. Moving the target
            // after the first shot must not drag the rest of the burst off its lane.
            constexpr float dt = 1.f/60.f;
            int outbound = 0, returning = 0;
            bool ranOut = false;
            float lane = 0.f;
            for (int i = 0; i < 360 && boss.reversalCooldown == 0; ++i) {
                boss.volleyCount = 0;
                boss.beginStep(dt);
                UpdateEnemyAI(&boss, dt);
                ranOut |= boss.reversalRun > 0.f && boss.ship.boostTimer == 0.f && boss.thrustBoost <= 1.f;
                if (!boss.volleyCount) continue;
                assert(boss.volleyCount == 1);
                if (!outbound) {
                    lane = boss.volleys[0];
                    player.position.x += 175.f;
                }
                if (boss.reversalReturning) {
                    assert(Near(boss.volleys[0], flight::turn(lane,180.f)));
                    ++returning;
                } else {
                    assert(Near(boss.volleys[0], lane));
                    ++outbound;
                }
            }
            assert(outbound >= 5 && returning == outbound && boss.reversalCooldown > 0);
            assert(ranOut);
            for (int i = 0; i < 60*4; ++i) UpdateAceReserve(boss,dt,false);
            assert(Near(boss.ship.boostTimer,240.f) && !boss.ship.boostStaller);
        }
    }
    for (bool challenge : {true,false}) {
        wingLeaderChallenge = challenge;
        for (const int hull : {campaign::kestrel.id, campaign::sootMoth.id, campaign::shrike.id}) {
            player.SetStarshipType(hull);
            std::set<ShipAllegiance> rivalFactions;
            std::set<const RiftCaptain*> pilots;
            for (int attempt = 0; attempt < 64; ++attempt) {
                const auto rival = InitEnemies();
                assert(rival != player.ship.allegiance);
                rivalFactions.insert(rival);
                assert(GetEnemyWave() == (challenge ? WING_LEADER_CHALLENGE_SQUAD_WAVE : 1));
                if (challenge) UpdateWaves(GetWaveTimeRemaining()+.01f);
                else BeginWave(RIFT_WING_WAVE);
                assert(GetEnemyWave() == RIFT_WING_WAVE);
                const auto* pilot = GetRiftEncounterStatus().captain;
                assert(waveFiveAce.hull->allegiance == rival);
                if (rival == ShipAllegiance::EMPIRE) assert(pilot == &captainKrail || pilot == &captainHarker);
                if (rival == ShipAllegiance::OUTCASTS) assert(pilot == &captainMox || pilot == &captainDace);
                if (rival == ShipAllegiance::REBELLION) assert(pilot == &ianBell || pilot == &nellSayer);
                pilots.insert(pilot);
            }
            assert(rivalFactions.size() == 2);
            assert(pilots.size() == 4);
        }
    }
    player.SetStarshipType(campaign::sootMoth.id);
    const auto moth = player.pose();
    assert(Near(moth.scale, moth.model.combatScale));
    assert(Near(player.radius, moth.radius()));
    wingLeaderChallenge = false;

    Vector2 position{};
    flight::Roll roll;
    float heading = 0, reserve = 300, stallTime = 0;
    bool stalled = false;
    flight::Pilot pilot{heading, roll, reserve, stalled, stallTime};
    flight::Engine cutter{190, 1.15f, 360};
    cutter.canSlide = true;
    flight::Controls input{};
    input.roll = 1;
    flight::fly(position, pilot, cutter, input, .2f);
    assert(roll.sliding() && Near(roll.widthFactor(), 1));
    input.roll = 0;
    flight::fly(position, pilot, cutter, input, .3f);
    assert(Near(position.x, flight::Roll::slideDistance) && Near(position.y, 0));
    assert(Near(heading, 0) && Near(reserve, 300-flight::Roll::cost));
}

static void CheckOpposingAcePasses() {
    const auto outcasts = OutcastFleet("Jackdaw Ace");
    const CommandShip wings[] = {
        empire.wing,
        {&captainHarker,&TieBomberShip,"Furnace Door",EnemyPlaystyle::FIRING_RUN,165,.85f,7},
        outcasts.wing,
        {&captainDace,GetShipForType(campaign::shrike.id),"Short Count",EnemyPlaystyle::FIRING_RUN,225,.65f,6},
    };
    asteroidsOn = false;
    for (const auto& wing : wings) {
        waveFiveAce = wing;
        Enemy boss{};
        boss.ship = *wing.hull;
        boss.direction = 0.f;
        boss.position = {500,500};
        boss.breakDirection = 1.f;
        auto ai = ArcadePilot(&boss);
        const rift::Target target{{500,250},{},30};
        int shots = 0;
        bool warned = false;
        for (int frame=0; frame<180 && boss.repositionTimer==0; ++frame) {
            boss.volleyCount = 0;
            UpdateOpposingWingLeader(boss,ai,1.f/60.f,target);
            warned |= boss.telegraphTimer>0;
            shots += boss.volleyCount;
            assert(!boss.volleyCount || warned);
        }
        const int expected = wing.pilot==&captainMox ? 1 : wing.pilot==&captainHarker ? 2 :
                             wing.pilot==&captainDace ? 3 : 4;
        assert(warned && shots==expected && boss.repositionTimer>1.f);
        boss.volleyCount = 0;
        UpdateOpposingWingLeader(boss,ai,.1f,target);
        assert(!boss.volleyCount && boss.repositionTimer>0.f);
    }
}

static void CheckClassicRiftFight() {
    audioMuted = enemiesOn = true;
    game.gameOver = game.victory = game.endlessMode = false;
    asteroidsMode = wingLeaderChallenge = asteroidsOn = false;
    player.SetStarshipType(campaign::kestrel.id);
    classicRiftFight = true;
    InitEnemies();
    assert(enemies[0].baseScrap() == 10);
    assert(!StartingEnemyBombs({GetShipForType(campaign::boilerLance.id),EnemyTier::ELITE,25.f,15.f}));
    for (int wave = 1; wave <= RIFT_FINALE_WAVE * 2; ++wave) {
        const int stage = GetRiftCycleWave(wave);
        const bool captain = stage == 10, flagship = stage == 20;
        const auto event = waveEvents::roll(wave, [](int,int){ return 0; });
        assert(event == (captain || flagship ? WaveEvent::None : WaveEvent::AsteroidField));
        assert(waveEvents::roll(wave, [](int,int){ return 15; }) == WaveEvent::None);
        assert(Near(GetRiftWaveDuration(wave,WaveEvent::AsteroidField),28.f));
        BeginWave(wave);
        assert(Near(GetWaveTimeRemaining(),40.f));
        assert(bossSpawnQueued == (captain || flagship));
        assert(bool(GetRiftEncounterStatus().captain) == captain);
        const auto plan = ReinforcementPlan();
        assert(plan.minimum == 1 && plan.maximum == 1 && plan.cap <= 10 && !plan.patrol);
        if (!bossSpawnQueued) continue;
        BeginBossPendingSpawn();
        assert(pendingSpawn.active && pendingSpawn.isBossSpawn && !pendingSpawn.formation.count);
        assert(pendingSpawn.choice.tier == (captain ? EnemyTier::FALCON : EnemyTier::DEATH_STAR));
        assert(Near(pendingSpawn.choice.health,captain ? 50.f : 220.f));
        pendingSpawn = {};
    }
    classicRiftFight = false;
    InitEnemies();
    BeginWave(RIFT_WING_WAVE);
    assert(bossSpawnQueued && Near(GetWaveTimeRemaining(),rift::openingWaveSeconds));
    puts("Classic Rift Fight wave timing, events, solo commanders and survival cycles passed");
}

int main() {
    // Blast and ship kill callouts measure their text. Raylib has no default font headlessly.
    GlyphInfo glyph{'?', 0, 0, 10, {}};
    Rectangle glyphBounds{0,0,10,10};
    arcadeFont = {10,1,0,{1},&glyphBounds,&glyph};
    CheckParticlePool();
    CheckSharedCombat();
    CheckPlasmaLaser();
    CheckArcadeFleetContacts();
    CheckCampaignFleetContacts();
    CheckLaserDamageDuringImpactGrace();
    CheckCampaignLaserDamageDuringImpactGrace();
    CheckEnemyRockAvoidanceAndAceOpening();
    assert(Near(ContactOffset({(float)gameWidth-5, 400}, {5, 400}).x, 10));
    assert(Near(ContactOffset({400, (float)gameHeight-5}, {400, 5}).y, 10));
    assert(Near(ContactClosingSpeed({-100, 50}, {100, 50}, {1, 0}), 200));
    assert(Near(ContactClosingSpeed({100, 50}, {-100, 50}, {1, 0}), 0));
    assert(Near(ContactClosingSpeed({0, 200}, {0, 0}, {1, 0}), 0));
    Ship ship;
    ship.damage = 10; ship.meleeDamageMultiplier = 1;
    assert(Near(ship.ComputeMeleeDamage(0), 0));
    assert(Near(ship.ComputeMeleeDamage(20), 0));
    assert(ship.ComputeMeleeDamage(21) < 0.2f);
    assert(Near(ship.ComputeMeleeDamage(300), 38.8f));
    assert(Near(ship.ComputeMeleeDamage(3000), ship.ComputeMeleeDamage(300)));
    runMods = {};
    float base = ship.ComputeMeleeDamage(3000);
    runMods.meleeDamageMult = 1.2f; runMods.collisionDamageMult = 2;
    assert(Near(GetEffectiveOutgoingMeleeDamage(base), base * 2.4f));
    for (auto& e : enemies) e.active = false;
    auto& e = enemies[0];
    e = {}; e.active = true; e.health = 100;
    e.ship = XWingShip;
    e.radius = e.pose().radius();
    player.SetStarshipType(0);
    e.ship.meleeDamageMultiplier = 0; // Avoid visual effects in headless test.
    e.position = {100, 100}; e.velocity = {100, 0};
    player.position = {130, 100}; player.travelVelocity = {-100, 50};
    player.life = 100; player.damageCooldown = 1;
    player.ship.meleeDamageMultiplier = 0; player.velocity = {};
    CheckEnemyPlayerCollisions();
    assert(e.touchingPlayer && Near(player.life, 100));
    assert(player.velocity.x > 0 && Near(player.velocity.y, 0));
    assert(Vector2Length(ContactOffset(e.position, player.position)) > 40);
    Vector2 recoil = player.velocity;
    // Re-create an overlap after protection expires: it must not become a new hit.
    player.position = Vector2Add(e.position, {30, 0});
    player.damageCooldown = 0; e.ship.meleeDamageMultiplier = 1;
    CheckEnemyPlayerCollisions();
    assert(Near(player.life, 100));
    assert(Near(player.velocity.x, recoil.x));
    player.position = Vector2Add(e.position, {76, 0});
    CheckEnemyPlayerCollisions();
    assert(!e.touchingPlayer);
    assert(Near(ContactOffset({400, (float)gameHeight-5}, {400, 5}, false).y, 10-(float)gameHeight));
    runMods = {}; runMods.meleeDamageTakenMult = 1.6f;
    assert(Near(GetEffectiveMeleeDamageTaken(50), 80));
    e.active = false;
    for (auto& rock : asteroids) rock.active = false;
    auto& rock = asteroids[0];
    rock = {}; rock.active = true; rock.size = SMALL; rock.radius = 15; rock.health = 100;
    rock.position = {100, 100}; rock.velocity = {100, 0};
    InitShips();
    shipStyle = ShipStyle::Modern;
    player.SetStarshipType(campaign::kestrel.id);
    player.ship.meleeDamageMultiplier = 0;
    player.direction = 0;
    player.position = {125, 100}; player.travelVelocity = {-100, 0};
    player.life = 100; player.damageCooldown = 1; player.velocity = {};
    CheckAsteroidPlayerCollisions(0.016f);
    assert(rock.touchingPlayer && Near(player.life, 100));
    assert(player.velocity.x > 0);
    player.position = Vector2Add(rock.position, {25, 0});
    player.damageCooldown = 0;
    CheckAsteroidPlayerCollisions(0.016f);
    assert(Near(player.life, 100));
    player.position = Vector2Add(rock.position, {100, 0});
    CheckAsteroidPlayerCollisions(0.016f);
    assert(!rock.touchingPlayer);
    CheckAsteroidOutlineIntersection();
    CheckFracturedContactAtWrapSeam();
    CheckAsteroidSpriteContacts();
    CheckRiftAsteroidImpactLimit();
    player.starshipType = 0;
    CheckFurnaceGameplay();
    CheckCampaignRoster();
    CheckFleetMenus();
    CheckArcadeBombs();
    CheckFactionBosses();
    CheckFlagshipRamWindow();
    CheckCommanderCaptures();
    CheckLateSquadrons();
    CheckRiftSurvivalCycles();
    CheckWingMissions();
    CheckRelayPrototypeMatchups();
    CheckOpposingAcePasses();
    CheckSniperLaser();
    CheckCombatScore();
    CheckFoundryPassive();
    CheckWaveEvents();
    TestAcePatrol();
    TestSalvageRush();
    TestFieldEvents();
    CheckBossAttribution();
    CheckClassicRiftFight();
    puts("Contact, sprite outline, and faction boss tests passed");
}
