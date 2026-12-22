void checkAcademyDrafts() {
    using namespace riftGear;
    auto choose=[](int input) {
        key=input;
        UpdateCardDraft();
        key=KEY_NULL;
    };
    academy::lesson=academy::Salvage;
    game.InitGame();
    AddScrap(3*GetNextDraftScrapTarget());
    assert(game.cardDraftOpen && !academy::upgradeChosen);
    now+=1;
    choose(KEY_FIVE);
    assert(game.cardDraftOpen && !academy::upgradeChosen);
    choose(KEY_FOUR);
    assert(academy::upgradeChosen && level(Kind::Repair)==1 && !game.cardDraftOpen);
    academy::upgradeChosen=false;

    academy::lesson=academy::Engineering;
    game.InitGame();
    assert(ApplyRunUpgrade(id(Kind::Shield),UpgradeRarity::COMMON));
    const auto before=fusionDiscoveries;
    const int target=GetNextDraftScrapTarget();
    OpenAcademyFusionDraft();
    now+=1;
    choose(KEY_TWO);
    assert(game.cardDraftOpen && !choice.open());
    choose(KEY_ONE);
    assert(choice.recipe==Fusion::Juggernaut);
    choose(KEY_RIGHT);
    assert(!choice.keep);
    choose(KEY_ENTER);
    assert(choice.playing() && fused(Fusion::Juggernaut) && fusionDiscoveries==before);
    for (int t=0;t<30;++t) choose(KEY_NULL);
    choose(KEY_ENTER);
    assert(!game.cardDraftOpen && !IsCardDraftOpen());
    assert(!currentRun.draftScrap && GetNextDraftScrapTarget()==target);
    academy::lesson=academy::count;
    std::puts("Academy salvage choice and free Juggernaut training without discoveries passed");
}

// Drive the real guaranteed equipment pick through the shuffle bag. Keeping
// one known part between rolls avoids a special draft override in production.
void checkFusionChoice() {
    using namespace riftGear;
    cardsEnabled=enemiesOn=true;
    asteroidsMode=asteroidsOn=wingLeaderChallenge=false;
    player.SetStarshipType(kestrel.id);
    checkAcademyDrafts();
    auto press=[](int input) { button=input; frame(); button=-1; };
    auto offer=[](Fusion f,bool reverse=false) {
        game.InitGame();
        const auto& pair=fusionRecipes[int(f)];
        for (int i=0;i<draftItemCount(player.ship);++i) {
            reset(true);
            assert(ApplyRunUpgrade(id(reverse?pair.partner:pair.primary),UpgradeRarity::RARE));
            // Carry a surplus through both the draft and its follow-up choice.
            AddScrap(GetNextDraftScrapTarget()+7-currentRun.draftScrap);
            now+=1;
            frame(KEY_FOUR);
            if (choice.open()) break;
            assert(!IsCardDraftOpen() && !game.cardDraftOpen);
        }
        assert(choice.recipe==f && game.cardDraftOpen && IsCardDraftOpen());
        assert(!choice.playing() && !fused(f) && rack.count==2);
    };
    for (int i=0;i<int(fusionRecipes.size());++i) {
        const Fusion f=Fusion(i);
        offer(f);
        assert(!discovered(f));
        press(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        assert(!choice.open() && !game.cardDraftOpen && !game.pauseMenuOpen && rack.count==2 && currentRun.draftScrap==7);
        assert(!discovered(f));
        offer(f,true);
        const float before=currentRun.time;
        const int milestone=GetNextDraftScrapTarget();
        press(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        assert(choice.playing() && game.cardDraftOpen && fused(f) && rack.count==1);
        assert(discovered(f));
        frame(KEY_P);
        const auto elapsed=choice.reveal;
        frame();
        assert(game.pauseMenuOpen && choice.reveal==elapsed);
        frame(KEY_P);
        for (int t=0;t<30;++t) frame();
        if (i) press(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        else for (int t=0;t<220 && choice.open();++t) frame();
        assert(!choice.open() && !game.cardDraftOpen && !game.pauseMenuOpen);
        assert(GetNextDraftScrapTarget()==milestone && currentRun.draftScrap==7 && fused(f));
        assert(currentRun.time<=before+.04f);
    }
    offer(Fusion::SalvageBay);
    press(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
    press(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    assert(!choice.open() && rack.count==2);
    offer(Fusion::RailCannon);
    offerCapture(RIFT_BOSS_WAVE,captainWard);
    assert(!captureOpen());
    mouse={130,565};
    frame();
    mouse={-1,-1};
    assert(choice.playing() && fused(Fusion::RailCannon));
    for (int t=0;t<30;++t) frame();
    frame(KEY_ENTER);
    assert(!choice.open() && captureOpen() && game.cardDraftOpen);
    game.InitGame();
    assert(!choice.open() && !captureOpen() && !game.cardDraftOpen);
    assert(fusionDiscoveries.all());
    std::puts("Seven fusion offers, keep, combine, controller, pause, queued capture and reset passed");
}
