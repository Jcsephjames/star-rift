void checkRiftMelee() {
    using riftGear::Kind;
    riftGear::cardsEnabled=true;
    asteroidsMode=false;
    asteroidsOn=enemiesOn=true;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    for (auto& rock : asteroids) rock={};
    for (auto& enemy : enemies) enemy={};
    riftGear::equip(Kind::Blades,1);
    riftGear::equip(Kind::Shield,1);
    auto& mods=riftGear::rack.mods;
    mods.bloodthirsty=mods.overclock=true;
    assert(riftGear::activate(0));
    const auto& blades=riftGear::rack.slots[0];
    const float initialCharge=blades.recharge;
    player.position={gameWidth-12.f,300};
    const riftGear::BladeOrbit orbit(player.pose());
    const Vector2 across{orbit.radius-12,300};
    auto& target=enemies[0];
    target.active=true;
    target.ship=TieFighterShip;
    target.tier=EnemyTier::GRUNT;
    target.radius=target.pose().radius();
    target.position=across;
    target.healthDrop=5;
    runMods.meleeDamageMult=1.5f;
    const float hit=GetEffectiveOutgoingMeleeDamage(riftGear::bladeDamage(1));
    target.health=target.maxHealth=2*hit;
    EnemyUpdateLoop(.001f);
    assert(target.active && target.health==hit && !target.collisionDamageCooldown);
    EnemyUpdateLoop(.001f);
    assert(target.health==hit);
    // A new cutter passes the same point a third of a revolution later.
    constexpr float interval=1.f/(3*1.25f);
    currentRun.time+=interval;
    riftGear::tick(interval);
    const float beforeKill=blades.left;
    EnemyUpdateLoop(.001f);
    assert(!target.active && currentRun.kills==1);
    assert(std::abs(blades.left-beforeKill-.5f)<.001f && blades.recharge==initialCharge-1);
    assert(std::abs(riftGear::elapsed(Kind::Blades)-interval)<.001f);
    const auto* shipDrop=NearestScrapPickup(across,20);
    assert(shipDrop && shipDrop->amount==rift::scrapDrop(EnemyTier::GRUNT));
    InitScrapPickups();
    assert(AddAsteroidAt(across,{},SMALL,0)==0);
    CheckAsteroidPlayerCollisions(.001f);
    const auto* rockDrop=NearestScrapPickup(across,20);
    assert(!asteroids[0].active && rockDrop && rockDrop->amount==GetAsteroidScrapDrop(SMALL));

    // Only an extended orbit reaches this rock across the seam. A sixth
    // cutter hits it again in half the time of the original three.
    const Vector2 farSide{across.x+36,across.y};
    assert(AddAsteroidAt(farSide,{},SMALL,0)==0);
    auto& rock=asteroids[0];
    rock.radius=12;
    rock.health=2*hit;
    CheckAsteroidPlayerCollisions(.001f);
    assert(rock.health==2*hit);
    mods.orbit=36;
    mods.extraBlades=3;
    const riftGear::BladeOrbit full(player.pose());
    assert(full.count==6 && std::abs(full.radius-orbit.radius-36)<.001f);
    assert(riftGear::meleeExtent(player.pose())>full.radius+6);
    CheckAsteroidPlayerCollisions(.001f);
    assert(rock.active && rock.health==hit);
    currentRun.time+=interval/2;
    riftGear::tick(interval/2);
    CheckAsteroidPlayerCollisions(.001f);
    assert(!rock.active && blades.recharge==initialCharge-1);
    assert(std::abs(blades.left-(beforeKill+.5f-interval/2))<.001f);

    // A protected ram still damages the target and cannot grant laser immunity.
    riftGear::tick(blades.left);
    mods.ramPercent=25;
    assert(riftGear::shieldRamMultiplier()==1);
    assert(!riftGear::active(Kind::Blades) && riftGear::activate(1));
    const float hp=player.life;
    player.position={500,300};
    player.travelVelocity={300,0};
    const float ram=GetEffectiveOutgoingMeleeDamage(player.ship.ComputeMeleeDamage(300))*1.25f;
    assert(AddAsteroidAt({512,300},{},SMALL,0)==0);
    rock.health=ram-1;
    CheckAsteroidPlayerCollisions(.001f);
    assert(player.life==hp && !player.damageCooldown && !rock.active && blades.recharge==initialCharge-1);
    target.active=true;
    target.position={512,300};
    target.health=target.maxHealth=200;
    target.direction=270;
    EnemyUpdateLoop(.001f);
    assert(player.life==hp && !player.damageCooldown && std::abs(target.maxHealth-target.health-ram)<.001f);
    target.active=false;
    InitLasers();
    activeLasers.emplace_back(Vector2{player.position.x,200},Vector2{0,1},600,
                              Vector2{5,10},7,800,true);
    UpdateLasers(.35f);
    CheckLaserCollisions();
    assert(player.life==hp-7);
    player.position={500,300};
    player.velocity={};
    target={};
    target.active=true;
    target.ship=TieFighterShip;
    target.radius=target.pose().radius();
    target.position={512,300};
    target.direction=270;
    target.health=target.maxHealth=ram-1;
    const float shieldCharge=riftGear::rack.slots[1].recharge;
    EnemyUpdateLoop(.001f);
    assert(!target.active && currentRun.kills==2 && blades.recharge==initialCharge-2);
    assert(riftGear::rack.slots[1].recharge==shieldCharge-1);
    riftGear::tick(riftGear::duration(Kind::Shield,1));
    assert(riftGear::shieldRamMultiplier()==1);
    player.position={500,300};
    player.velocity={};
    player.damageCooldown=0;
    assert(AddAsteroidAt({512,300},{},SMALL,0)==0);
    CheckAsteroidPlayerCollisions(.001f);
    assert(player.life<hp-7);
    std::puts("Orbital blade hits, wrapped drops and timed impact protection passed");
}

void checkPhase() {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    const auto& fire = *perkCard(int(Perk::PhaseFire));
    assert(fire.rarity == UpgradeRarity::EPIC && !applyPerk(fire));
    assert(equip(Kind::Shield,1) && equip(Kind::Repair,1) &&
           equip(Kind::Blades,1) && equip(Kind::Scrap,1));
    offerCapture(RIFT_ADMIRAL_WAVE,captainHolt);
    chooseCapture(2);
    assert(capture.page == CapturePage::Replace && capture.item == Kind::Phase);
    backCapture();
    assert(capture.item == Kind::Drive);
    chooseCapture(2);
    chooseCapture(3);
    assert(level(Kind::Phase) == 1 && binding(Kind::Phase) == 2);
    rack.slots[slotFor(Kind::Repair)].recharge = 100.f;

    for (auto& enemy : enemies) enemy = {};
    player.timeSinceLastShot = GetEffectiveShotCooldown();
    runMods.passiveLaserInterval = .75f;
    runMods.passiveLaserTimer = .75f;
    frame(KEY_THREE);
    assert(active(Kind::Phase) && remaining(Kind::Phase) == 2.f);
    assert(find(Kind::Phase)->recharge == 10.f && !activate(3));
    assert(activeLasers.empty() && runMods.passiveLaserTimer == .75f);

    auto& station = enemies[0];
    station.active = true;
    station.ship = DeathStarShip;
    station.tier = EnemyTier::DEATH_STAR;
    station.playstyle = EnemyPlaystyle::BOSS_STATION;
    station.position = {gameWidth*.5f,gameHeight*.5f};
    station.radius = station.pose().radius();
    station.health = station.maxHealth = 2200;
    player.position = station.position;
    player.travelVelocity = {300,0};
    player.velocity = {};
    const float fullHull = player.life;
    EnemyUpdateLoop(.001f);
    assert(FindPlayerEnemyOverlap());
    assert(player.velocity.x == 0 && player.travelVelocity.x == 300);
    assert(player.life == fullHull && station.health == station.maxHealth);

    activeLasers.emplace_back(Vector2{player.position.x,player.position.y-80},Vector2{0,1},
                              600,Vector2{5,10},7,800,true);
    UpdateLasers(.25f);
    CheckLaserCollisions();
    assert(player.life == fullHull - 7);
    rack.mods.overclock = true;
    assert(activate(0));
    equipmentKill(Kind::Shield);
    assert(find(Kind::Phase)->recharge == 10.f && find(Kind::Shield)->recharge == 9.f);

    // End Phase inside the station even with Impact Shield up.
    runMods.passiveLaserInterval = 0;
    tick(remaining(Kind::Phase) - GetFrameTime() * .5f);
    frame();
    assert(!active(Kind::Phase) && !FindPlayerEnemyOverlap());
    assert(player.life == fullHull * .5f - 7 && station.health == station.maxHealth);
    assert(find(Kind::Phase)->recharge > 9.98f && !activate(3));
    assert(!activeLasers.empty());

    // The phase shot timer runs at 10% per card, with a cap at the normal rate.
    assert(applyPerk(fire) && applyPerk(fire));
    tick(10.f);
    assert(activate(3));
    assert(std::abs(phaseFireRateScale() - .2f) < .001f);
    InitLasers();
    player.timeSinceLastShot = GetEffectiveShotCooldown() * .9f;
    player.Update(GetEffectiveShotCooldown() * .3f);
    assert(activeLasers.empty());
    player.Update(GetEffectiveShotCooldown() * .3f);
    assert(!activeLasers.empty());
    for (int stack = 2; stack < 10; ++stack) assert(applyPerk(fire));
    assert(phaseFireRateScale() == 1.f && !applyPerk(fire));

    // Wrapped rocks stay solid after Phase ends and do not receive ram damage.
    for (auto& enemy : enemies) enemy = {};
    asteroidsOn = true;
    for (auto& rock : asteroids) rock = {};
    player.position = {gameWidth-1.f,gameHeight*.5f};
    player.life = fullHull;
    const int rock = AddAsteroidAt({1.f,player.position.y},{},SMALL,0);
    assert(rock >= 0 && FindPlayerAsteroidOverlap());
    const float rockHull = asteroids[rock].health;
    CheckAsteroidPlayerCollisions(.001f);
    assert(player.life == fullHull && asteroids[rock].health == rockHull);
    assert(FindPlayerAsteroidOverlap());
    tick(remaining(Kind::Phase) - GetFrameTime() * .5f);
    frame();
    assert(!FindPlayerAsteroidOverlap() && player.life == fullHull * .5f);
    assert(asteroids[rock].health == rockHull);

    // Clear space at expiry is safe.
    asteroids[rock].active = false;
    tick(10.f);
    assert(activate(3));
    tick(remaining(Kind::Phase) - GetFrameTime() * .5f);
    frame();
    assert(!active(Kind::Phase) && player.life == fullHull * .5f);

    assert(applyPerk(*perkCard(int(Perk::PhaseCycle))) && cooldown(Kind::Phase) == 8.5f);
    assert(applyPerk(*perkCard(int(Perk::PhaseWindow))) && duration(Kind::Phase,1) > 2.14f);
    std::puts("Phase collision bypass, exit damage, laser fire and stacking cards passed");
}
