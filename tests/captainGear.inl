void checkCaptainGear() {
    using namespace riftGear;
    const int previousShip=player.starshipType;
    cardsEnabled=true;
    asteroidsMode=false;
    asteroidsOn=enemiesOn=true;
    player.SetStarshipType(kestrel.id);
    auto start=[](Kind item) {
        game.InitGame();
        for (auto& enemy : enemies) enemy={};
        for (auto& rock : asteroids) rock={};
        assert(equip(item,1) && activate(0));
        updateCaptainGear(GetFrameTime());
    };
    auto shot=[](float dy) {
        InitLasers();
        const Vector2 from{player.position.x,player.position.y-160*dy};
        activeLasers.emplace_back(from,Vector2{0,dy},800,Vector2{5,10},7,800,true);
        UpdateLasers(.4f);
        CheckLaserCollisions();
    };
    // A bolt already in flight passes through the cloak and remains live.
    start(Kind::Cloak);
    shot(1);
    assert(activeLasers.size()==1 && player.life==player.maxHealth);
    tick(remaining(Kind::Cloak));
    shot(1);
    assert(activeLasers.empty() && player.life==player.maxHealth-7);

    start(Kind::Siege);
    shot(1);
    assert(activeLasers.empty() && player.life==player.maxHealth && !player.damageCooldown);
    shot(-1);
    assert(activeLasers.empty() && player.life==player.maxHealth-7);
    player.position={25,300};
    auto& target=enemies[0];
    target.active=true;
    target.ship=TieFighterShip;
    target.tier=EnemyTier::GRUNT;
    target.radius=target.pose().radius();
    target.position={gameWidth-80.f,300};
    target.health=target.maxHealth=27;
    enemies[1]=target;
    enemies[1].position={480,300};
    tick(remaining(Kind::Siege));
    updateCaptainGear(GetFrameTime());
    assert(!target.active && currentRun.kills==1 && enemies[1].health==27);
    // Expiry fires once. A replacement before expiry must discard the charge.
    enemies[1].position=target.position;
    updateCaptainGear(GetFrameTime());
    assert(enemies[1].health==27);
    tick(cooldown(Kind::Siege));
    assert(activate(0));
    updateCaptainGear(GetFrameTime());
    shot(1);
    rack.slots[0]={Kind::Cloak,1,0};
    updateCaptainGear(GetFrameTime());
    assert(enemies[1].health==27);

    start(Kind::Swarm);
    player.position={25,300};
    const Vector2 nearDrop{gameWidth-100.f,300}, farDrop{480,300};
    SpawnScrapPickup(nearDrop,20,{},"test","swarm");
    SpawnScrapPickup(farDrop,20,{},"test","distant");
    SpawnHealthPickup(nearDrop,10,{});
    runMods.scrapMult=1.2f;
    updateCaptainGear(GetFrameTime());
    assert(currentRun.draftScrap==30 && runMods.pickupShield==2 && runMods.pickupShieldTime==2);
    assert(!NearestScrapPickup(nearDrop,10) && NearestRepairPickup(nearDrop,10));
    assert(NearestScrapPickup(farDrop,10));
    assert(AbsorbShieldDamage(1)==0 && runMods.pickupShield==1);
    UpdateOverhealShield(2);
    assert(!runMods.pickupShield);
    tick(remaining(Kind::Swarm));
    player.position=farDrop;
    UpdateScrapPickups(GetFrameTime());
    assert(currentRun.totalScrap==54 && currentRun.draftScrap==54 && !runMods.pickupShield);
    assert(performance(rack.slots[0]).scrap==30); // The pilot collected the other 24.
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Phase Cloak, directional Siege Field, discharge and Salvage Swarm passed");
}
