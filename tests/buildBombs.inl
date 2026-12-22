void checkBuildBombs() {
    const int previousShip = player.starshipType;
    player.SetStarshipType(kestrel.id);
    riftGear::cardsEnabled = enemiesOn = asteroidsOn = true;
    asteroidsMode = false;
    constexpr Vector2 origin{gameWidth-150.f,400};
    auto start = [](bool chain) {
        game.InitGame();
        for (auto& enemy : enemies) enemy = {};
        for (auto& rock : asteroids) rock = {};
        ApplyRunUpgrade(riftGear::id(riftGear::Kind::Bomb),UpgradeRarity::COMMON);
        ApplyRunUpgrade(UPGRADE_SALVAGED_PAYLOAD,UpgradeRarity::RARE);
        if (chain) ApplyRunUpgrade(UPGRADE_CHAIN_REACTION,UpgradeRarity::EPIC);
        assert(runMods.salvagedPayload && runMods.chainReaction == chain);
    };
    auto drop = [&] {
        player.position = origin;
        key = KEY_ONE;
        UpdateBombs(0);
        key = KEY_NULL;
        player.position = {130,400};
    };
    auto target = [](int i, float x, float hp = 1) {
        auto& enemy = enemies[i];
        enemy = {};
        enemy.active = true;
        enemy.ship = TieFighterShip;
        enemy.tier = EnemyTier::GRUNT;
        enemy.position = {x,400};
        enemy.radius = enemy.pose().radius();
        enemy.health = enemy.maxHealth = hp;
        enemy.bombs.ammo = 0;
    };
    auto demolitions = [] {
        return currentRun.combat.totals[arcade::CombatScore::Demolition].count;
    };

    // Only the first ship is in the primary blast. The next two require
    // consecutive explosions across the seam, with the player beside them.
    for (bool chain : {false,true}) {
        start(chain);
        ApplyRunUpgrade(UPGRADE_BLAST_LINING,UpgradeRarity::COMMON);
        drop();
        const int ammo = GetBombAmmo();
        target(0,gameWidth-30.f);
        target(1,50);
        target(2,130);
        target(3,170,100);
        UpdateBombs(bomb::fuse);
        assert(currentRun.kills == (chain ? 3 : 1) && player.life == player.maxHealth);
        const auto bay=riftGear::performance(riftGear::rack.slots[0]);
        assert(bay.kills == currentRun.kills && bay.uses == 1);
        assert(demolitions() == 0); // The refund counts the whole chain, Demolition counts one blast.
        assert(enemies[3].health == (chain ? 78 : 100)); // Only the last secondary reaches it.
        assert(GetBombAmmo() == ammo + int(chain));
    }

    // The secondary explosion can qualify in its own right.
    start(true);
    drop();
    target(0,gameWidth-30.f);
    for (int i=1; i<=3; ++i) target(i,50);
    UpdateBombs(bomb::fuse);
    assert(currentRun.kills == 4 && demolitions() == 1);

    // A destroyed rock cannot complete a triple. Separate charges cannot
    // pool kills. Even a larger group earns at most one refund per charge.
    start(false);
    ApplyRunUpgrade(UPGRADE_BOMB_RACK,UpgradeRarity::RARE);
    const int expanded = GetBombCapacity();
    int remaining = expanded;
    for (int count : {2,1,7}) {
        drop();
        for (int i=0; i<count; ++i) target(i,origin.x + i*8);
        const int rock = AddAsteroidAt(origin,{},SMALL,0);
        assert(rock >= 0);
        UpdateBombs(bomb::fuse);
        assert(!asteroids[rock].active);
        assert(demolitions() == (count >= 3 ? 1 : 0));
        if (count<3) --remaining;
        assert(GetBombAmmo() == remaining && GetBombCapacity() == expanded);
    }

    // A pickup that filled the bay during the fuse leaves no room for a refund.
    start(false);
    drop();
    SpawnBomberPickup(YWingShip,player.position);
    UpdateBombs(.01f);
    assert(GetBombAmmo() == GetBombCapacity());
    for (int i=0; i<3; ++i) target(i,origin.x);
    UpdateBombs(bomb::fuse);
    assert(currentRun.kills == 3 && demolitions() == 1 && GetBombAmmo() == GetBombCapacity());
    assert(currentRun.score == 2500 && currentRun.combat.multiplier == 4);
    assert(currentRun.combat.totals[arcade::CombatScore::Multikill].points == 500);
    assert(currentRun.combat.totals[arcade::CombatScore::Demolition].points == 1600);

    // An escort's charges must not trigger either player card.
    start(true);
    const int full = GetBombCapacity();
    drop();
    UpdateBombs(bomb::fuse);
    for (int i=0; i<3; ++i) target(i,gameWidth-30.f);
    target(3,50);
    bomb::Field escort;
    escort.active.push_back({origin});
    UpdateEscortBombs(escort,bomb::fuse);
    assert(currentRun.kills == 3 && demolitions() == 0 && enemies[3].active && GetBombAmmo() == full-1);
    assert(!riftGear::performance(riftGear::rack.slots[0]).kills);

    // Enemy friendly fire awards neither a chain nor a refund.
    start(true);
    drop();
    UpdateBombs(bomb::fuse);
    for (int i=0; i<3; ++i) target(i,gameWidth-30.f);
    target(3,50);
    auto& bomber = enemies[0];
    bomber.ship = TieBomberShip;
    bomber.radius = bomber.pose().radius();
    bomber.position = origin;
    bomber.bombs.ammo = 1;
    bomber.direction = 90;
    player.position = {origin.x-100.f,400};
    player.travelVelocity = {180,0};
    UpdateBombs(.01f);
    assert(!bomber.bombs.ammo);
    player.position = {500,400};
    UpdateBombs(bomb::fuse);
    assert(currentRun.kills == 0 && currentRun.score == 0 && !bomber.active && !enemies[1].active && !enemies[2].active);
    assert(enemies[3].active && GetBombAmmo() == full-1);

    // Simultaneous mines retain separate tallies, as does each Siege Field discharge.
    for (bool together : {false,true}) {
        start(false);
        assert(riftGear::equip(riftGear::Kind::Mines,1));
        riftGear::rack.mines = {{origin},{{500,400}}};
        target(0,origin.x);
        target(1,origin.x);
        target(2,together ? origin.x : 500.f);
        riftGear::updateMines(.4f);
        assert(currentRun.kills == 3 && demolitions() == int(together));
        assert(riftGear::performance(riftGear::rack.slots[1]).kills == 3);
    }
    start(false);
    player.position = origin;
    assert(riftGear::equip(riftGear::Kind::Siege,1));
    assert(riftGear::activate(riftGear::slotFor(riftGear::Kind::Siege)));
    riftGear::updateCaptainGear(GetFrameTime());
    for (int i=0; i<3; ++i) target(i,origin.x);
    riftGear::tick(riftGear::remaining(riftGear::Kind::Siege));
    riftGear::updateCaptainGear(GetFrameTime());
    assert(currentRun.kills == 3 && demolitions() == 1);
    player.SetStarshipType(previousShip);
    game.InitGame();
    assert(!runMods.chainReaction && !runMods.salvagedPayload);
    std::puts("Bomb ownership, individual refunds and per-explosion Demolition scoring passed");
}
