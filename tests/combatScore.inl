// Exercise real kill, collision and wave handlers without touching a save file.
static void CheckCombatScore() {
    audioMuted = enemiesOn = asteroidsOn = true;
    wingLeaderChallenge = asteroidsMode = false;
    game.gameOver = game.victory = game.endlessMode = false;
    game.runCreditsFinalized = true;
    shipStyle = ShipStyle::Modern;
    player.SetStarshipType(campaign::kestrel.id);
    auto& combat = currentRun.combat;
    auto start = [&] {
        InitRunModifiers();
        riftGear::reset(false);
        InitEffects();
        InitFleet(empire);
        for (auto& enemy : enemies) enemy = {};
        for (auto& rock : asteroids) rock = {};
        player.InitPlayer();
        player.position = {100,300};
        player.direction = 90;
        player.travelVelocity = {200,0};
        currentRun.score = currentRun.kills = 0;
        currentRun.time = 0;
        combat = {};
        combat.enabled = true;
    };
    auto target = [](int slot, Vector2 p, float heading) -> Enemy& {
        auto& e = enemies[slot];
        e = {};
        e.ship = TieFighterShip;
        e.tier = EnemyTier::GRUNT;
        e.position = p;
        e.direction = heading;
        e.radius = e.pose().radius();
        e.active = true;
        e.health = e.maxHealth = 10;
        return e;
    };
    using Score = arcade::CombatScore;
    auto earned = [&](Score::Event event, int count, int points) {
        const auto& tally = combat.totals[event];
        assert(tally.count == count && tally.points == points);
    };

    start();
    const Laser bolt({300,300},{1,0},600,{5,10},10,800);
    auto& first = target(0,bolt.position,90);
    first.health = 31;
    HitEnemyWithLaser(first,bolt,0);
    assert(first.health == 1 && !currentRun.score && !currentRun.kills && combat.multiplier == 1);
    HitEnemyWithLaser(first,bolt,0);
    assert(currentRun.score == 300 && currentRun.kills == 1 && combat.multiplier == 2);
    earned(Score::Tailshot,1,200);
    currentRun.time = 2;
    HitEnemyWithLaser(target(0,bolt.position,270),bolt,0);
    assert(currentRun.score == 800 && currentRun.kills == 2);
    earned(Score::Multikill,1,300);
    currentRun.time = 3;
    DamageEnemyWithBomb(target(0,bolt.position,270),100,true);
    currentRun.time = 4.01f;
    HitEnemyWithLaser(target(0,bolt.position,270),bolt,0);
    assert(currentRun.score == 1100 && currentRun.kills == 3 && combat.multiplier == 3);
    for (int i=0; i<4; ++i) HitEnemyWithLaser(target(0,bolt.position,270),bolt,0);
    assert(combat.multiplier == 5 && combat.peak == 5);
    earned(Score::Multikill,5,2200);
    const int scoreBeforeDamage = currentRun.score;
    runMods.pickupShield = 3;
    ApplyLoggedDamage("test","",2,2);
    assert(combat.multiplier == 5);
    ApplyLoggedDamage("test","",2,2);
    assert(combat.multiplier == 4 && combat.peak == 5);
    assert(currentRun.score == scoreBeforeDamage);
    for (int i=0; i<5; ++i) ApplyLoggedDamage("test","",1,1);
    assert(combat.multiplier == 1);

    // A new occupant of the slot must never inherit the old ship's pursuit.
    enum Pass { Pursuer, Retreating, SmallTurn, TooLate, Replacement };
    for (auto scenario : {Pursuer, Retreating, SmallTurn, TooLate, Replacement}) {
        start();
        auto& chaser = target(0,{gameWidth-100.f,300},90);
        chaser.velocity = {scenario == Retreating ? -150.f : 150.f,0};
        CheckEnemyPlayerCollisions();
        currentRun.time = .5f;
        player.direction = scenario == SmallTurn ? 170 : 270;
        CheckEnemyPlayerCollisions();
        if (scenario == TooLate) currentRun.time += 1.26f;
        if (scenario == Replacement) target(0,chaser.position,90);
        const Laser shot(chaser.position,{-1,0},600,{5,10},10,800);
        HitEnemyWithLaser(chaser,shot,0);
        assert(currentRun.score == (scenario == Pursuer ? 600 : 100));
        if (scenario == Pursuer) earned(Score::Reversal,1,500);
    }

    // Use the visible outlines on opposite sides of the vertical seam.
    // Fly clear, miss widely, or collide under impact protection.
    for (bool rock : {false,true}) for (float gap : {5.f,50.f,-20.f}) {
        start();
        const Vector2 origin{500,15};
        float extent;
        if (rock) {
            auto& a = asteroids[0];
            a.active = true;
            a.size = SMALL;
            a.position = origin;
            a.radius = 16;
            a.rotation = 30;
            a.health = 1000;
            extent = RockExtent(a);
        } else {
            auto& e = target(0,origin,270);
            e.health = 1000;
            extent = flight::hull::reach(e.pose(),{0,-1});
        }
        const float clearance = flight::hull::reach(player.pose(),{0,1}) + extent + gap;
        player.damageCooldown = 1;
        player.ship.meleeDamageMultiplier = 0;
        for (int x=-160; x<=160; x+=2) {
            player.position = {origin.x+x,gameHeight+origin.y-clearance};
            if (rock) CheckAsteroidPlayerCollisions(.01f);
            else CheckEnemyPlayerCollisions();
            if (x<=0) assert(currentRun.score == 0);
        }
        assert(currentRun.score == (gap == 5 ? 300 : 0) && !currentRun.kills);
        if (gap == 5) earned(Score::CloseCall,1,300);
    }

    start();
    player.damageCooldown = 1;
    auto& boss = target(0,{120,300},270);
    boss.tier = EnemyTier::WING_LEADER;
    CheckEnemyPlayerCollisions();
    assert(!boss.active && currentRun.score == 2100 && currentRun.kills == 1);
    earned(Score::Execution,1,2000);

    start();
    UpdateWaves(0);
    assert(!currentRun.score);
    ApplyLoggedDamage("test","",1,1);
    player.life = player.maxHealth;
    UpdateWaves(16);
    assert(GetEnemyWave() == 2 && currentRun.score == 0);
    runMods.pickupShield = 2;
    ApplyLoggedDamage("test","",2,2);
    UpdateWaves(16);
    assert(GetEnemyWave() == 3 && currentRun.score == 600);
    earned(Score::Untouchable,1,600);
    BeginWave(RIFT_FINALE_WAVE);
    UpdateWaves(40);
    assert(currentRun.score == 600 && GetEnemyWave() == RIFT_FINALE_WAVE);
    BeginBossPendingSpawn();
    CompletePendingSpawn();
    DamageEnemyWithBomb(enemies[0],3000,false);
    assert(currentRun.score == 1700 && game.InVictorySequence() && currentRun.kills == 1);
    earned(Score::Untouchable,2,1500);
    game.UpdateVictorySequence(.01f,true); // Cinematic to report.
    game.UpdateVictorySequence(.01f,true); // Report to recovery.
    game.UpdateVictorySequence(2.9f,true);
    assert(!game.endlessMode && GetEnemyWave() == RIFT_FINALE_WAVE);
    game.UpdateVictorySequence(.2f,false);
    assert(game.endlessMode);
    assert(currentRun.score == 1700 && GetEnemyWave() == RIFT_FINALE_WAVE + 1);

    // Live bests have already been updated by the time the report is drawn.
    InitRunHistory();
    highScoreQuickPlay = 470;
    RecordRiftRunHistory(0,20,80,500,470,500,true,false,1700,2);
    InitRunSummarySnapshot();
    currentRun.time = 470.9f;
    assert(!NewRiftRecords().score && !NewRiftRecords().time);
    currentRun.score += 10;
    RecordRiftRunHistory(0,20,80,500,currentRun.time,500,true,false,currentRun.score,2);
    assert(NewRiftRecords().score && !NewRiftRecords().time);
    currentRun.time = 471.f;
    highScoreQuickPlay = 471;
    assert(NewRiftRecords().score && NewRiftRecords().time);
    puts("Combat multiplier, directional kills, near misses, hull damage and wave bonuses passed");
}
