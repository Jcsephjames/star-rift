void checkCapturedTech() {
    using namespace riftGear;
    const int previousShip=player.starshipType;
    player.SetStarshipType(kestrel.id);
    asteroidsMode=false;
    enemiesOn=cardsEnabled=true;
    const auto start=[] {
        game.InitGame();
        ApplyRunUpgrade(id(Kind::Repair),UpgradeRarity::RARE);
        ApplyRunUpgrade(id(Kind::Blades),UpgradeRarity::LEGENDARY);
        ApplyRunUpgrade(id(Kind::Shield),UpgradeRarity::COMMON);
        ApplyRunUpgrade(id(Kind::Bomb),UpgradeRarity::EPIC);
        AddScrap(45);
    };
    const auto pad=[](int b) {
        button=b;
        frame();
        button=-1;
    };
    const auto checkHand=[] {
        assert(capture.page==CapturePage::Salvage && capture.rewardCount==4);
        for (int i=0;i<capture.rewardCount;++i) {
            const int pick=capture.rewards[i].upgradeId;
            for (int j=0;j<i;++j) assert(capture.rewards[j].upgradeId!=pick);
            if (auto* perk=perkCard(pick)) {
                auto preview=rack.mods;
                assert(improve(*perk,preview));
            } else if (auto* build=riftBuild::find(pick)) {
                assert(build->item && riftBuild::eligible(*build));
            } else if (bombUpgrade(pick)) assert(level(Kind::Bomb));
            else assert(isGear(pick) && level(kind(pick)));
        }
    };

    // Install without an existing rack. The confirm button may also have been in use on the kill frame.
    game.InitGame();
    offerCapture(10,captainWard);
    assert(game.cardDraftOpen && IsLegendaryDraftOpen() && captureRank()==4 && captureBinding(0)==0);
    frame(KEY_ENTER);
    chooseCapture(1);
    assert(captureOpen() && !rack.count && capture.page==CapturePage::Offer);
    now+=.4;
    frame(KEY_ENTER);
    assert(!IsCardDraftOpen() && level(Kind::Cloak)==4 && !active(Kind::Cloak));
    offerCapture(10,captainWard);
    assert(!captureOpen());
    offerCapture(15,captainKeel);
    chooseCapture(0);
    assert(binding(Kind::Cloak)==0 && binding(Kind::Relay)==1);
    for (int n=0;n<totalKinds;++n) {
        const auto k=Kind(n);
        assert(isGear(id(k)) && kind(id(k))==k && std::string(GetUpgradeTitle(id(k)))==name(k));
    }

    // Back out of a swap, pause, then replace active gear. No charges or effects transfer.
    start();
    assert(activate(1) && activate(2));
    const float shieldLeft=remaining(Kind::Shield);
    offerCapture(10,captainRusk);
    now+=.4;
    pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
    assert(capture.page==CapturePage::Replace);
    pad(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    assert(capture.page==CapturePage::Offer && !game.pauseMenuOpen && active(Kind::Blades));
    frame(KEY_P);
    assert(game.pauseMenuOpen);
    frame(KEY_P);
    assert(!game.pauseMenuOpen && captureOpen());
    frame(KEY_ONE);
    frame(KEY_TWO);
    assert(!captureOpen() && !level(Kind::Blades) && !active(Kind::Siege));
    assert(slotFor(Kind::Siege)==1 && level(Kind::Siege)==4 && binding(Kind::Siege)==0);
    assert(remaining(Kind::Shield)==shieldLeft && binding(Kind::Shield)==1 && binding(Kind::Bomb)==2);
    assert(rack.count==4 && currentRun.draftScrap==45 && GetNextDraftScrapTarget()==100);
    ApplyRunUpgrade(int(Perk::ExtraDrone),UpgradeRarity::RARE);
    offerCapture(15,captainHolt);
    chooseCapture(0);
    assert(captureBinding(0)==3);
    chooseCapture(0);
    assert(!repairDroneCount() && binding(Kind::Drive)==3 && level(Kind::Drive)==2);
    assert(binding(Kind::Siege)==0 && binding(Kind::Shield)==1 && binding(Kind::Bomb)==2);
    frame(KEY_FOUR);
    assert(active(Kind::Drive) && !active(Kind::Siege));

    start();
    ApplyRunUpgrade(UPGRADE_SIEGE_PAYLOAD,UpgradeRarity::LEGENDARY);
    ApplyRunUpgrade(UPGRADE_CHAIN_REACTION,UpgradeRarity::EPIC);
    assert(runMods.chainReaction && GetBombCapacity()>0 && runMods.speedPenaltyMult<1);
    offerCapture(10,captainVex);
    chooseCapture(0);
    chooseCapture(3);
    assert(binding(Kind::Swarm)==2 && level(Kind::Swarm)==3);
    assert(!GetBombAmmo() && !GetBombCapacity() && !runMods.chainReaction);
    assert(runMods.speedPenaltyMult==1 && runMods.blastTakenMult==1 && runMods.blastDamageMult==1);
    offerCapture(15,captainAsh);
    chooseCapture(1);
    checkHand();
    chooseCapture(0);
    checkHand();
    chooseCapture(1);

    // Three fused slots can hold six independently upgradable components.
    // Swapping one out must retire its partner, binding and item-only perks.
    game.InitGame();
    for (const auto fusion : {Fusion::TrojanBeacon,Fusion::Juggernaut,Fusion::SalvageBay}) {
        const auto& pair=fusionRecipes[int(fusion)];
        assert(ApplyRunUpgrade(id(pair.partner),UpgradeRarity::EPIC));
        assert(ApplyRunUpgrade(id(pair.primary),UpgradeRarity::RARE));
        assert(combine(fusion));
    }
    assert(ApplyRunUpgrade(id(Kind::Sniper),UpgradeRarity::COMMON));
    assert(ApplyRunUpgrade(UPGRADE_CHAIN_REACTION,UpgradeRarity::EPIC));
    assert(!ApplyRunUpgrade(UPGRADE_SALVAGED_PAYLOAD,UpgradeRarity::RARE));
    assert(ApplyRunUpgrade(UPGRADE_VAMPIRIC_BLADES,UpgradeRarity::EPIC));
    assert(ApplyRunUpgrade(id(Kind::Blades),UpgradeRarity::COMMON));
    assert(level(Kind::Blades)==4 && level(Kind::Shield)==2 && rack.count==4);
    const auto repairBefore=find(Kind::Repair)->recharge;
    assert(ApplyRunUpgrade(int(Perk::RepairSpeed),UpgradeRarity::RARE));
    assert(std::abs(find(Kind::Repair)->recharge-repairBefore*.8f)<.001f);
    SetRandomSeed(287);
    bool sawPartner=false;
    for (int j=0;j<64 && !sawPartner;++j) {
        DraftCard cards[CARD_DRAFT_COUNT];
        assert(DealEquipmentUpgrades(cards)==CARD_DRAFT_COUNT);
        for (const auto& card : cards)
            if (card.upgradeId==id(Kind::Repair)) sawPartner=true;
    }
    assert(sawPartner);
    offerCapture(10,captainRusk);
    chooseCapture(0);
    chooseCapture(0);
    assert(level(Kind::Siege)==2 && !level(Kind::Bomb) && !level(Kind::Decoy));
    assert(!GetBombCapacity() && !runMods.chainReaction && !fused(Fusion::TrojanBeacon));
    offerCapture(15,captainHolt);
    chooseCapture(0);
    chooseCapture(1);
    assert(!level(Kind::Blades) && !level(Kind::Shield) && !runMods.vampiricBlades);
    assert(fused(Fusion::SalvageBay) && rack.count==4 && binding(Kind::Sniper)==3);

    // One free choice from a captain, with neither a scrap payment nor automatic upgrades.
    start();
    offerCapture(10,captainWard);
    now+=.4;
    mouse={1110,540}; frame(); mouse={-1,-1};
    checkHand();
    assert(capture.upgrades==1 && runMods.acquiredCount==4);
    const int third=capture.rewards[2].upgradeId;
    now+=.4;
    mouse={827,340}; frame(); mouse={-1,-1};
    assert(!game.cardDraftOpen && runMods.acquiredCount==5 && runMods.acquired[4].upgradeId==third);
    assert(currentRun.draftScrap==45 && rack.count==4 && !level(Kind::Cloak));

    // Search real hands for a single-use card. Apply it, then verify the next
    // deal is recomputed and no second pick can leak through the first press.
    SetRandomSeed(501);
    bool sawSingleUse=false;
    for (int n=0;n<32 && !sawSingleUse;++n) {
        start();
        offerCapture(15,captainKeel);
        now+=.4;
        pad(GAMEPAD_BUTTON_LEFT_FACE_RIGHT);
        pad(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        checkHand();
        assert(capture.upgrades==2 && runMods.acquiredCount==4);
        for (int i=0;i<4;++i) {
            const int first=capture.rewards[i].upgradeId;
            if (!riftBuild::find(first) && first!=int(Perk::Bloodthirsty) && first!=int(Perk::Overclock)
                && first!=int(Perk::Reconstruction) && first!=int(Perk::Conversion)) continue;
            sawSingleUse=true;
            now+=.4;
            frame(KEY_ONE+i);
            checkHand();
            assert(capture.upgrades==1 && runMods.acquiredCount==5 && runMods.acquired[4].upgradeId==first);
            for (const auto& card : capture.rewards) assert(card.upgradeId!=first);
            const int last=capture.rewards[3].upgradeId;
            frame(KEY_ENTER);
            now+=.4;
            frame(KEY_BACKSPACE);
            assert(captureOpen() && capture.upgrades==1 && runMods.acquiredCount==5);
            frame(KEY_FOUR);
            assert(!captureOpen() && runMods.acquiredCount==6 && runMods.acquired[5].upgradeId==last);
            assert(rack.count==4 && currentRun.draftScrap==45 && GetNextDraftScrapTarget()==100);
            break;
        }
    }
    assert(sawSingleUse);

    // Neither order of earning a regular draft and a capture on one frame loses a reward.
    game.InitGame();
    AddScrap(100);
    offerCapture(10,captainRusk);
    assert(!captureOpen() && IsCardDraftOpen());
    now+=.5; frame(KEY_FIVE);
    assert(captureOpen() && currentRun.draftScrap==0 && GetNextDraftScrapTarget()==110);
    chooseCapture(0);
    offerCapture(15,captainHolt);
    AddScrap(110);
    chooseCapture(0);
    assert(!captureOpen() && IsCardDraftOpen() && currentRun.draftScrap==110);
    now+=.5; frame(KEY_FIVE);
    assert(!game.cardDraftOpen && GetNextDraftScrapTarget()==120);
    cardsEnabled=false;
    game.InitGame();
    offerCapture(10,captainWard);
    offerCapture(15,captainKeel);
    assert(!captureOpen() && !game.cardDraftOpen);
    cardsEnabled=true;
    player.SetStarshipType(previousShip);
    game.InitGame();
    std::puts("Commander installs, swaps, bindings, free salvage rerolls and scrap drafts passed");
}
