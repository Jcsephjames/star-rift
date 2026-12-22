// Exercise the real rack, input path and damage routines without a window.
void checkHullFusions(int hull,bool reverse) {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    wingLeaderChallenge = asteroidsMode = asteroidsOn = false;
    auto setup = [=](Fusion f) {
        player.SetStarshipType(hull);
        game.InitGame();
        for (auto& e : enemies) e={};
        for (auto& a : asteroids) a={};
        enemySpawnTimer = -10;
        reset(true);
        const auto& pair = fusionRecipes[int(f)];
        assert(equip(reverse ? pair.partner : pair.primary,1));
        assert(equip(reverse ? pair.primary : pair.partner,1));
        assert(combine(f) && rack.count==1);
        assert(binding(pair.partner)==-1);
    };
    auto target = [](int i,Vector2 pos) -> ::Enemy& {
        auto& e=enemies[i];
        e={};
        e.active=true;
        e.position=pos;
        e.ship=TieFighterShip;
        e.tier=EnemyTier::GRUNT;
        e.radius=e.pose().radius();
        e.health=e.maxHealth=500;
        return e;
    };
    auto fire=[] {
        button=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
        frame();
        button=-1;
    };

    setup(Fusion::SingularityMine);
    fire();
    assert(active(Kind::Gravity) && rack.mines.empty());
    auto& victim=target(0,Vector2Add(rack.well,{250,0}));
    pullIntoWell(victim,.5f);
    assert(Vector2Distance(victim.position,rack.well)<1 && victim.health==500);
    tick(remaining(Kind::Gravity)-.001f);
    frame();
    const auto expected=500-GetEffectiveEquipmentDamage(singularityDamage(1)*factionPassives::explosiveMultiplier());
    assert(!active(Kind::Gravity) && victim.health==expected);
    frame();
    assert(victim.health==expected);

    setup(Fusion::SolarEngine);
    assert(!activate(0) && level(Kind::Overdrive));
    player.isBoosting=true;
    const auto exhaust=Vector2Subtract(player.position,Vector2Scale(player.pose().forward,player.pose().radius()));
    auto& edge=target(0,Vector2Add(exhaust,{54,0}));
    UpdateFlameTrail(.01f);
    assert(edge.health==500);
    player.isBoosting=false;
    player.position.x+=150;
    UpdateFlameTrail(.8f);
    assert(edge.health==500-GetEffectiveEquipmentDamage(solarDamage(1)));

    setup(Fusion::Juggernaut);
    fire();
    assert(active(Kind::Shield) && !active(Kind::Blades));
    player.travelVelocity={300,0};
    const float before=player.life;
    assert(AddAsteroidAt(Vector2Add(player.position,{12,0}),{},SMALL,0)==0);
    asteroids[0].collisionDamageCooldown=.1f; // The rock can still trigger a fresh shield impact.
    CheckAsteroidPlayerCollisions(.001f);
    assert(active(Kind::Blades) && player.life==before);
    assert(BladeOrbit(player.pose()).count>bladeCount());

    // Steer after pressing fire. Check that all targets along the final
    // heading are hit, even on the Sickle, which has no stock laser.
    setup(Fusion::RailCannon);
    fire();
    assert(active(Kind::Sniper) && remaining(Kind::Sniper)==railChargeSeconds);
    player.direction=90;
    for (int i=0;i<5;++i) target(i,Vector2Add(player.position,{600.f-86.f*i,0}));
    tick(remaining(Kind::Sniper)-.001f);
    for (int i=0;i<5;++i) assert(enemies[i].health==500);
    enemies[4].health=1;
    frame();
    assert(!active(Kind::Sniper) && enemies[0].health==500);
    for (int i=1;i<5;++i) assert(enemies[i].health<500);
    assert(performance(rack.slots[0]).kills==1 && performance(rack.slots[0]).uses==1);

    setup(Fusion::SalvageBay);
    player.life=player.maxHealth-7;
    SpawnScrapPickup(player.position,10,{},"test","");
    UpdateScrapPickups(.01f);
    assert(player.life==player.maxHealth-5);
    SpawnScrapPickup(player.position,10,{},"test","");
    CollectDroneScrap(NearestScrapPickup(player.position,20));
    assert(player.life==player.maxHealth-3);
    fire();
    const auto left=remaining(Kind::Scrap);
    component(Kind::Repair)->recharge=0;
    updateDrones(.01f);
    assert(player.life==player.maxHealth && remaining(Kind::Scrap)==left);
    assert(performance(rack.slots[0]).restored==7);
    assert(find(Kind::Repair)->recharge==cooldown(Kind::Repair));

    setup(Fusion::TrojanBeacon);
    AddBombCapacity(2);
    const int beforeBeacon=GetBombAmmo();
    fire();
    auto& decoyTarget=target(0,rack.beacon);
    tick(remaining(Kind::Decoy)-.001f);
    assert(active(Kind::Decoy) && decoyTarget.health==500);
    frame();
    assert(!active(Kind::Decoy) && decoyTarget.health<500);
    const float after=decoyTarget.health;
    frame();
    assert(decoyTarget.health==after && GetBombAmmo()==beforeBeacon);

    // Both escorts launch independently of the player's facing or input.
    setup(Fusion::CarrierGroup);
    fire();
    assert(active(Kind::Interceptors));
    // Patrol with no locks first. Neither escort should have spent a round.
    for (int i=0;i<20;++i) updateInterceptors(GetFrameTime());
    target(0,{gameWidth*.40f,350});
    target(1,{gameWidth*.60f,350});
    for (int i=0;i<85;++i) {
        updateInterceptors(GetFrameTime());
        updateMissiles(GetFrameTime());
    }
    // Laser collisions are never processed in this loop. Each target must
    // receive both missiles from its own escort, even with no further input.
    for (int i=0;i<2;++i) assert(enemies[i].health<=500-2*missileDamage(1));
    // Fusion preserves an old Missile Swarm timer for the component, but it
    // must never steal the Outcast scrap refund from an available action.
    if (hull!=shrike.id) return;
    setup(Fusion::CarrierGroup);
    assert(equip(Kind::Shield,1));
    component(Kind::Missiles)->recharge=12;
    component(Kind::Shield)->recharge=6;
    SpawnScrapPickup(player.position,10,{},"test","");
    UpdateScrapPickups(.01f);
    assert(find(Kind::Shield)->recharge==5.5f && find(Kind::Missiles)->recharge==12);
}

void checkFusionCombat() {
    for (int hull=0;hull<MAX_SHIPS;++hull)
        for (bool reverse : {false,true}) checkHullFusions(hull,reverse);
    game.InitGame();
    assert(!riftGear::fused(riftGear::Fusion::CarrierGroup));
    std::puts("All seven fusions on every hull in both pickup orders passed");
}
