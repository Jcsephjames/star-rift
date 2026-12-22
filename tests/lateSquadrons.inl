// Use the live clock, portal, formation and drops rather than a duplicate spawn table.
static void CheckLateSquadrons() {
    const bool muted = audioMuted, enabled = enemiesOn, rocks = asteroidsOn;
    const auto difficulty = runDifficulty;
    audioMuted = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    runDifficulty = RiftDifficulty::RIFT;
    runMods = {};
    currentRun.time = 300;
    player.position = {gameWidth*.5f,gameHeight*.5f};
    SetRandomSeed(347);
    auto start = [](int wave, const RiftFleet& fleet) {
        InitFleet(fleet);
        for (auto& ship : enemies) ship = {};
        BeginWave(wave);
    };

    // Ordinary early encounters and late asteroid fields still get a single ship.
    for (int wave : {9,12,18}) {
        start(wave,rebellion);
        waveEvent = wave > 10 ? WaveEvent::AsteroidField : WaveEvent::None;
        EnemySpawnTimer(2.f);
        assert(pendingSpawn.active && pendingSpawn.formation.count == 0);
        UpdatePendingSpawn(1.5f);
        assert(CountActiveEnemies() == 1);
    }

    std::set<int> counts;
    std::set<EnemyTier> leaders;
    std::set<bool> sides;
    int repairDrops = 0, ordinaryKills = 0;
    for (const auto& fleet : {empire,rebellion,OutcastFleet("Jackdaw Ace")}) {
        for (int wave : {11,12,13,14,16,17,18,19,31,36}) {
            start(wave,fleet);
            const bool early = GetRiftCycleWave(wave) < RIFT_ADMIRAL_WAVE;
            const int min = early ? 3 : 4;
            const float wait = early ? 5.f : 4.5f;
            EnemySpawnTimer(wait-.1f);
            assert(!pendingSpawn.active);
            EnemySpawnTimer(.11f);
            const int n = pendingSpawn.formation.count;
            assert(pendingSpawn.active && !pendingSpawn.isBossSpawn && !IncomingRaiderCount());
            assert(n>=min && n<=(early ? 5 : 6));
            assert(Near(pendingSpawn.warningDuration,1.5f));
            const bool left = pendingSpawn.spawnLeft;
            counts.insert(n); sides.insert(left);
            UpdatePendingSpawn(1.4f);
            assert(CountActiveEnemies()==0);
            UpdatePendingSpawn(.11f);
            assert(CountActiveEnemies()==n && !pendingSpawn.active);
            auto& lead = enemies[0];
            leaders.insert(lead.tier);
            assert(lead.tier==EnemyTier::RARE || lead.tier==EnemyTier::ELITE);
            for (int i=0;i<n;++i) {
                const auto& ship = enemies[i];
                assert(ship.ship.allegiance==fleet.grunt->allegiance && ship.enteringScreen);
                assert(ship.squadronWingman==(i>0) && Near(ship.formationTime,2.f));
                if (i) assert(ship.ship.type==fleet.grunt->type && ship.tier==EnemyTier::GRUNT);
                assert(Near(ship.direction,left ? 90.f : 270.f));
                assert(ship.position.y>ship.radius && ship.position.y<gameHeight-ship.radius);
                for (int j=0;j<i;++j) assert(Vector2Distance(ship.position,enemies[j].position)>90);
            }
            for (int i=0;i<16;++i) EnemyUpdateLoop(.125f);
            for (int i=0;i<n;++i) {
                const auto& ship = enemies[i];
                assert(!ship.enteringScreen && ship.formationTime<=0 && !ship.volleyCount);
                assert(ship.position.x>ship.radius && ship.position.x<gameWidth-ship.radius);
            }
            InitScrapPickups();
            for (int i=0;i<2;++i) {
                auto& ship = enemies[i];
                DamageEnemyWithBomb(ship,ship.health,true);
                const auto* scrap = NearestScrapPickup(ship.position,5);
                const auto* repair = NearestRepairPickup(ship.position,5);
                assert(scrap && scrap->amount==(i ? 10 : GetEnemyScrapDrop(ship.tier)));
                ++ordinaryKills;
                if (!repair) continue;
                ++repairDrops;
                assert(Near(repair->healthValue,i ? 2.5f : float(rift::fighterStats(ship.tier).repair)));
                if (i) {
                    const auto oldPosition=player.position;
                    player.position=ship.position;
                    player.life=player.maxHealth-10;
                    UpdatePickups(0);
                    assert(Near(player.life,player.maxHealth-7.5f));
                    player.position=oldPosition;
                }
            }
        }
    }
    assert(counts.size()==4 && leaders.size()==2 && sides.size()==2);
    assert(ordinaryKills > 0 && repairDrops == ordinaryKills);
    InitPickups();
    const Vector2 repairSite{150,150};
    SpawnHealthPickup(repairSite,5,{});
    UpdatePickups(29);
    assert(NearestRepairPickup(repairSite,5));
    UpdatePickups(1.1f);
    assert(!NearestRepairPickup(repairSite,5));

    for (bool equipment : {false,true}) for (auto mode : {RiftDifficulty::RIFT,RiftDifficulty::SURGE,RiftDifficulty::COLLAPSE}) {
        runDifficulty=mode;
        riftGear::reset(equipment);
        start(16,empire);
        const int cap=12+int(mode)+(equipment ? 2 : 0);
        for (int i=0;i<cap-3;++i) enemies[i].active=true;
        const float wait=6.f/GetDifficultySpawnMultiplier()-1.5f;
        EnemySpawnTimer(wait+.01f);
        assert(!pendingSpawn.active); // Three openings cannot fit a wave 16 squadron.
        enemies[0].active=false;
        EnemySpawnTimer(.01f);
        assert(pendingSpawn.active && pendingSpawn.formation.count==4);
        UpdatePendingSpawn(1.5f);
        assert(CountActiveEnemies()==cap);
        EnemySpawnTimer(wait+.01f);
        assert(!pendingSpawn.active);
        // The station joins a full patrol without displacing any fighters.
        BeginWave(RIFT_FINALE_WAVE);
        EnemySpawnTimer(0);
        assert(CountActiveEnemies()==cap && pendingSpawn.spawnAtArenaCenter);
        UpdatePendingSpawn(4.5f);
        assert(CountActiveEnemies()==cap+1 && enemies[cap].tier==EnemyTier::DEATH_STAR);
    }
    start(13,rebellion);
    EnemySpawnTimer(27.f);
    assert(!pendingSpawn.active); // Don't open a formation too late to clear the edge.
    start(13,rebellion);
    EnemySpawnTimer(6.f);
    assert(pendingSpawn.active && pendingSpawn.formation.count>=3);
    BeginWave(14);
    waveEvent=WaveEvent::AsteroidField;
    EnemySpawnTimer(.01f);
    UpdatePendingSpawn(1.5f);
    assert(!CountActiveEnemies() && !pendingSpawn.active);
    runDifficulty=difficulty;
    riftGear::reset(false);
    audioMuted=muted; enemiesOn=enabled; asteroidsOn=rocks;
    puts("Late Rift squadrons, entry spacing, reward pacing and active caps passed");
}
