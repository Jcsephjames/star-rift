static void CheckWaveEvents() {
    // Exhaust the occurrence roll and every conditional selection. A miss
    // consumes one draw, and ineligible waves consume no random numbers.
    for (int wave = 1; wave <= RIFT_FINALE_WAVE * 2; ++wave) {
        const int stage = GetRiftCycleWave(wave);
        const bool boss = stage % 5 == 0;
        const int choices = stage > 15 ? 5 : 4;
        for (int roll = 0; roll < 100; ++roll) {
            std::set<WaveEvent> events;
            for (int index = 0; index < choices; ++index) {
                int draws = 0;
                const auto event = waveEvents::roll(wave,[&](int lo,int hi) {
                    assert(lo == 0 && hi == (draws == 0 ? 99 : choices-1));
                    return ++draws == 1 ? roll : index;
                });
                assert(draws == (boss ? 0 : roll < 15 ? 2 : 1));
                assert((event != WaveEvent::None) == (!boss && roll < 15));
                events.insert(event);
            }
            if (boss || roll >= 15) continue;
            assert(int(events.size()) == choices);
            assert(events.count(WaveEvent::AsteroidField) && events.count(WaveEvent::MeteorStorm));
            assert(events.count(WaveEvent::SalvageRush) && events.count(WaveEvent::Graveyard));
            assert(events.count(WaveEvent::AcePatrol) == (stage > 15));
        }
    }

    const bool muted = audioMuted, fleet = enemiesOn, rocks = asteroidsOn, mode = asteroidsMode;
    const bool challenge = wingLeaderChallenge;
    audioMuted = enemiesOn = true;
    wingLeaderChallenge = asteroidsMode = asteroidsOn = false;
    InitShips();
    SetRandomSeed(184);
    for (const auto& rival : {empire,rebellion,OutcastFleet("Jackdaw Ace")}) {
        InitFleet(rival);
        for (auto& e : enemies) e = {};
        BeginWave(17);
        assert(GetWaveEvent() == WaveEvent::None && Near(GetWaveTimeRemaining(),30));
        BeginPendingSpawn(false,{5,2.f,true});
        StartWaveEvent(WaveEvent::AcePatrol);
        assert(pendingSpawn.active && pendingSpawn.formation.aces && pendingSpawn.formation.count == 3);
        assert(!IsBossEncounter() && CountActiveEnemies() == 0);
        UpdatePendingSpawn(rift::spawnWarning);
        assert(!pendingSpawn.active && CountActiveEnemies() == 3);
        std::set<int> roles;
        for (const auto& enemy : enemies) if (enemy.active) {
            assert(enemy.tier == EnemyTier::ELITE && !enemy.squadronWingman);
            assert(enemy.ship.allegiance == rival.grunt->allegiance && !enemy.cargo);
            assert(enemy.formationTime == SQUADRON_ENTRY_TIME && enemy.enteringScreen);
            roles.insert(enemy.aceSlot);
        }
        assert((roles == std::set<int>{0,1,2}));
        EnemySpawnTimer(8);
        assert(!pendingSpawn.active);
        BeginWave(18);
        for (const auto& enemy : enemies) assert(enemy.aceSlot == -1);
        assert(CountActiveEnemies() == 3);
        StartWaveEvent(WaveEvent::AcePatrol);
        BeginWave(20);
        assert(!pendingSpawn.active && GetWaveEvent() == WaveEvent::None && BossIncoming());
    }
    // With limited space the patrol waits for all three slots. If the trio
    // survives, the flagship must still arrive once a slot opens.
    InitFleet(empire);
    for (auto& e : enemies) e.active = true;
    BeginWave(19);
    StartWaveEvent(WaveEvent::AcePatrol);
    UpdatePendingSpawn(rift::spawnWarning);
    assert(pendingSpawn.active);
    for (int i = 0; i < acePatrol::count; ++i) enemies[i].active = false;
    UpdatePendingSpawn(rift::spawnWarning);
    assert(!pendingSpawn.active && CountActiveEnemies() == MAX_ENEMIES);
    BeginWave(20);
    EnemySpawnTimer(0);
    UpdatePendingSpawn(DEATH_STAR_SPAWN_WARNING_DURATION);
    assert(BossIncoming() && !ActiveBoss() && Near(GetRiftEncounterStatus().arrivalProgress,1));
    enemies[0].active = false;
    UpdatePendingSpawn(.01f);
    assert(ActiveBoss() && !BossIncoming() && ActiveBoss()->tier == EnemyTier::DEATH_STAR);

    InitFleet(empire);
    asteroidsOn = true;
    for (int i = 0; i < 100; ++i) {
        wingLeaderChallenge = true;
        BeginWave(19);
        assert(GetWaveEvent() == WaveEvent::None);
        wingLeaderChallenge = false;
        asteroidsMode = true;
        BeginWave(7);
        assert(waveEvent == WaveEvent::None);
        asteroidsMode = false;
    }
    InitFleet(empire);
    for (auto& e : enemies) e = {};
    audioMuted = muted;
    enemiesOn = fleet;
    asteroidsOn = rocks;
    asteroidsMode = mode;
    wingLeaderChallenge = challenge;
    puts("Wave event probability, eligibility, survival cycles and ace roster passed");
}
