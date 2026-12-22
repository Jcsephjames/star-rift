void checkFlashpoint() {
    const int previousShip = player.starshipType;
    const bool previousCards = riftGear::cardsEnabled;
    const auto previousStyle = shipStyle;
    shipStyle = ShipStyle::Modern;
    enemiesOn = true;
    asteroidsMode = asteroidsOn = false;
    auto& target = enemies[0];
    auto start = [&](bool cards = true, int type = sootMoth.id, bool wing = false) {
        wingLeaderChallenge = wing;
        riftGear::cardsEnabled = cards;
        player.SetStarshipType(type);
        game.InitGame();
        enemySpawnTimer = -10;
        for (auto& e : enemies) e = {};
        player.position = {500,300};
        player.direction = 90;
        target.active = true;
        target.spawnId = 1;
        target.ship = XWingShip;
        target.tier = EnemyTier::ELITE;
        target.position = {650,300};
        target.direction = 270;
        target.radius = target.pose().radius();
        target.health = target.maxHealth = 100;
    };
    auto shoot = [] {
        const auto before = activeLasers.size();
        float ready = 1;
        player.ship.TryAutoFire(ready,GetEffectiveShotCooldown(),player.pose(),player.shotSpeed,
                                GetEffectiveDamage(),GetEffectiveLaserRange());
        assert(activeLasers.size()==before+2);
    };
    auto resolve = [] {
        UpdateLasers(.25f);
        CheckLaserCollisions();
    };
    auto volley = [&](int miss = -1) {
        shoot();
        if (miss >= 0) RemoveLaser(miss);
        resolve();
        assert(activeLasers.empty());
    };

    // At exactly 150 m a pair can land on separate frames. Moving away
    // after ignition does not stop the four half-second ticks.
    start(false);
    shoot();
    activeLasers[1].speed = 0;
    resolve();
    assert(activeLasers.size()==1 && target.health==92);
    activeLasers[0].speed = player.shotSpeed;
    resolve();
    assert(activeLasers.empty() && target.health==84);
    target.position = {1200,700};
    frame(KEY_P);
    for (int i=0; i<60; ++i) frame();
    frame(KEY_P);
    earnOneDraft();
    for (int i=0; i<60; ++i) frame();
    frame(KEY_FIVE);
    assert(!game.cardDraftOpen && target.health==84);
    for (int i=0; i<29; ++i) frame();
    assert(target.health==84);
    frame();
    assert(target.health==81);
    UpdateFlashpoint(1.5f);
    UpdateFlashpoint(.5f);
    assert(target.health==72);

    // The fourth tick and expiry coincide even on high refresh rate displays.
    for (const int hz : {30,60,120,144,240}) {
        start();
        volley();
        for (int i=1; i<=2*hz; ++i) {
            UpdateFlashpoint(1.f/hz);
            assert(target.health == 84 - 3*(2*i/hz));
        }
        UpdateFlashpoint(1.f);
        assert(target.health==72);
    }

    // Adding a stack preserves the pending tick. A third pair refreshes
    // both stacks. A later single bolt cannot prolong them.
    start();
    volley();
    UpdateFlashpoint(.25f);
    volley();
    UpdateFlashpoint(.25f);
    assert(target.health==62);
    UpdateFlashpoint(.75f);
    volley();
    UpdateFlashpoint(.5f);
    assert(target.health==34);
    volley(0);
    UpdateFlashpoint(1.75f);
    assert(target.health==8);

    // The second volley can land before the remaining bolt of the first.
    // A replacement ship in the same enemy slot must not complete that pair.
    for (bool replaced : {false,true}) {
        start();
        shoot();
        activeLasers[1].speed = 0;
        resolve();
        assert(activeLasers.size()==1 && target.health==92);
        if (replaced) {
            ++target.spawnId;
            target.health = 100;
        } else {
            shoot();
            resolve();
            assert(activeLasers.size()==1 && target.health==76);
        }
        activeLasers[0].speed = player.shotSpeed;
        resolve();
        UpdateFlashpoint(.5f);
        assert(activeLasers.empty() && target.health==(replaced ? 92 : 62));
    }

    start();
    target.position.x += 1;
    volley();
    UpdateFlashpoint(2.f);
    assert(target.health==84);
    start();
    volley(0);
    volley(1);
    UpdateFlashpoint(2.f);
    assert(target.health==84);
    start();
    enemies[1] = target;
    enemies[1].spawnId = 2;
    target.position = {620,270};
    enemies[1].position = {620,330};
    volley();
    UpdateFlashpoint(2.f);
    assert(target.health==92 && enemies[1].health==92);
    start(true,kestrel.id);
    volley();
    UpdateFlashpoint(2.f);
    assert(target.health==80);
    start();
    runMods.campaignHull = 100;
    volley();
    UpdateFlashpoint(2.f);
    assert(target.health==84);

    // A burning ship can also take independent damage from exhaust.
    start();
    assert(riftGear::equip(riftGear::Kind::Flame,1));
    volley();
    player.isBoosting = true;
    target.position = Vector2Subtract(player.position,Vector2Scale(player.pose().forward,player.pose().radius()));
    UpdateFlameTrail(.01f);
    assert(target.health==79);
    UpdateFlashpoint(.5f);
    UpdateFlameTrail(.25f);
    assert(target.health==71);

    start(true,sootMoth.id,true);
    target.health = target.maxHealth = 25;
    volley();
    UpdateFlashpoint(1.f);
    assert(target.active && target.health==3);
    UpdateFlashpoint(.5f);
    UpdateFlashpoint(.5f);
    assert(!target.active && currentRun.kills==1);
    shipStyle = previousStyle;
    wingLeaderChallenge = false;
    riftGear::cardsEnabled = previousCards;
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Soot Moth Flashpoint pairing, range, stacks, expiry, pause, exhaust and kill credit passed");
}
