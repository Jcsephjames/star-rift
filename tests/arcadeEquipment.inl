void checkPlasmaDraft() {
    using namespace riftGear;
    enemiesOn = cardsEnabled = true;
    asteroidsMode = false;
    for (int type=0;type<MAX_SHIPS;++type) {
        player.SetStarshipType(type);
        game.InitGame();
        std::array<bool,totalKinds> dealt{};
        for (int i=0; i<draftItemCount(player.ship); ++i) {
            reset(true); // Keep the shuffle bag and make room to take every item.
            AddScrap(GetNextDraftScrapTarget());
            assert(game.cardDraftOpen);
            now += 1;
            frame(KEY_FOUR);
            assert(!game.cardDraftOpen);
            const int id = runMods.acquired[runMods.acquiredCount-1].upgradeId;
            assert(isGear(id) && !dealt[int(kind(id))]);
            dealt[int(kind(id))]=true;
            assert(level(kind(id)) && (passive(kind(id)) ? nextBinding()==0 : binding(kind(id))==0));
            if (id == plasmaId) {
                InitLasers();
                player.timeSinceLastShot = 1;
                player.Update(GetFrameTime());
                assert(activeLasers.empty());
            }
        }
        for (const auto& recipe : fusionRecipes)
            assert(dealt[int(recipe.primary)] && dealt[int(recipe.partner)]);
    }
    std::puts("All seven equipment pairs, bindings and Plasma fire on every ship passed");
}

void checkMissileSwarm() {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    player.SetStarshipType(kestrel.id);
    auto setup = [](int count) {
        game.InitGame();
        assert(ApplyRunUpgrade(missileId,UpgradeRarity::COMMON));
        for (auto& enemy : enemies) enemy = {};
        for (int i=0; i<count; ++i) {
            auto& enemy = enemies[i];
            enemy.active = true;
            enemy.ship = TieFighterShip;
            enemy.position = Vector2Add(player.position,{0.f,-200.f-45.f*i});
            enemy.health = enemy.maxHealth = 500;
            enemy.radius = enemy.pose().radius();
        }
    };
    auto fire = [] {
        key = KEY_ONE;
        updateMissiles(GetFrameTime());
        key = KEY_NULL;
    };
    auto finish = [] {
        for (int i=0; i<120; ++i) updateMissiles(GetFrameTime());
    };
    setup(1);
    enemies[0].position.x += 600;
    fire();
    assert(find(Kind::Missiles)->recharge==0);
    assert(ApplyRunUpgrade(int(Perk::MissileRange),UpgradeRarity::RARE));
    frame(KEY_ONE);
    assert(find(Kind::Missiles)->recharge==14);
    enemies[0].position.y += 200;
    finish();
    assert(enemies[0].health==440);
    for (int targets : {1,3,4,7}) {
        setup(targets);
        fire();
        fire();
        finish();
        for (int i=0; i<targets; ++i) {
            const int hits = 6/targets + int(i<6%targets);
            assert(enemies[i].health==500-10*hits);
        }
        tick(14);
        assert(find(Kind::Missiles)->recharge==0);
    }
    setup(2);
    fire();
    enemies[0].active=false;
    finish();
    assert(enemies[1].health==440);
    setup(1);
    assert(ApplyRunUpgrade(int(Perk::MissileCycle),UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(int(Perk::Warheads),UpgradeRarity::EPIC));
    assert(ApplyRunUpgrade(int(Perk::MissilePods),UpgradeRarity::LEGENDARY));
    button=GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    updateMissiles(GetFrameTime());
    button=-1;
    assert(std::abs(find(Kind::Missiles)->recharge-11.9f)<.001f);
    finish();
    assert(enemies[0].health==400);
    setup(1);
    fire();
    setup(1);
    finish();
    assert(enemies[0].health==500);
    std::puts("Missile Swarm targeting, cooldown, tracking, upgrades and reset passed");
}

void checkFlameTrail() {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    assert(ApplyRunUpgrade(flameId,UpgradeRarity::COMMON));
    assert(binding(Kind::Flame)==-1 && nextBinding()==0 && !activate(0));
    assert(!ApplyRunUpgrade(29,UpgradeRarity::LEGENDARY));
    assert(ApplyRunUpgrade(overdriveId,UpgradeRarity::COMMON));
    button = GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    frame();
    button = -1;
    assert(player.isBoosting);
    auto& e = enemies[0];
    e = {};
    e.active = true;
    e.ship = TieFighterShip;
    e.radius = e.pose().radius();
    e.health = e.maxHealth = 100;
    e.position = Vector2Subtract(player.position,Vector2Scale(player.pose().forward,player.pose().radius()));
    player.isBoosting = false;
    UpdateFlameTrail(.01f);
    assert(e.health==95);
    UpdateFlameTrail(.1f);
    assert(e.health==95);
    UpdateFlameTrail(.15f);
    assert(e.health==90);
    UpdateFlameTrail(1.6f);
    assert(e.health==90);
    assert(ApplyRunUpgrade(int(Perk::HotFuel),UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(int(Perk::WideNozzles),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(int(Perk::SlowBurn),UpgradeRarity::EPIC));
    assert(flameDamage(1)==6 && flameRadius()==20 && flameLifetime()==2);
    player.isBoosting = true;
    UpdateFlameTrail(.01f);
    assert(e.health==84);
    const float hp = player.life;
    const auto origin = player.position;
    for (int i=0; i<20; ++i) {
        player.position = Vector2Add(player.position,Vector2Scale(player.pose().forward,8.f));
        UpdateFlameTrail(.016f);
        assert(player.life==hp);
    }
    player.isBoosting = false;
    player.position = origin;
    UpdateFlameTrail(.01f);
    assert(player.life==hp-6);
    UpdateFlameTrail(.1f);
    assert(player.life==hp-6);
    UpdateFlameTrail(.15f);
    assert(player.life==hp-12);
    UpdateFlameTrail(2.1f);
    assert(player.life==hp-12);
    assert(ApplyRunUpgrade(int(Perk::StickyFlames),UpgradeRarity::LEGENDARY));
    assert(!ApplyRunUpgrade(int(Perk::StickyFlames),UpgradeRarity::LEGENDARY));
    player.isBoosting = true;
    e.position = Vector2Subtract(origin,Vector2Scale(player.pose().forward,player.pose().radius()));
    const float enemyHp = e.health;
    UpdateFlameTrail(.01f);
    player.isBoosting = false;
    player.position.x += 200;
    UpdateFlameTrail(.1f);
    player.position = e.position;
    UpdateFlameTrail(.15f);
    assert(e.health==enemyHp-12 && player.life==hp-18);
    player.position.x += 200;
    e.position.x -= 200;
    player.life = 100;
    e.health = 100;
    for (int i=1; i<=12; ++i) {
        UpdateFlameTrail(.25f);
        assert(e.health==100-6*i && player.life==100-6*i);
    }
    UpdateFlameTrail(.25f);
    assert(e.health==28 && player.life==28);
    asteroidsOn = true;
    auto& rock = asteroids[0];
    rock = {};
    rock.active = true;
    rock.size = SMALL;
    rock.radius = 20;
    rock.health = 12;
    rock.position = Vector2Subtract(player.position,Vector2Scale(player.pose().forward,player.pose().radius()));
    player.isBoosting = true;
    UpdateFlameTrail(.01f);
    assert(rock.health==6 && rock.active);
    player.isBoosting = false;
    rock.position.x += 300;
    UpdateFlameTrail(.25f);
    assert(!rock.active);
    asteroidsOn = false;
    game.InitGame();
    assert(ApplyRunUpgrade(29,UpgradeRarity::LEGENDARY));
    assert(!ApplyRunUpgrade(flameId,UpgradeRarity::COMMON));
    std::puts("Flamethrower Exhaust boosting, burn duration, upgrades and exclusions passed");
}

void checkTraps() {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    for (auto& enemy : enemies) enemy = {};
    assert(ApplyRunUpgrade(gravityId,UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(minesId,UpgradeRarity::COMMON));
    frame(KEY_ONE);
    assert(active(Kind::Gravity) && remaining(Kind::Gravity)==3);
    assert(find(Kind::Gravity)->recharge==14);
    button = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    frame();
    button = -1;
    assert(rack.mines.size()==3 && find(Kind::Mines)->recharge==8);
    frame(KEY_TWO);
    assert(rack.mines.size()==3);
    const auto centre = rack.mines.front().position;
    auto& e = enemies[0];
    e.active = true;
    e.ship = TieFighterShip;
    e.health = e.maxHealth = 100;
    e.position = centre;
    updateMines(.1f);
    assert(e.health==100);
    e.position.x += 450;
    pullIntoWell(e,.5f);
    assert(e.position.x==centre.x+450);
    e.position = Vector2Add(rack.well,{200,0});
    pullIntoWell(e,.5f);
    assert(Vector2Distance(e.position,centre)<20);
    enemies[1] = e;
    // Inside the middle blast, clear of both side mines' trigger circles.
    enemies[1].position = Vector2Subtract(centre,Vector2Scale(player.pose().forward,85.f));
    const auto hp = player.life;
    updateMines(.25f);
    assert(e.health==76 && enemies[1].health==76 && player.life==hp);
    assert(rack.mines.size()==2);
    updateMines(10);
    assert(rack.mines.empty());
    tick(3);
    assert(!active(Kind::Gravity));
    assert(ApplyRunUpgrade(int(Perk::GravityRange),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(int(Perk::GravityTime),UpgradeRarity::EPIC));
    assert(ApplyRunUpgrade(int(Perk::MinePower),UpgradeRarity::EPIC));
    assert(ApplyRunUpgrade(int(Perk::MineBlast),UpgradeRarity::RARE));
    assert(gravityRange()==420 && duration(Kind::Gravity,1)==4);
    assert(mineDamage(1)==30 && mineBlast()==120);
    game.InitGame();
    assert(!active(Kind::Gravity) && rack.mines.empty());
    std::puts("Gravity Well pull, mine arming, blast, controls, expiry and upgrades passed");
}

void checkOverdrive() {
    using namespace riftGear;
    cardsEnabled = enemiesOn = true;
    asteroidsMode = false;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    const float capacity = player.ship.maxBoost;
    assert(ApplyRunUpgrade(overdriveId,UpgradeRarity::COMMON));
    assert(binding(Kind::Overdrive)==-1 && nextBinding()==0 && !activate(0));
    assert(GetEffectiveBoostCapacity()==capacity*1.25f && player.ship.boostTimer==GetEffectiveBoostCapacity());
    assert(!ApplyRunUpgrade(29,UpgradeRarity::LEGENDARY));
    button = GAMEPAD_BUTTON_LEFT_TRIGGER_1;
    player.Update(GetFrameTime());
    const float cruise = player.speed*WORLD_TRAVEL_SPEED_SCALE;
    assert(std::abs(Vector2Length(player.travelVelocity)-cruise*(1+2*(player.boost-1)))<.01f);
    button = -1;
    const auto start = player.position;
    key = KEY_X;
    player.Update(.5f);
    key = KEY_NULL;
    assert(std::abs(player.position.x-start.x-120)<.01f);
    player.Update(.5f);
    assert(std::abs(Vector2Length(player.travelVelocity)-cruise)<.01f);
    button = GAMEPAD_BUTTON_UNKNOWN;
    UpdateMenuStick(); // Arm the newly connected pad at neutral before the flick.
    rightStick = {1,0};
    UpdateMenuStick();
    const auto before = player.position;
    player.Update(.5f);
    assert(std::abs(Vector2Distance(player.position,before)-120)<.01f);
    button = -1;
    rightStick = {};
    UpdateMenuStick();
    assert(ApplyRunUpgrade(11,UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(int(Perk::OverdriveTank),UpgradeRarity::COMMON));
    assert(std::abs(GetEffectiveBoostCapacity()-capacity*1.1f*1.35f)<.01f);
    assert(ApplyRunUpgrade(int(Perk::OverdriveDodge),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(int(Perk::OverdriveThrust),UpgradeRarity::EPIC));
    assert(overdriveDistance()==130 && overdriveGain()==225);
    assert(ApplyRunUpgrade(overdriveId,UpgradeRarity::COMMON));
    player.ship.boostTimer=50;
    player.Update(.1f);
    assert(player.ship.boostTimer>80);
    game.InitGame();
    assert(GetEffectiveBoostCapacity()==capacity);
    assert(ApplyRunUpgrade(29,UpgradeRarity::LEGENDARY));
    assert(!ApplyRunUpgrade(overdriveId,UpgradeRarity::COMMON));
    std::puts("Overdrive capacity, thrust, rolls, dodges, upgrades and reset passed");
}

void checkDecoyBeacon() {
    using namespace riftGear;
    player.SetStarshipType(kestrel.id);
    cardsEnabled = enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    game.InitGame();
    assert(!ApplyRunUpgrade(int(Perk::DecoyRange),UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(decoyId,UpgradeRarity::COMMON));
    player.position = {500,500};
    player.direction = 0;
    frame(KEY_ONE);
    assert(remaining(Kind::Decoy)==3 && rack.beacon.y>500);
    const auto beacon = rack.beacon;
    auto& fighter = enemies[0];
    fighter = {};
    fighter.active = true;
    fighter.ship = TieFighterShip;
    fighter.radius = fighter.pose().radius();
    fighter.position = {200,beacon.y};
    fighter.direction = 0;
    fighter.health = fighter.maxHealth = 100;
    fighter.playstyle = EnemyPlaystyle::PURSUE;
    player.position = {70,beacon.y};
    frame();
    assert(fighter.trackingDecoy && fighter.direction>0 && fighter.direction<90);
    assert(rack.beacon.x==beacon.x && rack.beacon.y==beacon.y);
    fighter.tier = EnemyTier::WING_LEADER;
    assert(!DecoyTarget(fighter));
    fighter.tier = EnemyTier::GRUNT;
    fighter.position = {beacon.x+560,beacon.y};
    assert(!DecoyTarget(fighter));
    assert(ApplyRunUpgrade(int(Perk::DecoyRange),UpgradeRarity::RARE));
    assert(DecoyTarget(fighter));
    tick(remaining(Kind::Decoy));
    assert(!DecoyTarget(fighter) && find(Kind::Decoy)->recharge==12);
    frame(KEY_ONE);
    assert(!fighter.trackingDecoy && !active(Kind::Decoy));
    tick(12);
    assert(ApplyRunUpgrade(int(Perk::DecoyTime),UpgradeRarity::EPIC));
    assert(ApplyRunUpgrade(int(Perk::DecoyCycle),UpgradeRarity::COMMON));
    player.position = {500,gameHeight-5.f};
    player.direction = 0;
    frame(KEY_ONE);
    assert(remaining(Kind::Decoy)==4 && rack.beacon.y<100);
    assert(std::abs(find(Kind::Decoy)->recharge-10.2f)<.001f);
    fighter.position = {500,gameHeight-60.f};
    assert(DecoyTarget(fighter)->position.y>gameHeight);
    game.InitGame();
    assert(!active(Kind::Decoy));
    std::puts("Decoy placement, fighter steering, range, upgrades and expiry passed");
}

void checkSniperEquipment() {
    using namespace riftGear;
    enemiesOn = cardsEnabled = true;
    asteroidsMode = false;
    player.SetStarshipType(kestrel.id);
    game.InitGame();
    assert(equip(Kind::Shield,1) && ApplyRunUpgrade(sniperId,UpgradeRarity::COMMON));
    assert(binding(Kind::Sniper) == 1);
    frame(KEY_ONE);
    assert(find(Kind::Sniper)->recharge == 0);
    player.timeSinceLastShot = 1;
    frame(KEY_TWO);
    assert(find(Kind::Sniper)->recharge == 8.f);
    assert(activeLasers.size() == std::size_t(player.pose().guns()));
    frame(KEY_TWO);
    assert(find(Kind::Sniper)->recharge < 8.f);
    const float beforePause = find(Kind::Sniper)->recharge;
    frame(KEY_P);
    frame(KEY_TWO);
    frame(KEY_P);
    assert(find(Kind::Sniper)->recharge == beforePause);

    assert(ApplyRunUpgrade(plasmaId,UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(int(Perk::SniperCycle),UpgradeRarity::COMMON));
    assert(std::abs(find(Kind::Sniper)->recharge - beforePause*.85f) < .001f);
    assert(find(Kind::Plasma)->recharge == 0.f);
    tick(8);
    InitLasers();
    button = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    frame();
    button = -1;
    assert(std::abs(find(Kind::Sniper)->recharge - 6.8f) < .001f && activeLasers.empty());

    assert(ApplyRunUpgrade(id(Kind::Phase),UpgradeRarity::COMMON));
    tick(8);
    assert(activate(slotFor(Kind::Phase)));
    frame(KEY_TWO);
    assert(find(Kind::Sniper)->recharge == 0);
    std::puts("Sniper input, recharge, Phase, and main weapon coexistence passed");
}

void checkEquipmentSelection() {
    using Action=ShipSelection::Action;
    auto input=[](int pad,int keyboard=KEY_NULL,Vector2 point={-1,-1}) {
        button=pad;
        key=keyboard;
        mouse=point;
        const auto action=shipSelection.Update();
        button=-1;
        key=KEY_NULL;
        mouse={-1,-1};
        return action;
    };
    auto stick=[&](int direction) {
        menuStickPress=direction;
        const auto action=input(GAMEPAD_BUTTON_UNKNOWN);
        menuStickPress=GAMEPAD_BUTTON_UNKNOWN;
        return action;
    };
    constexpr int up=GAMEPAD_BUTTON_LEFT_FACE_UP, down=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    constexpr int confirm=GAMEPAD_BUTTON_RIGHT_FACE_DOWN, back=GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    constexpr int north=GAMEPAD_BUTTON_RIGHT_FACE_UP;
    InitDefaultUnlocks();
    shipSelection.InitShips();
    wingLeaderChallenge=false;
    for (bool rocks : {false,true}) {
        asteroidsMode=rocks;
        enemiesOn=!rocks;
        shipSelection.SetInitialShip(kestrel.id);
        // Details are a shared view. Changing pages must never change the
        // active faction, the selected ship, or the launch options.
        assert(!shipSelection.ShowingShipDetails());
        const bool originalDraft=riftGear::cardsEnabled;
        assert(input(GAMEPAD_BUTTON_RIGHT_TRIGGER_1)==Action::None);
        assert(shipSelection.GetSelectedShip()==(rocks ? sootMoth.id : kestrel.id));
        assert(shipSelection.ShowingShipDetails()==!rocks);
        assert(input(GAMEPAD_BUTTON_LEFT_TRIGGER_1)==Action::None);
        assert(!shipSelection.ShowingShipDetails() && shipSelection.GetSelectedShip()==kestrel.id);
        if (!rocks) {
            assert(input(-1,KEY_P)==Action::None && shipSelection.ShowingShipDetails());
            assert(input(-1,KEY_NULL,{457,404})==Action::None);
            assert(shipSelection.GetSelectedShip()==boilerLance.id && shipSelection.ShowingShipDetails());
            assert(input(confirm)==Action::None); // Viewing details cannot unlock a ship.
            assert(input(-1,KEY_LEFT)==Action::None);
            assert(input(-1,KEY_NULL,{1100,580})==Action::None && !shipSelection.ShowingShipDetails());
            assert(shipSelection.GetSelectedShip()==kestrel.id);
            assert(input(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)==Action::None && shipSelection.GetSelectedShip()==sootMoth.id);
            assert(input(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)==Action::None && shipSelection.GetSelectedShip()==shrike.id);
            assert(input(GAMEPAD_BUTTON_RIGHT_FACE_LEFT)==Action::None && shipSelection.GetSelectedShip()==kestrel.id);
            assert(input(-1,KEY_P)==Action::None && shipSelection.ShowingShipDetails());
            shipSelection.SetInitialShip(kestrel.id);
            assert(!shipSelection.ShowingShipDetails());
        }
        assert(riftGear::cardsEnabled==originalDraft && shipSelection.GetDifficulty()==RiftDifficulty::RIFT);
        // Wrap within the Relay, then visit all three faction panels.
        assert(input(-1,KEY_LEFT)==Action::None && shipSelection.GetSelectedShip()==campaign::lifelineId);
        assert(input(-1,KEY_RIGHT)==Action::None && shipSelection.GetSelectedShip()==kestrel.id);
        assert(input(-1,KEY_TAB)==Action::None && shipSelection.GetSelectedShip()==sootMoth.id);
        assert(input(-1,KEY_TAB)==Action::None && shipSelection.GetSelectedShip()==shrike.id);
        assert(input(-1,KEY_NULL,{240,300})==Action::None && shipSelection.GetSelectedShip()==kestrel.id);

        // Ship comparison must not change the flight assigned at Command.
        riftGear::cardsEnabled=true;
        assert(stick(up)==Action::None && riftGear::cardsEnabled);
        assert(input(down)==Action::None && riftGear::cardsEnabled);
        assert(input(up)==Action::None && riftGear::cardsEnabled);
        assert(input(-1,KEY_DOWN)==Action::None && riftGear::cardsEnabled);
        assert(input(-1,KEY_UP)==Action::None && riftGear::cardsEnabled);
        assert(input(-1,KEY_NULL,{960,730})==Action::None && riftGear::cardsEnabled);
        riftGear::cardsEnabled=false;
        assert(input(-1,KEY_NULL,{650,730})==Action::None && !riftGear::cardsEnabled);
        assert(input(down)==Action::None && !riftGear::cardsEnabled);
        riftGear::cardsEnabled=true;
        assert(input(north)==Action::None && shipSelection.GetDifficulty()==RiftDifficulty::SURGE);
        assert(input(confirm)==Action::Launch);
        assert(input(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)==Action::None);
        assert(!shipSelection.IsCurrentShipUnlocked());
        assert(input(confirm)==Action::None && input(back)==Action::Back);
    }
    assert(playerCredits==123);
    std::puts("Ship comparison keeps the flight assignment on controller, keyboard and mouse");
}

void checkArcadeEquipment() {
    using namespace riftGear;
    const Loadout old{Module::Laser,Module::Shield,Module::Drones,Module::Tractor};
    auto pick=[](int keyCode) {
        earnOneDraft();
        const int surplus = currentRun.draftScrap - GetNextDraftScrapTarget();
        now+=1;
        frame(keyCode);
        if (riftGear::choice.open()) frame(KEY_BACKSPACE); // Exercise all four independent slots.
        assert(!game.cardDraftOpen && currentRun.draftScrap == surplus);
        return runMods.acquired[runMods.acquiredCount-1];
    };
    for (bool rocks : {false,true}) {
        asteroidsMode=rocks;
        enemiesOn=!rocks;
        for (int type : {kestrel.id,ShlasherShip.type}) {
            player.SetStarshipType(type);
            arcade::loadouts[type]=old;
            game.InitGame();
            auto& gear=player.systems();
            assert(gear.equipment.empty() && !gear.shield && !gear.tractorReach() && !gear.droneKits);
            assert(!gear.extraDamage && !runMods.campaignHull && !rack.count);
            player.timeSinceLastShot=1;
            player.Update(GetFrameTime());
            assert(int(activeLasers.size())==(type==kestrel.id ? player.pose().guns() : 0));
            ApplyLoggedDamage("test","",30,30);
            assert(player.life==player.maxHealth-30);
            assert(arcade::loadouts[type].slots==old.slots);
        }
        assert(rack.enabled==!rocks);
        if (rocks) {
            AddScrap(300);
            assert(!game.cardDraftOpen);
        }
        Profile p;
        p.berths[0].loadout={Module::Shield,Module::Shield};
        startRaiderHunt(p);
        assert(!rack.enabled && player.systems().shield==50);
        assert(pick(KEY_FOUR).upgradeId<firstId);
        endRaiderHunt(true);
        game.InitGame();
        assert(asteroidsMode==rocks && player.systems().equipment.empty());
    }

    asteroidsMode=false;
    enemiesOn=true;
    // The assigned rules override the saved preference, including on a restart.
    player.SetStarshipType(boilerLance.id);
    classicRiftFight=cardsEnabled=true;
    game.InitGame();
    assert(!rack.enabled && !rack.count && !GetBombCapacity() && cardsEnabled);
    for (int i=0;i<20;++i) {
        const auto card=pick(KEY_ONE+i%3);
        assert(card.upgradeId>0 && card.upgradeId<UPGRADE_BRAKE_BARRAGE);
    }
    player.life-=5;
    assert(pick(KEY_FOUR).upgradeId==0 && player.life==player.maxHealth);
    player.SetStarshipType(rook.id);
    game.InitGame();
    offerCapture(RIFT_WING_WAVE,captainWard);
    assert(classicRiftFight && !rack.enabled && !rack.prototype.type && !GetBombCapacity());
    cardsEnabled=false;
    wingLeaderChallenge=true;
    game.InitGame();
    assert(!classicRiftFight && rack.enabled && !cardsEnabled);
    wingLeaderChallenge=false;
    std::puts("Classic Rift Fight upgrades, repairs, restarts and Wing Leader isolation passed");

    player.SetStarshipType(kestrel.id);
    cardsEnabled=false;
    game.InitGame();
    assert(!rack.enabled && !rack.count);
    for (int i=0;i<8;++i) assert(pick(KEY_ONE+i%4).upgradeId<firstId);
    button=GAMEPAD_BUTTON_LEFT_FACE_LEFT;
    frame();
    assert(player.rotationRate<0);
    button=GAMEPAD_BUTTON_LEFT_FACE_DOWN;
    frame();
    assert(player.isBraking);
    button=-1;

    cardsEnabled=true;
    game.InitGame();
    for (int i=0;i<3;++i) {
        const auto choice=pick(KEY_ONE+i);
        const auto* build=riftBuild::find(choice.upgradeId);
        assert(build ? !build->item : choice.upgradeId<firstId && !bombUpgrade(choice.upgradeId));
    }
    assert(!rack.count);

    game.InitGame();
    for (int i=0;i<riftGear::slotCount;++i) {
        const auto chosen=pick(KEY_FOUR);
        assert(isGear(chosen.upgradeId));
        const auto type=kind(chosen.upgradeId);
        assert(level(type)==1+int(chosen.rarity) && !active(type));
        assert(rack.count==i+1 && slotFor(type)==i);
        assert(std::string(GetUpgradeTitle(chosen.upgradeId))==name(type));
    }
    // With all slots occupied the final choice can only improve owned gear.
    for (int i=0;i<kindCount;++i) if (!level(Kind(i))) {
        ApplyRunUpgrade(id(Kind(i)),UpgradeRarity::COMMON);
        assert(!level(Kind(i)) && runMods.acquiredCount==riftGear::slotCount);
    }
    for (int i=0;i<16;++i) {
        const auto chosen=pick(KEY_FOUR);
        const auto* perk=perkCard(chosen.upgradeId);
        if (perk) assert(perk->item && level(*perk->item)>0);
        else if (bombUpgrade(chosen.upgradeId)) assert(level(Kind::Bomb));
        else if (const auto* build=riftBuild::find(chosen.upgradeId)) assert(build->item && level(*build->item));
        else {
            assert(isGear(chosen.upgradeId) && level(kind(chosen.upgradeId))>0);
            assert(!level(Kind::Bomb)); // A stackable Bomb Bay upgrade exists at every rarity.
            for (const auto& candidate : perks) if (candidate.rarity==chosen.rarity && candidate.item) {
                auto preview=rack.mods;
                assert(!improve(candidate,preview)); // Rank-up only after all matching perks cap.
            }
        }
        assert(rack.count==4 && runMods.acquiredCount==5+i);
    }
    game.InitGame();
    equip(Kind::Repair,1);
    equip(Kind::Blades,1);
    equip(Kind::Shield,1);
    equip(Kind::Scrap,1);
    assert(binding(Kind::Repair)==-1 && !activate(0));
    constexpr int buttons[]={GAMEPAD_BUTTON_RIGHT_FACE_DOWN,GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
                             GAMEPAD_BUTTON_RIGHT_FACE_LEFT};
    menuStickPress=GAMEPAD_BUTTON_LEFT_FACE_UP;
    frame();
    menuStickPress=GAMEPAD_BUTTON_UNKNOWN;
    assert(!rack.slots[1].left);
    for (int i=0;i<3;++i) {
        button=buttons[i];
        frame();
        button=-1;
        const auto& slot=rack.slots[i+1];
        assert(binding(slot.type)==i && active(slot.type) && !player.isBraking && !player.rotationRate);
        assert(!activate(i+1)); // No refresh while running.
    }
    const float left=rack.slots[1].left, repair=rack.slots[0].recharge;
    frame(KEY_P);
    frame(KEY_ONE);
    frame(KEY_P);
    assert(rack.slots[1].left==left && rack.slots[0].recharge==repair);
    player.life-=5;
    assert(pick(KEY_FIVE).upgradeId==0 && player.life==player.maxHealth);
    assert(rack.slots[1].left==left && rack.slots[0].recharge==repair);
    tick(8);
    for (int i=0;i<riftGear::slotCount;++i) assert(!activate(i));
    tick(20);
    for (int i=0;i<3;++i) {
        frame(KEY_ONE+i);
        assert(active(rack.slots[i+1].type) && !active(Kind::Repair));
    }
    game.InitGame();
    assert(rack.enabled && !rack.count && !runMods.acquiredCount && !activate(0));
    for (int rarity=0;rarity<4;++rarity) {
        ApplyRunUpgrade(id(Kind::Blades),UpgradeRarity(rarity));
        assert(rack.count==1 && level(Kind::Blades)==(rarity+1)*(rarity+2)/2);
    }
    assert(duration(Kind::Blades,1)==2 && duration(Kind::Shield,1)==2);
    assert(duration(Kind::Blades,10)<4 && bladeDamage(2)>bladeDamage(1));
    assert(activate(0));
    tick(duration(Kind::Blades,10));
    assert(!active(Kind::Blades) && !activate(0));
    tick(cooldown(Kind::Blades));
    assert(activate(0));
    game.InitGame();
    equip(Kind::Repair,1);
    bool sawUpgrade=false, sawOrdinary=false;
    for (int i=0;i<24;++i) {
        const auto chosen=pick(KEY_THREE);
        assert(!isGear(chosen.upgradeId) && runMods.acquiredCount==i+1);
        if (const auto* perk=perkCard(chosen.upgradeId)) {
            assert(perk->item==Kind::Repair || perk->perk==Perk::Recharge);
            sawUpgrade=true;
        } else sawOrdinary=true;
    }
    assert(sawOrdinary && sawUpgrade && rack.count==1);
    game.InitGame();
    // Exercise the real application and eligibility path for every upgrade.
    for (const auto& card: perks) {
        const int upgrade=int(card.perk);
        assert(std::string(GetUpgradeTitle(upgrade))==card.title);
        ApplyRunUpgrade(upgrade,card.rarity);
        assert(!runMods.acquiredCount);
        if (card.item) equip(*card.item,1);
        for (Kind type : {Kind::Blades,Kind::Shield,Kind::Scrap,Kind::Repair}) equip(type,1);
        ApplyRunUpgrade(upgrade,card.rarity);
        assert(runMods.acquiredCount==1 && runMods.acquired[0].upgradeId==upgrade);
        InitRunModifiers();
        reset(true);
    }
    const auto take=[](Perk p) {
        const auto* def=perkCard(int(p));
        assert(def);
        ApplyRunUpgrade(int(p),def->rarity);
    };
    equip(Kind::Repair,1);
    equip(Kind::Blades,1);
    tick(3);
    assert(activate(1));
    take(Perk::Recharge);
    assert(std::abs(rack.slots[0].recharge-2.7f)<.001f);
    assert(std::abs(rack.slots[1].recharge-7.2f)<.001f);
    take(Perk::RepairSpeed);
    take(Perk::Deployment);
    assert(std::abs(rack.slots[0].recharge-2.1f)<.001f && rack.slots[1].recharge==6);
    assert(rack.slots[1].left==2);
    take(Perk::BladeTime);
    take(Perk::Operation);
    assert(std::abs(duration(Kind::Blades,1)-3.45f)<.001f && !duration(Kind::Repair,1));
    take(Perk::Bloodthirsty);
    take(Perk::Overclock);
    for (int i=0;i<12;++i) equipmentKill(Kind::Blades);
    assert(rack.slots[1].left==5 && !rack.slots[0].recharge && !rack.slots[1].recharge);
    assert(!activate(1)); // A reduced recharge cannot restart an active item.
    for (int i=0;i<6;++i) take(Perk::Recharge);
    assert(cooldown(Kind::Blades)==4 && cooldown(Kind::Repair)==3);
    const auto acquired=runMods.acquiredCount;
    for (auto perk : {Perk::Recharge,Perk::Deployment,Perk::RepairSpeed,Perk::Overclock,
                      Perk::Bloodthirsty,Perk::ShieldTime,Perk::Winch}) take(perk);
    assert(runMods.acquiredCount==acquired); // No capped, duplicate or unowned bonuses.
    game.InitGame();
    assert(cooldown(Kind::Repair)==6 && bladeCount()==3 && !rack.mods.bloodthirsty && !rack.mods.overclock);
    arcade::loadouts={};
    std::puts("Equipment drafts, ranks, activation, pause, recharge, restart and Classic passed");
}

void checkBombBay() {
    using namespace riftGear;
    static_assert(riftGear::slotCount==4 && kindCount==5);
    static_assert(id(Kind::Repair)==47 && int(Perk::Edges)==48 && int(Perk::Overclock)==68);
    static_assert(bomb::standardCapacity==2);
    const int previousShip=player.starshipType;
    for (int type=0;type<MAX_SHIPS;++type) {
        player.SetStarshipType(type);
        const bool bomber=type==boilerLance.id || type==cinderHauler.id || type==rook.id;
        assert(isBomber(type)==bomber);
        const int start=bomber ? bomb::standardCapacity : 0;

        // Neither Classic nor Asteroids uses equipment slots. Asteroids
        // ignores the saved draft preference, even for a bomber.
        for (bool rocks : {true,false}) {
            asteroidsMode=cardsEnabled=rocks;
            enemiesOn=!rocks;
            game.InitGame();
            assert(!rack.enabled && !rack.count && !runMods.acquiredCount);
            assert(GetBombCapacity()==start && GetBombAmmo()==start);
            frame(KEY_SPACE);
            const int remaining=start-int(bomber);
            assert(GetBombAmmo()==remaining);
            if (rocks) {
                AddScrap(300);
                assert(!game.cardDraftOpen && GetBombCapacity()==start);
                continue;
            }
            if (!bomber) {
                ApplyRunUpgrade(UPGRADE_BLAST_LINING,UpgradeRarity::COMMON);
                ApplyRunUpgrade(UPGRADE_BLAST_SHIELDING,UpgradeRarity::RARE);
                ApplyRunUpgrade(UPGRADE_SIEGE_PAYLOAD,UpgradeRarity::LEGENDARY);
                assert(!runMods.acquiredCount && runMods.blastDamageMult==1);
                assert(runMods.blastTakenMult==1 && runMods.speedPenaltyMult==1);
            }
            // Either Classic capacity card can give an unarmed ship its first bombs.
            const int extra=type%2+1;
            if (extra==1) ApplyRunUpgrade(UPGRADE_BOMB_RACK,UpgradeRarity::RARE);
            else ApplyRunUpgrade(UPGRADE_BOMB_BAY,UpgradeRarity::EPIC);
            assert(GetBombAmmo()==remaining+extra && GetBombCapacity()==start+extra);
            ApplyRunUpgrade(UPGRADE_BLAST_LINING,UpgradeRarity::COMMON);
            assert(runMods.acquiredCount==2 && runMods.blastDamageMult>1);
            frame(KEY_SPACE);
            assert(GetBombAmmo()==remaining+extra-1);
        }

        cardsEnabled=true;
        for (int rarity=0;rarity<4;++rarity) {
            game.InitGame();
            assert(rack.enabled && rack.count==int(bomber) && runMods.acquiredCount==int(bomber));
            assert(GetBombAmmo()==start && GetBombCapacity()==start);
            assert(level(Kind::Bomb)==int(bomber));
            if (bomber) {
                assert(slotFor(Kind::Bomb)==0 && binding(Kind::Bomb)==0);
                assert(runMods.acquired[0].upgradeId==id(Kind::Bomb));
                assert(runMods.acquired[0].rarity==UpgradeRarity::COMMON);
            } else {
                for (const auto& card : bombUpgrades) {
                    assert(std::string(GetUpgradeTitle(card.upgradeId))==card.title);
                    ApplyRunUpgrade(card.upgradeId,card.rarity);
                }
                assert(!runMods.acquiredCount && !GetBombCapacity() && runMods.blastDamageMult==1);
                assert(runMods.blastTakenMult==1 && runMods.speedPenaltyMult==1);
                SpawnBomberPickup(YWingShip,player.position);
            }
            ApplyRunUpgrade(id(Kind::Bomb),UpgradeRarity(rarity));
            const int rank=1+rarity+int(bomber);
            const int ammo=bomb::standardCapacity+rank-1;
            assert(rack.count==1 && level(Kind::Bomb)==rank);
            assert(GetBombAmmo()==ammo && GetBombCapacity()==ammo);
            assert(!activate(0) && !cooldown(Kind::Bomb));
            frame(KEY_ONE);
            assert(GetBombAmmo()==ammo-1); // No pickup left over from before the bay.
            SpawnBomberPickup(YWingShip,player.position);
            frame();
            assert(GetBombAmmo()==ammo);
            ApplyRunUpgrade(id(Kind::Bomb),UpgradeRarity::RARE);
            assert(GetBombAmmo()==ammo+2 && GetBombCapacity()==GetBombAmmo());
            assert(rack.count==1 && binding(Kind::Bomb)==0);
        }
    }
    // An ammo-only loadout cannot benefit from shared cooldown or duration bonuses.
    player.SetStarshipType(boilerLance.id);
    game.InitGame();
    for (auto shared : {Perk::Recharge,Perk::Operation,Perk::Overclock})
        ApplyRunUpgrade(int(shared),perkCard(int(shared))->rarity);
    assert(runMods.acquiredCount==1);
    const int capacity=GetBombCapacity();
    for (const auto& card : bombUpgrades) ApplyRunUpgrade(card.upgradeId,card.rarity);
    assert(GetBombCapacity()==capacity+3 && GetBombAmmo()==capacity+3);
    assert(std::abs(runMods.blastDamageMult-2.3f)<.001f && std::abs(runMods.blastTakenMult-.36f)<.001f);
    assert(runMods.speedPenaltyMult==.85f);
    equip(Kind::Repair,1);
    ApplyRunUpgrade(int(Perk::Recharge),UpgradeRarity::COMMON);
    assert(!rack.slots[0].recharge && GetBombAmmo()==capacity+3 && cooldown(Kind::Repair)<6);
    player.SetStarshipType(previousShip);
    game.InitGame();
    assert(GetBombCapacity()==(isBomber(previousShip) ? bomb::standardCapacity : 0));
    assert(GetBombAmmo()==GetBombCapacity());
    std::puts("Arcade bomb loadouts, rank, refills and Classic capacity unlocks passed on every hull");
}

void checkBuildCards() {
    using namespace riftGear;
    const int previousShip = player.starshipType;
    player.SetStarshipType(kestrel.id);
    asteroidsMode=false;
    enemiesOn=true;
    for (const auto& build : riftBuild::cards) {
        const auto& card=build.draft;
        auto take=[&] { ApplyRunUpgrade(card.upgradeId,card.rarity); };
        assert(GetUpgradeTitle(card.upgradeId)==std::string(card.title));
        cardsEnabled=false;
        game.InitGame();
        take();
        assert(!riftBuild::eligible(build) && !runMods.acquiredCount);
        cardsEnabled=true;
        game.InitGame();
        if (build.item) {
            take();
            assert(!riftBuild::eligible(build) && !runMods.acquiredCount);
            equip(*build.item,1);
        }
        assert(riftBuild::eligible(build));
        assert(PreviewRunUpgrade(card.upgradeId).*build.owned && !(runMods.*build.owned));
        take();
        take();
        assert(!riftBuild::eligible(build) && runMods.*build.owned && runMods.acquiredCount==1);
        assert(runMods.acquired[0].upgradeId==card.upgradeId);
    }
    player.SetStarshipType(ShlasherShip.type);
    game.InitGame();
    ApplyRunUpgrade(UPGRADE_RELENTLESS,UpgradeRarity::EPIC);
    ApplyRunUpgrade(29,UpgradeRarity::LEGENDARY); // Fortress Hull disables boost.
    ApplyRunUpgrade(UPGRADE_ADRENALINE,UpgradeRarity::RARE);
    assert(!runMods.relentless && !runMods.adrenaline && runMods.acquiredCount==1);
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Build card ownership, eligibility, previews and single picks passed");
}
