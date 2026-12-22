void TestSalvageRush() {
    const bool muted = audioMuted, fleet = enemiesOn, rocks = asteroidsOn, mode = asteroidsMode;
    const auto previousPlayer = player;
    const auto combat = currentRun.combat;
    const int score = currentRun.score, runKills = currentRun.kills, totalScrap = currentRun.totalScrap;
    const int selected = starshipType;
    const auto mods = runMods;
    const int kills = totalShipsDestroyed, pilotKills = shipKills[0];
    audioMuted = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    InitShips();
    InitRunModifiers();
    InitLasers();
    InitScrapPickups();
    player.SetStarshipType(0);
    player.life = 100;
    player.position = {gameWidth*.5f,100};
    InitFleet(empire);
    for (auto& ship : enemies) ship = {};
    BeginWave(1);
    StartWaveEvent(WaveEvent::SalvageRush);
    enemySpawnTimer = -30; // Isolate the convoy from normal reinforcements.

    auto tick = [](int frames) {
        for (int i=0; i<frames; ++i) EnemyUpdateLoop(.125f);
    };
    auto checkEntry = [](const Enemy& ship) {
        assert(ship.active && ship.cargo && ship.enteringScreen && !ship.wraps());
        const float gap = ship.velocity.x>0 ? -ship.position.x : ship.position.x-gameWidth;
        assert(gap > flight::hull::bounds(ship.pose()).reach({1,0}) + flight::maxHitShake);
    };
    tick(11);
    assert(CountActiveEnemies()==0);
    tick(1);
    auto& first = enemies[0];
    checkEntry(first);
    assert(!first.ship.hasLasers && !first.bombs.ammo && first.pose().guns()==0);
    const auto start = first.position;
    EnemyUpdateLoop(0);
    assert(Vector2Equals(first.position,start));
    tick(11);
    assert(CountActiveEnemies()==1 && !first.enteringScreen && !first.wraps());
    tick(1);
    auto& second = enemies[1];
    checkEntry(second);
    tick(4);
    assert(second.active && second.cargo && !second.enteringScreen && !second.wraps());
    assert(first.spawnId!=second.spawnId && first.velocity.x*second.velocity.x>0);
    assert(std::abs(first.position.y-second.position.y)>150);
    assert(activeLasers.empty());

    // Both ships keep crossing when the wave changes. A normal shot through
    // a loaded container still drops scrap without instant credit or repair.
    const auto firstId = first.spawnId, secondId = second.spawnId;
    BeginWave(2);
    assert(GetWaveEvent()==WaveEvent::None && CountActiveEnemies()==2);
    assert(first.cargo && first.spawnId==firstId && second.cargo && second.spawnId==secondId);
    const auto target = second.pose().world(14,84);
    activeLasers.emplace_back(target,Vector2{0,1},600,Vector2{1,3},100,640);
    CheckLaserCollisions();
    assert(!second.active && activeLasers.empty() && currentRun.kills==runKills+1);
    const auto* cargo = NearestScrapPickup(second.position,5);
    assert(cargo && cargo->amount==60 && !NearestRepairPickup(second.position,5));
    assert(currentRun.totalScrap==totalScrap && TakeLooseScrap(cargo)==60);

    // The lead ship must leave through the far edge without wrapping, paying
    // a kill, dropping scrap or being replaced later in the wave.
    const bool right = first.velocity.x>0;
    for (int i=0; i<48 && first.active; ++i) {
        const float x = first.position.x;
        tick(1);
        assert(!first.wraps() && (right ? first.position.x>x : first.position.x<x));
    }
    assert(!first.active && (right ? first.position.x>gameWidth : first.position.x<0));
    const float pastEdge = right ? first.position.x-gameWidth : -first.position.x;
    assert(pastEdge >= flight::hull::reach(first.pose(),{right ? -1.f : 1.f,0}));
    tick(32);
    assert(!CountActiveEnemies() && activeLasers.empty() && currentRun.kills==runKills+1);
    assert(!NearestScrapPickup({},gameWidth*2));

    // If a long frame consumes the entire warning, neither direction should
    // jump into the arena. Next the bow should appear before the centre.
    SetRandomSeed(473);
    std::set<bool> directions;
    for (int i=0; i<32 && directions.size()<2; ++i) {
        BeginWave(3);
        StartWaveEvent(WaveEvent::SalvageRush);
        enemySpawnTimer = -30;
        EnemyUpdateLoop(rift::spawnWarning);
        assert(CountActiveEnemies()==1);
        checkEntry(first);
        const bool east = first.velocity.x>0;
        directions.insert(east);
        EnemyUpdateLoop(.05f);
        const float gap = east ? -first.position.x : first.position.x-gameWidth;
        assert(gap>0 && gap<flight::hull::reach(first.pose(),{east ? 1.f : -1.f,0}));
        assert(first.enteringScreen && !first.wraps());

        // Change waves while the second portal is still opening. Its ship
        // must never launch, and the first one must finish the same pass.
        const auto id = first.spawnId;
        BeginWave(4);
        tick(16);
        assert(CountActiveEnemies()==1 && first.active && first.spawnId==id);
        assert(!first.enteringScreen && !first.wraps() && (first.velocity.x>0)==east);
        tick(32);
        assert(!CountActiveEnemies() && (east ? first.position.x>gameWidth : first.position.x<0));
    }
    assert(directions.size()==2);

    enemySpawnTimer = 0;
    InitEffects();
    InitScrapPickups();
    player = previousPlayer;
    starshipType = selected;
    currentRun.combat = combat;
    currentRun.score = score;
    currentRun.kills = runKills;
    runMods = mods;
    totalShipsDestroyed = kills;
    shipKills[0] = pilotKills;
    audioMuted = muted;
    enemiesOn = fleet;
    asteroidsOn = rocks;
    asteroidsMode = mode;
    std::puts("Salvage Rush entry, wave transitions, escape and 60-scrap drop passed");
}
