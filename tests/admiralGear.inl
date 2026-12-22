void checkAdmiralGear() {
    using namespace riftGear;
    const int previousShip=player.starshipType;
    cardsEnabled=true;
    asteroidsMode=false;
    asteroidsOn=enemiesOn=true;
    player.SetStarshipType(kestrel.id);
    auto start=[](Kind kind) {
        game.InitGame();
        for (auto& enemy : enemies) enemy={};
        player.position={10,10};
        assert(equip(kind,1) && activate(0));
    };
    auto target=[](int i,float x,float hp=100.f) -> ::Enemy& {
        auto& enemy=enemies[i];
        enemy.active=true;
        enemy.ship=TieFighterShip;
        enemy.tier=EnemyTier::GRUNT;
        enemy.position={x,10};
        enemy.radius=enemy.pose().radius();
        enemy.health=enemy.maxHealth=hp;
        return enemy;
    };
    auto advance=[](float dt) {
        tick(dt);
        updateAdmiralGear(dt);
    };

    // Only jumps from struck hulls can reach the third ship. A station at
    // the opposite edge and a ship still entering the arena are off limits.
    start(Kind::Relay);
    auto& first=target(0,gameWidth-30);
    auto& second=target(1,gameWidth-250);
    auto& third=target(2,gameWidth-470);
    auto& fourth=target(3,gameWidth-610);
    auto& inbound=target(4,14);
    inbound.enteringScreen=true;
    auto& station=target(5,10);
    station.position.y=gameHeight-2;
    station.tier=EnemyTier::DEATH_STAR;
    updateAdmiralGear(0);
    assert(first.health==100);
    updateAdmiralGear(GetFrameTime());
    assert(first.health==90 && second.health==90 && third.health==90);
    assert(fourth.health==100 && inbound.health==100 && station.health==100);
    advance(.59f);
    assert(first.health==90);
    advance(.01f);
    assert(first.health==80);
    advance(1.2f);
    assert(first.health==60);
    rack.mods.overclock=true;
    const float charge=rack.slots[0].recharge;
    first.health=10;
    advance(.6f);
    assert(!first.active && currentRun.kills==1 && rack.slots[0].recharge==charge-1);
    assert(performance(rack.slots[0]).kills==1 && performance(rack.slots[0]).uses==1);
    advance(.59999f);
    advance(.01f);
    assert(!active(Kind::Relay) && second.health==50); // Five pulses at rank one.
    advance(cooldown(Kind::Relay));
    assert(equip(Kind::Relay,1) && activate(0));
    updateAdmiralGear(GetFrameTime());
    assert(second.health<40 && remaining(Kind::Relay)>3);

    start(Kind::Siphon);
    assert(!performance(rack.slots[0]).kills && !performance(rack.slots[0]).restored);
    player.life=player.maxHealth-3;
    auto& weak=target(0,gameWidth-20,1);
    auto& next=target(1,100);
    updateAdmiralGear(GetFrameTime());
    assert(!weak.active && player.life==player.maxHealth-2 && next.health==100);
    advance(.5f);
    assert(player.life==player.maxHealth && next.health==94);
    advance(.5f);
    assert(player.life==player.maxHealth && !runMods.pickupShield && next.health==88);
    assert(performance(rack.slots[0]).kills==1 && performance(rack.slots[0]).restored==3);
    player.life=0;
    advance(.5f);
    assert(!player.life && next.health==88);
    player.life=player.maxHealth-5;
    rack.slots[0]={Kind::Drive,1,0};
    assert(activate(0));
    advance(.5f);
    assert(player.life==player.maxHealth-5 && next.health==88);
    assert(GetPrimaryFireRateScale(false)==1.5f && shieldRamMultiplier()==2);
    advance(remaining(Kind::Drive));
    assert(GetPrimaryFireRateScale(false)==1 && shieldRamMultiplier()==1);
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Admiral relay chains, siphon recovery and timed siege bonuses passed");
}
