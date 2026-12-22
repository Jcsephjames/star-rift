// Exercise the mission flow with the normal flight, contact, draft and pause loops.
void checkAcademy() {
    using namespace academy;
    auto fly = [](int frames, int held = KEY_NULL) {
        heldKey = held;
        for (int i=0; i<frames; ++i) frame();
        heldKey = KEY_NULL;
    };
    auto next = [&](Lesson passed) {
        assert(game.gameOver && completed(passed));
        fly(17);
        frame(KEY_ENTER);
        assert(!game.gameOver && lesson==passed+1);
    };
    const int hull = player.starshipType;
    const auto difficulty = runDifficulty;
    const bool cards = riftGear::cardsEnabled;
    const auto discoveries = riftGear::fusionDiscoveries;
    const int records = GetRunHistoryCount(RunHistoryMode::RIFT);
    const auto path = PlaytestLogPath();
    riftGear::cardsEnabled = false;
    start(FirstFlight);
    assert(!asteroidsOn && enemiesOn && !currentRun.combat.enabled && !CountActiveEnemies());
    assert(player.starshipType==kestrel.id && runDifficulty==RiftDifficulty::RIFT);
    fly(450); // Coasting through an edge alone cannot pass First Flight.
    assert(!game.gameOver && wrapped);
    fly(35,KEY_D);
    fly(43,KEY_LEFT_SHIFT);
    fly(43,KEY_S);
    assert(!game.gameOver);
    player.position.x = gameWidth-1;
    fly(45);
    next(FirstFlight);

    frame(KEY_Z);
    frame(KEY_X); // Rejected during the first roll.
    fly(75);
    fly(120,KEY_LEFT_SHIFT);
    fly(90);
    assert(!game.gameOver);
    frame(KEY_X);
    fly(80);
    fly(120,KEY_LEFT_SHIFT);
    fly(90);
    next(Evasive);

    assert(CountActiveEnemies()==1);
    auto& target = enemies[0];
    Laser headOn(target.position,{-1,0},600,{2,6},12,500);
    headOn.fromPrimary = true;
    HitEnemyWithLaser(target,headOn,0);
    frame();
    assert(!tailHits && target.active);
    player.position = Vector2Subtract(target.position,{260,0});
    player.direction = 90;
    fly(90);
    next(academy::Target);

    fly(1200); // An expired kit is replaced.
    const auto* kit = NearestRepairPickup(player.position,gameWidth);
    assert(kit && player.life==player.maxHealth-30);
    player.position = kit->position;
    frame();
    assert(player.life==player.maxHealth);
    for (int i=0; i<2; ++i) {
        const auto* drop = NearestScrapPickup(player.position,gameWidth);
        assert(drop);
        player.position = drop->position;
        frame();
    }
    assert(game.cardDraftOpen && !upgradeChosen);
    now += 1;
    frame(KEY_ENTER);
    assert(upgradeChosen && !game.cardDraftOpen);
    fly(85);
    next(Salvage);

    frame(KEY_ONE);
    assert(riftGear::active(riftGear::Kind::Shield));
    fly(150);
    assert(game.cardDraftOpen);
    now += 1;
    frame(KEY_ENTER);
    assert(riftGear::choice.open());
    frame(KEY_ESCAPE);
    assert(game.pauseMenuOpen && game.cardDraftOpen);
    frame(KEY_ESCAPE);
    frame(KEY_ENTER);
    fly(30);
    frame(KEY_ENTER);
    frame();
    assert(riftGear::fused(riftGear::Fusion::Juggernaut) && !game.cardDraftOpen);
    frame(KEY_ONE);
    fly(85);
    next(Engineering);

    player.life = 0;
    frame();
    assert(game.gameOver && !completed(Final) && game.IsRunSummaryReady());
    fly(18);
    frame(KEY_ENTER);
    assert(!game.gameOver && lesson==Final && player.life==player.maxHealth);
    fly(260);
    assert(CountActiveEnemies()==1 && GetRiftEncounterStatus().captain==&captainKrail);
    auto& leader = enemies[0];
    assert(leader.tier==EnemyTier::WING_LEADER);
    Laser shot(leader.position,{1,0},600,{2,6},999,500);
    shot.fromPrimary = true;
    HitEnemyWithLaser(leader,shot,0);
    frame();
    assert(game.gameOver && completedLessons==(1u << count)-1);
    fly(18);
    frame(KEY_ESCAPE);
    assert(game.returnToMainMenu);
    leave();
    assert(!academy::active() && !game.returnToMainMenu && !game.gameOver);
    assert(starshipType==hull && player.starshipType==hull && runDifficulty==difficulty);
    assert(!riftGear::cardsEnabled && !riftGear::rack.count && riftGear::fusionDiscoveries==discoveries);
    assert(GetRunHistoryCount(RunHistoryMode::RIFT)==records && PlaytestLogPath()==path);
    assert(!highScoreQuickPlay && !totalShipsDestroyed && playerCredits==123 && !riftVictories);
    for (int i=0;i<MAX_SHIPS;++i) assert(!shipKills[i] && !shipPlayTime[i]);
    completedLessons=0;
    start(Engineering);
    frame(KEY_ONE);
    fly(150);
    frame(KEY_ESCAPE);
    frame(KEY_UP);
    frame(KEY_ENTER);
    frame(KEY_DOWN);
    frame(KEY_ENTER);
    assert(game.returnToMainMenu && game.cardDraftOpen);
    leave();
    assert(!game.cardDraftOpen && !IsCardDraftOpen() && !completedLessons);
    riftGear::cardsEnabled=cards;
    std::puts("All six Academy missions, retry, draft exit and career isolation passed");
}
