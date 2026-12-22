void checkPlayingDead() {
    using namespace riftGear;
    const int previousShip = player.starshipType;
    const bool previousCards = cardsEnabled;
    const bool previousWing = wingLeaderChallenge, previousRocks = asteroidsOn;
    const bool previousFighters = enemiesOn, previousAsteroids = asteroidsMode;
    auto& fighter = enemies[0];
    auto setup = [&] {
        enemySpawnTimer = -10;
        for (auto& e : enemies) e = {};
        player.position = {500,500};
        player.life = player.maxHealth * .39f;
        fighter.active = true;
        fighter.ship = TieFighterShip;
        fighter.radius = fighter.pose().radius();
        fighter.position = {200,500};
        fighter.health = fighter.maxHealth = 100;
        fighter.playstyle = EnemyPlaystyle::PURSUE;
    };
    auto start = [&](bool cards = true, int ship = shrike.id, bool wing = false) {
        enemiesOn = true;
        asteroidsMode = asteroidsOn = false;
        wingLeaderChallenge = wing;
        cardsEnabled = cards;
        player.SetStarshipType(ship);
        game.InitGame();
        setup();
    };
    auto pickup = [] {
        const auto before = currentRun.totalScrap;
        SpawnScrapPickup(player.position,5,{},"test","salvage");
        UpdateScrapPickups(GetFrameTime());
        assert(currentRun.totalScrap > before);
    };
    auto targets = [&](Vector2 p) {
        const auto target = DecoyTarget(fighter);
        return target && Vector2Distance(target->position,p) < .001f;
    };

    // Check the percentage against upgraded hull and the exact 300 m boundary.
    // Moving the fighter into range after a failed pickup cannot reveal a wreck.
    start(false);
    player.maxHealth = 150;
    player.life = 60;
    pickup();
    assert(!DecoyTarget(fighter));
    player.life = 59;
    AddScrap(1);
    assert(!DecoyTarget(fighter));
    fighter.position.x = 199;
    pickup();
    fighter.position.x = 200;
    assert(!DecoyTarget(fighter));
    const auto wreck = player.position;
    pickup();
    assert(targets(wreck) && !rack.count);
    fighter.position.x = 199;
    assert(!DecoyTarget(fighter));
    fighter.position.x = 200;
    player.position.x = 70;
    frame();
    assert(fighter.trackingDecoy && fighter.direction > 0 && fighter.direction < 90);
    assert(targets(wreck));

    // A new pickup cannot move or refresh the wreck, or shorten its cooldown.
    // Test the clock independently of AI movement at two refresh rates.
    for (const int hz : {60,240}) {
        start();
        pickup();
        player.position.x -= 50;
        UpdateShipPassives(1.f);
        pickup();
        for (int i=1; i<hz; ++i) UpdateShipPassives(1.f/hz);
        assert(targets(wreck));
        UpdateShipPassives(1.f/hz);
        assert(!DecoyTarget(fighter));
        pickup();
        for (int i=1; i<8*hz; ++i) UpdateShipPassives(1.f/hz);
        pickup();
        assert(!DecoyTarget(fighter));
        UpdateShipPassives(1.f/hz);
        pickup();
        assert(targets(player.position));
    }

    start();
    assert(!DecoyTarget(fighter)); // A fresh run discards an active wreck.
    pickup();
    frame(KEY_P);
    for (int i=0; i<125; ++i) frame();
    frame(KEY_P);
    earnOneDraft();
    for (int i=0; i<125; ++i) frame();
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen && targets(wreck));
    UpdateShipPassives(2.5f); // Carry excess time through the expiry boundary.
    UpdateShipPassives(7.5f);
    player.life = 30;
    pickup();
    assert(targets(wreck));

    // Neither a wave leader nor an arriving or inactive fighter can waste it.
    start(true,shrike.id,true);
    for (auto tier : {EnemyTier::WING_LEADER,EnemyTier::FALCON,EnemyTier::ADMIRAL,EnemyTier::DEATH_STAR}) {
        fighter.tier = tier;
        pickup();
    }
    fighter.tier = EnemyTier::RARE;
    fighter.active = false;
    pickup();
    fighter.active = fighter.enteringScreen = true;
    pickup();
    fighter.enteringScreen = false;
    fighter.formationTime = 1;
    pickup();
    fighter.formationTime = 0;
    assert(!DecoyTarget(fighter));
    pickup();
    assert(targets(wreck));
    fighter.tier = EnemyTier::WING_LEADER;
    assert(!DecoyTarget(fighter));

    // Use the drone's actual pickup location across the seam, and the hull
    // percentage before the same Salvage Bay pickup heals us above 40%.
    start();
    assert(equip(Kind::Scrap,1) && equip(Kind::Repair,1) && combine(Fusion::SalvageBay));
    const Vector2 drop{20,500};
    fighter.position = {gameWidth-100.f,500};
    SpawnScrapPickup(drop,20,{},"test","drone");
    CollectDroneScrap(NearestScrapPickup(drop,50));
    assert(currentRun.totalScrap==23 && player.life>40 && targets({gameWidth+20.f,500}));

    // The fitted beacon takes precedence and remains on its own clock.
    for (bool beaconFirst : {true,false}) {
        start();
        assert(equip(Kind::Decoy,1));
        if (!beaconFirst) pickup();
        assert(activate(0));
        rack.beacon = {310,500};
        if (beaconFirst) pickup();
        assert(targets(rack.beacon) && remaining(Kind::Decoy)==3);
        tick(3.f);
        assert(bool(DecoyTarget(fighter)) == !beaconFirst);
    }

    // Cloaking saves the wreck for the next pickup. Once deployed, it only
    // redirects aim, so a bolt already heading for the Shrike still hits.
    start();
    assert(equip(Kind::Cloak,1) && activate(0));
    pickup();
    tick(remaining(Kind::Cloak));
    assert(!DecoyTarget(fighter));
    InitLasers();
    const auto hull = player.life;
    const Vector2 from{player.position.x,player.position.y-160};
    activeLasers.emplace_back(from,Vector2{0,1},800,Vector2{5,10},7,800,true);
    pickup();
    assert(targets(wreck));
    UpdateLasers(.4f);
    CheckLaserCollisions();
    assert(activeLasers.empty() && player.life == hull-7 && targets(wreck));

    start(true,magpie.id);
    pickup();
    assert(!DecoyTarget(fighter));
    start();
    asteroidsMode = true;
    pickup();
    assert(!DecoyTarget(fighter));
    asteroidsMode = false;
    Profile profile;
    profile.faction = Faction::Outcasts;
    std::swap(profile.berths[0].craft,profile.berths[1].craft);
    startRaiderHunt(profile);
    setup();
    assert(player.ship.type == shrike.id);
    pickup();
    assert(!DecoyTarget(fighter));
    endRaiderHunt(true);
    cardsEnabled = previousCards;
    wingLeaderChallenge = previousWing;
    asteroidsOn = previousRocks;
    enemiesOn = previousFighters;
    asteroidsMode = previousAsteroids;
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Shrike Playing Dead hull, range, timers, targeting, drones and mode isolation passed");
}
