void checkOutcastPassive() {
    using namespace riftGear;
    const int previousShip=player.starshipType;
    const bool previousCards=cardsEnabled;
    asteroidsOn=asteroidsMode=wingLeaderChallenge=false;
    enemiesOn=cardsEnabled=true;
    auto start=[](int ship) {
        player.SetStarshipType(ship);
        game.InitGame();
        for (auto& enemy:enemies) enemy={};
        enemySpawnTimer=-10;
    };
    auto pickup=[](int amount) {
        SpawnScrapPickup(player.position,amount,{},"test","salvage");
        UpdateScrapPickups(GetFrameTime());
    };

    // A temporary effect's queued recharge is not yet a running cooldown.
    // On ties the first cooling component wins, including a fused partner.
    start(shrike.id);
    assert(equip(Kind::Shield,1) && activate(0));
    assert(equip(Kind::Scrap,1) && equip(Kind::Repair,1) && combine(Fusion::SalvageBay));
    assert(equip(Kind::Sniper,1));
    component(Kind::Sniper)->recharge=6;
    pickup(20);
    assert(currentRun.totalScrap==23 && currentRun.draftScrap==23);
    assert(find(Kind::Shield)->recharge==10 && find(Kind::Repair)->recharge==5.5f);
    assert(find(Kind::Sniper)->recharge==6);
    SpawnScrapPickup(player.position,20,{},"test","drone");
    const auto* drop=NearestScrapPickup(player.position,100);
    CollectDroneScrap(drop);
    CollectDroneScrap(drop);
    assert(currentRun.totalScrap==46 && find(Kind::Sniper)->recharge==5.5f);
    component(Kind::Sniper)->recharge=.2f;
    component(Kind::Repair)->recharge=0;
    pickup(20);
    assert(find(Kind::Sniper)->recharge==0 && currentRun.totalScrap==69);
    SpawnScrapPickup(player.position,20,{},"test","enemy drone");
    assert(TakeLooseScrap(NearestScrapPickup(player.position,100))==20 && currentRun.totalScrap==69);

    // The real wave-five kill uses the captain from the opposing fleet.
    start(magpie.id);
    for (int i=0;i<4200 && !GetRiftEncounterStatus().boss;++i) {
        for (auto& e:enemies) e.active=false;
        frame();
    }
    assert(GetEnemyWave()==RIFT_WING_WAVE && GetRiftEncounterStatus().boss);
    for (auto& e:enemies) if (e.active && e.tier==EnemyTier::WING_LEADER) {
        const Kind technology=e.ship.allegiance==ShipAllegiance::EMPIRE ? Kind::Siege : Kind::Cloak;
        DamageEnemyWithBomb(e,1000,false);
        assert(rack.prototype.type==technology && rack.prototype.ready());
    }
    assert(rack.prototype.ready() && !captureOpen() && !game.cardDraftOpen);

    for (bool equipment:{false,true}) {
        cardsEnabled=equipment;
        start(jackdaw.id);
        assert(!rack.prototype.type);
        pickup(20);
        assert(currentRun.totalScrap==23);
        if (equipment)
            for (Kind k:{Kind::Decoy,Kind::Blades,Kind::Shield,Kind::Missiles}) assert(equip(k,1));
        const int slots=rack.count;
        offerCapture(5,captainWard);
        assert(rack.count==slots && !level(Kind::Cloak) && rack.prototype.ready());
        frame();
        assert(!active(Kind::Cloak));
        frame(KEY_LEFT_SHIFT);
        assert(active(Kind::Cloak) && !rack.prototype.ready());
        const float span=remaining(Kind::Cloak);
        frame(KEY_P); frame(); frame(KEY_P);
        assert(remaining(Kind::Cloak)==span);
        AddScrap(GetNextDraftScrapTarget());
        frame();
        assert(game.cardDraftOpen && remaining(Kind::Cloak)==span);
        now+=1;
        frame(KEY_FIVE);
        assert(!game.cardDraftOpen && remaining(Kind::Cloak)==span);
        for(int i=0;i<181;++i) frame();
        assert(!active(Kind::Cloak));
        offerCapture(5,captainWard);
        frame(KEY_LEFT_SHIFT);
        assert(!active(Kind::Cloak) && rack.count==slots);
        if(equipment) {
            offerCapture(10,captainWard);
            assert(captureOpen() && capture.item==Kind::Cloak);
        }

        // With or without equipment slots, Siege Field pulses exactly once.
        start(rook.id);
        offerCapture(5,captainRusk);
        button=GAMEPAD_BUTTON_LEFT_TRIGGER_1;
        frame();
        button=-1;
        assert(active(Kind::Siege) && !level(Kind::Siege));
        auto& target=enemies[0];
        target.active=true;
        target.ship=XWingShip;
        target.tier=EnemyTier::GRUNT;
        target.position=player.position;
        target.health=target.maxHealth=60;
        updateCaptainGear(remaining(Kind::Siege));
        assert(!active(Kind::Siege) && target.health==40);
        updateCaptainGear(GetFrameTime());
        assert(target.health==40);
    }

    for (int mode=0;mode<4;++mode) {
        wingLeaderChallenge=mode==1;
        asteroidsMode=mode==2;
        start(mode==0?kestrel.id:shrike.id);
        if (mode==3) runMods.campaignHull=100;
        pickup(20);
        offerCapture(5,captainWard);
        assert(currentRun.totalScrap==20 && !rack.prototype.type);
    }
    cardsEnabled=previousCards;
    start(previousShip);
    std::puts("Outcast salvage, recharge, one-use captain gear and mode isolation passed");
}
