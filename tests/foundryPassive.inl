#include "riftMissiles.hpp"

// Exercise the normal bomb and missile inputs without opening a window.
static int foundryKey = KEY_NULL;
bool IsKeyPressed(int code) { return foundryKey != KEY_NULL && code == foundryKey; }

static void CheckFoundryPassive() {
    using namespace riftGear;
    const bool muted = audioMuted, enabled = enemiesOn, rocks = asteroidsOn;
    const int previous = player.starshipType;
    audioMuted = enemiesOn = true;
    game.gameOver = game.endlessMode = asteroidsOn = asteroidsMode = wingLeaderChallenge = false;
    auto start = [](bool equipment = false) {
        for (auto& enemy : enemies) enemy = {};
        InitRunModifiers();
        reset(equipment);
        resetMissiles();
        player.SetStarshipType(campaign::cinderHauler.id);
        player.InitPlayer();
        player.position = {100,100};
        player.life = 100;
        InitBombs();
    };
    auto spawn = [](const Ship& ship, Vector2 p, float angle = 270.f) -> Enemy& {
        const int index = SpawnEnemyAt(FighterChoice(&ship,EnemyTier::GRUNT),EnemyPlaystyle::PURSUE,p,angle,1);
        assert(index >= 0);
        auto& e = enemies[index];
        e.enteringScreen = false;
        e.health = e.maxHealth = 500;
        return e;
    };

    // An actual ram across the horizontal seam changes both sides of the impact.
    start();
    player.position = {gameWidth-8.f,100};
    player.travelVelocity = {300,0};
    auto& rammed = spawn(XWingShip,{8,100});
    const float incoming = rammed.ship.ComputeMeleeDamage(300,rift::collisionMultiplier(rammed.tier));
    CheckEnemyPlayerCollisions();
    assert(rammed.touchingPlayer && Near(500-rammed.health,player.ship.ComputeMeleeDamage(300)*1.20f));
    assert(Near(100-player.life,incoming*.85f));

    // The cutters share ordinary melee upgrades but do not count as rams.
    start(true);
    assert(equip(Kind::Blades,1) && activate(slotFor(Kind::Blades)));
    const BladeOrbit orbit(player.pose());
    auto& cut = spawn(XWingShip,Vector2Add(player.position,orbit.cutters[0].centre));
    CheckEnemyPlayerCollisions();
    assert(!cut.touchingPlayer && Near(500-cut.health,bladeDamage(1)));

    // A player charge at point blank damages the target and our own hull.
    for (bool challenge : {false,true}) {
        start();
        wingLeaderChallenge = challenge;
        auto& target = spawn(XWingShip,player.position);
        foundryKey = KEY_SPACE;
        UpdateBombs(0);
        foundryKey = KEY_NULL;
        UpdateBombs(bomb::fuse);
        assert(Near(500-target.health,bomb::targetDamage*(challenge ? 1.f : 1.15f)));
        assert(Near(100-player.life,bomb::selfDamage));
    }
    wingLeaderChallenge = false;
    start(true);
    assert(equip(Kind::Missiles,1) && equip(Kind::Mines,1));
    auto& target = spawn(XWingShip,{100,300});
    foundryKey = controls[binding(Kind::Missiles)].key;
    updateMissiles(1.f/60);
    foundryKey = KEY_NULL;
    for (int i=0; i<120; ++i) updateMissiles(1.f/60);
    assert(Near(500-target.health,missileCount()*missileDamage(1)*1.15f));
    const float beforeMine = target.health;
    deployTraps(false);
    target.position = rack.mines.front().position;
    updateMines(.4f);
    assert(rack.mines.size()==2 && Near(beforeMine-target.health,mineDamage(1)*1.15f));

    // Move the actual firer after launch. A dead firer or an identical ship
    // reusing the slot must not confer armour on a projectile already in flight.
    enum Source { Live, Dead, Replaced };
    auto laserHit = [&](Vector2 atImpact, Source source = Live) {
        auto& firer = spawn(StarWarsFighterOneShip,{300,100});
        firer.ship.damage = 20;
        firer.volleyCount = 1;
        firer.volleys[0] = 270;
        ReleaseVolleys(firer);
        assert(activeLasers.size()==1 && firer.spawnId && activeLasers.front().sourceSpawnId==firer.spawnId);
        firer.position = atImpact;
        if (source!=Live) firer.active = false;
        if (source==Replaced) {
            auto& replacement = spawn(StarWarsFighterOneShip,atImpact);
            assert(&replacement==&firer && replacement.spawnId!=activeLasers.front().sourceSpawnId);
        }
        player.life = 100;
        UpdateLasers(.4f);
        CheckLaserCollisions();
        assert(activeLasers.empty());
        firer.active = false;
        return 100-player.life;
    };
    start();
    assert(Near(laserHit({250,100}),17));
    assert(Near(laserHit({251,100}),20));
    assert(Near(laserHit({gameWidth-50.f,100}),17));
    assert(Near(laserHit({100,gameHeight-50.f}),17));
    assert(Near(laserHit({200,100},Dead),20));
    assert(Near(laserHit({200,100},Replaced),20));
    wingLeaderChallenge = true;
    assert(Near(laserHit({200,100}),20));
    wingLeaderChallenge = false;
    runMods.campaignHull = 100;
    assert(Near(laserHit({200,100}),20));

    for (Source source : {Live,Dead,Replaced}) {
        start();
        player.travelVelocity = {180,0};
        auto& bomber = spawn(YWingShip,{200,100},90);
        UpdateBombs(.01f);
        assert(bomber.bombs.ammo==1);
        player.position = bomber.position;
        if (source!=Live) bomber.active = false;
        if (source==Replaced) {
            auto& replacement = spawn(YWingShip,player.position);
            assert(&replacement==&bomber);
        }
        UpdateBombs(bomb::armTime);
        assert(Near(100-player.life,bomb::targetDamage*(source==Live ? .85f : 1.f)));
    }
    for (auto& e : enemies) e = {};
    reset(false);
    InitRunModifiers();
    player.SetStarshipType(previous);
    InitBombs();
    InitEffects();
    audioMuted = muted;
    enemiesOn = enabled;
    asteroidsOn = rocks;
    std::puts("Foundry ram, explosive weapons and close-range armour passed");
}
