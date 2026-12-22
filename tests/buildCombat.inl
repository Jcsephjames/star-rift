void checkBuildCombat() {
    using riftGear::Kind;
    constexpr auto rare=UpgradeRarity::RARE, epic=UpgradeRarity::EPIC;
    const int previousShip=player.starshipType;
    riftGear::cardsEnabled=true;
    asteroidsMode=false;
    asteroidsOn=enemiesOn=true;
    player.SetStarshipType(kestrel.id);
    auto start=[] {
        game.InitGame();
        for (auto& enemy : enemies) enemy={};
        for (auto& rock : asteroids) rock={};
        player.position={500,300};
    };
    auto target=[](Vector2 position,float hp=1.f) -> ::Enemy& {
        auto& enemy=enemies[0];
        enemy={};
        enemy.active=true;
        enemy.ship=TieFighterShip;
        enemy.tier=EnemyTier::GRUNT;
        enemy.position=position;
        enemy.direction=270;
        enemy.radius=enemy.pose().radius();
        enemy.health=enemy.maxHealth=hp;
        return enemy;
    };

    // The Kestrel only earns a guard on a personal, lethal rear hit.
    start();
    enemySpawnTimer=asteroidSpawnTimer=-10;
    const Laser shot({800,300},{1,0},600,{5,10},10,800);
    auto rearHit=[&](const Laser& laser, float hp=10) {
        auto& victim=target(laser.position,hp);
        victim.direction=90;
        HitEnemyWithLaser(victim,laser,0);
    };
    player.ship.boostTimer=0;
    player.ship.boostStaller=true;
    rearHit(shot,31);
    assert(enemies[0].health==1 && GetEffectiveLaserDamageTaken(24)==24);
    assert(player.ship.boostTimer==25 && !player.ship.boostStaller);
    HitEnemyWithLaser(target(shot.position),shot,0);
    Laser escort=shot;
    escort.fromInterceptor=true;
    rearHit(escort);
    assert(GetEffectiveLaserDamageTaken(24)==24 && player.ship.boostTimer==25);
    player.ship.boostTimer=GetEffectiveBoostCapacity()-10;
    rearHit(shot);
    assert(GetEffectiveLaserDamageTaken(24)==12 && player.ship.boostTimer==GetEffectiveBoostCapacity());
    frame(KEY_P);
    frame();
    frame(KEY_P);
    earnOneDraft();
    frame();
    now+=1;
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen && runMods.kestrelGuardTime==2 && runMods.relayCleanTime==0);
    for (int i=0;i<60;++i) frame();
    rearHit(shot); // Refresh to two seconds, without stacking reduction or duration.
    for (int i=0;i<119;++i) frame();
    assert(GetEffectiveLaserDamageTaken(24)==12);
    frame();
    assert(GetEffectiveLaserDamageTaken(24)==24);

    // A kill during boost banks two seconds for that release only.
    start();
    enemySpawnTimer=asteroidSpawnTimer=-10;
    button=GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    frame();
    rearHit(shot);
    for (int i=0;i<30;++i) frame();
    assert(player.isBoosting && GetEffectiveLaserDamageTaken(24)==12);
    button=-1;
    frame();
    assert(!player.isBoosting && runMods.kestrelGuardTime==2);
    for (int i=0;i<60;++i) frame();
    button=GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    for (int i=0;i<59;++i) frame();
    assert(player.isBoosting && runMods.kestrelGuardTime>0);
    button=-1;
    frame();
    assert(GetEffectiveLaserDamageTaken(24)==24);
    rearHit(shot);
    start();
    assert(GetEffectiveLaserDamageTaken(24)==24);
    runMods.campaignHull=100;
    rearHit(shot);
    assert(runMods.kestrelGuardTime==0);
    player.SetStarshipType(sootMoth.id);
    start();
    rearHit(shot);
    assert(runMods.kestrelGuardTime==0);
    player.SetStarshipType(kestrel.id);
    std::puts("Kestrel tailshot guard, boost release, pause, draft, expiry and restart passed");

    // A Relay run also earns the faction bonus on hulls other than the Kestrel.
    player.SetStarshipType(lifelineId);
    start();
    enemySpawnTimer=asteroidSpawnTimer=-20;
    const int baseline=GetEffectiveDamage();
    auto trySecondSlide=[] {
        frame(KEY_X);
        assert(player.travelVelocity.x>200);
        for (int i=1;i<53;++i) frame();
        frame(KEY_Z); // 0.883 s after starting the first slide.
        return player.travelVelocity.x < -200;
    };
    assert(trySecondSlide());
    for (int i=54;i<479;++i) frame();
    assert(GetEffectiveDamage()==baseline && RelayWeaponMultiplier()==1);
    frame();
    assert(GetEffectiveDamage()==int(std::round(baseline*1.15f)));
    assert(std::abs(GetEffectiveEquipmentDamage(100)-115)<.001f);
    assert(std::abs(GetEffectiveBladeDamage(100)-115)<.001f);
    assert(std::abs(GetEffectiveOutgoingBlastDamage(100)-115)<.001f);
    assert(GetEffectiveOutgoingMeleeDamage(100)==100);
    runMods.pickupShield=3;
    ApplyLoggedDamage("test","",3,3);
    assert(RelayWeaponMultiplier()==1.15f);
    ApplyLoggedDamage("test","",1,1);
    assert(RelayWeaponMultiplier()==1 && runMods.relayCleanTime==0);
    player.ship.boostTimer=100;
    rearHit(shot);
    assert(player.ship.boostTimer==125 && !runMods.kestrelGuardTime);
    runMods.boostDisabled=true;
    rearHit(shot);
    assert(player.ship.boostTimer==125);
    wingLeaderChallenge=true;
    start();
    assert(!trySecondSlide());
    player.ship.boostTimer=100;
    rearHit(shot);
    UpdateShipPassives(10);
    assert(player.ship.boostTimer==100 && runMods.relayCleanTime==0);
    wingLeaderChallenge=false;
    player.SetStarshipType(kestrel.id);
    std::puts("Relay tailshots, clean flight damage, shield handling and dodge recovery passed");

    // Redline responds to current hull in both directions, including recovery.
    start();
    const int baseShot=GetEffectiveDamage();
    ApplyRunUpgrade(UPGRADE_REDLINE,epic);
    player.life=player.maxHealth*3.f/10.f;
    assert(GetEffectiveDamage()==baseShot && GetEffectiveOutgoingMeleeDamage(100)==100);
    assert(GetEffectiveOutgoingBlastDamage(100)==100);
    player.life-=1;
    assert(GetEffectiveDamage()==int(std::round(1.35f*baseShot)));
    assert(std::abs(GetEffectiveOutgoingMeleeDamage(100)-135)<.001f);
    assert(std::abs(GetEffectiveOutgoingBlastDamage(100)-135)<.001f);
    player.life=player.maxHealth;
    assert(GetEffectiveDamage()==baseShot && GetEffectiveOutgoingBlastDamage(100)==100);
    player.maxHealth=100;
    player.life=30;
    assert(!RedlineActive()); // Exactly 30% must not round into the low-hull bonus.

    // Only credited ship kills build fire rate or return boost.
    start();
    ApplyRunUpgrade(UPGRADE_RELENTLESS,epic);
    ApplyRunUpgrade(UPGRADE_ADRENALINE,rare);
    player.ship.boostTimer=player.ship.maxBoost-20;
    const Vector2 far{800,300};
    DamageEnemyWithBomb(target(far),10,true);
    assert(!runMods.relentlessStacks && player.ship.boostTimer==player.ship.maxBoost-20);
    const Laser bolt(far,{1,0},600,{5,10},10,800);
    HitEnemyWithLaser(target(far),bolt,0);
    assert(runMods.relentlessStacks==1 && player.ship.boostTimer==player.ship.maxBoost-5);
    assert(std::abs(GetPrimaryFireRateScale(false)-1.05f)<.001f);
    for (int i=0;i<10;++i) HitEnemyWithLaser(target(far),bolt,0);
    assert(runMods.relentlessStacks==10 && player.ship.boostTimer==player.ship.maxBoost);
    assert(GetPrimaryFireRateScale(false)==1.5f && GetPrimaryFireRateScale(true)==.75f);
    player.ship.boostTimer=0;
    player.ship.boostStaller=true;
    HitEnemyWithLaser(target(far),bolt,0);
    assert(!player.ship.boostStaller && player.ship.boostTimer==15);
    runMods.pickupShield=3;
    ApplyLoggedDamage("test","",3,3);
    assert(runMods.relentlessStacks==10 && player.life==player.maxHealth);
    ApplyLoggedDamage("test","",1,1);
    assert(!runMods.relentlessStacks && GetPrimaryFireRateScale(false)==1);

    // A real blade kill heals once. Cutting rocks gives no healing or streak.
    start();
    ApplyRunUpgrade(riftGear::id(Kind::Blades),UpgradeRarity::COMMON);
    ApplyRunUpgrade(UPGRADE_VAMPIRIC_BLADES,epic);
    ApplyRunUpgrade(UPGRADE_RELENTLESS,epic);
    assert(riftGear::activate(0));
    const auto cutter=Vector2Add(player.position,riftGear::BladeOrbit(player.pose()).cutters[0].centre);
    player.life-=3;
    assert(AddAsteroidAt(cutter,{},SMALL,0)==0);
    asteroids[0].health=1;
    CheckAsteroidPlayerCollisions(.001f);
    assert(!asteroids[0].active && player.life==player.maxHealth-3 && !runMods.relentlessStacks);
    for (int i=0;i<2;++i) {
        auto& enemy=target(cutter);
        EnemyUpdateLoop(.001f);
        assert(!enemy.active && player.life==player.maxHealth-1+i);
    }
    assert(!runMods.pickupShield && runMods.relentlessStacks==2);
    const auto blades=riftGear::performance(riftGear::rack.slots[0]);
    assert(blades.kills==2 && blades.restored==3 && blades.uses==1);

    // A sustained collision cannot repeatedly grant Momentum. Fresh rams can.
    start();
    ApplyRunUpgrade(UPGRADE_MOMENTUM,rare);
    ApplyRunUpgrade(riftGear::id(Kind::Shield),UpgradeRarity::COMMON);
    assert(riftGear::activate(0));
    player.travelVelocity={300,0};
    auto& enemy=target({512,300},200);
    EnemyUpdateLoop(.001f);
    assert(enemy.health<200 && runMods.momentumStacks==1);
    assert(std::abs(GetEffectiveOutgoingMeleeDamage(100)-115)<.001f);
    EnemyUpdateLoop(.001f);
    assert(runMods.momentumStacks==1);
    enemy={};
    for (int i=0;i<5;++i) {
        player.position={500,300};
        player.velocity={};
        assert(AddAsteroidAt({512,300},{},SMALL,0)==0);
        asteroids[0].health=200;
        CheckAsteroidPlayerCollisions(.001f);
        asteroids[0]={};
    }
    assert(runMods.momentumStacks==5 && GetEffectiveOutgoingMeleeDamage(100)==175);
    const float remaining=runMods.momentumTime;
    frame(KEY_P);
    frame();
    frame(KEY_P);
    AddScrap(GetNextDraftScrapTarget());
    frame();
    assert(game.cardDraftOpen && runMods.momentumTime==remaining);
    now+=1;
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen && runMods.momentumTime==remaining);
    enemySpawnTimer=asteroidSpawnTimer=-10; // No random collisions during expiry.
    for (int i=0;i<299;++i) frame();
    assert(runMods.momentumStacks==5);
    frame();
    frame();
    assert(!runMods.momentumStacks && GetEffectiveOutgoingMeleeDamage(100)==100);
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Momentum, Vampiric Blades, Redline, Adrenaline and Relentless combat effects passed");
}
